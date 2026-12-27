#pragma once

#include "PrismaUI_API.h"

#include <RE/Skyrim.h>

#include <atomic>
#include <functional>
#include <string>
#include <string_view>

namespace MMTYH
{
    class PrismaUIManager final : public RE::BSTEventSink<RE::TESSpellCastEvent>
    {
    public:
        static PrismaUIManager& GetSingleton();

        // Called after SKSE kDataLoaded. Prisma UI is an optional runtime
        // dependency for the base mod; the patch package itself should list it
        // as required so users receive a visible interface.
        void Initialize();

        // Called for new games and loaded saves. Grants and favorites the UI
        // Lesser Power when the patch ESL is active.
        void OnGameReady();

        void Open();
        void Close();
        void Toggle();
        void Refresh();

        [[nodiscard]] bool IsAvailable() const noexcept;

        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESSpellCastEvent* event,
            RE::BSTEventSource<RE::TESSpellCastEvent>* source) override;

    private:
        PrismaUIManager() = default;

        static void OnDomReady(PrismaView view);
        static void OnRequestState(const char* argument);
        static void OnApplySchedules(const char* argument);
        static void OnResetSchedules(const char* argument);
        static void OnClose(const char* argument);
        static void OnConsoleMessage(
            PrismaView view,
            PRISMA_UI_API::ConsoleMessageLevel level,
            const char* message);

        void RegisterListeners();
        void SendState(std::string_view status = {}, bool success = true, int updatedSlot = -1);
        void ApplySchedules(std::string payload);
        void ResetSchedules(std::string payload);
        void RequestScheduleRefresh();
        void ResolvePower();
        void GrantAndFavoritePower();
        void QueueGameTask(std::function<void()> task);

        [[nodiscard]] std::string BuildStateJSON(std::string_view status, bool success, int updatedSlot) const;

        PRISMA_UI_API::IVPrismaUI2* _api{ nullptr };
        std::uint32_t _session{ 0 };
        PrismaView _view{ 0 };
        RE::SpellItem* _power{ nullptr };
        std::atomic_bool _initialized{ false };
        std::atomic_bool _domReady{ false };
    };
}
