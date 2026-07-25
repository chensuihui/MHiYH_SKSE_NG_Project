#include "MMTYH/Serialization.h"

#include "MMTYH/Database.h"

#include <algorithm>

namespace
{
    void SaveCallback(SKSE::SerializationInterface* serialization)
    {
        auto& database = MMTYH::Database::GetSingleton();
        const auto count = database.GetCount();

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

        database.ForEachUsed([serialization](const MMTYH::ActorData& entry) {
            if (!serialization->WriteRecordData(&entry, sizeof(entry))) {
                SKSE::log::error("Could not write MMTYH entry for {:08X}", entry.actorReferenceID);
            }
        });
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
            if (version != MMTYH::Serialization::kVersion) {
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
                if (serialization->ReadRecordData(&entry, sizeof(entry)) != sizeof(entry)) {
                    SKSE::log::error("Could not read MMTYH entry {}", index);
                    return;
                }
                database.RestoreEntry(entry);
            }
        }

        database.ResolveFormIDs(serialization);
        SKSE::log::info("Loaded {} MMTYH entries", database.GetCount());
    }

    void RevertCallback(SKSE::SerializationInterface*)
    {
        MMTYH::Database::GetSingleton().Clear();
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
