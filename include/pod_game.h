/* pod_game.h - constants of the game rules shared by the hand-written
 * modules (values found in the original code and its tables). */
#ifndef POD_GAME_H
#define POD_GAME_H

/* the party */
#define MAX_PARTY            8      /* members of the party */
#define MAX_PLAYER_CHARACTERS 6     /* of them, characters of the player */
#define MAX_ITEMS            16     /* items a character can carry */
#define PARTY_SCROLLS_MAX    120    /* scrolls in bundles the party may carry */
#define MAX_LEVEL            40     /* no class goes beyond level 40 */

/* Player.status (names: DATA $7325E) */
#define STATUS_OKAY          0
#define STATUS_ANIMATED      1      /* animated dead */
#define STATUS_RUNNING       3      /* fled from the combat, keeps his hit points */
#define STATUS_UNCONSCIOUS   4
#define STATUS_DYING         5
#define STATUS_DEAD          6
#define STATUS_PETRIFIED     7
#define STATUS_GONE          8      /* disintegrated, dispelled, drained away: no body */
#define STATUS_WAITING       9      /* added to the combat, not on the map yet */

/* classes (CL_* of pod_structs.h): entries of Player.level[] */
#define CLASS_COUNT          7

/* Player.char_class: the single classes have the numbers of CL_*, the
 * combinations follow */
#define CLASS_CLERIC         0
#define CLASS_FIGHTER        2
#define CLASS_PALADIN        3
#define CLASS_RANGER         4
#define CLASS_MAGE           5
#define CLASS_THIEF          6

/* Player.race (names: DATA $7320A) */
#define RACE_ELF             0
#define RACE_HALF_ELF        1
#define RACE_DWARF           2
#define RACE_GNOME           3
#define RACE_HALFLING        4
#define RACE_HUMAN           5      /* only humans change class */
#define RACE_MONSTER         6      /* from here on: not a race of persons */

/* Player.control */
#define CONTROL_NPC          0x80   /* and above: not a player character */
#define CONTROL_CHARMED      0xb3   /* a charmed combatant */

/* Player.combat_side */
#define SIDE_MONSTERS        1

/* Player.creature_flags, creature_flags2 */
#define CREATURE_EVIL        0x01   /* dispel evil hits it */
#define CREATURE2_NO_POISON  0x10   /* not hurt by poison (Cloudkill) */

/* index of Player.saving_throw */
#define SAVE_VS_PETRIFY      1
#define SAVE_VS_BREATH       3
#define SAVE_VS_SPELL        4

/* DamageType bits */
#define DMG_FIRE             0x01
#define DMG_COLD             0x02
#define DMG_ELECTRICITY      0x04
#define DMG_MAGIC            0x08   /* a spell (barkskin helps against the rest) */
#define DMG_GAZE             0x10
#define DMG_POISON           0x80

/* effect types besides the EF_* of pod_structs.h */
#define EF_POISON_DAMAGE     0x16   /* the effect removed with the poison */
#define EF_GAZE_REFLECTABLE  0x3b   /* the gazer's gaze can be reflected */
#define EF_REFLECTS_GAZE     0x48   /* the target reflects gazes */
#define EF_MIND_PROTECTED    0x7e   /* the target's mind is protected */

/* Player.memorized[]: a spell id, the high bit set while the spell is
 * selected but not memorized yet */
#define MEMORIZED_SIZE       0x8d   /* entries of Player.memorized */
#define SPELL_ID_MASK        0x7f
#define SPELL_SELECTED       0x80

/* spell ids used by name (SpellNames, DATA $7250A) */
#define SP_CURE_LIGHT_WOUNDS    0x03
#define SP_HOLD_PERSON          0x17
#define SP_STINKING_CLOUD       0x22
#define SP_HEAL                 0x24
#define SP_CURE_BLINDNESS       0x25
#define SP_REMOVE_CURSE         0x2b
#define SP_CURE_SERIOUS_WOUNDS  0x3a
#define SP_CURE_CRITICAL_WOUNDS 0x47
#define SP_CHARM_MONSTERS       0x51
#define SP_CONFUSION            0x52
#define SP_FEAR                 0x54
#define SP_CLOUD_KILL           0x5b
#define SP_BLADE_BARRIER        0x65
#define SPELL_RESTORATION       0x66
#define SP_STONE_TO_FLESH       0x71
#define LAST_SPELL_ID           0x7e

/* spell classes (SpellInfo.spell_class, rows of Player.spells_per_level) */
#define SPELLS_CLERIC        0
#define SPELLS_DRUID         1
#define SPELLS_MAGE          2

/* index of Player.spells_per_level: class * 9 + level - 1 */
#define SLOTS(cls, lvl)      ((cls) * 9 + (lvl) - 1)

/* Item.type */
#define TYPE_BOLTS           0x0c
#define TYPE_ARROWS          0x1e   /* sold by the score */
#define ITEM_SCROLL          0x27   /* scroll of magic-user spells */
#define ITEM_SCROLL2         0x28   /* scroll of cleric spells */
#define ITEM_CONTAINER       'I'    /* a bundle holding other items (contents) */
#define NO_ITEM              0xff   /* an unused item record */

/* Item.spell_slot[3] */
#define EFFECT_PASSIVE       0x80   /* the effect works while the item is readied */

/* ItemType.weapon_flags */
#define WF_USES_ARROWS       0x01   /* ammunition: readied[RD_ARROWS] */
#define WF_STRENGTH          0x04   /* strength bonuses apply */
#define WF_THROWN            0x10   /* thrown: the weapon itself flies */
#define WF_USES_BOLTS        0x80   /* ammunition: readied[RD_BOLTS] */

/* places of Player.readied[] */
#define RD_WEAPON            0
#define RD_ARROWS            11
#define RD_BOLTS             12
#define READIED_SLOTS        13

/* ItemType.slot: where the item is readied */
#define SLOT_SHIELD          1
#define SLOT_RING            9

/* directions (PartyFacing, combat steps): 0..7 clockwise from north */
#define DIR_NORTH            0
#define DIR_EAST             2
#define DIR_SOUTH            4
#define DIR_WEST             6
#define DIR_NONE             8      /* no step: the square itself */

#endif
