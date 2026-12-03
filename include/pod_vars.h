/* pod_vars.h - readable declarations of global variables, for the
 * hand-written modules (included by pod.h, after the module headers).
 * Every object is declared once, here or in another shared header, with
 * the type its users agree on.  Objects are defined by asm/data*.asm;
 * the addresses are those of the original program. */
#ifndef POD_VARS_H
#define POD_VARS_H

#include "pod_shared.h"

/* party */
extern struct Player   *PartyList;      /* $757A4 first party member */
extern struct Player   *CurrentPlayer;  /* $757A8 selected party member */
extern uint8_t            PartyOrderMoving; /* $74990 party order menu: moving a member */

/* menus and text lists */
extern uint8_t *TextListPool;             /* $757C2 pool the text list lines come from */
extern char  *EmptyTextPtr;             /* $7347A an empty string */
extern char  *ExitTextPtr;              /* $73542 the "Exit" menu entry */

/* menus */
extern uint8_t MenuSelection;             /* $757B0 entry highlighted in the current menu */
extern uint8_t SpecialChoiceFlag;         /* $757C6 the last menu answer was a key (member cycling, Esc) */
extern uint8_t MenuEntries[40];           /* $757C8 enabled entries of the next menu ($FF = all) */
extern uint8_t PlayerChoiceMode;          /* $757F0 menus pick a party member */
extern uint8_t *CampMagicMenuText;        /* $7359E entries of the camp magic menu */
extern char *PartyOrderTitle;           /* $734B6 */
extern uint8_t *PartyOrderMenuText;       /* $73536 */
extern uint8_t *MsgHasBeenSelected;       /* $733DE */
extern uint8_t *DifficultyMenuText;       /* $735A6 */
extern char *GameSpeedLabel;            /* $733E2 */
extern char *GameSpeedTitle;            /* $734BA */
extern uint8_t *GameSpeedMenuText;        /* $7353A */
extern uint8_t *AltMenuText;              /* $735A2 */

/* spells */
extern int8_t ExtraMageSpells;            /* $757B1 magic-user spells allowed beyond the table */
extern uint8_t SpellListFlag;             /* $757C0 flag passed to the spell list (SpellListMenu) */

/* game state */
extern struct GameVars *GameVars;       /* $757AC saved game state (ECL variables) */

/* spells */
extern struct Player *FirstSpellTarget; /* $757F2 target of the spell being cast */
extern uint8_t CastingSpell;              /* $758E2 spell being cast */
extern void (*SpellHandlers[])(void);   /* $758E4 one handler per spell */
extern uint8_t EffectAddSuppressed;       /* $75B10 RemoveEffect without the removal messages */

/* rules tables */
extern struct SpellInfo SpellTable[];   /* $72726 */
extern uint8_t BitMasks[8];               /* $721A8 1 << n */
extern char *EffectNames[];             /* $71FA8 name of each effect type (EF_ constants) */

/* rest time shown in the camp menu ($757B2...) */
extern struct RestTime RestTimeField;   /* $757B2 rest time of the camp menu (RestMinutes ... are its words) */
extern uint16_t RestMinutes;               /* $757B4 units of minutes */
extern uint16_t RestTensOfMinutes;         /* $757B6 */
extern uint16_t RestHours;                 /* $757B8 */

/* a global used by the original as a loop counter */
extern int8_t LoopCounter;                /* $757A2 */

/* object pools (struct MemPool, set up by InitObjectPools) */
extern struct MemPool PlayerPool;       /* $772D2 the Player records */
extern struct MemPool ItemPool;         /* $76AE0 the Item records (also TextListPool) */
extern struct MemPool EclStackPool;     /* $7743E the GOSUB return stack nodes */

/* items and money */
extern struct ItemRecord *ItemDataBlock; /* $76E96 records of ITEM.DAT (ITEM_RECORDS); also written as padding to the vault and save files */
extern int32_t PooledMoney[3];          /* $76C40 coins in the party pool, per type (COIN_*) */
extern struct Player *LastTradePartner; /* $77A6E member chosen for the last trade (also the last spell target) */
extern struct Player *PartyRowToRedraw; /* $77938 member whose row PrintPartyRow redraws too */

/* ECL scripts */
extern struct EclReturn *EclReturnStack; /* $772BC GOSUB return stack (NULL: empty) */
extern uint8_t JournalAnswers[JA_MARKS];   /* $77924 marks of the journal word check (JA_*) */
extern uint8_t EncounterPicShown[2];    /* $772B8 [0] the encounter sprite is loaded, [1] its picture is shown (EventPicShown) */
extern struct PicInfo EventPicture;     /* $77434 the event picture (LoadPicFile) */
extern char CheatCode[22];              /* $76E52 program argument that enables the cheats */

/* camp and rest */
extern struct StudyState StudyState;    /* $75B81 learning spells while resting */
extern char CampPicFileName[21];        /* $75B2B picture to show again after the camp ("" none) */

/* 3D view and maps */
extern int16_t CurrentWallSet;          /* $75F2C wall set of the backdrop (0: none), followed by CurrentWallSet2 */
extern struct PictureSlot *BackdropPicture;      /* $779EC backdrop of the 3D view (followed by SkyGroundPicture) */
extern struct PictureSlot *MapIconSets[3];      /* $77A5C pictures of the map icon sets (NULL: not loaded) */

/* resources and libraries */
extern int8_t ResourceIndex[48];        /* $77DF0 resource id (RESOURCE_IDS) -> group; bit 7 ($FF): not loaded */
extern int8_t ResourceGroupOrder[48];   /* $752BC groups, from the least recently used */
extern GlibConverter LibConverters[4];  /* $77EF6 converter of each library signature (MAX_LIB_SIGNATURES = 3 used) */
extern void (*DiskPromptHook)(int16_t kind, int16_t disk, char *text); /* $7509E shows the disk requests (NULL: none) */

/* screen */
extern void *ScreenWindow0;             /* $77F36 intuition Window of screen 0 */
extern void *ScreenWindow1;             /* $77F3E intuition Window of screen 1 */

/* sound and music */
extern struct SndMsgPort *SndReplyPort; /* $7487E reply port of the write requests (those not playing wait in it) */
extern struct SndMsgPort *SndReplyPort2; /* $74882 reply port of the flush/volume requests */
extern uint32_t SndTempoRampTime;       /* $747B6 duration of the tempo slide (<< 8; 0: none) */
extern struct TaskData *MusicTask;      /* $755E4 the music task (AllocMem) */

#endif
