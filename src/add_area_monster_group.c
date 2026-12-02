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

extern uint16_t AreaStyleMonsters[];      /* $70E48: monster of each area style */
extern uint16_t AreaStyleMonsterPics[];   /* $70E52: its combat icons */
extern int8_t  PartyX;                    /* $75F20 */
extern int8_t  PartyY;                    /* $75F21 */
extern uint8_t PartyFacing;               /* $75F22 */
extern uint8_t WallAhead;                 /* $75F23 */
extern uint8_t SquareFlagsHere;           /* $75F24 */
extern uint8_t ItemPool[];                /* $76AE0 */
extern uint8_t ScreenRedrawn;                 /* $76EA2: a big picture replaces the 3D view */
extern uint8_t YesNoKeys;                 /* $772B6: the close-up picture is shown */
extern uint8_t AreaJustEntered;           /* $772B7 */
extern uint8_t EncounterPicShown[];               /* $772B8: encounter sprite / picture shown */
extern uint8_t NextMonsterIconSlot;       /* $772BA */
extern uint8_t PlayerPool[];              /* $772D2 */
extern uint8_t EncounterSpriteLoaded;                 /* $7743A: an encounter sprite is loaded */
extern uint8_t PartyMovedFlag;            /* $7743B: the party moved or turned */
extern uint8_t ViewStaleFlag;             /* $775A0: the view must be redrawn */
extern uint8_t LoadedMonsterCount;        /* $775A1 */
extern uint8_t EffectPool[];              /* $775A2 */

extern __far char CombatPicFileName[];  /* $21C42 base name of the combat icon files */

#define AREA_MONSTER(style)     ((uint8_t)AreaStyleMonsters[style])
#define AREA_MONSTER_PIC(style) ((uint8_t)AreaStyleMonsterPics[style])

#define STATUS_MONSTER_GROUP    9       /* Player.status of these monsters */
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
    if (YesNoKeys || EncounterSpriteLoaded || AreaJustEntered || PartyMovedFlag || ViewStaleFlag) {
        SetMem(EncounterPicShown, 2, 0);
        ScreenRedrawn = 1;
        RedrawView();
        ShowPositionLine();
        ViewStaleFlag = 0;
        AreaJustEntered = 0;
        PartyMovedFlag = 0;
        YesNoKeys = 0;
        EncounterSpriteLoaded = 0;
        WallAhead = WallType(PartyX, PartyY, PartyFacing);
    }
}

/*
 * AddAreaMonsterGroup   [$21a2a]
 * Loads the monster of the area style and appends it to the combatants,
 * then copies of it (with copies of its items and effects) up to ten,
 * while there is room for monsters.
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

    LoadMonster(AREA_MONSTER(GameVars->area_style), (uint8_t *)&monster,
                (uint8_t *)&items, (uint8_t *)&effects);
    monster->status = STATUS_MONSTER_GROUP;
    monster->control |= CONTROL_MONSTER;
    first_item = items;
    first_effect = effects;
    max_count = GROUP_SIZE;
    picture = AREA_MONSTER_PIC(GameVars->area_style);
    last = PartyList;
    LoadCombatSprites((uint8_t *)CombatPicFileName, picture, NextMonsterIconSlot);
    monster->icon_slot = NextMonsterIconSlot;

    while (last->next != NULL)
        last = last->next;
    last->next = monster;
    last = last->next;
    last->next = NULL;
    LoadedMonsterCount++;

    count++;
    while (count <= max_count && LoadedMonsterCount < MAX_MONSTERS) {
        PoolAlloc((uint8_t *)&copy, sizeof(struct Player), PlayerPool);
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
                PoolAlloc((uint8_t *)&last->items, sizeof(struct Item), ItemPool);
                *last->items = *items;
                last->items->next = NULL;
            } else {
                item_below = last->items;
                PoolAlloc((uint8_t *)&last->items, sizeof(struct Item), ItemPool);
                *last->items = *items;
                last->items->next = item_below;
            }
        }
        items = first_item;

        /* the effects, in reverse order */
        for (; effects != NULL; effects = effects->next) {
            if (last->effects == NULL) {
                PoolAlloc((uint8_t *)&last->effects, sizeof(struct Effect), EffectPool);
                *last->effects = *effects;
                last->effects->next = NULL;
            } else {
                effect_below = last->effects;
                PoolAlloc((uint8_t *)&last->effects, sizeof(struct Effect), EffectPool);
                *last->effects = *effects;
                last->effects->next = effect_below;
            }
        }
        effects = first_effect;
    }
    NextMonsterIconSlot++;
    CurrentPlayer = saved_player;
}
