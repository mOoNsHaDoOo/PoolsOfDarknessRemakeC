/* play_title_intro.c - module m30918 ($30918-$309C4) of the original program.
 *
 * The title sequence: the title picture and nine pictures of the intro,
 * then the title pictures.  Esc stops everything; any other key jumps to
 * the title pictures.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_keys.h"

extern __far char NameIntro[];          /* $309B8 file of the intro pictures */
extern __far char NameTitle2[];         /* $309BE file of the title picture */

/*
 * PlayTitleIntro   [$30918]
 * The title picture, then the intro pictures 1 to 9, eight seconds each,
 * with the title song; Esc ends the intro at once (pointer shown again),
 * another key skips to the title pictures.  A click or Space give the same
 * result as the time running out (WaitKeyTimeout), so they skip nothing.
 */
void PlayTitleIntro(void)
{
    int16_t scene;
    int8_t key;

    SwitchDisplayMode(5);
    SelectDrawBuffer(0);
    SetCurrentPicture(NULL);
    PlaySound(SOUND_SONG_1);
    SetPictureGroup(DISK_1);
    HidePointer();
    for (scene = 0; scene <= 9; scene++) {
        /* scene 0: the title picture, then the intro pictures 1-9 */
        ShowFullPicture(scene != 0 ? NameIntro : NameTitle2, MaxWord(1, scene), 1, 1);
        key = WaitKeyTimeout(10);
        if (key == KEY_ESC) {
            ShowPointer();
            return;
        }
        if (key != NO_KEY)
            break;
        FillScreenColour(0);
    }
    ShowTitlePictures();
}
