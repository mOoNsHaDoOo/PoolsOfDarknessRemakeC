/* spell_fire_shield.c - module m429e8 ($429E8-$42B18) of the original program.
 *
 * Fire shield: the caster chooses hot or cold flames (the computer picks
 * one at random).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_FIRE_SHIELD    0x55
#define EF_FIRE_SHIELD_70    0x70   /* effect $70, added with both shields */

extern char *FireShieldTitle;           /* $7348A title of the choice */
extern uint8_t *FireShieldMenuText;     /* $734FE entries: hot, cold */
extern uint8_t *FireShieldQuitText;     /* $732AA question when nothing was chosen */
extern __far char MsgHotShield[];       /* $42AFC */
extern __far char NoMsgHotShield[];     /* $42B09 "" */
extern __far char MsgColdShield[];      /* $42B0A */
extern __far char NoMsgColdShield[];    /* $42B17 "" */

enum { SHIELD_HOT, SHIELD_COLD };

/*
 * SpellFireShield   [$429e8]
 * Without a choice the player is asked whether to give up (yes ends it).
 */
void SpellFireShield(void)
{
    int8_t done = 0;
    uint8_t kind;

    do {
        if (CurrentPlayer->auto_control) {
            kind = (uint8_t)(RollDice(1, 2) - 1);
        } else {
            MenuInitEntries(1);
            kind = ChooseMenu((int32_t)FireShieldTitle, FireShieldMenuText, 0, 0);
        }
        switch (kind) {
        case SHIELD_HOT:
            ApplySpellEffect(CurrentPlayer, EF_FIRE_SHIELD_HOT_FLAMES,
                             SpellDuration(SPELL_FIRE_SHIELD), 0, 0, 0, 0, (uint8_t *)MsgHotShield);
            ApplySpellEffect(CurrentPlayer, EF_FIRE_SHIELD_70,
                             SpellDuration(SPELL_FIRE_SHIELD), 0, 0, 0, 0, (uint8_t *)NoMsgHotShield);
            done = 1;
            break;
        case SHIELD_COLD:
            ApplySpellEffect(CurrentPlayer, EF_FIRE_SHIELD_COLD_FLAMES,
                             SpellDuration(SPELL_FIRE_SHIELD), 0, 0, 0, 0, (uint8_t *)MsgColdShield);
            ApplySpellEffect(CurrentPlayer, EF_FIRE_SHIELD_70,
                             SpellDuration(SPELL_FIRE_SHIELD), 0, 0, 0, 0, (uint8_t *)NoMsgColdShield);
            done = 1;
            break;
        default:
            done = AskYesNo(FireShieldQuitText);
            break;
        }
    } while (!done);
}
