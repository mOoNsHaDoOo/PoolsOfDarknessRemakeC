/* records_test.c - POD_TEST_RECORDS=1: the records of the files on the host
 * (docs/PORTING.md, phase 3, records and saved games).
 *
 *   SDL_VIDEODRIVER=dummy POD_TEST_RECORDS=1 POD_DATA=<copy of the game> build/host/pod
 *   python3 tools/check_records.py <copy of the game>/SAVE
 *
 * Runs in the context of the game (HostTestEntry, host/runtime.c), after
 * the memory of the game is allocated as GameMain does, and calls the
 * functions of the game that read and write the files: ITEM.DAT, a
 * character (HOPE.pc), a saved game (SAVGAMA.PTY) and a vault (VaultA.DAT)
 * of the save disk are read and written again as T_*; each file written is
 * read back and written a second time (T2_*).  Prints what it read; the
 * exit code is the number of failed steps.  tools/check_records.py then
 * compares the files written with the originals field by field (the
 * layout of tools/structs.json). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "pod_records.h"
#include "pod_game.h"

static int failures;
static Player *Hope;

static void check(int ok, const char *what)
{
    printf("records test: %-44s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok)
        failures++;
}

/* opens an AmigaDOS name, passes it to the function of the game */
static int with_file(const char *name, int create, int32_t (*fn)(int16_t))
{
    char path[80];
    int16_t slot;
    int32_t ok;

    strcpy(path, name);
    slot = create ? FileCreate(path) : FileOpenExisting(path);
    if (slot < 0) {
        printf("records test: cannot open %s\n", name);
        return 0;
    }
    ok = fn(slot);
    FileClose(slot);
    return ok != 0;
}

static int32_t read_items(int16_t f) { return ReadItemDataBlock(f); }
static int32_t read_types(int16_t f) { return ReadItemTypes(f); }
static int32_t read_char(int16_t f) { return ReadCharacterFile(f); }
static int32_t write_char(int16_t f) { return WriteCharacterFile(f); }
static int32_t read_game(int16_t f) { return ReadSaveGame(f); }
static int32_t write_game(int16_t f) { return WriteSaveGame(f); }
static int32_t read_vault(int16_t f) { return ReadVault(f); }
static int32_t write_vault(int16_t f) { return WriteVault(f); }

static void show_player(Player *pl)
{
    Item *it;
    Effect *ef;
    int n = 0;

    printf("  %-15s race %d class %d level %d hp %d/%d exp %lu age %u plat %u AC %d\n",
           pl->name, pl->race, pl->char_class, pl->level[0], pl->hp, pl->hp_max,
           (unsigned long)pl->experience, pl->age, pl->platinum, pl->armor_class);
    for (it = pl->items; it != NULL; it = it->next, n++)
        printf("    item type %3d weight %4u value %5u qty %d readied %d\n",
               it->type, it->weight, it->value, it->quantity, it->readied);
    for (ef = pl->effects; ef != NULL; ef = ef->next)
        printf("    effect %3d duration %u param %d\n", ef->type, ef->duration, ef->param);
}

static void free_party(void)
{
    Player *pl;

    while (PartyList != NULL) {
        pl = PartyList;
        PartyList = pl->next;
        FreePlayer(&pl);
    }
    CurrentPlayer = NULL;
    GameVars->party_count = 0;
}

/* a character file: read, written, read back and written again */
static void character(const char *name, const char *out1, const char *out2)
{
    Player *pl;
    int ok;

    PoolAlloc(&pl, PLAYER_SIZE, &PlayerPool);
    SetMem(pl, PLAYER_SIZE, 0);
    LoadTarget = pl;
    ok = with_file(name, 0, read_char);
    check(ok, name);
    if (!ok)
        return;
    show_player(pl);
    LoadTarget = pl;
    check(with_file(out1, 1, write_char), out1);
    FreePlayer(&pl);

    PoolAlloc(&pl, PLAYER_SIZE, &PlayerPool);
    SetMem(pl, PLAYER_SIZE, 0);
    LoadTarget = pl;
    check(with_file(out1, 0, read_char), "read back");
    LoadTarget = pl;
    check(with_file(out2, 1, write_char), out2);
    Hope = pl;                          /* its items go to the vault */
}

static void saved_game(const char *name, const char *out1, const char *out2)
{
    Player *pl;
    int ok;

    ok = with_file(name, 0, read_game);
    check(ok, name);
    if (!ok)
        return;
    printf("  at %d,%d mode %d/%d wall set %d slot %d, %d members\n", PartyX, PartyY,
           PrevGameMode, GameMode, CurrentWallSet, CurrentWallSlot,
           GameVars->party_count);
    for (pl = PartyList; pl != NULL; pl = pl->next)
        show_player(pl);
    check(with_file(out1, 1, write_game), out1);
    free_party();
    check(with_file(out1, 0, read_game), "read back");
    check(with_file(out2, 1, write_game), out2);
    free_party();
}

static void show_vault(void)
{
    Item *it, *in;
    int n;

    printf("  money %d %d %d, %d items\n", PooledMoney[0], PooledMoney[1], PooledMoney[2],
           VaultItemCount());
    for (it = TreasureItems; it != NULL; it = it->next) {
        printf("    item type %3d weight %4u value %5u qty %d\n",
               it->type, it->weight, it->value, it->quantity);
        if (it->type != IT_BUNDLE)
            continue;
        for (in = it->contents, n = 0; in != NULL && n < it->quantity; in = in->contents, n++)
            printf("      inside: type %3d weight %4u value %5u\n",
                   in->type, in->weight, in->value);
    }
}

static void vault(const char *name, const char *out1, const char *out2)
{
    if (!with_file(name, 0, read_vault)) {
        check(0, name);
        return;
    }
    check(1, name);
    show_vault();
    check(with_file(out1, 1, write_vault), out1);
    check(with_file(out1, 0, read_vault), "read back");
    check(with_file(out2, 1, write_vault), out2);
}

/* a vault with money, the items of HOPE.pc and a bundle of two of them */
static void filled_vault(const char *out1, const char *out2)
{
    Item *bundle, *a, *b, *last;

    if (Hope == NULL || Hope->items == NULL)
        return;
    FreeVaultItems();
    PooledMoney[0] = 1234567;
    PooledMoney[1] = -2;
    PooledMoney[2] = 70000;
    TreasureItems = Hope->items;
    Hope->items = NULL;
    PoolAlloc(&bundle, ITEM_SIZE, &ItemPool);
    PoolAlloc(&a, ITEM_SIZE, &ItemPool);
    PoolAlloc(&b, ITEM_SIZE, &ItemPool);
    CopyBytes(TreasureItems, a, ITEM_SIZE);
    CopyBytes(TreasureItems->next, b, ITEM_SIZE);
    CopyBytes(TreasureItems, bundle, ITEM_SIZE);
    bundle->type = IT_BUNDLE;
    bundle->quantity = 2;
    bundle->weight = 2;
    bundle->contents = a;
    a->contents = b;
    a->next = b->next = b->contents = bundle->next = NULL;
    for (last = TreasureItems; last->next != NULL; last = last->next)
        ;
    last->next = bundle;
    SetVaultItemCount(8);
    show_vault();
    check(with_file(out1, 1, write_vault), out1);
    check(with_file(out1, 0, read_vault), "read back");
    show_vault();
    check(VaultItemCount() == 8 && PooledMoney[1] == -2, "vault contents read back");
    check(with_file(out2, 1, write_vault), out2);
}

/* the name of a character read from its file (the list of the load menu) */
static void character_name(const char *name)
{
    struct TextLine line;

    memset(&line, 0, sizeof(line));
    CharNameDest = &line;
    check(with_file(name, 0, ReadCharFileName) && strcmp(line.text, "HOPE") == 0,
          "name of the character in the file");
    printf("  %s\n", line.text);
}

static int32_t read_import(int16_t f) { return ReadImportCharacter(f); }

static int be(const uint8_t *p, int size)
{
    int v = 0, i;

    for (i = 0; i < size; i++)
        v = v << 8 | p[i];
    return v;
}

/* a character of the import format (no such file here: one is made with
 * the converters, its numbers checked at the offsets of the Amiga record,
 * and read by the game) with two items and an effect */
static void import_character(const char *name)
{
    struct ImportRecord rec;
    Item item;
    Effect ef;
    uint8_t file[512];
    char path[40];
    int16_t slot;
    Player *pl;
    int ok;

    memset(&rec, 0, sizeof(rec));
    strcpy(rec.name, "IMPORTED");
    rec.race = 2;
    rec.age = 0x1234;
    rec.coins[0] = 300;
    rec.coins[2] = 7;
    rec.experience = 0x01020304;
    rec.monster_xp = 0x0506;
    rec.encumbrance = 0x0708;
    rec.items = LONG_TO_ADDR(struct Item *, 0x00c80000);    /* items follow */
    rec.effects = LONG_TO_ADDR(struct Effect *, 0x00c80100);
    rec.next = LONG_TO_ADDR(struct Player *, 0x00c80200);
    HostRecordToFile(REC_ImportRecord, file, &rec);
    ok = be(file + 0x6e, 2) == 0x1234 && be(file + 0xa6, 2) == 300 && be(file + 0xaa, 2) == 7
        && be(file + 0xc8, 4) == 0x01020304 && be(file + 0xea, 2) == 0x0506
        && be(file + 0x138, 2) == 0x0708 && be(file + 0xfe, 4) == 0x00c80000
        && be(file + 0x96, 4) == 0x00c80100 && be(file + 0x13a, 4) == 0x00c80200
        && memcmp(file, "IMPORTED", 9) == 0;
    check(ok, "import record in the Amiga layout");

    strcpy(path, name);
    slot = FileCreate(path);
    FileWrite(slot, file, HostRecordTable[REC_ImportRecord].size);
    memset(&item, 0, sizeof(item));
    strcpy(item.name, "first");
    item.type = 30;
    item.weight = 0x0102;
    item.value = 0x0304;
    item.next = LONG_TO_ADDR(Item *, 0x00c80300);           /* another one follows */
    HostRecordToFile(REC_Item, file, &item);
    FileWrite(slot, file, HostRecordTable[REC_Item].size);
    item.next = NULL;
    item.weight = 0x0506;
    HostRecordToFile(REC_Item, file, &item);
    FileWrite(slot, file, HostRecordTable[REC_Item].size);
    memset(&ef, 0, sizeof(ef));
    ef.type = 95;
    ef.duration = 0x0a0b;
    HostRecordToFile(REC_Effect, file, &ef);
    FileWrite(slot, file, HostRecordTable[REC_Effect].size);
    FileClose(slot);

    PoolAlloc(&pl, PLAYER_SIZE, &PlayerPool);
    SetMem(pl, PLAYER_SIZE, 0);
    LoadTarget = pl;
    ok = with_file(name, 0, read_import);
    check(ok, name);
    if (!ok)
        return;
    show_player(pl);
    ok = strcmp(pl->name, "IMPORTED") == 0 && pl->race == 1 && pl->age == 0x1234
        && pl->platinum == 300 && pl->jewelry == 7 && pl->experience == 0x01020304
        && pl->monster_xp == 0x0506 && pl->encumbrance == 0x0708 && pl->next == NULL
        && pl->items != NULL && pl->items->weight == 0x0102 && pl->items->value == 0x0304
        && pl->items->next != NULL && pl->items->next->weight == 0x0506
        && pl->items->next->next == NULL && pl->effects != NULL
        && pl->effects->duration == 0x0a0b && pl->effects->next == NULL;
    check(ok, "imported character");
    FreePlayer(&pl);
}

/* a monster of the monster file (PC byte order): only when
 * POD_TEST_MONSTER is set, it needs the libraries of the game (phase 3,
 * resources) */
static void monster(int16_t number)
{
    Player *pl;

    PoolAlloc(&pl, PLAYER_SIZE, &PlayerPool);
    SetMem(pl, PLAYER_SIZE, 0);
    ReadMonsterRecord(number, 0, pl);
    printf("  monster %d: xp %u, AC base %d, THAC0 base %d, move %d, hit dice %d, items %s\n",
           number, pl->monster_xp, pl->armor_class_base, pl->thac0_base, pl->movement_base,
           pl->highest_level, pl->items != NULL ? "yes" : "no");
    show_player(pl);
    FreePlayer(&pl);
}

int HostRecordsTest(void)
{
    int i;

    printf("records test: POD_TEST_RECORDS\n");
    for (i = 0; i < REC_COUNT; i++)
        printf("records test: %-12s %3d bytes in a file, %3d in memory\n",
               HostRecordTable[i].name, HostRecordTable[i].size,
               HostRecordTable[i].host_size);
    AllocGameMemory();

    /* the item types (bytes) for RecalcStats, as InitGame loads them */
    check(with_file("DISK1:ITEMS.DAT", 0, read_types), "DISK1:ITEMS.DAT");
    check(with_file("DISK1:ITEM.DAT", 0, read_items), "DISK1:ITEM.DAT");
    printf("  record 1: type %d weight %u value %u\n", ItemDataBlock[1].type,
           ItemDataBlock[1].weight, ItemDataBlock[1].value);

    character("SAVE:HOPE.pc", "SAVE:T_HOPE.pc", "SAVE:T2_HOPE.pc");
    character_name("SAVE:HOPE.pc");
    import_character("SAVE:T_IMPORT");
    saved_game("SAVE:SAVGAMA.PTY", "SAVE:T_SAVGAMA.PTY", "SAVE:T2_SAVGAMA.PTY");
    vault("SAVE:VaultA.DAT", "SAVE:T_VaultA.DAT", "SAVE:T2_VaultA.DAT");
    filled_vault("SAVE:T_VaultX.DAT", "SAVE:T2_VaultX.DAT");

    if (getenv("POD_TEST_MONSTER") != NULL) {
        static char *args[] = { "pod", NULL };

        SetColourMode(1);                  /* the screen and the resources, as GameMain */
        InitSystem(1, args, 0x96, 400);
        for (i = 1; i <= atoi(getenv("POD_TEST_MONSTER")); i++)
            monster((int16_t)i);
    }

    printf("records test: %d failed\n", failures);
    return failures;
}
