#include <F4SE/F4SE.h>
#include <RE/A/ActorValue.h>
#include <RE/A/ACTOR_VALUE_MODIFIER.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/P/PowerArmor.h>
#include <RE/T/TESObjectCELL.h>
#include <RE/T/TESBoundObject.h>
#include <RE/C/Console.h>
#include <RE/E/ExtraHealth.h>
#include <spdlog/spdlog.h>
#include "Shield.h"

F4SE_PLUGIN_VERSION=[]()constexpr{F4SE::PluginVersionData d{};d.PluginName("ProtectionTests");d.PluginVersion(REL::Version{0,3,0,0});d.UsesAddressLibraryAE(true);d.IsLayoutDependentAE(true);d.CompatibleVersions({REL::Version{1,11,240,0}});return d;}();
void InstallFaultTrace();
namespace {
using Clock=std::chrono::steady_clock;
RE::PlayerCharacter* player{};RE::NiPointer<RE::Actor> enemy;RE::NiPointer<RE::TESObjectREFR> frame;
Shield::Commit commit{};int state=0,failures=0;Clock::time_point due,deadline;bool started=false;
std::array<RE::ActorValueInfo*,7> limbs;std::array<RE::ActorValueInfo*,6> armor;
float startEnemy{},startPlayer{};std::array<float,7> startLimbs;std::array<float,6> startArmor;
std::map<unsigned,float> startPieces;
void Cmd(const std::string& s){RE::Console::ExecuteCommand(s.c_str());}
float HP(RE::Actor* a){return a->GetActorValue(*RE::ActorValue::GetSingleton()->health);}
void Check(const char* name,bool pass){if(!pass)++failures;spdlog::info("{} {}",pass?"PASS":"FAIL",name);}
RE::NiPointer<RE::TESObjectREFR> Find(unsigned id){RE::NiPointer<RE::TESObjectREFR> out;player->GetParentCell()->ForEachReference([&](RE::TESObjectREFR* r){if(r->formID>=0xFF000000 && r->data.objectReference && r->data.objectReference->formID==id)out=r;return RE::BSContainer::ForEachResult::kContinue;});return out;}
std::map<unsigned,float> Pieces(){std::map<unsigned,float> out;if(player->inventoryList){RE::BSAutoReadLock lock{player->inventoryList->rwLock};for(auto& i:player->inventoryList->data)if(i.object && i.object->formID>=0x154ABD && i.object->formID<=0x154AC2)for(auto s=i.stackData;s;s=s->nextStack)if(s->IsEquipped()){auto* h=s->extra?s->extra->GetByType<RE::ExtraHealth>():nullptr;out[i.object->formID]=h?h->health:1.0f;}}return out;}
void Values(bool pa){
 auto loss=RE::ACTOR_VALUE_MODIFIER::kDamage;const float beforeEnemy=HP(enemy.get());
 for(auto* value:limbs){float before=player->GetActorValue(*value);commit(player,loss,value,-1000,enemy.get());spdlog::info("LIMB av={:08X} before={} after={}",value->formID,before,player->GetActorValue(*value));Check("limb_damage_block",player->GetActorValue(*value)==before);}
 Check("limb_damage_not_reflected_as_extra_health_damage",HP(enemy.get())==beforeEnemy);
 if(pa)for(auto* value:armor){float before=player->GetActorValue(*value);commit(player,loss,value,-1000,enemy.get());spdlog::info("ARMOR_AV av={:08X} before={} after={}",value->formID,before,player->GetActorValue(*value));Check("worn_armor_condition_block",player->GetActorValue(*value)==before);}
 auto* value=limbs[3];float before=enemy->GetActorValue(*value);commit(enemy.get(),loss,value,-1,player);Check("npc_limb_damage_passthrough",enemy->GetActorValue(*value)<before);commit(enemy.get(),loss,value,1,nullptr);
 using Kill=void(*)(RE::Actor*,RE::Actor*,float,bool,bool);auto kill=reinterpret_cast<Kill>(REL::ID(2229715).address());
 const float p=HP(player),e=HP(enemy.get());kill(player,enemy.get(),23,true,false);Check("death_request_block_and_reflect",HP(player)==p && std::abs(HP(enemy.get())-(e-23))<.01f && static_cast<unsigned>(player->lifeState)==0);
 kill(player,enemy.get(),0,true,false);Check("zero_damage_execution_block",HP(player)==p && static_cast<unsigned>(player->lifeState)==0);
 const float e2=HP(enemy.get());player->KillImpl(enemy.get(),19,true,false);Check("player_killimpl_block_and_reflect",HP(player)==p && std::abs(HP(enemy.get())-(e2-19))<.01f && static_cast<unsigned>(player->lifeState)==0);
}
void BeginFight(bool pa){startPlayer=HP(player);startEnemy=HP(enemy.get());for(size_t i=0;i<limbs.size();++i)startLimbs[i]=player->GetActorValue(*limbs[i]);for(size_t i=0;i<armor.size();++i)startArmor[i]=player->GetActorValue(*armor[i]);startPieces=Pieces();spdlog::info("FIGHT_BEGIN pa={} player={} enemy={} pieces={}",pa,startPlayer,startEnemy,startPieces.size());for(auto [id,h]:startPieces)spdlog::info("PIECE_BEGIN {:08X} {}",id,h);Cmd(std::format("{:08X}.setav aggression 3",enemy->formID));Cmd(std::format("{:08X}.startcombat player",enemy->formID));}
void EndFight(bool pa){Check("live_deathclaw_attacks_reflected",HP(enemy.get())<startEnemy-1);Check("live_player_health_unchanged",HP(player)==startPlayer);Check("live_player_alive",static_cast<unsigned>(player->lifeState)==0);for(size_t i=0;i<limbs.size();++i)Check("live_limb_unchanged",player->GetActorValue(*limbs[i])==startLimbs[i]);if(pa){for(size_t i=0;i<armor.size();++i){spdlog::info("LIVE_ARMOR_AV {:08X} {} -> {}",armor[i]->formID,startArmor[i],player->GetActorValue(*armor[i]));Check("live_armor_av_unchanged",player->GetActorValue(*armor[i])==startArmor[i]);}auto pieces=Pieces();for(auto [id,h]:pieces)spdlog::info("PIECE_END {:08X} {}",id,h);Check("six_actual_armor_pieces_tested",startPieces.size()==6);Check("actual_armor_piece_health_unchanged",pieces==startPieces);}spdlog::info("FIGHT_END pa={} inCombat={} player={} enemy={}",pa,enemy->IsInCombat(),HP(player),HP(enemy.get()));Cmd(std::format("{:08X}.setav aggression 0",enemy->formID));enemy->StopCombat();player->StopCombat();}
void Tick(){auto now=Clock::now();if(state==99||now<due)return;due=now+std::chrono::milliseconds(100);if(now>deadline){spdlog::error("TIMEOUT state={} failures={}",state,failures);state=99;return;}
 if(state==0){Cmd("coc QASmoke");state=1;return;}player=RE::PlayerCharacter::GetSingleton();if(!player||!player->GetParentCell()||player->GetParentCell()->formID!=0x1F7A9)return;
 if(state==1){Cmd("enableplayercontrols");Cmd("player.setav health 1000");Cmd("player.restoreav health 10000");Cmd("player.placeatme 001423A7 1");state=2;return;}
 if(state==2){auto r=Find(0x1423A7);if(!r)return;enemy=RE::NiPointer<RE::Actor>(static_cast<RE::Actor*>(r.get()));Cmd(std::format("{:08X}.setav aggression 0",enemy->formID));Cmd(std::format("{:08X}.setav health 100000",enemy->formID));Cmd(std::format("{:08X}.restoreav health 100000",enemy->formID));Cmd(std::format("{:08X}.stopcombat",enemy->formID));state=3;due=now+std::chrono::seconds(3);return;}
 if(state==3){Values(false);Cmd("player.setav health 1");state=33;due=now+std::chrono::seconds(1);return;}
 if(state==33){Check("lethal_test_starts_at_one_health",HP(player)==1);BeginFight(false);state=4;due=now+std::chrono::seconds(30);return;}
 if(state==4){EndFight(false);enemy->Disable();Cmd("player.placeatme 0017FB09 1");state=5;due=now+std::chrono::seconds(3);return;}
 if(state==5){frame=Find(0x17FB09);if(!frame)return;auto pos=player->GetPosition();Cmd(std::format("{:08X}.setpos x {}",frame->formID,pos.x));Cmd(std::format("{:08X}.setpos y {}",frame->formID,pos.y+180));Cmd(std::format("{:08X}.setangle z 0",frame->formID));Cmd(std::format("{:08X}.activate player",frame->formID));spdlog::info("FRAME_ACTIVATE id={:08X}",frame->formID);state=6;due=now+std::chrono::seconds(15);return;}
 if(state==6){bool pa=RE::PowerArmor::PlayerInPowerArmor();spdlog::info("POWER_ARMOR_STATE inside={}",pa);if(!pa){Cmd(std::format("{:08X}.activate player",frame->formID));due=now+std::chrono::seconds(10);return;}Check("inside_actual_power_armor",pa);enemy->Enable(false);Cmd(std::format("{:08X}.setav aggression 0",enemy->formID));Values(true);BeginFight(true);state=7;due=now+std::chrono::seconds(30);return;}
 if(state==7){EndFight(true);Cmd(std::format("{:08X}.kill",enemy->formID));state=8;due=now+std::chrono::seconds(2);return;}
 if(state==8){Check("npc_death_passthrough",static_cast<unsigned>(enemy->lifeState)!=0);spdlog::info("PROTECTION_TESTS_COMPLETE failures={}; test session not saved",failures);state=99;}
}
void Message(F4SE::MessagingInterface::Message* m){if(m->type!=F4SE::MessagingInterface::kGameLoaded||started)return;started=true;auto* a=RE::ActorValue::GetSingleton();limbs={a->brainCondition,a->perceptionCondition,a->enduranceCondition,a->leftAttackCondition,a->rightAttackCondition,a->leftMobiltyCondition,a->rightMobilityCondition};armor={a->powerArmorHeadCondition,a->powerArmorTorsoCondition,a->powerArmorLeftArmCondition,a->powerArmorRightArmCondition,a->powerArmorLeftLegCondition,a->powerArmorRightLegCondition};commit=reinterpret_cast<Shield::Commit>(REL::ID(2230987).address());due=Clock::now()+std::chrono::seconds(2);deadline=Clock::now()+std::chrono::seconds(180);F4SE::GetTaskInterface()->AddTaskPermanent(Tick);}
}
F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f){if(f->RuntimeVersion()!=REL::Version{1,11,240,0})return false;F4SE::Init(f,{.hook=false});InstallFaultTrace();spdlog::flush_on(spdlog::level::info);return F4SE::GetMessagingInterface()->RegisterListener(Message);}

