/* combat_outcome.c - module m3db3a ($3DB3A-$3E44C) of the original program.
 *
 * The big picture of an event, and the end of a combat: who won, the
 * party members that fled, fell or were lost, the monsters' money and
 * items collected as treasure (identical items stacked), the experience
 * shared out, and the screen with the result.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t  PartySurvived;          /* $77A0B */
extern uint8_t  CombatEndEffects[15];   /* effects that end with the combat */
extern uint8_t  MembersDown;            /* members that did not stand to the end */
extern char  *MsgPartyFled;             /* message: the party ran away from the combat */
extern char  *MsgLostTheFight;          /* message: the party was defeated */
extern char  *MsgFoundTreasure;         /* message: there is treasure after the combat */
extern char  *MsgNoTreasure;            /* message: there is no treasure after the combat */
extern char  *MsgEachReceives;          /* start of the experience share (ends with a space) */
extern char  *MsgExperiencePts;         /* end of the experience share */
extern __far char MsgPartyHasWon[];     /* $3E430 */
extern __far char FmtResultLong[];      /* $3E443 "%l" */
extern __far char FmtExperience[];      /* $3E446 "%s%ld" */

#define ABILITY(pl, ab)   ((pl)->ability[ab].current)

/* the combatants of the party come first in the list; the first one
 * beyond the party ends the loops over the members */
#define IN_PARTY(pl)      ((pl)->turn->not_party != 1)

/*
 * ShowBigPic   [$3db3a]
 * Draws the big picture (loading it again if it was freed).
 */
void ShowBigPic(void)
{
    if ((int8_t)BigPicId == (int8_t)NO_PICTURE)
        LoadBigPic((uint8_t)LastBigPicId);
    DrawPictureFrame();
    DrawPictureFrameAtCell(1, 1, 1, BigPicture);
    SetCurrentPicture(BigPicture);
}

/*
 * FreeBigPic   [$3db74]
 * Frees the big picture and marks none loaded (BigPicId).
 */
void FreeBigPic(void)
{
    FreePicture(&BigPicture);
    BigPicId = (uint8_t)NO_PICTURE;
}

/*
 * CombatOutcomeStub   [$3db86]
 * An empty function; nothing calls it.
 */
void CombatOutcomeStub(void)
{
}

/* two treasure items are the same kind of thing (the original compares
 * the charges and spells of the other item with themselves, sic, so only
 * "at most one charge" counts) */
static int8_t same_item(struct Item *other, struct Item *item)
{
    return (int8_t)(other->name_word[0] == item->name_word[0] &&
           other->name_word[1] == item->name_word[1] &&
           other->name_word[2] == item->name_word[2] &&
           other->type == item->type &&
           other->bonus == item->bonus &&
           other->save_bonus == item->save_bonus &&
           other->cursed == item->cursed &&
           other->weight == item->weight &&
#ifdef POD_FIX_BUGS
           /* fix: compare the charges, spell and effect of both items */
           other->spell_slot[1] == item->spell_slot[1] && other->spell_slot[1] < 2 &&
           other->spell_slot[2] == item->spell_slot[2] &&
           other->spell_slot[3] == item->spell_slot[3]);
#else
           other->spell_slot[1] < 2);
#endif
}

/*
 * StackTreasureItem   [$3db88]
 * Merges the identical items of the treasure into item, up to 255
 * pieces; what does not fit stays in the other item, which becomes the
 * one collecting the next ones.
 */
void StackTreasureItem(struct Item *item)
{
    struct Item *other, *next, *prev;
    uint8_t count = item->quantity;

    for (other = TreasureItems; other != NULL; other = next) {
        next = other->next;
        if (other == item || other->quantity == 0 || !same_item(other, item))
            continue;
        if ((uint16_t)count + other->quantity <= 255) {
            count += other->quantity;
            /* unlink and free the other item */
            prev = TreasureItems;
            if (other == TreasureItems) {
                TreasureItems = other->next;
            } else {
                while (prev != NULL && prev->next != other)
                    prev = prev->next;
            }
            prev->next = other->next;
            FreeItem(&other);
        } else {
            item->quantity = 255;
            other->quantity -= 255 - count;
            count = other->quantity;
            item = other;
        }
    }
    item->quantity = count;
}

/*
 * CollectMonsterLoot   [$3dd32]
 * The defeated monsters' coins go to the pool and their items to the
 * treasure; *experience receives what each member that stood to the end
 * earns: the monsters' experience plus the value of the coins and of the
 * magic items found (400 per plus), shared out.  Only the combatants
 * beyond the party members (not_party) give experience and items: the
 * Krynn games also take those of a party member fallen on the monsters'
 * side, and add an experience per hit die; and here a party that is all
 * down does not divide by 0.
 */
void CollectMonsterLoot(int32_t *experience)
{
    struct Player *pl;
    struct Item *it, *old_treasure;
    int32_t total = 0;
    uint8_t items_taken = 0;      /* counted, never used */
    int8_t type;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        it = pl->items;
        if (pl->combat_side != SIDE_MONSTERS || pl->status == STATUS_OKAY ||
            pl->status == STATUS_RUNNING || pl->status == STATUS_WAITING)
            continue;
        MonstersFought = 1;
        if (pl->turn->not_party != 1)
            continue;
        for (type = 0; type < COIN_KINDS; type++)
            PooledMoney[type] += PLAYER_COINS(pl)[type];
        total += pl->monster_xp;
        /* nothing either from a monster whose first item is a vorpal sword */
        if (GameVars->no_monster_loot == 1 || it == NULL || it->type == IT_LONG_SWORD_VORPAL)
            continue;
        /* the monster's items go in front of the treasure */
        old_treasure = TreasureItems;
        TreasureItems = it;
        for (;;) {
            items_taken++;
            it->readied = 0;
            if (it->next == NULL)
                break;
            if (TreasureItems->quantity > 0 && it->ident_flags != 0)
                StackTreasureItem(TreasureItems);
            it = it->next;
        }
        it->next = old_treasure;
        pl->items = NULL;
    }

    total += PooledMoney[COIN_PLATINUM] * 2;
    total += PooledMoney[COIN_GEMS] * 250;
    total += PooledMoney[COIN_JEWELRY] * 2200;
    for (it = TreasureItems; it != NULL && it != LastThrownItem; it = it->next) {
        if (it->bonus > 0)
            total += (int16_t)(it->bonus * 400);
    }
    if (MembersDown >= GameVars->party_count)
        MembersDown--;
    *experience = total / (int16_t)(GameVars->party_count - MembersDown);
}

/*
 * AwardExperience   [$3dea2]
 * Gives the experience to every active member: +10% for a high prime
 * requisite, half or a third for the combinations of two or three
 * classes.  Then checks who can train.  The cleric's wisdom from 15 is
 * already in the Krynn games.
 */
void AwardExperience(int32_t experience)
{
    struct Player *pl;
    int32_t xp;

    if (GameVars->no_combat_xp)
        return;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (!pl->active || pl->status == STATUS_ANIMATED)
            continue;
        xp = experience;
        switch ((int8_t)pl->char_class) {
        case CC_CLERIC:
#ifdef POD_FIX_BUGS
            if (ABILITY(pl, AB_WIS) > 15)               /* fix: 16, as the other classes */
#else
            if (ABILITY(pl, AB_WIS) > 14)               /* sic: 15, not 16 */
#endif
                xp = experience + experience / 10;
            break;
        case CC_FIGHTER:
            if (ABILITY(pl, AB_STR) > 15)
                xp = experience + experience / 10;
            break;
        case CC_PALADIN:
            if (ABILITY(pl, AB_STR) > 15 && ABILITY(pl, AB_WIS) > 15)
                xp = experience + experience / 10;
            break;
        case CC_RANGER:
            if (ABILITY(pl, AB_STR) > 15 && ABILITY(pl, AB_INT) > 15 && ABILITY(pl, AB_WIS) > 15)
                xp = experience + experience / 10;
            break;
        case CC_MAGE:
            if (ABILITY(pl, AB_INT) > 15)
                xp = experience + experience / 10;
            break;
        case CC_THIEF:
            if (ABILITY(pl, AB_DEX) > 15)
                xp = experience + experience / 10;
            break;
        case CC_CLERIC_FIGHTER: case CC_CLERIC_RANGER: case CC_CLERIC_MAGE: case CC_CLERIC_THIEF:
        case CC_FIGHTER_MAGE: case CC_FIGHTER_THIEF: case CC_MAGE_THIEF:
            xp = experience / 2;            /* two classes */
            break;
        case CC_CLERIC_FIGHTER_MAGE: case CC_FIGHTER_MAGE_THIEF:
            xp = experience / 3;            /* three classes */
            break;
        }
        pl->experience += xp;
        pl->can_advance_level = CanAdvanceLevel(pl);
    }
}

/*
 * CheckCombatOutcome   [$3dfea]
 * After a combat: whether the party fled, survived or is lost; the
 * survivors get the loot and the experience and stand up again (the
 * unconscious with hit points left; the dying become unconscious, or
 * after a non-lethal fight are up again with 1 hit point, as are the
 * unconscious at 0); members left behind when the party fled are
 * removed.  In the demo the loot and the experience are collected once
 * for every member still standing (sic: the monsters' coins are added to
 * the pool each time), the members standing become active again and the
 * dying unconscious; nobody is removed.  (Death Knights of Krynn has the
 * same demo loop and the same removal of a lost party; the Krynn games
 * leave the dying ones dying after a lethal fight, and stand them up only
 * with hit points left, which a dying character never has.)
 */
void CheckCombatOutcome(void)
{
    struct Player *pl;
    int8_t someone_up, stop;
    uint8_t i;

    MembersDown = 0;
    PartyGone = 1;
    PartyFled = 0;
    for (pl = PartyList; pl != NULL && IN_PARTY(pl); pl = pl->next) {
        if (pl->status == STATUS_RUNNING)
            PartyFled = 1;
    }
    someone_up = 0;
    for (pl = PartyList; pl != NULL && !someone_up; pl = pl->next) {
        if (pl->active || pl->status == STATUS_UNCONSCIOUS || pl->status == STATUS_RUNNING ||
            pl->status == STATUS_DYING)
            someone_up = 1;
    }
    if (GameVars->combat_nonlethal && someone_up)
        PartyGone = 0;
    PartySurvived = 0;
    pl = PartyList;

    if (DemoMode) {
#ifdef POD_FIX_BUGS
        /* fix: the loot and the experience once, as outside the demo */
        for (; pl != NULL; pl = pl->next) {
            if (pl->active && pl->status == STATUS_OKAY && pl->combat_side != SIDE_MONSTERS)
                PartySurvived = 1;
        }
        if (PartySurvived) {
            CollectMonsterLoot(&CombatExperience);
            AwardExperience(CombatExperience);
        }
#else
        for (; pl != NULL; pl = pl->next) {
            if (pl->active && pl->status == STATUS_OKAY && pl->combat_side != SIDE_MONSTERS) {
                PartySurvived = 1;
                CollectMonsterLoot(&CombatExperience);
                AwardExperience(CombatExperience);
            }
        }
#endif
        for (pl = PartyList; pl != NULL; pl = pl->next) {
            if (pl->status == STATUS_OKAY || pl->status == STATUS_ANIMATED)
                pl->active = 1;
            if (pl->status == STATUS_DYING)
                pl->status = STATUS_UNCONSCIOUS;
        }
        return;
    }

    for (; pl != NULL && IN_PARTY(pl); pl = pl->next) {
        if ((pl->status == STATUS_RUNNING || pl->status == STATUS_ANIMATED ||
             pl->status == STATUS_OKAY) &&
            pl->combat_side == SIDE_PARTY && !(pl->control & CONTROL_NPC))
            PartyGone = 0;
        if (pl->status == STATUS_ANIMATED || pl->status == STATUS_OKAY) {
            PartySurvived = 1;
            PartyFled = 0;
        }
        if (!pl->active || pl->status == STATUS_ANIMATED)
            MembersDown++;
        for (i = 0; i < 15; i++)
            RemoveEffect(pl, CombatEndEffects[i], NULL);
    }
    if (PartySurvived) {
        CollectMonsterLoot(&CombatExperience);
        AwardExperience(CombatExperience);
    }

    pl = PartyList;
    if (!PartyGone) {
        while (pl != NULL && IN_PARTY(pl)) {
            if (!PartyFled) {
                switch ((int8_t)pl->status) {
                case STATUS_RUNNING:
                    pl->status = STATUS_OKAY;
                    pl->active = 1;
                    break;
                case STATUS_UNCONSCIOUS:
                    if (pl->hp > 0) {
                        pl->status = STATUS_OKAY;
                        pl->active = 1;
                    } else if (GameVars->combat_nonlethal) {
                        pl->status = STATUS_OKAY;
                        pl->active = 1;
                        pl->hp = 1;
                    }
                    break;
                case STATUS_DYING:
                    if (GameVars->combat_nonlethal) {
                        pl->status = STATUS_OKAY;
                        pl->active = 1;
                        pl->hp = 1;
                    } else {
                        pl->status = STATUS_UNCONSCIOUS;
                    }
                    break;
                }
                pl = pl->next;
            } else if (pl->status == STATUS_RUNNING) {
                /* fled with the party */
                pl->status = STATUS_OKAY;
                pl->active = 1;
                pl = pl->next;
            } else {
                /* left behind */
                CurrentPlayer = pl;
                pl = pl->next;
                RemoveCurrentMember(0, 1);
            }
        }
    } else {
        /* the whole party is lost (the original reads the next member
         * after removing the current one) */
#ifdef POD_FIX_BUGS
        /* fix: take the next member before removing the current one, as
         * for the members left behind above */
        for (stop = 0; pl != NULL && !stop; ) {
            if (pl->turn->not_party == 1) {
                stop = 1;
            } else {
                CurrentPlayer = pl;
                pl = pl->next;
                RemoveCurrentMember(0, 1);
            }
        }
#else
        for (stop = 0; pl != NULL && !stop; pl = pl->next) {
            if (pl->turn->not_party == 1) {
                stop = 1;
            } else {
                CurrentPlayer = pl;
                RemoveCurrentMember(0, 1);
            }
        }
#endif
        GameVars->party_count = 0;
    }
}

/*
 * ShowCombatResults   [$3e296]
 * The screen after the combat: won, lost or fled (fleeing loses the
 * treasure), the experience of each member and whether there is treasure.
 */
void ShowCombatResults(int32_t experience)
{
    struct Item *it, *next;
    char line[81];
    char number[11];        /* formatted and not used */

    DrawPlainFrame();
    if (MonstersFought) {
        if (PartyFled) {
            PrintAt(1, 3, COLOUR_NORMAL, 0, MsgPartyFled);
            experience = 0;
            for (it = TreasureItems; it != NULL; it = next) {
                next = it->next;
                FreeItem(&it);
            }
            ClearMem(PooledMoney, sizeof(PooledMoney));
        } else if (!PartySurvived && GameVars->combat_nonlethal) {
            PrintAt(1, 3, COLOUR_NORMAL, 0, MsgLostTheFight);
            experience = 0;
        } else {
            PrintAt(1, 3, COLOUR_NORMAL, 0, MsgPartyHasWon);
        }
    }
    FormatTo(number, FmtResultLong, experience);
    strcpy(line, FormatText(FmtExperience, MsgEachReceives, experience));
    if (!GameVars->no_combat_xp) {
        PrintAt(1, 5, COLOUR_NORMAL, 0, line);
        PrintAt(1, 7, COLOUR_NORMAL, 0, MsgExperiencePts);
    }
    TreasureHasMoney = 0;
    TreasureHasItems = 0;
    TreasureAvailable(&TreasureHasMoney, &TreasureHasItems);
    if (MonstersFought) {
        if (TreasureHasMoney || TreasureHasItems)
            PrintAt(1, 10, COLOUR_NORMAL, 0, MsgFoundTreasure);
        else
            PrintAt(1, 10, COLOUR_NORMAL, 0, MsgNoTreasure);
    }
    ChooseMenu(EmptyTextPtr, TextPressToContinue, 1, 0);
}
