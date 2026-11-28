#include <F4SE/F4SE.h>
#include <RE/A/ACTOR_VALUE_MODIFIER.h>
#include <RE/A/ActorValue.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/C/Console.h>
#include <RE/U/UI.h>
#include <RE/T/TESObjectCELL.h>
#include <RE/T/TESBoundObject.h>
#include <REL/IDDB.h>
#include <spdlog/spdlog.h>
#include "Shield.h"

F4SE_PLUGIN_VERSION = []() constexpr {
    F4SE::PluginVersionData data{};
    data.PluginName("ReflectDamageTests"); data.AuthorName("Zack");
    data.PluginVersion(REL::Version{0,2,0,0}); data.UsesAddressLibraryAE(true);
    data.IsLayoutDependentAE(true); data.CompatibleVersions({REL::Version{1,11,240,0}});
    return data;
}();
namespace {
using Clock = std::chrono::steady_clock;
RE::Actor* player{};
RE::Actor* attacker{};
RE::ActorValueInfo* health{};
Shield::Commit commit{};
int state=0, failures=0, nested=0;
Clock::time_point due, deadline;
using Notify = void (*)(RE::Actor*, RE::Actor*, float);
Notify notify{};
float combatPlayer{}, combatAttacker{};
float consoleBefore{};
float fallBefore{};
float HP(RE::Actor* a) { return a->GetActorValue(*health); }
void Check(std::string_view label, float beforeP, float beforeA, float damage, bool reflected)
{
    const float actualP = HP(player), actualA = HP(attacker);
    const float expectedA = beforeA - (reflected ? damage : 0.0f);
    const bool pass = std::abs(actualP-beforeP)<0.01f && std::abs(actualA-expectedA)<0.01f;
    if (!pass) ++failures;
    spdlog::info("{} {} amount={} player={}->{} attacker={}->{} expectedAttacker={}",
        pass?"PASS":"FAIL", label, damage, beforeP, actualP, beforeA, actualA, expectedA);
}
void NestedDamage(RE::Actor* victim, RE::Actor* source, float damage)
{
    if (victim==attacker) { ++nested; commit(player, RE::ACTOR_VALUE_MODIFIER::kDamage, health, -7, attacker); }
    notify(victim,source,damage);
}
void RunChecks()
{
    const auto loss=RE::ACTOR_VALUE_MODIFIER::kDamage;
    auto test=[&](const char* label,float amount,RE::Actor* source,bool reflect){
        const auto p=HP(player), a=HP(attacker);
        commit(player,loss,health,-amount,source); Check(label,p,a,amount,reflect);
    };
    test("attributed",25,attacker,true);
    test("unattributed",17,nullptr,false);
    test("self_source",11,player,false);
    test("fractional",0.125f,attacker,true);
    test("overkill",HP(player)+1000,attacker,true);
    const auto p=HP(player), a=HP(attacker);
    commit(attacker,loss,health,-9,player);
    bool pass=std::abs(HP(attacker)-(a-9))<0.01f && HP(player)==p;
    if(!pass) ++failures;
    spdlog::info("{} npc_damage_passthrough before={} after={}",pass?"PASS":"FAIL",a,HP(attacker));
    commit(attacker,loss,health,9,nullptr);
    pass=std::abs(HP(attacker)-a)<0.01f;
    if(!pass) ++failures;
    spdlog::info("{} healing before={} after={}",pass?"PASS":"FAIL",a-9,HP(attacker));
    // Force a synchronous engine callback to attempt reflection back at the player.
    auto* table=*reinterpret_cast<std::uintptr_t**>(attacker);
    notify=reinterpret_cast<Notify>(table[0x110]);
    REL::WriteSafeData(reinterpret_cast<std::uintptr_t>(table+0x110),reinterpret_cast<std::uintptr_t>(&NestedDamage));
    test("reentrant",13,attacker,true);
    REL::WriteSafeData(reinterpret_cast<std::uintptr_t>(table+0x110),reinterpret_cast<std::uintptr_t>(notify));
    if(nested!=1) ++failures;
    spdlog::info("{} recursion_callback count={}",nested==1?"PASS":"FAIL",nested);
    consoleBefore=HP(player);
    RE::Console::ExecuteCommand("player.damageav health 21");
}
void BeginCombat()
{
    const bool pass=HP(player)==consoleBefore;
    if(!pass) ++failures;
    spdlog::info("{} console_damageav player={}->{}",pass?"PASS":"FAIL",consoleBefore,HP(player));
    spdlog::info("ENGINE_TESTS_DONE failures={}",failures);
    combatPlayer=HP(player); combatAttacker=HP(attacker);
    const auto id=attacker->formID;
    for(auto command : {std::format("{:08X}.setav aggression 3",id),std::format("{:08X}.setav confidence 4",id),std::format("{:08X}.startcombat player",id)})
        RE::Console::ExecuteCommand(command.c_str());
    spdlog::info("COMBAT_BEGIN player={} attacker={} attackerID={:08X}",combatPlayer,combatAttacker,id);
}
void Tick()
{
    const auto now=Clock::now();
    if(state==4 || now<due) return;
    due=now+std::chrono::seconds(1);
    if(now>deadline) { spdlog::error("TEST_TIMEOUT state={}",state); state=4; return; }
    if(state==0) {
        spdlog::info("TEST_SESSION: entering QASmoke from main menu; no save loaded or written");
        RE::Console::ExecuteCommand("coc QASmoke"); state=1; return;
    }
    player=RE::PlayerCharacter::GetSingleton();
    if(!player || !player->GetParentCell()) return;
    if(state==1) {
        auto* cell=RE::TESForm::GetFormByEditorID(RE::BSFixedString("QASmoke"));
        if(player->GetParentCell()!=cell) return;
        RE::Console::ExecuteCommand("player.setav health 1000");
        RE::Console::ExecuteCommand("player.restoreav health 10000");
        RE::Console::ExecuteCommand("player.placeatme CE985 1"); state=2; return;
    }
    if(state==2) {
        const auto [forms,lock]=RE::TESForm::GetAllForms();
        { RE::BSAutoReadLock read{lock};
          if(forms) for(const auto& [id,form]:*forms) {
            if(id<0xFF000000 || !form) continue;
            auto* actor=form->Is(RE::ENUM_FORM_ID::kACHR) ? static_cast<RE::Actor*>(form) : nullptr;
            if(actor && actor!=player && actor->data.objectReference && actor->data.objectReference->formID==0xCE985) { attacker=actor; break; }
          }
        }
        if(!attacker) return;
        RE::Console::ExecuteCommand(std::format("{:08X}.setav health 10000",attacker->formID).c_str());
        RE::Console::ExecuteCommand(std::format("{:08X}.restoreav health 10000",attacker->formID).c_str());
        RE::Console::ExecuteCommand(std::format("{:08X}.setav aggression 0",attacker->formID).c_str());
        RE::Console::ExecuteCommand(std::format("{:08X}.stopcombat",attacker->formID).c_str());
        state=5; return;
    }
    if(state==5) {
        spdlog::info("TEST_ACTORS player={:08X} attacker={:08X}",player->formID,attacker->formID);
        if(HP(attacker)<9000) { spdlog::error("TEST_SETUP_FAILED attacker health={}",HP(attacker)); state=4; return; }
        attacker->StopCombat();
        RunChecks(); state=6; return;
    }
    if(state==6) {
        BeginCombat(); state=3; due=now+std::chrono::seconds(20); return;
    }
    if(state==3) {
        spdlog::info("COMBAT_STATE inCombat={} player3D={} attacker3D={} mainMenu={} pauseMenu={} looksMenu={}", attacker->IsInCombat(), player->Get3D()!=nullptr, attacker->Get3D()!=nullptr, RE::UI::GetSingleton()->GetMenuOpen(RE::BSFixedString("MainMenu")), RE::UI::GetSingleton()->GetMenuOpen(RE::BSFixedString("PauseMenu")), RE::UI::GetSingleton()->GetMenuOpen(RE::BSFixedString("LooksMenu")));
        spdlog::info("COMBAT_END player={}->{} attacker={}->{}",combatPlayer,HP(player),combatAttacker,HP(attacker));
        const bool pass=HP(player)==combatPlayer && HP(attacker)<combatAttacker;
        if(!pass) ++failures;
        spdlog::info("{} live_combat",pass?"PASS":"FAIL");
        attacker->Disable(); player->StopCombat();
        fallBefore=HP(player);
        auto position=player->GetPosition();
        spdlog::info("FALL_BEGIN health={} startZ={} raisedZ={}",fallBefore,position.z,position.z+3000);
        position.z+=3000; player->SetPosition(position,true);
        state=7; due=now+std::chrono::seconds(12); return;
    }
    if(state==7) {
        const bool pass=HP(player)==fallBefore;
        if(!pass) ++failures;
        spdlog::info("FALL_OBSERVATION healthUnchanged={} player={}->{} finalZ={} (not a protection pass without a damage event)",pass,fallBefore,HP(player),player->GetPosition().z);
        spdlog::info("TESTS_COMPLETE failures={}; session unsaved",failures); state=4;
    }
}
void Message(F4SE::MessagingInterface::Message* message)
{
    if(message->type==F4SE::MessagingInterface::kGameLoaded && state==0) {
        health=RE::ActorValue::GetSingleton()->health;
        commit=reinterpret_cast<Shield::Commit>(REL::ID(2230987).address());
        due=Clock::now()+std::chrono::seconds(2); deadline=Clock::now()+std::chrono::seconds(90);
        F4SE::GetTaskInterface()->AddTaskPermanent(Tick);
    }
}
}
F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f4se)
{
    if(!f4se || f4se->RuntimeVersion()!=REL::Version{1,11,240,0}) return false;
    F4SE::Init(f4se,{.hook=false});
    spdlog::flush_on(spdlog::level::info);
    spdlog::info("TEST_PLUGIN_READY: controlled, unsaved engine test session");
    return F4SE::GetMessagingInterface()->RegisterListener(Message);
}



