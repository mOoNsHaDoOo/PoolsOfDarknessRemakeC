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
#define COLOUR_WHITE        0xf
#define COLOUR_WOUNDED      10
#define TEXT_ROW            0x13

/* entries of the healing menu (the spell numbers come from HealMenuSpells) */
enum { HEAL_CURE_BLINDNESS, HEAL_CURE_DISEASE, HEAL_CURE_LIGHT, HEAL_CURE_SERIOUS,
       HEAL_CURE_CRITICAL, HEAL_HEAL, HEAL_NEUTRALIZE_POISON, HEAL_RAISE_DEAD,
       HEAL_REMOVE_CURSE, HEAL_STONE_TO_FLESH, HEAL_RESTORATION, HEAL_EXIT };

/* answers of ListMenu besides a key */
#define LIST_SELECTED       0
#define LIST_EXIT           1

extern char *SpellNames[];              /* $7250A name of each spell */

extern uint8_t *TempleNotCursedText;    /* $7346A */
extern uint8_t *TempleNotStoneText;     /* $7346E */
extern uint8_t *TempleNoDrainText;      /* $73472 */
extern uint8_t *TempleHealTitleText;    /* $73476 shown after the character's name */
extern uint8_t *HealMenuText;           /* $7358A */
extern int16_t HealMenuSpells[HEAL_MENU_ENTRIES];  /* $737FE spell shown for each entry */

extern __far char FmtTempleName[];      /* $4A9F6 "%s" */
extern __far char FmtTempleMaxHp[];     /* $4A9F9 "/%s" */
extern __far char FmtTempleTitle[];     /* $4A9FD "%s%s" */

/*
 * TempleRemoveCurse   [$4a61c]
 * The original casts remove curse only when the character carries no
 * cursed item and is not accursed, and the player pays anyway (sic): a
 * cursed character gets nothing.
 */
void TempleRemoveCurse(void)
{
    uint8_t found[4];
    Item *it;
    int8_t cursed = 0;

    for (it = CurrentPlayer->items; !cursed && it != NULL; it = it->next) {
        if (it->cursed)
            cursed = 1;
    }
    if (!cursed && !FindEffect(CurrentPlayer, EF_ACCURSED, found) &&
        TempleRefuse((int32_t)TempleNotCursedText) == 1) {
        FirstSpellTarget = CurrentPlayer;
        RemoveCurse();
    }
}

/*
 * TempleStoneToFlesh   [$4a696]
 */
void TempleStoneToFlesh(void)
{
    int8_t go_on = 1;

    if (CurrentPlayer->status != STATUS_PETRIFIED)
        go_on = TempleRefuse((int32_t)TempleNotStoneText);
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

    for (cls = 0; cls < 7; cls++) {
        if (CurrentPlayer->level[cls] < CurrentPlayer->level_max[cls])
            drained = 1;
    }
    if (!drained)
        go_on = TempleRefuse((int32_t)TempleNoDrainText);
    if (go_on == 1) {
        FirstSpellTarget = CurrentPlayer;
        CastingSpell = SPELL_RESTORATION;
        SpellHandlers[SPELL_RESTORATION]();
    }
}

/* state of the list menu, in the order of the original frame */
struct HealMenuState {
    int16_t cursor;                        /* entry chosen */
    uint8_t pad;
    int8_t redraw;
    TextLine *top;                      /* list handed to ListMenu */
    TextLine *first;                    /* the list */
};

/*
 * TempleHealMenu   [$4a74e]
 */
void TempleHealMenu(void)
{
    struct HealMenuState m;
    char text[12];
    TextLine *line;
    uint8_t i, width, colour;
    int8_t choice, done;

    done = 0;
    m.first = NULL;
    m.top = NULL;
    MenuAlloc(HEAL_MENU_ENTRIES, (uint8_t *)&m.first);
    m.top = m.first;
    for (i = 1; m.first != NULL; m.first = m.first->next, i++) {
        strcpy(m.first->text, SpellNames[HealMenuSpells[i - 1]]);
        m.first->header = 0;
    }
    m.first = m.top;
    ClearStatusLine();
    m.redraw = 1;
    DrawPictureFrame();
    m.cursor = 0;
    do {
        /* name and hit points of the character, the title */
        ClearTextArea(1, TEXT_ROW, 0x26, TEXT_ROW);
        PrintAt(1, TEXT_ROW, COLOUR_WHITE, 0, (int32_t)FmtTempleName, CurrentPlayer->name);
        strcpy(text, (char *)WordToText(CurrentPlayer->hp));
        width = (uint8_t)StrLength((int32_t)text);
        colour = (CurrentPlayer->hp == CurrentPlayer->hp_max) ? COLOUR_WHITE : COLOUR_WOUNDED;
        PrintAt(0x12, TEXT_ROW, colour, 0, (int32_t)text);
        FormatTo((int32_t)text, (int32_t)FmtTempleMaxHp, WordToText(CurrentPlayer->hp_max));
        PrintAt(width + 0x12, TEXT_ROW, COLOUR_WHITE, 0, (int32_t)text);
        PrintAt(1, 1, COLOUR_WHITE, 0, (int32_t)FmtTempleTitle, CurrentPlayer->name,
                TempleHealTitleText);
        MenuInitEntries(1);
        choice = ListMenu((int32_t)EmptyTextPtr, (int32_t)HealMenuText, 2, 3, 0x26, 0xf,
                          (Player *)m.first, 1, 0, (uint8_t *)&m.redraw, (uint8_t *)&m.cursor,
                          (uint8_t *)&m.top);
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC)
                done = 1;
            continue;
        }
        if (choice == LIST_EXIT) {
            done = 1;
            continue;
        }
        if (choice != LIST_SELECTED)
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
    MenuFree((uint8_t *)&m.first);
    RedrawScreen();
    ShowPartyList(CurrentPlayer);
}
