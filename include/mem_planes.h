/* mem_planes.h - module m54ff0 ($54FF0-$55B50): joystick state, clipping,
 * memory moves, unpackers, bitplane conversions, file slots.  Hand-written
 * interface of src/mem_planes.c ($55614, a library call trampoline, stays
 * in assembler). */
#ifndef POD_MEM_PLANES_H
#define POD_MEM_PLANES_H

/* a row of a screen plane (40 bytes), as ScrollPlanes moves it */
struct PlaneRowHalf {
    uint32_t longs[5];                  /* 20 bytes, moved by longs */
};
struct PlaneRow {
    struct PlaneRowHalf left;
    struct PlaneRowHalf right;
};

int8_t JoystickButton(void);
int16_t JoystickDelta(int16_t *dx, int16_t *dy);
int16_t JoystickDirection(void);
void SetClipRect(int16_t top, int16_t left, int16_t bottom, int16_t right);
void ResetClipRect(void);
void IntersectClipRect(int16_t top, int16_t left, int16_t bottom, int16_t right);
void SaveClipRect(void);
void RestoreClipRect(void);
int16_t DoubleBits(int32_t value);
void ChunkyToPlanar4(uint8_t *src, uint8_t *dest, uint16_t plane_size, uint16_t count);
uint8_t *HuffmanDecode(uint8_t *src, uint8_t *dest, int16_t count, uint8_t *table);
uint8_t *UnpackBits(uint8_t *src, uint8_t *dest, int16_t count);
void MoveMem(void *src, void *dest, int16_t count);
void SetMem(void *dest, int16_t count, int16_t value);
void MergePlanes4(uint8_t *s0, uint8_t *s1, uint8_t *s2, uint8_t *s3,
                  uint8_t *d0, uint8_t *d1, uint8_t *d2, uint8_t *d3);
void MergePlanes5(uint8_t *s0, uint8_t *s1, uint8_t *s2, uint8_t *s3, uint8_t *s4,
                  uint8_t *d0, uint8_t *d1, uint8_t *d2, uint8_t *d3, uint8_t *d4);
void ScrollPlanes(uint8_t *p0, uint8_t *p1, uint8_t *p2, uint8_t *p3, uint16_t from, uint16_t to,
                  int16_t rows, int16_t step);
struct PodInputEvent;                   /* slider.h */
int32_t __asm InputHandlerEntry(register __a0 struct PodInputEvent *events,
                                register __a1 void *data);
int32_t UnusedPlaneRoutine(void *base, int32_t offset, int32_t d0, void *a1);     /* in assembler */
int16_t SwapWord(int16_t value);
int32_t SwapLong(int32_t value);
void ReverseBytes(uint8_t *row, int16_t count);
void TranslatePlanes4(uint8_t *planes, int16_t plane_size, int16_t count, uint8_t *table);
void TranslatePlanes5(uint8_t *planes, int16_t plane_size, int16_t count, uint8_t *table);
void MoveMemLong(void *src, void *dest, int32_t count);
uint8_t *UnpackLZ(uint8_t *src, uint8_t *dest);
void DrawPacked4Planes(uint8_t *image, uint16_t plane_size, uint8_t **planes, uint16_t offset,
                       int16_t rows, int16_t bytes, uint16_t src_skip, uint16_t dest_skip);
void DrawPacked5Planes(uint8_t *image, uint16_t plane_size, uint8_t **planes, uint16_t offset,
                       int16_t rows, int16_t bytes, uint16_t src_skip, uint16_t dest_skip);
int16_t FreeFileSlot(void);
int16_t FileCreate(char *name);
int32_t FileDelete(char *name);
int32_t ConsoleAskYesNo(char *format, ...);

#endif
