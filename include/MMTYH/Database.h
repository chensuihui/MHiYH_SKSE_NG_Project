#pragma once

#include "MMTYH/Types.h"

#include <SKSE/SKSE.h>

#include <array>
#include <shared_mutex>

namespace MMTYH
{
    class Database final
    {
    public:
        static Database& GetSingleton();

        std::int32_t Register(RE::Actor* actor);
        bool Unregister(RE::Actor* actor);

        [[nodiscard]] bool IsRegistered(const RE::Actor* actor) const;
        [[nodiscard]] std::int32_t GetSlot(const RE::Actor* actor) const;
        [[nodiscard]] std::uint32_t GetCount() const;

        bool SetMarker(RE::Actor* actor, MarkerKind kind, RE::TESObjectREFR* marker);
        bool ClearMarker(RE::Actor* actor, MarkerKind kind);
        [[nodiscard]] RE::TESObjectREFR* GetMarker(const RE::Actor* actor, MarkerKind kind) const;
        [[nodiscard]] bool HasMarker(const RE::Actor* actor, MarkerKind kind) const;

        bool SetSchedule(
            RE::Actor* actor,
            MarkerKind kind,
            std::uint8_t startHour,
            std::uint8_t endHour,
            bool enabled,
            float radius);
        [[nodiscard]] Schedule GetSchedule(const RE::Actor* actor, MarkerKind kind) const;

        [[nodiscard]] bool AreHomePackagesAllowed(const RE::Actor* actor) const;

        void Clear();
        bool ResolveFormIDs(SKSE::SerializationInterface* serialization);

        template <class Callback>
        void ForEachUsed(Callback&& callback) const
        {
            std::shared_lock lock(_lock);
            for (const auto& entry : _entries) {
                if (entry.IsUsed()) {
                    callback(entry);
                }
            }
        }

        bool RestoreEntry(const ActorData& data);

    private:
        Database() = default;

        [[nodiscard]] ActorData* FindUnlocked(RE::FormID actorID);
        [[nodiscard]] const ActorData* FindUnlocked(RE::FormID actorID) const;
        [[nodiscard]] static MarkerData* SelectMarker(ActorData& data, MarkerKind kind);
        [[nodiscard]] static const MarkerData* SelectMarker(const ActorData& data, MarkerKind kind);
        [[nodiscard]] static Schedule* SelectSchedule(ActorData& data, MarkerKind kind);
        [[nodiscard]] static const Schedule* SelectSchedule(const ActorData& data, MarkerKind kind);

        mutable std::shared_mutex _lock;
        std::array<ActorData, kCapacity> _entries{};
    };
}
