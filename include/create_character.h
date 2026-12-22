/* create_character.h - module m1fc96 ($1FC96-$1FDF2): creating a new
 * character.  ($1FC96 is only the end of the previous module's data; the
 * function starts at $1FC9A.)
 * Hand-written interface of src/create_character.c. */
#ifndef POD_CREATE_CHARACTER_H
#define POD_CREATE_CHARACTER_H

/* locals of CreateCharacter as in the original frame: the question text
 * just below the new record; the last 4 bytes stand for the frame pointer
 * the original saved there (SAS/C does not use one) */
struct CreateCharacterFrame {
    char question[41];          /* the save question (FmtSaveQuestion) */
    char pad;
    struct Player character;    /* the new character (NewCharacter points here) */
    uint8_t saved_frame_pointer[4];     /* never used */
};

void CreateCharacter(void);

#endif
