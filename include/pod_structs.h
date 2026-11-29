/* pod_structs.h - data structures of Pools of Darkness (Amiga).
 *
 * Reconstructed from how the code uses them; offsets are verified against
 * the original machine code (see docs/STRUCTURES.md).  Fields that are not
 * understood yet are kept as byte arrays named after their offset, so the
 * layout always matches the original exactly.
 */
#ifndef POD_STRUCTS_H
#define POD_STRUCTS_H

/* Spell descriptor: SpellTable[] in the DATA hunk ($72726), 16 bytes each */
struct SpellInfo {
    UBYTE spell_class;          /* +$00 0 = cleric, 1 = druid, 2 = magic-user ... */
    UBYTE spell_level;          /* +$01 1..9; memorizing costs 15 min per level */
    UBYTE unk_02[14];
};

/* An item carried by a character (linked list, see Player.items) */
struct Item {
    UBYTE unk_00[0x2a];
    struct Item *next;          /* +$2A next item of the same owner */
    UBYTE unk_2e;               /* +$2E 'I' = item container (spell holder) */
    UBYTE unk_2f[0x0f];
    UBYTE spell_slot[4];        /* +$3E [1..3]: spell id | $80 = being scribed */
    struct Item *contents;      /* +$42 next item inside a container */
};

/* A party member (player character).  The party is a linked list starting
 * at PartyList; CurrentPlayer is the selected member. */
struct Player {
    struct Player *next;        /* +$00 next party member */
    UBYTE unk_04[4];
    struct Item *items;         /* +$08 carried items */
    UBYTE unk_0c[0x0c];
    char  name[0x34];           /* +$18 character name (NUL terminated) */
    UBYTE unk_4c[0x32];
    UBYTE rest_flag;            /* +$7E 0, 4 or 6: what resting must do */
    UBYTE unk_7f[0x4d];
    UBYTE spellbook[0x8d];      /* +$CC spell id | $80 = selected to memorize */
    UBYTE unk_159[0x2b];
    UBYTE can_memorize;         /* +$184 non zero: memorizes spells when resting */
};

#endif
