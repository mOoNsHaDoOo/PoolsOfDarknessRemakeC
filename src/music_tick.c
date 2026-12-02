/* music_tick.c - module m4f3b6 ($4F3B6-$4F784) of the original program.
 *
 * The music player, called by the timer (MusicTickHook): plays the events
 * of each voice that are due; and the message asking for a disk of the
 * game.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

/* events of a voice: two bytes, a note (pitch, length code) or a command */
#define EV_REST          0x80   /* note: silence */
#define EV_KEY_OFF       0x81   /* command: note off, set the voice parameter */
#define EV_INSTRUMENT    0x84   /* command: instrument */
#define EV_END           0xff   /* end of the voice */
#define LEN_COMMAND      0x80   /* length byte: the event is a command */
#define LEN_TIED         0x40   /* length byte: tied to the next note */

/* MusicVoice.state */
#define VOICE_REST       0      /* one tick of silence before a repeated note */
#define VOICE_NOTE       1
#define VOICE_TIED       2
#define VOICE_OFF        3

#define NOTE_OFF         (-1)

extern struct MusicVoice MusicVoices[MUSIC_VOICES];  /* $77D9A */
extern int16_t  CurrentSong;               /* $77DE0 (-1: none) */
extern uint8_t MusicEnabled;              /* $77DE2 */
extern int8_t  MusicTickLock;             /* $73880 1: free (no reentry) */

/* disk messages */
extern void (*DiskPromptHook)(int16_t kind, int16_t disk, char *text);   /* $7509E */
extern int8_t  SavedDrawBuffer;                 /* $75096 */
extern uint8_t SaveDiskLetter;                 /* $73888 letter of the save disk */

extern __far char EmptyDiskPrompt[];    /* $4F724 "" */
extern __far char EmptyDiskPrompt2[];   /* $4F725 "" */
extern __far char FmtInsertDisk[];      /* $4F726 */
extern __far char FmtDiskLetter[];      /* $4F740 */
extern __far char TextSaveDisk[];       /* $4F748 */
extern __far char TextTheDisk[];        /* $4F752 */
extern __far char FmtFileNotFound[];    /* $4F75B */
extern __far char FmtDiskError[];       /* $4F76A */
extern __far char TextWrite[];          /* $4F778 */
extern __far char TextRead[];           /* $4F77E */

/* AskForDisk kinds */
#define DISK_RESTORE     0
#define DISK_INSERT      1
#define DISK_ERROR       2

/* silences a voice that is sounding */
static void voice_off(int8_t v, struct MusicVoice *voice)
{
    if (MusicEnabled && voice->state < VOICE_OFF)
        SoundNote(v, 0, NOTE_OFF);
    voice->state = VOICE_OFF;
}

/*
 * MusicTick   [$4f3b6]
 * Plays the events due at tick 'now' on every voice: commands, then the
 * note, whose length gives the tick of the next event.  When a voice ends
 * and all are silent the song starts again (or the sound stops).
 */
void MusicTick(int32_t now)
{
    int8_t ended, v;
    struct MusicVoice *voice;
    uint8_t *ev;
    uint16_t length;

    if (--MusicTickLock <= 0) {
        MusicTickLock++;
        return;
    }
    ended = 0;
    for (v = 0, voice = MusicVoices; v < MUSIC_VOICES; v++, voice++) {
        if (voice->next_time == 0 || voice->next_time > now)
            continue;
        if (voice->state == VOICE_REST) {
            /* the tick of silence is over: the repeated note follows */
            if (MusicEnabled)
                SoundNote(v, 0, NOTE_OFF);
            voice->state = VOICE_OFF;
            voice->next_time++;
            continue;
        }
        /* commands */
        for (ev = voice->events; (ev[0] > EV_REST || (ev[1] & LEN_COMMAND)) && ev[0] != EV_END;
             ev += 2) {
            switch (ev[0]) {
            case EV_KEY_OFF:
                voice_off(v, voice);
                SetVoiceInstrument(v, ev[1]);
                break;
            case EV_INSTRUMENT:
                voice->instrument = ev[1];
                break;
            }
            voice->events += 2;
        }
        if (ev[0] == EV_END) {
            voice->next_time = 0;
            voice_off(v, voice);
            ended = 1;
            continue;
        }
        /* the note: its length in ticks, the fraction carried over */
        length = (uint16_t)NoteDuration(ev[1]);
        voice->next_time += (uint16_t)(length / voice->tick_length);
        length = (uint16_t)NoteDuration(ev[1]);
        voice->remainder += (uint16_t)(length % voice->tick_length);
        if (voice->remainder >= voice->tick_length) {
            voice->next_time++;
            voice->remainder -= voice->tick_length;
        }
        if (ev[0] == EV_REST) {
            voice_off(v, voice);
        } else {
            if (voice->state != VOICE_TIED && MusicEnabled) {
                if (voice->state < VOICE_OFF)
                    SoundNote(v, 0, NOTE_OFF);
                SoundNote(v, ev[0], voice->instrument);
            }
            if (ev[1] & LEN_TIED) {
                voice->state = VOICE_TIED;
            } else if (voice->events[0] == voice->events[2]) {
                /* the same note again: a tick of silence between them */
                voice->next_time--;
                voice->state = VOICE_REST;
            } else {
                voice->state = VOICE_NOTE;
            }
        }
        voice->events += 2;
    }
    if (ended && !MusicVoicesActive()) {
        if (CurrentSong >= 0)
            StartSongVoices(CurrentSong, now);
        else
            SoundStopAll();
    }
    MusicTickLock++;
}

/*
 * AskForDisk   [$4f5ee]
 * Message about the disks, through DiskPromptHook when set:
 *  DISK_RESTORE: clears the message, back to the drawing buffer used;
 *  DISK_INSERT: "Insert Disk X" ('S' the save disk, ' ' any disk), or,
 *    with disk 0, "'file' not found";
 *  DISK_ERROR: read error (disk 0) or write error.
 */
void AskForDisk(int16_t kind, int16_t disk, int32_t file)
{
    char text[99];
    char *what;
    int8_t k = (int8_t)kind;
    int8_t d = (int8_t)disk;

    ShowFrontScreen();
    switch (k) {
    case DISK_RESTORE:
        if (DiskPromptHook != NULL)
            DiskPromptHook(k, d, EmptyDiskPrompt);
        else
            PrintMessageNoWait((int32_t)EmptyDiskPrompt2);
        SelectDrawBuffer(SavedDrawBuffer);
        break;
    case DISK_INSERT:
        if (d == 'S')
            d = SaveDiskLetter;
        if (d != 0) {
            if (d == ' ')
                what = TextTheDisk;
            else if (d == 'S')
                what = TextSaveDisk;
            else
                what = FmtDiskLetter;   /* its %c is the disk letter, below */
            FormatTo((int32_t)text, (int32_t)FmtInsertDisk, what);
        } else {
            FormatTo((int32_t)text, (int32_t)FmtFileNotFound, file);
        }
        break;
    case DISK_ERROR:
        what = (d != 0) ? TextWrite : TextRead;
        FormatTo((int32_t)text, (int32_t)FmtDiskError, what);
        break;
    }
    if (k != DISK_RESTORE) {
        SavedDrawBuffer = DrawingHidden();
        SelectDrawBuffer(1);
        if (DiskPromptHook != NULL)
            DiskPromptHook(k, d, text);
        else
            PrintMessageNoWait((int32_t)text, (int16_t)d);
    }
}
