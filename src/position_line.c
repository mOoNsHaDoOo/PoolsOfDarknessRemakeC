/* position_line.c - module m2aad2 ($2AAD2-$2AEF2) of the original program.
 *
 * The level at which the current character casts a spell, the redrawing
 * of the whole screen for the current game mode, and the position line
 * under the picture: coordinates, facing, time of day, "camping" or
 * "search".
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t GameMode;                   /* $75B12 GM_* */
extern uint8_t SpellFromItem;              /* $779BE the spell comes from an item */
extern uint8_t LoadedPicId;                /* $75B40 picture shown on the overland map */
extern uint8_t PartyX;                     /* $75F20 */
extern uint8_t PartyY;                     /* $75F21 */
extern uint8_t PartyFacing;                /* $75F22 */
extern struct DirectionName DirectionNames[8];  /* $71BFA "N", "NE", ... */
extern struct PictureSlot *EventPicture; /* $77434 the event picture */
extern uint8_t ScreenRedrawn;                  /* $76EA2 the screen has been redrawn */
extern uint8_t EventPictureShown;                  /* $77433 an event picture is shown */
extern uint8_t ShopShows3DView;                  /* $779BF the shop frame shows the 3D view */
extern uint8_t ExploreFrameDirty;                  /* $779C0 cleared when the 3D view is redrawn */

extern __far char MsgPicCamp[];          /* $2AD26 file of the camp picture */
extern __far char MsgPicAfterCombat[];   /* $2AD2A file of the treasure picture */
extern __far char FmtCoordinates[];      /* $2AEBC "%d,%d " */
extern __far char FmtCoordsFacing[];     /* $2AEC3 "%s%s%s" */
extern __far char MsgFacingSpace[];      /* $2AECA */
extern __far char MsgPositionSpace[];    /* $2AECC */
extern __far char FmtPositionTime[];     /* $2AECE "%s%s:%s" */
extern __far char FmtCamping[];          /* $2AED6 "%s%s" */
extern __far char MsgCamping[];          /* $2AEDB */
extern __far char FmtSearching[];        /* $2AEE4 "%s%s" */
extern __far char MsgSearching[];        /* $2AEE9 */

/* SAS/C built-in: the value of a register (dos.h) */
extern long __builtin_getreg(int reg);
#define REG_D2  2

/* SpellInfo.spell_class */
#define SC_CLERIC        0
#define SC_DRUID         1
#define SC_MAGE          2
#define SC_ITEM          4              /* spells of items: always level 12 */

#define ITEM_CASTER_LEVEL  6            /* level of a spell cast from an item */
#define MAX_CASTER_LEVEL   31
#define OVERLAND_PICTURE   9

#define STATUS_LINE_ROW    0x0f
#define STATUS_LINE_LEFT   0x11

/*
 * SpellCasterLevel   [$2aad2]
 * The level at which the current character casts the spell: clerics and
 * paladins their best of the two levels for cleric spells, rangers their
 * level - 7 for druid spells and - 8 for magic-user spells (against the
 * magic-user level), 12 for the spells of items; 6 for a character of
 * no casting class (and for any spell cast from an item).  With cap, at
 * most 31.  For a spell class not in the list the original returns what
 * the caller left in register d2 (read the same way here).
 */
int16_t SpellCasterLevel(int16_t spell, int16_t cap)
{
    int8_t level = (int8_t)__builtin_getreg(REG_D2);
    int8_t other;

    if ((int8_t)ClassLevel(CurrentPlayer, CL_CLERIC) == 0 &&
        (int8_t)ClassLevel(CurrentPlayer, CL_MAGE) == 0 &&
        (uint8_t)ClassLevel(CurrentPlayer, CL_RANGER) < 8 &&
        (uint8_t)ClassLevel(CurrentPlayer, CL_KNIGHT) < 9) {
        level = 6;
    } else {
        switch (SpellTable[(uint8_t)spell].spell_class) {
        case SC_CLERIC:
            level = (int8_t)ClassLevel(CurrentPlayer, CL_CLERIC);
            other = (int8_t)ClassLevel(CurrentPlayer, CL_PALADIN);
            if (level < other)
                level = other;
            break;
        case SC_DRUID:
            level = (int8_t)((uint8_t)ClassLevel(CurrentPlayer, CL_RANGER) - 7);
            if (level < 0)
                level = 0;
            break;
        case SC_MAGE:
            level = (int8_t)ClassLevel(CurrentPlayer, CL_MAGE);
            other = (int8_t)((uint8_t)ClassLevel(CurrentPlayer, CL_RANGER) - 8);
            if (level < other)
                level = other;
            break;
        case SC_ITEM:
            level = 12;
            break;
        }
    }
    if (SpellFromItem && SpellTable[(uint8_t)spell].spell_class != SC_ITEM)
        level = ITEM_CASTER_LEVEL;
    if ((int8_t)cap && level > MAX_CASTER_LEVEL)
        level = MAX_CASTER_LEVEL;
    return (uint8_t)level;
}

/*
 * RedrawScreen   [$2ac02]
 * Draws again the frame and the contents of the screen of the game mode.
 */
void RedrawScreen(void)
{
    ScreenRedrawn = 1;
    switch ((int8_t)GameMode) {
    case GM_PARTY_MENU:
        DrawPlainFrame();
        break;
    case GM_SHOP:
        if (ShopShows3DView)
            DrawExploreFrame();
        DrawPicFrame(3, 3, 1, 0);
        ShowPartyList(CurrentPlayer);
        ShowPositionLine();
        break;
    case GM_CAMP:
        DrawExploreFrame();
        LoadPicFile((uint8_t *)MsgPicCamp, 0x80, 0, (uint8_t *)&EventPicture);
        DrawPicFrame(3, 3, 1, 0);
        ShowPartyList(CurrentPlayer);
        ShowPositionLine();
        EventPictureShown = 1;
        break;
    case GM_OVERLAND:
        if (LoadedPicId != OVERLAND_PICTURE && GameVars->full_frame == 1)
            RedrawView();
        break;
    case GM_EXPLORE:
        DrawExploreFrame();
        RedrawView();
        ShowPartyList(CurrentPlayer);
        ShowPositionLine();
        ExploreFrameDirty = 0;
        break;
    case GM_AFTER_COMBAT:
        DrawExploreFrame();
        LoadPicFile((uint8_t *)MsgPicAfterCombat, 0x81, 0, (uint8_t *)&EventPicture);
        DrawPicFrame(3, 3, 1, 0);
        ShowPartyList(CurrentPlayer);
        EventPictureShown = 1;
        break;
    }
}

/*
 * ShowPositionLine   [$2ad2e]
 * "x,y facing hh:mm" (without x,y where the area hides them), followed
 * by "camping" in camp or "search" in search mode; not on the overland
 * map.
 */
void ShowPositionLine(void)
{
    char line[41];
    char hours[3];
    char minutes[3];
    uint8_t x, y;

    if (GameMode == GM_OVERLAND)
        return;
    line[0] = '\0';
    x = PartyX;
    y = PartyY;
    TwoDigits(GameVars->minutes_tens * 10 + GameVars->minutes, (uint8_t *)minutes);
    TwoDigits(GameVars->hours, (uint8_t *)hours);
    if (!GameVars->hide_coords)
        FormatTo((int32_t)line, (int32_t)FmtCoordinates, (uint16_t)x, (uint16_t)y);
    strcpy(line, (char *)FormatText((int32_t)FmtCoordsFacing, line,
                                    DirectionNames[PartyFacing].text, MsgFacingSpace));
    StrCat((int32_t)line, (int32_t)MsgPositionSpace);
    strcpy(line, (char *)FormatText((int32_t)FmtPositionTime, line, hours, minutes));
    ClearTextArea(STATUS_LINE_LEFT, STATUS_LINE_ROW, 0x26, STATUS_LINE_ROW);
    if (GameMode == GM_CAMP)
        PrintAt(STATUS_LINE_LEFT, STATUS_LINE_ROW, 10, 0,
                FormatText((int32_t)FmtCamping, line, MsgCamping));
    else if (GameVars->flags & 1)
        PrintAt(STATUS_LINE_LEFT, STATUS_LINE_ROW, 10, 0,
                FormatText((int32_t)FmtSearching, line, MsgSearching));
    else
        PrintAt(STATUS_LINE_LEFT, STATUS_LINE_ROW, 10, 0, (int32_t)line);
}
