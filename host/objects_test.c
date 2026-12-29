/* objects_test.c - POD_TEST_OBJECTS=1: a test of the objects of the DATA
 * hunk as tools/gen_hostdata.py lays them out and of the device list of dos
 * (docs/PORTING.md, phase 3, "oggetti e volumi").
 *
 *   SDL_VIDEODRIVER=dummy POD_TEST_OBJECTS=1 POD_DATA=<folder of the game> \
 *       build/host/pod
 *
 * The objects the original reads past their end, or that have two names,
 * must be where the original has them: the next one right after, the
 * shared bytes once.  The device list must give DF0: with a disk in it, an
 * empty DF1:, a volume for each folder of POD_DATA and SYS:.  Every check
 * is printed; the exit code is the number of failed checks.
 */
#include <stdio.h>
#include <string.h>
#include "host.h"
#include "dir_paths.h"
#include "journal_word_check.h"

/* objects of the game that only their own source declares */
extern uint8_t BlowsHit[3];
extern uint8_t BlowsTried[3];
extern int8_t AttacksLeft;
extern uint8_t WeaponShape;
extern int8_t CombatWallWest;
extern uint8_t DeployMasks[];
extern uint8_t CombatEndEffects[15];
extern uint16_t KeypadDigitKeys[];
extern struct JournalQuestion JournalQuestions[21];

static int failures;

static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        failures++;
}

#define SAME(a, b)   check((uintptr_t)(a) == (uintptr_t)(b), #a " == " #b)
/* (an address past the end of a variable as a number: gcc -O2 warns about the
 * pointer, -Warray-bounds) */
#define PAST(var, n) ((uintptr_t)&(var) + (n))

static void objects(void)
{
    /* a table and the object after it, two names for the same bytes */
    SAME(&FirstSpellTarget, &SpellTargets[1]);
    SAME(&PlayerChoiceMode, (char *)&SpellTargets[0] + 2);
    SAME(&MenuEntries[38], &SpellTargets[0]);
    SAME(&AttacksLeft, &BlowsHit[1]);
    SAME(&BlowsTried[0], &BlowsHit[2]);
    SAME(&WeaponShape, &BlowsTried[1]);
    SAME(&CombatTileInfo[0], &DirDY[5]);
    SAME(&CombatantPos[0], &DeployMasks[522]);
    SAME(&SpellNames[0], &JournalQuestions[20].word[2]);
    /* read past the end into the next object */
    SAME(&CombatEndEffects[0], &DiseaseEffects[0] + 4);
    check(KeypadDigitKeys[8] == 0x81, "KeypadDigitKeys[8] == 0x81 (the keypad 9)");
    /* a group of variables read, written or cleared at once */
    SAME(&PartyY, &PartyX + 1);
    SAME(&SquareFlagsHere, PAST(PartyX, 4));       /* and a byte with no name: */
    SAME(&CombatWallWest, PAST(PartyX, 6));         /* POSITION_SIZE stops before */
    SAME(&CurrentWallSlot, &CurrentWallSet + 1);
}

static void devices(void)
{
    char df0[] = "DF0", df1[] = "df1", dh0[] = "DH0", none[] = "XY9";
    char save[] = "SAVE", sys[] = "SYS", disk1[] = "disk1";
    char *dev;

    check(IsVolumeMounted(df0) == 1, "IsVolumeMounted(\"DF0\") == 1: a disk in it");
    check(IsVolumeMounted(df1) == 0, "IsVolumeMounted(\"df1\") == 0: empty drive");
    check(IsVolumeMounted(dh0) == 1, "IsVolumeMounted(\"DH0\") == 1");
    check(IsVolumeMounted(none) == -1, "IsVolumeMounted(\"XY9\") == -1: no device");
    dev = VolumeDeviceName(sys, 1);
    check(dev != NULL && strcmp(dev, "DF0") == 0, "VolumeDeviceName(\"SYS\", assign) == \"DF0\"");
    dev = VolumeDeviceName(save, 2);
    check(dev != NULL && strncmp(dev, "DH", 2) == 0, "VolumeDeviceName(\"SAVE\", volume) == DHn");
    dev = VolumeDeviceName(disk1, 2);
    check(dev != NULL && strncmp(dev, "DH", 2) == 0, "VolumeDeviceName(\"disk1\", volume) == DHn");
}

int HostObjectsTest(void)
{
    objects();
    devices();
    printf("objects test: %d failed\n", failures);
    return failures;
}
