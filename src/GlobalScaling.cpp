/*
 * Copyright (C) 2016-2026 AzerothCore <http://www.azerothcore.org/>
 * Licensed under the AGPL v3 license.
 */

#include "GlobalScaling.hpp"
#include <sstream>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <cmath>
#include <cctype>
#include <shared_mutex>
#include <mutex>
#include <vector>
#include <utility>
#include <atomic>
#include <iomanip>
#include <type_traits>
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Cell.h"
#include "CellImpl.h"
#include "Map.h"
#include "Group.h"
#include "Chat.h"
#include "SpellInfo.h"
#include "DBCStores.h"
#include "ObjectMgr.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "Log.h"
#include "World.h"
#if __has_include("WorldConfig.h")
#include "WorldConfig.h"
#endif
#include "QuestDef.h"
#include "GossipDef.h"
#include <cstring>
#include "LootMgr.h"
#include "TemporarySummon.h"
#include "Item.h"
#include "SpellAuraEffects.h"
#include "SpellHistory.h"

using namespace Acore::ChatCommands;

namespace
{
    class GlobalScalingBasicEvent : public BasicEvent
    {
    public:
        GlobalScalingBasicEvent(std::function<void()> callback, std::function<void()> abortCallback = nullptr)
            : _callback(std::move(callback)), _abortCallback(std::move(abortCallback)) {}

        bool Execute(uint64, uint32) override
        {
            if (_callback)
                _callback();
            return true;
        }

        void Abort(uint64) override
        {
            if (_abortCallback)
                _abortCallback();
        }

        bool IsDeletable() const override { return true; }

    private:
        std::function<void()> _callback;
        std::function<void()> _abortCallback;
    };

    std::string ToLowerCopy(std::string str)
    {
        std::transform(str.begin(), str.end(), str.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return str;
    }

    std::string TrimCopy(std::string const& str)
    {
        size_t first = str.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
            return "";
        size_t last = str.find_last_not_of(" \t\r\n");
        return str.substr(first, last - first + 1);
    }

    inline int32 SafeScaleInt32(int32 value, float mult)
    {
        if (value <= 0 || mult <= 0.0f)
            return 0;

        double scaled = static_cast<double>(value) * static_cast<double>(mult);
        if (scaled >= 2100000000.0)
            return 2100000000;

        return std::max<int32>(1, static_cast<int32>(scaled));
    }

    inline uint32 SafeScaleUInt32(uint32 value, float mult)
    {
        if (value == 0 || mult <= 0.0f)
            return 0u;

        double scaled = static_cast<double>(value) * static_cast<double>(mult);
        if (scaled >= 2100000000.0)
            return 2100000000u;

        return std::max<uint32>(1u, static_cast<uint32>(scaled));
    }

    template <typename T, typename = void>
    struct HasSessionIsHeadless : std::false_type {};
    template <typename T>
    struct HasSessionIsHeadless<T, std::void_t<decltype(std::declval<T*>()->IsHeadless())>> : std::true_type {};

    template <typename T, typename = void>
    struct HasSessionIsBot : std::false_type {};
    template <typename T>
    struct HasSessionIsBot<T, std::void_t<decltype(std::declval<T*>()->IsBot())>> : std::true_type {};

    template <typename SessionT>
    bool IsBotSessionSafe(SessionT* session)
    {
        if constexpr (HasSessionIsHeadless<SessionT>::value)
            if (session->IsHeadless())
                return true;
        if constexpr (HasSessionIsBot<SessionT>::value)
            if (session->IsBot())
                return true;
        return false;
    }

    bool IsLikelyBotPlayer(Player const* player)
    {
        if (!player)
            return true;
        WorldSession* session = const_cast<WorldSession*>(player->GetSession());
        if (!session)
            return true;
        if (IsBotSessionSafe(session))
            return true;
        std::string const& addr = session->GetRemoteAddress();
        if (addr.empty() || addr == "0.0.0.0" || addr == "<none>" || addr == "none" || addr == "<bot>" || addr == "Bot")
            return true;
        return false;
    }

    WorldPacket BuildCreatureQueryPacket(CreatureTemplate const* ci, uint32 entry, uint32 visualRank, uint32 visualTypeFlags, LocaleConstant loc_idx)
    {
        std::string Name = ci->Name;
        std::string Title = ci->SubName;

        if (loc_idx >= LOCALE_enUS)
        {
            if (CreatureLocale const* cl = sObjectMgr->GetCreatureLocale(entry))
            {
                ObjectMgr::GetLocaleString(cl->Name, loc_idx, Name);
                ObjectMgr::GetLocaleString(cl->Title, loc_idx, Title);
            }
        }

        WorldPacket data(SMSG_CREATURE_QUERY_RESPONSE, 100);
        data << uint32(entry);                                       // creature entry
        data << Name;
        data << uint8(0) << uint8(0) << uint8(0);                    // name2, name3, name4, always empty
        data << Title;
        data << ci->IconName;                                        // "Directions" for guard, string for Icons 2.3.0
        data << uint32(visualTypeFlags);                             // flags (0x04 = boss skull level display)
        data << uint32(ci->type);                                    // CreatureType.dbc
        data << uint32(ci->family);                                  // CreatureFamily.dbc
        data << uint32(visualRank);                                  // Creature Rank (elite, boss, etc)
        data << uint32(ci->KillCredit[0]);                           // new in 3.1, kill credit
        data << uint32(ci->KillCredit[1]);                           // new in 3.1, kill credit
        if (ci->GetModelByIdx(0))
            data << uint32(ci->GetModelByIdx(0)->CreatureDisplayID); // Modelid1
        else
            data << uint32(0);                                       // Modelid1
        if (ci->GetModelByIdx(1))
            data << uint32(ci->GetModelByIdx(1)->CreatureDisplayID); // Modelid2
        else
            data << uint32(0);                                       // Modelid2
        if (ci->GetModelByIdx(2))
            data << uint32(ci->GetModelByIdx(2)->CreatureDisplayID); // Modelid3
        else
            data << uint32(0);                                       // Modelid3
        if (ci->GetModelByIdx(3))
            data << uint32(ci->GetModelByIdx(3)->CreatureDisplayID); // Modelid4
        else
            data << uint32(0);                                       // Modelid4
        data << float(ci->ModHealth);                                // dmg/hp modifier
        data << float(ci->ModMana);                                  // dmg/mana modifier
        data << uint8(ci->RacialLeader);

        CreatureQuestItemList const* items = sObjectMgr->GetCreatureQuestItemList(entry);
        if (items)
            for (std::size_t i = 0; i < MAX_CREATURE_QUEST_ITEMS; ++i)
                data << (i < items->size() ? uint32((*items)[i]) : uint32(0));
        else
            for (std::size_t i = 0; i < MAX_CREATURE_QUEST_ITEMS; ++i)
                data << uint32(0);

        data << uint32(ci->movementId);                              // CreatureMovementInfo.dbc
        return data;
    }
}

namespace GlobalScaleConfig
{
    enum EffectiveRank : uint8
    {
        RANK_NORMAL     = 0, // Overworld: Normal       | Instance: Trash
        RANK_ELITE      = 1, // Overworld: Elite        | Instance: Commander
        RANK_RARE_ELITE = 2, // Overworld: RareElite    | Instance: BossNonSkull
        RANK_BOSS       = 3, // Overworld: Boss (Skull) | Instance: BossSkull
        RANK_RARE       = 4, // Overworld: Rare         | Instance: Trash fallback
        RANK_TRIGGER    = 5  // Overworld: Trigger      | Instance: Trigger
    };

    struct DynamicRankZone
    {
        uint32 MapId = 0;
        float X = 0.0f;
        float Y = 0.0f;
        float Radius = 150.0f;
        bool PromoteNormalToElite = false;
        bool PromoteEliteToBoss = false;
    };

    struct InstanceLeaderEntry
    {
        uint32 Level = 0;
        std::string Name;
    };

    std::atomic<bool> isConfigInit(false);
    std::atomic<bool> hasDynamicCreatureRanks(false);
    std::atomic<bool> hasActiveVisualOverrides(false);
    std::atomic<uint64> ScalingRevision(1);

    // Follow-Player live runtime state (never nest locks with ConfigRWLock/CacheMutex)
    std::atomic<uint64> FollowPlayerTrackedGuid(0);
    std::atomic<uint32> FollowPlayerActiveLevel(0);
    std::atomic<bool> FollowPlayerManualOverride(false);
    std::mutex FollowPlayerMutex;
    std::string FollowPlayerTrackedName;

    // Follow-Instance-Leader per-instance cache (leaf lock, never nested)
    std::mutex InstanceLeaderMutex;
    std::unordered_map<uint32, InstanceLeaderEntry> InstanceLeaderCache;

    std::shared_mutex ConfigRWLock;
    std::shared_mutex CacheMutex;
    std::mutex DynamicRanksMutex;
    std::mutex VisualRankMutex;
    std::mutex AddonMutex;

    constexpr char const* ADDON_PREFIX = "GSC";
    bool AddonSync = true;
    std::unordered_map<uint64, ObjectGuid> AddonSubscribers;

    void BroadcastAddonStateToAll();

    bool Enable = true;
    bool AffectDungeons = true;
    bool AffectRaids = true;
    bool AffectBattlegroundsAndArena = false;
    uint32 BaseLevel = 80;
    uint32 DungeonBaseLevel = 80;
    uint32 RaidBaseLevel = 80;
    uint32 InstanceScalingDelay = 1000;
    uint32 PeriodicCheckInterval = 1000;
    float UpdateDistance = 150.0f;

    // Follow-Player configuration (solo/named-player level tracking)
    bool FollowPlayerEnable = false;
    std::vector<std::string> FollowPlayerNamesRaw;
    std::unordered_set<std::string> FollowPlayerNamesLower;
    bool FollowPlayerAffectOverworld = true;
    bool FollowPlayerAffectDungeons = true;
    bool FollowPlayerAffectRaids = false;
    bool FollowPlayerOnlyAroundPlayer = false;
    float FollowPlayerRadius = 200.0f;
    bool FollowPlayerOfflineFallback = true;

    // Follow-Instance-Leader configuration (per-instance group/raid leader tracking)
    bool FollowInstanceLeaderEnable = false;
    bool FollowInstanceLeaderAffectDungeons = true;
    bool FollowInstanceLeaderAffectRaids = true;
    bool FollowInstanceLeaderPriorityOverNamed = true;

    // Quest XP & Max-Level Gold Scaling (QuestXP.dbc)
    bool QuestXPEnable = false;
    float QuestXPMult = 1.0f;
    bool QuestXPAffectMaxLevel = true;
    float QuestXPMaxLevelGoldMult = 1.0f;
    bool QuestXPVisualLevelEnable = true;

    // Creature Loot Money Scaling (DB median BaseGold table, CreatureBaseStats-style)
    bool GoldEnable = true;
    float GoldMaxRatio = 20.0f;
    float BaseGoldTable[3][84] = {};
    std::atomic<bool> isBaseGoldBuilt(false);

    // Dynamic Overworld Rank Promotion & Visual Portrait settings
    bool VisualRankUpdateEnable = true;
    bool DynamicRankEnable = false;
    bool DynamicRankAffectDungeons = false;
    bool DynamicRankAffectRaids = false;
    bool DynamicRankAffectBattlegroundsAndArena = false;
    bool DynamicRankAffectCityNPCs = false;
    bool DynamicRankPromoteNormalToElite = false;
    bool DynamicRankPromoteEliteToBoss = false;
    float DynamicRankDefaultRadius = 150.0f;

    std::vector<DynamicRankZone> DynamicRankZones;
    std::unordered_map<uint64, uint8> DynamicCreatureRanks;

    // Visual portrait tracking (protected strictly by VisualRankMutex, never nested)
    std::unordered_set<uint32> visuallyModifiedEntries;
    std::unordered_map<uint64, std::unordered_map<uint32, uint64>> playerSentVisualRanks;

    float MultGeneral = 1.0f, MultOverworld = 1.0f;
    float MultHP = 1.0f, MultDamage = 1.0f, MultSpell = 1.0f;
    float ElementalMeleeMult = 0.38f;
    float ElementalWeaponSpellMult = 0.38f;

    std::set<uint32> ExcludedMaps;
    std::set<uint32> ExcludedCreatures;
    std::set<uint32> ForceBossCreatures;
    std::map<uint32, uint8> ForceCreatureRanks;

    std::map<uint32, CustomScaleData> CustomCreatures;
    std::map<uint32, float> CustomHealingSpells;
    std::map<uint32, float> CustomDamageSpells;
    std::map<uint32, float> CustomShieldSpells;
    std::map<uint32, float> CustomMeleeSpells;

    struct MapSizeData {
        float TrashScale;
        float BossScale;
    };

    struct OverworldSizeData {
        float TrashScale;
        float EliteScale;
        float RareEliteScale;
        float RareScale;
        float SkullBossScale;
    };

    bool SizeOverrideMapsEnable = true;
    bool SizeOverrideOverworldEnable = true;
    bool SizeOverrideAffectFriendlyNPCs = false;

    std::map<uint32, MapSizeData> SizeOverrideMaps;
    std::map<uint32, OverworldSizeData> SizeOverrideOverworld;
    std::map<uint32, float> SizeOverrideCreatures;

    struct InstanceRankData {
        RankData Trash;
        RankData Commander;
        RankData BossNonSkull;
        RankData BossSkull;
        RankData Trigger;
    };

    std::unordered_map<uint64, InstanceRankData> CustomInstanceMaps;

    RankData OverworldRanks[6];
    StatMults ExpansionMult[3];
    StatExponents ExpansionExponents[3];

    inline void GetMapEnv(Map const* map, bool& isDungeon, bool& isRaid, bool& isBattleground)
    {
        isDungeon = false;
        isRaid = false;
        isBattleground = false;
        if (!map)
            return;

        if (map->IsBattlegroundOrArena())
        {
            isBattleground = true;
            return;
        }

        uint32 mapId = map->GetId();
        isRaid = map->IsRaid() && (mapId != 229);
        isDungeon = !isRaid && (map->IsDungeon() || mapId == 229);
    }

    struct CachedBaseStats
    {
        uint32 Entry;
        uint32 NativeLevel;
        uint32 SpawnLevel;
        uint32 EffectiveNativeLevel;
        uint32 ScaledLevel;
        uint32 AppliedBaseLevel;
        bool HasCustomBaseLevel;
        uint64 AppliedRevision;
        float MinDmg;
        float MaxDmg;
        float MinOffHandDmg;
        float MaxOffHandDmg;
        float MinRangedDmg;
        float MaxRangedDmg;
        uint32 MeleeAP;
        uint32 RangedAP;
        uint32 OriginalMaxHealth;
        uint32 ScaledMaxHealth;
        uint32 TempScaledMaxHealth;
        uint32 OriginalMaxMana;
        uint32 OriginalArmor;
        uint32 OriginalResistances[6];
        float OriginalScale;
        float ScaledScale;
        float ScaledMinDmg;
        float IntrinsicHpScale;
        float IntrinsicDmgScale;
        float IntrinsicSpellScale;
        float IntrinsicCoreSpellScale;
        float IntrinsicDoTScale;
        float IntrinsicHealScale;
        float CachedDamageMult;
        float CachedSpellMult;
        float CachedDoTMult;
        float CachedHealMult;
        float EffectiveGoldMult;
        bool LootGoldScaled;
        uint32 VisualRank;
        uint32 VisualTypeFlags;
        bool VisualRankOverridden;
		bool WasLockedOnScale;
    };

    struct CreatureScaleContext
    {
        StatMults Mults;
        RankData Rank;
        StatExponents Exponents;
        uint32 Expansion = 0;
        uint8 NativeRank = RANK_NORMAL;
        uint8 EffectiveRank = RANK_NORMAL;
        std::string RankSource = "Native";
        bool IsDungeon = false;
        bool IsRaid = false;
        bool IsBattleground = false;
    };

    std::unordered_set<uint64> scaledCreatures;
    std::unordered_set<uint64> activePeriodicChecks;
    std::unordered_set<uint64> activePlayerWatchdogs;
    std::unordered_map<uint64, CachedBaseStats> creatureBaseStatsCache;
    // Clean per-entry native stat reference (protected by CacheMutex)
    std::unordered_map<uint32, CachedBaseStats> templateNativeStatsCache;

	float ResolveSafeNativeScale(Creature const* creature, CreatureTemplate const* cInfo)
    {
        if (cInfo)
        {
            uint32 nativeDisplayId = creature ? creature->GetNativeDisplayId() : 0u;
            float firstValidScale = 0.0f;
            for (uint32 idx = 0; idx < 4; ++idx)
            {
                if (CreatureModel const* model = cInfo->GetModelByIdx(idx))
                {
                    if (model->CreatureDisplayID == nativeDisplayId && model->DisplayScale > 0.05f)
                        return model->DisplayScale;
                    if (firstValidScale <= 0.0f && model->DisplayScale > 0.05f)
                        firstValidScale = model->DisplayScale;
                }
            }
            if (firstValidScale > 0.05f)
                return firstValidScale;
        }

        if (creature)
        {
            float liveScale = creature->GetFloatValue(OBJECT_FIELD_SCALE_X);
            if (liveScale > 0.05f)
                return liveScale;
        }

        return 1.0f;
    }

    float ComputeEffectiveTargetScale(Creature const* creature, float baseScaledScale)
    {
        if (!creature || baseScaledScale <= 0.05f)
            return baseScaledScale;

        float targetScale = baseScaledScale;
        if (creature->HasAuraType(SPELL_AURA_MOD_SCALE))
        {
            auto const& scaleAuras = creature->GetAuraEffectsByType(SPELL_AURA_MOD_SCALE);
            for (AuraEffect const* aurEff : scaleAuras)
            {
                if (!aurEff)
                    continue;

                float factor = 1.0f + (static_cast<float>(aurEff->GetAmount()) / 100.0f);
                if (factor > 0.05f)
                    targetScale *= factor;
            }
        }

        return std::clamp(targetScale, 0.05f, 25.0f);
    }

    // Must be called ONLY while holding unique_lock<shared_mutex> on CacheMutex
    CachedBaseStats BuildCleanBaseStats(Creature* creature, CreatureTemplate const* cInfo, CreatureTemplate const* queryTemplate, bool suspectDirty)
    {
        uint32 minNativeLvl = cInfo->minlevel > 0 ? cInfo->minlevel : 1;
        uint32 maxNativeLvl = std::max<uint32>(minNativeLvl, cInfo->maxlevel);
        uint32 liveLevel    = creature->GetLevel();
        uint32 clampedLevel = std::clamp(liveLevel, minNativeLvl, maxNativeLvl);

        CreatureBaseStats const* cStats = sObjectMgr->GetCreatureBaseStats(static_cast<uint8>(clampedLevel), cInfo->unit_class);
        float dmgMod = std::max(0.01f, cInfo->DamageModifier);

        uint32 expectedHP     = cStats ? cStats->GenerateHealth(cInfo) : 0;
        float expectedBaseDmg = cStats ? cStats->GenerateBaseDamage(cInfo) : 0.0f;
        uint32 liveHP         = creature->GetMaxHealth();
        float liveMinDmg      = creature->GetFloatValue(UNIT_FIELD_MINDAMAGE);

        float hpTolerance  = suspectDirty ? 1.05f : 1.35f;
        float dmgTolerance = suspectDirty ? 1.15f : 2.20f;

        bool levelLooksScaled = (liveLevel > maxNativeLvl);
        bool hpLooksScaled    = (expectedHP > 0) && (liveHP > static_cast<uint32>(expectedHP * hpTolerance) + 50);
        bool dmgLooksScaled   = (expectedBaseDmg > 0.0f) && (liveMinDmg > (expectedBaseDmg * dmgMod * dmgTolerance) + 50.0f);
        bool isDirty          = levelLooksScaled || hpLooksScaled || dmgLooksScaled;

        // If live stats appear already scaled, reuse a known clean snapshot for this Entry
        if (isDirty)
        {
            auto itTpl = templateNativeStatsCache.find(cInfo->Entry);
            if (itTpl != templateNativeStatsCache.end())
            {
                CachedBaseStats clean = itTpl->second;
                clean.EffectiveNativeLevel = clean.SpawnLevel;
                clean.ScaledLevel = clean.SpawnLevel;
                clean.AppliedBaseLevel = clean.SpawnLevel;
                clean.HasCustomBaseLevel = false;
                clean.AppliedRevision = 0;
                clean.TempScaledMaxHealth = 0;
                clean.CachedDamageMult = 1.0f;
                clean.CachedSpellMult = 1.0f;
                clean.CachedDoTMult = 1.0f;
                clean.CachedHealMult = 1.0f;
                clean.EffectiveGoldMult = 1.0f;
                clean.LootGoldScaled = false;
                clean.VisualRank = queryTemplate->rank;
                clean.VisualTypeFlags = queryTemplate->type_flags;
                clean.VisualRankOverridden = false;
				clean.WasLockedOnScale = false;
                return clean;
            }
        }

        CachedBaseStats baseStats{};
        baseStats.Entry = cInfo->Entry;
        baseStats.NativeLevel = minNativeLvl;
        baseStats.SpawnLevel = isDirty ? clampedLevel : liveLevel;
        baseStats.EffectiveNativeLevel = baseStats.SpawnLevel;
        baseStats.ScaledLevel = baseStats.SpawnLevel;
        baseStats.AppliedBaseLevel = baseStats.SpawnLevel;
        baseStats.HasCustomBaseLevel = false;
        baseStats.AppliedRevision = 0;

        if (isDirty && cStats)
        {
            // Safe fallback: rebuild native baseline from CreatureBaseStats instead of live scaled fields
            uint32 meleeAP  = cStats->AttackPower;
            uint32 rangedAP = cStats->RangedAttackPower;
            float baseAttSpeed   = static_cast<float>(creature->GetAttackTime(BASE_ATTACK)) / 1000.0f;
            float offAttSpeed    = static_cast<float>(creature->GetAttackTime(OFF_ATTACK)) / 1000.0f;
            float rangedAttSpeed = static_cast<float>(creature->GetAttackTime(RANGED_ATTACK)) / 1000.0f;

            float minBase = std::max(1.0f, expectedBaseDmg);
            float maxBase = std::max(2.0f, expectedBaseDmg * 1.5f);

            baseStats.MeleeAP = meleeAP;
            baseStats.RangedAP = rangedAP;
            baseStats.MinDmg = (minBase + (static_cast<float>(meleeAP) / 14.0f) * baseAttSpeed) * dmgMod;
            baseStats.MaxDmg = (maxBase + (static_cast<float>(meleeAP) / 14.0f) * baseAttSpeed) * dmgMod;
            baseStats.MinOffHandDmg = (minBase * 0.5f + (static_cast<float>(meleeAP) / 14.0f) * offAttSpeed * 0.5f) * dmgMod;
            baseStats.MaxOffHandDmg = (maxBase * 0.5f + (static_cast<float>(meleeAP) / 14.0f) * offAttSpeed * 0.5f) * dmgMod;
            baseStats.MinRangedDmg = (minBase + (static_cast<float>(rangedAP) / 14.0f) * rangedAttSpeed) * dmgMod;
            baseStats.MaxRangedDmg = (maxBase + (static_cast<float>(rangedAP) / 14.0f) * rangedAttSpeed) * dmgMod;

            baseStats.OriginalMaxHealth = std::max<uint32>(1, expectedHP);
            baseStats.ScaledMaxHealth = baseStats.OriginalMaxHealth;
            baseStats.OriginalMaxMana = cStats->GenerateMana(cInfo);
            baseStats.OriginalArmor = cStats->GenerateArmor(cInfo);
            baseStats.OriginalScale = ResolveSafeNativeScale(creature, cInfo);

            // CreatureTemplate::resistance[1..6] maps to Holy..Arcane in AzerothCore
            for (int i = 0; i < 6; ++i)
                baseStats.OriginalResistances[i] = static_cast<uint32>(std::max<int32>(0, cInfo->resistance[i + 1]));
        }
        else
        {
            baseStats.MinDmg = liveMinDmg;
            baseStats.MaxDmg = creature->GetFloatValue(UNIT_FIELD_MAXDAMAGE);
            baseStats.MinOffHandDmg = creature->GetFloatValue(UNIT_FIELD_MINOFFHANDDAMAGE);
            baseStats.MaxOffHandDmg = creature->GetFloatValue(UNIT_FIELD_MAXOFFHANDDAMAGE);
            baseStats.MinRangedDmg = creature->GetFloatValue(UNIT_FIELD_MINRANGEDDAMAGE);
            baseStats.MaxRangedDmg = creature->GetFloatValue(UNIT_FIELD_MAXRANGEDDAMAGE);
            baseStats.MeleeAP = creature->GetUInt32Value(UNIT_FIELD_ATTACK_POWER);
            baseStats.RangedAP = creature->GetUInt32Value(UNIT_FIELD_RANGED_ATTACK_POWER);

            // AzerothCore's Creature::SelectLevel does not call UpdateDamagePhysical(RANGED_ATTACK),
            // leaving UNIT_FIELD_MINRANGEDDAMAGE/MAXRANGEDDAMAGE at 0.0f on spawn.
            if ((baseStats.MinRangedDmg <= 0.0f || baseStats.MaxRangedDmg <= 0.0f) && baseStats.MinDmg > 0.0f)
            {
                baseStats.MinRangedDmg = baseStats.MinDmg;
                baseStats.MaxRangedDmg = std::max(baseStats.MinDmg, baseStats.MaxDmg);
            }

            baseStats.OriginalMaxHealth = liveHP;
            baseStats.ScaledMaxHealth = liveHP;
            baseStats.OriginalMaxMana = creature->GetMaxPower(POWER_MANA);
            baseStats.OriginalArmor = creature->GetArmor();
            baseStats.OriginalScale = ResolveSafeNativeScale(creature, cInfo);

            for (int i = 0; i < 6; ++i)
                baseStats.OriginalResistances[i] = creature->GetUInt32Value(UNIT_FIELD_RESISTANCES + 1 + i);
        }
        baseStats.ScaledScale = baseStats.OriginalScale;
        baseStats.ScaledMinDmg = baseStats.MinDmg;
        baseStats.TempScaledMaxHealth = 0;

        baseStats.IntrinsicHpScale = 1.0f;
        baseStats.IntrinsicDmgScale = 1.0f;
        baseStats.IntrinsicSpellScale = 1.0f;
        baseStats.IntrinsicCoreSpellScale = 1.0f;
        baseStats.IntrinsicDoTScale = 1.0f;
        baseStats.IntrinsicHealScale = 1.0f;
        baseStats.CachedDamageMult = 1.0f;
        baseStats.CachedSpellMult = 1.0f;
        baseStats.CachedDoTMult = 1.0f;
        baseStats.CachedHealMult = 1.0f;
        baseStats.EffectiveGoldMult = 1.0f;
			baseStats.LootGoldScaled = false;

			baseStats.VisualRank = queryTemplate->rank;
			baseStats.VisualTypeFlags = queryTemplate->type_flags;
			baseStats.VisualRankOverridden = false;
			baseStats.WasLockedOnScale = false;

        if (!isDirty && templateNativeStatsCache.find(cInfo->Entry) == templateNativeStatsCache.end())
        {
            if (templateNativeStatsCache.size() > 20000)
                templateNativeStatsCache.clear();
            templateNativeStatsCache[cInfo->Entry] = baseStats;
        }

        return baseStats;
    }

    struct BaseStatsRatios
    {
        float HP = 1.0f;
        float Mana = 1.0f;
        float Damage = 1.0f;
        float Armor = 1.0f;
        float Spell = 1.0f;
        float CoreSpell = 1.0f;
        float DoT = 1.0f;
        float Heal = 1.0f;
    };

    uint32 GetTargetExpansionForLevel(uint32 targetLevel, uint32 nativeExp)
    {
        uint32 levelExp = 0;
        if (targetLevel >= 71)
            levelExp = 2;
        else if (targetLevel >= 61)
            levelExp = 1;

        // Upward-only: never project a TBC/WotLK creature onto an earlier expansion table
        return std::min<uint32>(2u, std::max<uint32>(nativeExp, levelExp));
    }

    CreatureBaseStats const* GetSafeCreatureBaseStats(uint32 level, uint8 unitClass, uint32& outLookupLevel)
    {
        uint32 clamped = std::clamp<uint32>(level, 1u, 83u);
        for (uint32 l = clamped; l >= 1; --l)
        {
            if (CreatureBaseStats const* stats = sObjectMgr->GetCreatureBaseStats(static_cast<uint8>(l), unitClass))
            {
                outLookupLevel = l;
                return stats;
            }
            if (unitClass != CLASS_WARRIOR)
            {
                if (CreatureBaseStats const* fallback = sObjectMgr->GetCreatureBaseStats(static_cast<uint8>(l), CLASS_WARRIOR))
                {
                    outLookupLevel = l;
                    return fallback;
                }
            }
        }
        outLookupLevel = clamped;
        return nullptr;
    }

    BaseStatsRatios ComputeClassLevelStatsRatios(Creature const* creature, CreatureTemplate const* cInfo, uint32 nativeLevel, uint32 targetLevel, StatExponents const& spellExps, uint32 nativeExpOverride)
    {
        BaseStatsRatios ratios;
        if (!creature || !cInfo)
            return ratios;

        uint32 safeNativeLvl = std::max<uint32>(1u, nativeLevel);
        uint32 safeTargetLvl = std::max<uint32>(safeNativeLvl, targetLevel);

        uint32 nativeExp = std::min<uint32>(nativeExpOverride, 2u);
        uint32 targetExp = GetTargetExpansionForLevel(safeTargetLvl, nativeExp);

        // Native Level 80+ WotLK mobs stay at exact 1.0x intrinsic ratios
        if (safeTargetLvl == safeNativeLvl && targetExp == nativeExp)
            return ratios;

        uint32 nativeLookupLvl = safeNativeLvl;
        uint32 targetLookupLvl = safeTargetLvl;
        CreatureBaseStats const* nativeStats = GetSafeCreatureBaseStats(safeNativeLvl, cInfo->unit_class, nativeLookupLvl);
        CreatureBaseStats const* targetStats = GetSafeCreatureBaseStats(safeTargetLvl, cInfo->unit_class, targetLookupLvl);

        if (!nativeStats || !targetStats)
            return ratios;

        // Mild extrapolation only if BaseLevel + LevelBonus exceeds the DB max row (usually 83)
        float overCapRatio   = (safeTargetLvl > targetLookupLvl) ? (static_cast<float>(safeTargetLvl) / static_cast<float>(targetLookupLvl)) : 1.0f;
        float overCapHpMult  = (overCapRatio > 1.0f) ? std::pow(overCapRatio, 2.5f) : 1.0f;
        float overCapDmgMult = (overCapRatio > 1.0f) ? std::pow(overCapRatio, 2.0f) : 1.0f;

        // 1. Health
        float nativeHP = std::max(1.0f, static_cast<float>(nativeStats->BaseHealth[nativeExp]));
        float targetHP = std::max(1.0f, static_cast<float>(targetStats->BaseHealth[targetExp]));
        ratios.HP = std::max(1.0f, (targetHP / nativeHP) * overCapHpMult);

        // Normalize Vanilla (exp 0, Lv 21-60) creature_template.HealthModifier drift (1.025 -> 1.35)
        // when scaling into TBC/WotLK tables (targetExp >= 1). Strictly ignores TBC/WotLK mobs
        // (including Lv 58 Hellfire Peninsula on Map 530) and never penalizes mobs with ModHealth <= 1.0.
        uint32 mapId = creature->FindMap() ? creature->FindMap()->GetId() : 0u;
        bool isTbcOrWotlkOverworld = (mapId == 530u || mapId == 571u);
        uint32 refLvl = std::min<uint32>(std::max<uint32>(safeNativeLvl, cInfo->maxlevel), 60u);
        if (nativeExp == 0u && targetExp >= 1u && !isTbcOrWotlkOverworld && refLvl >= 20u && cInfo->ModHealth > 1.0f)
        {
            uint32 lvlOffset = (refLvl > 21u) ? (refLvl - 21u) : 0u;
            float expectedVanillaDrift = std::min(1.35f, 1.05f + 0.325f * (static_cast<float>(lvlOffset) / 35.0f));
            float driftToRemove = std::clamp(cInfo->ModHealth, 1.0f, expectedVanillaDrift);
            ratios.HP = std::max(1.0f, ratios.HP / driftToRemove);
        }

        // 2. Mana
        float nativeMana = static_cast<float>(nativeStats->BaseMana);
        float targetMana = static_cast<float>(targetStats->BaseMana);
        if (nativeMana > 0.0f && targetMana > 0.0f)
            ratios.Mana = std::max(1.0f, (targetMana / nativeMana) * overCapDmgMult);
        else
            ratios.Mana = ratios.HP;

        // 3. Armor
        float nativeArmor = std::max(1.0f, static_cast<float>(nativeStats->BaseArmor));
        float targetArmor = std::max(1.0f, static_cast<float>(targetStats->BaseArmor));
        ratios.Armor = std::max(1.0f, (targetArmor / nativeArmor) * overCapRatio);

        // 4. Melee & Ranged Damage (BaseDamage[exp] + AttackPower contribution)
        float attSpeed  = std::max(0.5f, static_cast<float>(creature->GetAttackTime(BASE_ATTACK)) / 1000.0f);
        float nativeDmg = std::max(1.0f, nativeStats->BaseDamage[nativeExp] + (static_cast<float>(nativeStats->AttackPower) / 14.0f) * attSpeed);
        float targetDmg = std::max(1.0f, targetStats->BaseDamage[targetExp] + (static_cast<float>(targetStats->AttackPower) / 14.0f) * attSpeed);
        ratios.Damage = std::max(1.0f, (targetDmg / nativeDmg) * overCapDmgMult);

        // 5. Spells, DoTs & Heals (anchored to CreatureBaseStats damage progression with Lv 5 floor)
        float spellBaseRatio = ratios.Damage;
        if (safeNativeLvl < 5u)
        {
            uint32 spLookupLvl = 5u;
            if (CreatureBaseStats const* spNativeStats = GetSafeCreatureBaseStats(5u, cInfo->unit_class, spLookupLvl))
            {
                float spNativeDmg = std::max(1.0f, spNativeStats->BaseDamage[nativeExp] + (static_cast<float>(spNativeStats->AttackPower) / 14.0f) * attSpeed);
                spellBaseRatio = std::max(1.0f, (targetDmg / spNativeDmg) * overCapDmgMult);
            }
        }

        ratios.Spell = std::pow(spellBaseRatio, spellExps.Spell);
        ratios.DoT   = std::pow(spellBaseRatio, spellExps.DoT);
        ratios.Heal  = std::pow(spellBaseRatio, spellExps.Heal);

        if (targetExp > nativeExp)
        {
            float targetSameExpDmg = std::max(1.0f, static_cast<float>(targetStats->BaseDamage[nativeExp]));
            float targetNewExpDmg  = std::max(1.0f, static_cast<float>(targetStats->BaseDamage[targetExp]));
            ratios.CoreSpell = std::clamp(targetNewExpDmg / targetSameExpDmg, 1.0f, 4.0f);
        }
        return ratios;
    }

    // Builds an in-memory BaseGold[expansion][level] median curve from loaded creature_template rows
    // (normal rank == 0 creatures that natively drop money). Zero SQL queries required.
    void BuildBaseGoldTable()
    {
        std::vector<float> buckets[3][84];

        if (CreatureTemplateContainer const* templates = sObjectMgr->GetCreatureTemplates())
        {
            for (auto const& pair : *templates)
            {
                CreatureTemplate const& cInfo = pair.second;
                if (cInfo.rank != 0 || cInfo.mingold == 0 || cInfo.maxgold < cInfo.mingold)
                    continue;

                uint32 exp = std::min<uint32>(cInfo.expansion, 2u);
                uint32 minLvl = cInfo.minlevel > 0 ? cInfo.minlevel : 1u;
                uint32 maxLvl = std::max<uint32>(minLvl, cInfo.maxlevel);
                uint32 avgLvl = std::clamp<uint32>((minLvl + maxLvl) / 2u, 1u, 83u);

                float avgCopper = 0.5f * (static_cast<float>(cInfo.mingold) + static_cast<float>(cInfo.maxgold));
                buckets[exp][avgLvl].push_back(avgCopper);
            }
        }

        for (uint32 exp = 0; exp < 3; ++exp)
        {
            BaseGoldTable[exp][0] = 0.0f;
            for (uint32 lvl = 1; lvl <= 83; ++lvl)
            {
                auto& vec = buckets[exp][lvl];
                if (vec.empty())
                {
                    BaseGoldTable[exp][lvl] = 0.0f;
                    continue;
                }

                size_t mid = vec.size() / 2;
                std::nth_element(vec.begin(), vec.begin() + mid, vec.end());
                float median = vec[mid];
                if ((vec.size() % 2) == 0)
                {
                    auto maxLower = std::max_element(vec.begin(), vec.begin() + mid);
                    median = 0.5f * (median + *maxLower);
                }
                BaseGoldTable[exp][lvl] = std::max(1.0f, median);
            }

            // Fill empty levels via linear interpolation between nearest populated levels
            for (uint32 lvl = 1; lvl <= 83; ++lvl)
            {
                if (BaseGoldTable[exp][lvl] > 0.0f)
                    continue;

                uint32 prevLvl = 0;
                for (uint32 p = lvl; p > 1; --p)
                {
                    if (BaseGoldTable[exp][p - 1] > 0.0f)
                    {
                        prevLvl = p - 1;
                        break;
                    }
                }

                uint32 nextLvl = 0;
                for (uint32 n = lvl + 1; n <= 83; ++n)
                {
                    if (BaseGoldTable[exp][n] > 0.0f)
                    {
                        nextLvl = n;
                        break;
                    }
                }

                if (prevLvl > 0 && nextLvl > 0)
                {
                    float t = static_cast<float>(lvl - prevLvl) / static_cast<float>(nextLvl - prevLvl);
                    BaseGoldTable[exp][lvl] = BaseGoldTable[exp][prevLvl] + t * (BaseGoldTable[exp][nextLvl] - BaseGoldTable[exp][prevLvl]);
                }
                else if (prevLvl > 0)
                {
                    BaseGoldTable[exp][lvl] = BaseGoldTable[exp][prevLvl];
                }
                else if (nextLvl > 0)
                {
                    BaseGoldTable[exp][lvl] = BaseGoldTable[exp][nextLvl];
                }
                else
                {
                    BaseGoldTable[exp][lvl] = (exp > 0 && BaseGoldTable[exp - 1][lvl] > 0.0f) ? BaseGoldTable[exp - 1][lvl] : 1.0f;
                }
            }
        }

        isBaseGoldBuilt.store(true, std::memory_order_release);

        LOG_INFO("module",
            "mod-global-scaling: Built BaseGold median table (copper) -> Vanilla Lv10: {:.0f}, Lv60: {:.0f} | TBC Lv70: {:.0f} | WotLK Lv80: {:.0f}",
            BaseGoldTable[0][10], BaseGoldTable[0][60], BaseGoldTable[1][70], BaseGoldTable[2][80]);
    }

    float ComputeGoldScalingRatio(CreatureTemplate const* cInfo, uint32 nativeLevel, uint32 targetLevel, float maxRatio)
    {
        if (!cInfo || !isBaseGoldBuilt.load(std::memory_order_acquire))
            return 1.0f;

        // Level-5 native floor smooths 1-4 copper starter-zone variance
        uint32 safeNativeLvl = std::max<uint32>(5u, nativeLevel);
        uint32 safeTargetLvl = std::max<uint32>(safeNativeLvl, targetLevel);

        uint32 nativeExp = std::min<uint32>(cInfo->expansion, 2u);
        uint32 targetExp = GetTargetExpansionForLevel(safeTargetLvl, nativeExp);

        if (safeTargetLvl == safeNativeLvl && targetExp == nativeExp)
            return 1.0f;

        uint32 nativeIdx = std::min<uint32>(safeNativeLvl, 83u);
        uint32 targetIdx = std::min<uint32>(safeTargetLvl, 83u);

        float nativeGold = std::max(1.0f, BaseGoldTable[nativeExp][nativeIdx]);
        float targetGold = std::max(1.0f, BaseGoldTable[targetExp][targetIdx]);
        float overCap    = (safeTargetLvl > 83u) ? (static_cast<float>(safeTargetLvl) / 83.0f) : 1.0f;

        float ratio = (targetGold / nativeGold) * overCap;
        return std::clamp(ratio, 1.0f, std::max(1.0f, maxRatio));
    }

    void EnsureConfigLoaded();

    // Scales loot->gold once per slain creature using the multiplier cached while the creature was alive.
    // Never modifies items, drop rates, reputation, or any unit fields.
    bool ApplyLootGoldScaling(Creature* creature, Loot* loot)
    {
        if (!creature || !loot || loot->gold == 0 || creature->IsAlive())
            return false;

        EnsureConfigLoaded();

        bool enable = false;
        bool goldEnable = false;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            enable = Enable;
            goldEnable = GoldEnable;
        }

        if (!enable || !goldEnable)
            return false;

        uint64 guid = creature->GetGUID().GetRawValue();
        float goldMult = 1.0f;

        {
            std::unique_lock<std::shared_mutex> lock(CacheMutex);
            auto it = creatureBaseStatsCache.find(guid);
            if (it == creatureBaseStatsCache.end())
                return false;

            if (it->second.AppliedRevision == 0 || it->second.LootGoldScaled)
                return false;

            it->second.LootGoldScaled = true;
            goldMult = it->second.EffectiveGoldMult;
        }

        if (goldMult <= 0.0f)
        {
            loot->gold = 0;
            return true;
        }

        if (std::abs(goldMult - 1.0f) < 0.001f)
            return false;

        double scaled = std::round(static_cast<double>(loot->gold) * static_cast<double>(goldMult));
        uint32 newGold = (scaled >= 2000000000.0) ? 2000000000u : static_cast<uint32>(std::max(1.0, scaled));
        if (newGold == loot->gold)
            return false;

        loot->gold = newGold;
        return true;
    }

    void SchedulePeriodicCheck(Creature* creature);
    bool ApplyScalingToCreature(Creature* creature, bool damageOnly = false, bool forceVisualSync = false);

    std::string GetTrackedPlayerName()
    {
        std::lock_guard<std::mutex> lock(FollowPlayerMutex);
        return FollowPlayerTrackedName;
    }

    void SetTrackedPlayer(Player const* player, bool manualOverride)
    {
        if (!player)
            return;

        FollowPlayerTrackedGuid.store(player->GetGUID().GetRawValue(), std::memory_order_release);
        FollowPlayerActiveLevel.store(player->GetLevel(), std::memory_order_release);
        FollowPlayerManualOverride.store(manualOverride, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lock(FollowPlayerMutex);
            FollowPlayerTrackedName = player->GetName();
        }
        ScalingRevision.fetch_add(1, std::memory_order_release);
    }

    void ClearTrackedPlayer(bool clearManualOverride)
    {
        FollowPlayerTrackedGuid.store(0, std::memory_order_release);
        FollowPlayerActiveLevel.store(0, std::memory_order_release);
        if (clearManualOverride)
            FollowPlayerManualOverride.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lock(FollowPlayerMutex);
            FollowPlayerTrackedName.clear();
        }
        ScalingRevision.fetch_add(1, std::memory_order_release);
    }

    // Must be called ONLY when no GlobalScaleConfig locks are held
    bool TryAttachOnlineConfiguredFollowPlayer(uint64 excludeGuid = 0)
    {
        bool followEnabled = false;
        std::vector<std::string> namesCopy;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            followEnabled = FollowPlayerEnable;
            namesCopy = FollowPlayerNamesRaw;
        }

        if (!followEnabled || namesCopy.empty())
            return false;

        for (std::string const& rawName : namesCopy)
        {
            if (Player* onlinePlayer = ObjectAccessor::FindPlayerByName(rawName, false))
            {
                if (onlinePlayer->IsInWorld() && onlinePlayer->GetGUID().GetRawValue() != excludeGuid)
                {
                    SetTrackedPlayer(onlinePlayer, false);
                    return true;
                }
            }
        }

        return false;
    }

    // Map-thread-safe distance check against the single tracked player on the same map
    bool IsCreatureWithinTrackedPlayerRange(Creature const* creature, uint64 trackedGuid, float radius)
    {
        if (!creature || trackedGuid == 0)
            return false;

        Map const* map = creature->FindMap();
        if (!map)
            return false;

        Map::PlayerList const& players = map->GetPlayers();
        for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
        {
            Player const* player = itr->GetSource();
            if (player && player->IsInWorld() && player->GetGUID().GetRawValue() == trackedGuid)
                return creature->IsWithinDistInMap(player, radius);
        }

        return false;
    }

    // Resolves the current instance's group/raid leader level (or solo player's level).
    // Uses InstanceLeaderCache as fallback if the instance is temporarily empty (e.g., wipe/corpse run).
    // Must never be called while holding ConfigRWLock or CacheMutex.
    bool ResolveInstanceLeaderLevel(Map const* map, uint32& outLevel, std::string& outLeaderName, bool updateCache)
    {
        bool isDungeon = false, isRaid = false, isBattleground = false;
        GetMapEnv(map, isDungeon, isRaid, isBattleground);
        if (!isDungeon && !isRaid)
            return false;

        uint32 instanceId = map->GetInstanceId();
        uint32 resolvedLevel = 0;
        std::string resolvedName;

        Group const* foundGroup = nullptr;
        Player const* groupMemberFallback = nullptr;
        Player const* soloFallback = nullptr;

        Map::PlayerList const& players = map->GetPlayers();
        for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
        {
            Player const* player = itr->GetSource();
            if (!player || !player->IsInWorld())
                continue;

            if (Group const* group = player->GetGroup())
            {
                if (player->GetGUID() == group->GetLeaderGUID())
                {
                    resolvedLevel = player->GetLevel();
                    resolvedName = player->GetName();
                    break;
                }

                if (!foundGroup || (!player->IsGameMaster() && groupMemberFallback && groupMemberFallback->IsGameMaster()))
                {
                    foundGroup = group;
                    groupMemberFallback = player;
                }
            }
            else
            {
                if (!soloFallback || (soloFallback->IsGameMaster() && !player->IsGameMaster()))
                    soloFallback = player;
            }
        }

        // Leader is in the group but currently outside the instance (e.g., corpse run or summoning)
        if (resolvedLevel == 0 && foundGroup)
        {
            if (Player* leaderPlayer = ObjectAccessor::FindPlayer(foundGroup->GetLeaderGUID()))
            {
                resolvedLevel = leaderPlayer->GetLevel();
                resolvedName = leaderPlayer->GetName();
            }
        }

        // Solo player (not in a group) inside the instance
        if (resolvedLevel == 0 && !foundGroup && soloFallback)
        {
            resolvedLevel = soloFallback->GetLevel();
            resolvedName = soloFallback->GetName();
        }

        if (resolvedLevel > 0)
        {
            outLevel = resolvedLevel;
            outLeaderName = resolvedName;

            if (updateCache && instanceId != 0)
            {
                std::lock_guard<std::mutex> lock(InstanceLeaderMutex);
                if (InstanceLeaderCache.size() > 2000)
                    InstanceLeaderCache.clear();
                InstanceLeaderCache[instanceId] = { resolvedLevel, resolvedName };
            }
            return true;
        }

        // Fall back to cached instance leader level (wipe / leader offline)
        if (instanceId != 0)
        {
            std::lock_guard<std::mutex> lock(InstanceLeaderMutex);
            auto it = InstanceLeaderCache.find(instanceId);
            if (it != InstanceLeaderCache.end() && it->second.Level > 0)
            {
                outLevel = it->second.Level;
                outLeaderName = it->second.Name;
                return true;
            }
        }

        // Final fallback: offline leader with no prior cache -> use an active group member inside the instance
        if (groupMemberFallback)
        {
            outLevel = groupMemberFallback->GetLevel();
            outLeaderName = groupMemberFallback->GetName();
            if (updateCache && instanceId != 0)
            {
                std::lock_guard<std::mutex> lock(InstanceLeaderMutex);
                if (InstanceLeaderCache.size() > 2000)
                    InstanceLeaderCache.clear();
                InstanceLeaderCache[instanceId] = { outLevel, outLeaderName };
            }
            return true;
        }

        return false;
    }

    bool TryGetDynamicCreatureRank(uint64 guid, uint8& outRank)
    {
        if (!hasDynamicCreatureRanks.load(std::memory_order_acquire))
            return false;

        std::lock_guard<std::mutex> lock(DynamicRanksMutex);
        auto it = DynamicCreatureRanks.find(guid);
        if (it == DynamicCreatureRanks.end())
            return false;

        outRank = it->second;
        return true;
    }

    // Never acquires ConfigRWLock or CacheMutex; SendPacket is always invoked outside VisualRankMutex.
    void SyncVisualRankToNearbyPlayers(Creature* creature, uint32 targetVisualRank, uint32 targetTypeFlags, bool forceResend)
    {
        if (!creature || !creature->IsInWorld())
            return;

        Map* map = creature->FindMap();
        if (!map)
            return;

        uint32 visualEntry = creature->GetEntry();
        CreatureTemplate const* ci = sObjectMgr->GetCreatureTemplate(visualEntry);
        if (!ci)
            ci = creature->GetCreatureTemplate();
        if (!ci)
            return;

        bool isNative = (targetVisualRank == ci->rank && targetTypeFlags == ci->type_flags);

        if (isNative)
        {
            if (!hasActiveVisualOverrides.load(std::memory_order_acquire))
                return;

            bool wasModified = false;
            {
                std::lock_guard<std::mutex> lock(VisualRankMutex);
                wasModified = (visuallyModifiedEntries.count(visualEntry) > 0);
            }

            if (!wasModified && !forceResend)
                return;
        }
        else
        {
            std::lock_guard<std::mutex> lock(VisualRankMutex);
            visuallyModifiedEntries.insert(visualEntry);
            hasActiveVisualOverrides.store(true, std::memory_order_release);
        }

        uint64 packedState = (static_cast<uint64>(targetVisualRank) << 32) | static_cast<uint64>(targetTypeFlags);

        Map::PlayerList const& players = map->GetPlayers();
        for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
        {
            Player* player = itr->GetSource();
            if (!player || !player->IsInWorld() || IsLikelyBotPlayer(player))
                continue;

            WorldSession* session = player->GetSession();
            if (!session)
                continue;

            if (!creature->IsWithinDistInMap(player, 200.0f))
                continue;

            uint64 playerGuid = player->GetGUID().GetRawValue();
            bool shouldSend = false;

            {
                std::lock_guard<std::mutex> lock(VisualRankMutex);
                if (playerSentVisualRanks.size() > 1000)
                    playerSentVisualRanks.clear();

                auto& entryMap = playerSentVisualRanks[playerGuid];
                auto itEntry = entryMap.find(visualEntry);

                if (isNative)
                {
                    if (forceResend || itEntry != entryMap.end())
                    {
                        shouldSend = true;
                        if (itEntry != entryMap.end())
                            entryMap.erase(itEntry);
                    }
                }
                else
                {
                    if (forceResend || itEntry == entryMap.end() || itEntry->second != packedState)
                    {
                        shouldSend = true;
                        entryMap[visualEntry] = packedState;
                    }
                }
            }

            if (shouldSend)
            {
                WorldPacket data = BuildCreatureQueryPacket(ci, visualEntry, targetVisualRank, targetTypeFlags, session->GetSessionDbLocaleIndex());
                session->SendPacket(&data);
            }
        }
    }

    // Reverts all previously overridden entries in client cache for players on the given map
    void RevertAllVisualRanksOnMap(Map* map)
    {
        if (!map || !hasActiveVisualOverrides.load(std::memory_order_acquire))
            return;

        std::vector<uint32> entriesToRevert;
        {
            std::lock_guard<std::mutex> lock(VisualRankMutex);
            entriesToRevert.assign(visuallyModifiedEntries.begin(), visuallyModifiedEntries.end());
            visuallyModifiedEntries.clear();
            playerSentVisualRanks.clear();
            hasActiveVisualOverrides.store(false, std::memory_order_release);
        }

        if (entriesToRevert.empty())
            return;

        Map::PlayerList const& players = map->GetPlayers();
        for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
        {
            Player* player = itr->GetSource();
            if (!player || !player->IsInWorld() || IsLikelyBotPlayer(player))
                continue;

            WorldSession* session = player->GetSession();
            if (!session)
                continue;

            LocaleConstant loc_idx = session->GetSessionDbLocaleIndex();
            for (uint32 entry : entriesToRevert)
            {
                if (CreatureTemplate const* ci = sObjectMgr->GetCreatureTemplate(entry))
                {
                    WorldPacket data = BuildCreatureQueryPacket(ci, entry, ci->rank, ci->type_flags, loc_idx);
                    session->SendPacket(&data);
                }
            }
        }
    }

    char const* GetRankName(uint8 rank, bool isInstance)
    {
        switch (rank)
        {
            case RANK_NORMAL:     return isInstance ? "Trash (0)"        : "Normal (0)";
            case RANK_ELITE:      return isInstance ? "Commander (1)"    : "Elite (1)";
            case RANK_RARE_ELITE: return isInstance ? "BossNonSkull (2)" : "RareElite (2)";
            case RANK_BOSS:       return isInstance ? "BossSkull (3)"    : "Boss (3)";
            case RANK_RARE:       return isInstance ? "Trash/Rare (4)"   : "Rare (4)";
            case RANK_TRIGGER:    return "Trigger (5)";
            default:              return "Unknown";
        }
    }

    std::set<uint32> ParseUInt32Set(std::string const& str)
    {
        std::set<uint32> result;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::stringstream ss2(item);
            std::string subItem;
            while (ss2 >> subItem)
            {
                if (!subItem.empty())
                {
                    try
                    {
                        result.insert(static_cast<uint32>(std::stoul(subItem)));
                    }
                    catch (...) {}
                }
            }
        }
        return result;
    }

    void ParsePlayerNameList(std::string const& str, std::vector<std::string>& outRaw, std::unordered_set<std::string>& outLower)
    {
        outRaw.clear();
        outLower.clear();

        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::string trimmed = TrimCopy(item);
            if (!trimmed.empty())
            {
                std::string lower = ToLowerCopy(trimmed);
                if (outLower.insert(lower).second)
                    outRaw.push_back(trimmed);
            }
        }
    }

    std::map<uint32, uint8> ParseCreatureRanks(std::string const& str)
    {
        std::map<uint32, uint8> result;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::stringstream ss2(item);
            uint32 entry = 0;
            uint32 rank = 0;
            if (ss2 >> entry >> rank)
            {
                if (rank <= RANK_TRIGGER)
                    result[entry] = static_cast<uint8>(rank);
            }
        }
        return result;
    }

    std::map<uint32, CustomScaleData> ParseCustomData(std::string const& str)
    {
        std::map<uint32, CustomScaleData> result;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::stringstream ss2(item);
            uint32 id, baseLvl;
            float hp, mana, dmg, spell, armor, res, gold, heal, dot;

            if (ss2 >> id >> baseLvl >> hp >> mana >> dmg >> spell >> armor >> res >> gold >> heal >> dot)
            {
                result[id] = { baseLvl, {hp, mana, dmg, spell, armor, res, gold, dot, heal} };
            }
        }
        return result;
    }

    std::map<uint32, float> ParseSpellMults(std::string const& str)
    {
        std::map<uint32, float> result;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::stringstream ss2(item);
            uint32 spellId;
            float mult;
            if (ss2 >> spellId >> mult)
            {
                result[spellId] = mult;
            }
        }
        return result;
    }

    std::map<uint32, MapSizeData> ParseMapSizeData(std::string const& str)
    {
        std::map<uint32, MapSizeData> result;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::stringstream ss2(item);
            uint32 mapId;
            float trashMult, bossMult;
            if (ss2 >> mapId >> trashMult >> bossMult)
            {
                result[mapId] = { trashMult, bossMult };
            }
        }
        return result;
    }

    std::map<uint32, OverworldSizeData> ParseOverworldSizeData(std::string const& str)
    {
        std::map<uint32, OverworldSizeData> result;
        std::stringstream ss(str);
        std::string item;
        while (std::getline(ss, item, ','))
        {
            std::stringstream ss2(item);
            uint32 mapId;
            float trash, elite, rareElite, rare, skull;
            if (ss2 >> mapId >> trash >> elite >> rareElite >> rare >> skull)
            {
                result[mapId] = { trash, elite, rareElite, rare, skull };
            }
        }
        return result;
    }

    uint32 RefreshCreaturesInRange(Player* player, float radius, bool forceVisualSync = false)
    {
        if (!player || !player->IsInWorld())
            return 0;

        uint32 updatedCount = 0;
        std::list<Creature*> creatures;
        Acore::AnyUnitInObjectRangeCheck check(player, radius);
        Acore::CreatureListSearcher<Acore::AnyUnitInObjectRangeCheck> searcher(player, creatures, check);
        Cell::VisitObjects(player, searcher, radius);

        for (Creature* creature : creatures)
        {
            if (creature && creature->IsAlive() && !creature->isDead() && ApplyScalingToCreature(creature, false, forceVisualSync))
            {
                SchedulePeriodicCheck(creature);
                updatedCount++;
            }
        }

        return updatedCount;
    }

    void Load(bool reload)
    {
        bool configFollowEnabled = false;
        {
            std::unique_lock<std::shared_mutex> lock(ConfigRWLock);

            if (!reload && isConfigInit.load())
                return;

            Enable = sConfigMgr->GetOption<bool>("GlobalScaling.Enable", true);
            AffectDungeons = sConfigMgr->GetOption<bool>("GlobalScaling.AffectDungeons", true);
            AffectRaids = sConfigMgr->GetOption<bool>("GlobalScaling.AffectRaids", true);
            AffectBattlegroundsAndArena = sConfigMgr->GetOption<bool>("GlobalScaling.AffectBattlegroundsAndArena", false);
            BaseLevel = sConfigMgr->GetOption<uint32>("GlobalScaling.BaseLevel", 80);
            DungeonBaseLevel = sConfigMgr->GetOption<uint32>("GlobalScaling.Dungeon.BaseLevel", 80);
            RaidBaseLevel = sConfigMgr->GetOption<uint32>("GlobalScaling.Raid.BaseLevel", 80);
            InstanceScalingDelay = sConfigMgr->GetOption<uint32>("GlobalScaling.Instance.ScalingDelay", 1000);
            PeriodicCheckInterval = sConfigMgr->GetOption<uint32>("GlobalScaling.PeriodicCheckInterval", 1000);
            UpdateDistance = sConfigMgr->GetOption<float>("GlobalScaling.UpdateDistance", 150.0f);

            FollowPlayerEnable = sConfigMgr->GetOption<bool>("GlobalScaling.FollowPlayer.Enable", false);
            ParsePlayerNameList(sConfigMgr->GetOption<std::string>("GlobalScaling.FollowPlayer.Names", ""), FollowPlayerNamesRaw, FollowPlayerNamesLower);
            FollowPlayerAffectOverworld = sConfigMgr->GetOption<bool>("GlobalScaling.FollowPlayer.AffectOverworld", true);
            FollowPlayerAffectDungeons = sConfigMgr->GetOption<bool>("GlobalScaling.FollowPlayer.AffectDungeons", true);
            FollowPlayerAffectRaids = sConfigMgr->GetOption<bool>("GlobalScaling.FollowPlayer.AffectRaids", false);
            FollowPlayerOnlyAroundPlayer = sConfigMgr->GetOption<bool>("GlobalScaling.FollowPlayer.OnlyAroundPlayer", false);
            FollowPlayerRadius = std::clamp(sConfigMgr->GetOption<float>("GlobalScaling.FollowPlayer.Radius", 200.0f), 20.0f, 1000.0f);
            FollowPlayerOfflineFallback = sConfigMgr->GetOption<bool>("GlobalScaling.FollowPlayer.OfflineFallback", true);
            configFollowEnabled = FollowPlayerEnable;

            FollowInstanceLeaderEnable = sConfigMgr->GetOption<bool>("GlobalScaling.FollowInstanceLeader.Enable", false);
            FollowInstanceLeaderAffectDungeons = sConfigMgr->GetOption<bool>("GlobalScaling.FollowInstanceLeader.AffectDungeons", true);
            FollowInstanceLeaderAffectRaids = sConfigMgr->GetOption<bool>("GlobalScaling.FollowInstanceLeader.AffectRaids", true);
            FollowInstanceLeaderPriorityOverNamed = sConfigMgr->GetOption<bool>("GlobalScaling.FollowInstanceLeader.PriorityOverNamed", true);

            QuestXPEnable = sConfigMgr->GetOption<bool>("GlobalScaling.QuestXP.Enable", false);
            QuestXPMult = std::max(0.0f, sConfigMgr->GetOption<float>("GlobalScaling.QuestXP.Mult", 1.0f));
            QuestXPAffectMaxLevel = sConfigMgr->GetOption<bool>("GlobalScaling.QuestXP.AffectMaxLevel", true);
            QuestXPMaxLevelGoldMult = std::max(0.0f, sConfigMgr->GetOption<float>("GlobalScaling.QuestXP.MaxLevelGoldMult", 1.0f));
            QuestXPVisualLevelEnable = sConfigMgr->GetOption<bool>("GlobalScaling.QuestXP.VisualLevel.Enable", true);

            GoldEnable = sConfigMgr->GetOption<bool>("GlobalScaling.Gold.Enable", true);
            GoldMaxRatio = std::max(1.0f, sConfigMgr->GetOption<float>("GlobalScaling.Gold.MaxRatio", 20.0f));

            AddonSync = sConfigMgr->GetOption<bool>("GlobalScaling.AddonSync", true);
            VisualRankUpdateEnable = sConfigMgr->GetOption<bool>("GlobalScaling.VisualRankUpdate.Enable", true);
            DynamicRankEnable = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.Enable", false);
            DynamicRankAffectDungeons = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.AffectDungeons", false);
            DynamicRankAffectRaids = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.AffectRaids", false);
            DynamicRankAffectBattlegroundsAndArena = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.AffectBattlegroundsAndArena", false);
            DynamicRankAffectCityNPCs = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.AffectCityNPCs", false);
            DynamicRankPromoteNormalToElite = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.PromoteNormalToElite", false);
            DynamicRankPromoteEliteToBoss = sConfigMgr->GetOption<bool>("GlobalScaling.Overworld.DynamicRank.PromoteEliteToBoss", false);
            DynamicRankDefaultRadius = sConfigMgr->GetOption<float>("GlobalScaling.Overworld.DynamicRank.DefaultRadius", 150.0f);

            SizeOverrideMapsEnable = sConfigMgr->GetOption<bool>("GlobalScaling.SizeOverride.Maps.Enable", true);
            SizeOverrideOverworldEnable = sConfigMgr->GetOption<bool>("GlobalScaling.SizeOverride.Overworld.Enable", true);
            SizeOverrideAffectFriendlyNPCs = sConfigMgr->GetOption<bool>("GlobalScaling.SizeOverride.AffectFriendlyNPCs", false);

            ExpansionExponents[0] = {
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.Vanilla.Spell", 1.20f),
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.Vanilla.Heal", 1.20f),
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.Vanilla.DoT", 1.20f)
            };
            ExpansionExponents[1] = {
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.TBC.Spell", 1.00f),
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.TBC.Heal", 1.00f),
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.TBC.DoT", 1.00f)
            };
            ExpansionExponents[2] = {
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.WotLK.Spell", 1.00f),
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.WotLK.Heal", 1.00f),
                sConfigMgr->GetOption<float>("GlobalScaling.Exponent.WotLK.DoT", 1.00f)
            };

            ExcludedMaps = ParseUInt32Set(sConfigMgr->GetOption<std::string>("GlobalScaling.ExcludedMaps", ""));
            ExcludedCreatures = ParseUInt32Set(sConfigMgr->GetOption<std::string>("GlobalScaling.ExcludedCreatures", ""));
            ForceBossCreatures = ParseUInt32Set(sConfigMgr->GetOption<std::string>("GlobalScaling.ForceBossCreatures", "7023"));
            ForceCreatureRanks = ParseCreatureRanks(sConfigMgr->GetOption<std::string>("GlobalScaling.ForceCreatureRanks", ""));
            CustomCreatures = ParseCustomData(sConfigMgr->GetOption<std::string>("GlobalScaling.CustomCreatures", ""));
            CustomHealingSpells = ParseSpellMults(sConfigMgr->GetOption<std::string>("GlobalScaling.CustomHealingSpells", ""));
            CustomDamageSpells = ParseSpellMults(sConfigMgr->GetOption<std::string>("GlobalScaling.CustomDamageSpells", ""));
            CustomShieldSpells = ParseSpellMults(sConfigMgr->GetOption<std::string>("GlobalScaling.CustomShieldSpells", ""));
            CustomMeleeSpells = ParseSpellMults(sConfigMgr->GetOption<std::string>("GlobalScaling.CustomMeleeSpells", ""));

            SizeOverrideMaps = ParseMapSizeData(sConfigMgr->GetOption<std::string>("GlobalScaling.SizeOverride.Maps", ""));
            SizeOverrideOverworld = ParseOverworldSizeData(sConfigMgr->GetOption<std::string>("GlobalScaling.SizeOverride.Overworld", ""));
            SizeOverrideCreatures = ParseSpellMults(sConfigMgr->GetOption<std::string>("GlobalScaling.SizeOverride.Creatures", ""));

            auto loadRank = [](std::string const& base, RankData& rank) {
                rank.LevelBonus = sConfigMgr->GetOption<int32>(base + ".LevelBonus", 0);
                rank.Stats.HP = sConfigMgr->GetOption<float>(base + ".HP", 1.0f);
                rank.Stats.Mana = sConfigMgr->GetOption<float>(base + ".Mana", 1.0f);
                rank.Stats.Damage = sConfigMgr->GetOption<float>(base + ".Damage", 1.0f);
                rank.Stats.Spell = sConfigMgr->GetOption<float>(base + ".Spell", 1.0f);
                rank.Stats.Armor = sConfigMgr->GetOption<float>(base + ".Armor", 1.0f);
                rank.Stats.Resistance = sConfigMgr->GetOption<float>(base + ".Resistance", 1.0f);
                rank.Stats.Gold = sConfigMgr->GetOption<float>(base + ".Gold", 1.0f);
                rank.Stats.Heal = sConfigMgr->GetOption<float>(base + ".Heal", 1.0f);
                rank.Stats.DoT = sConfigMgr->GetOption<float>(base + ".DoT", 1.0f);
            };

            CustomInstanceMaps.clear();

            std::set<std::pair<uint32, uint32>> activeInstances = {
                {389, 0}, {36, 0}, {43, 0}, {33, 0}, {34, 0}, {48, 0}, {47, 0}, {90, 0}, {189, 0}, {129, 0}, {70, 0}, {209, 0}, {349, 0}, {109, 0}, {230, 0}, {229, 0}, {429, 0}, {289, 0}, {329, 0},
                {309, 0}, {509, 0}, {409, 1}, {469, 1}, {531, 1},
                {543, 0}, {543, 1}, {542, 0}, {542, 1}, {540, 0}, {540, 1}, {547, 0}, {547, 1}, {546, 0}, {546, 1}, {545, 0}, {545, 1}, {557, 0}, {557, 1}, {558, 0}, {558, 1}, {556, 0}, {556, 1}, {555, 0}, {555, 1}, {554, 0}, {554, 1}, {553, 0}, {553, 1}, {552, 0}, {552, 1}, {560, 0}, {560, 1}, {269, 0}, {269, 1}, {585, 0}, {585, 1},
                {532, 0}, {568, 0}, {565, 1}, {544, 1}, {548, 1}, {550, 1}, {534, 1}, {564, 1}, {580, 1},
                {574, 0}, {574, 1}, {576, 0}, {576, 1}, {601, 0}, {601, 1}, {619, 0}, {619, 1}, {608, 0}, {608, 1}, {600, 0}, {600, 1}, {604, 0}, {604, 1}, {599, 0}, {599, 1}, {602, 0}, {602, 1}, {575, 0}, {575, 1}, {578, 0}, {578, 1}, {595, 0}, {595, 1}, {650, 0}, {650, 1}, {632, 0}, {632, 1}, {658, 0}, {658, 1}, {668, 0}, {668, 1},
                {533, 0}, {533, 1}, {615, 0}, {615, 1}, {616, 0}, {616, 1}, {624, 0}, {624, 1}, {603, 0}, {603, 1}, {249, 0}, {249, 1},
                {649, 0}, {649, 1}, {649, 2}, {649, 3}, {631, 0}, {631, 1}, {631, 2}, {631, 3}, {724, 0}, {724, 1}, {724, 2}, {724, 3}
            };

            // Auto-discover any additional custom GlobalScaling.Instance.<map>.<diff>.Rank.* entries from config
            const std::string instPrefix = "GlobalScaling.Instance.";
            for (std::string const& key : sConfigMgr->GetKeysByString(instPrefix))
            {
                if (key.size() <= instPrefix.size() || key.compare(0, instPrefix.size(), instPrefix) != 0)
                    continue;

                size_t dot1 = key.find('.', instPrefix.size());
                if (dot1 == std::string::npos)
                    continue;
                size_t dot2 = key.find('.', dot1 + 1);
                if (dot2 == std::string::npos)
                    continue;

                try
                {
                    uint32 mapId = static_cast<uint32>(std::stoul(key.substr(instPrefix.size(), dot1 - instPrefix.size())));
                    uint32 diff  = static_cast<uint32>(std::stoul(key.substr(dot1 + 1, dot2 - dot1 - 1)));
                    activeInstances.insert({ mapId, diff });
                }
                catch (...) {}
            }

            for (const auto& pair : activeInstances)
            {
                uint32 map = pair.first;
                uint32 diff = pair.second;

                InstanceRankData ir;
                std::string basePath = "GlobalScaling.Instance." + std::to_string(map) + "." + std::to_string(diff) + ".Rank";

                loadRank(basePath + ".Trash", ir.Trash);
                loadRank(basePath + ".Commander", ir.Commander);
                loadRank(basePath + ".BossNonSkull", ir.BossNonSkull);
                loadRank(basePath + ".BossSkull", ir.BossSkull);
                loadRank(basePath + ".Trigger", ir.Trigger);

                uint64 key = (static_cast<uint64>(map) << 32) | static_cast<uint64>(diff);
                CustomInstanceMaps[key] = ir;
            }

            MultGeneral = sConfigMgr->GetOption<float>("GlobalScaling.Mult.General", 1.0f);
            MultOverworld = sConfigMgr->GetOption<float>("GlobalScaling.Mult.Overworld", 1.0f);
            MultHP = std::clamp(sConfigMgr->GetOption<float>("GlobalScaling.Mult.HP", 1.0f), 0.05f, 20.0f);
            MultDamage = std::clamp(sConfigMgr->GetOption<float>("GlobalScaling.Mult.Damage", 1.0f), 0.05f, 20.0f);
            MultSpell = std::clamp(sConfigMgr->GetOption<float>("GlobalScaling.Mult.Spell", 1.0f), 0.05f, 20.0f);
            ElementalMeleeMult = sConfigMgr->GetOption<float>("GlobalScaling.ElementalMeleeMult", 0.38f);
            ElementalWeaponSpellMult = sConfigMgr->GetOption<float>("GlobalScaling.ElementalWeaponSpellMult", 0.38f);

            ExpansionMult[0] = {
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.HP", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Mana", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Damage", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Spell", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Armor", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Resistance", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Gold", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.DoT", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.Vanilla.Heal", 1.0f)
            };
            ExpansionMult[1] = {
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.HP", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Mana", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Damage", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Spell", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Armor", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Resistance", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Gold", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.DoT", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.TBC.Heal", 1.0f)
            };
            ExpansionMult[2] = {
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.HP", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Mana", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Damage", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Spell", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Armor", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Resistance", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Gold", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.DoT", 1.0f),
                sConfigMgr->GetOption<float>("GlobalScaling.Expansion.WotLK.Heal", 1.0f)
            };

            loadRank("GlobalScaling.Rank.Normal", OverworldRanks[0]);
            loadRank("GlobalScaling.Rank.Elite", OverworldRanks[1]);
            loadRank("GlobalScaling.Rank.RareElite", OverworldRanks[2]);
            loadRank("GlobalScaling.Rank.Boss", OverworldRanks[3]);
            loadRank("GlobalScaling.Rank.Rare", OverworldRanks[4]);
            loadRank("GlobalScaling.Rank.Trigger", OverworldRanks[5]);

            isConfigInit.store(true);
        }

        // Acquired only after releasing ConfigRWLock (no nested locks)
        if (reload)
        {
            ScalingRevision.fetch_add(1, std::memory_order_release);

            if (!configFollowEnabled)
            {
                ClearTrackedPlayer(true);
            }
            else if (!FollowPlayerManualOverride.load(std::memory_order_acquire))
            {
                if (!TryAttachOnlineConfiguredFollowPlayer())
                    ClearTrackedPlayer(false);
            }

            {
                std::lock_guard<std::mutex> instLock(InstanceLeaderMutex);
                InstanceLeaderCache.clear();
            }

            {
                std::lock_guard<std::mutex> visLock(VisualRankMutex);
                playerSentVisualRanks.clear();
            }

            BroadcastAddonStateToAll();
        }
    }

    void EnsureConfigLoaded()
    {
        if (!isConfigInit.load())
            Load(false);
    }

    bool IsPlayerOwnedOrControlled(Unit const* unit)
    {
        if (!unit) return false;
        if (unit->IsPlayer()) return true;

        if (Unit const* owner = unit->GetCharmerOrOwner())
        {
            if (owner->IsPlayer()) return true;
            if (owner != unit) return IsPlayerOwnedOrControlled(owner);
        }
        return false;
    }

    uint32 GetClassSpellFamily(uint8 playerClass)
    {
        switch (playerClass)
        {
            case CLASS_WARRIOR:      return SPELLFAMILY_WARRIOR;
            case CLASS_PALADIN:      return SPELLFAMILY_PALADIN;
            case CLASS_HUNTER:       return SPELLFAMILY_HUNTER;
            case CLASS_ROGUE:        return SPELLFAMILY_ROGUE;
            case CLASS_PRIEST:       return SPELLFAMILY_PRIEST;
            case CLASS_DEATH_KNIGHT: return SPELLFAMILY_DEATHKNIGHT;
            case CLASS_SHAMAN:       return SPELLFAMILY_SHAMAN;
            case CLASS_MAGE:         return SPELLFAMILY_MAGE;
            case CLASS_WARLOCK:      return SPELLFAMILY_WARLOCK;
            case CLASS_DRUID:        return SPELLFAMILY_DRUID;
            default:                 return SPELLFAMILY_GENERIC;
        }
    }

    bool HasPotentialReflectContext(Unit const* attacker, SpellInfo const* spellInfo, bool isPeriodic)
    {
        if (!attacker || !spellInfo || spellInfo->DmgClass != SPELL_DAMAGE_CLASS_MAGIC)
            return false;

        if (attacker->HasAuraType(SPELL_AURA_REFLECT_SPELLS))
            return true;

        if (attacker->HasAuraType(SPELL_AURA_REFLECT_SPELLS_SCHOOL))
        {
            auto const& schoolAuras = attacker->GetAuraEffectsByType(SPELL_AURA_REFLECT_SPELLS_SCHOOL);
            for (AuraEffect const* aurEff : schoolAuras)
            {
                if (aurEff && (static_cast<uint32>(aurEff->GetMiscValue()) & spellInfo->SchoolMask) != 0)
                    return true;
            }
        }

        Player const* reflector = attacker->ToPlayer();
        if (!reflector)
        {
            if (Unit const* owner = attacker->GetCharmerOrOwner())
                reflector = owner->ToPlayer();
        }

        if (reflector && reflector->getClass() == CLASS_WARRIOR)
        {
            if (isPeriodic)
                return true;

            SpellHistory const* spellHistory = reflector->GetSpellHistory();
            if (spellHistory && spellHistory->HasCooldown(23920))
                return true;
        }

        return false;
    }

    bool IsReflectableMagicSpell(SpellInfo const* spellInfo)
    {
        if (!spellInfo)
            return false;

        if (spellInfo->DmgClass != SPELL_DAMAGE_CLASS_MAGIC)
            return false;

        if (spellInfo->IsPositive())
            return false;

        // 0x00000040u = SPELL_ATTR0_PASSIVE
        if ((spellInfo->Attributes & 0x00000040u) != 0)
            return false;

        // 0x00000080u = SPELL_ATTR1_CANT_BE_REFLECTED
        if ((spellInfo->AttributesEx & 0x00000080u) != 0)
            return false;

        if (spellInfo->IsTargetingArea())
            return false;

        return true;
    }

    bool IsConfirmedPlayerReflectedSpell(Unit const* attacker, Creature const* targetCreature, SpellInfo const* spellInfo, uint32 nativeLevel)
    {
        if (!attacker || !targetCreature || !spellInfo)
            return false;

        Player const* reflector = attacker->ToPlayer();
        if (!reflector)
        {
            if (Unit const* owner = attacker->GetCharmerOrOwner())
                reflector = owner->ToPlayer();
        }

        if (!reflector)
            return false;

        if (reflector->HasSpell(spellInfo->Id))
            return false;

        if (nativeLevel < 70 && spellInfo->SpellLevel >= 71)
            return false;

        for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
        {
            if (Item const* item = reflector->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            {
                if (ItemTemplate const* proto = item->GetTemplate())
                {
                    for (auto const& itemSpell : proto->Spells)
                    {
                        if (itemSpell.SpellId == spellInfo->Id)
                            return false;
                    }
                }
            }
        }

        if (spellInfo->SpellFamilyName == SPELLFAMILY_GENERIC)
        {
            switch (spellInfo->Id)
            {
                case 54757: // Hand-Mounted Pyro Rocket
                case 13898: // Fiery Weapon
                case 46630: // Deathfrost
                case 60203: // Darkmoon Card: Death
                case 67714: // Reign of the Unliving (NM)
                case 67759: // Reign of the Unliving (HM)
                case 71871: // Bryntroll (NM)
                case 71872: // Bryntroll (HM)
                    return false;
                default:
                    break;
            }
        }

        uint32 playerFamily = GetClassSpellFamily(reflector->getClass());
        if (playerFamily != SPELLFAMILY_GENERIC && spellInfo->SpellFamilyName == playerFamily)
        {
            bool creatureOwnsSpell = false;
            for (uint32 mobSpellId : targetCreature->m_spells)
            {
                if (mobSpellId == spellInfo->Id)
                {
                    creatureOwnsSpell = true;
                    break;
                }
            }

            if (!creatureOwnsSpell && (spellInfo->SpellLevel == 0 || spellInfo->SpellLevel >= 71))
                return false;
        }

        return true;
    }

    bool IsFriendlyOrCityNPC(Creature const* creature, CreatureTemplate const* cInfo)
    {
        if (!creature || !cInfo)
            return false;

        if (creature->GetUInt32Value(UNIT_NPC_FLAGS) != 0)
            return true;

        if (creature->IsCivilian() || creature->IsGuard() || ((cInfo->flags_extra & 0x00008002) != 0))
            return true;

        if (FactionTemplateEntry const* factionTemplate = creature->GetFactionTemplateEntry())
        {
            if ((factionTemplate->ourMask & 7) != 0 || (factionTemplate->friendlyMask & 7) != 0)
                return true;

            if (factionTemplate->faction != 0 && factionTemplate->faction != 70 && (factionTemplate->hostileMask & 7) == 0)
            {
                if (FactionEntry const* factionEntry = sFactionStore.LookupEntry(factionTemplate->faction))
                {
                    if (factionEntry->CanHaveReputation())
                        return true;
                }
            }
        }

        return false;
    }

    bool IsTriggerOrUtilityNPC(Creature const* creature, CreatureTemplate const* cInfo)
    {
        if (!creature || !cInfo)
            return true;

        if (creature->IsTrigger() || ((cInfo->flags_extra & 0x00000080) != 0))
            return true;

        uint32 unitFlags = creature->GetUInt32Value(UNIT_FIELD_FLAGS); 
        if ((unitFlags & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE)) != 0)
            return true;

        return false;
    }

    bool IsExternalCustomSummon(Creature const* creature)
    {
        if (!creature)
            return false;

        // Preserve custom visual scales on companion-spawned TempSummons (e.g. mod-global-scaling-objectives)
        // flagged with UNIT_FLAG_IMMUNE_TO_NPC (0x00000200).
        return creature->IsSummon() &&
               ((creature->GetUInt32Value(UNIT_FIELD_FLAGS) & 0x00000200u) != 0);
    }

    // Prevents placeholder low-level triggers/hazards (e.g., Lv 1 boss vortices/traps) in higher-level
    // encounters from scaling spells from a Lv 5 baseline while casting dungeon/raid-level spells.
    void ResolveEffectiveNativeBaseline(Creature* creature, CreatureTemplate const* cInfo, Map const* map, bool isTrigger, bool isDungeon, bool isRaid, uint32 spawnLevel, uint32& outNativeLevel, uint32& outNativeExp)
    {
        outNativeLevel = std::max<uint32>(1u, spawnLevel);
        outNativeExp   = std::min<uint32>(cInfo->expansion, 2u);

        bool isUtilityOrTrigger = isTrigger || IsTriggerOrUtilityNPC(creature, cInfo);

        // 1. Inherit native level & expansion from creature summoner (e.g., Zul'jin -> Feather Vortex)
        if (TempSummon* tempSummon = creature->ToTempSummon())
        {
            if (Unit* summoner = tempSummon->GetSummonerUnit())
            {
                if (Creature const* summonerCreature = summoner->ToCreature())
                {
                    if (CreatureTemplate const* sInfo = summonerCreature->GetCreatureTemplate())
                    {
                        uint32 sNativeLvl = std::max<uint32>(1u, sInfo->maxlevel > 0 ? sInfo->maxlevel : sInfo->minlevel);
                        uint32 sExp       = std::min<uint32>(sInfo->expansion, 2u);

                        if (isUtilityOrTrigger || (outNativeLevel <= 10u && sNativeLvl >= 20u))
                        {
                            if (sNativeLvl > outNativeLevel)
                                outNativeLevel = sNativeLvl;
                            if (sExp > outNativeExp)
                                outNativeExp = sExp;
                        }
                    }
                }
            }
        }

        // 2. Fallback for static/unowned triggers and placeholder Lv 1-10 hazards inside Dungeons & Raids
        if (map && (isDungeon || isRaid) && (isUtilityOrTrigger || (isRaid && outNativeLevel <= 10u)))
        {
            if (MapEntry const* mapEntry = map->GetEntry())
            {
                uint32 mapExp = std::min<uint32>(mapEntry->Expansion(), 2u);
                if (mapExp > outNativeExp)
                    outNativeExp = mapExp;

                uint32 minInstanceLvl = 1u;
                if (isRaid)
                {
                    if (mapExp == 2u)      minInstanceLvl = 80u;
                    else if (mapExp == 1u) minInstanceLvl = 70u;
                    else                   minInstanceLvl = 60u;
                }
                else
                {
                    bool isHeroic = (static_cast<uint32>(map->GetSpawnMode()) >= 1u);
                    if (mapExp == 2u)      minInstanceLvl = isHeroic ? 80u : 70u;
                    else if (mapExp == 1u) minInstanceLvl = isHeroic ? 70u : 60u;
                }

                if (minInstanceLvl > outNativeLevel)
                    outNativeLevel = minInstanceLvl;
            }
        }
    }

    // Must be called while holding ConfigRWLock ONLY (never acquires any other lock)
    CreatureScaleContext GetCreatureScaleContext(Creature const* creature, CreatureTemplate const* cInfo, bool hasDynRankOverride, uint8 dynRankOverride)
    {
        CreatureScaleContext ctx;
        if (!creature || !cInfo)
            return ctx;

        Map const* map = creature->FindMap();
        if (!map)
            return ctx;

        uint32 mapId = map->GetId();
        uint32 difficulty = static_cast<uint32>(map->GetSpawnMode());
        uint32 masterEntry = creature->GetEntry();
        uint32 templateEntry = cInfo->Entry;

        ctx.Expansion = cInfo->expansion > 2 ? 2 : cInfo->expansion;
        ctx.Exponents = ExpansionExponents[ctx.Expansion];
        GetMapEnv(map, ctx.IsDungeon, ctx.IsRaid, ctx.IsBattleground);

        bool isTrigger = creature->IsTrigger() || ((cInfo->flags_extra & 0x00000080) != 0);
        bool isSkullBoss = (cInfo->rank == 3) || creature->isWorldBoss();
        bool isDungeonBoss = creature->IsDungeonBoss() || ((cInfo->type_flags & 0x00000004) != 0) || (cInfo->rank == 2);

        // 1. Determine native rank
        if (isTrigger)             ctx.NativeRank = RANK_TRIGGER;
        else if (isSkullBoss)      ctx.NativeRank = RANK_BOSS;
        else if (isDungeonBoss)    ctx.NativeRank = RANK_RARE_ELITE;
        else if (cInfo->rank == 4) ctx.NativeRank = RANK_RARE;
        else if (cInfo->rank == 1) ctx.NativeRank = RANK_ELITE;
        else                       ctx.NativeRank = RANK_NORMAL;

        ctx.EffectiveRank = ctx.NativeRank;
        ctx.RankSource = "Native";

        // 2. Check CustomCreatures (full stat override)
        auto itCreature = CustomCreatures.find(masterEntry);
        if (itCreature == CustomCreatures.end() && templateEntry != masterEntry)
            itCreature = CustomCreatures.find(templateEntry);

        if (itCreature != CustomCreatures.end())
        {
            ctx.Mults.HP         = MultGeneral * MultHP     * itCreature->second.Stats.HP;
            ctx.Mults.Mana       = MultGeneral              * itCreature->second.Stats.Mana;
            ctx.Mults.Damage     = MultGeneral * MultDamage * itCreature->second.Stats.Damage;
            ctx.Mults.Spell      = MultGeneral * MultSpell  * itCreature->second.Stats.Spell;
            ctx.Mults.Armor      = MultGeneral              * itCreature->second.Stats.Armor;
            ctx.Mults.Resistance = MultGeneral              * itCreature->second.Stats.Resistance;
            ctx.Mults.Gold       = MultGeneral              * itCreature->second.Stats.Gold;
            ctx.Mults.DoT        = MultGeneral * MultSpell  * itCreature->second.Stats.DoT;
            ctx.Mults.Heal       = MultGeneral * MultSpell  * itCreature->second.Stats.Heal;
            ctx.Rank = { 0, { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f } };
            ctx.RankSource = "CustomCreatures";
            return ctx;
        }

        // 3. Apply explicit per-creature rank overrides (GM per-GUID > ForceCreatureRanks > ForceBossCreatures)
        bool hasExplicitRankOverride = false;

        if (hasDynRankOverride && !isTrigger)
        {
            ctx.EffectiveRank = dynRankOverride;
            ctx.RankSource = "GM Override (.gscaling setrank)";
            hasExplicitRankOverride = true;
        }
        else
        {
            auto itForceRank = ForceCreatureRanks.find(masterEntry);
            if (itForceRank == ForceCreatureRanks.end() && templateEntry != masterEntry)
                itForceRank = ForceCreatureRanks.find(templateEntry);

            if (itForceRank != ForceCreatureRanks.end())
            {
                ctx.EffectiveRank = itForceRank->second;
                ctx.RankSource = "ForceCreatureRanks";
                hasExplicitRankOverride = true;
            }
            else if (ForceBossCreatures.count(masterEntry) > 0 || ForceBossCreatures.count(templateEntry) > 0)
            {
                if (ctx.EffectiveRank != RANK_TRIGGER && ctx.EffectiveRank != RANK_BOSS)
                {
                    ctx.EffectiveRank = RANK_RARE_ELITE;
                    ctx.RankSource = "ForceBossCreatures";
                }
                hasExplicitRankOverride = true;
            }
        }

        // 4. Apply Dynamic Overworld Rank Promotion (improvised overworld dungeon/raid mode)
        if (!hasExplicitRankOverride &&
            ctx.EffectiveRank != RANK_TRIGGER &&
            !IsTriggerOrUtilityNPC(creature, cInfo) &&
            (DynamicRankAffectCityNPCs || !IsFriendlyOrCityNPC(creature, cInfo)) &&
            !creature->IsCritter() &&
            !IsPlayerOwnedOrControlled(creature))
        {
            bool allowedInCurrentMap = (!ctx.IsDungeon && !ctx.IsRaid && !ctx.IsBattleground) ||
                (ctx.IsDungeon && DynamicRankAffectDungeons) ||
                (ctx.IsRaid && DynamicRankAffectRaids) ||
                (ctx.IsBattleground && DynamicRankAffectBattlegroundsAndArena);

            if (allowedInCurrentMap)
            {
                bool promoteTrash = DynamicRankEnable && DynamicRankPromoteNormalToElite;
                bool promoteElite = DynamicRankEnable && DynamicRankPromoteEliteToBoss;
                bool matchedAreaZone = false;

                for (DynamicRankZone const& zone : DynamicRankZones)
                {
                    if (zone.MapId == mapId && creature->GetExactDist2d(zone.X, zone.Y) <= zone.Radius)
                    {
                        if (zone.PromoteNormalToElite)
                        {
                            promoteTrash = true;
                            matchedAreaZone = true;
                        }
                        if (zone.PromoteEliteToBoss)
                        {
                            promoteElite = true;
                            matchedAreaZone = true;
                        }
                    }
                }

                // Evaluate single-step promotion based on native/effective rank (no downgrade, no chaining)
                uint8 beforeRank = ctx.EffectiveRank;
                if (beforeRank == RANK_NORMAL)
                {
                    if (promoteTrash)
                        ctx.EffectiveRank = RANK_ELITE;
                }
                else if (beforeRank == RANK_RARE)
                {
                    if (promoteTrash)
                        ctx.EffectiveRank = RANK_RARE_ELITE;
                }
                else if (beforeRank == RANK_ELITE || beforeRank == RANK_RARE_ELITE)
                {
                    if (promoteElite)
                        ctx.EffectiveRank = RANK_BOSS;
                }

                if (ctx.EffectiveRank != beforeRank)
                {
                    ctx.RankSource = matchedAreaZone ? "Dynamic Area Promote" : "Overworld Global Promote";
                }
            }
        }

        // 5. Resolve map multipliers (Instance vs Overworld/Battleground)
        if (!ctx.IsBattleground)
        {
            uint64 key = (static_cast<uint64>(mapId) << 32) | static_cast<uint64>(difficulty);
            auto itMap = CustomInstanceMaps.find(key);

            if (itMap == CustomInstanceMaps.end()) {
                key = (static_cast<uint64>(mapId) << 32) | 0ULL;
                itMap = CustomInstanceMaps.find(key);
            }

            if (itMap == CustomInstanceMaps.end()) {
                key = (static_cast<uint64>(mapId) << 32) | 1ULL;
                itMap = CustomInstanceMaps.find(key);
            }

            if (itMap != CustomInstanceMaps.end())
            {
                ctx.IsRaid = map->IsRaid() && (mapId != 229);
                ctx.IsDungeon = !ctx.IsRaid;

                switch (ctx.EffectiveRank)
                {
                    case RANK_TRIGGER:    ctx.Rank = itMap->second.Trigger;      break;
                    case RANK_BOSS:       ctx.Rank = itMap->second.BossSkull;    break;
                    case RANK_RARE_ELITE: ctx.Rank = itMap->second.BossNonSkull; break;
                    case RANK_ELITE:      ctx.Rank = itMap->second.Commander;    break;
                    default:              ctx.Rank = itMap->second.Trash;        break;
                }

                ctx.Mults.HP         = MultGeneral * MultHP     * ctx.Rank.Stats.HP;
                ctx.Mults.Mana       = MultGeneral              * ctx.Rank.Stats.Mana;
                ctx.Mults.Damage     = MultGeneral * MultDamage * ctx.Rank.Stats.Damage;
                ctx.Mults.Spell      = MultGeneral * MultSpell  * ctx.Rank.Stats.Spell;
                ctx.Mults.Armor      = ctx.Rank.Stats.Armor;
                ctx.Mults.Resistance = ctx.Rank.Stats.Resistance;
                ctx.Mults.Gold       = MultGeneral              * ctx.Rank.Stats.Gold;
                ctx.Mults.DoT        = MultGeneral * MultSpell  * ctx.Rank.Stats.DoT;
                ctx.Mults.Heal       = MultGeneral * MultSpell  * ctx.Rank.Stats.Heal;

                return ctx;
            }
        }

        ctx.IsDungeon = false;
        ctx.IsRaid = false;

        uint8 owRankIdx = ctx.EffectiveRank <= RANK_TRIGGER ? ctx.EffectiveRank : RANK_NORMAL;
        ctx.Rank = OverworldRanks[owRankIdx];

        ctx.Mults.HP         = MultGeneral * MultOverworld * MultHP     * ExpansionMult[ctx.Expansion].HP         * ctx.Rank.Stats.HP;
        ctx.Mults.Mana       = MultGeneral * MultOverworld              * ExpansionMult[ctx.Expansion].Mana       * ctx.Rank.Stats.Mana;
        ctx.Mults.Damage     = MultGeneral * MultOverworld * MultDamage * ExpansionMult[ctx.Expansion].Damage     * ctx.Rank.Stats.Damage;
        ctx.Mults.Spell      = MultGeneral * MultOverworld * MultSpell  * ExpansionMult[ctx.Expansion].Spell      * ctx.Rank.Stats.Spell;
        ctx.Mults.Armor      = ExpansionMult[ctx.Expansion].Armor * ctx.Rank.Stats.Armor;
        ctx.Mults.Resistance = ExpansionMult[ctx.Expansion].Resistance * ctx.Rank.Stats.Resistance;
        ctx.Mults.Gold       = MultGeneral * MultOverworld              * ExpansionMult[ctx.Expansion].Gold       * ctx.Rank.Stats.Gold;
        ctx.Mults.DoT        = MultGeneral * MultOverworld * MultSpell  * ExpansionMult[ctx.Expansion].DoT        * ctx.Rank.Stats.DoT;
        ctx.Mults.Heal       = MultGeneral * MultOverworld * MultSpell  * ExpansionMult[ctx.Expansion].Heal       * ctx.Rank.Stats.Heal;

        return ctx;
    }

    //==============================================================================================
    // Companion Addon Sync (CHAT_MSG_ADDON, prefix "GSC", zero packets sent to Playerbots)
    //==============================================================================================

    bool IsAddonSubscriber(Player const* player)
    {
        if (!player)
            return false;
        std::lock_guard<std::mutex> lock(AddonMutex);
        return AddonSubscribers.count(player->GetGUID().GetRawValue()) > 0;
    }

    void SendAddonPacket(Player* player, std::string const& payload)
    {
        if (!player || !player->IsInWorld() || !player->GetSession() || IsLikelyBotPlayer(player))
            return;

        std::string fullMsg = std::string(ADDON_PREFIX) + "\t" + payload;
        WorldPacket data(SMSG_MESSAGECHAT, 32 + fullMsg.size());
        data << uint8(CHAT_MSG_WHISPER);
        data << int32(LANG_ADDON);
        data << player->GetGUID();
        data << uint32(0);
        data << player->GetGUID();
        data << uint32(fullMsg.size() + 1);
        data << fullMsg;
        data << uint8(0);
        player->SendDirectMessage(&data);
    }

    void SendAddonStateSync(Player* player)
    {
        if (!player || !IsAddonSubscriber(player))
            return;

        EnsureConfigLoaded();

        bool syncOn = true;
        bool enable = true, affDun = true, affRaid = true, affBG = false;
        uint32 owLvl = 80, dunLvl = 80, raidLvl = 80;
        float multGen = 1.0f, multOW = 1.0f, elemM = 0.38f, elemW = 0.38f;
        bool qXpOn = false, qXpMaxG = true, qXpVis = true, goldOn = true, visRank = true;
        float qXpMult = 1.0f, qXpGMult = 1.0f, goldMaxR = 20.0f;

        bool fpOn = false, fpOW = true, fpDun = true, fpRaid = false, fpOnly = false, fpFb = true;
        float fpRad = 200.0f;
        bool ilOn = false, ilDun = true, ilRaid = true, ilPrio = true;

        bool dynOn = false, dynT = false, dynE = false, dynC = false, dynD = false, dynR = false, dynB = false;
        float dynDefRad = 150.0f;
        std::vector<DynamicRankZone> zonesCopy;

        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            syncOn    = AddonSync;
            enable    = Enable;
            affDun    = AffectDungeons;
            affRaid   = AffectRaids;
            affBG     = AffectBattlegroundsAndArena;
            owLvl     = BaseLevel;
            dunLvl    = DungeonBaseLevel;
            raidLvl   = RaidBaseLevel;
            multGen   = MultGeneral;
            multOW    = MultOverworld;
            elemM     = ElementalMeleeMult;
            elemW     = ElementalWeaponSpellMult;
            qXpOn     = QuestXPEnable;
            qXpMult   = QuestXPMult;
            qXpMaxG   = QuestXPAffectMaxLevel;
            qXpGMult  = QuestXPMaxLevelGoldMult;
            qXpVis    = QuestXPVisualLevelEnable;
            goldOn    = GoldEnable;
            goldMaxR  = GoldMaxRatio;
            visRank   = VisualRankUpdateEnable;

            fpOn      = FollowPlayerEnable;
            fpOW      = FollowPlayerAffectOverworld;
            fpDun     = FollowPlayerAffectDungeons;
            fpRaid    = FollowPlayerAffectRaids;
            fpOnly    = FollowPlayerOnlyAroundPlayer;
            fpRad     = FollowPlayerRadius;
            fpFb      = FollowPlayerOfflineFallback;

            ilOn      = FollowInstanceLeaderEnable;
            ilDun     = FollowInstanceLeaderAffectDungeons;
            ilRaid    = FollowInstanceLeaderAffectRaids;
            ilPrio    = FollowInstanceLeaderPriorityOverNamed;

            dynOn     = DynamicRankEnable;
            dynT      = DynamicRankPromoteNormalToElite;
            dynE      = DynamicRankPromoteEliteToBoss;
            dynC      = DynamicRankAffectCityNPCs;
            dynD      = DynamicRankAffectDungeons;
            dynR      = DynamicRankAffectRaids;
            dynB      = DynamicRankAffectBattlegroundsAndArena;
            dynDefRad = DynamicRankDefaultRadius;
            zonesCopy = DynamicRankZones;
        }

        if (!syncOn)
            return;

        uint32 fpLvl = FollowPlayerActiveLevel.load(std::memory_order_acquire);
        bool fpManual = FollowPlayerManualOverride.load(std::memory_order_acquire);
        std::string fpName = GetTrackedPlayerName();
        bool isAdmin = player->GetSession() && player->GetSession()->GetSecurity() >= SEC_ADMINISTRATOR;

        {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2)
                << "STATE|" << (enable ? 1 : 0) << "|" << (affDun ? 1 : 0) << "|" << (affRaid ? 1 : 0) << "|" << (affBG ? 1 : 0)
                << "|" << owLvl << "|" << dunLvl << "|" << raidLvl
                << "|" << multGen << "|" << multOW << "|" << elemM << "|" << elemW
                << "|" << (qXpOn ? 1 : 0) << "|" << qXpMult << "|" << (qXpMaxG ? 1 : 0) << "|" << qXpGMult << "|" << (qXpVis ? 1 : 0)
                << "|" << (goldOn ? 1 : 0) << "|" << std::setprecision(1) << goldMaxR
                << "|" << (visRank ? 1 : 0) << "|" << (isAdmin ? 1 : 0);
            SendAddonPacket(player, oss.str());
        }

        {
            float mHP, mDmg, mSp;
            StatMults expM[3];
            StatExponents expE[3];
            {
                std::shared_lock<std::shared_mutex> cfgLock(ConfigRWLock);
                mHP = MultHP; mDmg = MultDamage; mSp = MultSpell;
                for (int i = 0; i < 3; ++i) { expM[i] = ExpansionMult[i]; expE[i] = ExpansionExponents[i]; }
            }
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2)
                << "STATEX|" << mHP << "|" << mDmg << "|" << mSp
                << "|" << expM[0].HP << "|" << expM[0].Damage << "|" << expM[0].Spell
                << "|" << expM[1].HP << "|" << expM[1].Damage << "|" << expM[1].Spell
                << "|" << expM[2].HP << "|" << expM[2].Damage << "|" << expM[2].Spell
                << "|" << expE[0].Spell << "|" << expE[1].Spell << "|" << expE[2].Spell;
            SendAddonPacket(player, oss.str());
        }

        {
            std::ostringstream oss;
            oss << "FOLLOW|" << (fpOn ? 1 : 0) << "|" << (fpOW ? 1 : 0) << "|" << (fpDun ? 1 : 0) << "|" << (fpRaid ? 1 : 0)
                << "|" << (fpOnly ? 1 : 0) << "|" << static_cast<uint32>(fpRad) << "|" << (fpFb ? 1 : 0)
                << "|" << (fpManual ? 1 : 0) << "|" << fpLvl << "|" << fpName
                << "|" << (ilOn ? 1 : 0) << "|" << (ilDun ? 1 : 0) << "|" << (ilRaid ? 1 : 0) << "|" << (ilPrio ? 1 : 0);
            SendAddonPacket(player, oss.str());
        }

        {
            std::ostringstream oss;
            oss << "PROMOTE|" << (dynOn ? 1 : 0) << "|" << (dynT ? 1 : 0) << "|" << (dynE ? 1 : 0) << "|" << (dynC ? 1 : 0)
                << "|" << (dynD ? 1 : 0) << "|" << (dynR ? 1 : 0) << "|" << (dynB ? 1 : 0)
                << "|" << static_cast<uint32>(dynDefRad) << "|" << zonesCopy.size();
            SendAddonPacket(player, oss.str());
        }

        SendAddonPacket(player, "ZONES|CLEAR");
        size_t maxSend = std::min<size_t>(zonesCopy.size(), 12u);
        for (size_t i = 0; i < maxSend; ++i)
        {
            DynamicRankZone const& z = zonesCopy[i];
            std::ostringstream oss;
            oss << "ZONE|" << (i + 1) << "|" << z.MapId << "|" << static_cast<int32>(z.X) << "|" << static_cast<int32>(z.Y)
                << "|" << static_cast<uint32>(z.Radius) << "|" << (z.PromoteNormalToElite ? 1 : 0) << "|" << (z.PromoteEliteToBoss ? 1 : 0);
            SendAddonPacket(player, oss.str());
        }
    }

    void SendAddonEnvSync(Player* player)
    {
        if (!player || !IsAddonSubscriber(player))
            return;

        Map const* map = player->FindMap();
        if (!map)
            return;

        EnsureConfigLoaded();

        bool isDun = false, isRaid = false, isBG = false;
        GetMapEnv(map, isDun, isRaid, isBG);
        uint32 mapId = map->GetId();
        uint32 diff = static_cast<uint32>(map->GetSpawnMode());
        uint8 envType = isBG ? 3 : (isRaid ? 2 : (isDun ? 1 : 0));

        bool syncOn = true, enable = true, isExcl = false, isActiveHere = true;
        uint32 effBaseLvl = 80;
        bool fpApply = false, fpFb = true, ilApply = false, ilPrio = true;
        bool sizeOW = true, sizeMap = true, sizeFriendly = false;

        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            syncOn       = AddonSync;
            enable       = Enable;
            isExcl       = (ExcludedMaps.count(mapId) > 0);
            isActiveHere = enable && !isExcl &&
                           (!isDun || AffectDungeons) &&
                           (!isRaid || AffectRaids) &&
                           (!isBG || AffectBattlegroundsAndArena);
            effBaseLvl   = isRaid ? RaidBaseLevel : (isDun ? DungeonBaseLevel : BaseLevel);
            fpApply      = FollowPlayerEnable && (
                               (isRaid && FollowPlayerAffectRaids) ||
                               (isDun && FollowPlayerAffectDungeons) ||
                               (!isDun && !isRaid && !isBG && FollowPlayerAffectOverworld));
            fpFb         = FollowPlayerOfflineFallback;
            ilApply      = FollowInstanceLeaderEnable && ((isRaid && FollowInstanceLeaderAffectRaids) || (isDun && FollowInstanceLeaderAffectDungeons));
            ilPrio       = FollowInstanceLeaderPriorityOverNamed;
            sizeOW       = SizeOverrideOverworldEnable;
            sizeMap      = SizeOverrideMapsEnable;
            sizeFriendly = SizeOverrideAffectFriendlyNPCs;
        }

        if (!syncOn)
            return;

        uint32 instLeaderLvl = 0;
        std::string instLeaderName;
        bool hasLeader = (isDun || isRaid) && ResolveInstanceLeaderLevel(map, instLeaderLvl, instLeaderName, false);

        uint32 namedLvl = FollowPlayerActiveLevel.load(std::memory_order_acquire);
        bool hasNamed = fpApply && (namedLvl > 0) && (FollowPlayerTrackedGuid.load(std::memory_order_acquire) != 0);

        std::string lvlSource = isActiveHere ? "Fixed" : "Disabled";
        if (isActiveHere && (ilApply || fpApply))
        {
            if (ilApply && ilPrio && hasLeader && instLeaderLvl > 0)
            {
                effBaseLvl = instLeaderLvl;
                lvlSource  = "Leader";
            }
            else if (hasNamed)
            {
                effBaseLvl = namedLvl;
                lvlSource  = "Follow";
            }
            else if (ilApply && hasLeader && instLeaderLvl > 0)
            {
                effBaseLvl = instLeaderLvl;
                lvlSource  = "Leader";
            }
            else if (fpApply && !fpFb)
            {
                isActiveHere = false;
                lvlSource    = "Paused";
            }
        }

        std::ostringstream oss;
        oss << "ENV|" << mapId << "|" << diff << "|" << static_cast<uint32>(envType)
            << "|" << (isExcl ? 1 : 0) << "|" << (isActiveHere ? 1 : 0)
            << "|" << effBaseLvl << "|" << lvlSource
            << "|" << instLeaderName << "|" << instLeaderLvl
            << "|" << (sizeOW ? 1 : 0) << "|" << (sizeMap ? 1 : 0) << "|" << (sizeFriendly ? 1 : 0);
        SendAddonPacket(player, oss.str());

        uint32 owContId = (mapId == 0u || mapId == 1u || mapId == 530u || mapId == 571u) ? mapId : 0u;
        OverworldSizeData owSz{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
        MapSizeData mapSz{ 1.0f, 1.0f };
        RankData owR[4];
        bool hasInstR = false;
        InstanceRankData instR{};
        {
            std::shared_lock<std::shared_mutex> cfgLock(ConfigRWLock);
            auto itOw = SizeOverrideOverworld.find(owContId);
            if (itOw != SizeOverrideOverworld.end()) owSz = itOw->second;
            auto itMp = SizeOverrideMaps.find(mapId);
            if (itMp != SizeOverrideMaps.end()) mapSz = itMp->second;
            for (int i = 0; i < 4; ++i) owR[i] = OverworldRanks[i];
            if (isDun || isRaid)
            {
                uint64 k = (static_cast<uint64>(mapId) << 32) | static_cast<uint64>(diff);
                auto itI = CustomInstanceMaps.find(k);
                if (itI == CustomInstanceMaps.end()) itI = CustomInstanceMaps.find((static_cast<uint64>(mapId) << 32) | 0ULL);
                if (itI == CustomInstanceMaps.end()) itI = CustomInstanceMaps.find((static_cast<uint64>(mapId) << 32) | 1ULL);
                if (itI != CustomInstanceMaps.end()) { hasInstR = true; instR = itI->second; }
            }
        }
        {
            std::ostringstream ossS;
            ossS << std::fixed << std::setprecision(2)
                 << "SIZES|" << owContId
                 << "|" << owSz.TrashScale << "|" << owSz.EliteScale << "|" << owSz.RareEliteScale
                 << "|" << owSz.RareScale << "|" << owSz.SkullBossScale
                 << "|" << mapSz.TrashScale << "|" << mapSz.BossScale;
            SendAddonPacket(player, ossS.str());
        }
        {
            std::ostringstream ossO;
            ossO << std::fixed << std::setprecision(2) << "OWRANKS"
                 << "|" << owR[0].Stats.HP << "|" << owR[0].Stats.Damage << "|" << owR[0].Stats.Spell
                 << "|" << owR[1].Stats.HP << "|" << owR[1].Stats.Damage << "|" << owR[1].Stats.Spell
                 << "|" << owR[2].Stats.HP << "|" << owR[2].Stats.Damage << "|" << owR[2].Stats.Spell
                 << "|" << owR[3].Stats.HP << "|" << owR[3].Stats.Damage << "|" << owR[3].Stats.Spell;
            SendAddonPacket(player, ossO.str());
        }
        {
            std::ostringstream ossI;
            ossI << std::fixed << std::setprecision(2) << "INSTRANKS|" << (hasInstR ? 1 : 0)
                 << "|" << instR.Trash.Stats.HP << "|" << instR.Trash.Stats.Damage << "|" << instR.Trash.Stats.Spell
                 << "|" << instR.Commander.Stats.HP << "|" << instR.Commander.Stats.Damage << "|" << instR.Commander.Stats.Spell
                 << "|" << instR.BossNonSkull.Stats.HP << "|" << instR.BossNonSkull.Stats.Damage << "|" << instR.BossNonSkull.Stats.Spell
                 << "|" << instR.BossSkull.Stats.HP << "|" << instR.BossSkull.Stats.Damage << "|" << instR.BossSkull.Stats.Spell;
            SendAddonPacket(player, ossI.str());
        }
    }

    void SendAddonTargetSync(Player* player, Creature* creature)
    {
        if (!player || !IsAddonSubscriber(player))
            return;

        bool syncOn = true;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            syncOn = AddonSync;
        }
        if (!syncOn)
            return;

        if (!creature || !creature->IsInWorld() || !creature->FindMap())
        {
            SendAddonPacket(player, "TARGET|NONE");
            return;
        }

        CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
        if (!cInfo)
        {
            SendAddonPacket(player, "TARGET|NONE");
            return;
        }

        EnsureConfigLoaded();

        uint64 guid = creature->GetGUID().GetRawValue();
        uint32 masterEntry = creature->GetEntry();
        uint32 mapId = creature->FindMap()->GetId();

        uint8 dynRankOverride = RANK_NORMAL;
        bool hasDynRankOverride = TryGetDynamicCreatureRank(guid, dynRankOverride);

        CreatureScaleContext ctx;
        bool isCustom = false;
        bool isExcluded = false;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            ctx = GetCreatureScaleContext(creature, cInfo, hasDynRankOverride, dynRankOverride);
            isCustom = (CustomCreatures.find(masterEntry) != CustomCreatures.end()) ||
                       (CustomCreatures.find(cInfo->Entry) != CustomCreatures.end());
            isExcluded = (ExcludedCreatures.count(masterEntry) > 0) ||
                         (ExcludedCreatures.count(cInfo->Entry) > 0) ||
                         (ExcludedMaps.count(mapId) > 0);
        }

        uint8 envType = ctx.IsBattleground ? 3 : (ctx.IsRaid ? 2 : (ctx.IsDungeon ? 1 : 0));
        bool isElemMelee = (cInfo->dmgschool != SPELL_SCHOOL_NORMAL);

        uint32 nativeLvl = std::max<uint32>(1u, cInfo->maxlevel > 0 ? cInfo->maxlevel : cInfo->minlevel);
        float intHp = 1.0f, intDmg = 1.0f, intSpell = 1.0f, intDoT = 1.0f, intHeal = 1.0f, intCoreSp = 1.0f, effGold = 1.0f;
        {
            std::shared_lock<std::shared_mutex> lock(CacheMutex);
            auto itCache = creatureBaseStatsCache.find(guid);
            if (itCache != creatureBaseStatsCache.end() && itCache->second.AppliedRevision != 0)
            {
                nativeLvl = itCache->second.EffectiveNativeLevel;
                intHp     = itCache->second.IntrinsicHpScale;
                intDmg    = itCache->second.IntrinsicDmgScale;
                intSpell  = itCache->second.IntrinsicSpellScale;
                intDoT    = itCache->second.IntrinsicDoTScale;
                intHeal   = itCache->second.IntrinsicHealScale;
                intCoreSp = itCache->second.IntrinsicCoreSpellScale;
                effGold   = itCache->second.EffectiveGoldMult;
            }
        }

        std::string safeName = creature->GetName();
        for (char& ch : safeName)
            if (ch == '|' || ch == '\t' || ch == '\r' || ch == '\n')
                ch = ' ';
        if (safeName.size() > 48u)
            safeName.resize(48u);

        {
            std::ostringstream oss;
            oss << "TGT1|" << guid << "|" << masterEntry << "|" << cInfo->Entry
                << "|" << static_cast<uint32>(envType) << "|" << (isCustom ? 1 : 0)
                << "|" << (isElemMelee ? 1 : 0) << "|" << (isExcluded ? 1 : 0)
                << "|" << static_cast<uint32>(ctx.NativeRank) << "|" << static_cast<uint32>(ctx.EffectiveRank)
                << "|" << nativeLvl << "|" << static_cast<uint32>(creature->GetLevel())
                << "|" << ctx.Rank.LevelBonus << "|" << ctx.RankSource << "|" << safeName;
            SendAddonPacket(player, oss.str());
        }

        {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2)
                << "TGT2|" << ctx.Mults.HP << "|" << ctx.Mults.Damage << "|" << ctx.Mults.Spell
                << "|" << ctx.Mults.DoT << "|" << ctx.Mults.Armor
                << "|" << intHp << "|" << intDmg << "|" << intSpell << "|" << intDoT
                << "|" << intHeal << "|" << intCoreSp
                << "|" << effGold << "|" << ctx.Mults.Gold
                << "|" << creature->GetFloatValue(OBJECT_FIELD_SCALE_X)
                << "|" << creature->GetMaxHealth() << "|" << static_cast<uint32>(creature->GetArmor())
                << "|" << creature->GetUInt32Value(UNIT_FIELD_ATTACK_POWER);
            SendAddonPacket(player, oss.str());
        }

        bool isForceBoss = false, hasSzOv = false;
        float szOvVal = 1.0f;
        uint32 custBaseLvl = 0u;
        {
            std::shared_lock<std::shared_mutex> cfgLock(ConfigRWLock);
            isForceBoss = (ForceBossCreatures.count(masterEntry) > 0 || ForceBossCreatures.count(cInfo->Entry) > 0);
            auto itSz = SizeOverrideCreatures.find(masterEntry);
            if (itSz == SizeOverrideCreatures.end() && cInfo->Entry != masterEntry) itSz = SizeOverrideCreatures.find(cInfo->Entry);
            if (itSz != SizeOverrideCreatures.end()) { hasSzOv = true; szOvVal = itSz->second; }
            auto itC = CustomCreatures.find(masterEntry);
            if (itC == CustomCreatures.end() && cInfo->Entry != masterEntry) itC = CustomCreatures.find(cInfo->Entry);
            if (itC != CustomCreatures.end()) custBaseLvl = itC->second.BaseLevel;
        }
        {
            std::ostringstream oss3;
            oss3 << std::fixed << std::setprecision(2)
                 << "TGT3|" << (isForceBoss ? 1 : 0) << "|" << (hasSzOv ? 1 : 0)
                 << "|" << szOvVal << "|" << custBaseLvl;
            SendAddonPacket(player, oss3.str());
        }
    }

    void SendAddonQuestGoldToast(Player* player, uint32 questId, uint32 bonusCopper)
    {
        if (!player || bonusCopper == 0 || !IsAddonSubscriber(player))
            return;

        bool syncOn = true;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            syncOn = Enable && AddonSync;
        }
        if (!syncOn)
            return;

        std::ostringstream oss;
        oss << "QGOLD|" << questId << "|" << bonusCopper;
        SendAddonPacket(player, oss.str());
    }

    void RegisterAddonSubscriber(Player* player, Creature* selectedCreature, bool targetOnly)
    {
        if (!player || IsLikelyBotPlayer(player))
            return;

        {
            std::lock_guard<std::mutex> lock(AddonMutex);
            AddonSubscribers[player->GetGUID().GetRawValue()] = player->GetGUID();
        }

        if (targetOnly)
        {
            SendAddonTargetSync(player, selectedCreature);
            return;
        }

        SendAddonStateSync(player);
        SendAddonEnvSync(player);
        if (selectedCreature)
            SendAddonTargetSync(player, selectedCreature);
    }

    void BroadcastAddonStateToAll()
    {
        std::vector<ObjectGuid> subs;
        {
            std::lock_guard<std::mutex> lock(AddonMutex);
            if (AddonSubscribers.empty())
                return;
            subs.reserve(AddonSubscribers.size());
            for (auto const& kv : AddonSubscribers)
                subs.push_back(kv.second);
        }

        for (ObjectGuid const& guid : subs)
        {
            if (Player* p = ObjectAccessor::FindPlayer(guid))
            {
                if (p->IsInWorld())
                {
                    SendAddonStateSync(p);
                    SendAddonEnvSync(p);
                }
            }
        }
    }

    bool ApplyScalingToCreature(Creature* creature, bool damageOnly, bool forceVisualSync)
    {
        if (!creature || !creature->IsInWorld() || !creature->IsAlive() || creature->isDead())
            return false;

        Map* map = creature->FindMap();
        if (!map)
            return false;

        CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
        if (!cInfo || creature->IsCritter())
            return false;

        if (IsPlayerOwnedOrControlled(creature))
            return false;

        EnsureConfigLoaded();

        uint64 creatureGuid = creature->GetGUID().GetRawValue();
        uint32 masterEntry = creature->GetEntry();
        uint32 mapId = map->GetId();
        uint64 currentRevision = ScalingRevision.load(std::memory_order_acquire);

        // Step 1: Read dynamic per-GUID rank override (short lock, released immediately)
        uint8 dynRankOverride = RANK_NORMAL;
        bool hasDynRankOverride = TryGetDynamicCreatureRank(creatureGuid, dynRankOverride);

        // Step 2: Snapshot FollowPlayer live atomics
        uint64 trackedFollowGuid = FollowPlayerTrackedGuid.load(std::memory_order_acquire);
        uint32 activeFollowLevel = FollowPlayerActiveLevel.load(std::memory_order_acquire);

        // Step 3: Snapshot all config values & compute scale context (short lock, released before any CacheMutex or creature setter)
        CreatureScaleContext ctx;
        bool isExcluded = false;
        bool isEligible = false;
        bool visualRankUpdateEnable = true;
        uint32 baseLevel = 80;
        float elementalMeleeMult = 0.38f;
        float scaleMult = 1.0f;
        float goldMaxRatio = 20.0f;

        bool followNamedApplyHere = false;
        bool followOnlyAround = false;
        float followRadius = 200.0f;
        bool followOfflineFallback = true;

        bool followInstLeaderApplyHere = false;
        bool followInstLeaderPriority = true;

        bool hasCustomBaseLevel = false;
        bool skipSizeOverride = IsExternalCustomSummon(creature);

        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);

            if (ExcludedCreatures.count(masterEntry) || ExcludedCreatures.count(cInfo->Entry) || ExcludedMaps.count(mapId))
            {
                isExcluded = true;
            }
            else
            {
                ctx = GetCreatureScaleContext(creature, cInfo, hasDynRankOverride, dynRankOverride);

                isEligible = Enable;
                if (ctx.IsDungeon && !AffectDungeons) isEligible = false;
                if (ctx.IsRaid && !AffectRaids) isEligible = false;
                if (ctx.IsBattleground && !AffectBattlegroundsAndArena) isEligible = false;
                visualRankUpdateEnable = VisualRankUpdateEnable;
                elementalMeleeMult = ElementalMeleeMult;
                goldMaxRatio = GoldMaxRatio;

                baseLevel = ctx.IsRaid ? RaidBaseLevel : (ctx.IsDungeon ? DungeonBaseLevel : BaseLevel);

                followNamedApplyHere = FollowPlayerEnable && (
                    (ctx.IsRaid && FollowPlayerAffectRaids) ||
                    (ctx.IsDungeon && FollowPlayerAffectDungeons) ||
                    (!ctx.IsDungeon && !ctx.IsRaid && !ctx.IsBattleground && FollowPlayerAffectOverworld));
                followOnlyAround = FollowPlayerOnlyAroundPlayer;
                followRadius = FollowPlayerRadius;
                followOfflineFallback = FollowPlayerOfflineFallback;

                followInstLeaderApplyHere = FollowInstanceLeaderEnable && (
                    (ctx.IsRaid && FollowInstanceLeaderAffectRaids) ||
                    (ctx.IsDungeon && FollowInstanceLeaderAffectDungeons));
                followInstLeaderPriority = FollowInstanceLeaderPriorityOverNamed;

                auto itCustom = CustomCreatures.find(masterEntry);
                if (itCustom == CustomCreatures.end() && cInfo->Entry != masterEntry)
                    itCustom = CustomCreatures.find(cInfo->Entry);

                if (itCustom != CustomCreatures.end() && itCustom->second.BaseLevel > 0)
                {
                    baseLevel = itCustom->second.BaseLevel;
                    hasCustomBaseLevel = true;
                }

                bool isTrigger = (ctx.EffectiveRank == RANK_TRIGGER) || creature->IsTrigger() || ((cInfo->flags_extra & 0x00000080) != 0);
                if (isEligible && !damageOnly && !isTrigger && !skipSizeOverride)
                {
                    auto itSizeCreature = SizeOverrideCreatures.find(masterEntry);
                    if (itSizeCreature == SizeOverrideCreatures.end() && cInfo->Entry != masterEntry)
                        itSizeCreature = SizeOverrideCreatures.find(cInfo->Entry);

                    if (itSizeCreature != SizeOverrideCreatures.end())
                    {
                        scaleMult = itSizeCreature->second;
                    }
                    else if (SizeOverrideAffectFriendlyNPCs || !IsFriendlyOrCityNPC(creature, cInfo))
                    {
                        if (ctx.IsDungeon || ctx.IsRaid)
                        {
                            if (SizeOverrideMapsEnable)
                            {
                                auto itSizeMap = SizeOverrideMaps.find(mapId);
                                if (itSizeMap != SizeOverrideMaps.end())
                                {
                                    bool isAnyBoss = (ctx.EffectiveRank == RANK_RARE_ELITE || ctx.EffectiveRank == RANK_BOSS);
                                    scaleMult = isAnyBoss ? itSizeMap->second.BossScale : itSizeMap->second.TrashScale;
                                }
                            }
                        }
                        else
                        {
                            if (SizeOverrideOverworldEnable)
                            {
                                auto itSizeOW = SizeOverrideOverworld.find(mapId);
                                if (itSizeOW != SizeOverrideOverworld.end())
                                {
                                    switch (ctx.EffectiveRank)
                                    {
                                        case RANK_BOSS:       scaleMult = itSizeOW->second.SkullBossScale; break;
                                        case RANK_RARE:       scaleMult = itSizeOW->second.RareScale;      break;
                                        case RANK_RARE_ELITE: scaleMult = itSizeOW->second.RareEliteScale; break;
                                        case RANK_ELITE:      scaleMult = itSizeOW->second.EliteScale;     break;
                                        default:              scaleMult = itSizeOW->second.TrashScale;     break;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        // ConfigRWLock is now completely released!

        if (isExcluded)
            return false;

        // Apply FollowInstanceLeader (Dungeons/Raids) and/or FollowPlayer (Named player + optional Overworld proximity)
        if (isEligible && (followInstLeaderApplyHere || followNamedApplyHere))
        {
            auto tryApplyInstanceLeader = [&]() -> bool
            {
                if (!followInstLeaderApplyHere)
                    return false;

                uint32 leaderLevel = 0;
                std::string leaderName;
                if (ResolveInstanceLeaderLevel(map, leaderLevel, leaderName, true) && leaderLevel > 0)
                {
                    if (!hasCustomBaseLevel)
                        baseLevel = leaderLevel;
                    return true;
                }
                return false;
            };

            auto tryApplyNamedPlayer = [&]() -> bool
            {
                if (!followNamedApplyHere)
                    return false;

                if (activeFollowLevel > 0 && trackedFollowGuid != 0)
                {
                    if (!hasCustomBaseLevel)
                        baseLevel = activeFollowLevel;

                    if (!ctx.IsDungeon && !ctx.IsRaid && !ctx.IsBattleground && followOnlyAround)
                    {
                        bool wasScaled = false;
                        {
                            std::shared_lock<std::shared_mutex> lock(CacheMutex);
                            wasScaled = (scaledCreatures.count(creatureGuid) > 0);
                        }

                        // Add +50 yd hysteresis buffer for already-scaled mobs and never drop scaling mid-combat
                        float checkRadius = wasScaled ? (followRadius + 50.0f) : followRadius;
                        if (!creature->IsInCombat() && !IsCreatureWithinTrackedPlayerRange(creature, trackedFollowGuid, checkRadius))
                        {
                            isEligible = false;
                        }
                    }
                    return true;
                }
                return false;
            };

            bool resolvedDynamicLevel = false;
            if (followInstLeaderApplyHere && followInstLeaderPriority)
            {
                resolvedDynamicLevel = tryApplyInstanceLeader();
                if (!resolvedDynamicLevel)
                    resolvedDynamicLevel = tryApplyNamedPlayer();
            }
            else
            {
                resolvedDynamicLevel = tryApplyNamedPlayer();
                if (!resolvedDynamicLevel)
                    resolvedDynamicLevel = tryApplyInstanceLeader();
            }

            // Pause scaling when offline only if named-player follow was active here and no instance leader took over
            if (!resolvedDynamicLevel && followNamedApplyHere && !followOfflineFallback)
            {
                isEligible = false;
            }
        }

        CreatureTemplate const* queryTemplate = sObjectMgr->GetCreatureTemplate(masterEntry);
        if (!queryTemplate)
            queryTemplate = cInfo;

        float initialHealthPct = creature->GetHealthPct();
        float initialManaPct = 0.0f;
        if (creature->GetMaxPower(POWER_MANA) > 0)
            initialManaPct = (static_cast<float>(creature->GetPower(POWER_MANA)) / creature->GetMaxPower(POWER_MANA)) * 100.0f;

        if (!isEligible)
        {
            bool needsRevert = false;
            CachedBaseStats baseStats;

            {
                std::shared_lock<std::shared_mutex> lock(CacheMutex);
                auto itBase = creatureBaseStatsCache.find(creatureGuid);
                if (itBase != creatureBaseStatsCache.end())
                {
                    bool wasTrackedScaled = (scaledCreatures.count(creatureGuid) > 0);
                    bool wasPreviouslyScaledByMod = (itBase->second.AppliedRevision != 0);
                    bool hasResidualScaling = wasPreviouslyScaledByMod &&
                        ((creature->GetLevel() != itBase->second.SpawnLevel) ||
                         (creature->GetMaxHealth() != itBase->second.OriginalMaxHealth) ||
                         (!skipSizeOverride && std::abs(creature->GetFloatValue(OBJECT_FIELD_SCALE_X) - itBase->second.OriginalScale) > 0.001f));

                    if (wasTrackedScaled || hasResidualScaling)
                    {
                        needsRevert = true;
                        baseStats = itBase->second;
                    }
                }
            }

            if (needsRevert && creature->IsAlive() && !creature->isDead())
            {
                creature->SetLevel(baseStats.SpawnLevel);
                creature->SetMaxHealth(baseStats.OriginalMaxHealth);
                creature->SetHealth(std::max<uint32>(1, static_cast<uint32>(baseStats.OriginalMaxHealth * (initialHealthPct / 100.0f))));

                creature->SetMaxPower(POWER_MANA, baseStats.OriginalMaxMana);
                if (baseStats.OriginalMaxMana > 0)
                    creature->SetPower(POWER_MANA, static_cast<uint32>(baseStats.OriginalMaxMana * (initialManaPct / 100.0f)));

                // Subtract AP contribution before restoring base weapon damage to avoid double-counting on core recalc
                float dmgMod         = std::max(0.01f, cInfo->DamageModifier);
                float baseAttSpeed   = static_cast<float>(creature->GetAttackTime(BASE_ATTACK)) / 1000.0f;
                float offAttSpeed    = static_cast<float>(creature->GetAttackTime(OFF_ATTACK)) / 1000.0f;
                float rangedAttSpeed = static_cast<float>(creature->GetAttackTime(RANGED_ATTACK)) / 1000.0f;

                float meleeAPBonus   = (static_cast<float>(baseStats.MeleeAP) / 14.0f) * baseAttSpeed;
                float offAPBonus     = (static_cast<float>(baseStats.MeleeAP) / 14.0f) * offAttSpeed * 0.5f;
                float rangedAPBonus  = (static_cast<float>(baseStats.RangedAP) / 14.0f) * rangedAttSpeed;

                creature->SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, std::max(1.0f, (baseStats.MinDmg / dmgMod) - meleeAPBonus));
                creature->SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, std::max(2.0f, (baseStats.MaxDmg / dmgMod) - meleeAPBonus));
                creature->SetBaseWeaponDamage(OFF_ATTACK, MINDAMAGE, std::max(1.0f, (baseStats.MinOffHandDmg / dmgMod) - offAPBonus));
                creature->SetBaseWeaponDamage(OFF_ATTACK, MAXDAMAGE, std::max(2.0f, (baseStats.MaxOffHandDmg / dmgMod) - offAPBonus));
                creature->SetBaseWeaponDamage(RANGED_ATTACK, MINDAMAGE, std::max(1.0f, (baseStats.MinRangedDmg / dmgMod) - rangedAPBonus));
                creature->SetBaseWeaponDamage(RANGED_ATTACK, MAXDAMAGE, std::max(2.0f, (baseStats.MaxRangedDmg / dmgMod) - rangedAPBonus));

                creature->SetFloatValue(UNIT_FIELD_MINDAMAGE, baseStats.MinDmg);
                creature->SetFloatValue(UNIT_FIELD_MAXDAMAGE, baseStats.MaxDmg);
                creature->SetFloatValue(UNIT_FIELD_MINOFFHANDDAMAGE, baseStats.MinOffHandDmg);
                creature->SetFloatValue(UNIT_FIELD_MAXOFFHANDDAMAGE, baseStats.MaxOffHandDmg);
                creature->SetFloatValue(UNIT_FIELD_MINRANGEDDAMAGE, baseStats.MinRangedDmg);
                creature->SetFloatValue(UNIT_FIELD_MAXRANGEDDAMAGE, baseStats.MaxRangedDmg);

                creature->SetUInt32Value(UNIT_FIELD_ATTACK_POWER, baseStats.MeleeAP);
                creature->SetUInt32Value(UNIT_FIELD_RANGED_ATTACK_POWER, baseStats.RangedAP);
                creature->SetUInt32Value(UNIT_FIELD_RESISTANCES, baseStats.OriginalArmor);

                for (int i = 0; i < 6; ++i)
                    creature->SetUInt32Value(UNIT_FIELD_RESISTANCES + 1 + i, baseStats.OriginalResistances[i]);

                if (!skipSizeOverride && baseStats.OriginalScale > 0.05f)
                    creature->SetObjectScale(baseStats.OriginalScale);
                {
                    std::unique_lock<std::shared_mutex> lock(CacheMutex);
                    scaledCreatures.erase(creatureGuid);
                    auto itBase = creatureBaseStatsCache.find(creatureGuid);
                    if (itBase != creatureBaseStatsCache.end())
                    {
                        itBase->second.EffectiveNativeLevel = baseStats.SpawnLevel;
                        itBase->second.ScaledLevel = baseStats.SpawnLevel;
                        itBase->second.AppliedBaseLevel = baseStats.SpawnLevel;
                        itBase->second.HasCustomBaseLevel = false;
                        itBase->second.ScaledScale = baseStats.OriginalScale;
                        itBase->second.AppliedRevision = 0;
                        itBase->second.TempScaledMaxHealth = 0;
                        itBase->second.CachedDamageMult = 1.0f;
                        itBase->second.CachedSpellMult = 1.0f;
                        itBase->second.CachedDoTMult = 1.0f;
                        itBase->second.CachedHealMult = 1.0f;
                        itBase->second.EffectiveGoldMult = 1.0f;
                        itBase->second.LootGoldScaled = false;
                        itBase->second.VisualRank = queryTemplate->rank;
                        itBase->second.VisualTypeFlags = queryTemplate->type_flags;
                        itBase->second.VisualRankOverridden = false;
						itBase->second.WasLockedOnScale = false;
                    }
                }

                if (visualRankUpdateEnable)
                    SyncVisualRankToNearbyPlayers(creature, queryTemplate->rank, queryTemplate->type_flags, forceVisualSync);
            }
            return needsRevert;
        }

        int32 targetLevel = std::clamp<int32>(static_cast<int32>(baseLevel) + ctx.Rank.LevelBonus, 1, 255);

        bool alreadyScaled = false;
        bool foundCleanScaled = false;
        CachedBaseStats baseStats;

        {
            std::shared_lock<std::shared_mutex> lock(CacheMutex);
            auto it = creatureBaseStatsCache.find(creatureGuid);
            if (it != creatureBaseStatsCache.end() && it->second.Entry == cInfo->Entry)
            {
                alreadyScaled = (scaledCreatures.count(creatureGuid) > 0);
                if (alreadyScaled)
                {
                    baseStats = it->second;
                    foundCleanScaled = true;
                }
            }
        }

        if (!foundCleanScaled)
        {
            std::unique_lock<std::shared_mutex> lock(CacheMutex);
            auto it = creatureBaseStatsCache.find(creatureGuid);

            if (it != creatureBaseStatsCache.end() && it->second.Entry == cInfo->Entry)
            {
                alreadyScaled = (scaledCreatures.count(creatureGuid) > 0);
                if (!alreadyScaled)
                    scaledCreatures.insert(creatureGuid);

                baseStats = it->second;
            }
            else
            {
                // Flag as suspectDirty when re-caching after an entry morph or prior scaling pass
                bool suspectDirty = (it != creatureBaseStatsCache.end()) || (scaledCreatures.count(creatureGuid) > 0);
                alreadyScaled = false;
                baseStats = BuildCleanBaseStats(creature, cInfo, queryTemplate, suspectDirty);
                creatureBaseStatsCache[creatureGuid] = baseStats;
                scaledCreatures.insert(creatureGuid);
            }
        }

        // Upward-only safeguard: never downgrade a creature below its native SpawnLevel
        if (static_cast<int32>(baseStats.SpawnLevel) > targetLevel)
        {
            targetLevel = static_cast<int32>(baseStats.SpawnLevel);
        }

        bool isTrigger = (ctx.EffectiveRank == RANK_TRIGGER) || creature->IsTrigger() || ((cInfo->flags_extra & 0x00000080) != 0);

        uint32 effectiveNativeLevel = baseStats.SpawnLevel;
        uint32 effectiveNativeExp = std::min<uint32>(cInfo->expansion, 2u);
        ResolveEffectiveNativeBaseline(creature, cInfo, map, isTrigger, ctx.IsDungeon, ctx.IsRaid, baseStats.SpawnLevel, effectiveNativeLevel, effectiveNativeExp);

        if (static_cast<int32>(effectiveNativeLevel) > targetLevel)
        {
            targetLevel = static_cast<int32>(effectiveNativeLevel);
        }

        StatExponents effectiveExponents = ctx.Exponents;
        if (effectiveNativeExp != ctx.Expansion && effectiveNativeExp <= 2u)
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            effectiveExponents = ExpansionExponents[effectiveNativeExp];
        }

        BaseStatsRatios ratios = ComputeClassLevelStatsRatios(
            creature,
            cInfo,
            effectiveNativeLevel,
            static_cast<uint32>(targetLevel),
            effectiveExponents,
            effectiveNativeExp);

        float intrinsicHpScale        = ratios.HP;
        float intrinsicManaScale      = ratios.Mana;
        float intrinsicDmgScale       = ratios.Damage;
        float intrinsicArmorScale     = ratios.Armor;
        float intrinsicSpellScale     = ratios.Spell;
        float intrinsicCoreSpellScale = ratios.CoreSpell;
        float intrinsicDoTScale       = ratios.DoT;
        float intrinsicHealScale      = ratios.Heal;

        uint32 appliedLevel = isTrigger ? baseStats.SpawnLevel : static_cast<uint32>(targetLevel);
        float intrinsicGoldScale = isTrigger ? 1.0f : ComputeGoldScalingRatio(cInfo, baseStats.SpawnLevel, static_cast<uint32>(targetLevel), goldMaxRatio);
        float effectiveGoldMult  = std::max(0.0f, intrinsicGoldScale * ctx.Mults.Gold);

        // Stage all cache fields locally and commit once at the end (reduces CacheMutex write contention)
        baseStats.EffectiveNativeLevel = effectiveNativeLevel;
        baseStats.ScaledLevel = appliedLevel;
        baseStats.AppliedBaseLevel = baseLevel;
        baseStats.HasCustomBaseLevel = hasCustomBaseLevel;
        baseStats.AppliedRevision = currentRevision;
        baseStats.IntrinsicHpScale = intrinsicHpScale;
        baseStats.IntrinsicDmgScale = intrinsicDmgScale;
        baseStats.IntrinsicSpellScale = intrinsicSpellScale;
        baseStats.IntrinsicCoreSpellScale = intrinsicCoreSpellScale;
        baseStats.IntrinsicDoTScale = intrinsicDoTScale;
        baseStats.IntrinsicHealScale = intrinsicHealScale;
        baseStats.CachedDamageMult = ctx.Mults.Damage;
        baseStats.CachedSpellMult = ctx.Mults.Spell;
        baseStats.CachedDoTMult = ctx.Mults.DoT;
        baseStats.CachedHealMult = ctx.Mults.Heal;
        baseStats.EffectiveGoldMult = effectiveGoldMult;
        baseStats.LootGoldScaled = false;
		bool isCurrentlyLocked = ((creature->GetUInt32Value(UNIT_FIELD_FLAGS) & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)) != 0); 
        baseStats.WasLockedOnScale = isCurrentlyLocked;

        if (!isTrigger && creature->GetLevel() != static_cast<uint8>(targetLevel))
            creature->SetLevel(static_cast<uint8>(targetLevel));

        if (!alreadyScaled || !damageOnly)
        {
            if (alreadyScaled || ctx.Mults.Armor != 1.0f || intrinsicArmorScale != 1.0f)
            {
                float calcArmor = static_cast<float>(baseStats.OriginalArmor) * intrinsicArmorScale * ctx.Mults.Armor;

                uint32 maxArmor = 10643;
                if (baseStats.OriginalArmor > maxArmor)
                    maxArmor = baseStats.OriginalArmor;

                uint32 newArmor = (calcArmor >= static_cast<float>(maxArmor)) ? maxArmor : static_cast<uint32>(calcArmor);
                creature->SetUInt32Value(UNIT_FIELD_RESISTANCES, newArmor);
            }

            if (ctx.Mults.Resistance > 0.0f)
            {
                for (int i = 0; i < 6; ++i)
                {
                    uint32 origRes = baseStats.OriginalResistances[i];
                    if (origRes > 0)
                    {
                        float calcRes = static_cast<float>(origRes) * ctx.Mults.Resistance;
                        creature->SetUInt32Value(UNIT_FIELD_RESISTANCES + 1 + i, static_cast<uint32>(calcRes));
                    }
                }
            }

            uint32 baseHealth = baseStats.OriginalMaxHealth;
            uint32 baseMana = baseStats.OriginalMaxMana;

            float calcHealth = static_cast<float>(baseHealth) * intrinsicHpScale * ctx.Mults.HP;
            uint32 newMaxHealth = (calcHealth >= 2100000000.0f) ? 2100000000 : static_cast<uint32>(calcHealth);

            if (newMaxHealth > 0 && creature->IsAlive() && !creature->isDead())
            {
                creature->SetMaxHealth(newMaxHealth);
                baseStats.ScaledMaxHealth = newMaxHealth;
                baseStats.TempScaledMaxHealth = 0;
                creature->SetHealth(std::max<uint32>(1, static_cast<uint32>(newMaxHealth * (initialHealthPct / 100.0f))));
            }

            if (baseMana > 0)
            {
                float calcMana = static_cast<float>(baseMana) * intrinsicManaScale * ctx.Mults.Mana;
                uint32 newMaxMana = (calcMana >= 2100000000.0f) ? 2100000000 : static_cast<uint32>(calcMana);
                if (newMaxMana > 0)
                {
                    creature->SetMaxPower(POWER_MANA, newMaxMana);

                    if (!alreadyScaled && initialManaPct < 1.0f)
                        creature->SetPower(POWER_MANA, newMaxMana);
                    else if (alreadyScaled && initialManaPct <= 0.0f && !creature->IsInCombat())
                        creature->SetPower(POWER_MANA, newMaxMana);
                    else
                        creature->SetPower(POWER_MANA, static_cast<uint32>(newMaxMana * (initialManaPct / 100.0f)));
                }
            }
        }

        if (alreadyScaled || ctx.Mults.Damage != 1.0f || intrinsicDmgScale != 1.0f)
        {
            float totalDmgMult = intrinsicDmgScale * ctx.Mults.Damage;

            // Compensate armor-bypassing elemental auto-attacks (dmgschool != Physical) when melee is scaled up.
            // Excludes CustomCreatures (assumed manually tuned) and untouched level 80 WotLK mobs (totalDmgMult <= 1.05).
            if (cInfo->dmgschool != SPELL_SCHOOL_NORMAL &&
                ctx.RankSource != "CustomCreatures" &&
                elementalMeleeMult != 1.0f &&
                totalDmgMult > 1.05f)
            {
                totalDmgMult = std::max(1.0f, totalDmgMult * elementalMeleeMult);
            }

            float minDmg       = baseStats.MinDmg * totalDmgMult;
            float maxDmg       = baseStats.MaxDmg * totalDmgMult;
            float minOffDmg    = baseStats.MinOffHandDmg * totalDmgMult;
            float maxOffDmg    = baseStats.MaxOffHandDmg * totalDmgMult;
            float minRangedDmg = baseStats.MinRangedDmg * totalDmgMult;
            float maxRangedDmg = baseStats.MaxRangedDmg * totalDmgMult;

            baseStats.ScaledMinDmg = minDmg;

            float dmgMod         = std::max(0.01f, cInfo->DamageModifier);
            float baseAttSpeed   = static_cast<float>(creature->GetAttackTime(BASE_ATTACK)) / 1000.0f;
            float offAttSpeed    = static_cast<float>(creature->GetAttackTime(OFF_ATTACK)) / 1000.0f;
            float rangedAttSpeed = static_cast<float>(creature->GetAttackTime(RANGED_ATTACK)) / 1000.0f;

            float meleeAPBonus   = (static_cast<float>(baseStats.MeleeAP) / 14.0f) * baseAttSpeed;
            float offAPBonus     = (static_cast<float>(baseStats.MeleeAP) / 14.0f) * offAttSpeed * 0.5f;
            float rangedAPBonus  = (static_cast<float>(baseStats.RangedAP) / 14.0f) * rangedAttSpeed;

            creature->SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, std::max(1.0f, (minDmg / dmgMod) - meleeAPBonus));
            creature->SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, std::max(2.0f, (maxDmg / dmgMod) - meleeAPBonus));
            creature->SetBaseWeaponDamage(OFF_ATTACK, MINDAMAGE, std::max(1.0f, (minOffDmg / dmgMod) - offAPBonus));
            creature->SetBaseWeaponDamage(OFF_ATTACK, MAXDAMAGE, std::max(2.0f, (maxOffDmg / dmgMod) - offAPBonus));
            creature->SetBaseWeaponDamage(RANGED_ATTACK, MINDAMAGE, std::max(1.0f, (minRangedDmg / dmgMod) - rangedAPBonus));
            creature->SetBaseWeaponDamage(RANGED_ATTACK, MAXDAMAGE, std::max(2.0f, (maxRangedDmg / dmgMod) - rangedAPBonus));

            creature->SetUInt32Value(UNIT_FIELD_ATTACK_POWER, baseStats.MeleeAP);
            creature->SetUInt32Value(UNIT_FIELD_RANGED_ATTACK_POWER, baseStats.RangedAP);

            creature->SetFloatValue(UNIT_FIELD_MINDAMAGE, minDmg);
            creature->SetFloatValue(UNIT_FIELD_MAXDAMAGE, maxDmg);
            creature->SetFloatValue(UNIT_FIELD_MINOFFHANDDAMAGE, minOffDmg);
            creature->SetFloatValue(UNIT_FIELD_MAXOFFHANDDAMAGE, maxOffDmg);
            creature->SetFloatValue(UNIT_FIELD_MINRANGEDDAMAGE, minRangedDmg);
            creature->SetFloatValue(UNIT_FIELD_MAXRANGEDDAMAGE, maxRangedDmg);
        }

        bool shouldSyncVisual = false;
        uint32 targetVisualRank = queryTemplate->rank;
        uint32 targetTypeFlags = queryTemplate->type_flags;

        if (!damageOnly && !isTrigger)
        {
            if (!skipSizeOverride)
            {
                float baseTargetScale = baseStats.OriginalScale * scaleMult;
                if (baseTargetScale > 0.05f)
                {
                    float prevScaledScale = baseStats.ScaledScale;
                    bool hasTransformAura = creature->HasAuraType(SPELL_AURA_TRANSFORM) ||
                                            creature->HasAuraType(SPELL_AURA_MOD_SHAPESHIFT);
                    bool isHiddenOrEvading = creature->IsInEvadeMode() || creature->GetDisplayId() == 11686;
                    bool hasActiveOrPreviousSizeOverride = (std::abs(scaleMult - 1.0f) > 0.0001f) ||
                                                           (std::abs(prevScaledScale - baseStats.OriginalScale) > 0.0001f);

                    baseStats.ScaledScale = baseTargetScale;

                    if (hasActiveOrPreviousSizeOverride && !hasTransformAura && !isHiddenOrEvading)
                    {
                        float effectiveTargetScale = ComputeEffectiveTargetScale(creature, baseTargetScale);
                        if (std::abs(creature->GetFloatValue(OBJECT_FIELD_SCALE_X) - effectiveTargetScale) > 0.001f)
                        {
                            creature->SetObjectScale(effectiveTargetScale);
                        }
                    }
                }
            }

            if (visualRankUpdateEnable)
            {
                bool hasVisualOverride = false;

                if (ctx.RankSource != "Native" && ctx.RankSource != "CustomCreatures")
                {
                    if (ctx.RankSource == "ForceBossCreatures")
                    {
                        // Keep gold Elite portrait for BossNonSkull mini-bosses (instead of silver RareElite)
                        targetVisualRank = std::max<uint32>(queryTemplate->rank, static_cast<uint32>(RANK_ELITE));
                    }
                    else
                    {
                        targetVisualRank = static_cast<uint32>(ctx.EffectiveRank);
                    }

                    if (targetVisualRank == static_cast<uint32>(RANK_BOSS))
                        targetTypeFlags |= 0x00000004u; // CREATURE_TYPE_FLAG_BOSS_MOB (skull level display)
                    else if (targetVisualRank != queryTemplate->rank)
                        targetTypeFlags &= ~0x00000004u;

                    hasVisualOverride = (targetVisualRank != queryTemplate->rank || targetTypeFlags != queryTemplate->type_flags);
                }

                baseStats.VisualRank = targetVisualRank;
                baseStats.VisualTypeFlags = targetTypeFlags;
                baseStats.VisualRankOverridden = hasVisualOverride;
                shouldSyncVisual = !isCurrentlyLocked || hasVisualOverride;
            }
        }

        // Single CacheMutex write commit for the entire scaling pass
        {
            std::unique_lock<std::shared_mutex> lock(CacheMutex);
            auto it = creatureBaseStatsCache.find(creatureGuid);
            if (it != creatureBaseStatsCache.end())
                it->second = baseStats;
        }

        if (shouldSyncVisual)
            SyncVisualRankToNearbyPlayers(creature, targetVisualRank, targetTypeFlags, forceVisualSync);

        return true;
    }

    void SchedulePeriodicCheck(Creature* creature)
    {
        if (!creature) return;
        uint64 guid = creature->GetGUID().GetRawValue();

        {
            std::shared_lock<std::shared_mutex> lock(CacheMutex);
            if (activePeriodicChecks.count(guid) > 0) return;
        }

        {
            std::unique_lock<std::shared_mutex> lock(CacheMutex);
            activePeriodicChecks.insert(guid);
        }

        uint32 checkInterval = 1000;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            checkInterval = PeriodicCheckInterval;
        }

        creature->m_Events.AddEvent(new GlobalScalingBasicEvent(
            [creature, guid]()
            {
                {
                    std::unique_lock<std::shared_mutex> lock(CacheMutex);
                    activePeriodicChecks.erase(guid);
                }

                if (creature && creature->IsInWorld())
                {
                    if (!creature->IsAlive() || creature->isDead())
                    {
                        {
                            std::unique_lock<std::shared_mutex> lock(CacheMutex);
                            scaledCreatures.erase(guid);
                        }
                        SchedulePeriodicCheck(creature);
                        return;
                    }

                    bool isEnabled = true;
                    bool visualEnabled = true;
                    bool followOnlyAround = false;
                    bool followEnable = false;
                    bool followAffectOverworld = true;
                    bool followAffectDungeons = true;
                    bool followAffectRaids = false;
                    float followRadius = 200.0f;
                    bool instLeaderEnable = false;
                    bool instLeaderDungeons = true;
                    bool instLeaderRaids = true;
                    bool instLeaderPriority = true;
                    {
                        std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
                        isEnabled = Enable;
                        visualEnabled = VisualRankUpdateEnable;
                        followEnable = FollowPlayerEnable;
                        followAffectOverworld = FollowPlayerAffectOverworld;
                        followAffectDungeons = FollowPlayerAffectDungeons;
                        followAffectRaids = FollowPlayerAffectRaids;
                        followOnlyAround = FollowPlayerOnlyAroundPlayer;
                        followRadius = FollowPlayerRadius;
                        instLeaderEnable = FollowInstanceLeaderEnable;
                        instLeaderDungeons = FollowInstanceLeaderAffectDungeons;
                        instLeaderRaids = FollowInstanceLeaderAffectRaids;
                        instLeaderPriority = FollowInstanceLeaderPriorityOverNamed;
                    }

                    uint64 currentRevision = ScalingRevision.load(std::memory_order_acquire);
                    bool isScaled = false;
                    bool entryChanged = false;
                    bool statsReverted = false;
                    bool revisionChanged = false;
                    bool visualOverridden = false;
					bool cachedWasLockedOnScale = false;
                    bool hasCustomBaseLevel = false;
                    uint32 cachedAppliedBaseLevel = 0;
                    uint32 cachedVisualRank = 0;
                    uint32 cachedVisualFlags = 0;

                    float cachedOriginalScale = 0.0f;
                    float cachedScaledScale = 0.0f;
                    float cachedScaledMinDmg = 0.0f;
                    uint32 cachedOriginalMaxHealth = 0;
                    uint32 cachedScaledMaxHealth = 0;
                    uint32 cachedTempScaledMaxHealth = 0;

                    {
                        std::shared_lock<std::shared_mutex> lock(CacheMutex);
                        isScaled = (scaledCreatures.count(guid) > 0);

                        if (isScaled)
                        {
                            auto itBase = creatureBaseStatsCache.find(guid);
                            if (itBase != creatureBaseStatsCache.end())
                            {
                                CachedBaseStats const& baseStats = itBase->second;

                                visualOverridden = baseStats.VisualRankOverridden;
                                cachedWasLockedOnScale = baseStats.WasLockedOnScale;
                                cachedVisualRank = baseStats.VisualRank;
                                cachedVisualFlags = baseStats.VisualTypeFlags;
                                cachedAppliedBaseLevel = baseStats.AppliedBaseLevel;
                                hasCustomBaseLevel = baseStats.HasCustomBaseLevel;
                                cachedOriginalScale = baseStats.OriginalScale;
                                cachedScaledScale = baseStats.ScaledScale;
                                cachedScaledMinDmg = baseStats.ScaledMinDmg;
                                cachedOriginalMaxHealth = baseStats.OriginalMaxHealth;
                                cachedScaledMaxHealth = baseStats.ScaledMaxHealth;
                                cachedTempScaledMaxHealth = baseStats.TempScaledMaxHealth;

                                if (baseStats.Entry != creature->GetCreatureTemplate()->Entry)
                                {
                                    entryChanged = true;
                                }
                                else if (baseStats.AppliedRevision != currentRevision)
                                {
                                    revisionChanged = true;
                                }
                                else if ((creature->GetMaxHealth() == baseStats.OriginalMaxHealth && baseStats.OriginalMaxHealth != baseStats.ScaledMaxHealth) ||
                                         (creature->GetFloatValue(UNIT_FIELD_MINDAMAGE) <= baseStats.MinDmg * 1.05f && baseStats.ScaledMinDmg > baseStats.MinDmg * 1.1f) ||
                                         (!creature->IsTrigger() && creature->GetLevel() == baseStats.SpawnLevel && baseStats.SpawnLevel != baseStats.ScaledLevel))
                                {
                                    statsReverted = true;
                                }
                            }
                        }
                    }

                    if (entryChanged || statsReverted)
                    {
                        std::unique_lock<std::shared_mutex> lock(CacheMutex);
                        scaledCreatures.erase(guid);
                        isScaled = false;
                    }

                    // If OnlyAroundPlayer is active in Overworld, re-evaluate scaled mobs once the tracked player leaves range
                    bool leftFollowRadius = false;
                    // If FollowInstanceLeader is active in an instance, detect leader swaps (/promote) or late leader entry
                    bool instanceLeaderChanged = false;

                    if (isEnabled && isScaled && !revisionChanged && !creature->IsInCombat())
                    {
                        Map* map = creature->FindMap();
                        if (map)
                        {
                            bool isDungeon = false, isRaid = false, isBattleground = false;
                            GetMapEnv(map, isDungeon, isRaid, isBattleground);

                            if (!isDungeon && !isRaid && !isBattleground)
                            {
                                if (followEnable && followAffectOverworld && followOnlyAround)
                                {
                                    uint64 trackedGuid = FollowPlayerTrackedGuid.load(std::memory_order_acquire);
                                    if (trackedGuid != 0 && !IsCreatureWithinTrackedPlayerRange(creature, trackedGuid, followRadius + 50.0f))
                                        leftFollowRadius = true;
                                }
                            }
                            else if ((isDungeon || isRaid) && instLeaderEnable && !hasCustomBaseLevel &&
                                     ((isDungeon && instLeaderDungeons) || (isRaid && instLeaderRaids)))
                            {
                                bool namedAppliesHere = followEnable && ((isDungeon && followAffectDungeons) || (isRaid && followAffectRaids));
                                uint32 activeNamedLvl = FollowPlayerActiveLevel.load(std::memory_order_acquire);
                                bool instLeaderDrivesHere = instLeaderPriority || !namedAppliesHere || activeNamedLvl == 0;

                                if (instLeaderDrivesHere)
                                {
                                    uint32 curLeaderLvl = 0;
                                    std::string curLeaderName;
                                    if (ResolveInstanceLeaderLevel(map, curLeaderLvl, curLeaderName, true) &&
                                        curLeaderLvl > 0 && curLeaderLvl != cachedAppliedBaseLevel)
                                    {
                                        instanceLeaderChanged = true;
                                    }
                                }
                            }
                        }
                    }

                    bool isCurrentlyLocked = ((creature->GetUInt32Value(UNIT_FIELD_FLAGS) & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)) != 0); 
                    bool unlockedSinceScale = (isEnabled && isScaled && cachedWasLockedOnScale && !isCurrentlyLocked); 

                    if ((isEnabled && (!isScaled || revisionChanged || leftFollowRadius || instanceLeaderChanged || unlockedSinceScale)) || (!isEnabled && isScaled)) { 
                        ApplyScalingToCreature(creature, false, unlockedSinceScale); 
                    } else if (isEnabled && isScaled) {
                        if (visualEnabled && visualOverridden) {
                            SyncVisualRankToNearbyPlayers(creature, cachedVisualRank, cachedVisualFlags, false);
                        }

                        bool hasSizeOverride = (cachedScaledScale > 0.05f) && (std::abs(cachedScaledScale - cachedOriginalScale) > 0.001f);
                        if (!creature->IsTrigger() &&
                            !IsPlayerOwnedOrControlled(creature) &&
                            !IsExternalCustomSummon(creature) &&
                            !creature->IsInEvadeMode() &&
                            creature->GetDisplayId() != 11686 &&
                            hasSizeOverride &&
                            !creature->HasAuraType(SPELL_AURA_TRANSFORM) &&
                            !creature->HasAuraType(SPELL_AURA_MOD_SHAPESHIFT))
                        {
                            float effectiveTargetScale = ComputeEffectiveTargetScale(creature, cachedScaledScale);
                            if (std::abs(creature->GetFloatValue(OBJECT_FIELD_SCALE_X) - effectiveTargetScale) > 0.001f)
                            {
                                creature->SetObjectScale(effectiveTargetScale);
                            }
                        }

                        if (creature->IsInCombat()) {
                            uint32 liveMaxHp = creature->GetMaxHealth();
                            bool hasMaxHpAura = creature->HasAuraType(SPELL_AURA_MOD_INCREASE_HEALTH) ||
                                                creature->HasAuraType(SPELL_AURA_MOD_INCREASE_HEALTH_PERCENT) ||
                                                creature->HasAuraType(SPELL_AURA_MOD_INCREASE_HEALTH_2);

                            // Generic safeguard for scripted temporary lower MaxHealth pools in combat (e.g., Halazzi split phase)
                            if (!creature->IsTrigger() &&
                                !hasMaxHpAura &&
                                cachedOriginalMaxHealth > 0 &&
                                cachedScaledMaxHealth > static_cast<uint32>(cachedOriginalMaxHealth * 1.15f) &&
                                liveMaxHp > 0 &&
                                liveMaxHp < cachedOriginalMaxHealth &&
                                liveMaxHp != cachedTempScaledMaxHealth)
                            {
                                float hpRatio = static_cast<float>(cachedScaledMaxHealth) / static_cast<float>(cachedOriginalMaxHealth);
                                uint32 newTempMaxHp = SafeScaleUInt32(liveMaxHp, hpRatio);

                                if (newTempMaxHp > liveMaxHp)
                                {
                                    uint32 liveHp = creature->GetHealth();
                                    uint32 damageTaken = (liveMaxHp > liveHp) ? (liveMaxHp - liveHp) : 0u;
                                    uint32 newHp = (liveHp >= liveMaxHp / 2u)
                                        ? (newTempMaxHp > damageTaken ? (newTempMaxHp - damageTaken) : 1u)
                                        : std::max<uint32>(1u, static_cast<uint32>(static_cast<double>(newTempMaxHp) * (static_cast<double>(liveHp) / static_cast<double>(liveMaxHp))));

                                    creature->SetMaxHealth(newTempMaxHp);
                                    creature->SetHealth(std::min(newHp, newTempMaxHp));

                                    {
                                        std::unique_lock<std::shared_mutex> lock(CacheMutex);
                                        auto itBase = creatureBaseStatsCache.find(guid);
                                        if (itBase != creatureBaseStatsCache.end())
                                            itBase->second.TempScaledMaxHealth = newTempMaxHp;
                                    }
                                }
                            }
                            else if (cachedTempScaledMaxHealth != 0 && liveMaxHp == cachedScaledMaxHealth)
                            {
                                std::unique_lock<std::shared_mutex> lock(CacheMutex);
                                auto itBase = creatureBaseStatsCache.find(guid);
                                if (itBase != creatureBaseStatsCache.end())
                                    itBase->second.TempScaledMaxHealth = 0;
                            }

                            if (cachedScaledMinDmg > 0.0f &&
                                std::abs(creature->GetFloatValue(UNIT_FIELD_MINDAMAGE) - cachedScaledMinDmg) > 1.0f)
                            {
                                ApplyScalingToCreature(creature, true);
                            }
                        } else if (!IsPlayerOwnedOrControlled(creature) && creature->IsAlive() && !creature->isDead()) {
                            if (cachedTempScaledMaxHealth != 0)
                            {
                                std::unique_lock<std::shared_mutex> lock(CacheMutex);
                                auto itBase = creatureBaseStatsCache.find(guid);
                                if (itBase != creatureBaseStatsCache.end())
                                    itBase->second.TempScaledMaxHealth = 0;
                            }
                            if (creature->GetHealth() < creature->GetMaxHealth())
                            {
                                if (creature->IsSummon() || creature->IsPet() || creature->IsGuardian() || !creature->GetCharmerOrOwnerGUID().IsEmpty())
                                {
                                    uint32 regenAmount = std::max<uint32>(1u, creature->GetMaxHealth() / 3);
                                    uint32 newHealth = creature->GetHealth() + regenAmount;
                                    if (newHealth > creature->GetMaxHealth()) newHealth = creature->GetMaxHealth();
                                    creature->SetHealth(newHealth);
                                }
                            }
                            if (creature->GetMaxPower(POWER_MANA) > 0 && creature->GetPower(POWER_MANA) < creature->GetMaxPower(POWER_MANA))
                            {
                                uint32 manaRegen = std::max<uint32>(1u, creature->GetMaxPower(POWER_MANA) / 3);
                                uint32 newMana = creature->GetPower(POWER_MANA) + manaRegen;
                                if (newMana > creature->GetMaxPower(POWER_MANA)) newMana = creature->GetMaxPower(POWER_MANA);
                                creature->SetPower(POWER_MANA, newMana);
                            }
                        }
                    }

                    SchedulePeriodicCheck(creature);
                }
            },
            [guid]()
            {
                std::unique_lock<std::shared_mutex> lock(CacheMutex);
                activePeriodicChecks.erase(guid);
            }
        ), creature->m_Events.CalculateTime(checkInterval));
    }

    void ScheduleAttackableSync(Creature* creature, uint32 attempt = 0)
    {
        if (!creature)
            return;

        creature->m_Events.AddEvent(new GlobalScalingBasicEvent(
            [creature, attempt]()
            {
                if (!creature || !creature->IsInWorld() || !creature->IsAlive() || creature->isDead())
                    return;

                Map* map = creature->FindMap();
                CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
                if (!map || !cInfo || creature->IsCritter() || IsPlayerOwnedOrControlled(creature))
                    return;

                uint32 flags = creature->GetUInt32Value(UNIT_FIELD_FLAGS);
                bool stillLocked = ((flags & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)) != 0);

                if (stillLocked && attempt < 24)
                {
                    ScheduleAttackableSync(creature, attempt + 1);
                    return;
                }

                // ApplyScalingToCreature computes from cached native baseStats (OriginalMaxHealth,
                // OriginalMaxMana, OriginalScale), avoiding double-scaling while updating rank/HP/mana/scale.
                ApplyScalingToCreature(creature, false, true);
                SchedulePeriodicCheck(creature);
            }
        ), creature->m_Events.CalculateTime(500));
    }

    void SchedulePlayerScalingWatchdog(Player* player)
    {
        if (!player || !player->IsInWorld() || !player->GetSession())
            return;

        uint64 playerGuid = player->GetGUID().GetRawValue();

        {
            std::shared_lock<std::shared_mutex> lock(CacheMutex);
            if (activePlayerWatchdogs.count(playerGuid) > 0)
                return;
        }

        {
            std::unique_lock<std::shared_mutex> lock(CacheMutex);
            activePlayerWatchdogs.insert(playerGuid);
        }

        uint32 watchdogInterval = 2000;
        {
            std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
            watchdogInterval = std::max<uint32>(2000u, PeriodicCheckInterval * 2u);
        }

        player->m_Events.AddEvent(new GlobalScalingBasicEvent(
            [player, playerGuid]()
            {
                {
                    std::unique_lock<std::shared_mutex> lock(CacheMutex);
                    activePlayerWatchdogs.erase(playerGuid);
                }

                if (!player || !player->IsInWorld() || !player->GetSession())
                    return;

                Map* map = player->FindMap();
                if (!map)
                {
                    SchedulePlayerScalingWatchdog(player);
                    return;
                }

                uint32 mapId = map->GetId();
                bool isDungeon = false, isRaid = false, isBattleground = false;
                GetMapEnv(map, isDungeon, isRaid, isBattleground);

                bool isEnabled = true;
                bool affectDungeons = true;
                bool affectRaids = true;
                bool affectBattlegrounds = false;
                bool isExcludedMap = false;
                float scanRadius = 150.0f;

                {
                    std::shared_lock<std::shared_mutex> configLock(ConfigRWLock);
                    isEnabled = Enable;
                    affectDungeons = AffectDungeons;
                    affectRaids = AffectRaids;
                    affectBattlegrounds = AffectBattlegroundsAndArena;
                    isExcludedMap = (ExcludedMaps.count(mapId) > 0);
                    scanRadius = std::clamp(UpdateDistance, 100.0f, 250.0f);
                }

                bool envEligible = !isExcludedMap &&
                    (!isDungeon || affectDungeons) &&
                    (!isRaid || affectRaids) &&
                    (!isBattleground || affectBattlegrounds);

                // Proximity deduplication: skip redundant grid scans when a lower-GUID player/bot
                // already covers this cluster (strict total order guarantees >= 1 scanner per group).
                bool coveredByNearbyScanner = false;
                if (!isExcludedMap)
                {
                    float dedupRadius = scanRadius * 0.4f;
                    Map::PlayerList const& players = map->GetPlayers();
                    for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
                    {
                        Player const* other = itr->GetSource();
                        if (!other || other == player || !other->IsInWorld() || !other->GetSession())
                            continue;

                        if (other->GetGUID().GetRawValue() < playerGuid &&
                            player->IsWithinDistInMap(other, dedupRadius))
                        {
                            coveredByNearbyScanner = true;
                            break;
                        }
                    }
                }

                if (!isExcludedMap && !coveredByNearbyScanner)
                {
                    uint64 currentRevision = ScalingRevision.load(std::memory_order_acquire);

                    std::list<Creature*> creatures;
                    Acore::AnyUnitInObjectRangeCheck check(player, scanRadius);
                    Acore::CreatureListSearcher<Acore::AnyUnitInObjectRangeCheck> searcher(player, creatures, check);
                    Cell::VisitObjects(player, searcher, scanRadius);

                    for (Creature* creature : creatures)
                    {
                        if (!creature || !creature->IsAlive() || creature->isDead() || creature->IsCritter())
                            continue;

                        if (IsPlayerOwnedOrControlled(creature))
                            continue;

                        CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
                        if (!cInfo)
                            continue;

                        uint64 cGuid = creature->GetGUID().GetRawValue();
                        bool isScaled = false;
                        bool hasPeriodic = false;
                        bool entryChanged = false;
                        bool revisionChanged = false;
                        bool statsReverted = false;

                        {
                            std::shared_lock<std::shared_mutex> lock(CacheMutex);
                            isScaled = (scaledCreatures.count(cGuid) > 0);
                            hasPeriodic = (activePeriodicChecks.count(cGuid) > 0);

                            if (isScaled)
                            {
                                auto itBase = creatureBaseStatsCache.find(cGuid);
                                if (itBase != creatureBaseStatsCache.end())
                                {
                                    CachedBaseStats const& baseStats = itBase->second;

                                    if (baseStats.Entry != cInfo->Entry)
                                    {
                                        entryChanged = true;
                                    }
                                    else if (baseStats.AppliedRevision != currentRevision)
                                    {
                                        revisionChanged = true;
                                    }
                                    else if ((creature->GetMaxHealth() == baseStats.OriginalMaxHealth && baseStats.OriginalMaxHealth != baseStats.ScaledMaxHealth) ||
                                             (creature->GetFloatValue(UNIT_FIELD_MINDAMAGE) <= baseStats.MinDmg * 1.05f && baseStats.ScaledMinDmg > baseStats.MinDmg * 1.1f) ||
                                             (!creature->IsTrigger() && creature->GetLevel() == baseStats.SpawnLevel && baseStats.SpawnLevel != baseStats.ScaledLevel))
                                    {
                                        statsReverted = true;
                                    }
                                }
                            }
                        }

                        if (entryChanged || statsReverted)
                        {
                            std::unique_lock<std::shared_mutex> lock(CacheMutex);
                            scaledCreatures.erase(cGuid);
                            isScaled = false;
                        }

                        if ((isEnabled && envEligible && (!isScaled || revisionChanged)) || ((!isEnabled || !envEligible) && isScaled))
                        {
                            if (ApplyScalingToCreature(creature, false))
                                SchedulePeriodicCheck(creature);
                        }
                        else if (isEnabled && envEligible && isScaled && !hasPeriodic)
                        {
                            SchedulePeriodicCheck(creature);
                        }
                    }
                }

                SchedulePlayerScalingWatchdog(player);
            },
            [playerGuid]()
            {
                std::unique_lock<std::shared_mutex> lock(CacheMutex);
                activePlayerWatchdogs.erase(playerGuid);
            }
        ), player->m_Events.CalculateTime(watchdogInterval));
    }
}

Global_Scaling_WorldScript::Global_Scaling_WorldScript() : WorldScript("Global_Scaling_WorldScript") { }

void Global_Scaling_WorldScript::OnBeforeConfigLoad(bool /*reload*/)
{
    GlobalScaleConfig::isConfigInit.store(false);
}

void Global_Scaling_WorldScript::OnAfterConfigLoad(bool reload)
{
    GlobalScaleConfig::Load(reload);
}

void Global_Scaling_WorldScript::OnStartup()
{
    GlobalScaleConfig::BuildBaseGoldTable();
}

Global_Scaling_CreatureScript::Global_Scaling_CreatureScript() : AllCreatureScript("Global_Scaling_CreatureScript") { }

void Global_Scaling_CreatureScript::OnCreatureAddWorld(Creature* creature)
{
    if (!creature) return;

    Map* map = creature->FindMap();
    if (!map) return;

    GlobalScaleConfig::EnsureConfigLoaded();

    uint64 guid = creature->GetGUID().GetRawValue();
    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        if (GlobalScaleConfig::scaledCreatures.count(guid) == 0 &&
            GlobalScaleConfig::creatureBaseStatsCache.find(guid) == GlobalScaleConfig::creatureBaseStatsCache.end())
        {
            if (CreatureTemplate const* cInfo = creature->GetCreatureTemplate())
            {
                CreatureTemplate const* qTpl = sObjectMgr->GetCreatureTemplate(creature->GetEntry());
                GlobalScaleConfig::creatureBaseStatsCache[guid] =
                    GlobalScaleConfig::BuildCleanBaseStats(creature, cInfo, qTpl ? qTpl : cInfo, false);
            }
        }
    }

    bool isDungeon = false, isRaid = false, isBattleground = false;
    GlobalScaleConfig::GetMapEnv(map, isDungeon, isRaid, isBattleground);

    bool affectDungeons, affectRaids, affectBattlegrounds;
    uint32 instanceDelay;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        affectDungeons = GlobalScaleConfig::AffectDungeons;
        affectRaids = GlobalScaleConfig::AffectRaids;
        affectBattlegrounds = GlobalScaleConfig::AffectBattlegroundsAndArena;
        instanceDelay = GlobalScaleConfig::InstanceScalingDelay;
    }

    if (isDungeon && !affectDungeons) return;
    if (isRaid && !affectRaids) return;
    if (isBattleground && !affectBattlegrounds) return;

    if (creature->IsInWorld() && creature->IsAlive() && !creature->isDead())
    {
        GlobalScaleConfig::ApplyScalingToCreature(creature, false);
    }

    bool isSummon = creature->IsSummon() || creature->IsPet() || creature->IsGuardian() || creature->IsTrigger() || !creature->GetCharmerOrOwnerGUID().IsEmpty();

    uint32 delay = (isDungeon || isRaid || isBattleground) ? instanceDelay : 100;

    if (isSummon || creature->IsInCombat())
        delay = 250;

    creature->m_Events.AddEvent(new GlobalScalingBasicEvent(
        [creature]()
        {
            if (creature && creature->IsInWorld() && creature->IsAlive() && !creature->isDead())
            {
                GlobalScaleConfig::ApplyScalingToCreature(creature, false);
                GlobalScaleConfig::SchedulePeriodicCheck(creature);
            }
        }
    ), creature->m_Events.CalculateTime(delay));

    // Only poll attackable transition on creatures that spawn non-attackable or unselectable
    // (e.g., boss intro phases / RP spawns), avoiding a redundant 3rd scaling pass on normal spawns.
    if ((creature->GetUInt32Value(UNIT_FIELD_FLAGS) & (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)) != 0)
        GlobalScaleConfig::ScheduleAttackableSync(creature, 0);
}

void Global_Scaling_CreatureScript::OnCreatureRemoveWorld(Creature* creature)
{
    if (!creature) return;
    uint64 guid = creature->GetGUID().GetRawValue();

    // Never acquires ConfigRWLock here (avoids deadlock during despawns/grid unloads)
    if (GlobalScaleConfig::hasDynamicCreatureRanks.load(std::memory_order_acquire))
    {
        std::lock_guard<std::mutex> dynLock(GlobalScaleConfig::DynamicRanksMutex);
        GlobalScaleConfig::DynamicCreatureRanks.erase(guid);
        if (GlobalScaleConfig::DynamicCreatureRanks.empty())
            GlobalScaleConfig::hasDynamicCreatureRanks.store(false, std::memory_order_release);
    }

    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        GlobalScaleConfig::scaledCreatures.erase(guid);
        GlobalScaleConfig::activePeriodicChecks.erase(guid);
        GlobalScaleConfig::creatureBaseStatsCache.erase(guid);
    }
}

Global_Scaling_PlayerScript::Global_Scaling_PlayerScript() : PlayerScript("Global_Scaling_PlayerScript") { }

void Global_Scaling_PlayerScript::OnPlayerLogin(Player* player)
{
    if (!player) return;

    GlobalScaleConfig::EnsureConfigLoaded();
    GlobalScaleConfig::SchedulePlayerScalingWatchdog(player);

    bool shouldTrack = false;
    float refreshDist = 200.0f;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        if (GlobalScaleConfig::FollowPlayerEnable && !GlobalScaleConfig::FollowPlayerManualOverride.load(std::memory_order_acquire))
        {
            std::string lowerName = ToLowerCopy(player->GetName());
            if (GlobalScaleConfig::FollowPlayerNamesLower.count(lowerName) > 0 &&
                GlobalScaleConfig::FollowPlayerTrackedGuid.load(std::memory_order_acquire) == 0)
            {
                shouldTrack = true;
                refreshDist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);
            }
        }
    }

    if (!shouldTrack)
        return;

    GlobalScaleConfig::SetTrackedPlayer(player, false);

    player->m_Events.AddEvent(new GlobalScalingBasicEvent(
        [player, refreshDist]()
        {
            if (!player || !player->IsInWorld()) return;
            Map* curMap = player->FindMap();
            if (!curMap) return;

            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(curMap, isDungeon, isRaid, isBattleground);
            float dist = (isDungeon || isRaid || isBattleground) ? 5000.0f : refreshDist;
            GlobalScaleConfig::RefreshCreaturesInRange(player, dist, false);
        }
    ), player->m_Events.CalculateTime(1200));
}

void Global_Scaling_PlayerScript::OnPlayerLogout(Player* player)
{
    if (!player) return;

    uint64 guid = player->GetGUID().GetRawValue();
    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        GlobalScaleConfig::activePlayerWatchdogs.erase(guid);
    }

    {
        std::lock_guard<std::mutex> visLock(GlobalScaleConfig::VisualRankMutex);
        GlobalScaleConfig::playerSentVisualRanks.erase(guid);
    }

    {
        std::lock_guard<std::mutex> addonLock(GlobalScaleConfig::AddonMutex);
        GlobalScaleConfig::AddonSubscribers.erase(guid);
    }

    if (GlobalScaleConfig::FollowPlayerTrackedGuid.load(std::memory_order_acquire) != guid)
        return;

    GlobalScaleConfig::ClearTrackedPlayer(true);

    // If another configured player is currently online, seamlessly hand over tracking
    GlobalScaleConfig::TryAttachOnlineConfiguredFollowPlayer(guid);
    GlobalScaleConfig::BroadcastAddonStateToAll();
}

void Global_Scaling_PlayerScript::OnPlayerLevelChanged(Player* player, uint8 /*oldLevel*/)
{
    if (!player) return;

    GlobalScaleConfig::EnsureConfigLoaded();

    // Refresh active quest log query responses so scaled quest levels/colors stay in sync on level-up
    bool refreshQuestVisuals = false;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        refreshQuestVisuals = GlobalScaleConfig::Enable && GlobalScaleConfig::QuestXPEnable && GlobalScaleConfig::QuestXPVisualLevelEnable;
    }

    if (refreshQuestVisuals && !IsLikelyBotPlayer(player) && player->PlayerTalkClass)
    {
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            if (uint32 questId = player->GetQuestSlotQuestId(slot))
            {
                if (Quest const* q = sObjectMgr->GetQuestTemplate(questId))
                    player->PlayerTalkClass->SendQuestQueryResponse(q);
            }
        }
    }

    uint64 guid = player->GetGUID().GetRawValue();
    bool isTrackedNamed = (GlobalScaleConfig::FollowPlayerTrackedGuid.load(std::memory_order_acquire) == guid);

    float refreshDist = 200.0f;
    bool instLeaderEnable = false;
    bool instLeaderDungeons = true;
    bool instLeaderRaids = true;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        refreshDist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);
        instLeaderEnable = GlobalScaleConfig::FollowInstanceLeaderEnable;
        instLeaderDungeons = GlobalScaleConfig::FollowInstanceLeaderAffectDungeons;
        instLeaderRaids = GlobalScaleConfig::FollowInstanceLeaderAffectRaids;
    }

    if (isTrackedNamed)
    {
        GlobalScaleConfig::FollowPlayerActiveLevel.store(player->GetLevel(), std::memory_order_release);
        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

        if (Map* curMap = player->FindMap())
        {
            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(curMap, isDungeon, isRaid, isBattleground);
            float dist = (isDungeon || isRaid || isBattleground) ? 5000.0f : refreshDist;
            GlobalScaleConfig::RefreshCreaturesInRange(player, dist, false);
        }
        GlobalScaleConfig::BroadcastAddonStateToAll();
        return;
    }

    // Handle level-up of an instance leader (or solo player inside an instance) without touching Overworld
    if (instLeaderEnable)
    {
        if (Map* curMap = player->FindMap())
        {
            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(curMap, isDungeon, isRaid, isBattleground);

            if ((isDungeon && instLeaderDungeons) || (isRaid && instLeaderRaids))
            {
                Group const* group = player->GetGroup();
                bool isInstanceLeader = (!group) || (group->GetLeaderGUID() == player->GetGUID());

                if (isInstanceLeader)
                {
                    uint32 resolvedLvl = 0;
                    std::string resolvedName;
                    GlobalScaleConfig::ResolveInstanceLeaderLevel(curMap, resolvedLvl, resolvedName, true);
                    GlobalScaleConfig::RefreshCreaturesInRange(player, 5000.0f, false);
                    GlobalScaleConfig::BroadcastAddonStateToAll();
                    return;
                }
            }
        }
    }

    if (GlobalScaleConfig::IsAddonSubscriber(player))
        GlobalScaleConfig::SendAddonEnvSync(player);
}

void Global_Scaling_PlayerScript::OnPlayerMapChanged(Player* player)
{
    if (!player) return;

    // Clear per-player visual cache on map transition so portraits re-sync cleanly
    {
        std::lock_guard<std::mutex> visLock(GlobalScaleConfig::VisualRankMutex);
        GlobalScaleConfig::playerSentVisualRanks.erase(player->GetGUID().GetRawValue());
    }

    GlobalScaleConfig::EnsureConfigLoaded();
    GlobalScaleConfig::SchedulePlayerScalingWatchdog(player);

    if (GlobalScaleConfig::IsAddonSubscriber(player))
        GlobalScaleConfig::SendAddonEnvSync(player);

    bool enable, affectDungeons, affectRaids, affectBattlegrounds, followEnable, followOnlyAround;
    float followRadius = 200.0f;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        enable = GlobalScaleConfig::Enable;
        affectDungeons = GlobalScaleConfig::AffectDungeons;
        affectRaids = GlobalScaleConfig::AffectRaids;
        affectBattlegrounds = GlobalScaleConfig::AffectBattlegroundsAndArena;
        followEnable = GlobalScaleConfig::FollowPlayerEnable;
        followOnlyAround = GlobalScaleConfig::FollowPlayerOnlyAroundPlayer;
        followRadius = GlobalScaleConfig::FollowPlayerRadius;
    }

    if (!enable) return;

    Map* map = player->FindMap();
    if (!map) return;

    bool isDungeon = false, isRaid = false, isBattleground = false;
    GlobalScaleConfig::GetMapEnv(map, isDungeon, isRaid, isBattleground);

    if (isDungeon || isRaid || isBattleground)
    {
        if (isDungeon && !affectDungeons) return;
        if (isRaid && !affectRaids) return;
        if (isBattleground && !affectBattlegrounds) return;

        player->m_Events.AddEvent(new GlobalScalingBasicEvent(
            [player]()
            {
                if (!player || !player->IsInWorld()) return;
                Map* curMap = player->FindMap();
                bool curDungeon = false, curRaid = false, curBg = false;
                GlobalScaleConfig::GetMapEnv(curMap, curDungeon, curRaid, curBg);
                if (!curDungeon && !curRaid && !curBg) return;

                GlobalScaleConfig::RefreshCreaturesInRange(player, 5000.0f);
            }
        ), player->m_Events.CalculateTime(1500));
    }
    else if (followEnable && followOnlyAround &&
             GlobalScaleConfig::FollowPlayerTrackedGuid.load(std::memory_order_acquire) == player->GetGUID().GetRawValue())
    {
        player->m_Events.AddEvent(new GlobalScalingBasicEvent(
            [player, followRadius]()
            {
                if (!player || !player->IsInWorld()) return;
                Map* curMap = player->FindMap();
                bool curDungeon = false, curRaid = false, curBg = false;
                GlobalScaleConfig::GetMapEnv(curMap, curDungeon, curRaid, curBg);
                if (!curMap || curDungeon || curRaid || curBg) return;

                GlobalScaleConfig::RefreshCreaturesInRange(player, followRadius, false);
            }
        ), player->m_Events.CalculateTime(1200));
    }
}

void Global_Scaling_PlayerScript::OnPlayerQuestComputeXP(Player* player, Quest const* quest, uint32& xpValue)
{
    if (!player || !quest)
        return;

    GlobalScaleConfig::EnsureConfigLoaded();

    bool enable = false;
    bool questXpEnable = false;
    float questXpMult = 1.0f;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        enable = GlobalScaleConfig::Enable;
        questXpEnable = GlobalScaleConfig::QuestXPEnable;
        questXpMult = GlobalScaleConfig::QuestXPMult;
    }

    if (!enable || !questXpEnable)
        return;

    uint32 maxPlayerLevel = sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL);
    uint32 playerLevel = player->GetLevel();

    // At max level, AzerothCore awards 0 XP and converts to gold (handled in OnPlayerCompleteQuest)
    if (playerLevel >= maxPlayerLevel)
        return;

    // Exclude non-daily repeatable turn-ins (e.g. cloth turn-ins) to prevent XP exploits
    if (quest->IsRepeatable() && !quest->IsDaily())
        return;

    // Respect quests without XP (RewardXPDifficulty == 0) and quests already auto-scaled (-1)
    uint32 xpId = quest->GetXPId();
    int32 questLevel = quest->GetQuestLevel();
    if (xpId == 0 || xpId >= 10 || questLevel <= 0)
        return;

    // Upward-only: keep native XP for quests whose native level is already >= player level
    if (static_cast<int32>(playerLevel) <= questLevel)
        return;

    if (QuestXPEntry const* xpEntry = sQuestXPStore.LookupEntry(playerLevel))
    {
        uint32 baseScaledXp = xpEntry->Exp[xpId];
        if (baseScaledXp > 0)
        {
            // Uses raw QuestXP.dbc value (removes gray-quest decay) and applies server Rate.XP.Quest once
            float xpRate = sWorld->getRate(RATE_XP_QUEST);
            float finalXp = static_cast<float>(baseScaledXp) * xpRate * questXpMult;
            xpValue = std::max<uint32>(1u, static_cast<uint32>(finalXp));
        }
    }
}

void Global_Scaling_PlayerScript::OnPlayerCompleteQuest(Player* player, Quest const* quest)
{
    if (!player || !quest)
        return;

    GlobalScaleConfig::EnsureConfigLoaded();

    bool enable = false;
    bool questXpEnable = false;
    bool affectMaxLevel = true;
    float maxLevelGoldMult = 1.0f;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        enable = GlobalScaleConfig::Enable;
        questXpEnable = GlobalScaleConfig::QuestXPEnable;
        affectMaxLevel = GlobalScaleConfig::QuestXPAffectMaxLevel;
        maxLevelGoldMult = GlobalScaleConfig::QuestXPMaxLevelGoldMult;
    }

    if (!enable || !questXpEnable || !affectMaxLevel || maxLevelGoldMult <= 0.0f)
        return;

    uint32 maxPlayerLevel = sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL);
    if (player->GetLevel() < maxPlayerLevel)
        return;

    // Exclude non-daily repeatable turn-ins to prevent gold exploits
    if (quest->IsRepeatable() && !quest->IsDaily())
        return;

    uint32 xpId = quest->GetXPId();
    int32 questLevel = quest->GetQuestLevel();
    if (xpId == 0 || xpId >= 10 || questLevel <= 0)
        return;

    // Upward-only: native max-level quests already grant full max-level gold
    if (static_cast<int32>(maxPlayerLevel) <= questLevel)
        return;

    if (QuestXPEntry const* xpEntry = sQuestXPStore.LookupEntry(maxPlayerLevel))
    {
        uint32 baseScaledXp = xpEntry->Exp[xpId];
        if (baseScaledXp == 0)
            return;

        // Standard WotLK 3.3.5a XP-to-gold conversion at max level: 6 copper per base XP
        uint32 scaledMaxLevelCopper = static_cast<uint32>(static_cast<float>(baseScaledXp) * 6.0f * maxLevelGoldMult);
        uint32 nativeMaxLevelCopper = quest->GetRewMoneyMaxLevel();

        if (scaledMaxLevelCopper > nativeMaxLevelCopper)
        {
            uint32 bonusCopper = scaledMaxLevelCopper - nativeMaxLevelCopper;
            player->ModifyMoney(static_cast<int32>(bonusCopper));

            if (WorldSession* session = player->GetSession())
            {
                uint32 gold   = bonusCopper / 10000u;
                uint32 silver = (bonusCopper % 10000u) / 100u;
                uint32 copper = bonusCopper % 100u;
                ChatHandler(session).PSendSysMessage("Global Scaling: +{}g {}s {}c scaled max-level quest bonus.", gold, silver, copper);
            }

            GlobalScaleConfig::SendAddonQuestGoldToast(player, quest->GetQuestId(), bonusCopper);
        }
    }
}

void Global_Scaling_PlayerScript::OnPlayerBeforeLootMoney(Player* player, Loot* loot)
{
    if (!player || !loot || loot->gold == 0)
        return;

    ObjectGuid lootGuid = player->GetLootGUID();
    if (!lootGuid.IsCreature())
        return;

    Map* map = player->FindMap();
    if (!map)
        return;

    if (Creature* creature = map->GetCreature(lootGuid))
        GlobalScaleConfig::ApplyLootGoldScaling(creature, loot);
}

global_scaling_commandscript::global_scaling_commandscript() : CommandScript("global_scaling_commandscript") { }

ChatCommandTable global_scaling_commandscript::GetCommands() const
{
    static ChatCommandTable promoteCommandTable =
    {
        { "trash",  HandlePromoteTrashCommand,  SEC_ADMINISTRATOR, Console::No },
        { "elite",  HandlePromoteEliteCommand,  SEC_ADMINISTRATOR, Console::No },
        { "city",   HandlePromoteCityCommand,   SEC_ADMINISTRATOR, Console::No },
        { "area",   HandlePromoteAreaCommand,   SEC_ADMINISTRATOR, Console::No },
        { "clear",  HandlePromoteClearCommand,  SEC_ADMINISTRATOR, Console::No },
        { "status", HandlePromoteStatusCommand, SEC_PLAYER,        Console::No }
    };

    static ChatCommandTable sizeCommandTable =
    {
        { "ow",     HandleSizeOverworldCommand, SEC_ADMINISTRATOR, Console::No },
        { "map",    HandleSizeMapCommand,       SEC_ADMINISTRATOR, Console::No },
        { "target", HandleSizeTargetCommand,    SEC_ADMINISTRATOR, Console::No },
        { "preset", HandleSizePresetCommand,    SEC_ADMINISTRATOR, Console::No }
    };

    static ChatCommandTable targetCommandTable =
    {
        { "exclude",   HandleTargetExcludeCommand,   SEC_ADMINISTRATOR, Console::No },
        { "forceboss", HandleTargetForceBossCommand, SEC_ADMINISTRATOR, Console::No },
        { "custom",    HandleTargetCustomCommand,    SEC_ADMINISTRATOR, Console::No }
    };

    static ChatCommandTable scalingCommandTable =
    {
        { "toggle",  HandleScalingToggleCommand,  SEC_ADMINISTRATOR, Console::No },
        { "info",    HandleScalingInfoCommand,    SEC_PLAYER,        Console::No },
        { "status",  HandleScalingStatusCommand,  SEC_PLAYER,        Console::No },
        { "update",  HandleScalingUpdateCommand,  SEC_ADMINISTRATOR, Console::No },
        { "setrank", HandleScalingSetRankCommand, SEC_ADMINISTRATOR, Console::No },
        { "follow",  HandleFollowCommand,         SEC_ADMINISTRATOR, Console::No },
        { "sync",    HandleSyncCommand,           SEC_PLAYER,        Console::No },
        { "set",     HandleSetCommand,            SEC_ADMINISTRATOR, Console::No },
        { "preset",  HandlePresetCommand,         SEC_ADMINISTRATOR, Console::No },
        { "size",    sizeCommandTable },
        { "target",  targetCommandTable },
        { "promote", promoteCommandTable }
    };

    static ChatCommandTable commandTable = { { "gscaling", scalingCommandTable } };
    return commandTable;
}

bool global_scaling_commandscript::HandleScalingToggleCommand(ChatHandler* handler)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    bool newState;
    float dist = 150.0f;
    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::Enable = !GlobalScaleConfig::Enable;
        newState = GlobalScaleConfig::Enable;
        dist = GlobalScaleConfig::UpdateDistance;
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    if (player)
    {
        if (Map* map = player->FindMap())
        {
            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(map, isDungeon, isRaid, isBattleground);
            float distance = (isDungeon || isRaid || isBattleground) ? 5000.0f : dist;
            GlobalScaleConfig::RefreshCreaturesInRange(player, distance, true);
        }
    }

    handler->PSendSysMessage("Global Scaling is now: {}", newState ? "ENABLED" : "DISABLED");
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandleScalingInfoCommand(ChatHandler* handler)
{
    GlobalScaleConfig::EnsureConfigLoaded();

    bool enable, dungeons, raids, bgs, dynEnable, dynTrash, dynElite, dynCity, dynDungeons, dynRaids, dynBgs, visualUpdate;
    bool followEnable, followOW, followDun, followRaid, followOnlyAround, followFallback;
    bool instLeaderEnable, instLeaderDun, instLeaderRaid, instLeaderPrio;
    uint32 owLvl, dunLvl, raidLvl, delay;
    float elemMelee, elemWeaponSpell, followRadius;
    size_t zoneCount, forceRankCount;
    bool questXpEnable, questXpMaxLvl, questXpVisual;
    float questXpMult, questXpGoldMult;
    bool goldEnable;
    float goldMaxRatio;

    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        enable = GlobalScaleConfig::Enable;
        dungeons = GlobalScaleConfig::AffectDungeons;
        raids = GlobalScaleConfig::AffectRaids;
        bgs = GlobalScaleConfig::AffectBattlegroundsAndArena;
        owLvl = GlobalScaleConfig::BaseLevel;
        dunLvl = GlobalScaleConfig::DungeonBaseLevel;
        raidLvl = GlobalScaleConfig::RaidBaseLevel;
        delay = GlobalScaleConfig::InstanceScalingDelay;
        visualUpdate = GlobalScaleConfig::VisualRankUpdateEnable;
        elemMelee = GlobalScaleConfig::ElementalMeleeMult;
        elemWeaponSpell = GlobalScaleConfig::ElementalWeaponSpellMult;
        followEnable = GlobalScaleConfig::FollowPlayerEnable;
        followOW = GlobalScaleConfig::FollowPlayerAffectOverworld;
        followDun = GlobalScaleConfig::FollowPlayerAffectDungeons;
        followRaid = GlobalScaleConfig::FollowPlayerAffectRaids;
        followOnlyAround = GlobalScaleConfig::FollowPlayerOnlyAroundPlayer;
        followRadius = GlobalScaleConfig::FollowPlayerRadius;
        followFallback = GlobalScaleConfig::FollowPlayerOfflineFallback;
        instLeaderEnable = GlobalScaleConfig::FollowInstanceLeaderEnable;
        instLeaderDun = GlobalScaleConfig::FollowInstanceLeaderAffectDungeons;
        instLeaderRaid = GlobalScaleConfig::FollowInstanceLeaderAffectRaids;
        instLeaderPrio = GlobalScaleConfig::FollowInstanceLeaderPriorityOverNamed;
        dynEnable = GlobalScaleConfig::DynamicRankEnable;
        dynTrash = GlobalScaleConfig::DynamicRankPromoteNormalToElite;
        dynElite = GlobalScaleConfig::DynamicRankPromoteEliteToBoss;
        dynCity = GlobalScaleConfig::DynamicRankAffectCityNPCs;
        dynDungeons = GlobalScaleConfig::DynamicRankAffectDungeons;
        dynRaids = GlobalScaleConfig::DynamicRankAffectRaids;
        dynBgs = GlobalScaleConfig::DynamicRankAffectBattlegroundsAndArena;
        zoneCount = GlobalScaleConfig::DynamicRankZones.size();
        forceRankCount = GlobalScaleConfig::ForceCreatureRanks.size();
        questXpEnable = GlobalScaleConfig::QuestXPEnable;
        questXpMult = GlobalScaleConfig::QuestXPMult;
        questXpMaxLvl = GlobalScaleConfig::QuestXPAffectMaxLevel;
        questXpGoldMult = GlobalScaleConfig::QuestXPMaxLevelGoldMult;
        questXpVisual = GlobalScaleConfig::QuestXPVisualLevelEnable;
        goldEnable = GlobalScaleConfig::GoldEnable;
        goldMaxRatio = GlobalScaleConfig::GoldMaxRatio;
    }

    uint32 activeFollowLevel = GlobalScaleConfig::FollowPlayerActiveLevel.load(std::memory_order_acquire);
    std::string trackedName = GlobalScaleConfig::GetTrackedPlayerName();

    handler->PSendSysMessage("--- Global Scaling Module Info ---");
    handler->PSendSysMessage("Status: {} | Dungeons: {} | Raids: {} | BGs/Arena: {} | Visual Portraits: {}",
        enable ? "ENABLED" : "DISABLED",
        dungeons ? "YES" : "NO",
        raids ? "YES" : "NO",
        bgs ? "YES" : "NO",
        visualUpdate ? "ON" : "OFF");
    handler->PSendSysMessage("Fixed Base Levels -> OW: {} | Dungeon: {} | Raid: {}", owLvl, dunLvl, raidLvl);

    if (followEnable)
    {
        std::string activeStr = (activeFollowLevel > 0 && !trackedName.empty())
            ? (trackedName + " (Lv " + std::to_string(activeFollowLevel) + ")")
            : std::string("Offline -> ") + (followFallback ? "Fixed BaseLevel" : "Paused");
        std::string scopeStr = followOnlyAround
            ? ("Radius " + std::to_string(static_cast<uint32>(followRadius)) + " yd")
            : "Global";

        handler->PSendSysMessage("Follow Named Player -> ON | Active: {} | OW Mode: {} | OW: {} | Dun: {} | Raid: {}",
            activeStr,
            scopeStr,
            followOW ? "YES" : "NO",
            followDun ? "YES" : "NO",
            followRaid ? "YES" : "NO");
    }
    else
    {
        handler->PSendSysMessage("Follow Named Player -> OFF");
    }

    handler->PSendSysMessage("Follow Instance Leader -> {} | Dun: {} | Raid: {} | PriorityOverNamed: {}",
        instLeaderEnable ? "ON" : "OFF",
        instLeaderDun ? "YES" : "NO",
        instLeaderRaid ? "YES" : "NO",
        instLeaderPrio ? "YES" : "NO");

    handler->PSendSysMessage("Scaling Engine: CreatureBaseStats | Instance Scaling Delay: {} ms | Forced Ranks: {}", delay, forceRankCount);
    float mGen = 1.0f, mOW = 1.0f, mHP = 1.0f, mDmg = 1.0f, mSp = 1.0f;
    {
        std::shared_lock<std::shared_mutex> cfgLock(GlobalScaleConfig::ConfigRWLock);
        mGen = GlobalScaleConfig::MultGeneral; mOW = GlobalScaleConfig::MultOverworld;
        mHP = GlobalScaleConfig::MultHP; mDmg = GlobalScaleConfig::MultDamage; mSp = GlobalScaleConfig::MultSpell;
    }
    handler->PSendSysMessage("Global Mults -> Gen: {:.2f}x | OW: {:.2f}x | HP: {:.2f}x | Dmg: {:.2f}x | Spell: {:.2f}x", mGen, mOW, mHP, mDmg, mSp);
    handler->PSendSysMessage("Elemental Armor-Bypass Mults -> Melee: {:.2f} | WeaponSpell: {:.2f}", elemMelee, elemWeaponSpell);
    handler->PSendSysMessage("Overworld Dynamic Rank -> Global: {} (Trash->Elite: {} | Elite->Boss: {}) | City NPCs: {} | Active Areas: {} | Dungeons: {} | Raids: {} | BGs/Arena: {}",
        dynEnable ? "ON" : "OFF",
        dynTrash ? "ON" : "OFF",
        dynElite ? "ON" : "OFF",
        dynCity ? "YES" : "NO",
        zoneCount,
        dynDungeons ? "YES" : "NO",
        dynRaids ? "YES" : "NO",
        dynBgs ? "YES" : "NO");
    handler->PSendSysMessage("Quest XP Scaling (QuestXP.dbc) -> {} | XP Mult: {:.2f} | Max-Level Gold: {} ({:.2f}x) | Visual Quest Level: {}",
        questXpEnable ? "ON" : "OFF",
        questXpMult,
        questXpMaxLvl ? "ON" : "OFF",
        questXpGoldMult,
        questXpVisual ? "ON" : "OFF");
    handler->PSendSysMessage("Creature Loot Gold Scaling (BaseGold Table) -> {} | Max Ratio: {:.1f}x",
        goldEnable ? "ON" : "OFF",
        goldMaxRatio);
    return true;
}

bool global_scaling_commandscript::HandleScalingStatusCommand(ChatHandler* handler)
{
    Creature* creature = handler->getSelectedCreature();
    if (!creature)
    {
        handler->PSendSysMessage("You must select a creature.");
        return false;
    }

    CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
    if (!cInfo) return false;

    GlobalScaleConfig::EnsureConfigLoaded();

    uint8 dynRankOverride = GlobalScaleConfig::RANK_NORMAL;
    bool hasDynRankOverride = GlobalScaleConfig::TryGetDynamicCreatureRank(creature->GetGUID().GetRawValue(), dynRankOverride);

    uint32 masterEntry = creature->GetEntry();
    GlobalScaleConfig::CreatureScaleContext ctx;
    bool isCustom = false;
    bool followNamedApplyHere = false;
    bool followInstLeaderApplyHere = false;
    bool followInstLeaderPriority = true;
    float elemMeleeMult = 1.0f;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        ctx = GlobalScaleConfig::GetCreatureScaleContext(creature, cInfo, hasDynRankOverride, dynRankOverride);
        elemMeleeMult = GlobalScaleConfig::ElementalMeleeMult;
        isCustom = (GlobalScaleConfig::CustomCreatures.find(masterEntry) != GlobalScaleConfig::CustomCreatures.end()) ||
                   (GlobalScaleConfig::CustomCreatures.find(cInfo->Entry) != GlobalScaleConfig::CustomCreatures.end());
        followNamedApplyHere = GlobalScaleConfig::FollowPlayerEnable && (
            (ctx.IsRaid && GlobalScaleConfig::FollowPlayerAffectRaids) ||
            (ctx.IsDungeon && GlobalScaleConfig::FollowPlayerAffectDungeons) ||
            (!ctx.IsDungeon && !ctx.IsRaid && !ctx.IsBattleground && GlobalScaleConfig::FollowPlayerAffectOverworld));
        followInstLeaderApplyHere = GlobalScaleConfig::FollowInstanceLeaderEnable && (
            (ctx.IsRaid && GlobalScaleConfig::FollowInstanceLeaderAffectRaids) ||
            (ctx.IsDungeon && GlobalScaleConfig::FollowInstanceLeaderAffectDungeons));
        followInstLeaderPriority = GlobalScaleConfig::FollowInstanceLeaderPriorityOverNamed;
    }

    handler->PSendSysMessage("--- Target Scaling Status ---");
    handler->PSendSysMessage("Name: {} (Entry: {} | DiffEntry: {})", creature->GetName(), masterEntry, cInfo->Entry);

    bool isInstance = ctx.IsRaid || ctx.IsDungeon;
    std::string env = ctx.IsRaid ? "Raid" : (ctx.IsDungeon ? "Dungeon" : (ctx.IsBattleground ? "Battleground/Arena" : "Overworld"));
    if (isCustom) env += " [CUSTOM MOB]";
    if (cInfo->dmgschool != SPELL_SCHOOL_NORMAL) env += " [ELEMENTAL MELEE]";
    if (!isCustom)
    {
        uint32 namedLvl = GlobalScaleConfig::FollowPlayerActiveLevel.load(std::memory_order_acquire);
        std::string namedStr = GlobalScaleConfig::GetTrackedPlayerName();
        uint32 leaderLvl = 0;
        std::string leaderStr;
        bool hasLeader = followInstLeaderApplyHere && GlobalScaleConfig::ResolveInstanceLeaderLevel(creature->FindMap(), leaderLvl, leaderStr, false);
        bool hasNamed = followNamedApplyHere && namedLvl > 0 && !namedStr.empty();

        if (hasLeader && (followInstLeaderPriority || !hasNamed))
            env += " [LEADER: " + leaderStr + " Lv " + std::to_string(leaderLvl) + "]";
        else if (hasNamed)
            env += " [FOLLOW: " + namedStr + " Lv " + std::to_string(namedLvl) + "]";
    }

    handler->PSendSysMessage("Environment: {} | Level: {} (Bonus: {}) | Exp: {}", env, creature->GetLevel(), ctx.Rank.LevelBonus, ctx.Expansion);
    handler->PSendSysMessage("Rank -> Native: {} | Effective: {} [{}]",
        GlobalScaleConfig::GetRankName(ctx.NativeRank, isInstance),
        GlobalScaleConfig::GetRankName(ctx.EffectiveRank, isInstance),
        ctx.RankSource);
    handler->PSendSysMessage("Effective Rank Mults -> HP: {:.2f} | Melee: {:.2f} | Spell: {:.2f} | DoT: {:.2f} | Armor: {:.2f}",
        ctx.Rank.Stats.HP, ctx.Rank.Stats.Damage, ctx.Rank.Stats.Spell, ctx.Rank.Stats.DoT, ctx.Rank.Stats.Armor);
    handler->PSendSysMessage("Total Mults -> HP: {:.2f} | Melee: {:.2f} | Spell: {:.2f} | DoT: {:.2f} | Armor: {:.2f}",
        ctx.Mults.HP, ctx.Mults.Damage, ctx.Mults.Spell, ctx.Mults.DoT, ctx.Mults.Armor);
    if (cInfo->dmgschool != SPELL_SCHOOL_NORMAL && !isCustom)
        handler->PSendSysMessage("Elemental Melee School: {} (Compensation Mult: {:.2f})", cInfo->dmgschool, elemMeleeMult);

    bool hasCachedStats = false;
    GlobalScaleConfig::CachedBaseStats cachedStats{};
    {
        std::shared_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        auto itCache = GlobalScaleConfig::creatureBaseStatsCache.find(creature->GetGUID().GetRawValue());
        if (itCache != GlobalScaleConfig::creatureBaseStatsCache.end() && itCache->second.AppliedRevision != 0)
        {
            hasCachedStats = true;
            cachedStats = itCache->second;
        }
    }

    if (hasCachedStats)
    {
        handler->PSendSysMessage("Intrinsic Ratios (Native Lv {} -> {}) -> HP: {:.2f}x | Dmg: {:.2f}x | Spell: {:.2f}x | DoT: {:.2f}x | Heal: {:.2f}x | CoreSpell: {:.2f}x",
            cachedStats.EffectiveNativeLevel, cachedStats.ScaledLevel,
            cachedStats.IntrinsicHpScale, cachedStats.IntrinsicDmgScale, cachedStats.IntrinsicSpellScale,
            cachedStats.IntrinsicDoTScale, cachedStats.IntrinsicHealScale, cachedStats.IntrinsicCoreSpellScale);
        handler->PSendSysMessage("Loot Gold Mult (Effective) -> {:.2f}x (Config Gold Mult: {:.2f}x)",
            cachedStats.EffectiveGoldMult, ctx.Mults.Gold);
    }

    handler->PSendSysMessage("Final Stats -> Health: {} | Armor: {} | AP: {} | Scale: {:.2f}",
        creature->GetMaxHealth(), (uint32)creature->GetArmor(), creature->GetUInt32Value(UNIT_FIELD_ATTACK_POWER), creature->GetFloatValue(OBJECT_FIELD_SCALE_X));
    return true;
}

bool global_scaling_commandscript::HandleScalingUpdateCommand(ChatHandler* handler)
{
    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    if (!player)
    {
        handler->PSendSysMessage("Update command must be run in-game by a player.");
        return true;
    }

    Map* map = player->FindMap();
    if (!map) return false;

    float dist = 150.0f;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        dist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);
    }

    bool isDungeon = false, isRaid = false, isBattleground = false;
    GlobalScaleConfig::GetMapEnv(map, isDungeon, isRaid, isBattleground);
    float distance = (isDungeon || isRaid || isBattleground) ? 5000.0f : dist;
    uint32 updatedCount = GlobalScaleConfig::RefreshCreaturesInRange(player, distance, true);

    handler->PSendSysMessage("Instantly updated {} creatures.", updatedCount);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    if (Creature* sel = handler->getSelectedCreature())
        if (GlobalScaleConfig::IsAddonSubscriber(player))
            GlobalScaleConfig::SendAddonTargetSync(player, sel);
    return true;
}

bool global_scaling_commandscript::HandleScalingSetRankCommand(ChatHandler* handler, Optional<std::string> rankArg)
{
    Creature* creature = handler->getSelectedCreature();
    if (!creature)
    {
        handler->PSendSysMessage("You must select a creature.");
        return false;
    }

    CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
    if (!cInfo) return false;

    if (GlobalScaleConfig::IsTriggerOrUtilityNPC(creature, cInfo))
    {
        handler->PSendSysMessage("Cannot override rank on triggers or non-attackable/unselectable utility NPCs.");
        return false;
    }

    if (!rankArg)
    {
        handler->PSendSysMessage("Usage: .gscaling setrank <0|normal|1|elite|2|rareelite|boss|3|skull|4|rare|reset>");
        return true;
    }

    GlobalScaleConfig::EnsureConfigLoaded();
    std::string arg = ToLowerCopy(*rankArg);
    uint64 guid = creature->GetGUID().GetRawValue();

    if (arg == "reset" || arg == "clear" || arg == "off")
    {
        {
            std::lock_guard<std::mutex> dynLock(GlobalScaleConfig::DynamicRanksMutex);
            GlobalScaleConfig::DynamicCreatureRanks.erase(guid);
            if (GlobalScaleConfig::DynamicCreatureRanks.empty())
                GlobalScaleConfig::hasDynamicCreatureRanks.store(false, std::memory_order_release);
        }
        GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);
        if (Player* caller = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
            if (GlobalScaleConfig::IsAddonSubscriber(caller))
                GlobalScaleConfig::SendAddonTargetSync(caller, creature);
        handler->PSendSysMessage("Dynamic rank override cleared for {} (HP: {}, Level: {}).",
            creature->GetName(), creature->GetMaxHealth(), creature->GetLevel());
        return true;
    }

    uint8 newRank = GlobalScaleConfig::RANK_NORMAL;
    if (arg == "0" || arg == "normal" || arg == "trash")
        newRank = GlobalScaleConfig::RANK_NORMAL;
    else if (arg == "1" || arg == "elite" || arg == "commander")
        newRank = GlobalScaleConfig::RANK_ELITE;
    else if (arg == "2" || arg == "rareelite" || arg == "bossnonskull" || arg == "miniboss")
        newRank = GlobalScaleConfig::RANK_RARE_ELITE;
    else if (arg == "3" || arg == "boss" || arg == "bossskull" || arg == "skull" || arg == "worldboss")
        newRank = GlobalScaleConfig::RANK_BOSS;
    else if (arg == "4" || arg == "rare")
        newRank = GlobalScaleConfig::RANK_RARE;
    else
    {
        handler->PSendSysMessage("Invalid rank '{}'. Valid values: 0 (normal), 1 (elite), 2 (rareelite/bossnonskull), 3 (boss/skull), 4 (rare), reset.", arg);
        return false;
    }

    {
        std::lock_guard<std::mutex> dynLock(GlobalScaleConfig::DynamicRanksMutex);
        GlobalScaleConfig::DynamicCreatureRanks[guid] = newRank;
        GlobalScaleConfig::hasDynamicCreatureRanks.store(true, std::memory_order_release);
    }

    GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);

    bool isDungeon = false, isRaid = false, isBattleground = false;
    GlobalScaleConfig::GetMapEnv(creature->FindMap(), isDungeon, isRaid, isBattleground);
    bool isInstance = isDungeon || isRaid;
    if (Player* caller = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        if (GlobalScaleConfig::IsAddonSubscriber(caller))
            GlobalScaleConfig::SendAddonTargetSync(caller, creature);
    handler->PSendSysMessage("Forced {} to rank {} (New HP: {} | Level: {}).",
        creature->GetName(), GlobalScaleConfig::GetRankName(newRank, isInstance), creature->GetMaxHealth(), creature->GetLevel());
    return true;
}

bool global_scaling_commandscript::HandleFollowCommand(ChatHandler* handler, Optional<std::string> targetArg, Optional<std::string> stateArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    Player* caller = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;

    // Show status when called with no args or "status"
    if (!targetArg || ToLowerCopy(*targetArg) == "status")
    {
        bool followEnable, followOW, followDun, followRaid, followOnlyAround, followFallback;
        bool instLeaderEnable, instLeaderDun, instLeaderRaid, instLeaderPrio;
        float followRadius;
        std::vector<std::string> configuredNames;
        {
            std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
            followEnable = GlobalScaleConfig::FollowPlayerEnable;
            followOW = GlobalScaleConfig::FollowPlayerAffectOverworld;
            followDun = GlobalScaleConfig::FollowPlayerAffectDungeons;
            followRaid = GlobalScaleConfig::FollowPlayerAffectRaids;
            followOnlyAround = GlobalScaleConfig::FollowPlayerOnlyAroundPlayer;
            followRadius = GlobalScaleConfig::FollowPlayerRadius;
            followFallback = GlobalScaleConfig::FollowPlayerOfflineFallback;
            configuredNames = GlobalScaleConfig::FollowPlayerNamesRaw;
            instLeaderEnable = GlobalScaleConfig::FollowInstanceLeaderEnable;
            instLeaderDun = GlobalScaleConfig::FollowInstanceLeaderAffectDungeons;
            instLeaderRaid = GlobalScaleConfig::FollowInstanceLeaderAffectRaids;
            instLeaderPrio = GlobalScaleConfig::FollowInstanceLeaderPriorityOverNamed;
        }

        uint32 activeLvl = GlobalScaleConfig::FollowPlayerActiveLevel.load(std::memory_order_acquire);
        std::string trackedName = GlobalScaleConfig::GetTrackedPlayerName();
        bool isManual = GlobalScaleConfig::FollowPlayerManualOverride.load(std::memory_order_acquire);

        std::string cfgNamesStr;
        for (size_t i = 0; i < configuredNames.size(); ++i)
        {
            if (i > 0) cfgNamesStr += ", ";
            cfgNamesStr += configuredNames[i];
        }
        if (cfgNamesStr.empty())
            cfgNamesStr = "(None)";

        handler->PSendSysMessage("--- Global Scaling Follow Status ---");
        handler->PSendSysMessage("Named Player -> {} | Active: {} | Source: {}",
            followEnable ? "ON" : "OFF",
            (activeLvl > 0 && !trackedName.empty()) ? (trackedName + " (Lv " + std::to_string(activeLvl) + ")") : "None (Offline)",
            isManual ? "Manual (.gscaling follow)" : "Config");
        handler->PSendSysMessage("  Configured Names: {}", cfgNamesStr);
        handler->PSendSysMessage("  Scope -> OW: {} | Dun: {} | Raid: {} | OnlyAroundPlayer: {} ({:.0f} yd) | OfflineFallback: {}",
            followOW ? "YES" : "NO",
            followDun ? "YES" : "NO",
            followRaid ? "YES" : "NO",
            followOnlyAround ? "YES" : "NO",
            followRadius,
            followFallback ? "Fixed BaseLevel" : "Pause Scaling");
        handler->PSendSysMessage("Instance Leader -> {} | Dun: {} | Raid: {} | PriorityOverNamed: {}",
            instLeaderEnable ? "ON" : "OFF",
            instLeaderDun ? "YES" : "NO",
            instLeaderRaid ? "YES" : "NO",
            instLeaderPrio ? "YES" : "NO");

        if (caller && caller->FindMap())
        {
            uint32 instLvl = 0;
            std::string instName;
            if (GlobalScaleConfig::ResolveInstanceLeaderLevel(caller->FindMap(), instLvl, instName, false))
                handler->PSendSysMessage("  Current Instance Leader -> {} (Lv {})", instName, instLvl);
        }

        handler->PSendSysMessage("Usage: .gscaling follow <me|PlayerName|off|leader [on|off]|status>");
        return true;
    }

    std::string rawArg = TrimCopy(*targetArg);
    std::string lowerArg = ToLowerCopy(rawArg);

    if (lowerArg == "leader")
    {
        bool newState = false;
        {
            std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
            if (stateArg)
            {
                std::string sArg = ToLowerCopy(TrimCopy(*stateArg));
                if (sArg == "on" || sArg == "1" || sArg == "true")
                    GlobalScaleConfig::FollowInstanceLeaderEnable = true;
                else if (sArg == "off" || sArg == "0" || sArg == "false")
                    GlobalScaleConfig::FollowInstanceLeaderEnable = false;
                else
                {
                    handler->PSendSysMessage("Usage: .gscaling follow leader [on|off]");
                    return false;
                }
            }
            else
            {
                GlobalScaleConfig::FollowInstanceLeaderEnable = !GlobalScaleConfig::FollowInstanceLeaderEnable;
            }
            newState = GlobalScaleConfig::FollowInstanceLeaderEnable;
        }

        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

        uint32 updated = 0;
        if (caller && caller->FindMap())
        {
            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(caller->FindMap(), isDungeon, isRaid, isBattleground);
            if (isDungeon || isRaid)
                updated = GlobalScaleConfig::RefreshCreaturesInRange(caller, 5000.0f, false);
        }

        handler->PSendSysMessage("Follow-Instance-Leader scaling is now: {} (Updated {} creatures in current instance).",
            newState ? "ON" : "OFF", updated);
        GlobalScaleConfig::BroadcastAddonStateToAll();
        return true;
    }

    if (lowerArg == "off" || lowerArg == "0" || lowerArg == "disable" || lowerArg == "stop")
    {
        float refreshDist = 150.0f;
        {
            std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
            GlobalScaleConfig::FollowPlayerEnable = false;
            refreshDist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);
        }

        GlobalScaleConfig::ClearTrackedPlayer(true);

        uint32 updated = 0;
        if (caller)
        {
            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(caller->FindMap(), isDungeon, isRaid, isBattleground);
            float dist = (isDungeon || isRaid || isBattleground) ? 5000.0f : refreshDist;
            updated = GlobalScaleConfig::RefreshCreaturesInRange(caller, dist, false);
        }

        handler->PSendSysMessage("Follow-Player scaling is now OFF (reverted to fixed BaseLevels / Instance Leader if enabled). Updated {} nearby creatures.", updated);
        GlobalScaleConfig::BroadcastAddonStateToAll();
        return true;
    }

    Player* targetPlayer = nullptr;
    if (lowerArg == "me")
    {
        if (!caller)
        {
            handler->PSendSysMessage("'.gscaling follow me' must be run in-game by a player.");
            return false;
        }
        targetPlayer = caller;
    }
    else
    {
        targetPlayer = ObjectAccessor::FindPlayerByName(rawArg, false);
        if (!targetPlayer || !targetPlayer->IsInWorld())
        {
            handler->PSendSysMessage("Player '{}' is not online or not in world.", rawArg);
            return false;
        }
    }

    float refreshDist = 200.0f;
    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::FollowPlayerEnable = true;
        refreshDist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);
    }

    GlobalScaleConfig::SetTrackedPlayer(targetPlayer, true);

    uint32 updated = 0;
    if (caller && caller->FindMap())
    {
        bool isDungeon = false, isRaid = false, isBattleground = false;
        GlobalScaleConfig::GetMapEnv(caller->FindMap(), isDungeon, isRaid, isBattleground);
        float dist = (isDungeon || isRaid || isBattleground) ? 5000.0f : refreshDist;
        updated = GlobalScaleConfig::RefreshCreaturesInRange(caller, dist, false);
    }

    // If targeting another player on a different map, schedule the refresh safely on their own map thread
    if (targetPlayer != caller && targetPlayer->FindMap() && (!caller || targetPlayer->FindMap() != caller->FindMap()))
    {
        targetPlayer->m_Events.AddEvent(new GlobalScalingBasicEvent(
            [targetPlayer, refreshDist]()
            {
                if (!targetPlayer || !targetPlayer->IsInWorld()) return;
                Map* tMap = targetPlayer->FindMap();
                if (!tMap) return;
                bool isDungeon = false, isRaid = false, isBattleground = false;
                GlobalScaleConfig::GetMapEnv(tMap, isDungeon, isRaid, isBattleground);
                float dist = (isDungeon || isRaid || isBattleground) ? 5000.0f : refreshDist;
                GlobalScaleConfig::RefreshCreaturesInRange(targetPlayer, dist, false);
            }
        ), targetPlayer->m_Events.CalculateTime(200));
    }

    handler->PSendSysMessage("Global Scaling is now following {} (Level {}). Updated {} nearby creatures.",
        targetPlayer->GetName(), targetPlayer->GetLevel(), updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandlePromoteTrashCommand(ChatHandler* handler, Optional<std::string> stateArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    bool newState = false;
    float dist = 150.0f;

    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        if (stateArg)
        {
            std::string arg = ToLowerCopy(*stateArg);
            if (arg == "on" || arg == "1" || arg == "true")
                GlobalScaleConfig::DynamicRankPromoteNormalToElite = true;
            else if (arg == "off" || arg == "0" || arg == "false")
                GlobalScaleConfig::DynamicRankPromoteNormalToElite = false;
            else
            {
                handler->PSendSysMessage("Usage: .gscaling promote trash [on|off]");
                return false;
            }
        }
        else
        {
            GlobalScaleConfig::DynamicRankPromoteNormalToElite = !GlobalScaleConfig::DynamicRankPromoteNormalToElite;
        }

        newState = GlobalScaleConfig::DynamicRankPromoteNormalToElite;
        if (newState)
            GlobalScaleConfig::DynamicRankEnable = true;
        else if (!GlobalScaleConfig::DynamicRankPromoteEliteToBoss)
            GlobalScaleConfig::DynamicRankEnable = false;

        dist = GlobalScaleConfig::UpdateDistance;
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

    uint32 updated = 0;
    if (Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        updated = GlobalScaleConfig::RefreshCreaturesInRange(player, dist, true);

    handler->PSendSysMessage("Overworld Promote Trash -> Elite is now: {} (Updated {} nearby creatures).",
        newState ? "ON" : "OFF", updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandlePromoteEliteCommand(ChatHandler* handler, Optional<std::string> stateArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    bool newState = false;
    float dist = 150.0f;

    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        if (stateArg)
        {
            std::string arg = ToLowerCopy(*stateArg);
            if (arg == "on" || arg == "1" || arg == "true")
                GlobalScaleConfig::DynamicRankPromoteEliteToBoss = true;
            else if (arg == "off" || arg == "0" || arg == "false")
                GlobalScaleConfig::DynamicRankPromoteEliteToBoss = false;
            else
            {
                handler->PSendSysMessage("Usage: .gscaling promote elite [on|off]");
                return false;
            }
        }
        else
        {
            GlobalScaleConfig::DynamicRankPromoteEliteToBoss = !GlobalScaleConfig::DynamicRankPromoteEliteToBoss;
        }

        newState = GlobalScaleConfig::DynamicRankPromoteEliteToBoss;
        if (newState)
            GlobalScaleConfig::DynamicRankEnable = true;
        else if (!GlobalScaleConfig::DynamicRankPromoteNormalToElite)
            GlobalScaleConfig::DynamicRankEnable = false;

        dist = GlobalScaleConfig::UpdateDistance;
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

    uint32 updated = 0;
    if (Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        updated = GlobalScaleConfig::RefreshCreaturesInRange(player, dist, true);

    handler->PSendSysMessage("Overworld Promote Elite -> Boss is now: {} (Updated {} nearby creatures).",
        newState ? "ON" : "OFF", updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandlePromoteCityCommand(ChatHandler* handler, Optional<std::string> stateArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    bool newState = false;
    float refreshDist = 150.0f;

    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        if (stateArg)
        {
            std::string arg = ToLowerCopy(*stateArg);
            if (arg == "on" || arg == "1" || arg == "true")
                GlobalScaleConfig::DynamicRankAffectCityNPCs = true;
            else if (arg == "off" || arg == "0" || arg == "false")
                GlobalScaleConfig::DynamicRankAffectCityNPCs = false;
            else
            {
                handler->PSendSysMessage("Usage: .gscaling promote city [on|off]");
                return false;
            }
        }
        else
        {
            GlobalScaleConfig::DynamicRankAffectCityNPCs = !GlobalScaleConfig::DynamicRankAffectCityNPCs;
        }

        newState = GlobalScaleConfig::DynamicRankAffectCityNPCs;
        refreshDist = GlobalScaleConfig::UpdateDistance;
        for (GlobalScaleConfig::DynamicRankZone const& z : GlobalScaleConfig::DynamicRankZones)
            refreshDist = std::max(refreshDist, z.Radius);
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

    uint32 updated = 0;
    if (Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        updated = GlobalScaleConfig::RefreshCreaturesInRange(player, refreshDist, true);

    handler->PSendSysMessage("Overworld Dynamic Rank Promotion on City/Faction NPCs is now: {} (Updated {} nearby creatures).",
        newState ? "ON" : "OFF", updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandlePromoteAreaCommand(ChatHandler* handler, Optional<float> radiusArg, Optional<std::string> modeArg)
{
    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    if (!player)
    {
        handler->PSendSysMessage("This command must be run in-game by a player.");
        return true;
    }

    Map* map = player->FindMap();
    if (!map)
        return false;

    GlobalScaleConfig::EnsureConfigLoaded();

    uint32 mapId = map->GetId();
    bool isDungeon = false, isRaid = false, isBattleground = false;
    GlobalScaleConfig::GetMapEnv(map, isDungeon, isRaid, isBattleground);

    float radius = 150.0f;
    bool affectDungeons = false;
    bool affectRaids = false;
    bool affectBattlegrounds = false;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        radius = radiusArg ? std::clamp(*radiusArg, 10.0f, 1000.0f) : GlobalScaleConfig::DynamicRankDefaultRadius;
        affectDungeons = GlobalScaleConfig::DynamicRankAffectDungeons;
        affectRaids = GlobalScaleConfig::DynamicRankAffectRaids;
        affectBattlegrounds = GlobalScaleConfig::DynamicRankAffectBattlegroundsAndArena;
    }

    if (isDungeon && !affectDungeons)
    {
        handler->PSendSysMessage("Dynamic Rank Promotion is disabled inside dungeons (set GlobalScaling.Overworld.DynamicRank.AffectDungeons = 1 to allow).");
        return false;
    }

    if (isRaid && !affectRaids)
    {
        handler->PSendSysMessage("Dynamic Rank Promotion is disabled inside raids (set GlobalScaling.Overworld.DynamicRank.AffectRaids = 1 to allow).");
        return false;
    }

    if (isBattleground && !affectBattlegrounds)
    {
        handler->PSendSysMessage("Dynamic Rank Promotion is disabled inside battlegrounds/arenas (set GlobalScaling.Overworld.DynamicRank.AffectBattlegroundsAndArena = 1 to allow).");
        return false;
    }

    bool promoteTrash = true;
    bool promoteElite = true;
    std::string modeLabel = "both (Trash->Elite & Elite->Boss)";

    if (modeArg)
    {
        std::string mode = ToLowerCopy(*modeArg);
        if (mode == "trash" || mode == "normal" || mode == "dungeon")
        {
            promoteTrash = true;
            promoteElite = false;
            modeLabel = "trash (Trash->Elite only)";
        }
        else if (mode == "elite" || mode == "boss")
        {
            promoteTrash = false;
            promoteElite = true;
            modeLabel = "elite (Elite->Boss only)";
        }
        else if (mode == "both" || mode == "raid" || mode == "all")
        {
            promoteTrash = true;
            promoteElite = true;
            modeLabel = "both (Trash->Elite & Elite->Boss)";
        }
        else
        {
            handler->PSendSysMessage("Usage: .gscaling promote area [radius] [trash|elite|both]");
            return false;
        }
    }

    GlobalScaleConfig::DynamicRankZone zone;
    zone.MapId = mapId;
    zone.X = player->GetPositionX();
    zone.Y = player->GetPositionY();
    zone.Radius = radius;
    zone.PromoteNormalToElite = promoteTrash;
    zone.PromoteEliteToBoss = promoteElite;

    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::DynamicRankZones.push_back(zone);
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

    uint32 updated = GlobalScaleConfig::RefreshCreaturesInRange(player, radius, true);
    handler->PSendSysMessage("Created Dynamic Overworld Zone (Map {}, Radius {:.0f} yd, Mode: {}). Updated {} creatures.",
        mapId, radius, modeLabel, updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandlePromoteClearCommand(ChatHandler* handler)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    float refreshDist = 150.0f;
    size_t clearedZones = 0;

    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        refreshDist = GlobalScaleConfig::UpdateDistance;
        for (GlobalScaleConfig::DynamicRankZone const& z : GlobalScaleConfig::DynamicRankZones)
            refreshDist = std::max(refreshDist, z.Radius);

        clearedZones = GlobalScaleConfig::DynamicRankZones.size();
        GlobalScaleConfig::DynamicRankZones.clear();
        GlobalScaleConfig::DynamicRankEnable = false;
        GlobalScaleConfig::DynamicRankPromoteNormalToElite = false;
        GlobalScaleConfig::DynamicRankPromoteEliteToBoss = false;
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);

    uint32 updated = 0;
    if (Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
    {
        if (Map* map = player->FindMap())
            GlobalScaleConfig::RevertAllVisualRanksOnMap(map);

        updated = GlobalScaleConfig::RefreshCreaturesInRange(player, refreshDist, true);
    }

    handler->PSendSysMessage("Cleared {} dynamic rank area(s) and disabled global Overworld promotion. Reverted {} nearby creatures.",
        clearedZones, updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandlePromoteStatusCommand(ChatHandler* handler)
{
    GlobalScaleConfig::EnsureConfigLoaded();

    bool dynEnable, dynTrash, dynElite, dynCity, dynDungeons, dynRaids, dynBgs;
    std::vector<GlobalScaleConfig::DynamicRankZone> zonesCopy;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        dynEnable = GlobalScaleConfig::DynamicRankEnable;
        dynTrash = GlobalScaleConfig::DynamicRankPromoteNormalToElite;
        dynElite = GlobalScaleConfig::DynamicRankPromoteEliteToBoss;
        dynCity = GlobalScaleConfig::DynamicRankAffectCityNPCs;
        dynDungeons = GlobalScaleConfig::DynamicRankAffectDungeons;
        dynRaids = GlobalScaleConfig::DynamicRankAffectRaids;
        dynBgs = GlobalScaleConfig::DynamicRankAffectBattlegroundsAndArena;
        zonesCopy = GlobalScaleConfig::DynamicRankZones;
    }

    handler->PSendSysMessage("--- Overworld Dynamic Rank Promotion Status ---");
    handler->PSendSysMessage("Global Overworld -> {} | Trash->Elite: {} | Elite->Boss: {} | City NPCs: {} | Dungeons: {} | Raids: {} | BGs/Arena: {}",
        dynEnable ? "ENABLED" : "DISABLED",
        dynTrash ? "ON" : "OFF",
        dynElite ? "ON" : "OFF",
        dynCity ? "YES" : "NO",
        dynDungeons ? "YES" : "NO",
        dynRaids ? "YES" : "NO",
        dynBgs ? "YES" : "NO");

    if (zonesCopy.empty())
    {
        handler->PSendSysMessage("Active Dynamic Areas: None");
    }
    else
    {
        handler->PSendSysMessage("Active Dynamic Areas ({}):", zonesCopy.size());
        for (size_t i = 0; i < zonesCopy.size(); ++i)
        {
            auto const& z = zonesCopy[i];
            handler->PSendSysMessage("  #{} -> Map {} at ({:.1f}, {:.1f}) Radius {:.0f} yd | Trash->Elite: {} | Elite->Boss: {}",
                i + 1, z.MapId, z.X, z.Y, z.Radius,
                z.PromoteNormalToElite ? "ON" : "OFF",
                z.PromoteEliteToBoss ? "ON" : "OFF");
        }
    }

    return true;
}

bool global_scaling_commandscript::HandleSyncCommand(ChatHandler* handler, Optional<std::string> subArg)
{
    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    if (!player)
        return true;

    bool targetOnly = subArg && (ToLowerCopy(*subArg) == "target");
    Creature* selectedCreature = handler->getSelectedCreature();
    GlobalScaleConfig::RegisterAddonSubscriber(player, selectedCreature, targetOnly);
    return true;
}

bool global_scaling_commandscript::HandleSetCommand(ChatHandler* handler, Optional<std::string> keyArg, Optional<std::string> valArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();

    if (!keyArg)
    {
        handler->PSendSysMessage("Usage: .gscaling set <key> [value]");
        handler->PSendSysMessage("Levels: owlevel, dunlevel, raidlevel, alllevels (0-255)");
        handler->PSendSysMessage("Mults: multgen, multow, multhp, multdmg, multspell, elemmelee, elemweapon, questxpmult, questgoldmult, goldmaxratio");
        handler->PSendSysMessage("Expansions/Ranks: exp0..2hp/dmg/spell, exp0..2spexp, ow0..3hp/dmg/spell, inst0..3hp/dmg/spell");
        handler->PSendSysMessage("Toggles: dungeons, raids, bg, excludemap, questxp, questmaxgold, questvisual, gold, visualrank, sizeow, sizemaps, sizefriendly");
        handler->PSendSysMessage("Follow/Promote: fpow, fpdun, fpraid, fponlyaround, fpradius, fpfallback, ildun, ilraid, ilprio, prdun, prraid, prbg, prradius");
        return true;
    }

    std::string key = ToLowerCopy(TrimCopy(*keyArg));
    std::string valStr = valArg ? TrimCopy(*valArg) : "";
    std::string valLower = ToLowerCopy(valStr);
    std::string valNumStr = valStr;
    std::replace(valNumStr.begin(), valNumStr.end(), ',', '.');

    auto parseBool = [&](bool current, bool& outVal) -> bool
    {
        if (valLower.empty() || valLower == "toggle") { outVal = !current; return true; }
        if (valLower == "1" || valLower == "on" || valLower == "true" || valLower == "yes") { outVal = true; return true; }
        if (valLower == "0" || valLower == "off" || valLower == "false" || valLower == "no") { outVal = false; return true; }
        return false;
    };

    auto parseUInt = [&](uint32 minV, uint32 maxV, uint32& outVal) -> bool
    {
        if (valNumStr.empty()) return false;
        try { outVal = std::clamp<uint32>(static_cast<uint32>(std::stoul(valNumStr)), minV, maxV); return true; }
        catch (...) { return false; }
    };

    auto parseFloat = [&](float minV, float maxV, float& outVal) -> bool
    {
        if (valNumStr.empty()) return false;
        try
        {
            float parsed = std::stof(valNumStr);
            if (!std::isfinite(parsed)) return false;
            outVal = std::clamp(parsed, minV, maxV);
            return true;
        }
        catch (...) { return false; }
    };

    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    Map* curMap = player ? player->FindMap() : nullptr;

    bool needsCreatureRefresh = false;
    bool needsVisualSync = false;
    bool revertAllVisuals = false;
    bool needsQuestRefresh = false;
    float refreshDist = 150.0f;
    std::string msg;

    {
        std::unique_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        refreshDist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);

        struct BoolOpt { char const* Key; char const* Alias; bool* Field; char const* Label; bool Refresh; bool VisSync; bool QuestRef; };
        struct UIntOpt { char const* Key; char const* Alias; uint32* Field; uint32 MinV; uint32 MaxV; char const* Label; bool Refresh; };
        struct FloatOpt { char const* Key; char const* Alias; float* Field; float MinV; float MaxV; char const* Label; bool Refresh; int Prec; };

        static const BoolOpt boolOpts[] = {
            { "dungeons",     "affdun",     &GlobalScaleConfig::AffectDungeons,                        "AffectDungeons",                    true,  true,  false },
            { "raids",        "affraid",    &GlobalScaleConfig::AffectRaids,                           "AffectRaids",                       true,  true,  false },
            { "bg",           "affbg",      &GlobalScaleConfig::AffectBattlegroundsAndArena,           "AffectBattlegroundsAndArena",       true,  true,  false },
            { "questxp",      nullptr,      &GlobalScaleConfig::QuestXPEnable,                         "QuestXP.Enable",                    false, false, true  },
            { "questmaxgold", nullptr,      &GlobalScaleConfig::QuestXPAffectMaxLevel,                 "QuestXP.AffectMaxLevel",            false, false, true  },
            { "questvisual",  nullptr,      &GlobalScaleConfig::QuestXPVisualLevelEnable,              "QuestXP.VisualLevel.Enable",        false, false, true  },
            { "gold",         nullptr,      &GlobalScaleConfig::GoldEnable,                            "Gold.Enable",                       false, false, false },
            { "sizeow",       nullptr,      &GlobalScaleConfig::SizeOverrideOverworldEnable,           "SizeOverride.Overworld.Enable",     true,  false, false },
            { "sizemaps",     nullptr,      &GlobalScaleConfig::SizeOverrideMapsEnable,                "SizeOverride.Maps.Enable",          true,  false, false },
            { "sizefriendly", nullptr,      &GlobalScaleConfig::SizeOverrideAffectFriendlyNPCs,        "SizeOverride.AffectFriendlyNPCs",   true,  false, false },
            { "fpow",         nullptr,      &GlobalScaleConfig::FollowPlayerAffectOverworld,           "FollowPlayer.AffectOverworld",      true,  false, false },
            { "fpdun",        nullptr,      &GlobalScaleConfig::FollowPlayerAffectDungeons,            "FollowPlayer.AffectDungeons",       true,  false, false },
            { "fpraid",       nullptr,      &GlobalScaleConfig::FollowPlayerAffectRaids,               "FollowPlayer.AffectRaids",          true,  false, false },
            { "fponlyaround", nullptr,      &GlobalScaleConfig::FollowPlayerOnlyAroundPlayer,          "FollowPlayer.OnlyAroundPlayer",     true,  false, false },
            { "fpfallback",   nullptr,      &GlobalScaleConfig::FollowPlayerOfflineFallback,           "FollowPlayer.OfflineFallback",      true,  false, false },
            { "ildun",        nullptr,      &GlobalScaleConfig::FollowInstanceLeaderAffectDungeons,    "FollowInstanceLeader.Dungeons",     true,  false, false },
            { "ilraid",       nullptr,      &GlobalScaleConfig::FollowInstanceLeaderAffectRaids,       "FollowInstanceLeader.Raids",        true,  false, false },
            { "ilprio",       nullptr,      &GlobalScaleConfig::FollowInstanceLeaderPriorityOverNamed, "FollowInstanceLeader.Priority",     true,  false, false },
            { "prdun",        nullptr,      &GlobalScaleConfig::DynamicRankAffectDungeons,             "DynamicRank.AffectDungeons",        true,  true,  false },
            { "prraid",       nullptr,      &GlobalScaleConfig::DynamicRankAffectRaids,                "DynamicRank.AffectRaids",           true,  true,  false },
            { "prbg",         nullptr,      &GlobalScaleConfig::DynamicRankAffectBattlegroundsAndArena,"DynamicRank.Battlegrounds",         true,  true,  false },
        };

        static const UIntOpt uintOpts[] = {
            { "owlevel",   "baselevel",    &GlobalScaleConfig::BaseLevel,        0u, 255u, "Overworld BaseLevel", true },
            { "dunlevel",  "dungeonlevel", &GlobalScaleConfig::DungeonBaseLevel, 0u, 255u, "Dungeon BaseLevel",   true },
            { "raidlevel", "raid",         &GlobalScaleConfig::RaidBaseLevel,    0u, 255u, "Raid BaseLevel",      true },
        };

        static const FloatOpt floatOpts[] = {
            { "multgen",       "general",   &GlobalScaleConfig::MultGeneral,              0.05f, 20.0f,   "Mult.General",               true,  2 },
            { "multow",        "overworld", &GlobalScaleConfig::MultOverworld,            0.05f, 20.0f,   "Mult.Overworld",             true,  2 },
            { "multhp",        nullptr,     &GlobalScaleConfig::MultHP,                   0.05f, 20.0f,   "Mult.HP",                    true,  2 },
            { "multdmg",       nullptr,     &GlobalScaleConfig::MultDamage,               0.05f, 20.0f,   "Mult.Damage",                true,  2 },
            { "multspell",     nullptr,     &GlobalScaleConfig::MultSpell,                0.05f, 20.0f,   "Mult.Spell",                 true,  2 },
            { "elemmelee",     nullptr,     &GlobalScaleConfig::ElementalMeleeMult,       0.05f, 5.0f,    "ElementalMeleeMult",         true,  2 },
            { "elemweapon",    nullptr,     &GlobalScaleConfig::ElementalWeaponSpellMult, 0.05f, 5.0f,    "ElementalWeaponSpellMult",   true,  2 },
            { "questxpmult",   nullptr,     &GlobalScaleConfig::QuestXPMult,              0.0f,  20.0f,   "QuestXP.Mult",               false, 2 },
            { "questgoldmult", nullptr,     &GlobalScaleConfig::QuestXPMaxLevelGoldMult,  0.0f,  20.0f,   "QuestXP.MaxLevelGoldMult",   false, 2 },
            { "goldmaxratio",  nullptr,     &GlobalScaleConfig::GoldMaxRatio,             1.0f,  100.0f,  "Gold.MaxRatio",              true,  1 },
            { "fpradius",      nullptr,     &GlobalScaleConfig::FollowPlayerRadius,       20.0f, 1000.0f, "FollowPlayer.Radius",        true,  0 },
            { "prradius",      nullptr,     &GlobalScaleConfig::DynamicRankDefaultRadius, 10.0f, 1000.0f, "DynamicRank.DefaultRadius",  false, 0 },
            { "exp0hp",        nullptr,     &GlobalScaleConfig::ExpansionMult[0].HP,      0.05f, 20.0f,   "Expansion.Vanilla.HP",       true,  2 },
            { "exp0dmg",       nullptr,     &GlobalScaleConfig::ExpansionMult[0].Damage,  0.05f, 20.0f,   "Expansion.Vanilla.Damage",   true,  2 },
            { "exp0spell",     nullptr,     &GlobalScaleConfig::ExpansionMult[0].Spell,   0.05f, 20.0f,   "Expansion.Vanilla.Spell",    true,  2 },
            { "exp1hp",        nullptr,     &GlobalScaleConfig::ExpansionMult[1].HP,      0.05f, 20.0f,   "Expansion.TBC.HP",           true,  2 },
            { "exp1dmg",       nullptr,     &GlobalScaleConfig::ExpansionMult[1].Damage,  0.05f, 20.0f,   "Expansion.TBC.Damage",       true,  2 },
            { "exp1spell",     nullptr,     &GlobalScaleConfig::ExpansionMult[1].Spell,   0.05f, 20.0f,   "Expansion.TBC.Spell",        true,  2 },
            { "exp2hp",        nullptr,     &GlobalScaleConfig::ExpansionMult[2].HP,      0.05f, 20.0f,   "Expansion.WotLK.HP",         true,  2 },
            { "exp2dmg",       nullptr,     &GlobalScaleConfig::ExpansionMult[2].Damage,  0.05f, 20.0f,   "Expansion.WotLK.Damage",     true,  2 },
            { "exp2spell",     nullptr,     &GlobalScaleConfig::ExpansionMult[2].Spell,   0.05f, 20.0f,   "Expansion.WotLK.Spell",      true,  2 },
            { "ow0hp",         nullptr,     &GlobalScaleConfig::OverworldRanks[0].Stats.HP,     0.05f, 50.0f, "Overworld.Normal.HP",     true, 2 },
            { "ow0dmg",        nullptr,     &GlobalScaleConfig::OverworldRanks[0].Stats.Damage, 0.05f, 50.0f, "Overworld.Normal.Damage", true, 2 },
            { "ow0spell",      nullptr,     &GlobalScaleConfig::OverworldRanks[0].Stats.Spell,  0.05f, 50.0f, "Overworld.Normal.Spell",  true, 2 },
            { "ow1hp",         nullptr,     &GlobalScaleConfig::OverworldRanks[1].Stats.HP,     0.05f, 50.0f, "Overworld.Elite.HP",      true, 2 },
            { "ow1dmg",        nullptr,     &GlobalScaleConfig::OverworldRanks[1].Stats.Damage, 0.05f, 50.0f, "Overworld.Elite.Damage",  true, 2 },
            { "ow1spell",      nullptr,     &GlobalScaleConfig::OverworldRanks[1].Stats.Spell,  0.05f, 50.0f, "Overworld.Elite.Spell",   true, 2 },
            { "ow2hp",         nullptr,     &GlobalScaleConfig::OverworldRanks[2].Stats.HP,     0.05f, 50.0f, "Overworld.RareElite.HP",  true, 2 },
            { "ow2dmg",        nullptr,     &GlobalScaleConfig::OverworldRanks[2].Stats.Damage, 0.05f, 50.0f, "Overworld.RareElite.Dmg", true, 2 },
            { "ow2spell",      nullptr,     &GlobalScaleConfig::OverworldRanks[2].Stats.Spell,  0.05f, 50.0f, "Overworld.RareElite.Sp",  true, 2 },
            { "ow3hp",         nullptr,     &GlobalScaleConfig::OverworldRanks[3].Stats.HP,     0.05f, 50.0f, "Overworld.Boss.HP",       true, 2 },
            { "ow3dmg",        nullptr,     &GlobalScaleConfig::OverworldRanks[3].Stats.Damage, 0.05f, 50.0f, "Overworld.Boss.Damage",   true, 2 },
            { "ow3spell",      nullptr,     &GlobalScaleConfig::OverworldRanks[3].Stats.Spell,  0.05f, 50.0f, "Overworld.Boss.Spell",    true, 2 },
        };

        bool handled = false;
        for (auto const& o : boolOpts)
        {
            if (key == o.Key || (o.Alias && key == o.Alias))
            {
                bool b = false;
                if (!parseBool(*o.Field, b)) { handler->PSendSysMessage("Expected on/off/toggle."); return false; }
                *o.Field = b;
                needsCreatureRefresh = o.Refresh;
                needsVisualSync = o.VisSync;
                needsQuestRefresh = o.QuestRef;
                msg = std::string(o.Label) + " is now " + (b ? "ON" : "OFF");
                handled = true;
                break;
            }
        }
        if (!handled)
        {
            if (key == "ow") key = "owlevel";
            else if (key == "dun") key = "dunlevel";
            for (auto const& o : uintOpts)
            {
                if (key == o.Key || (o.Alias && key == o.Alias))
                {
                    uint32 v = *o.Field;
                    if (!parseUInt(o.MinV, o.MaxV, v)) { handler->PSendSysMessage("Invalid value (expected {}-{}).", o.MinV, o.MaxV); return false; }
                    *o.Field = v;
                    needsCreatureRefresh = o.Refresh;
                    msg = std::string(o.Label) + " set to " + std::to_string(v) + (v == 0 ? " (Native)" : "");
                    handled = true;
                    break;
                }
            }
        }
        if (!handled)
        {
            for (auto const& o : floatOpts)
            {
                if (key == o.Key || (o.Alias && key == o.Alias))
                {
                    float v = *o.Field;
                    if (!parseFloat(o.MinV, o.MaxV, v)) { handler->PSendSysMessage("Invalid value (expected {:.2f}-{:.2f}).", o.MinV, o.MaxV); return false; }
                    *o.Field = v;
                    if (key == "ow0spell") { GlobalScaleConfig::OverworldRanks[0].Stats.DoT = v; GlobalScaleConfig::OverworldRanks[0].Stats.Heal = v; }
                    else if (key == "ow1spell") { GlobalScaleConfig::OverworldRanks[1].Stats.DoT = v; GlobalScaleConfig::OverworldRanks[1].Stats.Heal = v; }
                    else if (key == "ow2spell") { GlobalScaleConfig::OverworldRanks[2].Stats.DoT = v; GlobalScaleConfig::OverworldRanks[2].Stats.Heal = v; }
                    else if (key == "ow3spell") { GlobalScaleConfig::OverworldRanks[3].Stats.DoT = v; GlobalScaleConfig::OverworldRanks[3].Stats.Heal = v; }
                    else if (key == "exp0spell") { GlobalScaleConfig::ExpansionMult[0].DoT = v; GlobalScaleConfig::ExpansionMult[0].Heal = v; }
                    else if (key == "exp1spell") { GlobalScaleConfig::ExpansionMult[1].DoT = v; GlobalScaleConfig::ExpansionMult[1].Heal = v; }
                    else if (key == "exp2spell") { GlobalScaleConfig::ExpansionMult[2].DoT = v; GlobalScaleConfig::ExpansionMult[2].Heal = v; }
                    if (key == "fpradius") refreshDist = std::max(refreshDist, v);
                    needsCreatureRefresh = o.Refresh;
                    std::ostringstream oss; oss << std::fixed << std::setprecision(o.Prec) << o.Label << " set to " << v;
                    msg = oss.str();
                    handled = true;
                    break;
                }
            }
        }
        if (!handled && (key == "alllevels" || key == "levels"))
        {
            uint32 v = 80;
            if (!parseUInt(0u, 255u, v)) { handler->PSendSysMessage("Invalid level (expected 0-255)."); return false; }
            GlobalScaleConfig::BaseLevel = v;
            GlobalScaleConfig::DungeonBaseLevel = v;
            GlobalScaleConfig::RaidBaseLevel = v;
            needsCreatureRefresh = true;
            msg = "All Fixed BaseLevels set to " + std::to_string(v) + (v == 0 ? " (Native)" : "");
            handled = true;
        }
        if (!handled && (key == "visualrank" || key == "portraits"))
        {
            bool b = false;
            if (!parseBool(GlobalScaleConfig::VisualRankUpdateEnable, b)) { handler->PSendSysMessage("Expected on/off/toggle."); return false; }
            GlobalScaleConfig::VisualRankUpdateEnable = b;
            needsCreatureRefresh = true;
            needsVisualSync = b;
            revertAllVisuals = !b;
            msg = std::string("VisualRankUpdate.Enable is now ") + (b ? "ON" : "OFF");
            handled = true;
        }
        if (!handled && key == "excludemap")
        {
            uint32 mId = 0u;
            if (!valNumStr.empty()) { if (!parseUInt(0u, 99999u, mId)) return false; }
            else if (curMap) mId = curMap->GetId();
            else { handler->PSendSysMessage("Specify a Map ID or run in-game."); return false; }
            bool nowExcl = false;
            if (GlobalScaleConfig::ExcludedMaps.count(mId) > 0) GlobalScaleConfig::ExcludedMaps.erase(mId);
            else { GlobalScaleConfig::ExcludedMaps.insert(mId); nowExcl = true; }
            needsCreatureRefresh = true;
            needsVisualSync = true;
            msg = "Map " + std::to_string(mId) + (nowExcl ? " excluded from Global Scaling" : " re-enabled for Global Scaling");
            handled = true;
        }
        if (!handled && (key == "exp0spexp" || key == "exp1spexp" || key == "exp2spexp"))
        {
            int idx = (key == "exp0spexp") ? 0 : ((key == "exp1spexp") ? 1 : 2);
            float v = 1.0f;
            if (!parseFloat(0.20f, 3.00f, v)) { handler->PSendSysMessage("Invalid exponent (expected 0.20-3.00)."); return false; }
            GlobalScaleConfig::ExpansionExponents[idx] = { v, v, v };
            needsCreatureRefresh = true;
            std::ostringstream oss; oss << std::fixed << std::setprecision(2) << "Expansion " << idx << " Spell/Heal/DoT Exponent set to " << v;
            msg = oss.str();
            handled = true;
        }
        if (!handled && key.rfind("inst", 0) == 0 && key.size() >= 7 && curMap)
        {
            bool isDun = false, isRaid = false, isBG = false;
            GlobalScaleConfig::GetMapEnv(curMap, isDun, isRaid, isBG);
            if (!isDun && !isRaid)
            {
                handler->PSendSysMessage("Must be inside a Dungeon or Raid to tune current instance rank multipliers.");
                return false;
            }
            char rankCh = key[4];
            std::string statPart = key.substr(5);
            float v = 1.0f;
            if (!parseFloat(0.05f, 50.0f, v)) { handler->PSendSysMessage("Invalid multiplier (expected 0.05-50.0)."); return false; }
            uint32 mapId = curMap->GetId();
            uint32 diff  = static_cast<uint32>(curMap->GetSpawnMode());
            uint64 k = (static_cast<uint64>(mapId) << 32) | static_cast<uint64>(diff);
            auto itI = GlobalScaleConfig::CustomInstanceMaps.find(k);
            if (itI == GlobalScaleConfig::CustomInstanceMaps.end())
            {
                auto it0 = GlobalScaleConfig::CustomInstanceMaps.find((static_cast<uint64>(mapId) << 32) | 0ULL);
                if (it0 != GlobalScaleConfig::CustomInstanceMaps.end()) GlobalScaleConfig::CustomInstanceMaps[k] = it0->second;
                else GlobalScaleConfig::CustomInstanceMaps[k] = GlobalScaleConfig::InstanceRankData{};
                itI = GlobalScaleConfig::CustomInstanceMaps.find(k);
            }
            GlobalScaleConfig::RankData* rd = nullptr;
            if (rankCh == '0') rd = &itI->second.Trash;
            else if (rankCh == '1') rd = &itI->second.Commander;
            else if (rankCh == '2') rd = &itI->second.BossNonSkull;
            else if (rankCh == '3') rd = &itI->second.BossSkull;
            if (rd)
            {
                if (statPart == "hp") { rd->Stats.HP = v; handled = true; }
                else if (statPart == "dmg") { rd->Stats.Damage = v; handled = true; }
                else if (statPart == "spell") { rd->Stats.Spell = v; rd->Stats.DoT = v; rd->Stats.Heal = v; handled = true; }
                if (handled)
                {
                    needsCreatureRefresh = true;
                    std::ostringstream oss; oss << std::fixed << std::setprecision(2) << "Instance (" << mapId << "." << diff << ") Rank " << rankCh << " " << statPart << " set to " << v << "x";
                    msg = oss.str();
                }
            }
        }
        if (!handled)
        {
            handler->PSendSysMessage("Unknown setting '{}'. Run '.gscaling set' with no arguments to see all keys.", key);
            return false;
        }
    }

    if (needsCreatureRefresh)
    {
        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
        if (player && curMap)
        {
            if (revertAllVisuals)
                GlobalScaleConfig::RevertAllVisualRanksOnMap(curMap);

            bool isDungeon = false, isRaid = false, isBattleground = false;
            GlobalScaleConfig::GetMapEnv(curMap, isDungeon, isRaid, isBattleground);
            float distance = (isDungeon || isRaid || isBattleground) ? 5000.0f : refreshDist;
            uint32 updated = GlobalScaleConfig::RefreshCreaturesInRange(player, distance, needsVisualSync);
            msg += " (Updated " + std::to_string(updated) + " creatures).";
        }
    }

    if (needsQuestRefresh && player && player->PlayerTalkClass)
    {
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            if (uint32 questId = player->GetQuestSlotQuestId(slot))
                if (Quest const* q = sObjectMgr->GetQuestTemplate(questId))
                    player->PlayerTalkClass->SendQuestQueryResponse(q);
        }
    }

    handler->PSendSysMessage("Global Scaling: {}", msg);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    if (player)
        if (Creature* sel = handler->getSelectedCreature())
            if (GlobalScaleConfig::IsAddonSubscriber(player))
                GlobalScaleConfig::SendAddonTargetSync(player, sel);
    return true;
}

bool global_scaling_commandscript::HandlePresetCommand(ChatHandler* handler, Optional<std::string> presetArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    if (!presetArg)
    {
        handler->PSendSysMessage("Usage: .gscaling preset <solo_leveling|solo_endgame|group80|leader|hardcore|blizzlike>");
        return true;
    }

    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    std::string p = ToLowerCopy(TrimCopy(*presetArg));
    std::string label;
    float refreshDist = 200.0f;
    bool followCaller = false;
    bool clearFollow = false;

    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::Enable = true;
        refreshDist = std::max(GlobalScaleConfig::UpdateDistance, GlobalScaleConfig::FollowPlayerRadius);

        if (p == "solo_leveling" || p == "sololevel")
        {
            GlobalScaleConfig::FollowPlayerEnable = true;
            GlobalScaleConfig::FollowPlayerAffectOverworld = true;
            GlobalScaleConfig::FollowPlayerAffectDungeons = true;
            GlobalScaleConfig::FollowInstanceLeaderEnable = false;
            GlobalScaleConfig::QuestXPEnable = true;
            GlobalScaleConfig::GoldEnable = true;
            GlobalScaleConfig::MultGeneral = 1.0f;
            GlobalScaleConfig::MultHP = 0.75f;
            GlobalScaleConfig::MultDamage = 0.85f;
            GlobalScaleConfig::MultSpell = 0.85f;
            followCaller = true;
            label = "Solo Leveling (Follow Me + QuestXP + 0.75x HP / 0.85x Dmg)";
        }
        else if (p == "solo_endgame" || p == "solo80")
        {
            GlobalScaleConfig::BaseLevel = 80;
            GlobalScaleConfig::DungeonBaseLevel = 80;
            GlobalScaleConfig::RaidBaseLevel = 80;
            GlobalScaleConfig::FollowPlayerEnable = false;
            GlobalScaleConfig::FollowInstanceLeaderEnable = false;
            GlobalScaleConfig::MultGeneral = 1.0f;
            GlobalScaleConfig::MultHP = 0.60f;
            GlobalScaleConfig::MultDamage = 0.75f;
            GlobalScaleConfig::MultSpell = 0.75f;
            clearFollow = true;
            label = "Solo Endgame Lv 80 (0.60x HP / 0.75x Dmg & Spell)";
        }
        else if (p == "group80" || p == "default" || p == "balanced")
        {
            GlobalScaleConfig::BaseLevel = 80;
            GlobalScaleConfig::DungeonBaseLevel = 80;
            GlobalScaleConfig::RaidBaseLevel = 80;
            GlobalScaleConfig::FollowPlayerEnable = false;
            GlobalScaleConfig::FollowInstanceLeaderEnable = false;
            GlobalScaleConfig::MultGeneral = 1.0f;
            GlobalScaleConfig::MultOverworld = 1.0f;
            GlobalScaleConfig::MultHP = 1.0f;
            GlobalScaleConfig::MultDamage = 1.0f;
            GlobalScaleConfig::MultSpell = 1.0f;
            clearFollow = true;
            label = "Group / Bots Lv 80 (Standard 1.0x Baseline)";
        }
        else if (p == "leader" || p == "dynamic")
        {
            GlobalScaleConfig::FollowInstanceLeaderEnable = true;
            GlobalScaleConfig::FollowInstanceLeaderAffectDungeons = true;
            GlobalScaleConfig::FollowInstanceLeaderAffectRaids = true;
            GlobalScaleConfig::QuestXPEnable = true;
            GlobalScaleConfig::MultGeneral = 1.0f;
            GlobalScaleConfig::MultHP = 1.0f;
            GlobalScaleConfig::MultDamage = 1.0f;
            GlobalScaleConfig::MultSpell = 1.0f;
            label = "Dynamic Group (Follow Instance Leader + QuestXP + 1.0x)";
        }
        else if (p == "hardcore" || p == "hardmode")
        {
            GlobalScaleConfig::BaseLevel = 80;
            GlobalScaleConfig::DungeonBaseLevel = 80;
            GlobalScaleConfig::RaidBaseLevel = 80;
            GlobalScaleConfig::MultGeneral = 1.0f;
            GlobalScaleConfig::MultHP = 1.50f;
            GlobalScaleConfig::MultDamage = 1.35f;
            GlobalScaleConfig::MultSpell = 1.35f;
            label = "Hardcore Raid (+50% HP, +35% Damage & Spells)";
        }
        else if (p == "blizzlike" || p == "native")
        {
            GlobalScaleConfig::BaseLevel = 0;
            GlobalScaleConfig::DungeonBaseLevel = 0;
            GlobalScaleConfig::RaidBaseLevel = 0;
            GlobalScaleConfig::FollowPlayerEnable = false;
            GlobalScaleConfig::FollowInstanceLeaderEnable = false;
            GlobalScaleConfig::MultGeneral = 1.0f;
            GlobalScaleConfig::MultOverworld = 1.0f;
            GlobalScaleConfig::MultHP = 1.0f;
            GlobalScaleConfig::MultDamage = 1.0f;
            GlobalScaleConfig::MultSpell = 1.0f;
            clearFollow = true;
            label = "Native Blizzlike (Base Level 0, All Multipliers 1.0x)";
        }
        else
        {
            handler->PSendSysMessage("Unknown preset '{}'. Use: solo_leveling, solo_endgame, group80, leader, hardcore, blizzlike.", p);
            return false;
        }
    }

    if (followCaller && player) GlobalScaleConfig::SetTrackedPlayer(player, true);
    else if (clearFollow) GlobalScaleConfig::ClearTrackedPlayer(true);

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
    uint32 updated = 0;
    if (player && player->FindMap())
    {
        bool isDun = false, isRaid = false, isBG = false;
        GlobalScaleConfig::GetMapEnv(player->FindMap(), isDun, isRaid, isBG);
        updated = GlobalScaleConfig::RefreshCreaturesInRange(player, (isDun || isRaid || isBG) ? 5000.0f : refreshDist, true);
    }

    handler->PSendSysMessage("Global Scaling Preset Applied -> {} (Updated {} creatures).", label, updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandleSizeOverworldCommand(ChatHandler* handler, Optional<std::string> mapArg, Optional<float> trashArg, Optional<float> eliteArg, Optional<float> rareEliteArg, Optional<float> rareArg, Optional<float> bossArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    if (!mapArg || !trashArg)
    {
        handler->PSendSysMessage("Usage: .gscaling size ow <0|1|530|571|all> <trash> [elite] [rareElite] [rare] [boss]");
        return true;
    }

    std::string mStr = ToLowerCopy(TrimCopy(*mapArg));
    float t  = std::clamp(*trashArg, 0.25f, 5.0f);
    float el = eliteArg     ? std::clamp(*eliteArg,     0.25f, 5.0f) : t;
    float re = rareEliteArg ? std::clamp(*rareEliteArg, 0.25f, 5.0f) : el;
    float ra = rareArg      ? std::clamp(*rareArg,      0.25f, 5.0f) : re;
    float bo = bossArg      ? std::clamp(*bossArg,      0.25f, 5.0f) : el;

    std::vector<uint32> targets;
    if (mStr == "all") targets = { 0u, 1u, 530u, 571u };
    else
    {
        try { targets.push_back(static_cast<uint32>(std::stoul(mStr))); }
        catch (...) { handler->PSendSysMessage("Invalid continent map '{}'. Use 0, 1, 530, 571, or all.", mStr); return false; }
    }

    float refreshDist = 150.0f;
    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::SizeOverrideOverworldEnable = true;
        for (uint32 mId : targets)
            GlobalScaleConfig::SizeOverrideOverworld[mId] = { t, el, re, ra, bo };
        refreshDist = GlobalScaleConfig::UpdateDistance;
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
    uint32 updated = 0;
    if (Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        updated = GlobalScaleConfig::RefreshCreaturesInRange(p, refreshDist, false);

    handler->PSendSysMessage("Overworld Size Override ({}) -> Trash {:.2f} | Elite {:.2f} | RareElite {:.2f} | Rare {:.2f} | Boss {:.2f} (Updated {}).",
        mStr, t, el, re, ra, bo, updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandleSizeMapCommand(ChatHandler* handler, Optional<float> trashArg, Optional<float> bossArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    if (!player || !player->FindMap()) return false;
    if (!trashArg)
    {
        handler->PSendSysMessage("Usage: .gscaling size map <trashScale> [bossScale]");
        return true;
    }

    uint32 mapId = player->FindMap()->GetId();
    float t = std::clamp(*trashArg, 0.25f, 5.0f);
    float b = bossArg ? std::clamp(*bossArg, 0.25f, 5.0f) : t;

    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::SizeOverrideMapsEnable = true;
        GlobalScaleConfig::SizeOverrideMaps[mapId] = { t, b };
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
    uint32 updated = GlobalScaleConfig::RefreshCreaturesInRange(player, 5000.0f, false);
    handler->PSendSysMessage("Instance Map {} Size Override -> Trash {:.2f}x | Boss {:.2f}x (Updated {}).", mapId, t, b, updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandleSizeTargetCommand(ChatHandler* handler, Optional<std::string> scaleArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    Creature* creature = handler->getSelectedCreature();
    if (!creature) { handler->PSendSysMessage("Select a creature first."); return false; }

    uint32 entry = creature->GetEntry();
    std::string raw = scaleArg ? ToLowerCopy(TrimCopy(*scaleArg)) : "";
    if (raw.empty() || raw == "clear" || raw == "reset" || raw == "0")
    {
        {
            std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
            GlobalScaleConfig::SizeOverrideCreatures.erase(entry);
        }
        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
        GlobalScaleConfig::ApplyScalingToCreature(creature, false, false);
        handler->PSendSysMessage("Cleared custom size override on Entry {}.", entry);
    }
    else
    {
        std::replace(raw.begin(), raw.end(), ',', '.');
        float sc = 1.0f;
        try { sc = std::clamp(std::stof(raw), 0.20f, 10.0f); }
        catch (...) { handler->PSendSysMessage("Invalid scale '{}'.", raw); return false; }
        {
            std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
            GlobalScaleConfig::SizeOverrideCreatures[entry] = sc;
        }
        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
        GlobalScaleConfig::ApplyScalingToCreature(creature, false, false);
        handler->PSendSysMessage("Set live size multiplier on Entry {} to {:.2f}x.", entry, sc);
    }

    if (Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        if (GlobalScaleConfig::IsAddonSubscriber(p))
            GlobalScaleConfig::SendAddonTargetSync(p, creature);
    return true;
}

bool global_scaling_commandscript::HandleSizePresetCommand(ChatHandler* handler, Optional<std::string> presetArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    if (!presetArg)
    {
        handler->PSendSysMessage("Usage: .gscaling size preset <blizzlike|heroic|epic|titanic|compact>");
        return true;
    }

    std::string p = ToLowerCopy(TrimCopy(*presetArg));
    float owT = 1.0f, owE = 1.0f, owB = 1.0f, mpT = 1.0f, mpB = 1.0f;
    std::string lbl;
    if (p == "blizzlike" || p == "1")      { owT = 1.0f;  owE = 1.0f;  owB = 1.0f;  mpT = 1.0f;  mpB = 1.0f;  lbl = "Blizzlike (1.0x)"; }
    else if (p == "heroic")                { owT = 1.0f;  owE = 1.4f;  owB = 1.5f;  mpT = 1.25f; mpB = 1.5f;  lbl = "Heroic (1.0x / 1.5x)"; }
    else if (p == "epic")                  { owT = 1.15f; owE = 1.55f; owB = 1.8f;  mpT = 1.4f;  mpB = 1.8f;  lbl = "Epic (1.15x / 1.8x)"; }
    else if (p == "titanic")               { owT = 1.3f;  owE = 1.8f;  owB = 2.2f;  mpT = 1.6f;  mpB = 2.2f;  lbl = "Titanic (1.3x / 2.2x)"; }
    else if (p == "compact" || p == "mini"){ owT = 0.85f; owE = 0.90f; owB = 1.0f;  mpT = 0.85f; mpB = 1.0f;  lbl = "Compact (0.85x / 1.0x)"; }
    else { handler->PSendSysMessage("Unknown size preset '{}'. Use: blizzlike, heroic, epic, titanic, compact.", p); return false; }

    Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
    Map* curMap = player ? player->FindMap() : nullptr;
    float refreshDist = 150.0f;

    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
        GlobalScaleConfig::SizeOverrideOverworldEnable = true;
        GlobalScaleConfig::SizeOverrideMapsEnable = true;
        for (uint32 cid : { 0u, 1u, 530u, 571u })
            GlobalScaleConfig::SizeOverrideOverworld[cid] = { owT, owE, owE, owE, owB };
        if (curMap)
        {
            bool isDun = false, isRaid = false, isBG = false;
            GlobalScaleConfig::GetMapEnv(curMap, isDun, isRaid, isBG);
            if (isDun || isRaid)
                GlobalScaleConfig::SizeOverrideMaps[curMap->GetId()] = { mpT, mpB };
        }
        refreshDist = GlobalScaleConfig::UpdateDistance;
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
    uint32 updated = 0;
    if (player && curMap)
    {
        bool isDun = false, isRaid = false, isBG = false;
        GlobalScaleConfig::GetMapEnv(curMap, isDun, isRaid, isBG);
        updated = GlobalScaleConfig::RefreshCreaturesInRange(player, (isDun || isRaid) ? 5000.0f : refreshDist, false);
    }

    handler->PSendSysMessage("Size Preset Applied -> {} (Updated {} creatures).", lbl, updated);
    GlobalScaleConfig::BroadcastAddonStateToAll();
    return true;
}

bool global_scaling_commandscript::HandleTargetExcludeCommand(ChatHandler* handler, Optional<std::string> stateArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    Creature* creature = handler->getSelectedCreature();
    if (!creature) { handler->PSendSysMessage("Select a creature first."); return false; }

    uint32 entry = creature->GetEntry();
    bool newState = false;
    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
        bool cur = (GlobalScaleConfig::ExcludedCreatures.count(entry) > 0);
        newState = stateArg ? (ToLowerCopy(TrimCopy(*stateArg)) == "1" || ToLowerCopy(TrimCopy(*stateArg)) == "on") : !cur;
        if (newState) GlobalScaleConfig::ExcludedCreatures.insert(entry);
        else GlobalScaleConfig::ExcludedCreatures.erase(entry);
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
    GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);
    handler->PSendSysMessage("Entry {} is now {} Global Scaling.", entry, newState ? "EXCLUDED from" : "INCLUDED in");
    if (Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        if (GlobalScaleConfig::IsAddonSubscriber(p))
            GlobalScaleConfig::SendAddonTargetSync(p, creature);
    return true;
}

bool global_scaling_commandscript::HandleTargetForceBossCommand(ChatHandler* handler, Optional<std::string> stateArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    Creature* creature = handler->getSelectedCreature();
    if (!creature) { handler->PSendSysMessage("Select a creature first."); return false; }

    uint32 entry = creature->GetEntry();
    bool newState = false;
    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
        bool cur = (GlobalScaleConfig::ForceBossCreatures.count(entry) > 0);
        newState = stateArg ? (ToLowerCopy(TrimCopy(*stateArg)) == "1" || ToLowerCopy(TrimCopy(*stateArg)) == "on") : !cur;
        if (newState) GlobalScaleConfig::ForceBossCreatures.insert(entry);
        else GlobalScaleConfig::ForceBossCreatures.erase(entry);
    }

    GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
    GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);
    handler->PSendSysMessage("ForceBoss status on Entry {} is now {}.", entry, newState ? "ON" : "OFF");
    if (Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        if (GlobalScaleConfig::IsAddonSubscriber(p))
            GlobalScaleConfig::SendAddonTargetSync(p, creature);
    return true;
}

bool global_scaling_commandscript::HandleTargetCustomCommand(ChatHandler* handler, Optional<std::string> baseLvlOrClearArg, Optional<float> hpArg, Optional<float> dmgArg, Optional<float> spellArg)
{
    GlobalScaleConfig::EnsureConfigLoaded();
    Creature* creature = handler->getSelectedCreature();
    if (!creature) { handler->PSendSysMessage("Select a creature first."); return false; }

    uint32 entry = creature->GetEntry();
    std::string raw = baseLvlOrClearArg ? ToLowerCopy(TrimCopy(*baseLvlOrClearArg)) : "";
    if (raw.empty() || raw == "clear" || raw == "reset")
    {
        {
            std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
            GlobalScaleConfig::CustomCreatures.erase(entry);
        }
        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
        GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);
        handler->PSendSysMessage("Cleared live CustomCreature override on Entry {}.", entry);
    }
    else
    {
        uint32 baseLvl = 83;
        try { baseLvl = std::clamp<uint32>(static_cast<uint32>(std::stoul(raw)), 1u, 255u); }
        catch (...) { handler->PSendSysMessage("Invalid BaseLevel '{}'.", raw); return false; }
        float hp  = hpArg    ? std::clamp(*hpArg,    0.05f, 100.0f) : 5.0f;
        float dmg = dmgArg   ? std::clamp(*dmgArg,   0.05f, 50.0f)  : 2.0f;
        float sp  = spellArg ? std::clamp(*spellArg, 0.05f, 50.0f)  : dmg;

        GlobalScaleConfig::CustomScaleData cd;
        cd.BaseLevel = baseLvl;
        cd.Stats = { hp, 2.0f, dmg, sp, 1.0f, 1.0f, 2.0f, sp, sp };
        {
            std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::ConfigRWLock);
            GlobalScaleConfig::CustomCreatures[entry] = cd;
        }
        GlobalScaleConfig::ScalingRevision.fetch_add(1, std::memory_order_release);
        GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);
        handler->PSendSysMessage("Applied CustomCreature override on Entry {} (Lv {}, HP {:.2f}x, Dmg {:.2f}x, Spell {:.2f}x).", entry, baseLvl, hp, dmg, sp);
    }

    if (Player* p = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr)
        if (GlobalScaleConfig::IsAddonSubscriber(p))
            GlobalScaleConfig::SendAddonTargetSync(p, creature);
    return true;
}

Global_Scaling_UnitScript::Global_Scaling_UnitScript() : UnitScript("Global_Scaling_UnitScript") { }

void Global_Scaling_UnitScript::OnUnitEnterCombat(Unit* unit, Unit*)
{
    if (!unit) return;
    Creature* creature = unit->ToCreature();
    if (!creature || !creature->IsAlive() || creature->isDead()) return;

    GlobalScaleConfig::EnsureConfigLoaded();

    uint64 guid = creature->GetGUID().GetRawValue();
    bool isEnabled = true;
    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        isEnabled = GlobalScaleConfig::Enable;
    }

    bool isScaled = false;
    bool entryChanged = false;
    bool statsReverted = false;

    {
        std::shared_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        isScaled = (GlobalScaleConfig::scaledCreatures.count(guid) > 0);

        if (isScaled)
        {
            auto itBase = GlobalScaleConfig::creatureBaseStatsCache.find(guid);
            if (itBase != GlobalScaleConfig::creatureBaseStatsCache.end())
            {
                GlobalScaleConfig::CachedBaseStats const& baseStats = itBase->second;

                if (baseStats.Entry != creature->GetCreatureTemplate()->Entry)
                {
                    entryChanged = true;
                }
                else if ((creature->GetMaxHealth() == baseStats.OriginalMaxHealth && baseStats.OriginalMaxHealth != baseStats.ScaledMaxHealth) ||
                         (creature->GetFloatValue(UNIT_FIELD_MINDAMAGE) <= baseStats.MinDmg * 1.05f && baseStats.ScaledMinDmg > baseStats.MinDmg * 1.1f) ||
                         (!creature->IsTrigger() && creature->GetLevel() == baseStats.SpawnLevel && baseStats.SpawnLevel != baseStats.ScaledLevel))
                {
                    statsReverted = true;
                }
            }
        }
    }

    if (entryChanged || statsReverted)
    {
        std::unique_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        GlobalScaleConfig::scaledCreatures.erase(guid);
        isScaled = false;
    }

    if (isEnabled || isScaled)
    {
        GlobalScaleConfig::ApplyScalingToCreature(creature, false, true);
    }

    GlobalScaleConfig::SchedulePeriodicCheck(creature);
}

void Global_Scaling_UnitScript::ModifySpellDamageTaken(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo)
{
    if (!attacker || !target || damage <= 0) return;

    bool isSelfReflected = false;
    if (attacker == target)
    {
        Creature* selfCreature = attacker->ToCreature();
        if (!selfCreature || selfCreature->IsCritter() || !selfCreature->IsInWorld() || !selfCreature->FindMap() ||
            GlobalScaleConfig::IsPlayerOwnedOrControlled(selfCreature) ||
            !GlobalScaleConfig::IsReflectableMagicSpell(spellInfo))
        {
            return;
        }
        isSelfReflected = true;
    }

    bool isPlayerReflected = false;
    Creature* creature = attacker->ToCreature();
    if (!creature)
    {
        if (Unit* owner = attacker->GetCharmerOrOwner())
            creature = owner->ToCreature();
    }

    if (!creature || GlobalScaleConfig::IsPlayerOwnedOrControlled(creature))
    {
        if (spellInfo && GlobalScaleConfig::IsPlayerOwnedOrControlled(attacker) &&
            GlobalScaleConfig::HasPotentialReflectContext(attacker, spellInfo, false)) 
        {
            Creature* targetCreature = target->ToCreature();
            if (targetCreature && !targetCreature->IsCritter() && targetCreature->IsInWorld() && targetCreature->FindMap() &&
                !GlobalScaleConfig::IsPlayerOwnedOrControlled(targetCreature) &&
                GlobalScaleConfig::IsReflectableMagicSpell(spellInfo))
            {
                creature = targetCreature;
                isPlayerReflected = true;
            }
        }

        if (!isPlayerReflected)
            return;
    }

    if (!creature || creature->IsCritter() || !creature->IsInWorld() || !creature->FindMap()) return;

    GlobalScaleConfig::EnsureConfigLoaded();

    bool isEnabled = true;
    bool hasCustomOverride = false;
    float customSpellMult = 1.0f;
    float elementalWeaponSpellMult = 0.38f;

    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        isEnabled = GlobalScaleConfig::Enable;
        elementalWeaponSpellMult = GlobalScaleConfig::ElementalWeaponSpellMult;

        if (isEnabled && spellInfo)
        {
            auto itDmg = GlobalScaleConfig::CustomDamageSpells.find(spellInfo->Id);
            if (itDmg != GlobalScaleConfig::CustomDamageSpells.end())
            {
                customSpellMult = itDmg->second;
                hasCustomOverride = true;
            }
            else
            {
                auto itShield = GlobalScaleConfig::CustomShieldSpells.find(spellInfo->Id);
                if (itShield != GlobalScaleConfig::CustomShieldSpells.end())
                {
                    customSpellMult = itShield->second;
                    hasCustomOverride = true;
                }
                else
                {
                    auto itMelee = GlobalScaleConfig::CustomMeleeSpells.find(spellInfo->Id);
                    if (itMelee != GlobalScaleConfig::CustomMeleeSpells.end())
                    {
                        customSpellMult = itMelee->second;
                        hasCustomOverride = true;
                    }
                }
            }
        }
    }

    if (!isEnabled) return;

    uint64 guid = creature->GetGUID().GetRawValue();
    uint64 currentRevision = GlobalScaleConfig::ScalingRevision.load(std::memory_order_acquire);

    bool isActivelyScaled = false;
    bool needsScaleRefresh = false;
    float intrinsicDmgScale = 1.0f;
    float intrinsicSpellScale = 1.0f;
    float intrinsicCoreSpellScale = 1.0f;
    float scaledMinDmg = 0.0f;
    float rankMult = 1.0f;
    float rankDmgMult = 1.0f;
    uint32 nativeLevel = 1;
    bool isMeleeScaledUp = false;

    auto readCache = [&]()
    {
        std::shared_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        bool inScaledSet = (GlobalScaleConfig::scaledCreatures.count(guid) > 0);
        auto itCache = GlobalScaleConfig::creatureBaseStatsCache.find(guid);
        if (itCache != GlobalScaleConfig::creatureBaseStatsCache.end())
        {
            isActivelyScaled = inScaledSet || (itCache->second.AppliedRevision != 0);
            needsScaleRefresh = !inScaledSet || (itCache->second.AppliedRevision != currentRevision);
            intrinsicDmgScale = itCache->second.IntrinsicDmgScale;
            intrinsicSpellScale = itCache->second.IntrinsicSpellScale;
            intrinsicCoreSpellScale = itCache->second.IntrinsicCoreSpellScale;
            scaledMinDmg = itCache->second.ScaledMinDmg;
            rankMult = itCache->second.CachedSpellMult;
            rankDmgMult = itCache->second.CachedDamageMult;
            nativeLevel = itCache->second.EffectiveNativeLevel;
            isMeleeScaledUp = (itCache->second.ScaledMinDmg > itCache->second.MinDmg * 1.05f);
        }
        else
        {
            isActivelyScaled = false;
            needsScaleRefresh = true;
        }
    };

    readCache();
    if (needsScaleRefresh && creature->IsAlive() && !creature->isDead())
    {
        GlobalScaleConfig::ApplyScalingToCreature(creature, false);
        readCache();
    }

    if (!isActivelyScaled)
        return;

    if (isPlayerReflected && !GlobalScaleConfig::IsConfirmedPlayerReflectedSpell(attacker, creature, spellInfo, nativeLevel))
        return;

    bool isWeaponBasedSpell = false;
    bool usesSpellSchoolForWeaponDmg = false;
    bool isRangedWeaponSchoolSpell = false;
    bool isShieldSchoolSpell = false;
    int32 nativeSpellDmg = 0;
    int32 scaledSpellDmg = 0;
    bool hasRealPointsPerLevel = false;
    bool hasDirectDamageEffect = false;
    bool hasStaticDirectDamage = false;

    if (spellInfo)
    {
        if (!isPlayerReflected && !hasCustomOverride && spellInfo->SpellFamilyName != SPELLFAMILY_GENERIC)
        {
            if (!isSelfReflected && (creature->HasAuraType(SPELL_AURA_REFLECT_SPELLS) || creature->HasAuraType(SPELL_AURA_REFLECT_SPELLS_SCHOOL)))
                return;

            if (nativeLevel < 70 && spellInfo->SpellLevel >= 71)
                return;
        }

        // Physical ranged weapon SCHOOL_DAMAGE (e.g., Throw 10277, Shoot 6660) and Shield attacks
        // (e.g., Shield Slam 8242, Shield Bash) are mitigated by armor like melee hits.
        if (spellInfo->DmgClass == SPELL_DAMAGE_CLASS_RANGED && spellInfo->EquippedItemClass == 2)
        {
            isRangedWeaponSchoolSpell = true;
        }
        else if (spellInfo->EquippedItemClass == 4 && (spellInfo->EquippedItemSubClassMask & (1 << 6)) != 0)
        {
            isShieldSchoolSpell = true;
        }

        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (!hasCustomOverride &&
                (spellInfo->Effects[i].Effect == SPELL_EFFECT_POWER_BURN ||
                 spellInfo->Effects[i].Effect == SPELL_EFFECT_POWER_DRAIN ||
                 spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE_PERCENT ||
                 spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_MANA_LEECH))
            {
                return;
            }

            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL)
            {
                isWeaponBasedSpell = true;
                break;
            }

            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_WEAPON_DAMAGE ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
            {
                isWeaponBasedSpell = true;
                usesSpellSchoolForWeaponDmg = true;
                break;
            }

            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_SCHOOL_DAMAGE ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_ENVIRONMENTAL_DAMAGE ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_HEALTH_LEECH)
            {
                hasDirectDamageEffect = true;

                int32 bp = spellInfo->Effects[i].BasePoints + 1;
                int32 maxBp = spellInfo->Effects[i].BasePoints + static_cast<int32>(spellInfo->Effects[i].DieSides);
                if (spellInfo->Effects[i].BasePoints > 0 || maxBp > 1 || spellInfo->Effects[i].RealPointsPerLevel > 0.0f)
                    hasStaticDirectDamage = true;

                int32 effDmg = std::max(bp, maxBp);
                int32 scaledEffDmg = effDmg;

                if (spellInfo->Effects[i].RealPointsPerLevel > 0.0f)
                {
                    hasRealPointsPerLevel = true;
                    auto calcLevelBonus = [&](uint32 lvl) -> int32
                    {
                        int32 calcLvl = static_cast<int32>(lvl);
                        if (spellInfo->MaxLevel > 0 && calcLvl > static_cast<int32>(spellInfo->MaxLevel))
                            calcLvl = static_cast<int32>(spellInfo->MaxLevel);
                        else if (calcLvl < static_cast<int32>(spellInfo->BaseLevel))
                            calcLvl = static_cast<int32>(spellInfo->BaseLevel);
                        calcLvl -= static_cast<int32>(spellInfo->SpellLevel);
                        return calcLvl > 0 ? static_cast<int32>(calcLvl * spellInfo->Effects[i].RealPointsPerLevel) : 0;
                    };

                    effDmg += calcLevelBonus(nativeLevel);
                    scaledEffDmg += calcLevelBonus(creature->GetLevel());
                }

                if (effDmg > 0)
                    nativeSpellDmg += effDmg;
                if (scaledEffDmg > 0)
                    scaledSpellDmg += scaledEffDmg;
            }
        }
    }

    // Prevent double-dipping on CastCustomSpell damage-echo / cleave-proc / %HP carrier spells
    // (e.g., Blade Flurry 22482, Sweeping Strikes 12723/26654) whose DBC base damage is 0/1
    // and whose incoming `damage` was injected at runtime from an already-scaled hit.
    if (!hasCustomOverride && spellInfo)
    {
        bool isKnownCopyProc = (spellInfo->Id == 22482 || spellInfo->Id == 12723 || spellInfo->Id == 26654);
        bool isDynamicZeroBaseCarrier = (hasDirectDamageEffect && !hasStaticDirectDamage && damage > 5);
        if (isKnownCopyProc || isDynamicZeroBaseCarrier)
            return;
    }

    CreatureTemplate const* cInfo = creature->GetCreatureTemplate();
    bool isElementalWeaponSpell = usesSpellSchoolForWeaponDmg &&
        isMeleeScaledUp &&
        spellInfo &&
        cInfo &&
        (spellInfo->SchoolMask & SPELL_SCHOOL_MASK_NORMAL) == 0 &&
        cInfo->dmgschool == SPELL_SCHOOL_NORMAL;

    if (hasCustomOverride)
    {
        if (customSpellMult != 1.0f)
            damage = SafeScaleInt32(damage, customSpellMult);
    }
    else if (isElementalWeaponSpell)
    {
        if (elementalWeaponSpellMult != 1.0f)
            damage = SafeScaleInt32(damage, elementalWeaponSpellMult);
    }
    else if (!isWeaponBasedSpell)
    {
        // 0x00080000u = bit 19 (SPELL_ATTR0_SCALES_WITH_CREATURE_LEVEL / legacy SPELL_ATTR0_LEVEL_DAMAGE_CALCULATION)
        bool isCoreLevelScaled = spellInfo && ((spellInfo->Attributes & 0x00080000u) != 0);

        // Guard against double-dipping if a core-scripted ranged SCHOOL_DAMAGE spell already injected
        // scaled RANGED_ATTACK weapon damage (whereas Throw 10277 / Shoot 6660 enter unscaled).
        if (isRangedWeaponSchoolSpell && isMeleeScaledUp && !isCoreLevelScaled &&
            scaledMinDmg > 0.0f && damage >= static_cast<int32>(scaledMinDmg * 0.25f) &&
            damage > nativeSpellDmg * 3)
        {
            return;
        }

        bool isPhysicalSchool = spellInfo && ((spellInfo->SchoolMask & SPELL_SCHOOL_MASK_NORMAL) != 0);
        bool usePhysicalWeaponScaling = isPhysicalSchool && (isRangedWeaponSchoolSpell || isShieldSchoolSpell);

        float dynamicScale = isCoreLevelScaled
            ? std::max(1.0f, intrinsicCoreSpellScale)
            : std::max(1.0f, usePhysicalWeaponScaling ? intrinsicDmgScale : intrinsicSpellScale);
        float totalSpellMult = dynamicScale * (usePhysicalWeaponScaling ? rankDmgMult : rankMult);

        // Strip core RealPointsPerLevel inflation proportionally (preserves random rolls & tank mitigation)
        if (!isCoreLevelScaled && hasRealPointsPerLevel && nativeSpellDmg > 0 && scaledSpellDmg > nativeSpellDmg)
        {
            damage = std::max<int32>(1, static_cast<int32>(static_cast<float>(damage) * (static_cast<float>(nativeSpellDmg) / static_cast<float>(scaledSpellDmg))));
        }

        if (totalSpellMult != 1.0f)
        {
            // Fallback guard for hybrid/knockback spells where AzerothCore injected scaled weapon damage
            if (!isCoreLevelScaled && nativeSpellDmg > 5 && damage > nativeSpellDmg * 2)
                damage = SafeScaleInt32(nativeSpellDmg, totalSpellMult);
            else
                damage = SafeScaleInt32(damage, totalSpellMult);
        }
    }
}

void Global_Scaling_UnitScript::ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* spellInfo)
{
    if (!attacker || !target || damage <= 0) return;

    if (attacker == target)
    {
        Creature* selfCreature = attacker->ToCreature();
        if (!selfCreature || selfCreature->IsCritter() || !selfCreature->IsInWorld() || !selfCreature->FindMap() ||
            GlobalScaleConfig::IsPlayerOwnedOrControlled(selfCreature) ||
            !GlobalScaleConfig::IsReflectableMagicSpell(spellInfo))
        {
            return;
        }
    }

    bool isPlayerReflected = false;
    Creature* creature = attacker->ToCreature();
    if (!creature)
    {
        if (Unit* owner = attacker->GetCharmerOrOwner())
            creature = owner->ToCreature();
    }

    if (!creature || GlobalScaleConfig::IsPlayerOwnedOrControlled(creature))
    {
        if (spellInfo && GlobalScaleConfig::IsPlayerOwnedOrControlled(attacker) &&
            GlobalScaleConfig::HasPotentialReflectContext(attacker, spellInfo, true))
        {
            Creature* targetCreature = target->ToCreature();
            if (targetCreature && !targetCreature->IsCritter() && targetCreature->IsInWorld() && targetCreature->FindMap() &&
                !GlobalScaleConfig::IsPlayerOwnedOrControlled(targetCreature) &&
                GlobalScaleConfig::IsReflectableMagicSpell(spellInfo))
            {
                creature = targetCreature;
                isPlayerReflected = true;
            }
        }

        if (!isPlayerReflected)
            return;
    }

    if (!creature || creature->IsCritter() || !creature->IsInWorld() || !creature->FindMap()) return;

    GlobalScaleConfig::EnsureConfigLoaded();

    bool isEnabled = true;
    bool hasCustomOverride = false;
    float customSpellMult = 1.0f;

    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        isEnabled = GlobalScaleConfig::Enable;

        if (isEnabled && spellInfo)
        {
            auto itDmg = GlobalScaleConfig::CustomDamageSpells.find(spellInfo->Id);
            if (itDmg != GlobalScaleConfig::CustomDamageSpells.end())
            {
                customSpellMult = itDmg->second;
                hasCustomOverride = true;
            }
            else
            {
                auto itMelee = GlobalScaleConfig::CustomMeleeSpells.find(spellInfo->Id);
                if (itMelee != GlobalScaleConfig::CustomMeleeSpells.end())
                {
                    customSpellMult = itMelee->second;
                    hasCustomOverride = true;
                }
            }
        }
    }

    if (!isEnabled) return;

    uint64 guid = creature->GetGUID().GetRawValue();
    uint64 currentRevision = GlobalScaleConfig::ScalingRevision.load(std::memory_order_acquire);

    bool isActivelyScaled = false;
    bool needsScaleRefresh = false;
    float intrinsicDoTScale = 1.0f;
    float intrinsicCoreSpellScale = 1.0f;
    float rankMult = 1.0f;
    uint32 nativeLevel = 1;

    auto readCache = [&]()
    {
        std::shared_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        bool inScaledSet = (GlobalScaleConfig::scaledCreatures.count(guid) > 0);
        auto itCache = GlobalScaleConfig::creatureBaseStatsCache.find(guid);
        if (itCache != GlobalScaleConfig::creatureBaseStatsCache.end())
        {
            isActivelyScaled = inScaledSet || (itCache->second.AppliedRevision != 0);
            needsScaleRefresh = !inScaledSet || (itCache->second.AppliedRevision != currentRevision);
            intrinsicDoTScale = itCache->second.IntrinsicDoTScale;
            intrinsicCoreSpellScale = itCache->second.IntrinsicCoreSpellScale;
            rankMult = itCache->second.CachedDoTMult;
            nativeLevel = itCache->second.EffectiveNativeLevel;
        }
        else
        {
            isActivelyScaled = false;
            needsScaleRefresh = true;
        }
    };

    readCache();
    if (needsScaleRefresh && creature->IsAlive() && !creature->isDead())
    {
        GlobalScaleConfig::ApplyScalingToCreature(creature, false);
        readCache();
    }

    if (!isActivelyScaled)
        return;

    if (isPlayerReflected && !GlobalScaleConfig::IsConfirmedPlayerReflectedSpell(attacker, creature, spellInfo, nativeLevel))
        return;

    bool isWeaponBasedSpell = false;
    bool hasRealPointsPerLevel = false;
    uint32 nativeTickDmg = 0;
    uint32 scaledTickDmg = 0;
    bool hasPeriodicDamageEffect = false;
    bool hasStaticPeriodicDamage = false;

    if (spellInfo)
    {
        if (!isPlayerReflected && !hasCustomOverride && spellInfo->SpellFamilyName != SPELLFAMILY_GENERIC && nativeLevel < 70 && spellInfo->SpellLevel >= 71)
            return;

        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (!hasCustomOverride &&
                (spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE_PERCENT ||
                 spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_MANA_LEECH ||
                 spellInfo->Effects[i].Effect == SPELL_EFFECT_POWER_BURN ||
                 spellInfo->Effects[i].Effect == SPELL_EFFECT_POWER_DRAIN))
            {
                return;
            }

            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_WEAPON_DAMAGE ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
            {
                isWeaponBasedSpell = true;
                break;
            }

            if (spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE ||
                spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_LEECH)
            {
                hasPeriodicDamageEffect = true;

                int32 bp = spellInfo->Effects[i].BasePoints + 1;
                int32 maxBp = spellInfo->Effects[i].BasePoints + static_cast<int32>(spellInfo->Effects[i].DieSides);
                if (spellInfo->Effects[i].BasePoints > 0 || maxBp > 1 || spellInfo->Effects[i].RealPointsPerLevel > 0.0f)
                    hasStaticPeriodicDamage = true;

                int32 effDmg = std::max(bp, maxBp);
                int32 scaledEffDmg = effDmg;

                if (spellInfo->Effects[i].RealPointsPerLevel > 0.0f)
                {
                    hasRealPointsPerLevel = true;
                    auto calcLevelBonus = [&](uint32 lvl) -> int32
                    {
                        int32 calcLvl = static_cast<int32>(lvl);
                        if (spellInfo->MaxLevel > 0 && calcLvl > static_cast<int32>(spellInfo->MaxLevel))
                            calcLvl = static_cast<int32>(spellInfo->MaxLevel);
                        else if (calcLvl < static_cast<int32>(spellInfo->BaseLevel))
                            calcLvl = static_cast<int32>(spellInfo->BaseLevel);
                        calcLvl -= static_cast<int32>(spellInfo->SpellLevel);
                        return calcLvl > 0 ? static_cast<int32>(calcLvl * spellInfo->Effects[i].RealPointsPerLevel) : 0;
                    };

                    effDmg += calcLevelBonus(nativeLevel);
                    scaledEffDmg += calcLevelBonus(creature->GetLevel());
                }

                if (effDmg > 0)
                    nativeTickDmg += static_cast<uint32>(effDmg);
                if (scaledEffDmg > 0)
                    scaledTickDmg += static_cast<uint32>(scaledEffDmg);
            }
        }
    }

    // Prevent double-dipping on CastCustomSpell periodic-echo auras (e.g., Deep Wounds 12721, Ignite 12654)
    // whose DBC base tick is 0/1 and whose tick damage was computed from an already-scaled hit/crit.
    if (!hasCustomOverride && hasPeriodicDamageEffect && !hasStaticPeriodicDamage && damage > 5u)
        return;

    // 0x00080000u = bit 19 (SPELL_ATTR0_SCALES_WITH_CREATURE_LEVEL / legacy SPELL_ATTR0_LEVEL_DAMAGE_CALCULATION)
    bool isCoreLevelScaled = spellInfo && ((spellInfo->Attributes & 0x00080000u) != 0);
    float dynamicScale = isWeaponBasedSpell ? 1.0f : (isCoreLevelScaled ? std::max(1.0f, intrinsicCoreSpellScale) : std::max(1.0f, intrinsicDoTScale));
    float totalSpellMult = hasCustomOverride ? customSpellMult : (dynamicScale * rankMult);

    if (!hasCustomOverride && !isWeaponBasedSpell && !isCoreLevelScaled &&
        hasRealPointsPerLevel && nativeTickDmg > 0 && scaledTickDmg > nativeTickDmg)
    {
        damage = std::max<uint32>(1u, static_cast<uint32>(static_cast<float>(damage) * (static_cast<float>(nativeTickDmg) / static_cast<float>(scaledTickDmg))));
    }
    if ((!isWeaponBasedSpell || hasCustomOverride) && totalSpellMult != 1.0f)
    {
        if (!hasCustomOverride && !isCoreLevelScaled && hasRealPointsPerLevel && nativeTickDmg > 0 && damage > nativeTickDmg * 2)
            damage = SafeScaleUInt32(nativeTickDmg, totalSpellMult);
        else
            damage = SafeScaleUInt32(damage, totalSpellMult);
    }
}

void Global_Scaling_UnitScript::ModifyHealReceived(Unit* target, Unit* healer, uint32& addhealth, SpellInfo const* spellInfo)
{
    if (!healer || !target || addhealth == 0) return;

    // 1. Prevent a player, playerbot, or pet from healing a hostile creature
    if (GlobalScaleConfig::IsPlayerOwnedOrControlled(healer) && !GlobalScaleConfig::IsPlayerOwnedOrControlled(target))
    {
        if (healer->IsHostileTo(target) || !healer->IsFriendlyTo(target))
        {
            addhealth = 0;
            return;
        }
        return;
    }

    // 2. Block Judgement of Light (20267), Seal of Light (20167), and Vampiric Embrace (15290)
    // on non-player targets (since aura 20185 is on the boss, making the boss the healer during CastCustomSpell)
    if (spellInfo && (spellInfo->Id == 20267 || spellInfo->Id == 20167 || spellInfo->Id == 15290))
    {
        if (!GlobalScaleConfig::IsPlayerOwnedOrControlled(target))
        {
            addhealth = 0;
        }
        return;
    }

    // 3. Never scale healing received by a player, playerbot, or pet
    if (GlobalScaleConfig::IsPlayerOwnedOrControlled(target))
        return;

    if (spellInfo)
    {
        // Exclude percentage heals, Lay on Hands (HEAL_MAX_HEALTH), and health leech/drain life effects
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_HEAL_PCT ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_HEAL_MAX_HEALTH ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_HEALTH_LEECH ||
                spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_LEECH)
            {
                return;
            }
        }
    }

    Creature* creature = healer->ToCreature();
    if (!creature)
    {
        if (Unit* owner = healer->GetCharmerOrOwner())
            creature = owner->ToCreature();
    }

    if (!creature || creature->IsCritter() || !creature->IsInWorld() || !creature->FindMap()) return;
    if (GlobalScaleConfig::IsPlayerOwnedOrControlled(creature)) return;

    // Block healing if the NPC healer is hostile to the target
    if (creature->IsHostileTo(target))
    {
        addhealth = 0;
        return;
    }

    GlobalScaleConfig::EnsureConfigLoaded();

    bool isEnabled = true;
    bool hasCustomHeal = false;
    float customHealMult = 1.0f;

    {
        std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
        isEnabled = GlobalScaleConfig::Enable;

        if (isEnabled && spellInfo)
        {
            auto it = GlobalScaleConfig::CustomHealingSpells.find(spellInfo->Id);
            if (it != GlobalScaleConfig::CustomHealingSpells.end())
            {
                customHealMult = it->second;
                hasCustomHeal = true;
            }
        }
    }

    if (!isEnabled) return;

    uint64 guid = creature->GetGUID().GetRawValue();
    uint64 currentRevision = GlobalScaleConfig::ScalingRevision.load(std::memory_order_acquire);

    bool isActivelyScaled = false;
    bool needsScaleRefresh = false;
    float intrinsicHealScale = 1.0f;
    float intrinsicCoreSpellScale = 1.0f;
    float rankHealMult = 1.0f;
    uint32 nativeLevel = 1;

    auto readCache = [&]()
    {
        std::shared_lock<std::shared_mutex> lock(GlobalScaleConfig::CacheMutex);
        bool inScaledSet = (GlobalScaleConfig::scaledCreatures.count(guid) > 0);
        auto itCache = GlobalScaleConfig::creatureBaseStatsCache.find(guid);
        if (itCache != GlobalScaleConfig::creatureBaseStatsCache.end())
        {
            isActivelyScaled = inScaledSet || (itCache->second.AppliedRevision != 0);
            needsScaleRefresh = !inScaledSet || (itCache->second.AppliedRevision != currentRevision);
            intrinsicHealScale = itCache->second.IntrinsicHealScale;
            intrinsicCoreSpellScale = itCache->second.IntrinsicCoreSpellScale;
            rankHealMult = itCache->second.CachedHealMult;
            nativeLevel = itCache->second.EffectiveNativeLevel;
        }
        else
        {
            isActivelyScaled = false;
            needsScaleRefresh = true;
        }
    };

    readCache();
    if (needsScaleRefresh && creature->IsAlive() && !creature->isDead())
    {
        GlobalScaleConfig::ApplyScalingToCreature(creature, false);
        readCache();
    }

    if (!isActivelyScaled)
        return;

    // 0x00080000u = bit 19 (SPELL_ATTR0_SCALES_WITH_CREATURE_LEVEL / legacy SPELL_ATTR0_LEVEL_DAMAGE_CALCULATION)
    bool isCoreLevelScaled = spellInfo && ((spellInfo->Attributes & 0x00080000u) != 0);
    float dynamicScale = isCoreLevelScaled ? std::max(1.0f, intrinsicCoreSpellScale) : std::max(1.0f, intrinsicHealScale);
    float totalHealMult = hasCustomHeal ? customHealMult : (dynamicScale * rankHealMult);

    // Strip core RealPointsPerLevel inflation proportionally on direct heals and HoTs
    if (!hasCustomHeal && !isCoreLevelScaled && spellInfo)
    {
        uint32 nativeDirectHeal = 0;
        uint32 scaledDirectHeal = 0;
        bool hasDirectRppl = false;

        uint32 nativePeriodicHeal = 0;
        uint32 scaledPeriodicHeal = 0;
        bool hasPeriodicRppl = false;

        auto calcLevelBonus = [&](uint32 lvl, float rppl) -> int32
        {
            int32 calcLvl = static_cast<int32>(lvl);
            if (spellInfo->MaxLevel > 0 && calcLvl > static_cast<int32>(spellInfo->MaxLevel))
                calcLvl = static_cast<int32>(spellInfo->MaxLevel);
            else if (calcLvl < static_cast<int32>(spellInfo->BaseLevel))
                calcLvl = static_cast<int32>(spellInfo->BaseLevel);
            calcLvl -= static_cast<int32>(spellInfo->SpellLevel);
            return calcLvl > 0 ? static_cast<int32>(calcLvl * rppl) : 0;
        };

        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            bool isDirect = (spellInfo->Effects[i].Effect == SPELL_EFFECT_HEAL);
            bool isPeriodic = (spellInfo->Effects[i].ApplyAuraName == SPELL_AURA_PERIODIC_HEAL);
            if (!isDirect && !isPeriodic)
                continue;

            int32 bp = spellInfo->Effects[i].BasePoints + 1;
            int32 maxBp = spellInfo->Effects[i].BasePoints + static_cast<int32>(spellInfo->Effects[i].DieSides);
            int32 effHeal = std::max(bp, maxBp);
            int32 scaledEffHeal = effHeal;

            if (spellInfo->Effects[i].RealPointsPerLevel > 0.0f)
            {
                if (isDirect)
                    hasDirectRppl = true;
                else
                    hasPeriodicRppl = true;

                effHeal += calcLevelBonus(nativeLevel, spellInfo->Effects[i].RealPointsPerLevel);
                scaledEffHeal += calcLevelBonus(creature->GetLevel(), spellInfo->Effects[i].RealPointsPerLevel);
            }

            if (isDirect)
            {
                if (effHeal > 0)
                    nativeDirectHeal += static_cast<uint32>(effHeal);
                if (scaledEffHeal > 0)
                    scaledDirectHeal += static_cast<uint32>(scaledEffHeal);
            }
            else
            {
                if (effHeal > 0)
                    nativePeriodicHeal += static_cast<uint32>(effHeal);
                if (scaledEffHeal > 0)
                    scaledPeriodicHeal += static_cast<uint32>(scaledEffHeal);
            }
        }

        if (hasDirectRppl || hasPeriodicRppl)
        {
            bool useDirect = (scaledDirectHeal > 0 && scaledPeriodicHeal == 0);
            if (scaledDirectHeal > 0 && scaledPeriodicHeal > 0)
            {
                // Hybrid direct + HoT spell (e.g., Regrowth): pick the bucket closest in ratio to addhealth
                float val = static_cast<float>(addhealth);
                float dRef = static_cast<float>(scaledDirectHeal);
                float pRef = static_cast<float>(scaledPeriodicHeal);
                float directDist = std::max(val, dRef) / std::max(1.0f, std::min(val, dRef));
                float periodicDist = std::max(val, pRef) / std::max(1.0f, std::min(val, pRef));
                useDirect = (directDist <= periodicDist);
            }

            bool chosenHasRppl = useDirect ? hasDirectRppl : hasPeriodicRppl;
            uint32 chosenNative = useDirect ? nativeDirectHeal : nativePeriodicHeal;
            uint32 chosenScaled = useDirect ? scaledDirectHeal : scaledPeriodicHeal;

            if (chosenHasRppl && chosenNative > 0 && chosenScaled > chosenNative)
            {
                addhealth = std::max<uint32>(1u, static_cast<uint32>(static_cast<float>(addhealth) * (static_cast<float>(chosenNative) / static_cast<float>(chosenScaled))));
            }
        }
    }

    if (totalHealMult != 1.0f)
        addhealth = SafeScaleUInt32(addhealth, totalHealMult);
}

Global_Scaling_ServerScript::Global_Scaling_ServerScript() : ServerScript("Global_Scaling_ServerScript") { }

bool Global_Scaling_ServerScript::CanPacketSend(WorldSession* session, WorldPacket const& packet)
{
    static thread_local bool s_isSendingPatchedPacket = false;
    if (s_isSendingPatchedPacket)
        return true;

    if (!session)
        return true;

    uint16 opcode = packet.GetOpcode();
    if (opcode != SMSG_QUEST_QUERY_RESPONSE && opcode != SMSG_LOOT_RESPONSE)
        return true;

    Player* player = session->GetPlayer();
    if (!player)
        return true;

    GlobalScaleConfig::EnsureConfigLoaded();

    struct ScopedBoolReset
    {
        bool& Flag;
        ~ScopedBoolReset() { Flag = false; }
    };

    if (opcode == SMSG_QUEST_QUERY_RESPONSE)
    {
        if (packet.size() < 12)
            return true;

        bool enable = false;
        bool questXpEnable = false;
        bool questXpAffectMaxLevel = true;
        bool visualLevelEnable = true;
        {
            std::shared_lock<std::shared_mutex> configLock(GlobalScaleConfig::ConfigRWLock);
            enable = GlobalScaleConfig::Enable;
            questXpEnable = GlobalScaleConfig::QuestXPEnable;
            questXpAffectMaxLevel = GlobalScaleConfig::QuestXPAffectMaxLevel;
            visualLevelEnable = GlobalScaleConfig::QuestXPVisualLevelEnable;
        }

        if (!enable || !questXpEnable || !visualLevelEnable)
            return true;

        uint32 maxPlayerLevel = sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL);
        if (player->GetLevel() >= maxPlayerLevel && !questXpAffectMaxLevel)
            return true;

        // SMSG_QUEST_QUERY_RESPONSE layout (WotLK 3.3.5a):
        // [0..3] uint32 QuestId | [4..7] uint32 QuestMethod | [8..11] int32 QuestLevel
        uint32 questId = 0;
        int32 origQuestLevel = 0;
        std::memcpy(&questId, packet.contents(), sizeof(uint32));
        std::memcpy(&origQuestLevel, packet.contents() + 8, sizeof(int32));

        if (origQuestLevel <= 0)
            return true;

        int32 targetLevel = static_cast<int32>(std::min<uint32>(player->GetLevel(), maxPlayerLevel));
        if (targetLevel <= origQuestLevel)
            return true;

        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest || quest->GetXPId() == 0 || (quest->IsRepeatable() && !quest->IsDaily()))
            return true;

        WorldPacket patchedPacket(packet);
        patchedPacket.put<int32>(8, targetLevel);

        s_isSendingPatchedPacket = true;
        ScopedBoolReset resetGuard{ s_isSendingPatchedPacket };
        session->SendPacket(&patchedPacket);
        return false;
    }

    // SMSG_LOOT_RESPONSE layout (WotLK 3.3.5a):
    // [0..7] uint64 LootTargetGuid | [8] uint8 LootType | [9..12] uint32 Gold (when LootType != LOOT_NONE)
    if (opcode == SMSG_LOOT_RESPONSE)
    {
        if (packet.size() < 13)
            return true;

        uint64 rawGuid = 0;
        uint8 lootType = 0;
        uint32 packetGold = 0;
        std::memcpy(&rawGuid, packet.contents(), sizeof(uint64));
        std::memcpy(&lootType, packet.contents() + 8, sizeof(uint8));
        std::memcpy(&packetGold, packet.contents() + 9, sizeof(uint32));

        if (lootType != LOOT_CORPSE || packetGold == 0)
            return true;

        ObjectGuid lootGuid(rawGuid);
        if (!lootGuid.IsCreature())
            return true;

        Map* map = player->FindMap();
        Creature* creature = map ? map->GetCreature(lootGuid) : nullptr;
        if (!creature || creature->IsAlive())
            return true;

        // Sanity guard: ensure offset 9 matches live creature->loot.gold before scaling/patching
        if (creature->loot.gold == 0 || creature->loot.gold != packetGold)
            return true;

        if (!GlobalScaleConfig::ApplyLootGoldScaling(creature, &creature->loot))
            return true;

        if (creature->loot.gold == packetGold)
            return true;

        WorldPacket patchedPacket(packet);
        patchedPacket.put<uint32>(9, creature->loot.gold);

        s_isSendingPatchedPacket = true;
        ScopedBoolReset resetGuard{ s_isSendingPatchedPacket };
        session->SendPacket(&patchedPacket);
        return false;
    }

    return true;
}
