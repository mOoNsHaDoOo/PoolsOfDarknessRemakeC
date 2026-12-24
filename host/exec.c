/* exec.c - exec.library and the functions of amiga.lib on the host
 * (docs/PORTING.md): libraries, tasks, signals, message ports and
 * interrupts.  The I/O requests and the devices are in host/devices.c,
 * the clock and the SDL events in host/events.c.
 *
 * The library bases are blocks of zeros with the fields the game reads
 * (the version of exec, the PAL flags of graphics, the root node of dos);
 * FindTask gives a Process started from the CLI.
 *
 * One thread only.  The game runs in the "main" context (its own stack,
 * host/runtime.c).  A task (AddTask: the music task) is a coroutine with a
 * stack of its own: it runs at once when it is added, then whenever the
 * main context polls (HostPoll, host/events.c) and what it waits for has
 * come, until it blocks again (Wait, WaitIO, DoIO of a timer request).
 * The game's code is never entered by two contexts at once.
 *
 * Message ports have the layout of exec's MsgPort (struct SndMsgPort: the
 * music driver builds its ports itself).  The messages of a port are kept
 * in a list of the host, because the node of a request has a different
 * layout on the host for each request structure; the head of the port's
 * list is kept up to date (the first message, or empty), and when the game
 * empties the list itself (SndStart) the host list is emptied too.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "host.h"
#include "sound_driver_init.h"

#define BASE_SIZE     0x400
#define PROCESS_SIZE  0x200

#define TASK_STACK    (256L * 1024)     /* the host needs more than MUSIC_STACK_SIZE */
#define MAX_TASKS     4
#define MAX_PORTS     32
#define MAX_SERVERS   8

#define NT_MSGPORT    4
#define PA_SIGNAL     0
#define PA_SOFTINT    1
#define PF_ACTION     3
#define FIRST_USER_SIGNAL  16
#define INTB_VERTB    5

void *HostProcess;

static uint8_t *exec_base, *dos_base, *gfx_base, *intuition_base, *other_base;

/* the CLI of the process (pr_CLI) and the name the program was run as */
static struct PodCommandLineInterface *cli;

/* ---- tasks */

enum task_state { TASK_FREE, TASK_READY, TASK_BLOCKED, TASK_PARKED, TASK_DONE };

struct HostTask {
    enum task_state state;
    void *task;                         /* the game's struct Task */
    void (*entry)(void);
    void (*final)(void);
    int32_t pri;
    ucontext_t context;
    uint8_t *stack;
    uint32_t sigs, sig_alloc;
    int (*ready)(void *);               /* TASK_BLOCKED: until ready(arg) */
    void *ready_arg;
};

static struct HostTask tasks[MAX_TASKS];
static struct HostTask *current;        /* NULL: the main context (the process) */
static ucontext_t scheduler_context;    /* where a task goes back when it blocks */
static uint32_t process_sigs;
static uint32_t process_sig_alloc = (1u << FIRST_USER_SIGNAL) - 1;
static int forbid_count;
int HostInterruptsOff;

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
    root->info = HostBptr(info);
    HostDosListInit(info);              /* host/dos.c (phase 3) */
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

    HostDevicesInit();
    HostEventsInit();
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

static struct HostTask *task_of(void *task)
{
    int i;

    for (i = 0; i < MAX_TASKS; i++)
        if (tasks[i].state != TASK_FREE && tasks[i].task == task)
            return &tasks[i];
    return NULL;
}

int HostInTask(void)
{
    return current != NULL;
}

void *FindTask(char *name)
{
    void *task = current != NULL ? current->task : HostProcess;

    HOST_TRACE("FindTask(%s) = %p", name != NULL ? name : "NULL", name == NULL ? task : NULL);
    return name == NULL ? task : NULL;
}

/* gives the CPU back to the main context (from a task) */
static void task_switch_out(void)
{
    struct HostTask *t = current;

    if (swapcontext(&t->context, &scheduler_context) != 0)
        HostFatal("cannot leave a task");
}

/* runs a task until it blocks (main context) */
static void task_run(struct HostTask *t)
{
    current = t;
    t->state = TASK_READY;
    if (swapcontext(&scheduler_context, &t->context) != 0)
        HostFatal("cannot enter a task");
    current = NULL;
}

static struct HostTask *starting_task;

static void task_entry(void)
{
    struct HostTask *t = starting_task;

    t->entry();
    if (t->final != NULL)
        t->final();
    HOST_TRACE("task %p ended", t->task);
    t->state = TASK_DONE;
    setcontext(&scheduler_context);
}

/* main context: the tasks that are ready, until each one blocks */
void HostRunTasks(void)
{
    int i, rounds;
    int ran = 1;
    struct HostTask *t;

    if (current != NULL || forbid_count > 0)
        return;
    for (rounds = 0; ran && rounds < 4; rounds++) {
        ran = 0;
        for (i = 0; i < MAX_TASKS; i++) {
            t = &tasks[i];
            if (t->state == TASK_READY
                || (t->state == TASK_BLOCKED && t->ready(t->ready_arg))) {
                task_run(t);
                ran = 1;
            }
        }
    }
}

/* blocks the current context until ready(arg): a task gives the CPU to
 * the main context; the main context lets time pass */
void HostBlock(int (*ready)(void *), void *arg)
{
    if (ready(arg))
        return;
    if (current != NULL) {
        current->ready = ready;
        current->ready_arg = arg;
        current->state = TASK_BLOCKED;
        task_switch_out();
        return;
    }
    for (;;) {
        HostPoll();
        if (ready(arg))
            return;
        HostSleep();
    }
}

/*
 * AddTask: the task starts at once (the music task has priority 1, more
 * than the game) and runs until it blocks.
 */
int32_t AddTask(void *task, void *initPC, void *finalPC)
{
    struct TaskData *data = task;
    struct HostTask *t = NULL;
    int i;

    for (i = 0; i < MAX_TASKS; i++)
        if (tasks[i].state == TASK_FREE || tasks[i].state == TASK_DONE) {
            t = &tasks[i];
            break;
        }
    if (t == NULL)
        HostFatal("AddTask: too many tasks");
    if (t->stack == NULL)
        t->stack = HostAlloc(TASK_STACK);
    t->task = task;
    t->entry = (void (*)(void))(AnyFunction)initPC;
    t->final = (void (*)(void))(AnyFunction)finalPC;
    t->pri = data->node_pri;
    t->sigs = 0;
    t->sig_alloc = (1u << FIRST_USER_SIGNAL) - 1;
    if (t->stack == NULL || getcontext(&t->context) != 0)
        HostFatal("AddTask: no stack");
    t->context.uc_stack.ss_sp = t->stack;
    t->context.uc_stack.ss_size = TASK_STACK;
    t->context.uc_link = NULL;
    makecontext(&t->context, task_entry, 0);
    starting_task = t;
    t->state = TASK_READY;
    HOST_TRACE("AddTask(%p, %p, %p): started", task, initPC, finalPC);
    if (current == NULL)
        task_run(t);
    return ADDR_TO_LONG(task);
}

void RemTask(void *task)
{
    struct HostTask *t = task != NULL ? task_of(task) : current;

    HOST_TRACE("RemTask(%p)", task);
    if (t == NULL)
        return;
    t->state = TASK_DONE;
    if (t == current)
        task_switch_out();              /* never comes back */
}

/* a task that lowers itself below the game (the music task when it has
 * finished, before it spins until RemTask) is not run again */
int32_t SetTaskPri(void *task, int32_t priority)
{
    struct HostTask *t = task_of(task);
    int32_t old = 0;

    HOST_TRACE("SetTaskPri(%p, %ld)", task, (long)priority);
    if (t == NULL)
        return 0;
    old = t->pri;
    t->pri = priority;
    if (priority < 0 && t == current) {
        t->state = TASK_PARKED;
        task_switch_out();
    } else if (priority >= 0 && t->state == TASK_PARKED) {
        t->state = TASK_READY;
    }
    return old;
}

void Forbid(void) { forbid_count++; }
void Permit(void) { if (forbid_count > 0) forbid_count--; }
void Disable(void) { HostInterruptsOff++; }
void Enable(void) { if (HostInterruptsOff > 0) HostInterruptsOff--; }

int32_t Alert(int32_t alertNum, void *parameters)
{
    HostFatal("Alert($%08lx)", (unsigned long)alertNum);
    (void)parameters;
    return 0;
}

/* ---- signals */

static uint32_t *my_sigs(void)
{
    return current != NULL ? &current->sigs : &process_sigs;
}

static uint32_t *my_sig_alloc(void)
{
    return current != NULL ? &current->sig_alloc : &process_sig_alloc;
}

int32_t AllocSignal(int32_t signalNum)
{
    uint32_t *alloc = my_sig_alloc();
    int32_t n = signalNum;

    if (n < 0) {
        for (n = 31; n >= FIRST_USER_SIGNAL; n--)
            if (!(*alloc & (1u << n)))
                break;
        if (n < FIRST_USER_SIGNAL)
            n = -1;
    } else if (n > 31 || (*alloc & (1u << n))) {
        n = -1;
    }
    if (n >= 0) {
        *alloc |= 1u << n;
        *my_sigs() &= ~(1u << n);
    }
    HOST_TRACE("AllocSignal(%ld) = %ld", (long)signalNum, (long)n);
    return n;
}

void FreeSignal(int32_t signalNum)
{
    HOST_TRACE("FreeSignal(%ld)", (long)signalNum);
    if (signalNum >= FIRST_USER_SIGNAL && signalNum <= 31)
        *my_sig_alloc() &= ~(1u << signalNum);
}

int32_t SetSignal(uint32_t newSignals, uint32_t signalSet)
{
    uint32_t *sigs = my_sigs();
    uint32_t old;

    HostPoll();
    old = *sigs;
    *sigs = (old & ~signalSet) | (newSignals & signalSet);
    return (int32_t)old;
}

struct wait_arg {
    uint32_t *sigs;
    uint32_t mask;
};

static int signals_came(void *arg)
{
    struct wait_arg *w = arg;

    return (*w->sigs & w->mask) != 0;
}

int32_t Wait(uint32_t signalSet)
{
    struct wait_arg w;
    uint32_t got;

    w.sigs = my_sigs();
    w.mask = signalSet;
    if (signalSet == 0)
        return 0;                       /* (exec would wait for ever) */
    if (!signals_came(&w)) {
        if (current == NULL)
            HostNoteInputWait();
        HOST_TRACE("Wait($%lx)", (unsigned long)signalSet);
        HostBlock(signals_came, &w);
    }
    got = *w.sigs & signalSet;
    *w.sigs &= ~got;
    return (int32_t)got;
}

int32_t Signal(void *task, uint32_t signalSet)
{
    struct HostTask *t;

    if (task == HostProcess) {
        process_sigs |= signalSet;
    } else if ((t = task_of(task)) != NULL) {
        t->sigs |= signalSet;
    } else {
        HOST_TRACE("Signal(%p, $%lx): no such task", task, (unsigned long)signalSet);
    }
    return 0;
}

/* ---- message ports */

struct HostPort {
    struct SndMsgPort *port;
    void **messages;
    int count, room;
};

static struct HostPort ports[MAX_PORTS];

static void port_sync(struct HostPort *p)
{
    struct SndMsgList *list = &p->port->msg_list;

    list->tail = NULL;
    if (p->count > 0) {
        list->head = p->messages[0];
        list->tail_pred = p->messages[p->count - 1];
    } else {
        list->head = &list->tail;
        list->tail_pred = list;
    }
}

static struct HostPort *port_of(void *port, int create)
{
    struct HostPort *p, *free_slot = NULL;
    int i;

    for (i = 0; i < MAX_PORTS; i++) {
        p = &ports[i];
        if (p->port == port) {
            /* the game emptied the list itself */
            if (p->count > 0 && p->port->msg_list.head == (void *)&p->port->msg_list.tail)
                p->count = 0;
            return p;
        }
        if (p->port == NULL && free_slot == NULL)
            free_slot = p;
    }
    if (!create)
        return NULL;
    if (free_slot == NULL)
        HostFatal("too many message ports");
    free_slot->port = port;
    free_slot->count = 0;
    return free_slot;
}

static void port_forget(void *port)
{
    struct HostPort *p = port_of(port, 0);

    if (p != NULL) {
        free(p->messages);
        memset(p, 0, sizeof(*p));
    }
}

/* PutMsg without the poll: the devices reply with it */
void HostPortPut(void *port, void *message)
{
    struct HostPort *p;
    struct SndMsgPort *mp = port;

    if (port == NULL)
        return;
    p = port_of(port, 1);
    if (p->count == p->room) {
        p->room = p->room != 0 ? 2 * p->room : 16;
        p->messages = realloc(p->messages, (size_t)p->room * sizeof(void *));
        if (p->messages == NULL)
            HostFatal("no memory for a message port");
    }
    p->messages[p->count++] = message;
    port_sync(p);
    switch (mp->flags & PF_ACTION) {
    case PA_SIGNAL:
        if (mp->sig_task != NULL)
            Signal(mp->sig_task, 1u << mp->sig_bit);
        break;
    case PA_SOFTINT:
        if (mp->sig_task != NULL)
            Cause(mp->sig_task);
        break;
    default:                            /* PA_IGNORE */
        break;
    }
}

int HostMessageQueued(void *message)
{
    int i, j;

    for (i = 0; i < MAX_PORTS; i++)
        if (ports[i].port != NULL)
            for (j = 0; j < ports[i].count; j++)
                if (ports[i].messages[j] == message)
                    return 1;
    return 0;
}

void HostMessageRemove(void *message)
{
    struct HostPort *p;
    int i, j;

    for (i = 0; i < MAX_PORTS; i++) {
        p = &ports[i];
        if (p->port == NULL)
            continue;
        for (j = 0; j < p->count; j++)
            if (p->messages[j] == message) {
                memmove(&p->messages[j], &p->messages[j + 1],
                        (size_t)(p->count - j - 1) * sizeof(void *));
                p->count--;
                port_sync(p);
                return;
            }
    }
}

void *GetMsg(void *port)
{
    struct HostPort *p;
    void *message;

    HostPoll();
    p = port_of(port, 0);
    if (p == NULL || p->count == 0)
        return NULL;
    message = p->messages[0];
    memmove(&p->messages[0], &p->messages[1], (size_t)(p->count - 1) * sizeof(void *));
    p->count--;
    port_sync(p);
    return message;
}

void PutMsg(void *port, void *message)
{
    HOST_TRACE("PutMsg(%p, %p)", port, message);
    HostPortPut(port, message);
}

void ReplyMsg(void *message)
{
    void *port = HostReplyPortOf(message);

    if (port == NULL)
        HOST_TRACE("ReplyMsg(%p): no reply port", message);
    HostPortPut(port, message);
}

static int port_has_message(void *port)
{
    struct HostPort *p = port_of(port, 0);

    return p != NULL && p->count > 0;
}

void *WaitPort(void *port)
{
    struct HostPort *p;

    if (!port_has_message(port)) {
        if (current == NULL)
            HostNoteInputWait();
        HOST_TRACE("WaitPort(%p)", port);
        HostBlock(port_has_message, port);
    }
    p = port_of(port, 0);
    return p->messages[0];
}

void *CreatePort(char *name, int32_t pri)
{
    struct SndMsgPort *port;
    int32_t bit = AllocSignal(-1);

    if (bit < 0)
        return NULL;
    port = HostAlloc(sizeof(*port));
    port->type = NT_MSGPORT;
    port->pri = (int8_t)pri;
    port->name = name;
    port->flags = PA_SIGNAL;
    port->sig_bit = (uint8_t)bit;
    port->sig_task = FindTask(NULL);
    port_of(port, 1);
    port_sync(port_of(port, 0));
    HOST_TRACE("CreatePort(%s, %ld) = %p", name != NULL ? name : "NULL", (long)pri, (void *)port);
    return port;
}

void DeletePort(void *port)
{
    struct SndMsgPort *mp = port;

    HOST_TRACE("DeletePort(%p)", port);
    if (port == NULL)
        return;
    FreeSignal(mp->sig_bit);
    port_forget(port);
    HostFree(port);
}

void NewList(void *list)
{
    memset(list, 0, 14);
}

/* ---- interrupts */

static struct PodInterrupt *vblank_servers[MAX_SERVERS];
static int vblank_count;

void AddIntServer(int32_t intNumber, void *interrupt)
{
    struct PodInterrupt *is = interrupt;
    int i;

    HOST_TRACE("AddIntServer(%ld, %p)", (long)intNumber, interrupt);
    if (intNumber != INTB_VERTB) {
        HOST_TRACE("AddIntServer: interrupt %ld is never raised", (long)intNumber);
        return;
    }
    if (vblank_count == MAX_SERVERS)
        HostFatal("AddIntServer: too many servers");
    /* by priority, the highest first */
    for (i = vblank_count; i > 0 && vblank_servers[i - 1]->pri < is->pri; i--)
        vblank_servers[i] = vblank_servers[i - 1];
    vblank_servers[i] = is;
    vblank_count++;
}

void RemIntServer(int32_t intNumber, void *interrupt)
{
    int i;

    HOST_TRACE("RemIntServer(%ld, %p)", (long)intNumber, interrupt);
    for (i = 0; i < vblank_count; i++)
        if (vblank_servers[i] == interrupt) {
            memmove(&vblank_servers[i], &vblank_servers[i + 1],
                    (size_t)(vblank_count - i - 1) * sizeof(vblank_servers[0]));
            vblank_count--;
            return;
        }
}

/* the server's code gets is_Data (A1 on the Amiga) */
void HostRunIntServers(int number)
{
    int i;
    struct PodInterrupt *is;

    if (number != INTB_VERTB || HostInterruptsOff > 0)
        return;
    for (i = 0; i < vblank_count; i++) {
        is = vblank_servers[i];
        if (is->code != NULL)
            ((int32_t (*)(void *))(AnyFunction)is->code)(is->data);
    }
}

/* the software interrupt runs at once (the sound driver waits for it) */
void Cause(void *interrupt)
{
    struct PodInterrupt *is = interrupt;

    if (is->code != NULL)
        ((int32_t (*)(void *))(AnyFunction)is->code)(is->data);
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
