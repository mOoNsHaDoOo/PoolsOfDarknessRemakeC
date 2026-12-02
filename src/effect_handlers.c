/* effect_handlers.c - module m26880 ($26880-$27030) of the original program.
 *
 * The last effect handlers (see snakes_effect.c) and the table of all the
 * handlers; then the loading of the game data files (.GLB groups of
 * numbered entries, or a resource already in memory).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * InstallEffectHandlers stays in assembler (asm/m26880.asm): two of the
 * handlers it installs are the "rts" at the end of other functions
 * ($24270 after CharmedEffect, $256B2 after EffectMagicallyHighlighted),
 * which C cannot point to.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern uint8_t GameMode;          /* $75B12 GM_* */
extern uint8_t EffectHandlersDisabled;    /* $77703 CallEffectHandler calls the stand-in handler */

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

#define DMG_FIRE            0x01
#define DMG_MAGIC           0x08
#define DMG_GAZE            0x10
#define DAMAGE_HALF_ON_SAVE 2
#define SAVE_VS_SPELL       4
#define FIRE_ABSORBED_PER_LEVEL 12

#define RESOURCE_DATA       0x13        /* resource slot of a data file */
#define FILE_NAME_LENGTH    8
#define BAD_CHAR_COUNT      17

/*
 * EffectArmorClassMinus4   [$26880]
 * The creature is 4 easier to hit.
 */
void EffectArmorClassMinus4(struct Player *pl, struct Effect *ef, int16_t removing)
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
 * EffectDamageAndHitMinus2   [$2691a]
 * -2 to the damage (not below 0) and to hit.
 */
void EffectDamageAndHitMinus2(void)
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
    DamagePlayer(target, damage, DAMAGE_HALF_ON_SAVE, saved);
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
 */
void EffectNeedsPlus2Weapon(void)
{
    EffectNeedsMagicWeapon(2);
}

/*
 * EffectAutoSaveDamageBit4   [$269de]
 * Gazes (damage kind $10) always miss their saving throw roll: the
 * bonus is set to 20.
 */
void EffectAutoSaveDamageBit4(void)
{
    if (DamageType & DMG_GAZE)
        SaveRollValue = 20;
}

/*
 * EmptyEffectHandler5   [$269f0]
 */
void EmptyEffectHandler5(void)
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
 * StripChar   [$26e02]
 * Removes every occurrence of the character from the string.
 */
void StripChar(uint8_t *str, int16_t ch)
{
    uint8_t *from = str, *to = str;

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
void MakeFileName(uint8_t *name)
{
    uint8_t i;

    for (i = 0; i < BAD_CHAR_COUNT; i++)
        StripChar(name, (int8_t)BadFileNameChars[i]);
    name[FILE_NAME_LENGTH] = 0;
    UpperCaseString(name);
}

/*
 * SetLoadGroup   [$26e66]
 */
void SetLoadGroup(int16_t group)
{
    LoadGroup = (int8_t)group;
}

/*
 * ReadDataFileBlock   [$26e6e]
 * Called by LoadFromDisk with the open .GLB file: reads the entry wanted
 * (DataFileEntryId, or else file number * 100 + entry) into
 * DataFileBuffer.  An entry that exists but is empty gives size 0.
 * Returns 1 when done, 0 on an error.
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
    if (length < 0 || (int32_t)FileRead(file, (int32_t)DataFileBuffer, (int16_t)length) != length)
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
void LoadDataFile(uint8_t *name, int16_t unused1, int16_t unused2, int16_t entry, uint8_t *size_out, uint8_t *buffer)
{
    char resource[79];          /* the name without its digit, then + entry */
    char glb_name[79];
    int16_t last;
    int16_t number;
    int32_t addr;

    last = strlen((char *)name) - 1;
    if (!IsDigitChar((int8_t)name[last])) {
        ShowError((int32_t)MsgLoadingAsData, name);
        return;
    }
    number = (int8_t)name[last] - '0';
    strcpy(resource, (char *)name);
    resource[last] = 0;
    FormatTo((int32_t)glb_name, (int32_t)FmtGlbName, resource);
    resource[5] = 0;
    FormatTo((int32_t)(resource + strlen(resource)), (int32_t)FmtEntryNumber, (uint8_t)entry);

    if (SetupResourceGroup((int32_t)resource, RESOURCE_DATA)) {
        DataBlockSize = (uint16_t)ResourceSize(RESOURCE_DATA);
        addr = ResourceAddr(RESOURCE_DATA);
        MoveMem((uint8_t *)addr, buffer, DataBlockSize);
    } else {
        DataFileEntryId = (uint8_t)entry;
        DataFileNumber = number;
        DataFileBuffer = buffer;
        DataFileName = glb_name;
        LoadFromDisk(LoadGroup, (uint8_t *)glb_name, 0, (uint8_t *)ReadDataFileBlock);
        AppendToLastGroup((int32_t)buffer, DataBlockSize);
    }
    FreeResource(RESOURCE_DATA);
    *(uint16_t *)size_out = DataBlockSize;
}
