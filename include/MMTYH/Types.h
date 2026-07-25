#pragma once

#include <RE/Skyrim.h>

#include <array>
#include <cstdint>

namespace MMTYH
{
    inline constexpr std::uint16_t kCapacity = 1000;
    inline constexpr std::uint16_t kInvalidSlot = 0xFFFF;

    enum class MarkerKind : std::uint8_t
    {
        kHome = 0,
        kSleep = 1,
        kWork = 2,
        kGuard = 3
    };

    struct Schedule
    {
        std::uint8_t startHour{ 0 };
        std::uint8_t endHour{ 24 };
        bool enabled{ true };
        std::uint8_t reserved{ 0 };
        float radius{ 1024.0F };
    };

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

        Schedule homeSchedule{ 0, 24, true, 0, 1024.0F };
        Schedule sleepSchedule{ 22, 7, true, 0, 256.0F };
        Schedule workSchedule{ 9, 17, true, 0, 512.0F };
        Schedule guardSchedule{ 7, 22, true, 0, 512.0F };

        [[nodiscard]] bool IsUsed() const noexcept
        {
            return actorReferenceID != 0 && slot != kInvalidSlot;
        }
    };
}

