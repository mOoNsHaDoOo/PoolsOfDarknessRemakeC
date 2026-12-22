/* init_game.h - module m2d78a ($2D78A-$2DBF8): memory allocation and the
 * initial state of the game.
 * Hand-written interface of src/init_game.c. */
#ifndef POD_INIT_GAME_H
#define POD_INIT_GAME_H

/* LoadedPictures (DATA $77A48): pictures loaded by id; slot 0 is the big
 * picture (BigPicture, $77A4A) */
struct LoadedPicture {
    uint8_t id;                     /* picture id ($FF: none); only set at the start */
    uint8_t loaded;                 /* set to 1 for slot 0 only; never read */
    struct PictureSlot *picture;    /* the picture (NULL: none); slot 0 is used as
                                     * BigPicture, the others are only cleared */
};

/* EclCode points $8000 before the ECL program: it is indexed by the ECL
 * address of a byte (docs/ECL.md) */
#define ECL_BASE        0x8000
#define ECL_MEMORY_SIZE 0x1e00      /* bytes of the ECL memory, from ECL_BASE */

void PadLeft(char *text, int16_t width);
int16_t ReadItemTypes(int16_t file);
void AllocGameMemory(void);
void InitGame(void);

#endif
