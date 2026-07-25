#pragma once

#include <SKSE/SKSE.h>

namespace MMTYH::Serialization
{
    inline constexpr std::uint32_t kUniqueID = 'MYHM';
    inline constexpr std::uint32_t kRecordType = 'DATA';
    inline constexpr std::uint32_t kVersion = 1;

    void Install();
}

