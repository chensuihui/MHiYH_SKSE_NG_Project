#include "MMTYH/Serialization.h"

#include "MMTYH/Database.h"
#include "MMTYH/Scheduler.h"

#include <algorithm>
#include <array>
#include <memory>

namespace
{
    // Versions 1 and 2: four marker/schedule pairs, no persisted resident name.
    struct LegacyActorData
    {
        RE::FormID actorReferenceID{ 0 };
        RE::FormID actorBaseID{ 0 };
        std::uint16_t slot{ MMTYH::kInvalidSlot };
        std::uint16_t flags{ 0 };

        MMTYH::MarkerData home{};
        MMTYH::MarkerData sleep{};
        MMTYH::MarkerData work{};
        MMTYH::MarkerData guard{};

        MMTYH::Schedule homeSchedule{ MMTYH::kDefaultHomeSchedule };
        MMTYH::Schedule sleepSchedule{ MMTYH::kDefaultSleepSchedule };
        MMTYH::Schedule workSchedule{ MMTYH::kDefaultWorkSchedule };
        MMTYH::Schedule guardSchedule{ MMTYH::kDefaultGuardSchedule };
    };

    // Version 3: resident name added, but meal markers/schedules did not exist yet.
    struct ActorDataV3
    {
        RE::FormID actorReferenceID{ 0 };
        RE::FormID actorBaseID{ 0 };
        std::uint16_t slot{ MMTYH::kInvalidSlot };
        std::uint16_t flags{ 0 };

        MMTYH::MarkerData home{};
        MMTYH::MarkerData sleep{};
        MMTYH::MarkerData work{};
        MMTYH::MarkerData guard{};

        MMTYH::Schedule homeSchedule{ MMTYH::kDefaultHomeSchedule };
        MMTYH::Schedule sleepSchedule{ MMTYH::kDefaultSleepSchedule };
        MMTYH::Schedule workSchedule{ MMTYH::kDefaultWorkSchedule };
        MMTYH::Schedule guardSchedule{ MMTYH::kDefaultGuardSchedule };

        std::array<char, MMTYH::kResidentNameCapacity> fullName{};
    };

    // Version 4: current seven marker/schedule layout, before passive guard.
    struct ActorDataV4
    {
        RE::FormID actorReferenceID{ 0 };
        RE::FormID actorBaseID{ 0 };
        std::uint16_t slot{ MMTYH::kInvalidSlot };
        std::uint16_t flags{ 0 };

        MMTYH::MarkerData home{};
        MMTYH::MarkerData sleep{};
        MMTYH::MarkerData work{};
        MMTYH::MarkerData guard{};
        MMTYH::MarkerData breakfast{};
        MMTYH::MarkerData lunch{};
        MMTYH::MarkerData dinner{};

        MMTYH::Schedule homeSchedule{ MMTYH::kDefaultHomeSchedule };
        MMTYH::Schedule sleepSchedule{ MMTYH::kDefaultSleepSchedule };
        MMTYH::Schedule workSchedule{ MMTYH::kDefaultWorkSchedule };
        MMTYH::Schedule guardSchedule{ MMTYH::kDefaultGuardSchedule };
        MMTYH::Schedule breakfastSchedule{ MMTYH::kDefaultBreakfastSchedule };
        MMTYH::Schedule lunchSchedule{ MMTYH::kDefaultLunchSchedule };
        MMTYH::Schedule dinnerSchedule{ MMTYH::kDefaultDinnerSchedule };

        std::array<char, MMTYH::kResidentNameCapacity> fullName{};
    };

    [[nodiscard]] MMTYH::ActorData UpgradeLegacyEntry(const LegacyActorData& legacy)
    {
        MMTYH::ActorData entry{};
        entry.actorReferenceID = legacy.actorReferenceID;
        entry.actorBaseID = legacy.actorBaseID;
        entry.slot = legacy.slot;
        entry.flags = legacy.flags;
        entry.home = legacy.home;
        entry.sleep = legacy.sleep;
        entry.work = legacy.work;
        entry.guard = legacy.guard;
        entry.homeSchedule = legacy.homeSchedule;
        entry.sleepSchedule = legacy.sleepSchedule;
        entry.workSchedule = legacy.workSchedule;
        entry.guardSchedule = legacy.guardSchedule;
        // Meal fields retain their disabled 0.4.0 defaults.
        return entry;
    }

    [[nodiscard]] MMTYH::ActorData UpgradeV3Entry(const ActorDataV3& old)
    {
        LegacyActorData legacy{};
        legacy.actorReferenceID = old.actorReferenceID;
        legacy.actorBaseID = old.actorBaseID;
        legacy.slot = old.slot;
        legacy.flags = old.flags;
        legacy.home = old.home;
        legacy.sleep = old.sleep;
        legacy.work = old.work;
        legacy.guard = old.guard;
        legacy.homeSchedule = old.homeSchedule;
        legacy.sleepSchedule = old.sleepSchedule;
        legacy.workSchedule = old.workSchedule;
        legacy.guardSchedule = old.guardSchedule;

        auto entry = UpgradeLegacyEntry(legacy);
        entry.fullName = old.fullName;
        return entry;
    }

    [[nodiscard]] MMTYH::ActorData UpgradeV4Entry(const ActorDataV4& old)
    {
        MMTYH::ActorData entry{};
        entry.actorReferenceID = old.actorReferenceID;
        entry.actorBaseID = old.actorBaseID;
        entry.slot = old.slot;
        entry.flags = old.flags;
        entry.home = old.home;
        entry.sleep = old.sleep;
        entry.work = old.work;
        entry.guard = old.guard;
        entry.breakfast = old.breakfast;
        entry.lunch = old.lunch;
        entry.dinner = old.dinner;
        entry.homeSchedule = old.homeSchedule;
        entry.sleepSchedule = old.sleepSchedule;
        entry.workSchedule = old.workSchedule;
        // Preserve existing saves exactly: version-4 Guard was active Guard.
        entry.guardSchedule = old.guardSchedule;
        entry.passiveGuardSchedule = MMTYH::kDefaultPassiveGuardSchedule;
        entry.breakfastSchedule = old.breakfastSchedule;
        entry.lunchSchedule = old.lunchSchedule;
        entry.dinnerSchedule = old.dinnerSchedule;
        entry.fullName = old.fullName;
        return entry;
    }

    void SaveCallback(SKSE::SerializationInterface* serialization)
    {
        auto& database = MMTYH::Database::GetSingleton();
        const auto residents = database.SnapshotResidents();
        const auto count = static_cast<std::uint32_t>(residents.size());

        if (!serialization->OpenRecord(
                MMTYH::Serialization::kRecordType,
                MMTYH::Serialization::kVersion)) {
            SKSE::log::error("Could not open MMTYH serialization record");
            return;
        }

        if (!serialization->WriteRecordData(&count, sizeof(count))) {
            SKSE::log::error("Could not write MMTYH entry count");
            return;
        }

        if (count && !serialization->WriteRecordData(
                residents.data(), static_cast<std::uint32_t>(count * sizeof(MMTYH::ActorData)))) {
            SKSE::log::error("Could not write MMTYH residents");
        }
    }

    void MigrateVersion1Entry(MMTYH::ActorData& entry)
    {
        // Version 1 had schedule fields but no dynamic Alias scheduler.
        entry.sleepSchedule.enabled = false;
        entry.workSchedule.enabled = false;
        entry.guardSchedule.enabled = false;
    }

    void LoadCallback(SKSE::SerializationInterface* serialization)
    {
        auto& database = MMTYH::Database::GetSingleton();
        database.Clear();

        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::uint32_t length = 0;
        while (serialization->GetNextRecordInfo(type, version, length)) {
            if (type != MMTYH::Serialization::kRecordType) {
                SKSE::log::warn("Skipping unknown serialization record {:08X}", type);
                continue;
            }
            if (version != MMTYH::Serialization::kVersion &&
                version != MMTYH::Serialization::kMealVersion &&
                version != MMTYH::Serialization::kNameVersion &&
                version != MMTYH::Serialization::kScheduleVersion &&
                version != MMTYH::Serialization::kLegacyVersion) {
                SKSE::log::error("Unsupported MMTYH serialization version {}", version);
                continue;
            }

            std::uint32_t count = 0;
            if (serialization->ReadRecordData(&count, sizeof(count)) != sizeof(count)) {
                SKSE::log::error("Could not read MMTYH entry count");
                return;
            }
            count = std::min<std::uint32_t>(count, MMTYH::kCapacity);

            for (std::uint32_t index = 0; index < count; ++index) {
                MMTYH::ActorData entry{};
                if (version == MMTYH::Serialization::kVersion) {
                    if (serialization->ReadRecordData(&entry, sizeof(entry)) != sizeof(entry)) {
                        SKSE::log::error("Could not read MMTYH entry {}", index);
                        return;
                    }
                } else if (version == MMTYH::Serialization::kMealVersion) {
                    ActorDataV4 old{};
                    if (serialization->ReadRecordData(&old, sizeof(old)) != sizeof(old)) {
                        SKSE::log::error("Could not read version 4 MMTYH entry {}", index);
                        return;
                    }
                    entry = UpgradeV4Entry(old);
                } else if (version == MMTYH::Serialization::kNameVersion) {
                    ActorDataV3 old{};
                    if (serialization->ReadRecordData(&old, sizeof(old)) != sizeof(old)) {
                        SKSE::log::error("Could not read version 3 MMTYH entry {}", index);
                        return;
                    }
                    entry = UpgradeV3Entry(old);
                } else {
                    LegacyActorData legacy{};
                    if (serialization->ReadRecordData(&legacy, sizeof(legacy)) != sizeof(legacy)) {
                        SKSE::log::error("Could not read legacy MMTYH entry {}", index);
                        return;
                    }
                    entry = UpgradeLegacyEntry(legacy);
                }

                if (version == MMTYH::Serialization::kLegacyVersion) {
                    MigrateVersion1Entry(entry);
                }

                database.RestoreEntry(entry);
            }
        }

        database.ResolveFormIDs(serialization);
        MMTYH::Scheduler::GetSingleton().InvalidateAllAppliedMasks();
        MMTYH::Scheduler::GetSingleton().ResetClockBaseline();
        SKSE::log::info("Loaded {} MMTYH entries", database.GetCount());
    }

    void RevertCallback(SKSE::SerializationInterface*)
    {
        MMTYH::Database::GetSingleton().Clear();
        MMTYH::Scheduler::GetSingleton().InvalidateAllAppliedMasks();
        MMTYH::Scheduler::GetSingleton().ResetClockBaseline();
    }
}

namespace MMTYH::Serialization
{
    void Install()
    {
        auto* serialization = SKSE::GetSerializationInterface();
        serialization->SetUniqueID(kUniqueID);
        serialization->SetSaveCallback(SaveCallback);
        serialization->SetLoadCallback(LoadCallback);
        serialization->SetRevertCallback(RevertCallback);
    }
}
