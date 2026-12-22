/*
 * countdown.c - Sonic 2's object 0A: the small bubbles from a player's mouth and the drowning
 * countdown (s2disasm Obj0A, ResumeMusic; REV01, fixBugs = 0). Init (a bubble or, for negative
 * subtypes, a player's countdown), the bubble's rise and wobble, popping at the surface,
 * turning into a number on screen, the number's art (QueueDMATransfer), and the countdown: the
 * air left, the warnings, the drowning music, the bubbles (and the numbered ones), drowning
 * (the player's death and its fall) and the music back on surfacing.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. The engine routines are called directly like the original; the move.l a0
 * stack saves are kept in C locals (the contract leaves the stack range out). Every address and
 * immediate checked against the ROM's bytes (nmd-disasm 1D320-1D860).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Water_Level_2           W(0xF646)
#define Water_flag_F7C7         W(0xF7C7)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Level_frame_counter     W(0xFE04)
#define Level_Music             W(0xFF90)
#define Super_Sonic_flag        W(0xFE19)
#define Boss_flag               W(0xF7AA)

#define Obj0A_Index             0x01D32Eu
#define Obj0A_WobbleData        0x01D4C0u
#define Ani_obj0A               0x01D860u
#define Obj0A_MapUnc_1FBF6      0x01FBF6u
#define Obj0A_MapUnc_1FC18      0x01FC18u
#define QueueDMATransfer        0x00144Eu
#define PlayMusic               0x00135Eu
#define RandomNumber            0x003390u
#define AllocateObject          0x017FDAu
#define ObjectMove              0x0163ACu

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_x_pixel = 0x0A, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14,
       o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_anim = 0x1C,
       o_status = 0x22, o_routine = 0x24, o_angle = 0x26, o_subtype = 0x28, o_air_left = 0x28,
       o_obj_control = 0x2A, o_status_secondary = 0x2B, o_drown_timer = 0x2C,
       o_art_frame = 0x2E, o_base_x = 0x30, o_counter = 0x32, o_reset = 0x33,
       o_bubbles = 0x34, o_flags = 0x36, o_timer = 0x38, o_bubble_delay = 0x3A,
       o_parent = 0x3C, o_p2 = 0x3F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr16(uint32_t a) { (void)m68k_rd16(a); m68k_wr16(a, 0); ccr_logic(0, 16); }
static void andi_m16(uint32_t a, uint16_t m) { uint16_t v = (uint16_t)(m68k_rd16(a) & m); m68k_wr16(a, v); ccr_logic(v, 16); }
static bool bcs(void) { return flag(M68K_SR_C); }
static bool bhi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }

static void animate(void)
{
    A[1] = Ani_obj0A;
    call_routine(S2_AnimateSprite);
}

/* Obj0A_BecomeNumberMaybe: the bubble turns into a number on screen */
static void become_number_maybe(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_timer) == 0) return;
    sub_m16(a0 + o_timer, 1);
    if (!flag(M68K_SR_Z)) return;
    ccr_cmp(m68k_rd8(a0 + o_anim), 7, 8);
    if (!bcs()) return;
    mv16(a0 + o_timer, 0x0F);
    clr16(a0 + o_y_vel);
    mv8(a0 + o_render_flags, 0x80);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(Camera_X_pos));
    add_w(D(0), 0x80);
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(a0 + o_y_pos));
    sub_w(D(0), m68k_rd16(Camera_Y_pos));
    add_w(D(0), 0x80);
    mv16(a0 + o_x_pixel, lo_w(M68K.d[0]));
    mv8(a0 + o_routine, 0x0C);
}

/* Obj0A_Display */
static void display(void)
{
    become_number_maybe();
    animate();
    jump_routine(S2_DisplaySprite);
}

/* Obj0A_LoadCountdownArt */
static void load_countdown_art(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_mapping_frame));
    cmp_b(M68K.d[1], 8);
    if (bcs()) return;
    cmp_b(M68K.d[1], 0x0E);
    if (!bcs()) return;
    cmp_b(M68K.d[1], m68k_rd8(a0 + o_art_frame));
    if (flag(M68K_SR_Z)) return;
    mv8(a0 + o_art_frame, lo_b(M68K.d[1]));
    sub_w(D(1), 8);
    move_w(D(0), M68K.d[1]);
    add_w(D(1), M68K.d[1]);
    add_w(D(1), M68K.d[0]);
    lsl_w(D(1), 6);
    add_l(D(1), 0x0007AF80);
    move_w(D(2), 0x9380);
    if (tst8(a0 + o_p2) != 0) move_w(D(2), 0x9180);
    move_w(D(3), 0x60);
    call_routine(QueueDMATransfer);
}

/* ResumeMusic: the player at a1 surfaced (also called by the players' water code) */
void abi_ResumeMusic(void)
{
    uint32_t a1 = A[1];
    ccr_cmp(m68k_rd8(a1 + o_air_left), 0x0C, 8);
    if (!bhi()) {
        ccr_cmp(a1, 0xFFFFB000u, 32);
        if (flag(M68K_SR_Z)) {
            move_w(D(0), m68k_rd16(Level_Music));
            if (btst(m68k_rd8(a1 + o_status_secondary), 1)) move_w(D(0), 0x97);
            if (tst8(Super_Sonic_flag) != 0) move_w(D(0), 0x96);
            if (tst8(Boss_flag) != 0) move_w(D(0), 0x93);
            call_routine(PlayMusic);
            a1 = A[1];
        }
    }
    mv8(a1 + o_air_left, 0x1E);
}

/* Obj0A_DoneCreatingBubble */
static void done_creating_bubble(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_bubbles, 1);
    if (flag(M68K_SR_N)) clr16(a0 + o_flags);
}

/* a numbered bubble: subtype d2, the number's timer */
static bool number_bubble(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (bset_m8(a0 + o_flags, 6)) return false;
    mv8(a1 + o_subtype, lo_b(M68K.d[2]));
    mv16(a1 + o_timer, 0x1C);
    return true;
}

/* Obj0A_MakeBubbleNow */
static void make_bubble_now(void)
{
    uint32_t a0 = A[0], a2 = A[2];
    call_routine(RandomNumber);
    and_w(D(0), 0x0F);
    add_w(D(0), 8);
    mv16(a0 + o_bubble_delay, lo_w(M68K.d[0]));
    call_routine(AllocateObject);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv16(a1 + o_x_pos, m68k_rd16(a2 + o_x_pos));
    moveq(D(0), 6);
    if (btst(m68k_rd8(a2 + o_status), 0)) {
        neg_w(D(0));
        mv8(a1 + o_angle, 0x40);
    }
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
    mv16(a1 + o_y_pos, m68k_rd16(a2 + o_y_pos));
    mv32(a1 + o_parent, m68k_rd32(a0 + o_parent));
    mv8(a1 + o_subtype, 6);
    if (tst16(a0 + o_drown_timer) != 0) {
        andi_m16(a0 + o_bubble_delay, 7);
        add_m16(a0 + o_bubble_delay, 0);
        move_w(D(0), m68k_rd16(a2 + o_y_pos));
        sub_w(D(0), 0x0C);
        mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
        call_routine(RandomNumber);
        a1 = A[1];
        mv8(a1 + o_angle, lo_b(M68K.d[0]));
        move_w(D(0), m68k_rd16(Level_frame_counter));
        and_b(D(0), 3);
        if (flag(M68K_SR_Z)) mv8(a1 + o_subtype, 0x0E);
        done_creating_bubble();
        return;
    }
    /* Obj0A_MakeNumberBubbleMaybe */
    if (!btst(m68k_rd8(a0 + o_flags), 7)) { done_creating_bubble(); return; }
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a2 + o_air_left));
    cmp_b(M68K.d[2], 0x0C);
    if (!bcs()) { done_creating_bubble(); return; }
    lsr_w(D(2), 1);
    call_routine(RandomNumber);
    and_w(D(0), 3);
    if (flag(M68K_SR_Z)) {
        if (!number_bubble()) { done_creating_bubble(); return; }
    }
    if (tst8(a0 + o_bubbles) == 0) number_bubble();
    done_creating_bubble();
}

/* Obj0A_MakeBubbleMaybe */
static void make_bubble_maybe(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_flags) == 0) return;
    sub_m16(a0 + o_bubble_delay, 1);
    if (!flag(M68K_SR_N)) return;
    make_bubble_now();
}

/* Obj0A_ReduceAir */
static void reduce_air(void)
{
    uint32_t a0 = A[0], a2 = A[2];
    subi_m8(a2 + o_air_left, 1);
    if (!bcs()) { make_bubble_now(); return; }
    mv8(a2 + o_obj_control, 0x81);
    move_w(D(0), 0xB2);
    call_routine(S2_PlaySound);
    mv8(a0 + o_bubbles, 0x0A);
    mv16(a0 + o_flags, 1);
    mv16(a0 + o_drown_timer, 0x78);
    A[1] = A[2];
    call_routine(S2_ResumeMusic);
    A[0] = A[2];
    call_routine(S2_Sonic_ResetOnFloor_Part2);
    uint32_t p = A[0];
    mv8(p + o_anim, 0x17);
    bset_m8(p + o_status, 1);
    bset_m8(p + o_art_tile, 7);
    mv16(p + o_y_vel, 0);
    mv16(p + o_x_vel, 0);
    mv16(p + o_inertia, 0);
    A[0] = a0;
    ccr_cmp(A[2], 0xFFFFB000u, 32);
    if (flag(M68K_SR_Z)) mv8(W(0xEEDC), 1);
}

/* Obj0A_Countdown */
static void countdown(void)
{
    uint32_t a0 = A[0];
    A[2] = m68k_rd32(a0 + o_parent);
    uint32_t a2 = A[2];
    if (tst16(a0 + o_drown_timer) != 0) {
        /* Obj0A_PlayerHasDrowned */
        sub_m16(a0 + o_drown_timer, 1);
        if (flag(M68K_SR_Z)) { mv8(a2 + o_routine, 6); return; }
        A[0] = a2;
        call_routine(ObjectMove);
        add_m16(A[0] + o_y_vel, 0x10);
        A[0] = a0;
        make_bubble_maybe();
        return;
    }
    ccr_cmp(m68k_rd8(a2 + o_routine), 6, 8);
    if (!bcs()) return;
    if (!btst(m68k_rd8(a2 + o_status), 6)) return;
    sub_m16(a0 + o_timer, 1);
    if (!flag(M68K_SR_N)) { make_bubble_maybe(); return; }
    mv16(a0 + o_timer, 0x3B);
    mv16(a0 + o_flags, 1);
    call_routine(RandomNumber);
    and_w(D(0), 1);
    mv8(a0 + o_bubbles, lo_b(M68K.d[0]));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a2 + o_air_left));
    cmp_w(M68K.d[0], 0x19);
    bool warn = flag(M68K_SR_Z);
    if (!warn) { cmp_w(M68K.d[0], 0x14); warn = flag(M68K_SR_Z); }
    if (!warn) { cmp_w(M68K.d[0], 0x0F); warn = flag(M68K_SR_Z); }
    if (warn) {
        if (tst8(a0 + o_p2) == 0) {
            move_w(D(0), 0xC2);
            call_routine(S2_PlaySound);
        }
        reduce_air();
        return;
    }
    cmp_w(M68K.d[0], 0x0C);
    if (bhi()) { reduce_air(); return; }
    if (flag(M68K_SR_Z) && tst8(a0 + o_p2) == 0) {
        move_w(D(0), 0x9F);
        call_routine(PlayMusic);
    }
    subi_m8(a0 + o_counter, 1);
    if (flag(M68K_SR_N)) {
        mv8(a0 + o_counter, m68k_rd8(a0 + o_reset));
        bset_m8(a0 + o_flags, 7);
    }
    reduce_air();
}

/* Obj0A_Wobble */
static void wobble(void)
{
    uint32_t a0 = A[0];
    if (tst8(Water_flag_F7C7) != 0) add_m16(a0 + o_base_x, 4);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    addi_m8(a0 + o_angle, 1);
    and_w(D(0), 0x7F);
    A[1] = Obj0A_WobbleData;
    move_b(D(0), m68k_rd8(A[1] + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_base_x));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    become_number_maybe();
    call_routine(ObjectMove);
    if (tst8(a0 + o_render_flags) & 0x80) jump_routine(S2_DisplaySprite);
    else jump_routine(S2_DeleteObject);
}

/* Obj0A_Animate / Obj0A_ChkWater */
static void animate_rise(void)
{
    uint32_t a0 = A[0];
    animate();
    move_w(D(0), m68k_rd16(Water_Level_2));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (bcs()) { wobble(); return; }
    mv8(a0 + o_routine, 6);
    addi_m8(a0 + o_anim, 7);
    ccr_cmp(m68k_rd8(a0 + o_anim), 0x0D, 8);
    if (!flag(M68K_SR_Z) && !bcs()) mv8(a0 + o_anim, 0x0D);
    display();
}

/* the chk on the countdown's player before a number shows */
static bool player_air_high(void)
{
    A[2] = m68k_rd32(A[0] + o_parent);
    ccr_cmp(m68k_rd8(A[2] + o_air_left), 0x0C, 8);
    return bhi();
}

void abi_Obj0A(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj0A_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj0A_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x01D340:   /* Obj0A_Init */
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj0A_MapUnc_1FBF6);
        if (tst8(a0 + o_p2) != 0) mv32(a0 + o_mappings, Obj0A_MapUnc_1FC18);
        mv16(a0 + o_art_tile, 0x855B);
        mv8(a0 + o_render_flags, 0x84);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 1);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        if (flag(M68K_SR_N)) {
            addi_m8(a0 + o_routine, 8);
            and_w(D(0), 0x7F);
            mv8(a0 + o_reset, lo_b(M68K.d[0]));
            countdown();
            break;
        }
        mv8(a0 + o_anim, lo_b(M68K.d[0]));
        mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_vel, 0xFF78);
        animate_rise();
        break;
    case 0x01D398: animate_rise(); break;
    case 0x01D3A4:   /* Obj0A_ChkWater without the animation */
        move_w(D(0), m68k_rd16(Water_Level_2));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
        if (bcs()) { wobble(); break; }
        mv8(a0 + o_routine, 6);
        addi_m8(a0 + o_anim, 7);
        ccr_cmp(m68k_rd8(a0 + o_anim), 0x0D, 8);
        if (!flag(M68K_SR_Z) && !bcs()) mv8(a0 + o_anim, 0x0D);
        display();
        break;
    case 0x01D41A: display(); break;
    case 0x01D42E: jump_routine(S2_DeleteObject); break;
    case 0x01D606: countdown(); break;
    case 0x01D434:   /* Obj0A_AirLeft */
        if (player_air_high()) { jump_routine(S2_DeleteObject); break; }
        sub_m16(a0 + o_timer, 1);
        if (flag(M68K_SR_Z)) {
            mv8(a0 + o_routine, 0x0E);
            addi_m8(a0 + o_anim, 7);
            display();
            break;
        }
        animate();
        load_countdown_art();
        if (tst8(a0 + o_render_flags) & 0x80) jump_routine(S2_DisplaySprite);
        else jump_routine(S2_DeleteObject);
        break;
    case 0x01D40E:   /* Obj0A_DisplayNumber */
        if (player_air_high()) { jump_routine(S2_DeleteObject); break; }
        display();
        break;
    default: jump_routine(t); break;
    }
}
