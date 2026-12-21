/* modify_character.c - module m3b04e ($3B04E-$3B3B8) of the original program.
 *
 * The modify command of the character sheet: a freshly made character
 * (or one with the starting experience of the game) can have his ability
 * scores, name and maximum hit points changed.  Each field has its own
 * editor (ModifyStrength ... EditCharacterName); the hit point editor is
 * here.  The old values are saved first, so that exit can undo.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

/* DATA hunk objects (asm/data*.asm) */
extern char *MsgCannotBeModified;       /* message: the character cannot be changed any more */
/* code hunk texts */
extern __far char ModifyCheatWord[];    /* $3B382 program argument that allows any change */
extern __far char FmtCannotModify[];    /* $3B38A "%s%s" */
extern __far char ModifyTitle[];        /* $3B38F title of the menu */
extern __far char ModifyMenuText[];     /* $3B397 the menu entries */

/*
 * ModifyHitPoints   [$3b04e]
 * The hit point field: add/subtract (or the keypad) change the maximum by
 * one, within the limits the classes and levels allow; the character is
 * fully healed to it.  Next/previous move to the strength field or
 * back to the name (the line before it when the name cannot be edited).
 */
void ModifyHitPoints(int16_t choice)
{
    switch ((uint8_t)choice) {
    case MODIFY_NEXT:
    case KEY_NEXT1:
    case KEY_NEXT2:
        SelectModifyField(FIELD_STR);
        break;
    case MODIFY_PREVIOUS:
    case KEY_PREV1:
    case KEY_PREV2:
        if (!IsModifyingNewCharacter())
            SelectModifyField(FIELD_NAME);
        else
            SelectModifyField(FIELD_CHA);
        break;
    case MODIFY_ADD:
    case KEYPAD_RIGHT:
        CurrentPlayer->hp_max++;
        if ((uint8_t)MaxPossibleHitPoints(CurrentPlayer) < CurrentPlayer->hp_max)
            CurrentPlayer->hp_max = MaxPossibleHitPoints(CurrentPlayer);
        CurrentPlayer->hp = CurrentPlayer->hp_max;
        break;
    case MODIFY_SUB:
    case KEYPAD_LEFT:
        CurrentPlayer->hp_max--;
        if (CurrentPlayer->hp_max < (uint8_t)MinimumMaxHp(CurrentPlayer))
            CurrentPlayer->hp_max = MinimumMaxHp(CurrentPlayer);
        CurrentPlayer->hp = CurrentPlayer->hp_max;
        break;
    case MODIFY_KEEP:
        CommitModifyCharacter();
        break;
    case MODIFY_EXIT:
        UndoModifyCharacter();
        break;
    }
    DrawModifyField(0, FIELD_HP);
}

/*
 * ModifyCharacter   [$3b170]
 * Only a character with one of the starting experience values can be
 * modified (the original also accepts a program argument equal to a cheat
 * word, but compares the pointer with the address of its own text, so
 * that never happens).  Saves the old values, then runs the editor of the
 * selected field until ModifyDone is set (by keep or exit).
 */
void ModifyCharacter(void)
{
    int8_t i;
    uint8_t choice;   /* undefined before the first menu (the original's D2):
                     * only the name field, which ignores it, skips the menu */

    if (CurrentPlayer->experience != START_XP_SINGLE &&
        CurrentPlayer->experience != START_XP_DOUBLE &&
        CurrentPlayer->experience != START_XP_TRIPLE &&
        GetProgramArg(3) != ModifyCheatWord) {      /* sic: compares the pointers */
        ShowMessageLine(FmtCannotModify, COLOUR_WARNING, 0, CurrentPlayer->name,
                        MsgCannotBeModified);
        return;
    }

    ShowCharacterSheet();
    for (i = 0; i < 6; i++)
        SavedAbilities[i] = CurrentPlayer->ability[i].current;
    SavedExcStrength = CurrentPlayer->exc_strength;
    SavedHpMax = CurrentPlayer->hp_max;
    strcpy(SavedName, CurrentPlayer->name);
    NameCursor = 0;
    if (!IsModifyingNewCharacter())
        DrawModifyField(0, FIELD_NAME);
    SelectModifyField(FIELD_STR);
    DrawModifyField(1, ModifyField);
    ModifyDone = 0;
    NameEditing = 1;
    ModifyDone = 0;

    while (!ModifyDone) {
        if (ModifyField != FIELD_NAME) {
            SetModifyFieldClicked(0);
            MenuInitEntries(5);
            choice = ModifyMenuChoice(ModifyTitle, ModifyMenuText, 1, 0);
            if (ModifyFieldClicked()) {
                /* a click on another field of the sheet selects it */
                DrawModifyField(0, ModifyField);
                SelectModifyField(choice);
            }
        }
        if (ModifyFieldClicked()) {
            SetModifyFieldClicked(0);
        } else {
            switch (ModifyField) {
            case FIELD_STR:  ModifyStrength(choice); break;
            case FIELD_INT:  ModifyIntelligence(choice); break;
            case FIELD_WIS:  ModifyWisdom(choice); break;
            case FIELD_DEX:  ModifyDexterity(choice); break;
            case FIELD_CON:  ModifyConstitution(choice); break;
            case FIELD_CHA:  ModifyCharisma(choice); break;
            case FIELD_NAME: EditCharacterName(); break;
            case FIELD_HP:   ModifyHitPoints(choice); break;
            }
        }
        ShowCombatStats();
        DrawModifyField(1, ModifyField);
    }
}
