/* starting_items.h - module m1fdf2 ($1FDF2-$2051A): spells and equipment
 * of a new character; reading ECL operands, starting and loading the ECL
 * program of an area.
 * Hand-written interface of src/starting_items.c. */
#ifndef POD_STARTING_ITEMS_H
#define POD_STARTING_ITEMS_H

/* the 20 bytes of an item from type on (as in ItemDataBlock) */
struct ItemTemplate {
    uint8_t type;
    uint8_t pad_01;
    uint8_t name_word[3];
    int8_t  bonus;
    int8_t  save_bonus;
    uint8_t readied;
    uint8_t ident_flags;
    uint8_t cursed;
    uint16_t weight;
    uint8_t quantity;
    uint8_t pad_0d;
    uint16_t value;
    uint8_t spell_slot[4];
};

void GrantStartingSpells(Player *pl);
void GiveStartingEquipment(Player *pl);
void RedrawView(void);
void StartingItemsStub(void);                   /* empty, unused */
void EclReadOperands(int16_t count);
int16_t EclEvalOperand(int16_t n);
void EclStartArea(void);
void LoadEclProgram(int16_t area);

#endif
