#pragma once

#include <SKSE/SKSE.h>

namespace MMTYH::Serialization
{
    inline constexpr std::uint32_t kUniqueID = 'MYHM';
    inline constexpr std::uint32_t kRecordType = 'DATA';
    inline constexpr std::uint32_t kLegacyVersion = 1;
    inline constexpr std::uint32_t kScheduleVersion = 2;
    inline constexpr std::uint32_t kNameVersion = 3;
    inline constexpr std::uint32_t kMealVersion = 4;
    inline constexpr std::uint32_t kVersion = 5;

    void Install();
}
