/*
 * titlecard.c - Sonic 2's object 34: the level title card (s2disasm Obj34; REV01,
 * fixBugs = 0). Init (the six title card objects from Obj34_TitleCardData, the scroll
 * factors, the horizontal scroll buffer cleared), the background's, the yellow and red
 * parts' VRAM destinations coming in and going out (one or two players), the zone name,
 * "ZONE" and the act number sliding in (none in SCZ, WFZ and DEZ; MTZ3's "3"), the wait and
 * the slide out, then the standard water and the zone's animals' PLCs.
 *
 * Every register and flag as the original leaves them; the data are read from the ROM like
 * the original. Obj34_Wait's `addq.w #4,sp` (back to Obj34's caller) is a C return; the
 * saves around DeformBgLayer are kept in C locals (the contract leaves the stack range
 * out). Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 13C48-13F74).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define Current_Act             W(0xFE11)
#define Two_player_mode_w       W(0xFFD8)
#define Vscroll_Factor_FG       W(0xF616)
#define Vscroll_Factor_P2_FG    W(0xF61E)
#define TitleCard_Bottom_loc    W(0xB1B4)   /* TitleCard_Bottom+titlecard_location */
#define TitleCard_ZoneName      W(0xB080)
#define Horiz_Scroll_Buf        W(0xE000)

#define Obj34_Index             0x013C56u
#define Obj34_TitleCardData     0x013CD4u
#define MapUnc_TitleCards       0x0147BAu
#define Animal_PLCTable         0x013F62u
#define JmpTo3_LoadPLC          0x0158F4u

enum { o_id = 0x00, o_render_flags = 0x01, o_mappings = 0x04, o_x_pixel = 0x08, o_y_pixel = 0x0A,
       o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_anim_frame_duration = 0x1E,
       o_routine = 0x24, o_x_target = 0x30, o_x_source = 0x32, o_location = 0x34,
       o_vram_dest = 0x36, o_vram_dest_2P = 0x38, o_split_point = 0x3A };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n) { uint16_t c = (uint16_t)(lo_w(M68K.d[n]) - 1); M68K.d[n] = set_w(M68K.d[n], c); return c != 0xFFFF; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr16(uint32_t a) { (void)m68k_rd16(a); mv16(a, 0); }   /* clr: read, then write */
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool bhi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }
/* Scc to a data register's low byte / to memory: no flags */
static void scc_d(int n, bool c) { M68K.d[n] = set_b(M68K.d[n], c ? 0xFF : 0x00); }

static void delete_obj(void) { jump_routine(S2_DeleteObject); }

/* Obj34_Wait: false while the countdown runs (back to Obj34's caller) */
static bool wait(void)
{
    subi_m8(A[0] + o_anim_frame_duration, 1);
    if (!flag(M68K_SR_Z)) return false;
    mv8(A[0] + o_anim_frame_duration, 1);
    return true;
}

/* d0 = the speed; towards (or back from) the x at off; past $200: not displayed.
 * at_end(): what the original does once there (display, or the WaitAndGoAway end). */
static void slide(uint32_t off, int8_t speed, bool display_at_end, void (*gone)(void))
{
    uint32_t a0 = A[0];
    moveq(D(0), speed);
    move_w(D(1), m68k_rd16(a0 + o_x_pixel));
    cmp_w(M68K.d[1], m68k_rd16(a0 + off));
    if (flag(M68K_SR_Z)) {
        if (display_at_end) jump_routine(S2_DisplaySprite);
        else if (gone) gone();
        return;
    }
    if (!bhi()) neg_w(D(0));
    sub_m16(a0 + o_x_pixel, lo_w(M68K.d[0]));
    cmp_w(m68k_rd16(a0 + o_x_pixel), 0x200);
    if (bhi()) { if (gone) gone(); return; }
    jump_routine(S2_DisplaySprite);
}

static void move_towards_target(void) { slide(o_x_target, 0x10, true, NULL); }

/* Obj34_MoveTowardsTargetPosition: also the results screens' */
void abi_Obj34_MoveTowardsTargetPosition(void) { move_towards_target(); }

/* the yellow part's destinations: d0 = location*2, d1 = $500 (two players) or $A00 */
static void bottom_dest(void)
{
    uint32_t a0 = A[0];
    add_w(D(0), M68K.d[0]);
    move_w(D(1), 0x500);
    uint16_t two = tst16(Two_player_mode_w);
    scc_d(6, two != 0);
    if (!two) add_w(D(1), M68K.d[1]);
    move_w(D(2), 0xC000);
    add_w(D(2), M68K.d[0]);
    add_w(D(2), M68K.d[1]);
    mv16(a0 + o_vram_dest, lo_w(M68K.d[2]));
    ccr_logic(lo_b(M68K.d[6]), 8);                      /* tst.b d6 */
    if (lo_b(M68K.d[6])) {
        add_w(D(1), 0xA000);
        add_w(D(1), M68K.d[0]);
        mv16(a0 + o_vram_dest_2P, lo_w(M68K.d[1]));
    }
}

static void init(void)
{
    A[1] = A[0];
    A[2] = Obj34_TitleCardData;
    moveq(D(1), 5);
    do {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x34);
        mv8(a1 + o_routine, m68k_rd8(A[2])); A[2] += 1;
        mv32(a1 + o_mappings, MapUnc_TitleCards);
        mv8(a1 + o_mapping_frame, m68k_rd8(A[2])); A[2] += 1;
        mv8(a1 + o_width_pixels, m68k_rd8(A[2])); A[2] += 1;
        mv8(a1 + o_anim_frame_duration, m68k_rd8(A[2])); A[2] += 1;
        mv16(a1 + o_x_pixel, m68k_rd16(A[2]));
        mv16(a1 + o_x_source, m68k_rd16(A[2])); A[2] += 2;
        mv16(a1 + o_x_target, m68k_rd16(A[2])); A[2] += 2;
        mv16(a1 + o_y_pixel, m68k_rd16(A[2])); A[2] += 2;
        mv8(a1 + o_render_flags, 0);
        A[1] += 0x40;
    } while (dbf(1));
    mv16(TitleCard_Bottom_loc, 0x26);
    clr16(Vscroll_Factor_FG);
    mv16(Vscroll_Factor_P2_FG, 0xFF20);
    A[1] = Horiz_Scroll_Buf;                            /* clearRAM */
    moveq(D(0), 0);
    move_w(D(1), 0xFF);
    do {
        mv32(A[1], M68K.d[0]);
        A[1] += 4;
    } while (dbf(1));
}

static void background_in(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0x10);
    moveq(D(1), 8);
    uint16_t two = tst16(Two_player_mode_w);
    scc_d(6, two != 0);
    if (two) { moveq(D(0), 0x20); moveq(D(1), 7); }
    move_w(D(2), m68k_rd16(a0 + o_location));
    cmp_w(M68K.d[2], M68K.d[0]);
    if (flag(M68K_SR_Z)) return;
    lsl_w(D(2), M68K.d[1] & 63);
    move_w(D(0), 0xC000);
    add_w(D(0), M68K.d[2]);
    mv16(a0 + o_vram_dest, lo_w(M68K.d[0]));
    ccr_logic(lo_b(M68K.d[6]), 8);
    if (lo_b(M68K.d[6])) {
        add_w(D(2), 0xA000);
        mv16(a0 + o_vram_dest_2P, lo_w(M68K.d[2]));
    }
    add_m16(a0 + o_location, 1);
}

static void bottom_part_in(void)
{
    if (!wait()) return;
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_location));
    if (flag(M68K_SR_N)) { move_towards_target(); return; }
    bottom_dest();
    sub_m16(a0 + o_location, 2);
    mv16(a0 + o_split_point, m68k_rd16(a0 + o_location));
    cmp_w(m68k_rd16(a0 + o_location), 6);
    m68k_wr8(a0 + o_location, flag(M68K_SR_Z) ? 0xFF : 0x00);   /* seq */
    move_towards_target();
}

static void left_part_in(void)
{
    if (!wait()) return;
    uint32_t a0 = A[0];
    if (tst16(a0 + o_location) & 0x8000) { move_towards_target(); return; }
    mv16(a0 + o_vram_dest, 0xC000);
    if (tst16(Two_player_mode_w)) mv16(a0 + o_vram_dest_2P, 0xA000);
    add_m16(a0 + o_location, 2);
    mv16(a0 + o_split_point, m68k_rd16(a0 + o_location));
    cmp_w(m68k_rd16(a0 + o_location), 0x0E);
    m68k_wr8(a0 + o_location, flag(M68K_SR_Z) ? 0xFF : 0x00);
    move_towards_target();
}

static void zone_name(void)
{
    if (!wait()) return;
    mv8(A[0] + o_mapping_frame, m68k_rd8(Current_Zone));
    move_towards_target();
}

static void zone_word(void)
{
    if (!wait()) return;
    move_towards_target();
}

static void act_number(void)
{
    if (!wait()) return;
    move_b(D(0), m68k_rd8(Current_Zone));
    cmp_b(M68K.d[0], 0x10);                             /* SCZ */
    if (flag(M68K_SR_Z)) { delete_obj(); return; }
    cmp_b(M68K.d[0], 0x06);                             /* WFZ */
    if (flag(M68K_SR_Z)) { delete_obj(); return; }
    cmp_b(M68K.d[0], 0x0E);                             /* DEZ */
    if (flag(M68K_SR_Z)) { delete_obj(); return; }
    move_b(D(1), m68k_rd8(Current_Act));
    add_b(D(1), 0x12);
    cmp_b(M68K.d[0], 0x05);                             /* MTZ3 */
    if (flag(M68K_SR_Z)) moveq(D(1), 0x14);
    mv8(A[0] + o_mapping_frame, lo_b(M68K.d[1]));
    move_towards_target();
}

static void slide_back(void) { slide(o_x_source, 0x20, false, NULL); }

static void left_part_out(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_location));
    if (flag(M68K_SR_N)) {
        mv8(a0 - 0x1C, 0x10);                           /* the bottom part: going out */
        clr16(a0 - 0x0C);
        delete_obj();
        return;
    }
    add_w(D(0), M68K.d[0]);
    mv16(a0 + o_vram_dest, 0xC000);
    add_m16(a0 + o_vram_dest, lo_w(M68K.d[0]));
    if (tst16(Two_player_mode_w)) {
        mv16(a0 + o_vram_dest_2P, 0xA000);
        add_m16(a0 + o_vram_dest_2P, lo_w(M68K.d[0]));
    }
    sub_m16(a0 + o_location, 4);
    cmp_w(m68k_rd16(a0 + o_location), 0xFFFE);
    if (flag(M68K_SR_Z)) clr16(a0 + o_location);
    slide_back();
}

static void bottom_part_out(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_location));
    cmp_w(M68K.d[0], 0x28);
    if (flag(M68K_SR_Z)) {
        mv8(a0 - 0x1C, 0x12);                           /* the background: going out */
        delete_obj();
        return;
    }
    bottom_dest();
    add_m16(a0 + o_location, 4);
    slide_back();
}

static void background_out(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_location));
    sub_w(D(0), 0x20);
    cmp_w(M68K.d[0], 0xFFD0);
    if (flag(M68K_SR_Z)) { delete_obj(); return; }
    mv16(a0 + o_location, lo_w(M68K.d[0]));
    mv16(a0 + o_vram_dest, lo_w(M68K.d[0]));
}

static void background_out_init(void)
{
    uint32_t saved_a0 = A[0], saved_d7 = M68K.d[7];    /* move.l a0 / d7,-(sp) */
    call_routine(S2_DeformBgLayer);
    M68K.d[7] = saved_d7;                               /* move.l (sp)+,d7 */
    ccr_logic(saved_d7, 32);
    A[0] = saved_a0;                                    /* movea.l (sp)+,a0 */
    addi_m8(A[0] + o_routine, 2);
    mv16(A[0] + o_location, 0xF0);
    background_out();
}

/* Obj34_LoadStandardWaterAndAnimalArt: the zone name's last frame loads the PLCs */
static void load_art(void)
{
    ccr_cmp(A[0], TitleCard_ZoneName, 32);              /* cmpa.w #TitleCard_ZoneName,a0 */
    if (flag(M68K_SR_Z)) {
        moveq(D(0), 2);                                 /* PLCID_StdWtr */
        call_routine(JmpTo3_LoadPLC);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(Current_Zone));
        move_b(D(0), m68k_rd8(Animal_PLCTable + sext_w(lo_w(M68K.d[0]))));
        call_routine(JmpTo3_LoadPLC);
    }
    delete_obj();
}

static void wait_and_go_away(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_anim_frame_duration)) {
        sub_m16(a0 + o_anim_frame_duration, 1);
        jump_routine(S2_DisplaySprite);
        return;
    }
    slide(o_x_source, 0x20, false, load_art);
}

void abi_Obj34(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj34_Index + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = Obj34_Index + sext_w(lo_w(M68K.d[1]));
    switch (target) {
    case 0x013C6E: init(); break;
    case 0x013D22: background_in(); break;
    case 0x013D58: bottom_part_in(); break;
    case 0x013DA6: left_part_in(); break;
    case 0x013DDC: zone_name(); break;
    case 0x013DE8: zone_word(); break;
    case 0x013DEE: act_number(); break;
    case 0x013E42: left_part_out(); break;
    case 0x013E84: bottom_part_out(); break;
    case 0x013EE6: background_out_init(); break;
    case 0x013EFE: background_out(); break;
    case 0x013F18: wait_and_go_away(); break;
    default:       jump_routine(target); break;
    }
}
