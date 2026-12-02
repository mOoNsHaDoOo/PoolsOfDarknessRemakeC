/* sasc_strings.h - module m5A4CE ($5A4CE-$5A8D4): the start-up of the
 * Lattice runtime after CStartup (file table, command line or Workbench
 * message, then GameMain) and strncat.  Hand-written interface of
 * src/sasc_strings.c. */
#ifndef POD_SASC_STRINGS_H
#define POD_SASC_STRINGS_H

/* the fields of struct Process read and set at start-up */
struct PodStartupProcess {
    uint8_t task_and_port[0x9c];
    int32_t cis;                        /* $9C pr_CIS: input file handle */
    int32_t cos;                        /* $A0 pr_COS: output file handle */
    void *console_task;                 /* $A4 pr_ConsoleTask */
    int32_t file_system_task;           /* $A8 */
    int32_t cli;                        /* $AC pr_CLI: BPTR, 0 from Workbench */
};

struct PodCommandLineInterface {        /* struct CommandLineInterface */
    int32_t result2;
    int32_t set_name;
    int32_t command_dir;
    int32_t return_code;
    int32_t command_name;               /* $10 BSTR: the name the program was run as */
};

struct PodWBArg {                       /* struct WBArg */
    int32_t lock;
    char *name;                         /* $04 */
};

struct PodWBStartup {                   /* struct WBStartup */
    uint8_t message[0x14];
    void *process;
    int32_t segment;
    int32_t num_args;
    char *tool_window;
    struct PodWBArg *arg_list;          /* $24 the program's icon first */
};

struct PodDiskObject {                  /* struct DiskObject of icon.library */
    uint8_t magic_and_gadget[0x36];
    char **tool_types;                  /* $36 */
};

struct PodFileHandle {                  /* struct FileHandle */
    int32_t link;
    void *interactive;
    void *type;                         /* $08 the handler's message port */
};

/* GetA4 [$5A4CE] (in assembler): loads A4 with the small data base
 * (_LinkerDB).  Its only effect is on a register that a C function must
 * preserve. */
void GetA4(void);

/* RuntimeMain [$5A4D6] (in assembler): allocates the file table
 * (UfbTable), parses the command line (ParseCommandLine) or takes the
 * Workbench message (OpenToolWindow), sets the standard files, calls
 * GameMain(argc, argv) and RunExitHandlers.  When the file table cannot
 * be allocated it raises an Alert and returns straight to the caller of
 * CStartup by reloading the stack pointer saved there: C cannot express
 * that return. */
void RuntimeMain(int32_t arg_length, char *args);

void ParseCommandLine(struct PodStartupProcess *process, int32_t arg_length, char *args);
char *StrNCat(char *dest, const char *src, int32_t count);
void OpenToolWindow(struct PodStartupProcess *process, struct PodWBStartup *message);

/* StrArgSpace [$5A7E4] (data in the code hunk): " ", put by
 * ParseCommandLine between the program name and the arguments; the
 * disassembly took its two bytes for an instruction falling into
 * StrNCat. */
extern __far char StrArgSpace[];

#endif
