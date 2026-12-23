/* join_items.c - module m32616 ($32616-$32A52) of the original program.
 *
 * The join entry of the item screen.  Scrolls are put together in a bundle (item
 * type 'I'): the bundle is an item whose contents chain holds copies of
 * its scrolls (up to 10; quantity, weight and the second name word give
 * their number, the value is the sum).  Other items join the identical
 * items the character carries into one group of up to 255 pieces.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char FmtBundleLimit[];      /* $329CC */
extern __far char MsgTooManyBundles[];   /* $329EF */
extern __far char MsgNothingToJoin[];    /* $32A01 */
extern __far char MsgCannotJoin[];       /* $32A2A */

#define BUNDLE_MAX       10     /* scrolls in a bundle */
#define GROUP_MAX        255    /* pieces in a group of items */

/* name words of a new bundle */
#define BUNDLE_WORD_0    0x27
#define BUNDLE_WORD_2    0x4d

#define IS_SCROLL(it)    ((it)->type == IT_SCROLL_MAGE || (it)->type == IT_SCROLL_CLERIC)

/*
 * CountPartyContainerItems   [$32616]
 * Scrolls kept in the bundles of the whole party.
 */
int16_t CountPartyContainerItems(void)
{
    struct Player *pl;
    struct Item *it;
    int16_t count = 0;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        for (it = pl->items; it != NULL; it = it->next) {
            if (it->type == IT_BUNDLE)
                count += it->quantity;
        }
    }
    return count;
}

/* the scrolls of the character go into the bundle (or the scroll) */
static void join_scrolls(struct Item *bundle)
{
    struct Item *it, *next;
    struct Item *last;              /* last scroll of the bundle chain */
    uint8_t joinable, loose, n;

    if (bundle->quantity >= BUNDLE_MAX) {
        ShowStatus(FormatText(FmtBundleLimit, BUNDLE_MAX));
        return;
    }
    joinable = 0;
    for (it = CurrentPlayer->items; it != NULL; it = it->next) {
        if ((it->type == IT_BUNDLE && it->quantity < BUNDLE_MAX) || IS_SCROLL(it))
            joinable++;
    }
    loose = 0;
    for (it = CurrentPlayer->items; it != NULL; it = it->next) {
        if (IS_SCROLL(it))
            loose++;
    }
    if ((int16_t)(CountPartyContainerItems() + loose) > PARTY_SCROLLS_MAX) {
        ShowStatus(MsgTooManyBundles);
        return;
    }
    if (joinable < 2) {
        ShowStatus(MsgNothingToJoin);
        return;
    }

    if (bundle->type != IT_BUNDLE) {
        /* the scroll becomes a bundle holding a copy of itself */
        PoolAlloc(&bundle->contents, sizeof(struct Item), &ItemPool);
        last = bundle->contents;
        MoveMem(bundle, last, sizeof(struct Item));
        last->contents = NULL;
        bundle->readied = 0;
        bundle->name_word[2] = BUNDLE_WORD_2;
        bundle->name_word[1] = 1;
        bundle->name_word[0] = BUNDLE_WORD_0;
        bundle->spell_slot[1] = 0;
        bundle->spell_slot[2] = 0;
        bundle->spell_slot[3] = 0;
        bundle->quantity = 1;
        bundle->type = IT_BUNDLE;
        bundle->ident_flags = 0;
    } else {
        last = bundle;
        for (n = 1; n <= bundle->quantity; n++)
            last = last->contents;
        last->contents = NULL;
    }

    for (it = CurrentPlayer->items; it != NULL && bundle->quantity < BUNDLE_MAX; it = next) {
        next = it->next;
        if (it == bundle)
            continue;
        if (!(it->type == IT_BUNDLE && it->quantity < BUNDLE_MAX &&
              (int16_t)(it->quantity + bundle->quantity) <= BUNDLE_MAX) && !IS_SCROLL(it))
            continue;
        PoolAlloc(&last->contents, sizeof(struct Item), &ItemPool);
        last = last->contents;
        if (it->type == IT_BUNDLE) {
            /* another bundle: its chain is appended (its first scroll is
             * copied, the others are taken over) */
            MoveMem(it->contents, last, sizeof(struct Item));
            bundle->value += it->value;
            bundle->quantity += it->quantity;
            for (n = 1; (int16_t)n <= (int16_t)(it->quantity - 1); n++)
                last = last->contents;
        } else {
            MoveMem(it, last, sizeof(struct Item));
            bundle->quantity++;
            bundle->value += last->value;
            last->contents = NULL;
        }
        bundle->name_word[1] = bundle->quantity;
        bundle->weight = bundle->quantity;
        it->contents = NULL;
        DestroyItem(CurrentPlayer, it);
    }
}

/* the same kind of item: name, type, bonuses, curse; a magic item with
 * charges never joins.  (The original also compares the charges, spell
 * and effect of the other item with themselves, always equal.) */
static int8_t same_kind(struct Item *a, struct Item *b)
{
    return (int8_t)(a->name_word[0] == b->name_word[0] && a->name_word[1] == b->name_word[1] &&
                    a->name_word[2] == b->name_word[2] && a->type == b->type &&
                    a->bonus == b->bonus && a->save_bonus == b->save_bonus &&
                    a->cursed == b->cursed &&
#ifdef POD_FIX_BUGS
                    /* fix: compare the charges, spell and effect of both items */
                    a->spell_slot[1] == b->spell_slot[1] && a->spell_slot[1] < 2 &&
                    a->spell_slot[2] == b->spell_slot[2] &&
                    a->spell_slot[3] == b->spell_slot[3]);
#else
                    a->spell_slot[1] < 2);
#endif
}

/*
 * JoinItems   [$3264e]
 * Gathers into this item the other items of the character of the same
 * kind, up to the group maximum; the rest goes on in the next such item.
 * Scrolls and bundles are joined by join_scrolls; an item that is not a
 * group cannot be joined.
 */
void JoinItems(struct Item *item)
{
    struct Item *it, *next;
    uint8_t total;

    if (IS_SCROLL(item) || item->type == IT_BUNDLE) {
        join_scrolls(item);
        return;
    }
    if (item->quantity == 0) {
        ShowStatus(MsgCannotJoin);
        return;
    }
    total = item->quantity;
    for (it = CurrentPlayer->items; it != NULL; it = next) {
        next = it->next;
        if (it == item || !same_kind(it, item))
            continue;
        if ((int16_t)(total + it->quantity) <= GROUP_MAX) {
            total += it->quantity;
            DestroyItem(CurrentPlayer, it);
        } else {
            /* the group is full: the rest stays in the other item, which
             * then gathers the following ones */
            item->quantity = GROUP_MAX;
            it->quantity = it->quantity - (GROUP_MAX - total);
            total = it->quantity;
            item = it;
            PrintItemName((int16_t)(ADDR_TO_ULONG(CurrentPlayer) >> 16),
                          (int16_t)ADDR_TO_ULONG(CurrentPlayer), item, 0, 0, 0, 0);
        }
    }
    item->quantity = total;
}
