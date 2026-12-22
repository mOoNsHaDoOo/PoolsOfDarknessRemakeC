/* add_area_monster_group.c - module m2199c ($2199C-$21C48) of the
 * original program.
 *
 * After a move of a script: redraw the view when something changed.  And
 * the monsters that join a combat started by a script: a group of up to
 * ten copies of the monster of the area style.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint16_t AreaStyleMonsters[];      /* $70E48: monster of each area style */
extern uint16_t AreaStyleMonsterPics[];   /* $70E52: its combat icons */
extern uint8_t ViewStaleFlag;             /* $775A0: the view must be redrawn */

extern __far char CombatPicFileName[];  /* $21C42 base name of the combat icon files */

#define AREA_MONSTER(style)     ((uint8_t)AreaStyleMonsters[style])
#define AREA_MONSTER_PIC(style) ((uint8_t)AreaStyleMonsterPics[style])

#define CONTROL_MONSTER         0x32    /* bits set in Player.control */
#define GROUP_SIZE              10
#define MAX_MONSTERS            63

/*
 * UpdateAfterMove   [$2199c]
 * Reads the flags of the party's square and, when the view is stale
 * (picture or sprite shown, area just entered, party moved), redraws it
 * with the position line.
 */
void UpdateAfterMove(void)
{
    SquareFlagsHere = SquareFlags(PartyX, PartyY);
    if (PicCoversView || EncounterSpriteLoaded || AreaJustEntered || PartyMovedFlag ||
        ViewStaleFlag) {
        SetMem(EncounterPicShown, sizeof(EncounterPicShown), 0);
        ScreenRedrawn = 1;
        RedrawView();
        ShowPositionLine();
        ViewStaleFlag = 0;
        AreaJustEntered = 0;
        PartyMovedFlag = 0;
        PicCoversView = 0;
        EncounterSpriteLoaded = 0;
        WallAhead = WallType(PartyX, PartyY, PartyFacing);
    }
}

/*
 * AddAreaMonsterGroup   [$21a2a]
 * Loads the monster of the area style and appends it to the combatants,
 * then copies of it (with copies of its items and effects) up to ten,
 * while there is room for monsters.  The Krynn games have no such group.
 * Unlike EclLoadMonster the hit points are not scaled by the difficulty
 * and an undead is not counted in UndeadMonsterCount.
 */
void AddAreaMonsterGroup(void)
{
    struct Player *saved_player = CurrentPlayer;
    uint8_t count = 1;
    struct Player *last = NULL;
    struct Player *copy = NULL;
    struct Player *monster;
    struct Item *items, *first_item, *item_below;
    struct Effect *effects, *first_effect, *effect_below;
    uint8_t max_count;
    uint8_t picture;

    LoadMonster(AREA_MONSTER(GameVars->area_style), &monster,
                &items, &effects);
    monster->status = STATUS_WAITING;
    monster->control |= CONTROL_MONSTER;
    first_item = items;
    first_effect = effects;
    max_count = GROUP_SIZE;
    picture = AREA_MONSTER_PIC(GameVars->area_style);
    last = PartyList;
    LoadCombatSprites(CombatPicFileName, picture, NextMonsterIconSlot);
    monster->icon_slot = NextMonsterIconSlot;

    while (last->next != NULL)
        last = last->next;
    last->next = monster;
    last = last->next;
    last->next = NULL;
    LoadedMonsterCount++;

    count++;
    while (count <= max_count && LoadedMonsterCount < MAX_MONSTERS) {
        PoolAlloc(&copy, sizeof(struct Player), &PlayerPool);
        last->next = copy;
        last = last->next;
        *last = *monster;
        last->next = NULL;
        last->effects = NULL;
        last->items = NULL;
        count++;
        LoadedMonsterCount++;

        /* the items, in reverse order */
        for (; items != NULL; items = items->next) {
            if (last->items == NULL) {
                PoolAlloc(&last->items, sizeof(struct Item), &ItemPool);
                *last->items = *items;
                last->items->next = NULL;
            } else {
                item_below = last->items;
                PoolAlloc(&last->items, sizeof(struct Item), &ItemPool);
                *last->items = *items;
                last->items->next = item_below;
            }
        }
        items = first_item;

        /* the effects, in reverse order */
        for (; effects != NULL; effects = effects->next) {
            if (last->effects == NULL) {
                PoolAlloc(&last->effects, sizeof(struct Effect), &EffectPool);
                *last->effects = *effects;
                last->effects->next = NULL;
            } else {
                effect_below = last->effects;
                PoolAlloc(&last->effects, sizeof(struct Effect), &EffectPool);
                *last->effects = *effects;
                last->effects->next = effect_below;
            }
        }
        effects = first_effect;
    }
    NextMonsterIconSlot++;
    CurrentPlayer = saved_player;
}
