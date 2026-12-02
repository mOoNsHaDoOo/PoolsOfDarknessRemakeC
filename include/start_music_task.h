/* start_music_task.h - module m54cd2 ($54CD2-$54D6C): starting the music
 * task.  Hand-written interface of src/start_music_task.c. */
#ifndef POD_START_MUSIC_TASK_H
#define POD_START_MUSIC_TASK_H

/* exec struct Task ($5C bytes) */
struct TaskData {
    uint8_t  node_links[8];
    uint8_t  node_type;             /* NT_TASK */
    int8_t   node_pri;
    char    *node_name;
    uint8_t  state[0x36 - 0x0e];    /* flags, signals, traps */
    void    *sp_reg;                /* +$36 initial stack pointer */
    void    *sp_lower;              /* +$3A */
    void    *sp_upper;              /* +$3E */
    uint8_t  rest[0x5c - 0x42];     /* switch, launch, memory list, user data */
};
#define NT_TASK  1

void StartMusicTask(void);

#endif
