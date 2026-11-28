# ReflectDamage development environment

ReflectDamage 0.3.0 is a native Windows x64 F4SE damage shield. It blocks incoming
negative health damage before the engine writes it. If the engine supplies an
attacker, the shield sends that same health damage to the attacker. Damage
without an attacker is blocked. Self damage is blocked without reflection.
A thread-local guard blocks nested reflected damage without reflecting it again.
The plugin also blocks damage to the player's seven limb-condition values, protects worn power armor, and blocks player death requests that can bypass health damage. The plugin adds no save serialization or persistent data.

## Installed components

| Component | Configuration |
| --- | --- |
| Fallout 4 | Steam runtime 1.11.240.0 |
| Game directory | `G:\SteamLibrary\steamapps\common\Fallout 4` |
| F4SE | 0.7.9, matching runtime 1.11.240 |
| Compiler | Standalone Visual Studio 2026 C++ Build Tools, MSVC 19.52 |
| Windows SDK | 10.0.26100 |
| CMake | 4.5.1, workspace-local portable installation |
| CommonLibF4 | Multi-runtime copy and CMake shim maintained in F4SEMenuFramework; commit in `dependencies.lock.json` |
| Dependencies | spdlog and fmt through pinned vcpkg; Xbyak installed for later development |
| Linkage | Static dependency libraries with the dynamic MSVC runtime (`/MD`) |
| Mod Organizer 2 | 2.5.2, portable instance at `G:\Modding\MO2` |
| MO2 profile | `Development` |
| Plugin mod | `G:\Modding\MO2\mods\ReflectDamage - Development` |

The full Visual Studio IDE is not required. MSBuild is included with Build Tools.
Use the 2026 preset. The build includes CommonLibF4 and its commonlib-shared
runtime layer. Optional Xbyak assembly and INI/JSON/TOML setting stores are
disabled in the initial plugin. CommonLibF4 source is not modified.

The Development profile uses local game settings and local saves. Tests run in
an unsaved QASmoke session. The existing save files are preserved.

## Build and deploy

Open PowerShell in this project directory:

```powershell
.\scripts\Build.ps1 -Deploy
```

The script configures CMake, compiles `RelWithDebInfo`, copies the DLL and PDB to
the MO2 mod, and compares the DLL SHA-256 hashes. Close Fallout 4 before deployment.
Build output and dependency checkouts are under the workspace `work` directory.
Keep this project in `outputs\ReflectDamage` to preserve its relative paths.

To restore the pinned source dependencies and portable CMake installation:

```powershell
.\scripts\RestoreDependencies.ps1
```

This restore script requires Git and the installed C++ Build Tools. It does not
download the game or Nexus runtime dependencies. `dependencies.lock.json` records
the dependency revisions and the Address Library hash. The vcpkg manifest pins
the registry baseline.

## Run through Mod Organizer 2

Select the **Development** profile. Enable these mods:

- F4SE Scripts 0.7.9
- Address Library 1.11.240
- ReflectDamage - Development

Select **F4SE** in MO2 and click **Run**, or use:

```powershell
.\scripts\Launch.ps1
```

The two F4SE loader files are in the game root. Script files, the Address Library,
and the plugin are managed by MO2. Launch through MO2 so its virtual filesystem
makes these mod files available to the game. No ESP or ESL is needed.

## Verify plugin loading

Wait until the game reaches the main menu, then run:

```powershell
.\scripts\Verify.ps1 -Since (Get-Date).AddMinutes(-5) -SaveEvidence
```

The verifier requires fresh runtime logs, F4SE's successful plugin-load entry,
the plugin's `LOAD_OK`, `ADDRESS_LIBRARY_OK`, `LISTENER_OK`, `GAME_DATA_READY`, and `HOOK_OK` markers, and matching
build/deployment hashes. It saves copies of the logs under `verification`.

Live logs are under:

```text
%USERPROFILE%\Documents\My Games\Fallout4\F4SE\f4se.log
%USERPROFILE%\Documents\My Games\Fallout4\F4SE\ReflectDamage.log
```

The plugin rejects runtimes other than 1.11.240.0. After a game update, check F4SE,
CommonLibF4 and Address Library compatibility before rebuilding or launching.

## Engine hook and behavior

The hook uses Address Library ID **2230987**, RVA **0xCC9B70** in runtime 1.11.240.0.
The verified function receives the actor, actor-value modifier, actor value,
signed change, and attacking actor. Its health write is at RVA 0xCC9CA7; its later
death notification is at RVA 0xCC9D92. `HandleHealthDamage` is a post-write death
notification and is not used to cancel damage.

The plugin verifies the 15-byte entry signature before installing its detour.
Those five complete instructions have no relative operands. A 29-byte gateway
preserves them and returns to the engine. The plugin refuses an altered entry
instead of overwriting another mod's hook. `tests/AuditHook.py` records the binary
hash, Address Library hash, instructions, and checked addresses.

Reflection uses the same health-commit function, with the player as the source.
It does not submit a second weapon hit or perform another armor calculation.
The reflected amount is the negative health delta supplied to this commit path,
after the earlier weapon/resistance calculation. Native target clamp and death
rules still apply for attackers. Healing, unprotected actor values, and damage to NPCs pass through.
Normal operation has no per-hit allocation, timer, polling, or logging. A
`Data/F4SE/Plugins/ReflectDamage.trace` marker enables diagnostic logging at launch.

## Tests and limits

Behavioral logs and the binary audit are in `verification/damage-shield`.
The optional `REFLECT_DAMAGE_BUILD_TESTS` CMake option builds a separate
`ReflectDamageTests.dll`. This test plugin starts a fresh QASmoke session,
creates a test actor, checks real engine health values, and exercises live combat.
It is not part of the normal mod package. Do not install it for normal play.

Version 0.3.0 adds the following protection:

- Seven player limb-condition values reject negative damage commits. Limb and armor condition damage is blocked without creating extra reflected health damage.
- Six power-armor condition values reject negative damage commits while the player is inside power armor.
- The native `fPowerArmorPCArmorDamageMultiplier` is set to zero in memory at game-data initialization. This stops actual worn-piece durability loss. The NPC multiplier is not modified. The setting is not saved to an INI or save file.
- Actor death requests (Address Library ID 2229715, RVA 0xC61800) and direct `PlayerCharacter::KillImpl` calls (ID 2230339, RVA 0xCA00C0) reject player death before normal death handling. A positive finite damage amount is reflected with the existing recursion guard. Requests with no numeric damage are blocked without inventing a reflected amount.

All three entry signatures are checked before patching. The gateways copy complete instructions with no RIP-relative operands; total trampoline use is 93 of 128 bytes. `tests/AuditProtection.py` verifies the installed runtime binary and Address Library. Normal operation uses no polling or per-hit allocation.

`ProtectionTests.dll` is a separate temporary test plugin. It checks direct limb/armor damage, death calls, NPC passthrough, and two 30-second Deathclaw encounters with the player at 1 health. It compares both armor status values and all six actual T-45 piece-health values. This plugin is not included in the normal release. Logs and results for 0.3.0 are in `verification/protection-upgrade`.

The upgrade prevents new damage; it does not automatically repair pre-existing injuries or armor wear. Stagger, knockdown, radiation accumulation, and fusion-core consumption are outside this upgrade. Player kill requests are intentionally blocked, including explicit kill requests from scripts using these engine paths. Other mods that write condition/health storage directly can bypass entry hooks. Different runtimes and conflicting entry detours are not supported. Long playthroughs, every Deathclaw variant, and large third-party mod lists are not exhaustively tested.

CommonLibF4 and this project use the included GPL license and modding/linking
exceptions. Preserve upstream notices and provide corresponding source when
distributing a linked plugin.

