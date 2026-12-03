/* read_import_character.c - module m35b86 ($35B86-$35FD8) of the original program.
 *
 * Loading a character: from a saved character file of this game, or
 * imported from a character file of an earlier game (converted by
 * ConvertImportCharacter).  An imported file holds the old character
 * record, then whole Item records (their "next" field tells that another
 * item follows; the scrolls of a bundle follow the bundle), then whole
 * Effect records.  The scrolls get the item types and names of this game;
 * a bundle is dropped when the party would carry more than 120 scrolls in
 * bundles.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char MsgScrollsDropped2[];  /* $35FC6 */

#define DISK_SAVE        'S'
#define ITEM_CONTAINER   'I'
#define ITEM_SCROLL_MAGE 0x27   /* scroll of magic-user spells */
#define ITEM_SCROLL_CLERIC 0x28
#define PARTY_SCROLLS_MAX 120
#define IMPORT_RECORD    0x154  /* character record of the earlier games */

/* name words of an imported scroll: "scroll of 1/2/3 spells" */
#define WORD_ONE_SPELL   0x64
#define WORD_TWO_SPELLS  0x65
#define WORD_THREE_SPELLS 0x66
#define WORD_SCROLL      0x27
#define WORD_MAGE        0x28
#define WORD_CLERIC      0x26

/* items of the earlier games that this one handles differently */
#define TYPE_SPECIAL_48  0x48
#define EFFECT_83        0x83   /* put away: the stats are computed again */
#define TYPE_2D          0x2d
#define BONUS_TOO_HIGH   6
#define BONUS_ALLOWED    2

static int8_t read_item(int16_t file, struct Item *it)
{
    return FileRead(file, (int32_t)it, sizeof(struct Item)) != sizeof(struct Item);
}

/* the scroll gets the type and name words of this game */
static void convert_scroll(struct Item *scroll)
{
    if ((int8_t)SpellTable[scroll->spell_slot[1] & 0x7f].spell_class >= 2)
        scroll->type = ITEM_SCROLL_MAGE;
    else
        scroll->type = ITEM_SCROLL_CLERIC;
    scroll->name_word[0] = WORD_ONE_SPELL;
    if (scroll->spell_slot[2])
        scroll->name_word[0] = WORD_TWO_SPELLS;
    if (scroll->spell_slot[3])
        scroll->name_word[0] = WORD_THREE_SPELLS;
    scroll->name_word[1] = WORD_SCROLL;
    scroll->name_word[2] = scroll->type == ITEM_SCROLL_MAGE ? WORD_MAGE : WORD_CLERIC;
}

/*
 * LoadPcCharacter   [$35b86]
 */
void LoadPcCharacter(int32_t file_name, struct Player *pl)
{
    char name[41];

    strcpy(name, (char *)file_name);
    LoadTarget = pl;
    LoadFromDisk(DISK_SAVE, (uint8_t *)name, 0, (uint8_t *)ReadCharacterFile);
}

/*
 * LoadImportCharacter   [$35bb6]
 */
void LoadImportCharacter(int32_t file_name, struct Player *pl)
{
    char path[79];

    LoadTarget = pl;
    strcpy(path, ImportPath);
    AppendPathPart((uint8_t *)path, file_name);
    LoadFromDisk(0, (uint8_t *)path, 0, (uint8_t *)ReadImportCharacter);
}

/*
 * ReadImportCharacter   [$35bf0]
 * Called by LoadFromDisk with the open file.  True when the character
 * was read.
 */
int8_t ReadImportCharacter(int16_t file)
{
    uint8_t record[IMPORT_RECORD];
    struct Item skip;
    int8_t error;
    int8_t fix_stats = 0;
    uint8_t scrolls_read;
    int8_t any_dropped, drop_now, last, first;
    int32_t more;
    struct Item *it, *prev, *scroll;
    struct Effect *ef;

    error = FileRead(file, (int32_t)record, IMPORT_RECORD) != IMPORT_RECORD;
    if (error)
        return 0;
    ConvertImportCharacter(record, LoadTarget);

    /* the items */
    scrolls_read = 0;
    any_dropped = 0;
    drop_now = 0;
    last = 0;
    first = 1;
    it = NULL;
    prev = NULL;
    more = (int32_t)LoadTarget->items;
    while (more != 0 && !error && !last) {
        if (first) {
            PoolAlloc((uint8_t *)&LoadTarget->items, sizeof(struct Item), &ItemPool);
            error = read_item(file, LoadTarget->items);
            it = LoadTarget->items;
        } else {
            PoolAlloc((uint8_t *)&it->next, sizeof(struct Item), &ItemPool);
            error = read_item(file, it->next);
            prev = it;
            it = it->next;
        }
        if (it->next == NULL)
            last = 1;
        if (it->type == ITEM_CONTAINER) {
            scroll = it;
            error = 0;                  /* (sic: a failed read is forgotten) */
            if ((int16_t)(CountPartyContainerItems() + it->quantity + scrolls_read) >
                PARTY_SCROLLS_MAX) {
                drop_now = 1;
                for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                    if (!error)
                        error = read_item(file, &skip);
                }
                PoolFree((int32_t)it, sizeof(struct Item), &ItemPool);
            } else {
                first = 0;
                for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                    if (error)
                        continue;
                    PoolAlloc((uint8_t *)&scroll->contents, sizeof(struct Item), &ItemPool);
                    error = read_item(file, scroll->contents);
                    if (!error) {
                        scroll = scroll->contents;
                        scroll->next = NULL;
                        scroll->contents = NULL;
                        convert_scroll(scroll);
                        scrolls_read++;
                    } else {
                        PoolFree((int32_t)scroll->contents, sizeof(struct Item), &ItemPool);
                        scroll->contents = NULL;
                    }
                }
            }
        } else {
            first = 0;
        }
        if (drop_now) {
            /* the bundle is gone: the list goes on from the item before */
            any_dropped = 1;
            drop_now = 0;
            it = prev;
            if (last) {
                if (first)
                    LoadTarget->items = NULL;
                else
                    prev->next = NULL;
            }
        } else {
            more = (int32_t)it->next;
        }
    }

    /* the effects */
    if (LoadTarget->effects != NULL && !error) {
        PoolAlloc((uint8_t *)&LoadTarget->effects, sizeof(struct Effect), &EffectPool);
        error = FileRead(file, (int32_t)LoadTarget->effects, sizeof(struct Effect)) !=
                sizeof(struct Effect);
        for (ef = LoadTarget->effects; ef->next != NULL && !error; ef = ef->next) {
            PoolAlloc((uint8_t *)&ef->next, sizeof(struct Effect), &EffectPool);
            error = FileRead(file, (int32_t)ef->next, sizeof(struct Effect)) != sizeof(struct Effect);
        }
    }
    LoadTarget->turn = NULL;
    LoadTarget->next = NULL;
    if (!error && any_dropped)
        ShowMessageLine((int32_t)MsgScrollsDropped2, 4, 0);
    if (!error) {
        for (it = LoadTarget->items; it != NULL; it = it->next) {
            if (it->type == TYPE_SPECIAL_48 && it->spell_slot[3] == EFFECT_83) {
                fix_stats = 1;
                it->readied = 0;
            }
            if (it->type == TYPE_2D && it->bonus == BONUS_TOO_HIGH)
                it->bonus = BONUS_ALLOWED;
        }
        if (fix_stats)
            RecomputeStat(LoadTarget, 0);
        LoadTarget->can_advance_level = CanAdvanceLevel(LoadTarget);
    }
    return !error;
}
