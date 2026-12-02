/* cannot_carry.c - module m339c6 ($339C6-$33CD2) of the original program.
 *
 * Can a character take one more item (a free place among his 16, or an
 * identical group to join, and the weight)?  Also the keys that move the
 * highlight to the next or previous party member, and the spell lists
 * (memorized, spell book, scrolls...) with their title.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_keys.h"
#include "pod_game.h"


/* messages of this module (code hunk) */
extern __far char TitleInMemory[];       /* $33C72 */
extern __far char TitleInGrimoire[];     /* $33C7C */
extern __far char TitleOnScroll[];       /* $33C88 */
extern __far char TitleInBundle[];       /* $33C92 */
extern __far char TitleOnScrolls[];      /* $33C9C */
extern __far char TitleToChoose[];       /* $33CA7 */
extern __far char TitleToMemorize[];     /* $33CB1 */
extern __far char TitleToScribe[];       /* $33CBD */
extern __far char TitleNone[];           /* $33CC7 "" */
extern __far char FmtSpellsTitle[];      /* $33CC8 */

#define MAX_ITEMS        16
#define EXTRA_WEIGHT     1500   /* carried beyond the strength allowance */

/* keys that cycle the party member (numeric keypad) */
#define KEY_NEXT         KEYPAD(4)
#define KEY_NEXT2        KEYPAD(5)
#define KEY_PREV         KEYPAD(7)
#define KEY_PREV2        KEYPAD(8)

/* the item would join the group "it" */
static int8_t same_group(struct Item *it, struct Item *item)
{
    return it->name_word[0] == item->name_word[0] && it->name_word[1] == item->name_word[1] &&
           it->name_word[2] == item->name_word[2] && it->type == item->type &&
           it->bonus == item->bonus && it->save_bonus == item->save_bonus &&
           it->cursed == item->cursed && it->weight == item->weight &&
           it->spell_slot[1] == item->spell_slot[1] && it->spell_slot[1] < 2 &&
           it->spell_slot[2] == item->spell_slot[2] && it->spell_slot[3] == item->spell_slot[3];
}

/*
 * CannotCarry   [$339c6]
 * True when pl cannot take the item: no free place (unless may_stack and
 * he has an identical group) or too heavy.
 */
int8_t CannotCarry(struct Player *pl, int16_t may_stack, struct Item *item)
{
    int8_t full = 0;
    int8_t found = 0;
    struct Item *it;
    uint16_t weight;

    RecalcStats(pl);
    it = pl->items;
    if (item->quantity != 0 && (int8_t)may_stack) {
        for (; !found && it != NULL; it = it->next)
            found = same_group(it, item);
    }
    if (pl->item_count >= MAX_ITEMS && !found)
        full = 1;
    weight = item->weight;
    if (item->quantity != 0)
        weight = weight * item->quantity;
    if ((uint16_t)(StrengthWeightAllowance(pl) + EXTRA_WEIGHT) < (uint16_t)(pl->encumbrance + weight))
        full = 1;
    return full;
}

/*
 * CyclePartyMember   [$33ad4]
 * Keypad 4/5: the next member (stays on the last), 7/8: the previous one
 * (from the first to the last).
 */
void CyclePartyMember(int16_t key)
{
    uint16_t k = (uint8_t)key;
    struct Player *pl;

    PartyRowToRedraw = CurrentPlayer;
    pl = PartyList;
    if (pl == NULL)
        return;
    if (k != KEY_PREV && k != KEY_NEXT2 && k != KEY_NEXT && k != KEY_PREV2)
        return;
    switch (k) {
    case KEY_NEXT:
    case KEY_NEXT2:
        if (CurrentPlayer->next != NULL)
            pl = CurrentPlayer->next;
        break;
    case KEY_PREV:
    case KEY_PREV2:
        if (pl == CurrentPlayer) {
            while (pl->next != NULL)
                pl = pl->next;
        } else {
            /* (NULL when the current player is not in the party) */
            while (pl != NULL && pl->next != CurrentPlayer)
                pl = pl->next;
        }
        break;
    }
    CurrentPlayer = pl;
}

/*
 * ChooseSpell   [$33b64]
 * Shows a spell list (BuildSpellList) with the title "Spells ..." and
 * lets the player choose; 0 when the list is empty or nothing was chosen.
 * *cursor (an int16_t) is the position in the list, -1 the first time: the
 * frame is drawn then, or always with mode 1 (but never with mode 2).
 * *has_spells (an int8_t): the list is not empty.
 */
int8_t ChooseSpell(int16_t list, int16_t mode, uint8_t *cursor, int32_t has_spells)
{
    uint8_t kind = (uint8_t)list;
    uint8_t how = (uint8_t)mode;
    int8_t *listed = (int8_t *)has_spells;
    char *title;
    int32_t text;
    int16_t column;

    switch (kind) {
    case 0:  title = TitleInMemory;   break;
    case 1:  title = TitleInGrimoire; break;
    case 2:  title = TitleOnScroll;   break;
    case 3:  title = TitleOnScrolls;  break;
    case 4:  title = TitleToChoose;   break;
    case 5:  title = TitleToMemorize; break;
    case 6:  title = TitleToScribe;   break;
    case 7:  title = TitleInBundle;   break;
    default: title = TitleNone;       break;
    }
    *listed = BuildSpellList(kind);
    if (!*listed)
        return 0;
    if (*(int16_t *)cursor < 0 || how == 1) {
        if (GameMode == GM_COMBAT)
            DrawPlainFrame();
        else if (how != 2)
            DrawTextOnlyFrame();
    }
    PrintPlayerName(CurrentPlayer, 1, 1, 1);
    text = FormatText((int32_t)FmtSpellsTitle, title);
    column = StrLength((int32_t)CurrentPlayer->name) + 4;
    PrintAt(column, 1, 10, 0, text);
    return SpellListMenu(how, cursor);
}
