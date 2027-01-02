/*
 * Copyright (C) 2016-2026 AzerothCore <http://www.azerothcore.org/>
 * Licensed under the AGPL v3 license.
 */

#ifndef MOD_GLOBAL_SCALING_HPP
#define MOD_GLOBAL_SCALING_HPP

#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "Config.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Optional.h"
#include <string>
#include <map>
#include <set>

namespace GlobalScaleConfig
{
    struct StatMults
    {
        float HP = 1.0f;
        float Mana = 1.0f;
        float Damage = 1.0f;
        float Spell = 1.0f;
        float Armor = 1.0f;
        float Resistance = 1.0f;
        float Gold = 1.0f;
        float DoT = 1.0f;
        float Heal = 1.0f;
    };

    struct CustomScaleData
    {
        uint32 BaseLevel = 0;
        StatMults Stats;
    };

    struct RankData
    {
        int32 LevelBonus = 0;
        StatMults Stats;
    };

    struct StatExponents
    {
        float Spell = 1.0f;
        float Heal = 1.0f;
        float DoT = 1.0f;
    };
}

class Global_Scaling_WorldScript : public WorldScript
{
public:
    Global_Scaling_WorldScript();

    void OnBeforeConfigLoad(bool reload) override;
    void OnAfterConfigLoad(bool reload) override;
    void OnStartup() override;
};

class Global_Scaling_CreatureScript : public AllCreatureScript
{
public:
    Global_Scaling_CreatureScript();

    void OnCreatureAddWorld(Creature* creature) override;
    void OnCreatureRemoveWorld(Creature* creature) override;
};

class Global_Scaling_PlayerScript : public PlayerScript
{
public:
    Global_Scaling_PlayerScript();

    void OnPlayerMapChanged(Player* player) override;
    void OnPlayerLogin(Player* player) override;
    void OnPlayerLogout(Player* player) override;
    void OnPlayerLevelChanged(Player* player, uint8 oldLevel) override;
    void OnPlayerQuestComputeXP(Player* player, Quest const* quest, uint32& xpValue) override;
    void OnPlayerCompleteQuest(Player* player, Quest const* quest) override;
    void OnPlayerBeforeLootMoney(Player* player, Loot* loot) override;
};

class global_scaling_commandscript : public CommandScript
{
public:
    global_scaling_commandscript();

    Acore::ChatCommands::ChatCommandTable GetCommands() const override;

    static bool HandleScalingToggleCommand(ChatHandler* handler);
    static bool HandleScalingInfoCommand(ChatHandler* handler);
    static bool HandleScalingStatusCommand(ChatHandler* handler);
    static bool HandleScalingUpdateCommand(ChatHandler* handler);
    static bool HandleScalingSetRankCommand(ChatHandler* handler, Optional<std::string> rankArg);
    static bool HandleFollowCommand(ChatHandler* handler, Optional<std::string> targetArg, Optional<std::string> stateArg);
    static bool HandlePromoteTrashCommand(ChatHandler* handler, Optional<std::string> stateArg);
    static bool HandlePromoteEliteCommand(ChatHandler* handler, Optional<std::string> stateArg);
    static bool HandlePromoteCityCommand(ChatHandler* handler, Optional<std::string> stateArg);
    static bool HandlePromoteAreaCommand(ChatHandler* handler, Optional<float> radiusArg, Optional<std::string> modeArg);
    static bool HandlePromoteClearCommand(ChatHandler* handler);
    static bool HandlePromoteStatusCommand(ChatHandler* handler);
    static bool HandleSyncCommand(ChatHandler* handler, Optional<std::string> subArg);
    static bool HandleSetCommand(ChatHandler* handler, Optional<std::string> keyArg, Optional<std::string> valArg);
    static bool HandlePresetCommand(ChatHandler* handler, Optional<std::string> presetArg);
    static bool HandleSizeOverworldCommand(ChatHandler* handler, Optional<std::string> mapArg, Optional<float> trashArg, Optional<float> eliteArg, Optional<float> rareEliteArg, Optional<float> rareArg, Optional<float> bossArg);
    static bool HandleSizeMapCommand(ChatHandler* handler, Optional<float> trashArg, Optional<float> bossArg);
    static bool HandleSizeTargetCommand(ChatHandler* handler, Optional<std::string> scaleArg);
    static bool HandleSizePresetCommand(ChatHandler* handler, Optional<std::string> presetArg);
    static bool HandleTargetExcludeCommand(ChatHandler* handler, Optional<std::string> stateArg);
    static bool HandleTargetForceBossCommand(ChatHandler* handler, Optional<std::string> stateArg);
    static bool HandleTargetCustomCommand(ChatHandler* handler, Optional<std::string> baseLvlOrClearArg, Optional<float> hpArg, Optional<float> dmgArg, Optional<float> spellArg);
};

class Global_Scaling_UnitScript : public UnitScript
{
public:
    Global_Scaling_UnitScript();

    void OnUnitEnterCombat(Unit* unit, Unit* target) override;
    void ModifySpellDamageTaken(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo) override;
    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* spellInfo) override;
    void ModifyHealReceived(Unit* target, Unit* healer, uint32& addhealth, SpellInfo const* spellInfo) override;
};

class Global_Scaling_ServerScript : public ServerScript
{
public:
    Global_Scaling_ServerScript();

    bool CanPacketSend(WorldSession* session, WorldPacket const& packet) override;
};

#endif // MOD_GLOBAL_SCALING_HPP
