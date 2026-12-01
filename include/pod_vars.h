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
extern UBYTE            PartyOrderMoving; /* $74990 party order menu: moving a member */

/* menus and text lists */
extern UBYTE *TextListPool;             /* $757C2 pool the text list lines come from */
extern char  *EmptyTextPtr;             /* $7347A an empty string */
extern char  *ExitTextPtr;              /* $73542 the "Exit" menu entry */

/* menus */
extern UBYTE MenuSelection;             /* $757B0 entry highlighted in the current menu */
extern UBYTE SpecialChoiceFlag;         /* $757C6 the last menu answer was a key (member cycling, Esc) */
extern UBYTE MenuEntries[40];           /* $757C8 enabled entries of the next menu ($FF = all) */
extern UBYTE PlayerChoiceMode;          /* $757F0 menus pick a party member */
extern UBYTE *CampMagicMenuText;        /* $7359E entries of the camp magic menu */
extern char *PartyOrderTitle;           /* $734B6 */
extern UBYTE *PartyOrderMenuText;       /* $73536 */
extern UBYTE *MsgHasBeenSelected;       /* $733DE */
extern UBYTE *DifficultyMenuText;       /* $735A6 */
extern char *GameSpeedLabel;            /* $733E2 */
extern char *GameSpeedTitle;            /* $734BA */
extern UBYTE *GameSpeedMenuText;        /* $7353A */
extern UBYTE *AltMenuText;              /* $735A2 */

/* spells */
extern BYTE ExtraMageSpells;            /* $757B1 magic-user spells allowed beyond the table */
extern UBYTE SpellListFlag;             /* $757C0 flag passed to the spell list (SpellListMenu) */

/* game state */
extern struct GameVars *GameVars;       /* $757AC saved game state (ECL variables) */

/* spells */
extern struct Player *FirstSpellTarget; /* $757F2 target of the spell being cast */
extern UBYTE CastingSpell;              /* $758E2 spell being cast */
extern void (*SpellHandlers[])(void);   /* $758E4 one handler per spell */
extern UBYTE EffectAddSuppressed;       /* $75B10 RemoveEffect without the removal messages */

/* rules tables */
extern struct SpellInfo SpellTable[];   /* $72726 */
extern UBYTE BitMasks[8];               /* $721A8 1 << n */
extern char *EffectNames[];             /* $71FA8 name of each effect type (EF_ constants) */

/* rest time shown in the camp menu ($757B2...) */
extern UBYTE RestTimeField;             /* $757B2 */
extern UWORD RestMinutes;               /* $757B4 units of minutes */
extern UWORD RestTensOfMinutes;         /* $757B6 */
extern UWORD RestHours;                 /* $757B8 */

/* a global used by the original as a loop counter */
extern BYTE LoopCounter;                /* $757A2 */

#endif
