/* play_finale.c - module m2f5e6 ($2F5E6-$2FA9A) of the original program.
 *
 * ECL interpreter (docs/ECL.md): the commands ADD NPC, SPELL, CALL and
 * the camp menu opened by a script; and the closing pictures of the game.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

/* the module holds the name of the finale pictures eleven times
 * ($2FA58, $2FA5E, ... $2FA94, all equal); the first one is used */
extern __far char NameFinal[];          /* $2FA58 */

/* the operands of the current command (index 1..) are EclOperandLo,
 * EclOperandHi and EclOperandType of pod_vars.h */

#define NOT_FOUND        0xff

/* native routines of the CALL command */
#define CALL_AFTER_MOVE  1
#define CALL_STEP        2
#define CALL_ANIMATE     3

/*
 * EclAddNpc   [$2f5e6]
 * ADD NPC id, share: the character joins the party as an NPC; share is
 * halved into the control byte of CurrentPlayer.  With a full party
 * AddNpcToParty adds nobody, and the member who was current gets that
 * control byte (and becomes an NPC) all the same (sic; the same in
 * Champions and Death Knights of Krynn; POD_FIX_BUGS leaves the current
 * member alone when the party is full).
 */
void EclAddNpc(void)
{
    uint8_t share;
#ifdef POD_FIX_BUGS
    uint8_t full;
#endif

    EclReadOperands(2);
#ifdef POD_FIX_BUGS
    full = GameVars->party_count >= MAX_PARTY;
#endif
    AddNpcToParty((uint8_t)EclEvalOperand(1));
    share = (uint8_t)EclEvalOperand(2);
#ifdef POD_FIX_BUGS
    if (!full)
        CurrentPlayer->control = (uint8_t)(share / 2) | CONTROL_NPC;
#else
    CurrentPlayer->control = (uint8_t)(share / 2) | CONTROL_NPC;
#endif
    RecalcStats(CurrentPlayer);
    ShowPartyList(CurrentPlayer);
}

/*
 * EclSpell   [$2f642]
 * SPELL spell, var slot, var member: looks for the first standing member
 * who has the spell memorized: slot gets its index in Player.memorized
 * ($FF if nobody has it), member the member's position in the party.
 */
void EclSpell(void)
{
    int8_t found = 0, last_slot = 0;
    uint8_t spell, slot, member;
    int16_t slot_var, member_var;
    struct Player *pl;

    EclReadOperands(3);
    spell = (uint8_t)EclEvalOperand(1);
    slot_var = MakeWord(EclOperandLo[2], EclOperandHi[2]);
    member_var = MakeWord(EclOperandLo[3], EclOperandHi[3]);
    slot = 1;
    member = 0;
    pl = PartyList;
    while (pl != NULL && !found) {
        slot = 0;
        if (pl->active) {
            do {
                if (pl->memorized[slot] == spell)
                    found = 1;
                else if (slot < MEMORIZED_SIZE - 1)
                    slot++;
                else
                    last_slot = 1;
            } while (!last_slot && !found);
        }
        last_slot = 0;
        pl = pl->next;
        if (pl != NULL && !found)
            member++;
    }
    if (!found)
        slot = NOT_FOUND;
    EclWriteVar(slot_var, slot, EclOperandType[2]);
    EclWriteVar(member_var, member, EclOperandType[3]);
}

/*
 * EclCall   [$2f718]
 * CALL n: a native routine (1 update after a move, 2 one step, 3 next
 * frame of the animated picture).
 */
void EclCall(void)
{
    int16_t routine;

    EclReadOperands(1);
    routine = MakeWord(EclOperandLo[1], EclOperandHi[1]);
    switch (routine) {
    case CALL_AFTER_MOVE:
        UpdateAfterMove();
        break;
    case CALL_STEP:
        StepPosition();
        break;
    case CALL_ANIMATE:
        DrawPicFrame(3, 3, 1, PicAnimFrame);
        PicAnimFrame++;
        if (PicAnimFrame > PicLastFrame)
            PicAnimFrame = AnimLoopStart;
        WaitShort();
        break;
    }
}

/*
 * EclCampMenu   [$2f792]
 * The camp menu opened by a script, with the camp scripts of the area
 * before and (if the party rested) after it.  Then the party icon is
 * drawn on the overland map when the area is not a dungeon *or* it has
 * the full frame (sic): everywhere else (EclCombat, ShowPartyList, and
 * the camp of Champions and Death Knights of Krynn) both are needed, so
 * after camping in a dungeon with full_frame left at 1 or in an overland
 * area without the map the icon is drawn over the picture.
 */
void EclCampMenu(void)
{
    uint8_t rested = 0;

    RunEcl(EclEntryCamp);
    CampMenu(&rested);
    if (rested) {
        RedrawScreen();
        RunEcl(EclEntryAfterCamp);
    }
    ScreenRedrawn = 1;
    RedrawView();
#ifdef POD_FIX_BUGS
    /* fix: only on the overland map with its full frame */
    if (!GameVars->dungeon_area && GameVars->full_frame == 1)
#else
    if (!GameVars->dungeon_area || GameVars->full_frame == 1)
#endif
        DrawOverlandParty();
    GameSaved = 0;
}

/* busy wait until the tick counter reaches end */
static void wait_until(int32_t end)
{
    while (GetTicks() < end)
        ;
}

/* one picture of the finale, then the screen is cleared */
static void show_final(int16_t picture, int16_t palette)
{
    ShowFullPicture(NameFinal, picture, palette, 1);
    FillScreenColour(0);
}

/*
 * PlayFinale   [$2f7ec]
 * The end of the game: eleven pictures, each shown for one or two
 * seconds (counted from before or after the picture is drawn).
 */
void PlayFinale(void)
{
    int32_t end;

    SwitchDisplayMode(5);
    SetPictureGroup(DISK_3);
    SelectDrawBuffer(0);
    SetCurrentPicture(NULL);
    PlaySound(SOUND_SONG_1 + 2);
    HidePointer();
    FillScreenColour(0);

    show_final(1, 1);
    end = GetTicks() + 2 * TICKS_PER_SEC;
    wait_until(end);

    end = GetTicks() + TICKS_PER_SEC;
    show_final(2, 0);
    wait_until(end);

    end = GetTicks() + TICKS_PER_SEC;
    show_final(3, 0);
    wait_until(end);

    end = GetTicks() + TICKS_PER_SEC;
    show_final(4, 0);
    wait_until(end);

    show_final(5, 0);
    end = GetTicks() + 2 * TICKS_PER_SEC;
    wait_until(end);

    show_final(6, 1);
    end = GetTicks() + 2 * TICKS_PER_SEC;
    wait_until(end);

    end = GetTicks() + TICKS_PER_SEC;
    show_final(7, 0);
    wait_until(end);

    show_final(8, 0);
    end = GetTicks() + 2 * TICKS_PER_SEC;
    wait_until(end);

    show_final(9, 1);
    end = GetTicks() + 2 * TICKS_PER_SEC;
    wait_until(end);

    end = GetTicks() + TICKS_PER_SEC;
    show_final(10, 0);
    wait_until(end);

    show_final(11, 0);
    end = GetTicks() + 2 * TICKS_PER_SEC;
    wait_until(end);

    ShowPointer();
    RedrawScreen();
}
