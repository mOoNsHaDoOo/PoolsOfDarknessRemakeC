/* character_view_menu.c - module m3149a ($3149A-$3190A) of the original program.
 *
 * The menu under the character sheet (items, spells, trade, money, lay on
 * hands, cure disease, exit) and the question asked before an item with
 * scroll spells still to be scribed is given away or dropped.  (The module
 * starts with two strings of the previous one, $3149A and $3149C.)
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char EmptyViewTitle[];     /* $316E4 "" */
extern __far char MsgMustBeUnreadied[]; /* $3187C */
extern __far char MsgScribeFromScroll[]; /* $3188E (after the character's name) */
extern __far char MsgOkToLoseIt[];      /* $318B4 */
extern __far char MsgScribeFromBundle[]; /* $318CC */
extern __far char MsgOkToLoseIt2[];     /* $318F2 same text */


/* entries of the view menu */
enum { VIEW_ITEMS, VIEW_SPELLS, VIEW_TRADE, VIEW_VAULT_MONEY, VIEW_MONEY, VIEW_LAY_ON_HANDS,
       VIEW_CURE_DISEASE, VIEW_EXIT };

/* data without a name before (names given for this module) */
extern char *ViewMenuText;              /* $7350E entries of the character view menu */

/* the amount of one kind of money (0 platinum, 1 gems, 2 jewelry) */
static uint16_t money_amount(struct Player *pl, int8_t kind)
{
    switch (kind) {
    case 0:  return pl->platinum;
    case 1:  return pl->gems;
    default: return pl->jewelry;
    }
}

/*
 * CharacterViewMenu   [$3149e]
 * Shows the sheet of the current character and runs its menu until Exit
 * (or Esc) or until *done is set by the items menu.  Only the entries
 * that make sense are offered: items, memorized spells, trading money
 * (not for an NPC in good shape, not in combat), the money (in the vault
 * the vault's entry), the paladin's powers (not in the vault).
 * (Champions and Death Knights of Krynn let only an active animated NPC
 * trade; here any NPC out of action, or animated, can.  Their Heal and
 * Cure entries are never offered.)
 */
void CharacterViewMenu(uint8_t *done)
{
    uint8_t choice = NO_CHOICE;
    uint8_t highlight;
    uint8_t count;                    /* entries added (MenuAddEntry) */
    int8_t has_spells;                /* also the "list not empty" flag of ChooseSpell */
    int8_t has_money;
    int16_t cursor;                    /* position in the spell list */
    uint8_t i;
    int8_t kind;

    *done = 0;
    LastTradePartner = CurrentPlayer;
    ShowCharacterSheet();
    SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
    highlight = 1;
    while (choice != VIEW_EXIT && !*done) {
        count = 0;
        has_spells = 0;
        has_money = 0;
        for (i = 0; i < MEMORIZED_SIZE; i++) {
            if ((SheetPlayer->memorized[i] & SPELL_ID_MASK) > 0)
                has_spells = 1;
        }
        for (kind = 0; kind <= COIN_JEWELRY; kind++) {
            if (money_amount(SheetPlayer, kind) > 0)
                has_money = 1;
        }
        if (SheetPlayer->items != NULL)
            MenuAddEntry(VIEW_ITEMS, &count);
        if (has_spells)
            MenuAddEntry(VIEW_SPELLS, &count);
        if ((SheetPlayer->control < CONTROL_NPC || !SheetPlayer->active ||
             SheetPlayer->status == STATUS_ANIMATED) && has_money && GameMode != GM_COMBAT)
            MenuAddEntry(VIEW_TRADE, &count);
        if (has_money) {
            if (GameMode == GM_VAULT)
                MenuAddEntry(VIEW_VAULT_MONEY, &count);
            else
                MenuAddEntry(VIEW_MONEY, &count);
        }
        if (CanLayOnHands(CurrentPlayer) && GameMode != GM_VAULT)
            MenuAddEntry(VIEW_LAY_ON_HANDS, &count);
        if (CanCureDisease(CurrentPlayer) && GameMode != GM_VAULT)
            MenuAddEntry(VIEW_CURE_DISEASE, &count);
        MenuAddEntry(VIEW_EXIT, &count);

        MenuSelection = highlight;
        choice = ChooseMenu(EmptyViewTitle, ViewMenuText, 0, 0);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            choice = VIEW_EXIT;
        highlight = MenuSelection;
        cursor = -1;
        switch (choice) {
        case VIEW_ITEMS:
            ItemsMenu(done);
            break;
        case VIEW_SPELLS:
            ChooseSpell(0, 0, &cursor, &has_spells);
            break;
        case VIEW_TRADE:
            TradeMoney();
            break;
        case VIEW_VAULT_MONEY:
        case VIEW_MONEY:
            ChooseCoinType(1);
            ShowMoney();
            break;
        case VIEW_LAY_ON_HANDS:
            LayOnHands(CurrentPlayer);
            break;
        case VIEW_CURE_DISEASE:
            PaladinCureDisease(CurrentPlayer);
            break;
        }
        if (!*done && choice < VIEW_TRADE + 1)
            ShowCharacterSheet();
    }
    if (GameMode == GM_COMBAT)
        SelectCombatTileset();
    RedrawScreen();
}

/* one of the three scroll spells is marked to be scribed */
#define SCROLL_MARKED(it)  (((it)->spell_slot[1] & SPELL_SELECTED) || \
                            ((it)->spell_slot[2] & SPELL_SELECTED) || \
                            ((it)->spell_slot[3] & SPELL_SELECTED))

/* message on row 21 (the character's name, then that he meant to scribe
 * from the scroll), then yes or no */
static int8_t ask_lose(char *message, char *question)
{
    PrintPlayerName(CurrentPlayer, 1, 21, 0);
    TextColumn = (uint8_t)(StrLength(CurrentPlayer->name) + 2);
    TextRow = TEXT_BOX_LOW_TOP;
    PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_LOW_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                 COLOUR_WARNING, 0, 0, message);
    return AskYesNo(question);
}

/*
 * AskLoseScrollSpells   [$316e6]
 * May the item leave the character?  Not while readied; an item with
 * spells to be scribed only if the player says so.  For a container the
 * original looks at the marks of the container itself at every item
 * inside (already known to be clear): it always answers yes, the question
 * about a bundle is never asked (and its answer would be no in any case).
 */
int8_t AskLoseScrollSpells(struct Item *item)
{
    struct Item *inside;
    int8_t allowed = 0;

    if (item->readied) {
        ShowStatus(MsgMustBeUnreadied);
    } else if (!ItemHoldsSpells(item)) {
        allowed = 1;
    } else if (SCROLL_MARKED(item)) {
        if (ask_lose(MsgScribeFromScroll, MsgOkToLoseIt))
            allowed = 1;
    } else if (item->type == IT_BUNDLE) {
#ifdef POD_FIX_BUGS
        /* fixed: the marks of each scroll in the bundle are looked at,
         * and the bundle may go if the player says so (as for a scroll) */
        allowed = 1;
        for (inside = item->contents; inside != NULL; inside = inside->contents) {
            if (SCROLL_MARKED(inside)) {
                if (!ask_lose(MsgScribeFromBundle, MsgOkToLoseIt2))
                    allowed = 0;
                break;
            }
        }
#else
        inside = item;
        allowed = 0;
        for (;;) {
            if (inside->contents == NULL) {
                allowed = 1;
                break;
            }
            if (SCROLL_MARKED(item)) {         /* sic: item, not inside */
                if (ask_lose(MsgScribeFromBundle, MsgOkToLoseIt2))
                    allowed = 0;
                break;
            }
            inside = inside->contents;
        }
#endif
    } else {
        allowed = 1;
    }
    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_LOW_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
    return allowed;
}
