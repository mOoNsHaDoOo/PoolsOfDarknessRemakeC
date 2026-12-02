/* memorize_spells.c - module m10000 ($10000-$104EE) of the original program.
 *
 * Spells a character can memorize and scribe while resting in camp: the
 * time it takes, how many spells of a level are still free, cancelling the
 * spells selected but not yet learned; also the flag of the party order
 * menu and the check that magic can be used here.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 *
 * StartupCode ($10000) stays in assembler (asm/m10000.asm): it is the
 * entry point of the program, the first instruction of the code hunk
 * (the assembler modules are linked before the C objects), and it jumps
 * to the start-up code with the registers and the stack AmigaDOS gave
 * the program (D0/A0: the command line), which a C function cannot pass
 * on untouched.
 */
#include "pod.h"
#include "pod_vars.h"

#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80   /* high bit: selected, not learned yet */
#define SPELL_ID_MASK    0x7f
#define ITEM_CONTAINER   'I'    /* Item.type: holds other spell items */

#define SPELL_OF(entry)   (&SpellTable[(entry) & SPELL_ID_MASK])

/* spell classes (SpellInfo.spell_class, index of Player.spells_per_level) */
#define CLASS_CLERIC      0
#define CLASS_MAGIC_USER  2

/* messages of the original program (code hunk) */
extern __far char MsgNoMagicHere[];      /* $10484 */
extern __far char MsgNotInCondition[];   /* $104A4 */
extern __far char MsgToCastSpells[];     /* $104BB */
extern __far char MsgToMemorize[];       /* $104CB */
extern __far char MsgToScribe[];         /* $104DB */

/*
 * UnusedReturn   [$10006]
 * An empty function after the jump to the start-up code; nothing calls it.
 */
void UnusedReturn(void)
{
}

/*
 * SetPartyOrderMoving   [$10008]
 * The party order menu is moving a member (non zero) or choosing one.
 */
void SetPartyOrderMoving(int16_t moving)
{
    PartyOrderMoving = (uint8_t)moving;
}

/*
 * IsPartyOrderMoving   [$10010]
 */
int8_t IsPartyOrderMoving(void)
{
    return (int8_t)PartyOrderMoving;
}

/*
 * PlayerMemorizeMinutes   [$10018]
 * Minutes this character needs to memorize the selected spells and to
 * scribe the selected scroll spells: 15 minutes per spell level, plus an
 * hour (4 x 15) for any work, two hours for a spell above level 2.  Also
 * sets pl->rest_flag: 0 nothing to do, 4 something to learn, 6 a spell
 * above level 2.
 */
int16_t PlayerMemorizeMinutes(struct Player *pl)
{
    uint8_t i;
    uint8_t lvl;
    uint8_t book_max = 0, book_sum = 0;       /* spells being memorized */
    uint8_t scroll_max = 0, scroll_sum = 0;   /* spells being scribed */
    uint8_t flag;
    struct Item *it, *holder;

    for (i = 0; i <= MEMORIZED_SIZE - 1; i++) {
        if ((pl->memorized[i] & SPELL_SELECTED) && pl->active) {
            lvl = SPELL_OF(pl->memorized[i])->spell_level;
            if (lvl > book_max)
                book_max = lvl;
            book_sum += lvl;
        }
    }

    for (it = pl->items; it != NULL; it = it->next) {
        if (!ItemHoldsSpells(it))
            continue;
        /* a container ('I') is scanned through its chain of contents */
        holder = (it->type == ITEM_CONTAINER) ? it->contents : it;
        do {
            for (i = 1; i <= 3; i++) {
                if (holder->spell_slot[i] & SPELL_SELECTED) {
                    lvl = SPELL_OF(holder->spell_slot[i])->spell_level;
                    if (lvl > scroll_max)
                        scroll_max = lvl;
                    scroll_sum += lvl;
                }
            }
            holder = holder->contents;
        } while (it->type == ITEM_CONTAINER && holder != NULL);
    }

    flag = 0;
    if (book_sum > 0 || scroll_sum > 0)
        flag = 4;
    if (book_max > 2 || scroll_max > 2)
        flag = 6;
    pl->rest_flag = flag;

    return (int16_t)(flag * 60 + book_sum * 15 + scroll_sum * 15);
}

/*
 * CancelPendingMemorize   [$10158]
 * Forgets the spells selected in the spell book but not memorized yet.
 */
void CancelPendingMemorize(struct Player *pl)
{
    uint8_t i;

    for (i = 0; i < MEMORIZED_SIZE; i++) {
        if (pl->memorized[i] & SPELL_SELECTED)
            pl->memorized[i] = 0;
    }
    pl->rest_flag = 0;
}

/* clears the "to be scribed" mark of the three spells of a scroll */
static void unmark_scroll(struct Item *scroll)
{
    uint8_t slot;

    for (slot = 1; slot <= 3; slot++)
        scroll->spell_slot[slot] &= SPELL_ID_MASK;
}

/*
 * CancelPendingScribe   [$10198]
 * Clears the "to be scribed" mark of every scroll spell the character
 * carries, also inside containers of spell items.  The original walks a
 * container's contents with the global LoopCounter (1 .. quantity).
 */
void CancelPendingScribe(struct Player *pl)
{
    struct Item *it, *inside;

    for (it = pl->items; it != NULL; it = it->next) {
        if (!ItemHoldsSpells(it))
            continue;
        if (it->type == ITEM_CONTAINER) {
            inside = it->contents;
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                unmark_scroll(inside);
                inside = inside->contents;
            }
        } else {
            unmark_scroll(it);
        }
    }
}

/*
 * CancelPartyPendingScribes   [$10232]
 */
void CancelPartyPendingScribes(void)
{
    struct Player *pl;

    for (pl = PartyList; pl != NULL; pl = pl->next)
        CancelPendingScribe(pl);
}

/*
 * SpellsLeftToMemorize   [$10250]
 * Spells of the given level and class the current character can still
 * select for memorizing.  *selected receives how many are selected or
 * memorized already.  Magic-users need intelligence 12/14/16/18 for spell
 * levels 7/8/9 and above, clerics wisdom 17/18 for levels 7/8 and above.
 */
int8_t SpellsLeftToMemorize(int16_t level, int16_t spell_class, uint8_t *selected)
{
    struct Player *pl = CurrentPlayer;
    uint8_t lvl = (uint8_t)level;
    uint8_t cls = (uint8_t)spell_class;
    uint8_t i, count = 0, allowed, entry;
    int8_t left;

    for (i = 0; i < MEMORIZED_SIZE; i++) {
        entry = pl->memorized[i];
        if (entry != 0 && SPELL_OF(entry)->spell_level == lvl &&
            SPELL_OF(entry)->spell_class == cls)
            count++;
    }
    *selected = count;

    allowed = pl->spells_per_level[(int8_t)cls * 9 + lvl - 1];
    if (count > allowed)
        count = allowed;
    left = (int8_t)(allowed - count);

    if (cls == CLASS_MAGIC_USER) {
        if (pl->ability[AB_INT].current < 12 && lvl > 6) left = 0;
        if (pl->ability[AB_INT].current < 14 && lvl > 7) left = 0;
        if (pl->ability[AB_INT].current < 16 && lvl > 8) left = 0;
        if (pl->ability[AB_INT].current < 18 && lvl > 9) left = 0;
    } else if (cls == CLASS_CLERIC) {
        if (pl->ability[AB_WIS].current < 17 && lvl > 6) left = 0;
        if (pl->ability[AB_WIS].current < 18 && lvl > 7) left = 0;
    }
    return left;
}

/*
 * CanUseMagicHere   [$103BE]
 * True when the current character can cast (action MAGIC_CAST), memorize
 * (MAGIC_MEMORIZE) or scribe (MAGIC_SCRIBE) here; otherwise shows why not:
 * no magic in this area (casting only) or the character is unconscious
 * or not active.
 */
int8_t CanUseMagicHere(int16_t action)
{
    char why[41];

    why[0] = '\0';
    if ((uint8_t)action == MAGIC_CAST && GameVars->no_magic != 0) {
        strcpy(why, MsgNoMagicHere);
    } else if (CurrentPlayer->status == 1 || CurrentPlayer->active == 0) {
        strcpy(why, MsgNotInCondition);
        switch ((uint8_t)action) {
        case MAGIC_CAST:     StrCat((int32_t)why, (int32_t)MsgToCastSpells); break;
        case MAGIC_MEMORIZE: StrCat((int32_t)why, (int32_t)MsgToMemorize);   break;
        case MAGIC_SCRIBE:   StrCat((int32_t)why, (int32_t)MsgToScribe);     break;
        }
    }
    if (why[0] != '\0') {
        PlayerMessage(CurrentPlayer, (uint8_t *)why, 10, 1);
        return 0;
    }
    return 1;
}
