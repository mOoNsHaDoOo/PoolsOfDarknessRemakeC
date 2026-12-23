/* show_character_sheet.c - module m309c4 ($309C4-$30F18) of the original program.
 *
 * The character sheet of the current character: name, status, sex, age,
 * alignment, race, class, levels, experience, the six abilities, money,
 * combat values and the readied weapon and armour.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char LabelStatus[];        /* $30EC0 */
extern __far char FmtYears[];           /* $30EC8 age */
extern __far char FmtTwoClasses[];      /* $30ED1 "%s/%s": class / former class */
extern __far char LabelLevel[];         /* $30ED7 */
extern __far char EmptyLevels[];        /* $30EDD "" */
extern __far char FmtAppendNumber[];    /* $30EDE "%s%d" */
extern __far char FmtTwoLevels[];       /* $30EE3 "%s/%s" */
extern __far char FmtAppendSlash[];     /* $30EE9 "%s/" */
extern __far char FmtAppendText[];      /* $30EED "%s%s" */
extern __far char LabelExperience[];    /* $30EF2 */
extern __far char LabelStr[];           /* $30EFE */
extern __far char LabelInt[];           /* $30F03 */
extern __far char LabelWis[];           /* $30F08 */
extern __far char LabelDex[];           /* $30F0D */
extern __far char LabelCon[];           /* $30F12 */
extern __far char LabelCha[];           /* $30F17 */


/* the name tables (StatusNames, SexNames, RaceNames, ...) are declared in
 * pod_vars.h */

/* PrintItemName takes the owner as two words it does not read */
#define OWNER_WORDS(pl)  (int16_t)(ADDR_TO_ULONG(pl) >> 16), (int16_t)ADDR_TO_ULONG(pl)

static char *ability_label(int8_t ability)
{
    switch (ability) {
    case AB_STR: return LabelStr;
    case AB_INT: return LabelInt;
    case AB_WIS: return LabelWis;
    case AB_DEX: return LabelDex;
    case AB_CON: return LabelCon;
    case AB_CHA: return LabelCha;
    }
    return NULL;
}

/*
 * ShowCharacterSheet   [$309c4]
 * A human who changed class shows "class/former class" once the former
 * class works again (its level below the new one), and the levels as
 * "new/former"; anybody else shows the level of every class (former and
 * current levels added) separated by '/'.
 */
void ShowCharacterSheet(void)
{
    char text[81];
    int8_t cls;
    int8_t dual_class = 0;
    int8_t separator;
    int8_t ability;

    SheetPlayer = CurrentPlayer;
    DrawCharacterFrame();
    PrintPlayerName(SheetPlayer, 1, 1, 0);
    PrintAt(20, 1, COLOUR_WHITE, 0, LabelStatus);
    PrintAt(27, 1, COLOUR_NORMAL, 0, StatusNames[(int8_t)SheetPlayer->status]);
    strcpy(text, SexNames[(int8_t)SheetPlayer->sex]);
    PrintAt(1, 3, COLOUR_WHITE, 0, text);
    PrintAt(8, 3, COLOUR_WHITE, 0, FormatText(FmtYears, SheetPlayer->age));
    strcpy(text, AlignmentNames[(int8_t)SheetPlayer->alignment]);
    PrintAt(1, 4, COLOUR_WHITE, 0, text);
    strcpy(text, RaceNames[(int8_t)SheetPlayer->race]);
    PrintAt(20, 4, COLOUR_WHITE, 0, text);

    /* class */
    strcpy(text, ClassNames[(int8_t)SheetPlayer->char_class]);
    if (SheetPlayer->race == RACE_HUMAN) {
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            if (SheetPlayer->level_former[cls] == 0)
                continue;
            dual_class = 1;
            if (DualClassLevel(SheetPlayer) > SheetPlayer->level_former[cls]) {
                strcpy(text, FormatText(FmtTwoClasses, text, ClassNames[cls]));
                cls = CLASS_COUNT - 1;
            }
        }
    }
    PrintAt(1, 5, COLOUR_WHITE, 0, text);

    /* levels */
    PrintAt(1, 7, COLOUR_WHITE, 0, LabelLevel);
    strcpy(text, EmptyLevels);
    if (dual_class) {
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            if (SheetPlayer->level[cls] > 0) {
                strcpy(text, FormatText(FmtAppendNumber, text,
                                                (uint16_t)SheetPlayer->level[cls]));
                cls = CLASS_COUNT - 1;
            }
        }
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            if (DualClassLevel(SheetPlayer) > SheetPlayer->level_former[cls] &&
                SheetPlayer->level_former[cls] > 0) {
                strcpy(text, FormatText(FmtTwoLevels, text,
                                                ByteToText(SheetPlayer->level_former[cls])));
                cls = CLASS_COUNT - 1;
            }
        }
    } else {
        separator = 0;
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            if (SheetPlayer->level[cls] == 0)
                continue;
            if (separator)
                strcpy(text, FormatText(FmtAppendSlash, text));
            strcpy(text, FormatText(FmtAppendText, text,
                                            ByteToText(SheetPlayer->level[cls] +
                                                       SheetPlayer->level_former[cls])));
            separator = 1;
        }
    }
    PrintAt(7, 7, COLOUR_WHITE, 0, text);

    /* experience, centred in columns 20-39 */
    PrintAt(24, 6, COLOUR_WHITE, 0, LabelExperience);
    strcpy(text, LongToText(SheetPlayer->experience));
    PrintAt((20 - StrLength(text)) / 2 + 20, 7, COLOUR_NORMAL, 0, text);

    for (ability = AB_STR; ability <= AB_CHA; ability++) {
        strcpy(text, ability_label(ability));
        PrintAt(1, ability + 9, COLOUR_NORMAL, 0, text);
        PrintAbilityScore(ability, 0);
    }
    ShowMoney();
    ShowCombatStats();
    if (SheetPlayer->readied[RD_WEAPON] != NULL)
        PrintItemName(OWNER_WORDS(SheetPlayer), SheetPlayer->readied[RD_WEAPON], 1, 21, 0, 1);
    if (SheetPlayer->readied[RD_ARMOR] != NULL)
        PrintItemName(OWNER_WORDS(SheetPlayer), SheetPlayer->readied[RD_ARMOR], 1, 22, 0, 1);
}
