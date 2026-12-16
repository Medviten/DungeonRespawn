#include "DungeonRespawn.h"

bool DSPlayerScript::IsInsideDungeonRaid(Player* player)
{
    if (!player)
    {
        return false;
    }

    Map* map = player->GetMap();
    if (!map)
    {
        return false;
    }

    if (!map->IsDungeon() && !map->IsRaid())
    {
        return false;
    }

    return true;
}
void DSPlayerScript::OnPlayerReleasedGhost(Player* player)
{
    if (!drEnabled)
    {
        return;
    }

    if (!IsInsideDungeonRaid(player))
    {
        return;
    }

    if (player->GetPlayerSetting(DungeonRespawnSettingSource, SETTING_DR_OPT_OUT).IsEnabled())
    {
        return;
    }

    playersToTeleport.push_back(player->GetGUID());
}

void DSPlayerScript::ResurrectPlayer(Player* player)
{
    player->ResurrectPlayer(respawnHpPct / 100.0f, false);
    player->SpawnCorpseBones();
}

bool DSPlayerScript::OnPlayerBeforeTeleport(Player* player, uint32 mapid, float /*x*/, float /*y*/, float /*z*/, float /*orientation*/, uint32 /*options*/, Unit* /*target*/)
{
    if (!drEnabled)
    {
        return true;
    }

    if (!player)
    {
        return true;
    }

    if (player->GetMapId() != mapid)
    {
        auto prData = GetOrCreateRespawnData(player);
        prData->isTeleportingNewMap = true;
    }

    if (!IsInsideDungeonRaid(player))
    {
        return true;
    }

    if (!player->isDead())
    {
        return true;
    }

    GuidVector::iterator itToRemove;
    bool canRestore = false;

    for (auto it = playersToTeleport.begin(); it != playersToTeleport.end(); ++it)
    {
        if (*it == player->GetGUID())
        {
            itToRemove = it;
            canRestore = true;
            break;
        }
    }

    if (!canRestore)
    {
        return true;
    }

    playersToTeleport.erase(itToRemove);

    auto prData = GetOrCreateRespawnData(player);
    if (prData && prData->dungeon.map == int32(player->GetMapId()))
    {
        player->TeleportTo(prData->dungeon.map, prData->dungeon.x, prData->dungeon.y, prData->dungeon.z, prData->dungeon.o);
        ResurrectPlayer(player);
        return false;
    }

    // No arrival spot recorded for this dungeon (e.g. logged in inside it): use the entrance area trigger's target.
    if (AreaTriggerTeleport const* at = sObjectMgr->GetMapEntranceTrigger(player->GetMapId()))
    {
        player->TeleportTo(at->target_mapId, at->target_X, at->target_Y, at->target_Z, at->target_Orientation);
        ResurrectPlayer(player);
        return false;
    }

    return true;
}

void DSWorldScript::OnAfterConfigLoad(bool reload)
{
    if (reload)
    {
        SaveRespawnData();
        respawnData.clear();
    }

    drEnabled = sConfigMgr->GetOption<bool>("DungeonRespawn.Enable", false);
    respawnHpPct = sConfigMgr->GetOption<float>("DungeonRespawn.RespawnHealthPct", 50.0f);

    QueryResult qResult = CharacterDatabase.Query("SELECT `guid`, `map`, `x`, `y`, `z`, `o` FROM `dungeonrespawn_playerinfo`");

    if (qResult)
    {
        uint32 dataCount = 0;

        do
        {
            Field* fields = qResult->Fetch();

            PlayerRespawnData prData;
            DungeonData dData;
            prData.guid = ObjectGuid(fields[0].Get<uint64>());
            dData.map = fields[1].Get<int32>();
            dData.x = fields[2].Get<float>();
            dData.y = fields[3].Get<float>();
            dData.z = fields[4].Get<float>();
            dData.o = fields[5].Get<float>();
            prData.dungeon = dData;
            prData.isTeleportingNewMap = false;
            prData.inDungeon = false;

            respawnData.push_back(prData);

            dataCount++;
        } while (qResult->NextRow());

        LOG_INFO("module", "Loaded '{}' rows from 'dungeonrespawn_playerinfo' table.", dataCount);
    }
    else
    {
        LOG_INFO("module", "Loaded '0' rows from 'dungeonrespawn_playerinfo' table.");
        return;
    }
}

void DSWorldScript::OnShutdown()
{
    SaveRespawnData();
}

void DSWorldScript::SaveRespawnData()
{
    for (const auto& prData : respawnData)
    {
        if (prData.inDungeon)
        {
            CharacterDatabase.Execute("INSERT INTO `dungeonrespawn_playerinfo` (guid, map, x, y, z, o) VALUES ({}, {}, {}, {}, {}, {}) ON DUPLICATE KEY UPDATE map={}, x={}, y={}, z={}, o={}",
                prData.guid.GetRawValue(),
                prData.dungeon.map,
                prData.dungeon.x,
                prData.dungeon.y,
                prData.dungeon.z,
                prData.dungeon.o,
                prData.dungeon.map,
                prData.dungeon.x,
                prData.dungeon.y,
                prData.dungeon.z,
                prData.dungeon.o);
        }
        else
        {
            CharacterDatabase.Execute("DELETE FROM `dungeonrespawn_playerinfo` WHERE guid = {}", prData.guid.GetRawValue());
        }
    }
}

PlayerRespawnData* DSPlayerScript::GetOrCreateRespawnData(Player* player)
{
    for (auto it = respawnData.begin(); it != respawnData.end(); ++it)
    {
        if (it != respawnData.end())
        {
            if (player->GetGUID() == it->guid)
            {
                return &(*it);
            }
        }
    }

    CreateRespawnData(player);

    return GetOrCreateRespawnData(player);
}

void DSPlayerScript::OnPlayerMapChanged(Player* player)
{
    if (!player)
    {
        return;
    }

    auto prData = GetOrCreateRespawnData(player);

    if (!prData)
    {
        return;
    }

    bool inDungeon = IsInsideDungeonRaid(player);
    prData->inDungeon = inDungeon;

    if (!inDungeon)
    {
        return;
    }

    if (!prData->isTeleportingNewMap)
    {
        return;
    }

    prData->dungeon.map = player->GetMapId();
    prData->dungeon.x = player->GetPositionX();
    prData->dungeon.y = player->GetPositionY();
    prData->dungeon.z = player->GetPositionZ();
    prData->dungeon.o = player->GetOrientation();

    prData->isTeleportingNewMap = false;
}

void DSPlayerScript::CreateRespawnData(Player* player)
{
    DungeonData newDData;
    newDData.map = -1;
    newDData.x = 0;
    newDData.y = 0;
    newDData.z = 0;
    newDData.o = 0;

    PlayerRespawnData newPrData;
    newPrData.dungeon = newDData;
    newPrData.guid = player->GetGUID();
    newPrData.isTeleportingNewMap = false;
    newPrData.inDungeon = false;
    
    respawnData.push_back(newPrData);
}

void DSPlayerScript::OnPlayerLogin(Player* player)
{
    if (!player)
    {
        return;
    }

    GetOrCreateRespawnData(player);
}

void DSPlayerScript::OnPlayerLogout(Player* player)
{
    if (!player)
    {
        return;
    }

    std::erase(playersToTeleport, player->GetGUID());
}

Acore::ChatCommands::ChatCommandTable DSCommandScript::GetCommands() const
{
    static Acore::ChatCommands::ChatCommandTable commandTable =
    {
        { "dungeonrespawn", HandleToggle, SEC_PLAYER, Acore::ChatCommands::Console::No },
    };
    return commandTable;
}

bool DSCommandScript::HandleToggle(ChatHandler* handler, std::string_view argument)
{
    Player* player = handler->GetPlayer();
    if (!player)
    {
        return false;
    }

    // Replies are matched by the WHEOptions add-on (WHE-common): keep their wording.
    if (argument == "status")
    {
        bool optedOut = player->GetPlayerSetting(DungeonRespawnSettingSource, SETTING_DR_OPT_OUT).IsEnabled();
        handler->SendSysMessage(optedOut ? "Dungeon respawn is currently disabled." : "Dungeon respawn is currently enabled.");
        return true;
    }

    if (argument != "on" && argument != "off")
    {
        handler->SendSysMessage("Usage: .dungeonrespawn on|off|status");
        return true;
    }

    bool on = argument == "on";
    player->UpdatePlayerSetting(DungeonRespawnSettingSource, SETTING_DR_OPT_OUT, on ? 0 : 1);
    handler->SendSysMessage(on
        ? "Dungeon respawn enabled: you will respawn at the dungeon entrance."
        : "Dungeon respawn disabled: you will run back from the graveyard.");
    return true;
}

void SC_AddDungeonRespawnScripts()
{
    new DSCommandScript();
    new DSWorldScript();
    new DSPlayerScript();
}
