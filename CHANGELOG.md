# Changelog — mod-global-scaling

All notable changes to **`mod-global-scaling`** are documented in this file.

---

## [v2.1.0] — Quest XP (`QuestXP.dbc`), Max-Level Quest Gold & `BaseGold` Loot Money Scaling

### Added
- **Quest XP Scaling (`QuestXP.dbc` — `GlobalScaling.QuestXP.*`):**
  - Dynamically scales legacy quest XP rewards upward to match the player's current level using Blizzard's native `QuestXP.dbc` table and each quest's `RewardXPDifficulty` (`1`–`9`).
  - Removes gray-quest XP decay while respecting the server's `Rate.XP.Quest` setting. Runs upward-only (quests whose native level is already higher than the player's level remain untouched) and excludes non-daily repeatable turn-ins.
  - **Max-Level Gold Conversion (`QuestXP.AffectMaxLevel` & `MaxLevelGoldMult`):** At max level (e.g., Level 80), grants the bonus difference between the scaled `QuestXP.dbc` XP-to-gold conversion (`6 copper` per base XP point) and the quest's native max-level gold reward upon completion, with a chat notification.
  - **In-Memory Quest Log Level & Color Sync (`QuestXP.VisualLevel.Enable`):** Intercepts outgoing `SMSG_QUEST_QUERY_RESPONSE` packets via `Global_Scaling_ServerScript` so scaled quests display the player's current level and appropriate difficulty color in the Quest Log and Quest Details window without database edits, refreshing active quests automatically on level-up.
- **Creature Loot Money Scaling (`BaseGold` Median Table — `GlobalScaling.Gold.*`):**
  - Builds an in-memory `BaseGold[expansion][level]` median copper curve at server startup (`WorldScript::OnStartup`) directly from loaded normal (`rank == 0`) `creature_template` entries with no SQL queries or arbitrary exponential curves.
  - Scales **only** corpse money (`loot->gold`) upward using `BaseGold[targetExp][targetLvl] / BaseGold[nativeExp][nativeLvl]` (capped by `GlobalScaling.Gold.MaxRatio`, default `20.0`) combined with each creature's configured `.Gold` multiplier.
  - Leaves item drops, drop rates, reputation gains, kill XP, and pickpocketing untouched; creatures that natively drop `0` copper remain at `0`.
  - Synchronizes the loot window display (`SMSG_LOOT_RESPONSE`) and party split (`OnPlayerBeforeLootMoney` fallback) with an anti-double-scaling guard (`LootGoldScaled`).
  - Caches `EffectiveGoldMult` while the creature is alive so slain corpses preserve the exact multiplier from the level they were killed (even if the player levels up before looting) without altering dead unit stats.

### Changed & Improved
- **`.gscaling info` Output:** Updated to report live `QuestXP.dbc` and `BaseGold` Creature Loot Money scaling status and multipliers.
- **Default `.Gold` Multipliers Recalibrated:** Normalized Overworld and Instance `.Gold` multipliers in `mod_global_scaling.conf.dist` around `1.0`–`2.0` now that the `BaseGold` table handles cross-expansion copper scaling.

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