/* ecl_variables.h - module m20714 ($20714-$21160): variables and string
 * operands of the ECL interpreter.
 * Hand-written interface of src/ecl_variables.c. */
#ifndef POD_ECL_VARIABLES_H
#define POD_ECL_VARIABLES_H

/* the GameVars block seen as the ECL variables: variable n is var[n]
 * ($001-$400; var[0] is the byte before the saved block) */
struct EclVariables {
    uint8_t var[0x402];
};
#define ECL_VARS        ((struct EclVariables *)GameVars)
#define ECL_AREA_VARS   0x97    /* $97..$C8: variables of the current area */

#define ECL_STRING_SIZE 40      /* EclStrings: string operands */

int16_t MakeWord(int16_t lo, int16_t hi);
int8_t DecodeEclChar(int16_t code);
int8_t EclVarRegion(int16_t var);
int32_t PartyIndex(Player *pl);
int16_t EclReadCharVar(int16_t var, int16_t size);
void EclWriteVar(int16_t var, int16_t value, int16_t size);
int16_t EclReadVar(int16_t var, int16_t size);
void EclWriteStringVar(int16_t var, char *text);
void EclReadStringOperand(int16_t length, int16_t string_no);
void EclReadStringVar(int16_t string_no, int16_t var);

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

#endif
