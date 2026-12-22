/* collide.h - the level collision probes Sonic 1 and Sonic 2 share (collide.c). */
#ifndef COMMON_COLLIDE_H
#define COMMON_COLLIDE_H

void abi_FindFloor(void);
void abi_FindFloor2(void);
void abi_FindWall(void);
void abi_FindWall2(void);
void abi_RingFindFloor(void);       /* Sonic 2 only: Ring_FindFloor */

#endif
