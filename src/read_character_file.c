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
#include "pod_game.h"
#include "inventory_vars.h"
#include "pod_records.h"

/* messages of this module (code hunk) */
extern __far char ExtCharacter[];        /* $357DA "pc" */
extern __far char MsgScrollsDropped[];   /* $35B74 */

/* reads the file part of an item; true on an error */
static int8_t read_item(int16_t file, struct Item *it)
{
    return (int8_t)(FILE_READ_RECORD(file, &it->type, ITEM_DISK_SIZE, ItemDisk) != ITEM_DISK_SIZE);
}

/*
 * DeleteCharacterFile   [$35790]
 * Deletes the file of the character (its name made into a file name, with
 * the character extension) from the save disk.
 */
void DeleteCharacterFile(struct Player *pl)
{
    char file_name[81];

    strcpy(file_name, pl->name);
    MakeFileName(file_name);
    SetFileExtension(file_name, ExtCharacter, 1);
    TryLoadFile(DISK_SAVE, file_name, FILE_DELETE, NULL);
}

/*
 * ReadCharacterFile   [$357de]
 * Reads a character from the open file into LoadTarget (a LoadFromDisk
 * callback; ReadSaveGame also calls it for each member of a saved game).
 * True when the whole character was read.
 */
int8_t ReadCharacterFile(int16_t file)
{
    struct Player *pl;
    int8_t error;
    int32_t more;                  /* items (then effects) still to read: the original keeps
                                      the count, then the pointers read, in this integer */
    int16_t left;
    struct Item *it, *prev, *scroll, *gone;
    struct Effect *ef, *ef_gone;
    uint8_t scrolls_read;         /* scrolls read into bundles here */
    int8_t dropped;
    uint8_t skip[ITEM_DISK_SIZE];

    error = FILE_READ_RECORD(file, LoadTarget, sizeof(struct Player), Player) !=
            sizeof(struct Player);
    if (error)
        return 0;
    scrolls_read = 0;
    dropped = 0;

    /* the items */
    pl = LoadTarget;
    more = ADDR_TO_LONG(pl->items);
    pl->items = NULL;
    left = (int16_t)more;
    it = NULL;
    prev = NULL;
    while (more != 0 && !error) {
        if (LoadTarget->items != NULL) {
            PoolAlloc(&it->next, sizeof(struct Item), &ItemPool);
            prev = it;
            it = it->next;
        } else {
            PoolAlloc(&LoadTarget->items, sizeof(struct Item), &ItemPool);
            it = LoadTarget->items;
            prev = NULL;
        }
        SetMem(it, sizeof(struct Item), 0);
        error = read_item(file, it);
        if (--left > 0)
            more = ADDR_TO_LONG(it);
        else
            more = 0;
        it->next = NULL;
        it->contents = NULL;
        if (it->type != IT_BUNDLE)
            continue;
        scroll = it;
        if ((int16_t)(CountPartyContainerItems() + it->quantity + scrolls_read) >
            PARTY_SCROLLS_MAX) {
            /* too many scrolls: the bundle is skipped and dropped */
            dropped = 1;
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                if (!error)
                    error = FileRead(file, skip, ITEM_DISK_SIZE) != ITEM_DISK_SIZE;
            }
            if (prev != NULL) {
                PoolFree(prev->next, sizeof(struct Item), &ItemPool);
                prev->next = NULL;
            } else {
                PoolFree(LoadTarget->items, sizeof(struct Item), &ItemPool);
                LoadTarget->items = NULL;
            }
            it = prev;
        } else {
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                if (error)
                    continue;
                PoolAlloc(&scroll->contents, sizeof(struct Item), &ItemPool);
                scroll = scroll->contents;
                SetMem(scroll, sizeof(struct Item), 0);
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
            if (it->type == IT_BUNDLE) {
                scroll = it->contents;
#ifdef POD_FIX_BUGS
                /* fixed: the scrolls of this bundle */
                for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
#else
                for (LoopCounter = 1; LoopCounter <= (int16_t)FreeingItem->quantity;
                     LoopCounter++) {
#endif
                    if (scroll != NULL) {
                        gone = scroll;
                        scroll = scroll->contents;
                        PoolFree(gone, sizeof(struct Item), &ItemPool);
                    }
                }
            }
            gone = it;
            it = it->next;
            PoolFree(gone, sizeof(struct Item), &ItemPool);
        }
        LoadTarget->items = NULL;
    }

    /* the effects */
    if (!error) {
        more = ADDR_TO_LONG(LoadTarget->effects);
        LoadTarget->effects = NULL;
        ef = NULL;
        while (more != 0 && !error) {
            if (LoadTarget->effects != NULL) {
                PoolAlloc(&ef->next, sizeof(struct Effect), &EffectPool);
                ef = ef->next;
            } else {
                PoolAlloc(&LoadTarget->effects, sizeof(struct Effect), &EffectPool);
                ef = LoadTarget->effects;
            }
            error = FILE_READ_RECORD(file, ef, sizeof(struct Effect), Effect) !=
                    sizeof(struct Effect);
            more = ADDR_TO_LONG(ef->next);
            ef->next = NULL;
        }
        if (error) {
            for (ef = LoadTarget->effects; ef != NULL; ) {
                ef_gone = ef;
                ef = ef->next;
                PoolFree(ef_gone, sizeof(struct Effect), &EffectPool);
            }
            LoadTarget->effects = NULL;
        }
    }
    LoadTarget->turn = NULL;
    LoadTarget->next = NULL;
    if (!error && dropped)
        ShowMessageLine(MsgScrollsDropped, COLOUR_WARNING, 0);
    return (int8_t)!error;
}
