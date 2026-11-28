#include "Shield.h"
#include "../include/ReflectDamage/StarvationAPI.h"
#include <type_traits>
#include <F4SE/F4SE.h>
#include <RE/A/ACTOR_VALUE_MODIFIER.h>
#include <RE/A/ActorValue.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/P/PowerArmor.h>
#include <RE/S/Setting.h>
#include <REX/W32/KERNEL32.h>
#include <spdlog/spdlog.h>
#include <atomic>

namespace Shield {
namespace {
Commit original{};
RE::ActorValueInfo* health{};
std::array<RE::ActorValueInfo*, 7> limbs{};
std::array<RE::ActorValueInfo*, 6> armor{};
using Kill = void (*)(RE::Actor*, RE::Actor*, float, bool, bool);
Kill originalKill{}, originalPlayerKill{};
thread_local bool reflecting = false;
thread_local bool starving = false;
std::atomic<bool> lethalStarvation{false};
bool trace = false;

void Intercept(RE::Actor* victim, RE::ACTOR_VALUE_MODIFIER modifier,
    RE::ActorValueInfo* value, float delta, RE::Actor* attacker)
{
    if(victim==RE::PlayerCharacter::GetSingleton()&&value==health&&delta>0)
        lethalStarvation=false;
    if (victim != RE::PlayerCharacter::GetSingleton() ||
        modifier != RE::ACTOR_VALUE_MODIFIER::kDamage || !(delta < 0.0f)) {
        original(victim, modifier, value, delta, attacker);
        return;
    }
    if (std::ranges::find(limbs, value) != limbs.end() ||
        (std::ranges::find(armor, value) != armor.end() && RE::PowerArmor::ActorInPowerArmor(*victim))) {
        if (trace) spdlog::info("BLOCK_CONDITION av={:08X} amount={}", value->formID, -delta);
        return; // Limb/armor damage is not an additional health hit to reflect.
    }
    if (value != health) {
        original(victim, modifier, value, delta, attacker);
        return;
    }
    // Returning before the engine commit blocks the loss, including overkill.
    // Reentrant reflected damage aimed at the player is blocked without reflecting.
    if (reflecting || !attacker || attacker == victim || !std::isfinite(delta)) {
        if (trace) spdlog::info("BLOCK amount={} attacker={:08X} recursive={}", -delta,
            attacker ? attacker->formID : 0, reflecting);
        return;
    }
    struct Guard {
        Guard() { reflecting = true; }
        ~Guard() { reflecting = false; }
    } guard;
    // Use the same health-commit function, not a weapon hit: no second armor roll.
    original(attacker, RE::ACTOR_VALUE_MODIFIER::kDamage, health, delta, victim);
    if (trace) spdlog::info("REFLECT amount={} attacker={:08X}", -delta, attacker->formID);
}

void BlockDeath(RE::Actor* victim, RE::Actor* attacker, float damage, bool event, bool ragdoll, Kill next)
{
    if ((starving || lethalStarvation.load()) && victim == RE::PlayerCharacter::GetSingleton()) {
        spdlog::info("STARVATION_DEATH_PATH begin thread={}",REX::W32::GetCurrentThreadId());
        next(victim, attacker, damage, event, ragdoll);
        spdlog::info("STARVATION_DEATH_PATH end life={}",static_cast<unsigned>(victim->lifeState));
        return;
    }
    if (victim != RE::PlayerCharacter::GetSingleton()) {
        next(victim, attacker, damage, event, ragdoll);
        return;
    }
    // Executions can request death without a health-value commit. Reject the
    // request before death state/events. Do not invent damage for a zero-damage kill.
    if (damage > 0 && std::isfinite(damage))
        Intercept(victim, RE::ACTOR_VALUE_MODIFIER::kDamage, health, -damage, attacker);
    if (trace) spdlog::info("BLOCK_DEATH attacker={:08X} amount={}", attacker ? attacker->formID : 0, damage);
}
void KillRequest(RE::Actor* v, RE::Actor* a, float d, bool e, bool r) { BlockDeath(v,a,d,e,r,originalKill); }
void PlayerKill(RE::Actor* v, RE::Actor* a, float d, bool e, bool r) { BlockDeath(v,a,d,e,r,originalPlayerKill); }

void AbsoluteJump(std::byte* buffer, std::uintptr_t target)
{
    // jmp qword ptr [rip+0]; 64-bit target. Does not clobber argument registers.
    constexpr std::array<std::uint8_t, 6> opcode{0xFF,0x25,0,0,0,0};
    std::memcpy(buffer, opcode.data(), opcode.size());
    std::memcpy(buffer + 6, &target, sizeof(target));
}
}

void ResetStarvation(){lethalStarvation=false;}
extern "C" __declspec(dllexport) bool RD_ApplyStarvationDamage(float amount)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!original || !originalKill || !player || !health || !(amount > 0) ||
        !std::isfinite(amount) || static_cast<unsigned>(player->lifeState) != 0) return false;
    const float before=player->GetActorValue(*health);
    const bool lethal=amount>=before;
    lethalStarvation=lethal;
    if(lethal)spdlog::info("STARVATION_LETHAL begin hp={} amount={} thread={}",before,amount,REX::W32::GetCurrentThreadId());
    struct Guard { Guard(){starving=true;} ~Guard(){starving=false;} } guard;
    original(player,RE::ACTOR_VALUE_MODIFIER::kDamage,health,-amount,nullptr);
    if(lethal)spdlog::info("STARVATION_LETHAL commit returned life={}",static_cast<unsigned>(player->lifeState));
    if (player->GetActorValue(*health) <= 0 && static_cast<unsigned>(player->lifeState) == 0)
        originalKill(player,nullptr,amount,true,false);
    if(lethal)spdlog::info("STARVATION_LETHAL end life={}",static_cast<unsigned>(player->lifeState));
    return true;
}

static_assert(std::is_same_v<decltype(&RD_ApplyStarvationDamage),ReflectDamageAPI::ApplyStarvationDamage>);

bool Install()
{
    if (original) return true;
    health = RE::ActorValue::GetSingleton()->health;
    auto* av = RE::ActorValue::GetSingleton();
    limbs = {av->brainCondition, av->perceptionCondition, av->enduranceCondition,
        av->leftAttackCondition, av->rightAttackCondition, av->leftMobiltyCondition, av->rightMobilityCondition};
    armor = {av->powerArmorHeadCondition, av->powerArmorTorsoCondition, av->powerArmorLeftArmCondition,
        av->powerArmorRightArmCondition, av->powerArmorLeftLegCondition, av->powerArmorRightLegCondition};
    if (!health) return false;
    auto* armorDamage = RE::GameSettingCollection::GetSingleton()->GetSetting("fPowerArmorPCArmorDamageMultiplier");
    if (!armorDamage || armorDamage->GetType() != RE::Setting::SETTING_TYPE::kFloat) {
        spdlog::critical("HOOK_REJECTED: player power armor durability setting unavailable");
        return false;
    }
    // Audited against Fallout4.exe 1.11.240.0: Actor*, modifier, AV*, delta, attacker.
    const auto address = REL::ID(2230987).address();
    constexpr std::array<std::uint8_t, 15> prologue{
        0x48,0x89,0x5C,0x24,0x18, 0x48,0x89,0x6C,0x24,0x20, 0x57,0x41,0x56,0x41,0x57};
    const auto killAddress = REL::ID(2229715).address();
    constexpr std::array<std::uint8_t, 15> killPrologue{
        0x48,0x89,0x5C,0x24,0x10, 0x48,0x89,0x74,0x24,0x18, 0x57,0x48,0x83,0xEC,0x40};
    const auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
    const auto playerKillAddress = REL::ID(2230339).address();
    constexpr std::array<std::uint8_t, 21> playerKillPrologue{
        0x44,0x88,0x4C,0x24,0x20, 0x48,0x89,0x54,0x24,0x10,
        0x55,0x53,0x56, 0x48,0x8D,0xAC,0x24,0xA0,0xFC,0xFF,0xFF};
    if (std::memcmp(reinterpret_cast<void*>(killAddress), killPrologue.data(), killPrologue.size()) != 0 ||
        std::memcmp(reinterpret_cast<void*>(playerKillAddress), playerKillPrologue.data(), playerKillPrologue.size()) != 0) {
        spdlog::critical("HOOK_REJECTED: death request or PlayerCharacter::KillImpl changed");
        return false;
    }
    if (std::memcmp(reinterpret_cast<void*>(address), prologue.data(), prologue.size()) != 0) {
        spdlog::critical("HOOK_REJECTED: health commit prologue changed or another mod patched it");
        return false;
    }
    auto* gateway = static_cast<std::byte*>(REL::GetTrampoline().allocate(29));
    std::memcpy(gateway, prologue.data(), prologue.size());
    AbsoluteJump(gateway + 15, address + 15);
    std::array<std::byte, 15> patch{};
    AbsoluteJump(patch.data(), reinterpret_cast<std::uintptr_t>(&Intercept));
    patch[14] = std::byte{0x90};
    original = reinterpret_cast<Commit>(gateway);
    if (!REL::WriteSafe(address, patch.data(), patch.size())) {
        original = nullptr;
        return false;
    }
    const auto rollback = [&] {
        REL::WriteSafe(address, prologue.data(), prologue.size());
        REL::WriteSafe(killAddress, killPrologue.data(), killPrologue.size());
        original = nullptr;
        originalKill = nullptr;
        originalPlayerKill = nullptr;
        REX::W32::FlushInstructionCache(REX::W32::GetCurrentProcess(), nullptr, 0);
        spdlog::critical("HOOK_REJECTED: patch write failed; entry hooks restored");
        return false;
    };
    auto* killGateway = static_cast<std::byte*>(REL::GetTrampoline().allocate(29));
    std::memcpy(killGateway, killPrologue.data(), killPrologue.size());
    AbsoluteJump(killGateway + 15, killAddress + 15);
    originalKill = reinterpret_cast<Kill>(killGateway);
    AbsoluteJump(patch.data(), reinterpret_cast<std::uintptr_t>(&KillRequest));
    if (!REL::WriteSafe(killAddress, patch.data(), patch.size())) return rollback();
    auto* playerKillGateway = static_cast<std::byte*>(REL::GetTrampoline().allocate(35));
    std::memcpy(playerKillGateway, playerKillPrologue.data(), playerKillPrologue.size());
    AbsoluteJump(playerKillGateway + 21, playerKillAddress + 21);
    originalPlayerKill = reinterpret_cast<Kill>(playerKillGateway);
    std::array<std::byte,21> playerPatch;
    playerPatch.fill(std::byte{0x90});
    AbsoluteJump(playerPatch.data(), reinterpret_cast<std::uintptr_t>(&PlayerKill));
    if (!REL::WriteSafe(playerKillAddress, playerPatch.data(), playerPatch.size())) return rollback();
    const float previousArmorDamage = armorDamage->GetFloat();
    armorDamage->SetFloat(0.0f); // Native worn-player-armor wear path; NPC multiplier is untouched.
    REX::W32::FlushInstructionCache(REX::W32::GetCurrentProcess(), nullptr, 0);
    trace = std::filesystem::exists("Data/F4SE/Plugins/ReflectDamage.trace");
    spdlog::info("HOOK_OK: ID=2230987 RVA=0x{:X}; pre-commit health shield active; trace={}",
        address - base, trace);
    spdlog::info("PROTECTION_OK: 7 limb values; worn power armor 6 values; death request ID=2229715 RVA=0xC61800; player KillImpl RVA=0xCA00C0");
    spdlog::info("POWER_ARMOR_OK: fPowerArmorPCArmorDamageMultiplier {} -> {}", previousArmorDamage, armorDamage->GetFloat());
    return true;
}
}
