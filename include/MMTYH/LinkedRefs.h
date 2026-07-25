#pragma once

#include <RE/Skyrim.h>

namespace MMTYH::LinkedRefs
{
    bool Set(
        RE::TESObjectREFR* owner,
        RE::BGSKeyword* keyword,
        RE::TESObjectREFR* target);

    bool Clear(RE::TESObjectREFR* owner, RE::BGSKeyword* keyword);

    void RepairAll();
}
