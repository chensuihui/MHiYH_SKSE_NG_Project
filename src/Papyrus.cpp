#include "MMTYH/Papyrus.h"

#include "MMTYH/Database.h"
#include "MMTYH/LinkedRefs.h"
#include "MMTYH/Scheduler.h"


#include <optional>
#include <string>
#include <string_view>

namespace
{
    constexpr auto kScriptName = "MMTYHNative";

    std::optional<MMTYH::MarkerKind> ToMarkerKind(std::int32_t value)
    {
        if (value < 0 || value > 7) {
            return std::nullopt;
        }
        return static_cast<MMTYH::MarkerKind>(value);
    }

    [[nodiscard]] bool IsValidHourPair(std::int32_t startHour, std::int32_t endHour)
    {
        return startHour >= 0 && startHour <= 23 &&
               endHour >= 0 && endHour <= 24 &&
               startHour != endHour;
    }

    std::int32_t RegisterActor(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        RE::BSFixedString fullName)
    {
        return MMTYH::Database::GetSingleton().Register(
            actor,
            static_cast<std::string_view>(fullName));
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
        const auto count =
            static_cast<std::int32_t>(MMTYH::Database::GetSingleton().GetCount());
        SKSE::log::info("[MHiYH Native] GetRegisteredCount returning={}", count);
        return count;
    }

    RE::Actor* GetActorBySlot(RE::StaticFunctionTag*, std::int32_t slot)
    {
        auto* actor = MMTYH::Database::GetSingleton().GetActorBySlot(slot);
        SKSE::log::info(
            "[MHiYH Native] GetActorBySlot slot={} returningRef={:08X}",
            slot,
            actor ? actor->GetFormID() : 0);
        return actor;
    }

    RE::BSFixedString GetResidentNameBySlot(
        RE::StaticFunctionTag*,
        std::int32_t slot)
    {
        // Keep the current return type unchanged for this diagnostic build.
        // The log records the exact database string immediately before the
        // value crosses the CommonLibSSE/Papyrus native boundary.
        const auto name = MMTYH::Database::GetSingleton().GetResidentNameBySlot(slot);
        const RE::BSFixedString result(name.c_str());
        SKSE::log::info(
            "[MHiYH Native] GetResidentNameBySlot slot={} databaseName='{}' "
            "returning='{}' length={}",
            slot,
            name,
            static_cast<std::string_view>(result),
            name.size());
        return result;
    }

    std::int32_t GetNextRegisteredSlot(
        RE::StaticFunctionTag*,
        std::int32_t afterSlot,
        RE::BSFixedString nameFilter)
    {
        const auto filter = static_cast<std::string_view>(nameFilter);
        const auto result =
            MMTYH::Database::GetSingleton().GetNextUsedSlot(afterSlot, filter);
        const auto resultName =
            result >= 0 ?
                MMTYH::Database::GetSingleton().GetResidentNameBySlot(result) :
                std::string{};

        SKSE::log::info(
            "[MHiYH Native] GetNextRegisteredSlot afterSlot={} filter='{}' "
            "returningSlot={} returningName='{}'",
            afterSlot,
            filter,
            result,
            resultName);
        return result;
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
        return parsed && IsValidHourPair(startHour, endHour) &&
               MMTYH::Database::GetSingleton().SetSchedule(
                   actor,
                   *parsed,
                   static_cast<std::uint8_t>(startHour),
                   static_cast<std::uint8_t>(endHour),
                   enabled,
                   radius);
    }

    bool SetScheduleEnabled(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        std::int32_t kind,
        bool enabled)
    {
        const auto parsed = ToMarkerKind(kind);
        return parsed &&
               MMTYH::Database::GetSingleton().SetScheduleEnabled(actor, *parsed, enabled);
    }

    bool SetActivitySchedules(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        bool breakfastEnabled,
        std::int32_t breakfastStartHour,
        std::int32_t breakfastEndHour,
        bool lunchEnabled,
        std::int32_t lunchStartHour,
        std::int32_t lunchEndHour,
        bool dinnerEnabled,
        std::int32_t dinnerStartHour,
        std::int32_t dinnerEndHour,
        bool sleepEnabled,
        std::int32_t sleepStartHour,
        std::int32_t sleepEndHour,
        bool workEnabled,
        std::int32_t workStartHour,
        std::int32_t workEndHour,
        bool guardEnabled,
        bool activeGuardEnabled,
        std::int32_t guardStartHour,
        std::int32_t guardEndHour)
    {
        if (!IsValidHourPair(breakfastStartHour, breakfastEndHour) ||
            !IsValidHourPair(lunchStartHour, lunchEndHour) ||
            !IsValidHourPair(dinnerStartHour, dinnerEndHour) ||
            !IsValidHourPair(sleepStartHour, sleepEndHour) ||
            !IsValidHourPair(workStartHour, workEndHour) ||
            !IsValidHourPair(guardStartHour, guardEndHour)) {
            return false;
        }

        return MMTYH::Database::GetSingleton().SetActivitySchedules(
            actor,
            breakfastEnabled,
            static_cast<std::uint8_t>(breakfastStartHour),
            static_cast<std::uint8_t>(breakfastEndHour),
            lunchEnabled,
            static_cast<std::uint8_t>(lunchStartHour),
            static_cast<std::uint8_t>(lunchEndHour),
            dinnerEnabled,
            static_cast<std::uint8_t>(dinnerStartHour),
            static_cast<std::uint8_t>(dinnerEndHour),
            sleepEnabled,
            static_cast<std::uint8_t>(sleepStartHour),
            static_cast<std::uint8_t>(sleepEndHour),
            workEnabled,
            static_cast<std::uint8_t>(workStartHour),
            static_cast<std::uint8_t>(workEndHour),
            guardEnabled,
            activeGuardEnabled,
            static_cast<std::uint8_t>(guardStartHour),
            static_cast<std::uint8_t>(guardEndHour));
    }


    bool SetGuardMode(
        RE::StaticFunctionTag*,
        RE::Actor* actor,
        std::int32_t mode)
    {
        return mode >= 0 && mode <= 2 &&
               MMTYH::Database::GetSingleton().SetGuardMode(
                   actor,
                   static_cast<std::uint8_t>(mode));
    }

    bool ResetActivitySchedules(RE::StaticFunctionTag*, RE::Actor* actor)
    {
        return MMTYH::Database::GetSingleton().ResetActivitySchedules(actor);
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

    std::int32_t BuildScheduleChangeQueue(RE::StaticFunctionTag*, bool forceFullSync)
    {
        return MMTYH::Scheduler::GetSingleton().BuildChangeQueue(forceFullSync);
    }

    std::int32_t PopScheduleChangedSlot(
        RE::StaticFunctionTag*,
        std::int32_t expectedGeneration)
    {
        return MMTYH::Scheduler::GetSingleton().PopChangedSlot(expectedGeneration);
    }

    std::int32_t GetDesiredAliasMask(RE::StaticFunctionTag*, std::int32_t slot)
    {
        return MMTYH::Scheduler::GetSingleton().GetLatestDesiredMask(slot);
    }

    std::int32_t GetChangedAliasMask(
        RE::StaticFunctionTag*,
        std::int32_t slot,
        std::int32_t desiredMask,
        std::int32_t workGeneration)
    {
        return MMTYH::Scheduler::GetSingleton().GetChangedMask(
            slot,
            desiredMask,
            workGeneration);
    }

    std::int32_t GetCommittedAppliedAliasMask(
        RE::StaticFunctionTag*,
        std::int32_t slot)
    {
        return MMTYH::Scheduler::GetSingleton().GetCommittedAppliedMask(slot);
    }

    std::int32_t GetScheduleGeneration(RE::StaticFunctionTag*)
    {
        return MMTYH::Scheduler::GetSingleton().GetGeneration();
    }

    bool HasPendingScheduleChanges(
        RE::StaticFunctionTag*,
        std::int32_t expectedGeneration)
    {
        return MMTYH::Scheduler::GetSingleton().HasPendingChanges(expectedGeneration);
    }

    bool CommitAppliedAliasMask(
        RE::StaticFunctionTag*,
        std::int32_t slot,
        std::int32_t appliedMask,
        std::int32_t workGeneration)
    {
        return MMTYH::Scheduler::GetSingleton().CommitAppliedMask(
            slot,
            appliedMask,
            workGeneration);
    }

    void RejectScheduleChange(
        RE::StaticFunctionTag*,
        std::int32_t slot,
        std::int32_t workGeneration)
    {
        MMTYH::Scheduler::GetSingleton().RejectChange(slot, workGeneration);
    }

    void InvalidateAllAppliedAliasMasks(RE::StaticFunctionTag*)
    {
        MMTYH::Scheduler::GetSingleton().InvalidateAllAppliedMasks();
    }

    float GetHoursUntilNextScheduleBoundary(RE::StaticFunctionTag*)
    {
        return MMTYH::Scheduler::GetSingleton().GetHoursUntilNextBoundary();
    }

    bool PollGameTimeDiscontinuity(RE::StaticFunctionTag*)
    {
        return MMTYH::Scheduler::GetSingleton().PollGameTimeDiscontinuity();
    }

    void ResetGameTimeBaseline(RE::StaticFunctionTag*)
    {
        MMTYH::Scheduler::GetSingleton().ResetClockBaseline();
    }

    bool MaskContains(RE::StaticFunctionTag*, std::int32_t mask, std::int32_t flag)
    {
        return MMTYH::Scheduler::MaskContains(mask, flag);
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
        vm->RegisterFunction("GetActorBySlot", kScriptName, GetActorBySlot);
        vm->RegisterFunction(
            "GetResidentNameBySlot",
            kScriptName,
            GetResidentNameBySlot);
        vm->RegisterFunction("GetNextRegisteredSlot", kScriptName, GetNextRegisteredSlot);
        vm->RegisterFunction("SetMarker", kScriptName, SetMarker);
        vm->RegisterFunction("SetMarkerLink", kScriptName, SetMarkerLink);
        vm->RegisterFunction("ClearMarker", kScriptName, ClearMarker);
        vm->RegisterFunction("ClearMarkerLink", kScriptName, ClearMarkerLink);
        vm->RegisterFunction("GetMarker", kScriptName, GetMarker);
        vm->RegisterFunction("HasMarker", kScriptName, HasMarker);
        vm->RegisterFunction("SetSchedule", kScriptName, SetSchedule);
        vm->RegisterFunction("SetScheduleEnabled", kScriptName, SetScheduleEnabled);
        vm->RegisterFunction("SetActivitySchedules", kScriptName, SetActivitySchedules);
        vm->RegisterFunction("SetGuardMode", kScriptName, SetGuardMode);
        vm->RegisterFunction("ResetActivitySchedules", kScriptName, ResetActivitySchedules);
        vm->RegisterFunction("GetScheduleStart", kScriptName, GetScheduleStart);
        vm->RegisterFunction("GetScheduleEnd", kScriptName, GetScheduleEnd);
        vm->RegisterFunction("IsScheduleEnabled", kScriptName, IsScheduleEnabled);
        vm->RegisterFunction("GetScheduleRadius", kScriptName, GetScheduleRadius);
        vm->RegisterFunction("BuildScheduleChangeQueue", kScriptName, BuildScheduleChangeQueue);
        vm->RegisterFunction("PopScheduleChangedSlot", kScriptName, PopScheduleChangedSlot);
        vm->RegisterFunction("GetDesiredAliasMask", kScriptName, GetDesiredAliasMask);
        vm->RegisterFunction("GetChangedAliasMask", kScriptName, GetChangedAliasMask);
        vm->RegisterFunction(
            "GetCommittedAppliedAliasMask",
            kScriptName,
            GetCommittedAppliedAliasMask);
        vm->RegisterFunction("GetScheduleGeneration", kScriptName, GetScheduleGeneration);
        vm->RegisterFunction(
            "HasPendingScheduleChanges",
            kScriptName,
            HasPendingScheduleChanges);
        vm->RegisterFunction("CommitAppliedAliasMask", kScriptName, CommitAppliedAliasMask);
        vm->RegisterFunction("RejectScheduleChange", kScriptName, RejectScheduleChange);
        vm->RegisterFunction(
            "InvalidateAllAppliedAliasMasks",
            kScriptName,
            InvalidateAllAppliedAliasMasks);
        vm->RegisterFunction(
            "GetHoursUntilNextScheduleBoundary",
            kScriptName,
            GetHoursUntilNextScheduleBoundary);
        vm->RegisterFunction("PollGameTimeDiscontinuity", kScriptName, PollGameTimeDiscontinuity);
        vm->RegisterFunction("ResetGameTimeBaseline", kScriptName, ResetGameTimeBaseline);
        vm->RegisterFunction("MaskContains", kScriptName, MaskContains);
        vm->RegisterFunction("AreHomePackagesAllowed", kScriptName, AreHomePackagesAllowed);
        vm->RegisterFunction("ResetDatabase", kScriptName, ResetDatabase);
        return true;
    }
}
