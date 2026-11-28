#include <F4SE/F4SE.h>
#include <REL/IDDB.h>
#include <spdlog/spdlog.h>
#include "Shield.h"

// Runtime-specific health shield. No serialization or save changes.
F4SE_PLUGIN_VERSION = []() constexpr {
    F4SE::PluginVersionData data{};
    data.PluginName("ReflectDamage");
    data.AuthorName("Zack");
    data.PluginVersion(REL::Version{0, 3, 1, 0});
    data.UsesAddressLibraryAE(true);
    data.HasNoStructUse(false);
    data.IsLayoutDependentAE(true);
    data.CompatibleVersions({REL::Version{1, 11, 240, 0}});
    data.MinimumRequiredXSEVersion(REL::Version{0, 7, 9, 0});
    return data;
}();

namespace {
void OnMessage(F4SE::MessagingInterface::Message* message)
{
    if (!message) {
        return;
    }
    if(message->type==F4SE::MessagingInterface::kPreLoadGame||message->type==F4SE::MessagingInterface::kPostLoadGame||message->type==F4SE::MessagingInterface::kNewGame)
        Shield::ResetStarvation();
    spdlog::info("F4SE lifecycle message {}", message->type);
    if (message->type == F4SE::MessagingInterface::kGameDataReady) {
        spdlog::info("GAME_DATA_READY: installing damage shield");
        if (!Shield::Install()) spdlog::critical("SHIELD_INACTIVE: hook verification failed");
    }
}
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f4se)
{
    if (!f4se || f4se->IsEditor() || f4se->RuntimeVersion() != REL::Version{1, 11, 240, 0}) {
        return false;
    }
    F4SE::Init(f4se, {.trampoline = true, .trampolineSize = 128, .hook = false});
    spdlog::flush_on(spdlog::level::info);
    spdlog::info("LOAD_OK: ReflectDamage 0.3.1; runtime {}; F4SE {}; shield waiting for game data",
        f4se->RuntimeVersion().string(), F4SE::GetF4SEVersion().string());
    // The singleton constructor loads and validates the runtime address database.
    (void)REL::IDDB::GetSingleton();
    spdlog::info("ADDRESS_LIBRARY_OK: IDDB initialized for runtime 1.11.240.0");
    if (!F4SE::GetMessagingInterface()->RegisterListener(OnMessage, "F4SE")) {
        spdlog::error("Failed to register F4SE messaging listener");
        return false;
    }
    spdlog::info("LISTENER_OK: waiting for F4SE lifecycle messages");
    return true;
}


