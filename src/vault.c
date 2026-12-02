/* vault.c - module m4d9b6 ($4D9B6-$4E220) of the original program.
 *
 * The vault, where the party leaves money and items between adventures
 * (kept in a file of the save disk with the treasure records), and the
 * screen frames: the borders and dividers drawn around the 3D view, the
 * character sheet, the menus and the combat map.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

#define ITEM_CONTAINER   'I'    /* Item.type: holds other items (contents) */
#define ITEM_RECORD      0x14   /* bytes of an item saved in the vault: from Item.type */
#define VAULT_ITEMS      200    /* item records in the vault file (padded) */
#define MONEY_SIZE       12     /* bytes of the money left in the vault */
#define VAULT_FILE_SLOT  'T'    /* VaultSlot: the vault file */

/* frame pictures (DrawResourcePicture(8000, 8000, 1, n)) */
#define FRAME_RES        8000
#define FRAME_TOP        1
#define FRAME_LEFT       2
#define FRAME_RIGHT      3
#define FRAME_BOTTOM     4
#define FRAME_COMBAT_A   5
#define FRAME_COMBAT_B   6
#define DIVIDER_ROW_2    7
#define DIVIDER_ROW_8    8
#define DIVIDER_ROW_16   9
#define DIVIDER_ROW_20   10
#define FRAME_SHEET      11
#define FRAME_EXPLORE    12

#define FRAME_GROUP      0x33   /* picture/resource group of the frames */
#define RES_FRAME        1      /* resource ids of the loaded frame */
#define RES_FRAME_ALT    0x13

/* vault menu entries */
enum { VAULT_VIEW, VAULT_TAKE, VAULT_POOL, VAULT_SHARE, VAULT_DROP, VAULT_EXIT };

/* first record of the vault item list in the file */
struct VaultHeader {
    uint16_t marker;               /* $FFFF */
    uint16_t count;                /* items in the list (containers count once) */
};

/* money and items left in the vault (the treasure records) */
extern uint8_t  PooledMoney[MONEY_SIZE];  /* $76C40 */
extern struct Item *TreasureItems;      /* $76C4C */
extern struct Item *FreeingItem;          /* $779C8 the item being freed */
extern uint16_t  ItemPool;                 /* $76AE0 pool of the Item records */
extern uint8_t *ItemDataBlock;            /* $76E96 blank records to pad the vault file */
extern uint8_t  VaultHasItems;            /* $779D2 */
extern uint8_t  TreasureHasMoney;         /* $779D3 */
extern uint8_t  VaultSlot;                /* $779E0 */
extern uint16_t  VaultItemCountVar;        /* $7502C */
extern uint8_t  GameMode;                 /* $75B12 */
extern uint8_t  ShopShows3DView;                /* $779BF */
extern uint8_t  ShopVisitFlag;                /* $77A3C */
extern uint8_t *VaultMenuText;                /* $73592 entries of the vault menu */
extern uint16_t  LoadedFrame;                /* $7385A frame loaded ($FFFF none) */
extern uint8_t *GenFramePicture;          /* $7502E */

extern __far char VaultTitle[];         /* $4DF06 "" */
extern __far char GenFrameName[];       /* $4E1B8 */
extern __far char FrameFileName[];      /* $4E214 */
extern __far char FrameFileName2[];     /* $4E21A, the same name */

/*
 * FreeVaultItems   [$4d9b6]
 * Empties the vault in memory: the money and the item list (with the
 * items inside containers).
 */
void FreeVaultItems(void)
{
    struct Item *inner, *item;

    ClearMem((int32_t)PooledMoney, MONEY_SIZE);
    for (FreeingItem = TreasureItems; FreeingItem != NULL; ) {
        if (FreeingItem->type == ITEM_CONTAINER) {
            inner = FreeingItem->contents;
            for (LoopCounter = 1; LoopCounter <= (int16_t)FreeingItem->quantity; LoopCounter++) {
                if (inner != NULL) {
                    item = inner;
                    inner = inner->contents;
                    PoolFree((int32_t)item, sizeof(struct Item), (uint8_t *)&ItemPool);
                }
            }
        }
        item = FreeingItem;
        FreeingItem = FreeingItem->next;
        PoolFree((int32_t)item, sizeof(struct Item), (uint8_t *)&ItemPool);
    }
    TreasureItems = NULL;
}

/*
 * SetVaultItemCount   [$4da50]
 */
void SetVaultItemCount(int16_t count)
{
    VaultItemCountVar = count;
}

/*
 * VaultItemCount   [$4da58]
 */
int16_t VaultItemCount(void)
{
    return (int16_t)VaultItemCountVar;
}

/*
 * WriteVault   [$4da5e]
 * Writes the vault to an open file: the money, a header, the items
 * (ITEM_RECORD bytes each, the contents of a container after it), blank
 * records up to VAULT_ITEMS.  Empties the vault in memory and returns 1,
 * or 0 when a write fails.
 */
int32_t WriteVault(int16_t file)
{
    struct VaultHeader header;
    struct Item *item, *inner;
    int16_t written;

    if (FileWrite(file, (int32_t)PooledMoney, MONEY_SIZE) != MONEY_SIZE)
        return 0;
    header.count = 0;
    for (item = TreasureItems; item != NULL; item = item->next)
        header.count++;
    header.marker = 0xffff;
    written = 0;
    if (FileWrite(file, (int32_t)&header, sizeof(header)) != sizeof(header))
        return 0;
    for (item = TreasureItems; item != NULL; item = item->next) {
        if (FileWrite(file, (int32_t)&item->type, ITEM_RECORD) != ITEM_RECORD)
            return 0;
        written++;
        if (item->type == ITEM_CONTAINER) {
            inner = item;
            for (LoopCounter = 1; LoopCounter <= (int16_t)item->quantity; LoopCounter++) {
                inner = inner->contents;
                if (FileWrite(file, (int32_t)&inner->type, ITEM_RECORD) != ITEM_RECORD)
                    return 0;
                written++;
            }
        }
    }
    if (written < VAULT_ITEMS
        && FileWrite(file, (int32_t)ItemDataBlock, (VAULT_ITEMS - written) * ITEM_RECORD)
           != (int16_t)((VAULT_ITEMS - written) * ITEM_RECORD))
        return 0;
    FreeVaultItems();
    return 1;
}

/*
 * ReadVault   [$4db74]
 * Reads the vault written by WriteVault from an open file into the
 * treasure records.  A container whose contents are cut short keeps the
 * items read.  Returns 1, or 0 (vault emptied) when a read fails.
 */
int32_t ReadVault(int16_t file)
{
    struct VaultHeader header;
    struct Item record;
    struct Item *last, *inner;
    int8_t failed;
    uint16_t count = 0;

    FreeVaultItems();
    if (FileRead(file, (int32_t)PooledMoney, MONEY_SIZE) != MONEY_SIZE)
        return 0;
    VaultHasItems = 0;
    if (FileRead(file, (int32_t)&header, sizeof(header)) != sizeof(header))
        return 0;
    failed = 0;
    last = NULL;
    for (; header.count != 0 && !failed; header.count--) {
        SetMem((uint8_t *)&record, sizeof(record), 0);
        if (FileRead(file, (int32_t)&record.type, ITEM_RECORD) != ITEM_RECORD)
            failed = 1;
        if (failed)
            continue;
        /* append a new item to the list */
        if (TreasureItems != NULL) {
            PoolAlloc((uint8_t *)&last->next, sizeof(struct Item), (uint8_t *)&ItemPool);
            last = last->next;
        } else {
            PoolAlloc((uint8_t *)&TreasureItems, sizeof(struct Item), (uint8_t *)&ItemPool);
            last = TreasureItems;
        }
        MoveMem((uint8_t *)&record, (uint8_t *)last, sizeof(struct Item));
        VaultHasItems = 1;
        count++;
        if (last->type != ITEM_CONTAINER)
            continue;
        /* the items inside follow the container */
        inner = last;
        for (LoopCounter = 1; LoopCounter <= (int16_t)last->quantity && !failed; LoopCounter++) {
            SetMem((uint8_t *)&record, sizeof(record), 0);
            if (FileRead(file, (int32_t)&record.type, ITEM_RECORD) != ITEM_RECORD)
                failed = 1;
            if (failed) {
                last->quantity = LoopCounter - 1;
            } else {
                PoolAlloc((uint8_t *)&inner->contents, sizeof(struct Item), (uint8_t *)&ItemPool);
                inner = inner->contents;
                MoveMem((uint8_t *)&record, (uint8_t *)inner, sizeof(struct Item));
            }
        }
        count += last->quantity;
    }
    if (failed)
        FreeVaultItems();
    else
        SetVaultItemCount(count);
    return (int16_t)!failed;
}

/*
 * VaultMenu   [$4dd14]
 * The vault: view a character, take money and items, pool the party's
 * money, share it, drop items into the vault, exit (saves the vault file).
 */
void VaultMenu(void)
{
    uint8_t entries;
    uint8_t redraw;
    int8_t done;
    uint8_t choice;
    uint8_t highlight;

    GameMode = GM_VAULT;
    ShopShows3DView = 1;
    RedrawScreen();
    ShopShows3DView = 1;
    ShowPartyList(CurrentPlayer);
    FreeVaultItems();
    LoadVaultFile();
    ShopVisitFlag = 0;
    done = 0;
    highlight = 1;
    do {
        ClearMem((int32_t)MenuEntries, sizeof(MenuEntries));
        entries = 0;
        MenuAddEntry(VAULT_VIEW, &entries);
        TreasureAvailable(&TreasureHasMoney, &VaultHasItems);
        if (TreasureHasMoney || VaultHasItems)
            MenuAddEntry(VAULT_TAKE, &entries);
        MenuAddEntry(VAULT_POOL, &entries);
        if (CurrentPlayer->platinum != 0 || CurrentPlayer->gems != 0
            || CurrentPlayer->jewelry != 0)
            MenuAddEntry(VAULT_SHARE, &entries);
        if (CurrentPlayer->items != NULL)
            MenuAddEntry(VAULT_DROP, &entries);
        MenuAddEntry(VAULT_EXIT, &entries);
        MenuSelection = highlight;
        SetMenuMode(2);
        choice = WaitContinue((int32_t)VaultTitle, VaultMenuText, 1, 0);
        highlight = MenuSelection;
        if (SpecialChoiceFlag && choice == KEY_ESC) {
            SpecialChoiceFlag = 0;
            choice = VAULT_EXIT;
        }
        redraw = 0;
        if (!SpecialChoiceFlag) {
            switch (choice) {
            case VAULT_VIEW:
                CharacterViewMenu(&redraw);
                break;
            case VAULT_TAKE:
                TakeMenu(&TreasureHasMoney, &VaultHasItems);
                break;
            case VAULT_POOL:
                PoolPartyMoney();
                break;
            case VAULT_SHARE:
                ChooseCoinType(0);
                ClearTextArea(1, 17, 38, 22);
                break;
            case VAULT_DROP:
                DropItemToVault((int32_t)&redraw);
                RedrawScreen();
                break;
            case VAULT_EXIT:
                done = 1;
                break;
            }
        } else if (choice == KEYPAD(4) || choice == KEYPAD(8)
                   || choice == KEYPAD(7) || choice == KEYPAD(5)) {
            /* keys that select another party member */
            PrintPartyRow(CurrentPlayer, 0);
            CyclePartyMember(choice);
            PrintPartyRow(CurrentPlayer, 1);
        }
    } while (!done);
    VaultSlot = VAULT_FILE_SLOT;
    SaveVaultFile();
    ClearLoadedMonsters();
}

/*
 * DrawFrameDivider   [$4df08]
 * Horizontal divider of the frame below text row 2, 8, 16 or 20.
 */
void DrawFrameDivider(int16_t row)
{
    if (row == 2)
        DrawResourcePicture(FRAME_RES, FRAME_RES, 1, DIVIDER_ROW_2);
    else if (row == 8)
        DrawResourcePicture(FRAME_RES, FRAME_RES, 1, DIVIDER_ROW_8);
    else if (row == 16)
        DrawResourcePicture(FRAME_RES, FRAME_RES, 1, DIVIDER_ROW_16);
    else if (row == 20)
        DrawResourcePicture(FRAME_RES, FRAME_RES, 1, DIVIDER_ROW_20);
}

/*
 * DrawPlainFrame   [$4df80]
 * Clears the screen and draws the four borders.
 */
void DrawPlainFrame(void)
{
    DrawOnFrontScreen(0);
    ClearTextArea(1, 1, 38, 22);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_TOP);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_LEFT);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_RIGHT);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_BOTTOM);
    InvalidateMenuBar();
}

/*
 * DrawCharacterFrame   [$4dff4]
 * Frame of the character sheet.
 */
void DrawCharacterFrame(void)
{
    DrawPlainFrame();
    DrawFrameDivider(8);
    DrawFrameDivider(16);
    DrawFrameDivider(20);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_SHEET);
    SetCurrentPicture(NULL);
}

/*
 * DrawExploreFrame   [$4e02e]
 * Frame around the 3D view.
 */
void DrawExploreFrame(void)
{
    DrawPlainFrame();
    DrawFrameDivider(16);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_EXPLORE);
    SetExploreFrameFlag(1);
}

/*
 * DrawPictureFrame   [$4e05c]
 */
void DrawPictureFrame(void)
{
    DrawPlainFrame();
    DrawFrameDivider(16);
}

/*
 * DrawMemorizeFrame   [$4e06c]
 */
void DrawMemorizeFrame(void)
{
    DrawPlainFrame();
    DrawFrameDivider(16);
    SetCurrentPicture(NULL);
}

/*
 * DrawCombatFrame   [$4e082]
 * Frame of the combat map, with the text column on the right.
 */
void DrawCombatFrame(void)
{
    DrawOnFrontScreen(0);
    ClearTextArea(23, 1, 38, 21);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_TOP);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_LEFT);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_RIGHT);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_COMBAT_A);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_COMBAT_B);
    InvalidateMenuBar();
}

/*
 * DrawTextOnlyFrame   [$4e10a]
 */
void DrawTextOnlyFrame(void)
{
    DrawPlainFrame();
    DrawFrameDivider(2);
    SetCurrentPicture(NULL);
}

/*
 * ShowGenFrame   [$4e120]
 * The frame with the "gen" picture (load game screen).
 */
void ShowGenFrame(void)
{
    SetPictureGroup(FRAME_GROUP);
    LoadPicture((uint8_t *)GenFrameName, 1, 0, 0, (uint8_t *)&GenFramePicture);
    DrawOnFrontScreen(0);
    ClearTextArea(1, 1, 38, 13);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_TOP);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_LEFT);
    DrawResourcePicture(FRAME_RES, FRAME_RES, 1, FRAME_RIGHT);
    DrawPictureAtCell(0, 0, GenFramePicture);
    SetCurrentPicture(NULL);
    InvalidateMenuBar();
    FreePicture((uint8_t *)&GenFramePicture);
}

/*
 * LoadFrame   [$4e1bc]
 * Loads the frame pictures of set 'frame' (0, 1, ...) unless already
 * loaded.
 */
void LoadFrame(int16_t frame)
{
    if (frame == (int16_t)LoadedFrame)
        return;
    LoadFrameLibrary(FRAME_GROUP, (uint8_t *)FrameFileName, frame + 1, RES_FRAME_ALT);
    FreeResource(RES_FRAME);
    LoadFrameLibrary(FRAME_GROUP, (uint8_t *)FrameFileName2, frame + 1, RES_FRAME);
    FreeResource(RES_FRAME_ALT);
    LoadedFrame = frame;
}
