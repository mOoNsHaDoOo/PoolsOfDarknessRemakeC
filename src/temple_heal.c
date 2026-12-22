/* temple_heal.c - module m4a61c ($4A61C-$4AA02) of the original program.
 *
 * Temple cures of curses, petrification and drained levels, and the
 * temple's healing menu: the list of the cures (by spell name) for the
 * selected character, with his name and hit points.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"

#define HEAL_MENU_ENTRIES   11
#define TEXT_ROW            0x13

/* entries of the healing menu (the spell numbers come from HealMenuSpells) */
enum { HEAL_CURE_BLINDNESS, HEAL_CURE_DISEASE, HEAL_CURE_LIGHT, HEAL_CURE_SERIOUS,
       HEAL_CURE_CRITICAL, HEAL_HEAL, HEAL_NEUTRALIZE_POISON, HEAL_RAISE_DEAD,
       HEAL_REMOVE_CURSE, HEAL_STONE_TO_FLESH, HEAL_RESTORATION, HEAL_EXIT };

extern char *TempleNotCursedText;       /* $7346A */
extern char *TempleNotStoneText;        /* $7346E */
extern char *TempleNoDrainText;         /* $73472 */
extern char *TempleHealTitleText;       /* $73476 shown after the character's name */
extern char *HealMenuText;              /* $7358A */
extern int16_t HealMenuSpells[HEAL_MENU_ENTRIES];  /* $737FE spell shown for each entry */

extern __far char FmtTempleName[];      /* $4A9F6 "%s" */
extern __far char FmtTempleMaxHp[];     /* $4A9F9 "/%s" */
extern __far char FmtTempleTitle[];     /* $4A9FD "%s%s" */

/*
 * TempleRemoveCurse   [$4a61c]
 * The original casts remove curse only when the character carries no
 * cursed item and is not accursed, and the player pays anyway (sic): a
 * cursed character gets nothing (Champions and Death Knights of Krynn
 * cast it for the cursed and ask the others).
 */
void TempleRemoveCurse(void)
{
    struct Effect *found;
    Item *it;
    int8_t cursed = 0;

    for (it = CurrentPlayer->items; !cursed && it != NULL; it = it->next) {
        if (it->cursed)
            cursed = 1;
    }
#ifdef POD_FIX_BUGS
    /* fix: cast for the cursed; ask only the others whether to pay anyway */
    if (cursed || FindEffect(CurrentPlayer, EF_ACCURSED, &found) ||
        TempleRefuse(TempleNotCursedText) == 1) {
        FirstSpellTarget = CurrentPlayer;
        RemoveCurse();
    }
#else
    if (!cursed && !FindEffect(CurrentPlayer, EF_ACCURSED, &found) &&
        TempleRefuse(TempleNotCursedText) == 1) {
        FirstSpellTarget = CurrentPlayer;
        RemoveCurse();
    }
#endif
}

/*
 * TempleStoneToFlesh   [$4a696]
 * Temple cure of petrification: back to okay with 1 hit point.  When the
 * character is not petrified, the player may pay anyway for nothing.
 */
void TempleStoneToFlesh(void)
{
    int8_t go_on = 1;

    if (CurrentPlayer->status != STATUS_PETRIFIED)
        go_on = TempleRefuse(TempleNotStoneText);
    if (go_on == 1 && CurrentPlayer->status == STATUS_PETRIFIED) {
        CurrentPlayer->status = STATUS_OKAY;
        CurrentPlayer->active = 1;
        CurrentPlayer->hp = 1;
    }
}

/*
 * TempleRestoration   [$4a6e8]
 * Casts restoration (also when no level was lost, if the player insists).
 */
void TempleRestoration(void)
{
    int8_t drained = 0;
    int8_t go_on = 1;
    int8_t cls;

    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (CurrentPlayer->level[cls] < CurrentPlayer->level_max[cls])
            drained = 1;
    }
    if (!drained)
        go_on = TempleRefuse(TempleNoDrainText);
    if (go_on == 1) {
        FirstSpellTarget = CurrentPlayer;
        CastingSpell = SP_RESTORATION;
        SpellHandlers[SP_RESTORATION]();
    }
}

/* state of the list menu, in the order of the original frame */
struct HealMenuState {
    int16_t cursor;                        /* ListMenu: line chosen */
    uint8_t pad;                           /* never used */
    uint8_t redraw;                        /* ListMenu: draw the list again */
    TextLine *chosen;                   /* ListMenu: the line chosen (first the
                                         * head of the list while it is filled) */
    TextLine *first;                    /* the list */
};

/*
 * TempleHealMenu   [$4a74e]
 * The temple's healing menu for the current character: his name and hit
 * points, the list of cures; runs the chosen one until exit, then frees
 * the list and redraws the screen and the party list.
 */
void TempleHealMenu(void)
{
    struct HealMenuState m;
    char text[12];
    uint8_t i, width, colour;
    int8_t choice, done;

    done = 0;
    m.first = NULL;
    m.chosen = NULL;
    MenuAlloc(HEAL_MENU_ENTRIES, &m.first);
    m.chosen = m.first;
    for (i = 1; m.first != NULL; m.first = m.first->next, i++) {
        strcpy(m.first->text, SpellNames[HealMenuSpells[i - 1]]);
        m.first->header = 0;
    }
    m.first = m.chosen;
    ClearStatusLine();
    m.redraw = 1;
    DrawPictureFrame();
    m.cursor = 0;
    do {
        /* name and hit points of the character, the title */
        ClearTextArea(1, TEXT_ROW, BOX_RIGHT, TEXT_ROW);
        PrintAt(1, TEXT_ROW, COLOUR_WHITE, 0, FmtTempleName, CurrentPlayer->name);
        strcpy(text, WordToText(CurrentPlayer->hp));
        width = (uint8_t)StrLength(text);
        colour = (CurrentPlayer->hp == CurrentPlayer->hp_max) ? COLOUR_WHITE : COLOUR_NORMAL;
        PrintAt(0x12, TEXT_ROW, colour, 0, text);
        FormatTo(text, FmtTempleMaxHp, WordToText(CurrentPlayer->hp_max));
        PrintAt(width + 0x12, TEXT_ROW, COLOUR_WHITE, 0, text);
        PrintAt(1, 1, COLOUR_WHITE, 0, FmtTempleTitle, CurrentPlayer->name,
                TempleHealTitleText);
        MenuInitEntries(1);
        choice = ListMenu(EmptyTextPtr, HealMenuText, 2, 3, BOX_RIGHT, 0xf,
                          m.first, 1, 0, &m.redraw, &m.cursor,
                          &m.chosen);
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC)
                done = 1;
            continue;
        }
        if (choice == ENTRY_EXIT) {
            done = 1;
            continue;
        }
        if (choice != ENTRY_SELECT)
            continue;
        switch (m.cursor) {
        case HEAL_CURE_BLINDNESS:    TempleCureBlindness(); break;
        case HEAL_CURE_DISEASE:      TempleCureDisease(); break;
        case HEAL_CURE_LIGHT:        TempleCureWounds(1); break;
        case HEAL_CURE_SERIOUS:      TempleCureWounds(2); break;
        case HEAL_CURE_CRITICAL:     TempleCureWounds(3); break;
        case HEAL_HEAL:              TempleCureWounds(4); break;
        case HEAL_NEUTRALIZE_POISON: TempleNeutralizePoison(); break;
        case HEAL_RAISE_DEAD:        TempleRaiseDead(); break;
        case HEAL_REMOVE_CURSE:      TempleRemoveCurse(); break;
        case HEAL_STONE_TO_FLESH:    TempleStoneToFlesh(); break;
        case HEAL_RESTORATION:       TempleRestoration(); break;
        case HEAL_EXIT:              done = 1; break;
        }
    } while (!done);
    MenuFree(&m.first);
    RedrawScreen();
    ShowPartyList(CurrentPlayer);
}
