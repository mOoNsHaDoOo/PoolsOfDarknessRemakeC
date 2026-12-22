/* ai_weapons.c - module m175ee ($175EE-$18334) of the original program.
 *
 * The computer's choices for its combatants: the best weapon (and shield)
 * against the current target, the combat spell to cast; the preparation
 * of a combatant's turn (initiative, attacks, movement); the damage of an
 * attack and the messages that tell how it went.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

/* DATA hunk */
extern int8_t TargetResistsBlunt;                  /* $769A8 target resists blunt/edged weapons
                                                      (EF_RESISTS_BLUNT) */
extern int8_t TargetResistsOther;                  /* $769A9 target resists other weapons
                                                      (EF_RESISTS_OTHER) */
extern uint8_t TargetMinWeaponPlus;       /* $769AA magic bonus a missile weapon needs to hurt the
                                             target */
extern uint8_t TargetMinMeleePlus;                 /* $769AB magic bonus a melee weapon needs to
                                                      hurt the target */
extern struct Effect *FoundEffectBuf;          /* $769AC effect found (FindEffect, not used) */
extern int16_t AiSpellListIndex;           /* $769B0 position in AiSpellCandidates */
extern uint16_t AiSpellCandidates[MEMORIZED_SIZE];    /* $769B2 combat spells, best first, 0 ends */
extern uint8_t AiSpellCandidate;          /* $76ACC spell being considered */

extern __far char MsgBackstabs[];       /* $18280 */
extern __far char MsgSlaysHelpless[];   /* $1828C */
extern __far char MsgAttacks[];         /* $1829B */
extern __far char MsgFromBehind[];      /* $182A3 */
extern __far char EmptyAttackText[];    /* $182B2 "" */
extern __far char MsgOneCruelBlow[];    /* $182B3 */
extern __far char FmtHittingFor[];      /* $182C7 */
extern __far char FmtPoint[];           /* $182D8 */
extern __far char FmtPoints[];          /* $182E2 */
extern __far char FmtOfDamage[];        /* $182ED */
extern __far char FmtAndMisses[];       /* $182F9 */
extern __far char MsgLostASpell[];      /* $18306 */
extern __far char MsgGoesDown[];        /* $18313 */
extern __far char MsgAndIsDying[];      /* $1831D */
extern __far char MsgIsKilled[];        /* $1832A */

#define ITEM_TYPE(it)       (&ItemTypes[(it)->type])

#define INIT_MAX            20

/*
 * AiRateWeapon   [$175ee]
 * Worth of a weapon for the combatant against the current target (set up
 * by AiReadyBestWeapon): dice count x sides (its maximum damage), 8 per
 * point of magic bonus, 2 per point of damage bonus, 2 x rate - 2 for a
 * launcher, 3 when one-handed; halved when the target resists that kind
 * of weapon; 0 when the hands are not enough, the weapon is cursed or its
 * bonus does not hurt the target.  (The Krynn games refuse a weapon only
 * beyond 3 hands, and give no thought to resistances and magic bonuses.)
 */
int8_t AiRateWeapon(struct Player *pl, struct Item *weapon)
{
    struct ItemType type;
    uint8_t score;

    type = *ITEM_TYPE(weapon);
    score = type.dice_sides * type.dice_count;
    if (weapon->bonus > 0)
        score += weapon->bonus * 8;
    if (type.damage_bonus > 0)
        score += type.damage_bonus * 2;
    if (type.weapon_flags & WF_LAUNCHER)
        score += type.rate * 2 - 2;
    if (type.hands <= 1)
        score += 3;
    if (type.hands + pl->hands_used >= 3)
        score = 0;
    if (weapon->cursed)
        score = 0;
    if ((type.damage_kind <= 1 && TargetResistsBlunt) ||
        ((type.damage_kind & 0x80) && TargetResistsOther))
        score /= 2;
    if ((type.weapon_flags & WF_LAUNCHER) || (type.weapon_flags & WF_THROWN)) {
        if (weapon->bonus < (int16_t)TargetMinWeaponPlus)
            score = 0;
    } else {
        if (weapon->bonus < (int16_t)TargetMinMeleePlus)
            score = 0;
    }
    return (int8_t)score;
}

/*
 * AiReadyBestWeapon   [$17710]
 * Readies the best weapon of the combatant against the target (NULL: any
 * target), a missile weapon when it is better and has ammunition (and no
 * enemy is next to it, unless it can also strike in melee), and the best
 * shield when a hand is free.  Cursed items stay where they are.
 */
void AiReadyBestWeapon(struct Player *pl, struct Player *target)
{
    struct Item *it;
    struct Item *best_missile = NULL, *best_melee = NULL, *best_shield = NULL;
    struct Item *ammo, *weapon;
    uint8_t missile_score, melee_score, shield_score, score, type;
    uint8_t flags, thrown_melee, has_ammo, changed, swap;

    /* what the target is protected by */
    TargetMinMeleePlus = 0;
    if (target != NULL) {
        if (FindEffect(target, EF_NEEDS_PLUS2, &FoundEffectBuf))
            TargetMinMeleePlus = 2;
        if (FindEffect(target, EF_NEEDS_PLUS3, &FoundEffectBuf))
            TargetMinMeleePlus = 3;
        /* the half damage effects count as "hurt only by +1" */
        if (FindEffect(target, EF_HALF_DAMAGE_BELOW_PLUS3, &FoundEffectBuf) ||
            FindEffect(target, EF_HALF_DAMAGE_BELOW_PLUS4, &FoundEffectBuf) ||
            FindEffect(target, EF_NEEDS_PLUS1, &FoundEffectBuf))
            TargetMinMeleePlus = 1;
        TargetMinWeaponPlus = TargetMinMeleePlus;
        if (TargetMinWeaponPlus == 0 &&
            FindEffect(target, EF_PROTECTED_FROM_NORMAL_MISSILES, &FoundEffectBuf))
            TargetMinWeaponPlus = 1;
        TargetResistsBlunt = FindEffect(target, EF_RESISTS_BLUNT, &FoundEffectBuf);
        TargetResistsOther = FindEffect(target, EF_RESISTS_OTHER, &FoundEffectBuf);
    } else {
        TargetMinWeaponPlus = 0;
        TargetResistsOther = 0;
        TargetResistsBlunt = 0;
    }

    /* free the hands for the rating */
    if (pl->readied[RD_WEAPON] != NULL)
        pl->hands_used -= ITEM_TYPE(pl->readied[RD_WEAPON])->hands;
    if (pl->readied[RD_SHIELD] != NULL)
        pl->hands_used -= ITEM_TYPE(pl->readied[RD_SHIELD])->hands;

    /* bare hands rate as the base damage */
    missile_score = 1;
    melee_score = pl->damage_sides_base[0] * pl->damage_dice_base[0];
    if (pl->damage_bonus_base[0] > 0)
        melee_score += pl->damage_bonus_base[0] * 2;
    shield_score = 0;

    for (it = pl->items; it != NULL; it = it->next) {
        type = it->type;
        if (ItemTypes[type].slot == RD_WEAPON &&
            (ItemTypes[type].class_mask & pl->weapon_mask)) {
            score = AiRateWeapon(pl, it);
            if ((ItemTypes[type].weapon_flags & WF_LAUNCHER) ||
                (ItemTypes[type].weapon_flags & WF_THROWN)) {
                if (score > missile_score) {
                    best_missile = it;
                    missile_score = score;
                }
            }
            if (!(ItemTypes[type].weapon_flags & WF_LAUNCHER) && score > melee_score) {
                best_melee = it;
                melee_score = score;
            }
        }
        if (ItemTypes[type].slot == RD_SHIELD &&
            (ItemTypes[type].class_mask & pl->weapon_mask)) {
            score = (it->bonus < 0) ? 0 : it->bonus + 1;
            if (score > shield_score) {
                best_shield = it;
                shield_score = score;
            }
        }
    }

    /* a thrown weapon that also strikes in melee is fine next to enemies */
    if (best_missile != NULL && ITEM_TYPE(best_missile)->range > 1 &&
        (ITEM_TYPE(best_missile)->weapon_flags & (WF_THROWN | WF_STRENGTH)) ==
            (WF_THROWN | WF_STRENGTH))
        thrown_melee = 1;
    else
        thrown_melee = 0;

    has_ammo = 0;
    ammo = NULL;
    flags = 0;
    if (best_missile != NULL) {
        flags = ITEM_TYPE(best_missile)->weapon_flags;
        if (flags & WF_THROWN)
            ammo = best_missile;
        if (flags & WF_LAUNCHER) {
            if (flags & WF_USES_ARROWS)
                ammo = pl->readied[RD_ARROWS];
            if (flags & WF_USES_BOLTS)
                ammo = pl->readied[RD_BOLTS];
        }
    }
    if (ammo != NULL || flags == WF_NO_AMMO)
        has_ammo = 1;

    if (best_missile != NULL && melee_score / 2 < missile_score && has_ammo &&
        (thrown_melee || !CombatantsNear(pl, 1, 0)))
        weapon = best_missile;
    else
        weapon = best_melee;

    /* the weapon hand */
    changed = 0;
    swap = 1;
    if (pl->readied[RD_WEAPON] != NULL &&
        (pl->readied[RD_WEAPON] == weapon || pl->readied[RD_WEAPON]->cursed))
        swap = 0;
    if (swap) {
        if (pl->readied[RD_WEAPON] != NULL)
            ToggleReadyItem(pl->readied[RD_WEAPON]);
        RecalcStats(pl);
        if (pl->readied[RD_SHIELD] != NULL && !pl->readied[RD_SHIELD]->cursed)
            pl->hands_used -= ITEM_TYPE(pl->readied[RD_SHIELD])->hands;
        if (weapon != NULL)
            ToggleReadyItem(weapon);
        changed = 1;
    }
    RecalcStats(pl);
    ComputeAttacksThisRound(pl);

    /* the other hand */
    swap = 1;
    if (pl->readied[RD_SHIELD] != NULL &&
        (pl->readied[RD_SHIELD] == best_shield || pl->readied[RD_SHIELD]->cursed))
        swap = 0;
    if (pl->hands_used > 2) {
        /* too many hands: drop the shield, or the weapon when it cannot */
        if (pl->readied[RD_SHIELD] == NULL || pl->readied[RD_SHIELD]->cursed)
            ToggleReadyItem(weapon);
        else
            ToggleReadyItem(pl->readied[RD_SHIELD]);
        changed = 1;
    } else if (pl->hands_used < 2 && swap) {
        if (pl->readied[RD_SHIELD] != NULL)
            ToggleReadyItem(pl->readied[RD_SHIELD]);
        RecalcStats(pl);
        if (best_shield != NULL)
            ToggleReadyItem(best_shield);
        changed = 1;
    }
    RecalcStats(pl);
    if (changed)
        ShowCombatantPanel(pl);
}

/*
 * AiNextSpellCandidate   [$17ba6]
 * Moves AiSpellCandidate to the next different spell of the sorted list
 * (0 at the end of the list).
 */
void AiNextSpellCandidate(void)
{
    uint8_t found = 0;

    do {
        if (AiSpellCandidates[AiSpellListIndex] == 0) {
            found = 1;
            AiSpellCandidate = 0;
        } else if (AiSpellCandidates[AiSpellListIndex] != AiSpellCandidate) {
            AiSpellCandidate = (uint8_t)AiSpellCandidates[AiSpellListIndex];
            found = 1;
        } else {
            AiSpellListIndex++;
        }
    } while (!found);
}

/*
 * AiSortCombatSpells   [$17c04]
 * Fills list (zeroed, 0 ends it) with the memorized spells that can be
 * cast in combat, sorted by SpellInfo.ai_preference, highest first (insertion:
 * the spells from the insertion point on move one place down).
 */
void AiSortCombatSpells(uint16_t *list, struct Player *pl)
{
    uint8_t slot, spell, moved, i, placed;

    for (slot = 0; slot < MEMORIZED_SIZE; slot++) {
        spell = pl->memorized[slot];
        if (spell == 0 || spell >= SPELL_SELECTED || !SpellTable[spell].combat_usable)
            continue;
        placed = 0;
        i = 0;
        do {
            if (list[i] == 0) {
                list[i] = spell;
                placed = 1;
            } else if (SpellTable[(int16_t)list[i]].ai_preference >
                       SpellTable[spell].ai_preference) {
                i++;
            } else {
                do {
                    moved = (uint8_t)list[i];
                    list[i] = spell;
                    spell = moved;
                    i++;
                } while (spell != 0 && i < MEMORIZED_SIZE);
                placed = 1;
            }
        } while (!placed);
    }
}

/*
 * AiChooseSpell   [$17cc8]
 * The best combat spell the combatant has memorized that is worth casting
 * on some target now (AiSpellTargetScore > 0); 0 if none.
 */
int8_t AiChooseSpell(struct Player *pl)
{
    uint8_t worth;

    ClearMem(AiSpellCandidates, sizeof(AiSpellCandidates));
    AiSortCombatSpells(AiSpellCandidates, pl);
    worth = 0;
    AiSpellCandidate = 0;
    AiSpellListIndex = 0;
    do {
        AiNextSpellCandidate();
        if (AiSpellCandidate != 0)
            worth = AiSpellTargetScore(pl, AiSpellCandidate) > 0;
    } while (!worth && AiSpellCandidate != 0);
    return (int8_t)AiSpellCandidate;
}

/*
 * AiUnusedHook   [$17d34]
 * Empty; nothing calls it.
 */
void AiUnusedHook(void)
{
}

/*
 * PrepareCombatTurn   [$17d36]
 * Start of a combatant's round: can it cast spells (it has some memorized
 * and is not inside a cloud) and use items (not inside a cloud), its
 * attacks, its initiative (d6 + dexterity bonus, -6 when its side is
 * surprised; 0 = no turn) and its movement.
 * The sweep attacks (CombatTurn.sweep_attacks) are never set (sic): the
 * Krynn games set them here, but Death Knights of Krynn and Pools of
 * Darkness lost that line, so CombatSweep never sweeps.
 */
void PrepareCombatTurn(struct Player *pl)
{
    uint8_t occupant;           /* ProbeCombatStep outputs; occupant not used */
    uint8_t cloud;              /* the square holds a cloud */
    uint8_t i;
    int16_t roll;
#ifdef POD_FIX_BUGS
    uint8_t sweeps, level;
#endif

    pl->turn->spell = 0;
    ProbeCombatStep(pl, DIR_NONE, &occupant, &occupant, &cloud);
    pl->turn->can_cast = 0;
    for (i = 0; i < MEMORIZED_SIZE; i++) {
        if (pl->memorized[i] != 0 && pl->memorized[i] < SPELL_SELECTED)
            pl->turn->can_cast = 1;
    }
    pl->turn->can_cast = (pl->turn->can_cast && !cloud) ? 1 : 0;
    pl->turn->can_use_items = !cloud;
    pl->turn->has_attacked = 0;
    pl->turn->attack_index = 2;
    ComputeAttacksThisRound(pl);
    RoundAttacks = pl->attacks_base[1];
    RoundAttacksExtra = 0;
    TriggerEvent(EVENT_ROUND_ATTACKS, &pl);
    pl->attacks[1] = HalfRound(RoundAttacks);
#ifdef POD_FIX_BUGS
    /* fix: as in Champions of Krynn, a person (not a monster) sweeps as
     * many weak creatures as his level in the best warrior class (knight,
     * fighter, paladin, ranger); everybody else 1, which never sweeps */
    sweeps = 1;
    if (pl->race < RACE_MONSTER) {
        for (i = CL_KNIGHT; i <= CL_RANGER; i++) {
            level = (uint8_t)ClassLevel(pl, i);
            if (level > sweeps)
                sweeps = level;
        }
    }
    pl->turn->sweep_attacks = sweeps;
#endif

    if (pl->active) {
        roll = RollDice(1, 6);
        pl->turn->initiative = roll + DexterityMissileBonus(pl);
        if (pl->turn->initiative < 1)
            pl->turn->initiative = 1;
        if ((int8_t)GameVars->surprised_sides & ((int8_t)pl->combat_side + 1))
            pl->turn->initiative -= 6;
        if (pl->turn->initiative < 0 || pl->turn->initiative > INIT_MAX)
            pl->turn->initiative = 0;
    } else {
        pl->turn->initiative = 0;
    }
    pl->turn->movement_left = ComputeMovement(pl);
}

/*
 * AttackDamage   [$17f1c]
 * Rolls the damage of the attacker's attack number `attack' (1 or 2) into
 * DamageAmount (the effects can change it through the events); a backstab
 * multiplies it by 2 + (thief level - 1) / 4, at most 5 (the AD&D table;
 * the Krynn games have no limit).
 */
void AttackDamage(struct Player *attacker, struct Player *defender, int16_t attack)
{
    int16_t index = (uint8_t)attack - 1;   /* attack 0 reads the bytes before the arrays, as the
                                              original */
    uint8_t multiplier;

    DamageAmount = RollDamageDice(attacker->damage_dice[index], attacker->damage_sides[index]) +
                   attacker->damage_bonus[index];
    if (DamageAmount < 0)
        DamageAmount = 0;
    TriggerEvent(EVENT_DAMAGE_ROLLED, &attacker);
    TriggerEvent(EVENT_DAMAGE_RECEIVED, &defender);
    if (IsBackstab(attacker, defender)) {
        multiplier = ((int16_t)(uint8_t)ClassLevel(attacker, CL_THIEF) - 1) / 4 + 2;
        if (multiplier > 5)
            multiplier = 5;
        DamageAmount = multiplier * DamageAmount;
    }
    DamageType = 0;
}

/*
 * DealDamage   [$17fdc]
 * Messages of an attack: who attacks whom, how (kind: ATTACK_*), the hit
 * and its damage (shown_damage) or the miss; applies `damage' to the
 * defender (UpdateDyingStatus), which also loses the spell it was
 * preparing; then the message that it falls, is dying or is killed.
 * The Krynn games also give a defender that goes down the knock-out
 * event (EVENT_KNOCKED_OUT) after DropEffects; here it is missing, without
 * effect since no effect of Pools of Darkness reacts to that event.
 */
void DealDamage(struct Player *attacker, struct Player *defender, int16_t kind, int16_t damage,
                int16_t shown_damage, int16_t hit)
{
    char text[82];
    uint8_t row;
    char *number;

    switch ((uint8_t)kind) {
    case ATTACK_BACKSTAB: strcpy(text, MsgBackstabs);     break;
    case ATTACK_HELPLESS: strcpy(text, MsgSlaysHelpless); break;
    default:              strcpy(text, MsgAttacks);       break;
    }
    PlayerMessage(attacker, text, PANEL_MESSAGE_ROW, 0);
    row = 12;
    PrintPlayerName(defender, PANEL_LEFT, row, 0);
    row++;

    if ((uint8_t)kind == ATTACK_FROM_BEHIND)
        strcpy(text, MsgFromBehind);
    else
        strcpy(text, EmptyAttackText);
    if ((uint8_t)hit) {
        if ((uint8_t)kind == ATTACK_HELPLESS) {
            strcpy(text, MsgOneCruelBlow);
        } else {
            number = ByteToText(shown_damage);
            strcpy(text, FormatText(FmtHittingFor, text, number));
            if (shown_damage == 1)
                strcpy(text, FormatText(FmtPoint, text));
            else
                strcpy(text, FormatText(FmtPoints, text));
            strcpy(text, FormatText(FmtOfDamage, text));
        }
        UpdateDyingStatus(defender, damage);
    } else {
        strcpy(text, FormatText(FmtAndMisses, text));
    }
    if (defender->status != STATUS_GONE)
        PrintTextBox(PANEL_LEFT, row, BOX_RIGHT, row + 3, COLOUR_NORMAL, 0, 1, text);

    row = TextRow + 1;
    if (damage != 0) {
        defender->turn->can_cast = 0;
        if (defender->turn->spell != 0) {
            WaitShort();
            PlayerMessage(defender, MsgLostASpell, 12, 1);
            MarkSpellCast(defender, defender->turn->spell);
            ResetCombatTurn(defender);
        } else {
            WaitShort();
        }
    } else {
        WaitShort();
    }

    if (!defender->active) {
        PlayerMessage(defender, MsgGoesDown, row, 0);
        if (!(defender->creature_flags2 & CREATURE2_NO_DEATH)) {
            row += 2;
            if (defender->status == STATUS_DYING)
                PrintAt(PANEL_LEFT, row, COLOUR_NORMAL, 0, MsgAndIsDying);
            else if (defender->status == STATUS_DEAD || defender->status == STATUS_GONE ||
                     defender->status == STATUS_PETRIFIED)
                PlayerMessage(defender, MsgIsKilled, row, 0);
            row += 2;
        }
        DropEffects(defender);
        if (!defender->active && defender->status != STATUS_REMOVED)
            CombatantFalls(defender);
        else
            WaitShort();
    }
    ClearMessageArea();
}
