/* pic_file.h - module m3d4be ($3D4BE-$3DA24): small helpers, comparisons
 * of texts, delays, loading a picture file.
 * Hand-written interface of src/pic_file.c. */
#ifndef POD_PIC_FILE_H
#define POD_PIC_FILE_H

#include "pod_shared.h"           /* struct PicInfo */

#define NO_PICTURE     0xff       /* picture id: none (or: keep what is loaded) */
#define NEVER_LOADED_PICTURE 9   /* LoadedPicId for which the view is not redrawn:
                                   no picture of PIC.TLB or SPRIT.TLB has id 9 and no
                                   script asks for it (only the debugging one that
                                   asks for any number), so the tests are always true */

int8_t IsOdd(int16_t value);
void CopyBytes(void *from, void *to, int16_t length);
int16_t Random(int16_t limit);
int8_t PollKey(void);
int8_t HighByte(int16_t value);
int8_t LowByte(int16_t value);
void SetProgramArgs(int16_t count, char **argv);
char *GetProgramArg(int16_t n);
void FormatTextPutChar(int16_t c);
char *FormatText(char *format, ...);    /* returns TextScratchBuffer */
int8_t StringGreater(char *a, char *b);
int8_t StringLess(char *a, char *b);
int8_t StringStartsWith(char *text, char *start);
int8_t StringIsPrefix(char *start, char *text);
void WaitMillis(int16_t ms);
void DrawPicFrame(int16_t column, int16_t row, int16_t draw, int16_t frame);
void LoadPicFile(char *name, int16_t id, int16_t unused, struct PicInfo *info);

#endif
