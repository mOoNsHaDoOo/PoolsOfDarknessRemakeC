/* ecl_encounter_shop.c - module m3060a ($3060A-$30918) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands ENCOUNTER EXIT ($23), SOUND
 * ($2C), $29 (nothing in this game) and SHOP ($3C, one of eleven stocks of
 * items); waiting for a key with a timeout, a full-screen picture, the
 * title pictures.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char PictureSuffix[];      /* $308C4 added to the name of a full picture */
extern __far char NameTitle[];          /* $30912 file of the title pictures */


/* the stocks of the shops of command $3C: items first .. last of the
 * item list (ITEM.DAT records, $FF a random scroll) */
#define SHOPS           11

#define ECL_SOUND_SONG      0x80         /* $2C: bit 7 a song (1..), else a sound 2..14 */

extern uint16_t ShopFirstItem[SHOPS];      /* $721CC ECL shops: first item */
extern uint16_t ShopLastItem[SHOPS];       /* $721E2 ECL shops: last item */
extern uint16_t ShopItems[];            /* $721F8 ECL shops: item list (low byte: ITEM.DAT
                                           record) */

/*
 * EclEncounterExit   [$3060a]
 * ENCOUNTER EXIT ($23): clears the text box, updates the view and ends
 * the script (DOENCEXIT of Death Knights of Krynn; SURPRISE in Champions
 * of Krynn).
 */
void EclEncounterExit(void)
{
    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
    UpdateAfterMove();
    EclExit();
}

/*
 * EclSound   [$3062a]
 * SOUND ($2C, DOSOUND of Death Knights of Krynn; PARLAY in Champions of
 * Krynn) plays a sound: with bit 7, song n (the low bits, from 1)
 * of the music module; else the PlaySound commands 3..15 for the values
 * 2..14.
 */
void EclSound(void)
{
    uint8_t sound;

    EclReadOperands(1);
    sound = (uint8_t)EclEvalOperand(1);
    if (sound & ECL_SOUND_SONG)
        PlaySound((sound & 0x7f) + (SOUND_SONG_1 - 1));
    else if (sound < 15 && sound > 1)
        PlaySound(sound + 1);
}

/*
 * EclEncounterMenu   [$30680]
 * $29: does nothing in this game, as in Death Knights of Krynn (there
 * DOSAVECHARACTER; the ENCOUNTER menu of Champions of Krynn).
 */
void EclEncounterMenu(void)
{
    EclPC++;
}

/*
 * EclShop   [$30686]
 * SHOP ($3C, DOSTORE of Death Knights of Krynn, which has eight stocks)
 * n (1-11, else 1): its stock is put in the treasure
 * list, identified (IDENT_NAME_WORDS cleared), and the shop menu opens
 * on it.
 */
void EclShop(void)
{
    struct Item stock;
    struct ItemRecord record;
    struct Item *rest;
    uint8_t shop, i, id;
    uint16_t first, last;

    EclReadOperands(1);
    ClearLoadedMonsters();
    shop = (uint8_t)EclEvalOperand(1);
    if (shop > SHOPS || shop < 1)
        shop = 1;
    first = ShopFirstItem[shop - 1];
    last = ShopLastItem[shop - 1];
    for (i = (uint8_t)first; i <= last; i++) {
        id = (uint8_t)ShopItems[i - 1];
        if (id == NO_ITEM)
            MakeRandomScroll(&record);
        else
            record = ItemDataBlock[id];
        if (record.type == NO_ITEM)
            continue;
        CopyBytes(&record, &stock.type, sizeof(struct ItemRecord));
        stock.ident_flags &= ~IDENT_NAME_WORDS;
        stock.contents = NULL;
        stock.next = NULL;
        stock.name[41] = '\0';
        rest = TreasureItems;
        PoolAlloc(&TreasureItems, sizeof(struct Item), &ItemPool);
        *TreasureItems = stock;
        if (rest != NULL)
            TreasureItems->next = rest;
    }
    ShopMenu();
    ClearLoadedMonsters();
}

/*
 * DoNothing   [$307ca]
 * An empty function.
 * Never called by the game (docs/UNUSED.md).
 */
void DoNothing(void)
{
}

/*
 * WaitKeyTimeout   [$307cc]
 * Waits for a key at most delay * 0.8 seconds; Ctrl-S and Ctrl-T switch
 * sound and music and the wait goes on.  Returns the key, or a space when
 * the time ran out.
 */
int8_t WaitKeyTimeout(int16_t delay)
{
    int32_t end;
    int16_t key = NO_KEY;
    int8_t result;

    FlushKeys();
    end = GetTimeoutClock();
    end += (uint16_t)((uint16_t)delay * 80);
    for (;;) {
        while (!InputPending() && GetTimeoutClock() < end)
            ;
        if (!KeyPressed())
            break;
        key = GetKey();
        if (key == KEY_SOUND)
            ToggleSound();
        else if (key == KEY_MUSIC)
            ToggleMusic();
        else
            break;
    }
    if (GetTimeoutClock() >= end)
        result = NO_KEY;
    else
        result = (int8_t)key;
    FlushInput();
    return result;
}

/*
 * ShowFullPicture   [$3084e]
 * Shows picture index of the file name + "1" over the whole screen, with
 * its palette (palette) and fading in (fade).
 */
void ShowFullPicture(char *name, int16_t index, int16_t palette, int16_t fade)
{
    struct PictureSlot *picture = NULL;
    char file[12];

    strcpy(file, name);
    StrCat(file, PictureSuffix);
    LoadPicture(file, (uint8_t)index, 3, (uint8_t)fade ? 15 : 0, &picture);
    DrawPictureFrameAtCell(0, 0, 1, picture);
    SetPicturePalette((int8_t)palette, picture);
    FreePicture(&picture);
}

/*
 * ShowTitlePictures   [$308c6]
 * The title pictures 2 to 5, about eight seconds each; Esc stops.
 */
void ShowTitlePictures(void)
{
    int16_t picture;

    SetPictureGroup(DISK_1);
    for (picture = 2; picture <= 5; picture++) {
        ShowFullPicture(NameTitle, picture, 1, 1);
        if (WaitKeyTimeout(10) == KEY_ESC)
            break;
    }
    ShowPointer();
}
