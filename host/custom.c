/* custom.c - the custom chips and CIA A of the Amiga on the host: fake
 * registers in memory (pod_custom.h, CUSTOM_ADDR and CIAA_ADDR).
 *
 * Phase 1: the game writes them and reads back what it wrote (0: the
 * blitter is never busy).  Phase 2 gives them their effect: the blitter
 * (BLTSIZE starts the blit on the planes in memory), the beam position
 * (VHPOSR, which the sound driver waits on), DMACON and the audio
 * registers.
 */
#include "host.h"
#include "pod_custom.h"

uint32_t HostCustomRegs[0x80];          /* $DFF000-$DFF1FF */
uint8_t HostCiaaRegs[0x10];             /* $BFE001 + $100 * n */
