/* sky_ground.c - module m4aa02 ($4AA02-$4AF88) of the original program.
 *
 * The temple: its main menu and the full restoration of the party.  Then
 * pieces of the area view: the overhead map (the walls around the party
 * on an 11 x 11 grid), the memory of the wall definitions and of the area
 * map, the colours and the picture of sky and ground behind the walls.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"


/* entries of the temple menu */
enum { TEMPLE_HEAL, TEMPLE_VIEW, TEMPLE_RESTORE_PARTY, TEMPLE_EXIT };

/* the overhead map: 11 x 11 squares from cell 2, 2 of the screen */
#define OVERHEAD_SIZE           11
#define MAP_ICON_WALLS          0x100   /* + 1 north, 2 east, 4 south, 8 west */
#define MAP_ICON_ARROW          0x110   /* + facing / 2: the party */

/* sky and ground */
#define SQUARE_INDOORS          0x80    /* SquareFlagsHere: the backdrop shows instead */
#define EVENING_HOUR            14
#define SKY_DAY                 1
#define SKY_EVENING             2
#define SKY_DAY_ALT             3
#define SKY_OTHER               4


extern char *TempleMenuText;            /* $7358E */

extern __far char StrSkyGround[];       /* $4AF7E name of the sky/ground picture */

/* the character has lost levels (some class below its highest level) */
static int8_t has_drained_levels(Player *pl)
{
    int8_t drained = 0;
    int8_t cls;

    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (pl->level[cls] < pl->level_max[cls])
            drained = 1;
    }
    return drained;
}

/*
 * FullyRestoreParty   [$4aa02]
 * Every member is cured of everything: enfeeblement, blindness, disease,
 * poison, death (resurrection: not for elves, see SpellResurrection),
 * petrification,
 * drained levels; abilities recomputed and hit points restored.
 */
void FullyRestoreParty(void)
{
    Player *pl;
    struct Effect *found;
    uint8_t i;
    int8_t ability, drained;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        RemoveEffect(pl, EF_MENTALLY_ENFEEBLED, NULL);
        RemoveEffect(pl, EF_BLIND, NULL);
#ifdef POD_FIX_BUGS
        /* fix: the four disease effects, [0..3] */
        for (i = 0; i < DISEASE_EFFECT_COUNT; i++)
#else
        /* sic: [1..4]: EF_HELPLESS ([0]) stays, [4] is the snakes effect of
         * the next table (CombatEndEffects) */
        for (i = 1; i <= 4; i++)
#endif
            RemoveEffect(pl, DiseaseEffects[i], NULL);
        if (FindEffect(pl, EF_POISONED, &found)) {
            if (pl->hp == 0)
                pl->hp = 1;
            EffectAddSuppressed = 1;
            RemoveEffect(pl, EF_POISONED, NULL);
            RemoveEffect(pl, EF_POISON_DAMAGE, NULL);
            RemoveEffect(pl, EF_SLOW_POISON, NULL);
            EffectAddSuppressed = 0;
            pl->active = 1;
            pl->status = STATUS_OKAY;
        }
        if (pl->status == STATUS_DEAD && pl->race != RACE_ELF) {
            FirstSpellTarget = pl;
            CastingSpell = SP_RESURRECTION;
            SpellHandlers[SP_RESURRECTION]();
        }
        if (pl->status == STATUS_PETRIFIED) {
            pl->status = STATUS_OKAY;
            pl->active = 1;
        }
        do {
            drained = has_drained_levels(pl);
            if (drained) {
                FirstSpellTarget = pl;
                CastingSpell = SP_RESTORATION;
                SpellHandlers[SP_RESTORATION]();
            }
        } while (drained);
        for (ability = AB_STR; ability <= AB_CHA; ability++)
            RecomputeStat(pl, ability);
        if (pl->status != STATUS_GONE && pl->status != STATUS_DEAD)
            pl->hp = pl->hp_max;
        if (pl->status == STATUS_UNCONSCIOUS) {
            pl->status = STATUS_OKAY;
            pl->active = 1;
        }
    }
}

/*
 * TempleMenu   [$4ab7c]
 * Heal (the cures menu), view a character, restore the whole party, exit.
 */
void TempleMenu(void)
{
    uint8_t choice;
    int8_t done;

    GameMode = GM_SHOP;
    ShopRedrawsExploreFrame = 0;
    RedrawScreen();
    ShopRedrawsExploreFrame = 1;
    ShowPartyList(CurrentPlayer);
    ClearMem(PooledMoney, sizeof(PooledMoney));
    PoolMoneyLeft = 0;
    done = 0;
    do {
        MenuInitEntries(3);
        choice = WaitContinue(EmptyTextPtr, TempleMenuText, 1, 0);
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC) {
                choice = TEMPLE_EXIT;
            } else if (choice == KEY_NEXT1 || choice == KEY_PREV2) {
                CyclePartyMember(choice);
                choice = NO_CHOICE;
            }
        }
        switch (choice) {
        case TEMPLE_HEAL:
            TempleHealMenu();
            break;
        case TEMPLE_VIEW:
            CharacterViewMenu(&SpecialChoiceFlag);
            break;
        case TEMPLE_RESTORE_PARTY:
            FullyRestoreParty();
            break;
        case TEMPLE_EXIT:
            done = 1;
            break;
        }
        ShowPartyList(CurrentPlayer);
    } while (!done);
}

/*
 * DrawOverheadMap   [$4ac54]
 * The walls of the 11 x 11 squares around the party (kept inside the
 * 16 x 16 area) and an arrow for the party.
 */
void DrawOverheadMap(int16_t x, int16_t y, int16_t facing)
{
    int8_t left, top, party_col, party_row;
    int8_t col, row, map_x, map_y;
    int16_t icon;

    DrawOnHiddenScreen(1);
    left = (int8_t)MinWord(5, (int8_t)((int8_t)x - 5));
    left = (int8_t)MaxWord(0, left);
    party_col = (int8_t)x - left;
    top = (int8_t)MinWord(5, (int8_t)((int8_t)y - 5));
    top = (int8_t)MaxWord(0, top);
    party_row = (int8_t)y - top;
    for (row = 0; row < OVERHEAD_SIZE; row++) {
        map_y = row + top;
        for (col = 0; col < OVERHEAD_SIZE; col++) {
            map_x = col + left;
            icon = MAP_ICON_WALLS;
            if (WallType(map_x, map_y, DIR_NORTH))
                icon += 1;
            if (WallType(map_x, map_y, DIR_EAST))
                icon += 2;
            if (WallType(map_x, map_y, DIR_SOUTH))
                icon += 4;
            if (WallType(map_x, map_y, DIR_WEST))
                icon += 8;
            DrawMapIcon(col + 2, row + 2, icon, 1, 0);
        }
    }
    DrawMapIcon(party_col + 2, party_row + 2, (uint8_t)facing / 2 + MAP_ICON_ARROW, 1, 0);
    UpdateScreen();
}

/*
 * AllocViewMemory   [$4adca]
 * Wall definitions (3 sets of $30C bytes) and the area map (4 planes of
 * 16 x 16 squares).
 */
void AllocViewMemory(void)
{
    WallDefs = AllocBlockShort(3 * WALLS_PER_SET * sizeof(struct WallDef));
    GeoPlanes = AllocBlockShort(sizeof(struct AreaMap));
}

/*
 * SetSkyGround   [$4ade6]
 * Sets the colours of the sky (upper and lower), of the horizon and of
 * the ground behind the walls of the view.
 */
void SetSkyGround(int16_t sky, int16_t sky2, int16_t horizon, int16_t ground)
{
    SkyColour = (uint8_t)sky;
    SkyLowColour = (uint8_t)sky2;
    HorizonColour = (uint8_t)horizon;
    GroundColour = (uint8_t)ground;
}

/*
 * DrawSkyGround   [$4ae00]
 * Fills sky, horizon and ground of the view, then draws over them the
 * backdrop of the wall set (indoors) or the sky/ground picture, whose
 * frame depends on the area and the hour.
 */
void DrawSkyGround(void)
{
    uint8_t cell_x = 2, cell_y = 2;

    FillHalfCellRect(2, 0x10, 0xb, 0x2c, SkyColour);
    FillHalfCellRect(2, 0x3c, 0xb, 2, HorizonColour);
    FillHalfCellRect(2, 0x3e, 0xb, 0x2a, GroundColour);
    if (SquareFlagsHere & SQUARE_INDOORS) {
        if (BackdropPicture == NULL)
            LoadBackdrop(CurrentWallSet);
        DrawFrameHiddenAtCell(cell_x, cell_y, 1, 0, BackdropPicture);
        if (!BackdropShown) {
            BackdropChanged = 1;
            BackdropShown = 1;
        }
        return;
    }

    PrevSkyGroundFrame = SkyGroundFrame;
    SkyGroundFrame = SKY_DAY;
    if (GameVars->area_style == AREA_STYLE_OUTDOOR || GameVars->area_style == AREA_STYLE_OUTDOOR2) {
        if (GameVars->hours >= EVENING_HOUR)
            SkyGroundFrame = SKY_EVENING;
        else if (GameVars->alt_day_sky)
            SkyGroundFrame = SKY_DAY_ALT;
    } else {
        SkyGroundFrame = SKY_OTHER;
    }
    if (PrevSkyGroundFrame != SkyGroundFrame) {
        FreePicture(&SkyGroundPicture);
        SetPictureGroup(DISK_2);
        LoadPicture(StrSkyGround, SkyGroundFrame, 0, 7, &SkyGroundPicture);
        BackdropHookNop();      /* the original passes $90, $20, SkyGroundPalette */
        BackdropShown = 1;
    }
    if (BackdropShown) {
        BackdropChanged = 1;
        BackdropShown = 0;
    }
    DrawFrameHiddenAtCell(cell_x, cell_y, 1, 0, SkyGroundPicture);
}
