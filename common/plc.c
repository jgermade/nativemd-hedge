/*
 * plc.c - the pattern load cues Sonic 1 and Sonic 2 share (s1disasm: sonic.asm AddPLC ..
 * QuickPLC; s2disasm: LoadPLC .. RunPLC_ROM): the PLC queue decompresses Nemesis art a few
 * tiles per frame from VBlank. The same 68000 code in both ROMs but for ArtLoadCues' address,
 * a pc-relative lea (plus a nop) where Sonic 1 has an absolute one, and the tiles per frame
 * of the long variant (Sonic 1's ProcessPLC_9Tiles: 9; Sonic 2's ProcessDPLC: 6); Sonic 2's
 * names: LoadPLC (AddPLC), LoadPLC2 (NewPLC), RunPLC_RAM (RunPLC), ProcessDPLC /
 * ProcessDPLC2 (the frame variants), RunPLC_ROM (QuickPLC). Each game's game_addrs.h has the
 * addresses, and Sonic 1's FixBugs mods (GA_FIXBUGS, GA_PLC_SKIP), which Sonic 2 lacks.
 *
 * The registers are the original's throughout; bus accesses as the original, one for one.
 */
#include "game_addrs.h"
#include "decomp.h"
#include "plc.h"
#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define VDP_CTRL 0xC00004u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void or_w(uint32_t *d, uint32_t s) { move_w(d, lo_w(*d) | lo_w(s)); }
static uint8_t rd8_inc(uint32_t *a) { uint8_t v = m68k_rd8(*a); *a += 1; return v; }
/* SUBQ / ADDQ / ADDA.W to an address register: the whole register, no flags. */
static void adda(int n, int32_t v) { M68K.a[n] += (uint32_t)v; }

enum { plc_slot_size = 6, plc_slots = 16, tile_size = 0x20 };
#define PLC_BUF  GA_PLC_BUFFER
#define PLC_DEST (GA_PLC_BUFFER + 4)          /* the slot's VRAM address */
/* The decompression state (v_plc_* / Plc_*): the same offsets in both games. */
#define PLC_PTRNEMCODE         (GA_PLC_BUFFER + 0x60)
#define PLC_REPEATCOUNT        (GA_PLC_BUFFER + 0x64)
#define PLC_PALETTEINDEX       (GA_PLC_BUFFER + 0x68)
#define PLC_PREVIOUSROW        (GA_PLC_BUFFER + 0x6C)
#define PLC_DATAWORD           (GA_PLC_BUFFER + 0x70)
#define PLC_SHIFTVALUE         (GA_PLC_BUFFER + 0x74)
#define PLC_PATTERNSLEFT       (GA_PLC_BUFFER + 0x78)
#define PLC_FRAMEPATTERNSLEFT  (GA_PLC_BUFFER + 0x7A)

/* a1 = the PLC list d0 points to (ArtLoadCues). */
static void plc_list(void)
{
    A(1) = GA_ART_LOAD_CUES;                              /* lea (ArtLoadCues).l,a1 */
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(A(1) + sext_w(M68K.d[0])));
    A(1) += sext_w(M68K.d[0]);                          /* lea (a1,d0.w),a1 */
}
/* Copy the list's entries (art address, VRAM address) to a2. */
static void plc_copy(void)
{
    uint32_t list = A(1);
    move_w(D(0), m68k_rd16(A(1)));                      /* size of the list */
    A(1) += 2;
    if (flag(M68K_SR_N)) return;                        /* bmi.s .return */
    do {
        if (GA_PLC_SKIP(list, m68k_rd32(A(1)))) {       /* MOD(fixbugs): an entry the FixBugs */
            A(1) += 6;                                  /* list lacks */
            continue;
        }
        uint32_t v = m68k_rd32(A(1));                   /* move.l (a1)+,(a2)+ */
        A(1) += 4;
        m68k_wr32(A(2), v);
        ccr_logic(v, 32);
        A(2) += 4;
        uint16_t w = m68k_rd16(A(1));                   /* move.w (a1)+,(a2)+ */
        A(1) += 2;
        m68k_wr16(A(2), w);
        ccr_logic(w, 16);
        A(2) += 2;
    } while (dbf(0));
}

static void clear_plc(void)
{
    A(2) = sext_w(PLC_BUF & 0xFFFF);                    /* lea (v_plc_buffer).w,a2 */
    moveq(D(0), (0x80 / 4) - 1);                        /* v_plc_buffer .. v_plc_buffer_end */
    do {
        m68k_clr32(A(2));
        ccr_logic(0, 32);
        A(2) += 4;
    } while (dbf(0));
}

void abi_ClearPLC(void) { clear_plc(); }

void abi_AddPLC(void)
{
    uint32_t a1 = A(1), a2 = A(2);
    plc_list();
    A(2) = sext_w(PLC_BUF & 0xFFFF);
    for (;;) {                                          /* .findspace */
        ccr_logic(m68k_rd32(A(2)), 32);
        if (flag(M68K_SR_Z)) break;
        A(2) += plc_slot_size;                          /* addq.w #plc_slot_size,a2 */
    }
    plc_copy();
    A(1) = a1;
    A(2) = a2;
}

void abi_NewPLC(void)
{
    uint32_t a1 = A(1), a2 = A(2);
    plc_list();
    clear_plc();
    A(2) = sext_w(PLC_BUF & 0xFFFF);
    plc_copy();
    A(1) = a1;
    A(2) = a2;
}

static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

void abi_RunPLC(void)
{
    ccr_logic(m68k_rd32(PLC_BUF), 32);                  /* any entries left? */
    if (flag(M68K_SR_Z)) return;
    ccr_logic(m68k_rd16(PLC_PATTERNSLEFT), 16);         /* already decompressing? */
    if (!flag(M68K_SR_Z)) return;
    A(0) = m68k_rd32(PLC_BUF);                          /* movea.l (v_plc_buffer).w,a0 */
    A(3) = Nem_WriteRowToVDP;
    A(1) = sext_w(GA_NGFX_BUFFER & 0xFFFF);
    move_w(D(2), m68k_rd16(A(0)));                      /* number of tiles */
    A(0) += 2;
    if (flag(M68K_SR_N)) adda(3, Nem_WriteRowToVDP_XOR - Nem_WriteRowToVDP);
    and_w(D(2), 0x7FFF);
    if (!GA_FIXBUGS)                                    /* MOD(fixbugs): saved last */
        m68k_wr16(PLC_PATTERNSLEFT, lo_w(M68K.d[2])); /* FixBugs = 0: saved before the table */
    ccr_logic(M68K.d[2], 16);
    sc_nem_build_code_table();
    move_b(D(5), rd8_inc(&A(0)));
    asl_w_reg(D(5), 8);
    move_b(D(5), rd8_inc(&A(0)));
    moveq(D(6), 0x10);
    moveq(D(0), 0);
    wr32_flags(PLC_BUF, A(0));
    wr32_flags(PLC_PTRNEMCODE, A(3));
    wr32_flags(PLC_REPEATCOUNT, M68K.d[0]);
    wr32_flags(PLC_PALETTEINDEX, M68K.d[0]);
    wr32_flags(PLC_PREVIOUSROW, M68K.d[0]);
    wr32_flags(PLC_DATAWORD, M68K.d[5]);
    wr32_flags(PLC_SHIFTVALUE, M68K.d[6]);
    if (GA_FIXBUGS) m68k_wr16(PLC_PATTERNSLEFT, lo_w(M68K.d[2]));   /* MOD(fixbugs) */
}

/* ProcessPLC: d0 = the VRAM address of this frame's tiles. */
static void process_plc(void)
{
    A(4) = VDP_CTRL;                                    /* lea (vdp_control_port).l,a4 */
    lsl_l(D(0), 2);
    lsr_w(D(0), 2);
    or_w(D(0), 0x4000);
    swap_l(D(0));
    wr32_flags(A(4), M68K.d[0]);                        /* VRAM write address */
    adda(4, -4);                                        /* the data port */
    A(0) = m68k_rd32(PLC_BUF);                          /* movea: no flags */
    A(3) = m68k_rd32(PLC_PTRNEMCODE);
    move_l(D(0), m68k_rd32(PLC_REPEATCOUNT));
    move_l(D(1), m68k_rd32(PLC_PALETTEINDEX));
    move_l(D(2), m68k_rd32(PLC_PREVIOUSROW));
    move_l(D(5), m68k_rd32(PLC_DATAWORD));
    move_l(D(6), m68k_rd32(PLC_SHIFTVALUE));
    A(1) = sext_w(GA_NGFX_BUFFER & 0xFFFF);
    for (;;) {
        A(5) = 8;                                       /* movea.w #8,a5: one tile */
        sc_nem_process(true);                              /* bsr.w NemPCD_NewRow */
        sub_m16(PLC_PATTERNSLEFT, 1);
        if (flag(M68K_SR_Z)) {                          /* ProcessPLC_ShiftCue */
            A(0) = sext_w(PLC_BUF & 0xFFFF);
            moveq(D(0), (plc_slot_size * (plc_slots - 1)) / 4 - 1);
            do {
                uint32_t v = m68k_rd32(A(0) + plc_slot_size);
                wr32_flags(A(0), v);
                A(0) += 4;
            } while (dbf(0));
            if (GA_FIXBUGS) {                           /* MOD(fixbugs): the last slot popped */
                if ((plc_slot_size * (plc_slots - 1)) & 2) m68k_wr16(A(0), m68k_rd16(A(0) + plc_slot_size));
                m68k_wr32(PLC_BUF + plc_slot_size * (plc_slots - 1), 0);
                ccr_logic(0, 32);
            }
            return;
        }
        sub_m16(PLC_FRAMEPATTERNSLEFT, 1);
        if (flag(M68K_SR_Z)) break;
    }
    wr32_flags(PLC_BUF, A(0));
    wr32_flags(PLC_PTRNEMCODE, A(3));
    wr32_flags(PLC_REPEATCOUNT, M68K.d[0]);
    wr32_flags(PLC_PALETTEINDEX, M68K.d[1]);
    wr32_flags(PLC_PREVIOUSROW, M68K.d[2]);
    wr32_flags(PLC_DATAWORD, M68K.d[5]);
    wr32_flags(PLC_SHIFTVALUE, M68K.d[6]);
}

static void process_plc_tiles(uint16_t tiles)
{
    ccr_logic(m68k_rd16(PLC_PATTERNSLEFT), 16);         /* decompressing? */
    if (flag(M68K_SR_Z)) return;
    m68k_wr16(PLC_FRAMEPATTERNSLEFT, tiles);
    ccr_logic(tiles, 16);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(PLC_DEST));
    add_m16(PLC_DEST, (uint16_t)(tiles * tile_size));
    process_plc();
}

void abi_ProcessPLC_Frame(void) { process_plc_tiles(GA_PLC_FRAME_TILES); }
void abi_ProcessPLC_3Tiles(void) { process_plc_tiles(3); }

void abi_QuickPLC(void)
{
    plc_list();
    move_w(D(1), m68k_rd16(A(1)));                      /* size of the list */
    A(1) += 2;
    do {
        A(0) = m68k_rd32(A(1));                         /* movea.l (a1)+,a0 */
        A(1) += 4;
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(A(1)));                  /* VRAM address */
        A(1) += 2;
        lsl_l(D(0), 2);
        lsr_w(D(0), 2);
        or_w(D(0), 0x4000);
        swap_l(D(0));
        wr32_flags(VDP_CTRL, M68K.d[0]);
        abi_NemDec();
    } while (dbf(1));
}
