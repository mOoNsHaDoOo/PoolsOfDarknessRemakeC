/* shop_buy_item.c - module m3f560 ($3F560-$3F7EA) of the original program.
 *
 * The "Buy" command of a shop: the current character chooses goods in the
 * list and pays with his platinum, then with the pooled money.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

#define SHOP_LIST_EXIT   1      /* the "Exit" entry of the menu under the list */

extern Item *TreasureItems;             /* $76C4C goods of the shop */
extern int32_t PooledMoney;             /* $76C40 */
extern uint8_t ShopListRedraw;          /* $74FF2 the list must be drawn again */
extern char *NotEnoughMoneyText;        /* $7340E message: not enough money */
extern __far char FmtBuysMany[];        /* $3F7B6 */
extern __far char FmtBuysOne[];         /* $3F7C2 */
extern __far char FmtBuysManyPooled[];  /* $3F7D0 same text */
extern __far char FmtBuysOnePooled[];   /* $3F7DC same text */

/*
 * ShopBuyItem   [$3f560]
 * Until Exit (or Esc): the item chosen costs its value scaled by the
 * price mode of the shop, times the quantity, at least 1.  The character
 * pays it all from his platinum if he can, otherwise he spends all his
 * platinum and the rest comes from the pooled money; without enough money
 * nothing is bought.
 */
void ShopBuyItem(void)
{
    Item *chosen = NULL;
    Item *selected = TreasureItems;     /* kept by the list */
    uint16_t cursor = 0;                   /* kept by the list */
    uint8_t choice;
    uint8_t refused;
    int8_t done;
    uint16_t price, platinum;
    int32_t pooled;

    DrawPlainFrame();
    ShopListRedraw = 1;
    do {
        ShowFunds();
        ShopBuyMenu(&choice, &chosen, &selected, &cursor);
        if (choice == SHOP_LIST_EXIT || (choice == KEY_ESC && SpecialChoiceFlag)) {
            done = 1;
            continue;
        }
        done = 0;
        switch (GameVars->shop_price_mode) {
        case 0x01: price = chosen->value >> 4; break;
        case 0x02: price = chosen->value >> 3; break;
        case 0x04: price = chosen->value >> 2; break;
        case 0x08: price = chosen->value >> 1; break;
        case 0x10: price = chosen->value;      break;
        case 0x20: price = chosen->value * 2;  break;
        case 0x40: price = chosen->value << 2; break;
        case 0x80: price = chosen->value << 3; break;
        default:   price = chosen->value;      break;
        }
        if (chosen->quantity > 1)
            price *= chosen->quantity;
        if (price == 0)
            price = 1;

        platinum = CurrentPlayer->platinum;
        pooled = PooledMoney;
        if (price <= platinum) {
            AddItemToPlayer(chosen, &refused);
            if (!refused) {
                CurrentPlayer->platinum -= price;
                if (chosen->quantity != 0)
                    ShowStatus(FormatText((int32_t)FmtBuysMany, (int32_t)CurrentPlayer->name, (int32_t)chosen));
                else
                    ShowStatus(FormatText((int32_t)FmtBuysOne, (int32_t)CurrentPlayer->name, (int32_t)chosen));
            }
        } else if ((int32_t)price <= pooled + platinum) {
            AddItemToPlayer(chosen, &refused);
            if (!refused) {
                CurrentPlayer->platinum = 0;
                PooledMoney -= (uint16_t)(price - platinum);
                if (chosen->quantity != 0)
                    ShowStatus(FormatText((int32_t)FmtBuysManyPooled, (int32_t)CurrentPlayer->name, (int32_t)chosen));
                else
                    ShowStatus(FormatText((int32_t)FmtBuysOnePooled, (int32_t)CurrentPlayer->name, (int32_t)chosen));
            }
        } else {
            ShowStatus((int32_t)NotEnoughMoneyText);
        }
    } while (!done);
}
