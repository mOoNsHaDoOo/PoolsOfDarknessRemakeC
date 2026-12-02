/* open_game_port.h - module m54d6c ($54D6C-$54FF0): stopping the music
 * task, the joystick through the gameport device.  Hand-written interface
 * of src/open_game_port.c. */
#ifndef POD_OPEN_GAME_PORT_H
#define POD_OPEN_GAME_PORT_H

/* exec struct IOStdReq ($30 bytes) */
struct IOStdRequest {
    uint8_t  node_links[8];
    uint8_t  node_type;
    int8_t   node_pri;
    char    *node_name;
    void    *reply_port;            /* +$0E */
    uint16_t msg_length;
    void    *device;
    void    *unit;
    uint16_t command;               /* +$1C */
    uint8_t  flags;
    int8_t   error;
    uint32_t actual;                /* +$20 */
    uint32_t length;                /* +$24 */
    void    *data;                  /* +$28 */
    uint32_t offset;
};

/* the gameport trigger */
struct GamePortTrigger {
    uint16_t keys;
    uint16_t timeout;
    uint16_t x_delta;
    uint16_t y_delta;
};

/* the input event read from the gameport ($755C0) */
struct JoyEvent {
    uint8_t next[4];
    uint8_t event_class, sub_class;
    uint16_t code;                     /* +6 */
    uint16_t qualifier;
    int16_t  x, y;                     /* +$0A, +$0C: -1, 0, 1 */
    uint8_t time[8];
};


void StopMusicTask(void);
void GamePortQueueRead(void);
void GamePortPoll(void);
void CloseGamePort(void);
int32_t OpenGamePort(void);

#endif
