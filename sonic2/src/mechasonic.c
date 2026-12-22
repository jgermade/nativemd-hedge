/*
 * mechasonic.c - Sonic 2's object AF: Mecha Sonic, Death Egg Zone's first boss (s2disasm ObjAF;
 * REV01, fixBugs = 0). Init (the body and its three children), the wait for the camera, the
 * music, the walk down to the floor, the pauses between attacks (the attack picked by the
 * byte_398B0 cycle), the attacks (dashes across the arena, the jump, the dash-and-jump with
 * the spread of shots), the hits (the flash and the hit sound), the defeat (points, the
 * explosions, the camera released and the music back), and the children: the LED window, the
 * spikes' hitbox and the Death Egg Robot's control panel button.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. The shared routines (LoadSubObject, LoadChildObject, Obj_AlignChildXY,
 * InheritParentXYFlip, Obj_CreateProjectiles, AnimateSprite_Checked, ObjCheckFloorDist,
 * AddPoints, PlaySound) are called by address, the rest through their JmpTo stubs like the
 * original. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 3972C-39E68).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Camera_X_pos            W(0xEE00)
#define Camera_Min_X_pos        W(0xEEC8)
#define Camera_Max_X_pos        W(0xEECA)
#define Dynamic_Resize_Routine  W(0xEEDF)
#define Current_Boss_ID         W(0xF7AA)
#define Vint_runcount_3         W(0xFE0F)
#define Level_Music             W(0xFF90)
#define Normal_palette_line2_1  W(0xFB22)
#define MainCharacter           W(0xB000)

#define ObjAF_Index             0x03973Au
#define byte_398B0              0x0398B0u
#define off_398F2               0x0398F2u
#define byte_39D92              0x039D92u
#define ChildObject_39DC2       0x039DC2u
#define ChildObject_39DC6       0x039DC6u
#define ChildObject_39DCA       0x039DCAu
#define off_39DE2               0x039DE2u
#define off_39E30               0x039E30u
#define Ani_objAF_c             0x039E42u
#define PlaySound               0x001370u
#define ObjCheckFloorDist       0x01EDFAu
#define LoadSubObject           0x0365F4u
#define Obj_AlignChildXY        0x036760u
#define InheritParentXYFlip     0x0367AAu
#define LoadChildObject         0x0367D0u
#define Obj_CreateProjectiles   0x03681Au
#define AnimateSprite_Checked   0x036870u
#define AddPoints               0x040D06u
#define JmpTo45_DisplaySprite   0x03EA42u
#define JmpTo65_DeleteObject    0x03EA48u
#define JmpTo39_MarkObjGone     0x03EA54u
#define JmpTo6_DeleteObject2    0x03EA5Au
#define JmpTo12_PlaySound       0x03EA60u
#define JmpTo25_AnimateSprite   0x03EA6Cu
#define JmpTo5_PlayMusic        0x03EAA2u
#define JmpTo_Boss_LoadExplosion 0x03EAA8u
#define JmpTo26_ObjectMove      0x03EAC0u

enum { o_render_flags = 0x01, o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12,
       o_y_radius = 0x16, o_x_radius = 0x17, o_priority = 0x18, o_width_pixels = 0x19,
       o_mapping_frame = 0x1A, o_anim_frame = 0x1B, o_anim = 0x1C,
       o_anim_frame_duration = 0x1E, o_collision_flags = 0x20, o_collision_property = 0x21,
       o_status = 0x22, o_routine = 0x24, o_routine_secondary = 0x25, o_timer2A = 0x2A,
       o_attacks = 0x2C, o_parent = 0x2C, o_dash_dir = 0x2D, o_shot = 0x2E, o_cycle = 0x2F,
       o_flash = 0x30, o_timer32 = 0x32, o_child3C = 0x3C, o_child3E = 0x3E };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr8(uint32_t a)  { (void)m68k_rd8(a);  m68k_wr8(a, 0);  ccr_logic(0, 8); }
static void clr16(uint32_t a) { (void)m68k_rd16(a); m68k_wr16(a, 0); ccr_logic(0, 16); }
static bool cmpi8(uint32_t a, uint8_t v) { ccr_cmp(m68k_rd8(a), v, 8); return flag(M68K_SR_Z); }
/* movea.w (ea),An */
static uint32_t movea_w(uint32_t a) { return (uint32_t)(int32_t)(int16_t)m68k_rd16(a); }
/* subq.b #1,(ea); true when bmi takes the branch */
static bool dec8_mi(uint32_t a) { subi_m8(a, 1); return flag(M68K_SR_N); }
/* the AnimateSprite_Checked call with the body's script */
static void animate(void)
{
    A[1] = off_39DE2;
    call_routine(AnimateSprite_Checked);
}
static void advance2(void) { addi_m8(A[0] + o_routine_secondary, 2); }

/* loc_39D24: the hitbox by frame (the dash frames 6-8 hurt to touch) */
static void set_collision(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    cmp_b(M68K.d[0], 6);
    if (!flag(M68K_SR_Z)) {
        cmp_b(M68K.d[0], 7);
        if (!flag(M68K_SR_Z)) {
            cmp_b(M68K.d[0], 8);
            if (!flag(M68K_SR_Z)) { mv8(a0 + o_collision_flags, 0x1A); return; }
        }
    }
    mv8(a0 + o_collision_flags, 0x9A);
}

/* loc_39D1C */
static void update_collision(void)
{
    if (tst8(A[0] + o_collision_flags) == 0) return;
    set_collision();
}

/* loc_39CF0: defeated */
static void defeated(void)
{
    moveq(D(0), 0x64);
    call_routine(AddPoints);
    uint32_t a0 = A[0];
    mv16(a0 + o_timer32, 0xFF);
    mv8(a0 + o_routine, 0x0C);
    clr8(a0 + o_collision_flags);
    bset_m8(a0 + o_status, 2);
    A[1] = movea_w(a0 + o_child3C);
    call_routine(JmpTo6_DeleteObject2);
    A[1] = movea_w(A[0] + o_child3E);
    jump_routine(JmpTo6_DeleteObject2);
}

/* loc_39CAE: the hits (flash and sound) and the defeat */
static void check_hit(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collision_property) == 0) { defeated(); return; }
    if (tst8(a0 + o_collision_flags) != 0) return;
    if (tst8(a0 + o_flash) == 0) {
        mv8(a0 + o_flash, 0x20);
        move_w(D(0), 0xAC);
        call_routine(PlaySound);
        a0 = A[0];
    }
    A[1] = Normal_palette_line2_1;
    moveq(D(0), 0);
    if (tst16(A[1]) == 0) move_w(D(0), 0x0EEE);
    mv16(A[1], lo_w(M68K.d[0]));
    subi_m8(a0 + o_flash, 1);
    if (!flag(M68K_SR_Z)) return;
    clr16(Normal_palette_line2_1);
    set_collision();
}

/* loc_39D4A: the LED window follows the body */
static void align_window(void)
{
    moveq(D(0), 0x0C);
    moveq(D(1), -0x0C);
    if (btst(m68k_rd8(A[0] + o_render_flags), 0)) neg_w(D(0));
    A[1] = movea_w(A[0] + o_child3C);
    jump_routine(Obj_AlignChildXY);
}

/* loc_39D60: the dash's speed, the direction alternating */
static void set_dash_speed(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_dash_dir) == 0) neg_w(D(0));
    uint8_t v = (uint8_t)~m68k_rd8(a0 + o_dash_dir);
    ccr_logic(v, 8);
    m68k_wr8(a0 + o_dash_dir, v);
    mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
}

/* loc_39D72: the dash's braking */
static void brake(void)
{
    moveq(D(0), 0x20);
    if (!(tst16(A[0] + o_x_vel) & 0x8000)) neg_w(D(0));
    add_m16(A[0] + o_x_vel, lo_w(M68K.d[0]));
}

/* loc_39D82: the spread of shots */
static void fire(void)
{
    move_b(D(2), 0x4A);
    moveq(D(6), 7);
    A[2] = byte_39D92;
    jump_routine(Obj_CreateProjectiles);
}

/* loc_399D6: back to the pause between attacks */
static void to_pause(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_routine, 8);
    mv8(a0 + o_anim, 0);
    mv8(a0 + o_timer2A, 0x64);
    clr16(a0 + o_x_vel);
    A[1] = movea_w(a0 + o_child3E);
    mv8(A[1] + o_routine, 0x12);
    A[1] = movea_w(a0 + o_child3C);
    mv8(A[1] + o_routine, 0x18);
    moveq(D(0), -0x12);
    call_routine(JmpTo12_PlaySound);
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_3992E: the next dash's wind-up */
static void wind_up(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_timer2A, 0x20);
    A[1] = movea_w(a0 + o_child3E);
    mv8(A[1] + o_routine, 0x10);
    mv8(A[1] + o_anim, 1);
}

/* loc_39A7C: the landing */
static void land(void)
{
    uint32_t a0 = A[0];
    advance2();
    mv8(a0 + o_anim, 5);
    bchg_m8(a0 + o_render_flags, 0);
    clr16(a0 + o_x_vel);
    clr16(a0 + o_y_vel);
}

/* loc_39B1A / loc_39B84: on the floor */
static void touch_floor(void)
{
    uint32_t a0 = A[0];
    advance2();
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
    clr16(a0 + o_y_vel);
}

/* the falls: the floor check, gravity, the animation */
static void fall(void)
{
    call_routine(ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) touch_floor();
    add_m16(A[0] + o_y_vel, 0x38);
    animate();
}

/* the attack states (off_398F2), called by jsr */
static void attack_state(uint32_t s)
{
    uint32_t a0 = A[0];
    switch (s) {
    case 0x03991E:
        advance2();
        mv8(a0 + o_mapping_frame, 3);
        mv8(a0 + o_attacks, 2);
        wind_up();
        return;
    case 0x039946:
        if (!dec8_mi(a0 + o_timer2A)) return;
        advance2();
        mv8(a0 + o_timer2A, 0x40);
        mv8(a0 + o_anim, 1);
        move_w(D(0), 0x800);
        set_dash_speed();
        A[1] = movea_w(A[0] + o_child3E);
        mv8(A[1] + o_anim, 2);
        moveq(D(0), -0x44);
        jump_routine(JmpTo12_PlaySound);
        return;
    case 0x039976:
        if (dec8_mi(a0 + o_timer2A)) {
            subi_m8(a0 + o_attacks, 1);
            if (flag(M68K_SR_Z)) { to_pause(); return; }
            mv8(a0 + o_routine_secondary, 2);
            clr16(a0 + o_x_vel);
            wind_up();
            return;
        }
        if (cmpi8(a0 + o_timer2A, 0x20)) {
            mv8(a0 + o_anim, 2);
            A[1] = movea_w(a0 + o_child3E);
            mv8(A[1] + o_routine, 0x12);
        }
        brake();
        animate();
        a0 = A[0];
        if (!cmpi8(a0 + o_anim, 2)) return;
        if (!cmpi8(a0 + o_anim_frame, 2)) return;
        if (!cmpi8(a0 + o_anim_frame_duration, 3)) return;
        bchg_m8(a0 + o_render_flags, 0);
        return;
    case 0x039A0A:
        advance2();
        mv8(a0 + o_mapping_frame, 3);
        mv8(a0 + o_anim, 3);
        return;
    case 0x039A1C:
        animate();
        if (flag(M68K_SR_Z)) return;
        a0 = A[0];
        advance2();
        mv8(a0 + o_timer2A, 0x20);
        mv8(a0 + o_anim, 4);
        moveq(D(0), -0x50);
        call_routine(JmpTo12_PlaySound);
        jump_routine(JmpTo45_DisplaySprite);
        return;
    case 0x039A44:
    case 0x039AAA:
        if (!dec8_mi(a0 + o_timer2A)) { animate(); return; }
        advance2();
        mv8(a0 + o_timer2A, 0x40);
        move_w(D(0), s == 0x039A44 ? 0x800 : 0x400);
        set_dash_speed();
        return;
    case 0x039A68:
        if (dec8_mi(a0 + o_timer2A)) { land(); return; }
        brake();
        A[1] = off_39DE2;
        jump_routine(AnimateSprite_Checked);
        return;
    case 0x039A96:
        animate();
        if (!flag(M68K_SR_Z)) to_pause();
        return;
    case 0x039ACE:
        subi_m8(a0 + o_timer2A, 1);
        if (cmpi8(a0 + o_timer2A, 0x3C)) {
            advance2();
            mv16(a0 + o_y_vel, 0xFA00);
        }
        A[1] = off_39DE2;
        jump_routine(AnimateSprite_Checked);
        return;
    case 0x039AF4:
        if (dec8_mi(a0 + o_timer2A)) { land(); return; }
        fall();
        return;
    case 0x039B28:
        if (dec8_mi(a0 + o_timer2A)) { land(); return; }
        call_routine(ObjCheckFloorDist);
        add_m16(A[0] + o_y_pos, lo_w(M68K.d[1]));
        A[1] = off_39DE2;
        jump_routine(AnimateSprite_Checked);
        return;
    case 0x039B44:
        if (dec8_mi(a0 + o_timer2A)) { land(); return; }
        if (tst8(a0 + o_shot) == 0 && !(tst16(a0 + o_y_vel) & 0x8000)) {
            m68k_wr8(a0 + o_shot, 0xFF);           /* st: no flags */
            fire();
            moveq(D(0), -0x5E);
            call_routine(JmpTo12_PlaySound);
        }
        fall();
        return;
    default:
        call_routine(s);
        return;
    }
}

/* ObjAF_Init */
static void init(void)
{
    call_routine(LoadSubObject);
    uint32_t a0 = A[0];
    mv8(a0 + o_y_radius, 0x1B);
    mv8(a0 + o_x_radius, 0x10);
    mv8(a0 + o_collision_flags, 0);
    mv8(a0 + o_collision_property, 8);
    A[2] = ChildObject_39DC2;
    call_routine(LoadChildObject);
    mv8(A[1] + o_routine, 0x0E);
    A[2] = ChildObject_39DC6;
    call_routine(LoadChildObject);
    mv8(A[1] + o_routine, 0x14);
    A[2] = ChildObject_39DCA;
    call_routine(LoadChildObject);
    mv8(A[1] + o_routine, 0x1A);
}

/* loc_397AC: waits for the camera, then locks it */
static void wait_camera(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(Camera_X_pos));
    cmp_w(M68K.d[0], 0x224);
    if (flag(M68K_SR_C)) { jump_routine(JmpTo45_DisplaySprite); return; }
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_timer2A, 0x3C);
    mv16(a0 + o_y_vel, 0x100);
    move_w(D(0), 0x224);
    mv16(Camera_Min_X_pos, lo_w(M68K.d[0]));
    mv16(Camera_Max_X_pos, lo_w(M68K.d[0]));
    mv8(Current_Boss_ID, 9);
    moveq(D(0), -7);
    call_routine(JmpTo12_PlaySound);
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_397E6: the boss music after a pause */
static void wait_music(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer2A, 1);
    if (flag(M68K_SR_N)) {
        addi_m8(a0 + o_routine, 2);
        moveq(D(0), -0x6D);
        call_routine(JmpTo5_PlayMusic);
    }
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_397FE: the descent to the floor */
static void descend(void)
{
    move_b(D(0), m68k_rd8(Vint_runcount_3));
    and_b(D(0), 0x1F);
    if (flag(M68K_SR_Z)) {
        moveq(D(0), -0x24);
        call_routine(JmpTo12_PlaySound);
    }
    call_routine(ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) {
        uint32_t a0 = A[0];
        add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        mv16(a0 + o_y_vel, 0);
        mv8(a0 + o_collision_flags, 0x1A);
        bset_m8(a0 + o_status, 1);
        to_pause();
        return;
    }
    call_routine(JmpTo26_ObjectMove);
    moveq(D(0), 0);
    moveq(D(1), 0);
    A[1] = movea_w(A[0] + o_child3E);
    call_routine(Obj_AlignChildXY);
    align_window();
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_3984A: the pause between attacks; the next attack from the cycle */
static void pause_state(void)
{
    check_hit();
    update_collision();
    uint32_t a0 = A[0];
    subi_m8(a0 + o_timer2A, 1);
    if (flag(M68K_SR_Z)) {
        addi_m8(a0 + o_routine, 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_cycle));
        and_b(D(0), 0x0F);
        mv8(a0 + o_routine_secondary, m68k_rd8(byte_398B0 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        addi_m8(a0 + o_cycle, 1);
        clr8(a0 + o_shot);
        A[1] = movea_w(a0 + o_child3C);
        mv8(A[1] + o_routine, 0x16);
        jump_routine(JmpTo45_DisplaySprite);
        return;
    }
    if (cmpi8(a0 + o_timer2A, 0x32)) {
        moveq(D(0), -0x12);
        call_routine(JmpTo12_PlaySound);
        call_routine(JmpTo45_DisplaySprite);
    }
    call_routine(ObjCheckFloorDist);
    add_m16(A[0] + o_y_pos, lo_w(M68K.d[1]));
    animate();
    align_window();
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_398C0: the attacks */
static void attack(void)
{
    check_hit();
    update_collision();
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine_secondary));
    move_w(D(1), m68k_rd16(off_398F2 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    attack_state((off_398F2 + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu);
    moveq(D(0), 0);
    moveq(D(1), 0);
    A[1] = movea_w(A[0] + o_child3E);
    call_routine(Obj_AlignChildXY);
    align_window();
    call_routine(Obj_AlignChildXY);
    call_routine(JmpTo26_ObjectMove);
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_39B92: the explosions, then the camera and the music back */
static void exploding(void)
{
    uint32_t a0 = A[0];
    clr8(a0 + o_collision_flags);
    sub_m16(a0 + o_timer32, 1);
    if (!flag(M68K_SR_N)) {
        call_routine(JmpTo_Boss_LoadExplosion);
        jump_routine(JmpTo45_DisplaySprite);
        return;
    }
    mv16(Camera_Max_X_pos, 0x1000);
    addi_m8(Dynamic_Resize_Routine, 2);
    move_b(D(0), m68k_rd8(Level_Music));
    call_routine(JmpTo5_PlayMusic);
    jump_routine(JmpTo65_DeleteObject);
}

/* loc_39C50: the Death Egg Robot's button: lit by the leader's state */
static void button(void)
{
    uint32_t a0 = A[0];
    A[1] = movea_w(a0 + o_parent);
    A[2] = MainCharacter;
    if (btst(m68k_rd8(A[1] + o_status), 2)) {
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_anim, 1);
        jump_routine(JmpTo45_DisplaySprite);
        return;
    }
    mv8(a0 + o_anim, 2);
    if (cmpi8(A[2] + o_routine, 4)) {
        mv8(a0 + o_anim, 3);
    } else if (tst8(A[1] + o_collision_flags) == 0) {
        mv8(a0 + o_anim, 4);
    }
    A[1] = Ani_objAF_c;
    call_routine(JmpTo25_AnimateSprite);
    jump_routine(JmpTo45_DisplaySprite);
}

void abi_ObjAF(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(ObjAF_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (ObjAF_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x03975E: init(); break;
    case 0x0397AC: wait_camera(); break;
    case 0x0397E6: wait_music(); break;
    case 0x0397FE: descend(); break;
    case 0x03984A: pause_state(); break;
    case 0x0398C0: attack(); break;
    case 0x039B92: exploding(); break;
    case 0x039BBA:                                  /* the LED window's Init */
    case 0x039BEA:                                  /* the spikes' Init */
        call_routine(LoadSubObject);
        mv8(A[0] + o_width_pixels, 8);
        if (t == 0x039BBA) {
            mv8(A[0] + o_collision_flags, 0);
        } else {
            mv8(A[0] + o_mapping_frame, 0x0B);
            mv8(A[0] + o_priority, 3);
        }
        break;
    case 0x039BCC:                                  /* the LED window */
        A[1] = movea_w(a0 + o_parent);
        call_routine(InheritParentXYFlip);
        A[1] = off_39E30;
        call_routine(AnimateSprite_Checked);
        jump_routine(JmpTo45_DisplaySprite);
        break;
    case 0x039BE2: {                                /* hidden */
        uint8_t v = (uint8_t)(m68k_rd8(a0 + o_render_flags) & 0x7F);
        ccr_logic(v, 8);
        m68k_wr8(a0 + o_render_flags, v);
        break;
    }
    case 0x039C02: mv8(a0 + o_collision_flags, 0); break;
    case 0x039C0A: mv8(a0 + o_collision_flags, 0x98); break;
    case 0x039C12:                                  /* the button's Init */
        call_routine(LoadSubObject);
        a0 = A[0];
        mv8(a0 + o_mapping_frame, 4);
        mv16(a0 + o_x_pos, 0x2C0);
        mv16(a0 + o_y_pos, 0x139);
        break;
    case 0x039C2A:                                  /* waits for the boss to land */
        A[1] = movea_w(a0 + o_parent);
        if (bclr_m8(A[1] + o_status, 1)) addi_m8(a0 + o_routine, 2);
        jump_routine(JmpTo45_DisplaySprite);
        break;
    case 0x039C42:
        A[1] = Ani_objAF_c;
        call_routine(JmpTo25_AnimateSprite);
        jump_routine(JmpTo45_DisplaySprite);
        break;
    case 0x039C50: button(); break;
    case 0x039CA0:
        A[1] = Ani_objAF_c;
        call_routine(JmpTo25_AnimateSprite);
        jump_routine(JmpTo39_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
