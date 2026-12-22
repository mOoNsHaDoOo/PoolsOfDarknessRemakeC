/* ecl_variables.c - module m20714 ($20714-$21160) of the original program.
 *
 * Variables of the ECL interpreter (docs/ECL.md): the address of a
 * variable chooses its region (GameVars, fields of the current character,
 * ECL memory); a few engine variables are computed or have side effects
 * (facing, position, view, area style).  Also the packed 6-bit strings of
 * the scripts and the string variables.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char FmtAppendChar[];      /* $21156 "%s%c" */
extern __far char FmtAppendChar2[];     /* $2115B the same */

/* regions of the ECL variables (EclVarRegion) */
#define REGION_GAME     0       /* $001-$400: GameVars bytes */
#define REGION_CHAR     1       /* $401-$800: current character */
#define REGION_MEMORY   2       /* $8000-$9DFF: ECL memory */
#define REGION_NONE     4

/* engine variables with a meaning of their own (GameVars offsets) */
#define VAR_DETECTS_MAGIC   0x10
#define VAR_FACING          0x11
#define VAR_HIDE_COORDS     0x1a
#define VAR_DUNGEON         0x22
#define VAR_FACING8         0x23
#define VAR_SQUARE_FLAGS    0x2d
#define VAR_WALL_AHEAD      0x32
#define VAR_PARTY_X         0x34
#define VAR_PARTY_Y         0x35
#define VAR_AREA_STYLE      0x3a




/*
 * MakeWord   [$20714]
 * The word made of two bytes (hi * $100 + lo); used for the ECL operands.
 */
int16_t MakeWord(int16_t lo, int16_t hi)
{
    return ((uint8_t)hi << 8) | (uint8_t)lo;
}

/*
 * DecodeEclChar   [$20726]
 * Character of the 6-bit code of the scripts: codes below $20 are the
 * letters (+ $40), the others are ASCII.
 */
int8_t DecodeEclChar(int16_t code)
{
    uint8_t c = (uint8_t)code;

    if (c <= 0x1f)
        return (int8_t)(c + 0x40);
    return (int8_t)c;
}

/*
 * EclVarRegion   [$20748]
 * The region of an ECL variable address: GameVars ($001-$400), current
 * character ($401-$800), ECL memory ($8000-$9DFF), or REGION_NONE.
 */
int8_t EclVarRegion(int16_t var)
{
    uint16_t addr = var;

    if (addr >= 1 && addr <= 0x400)
        return REGION_GAME;
    if (addr >= 0x401 && addr <= 0x800)
        return REGION_CHAR;
    if ((int32_t)addr >= ECL_BASE && (int32_t)addr <= ECL_BASE + ECL_MEMORY_SIZE - 1)
        return REGION_MEMORY;
    return REGION_NONE;
}

/*
 * PartyIndex   [$20794]
 * Position (0-based) of pl in the party list; the number of members when
 * it is not there.
 * Never called by the game (docs/UNUSED.md).
 */
int32_t PartyIndex(Player *pl)
{
    struct Player *p = PartyList;
    uint8_t found = 0;
    uint8_t index = 0;

    while (p != NULL && !found) {
        if (p == pl) {
            found = 1;
        } else {
            index++;
            p = p->next;
        }
    }
    return index;
}

/*
 * EclReadCharVar   [$207c6]
 * Reads a field of the current character.  EclReadVar also passes the
 * size of the read (1 or 2), which is not used.  Unknown addresses read 0.
 */
int16_t EclReadCharVar(int16_t var, int16_t size)
{
    struct Player *pl;
    uint16_t addr = var;

    if (addr >= CV_MEMORIZED && addr <= CV_MEMORIZED + MEMORIZED_SIZE - 1)
        return CurrentPlayer->memorized[addr - CV_MEMORIZED];

    pl = CurrentPlayer;
    switch (addr) {
    case CV_ABILITY + 0: case CV_ABILITY + 1: case CV_ABILITY + 2:
    case CV_ABILITY + 3: case CV_ABILITY + 4: case CV_ABILITY + 5:
    case CV_ABILITY + 6: case CV_ABILITY + 7: case CV_ABILITY + 8:
    case CV_ABILITY + 9: case CV_ABILITY + 10: case CV_ABILITY + 11:
        /* base and current value of each ability in turn */
        if ((addr - CV_ABILITY) & 1)
            return pl->ability[(addr - CV_ABILITY) >> 1].current;
        return pl->ability[(addr - CV_ABILITY) >> 1].base;
    case CV_EXC_STR:
        return pl->exc_strength;
    case CV_EXC_STR_BASE:
        return pl->exc_strength_base;
    case CV_RACE:
        return (int8_t)pl->race;
    case CV_CLASS:
        return (int8_t)pl->char_class;
    case CV_AGE: case CV_AGE + 1:
        return (int16_t)pl->age;
    case CV_HP_MAX:
        return pl->hp_max;
    case CV_MOVEMENT:
        return pl->movement_base;
    case CV_THIEF_SKILL + 0: case CV_THIEF_SKILL + 1: case CV_THIEF_SKILL + 2:
    case CV_THIEF_SKILL + 3: case CV_THIEF_SKILL + 4: case CV_THIEF_SKILL + 5:
    case CV_THIEF_SKILL + 6: case CV_THIEF_SKILL + 7:
        return pl->thief_skill[addr - CV_THIEF_SKILL];
    case CV_MONEY + 0: case CV_MONEY + 1: case CV_MONEY + 2:
    case CV_MONEY + 3: case CV_MONEY + 4: case CV_MONEY + 5:
        switch ((addr - CV_MONEY) >> 1) {
        case 0:  return (int16_t)pl->platinum;
        case 1:  return (int16_t)pl->gems;
        default: return (int16_t)pl->jewelry;
        }
    case CV_LEVEL + 0: case CV_LEVEL + 1: case CV_LEVEL + 2: case CV_LEVEL + 3:
    case CV_LEVEL + 4: case CV_LEVEL + 5: case CV_LEVEL + 6:
        return pl->level[addr - CV_LEVEL];
    case CV_LEVEL_FORMER + 0: case CV_LEVEL_FORMER + 1: case CV_LEVEL_FORMER + 2:
    case CV_LEVEL_FORMER + 3: case CV_LEVEL_FORMER + 4: case CV_LEVEL_FORMER + 5:
    case CV_LEVEL_FORMER + 6:
        return pl->level_former[addr - CV_LEVEL_FORMER];
    case CV_SEX:
        return (int8_t)pl->sex;
    case CV_ALIGNMENT:
        return (int8_t)pl->alignment;
    case CV_AC_BASE:
        return pl->armor_class_base;
    case CV_MAGIC_RES:
        return pl->magic_resistance;
    case CV_STATUS:
        return (int8_t)pl->status;
    case CV_COMBAT_SIDE:
        return (int8_t)pl->combat_side;
    case CV_HP:
        return pl->hp;
    }
    return 0;
}

/*
 * EclWriteVar   [$20ae0]
 * Writes a byte (size 0 or 1) or a word (size 2, low byte first).  Some
 * GameVars variables act at once: facing (4 steps, taken modulo 4, also
 * in the stored value), hiding the coordinates restores the view, the
 * dungeon flag switches between overland and 3D view, position, area
 * style (frame and screen).  Character variables go to EclWriteCharVar.
 */
void EclWriteVar(int16_t var, int16_t value, int16_t size)
{
    uint16_t addr = var;
    uint16_t uvalue = value;
    int8_t bytes = (uint8_t)size > 1 ? 2 : 1;
    int8_t done;

    switch (EclVarRegion(addr)) {
    case REGION_GAME:
        switch (addr) {
        case VAR_FACING:
            do {
                done = 1;
                switch (uvalue) {
                case 0: PartyFacing = DIR_NORTH; break;
                case 1: PartyFacing = DIR_EAST; break;
                case 2: PartyFacing = DIR_SOUTH; break;
                case 3: PartyFacing = DIR_WEST; break;
                default:
                    done = 0;
                    uvalue -= 4;
                    break;
                }
            } while (done != 1);
            PartyMovedFlag = 1;
            break;
        case VAR_HIDE_COORDS:
            if (AreaViewMode && uvalue != 0) {
                AreaViewMode = 0;
                RedrawView();
            }
            break;
        case VAR_DUNGEON:
            if (GameVars->dungeon_area != uvalue) {
                AreaViewMode = 0;
                PrevGameMode = GameMode;
                if (uvalue == 0) {
                    GameMode = GM_OVERLAND;
                    CurrentWallSet = 0;
                } else {
                    GameMode = GM_EXPLORE;
                }
            }
            break;
        case VAR_PARTY_X:
            PartyX = (int8_t)uvalue;
            PartyMovedFlag = 1;
            break;
        case VAR_PARTY_Y:
            PartyY = (int8_t)uvalue;
            PartyMovedFlag = 1;
            break;
        case VAR_AREA_STYLE:
            if (GameVars->area_style != uvalue && uvalue < 5) {
                if (uvalue == AREA_STYLE_OUTDOOR2)
                    LoadFrame(0);
                else
                    LoadFrame(uvalue);
                GameVars->area_style = (uint8_t)uvalue;
                RedrawScreen();
            }
            break;
        }
        if (bytes == 1) {
            ECL_VARS->var[addr] = (uint8_t)uvalue;
        } else {
            ECL_VARS->var[addr] = (uint8_t)uvalue;
            ECL_VARS->var[(uint16_t)(addr + 1)] = (uint8_t)(uvalue >> 8);
        }
        break;
    case REGION_CHAR:
        EclWriteCharVar(addr, uvalue);
        break;
    case REGION_MEMORY:
        if (bytes == 1) {
            EclCode[addr] = (uint8_t)uvalue;
        } else {
            EclCode[addr] = (uint8_t)uvalue;
            EclCode[(uint16_t)(addr + 1)] = (uint8_t)(uvalue >> 8);
        }
        break;
    }
}

/*
 * EclReadVar   [$20cbc]
 * Reads a byte (size 0 or 1) or a word (size 2).  Some engine variables
 * are computed: a member detects magic, facing (4 steps in a dungeon) and
 * facing in 8 steps, flags of the square, wall ahead, position.
 */
int16_t EclReadVar(int16_t var, int16_t size)
{
    uint16_t addr = var;
    uint8_t bytes = (uint8_t)size > 1 ? 2 : 1;
    uint16_t result = 0;
    struct Player *pl;
    struct Effect *found;

    switch (EclVarRegion(addr)) {
    case REGION_GAME:
        switch (addr) {
        case VAR_DETECTS_MAGIC:
            for (pl = PartyList; pl != NULL; pl = pl->next) {
                if (FindEffect(pl, EF_DETECTING_MAGIC, &found))
                    break;
            }
            result = pl != NULL;
            break;
        case VAR_FACING:
            if (GameVars->dungeon_area == 0)
                result = PartyFacing;
            else
                result = PartyFacing >> 1;
            break;
        case VAR_FACING8:
            result = PartyFacing;
            break;
        case VAR_SQUARE_FLAGS:
            result = SquareFlagsHere;
            break;
        case VAR_WALL_AHEAD:
            result = WallAhead;
            break;
        case VAR_PARTY_X:
            result = PartyX;
            break;
        case VAR_PARTY_Y:
            result = PartyY;
            break;
        default:
            if (bytes == 1)
                result = ECL_VARS->var[addr];
            else
                result = ECL_VARS->var[addr] + (ECL_VARS->var[(uint16_t)(addr + 1)] << 8);
            break;
        }
        break;
    case REGION_CHAR:
        result = EclReadCharVar(addr, bytes);
        break;
    case REGION_MEMORY:
        if (bytes == 1)
            result = EclCode[addr];
        else
            result = EclCode[addr] + (EclCode[(uint16_t)(addr + 1)] << 8);
        break;
    }
    return (int16_t)result;
}

/*
 * EclWriteStringVar   [$20e64]
 * Stores a string into GameVars variables (from var on, NUL ended) or,
 * at $401, as the name of the current character: copied whole (sic), so
 * a text longer than 15 characters (INPUT STRING takes 40) runs over the
 * fields after the name; Champions and Death Knights of Krynn copy at
 * most 15 characters.  No script of the game writes $401.  A string into
 * the ECL memory is ignored (the Krynn games store it there too; no
 * script of the game does it).
 */
void EclWriteStringVar(int16_t var, char *text)
{
    uint16_t addr = var;
    int8_t region;
    uint8_t length;

    region = EclVarRegion(addr);
    length = (uint8_t)StrLength(text);
    switch (region) {
    case REGION_GAME:
        CopyBytes(text, &ECL_VARS->var[addr], length);
        ECL_VARS->var[(uint16_t)(addr + length)] = '\0';
        break;
    case REGION_CHAR:
        if (addr == CV_NAME) {
#ifdef POD_FIX_BUGS
            /* fix: at most the 15 characters of the name */
            if (length > (uint8_t)(sizeof(CurrentPlayer->name) - 1))
                length = (uint8_t)(sizeof(CurrentPlayer->name) - 1);
            CopyBytes(text, CurrentPlayer->name, length);
            CurrentPlayer->name[length] = '\0';
#else
            strcpy(CurrentPlayer->name, text);
#endif
        }
        break;
    }
}

/*
 * EclReadStringOperand   [$20ee0]
 * Unpacks a string operand of length bytes from the program into string
 * number string_no: every 3 bytes hold 4 characters of 6 bits; a zero
 * code is skipped.
 */
void EclReadStringOperand(int16_t length, int16_t string_no)
{
    uint8_t slot = (uint8_t)string_no;
    uint8_t bytes_read = 0;
    uint8_t phase = 1;            /* which of the 4 characters of a group */
    uint8_t cur = 0, prev;
    uint8_t code;
    char one[2];

    EclStrings[slot][0] = '\0';
    one[1] = '\0';
    while (bytes_read < (uint8_t)length) {
        if (phase < 4) {
            EclPC++;
            prev = cur;
            cur = EclCode[EclPC];
            bytes_read++;
        }
        switch (phase) {
        case 1: code = (cur >> 2) & 0x3f; break;
        case 2: code = ((uint8_t)(prev << 4) + (cur >> 4)) & 0x3f; break;
        case 3: code = ((uint8_t)(prev << 2) + (cur >> 6)) & 0x3f; break;
        case 4: code = cur & 0x3f; break;
        }
        if (phase < 4)
            phase++;
        else
            phase = 1;
        if (code != 0) {
            one[0] = DecodeEclChar(code);
            StrCat(EclStrings[slot], one);
        }
    }
    /* the last character of a complete group of 3 bytes */
    if (phase == 4) {
        code = cur & 0x3f;
        if (code != 0) {
            one[0] = DecodeEclChar(code);
            StrCat(EclStrings[slot], one);
        }
    }
}

/*
 * EclReadStringVar   [$2101c]
 * Copies a string variable (GameVars or ECL memory, NUL ended; $401 the
 * name of the current character) into string number string_no.
 */
void EclReadStringVar(int16_t string_no, int16_t var)
{
    uint8_t slot = (uint8_t)string_no;
    uint16_t addr = var;
    int8_t region;
    uint8_t i;
    char *text;

    region = EclVarRegion(addr);
    EclStrings[slot][0] = '\0';
    i = 0;
    switch (region) {
    case REGION_GAME:
        while (ECL_VARS->var[(uint16_t)(addr + i)] != 0) {
            text = FormatText(FmtAppendChar, EclStrings[slot], ECL_VARS->var[(uint16_t)(addr + i)]);
            strcpy(EclStrings[slot], text);
            i++;
        }
        break;
    case REGION_CHAR:
        if (addr == CV_NAME)
            strcpy(EclStrings[slot], CurrentPlayer->name);
        break;
    case REGION_MEMORY:
        while (EclCode[(uint16_t)(addr + i)] != 0) {
            text = FormatText(FmtAppendChar2, EclStrings[slot], EclCode[(uint16_t)(addr + i)]);
            strcpy(EclStrings[slot], text);
            i++;
        }
        break;
    }
}
