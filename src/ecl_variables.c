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

extern uint8_t GameMode;                  /* $75B12 */
extern int8_t  PartyX;                    /* $75F20 */
extern int8_t  PartyY;                    /* $75F21 */
extern uint8_t PartyFacing;               /* $75F22 */
extern uint8_t WallAhead;                 /* $75F23 */
extern uint8_t SquareFlagsHere;           /* $75F24 */
extern uint16_t CurrentWallSet;            /* $75F2C */
extern uint16_t EclPC;                     /* $76EA4 */
extern uint8_t *EclCode;                  /* $76EA6 */
extern char  EclStrings[][ECL_STRING_SIZE]; /* $76F6E: string operands */
extern uint8_t AreaViewMode;              /* $77432 */
extern uint8_t PartyMovedFlag;            /* $7743B: the party moved or turned */
extern uint8_t PrevGameMode;              /* $7743C */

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

/* character variables (EclReadCharVar), old Gold Box record offsets */
#define CV_NAME             0x401
#define CV_ABILITY          0x411       /* ..$41C: base, current of each */
#define CV_EXC_STR          0x41d
#define CV_EXC_STR_BASE     0x41e
#define CV_MEMORIZED        0x41f       /* ..$4AB */
#define CV_RACE             0x4ae
#define CV_CLASS            0x4af
#define CV_AGE              0x4b1       /* and $4B2 */
#define CV_HP_MAX           0x4b3
#define CV_MOVEMENT         0x538
#define CV_THIEF_SKILL      0x53c       /* ..$543 */
#define CV_MONEY            0x54c       /* ..$551: platinum, gems, jewelry */
#define CV_LEVEL            0x552       /* ..$558 */
#define CV_LEVEL_FORMER     0x559       /* ..$55F */
#define CV_SEX              0x567
#define CV_ALIGNMENT        0x568
#define CV_AC_BASE          0x571
#define CV_MAGIC_RES        0x5ec
#define CV_STATUS           0x5ee
#define CV_COMBAT_SIDE      0x5f0
#define CV_HP               0x5fd




/*
 * MakeWord   [$20714]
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
 */
int8_t EclVarRegion(int16_t var)
{
    uint16_t v = var;

    if (v >= 1 && v <= 0x400)
        return REGION_GAME;
    if (v >= 0x401 && v <= 0x800)
        return REGION_CHAR;
    if ((int32_t)v >= 0x8000 && (int32_t)v <= 0x9dff)
        return REGION_MEMORY;
    return REGION_NONE;
}

/*
 * PartyIndex   [$20794]
 * Position (0-based) of pl in the party list; the number of members when
 * it is not there.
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
    uint16_t v = var;

    if (v >= CV_MEMORIZED && v <= CV_MEMORIZED + 0x8c)
        return CurrentPlayer->memorized[v - CV_MEMORIZED];

    pl = CurrentPlayer;
    switch (v) {
    case CV_ABILITY + 0: case CV_ABILITY + 1: case CV_ABILITY + 2:
    case CV_ABILITY + 3: case CV_ABILITY + 4: case CV_ABILITY + 5:
    case CV_ABILITY + 6: case CV_ABILITY + 7: case CV_ABILITY + 8:
    case CV_ABILITY + 9: case CV_ABILITY + 10: case CV_ABILITY + 11:
        /* base and current value of each ability in turn */
        if ((v - CV_ABILITY) & 1)
            return pl->ability[(v - CV_ABILITY) >> 1].current;
        return pl->ability[(v - CV_ABILITY) >> 1].base;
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
        return pl->thief_skill[v - CV_THIEF_SKILL];
    case CV_MONEY + 0: case CV_MONEY + 1: case CV_MONEY + 2:
    case CV_MONEY + 3: case CV_MONEY + 4: case CV_MONEY + 5:
        switch ((v - CV_MONEY) >> 1) {
        case 0:  return (int16_t)pl->platinum;
        case 1:  return (int16_t)pl->gems;
        default: return (int16_t)pl->jewelry;
        }
    case CV_LEVEL + 0: case CV_LEVEL + 1: case CV_LEVEL + 2: case CV_LEVEL + 3:
    case CV_LEVEL + 4: case CV_LEVEL + 5: case CV_LEVEL + 6:
        return pl->level[v - CV_LEVEL];
    case CV_LEVEL_FORMER + 0: case CV_LEVEL_FORMER + 1: case CV_LEVEL_FORMER + 2:
    case CV_LEVEL_FORMER + 3: case CV_LEVEL_FORMER + 4: case CV_LEVEL_FORMER + 5:
    case CV_LEVEL_FORMER + 6:
        return pl->level_former[v - CV_LEVEL_FORMER];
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
    uint16_t v = var;
    uint16_t val = value;
    int8_t bytes = (uint8_t)size > 1 ? 2 : 1;
    int8_t done;

    switch (EclVarRegion(v)) {
    case REGION_GAME:
        switch (v) {
        case VAR_FACING:
            do {
                done = 1;
                switch (val) {
                case 0: PartyFacing = 0; break;
                case 1: PartyFacing = 2; break;
                case 2: PartyFacing = 4; break;
                case 3: PartyFacing = 6; break;
                default:
                    done = 0;
                    val -= 4;
                    break;
                }
            } while (done != 1);
            PartyMovedFlag = 1;
            break;
        case VAR_HIDE_COORDS:
            if (AreaViewMode && val != 0) {
                AreaViewMode = 0;
                RedrawView();
            }
            break;
        case VAR_DUNGEON:
            if (GameVars->dungeon_area != val) {
                AreaViewMode = 0;
                PrevGameMode = GameMode;
                if (val == 0) {
                    GameMode = GM_OVERLAND;
                    CurrentWallSet = 0;
                } else {
                    GameMode = GM_EXPLORE;
                }
            }
            break;
        case VAR_PARTY_X:
            PartyX = (int8_t)val;
            PartyMovedFlag = 1;
            break;
        case VAR_PARTY_Y:
            PartyY = (int8_t)val;
            PartyMovedFlag = 1;
            break;
        case VAR_AREA_STYLE:
            if (GameVars->area_style != val && val < 5) {
                if (val == 4)
                    LoadFrame(0);
                else
                    LoadFrame(val);
                GameVars->area_style = (uint8_t)val;
                RedrawScreen();
            }
            break;
        }
        if (bytes == 1) {
            ECL_VARS->var[v] = (uint8_t)val;
        } else {
            ECL_VARS->var[v] = (uint8_t)val;
            ECL_VARS->var[(uint16_t)(v + 1)] = (uint8_t)(val >> 8);
        }
        break;
    case REGION_CHAR:
        EclWriteCharVar(v, val);
        break;
    case REGION_MEMORY:
        if (bytes == 1) {
            EclCode[v] = (uint8_t)val;
        } else {
            EclCode[v] = (uint8_t)val;
            EclCode[(uint16_t)(v + 1)] = (uint8_t)(val >> 8);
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
    uint16_t v = var;
    uint8_t bytes = (uint8_t)size > 1 ? 2 : 1;
    uint16_t result = 0;
    struct Player *pl;
    uint8_t found[4];

    switch (EclVarRegion(v)) {
    case REGION_GAME:
        switch (v) {
        case VAR_DETECTS_MAGIC:
            for (pl = PartyList; pl != NULL; pl = pl->next) {
                if (FindEffect(pl, EF_DETECTING_MAGIC, found))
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
                result = ECL_VARS->var[v];
            else
                result = ECL_VARS->var[v] + (ECL_VARS->var[(uint16_t)(v + 1)] << 8);
            break;
        }
        break;
    case REGION_CHAR:
        result = EclReadCharVar(v, bytes);
        break;
    case REGION_MEMORY:
        if (bytes == 1)
            result = EclCode[v];
        else
            result = EclCode[v] + (EclCode[(uint16_t)(v + 1)] << 8);
        break;
    }
    return (int16_t)result;
}

/*
 * EclWriteStringVar   [$20e64]
 * Stores a string into GameVars variables (from var on, NUL ended) or,
 * at $401, as the name of the current character.
 */
void EclWriteStringVar(int16_t var, uint8_t *text)
{
    uint16_t v = var;
    int8_t region;
    uint8_t length;

    region = EclVarRegion(v);
    length = (uint8_t)StrLength((int32_t)text);
    switch (region) {
    case REGION_GAME:
        CopyBytes((Player *)text, (Player *)&ECL_VARS->var[v], length);
        ECL_VARS->var[(uint16_t)(v + length)] = '\0';
        break;
    case REGION_CHAR:
        if (v == CV_NAME)
            strcpy(CurrentPlayer->name, (char *)text);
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
    uint8_t n = (uint8_t)string_no;
    uint8_t bytes_read = 0;
    uint8_t phase = 1;            /* which of the 4 characters of a group */
    uint8_t cur = 0, prev;
    uint8_t code;
    char one[2];

    EclStrings[n][0] = '\0';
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
            StrCat((int32_t)EclStrings[n], (int32_t)one);
        }
    }
    /* the last character of a complete group of 3 bytes */
    if (phase == 4) {
        code = cur & 0x3f;
        if (code != 0) {
            one[0] = DecodeEclChar(code);
            StrCat((int32_t)EclStrings[n], (int32_t)one);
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
    uint8_t n = (uint8_t)string_no;
    uint16_t v = var;
    int8_t region;
    uint8_t i;
    int32_t text;

    region = EclVarRegion(v);
    EclStrings[n][0] = '\0';
    i = 0;
    switch (region) {
    case REGION_GAME:
        while (ECL_VARS->var[(uint16_t)(v + i)] != 0) {
            text = FormatText((int32_t)FmtAppendChar, EclStrings[n], ECL_VARS->var[(uint16_t)(v + i)]);
            strcpy(EclStrings[n], (char *)text);
            i++;
        }
        break;
    case REGION_CHAR:
        if (v == CV_NAME)
            strcpy(EclStrings[n], CurrentPlayer->name);
        break;
    case REGION_MEMORY:
        while (EclCode[(uint16_t)(v + i)] != 0) {
            text = FormatText((int32_t)FmtAppendChar2, EclStrings[n], EclCode[(uint16_t)(v + i)]);
            strcpy(EclStrings[n], (char *)text);
            i++;
        }
        break;
    }
}
