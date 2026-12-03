/* inventory_vars.h - readable declarations of the global data used by the
 * hand-written modules $3190A-$35FD8 (item screen, coins, spell lists,
 * list box, character files).  Like pod_vars.h it is included by the
 * hand-written sources only: the generated modules declare the same
 * objects with the types Ghidra inferred.  Objects are defined by
 * asm/data*.asm at the addresses of the original program. */
#ifndef POD_INVENTORY_VARS_H
#define POD_INVENTORY_VARS_H

#include "pod_shared.h"

/* spells a caster can memorize at one class level: one byte per spell
 * level 1..9 (a row of SpellSlotTable) */
struct SpellSlots {
    uint8_t per_spell_level[9];
};

#define COIN_PLATINUM    0
#define COIN_GEMS        1
#define COIN_JEWELRY     2

#define CLASS_LEVELS_MAX 29     /* rows of each table of SpellSlotTable */

/* game state */
extern uint8_t  GameMode;               /* $75B12 GM_* */
extern uint8_t  TextRow;                /* $76AD4 row of the message area */
extern struct Player *SheetPlayer;      /* $77AE4 character of the sheet shown */
extern int32_t  PooledMoney;            /* $76C40 platinum of the party pool */
extern struct Player *LastTradePartner; /* $77A6E member chosen for the last trade */
extern struct Player *PartyRowToRedraw; /* $77938 member highlighted before a cycling key */
extern uint8_t  PartyListKeys;         /* $779C1 the menu keys pick the party member */

/* items */
extern ItemType *ItemTypes;             /* $76968 one entry per Item.type */
extern struct Item *TreasureItems;      /* $76C4C treasure here; in the vault, its contents */
extern struct Item *FreeingItem;          /* $779C8 last item of the vault list */
extern uint8_t  ItemScreenDirty;        /* $77A5A set by others: draw the item screen again */
extern struct Item *ScrollBeingRead;    /* $77A3E item whose spells the spell list shows */
extern uint8_t  ItemPool[];             /* $76AE0 pool of the Item records */
extern uint8_t  EffectPool[];           /* $775A2 pool of the Effect records */

/* spells */
extern uint8_t  SpellFromItem;          /* $779BE the spell comes from an item */
extern uint8_t  EffectHandlersDisabled; /* $77703 */
/* spells per level of the spell casting classes: [table][class level - 1] */
extern struct SpellSlots SpellSlotTable[][CLASS_LEVELS_MAX];   /* $7147C */
extern uint8_t  ClassSpellTable[7];     /* $71324 table of SpellSlotTable of each class (CL_*; $FF none) */

/* hit points of the classes (CL_*) */
extern uint8_t  ClassMasks[7];          /* $71E81 bit of each class */
extern uint8_t  MaxHitDiceLevels[7];    /* $71E91 levels that roll hit dice */
extern uint8_t  FirstLevelHitDice[7];   /* $71E98 hit dice rolled at level 1 */
extern uint8_t  ClassHitDice[7];        /* $71E9F sides of the hit die */
extern int8_t   ConHitPointsTable[26];  /* $7130A hit points per level by constitution */

/* texts (pointers in the DATA hunk) */
extern char    *TextLoseIt;             /* $73292 the question "lose it?" */
extern char    *CoinNames[3];           /* $73252 "Platinum", "Gems", "Jewelry" */
extern char    *TextHowMuch;            /* $732BA */
extern char    *TextSelectCoin;         /* $732D2 */
extern char    *TextTradeTo;            /* $732D6 */
extern char    *TextWillYouTrade;       /* $732DA */
extern char    *TextItems;              /* $732E6 title of the item screen */
extern char    *TextReadyItem;          /* $732EA column title */
extern char    *TextYour;               /* $732EE */
extern char    *TextGoneForever;        /* $732F2 */
extern char    *TextMustBeReadied;      /* $732F6 */
extern char    *PickMenuTitle;          /* $73492 */
extern char    *ChoiceMenuText;     /* $734E6 entries "Select Exit" */
extern char    *ItemMenuText;           /* $73512 entries of the item menu */

/* list box, mouse */
extern int32_t  LastClickTicks;         /* $74E1C time of the last mouse click */
extern struct ListBox *CurrentListBox;  /* $74E20 */

/* combat icons */
extern uint8_t  IconSizeLetters[3];     /* $7234B letter of each icon size */
extern uint8_t  IconColourMap[];        /* $7234E pen of each icon colour (+8: second shade) */
extern uint8_t  IconPartPens[6];        /* $71EA6 colour of each of the six parts of an icon */
extern uint8_t *CombatIconPic;          /* $77942 picture of the combat icons */

/* character files */
extern uint8_t  CharacterSource;        /* $77934 1 save disk, 2 import */
extern char    *ImportPath;             /* $74E2C directory of the characters to import */
extern struct TextLine *CharNameDest;   /* $74E28 line the next name is read into */
extern struct Player *LoadTarget;       /* $74E24 record a character is read into */

#endif
