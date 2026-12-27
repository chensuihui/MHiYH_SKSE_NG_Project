#pragma once

#include "MMTYH/Types.h"

#include <array>
#include <bitset>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>

namespace MMTYH
{
    class Scheduler final
    {
    public:
        static Scheduler& GetSingleton();

        // Rebuilds dirtySlots from the authoritative Database schedules and the
        // current RE::Calendar time. Dirty Slots in the player's comparable space
        // are ordered from nearest to farthest using one position snapshot. Every
        // rebuild advances scheduleGeneration, invalidating any older Papyrus batch
        // after its current Slot completes.
        [[nodiscard]] std::int32_t BuildChangeQueue(bool forceFullSync);

        // Pops one deduplicated dirty Slot in generation-local distance order only
        // when expectedGeneration still matches. A bitset fallback prevents a Slot
        // re-dirtied after its first Pop from being lost.
        [[nodiscard]] std::int32_t PopChangedSlot(std::int32_t expectedGeneration);

        // Recomputes the target directly from authoritative schedule data and the
        // latest game clock. No desired state stored in a queue item is trusted.
        [[nodiscard]] std::int32_t GetLatestDesiredMask(std::int32_t slot);

        // Computes the operations required to move from committed appliedMask to
        // the caller's freshly-read desiredMask. A pending full sync returns all
        // eight flags for a batch new enough to satisfy that request.
        [[nodiscard]] std::int32_t GetChangedMask(
            std::int32_t slot,
            std::int32_t desiredMask,
            std::int32_t workGeneration) const;

        [[nodiscard]] std::int32_t GetCommittedAppliedMask(std::int32_t slot) const;
        [[nodiscard]] std::int32_t GetGeneration() const;
        [[nodiscard]] bool HasPendingChanges(std::int32_t expectedGeneration) const;

        // Papyrus calls Commit only after every Alias operation for this Slot has
        // completed successfully. The committed mask records actual Alias state,
        // even when the batch became stale while that Slot was being processed.
        bool CommitAppliedMask(
            std::int32_t slot,
            std::int32_t appliedMask,
            std::int32_t workGeneration);
        void RejectChange(std::int32_t slot, std::int32_t workGeneration);

        // Database mutations invalidate the current batch immediately while
        // preserving every already-dirty Slot in the deduplicated bitset.
        void MarkDirty(std::uint16_t slot);
        void ClearSlot(std::uint16_t slot);
        void InvalidateAllAppliedMasks();
        void ResetRuntime();

        // Returns game hours until the nearest enabled optional schedule boundary.
        // Returns -1 when no configured dynamic schedule needs a game-time alarm.
        [[nodiscard]] float GetHoursUntilNextBoundary() const;

        // Scheme B: called by one low-frequency real-time Papyrus OnUpdate health check.
        // It compares Calendar progress with steady-clock progress and returns true once
        // after a backward jump or a material forward discontinuity.
        [[nodiscard]] bool PollGameTimeDiscontinuity();
        void ResetClockBaseline();

        [[nodiscard]] static bool MaskContains(std::int32_t mask, std::int32_t flag) noexcept;

    private:
        Scheduler() = default;

        struct RuntimeState
        {
            // The only native record of Alias state that Papyrus has confirmed.
            std::uint16_t appliedMask{ 0 };

            // A cache for diagnostics and post-commit convergence checks. Calls to
            // GetLatestDesiredMask always recalculate this from Database + Calendar.
            std::uint16_t latestDesiredMask{ 0 };

            bool initialized{ false };
            bool dirty{ true };

            // Non-zero until a successful Slot commit from this generation or a
            // newer generation has completed the requested eight-Alias full sync.
            std::uint32_t forceSyncGeneration{ 0 };

            // Generation of the Slot currently owned by Papyrus, if any.
            std::uint32_t inFlightGeneration{ 0 };
        };

        struct ClockSnapshot
        {
            float absoluteGameDays{ 0.0F };
            float hourOfDay{ 0.0F };
            float timescale{ 0.0F };
            std::uint16_t minuteOfDay{ 0 };
        };

        struct ClockBaseline
        {
            bool initialized{ false };
            float absoluteGameDays{ 0.0F };
            float timescale{ 0.0F };
            std::chrono::steady_clock::time_point realTime{};
        };

        [[nodiscard]] static std::optional<ClockSnapshot> ReadClock() noexcept;
        [[nodiscard]] static bool IsScheduleActive(
            const Schedule& schedule,
            float currentHour) noexcept;
        [[nodiscard]] static std::uint16_t CalculateDesiredMask(
            const ActorData& data,
            float currentHour) noexcept;
        [[nodiscard]] static std::uint16_t MinutesUntilBoundary(
            std::uint16_t nowMinute,
            std::uint16_t boundaryMinute) noexcept;

        [[nodiscard]] std::uint32_t AdvanceGenerationUnlocked() noexcept;
        [[nodiscard]] std::optional<std::uint16_t> CalculateLatestDesiredMaskForSlot(
            std::int32_t slot) const;

        mutable std::mutex _lock;
        std::array<RuntimeState, kCapacity> _states{};
        // Dirty membership remains authoritative and deduplicated. The fixed
        // priority array is only a generation-local traversal order built from
        // one player/NPC distance snapshot.
        std::bitset<kCapacity> _dirtySlots{};
        std::array<std::uint16_t, kCapacity> _priorityOrder{};
        std::uint16_t _priorityCount{ 0 };
        std::uint16_t _priorityCursor{ 0 };
        std::uint32_t _priorityGeneration{ 0 };
        std::uint32_t _scheduleGeneration{ 0 };
        ClockBaseline _clockBaseline{};
    };
}
