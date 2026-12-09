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
#define OFFSET_CURRENT   0
#define BADDR(bptr)      ((void *)((uint32_t)(bptr) << 2))

#endif
