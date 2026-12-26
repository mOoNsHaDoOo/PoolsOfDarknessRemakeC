/* p2c_test.c - tests of the time and input of the host layer (phase 2,
 * docs/PORTING.md): host/exec.c, host/devices.c and host/events.c without
 * the game (with host/audio.c and host/custom.c for audio.device, phase 4).  Run by tools/host_test_p2c.sh:
 *
 *   p2c_test <name>       (POD_KEYS set by the script for some tests)
 *
 * Prints "ok <name>" or "FAIL <name>: why" and exits 0 or 1.
 */
#include <SDL.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "pod_amiga.h"
#include "pod_custom.h"

#define CD_ASKKEYMAP  9
#define CD_SETKEYMAP  10

void SndBeginIO(struct PodIOAudio *request);    /* host/devices.c */

/* ---- what the rest of the program would give */

int HostTraceOn;
const char *HostDataDir = ".";
void *SysBase;
static jmp_buf exit_jump;
static int exit_called = -1;

void HostTrace(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fputs("pod: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

void HostFatal(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fputs("fatal: ", stdout);
    vprintf(fmt, ap);
    fputc('\n', stdout);
    va_end(ap);
    exit(2);
}

void HostExitGame(int code)
{
    exit_called = code;
    longjmp(exit_jump, 1);
}

void HostDisplayPresent(void)
{
}

void HostDisplaySaveShot(const char *name)
{
    (void)name;
}

uint64_t HostDisplayStillMicros(void)
{
    return 0;
}

int32_t HostBptr(void *object)
{
    return ADDR_TO_LONG(object) >> 2;
}

void HostDosListInit(void *dos_info)    /* host/dos.c (phase 3) */
{
}

/* ---- helpers */

static const char *test_name;

static void fail(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    printf("FAIL %s: ", test_name);
    vprintf(fmt, ap);
    putchar('\n');
    va_end(ap);
    exit(1);
}

static struct TimeRequest *open_timer(void)
{
    struct TimeRequest *tr = AllocMem(sizeof(*tr), MEMF_PUBLIC_CHIP_CLEAR);

    tr->reply_port = CreatePort(NULL, 0);
    if (OpenDevice("timer.device", 0, tr, 0) != 0)
        fail("timer.device");
    return tr;
}

static uint64_t sys_micros(struct TimeRequest *tr)
{
    tr->command = TR_GETSYSTIME;
    DoIO(tr);
    return (uint64_t)tr->seconds * 1000000 + tr->micros;
}

static void delay(struct TimeRequest *tr, uint32_t micros)
{
    tr->command = TR_ADDREQUEST;
    tr->seconds = micros / 1000000;
    tr->micros = micros % 1000000;
    DoIO(tr);
}

/* busy wait reading the time, as the game does */
static void busy_wait(struct TimeRequest *tr, uint32_t micros)
{
    uint64_t end = sys_micros(tr) + micros;

    while (sys_micros(tr) < end)
        ;
}

/* ---- the tests */

static void test_timer(void)
{
    struct TimeRequest *tr = open_timer();
    uint64_t t0, t1;

    t0 = sys_micros(tr);
    delay(tr, 100000);
    t1 = sys_micros(tr);
    if (t1 - t0 < 100000 || t1 - t0 > 140000)
        fail("a delay of 100 ms took %lu us", (unsigned long)(t1 - t0));
    if (GetMsg(tr->reply_port) != NULL)
        fail("DoIO left the reply in the port");
    tr->command = TR_ADDREQUEST;
    tr->seconds = 0;
    tr->micros = 30000;
    SendIO(tr);
    if (CheckIO(tr) != 0)
        fail("CheckIO: done at once");
    WaitPort(tr->reply_port);
    if (GetMsg(tr->reply_port) != tr)
        fail("the request is not replied to its port");
    if (sys_micros(tr) - t1 < 30000)
        fail("SendIO: replied too early");
}

static int vblanks;

static int32_t count_vblank(void *data)
{
    (void)data;
    vblanks++;
    return 0;
}

static void test_vblank(void)
{
    struct TimeRequest *tr = open_timer();
    struct PodInterrupt is;

    memset(&is, 0, sizeof(is));
    is.code = (void *)count_vblank;
    AddIntServer(5, &is);
    busy_wait(tr, 500000);
    RemIntServer(5, &is);
    if (vblanks < 23 || vblanks > 27)
        fail("%d vertical blanks in 500 ms", vblanks);
    vblanks = 0;
    busy_wait(tr, 100000);
    if (vblanks != 0)
        fail("the server runs after RemIntServer");
}

/* a task like the music task (InitMusicTimer) */
static volatile int task_run_flag, task_alive, task_ticks;
static struct TaskData *the_task;

static void music_like_task(void)
{
    struct TimeRequest *tr = open_timer();

    while (task_run_flag) {
        delay(tr, 10000);
        task_ticks++;
    }
    task_alive = 0;
    SetTaskPri(the_task, -1);
    for (;;)
        ;
}

static void test_task(void)
{
    struct TimeRequest *tr = open_timer();

    the_task = AllocMem(sizeof(*the_task), MEMF_PUBLIC_CHIP_CLEAR);
    the_task->node_pri = 1;
    task_run_flag = 1;
    task_alive = 1;
    AddTask(the_task, (void *)music_like_task, NULL);
    if (FindTask(NULL) != HostProcess)
        fail("FindTask after AddTask");
    busy_wait(tr, 300000);
    if (task_ticks < 24 || task_ticks > 31)
        fail("%d ticks of 10 ms in 300 ms", task_ticks);
    task_run_flag = 0;
    while (task_alive)
        HostPoll();
    RemTask(the_task);
    task_ticks = 0;
    busy_wait(tr, 50000);
    if (task_ticks != 0)
        fail("the task runs after it ended");
}

/* a task that waits for a signal of the main context */
static volatile int signal_seen;

static void signal_task(void)
{
    int32_t got = Wait(1u << 20);

    signal_seen = got;
    RemTask(NULL);
}

static void test_signals(void)
{
    struct TimeRequest *tr = open_timer();
    struct SndMsgPort *port = CreatePort(NULL, 0);
    struct TaskData *task = AllocMem(sizeof(*task), MEMF_PUBLIC_CHIP_CLEAR);
    uint8_t message[64];

    PutMsg(port, message);
    if (Wait(1u << port->sig_bit) != (int32_t)(1u << port->sig_bit))
        fail("PutMsg does not signal the port's task");
    if (port->msg_list.head != (void *)message)
        fail("the head of the port's list");
    if (GetMsg(port) != message || GetMsg(port) != NULL)
        fail("GetMsg");
    if (port->msg_list.head != (void *)&port->msg_list.tail)
        fail("the port's list is not empty");
    AddTask(task, (void *)signal_task, NULL);
    busy_wait(tr, 20000);
    if (signal_seen)
        fail("the task did not wait");
    Signal(task, 1u << 20);
    busy_wait(tr, 1000);
    if (signal_seen != (1 << 20))
        fail("the task did not get the signal (%d)", signal_seen);
}

/* the keys of POD_KEYS through console.device, with the keypad of the game */
static void test_console(void)
{
    static const uint8_t want[] = {
        'a', 'B', 'H', 'i', '\r', 0x9b, 'A', 0x9b, '0', '~', 0xb5, 0x9b, ' ', 'A', 0x1b, 0x03,
    };
    static const int8_t keypad[10] = { 0x0f, 0x1d, 0x1e, 0x1f, 0x2d, 0x2e, 0x2f, 0x3d, 0x3e, 0x3f };
    struct PodIOStdReq *req = CreateStdIO(CreatePort(NULL, 0));
    struct TimeRequest *tr = open_timer();
    struct PodKeyMap keymap;
    struct PodKeyMapEntry *map;
    uint8_t got[32], c;
    int n = 0, i;
    uint64_t end;

    if (OpenDevice("console.device", 0, req, 0) != 0)
        fail("console.device");
    req->command = CD_ASKKEYMAP;
    req->data = &keymap;
    req->io_length = sizeof(keymap);
    DoIO(req);
    if (keymap.lo_map == NULL || keymap.lo_map[0x20].chars[3] != 'a')
        fail("CD_ASKKEYMAP");
    map = AllocMem(0x100, MEMF_PUBLIC_CHIP_CLEAR);
    memcpy(map, keymap.lo_map, 0x100);
    for (i = 0; i <= 9; i++)
        map[keypad[i]].chars[3] = map[keypad[i]].chars[2] = (uint8_t)(0xb0 + i);
    keymap.lo_map = map;
    req->command = CD_SETKEYMAP;
    DoIO(req);
    req->command = CMD_READ;
    req->data = &c;
    req->io_length = 1;
    SendIO(req);
    end = sys_micros(tr) + 4000000;
    while (n < (int)sizeof(want) && sys_micros(tr) < end) {
        if (GetMsg(req->reply_port) != NULL) {
            got[n++] = c;
            SendIO(req);
        } else {
            Wait(1u << ((struct SndMsgPort *)req->reply_port)->sig_bit);
        }
    }
    if (n != (int)sizeof(want) || memcmp(got, want, sizeof(want)) != 0) {
        printf("got:");
        for (i = 0; i < n; i++)
            printf(" %02x", got[i]);
        putchar('\n');
        fail("%d characters, not those expected", n);
    }
    AbortIO(req);
    CloseDevice(req);
}

/* the mouse of POD_KEYS through the input handler */
static int events[16][4], event_count;

static int32_t handler(struct PodInputEvent *ev, void *data)
{
    (void)data;
    for (; ev != NULL; ev = ev->next)
        if (event_count < 16) {
            events[event_count][0] = ev->class;
            events[event_count][1] = ev->code;
            events[event_count][2] = ev->x;
            events[event_count][3] = ev->y;
            event_count++;
        }
    return ADDR_TO_LONG(ev);
}

static void test_input(void)
{
    static const int want[][4] = {
        { 2, 0xff, 100, 50 }, { 2, 0x68, 100, 50 }, { 2, 0xe8, 100, 50 },
        { 1, 0x45, 0, 0 }, { 1, 0xc5, 0, 0 }, { 2, 0x69, 100, 50 },
    };
    struct PodIOStdReq *req = CreateStdIO(CreatePort(NULL, 0));
    struct TimeRequest *tr = open_timer();
    struct PodInterrupt is;
    int i;

    memset(&is, 0, sizeof(is));
    is.code = (void *)handler;
    is.pri = 49;
    OpenDevice("input.device", 0, req, 0);
    req->command = 9;                   /* IND_ADDHANDLER */
    req->data = &is;
    DoIO(req);
    busy_wait(tr, 1000000);
    if (event_count != 6 || memcmp(events, want, sizeof(want)) != 0) {
        for (i = 0; i < event_count; i++)
            printf("event %d: class %d code %02x %d,%d\n", i, events[i][0], events[i][1],
                   events[i][2], events[i][3]);
        fail("%d events, not those expected", event_count);
    }
}

static void test_audio(void)
{
    struct PodIOAudio *open = AllocMem(sizeof(*open), MEMF_PUBLIC_CHIP_CLEAR);
    struct PodIOAudio *w1 = AllocMem(sizeof(*w1), MEMF_PUBLIC_CHIP_CLEAR);
    struct PodIOAudio *w2 = AllocMem(sizeof(*w2), MEMF_PUBLIC_CHIP_CLEAR);
    struct PodIOAudio *flush = AllocMem(sizeof(*flush), MEMF_PUBLIC_CHIP_CLEAR);
    struct PodIOAudio *read = AllocMem(sizeof(*read), MEMF_PUBLIC_CHIP_CLEAR);
    struct PodIOAudio *pervol = AllocMem(sizeof(*pervol), MEMF_PUBLIC_CHIP_CLEAR);
    uint8_t *wave = AllocMem(3548, MEMF_PUBLIC_CHIP_CLEAR);
    struct TimeRequest *tr = open_timer();
    uint8_t map[1] = { 0x0f };
    void *port = CreatePort(NULL, 0);
    uint64_t t0;
    int i;

    HostAudioInit();                    /* (the script sets POD_MUTE) */
    for (i = 0; i < 3548; i++)
        wave[i] = (uint8_t)(i & 32 ? 0x40 : 0xc0);    /* a square wave of 64 bytes */
    open->reply_port = port;
    open->data = map;
    open->data_length = 1;
    if (OpenDevice("audio.device", 0, open, 0) != 0 || open->alloc_key == 0
        || open->unit != 0x0f || open->device == NULL)
        fail("OpenDevice with allocation");
    /* 1775 bytes (887 words) at period 200: 100 ms a cycle, two cycles
     * (Paula plays no period below 124) */
    memcpy(w1, open, sizeof(*w1));
    w1->command = CMD_WRITE;
    w1->unit = 1;
    w1->data = wave;
    w1->data_length = 1775;
    w1->period = 200;
    w1->volume = 64;
    w1->cycles = 2;
    memcpy(w2, w1, sizeof(*w2));
    w2->cycles = 0;                     /* for ever, after w1 */
    memcpy(flush, open, sizeof(*flush));
    flush->command = 8;                 /* CMD_FLUSH */
    flush->unit = 1;
    flush->flags = IOF_QUICK;
    memcpy(read, flush, sizeof(*read));
    read->command = CMD_READ;
    memcpy(pervol, flush, sizeof(*pervol));
    pervol->command = 12;               /* ADCMD_PERVOL */
    pervol->period = 300;
    pervol->volume = 20;
    t0 = sys_micros(tr);
    w1->flags = IOF_QUICK | ADIOF_PERVOL;
    SndBeginIO(w1);
    SndBeginIO(w2);
    if (w1->flags & IOF_QUICK)
        fail("a write completed at once");
    SndBeginIO(read);
    if (read->data != (void *)w1)
        fail("CMD_READ does not give the write playing");
    WaitIO(w1);
    if (sys_micros(tr) - t0 < 195000 || sys_micros(tr) - t0 > 240000)
        fail("two cycles of 100 ms took %lu us", (unsigned long)(sys_micros(tr) - t0));
    SndBeginIO(read);
    if (read->data != (void *)w2)
        fail("CMD_READ does not give the next write");
    SndBeginIO(pervol);
    if (CUSTOM->aud[0].per != 300 || CUSTOM->aud[0].vol != 20)
        fail("ADCMD_PERVOL: period %u volume %u", CUSTOM->aud[0].per, CUSTOM->aud[0].vol);
    busy_wait(tr, 20000);               /* (the filters follow the new volume) */
    HostAudioPeak();
    busy_wait(tr, 300000);
    if (CheckIO(w2) != 0)
        fail("a write of cycles 0 ended");
    /* the square wave of +-64 at volume 20, filtered: about 64 * 20 * 2 */
    i = HostAudioPeak();
    if (i < 2000 || i > 3500)
        fail("the output peak is %d", i);
    SndBeginIO(flush);
    if (!(flush->flags & IOF_QUICK))
        fail("the flush was not quick");
    if (GetMsg(port) != w2 || w2->error != -2)
        fail("the flush did not end the write");
    SndBeginIO(read);
    if (read->data != NULL)
        fail("CMD_READ after the flush");
    CloseDevice(open);
}

static void test_quit(void)
{
    struct TimeRequest *tr = open_timer();

    if (setjmp(exit_jump) == 0) {
        busy_wait(tr, 1000000);
        fail("no exit");
    }
    if (exit_called != 0)
        fail("exit code %d", exit_called);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        { "timer", test_timer }, { "vblank", test_vblank }, { "task", test_task },
        { "signals", test_signals }, { "console", test_console }, { "input", test_input },
        { "audio", test_audio }, { "quit", test_quit },
    };
    size_t i;

    if (argc != 2)
        return 2;
    test_name = argv[1];
    HostTraceOn = getenv("POD_TRACE") != NULL;
    HostMemoryInit();
    if (SDL_Init(0) != 0)
        fail("SDL: %s", SDL_GetError());
    HostExecInit();
    for (i = 0; i < sizeof(tests) / sizeof(tests[0]); i++)
        if (strcmp(test_name, tests[i].name) == 0) {
            tests[i].run();
            printf("ok %s\n", test_name);
            return 0;
        }
    fail("no such test");
    return 1;
}
