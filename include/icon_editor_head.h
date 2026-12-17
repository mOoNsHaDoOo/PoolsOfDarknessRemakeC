/* icon_editor_head.h - module m1c62c ($1C62C-$1CBA4): targets of a sweep
 * attack, default combat icon, head page of the icon editor.
 * Hand-written interface of src/icon_editor_head.c. */
#ifndef POD_ICON_EDITOR_HEAD_H
#define POD_ICON_EDITOR_HEAD_H

int8_t FindSweepTargets(struct Player *attacker, int16_t reach);
void UnusedReturn1c70c(void);
void DefaultCombatIcon(void);
void SetModifyingNewCharacter(int16_t is_new);
int8_t IsModifyingNewCharacter(void);
void DrawIconPreview(int16_t column, int16_t row);
void IconHeadDoneClick(void);
void CancelIconHeadPick(void);
void HeadGridClick(int16_t gadget, int16_t y, int16_t x);
void DrawHeadChoices(void);
void ChooseIconHead(void);

#endif
