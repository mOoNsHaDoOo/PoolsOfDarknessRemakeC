/* load_character_icon.c - module m355c2 ($355C2-$35790) of the original program.
 *
 * Loads the combat icon of the current character (body and head sprites
 * of his size) and, if asked, gives the four frames of the icon the
 * character's six colours.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"

/* messages of this module (code hunk) */
extern __far char FmtBodySprites[];      /* $35780 */
extern __far char FmtHeadSprites[];      /* $35788 */

#define ICON_PENS        32
/* the four frames of an icon in the picture, from its slot */
#define FRAME_STEP       0x25
#define HEAD_FRAME       0x4a

/*
 * LoadCharacterIcon   [$355c2]
 * Loads the body and head sprites of the current character into his icon
 * slot of CombatIconPic; with with_colours, maps the pens of the six
 * parts (two colours each, low and high nibble) to his colours in the
 * four frames of the icon.  Ends by flushing the keyboard.
 */
void LoadCharacterIcon(int16_t with_colours)
{
    uint8_t map[ICON_PENS];
    uint8_t i;
    uint8_t colour;

    LoadCombatSprites(FormatText(FmtBodySprites,
                                          IconSizeLetters[CurrentPlayer->icon_size]),
                      CurrentPlayer->icon_body, CurrentPlayer->icon_slot);
    LoadCombatSprites(FormatText(FmtHeadSprites,
                                          IconSizeLetters[CurrentPlayer->icon_size]),
                      CurrentPlayer->icon_head, CurrentPlayer->icon_slot + HEAD_FRAME);
    if ((int8_t)with_colours) {
        for (i = 0; i < ICON_PENS; i++)
            map[i] = i;
        for (i = 0; i < ICON_PARTS; i++) {
            colour = CurrentPlayer->icon_colour[i];
            map[IconColourMap[IconPartPens[i]]] = IconColourMap[colour & 0xf];
            colour = CurrentPlayer->icon_colour[i];
            map[IconColourMap[IconPartPens[i] + 8]] = IconColourMap[(colour & 0xf0) >> 4];
        }
        TranslatePictureColours(map, CurrentPlayer->icon_slot, CombatIconPic);
        TranslatePictureColours(map, CurrentPlayer->icon_slot + FRAME_STEP, CombatIconPic);
        TranslatePictureColours(map, CurrentPlayer->icon_slot + 2 * FRAME_STEP,
                                CombatIconPic);
        TranslatePictureColours(map, CurrentPlayer->icon_slot + 3 * FRAME_STEP,
                                CombatIconPic);
    }
    IconHookNop();
    FlushKeys();
}
