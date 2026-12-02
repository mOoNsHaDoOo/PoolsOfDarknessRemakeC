/* init_spell_handlers.c - module m44B98 ($44B98-$452EE) of the original program.
 *
 * The tables of spell handlers (one function per spell) and of effect
 * handlers for the monsters' special attacks; which spell classes a
 * character can use; the menu listing spells to cast, memorize, scribe
 * or learn.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"
#include "inventory_vars.h"

/* handlers of the monsters' special attacks, by effect type ($77700) */
extern void (*EffectHandlers[])();
#define EF_BREATH_FIRE       0x53
#define EF_BREATH_FIRE2      0x54
#define EF_BREATH_COLD       0x55
#define EF_BREATH_POISON     0x5a
#define EF_BREATH_LIGHTNING  0x5b
#define EF_BREATH_ACID       0x60
#define EF_GAZE              0x7c

extern void SpellSleep(void);            /* $40AFE, assembler */
extern void (*ChooseSpellTargetsHook)(int16_t spell, int16_t unused, uint8_t *ok); /* $75CF8 */

/* menus of spells (built by AddSpellMenuEntry) */
extern struct TextLine *SpellMenuList;   /* $77B7C lines of the spell menu */
extern uint8_t SpellMenuIds[];             /* $77B80 spell of each line */
extern struct Item *SpellMenuItems[];    /* $77C14 item holding each spell */
extern struct Item *ScrollBeingRead;
#define SelectedSpellItem  ScrollBeingRead     /* $77A3E scroll of the spell chosen to scribe */
extern uint8_t GameMode;

/* titles and prompts of the spell menu (pointers in DATA) */
extern char *TitleChooseSpell;           /* $73486 */
extern char *TitleSpellsOk;              /* $734AE */
extern char *TitleScribeThese;           /* $734B2 */
extern char *PromptCast;                 /* $734EA */
extern char *PromptMemorize;             /* $734EE */
extern char *PromptKeep;                 /* $734F2 */
extern char *PromptScribe;               /* $734F6 */
extern char *PromptLearn;                /* $734FA */

extern __far char MsgExit[];             /* $452E8 */

/* modes of SpellListMenu */
#define LIST_CAST            1
#define LIST_MEMORIZE        2
#define LIST_SCRIBE          3
#define LIST_LEARN           4
#define LIST_MEMORIZE_OK     8
#define LIST_SCRIBE_OK       9

/*
 * InitSpellHandlersPart1   [$44b98]
 * Handlers of spells 1..44 and of the breath and gaze attacks.
 */
void InitSpellHandlersPart1(void)
{
    SpellHandlers[1] = SpellBless;
    SpellHandlers[2] = SpellCurse;
    SpellHandlers[3] = SpellCureLightWounds;
    SpellHandlers[4] = SpellCauseLightWounds;
    SpellHandlers[5] = SpellDetection;
    SpellHandlers[6] = SpellProtection;
    SpellHandlers[7] = SpellProtection;
    SpellHandlers[8] = SpellResistCold;
    SpellHandlers[9] = SpellBurningHands;
    SpellHandlers[10] = SpellCharmPerson;
    SpellHandlers[11] = SpellDetection;
    SpellHandlers[12] = SpellEnlarge;
    SpellHandlers[13] = SpellReduce;
    SpellHandlers[14] = SpellFriends;
    SpellHandlers[15] = SpellMagicMissile;
    SpellHandlers[16] = SpellProtection;
    SpellHandlers[17] = SpellProtection;
    SpellHandlers[18] = SpellDetection;
    SpellHandlers[19] = SpellShield;
    SpellHandlers[20] = SpellShockingGrasp;
    SpellHandlers[21] = SpellSleep;
    SpellHandlers[22] = SpellDetection;
    SpellHandlers[23] = SpellHold;
    SpellHandlers[24] = SpellResistFire;
    SpellHandlers[25] = SpellSilence;
    SpellHandlers[26] = SpellSlowPoison;
    SpellHandlers[27] = SpellSnakeCharm;
    SpellHandlers[28] = SpellSpiritualHammer;
    SpellHandlers[29] = SpellDetection;
    SpellHandlers[30] = SpellInvisibility;
    SpellHandlers[31] = SpellKnock;
    SpellHandlers[32] = SpellMirrorImage;
    SpellHandlers[33] = SpellRayOfEnfeeblement;
    SpellHandlers[34] = SpellCreateCloud;
    SpellHandlers[35] = SpellStrength;
    SpellHandlers[36] = SpellHeal;
    SpellHandlers[37] = SpellCureBlindness;
    SpellHandlers[38] = SpellCauseBlindness;
    SpellHandlers[39] = SpellCureDisease;
    SpellHandlers[40] = SpellCauseDisease;
    SpellHandlers[41] = SpellDispelMagic;
    SpellHandlers[42] = SpellPrayer;
    SpellHandlers[43] = RemoveCurse;
    SpellHandlers[44] = SpellBestowCurse;
    EffectHandlers[EF_BREATH_LIGHTNING] = BreathLightning;
    EffectHandlers[EF_BREATH_FIRE2] = BreathWeapon;
    EffectHandlers[EF_BREATH_FIRE] = BreathWeapon;
    EffectHandlers[EF_BREATH_COLD] = BreathWeapon;
    EffectHandlers[EF_BREATH_POISON] = BreathPoison;
    EffectHandlers[EF_BREATH_ACID] = BreathWeapon;
    EffectHandlers[EF_GAZE] = GazeAttack;
}

/*
 * InitSpellHandlers   [$44d32]
 * The hook choosing the targets of a spell, the flags of spell casting,
 * the handlers of spells 45 and up and of the magic items (potions,
 * wands, scrolls), then those of spells 1..44.
 */
void InitSpellHandlers(void)
{
    ChooseSpellTargetsHook = ChooseSpellTargets;
    EffectAddSuppressed = 0;
    SpellFromItem = 0;
    ItemScreenDirty = 1;
    SpellHandlers[45] = SpellBlink;
    SpellHandlers[46] = SpellDispelMagic;
    SpellHandlers[47] = SpellFireball;
    SpellHandlers[48] = SpellHaste;
    SpellHandlers[49] = SpellHold;
    SpellHandlers[50] = SpellInvisibility;
    SpellHandlers[51] = SpellLightningBolt;
    SpellHandlers[52] = SpellProtection;
    SpellHandlers[53] = SpellProtection;
    SpellHandlers[54] = SpellProtection;
    SpellHandlers[55] = SpellSlow;
    SpellHandlers[56] = SpellHarm;
    SpellHandlers[127] = PotionOfSpeed;
    SpellHandlers[58] = SpellCureSeriousWounds;
    SpellHandlers[128] = PotionOfFrost;
    SpellHandlers[129] = JavelinOfLightning;
    SpellHandlers[130] = WandOfParalyzation;
    SpellHandlers[131] = PotionOfHealing;
    SpellHandlers[132] = ElixirOfYouth;
    SpellHandlers[133] = SpellFireball;
    SpellHandlers[134] = WandOfMagicMissiles;
    SpellHandlers[66] = SpellCauseSeriousWounds;
    SpellHandlers[67] = SpellNeutralizePoison;
    SpellHandlers[68] = SpellPoison;
    SpellHandlers[69] = SpellProtection;
    SpellHandlers[70] = SpellSticksToSnakes;
    SpellHandlers[71] = SpellCureCriticalWounds;
    SpellHandlers[72] = SpellCauseCriticalWounds;
    SpellHandlers[73] = SpellDispelEvil;
    SpellHandlers[74] = SpellFlameStrike;
    SpellHandlers[75] = SpellRaiseDead;
    SpellHandlers[76] = SpellSlayLiving;
    SpellHandlers[77] = SpellDetection;
    SpellHandlers[78] = SpellEntangle;
    SpellHandlers[79] = SpellFaerieFire;
    SpellHandlers[80] = SpellInvisibilityToAnimals;
    SpellHandlers[81] = SpellCharmMonsters;
    SpellHandlers[82] = SpellConfusion;
    SpellHandlers[83] = SpellTeleport;
    SpellHandlers[84] = SpellFear;
    SpellHandlers[85] = SpellFireShield;
    SpellHandlers[86] = SpellFumble;
    SpellHandlers[87] = SpellIceStorm;
    SpellHandlers[88] = SpellMinorGlobe;
    SpellHandlers[89] = RemoveCurse;
    SpellHandlers[90] = SpellBarkskin;
    SpellHandlers[91] = SpellCreateCloud;
    SpellHandlers[92] = SpellConeOfCold;
    SpellHandlers[93] = SpellFeeblemind;
    SpellHandlers[94] = SpellHold;
    SpellHandlers[135] = ScrollOfProtection;
    SpellHandlers[96] = SpellCharmPersonOrMammal;
    SpellHandlers[136] = PotionOfInvisibility;
    SpellHandlers[98] = SpellCureLightWoundsAlt;
    SpellHandlers[137] = PotionOfExtraHealing;
    SpellHandlers[100] = SpellBestowCurseAlt;
    SpellHandlers[101] = SpellCreateCloud;
    SpellHandlers[102] = SpellRestoration;
    SpellHandlers[103] = SpellEnergyDrain;
    SpellHandlers[104] = SpellDestruction;
    SpellHandlers[105] = SpellResurrection;
    SpellHandlers[106] = SpellCureDisease;
    SpellHandlers[107] = SpellNeutralizePoison;
    SpellHandlers[108] = SpellHoldAnimal;
    SpellHandlers[109] = SpellProtectionFromFire;
    SpellHandlers[110] = SpellDeathSpell;
    SpellHandlers[111] = SpellDisintegrate;
    SpellHandlers[112] = SpellGlobeOfInvulnerability;
    SpellHandlers[113] = SpellStoneToFlesh;
    SpellHandlers[114] = SpellFleshToStone;
    SpellHandlers[115] = SpellFireball;
    SpellHandlers[116] = SpellMassInvisibility;
    SpellHandlers[117] = SpellPowerWordStun;
    SpellHandlers[118] = SpellFireTouch;
    SpellHandlers[119] = SpellIronSkin;
    SpellHandlers[120] = SpellMassCharm;
    SpellHandlers[121] = SpellIrresistibleDance;
    SpellHandlers[122] = SpellProtection;
    SpellHandlers[123] = SpellPowerWordBlind;
    SpellHandlers[124] = SpellMeteorSwarm;
    SpellHandlers[125] = SpellPowerWordKill;
    SpellHandlers[126] = SpellSummon;
    InitSpellHandlersPart1();
}

/*
 * CanUseSpellClass   [$44fde]
 * Can the character use spells of the class of this spell?  Cleric
 * spells: wisdom 9+ and a cleric, or a paladin above level 8.  Druid
 * spells: wisdom 9+ and a ranger.  Magic-user spells: intelligence 9+
 * and a magic-user (not a human holding something in readied slot 2 in
 * combat), a ranger above level 8 or, reading a scroll (from_scroll), a
 * thief above level 10.
 */
int8_t CanUseSpellClass(struct Player *pl, int16_t spell, int16_t from_scroll)
{
    uint8_t id = (uint8_t)spell & 0x7f;
    int8_t ok = 0;

    switch ((int8_t)SpellTable[id].spell_class) {
    case SPELLS_CLERIC:
        ok = pl->ability[AB_WIS].current > 8 &&
             ((uint8_t)ClassLevel(pl, CL_CLERIC) != 0 || (uint8_t)ClassLevel(pl, CL_PALADIN) > 8);
        break;
    case SPELLS_DRUID:
        ok = pl->ability[AB_WIS].current > 8 && (uint8_t)ClassLevel(pl, CL_RANGER) != 0;
        break;
    case SPELLS_MAGE:
        if (pl->ability[AB_INT].current <= 8)
            break;
        if ((uint8_t)ClassLevel(pl, CL_MAGE) != 0 &&
            !(pl->race == 5 && pl->readied[2] != NULL && GameMode == GM_COMBAT))
            ok = 1;
        if ((uint8_t)ClassLevel(pl, CL_RANGER) > 8)
            ok = 1;
        if ((int8_t)from_scroll && (uint8_t)ClassLevel(pl, CL_THIEF) > 10)
            ok = 1;
        break;
    case 4:
        ok = 0;
        break;
    }
    return ok;
}

/*
 * SpellListMenu   [$450f2]
 * Shows the spell menu built in SpellMenuList (mode: LIST_*; any other
 * value only offers "Exit") until a spell is chosen (0), the menu is left
 * (1) or Esc.  Returns the chosen spell (0 for none); for scribing also
 * sets the scroll it is on.  *selection is the highlighted line (a
 * negative value starts afresh).  The menu list is freed.
 */
int8_t SpellListMenu(int16_t mode, int16_t *selection)
{
    char title[41];
    char prompt[41];
    uint8_t list_flag;
    struct TextLine *chosen_line;
    struct TextLine *line;
    uint8_t rows = 22;
    int8_t exit_entry = 0;
    int8_t has_exit;
    int8_t key;
    uint16_t index;
    uint8_t spell;

    strcpy(title, TitleChooseSpell);
    MenuInitEntries(1);
    list_flag = 0;
    MenuSelection = 1;
    switch ((uint8_t)mode) {
    case LIST_CAST:     strcpy(prompt, PromptCast); break;
    case LIST_MEMORIZE: strcpy(prompt, PromptMemorize); break;
    case LIST_SCRIBE:   strcpy(prompt, PromptScribe); break;
    case LIST_LEARN:    strcpy(prompt, PromptLearn); break;
    case LIST_MEMORIZE_OK:
        strcpy(title, TitleSpellsOk);
        strcpy(prompt, PromptKeep);
        break;
    case LIST_SCRIBE_OK:
        strcpy(title, TitleScribeThese);
        strcpy(prompt, PromptKeep);
        break;
    default:
        exit_entry = -1;
        strcpy(title, EmptyTextPtr);
        strcpy(prompt, MsgExit);
        break;
    }
    if ((uint8_t)mode == LIST_MEMORIZE) {
        rows = 15;
        list_flag = SpellListFlag;
    } else {
        rows = 22;
    }
    has_exit = ((uint8_t)mode != LIST_LEARN);
    if (*selection < 0) {
        list_flag = 1;
        *selection = 0;
    }
    if ((uint8_t)mode == LIST_LEARN || (uint8_t)mode == LIST_CAST)
        list_flag = 1;

    chosen_line = NULL;
    do {
        key = ListMenu((int32_t)title, (int32_t)prompt, 1, 5, 0x26, rows,
                       (struct Player *)SpellMenuList, has_exit, exit_entry,
                       &list_flag, (uint8_t *)selection, (uint8_t *)&chosen_line);
    } while (key != 0 && key != 1 && key != KEY_ESC);

    /* the chosen line's number among the spell lines (headers skipped) */
    index = 0;
    for (line = SpellMenuList; line != chosen_line; line = line->next) {
        if (!line->header)
            index++;
    }
    spell = (key == 0) ? SpellMenuIds[index] : 0;
    if ((uint8_t)mode == LIST_SCRIBE)
        SelectedSpellItem = SpellMenuItems[index];
    MenuFree((uint8_t *)&SpellMenuList);
    return (int8_t)spell;
}
