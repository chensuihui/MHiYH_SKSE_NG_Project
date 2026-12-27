#include "MMTYH/Scheduler.h"

#include "MMTYH/Database.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    constexpr std::uint16_t kMinutesPerDay = 24u * 60u;
    constexpr float kMinimumClockToleranceHours = 5.0F / 60.0F;

    [[nodiscard]] std::uint16_t ToMask(MMTYH::ActivityMask value) noexcept
    {
        return static_cast<std::uint16_t>(value);
    }

    struct DistancePriority
    {
        bool comparable{ false };
        double squaredDistance{ std::numeric_limits<double>::infinity() };
    };

    [[nodiscard]] DistancePriority CalculateDistancePriority(
        const RE::TESObjectREFR* reference,
        const RE::PlayerCharacter* player) noexcept
    {
        if (!reference || !player) {
            return {};
        }

        const auto* referenceCell = reference->GetParentCell();
        const auto* playerCell = player->GetParentCell();
        const auto* referenceWorldspace = reference->GetWorldspace();
        const auto* playerWorldspace = player->GetWorldspace();

        // Interior coordinates are comparable only inside the same Cell. Exterior
        // coordinates are comparable throughout the same Worldspace. Coordinates
        // from unrelated interiors/worldspaces must never be numerically compared.
        const bool sameCell = referenceCell && referenceCell == playerCell;
        const bool sameExteriorWorldspace =
            referenceWorldspace && referenceWorldspace == playerWorldspace;
        if (!sameCell && !sameExteriorWorldspace) {
            return {};
        }

        const auto referencePosition = reference->GetPosition();
        const auto playerPosition = player->GetPosition();
        const double dx =
            static_cast<double>(referencePosition.x) - static_cast<double>(playerPosition.x);
        const double dy =
            static_cast<double>(referencePosition.y) - static_cast<double>(playerPosition.y);
        const double dz =
            static_cast<double>(referencePosition.z) - static_cast<double>(playerPosition.z);
        const double squaredDistance = dx * dx + dy * dy + dz * dz;

        if (!std::isfinite(squaredDistance)) {
            return {};
        }

        return { true, squaredDistance };
    }
}

namespace MMTYH
{
    Scheduler& Scheduler::GetSingleton()
    {
        static Scheduler instance;
        return instance;
    }

    std::int32_t Scheduler::BuildChangeQueue(bool forceFullSync)
    {
        const auto clock = ReadClock();
        if (!clock) {
            SKSE::log::warn("Schedule dirty set was not rebuilt because RE::Calendar is unavailable");
            return 0;
        }

        // Database owns the authoritative resident, marker, and schedule data.
        // Snapshot once so one generation is calculated against one coherent view.
        const auto entries = Database::GetSingleton().MakeSnapshot();

        std::array<std::uint16_t, kCapacity> priorityOrder{};
        std::uint16_t priorityCount = 0;
        std::uint32_t generation = 0;

        {
            std::scoped_lock lock(_lock);
            generation = AdvanceGenerationUnlocked();
            _dirtySlots.reset();

            for (std::uint16_t slot = 0; slot < kCapacity; ++slot) {
                const auto& data = (*entries)[slot];
                auto& state = _states[slot];

				std::uint16_t desiredMask = 0;

				if (data.IsUsed()) {
					desiredMask = CalculateDesiredMask(data, clock->hourOfDay);
				}

				state.latestDesiredMask = desiredMask;

                if (forceFullSync && (data.IsUsed() || state.appliedMask != 0)) {
                    state.forceSyncGeneration = generation;
                }

                const bool forcePending = state.forceSyncGeneration != 0;

                // A Slot still being applied by an older generation is included even
                // when its pre-commit appliedMask currently matches the new target.
                // Its old commit can change appliedMask after this rebuild.
                const bool olderSlotInFlight =
                    state.inFlightGeneration != 0 && state.inFlightGeneration != generation;
                const bool needsChange = data.IsUsed() ?
                    (forcePending || state.dirty || !state.initialized || olderSlotInFlight ||
                     desiredMask != state.appliedMask) :
                    (state.appliedMask != 0 || olderSlotInFlight);

                state.dirty = needsChange;
                if (needsChange) {
                    _dirtySlots.set(slot);
                    priorityOrder[priorityCount++] = slot;
                }
            }
        }

        // Sample distance only for Slots that actually need work. This is done once
        // per rebuild and outside the Scheduler lock; Pop never queries positions.
        std::array<DistancePriority, kCapacity> distancePriorities{};
        const auto* player = RE::PlayerCharacter::GetSingleton();
        std::size_t comparableCount = 0;
        if (player) {
            auto& database = Database::GetSingleton();
            for (std::uint16_t index = 0; index < priorityCount; ++index) {
                const auto slot = priorityOrder[index];
                if (!(*entries)[slot].IsUsed()) {
                    continue;
                }

                auto priority =
                    CalculateDistancePriority(database.GetActorBySlot(slot), player);
                if (priority.comparable) {
                    ++comparableCount;
                }
                distancePriorities[slot] = priority;
            }
        }

        std::sort(
            priorityOrder.begin(),
            priorityOrder.begin() + priorityCount,
            [&](std::uint16_t leftSlot, std::uint16_t rightSlot) {
                const auto& left = distancePriorities[leftSlot];
                const auto& right = distancePriorities[rightSlot];

                if (left.comparable != right.comparable) {
                    return left.comparable;
                }

                if (left.comparable && left.squaredDistance != right.squaredDistance) {
                    return left.squaredDistance < right.squaredDistance;
                }

                // Stable deterministic fallback for different interiors, different
                // worldspaces, unresolved Actors, and exact distance ties.
                return leftSlot < rightSlot;
            });

        std::size_t dirtyCount = 0;
        bool installedPriorityOrder = false;
        {
            std::scoped_lock lock(_lock);
            dirtyCount = _dirtySlots.count();
            if (_scheduleGeneration == generation) {
                std::copy_n(priorityOrder.begin(), priorityCount, _priorityOrder.begin());
                _priorityCount = priorityCount;
                _priorityCursor = 0;
                _priorityGeneration = generation;
                installedPriorityOrder = true;
            }
        }

        if (installedPriorityOrder) {
            SKSE::log::debug(
                "Built schedule generation {} at {:.2f}: {} dirty slots, {} distance-ranked",
                generation,
                clock->hourOfDay,
                dirtyCount,
                comparableCount);
        } else {
            SKSE::log::debug(
                "Schedule generation {} was superseded while distance order was built",
                generation);
        }
        return static_cast<std::int32_t>(dirtyCount);
    }

    std::int32_t Scheduler::PopChangedSlot(std::int32_t expectedGeneration)
    {
        if (expectedGeneration <= 0) {
            return -1;
        }

        std::scoped_lock lock(_lock);
        if (static_cast<std::uint32_t>(expectedGeneration) != _scheduleGeneration) {
            return -1;
        }

        // Consume the generation-local player-distance snapshot first. Slots that
        // became clean after the rebuild are skipped through the authoritative bitset.
        if (_priorityGeneration == _scheduleGeneration) {
            while (_priorityCursor < _priorityCount) {
                const auto slot = _priorityOrder[_priorityCursor++];
                if (!_dirtySlots.test(slot)) {
                    continue;
                }

                _dirtySlots.reset(slot);
                _states[slot].inFlightGeneration = _scheduleGeneration;
                return static_cast<std::int32_t>(slot);
            }
        }

        // Safety fallback for a Slot re-dirtied after it was already popped, such
        // as a game-time boundary crossed during one atomic Papyrus Slot update.
        // Normal queue rebuilds use the distance-ranked path above.
        for (std::uint16_t slot = 0; slot < kCapacity; ++slot) {
            if (!_dirtySlots.test(slot)) {
                continue;
            }

            _dirtySlots.reset(slot);
            _states[slot].inFlightGeneration = _scheduleGeneration;
            return static_cast<std::int32_t>(slot);
        }
        return -1;
    }

    std::int32_t Scheduler::GetLatestDesiredMask(std::int32_t slot)
    {
        const auto desiredMask = CalculateLatestDesiredMaskForSlot(slot);
        if (!desiredMask) {
            return -1;
        }

        std::scoped_lock lock(_lock);
        _states[static_cast<std::size_t>(slot)].latestDesiredMask = *desiredMask;
        return *desiredMask;
    }

    std::int32_t Scheduler::GetChangedMask(
        std::int32_t slot,
        std::int32_t desiredMask,
        std::int32_t workGeneration) const
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity) ||
            desiredMask < 0 || desiredMask > kAllActivityMask ||
            workGeneration <= 0) {
            return -1;
        }

        std::scoped_lock lock(_lock);
        const auto& state = _states[static_cast<std::size_t>(slot)];
        const auto generation = static_cast<std::uint32_t>(workGeneration);

        if (!state.initialized ||
            (state.forceSyncGeneration != 0 && generation >= state.forceSyncGeneration)) {
            return kAllActivityMask;
        }

        return static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(desiredMask) ^ state.appliedMask);
    }

    std::int32_t Scheduler::GetCommittedAppliedMask(std::int32_t slot) const
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity)) {
            return -1;
        }

        std::scoped_lock lock(_lock);
        return _states[static_cast<std::size_t>(slot)].appliedMask;
    }

    std::int32_t Scheduler::GetGeneration() const
    {
        std::scoped_lock lock(_lock);
        return static_cast<std::int32_t>(_scheduleGeneration);
    }

    bool Scheduler::HasPendingChanges(std::int32_t expectedGeneration) const
    {
        if (expectedGeneration <= 0) {
            return false;
        }

        std::scoped_lock lock(_lock);
        return static_cast<std::uint32_t>(expectedGeneration) == _scheduleGeneration &&
            _dirtySlots.any();
    }

    bool Scheduler::CommitAppliedMask(
        std::int32_t slot,
        std::int32_t appliedMask,
        std::int32_t workGeneration)
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity) ||
            appliedMask < 0 || appliedMask > kAllActivityMask ||
            workGeneration <= 0) {
            return false;
        }

        // Recheck the schedule after asynchronous alias updates.
        const auto latestDesiredMask = CalculateLatestDesiredMaskForSlot(slot);

        {
            std::scoped_lock lock(_lock);
            auto& state = _states[static_cast<std::size_t>(slot)];
            const auto generation = static_cast<std::uint32_t>(workGeneration);

            state.appliedMask = static_cast<std::uint16_t>(appliedMask);
            state.initialized = true;

            if (latestDesiredMask) {
                state.latestDesiredMask = *latestDesiredMask;
            }

            if (state.inFlightGeneration == generation) {
                state.inFlightGeneration = 0;
            }

            if (state.forceSyncGeneration != 0 && generation >= state.forceSyncGeneration) {
                state.forceSyncGeneration = 0;
            }

            const bool forcePending = state.forceSyncGeneration != 0;
            state.dirty = forcePending || state.latestDesiredMask != state.appliedMask;
            if (state.dirty) {
                _dirtySlots.set(static_cast<std::size_t>(slot));
            } else {
                _dirtySlots.reset(static_cast<std::size_t>(slot));
            }
        }
        return true;
    }

    void Scheduler::RejectChange(std::int32_t slot, std::int32_t workGeneration)
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity) ||
            workGeneration <= 0) {
            return;
        }

        std::scoped_lock lock(_lock);
        auto& state = _states[static_cast<std::size_t>(slot)];
        const auto generation = static_cast<std::uint32_t>(workGeneration);
        if (state.inFlightGeneration == generation) {
            state.inFlightGeneration = 0;
        }

        // Do not immediately reinsert a failure from the same generation: that
        // would create an unbounded retry loop in one Papyrus batch. A later
        // refresh/retry rebuild sees state.dirty and queues it again. If a newer
        // generation already queued this Slot, preserve that bit.
        state.dirty = true;
    }

    void Scheduler::MarkDirty(std::uint16_t slot)
    {
        if (slot >= kCapacity) {
            return;
        }

        std::scoped_lock lock(_lock);
        (void)AdvanceGenerationUnlocked();
        _states[slot].dirty = true;
        _dirtySlots.set(slot);
    }

    void Scheduler::ClearSlot(std::uint16_t slot)
    {
        if (slot >= kCapacity) {
            return;
        }

        std::scoped_lock lock(_lock);
        (void)AdvanceGenerationUnlocked();
        _states[slot] = {};
        _dirtySlots.reset(slot);
    }

    void Scheduler::InvalidateAllAppliedMasks()
    {
        std::scoped_lock lock(_lock);
        const auto generation = AdvanceGenerationUnlocked();
        _dirtySlots.reset();
        for (auto& state : _states) {
            state.initialized = false;
            state.dirty = true;
            state.latestDesiredMask = 0;
            state.forceSyncGeneration = generation;
            state.inFlightGeneration = 0;
        }
    }

    void Scheduler::ResetRuntime()
    {
        std::scoped_lock lock(_lock);
        _states = {};
        _dirtySlots.reset();
        _priorityOrder = {};
        _priorityCount = 0;
        _priorityCursor = 0;
        _priorityGeneration = 0;
        _scheduleGeneration = 0;
        _clockBaseline = {};
    }

    std::uint32_t Scheduler::AdvanceGenerationUnlocked() noexcept
    {
        // Papyrus Int is signed 32-bit. Keep generations positive and reserve
        // zero as "no generation". Wraparound requires billions of mutations.
        constexpr std::uint32_t kMaxPapyrusGeneration = 0x7FFFFFFFu;
        if (_scheduleGeneration >= kMaxPapyrusGeneration) {
            _scheduleGeneration = 1;
            for (auto& state : _states) {
                if (state.forceSyncGeneration != 0) {
                    state.forceSyncGeneration = 1;
                }
                state.inFlightGeneration = 0;
            }
        } else {
            ++_scheduleGeneration;
        }

        // A distance order is valid only for the exact generation and player
        // position from which it was constructed. BuildChangeQueue fills it again.
        _priorityCount = 0;
        _priorityCursor = 0;
        _priorityGeneration = 0;
        return _scheduleGeneration;
    }

    std::optional<std::uint16_t> Scheduler::CalculateLatestDesiredMaskForSlot(
        std::int32_t slot) const
    {
        if (slot < 0 || slot >= static_cast<std::int32_t>(kCapacity)) {
            return std::nullopt;
        }

        const auto clock = ReadClock();
        if (!clock) {
            return std::nullopt;
        }

        const auto data = Database::GetSingleton().GetEntryBySlot(slot);
		if (!data) {
			return std::uint16_t{ 0 };
		}

		return CalculateDesiredMask(*data, clock->hourOfDay);
    }

    float Scheduler::GetHoursUntilNextBoundary() const
    {
        const auto clock = ReadClock();
        if (!clock) {
            return -1.0F;
        }

        const auto entries = Database::GetSingleton().MakeSnapshot();
        std::uint16_t nearestMinutes = std::numeric_limits<std::uint16_t>::max();

        const auto inspectSchedule = [&](const MarkerData& marker, const Schedule& schedule) {
            if (!marker.IsSet() || !schedule.enabled) {
                return;
            }

            const auto startMinute = static_cast<std::uint16_t>(schedule.startHour * 60u);
            const auto endMinute = static_cast<std::uint16_t>(
                schedule.endHour == 24 ? 0u : schedule.endHour * 60u);

            nearestMinutes = std::min(
                nearestMinutes,
                MinutesUntilBoundary(clock->minuteOfDay, startMinute));
            nearestMinutes = std::min(
                nearestMinutes,
                MinutesUntilBoundary(clock->minuteOfDay, endMinute));
        };

        for (const auto& data : *entries) {
            if (!data.IsUsed()) {
                continue;
            }

            inspectSchedule(data.breakfast, data.breakfastSchedule);
            inspectSchedule(data.lunch, data.lunchSchedule);
            inspectSchedule(data.dinner, data.dinnerSchedule);
            inspectSchedule(data.sleep, data.sleepSchedule);
            inspectSchedule(data.work, data.workSchedule);
            inspectSchedule(data.guard, data.guardSchedule);
            inspectSchedule(data.guard, data.passiveGuardSchedule);
        }

        if (nearestMinutes == std::numeric_limits<std::uint16_t>::max()) {
            return -1.0F;
        }

        return static_cast<float>(nearestMinutes) / 60.0F;
    }

    bool Scheduler::PollGameTimeDiscontinuity()
    {
        const auto clock = ReadClock();
        if (!clock) {
            return false;
        }

        const auto realNow = std::chrono::steady_clock::now();

        std::scoped_lock lock(_lock);
        if (!_clockBaseline.initialized) {
            _clockBaseline.initialized = true;
            _clockBaseline.absoluteGameDays = clock->absoluteGameDays;
            _clockBaseline.timescale = clock->timescale;
            _clockBaseline.realTime = realNow;
            return false;
        }

        const auto realSeconds = std::chrono::duration<float>(
            realNow - _clockBaseline.realTime).count();
        const float actualGameHours =
            (clock->absoluteGameDays - _clockBaseline.absoluteGameDays) * 24.0F;
        const float averageTimescale =
            std::max(0.0F, (_clockBaseline.timescale + clock->timescale) * 0.5F);
        const float expectedGameHours = realSeconds * averageTimescale / 3600.0F;

        // Five game minutes plus proportional jitter is intentionally tolerant of
        // frame hitches and timescale changes. Menu pauses may produce a harmless
        // extra resync, while direct GameHour edits and wait/sleep jumps are detected.
        const float tolerance = std::max(
            kMinimumClockToleranceHours,
            std::abs(expectedGameHours) * 0.50F + (2.0F / 60.0F));

        const bool movedBackwards = actualGameHours < -(1.0F / 60.0F);
        const bool movedUnexpectedly =
            std::abs(actualGameHours - expectedGameHours) > tolerance;
        const bool discontinuity = movedBackwards || movedUnexpectedly;

        _clockBaseline.absoluteGameDays = clock->absoluteGameDays;
        _clockBaseline.timescale = clock->timescale;
        _clockBaseline.realTime = realNow;

        if (discontinuity) {
            SKSE::log::debug(
                "Detected game-time discontinuity: actual {:.3f}h, expected {:.3f}h",
                actualGameHours,
                expectedGameHours);
        }
        return discontinuity;
    }

    void Scheduler::ResetClockBaseline()
    {
        std::scoped_lock lock(_lock);
        _clockBaseline = {};
    }

    bool Scheduler::MaskContains(std::int32_t mask, std::int32_t flag) noexcept
    {
        if (mask < 0 || flag <= 0 || flag > kAllActivityMask) {
            return false;
        }
        return (mask & flag) == flag;
    }

    std::optional<Scheduler::ClockSnapshot> Scheduler::ReadClock() noexcept
    {
        const auto* calendar = RE::Calendar::GetSingleton();
        if (!calendar) {
            return std::nullopt;
        }

        float hour = calendar->GetHour();
        if (!std::isfinite(hour)) {
            return std::nullopt;
        }

        hour = std::fmod(hour, 24.0F);
        if (hour < 0.0F) {
            hour += 24.0F;
        }

        const auto minuteOfDay = static_cast<std::uint16_t>(
            std::clamp(std::floor(hour * 60.0F), 0.0F, 1439.0F));

        return ClockSnapshot{
            calendar->GetCurrentGameTime(),
            hour,
            std::max(0.0F, calendar->GetTimescale()),
            minuteOfDay
        };
    }

    bool Scheduler::IsScheduleActive(
        const Schedule& schedule,
        float currentHour) noexcept
    {
        if (!schedule.enabled) {
            return false;
        }

        const auto start = static_cast<float>(schedule.startHour);
        const auto end = schedule.endHour == 24 ? 24.0F :
            static_cast<float>(schedule.endHour);

        if (schedule.startHour < schedule.endHour) {
            return currentHour >= start && currentHour < end;
        }

        // Cross-midnight range, for example 22:00-07:00.
        return currentHour >= start || currentHour < end;
    }

    std::uint16_t Scheduler::CalculateDesiredMask(
        const ActorData& data,
        float currentHour) noexcept
    {
        if (!data.IsUsed()) {
            return 0;
        }

        // Exactly one package alias is active at a time. The recurring priority is:
        // Breakfast > Lunch > Dinner > Sleep > Work > Passive Guard > Active Guard > Home.
        if (data.breakfast.IsSet() && IsScheduleActive(data.breakfastSchedule, currentHour)) {
            return ToMask(ActivityMask::kBreakfast);
        }
        if (data.lunch.IsSet() && IsScheduleActive(data.lunchSchedule, currentHour)) {
            return ToMask(ActivityMask::kLunch);
        }
        if (data.dinner.IsSet() && IsScheduleActive(data.dinnerSchedule, currentHour)) {
            return ToMask(ActivityMask::kDinner);
        }
        if (data.sleep.IsSet() && IsScheduleActive(data.sleepSchedule, currentHour)) {
            return ToMask(ActivityMask::kSleep);
        }
        if (data.work.IsSet() && IsScheduleActive(data.workSchedule, currentHour)) {
            return ToMask(ActivityMask::kWork);
        }
        if (data.guard.IsSet() && IsScheduleActive(data.passiveGuardSchedule, currentHour)) {
            return ToMask(ActivityMask::kPassiveGuard);
        }
        if (data.guard.IsSet() && IsScheduleActive(data.guardSchedule, currentHour)) {
            return ToMask(ActivityMask::kGuard);
        }
        if (data.home.IsSet() && data.homeSchedule.enabled) {
            return ToMask(ActivityMask::kHome);
        }

        return 0;
    }

    std::uint16_t Scheduler::MinutesUntilBoundary(
        std::uint16_t nowMinute,
        std::uint16_t boundaryMinute) noexcept
    {
        const auto delta = static_cast<std::uint16_t>(
            (boundaryMinute + kMinutesPerDay - nowMinute) % kMinutesPerDay);
        return delta == 0 ? kMinutesPerDay : delta;
    }
}
