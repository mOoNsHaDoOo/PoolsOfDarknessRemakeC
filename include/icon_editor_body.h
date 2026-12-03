/* icon_editor_body.h - module m1cba4 ($1CBA4-$1CEF4): body page of the
 * icon editor.
 * Hand-written interface of src/icon_editor_body.c. */
#ifndef POD_ICON_EDITOR_BODY_H
#define POD_ICON_EDITOR_BODY_H

void IconEditorBodyTextEnd(void);       /* assembler: the end of a text, not code */
void IconBodyDoneClick(void);
void CancelIconBodyPick(void);
void BodyGridClick(int16_t gadget, int16_t x, int16_t y);
void DrawBodyChoices(void);
void ChooseIconBody(void);

#endif
