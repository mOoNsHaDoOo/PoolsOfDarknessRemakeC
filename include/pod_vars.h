/* pod_vars.h - readable declarations of global variables, for the
 * hand-written modules only.  (The generated modules declare the same
 * objects with the low-level types Ghidra inferred; the two views must not
 * meet in one translation unit.)  Objects are defined by asm/data*.asm;
 * the addresses are those of the original program. */
#ifndef POD_VARS_H
#define POD_VARS_H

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
extern uint8_t RestTimeField;             /* $757B2 */
extern uint16_t RestMinutes;               /* $757B4 units of minutes */
extern uint16_t RestTensOfMinutes;         /* $757B6 */
extern uint16_t RestHours;                 /* $757B8 */

/* a global used by the original as a loop counter */
extern int8_t LoopCounter;                /* $757A2 */

/* program mode */
extern uint8_t DemoMode;                  /* $75E23 the demo is playing */
extern uint8_t MagicOn;                   /* $75E28 cheat key: monsters and party cast spells without limits */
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
extern uint8_t YesNoKeys;                 /* $772B6 a close-up picture covers the view;
                                           * also passed as the picture flag of the menus */
extern int8_t SkyGroundFrame;             /* $779F4 frame of the sky/ground picture (0: none) */
extern int8_t PrevSkyGroundFrame;         /* $779F5 the frame shown before */

/* display (double buffered screens) */
extern uint8_t Colours32;                 /* $738E2 32 colour mode (5 bitplanes) */
extern uint8_t DisplaySuspended;          /* $738D8 the screens are closed */
extern uint8_t NarrowRows;                /* $77F3C bitmap rows of 40 bytes instead of 80 */
extern int16_t ScreenRowWords;            /* $77F3A bytes per bitplane row / 2 */
extern int8_t DrawBufferIndex;            /* $755B0 the screen drawn into (0 or 1) */
extern int8_t VisibleScreen;              /* $755B1 the screen in front (0 or 1) */
extern uint8_t DrawHiddenFlag;            /* $755B2 drawing goes to the hidden screen */

/* text */
extern uint8_t TextRow;                   /* $76AD4 row of the message area where the next line goes */
extern uint8_t InputAccepted;             /* $74DE8 the last text input was confirmed (not Esc) */
extern uint16_t PrinterReady;             /* $75700 the last character got out to the printer */
extern int16_t EditorTextColour;          /* $7499E colour of the labels of the editor screens */
extern uint8_t ModifyField;               /* $72368 field being edited in the modify screen (MODIFY_*) */

/* texts of the menus and questions (pointers to strings in DATA) */
extern char *ChoiceMenuText;              /* $734E6 entries "Select Exit" */
extern char *ShopListTitle;               /* $734CE title of the item lists */
extern char *ContinueChoiceText;          /* $731BE text of the "continue" choice */
extern char *FireShieldQuitText;          /* $732AA question when no fire shield type was chosen */
extern char *TextQuitGame;                /* $73322 "quit the game?" question */

#endif
