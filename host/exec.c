/* exec.c - exec.library, the functions of amiga.lib and the devices on the
 * host (docs/PORTING.md).
 *
 * Phase 1: enough for the start-up of the game.  The library bases are
 * blocks of zeros with the fields the game reads (the version of exec,
 * the PAL flags of graphics, the root node of dos); FindTask gives a
 * Process started from the CLI; the message ports never receive a
 * message (GetMsg returns NULL), Wait returns at once with the signals
 * asked for, the I/O requests are done as soon as they are sent; the
 * tasks are not started; Cause calls the interrupt at once.  Phase 2
 * gives the devices (timer, input, console, gameport, audio) and the
 * music task their work on SDL.
 */
#include <stdio.h>
#include <string.h>
#include "host.h"
#include "sound_driver_init.h"

#define BASE_SIZE     0x400
#define PROCESS_SIZE  0x200
#define REQUEST_SIZE  0x100             /* any IORequest of the game fits */

void *HostProcess;

static uint8_t *exec_base, *dos_base, *gfx_base, *intuition_base, *other_base;

/* the CLI of the process (pr_CLI) and the name the program was run as */
static struct PodCommandLineInterface *cli;

void HostExecInit(void)
{
    struct SndExecBase *exec;
    struct SndGfxBase *gfx;
    struct PodDosLibrary *dos;
    struct PodRootNode *root;
    struct PodDosInfo *info;
    struct PodStartupProcess *process;
    struct PodBString *name;

    exec_base = HostAlloc(BASE_SIZE);
    exec = (struct SndExecBase *)exec_base;
    exec->version = 34;                 /* Kickstart 1.3 */
    exec->vblank_frequency = 50;        /* PAL */
    exec->power_frequency = 50;
    exec->eclock_frequency = 709379;    /* PAL (read by SndInit even on 1.3, sic) */
    gfx_base = HostAlloc(BASE_SIZE);
    gfx = (struct SndGfxBase *)gfx_base;
    gfx->display_flags = 4;             /* PAL */
    dos_base = HostAlloc(BASE_SIZE);
    dos = (struct PodDosLibrary *)dos_base;
    root = HostAlloc(sizeof(*root));
    info = HostAlloc(sizeof(*info));
    root->info = HostBptr(info);        /* no devices in the list (phase 3) */
    dos->root = root;
    intuition_base = HostAlloc(BASE_SIZE);
    other_base = HostAlloc(BASE_SIZE);
    SysBase = exec_base;

    process = HostAlloc(PROCESS_SIZE);
    cli = HostAlloc(sizeof(*cli));
    name = HostAlloc(8);
    name->length = 3;
    memcpy(name->text, "pod", 3);
    cli->command_name = HostBptr(name);
    process->cli = HostBptr(cli);
    HostProcess = process;
}

void *OpenLibrary(char *libName, int32_t version)
{
    void *base = other_base;

    if (strcmp(libName, "dos.library") == 0)
        base = dos_base;
    else if (strcmp(libName, "graphics.library") == 0)
        base = gfx_base;
    else if (strcmp(libName, "intuition.library") == 0)
        base = intuition_base;
    else if (strcmp(libName, "exec.library") == 0)
        base = exec_base;
    HOST_TRACE("OpenLibrary(\"%s\", %ld) = %p", libName, (long)version, base);
    return base;
}

void *OldOpenLibrary(char *libName)
{
    return OpenLibrary(libName, 0);
}

void CloseLibrary(void *library)
{
    HOST_TRACE("CloseLibrary(%p)", library);
}

void *FindTask(char *name)
{
    HOST_TRACE("FindTask(%s) = %p", name != NULL ? name : "NULL", HostProcess);
    return name == NULL ? HostProcess : NULL;
}

int32_t SetTaskPri(void *task, int32_t priority)
{
    HOST_TRACE("SetTaskPri(%p, %ld)", task, (long)priority);
    return 0;
}

/* phase 2: the music task (InitMusicTimer) */
int32_t AddTask(void *task, void *initPC, void *finalPC)
{
    HOST_TRACE("AddTask(%p, %p, %p): not started", task, initPC, finalPC);
    return 0;
}

void RemTask(void *task)
{
    HOST_TRACE("RemTask(%p)", task);
}

void Forbid(void) { }
void Permit(void) { }
void Disable(void) { }
void Enable(void) { }

int32_t Alert(int32_t alertNum, void *parameters)
{
    HostFatal("Alert($%08lx)", (unsigned long)alertNum);
    (void)parameters;
    return 0;
}

/* ---- signals */

int32_t AllocSignal(int32_t signalNum)
{
    HOST_TRACE("AllocSignal(%ld)", (long)signalNum);
    return signalNum >= 0 ? signalNum : 16;
}

void FreeSignal(int32_t signalNum)
{
    HOST_TRACE("FreeSignal(%ld)", (long)signalNum);
}

int32_t SetSignal(uint32_t newSignals, uint32_t signalSet)
{
    HOST_TRACE("SetSignal($%lx, $%lx)", (unsigned long)newSignals, (unsigned long)signalSet);
    return 0;
}

int32_t Wait(uint32_t signalSet)
{
    HOST_TRACE("Wait($%lx): returns at once", (unsigned long)signalSet);
    return (int32_t)signalSet;
}

int32_t Signal(void *task, uint32_t signalSet)
{
    HOST_TRACE("Signal(%p, $%lx)", task, (unsigned long)signalSet);
    return 0;
}

/* ---- message ports */

void *GetMsg(void *port)
{
    (void)port;
    return NULL;
}

void PutMsg(void *port, void *message)
{
    HOST_TRACE("PutMsg(%p, %p)", port, message);
}

void ReplyMsg(void *message)
{
    HOST_TRACE("ReplyMsg(%p)", message);
}

void *WaitPort(void *port)
{
    HOST_TRACE("WaitPort(%p): no message", port);
    return NULL;
}

void *CreatePort(char *name, int32_t pri)
{
    void *port = HostAlloc(0x40);

    HOST_TRACE("CreatePort(%s, %ld) = %p", name != NULL ? name : "NULL", (long)pri, port);
    return port;
}

void DeletePort(void *port)
{
    HOST_TRACE("DeletePort(%p)", port);
    HostFree(port);
}

void NewList(void *list)
{
    memset(list, 0, 14);
}

/* ---- devices and I/O requests */

void *CreateExtIO(void *port, int32_t size)
{
    struct PodIOStdReq *req = HostAlloc(size > REQUEST_SIZE ? (size_t)size : REQUEST_SIZE);

    req->reply_port = port;
    HOST_TRACE("CreateExtIO(%p, %ld) = %p", port, (long)size, (void *)req);
    return req;
}

void *CreateStdIO(void *port)
{
    return CreateExtIO(port, REQUEST_SIZE);
}

void DeleteExtIO(void *io)
{
    HOST_TRACE("DeleteExtIO(%p)", io);
    HostFree(io);
}

void DeleteStdIO(void *io)
{
    DeleteExtIO(io);
}

int32_t OpenDevice(char *devName, int32_t unit, void *ioRequest, int32_t flags)
{
    struct PodIOStdReq *req = ioRequest;

    req->device = other_base;
    req->error = 0;
    HOST_TRACE("OpenDevice(\"%s\", %ld, %p, %ld) = 0", devName, (long)unit, ioRequest,
               (long)flags);
    return 0;
}

void CloseDevice(void *ioRequest)
{
    HOST_TRACE("CloseDevice(%p)", ioRequest);
}

static void request_done(const char *how, void *ioRequest)
{
    struct PodIOStdReq *req = ioRequest;

    HOST_TRACE("%s(%p): command %u done", how, ioRequest, req != NULL ? req->command : 0);
    if (req != NULL)
        req->error = 0;
}

int32_t DoIO(void *ioRequest)
{
    request_done("DoIO", ioRequest);
    return 0;
}

void SendIO(void *ioRequest)
{
    request_done("SendIO", ioRequest);
}

int32_t WaitIO(void *ioRequest)
{
    HOST_TRACE("WaitIO(%p)", ioRequest);
    return 0;
}

int32_t CheckIO(void *ioRequest)
{
    return ADDR_TO_LONG(ioRequest);
}

void AbortIO(void *ioRequest)
{
    HOST_TRACE("AbortIO(%p)", ioRequest);
}

/* BeginIO through the device of the request (runtime_lib.c) and through
 * the device base the music driver keeps (sound_driver.c, sound_voices.c) */
void DevBeginIO(void *request)
{
    request_done("BeginIO", request);
}

void SndBeginIO(struct PodIOAudio *request)
{
    request_done("SndBeginIO", request);
}

/* ---- interrupts */

void AddIntServer(int32_t intNumber, void *interrupt)
{
    HOST_TRACE("AddIntServer(%ld, %p): not run (phase 2)", (long)intNumber, interrupt);
}

void RemIntServer(int32_t intNumber, void *interrupt)
{
    HOST_TRACE("RemIntServer(%ld, %p)", (long)intNumber, interrupt);
}

/* the software interrupt runs at once (the sound driver waits for it) */
void Cause(void *interrupt)
{
    struct PodInterrupt *is = interrupt;
    AnyFunction code = (AnyFunction)is->code;

    HOST_TRACE("Cause(%p)", interrupt);
    if (code != NULL)
        ((int32_t (*)(void))code)();
}

/* ---- icon.library (OpenToolWindow: never from the CLI) */

struct PodDiskObject *GetDiskObject(char *name)
{
    HOST_TRACE("GetDiskObject(\"%s\") = NULL", name);
    return NULL;
}

void FreeDiskObject(struct PodDiskObject *icon)
{
    (void)icon;
}

char *FindToolType(char **tool_types, char *type_name)
{
    (void)tool_types;
    (void)type_name;
    return NULL;
}
