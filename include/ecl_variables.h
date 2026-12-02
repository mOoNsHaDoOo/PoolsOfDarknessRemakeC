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
void EclWriteStringVar(int16_t var, uint8_t *text);
void EclReadStringOperand(int16_t length, int16_t string_no);
void EclReadStringVar(int16_t string_no, int16_t var);

#endif
