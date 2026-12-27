#include "MMTYH/PrismaUI.h"

#include "MMTYH/Database.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <utility>

namespace
{
    using json = nlohmann::json;

    constexpr auto kPatchPluginName = "MHiYHPrismaUI.esl";
    constexpr RE::FormID kUIPowerLocalFormID = 0x801;
    constexpr auto kViewPath = "MHiYH/index.html";

    constexpr auto kReceiveStateFunction = "mhiyhReceiveState";
    constexpr auto kRequestStateListener = "mhiyhRequestState";
    constexpr auto kApplySchedulesListener = "mhiyhApplySchedules";
    constexpr auto kResetSchedulesListener = "mhiyhResetSchedules";
    constexpr auto kCloseListener = "mhiyhClose";

    std::string ReadName(const MMTYH::ActorData& data)
    {
        const auto length = std::find(data.fullName.begin(), data.fullName.end(), '\0') - data.fullName.begin();
        return std::string(data.fullName.data(), static_cast<std::size_t>(length));
    }

    json MakeSchedule(
        const MMTYH::Schedule& schedule,
        bool markerConfigured,
        bool editableMode = false)
    {
        return json{
            { "enabled", schedule.enabled },
            { "configured", markerConfigured },
            { "start", schedule.startHour },
            { "end", schedule.endHour },
            { "modeEditable", editableMode }
        };
    }

    std::uint8_t ReadHour(const json& object, std::string_view key, int maximumHour)
    {
        if (!object.contains(key) || !object.at(key).is_number_integer()) {
            throw std::invalid_argument(std::string(key) + " must be an integer");
        }

        const auto value = object.at(key).get<int>();
        if (value < 0 || value > maximumHour) {
            throw std::out_of_range(
                std::string(key) + " must be between 0 and " + std::to_string(maximumHour));
        }
        return static_cast<std::uint8_t>(value);
    }

    const json& RequireObject(const json& root, std::string_view key)
    {
        if (!root.contains(key) || !root.at(key).is_object()) {
            throw std::invalid_argument(std::string(key) + " must be an object");
        }
        return root.at(key);
    }

    bool IsSamePower(const RE::TESSpellCastEvent* event, const RE::SpellItem* power)
    {
        if (!event || !power) {
            return false;
        }

        const auto* player = RE::PlayerCharacter::GetSingleton();
        const auto* caster = event->object;
        return player && caster == player && event->spell == power->GetFormID();
    }

    void SetMagicFavorite(RE::MagicFavorites* favorites, RE::TESForm* form)
    {
        // CommonLibSSE-NG v3.5.3 exposes MagicFavorites::GetSingleton() and
        // the backing arrays, but not the engine's SetFavorite wrapper. Use
        // the same SE/AE relocation IDs exposed by later CommonLib versions.
        using func_t = void (*)(RE::MagicFavorites*, RE::TESForm*);
        static REL::Relocation<func_t> func{ RELOCATION_ID(51121, 52004) };
        func(favorites, form);
    }
}

namespace MMTYH
{
    PrismaUIManager& PrismaUIManager::GetSingleton()
    {
        static PrismaUIManager singleton;
        return singleton;
    }

    void PrismaUIManager::Initialize()
    {
        if (_initialized.exchange(true)) {
            return;
        }

        // Install the activation path even when Prisma UI is missing. This lets
        // the Lesser Power report a useful dependency error instead of silently
        // doing nothing.
        if (auto* source = RE::ScriptEventSourceHolder::GetSingleton()) {
            source->GetEventSource<RE::TESSpellCastEvent>()->AddEventSink(this);
        } else {
            SKSE::log::error("Could not install TESSpellCastEvent sink");
        }
        ResolvePower();

        _api = PRISMA_UI_API::RequestPluginAPI<PRISMA_UI_API::IVPrismaUI2>();
        if (!_api) {
            SKSE::log::warn("PrismaUI API v2 is unavailable; management view is disabled");
            return;
        }

        _view = _api->CreateView(kViewPath, OnDomReady);
        if (_view == 0 || !_api->IsValid(_view)) {
            SKSE::log::error("PrismaUI failed to create view {}", kViewPath);
            _view = 0;
            return;
        }

        _api->SetOrder(_view, 100);
        _api->Hide(_view);
        RegisterListeners();
        _api->RegisterConsoleCallback(_view, OnConsoleMessage);

        SKSE::log::info("PrismaUI management view initialized");
    }

    void PrismaUIManager::OnGameReady()
    {
        ResolvePower();
        ++_session;
        GrantAndFavoritePower();
        Refresh();
    }

    bool PrismaUIManager::IsAvailable() const noexcept
    {
        return _api && _view != 0 && _api->IsValid(_view);
    }

    void PrismaUIManager::Open()
    {
        if (!IsAvailable()) {
            RE::DebugNotification("MHiYH Prisma UI is unavailable. Check Prisma UI and the patch files.");
            return;
        }

        _api->Show(_view);
        _api->Focus(_view, true, false);
        SendState();
    }

    void PrismaUIManager::Close()
    {
        if (!IsAvailable()) {
            return;
        }

        if (_api->HasFocus(_view)) {
            _api->Unfocus(_view);
        }
        _api->Hide(_view);
    }

    void PrismaUIManager::Toggle()
    {
        if (!IsAvailable()) {
            Open();
            return;
        }

        if (_api->IsHidden(_view)) {
            Open();
        } else {
            Close();
        }
    }

    void PrismaUIManager::Refresh()
    {
        if (IsAvailable() && !_api->IsHidden(_view)) {
            SendState();
        }
    }

    RE::BSEventNotifyControl PrismaUIManager::ProcessEvent(
        const RE::TESSpellCastEvent* event,
        RE::BSTEventSource<RE::TESSpellCastEvent>*)
    {
        if (IsSamePower(event, _power)) {
            QueueGameTask([this]() { Toggle(); });
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    void PrismaUIManager::OnDomReady(PrismaView)
    {
        auto& manager = GetSingleton();
        manager._domReady = true;
        manager.QueueGameTask([&manager]() { manager.Refresh(); });
    }

    void PrismaUIManager::OnRequestState(const char*)
    {
        auto& manager = GetSingleton();
        manager.QueueGameTask([&manager]() { manager.Refresh(); });
    }

    void PrismaUIManager::OnApplySchedules(const char* argument)
    {
        auto& manager = GetSingleton();
        const std::string payload = argument ? argument : "{}";
        manager.QueueGameTask([&manager, payload]() { manager.ApplySchedules(payload); });
    }

    void PrismaUIManager::OnResetSchedules(const char* argument)
    {
        auto& manager = GetSingleton();
        const std::string payload = argument ? argument : "{}";
        manager.QueueGameTask([&manager, payload]() { manager.ResetSchedules(payload); });
    }

    void PrismaUIManager::OnClose(const char*)
    {
        auto& manager = GetSingleton();
        manager.QueueGameTask([&manager]() { manager.Close(); });
    }

    void PrismaUIManager::OnConsoleMessage(
        PrismaView,
        PRISMA_UI_API::ConsoleMessageLevel level,
        const char* message)
    {
        const auto text = message ? message : "";
        switch (level) {
        case PRISMA_UI_API::ConsoleMessageLevel::Error:
            SKSE::log::error("[PrismaUI] {}", text);
            break;
        case PRISMA_UI_API::ConsoleMessageLevel::Warning:
            SKSE::log::warn("[PrismaUI] {}", text);
            break;
        default:
            SKSE::log::debug("[PrismaUI] {}", text);
            break;
        }
    }

    void PrismaUIManager::RegisterListeners()
    {
        if (!IsAvailable()) {
            return;
        }

        _api->RegisterJSListener(_view, kRequestStateListener, OnRequestState);
        _api->RegisterJSListener(_view, kApplySchedulesListener, OnApplySchedules);
        _api->RegisterJSListener(_view, kResetSchedulesListener, OnResetSchedules);
        _api->RegisterJSListener(_view, kCloseListener, OnClose);
    }

    void PrismaUIManager::SendState(std::string_view status, bool success, int updatedSlot)
    {
        if (!IsAvailable() || !_domReady) {
            return;
        }

        const auto payload = BuildStateJSON(status, success, updatedSlot);
        _api->InteropCall(_view, kReceiveStateFunction, payload.c_str());
    }

    std::string PrismaUIManager::BuildStateJSON(std::string_view status, bool success, int updatedSlot) const
    {
        auto& database = Database::GetSingleton();
        const auto entries = database.SnapshotResidents();
        json residents = json::array();

        residents.get_ref<json::array_t&>().reserve(entries.size());
        for (const auto& entry : entries) {
            const bool guardConfigured = entry.guard.IsSet();
            const bool activeGuard = guardConfigured && entry.guardSchedule.enabled;
            const bool passiveGuard = guardConfigured && entry.passiveGuardSchedule.enabled;
            const auto& guardTime = passiveGuard ? entry.passiveGuardSchedule : entry.guardSchedule;

            residents.push_back(json{
                { "slot", entry.slot },
                { "formId", entry.actorReferenceID },
                { "name", ReadName(entry) },
                { "schedules", {
                    { "breakfast", MakeSchedule(entry.breakfastSchedule, entry.breakfast.IsSet()) },
                    { "lunch", MakeSchedule(entry.lunchSchedule, entry.lunch.IsSet()) },
                    { "dinner", MakeSchedule(entry.dinnerSchedule, entry.dinner.IsSet()) },
                    { "sleep", MakeSchedule(entry.sleepSchedule, entry.sleep.IsSet()) },
                    { "work", MakeSchedule(entry.workSchedule, entry.work.IsSet()) },
                    { "guard", {
                        { "enabled", activeGuard || passiveGuard },
                        { "configured", guardConfigured },
                        { "active", activeGuard },
                        { "start", guardTime.startHour },
                        { "end", guardTime.endHour },
                        { "modeEditable", guardConfigured }
                    } }
                } }
            });
        }

        return json{
            { "success", success },
            { "session", _session },
            { "updatedSlot", updatedSlot },
            { "status", status },
            { "residentCount", residents.size() },
            { "residents", std::move(residents) }
        }.dump();
    }


    void PrismaUIManager::ApplySchedules(std::string payload)
    {
        try {
            const auto root = json::parse(payload);
            if (!root.contains("slot") || !root.at("slot").is_number_integer()) {
                throw std::invalid_argument("slot must be an integer");
            }

            if (root.contains("session") && root.at("session") != _session) {
                throw std::runtime_error("The resident is currently unavailable");
            }
            const auto slot = root.at("slot").get<int>();
            auto& database = Database::GetSingleton();
            auto* actor = database.GetActorBySlot(slot);
            if (actor && root.contains("formId") && root.at("formId") != actor->GetFormID()) {
                throw std::runtime_error("The resident is currently unavailable");
            }
            const auto entry = database.GetEntryBySlot(slot);
            if (!actor || !entry) {
                throw std::runtime_error("The resident is currently unavailable");
            }

            const auto& breakfast = RequireObject(root, "breakfast");
            const auto& lunch = RequireObject(root, "lunch");
            const auto& dinner = RequireObject(root, "dinner");
            const auto& sleep = RequireObject(root, "sleep");
            const auto& work = RequireObject(root, "work");
            const auto& guard = RequireObject(root, "guard");

            const auto breakfastStart = ReadHour(breakfast, "start", 23);
            const auto breakfastEnd = ReadHour(breakfast, "end", 24);
            const auto lunchStart = ReadHour(lunch, "start", 23);
            const auto lunchEnd = ReadHour(lunch, "end", 24);
            const auto dinnerStart = ReadHour(dinner, "start", 23);
            const auto dinnerEnd = ReadHour(dinner, "end", 24);
            const auto sleepStart = ReadHour(sleep, "start", 23);
            const auto sleepEnd = ReadHour(sleep, "end", 24);
            const auto workStart = ReadHour(work, "start", 23);
            const auto workEnd = ReadHour(work, "end", 24);
            const auto guardStart = ReadHour(guard, "start", 23);
            const auto guardEnd = ReadHour(guard, "end", 24);

            if (breakfastStart == breakfastEnd || lunchStart == lunchEnd ||
                dinnerStart == dinnerEnd || sleepStart == sleepEnd ||
                workStart == workEnd || guardStart == guardEnd) {
                throw std::invalid_argument("A schedule start and end hour cannot be identical");
            }

            const bool guardConfigured = entry->guard.IsSet();
            const bool activeGuard = guardConfigured && guard.value("active", false);

            const bool applied = database.SetActivitySchedules(
                actor,
                entry->breakfastSchedule.enabled,
                breakfastStart,
                breakfastEnd,
                entry->lunchSchedule.enabled,
                lunchStart,
                lunchEnd,
                entry->dinnerSchedule.enabled,
                dinnerStart,
                dinnerEnd,
                entry->sleepSchedule.enabled,
                sleepStart,
                sleepEnd,
                entry->workSchedule.enabled,
                workStart,
                workEnd,
                guardConfigured,
                activeGuard,
                guardStart,
                guardEnd);

            if (!applied) {
                throw std::runtime_error("Native schedule validation rejected the update");
            }

            RequestScheduleRefresh();
            actor->EvaluatePackage();
            SendState("Schedule saved", true, slot);
        } catch (const std::exception& error) {
            SKSE::log::warn("PrismaUI apply rejected: {}", error.what());
            SendState(error.what(), false);
        }
    }

    void PrismaUIManager::ResetSchedules(std::string payload)
    {
        try {
            const auto root = json::parse(payload);
            if (!root.contains("slot") || !root.at("slot").is_number_integer()) {
                throw std::invalid_argument("slot must be an integer");
            }

            if (root.contains("session") && root.at("session") != _session) {
                throw std::runtime_error("The resident is currently unavailable");
            }
            const auto slot = root.at("slot").get<int>();
            auto& database = Database::GetSingleton();
            auto* actor = database.GetActorBySlot(slot);
            if (actor && root.contains("formId") && root.at("formId") != actor->GetFormID()) {
                throw std::runtime_error("The resident is currently unavailable");
            }
            if (!actor) {
                throw std::runtime_error("The resident is currently unavailable");
            }

            if (!database.ResetActivitySchedules(actor)) {
                throw std::runtime_error("Native schedule reset failed");
            }

            RequestScheduleRefresh();
            actor->EvaluatePackage();
            SendState("Default times restored", true, slot);
        } catch (const std::exception& error) {
            SKSE::log::warn("PrismaUI reset rejected: {}", error.what());
            SendState(error.what(), false);
        }
    }

    void PrismaUIManager::RequestScheduleRefresh()
    {
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!vm) {
            SKSE::log::warn("Could not request Papyrus schedule refresh: VM unavailable");
            return;
        }

        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        vm->DispatchStaticCall(
            "MHiYHController",
            "RequestScheduleRefresh",
            RE::MakeFunctionArguments(false),
            callback);
    }

    void PrismaUIManager::ResolvePower()
    {
        if (_power) {
            return;
        }

        if (auto* dataHandler = RE::TESDataHandler::GetSingleton()) {
            _power = dataHandler->LookupForm<RE::SpellItem>(kUIPowerLocalFormID, kPatchPluginName);
        }

        if (!_power) {
            SKSE::log::warn(
                "Could not resolve UI power {:03X} from {}",
                kUIPowerLocalFormID,
                kPatchPluginName);
        }
    }

    void PrismaUIManager::GrantAndFavoritePower()
    {
        if (!_power) {
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return;
        }

        bool newlyGranted = false;
        if (!player->HasSpell(_power)) {
            player->AddSpell(_power);
            newlyGranted = true;
            SKSE::log::info("Granted MHiYH Prisma UI power");
        }

        // Favorite only on first grant. A player who later removes the power
        // from Favorites should not have that preference overwritten on load.
        if (newlyGranted) {
            if (auto* favorites = RE::MagicFavorites::GetSingleton()) {
                SetMagicFavorite(favorites, _power);
                SKSE::log::info("Added MHiYH Prisma UI power to favorites");
            }
        }
    }

    void PrismaUIManager::QueueGameTask(std::function<void()> task)
    {
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask(std::move(task));
        } else {
            task();
        }
    }
}
