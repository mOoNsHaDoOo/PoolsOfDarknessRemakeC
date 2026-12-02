/* show_3d_sprite.c - module m3da24 ($3DA24-$3DAD4) of the original program.
 *
 * Freeing the picture file of an event, and showing a frame of a sprite
 * in the 3D view.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern struct PicInfo EventPicture;     /* $77434 the event picture (LoadPicFile) */
extern uint8_t *PicFilePicture;         /* $77436 its picture */
extern char   LoadedPicFileName[];      /* $75B16 */
extern uint8_t  LoadedPicId;            /* $75B40 */

extern __far char EmptyPicName2[];       /* $3DA50 "" */
extern __far char MsgIllegalSpriteRange[]; /* $3DAB4 */

#define NO_PICTURE     0xff
#define SPRITE_CELL    3                /* cell of the 3D view where sprites go */

/*
 * UnloadPicFile   [$3da24]
 * Frees the picture loaded by LoadPicFile and forgets which it was.
 */
void UnloadPicFile(void)
{
    FreePicture((uint8_t *)&PicFilePicture);
    ClearMem((int32_t)&EventPicture, sizeof(EventPicture));
    strcpy(LoadedPicFileName, EmptyPicName2);
    LoadedPicId = NO_PICTURE;
}

/*
 * Show3DSprite   [$3da52]
 * Frame 1..3 of the sprite (the farthest first); anything else ends the
 * game with an error.
 */
void Show3DSprite(int16_t frame)
{
    uint8_t f = (uint8_t)frame;

    if (f < 1 || f > 3) {
        ShowError((int32_t)MsgIllegalSpriteRange);
        QuitGame();
    }
    if (PicFilePicture == NULL)
        return;
    DrawPictureFrameAtCell(SPRITE_CELL, SPRITE_CELL, f, PicFilePicture);
    SetCurrentPicture(PicFilePicture);
    WaitMillis(300);
    UpdateScreen();
}
