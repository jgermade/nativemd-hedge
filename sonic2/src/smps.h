/* smps.h - the sound driver (smps.c): its two entries, for z80prog.c. */
#ifndef SONIC2_SMPS_H
#define SONIC2_SMPS_H

void smps_run(void);                                    /* 0000: never returns */
void smps_interrupt(void);                              /* 0038 */

#endif
