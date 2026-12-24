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

#ifndef POD_STRUCTS_H          /* there they are typedefs already */
struct Player;
struct TextLine;
#endif

/* sizes of the records, as the original code counts them.  The host
 * structures are larger (pointers of 8 bytes): there these sizes are the
 * ones in memory; the files are read and written with the record
 * converters (pod_records.h) */
#ifdef POD_HOST
#define EFFECT_SIZE      ((int16_t)sizeof(struct Effect))
#define TEXT_LINE_SIZE   ((int16_t)sizeof(struct TextLine))
#define ITEM_SIZE        ((int16_t)sizeof(struct Item))
#define PLAYER_SIZE      ((int16_t)sizeof(struct Player))
#else
#define EFFECT_SIZE      0x0a           /* struct Effect */
#define TEXT_LINE_SIZE   0x2e           /* struct TextLine */
#define ITEM_SIZE        0x46           /* struct Item */
#define PLAYER_SIZE      0x194          /* struct Player (also on disk) */
#endif
#define ITEM_DISK_SIZE   0x14           /* an item in files (character, vault): from
                                         * Item.type to the end */

/* ------------------------------------------------------------------ */
/* combat map                                                          */
/* ------------------------------------------------------------------ */

#define MAP_WIDTH        50             /* combat map: 50 x 25 cells */
#define MAP_HEIGHT       25
#define COMBATANT_SLOTS  60             /* entries of Combatants after the map */

/* the combat map; Combatants.map points to it */
struct CombatMap {
    uint16_t unused_00;                 /* +$00 never read by the code */
    int16_t  view_x;                    /* +$02 map column at the left of the view */
    int16_t  view_y;                    /* +$04 map row at the top of the view */
    uint8_t  cursor_mark;               /* +$06 draw the aim mark on the cursor cells */
    uint8_t  cursor_shape;              /* +$07 shape (size) of the cursor */
    uint8_t  sight_through;             /* +$08 nothing blocks the lines of sight
                                         *      (FindInArea finds everyone) */
    uint8_t  cell[MAP_HEIGHT][MAP_WIDTH]; /* +$09 terrain code of every cell */
};

/* Combatants ($75E2A): the map, then the combatants; combatant number n
 * (1.., as CombatantPos, the occupancy map and the FindInArea results
 * count them) is combatant[n - 1], i.e. COMBATANT(n) */
struct CombatantTable {
    struct CombatMap *map;              /* +$00 */
    struct Player *combatant[COMBATANT_SLOTS]; /* +$04 [n - 1]: combatant n (NULL: none) */
};

extern struct CombatantTable Combatants;    /* $75E2A */
#define COMBATANT(n)     (Combatants.combatant[(n) - 1])
/* the n-th (from 1) combatant found by CombatantsNear (NearCombatants) */
#define NEAR_COMBATANT(n)  COMBATANT(NearCombatants[(n) - 1])

/* CombatOccupancy[y][x] ($7641A): number of the combatant standing on each
 * cell of the combat map (0: nobody) */
extern uint8_t CombatOccupancy[MAP_HEIGHT][MAP_WIDTH];   /* $7641A */

/* CombatTileInfo[code] ($71C3A): the terrain of a combat map cell */
struct CombatTile {
    uint8_t  move_cost;                 /* +$00 movement points per half square; $FF impassable */
    uint8_t  eye_level;                 /* +$01 height of the eyes of who stands there */
    uint8_t  obstacle;                  /* +$02 height of what stands there (blocks the sight) */
    uint8_t  kind;                      /* +$03 kind of ground ($25 open ground), also the
                                         *      frame of its tile (pictures: + 1, icons: + $F) */
};

extern struct CombatTile CombatTileInfo[];  /* $71C3A one per terrain code */

/* CombatantPos[n] ($7629C, n = 0..60): where combatant n stands */
struct CombatPos {
    int16_t  x;                         /* +$00 map cell (the low byte is used) */
    int16_t  y;                         /* +$02 */
    uint8_t  index;                     /* +$04 n itself (set by PlaceCombatants, never read) */
    uint8_t  shape;                     /* +$05 shape/size on the map (0: not on the map) */
};

extern struct CombatPos CombatantPos[];     /* $7629C */

/* Bodies[1..8] ($768F6): the dead and petrified lying on the combat map
 * (placed by PlaceCombatants and when a combatant falls) */
struct Body {
    struct Player *pl;                  /* +$00 the fallen combatant (NULL: entry free) */
    int16_t  x;                         /* +$04 map cell */
    int16_t  y;                         /* +$06 */
    uint8_t  cell;                      /* +$08 code of the cell under the body (clouds
                                         *      included), put back when it is removed */
    uint8_t  pad_09;
};

/* a cloud spell (stinking cloud, cloudkill) on the combat map */
struct Cloud {
    struct Player *caster;              /* +$00 set by SpellCreateCloud, never read */
    struct Cloud *next;                 /* +$04 next cloud of CloudList */
    uint8_t  cell[10];                  /* +$08 [1..9] terrain code under each part */
    uint8_t  present[10];               /* +$12 [1..9] the part is on the map */
    int8_t   x, y;                      /* +$1C map cell of the centre (part 0) */
    int8_t   duration;                  /* +$1E rounds left; CLOUD_DISPELLED */
    uint8_t  caster_level;              /* +$1F level of the caster (duration, dispel
                                         *      roll) */
    uint8_t  kind;                      /* +$20 cell code put on the map: CLOUD_STINKING,
                                         *      CLOUD_CLOUDKILL or CLOUD_BLADE_BARRIER */
    uint8_t  pad_21;
};

#define CLOUD_DISPELLED  (-1)          /* Cloud.duration: gone at the next ageing */

extern struct Cloud *CloudList;             /* $75B8E the clouds on the combat map */

/* one entry of the list built by FindInArea (AreaFound) */
struct AreaHit {
    uint8_t  combatant;                 /* +$00 combatant number */
    uint8_t  distance;                  /* +$01 length of the line of sight (half squares) */
    uint8_t  facing;                    /* +$02 the facing asked for, or (any facing) the
                                         *      first direction whose arc holds it */
    uint8_t  unused;                    /* +$03 never used */
};

/* the square aimed at by a spell or a breath (TargetX, TargetY), then
 * SpellTargetCount and AreaSpell ($76C52, $76C53), then the combatants
 * FindInArea found: AreaFound[0 .. AreaCount - 1].  (The original code
 * indexes the list from 1 with the base folded to $76C50.) */
extern int8_t TargetX;                      /* $76C50 map column */
extern int8_t TargetY;                      /* $76C51 map row */
extern struct AreaHit AreaFound[];          /* $76C54 */

/* AreaTargetGrid (DATA $76E68) points to 37 x 37 words: worth of each
 * centre -18..18 around the centre of the spell (CombatSpellTargets) */
struct AreaGridColumn {
    int16_t worth[37];
};

extern struct AreaGridColumn *AreaTargetGrid;   /* $76E68 */

/* a target chosen on the combat map ($A bytes, cleared when none): by the
 * player with AimCursor / the target menu, or by the computer
 * (CombatSpellTargets fills the first three fields) */
struct TargetSel {
    struct Player *target;              /* +0 combatant aimed at (NULL: a square) */
    int16_t x;                          /* +4 square aimed at */
    int16_t y;                          /* +6 */
    int16_t unused_8;                   /* +8 never read */
};

/* A line from (x0, y0) to (x1, y1) on the combat map, walked one cell at
 * a time by LineStep (LineInit, LineInitPoints, LineStep, TraceLineCells) */
struct Line {
    int16_t x0, y0;                   /* +$00 start */
    int16_t x1, y1;                   /* +$04 end */
    int16_t error;                    /* +$08 accumulated error (twice the deltas) */
    int16_t dx, dy;                   /* +$0A absolute deltas */
    int16_t x, y;                     /* +$0E current cell */
    int16_t step_x, step_y;           /* +$12 -1, 0 or 1 */
    uint8_t length;                   /* +$16 length so far (half squares): 2 per straight step, 3
                                         per diagonal */
    uint8_t direction;                /* +$17 direction of the last step (0..7, 8 none) */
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

/* the pools of the effect and combat records (InitEffectPool, InitCloudPool,
 * InitCombatTurnPool) */
extern struct MemPool CloudPool;            /* $75B92 struct Cloud */
extern struct MemPool CombatTurnPool;       /* $75F30 struct CombatTurn */
extern struct MemPool EffectPool;           /* $775A2 struct Effect */

/* ------------------------------------------------------------------ */
/* items                                                               */
/* ------------------------------------------------------------------ */

/* A record of ITEM.DAT (20 bytes): the part of an Item from Item.type
 * on; the treasure and shop commands and the starting equipment copy it
 * there.  ItemDataBlock holds ITEM_RECORDS of them; the file fills them
 * from record 1 on. */
struct ItemRecord {
    uint8_t  type;                      /* +$00 Item.type; $FF (NO_ITEM): empty record */
    uint8_t  pad_01;
    uint8_t  name_word[3];              /* +$02 Item.name_word */
    int8_t   bonus;                     /* +$05 Item.bonus */
    int8_t   save_bonus;                /* +$06 Item.save_bonus */
    uint8_t  readied;                   /* +$07 Item.readied */
    uint8_t  ident_flags;               /* +$08 Item.ident_flags */
    uint8_t  cursed;                    /* +$09 Item.cursed */
    uint16_t weight;                    /* +$0A Item.weight */
    uint8_t  quantity;                  /* +$0C Item.quantity */
    uint8_t  pad_0d;
    uint16_t value;                     /* +$0E Item.value */
    uint8_t  spell_slot[4];             /* +$10 Item.spell_slot */
};

/* ------------------------------------------------------------------ */
/* ECL scripts                                                         */
/* ------------------------------------------------------------------ */

/* a node of the GOSUB return stack (6 bytes, from EclStackPool) */
struct EclReturn {
    uint16_t return_pc;                 /* +$00 where RETURN goes back to */
    struct EclReturn *next;             /* +$02 the node below */
};

/* the marks set while the journal word check runs (JournalAnswers[5],
 * $77924; cleared at the start of the check); the game quits unless
 * marks 1..3 are set */
#define JA_UNUSED    0                  /* only cleared */
#define JA_ASKING    1                  /* a question was chosen */
#define JA_ANSWERED  2                  /* the player typed an answer */
#define JA_CHECKING  3                  /* the tries are over */
#define JA_CHECKED   4                  /* the answer was compared */
#define JA_MARKS     5

/* ------------------------------------------------------------------ */
/* time and rest                                                       */
/* ------------------------------------------------------------------ */

/* units of time (index of the clock and rest time arrays) */
enum { TU_FRACTION, TU_MINUTES, TU_TENS, TU_HOURS, TU_DAYS, TU_MONTHS, TU_YEARS, TU_COUNT };

/* the rest time of the camp menu (RestTimeField, $757B2; RestMinutes ...
 * are names of its words) */
struct RestTime {
    uint16_t unit[TU_COUNT];            /* +$00 count of each unit (TU_*) */
};

/* studying while resting (StudyState, $75B81) */
struct StudyState {
    uint8_t  year_passed;               /* +$00 a party member has aged a year
                                         *      (CarryTimeUnits, haste) */
    uint8_t  delay[8];                  /* +$01 [n - 1] for party member n: rest steps
                                         *      before their next spell is learned */
};

/* ------------------------------------------------------------------ */
/* pictures and lists                                                  */
/* ------------------------------------------------------------------ */

/* PictureSlots[16] ($74D88): the pictures loaded from the glib files */
struct PictureSlot {
    int16_t  resource;                  /* +$00 resource group (-1: free) */
    int16_t  entry;                     /* +$02 entry of the glib drawn and whose palette
                                         *      is used (-1: empty picture) */
    int16_t  unused;                    /* +$04 never used */
};

/* what LoadPicFile tells its caller about the picture (EventPicture,
 * $77434) */
struct PicInfo {
    uint8_t  frames;                    /* +$00 frames of the animation (the backdrop not
                                         *      counted) */
    uint8_t  has_backdrop;              /* +$01 the PIC file of TextPic2: frame 1 is the
                                         *      backdrop (set by LoadPicFile, never read) */
    struct PictureSlot *picture;        /* +$02 the picture loaded */
};

/* the converter registered with a library signature (LibConverters):
 * prepares a loaded archive; (group, offset of the entry in the group,
 * size), returns the new size of the entry, < 0 on failure */
typedef int32_t (*GlibConverter)(int16_t group, int32_t offset, int32_t size);

/* what TryLoadFile and LoadFromDisk do with the open file: (file handle,
 * full path), non zero when done.  The callbacks return a byte, a word or
 * a long: only the low byte is tested (FUNCTION_AS turns those into a
 * FileCallback) */
typedef int8_t (*FileCallback)(int16_t file, char *path);

/* pictures of the combat map */
extern struct PictureSlot *CombatTilesetPic;    /* $75CF4 tiles of the terrain */
extern struct PictureSlot *CombatIconPic;       /* $77942 icons of the combatants, then the
                                                   missiles */

/* a scrolling list of entries (list_box.c) */
struct ListBox {
    int16_t  top;                       /* +$00 top row, virtual units from VIRTUAL_ORIGIN
                                         *      (4 per text row) */
    int16_t  left;                      /* +$02 left column, virtual units (4 per text column) */
    int16_t  lines;                     /* +$04 lines shown */
    int16_t  width;                     /* +$06 text columns */
    int16_t  scroll_bar;                /* +$08 0 none, 1 page buttons, 2 slider */
    int16_t  first;                     /* +$0A entry on the first line */
    int16_t  selected;                  /* +$0C entry highlighted */
    int16_t  gadget;                    /* +$0E gadget number of the list (its scroll bar
                                         *      gadgets follow) */
    /* +$10: entry n (n = -1: the one after the entry asked last), NULL
     * past the end; *disabled is set for an entry that cannot be chosen */
    struct TextLine *(*get_entry)(int16_t n, uint8_t *disabled);
    int32_t  (*activate)(void);         /* +$14 the selected entry is clicked again */
    void     (*on_change)(void);        /* +$18 the selection changed (or NULL) */
};

/* a mouse pointer picture: the custom pointer made from an image
 * (CustomPointerImage, DATA $750A2, $204 bytes, SetPointerFromImage), given
 * to SetPointerImage, which takes the hot spot and the first 16 words of the
 * first two colour planes */
struct PointerPicture {
    int8_t   hot_y, hot_x;              /* +$000 hot spot: origin of the image (negated
                                         *      into the sprite offset) */
    uint8_t  height, width;             /* +$002 rows, pixels (never read) */
    uint8_t  image[0x100];              /* +$004 the mask of the image (all its planes on
                                         *      a 256-colour screen); never read */
    uint16_t planes[4][0x20];           /* +$104 colour planes */
};

/* ------------------------------------------------------------------ */
/* character creation tables                                           */
/* ------------------------------------------------------------------ */

/* RaceAbilityLimits[race] ($71040) */
struct RaceLimits {
    uint8_t  str_min[2];                /* +$00 by sex; the other scores are the same for
                                         *      both sexes */
    uint8_t  str_max[2];                /* +$02 */
    uint8_t  exc_str_max[2];            /* +$04 exceptional strength 18/xx */
    uint8_t  int_min, int_max;          /* +$06 */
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
    uint8_t  count;                     /* entries used in cls */
    uint8_t  cls[13];                   /* Player.char_class values allowed */
};

/* ClassMinAbilities[class] ($711D8): least score of each ability for
 * the class; 9 or more marks an ability the class needs */
struct ClassMinimums {
    uint8_t  ability[6];                /* AB_* */
};

extern struct ClassMinimums ClassMinAbilities[];    /* $711D8 by class (CL_*) */
/* the minimum of the character's class for an ability */
#define CLASS_MIN(pl, ab)  (ClassMinAbilities[(int8_t)(pl)->char_class].ability[ab])

/* XpTable[class] ($7132C): experience needed for each level */
struct ClassExperience {
    int32_t  for_level[12];             /* [level]: experience needed to reach it (up
                                         *      to level 11, ExperienceForLevel) */
};

extern struct ClassExperience XpTable[];    /* $7132C by class (CL_*) */

/* spells a caster can memorize at one class level: one byte per spell
 * level 1..9 (a row of SpellSlotTable) */
struct SpellSlots {
    uint8_t  per_spell_level[9];
};

#define CLASS_LEVELS_MAX 29             /* rows of each table of SpellSlotTable */

/* SpellSlotTable[table][level - 1] ($7147C): one table per casting class
 * (ClassSpellTable gives the table of a class) */
extern struct SpellSlots SpellSlotTable[][CLASS_LEVELS_MAX];   /* $7147C */

/* ClassAlignmentTable[class] ($7123E) */
struct ClassAlignments {
    uint8_t  count;                     /* entries used in alignment */
    uint8_t  alignment[11];             /* Player.alignment values allowed */
};

/* ClassThac0Table[class] ($71DE0) */
struct ClassThac0 {
    uint8_t  by_level[22];              /* encoded THAC0 (60 - THAC0) at each level */
};

/* the three coin counts starting at Player.platinum */
struct PlayerCoins {
    uint16_t amount[3];                 /* platinum, gems, jewelry */
};

/* ------------------------------------------------------------------ */
/* music driver (modules m5a8d4 voices, m5bb32, m5bcb0)                */
/* ------------------------------------------------------------------ */

/* a point of a volume envelope: the level is reached after time ticks */
struct SndEnvPoint {
    uint16_t time;                      /* +$00 duration of the segment */
    uint16_t level;                     /* +$02 0..$8000 */
};

/* a sample of an instrument; next is the same sound one octave lower */
struct SndSample {
    struct SndSample *next;             /* +$00 */
    uint8_t *data;                      /* +$04 waveform (chip memory) */
    uint32_t length;                    /* +$08 played once */
    uint32_t loop_length;               /* +$0C looped after it (follows length in data) */
};

struct SndInstrument {
    struct SndSample *sample;           /* +$00 highest octave first */
    struct SndEnvPoint *attack;         /* +$04 envelope from note on */
    struct SndEnvPoint *release;        /* +$08 envelope from note off */
    uint16_t attack_points;             /* +$0C points of the attack envelope */
    uint16_t release_points;            /* +$0E points of the release envelope */
    uint16_t sustain_level;             /* +$10 level without an attack envelope */
    int16_t  fine_tune;                 /* +$12 in 1/24 of a semitone */
};

/* a MIDI channel of the music (SndChannels[16]) or of the sound
 * effects (SndSfxChannel, number 16) */
struct SndChannel {
    struct SndInstrument **program;     /* +$00 slot of the program table */
    uint8_t  rpn_msb;                   /* +$04 registered parameter number */
    uint8_t  rpn_lsb;                   /* +$05 (0/0: pitch bend range) */
    uint16_t glide_time;                /* +$06 portamento time (controllers 5/37) */
    uint16_t bend;                      /* +$08 pitch wheel, $2000 = centre */
    int16_t  bend_offset;               /* +$0A pitch offset, 1/256 semitone */
    uint8_t  bend_range;                /* +$0C semitones */
    uint8_t  volume;                    /* +$0D 0..$80 (bit 7: full volume) */
    uint8_t  voices;                    /* +$0E voices playing for it */
    uint8_t  number;                    /* +$0F 0..15, 16: sound effects */
    uint8_t  flags;                     /* +$10 SCF_* */
    uint8_t  last_note;                 /* +$11 $FF: none */
    uint8_t  unused_12[2];              /* +$12 never read by the code */
};

#define SCF_PAIR_12    0x01             /* voices on audio channels 1/2 (pan) */
#define SCF_MONO       0x02             /* mono mode (controllers 126/127) */
#define SCF_GLIDE      0x04             /* portamento pedal (controller 65) */
#define SCF_SUSTAIN    0x08             /* sustain pedal (controller 64) */
#define SCF_UNUSED_10  0x10             /* cleared on reset, never set */
#define SCF_CHANGED    0x80             /* volume/pitch changed this tick */

/* voice states (SndVoice.state), the envelope runs from START down */
#define SVS_FREE           0
#define SVS_DONE           1            /* released: free the voice */
#define SVS_RELEASE        2            /* release envelope running */
#define SVS_RELEASE_START  3            /* note off: start the release */
#define SVS_SUSTAIN        4            /* attack over, level held */
#define SVS_ATTACK         5            /* attack envelope running */
#define SVS_START          6            /* note on: start the attack */

/* SndVoice.flags */
#define SVF_GLIDE      0x02             /* sliding from note to target_note */
#define SVF_HELD       0x04             /* note off kept by the sustain pedal */
#define SVF_SAMPLE     0x08             /* playing a sampled sound effect */
#define SVF_OCTAVE_SET 0x10             /* sample (octave) already chosen */

/* one of the four Amiga audio channels (SndVoices[4]) */
struct SndVoice {
    struct SndChannel *channel;         /* +$00 NULL: free */
    struct SndInstrument *instrument;   /* +$04 instrument of the note */
    struct SndEnvPoint *env;            /* +$08 current envelope point */
    int32_t  sample_handle;             /* +$0C sample played: handle | audio channel |
                                         *      $80000000 (SC_STOP_SAMPLE, SC_CHECK_SAMPLE);
                                         *      0 none */
    int32_t  elapsed;                   /* +$10 time in the current state (never read) */
    int32_t  seg_left;                  /* +$14 time left in the segment (x256) */
    int32_t  glide_elapsed;             /* +$18 portamento time (x256) */
    int32_t  slope;                     /* +$1C level change per update (SndEnvSlope) */
    int32_t  octave_shift;              /* +$20 $10000 per octave below the top sample */
    uint16_t env_left;                  /* +$24 envelope points left */
    uint16_t velocity;                  /* +$26 MIDI velocity + 1 ($80 when the score has no
                                         *      velocities); below $80 it scales the volume */
    uint16_t level;                     /* +$28 envelope level 0..$8000 */
    uint16_t period;                    /* +$2A Paula period; 0: none (pitch out of range,
                                         *      the voice is silent) */
    uint8_t  note;                      /* +$2C MIDI note number (portamento source) */
    uint8_t  target_note;               /* +$2D portamento destination */
    uint8_t  hw_channel;                /* +$2E audio channel 0..3 */
    uint8_t  link;                      /* +$2F other voice of a stereo sample (itself: none) */
    uint8_t  priority;                  /* +$30 a note of lower priority cannot take the
                                         *      voice (0 free, 2 sound effect sample) */
    uint8_t  state;                     /* +$31 SVS_* */
    uint8_t  flags;                     /* +$32 SVF_* */
    uint8_t  volume;                    /* +$33 last volume computed (SndVoiceVolume),
                                         *      0..64 */
};

/* the channel mask of an audio request for audio channel n: the original
 * builds it with LSL.L, which counts modulo 64, so n = 32..63 gives no
 * bit (sic; the game only uses channels 0..3) */
#define CHANNEL_BIT(n)  (((n) & 0x20) ? 0L : 1L << ((n) & 0x1f))

/* exec struct List: the message list of a port */
struct SndMsgList {
    void    *head;                      /* +$00 lh_Head */
    void    *tail;                      /* +$04 lh_Tail */
    void    *tail_pred;                 /* +$08 lh_TailPred */
    uint8_t  type;                      /* +$0C lh_Type */
    uint8_t  pad;
};

/* exec struct MsgPort ($22 bytes): the reply ports of the driver
 * (SndReplyPort, SndQuickReplyPort) */
struct SndMsgPort {
    int32_t  succ, pred;                /* +$00 ln_Succ, ln_Pred */
    uint8_t  type;                      /* +$08 ln_Type */
    int8_t   pri;                       /* +$09 ln_Pri */
    char    *name;                      /* +$0A ln_Name */
    uint8_t  flags;                     /* +$0E mp_Flags */
    uint8_t  sig_bit;                   /* +$0F mp_SigBit */
    void    *sig_task;                  /* +$10 mp_SigTask */
    struct SndMsgList msg_list;         /* +$14 mp_MsgList */
};

/* exec struct Task ($5C bytes): the music task (MusicTask) */
struct TaskData {
    uint8_t  node_links[8];             /* +$00 ln_Succ, ln_Pred */
    uint8_t  node_type;                 /* +$08 NT_TASK */
    int8_t   node_pri;                  /* +$09 */
    char    *node_name;                 /* +$0A */
    uint8_t  state[0x36 - 0x0e];        /* +$0E flags, signals, traps */
    void    *sp_reg;                    /* +$36 initial stack pointer */
    void    *sp_lower;                  /* +$3A */
    void    *sp_upper;                  /* +$3E */
    uint8_t  rest[0x5c - 0x42];         /* +$42 switch, launch, memory list, user data */
};
#define NT_TASK  1

/* the head of the audio.device base (SndAudioDevice) */
struct SndDeviceBase {
    uint8_t  lib_node[20];              /* +$00 struct Library up to lib_Version (not read) */
    uint16_t version;                   /* +$14 lib_Version */
};

/* SndScores[8] ($7475C): the scores loaded */
struct SndEvent;
struct SndScore {
    struct SndEvent *events;            /* +$00 the events (NULL: none) */
    uint32_t count;                     /* +$04 number of events (0: slot free) */
};

#endif /* POD_SHARED_H */
