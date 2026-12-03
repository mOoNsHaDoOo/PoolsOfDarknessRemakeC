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

extern int8_t   BigPicId;               /* $76951 */
extern uint8_t *BigPicture;             /* $77A4A */
extern int8_t   LastBigPicId;           /* last big picture asked for */
extern uint32_t  PooledMoney[3];        /* $76C40 coins in the pool, per type */
extern struct Item *TreasureItems;      /* $76C4C */
extern struct Item *LastThrownItem;     /* $76954 */
extern uint8_t  PartyGone;              /* $75B43 the party is lost (no one left) */
extern uint8_t  DemoMode;               /* $75E23 */
extern uint8_t  PartySurvived;          /* $77A0B */
extern int32_t   CombatExperience;      /* $77A0C experience of each member */
extern uint8_t  TreasureHasMoney;       /* $779D3 */
extern uint8_t  TreasureHasItems;       /* $77B23 */
extern uint8_t  CombatEndEffects[15];   /* effects that end with the combat */
extern uint8_t  MembersDown;            /* members that did not stand to the end */
extern uint8_t  MonstersFought;         /* there were monsters in the fight */
extern uint8_t  PartyFled;              /* the party fled */
extern char  *MsgPartyFled;             /* "the party has fled." */
extern char  *MsgLostTheFight;          /* "you have lost the fight." */
extern char  *MsgFoundTreasure;         /* "the party has found treasure" */
extern char  *MsgNoTreasure;            /* "the party has found no treasure" */
extern char  *MsgEachReceives;          /* "each character receives " */
extern char  *MsgExperiencePts;         /* "experience points." */
extern uint8_t *TextPressToContinue;        /* menu: press button or enter */
extern __far char MsgPartyHasWon[];     /* $3E430 */
extern __far char FmtResultLong[];      /* $3E443 "%l" */
extern __far char FmtExperience[];      /* $3E446 "%s%ld" */

/* Player.status values used here (names: DATA $7325E) */
#define STATUS_ANIMATED   1
#define STATUS_RUNNING    3             /* fled from the combat */
#define STATUS_GONE       9

#define SIDE_MONSTERS     1             /* Player.combat_side */
#define CONTROL_NPC       0x80          /* Player.control: NPC bit */
#define ITEM_NO_LOOT      0x69          /* Item.type of the items monsters keep */
#define NO_PICTURE        (-1)

/* character classes (Player.char_class, names DATA $731C2) */
#define CLASS_CLERIC      0
#define CLASS_FIGHTER     2
#define CLASS_PALADIN     3
#define CLASS_RANGER      4
#define CLASS_MAGE        5
#define CLASS_THIEF       6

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
    if (BigPicId == NO_PICTURE)
        LoadBigPic((uint8_t)LastBigPicId);
    DrawPictureFrame();
    DrawPictureFrameAtCell(1, 1, 1, BigPicture);
    SetCurrentPicture(BigPicture);
}

/*
 * FreeBigPic   [$3db74]
 */
void FreeBigPic(void)
{
    FreePicture((uint8_t *)&BigPicture);
    BigPicId = NO_PICTURE;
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
           other->spell_slot[1] < 2);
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
            FreeItem((uint8_t *)&other);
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
 * magic items found (400 per plus), shared out.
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
            pl->status == STATUS_RUNNING || pl->status == STATUS_GONE)
            continue;
        MonstersFought = 1;
        if (pl->turn->not_party != 1)
            continue;
        for (type = 0; type < 3; type++)
            PooledMoney[type] += PLAYER_COINS(pl)[type];
        total += pl->monster_xp;
        if (GameVars->no_monster_loot == 1 || it == NULL || it->type == ITEM_NO_LOOT)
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

    total += PooledMoney[0] * 2;
    total += (int32_t)PooledMoney[1] * 250;
    total += (int32_t)PooledMoney[2] * 2200;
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
 * classes.  Then checks who can train.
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
        case CLASS_CLERIC:
            if (ABILITY(pl, AB_WIS) > 14)               /* sic: 15, not 16 */
                xp = experience + experience / 10;
            break;
        case CLASS_FIGHTER:
            if (ABILITY(pl, AB_STR) > 15)
                xp = experience + experience / 10;
            break;
        case CLASS_PALADIN:
            if (ABILITY(pl, AB_STR) > 15 && ABILITY(pl, AB_WIS) > 15)
                xp = experience + experience / 10;
            break;
        case CLASS_RANGER:
            if (ABILITY(pl, AB_STR) > 15 && ABILITY(pl, AB_INT) > 15 && ABILITY(pl, AB_WIS) > 15)
                xp = experience + experience / 10;
            break;
        case CLASS_MAGE:
            if (ABILITY(pl, AB_INT) > 15)
                xp = experience + experience / 10;
            break;
        case CLASS_THIEF:
            if (ABILITY(pl, AB_DEX) > 15)
                xp = experience + experience / 10;
            break;
        case 8: case 10: case 11: case 12: case 13: case 14: case 16:
            xp = experience / 2;            /* two classes */
            break;
        case 9: case 15:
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
 * dying die, unless the fight was not lethal); members left behind when
 * the party fled are removed.  In the demo only the flags are set.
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
        for (; pl != NULL; pl = pl->next) {
            if (pl->active && pl->status == STATUS_OKAY && pl->combat_side != SIDE_MONSTERS) {
                PartySurvived = 1;
                CollectMonsterLoot(&CombatExperience);
                AwardExperience(CombatExperience);
            }
        }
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
            pl->combat_side == 0 && !(pl->control & CONTROL_NPC))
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
        for (stop = 0; pl != NULL && !stop; pl = pl->next) {
            if (pl->turn->not_party == 1) {
                stop = 1;
            } else {
                CurrentPlayer = pl;
                RemoveCurrentMember(0, 1);
            }
        }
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
            PrintAt(1, 3, 10, 0, (int32_t)MsgPartyFled);
            experience = 0;
            for (it = TreasureItems; it != NULL; it = next) {
                next = it->next;
                FreeItem((uint8_t *)&it);
            }
            ClearMem((int32_t)PooledMoney, sizeof(PooledMoney));
        } else if (!PartySurvived && GameVars->combat_nonlethal) {
            PrintAt(1, 3, 10, 0, (int32_t)MsgLostTheFight);
            experience = 0;
        } else {
            PrintAt(1, 3, 10, 0, (int32_t)MsgPartyHasWon);
        }
    }
    FormatTo((int32_t)number, (int32_t)FmtResultLong, experience);
    strcpy(line, (char *)FormatText((int32_t)FmtExperience, MsgEachReceives, experience));
    if (!GameVars->no_combat_xp) {
        PrintAt(1, 5, 10, 0, (int32_t)line);
        PrintAt(1, 7, 10, 0, (int32_t)MsgExperiencePts);
    }
    TreasureHasMoney = 0;
    TreasureHasItems = 0;
    TreasureAvailable(&TreasureHasMoney, &TreasureHasItems);
    if (MonstersFought) {
        if (TreasureHasMoney || TreasureHasItems)
            PrintAt(1, 10, 10, 0, (int32_t)MsgFoundTreasure);
        else
            PrintAt(1, 10, 10, 0, (int32_t)MsgNoTreasure);
    }
    ChooseMenu((int32_t)EmptyTextPtr, TextPressToContinue, 1, 0);
}
