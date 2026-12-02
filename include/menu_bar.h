/* menu_bar.h - module m38396 ($38396-$38CEC): the menu bar (prompt, word
 * buttons, key filters), the party list gadget, "Press Return", text line
 * lists.  Hand-written interface of src/menu_bar.c. */
#ifndef POD_MENU_BAR_H
#define POD_MENU_BAR_H

void WaitPressReturn(void);
void PressReturnMenu(int16_t key);
void MenuAlloc(int16_t count, uint8_t *list);
void MenuFree(uint8_t *list);
int32_t MenuBarKeyFilter(int16_t gadget, int16_t key);
int32_t MenuBarEscKeyFilter(int16_t gadget, int16_t key);
int16_t SplitMenuWords(uint8_t *text, uint8_t *words);
void AddMenuWordGadgets(int16_t x, int16_t count, uint8_t *words);
void AddMenuBarGadgets(int16_t count, uint8_t *words, uint8_t *prompt, int16_t all_keys, int16_t show);
void TargetMapClickHandler(int16_t gadget, int16_t mouse_x, int16_t mouse_y);
void PartyListClickCurrent(int16_t gadget, int16_t mouse_x, int16_t mouse_y);
void PartyListClickChosen(int16_t gadget, int16_t mouse_x, int16_t mouse_y);
void AddPartyListGadget(int16_t x, int16_t y);
void InvalidateMenuBar(void);
int16_t PrepareMenuBar(int32_t hotkey_text, uint8_t *words, uint8_t *prompt, uint8_t *all_keys);
void SetMenuWordCount(int16_t count);
int16_t MenuWordCount(void);
void BuildMenuHotkeys(uint8_t *text);

#endif
