#pragma once

#include <RE/Skyrim.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace MMTYH
{
    inline constexpr std::uint16_t kCapacity = 1000;
    inline constexpr std::uint16_t kInvalidSlot = 0xFFFF;
    inline constexpr std::size_t kResidentNameCapacity = 128;

    enum class MarkerKind : std::uint8_t
    {
        kHome = 0,
        kSleep = 1,
        kWork = 2,
        kGuard = 3,
        kBreakfast = 4,
        kLunch = 5,
        kDinner = 6,
        // Shares MarkerData::guard with kGuard, but owns an independent
        // non-aggressive schedule and quest alias.
        kPassiveGuard = 7
    };

    enum class ActivityMask : std::uint16_t
    {
        kNone = 0,
        kHome = 1u << 0,
        kSleep = 1u << 1,
        kWork = 1u << 2,
        kGuard = 1u << 3,
        kBreakfast = 1u << 4,
        kLunch = 1u << 5,
        kDinner = 1u << 6,
        kPassiveGuard = 1u << 7
    };

    inline constexpr std::uint16_t kAllActivityMask =
        static_cast<std::uint16_t>(ActivityMask::kHome) |
        static_cast<std::uint16_t>(ActivityMask::kSleep) |
        static_cast<std::uint16_t>(ActivityMask::kWork) |
        static_cast<std::uint16_t>(ActivityMask::kGuard) |
        static_cast<std::uint16_t>(ActivityMask::kBreakfast) |
        static_cast<std::uint16_t>(ActivityMask::kLunch) |
        static_cast<std::uint16_t>(ActivityMask::kDinner) |
        static_cast<std::uint16_t>(ActivityMask::kPassiveGuard);

    struct Schedule
    {
        std::uint8_t startHour{ 0 };
        std::uint8_t endHour{ 24 };
        bool enabled{ true };
        std::uint8_t reserved{ 0 };
        float radius{ 1024.0F };
    };

    inline constexpr Schedule kDefaultHomeSchedule{ 0, 24, true, 0, 1024.0F };
    inline constexpr Schedule kDefaultBreakfastSchedule{ 7, 8, false, 0, 256.0F };
    inline constexpr Schedule kDefaultLunchSchedule{ 12, 13, false, 0, 256.0F };
    inline constexpr Schedule kDefaultDinnerSchedule{ 18, 19, false, 0, 256.0F };
    inline constexpr Schedule kDefaultSleepSchedule{ 22, 7, false, 0, 256.0F };
    inline constexpr Schedule kDefaultWorkSchedule{ 9, 17, false, 0, 512.0F };
    inline constexpr Schedule kDefaultGuardSchedule{ 7, 22, false, 0, 512.0F };
    inline constexpr Schedule kDefaultPassiveGuardSchedule{ 7, 22, false, 0, 512.0F };

    struct MarkerData
    {
        RE::FormID referenceID{ 0 };
        RE::FormID cellID{ 0 };
        RE::FormID worldspaceID{ 0 };
        RE::NiPoint3 position{};
        RE::NiPoint3 angle{};

        [[nodiscard]] bool IsSet() const noexcept { return referenceID != 0; }
        void Clear() noexcept { *this = {}; }
    };

    struct ActorData
    {
        RE::FormID actorReferenceID{ 0 };
        RE::FormID actorBaseID{ 0 };
        std::uint16_t slot{ kInvalidSlot };
        std::uint16_t flags{ 0 };

        MarkerData home{};
        MarkerData sleep{};
        MarkerData work{};
        MarkerData guard{};
        MarkerData breakfast{};
        MarkerData lunch{};
        MarkerData dinner{};

        Schedule homeSchedule{ kDefaultHomeSchedule };
        Schedule sleepSchedule{ kDefaultSleepSchedule };
        Schedule workSchedule{ kDefaultWorkSchedule };
        // Existing guardSchedule remains the aggressive/active guard mode.
        Schedule guardSchedule{ kDefaultGuardSchedule };
        Schedule passiveGuardSchedule{ kDefaultPassiveGuardSchedule };
        Schedule breakfastSchedule{ kDefaultBreakfastSchedule };
        Schedule lunchSchedule{ kDefaultLunchSchedule };
        Schedule dinnerSchedule{ kDefaultDinnerSchedule };

        // UTF-8 full name captured by Papyrus from the actor's base record
        // when Set Home registers the resident. The DLL persists this value and
        // never reconstructs it from Actor or Alias display state during reads.
        std::array<char, kResidentNameCapacity> fullName{};

        [[nodiscard]] bool IsUsed() const noexcept
        {
            return actorReferenceID != 0 && slot != kInvalidSlot;
        }
    };
}
