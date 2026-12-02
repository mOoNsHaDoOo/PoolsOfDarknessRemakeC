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

#define STATUS_GONE             8
#define SPELL_RESURRECTION      0x69
#define EF_POISON_DAMAGE        0x16

/* entries of the temple menu */
enum { TEMPLE_HEAL, TEMPLE_VIEW, TEMPLE_RESTORE_PARTY, TEMPLE_EXIT };

/* the overhead map: 11 x 11 squares from cell 2, 2 of the screen */
#define OVERHEAD_SIZE           11
#define MAP_ICON_WALLS          0x100   /* + 1 north, 2 east, 4 south, 8 west */
#define MAP_ICON_ARROW          0x110   /* + facing / 2: the party */

/* sky and ground */
#define SQUARE_INDOORS          0x80    /* SquareFlagsHere: the backdrop shows instead */
#define AREA_STYLE_OUTDOOR      0
#define AREA_STYLE_OUTDOOR2     4
#define EVENING_HOUR            14
#define SKY_DAY                 1
#define SKY_EVENING             2
#define SKY_DAY_ALT             3
#define SKY_OTHER               4
#define PICTURE_GROUP_VIEW      0x32

extern uint8_t PooledMoney[12];           /* $76C40 money pooled by the party */
extern struct WallDef *WallDefs;        /* $77D78 wall definitions of the loaded sets */
extern struct AreaMap *GeoPlanes;       /* $77D7C map of the area */
extern uint8_t SkyColour;                 /* $7792C */
extern uint8_t HorizonColour;             /* $7792A */
extern uint8_t GroundColour;              /* $77929 */
extern uint8_t SquareFlagsHere;           /* $75F24 flags of the party's square */
extern int16_t CurrentWallSet;             /* $75F2C */
extern uint8_t *BackdropPicture;          /* $779EC */
extern uint8_t *SkyGroundPicture;         /* $779F0 */
extern int8_t SkyGroundFrame;             /* $779F4 frame of the sky/ground picture (0: none) */
extern uint8_t BackdropChanged;           /* $779F7 the view background changed */
extern uint8_t GameMode;                  /* $75B12 */
extern uint8_t DiseaseEffects[];          /* $71DA2 [1..4] */

extern uint8_t SkyLowColour;              /* $7792B second sky colour (set, never drawn here) */
extern uint8_t ShopShows3DView;        /* $779BF RedrawScreen shows the party list */
extern int8_t PrevSkyGroundFrame;       /* $779F5 */
extern uint8_t BackdropShown;           /* $779F6 the backdrop picture is on the screen */
extern uint8_t ShopVisitFlag;          /* $77A3C cleared on entering the temple */
extern uint8_t *TempleMenuText;         /* $7358E */

extern __far char StrSkyGround[];       /* $4AF7E name of the sky/ground picture */

/* the character has lost levels (some class below its highest level) */
static int8_t has_drained_levels(Player *pl)
{
    int8_t drained = 0;
    int8_t cls;

    for (cls = 0; cls < 7; cls++) {
        if (pl->level[cls] < pl->level_max[cls])
            drained = 1;
    }
    return drained;
}

/*
 * FullyRestoreParty   [$4aa02]
 * Every member is cured of everything: enfeeblement, blindness, disease,
 * poison, death (resurrection, playable races only), petrification,
 * drained levels; abilities recomputed and hit points restored.
 */
void FullyRestoreParty(void)
{
    Player *pl;
    uint8_t found[4];
    uint8_t i;
    int8_t ability, drained;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        RemoveEffect(pl, EF_MENTALLY_ENFEEBLED, NULL);
        RemoveEffect(pl, EF_BLIND, NULL);
        for (i = 1; i <= 4; i++)
            RemoveEffect(pl, DiseaseEffects[i], NULL);
        if (FindEffect(pl, EF_POISONED, found)) {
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
        if (pl->status == STATUS_DEAD && pl->race != 0) {
            FirstSpellTarget = pl;
            CastingSpell = SPELL_RESURRECTION;
            SpellHandlers[SPELL_RESURRECTION]();
        }
        if (pl->status == STATUS_PETRIFIED) {
            pl->status = STATUS_OKAY;
            pl->active = 1;
        }
        do {
            drained = has_drained_levels(pl);
            if (drained) {
                FirstSpellTarget = pl;
                CastingSpell = SPELL_RESTORATION;
                SpellHandlers[SPELL_RESTORATION]();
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
    ShopShows3DView = 0;
    RedrawScreen();
    ShopShows3DView = 1;
    ShowPartyList(CurrentPlayer);
    ClearMem((int32_t)PooledMoney, sizeof(PooledMoney));
    ShopVisitFlag = 0;
    done = 0;
    do {
        MenuInitEntries(3);
        choice = WaitContinue((int32_t)EmptyTextPtr, TempleMenuText, 1, 0);
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC) {
                choice = TEMPLE_EXIT;
            } else if (choice == KEYPAD(4) || choice == KEYPAD(8)) {
                CyclePartyMember(choice);
                choice = 0xff;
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

    DrawOnFrontScreen(1);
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
            if (WallType(map_x, map_y, 0))
                icon += 1;
            if (WallType(map_x, map_y, 2))
                icon += 2;
            if (WallType(map_x, map_y, 4))
                icon += 4;
            if (WallType(map_x, map_y, 6))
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
    WallDefs = (struct WallDef *)AllocBlockShort(3 * WALLS_PER_SET * sizeof(struct WallDef));
    GeoPlanes = (struct AreaMap *)AllocBlockShort(sizeof(struct AreaMap));
}

/*
 * SetSkyGround   [$4ade6]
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
        DrawFrameFrontAtCell(cell_x, cell_y, 1, 0, BackdropPicture);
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
        FreePicture((uint8_t *)&SkyGroundPicture);
        SetPictureGroup(PICTURE_GROUP_VIEW);
        LoadPicture((uint8_t *)StrSkyGround, SkyGroundFrame, 0, 7, (uint8_t *)&SkyGroundPicture);
        BackdropHookNop();      /* the original passes $90, $20, SkyGroundPalette */
        BackdropShown = 1;
    }
    if (BackdropShown) {
        BackdropChanged = 1;
        BackdropShown = 0;
    }
    DrawFrameFrontAtCell(cell_x, cell_y, 1, 0, SkyGroundPicture);
}
