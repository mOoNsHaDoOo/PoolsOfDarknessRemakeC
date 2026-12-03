/* read_character_file.c - module m35790 ($35790-$35B86) of the original program.
 *
 * Deleting the file of a saved character, and reading one.  A character
 * file holds the Player record, then for each item its record from the
 * type on (the scrolls of a bundle follow the bundle), then the effects.
 * In the file, Player.items and Player.effects hold the number of items
 * and "there are effects"; each Effect.next "another one follows".
 * The scrolls of a bundle are dropped when the party would carry more
 * than 120 scrolls in bundles.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char ExtCharacter[];        /* $357DA "pc" */
extern __far char MsgScrollsDropped[];   /* $35B74 */

#define DISK_SAVE        'S'
#define ACCESS_DELETE    3      /* TryLoadFile: delete the file */
#define ITEM_CONTAINER   'I'
#define PARTY_SCROLLS_MAX 120   /* scrolls in bundles the party may carry */
/* part of an Item kept in a file: the 20 bytes from Item.type to the end */
#define ITEM_FILE_PART   0x14

/* reads the file part of an item; true on an error */
static int8_t read_item(int16_t file, struct Item *it)
{
    return FileRead(file, (int32_t)&it->type, ITEM_FILE_PART) != ITEM_FILE_PART;
}

/*
 * DeleteCharacterFile   [$35790]
 */
void DeleteCharacterFile(struct Player *pl)
{
    char file_name[81];

    strcpy(file_name, pl->name);
    MakeFileName((uint8_t *)file_name);
    SetFileExtension((uint8_t *)file_name, (int32_t)ExtCharacter, 1);
    TryLoadFile(DISK_SAVE, (int32_t)file_name, ACCESS_DELETE, NULL);
}

/*
 * ReadCharacterFile   [$357de]
 * Called by LoadFromDisk with the open file; reads into LoadTarget.
 * True when the whole character was read.
 */
int8_t ReadCharacterFile(int16_t file)
{
    struct Player *pl;
    int8_t error;
    int32_t more;                  /* items (then effects) still to read */
    int16_t left;
    struct Item *it, *prev, *scroll, *gone;
    struct Effect *ef, *ef_gone;
    uint8_t scrolls_read;         /* scrolls read into bundles here */
    int8_t dropped;
    uint8_t skip[ITEM_FILE_PART];

    error = FileRead(file, (int32_t)LoadTarget, sizeof(struct Player)) != sizeof(struct Player);
    if (error)
        return 0;
    scrolls_read = 0;
    dropped = 0;

    /* the items */
    pl = LoadTarget;
    more = (int32_t)pl->items;
    pl->items = NULL;
    left = (int16_t)more;
    it = NULL;
    prev = NULL;
    while (more != 0 && !error) {
        if (LoadTarget->items != NULL) {
            PoolAlloc((uint8_t *)&it->next, sizeof(struct Item), &ItemPool);
            prev = it;
            it = it->next;
        } else {
            PoolAlloc((uint8_t *)&LoadTarget->items, sizeof(struct Item), &ItemPool);
            it = LoadTarget->items;
            prev = NULL;
        }
        SetMem((uint8_t *)it, sizeof(struct Item), 0);
        error = read_item(file, it);
        if (--left > 0)
            more = (int32_t)it;
        else
            more = 0;
        it->next = NULL;
        it->contents = NULL;
        if (it->type != ITEM_CONTAINER)
            continue;
        scroll = it;
        if ((int16_t)(CountPartyContainerItems() + it->quantity + scrolls_read) > PARTY_SCROLLS_MAX) {
            /* too many scrolls: the bundle is skipped and dropped */
            dropped = 1;
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                if (!error)
                    error = FileRead(file, (int32_t)skip, ITEM_FILE_PART) != ITEM_FILE_PART;
            }
            if (prev != NULL) {
                PoolFree((int32_t)prev->next, sizeof(struct Item), &ItemPool);
                prev->next = NULL;
            } else {
                PoolFree((int32_t)LoadTarget->items, sizeof(struct Item), &ItemPool);
                LoadTarget->items = NULL;
            }
            it = prev;
        } else {
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                if (error)
                    continue;
                PoolAlloc((uint8_t *)&scroll->contents, sizeof(struct Item), &ItemPool);
                scroll = scroll->contents;
                SetMem((uint8_t *)scroll, sizeof(struct Item), 0);
                error = read_item(file, scroll);
                scroll->next = NULL;
                scroll->contents = NULL;
                if (error)
                    it->quantity = LoopCounter - 1;
                else
                    scrolls_read++;
            }
        }
    }
    if (error) {
        /* everything read is given back (for the scrolls of a bundle the
         * original counts with the quantity of the last vault item, sic) */
        it = LoadTarget->items;
        while (it != NULL) {
            if (it->type == ITEM_CONTAINER) {
                scroll = it->contents;
                for (LoopCounter = 1; LoopCounter <= (int16_t)FreeingItem->quantity; LoopCounter++) {
                    if (scroll != NULL) {
                        gone = scroll;
                        scroll = scroll->contents;
                        PoolFree((int32_t)gone, sizeof(struct Item), &ItemPool);
                    }
                }
            }
            gone = it;
            it = it->next;
            PoolFree((int32_t)gone, sizeof(struct Item), &ItemPool);
        }
        LoadTarget->items = NULL;
    }

    /* the effects */
    if (!error) {
        more = (int32_t)LoadTarget->effects;
        LoadTarget->effects = NULL;
        ef = NULL;
        while (more != 0 && !error) {
            if (LoadTarget->effects != NULL) {
                PoolAlloc((uint8_t *)&ef->next, sizeof(struct Effect), &EffectPool);
                ef = ef->next;
            } else {
                PoolAlloc((uint8_t *)&LoadTarget->effects, sizeof(struct Effect), &EffectPool);
                ef = LoadTarget->effects;
            }
            error = FileRead(file, (int32_t)ef, sizeof(struct Effect)) != sizeof(struct Effect);
            more = (int32_t)ef->next;
            ef->next = NULL;
        }
        if (error) {
            for (ef = LoadTarget->effects; ef != NULL; ) {
                ef_gone = ef;
                ef = ef->next;
                PoolFree((int32_t)ef_gone, sizeof(struct Effect), &EffectPool);
            }
            LoadTarget->effects = NULL;
        }
    }
    LoadTarget->turn = NULL;
    LoadTarget->next = NULL;
    if (!error && dropped)
        ShowMessageLine((int32_t)MsgScrollsDropped, 4, 0);
    return !error;
}
