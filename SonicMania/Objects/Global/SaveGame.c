// ---------------------------------------------------------------------
// RSDK Project: Sonic Mania
// Object Description: SaveGame Object
// Object Author: Christian Whitehead/Simon Thomley/Hunter Bridges
// Decompiled by: Rubberduckycooly & RMGRich
// ---------------------------------------------------------------------

#include "Game.h"

ObjectSaveGame *SaveGame;

void SaveGame_Update(void) {}

void SaveGame_LateUpdate(void) {}

void SaveGame_StaticUpdate(void) {}

// sonicmania-mobile: called every frame by Zone's static update (SaveGame's own has no static variables on Plus builds): tell the engine the collected chaos emeralds (bit i = emerald i) for the app (nativeGetEmeralds)
void SaveGame_PublishEmeralds(void)
{
    int32 emeralds = 0;
    if (globals->saveSlotID == NO_SAVE_SLOT)
        emeralds = ((SaveRAM *)globals->noSaveSlot)->collectedEmeralds;
    else if (SaveGame->saveRAM)
        emeralds = SaveGame->saveRAM->collectedEmeralds;
    RSDK.SetVideoSetting(0x5C04, emeralds & 0x7F);
}

void SaveGame_Draw(void) {}

void SaveGame_Create(void *data) {}

void SaveGame_StageLoad(void)
{
#if !MANIA_USE_PLUS
    SaveGame_LoadSaveData();
#endif
}

SaveRAM *SaveGame_GetSaveRAM(void) { return SaveGame->saveRAM; }

#if MANIA_USE_PLUS
// sonicmania-mobile (#42): Encore banks 0-2 are the records 10-12 of SaveData.bin as before; banks 3-7 live in a second file,
// SaveDataEncore.bin (5 records of 0x400 bytes, the same record layout), so SaveData.bin keeps its size and format.
static int32 saveRAMEncoreExt[0x100 * SAVEGAME_ENCORE_EXT_BANKS];
static bool32 encoreExtFile = false; // SaveDataEncore.bin exists (it is written whenever it has data or existed)
static int32 mainFileStatus = 0;     // result of the SaveData.bin step of a load / save, handed on to the second step

int32 *SaveGame_GetDataPtr(int32 slot, bool32 encore)
{
    if (slot == NO_SAVE_SLOT)
        return globals->noSaveSlot;

    if (encore) {
        int32 bank = slot % SAVEGAME_ENCORE_BANKS;
        if (bank < SAVEGAME_ENCORE_MAIN_BANKS)
            return &globals->saveRAM[0x100 * (bank + 10)];
        return &saveRAMEncoreExt[0x100 * (bank - SAVEGAME_ENCORE_MAIN_BANKS)];
    }
    else
        return &globals->saveRAM[0x100 * (slot % 8)];
}
#else
int32 *SaveGame_GetDataPtr(int32 slot)
{
    if (slot == NO_SAVE_SLOT)
        return globals->noSaveSlot;
    else
        return &globals->saveRAM[0x100 * (slot % 8)];
}
#endif

void SaveGame_LoadSaveData(void)
{
    int32 slot = globals->saveSlotID;

    if (slot == NO_SAVE_SLOT)
        SaveGame->saveRAM = (SaveRAM *)globals->noSaveSlot;
    else
#if MANIA_USE_PLUS
        SaveGame->saveRAM = (SaveRAM *)SaveGame_GetDataPtr(slot, isEncoreLevels()); // sonicmania-mobile (#37)
#else
        SaveGame->saveRAM = (SaveRAM *)SaveGame_GetDataPtr(slot);
#endif

    LogHelpers_Print("dataPtr: %X", SaveGame->saveRAM);

    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    if (!saveRAM->lives)
        saveRAM->lives = 3;

    while (saveRAM->score1UP <= saveRAM->score) saveRAM->score1UP += 50000;

    if (Player) {
#if MANIA_USE_PLUS
        if (!TitleCard || TitleCard->suppressCB != Zone_TitleCard_SupressCB) {
#endif
            Player->savedLives    = saveRAM->lives;
            Player->savedScore    = saveRAM->score;
            Player->savedScore1UP = saveRAM->score1UP;
#if MANIA_USE_PLUS
            globals->continues      = saveRAM->continues;
            globals->stock          = saveRAM->stock;
            globals->characterFlags = saveRAM->characterFlags;
        }
#endif
    }

    if (Zone && SceneInfo->activeCategory < 3) {
        Zone->prevListPos = Zone->listPos;
        Zone->listPos     = SceneInfo->listPos;
    }

    if (globals->recallEntities) {
        if (SceneInfo->activeCategory < 3) {
            for (int32 p = 0; p < 4; ++p) {
                StarPost->playerPositions[p].x = globals->restartPos[(p * 2) + 0];
                StarPost->playerPositions[p].y = globals->restartPos[(p * 2) + 1];
                StarPost->playerDirections[p]  = globals->restartDir[p];
                StarPost->postIDs[p]           = globals->restartSlot[p];
            }

            StarPost->storedMS      = globals->restartMilliseconds;
            StarPost->storedSeconds = globals->restartSeconds;
            StarPost->storedMinutes = globals->restartMinutes;

            SceneInfo->milliseconds = globals->tempMilliseconds;
            SceneInfo->seconds      = globals->tempSeconds;
            SceneInfo->minutes      = globals->tempMinutes;

            Player->savedScore       = globals->restartScore;
            Player->rings            = globals->restartRings;
            Player->ringExtraLife    = globals->restart1UP;
            Player->powerups         = globals->restartPowerups;
            globals->restartRings    = 0;
            globals->restart1UP      = 100;
            globals->restartPowerups = 0;

            LogHelpers_Print("RecallCollectedEntities");

            for (int32 e = RESERVE_ENTITY_COUNT; e < RESERVE_ENTITY_COUNT + SCENEENTITY_COUNT; ++e) {
                switch (globals->atlEntityData[(0x200 * 1) + e]) {
                    default:
                    case SAVERECALL_NORMAL: break;

                    case SAVERECALL_DISABLED: {
                        Entity *entity  = RSDK_GET_ENTITY_GEN(e);
                        entity->classID = TYPE_BLANK;
                        entity->active  = ACTIVE_DISABLED;
                        break;
                    }

                    case SAVERECALL_BROKENITEMBOX: {
                        EntityItemBox *itemBox = RSDK_GET_ENTITY(e, ItemBox);
                        RSDK.SetSpriteAnimation(ItemBox->aniFrames, 1, &itemBox->boxAnimator, true, 0);
                        RSDK.SetSpriteAnimation(-1, 0, &itemBox->overlayAnimator, true, 0);
                        RSDK.SetSpriteAnimation(-1, 0, &itemBox->debrisAnimator, true, 0);
                        RSDK.SetSpriteAnimation(-1, 0, &itemBox->contentsAnimator, true, 0);
                        itemBox->state = ItemBox_State_Broken;
                        break;
                    }
                }
            }

            globals->recallEntities      = false;
            globals->restartMilliseconds = 0;
            globals->restartSeconds      = 0;
            globals->restartMinutes      = 0;
            memset(globals->atlEntityData, 0, SCENEENTITY_COUNT * sizeof(int32));
        }
    }
    else if (!Zone || Zone->listPos != Zone->prevListPos) {
        if (StarPost) {
            for (int32 p = 0; p < PLAYER_COUNT; ++p) {
                StarPost->playerPositions[p].x = 0;
                StarPost->playerPositions[p].y = 0;
                StarPost->playerDirections[p]  = FLIP_NONE;
                StarPost->postIDs[p]           = 0;
            }

            StarPost->storedMS      = 0;
            StarPost->storedSeconds = 0;
            StarPost->storedMinutes = 0;
        }

        globals->tempMilliseconds = 0;
        globals->tempSeconds      = 0;
        globals->tempMinutes      = 0;
    }
}

void SaveGame_LoadFile(void (*callback)(bool32 success))
{
#if MANIA_USE_PLUS
    if (!SaveGame->saveRAM || globals->saveLoaded == STATUS_CONTINUE) {
        if (callback)
            callback(false);
        return;
    }

    if (globals->saveLoaded == STATUS_OK) {
        if (callback)
            callback(true);
        return;
    }
#else
    if (!SaveGame->saveRAM || globals->saveLoaded == STATUS_CONTINUE)
        return;

    if (globals->saveLoaded == STATUS_OK) {
        if (callback)
            callback(true);
        return;
    }
#endif

    globals->saveLoaded     = STATUS_CONTINUE;
    SaveGame->loadEntityPtr = SceneInfo->entity;
    SaveGame->loadCallback  = callback;
    API_LoadUserFile("SaveData.bin", globals->saveRAM, sizeof(globals->saveRAM), SaveGame_LoadFile_CB);
}

#if MANIA_USE_PLUS
// the Encore extension file is loaded after SaveData.bin; a missing file is an empty extension (the load buffer is cleared)
static void SaveGame_LoadExtFile_CB(int32 status)
{
    encoreExtFile = status == STATUS_OK;
    SaveGame_LoadFile_Finish(mainFileStatus);
}
#endif

#if MANIA_USE_PLUS
void SaveGame_SaveFile(void (*callback)(bool32 success))
#else
void SaveGame_SaveFile(void (*callback)(void))
#endif
{
    if (API_GetNoSave() || !SaveGame->saveRAM || globals->saveLoaded != STATUS_OK) {
#if MANIA_USE_PLUS
        if (callback)
            callback(false);
#else
        if (callback)
            callback();
#endif
    }
    else {
        SaveGame->saveEntityPtr = SceneInfo->entity;
        SaveGame->saveCallback  = callback;
#if MANIA_USE_PLUS
        API_SaveUserFile("SaveData.bin", globals->saveRAM, sizeof(globals->saveRAM), SaveGame_SaveMainFile_CB, false);
#else
        API_SaveUserFile("SaveData.bin", globals->saveRAM, sizeof(globals->saveRAM), SaveGame_SaveFile_CB);
#endif
    }
}

void SaveGame_SaveLoadedCB(bool32 success)
{
#if MANIA_USE_PLUS
    LogHelpers_Print("SaveLoadedCB(%d)", success);
#endif

    if (success) {
        foreach_all(UISaveSlot, entity)
        {
            if (!entity->type) {
                Entity *store = SceneInfo->entity;

                SceneInfo->entity = (Entity *)entity;
                UISaveSlot_LoadSaveInfo();
                UISaveSlot_HandleSaveIcons();

                SceneInfo->entity = store;
            }
        }

        GameProgress_ShuffleBSSID();
        GameProgress_PrintSaveProgress();
    }

#if MANIA_USE_PLUS
    if ((globals->taTableID == -1 || globals->taTableLoaded != STATUS_OK) && globals->taTableLoaded != STATUS_CONTINUE)
        TimeAttackData_LoadDB(NULL);
#endif
}

void SaveGame_SaveGameState(void)
{
    SaveRAM *saveRAM        = SaveGame_GetSaveRAM();
    globals->recallEntities = true;

    for (int32 p = 0; p < PLAYER_COUNT; ++p) {
        globals->restartPos[(p * 2) + 0] = StarPost->playerPositions[p].x;
        globals->restartPos[(p * 2) + 1] = StarPost->playerPositions[p].y;
        globals->restartDir[p]           = StarPost->playerDirections[p];
        globals->restartSlot[p]          = StarPost->postIDs[p];
    }

    EntityPlayer *player1        = RSDK_GET_ENTITY(SLOT_PLAYER1, Player);
    globals->restartMilliseconds = StarPost->storedMS;
    globals->restartSeconds      = StarPost->storedSeconds;
    globals->restartMinutes      = StarPost->storedMinutes;
    globals->tempMinutes         = SceneInfo->milliseconds;
    globals->tempSeconds         = SceneInfo->seconds;
    globals->tempMinutes         = SceneInfo->minutes;

    saveRAM->lives           = player1->lives;
    globals->restartLives[0] = player1->lives;
    saveRAM->continues       = globals->continues;
#if MANIA_USE_PLUS
    saveRAM->playerID       = globals->playerID;
    saveRAM->characterFlags = globals->characterFlags;
    saveRAM->stock          = globals->stock;
#endif
    saveRAM->score           = player1->score;
    globals->restartScore    = player1->score;
    saveRAM->score1UP        = player1->score1UP;
    globals->restartScore1UP = player1->score1UP;
    globals->restartRings    = player1->rings;
    globals->restart1UP      = player1->ringExtraLife;
    globals->restartPowerups = player1->shield | (player1->hyperRing << 6);

    for (int32 i = RESERVE_ENTITY_COUNT; i < RESERVE_ENTITY_COUNT + SCENEENTITY_COUNT; ++i) {
        EntityItemBox *itemBox = RSDK_GET_ENTITY(i, ItemBox);

        globals->atlEntityData[(0x200 * 1) + i] = SAVERECALL_NORMAL;
        if (!itemBox->classID && itemBox->active == ACTIVE_DISABLED)
            globals->atlEntityData[(0x200 * 1) + i] = SAVERECALL_DISABLED;
        else if (itemBox->classID == ItemBox->classID && itemBox->state == ItemBox_State_Broken)
            globals->atlEntityData[(0x200 * 1) + i] = SAVERECALL_BROKENITEMBOX;
    }
}
void SaveGame_SaveProgress(void)
{
    SaveRAM *saveRAM = SaveGame_GetSaveRAM();

    saveRAM->lives    = Player->savedLives;
    saveRAM->score    = Player->savedScore;
    saveRAM->score1UP = Player->savedScore1UP;
#if MANIA_USE_PLUS
    saveRAM->continues      = globals->continues;
    saveRAM->characterFlags = globals->characterFlags;
    saveRAM->stock          = globals->stock;
    saveRAM->playerID       = globals->playerID;

    if (!ActClear || ActClear->displayedActID <= 0) {
        if (globals->saveSlotID != NO_SAVE_SLOT) {
#else

    if (globals->gameMode == MODE_MANIA) {
#endif
            if (Zone_IsZoneLastAct()) {
                if (saveRAM->zoneID < Zone_GetZoneID() + 1)
                    saveRAM->zoneID = Zone_GetZoneID() + 1;

                if (saveRAM->zoneID >= ZONE_ERZ) {
                    saveRAM->saveState = SAVEGAME_COMPLETE;
                    saveRAM->zoneID    = ZONE_ERZ;
                }
            }
#if MANIA_USE_PLUS
        }
#endif
    }
}
void SaveGame_ClearRestartData(void)
{
    globals->recallEntities      = false;
    globals->restartMilliseconds = 0;
    globals->restartSeconds      = 0;
    globals->restartMinutes      = 0;

    memset(globals->atlEntityData, 0, (RESERVE_ENTITY_COUNT + SCENEENTITY_COUNT) * sizeof(int32));
}
void SaveGame_SavePlayerState(void)
{
    SaveRAM *saveRAM     = SaveGame_GetSaveRAM();
    EntityPlayer *player = RSDK_GET_ENTITY(SLOT_PLAYER1, Player);

    globals->restartSlot[0] = 0;
    globals->restartSlot[1] = 0;
    globals->restartSlot[2] = 0;
    globals->restartSlot[3] = 0;

    globals->restartMilliseconds = SceneInfo->milliseconds;
    globals->restartSeconds      = SceneInfo->seconds;
    globals->restartMinutes      = SceneInfo->minutes;

#if MANIA_USE_PLUS
    if (saveRAM && TitleCard->suppressCB != Zone_TitleCard_SupressCB) {
#else
    if (saveRAM) {
#endif
        saveRAM->lives    = player->lives;
        saveRAM->score    = player->score;
        saveRAM->score1UP = player->score1UP;
#if MANIA_USE_PLUS
        saveRAM->continues      = globals->continues;
        saveRAM->characterFlags = globals->characterFlags;
        saveRAM->stock          = globals->stock;
        saveRAM->playerID       = globals->playerID;
#endif
    }

    globals->restartRings    = player->rings;
    globals->restart1UP      = player->ringExtraLife;
    globals->restartPowerups = player->shield | (player->hyperRing << 6);
}
void SaveGame_LoadPlayerState(void)
{
    SceneInfo->milliseconds = globals->restartMilliseconds;
    SceneInfo->seconds      = globals->restartSeconds;
    SceneInfo->minutes      = globals->restartMinutes;

    Player->rings         = globals->restartRings;
    Player->ringExtraLife = globals->restart1UP;
    Player->powerups      = globals->restartPowerups;

    globals->restartRings    = 0;
    globals->restart1UP      = 100;
    globals->restartPowerups = 0;
}
void SaveGame_ResetPlayerState(void)
{
    globals->restartMilliseconds = 0;
    globals->restartSeconds      = 0;
    globals->restartMinutes      = 0;
    globals->restartRings        = 0;
    globals->restart1UP          = 0;
    globals->restartPowerups     = 0;

    if (Player) {
        Player->rings         = globals->restartRings;
        Player->ringExtraLife = globals->restart1UP;
        Player->powerups      = globals->restartPowerups;
    }
}
void SaveGame_LoadFile_CB(int32 status)
{
#if MANIA_USE_PLUS
    mainFileStatus = status;
    memset(saveRAMEncoreExt, 0, sizeof(saveRAMEncoreExt));
    API_LoadUserFile("SaveDataEncore.bin", saveRAMEncoreExt, sizeof(saveRAMEncoreExt), SaveGame_LoadExtFile_CB);
}

void SaveGame_LoadFile_Finish(int32 status)
{
#endif
    bool32 success = false;
#if MANIA_USE_PLUS
    if (status == STATUS_OK || status == STATUS_NOTFOUND) {
        success             = true;
        globals->saveLoaded = STATUS_OK;
    }
    else {
        success             = false;
        globals->saveLoaded = STATUS_ERROR;
    }
#else
    if (status) {
        success             = true;
        globals->saveLoaded = STATUS_OK;
    }
    else {
        success             = false;
        globals->saveLoaded = STATUS_ERROR;
    }
#endif

    if (SaveGame->loadCallback) {
        Entity *store = SceneInfo->entity;
        if (SaveGame->loadEntityPtr)
            SceneInfo->entity = SaveGame->loadEntityPtr;

        SaveGame->loadCallback(success);
        SceneInfo->entity = store;

        SaveGame->loadCallback  = NULL;
        SaveGame->loadEntityPtr = NULL;
    }
}
#if MANIA_USE_PLUS
// SaveData.bin is written; then the Encore extension (only when it has data or the file exists), then the caller's callback
static void SaveGame_SaveExtFile_CB(int32 status)
{
    encoreExtFile = encoreExtFile || status == STATUS_OK;
    SaveGame_SaveFile_CB(mainFileStatus == STATUS_OK && status == STATUS_OK ? STATUS_OK : STATUS_ERROR);
}

void SaveGame_SaveMainFile_CB(int32 status)
{
    bool32 hasData = encoreExtFile;
    for (int32 i = 0; !hasData && i < (int32)(sizeof(saveRAMEncoreExt) / sizeof(int32)); ++i) hasData = saveRAMEncoreExt[i] != 0;

    if (!hasData) {
        SaveGame_SaveFile_CB(status);
        return;
    }
    mainFileStatus = status;
    API_SaveUserFile("SaveDataEncore.bin", saveRAMEncoreExt, sizeof(saveRAMEncoreExt), SaveGame_SaveExtFile_CB, false);
}
#endif

void SaveGame_SaveFile_CB(int32 status)
{
    if (SaveGame->saveCallback) {
        Entity *store = SceneInfo->entity;
        if (SaveGame->saveEntityPtr)
            SceneInfo->entity = SaveGame->saveEntityPtr;

#if MANIA_USE_PLUS
        SaveGame->saveCallback(status == STATUS_OK);
#else
        SaveGame->saveCallback();
#endif

        SceneInfo->entity = store;

        SaveGame->saveCallback  = NULL;
        SaveGame->saveEntityPtr = NULL;
    }
}

bool32 SaveGame_AllChaosEmeralds(void)
{
    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    return saveRAM->collectedEmeralds == 0b01111111;
}

bool32 SaveGame_GetEmerald(uint8 emeraldID)
{
    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    return (saveRAM->collectedEmeralds >> emeraldID) & 1;
}
void SaveGame_SetEmerald(uint8 emeraldID)
{
    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    saveRAM->collectedEmeralds |= 1 << emeraldID;
}

void SaveGame_ClearCollectedSpecialRings(void)
{
    SaveRAM *saveRAM               = SaveGame_GetSaveRAM();
    saveRAM->collectedSpecialRings = 0;
}
bool32 SaveGame_GetCollectedSpecialRing(uint8 id)
{
    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    return saveRAM->collectedSpecialRings & (1 << (16 * Zone->actID - 1 + id));
}
void SaveGame_SetCollectedSpecialRing(uint8 id)
{
    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    saveRAM->collectedSpecialRings |= 1 << (16 * Zone->actID - 1 + id);
}

#if GAME_INCLUDE_EDITOR
void SaveGame_EditorDraw(void) {}

void SaveGame_EditorLoad(void) {}
#endif

void SaveGame_Serialize(void) {}

#if MANIA_USE_PLUS
// sonicmania-mobile: remember which act of the current zone the player is in, so a save resumes
// there instead of always at act 1. Called from Zone_StageLoad for every gameplay scene.
static int32 SaveGame_ResumeBase(int32 zoneID, bool32 encore)
{
    return encore ? TimeAttackData_GetEncoreListPos(zoneID, ACT_1, CHAR_SONIC) : TimeAttackData_GetManiaListPos(zoneID, ACT_1, CHAR_SONIC);
}

void SaveGame_TrackResumePoint(void)
{
    if (!isMainGameMode() || globals->saveSlotID == NO_SAVE_SLOT || globals->saveLoaded != STATUS_OK)
        return;

    int32 zoneID = Zone_GetZoneID();
    if (zoneID < ZONE_GHZ || zoneID > ZONE_TMZ)
        return;

    SaveRAM *saveRAM = SaveGame_GetSaveRAM();
    if (!saveRAM || saveRAM->saveState == SAVEGAME_COMPLETE || saveRAM->zoneID != zoneID)
        return;

    bool32 encore = isEncoreLevels();

    // scene index inside the "Mania Mode" / "Encore Mode" category (the menu adds it to the category start)
    uint16 listPos  = SceneInfo->listPos;
    uint8 category  = SceneInfo->activeCategory;
    RSDK.SetScene(encore ? "Encore Mode" : "Mania Mode", "");
    bool32 inList   = SceneInfo->activeCategory == category && listPos >= SceneInfo->listPos;
    int32 index     = listPos - SceneInfo->listPos;
    SceneInfo->listPos        = listPos;
    SceneInfo->activeCategory = category;
    if (!inList)
        return;

    int32 base = SaveGame_ResumeBase(zoneID, encore);
    if (index < base || index > base + 3)
        return;

    int32 marker = SAVEGAME_RESUME_PACK(zoneID, index);
    int32 setup  = saveRAM->zoneTimes[SAVEGAME_SETUP_SLOT];
    SaveGame_StoreSetup(saveRAM);
    if (saveRAM->zoneTimes[SAVEGAME_RESUME_SLOT] != marker || saveRAM->zoneTimes[SAVEGAME_SETUP_SLOT] != setup) {
        saveRAM->zoneTimes[SAVEGAME_RESUME_SLOT] = marker;
        LogHelpers_Print("sonicmania-mobile: resume point zone %d scene %d", zoneID, index);
        SaveGame_SaveFile(NULL);
    }
}

// returns the scene index (relative to the category start) to resume this zone at, or -1 for the usual act 1
int32 SaveGame_GetResumeIndex(SaveRAM *saveRAM, int32 zoneID, bool32 encore, int32 characterID)
{
    UNUSED(characterID);
    if (!saveRAM || zoneID < ZONE_GHZ || zoneID > ZONE_TMZ)
        return -1;

    int32 marker = saveRAM->zoneTimes[SAVEGAME_RESUME_SLOT];
    if ((marker & 0xFF000000) != SAVEGAME_RESUME_MAGIC || ((marker >> 8) & 0xFF) != zoneID + 1)
        return -1;

    int32 index = marker & 0xFF;
    int32 base  = SaveGame_ResumeBase(zoneID, encore);
    if (index < base || index > base + 3)
        return -1;
    return index;
}

// sonicmania-mobile (#37): load the slot's play setup into the globals. Returns false (and leaves playerID alone)
// for a save without one; the swap style then follows the mode's own rules.
static bool32 SaveGame_ApplySetupInner(SaveRAM *saveRAM)
{
    globals->swapStyle    = globals->gameMode == MODE_ENCORE ? SWAPSTYLE_ENCORE : SWAPSTYLE_NONE;
    globals->encoreLevels = false;
    globals->swapPair     = 0;
    if (!saveRAM)
        return false;

    int32 setup = saveRAM->zoneTimes[SAVEGAME_SETUP_SLOT];
    if (!SAVEGAME_SETUP_VALID(setup))
        return false;

    int32 lead  = SAVEGAME_SETUP_LEAD(setup);
    int32 buddy = SAVEGAME_SETUP_BUDDY(setup);
    if (buddy == lead)
        buddy = ID_NONE;
    globals->playerID     = lead | (buddy << 8);
    globals->swapStyle    = SAVEGAME_SETUP_SWAP(setup);
    globals->encoreLevels = SAVEGAME_SETUP_ENCORELV(setup);
    if (globals->swapStyle > SWAPSTYLE_ENCORE || (globals->swapStyle != SWAPSTYLE_NONE && !buddy && globals->gameMode != MODE_ENCORE))
        globals->swapStyle = SWAPSTYLE_NONE;
    if (globals->gameMode == MODE_MANIA && globals->swapStyle == SWAPSTYLE_ENCORE) {
        // #38: Encore swapping between the two chosen characters on the Mania levels: no character pool
        globals->swapPair       = globals->playerID;
        globals->stock          = ID_NONE;
        globals->characterFlags = 0;
    }
    return true;
}

// the swap style the game now plays under is told to the host too (SM_VIDEOSETTING_SWAP), whoever chose it: the app's setup word or the
// game's own menu, so a host button that follows it (SWAP) is right on both starts
bool32 SaveGame_ApplySetup(SaveRAM *saveRAM)
{
    bool32 valid = SaveGame_ApplySetupInner(saveRAM);
    RSDK.SetVideoSetting(SM_VIDEOSETTING_SWAP, globals->swapStyle);
    return valid;
}

// sonicmania-mobile (#39): a setup word from outside (direct start v2) corrected by the rules the menus allow: characters
// that exist (Mighty and Ray need Plus), a buddy that differs from the lead, FREE swapping needs a buddy, and Encore
// swapping is only for Encore mode. Returns the packed word for a game started in that mode (0 = no valid setup).
int32 SaveGame_SanitizeSetup(int32 word, bool32 encoreMode, bool32 plus)
{
    if (!SAVEGAME_SETUP_VALID(word))
        return 0;

    int32 allowed = ID_SONIC | ID_TAILS | ID_KNUCKLES | (plus ? ID_MIGHTY | ID_RAY : 0);
    int32 lead    = SAVEGAME_SETUP_LEAD(word);
    int32 buddy   = SAVEGAME_SETUP_BUDDY(word);
    int32 swap    = SAVEGAME_SETUP_SWAP(word);
    if (!(lead & allowed) || (lead & (lead - 1)))
        lead = ID_SONIC;
    if (!(buddy & allowed) || (buddy & (buddy - 1)) || buddy == lead)
        buddy = ID_NONE;
    if (swap > SWAPSTYLE_ENCORE || (swap == SWAPSTYLE_FREE && !buddy) || (swap == SWAPSTYLE_ENCORE && !encoreMode))
        swap = SWAPSTYLE_NONE;
    return SAVEGAME_SETUP_PACK(lead, buddy, swap, encoreMode);
}

// sonicmania-mobile (#37): keep the current lead / buddy order (after free swaps) in a slot that has a setup
void SaveGame_StoreSetup(SaveRAM *saveRAM)
{
    if (!saveRAM || !SAVEGAME_SETUP_VALID(saveRAM->zoneTimes[SAVEGAME_SETUP_SLOT]))
        return;
    int32 lead = GET_CHARACTER_ID(1), buddy = GET_CHARACTER_ID(2);
    if (globals->gameMode == MODE_MANIA && globals->swapStyle == SWAPSTYLE_ENCORE && (globals->swapPair >> 8)) {
        // #38: a fallen character is back next act: keep the pair, the current lead in front
        int32 a = globals->swapPair & 0xFF, b = (globals->swapPair >> 8) & 0xFF;
        buddy   = lead == b ? a : b;
        lead    = lead == b ? b : a;
    }
    saveRAM->zoneTimes[SAVEGAME_SETUP_SLOT] = SAVEGAME_SETUP_PACK(lead, buddy, globals->swapStyle, globals->encoreLevels);
}
#endif
