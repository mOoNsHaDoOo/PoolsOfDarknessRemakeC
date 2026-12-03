/* drop_item_to_vault.c - module m3190a ($3190A-$31FB6) of the original program.
 *
 * The "Items" screen of a character: the list of what he carries and the
 * menu Ready, Use, Trade, Deposit (in the vault) or Drop, Drop for ever,
 * Halve, Join, Sell, Identify (the last two in a shop that is not a
 * temple).  The menu entries call the item commands of the next modules.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_keys.h"

/* the program's table of text pointers (DATA $73252-$735AA): the entries
 * without a name of their own are reached from EmptyTextPtr ($7347A) */

/* messages of this module (code hunk) */
extern __far char MsgLeftInVault[];      /* $31F34 */
extern __far char MsgItemGoneForever[];  /* $31F55 */
extern __far char MsgDropIt[];           /* $31F71 */
extern __far char MsgBundleWontFit[];    /* $31F7B */
extern __far char MsgVaultFull[];        /* $31F9F */
extern __far char FmtThreeStrings3[];     /* $31FAE "%s%s%s" */

#define ITEM_CONTAINER   'I'    /* Item.type: a bundle of scrolls */
#define MAX_ITEMS        16     /* items a character can carry */
#define VAULT_MAX        200    /* items the vault holds */

/* entries of the item menu */
enum { ITEM_READY, ITEM_USE, ITEM_TRADE, ITEM_DEPOSIT, ITEM_DROP, ITEM_HALVE,
       ITEM_JOIN, ITEM_SELL, ITEM_IDENTIFY, ITEM_EXIT };

/* the message box under the list */
#define BOX_LEFT    1
#define BOX_TOP     0x15
#define BOX_RIGHT   0x26
#define BOX_BOTTOM  0x16

static void show_box(char *text)
{
    PrintTextBox(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, 4, 0, 1, (uint8_t *)text);
}

/* PrintItemName takes the owner as two words (high, low) */
#define PRINT_ITEM_NAME(pl, it, a, b, c, d) \
    PrintItemName((int16_t)((uint32_t)(pl) >> 16), (int16_t)(uint32_t)(pl), (it), (a), (b), (c), (d))

/* the entries this character can use here */
static void build_item_menu(struct Player *pl)
{
    uint8_t count;
    SetMem(MenuEntries, 0x28, 0xff);
    count = 0;
    MenuAddEntry(ITEM_READY, &count);
    if (pl->active && GameVars->no_magic == 0 &&
        (GameMode == GM_CAMP || GameMode == GM_OVERLAND || GameMode == GM_EXPLORE ||
         (GameMode == GM_COMBAT && pl->turn->can_use_items)))
        MenuAddEntry(ITEM_USE, &count);
    if ((pl->control < 0x80 || !pl->active || pl->status == 1) && GameMode != GM_COMBAT)
        MenuAddEntry(ITEM_TRADE, &count);
    if (GameMode == GM_VAULT)
        MenuAddEntry(ITEM_DEPOSIT, &count);
    else
        MenuAddEntry(ITEM_DROP, &count);
    if (pl->item_count < MAX_ITEMS)
        MenuAddEntry(ITEM_HALVE, &count);
    MenuAddEntry(ITEM_JOIN, &count);
    /* selling and identifying: in a shop that is not a temple */
    if ((pl->control < 0x80 || !pl->active || pl->status == 1) &&
        GameMode == GM_SHOP && GameVars->building_is_temple != 1)
        MenuAddEntry(ITEM_SELL, &count);
    if (GameMode == GM_SHOP && GameVars->building_is_temple != 1)
        MenuAddEntry(ITEM_IDENTIFY, &count);
    MenuAddEntry(ITEM_EXIT, &count);
}

/* Deposit (vault) or Drop: the item goes into the vault list, or away */
static void deposit_item(struct Player *pl, struct Item *item, uint8_t *redraw_list)
{
    int16_t pieces;

    /* a bundle of scrolls takes one place per scroll, plus its own */
    if (item->type == ITEM_CONTAINER)
        pieces = item->quantity + 1;
    else
        pieces = 1;

    if ((int16_t)(VaultItemCount() + pieces) > VAULT_MAX && GameMode == GM_VAULT) {
        if (GameMode == GM_VAULT) {
            if (item->type == ITEM_CONTAINER)
                show_box(MsgBundleWontFit);
            else
                show_box(MsgVaultFull);
        }
        return;
    }

    for (FreeingItem = TreasureItems; FreeingItem != NULL && FreeingItem->next != NULL;
         FreeingItem = FreeingItem->next)
        ;
    PRINT_ITEM_NAME(pl, item, 0, 0, 0, 0);
    if (GameMode == GM_VAULT) {
        show_box((char *)FormatText((int32_t)MsgLeftInVault, item));
        SetVaultItemCount(VaultItemCount() + pieces);
        WaitShort();
        /* a copy of the item at the end of the vault list */
        if (TreasureItems == NULL) {
            PoolAlloc((uint8_t *)&TreasureItems, sizeof(struct Item), &ItemPool);
            FreeingItem = TreasureItems;
        } else {
            PoolAlloc((uint8_t *)&FreeingItem->next, sizeof(struct Item), &ItemPool);
            FreeingItem = FreeingItem->next;
        }
        *FreeingItem = *item;
        FreeingItem->next = NULL;
        if (item->type == ITEM_CONTAINER)
            item->contents = NULL;          /* the scrolls go with the copy */
        DestroyItem(pl, (Player *)item);
        *redraw_list = 1;
    } else {
        show_box((char *)FormatText((int32_t)MsgItemGoneForever, item));
        /* (the original pushes one more word, 1, that AskYesNo ignores) */
        if (AskYesNo((uint8_t *)MsgDropIt)) {
            DestroyItem(CurrentPlayer, (Player *)item);
            *redraw_list = 1;
        }
    }
    ClearTextArea(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM);
}

/*
 * DropItemToVault   [$3190a]
 * The item screen of the current character, until Exit (or Esc), until
 * *done is set (an item used in combat ends the turn) or nothing is left.
 */
void DropItemToVault(uint8_t *done)
{
    struct Player *pl = CurrentPlayer;
    struct Item *item = pl->items;      /* item highlighted in the list */
    struct Item *it;
    int16_t top = 0;                       /* first line shown, kept by ListMenu */
    uint8_t redraw_list = 1;              /* ListMenu redraws the list */
    int8_t redraw_frame = 1;              /* title and frame drawn again */
    uint8_t choice = 0xff;
    uint8_t highlight = 1;
    uint8_t count_before;
    struct Item *selected;

    while (choice != ITEM_EXIT && *done == 0 && pl->item_count != 0) {
        count_before = pl->item_count;
        if (pl->items != NULL) {
            build_item_menu(pl);
            for (it = pl->items; it != NULL; it = it->next)
                PRINT_ITEM_NAME(pl, it, 0, 0, 1, 0);    /* updates the names */
            if (redraw_frame || ItemScreenDirty) {
                DrawTextOnlyFrame();
                PrintPlayerName(pl, 1, 1, 1);
                PrintAt(StrLength((int32_t)pl->name) + 4, 1, 10, 0, (int32_t)TextItems);
                PrintAt(1, 3, 15, 0, (int32_t)TextReadyItem);
                redraw_list = 1;
                redraw_frame = 0;
                ItemScreenDirty = 0;
            }
            MenuSelection = highlight;
            selected = item;
            choice = ListMenu((int32_t)EmptyTextPtr, (int32_t)ItemMenuText, 1, 5, 0x26, 0x16,
                              (Player *)pl->items, 1, 8, &redraw_list, (uint8_t *)&top,
                              (uint8_t *)&selected);
            item = selected;
            highlight = MenuSelection;
            if (SpecialChoiceFlag && choice == KEY_ESC)
                choice = ITEM_EXIT;

            if (item != NULL) {
                switch (choice) {
                case ITEM_READY:
                    ToggleReadyItem(item);
                    break;
                case ITEM_USE:
                    if (!item->readied) {
                        ShowStatus((int32_t)TextMustBeReadied);
                        choice = 0xff;
                    } else if (ItemHoldsSpells(item) ||
                               (item->spell_slot[2] != 0 && item->spell_slot[3] < 0x80)) {
                        /* a scroll, or a magic item with a spell to cast */
                        UseItemInCombat(item, done);
                        if (GameMode != GM_COMBAT)
                            *done = 0;
                        if (*done == 0)
                            redraw_frame = 1;
                    }
                    break;
                case ITEM_TRADE:
                    if (AskLoseScrollSpells((Player *)item))
                        TradeItem(item);
                    else
                        choice = 0xff;
                    redraw_frame = 1;
                    break;
                case ITEM_DEPOSIT:
                    if (AskLoseScrollSpells((Player *)item))
                        deposit_item(pl, item, &redraw_list);
                    else
                        choice = 0xff;
                    break;
                case ITEM_DROP:
                    if (AskLoseScrollSpells((Player *)item)) {
                        PRINT_ITEM_NAME(pl, item, 0, 0, 0, 0);
                        show_box((char *)FormatText((int32_t)FmtThreeStrings3, TextYour, item,
                                                    TextGoneForever));
                        /* (the original pushes one more word, 0, that AskYesNo ignores) */
                        if (AskYesNo((uint8_t *)TextLoseIt)) {
                            DestroyItem(CurrentPlayer, (Player *)item);
                            redraw_list = 1;
                        }
                        ClearTextArea(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM);
                    } else {
                        choice = 0xff;
                    }
                    break;
                case ITEM_HALVE:
                    HalveItem(item);
                    break;
                case ITEM_JOIN:
                    JoinItems(item);
                    break;
                case ITEM_SELL:
                    if (AskLoseScrollSpells((Player *)item))
                        SellItem(item);
                    else
                        choice = 0xff;
                    break;
                case ITEM_IDENTIFY:
                    IdentifyItem(item, &redraw_list);
                    break;
                }
            }
            RecalcStats(pl);
        }
        if (pl->item_count != count_before)
            redraw_list = 1;
    }
}
