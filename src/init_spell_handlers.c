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

extern void SpellSleep(void);            /* $40AFE, assembler */

/* menus of spells (built by AddSpellMenuEntry) */
#define SelectedSpellItem  ScrollBeingRead     /* $77A3E scroll of the spell chosen to scribe */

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
 * InitLowSpellHandlers   [$44b98]
 * Handlers of spells 1..44 (the lowest ids) and of the breath and gaze
 * attacks; called at the end of InitSpellHandlers.
 */
void InitLowSpellHandlers(void)
{
    SpellHandlers[SP_BLESS] = SpellBless;
    SpellHandlers[SP_CURSE] = SpellCurse;
    SpellHandlers[SP_CURE_LIGHT_WOUNDS] = SpellCureLightWounds;
    SpellHandlers[SP_CAUSE_LIGHT_WOUNDS] = SpellCauseLightWounds;
    SpellHandlers[SP_DETECT_MAGIC_CLERIC] = SpellDetection;
    SpellHandlers[SP_PROT_FROM_EVIL] = SpellProtection;
    SpellHandlers[SP_PROT_FROM_GOOD] = SpellProtection;
    SpellHandlers[SP_RESIST_COLD] = SpellResistCold;
    SpellHandlers[SP_BURNING_HANDS] = SpellBurningHands;
    SpellHandlers[SP_CHARM_PERSON] = SpellCharmPerson;
    SpellHandlers[SP_DETECT_MAGIC_MAGE] = SpellDetection;
    SpellHandlers[SP_ENLARGE] = SpellEnlarge;
    SpellHandlers[SP_REDUCE] = SpellReduce;
    SpellHandlers[SP_FRIENDS] = SpellFriends;
    SpellHandlers[SP_MAGIC_MISSILE] = SpellMagicMissile;
    SpellHandlers[SP_PROT_FROM_EVIL_MAGE] = SpellProtection;
    SpellHandlers[SP_PROT_FROM_GOOD_MAGE] = SpellProtection;
    SpellHandlers[SP_READ_MAGIC] = SpellDetection;
    SpellHandlers[SP_SHIELD] = SpellShield;
    SpellHandlers[SP_SHOCKING_GRASP] = SpellShockingGrasp;
    SpellHandlers[SP_SLEEP] = SpellSleep;
    SpellHandlers[SP_FIND_TRAPS] = SpellDetection;
    SpellHandlers[SP_HOLD_PERSON] = SpellHold;
    SpellHandlers[SP_RESIST_FIRE] = SpellResistFire;
    SpellHandlers[SP_SILENCE] = SpellSilence;
    SpellHandlers[SP_SLOW_POISON] = SpellSlowPoison;
    SpellHandlers[SP_SNAKE_CHARM] = SpellSnakeCharm;
    SpellHandlers[SP_SPIRITUAL_HAMMER] = SpellSpiritualHammer;
    SpellHandlers[SP_DETECT_INVISIBILITY] = SpellDetection;
    SpellHandlers[SP_INVISIBILITY] = SpellInvisibility;
    SpellHandlers[SP_KNOCK] = SpellKnock;
    SpellHandlers[SP_MIRROR_IMAGE] = SpellMirrorImage;
    SpellHandlers[SP_RAY_OF_ENFEEBLEMENT] = SpellRayOfEnfeeblement;
    SpellHandlers[SP_STINKING_CLOUD] = SpellCreateCloud;
    SpellHandlers[SP_STRENGTH] = SpellStrength;
    SpellHandlers[SP_HEAL] = SpellHeal;
    SpellHandlers[SP_CURE_BLINDNESS] = SpellCureBlindness;
    SpellHandlers[SP_CAUSE_BLINDNESS] = SpellCauseBlindness;
    SpellHandlers[SP_CURE_DISEASE] = SpellCureDisease;
    SpellHandlers[SP_CAUSE_DISEASE] = SpellCauseDisease;
    SpellHandlers[SP_DISPEL_MAGIC] = SpellDispelMagic;
    SpellHandlers[SP_PRAYER] = SpellPrayer;
    SpellHandlers[SP_REMOVE_CURSE] = RemoveCurse;
    SpellHandlers[SP_BESTOW_CURSE] = SpellBestowCurse;
    /* the attacks read only the player and the effect (GazeAttack only
     * the player) of the three arguments of an EffectHandler */
    EffectHandlers[EF_BREATH_LIGHTNING] = FUNCTION_AS(EffectHandler, BreathLightning);
    EffectHandlers[EF_BREATH_FIRE] = FUNCTION_AS(EffectHandler, BreathWeapon);
    EffectHandlers[EF_BREATH_GREAT_FIRE] = FUNCTION_AS(EffectHandler, BreathWeapon);
    EffectHandlers[EF_BREATH_COLD] = FUNCTION_AS(EffectHandler, BreathWeapon);
    EffectHandlers[EF_BREATH_POISON] = FUNCTION_AS(EffectHandler, BreathPoison);
    EffectHandlers[EF_BREATH_ACID] = FUNCTION_AS(EffectHandler, BreathWeapon);
    EffectHandlers[EF_CHARMING_GAZE] = FUNCTION_AS(EffectHandler, GazeAttack);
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
    SpellHandlers[SP_BLINK] = SpellBlink;
    SpellHandlers[SP_DISPEL_MAGIC_MAGE] = SpellDispelMagic;
    SpellHandlers[SP_FIREBALL] = SpellFireball;
    SpellHandlers[SP_HASTE] = SpellHaste;
    SpellHandlers[SP_HOLD_PERSON_MAGE] = SpellHold;
    SpellHandlers[SP_INVISIBILITY_10] = SpellInvisibility;
    SpellHandlers[SP_LIGHTNING_BOLT] = SpellLightningBolt;
    SpellHandlers[SP_PROT_FROM_EVIL_10_MAGE] = SpellProtection;
    SpellHandlers[SP_PROT_FROM_GOOD_10] = SpellProtection;
    SpellHandlers[SP_PROT_FROM_MISSILES] = SpellProtection;
    SpellHandlers[SP_SLOW] = SpellSlow;
    SpellHandlers[SP_HARM] = SpellHarm;
    SpellHandlers[SP_POTION_OF_SPEED] = PotionOfSpeed;
    SpellHandlers[SP_CURE_SERIOUS_WOUNDS] = SpellCureSeriousWounds;
    SpellHandlers[SP_POTION_OF_FROST] = PotionOfFrost;
    SpellHandlers[SP_JAVELIN_OF_LIGHTNING] = JavelinOfLightning;
    SpellHandlers[SP_WAND_OF_PARALYZATION] = WandOfParalyzation;
    SpellHandlers[SP_POTION_OF_HEALING] = PotionOfHealing;
    SpellHandlers[SP_ELIXIR_OF_YOUTH] = ElixirOfYouth;
    SpellHandlers[SP_NECKLACE_OF_MISSILES] = SpellFireball;
    SpellHandlers[SP_WAND_OF_MAGIC_MISSILES] = WandOfMagicMissiles;
    SpellHandlers[SP_CAUSE_SERIOUS_WOUNDS] = SpellCauseSeriousWounds;
    SpellHandlers[SP_NEUTRALIZE_POISON] = SpellNeutralizePoison;
    SpellHandlers[SP_POISON] = SpellPoison;
    SpellHandlers[SP_PROT_FROM_EVIL_10] = SpellProtection;
    SpellHandlers[SP_STICKS_TO_SNAKES] = SpellSticksToSnakes;
    SpellHandlers[SP_CURE_CRITICAL_WOUNDS] = SpellCureCriticalWounds;
    SpellHandlers[SP_CAUSE_CRITICAL_WOUNDS] = SpellCauseCriticalWounds;
    SpellHandlers[SP_DISPEL_EVIL] = SpellDispelEvil;
    SpellHandlers[SP_FLAME_STRIKE] = SpellFlameStrike;
    SpellHandlers[SP_RAISE_DEAD] = SpellRaiseDead;
    SpellHandlers[SP_SLAY_LIVING] = SpellSlayLiving;
    SpellHandlers[SP_DETECT_MAGIC_DRUID] = SpellDetection;
    SpellHandlers[SP_ENTANGLE] = SpellEntangle;
    SpellHandlers[SP_FAERIE_FIRE] = SpellFaerieFire;
    SpellHandlers[SP_INVISIBILITY_TO_ANIMALS] = SpellInvisibilityToAnimals;
    SpellHandlers[SP_CHARM_MONSTERS] = SpellCharmMonsters;
    SpellHandlers[SP_CONFUSION] = SpellConfusion;
    SpellHandlers[SP_DIMENSION_DOOR] = SpellTeleport;
    SpellHandlers[SP_FEAR] = SpellFear;
    SpellHandlers[SP_FIRE_SHIELD] = SpellFireShield;
    SpellHandlers[SP_FUMBLE] = SpellFumble;
    SpellHandlers[SP_ICE_STORM] = SpellIceStorm;
    SpellHandlers[SP_MINOR_GLOBE] = SpellMinorGlobe;
    SpellHandlers[SP_REMOVE_CURSE_MAGE] = RemoveCurse;
    SpellHandlers[SP_BARKSKIN] = SpellBarkskin;
    SpellHandlers[SP_CLOUD_KILL] = SpellCreateCloud;
    SpellHandlers[SP_CONE_OF_COLD] = SpellConeOfCold;
    SpellHandlers[SP_FEEBLEMIND] = SpellFeeblemind;
    SpellHandlers[SP_HOLD_MONSTERS] = SpellHold;
    SpellHandlers[SP_SCROLL_OF_PROTECTION] = ScrollOfProtection;
    SpellHandlers[SP_CHARM_PERSON_OR_MAMMAL] = SpellCharmPersonOrMammal;
    SpellHandlers[SP_POTION_OF_INVISIBILITY] = PotionOfInvisibility;
    SpellHandlers[SP_CURE_LIGHT_WOUNDS_DRUID] = SpellCureLightWoundsDruid;
    SpellHandlers[SP_POTION_OF_EXTRA_HEALING] = PotionOfExtraHealing;
    SpellHandlers[SP_BESTOW_CURSE_MAGE] = SpellBestowCurseMage;
    SpellHandlers[SP_BLADE_BARRIER] = SpellCreateCloud;
    SpellHandlers[SP_RESTORATION] = SpellRestoration;
    SpellHandlers[SP_ENERGY_DRAIN] = SpellEnergyDrain;
    SpellHandlers[SP_DESTRUCTION] = SpellDestruction;
    SpellHandlers[SP_RESURRECTION] = SpellResurrection;
    SpellHandlers[SP_CURE_DISEASE_DRUID] = SpellCureDisease;
    SpellHandlers[SP_NEUTRALIZE_POISON_DRUID] = SpellNeutralizePoison;
    SpellHandlers[SP_HOLD_ANIMAL] = SpellHoldAnimal;
    SpellHandlers[SP_PROT_FROM_FIRE] = SpellProtectionFromFire;
    SpellHandlers[SP_DEATH_SPELL] = SpellDeathSpell;
    SpellHandlers[SP_DISINTEGRATE] = SpellDisintegrate;
    SpellHandlers[SP_GLOBE] = SpellGlobeOfInvulnerability;
    SpellHandlers[SP_STONE_TO_FLESH] = SpellStoneToFlesh;
    SpellHandlers[SP_FLESH_TO_STONE] = SpellFleshToStone;
    SpellHandlers[SP_DELAYED_BLAST_FIREBALL] = SpellFireball;
    SpellHandlers[SP_MASS_INVISIBILITY] = SpellMassInvisibility;
    SpellHandlers[SP_POWER_WORD_STUN] = SpellPowerWordStun;
    SpellHandlers[SP_FIRE_TOUCH] = SpellFireTouch;
    SpellHandlers[SP_IRON_SKIN] = SpellIronSkin;
    SpellHandlers[SP_MASS_CHARM] = SpellMassCharm;
    SpellHandlers[SP_IRRESISTIBLE_DANCE] = SpellIrresistibleDance;
    SpellHandlers[SP_MIND_BLANK] = SpellProtection;
    SpellHandlers[SP_POWER_WORD_BLIND] = SpellPowerWordBlind;
    SpellHandlers[SP_METEOR_SWARM] = SpellMeteorSwarm;
    SpellHandlers[SP_POWER_WORD_KILL] = SpellPowerWordKill;
    SpellHandlers[SP_MONSTER_SUMMONING] = SpellSummon;
    InitLowSpellHandlers();
}

/*
 * CanUseSpellClass   [$44fde]
 * Can the character use spells of the class of this spell?  Cleric
 * spells: wisdom 9+ and a cleric, or a paladin above level 8.  Druid
 * spells: wisdom 9+ and a ranger.  Magic-user spells: intelligence 9+
 * and a magic-user (not a human wearing armour, RD_ARMOR, in combat), a
 * ranger above level 8 or, reading a scroll (from_scroll), a
 * thief above level 10.
 */
int8_t CanUseSpellClass(struct Player *pl, int16_t spell, int16_t from_scroll)
{
    uint8_t id = (uint8_t)spell & SPELL_ID_MASK;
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
            !(pl->race == RACE_HUMAN && pl->readied[RD_ARMOR] != NULL && GameMode == GM_COMBAT))
            ok = 1;
        if ((uint8_t)ClassLevel(pl, CL_RANGER) > 8)
            ok = 1;
        if ((int8_t)from_scroll && (uint8_t)ClassLevel(pl, CL_THIEF) > 10)
            ok = 1;
        break;
    case SPELLS_ITEM:
        ok = 0;
        break;
    }
    return ok;
}

/*
 * SpellListMenu   [$450f2]
 * Shows the spell menu built in SpellMenuList (mode: LIST_*; any other
 * value only offers the exit entry) until a spell is chosen (0), the menu is
 * left (1) or Esc.  Returns the chosen spell (0 for none); for scribing also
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
        key = ListMenu(title, prompt, 1, 5, BOX_RIGHT, rows,
                       SpellMenuList, has_exit, exit_entry,
                       &list_flag, selection, &chosen_line);
    } while (key != ENTRY_SELECT && key != ENTRY_EXIT && key != KEY_ESC);

    /* the chosen line's number among the spell lines (headers skipped) */
    index = 0;
    for (line = SpellMenuList; line != chosen_line; line = line->next) {
        if (!line->header)
            index++;
    }
    spell = (key == ENTRY_SELECT) ? SpellMenuIds[index] : 0;
    if ((uint8_t)mode == LIST_SCRIBE)
        SelectedSpellItem = SpellMenuItems[index];
    MenuFree(&SpellMenuList);
    return (int8_t)spell;
}
