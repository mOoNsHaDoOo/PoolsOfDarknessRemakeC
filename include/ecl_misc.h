/* ecl_misc.h - module m2121e ($2121E-$2199C): menus of the ECL scripts,
 * COMPARE flags, GOSUB, one step forward, ROB, skipping a command after a
 * false IF, party speed range, DAMAGE message.
 * Hand-written interface of src/ecl_misc.c. */
#ifndef POD_ECL_MISC_H
#define POD_ECL_MISC_H

/* node of the GOSUB return stack (6 bytes, from EclStackPool) */
struct EclReturnNode {
    uint16_t pc;                           /* where RETURN goes back to */
    struct EclReturnNode *next;
};

int8_t EclHorizontalChoice(uint8_t *title, uint8_t *text, int16_t allow_esc, int16_t flags);
void EclListMenu(int32_t list, int32_t text, int16_t p3, int16_t p4, int16_t p5, int16_t p6,
                 Item *p7, int16_t p8, int32_t p9, int32_t p10, int32_t p11);
void SetStringCompareFlags(uint8_t *a, uint8_t *b);
void SetCompareFlags(int16_t a, int16_t b);
void EclPushReturn(int16_t n);
void StepPosition(void);
void RobMoney(int16_t percent, Player *pl);
void RobItems(int16_t chance, Player *pl);
void EclSkipCommand(void);
/* slowest_ptr: address of a uint8_t */
void PartySpeedRange(uint8_t *fastest, int32_t slowest_ptr);
void ShowDamage(int16_t damage, Player *pl);

#endif
