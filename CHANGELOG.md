# Changelog — mod-global-scaling

All notable changes to **`mod-global-scaling`** are documented in this file.

---

## [2.3.0] - 2027-01-02 — Independent Global Stat Multipliers, Visual Sizes Studio, Live Rank/Expansion/Target Tuning & 7-Tab `GlobalScalingUI`

### Added
- **Independent Global Stat Multipliers (`GlobalScaling.Mult.HP`, `Mult.Damage`, `Mult.Spell` — default `1.0`):**
  - Allows tuning enemy Health, Melee Damage, and Spells/DoTs/Heals independently on top of `Mult.General` across Overworld, Dungeons, Raids, and `CustomCreatures` without editing hundreds of per-instance lines.
- **1-Click Playstyle Presets (`.gscaling preset <name>`):**
  - Added 6 instant RAM-only playstyle presets: `solo_leveling` (Follow Me + QuestXP + Loot Gold + `0.75x HP` / `0.85x Dmg & Spell`), `solo_endgame` (Lv 80 + `0.60x HP` / `0.75x Dmg & Spell`), `group80` (standard `1.0x` Lv 80 baseline), `leader` (Follow Instance Leader + QuestXP + `1.0x`), `hardcore` (Lv 80 + `1.50x HP` / `1.35x Dmg & Spell`), and `blizzlike` (Native Lv `0` + `1.0x`).
- **Complete Live Visual Size Commands (`.gscaling size`):**
  - `.gscaling size ow <0|1|530|571|all> <trash> [elite] [rareElite] [rare] [boss]` — edits Overworld 5-rank sizes live in RAM.
  - `.gscaling size map <trashScale> [bossScale]` — edits current Dungeon/Raid map sizes live in RAM.
  - `.gscaling size target <scale|clear>` — edits per-entry `SizeOverride.Creatures` live in RAM.
  - `.gscaling size preset <blizzlike|heroic|epic|titanic|compact>` — applies instant visual size presets across all 4 continents and the current instance.
- **Live Rank, Expansion, Map & Target Overrides (`.gscaling set` & `.gscaling target`):**
  - Added `.gscaling set` keys for `multhp`, `multdmg`, `multspell`, `excludemap` (toggle current Map ID in `ExcludedMaps`), Overworld rank multipliers (`ow0..3hp/dmg/spell`), current Instance rank multipliers (`inst0..3hp/dmg/spell`), Expansion multipliers (`exp0..2hp/dmg/spell`), and Expansion spell/heal/DoT exponents (`exp0..2spexp`).
  - Added `.gscaling target exclude [on|off]`, `.gscaling target forceboss [on|off]`, and `.gscaling target custom <baseLvl|clear> [hp] [dmg] [spell]` to test exclusions, boss promotions, and `CustomCreatures` entries live in RAM.
- **Overhauled 7-Tab `GlobalScalingUI` v2.3.0 (`540 × 560` — Zero Contractions, Zero Overflow):**
  - **`Overview`:** Live summary card, 6 one-click **Playstyle Presets** with tooltips, full `FollowPlayer` & `FollowInstanceLeader` controls, and **`Exclude This Map`** toggle.
  - **`Scaling` (`/gscale config`):** Fixed base levels (`Overworld / Dungeon / Raid` + presets), alternating shaded table for all 5 global multipliers (`General`, `Overworld Only`, `Enemy Health`, `Enemy Melee Damage`, `Enemy Spells & DoTs`) with `- / + / Apply` & `0.5x–2x` presets, elemental compensation, environment/portrait toggles, and Quest XP / Corpse Loot Gold tuning.
  - **`Tuning` (`/gscale tuning`):** Dedicated live table to edit **Overworld Ranks** OR **Current Instance Ranks** (`Health / Damage / Spell & DoT`) plus **Expansion Multipliers & Spell Exponents** (`Vanilla`, `Burning Crusade`, `Wrath`).
  - **`Sizes` (`/gscale sizes`):** Dedicated Visual Size Overrides Studio (toggles, 5 Size Presets, 5-Rank Overworld Continent editor, Current Map editor, and Selected Creature Size Override with `0.5x–3.0x` pills).
  - **`Target` (`/gscale target`):** Real-time Target Inspector (now showing `Force Boss`, `Size Override`, and `CustomCreature` state via `TGT3`), `.gscaling setrank`, `Exclude Creature`, `Force Boss`, and live `CustomCreature` editor.
  - **`Promote` (`/gscale promote`):** Full-name toggles, 3 quick scenario buttons (`Overworld Dungeon`, `Overworld Raid`, `Elites -> Bosses`), custom area builder, and active area list.
  - **`Options` & Enlarged Floating HUD (`276 × 120`):** Added direct **`Sizes`** button on the HUD and expanded Minimap right-click menu.

### Fixed & Improved
- **Portable SFINAE Playerbot Detection (`IsBotSessionSafe`):** Upgraded `IsLikelyBotPlayer()` to detect `IsHeadless()` / `IsBot()` across AzerothCore / `mod-playerbots` forks and skipped Playerbots in `SyncVisualRankToNearbyPlayers`, `RevertAllVisualRanksOnMap`, and Quest Log visual refreshes.
- **MSVC `C1061`-Proof `HandleSetCommand`:** Refactored the `.gscaling set` dispatcher into flat lookup tables (`boolOpts`, `uintOpts`, `floatOpts`) for clean compilation across all Visual Studio toolsets.
- **Expanded Addon Protocol (`GSC`):** Added `STATEX`, `SIZES`, `OWRANKS`, `INSTRANKS`, and `TGT3` sync packets strictly for subscribed human players.

---

## [2.2.1] - 2026-12-31

### Fixed
- **Visual Size Override Compatibility (`mod-global-scaling-objectives`):** Added `IsExternalCustomSummon` (`creature->IsSummon()` + `UNIT_FLAG_IMMUNE_TO_NPC` `0x200`) to skip `SizeOverride.*` scale multipliers and scale reverts on companion-spawned `TempSummon` Wanted Bounties, Councils, and Escorts across `ApplyScalingToCreature` and `SchedulePeriodicCheck`. Custom `.ini` model scales are preserved while full level, health, damage, and spell scaling remain active.

---

## [2.2.0] - 2026-12-30

### Added
- **Companion WoW 3.3.5a Client Addon (`addons/GlobalScalingUI/`):**
  - **5-Tab Control Panel (`/gscale` or `/gscaling`, avoiding conflict with GearScore `/gs`):**
    - **Overview:** Live module status, active zone & effective base level/source (`Fixed`, `Follow`, `Leader`), fixed base levels, global/overworld/elemental multipliers, `QuestXP` & `BaseGold` states, portrait/size flags, full 1-click `FollowPlayer` & `FollowInstanceLeader` controls (`Follow Me`, `Follow Off`, `Leader ON/OFF`, custom player input + `Use Target`, plus live `FP OW / Dun / Raid / Around / Offline Fallback / Priority / Radius` controls), and quick actions (`Toggle ON/OFF`, `Update Nearby`, `Toggle HUD`, `Chat Info`, `Resync Now`, `.reload config`).
    - **Config (Live RAM Tuning — `/gscale config`):** Real-time admin tuning directly in server memory with zero `.conf` edits — adjust Fixed Base Levels (`OW`, `Dungeon`, `Raid`, plus `All: 0 (Native) / Lv 60 / Lv 70 / Lv 80` presets), Difficulty & Elemental Multipliers (`Mult.General` & `Mult.Overworld` with `-`/`+` steppers and `0.5x`–`2.0x` presets, `ElementalMeleeMult`, `ElementalWeaponSpellMult`), Environments & Visuals (`Dungeons`, `Raids`, `BG/Arena`, `Portraits`, `Size OW`, `Size Maps`, `Friendly Size`), and Rewards (`QuestXP`, `MaxGold`, `Quest Visual`, `QXP Mult`, `MaxGold Mult`, `BaseGold`, `Gold MaxRatio`), plus a 1-click **Restore `.conf`** button (`.reload config`).
    - **Target Inspector & SetRank (`/gscale target`):** Real-time creature inspector (Master/Difficulty Entry, Environment, Native → Live level, Native → Effective rank & rank source, Config multipliers, Intrinsic `CreatureBaseStats` ratios, Effective Loot Gold multiplier, visual scale, and live HP/Armor/AP) paired with 1-click `.gscaling setrank` buttons (`Normal`, `Elite`, `MiniBoss`, `Skull Boss`, `Rare`, `Reset Native`).
    - **Dynamic Rank Promotion Builder (`/gscale promote`):** Live toggles for global Overworld promotion (`Trash>Elite`, `Elite>Boss`, `City NPCs`) and map scopes (`In Dun`, `In Raid`, `In BG`), custom-radius/mode area creator (`Create Area Here`), active promoted area list with `[This Map]` indicator, and 1-click `Clear All & Revert`.
    - **Options:** Individual display/behavior toggles, `/gscale demo` HUD & toast preview, and `Reset Window Positions`.
  - **Movable Floating Status HUD (`/gscale hud`) & Draggable Minimap Button:** Live compact overlay with quick `Panel` / `Update` / `Area +` (`Clear`) buttons, plus a draggable Minimap icon (`195°` default angle to sit cleanly alongside `GlobalScalingLootUI`) with a right-click quick action menu (including direct `Open Live Config`).
  - **Creature Tooltips, Zone Entry Banners, Quest Gold Toasts & Blizzard `Interface → AddOns` Panel:** Adds `[GS]` lines to creature tooltips, discreet Dungeon/Raid entry banners, clickable toasts on scaled max-level quest gold bonuses (`QuestXP.AffectMaxLevel = 1`), and native integration under **Interface → AddOns → Global Scaling**.
- **Server-Side Live RAM Tuning Command (`.gscaling set <key> [value]` — Administrator):**
  - Allows instant in-memory modification of Fixed Base Levels (`owlevel`, `dunlevel`, `raidlevel`, `alllevels`), Multipliers (`multgen`, `multow`, `elemmelee`, `elemweapon`, `questxpmult`, `questgoldmult`, `goldmaxratio`), Toggles (`dungeons`, `raids`, `bg`, `questxp`, `questmaxgold`, `questvisual`, `gold`, `visualrank`, `sizeow`, `sizemaps`, `sizefriendly`), and Follow/Promote scopes (`fpow`, `fpdun`, `fpraid`, `fponlyaround`, `fpradius`, `fpfallback`, `ildun`, `ilraid`, `ilprio`, `prdun`, `prraid`, `prbg`, `prradius`) with automatic creature/instance/quest-log refreshes and zero `.conf` writes.
- **Server-Side Silent Addon Sync Protocol (`CHAT_MSG_ADDON`, prefix `GSC`):**
  - Added `.gscaling sync [target]` (Player permission) and `GlobalScaling.AddonSync` config toggle (default `1`) — strictly targets subscribed human players with **zero packets sent to Playerbots** and zero SQL/MPQ modifications.
  - Automatically broadcasts live state updates to subscribed addon users on `.reload config`, `.gscaling set`, `.gscaling toggle`, `.gscaling update`, `.gscaling follow`, `.gscaling promote *`, tracked player logout, and level-up events, plus live target updates on `.gscaling setrank` and `QGOLD` notifications in `OnPlayerCompleteQuest`.

### Upgrading from v2.1.x
- Pull the updated `src/GlobalScaling.hpp` and `src/GlobalScaling.cpp` and recompile `worldserver`.
- Optionally add `GlobalScaling.AddonSync = 1` to your active `configs/modules/mod_global_scaling.conf` (defaults to `1` if omitted).
- Copy `addons/GlobalScalingUI/` into `<WoW_3.3.5a>/Interface/AddOns/GlobalScalingUI/` and enable **Global Scaling UI** on the character select screen.

---

## [2.1.4] - 2026-12-23

### Fixed
- **Player-Reflected Enemy Spells & DoTs (`ModifySpellDamageTaken`, `ModifyPeriodicDamageAurasTick`):** Scaled enemy spells and periodic effects reflected back by players (e.g., Protection Warrior `Spell Reflection` / `Improved Spell Reflection`) so they match the creature's scaled spell output instead of dealing unscaled native damage. Handles both AzerothCore reflection paths (`attacker == target` creature self-hits and player-attributed reflected spells) while keeping existing enemy-reflect safeguards fully intact.
- **Native Scale Resolution & Combat `SizeOverride` Stability (`BuildCleanBaseStats`, `ApplyScalingToCreature`, `SchedulePeriodicCheck`):** Added `ResolveSafeNativeScale` (reading `CreatureModel::DisplayScale` with safe fallback) to prevent spawns with temporary shrink animations from poisoning `OriginalScale` and `templateNativeStatsCache`. Added `ComputeEffectiveTargetScale` so `SizeOverride` stays maintained in combat and composes `SPELL_AURA_MOD_SCALE` modifiers cleanly on top of overridden sizes, while respecting `SPELL_AURA_TRANSFORM`, `SPELL_AURA_MOD_SHAPESHIFT`, evade states, and hidden script display IDs (`11686`).

### Improved
- **Zero-Lock Player Spell Fast Path (`HasPotentialReflectContext`, `IsReflectableMagicSpell`, `IsConfirmedPlayerReflectedSpell`):** Regular player and playerbot casts now exit before acquiring `ConfigRWLock` or `CacheMutex`, while strict filtering ensures learned player spells, equipped item effects, enchant/trinket procs, and same-class family procs are never scaled.

---

## [2.1.3] - 2026-12-17

### Added
- `GlobalScaling.AffectBattlegroundsAndArena` (default `0`) to optionally enable or keep scaling disabled inside Battlegrounds and Arenas.
- `GlobalScaling.Overworld.DynamicRank.AffectBattlegroundsAndArena` (default `0`) to control dynamic rank promotion inside Battlegrounds and Arenas.
- Auto-discovery of custom `GlobalScaling.Instance.<map>.<diff>.Rank.*` configuration keys via `sConfigMgr->GetKeysByString` (no recompilation needed for custom instances/difficulties).
- Intrinsic `CreatureBaseStats` ratios (`HP`, `Dmg`, `Spell`, `DoT`, `Heal`, `CoreSpell`) and effective loot gold multiplier readout in `.gscaling status`.

### Improved
- Reduced `CacheMutex` write contention in `ApplyScalingToCreature` from up to 6 write locks to a single commit per scaling pass.
- Cached combat multipliers (`Damage`, `Spell`, `DoT`, `Heal`) per creature to avoid redundant `ConfigRWLock` lookups and `GetCreatureScaleContext` recalculations on every spell hit, DoT tick, or heal tick.
- Added proximity deduplication in `SchedulePlayerScalingWatchdog` to prevent redundant grid scans when multiple players or playerbots are grouped together.
- Skipped redundant `ScheduleAttackableSync` polling on creatures that spawn already attackable, and avoided unnecessary in-combat damage rewrites when `UNIT_FIELD_MINDAMAGE` has not drifted.
- Reduced per-creature cache footprint by removing unused `OriginalStats[2]` and freed per-player `playerSentVisualRanks` entries on logout.

### Fixed
- Persisted `EffectiveNativeLevel` in `CachedBaseStats` so combat spell/DoT/heal hooks use the resolved baseline on summoned/encounter triggers.
- Added overflow-safe clamping (`SafeScaleInt32` / `SafeScaleUInt32`) in spell damage, periodic damage, and heal hooks.
- Unified Dungeon / Raid / Battleground environment checks via a single `GetMapEnv` helper.
- Prevented max-level quests from visually scaling in `SMSG_QUEST_QUERY_RESPONSE` when `GlobalScaling.QuestXP.AffectMaxLevel = 0`.
- **Temporary In-Combat MaxHealth Pool Scaling (e.g., Halazzi Split Phases):** Added `TempScaledMaxHealth` tracking in `CachedBaseStats` and a generic guard in `SchedulePeriodicCheck` so creatures whose scripts temporarily lower `MaxHealth` below `OriginalMaxHealth` during combat (without active max-HP auras) are scaled proportionally using `ScaledMaxHealth / OriginalMaxHealth` while preserving damage already taken and resetting cleanly on merge, revert, or out-of-combat ticks.

---

## [2.1.2] - 2026-12-16

### Fixed
- **Physical Ranged & Shield Ability Scaling (e.g., `Throw`, `Shoot`, `Shield Slam`):** Added a `BuildCleanBaseStats` fallback so `MinRangedDmg` / `MaxRangedDmg` default to native melee damage when AzerothCore leaves `UNIT_FIELD_MINRANGEDDAMAGE` at `0.0f` on spawn. Updated `ModifySpellDamageTaken` so physical ranged (`DmgClass == SPELL_DAMAGE_CLASS_RANGED`, `EquippedItemClass == 2`) and shield (`EquippedItemClass == 4`, Shield subclass) `SCHOOL_DAMAGE` abilities scale with physical `Damage` multipliers (`IntrinsicDmgScale` / `ctx.Mults.Damage`, or `IntrinsicCoreSpellScale` when `0x00080000` is set) with an anti-double-dipping guard for core-injected ranged weapon damage.
- **Boss Hazard & Trigger Native Baseline Resolution (e.g., Zul'jin's Feather Vortex):** Added `ResolveEffectiveNativeBaseline` so triggers, untargetable/non-attackable utility NPCs, and low-level placeholder summons inherit their summoner's native level/expansion (or fall back to the dungeon/raid map's expansion and minimum instance level), preventing extreme spell over-scaling from unused/mismatched `creature_classlevelstats` expansion columns and exponents.
- **Scripted Boss Scaling Resilience (e.g., Halazzi in Zul'Aman):** Added a lightweight player-side scaling watchdog (`SchedulePlayerScalingWatchdog` on `player->m_Events`, tracked via `activePlayerWatchdogs`) that periodically scans nearby creatures (`UpdateDistance`, clamped to `100–250 yd`) to catch bosses whose `Reset()` or `KillAllEvents(false)` reverts stats or clears creature-side timers before combat.
- **Periodic Check Re-Arming:** `RefreshCreaturesInRange` now re-arms `SchedulePeriodicCheck` after applying scaling, keeping periodic monitoring active after `.gscaling update`, map transitions, and live config/command refreshes.
- **Combat & Aura-Safe Visual Scale Handling:** Prevented `SchedulePeriodicCheck` and `ApplyScalingToCreature` from overwriting `OBJECT_FIELD_SCALE_X` during combat, on creatures without a `SizeOverride`, or while `SPELL_AURA_MOD_SCALE`, `SPELL_AURA_TRANSFORM`, or `SPELL_AURA_MOD_SHAPESHIFT` auras are active—fixing size rubber-banding on phase/buff bosses such as *Halazzi* and *Hex Lord Malacrass*.
- **Heal & HoT `RealPointsPerLevel` Anti-Double-Dipping:** Extended proportional core `RealPointsPerLevel` inflation stripping (`nativeHeal / scaledHeal`) to `ModifyHealReceived` for direct heals (`SPELL_EFFECT_HEAL`), HoTs (`SPELL_AURA_PERIODIC_HEAL`), and hybrid direct + HoT spells (e.g., *Regrowth*), achieving parity with `ModifySpellDamageTaken` and `ModifyPeriodicDamageAurasTick`.

---

## [2.1.1] - 2026-12-14

### Fixed
- **Expansion-jump scaling for core level-scaled spells (`0x00080000`):** Added `IntrinsicCoreSpellScale` (`BaseDamage[targetExp] / BaseDamage[nativeExp]`, clamped `1.0x–4.0x`) across `ModifySpellDamageTaken`, `ModifyPeriodicDamageAurasTick`, and `ModifyHealReceived` so generic Vanilla/TBC spells (e.g., *Shadow Bolt* `9613`/`20791`/`20825`, *Fireball* `9053`) match native WotLK Level 80 baselines while remaining strictly `1.0x` when `targetExp == nativeExp`.
- **Proportional `RealPointsPerLevel` double-dipping normalization (`ModifySpellDamageTaken`, `ModifyPeriodicDamageAurasTick`):** Stripped core level-growth inflation proportionally (`nativeDmg / scaledDmg`) before applying `totalSpellMult` on spells with `RealPointsPerLevel > 0` (e.g., *Fevered Plague* `16186`), preventing double-scaling at all level gaps while preserving random rolls and tank mitigation.
- **Dynamic `CastCustomSpell` direct & periodic double-dipping (`ModifySpellDamageTaken`, `ModifyPeriodicDamageAurasTick`):** Prevented re-scaling of runtime-injected damage on zero-base `Spell.dbc` carrier spells (`BasePoints <= 0`, `maxBp <= 1`, `RealPointsPerLevel <= 0`), cleave procs (**Blade Flurry** `22482`, **Sweeping Strikes** `12723` / `26654`), and periodic-echo auras (**Deep Wounds** `12721`, **Ignite** `12654`), while preserving priority for explicit `CustomDamageSpells` / `CustomMeleeSpells` config overrides.
- **Per-spawn memory leak in delayed attackable watcher (`OnCreatureAddWorld`):** Replaced the self-capturing `std::shared_ptr` lambda with `GlobalScaleConfig::ScheduleAttackableSync` to eliminate reference-cycle RAM retention and unused capture warnings.
- **Compiler warnings & revert cache consistency (`OnUnitEnterCombat`, `ApplyScalingToCreature`):** Removed dead variables in `OnUnitEnterCombat`, dropped the unused `<memory>` header, normalized whitespace, and reset `CachedBaseStats::ScaledScale` to `OriginalScale` on scaling revert.

---

## [2.1.0] - 2026-12-13

### Added
- **Quest XP Scaling (`QuestXP.dbc`):** Upward-only quest XP scaling via `OnPlayerQuestComputeXP` using `QuestXP.dbc` at the player's current level (removes gray-quest decay, applies `Rate.XP.Quest` once with `GlobalScaling.QuestXP.Mult`, and skips non-daily repeatables, zero-XP quests, and auto-scaled quests).
- **Dynamic Visual Quest Level (`SMSG_QUEST_QUERY_RESPONSE`):** Patches displayed quest levels in-flight (upward-only, capped at `CONFIG_MAX_PLAYER_LEVEL`) and refreshes active quest log entries on level-up (`OnPlayerLevelChanged`).
- **Max-Level Quest Gold Scaling:** Converts scaled `QuestXP.dbc` base XP at max level (`6 copper` per base XP × `GlobalScaling.QuestXP.MaxLevelGoldMult`) in `OnPlayerCompleteQuest` and grants the bonus difference over `RewMoneyMaxLevel` with a chat notification.
- **Creature Loot Money Scaling (`BaseGold` Median Table):** Zero-SQL in-memory `BaseGold[expansion][level]` curve built at startup (`OnStartup`) from normal (`rank == 0`) `creature_template` gold drops with linear interpolation, level-5 floor, and `GlobalScaling.Gold.MaxRatio` clamp; applied once per slain creature via `OnPlayerBeforeLootMoney` and `SMSG_LOOT_RESPONSE` packet patching (with live `creature->loot.gold` sanity check).
- **Configuration options (`mod_global_scaling.conf`):** Added `GlobalScaling.QuestXP.Enable`, `GlobalScaling.QuestXP.Mult`, `GlobalScaling.QuestXP.AffectMaxLevel`, `GlobalScaling.QuestXP.MaxLevelGoldMult`, `GlobalScaling.QuestXP.VisualLevel.Enable`, `GlobalScaling.Gold.Enable`, and `GlobalScaling.Gold.MaxRatio`.

### Changed
- **`.gscaling info`:** Now displays active status and multipliers for Quest XP Scaling and Creature Loot Gold Scaling.

### Fixed
- **Delayed-spawn & event-locked creatures (`OnCreatureAddWorld`, `OnUnitEnterCombat`):** Added an attackable-state watcher (`UNIT_FLAG_NON_ATTACKABLE` / `UNIT_FLAG_NOT_SELECTABLE`, polling every `500 ms` up to ~12s) and full combat-pull resync from cached native `baseStats` so delayed/scripted spawns (e.g., Shadowmoon Infernals) and pre-spawned locked bosses (e.g., *High Priest Neferset*) receive full HP, mana, damage, scale, and visual rank scaling without double-scaling or manual `.gscaling update`.
- **Visual model scale persistence (`CachedBaseStats::ScaledScale`, `SchedulePeriodicCheck`):** Cached each scaled creature's target `OBJECT_FIELD_SCALE_X` (`OriginalScale * scaleMult`) and added a lightweight periodic scale realignment (`> 0.001f` drift check) to counter spawn animations and simultaneous multi-event scripts (e.g., overlapping meteor spawns) without redundant stat recalculation in combat.

### Upgrading from v2.0.0
- Add the new `GlobalScaling.QuestXP.*` and `GlobalScaling.Gold.*` keys to your active `configs/modules/mod_global_scaling.conf`.
- Update Overworld/Instance `.Gold` multipliers from `mod_global_scaling.conf.dist` (and review column 9 in any personal `GlobalScaling.CustomCreatures` entries).

---

## [v2.0.0] — `CreatureBaseStats` Engine & Vanilla Drift Normalization

### Added
- **`CreatureBaseStats` (`creature_classlevelstats`) Scaling Engine:** Replaced legacy exponential stat curves for HP, Mana, Melee/Ranged/Off-Hand Damage, and Armor with exact native class/level/expansion ratios from `sObjectMgr->GetCreatureBaseStats`, preserving each creature's `unit_class`, `ModHealth`, and `DamageModifier`.
- **Vanilla Lv 20–60 `HealthModifier` Drift Normalization:** Automatically strips Blizzard's progressive `1.025x`–`1.35x` Vanilla `HealthModifier` drift when projecting Vanilla (`expansion = 0`) mobs onto TBC/WotLK tables (`targetExp >= 1`), aligning standard Vanilla Lv 20–60 mobs (~12,600 HP at Level 80) while preserving genuine heavy archetypes (e.g., Vanilla bears) and excluding TBC/WotLK Overworld maps (`530`, `571`).
- **Clean Native Baseline Cache (`BuildCleanBaseStats`):** Validates live stats against `CreatureBaseStats` and maintains a clean per-entry native snapshot (`templateNativeStatsCache`) to prevent caching already-scaled stats on respawns, morphs, or reloads.
- **Active Scaling & Core Spell Safeguards:** Added `isActivelyScaled` guards on spell/DoT/heal hooks and `0x00080000u` (`SPELL_ATTR0_SCALES_WITH_CREATURE_LEVEL`) bitmask detection to prevent double-dipping on core level-scaled creature spells.

### Changed & Removed
- Removed legacy `MinNativeLevel`, `CatchUp.*`, and `Exponent.*.{HP|Mana|Damage|Armor}` config keys (spell/heal/DoT exponents remain configurable per expansion and are now anchored to `CreatureBaseStats` damage progression with a Level 5 native floor).

### Upgrading from v1.x
- Replace your active `configs/modules/mod_global_scaling.conf` with a fresh copy of `mod_global_scaling.conf.dist` before re-applying custom overrides.

---

## [v1.0.0] — Initial Release

### Added
- **In-Memory Global Scaling Architecture:** Scales Vanilla, TBC, and WotLK Overworld zones, 5-man Dungeons, Raids, and World Bosses upward in memory with no permanent SQL edits, clean stat/level reversion, and hot-reload support (`.reload config` + `.gscaling update`).
- **Granular Per-Instance, Per-Difficulty & Per-Rank Tuning:** Individual `.conf` configurations for all Vanilla, TBC, and WotLK dungeons and raids across 5 rank tiers (`Trash`, `Commander`, `BossNonSkull`, `BossSkull`, `Trigger`), plus Overworld ranks, `CustomCreatures`, spell overrides, and `SizeOverride` visual scaling with friendly/reputation NPC protection.
- **Dynamic Level Tracking:** Playerbot-safe `FollowPlayer` (named character with optional Overworld proximity radius and multi-alt handoff) and `FollowInstanceLeader` (per-instance group/raid leader tracking).
- **Rank Overrides & Dynamic Overworld Promotion:** `ForceCreatureRanks`, `ForceBossCreatures`, live `.gscaling setrank`, and `.gscaling promote` commands with live client portrait frame updates (`SMSG_CREATURE_QUERY_RESPONSE`).
- **Combat Safeguards:** Armor-bypass compensation for elemental melee (`ElementalMeleeMult`) and elemental weapon spells (`ElementalWeaponSpellMult`), player pet/guardian exclusions, hostile heal/proc blocking, reflected spell protection, mana burn/drain exclusions, and strict corpse/loot safety checks.
