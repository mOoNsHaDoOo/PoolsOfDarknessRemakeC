/* shop_menu.c - module m3f7ea ($3F7EA-$3FAF0) of the original program.
 *
 * The shop menu (buy, view, take, pool, share, appraise, exit) and two
 * functions of the music module player: stopping the song of the module
 * and starting one.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

/* entries of the shop menu */
enum { SHOP_BUY, SHOP_VIEW, SHOP_TAKE, SHOP_POOL, SHOP_SHARE, SHOP_APPRAISE, SHOP_EXIT };

extern char *ShopMenuText;              /* $7355A entries of the shop menu */
extern char *ShopkeeperSaysText;        /* $73412 text: the shopkeeper speaks as you leave */
extern char *GoBackForItemsText;        /* $73416 text: go back for your treasure? */
/* the music module player (code at the end of the program) */
extern int8_t SoundWasEnabled;          /* $74FF5 sound effects on before the song */
#define ModuleStop         MusicStopSong    /* stops the module playing */
#define ModuleSelectSong   MusicSelectScore    /* selects a song of the module (0: not found) */
#define ModulePlay         MusicPlaySong    /* starts playing */

extern __far char MsgSongNotFound[];    /* $3FADE */


/*
 * ShopMenu   [$3f7ea]
 * The full menu while the party has money in the pool, otherwise without
 * Take and Share; the keys that cycle the party member move the
 * highlight.  TreasureAvailable tells whether coins are left in the pool
 * (f.has_money) and whether items are (TreasureItems, here the goods of
 * the shop: f.has_items).
 * Leaving with money still in the pool asks whether to go back for it.  After every command but
 * View and Share the screen is redrawn; after Pool only when the appraisal last asked for it (sic:
 * the flag of AppraiseGems, possibly never set).
 */
void ShopMenu(void)
{
    struct ShopFrame f;
    Item *it;
    uint8_t choice;
    uint8_t entry;
    uint8_t highlight;
    int8_t leave;

    PrevGameMode = GameMode;
    GameMode = GM_SHOP;
    ShopRedrawsExploreFrame = 0;
    RedrawScreen();
    ShopRedrawsExploreFrame = 1;
    ShowPartyList(CurrentPlayer);
    ClearMem(PooledMoney, sizeof(PooledMoney));
    PoolMoneyLeft = 0;
    leave = 0;
    for (it = TreasureItems; it != NULL; it = it->next)
        PrintItemName(0, 0, it, 0, 0, 0, 0);

    highlight = 1;
    do {
        TreasureAvailable(&f.has_money, &f.has_items);
        if (f.has_money) {
            MenuInitEntries(6);
        } else {
            /* no money in the pool: no Take and no Share */
            f.entry_count = 0;
            for (entry = SHOP_BUY; entry <= SHOP_EXIT; entry++) {
                if (entry != SHOP_TAKE && entry != SHOP_SHARE)
                    MenuAddEntry(entry, &f.entry_count);
            }
        }
        MenuSelection = highlight;
        choice = WaitContinue(EmptyTextPtr, ShopMenuText, 1, 0);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            switch (choice) {
            case KEY_ESC:
                choice = SHOP_EXIT;
                break;
            case KEYPAD(4): case KEYPAD(5): case KEYPAD(7): case KEYPAD(8):
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
                choice = NO_CHOICE;
                break;
            }
        }

        switch (choice) {
        case SHOP_BUY:      ShopBuyItem(); break;
        case SHOP_VIEW:     CharacterViewMenu(&f.view_done); break;
        case SHOP_TAKE:     TakeMoney(); break;
        case SHOP_POOL:     PoolPartyMoney(); break;
        case SHOP_SHARE:    SharePooledMoney(); break;
        case SHOP_APPRAISE: AppraiseGems(&f.appraise_redraw); break;
        case SHOP_EXIT:
            TreasureAvailable(&f.has_money, &f.has_items);
            if (!f.has_money) {
                leave = 1;
            } else {
                PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                             COLOUR_NORMAL, 0, 1, ShopkeeperSaysText);
                PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                             COLOUR_WHITE, 0, 0, GoBackForItemsText);
                /* the original also pushes a word 1 after the text */
                if (!AskYesNo(EmptyTextPtr))
                    leave = 1;
                else
                    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
            }
            break;
        }

        switch (choice) {
        case SHOP_BUY: case SHOP_TAKE: case SHOP_APPRAISE:
            RedrawScreen();
            break;
        case SHOP_POOL:
#ifdef POD_FIX_BUGS
            /* fixed: redrawn like after the other commands, not after a
             * flag left by the last appraisal (possibly never set) */
            RedrawScreen();
#else
            if (f.appraise_redraw)          /* sic */
                RedrawScreen();
#endif
            break;
        }
    } while (!leave);
    GameMode = PrevGameMode;
}

/*
 * ResumeMusic   [$3fa40]
 * Stops the song of the music module and gives the audio back to the
 * sound effects, as they were before the song.
 */
void ResumeMusic(void)
{
    if (MusicModuleLoaded && ModuleSongPlaying) {
        ModuleStop();
        SndStop();
        OpenAudio();
        SetSoundEnabled(SoundWasEnabled);
        ModuleSongPlaying = 0;
    }
}

/*
 * PlayModuleSong   [$3fa6c]
 * Plays song number 'song' of the music module.  Without a module only
 * song 0 is accepted (and does nothing); another one buzzes twice.
 */
void PlayModuleSong(int16_t song)
{
    if (!MusicModuleLoaded) {
        if (song != 0) {
            ErrorBuzz();
            WaitTicks(6);
            ErrorBuzz();
            return;
        }
        song = 0;
    }
    if (MusicModuleLoaded) {
        SoundWasEnabled = SoundEnabled();
        SoundStopAll();
        SetSoundEnabled(0);
        CloseAudio();
        if (!ModuleSelectSong((int32_t)song))
            ShowError(MsgSongNotFound, song);
        ModulePlay(0);
        ModuleSongPlaying = 1;
    }
}
