/* create_character.c - module m1fc96 ($1FC96-$1FDF2) of the original
 * program.
 *
 * Creating a new character: race and class, age, name, combat icon; then
 * the player is asked whether to save him, and the new character gets his
 * starting spells and equipment and is written to disk.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t IconPartPens[6];              /* $71EA6: default icon colours */
extern uint16_t EditorTextColour;          /* $7499E */
extern struct Player *NewCharacter;     /* $76E8C: the character being created */

extern __far char FmtSaveQuestion[];    /* $1FDE8 */
extern __far char EmptySaveName[];      /* $1FDF1 "" */

#define DEFAULT_ICON_COLOURS    IconPartPens

/*
 * CreateCharacter   [$1fc9a]
 * The new character is built in this function's frame (NewCharacter
 * points to it, and the test compares that address): the frame is laid
 * out as in the original, see struct CreateCharacterFrame.  Any step the player cancels ends the
 * creation.  The current party member is kept.
 */
void CreateCharacter(void)
{
    struct CreateCharacterFrame frame;
    struct Player *saved_player;
    uint8_t i;

    NewCharacter = &frame.character;
    SetMem((uint8_t *)NewCharacter, sizeof(struct Player), 0);
    for (i = 0; i < 6; i++)
        NewCharacter->icon_colour[i] = DEFAULT_ICON_COLOURS[i] * 0x11 + 0x80;
    NewCharacter->armor_class_base = 50;        /* AC 10 */
    NewCharacter->thac0_base = 40;              /* THAC0 20 */
    NewCharacter->status = STATUS_OKAY;
    NewCharacter->active = 1;
    NewCharacter->combat_size = 1;
    NewCharacter->icon_slot = 13;
    EditorTextColour = 10;
    saved_player = CurrentPlayer;

    if (PickRaceClassScreen() && RollStartingAge(NewCharacter) &&
        AskCharacterName(NewCharacter)) {
        DefaultCombatIcon();
        if (EditCombatIcon()) {
            NewCharacter->creature_flags = 2;
            NewCharacter->creature_flags2 = 2;
            strcpy(frame.question, (char *)FormatText((int32_t)FmtSaveQuestion, NewCharacter->name));
            /* the original also pushes a word 1, which AskYesNo does not read */
            if (AskYesNo((uint8_t *)frame.question)) {
                GrantStartingSpells(NewCharacter);
                GiveStartingEquipment(NewCharacter);
                SaveCharacter(NewCharacter, (int32_t)EmptySaveName);
            }
        }
    }
    CurrentPlayer = saved_player;
}
