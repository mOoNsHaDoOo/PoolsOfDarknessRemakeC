/* inventory_vars.h - declarations of the global data of the item
 * screens, coins, spell lists, list box and character files ($3190A-
 * $35FD8), included by pod_vars.h.  Objects are defined by asm/data*.asm
 * at the addresses of the original program. */
#ifndef POD_INVENTORY_VARS_H
#define POD_INVENTORY_VARS_H

#include "pod_shared.h"

/* game state */
extern uint8_t  GameMode;               /* $75B12 GM_* */
extern struct Player *SheetPlayer;      /* $77AE4 character of the sheet shown */
extern uint8_t  PartyListKeys;         /* $779C1 set at the start, saved and restored around
                                          choices; nothing tests it */

/* items */
extern ItemType *ItemTypes;             /* $76968 one entry per Item.type */
extern struct Item *TreasureItems;      /* $76C4C treasure here; in the vault, its contents */
extern struct Item *FreeingItem;          /* $779C8 list cursor shared by loops: end of the list
                                             appended to, item being freed */
extern uint8_t  ItemScreenDirty;        /* $77A5A set by others: draw the item screen again */
extern struct Item *ScrollBeingRead;    /* $77A3E item whose spells the spell list shows */

/* spells */
extern uint8_t  SpellFromItem;          /* $779BE the spell comes from an item */
extern uint8_t  ItemPowerCall;          /* $77703 the effect handler call is for an item power:
                                           CallEffectHandler calls the EF_ITEM_POWER handler
                                           instead (the item stands for the effect) */
/* spells per level of the spell casting classes: [table][class level - 1] */
extern uint8_t  ClassSpellTable[7];     /* $71324 table of SpellSlotTable of each class (CL_*; $FF
                                           none) */

/* hit points of the classes (CL_*) */
extern uint8_t  ClassMasks[7];          /* $71E81 bit of each class */
extern uint8_t  MaxHitDiceLevels[7];    /* $71E91 levels that roll hit dice */
extern uint8_t  FirstLevelHitDice[7];   /* $71E98 hit dice rolled at level 1 */
extern uint8_t  ClassHitDice[7];        /* $71E9F sides of the hit die */
extern int8_t   ConHitPointsTable[26];  /* $7130A hit points per level by constitution */

/* texts (pointers in the DATA hunk) */
extern char    *TextLoseIt;             /* $73292 question: drop the item? */
extern char    *CoinNames[3];           /* $73252 names of the 3 coin kinds */
extern char    *TextHowMuch;            /* $732BA amount question, start */
extern char    *TextSelectCoin;         /* $732D2 title of the coin list */
extern char    *TextTradeTo;            /* $732D6 title of the choice of who gets the coins */
extern char    *TextWillYouTrade;       /* $732DA amount question of a trade, end */
extern char    *TextItems;              /* $732E6 title of the item screen */
extern char    *TextReadyItem;          /* $732EA column title */
extern char    *TextYour;               /* $732EE message of a dropped item, start */
extern char    *TextGoneForever;        /* $732F2 and end */
extern char    *TextMustBeReadied;      /* $732F6 status: only a readied item can be used */
extern char    *PickMenuTitle;          /* $73492 title of PickCharacterMenu (never called) */
extern char    *ItemMenuText;           /* $73512 entries of the item menu */

/* list box, mouse */
extern int32_t  LastClickTicks;         /* $74E1C time of the last mouse click */
extern struct ListBox *CurrentListBox;  /* $74E20 list box being run */

/* combat icons */
extern uint8_t  IconSizeLetters[3];     /* $7234B letter of each icon size */
extern uint8_t  IconColourMap[];        /* $7234E pen of each icon colour (+8: second shade) */
extern uint8_t  IconPartPens[6];        /* $71EA6 colour of each of the six parts of an icon */

/* character files */
extern uint8_t  CharacterSource;        /* $77934 1 save disk, 2 import */
#define SOURCE_SAVE_DISK 1
#define SOURCE_IMPORT    2
extern char    *ImportPath;             /* $74E2C directory of the characters to import */
extern struct TextLine *CharNameDest;   /* $74E28 line the next name is read into */
extern struct Player *LoadTarget;       /* $74E24 record a character is read into */

#endif
