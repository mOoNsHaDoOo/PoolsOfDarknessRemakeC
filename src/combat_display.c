/* combat_display.c - module m292ca ($292CA-$2A830) of the original program.
 *
 * Characters' figures and messages: the movement and the armour class
 * recomputed from the items readied, the bonuses of dexterity and
 * strength, numbers turned into text, items destroyed or copied, the
 * message area under the picture (or at the right of the combat map),
 * the names in the party colours, the missile and hit animations of the
 * combat map, the effects on a character and the step from "dying" to
 * "dead" when hit points are lost.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t GameMode;                   /* $75B12 GM_* */
extern struct ItemType *ItemTypes;       /* $76968 table of the item types */
extern uint8_t HelplessEffects[4];         /* $71D9E effects that leave a combatant helpless */
extern uint8_t MovementRate;               /* $7791C last movement computed (half squares) */
extern int16_t ReadiedWeight;               /* $77940 weight of the readied items */
extern int8_t RestInProgress;              /* $75B8A the party is resting */
extern uint8_t SideCounts[2];              /* $75CF2 combatants standing on each side */
extern struct MemPool ItemPool;          /* $76AE0 */
extern char ByteTextBuffer[];            /* $74A26 text of ByteToText */
extern char WordTextBuffer[];            /* $74A30 text of WordToText */
extern char LongTextBuffer[];            /* $74A3C text of LongToText */
extern int32_t CombatIconPic;               /* $77942 picture of the combat icons and missiles */
extern int8_t CombatantViewX[];          /* $77945 column of each combatant in the view */
extern int8_t CombatantViewY[];            /* $77981 row of each combatant in the view */
extern struct CombatantTable Combatants; /* $75E2A the view, then the combatants */
extern int8_t DirDX[9];                    /* $71C2C step of each direction */
extern int8_t DirDY[9];                    /* $71C35 */


/* SAS/C built-in: the value of a register (dos.h) */
extern long __builtin_getreg(int reg);
#define REG_D2  2
#define REG_D3  3

extern __far char FmtUnsignedLong[];     /* $29718 "%lu" */
extern __far char FmtStatus[];           /* $29BCA "%s" */
extern __far char FmtPlayerName[];       /* $29D78 "%s" */
extern __far char MsgPossessive[];       /* $29D7B the possessive after a name */
extern __far char MsgFullyHealed[];      /* $2A830 */
extern __far char MsgPartiallyHealed[];  /* $2A840 */

/* Player.readied slots */
#define RD_WEAPON        0
#define RD_BRACERS       7
#define RD_RING1         9
#define RD_RING2         10
#define RD_ARROWS        11
#define RD_BOLTS         12
#define READIED_SLOTS    13

#define SLOT_RING        9
#define IT_SPELL_HOLDER  0x49        /* 'I': a bundle of items (contents list) */
#define IT_ARROWS        0x1e
#define IT_BOLTS         0x0c
#define IT_BOLTS2        0x4a
#define IT_SPECIAL_BRACERS 0x3a      /* keep their protection with magic armour */
#define ITEM_SIZE        0x46

/* parts of the armour class (see ApplyItemProtection) */
enum { ACP_DEXTERITY, ACP_SHIELD, ACP_MAGIC, ACP_RING, ACP_BRACERS, ACP_ARMOR, AC_PARTS };

#define MEMORIZED_SIZE   0x8d
#define SPELL_CAST       0x80        /* Player.memorized: spell used, to memorize again */

#define COLOUR_NORMAL    10
#define MISSILE_FRAME    0x95        /* first frame of CombatIconPic for missiles */
#define VIEW_CELLS       0x12        /* last third-of-cell column/row of the view */

#define STATUS_ANIMATED  1           /* Player.status: animated dead */

#define COMBAT_PANEL_LEFT  0x17
#define PANEL_RIGHT        0x26

/*
 * IsHelpless   [$292ca]
 * Under one of the four effects that leave a combatant helpless.
 */
int8_t IsHelpless(struct Player *pl)
{
    struct Effect *found;
    int8_t helpless = 0;
    uint8_t i;

    for (i = 0; i < 4; i++) {
        if (FindEffect(pl, HelplessEffects[i], &found))
            helpless = 1;
    }
    return helpless;
}

/*
 * ComputeMovement   [$29312]
 * Movement of the character: base, armour and weight carried, doubled by
 * haste and magical boots, halved by slow; the party members get the
 * movement bonus of the area (at least 1).  Returns the movement in half
 * squares, also kept in MovementRate.
 */
int8_t ComputeMovement(struct Player *pl)
{
    struct Item *it;
    struct Effect *found;

    pl->movement = pl->movement_base;
    for (it = pl->items; it != NULL; it = it->next) {
        if (it->readied)
            ApplyArmorMovement(pl, it);
    }
    ApplyEncumbranceMovement(pl);
    if (FindEffect(pl, EF_HASTENED, &found))
        pl->movement *= 2;
    if (FindEffect(pl, EF_SLOWED, &found))
        pl->movement /= 2;
    if (FindEffect(pl, EF_WEARING_MAGICAL_BOOTS, &found))
        pl->movement *= 2;
    MovementRate = pl->movement;
    if (pl->combat_side == 0) {
        if (MovementRate + GameVars->party_movement_bonus < 1)
            MovementRate = 1;
        else
            MovementRate += GameVars->party_movement_bonus;
    }
    MovementRate *= 2;
    return (int8_t)MovementRate;
}

/*
 * RecalcStats   [$29400]
 * Recomputes from the items carried: the readied item of each slot (two
 * rings, arrows and bolts apart), the item count, the hands used, the
 * encumbrance (coins included), the damage of the two attacks, THAC0,
 * movement, saving throw bonus and armour class.  The armour class is
 * the sum of its parts: dexterity, shield, magic items, best ring,
 * bracers, armour (at least the base value); with a magic armour the
 * rings and the bracers (except type $3A) no longer count.  From behind
 * dexterity and shield do not count.
 */
void RecalcStats(struct Player *pl)
{
    struct ArmorClassParts ac;
    int8_t i;
    uint8_t n, slot;
    uint16_t weight;
    struct Item *it;

    for (i = 0; i < READIED_SLOTS; i++)
        pl->readied[i] = NULL;
    pl->item_count = 0;
    it = pl->items;
    pl->hands_used = 0;
    pl->encumbrance = 0;
    ReadiedWeight = 0;
    for (; it != NULL; it = it->next) {
        pl->item_count++;
        weight = it->weight;
        if (it->quantity > 0)
            weight *= it->quantity;
        pl->encumbrance += weight;
        if (!it->readied)
            continue;
        ReadiedWeight += weight;
        slot = ItemTypes[it->type].slot;
        if (slot < 10) {
            if (slot == SLOT_RING) {
                if (pl->readied[RD_RING1] == NULL)
                    pl->readied[RD_RING1] = it;
                else if (pl->readied[RD_RING2] == NULL)
                    pl->readied[RD_RING2] = it;
            } else {
                pl->readied[(int8_t)slot] = it;
            }
        }
        if (it->type == IT_ARROWS)
            pl->readied[RD_ARROWS] = it;
        if (it->type == IT_BOLTS || it->type == IT_BOLTS2)
            pl->readied[RD_BOLTS] = it;
        pl->hands_used += ItemTypes[it->type].hands;
    }

    /* platinum, gems and jewelry weigh one each */
    pl->encumbrance += pl->platinum;
    pl->encumbrance += pl->gems;
    pl->encumbrance += pl->jewelry;

    for (n = 1; n <= 2; n++) {
        pl->damage_dice[n - 1] = pl->damage_dice_base[n - 1];
        pl->damage_sides[n - 1] = pl->damage_sides_base[n - 1];
        pl->damage_bonus[n - 1] = pl->damage_bonus_base[n - 1];
    }

    ClearMem((int32_t)ac.part, AC_PARTS);
    ac.magic_armor = 0;
    pl->save_bonus = 0;
    pl->armor_class = pl->armor_class_base;
    pl->movement = pl->movement_base;
    pl->thac0 = pl->thac0_base;
    ac.part[ACP_DEXTERITY] = DexterityAcBonus(pl);
    if (pl->readied[RD_WEAPON] == NULL) {
        pl->thac0 += StrengthHitBonus(pl);
        pl->damage_bonus[0] += StrengthDamageBonus(pl);
    }
    ApplyWeaponStats(pl);
    for (it = pl->items; it != NULL; it = it->next) {
        if (it->readied) {
            ApplyArmorMovement(pl, it);
            ApplyItemProtection(pl, it, ac.part, &ac.magic_armor);
        }
    }
    if (ac.magic_armor) {
        if (ac.part[ACP_RING] > 0)
            ac.part[ACP_RING] = 0;
        if (ac.part[ACP_BRACERS] > 0 &&
            (pl->readied[RD_BRACERS] == NULL ||
             pl->readied[RD_BRACERS]->type != IT_SPECIAL_BRACERS))
            ac.part[ACP_BRACERS] = 0;
    }
    pl->movement = (uint8_t)ComputeMovement(pl) / 2;
    if (ac.part[ACP_ARMOR] < (int16_t)pl->armor_class)
        ac.part[ACP_ARMOR] = pl->armor_class;
    pl->armor_class = 0;
    for (i = 0; i < AC_PARTS; i++)
        pl->armor_class += ac.part[i];
    pl->armor_class_rear = ac.part[ACP_ARMOR] + ac.part[ACP_MAGIC] + ac.part[ACP_BRACERS] + ac.part[ACP_RING] - 2;
}

/*
 * ByteToText   [$296cc]
 * The number as text, in a buffer of its own (overwritten by the next
 * call).
 */
int32_t ByteToText(int16_t value)
{
    IntToText((uint8_t)value, (int32_t)ByteTextBuffer);
    return (int32_t)ByteTextBuffer;
}

/*
 * WordToText   [$296e6]
 */
int32_t WordToText(int16_t value)
{
    IntToText(value, (int32_t)WordTextBuffer);
    return (int32_t)WordTextBuffer;
}

/*
 * LongToText   [$296fc]
 */
int32_t LongToText(int32_t value)
{
    FormatTo((int32_t)LongTextBuffer, (int32_t)FmtUnsignedLong, value);
    return (int32_t)LongTextBuffer;
}

/*
 * DexterityAcBonus   [$2971c]
 * Armour class bonus of dexterity: -4 up to 3, 4-6: -3..-1, 15-18: 1..4,
 * 19-20: 4, 21-23: 5, 24-25: 6.
 */
int8_t DexterityAcBonus(struct Player *pl)
{
    uint8_t dex = pl->ability[AB_DEX].current;

    if (dex >= 1 && dex <= 3)
        return -4;
    if (dex >= 4 && dex <= 6)
        return (int8_t)(dex - 7);
    if (dex >= 15 && dex <= 18)
        return (int8_t)(dex - 14);
    if (dex >= 19 && dex <= 20)
        return 4;
    if (dex >= 21 && dex <= 23)
        return 5;
    if (dex >= 24 && dex <= 25)
        return 6;
    return 0;
}

/*
 * DexterityMissileBonus   [$297a2]
 * To-hit bonus of dexterity with missile weapons.
 */
int8_t DexterityMissileBonus(struct Player *pl)
{
    uint8_t dex = pl->ability[AB_DEX].current;

    if (dex >= 26)
        return 0;
    if (dex < 3)
        return -4;
    if (dex < 6)
        return (int8_t)(dex - 6);
    if (dex < 16)
        return 0;
    if (dex < 19)
        return (int8_t)(dex - 15);
    if (dex < 21)
        return 3;
    if (dex < 24)
        return 4;
    return 5;
}

/*
 * StrengthIndex   [$29812]
 * Row of the strength tables: the strength up to 17, 18 to 23 for 18 and
 * 18/01..18/00, strength + 5 for 19 to 25.  For higher values (or an
 * exceptional strength above 100) the original returns whatever the
 * caller left in register d2: the C version reads d2 the same way.
 */
int8_t StrengthIndex(struct Player *pl)
{
    uint8_t index = (uint8_t)__builtin_getreg(REG_D2);
    uint8_t str = pl->ability[AB_STR].current;
    uint8_t exc;

    if (str <= 17) {
        index = pl->ability[AB_STR].current;
    } else if (str == 18) {
        exc = pl->exc_strength;
        if (exc == 0)
            index = 18;
        else if (exc <= 50)
            index = 19;
        else if (exc <= 75)
            index = 20;
        else if (exc <= 90)
            index = 21;
        else if (exc <= 99)
            index = 22;
        else if (exc == 100)
            index = 23;
    } else if (str >= 19 && str <= 25) {
        index = pl->ability[AB_STR].current + 5;
    }
    return (int8_t)index;
}

/*
 * StrengthHitBonus   [$29894]
 */
int8_t StrengthHitBonus(struct Player *pl)
{
    int8_t bonus = 0;
    uint8_t index = StrengthIndex(pl);

    if (index == 0)
        return 0;
    if (index < 4)
        bonus = -3;
    else if (index < 6)
        bonus = -2;
    else if (index < 8)
        bonus = -1;
    else if (index > 16) {
        if (index < 20)
            bonus = 1;
        else if (index < 23)
            bonus = 2;
        else if (index < 26)
            bonus = 3;
        else if (index < 28)
            bonus = 4;
        else if (index < 31)
            bonus = index - 23;
    }
    return bonus;
}

/*
 * StrengthDamageBonus   [$29914]
 */
int8_t StrengthDamageBonus(struct Player *pl)
{
    int8_t bonus = 0;
    uint8_t index = StrengthIndex(pl);

    if (index == 0)
        return 0;
    if (index < 3)
        bonus = -2;
    else if (index < 6)
        bonus = -1;
    else if (index > 15) {
        if (index == 16)
            bonus = 1;
        else if (index < 20)
            bonus = index - 16;
        else if (index < 30)
            bonus = index - 17;
        else if (index == 30)
            bonus = 14;
    }
    return bonus;
}

/*
 * StrengthWeightAllowance   [$29988]
 * Weight a character carries beyond the normal load, by strength.  With
 * a strength index of 0 the original returns whatever the caller left in
 * register d3 (read the same way here).
 */
int16_t StrengthWeightAllowance(struct Player *pl)
{
    int16_t allowance = (int16_t)__builtin_getreg(REG_D3);
    uint8_t index = StrengthIndex(pl);

    if (index == 0)
        ;
    else if (index <= 3)
        allowance = -350;
    else if (index <= 5)
        allowance = -250;
    else if (index <= 7)
        allowance = -150;
    else if (index <= 11)
        allowance = 0;
    else if (index <= 13)
        allowance = 100;
    else if (index <= 15)
        allowance = 200;
    else if (index <= 16)
        allowance = 350;
    else if (index <= 21)
        allowance = index * 250 - 3750;
    else if (index <= 26)
        allowance = index * 1000 - 20000;
    else if (index <= 27)
        allowance = 7500;
    else if (index <= 30)
        allowance = index * 3000 - 9464;
    else
        allowance = 0;
    return allowance;
}

/*
 * MarkSpellCast   [$29a4c]
 * The first memorized copy of the spell is used: it must be memorized
 * again.
 */
void MarkSpellCast(struct Player *pl, int16_t spell)
{
    uint8_t i;

    for (i = 0; i < MEMORIZED_SIZE; i++) {
        if (pl->memorized[i] == (uint8_t)spell) {
            pl->memorized[i] = (uint8_t)spell | SPELL_CAST;
            return;
        }
    }
}

/*
 * DestroyItem   [$29a92]
 * Takes the item out of the owner's list and frees it, with the contents
 * of a bundle.  (If the item is not in the list the original writes
 * through a null pointer.)
 */
void DestroyItem(struct Player *owner, struct Item *it)
{
    struct Item *prev;

    if (it->type == IT_SPELL_HOLDER) {
        while (it->contents != NULL) {
            prev = it->contents;
            it->contents = prev->contents;
            FreeItem((uint8_t *)&prev);
        }
    }
    prev = owner->items;
    if (prev == it) {
        owner->items = it->next;
    } else {
        while (prev != NULL && prev->next != it)
            prev = prev->next;
    }
    /* when the item was the first one prev is the item itself: no harm */
    prev->next = it->next;
    it->next = NULL;
    FreeItem((uint8_t *)&it);
}

/*
 * GiveItemCopy   [$29b3c]
 * Appends a copy of the item to the character's items.
 */
void GiveItemCopy(struct Player *pl, struct Item *it)
{
    struct Item *copy;
    struct Item *last;

    PoolAlloc((uint8_t *)&copy, ITEM_SIZE, (uint8_t *)&ItemPool);
    CopyBytes((Player *)it, (Player *)copy, ITEM_SIZE);
    copy->next = NULL;
    last = pl->items;
    if (last == NULL) {
        pl->items = copy;
    } else {
        while (last->next != NULL)
            last = last->next;
        last->next = copy;
    }
}

/*
 * ShowStatus   [$29b9e]
 * A message on the status line, for the time of the game speed.
 */
void ShowStatus(int32_t text)
{
    ClearStatusLine();
    PrintAt(0, 0x18, COLOUR_NORMAL, 6, (int32_t)FmtStatus, text);
    WaitGameSpeed();
    ClearStatusLine();
}

/*
 * PlayerMessage   [$29bce]
 * The character's name and a text in the message area: at the right of
 * the combat map (from row), else under the picture (one row lower while
 * resting).  With wait, waits for the game speed and clears it.
 */
void PlayerMessage(struct Player *pl, uint8_t *text, int16_t row, int16_t wait)
{
    uint8_t top;

    if (GameMode == GM_COMBAT) {
        ClearTextArea(COMBAT_PANEL_LEFT, (uint8_t)row, PANEL_RIGHT, 0x15);
        PrintPlayerName(pl, COMBAT_PANEL_LEFT, (uint8_t)row, 0);
        PrintTextBox(COMBAT_PANEL_LEFT, (uint8_t)row + 1, PANEL_RIGHT, 0x15, COLOUR_NORMAL, 0, 1, text);
    } else {
        top = RestInProgress ? 0x12 : 0x11;
        ClearTextArea(1, top, PANEL_RIGHT, 0x16);
        PrintPlayerName(pl, 1, top + 1, 0);
        PrintTextBox(1, top + 2, PANEL_RIGHT, 0x16, COLOUR_NORMAL, 0, 1, text);
    }
    if ((int8_t)wait) {
        WaitGameSpeed();
        ClearMessageArea();
    }
}

/*
 * ClearMessageArea   [$29ca6]
 */
void ClearMessageArea(void)
{
    if (GameMode == GM_COMBAT)
        ClearTextArea(COMBAT_PANEL_LEFT, 10, PANEL_RIGHT, 0x15);
    else
        ClearTextArea(1, 0x12, PANEL_RIGHT, 0x16);
}

/*
 * PrintPlayerName   [$29cde]
 * The name in the colour of the character: out of the fight, an enemy in
 * combat, able to train, normal.  With possessive, followed by "'s".
 */
void PrintPlayerName(struct Player *pl, int16_t column, int16_t row, int16_t possessive)
{
    uint8_t colour;

    if (!pl->active)
        colour = 4;
    else if (pl->combat_side == 1 && GameMode == GM_COMBAT)
        colour = 9;
    else if (pl->can_advance_level)
        colour = 13;
    else
        colour = COLOUR_NORMAL;
    PrintAt((uint8_t)column, (uint8_t)row, colour, 0, (int32_t)FmtPlayerName, pl->name);
    if ((int8_t)possessive)
        PrintAt((uint8_t)column + StrLength((int32_t)pl->name), (uint8_t)row, colour, 0,
                (int32_t)MsgPossessive);
}

/*
 * CopyMissileFrame   [$29d7e]
 * Copies frame (column + row * 37) of the combat icon picture into the
 * missile frame slot (mirrored when asked).
 */
void CopyMissileFrame(int16_t column, int16_t row, int16_t slot, int16_t mirror)
{
    CopyGlibEntry((struct PictureSlot *)CombatIconPic, (uint8_t)column + (uint8_t)row * 0x25, 0,
                  (struct PictureSlot *)CombatIconPic, (uint8_t)slot + MISSILE_FRAME);
    if ((int8_t)mirror)
        MirrorPictureFrame((struct PictureSlot *)CombatIconPic, (uint8_t)slot + MISSILE_FRAME);
}

/*
 * LoadMissileFrames   [$29dd6]
 * The four frames of a missile: the picture of the column, mirrored, the
 * one below, mirrored.
 */
void LoadMissileFrames(int16_t column)
{
    CopyMissileFrame((uint8_t)column, 0, 0, 0);
    CopyMissileFrame((uint8_t)column, 0, 1, 1);
    CopyMissileFrame((uint8_t)column, 1, 2, 1);
    CopyMissileFrame((uint8_t)column, 1, 3, 0);
}

/*
 * MissileCellToRow   [$29e32]
 * A third of a cell of the combat view in virtual coordinates.
 */
int16_t MissileCellToRow(int16_t third)
{
    return third * 4 + 0x1f44;
}

/*
 * MissileCellToColumn   [$29e3e]
 */
int16_t MissileCellToColumn(int16_t third)
{
    return third * 4 + 0x1f44;
}

/*
 * DrawMissileFrame   [$29e4a]
 */
void DrawMissileFrame(int16_t x, int16_t y, int16_t frame, int16_t mode, int32_t picture)
{
    DrawFrameFrontAtCell(x, y, (uint8_t)frame, (uint8_t)mode, (struct PictureSlot *)picture);
}

/* draws a missile frame at a third of cell, waits and restores the screen */
static void flash_missile(int16_t x, int16_t y, uint8_t frame, int16_t millis)
{
    int16_t column, row;

    SetDrawMode(2);
    column = MissileCellToColumn(x);
    row = MissileCellToRow(y);
    SaveScreenArea(row, column, 12, 12);
    DrawMissileFrame(x, y, frame + MISSILE_FRAME, 5, CombatIconPic);
    WaitMillis(millis);
    column = MissileCellToColumn(x);
    row = MissileCellToRow(y);
    RestoreScreenArea(row, column, 12, 12);
}

/* off the view: a third of cell outside 0..18 */
#define OFF_VIEW(x, y)  ((x) < 0 || (x) > VIEW_CELLS || (y) < 0 || (y) > VIEW_CELLS)

/*
 * AnimateMissile   [$29e70]
 * A missile flies from one cell of the combat map to another, a third of
 * cell at a time along the line between them, cycling through frames of
 * its picture.  When both ends cannot be seen at once the view follows
 * the missile: when it leaves the view, the view is centred on the target
 * and the missile is followed back from the target to the edge of the
 * view, then forward again.  With delay 0 only every third position is
 * drawn.
 */
void AnimateMissile(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y, int16_t frames, int16_t delay)
{
    struct LineWalk line;
    uint8_t dirs[0x94];                   /* direction of each step */
    uint8_t frame;                        /* frame being shown, 0 .. frames - 1 */
    uint8_t last;                         /* steps to walk */
    int8_t done;
    int16_t centre_x, centre_y;
    int16_t shift_x, shift_y;
    int16_t dist_x, dist_y;
    uint8_t step;
    int8_t more, off;
    int16_t x, y;                          /* position in thirds of cell in the view */
    int16_t part_x, part_y;                /* thirds walked inside the current cell */
    int16_t dx, dy;
    int16_t column, row;

    if (from_x < 0) from_x = 0; else if (from_x > 0x31) from_x = 0x31;
    if (from_y < 0) from_y = 0; else if (from_y > 0x18) from_y = 0x18;
    if (to_x < 0) to_x = 0; else if (to_x > 0x31) to_x = 0x31;
    if (to_y < 0) to_y = 0; else if (to_y > 0x18) to_y = 0x18;

    SetMem(dirs, sizeof(dirs), 8);
    SetMem((uint8_t *)&line, 0x18, 0);
    step = 0;
    frame = 0;
    line.from_x = from_x * 3;
    line.from_y = from_y * 3;
    line.to_x = to_x * 3;
    line.to_y = to_y * 3;
    LineInit((uint8_t *)&line);
    do {
        more = LineStep((uint8_t *)&line);
        dirs[step++] = line.dir;
    } while (more);
    if (step < 4)
        return;
    last = step - 2;

    /* where to centre the view first */
    dist_x = to_x - from_x;
    dist_y = to_y - from_y;
    if (InView(from_x - Combatants.map->view_x, from_y - Combatants.map->view_y) &&
        InView(to_x - Combatants.map->view_x, to_y - Combatants.map->view_y)) {
        done = 1;
        centre_x = Combatants.map->view_x + 3;
        centre_y = Combatants.map->view_y + 3;
    } else if (Abs(dist_x) <= 6 && Abs(dist_y) <= 6) {
        done = 1;
        centre_x = dist_x / 2 + from_x;
        centre_y = dist_y / 2 + from_y;
    } else {
        done = 0;
        centre_x = Combatants.map->view_x + 3;
        centre_y = Combatants.map->view_y + 3;
    }
    CenterView(centre_x, centre_y, 0xff, 8);

    step = 0;
    part_x = 0;
    part_y = 0;
    do {
        /* forward from the start, as long as the missile stays in view */
        x = (from_x - Combatants.map->view_x) * 3 + part_x;
        y = (from_y - Combatants.map->view_y) * 3 + part_y;
        off = 0;
        do {
            dx = DirDX[dirs[step]];
            dy = DirDY[dirs[step]];
            x += dx;
            y += dy;
            if ((uint8_t)delay > 0 || x % 3 == 0 || y % 3 == 0) {
                flash_missile(x, y, frame, (uint8_t)delay * 2);
                frame++;
                if (frame >= (uint8_t)frames)
                    frame = 0;
                SetDrawMode(0);
            }
            step++;
            if (OFF_VIEW(x, y))
                off = 1;
            if (!off && step < last) {
                part_x += dx;
                part_y += dy;
                if (Abs(part_x) == 3) {
                    from_x += SignOf(part_x);
                    centre_x += SignOf(part_x);
                    part_x = 0;
                }
                if (Abs(part_y) == 3) {
                    from_y += SignOf(part_y);
                    centre_y += SignOf(part_y);
                    part_y = 0;
                }
            }
        } while (step < last && !off);

        if (step < last) {
            /* out of the view: centre on the target and walk back from it
             * to the edge of the view */
            shift_x = 0;
            shift_y = 0;
            part_y = 0;
            part_x = 0;
            from_x = to_x;
            from_y = to_y;
            if (to_x + 3 > 0x31)
                shift_x = to_x - 0x31;
            else if (to_x < 3)
                shift_x = 3 - to_x;
            if (to_y + 3 > 0x18)
                shift_y = to_y - 0x18;
            else if (to_y < 3)
                shift_y = 3 - to_y;
            centre_x = to_x + shift_x;
            centre_y = to_y + shift_y;
            CenterView(centre_x, centre_y, 0xff, 8);
            x = (to_x - Combatants.map->view_x) * 3;
            y = (to_y - Combatants.map->view_y) * 3;
            step = last;
            off = 0;
            do {
                dx = -DirDX[dirs[step]];
                dy = -DirDY[dirs[step]];
                x += dx;
                y += dy;
                if (x > VIEW_CELLS)
                    from_x = Combatants.map->view_x + 6;
                else if (x < 0)
                    from_x = Combatants.map->view_x;
                if (y > VIEW_CELLS)
                    from_y = Combatants.map->view_y + 6;
                else if (y < 0)
                    from_y = Combatants.map->view_y;
                if (OFF_VIEW(x, y))
                    off = 1;
                if (!off) {
                    part_x += dx;
                    part_y += dy;
                    if (Abs(part_x) == 3) {
                        from_x += SignOf(part_x);
                        centre_x += SignOf(part_x);
                        part_x = 0;
                    }
                    if (Abs(part_y) == 3) {
                        from_y += SignOf(part_y);
                        centre_y += SignOf(part_y);
                        part_y = 0;
                    }
                    step--;
                }
            } while (!off);
        } else {
            /* arrived: the last frame stays on the target */
            done = 1;
            if (!InView(to_x - Combatants.map->view_x, to_y - Combatants.map->view_y))
                CenterView(to_x, to_y, 3, 8);
            x = (to_x - Combatants.map->view_x) * 3;
            y = (to_y - Combatants.map->view_y) * 3;
            column = MissileCellToColumn(x);
            row = MissileCellToRow(y);
            SaveScreenArea(row, column, 12, 12);
            DrawMissileFrame(x, y, frame + MISSILE_FRAME, 5, CombatIconPic);
            if ((uint8_t)delay > 0) {
                UpdateScreen();
                WaitMillis((uint8_t)delay * 2);
                column = MissileCellToColumn(x);
                row = MissileCellToRow(y);
                RestoreScreenArea(row, column, 12, 12);
            }
        }
    } while (!done);
    UpdateScreen();
}

/*
 * ShowCombatHit   [$2a510]
 * In combat: centres the view on the combatant if needed, plays the
 * sound and shows the message, then flashes the hit (or the healing,
 * when healed is set) on him, once more for each game speed step when
 * healed.  Out of combat only the message.
 */
void ShowCombatHit(struct Player *pl, int16_t healed, uint8_t *text)
{
    uint8_t repeats, n, frame;
    int8_t x, y;
    int16_t cx, cy;

    if (GameMode != GM_COMBAT) {
        PlayerMessage(pl, text, COLOUR_NORMAL, 1);
        return;
    }
    LoadMissileFrames((int8_t)healed ? 0x17 : 0x19);
    if (!CombatantVisible(pl, 1)) {
        cy = CombatantY(pl);
        cx = CombatantX(pl);
        CenterView(cx, cy, 3, 8);
    }
    if ((int8_t)healed)
        PlaySound(5);
    else
        PlaySound(4);
    PlayerMessage(pl, text, COLOUR_NORMAL, 0);
    repeats = (int8_t)healed ? GameVars->game_speed : 0;
    x = CombatantViewX[(uint8_t)CombatantIndex(pl)] * 3;
    y = CombatantViewY[(uint8_t)CombatantIndex(pl)] * 3;
    for (n = 0; n <= repeats; n++) {
        for (frame = 0; frame <= 3; frame++) {
            flash_missile(x, y, frame, 0x46);
            SetDrawMode(0);
        }
    }
    UpdateScreen();
    if (repeats == 0)
        WaitShort();
}

/*
 * FindEffect   [$2a6c6]
 * Looks for an effect of the type on the character; *found (a struct
 * Effect *) receives it, or the end of the list.
 */
int8_t FindEffect(struct Player *pl, int16_t type, void *found)
{
    struct Effect **effect = (struct Effect **)found;
    int8_t present = 0;

    *effect = pl->effects;
    while (*effect != NULL && !present) {
        if ((*effect)->type == (uint8_t)type)
            present = 1;
        else
            *effect = (*effect)->next;
    }
    return present;
}

/*
 * UpdateDyingStatus   [$2a704]
 * The character loses damage hit points: at 0 unconscious, below 0
 * dying (in combat rounds_below_zero keeps how far below), 10 below or
 * more dead; an animated dead brought to 0 is destroyed.  Out of the
 * fight he is no longer active and, in combat, no longer counted on his
 * side.
 */
void UpdateDyingStatus(struct Player *pl, int16_t damage)
{
    uint16_t below = 0;
    uint8_t left = 0;

    if (pl->hp >= (uint16_t)damage)
        left = pl->hp - (uint8_t)damage;
    else
        below = (uint16_t)damage - pl->hp;

    if (below > 9 || (left == 0 && pl->status == STATUS_ANIMATED)) {
        pl->status = STATUS_DEAD;
    } else if (below > 0) {
        pl->status = STATUS_DYING;
        if (GameMode == GM_COMBAT)
            pl->turn->rounds_below_zero = (uint8_t)below;
    } else if (left == 0) {
        pl->status = STATUS_UNCONSCIOUS;
    }

    if (pl->status == STATUS_OKAY || pl->status == STATUS_ANIMATED) {
        pl->hp = left;
    } else {
        pl->active = 0;
        pl->hp = 0;
        if (GameMode == GM_COMBAT) {
            SideCounts[(int8_t)pl->combat_side]--;
            pl->turn->initiative = 0;
        }
    }
}

/*
 * ReportHealing   [$2a7be]
 */
void ReportHealing(struct Player *pl)
{
    char text[41];

    if (pl->hp == pl->hp_max)
        strcpy(text, MsgFullyHealed);
    else
        strcpy(text, MsgPartiallyHealed);
    PlayerMessage(pl, (uint8_t *)text, COLOUR_NORMAL, 1);
    if (GameMode != GM_COMBAT)
        PrintPartyRow(pl, pl == CurrentPlayer);
}
