/* pod_amiga.h - constants of the AmigaOS 1.3 includes used by the
 * hand-written code (which does not include the NDK headers): the values
 * are those of exec, dos, devices/audio.h and hardware/dmabits.h. */
#ifndef POD_AMIGA_H
#define POD_AMIGA_H

/* exec: AllocMem requirements */
#define MEMF_PUBLIC_CHIP_CLEAR  0x10003     /* MEMF_PUBLIC | MEMF_CHIP | MEMF_CLEAR */

/* exec: I/O requests */
#define CMD_READ         2

#endif
