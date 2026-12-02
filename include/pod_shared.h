/* pod_shared.h - records shared by several hand-written modules.
 *
 * Every structure here was first described, field by field, in more
 * than one module header; they were brought together so that each tag
 * has one definition and one set of field names.  Offsets are given in
 * the comments; all of them were checked against the original code.
 */
#ifndef POD_SHARED_H
#define POD_SHARED_H

#include "pod_stdint.h"

struct Player;

/* ------------------------------------------------------------------ */
/* combat map                                                          */
/* ------------------------------------------------------------------ */

#define MAP_WIDTH        50             /* combat map: 50 x 25 cells */
#define MAP_HEIGHT       25
#define COMBATANT_SLOTS  60             /* entries of Combatants after the map */

/* the combat map; Combatants.map points to it */
struct CombatMap {
    uint16_t unk_00;                    /* +$00 */
    int16_t  view_x;                    /* +$02 map column at the left of the view */
    int16_t  view_y;                    /* +$04 map row at the top of the view */
    uint8_t  cursor_mark;               /* +$06 draw the aim mark on the cursor cells */
    uint8_t  cursor_shape;              /* +$07 shape (size) of the cursor */
    uint8_t  sight_through;             /* +$08 nothing blocks the lines of sight
                                         *      (FindInArea finds everyone) */
    uint8_t  cell[MAP_HEIGHT][MAP_WIDTH]; /* +$09 terrain code of every cell */
};

/* Combatants ($75E2A): the map, then the combatants; combatant number n
 * (1..) is combatant[n - 1] */
struct CombatantTable {
    struct CombatMap *map;              /* +$00 */
    struct Player *combatant[COMBATANT_SLOTS]; /* +$04 */
};

/* the same table seen as an array: [0].map, [n].pl for combatant n */
union CombatantSlot {
    struct CombatMap *map;
    struct Player *pl;
};

/* CombatantPos[n] ($76A4A): where combatant n stands */
struct CombatPos {
    int16_t  x;                         /* +$00 map cell (the low byte is used) */
    int16_t  y;                         /* +$02 */
    uint8_t  unk_04;                    /* +$04 */
    uint8_t  shape;                     /* +$05 shape/size on the map (0: not drawn) */
};

/* Bodies[1..8] ($768F6): the dead lying on the combat map */
struct Body {
    struct Player *pl;                  /* +$00 */
    int16_t  x;                         /* +$04 */
    int16_t  y;                         /* +$06 */
    uint8_t  cell;                      /* +$08 terrain code under the body */
    uint8_t  pad_09;
};

/* a cloud spell (stinking cloud, cloudkill) on the combat map */
struct Cloud {
    struct Player *caster;              /* +$00 */
    struct Cloud *next;                 /* +$04 */
    uint8_t  cell[10];                  /* +$08 [1..9] terrain code under each part */
    uint8_t  present[10];               /* +$12 [1..9] the part is on the map */
    int8_t   x, y;                      /* +$1C centre */
    int8_t   duration;                  /* +$1E rounds left; -1: to be dispelled */
    uint8_t  caster_level;              /* +$1F */
    uint8_t  kind;                      /* +$20 cell code drawn for the cloud */
    uint8_t  pad_21;
};

/* one entry of the list built by FindInArea (AreaFound) */
struct AreaHit {
    uint8_t  combatant;                 /* +$00 combatant number */
    uint8_t  distance;                  /* +$01 length of the line of sight (half squares) */
    uint8_t  facing;                    /* +$02 direction from the origin */
    uint8_t  unused;
};

/* a straight line walked cell by cell on the map (LineInit / LineStep) */
struct MapLine {
    int16_t  x0, y0;                    /* +$00 start */
    int16_t  x1, y1;                    /* +$04 end */
    int16_t  work[3];                   /* +$08 */
    int16_t  x, y;                      /* +$0E current cell */
    int16_t  work2[2];                  /* +$12 */
    uint8_t  steps;                     /* +$16 length so far (half squares) */
    uint8_t  dir;                       /* +$17 direction of the last step */
};

/* ------------------------------------------------------------------ */
/* memory pools                                                        */
/* ------------------------------------------------------------------ */

struct MemPool {
    int16_t  blocks;                    /* +$00 number of blocks */
    int16_t  block_size;                /* +$02 size of a block */
    uint8_t *base;                      /* +$04 the first block */
    uint8_t  used[1];                   /* +$08 bitmap, (blocks + 7) / 8 bytes */
};

/* ------------------------------------------------------------------ */
/* pictures and lists                                                  */
/* ------------------------------------------------------------------ */

/* PictureSlots[16] ($74D88): the pictures loaded from the glib files */
struct PictureSlot {
    int16_t  resource;                  /* +$00 resource group (-1: free) */
    int16_t  entry;                     /* +$02 entry of the glib shown (palette) */
    int16_t  unused;
};

/* a scrolling list of entries (ListBoxRun) */
struct ListBox {
    int16_t  top;                       /* +$00 first row, in quarters of a row */
    int16_t  left;                      /* +$02 first column, in quarters */
    int16_t  lines;                     /* +$04 lines shown */
    int16_t  width;                     /* +$06 columns */
    int16_t  scroll_bar;                /* +$08 1 page buttons, 2 slider */
    int16_t  first;                     /* +$0A entry on the first line */
    int16_t  selected;                  /* +$0C entry highlighted */
    int16_t  gadget;                    /* +$0E gadget number of the list */
    /* +$10: text of entry n (n = -1: the one after the entry asked last),
     * 0 past the end; *disabled is set for an entry that cannot be chosen */
    int32_t  (*get_entry)(int16_t n, uint8_t *disabled);
    int8_t   (*activate)(void);         /* +$14 the selected entry is clicked again */
    void     (*on_change)(void);        /* +$18 the selection changed (or NULL) */
};

/* ------------------------------------------------------------------ */
/* character creation tables                                           */
/* ------------------------------------------------------------------ */

/* RaceAbilityLimits[race] ($71040) */
struct RaceLimits {
    uint8_t  str_min[2];                /* by sex */
    uint8_t  str_max[2];
    uint8_t  exc_str_max[2];            /* exceptional strength 18/xx */
    uint8_t  int_min, int_max;
    uint8_t  wis_min, wis_max;
    uint8_t  dex_min, dex_max;
    uint8_t  con_min, con_max;
    uint8_t  cha_min, cha_max;
};

/* RaceLevelLimits[race] ($71BA0) */
struct RaceMaxLevels {
    uint8_t  max_level[7];              /* by class (CL_*) */
};

/* RaceClassLists[race] ($710A0) */
struct RaceClasses {
    uint8_t  count;
    uint8_t  cls[13];                   /* Player.char_class */
};

/* ClassMinAbilities[class] ($711D8) */
struct ClassMinimums {
    uint8_t  ability[6];                /* AB_* */
};

/* ClassAlignmentTable[class] ($7123E) */
struct ClassAlignments {
    uint8_t  count;
    uint8_t  alignment[11];
};

/* ClassThac0Table[class] ($71DE0) */
struct ClassThac0 {
    uint8_t  level[22];
};

/* the three coin counts starting at Player.platinum */
struct PlayerCoins {
    uint16_t amount[3];
};

#endif /* POD_SHARED_H */
