/* start_music_task.c - module m54cd2 ($54CD2-$54D6C) of the original
 * program.  Hand-written from the original machine code; checked by
 * tools/difftest.py. */
#include "pod.h"

#define MUSIC_STACK_SIZE   0x300
#define MEMF_PUBLIC_CLEAR  0x10003L

extern uint8_t *MusicTaskStack;               /* $755E0 */
extern struct TaskData *MusicTask;          /* $755E4 */
extern int8_t  MusicTaskAlive;                /* $755DA */
extern int8_t  MusicTaskRun;                  /* $755DB */

extern __far char MusicTaskName[];          /* $54D60 */

/*
 * StartMusicTask   [$54cd2]
 * Starts the music task (InitMusicTimer) at priority 1 with its own
 * stack.
 */
void StartMusicTask(void)
{
    uint8_t *top;

    MusicTaskStack = (uint8_t *)AllocMem(MUSIC_STACK_SIZE, MEMF_PUBLIC_CLEAR);
    MusicTask = (struct TaskData *)AllocMem(sizeof(struct TaskData), MEMF_PUBLIC_CLEAR);
    MusicTask->sp_lower = MusicTaskStack;
    top = MusicTaskStack + MUSIC_STACK_SIZE;
    MusicTask->sp_upper = top;
    MusicTask->sp_reg = top;
    MusicTask->node_type = NT_TASK;
    MusicTask->node_pri = 1;
    MusicTask->node_name = MusicTaskName;
    MusicTaskAlive = 1;
    MusicTaskRun = 1;
    AddTask((int32_t)MusicTask, (int32_t)InitMusicTimer, 0);
}
