/* explore_menu.h - module m3c81c ($3C81C-$3CFC4): steps in an area and on
 * the overland map, the exploring menu.
 * Hand-written interface of src/explore_menu.c. */
#ifndef POD_EXPLORE_MENU_H
#define POD_EXPLORE_MENU_H

/* entries of the exploring menu (the answer of ExploreMenu) */
enum { EXPLORE_MOVE, EXPLORE_AREA, EXPLORE_CAST, EXPLORE_VIEW, EXPLORE_ENCAMP,
       EXPLORE_SEARCH, EXPLORE_LOOK };

void ExploreMenuStub(void);
void MoveForward(void);
void WalkForward(void);
void MoveOverland(void);               /* assembler (see the .c file) */
int8_t ExploreMenu(void);
void DoMoveForward(void);

#endif
