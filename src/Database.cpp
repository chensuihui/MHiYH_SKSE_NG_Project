#include "MMTYH/Database.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>
#include <ranges>

namespace MMTYH
{
    Database& Database::GetSingleton()
    {
        static Database instance;
        return instance;
    }

    std::int32_t Database::Register(RE::Actor* actor)
    {
        if (!actor) {
            return -1;
        }

        const auto actorID = actor->GetFormID();
        if (actorID == 0) {
            return -1;
        }

        std::unique_lock lock(_lock);
        if (const auto* existing = FindUnlocked(actorID)) {
            return existing->slot;
        }

        for (std::uint16_t slot = 0; slot < kCapacity; ++slot) {
            auto& entry = _entries[slot];
            if (!entry.IsUsed()) {
                entry = {};
                entry.actorReferenceID = actorID;
                if (const auto* base = actor->GetActorBase()) {
                    entry.actorBaseID = base->GetFormID();
                }
                entry.slot = slot;
                return slot;
            }
        }

        return -1;
    }

    bool Database::Unregister(RE::Actor* actor)
    {
        if (!actor) {
            return false;
        }

        std::unique_lock lock(_lock);
        auto* entry = FindUnlocked(actor->GetFormID());
        if (!entry) {
            return false;
        }
        *entry = {};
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

    bool Database::SetMarker(RE::Actor* actor, MarkerKind kind, RE::TESObjectREFR* marker)
    {
        if (!actor || !marker) {
            return false;
        }

        std::unique_lock lock(_lock);
        auto* entry = FindUnlocked(actor->GetFormID());
        auto* target = entry ? SelectMarker(*entry, kind) : nullptr;
        if (!target) {
            return false;
        }

        target->referenceID = marker->GetFormID();
        target->position = marker->GetPosition();
        target->angle = marker->GetAngle();
        if (const auto* cell = marker->GetParentCell()) {
            target->cellID = cell->GetFormID();
        }
        if (const auto* worldspace = marker->GetWorldspace()) {
            target->worldspaceID = worldspace->GetFormID();
        }
        return true;
    }

    bool Database::ClearMarker(RE::Actor* actor, MarkerKind kind)
    {
        if (!actor) {
            return false;
        }

        std::unique_lock lock(_lock);
        auto* entry = FindUnlocked(actor->GetFormID());
        auto* marker = entry ? SelectMarker(*entry, kind) : nullptr;
        if (!marker) {
            return false;
        }
        marker->Clear();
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
        if (!actor || startHour > 23 || endHour > 24 || endHour == startHour ||
            !std::isfinite(radius) || radius < 0.0F) {
            return false;
        }

        std::unique_lock lock(_lock);
        auto* entry = FindUnlocked(actor->GetFormID());
        auto* schedule = entry ? SelectSchedule(*entry, kind) : nullptr;
        if (!schedule) {
            return false;
        }

        schedule->startHour = startHour;
        schedule->endHour = endHour;
        schedule->enabled = enabled;
        schedule->radius = radius;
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
        std::unique_lock lock(_lock);
        _entries = {};
    }

    bool Database::ResolveFormIDs(SKSE::SerializationInterface* serialization)
    {
        if (!serialization) {
            return false;
        }

        std::unique_lock lock(_lock);
        for (auto& entry : _entries) {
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
                     &entry.guard }) {
                resolveOptional(marker->referenceID);
                resolveOptional(marker->cellID);
                resolveOptional(marker->worldspaceID);
            }
        }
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
        _entries[data.slot] = data;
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
            return &data.guard;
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
        default:
            return nullptr;
        }
    }

    const Schedule* Database::SelectSchedule(const ActorData& data, MarkerKind kind)
    {
        return SelectSchedule(const_cast<ActorData&>(data), kind);
    }
}
