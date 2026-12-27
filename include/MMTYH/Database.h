#pragma once

#include "MMTYH/Types.h"

#include <SKSE/SKSE.h>

#include <array>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>

namespace MMTYH
{
    class Database final
    {
    public:
        static Database& GetSingleton();

        std::int32_t Register(RE::Actor* actor, std::string_view fullName);
        bool Unregister(RE::Actor* actor);

        [[nodiscard]] bool IsRegistered(const RE::Actor* actor) const;
        [[nodiscard]] std::int32_t GetSlot(const RE::Actor* actor) const;
        [[nodiscard]] std::uint32_t GetCount() const;
        [[nodiscard]] RE::Actor* GetActorBySlot(std::int32_t slot) const;
        [[nodiscard]] std::string GetResidentNameBySlot(std::int32_t slot) const;
        [[nodiscard]] std::int32_t GetNextUsedSlot(
            std::int32_t afterSlot,
            std::string_view nameFilter) const;
        [[nodiscard]] std::optional<ActorData> GetEntryBySlot(std::int32_t slot) const;

        using SnapshotData = std::array<ActorData, kCapacity>;

        // ActorData is intentionally large because every resident owns several
        // marker transforms and schedules. Returning SnapshotData by value would
        // place roughly 450 KiB in the caller's stack frame. Keep coherent
        // snapshots on the heap instead.
        [[nodiscard]] std::unique_ptr<SnapshotData> MakeSnapshot() const;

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
        bool SetScheduleEnabled(RE::Actor* actor, MarkerKind kind, bool enabled);

        // Atomic MCM Apply operation. All values are validated before any
        // schedule is changed. guardEnabled is Passive OR Active and must match
        // whether the dialogue-owned shared Guard marker exists. MCM selects the
        // mode but cannot create or remove that location. Existing radii are preserved.
        bool SetActivitySchedules(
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
            std::uint8_t guardEndHour);

        // 0 = Guard location disabled, 1 = passive Guard, 2 = active Guard.
        // MCM switches only between modes 1 and 2. Mode 0 is reserved for
        // dialogue removal of the Guard location.
        bool SetGuardMode(RE::Actor* actor, std::uint8_t mode);

        // MCM Restore Defaults operation.
        bool ResetActivitySchedules(RE::Actor* actor);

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
        [[nodiscard]] static RE::Actor* ResolveActor(RE::FormID actorReferenceID);
        [[nodiscard]] static std::string ReadResidentName(const ActorData& data);
        static void StoreResidentName(ActorData& data, std::string_view name);
        [[nodiscard]] static bool IsValidSchedule(
            std::uint8_t startHour,
            std::uint8_t endHour,
            float radius) noexcept;

        mutable std::shared_mutex _lock;
        std::array<ActorData, kCapacity> _entries{};
        // Actor resolution is a runtime-only cache and is never serialized.
        mutable std::array<RE::Actor*, kCapacity> _runtimeActors{};
    };
}
