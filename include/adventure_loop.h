/* adventure_loop.h - module m2fdfa ($2FDFA-$3060A): the ECL interpreter
 * loop and dispatcher, entering an area, the main loop of the adventure;
 * ECL commands PARTY STRENGTH, PARTY SURPRISE, LOAD PIECES, JOURNAL ENTRY.
 * Hand-written interface of src/adventure_loop.c. */
#ifndef POD_ADVENTURE_LOOP_H
#define POD_ADVENTURE_LOOP_H

void EclDispatch(void);
void RunEcl(int16_t start_pc);
void EnterArea(void);
void AdventureLoop(void);
void EclPartyStrength(void);
void EclPartySurprise(void);
void EclLoadPieces(void);
void EclJournalEntry(void);

#endif
