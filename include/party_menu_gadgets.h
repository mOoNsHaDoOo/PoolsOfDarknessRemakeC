/* party_menu_gadgets.h - module m278cc ($278CC-$27C40): the party menu.
 * Hand-written interface of src/party_menu_gadgets.c. */
#ifndef POD_PARTY_MENU_GADGETS_H
#define POD_PARTY_MENU_GADGETS_H

int16_t PartyMenuGadgets(void);

/* buttons of the party menu (numbers returned by PartyMenuGadgets) */
enum { PM_CREATE, PM_DELETE, PM_MODIFY, PM_TRAIN, PM_CHANGE_CLASS, PM_VIEW, PM_ADD,
       PM_REMOVE, PM_LOAD, PM_SAVE, PM_BEGIN, PM_EXIT, PM_BUTTONS };

#endif
