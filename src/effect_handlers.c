/* effect_handlers.c - module m26880 ($26880-$27030) of the original program.
 *
 * The last effect handlers (see snakes_effect.c) and the table of all the
 * handlers; then the loading of the game data files (.GLB groups of
 * numbered entries, or a resource already in memory).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * Two of the handlers that InstallEffectHandlers installs are the "rts"
 * at the end of other functions ($24270 after CharmedEffect, $256B2 after
 * EffectMagicallyHighlighted): those two instructions stay in assembler
 * under their own labels.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


/* data files */
extern char  BadFileNameChars[];  /* $70E6C characters not allowed in a file name (17) */
extern int8_t  LoadGroup;  /* $70E7D resource group the data files are loaded into */
extern uint16_t DataBlockSize;     /* $749CA bytes of the data entry loaded */
extern uint16_t DataFileEntryId;   /* $749CE entry wanted from the .GLB file */
extern char *DataFileName;  /* $749C2 name of the .GLB file being read */
extern uint8_t *DataFileBuffer;  /* $749C6 where the entry goes */
extern int16_t  DataFileNumber;  /* $749CC number of the data file (last digit of its name) */
extern __far char FmtGlbName[];         /* $27010 "%s.glb" */
extern __far char FmtEntryNumber[];     /* $27017 "%d" */
extern __far char MsgLoadingAsData[];   /* $2701A */

/* EffectHandlers: see pod_vars.h.  The handlers are declared with the
 * arguments they read (none for many): all are installed as EffectHandler */
#define SET_HANDLER(type, fn)  (EffectHandlers[type] = FUNCTION_AS(EffectHandler, fn))
extern void CharmedEffectTail(void);     /* $24270 an "rts" alone (assembler) */
extern void HighlightedEffectTail(void); /* $256B2 an "rts" alone (assembler) */

#define FIRE_ABSORBED_PER_LEVEL 12

#define RESOURCE_DATA       0x13        /* resource slot of a data file */
#define FILE_NAME_LENGTH    8
#define BAD_CHAR_COUNT      17

/*
 * EffectDancing   [$26880]
 * Handler of EF_DANCING (irresistible dance): the creature is 4 easier
 * to hit.
 */
void EffectDancing(struct Player *pl, struct Effect *ef, int16_t removing)
{
    pl->armor_class -= 4;
    pl->armor_class_rear -= 4;
}

/*
 * EffectResistFireDruid   [$268a6]
 * The spell absorbs 12 points of fire damage per caster level (the
 * effect parameter); once used up it ends.
 */
void EffectResistFireDruid(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint16_t absorb;

    if (!(DamageType & DMG_FIRE))
        return;
    absorb = ef->param * FIRE_ABSORBED_PER_LEVEL;
    if (absorb > (uint16_t)DamageAmount) {
        absorb -= DamageAmount;
        DamageAmount = 0;
        ef->param = absorb / FIRE_ABSORBED_PER_LEVEL;
        if (ef->param == 0)
            RemoveEffect(pl, EF_RESIST_FIRE_DRUID, NULL);
    } else {
        DamageAmount -= absorb;
        RemoveEffect(pl, EF_RESIST_FIRE_DRUID, NULL);
    }
}

/*
 * EffectTerrified   [$2691a]
 * Handler of EF_TERRIFIED: -2 to the damage (not below 0) and to hit.
 */
void EffectTerrified(void)
{
    if (DamageAmount > 2)
        DamageAmount -= 2;
    else
        DamageAmount = 0;
    HitRollValue -= 2;
}

/*
 * EffectFireTouch   [$26932]
 * In combat the target of the creature's attack takes 2d6 of magical
 * fire (half if it saves against spells).
 */
void EffectFireTouch(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Player *target;
    int8_t saved;
    int16_t damage;

    if (GameMode != GM_COMBAT)
        return;
    target = pl->turn->target;
    if (target == NULL)
        return;
    DamageType = DMG_FIRE | DMG_MAGIC;
    saved = SavingThrow(target, SAVE_VS_SPELL, 0);
    damage = RollDamageDice(2, 6);
    DamagePlayer(target, damage, SAVE_HALVES, saved);
}

/*
 * EffectIronSkin   [$2698a]
 * The armour class is 4 better.
 */
void EffectIronSkin(struct Player *pl, struct Effect *ef, int16_t removing)
{
    pl->armor_class += 4;
    pl->armor_class_rear += 4;
}

/*
 * EffectMindBlank   [$269a4]
 * No charm, confusion, hold, feeblemind or fear.
 */
void EffectMindBlank(void)
{
    CancelIncomingEffect(EF_CHARMED);
    CancelIncomingEffect(EF_CONFUSED);
    CancelIncomingEffect(EF_HELD);
    CancelIncomingEffect(EF_MENTALLY_ENFEEBLED);
    CancelIncomingEffect(EF_FRIGHTENED);
}

/*
 * EffectNeedsPlus2Weapon   [$269d2]
 * Handler: the creature can be hurt only by weapons of +2 or better
 * (see EffectNeedsMagicWeapon).
 */
void EffectNeedsPlus2Weapon(void)
{
    EffectNeedsMagicWeapon(2);
}

/*
 * EffectGazeImmune   [$269de]
 * Handler of EF_GAZE_IMMUNE: the creature always saves against gazes (damage kind $10): its
 * saving throw roll is set to 20.
 */
void EffectGazeImmune(void)
{
    if (DamageType & DMG_GAZE)
        SaveRollValue = 20;
}

/*
 * EffectMarkerNop   [$269f0]
 * Handler that does nothing, shared by several effects that only mark
 * the creature (their presence is tested elsewhere) (detect magic, find traps, see invisible, ...).
 */
void EffectMarkerNop(void)
{
}

/*
 * EffectToggleItemEffect   [$269f2]
 * A magic item readied (or taken off) adds (removes) the effect it gives,
 * permanently, removed through its handler.
 */
void EffectToggleItemEffect(struct Player *pl, struct Item *item, int16_t removing)
{
    EffectHandlersDisabled = 0;
    if ((uint8_t)removing)
        RemoveEffect(pl, item->spell_slot[2], NULL);
    else
        AddEffect(pl, item->spell_slot[2], 0, 0xff, 1);
}

/*
 * InstallEffectHandlers   [$26a40]
 * Fills the table of the effect handlers, one per effect type (EF_*;
 * the types not listed keep what they had).  Two entries are the bare
 * "rts" left after CharmedEffect and after EffectMagicallyHighlighted
 * (they do nothing, like the empty handlers).
 */
void InstallEffectHandlers(void)
{
    SET_HANDLER(EF_BLESSED, BlessEffect);
    SET_HANDLER(EF_CURSED, CurseEffect);
    SET_HANDLER(EF_HARRASSED_BY_SNAKES, SnakesEffect);
    SET_HANDLER(EF_DISPELLING_EVIL, DispellingEvilEffect);
    SET_HANDLER(EF_DETECTING_MAGIC, EffectMarkerNop);
    SET_HANDLER(EF_IMMUNE_TO_ELECTRICITY, ImmuneElectricityEffect);
    SET_HANDLER(EF_GNOME_TO_HIT, EffectGnomeToHit);
    SET_HANDLER(EF_PROTECTED_FROM_EVIL, ProtFromEvilEffect);
    SET_HANDLER(EF_PROTECTED_FROM_GOOD, ProtFromGoodEffect);
    SET_HANDLER(EF_RESISTANT_TO_COLD, ResistColdEffect);
    SET_HANDLER(EF_CHARMED, CharmedEffect);
    SET_HANDLER(EF_ENLARGED, CharmedEffectTail);
    SET_HANDLER(EF_BARKSKIN, BarkskinEffect);
    SET_HANDLER(EF_FRIENDLY, EffectFriendlyNop);
    SET_HANDLER(EF_SLOW_POISON, SlowPoisonEffect);
    SET_HANDLER(EF_READING_MAGIC, EffectReadingMagicNop);
    SET_HANDLER(EF_SHIELDED, ShieldEffect);
    SET_HANDLER(EF_HALF_ELF_TRAIT, ResistCharmEffect);
    SET_HANDLER(EF_ABLE_TO_FIND_TRAPS, EffectMarkerNop);
    SET_HANDLER(EF_FIRE_RESISTANT_SPELL, ResistFireEffect);
    SET_HANDLER(EF_SILENCED, SilencedEffect);
    SET_HANDLER(EF_POISON_DAMAGE, PoisonedEffect);
    SET_HANDLER(EF_CARRIES_SPIRITUAL_HAMMER, SpiritualHammerEffect);
    SET_HANDLER(EF_SEES_INVISIBLE, EffectMarkerNop);
    SET_HANDLER(EF_INVISIBLE_SPELL, InvisibleEffect);
    SET_HANDLER(EF_DWARF_TO_HIT, EffectDwarfToHit);
    SET_HANDLER(EF_BEFUDDLED, EndTurnEffect);
    SET_HANDLER(EF_DUPLICATED, MirrorImageEffect);
    SET_HANDLER(EF_WEAKENED, WeakenedEffect);
    SET_HANDLER(EF_NAUSEATED, CloudCoughing);
    SET_HANDLER(EF_HELPLESS, EndTurnEffect);
    SET_HANDLER(EF_DISPEL_EVIL_HIT, DispelEvilEffect);
    SET_HANDLER(EF_BLIND, BlindnessEffect);
    SET_HANDLER(EF_DISEASED, DiseaseEffect);
    SET_HANDLER(EF_CONFUSED, ConfusionEffect);
    SET_HANDLER(EF_ACCURSED, AccursedEffect);
    SET_HANDLER(EF_BLINKING, BlinkEffect);
    SET_HANDLER(EF_STRENGTHENED, CharmedEffectTail);
    SET_HANDLER(EF_HASTENED, HasteEffect);
    SET_HANDLER(EF_IMMUNE_BELOW_LEVEL_8, EffectBlockSpellsBelow8);
    SET_HANDLER(EF_PROTECTED_FROM_NORMAL_MISSILES, ProtNormalMissilesEffect);
    SET_HANDLER(EF_SLOWED, SlowEffect);
    SET_HANDLER(EF_STRENGTH_DRAIN, StrengthDrainEffect);
    SET_HANDLER(EF_HP_DRAIN, HitPointDrainEffect);
    SET_HANDLER(EF_PROTECTED_FROM_EVIL_10FT, ProtFromEvilEffect);
    SET_HANDLER(EF_PROTECTED_FROM_GOOD_10FT, ProtFromGoodEffect);
    SET_HANDLER(EF_DWARF_TRAIT, EffectDwarfTrait);
    SET_HANDLER(EF_GNOME_TRAIT, EffectGnomeTrait);
    SET_HANDLER(EF_AFFECTED_BY_PRAYER, PrayerEffect);
    SET_HANDLER(EF_FIRE_SHIELD_HOT_FLAMES, FireShieldHotEffect);
    SET_HANDLER(EF_SNAKE_CHARMED, EndTurnEffect);
    SET_HANDLER(EF_HELD, EndTurnEffect);
    SET_HANDLER(EF_ASLEEP, EndTurnEffect);
    SET_HANDLER(EF_FIRE_SHIELD_COLD_FLAMES, FireShieldColdEffect);
    SET_HANDLER(EF_POISONED, EffectPoisonedNop);
    SET_HANDLER(EF_INVISIBLE_RING, InvisibilityRingEffect);
    SET_HANDLER(EF_WITHIN_GLOBE_OF_INVULNERABILITY, EffectGlobeOfInvulnerability);
    SET_HANDLER(EF_PETRIFYING_GAZE, PetrifyingGaze);
    SET_HANDLER(EF_GAZE_REFLECTABLE, EffectGazeReflectableNop);
    SET_HANDLER(EF_NEEDS_PLUS3, EffectNeedsPlus3Weapon);
    SET_HANDLER(EF_FIRE_RESISTANT_RING, EffectFireResistRing);
    SET_HANDLER(EF_REGENERATION, EffectRegeneration);
    SET_HANDLER(EF_IN_MINOR_GLOBE_OF_INVULNERABILITY, EffectMinorGlobe);
    SET_HANDLER(EF_POISON_ATTACK, EffectPoisonAttack);
    SET_HANDLER(EF_PETRIFYING_TOUCH, EffectPetrifyingTouch);
    SET_HANDLER(EF_RESISTS_BLUNT, EffectHalveDamageKindLow);
    SET_HANDLER(EF_RESISTS_OTHER, EffectResistsOther);
    SET_HANDLER(EF_MENTALLY_ENFEEBLED, IntellectDrain);
    SET_HANDLER(EF_INVISIBLE_TO_ANIMALS, EffectInvisibleToAnimals);
    SET_HANDLER(EF_CONFUSING_GAZE, FeeblemindGaze);
    SET_HANDLER(EF_MAGICALLY_HIGHLIGHTED, EffectMagicallyHighlighted);
    SET_HANDLER(EF_REFLECTS_GAZE, HighlightedEffectTail);
    SET_HANDLER(EF_IMMUNE_TO_DRAGON_BREATH, EffectImmuneDragonBreath);
    SET_HANDLER(EF_WEARING_MAGICAL_BOOTS, EffectMagicalBootsSpeed);
    SET_HANDLER(EF_SLAYER_WEAPON, EffectSlayerDamage);
    SET_HANDLER(EF_IMMUNE_TO_DISEASE, EffectImmuneDisease);
    SET_HANDLER(EF_CONFUSED_BERSERK, BerserkEffect);
    SET_HANDLER(EF_CARRYING_MAGICAL_STONE, EffectMagicalStone);
    SET_HANDLER(EF_FIRE_HEALS, EffectFireHeals);
    SET_HANDLER(EF_HALF_DAMAGE_BELOW_PLUS3, EffectHalveDamageBelowPlus3);
    SET_HANDLER(EF_HALF_DAMAGE_BELOW_PLUS4, EffectHalveDamageBelowPlus4);
    SET_HANDLER(EF_SLAIN_BY_BLESSED_BOLTS, EffectSlainByBlessedBolts);
    SET_HANDLER(EF_STRONG_POISON_ATTACK, EffectStrongPoisonAttack);
    SET_HANDLER(87, EffectMarkerNop);
    SET_HANDLER(EF_PARALYZING_ATTACK, EffectParalyzeAdjacentTarget);
    SET_HANDLER(EF_WEARING_MAGICAL_CLOAK, EffectDisplacement);
    SET_HANDLER(EF_IMMUNE_TO_FEAR, EffectImmuneFear);
    SET_HANDLER(EF_IMMUNE_TO_FIRE, EffectImmuneFire);
    SET_HANDLER(EF_CON_SAVE_BONUS, EffectConSaveBonus);
    SET_HANDLER(EF_ELF_TRAIT, EffectElfTrait);
    SET_HANDLER(EF_SHORT_RACE_SAVES, EffectConSaveBonusMagic);
    SET_HANDLER(EF_IMMUNE_TO_COLD, EffectImmuneCold);
    SET_HANDLER(EF_RANDOM_SECOND_ATTACKS, EffectRandomSecondAttacks);
    SET_HANDLER(EF_TERRIFY_AURA, EffectTerrifyAura);
    SET_HANDLER(EF_DRAIN_LEVEL, EffectDrainOneLevel);
    SET_HANDLER(EF_DRAIN_TWO_LEVELS, EffectDrainTwoLevels);
    SET_HANDLER(EF_NEEDS_PLUS1, EffectNeedsPlus1Weapon);
    SET_HANDLER(EF_FIRE_HIT_4D6, EffectFireDamage4d6);
    SET_HANDLER(EF_RANGER_VS_GIANTS, EffectRangerGiantDamage);
    SET_HANDLER(EF_STUNNED, EffectStunned);
    SET_HANDLER(EF_BERSERK, CharmEffect);
    SET_HANDLER(EF_FIRE_HIT_2D6, EffectFireDamage2d6);
    SET_HANDLER(109, EffectMarkerNop);
    SET_HANDLER(EF_CURE_DISEASE_USED, EffectPaladinCureUses);
    SET_HANDLER(EF_FRIGHTENED, EffectFrightenedEnd);
    SET_HANDLER(EF_ZAP_ATTACKERS, EffectZapAttackers);
    SET_HANDLER(EF_GIANT_STRENGTH, EffectGiantStrength);
    SET_HANDLER(EF_PARALYZING_GAZE, ParalyzingGaze);
    SET_HANDLER(EF_VORPAL_WEAPON, EffectVorpalWeapon);
    SET_HANDLER(EF_CHANGING_WEAPON, EffectChangingWeaponPlus4);
    SET_HANDLER(EF_EYE_RAYS, MonsterRayAttack);
    SET_HANDLER(EF_DANCING, EffectDancing);
    SET_HANDLER(EF_RESIST_FIRE_DRUID, EffectResistFireDruid);
    SET_HANDLER(EF_TERRIFIED, EffectTerrified);
    SET_HANDLER(EF_FIRE_TOUCH, EffectFireTouch);
    SET_HANDLER(EF_IRON_SKIN, EffectIronSkin);
    SET_HANDLER(EF_SHIELDED_BY_MIND_BLANK, EffectMindBlank);
    SET_HANDLER(EF_NEEDS_PLUS2, EffectNeedsPlus2Weapon);
    SET_HANDLER(EF_GAZE_IMMUNE, EffectGazeImmune);
    SET_HANDLER(EF_ITEM_POWER, EffectToggleItemEffect);
}

/*
 * StripChar   [$26e02]
 * Removes every occurrence of the character from the string.
 */
void StripChar(char *str, int16_t ch)
{
    uint8_t *from = (uint8_t *)str, *to = (uint8_t *)str;

    while (*from) {
        if (*from != (uint8_t)ch)
            *to++ = *from;
        from++;
    }
    *to = 0;
}

/*
 * MakeFileName   [$26e2a]
 * Turns a name into a file name: no forbidden characters, at most 8
 * characters, upper case.
 */
void MakeFileName(char *name)
{
    uint8_t i;

    for (i = 0; i < BAD_CHAR_COUNT; i++)
        StripChar(name, (int8_t)BadFileNameChars[i]);
    name[FILE_NAME_LENGTH] = 0;
    UpperCaseString(name);
}

/*
 * SetLoadGroup   [$26e66]
 * Sets LoadGroup, the disk (resource group) LoadDataFile reads its
 * files from.
 */
void SetLoadGroup(int16_t group)
{
    LoadGroup = (int8_t)group;
}

/*
 * ReadDataFileBlock   [$26e6e]
 * Called by LoadFromDisk with the open .GLB file: reads the entry wanted
 * (DataFileEntryId, or else file number * 100 + entry) into
 * DataFileBuffer.  When neither id is in the file nothing is read and
 * the size is 0, which still counts as done.  Returns 1 when done, 0 on
 * an error.
 */
int32_t ReadDataFileBlock(int16_t file)
{
    int16_t index;
    int32_t length;

    index = GlibFileHasEntry(file, DataFileEntryId);
    if (index < 0)
        return 0;
    if (index == 0) {
        index = GlibFileHasEntry(file, DataFileNumber * 100 + DataFileEntryId);
        if (index < 0)
            return 0;
    }
    if (index == 0) {
        DataBlockSize = 0;
        return 1;
    }
    length = GlibFileSeekItem(file, index);
    if (length < 0 || (int32_t)FileRead(file, DataFileBuffer, (int16_t)length) != length)
        return 0;
    DataBlockSize = (uint16_t)length;
    return 1;
}

/*
 * LoadDataFile   [$26eea]
 * Loads entry number `entry' of the data file `name' (ending with a
 * digit, e.g. "GEO1") into buffer and stores its size in *size_out: from
 * the resource "GEO<entry>" when it is in memory, else from "GEO.glb" on
 * disk.  (The two words before entry are not used; the callers pass 0.)
 */
void LoadDataFile(char *name, int16_t unused1, int16_t unused2, int16_t entry, uint16_t *size_out,
                  void *buffer)
{
    char resource[79];          /* the name without its digit, then + entry */
    char glb_name[79];
    int16_t last;
    int16_t number;
    uint8_t *addr;

    last = strlen(name) - 1;
    if (!IsDigitChar((int8_t)name[last])) {
        ShowError(MsgLoadingAsData, name);
        return;
    }
    number = (int8_t)name[last] - '0';
    strcpy(resource, name);
    resource[last] = 0;
    FormatTo(glb_name, FmtGlbName, resource);
    resource[5] = 0;
    FormatTo(resource + strlen(resource), FmtEntryNumber, (uint8_t)entry);

    if (SetupResourceGroup(resource, RESOURCE_DATA)) {
        DataBlockSize = (uint16_t)ResourceSize(RESOURCE_DATA);
        addr = ResourceAddr(RESOURCE_DATA);
        MoveMem(addr, buffer, DataBlockSize);
    } else {
        DataFileEntryId = (uint8_t)entry;
        DataFileNumber = number;
        DataFileBuffer = buffer;
        DataFileName = glb_name;
        LoadFromDisk(LoadGroup, glb_name, FILE_READ, FUNCTION_AS(FileCallback, ReadDataFileBlock));
        AppendToLastGroup(buffer, DataBlockSize);
    }
    FreeResource(RESOURCE_DATA);
    *size_out = DataBlockSize;
}
