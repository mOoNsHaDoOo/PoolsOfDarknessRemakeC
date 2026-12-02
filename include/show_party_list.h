/* show_party_list.h - module m28cbc ($28CBC-$28FD4): the party list.
 * Hand-written interface of src/show_party_list.c. */
#ifndef POD_SHOW_PARTY_LIST_H
#define POD_SHOW_PARTY_LIST_H

void PrintPartyRow(struct Player *pl, int16_t highlight);
void ShowPartyList(struct Player *selected);

#endif
