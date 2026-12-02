/* start_song_voices.c - module m4f248 ($4F248-$4F3B6) of the original
 * program.
 *
 * Starting a song of the song library: every voice of the song gets its
 * event list, the tempo and the instrument, and starts at the same tick.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

/* a song in MusicBuffer */
struct SongHeader {
    uint16_t tempo;                        /* SongTimeToTicks */
    uint8_t instrument;
    uint8_t voice_count;
    uint16_t voice_offset[MUSIC_VOICES];   /* events of each voice, from the end of the header */
};

extern struct MusicVoice MusicVoices[MUSIC_VOICES];  /* $77D9A */
extern int16_t   CurrentSong;              /* $77DE0 (-1: none) */
extern struct SongLibraryHeader SongLibrary;    /* $75088 */
extern uint16_t  SongOffsets[];            /* $7503E */
extern uint8_t *MusicBuffer;              /* $75092 */

extern __far char FmtSongOutOfRange[];  /* $4F39C */

/*
 * PlayMusic   [$4f248]
 * Plays a song (-1: none); a song already playing goes on.
 */
void PlayMusic(int16_t song)
{
    if (song != CurrentSong)
        StopMusic();
    if (!MusicVoicesActive() && song >= 0)
        StartSong(song);
    CurrentSong = song;
}

/*
 * StartSongVoices   [$4f278]
 * Starts all the voices of a song at tick 'start' (0: now).
 */
void StartSongVoices(int16_t song, int32_t start)
{
    struct SongHeader *header;
    uint8_t *events;
    int16_t ticks, v;

    header = (struct SongHeader *)(MusicBuffer + SongOffsets[song]);
    events = MusicBuffer + SongOffsets[song] + sizeof(struct SongHeader);
    ticks = SongTimeToTicks(header->tempo);
    if (header->voice_count > 1)
        MusicHookNop();
    while (start == 0)
        start = GetMusicTicks();
    for (v = 0; v < header->voice_count; v++) {
        MusicVoices[v].instrument = header->instrument;
        MusicVoices[v].state = 3;
        MusicVoices[v].tick_length = ticks;
        MusicVoices[v].events = events + header->voice_offset[v];
        MusicVoices[v].remainder = 0;
        MusicVoices[v].next_time = start;
    }
}

/*
 * StartSong   [$4f354]
 * Starts a song from the beginning (CurrentSong is left as it was).
 */
void StartSong(int16_t song)
{
    int16_t current = CurrentSong;

    StopMusic();
    if (song < SongLibrary.song_count && song >= 0)
        StartSongVoices(song, 0);
    else
        ShowError((int32_t)FmtSongOutOfRange, song, (int16_t)SongLibrary.song_count);
    CurrentSong = current;
}
