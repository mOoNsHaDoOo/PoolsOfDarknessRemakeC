/* changing_weapon.c - module m26678 ($26678-$26880) of the original program.
 *
 * Effect handler (see snakes_effect.c) of the +4 weapon that changes its
 * shape every round.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t  WeaponShape;  /* $76ADE shape the changing weapon takes this round */
/* names of the shapes and of the bonus (pointers in the DATA hunk) */
extern char *TextDagger;  /* $735BE name of the dagger shape */
extern char *TextScimitar;  /* $735E2 name of the scimitar shape */
extern char *TextSpear;  /* $735E6 name of the spear shape */
extern char *TextBastardSword;  /* $735EE name of the bastard sword shape */
extern char *TextLongSword;  /* $735F6 name of the long sword shape */
extern char *TextTwoHandedSword;  /* $735FE name of the two-handed sword shape */
extern char *TextPlus4;  /* $73776 ItemNameWords[114], the word "+4" */

extern __far char EmptyWeaponText[];    /* $26860 "" */
extern __far char FmtWeapon1[];         /* $26861 "%s%s" */
extern __far char FmtWeapon2[];         /* $26866 "%s%s" */
extern __far char FmtWeapon3[];         /* $2686B "%s%s" */
extern __far char FmtWeapon4[];         /* $26870 "%s%s" */
extern __far char FmtWeapon5[];         /* $26875 "%s%s" */
extern __far char FmtWeapon6[];         /* $2687A "%s%s" */

#define WEAPON_BONUS    4

/*
 * EffectChangingWeaponPlus4   [$26678]
 * The damage is that of the shape of the round (two-handed sword 1d10,
 * bastard sword 2d4, long sword and scimitar 1d8, dagger 1d4, spear 1d6)
 * plus the strength bonus and 4; the shape is shown in the text box.
 */
void EffectChangingWeaponPlus4(struct Player *pl, struct Effect *ef, int16_t removing)
{
    char text[41];
    int8_t str_bonus;

    strcpy(text, EmptyWeaponText);
    str_bonus = StrengthDamageBonus(pl);
    switch (WeaponShape) {
    case 1:
        DamageAmount = RollDice(1, 10) + str_bonus + WEAPON_BONUS;
        strcpy(text, FormatText(FmtWeapon1, TextTwoHandedSword, TextPlus4));
        break;
    case 2:
        DamageAmount = RollDice(2, 4) + str_bonus + WEAPON_BONUS;
        strcpy(text, FormatText(FmtWeapon2, TextBastardSword, TextPlus4));
        break;
    case 3:
        DamageAmount = RollDice(1, 8) + str_bonus + WEAPON_BONUS;
        strcpy(text, FormatText(FmtWeapon3, TextLongSword, TextPlus4));
        break;
    case 4:
        DamageAmount = RollDice(1, 8) + str_bonus + WEAPON_BONUS;
        strcpy(text, FormatText(FmtWeapon4, TextScimitar, TextPlus4));
        break;
    case 5:
        DamageAmount = RollDice(1, 4) + str_bonus + WEAPON_BONUS;
        strcpy(text, FormatText(FmtWeapon5, TextDagger, TextPlus4));
        break;
    case 6:
        DamageAmount = RollDice(1, 6) + str_bonus + WEAPON_BONUS;
        strcpy(text, FormatText(FmtWeapon6, TextSpear, TextPlus4));
        break;
    }
    PrintTextBox(0x17, 7, BOX_RIGHT, 9, COLOUR_NORMAL, 0, 1, text);
}
