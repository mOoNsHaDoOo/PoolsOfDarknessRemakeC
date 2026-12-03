/* starting_items.c - module m1fdf2 ($1FDF2-$2051A) of the original program.
 *
 * End of the character creation: the spells a new magic-user knows and
 * the equipment every new character gets.  Then the first pieces of the
 * ECL interpreter: redrawing the view after a script, reading the operands
 * of a command, evaluating one, starting the program of an area and
 * loading it from disk.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

/* data of the original program (DATA hunk) */
extern uint16_t StartingKits[4][6];        /* $71BCA: item numbers of each starting kit */
extern uint8_t AreaStyleBigPics[];        /* $71FA3: big picture of each area style */
extern uint8_t GameMode;                  /* $75B12 */
extern uint8_t PartyGone;                 /* $75B43 */
extern int8_t  PartyX;                    /* $75F20 */
extern int8_t  PartyY;                    /* $75F21 */
extern uint8_t PartyFacing;               /* $75F22 */
extern uint8_t CombatMenuAnswered;                 /* $75E29: cleared when an area starts */
extern struct ItemTemplate *ItemDataBlock; /* $76E96: item templates */
extern uint8_t ScreenRedrawn;                 /* $76EA2: a big picture replaces the 3D view */
extern uint16_t EclPC;                     /* $76EA4: address of the next ECL byte */
extern uint8_t *EclCode;                  /* $76EA6: ECL memory (program at +$8000) */
extern uint8_t EclOperandType[];          /* $76EAA: type of operand n (1-based) */
extern uint8_t EclOperandLo[];            /* $76EEB: value / low byte of operand n */
extern uint8_t EclOperandHi[];            /* $76F2C: high byte of operand n */
extern char  EclStrings[][ECL_STRING_SIZE]; /* $76F6E: string operands (1-based) */
extern uint8_t YesNoKeys;                 /* $772B6 */
extern uint8_t AreaJustEntered;           /* $772B7 */
extern uint8_t EncounterPicShown[];               /* $772B8: two bytes cleared when an area starts */
extern uint8_t NextMonsterIconSlot;       /* $772BA */
extern struct EclReturnNode *EclReturnStack; /* $772BC: GOSUB return stack */
extern uint8_t EclCompareFlags[];         /* $772C0: results of the last COMPARE (4 bytes) */
extern uint16_t EclEntryStep;              /* $772C6: entry points read from the */
extern uint16_t EclEntryAfterStep;         /* $772C8   first five GOTOs of the program */
extern uint16_t EclEntryCamp;              /* $772CA */
extern uint16_t EclEntryAfterCamp;         /* $772CC */
extern uint16_t EclEntryStart;             /* $772CE */
extern uint8_t GameJustLoaded;            /* $772D0 */
extern uint8_t ReadingRecord;                 /* $772D1: cleared before loading a program */

/* code hunk */
extern __far char EclFileName[];        /* $20514 base name of the ECL files */

/* the character knows spell n (numbers of SpellNames): bit (n-1) % 8 of
 * known_spells[(n-1) / 8] */
#define LEARN(pl, n) \
    ((pl)->known_spells[((n) - 1) / 8] |= BitMasks[((n) - 1) % 8])

/* spells given to a new magic-user of high level (numbers of SpellNames) */
#define SP_CHARM_MONSTERS        81
#define SP_CONFUSION             82
#define SP_DIMENSION_DOOR        83
#define SP_FEAR                  84
#define SP_FIRE_SHIELD           85
#define SP_ICE_STORM             87
#define SP_MINOR_GLOBE           88
#define SP_CLOUD_KILL            91
#define SP_CONE_OF_COLD          92
#define SP_DISINTEGRATE         111
#define SP_GLOBE                112
#define SP_STONE_TO_FLESH       113
#define SP_FLESH_TO_STONE       114
#define SP_DELAYED_BLAST        115
#define SP_POWER_WORD_STUN      117
#define SP_FIRE_TOUCH           118
#define SP_IRON_SKIN            119
#define SP_OTTOS_DANCE          121

#define LAST_SPELL_ID           0x7e

/* ECL operand types (docs/ECL.md) */
#define OP_IMMEDIATE    0
#define OP_VARIABLE     1
#define OP_WORD         2
#define OP_VARIABLE3    3
#define OP_STRING       0x80
#define OP_STRING_VAR   0x81

#define ECL_PROGRAM     0x8000      /* the program is loaded at EclCode + $8000 */

/* starting kits (row of the table at $71BCA): 6 item numbers each */
#define KIT_WARRIOR     1
#define KIT_THIEF       2
#define KIT_CLERIC      3
#define KIT_MAGE        4
#define KIT_ITEMS       6
#define STARTING_ITEM(kit, n)  ((uint8_t)StartingKits[(kit) - 1][(n) - 1])

#define NO_ITEM             0xff    /* type of an unused template */

/*
 * GrantStartingSpells   [$1fdf2]
 * A new magic-user knows every magic-user spell up to level 3, plus a
 * fixed choice for each higher level he can already memorize; at level 9
 * he knows them all.
 */
void GrantStartingSpells(Player *pl)
{
    uint8_t spell;

    if (pl->level[CL_MAGE] != 0) {
        for (spell = 1; spell <= LAST_SPELL_ID; spell++) {
            if (SpellTable[spell].spell_class == SPELLS_MAGE &&
                SpellTable[spell].spell_level < 4)
                LEARN(pl, spell);
        }
    }
    if (pl->spells_per_level[SLOTS(SPELLS_MAGE, 4)] != 0) {
        LEARN(pl, SP_CONFUSION);
        LEARN(pl, SP_FEAR);
        LEARN(pl, SP_MINOR_GLOBE);
        LEARN(pl, SP_CHARM_MONSTERS);
        LEARN(pl, SP_DIMENSION_DOOR);
        LEARN(pl, SP_FIRE_SHIELD);
        LEARN(pl, SP_ICE_STORM);
    }
    if (pl->spells_per_level[SLOTS(SPELLS_MAGE, 5)] != 0) {
        LEARN(pl, SP_CLOUD_KILL);
        LEARN(pl, SP_CONE_OF_COLD);
        LEARN(pl, SP_FIRE_TOUCH);
        LEARN(pl, SP_IRON_SKIN);
    }
    if (pl->spells_per_level[SLOTS(SPELLS_MAGE, 6)] != 0) {
        LEARN(pl, SP_STONE_TO_FLESH);
        LEARN(pl, SP_FLESH_TO_STONE);
        LEARN(pl, SP_GLOBE);
        LEARN(pl, SP_DISINTEGRATE);
    }
    if (pl->spells_per_level[SLOTS(SPELLS_MAGE, 7)] != 0) {
        LEARN(pl, SP_DELAYED_BLAST);
        LEARN(pl, SP_POWER_WORD_STUN);
    }
    if (pl->spells_per_level[SLOTS(SPELLS_MAGE, 8)] != 0)
        LEARN(pl, SP_OTTOS_DANCE);
    if (pl->spells_per_level[SLOTS(SPELLS_MAGE, 9)] != 0) {
        for (spell = 1; spell <= LAST_SPELL_ID; spell++) {
            if (SpellTable[spell].spell_class == SPELLS_MAGE)
                LEARN(pl, spell);
        }
    }
}

/*
 * GiveStartingEquipment   [$20054]
 * Six items from the kit of the character's class (warriors, thieves,
 * clerics, magic-users), all readied but the fourth; the fifth item of
 * the warrior kit and the fourth of the magic-user kit come in a bundle
 * of 50 (missiles).  Empty or unused entries are skipped, but an item
 * record is allocated for each of them anyway.
 */
void GiveStartingEquipment(Player *pl)
{
    uint8_t kit;
    uint8_t n;
    uint8_t number;
    struct Item *item;
    struct Item *rest;

    if (pl->level[CL_FIGHTER] > 0 || pl->level[CL_RANGER] > 0 ||
        pl->level[CL_PALADIN] > 0 || pl->level[CL_KNIGHT] > 0)
        kit = KIT_WARRIOR;
    else if (pl->level[CL_THIEF] > 0)
        kit = KIT_THIEF;
    else if (pl->level[CL_CLERIC] > 0)
        kit = KIT_CLERIC;
    else
        kit = KIT_MAGE;

    pl->item_count = 0;
    for (n = 1; n <= KIT_ITEMS; n++) {
        item = (struct Item *)NewItem();
        ClearMem((int32_t)item, 4);
        number = STARTING_ITEM(kit, n);
        if (number == 0 || ItemDataBlock[number].type == NO_ITEM)
            continue;
        pl->item_count++;
        /* the template is the item from its type on */
        CopyBytes((Player *)&ItemDataBlock[number], (Player *)&item->type,
                  sizeof(struct ItemTemplate));
        item->next = NULL;
        item->name[41] = '\0';
        if (pl->items == NULL) {
            pl->items = item;
        } else {
            rest = pl->items;
            pl->items = item;
            pl->items->next = rest;
        }
        pl->items->ident_flags &= 0xf8;     /* name fully identified */
        if ((n == 5 && kit == KIT_WARRIOR) || (n == 4 && kit == KIT_MAGE))
            pl->items->quantity = 50;
        if (n != 4)
            pl->items->readied = 1;
    }
    RecalcStats(pl);
    pl->item_count = 3;                     /* sic: whatever was given */
}

/*
 * RedrawView   [$20192]
 * After a script: the 3D view while exploring a dungeon (or when no big
 * picture is up), otherwise the big picture of the area style.
 */
void RedrawView(void)
{
    if (PartyGone)
        return;
    if ((GameVars->dungeon_area == 1 && GameVars->full_frame == 0) || !ScreenRedrawn) {
        if (GameMode != GM_EXPLORE)
            return;
        Draw3DView(PartyX, PartyY, PartyFacing);
    } else {
        LoadBigPic(AreaStyleBigPics[GameVars->area_style]);
        ShowBigPic();
    }
    ScreenRedrawn = 0;
}

/*
 * StartingItemsStub   [$20206]
 * An empty function; nothing calls it.
 */
void StartingItemsStub(void)
{
}

/*
 * EclReadOperands   [$20208]
 * Reads count operands of the current command into EclOperandType/Lo/Hi
 * [1..count]: type byte, then one byte (immediate), two bytes (variable,
 * word, string variable) or a packed string, which goes to the next of
 * EclStrings.  EclPC is left on the next command.
 */
void EclReadOperands(int16_t count)
{
    int16_t n;
    uint8_t string_no = 0;
    uint16_t length;
    int16_t var;

    for (n = 1; n <= (uint8_t)count; n++) {
        EclOperandType[n] = EclCode[(uint16_t)(EclPC + 1)];
        EclOperandLo[n] = EclCode[(uint16_t)(EclPC + 2)];
        EclPC += 2;
        switch (EclOperandType[n]) {
        case OP_VARIABLE:
        case OP_WORD:
        case OP_VARIABLE3:
            EclPC++;
            EclOperandHi[n] = EclCode[EclPC];
            break;
        case OP_STRING:
            string_no++;
            length = EclOperandLo[n];
            if (length > 0)
                EclReadStringOperand(length, string_no);
            else
                EclStrings[string_no][0] = '\0';
            break;
        case OP_STRING_VAR:
            string_no++;
            EclPC++;
            EclOperandHi[n] = EclCode[EclPC];
            var = MakeWord(EclOperandLo[n], EclOperandHi[n]);
            EclReadStringVar(string_no, var);
            break;
        }
    }
    EclPC++;
}

/*
 * EclEvalOperand   [$20324]
 * Value of operand n: the byte itself, a word, or the contents of a
 * variable (string operands too are read through EclReadVar).
 */
int16_t EclEvalOperand(int16_t n)
{
    uint8_t lo = EclOperandLo[(int8_t)n];
    uint8_t hi = EclOperandHi[(int8_t)n];

    switch (EclOperandType[(int8_t)n]) {
    case OP_IMMEDIATE:
        return lo;
    case OP_VARIABLE:
    case OP_VARIABLE3:
    case OP_STRING:
        return EclReadVar((hi << 8) + lo, EclOperandType[(int8_t)n]);
    case OP_WORD:
    case OP_STRING_VAR:
        return MakeWord(lo, hi);
    }
    return 0;
}

/* operand 1 of the last command read, as a word */
static uint16_t read_entry_point(void)
{
    EclReadOperands(1);
    return (uint16_t)MakeWord(EclOperandLo[1], EclOperandHi[1]);
}

/*
 * EclStartArea   [$203ba]
 * Resets the interpreter for a newly loaded program and reads its five
 * entry points (the operands of the GOTOs it starts with).  The area
 * variables $97..$C8 are cleared unless a saved game is being resumed.
 */
void EclStartArea(void)
{
    YesNoKeys = 0;
    AreaJustEntered = 1;
    SetMem(EncounterPicShown, 2, 0);
    NextMonsterIconSlot = 8;
    EclPC = ECL_PROGRAM;
    CombatMenuAnswered = 0;
    EclReturnStack = NULL;
    SetMem(EclCompareFlags, 4, 0);
    GameVars->rest_encounter_period = 0;
    GameVars->rest_encounter_chance = 0;
    EclEntryStep = read_entry_point();
    EclEntryAfterStep = read_entry_point();
    EclEntryCamp = read_entry_point();
    EclEntryAfterCamp = read_entry_point();
    EclEntryStart = read_entry_point();
    if (!GameJustLoaded && !GameJustLoaded) {   /* sic: tested twice */
        for (LoopCounter = 0; LoopCounter < 50; LoopCounter++)
            ECL_VARS->var[ECL_AREA_VARS + LoopCounter] = 0;
    }
}

/*
 * LoadEclProgram   [$204da]
 * Loads the ECL program of the given area at EclCode + $8000.
 */
void LoadEclProgram(int16_t area)
{
    uint16_t size;

    ReadingRecord = 0;
    SetLoadGroup(0x33);
    LoadDataFile((uint8_t *)EclFileName, 0, 0, (uint8_t)area, (uint8_t *)&size,
                 EclCode + ECL_PROGRAM);
}
