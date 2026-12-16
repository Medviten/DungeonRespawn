#ifndef MODULE_DUNGEONRESPAWN_H
#define MODULE_DUNGEONRESPAWN_H

#include "ScriptMgr.h"
#include "LFGMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Config.h"
#include "Chat.h"
#include "CommandScript.h"
#include <vector>

// Player setting holding the opt-out flag (1 = respawn at the graveyard as usual).
inline constexpr char const* DungeonRespawnSettingSource = "mod-dungeonrespawn";
enum DungeonRespawnSettings
{
    SETTING_DR_OPT_OUT = 0
};

struct DungeonData
{
    int32 map;
    float x;
    float y;
    float z;
    float o;
};

struct PlayerRespawnData
{
    ObjectGuid guid;
    DungeonData dungeon;
    bool isTeleportingNewMap;
    bool inDungeon;
};

std::vector<PlayerRespawnData> respawnData;

bool drEnabled;
float respawnHpPct;

class DSPlayerScript : public PlayerScript
{
public:
    DSPlayerScript() : PlayerScript("DSPlayerScript") { }

private:
    std::vector<ObjectGuid> playersToTeleport;
    bool IsInsideDungeonRaid(Player* /*player*/);
    void ResurrectPlayer(Player* /*player*/);
    PlayerRespawnData* GetOrCreateRespawnData(Player* /*player*/);
    void CreateRespawnData(Player* /*player*/);
    void OnPlayerReleasedGhost(Player* /*player*/) override;
    bool OnPlayerBeforeTeleport(Player* /*player*/, uint32 /*mapid*/, float /*x*/, float /*y*/, float /*z*/, float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override;
    void OnPlayerMapChanged(Player* /*player*/) override;
    void OnPlayerLogin(Player* /*player*/) override;
    void OnPlayerLogout(Player* /*player*/) override;
};

class DSWorldScript : public WorldScript
{
public:
    DSWorldScript() : WorldScript("DSWorldScript") { }

private:
    void OnAfterConfigLoad(bool /*reload*/) override;
    void OnShutdown() override;
    void SaveRespawnData();
};

class DSCommandScript : public CommandScript
{
public:
    DSCommandScript() : CommandScript("DSCommandScript") { }

    Acore::ChatCommands::ChatCommandTable GetCommands() const override;
    static bool HandleToggle(ChatHandler* handler, std::string_view argument);
};

#endif //MODULE_DUNGEONRESPAWN_H
