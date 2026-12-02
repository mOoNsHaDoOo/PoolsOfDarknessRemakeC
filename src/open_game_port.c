/* open_game_port.c - module m54d6c ($54D6C-$54FF0) of the original program.
 *
 * Stopping the music task, and the joystick through the gameport device
 * (unit 1, the joystick port): an absolute joystick reporting button and
 * direction changes, read with one request always queued.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define MUSIC_STACK_SIZE   0x300

#define CMD_READ           9
#define GPD_SETCTYPE       11
#define GPD_SETTRIGGER     13
#define GPCT_ABSJOYSTICK   3
#define GPCT_NOCONTROLLER  0
#define GPTF_UPDOWN_KEYS   3        /* GPTF_UPKEYS | GPTF_DOWNKEYS */
#define JOYSTICK_UNIT      1
#define TRIGGER_TIMEOUT    600

#define IECODE_LBUTTON     0x68
#define IECODE_LBUTTON_UP  0xe8

extern struct TaskData *MusicTask;          /* $755E4 */
extern uint8_t *MusicTaskStack;               /* $755E0 */
extern int8_t  MusicTaskAlive;                /* $755DA */
extern int8_t  MusicTaskRun;                  /* $755DB */

extern struct IOStdRequest *GamePortRequest; /* $755D6 */
extern int8_t  GamePortOpen;                  /* $73E12 */
extern struct JoyEvent JoyEvent;           /* $755C0 */
extern int8_t  JoyButtonPressed;              /* $755BC set by a press, cleared by the reader */
extern int8_t  JoyButtonDown;                 /* $755BD */
extern int8_t  JoystickDir;                   /* $755BE */
/* direction (0 centre, 1 up, then clockwise) of each (y + 1) * 3 + x + 1 */
extern int8_t  JoyDirections[3][3];

extern __far char GamePortDeviceName[];     /* $54FE0 */

/*
 * StopMusicTask   [$54d6c]
 * Asks the music task to finish, waits for it and removes it.
 */
void StopMusicTask(void)
{
    MusicTaskRun = 0;
    while (MusicTaskAlive)
        ;
    RemTask((int32_t)MusicTask);
    FreeMem((int32_t)MusicTaskStack, MUSIC_STACK_SIZE);
    FreeMem((int32_t)MusicTask, sizeof(struct TaskData));
}

/*
 * GamePortQueueRead   [$54da4]
 * Queues the read of the next joystick event.
 */
void GamePortQueueRead(void)
{
    GamePortRequest->command = CMD_READ;
    GamePortRequest->data = &JoyEvent;
    GamePortRequest->length = sizeof(struct JoyEvent);
    SendIO((int32_t)GamePortRequest);
}

/*
 * GamePortPoll   [$54dd4]
 * Takes the joystick events that arrived: button state and direction.
 * (The original tests only the low word of the message address.)
 */
void GamePortPoll(void)
{
    while ((int16_t)GetMsg((int32_t)GamePortRequest->reply_port)) {
        if (JoyEvent.code == IECODE_LBUTTON) {
            JoyButtonPressed = 1;
            JoyButtonDown = 1;
        } else if (JoyEvent.code == IECODE_LBUTTON_UP) {
            JoyButtonDown = 0;
        }
        JoystickDir = JoyDirections[JoyEvent.y + 1][JoyEvent.x + 1];
        GamePortQueueRead();
    }
}

/*
 * CloseGamePort   [$54e34]
 * Gives the joystick port back (no controller) and closes the device.
 */
void CloseGamePort(void)
{
    int8_t type;

    if (!GamePortOpen)
        return;
    AbortIO((int32_t)GamePortRequest);
    GamePortRequest->command = GPD_SETCTYPE;
    GamePortRequest->length = 1;
    type = GPCT_NOCONTROLLER;
    GamePortRequest->data = &type;
    DoIO((int32_t)GamePortRequest);
    CloseDevice((int32_t)GamePortRequest);
    DeletePort(GamePortRequest->reply_port);
    DeleteStdIO(GamePortRequest);
    GamePortOpen = 0;
}

/*
 * OpenGamePort   [$54ea6]
 * Opens the joystick (if not open yet) and waits for the fire button or a
 * key.  Returns 1 for the button; 0 for a key (which is read, and the
 * port closed again) or if the device could not be opened.
 */
int32_t OpenGamePort(void)
{
    int8_t type;
    struct GamePortTrigger trigger;
    void *port;

    if (!GamePortOpen) {
        JoyButtonPressed = 0;
        JoyButtonDown = 0;
        JoystickDir = 0;
        port = CreatePort(NULL, 0);
        if (port == NULL)
            return 0;
        GamePortRequest = (struct IOStdRequest *)CreateStdIO(port);
        if (GamePortRequest == NULL) {
            DeletePort(port);
            return 0;
        }
        if ((int16_t)OpenDevice((int32_t)GamePortDeviceName, JOYSTICK_UNIT, (int32_t)GamePortRequest, 0)) {
            DeletePort(GamePortRequest->reply_port);
            DeleteStdIO(GamePortRequest);
            return 0;
        }
        GamePortRequest->command = GPD_SETCTYPE;
        GamePortRequest->length = 1;
        type = GPCT_ABSJOYSTICK;
        GamePortRequest->data = &type;
        DoIO((int32_t)GamePortRequest);
        GamePortRequest->command = GPD_SETTRIGGER;
        GamePortRequest->length = sizeof(trigger);
        GamePortRequest->data = &trigger;
        trigger.keys = GPTF_UPDOWN_KEYS;
        trigger.timeout = TRIGGER_TIMEOUT;
        trigger.x_delta = 1;
        trigger.y_delta = 1;
        DoIO((int32_t)GamePortRequest);
        GamePortQueueRead();
        GamePortOpen = 1;
    }
    while (!KeyPressed()) {
        if (JoystickButton())
            return 1;
    }
    GetKey();
    CloseGamePort();
    return 0;
}
