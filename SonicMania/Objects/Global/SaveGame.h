#ifndef OBJ_SAVEGAME_H
#define OBJ_SAVEGAME_H

#include "Game.h"

typedef enum {
    SAVEGAME_BLANK,
    SAVEGAME_INPROGRESS,
    SAVEGAME_COMPLETE,
} SaveGameStates;

// sonicmania-mobile (#42): Encore save banks. 0-2 are records 10-12 of SaveData.bin, 3-7 are in SaveDataEncore.bin
#define SAVEGAME_ENCORE_BANKS      (8)
#define SAVEGAME_ENCORE_MAIN_BANKS (3)
#define SAVEGAME_ENCORE_EXT_BANKS  (SAVEGAME_ENCORE_BANKS - SAVEGAME_ENCORE_MAIN_BANKS)

typedef enum {
    SAVERECALL_NORMAL,
    SAVERECALL_DISABLED,
    SAVERECALL_BROKENITEMBOX,
} SaveRecallStates;

// Using a seperate SaveRAM struct
// Normally (and officially) the EntitySaveGame struct was used here
// but due to v5U updating the entity (and thus the SaveGame "spec")
// EntitySaveGame is no longer easily compatible across versions
// so I gave it dummy data and will be using this struct to interact with saveRAM
typedef struct {
    uint8 padding[0x58];

    int32 saveState;
    int32 characterID;
    int32 zoneID;
    int32 lives;
    int32 score;
    int32 score1UP;
    int32 collectedEmeralds;
    int32 continues;
    int32 storedStageID;
    int32 nextSpecialStage;
    int32 collectedSpecialRings;
    int32 medalMods;
#if MANIA_USE_PLUS
    //(AIZ if encore) + GHZ-TMZ + (ERZ if not encore)
    // Bonus stage is [28]
    // Special stage is [29]
    // the rest are unused
    int32 zoneTimes[32];
    int32 characterFlags;
    int32 stock;
    int32 playerID; // encore playerID
#endif
} SaveRAM;

// sonicmania-mobile: resume point (Mania + Encore saves) kept in the unused zoneTimes[31].
// Written whenever a story act loads; holds the scene index inside its category so act 2, act 3
// and character-specific acts (MSZ1 Knuckles) all come back exactly. 0 / no magic = act 1.
#define SAVEGAME_RESUME_SLOT  (31)
#define SAVEGAME_RESUME_MAGIC (0x5D000000)
#define SAVEGAME_RESUME_PACK(zone, idx) (SAVEGAME_RESUME_MAGIC | ((((zone) + 1) & 0xFF) << 8) | ((idx) & 0xFF))

// sonicmania-mobile (#37): play setup kept in the unused zoneTimes[30]: lead, buddy (ID_* bits), swap style,
// Encore levels. No magic = a save from before: the slot's own character and mode rules.
#define SAVEGAME_SETUP_SLOT  (30)
#define SAVEGAME_SETUP_MAGIC (0x5E000000)
#define SAVEGAME_SETUP_PACK(lead, buddy, swap, encoreLv)                                                                                    \
    (SAVEGAME_SETUP_MAGIC | ((lead) & 0xFF) | (((buddy) & 0xFF) << 8) | (((swap) & 0xF) << 16) | (((encoreLv) & 1) << 20))
#define SAVEGAME_SETUP_LEAD(v)    ((v) & 0xFF)
#define SAVEGAME_SETUP_BUDDY(v)   (((v) >> 8) & 0xFF)
#define SAVEGAME_SETUP_SWAP(v)    (((v) >> 16) & 0xF)
#define SAVEGAME_SETUP_ENCORELV(v) (((v) >> 20) & 1)
#define SAVEGAME_SETUP_VALID(v)   (((v) & 0xFF000000) == SAVEGAME_SETUP_MAGIC && SAVEGAME_SETUP_LEAD(v))
// sonicmania-mobile (#39): a direct start's setup word also carries per-run option bits in bits 21-23, which are never
// saved (SAVEGAME_SETUP_PACK leaves them out). They need the magic only (the lead may be 0 when only options are sent).
#define SAVEGAME_OPT_FLIGHTCANCEL          (1 << 22) // flight cancel: Down + Jump drops a Tails you control out of flight
#define SAVEGAME_OPT_NOSIDEKICKFLIGHT      (1 << 21) // #41: sidekick flight assist off: an AI sidekick Tails does not fly
#define SAVEGAME_SETUP_HASMAGIC(v) (((v) & 0xFF000000) == SAVEGAME_SETUP_MAGIC)
#define SAVEGAME_SETUP_OPTIONS(v)  (SAVEGAME_SETUP_HASMAGIC(v) ? ((v) & (7 << 21)) : 0)

// Object Class
struct ObjectSaveGame {
#if !MANIA_USE_PLUS
    RSDK_OBJECT
    Entity *loadEntityPtr;
    void (*loadCallback)(bool32 success);
    Entity *saveEntityPtr;
    void (*saveCallback)(void);
#else
    Entity *loadEntityPtr;
    void (*loadCallback)(bool32 success);
    Entity *saveEntityPtr;
    void (*saveCallback)(bool32 success);
#endif
    SaveRAM *saveRAM;
    int32 unused1;
};

// Entity Class
struct EntitySaveGame {
    RSDK_ENTITY
    // padding to match whatever it would be normally
    // not required, but its for safety :)
    uint8 padding[sizeof(SaveRAM) - sizeof(Entity)];
};

extern ObjectSaveGame *SaveGame;

// Standard Entity Events
void SaveGame_Update(void);
void SaveGame_LateUpdate(void);
void SaveGame_StaticUpdate(void);
void SaveGame_Draw(void);
void SaveGame_Create(void *data);
void SaveGame_StageLoad(void);
#if GAME_INCLUDE_EDITOR
void SaveGame_EditorDraw(void);
void SaveGame_EditorLoad(void);
#endif
void SaveGame_Serialize(void);

// Funcs
SaveRAM *SaveGame_GetSaveRAM(void);
void SaveGame_PublishEmeralds(void); // sonicmania-mobile
#if MANIA_USE_PLUS
int32 *SaveGame_GetDataPtr(int32 slot, bool32 encore);
#else
int32 *SaveGame_GetDataPtr(int32 slot);
#endif
void SaveGame_LoadSaveData(void);
void SaveGame_LoadFile(void (*callback)(bool32 success));
#if MANIA_USE_PLUS
void SaveGame_SaveFile(void (*callback)(bool32 success));
#else
void SaveGame_SaveFile(void (*callback)(void));
#endif
void SaveGame_SaveLoadedCB(bool32 success);
void SaveGame_LoadFile_Finish(int32 status);
void SaveGame_SaveMainFile_CB(int32 status);
void SaveGame_SaveGameState(void);
void SaveGame_SaveProgress(void);
void SaveGame_ClearRestartData(void);
void SaveGame_SavePlayerState(void);
void SaveGame_LoadPlayerState(void);
void SaveGame_ResetPlayerState(void);
void SaveGame_LoadFile_CB(int32 status);
void SaveGame_SaveFile_CB(int32 status);
bool32 SaveGame_AllChaosEmeralds(void);
bool32 SaveGame_GetEmerald(uint8 emeraldID);
void SaveGame_SetEmerald(uint8 emeraldID);
void SaveGame_ClearCollectedSpecialRings(void);
bool32 SaveGame_GetCollectedSpecialRing(uint8 id);
void SaveGame_SetCollectedSpecialRing(uint8 id);
#if MANIA_USE_PLUS
void SaveGame_TrackResumePoint(void);
int32 SaveGame_GetResumeIndex(SaveRAM *saveRAM, int32 zoneID, bool32 encore, int32 characterID);
bool32 SaveGame_ApplySetup(SaveRAM *saveRAM);
void SaveGame_StoreSetup(SaveRAM *saveRAM);
int32 SaveGame_SanitizeSetup(int32 word, bool32 encoreMode, bool32 plus);
#endif

#endif //! OBJ_SAVEGAME_H
