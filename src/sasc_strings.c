/* sasc_strings.c - module m5A4CE ($5A4CE-$5A8D4) of the original program.
 *
 * Start-up of the Lattice runtime: the command line given by the CLI is
 * split into argc/argv; from Workbench, the WINDOW tool type of the
 * program's icon names a console window that becomes the standard input
 * and output.  Also strncat.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * GetA4 and RuntimeMain stay in assembler (asm/m5a4ce.asm), see
 * include/sasc_strings.h.
 */
#include "pod.h"

extern struct PodBString *DefaultProgramName;   /* $73FB0 argv[0] when there is no CLI */
extern int16_t CmdLineSize;                     /* $77FAC bytes allocated for CmdLineBuffer */
extern char *CmdLineBuffer;                     /* $77FAE the arguments, one after the other */
extern int16_t StartupArgc;                     /* $77FAA */
extern char **StartupArgv;                      /* $77FA6 */
extern void *IconBase;                          /* $77FB2 open only inside OpenToolWindow */

extern __far char StrIconLibrary[];             /* $5A8C0 "icon.library" */
extern __far char StrWindowToolType[];          /* $5A8CD "WINDOW" */
extern __far char StrConsoleStar2[];            /* $5A8D4 "*" */

/* icon.library (version 33) */
struct PodDiskObject *GetDiskObject(char *name);
#pragma libcall IconBase GetDiskObject 4e 801
void FreeDiskObject(struct PodDiskObject *icon);
#pragma libcall IconBase FreeDiskObject 5a 801
char *FindToolType(char **tool_types, char *type_name);
#pragma libcall IconBase FindToolType 60 9802

#define BADDR(bptr)         ((void *)((uint32_t)(bptr) << 2))
#define MODE_OLDFILE        1005

/* the characters that separate two arguments */
#define IS_BLANK(c)  ((c) == ' ' || (c) == '\t' || (c) == '\f' || (c) == '\r' || (c) == '\n')

/*
 * ParseCommandLine   [$5a642]
 * Builds argc/argv from the program name and the command line: CmdLineBuffer
 * receives "name args", then the arguments are copied over it one after the
 * other, each ended by a zero.  Arguments are separated by blanks; one in
 * double quotes may contain blanks, and "" inside it stands for one quote.
 * The line ends at the first control character (or a byte above $7F).
 */
void ParseCommandLine(struct PodStartupProcess *process, int32_t arg_length, char *args)
{
    struct PodBString *name;
    struct PodCommandLineInterface *cli;
    int16_t name_length;
    int16_t c;
    int16_t i;
    char *in;
    char *out;

    if (process->cli != 0) {
        cli = BADDR(process->cli);
        name = BADDR(cli->command_name);
    } else
        name = DefaultProgramName;
    CmdLineSize = (int8_t)name->length + arg_length + 2;
    CmdLineBuffer = (char *)AllocMem(CmdLineSize, 0);
    if (CmdLineBuffer == NULL)
        return;
    name_length = (int8_t)name->length;
    StrNCpy(CmdLineBuffer, name->text, name_length);
    strcpy(CmdLineBuffer + name_length, StrArgSpace);
    StrNCat(CmdLineBuffer, args, arg_length);
    CmdLineBuffer[name_length] = '\0';
    StartupArgc = 1;
    in = CmdLineBuffer + name_length + 1;
    out = in;
    for (;;) {
        while (IS_BLANK(*in))
            in++;
        if ((int8_t)*in < ' ')
            break;
        if (*in == '"') {
            in++;
            for (;;) {
                c = (int8_t)*in++;
                if (c == 0)
                    break;
                *out++ = c;
                if (c == '"') {
                    if (*in == '"') {
                        in++;               /* "" : one quote kept */
                    } else {
                        out[-1] = '\0';     /* closing quote */
                        break;
                    }
                }
            }
            /* an argument ended by the end of the line is not terminated
             * here: the zero written after the loop ends it */
        } else {
            for (;;) {
                c = (int8_t)*in++;
                if (c == 0 || IS_BLANK(c))
                    break;
                *out++ = c;
            }
            *out++ = '\0';
        }
        if (c == 0)
            in--;                           /* stay on the end of the line */
        StartupArgc++;
    }
    *out = '\0';
    StartupArgv = (char **)AllocMem((int32_t)(StartupArgc + 1) * 4, 0);
    if (StartupArgv == NULL) {
        StartupArgc = 0;
        return;
    }
    in = CmdLineBuffer;
    for (i = 0; i < StartupArgc; i++) {
        StartupArgv[i] = in;
        in += strlen(in) + 1;
    }
    StartupArgv[i] = NULL;
}

/*
 * StrNCat   [$5a7e6]
 * strncat: appends at most count characters of src to dest, then a zero;
 * returns dest.  The count is kept like the dbeq loop of the original (see
 * COUNT_DOWN in include/runtime_lib.h).  The zero at the end of src stops
 * the copy only when the count is below 65536 (sic): the original then
 * takes 65536 from the count and, while it stays positive, goes on copying
 * the bytes after the zero.
 */
char *StrNCat(char *dest, const char *src, int32_t count)
{
    char *start = dest;
    uint32_t left = count;
    char c;

    while (*dest++ != '\0')
        ;
    dest--;
    for (;;) {
        c = *src++;
        *dest++ = c;
        if (c != '\0') {
            if (!COUNT_DOWN(left))
                break;
        } else {
            left -= 0x10000;                /* sic: the zero only ends the high word */
            if ((int32_t)left < 0)
                break;
        }
    }
    *--dest = '\0';
    return start;
}

/*
 * OpenToolWindow   [$5a80a]
 * Started from Workbench: when the program's icon has a WINDOW tool type,
 * opens that console window as the standard input (and "*" in it as the
 * standard output) of the process.
 */
void OpenToolWindow(struct PodStartupProcess *process, struct PodWBStartup *message)
{
    struct PodDiskObject *icon;
    char *window;
    int32_t file;

    IconBase = (void *)OpenLibrary((int32_t)StrIconLibrary, 0);
    if (IconBase == NULL)
        return;
    icon = GetDiskObject(message->arg_list->name);
    if (icon != NULL) {
        window = FindToolType(icon->tool_types, StrWindowToolType);
        if (window != NULL) {
            file = Open((int32_t)window, MODE_OLDFILE);
            if (file != 0) {
                process->console_task = ((struct PodFileHandle *)BADDR(file))->type;
                process->cis = file;
                process->cos = Open((int32_t)StrConsoleStar2, MODE_OLDFILE);
            }
        }
        FreeDiskObject(icon);
    }
    CloseLibrary((int32_t)IconBase);
    IconBase = NULL;
}
