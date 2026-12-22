/*
 * mtzplatform.c - Sonic 2's object 65: Metropolis Zone's long platforms and their cogs (s2disasm
 * Obj65; REV01, fixBugs = 0). Init (Obj65_Properties, the cog child for negative subtypes, the
 * standalone cog), the eight behaviours (still, moving out on a button or on a timer, back on a
 * timer or on a button, out while a player is near, stood on, MTZ's moving platform), the solid
 * body and the unload with the respawn bit; the cogs' frame from the parent's offset or from
 * MTZ_Platform_Cog_X.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. Adjust2PArtPointer, AllocateObjectAfterCurrent, SolidObject and MarkObjGone are
 * reached through their JmpTo stubs like the original. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 26AE0-26EC8).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define Camera_X_pos_coarse     W(0xF7DA)
#define MTZ_Platform_Cog_X      W(0xF7B0)
#define ButtonVine_Trigger      W(0xF7E0)
#define Object_Respawn_Table    W(0xFC00)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj65_Properties        0x026AF6u
#define Obj65_Behaviours        0x026C7Eu
#define Obj65_CogFrames         0x026EBAu
#define Obj65_MapUnc_Platform   0x026EC8u
#define Obj65_MapUnc_Cog        0x026F04u
#define JmpTo19_MarkObjGone     0x026F40u
#define JmpTo11_AllocateObjectAfterCurrent 0x026F46u
#define JmpTo29_Adjust2PArtPointer 0x026F4Cu
#define JmpTo10_SolidObject     0x026F52u

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_y_radius = 0x16, o_priority = 0x18, o_width_pixels = 0x19,
       o_mapping_frame = 0x1A, o_status = 0x22, o_respawn_index = 0x23, o_routine = 0x24,
       o_subtype = 0x28, o_base_x = 0x2E, o_base_y = 0x30, o_orig_x = 0x34, o_timer = 0x36,
       o_moving = 0x38, o_offset = 0x3A, o_max = 0x3C, o_button = 0x3E };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
/* clr.b (ea): reads, then writes 0 */
static void clr8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }
/* andi.b #imm,(ea) */
static void andi_m8(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) & m); m68k_wr8(a, v); ccr_logic(v, 8); }
/* cmpi.w #imm,(ea) / cmpi.b #imm,(ea) */
static bool cmpi16(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); return flag(M68K_SR_Z); }
static bool cmpi8(uint32_t a, uint8_t v)   { ccr_cmp(m68k_rd8(a), v, 8);   return flag(M68K_SR_Z); }
static bool bcs(void) { return flag(M68K_SR_C); }

static void delete_respawn(void)
{
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_respawn_index));
    if (!flag(M68K_SR_Z)) bclr_m8(A[2] + 2 + (uint32_t)(int16_t)lo_w(M68K.d[0]), 7);
}

/* loc_26EAC: the cog's frame from d0, then MarkObjGone */
static void cog_frame(void)
{
    and_w(D(0), 7);
    mv8(A[0] + o_mapping_frame, m68k_rd8(Obj65_CogFrames + lo_w(M68K.d[0])));
    jump_routine(JmpTo19_MarkObjGone);
}

/* loc_26EA4: a child cog follows its parent's offset */
static void cog_child(void)
{
    A[1] = m68k_rd32(A[0] + 0x3C);
    move_w(D(0), m68k_rd16(A[1] + o_offset));
    cog_frame();
}

/* loc_26EC2: the standalone cog follows MTZ's moving platform */
static void cog_standalone(void)
{
    move_w(D(0), m68k_rd16(MTZ_Platform_Cog_X));
    cog_frame();
}

/* x = orig_x - (flipped ? flip - offset : offset), base_x too */
static void place(uint16_t flip)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_offset));
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(0));
        add_w(D(0), flip);
    }
    move_w(D(1), m68k_rd16(a0 + o_orig_x));
    sub_w(D(1), M68K.d[0]);
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a0 + o_base_x, lo_w(M68K.d[1]));
}

/* the button the platform waits on (ButtonVine_Trigger+objoff_3E, bit 0) */
static bool button(void)
{
    A[2] = ButtonVine_Trigger;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_button));
    return btst(m68k_rd8(A[2] + (uint32_t)(int16_t)lo_w(M68K.d[0])), 0);
}

/* the respawn table's bit 0 (bset / bclr) */
static void respawn_bit(bool set)
{
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_respawn_index));
    if (flag(M68K_SR_Z)) return;
    uint32_t a = A[2] + 2 + (uint32_t)(int16_t)lo_w(M68K.d[0]);
    if (set) bset_m8(a, 0); else bclr_m8(a, 0);
}

/* loc_26CC2: move out by 2 up to the max; at the max the next behaviour, a 3-second timer */
static void move_out(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_max));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_offset));
    if (flag(M68K_SR_Z)) {
        addi_m8(a0 + o_subtype, 1);
        mv16(a0 + o_timer, 0xB4);
        clr8(a0 + o_moving);
        respawn_bit(true);
    } else {
        add_m16(a0 + o_offset, 2);
    }
    place(0x80);
}

/* loc_26D46: move back by 2 down to 0; at 0 the previous behaviour, a 3-second timer */
static void move_back(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_offset) == 0) {
        subi_m8(a0 + o_subtype, 1);
        mv16(a0 + o_timer, 0xB4);
        clr8(a0 + o_moving);
        respawn_bit(false);
    } else {
        sub_m16(a0 + o_offset, 2);
    }
    place(0x80);
}

/* loc_26C90 (6): out after the timer */
static void out_timer(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_moving) == 0) {
        sub_m16(a0 + o_timer, 1);
        if (!flag(M68K_SR_Z)) { place(0x80); return; }
        mv8(a0 + o_moving, 1);
    }
    move_out();
}

/* loc_26CA4 (1): out once the button is pressed */
static void out_button(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_moving) == 0) {
        if (!button()) { place(0x80); return; }
        mv8(a0 + o_moving, 1);
    }
    move_out();
}

/* loc_26D14 (7): back once the button is pressed */
static void back_button(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_moving) == 0) {
        if (!button()) { place(0x80); return; }
        mv8(a0 + o_moving, 1);
    }
    move_back();
}

/* loc_26D34 (2): back after the timer */
static void back_timer(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_moving) == 0) {
        sub_m16(a0 + o_timer, 1);
        if (!flag(M68K_SR_Z)) { place(0x80); return; }
        mv8(a0 + o_moving, 1);
    }
    move_back();
}

/* is the player at a inside [d4,d5) x [d2,d3)? */
static bool near(uint32_t a)
{
    move_w(D(0), m68k_rd16(a + o_x_pos));
    cmp_w(M68K.d[0], M68K.d[4]); if (bcs()) return false;
    cmp_w(M68K.d[0], M68K.d[5]); if (!bcs()) return false;
    move_w(D(0), m68k_rd16(a + o_y_pos));
    cmp_w(M68K.d[0], M68K.d[2]); if (bcs()) return false;
    cmp_w(M68K.d[0], M68K.d[3]); if (!bcs()) return false;
    return true;
}

/* loc_26D94 (3): out by $10 while a player is near, back otherwise */
static void proximity(void)
{
    uint32_t a0 = A[0];
    move_w(D(4), m68k_rd16(a0 + o_orig_x));
    move_w(D(5), M68K.d[4]);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        sub_w(D(4), 0x20);
        add_w(D(5), 0x60);
    } else {
        sub_w(D(4), 0xA0);
        sub_w(D(5), 0x20);
    }
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    move_w(D(3), M68K.d[2]);
    sub_w(D(2), 0x10);
    add_w(D(3), 0x40);
    moveq(D(1), 0);
    if (near(MainCharacter)) moveq(D(1), 1);
    if (near(Sidekick)) moveq(D(1), 1);
    ccr_logic(lo_b(M68K.d[1]), 8);                          /* tst.b d1 */
    if (!flag(M68K_SR_Z)) {
        move_w(D(0), m68k_rd16(a0 + o_max));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_offset));
        if (flag(M68K_SR_Z)) return;
        add_m16(a0 + o_offset, 0x10);
    } else if (tst16(a0 + o_offset) != 0) {
        sub_m16(a0 + o_offset, 0x10);
    }
    place(0x40);
}

/* loc_26E3C (4): standing on it moves to the next behaviour */
static void stood_on(void)
{
    if (btst(m68k_rd8(A[0] + o_status), 3)) addi_m8(A[0] + o_subtype, 1);
}

/* loc_26E4A (5): MTZ's moving platform */
static void moving(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_moving) == 0) {
        add_m16(a0 + o_x_pos, 2);
        if (cmpi8(Current_Zone, 5)) {
            if (cmpi16(a0 + o_x_pos, 0x1CC0) || cmpi16(a0 + o_x_pos, 0x2940))
                mv8(a0 + o_subtype, 0);
        } else if (cmpi16(a0 + o_x_pos, 0x1BC0)) {
            mv8(a0 + o_moving, 1);
        }
    } else {
        sub_m16(a0 + o_x_pos, 2);
        if (cmpi16(a0 + o_x_pos, 0x1880)) mv8(a0 + o_moving, 0);
    }
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    mv16(a0 + o_orig_x, x);
    mv16(MTZ_Platform_Cog_X, m68k_rd16(a0 + o_x_pos));
}

/* loc_26C1C (2): the behaviour, the solid body, display or unload */
static void main_routine(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(Obj65_Behaviours + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t target = (Obj65_Behaviours + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (target) {
    case 0x026C8E: break;
    case 0x026CA4: out_button(); break;
    case 0x026D34: back_timer(); break;
    case 0x026D94: proximity(); break;
    case 0x026E3C: stood_on(); break;
    case 0x026E4A: moving(); break;
    case 0x026C90: out_timer(); break;
    case 0x026D14: back_button(); break;
    default: call_routine(target); break;
    }
    move_w(D(4), m68k_rd16(a0 + o_base_x));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 5);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    call_routine(JmpTo10_SolidObject);
    move_w(D(0), m68k_rd16(a0 + o_orig_x));
    and_w(D(0), 0xFF80);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x280);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) {
        delete_respawn();
        jump_routine(S2_DeleteObject);
        return;
    }
    jump_routine(S2_DisplaySprite);
}

/* Obj65_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj65_MapUnc_Platform);
    mv16(a0 + o_art_tile, 0x6000);
    call_routine(JmpTo29_Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 2);
    and_w(D(0), 0x1C);
    uint32_t a3 = Obj65_Properties + (uint32_t)(int16_t)lo_w(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(a3++));
    mv8(a0 + o_y_radius, m68k_rd8(a3++));
    A[3] = a3;
    lsr_w(D(0), 2);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    cmp_b(M68K.d[0], 1);
    if (flag(M68K_SR_Z)) bset_m8(a0 + o_status, 7);
    cmp_b(M68K.d[0], 2);
    if (flag(M68K_SR_Z)) {
        addi_m8(a0 + o_routine, 4);
        mv32(a0 + o_mappings, Obj65_MapUnc_Cog);
        mv16(a0 + o_art_tile, 0x655F);
        cog_standalone();
        return;
    }
    mv16(a0 + o_orig_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a3++));
    A[3] = a3;
    mv16(a0 + o_max, lo_w(M68K.d[0]));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (flag(M68K_SR_N)) {
        and_b(D(0), 0x0F);
        mv8(a0 + o_button, lo_b(M68K.d[0]));
        mv8(a0 + o_subtype, m68k_rd8(a3));
        if (cmpi8(a3, 7)) mv16(a0 + o_offset, m68k_rd16(a0 + o_max));
        call_routine(JmpTo11_AllocateObjectAfterCurrent);
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, m68k_rd8(a0 + o_id));
            addi_m8(a1 + o_routine, 4);
            mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
            add_m16(a1 + o_x_pos, 0xFFB4);
            add_m16(a1 + o_y_pos, 0x14);
            if (!btst(m68k_rd8(a0 + o_status), 0)) {
                sub_m16(a1 + o_x_pos, 0xFFE8);
                bset_m8(a1 + o_render_flags, 0);
            }
            mv32(a1 + o_mappings, Obj65_MapUnc_Cog);
            mv16(a1 + o_art_tile, 0x655F);
            ori_m8(a1 + o_render_flags, 4);
            mv8(a1 + o_width_pixels, 0x10);
            mv8(a1 + o_priority, 4);
            mv32(a1 + 0x3C, a0);
        }
        delete_respawn();
    }
    andi_m8(a0 + o_subtype, 0x0F);
    main_routine();
}

void abi_Obj65(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(0x026AEEu + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t target = (0x026AEEu + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (target) {
    case 0x026B06: init(); break;
    case 0x026C1C: main_routine(); break;
    case 0x026EA4: cog_child(); break;
    case 0x026EC2: cog_standalone(); break;
    default: jump_routine(target); break;
    }
}
