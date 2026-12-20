/* sasc_startup.h - module m5A2DA ($5A2DA-$5A4CE): closing of the console
 * requests, the virtual coordinates of the screen and the program entry
 * of the Lattice runtime (small data base in A4).  Hand-written interface
 * of src/sasc_startup.c. */
#ifndef POD_SASC_STARTUP_H
#define POD_SASC_STARTUP_H

/* virtual coordinates: VIRTUAL_ORIGIN + n is n units of two pixels from the
 * screen corner (VirtualToPixel), or from a position (VirtualOffsetToPixel);
 * smaller values are pixels.  The screen is 200 pixels high (100 units,
 * up to $1FA4) and 320 wide (160 units, up to $1FE0).
 * Convention of the whole interface code: a position is given as the row
 * (y, vertical) first and then the column (x, horizontal), as the engine
 * does (PlotPixel, FillRect, DrawResourcePicture, the mouse positions,
 * Gadget.top/.left); a rectangle as top, left, bottom, right. */
#define VIRTUAL_ORIGIN   8000

/* CursorOff2Tail [$5A2DA] (in assembler): not code.  These four bytes are
 * the end of the string StrCursorOffWin0 ("\x9b" "0 p"), which starts in the
 * last byte of module m59B56; the disassembly took them for a function
 * that falls into CloseConsole.  They stay in asm/m5a2da.asm so that the
 * string stays whole (the two modules are linked one after the other). */

void CloseConsole(void);
void ConsoleWrite(void *request, char *data, int16_t length);
void VirtualToPixel(int16_t y, int16_t x, int16_t *pixel_y, int16_t *pixel_x);
void VirtualDistance(int16_t origin_y, int16_t origin_x, int16_t y, int16_t x, int16_t *half_dy,
                     int16_t *half_dx);
void VirtualOffsetToPixel(int16_t origin_y, int16_t origin_x, int16_t dy, int16_t dx,
                          int16_t *pixel_y, int16_t *pixel_x);

/* CallSavingA4 [$5A44A] (in assembler): pushes A4 under the return
 * address and loads the program's A4 (GetA4) before going back to the
 * caller; used to enter the program from an interrupt.  It moves the
 * caller's return address and sets a register the C calling convention
 * preserves, so it cannot be a C function. */
void CallSavingA4(void);

/* ReturnRestoringA4 [$5A456] (in assembler, unreferenced): the opposite of
 * CallSavingA4, pops the saved A4 from under the return address. */
void ReturnRestoringA4(void);

/* CStartup [$5A45C] (in assembler): the entry of the Lattice runtime.
 * Loads A4, clears the BSS, saves the stack pointer (the exit code goes
 * back to it), resets the FPU in supervisor mode when there is one, opens
 * dos.library (an Alert if it fails) and calls RuntimeMain with the
 * command line DOS gives in D0/A0.  It runs before A4 and the stack frame
 * of a C function exist. */
void CStartup(void);

#endif
