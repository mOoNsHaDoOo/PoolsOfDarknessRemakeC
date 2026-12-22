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

/* Player.status (names: DATA $7325E; 9 and 10 have none) */
#define STATUS_OKAY          0
#define STATUS_ANIMATED      1      /* animated dead (does not get the controls back) */
#define STATUS_RUNNING       3      /* fled from the combat, keeps his hit points */
#define STATUS_UNCONSCIOUS   4
#define STATUS_DYING         5
#define STATUS_DEAD          6
#define STATUS_PETRIFIED     7
#define STATUS_GONE          8      /* disintegrated, dispelled, drained away, dead
                                     * of old age: no body */
#define STATUS_WAITING       9      /* added to the combat (summoned, a group of
                                     * monsters), not on the map yet: not counted */
#define STATUS_REMOVED       10     /* taken out of the combat: does not fall */

/* a dying character dies beyond this many hit points below zero (at -10):
 * UpdateDyingStatus, and in combat EndCombatRound (one more each round) */
#define MAX_HP_BELOW_ZERO    9

/* classes (CL_* of pod_structs.h): entries of Player.level[] */
#define CLASS_COUNT          7

/* Player.char_class: the single classes have the numbers of CL_*, the
 * combinations follow (ClassNames, DATA $731C2) */
enum { CC_CLERIC, CC_KNIGHT, CC_FIGHTER, CC_PALADIN, CC_RANGER, CC_MAGE, CC_THIEF,
       CC_MONK, CC_CLERIC_FIGHTER, CC_CLERIC_FIGHTER_MAGE, CC_CLERIC_RANGER,
       CC_CLERIC_MAGE, CC_CLERIC_THIEF, CC_FIGHTER_MAGE, CC_FIGHTER_THIEF,
       CC_FIGHTER_MAGE_THIEF, CC_MAGE_THIEF, CC_COUNT };

/* Player.race (names: DATA $7320A) */
#define RACE_ELF             0
#define RACE_HALF_ELF        1
#define RACE_DWARF           2
#define RACE_GNOME           3
#define RACE_HALFLING        4
#define RACE_HUMAN           5      /* only humans change class */
#define RACE_MONSTER         6      /* from here on: not a race of persons */

/* Player.control */
#define CONTROL_NPC          0x80   /* and above: moved by the computer, not a
                                     * player character */
#define CONTROL_CHARMED_NPC  0xb2   /* an NPC charmed or gone berserk */
#define CONTROL_CHARMED      0xb3   /* a player character the computer moves for
                                     * a while: charmed, confused, berserk or
                                     * frightened */

/* Player.combat_side */
#define SIDE_PARTY           0
#define SIDE_MONSTERS        1

/* Player.creature_flags */
#define CREATURE_EVIL        0x01   /* dispel evil hits it */
#define CREATURE_MAMMAL      0x02   /* charm person or mammal works on it */

/* Player.creature_flags2 */
#define CREATURE2_PERSON     0x02   /* can be charmed or held as a person */
#define CREATURE2_NO_DEATH   0x08   /* death magic (DMG_DEATH) does nothing to it:
                                     * not slain, not destroyed, no message of
                                     * a dying or killed creature */
#define CREATURE2_NO_POISON  0x10   /* not hurt by poison (DMG_POISON, Cloudkill) */

/* index of Player.saving_throw */
#define SAVE_VS_POISON       0      /* paralysis, poison, death magic */
#define SAVE_VS_PETRIFY      1
#define SAVE_VS_ROD          2      /* rods, staves, wands */
#define SAVE_VS_BREATH       3
#define SAVE_VS_SPELL        4

/* SpellInfo.save_kind (ApplySpellEffect save_kind, DamagePlayer on_save):
 * what a successful saving throw does */
#define SAVE_NEGATES         1      /* no effect, no damage */
#define SAVE_HALVES          2      /* half damage */

/* DamageType bits */
#define DMG_FIRE             0x01
#define DMG_COLD             0x02
#define DMG_ELECTRICITY      0x04
#define DMG_MAGIC            0x08   /* a spell (barkskin helps against the rest) */
#define DMG_GAZE             0x10
#define DMG_BREATH           0x20   /* dragon breath (acid and poison breath: this bit alone) */
#define DMG_DEATH            0x40   /* death magic: death spell, petrification,
                                     * disintegration, destruction */
#define DMG_POISON           0x80

/* Player.memorized[]: a spell id, the high bit set while the spell is
 * not memorized: selected to be memorized, or cast and to be memorized
 * again */
#define MEMORIZED_SIZE       0x8d   /* entries of Player.memorized */
#define SPELL_ID_MASK        0x7f
#define SPELL_SELECTED       0x80

/* spell ids: index of SpellNames (DATA $7250A), SpellTable and
 * SpellHandlers (InitSpellHandlers).  A spell that two classes share
 * has an id for each class (suffix _MAGE, _DRUID; the cleric's usually
 * has none).
 * The ids SP_ITEM_* are the numbers that magic items keep in their
 * spell slots: when used they cast the SP_* power with the same name
 * (UseItemInCombat), and those ids have no handler of their own. */
#define SP_BLESS                        0x01
#define SP_CURSE                        0x02
#define SP_CURE_LIGHT_WOUNDS            0x03  /* cleric version */
#define SP_CAUSE_LIGHT_WOUNDS           0x04
#define SP_DETECT_MAGIC_CLERIC          0x05  /* cleric version */
#define SP_PROT_FROM_EVIL               0x06  /* cleric version */
#define SP_PROT_FROM_GOOD               0x07  /* cleric version */
#define SP_RESIST_COLD                  0x08
#define SP_BURNING_HANDS                0x09
#define SP_CHARM_PERSON                 0x0a
#define SP_DETECT_MAGIC_MAGE            0x0b  /* magic-user version */
#define SP_ENLARGE                      0x0c
#define SP_REDUCE                       0x0d
#define SP_FRIENDS                      0x0e
#define SP_MAGIC_MISSILE                0x0f
#define SP_PROT_FROM_EVIL_MAGE          0x10  /* magic-user version */
#define SP_PROT_FROM_GOOD_MAGE          0x11  /* magic-user version */
#define SP_READ_MAGIC                   0x12
#define SP_SHIELD                       0x13
#define SP_SHOCKING_GRASP               0x14
#define SP_SLEEP                        0x15
#define SP_FIND_TRAPS                   0x16
#define SP_HOLD_PERSON                  0x17  /* cleric version */
#define SP_RESIST_FIRE                  0x18
#define SP_SILENCE                      0x19
#define SP_SLOW_POISON                  0x1a
#define SP_SNAKE_CHARM                  0x1b
#define SP_SPIRITUAL_HAMMER             0x1c
#define SP_DETECT_INVISIBILITY          0x1d
#define SP_INVISIBILITY                 0x1e
#define SP_KNOCK                        0x1f
#define SP_MIRROR_IMAGE                 0x20
#define SP_RAY_OF_ENFEEBLEMENT          0x21
#define SP_STINKING_CLOUD               0x22
#define SP_STRENGTH                     0x23
#define SP_HEAL                         0x24
#define SP_CURE_BLINDNESS               0x25
#define SP_CAUSE_BLINDNESS              0x26
#define SP_CURE_DISEASE                 0x27  /* cleric version */
#define SP_CAUSE_DISEASE                0x28
#define SP_DISPEL_MAGIC                 0x29  /* cleric version */
#define SP_PRAYER                       0x2a
#define SP_REMOVE_CURSE                 0x2b  /* cleric version */
#define SP_BESTOW_CURSE                 0x2c  /* cleric version */
#define SP_BLINK                        0x2d
#define SP_DISPEL_MAGIC_MAGE            0x2e  /* magic-user version */
#define SP_FIREBALL                     0x2f
#define SP_HASTE                        0x30
#define SP_HOLD_PERSON_MAGE             0x31  /* magic-user version */
#define SP_INVISIBILITY_10              0x32  /* 10' radius */
#define SP_LIGHTNING_BOLT               0x33
#define SP_PROT_FROM_EVIL_10_MAGE       0x34  /* magic-user version */
#define SP_PROT_FROM_GOOD_10            0x35
#define SP_PROT_FROM_MISSILES           0x36  /* normal missiles only */
#define SP_SLOW                         0x37
#define SP_HARM                         0x38
#define SP_ITEM_POTION_OF_SPEED         0x39
#define SP_CURE_SERIOUS_WOUNDS          0x3a
#define SP_ITEM_POTION_OF_FROST         0x3b
#define SP_ITEM_JAVELIN_OF_LIGHTNING    0x3c
#define SP_ITEM_WAND_OF_PARALYZATION    0x3d
#define SP_ITEM_POTION_OF_HEALING       0x3e
#define SP_ITEM_ELIXIR_OF_YOUTH         0x3f
#define SP_ITEM_NECKLACE_OF_MISSILES    0x40
#define SP_ITEM_WAND_OF_MAGIC_MISSILES  0x41
#define SP_CAUSE_SERIOUS_WOUNDS         0x42
#define SP_NEUTRALIZE_POISON            0x43  /* cleric version */
#define SP_POISON                       0x44
#define SP_PROT_FROM_EVIL_10            0x45  /* cleric version */
#define SP_STICKS_TO_SNAKES             0x46
#define SP_CURE_CRITICAL_WOUNDS         0x47
#define SP_CAUSE_CRITICAL_WOUNDS        0x48
#define SP_DISPEL_EVIL                  0x49
#define SP_FLAME_STRIKE                 0x4a
#define SP_RAISE_DEAD                   0x4b
#define SP_SLAY_LIVING                  0x4c
#define SP_DETECT_MAGIC_DRUID           0x4d  /* druid version */
#define SP_ENTANGLE                     0x4e
#define SP_FAERIE_FIRE                  0x4f
#define SP_INVISIBILITY_TO_ANIMALS      0x50
#define SP_CHARM_MONSTERS               0x51
#define SP_CONFUSION                    0x52
#define SP_DIMENSION_DOOR               0x53
#define SP_FEAR                         0x54
#define SP_FIRE_SHIELD                  0x55
#define SP_FUMBLE                       0x56
#define SP_ICE_STORM                    0x57
#define SP_MINOR_GLOBE                  0x58  /* minor globe of invulnerability */
#define SP_REMOVE_CURSE_MAGE            0x59  /* magic-user version */
#define SP_BARKSKIN                     0x5a
#define SP_CLOUD_KILL                   0x5b
#define SP_CONE_OF_COLD                 0x5c
#define SP_FEEBLEMIND                   0x5d
#define SP_HOLD_MONSTERS                0x5e
#define SP_ITEM_SCROLL_OF_PROTECTION    0x5f
#define SP_CHARM_PERSON_OR_MAMMAL       0x60
#define SP_ITEM_POTION_OF_INVISIBILITY  0x61
#define SP_CURE_LIGHT_WOUNDS_DRUID      0x62  /* druid version */
#define SP_ITEM_POTION_OF_EXTRA_HEALING 0x63
#define SP_BESTOW_CURSE_MAGE            0x64  /* magic-user version */
#define SP_BLADE_BARRIER                0x65
#define SP_RESTORATION                  0x66
#define SP_ENERGY_DRAIN                 0x67
#define SP_DESTRUCTION                  0x68
#define SP_RESURRECTION                 0x69
#define SP_CURE_DISEASE_DRUID           0x6a  /* druid version */
#define SP_NEUTRALIZE_POISON_DRUID      0x6b  /* druid version */
#define SP_HOLD_ANIMAL                  0x6c
#define SP_PROT_FROM_FIRE               0x6d
#define SP_DEATH_SPELL                  0x6e
#define SP_DISINTEGRATE                 0x6f
#define SP_GLOBE                        0x70  /* globe of invulnerability */
#define SP_STONE_TO_FLESH               0x71
#define SP_FLESH_TO_STONE               0x72
#define SP_DELAYED_BLAST_FIREBALL       0x73
#define SP_MASS_INVISIBILITY            0x74
#define SP_POWER_WORD_STUN              0x75
#define SP_FIRE_TOUCH                   0x76
#define SP_IRON_SKIN                    0x77
#define SP_MASS_CHARM                   0x78
#define SP_IRRESISTIBLE_DANCE           0x79
#define SP_MIND_BLANK                   0x7a
#define SP_POWER_WORD_BLIND             0x7b
#define SP_METEOR_SWARM                 0x7c
#define SP_POWER_WORD_KILL              0x7d
#define SP_MONSTER_SUMMONING            0x7e
#define LAST_SPELL_ID                   0x7e  /* the last spell of the classes; the
                                              * powers of items follow */
#define SP_POTION_OF_SPEED              0x7f
#define SP_POTION_OF_FROST              0x80
#define SP_JAVELIN_OF_LIGHTNING         0x81
#define SP_WAND_OF_PARALYZATION         0x82
#define SP_POTION_OF_HEALING            0x83
#define SP_ELIXIR_OF_YOUTH              0x84
#define SP_NECKLACE_OF_MISSILES         0x85
#define SP_WAND_OF_MAGIC_MISSILES       0x86
#define SP_SCROLL_OF_PROTECTION         0x87
#define SP_POTION_OF_INVISIBILITY       0x88
#define SP_POTION_OF_EXTRA_HEALING      0x89

/* spell classes (SpellInfo.spell_class, rows of Player.spells_per_level) */
#define SPELLS_CLERIC        0
#define SPELLS_DRUID         1
#define SPELLS_MAGE          2
#define SPELLS_ITEM          4      /* spells of items: always level 12 */

/* index of Player.spells_per_level: class * 9 + level - 1 */
#define SLOTS(cls, lvl)      ((cls) * 9 + (lvl) - 1)

/* Item.type: index of ItemTypes (ITEMS.DAT) */
/* weapons */
#define IT_HAND_AXE          0x02
#define IT_CLUB              0x03
#define IT_DAGGER            0x04
#define IT_DART              0x05
#define IT_HAMMER            0x06
#define IT_JAVELIN           0x07
#define IT_BOLTS             0x0c   /* crossbow bolts */
#define IT_BROAD_SWORD       0x11
#define IT_LONG_SWORD        0x12
#define IT_SHORT_SWORD       0x13
#define IT_TWO_HANDED_SWORD  0x14   /* then the trident, the bows and the
                                     * light crossbow, up to IT_SLING */
#define IT_SLING             0x1c
#define IT_STAFF_SLING       0x1d
#define IT_ARROWS            0x1e   /* sold by the score */
#define IT_LONG_SWORD_DROW   0x3f
#define IT_DART_HORNETS_NEST 0x42   /* a magic dart with a type of its own */
#define IT_BOLTS_BLESSED     0x4a   /* also the item type that slays the creatures
                                     * with EF_SLAIN_BY_BLESSED_BOLTS */
#define IT_LONG_SWORD_VORPAL 0x69
/* $37 and $43 (thrown and missile weapons in ItemTypes) are left as
 * numbers: no item of ITEM.DAT or of the monster file has them */
/* worn items */
#define IT_BOOTS             0x2d
#define IT_CLOAK_DISPLACEMENT 0x3a
#define IT_GAUNTLETS         0x48   /* ItemType.slot 3 */
/* carried items */
#define IT_SCROLL_MAGE       0x27   /* scroll of magic-user spells */
#define IT_SCROLL_CLERIC     0x28   /* scroll of cleric spells */
#define IT_MISC_ITEM         0x2f   /* any other carried item: potions, necklaces,
                                     * periapts, stones, the gems and jewels kept */
#define IT_BUNDLE            'I'    /* a bundle holding other items (contents) */
#define NO_ITEM              0xff   /* an unused item record */

/* Item.ident_flags: bits 0..2 set while name words 3..1 are still hidden
 * (cleared: the name fully identified) */
#define IDENT_NAME_WORDS     0x07

/* Item.spell_slot[3] of a magic item: the power of the item, bit 7 when
 * it works only while the item is readied */
#define EFFECT_PASSIVE       0x80
#define POWER_EFFECT         0      /* an effect handler (spell_slot[2]) */
#define POWER_WIZARDRY       1      /* doubles the 5th level magic-user spells */
#define POWER_STR_18_100     3      /* strength 18/100 (gauntlets) */
#define POWER_STR_GIANT      5      /* strength 18 + spell_slot[2] (girdle) */
#define POWER_CON_SAVES      6      /* adds the constitution bonus to saves */
#define POWER_HAMMER         9      /* put away: the spiritual hammer goes */

/* ItemType.weapon_flags */
#define WF_USES_ARROWS       0x01   /* ammunition: readied[RD_ARROWS] */
#define WF_DEX_TO_HIT        0x02   /* missile: dexterity bonus to hit */
#define WF_STRENGTH          0x04   /* strength bonuses apply; with WF_THROWN the
                                     * weapon also strikes in melee */
#define WF_LAUNCHER          0x08   /* bow or sling: shoots ammunition */
#define WF_THROWN            0x10   /* thrown: the weapon itself flies */
#define WF_USES_BOLTS        0x80   /* ammunition: readied[RD_BOLTS] */
#define WF_NO_AMMO           (WF_LAUNCHER | WF_DEX_TO_HIT)  /* the flags of a
                                     * launcher that needs no ammunition */

/* places of Player.readied[]; ItemType.slot is the place of the item */
#define RD_WEAPON            0
#define RD_SHIELD            1
#define RD_ARMOR             2
#define RD_CLOAK             7
#define RD_RING1             9      /* ItemType.slot of the rings */
#define RD_RING2             10     /* also ItemType.slot of the bracers */
#define RD_ARROWS            11
#define RD_BOLTS             12
#define READIED_SLOTS        13

/* directions (PartyFacing, combat steps): 0..7 clockwise from north */
#define DIR_NORTH            0
#define DIR_NORTHEAST        1
#define DIR_EAST             2
#define DIR_SOUTHEAST        3
#define DIR_SOUTH            4
#define DIR_SOUTHWEST        5
#define DIR_WEST             6
#define DIR_NORTHWEST        7
#define DIR_NONE             8      /* no step: the square itself */

/* Item.spell_slot[3]: the power, without EFFECT_PASSIVE */
#define EFFECT_MASK          0x7f

/* effect types besides the EF_* of pod_structs.h (no names in
 * EffectNames; handlers: InstallEffectHandlers, EffectHandlers $77700).
 * $57 and $6D have a handler that does nothing and no code adds or tests
 * them: they stay numbers. */
#define EF_GNOME_TO_HIT      0x07   /* +1 to hit creatures with creature_flags2 bit 2 */
#define EF_HALF_ELF_TRAIT    0x12   /* racial: 30% to resist charm and sleep */
#define EF_POISON_DAMAGE     0x16   /* the effect removed with the poison */
#define EF_DWARF_TO_HIT      0x1a   /* +1 to hit creatures with creature_flags bit 7 */
#define EF_DISPEL_EVIL_HIT   0x20   /* removed with EF_DISPELLING_EVIL */
#define EF_IMMUNE_BELOW_LEVEL_8 0x28  /* spells below level 8 have no effect */
#define EF_STRENGTH_DRAIN    0x2b   /* StrengthDrainEffect: half of the disease */
#define EF_HP_DRAIN          0x2c   /* HitPointDrainEffect: the other half */
#define EF_DWARF_TRAIT       0x2f   /* racial: -4 to hit for attackers with creature_flags bit 2 */
#define EF_GNOME_TRAIT       0x30   /* racial: -4 to hit for attackers with creature_flags bit 5 */
#define EF_SNAKE_CHARMED     0x33   /* already charmed by snake charm */
#define EF_PETRIFYING_GAZE   0x3a   /* the monster's gaze turns its target to stone */
#define EF_GAZE_REFLECTABLE  0x3b   /* the gazer's gaze can be reflected */
#define EF_NEEDS_PLUS3       0x3c   /* hurt only by weapons of +3 or better */
#define EF_REGENERATION      0x3e   /* EffectRegeneration (constitution 20 and above) */
#define EF_POISON_ATTACK     0x40   /* handler: the poison of the attack */
#define EF_PETRIFYING_TOUCH  0x41   /* the target of the attack turns to stone unless it saves */
#define EF_RESISTS_BLUNT     0x42   /* half damage from damage kinds 0 and 1 */
#define EF_RESISTS_OTHER     0x43   /* half damage from damage kinds with bit 7 */
#define EF_CONFUSING_GAZE    0x46   /* the monster's gaze confuses an adjacent target */
#define EF_REFLECTS_GAZE     0x48   /* the target reflects gazes */
#define EF_SLAYER_WEAPON     0x4b   /* against its kind of foe: +1 to hit, 6d6 damage */
#define EF_FIRE_HEALS        0x4f   /* nothing hurts it, the petrifying gaze fails;
                                     * magical fire heals it, electricity slows it */
#define EF_HALF_DAMAGE_BELOW_PLUS3 0x50  /* weapons below +3 do half damage */
#define EF_HALF_DAMAGE_BELOW_PLUS4 0x51  /* weapons below +4 do half damage */
#define EF_SLAIN_BY_BLESSED_BOLTS 0x52  /* a hit by blessed bolts kills it */
#define EF_STRONG_POISON_ATTACK 0x56  /* the poison of the attack, saving throw at -2 */
#define EF_PARALYZING_ATTACK 0x58   /* an adjacent target is paralyzed */
#define EF_CON_SAVE_BONUS    0x5e   /* constitution bonus to the saving throws
                                     * against spells, rods and poison */
#define EF_ELF_TRAIT         0x5f   /* racial: 90% to resist charm and sleep */
#define EF_SHORT_RACE_SAVES  0x61   /* dwarves, gnomes, halflings */
#define EF_RANDOM_SECOND_ATTACKS 0x63  /* the second attack: 8 or 4 a round, at random */
#define EF_TERRIFY_AURA      0x64   /* the opponents save or become EF_TERRIFIED */
#define EF_DRAIN_LEVEL       0x65   /* the target of the attack loses a level */
#define EF_DRAIN_TWO_LEVELS  0x66   /* the target of the attack loses two levels */
#define EF_NEEDS_PLUS1       0x67   /* hurt only by weapons of +1 or better */
#define EF_FIRE_HIT_4D6      0x68   /* the target of the attack also takes 4d6 of fire */
#define EF_RANGER_VS_GIANTS  0x69   /* EffectRangerGiantDamage, comes with the ranger class */
#define EF_FIRE_HIT_2D6      0x6c   /* the target of the attack also takes 2d6 of fire */
#define EF_CURE_DISEASE_USED 0x6e   /* the paladin's cures of disease are used up */
#define EF_ZAP_ATTACKERS     0x70   /* adjacent attackers take twice the damage they do
                                     * (added with both fire shields) */
#define EF_PARALYZING_GAZE   0x72   /* the monster's gaze holds its target */
#define EF_CHANGING_WEAPON   0x74   /* a +4 weapon that changes shape every round */
#define EF_EYE_RAYS          0x75   /* the monster fires up to four kinds of rays */
#define EF_DANCING           0x76   /* armour class -4, every saving throw fails */
#define EF_TERRIFIED         0x78   /* -2 to hit and to the damage */
#define EF_NEEDS_PLUS2       0x7d   /* hurt only by weapons of +2 or better */
#define EF_GAZE_IMMUNE       0x7e   /* gazes always fail against it (the saving
                                     * throw roll is set to 20) */
#define EF_ITEM_POWER        0x7f   /* EffectToggleItemEffect: the power of a readied
                                     * item; called in place of every handler while
                                     * ItemPowerCall is set */
#define EF_LAID_ON_HANDS     0x8c   /* the power was used today */

/* effect types of the monsters' special attacks */
#define EF_BREATH_GREAT_FIRE 0x53   /* fire, 12 + 24d10 */
#define EF_BREATH_FIRE       0x54   /* fire, the monster's maximum hit points */
#define EF_BREATH_COLD       0x55
#define EF_BREATH_POISON     0x5a
#define EF_BREATH_LIGHTNING  0x5b
#define EF_BREATH_ACID       0x60
#define EF_CHARMING_GAZE     0x7c

/* Player.control: a player character (the control the charms and fears
 * give back) */
#define CONTROL_PLAYER       0x00

/* experience of a new character (the levels the game starts with): one
 * class, and each class of a multi-class character */
#define START_XP_SINGLE      1500001L
#define START_XP_DOUBLE      750000L
#define START_XP_TRIPLE      500000L

/* GameVars->search_flags */
#define FLAG_SEARCH          0x01   /* search mode */
#define FLAG_LOOKING         0x02   /* the look command: one step of searching */

/* GameVars->game_speed: 0 (fastest) .. MAX_GAME_SPEED; the entries of
 * GameSpeedMenuText */
#define MAX_GAME_SPEED       9
enum { SPEED_FASTER, SPEED_SLOWER, SPEED_EXIT };

/* FindUndead *max_type: every undead type */
#define ANY_UNDEAD           13

#endif
