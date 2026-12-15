/* halve_item.c - module m32426 ($32426-$32616) of the original program.
 *
 * The halve command of the item screen: a group of identical items (arrows,
 * gems...) is split in two items, the new one right after the old one with
 * half of the pieces (rounded down).  A bundle of scrolls gives half of its
 * scrolls to a new bundle; a bundle left with one scroll becomes that
 * scroll.
 * In a bundle, quantity, weight and the second name word all hold the
 * number of scrolls, the value is the sum of their values.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char MsgCannotHalve[];      /* $32604 */

/* the count of a bundle is kept in three fields */
static void set_bundle_count(struct Item *bundle, uint8_t count)
{
    bundle->quantity = count;
    bundle->weight = count;
    bundle->name_word[1] = count;
}

/* a bundle of scrolls: the first half of the scrolls go to a new bundle */
static void halve_bundle(struct Item *bundle, uint8_t half)
{
    uint8_t rest = bundle->quantity - half;
    struct Item *copy;
    struct Item *last;          /* last scroll moved to the copy */

    PoolAlloc(&copy, sizeof(struct Item), &ItemPool);
    *copy = *bundle;
    if (half == 1) {
        /* a single scroll: the new item is the scroll itself */
        MoveMem(copy->contents, copy, sizeof(struct Item));
    } else {
        set_bundle_count(copy, half);
        last = copy;
        copy->value = 0;
        for (LoopCounter = 1; LoopCounter <= (int16_t)half; LoopCounter++) {
            last = last->contents;
            copy->value += last->value;
        }
    }
    copy->readied = 0;
    copy->next = bundle->next;

    if (rest == 1) {
        /* one scroll left: the bundle becomes that scroll (half is 1 here;
         * the original also handles a larger half) */
        if (half == 1)
            MoveMem(bundle->contents->contents, bundle, sizeof(struct Item));
        else
            MoveMem(bundle->contents->contents->contents, bundle,
                    sizeof(struct Item));
        bundle->contents = NULL;
    } else {
        set_bundle_count(bundle, rest);
        for (LoopCounter = 1; LoopCounter <= (int16_t)half; LoopCounter++) {
            bundle->value -= bundle->contents->value;
            bundle->contents = bundle->contents->contents;
        }
    }
    /* the chain of the copy ends after its scrolls */
    if (half == 1)
        copy->contents = NULL;
    else
        last->contents = NULL;
    bundle->next = copy;
}

/*
 * HalveItem   [$32426]
 * Splits a group of items into two halves: the new item (half, rounded
 * down, not readied) follows the old one in the list.  A bundle is halved
 * by halve_bundle; a single item cannot be halved.
 */
void HalveItem(struct Item *item)
{
    uint8_t half = item->quantity / 2;
    uint8_t rest;
    struct Item *copy;

    if (half == 0) {
        ShowStatus(MsgCannotHalve);
    } else if (item->type == IT_BUNDLE) {
        halve_bundle(item, half);
    } else {
        rest = item->quantity - half;
        PoolAlloc(&copy, sizeof(struct Item), &ItemPool);
        CopyBytes(item, copy, sizeof(struct Item));
        copy->quantity = half;
        copy->readied = 0;
        copy->next = item->next;
        item->quantity = rest;
        item->next = copy;
    }
}
