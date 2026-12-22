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


#define SEARCH_RADIUS       1           /* squares searched around a member */
#define PRAYER_RADIUS       6

#define NO_FILTER           0xff        /* FindInArea: any combatant */

/*
 * MakeRandomScroll   [$21c48]
 * Fills an item record (from Item.type on) with a scroll of three
 * random magic-user spells, worth 3000.
 */
void MakeRandomScroll(struct ItemRecord *scroll)
{
    uint8_t spell;
    uint8_t found;

    ClearMem(scroll, sizeof(struct ItemRecord));
    scroll->type = IT_SCROLL_MAGE;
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
    uint16_t char_var = var;

    if (char_var >= CV_MEMORIZED && char_var <= CV_MEMORIZED + MEMORIZED_SIZE - 1) {
        CurrentPlayer->memorized[char_var - CV_MEMORIZED] = (uint8_t)value;
        return;
    }
    switch (char_var) {
    case CV_AGE:
        CurrentPlayer->age = value;
        break;
    case CV_MOVEMENT:
        CurrentPlayer->movement_base = (uint8_t)value;
        break;
    case CV_MONEY + 0: case CV_MONEY + 1: case CV_MONEY + 2:
    case CV_MONEY + 3: case CV_MONEY + 4: case CV_MONEY + 5:
        switch ((int8_t)((char_var - CV_MONEY) >> 1)) {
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
void KnockOut(Player *pl, int16_t status, char *message)
{
    PlayerMessage(pl, message, PANEL_MESSAGE_ROW, 0);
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
    TriggerEvent(EVENT_KNOCKED_OUT, &pl);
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
 */
void RemoveEffect(Player *pl, int16_t type, struct Effect *effect)
{
    struct Effect *eff = effect;
    struct Effect *prev;
    uint8_t effect_type = (uint8_t)type;

    if (eff == NULL) {
        for (eff = pl->effects; eff != NULL && eff->type != effect_type; eff = eff->next)
            ;
    }
    if (eff == NULL)
        return;
    if (eff->call_on_remove)
        CallEffectHandler(effect_type, pl, eff, 1);
    if (pl->effects == eff) {
        pl->effects = eff->next;
    } else {
        for (prev = pl->effects; prev != NULL && prev->next != eff; prev = prev->next)
            ;
        prev->next = eff->next;
    }
    PoolFree(eff, sizeof(struct Effect), &EffectPool);
    if (effect_type == EF_FRIENDLY)
        RecomputeStat(pl, AB_CHA);
    if (effect_type == EF_ENLARGED || effect_type == EF_STRENGTHENED)
        RecomputeStat(pl, AB_STR);
    if (effect_type == EF_MENTALLY_ENFEEBLED) {
        RecomputeStat(pl, AB_INT);
        RecomputeStat(pl, AB_WIS);
    }
}

/*
 * CheckMagicResistance   [$21f76]
 * Against an incoming spell effect or magical damage: the character
 * resists with d100 <= resistance + 5 x (11 - caster level).  Resisted,
 * the damage is cancelled, and the effect too unless it is
 * EF_BREATH_LIGHTNING or EF_SLAIN_BY_BLESSED_BOLTS.
 */
void CheckMagicResistance(Player *pl)
{
    uint16_t resistance = pl->magic_resistance;
    uint8_t caster_level;
    int16_t needed;

    if (resistance == 0)
        return;
    if (!IncomingEffect && !(DamageType & DMG_MAGIC))
        return;
    caster_level = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    needed = (int16_t)((11 - caster_level) * 5L) + resistance;
    if (RollDice(1, 100) <= needed) {
        DamageAmount = 0;
        if (IncomingEffect != EF_BREATH_LIGHTNING && IncomingEffect != EF_SLAIN_BY_BLESSED_BOLTS)
            IncomingEffect = 0;
    }
}

/*
 * EffectEventCheck   [$21fee]
 * Calls the handler of effect type for the character *who when he has
 * it.  Silence, protection from evil/good 10' and prayer also work from a
 * party member who has them: anywhere out of combat, in combat only when
 * the character is within 1 square (prayer: 6) of him; the handler then
 * gets that member's effect record.
 */
void EffectEventCheck(Player **who, int16_t type)
{
    struct Effect *eff;
    struct AreaHit saved_area[60];
    struct Player *pl = PartyList;
    uint8_t effect_type = (uint8_t)type;
    uint8_t found = 0;
    uint8_t radius;
    uint8_t i;
    uint8_t size;
    int8_t y, x;

    if (FindEffect(*who, effect_type, &eff)) {
        found = 1;
    } else if (effect_type == EF_SILENCED || effect_type == EF_PROTECTED_FROM_EVIL_10FT ||
               effect_type == EF_PROTECTED_FROM_GOOD_10FT || effect_type == EF_AFFECTED_BY_PRAYER) {
        CopyBytes(AreaFound, saved_area, sizeof(saved_area));
        for (; pl != NULL && !found; pl = pl->next) {
            if (!FindEffect(pl, effect_type, &eff))
                continue;
            if (GameMode != GM_COMBAT) {
                found = 1;
                continue;
            }
            radius = effect_type == EF_AFFECTED_BY_PRAYER ? PRAYER_RADIUS : SEARCH_RADIUS;
            size = CombatantSize(pl);
            y = CombatantY(pl);
            x = CombatantX(pl);
            FindInArea(x, y, radius, NO_FILTER, size);
            for (i = 1; i <= AreaCount; i++) {
                if ((int8_t)CombatantIndex(*who) == (int8_t)AreaFound[i - 1].combatant)
                    found = 1;
            }
        }
        CopyBytes(saved_area, AreaFound, sizeof(saved_area));
    }
    if (found)
        CallEffectHandler(effect_type, *who, eff, 0);
}

/*
 * CallEffectHandler   [$22124]
 * Calls the handler of effect type (the EF_ITEM_POWER handler instead
 * while ItemPowerCall is set) with the character, the effect (an Effect*)
 * and removing (1 when the effect is being removed).
 */
void CallEffectHandler(int16_t type, Player *pl, struct Effect *effect, int16_t removing)
{
    if (ItemPowerCall)
        EffectHandlers[EF_ITEM_POWER](pl, effect, (int8_t)removing);
    else
        EffectHandlers[(uint8_t)type](pl, effect, (int8_t)removing);
}

/*
 * TriggerEvent   [$22176]
 * Something happens to the character *target (EVENT_*): every effect
 * that reacts to that event is checked, in the original's order.  No
 * effect reacts to EVENT_ATTACK_DECLARED and EVENT_KNOCKED_OUT.
 */
void TriggerEvent(int16_t event, Player **target)
{
    switch ((uint8_t)event) {
    case EVENT_TARGET_CHOSEN:
        EffectEventCheck(target, EF_INVISIBLE_SPELL);
        EffectEventCheck(target, EF_INVISIBLE_TO_ANIMALS);
        EffectEventCheck(target, EF_BLINKING);
        break;
    case EVENT_HIT_1:
        EffectEventCheck(target, EF_STRONG_POISON_ATTACK);
        EffectEventCheck(target, EF_DRAIN_LEVEL);
        EffectEventCheck(target, EF_DRAIN_TWO_LEVELS);
        EffectEventCheck(target, EF_FIRE_TOUCH);
        EffectEventCheck(target, EF_PETRIFYING_TOUCH);
        EffectEventCheck(target, EF_VORPAL_WEAPON);
        EffectEventCheck(target, EF_DISPEL_EVIL_HIT);
        EffectEventCheck(target, EF_PARALYZING_ATTACK);
        break;
    case EVENT_HIT_2:
        EffectEventCheck(target, EF_POISON_ATTACK);
        EffectEventCheck(target, EF_STRONG_POISON_ATTACK);
        EffectEventCheck(target, EF_DRAIN_LEVEL);
        EffectEventCheck(target, EF_DRAIN_TWO_LEVELS);
        EffectEventCheck(target, EF_FIRE_TOUCH);
        EffectEventCheck(target, EF_PETRIFYING_TOUCH);
        EffectEventCheck(target, EF_DISPEL_EVIL_HIT);
        EffectEventCheck(target, EF_FIRE_HIT_4D6);
        EffectEventCheck(target, EF_FIRE_HIT_2D6);
        break;
    case EVENT_DAMAGE_ROLLED:
        EffectEventCheck(target, EF_WEAKENED);
        EffectEventCheck(target, EF_RANGER_VS_GIANTS);
        EffectEventCheck(target, EF_TERRIFIED);
        EffectEventCheck(target, EF_SLAYER_WEAPON);
        EffectEventCheck(target, EF_CHANGING_WEAPON);
        break;
    case EVENT_DAMAGE_RECEIVED:
        EffectEventCheck(target, EF_DUPLICATED);
        EffectEventCheck(target, EF_PROTECTED_FROM_NORMAL_MISSILES);
        EffectEventCheck(target, EF_NEEDS_PLUS3);
        EffectEventCheck(target, EF_RESISTS_BLUNT);
        EffectEventCheck(target, EF_RESISTS_OTHER);
        EffectEventCheck(target, EF_HALF_DAMAGE_BELOW_PLUS3);
        EffectEventCheck(target, EF_HALF_DAMAGE_BELOW_PLUS4);
        EffectEventCheck(target, EF_ZAP_ATTACKERS);
        EffectEventCheck(target, EF_SLAIN_BY_BLESSED_BOLTS);
        EffectEventCheck(target, EF_NEEDS_PLUS1);
        EffectEventCheck(target, EF_NEEDS_PLUS2);
        break;
    case EVENT_DAMAGE:
        CheckMagicResistance(*target);
        EffectEventCheck(target, EF_RESISTANT_TO_COLD);
        EffectEventCheck(target, EF_SHIELDED);
        EffectEventCheck(target, EF_FIRE_RESISTANT_SPELL);
        EffectEventCheck(target, EF_DUPLICATED);
        EffectEventCheck(target, EF_IMMUNE_TO_ELECTRICITY);
        EffectEventCheck(target, EF_IMMUNE_BELOW_LEVEL_8);
        EffectEventCheck(target, EF_FIRE_SHIELD_HOT_FLAMES);
        EffectEventCheck(target, EF_FIRE_SHIELD_COLD_FLAMES);
        EffectEventCheck(target, EF_FIRE_RESISTANT_RING);
        EffectEventCheck(target, EF_IMMUNE_TO_DRAGON_BREATH);
        EffectEventCheck(target, EF_FIRE_HEALS);
        EffectEventCheck(target, EF_IMMUNE_TO_FIRE);
        EffectEventCheck(target, EF_IMMUNE_TO_COLD);
        EffectEventCheck(target, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_WITHIN_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_RESIST_FIRE_DRUID);
        CheckDamageTypeImmunity(*target);
        break;
    case EVENT_CAN_ACT:
        EffectEventCheck(target, EF_HARRASSED_BY_SNAKES);
        EffectEventCheck(target, EF_BEFUDDLED);
        EffectEventCheck(target, EF_HELPLESS);
        EffectEventCheck(target, EF_HELD);
        EffectEventCheck(target, EF_ASLEEP);
        EffectEventCheck(target, EF_STUNNED);
        EffectEventCheck(target, EF_SNAKE_CHARMED);
        break;
    case EVENT_PLACED:
        EffectEventCheck(target, EF_INVISIBLE_RING);
        EffectEventCheck(target, EF_WEARING_MAGICAL_CLOAK);
        EffectEventCheck(target, EF_TERRIFY_AURA);
        break;
    case EVENT_SPELL_REACHES:
        CheckMagicResistance(*target);
        EffectEventCheck(target, EF_HALF_ELF_TRAIT);
        EffectEventCheck(target, EF_DUPLICATED);
        EffectEventCheck(target, EF_IMMUNE_BELOW_LEVEL_8);
        EffectEventCheck(target, EF_WITHIN_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY);
        EffectEventCheck(target, EF_IMMUNE_TO_DISEASE);
        EffectEventCheck(target, EF_FIRE_HEALS);
        EffectEventCheck(target, EF_IMMUNE_TO_FEAR);
        EffectEventCheck(target, EF_ELF_TRAIT);
        EffectEventCheck(target, EF_SHIELDED_BY_MIND_BLANK);
        break;
    case EVENT_TO_HIT:
        EffectEventCheck(target, EF_BLESSED);
        EffectEventCheck(target, EF_CURSED);
        EffectEventCheck(target, EF_DWARF_TO_HIT);
        EffectEventCheck(target, EF_BLIND);
        EffectEventCheck(target, EF_ACCURSED);
        EffectEventCheck(target, EF_AFFECTED_BY_PRAYER);
        EffectEventCheck(target, EF_TERRIFIED);
        break;
    case EVENT_ARMOR_CLASS:
        EffectEventCheck(target, EF_DISPELLING_EVIL);
        EffectEventCheck(target, EF_PROTECTED_FROM_EVIL);
        EffectEventCheck(target, EF_PROTECTED_FROM_GOOD);
        EffectEventCheck(target, EF_BARKSKIN);
        EffectEventCheck(target, EF_SHIELDED);
        EffectEventCheck(target, EF_NAUSEATED);
        EffectEventCheck(target, EF_BLIND);
        EffectEventCheck(target, EF_PROTECTED_FROM_EVIL_10FT);
        EffectEventCheck(target, EF_PROTECTED_FROM_GOOD_10FT);
        EffectEventCheck(target, EF_DANCING);
        EffectEventCheck(target, EF_MAGICALLY_HIGHLIGHTED);
        EffectEventCheck(target, EF_IRON_SKIN);
        break;
    case EVENT_SAVING_THROW:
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
        EffectEventCheck(target, EF_CON_SAVE_BONUS);
        EffectEventCheck(target, EF_SHORT_RACE_SAVES);
        EffectEventCheck(target, EF_GAZE_IMMUNE);
        break;
    case EVENT_KNOCKED_OUT:
        break;
    case EVENT_AI_TURN:
        EffectEventCheck(target, EF_CONFUSING_GAZE);
        EffectEventCheck(target, EF_BREATH_GREAT_FIRE);
        EffectEventCheck(target, EF_BREATH_FIRE);
        EffectEventCheck(target, EF_BREATH_COLD);
        EffectEventCheck(target, EF_BREATH_POISON);
        EffectEventCheck(target, EF_BREATH_LIGHTNING);
        EffectEventCheck(target, EF_BREATH_ACID);
        EffectEventCheck(target, EF_PETRIFYING_GAZE);
        EffectEventCheck(target, EF_EYE_RAYS);
        EffectEventCheck(target, EF_PARALYZING_GAZE);
        break;
    case EVENT_TURN_BEGUN:
        EffectEventCheck(target, EF_CHARMED);
        EffectEventCheck(target, EF_SILENCED);
        EffectEventCheck(target, EF_NAUSEATED);
        EffectEventCheck(target, EF_MENTALLY_ENFEEBLED);
        EffectEventCheck(target, EF_SLAIN_BY_BLESSED_BOLTS);
        break;
    case EVENT_TO_HIT_AGAINST:
        EffectEventCheck(target, EF_INVISIBLE_SPELL);
        EffectEventCheck(target, EF_INVISIBLE_TO_ANIMALS);
        EffectEventCheck(target, EF_BLINKING);
        EffectEventCheck(target, EF_DWARF_TRAIT);
        EffectEventCheck(target, EF_GNOME_TRAIT);
        EffectEventCheck(target, EF_WEARING_MAGICAL_CLOAK);
        break;
    case EVENT_MORALE:
        EffectEventCheck(target, EF_BLESSED);
        EffectEventCheck(target, EF_CHARMED);
        break;
    case EVENT_ROUND_ATTACKS:
        EffectEventCheck(target, EF_WEARING_MAGICAL_BOOTS);
        EffectEventCheck(target, EF_HASTENED);
        EffectEventCheck(target, EF_SLOWED);
        EffectEventCheck(target, EF_RANDOM_SECOND_ATTACKS);
        break;
    case EVENT_ROUND_END:
        EffectEventCheck(target, EF_CHARMED);
        EffectEventCheck(target, EF_CARRIES_SPIRITUAL_HAMMER);
        break;
    case EVENT_DAMAGE_NOT_SAVED:
        EffectEventCheck(target, EF_FIRE_SHIELD_HOT_FLAMES);
        EffectEventCheck(target, EF_FIRE_SHIELD_COLD_FLAMES);
        break;
    case EVENT_NO_SPELL:
        EffectEventCheck(target, EF_CONFUSED);
        break;
    case EVENT_COMBAT_START:
        EffectEventCheck(target, EF_TERRIFY_AURA);
        break;
    }
}

/* not hurt by a stinking cloud */
#define CREATURE2_NO_NAUSEA     (CREATURE2_NO_POISON | CREATURE2_NO_DEATH)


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
    PlayerMessage(pl, poisoned, PANEL_MESSAGE_ROW, 0);
    WaitShort();
    AddEffect(pl, EF_POISONED, 0, 0xff, 0);
    KnockOut(pl, STATUS_DEAD, killed);
}

/*
 * CheckCombatantInCloud   [$22822]
 * An active combatant stands in (or enters) a cloud on the combat map:
 * blade barrier (8d8, saving throw when save_allowed), Cloudkill (kills
 * up to 4 hit dice at once, 5 unless he saves against poison at -4, 6
 * unless he makes a saving throw of kind 0; 1d10 above),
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
    ProbeCombatStep(pl, 8, &f.occupant, &f.terrain, &f.cloud);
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
        DamageType = DMG_MAGIC;
        DamageAmount = 0xff;
        TriggerEvent(EVENT_SPELL_REACHES, &pl);
        if (DamageAmount && pl->active &&
            (!(uint8_t)save_allowed || !SavingThrow(pl, SAVE_VS_SPELL, 0))) {
            PlayerMessage(pl, MsgCutByKnives, PANEL_MESSAGE_ROW, 0);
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
            if (!SavingThrow(pl, SAVE_VS_POISON, -4))
                poisoned_to_death(pl, MsgIsPoisoned2, MsgIsKilled2);
            break;
        case 6:
            if (!SavingThrow(pl, 0, 0))
                poisoned_to_death(pl, MsgIsPoisoned3, MsgIsKilled3);
            break;
        default:
            DamageType = DMG_POISON | DMG_MAGIC;
            DamagePlayer(pl, RollDamageDice(1, 10), 0, 0);
            break;
        }
        break;

    case CLOUD_STINKING:
        CastingSpell = SP_STINKING_CLOUD;
        if (pl->undead_type != 0 || FindEffect(pl, EF_HELPLESS, &f.helpless) ||
            (pl->creature_flags2 & CREATURE2_NO_NAUSEA))
            break;
        saved = SavingThrow(pl, 0, 0);
        saved_player = CurrentPlayer;
        if (saved) {
            ApplySpellEffect(pl, EF_NAUSEATED, RollDice(1, 4) + 1, 0xff, 0, 0, saved,
                             MsgStartsToCough);
            f.nausea = NULL;
            if (FindEffect(pl, EF_NAUSEATED, &f.nausea)) {
                CallEffectHandler(EF_NAUSEATED, pl, f.helpless, 0);  /* sic */
                if (pl->turn->spell > 0) {
                    /* a spell being prepared is lost */
                    PlayerMessage(pl, MsgLostASpell2, 12, 1);
                    MarkSpellCast(pl, pl->turn->spell);
                    ResetCombatTurn(pl);
                }
            }
        } else {
            ApplySpellEffect(pl, EF_HELPLESS, RollDice(1, 4) + 1, 0xff, 0, 0, saved,
                             MsgChokesFromNausea);
            if (FindEffect(pl, EF_HELPLESS, &f.helpless))
                CallEffectHandler(EF_HELPLESS, pl, f.helpless, 0);
        }
        CurrentPlayer = saved_player;
        break;

    case CLOUD_1D6:
        DamagePlayer(pl, RollDamageDice(1, 6), 0, 0);
        break;
    }
    AreaSpell = 0;
}
