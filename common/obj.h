/* obj.h - the object helpers Sonic 1 and Sonic 2 share (obj.c). */
#ifndef COMMON_OBJ_H
#define COMMON_OBJ_H

#include <stdint.h>

void abi_DeleteObject(void);
void abi_DeleteChild(void);         /* Sonic 2: DeleteObject2 */
void abi_ObjectFall(void);          /* Sonic 2: ObjectMoveAndFall */
void abi_SpeedToPos(void);          /* Sonic 2: ObjectMove */
void abi_DisplaySprite(void);
void abi_DisplaySprite2(void);
void abi_FindNextFreeObj(void);     /* Sonic 2: AllocateObjectAfterCurrent */
/* The free-slot loop from a1 (tst.b id(a1); lea $40(a1); dbf d0): count = d0.w. */
void sc_scan_free(uint16_t count);

#endif
