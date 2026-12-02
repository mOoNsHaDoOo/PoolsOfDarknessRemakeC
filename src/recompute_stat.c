/* recompute_stat.c - module m231c2 ($231C2-$23AB6) of the original program.
 *
 * The current value of an ability after the effects and readied items
 * that change it (strength from potions, gauntlets, belts and spells;
 * constitution and its hit point bonus; charisma; feeblemind), and
 * damage to a character with its message.
 *
 * Strength is coded in one byte for the effects and items: 1..101 is
 * 18/00..18/100 (exceptional strength n - 1), above it 100 + strength.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t MaxHitDiceLevels[];        /* $71E91: per class, levels that roll hit dice */
extern uint8_t GameMode;                  /* $75B12 */
extern uint8_t RedrawCombatPanel;         /* $75E26 */
extern uint8_t TextRow;                   /* $76AD4 */
extern uint16_t DamageAmount;              /* $76AD0 */
extern uint16_t DamageType;                /* $76AD2 */

extern __far char FmtTakesDamage[];     /* $23A16 */
extern __far char MsgPointsOfDamage2[]; /* $23A21 */
extern __far char MsgTakes1Point[];     /* $23A34 */
extern __far char FmtFromFire[];        /* $23A4D */
extern __far char FmtFromCold[];        /* $23A59 */
extern __far char FmtFromElectricity[]; /* $23A65 */
extern __far char FmtFromMagic[];       /* $23A78 */
extern __far char MsgLostASpell22[];     /* $23A85 */
extern __far char MsgGoesDown2[];        /* $23A92 */
extern __far char FmtAndIsDying[];      /* $23A9C */
extern __far char MsgIsKilled4[];        /* $23AAC */

#define STR_18      18
#define EXC_MAX     100

/* Item.spell_slot[3] of a magic item: bit 7 passive effect, the rest its kind */
#define ITEM_PASSIVE        0x80
#define ITEM_STR_18_100     3           /* gauntlets: 18/100 */
#define ITEM_STR_GIANT      5           /* girdle: 18 + spell_slot[2] */

#define EF_CON_REGENERATION 0x3e        /* constitution 20 and above */

#define CREATURE2_NO_DYING  0x08        /* Player.creature_flags2: no "dying"/"killed" text */
#define STATUS_GONE         8
#define STATUS_10           10

/* DamageType */
#define DAMAGE_FIRE         1
#define DAMAGE_COLD         2
#define DAMAGE_ELECTRICITY  4
#define DAMAGE_MAGICAL      8

/* events (TriggerEvent) */
#define EV_DAMAGE           6
#define EV_KNOCKED_OUT      13
#define EV_FIRE_SHIELD      20

/* DamagePlayer: what a successful saving throw does */
#define SAVE_NO_DAMAGE      1
#define SAVE_HALF_DAMAGE    2

/*
 * StrengthEffectValue   [$231c2]
 * Code of a strength (see the top of the file).
 */
int8_t StrengthEffectValue(int16_t strength, int16_t exceptional)
{
    int8_t code = (int8_t)strength + 100;

    if ((int8_t)strength == STR_18)
        code = (int8_t)exceptional + 1;
    return code;
}

/*
 * DecodeStrengthValue   [$231e6]
 * Strength and exceptional strength from the parameter of an effect
 * (an Effect*).
 */
void DecodeStrengthValue(uint8_t *effect, uint8_t *strength, uint8_t *exceptional)
{
    *exceptional = 0;
    *strength = ((struct Effect *)effect)->param & 0x7f;
    if (*strength <= 101) {
        *exceptional = *strength - 1;
        *strength = STR_18;
    } else {
        *strength -= 100;
    }
}

/*
 * StrengthRaises   [$23226]
 * True when strength/exceptional would raise the character's base
 * strength; *code receives its code.
 */
int8_t StrengthRaises(Player *pl, int16_t strength, int16_t exceptional, uint8_t *code)
{
    uint8_t str = (uint8_t)strength, exc = (uint8_t)exceptional;

    if (str > pl->ability[AB_STR].base ||
        (str == STR_18 && exc > pl->exc_strength_base)) {
        *code = StrengthEffectValue(str, exc);
        return 1;
    }
    return 0;
}

/*
 * KeepBestStrength   [$23270]
 * The candidate strength replaces the best one when it is higher (or the
 * same 18 with more exceptional strength).  (cand_exc and best: uint8_t*.)
 */
void KeepBestStrength(uint8_t *best_exc, int32_t cand_exc, int32_t best, uint8_t *cand)
{
    uint8_t *candidate_exc = (uint8_t *)cand_exc;
    uint8_t *best_str = (uint8_t *)best;

    if (*cand > *best_str || (*cand == STR_18 && *candidate_exc > *best_exc)) {
        *best_str = *cand;
        *best_exc = *candidate_exc;
    }
}

/*
 * AddConHitPointBonus   [$232a8]
 * Adds to *bonus the constitution bonus for levels of class (only the
 * levels that roll hit dice; a ranger has one more).  Warriors get +1 to
 * +5 per level for constitution 15..19, then 5, 6, 7; the others +1 for
 * 15 and +2 above.
 */
void AddConHitPointBonus(int16_t cls, int16_t levels, uint8_t *bonus, uint8_t *con)
{
    int8_t c = (int8_t)cls;
    uint8_t lv = (uint8_t)levels;

    if (lv >= MaxHitDiceLevels[c])
        lv = MaxHitDiceLevels[c] - 1;
    if (c == CL_RANGER)
        lv++;
    if (c == CL_FIGHTER || c == CL_PALADIN || c == CL_RANGER || c == CL_KNIGHT) {
        switch (*con) {
        case 15: case 16: case 17: case 18: case 19:
            *bonus += (*con - 14) * lv;
            break;
        case 20:
            *bonus += lv * 5;
            break;
        case 21: case 22: case 23:
            *bonus += lv * 6;
            break;
        case 24: case 25:
            *bonus += lv * 7;
            break;
        }
    } else if (*con > 15) {
        *bonus += lv * 2;
    } else if (*con == 15) {
        *bonus += lv;
    }
}

/* the character has a level in a warrior class */
#define IS_WARRIOR(pl) ((pl)->level[CL_FIGHTER] > 0 || (pl)->level[CL_PALADIN] > 0 || \
                        (pl)->level[CL_RANGER] > 0 || (pl)->level[CL_KNIGHT] > 0)

/*
 * RecomputeStat   [$233ac]
 * Current value of ability stat (AB_*) from its base value:
 *  STR  the best of the readied items and the strength effects (a
 *       Strength spell adds to the base, beyond 18 only for warriors);
 *  INT, WIS  3 when mentally enfeebled;
 *  CON  also the hit point maximum: base + constitution bonus averaged
 *       over the classes; hit points follow the change; regeneration at 20;
 *  CHA  plus the Friendly effect.
 */
void RecomputeStat(Player *pl, int16_t stat)
{
    int8_t st = (int8_t)stat;
    struct RecomputeStatFrame f;
    struct Item *item;
    uint8_t kind;
    uint8_t old_max;
    uint8_t classes;
    uint8_t lv;
    int8_t cls;

    f.con_bonus = 0;
    f.cand = 0;
    f.cand_exc = 0;
    item = pl->items;
    f.value = pl->ability[st].base;
    f.best_exc = pl->exc_strength_base;

    for (; item != NULL; item = item->next) {
        if (item->spell_slot[3] <= ITEM_PASSIVE || !item->readied)
            continue;
        kind = item->spell_slot[3] & 0x7f;
        if (st != AB_STR)
            continue;
        switch (kind) {
        case ITEM_STR_18_100:
            f.cand = STR_18;
            f.cand_exc = EXC_MAX;
            break;
        case ITEM_STR_GIANT:
            f.cand = item->spell_slot[2] + STR_18;
            if (f.cand == STR_18)
                f.cand_exc = EXC_MAX;
            break;
        }
        KeepBestStrength(&f.best_exc, (int32_t)&f.cand_exc, (int32_t)&f.value, &f.cand);
    }

    switch (st) {
    case AB_STR:
        if (FindEffect(pl, EF_STRENGTHENED, (uint8_t *)&f.eff)) {
            DecodeStrengthValue((uint8_t *)f.eff, &f.cand, &f.cand_exc);
            if (f.value <= STR_18 && f.best_exc < EXC_MAX) {
                f.cand += f.value;
                if (f.cand > STR_18) {
                    if (IS_WARRIOR(pl)) {
                        f.cand_exc = pl->exc_strength + f.cand * 10 - 180;
                        if (f.cand_exc > EXC_MAX)
                            f.cand_exc = EXC_MAX;
                        f.cand = STR_18;
                    } else {
                        f.cand = STR_18;
                    }
                }
            }
            KeepBestStrength(&f.best_exc, (int32_t)&f.cand_exc, (int32_t)&f.value, &f.cand);
        }
        if (FindEffect(pl, EF_GIANT_STRENGTH, (uint8_t *)&f.eff)) {
            DecodeStrengthValue((uint8_t *)f.eff, &f.cand, &f.cand_exc);
            KeepBestStrength(&f.best_exc, (int32_t)&f.cand_exc, (int32_t)&f.value, &f.cand);
        }
        if (FindEffect(pl, EF_ENLARGED, (uint8_t *)&f.eff)) {
            DecodeStrengthValue((uint8_t *)f.eff, &f.cand, &f.cand_exc);
            KeepBestStrength(&f.best_exc, (int32_t)&f.cand_exc, (int32_t)&f.value, &f.cand);
        }
        pl->ability[AB_STR].current = f.value;
        pl->exc_strength = f.best_exc;
        break;

    case AB_INT:
    case AB_WIS:
        if (FindEffect(pl, EF_MENTALLY_ENFEEBLED, (uint8_t *)&f.eff))
            f.value = 3;
        pl->ability[st].current = f.value;
        break;

    case AB_DEX:
        break;

    case AB_CON:
        classes = 0;
        old_max = pl->hp_max;
        pl->hp_max = pl->hp_base;
        for (cls = 0; cls <= 6; cls++) {
            lv = pl->level_former[cls];
            if (lv > 0)
                AddConHitPointBonus(cls, lv, &f.con_bonus, &f.value);
            lv = pl->level[cls];
            if (lv > 0)
                classes++;
            if (lv > MaxHitDiceLevels[cls])
                lv = MaxHitDiceLevels[cls];
            if (lv > pl->dual_class_level) {
                lv -= pl->dual_class_level;
                AddConHitPointBonus(cls, lv, &f.con_bonus, &f.value);
            }
        }
        f.con_bonus = (int16_t)f.con_bonus / (int16_t)classes;
        pl->hp_max += f.con_bonus;
        if (pl->hp_max > old_max)
            pl->hp = pl->hp + (pl->hp_max - old_max);
        if (pl->hp_max < old_max) {
            if ((int16_t)(old_max - pl->hp_max) < (int16_t)pl->hp)
                pl->hp -= old_max - pl->hp_max;
            else
                pl->hp = 0;
        }
        pl->ability[AB_CON].current = f.value;
        if (pl->ability[AB_CON].current >= 20)
            AddEffect(pl, EF_CON_REGENERATION, 60, 0xff, 1);
        else
            RemoveEffect(pl, EF_CON_REGENERATION, NULL);
        break;

    case AB_CHA:
        if (FindEffect(pl, EF_FRIENDLY, (uint8_t *)&f.eff))
            f.value += f.eff->param;
        pl->ability[AB_CHA].current = f.value;
        break;
    }
}

/*
 * DamagePlayer   [$2376e]
 * The character takes damage (cut to a byte).  Effects may change it
 * (resistances); when saved is set the saving throw succeeded and on_save
 * says what that does (none or half), otherwise the fire shields of the
 * target answer.  The message tells the kind of damage (type 0 counts as
 * magic: the original tests DamageType & 8 == DamageType).  A caster in
 * combat loses the spell he prepares; a character who goes down falls,
 * dying or dead.
 */
void DamagePlayer(Player *pl, int16_t damage, int16_t on_save, int16_t saved)
{
    char text[81];

    DamageAmount = (uint8_t)damage;
    TriggerEvent(EV_DAMAGE, (uint8_t *)&pl);
    if ((int8_t)saved) {
        switch ((int8_t)on_save) {
        case SAVE_NO_DAMAGE:
            DamageAmount = 0;
            break;
        case SAVE_HALF_DAMAGE:
            DamageAmount = (int16_t)DamageAmount / 2;
            break;
        }
    } else {
        TriggerEvent(EV_FIRE_SHIELD, (uint8_t *)&pl);
    }
    if ((int16_t)DamageAmount <= 0 || !pl->active)
        return;

    if (DamageAmount == 1)
        strcpy(text, MsgTakes1Point);
    else
        FormatTo((int32_t)text, (int32_t)FmtTakesDamage, DamageAmount, MsgPointsOfDamage2);
    switch (DamageType & ~DAMAGE_MAGICAL) {
    case DAMAGE_FIRE:
        strcpy(text, (char *)FormatText((int32_t)FmtFromFire, text));
        break;
    case DAMAGE_COLD:
        strcpy(text, (char *)FormatText((int32_t)FmtFromCold, text));
        break;
    case DAMAGE_ELECTRICITY:
        strcpy(text, (char *)FormatText((int32_t)FmtFromElectricity, text));
        break;
    default:
        if ((DamageType & DAMAGE_MAGICAL) == DamageType)
            strcpy(text, (char *)FormatText((int32_t)FmtFromMagic, text));
        break;
    }
    RedrawCombatPanel = 1;
    ShowCombatantPanel(pl);
    ShowCombatHit(pl, 0, (uint8_t *)text);
    UpdateDyingStatus(pl, DamageAmount);

    if (GameMode == GM_COMBAT) {
        pl->turn->can_cast = 0;
        if (pl->turn->spell > 0) {
            PlayerMessage(pl, (uint8_t *)MsgLostASpell22, 12, 1);
            MarkSpellCast(pl, pl->turn->spell);
            ResetCombatTurn(pl);
        }
    }
    if (!pl->active) {
        strcpy(text, MsgGoesDown2);
        if (!(pl->creature_flags2 & CREATURE2_NO_DYING)) {
            if (pl->status == STATUS_DYING)
                strcpy(text, (char *)FormatText((int32_t)FmtAndIsDying, text));
            if (pl->status == STATUS_DEAD || pl->status == STATUS_GONE ||
                pl->status == STATUS_PETRIFIED)
                strcpy(text, MsgIsKilled4);
        }
        PlayerMessage(pl, (uint8_t *)text, TextRow + 1, 0);
        if (GameMode != GM_COMBAT) {
            WaitGameSpeed();
        } else {
            DropEffects(pl);
            TriggerEvent(EV_KNOCKED_OUT, (uint8_t *)&pl);
            if (!pl->active && pl->status != STATUS_10)
                CombatantFalls(pl);
            else
                WaitGameSpeed();
        }
    }
    ClearMessageArea();
}
