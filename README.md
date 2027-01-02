# mod-global-scaling (AzerothCore 3.3.5a)

![mod-global-scaling](https://raw.githubusercontent.com/mama128/mod-global-scaling/main/banner.png)

**`mod-global-scaling`** is an in-memory C++ module for **AzerothCore 3.3.5a (Wrath of the Lich King)** built and balanced **primarily for Level 80 endgame content**. It dynamically scales world zones, dungeons, raids, world bosses, legacy quest XP/gold, and creature corpse money drops across **Vanilla**, **The Burning Crusade**, and **Wrath of the Lich King** so legacy content stays challenging and rewarding at max level with no permanent database edits.

Instead of flat, one-size-fits-all multipliers, all default settings are tuned around **Level 80 endgame gear and encounters** using **AzerothCore's native `CreatureBaseStats` (`creature_classlevelstats`) engine**, **automatic Vanilla Lv 20–60 `HealthModifier` drift normalization**, **per-expansion spell/heal/DoT exponents**, **`QuestXP.dbc` quest reward scaling**, **a startup-built `BaseGold` median loot money table**, **individual per-instance / per-difficulty configurations**, and **optional live Overworld/Dungeon/Raid rank promotion**.

**Level scaling** runs **upward-only** in memory (creatures scale up in level or revert cleanly to their cached native stats, without downgrading below their native level), while **stat multipliers** can be set above or below `1.0` to make encounters harder or easier. The module is also designed to stay **Playerbot-safe**. For players who want non-80 progression or custom brackets, it offers optional dynamic level-tracking modes, **`FollowPlayer`** (Overworld/solo) and **`FollowInstanceLeader`** (per-instance group/raid leader), which can be paired with custom `.conf` multipliers and `QuestXP.dbc` scaling.

It also ships with an **optional (but strongly recommended) lightweight Lua client addon (`addons/GlobalScalingUI/`)** that syncs in real time via `CHAT_MSG_ADDON` (prefix `GSC`, zero packets sent to Playerbots) to provide a movable **Floating Status HUD**, a spacious **7-tab Control Panel (`/gscale`)** (`Overview`, `Scaling`, `Tuning`, `Sizes`, `Target`, `Promote`, `Options`) featuring **6 one-click Playstyle Presets**, **independent global Health / Damage / Spell multipliers**, **live Overworld / Instance Rank & Expansion tuning**, a dedicated **Visual Size Overrides Studio**, a **real-time Target Scaling Inspector & live Target/CustomCreature overrides**, subtle creature tooltip hints, dungeon/raid entry banners, scaled max-level quest gold toasts, and a native **Interface → AddOns** options panel.

> **Want scaled creatures, dungeons, raids, quests, and chests to also drop level-appropriate equipment (with optional Personal Loot, boss emblems & UI addon)?** Check out **[mod-global-scaling-loot](https://github.com/mama128/mod-global-scaling-loot)**.
>
> **Want dynamic Overworld Zone Objectives, Wanted Bounty Hunts (with live compass radar), Dungeon/Raid Objectives, Daily Contracts, and Streak rewards (with an optional live-tuning UI addon)?** Check out **[mod-global-scaling-objectives](https://github.com/mama128/mod-global-scaling-objectives)**.
>
> **Want to add Mythic+-style Dungeon/Raid Affixes, Vanilla/TBC immunity fixes, custom boss spells, or RAM-only RP overhauls (with an optional live-tuning UI addon)?** Check out **[mod-epic-bosses](https://github.com/mama128/mod-epic-bosses)**.
>
> **Want to rebalance classes, spells, talents, glyphs, procs, SP/AP coefficients, and pets live via `.ini` files (with an optional live tooltip addon)?** Check out **[mod-class-balancing](https://github.com/mama128/mod-class-balancing)**.

> 📋 **Recent Changes:** See [CHANGELOG.md](CHANGELOG.md) for the full version history.

---

## 🛡️ Non-Intrusive & Safe In-Memory Architecture

*⚠️ **Important Note:** This module scales non-critter creatures, quest XP/gold rewards, and corpse money drops **dynamically in memory** (on-the-fly). **It makes zero permanent changes to your server database (SQL)** and requires **zero client MPQ patches**. If you disable the module or change your configuration, creatures cleanly revert to their native Blizzard default values without requiring a database rollback.*

- **Low Overhead & Bot-Friendly:** Single-commit RAM cache updates, cached per-creature combat multipliers, and proximity-deduplicated watchdog scans keep CPU and memory usage minimal even on servers running `mod-playerbots`, while the optional companion addon strictly targets subscribed human players (**zero `CHAT_MSG_ADDON` packets sent to Playerbots**).

---

## 🎯 What to Expect (Design Philosophy & Baselines)

<details>
<summary><strong>Click to view Tier 10 endgame baselines & v2.2.0 balancing note</strong></summary>

When installing this module with the default configuration (`mod_global_scaling.conf.dist`), players can expect the entire world of Azeroth, Outland, and Northrend to be calibrated around **Tier 10 (Patch 3.3.5a) endgame standards**:

- **Overworld Zones (Vanilla, TBC, WotLK):** All eligible creatures & NPCs (excluding critters) are scaled to Level 80+ (+1 for Elites/Rares, +2 for Rare Elites, +3 for Bosses), turning questing zones and outdoor elite areas into max-level endgame zones with consistent WotLK Level 80 baselines across expansions.
- **All 5-Man Dungeons (Vanilla, TBC Normal/Heroic, WotLK Normal/Heroic):** Calibrated toward **WotLK Tier 10 Heroic Dungeons** (*Forge of Souls*, *Pit of Saron*, and *Halls of Reflection* Heroic).
- **10-Man & 20-Man Raids (Zul'Gurub, AQ20, Karazhan, Zul'Aman, WotLK 10-Man):** Calibrated toward **Icecrown Citadel 10-Man Heroic / Ruby Sanctum 10-Man Heroic**.
- **25-Man & 40-Man Raids (MC, BWL, AQ40, TBC 25-Man, WotLK 25-Man):** Calibrated toward **Icecrown Citadel 25-Man Heroic / Ruby Sanctum 25-Man Heroic**.
- **World Bosses (Kazzak, Doomwalker, Azuregos, Dragons of Nightmare):** Individually overridden to Level 83 Skull Bosses calibrated toward **Icecrown Citadel 25-Man Heroic / Ruby Sanctum 25-Man Heroic**.
- **Legacy Rewards (Optional Quest XP & Corpse Money):** Corpse copper/silver/gold scales automatically toward WotLK baselines via the startup `BaseGold` median table (enabled by default), while optional `QuestXP.dbc` scaling keeps legacy quests rewarding during leveling and converts scaled XP into bonus gold at Level 80.
- **Battlegrounds & Arenas:** Excluded by default (`GlobalScaling.AffectBattlegroundsAndArena = 0`) to preserve native PvP NPC tuning in maps like Alterac Valley and Isle of Conquest, and can be enabled optionally in the config or live via `/gscale config`.

> **Balancing Note (v2.2.0):** With the scaling architecture standardized since v2.1.1 (barring any undiscovered bugs) and v2.1.3–v2.2.0 focusing strictly on quality-of-life, bug fixes, performance, optional features (Battlegrounds/Arena support), live RAM tuning (`.gscaling set`), and the new `GlobalScalingUI` companion addon, no balance values have been altered. To avoid disrupting existing setups—especially for users who prefer using **Global Multipliers** to increase or decrease difficulty—the current overworld, instance, and raid multiplier configuration remains the default "not too easy, not too hard" baseline geared toward WotLK endgame progression (ICC / Ruby Sanctum gear level). These defaults will stay unchanged unless, of course, an even better architecture is developed.
>
> From there, feel free to handle final balancing however you see fit via `mod_global_scaling.conf` or live in-game via `/gscale config`—increase multipliers for a tougher challenge, or lower them (even below `1.0`) to tailor the experience to your liking.

</details>

---

## ✨ Key Features

<details>
<summary><strong>1. Exact <code>CreatureBaseStats</code> Scaling, Vanilla Drift Normalization & Spell Exponents</strong></summary>

Rather than approximating stat growth with exponential curves across expansions, `v2.x` computes scaling ratios directly from AzerothCore's **`creature_classlevelstats`** table (`sObjectMgr->GetCreatureBaseStats`) between each creature's native `SpawnLevel`/expansion and target level/expansion (upward-only, preserving each creature's `unit_class`, `ModHealth`, and `DamageModifier`):
- **Health (HP)**
- **Mana**
- **Melee / Ranged / Off-Hand Weapon Damage & Attack Power (Damage)**
- **Armor** (automatically capped at `10,643` unless the creature's native armor is already higher)
- **Vanilla Lv 20–60 `HealthModifier` Drift Normalization:** In the WotLK 3.3.5a database, Vanilla Lv 1–20, TBC, and WotLK standard mobs generally use `HealthModifier = 1.0`, whereas Vanilla Lv 21–60 mobs step up progressively from `1.025` to `1.35`. When projecting Vanilla (`expansion = 0`) creatures onto TBC/WotLK tables (`targetExp >= 1`), the module automatically strips up to that expected drift curve based on `max(SpawnLevel, maxlevel)` so mid/high Vanilla zones (e.g., Plaguelands, Winterspring) align cleanly with WotLK Level 80 baselines (~12,600 HP). Genuine heavy archetypes (such as Vanilla bears with higher modifiers) keep their relative bonus, creatures with `ModHealth <= 1.0` are never penalized, and TBC/WotLK Overworld maps (`530`, `571`, including Lv 58 Hellfire Peninsula) are strictly excluded.
- **Direct Spell Damage (Spell)**, **Healing Spells (Heal)**, and **Periodic Damage (DoTs):** Anchored to the `CreatureBaseStats` damage progression (with a Level 5 native floor to prevent low-level DBC `BasePoints` spikes) and modulated by per-expansion exponents (`GlobalScaling.Exponent.*.{Spell|Heal|DoT}`). Percentage-based heals (`SPELL_EFFECT_HEAL_PCT`) and percentage-based DoTs (`SPELL_AURA_PERIODIC_DAMAGE_PERCENT`) are automatically excluded.

*(Note: **Spell Resistances (`Resistance`)** use flat configured multipliers rather than class/level ratios, and **Gold** uses its own startup-built `BaseGold` median table described in Section 3.)*

</details>

<details>
<summary><strong>2. Quest XP & Max-Level Gold Scaling (<code>QuestXP.dbc</code>)</strong></summary>

Bring legacy Vanilla and TBC quests in line with your character's progression using Blizzard's native **`QuestXP.dbc`** table (`GlobalScaling.QuestXP.*`, disabled by default):
- **Native Difficulty Tiers Preserved:** Reads each quest's `RewardXPDifficulty` (`1`–`9`) from `QuestXP.dbc` at the player's current level, keeping normal, elite, and dungeon quests properly weighted relative to one another.
- **No Gray-Quest Decay & Upward-Only:** Eliminates gray-quest XP penalties on lower-level quests while applying the server's `Rate.XP.Quest` once. Quests whose native level is already higher than the player's level remain untouched, and non-daily repeatable turn-ins (such as cloth turn-ins) are excluded to prevent exploits.
- **Max-Level Gold Conversion (`QuestXP.AffectMaxLevel = 1`):** At max level (e.g., Level 80), automatically calculates the standard WotLK 3.3.5a XP-to-gold conversion (`6 copper` per base `QuestXP.dbc` point × `MaxLevelGoldMult`) and grants the bonus difference above the quest's native max-level gold reward upon completion, printing a summary line in chat (and showing a clickable gold toast if `GlobalScalingUI` is installed).
- **In-Memory Quest Log Level & Color Sync (`QuestXP.VisualLevel.Enable = 1`):** Patches outgoing `SMSG_QUEST_QUERY_RESPONSE` packets in memory so scaled quests show the player's current level and appropriate yellow difficulty color in the Quest Log and Quest Details window—automatically refreshing active quests on level-up without modifying the database.

| Option | Default | Description |
| :--- | :--- | :--- |
| `GlobalScaling.QuestXP.Enable` | `0` | Master toggle for `QuestXP.dbc` upward quest XP and max-level gold scaling. |
| `GlobalScaling.QuestXP.Mult` | `1.0` | Additional multiplier on scaled leveling quest XP (`1.0` = exact `QuestXP.dbc` × `Rate.XP.Quest`). |
| `GlobalScaling.QuestXP.AffectMaxLevel` | `1` | Awards the scaled max-level XP-to-gold bonus difference on quest turn-in at Level 80. |
| `GlobalScaling.QuestXP.MaxLevelGoldMult` | `1.0` | Multiplier applied to the max-level XP-to-gold conversion (`1.0` = exact 6 copper/XP rate). |
| `GlobalScaling.QuestXP.VisualLevel.Enable` | `1` | Patches `SMSG_QUEST_QUERY_RESPONSE` in memory so scaled quests display the player's level/color in the Quest Log. |

</details>

<details>
<summary><strong>3. Creature Loot Money Scaling (<code>BaseGold</code> Median Table)</strong></summary>

Scale legacy corpse copper drops cleanly without arbitrary exponential formulas (`GlobalScaling.Gold.*`, enabled by default):
- **Database-Driven `BaseGold[expansion][level]` Table:** At server startup (`OnStartup`), the module scans loaded normal (`rank == 0`) `creature_template` rows in RAM to build a median native copper drop table per expansion and level (with linear interpolation for sparse levels and a Level 5 floor to smooth starter-zone variance). Zero extra SQL queries are run.
- **Money Drops Only:** Modifies **strictly** corpse money (`loot->gold`). Item drops, drop chances, reputation gains, kill XP, and pickpocketing are completely untouched, and creatures that natively drop `0` copper stay at `0`.
- **Loot Window & Group Split Sync:** Updates `creature->loot.gold` and patches `SMSG_LOOT_RESPONSE` so the loot window shows the exact scaled silver/gold before looting, backed by an `OnPlayerBeforeLootMoney` fallback for auto-loot and Playerbots plus a per-corpse `LootGoldScaled` guard so reopening a corpse never double-scales its money.
- **Kill-Level Snapshot on Corpses:** `EffectiveGoldMult` is computed and cached while the creature is alive. If you kill a mob, level up on another mob, and return to loot the first corpse, it preserves the exact multiplier from the level it was slain—without ever modifying dead unit stats.

| Option | Default | Description |
| :--- | :--- | :--- |
| `GlobalScaling.Gold.Enable` | `1` | Master toggle for `BaseGold` corpse money drop scaling (`loot->gold` only). |
| `GlobalScaling.Gold.MaxRatio` | `20.0` | Upper safety cap on the intrinsic `BaseGold` ratio before applying `.Gold` rank/instance multipliers, preventing extreme outliers on starter mobs or legacy 40-man raid bosses. |

</details>

<details>
<summary><strong>4. Built-in C++ Combat & Cache Safeguards (Anti-One-Shot & Anti-Double-Dipping)</strong></summary>

- **Active Scaling Guard (`isActivelyScaled`):** Spell damage, periodic DoT ticks, and healing hooks verify that a creature is actively scaled before applying multipliers, preventing excluded, out-of-range, or unscaled creatures from receiving rank spell/DoT/heal multipliers.
- **Clean Native Baseline Cache (`BuildCleanBaseStats`):** Validates live stats against `CreatureBaseStats` and maintains a clean per-entry native snapshot (`templateNativeStatsCache`) so respawns, phase/entry morphs, or reloads do not accidentally cache already-scaled stats.
- **Core Level-Scaled Spells & Expansion-Jump Alignment (`0x00080000`):** Spells flagged with `SPELL_ATTR0_LEVEL_DAMAGE_CALCULATION` (`Attributes & 0x00080000u`, such as generic *Shadow Bolt*, *Fireball*, or *Armored Scorpid*'s *Poison*) already scale with creature level in AzerothCore using `CreatureBaseStats::BaseDamage[cInfo->expansion]`. To avoid level double-scaling while fixing under-scaled legacy spells whose immutable native expansion column stays unchanged in memory, the module applies only the expansion-jump ratio (`IntrinsicCoreSpellScale = BaseDamage[targetExp] / BaseDamage[nativeExp]`, clamped `1.0x–4.0x`) across direct damage, DoTs, and heals—aligning Vanilla and TBC generic spells with native WotLK Level 80 baselines while staying strictly `1.0x` whenever `targetExp == nativeExp` (e.g., Vanilla leveling `<= 60` or TBC `61–70`).
- **Proportional `RealPointsPerLevel` Anti-Double-Dipping:** Direct spells, periodic DoTs, direct heals, HoTs, and hybrid direct + HoT spells (such as *Fevered Plague* `16186` or *Regrowth*) with `RealPointsPerLevel > 0` in `Spell.dbc` automatically receive core level growth when a creature's level is raised. Before applying `totalSpellMult` / `totalHealMult`, the module strips that core level inflation proportionally (`native / scaled`) across all level gaps, preventing double-scaling while preserving random rolls, debuffs, and tank mitigation cooldowns.
- **Dynamic Proc & Echo Carrier Protection (`CastCustomSpell`):** Automatically detects zero/one-base `CastCustomSpell` echo/cleave/periodic carriers (such as *Blade Flurry* `22482`, *Sweeping Strikes* `12723`/`26654`, *Deep Wounds* `12721`, and *Ignite* `12654`) whose runtime damage is derived from an already-scaled hit, preventing double-dipping unless explicitly overridden in `CustomDamageSpells` / `CustomMeleeSpells`.
- **Weapon, Ranged & Shield Physical Ability Scaling (No Double-Dipping):** Abilities directly using weapon effects (`SPELL_EFFECT_WEAPON_DAMAGE`, `NORMALIZED_WEAPON_DMG`, `WEAPON_PERCENT_DAMAGE`) scale natively through scaled Melee/Ranged weapon damage (with an automatic melee-baseline fallback when AzerothCore leaves `UNIT_FIELD_MINRANGEDDAMAGE` at `0` on spawn) and are not double-multiplied by the spell hook. Physical `SCHOOL_DAMAGE` ranged attacks (*Throw*, *Shoot*) and shield attacks (*Shield Slam*, *Shield Bash*) automatically use armor-calibrated physical `Damage` scaling instead of `Spell` multipliers, guarded against double-dipping if core scripts already injected scaled ranged weapon damage.
- **Elemental Melee & Elemental Weapon-Spell Armor-Bypass Compensation (`ElementalMeleeMult` & `ElementalWeaponSpellMult`):** Raw boss melee damage is calibrated high to account for a Level 80 tank's physical armor mitigation (~65–70%). When an attack uses a non-physical school (Fire, Nature, Frost, Shadow, Arcane), it bypasses armor completely and would otherwise one-shot players. The module automatically detects and compensates for both cases independently (default `0.38`, configurable in `.conf` or live via `/gscale config`):
  - **`GlobalScaling.ElementalMeleeMult`:** Automatically compensates elemental melee auto-attacks (`creature_template.dmgschool != 0`, e.g., Fire/Nature/Water elementals) without affecting standard caster spells, unscaled Level 80 WotLK mobs, or manually tuned `CustomCreatures`.
  - **`GlobalScaling.ElementalWeaponSpellMult`:** Automatically compensates non-physical weapon-damage abilities (such as Captain Greenskin's Nature-school *Poisoned Harpoon*) cast by physical-melee creatures, preventing raw armor-tuned weapon damage from one-shotting party members while leaving standard caster spells (*Fireball*, *Frostbolt*, etc.) untouched.
- **Player Pet & Guardian Protection:** Player-owned pets, summons, mind-controlled units, and guardians are strictly ignored so player damage is never artificially inflated.
- **Hostile Healing & Player Proc Protection:** Prevents player/playerbot healing or proc-based heals triggered from boss debuffs (such as *Judgement of Light*, *Seal of Light*, and *Vampiric Embrace*) from healing hostile creatures or being amplified by enemy heal multipliers.
- **Invisible Trigger & Boss Hazard Protection:** Traps, poison clouds, invisible caster triggers (`Rank.Trigger`), and untargetable/non-attackable boss hazards (such as *Zul'jin*'s *Feather Vortex*) scale their spell/DoT damage without having their level or visual model size altered, and automatically inherit their summoner's or instance map's native level/expansion baseline (`ResolveEffectiveNativeBaseline`) so placeholder low levels or mis-flagged `exp = 0` entries cannot trigger extreme spell spikes.
- **Native Level Preservation:** Creatures whose native spawn level is already higher than the calculated target level are not down-scaled, preserving their native `WeaponSkill` (`Level * 5`) against tanks.
- **Dynamic Combat, Respawn & Scripted Boss Tracking:** Per-creature periodic checks, combat hooks, and a lightweight player-side scaling watchdog (`player->m_Events`) ensure that tank debuffs on pull (e.g., *Demoralizing Shout*, *Thunder Clap*), phase shifts, temporary lower max-health combat phases (such as *Halazzi*'s split phase), respawns, or scripted boss `Reset()` / `KillAllEvents(false)` routines do not revert a creature's stats or strip scaling before or during combat.
- **Enemy Pet & Summon Scaling:** Summoned enemy pets scale cleanly via `CreatureBaseStats` using their spawned level for health and melee hits *(see **Troubleshooting & FAQ** below for the rare low-level pets with AP/SP-scaled abilities)*.
- **Bidirectional Reflected Spell Handling (Player & Enemy Safeguards):** Enemy spells and DoTs reflected back by players (e.g., Protection Warrior *Spell Reflection* / *Improved Spell Reflection*) scale to match the creature's scaled spell output across both AzerothCore reflection paths (`attacker == target` self-hits and player-attributed casts), with a zero-lock fast path and strict filtering so learned player spells, item/enchant/trinket procs, and class procs are never scaled. Simultaneously, existing enemy-reflect safeguards continue to ignore high-rank player spells reflected back by lower-level creatures (`SpellLevel >= 71` or active `SPELL_AURA_REFLECT_SPELLS`).
- **Mana Burn & Power Drain Protection:** Direct and periodic mana burn/drain effects (`SPELL_EFFECT_POWER_BURN`, `SPELL_EFFECT_POWER_DRAIN`, `SPELL_AURA_PERIODIC_MANA_LEECH`) are excluded from spell damage multipliers unless manually overridden in `CustomDamageSpells`. This preserves their native tooltip behavior (e.g., `0.5` damage per point of mana drained) and prevents double-dipping against Level 80 player mana pools.
- **Master & Difficulty Entry Support:** Automatically checks both `creature->GetEntry()` (Master Wowhead ID) and `cInfo->Entry` (`difficulty_entry_1/2/3`) for `CustomCreatures`, `ExcludedCreatures`, `ForceBossCreatures`, `ForceCreatureRanks`, and `SizeOverride.Creatures`.
- **Corpse & Loot Protection:** Strict `IsAlive() && !isDead()` checks across all events and periodic timers prevent dead creatures from being reset to 1 HP and breaking skinning or loot tables.

</details>

<details>
<summary><strong>5. Overworld, Per-Instance, Per-Difficulty & Per-Rank Granularity</strong></summary>

Scaling multipliers are split between **Overworld** zones and **Instanced** content in `mod_global_scaling.conf.dist`, allowing independent tuning for every creature rank:

#### Overworld (Open World)
Open-world creatures are scaled globally (or per expansion/continent) by their standard creature rank:
- **`Normal`** (`rank == 0`) — Standard open-world mobs
- **`Elite`** (`rank == 1`) — Elites from group quests & outdoor elite zones
- **`RareElite`** (`rank == 2`) — Rare elite spawns
- **`Boss`** (`rank == 3`) — Outdoor raid/world bosses (Skull)
- **`Rare`** (`rank == 4`) — Standard rare spawns
- **`Trigger`** (`rank == 5` / `IsTrigger`) — Environmental hazards, traps & invisible casters (only GMs can see them)

#### Dungeons & Raids (Per-Instance & Per-Difficulty)
Every single dungeon and raid map ID in Vanilla, TBC, and WotLK is pre-configured in `mod_global_scaling.conf.dist` with 5 distinct rank tiers per difficulty (`0` = Normal / 10M, `1` = Heroic / 25M / 40M, `2` = 10M Heroic, `3` = 25M Heroic):
- **`Trash`** (`rank == 0`, plus `rank == 4` Rare fallback) — Normal non-elite mobs, minor non-elite adds & non-elite rares *(typically only occurs if a non-elite rare is manually spawned inside an instance via `.npc add` or forced to rank `4`)*
- **`Commander`** (`rank == 1`) — Standard dungeon/raid elites & most elite adds
- **`BossNonSkull`** (`rank == 2`, or dungeon boss / `ForceBossCreatures`) — Dungeon bosses, rare-elite bosses & some elite adds
- **`BossSkull`** (`rank == 3`) — Raid bosses & some Skull elite adds
- **`Trigger`** (`rank == 5` / `IsTrigger`) — Environmental hazards, traps & invisible casters (only GMs can see them)
- **Auto-Discovered Custom Instances:** Need to configure a custom map or extra difficulty? Add any `GlobalScaling.Instance.<mapId>.<difficulty>.Rank.*` block directly in `mod_global_scaling.conf`—it is picked up automatically on startup or `.reload config` with zero C++ changes.

</details>

<details>
<summary><strong>6. Custom Overrides (Creatures, Spells, and Visual Model Size)</strong></summary>

Fine-tune specific encounters without recompiling:
- **`GlobalScaling.CustomCreatures`:** Override Base Level, HP, Mana, Melee, Spell, Armor, Resistance, Gold, Heal, and DoT multipliers for specific NPC Entry IDs.
- **Spell Overrides (`CustomDamageSpells`, `CustomHealingSpells`, `CustomShieldSpells`, `CustomMeleeSpells`):** Apply custom multipliers to specific Spell IDs (e.g., *Shield Slam* or specific boss abilities that don't scale).
- **Visual Size Overrides (`SizeOverride.Maps`, `SizeOverride.Overworld` & `SizeOverride.Creatures`):** Multiplies the visual model scale (`OBJECT_FIELD_SCALE_X`) of creatures with full toggle support (`.Enable = 1/0`, also toggleable live via `/gscale config`) and priority rules:
  - **Overworld (`SizeOverride.Overworld`):** Scales overworld creatures per continent map ID (`MapID`) across 5 distinct ranks: `Trash`, `Elite`, `RareElite`, `Rare`, and `SkullBoss`.
  - **Instances (`SizeOverride.Maps`):** Multiplies the visual model scale of trash mobs and bosses per dungeon/raid instance (`MapID`). In Vanilla World of Warcraft, low-level dungeons (such as *Ragefire Chasm* or *The Deadmines*) natively feature much smaller creature and boss models compared to high-level endgame instances. This setting lets you scale up their physical presence so they look as intimidating as their new Level 80 endgame stats.
  - **Creatures (`SizeOverride.Creatures`):** Multiplies the visual size of a specific creature or boss by its `EntryID`, taking absolute priority over both map-wide and overworld settings.
  - **Automatic Friendly & Reputation NPC Protection (`SizeOverride.AffectFriendlyNPCs = 0`):** By default, friendly Alliance/Horde NPCs, Sanctuary/City citizens, Quest Givers, Vendors, Trainers, Guards, and Reputation-gated factions (e.g., *Timbermaw Hold*, *Sons of Hodir*, *The Oracles*, *Sporeggar*, *Aldor/Scryers*) keep their original `1.0x` visual size while still receiving full Level 80 combat stat scaling. Hostile monsters, including enemies killed for reputation, are resized normally.
  - **Combat & Aura-Safe Size Preservation:** Native scale baselines are resolved cleanly from `CreatureModel::DisplayScale` (`ResolveSafeNativeScale`) so spawn animations cannot poison cached sizes. `SizeOverride` stays maintained both in and out of combat while composing `SPELL_AURA_MOD_SCALE` modifiers cleanly on top of the overridden scale, and safely yields during `SPELL_AURA_TRANSFORM` / `SPELL_AURA_MOD_SHAPESHIFT` auras, evade states, or hidden script display IDs (`11686`).
  - **Companion Bounty Protection (`mod-global-scaling-objectives`):** Automatically skips `SizeOverride.*` multipliers on companion-spawned `TempSummon` Wanted Bounties, Councils, and Escorts flagged with `UNIT_FLAG_IMMUNE_TO_NPC` (`0x200`), preserving their custom `.ini` model scales across initial scaling, periodic checks, and reverts while still applying full level, health, damage, and spell scaling.

</details>

<details>
<summary><strong>7. Custom Creature Rank Overrides & Dynamic Overworld Promotion</strong></summary>

Many Vanilla optional bosses and mini-bosses were originally flagged by Blizzard as standard Elites (`rank = 1`) rather than Dungeon Bosses in `creature_template`. Beyond fixing individual bosses, the module provides full rank override control and a live **Dynamic Overworld Promotion** system to turn any open world zone, enemy city, camp, cave, or high-density area into a makeshift dungeon or raid without modifying your SQL database.

#### Per-Creature Rank Overrides (`ForceCreatureRanks` & `ForceBossCreatures`)
- **`GlobalScaling.ForceCreatureRanks`**: Explicitly assign any creature Entry ID to a specific scaling rank across Overworld, Dungeons, and Raids (`"EntryID Rank, ..."`), supporting ranks `0` (Normal / Trash), `1` (Elite / Commander), `2` (RareElite / BossNonSkull), `3` (Boss / BossSkull), `4` (Rare), and `5` (Trigger).
- **`GlobalScaling.ForceBossCreatures`**: Retained for backwards compatibility—automatically promotes listed Entry IDs to **BossNonSkull** (Level 83) with boss stat multipliers and boss visual scale. Entries defined in `ForceCreatureRanks` take priority.
- **Live In-Game Override**: Target any creature and run `.gscaling setrank <0-4|normal|elite|rareelite|boss|rare|reset>` (or click the buttons in `/gscale target`) to dynamically change its scaling rank on the fly.

#### Dynamic Overworld Rank Promotion (Improvised Overworld Dungeons & Raids)
Turn any Overworld area into a high-stakes dungeon or raid dynamically via config (`GlobalScaling.Overworld.DynamicRank.*`), live GM commands, or `/gscale promote`:
- **Two Independent Promotion Tiers**:
  - **Trash → Elite (`PromoteNormalToElite`)**: Promotes Normal (`0`) creatures to Elite (`1`) and Rare (`4`) creatures to RareElite (`2`).
  - **Elite → Boss (`PromoteEliteToBoss`)**: Promotes Elite (`1`) and RareElite (`2`) creatures to Skull Boss (`3`).
  - **Combined Mode (`both`)**: Regular mobs become Elites and existing Elites become Bosses in the same zone, creating an instant improvised Overworld raid.
- **Strict Safeguards**:
  - **Promotion-Only (No Downgrades & No Chaining)**: Higher-ranked creatures (such as existing World Bosses or Faction Leaders) are not downgraded, and Normal mobs do not chain-jump straight from Normal to Boss.
  - **Safe Exclusions**: Triggers, invisible/non-selectable/non-attackable utility NPCs, critters, and player-owned pets are strictly excluded. Battlegrounds, Arenas, Dungeons, and Raids are unaffected by default (`AffectBattlegroundsAndArena = 0`, `AffectDungeons = 0`, and `AffectRaids = 0`, all toggleable live via `/gscale promote`).
  - **Optional Capital City Raids (`AffectCityNPCs`)**: City and faction NPCs (guards, civilians, vendors, faction officers) are excluded by default (`0`), but can be enabled in the config or live via `.gscaling promote city on` to turn enemy towns and capitals into improvised raids.
- **Synchronized Visual Scaling & Live Portrait Frames (`VisualRankUpdate.Enable = 1`):** Promoted creatures automatically inherit the matching `SizeOverride` visual scale for their new effective rank, and the server pushes modified `SMSG_CREATURE_QUERY_RESPONSE` packets to nearby players so gold Elite dragons, silver Rare dragons, and Boss skulls (`??`) update in-game with no client patches or SQL changes. *(Note: Re-targeting a creature may be needed if it was already selected during a live command; because WotLK 3.3.5a caches rank per `Entry ID`, nearby creatures sharing the same Entry temporarily share the frame until reverted.)*

</details>

<details>
<summary><strong>8. Dynamic Level Tracking (<code>FollowPlayer</code>, <code>FollowInstanceLeader</code> & Upward-Only Policy)</strong></summary>

By default, `mod-global-scaling` scales enemies to fixed target levels (`GlobalScaling.BaseLevel`, `Dungeon.BaseLevel`, and `Raid.BaseLevel`). If you want enemies to dynamically match your level as you progress, the module provides **two complementary tracking modes** designed to stay safe on solo and Playerbot servers:

1. **`FollowPlayer` (Overworld & Solo Named Tracking):** Tracks **one single named character** via lightweight login, logout, and level-up hooks. Prevents conflicting zone rescans from other players or roaming Playerbots.
2. **`FollowInstanceLeader` (Dungeons & Raids — Per-Instance Leader Tracking):** Tracks the **group/raid leader's level** inside each isolated dungeon or raid `InstanceId` (or your own level if running solo)—no character name list required.

---

#### 8.1 Follow Named Player (`FollowPlayer`)
- **Automatic Override:** While a listed character is online, their current level overrides `GlobalScaling.BaseLevel` (and instance base levels if enabled). You do not need to set `BaseLevel = 0`—fixed levels remain ready as a fallback. *(Entries in `CustomCreatures` with `BaseLevel > 0` keep their custom level.)*
- **Multi-Alt Handoff:** List multiple character names in `GlobalScaling.FollowPlayer.Names` (e.g., `"Arthas, Thrall"`). The first listed character to log in becomes the active reference; on logout, tracking hands off to another listed character if online.
- **Playerbot-Safe Proximity Mode (`OnlyAroundPlayer = 1`):** In the Overworld, scaling only applies to creatures on the same map within `Radius` yards of the tracked player, keeping roaming low-level Playerbots safe in distant zones.
- **Clean Revert on Exit or Respawn:** Once the tracked player moves past `Radius + 50 yd` (out of combat) or logs out with `OfflineFallback = 0`, scaled mobs—including mobs that respawn in place—revert cleanly to their cached native level, stats, size, and portrait frame.

| Option | Default | Description |
| :--- | :--- | :--- |
| `GlobalScaling.FollowPlayer.Enable` | `0` | Master toggle for named-player level tracking (`0` = fixed `BaseLevel`, `1` = follow player). |
| `GlobalScaling.FollowPlayer.Names` | `""` | Comma-separated, case-insensitive list of eligible character names (e.g., `"Arthas, Thrall"`). Playerbots and unlisted players are ignored. |
| `GlobalScaling.FollowPlayer.AffectOverworld` | `1` | Apply the tracked player's level to Overworld creatures. |
| `GlobalScaling.FollowPlayer.AffectDungeons` | `1` | Apply the tracked player's level to 5-man Dungeons. |
| `GlobalScaling.FollowPlayer.AffectRaids` | `0` | Apply the tracked player's level to Raids (leave `0` to keep Raids at `Raid.BaseLevel`). |
| `GlobalScaling.FollowPlayer.OnlyAroundPlayer` | `0` | Overworld only. Restricts scaling to creatures around the tracked player so distant Playerbots stay safe. |
| `GlobalScaling.FollowPlayer.Radius` | `200.0` | Scaling radius in yards (clamped `20`–`1000`) when `OnlyAroundPlayer = 1` (includes a `+50 yd` out-of-combat revert buffer). |
| `GlobalScaling.FollowPlayer.OfflineFallback` | `1` | Behavior when no listed player is online: `1` = fall back to fixed `BaseLevel`, `0` = pause scaling and revert mobs to native stats. |

> **Tip for Leveling:** The default stat multipliers in `mod_global_scaling.conf.dist` are calibrated for Level 80 Tier 10 / ICC 25HM gear. If you use `FollowPlayer` or `FollowInstanceLeader` while leveling in green/blue gear, consider lowering your Overworld and Instance multipliers (either in `.conf` or live via `/gscale config`) to match your preferred difficulty.

---

#### 8.2 Follow Instance Leader (`FollowInstanceLeader`)
- **Isolated Per Instance:** Because every dungeon and raid runs on its own `InstanceId`, multiple groups of different levels can run instances simultaneously without name lists or cross-group conflicts.
- **Wipe & Leader-Swap Safe:** The resolved leader level is cached per `InstanceId` (so releasing spirit after a wipe does not reset the raid to Level 80) and updates automatically on leader changes (`/promote`) or level-ups inside the instance.
- **Solo Friendly:** If you enter an instance ungrouped, the module uses your own level.

| Option | Default | Description |
| :--- | :--- | :--- |
| `GlobalScaling.FollowInstanceLeader.Enable` | `0` | Master toggle for per-instance group/raid leader level tracking. |
| `GlobalScaling.FollowInstanceLeader.AffectDungeons` | `1` | Apply the group leader's level inside 5-man Dungeons (including UBRS, Map 229). |
| `GlobalScaling.FollowInstanceLeader.AffectRaids` | `1` | Apply the raid leader's level inside Raid instances. |
| `GlobalScaling.FollowInstanceLeader.PriorityOverNamed` | `1` | When both modes apply to an instance: `1` = Instance leader takes priority over `FollowPlayer.Names`; `0` = Online named player takes priority first. |

---

#### 8.3 Upward-Only Level Scaling & Clean Revert Safeguard (No Level Downgrading)

By design, `mod-global-scaling` **never downgrades a creature's level below its native `SpawnLevel`**—level scaling is strictly upward-only (or cleanly reverted to cached native stats when disabled). However, **reducing stats below their native values using multipliers below `1.0` is fully supported**:

- **Higher-level zones stay dangerous:** If your tracked character is Level 25 and enters a Level 50 zone, those enemies remain Level 50 rather than scaling down to 25.
- **Re-scaling downward between two scaled levels works safely:** If a native Level 10 mob was previously scaled to Level 80 and you switch to `.gscaling follow me` on a Level 25 character, it cleanly recalculates from its cached native Level 10 baseline up to Level 25 (never below Level 10).
- **Stats can still be lowered below native values (multipliers `< 1.0`):** While a creature's *level* will never drop below its native `SpawnLevel`, you can still tune its *stats* (HP, melee/spell damage, DoTs, heals, armor, etc.) below their native baseline at any time by setting configuration multipliers below `1.0` (e.g., `0.5` for 50% HP or damage on native Level 80 content).

*(See **Design Scope & Excluded Features** below for the full technical rationale behind excluding downleveling.)*

</details>

---

## 🧩 Companion Client Addon (`GlobalScalingUI` v2.3.0) — Optional & Recommended

While `mod-global-scaling` is **100% plug-and-play server-side** and works even if players install nothing, **installing the included `GlobalScalingUI` Lua addon (`addons/GlobalScalingUI/`) is strongly recommended** to control, tune, resize, and inspect scaling live in-game with zero MPQ patches (`GlobalScaling.AddonSync = 1`, prefix `GSC`, zero packets sent to Playerbots):

- **Spacious 7-Tab Control Panel (`540 × 560` — `/gscale` or `/gscaling`, Full Readable Labels):**
  - **Overview:** Live status summary, **6 one-click Playstyle Presets** (`Solo Leveling`, `Solo Endgame (80)`, `Group / Bots (80)`, `Dynamic Leader`, `Hardcore (+50%)`, `Native Blizzlike`), full `FollowPlayer` / `FollowInstanceLeader` controls, **`Exclude This Map`**, and quick actions.
  - **Scaling (`/gscale config`):** Fixed Base Levels (`Overworld / Dungeon / Raid` + presets), alternating shaded table for all **5 independent global multipliers** (`General`, `Overworld Only`, `Enemy Health`, `Enemy Melee Damage`, `Enemy Spells & DoTs`) with `- / + / Apply` & `0.5x–2.0x` presets, elemental compensation, environment/portrait toggles, and Quest XP / Corpse Loot Gold tuning + **Restore `.conf`**.
  - **Tuning (`/gscale tuning`):** Live RAM table to tune **Overworld Ranks** OR **Current Instance Ranks** (`Health / Damage / Spell & DoT`) in 1 click, plus **Expansion Multipliers & Spell Exponents** (`Vanilla`, `Burning Crusade`, `Wrath`).
  - **Sizes (`/gscale sizes`):** Dedicated **Visual Size Overrides Studio** — global toggles (`Overworld Sizes`, `Instance Map Sizes`, `Resize Friendly NPCs`), **5 Size Presets** (`Blizzlike 1.0x`, `Heroic 1.5x`, `Epic 1.8x`, `Titanic 2.2x`, `Compact 0.85x`), 5-rank Overworld Continent editor (`All 4 Continents` or individual map), Current Dungeon/Raid Map editor, and Selected Creature Size Override with `0.5x–3.0x` pills.
  - **Target (`/gscale target`):** Real-time creature inspector (showing Master/Diff Entry, Native → Live level, Effective rank & source, Active & Intrinsic multipliers, Loot Gold mult, live stats, and per-entry `Force Boss / Size Override / CustomCreature` status), `.gscaling setrank`, **`Exclude Creature`**, **`Force Boss`**, and a live **`CustomCreature` Override** editor.
  - **Promote (`/gscale promote`):** Full-name toggles, **3 Quick Encounter Presets** (`Overworld Dungeon 150yd`, `Overworld Raid 200yd`, `Elites -> Bosses 250yd`), custom area creator, and active promoted area list.
  - **Options (`/gscale options`):** Display/notification toggles, `/gscale demo` preview, and window position reset.
- **Movable Floating Status HUD & Draggable Minimap Button:** Compact live overlay (`/gscale hud`) displaying scaling status, zone base level/mode/general mult, active promotions, and inspected target summary with quick `Panel` / `Update` / `Area +` buttons, plus a draggable Minimap map button (left-click panel, right-click quick actions including direct `Open Live Config`).
- **Subtle Creature Tooltips, Zone Entry Banners & Max-Level Quest Gold Toasts:** Adds exact `[GS]` scaling details to your inspected target's tooltip (and a compact zone summary on other hostile mobs), displays a discreet banner when entering Dungeons/Raids, pops a clickable gold toast on scaled max-level quest turn-ins, and integrates natively into Blizzard's **Interface → AddOns → Global Scaling** options menu.

---

## ⚠️ Important Notes & Player Precautions

<details>
<summary><strong>Click to view client tips, WDB cache & combat notes</strong></summary>

- **Enable "Low Level Quests" Tracking in the Game Client:** When `GlobalScaling.QuestXP.Enable = 1`, the module updates quest levels and colors inside the Quest Log and Quest Details window (`SMSG_QUEST_QUERY_RESPONSE`), but overhead `!` markers on NPCs are controlled separately (`SMSG_QUESTGIVER_STATUS`). Players should enable **Low Level Quests** on their minimap tracking menu so scaled legacy quests stay visible while exploring.
- **Client WDB Cache for Quest Levels:** WoW 3.3.5a caches quest query responses locally in your client's `Cache/WDB` folder. Active quests in your Quest Log refresh automatically on level-up (and when toggling QuestXP options via `.gscaling set`); if you toggle `QuestXP.VisualLevel.Enable` via `.conf` on an existing character and still see old levels on previously viewed quests, relogging or clearing your client `Cache` folder refreshes them.
- **Max-Level Quest Gold Display:** At Level 80 (`QuestXP.AffectMaxLevel = 1`), the NPC quest turn-in window still displays the quest's native Blizzard gold reward, while the scaled bonus difference is automatically granted on completion with a chat summary line (`Global Scaling: +Xg Ys Zc scaled max-level quest bonus.`) and an optional toast in `GlobalScalingUI`.
- **Corpse Loot Money & Grid Unloads:** Slain creatures keep the exact `BaseGold` multiplier cached at the level they were killed, even if you level up before looting. Only if you travel far enough away for the server to unload the map grid before returning will the corpse safely fall back to its native copper drop.
- **Live Portrait Frame Refresh:** When `VisualRankUpdate.Enable = 1`, portrait borders (gold/silver dragons and boss skulls) update via server packets. If a creature was already targeted when running a live GM command (`.gscaling setrank`, `.gscaling promote`, `.gscaling toggle`), deselect and re-target it to refresh its unit frame.
- **RAM-Only Live Config Changes:** Settings changed via `.gscaling set` or the `/gscale config` tab live strictly in server memory and never overwrite `mod_global_scaling.conf`. Running `.reload config` (or clicking **Restore `.conf`**) or restarting `worldserver` cleanly restores your file defaults.
- **Target Dummies (`.die` / `.resp`):** If your target dummies don't revert their stats—especially Grandmaster and Heroic dummies—use `.die` followed by `.resp` to force a clean reload, as they can't be killed normally.

</details>

---

## 🛠️ In-Game Commands (`.gscaling` & `/gscale`)

<details>
<summary><strong>Click to view all server <code>.gscaling</code> and client addon <code>/gscale</code> commands & usage examples</strong></summary>

### Server Commands (`.gscaling`)

| Command | Security Level | Description |
| :--- | :--- | :--- |
| `.gscaling info` | Player | Displays current module status, fixed base levels, `FollowPlayer` and `FollowInstanceLeader` states, scaling engine (`CreatureBaseStats`), elemental armor-bypass compensation multipliers, Dynamic Overworld Rank promotion flags, `QuestXP.dbc` settings, and `BaseGold` loot money settings. |
| `.gscaling status` | Player | Inspects the selected creature's environment, native vs. effective rank, active config multipliers, intrinsic `CreatureBaseStats` scaling ratios (`HP`, `Dmg`, `Spell`, `DoT`, `Heal`, `CoreSpell`), effective loot gold multiplier, and final live stats. |
| `.gscaling promote status` | Player | Displays global Overworld promotion settings and lists all active dynamic promoted areas with coordinates and radius. |
| `.gscaling sync [target]` | Player | Called automatically by `GlobalScalingUI` on login, zone change, and target change to subscribe to live `CHAT_MSG_ADDON` (`GSC`) updates (add `target` to refresh only the selected creature). |
| `.gscaling toggle` | Administrator | Toggles Global Scaling ON or OFF live and refreshes nearby creatures (or the entire instance), cleanly reverting stats and visual portraits when disabled. |
| `.gscaling update` | Administrator | Forces an immediate re-scan and stat/portrait refresh on nearby Overworld creatures (`UpdateDistance` / `FollowPlayer.Radius`) or the entire current Dungeon/Raid (`5000 yd`). |
| `.gscaling set <key> [value]` | Administrator | Modifies runtime scaling settings directly in RAM (never writes to `.conf`) and refreshes nearby creatures/instances immediately. Supports **Levels** (`owlevel`, `dunlevel`, `raidlevel`, `alllevels`), **Multipliers** (`multgen`, `multow`, `multhp`, `multdmg`, `multspell`, `elemmelee`, `elemweapon`, `questxpmult`, `questgoldmult`, `goldmaxratio`), **Ranks & Expansions** (`ow0..3hp/dmg/spell`, `inst0..3hp/dmg/spell`, `exp0..2hp/dmg/spell`, `exp0..2spexp`), **Toggles** (`dungeons`, `raids`, `bg`, `excludemap`, `questxp`, `questmaxgold`, `questvisual`, `gold`, `visualrank`, `sizeow`, `sizemaps`, `sizefriendly`), and **Follow/Promote Scopes**. |
| `.gscaling preset <name>` | Administrator | Applies a complete playstyle preset live in RAM: `solo_leveling`, `solo_endgame`, `group80`, `leader`, `hardcore`, or `blizzlike`. |
| `.gscaling size ow / map / target / preset` | Administrator | Live RAM Visual Size Studio: `size ow <0\|1\|530\|571\|all> <trash> [elite] [rareElite] [rare] [boss]`, `size map <trash> [boss]`, `size target <scale\|clear>`, or `size preset <blizzlike\|heroic\|epic\|titanic\|compact>`. |
| `.gscaling target exclude / forceboss / custom` | Administrator | Live RAM per-entry target overrides: `target exclude [on\|off]`, `target forceboss [on\|off]`, or `target custom <baseLvl\|clear> [hp] [dmg] [spell]`. |
| `.gscaling setrank <rank\|reset>` | Administrator | Overrides the targeted creature's effective rank live (`0`/`normal`/`trash`, `1`/`elite`/`commander`, `2`/`rareelite`/`bossnonskull`, `3`/`boss`/`skull`, `4`/`rare`) or clears the override (`reset`/`clear`/`off`). |
| `.gscaling follow <me\|PlayerName\|off\|status>` | Administrator | Dynamically locks `FollowPlayer` onto yourself (`me`) or a specific online character (`PlayerName`), disables named-player tracking (`off`), or displays full `FollowPlayer` & `FollowInstanceLeader` status (`status` or no argument). |
| `.gscaling follow leader [on\|off]` | Administrator | Toggles `FollowInstanceLeader` mode live for Dungeons and Raids (omitting `on`/`off` flips the current state) and refreshes the current instance if you are inside one. |
| `.gscaling promote trash [on\|off]` | Administrator | Toggles global Overworld promotion of Normal → Elite and Rare → RareElite creatures (omitting `on`/`off` flips the current state). |
| `.gscaling promote elite [on\|off]` | Administrator | Toggles global Overworld promotion of Elite / RareElite → Boss (Skull) creatures. |
| `.gscaling promote city [on\|off]` | Administrator | Toggles whether Dynamic Rank Promotion affects friendly/city/faction NPCs and guards. |
| `.gscaling promote area [radius] [trash\|elite\|both]` | Administrator | Creates a temporary promoted zone centered on your position (default radius from config, clamped `10`–`1000 yd`; default mode `both`) to turn any Overworld area into an improvised dungeon or raid. |
| `.gscaling promote clear` | Administrator | Clears all active dynamic promoted areas, disables global Overworld promotion, and reverts nearby creatures and client portrait frames to native values. |

### Client Addon Commands (`/gscale` or `/gscaling`)

| Command | Description |
| :--- | :--- |
| `/gscale` | Opens or closes the **Global Scaling UI** control panel (also accessible via the Minimap map button or **Interface → AddOns → Global Scaling**). |
| `/gscale config` | Opens the **Scaling** tab (Fixed Levels, 5 Global Multipliers, Environments & Rewards). |
| `/gscale tuning` | Opens the **Tuning** tab (Overworld / Current Instance Ranks & Expansion Exponents). |
| `/gscale sizes` | Opens the **Sizes** Studio tab (Size Presets, Overworld 5-Rank, Map & Target sizes). |
| `/gscale target` | Inspects the selected creature and opens the **Target** tab (Rank, Flags & CustomCreature). |
| `/gscale hud` | Toggles the movable **Floating Status HUD** ON or OFF. |
| `/gscale promote` | Opens the **Promote** builder tab directly. |
| `/gscale update` | Shortcut for `.gscaling update`. |
| `/gscale sync` | Requests a fresh full sync from the server. |
| `/gscale demo` | Displays a preview Floating HUD and sample Max-Level Quest Gold toast to position your UI. |
| `/gscale minimap` | Toggles the Minimap button ON or OFF. |

### Quick Usage Examples

```text
# Switch fixed base levels to Level 60 or 70 live in RAM, or tune global difficulty to 1.5x
.gscaling set alllevels 60
.gscaling set multgen 1.5

# Turn a 200-yard area around you into an improvised Overworld raid (Normal -> Elite, Elite -> Boss)
.gscaling promote area 200 both

# Turn an enemy capital city into a raid encounter
.gscaling promote city on
.gscaling promote area 250 both

# Temporarily promote a single targeted mob into a Skull Boss, then revert it
.gscaling setrank boss
.gscaling setrank reset

# Reload edits from mod_global_scaling.conf (also restores all RAM-only .gscaling set changes)
.reload config
.gscaling update
```

> **Note on Live Config Reloads:** Running `.reload config` reloads all settings from `mod_global_scaling.conf` and pushes updated state to subscribed `GlobalScalingUI` clients automatically; follow it with `.gscaling update` to refresh already-spawned nearby creatures right away.

</details>

---

## 🖼️ Showcase

<details>
<summary><b>Click to view in-game screenshots</b></summary>

<br>

<img width="4096" height="2012" alt="B1" src="https://github.com/user-attachments/assets/0dcdcfc5-f9b3-4f0c-ad9b-5cc83eadafc2" />
<img width="4095" height="2015" alt="B2" src="https://github.com/user-attachments/assets/a7077b22-3237-4b32-ac7a-4102be72c09d" />
<img width="4089" height="2011" alt="B3" src="https://github.com/user-attachments/assets/eb5e16b2-26e3-45d1-8843-a28cf421d7e0" />
<img width="4096" height="2016" alt="B4" src="https://github.com/user-attachments/assets/1fe5eee7-08e3-4bcc-9a51-242a61da088b" />
<img width="4095" height="2012" alt="B5" src="https://github.com/user-attachments/assets/59b11cfd-ea41-47e1-9260-aacfcfdb5bcc" />
<img width="4096" height="2009" alt="B6" src="https://github.com/user-attachments/assets/62fca0b1-fd6a-407a-9e01-acbc1ea0f0bd" />
<img width="4096" height="2015" alt="B7" src="https://github.com/user-attachments/assets/962516e9-d6b6-460c-ab1f-cf25c6f21022" />
<img width="4090" height="2022" alt="B8" src="https://github.com/user-attachments/assets/1ec0e0e3-d567-4249-bad3-fab22aade5b1" />
<img width="4091" height="2011" alt="B9" src="https://github.com/user-attachments/assets/7f7f316b-412a-4509-960f-06a9848b027b" />
<img width="4096" height="2016" alt="B10" src="https://github.com/user-attachments/assets/a096aa9a-5995-46dd-8d07-d965f996242e" />
<img width="4090" height="2010" alt="B11" src="https://github.com/user-attachments/assets/872ccac9-0b37-4928-8ca0-158fe20380ee" />
<img width="4094" height="2020" alt="B12" src="https://github.com/user-attachments/assets/136f0de9-e8e9-4c02-b9b7-e2bb0a9c0f6a" />

**↓ From this point on, screenshots are from `v1.x.x`, before the module switched to AzerothCore's native `CreatureBaseStats` (`creature_classlevelstats`) engine.**

<img width="3686" height="1944" alt="Sans titreaaAAAAAAAAAA" src="https://github.com/user-attachments/assets/954379ee-40b4-47da-a316-eacda42aca72" />
<img width="3686" height="1944" alt="Sans titreaaAAAAAAAAA" src="https://github.com/user-attachments/assets/70fedfdf-2dda-45ce-9de3-f3a4ba56066e" />
<img width="4096" height="2160" alt="Sans titreaaAAAAAAAA" src="https://github.com/user-attachments/assets/43590c36-2297-4594-84b2-02e3898f2874" />
<img width="4096" height="2160" alt="Sans titreaaAAAAAAA" src="https://github.com/user-attachments/assets/6c251d50-741c-4b09-a8e1-6e87ec244e3e" />
<img width="4096" height="2160" alt="Sans titreaaAAAAAA" src="https://github.com/user-attachments/assets/5789ed63-c535-4e37-bcaf-d8caf4c5a29e" />
<img width="4096" height="2018" alt="titreaaAAAAAAAAAAAAAAAAAAaaaaa" src="https://github.com/user-attachments/assets/c99a150e-4064-4513-84fe-475db37bd893" />
<img width="4096" height="2160" alt="Sans titreaaAAAAA" src="https://github.com/user-attachments/assets/281b62f0-15a9-4c08-b901-d47d18b90496" />
<img width="4096" height="2160" alt="Sans titreaaAAAA" src="https://github.com/user-attachments/assets/77acdc83-a4cf-45cb-aa04-09cec617855c" />
<img width="4096" height="2160" alt="Sans titreaaAAA" src="https://github.com/user-attachments/assets/a9d464a3-4e29-4f30-971d-01858a76077c" />
<img width="4096" height="2160" alt="Sans titreaaAA" src="https://github.com/user-attachments/assets/fe432ef6-88f1-4b52-b691-96ada974bb97" />
<img width="4096" height="2160" alt="Sans titreaaA" src="https://github.com/user-attachments/assets/0246788e-6d81-46af-b097-567ee0b3c8cf" />
<img width="4096" height="2160" alt="Sans titreaa" src="https://github.com/user-attachments/assets/b9133bc2-6ca6-4de9-805d-1ab0c2431746" />
<img width="4096" height="2160" alt="Sans titrea" src="https://github.com/user-attachments/assets/d38b7734-d36f-41d5-8f79-d984c6c3fdab" />
<img width="4096" height="2013" alt="titreaaAAAAAAAAAAAAAAAAAA" src="https://github.com/user-attachments/assets/da6c2c48-c09a-4b78-a587-ac9f31f376c3" />
<img width="4096" height="2008" alt="titreaaAAAAAAAAAAAAAAAA" src="https://github.com/user-attachments/assets/f4d62575-e1f8-4046-8399-dcf9665b21d9" />
<img width="4096" height="2016" alt="titreaaAAAAAAAAAAAAAAA" src="https://github.com/user-attachments/assets/f927728d-ee78-4b98-9971-dd2c29b03900" />
<img width="4096" height="2013" alt="titreaaAAAAAAAAAAAAAA" src="https://github.com/user-attachments/assets/8eab8b2f-6323-4ee9-8f62-9e928ef8e60d" />
<img width="4096" height="2005" alt="titreaaAAAAAAAAAAAAA" src="https://github.com/user-attachments/assets/32af5169-7204-4104-aa49-9fdfd8ecc519" />
<img width="4096" height="2016" alt="titreaaAAAAAAAAAAAA" src="https://github.com/user-attachments/assets/71a9fcae-0792-43f4-9dad-b4a0713dae97" />
<img width="4096" height="2009" alt="titreaaAAAAAAAAAAa" src="https://github.com/user-attachments/assets/a64d9a60-13ce-4ab5-96cb-85a88195f3e3" />

</details>

---

## ⚙️ Installation & Upgrading

### 1. Server Module Installation
1. Clone or copy the `mod-global-scaling` folder into your AzerothCore `modules/` directory:
   ```bash
   cd /path/to/azerothcore-wotlk/modules
   git clone https://github.com/mama128/mod-global-scaling.git mod-global-scaling
   ```
2. Re-run **CMake** and compile your AzerothCore solution.
3. Copy `conf/mod_global_scaling.conf.dist` to your server's `configs/modules/` directory and rename it to `mod_global_scaling.conf`.
4. Start `worldserver` and customize `mod_global_scaling.conf` to fit your server's balance preferences.

### 2. Client Companion Addon Installation (Optional & Recommended)
1. Copy the folder `addons/GlobalScalingUI/` from this repository into your WoW 3.3.5a client:
   ```text
   <WoW_3.3.5a>/Interface/AddOns/GlobalScalingUI/
   ```
2. Launch WoW, click **AddOns** on the character selection screen, and enable **Global Scaling UI**.
3. Log in, click the Minimap map button (or type `/gscale` / open **Interface → AddOns → Global Scaling**), and verify the status reads **Synced**.

### Upgrading to `v2.3.0`
- **From `v2.2.x`:** Replace **both** `src/GlobalScaling.hpp` and `src/GlobalScaling.cpp`, rebuild **`modules`** then **`worldserver`** in Visual Studio (`RelWithDebInfo`). Optionally add `GlobalScaling.Mult.HP = 1.0`, `GlobalScaling.Mult.Damage = 1.0`, and `GlobalScaling.Mult.Spell = 1.0` to your active `configs/modules/mod_global_scaling.conf`, and update `addons/GlobalScalingUI/` in your WoW client.

#### Legacy Notes (`v1.x` / `v2.0.0` / `v2.1.x`)
- **From `v1.x`:** Replace your active `configs/modules/mod_global_scaling.conf` with a fresh copy of `mod_global_scaling.conf.dist` (legacy `MinNativeLevel`, `CatchUp.*`, and `Exponent.*.{HP|Mana|Damage|Armor}` keys were removed, and old `5.0`–`15.0` `.Gold` multipliers will over-inflate drops now that `BaseGold` scales corpse money automatically). Re-apply any custom overrides and check column 9 (`Gold`) in personal `GlobalScaling.CustomCreatures` entries.
- **From `v2.0.0`:** Copy the new `GlobalScaling.QuestXP.*`, `GlobalScaling.Gold.*`, and `GlobalScaling.AddonSync = 1` blocks into your active `mod_global_scaling.conf`, and bring Overworld/Instance `.Gold` multipliers in line with `mod_global_scaling.conf.dist` (`1.0`–`2.0` defaults).
- **From `v2.1.0` – `v2.1.4`:** Pull the latest C++ source (`src/GlobalScaling.hpp`, `src/GlobalScaling.cpp`), recompile `worldserver`, and optionally add `GlobalScaling.AddonSync = 1` to your active `mod_global_scaling.conf` (defaults to `1` if omitted). Copy `addons/GlobalScalingUI/` into `<WoW_3.3.5a>/Interface/AddOns/GlobalScalingUI/` to enable the companion UI.

---

## ❓ Troubleshooting & FAQ

<details>
<summary><strong>Why don't all Level 80 non-elite enemies have the standard ~12,600 HP?</strong></summary>

Because `mod-global-scaling` scales directly from AzerothCore's `creature_classlevelstats` table while preserving Blizzard's native creature templates, non-elite health at Level 80 varies intentionally for two main reasons:
- **Creature Class (`unit_class`):** Standard melee-class non-elite mobs typically sit around **~12,600 HP** at Level 80, whereas **Mage-class** enemies natively have a smaller health pool—generally around **~10,100 HP**—to balance their mana pool and spellcasting.
- **Native Archetype Bonuses (`HealthModifier`):** Certain creature types, such as Vanilla bears and other naturally tougher archetypes, carry a specific health bonus in Blizzard's database that the module preserves on top of the baseline (even after normalizing Vanilla's Lv 20–60 drift).

If you still want to fine-tune a specific NPC's health without affecting global multipliers, you can override it by Entry ID in **`GlobalScaling.CustomCreatures`**:
```ini
# Format: "EntryID BaseLvl HP Mana Dmg Spell Armor Res Gold Heal DoT"
GlobalScaling.CustomCreatures = "MOB_ENTRY 80 1.2 1.0 1.0 1.0 1.0 1.0 1.0 1.0 1.0"
```

</details>

<details>
<summary><strong>Enemy-Summoned Pets & Minions (High Ability Damage)</strong></summary>

- **The Issue:** A tiny handful of low-level NPCs summon true "pet" units (such as the Westfall Murloc's summoned *Crawler* pet) whose special abilities are hardcoded in the DBC to scale off **Attack Power (AP)** or **Spell Power (SP)**. Because non-player creatures in WoW do not natively build SP/AP gear stats and native AP is preserved to prevent poison/ability double-dipping, their pet-specific spells may hit for rather high values even though their health and white melee hits scale properly. *(Note: This only affects true pet-type summons, not standard boss adds).*
- **The Fix:** Tune the pet's `Spell` or `Damage` multiplier directly in `GlobalScaling.CustomCreatures` (or target its specific ability via `GlobalScaling.CustomDamageSpells`).

</details>

<details>
<summary><strong>Console Warning: <code>Missing property GlobalScaling... in config file</code></strong></summary>

Make sure you replaced or updated your active **`configs/modules/mod_global_scaling.conf`** file inside your build directory (not just `mod_global_scaling.conf.dist` in the source folder) with all current keys (`GlobalScaling.AddonSync`, `GlobalScaling.AffectBattlegroundsAndArena`, `GlobalScaling.QuestXP.*`, `GlobalScaling.Gold.*`, `GlobalScaling.FollowInstanceLeader.*`, `GlobalScaling.ForceBossCreatures`, `GlobalScaling.SizeOverride.AffectFriendlyNPCs`, etc.).

</details>

<details>
<summary><strong>How do I check which multipliers a mob is using in-game?</strong></summary>

Select the creature and type `.gscaling status` — or simply target it with the **`GlobalScalingUI`** addon installed to see its live native/scaled levels, effective rank, config multipliers, intrinsic `CreatureBaseStats` ratios, effective loot gold multiplier, and final stats directly in the **Target** tab and on its mouseover tooltip.

</details>

<details>
<summary><strong>How do I reload changes made to <code>mod_global_scaling.conf</code> without restarting the server?</strong></summary>

Run `.reload config` followed by `.gscaling update` in-game (or click the buttons in `/gscale`) to immediately apply your new multipliers and visual sizes to all nearby creatures. For quick adjustments to fixed base levels, global/overworld multipliers, or feature toggles, you can also edit them directly in RAM via **`/gscale config`** without opening `.conf` at all.

</details>

<details>
<summary><strong>Why do certain bosses (e.g., Noxxion, Lord Incendius, Pandemonius) deal massive melee auto-attack damage?</strong></summary>

**Symptom:**
Specific bosses deal 2.5x to 3x more melee damage than other bosses in the same instance, even though they share the exact same map `Damage` multiplier.

**Cause:**
In AzerothCore (`creature_template.dmgschool != 0`), a few elemental bosses deal pure elemental damage (Nature, Fire, Frost, or Shadow) on their melee auto-attacks instead of physical damage (`SPELL_SCHOOL_NORMAL`).
- Standard physical bosses have their auto-attacks mitigated by **~65% to 70%** against a Level 80 tank's armor, so instance `Damage` multipliers are calibrated higher to compensate for armor reduction.
- Elemental melee auto-attacks **completely bypass armor (0% physical mitigation)**. When they inherit the standard instance `Damage` multiplier, the tank takes the raw unmitigated value on every swing.

**Solution:**
**`GlobalScaling.ElementalMeleeMult`** (default `0.38`) automatically compensates elemental melee auto-attacks across all instances and the Overworld without any manual setup. For specific iconic bosses where you want exact custom tuning (overriding the global `ElementalMeleeMult` automatically), you can still assign them dedicated values in `GlobalScaling.CustomCreatures`:

```ini
# Format: "EntryID BaseLvl HP Mana Dmg Spell Armor Res Gold Heal DoT"
# Note: CustomCreatures bypasses ElementalMeleeMult and multiplies on top of CreatureBaseStats.
# Example (Noxxion 13282, Lord Incendius 9017, Baron Geddon 12056, Pandemonius N/H 18341/20604):
GlobalScaling.CustomCreatures = "13282 83 1.5 1.0 0.55 1.0 1.0 1.0 1.0 1.0 1.0,9017 83 1.5 1.0 0.55 1.0 1.0 1.0 1.0 1.0 1.0,12056 83 3.5 1.0 0.60 1.0 1.0 1.0 1.0 1.0 1.0,18341 83 1.5 1.0 0.50 1.0 1.0 1.0 1.0 1.0 1.0,20604 83 1.5 1.0 0.50 1.0 1.0 1.0 1.0 1.0 1.0"
```

</details>

---

## 🧭 Design Scope & Excluded Features

<details>
<summary><strong>Click to view features intentionally kept out of scope (Item Scaling, Per-Player Overworld Scaling, Downleveling)</strong></summary>

To keep `mod-global-scaling` strictly **in-memory, plug-and-play, and zero-database**, the following commonly requested features are intentionally excluded from this module:

### 1. Dynamic Legacy Item Scaling (Vanilla / TBC Gear)
- **Why it is excluded:** In WoW 3.3.5a, item definitions are driven by `item_template` in the SQL database and cached locally by the client (`WDB` cache). Scaling legacy gear cleanly without tooltip desyncs requires permanent database modifications, custom client patches (MPQ), or invasive core-level overrides—breaking the module's non-intrusive philosophy.
- **Direction:** Equipment progression is handled by our dedicated standalone companion module **[mod-global-scaling-loot](https://github.com/mama128/mod-global-scaling-loot)**.

### 2. Retail-Style Per-Player Overworld Scaling (Different Levels per Observer)
- **Why it is excluded:**
  - **Shared server-side entity:** In AzerothCore 3.3.5a, a creature's level, health pool, armor, and combat stats exist as a single shared entity in memory. Without modifying the core, a pure module can only spoof per-observer visuals (displayed level/HP packets) and approximate fights via damage multipliers—leaving core-bound mechanics (armor mitigation, spell hit/resist tables, glancing/crushing blows, stealth detection, and aggro radius) tied to the creature's native level.
  - **Not impossible, but breaks plug-and-play:** Bridging those gaps requires custom server core patches and database changes, violating this module's zero-core, zero-SQL philosophy and adding ongoing maintenance risk across AzerothCore updates.
  - **Lower combat quality and higher risk:** Even with server modifications, combat still relies on virtual HP ratios and multiplier workarounds rather than true creature stats—delivering combat fidelity far below native in-memory scaling and introducing fragile edge cases across threat, healing, AoE, group play, XP/loot rules, and scripted encounters.
- **Current alternative:** Use `FollowPlayer` (`OnlyAroundPlayer = 1`) for solo or named-player Overworld tracking (**one active tracked player at a time**, keeping distant Playerbots safe) and `FollowInstanceLeader` for isolated, simultaneous per-group scaling inside Dungeons and Raids (where each group runs on its own `InstanceId` with 100% native combat mechanics).

### 3. Creature Downleveling (Scaling Below Native `SpawnLevel`)
- **Why it is excluded:**
  - **3.3.5a progression remains upward-gated:** Quest acceptance minimums, instance entry requirements, and loot `RequiredLevel` thresholds do not scale down, leaving downleveled high-level zones without a functional questing or gearing loop.
  - **Breaks plug-and-play:** Bypassing those progression gates and hardcoded encounter rules requires direct server core or database changes.
  - **Asymmetric encounter mechanics:** Flat DBC spell `BasePoints`, hardcoded C++ `CastCustomSpell` values, aggro radius, and scripted vehicle/siege encounters behave erratically when forced downward.
  - **Protects upscaling quality:** Bidirectional level scaling requires dual-direction caching, stat-revert checks, and temporary combat HP heuristics that add complexity and risk degrading the stability of the core upward-scaling engine—risking interference with weakened phases or scripted stat changes on upscaled encounters.
- **Current alternative:** While creature **levels** stay strictly upward-only, **stat multipliers below `1.0`** are fully supported in `mod_global_scaling.conf` (and live via `/gscale config`) to reduce encounter difficulty without downgrading levels.
- *Anyone using this codebase as a foundation to add downleveling should keep all of these limitations, server-side trade-offs, and potential impacts on upscaling stability in mind.*

</details>

---

## Compatibility & License

- **Core:** AzerothCore WotLK 3.3.5a (build `12340`)
- **Footprint:** 100% RAM-only — zero core patches, zero SQL writes, zero client DBC/MPQ edits (fully reversible via `.reload config`)
- **Client Addon:** Optional `GlobalScalingUI` (`CHAT_MSG_ADDON`, prefix `GSC`, zero packets sent to Playerbots); 100% functional server-side without the addon
- **Compatible Modules & Playstyles:**
  - Full ecosystem synergy (zero hard C++ dependencies): [`mod-global-scaling-loot`](https://github.com/mama128/mod-global-scaling-loot), [`mod-global-scaling-objectives`](https://github.com/mama128/mod-global-scaling-objectives), [`mod-epic-bosses`](https://github.com/mama128/mod-epic-bosses), and [`mod-class-balancing`](https://github.com/mama128/mod-class-balancing)
  - `mod-playerbots`, solo play, leveling progression (`FollowPlayer` / `FollowInstanceLeader`), and endgame group/raid play
- **License:** [GNU AGPL v3](https://www.gnu.org/licenses/agpl-3.0.en.html)
