/* lightning_bolt_path.c - module m41bb0 ($41BB0-$41F36) of the original
 * program.
 *
 * Lightning bolt: the bolt goes from the cell aimed at away from the
 * caster and can bounce back from a wall of a dungeon map; slow.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in (as <dos.h>, which clashes with pod_types.h): the value
 * a register holds at this point */
extern int32_t __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D5 5
#define REG_D6 6

#define MISSILE_BOLT 0x14           /* LoadMissileFrames: the bolt */
#define SAVE_VS_SPELL   4           /* index of Player.saving_throw */
#define DAMAGE_ELECTRIC 2           /* DamagePlayer: kind */



extern uint8_t AreaSpell;               /* $76C53 */
extern struct CombatantSlots Combatants; /* $75E2A */
extern int8_t TargetX, TargetY;         /* $76C50/1 cell aimed at */
extern struct CellType CombatTileInfo[];     /* $71C3A */
extern int16_t DamageType;              /* $76AD2 */

extern __far char MsgIsSlowed[];        /* $41F2C */


/*
 * LightningBoltPath   [$41bb0]
 * 'length' * 2 half cells long.  The bolt hits the combatant of every cell
 * it enters (once while it stays on him).  Against a wall of a dungeon
 * map it bounces back towards the caster; the first bounce close to the
 * caster (8 cells) doubles the length run.  If the bolt leaves the map it
 * is drawn up to the last cell inside: the original keeps that cell in
 * registers D5/D6, never set when the line has no length (sic, getreg()).
 */
void LightningBoltPath(int16_t length, int16_t damage, int16_t can_rebound)
{
    int16_t prev_x = (int16_t)getreg(REG_D5);
    int16_t prev_y = (int16_t)getreg(REG_D6);
    struct BoltCell c;
    struct MapLine bolt, back;
    int16_t caster_x, caster_y;
    int16_t start_x, start_y;
    uint16_t left;
    uint8_t run;              /* cells run by the bolt on the last line */
    int8_t dir;               /* 1 away from the caster, -1 after a bounce */
    int8_t from_x, from_y;
    int8_t more;

    left = length;
    LoadMissileFrames(MISSILE_BOLT);
    caster_x = CombatantX(CurrentPlayer);
    caster_y = CombatantY(CurrentPlayer);
    start_x = TargetX;
    start_y = TargetY;
    BoltHitCell(start_x, start_y, damage);
    CombatMapCell(start_x, start_y, &c.last_occupant, &c.cell);
    left *= 2;
    AreaSpell = 1;
    run = 0;
    dir = 1;

    while (left != 0) {
        ClearMem((int32_t)&bolt, sizeof(bolt));
        bolt.x0 = start_x;
        bolt.y0 = start_y;
        bolt.x1 = (start_x - caster_x) * dir * left + start_x;
        bolt.y1 = (start_y - caster_y) * dir * left + start_y;
        LineInit((uint8_t *)&bolt);
        do {
            from_x = (int8_t)bolt.x;
            from_y = (int8_t)bolt.y;
            if (bolt.x0 != bolt.x1 || bolt.y0 != bolt.y1) {
                /* on to the next combatant, wall or the end */
                do {
                    prev_x = bolt.x;
                    prev_y = bolt.y;
                    more = LineStep((uint8_t *)&bolt);
                    CombatMapCell(bolt.x, bolt.y, &c.occupant, &c.cell);
                } while (more && (c.occupant == 0 || c.occupant == c.last_occupant) &&
                         c.cell != 0 && CombatTileInfo[c.cell].kind <= 1 && bolt.steps < left);
            }
            if (c.cell == 0)
                left = 0;
            if (bolt.x < 0 || bolt.x > MAP_WIDTH - 1 || bolt.y < 0 || bolt.y > MAP_HEIGHT - 1) {
                bolt.x = prev_x;
                bolt.y = prev_y;
            }
            AnimateMissile(from_x, from_y, bolt.x, bolt.y, 4, 50);
            if (c.last_occupant != c.occupant)
                BoltHitCell(bolt.x, bolt.y, damage);
            c.last_occupant = c.occupant;

            if (CombatTileInfo[c.cell].kind > 1 && GameVars->dungeon_area == 1) {
                /* bounce: a new line from here, back past the caster */
                start_x = bolt.x;
                start_y = bolt.y;
                dir = -1;
                ClearMem((int32_t)&back, sizeof(back));
                back.x0 = start_x;
                back.y0 = start_y;
                back.x1 = caster_x;
                back.y1 = caster_y;
                LineInit((uint8_t *)&back);
                while (LineStep((uint8_t *)&back))
                    ;
                if ((int8_t)can_rebound && back.steps <= 8)
                    bolt.steps *= 2;
                can_rebound = 0;
            }

            /* every stop costs at least 2 half cells */
            run = bolt.steps - run;
            if (run < 2)
                run = 2;
            if (run < left)
                left -= run;
            else
                left = 0;
            run = bolt.steps;
        } while (left != 0 && !(CombatTileInfo[c.cell].kind > 1 && GameVars->dungeon_area == 1));
    }
    AreaSpell = 0;
}


/*
 * BoltHitCell   [$41e5a]
 * The combatant on the cell takes the damage (half with a saving throw).
 */
void BoltHitCell(int16_t x, int16_t y, int16_t damage)
{
    struct HitCell c;
    Player *target;

    CombatMapCell((int8_t)x, (int8_t)y, &c.occupant, &c.cell);
    if (c.occupant != 0) {
        target = Combatants.number[c.occupant - 1];
        DamagePlayer(target, damage, DAMAGE_ELECTRIC, SavingThrow(target, SAVE_VS_SPELL, 0));
        LoadMissileFrames(MISSILE_BOLT);
    }
}

/*
 * SpellLightningBolt   [$41ecc]
 * One d6 per caster level, damage type 12; the bolt is 7 cells long.
 */
void SpellLightningBolt(void)
{
    int16_t damage;

    DamageType = 12;
    damage = RollDamageDice((uint8_t)SpellCasterLevel(CastingSpell, 0), 6);
    LightningBoltPath(7, damage, 1);
}

/*
 * SpellSlow   [$41f0e]
 * The caster's enemies; cancels haste.
 */
void SpellSlow(void)
{
    CounterEffectOnSide(EF_HASTENED, IsPartySide(CurrentPlayer), (int32_t)MsgIsSlowed);
}
