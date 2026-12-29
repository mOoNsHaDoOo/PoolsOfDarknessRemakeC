/* main.c - the program of the host build (docs/PORTING.md, docs/PLAYING.md).
 *
 *   build/host/pod [--data DIR] [arguments of the game]
 *
 * The game files (DISK1, DISK2, DISK3, SAVE as on the hard disk of the
 * Amiga) are looked for in (phase 7): the folder of --data DIR, else of
 * POD_DATA, else the folder of the program (SDL_GetBasePath), the current
 * folder and a folder of the user (find_data_dir).  When they are not there
 * the program says which files it needs and where it looked (stderr and a
 * message box) and ends; when the SAVE folder cannot be written it says so
 * and goes on.
 * POD_TRACE=1: every call of AmigaOS is logged on stderr.
 * POD_STOP_AT_SCREEN=1: the program ends when the game opens its first
 * screen (the goal of phase 1).
 * POD_SCREENSHOT=file.bmp, POD_TEST_DISPLAY=1: see host/display.c.
 * POD_TEST_RECORDS=1: see host/records_test.c.
 * POD_WAV=file.wav, POD_MUTE=1, POD_STEREO, POD_FILTER, POD_RESAMPLE, POD_AUDIO_MS: the
 * sound, see host/audio.c; POD_TEST_SOUND=1: see host/sound_test.c.
 * POD_SEED=n: the seed of the random numbers (TimerSeed) is n instead of
 * the time of the start, for comparisons with an Amiga build that does the
 * same (phase 5).
 *
 * main() does the work of CStartup (asm/m5a2da.asm): the BSS is cleared
 * by the C loader, the library bases are made (host/exec.c), dos.library
 * opened; then the game runs on its own stack (HostRunGame,
 * host/runtime.c) from RuntimeMain.
 */
#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hostfs.h"
#include "platform.h"
#include "host.h"

int HostTraceOn;
const char *HostDataDir = ".";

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
    fputs("pod: fatal: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(70);
}

int32_t HostSeed(int32_t seed)
{
    const char *env = getenv("POD_SEED");

    if (env != NULL && *env != '\0')
        seed = (int32_t)strtoll(env, NULL, 0);  /* (a long may have 32 bits) */
    HOST_TRACE("TimerSeed: %ld", (long)seed);
    return seed;
}

/* ---- the data folder (phase 7) */

#define TITLE "Pools of Darkness"
#define DATA_PATH_MAX 1024

/* what must be there: the three folders of the disks and a file of each
 * that the game reads at the start or soon after */
static const char *const needed_files[][2] = {
    { "DISK1", "pod.fon" }, { "DISK1", "TITLE.TLB" }, { "DISK1", "ITEMS.DAT" },
    { "DISK2", "WALLDEF.GLB" }, { "DISK2", "PIC.TLB" },
    { "DISK3", "ECL.GLB" }, { "DISK3", "GEO.GLB" },
};

static char data_dir[DATA_PATH_MAX];
static char report[4096];               /* what was looked for, and where */

static void report_add(const char *fmt, ...)
{
    size_t used = strlen(report);
    va_list ap;

    if (used + 1 >= sizeof(report))
        return;
    va_start(ap, fmt);
    vsnprintf(report + used, sizeof(report) - used, fmt, ap);
    va_end(ap);
}

/* a message box too, unless there is no screen to show it on (the dummy
 * driver of the tests: under wine it would wait for a click) */
static void show_box(Uint32 flags, const char *text)
{
    const char *driver = getenv("SDL_VIDEODRIVER");

    if (driver != NULL && (strcmp(driver, "dummy") == 0 || strcmp(driver, "offscreen") == 0))
        return;
    SDL_ShowSimpleMessageBox(flags, TITLE, text, NULL);
}

/* dir without the separators at its end (but "/" and "C:\" stay) */
static void set_dir(char *out, const char *dir)
{
    size_t len;

    snprintf(out, DATA_PATH_MAX, "%s", dir);
    len = strlen(out);
    while (len > 1 && HOST_IS_SEP(out[len - 1]) && out[len - 2] != ':')
        out[--len] = '\0';
}

/* the number of the needed files missing in dir (each one in the report) */
static int missing_files(const char *dir)
{
    char disk[DATA_PATH_MAX], file[DATA_PATH_MAX];
    size_t i;
    int missing = 0;

    if (!HostIsDir(dir)) {
        report_add("  %s: not a folder\n", dir);
        return 1;
    }
    for (i = 0; i < sizeof(needed_files) / sizeof(needed_files[0]); i++) {
        if (!HostDataEntry(dir, needed_files[i][0], disk, sizeof(disk)) || !HostIsDir(disk)) {
            if (i == 0 || strcmp(needed_files[i][0], needed_files[i - 1][0]) != 0)
                report_add("  %s: no folder %s\n", dir, needed_files[i][0]);
            missing++;
        } else if (!HostDataEntry(disk, needed_files[i][1], file, sizeof(file))) {
            report_add("  %s: no %s/%s\n", dir, needed_files[i][0], needed_files[i][1]);
            missing++;
        }
    }
    return missing;
}

/* a folder of the user for the game files (it need not exist) */
static int user_dir(char *out, size_t size)
{
    const char *base;

#if defined(_WIN32)
    base = HostFsGetenv("APPDATA");
    return base != NULL && *base != '\0'
        && snprintf(out, size, "%s\\%s", base, TITLE) < (int)size;
#elif defined(__APPLE__)
    base = getenv("HOME");
    return base != NULL && *base != '\0'
        && snprintf(out, size, "%s/Library/Application Support/%s", base, TITLE) < (int)size;
#else
    base = getenv("XDG_DATA_HOME");
    if (base != NULL && *base != '\0')
        return snprintf(out, size, "%s/pools-of-darkness", base) < (int)size;
    base = getenv("HOME");
    return base != NULL && *base != '\0'
        && snprintf(out, size, "%s/.local/share/pools-of-darkness", base) < (int)size;
#endif
}

static void no_data(void)
{
    char text[sizeof(report) + 1024];

    snprintf(text, sizeof(text),
             "The files of the game were not found.\n\n"
             "Needed: the folders DISK1, DISK2, DISK3 and SAVE of the game installed on an "
             "Amiga hard disk (DISK1 with pod.fon, TITLE.TLB, ITEMS.DAT, ...; DISK2 with "
             "WALLDEF.GLB, PIC.TLB, ...; DISK3 with ECL.GLB, GEO.GLB, ...).\n\n"
             "Looked in:\n%s\n"
             "Put the four folders next to the program, or give their folder with "
             "--data FOLDER or the variable POD_DATA (see PLAYING.md).",
             report);
    fprintf(stderr, "pod: %s\n", text);
    show_box(SDL_MESSAGEBOX_ERROR, text);
    exit(66);
}

/* the folder of the game: given (--data, POD_DATA) or found */
static void find_data_dir(const char *given)
{
    char candidate[DATA_PATH_MAX];
    char *base;

    if (given != NULL) {
        set_dir(data_dir, given);
        if (missing_files(data_dir) != 0)
            no_data();
        return;
    }
    base = SDL_GetBasePath();           /* the folder of the program */
    if (base != NULL) {
        set_dir(data_dir, base);
        SDL_free(base);
        if (missing_files(data_dir) == 0)
            return;
    }
    set_dir(data_dir, ".");
    if (missing_files(data_dir) == 0)
        return;
    if (user_dir(candidate, sizeof(candidate))) {
        set_dir(data_dir, candidate);
        if (missing_files(data_dir) == 0)
            return;
    }
    no_data();
}

/* the saved games go in SAVE (made if missing, as the installation of the
 * game does): a warning when it cannot be written */
static void check_save_dir(void)
{
    char save[DATA_PATH_MAX + 8], text[DATA_PATH_MAX + 512];

    if (!HostDataEntry(data_dir, "SAVE", save, sizeof(save))) {
        snprintf(save, sizeof(save), "%s/SAVE", data_dir);
        if (HostMakeDir(save))
            fprintf(stderr, "pod: made the folder %s for the saved games\n", save);
    }
    if (HostIsDir(save) && HostDirWritable(save))
        return;
    snprintf(text, sizeof(text),
             "The folder of the saved games, %s, %s: the game can be played, but saving "
             "a game or a character will fail.  Copy the game files to a folder of your "
             "own (see PLAYING.md).",
             save, HostIsDir(save) ? "cannot be written" : "is missing and cannot be made");
    fprintf(stderr, "pod: warning: %s\n", text);
    show_box(SDL_MESSAGEBOX_WARNING, text);
}

static void usage(void)
{
    printf("usage: pod [--data FOLDER] [arguments of the game]\n"
           "  --data FOLDER  the folder with DISK1, DISK2, DISK3 and SAVE (also: POD_DATA);\n"
           "                 default: the folder of the program, the current folder, then\n"
           "                 a folder of the user\n"
           "See docs/PLAYING.md for the keys and the other options.\n");
}

int main(int argc, char **argv)
{
    const char *env, *given = NULL;
    int code, i, n;

    /* --data DIR and --help are for the host, the rest for the game */
    for (i = n = 1; i < argc; i++) {
        if (strcmp(argv[i], "--data") == 0 && i + 1 < argc)
            given = argv[++i];
        else if (strncmp(argv[i], "--data=", 7) == 0)
            given = argv[i] + 7;
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage();
            return 0;
        } else
            argv[n++] = argv[i];
    }
    argc = n;
    argv[argc] = NULL;

    env = getenv("POD_TRACE");
    HostTraceOn = env != NULL && *env != '\0' && *env != '0';
    env = HostFsGetenv("POD_DATA");     /* (UTF-8 also on Windows) */
    if (given == NULL && env != NULL && *env != '\0')
        given = env;
    find_data_dir(given);
    HostDataDir = data_dir;
    check_save_dir();

    HostMemoryInit();
    HostDataCheck();
    if (HostDataBad)
        HostFatal("%d objects of the DATA hunk are not in place", HostDataBad);
    if (SDL_Init(0) != 0)
        HostFatal("SDL: %s", SDL_GetError());
    HostDisplayInit();
    HostExecInit();
    HostAudioInit();
    DOSBase = OpenLibrary("dos.library", 0);
    HOST_TRACE("start: data in %s", HostDataDir);

    if (getenv("POD_TEST_RECORDS") != NULL)   /* host/records_test.c */
        HostTestEntry = HostRecordsTest;
    if (getenv("POD_TEST_SOUND") != NULL)     /* host/sound_test.c */
        HostTestEntry = HostSoundTest;
    if (getenv("POD_TEST_DISPLAY") != NULL)   /* host/display_test.c */
        code = HostDisplayTest();
    else if (getenv("POD_TEST_OBJECTS") != NULL)  /* host/objects_test.c */
        code = HostObjectsTest();
    else
        code = HostRunGame(argc, argv);

    HostAudioQuit();
    HostDisplayQuit();
    SDL_Quit();
    HOST_TRACE("end: exit code %d", code);
    return code;
}
