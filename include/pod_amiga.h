/* pod_amiga.h - constants of the AmigaOS 1.3 includes used by the
 * hand-written code (which does not include the NDK headers): the values
 * are those of exec, dos, devices/audio.h and hardware/dmabits.h. */
#ifndef POD_AMIGA_H
#define POD_AMIGA_H

/* exec: AllocMem requirements */
#define MEMF_CHIP               0x00002
#define MEMF_PUBLIC_CHIP_CLEAR  0x10003     /* MEMF_PUBLIC | MEMF_CHIP | MEMF_CLEAR */

/* exec: I/O requests */
#define CMD_READ         2
#define CMD_WRITE        3
#define IOF_QUICK        0x01
#define ADIOF_PERVOL     0x10           /* audio.device: new period and volume */

/* custom chips: DMACON */
#define DMAF_SETCLR      0x8000

/* dos: Open modes, Lock access, Seek offsets, BCPL pointers */
#define MODE_OLDFILE     1005
#define MODE_NEWFILE     1006
#define ACCESS_READ      (-2)
#define OFFSET_BEGINNING (-1)
#define OFFSET_CURRENT   0
#define OFFSET_END       1
#ifdef POD_HOST
void *HostBaddr(int32_t bptr);          /* host/dos.c: the object of a BPTR */
void HostPoll(void);                    /* host/events.c: time passes (busy waits) */
void HostInputPoll(void);               /* host/events.c: the input is looked at */
int32_t HostSeed(int32_t seed);         /* host/main.c: POD_SEED or the seed given */
#define BADDR(bptr)      HostBaddr(bptr)
#else
#define BADDR(bptr)      ((void *)((uint32_t)(bptr) << 2))
#endif

/* devices/inputevent.h: InputEvent.ie_Code of the mouse buttons */
#define IECODE_LBUTTON   0x68
#define IECODE_RBUTTON   0x69
#define IECODE_UP_PREFIX 0x80           /* + button: released */
#define IECODE_NOBUTTON  0xff           /* the mouse moved */

#endif
