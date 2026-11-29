/* pod_manual.h - prototypes of the functions that have a readable name and
 * readable types.  tools/ghidra2c.py leaves these out of pod_protos.h. */
#ifndef POD_MANUAL_H
#define POD_MANUAL_H


WORD PlayerMemorizeMinutes(struct Player *pl);
void ComputeRestTime(UBYTE *result);
BYTE ItemHoldsSpells(struct Item *it);

#endif
