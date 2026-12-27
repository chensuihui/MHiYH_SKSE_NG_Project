#pragma once

#include <SKSE/SKSE.h>

#if !defined(MMTYH_VERSION_MAJOR) || !defined(MMTYH_VERSION_MINOR) || \
    !defined(MMTYH_VERSION_PATCH) || !defined(MMTYH_VERSION_TWEAK)
#    error "MHiYH version macros must be supplied by CMake"
#endif

namespace MMTYH
{
    inline constexpr auto kPluginName = "MHiYH";
    inline constexpr REL::Version kPluginVersion{
        MMTYH_VERSION_MAJOR,
        MMTYH_VERSION_MINOR,
        MMTYH_VERSION_PATCH,
        MMTYH_VERSION_TWEAK
    };
}
