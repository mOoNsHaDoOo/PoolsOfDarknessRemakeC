/* read_monster_record.h - module m36598 ($36598-$36856): reading a monster
 * from the monster file.  Hand-written interface of src/read_monster_record.c. */
#ifndef POD_READ_MONSTER_RECORD_H
#define POD_READ_MONSTER_RECORD_H

#define MONSTER_BUFFER_SIZE  0x272
#define MONSTER_PACKED_END   0x269   /* the packed data is moved to end here */

/* An effect and an item as stored in the monster file: the fields of
 * Effect up to its next pointer, and of Item from type on (copied over
 * them, the same names). */
struct MonsterFileEffect {
    uint8_t type, pad;
    uint16_t duration;                /* byte order of the PC version (swapped on reading) */
    uint8_t param, call_on_remove;
};
struct MonsterFileItem {              /* Item from .type to the end */
    uint8_t type, pad;
    uint8_t name_word[3];
    int8_t bonus, save_bonus;
    uint8_t readied, ident_flags, cursed;
    uint16_t weight;                  /* PC byte order, like value */
    uint8_t quantity, pad_b;
    uint16_t value;
    uint8_t spell_slot[4];
};

/* The buffer of ReadMonsterRecord: the record as read (two bytes of
 * unpacked length, then the packed data), unpacked in place into a
 * Player followed by the counts and the lists of effects and items. */
union MonsterBuffer {
    struct {
        uint8_t length_high, length_low;  /* size of the unpacked record, high byte first */
        uint8_t packed[MONSTER_BUFFER_SIZE - 2];
    } file;
    struct {
        uint8_t player[0x194];
        uint8_t effect_count;
        uint8_t item_count;
        uint8_t lists[MONSTER_BUFFER_SIZE - 0x196];   /* effects, then items */
    } record;
    uint8_t raw[MONSTER_BUFFER_SIZE];
};

void ReadMonsterRecord(int16_t monster, int16_t new_items, Player *pl);

#endif
