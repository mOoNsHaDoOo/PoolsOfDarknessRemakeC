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
extern struct ItemType *ItemTypes;      /* $76968 */
extern int8_t TargetResistsBlunt;                  /* $769A8 target resists blunt/edged weapons (effect $42) */
extern int8_t TargetResistsOther;                  /* $769A9 target resists other weapons (effect $43) */
extern uint8_t TargetMinWeaponPlus;       /* $769AA magic bonus a missile weapon needs to hurt the target */
extern uint8_t TargetMinMeleePlus;                 /* $769AB magic bonus a melee weapon needs to hurt the target */
extern uint8_t FoundEffectBuf[4];              /* $769AC effect found (FindEffect, not used) */
extern int16_t AiSpellListIndex;           /* $769B0 position in AiSpellCandidates */
extern uint16_t AiSpellCandidates[141];    /* $769B2 combat spells, best first, 0 ends */
extern uint8_t AiSpellCandidate;          /* $76ACC spell being considered */
extern uint8_t RoundAttacks;                 /* $76ACD attacks of the round (the effects may change it) */
extern uint8_t RoundAttacksExtra;                 /* $76ACE cleared with it */
extern int16_t DamageAmount;               /* $76AD0 damage of the attack */
extern int16_t DamageType;                 /* $76AD2 kind of damage (0 weapon) */
extern int8_t TextRow;                    /* $76AD4 row of the last message line */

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

/* ItemType.slot */
#define SLOT_WEAPON         0
#define SLOT_SHIELD         1

/* ItemType.weapon_flags */
#define WF_NEEDS_ARROWS     0x01        /* with WF_LAUNCHER: shoots arrows (readied[11]) */
#define WF_LAUNCHER         0x08        /* bow or sling: needs ammunition */
#define WF_THROWN           0x10        /* thrown weapon: is its own ammunition */
#define WF_MELEE_TOO        0x04        /* with WF_THROWN: also strikes in melee */
#define WF_NEEDS_BOLTS      0x80        /* with WF_LAUNCHER: shoots bolts (readied[12]) */
#define WF_NO_AMMO_NEEDED   0x0a        /* flags of a launcher that needs no ammunition */

#define SLOT_ARROWS         11          /* Player.readied[] */
#define SLOT_BOLTS          12

/* effects (EffectNames entries without a name) */
#define EFX_NEEDS_PLUS2     0x7d        /* hit only by weapons +2 */
#define EFX_NEEDS_PLUS3     0x3c        /* hit only by weapons +3 */
#define EFX_NEEDS_PLUS1_A   0x50        /* hit only by magic weapons */
#define EFX_NEEDS_PLUS1_B   0x51
#define EFX_NEEDS_PLUS1_C   0x67
#define EFX_RESISTS_BLUNT   0x42        /* half damage from damage kinds 0 and 1 */
#define EFX_RESISTS_OTHER   0x43        /* half damage from damage kinds with bit 7 */

#define MEMORIZED_SIZE      0x8d        /* entries of Player.memorized */
#define SPELL_SELECTED      0x80        /* selected, not memorized yet */

#define STATUS_GONE         8
#define STATUS_REMOVED      10          /* taken out of the combat */
#define CF2_NO_DEATH_TEXT   0x08        /* Player.creature_flags2: no "dying"/"killed" line */

#define EVENT_ATTACKER      4           /* TriggerEvent: damage rolled by the attacker */
#define EVENT_DEFENDER      5           /* ... and taken by the defender */
#define EVENT_ROUND_ATTACKS 0x12        /* attacks of the round computed */

#define DIR_NONE            8           /* ProbeCombatStep: look at the square itself */
#define INIT_MAX            20

/*
 * AiRateWeapon   [$175ee]
 * Worth of a weapon for the combatant against the current target (set up
 * by AiReadyBestWeapon): average of its damage dice, magic bonus, rate of
 * fire of a missile weapon, one-handed bonus; 0 when the hands are not
 * enough, the weapon is cursed or its bonus does not hurt the target.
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
    if ((type.damage_kind <= 1 && TargetResistsBlunt) || ((type.damage_kind & 0x80) && TargetResistsOther))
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
        if (FindEffect(target, EFX_NEEDS_PLUS2, FoundEffectBuf))
            TargetMinMeleePlus = 2;
        if (FindEffect(target, EFX_NEEDS_PLUS3, FoundEffectBuf))
            TargetMinMeleePlus = 3;
        if (FindEffect(target, EFX_NEEDS_PLUS1_A, FoundEffectBuf) ||
            FindEffect(target, EFX_NEEDS_PLUS1_B, FoundEffectBuf) ||
            FindEffect(target, EFX_NEEDS_PLUS1_C, FoundEffectBuf))
            TargetMinMeleePlus = 1;
        TargetMinWeaponPlus = TargetMinMeleePlus;
        if (TargetMinWeaponPlus == 0 &&
            FindEffect(target, EF_PROTECTED_FROM_NORMAL_MISSILES, FoundEffectBuf))
            TargetMinWeaponPlus = 1;
        TargetResistsBlunt = FindEffect(target, EFX_RESISTS_BLUNT, FoundEffectBuf);
        TargetResistsOther = FindEffect(target, EFX_RESISTS_OTHER, FoundEffectBuf);
    } else {
        TargetMinWeaponPlus = 0;
        TargetResistsOther = 0;
        TargetResistsBlunt = 0;
    }

    /* free the hands for the rating */
    if (pl->readied[0] != NULL)
        pl->hands_used -= ITEM_TYPE(pl->readied[0])->hands;
    if (pl->readied[1] != NULL)
        pl->hands_used -= ITEM_TYPE(pl->readied[1])->hands;

    /* bare hands rate as the base damage */
    missile_score = 1;
    melee_score = pl->damage_sides_base[0] * pl->damage_dice_base[0];
    if (pl->damage_bonus_base[0] > 0)
        melee_score += pl->damage_bonus_base[0] * 2;
    shield_score = 0;

    for (it = pl->items; it != NULL; it = it->next) {
        type = it->type;
        if (ItemTypes[type].slot == SLOT_WEAPON &&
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
        if (ItemTypes[type].slot == SLOT_SHIELD &&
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
        (ITEM_TYPE(best_missile)->weapon_flags & (WF_THROWN | WF_MELEE_TOO)) ==
            (WF_THROWN | WF_MELEE_TOO))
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
            if (flags & WF_NEEDS_ARROWS)
                ammo = pl->readied[SLOT_ARROWS];
            if (flags & WF_NEEDS_BOLTS)
                ammo = pl->readied[SLOT_BOLTS];
        }
    }
    if (ammo != NULL || flags == WF_NO_AMMO_NEEDED)
        has_ammo = 1;

    if (best_missile != NULL && melee_score / 2 < missile_score && has_ammo &&
        (thrown_melee || !CombatantsNear(pl, 1, 0)))
        weapon = best_missile;
    else
        weapon = best_melee;

    /* the weapon hand */
    changed = 0;
    swap = 1;
    if (pl->readied[0] != NULL && (pl->readied[0] == weapon || pl->readied[0]->cursed))
        swap = 0;
    if (swap) {
        if (pl->readied[0] != NULL)
            ToggleReadyItem((struct Player *)pl->readied[0]);
        RecalcStats(pl);
        if (pl->readied[1] != NULL && !pl->readied[1]->cursed)
            pl->hands_used -= ITEM_TYPE(pl->readied[1])->hands;
        if (weapon != NULL)
            ToggleReadyItem((struct Player *)weapon);
        changed = 1;
    }
    RecalcStats(pl);
    ComputeAttacksThisRound(pl);

    /* the other hand */
    swap = 1;
    if (pl->readied[1] != NULL && (pl->readied[1] == best_shield || pl->readied[1]->cursed))
        swap = 0;
    if (pl->hands_used > 2) {
        /* too many hands: drop the shield, or the weapon when it cannot */
        if (pl->readied[1] == NULL || pl->readied[1]->cursed)
            ToggleReadyItem((struct Player *)weapon);
        else
            ToggleReadyItem((struct Player *)pl->readied[1]);
        changed = 1;
    } else if (pl->hands_used < 2 && swap) {
        if (pl->readied[1] != NULL)
            ToggleReadyItem((struct Player *)pl->readied[1]);
        RecalcStats(pl);
        if (best_shield != NULL)
            ToggleReadyItem((struct Player *)best_shield);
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
 * cast in combat, sorted by SpellInfo.ai_level, highest first (insertion:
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
            } else if (SpellTable[(int16_t)list[i]].ai_level > SpellTable[spell].ai_level) {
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

    ClearMem((int32_t)AiSpellCandidates, sizeof(AiSpellCandidates));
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
 * Start of a combatant's round: can it cast spells (it has some memorized)
 * and use items (not inside a cloud), its attacks, its initiative (d6 +
 * dexterity bonus, -6 when its side is surprised; 0 = no turn) and its
 * movement.
 */
void PrepareCombatTurn(struct Player *pl)
{
    uint8_t occupant;           /* ProbeCombatStep outputs; occupant not used */
    uint8_t cloud;              /* the square holds a cloud */
    uint8_t i;
    int16_t roll;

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
    TriggerEvent(EVENT_ROUND_ATTACKS, (uint8_t *)&pl);
    pl->attacks[1] = HalfRound(RoundAttacks);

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
 * DamageAmount (scripts can change it through the events); a backstab
 * multiplies it by 2 + (thief level - 1) / 4, at most 5.
 */
void AttackDamage(struct Player *attacker, struct Player *defender, int16_t attack)
{
    int16_t a = (uint8_t)attack - 1;   /* attack 0 reads the bytes before the arrays, as the original */
    uint8_t multiplier;

    DamageAmount = RollDamageDice(attacker->damage_dice[a], attacker->damage_sides[a]) +
                   attacker->damage_bonus[a];
    if (DamageAmount < 0)
        DamageAmount = 0;
    TriggerEvent(EVENT_ATTACKER, (uint8_t *)&attacker);
    TriggerEvent(EVENT_DEFENDER, (uint8_t *)&defender);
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
 * preparing; then "goes down", dying or killed.
 */
void DealDamage(struct Player *attacker, struct Player *defender, int16_t kind, int16_t damage,
                int16_t shown_damage, int16_t hit)
{
    char text[82];
    uint8_t row;
    int32_t number;

    switch ((uint8_t)kind) {
    case ATTACK_BACKSTAB: strcpy(text, MsgBackstabs);     break;
    case ATTACK_HELPLESS: strcpy(text, MsgSlaysHelpless); break;
    default:              strcpy(text, MsgAttacks);       break;
    }
    PlayerMessage(attacker, (uint8_t *)text, 10, 0);
    row = 12;
    PrintPlayerName(defender, 0x17, row, 0);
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
            strcpy(text, (char *)FormatText((int32_t)FmtHittingFor, text, number));
            if (shown_damage == 1)
                strcpy(text, (char *)FormatText((int32_t)FmtPoint, text));
            else
                strcpy(text, (char *)FormatText((int32_t)FmtPoints, text));
            strcpy(text, (char *)FormatText((int32_t)FmtOfDamage, text));
        }
        UpdateDyingStatus(defender, damage);
    } else {
        strcpy(text, (char *)FormatText((int32_t)FmtAndMisses, text));
    }
    if (defender->status != STATUS_GONE)
        PrintTextBox(0x17, row, 0x26, row + 3, 10, 0, 1, (uint8_t *)text);

    row = TextRow + 1;
    if (damage != 0) {
        defender->turn->can_cast = 0;
        if (defender->turn->spell != 0) {
            WaitShort();
            PlayerMessage(defender, (uint8_t *)MsgLostASpell, 12, 1);
            MarkSpellCast(defender, defender->turn->spell);
            ResetCombatTurn(defender);
        } else {
            WaitShort();
        }
    } else {
        WaitShort();
    }

    if (!defender->active) {
        PlayerMessage(defender, (uint8_t *)MsgGoesDown, row, 0);
        if (!(defender->creature_flags2 & CF2_NO_DEATH_TEXT)) {
            row += 2;
            if (defender->status == STATUS_DYING)
                PrintAt(0x17, row, 10, 0, (int32_t)MsgAndIsDying);
            else if (defender->status == STATUS_DEAD || defender->status == STATUS_GONE ||
                     defender->status == STATUS_PETRIFIED)
                PlayerMessage(defender, (uint8_t *)MsgIsKilled, row, 0);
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
