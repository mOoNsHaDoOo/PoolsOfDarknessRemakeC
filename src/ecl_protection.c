/* ecl_protection.c - module m3060a ($3060A-$30918) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands $23 (leave the encounter),
 * $2C (play a sound), ENCOUNTER MENU (nothing in this game) and $3C (a
 * shop with one of eleven stocks of items); waiting for a key with a
 * timeout, a full-screen picture, the title pictures.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern __far char PictureSuffix[];      /* $308C4 added to the name of a full picture */
extern __far char NameTitle[];          /* $30912 file of the title pictures */

extern uint16_t EclPC;                  /* $76EA4 */

/* the stocks of the shops of command $3C: items first .. last of the
 * item list (ITEM.DAT records, $FF a random scroll) */
#define SHOPS           11

extern struct ItemRecord *ItemDataBlock; /* $76E96 item records of ITEM.DAT */
extern struct Item *TreasureItems;      /* $76C4C */
extern uint8_t ItemPool[];              /* $76AE0 */

#define NO_ITEM            0xff
#define IDENT_NAME_WORDS   0x07         /* Item.ident_flags: unidentified name words */

#define KEY_SOUND          0x13         /* Ctrl-S */
#define KEY_MUSIC          0x14         /* Ctrl-T */
#define NO_KEY             ' '          /* WaitKeyTimeout: time out */

#define SOUND_EFFECT       0x80         /* $2C: bit 7 an effect, else a sound 2..14 */

/* data without a name before (names given for this module) */
extern uint16_t ShopFirstItem[11];      /* $721CC ECL shops: first item */
extern uint16_t ShopLastItem[11];       /* $721E2 ECL shops: last item */
extern uint16_t ShopItems[];            /* $721F8 ECL shops: item list (low byte: ITEM.DAT record) */

/*
 * EclSurprise   [$3060a]
 * (opcode $23) clears the text box, updates the view and ends the script.
 */
void EclSurprise(void)
{
    ClearTextArea(1, 17, 38, 22);
    UpdateAfterMove();
    EclExit();
}

/*
 * EclParlay   [$3062a]
 * (opcode $2C) plays a sound: with bit 7, effect 13 + the low bits; else
 * sounds 3..15 for the values 2..14.
 */
void EclParlay(void)
{
    uint8_t sound;

    EclReadOperands(1);
    sound = (uint8_t)EclEvalOperand(1);
    if (sound & SOUND_EFFECT)
        PlaySound((sound & 0x7f) + 13);
    else if (sound < 15 && sound > 1)
        PlaySound(sound + 1);
}

/*
 * EclEncounterMenu   [$30680]
 * ENCOUNTER MENU: does nothing in this game.
 */
void EclEncounterMenu(void)
{
    EclPC++;
}

/*
 * EclProtection   [$30686]
 * (opcode $3C) shop n (1-11, else 1): its stock is put in the treasure
 * list, unidentified, and the shop menu opens on it.
 */
void EclProtection(void)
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
            MakeRandomScroll((uint8_t *)&record);
        else
            record = ItemDataBlock[id];
        if (record.type == NO_ITEM)
            continue;
        CopyBytes((struct Player *)&record, (struct Player *)&stock.type, sizeof(struct ItemRecord));
        stock.ident_flags &= ~IDENT_NAME_WORDS;
        stock.contents = NULL;
        stock.next = NULL;
        stock.name[41] = '\0';
        rest = TreasureItems;
        PoolAlloc((uint8_t *)&TreasureItems, sizeof(struct Item), ItemPool);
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
void ShowFullPicture(int32_t name, int16_t index, int16_t palette, int16_t fade)
{
    uint8_t *picture = NULL;
    char file[12];

    strcpy(file, (char *)name);
    StrCat((int32_t)file, (int32_t)PictureSuffix);
    LoadPicture((uint8_t *)file, (uint8_t)index, 3, (uint8_t)fade ? 15 : 0, (uint8_t *)&picture);
    DrawPictureFrameAtCell(0, 0, 1, picture);
    SetPicturePalette((int8_t)palette, picture);
    FreePicture((uint8_t *)&picture);
}

/*
 * ShowTitlePictures   [$308c6]
 * The title pictures 2 to 5, about eight seconds each; Esc stops.
 */
void ShowTitlePictures(void)
{
    int16_t picture;

    SetPictureGroup(0x31);
    for (picture = 2; picture <= 5; picture++) {
        ShowFullPicture((int32_t)NameTitle, picture, 1, 1);
        if (WaitKeyTimeout(10) == KEY_ESC)
            break;
    }
    ShowPointer();
}
