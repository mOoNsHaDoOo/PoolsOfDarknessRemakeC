/* input_dialogs.h - module m4e6aa ($4E6AA-$4F1BC): message windows, text
 * and number entry, yes/no question, second random generator, palette
 * fade, music player.
 * Hand-written interface of src/input_dialogs.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_INPUT_DIALOGS_H
#define POD_INPUT_DIALOGS_H

/* a voice of the music player (MusicVoices, DATA $77D9A, 14 bytes) */
#define MUSIC_VOICES  5
struct MusicVoice {
    int32_t   next_time;       /* +$00: tick of the next event (0: voice silent) */
    uint8_t *events;          /* +$04: next event of the voice (2 bytes each) */
    uint16_t  tick_length;     /* +$08: timer ticks per note unit (SongTimeToTicks) */
    uint16_t  remainder;       /* +$0A: fraction of a tick carried over */
    uint8_t  instrument;      /* +$0C: instrument (event $84) */
    int8_t   state;           /* +$0D: VOICE_* (signed compares) */
};

/* MusicVoice.state */
#define VOICE_REST       0      /* one tick of silence before a repeated note */
#define VOICE_NOTE       1
#define VOICE_TIED       2
#define VOICE_OFF        3

/* header of the song library file (SongLibrary, DATA $75088, 10 bytes) */
struct SongLibraryHeader {
    uint8_t unused[8];          /* not read by the game */
    uint8_t song_count;         /* $75090 (SongCount) */
    uint8_t pad;
};

int8_t InputString(char *prompt, char *buffer, int16_t max_len, int16_t x_offset);
int16_t InputNumber(int16_t min, int16_t max, char *prompt, int16_t first_arg);  /* prompt: format, arguments follow */
void SetAltRandomSeed(int16_t seed);
int16_t AltRandomBelow(int16_t n);
void SetWaitPointer(int16_t image, int16_t frame);
int32_t PushMessageWindow(int16_t y, int16_t column);
int32_t SetMessageColour(int16_t colours);
void SetMessageBeep(int16_t on);
void PopMessageWindow(void);
void PrintMessageV(char *format, uint8_t *args);
void PrintMessage(char *format, ...);
void PrintMessageNoWait(char *format, ...);
void PrintMessageWait(char *format, ...);
int16_t MessageAskYesNo(char *format, ...);
void FadePalette(uint8_t *from, uint8_t *to, int16_t steps);
void InitMusic(void);
void CloseMusic(void);
void StopMusic(void);
int8_t MusicVoicesActive(void);
void SetMusicEnabled(int16_t on);
void UpdateMusic(void);
void CallMusicHook(int32_t now);
int16_t SongTimeToTicks(int16_t tempo);
int32_t NoteDuration(int16_t code);    /* a word; the high word of D0 is the caller's (sic) */
int32_t ReadMusicFile(int16_t file);

#endif
