/* modify_character.c - module m3b04e ($3B04E-$3B3B8) of the original program.
 *
 * The "Modify" command of the character sheet: a freshly made character
 * (or one with the starting experience of the game) can have his ability
 * scores, name and maximum hit points changed.  Each field has its own
 * editor (ModifyStrength ... EditCharacterName); the hit point editor is
 * here.  The old values are saved first, so that "Exit" can undo.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

/* DATA hunk objects (asm/data*.asm) */
extern uint8_t ModifyField;             /* $72368 field being edited (MODIFY_*) */
extern uint8_t NameCursor;              /* $74F91 cursor in the name editor */
extern uint8_t ModifyDone;              /* $74F92 the editor is left */
extern uint8_t SavedHpMax;              /* $77AF5 */
extern char *MsgCannotBeModified;       /* text: "... can't be modified" */
extern uint8_t SavedAbilities[6];       /* ability scores before the changes */
extern uint8_t SavedExcStrength;        /* exceptional strength before */
extern char SavedName[];                /* name before */
extern uint8_t NameEditing;           /* set when the editor starts */
/* code hunk texts */
extern __far char ModifyCheatWord[];    /* $3B382 program argument that allows any change */
extern __far char FmtCannotModify[];    /* $3B38A "%s%s" */
extern __far char ModifyTitle[];        /* $3B38F title of the menu */
extern __far char ModifyMenuText[];     /* $3B397 the menu entries */

/* the fields of the modify screen */
enum { MODIFY_STR, MODIFY_INT, MODIFY_WIS, MODIFY_DEX, MODIFY_CON, MODIFY_CHA,
       MODIFY_NAME, MODIFY_HP };

/* the entries of the modify menu */
enum { MOD_NEXT, MOD_PREVIOUS, MOD_ADD, MOD_SUB, MOD_KEEP, MOD_EXIT };

/* experience of a new character at the levels the game starts with */
#define START_XP_1   1500001L
#define START_XP_2   750000L
#define START_XP_3   500000L

/*
 * ModifyHitPoints   [$3b04e]
 * The hit point field: "Add"/"Sub" (or the keypad) change the maximum by
 * one, within the limits the classes and levels allow; the character is
 * fully healed to it.  "Next"/"Previous" move to the strength field or
 * back to the name (the line before it when the name cannot be edited).
 */
void ModifyHitPoints(int16_t choice)
{
    switch ((uint8_t)choice) {
    case MOD_NEXT:
    case KEYPAD(4):
    case KEYPAD(5):
        SelectModifyField(MODIFY_STR);
        break;
    case MOD_PREVIOUS:
    case KEYPAD(7):
    case KEYPAD(8):
        if (!IsModifyingNewCharacter())
            SelectModifyField(MODIFY_NAME);
        else
            SelectModifyField(MODIFY_CHA);
        break;
    case MOD_ADD:
    case KEYPAD(2):
        CurrentPlayer->hp_max++;
        if ((uint8_t)MaxPossibleHitPoints(CurrentPlayer) < CurrentPlayer->hp_max)
            CurrentPlayer->hp_max = MaxPossibleHitPoints(CurrentPlayer);
        CurrentPlayer->hp = CurrentPlayer->hp_max;
        break;
    case MOD_SUB:
    case KEYPAD(6):
        CurrentPlayer->hp_max--;
        if (CurrentPlayer->hp_max < (uint8_t)MinimumMaxHp(CurrentPlayer))
            CurrentPlayer->hp_max = MinimumMaxHp(CurrentPlayer);
        CurrentPlayer->hp = CurrentPlayer->hp_max;
        break;
    case MOD_KEEP:
        CommitModifyCharacter();
        break;
    case MOD_EXIT:
        UndoModifyCharacter();
        break;
    }
    DrawModifyField(0, MODIFY_HP);
}

/*
 * ModifyCharacter   [$3b170]
 * Only a character with one of the starting experience values can be
 * modified (the original also accepts a program argument equal to a cheat
 * word, but compares the pointer with the address of its own text, so
 * that never happens).  Saves the old values, then runs the editor of the
 * selected field until ModifyDone is set (by "Keep" or "Exit").
 */
void ModifyCharacter(void)
{
    int8_t i;
    uint8_t choice;   /* undefined before the first menu (the original's D2):
                     * only the name field, which ignores it, skips the menu */

    if (CurrentPlayer->experience != START_XP_1 &&
        CurrentPlayer->experience != START_XP_2 &&
        CurrentPlayer->experience != START_XP_3 &&
        GetProgramArg(3) != (int32_t)ModifyCheatWord) {             /* sic */
        ShowMessageLine((int32_t)FmtCannotModify, 4, 0, CurrentPlayer->name, MsgCannotBeModified);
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
        DrawModifyField(0, MODIFY_NAME);
    SelectModifyField(MODIFY_STR);
    DrawModifyField(1, ModifyField);
    ModifyDone = 0;
    NameEditing = 1;
    ModifyDone = 0;

    while (!ModifyDone) {
        if (ModifyField != MODIFY_NAME) {
            SetModifyFieldClicked(0);
            MenuInitEntries(5);
            choice = ModifyMenuChoice((int32_t)ModifyTitle, (int32_t)ModifyMenuText, 1, 0);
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
            case MODIFY_STR:  ModifyStrength(choice); break;
            case MODIFY_INT:  ModifyIntelligence(choice); break;
            case MODIFY_WIS:  ModifyWisdom(choice); break;
            case MODIFY_DEX:  ModifyDexterity(choice); break;
            case MODIFY_CON:  ModifyConstitution(choice); break;
            case MODIFY_CHA:  ModifyCharisma(choice); break;
            case MODIFY_NAME: EditCharacterName(); break;
            case MODIFY_HP:   ModifyHitPoints(choice); break;
            }
        }
        ShowCombatStats();
        DrawModifyField(1, ModifyField);
    }
}
