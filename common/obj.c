/*
 * obj.c - the object helpers Sonic 1 and Sonic 2 share, the same 68000 code in both ROMs
 * (s1disasm _incObj/sub DeleteObject.asm, sub ObjectFall & SpeedToPos.asm,
 * sub DisplaySprite.asm, sub FindFreeObj.asm; s2disasm DeleteObject / DeleteObject2,
 * ObjectMoveAndFall / ObjectMove, DisplaySprite / DisplaySprite2,
 * AllocateObjectAfterCurrent). What differs is in game_addrs.h: the sprite queue (the same
 * address in both) and the end of the dynamic object RAM (Sonic 1 $F000, Sonic 2 $D000).
 * FindFreeObj stays in each game (Sonic 2's counts fewer slots in two-player mode); both use
 * sc_scan_free. Bus accesses and register/flag results match the originals one for one.
 */
#include "game_addrs.h"
#include "obj.h"
#include "ccr.h"
#include "ops.h"

/* Object fields: the same offsets in both games. */
enum { obID = 0x00, obX = 0x08, obY = 0x0C, obVelX = 0x10, obVelY = 0x12, obPriority = 0x18 };
#define OBJECT_SIZE     0x40u
#define GRAVITY         0x38u
#define SPRITELAYER_SIZE 0x80u
#define SPRITELAYER_NUM  8u

/* ---- DeleteObject / DeleteChild: clear the $40 bytes at a0 / a1 ---------------- */

static void delete_at_a1(void)
{
    /* moveq #0,d1; moveq #$F,d0; loop: move.l d1,(a1)+; dbf d0 */
    M68K.d[1] = 0;
    for (unsigned i = 0; i < OBJECT_SIZE / 4; i++) {
        m68k_wr32(M68K.a[1], 0);
        M68K.a[1] += 4;
    }
    M68K.d[0] = 0x0000FFFFu; /* moveq #$F, then 16 dbf: low word ends at -1 */
    ccr_logic(0, 32);
}

void abi_DeleteObject(void)
{
    M68K.a[1] = M68K.a[0]; /* movea.l: flags untouched */
    delete_at_a1();
}

void abi_DeleteChild(void) { delete_at_a1(); }

/* ---- SpeedToPos / ObjectFall: position += velocity * 256 (16.16) ------------------ */

static void move_object(bool gravity)
{
    uint32_t a0 = M68K.a[0];
    uint32_t d2 = m68k_rd32(a0 + obX);
    uint32_t d3 = m68k_rd32(a0 + obY);
    uint32_t d0 = sext_w(m68k_rd16(a0 + obVelX)) << 8;
    d2 += d0;
    uint16_t vy = m68k_rd16(a0 + obVelY);
    if (gravity) M68K_RMW16(a0 + obVelY, v + GRAVITY); /* addi.w #gravity,obVelY(a0) */
    d0 = sext_w(vy) << 8;
    uint32_t y = d3;
    d3 += d0;
    m68k_wr32(a0 + obX, d2);
    m68k_wr32(a0 + obY, d3);
    M68K.d[0] = d0;
    M68K.d[2] = d2;
    M68K.d[3] = d3;
    ccr_add(y, d0, 32);   /* X from the last add.l */
    ccr_logic(d3, 32);    /* move.l d3,obY(a0) */
}

void abi_ObjectFall(void) { move_object(true); }
void abi_SpeedToPos(void) { move_object(false); }

/* ---- DisplaySprite / DisplaySprite2: queue the object in its priority layer --------- */

/* obj: the object's address register; q: the register that receives the queue pointer. */
static void display(int obj, int q)
{
    uint32_t a = sext_w(GA_SPRITE_QUEUE & 0xFFFF);           /* lea (v_spritequeue).w */
    uint16_t prio = m68k_rd16(M68K.a[obj] + obPriority);
    uint32_t off = (uint32_t)(prio >> 1) & (SPRITELAYER_SIZE * (SPRITELAYER_NUM - 1));
    M68K.d[0] = set_w(M68K.d[0], off);
    a += sext_w(off);
    uint16_t count = m68k_rd16(a);                             /* cmpi.w #$7E,(a1) */
    ccr_cmp(count, SPRITELAYER_SIZE - 2, 16);
    if (count >= SPRITELAYER_SIZE - 2) {                       /* bhs.s .return */
        M68K.a[q] = a;
        return;
    }
    uint16_t v = m68k_rd16(a);                                 /* addq.w #2,(a1): read... */
    m68k_wr16(a, (uint16_t)(v + 2));                           /* ...and write back       */
    ccr_add(v, 2, 16);                                         /* X from addq             */
    M68K.a[q] = a + sext_w(m68k_rd16(a));                      /* adda.w (a1),a1          */
    uint16_t self = (uint16_t)M68K.a[obj];
    m68k_wr16(M68K.a[q], self);                                /* move.w a0,(a1) */
    ccr_logic(self, 16);
}

void abi_DisplaySprite(void)  { display(0, 1); }
void abi_DisplaySprite2(void) { display(1, 2); }

/* ---- FindFreeObj / FindNextFreeObj: a1 = first free slot, Z set if found ----------- */

void sc_scan_free(uint16_t count)
{
    for (;;) {
        uint8_t id = m68k_rd8(M68K.a[1] + obID);               /* tst.b obID(a1) */
        ccr_logic(id, 8);
        if (id == 0) break;                                    /* beq: found */
        M68K.a[1] += OBJECT_SIZE;                              /* lea object_size(a1),a1 */
        count = (uint16_t)(count - 1);                         /* dbf d0 */
        if (count == 0xFFFF) break;
    }
    M68K.d[0] = set_w(M68K.d[0], count);
}

void abi_FindNextFreeObj(void)
{
    M68K.a[1] = M68K.a[0];
    uint16_t d0 = (uint16_t)((GA_OBJ_DYN_END & 0xFFFF) - (M68K.a[0] & 0xFFFF)); /* sub.w a0,d0 */
    d0 >>= 6;                                                  /* lsr.w #6,d0 */
    uint16_t before = d0;
    d0 = (uint16_t)(d0 - 1);                                   /* subq.w #1,d0 */
    ccr_sub(before, 1, 16);
    if (before == 0) {                                         /* bcs.s NFree_Found */
        M68K.d[0] = set_w(M68K.d[0], d0);
        return;
    }
    sc_scan_free(d0);
}
