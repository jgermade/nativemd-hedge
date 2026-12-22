/*
 * objops.h - what the object files share: the object fields, the memory forms of MOVE / TST /
 * CLR with the flags they set, the jump through an object's index table, and the camera's
 * unload range. (The objects before Obj9D have their own copies.)
 */
#ifndef S2_OBJOPS_H
#define S2_OBJOPS_H

#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Two_player_mode         W(0xFFD8)
#define Camera_X_pos_coarse     W(0xF7DA)
#define Debug_placement_mode    W(0xFE08)
#define Current_Zone            W(0xFE10)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)
#define Level_frame_counter     W(0xFE04)
#define Vint_runcount_low       W(0xFE0F)

#define Adjust2PArtPointer          0x016D6Eu
#define Adjust2PArtPointer2         0x016D8Au
/* What the badniks from object 8C on share: C in subobjects.c. */
#define LoadSubObject               0x0365F4u
#define LoadSubObject_Part2         0x0365FAu
#define LoadSubObject_Part3         0x036602u
#define Obj_GetOrientationToPlayer  0x0366D6u
#define Obj_CapSpeed                0x03671Au
#define Obj_MoveStop                0x036754u
#define Obj_AlignChildXY            0x036760u
#define loc_36776                   0x036776u
#define Obj_DeleteBehindScreen      0x036788u
#define InheritParentXYFlip         0x0367AAu
#define LoadChildObject             0x0367D0u
#define Obj_CreateProjectiles       0x03681Au
#define AnimateSprite_Checked       0x036870u
#define Obj_DeleteOffScreen         0x0368F8u

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14, o_y_radius = 0x16,
       o_x_radius = 0x17, o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_anim_frame = 0x1B, o_anim = 0x1C, o_anim_frame_duration = 0x1E, o_collision_flags = 0x20,
       o_collision_property = 0x21, o_status = 0x22, o_respawn_index = 0x23, o_routine = 0x24,
       o_routine_secondary = 0x25, o_angle = 0x26, o_subtype = 0x28, o_obj_control = 0x2A,
       o_pinball_mode = 0x39, o_jumping = 0x3C };

static inline bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static inline bool f_eq(void) { return flag(M68K_SR_Z); }
static inline bool f_cs(void) { return flag(M68K_SR_C); }                       /* blo */
static inline bool f_mi(void) { return flag(M68K_SR_N); }
static inline bool f_hi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }
static inline bool f_lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static inline bool f_gt(void) { return !f_lt() && !f_eq(); }

/* A word, sign-extended: an index register's value in (d8,PC,Dn.w). */
static inline uint32_t idx(uint32_t d) { return sext_w(d); }

static inline void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static inline void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static inline void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static inline uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static inline uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static inline void clr8(uint32_t a)  { m68k_clr8(a);  ccr_logic(0, 8); }
static inline void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static inline void clr32(uint32_t a) { m68k_clr32(a); ccr_logic(0, 32); }
static inline void cmp_m8(uint32_t a, uint8_t v)   { ccr_cmp(m68k_rd8(a), v, 8); }     /* CMPI.B #v,(a) */
static inline void cmp_m16(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); }   /* CMPI.W #v,(a) */
static inline void andi_m8(uint32_t a, uint8_t m)
{
    uint8_t v = (uint8_t)(m68k_rd8(a) & m);
    mv8(a, v);
}
static inline void andi_m16(uint32_t a, uint16_t m)
{
    uint16_t v = m68k_rd16(a) & m;
    m68k_wr16(a, v);
    ccr_logic(v, 16);
}
static inline void addi_m32(uint32_t a, uint32_t s)
{
    uint32_t v = m68k_rd32(a);
    ccr_add(v, s, 32);
    m68k_wr32(a, v + s);
}
static inline void sub_m32(uint32_t a, uint32_t s)
{
    uint32_t v = m68k_rd32(a);
    ccr_sub(v, s, 32);
    m68k_wr32(a, v - s);
}
static inline void not_m8(uint32_t a)
{
    uint8_t v = (uint8_t)~m68k_rd8(a);
    mv8(a, v);
}
/* ST (a): no flag. */
static inline void st8(uint32_t a) { m68k_wr8(a, 0xFF); }
/* CMPA.W #v,An: the word sign-extended, the whole register. */
static inline void sf8(uint32_t a) { m68k_wr8(a, 0); }
/* MOVE #v,CCR */
static inline void set_ccr(uint8_t v) { M68K.sr = (uint16_t)((M68K.sr & 0xFF00) | v); }
static inline void cmpa_w(int n, uint16_t v) { ccr_cmp(A[n], sext_w(v), 32); }
static inline void not_b(uint32_t *d) { move_b(d, ~*d); }
static inline void mulu_w(uint32_t *d, uint16_t m) { *d = (uint32_t)lo_w(*d) * m; ccr_logic(*d, 32); }
static inline void neg_b(uint32_t *d)
{
    uint8_t v = lo_b(*d);
    ccr_sub(0, v, 8);
    *d = set_b(*d, 0u - v);
}
static inline void neg_l(uint32_t *d) { ccr_sub(0, *d, 32); *d = 0u - *d; }
static inline void movea_w(int n, uint16_t v) { A[n] = sext_w(v); }

/* moveq #0,d0 / move.b (field),d0 / move.w table(pc,d0.w),d1: table(pc,d1.w)'s address. */
static inline uint32_t indexed(uint32_t table, uint32_t field)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(field));
    move_w(D(1), m68k_rd16(table + idx(M68K.d[0])));
    return (table + idx(M68K.d[1])) & 0xFFFFFFu;
}

/* The word at a, to 128 pixels, against the camera (d0): true (bhi) out of the load range. */
static inline bool out_of_range(uint32_t a)
{
    move_w(D(0), m68k_rd16(a));
    and_w(D(0), 0xFF80);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x280);
    return f_hi();
}

/* DBRA Dn: true while it branches back. */
static inline bool dbra(uint32_t *d) { *d = set_w(*d, *d - 1); return lo_w(*d) != 0xFFFF; }
/* DIVS.W: on overflow, as the oracle (Musashi), only V is set and Dn is left alone. */
static inline void divs_w(uint32_t *d, uint16_t s)
{
    int32_t n = (int32_t)*d;
    int32_t q = n / (int16_t)s, r = n % (int16_t)s;
    if (q != (int16_t)q) { ccr_set(M68K_SR_V, true); return; }
    *d = (uint32_t)(uint16_t)q | (uint32_t)r << 16;
    ccr_logic((uint32_t)q, 16);
}
/* DIVU.W: the quotient below, the remainder above; an overflow only sets V */
static inline void divu_w(uint32_t *d, uint16_t s)
{
    uint32_t q = *d / s, r = *d % s;
    if (q > 0xFFFF) { ccr_set(M68K_SR_V, true); return; }
    *d = q | r << 16;
    ccr_logic(q, 16);
}
static inline void tst_b(uint32_t v) { ccr_logic(lo_b(v), 8); }
static inline void asl_w(uint32_t *d, unsigned n)      /* ASL.W #n (1..8) */
{
    uint16_t v = lo_w(*d);
    bool c = false, vf = false;
    for (unsigned i = 0; i < n; i++) {
        c = (v & 0x8000) != 0;
        if (((v << 1) ^ v) & 0x8000) vf = true;
        v = (uint16_t)(v << 1);
    }
    move_w(d, v);
    ccr_set(M68K_SR_V, vf);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
static inline void or_b(uint32_t *d, uint32_t v) { move_b(d, *d | v); }
static inline void ror_b(uint32_t *d, unsigned n)      /* ROR.B #n (1..7): X as it was */
{
    uint8_t v = lo_b(*d);
    v = (uint8_t)(v >> n | v << (8 - n));
    move_b(d, v);
    ccr_set(M68K_SR_C, (v & 0x80) != 0);
}

/* TST.B render_flags: true (bmi) on screen. */
static inline bool on_screen(uint32_t a) { tst8(a + o_render_flags); return f_mi(); }
static inline void animate(uint32_t scripts) { A[1] = scripts; call_routine(S2_AnimateSprite); }
/* What many objects end with: displayed, or deleted off screen / out of the load range. */
static inline void display_on_screen(void)
{
    jump_routine(on_screen(A[0]) ? S2_DisplaySprite : S2_DeleteObject);
}
static inline void display_in_range(uint32_t x)
{
    jump_routine(out_of_range(x) ? S2_DeleteObject : S2_DisplaySprite);
}
/* The 16.8 speeds onto the long positions at x and y, through d2, d3 and d0. */
static inline void move_by_speed(uint32_t x, uint32_t y, uint32_t speeds)
{
    M68K.d[2] = m68k_rd32(x);
    M68K.d[3] = m68k_rd32(y);
    move_w(D(0), m68k_rd16(speeds));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(speeds + 2));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(x, M68K.d[2]);
    mv32(y, M68K.d[3]);
}

/* The object can come back: its entry's bit 7 clear in the respawn table */
static inline void clear_respawn(void)
{
    A[2] = W(0xFC00);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_respawn_index));
    if (!f_eq()) bclr_m8(A[2] + 2 + idx(M68K.d[0]), 7);
}
/* SolidObject the size of the object at a0, which came from x */
static inline void solid_from(uint16_t x)
{
    move_w(D(4), x);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(A[0] + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    call_routine(S2_SolidObject);
}
/* The next word of a path, a2 on */
static inline uint16_t next_word(void) { uint16_t v = m68k_rd16(A[2]); A[2] += 2; return v; }
/* The player a1's speeds to d4, d5 at d2, and the frames (word 2 of the state a4): spintube.c,
 * for CPZ's tubes and MTZ's */
void aim_at_point(void);

#endif
