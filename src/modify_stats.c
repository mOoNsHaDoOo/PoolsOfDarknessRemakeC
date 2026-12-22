/* modify_stats.c - module m39e18 ($39E18-$3B020) of the original program.
 *
 * The modify screen of a character: each ability is raised or lowered
 * within the limits of race, sex and class (exceptional strength for the
 * fighting classes), the hit points follow the constitution, the name is
 * edited in place; the exit entry keeps the changes, the undo entry
 * restores the values
 * saved when the screen opened.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"

#define NAME_MAX      15

#define KEYPAD_DELETE KEYPAD(10)  /* KEY_DEL */
#define KEY_TYPED     (-1)        /* a character to insert in the name */

extern uint8_t ModifyClicked;             /* $74F90 a field of the sheet was clicked */
extern uint8_t NameKeyFromKeypad;         /* $77B1F the last key came from the keypad */
extern uint16_t KeypadDigitKeys[];        /* $71DB6 the keys '1'..'9' stand for (keypad) */

extern __far char MsgNameInParty[];      /* $3B020 */
extern __far char MsgNameInParty2[];     /* $3B037 same text */

#define LIMITS(pl)     (&RaceAbilityLimits[(int8_t)(pl)->race])
#define CUR(ab)        (CurrentPlayer->ability[ab].current)

enum { ACT_NONE, ACT_NEXT, ACT_PREV, ACT_UP, ACT_DOWN, ACT_KEEP, ACT_UNDO };

/* what an answer of the modify menu does */
static int16_t modify_action(uint8_t key)
{
    switch (key) {
    case MODIFY_NEXT:     case KEY_NEXT1: case KEY_NEXT2: return ACT_NEXT;
    case MODIFY_PREVIOUS: case KEY_PREV1: case KEY_PREV2: return ACT_PREV;
    case MODIFY_ADD:      case KEYPAD_RIGHT:              return ACT_UP;
    case MODIFY_SUB:      case KEYPAD_LEFT:               return ACT_DOWN;
    case MODIFY_KEEP:                                     return ACT_KEEP;
    case MODIFY_EXIT:                                     return ACT_UNDO;
    }
    return ACT_NONE;
}

/*
 * SetModifyFieldClicked   [$39e18]
 * Records whether the player has clicked a field of the Modify screen
 * (instead of choosing a word of the menu).
 */
void SetModifyFieldClicked(int16_t clicked)
{
    ModifyClicked = (uint8_t)clicked;
}

/*
 * ModifyFieldClicked   [$39e20]
 * True when the last choice was a click on a field of the Modify screen.
 */
int8_t ModifyFieldClicked(void)
{
    return (int8_t)ModifyClicked;
}

/*
 * MinimumMaxHp   [$39e28]
 * The lowest maximum hit points the character's levels allow: one point
 * per hit die (one more for rangers and knights) and the fixed points per
 * level beyond the hit dice, plus the constitution bonus when positive,
 * divided among the classes.
 */
int8_t MinimumMaxHp(Player *pl)
{
    int16_t bonus = 0, hp = 0;
    uint8_t classes = 0, extra;
    int8_t cls;

    for (cls = 0; cls <= 6; cls++) {
        if (pl->level[cls] == 0)
            continue;
        if (pl->level[cls] < MaxHitDiceLevels[cls]) {
            hp += pl->level[cls];
            classes++;
            if (cls == CL_RANGER || cls == CL_KNIGHT)
                hp++;
            bonus += (int8_t)ConHpAdjustment(pl, cls) * pl->level[cls];
        } else {
            classes++;
            extra = pl->level[cls] - MaxHitDiceLevels[cls] + 1;
            switch (cls) {
            case CL_CLERIC:  hp += extra * 2 + 9;  break;
            case CL_KNIGHT:  break;
            case CL_FIGHTER:
            case CL_PALADIN: hp += extra * 3 + 9;  break;
            case CL_RANGER:  hp += extra * 2 + 11; break;
            case CL_MAGE:    hp += extra + 11;     break;
            case CL_THIEF:   hp += extra * 2 + 10; break;
            }
            bonus += (int8_t)ConHpAdjustment(pl, cls) * (MaxHitDiceLevels[cls] - 1);
        }
    }
    if (bonus > 0)
        return (int8_t)((hp + bonus) / classes);
    return (int8_t)(hp / classes);
}

/*
 * UndoModifyCharacter   [$39fb4]
 * Puts back the abilities, exceptional strength, maximum hit points (the
 * character healed to them) and name saved when the screen opened,
 * recomputes the character and ends the screen.
 */
void UndoModifyCharacter(void)
{
    int8_t ab;

    for (ab = 0; ab <= 5; ab++)
        CurrentPlayer->ability[ab].current = SavedAbilities[ab];
    CurrentPlayer->exc_strength = SavedExcStrength;
    CurrentPlayer->hp_max = SavedHpMax;
    CurrentPlayer->hp = CurrentPlayer->hp_max;
    strcpy(CurrentPlayer->name, SavedName);
    RecalcStats(CurrentPlayer);
    ModifyDone = 1;
}

/*
 * CommitModifyCharacter   [$3a02c]
 * Keeps the changes: spell slots (a magic-user gets his starting spells
 * again), hit points without the constitution bonus (the average bonus
 * per class, computed in SavedHpMax), base abilities.
 * The bonuses are added up in the byte SavedHpMax and divided as an
 * unsigned value (sic): with a constitution of 6 or less (a negative
 * bonus) and two or three classes the average is wrong, e.g. -2 over two
 * classes gives 127 instead of -1, and hp_base becomes nonsense (Death
 * Knights of Krynn sums in a signed word).
 */
void CommitModifyCharacter(void)
{
    int8_t cls, ab;
#ifdef POD_FIX_BUGS
    int16_t sum;
#endif

    ComputeSpellSlots(CurrentPlayer);
    if (CurrentPlayer->level[CL_MAGE] != 0) {
        ForgetMageSpells();
        GrantStartingSpells(CurrentPlayer);
    }
#ifdef POD_FIX_BUGS
    /* fixed: the bonuses added up with their sign */
    sum = 0;
    LoopCounter = 0;                /* classes counted */
    for (cls = 0; cls <= 6; cls++) {
        if (CurrentPlayer->level[cls] == 0)
            continue;
        if (CurrentPlayer->level[cls] < MaxHitDiceLevels[cls]) {
            if (cls == CL_RANGER)
                sum += (int8_t)ConHitPointBonus(CurrentPlayer, cls) *
                       (CurrentPlayer->level[cls] + 1);
            else
                sum += (int8_t)ConHitPointBonus(CurrentPlayer, cls) * CurrentPlayer->level[cls];
        } else {
            sum += (int8_t)ConHitPointBonus(CurrentPlayer, cls) * (MaxHitDiceLevels[cls] - 1);
        }
        LoopCounter++;
    }
    SavedHpMax = (uint8_t)(sum / (int16_t)LoopCounter);
#else
    SavedHpMax = 0;
    LoopCounter = 0;                /* classes counted */
    for (cls = 0; cls <= 6; cls++) {
        if (CurrentPlayer->level[cls] == 0)
            continue;
        if (CurrentPlayer->level[cls] < MaxHitDiceLevels[cls]) {
            if (cls == CL_RANGER)
                SavedHpMax +=
                    (int8_t)ConHitPointBonus(CurrentPlayer, cls) * (CurrentPlayer->level[cls] + 1);
            else
                SavedHpMax +=
                    (int8_t)ConHitPointBonus(CurrentPlayer, cls) * CurrentPlayer->level[cls];
        } else {
            SavedHpMax +=
                (int8_t)ConHitPointBonus(CurrentPlayer, cls) * (MaxHitDiceLevels[cls] - 1);
        }
        LoopCounter++;
    }
    SavedHpMax = (uint8_t)((int16_t)SavedHpMax / (int16_t)LoopCounter);
#endif
    CurrentPlayer->hp_base = CurrentPlayer->hp_max - SavedHpMax;
    for (ab = 0; ab <= 5; ab++)
        CurrentPlayer->ability[ab].base = CurrentPlayer->ability[ab].current;
    CurrentPlayer->exc_strength_base = CurrentPlayer->exc_strength;
    ModifyDone = 1;
}

/*
 * ModifyStrength   [$3a1b8]
 * Past the racial maximum a fighter, paladin, ranger or knight raises
 * the exceptional strength instead; lowering takes the exceptional
 * strength first.
 */
void ModifyStrength(int16_t key)
{
    switch (modify_action((uint8_t)key)) {
    case ACT_NEXT: SelectModifyField(FIELD_INT); break;
    case ACT_PREV: SelectModifyField(FIELD_HP); break;
    case ACT_UP:
        CUR(AB_STR)++;
        if (LIMITS(CurrentPlayer)->str_max[(int8_t)CurrentPlayer->sex] < CUR(AB_STR)) {
            if (CUR(AB_STR) > 18 &&
                (CurrentPlayer->level[CL_FIGHTER] || CurrentPlayer->level[CL_PALADIN] ||
                 CurrentPlayer->level[CL_RANGER] || CurrentPlayer->level[CL_KNIGHT]) &&
                LIMITS(CurrentPlayer)->exc_str_max[(int8_t)CurrentPlayer->sex] >
                    CurrentPlayer->exc_strength)
                CurrentPlayer->exc_strength++;
            CUR(AB_STR) = LIMITS(CurrentPlayer)->str_max[(int8_t)CurrentPlayer->sex];
        }
        break;
    case ACT_DOWN:
        CUR(AB_STR)--;
        if (CurrentPlayer->exc_strength != 0) {
            CurrentPlayer->exc_strength--;
            CUR(AB_STR)++;
        } else {
            if (LIMITS(CurrentPlayer)->str_min[(int8_t)CurrentPlayer->sex] > CUR(AB_STR))
                CUR(AB_STR) = LIMITS(CurrentPlayer)->str_min[(int8_t)CurrentPlayer->sex];
        }
        if (CLASS_MIN(CurrentPlayer, AB_STR) > CUR(AB_STR))
            CUR(AB_STR) = CLASS_MIN(CurrentPlayer, AB_STR);
        break;
    case ACT_KEEP: CommitModifyCharacter(); break;
    case ACT_UNDO: UndoModifyCharacter(); break;
    }
    DrawModifyField(0, FIELD_STR);
}

/*
 * ModifyIntelligence   [$3a3f2]
 * Up to the racial maximum, down to the higher of the racial and class
 * minimums; next field wisdom, previous strength.
 */
void ModifyIntelligence(int16_t key)
{
    switch (modify_action((uint8_t)key)) {
    case ACT_NEXT: SelectModifyField(FIELD_WIS); break;
    case ACT_PREV: SelectModifyField(FIELD_STR); break;
    case ACT_UP:
        CUR(AB_INT)++;
        if (LIMITS(CurrentPlayer)->int_max < CUR(AB_INT))
            CUR(AB_INT) = LIMITS(CurrentPlayer)->int_max;
        break;
    case ACT_DOWN:
        CUR(AB_INT)--;
        if (LIMITS(CurrentPlayer)->int_min > CUR(AB_INT))
            CUR(AB_INT) = LIMITS(CurrentPlayer)->int_min;
        if (CLASS_MIN(CurrentPlayer, AB_INT) > CUR(AB_INT))
            CUR(AB_INT) = CLASS_MIN(CurrentPlayer, AB_INT);
        break;
    case ACT_KEEP: CommitModifyCharacter(); break;
    case ACT_UNDO: UndoModifyCharacter(); break;
    }
    DrawModifyField(0, FIELD_INT);
}

/*
 * ModifyWisdom   [$3a55a]
 * A cleric's first-level slots are reset to 1 (computed again on exit).
 */
void ModifyWisdom(int16_t key)
{
    switch (modify_action((uint8_t)key)) {
    case ACT_NEXT: SelectModifyField(FIELD_DEX); break;
    case ACT_PREV: SelectModifyField(FIELD_INT); break;
    case ACT_UP:
        CUR(AB_WIS)++;
        if (LIMITS(CurrentPlayer)->wis_max < CUR(AB_WIS))
            CUR(AB_WIS) = LIMITS(CurrentPlayer)->wis_max;
        if (CurrentPlayer->spells_per_level[SLOTS(SPELLS_CLERIC, 1)] != 0)
            CurrentPlayer->spells_per_level[SLOTS(SPELLS_CLERIC, 1)] = 1;
        break;
    case ACT_DOWN:
        CUR(AB_WIS)--;
        if (LIMITS(CurrentPlayer)->wis_min > CUR(AB_WIS))
            CUR(AB_WIS) = LIMITS(CurrentPlayer)->wis_min;
        if (CLASS_MIN(CurrentPlayer, AB_WIS) > CUR(AB_WIS))
            CUR(AB_WIS) = CLASS_MIN(CurrentPlayer, AB_WIS);
        if (CurrentPlayer->spells_per_level[SLOTS(SPELLS_CLERIC, 1)] != 0)
            CurrentPlayer->spells_per_level[SLOTS(SPELLS_CLERIC, 1)] = 1;
        break;
    case ACT_KEEP: CommitModifyCharacter(); break;
    case ACT_UNDO: UndoModifyCharacter(); break;
    }
    DrawModifyField(0, FIELD_WIS);
}

/*
 * ModifyDexterity   [$3a6ec]
 * Up to the racial maximum, down to the higher of the racial and class
 * minimums; next field constitution, previous wisdom.
 */
void ModifyDexterity(int16_t key)
{
    switch (modify_action((uint8_t)key)) {
    case ACT_NEXT: SelectModifyField(FIELD_CON); break;
    case ACT_PREV: SelectModifyField(FIELD_WIS); break;
    case ACT_UP:
        CUR(AB_DEX)++;
        if (LIMITS(CurrentPlayer)->dex_max < CUR(AB_DEX))
            CUR(AB_DEX) = LIMITS(CurrentPlayer)->dex_max;
        break;
    case ACT_DOWN:
        CUR(AB_DEX)--;
        if (LIMITS(CurrentPlayer)->dex_min > CUR(AB_DEX))
            CUR(AB_DEX) = LIMITS(CurrentPlayer)->dex_min;
        if (CLASS_MIN(CurrentPlayer, AB_DEX) > CUR(AB_DEX))
            CUR(AB_DEX) = CLASS_MIN(CurrentPlayer, AB_DEX);
        break;
    case ACT_KEEP: CommitModifyCharacter(); break;
    case ACT_UNDO: UndoModifyCharacter(); break;
    }
    DrawModifyField(0, FIELD_DEX);
}

/*
 * ModifyConstitution   [$3a856]
 * The maximum hit points stay between MinimumMaxHp and
 * MaxPossibleHitPoints; the character is fully healed.
 */
void ModifyConstitution(int16_t key)
{
    switch (modify_action((uint8_t)key)) {
    case ACT_NEXT: SelectModifyField(FIELD_CHA); break;
    case ACT_PREV: SelectModifyField(FIELD_DEX); break;
    case ACT_UP:
        CUR(AB_CON)++;
        if (LIMITS(CurrentPlayer)->con_max < CUR(AB_CON))
            CUR(AB_CON) = LIMITS(CurrentPlayer)->con_max;
        if ((uint8_t)MinimumMaxHp(CurrentPlayer) > CurrentPlayer->hp_max)
            CurrentPlayer->hp_max = MinimumMaxHp(CurrentPlayer);
        CurrentPlayer->hp = CurrentPlayer->hp_max;
        DrawModifyField(0, FIELD_CON);
        break;
    case ACT_DOWN:
        CUR(AB_CON)--;
        if (LIMITS(CurrentPlayer)->con_min > CUR(AB_CON))
            CUR(AB_CON) = LIMITS(CurrentPlayer)->con_min;
        if (CLASS_MIN(CurrentPlayer, AB_CON) > CUR(AB_CON))
            CUR(AB_CON) = CLASS_MIN(CurrentPlayer, AB_CON);
        if ((uint8_t)MaxPossibleHitPoints(CurrentPlayer) < CurrentPlayer->hp_max)
            CurrentPlayer->hp_max = MaxPossibleHitPoints(CurrentPlayer);
        CurrentPlayer->hp = CurrentPlayer->hp_max;
        DrawModifyField(0, FIELD_HP);
        break;
    case ACT_KEEP: CommitModifyCharacter(); break;
    case ACT_UNDO: UndoModifyCharacter(); break;
    }
    DrawModifyField(0, FIELD_CON);
}

/*
 * ModifyCharisma   [$3aa40]
 * The next field is the name, or the hit points for a new character.
 */
void ModifyCharisma(int16_t key)
{
    switch (modify_action((uint8_t)key)) {
    case ACT_NEXT:
        if (!IsModifyingNewCharacter())
            SelectModifyField(FIELD_NAME);
        else
            SelectModifyField(FIELD_HP);
        break;
    case ACT_PREV: SelectModifyField(FIELD_CON); break;
    case ACT_UP:
        CUR(AB_CHA)++;
        if (LIMITS(CurrentPlayer)->cha_max < CUR(AB_CHA))
            CUR(AB_CHA) = LIMITS(CurrentPlayer)->cha_max;
        break;
    case ACT_DOWN:
        CUR(AB_CHA)--;
        if (LIMITS(CurrentPlayer)->cha_min > CUR(AB_CHA))
            CUR(AB_CHA) = LIMITS(CurrentPlayer)->cha_min;
        if (CLASS_MIN(CurrentPlayer, AB_CHA) > CUR(AB_CHA))
            CUR(AB_CHA) = CLASS_MIN(CurrentPlayer, AB_CHA);
        break;
    case ACT_KEEP: CommitModifyCharacter(); break;
    case ACT_UNDO: UndoModifyCharacter(); break;
    }
    DrawModifyField(0, FIELD_CHA);
}

/* the name is not the name of another member; otherwise says so */
static int8_t name_is_unique(char *message)
{
    Player *pl;
    int8_t taken = 0;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (StringsEqualNoCase(pl->name, CurrentPlayer->name) && pl != CurrentPlayer)
            taken = 1;
    }
    if (taken)
        ShowMessageLine(message, COLOUR_WARNING, 0, CurrentPlayer->name);
    return (int8_t)!taken;
}

/* removes the character after position `at` of the name (shifts left) */
static void name_close_gap(uint8_t at)
{
    char *name = CurrentPlayer->name;

    for (LoopCounter = at + 1; StrLength(name) >= LoopCounter; LoopCounter++)
        name[LoopCounter - 1] = name[LoopCounter];
}

/*
 * EditCharacterName   [$3abbe]
 * One key of the name editor: the cursor blinks until a key comes; a
 * printable key is inserted at the cursor, Backspace and Delete remove,
 * the keypad moves the cursor (digits typed on the keypad count as its
 * keys), Return and the field keys leave the name unless another member
 * has it.
 */
void EditCharacterName(void)
{
    char *name = CurrentPlayer->name;
    int16_t key, action;

    NameKeyFromKeypad = 0;
    NameEditing = 1;
    do {
        if ((GetTicks() & 0x1f) == 0) {
            FillRect(0x1f44, NameCursor * 4 + 0x1f44, 0x1f48, NameCursor * 4 + 0x1f48, 0x10f);
            while ((GetTicks() & 0x1f) == 0)
                ;
        }
    } while (!PollKey());

    key = (uint8_t)ReadGameKey();
    if ((key >= '1' && key <= '9') || key == '\\') {
        if (key == '\\')
            key = '7';
        else
            key = KeypadDigitKeys[key - '1'];
        NameKeyFromKeypad = 1;
    } else if (key & 0x80) {
        NameKeyFromKeypad = 1;
    } else {
        NameKeyFromKeypad = 0;
    }
    if (key == KEY_BACKQUOTE)
        key = KEY_ESC;
    DrawModifyField(1, ModifyField);

    action = key;
    if (key >= ' ' && key <= 'z')
        action = KEY_TYPED;

    switch (action) {
    case KEY_TYPED:
        if (StrLength(name) < NAME_MAX) {
            for (LoopCounter = StrLength(name) + 1; LoopCounter > NameCursor; LoopCounter--)
                name[LoopCounter] = name[LoopCounter - 1];
            name[NameCursor] = (char)key;
            name[NAME_MAX] = '\0';
            NameCursor++;
            if (NameCursor > NAME_MAX)
                NameCursor = NAME_MAX;
        }
        break;
    case KEY_BACKSPACE:
        if (NameCursor > 0) {
            NameCursor--;
            if (StrLength(name) - 1 > NameCursor)
                name_close_gap(NameCursor);
            else if (StrLength(name) - 1 == NameCursor)
                name[NameCursor] = '\0';
        }
        break;
    case KEY_RETURN:
    case KEY_NEXT1:
    case KEY_NEXT2:
        if (name_is_unique(MsgNameInParty)) {
            DrawModifyField(0, ModifyField);
            SelectModifyField(FIELD_HP);
        }
        break;
    case KEY_PREV1:
    case KEY_PREV2:
        if (name_is_unique(MsgNameInParty2)) {
            DrawModifyField(0, ModifyField);
            SelectModifyField(FIELD_CHA);
        }
        break;
    case KEYPAD_RIGHT:              /* cursor right, wrapping */
        if (StrLength(name) > NameCursor)
            NameCursor++;
        else
            NameCursor = 0;
        break;
    case KEYPAD_LEFT:               /* cursor left, wrapping */
        if (NameCursor == 0)
            NameCursor = (uint8_t)StrLength(name);
        else
            NameCursor--;
        break;
    case KEYPAD_DELETE:
        if (StrLength(name) <= 0)
            break;
        if (StrLength(name) - 1 < NameCursor)
            break;
        if (StrLength(name) - 1 == NameCursor)
            name[NameCursor] = '\0';
        else if (StrLength(name) != 0)
            name_close_gap(NameCursor);
        break;
    }
}
