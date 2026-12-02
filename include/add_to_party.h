/* add_to_party.h - module m3736c ($3736C-$37490): a character joins the
 * party; freeing menu lists; loading the vault.
 * Hand-written interface of src/add_to_party.c. */
#ifndef POD_ADD_TO_PARTY_H
#define POD_ADD_TO_PARTY_H

void AddToParty(Player *pl);
void FreeMenuPair(int16_t first_high, int16_t first_low, int16_t second_high);
void LoadVaultFile(void);

#endif
