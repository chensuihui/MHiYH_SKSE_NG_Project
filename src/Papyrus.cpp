#include "MMTYH/Papyrus.h"

#include "MMTYH/Database.h"
#include "MMTYH/LinkedRefs.h"

#include <optional>

namespace
{
    constexpr auto kScriptName = "MMTYHNative";

    std::optional<MMTYH::MarkerKind> ToMarkerKind(std::int32_t value)
    {
        if (value < 0 || value > 3) {
            return std::nullopt;
        }
        return static_cast<MMTYH::MarkerKind>(value);
    }

    std::int32_t RegisterActor(RE::StaticFunctionTag*, RE::Actor* actor)
    {
        return MMTYH::Database::GetSingleton().Register(actor);
    }

    bool UnregisterActor(RE::StaticFunctionTag*, RE::Actor* actor)
    {
        return MMTYH::Database::GetSingleton().Unregister(actor);
    }

    bool IsRegistered(RE::StaticFunctionTag*, RE::Actor* actor)
    {
        return MMTYH::Database::GetSingleton().IsRegistered(actor);
    }

    std::int32_t GetSlot(RE::StaticFunctionTag*, RE::Actor* actor)
    {
        return MMTYH::Database::GetSingleton().GetSlot(actor);
    }

    std::int32_t GetRegisteredCount(RE::StaticFunctionTag*)
    {
        return static_cast<std::int32_t>(MMTYH::Database::GetSingleton().GetCount());
    }

    bool SetMarker(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        std::int32_t kind,
        RE::TESObjectREFR* marker)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed && MMTYH::Database::GetSingleton().SetMarker(actor, *parsed, marker);
    }

    bool SetMarkerLink(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        std::int32_t kind,
        RE::TESObjectREFR* marker,
        RE::BGSKeyword* keyword)
    {
        const auto parsed = ToMarkerKind(kind);
        if (!parsed || !actor || !marker || !keyword) {
            return false;
        }

        if (!MMTYH::Database::GetSingleton().SetMarker(actor, *parsed, marker)) {
            return false;
        }
        if (MMTYH::LinkedRefs::Set(actor, keyword, marker)) {
            return true;
        }

        MMTYH::Database::GetSingleton().ClearMarker(actor, *parsed);
        return false;
    }

    bool ClearMarker(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed && MMTYH::Database::GetSingleton().ClearMarker(actor, *parsed);
    }

    bool ClearMarkerLink(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        std::int32_t kind,
        RE::BGSKeyword* keyword)
    {
        const auto parsed = ToMarkerKind(kind);
        if (!parsed || !actor || !keyword) {
            return false;
        }

        const auto linkCleared = MMTYH::LinkedRefs::Clear(actor, keyword);
        const auto markerCleared =
            MMTYH::Database::GetSingleton().ClearMarker(actor, *parsed);
        return linkCleared && markerCleared;
    }

    RE::TESObjectREFR* GetMarker(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed ? MMTYH::Database::GetSingleton().GetMarker(actor, *parsed) : nullptr;
    }

    bool HasMarker(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed && MMTYH::Database::GetSingleton().HasMarker(actor, *parsed);
    }

    bool SetSchedule(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        std::int32_t kind,
        std::int32_t startHour,
        std::int32_t endHour,
        bool enabled,
        float radius)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed &&
               startHour >= 0 && startHour <= 23 &&
               endHour >= 0 && endHour <= 24 &&
               MMTYH::Database::GetSingleton().SetSchedule(
                   actor,
                   *parsed,
                   static_cast<std::uint8_t>(startHour),
                   static_cast<std::uint8_t>(endHour),
                   enabled,
                   radius);
    }

    std::int32_t GetScheduleStart(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed ? MMTYH::Database::GetSingleton().GetSchedule(actor, *parsed).startHour : -1;
    }

    std::int32_t GetScheduleEnd(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed ? MMTYH::Database::GetSingleton().GetSchedule(actor, *parsed).endHour : -1;
    }

    bool IsScheduleEnabled(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed && MMTYH::Database::GetSingleton().GetSchedule(actor, *parsed).enabled;
    }

    float GetScheduleRadius(RE::StaticFunctionTag*, RE::Actor* actor, std::int32_t kind)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed ? MMTYH::Database::GetSingleton().GetSchedule(actor, *parsed).radius : 0.0F;
    }

    bool AreHomePackagesAllowed(RE::StaticFunctionTag*, RE::Actor* actor)
    {
        return MMTYH::Database::GetSingleton().AreHomePackagesAllowed(actor);
    }

    void ResetDatabase(RE::StaticFunctionTag*)
    {
        MMTYH::Database::GetSingleton().Clear();
    }
}

namespace MMTYH::Papyrus
{
    bool Register(RE::BSScript::IVirtualMachine* vm)
    {
        if (!vm) {
            return false;
        }

        vm->RegisterFunction("RegisterActor", kScriptName, RegisterActor);
        vm->RegisterFunction("UnregisterActor", kScriptName, UnregisterActor);
        vm->RegisterFunction("IsRegistered", kScriptName, IsRegistered);
        vm->RegisterFunction("GetSlot", kScriptName, GetSlot);
        vm->RegisterFunction("GetRegisteredCount", kScriptName, GetRegisteredCount);
        vm->RegisterFunction("SetMarker", kScriptName, SetMarker);
        vm->RegisterFunction("SetMarkerLink", kScriptName, SetMarkerLink);
        vm->RegisterFunction("ClearMarker", kScriptName, ClearMarker);
        vm->RegisterFunction("ClearMarkerLink", kScriptName, ClearMarkerLink);
        vm->RegisterFunction("GetMarker", kScriptName, GetMarker);
        vm->RegisterFunction("HasMarker", kScriptName, HasMarker);
        vm->RegisterFunction("SetSchedule", kScriptName, SetSchedule);
        vm->RegisterFunction("GetScheduleStart", kScriptName, GetScheduleStart);
        vm->RegisterFunction("GetScheduleEnd", kScriptName, GetScheduleEnd);
        vm->RegisterFunction("IsScheduleEnabled", kScriptName, IsScheduleEnabled);
        vm->RegisterFunction("GetScheduleRadius", kScriptName, GetScheduleRadius);
        vm->RegisterFunction("AreHomePackagesAllowed", kScriptName, AreHomePackagesAllowed);
        vm->RegisterFunction("ResetDatabase", kScriptName, ResetDatabase);
        return true;
    }
}
