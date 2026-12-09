/* menu_bar.h - module m38396 ($38396-$38CEC): the menu bar (prompt, word
 * buttons, key filters), the party list gadget, "Press Return", text line
 * lists.  Hand-written interface of src/menu_bar.c. */
#ifndef POD_MENU_BAR_H
#define POD_MENU_BAR_H

/* MenuMode: which menu is waiting (set by the menu functions) */
#define MODE_CHOOSE_CHAR 7      /* choosing a member (ChosenPlayer) */
#define MODE_TREASURE    0x0c
#define MODE_PARTY_ORDER 0x0d

void WaitPressReturn(void);
void PressReturnMenu(int16_t key);
void MenuAlloc(int16_t count, TextLine **list);
void MenuFree(TextLine **list);
int32_t MenuBarKeyFilter(int16_t gadget, int16_t key);
int32_t MenuBarEscKeyFilter(int16_t gadget, int16_t key);
int16_t SplitMenuWords(char *text, char **words);
void AddMenuWordGadgets(int16_t x, int16_t count, char **words);
void AddMenuBarGadgets(int16_t count, char **words, char *prompt, int16_t all_keys, int16_t show);
void TargetMapClickHandler(int16_t gadget, int16_t mouse_x, int16_t mouse_y);
void PartyListClickCurrent(int16_t gadget, int16_t mouse_x, int16_t mouse_y);
void PartyListClickChosen(int16_t gadget, int16_t mouse_x, int16_t mouse_y);
void AddPartyListGadget(int16_t x, int16_t y);
void InvalidateMenuBar(void);
int16_t PrepareMenuBar(char *hotkey_text, char **words, char *prompt, uint8_t *all_keys);
void SetMenuWordCount(int16_t count);
int16_t MenuWordCount(void);
void BuildMenuHotkeys(char *text);

#endif
