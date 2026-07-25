#include "MMTYH/Plugin.h"

#include "MMTYH/LinkedRefs.h"
#include "MMTYH/Papyrus.h"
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

        if (message->type == SKSE::MessagingInterface::kPostLoadGame) {
            MMTYH::LinkedRefs::RepairAll();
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
