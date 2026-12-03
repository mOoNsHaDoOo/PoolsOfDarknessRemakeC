/* choose_character.c - module m2aef2 ($2AEF2-$2B0B0) of the original program.
 *
 * Centring the combat view on the cursor, and the menu that picks a party
 * member (target of a spell, who receives an item...): the keys of the
 * keypad move the choice along the party list.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern uint8_t GameMode;                   /* $75B12 GM_* */
extern struct CombatantTable Combatants; /* $75E2A the view, then the combatants */
extern int32_t ChoiceMenuText;           /* $734E6 entries of the choice menu */
extern uint8_t MenuHasKeys;                  /* $7695A flag cleared while the menu runs */
extern uint8_t PartyListKeys;                  /* $779C1 flag kept across the menu */
extern struct Player *ChoiceStartPlayer; /* $779C2 current member when the menu opened */
extern uint8_t PrevKeyToStart;                  /* $779C6 the "previous" keys go back to that member */


extern __far char FmtChoicePrompt[];     /* $2B0A8 "%s%s" */
extern __far char MsgChoicePromptEnd[];  /* $2B0AD */

#define KEY_RETURN       0x0d
#define KEY_NEXT1        KEYPAD(4)
#define KEY_NEXT2        KEYPAD(5)
#define KEY_PREV1        KEYPAD(7)
#define KEY_PREV2        KEYPAD(8)
#define CHOICE_NONE      1              /* the menu entry "none" (with allow_none) */

/*
 * CenterViewOnCursor   [$2aef2]
 */
void CenterViewOnCursor(void)
{
    DrawCombatFrame();
    SelectCombatTileset();
    CenterView(Combatants.map->view_x + 3, Combatants.map->view_y + 3, 0xff, 8);
}

/*
 * ChooseCharacter   [$2af22]
 * Lets the player pick a party member, starting from *chosen; the menu
 * title is the prompt.  Return or the menu entry choose; with allow_none
 * Esc or the "none" entry leave NULL in *chosen.  mode is kept in
 * PlayerChoiceMode while the menu runs.
 */
void ChooseCharacter(int32_t prompt, int16_t allow_none, int16_t mode, struct Player **chosen)
{
    char title[41];
    uint8_t saved_flag, saved_text_flag;
    uint8_t choice;
    int8_t in_camp;
    struct Player *pick;

    SetChosenPlayer(*chosen);
    saved_flag = PartyListKeys;
    PlayerChoiceMode = (uint8_t)mode;
    ChoiceStartPlayer = CurrentPlayer;
    choice = 0xff;
    saved_text_flag = MenuHasKeys;
    MenuHasKeys = 0;
    while (choice >= 2 && choice != KEY_ESC) {
        ShowPartyList(*chosen);
        in_camp = (GameMode == GM_CAMP || GameMode == GM_AFTER_COMBAT);
        if (GameMode == GM_PARTY_MENU)
            PartyListKeys = 1;              /* overwritten at once */
        PartyListKeys = saved_flag;
        pick = *chosen;
        SetChosenPlayer(*chosen);
        if ((int8_t)allow_none)
            MenuInitEntries(1);
        else
            MenuInitEntries(0);
        strcpy(title, (char *)FormatText((int32_t)FmtChoicePrompt, prompt, MsgChoicePromptEnd));
        choice = ChooseCharMenuChoice((int32_t)title, ChoiceMenuText, 1, in_camp);
        pick = (struct Player *)GetChosenPlayer();
        if (SpecialChoiceFlag) {
            switch (choice) {
            case KEY_RETURN:
                choice = 0;
                break;
            case KEY_ESC:
                if ((int8_t)allow_none)
                    pick = NULL;
                break;
            case KEY_NEXT1:
            case KEY_NEXT2:
                pick = pick->next;
                if (pick == NULL)
                    pick = PartyList;
                break;
            case KEY_PREV1:
            case KEY_PREV2:
                if (PrevKeyToStart) {
                    pick = PlayerChoiceMode ? ChoiceStartPlayer : CurrentPlayer;
                } else {
                    pick = PartyList;
                    if (*chosen == PartyList) {
                        while (pick->next != NULL)
                            pick = pick->next;
                    } else {
                        while (pick->next != *chosen)
                            pick = pick->next;
                    }
                }
                break;
            }
        } else if ((int8_t)allow_none && choice == CHOICE_NONE) {
            pick = NULL;
        }
        *chosen = pick;
        SetChosenPlayer(*chosen);
    }
    MenuHasKeys = saved_text_flag;
    PlayerChoiceMode = 0;
}
