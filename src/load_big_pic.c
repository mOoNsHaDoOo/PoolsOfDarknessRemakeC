/* load_big_pic.c - module m3dad4 ($3DAD4-$3DB3A) of the original program.
 *
 * Loading one of the full-screen pictures (BIGPIC files).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern int8_t   BigPicId;               /* $76951 picture loaded */
extern uint8_t *BigPicture;             /* $77A4A */
extern uint8_t  PicFileNumber;          /* number of the picture files */
extern int8_t   LastBigPicId;           /* last big picture asked for */
extern __far char FmtBigPicFile[];      /* $3DB30 "bigpic%d" */

#define DISPLAY_BIG_PICTURE  3          /* SwitchDisplayMode */
#define PIC_GROUP            0x32

/*
 * LoadBigPic   [$3dad4]
 * Switches the display to the big picture and loads picture id of the
 * file, unless it is already there.
 */
void LoadBigPic(int16_t id)
{
    int8_t pic = (int8_t)id;

    SwitchDisplayMode(DISPLAY_BIG_PICTURE);
    if (BigPicId == pic)
        return;
    SetPictureGroup(PIC_GROUP);
    LoadPicture((uint8_t *)FormatText((int32_t)FmtBigPicFile, (uint16_t)PicFileNumber), (uint8_t)pic,
                0, 0, (uint8_t *)&BigPicture);
    BigPicId = pic;
    LastBigPicId = pic;
}
