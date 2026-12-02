/* read_monster_record.c - module m36598 ($36598-$36856) of the original program.
 *
 * Reads a monster from the monster file: the record is packed; once
 * unpacked it is a Player in the byte order of the PC version (words and
 * longs swapped here), followed by the monster's effects and items.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define PLAYER_SIZE       0x194
#define EFFECT_SIZE       0x0a
#define ITEM_SIZE         0x46
#define LOAD_GROUP_MONSTERS 0x32

extern __far char MonsterFileName[];     /* $3684E name of the monster file */
extern uint8_t EffectPool[];               /* $775A2 */
extern uint8_t ItemPool[];                 /* $76AE0 */
extern uint8_t ClassWeaponMasks[7];        /* $71E7A weapons usable per class */
extern uint8_t ReadingRecord;             /* $772D1 set while the lists are built */

/*
 * ReadMonsterRecord   [$36598]
 * Fills pl with monster number `monster`.  The items come from NewItem
 * when new_items is non zero, otherwise straight from the item pool.
 * The weapons the monster can use are the sum of the masks of its
 * classes.
 */
void ReadMonsterRecord(int16_t monster, int16_t new_items, Player *pl)
{
    uint8_t *packed;
    union MonsterBuffer buf;
    uint16_t packed_len;
    uint16_t unpacked_len, pos, effects, items;
    Effect *ef;
    Item *it;
    int8_t i;

    SetLoadGroup(LOAD_GROUP_MONSTERS);
    LoadDataFile((uint8_t *)MonsterFileName, 0, 0, (uint8_t)monster, (uint8_t *)&packed_len, buf.raw);
    /* the first two bytes: length of the unpacked data (big-endian) */
    unpacked_len = (uint16_t)(buf.file.length_high << 8) | buf.file.length_low;
    MoveMem(buf.file.packed, &buf.raw[(int32_t)MONSTER_PACKED_END - (int32_t)packed_len], packed_len);
    packed = &buf.raw[(int32_t)MONSTER_PACKED_END - (int32_t)packed_len];
    UnpackBits(packed, buf.raw, unpacked_len);

    MoveMem(buf.record.player, (uint8_t *)pl, PLAYER_SIZE);
    pl->items = NULL;
    pl->effects = NULL;
    pl->next = NULL;
    pl->turn = NULL;
    SetMem((uint8_t *)pl->readied, sizeof(pl->readied), 0);
    pl->age = SwapWord(pl->age);
    pl->platinum = SwapWord(pl->platinum);
    pl->gems = SwapWord(pl->gems);
    pl->jewelry = SwapWord(pl->jewelry);
    pl->experience = SwapLong(pl->experience);
    pl->experience_max = SwapLong(pl->experience_max);
    pl->monster_xp = SwapWord(pl->monster_xp);
    pl->encumbrance = SwapWord(pl->encumbrance);

    pos = 0;                        /* in buf.record.lists */
    ReadingRecord = 1;
    effects = buf.record.effect_count;
    items = buf.record.item_count;

    if (effects != 0) {
        PoolAlloc((uint8_t *)&pl->effects, EFFECT_SIZE, EffectPool);
        ef = pl->effects;
        do {
            CopyBytes((Player *)&buf.record.lists[pos], (Player *)ef, sizeof(struct MonsterFileEffect));
            ef->next = NULL;
            ef->duration = SwapWord(ef->duration);
            pos += sizeof(struct MonsterFileEffect);
            if (effects > 1) {
                PoolAlloc((uint8_t *)&ef->next, EFFECT_SIZE, EffectPool);
                ef = ef->next;
            }
        } while (--effects != 0);
    }

    if (items != 0) {
        if ((uint8_t)new_items)
            pl->items = (Item *)NewItem();
        else
            PoolAlloc((uint8_t *)&pl->items, ITEM_SIZE, ItemPool);
        it = pl->items;
        do {
            it->name[0] = '\0';
            it->name[41] = '\0';
            it->next = NULL;
            CopyBytes((Player *)&buf.record.lists[pos], (Player *)&it->type, sizeof(struct MonsterFileItem));
            it->contents = NULL;
            it->weight = SwapWord(it->weight);
            it->value = SwapWord(it->value);
            pos += sizeof(struct MonsterFileItem);
            if (items > 1) {
                if ((uint8_t)new_items)
                    it->next = (Item *)NewItem();
                else
                    PoolAlloc((uint8_t *)&it->next, ITEM_SIZE, ItemPool);
                it = it->next;
            }
        } while (--items != 0);
    }

    ReadingRecord = 0;
    FlushKeys();
    pl->weapon_mask = 0;
    for (i = 0; i <= 6; i++) {
        if (pl->level[i] != 0)
            pl->weapon_mask += ClassWeaponMasks[i];
    }
}
