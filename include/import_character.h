/* import_character.h - module m35fd8 ($35FD8-$36598): imported characters,
 * loading a character, writing a character to its .pc file.
 * Hand-written interface of src/import_character.c. */
#ifndef POD_IMPORT_CHARACTER_H
#define POD_IMPORT_CHARACTER_H

/* A character record of the import format (the layout of the earlier
 * games of the series), read by ReadImportCharacter and converted by
 * ConvertImportCharacter.  Only the fields the conversion uses are named
 * (the others are unused_*); each one is copied to the Player field of
 * the same name.  The pointers are those of the program that wrote the
 * file: next and turn are cleared after the copy. */
struct ImportRecord {
    char name[16];                    /* +$00 */
    struct AbilityScore ability[6];   /* +$10 */
    uint8_t exc_strength;             /* +$1C */
    uint8_t exc_strength_base;        /* +$1D */
    uint8_t unused_1e[0x4b];          /* +$1E */
    uint8_t study_prep_hours;         /* +$69 */
    uint8_t thac0_base;               /* +$6A */
    uint8_t race;                     /* +$6B 1-based (Player.race + 1) */
    uint8_t char_class;               /* +$6C */
    uint8_t cure_disease_uses;        /* +$6D */
    uint16_t age;                     /* +$6E */
    uint8_t hp_max;                   /* +$70 */
    uint8_t known_spells[15];         /* +$71 */
    uint8_t unused_80;                /* +$80 */
    uint8_t combat_size;              /* +$81 */
    uint8_t saving_throw[5];          /* +$82 */
    uint8_t movement_base;            /* +$87 */
    uint8_t highest_level;            /* +$88 */
    uint8_t dual_class_level;         /* +$89 */
    uint8_t unused_8a[2];             /* +$8A */
    uint8_t undead_type;              /* +$8C */
    uint8_t thief_skill[8];           /* +$8D */
    uint8_t unused_95;                /* +$95 */
    struct Effect *effects;           /* +$96 */
    uint8_t control;                  /* +$9A */
    uint8_t npc_share;                /* +$9B */
    uint8_t import_9c;                /* +$9C */
    uint8_t import_9d;                /* +$9D */
    uint8_t unused_9e[8];             /* +$9E */
    uint16_t coins[3];                /* +$A6 platinum, gems, jewelry */
    uint8_t level[7];                 /* +$AC (copied as 8 bytes, with level_former[0],
                                       *       which is copied again later) */
    uint8_t level_former[7];          /* +$B3 */
    uint8_t sex;                      /* +$BA */
    uint8_t alignment;                /* +$BB */
    uint8_t attacks_base[2];          /* +$BC */
    uint8_t damage_dice_base[2];      /* +$BE */
    uint8_t damage_sides_base[2];     /* +$C0 */
    int8_t damage_bonus_base[2];      /* +$C2 */
    uint8_t armor_class_base;         /* +$C4 */
    uint8_t str_bonus_applies;        /* +$C5 */
    uint8_t id;                       /* +$C6 */
    uint8_t unused_c7;                /* +$C7 */
    uint32_t experience;              /* +$C8 */
    uint8_t weapon_mask;              /* +$CC */
    uint8_t hp_base;                  /* +$CD */
    uint8_t spells_per_level[4][7];   /* +$CE rows: cleric, druid, unused, magic-user */
    uint16_t monster_xp;              /* +$EA */
    uint8_t unused_ec;                /* +$EC */
    uint8_t import_ed;                /* +$ED */
    uint8_t import_ee;                /* +$EE */
    uint8_t icon_head;                /* +$EF */
    uint8_t icon_body;                /* +$F0 */
    uint8_t icon_slot;                /* +$F1 */
    uint8_t icon_size;                /* +$F2 */
    uint8_t icon_colour[6];           /* +$F3 */
    uint8_t creature_flags;           /* +$F9 copied, then replaced: mammal */
    uint8_t creature_flags2;          /* +$FA copied, then replaced: person */
    uint8_t unused_fb;                /* +$FB */
    uint8_t item_count;               /* +$FC */
    uint8_t unused_fd;                /* +$FD */
    struct Item *items;               /* +$FE */
    uint8_t unused_102[0x34];         /* +$102 */
    uint8_t hands_used;               /* +$136 */
    int8_t save_bonus;                /* +$137 */
    uint16_t encumbrance;             /* +$138 */
    struct Player *next;              /* +$13A */
    struct CombatTurn *turn;          /* +$13E */
    uint8_t magic_resistance;         /* +$142 */
    uint8_t status;                   /* +$143 */
    uint8_t active;                   /* +$144 */
    uint8_t combat_side;              /* +$145 */
    uint8_t auto_control;             /* +$146 */
    uint8_t thac0;                    /* +$147 */
    uint8_t armor_class[2];           /* +$148 front, rear */
    uint8_t attacks[2];               /* +$14A */
    uint8_t damage_dice[2];           /* +$14C */
    uint8_t damage_sides[2];          /* +$14E */
    int8_t damage_bonus[2];           /* +$150 */
    uint8_t hp;                       /* +$152 */
    uint8_t movement;                 /* +$153 */
};

void ConvertImportCharacter(struct ImportRecord *rec, Player *pl);
/* AddCharacterMenu pushes two more words that LoadCharacter never reads */
void LoadCharacter(char *file_name, Player *pl);
int8_t WriteCharacterFile(int16_t file);
void SaveCharacter(Player *pl, char *file_name);

#endif
