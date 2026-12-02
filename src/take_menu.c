/* take_menu.c - module m3e44c ($3E44C-$3E76E) of the original program.
 *
 * "Take" in the treasure and vault menus: money (TakeMoney) or the items
 * of the treasure, picked one at a time from a list.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern uint8_t GameMode;                /* $75B12 */
extern struct Item *TreasureItems;      /* $76C4C */
extern int32_t  ShopListTitle;             /* title "items : " */
extern char *TakeExitMenu;              /* menu "Take Exit" */
extern __far char TakeTitle[];          /* $3E734 "Take:" */
extern __far char TakeMoneyItemsMenu[]; /* $3E73A */
extern __far char TakeTitle2[];         /* $3E74B "Take:" */
extern __far char TakeMoneyMenu[];      /* $3E751 */
extern __far char TakeTitle3[];         /* $3E75C "Take:" */
extern __far char TakeItemsMenuText[];  /* $3E762 */

#define GM_VAULT        10
#define ITEM_CONTAINER  'I'             /* holds other items: quantity + 1 vault places */

enum { TAKE_MONEY, TAKE_ITEMS, TAKE_EXIT };

/*
 * TakeItemsMenu   [$3e44c]
 * The list of the treasure items; *answer is the menu answer (0 Take),
 * *selected the item highlighted.  *cursor and *top keep the position in
 * the list between calls.
 */
void TakeItemsMenu(uint8_t *answer, struct Item **selected, struct Item **cursor, uint16_t *top)
{
    struct Item *it;
    uint8_t redraw = 1;

    for (it = TreasureItems; it != NULL; it = it->next)
        PrintItemName(0, 0, it, 0, 0, 0, 0);    /* builds the item's name */
    it = TreasureItems;
    MenuInitEntries(1);
    *answer = ListMenu(ShopListTitle, (int32_t)TakeExitMenu, 1, 1, 0x26, 0x16, (struct Player *)it,
                       1, 0, &redraw, (uint8_t *)top, (uint8_t *)cursor);
    *selected = *cursor;
}

/*
 * PickUpItems   [$3e4d4]
 * The current character takes items until "Exit" or nothing is left; an
 * item taken from the vault frees its places there.
 */
void PickUpItems(void)
{
    struct Item *selected = NULL;
    struct Item *cursor = TreasureItems;
    struct Item *prev;
    uint16_t top = 0;
    uint8_t answer, refused;
    int8_t done;

    DrawPlainFrame();
    MenuSelection = 1;
    do {
        TakeItemsMenu(&answer, &selected, &cursor, &top);
        if (answer != 0) {
            done = 1;
            continue;
        }
        done = 0;
        AddItemToPlayer((struct Player *)selected, (int32_t)&refused);
        if (refused)
            continue;
        prev = TreasureItems;
        if (GameMode == GM_VAULT) {
            if (selected->type == ITEM_CONTAINER)
                SetVaultItemCount(VaultItemCount() - (selected->quantity + 1));
            else
                SetVaultItemCount(VaultItemCount() - 1);
        }
        /* the character has a copy: unlink and free the treasure's one */
        if (prev == selected) {
            TreasureItems = selected->next;
        } else {
            while (prev->next != selected)
                prev = prev->next;
            prev->next = selected->next;
        }
        selected->next = NULL;
        if (selected != NULL)
            FreeItem((uint8_t *)&selected);
        if (TreasureItems == NULL)
            done = 1;
    } while (!done);
    RedrawScreen();
}

/* the member highlighted changes */
static void cycle_member(uint8_t key)
{
    PrintPartyRow(CurrentPlayer, 0);
    CyclePartyMember(key);
    PrintPartyRow(CurrentPlayer, 1);
}

/*
 * TakeMenu   [$3e5d0]
 * *money and *items: what the treasure has (updated here).  With only
 * one of them it is taken at once; otherwise a menu until "Exit" or no
 * items are left.
 */
void TakeMenu(uint8_t *money, uint8_t *items)
{
    uint8_t choice;
    int8_t done = 0;

    MenuSelection = 1;
    if (!*money) {
        PickUpItems();
        return;
    }
    if (!*items) {
        TakeMoney();
        RedrawScreen();
        return;
    }
    do {
        if (*money && *items) {
            MenuInitEntries(2);
            choice = WaitContinue((int32_t)TakeTitle, (uint8_t *)TakeMoneyItemsMenu, 1, 1);
        } else if (*money) {
            MenuInitEntries(1);
            choice = WaitContinue((int32_t)TakeTitle2, (uint8_t *)TakeMoneyMenu, 1, 1);
            if (choice == 1)
                choice = TAKE_EXIT;
        } else {
            MenuInitEntries(1);
            choice = WaitContinue((int32_t)TakeTitle3, (uint8_t *)TakeItemsMenuText, 1, 1);
            choice++;                       /* "Items" is entry 1 */
        }
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC)
                done = 1;
            else
                cycle_member(choice);
        } else {
            switch (choice) {
            case TAKE_MONEY:
                TakeMoney();
                RedrawScreen();
                break;
            case TAKE_ITEMS:
                PickUpItems();
                break;
            case TAKE_EXIT:
                done = 1;
                break;
            default:
                cycle_member(choice);
                break;
            }
        }
        TreasureAvailable(money, items);
        if (!*items)
            done = 1;
        ShowPartyList(CurrentPlayer);
    } while (!done);
}
