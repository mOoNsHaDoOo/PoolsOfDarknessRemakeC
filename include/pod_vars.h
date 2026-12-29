/* pod_vars.h - readable declarations of global variables, for the
 * hand-written modules (included by pod.h, after the module headers).
 * Every object is declared once, here or in another shared header, with
 * the type its users agree on.  Objects are defined by asm/data*.asm;
 * the addresses are those of the original program. */
#ifndef POD_VARS_H
#define POD_VARS_H

#include "pod_shared.h"
#include "inventory_vars.h"           /* the variables of the item screens */

/* party */
extern struct Player   *PartyList;      /* $757A4 first party member */
extern struct Player   *CurrentPlayer;  /* $757A8 selected party member */
extern uint8_t            PartyOrderMoving; /* $74990 party order menu: moving a member */

/* menus and text lists */
extern struct MemPool *TextListPool;      /* $757C2 pool the text list lines come from */
extern char  *EmptyTextPtr;             /* $7347A an empty string */
extern char  *ExitTextPtr;              /* $73542 the exit menu entry */

/* menus */
extern uint8_t MenuSelection;             /* $757B0 entry highlighted in the current menu */
extern uint8_t SpecialChoiceFlag;         /* $757C6 the last menu answer is a key code, not an entry
                                             (Esc, Return, directions, member keys) */
extern uint8_t MenuEntries[40];           /* $757C8 the entries of the next menu, in pairs: entry
                                             number, its hot key (BuildMenuHotkeys); $FF: unused */
extern uint8_t PlayerChoiceMode;          /* $757F0 mode of ChooseCharacter while it runs (0
                                             otherwise); read only if PrevKeyToStart, always 0 */
extern char *CampMagicMenuText;        /* $7359E entries of the camp magic menu */
extern char *PartyOrderTitle;           /* $734B6 title of the party order menu */
extern char *PartyOrderMenuText;       /* $73536 its entries: select, place, exit */
extern char *MsgHasBeenSelected;       /* $733DE after the name of the member picked to move */
extern char *DifficultyMenuText;       /* $735A6 the five difficulty levels */
extern char *GameSpeedLabel;            /* $733E2 label of the game speed (with its range) */
extern char *GameSpeedTitle;            /* $734BA title of the game speed menus (camp, combat) */
extern char *GameSpeedMenuText;        /* $7353A their entries: faster, slower, exit */
extern char *AltMenuText;                 /* $735A2 entries of AltMenu (order, drop, speed, icon,
                                             level, exit) */

/* spells */
extern int8_t ExtraMageSpells;            /* $757B1 magic-user spells allowed beyond the table;
                                             only cleared and counted down: always 0 */
extern uint8_t SpellListFlag;             /* $757C0 redraw flag of the memorize list (ListMenu);
                                             only cleared: always 0 */

/* game state */
extern struct GameVars *GameVars;       /* $757AC saved game state (ECL variables) */

/* spells */
extern struct Player *FirstSpellTarget; /* $757F2 target of the spell being cast */
extern uint8_t CastingSpell;              /* $758E2 spell being cast */
extern void (*SpellHandlers[])(void);   /* $758E4 one handler per spell */
extern uint8_t EffectAddSuppressed;       /* $75B10 set around RemoveEffect calls: the periodic
                                             effects removed do not add themselves again
                                             (AddEffectUnlessSuppressed) */

/* rules tables */
extern struct SpellInfo SpellTable[];   /* $72726 the rules of each spell, by spell id */
extern uint8_t BitMasks[8];               /* $721A8 1 << n */
extern char *EffectNames[];             /* $71FA8 name of each effect type (EF_ constants) */

/* rest time shown in the camp menu ($757B2...) */
extern struct RestTime RestTimeField;   /* $757B2 rest time of the camp menu (RestMinutes ... are
                                           its words) */
extern uint16_t RestMinutes;               /* $757B4 units of minutes (0..9) */
extern uint16_t RestTensOfMinutes;         /* $757B6 tens of minutes (0..5) */
extern uint16_t RestHours;                 /* $757B8 hours */

/* combat */
extern uint8_t SideCounts[2];             /* $75CF2 combatants standing on each side ([1]:
                                             EnemySideCount) */
extern uint8_t PrintSlowly;               /* $75E24 PrintTextBox prints slowly, one character at a
                                             time: set by the ECL PRINT while it runs, after a
                                             combat and at the start; cleared when one starts */
extern uint8_t UndeadMonsterCount;        /* $75E27 undead among the monsters loaded */
extern int8_t HitRollValue;               /* $76952 d20 rolled to hit (100: natural 20); the to-hit
                                             events adjust it (< 0: a miss) */
extern struct Item *LastThrownItem;       /* $76954 last item thrown in this combat (in
                                             TreasureItems) */
extern uint8_t AiCanAttack;               /* $76965 the AI combatant has a target it can attack
                                             this turn; after a ranged attack, whether it has
                                             ammunition to go on (MonsterMove reads the last
                                             value) */
extern int16_t DamageAmount;              /* $76AD0 damage being dealt (the effect events may change
                                             it) */
extern uint16_t DamageType;               /* $76AD2 kind of that damage (DMG_* bits) */
extern uint8_t IgnoredTurnEnd;            /* $76AD5 output of AttackTarget, ResetCombatTurn; never
                                             read */
extern uint8_t AttackForbidden;           /* $76AD6 CanAttack: the attack is not made (set by the
                                             effect handlers on its events, e.g. blink) */
extern int8_t SaveRollValue;              /* $77902 d20 of the saving throw being rolled, with
                                             bonuses; the saving throw event adjusts it */
extern uint8_t SavingThrowType;           /* $77903 kind of that saving throw (SAVE_VS_*) */

/* $75CF8: chooses the targets of a spell: ChooseSpellTargets out of
 * combat, ChooseCombatSpellTargets (ai: the computer chooses) in it;
 * the outcome is left in *ok */
extern void (*ChooseSpellTargetsHook)(int16_t spell, int16_t ai, uint8_t *ok);

/* the handler of each effect type (EF_*), called by CallEffectHandler
 * when the effect is added or removed and on the events it reacts to;
 * [127] is called instead while ItemPowerCall is set */
typedef void (*EffectHandler)(struct Player *pl, struct Effect *ef, int16_t removing);
extern EffectHandler EffectHandlers[];   /* $77700 */

/* a global used by the original as a loop counter */
extern int8_t LoopCounter;                /* $757A2 */

/* object pools (struct MemPool, set up by the Init...Pool functions of spell_burst.c) */
extern struct MemPool PlayerPool;       /* $772D2 the Player records */
extern struct MemPool ItemPool;         /* $76AE0 the Item records (also TextListPool) */
extern struct MemPool EclStackPool;     /* $7743E the GOSUB return stack nodes */

/* items and money */
extern struct ItemRecord *ItemDataBlock; /* $76E96 records of ITEM.DAT (ITEM_RECORDS); also written
                                            as padding to the vault and save files */
extern int32_t PooledMoney[3];          /* $76C40 coins in the party pool, per type (COIN_*) */
extern struct Player *LastTradePartner; /* $77A6E member chosen for the last trade (also the last
                                           spell target) */
extern struct Player *PartyRowToRedraw; /* $77938 member whose row PrintPartyRow redraws too */

/* ECL scripts */
extern struct EclReturn *EclReturnStack; /* $772BC GOSUB return stack (NULL: empty) */
extern uint8_t JournalAnswers[JA_MARKS];   /* $77924 marks of the journal word check (JA_*) */
extern uint8_t EncounterPicShown[2];    /* $772B8 [0] the encounter sprite is loaded, [1] its
                                           picture is shown (EventPicShown) */
extern struct PicInfo EventPicture;     /* $77434 the event picture (LoadPicFile) */
extern char CheatCode[22];              /* $76E52 the code that the third program argument must
                                           match to enable the cheats */

/* camp and rest */
extern struct StudyState StudyState;    /* $75B81 learning spells while resting */
extern char CampPicFileName[21];        /* $75B2B the picture file loaded when the camp opened (""
                                           none); never read */

/* 3D view and maps */
extern int16_t CurrentWallSet;          /* $75F2C wall set of the backdrop (0: none), followed by
                                           CurrentWallSlot */
extern struct PictureSlot *BackdropPicture;      /* $779EC backdrop of the 3D view (followed by
                                                    SkyGroundPicture) */
extern struct PictureSlot *MapIconSets[3];      /* $77A5C pictures of the map icon sets (NULL: not
                                                   loaded) */

/* resources and libraries */
extern int8_t ResourceIndex[RESOURCE_IDS];  /* $77DF0 resource id -> group; NO_GROUP: not loaded */
extern int8_t ResourceGroupOrder[48];   /* $752BC groups, the most recently used first */
extern GlibConverter LibConverters[4];  /* $77EF6 converter of each library signature
                                           (MAX_LIB_SIGNATURES = 3 used) */
extern void (*DiskPromptHook)(int16_t kind, int16_t disk, char *text); /* $7509E shows the disk
                                                                          requests (NULL: none) */

/* screen */
extern void *ScreenWindow0;             /* $77F36 intuition Window of screen 0 */
extern void *ScreenWindow1;             /* $77F3E intuition Window of screen 1 */

/* sound and music */
extern struct SndMsgPort *SndReplyPort; /* $7487E reply port of the write requests (those not
                                           playing wait in it) */
extern struct SndMsgPort *SndQuickReplyPort; /* $74882 reply port of the flush and period/volume
                                                requests, sent IOF_QUICK: no message is ever
                                                taken from it */
extern uint32_t SndTempoRampTime;       /* $747B6 duration of the tempo slide (<< 8; 0: none) */
extern struct TaskData *MusicTask;      /* $755E4 the music task (AllocMem) */

/* program mode */
extern uint8_t DemoMode;                  /* $75E23 the demo is playing */
extern uint8_t MagicOn;                   /* $75E28 combat key: the AI also casts spells for the
                                             player characters it moves (cleared at the start) */
extern uint8_t RestInProgress;            /* $75B8A the party is resting (the rest menu is open) */
extern uint8_t TrainingRefused;           /* $76E8A set when a character could not train
                                           * (ends the training loop of a new character) */

/* position of the party in the area; PartyX starts the 6 bytes saved in
 * the game file (x, y, facing ...).  Signed: the original wraps them
 * with signed tests */
extern int8_t PartyX;                     /* $75F20 */
extern int8_t PartyY;                     /* $75F21 */

/* view and pictures */
extern uint8_t AreaViewMode;              /* $77432 the overhead area map replaces the 3D view */
extern uint8_t BigPicId;                  /* $76951 big picture loaded ($FF: none) */
extern uint8_t PicCoversView;             /* $772B6 an event picture or sprite covers the view
                                           * (ShowEventPicture, LoadSprite; cleared when the
                                           * view is redrawn); also passed as the picture
                                           * flag of the menus */
extern int8_t SkyGroundFrame;             /* $779F4 frame of the sky/ground picture (0: none) */
extern int8_t PrevSkyGroundFrame;         /* $779F5 the frame shown before */

/* display (double buffered screens) */
extern uint8_t Colours32;                 /* $738E2 32 colour mode (5 bitplanes) */
extern uint8_t DisplaySuspended;          /* $738D8 the screens are closed */
extern uint8_t NarrowRows;                /* $77F3C bitmap rows of 40 bytes instead of 80 */
extern int16_t ScreenRowWords;            /* $77F3A bytes per bitplane row / 2 */
extern int8_t DrawBufferIndex;            /* $755B0 the screen drawn into (0 or 1) */
extern int8_t VisibleScreen;              /* $755B1 the screen in front (0 or 1) */
extern uint8_t DrawOnVisibleFlag;         /* $755B2 drawing on the visible screen (DrawBufferIndex
                                             == VisibleScreen) */

/* text */
extern uint8_t TextRow;                   /* $76AD4 row of the message area where the next line goes
                                             */
extern uint8_t InputAccepted;             /* $74DE8 the last text input was confirmed (not Esc) */
extern uint16_t PrinterReady;             /* $75700 the last character got out to the printer */
extern int16_t EditorTextColour;          /* $7499E colour of the labels of the editor screens */
extern uint8_t ModifyField;               /* $72368 field being edited in the modify screen
                                             (FIELD_*: 0..5 abilities, 6 name, 7 hit points) */

/* texts of the menus and questions (pointers to strings in DATA) */
extern char *ChoiceMenuText;              /* $734E6 entries: select and exit */
extern char *ShopListTitle;               /* $734CE title of the item lists */
extern char *ContinueChoiceText;          /* $731BE text of the choice to go on */
extern char *TextAbortSpell;              /* $732AA question: abort the spell? (casting cancelled,
                                             no fire shield type chosen) */
extern char *TextQuitGame;                /* $73322 question: leave the game or not */


/* sizes of the tables below */
#define FILE_SLOTS          8           /* FileHandles: files open at once */
#define GROUP_NAME_SIZE     14          /* bytes of a ResourceGroupNames entry */
#define MAX_LIB_SIGNATURES  3           /* LibSignatures: library formats known */
#define TURN_ORDER_SIZE     73          /* TurnOrder: entries 1..72 are used */

/* ------------------------------------------------------------------ */
/* variables used by several modules                                   */
/* ------------------------------------------------------------------ */

extern struct RaceLimits RaceAbilityLimits[];    /* $71040 least and greatest scores, by race */
extern struct RaceClasses RaceClassLists[];      /* $710A0 classes each race may take */
extern struct ClassAlignments ClassAlignmentTable[]; /* $7123E alignments allowed, by class */
extern int8_t DirDX[9];                          /* $71C2C step of each direction 0..7 (x; 8: none)
                                                    */
extern int8_t DirDY[8];                          /* $71C35 step of each direction (y); [5..7] are
                                                    also the first bytes of CombatTileInfo */
#define DISEASE_EFFECT_COUNT 4                  /* DiseaseEffects */
#ifdef POD_HOST
/* (host: no size, the loops read [4] on purpose and gcc -O2 would drop that
 * iteration, -Waggressive-loop-optimizations; phase 7) */
extern uint8_t DiseaseEffects[];
#else
extern uint8_t DiseaseEffects[DISEASE_EFFECT_COUNT];
#endif
                                                /* $71DA2 the effects a temple cure of disease
                                                    removes (EF_HELPLESS, EF_DISEASED, the two
                                                    drains), but read as [1..4]: [0] is skipped
                                                    and [4] is the first byte of the next table
                                                    (CombatEndEffects: the snakes effect), sic */
extern uint8_t CloudPartDir[];                   /* $71DC7 [1..9]: direction of a cloud cell from
                                                    its centre */
extern struct ClassThac0 ClassThac0Table[];      /* $71DE0 THAC0 by class and level */
extern uint8_t ClassWeaponMasks[7];              /* $71E7A weapons usable by each class */
extern uint8_t AreaStyleBigPics[];               /* $71FA3: big picture of each area style */
extern uint16_t MenuMode;                        /* $7235E menu waiting (MENU_MODE_*) */
extern uint8_t PartyListReclick;                 /* $72362 the selected member was clicked again */
extern char *SpellNames[];                       /* $7250A name of each spell */
extern char SpellLevelHeaders[][41];             /* $72FE6 header line of each spell level in the
                                                    spell lists */
extern uint16_t MapIconSetIds[];                 /* $731B2 picture block of each icon set ($FFFF:
                                                    none) */
extern char *TextPressToContinue;             /* $731BA menu text asking for Return to go on */
#define PressButtonText  TextPressToContinue      /* $731BA the same, as the scripts use it */
extern char *ClassNames[];                       /* $731C2 classes and class combinations */
extern char *RaceNames[];                        /* $7320A races */
extern char *AlignmentNames[];                   /* $73226 alignments */
extern char *SexNames[];                         /* $7324A sexes */
extern char *StatusNames[];                      /* $7325E names of the Player.status values */
extern uint8_t PartyMenuEnabled[PM_BUTTONS];     /* $73286 the buttons enabled (one flag each) */
extern char *AimRangeLabel;                      /* $733F2 label of the range */
extern char *AimMenuTitle;                       /* $734BE title of the aiming menu */
extern char *SourceMenuText;                  /* $7351A its entries: this game, secret disk, exit */
extern char *SaveSlotMenu;                       /* $73532 entries A .. J */
extern int16_t WaitPointerImage;                 /* $7385E pointer library (< 0: the default
                                                    pointers); SetWaitPointer is never called:
                                                    always -1 */
extern uint8_t UseDiskVolumes;                   /* $73882 the disks have volume names */
extern uint8_t SaveDiskLetter;                   /* $73888 letter of the save disk */
extern int16_t DriveOfDisk[];                    /* $7388A drive of each disk (0 none, 1 DF0:, 2
                                                    DF1:) */
extern uint8_t *DBBuffer;                        /* $73894 work buffer of the text decode tables
                                                    (AllocDBBuffer, TextHuffmanTable) */
extern uint16_t Palette[32];                     /* $7398C colours of the two screens (RGB4) */
extern int8_t GamePortOpen;                      /* $73E12 the joystick port is open
                                                    (OpenGamePort, never called: always 0) */
extern int32_t  FileHandles[FILE_SLOTS];         /* $73E2E -1 = free */
extern struct AudioChannel AudioChannelRequests[4]; /* $73F24 audio request of each channel
                                                       (samples of the sound effects) */
extern GadgetHandler *GadgetClasses[7];          /* $73F46 handler of each class (1..7) */
extern uint8_t InputOpen;                        /* $73F62 input.device and the input handler
                                                    are open (OpenInput) */
extern struct SndVoice SndVoices[4];             /* $74538 the four hardware voices */
extern struct SndChannel SndChannels[16];        /* $74608 the channels of the scores */
extern struct SndChannel SndSfxChannel;          /* $74748 notes and samples of the game */
extern struct SndScore SndScores[8];             /* $7475C the scores */
extern uint8_t MusicTargetVolume;                /* $7479E volume asked by ToggleMusic (full or
                                                    0), taken at the next tick */
extern volatile uint8_t MusicStatus;             /* $747A0 copy of the public SndFlags bits (bit 0:
                                                    a score is playing) */
extern uint8_t MusicVolumeChanged;               /* $747A1 MusicTargetVolume changed: the next
                                                    tick takes it over */
extern uint32_t SndNextSampleHandle;             /* $747A2 handle of the next sample played */
extern int32_t SndTickTime;                      /* $747B2 (milliseconds << 8) per vertical blank */
extern struct SndScore *SndCurrentScore;         /* $747CA the score played */
extern uint16_t SndVblankRate;                   /* $747FA ticks per second */
extern uint16_t MusicMasterVolume;               /* $747FE 0..64 */
extern uint16_t MusicFilterOn;                   /* $74800 filter wanted by the music */
extern uint8_t SndVoicesInUse;                   /* $7480F voices taken (counted, never read) */
extern uint8_t SndFlags;                         /* $74811 SNDF_* */
extern struct SndMemory *SndMemBlock;            /* $7486E driver memory */
extern struct PodIOAudio *SndOpenRequest;        /* $74872 the request that opened audio.device */
extern struct PodIOAudio *SndStopRequest;        /* $74876 CMD_FLUSH, model of the others */
extern struct PodIOAudio *SndPerVolRequest;      /* $7487A ADCMD_PERVOL */
extern struct SndDeviceBase *SndAudioDevice;     /* $74886 NULL: not open */
extern uint8_t IconEditorDone;                   /* $74994 leave the editor */
extern struct Player *IconSpareCopy;             /* $74996 the changes put aside by the undo
                                                    button (a second click brings them back) */
extern struct Player *IconUndoBuffer;            /* $7499A the character when the editor started */
extern int16_t  IconGridClickX;                  /* $749A6 where the grid was clicked last (column)
                                                    */
extern int16_t  IconGridClickY;                  /* $749A8 where the grid was clicked last (row) */
extern int16_t  IconColourChoice;                /* $749AC colour gadget chosen (1..12) */
extern uint16_t IconColourSlot;                  /* $749AE part of the icon (index of icon_colour)
                                                    */
extern uint16_t IconColourNibble;                /* $749B0 0: first colour (high nibble), 1: second
                                                    */
extern uint8_t IconEditorMode;                   /* $749B2 page of the editor: 0 main, 1 heads, 2
                                                    bodies */
extern int16_t  CreationLabelColour;             /* $749B4 colour of the labels of the race and
                                                    class screen */
extern int16_t  ClassListChoice;                 /* $749B6 class radio buttons (class + 1) */
extern int16_t  SexChoice;                       /* $749B8 sex radio buttons (sex + 1) */
extern uint16_t AlignmentMoralAxis;              /* $749BA 1 good, 2 neutral, 3 evil */
extern uint16_t AlignmentLawAxis;                /* $749BC 1 lawful, 2 neutral, 3 chaotic */
extern int16_t  RaceChoice;                      /* $749BE race radio buttons (race + 1) */
extern uint8_t ModifyingNewCharacter;            /* $749C0 the character being edited is a new one
                                                    */
extern uint8_t PictureLoadMode;                  /* $74D7C how LoadPicture reads it (READ_*) */
extern char *PictureLoadName;                    /* $74D7E name of the resource group */
extern int16_t PictureLoadVariant;               /* $74D82 variant: digit at the end of the name */
extern int16_t PictureLoadGroup;                 /* $74D84 resource group receiving it */
extern int16_t PictureLoadId;                    /* $74D86 number of the picture to read */
extern struct PictureSlot PictureSlots[16];      /* $74D88 the pictures loaded (resource -1:
                                                    free) */
extern struct Player *SavedCurrentPlayer;        /* $74E14 CurrentPlayer before the script changed
                                                    it */
extern uint8_t EclPlayerChanged;                 /* $74E18 LOAD CHARACTER changed CurrentPlayer */
extern uint8_t EclNewProgram;                    /* $74E19 a NEW ECL replaced the program */
extern uint8_t EclStop;                          /* $74E1A the program stops (EXIT, NEW ECL) */
extern uint8_t MenuBarDrawn;                     /* $74F2C the last PrepareMenuBar drew the bar */
extern int16_t  MenuBarKey;                      /* $74F2E key accepted by the filters */
extern int16_t TargetMapClickX;                  /* $74F86 cell clicked on the combat map: column */
extern int16_t TargetMapClickY;                  /* $74F88 and row (of the view) */
extern uint8_t NameCursor;                       /* $74F91 cursor in the name editor */
extern uint8_t ModifyDone;                       /* $74F92 the editor is left */
extern char   TextScratchBuffer[];               /* $74F9E output of FormatText and SubString */
extern int8_t   LastBigPicId;                    /* $74FF0 last big picture asked for */
extern uint8_t ShopListRedraw;                   /* $74FF2 the list must be drawn again */
extern int8_t MusicOnFlag;                       /* $74FF4 music on (ToggleMusic; LoadSounds
                                                    sets it) */
extern int8_t ModuleSongPlaying;                 /* $74FF6 a song of the music module plays */
extern int8_t MusicModuleLoaded;                 /* $74FF7 the music module is loaded (the module
                                                    player runs) */
extern uint8_t *SoundsData;                      /* $74FF8 SOUNDS.GLB in memory */
extern uint8_t IconIsLarge[];                    /* $74FFC icon slot holds a large (2x2) icon */
extern uint16_t MapIconSetIsDungeon[];           /* $75022 icon set from the dungeon files */
extern uint16_t SongOffsets[];                   /* $7503E start of each song, end of the last */
extern struct SongLibraryHeader SongLibrary;     /* $75088 header of the song library */
extern uint8_t *MusicBuffer;                     /* $75092 the songs of the library */
extern int16_t  MemoryPurgeCount;                /* $752AC groups purged for room (shown by the
                                                    resource dump) */
extern int16_t  GroupPurgeCount;                 /* $752AE groups purged for a free group */
extern int16_t  PeakResourceGroups;              /* $752B0 most groups in use at once */
extern int32_t  ResourceMinFree;                 /* $752B2 least room left so far */
extern uint8_t *ResourceMemEnd;                  /* $752B6 end of the resource memory
                                                    (ResourceTable[0] is its start) */
extern int16_t  ResourceGroupCount;              /* $752BA groups in use */
extern char  ResourceGroupNames[RESOURCE_IDS][GROUP_NAME_SIZE]; /* $752EC name of each group */
extern uint8_t *DecodeTableBuffer;               /* $7558C Huffman decode table of the text library
                                                    (loaded once) */
extern int8_t  JoyButtonPressed;                 /* $755BC set by a press, cleared by the reader */
extern int8_t JoyButtonDown;                     /* $755BD the joystick button is held */
extern int8_t JoystickDir;                       /* $755BE 0 centre, 1-8 */
extern int8_t  MusicTaskAlive;                   /* $755DA the music task is running; it clears this
                                                    when it ends */
extern int8_t  MusicTaskRun;                     /* $755DB cleared to ask the music task to stop */
extern uint8_t *MusicTaskStack;                  /* $755E0 stack of the music task (MUSIC_STACK_SIZE
                                                    bytes) */
extern uint32_t TimerBaseMicros;                 /* $755E8 system time when the timer opened:
                                                    microseconds */
extern uint32_t TimerBaseSeconds;                /* $755EC and seconds (the clocks and TimerSeed
                                                    count from it) */
extern struct TimeRequest *TimerRequest;         /* $755F0 timer.device request that reads the
                                                    system time */
extern int32_t PrinterHandle;                    /* $75702 file handle of PAR: (printer code never
                                                    called) */
extern uint8_t *ToneWaveform;                    /* $7571C short waveform in chip memory */
extern uint8_t GadgetsDrawn;                     /* $7572A the gadgets received GMSG_INIT */
extern uint8_t GadgetsActive;                    /* $7572B a dialog is being built or run */
extern int16_t GadgetCount;                      /* $7572C gadgets added to GadgetTable */
extern Gadget *GadgetBuffer;                     /* $7572E room for MaxGadgets gadgets */
extern int16_t MaxGadgets;                       /* $75732 room of GadgetBuffer, in gadgets */
extern struct PodKeyMapEntry *KeypadKeyMap;      /* $7573E copy of the low keymap with the keypad
                                                    keys changed */
extern struct PodIOStdReq *ConsoleRequestWin0;  /* $75746 console.device on ScreenWindow0: reads its
                                                   keys into ConsoleCharWin0 */
extern struct PodIOStdReq *ConsoleRequestWin1;  /* $7574A console.device on ScreenWindow1: reads its
                                                   keys into ConsoleCharWin1 (also reads the
                                                   keymap) */
extern struct PodInterrupt InputInterrupt;       /* $7574E the input handler */
extern struct PodIOStdReq *InputRequest;         /* $75764 input.device request that adds and
                                                    removes the handler */
extern struct PointerSprite *BlankPointerData;   /* $75776 an empty sprite */
extern struct PointerSprite *PointerImage;       /* $7577A sprite data of the pointer */
extern uint8_t ShiftHeld;                        /* $7577E a shift key was held at the last input
                                                    event other than the mouse */
extern uint8_t RightReleaseTaken;                /* $7577F no right-button release waiting for
                                                    GetMouseRelease (taken, or not come yet) */
extern uint8_t LeftReleaseTaken;                 /* $75780 no left-button release waiting for
                                                    GetMouseRelease (taken, or not come yet) */
extern uint8_t RightButtonUp;                    /* $75781 the right button is up */
extern uint8_t LeftButtonUp;                     /* $75782 the left button is up */
extern uint8_t RightClickTaken;                  /* $75783 no right click pending */
extern uint8_t LeftClickTaken;                   /* $75784 no left click pending */
extern uint8_t LastClickRight;                   /* $75785 the click being read is a right one */
extern int16_t RightReleaseY;                    /* $75786 release of the right click (y) */
extern int16_t RightReleaseX;                    /* $75788 release of the right click (x) */
extern int16_t RightUpY;                         /* $7578A where the right button came up (y) */
extern int16_t RightUpX;                         /* $7578C where the right button came up (x) */
extern int16_t LeftReleaseY;                     /* $7578E release of the left click being read
                                                    (y) */
extern int16_t LeftReleaseX;                     /* $75790 release of the left click being read
                                                    (x) */
extern int16_t LeftUpY;                          /* $75792 where the left button came up (y) */
extern int16_t LeftUpX;                          /* $75794 where the left button came up (x) */
extern int16_t RightDownY;                       /* $75796 where the right button went down (y) */
extern int16_t RightDownX;                       /* $75798 where the right button went down (x) */
extern int16_t LeftDownY;                        /* $7579A where the left button went down (y) */
extern int16_t LeftDownX;                        /* $7579C where the left button went down (x) */
extern int16_t MouseX;                           /* $7579E pointer position, horizontal (ie_X) */
extern int16_t MouseY;                           /* $757A0 pointer position, vertical (ie_Y) */
extern struct Player *SpellTargets[];            /* $757EE [1..SpellTargetCount]: targets of the
                                                    spell or breath (NULL: dropped) */
extern uint8_t FixingInCamp;                     /* $75B11 set while the fix command rests: no spell
                                                    is memorized or scribed */
extern uint16_t RestSteps;                       /* $75B14 rest steps since the last natural healing
                                                    */
extern char  LoadedPicFileName[];                /* $75B16 file of the picture loaded by LoadPicFile
                                                    ("": none) */
extern uint8_t LoadedPicId;                      /* $75B40 id of the picture loaded by LoadPicFile
                                                    (NO_PICTURE: none) */
extern uint8_t SavedPicId;                       /* $75B41 LoadedPicId kept by the camp ($FF: none);
                                                    never read */
extern uint8_t  GameSaved;                       /* $75B42 the game has been saved (no change since)
                                                    */
extern uint8_t PartyGone;                        /* $75B43 the adventure must stop (party removed,
                                                    game to load) */
extern uint8_t MemberHasTimers[0x3d];            /* $75B44 per party member (from 1): may have
                                                    effects with a duration */
extern uint16_t RestEncounterCounter;            /* $75B8C rest steps since the last encounter check
                                                    */
extern uint8_t EnemySideCount;                   /* $75CF3 enemies still fighting */
extern struct Player *TurnOrder[TURN_ORDER_SIZE]; /* $75CFC combatants by initiative, NULL ends */
extern uint8_t TurnOrderIndex;                   /* $75E20 entry of TurnOrder taking its turn */
extern uint8_t CombatRound;                      /* $75E21 combat round (0 before the first one) */
extern uint8_t CombatEndRound;                   /* $75E22 round the combat ends without attacks */
extern uint8_t TurnIsVisible;                    /* $75E25 the view follows the combatant acting (a
                                                    party member, or one the party sees) */
#define CombatViewChanged  TurnIsVisible         /* $75E25 (spells) set: the view follows the
                                                    caster */
extern uint8_t RedrawCombatPanel;                /* $75E26 non zero: ShowCombatantPanel redraws */
extern uint8_t ActionDone;                       /* $75E29 the action asked for went through: the
                                                    combat menu got a usable answer, the step
                                                    forward was taken (DoMoveForward), the target
                                                    choice of a gaze or breath was not cancelled */
extern uint8_t PartyFacing;                      /* $75F22 0..7 (north, north-east, ...) */
extern uint8_t WallAhead;                        /* $75F23 wall type in front of the party (read by
                                                    ECL) */
extern uint8_t SquareFlagsHere;                  /* $75F24 flags of the party's square */
extern int16_t CurrentWallSlot;                  /* $75F2E slot of WallDefs the current wall set
                                                    went into (LoadWallSet; saved with the game) */
extern struct Body Bodies[];                     /* $768F6 [1..BodyCount] combatants down on the
                                                    map: place and the cell under them */
extern uint8_t EnemyDirections;                  /* $768FC directions (bits 0-3) the enemies come
                                                    from */
extern uint8_t CombatantCount;                   /* $768FD combatants in Combatants (1..) */
extern uint8_t BodyCount;                        /* $768FE entries used in Bodies */
extern uint8_t ViewRedrawFlag;                   /* $76950 only cleared (Draw3DView,
                                                    ShowEventPicture, start, StartCombat); never
                                                    read */
extern uint8_t UnusedCombatFlag1;                /* $76958 cleared by InitGame, ResetGameState and
                                                    StartCombat, never read */
extern uint8_t UnusedCombatFlag2;                /* $76959 cleared with UnusedCombatFlag1, never
                                                    read */
extern uint8_t MenuHasKeys;                      /* $7695A the keypad steers the party (Move sets
                                                    it, Esc clears it); only the overland menu tests
                                                    it */
extern uint8_t MoraleValue;                      /* $76961 morale tested by CheckMorale, in %; the
                                                    EVENT_MORALE effects change it */
extern uint8_t EnemyStrength;                    /* $76962 hit points the monsters' side has left, %
                                                    of its maximum (steps of 5) */
extern uint8_t LastMoveDirection;                /* $76963 direction of the monster's last step
                                                    (DIR_NONE at the start of its turn) */
extern uint8_t MonsterBlockedSteps;              /* $76964 times the monster found its step blocked
                                                    in this turn */
extern uint8_t NearCombatants[];                 /* $7696C combatants found by CombatantsNear
                                                    (indexes of Combatants) */
#define NEAR_INDEX(n)  NearCombatants[(n) - 1]   /* the n-th one found (1..) */
extern uint8_t RoundAttacks;                     /* $76ACD attacks of the round (the effects may
                                                    change it) */
extern uint8_t RoundAttacksExtra;                /* $76ACE cleared with it; never read */
extern struct Player *SavedAttackTarget;         /* $76AD8 target before AimCycleTarget's step;
                                                    CanAttack keeps the attacker's target in it */
extern uint8_t SpellTargetCount;                 /* $76C52 targets chosen for the spell */
extern uint8_t AreaSpell;                        /* $76C53 the spell being cast hits an area */
extern uint8_t  FoundCombatant;                  /* $76C58 AreaFound[1].combatant: second one
                                                    FindInArea found (nearest after the searcher) */
extern uint8_t  AreaCount;                       /* $76D44 results of FindInArea (1-based) */
extern int16_t TargetCursorX;                    /* $76D46 cursor square, column (the mouse may move
                                                    it) */
extern int16_t  TargetCursorY;                   /* $76D48 cursor square, row */
extern uint8_t  MouseMovedCursor;                /* $76D4A the mouse moved the cursor: draw it
                                                    again */
extern uint8_t  MouseChoseTarget;                /* $76D4B the mouse clicked the square the cursor
                                                    is on */
extern int16_t AimPendingKey;                    /* $76D4C key waiting from the mouse (low byte), 0
                                                    none */
extern uint8_t SavedIconHead;                    /* $76E77 head before the choice (also: head of
                                                    cell 0) */
extern uint8_t SavedIconBody;                    /* $76E7C body before the choice (also: body of
                                                    cell 0) */
extern uint8_t EditorCancelled;                  /* $76E82 the character editor was left with exit:
                                                    changes dropped */
extern int16_t  EditIconHead;                    /* $76E84 head slider */
extern int16_t  EditIconBody;                    /* $76E86 body slider */
extern int16_t RollScoresChoice;                 /* $76E88 button chosen (gadget number) */
extern uint8_t FreeTraining;                     /* $76E8B cheat: train without experience */
extern struct Player *NewCharacter;              /* $76E8C: the character being created */
extern uint8_t ScreenRedrawn;                    /* $76EA2 the view was covered: RedrawView shows
                                                    the area picture, not the 3D view */
extern uint16_t EclPC;                           /* $76EA4: address of the next ECL byte */
extern uint8_t *EclCode;                         /* $76EA6 ECL program, indexed by ECL address
                                                    ($8000...) */
extern uint8_t EclOperandType[];                 /* $76EAA operand kinds: 0 byte, 1/3 variable, 2
                                                    word, $80 string, $81 string variable */
/* EclOperandType */
#define OPERAND_IMMEDIATE   0                    /* an immediate byte (docs/ECL.md) */
#define OPERAND_VARIABLE    1                    /* a variable (address) */
#define OPERAND_WORD        2                    /* an immediate word */
#define OPERAND_VARIABLE3   3                    /* a variable, too */
#define OPERAND_STRING      0x80                 /* a string; kinds from here on are strings */
#define OPERAND_STRING_VAR  0x81                 /* a string variable */
extern uint8_t EclOperandLo[];                   /* $76EEB: value / low byte of operand n */
extern uint8_t EclOperandHi[];                   /* $76F2C: high byte of operand n */
extern char  EclStrings[][ECL_STRING_SIZE];      /* $76F6E: string operands (1-based) */
#define EclStringBuffer  EclStrings[1]           /* the first string operand */
extern uint8_t AreaJustEntered;                  /* $772B7 set when an area program starts; cleared
                                                    when its view is drawn */
extern uint8_t NextMonsterIconSlot;              /* $772BA icon slot of the next monster loaded
                                                    (from PARTY_ICON_SLOTS) */
extern uint8_t EclCompareFlags[6];               /* $772C0 results of the last COMPARE (CMP_*) */
#define CMP_EQUAL          0
#define CMP_NOT_EQUAL      1
#define CMP_LESS           2
#define CMP_GREATER        3
#define CMP_LESS_EQUAL     4
#define CMP_GREATER_EQUAL  5
extern uint16_t EclEntryStep;                    /* $772C6 script run before each step (1st of the
                                                    five GOTOs at the program start) */
extern uint16_t EclEntryAfterStep;               /* $772C8 script run after each step and when
                                                    searching (2nd) */
extern uint16_t EclEntryCamp;                    /* $772CA script run when the party camps (3rd) */
extern uint16_t EclEntryAfterCamp;               /* $772CC script run after the camp when the party
                                                    rested (4th) */
extern uint16_t EclEntryStart;                   /* $772CE script run on entering the area (5th) */
extern uint8_t GameJustLoaded;                   /* $772D0 a saved game was loaded: the adventure
                                                    loop redraws, then clears it */
extern uint8_t ReadingRecord;                    /* $772D1 set while ReadMonsterRecord reads; never
                                                    read */
extern uint8_t EventPictureShown;                /* $77433 set when an event picture is drawn; never
                                                    read */
extern struct PictureSlot *PicFilePicture;                  /* $77436 picture loaded from the file
                                                               */
extern uint8_t EncounterSpriteLoaded;            /* $7743A: an encounter sprite is loaded */
extern uint8_t PartyMovedFlag;                   /* $7743B: the party moved or turned */
extern uint8_t PrevGameMode;                     /* $7743C mode to go back to */
extern uint8_t EclOpcode;                        /* $7759E opcode of the current command */
extern uint8_t TextColumn;                       /* $7759F column of the text cursor (with
                                                    TextRow) */
extern uint8_t LoadedMonsterCount;               /* $775A1 monsters loaded for the next fight */
extern uint8_t IncomingEffect;                   /* $77702: the effect arriving; 0 when cancelled */
extern uint8_t CriticalHit;                      /* $77900: the last hit was a critical one (roll
                                                    above 16) */
extern uint8_t SaveSucceeded;                    /* $77901 the target made its saving throw */
extern uint8_t DamageDiceCount;                  /* $77904 dice of the last RollDamageDice */
extern struct Player *ActionTarget;              /* $77918 target of the current action */
extern uint8_t MovementRate;                     /* $7791C last movement computed (half squares) */
extern int32_t  MenuTimeout;                     /* $7791E ticks after which a plain menu answers
                                                    MenuTimeoutKey (0: never) */
extern uint8_t MenuTimeoutKey;                   /* $77922 answer of a timed-out menu */
extern uint8_t GroundColour;                     /* $77929 colour of the ground in the 3D view */
extern uint8_t HorizonColour;                    /* $7792A colour of the horizon line */
extern uint8_t SkyLowColour;                     /* $7792B second sky colour (set, never drawn here)
                                                    */
extern uint8_t SkyColour;                        /* $7792C colours of the 3D view (SetSkyGround) */
extern uint8_t  RebuildPartyMenu;                /* $7792E set when the party menu changes; never
                                                    read */
extern int16_t  PartyListY;                      /* $77930 position of the party list gadget: row */
extern int16_t  PartyListX;                      /* $77932 and column (virtual coordinates) */
extern uint8_t PartyListHidden;                  /* $77936 non zero: the party list is not shown */
extern int8_t CombatantViewX[];                  /* $77945 view column of each combatant (index 0
                                                    unused) */
extern int8_t CombatantViewY[];                  /* $77981 row of each combatant in the view */
extern uint8_t ShopRedrawsExploreFrame;          /* $779BF GM_SHOP: RedrawScreen draws the explore
                                                    frame too (0 for the first drawing) */
extern uint8_t ExploreFrameDirty;                /* $779C0 only cleared, so the frame redraws it
                                                    guards never run */
extern uint8_t PrevKeyToStart;                   /* $779C6 only cleared: the previous-member key
                                                    would go back to the first choice */
extern uint8_t MonstersLoaded;                   /* $779CC a script loaded the monsters of the
                                                    coming fight */
extern uint8_t  TreasureHasMoney;                /* $779D3 the treasure holds money */
extern uint8_t VaultSlot;                        /* $779E0 save slot letter of the vault file
                                                    (VAULT_NONE: none) */
extern struct PictureSlot *SkyGroundPicture;                /* $779F0 picture of the sky and ground
                                                               of the 3D view */
extern uint8_t BackdropShown;                    /* $779F6 the backdrop picture is on the screen */
extern uint8_t BackdropChanged;                  /* $779F7 the view background changed */
extern uint8_t LeaveAdventure;                   /* $77A00 only cleared (never set): the adventure
                                                    loop would start again */
extern uint8_t Unused77A01;                      /* $77A01 only cleared at the start */
extern uint8_t NoSuchMember;                     /* $77A02 LOAD CHARACTER: no member with that index
                                                    */
extern uint8_t Unused77A04;                      /* $77A04 only cleared at the start */
extern uint8_t TextAreaClear;                    /* $77A05 the text area is clear */
extern uint8_t PrintReturnPending;               /* $77A07 only cleared (PRINT RETURN, start);
                                                  * never read */
extern uint8_t TextBoxCleared;                   /* $77A08 set by CLEAR BOX, cleared by EXIT;
                                                  * never read */
extern uint8_t SavedGameFlags;                   /* $77A09 GameVars->search_flags kept during a
                                                    search */
extern uint8_t EclArea;                          /* $77A0A area whose program is loaded */
extern int32_t   CombatExperience;               /* $77A0C experience each member earns */
extern uint8_t EncounterPic;                     /* $77A1C */
extern uint8_t EncounterSprite;                  /* $77A1D */
extern uint8_t Unused77A26;                      /* $77A26 only set at the start */
extern uint8_t Unused77A27;                      /* $77A27 only set at the start */
extern uint8_t PoolMoneyLeft;                    /* $77A3C money left in the party pool; never
                                                    read */
extern struct LoadedPicture LoadedPictures[3];   /* $77A48 [0] holds BigPicture; the ids are only
                                                    set at the start */
extern struct PictureSlot *BigPicture;                      /* $77A4A = LoadedPictures[0].picture */
extern uint8_t GameLoaded;                       /* $77A72 set by InitGame and by reading a saved
                                                    game; never read */
extern uint8_t PicFileNumber;                    /* $77A73 number in the picture file names
                                                  * (0; DrawMapIcon: the dungeon flag of a set) */
extern uint8_t  AnimLoopStart;                   /* $77AB7 frame the animation loops back to */
extern uint8_t PicLastFrame;                     /* $77AB8 last frame of the animated picture */
extern uint8_t PicAnimFrame;                     /* $77AB9 frame of the animated picture */
extern uint8_t PrevAreaStyle;                    /* $77AE8 area style before a saved game is read
                                                    (the frame is reloaded if it changed) */
extern uint8_t SaveSlotLetter;                   /* $77AE9 slot being loaded (letter, or Esc) */
extern uint8_t SavedAbilities[6];                /* $77AEE abilities when the screen opened */
extern uint8_t SavedExcStrength;                 /* $77AF4 exceptional strength before */
extern uint8_t SavedHpMax;                       /* $77AF5 hp_max before (CommitModifyCharacter:
                                                    also a work total) */
extern char SavedName[];                         /* $77AF6 name before */
extern uint8_t NameEditing;                      /* $77B20 set when the editor starts; never read */
extern uint8_t  MonstersFought;                  /* $77B21 there were monsters in the fight */
extern uint8_t  PartyFled;                       /* $77B22 the party fled */
extern uint8_t  TreasureHasItems;                /* $77B23 the treasure holds items */
extern uint8_t SpellWorkA;                       /* $77B7A work byte of the spells */
extern uint8_t SpellWorkB;                       /* $77B7B work byte of the spells */
extern struct TextLine *SpellMenuList;           /* $77B7C lines of the spell menu */
extern uint8_t SpellMenuIds[];                   /* $77B80 spell of each spell line */
extern struct Item *SpellMenuItems[];            /* $77C14 item holding each spell */
extern struct WallDef *WallDefs;                 /* $77D78 wall definitions of the loaded sets */
extern struct AreaMap *GeoPlanes;                /* $77D7C map of the area */
extern int32_t  RandomSeed;                      /* $77D94 state of the random generator (seeded
                                                    from the clock) */
extern int16_t WaitPointerFrame;                 /* $77D98 frame of WaitPointerImage */
extern struct MusicVoice MusicVoices[MUSIC_VOICES]; /* $77D9A state of each music voice */
extern int16_t  CurrentSong;                     /* $77DE0 (-1: none) */
extern uint8_t MusicEnabled;                     /* $77DE2 the music voices play their notes */
extern void (*MusicTickHook)(int32_t now);       /* $77DE4 called with the time on each music tick
                                                    (MusicTick; NULL: none) */
extern int16_t ClipBottom;                       /* $77DE8 clipping rectangle of the drawing: bottom
                                                    */
extern int16_t ClipTop;                          /* $77DEA top */
extern int16_t ClipRight;                        /* $77DEC right */
extern int16_t ClipLeft;                         /* $77DEE left */
extern uint8_t *ResourceTable[RESOURCE_IDS + 1]; /* $77E20 start of each group, end of the last */
extern int16_t LibSignatureCount;                /* $77EE4 entries used in LibSignatures */
extern int32_t LibSignatures[MAX_LIB_SIGNATURES]; /* $77EE6 GLIB item types that have a converter
                                                     (LibConverters) */
extern struct DisplayScreen *GameScreen[2];      /* $77F06 the two screens */
extern uint8_t *ScreenPlanes[2][SCREEN_PLANES_MAX]; /* $77F0E their bitplanes */
extern uint8_t *DrawAddress;                     /* $77F42 drawing position */
extern union BlitShadowRegs BlitShadow;          /* $77F5A shadow copy of the blitter registers
                                                    (BlitStart writes them) */
extern struct PodIOAudio *AudioRequest;          /* $77F86 audio.device request that allocates the
                                                    channels */
extern Gadget *GadgetTable;                      /* $77F8A gadgets of the current dialog */
extern int16_t PointerShowCount;                 /* $77F8E shown when > 0 */

#endif
