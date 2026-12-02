/* effect_events.c - module m21c48 ($21C48-$22CEE) of the original program.
 *
 * Effects (spells, items, monster powers) on the characters: a scroll of
 * random spells, writing the character variables of the scripts, knocking
 * a character out, removing an effect, magic resistance, and the events
 * of combat and magic that call the handlers of the effects concerned.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t GameMode;                  /* $75B12 */
extern struct AreaHit TargetX[];      /* $76C50: [1..AreaCount] found by FindInArea */
extern uint8_t AreaCount;                 /* $76D44: entries found by FindInArea */
extern uint16_t DamageAmount;              /* $76AD0 */
extern uint16_t DamageType;                /* $76AD2 */
extern uint8_t EffectPool[];              /* $775A2 */
extern void (*EffectHandlers[])(Player *, Effect *, int16_t);  /* $77700 one per effect type */
extern uint8_t IncomingEffect;            /* $77702 effect a spell is about to give */
extern uint8_t EffectHandlersDisabled;    /* $77703 */
#define HANDLER_WHILE_DISABLED  127   /* EffectHandlers[127] ($778FC), used instead while disabled */

#define ITEM_SCROLL         0x27
#define LAST_SPELL_ID       0x7e

#define STATUS_GONE         8           /* disintegrated, dispelled */

#define SEARCH_RADIUS       1           /* squares searched around a member */
#define PRAYER_RADIUS       6

#define NO_FILTER           0xff        /* FindInArea: any combatant */

/* character variables written by the scripts (as in EclReadCharVar) */
#define CV_MEMORIZED        0x41f       /* ..$4AB */
#define CV_AGE              0x4b1
#define CV_MOVEMENT         0x538
#define CV_MONEY            0x54c       /* ..$551: platinum, gems, jewelry */
#define CV_ALIGNMENT        0x568
#define CV_AC_BASE          0x571
#define CV_MAGIC_RES        0x5ec
#define CV_STATUS           0x5ee
#define CV_COMBAT_SIDE      0x5f0
#define CV_HP               0x5fd

/*
 * MakeRandomScroll   [$21c48]
 * Fills an item template (from Item.type on) with a scroll of three
 * random magic-user spells, worth 3000.
 */
void MakeRandomScroll(uint8_t *item)
{
    struct ItemTemplate *scroll = (struct ItemTemplate *)item;
    uint8_t spell;
    uint8_t found;

    ClearMem((int32_t)scroll, sizeof(struct ItemTemplate));
    scroll->type = ITEM_SCROLL;
    scroll->name_word[2] = 0x28;
    scroll->name_word[1] = 0x27;
    scroll->name_word[0] = 0x66;
    scroll->bonus = 1;
    scroll->weight = 1;
    scroll->value = 3000;
    scroll->cursed = 0;
    scroll->quantity = 0;
    for (LoopCounter = 1; LoopCounter <= 3; LoopCounter++) {
        found = 0;
        do {
            spell = (uint8_t)RollDice(1, LAST_SPELL_ID);
            if (SpellTable[spell].spell_class == SPELLS_MAGE)
                found = 1;
        } while (!found);
        scroll->spell_slot[LoopCounter] = spell;
    }
}

/*
 * EclWriteCharVar   [$21cda]
 * The character variables a script can change (see EclReadCharVar);
 * setting the status also sets active when it is 0 (okay).
 */
void EclWriteCharVar(int16_t var, int16_t value)
{
    uint16_t v = var;

    if (v >= CV_MEMORIZED && v <= CV_MEMORIZED + 0x8c) {
        CurrentPlayer->memorized[v - CV_MEMORIZED] = (uint8_t)value;
        return;
    }
    switch (v) {
    case CV_AGE:
        CurrentPlayer->age = value;
        break;
    case CV_MOVEMENT:
        CurrentPlayer->movement_base = (uint8_t)value;
        break;
    case CV_MONEY + 0: case CV_MONEY + 1: case CV_MONEY + 2:
    case CV_MONEY + 3: case CV_MONEY + 4: case CV_MONEY + 5:
        switch ((int8_t)((v - CV_MONEY) >> 1)) {
        case 0:  CurrentPlayer->platinum = value; break;
        case 1:  CurrentPlayer->gems = value; break;
        default: CurrentPlayer->jewelry = value; break;
        }
        break;
    case CV_ALIGNMENT:
        CurrentPlayer->alignment = (uint8_t)value;
        break;
    case CV_AC_BASE:
        CurrentPlayer->armor_class_base = (uint8_t)value;
        break;
    case CV_MAGIC_RES:
        CurrentPlayer->magic_resistance = (uint8_t)value;
        break;
    case CV_STATUS:
        CurrentPlayer->status = (uint8_t)value;
        CurrentPlayer->active = value == STATUS_OKAY;
        break;
    case CV_COMBAT_SIDE:
        CurrentPlayer->combat_side = (uint8_t)value;
        break;
    case CV_HP:
        CurrentPlayer->hp = (uint8_t)value;
        break;
    }
}

/*
 * KnockOut   [$21e06]
 * Shows message and, unless the character is already dead, petrified or
 * gone, gives him the new status with 0 hit points: his effects end, the
 * knock-out event runs and, if still down, he falls on the combat map.
 */
void KnockOut(Player *pl, int16_t status, int32_t message)
{
    PlayerMessage(pl, (uint8_t *)message, 10, 0);
    switch ((int8_t)pl->status) {
    case STATUS_DEAD:
    case STATUS_PETRIFIED:
    case STATUS_GONE:
        return;
    }
    pl->status = (uint8_t)status;
    pl->active = 0;
    pl->hp = 0;
    DropEffects(pl);
    TriggerEvent(13, (uint8_t *)&pl);
    if (!pl->active)
        CombatantFalls(pl);
    WaitShort();
    ClearMessageArea();
    if (GameMode != GM_COMBAT)
        ShowPartyList(CurrentPlayer);
}

/*
 * RemoveEffect   [$21e98]
 * Removes an effect of the character: the given one, or (NULL) the first
 * of that type.  Its handler is called first when the effect asks for it;
 * the abilities the effect changed are computed again.
 * (effect is an Effect*.)
 */
void RemoveEffect(Player *pl, int16_t type, Player *effect)
{
    struct Effect *eff = (struct Effect *)effect;
    struct Effect *prev;
    uint8_t t = (uint8_t)type;

    if (eff == NULL) {
        for (eff = pl->effects; eff != NULL && eff->type != t; eff = eff->next)
            ;
    }
    if (eff == NULL)
        return;
    if (eff->call_on_remove)
        CallEffectHandler(t, pl, (Player *)eff, 1);
    if (pl->effects == eff) {
        pl->effects = eff->next;
    } else {
        for (prev = pl->effects; prev != NULL && prev->next != eff; prev = prev->next)
            ;
        prev->next = eff->next;
    }
    PoolFree((int32_t)eff, sizeof(struct Effect), EffectPool);
    if (t == EF_FRIENDLY)
        RecomputeStat(pl, AB_CHA);
    if (t == EF_ENLARGED || t == EF_STRENGTHENED)
        RecomputeStat(pl, AB_STR);
    if (t == EF_MENTALLY_ENFEEBLED) {
        RecomputeStat(pl, AB_INT);
        RecomputeStat(pl, AB_WIS);
    }
}

/*
 * CheckMagicResistance   [$21f76]
 * Against an incoming spell effect or magical damage: the character
 * resists with d100 <= resistance + 5 x (11 - caster level).  Resisted,
 * the damage is cancelled, and the effect too unless it is $5B or $52.
 */
void CheckMagicResistance(uint8_t *target)
{
    struct Player *pl = (struct Player *)target;
    uint16_t resistance = pl->magic_resistance;
    uint8_t caster_level;
    int16_t needed;

    if (resistance == 0)
        return;
    if (!IncomingEffect && !(DamageType & 8))
        return;
    caster_level = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    needed = (int16_t)((11 - caster_level) * 5L) + resistance;
    if (RollDice(1, 100) <= needed) {
        DamageAmount = 0;
        if (IncomingEffect != 0x5b && IncomingEffect != 0x52)
            IncomingEffect = 0;
    }
}

/*
 * EffectEventCheck   [$21fee]
 * Calls the handler of effect type for the character *target when he has
 * it.  Silence, protection from evil/good 10' and prayer also work from a
 * party member who has them: anywhere out of combat, in combat only when
 * the character is within 1 square (prayer: 6) of him.
 * (target is a Player**.)
 */
void EffectEventCheck(uint8_t *target, int16_t type)
{
    struct Player **who = (struct Player **)target;
    struct Effect *eff;
    struct AreaHit saved_area[60];
    struct Player *pl = PartyList;
    uint8_t t = (uint8_t)type;
    uint8_t found = 0;
    uint8_t radius;
    uint8_t i;
    uint8_t size;
    int8_t y, x;

    if (FindEffect(*who, t, (uint8_t *)&eff)) {
        found = 1;
    } else if (t == EF_SILENCED || t == EF_PROTECTED_FROM_EVIL_10FT ||
               t == EF_PROTECTED_FROM_GOOD_10FT || t == EF_AFFECTED_BY_PRAYER) {
        CopyBytes((Player *)&TargetX[1], (Player *)saved_area, sizeof(saved_area));
        for (; pl != NULL && !found; pl = pl->next) {
            if (!FindEffect(pl, t, (uint8_t *)&eff))
                continue;
            if (GameMode != GM_COMBAT) {
                found = 1;
                continue;
            }
            radius = t == EF_AFFECTED_BY_PRAYER ? PRAYER_RADIUS : SEARCH_RADIUS;
            size = CombatantSize(pl);
            y = CombatantY(pl);
            x = CombatantX(pl);
            FindInArea(x, y, radius, NO_FILTER, size);
            for (i = 1; i <= AreaCount; i++) {
                if ((int8_t)CombatantIndex(*who) == (int8_t)TargetX[i].combatant)
                    found = 1;
            }
        }
        CopyBytes((Player *)saved_area, (Player *)&TargetX[1], sizeof(saved_area));
    }
    if (found)
        CallEffectHandler(t, *who, (Player *)eff, 0);
}

/*
 * CallEffectHandler   [$22124]
 * Calls the handler of effect type (or the replacement handler while the
 * handlers are disabled) with the character, the effect (an Effect*) and
 * removing (1 when the effect is being removed).
 */
void CallEffectHandler(int16_t type, Player *pl, Player *effect, int16_t removing)
{
    if (EffectHandlersDisabled)
        EffectHandlers[HANDLER_WHILE_DISABLED](pl, (Effect *)effect, (int8_t)removing);
    else
        EffectHandlers[(uint8_t)type](pl, (Effect *)effect, (int8_t)removing);
}

/*
 * TriggerEvent   [$22176]
 * Something happens to the character *target (a Player**): every effect
 * that reacts to that event is checked, in the original's order.  The
 * events: 6 damage, 9 spell, 13 knocked out; the others by the effects
 * they check (unnamed effect types in hex).
 */
void TriggerEvent(int16_t event, uint8_t *target)
{
    switch ((uint8_t)event) {
    case 1:     /* seen: invisibility */
        EffectEventCheck(target, EF_INVISIBLE_SPELL);
        EffectEventCheck(target, EF_INVISIBLE_TO_ANIMALS);
        EffectEventCheck(target, EF_BLINKING);
        break;
    case 2:
        EffectEventCheck(target, 0x56);
        EffectEventCheck(target, 0x65);
        EffectEventCheck(target, 0x66);
        EffectEventCheck(target, EF_FIRE_TOUCH);
        EffectEventCheck(target, 0x41);
        EffectEventCheck(target, EF_VORPAL_WEAPON);
        EffectEventCheck(target, 0x20);
        EffectEventCheck(target, 0x58);
        break;
    case 3:
        EffectEventCheck(target, 0x40);
        EffectEventCheck(target, 0x56);
        EffectEventCheck(target, 0x65);
        EffectEventCheck(target, 0x66);
        EffectEventCheck(target, EF_FIRE_TOUCH);
        EffectEventCheck(target, 0x41);
        EffectEventCheck(target, 0x20);
        EffectEventCheck(target, 0x68);
        EffectEventCheck(target, 0x6c);
        break;
    case 4:
        EffectEventCheck(target, EF_WEAKENED);
        EffectEventCheck(target, 0x69);
        EffectEventCheck(target, 0x78);
        EffectEventCheck(target, 0x4b);
        EffectEventCheck(target, 0x74);
        break;
    case 5:
        EffectEventCheck(target, EF_DUPLICATED);
        EffectEventCheck(target, EF_PROTECTED_FROM_NORMAL_MISSILES);
        EffectEventCheck(target, 0x3c);
        EffectEventCheck(target, 0x42);
        EffectEventCheck(target, 0x43);
        EffectEventCheck(target, 0x50);
        EffectEventCheck(target, 0x51);
        EffectEventCheck(target, 0x70);
        EffectEventCheck(target, 0x52);
        EffectEventCheck(target, 0x67);
        EffectEventCheck(target, 0x7d);
        break;
    case 6:     /* damage: resistances and immunities */
        CheckMagicResistance(*(uint8_t **)target);
        EffectEventCheck(target, EF_RESISTANT_TO_COLD);
        EffectEventCheck(target, EF_SHIELDED);
        EffectEventCheck(target, EF_FIRE_RESISTANT_SPELL);
        EffectEventCheck(target, EF_DUPLICATED);
        EffectEventCheck(target, EF_IMMUNE_TO_ELECTRICITY);
        EffectEventCheck(target, 0x28);
        EffectEventCheck(target, EF_FIRE_SHIELD_HOT_FLAMES);
        EffectEventCheck(target, EF_FIRE_SHIELD_COLD_FLAMES);
        EffectEventCheck(target, EF_FIRE_RESISTANT_RING);
        EffectEventCheck(target, EF_IMMUNE_TO_DRAGON_BREATH);
        EffectEventCheck(target, 0x4f);
        EffectEventCheck(target, EF_IMMUNE_TO_FIRE);
        EffectEventCheck(target, EF_IMMUNE_TO_COLD);
        EffectEventCheck(target, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_WITHIN_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_RESIST_FIRE_DRUID);
        CheckDamageTypeImmunity(*(uint8_t **)target);
        break;
    case 7:     /* can he act */
        EffectEventCheck(target, EF_HARRASSED_BY_SNAKES);
        EffectEventCheck(target, EF_BEFUDDLED);
        EffectEventCheck(target, EF_HELPLESS);
        EffectEventCheck(target, EF_HELD);
        EffectEventCheck(target, EF_ASLEEP);
        EffectEventCheck(target, EF_STUNNED);
        EffectEventCheck(target, 0x33);
        break;
    case 8:
        EffectEventCheck(target, EF_INVISIBLE_RING);
        EffectEventCheck(target, EF_WEARING_MAGICAL_CLOAK);
        EffectEventCheck(target, 0x64);
        break;
    case 9:     /* a spell reaches him */
        CheckMagicResistance(*(uint8_t **)target);
        EffectEventCheck(target, 0x12);
        EffectEventCheck(target, EF_DUPLICATED);
        EffectEventCheck(target, 0x28);
        EffectEventCheck(target, EF_WITHIN_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_IMMUNE_TO_DISEASE);
        EffectEventCheck(target, 0x4f);
        EffectEventCheck(target, EF_IMMUNE_TO_FEAR);
        EffectEventCheck(target, 0x5f);
        EffectEventCheck(target, EF_SHIELDED_BY_MIND_BLANK);
        break;
    case 10:    /* to-hit modifiers */
        EffectEventCheck(target, EF_BLESSED);
        EffectEventCheck(target, EF_CURSED);
        EffectEventCheck(target, 0x1a);
        EffectEventCheck(target, EF_BLIND);
        EffectEventCheck(target, EF_ACCURSED);
        EffectEventCheck(target, EF_AFFECTED_BY_PRAYER);
        EffectEventCheck(target, 0x78);
        break;
    case 11:    /* armour class */
        EffectEventCheck(target, EF_DISPELLING_EVIL);
        EffectEventCheck(target, EF_PROTECTED_FROM_EVIL);
        EffectEventCheck(target, EF_PROTECTED_FROM_GOOD);
        EffectEventCheck(target, EF_BARKSKIN);
        EffectEventCheck(target, EF_SHIELDED);
        EffectEventCheck(target, EF_NAUSEATED);
        EffectEventCheck(target, EF_BLIND);
        EffectEventCheck(target, EF_PROTECTED_FROM_EVIL_10FT);
        EffectEventCheck(target, EF_PROTECTED_FROM_GOOD_10FT);
        EffectEventCheck(target, 0x76);
        EffectEventCheck(target, EF_MAGICALLY_HIGHLIGHTED);
        EffectEventCheck(target, EF_IRON_SKIN);
        break;
    case 12:    /* saving throws */
        EffectEventCheck(target, EF_PROTECTED_FROM_EVIL);
        EffectEventCheck(target, EF_PROTECTED_FROM_GOOD);
        EffectEventCheck(target, EF_RESISTANT_TO_COLD);
        EffectEventCheck(target, EF_BARKSKIN);
        EffectEventCheck(target, EF_SHIELDED);
        EffectEventCheck(target, EF_FIRE_RESISTANT_SPELL);
        EffectEventCheck(target, EF_BLIND);
        EffectEventCheck(target, EF_ACCURSED);
        EffectEventCheck(target, EF_PROTECTED_FROM_EVIL_10FT);
        EffectEventCheck(target, EF_PROTECTED_FROM_GOOD_10FT);
        EffectEventCheck(target, EF_AFFECTED_BY_PRAYER);
        EffectEventCheck(target, EF_FIRE_SHIELD_HOT_FLAMES);
        EffectEventCheck(target, EF_FIRE_SHIELD_COLD_FLAMES);
        EffectEventCheck(target, EF_FIRE_RESISTANT_RING);
        EffectEventCheck(target, 0x5e);
        EffectEventCheck(target, 0x61);
        EffectEventCheck(target, 0x7e);
        break;
    case 13:    /* knocked out: nothing */
        break;
    case 14:
        EffectEventCheck(target, 0x46);
        EffectEventCheck(target, 0x53);
        EffectEventCheck(target, 0x54);
        EffectEventCheck(target, 0x55);
        EffectEventCheck(target, 0x5a);
        EffectEventCheck(target, 0x5b);
        EffectEventCheck(target, 0x60);
        EffectEventCheck(target, 0x3a);
        EffectEventCheck(target, 0x75);
        EffectEventCheck(target, 0x72);
        break;
    case 15:
        EffectEventCheck(target, EF_CHARMED);
        EffectEventCheck(target, EF_SILENCED);
        EffectEventCheck(target, EF_NAUSEATED);
        EffectEventCheck(target, EF_MENTALLY_ENFEEBLED);
        EffectEventCheck(target, 0x52);
        break;
    case 16:
        EffectEventCheck(target, EF_INVISIBLE_SPELL);
        EffectEventCheck(target, EF_INVISIBLE_TO_ANIMALS);
        EffectEventCheck(target, EF_BLINKING);
        EffectEventCheck(target, 0x2f);
        EffectEventCheck(target, 0x30);
        EffectEventCheck(target, EF_WEARING_MAGICAL_CLOAK);
        break;
    case 17:
        EffectEventCheck(target, EF_BLESSED);
        EffectEventCheck(target, EF_CHARMED);
        break;
    case 18:    /* movement */
        EffectEventCheck(target, EF_WEARING_MAGICAL_BOOTS);
        EffectEventCheck(target, EF_HASTENED);
        EffectEventCheck(target, EF_SLOWED);
        EffectEventCheck(target, 0x63);
        break;
    case 19:
        EffectEventCheck(target, EF_CHARMED);
        EffectEventCheck(target, EF_CARRIES_SPIRITUAL_HAMMER);
        break;
    case 20:    /* fire shields */
        EffectEventCheck(target, EF_FIRE_SHIELD_HOT_FLAMES);
        EffectEventCheck(target, EF_FIRE_SHIELD_COLD_FLAMES);
        break;
    case 21:
        EffectEventCheck(target, EF_CONFUSED);
        break;
    case 24:
        EffectEventCheck(target, 0x64);
        break;
    }
}

/* clouds on the combat map (ProbeCombatStep) */
#define CLOUD_BLADE_BARRIER     0x1b
#define CLOUD_CLOUDKILL         0x1c
#define CLOUD_STINKING          0x1d
#define CLOUD_1E                0x1e
#define CLOUD_1F                0x1f
#define CLOUD_1D6               0x20

/* spells whose effects the clouds give (SpellNames) */
#define SP_STINKING_CLOUD       0x22
#define SP_CLOUD_KILL           0x5b
#define SP_BLADE_BARRIER        0x65

#define CREATURE2_NO_POISON     0x10    /* Player.creature_flags2: not hurt by Cloudkill */
#define CREATURE2_NO_NAUSEA     0x18    /* ... nor by a stinking cloud */

#define DAMAGE_MAGICAL          0x08    /* DamageType bits */
#define DAMAGE_POISON           0x80

extern uint8_t TurnIsVisible;                 /* $75E25: follow the combatants with the view */
extern uint8_t AreaSpell;                 /* $76C53: an area spell is being applied */

extern __far char MsgStartsToCough[];   /* $22C62 */
extern __far char MsgLostASpell2[];      /* $22C72 */
extern __far char MsgChokesFromNausea[];/* $22C7F */
extern __far char MsgIsPoisoned1[];     /* $22C9B */
extern __far char MsgIsKilled1[];       /* $22CA7 */
extern __far char MsgIsPoisoned2[];     /* $22CB1 */
extern __far char MsgIsKilled2[];       /* $22CBD */
extern __far char MsgIsPoisoned3[];     /* $22CC7 */
extern __far char MsgIsKilled3[];       /* $22CD3 */
extern __far char MsgCutByKnives[];     /* $22CDD */

/* Cloudkill: poisoned and killed */
static void poisoned_to_death(Player *pl, char *poisoned, char *killed)
{
    PlayerMessage(pl, (uint8_t *)poisoned, 10, 0);
    WaitShort();
    AddEffect(pl, EF_POISONED, 0, 0xff, 0);
    KnockOut(pl, STATUS_DEAD, (int32_t)killed);
}

/*
 * CheckCombatantInCloud   [$22822]
 * An active combatant stands in (or enters) a cloud on the combat map:
 * blade barrier (8d8, saving throw when save_allowed), Cloudkill (kills
 * up to 6 hit dice: 5 with a save at -4, 6 with a save; 1d10 above),
 * stinking cloud (nauseated if he saves, helpless otherwise; ignored when
 * no_stinking), cloud $20 (1d6).  The view follows him when he is out of
 * sight.
 * The locals are laid out as in the original frame: for a stinking cloud
 * the original passes to the nausea handler the effect pointer of the
 * helplessness check, which may never have been written.
 */
void CheckCombatantInCloud(Player *pl, int16_t save_allowed, int16_t no_stinking)
{
    struct CloudCheckFrame f;
    int8_t saved;
    struct Player *saved_player;
    int8_t cy, cx;

    if (!pl->active)
        return;
    AreaSpell = 1;
    ProbeCombatStep(pl, 8, &f.x, &f.y, &f.cloud);
    if (f.cloud == 0 || (f.cloud == CLOUD_STINKING && (uint8_t)no_stinking)) {
        AreaSpell = 0;
        return;
    }
    if (!CombatantVisible(pl, 1) && TurnIsVisible) {
        cy = CombatantY(pl);
        cx = CombatantX(pl);
        CenterView(cx, cy, 0xff, 8);
    }

    switch (f.cloud) {
    case CLOUD_BLADE_BARRIER:
        CastingSpell = SP_BLADE_BARRIER;
        DamageType = DAMAGE_MAGICAL;
        DamageAmount = 0xff;
        TriggerEvent(9, (uint8_t *)&pl);
        if (DamageAmount && pl->active &&
            (!(uint8_t)save_allowed || !SavingThrow(pl, 4, 0))) {
            PlayerMessage(pl, (uint8_t *)MsgCutByKnives, 10, 0);
            WaitShort();
            DamagePlayer(pl, RollDamageDice(8, 8), 0, 0);
        }
        break;

    case CLOUD_CLOUDKILL:
        CastingSpell = SP_CLOUD_KILL;
        if (!pl->active || (pl->creature_flags2 & CREATURE2_NO_POISON))
            break;
        switch (pl->highest_level) {
        case 0: case 1: case 2: case 3: case 4:
            poisoned_to_death(pl, MsgIsPoisoned1, MsgIsKilled1);
            break;
        case 5:
            if (!SavingThrow(pl, 0, -4))
                poisoned_to_death(pl, MsgIsPoisoned2, MsgIsKilled2);
            break;
        case 6:
            if (!SavingThrow(pl, 0, 0))
                poisoned_to_death(pl, MsgIsPoisoned3, MsgIsKilled3);
            break;
        default:
            DamageType = DAMAGE_POISON | DAMAGE_MAGICAL;
            DamagePlayer(pl, RollDamageDice(1, 10), 0, 0);
            break;
        }
        break;

    case CLOUD_STINKING:
        CastingSpell = SP_STINKING_CLOUD;
        if (pl->undead_type != 0 || FindEffect(pl, EF_HELPLESS, (uint8_t *)&f.helpless) ||
            (pl->creature_flags2 & CREATURE2_NO_NAUSEA))
            break;
        saved = SavingThrow(pl, 0, 0);
        saved_player = CurrentPlayer;
        if (saved) {
            ApplySpellEffect(pl, EF_NAUSEATED, RollDice(1, 4) + 1, 0xff, 0, 0, saved,
                             (uint8_t *)MsgStartsToCough);
            f.nausea = NULL;
            if (FindEffect(pl, EF_NAUSEATED, (uint8_t *)&f.nausea)) {
                CallEffectHandler(EF_NAUSEATED, pl, (Player *)f.helpless, 0);  /* sic */
                if (pl->turn->spell > 0) {
                    /* a spell being prepared is lost */
                    PlayerMessage(pl, (uint8_t *)MsgLostASpell2, 12, 1);
                    MarkSpellCast(pl, pl->turn->spell);
                    ResetCombatTurn(pl);
                }
            }
        } else {
            ApplySpellEffect(pl, EF_HELPLESS, RollDice(1, 4) + 1, 0xff, 0, 0, saved,
                             (uint8_t *)MsgChokesFromNausea);
            if (FindEffect(pl, EF_HELPLESS, (uint8_t *)&f.helpless))
                CallEffectHandler(EF_HELPLESS, pl, (Player *)f.helpless, 0);
        }
        CurrentPlayer = saved_player;
        break;

    case CLOUD_1D6:
        DamagePlayer(pl, RollDamageDice(1, 6), 0, 0);
        break;
    }
    AreaSpell = 0;
}
