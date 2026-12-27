#include "MMTYH/Plugin.h"

#include "MMTYH/LinkedRefs.h"
#include "MMTYH/Papyrus.h"
#include "MMTYH/PrismaUI.h"
#include "MMTYH/Scheduler.h"
#include "MMTYH/Serialization.h"

#include <memory>

#include <spdlog/sinks/basic_file_sink.h>

namespace
{
    void InitializeLogging()
    {
        auto path = SKSE::log::log_directory();
        if (!path) {
            SKSE::stl::report_and_fail("Could not resolve SKSE log directory");
        }

        *path /= "MHiYH.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto logger = std::make_shared<spdlog::logger>("global", std::move(sink));
        spdlog::set_default_logger(std::move(logger));
        spdlog::set_level(spdlog::level::info);
        spdlog::flush_on(spdlog::level::info);
    }

    void OnSKSEMessage(SKSE::MessagingInterface::Message* message)
    {
        if (!message) {
            return;
        }

        auto& prismaUI = MMTYH::PrismaUIManager::GetSingleton();

        switch (message->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            prismaUI.Initialize();
            break;

        case SKSE::MessagingInterface::kNewGame:
            prismaUI.OnGameReady();
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        {
            auto& scheduler = MMTYH::Scheduler::GetSingleton();
            scheduler.InvalidateAllAppliedMasks();
            scheduler.ResetClockBaseline();
            MMTYH::LinkedRefs::RepairAll();
            prismaUI.OnGameReady();
            break;
        }

        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    InitializeLogging();
    SKSE::Init(skse);

    SKSE::GetPapyrusInterface()->Register(MMTYH::Papyrus::Register);
    MMTYH::Serialization::Install();
    SKSE::GetMessagingInterface()->RegisterListener(OnSKSEMessage);

    SKSE::log::info("{} {} loaded", MMTYH::kPluginName, MMTYH::kPluginVersion.string());
    return true;
}
