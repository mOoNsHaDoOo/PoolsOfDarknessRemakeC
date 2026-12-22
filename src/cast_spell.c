/* cast_spell.c - module m46142 ($46142-$46F32) of the original program.
 *
 * Casting a spell: confirmation outside combat, choice of the targets,
 * the missile and burst animations in combat, then the spell's handler.
 * Also the targets of cone and line spells, the spells that affect each
 * target with its own saving throw, and loading the combat graphics
 * (tileset, the icons of the combatants).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"

#define CONE_ROUND         0xff   /* FindConeTargets: a round area at the end */
#define CREATURE_HOLDABLE_ANIMAL 0x40  /* creature_flags: SP_HOLD_ANIMAL works on it */

/* the cone's sides: offsets of the two side lines by direction */
extern int8_t ConeSideAX[8], ConeSideAY[8];   /* $73180, $73188 */
extern int8_t ConeSideBX[8], ConeSideBY[8];   /* $73190, $73198 */

/* combat graphics */
extern uint16_t CombatTileset;              /* $731A0 */

/* texts of the cast confirmation (pointers in DATA) */
extern char *MsgCantPtr, *MsgCombatOnlyPtr;
extern char *MsgThatItemPtr, *MsgUseItPtr, *MsgCastsPtr, *MsgSpellAbortedPtr;
#define MsgLoseIt          TextLoseIt     /* $73292 */
#define MsgCant            MsgCantPtr    /* $73296 */
#define MsgThatItem        MsgThatItemPtr      /* $7329A */
#define MsgCombatOnly      MsgCombatOnlyPtr    /* $7329E */
#define MsgUseIt           MsgUseItPtr   /* $732A2 */
#define MsgCasts           MsgCastsPtr   /* $732A6 */
#define MsgSpellAborted    MsgSpellAbortedPtr  /* $732AE */

extern __far char NameCpic[];            /* $46F1A */
extern __far char NameComspr[];          /* $46F1F */
extern __far char NameSuffix1[];         /* $46F26 */
extern __far char NameCpic2[];           /* $46F28 */
extern __far char NameCpic3[];           /* $46F2D */

/* spells with the big missile and a burst */
static int8_t big_missile(uint8_t spell)
{
    return (int8_t)(spell == SP_FIREBALL || spell == SP_DELAYED_BLAST_FIREBALL ||
                    spell == SP_FLAME_STRIKE || spell == SP_NECKLACE_OF_MISSILES);
}

/* the missile from the caster to the target, its sound and the burst */
static void animate_spell(struct Player *caster, uint8_t spell)
{
    int8_t x, y;
    uint8_t dir, speed;

    if (big_missile(spell))
        LoadMissileFrames(MISSILE_BALL);
    else
        LoadMissileFrames(MISSILE_RAY);
    x = CombatantX(caster);
    y = CombatantY(caster);
    for (dir = 0; !InFrontArc(x, y, TargetX, TargetY, dir); dir++)
        ;
    if (big_missile(spell)) {
        speed = 1;
        LoadMissileFrameForDir(dir, MISSILE_BALL);
    } else {
        speed = 4;
    }
    CombatViewChanged = 1;
    CenterOnCombatant(caster, dir, 1, 0);
    switch (spell) {
    case SP_FIREBALL:       PlaySound(SOUND_BURST); break;
    case SP_LIGHTNING_BOLT: PlaySound(SOUND_LIGHTNING); break;
    default:                PlaySound(SOUND_SPELL); break;
    }
    AnimateMissile(x, y, TargetX, TargetY, speed, 30);
    switch (spell) {
    case SP_STINKING_CLOUD:
        AnimateSpellBurst(1, 0x1b, SOUND_BURST);
        break;
    case SP_FIREBALL:
    case SP_DELAYED_BLAST_FIREBALL:
    case SP_NECKLACE_OF_MISSILES:
        if (!GameVars->dungeon_area || spell == SP_NECKLACE_OF_MISSILES)
            AnimateSpellBurst(2, 0x19, SOUND_BURST);
        else
            AnimateSpellBurst(3, 0x19, SOUND_BURST);
        break;
    case SP_ICE_STORM:
        AnimateSpellBurst(2, 0x1a, SOUND_BURST);
        break;
    case SP_CLOUD_KILL:
        AnimateSpellBurst(1, 0x1c, SOUND_BURST);
        break;
    }
    if (CombatantVisible(caster, 0)) {
        CenterOnCombatant(caster, caster->turn->facing, 1, 1);
        CenterOnCombatant(caster, caster->turn->facing, 0, 0);
    }
}

/*
 * CastSpell   [$46142]
 * The current character casts spell (from an item when SpellFromItem).
 * A spell without targets outside combat is only confirmed (the spell is
 * then lost, or *ok set for an item).  When no target is chosen, in
 * combat the player may abort (always when no_confirm): the spell is
 * lost.  AskYesNo gets a second word (1) in the original, unused.
 */
void CastSpell(int16_t spell, int16_t no_confirm, int16_t show_message, uint8_t *ok)
{
    struct Player *caster = CurrentPlayer;
    uint8_t id = (uint8_t)spell;
    int8_t again = 1;

    if (GameMode != GM_COMBAT && SpellTable[id].target_choice == 0) {
        if (!SpellFromItem) {
            PrintAt(1, 0x13, COLOUR_NORMAL, 0, SpellNames[id]);
            PrintAt(1, 0x14, COLOUR_NORMAL, 0, MsgCant);
            if (AskYesNo(MsgLoseIt))
                MarkSpellCast(caster, id);
        } else {
            PrintAt(1, 0x13, COLOUR_NORMAL, 0, MsgThatItem);
            PrintAt(1, 0x14, COLOUR_NORMAL, 0, MsgCombatOnly);
            if (AskYesNo(MsgUseIt))
                *ok = 1;
        }
        show_message &= 0xff00;     /* the original clears the low byte */
        again = 0;
    }
    if ((uint8_t)show_message && !SpellFromItem)
        CastSpellMessage(caster, MsgCasts, id);

    while (again) {
        (*ChooseSpellTargetsHook)(id, (int8_t)no_confirm, ok);
        if (*ok) {
            again = 0;
            /* meteor swarm draws its own meteors */
            if (GameMode == GM_COMBAT && id != SP_METEOR_SWARM)
                animate_spell(caster, id);
            RemoveInvisibility(caster);
            if (!SpellFromItem && id != 0)
                MarkSpellCast(caster, id);
            CastingSpell = id;
            (*SpellHandlers[CastingSpell])();
            CastingSpell = 0;
            AreaSpell = 0;
        } else if (GameMode != GM_COMBAT) {
            again = 0;
        } else if ((int8_t)no_confirm || AskYesNo(TextAbortSpell)) {
            ShowStatus(MsgSpellAborted);
            if (!SpellFromItem && id != 0)
                MarkSpellCast(caster, id);
            again = 0;
        }
    }
    ClearMessageArea();
    if (GameMode == GM_COMBAT)
        ClearMenuLine();
}

/*
 * LineInitPoints   [$46516]
 * Starts a line from (x0, y0) to (x1, y1) on the combat map.
 */
void LineInitPoints(int16_t x0, int16_t y0, int16_t x1, int16_t y1, struct Line *line)
{
    line->x0 = (int8_t)x0;
    line->y0 = (int8_t)y0;
    line->x1 = (int8_t)x1;
    line->y1 = (int8_t)y1;
    LineInit(line);
}

/*
 * ClampToCombatMap   [$46552]
 * Keeps the cell *x, *y inside the combat map (0..49, 0..24).
 */
void ClampToCombatMap(int8_t *x, int8_t *y)
{
    if (*x > MAP_WIDTH - 1)
        *x = MAP_WIDTH - 1;
    else if (*x < 0)
        *x = 0;
    if (*y > MAP_HEIGHT - 1)
        *y = MAP_HEIGHT - 1;
    else if (*y < 0)
        *y = 0;
}

/*
 * TraceLineCells   [$46588]
 * Follows the line to its end and adds every combatant met to found (a
 * list of combatant numbers ended by 0, each one once).
 */
void TraceLineCells(uint8_t *found, uint8_t *terrain, uint8_t *occupant, struct Line *line,
                    uint8_t *done)
{
    uint8_t i;
    int8_t stored;

    do {
        *done = !LineStep(line);
        if (*done)
            break;
        CombatMapCell(line->x, line->y, occupant, terrain);
        if (*occupant == 0)
            continue;
        i = 1;
        stored = 0;
        do {
            if (found[i - 1] == *occupant) {
                stored = 1;
            } else if (found[i - 1] == 0) {
                found[i - 1] = *occupant;
                stored = 1;
            } else {
                i++;
            }
        } while (!stored);
    } while (!*done);
}

/*
 * FindConeTargets   [$46614]
 * Targets of a spell going from (x0, y0) towards (x1, y1) for length
 * half-squares (straight steps count 2, diagonal ones 3): the combatants
 * on the line, plus with spread 2 one side line and with spread 3 both
 * (a cone), or with spread CONE_ROUND those around the end.  The caster
 * is not a target.  x1, y1 and length are changed in place, as in the
 * original (in the parameters).
 */
void FindConeTargets(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t spread, int16_t length)
{
    /* the locals keep the layout of the original frame: the differential
     * test writes words through the even pointers passed to the callees */
    struct {
        uint16_t distance;               /* LineOfSight: length seen */
        uint8_t terrain;                /* CombatMapCell: terrain code (never tested) */
        uint8_t occupant;               /* CombatMapCell: combatant in the cell */
        uint8_t found[30];              /* combatants met, ended by 0 */
        uint8_t steps[50];              /* directions of the steps of the line */
        int8_t last_step;               /* index of the last entry of steps */
        uint8_t done;                   /* the walk along the line is over */
        struct Line line;
        int8_t end2_y, end2_x;          /* ends of the two side lines */
        int8_t end1_y, end1_x;
        int8_t pad_x, end_x;            /* the end of the line (x1, y1): at odd */
        int8_t pad_y, end_y;            /* addresses like the original's byte parameters */
    } f;
    uint8_t last_dir = (uint8_t)__builtin_getreg(REG_D7);    /* D7: unset when no one is met */
    uint8_t step, count, i, slot;
    uint8_t travelled;
    uint8_t max_travel;
    int8_t dup;

    /* the directions of the steps from the caster to the target */
    step = 0;
    LineInitPoints((int8_t)x0, (int8_t)y0, (int8_t)x1, (int8_t)y1, &f.line);
    do {
        f.done = !LineStep(&f.line);
        if (!f.done)
            f.steps[step++] = f.line.direction;
    } while (!f.done);
    f.last_step = step - 1;

    /* the same steps again from the target, up to the length */
    step = 0;
    max_travel = (uint8_t)length * 2;
    f.end_x = (int8_t)x1;
    f.end_y = (int8_t)y1;
    travelled = f.line.length;
    f.done = 0;
    while (travelled < max_travel && !f.done) {
        if (f.end_x < MAP_WIDTH - 1 && f.end_x > 0 &&
            f.end_y < MAP_HEIGHT - 1 && f.end_y > 0) {
            if (f.steps[step] < 8)
                travelled += (f.steps[step] & 1) ? 3 : 2;
            f.end_x += DirDX[f.steps[step]];
            f.end_y += DirDY[f.steps[step]];
            if (step == f.last_step)
                step = 0;
            else
                step++;
        } else {
            f.done = 1;
        }
    }
    ClampToCombatMap(&f.end_x, &f.end_y);
    f.distance = max_travel;
    LineOfSight((int8_t)x0, (int8_t)y0, &f.end_x, &f.end_y,
                &f.distance);
    LineInitPoints((int8_t)x0, (int8_t)y0, f.end_x, f.end_y, &f.line);

    /* the combatants on the line */
    ClearMem(f.found, sizeof(f.found));
    count = 1;
    do {
        f.done = !LineStep(&f.line);
        if (f.done)
            break;
        CombatMapCell(f.line.x, f.line.y, &f.occupant, &f.terrain);
        if (f.occupant == 0)
            continue;
        if (count > 1) {
#ifdef POD_FIX_BUGS
            dup = 0;            /* fix: a new test for every cell */
#endif
            /* once a combatant is found twice, no more are added (sic) */
            for (LoopCounter = 1; LoopCounter <= count - 1; LoopCounter++) {
                if (f.found[LoopCounter - 1] == f.occupant)
                    dup = 1;
            }
        } else {
            dup = 0;
        }
        if (!dup) {
            f.found[count - 1] = f.occupant;
            count++;
        }
        last_dir = f.line.direction;
    } while (!f.done);

    /* the side lines */
    if ((uint8_t)spread > 1 && (uint8_t)spread != CONE_ROUND) {
        f.end1_x = f.end_x + ConeSideAX[last_dir];
        f.end1_y = f.end_y + ConeSideAY[last_dir];
        ClampToCombatMap(&f.end1_x, &f.end1_y);
        f.end2_x = f.end_x + ConeSideBX[last_dir];
        f.end2_y = f.end_y + ConeSideBY[last_dir];
        ClampToCombatMap(&f.end2_x, &f.end2_y);
        LineInitPoints((int8_t)x0, (int8_t)y0, f.end2_x, f.end2_y, &f.line);
        TraceLineCells(f.found, &f.terrain, &f.occupant, &f.line, &f.done);
        if ((uint8_t)spread > 2) {
            LineInitPoints((int8_t)x0, (int8_t)y0, f.end1_x, f.end1_y, &f.line);
            TraceLineCells(f.found, &f.terrain, &f.occupant, &f.line, &f.done);
        }
    }
    if ((uint8_t)spread == CONE_ROUND) {
        FindInArea(f.end_x, f.end_y, 3, 0xff, 1);
        for (LoopCounter = 1; LoopCounter <= AreaCount; LoopCounter++)
            f.found[LoopCounter - 1] = AreaFound[LoopCounter - 1].combatant;
    }

    /* the original keeps the doubled length and the end in its parameters */
    length = (length & 0xff00) | max_travel;
    x1 = (x1 & 0xff00) | (uint8_t)f.end_x;
    y1 = (y1 & 0xff00) | (uint8_t)f.end_y;

    i = 1;
    slot = 1;
    SpellTargetCount = 0;
    if (f.found[0] != 0) {
        do {
            if (COMBATANT(f.found[i - 1]) != CurrentPlayer) {
                SpellTargetCount++;
                SpellTargets[slot] = COMBATANT(f.found[i - 1]);
                slot++;
            }
            i++;
        } while (f.found[i - 1] != 0);
    }
}

/*
 * AffectSpellTargets   [$46a3e]
 * The effect of the spell being cast on each target (last to first; a
 * missile flies to all but the last), each with its saving throw
 * (modifier save_modifier).  Exceptions: the last target of
 * SP_FAERIE_FIRE and SP_CHARM_MONSTERS gets no saving throw (saved set,
 * kind SAVE_NEGATES); a RACE_MONSTER target always saves against both
 * hold person spells, a creature without CREATURE_HOLDABLE_ANIMAL against
 * SP_HOLD_ANIMAL.  For SP_CHARM_MONSTERS the parameter (the caster level)
 * gets $80 added for a caster of side 1, and the side flag is passed set.
 */
void AffectSpellTargets(int16_t save_modifier, char *text)
{
    struct Player *target;
    struct SpellInfo *si;
    uint8_t i;
    int8_t saved, kind;
    int8_t side_flag = 0;
    uint8_t param;
    int8_t ty, tx, cy, cx;
    int16_t duration;

    for (i = SpellTargetCount; i >= 1; i--) {
        if (SpellTargets[i] == NULL)
            continue;
        target = SpellTargets[i];
        if (i < SpellTargetCount) {
            PlaySound(SOUND_SPELL);
            LoadMissileFrames(MISSILE_RAY);
            ty = CombatantY(target);
            tx = CombatantX(target);
            cy = CombatantY(CurrentPlayer);
            cx = CombatantX(CurrentPlayer);
            AnimateMissile(cx, cy, tx, ty, 4, 30);
        }
        if ((CastingSpell == SP_FAERIE_FIRE || CastingSpell == SP_CHARM_MONSTERS) &&
            i == SpellTargetCount) {
            saved = 1;
            kind = SAVE_NEGATES;
        } else {
            saved = SavingThrow(target, (int8_t)SpellTable[CastingSpell].save_type,
                                (int8_t)save_modifier);
            kind = SpellTable[CastingSpell].save_kind;
        }
        if (target->race == RACE_MONSTER &&
            (CastingSpell == SP_HOLD_PERSON || CastingSpell == SP_HOLD_PERSON_MAGE))
            saved = 1;
        if (!(target->creature_flags & CREATURE_HOLDABLE_ANIMAL) && CastingSpell == SP_HOLD_ANIMAL)
            saved = 1;
        if (CastingSpell == SP_CHARM_MONSTERS) {
            param = (uint8_t)SpellCasterLevel(CastingSpell, 1);
            param += (uint8_t)((int16_t)(int8_t)CurrentPlayer->combat_side << 7);
            side_flag = 1;
        } else {
            param = (uint8_t)SpellCasterLevel(CastingSpell, 1);
        }
        si = &SpellTable[CastingSpell];
        duration = SpellDuration(CastingSpell);
        ApplySpellEffect(target, si->effect, duration, param, side_flag, kind, saved, text);
    }
}

/*
 * CastSpellStub   [$46bea]
 * An empty function; nothing calls it.
 */
void CastSpellStub(void)
{
}

/*
 * LoadCombatTileset   [$46bec]
 * Loads block of the picture file into CombatTilesetPic (and records the
 * tileset number when given).  BackdropHookNop gets 32, 32 and a pointer
 * in the original, unused.
 */
void LoadCombatTileset(char *file, int16_t block, int16_t tileset)
{
    SetPictureGroup(DISK_2);
    if ((uint8_t)tileset)
        CombatTileset = (uint8_t)tileset;
    LoadPicture(file, (uint8_t)block, 0, 0, &CombatTilesetPic);
    BackdropHookNop();
    FlushKeys();
}

/*
 * FreeCombatIcon   [$46c60]
 * Empties the icon slot: both frames, and the other two parts of a large
 * icon.
 */
void FreeCombatIcon(int16_t slot)
{
    uint8_t n = (uint8_t)slot;

    CopyGlibEntry(NULL, 0, 0, CombatIconPic, n);
    if (n < ICON_SLOTS) {
        CopyGlibEntry(NULL, 0, 0, CombatIconPic, n + ICON_SLOTS);
        if (IconIsLarge[n]) {
            CopyGlibEntry(NULL, 0, 0, CombatIconPic, n + 2 * ICON_SLOTS);
            CopyGlibEntry(NULL, 0, 0, CombatIconPic, n + 3 * ICON_SLOTS);
        }
    }
}

/*
 * LoadCombatSprites   [$46cea]
 * Loads the two frames of a combat icon into slot.  "CH..." and "CB..."
 * names are monster icons (CH: large); a final "T" selects the second
 * block set (+$40), and the last character of such a name (whatever it
 * is) is dropped.  "CPIC" (file CPIC1, group $32) holds the icons of the
 * characters (block, 3 frames); others are sprite files ("COMSPR": group
 * $31, the rest $33) with the second frame at block + $80 (the same block
 * for a CH icon).
 */
void LoadCombatSprites(char *name, int16_t block, int16_t slot)
{
    char file[FILE_NAME_SIZE];
    struct PictureSlot *pic;
    uint8_t blk = (uint8_t)block;
    uint8_t n = (uint8_t)slot;
    int16_t group;

    if (name[0] == 'C' && (name[1] == 'H' || name[1] == 'B')) {
        IconIsLarge[n % ICON_SLOTS] = (name[1] == 'H');
        if (UpcaseChar((int8_t)name[strlen(name) - 1]) == 'T')
            blk += 0x40;
        name = SubString(name, 1, (int16_t)(strlen(name) - 1));
    } else {
        IconIsLarge[n] = 0;
    }
    pic = NULL;
    if (StringsEqualNoCase(name, NameCpic))
        group = 0x32;
    else if (StringsEqualNoCase(name, NameComspr))
        group = 0x31;
    else
        group = 0x33;
    SetPictureGroup(group);
    strcpy(file, name);
    StrCat(file, NameSuffix1);
    if (StringsEqualNoCase(name, NameCpic2)) {
        LoadPicture(file, blk, 3, (name[0] == 'C' && name[1] == 'H') ? 0 : 15,
                    &pic);
        CopyGlibEntry(pic, 0, 0, CombatIconPic, n);
        CopyGlibEntry(pic, (name[0] == 'C' && name[1] == 'H') ? 0 : 1, 0, CombatIconPic,
                      n + ICON_SLOTS);
    } else {
        LoadPicture(name, -1, 1, 0, &pic);
        CopyGlibEntry(pic, blk, 1, CombatIconPic, n);
        if (name[0] == 'C' && name[1] == 'H')
            CopyGlibEntry(pic, blk, 1, CombatIconPic, n + ICON_SLOTS);
        else
            CopyGlibEntry(pic, blk + 0x80, 1, CombatIconPic, n + ICON_SLOTS);
    }
    FreePicture(&pic);
    if (StringsEqualNoCase(name, NameCpic3))
        BackdropHookNop();          /* the original passes $90, $70, &DAT_779E8 */
    FlushKeys();
}
