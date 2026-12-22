/*
 * dma.c - the queue of DMA transfers to VRAM that VBlank runs (s2disasm: s2.asm
 * QueueDMATransfer, ProcessDMAQueue; REV01).
 *
 * 18 entries of seven VDP commands, a zero after the last. Every register and flag as the
 * original leaves them. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 144E-14DE).
 */
#include "objops.h"

#define VDP_Command_Buffer      W(0xDC00)
#define VDP_Command_Buffer_Slot W(0xDCFC)               /* the next entry's address; the queue's end */

#define VDP_CTRL 0xC00004u

static void put_d0(void) { mv16(A[1], lo_w(M68K.d[0])); A[1] += 2; }

/* d1 = source, d2 = destination in VRAM, d3 = length in words */
void abi_QueueDMATransfer(void)
{
    A[1] = m68k_rd32(VDP_Command_Buffer_Slot);
    cmpa_w(1, 0xDCFC);
    if (f_eq()) return;                                 /* full: the transfer is lost */
    move_w(D(0), 0x9300);                               /* the length's registers, low byte... */
    move_b(D(0), M68K.d[3]);
    put_d0();
    move_w(D(0), 0x9400);
    lsr_w(D(3), 8);
    move_b(D(0), M68K.d[3]);
    put_d0();
    move_w(D(0), 0x9500);                               /* ...and the source's, in words */
    lsr_l(D(1), 1);
    move_b(D(0), M68K.d[1]);
    put_d0();
    move_w(D(0), 0x9600);
    lsr_l(D(1), 8);
    move_b(D(0), M68K.d[1]);
    put_d0();
    move_w(D(0), 0x9700);
    lsr_l(D(1), 8);
    move_b(D(0), M68K.d[1]);
    put_d0();
    M68K.d[2] &= 0xFFFF;                                /* the destination as a VDP command */
    lsl_l(D(2), 2);
    lsr_w(D(2), 2);
    swap_l(D(2));
    M68K.d[2] |= 0x40000080u;
    mv32(A[1], M68K.d[2]);
    A[1] += 4;
    mv32(VDP_Command_Buffer_Slot, A[1]);
    cmpa_w(1, 0xDCFC);
    if (!f_eq()) mv16(A[1], 0);
}

void abi_ProcessDMAQueue(void)
{
    A[5] = VDP_CTRL;
    A[1] = VDP_Command_Buffer;
    do {
        move_w(D(0), m68k_rd16(A[1]));
        A[1] += 2;
        if (f_eq()) break;
        mv16(A[5], lo_w(M68K.d[0]));
        for (int i = 0; i < 6; i++) {
            uint16_t v = m68k_rd16(A[1]);
            A[1] += 2;
            mv16(A[5], v);
        }
        cmpa_w(1, 0xDCFC);
    } while (!f_eq());
    mv16(VDP_Command_Buffer, 0);
    mv32(VDP_Command_Buffer_Slot, VDP_Command_Buffer);
    s2_sonic_sprites_dma();                             /* MOD(sonic-sprites) */
}
