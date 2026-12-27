#include "MMTYH/Database.h"

#include "MMTYH/Scheduler.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <ranges>
#include <string>

namespace
{
    [[nodiscard]] std::string TrimAndLower(std::string_view value)
    {
        const auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos) {
            return {};
        }

        const auto last = value.find_last_not_of(" \t\r\n");
        std::string result(value.substr(first, last - first + 1));
        std::ranges::transform(result, result.begin(), [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return result;
    }
}

namespace MMTYH
{
    Database& Database::GetSingleton()
    {
        static Database instance;
        return instance;
    }

    std::int32_t Database::Register(RE::Actor* actor, std::string_view fullName)
    {
        if (!actor) {
            return -1;
        }

        const auto actorID = actor->GetFormID();
        if (actorID == 0) {
            return -1;
        }

        std::int32_t result = -1;
        std::string residentName;
        {
            std::unique_lock lock(_lock);
            if (auto* existing = FindUnlocked(actorID)) {
                result = existing->slot;
                const auto index = static_cast<std::size_t>(existing->slot);
                _runtimeActors[index] = actor;
                if (const auto* base = actor->GetActorBase()) {
                    existing->actorBaseID = base->GetFormID();
                }

                // Papyrus captures the NPC base name before the resident alias
                // is assigned. A non-empty value repairs an existing slot as well.
                if (!fullName.empty()) {
                    StoreResidentName(*existing, fullName);
                }
                residentName = ReadResidentName(*existing);
            } else {
                for (std::uint16_t slot = 0; slot < kCapacity; ++slot) {
                    auto& entry = _entries[slot];
                    if (!entry.IsUsed()) {
                        entry = {};
                        entry.actorReferenceID = actorID;
                        if (const auto* base = actor->GetActorBase()) {
                            entry.actorBaseID = base->GetFormID();
                        }
                        entry.slot = slot;

                        const auto index = static_cast<std::size_t>(slot);
                        _runtimeActors[index] = actor;

                        // The database persists the name supplied by Papyrus and
                        // never reconstructs it from Actor/Alias state during MCM reads.
                        if (!fullName.empty()) {
                            StoreResidentName(entry, fullName);
                        }
                        residentName = ReadResidentName(entry);
                        result = slot;
                        break;
                    }
                }
            }
        }

        if (result >= 0) {
            Scheduler::GetSingleton().MarkDirty(static_cast<std::uint16_t>(result));
            SKSE::log::info(
                "Registered resident slot={} ref={:08X} name='{}'",
                result,
                actorID,
                residentName);
        }
        return result;
    }

    bool Database::Unregister(RE::Actor* actor)
    {
        if (!actor) {
            return false;
        }

        std::uint16_t removedSlot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            if (!entry) {
                return false;
            }
            removedSlot = entry->slot;
            const auto index = static_cast<std::size_t>(removedSlot);
            *entry = {};
            _runtimeActors[index] = nullptr;
        }

        // Preserve the last applied mask long enough for the schedule manager to
        // clear any Alias state that was not already removed by the Forget flow.
        Scheduler::GetSingleton().MarkDirty(removedSlot);
        return true;
    }

    bool Database::IsRegistered(const RE::Actor* actor) const
    {
        return GetSlot(actor) >= 0;
    }

    std::int32_t Database::GetSlot(const RE::Actor* actor) const
    {
        if (!actor) {
            return -1;
        }

        std::shared_lock lock(_lock);
        const auto* entry = FindUnlocked(actor->GetFormID());
        return entry ? static_cast<std::int32_t>(entry->slot) : -1;
    }

    std::uint32_t Database::GetCount() const
    {
        std::shared_lock lock(_lock);
        return static_cast<std::uint32_t>(std::ranges::count_if(
            _entries,
            [](const ActorData& entry) { return entry.IsUsed(); }));
    }

    RE::Actor* Database::GetActorBySlot(std::int32_t slot) const
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity)) {
            return nullptr;
        }

        RE::FormID referenceID{};
        RE::Actor* cachedActor = nullptr;
        {
            std::shared_lock lock(_lock);
            const auto index = static_cast<std::size_t>(slot);
            if (!_entries[index].IsUsed()) {
                return nullptr;
            }
            referenceID = _entries[index].actorReferenceID;
            cachedActor = _runtimeActors[index];
        }

        // RegisterActor receives the live reference directly. Keeping that
        // reference in a runtime-only cache avoids a second form lookup when
        // MCM opens immediately after Set Home.
        if (cachedActor) {
            return cachedActor;
        }

        auto* actor = ResolveActor(referenceID);
        if (!actor) {
            SKSE::log::warn(
                "Could not resolve resident actor for slot={} ref={:08X}",
                slot,
                referenceID);
            return nullptr;
        }

        {
            std::unique_lock lock(_lock);
            const auto index = static_cast<std::size_t>(slot);
            if (_entries[index].IsUsed() &&
                _entries[index].actorReferenceID == referenceID) {
                _runtimeActors[index] = actor;
            } else {
                return nullptr;
            }
        }
        return actor;
    }

    std::string Database::GetResidentNameBySlot(std::int32_t slot) const
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity)) {
            return {};
        }

        std::shared_lock lock(_lock);
        const auto& entry = _entries[static_cast<std::size_t>(slot)];
        return entry.IsUsed() ? ReadResidentName(entry) : std::string{};
    }

    std::int32_t Database::GetNextUsedSlot(
        std::int32_t afterSlot,
        std::string_view nameFilter) const
    {
        const auto filter = TrimAndLower(nameFilter);
        const auto firstSlot = std::clamp(
            afterSlot + 1,
            0,
            static_cast<std::int32_t>(kCapacity));

        // This operation only scans the authoritative array, so a 1000-entry
        // snapshot is unnecessary. ReadResidentName() is used directly while
        // the shared lock is held; calling GetResidentNameBySlot() here would
        // attempt to acquire the same shared_mutex recursively.
        std::shared_lock lock(_lock);
        for (auto slot = firstSlot; slot < static_cast<std::int32_t>(kCapacity); ++slot) {
            const auto& entry = _entries[static_cast<std::size_t>(slot)];
            if (!entry.IsUsed()) {
                continue;
            }

            // An empty or whitespace-only query means "show all residents".
            if (filter.empty()) {
                return slot;
            }

            const auto residentName = TrimAndLower(ReadResidentName(entry));
            if (!residentName.empty() && residentName.find(filter) != std::string::npos) {
                return slot;
            }
        }

        return -1;
    }

    std::optional<ActorData> Database::GetEntryBySlot(std::int32_t slot) const
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity)) {
            return std::nullopt;
        }

        std::shared_lock lock(_lock);
        const auto& entry = _entries[static_cast<std::size_t>(slot)];
        return entry.IsUsed() ? std::optional<ActorData>{ entry } : std::nullopt;
    }

    std::vector<ActorData> Database::SnapshotResidents() const
    {
        std::vector<ActorData> residents;
        residents.reserve(GetCount());
        ForEachUsed([&](const ActorData& entry) { residents.push_back(entry); });
        return residents;
    }

    std::vector<std::int32_t> Database::GetResidentPage(
        std::int32_t page, std::string_view nameFilter) const
    {
        const auto filter = TrimAndLower(nameFilter);
        std::array<std::uint16_t, kCapacity> matches;
        std::int32_t registered = 0;
        std::int32_t count = 0;
        ForEachUsed([&](const ActorData& entry) {
            ++registered;
            if (filter.empty() || TrimAndLower(ReadResidentName(entry)).find(filter) != std::string::npos) {
                matches[count++] = entry.slot;
            }
        });

        // Keep the Papyrus array bounded even with a full registry.
        constexpr std::int32_t pageSize = 10;
        page = std::clamp(page, 0, count ? (count - 1) / pageSize : 0);
        const auto start = page * pageSize;
        std::vector<std::int32_t> result{ registered, count, page };
        result.insert(result.end(), matches.begin() + start, matches.begin() + std::min(count, start + pageSize));
        return result;
    }

    bool Database::SetMarker(RE::Actor* actor, MarkerKind kind, RE::TESObjectREFR* marker)
    {
        if (!actor || !marker) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            auto* target = entry ? SelectMarker(*entry, kind) : nullptr;
            if (!target) {
                return false;
            }

            target->referenceID = marker->GetFormID();
            target->position = marker->GetPosition();
            target->angle = marker->GetAngle();
            target->cellID = 0;
            target->worldspaceID = 0;
            if (const auto* cell = marker->GetParentCell()) {
                target->cellID = cell->GetFormID();
            }
            if (const auto* worldspace = marker->GetWorldspace()) {
                target->worldspaceID = worldspace->GetFormID();
            }
            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        return true;
    }

    bool Database::ClearMarker(RE::Actor* actor, MarkerKind kind)
    {
        if (!actor) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            auto* marker = entry ? SelectMarker(*entry, kind) : nullptr;
            if (!marker) {
                return false;
            }
            marker->Clear();
            if (kind == MarkerKind::kGuard || kind == MarkerKind::kPassiveGuard) {
                entry->guardSchedule.enabled = false;
                entry->passiveGuardSchedule.enabled = false;
            }
            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        return true;
    }

    RE::TESObjectREFR* Database::GetMarker(const RE::Actor* actor, MarkerKind kind) const
    {
        if (!actor) {
            return nullptr;
        }

        RE::FormID markerID = 0;
        {
            std::shared_lock lock(_lock);
            const auto* entry = FindUnlocked(actor->GetFormID());
            const auto* marker = entry ? SelectMarker(*entry, kind) : nullptr;
            markerID = marker ? marker->referenceID : 0;
        }
        return markerID ? RE::TESForm::LookupByID<RE::TESObjectREFR>(markerID) : nullptr;
    }

    bool Database::HasMarker(const RE::Actor* actor, MarkerKind kind) const
    {
        if (!actor) {
            return false;
        }

        std::shared_lock lock(_lock);
        const auto* entry = FindUnlocked(actor->GetFormID());
        const auto* marker = entry ? SelectMarker(*entry, kind) : nullptr;
        return marker && marker->IsSet();
    }

    bool Database::SetSchedule(
        RE::Actor* actor,
        MarkerKind kind,
        std::uint8_t startHour,
        std::uint8_t endHour,
        bool enabled,
        float radius)
    {
        if (!actor || !IsValidSchedule(startHour, endHour, radius)) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            auto* schedule = entry ? SelectSchedule(*entry, kind) : nullptr;
            if (!schedule) {
                return false;
            }

            if (kind == MarkerKind::kGuard || kind == MarkerKind::kPassiveGuard) {
                if (enabled) {
                    if (!entry->guard.IsSet()) {
                        return false;
                    }
                    if (kind == MarkerKind::kGuard) {
                        entry->passiveGuardSchedule.enabled = false;
                    } else {
                        entry->guardSchedule.enabled = false;
                    }
                } else if (entry->guard.IsSet()) {
                    // Disabling one Guard schedule switches the configured
                    // location to the other mode. SetGuardMode(0) is the only
                    // operation that disables the Guard location itself.
                    if (kind == MarkerKind::kGuard) {
                        entry->passiveGuardSchedule.enabled = true;
                    } else {
                        entry->guardSchedule.enabled = true;
                    }
                }
            }

            schedule->startHour = startHour;
            schedule->endHour = endHour;
            schedule->enabled = enabled;
            schedule->radius = radius;
            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        return true;
    }

    bool Database::SetScheduleEnabled(RE::Actor* actor, MarkerKind kind, bool enabled)
    {
        if (!actor) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        Schedule updatedSchedule{};
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            auto* schedule = entry ? SelectSchedule(*entry, kind) : nullptr;
            if (!schedule) {
                return false;
            }

            if (enabled && (kind == MarkerKind::kGuard || kind == MarkerKind::kPassiveGuard) &&
                !entry->guard.IsSet()) {
                return false;
            }

            // Active and passive Guard share one marker. Enabling one mode
            // disables the other; disabling one mode switches the configured
            // location to the other mode. SetGuardMode(0) is reserved for
            // dialogue removal of the Guard location.
            if (kind == MarkerKind::kGuard) {
                if (enabled) {
                    entry->passiveGuardSchedule.enabled = false;
                } else if (entry->guard.IsSet()) {
                    entry->passiveGuardSchedule.enabled = true;
                }
            } else if (kind == MarkerKind::kPassiveGuard) {
                if (enabled) {
                    entry->guardSchedule.enabled = false;
                } else if (entry->guard.IsSet()) {
                    entry->guardSchedule.enabled = true;
                }
            }

            schedule->enabled = enabled;
            updatedSchedule = *schedule;
            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        SKSE::log::info(
            "Updated schedule slot={} kind={} enabled={} start={} end={} radius={}",
            slot,
            static_cast<std::uint32_t>(kind),
            updatedSchedule.enabled,
            static_cast<std::uint32_t>(updatedSchedule.startHour),
            static_cast<std::uint32_t>(updatedSchedule.endHour),
            updatedSchedule.radius);
        return true;
    }

    bool Database::SetGuardMode(RE::Actor* actor, std::uint8_t mode)
    {
        if (!actor || mode > 2) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            if (!entry || (mode != 0 && !entry->guard.IsSet())) {
                return false;
            }

            entry->passiveGuardSchedule.enabled = mode == 1;
            entry->guardSchedule.enabled = mode == 2;
            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        SKSE::log::info(
            "Updated guard mode slot={} passive={} active={}",
            slot,
            mode == 1,
            mode == 2);
        return true;
    }

    bool Database::SetActivitySchedules(
        RE::Actor* actor,
        bool breakfastEnabled,
        std::uint8_t breakfastStartHour,
        std::uint8_t breakfastEndHour,
        bool lunchEnabled,
        std::uint8_t lunchStartHour,
        std::uint8_t lunchEndHour,
        bool dinnerEnabled,
        std::uint8_t dinnerStartHour,
        std::uint8_t dinnerEndHour,
        bool sleepEnabled,
        std::uint8_t sleepStartHour,
        std::uint8_t sleepEndHour,
        bool workEnabled,
        std::uint8_t workStartHour,
        std::uint8_t workEndHour,
        bool guardEnabled,
        bool activeGuardEnabled,
        std::uint8_t guardStartHour,
        std::uint8_t guardEndHour)
    {
        if (!actor || (activeGuardEnabled && !guardEnabled) ||
            !IsValidSchedule(breakfastStartHour, breakfastEndHour, kDefaultBreakfastSchedule.radius) ||
            !IsValidSchedule(lunchStartHour, lunchEndHour, kDefaultLunchSchedule.radius) ||
            !IsValidSchedule(dinnerStartHour, dinnerEndHour, kDefaultDinnerSchedule.radius) ||
            !IsValidSchedule(sleepStartHour, sleepEndHour, kDefaultSleepSchedule.radius) ||
            !IsValidSchedule(workStartHour, workEndHour, kDefaultWorkSchedule.radius) ||
            !IsValidSchedule(guardStartHour, guardEndHour, kDefaultGuardSchedule.radius)) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            if (!entry || guardEnabled != entry->guard.IsSet()) {
                // MCM selects a mode but cannot create or remove the shared
                // Guard location. Dialogue owns marker lifecycle.
                return false;
            }

            entry->breakfastSchedule.startHour = breakfastStartHour;
            entry->breakfastSchedule.endHour = breakfastEndHour;
            entry->breakfastSchedule.enabled = breakfastEnabled;

            entry->lunchSchedule.startHour = lunchStartHour;
            entry->lunchSchedule.endHour = lunchEndHour;
            entry->lunchSchedule.enabled = lunchEnabled;

            entry->dinnerSchedule.startHour = dinnerStartHour;
            entry->dinnerSchedule.endHour = dinnerEndHour;
            entry->dinnerSchedule.enabled = dinnerEnabled;

            entry->sleepSchedule.startHour = sleepStartHour;
            entry->sleepSchedule.endHour = sleepEndHour;
            entry->sleepSchedule.enabled = sleepEnabled;

            entry->workSchedule.startHour = workStartHour;
            entry->workSchedule.endHour = workEndHour;
            entry->workSchedule.enabled = workEnabled;

            // Guard Enabled is the union of the two mutually-exclusive modes.
            // MCM cannot remove a Guard location: Active OFF therefore selects
            // Passive Guard whenever Guard remains enabled.
            entry->guardSchedule.startHour = guardStartHour;
            entry->guardSchedule.endHour = guardEndHour;
            entry->guardSchedule.enabled = guardEnabled && activeGuardEnabled;

            entry->passiveGuardSchedule.startHour = guardStartHour;
            entry->passiveGuardSchedule.endHour = guardEndHour;
            entry->passiveGuardSchedule.enabled = guardEnabled && !activeGuardEnabled;

            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        return true;
    }

    bool Database::ResetActivitySchedules(RE::Actor* actor)
    {
        if (!actor) {
            return false;
        }

        std::uint16_t slot = kInvalidSlot;
        {
            std::unique_lock lock(_lock);
            auto* entry = FindUnlocked(actor->GetFormID());
            if (!entry) {
                return false;
            }

            const bool breakfastEnabled = entry->breakfastSchedule.enabled;
            const bool lunchEnabled = entry->lunchSchedule.enabled;
            const bool dinnerEnabled = entry->dinnerSchedule.enabled;
            const bool sleepEnabled = entry->sleepSchedule.enabled;
            const bool workEnabled = entry->workSchedule.enabled;
            const bool passiveGuardEnabled = entry->passiveGuardSchedule.enabled;
            const bool activeGuardEnabled = entry->guardSchedule.enabled;

            entry->breakfastSchedule = kDefaultBreakfastSchedule;
            entry->lunchSchedule = kDefaultLunchSchedule;
            entry->dinnerSchedule = kDefaultDinnerSchedule;
            entry->sleepSchedule = kDefaultSleepSchedule;
            entry->workSchedule = kDefaultWorkSchedule;
            entry->guardSchedule = kDefaultGuardSchedule;
            entry->passiveGuardSchedule = kDefaultPassiveGuardSchedule;

            entry->breakfastSchedule.enabled = breakfastEnabled;
            entry->lunchSchedule.enabled = lunchEnabled;
            entry->dinnerSchedule.enabled = dinnerEnabled;
            entry->sleepSchedule.enabled = sleepEnabled;
            entry->workSchedule.enabled = workEnabled;

            if (!entry->guard.IsSet()) {
                entry->guardSchedule.enabled = false;
                entry->passiveGuardSchedule.enabled = false;
            } else if (passiveGuardEnabled) {
                entry->passiveGuardSchedule.enabled = true;
                entry->guardSchedule.enabled = false;
            } else if (activeGuardEnabled) {
                entry->passiveGuardSchedule.enabled = false;
                entry->guardSchedule.enabled = true;
            } else {
                entry->passiveGuardSchedule.enabled = true;
                entry->guardSchedule.enabled = false;
            }
            slot = entry->slot;
        }

        Scheduler::GetSingleton().MarkDirty(slot);
        return true;
    }

    Schedule Database::GetSchedule(const RE::Actor* actor, MarkerKind kind) const
    {
        if (!actor) {
            return {};
        }

        std::shared_lock lock(_lock);
        const auto* entry = FindUnlocked(actor->GetFormID());
        const auto* schedule = entry ? SelectSchedule(*entry, kind) : nullptr;
        return schedule ? *schedule : Schedule{};
    }

    bool Database::AreHomePackagesAllowed(const RE::Actor* actor) const
    {
        return actor && IsRegistered(actor) && !actor->IsPlayerTeammate();
    }

    void Database::Clear()
    {
        {
            std::unique_lock lock(_lock);
            _entries = {};
            _runtimeActors = {};
        }
        Scheduler::GetSingleton().ResetRuntime();
    }

    bool Database::ResolveFormIDs(SKSE::SerializationInterface* serialization)
    {
        if (!serialization) {
            return false;
        }

        {
            std::unique_lock lock(_lock);
            _runtimeActors = {};

            for (std::size_t index = 0; index < _entries.size(); ++index) {
                auto& entry = _entries[index];
                if (!entry.IsUsed()) {
                    continue;
                }

                RE::FormID resolvedActor = 0;
                if (!serialization->ResolveFormID(entry.actorReferenceID, resolvedActor) ||
                    resolvedActor == 0) {
                    entry = {};
                    continue;
                }
                entry.actorReferenceID = resolvedActor;

                auto resolveOptional = [serialization](RE::FormID& id) {
                    if (id == 0) {
                        return;
                    }
                    RE::FormID resolved = 0;
                    id = serialization->ResolveFormID(id, resolved) ? resolved : 0;
                };

                resolveOptional(entry.actorBaseID);
                for (auto* marker : {
                         &entry.home,
                         &entry.sleep,
                         &entry.work,
                         &entry.guard,
                         &entry.breakfast,
                         &entry.lunch,
                         &entry.dinner }) {
                    resolveOptional(marker->referenceID);
                    resolveOptional(marker->cellID);
                    resolveOptional(marker->worldspaceID);
                }

                _runtimeActors[index] = ResolveActor(entry.actorReferenceID);
            }
        }

        Scheduler::GetSingleton().InvalidateAllAppliedMasks();
        Scheduler::GetSingleton().ResetClockBaseline();
        return true;
    }

    bool Database::RestoreEntry(const ActorData& data)
    {
        if (!data.IsUsed() || data.slot >= kCapacity) {
            return false;
        }

        std::unique_lock lock(_lock);
        if (FindUnlocked(data.actorReferenceID) || _entries[data.slot].IsUsed()) {
            return false;
        }

        auto restored = data;
        // Repair impossible serialized states defensively. A stored Guard
        // location always has exactly one mode. Passive Guard wins ambiguous
        // states because it is the safe default and has the higher scheduler
        // priority. Both modes are off only when the Guard marker is absent.
        if (!restored.guard.IsSet()) {
            restored.guardSchedule.enabled = false;
            restored.passiveGuardSchedule.enabled = false;
        } else if (restored.passiveGuardSchedule.enabled) {
            restored.guardSchedule.enabled = false;
        } else if (!restored.guardSchedule.enabled) {
            restored.passiveGuardSchedule.enabled = true;
        }

        const auto index = static_cast<std::size_t>(restored.slot);
        _entries[index] = restored;
        _runtimeActors[index] = ResolveActor(restored.actorReferenceID);
        return true;
    }

    ActorData* Database::FindUnlocked(RE::FormID actorID)
    {
        const auto it = std::ranges::find_if(
            _entries,
            [actorID](const ActorData& entry) {
                return entry.IsUsed() && entry.actorReferenceID == actorID;
            });
        return it != _entries.end() ? std::addressof(*it) : nullptr;
    }

    const ActorData* Database::FindUnlocked(RE::FormID actorID) const
    {
        const auto it = std::ranges::find_if(
            _entries,
            [actorID](const ActorData& entry) {
                return entry.IsUsed() && entry.actorReferenceID == actorID;
            });
        return it != _entries.end() ? std::addressof(*it) : nullptr;
    }

    MarkerData* Database::SelectMarker(ActorData& data, MarkerKind kind)
    {
        switch (kind) {
        case MarkerKind::kHome:
            return &data.home;
        case MarkerKind::kSleep:
            return &data.sleep;
        case MarkerKind::kWork:
            return &data.work;
        case MarkerKind::kGuard:
        case MarkerKind::kPassiveGuard:
            return &data.guard;
        case MarkerKind::kBreakfast:
            return &data.breakfast;
        case MarkerKind::kLunch:
            return &data.lunch;
        case MarkerKind::kDinner:
            return &data.dinner;
        default:
            return nullptr;
        }
    }

    const MarkerData* Database::SelectMarker(const ActorData& data, MarkerKind kind)
    {
        return SelectMarker(const_cast<ActorData&>(data), kind);
    }

    Schedule* Database::SelectSchedule(ActorData& data, MarkerKind kind)
    {
        switch (kind) {
        case MarkerKind::kHome:
            return &data.homeSchedule;
        case MarkerKind::kSleep:
            return &data.sleepSchedule;
        case MarkerKind::kWork:
            return &data.workSchedule;
        case MarkerKind::kGuard:
            return &data.guardSchedule;
        case MarkerKind::kPassiveGuard:
            return &data.passiveGuardSchedule;
        case MarkerKind::kBreakfast:
            return &data.breakfastSchedule;
        case MarkerKind::kLunch:
            return &data.lunchSchedule;
        case MarkerKind::kDinner:
            return &data.dinnerSchedule;
        default:
            return nullptr;
        }
    }

    const Schedule* Database::SelectSchedule(const ActorData& data, MarkerKind kind)
    {
        return SelectSchedule(const_cast<ActorData&>(data), kind);
    }

    RE::Actor* Database::ResolveActor(RE::FormID actorReferenceID)
    {
        if (actorReferenceID == 0) {
            return nullptr;
        }

        if (auto* actor = RE::TESForm::LookupByID<RE::Actor>(actorReferenceID)) {
            return actor;
        }

        // Some runtime references are more reliably obtained as a generic
        // TESObjectREFR before converting them back to Actor.
        if (auto* reference =
                RE::TESForm::LookupByID<RE::TESObjectREFR>(actorReferenceID)) {
            return reference->As<RE::Actor>();
        }

        return nullptr;
    }

    std::string Database::ReadResidentName(const ActorData& data)
    {
        const auto terminator = std::ranges::find(data.fullName, '\0');
        return std::string(data.fullName.begin(), terminator);
    }

    void Database::StoreResidentName(ActorData& data, std::string_view name)
    {
        data.fullName.fill('\0');
        if (name.empty()) {
            return;
        }

        auto byteCount = std::min(name.size(), data.fullName.size() - 1);
        if (byteCount < name.size()) {
            // Do not persist a partial UTF-8 code point when a very long name
            // must be truncated to the fixed-size co-save field.
            while (byteCount > 0 &&
                   (static_cast<unsigned char>(name[byteCount]) & 0xC0u) == 0x80u) {
                --byteCount;
            }
        }

        std::memcpy(data.fullName.data(), name.data(), byteCount);
        data.fullName[byteCount] = '\0';
    }

    bool Database::IsValidSchedule(
        std::uint8_t startHour,
        std::uint8_t endHour,
        float radius) noexcept
    {
        return startHour <= 23 &&
               endHour <= 24 &&
               endHour != startHour &&
               std::isfinite(radius) &&
               radius >= 0.0F;
    }
}
