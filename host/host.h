/* host.h - the host layer of the PC build (docs/PORTING.md): AmigaOS and
 * the Amiga hardware for the game sources of src/, on top of the C
 * library and SDL2.  Internal interface of the files of host/.
 *
 * The functions of AmigaOS have the names and the argument types of
 * include/pod_lib13.h (the game calls them as plain C functions when
 * POD_HOST is defined).  Phase 1: most of them only record the call
 * (POD_TRACE=1) and return a plausible value. */
#ifndef POD_HOST_H
#define POD_HOST_H

#include <stddef.h>
/* (POD_HOST_LAYER: the SAS/C keywords of the game headers, after the system
 * headers of the file, see host/sasc_keywords.h) */
#ifdef POD_HOST_LAYER
#include "sasc_keywords.h"
#endif
#include "pod.h"

/* ---- host/runtime.c: a test run by RuntimeMain in place of GameMain (the
 * files of the game opened as the game does: POD_TEST_RECORDS) */
extern int (*HostTestEntry)(void);
/* ---- phase 3, records (host/records_test.c): POD_TEST_RECORDS=1 */
int HostRecordsTest(void);

/* ---- host/main.c */
extern int HostTraceOn;                 /* POD_TRACE set: every call is logged */
extern const char *HostDataDir;         /* POD_DATA: the installation of the game */
void HostTrace(const char *fmt, ...);
#define HOST_TRACE(...)  do { if (HostTraceOn) HostTrace(__VA_ARGS__); } while (0)
void HostFatal(const char *fmt, ...);
/* the end of the program from inside the game (RuntimeExit) */
void HostExitGame(int code);

/* ---- host/memory.c: every address the game sees is in one window of
 * 2 GB (the program and the arena), so that it fits the longs of the
 * original as its offset from the base (ADDR_TO_LONG, pod_types.h) */
void HostMemoryInit(void);
void *HostAlloc(size_t size);           /* cleared, aligned to 16 bytes */
void HostFree(void *p);
size_t HostFreeBytes(void);
int HostInWindow(const void *p);        /* the address is in the window */
int HostMapped(const void *p);          /* ... and in the program or the arena */
extern uintptr_t HostWindowBase;

/* ---- host/context.c: the contexts of the game and of its tasks, each
 * on a stack of its own (from the arena) */
struct HostContext {
    void *sp;                           /* the saved registers are on its stack */
};
/* a context that will start in entry() on [stack, stack + size); entry
 * must never return (it switches away for the last time) */
void HostContextMake(struct HostContext *ctx, void *stack, size_t size, void (*entry)(void));
/* saves the running context in `from' and resumes `to' */
void HostContextSwitch(struct HostContext *from, struct HostContext *to);

/* ---- host/dos.c: BCPL pointers (file handles, locks, ...) are numbers that
 * HostBaddr turns into the host object (pod_amiga.h) */
int32_t HostBptr(void *object);
void HostBptrFree(int32_t bptr);
/* host path of an AmigaDOS name (volume: and directories looked up in
 * POD_DATA without regard to case); 0 if it is too long */
int HostPath(const char *amiga_name, char *out, size_t size, int must_exist);
/* phase 7, the data folder (host/main.c): the path of an entry of `dir'
 * found without regard to case, a folder, a folder where a file can be
 * written, a new folder (1: yes) */
int HostDataEntry(const char *dir, const char *name, char *out, size_t size);
int HostIsDir(const char *path);
int HostDirWritable(const char *dir);
int HostMakeDir(const char *path);
/* phase 3: the device list of dos (struct DosInfo) with the drives and the
 * volumes of POD_DATA */
void HostDosListInit(void *dos_info);

/* ---- host/exec.c */
void HostExecInit(void);
extern void *HostProcess;               /* what FindTask(NULL) returns */

/* ---- phase 2, time and input (host/exec.c, host/events.c, host/devices.c).
 * Everything runs in one thread.  The game's process is the "main"
 * context; a task started with AddTask (the music task) is a coroutine
 * with its own stack that runs when the main context polls (HostPoll)
 * and gives the CPU back when it blocks (DoIO, WaitIO, Wait).  The vertical
 * blank (50 Hz from the SDL clock), the SDL events, the input handler, the
 * vertical blank servers and the completion of I/O requests also happen
 * only in HostPoll, called by the exec functions the game waits or polls
 * with (GetMsg, Wait, WaitIO, DoIO of the timer, ...). */
/* exec.c: tasks, signals, message ports, interrupts */
int HostInTask(void);                   /* running in a task, not in the main context */
void HostBlock(int (*ready)(void *), void *arg); /* until ready(arg) is true */
void HostRunTasks(void);                /* main context: the tasks that can run */
void HostRunIntServers(int number);     /* the servers of an interrupt (5: vertical blank) */
extern int HostInterruptsOff;           /* Disable() nesting */
void HostPortPut(void *port, void *message);    /* PutMsg without the poll */
int HostMessageQueued(void *message);   /* the message waits in a port */
void HostMessageRemove(void *message);  /* takes it out of its port */
/* devices.c: the I/O requests and the devices */
void HostDevicesInit(void);
void HostDevicesPoll(uint64_t now);     /* completes what is due */
uint64_t HostDevicesNextDue(void);      /* when something is due (~0: nothing) */
void *HostReplyPortOf(void *message);   /* mn_ReplyPort, whatever the request type */
void HostInputEvent(int ie_class, int code, int qualifier, int x, int y);
void HostConsoleRawKey(int code, int qualifier);
/* phase 7: the characters of a raw key (none typed; out: 8 at least),
 * characters typed (the layout of the host); the joystick of
 * gameport.device (the game set a joystick type), its state now */
int HostConsoleConvert(int code, int qualifier, char *out);
void HostConsoleChars(const char *chars, int n);
int HostGameportJoystickOpen(void);
void HostGameportJoystick(int button, int x, int y);
/* events.c: the clock, the SDL events, POD_KEYS */
void HostEventsInit(void);
uint64_t HostMicros(void);              /* microseconds since the start */
uint32_t HostEpochSeconds(void);        /* the system time at the start */
void HostPoll(void);                    /* also declared in pod_amiga.h for src/ */
void HostInputPoll(void);               /* the game looks at the input (InputPollNop) */
void HostSleep(void);                   /* main context: until the next thing due */
void HostNoteInputWait(void);           /* the game waits for input (POD_KEYS "wk") */

/* ---- host/display.c */
void HostDisplayInit(void);
void HostDisplayQuit(void);
/* redraws the SDL window from the bitmap of the screen in front (at every
 * vertical blank); POD_SCREENSHOT saves the last frame at the end */
void HostDisplayPresent(void);
/* phase 5: the frame on the screen now saved as NAME.bmp (POD_KEYS
 * "shot:NAME"), in the folder of POD_SHOTS or POD_SHOTDIR (else here) */
void HostDisplaySaveShot(const char *name);
/* microseconds since the frame last changed (POD_KEYS "ws") */
uint64_t HostDisplayStillMicros(void);
/* phase 7 (the window, the input): the pixel of the frame under a point
 * of the window and back (0: no window); the host pointer moved to a pixel
 * of the frame; the window resized, minimized (1) or shown again (0); full
 * screen on and off; a note after the title (NULL: none) */
void HostDisplayWindowToScreen(int wx, int wy, int *x, int *y);
int HostDisplayScreenToWindow(int x, int y, int *wx, int *wy);
void HostDisplayWarpPointer(int x, int y);
void HostDisplayResized(void);
void HostDisplayHidden(int hidden);
void HostDisplayToggleFullscreen(void);
void HostDisplaySetStatus(const char *text);
/* POD_TEST_DISPLAY=1 (host/display_test.c): draws with the functions of
 * the display and the blitter, checks the results; the exit code */
int HostDisplayTest(void);
/* POD_TEST_OBJECTS=1 (host/objects_test.c, phase 3): the objects of the
 * DATA hunk where the original has them, the device list; the exit code */
int HostObjectsTest(void);

/* ---- host/custom.c: the custom chips (beam position, DMACON, INTENA,
 * INTREQ kept by a thread of their own; the blitter) */
void HostCustomInit(void);
void HostCustomQuit(void);
/* does the blit started by writing BLTSIZE, if any (WaitBlit, ...) */
void HostBlitterRun(void);
/* phase 4 (host/audio.c): the audio DMA bits of DMACON, with the channels
 * the game switched off since the last call; a write of audio.device; the
 * filter bit of CIA A */
uint16_t HostCustomAudioDma(uint16_t *stopped);
void HostCustomSetAudioDma(uint16_t value);
int HostCustomFilterOn(void);

/* ---- host/audio.c (phase 4): Paula, the four audio channels, rendered in
 * the main context up to the present at every poll and at every audio.device
 * command, to SDL audio (POD_MUTE=1: none) and to POD_WAV=file.wav */
void HostAudioInit(void);
void HostAudioQuit(void);
void HostAudioUpdate(uint64_t now);     /* plays up to now (microseconds) */
uint64_t HostAudioNextDue(void);        /* when a write may end (~0: none) */
int HostAudioPeak(void);                /* the loudest output since the last call */
/* phase 7: the volume of the SDL output (POD_VOLUME, not POD_WAV): changed
 * by delta (percent), mute on and off; both give the volume, -1 if muted;
 * no sound while the window has not the focus (POD_FOCUS_MUTE); the
 * output paused (the window minimized) */
int HostAudioChangeVolume(int delta);
int HostAudioToggleMute(void);
void HostAudioFocusMute(int on);
void HostAudioPause(int paused);
/* audio.device (host/devices.c): the writes of each channel are played by
 * Paula one after the other; a write that ends (or is flushed) is given to
 * HostAudioDone */
void HostAudioWrite(void *request, int channel);
void HostAudioFlush(int mask);          /* every write of the channels: aborted */
void HostAudioFinish(int mask);         /* the write playing on each channel: done */
void HostAudioPerVol(int mask, int period, int volume);
void *HostAudioPlaying(int channel);    /* the write playing (CMD_READ), or NULL */
void HostAudioRemove(void *request);    /* ended otherwise (AbortIO, CloseDevice) */
void HostAudioDone(void *request, int error);   /* devices.c: reply it */
/* POD_TEST_SOUND=1 (host/sound_test.c): every sample of SOUNDS.GLB and every
 * song of POD.MX played as the game plays them; the exit code */
int HostSoundTest(void);

/* ---- host/runtime.c */
int HostRunGame(int argc, char **argv);
extern int HostDataBad;                 /* objects HostDataCheck did not find in place */
void HostDataProblem(const char *name);
void HostDataPlace(const char *name, const void *alias, const void *place);

/* ---- hostdata.c (generated by tools/gen_hostdata.py) */
int HostDataCheck(void);

#endif
