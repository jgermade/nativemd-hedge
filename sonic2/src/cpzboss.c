/*
 * cpzboss.c - Sonic 2's object 5D: Chemical Plant's boss: a flier that pumps mega mack through
 * a pipe into a container and drops it on the player (s2disasm Obj5D; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2D734-2EA3C).
 */
#include "boss.h"

#define Obj5D_Index             0x02D742u
#define Obj5D_MainStates        0x02D984u
#define Obj5D_PipeStates        0x02DDB0u
#define Obj5D_PumpStates        0x02DE74u
#define Obj5D_DripperStates     0x02E092u
#define Obj5D_ContainerStates   0x02E1A0u
#define Obj5D_PieceOffsets      0x02E3ECu
#define Obj5D_GunkStates        0x02E688u
#define Obj5D_FlameFrames       0x02E94Au
#define Ani_obj5D               0x02EA3Cu
#define Obj5D_MapUnc_2EADC      0x02EADCu
#define Ani_obj5D_b             0x02ED5Cu
#define Obj5D_MapUnc_2ED8C      0x02ED8Cu
#define Obj5D_MapUnc_2EE88      0x02EE88u
#define Obj5D_MapUnc_2EEA0      0x02EEA0u

/* The boss. o_events: bit 1 hit, 2 it drops at the hit, 3 which side it goes to. o_work: 0 the
 * pipe out, 1 a drop fell, 2 the container moves, 3 it is full, 4 it is emptied, 5 it opens,
 * 6 gone, 7 the container has its floor. */
enum { o_events = 0x2D, o_work = 0x2E, o_x = 0x30, o_parent = 0x34, o_y = 0x38, o_countdown = 0x3C,
       o_flash_time = 0x3E, o_sine = 0x3F };
/* The parts: a time, or a pipe's segments left; the way along the pipe; its times over */
enum { o_wait = 0x2A, o_segments = 0x2C, o_shift = 0x2E, o_time = 0x30, o_along = 0x31, o_again = 0x32,
       o_offset_y = 0x38, o_done = 0x3C };

/* ---- The parts ---- */

static void id_and_parent(uint32_t parent)
{
    mv8(A[1] + o_id, 0x5D);
    mv32(A[1] + o_parent, parent);
}

static void look(uint32_t a, uint16_t tile, uint8_t priority)
{
    mv32(a + o_mappings, Obj5D_MapUnc_2EADC);
    mv16(a + o_art_tile, tile);
    mv8(a + o_render_flags, 4);
    mv8(a + o_width_pixels, 0x20);
    mv8(a + o_priority, priority);
}

/* a1 at this object's place, or this one at a1's */
static void place_long(uint32_t to, uint32_t from)
{
    mv32(to + o_x_pos, m68k_rd32(from + o_x_pos));
    mv32(to + o_y_pos, m68k_rd32(from + o_y_pos));
}
static void place(uint32_t to, uint32_t from)
{
    mv16(to + o_x_pos, m68k_rd16(from + o_x_pos));
    mv16(to + o_y_pos, m68k_rd16(from + o_y_pos));
}

/* A new part here, its parent this object */
static bool new_part(uint16_t tile, uint8_t priority)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return false;
    id_and_parent(A[0]);
    look(A[1], tile, priority);
    place_long(A[1], A[0]);
    return true;
}

/* A part thrown up when the boss blows up, to one side at random */
static void toss(uint32_t part)
{
    call_routine(S2_RandomNumber);
    asr_w(D(0), 8);
    asr_w(D(0), 6);
    mv16(part + o_x_vel, lo_w(M68K.d[0]));
    mv16(part + o_y_vel, 0xFC80);
}

/* And when it does, from the same number */
static void toss_time(uint32_t part)
{
    swap_l(D(0));
    addi_b(D(0), 0x1E);
    and_w(D(0), 0x7F);
    mv8(part + o_time, lo_b(M68K.d[0]));
}

static void animate_and_display(uint32_t scripts)
{
    animate(scripts);
    jump_routine(S2_DisplaySprite);
}

/* Is a's status bit 7 set: broken? */
static bool broken(uint32_t a) { return btst(m68k_rd8(a + o_status), 7); }

static void init(void)
{
    uint32_t a0 = A[0], a1;
    mv32(a0 + o_mappings, Obj5D_MapUnc_2ED8C);
    mv16(a0 + o_art_tile, 0x2420);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x20);
    mv16(a0 + o_x_pos, 0x2B80);
    mv16(a0 + o_y_pos, 0x4B0);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_collision_property, 8);
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y, m68k_rd16(a0 + o_y_pos));
    bclr_m8(a0 + o_events, 3);
    call_routine(Adjust2PArtPointer);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {                                   /* Robotnik */
        a1 = A[1];
        id_and_parent(a0);
        mv32(a0 + o_parent, a1);
        mv32(a1 + o_mappings, Obj5D_MapUnc_2ED8C);
        mv16(a1 + o_art_tile, 0x420);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_width_pixels, 0x20);
        mv8(a1 + o_priority, 3);
        place_long(a1, a0);
        mv8(a1 + o_routine, 0x16);
        mv8(a1 + o_anim, 1);
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        call_routine(Adjust2PArtPointer2);
        tst8(a0 + o_subtype);
        if (!f_mi()) {
            call_routine(S2_AllocateObjectAfterCurrent);
            if (f_eq()) {                           /* the exhaust's flame */
                a1 = A[1];
                id_and_parent(a0);
                mv32(a1 + o_mappings, Obj5D_MapUnc_2EE88);
                mv16(a1 + o_art_tile, 0x418);
                call_routine(Adjust2PArtPointer2);
                mv8(a0 + o_anim_frame_duration, 1);
                mv8(a1 + o_render_flags, 4);
                mv8(a1 + o_width_pixels, 0x20);
                mv8(a1 + o_priority, 3);
                place_long(a1, a0);
                mv8(a1 + o_routine, 0x18);
                mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
                if (new_part(0x2500, 2)) mv8(A[1] + o_routine, 0x12);   /* the pump */
            }
        }
    }
    if (new_part(0x2500, 4)) {                      /* the container */
        a1 = A[1];
        sub_m16(a1 + o_y_pos, 0x38);
        sub_m16(a1 + o_x_pos, 0x10);
        mv16(a1 + o_shift, 0xFFF0);
        addi_m8(a1 + o_routine, 0x10);
        mv8(a1 + o_anim, 6);
    }
    if (new_part(0x2500, 4)) mv8(A[1] + o_routine, 4);  /* the pipe */
}

/* ---- The boss ---- */

/* Obj5D_Main_Move */
static void move(void)
{
    uint32_t a0 = A[0];
    M68K.d[2] = m68k_rd32(a0 + o_x);
    M68K.d[3] = m68k_rd32(a0 + o_y);
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + o_x, M68K.d[2]);
    mv32(a0 + o_y, M68K.d[3]);
}

/* Obj5D_Main_Pos_and_Collision: up and down on a sine; its hits, which the touch code counts */
static void float_and_hits(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_sine));
    call_routine(S2_CalcSine);
    asr_w(D(0), 6);
    add_w(D(0), m68k_rd16(a0 + o_y));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv16(a0 + o_x_pos, m68k_rd16(a0 + o_x));
    addi_m8(a0 + o_sine, 2);
    cmp_m8(a0 + o_routine_secondary, 8);
    if (!f_cs()) return;
    tst8(a0 + o_status);
    if (!f_mi()) {
        if (tst8(a0 + o_collision_flags) != 0) return;
        if (boss_flash(a0 + o_flash_time, 0x20, 0x0F)) bclr_m8(a0 + o_events, 1);
        return;
    }
    moveq(D(0), 0x64);
    call_routine(S2_AddPoints);
    mv8(a0 + o_routine_secondary, 8);
    mv16(a0 + o_countdown, 0xB3);
    A[1] = m68k_rd32(a0 + o_parent);
    mv8(A[1] + o_anim, 4);
    moveq(D(0), 0x40);
    call_routine(S2_LoadPLC);
}

/* To its other side */
static void to_side(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), btst(m68k_rd8(a0 + o_events), 3) ? 0x2A50 : 0x2B30);
    move_w(D(1), M68K.d[0]);
    sub_w(D(0), m68k_rd16(a0 + o_x));
    if (f_mi()) neg_w(D(0));
    cmp_w(M68K.d[0], 3);
    if (f_gt()) {
        cmp_w(M68K.d[1], m68k_rd16(a0 + o_x));
        mv16(a0 + o_x_vel, f_gt() ? 0x300 : 0xFD00);
        move();
        return;
    }
    cmp_m16(a0 + o_y, 0x4C0);
    if (!f_eq()) return;
    mv16(a0 + o_x_vel, 0);
    mv16(a0 + o_y_vel, 0);
    addi_m8(a0 + o_routine_secondary, 2);
    bchg_m8(a0 + o_events, 3);
    bset_m8(a0 + o_work, 0);
}

/* The container over the player, a pixel a frame */
static void follow_player(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    add_w(D(0), 0x4C);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x));
    if (f_eq()) return;
    if (!f_gt()) {
        sub_m32(a0 + o_x, 0x10000);
        cmp_m16(a0 + o_x, 0x2A28);
        if (!f_gt()) mv16(a0 + o_x, 0x2A28);
    } else {
        addi_m32(a0 + o_x, 0x10000);
        cmp_m16(a0 + o_x, 0x2B70);
        if (!f_lt()) mv16(a0 + o_x, 0x2B70);
    }
}

static void recover(void)
{
    uint32_t a0 = A[0];
    add_m16(a0 + o_countdown, 1);
    if (f_eq()) {
        clr16(a0 + o_y_vel);
    } else if (f_mi()) {
        add_m16(a0 + o_y_vel, 0x18);
    } else {
        cmp_m16(a0 + o_countdown, 0x30);
        if (f_cs()) {
            sub_m16(a0 + o_y_vel, 8);
        } else if (f_eq()) {
            clr16(a0 + o_y_vel);
            boss_music_back();
        } else {
            cmp_m16(a0 + o_countdown, 0x38);
            if (!f_cs()) addi_m8(a0 + o_routine_secondary, 2);
        }
    }
    move();
}

static void explode(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_countdown, 1);
    if (!f_mi()) {
        abi_Boss_LoadExplosion();                   /* the same code, once more in this object */
        return;
    }
    bset_m8(a0 + o_status, 0);
    bclr_m8(a0 + o_status, 7);
    clr16(a0 + o_x_vel);
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_countdown, 0xFFDA);
}

/* False when it deletes itself (the original drops its return there) */
static bool retreat(void)
{
    uint32_t a0 = A[0];
    bset_m8(a0 + o_work, 6);
    mv16(a0 + o_x_vel, 0x400);
    mv16(a0 + o_y_vel, 0xFFC0);
    cmp_m16(Camera_Max_X_pos, 0x2C30);
    if (f_cs()) {
        add_m16(Camera_Max_X_pos, 2);
    } else if (!on_screen(a0)) {
        A[1] = m68k_rd32(a0 + o_parent);
        call_routine(S2_DeleteObject2);
        jump_routine(S2_DeleteObject);
        return false;
    }
    move();
    return true;
}

static void boss(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_routine_secondary, 8);
    if (f_lt()) {                                   /* to the player */
        move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        if (f_gt()) bset_m8(a0 + o_status, 0);
        else bclr_m8(a0 + o_status, 0);
    }
    uint32_t t = indexed(Obj5D_MainStates, a0 + o_routine_secondary);
    switch (t) {
    case 0x02DA62:                                  /* down */
        mv16(a0 + o_y_vel, 0x100);
        move();
        cmp_m16(a0 + o_y, 0x4C0);
        if (f_eq()) {
            mv16(a0 + o_y_vel, 0);
            addi_m8(a0 + o_routine_secondary, 2);
        }
        float_and_hits();
        break;
    case 0x02DB98: to_side(); float_and_hits(); break;
    case 0x02DC00:                                  /* while the pipe works */
        if (!btst(m68k_rd8(a0 + o_work), 0)) addi_m8(a0 + o_routine_secondary, 2);
        float_and_hits();
        break;
    case 0x02DC14: follow_player(); float_and_hits(); break;
    case 0x02D9B4: explode(); break;
    case 0x02D9D8: recover(); float_and_hits(); break;
    case 0x02DA22:
        if (!retreat()) return;
        float_and_hits();
        break;
    default: call_routine(t); break;
    }
    animate(Ani_obj5D_b);
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 3);
    andi_m8(a0 + o_render_flags, 0xFC);
    ori_m8(a0 + o_render_flags, lo_b(M68K.d[0]));
    jump_routine(S2_DisplaySprite);
}

/* ---- A part that falls off ---- */

static void falling_part(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_time, 0xF9);
    if (!f_eq()) {
        subi_m8(a0 + o_time, 1);
        if (f_gt()) {
            jump_routine(S2_DisplaySprite);
            return;
        }
        call_routine(S2_AllocateObject);
        if (f_eq()) {
            mv8(A[1] + o_id, 0x58);
            place(A[1], a0);
        }
        mv8(a0 + o_time, 0xF9);
        mv16(a0 + o_wait, 0x1E);
    }
    sub_m16(a0 + o_wait, 1);
    if (!f_mi()) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    M68K.d[3] = m68k_rd32(a0 + o_y_pos);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    add_m16(a0 + o_y_vel, 0x38);
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + o_y_pos, M68K.d[3]);
    ccr_cmp(M68K.d[3], 0x5800000, 32);
    jump_routine(f_cs() ? S2_MarkObjGone : S2_DeleteObject);
}

/* ---- The pump ---- */

/* Over the boss; when that breaks, three pieces */
static void pump(void)
{
    uint32_t a0 = A[0];
    if (!broken(a0)) {
        A[1] = m68k_rd32(a0 + o_parent);
        uint32_t a1 = A[1];
        place_long(a0, a1);
        mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
        mv8(a0 + o_status, m68k_rd8(a1 + o_status));
        animate_and_display(Ani_obj5D);
        return;
    }
    moveq(D(3), 0x22);
    mv8(a0 + o_time, 0x78);
    A[1] = m68k_rd32(a0 + o_parent);
    place(a0, A[1]);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[3]));
    mv8(a0 + o_routine, 0x14);
    toss(a0);
    moveq(D(2), 1);
    add_w(D(3), 1);
    do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x5D);
        mv32(a1 + o_mappings, Obj5D_MapUnc_2EADC);
        mv8(a1 + o_mapping_frame, lo_b(M68K.d[3]));
        mv8(a1 + o_routine, 0x14);
        mv16(a1 + o_art_tile, 0x2500);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_width_pixels, 0x20);
        mv8(a1 + o_priority, 2);
        place(a1, a0);
        mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        toss(a1);
        toss_time(a1);
        add_w(D(3), 1);
    } while (dbra(D(2)));
}

/* ---- The pipe ---- */

/* Obj5D_PipeSegment: at its place under the boss; a loose part when that breaks */
static void segment(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    A[2] = m68k_rd32(a1 + o_parent);
    if (broken(A[2])) {
        mv8(a0 + o_routine, 0x14);
        toss(a0);
        toss_time(a0);
        jump_routine(S2_DisplaySprite);
        return;
    }
    place(a0, a1);
    cmp_m8(a0 + o_routine_secondary, 4);
    if (f_eq()) add_m16(a0 + o_y_pos, 0x18);
    if (broken(a0)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_offset_y));
    add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
    animate_and_display(Ani_obj5D);
}

/* A segment a frame, 12: the first is this object */
static void pipe(void)
{
    uint32_t t = indexed(Obj5D_PipeStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02DDB4:
        A[1] = m68k_rd32(a0 + o_parent);
        if (!btst(m68k_rd8(A[1] + o_work), 0)) return;
        place(a0, A[1]);
        add_m16(a0 + o_y_pos, 0x18);
        mv16(a0 + o_segments, 0x0C);
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = a0;
        break;
    case 0x02DDE2:
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        mv32(A[1] + o_parent, a0);
        break;
    default: jump_routine(t); return;
    }
    sub_m16(a0 + o_segments, 1);
    if (f_lt()) {                                   /* all out: the pump */
        mv8(a0 + o_routine_secondary, 0);
        mv8(a0 + o_routine, 6);
    } else {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x5D);
        look(a1, 0x2500, 5);
        place(a1, a0);
        move_w(D(0), m68k_rd16(a0 + o_segments));
        sub_w(D(0), 0x0B);
        neg_w(D(0));
        lsl_w(D(0), 3);
        mv16(a1 + o_offset_y, lo_w(M68K.d[0]));
        add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
        mv8(a1 + o_anim, 1);
        cmp_m8(a1 + o_routine_secondary, 2);
        if (!f_eq()) mv8(a1 + o_routine, 0x0E);
    }
    segment();
}

/* The gunk's way up inside the pipe, twice; and the drops into the container */
static void pipe_pump(void)
{
    uint32_t t = indexed(Obj5D_PumpStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02DE7A: {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (f_eq()) {
            uint32_t a1 = A[1];
            mv8(a0 + o_routine, 0x0E);
            mv8(a1 + o_routine, 6);
            mv8(a1 + o_routine_secondary, 2);
            mv8(a1 + o_id, 0x5D);
            look(a1, 0x2500, 4);
            mv8(a1 + o_again, 2);
            place(a1, a0);
            move_w(D(0), 0x58);
            mv8(a1 + o_along, lo_b(M68K.d[0]));
            add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
            mv8(a1 + o_anim, 2);
            mv32(a1 + o_parent, a0);
            mv8(a1 + o_time, 0x12);
            call_routine(S2_AllocateObjectAfterCurrent);
            if (f_eq()) {
                mv8(A[1] + o_id, 0x5D);
                mv8(A[1] + o_routine, 0x0A);
                mv32(A[1] + o_parent, m68k_rd32(a0 + o_parent));
            }
        }
        segment();
        break;
    }
    case 0x02DF08:
        A[1] = m68k_rd32(a0 + o_parent);
        A[2] = m68k_rd32(A[1] + o_parent);
        if (broken(A[2])) {
            jump_routine(S2_DeleteObject);
            return;
        }
        place(a0, A[1]);
        subi_m8(a0 + o_time, 1);
        if (f_eq()) {
            mv8(a0 + o_time, 0x12);
            subi_m8(a0 + o_along, 8);
            if (f_eq()) {
                mv8(a0 + o_anim, 3);
                mv8(a0 + o_time, 0x0C);
            } else if (f_mi()) {                    /* past the top */
                mv8(a0 + o_time, 6);
                mv8(a0 + o_routine_secondary, 4);
                return;
            }
        }
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_along));
        add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
        animate_and_display(Ani_obj5D);
        break;
    case 0x02DF76:
        subi_m8(a0 + o_time, 1);
        if (!f_eq()) return;
        subi_m8(a0 + o_again, 1);
        if (!f_eq()) {
            mv8(a0 + o_anim, 2);
            mv8(a0 + o_time, 0x12);
            mv8(a0 + o_routine_secondary, 2);
            mv8(a0 + o_along, 0x58);
        }
        A[1] = m68k_rd32(a0 + o_parent);
        mv8(A[1] + o_routine, 8);
        mv8(A[1] + o_along, 0x58);
        jump_routine(S2_DeleteObject);
        break;
    default: jump_routine(t); break;
    }
}

/* Its segments in again, from the lowest: the object 5D at that height is told to go. (The
 * original looks for it with d7, the objects' loop's own counter, and once it meets another
 * object there it does not look further.) */
static void pipe_retract(void)
{
    uint32_t a0 = A[0];
    bool found = false;
    if (tst8(a0 + o_done) != 0) {
        A[1] = a0;
        found = true;
    } else {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_along));
        add_w(D(0), m68k_rd16(a0 + o_y_pos));
        A[1] = MainCharacter;
        moveq(D(1), 0x7F);
        do {
            cmp_w(M68K.d[0], m68k_rd16(A[1] + o_y_pos));
            if (f_eq()) {
                moveq(D(7), 0);
                move_b(D(7), 0x5D);
                cmp_b(M68K.d[7], m68k_rd8(A[1]));
                if (f_eq()) {
                    found = true;
                    break;
                }
            } else {
                A[1] += 0x40;
            }
        } while (dbra(D(1)));
    }
    if (found) {
        bset_m8(A[1] + o_status, 7);
        subi_m8(a0 + o_along, 8);
        if (f_eq()) st8(a0 + o_done);
    }
    segment();
}

/* The drops from the pipe's end into the container, 12 */
static void dripper(void)
{
    uint32_t a0 = A[0], a1;
    if (broken(a0)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    uint32_t t = indexed(Obj5D_DripperStates, a0 + o_routine_secondary);
    switch (t) {
    case 0x02E098:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_id, 0x5D);
        look(a0, 0x6500, 4);
        A[1] = m68k_rd32(a0 + o_parent);
        place(a0, A[1]);
        mv8(a0 + o_time, 0x0F);
        mv8(a0 + o_anim, 4);
        /* fall through */
    case 0x02E0DE:
        subi_m8(a0 + o_time, 1);
        if (f_eq()) {
            mv8(a0 + o_anim, 5);
            mv8(a0 + o_time, 4);
            addi_m8(a0 + o_routine_secondary, 2);
            sub_m16(a0 + o_y_pos, 0x24);
            sub_m16(a0 + o_x_pos, 2);
            return;
        }
        A[1] = m68k_rd32(a0 + o_parent);
        a1 = A[1];
        place(a0, a1);
        mv8(a0 + o_status, m68k_rd8(a1 + o_status));
        mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
        break;
    case 0x02E130:
        subi_m8(a0 + o_time, 1);
        if (f_eq()) {
            mv8(a0 + o_routine_secondary, 0);
            A[1] = m68k_rd32(a0 + o_parent);
            bset_m8(A[1] + o_work, 1);
            addi_m8(a0 + o_done, 1);
            cmp_m8(a0 + o_done, 0x0C);
            if (!f_lt()) jump_routine(S2_DeleteObject);
            return;
        }
        A[1] = m68k_rd32(a0 + o_parent);
        place(a0, A[1]);
        sub_m16(a0 + o_y_pos, 0x24);
        sub_m16(a0 + o_x_pos, 2);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) add_m16(a0 + o_x_pos, 4);
        break;
    default: jump_routine(t); return;
    }
    animate_and_display(Ani_obj5D);
}

/* ---- The container ---- */

/* loc_2E4CE: out over the player and back; back, another pipe */
static void container_move(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    moveq(D(0), 1);
    if (!btst(m68k_rd8(a1 + o_work), 4)) moveq(D(0), -1);
    cmp_m16(a0 + o_shift, 0xFFF0);
    if (f_eq() && bclr_m8(a1 + o_work, 4)) {
        bclr_m8(a1 + o_work, 2);
        clr8(a0 + o_routine_secondary);
        A[2] = a1;
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        a1 = A[1];
        mv8(a1 + o_id, 0x5D);
        mv32(a1 + o_parent, m68k_rd32(a0 + o_parent));
        look(a1, 0x2500, 4);
        place_long(a1, a0);
        mv8(a1 + o_routine, 4);
        mv8(a0 + o_routine_secondary, 0);
        return;
    }
    move_w(D(1), m68k_rd16(a0 + o_shift));
    cmp_w(M68K.d[1], 0xFFD8);
    if (!f_lt()) {
        mv8(a0 + o_anim, 6);
    } else {
        cmp_w(M68K.d[1], 0xFFC0);
        if (!f_lt()) {
            mv8(a0 + o_anim, 7);
        } else {
            mv8(a0 + o_anim, 8);
            cmp_w(M68K.d[1], 0xFFA8);
            if (f_lt()) {
                mv16(a0 + o_shift, 0xFFA8);
                if (btst(m68k_rd8(a0 + o_render_flags), 0)) mv16(a0 + o_shift, 0x58);
            } else if (f_eq() && !btst(m68k_rd8(a1 + o_work), 4)) {
                return;
            }
        }
    }
    add_m16(a0 + o_shift, lo_w(M68K.d[0]));
}

/* loc_2E3F2: over a player, or at a hit, it opens. a1 as container_move left it: the boss, or
 * the new pipe. */
static void container_drop(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (btst(m68k_rd8(a1 + o_work), 3)) return;
    if (btst(m68k_rd8(a1 + o_work), 4)) return;
    cmp_m16(a0 + o_shift, 0xFFEC);
    if (!f_lt()) {
        if (!btst(m68k_rd8(a1 + o_events), 1)) return;
        bclr_m8(a1 + o_events, 1);
        bset_m8(a1 + o_events, 2);
    } else {
        cmp_m16(a0 + o_shift, 0xFFC0);
        if (!f_lt()) return;
        move_w(D(1), m68k_rd16(MainCharacter + o_x_pos));
        sub_w(D(1), 8);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) {
            add_w(D(1), m68k_rd16(a0 + o_shift));
            sub_w(D(1), m68k_rd16(a0 + o_x_pos));
            if (f_gt()) return;
            cmp_w(M68K.d[1], 0xFFE8);
            if (f_lt()) return;
        } else {
            sub_w(D(1), m68k_rd16(a0 + o_shift));
            sub_w(D(1), m68k_rd16(a0 + o_x_pos));
            if (f_lt()) return;
            cmp_w(M68K.d[1], 0x18);
            if (f_gt()) return;
        }
    }
    bset_m8(a1 + o_work, 5);
    bclr_m8(a1 + o_work, 2);
    mv16(a0 + o_wait, 0x12);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    a1 = A[1];
    id_and_parent(a0);
    mv8(a1 + o_routine, 0x10);
    mv8(a1 + o_routine_secondary, 8);
    look(a1, 0x2500, 5);
    place_long(a1, a0);
    mv8(a1 + o_anim, 0x0B);
    mv16(a1 + o_wait, 0x24);
}

static void container_init(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    if (!btst(m68k_rd8(A[1] + o_work), 7)) {
        bset_m8(A[1] + o_work, 7);
        if (new_part(0x2500, 4)) {                  /* its floor */
            mv8(A[1] + o_routine, 0x10);
            mv8(A[1] + o_routine_secondary, 4);
            mv8(A[1] + o_anim, 9);
        }
    }
    if (new_part(0x6500, 4)) {                      /* what is in it */
        addi_m8(A[1] + o_routine, 0x10);
        mv8(A[1] + o_routine_secondary, 6);
    }
    addi_m8(a0 + o_routine_secondary, 2);
}

static void container_main(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    place(a0, A[1]);
    sub_m16(a0 + o_y_pos, 0x38);
    if (broken(a0)) {
        mv8(a0 + o_routine_secondary, 0x0A);
    } else if (btst(m68k_rd8(A[1] + o_work), 2)) {
        container_move();
        container_drop();
    } else if (btst(m68k_rd8(A[1] + o_work), 5)) {
        sub_m16(a0 + o_wait, 1);
        if (f_eq()) {
            bclr_m8(A[1] + o_work, 5);
            bset_m8(A[1] + o_work, 3);
            bset_m8(A[1] + o_work, 4);
        }
    }
    A[1] = m68k_rd32(a0 + o_parent);
    mv8(a0 + o_status, m68k_rd8(A[1] + o_status));
    mv8(a0 + o_render_flags, m68k_rd8(A[1] + o_render_flags));
    move_w(D(0), m68k_rd16(a0 + o_shift));
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(0));
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    animate_and_display(Ani_obj5D);
}

/* It breaks: itself, and a piece for each 24 pixels of its arm */
static void container_falls(void)
{
    uint32_t a0 = A[0], saved = M68K.d[7];
    mv8(a0 + o_time, 0x1E);
    A[1] = m68k_rd32(a0 + o_parent);
    place(a0, A[1]);
    sub_m16(a0 + o_y_pos, 0x38);
    move_w(D(0), m68k_rd16(a0 + o_shift));
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(0));
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    mv8(a0 + o_mapping_frame, 0x20);
    mv8(a0 + o_routine, 0x14);
    toss(a0);
    moveq(D(7), 0);
    move_w(D(0), m68k_rd16(a0 + o_shift));
    int pieces = 0;
    for (; pieces < 3; pieces++) {
        add_w(D(0), 0x18);
        if (!f_lt()) break;
    }
    for (int i = 0; i < pieces; i++) add_w(D(7), 1);
    sub_w(D(7), 1);
    if (!f_mi()) {
        do {
            call_routine(S2_AllocateObject);
            if (!f_eq()) {                          /* the original leaves d7 on the stack: it */
                call_routine(S2_DeleteObject);      /* returns to that */
                jump_routine(saved);
                return;
            }
            uint32_t a1 = A[1];
            mv8(a1 + o_id, 0x5D);
            mv32(a1 + o_mappings, Obj5D_MapUnc_2EADC);
            mv8(a1 + o_mapping_frame, 0x21);
            mv8(a1 + o_routine, 0x14);
            mv16(a1 + o_art_tile, 0x2500);
            mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
            mv8(a1 + o_width_pixels, 0x20);
            mv8(a1 + o_priority, 2);
            place(a1, a0);
            add_m16(a1 + o_y_pos, 8);
            move_w(D(2), M68K.d[7]);
            add_w(D(2), M68K.d[2]);
            move_w(D(3), m68k_rd16(Obj5D_PieceOffsets + idx(M68K.d[2])));
            if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(3));
            add_m16(a1 + o_x_pos, lo_w(M68K.d[3]));
            toss(a1);
            toss_time(a1);
        } while (dbra(D(7)));
    }
    M68K.d[7] = saved;
    jump_routine(S2_DisplaySprite);
}

/* Obj5D_Container_Floor_End: a part of the container, at its place */
static void on_container(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    place(a0, a1);
    mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    mv8(a0 + o_status, m68k_rd8(a1 + o_status));
    animate_and_display(Ani_obj5D);
}

/* What is in it: higher with each drop; full, the container goes; open, it falls */
static void container_fill(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    M68K.d[0] = m68k_rd32(A[1] + o_parent);
    ccr_logic(M68K.d[0], 32);
    if (f_eq()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    A[1] = M68K.d[0];
    if (bclr_m8(A[1] + o_work, 3)) {
        mv8(a0 + o_routine, 0x0C);
        mv8(a0 + o_routine_secondary, 0);
        mv8(a0 + o_collision_flags, 0x87);
    } else if (!bclr_m8(A[1] + o_work, 1)) {
        if (tst8(a0 + o_anim) == 0) return;
    } else {
        if (tst8(a0 + o_anim) == 0) mv8(a0 + o_anim, 0x0B);
        addi_m8(a0 + o_anim, 1);
        cmp_m8(a0 + o_anim, 0x17);
        if (!f_lt()) {
            bclr_m8(A[1] + o_work, 0);
            bset_m8(A[1] + o_work, 2);
        }
    }
    on_container();
}

static void container(void)
{
    uint32_t t = indexed(Obj5D_ContainerStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02E1AC: container_init(); container_main(); return;
    case 0x02E25C: container_main(); return;
    case 0x02E2E8: container_falls(); return;
    case 0x02E610: case 0x02E5A4: case 0x02E666: break;
    default: jump_routine(t); return;
    }
    if (broken(a0)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    if (t == 0x02E5A4) {
        container_fill();
        return;
    }
    if (t == 0x02E610) {                            /* the floor, open */
        A[1] = m68k_rd32(a0 + o_parent);
        A[1] = m68k_rd32(A[1] + o_parent);
        if (btst(m68k_rd8(A[1] + o_work), 5)) {
            cmp_m8(a0 + o_anim, 9);
            if (f_eq()) mv8(a0 + o_anim, 0x0A);
        }
    } else {                                        /* the other half, for a time */
        sub_m16(a0 + o_wait, 1);
        if (f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
    }
    on_container();
}

/* ---- What it drops ---- */

/* The container goes back */
static void emptied(void)
{
    A[1] = m68k_rd32(A[0] + o_parent);
    A[1] = m68k_rd32(A[1] + o_parent);
    bset_m8(A[1] + o_work, 2);
    bset_m8(A[1] + o_work, 4);
    mv8(A[1] + o_routine_secondary, 2);
}

static void gunk_falls(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMoveAndFall);
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (!f_mi()) {
        cmp_m16(a0 + o_y_pos, 0x518);
        if (!f_lt()) {
            emptied();
            jump_routine(S2_DeleteObject);
            return;
        }
        animate_and_display(Ani_obj5D);
        return;
    }
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
    emptied();
    addi_m8(a0 + o_routine_secondary, 2);
    mv8(a0 + o_subtype, 0);
    move_w(D(0), 0xE6);
    call_routine(S2_PlaySound);
    jump_routine(S2_DisplaySprite);
}

/* Dropped at a hit: over Robotnik himself */
static void gunk_covers(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (f_mi()) {
        addi_m8(a0 + o_mapping_frame, 1);
        mv8(a0 + o_anim_frame_duration, 8);
        cmp_m8(a0 + o_mapping_frame, 0x27);
        if (f_gt()) {
            emptied();
            jump_routine(S2_DeleteObject);
            return;
        }
        if (f_eq()) addi_m8(a0 + o_anim_frame_duration, 0x0C);
    }
    A[1] = m68k_rd32(a0 + o_parent);
    A[1] = m68k_rd32(A[1] + o_parent);
    place(a0, A[1]);
    jump_routine(S2_DisplaySprite);
}

/* It splashes: this object and four more */
static void droplets(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (!f_eq()) {
        call_routine(S2_ObjectMoveAndFall);
        call_routine(S2_ObjCheckFloorDist);
        tst_w(M68K.d[1]);
        jump_routine(f_mi() ? S2_DeleteObject : S2_MarkObjGone);
        return;
    }
    add_m16(a0 + o_y_pos, 0x18);
    add_m16(a0 + o_x_pos, 0x0C);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) sub_m16(a0 + o_x_pos, 0x18);
    mv8(a0 + o_y_radius, 4);
    mv8(a0 + o_x_radius, 4);
    addi_m8(a0 + o_subtype, 1);
    mv8(a0 + o_mapping_frame, 9);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    lsr_w(D(0), 1);
    neg_w(D(0));
    mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
    call_routine(S2_RandomNumber);
    asr_w(D(0), 6);
    if (!f_mi()) add_w(D(0), 0x200);
    add_w(D(0), 0xFF00);
    mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
    mv8(a0 + o_collision_flags, 0);
    moveq(D(3), 3);
    do {
        if (!new_part(0x6500, 2)) break;
        uint32_t a1 = A[1];
        mv8(a1 + o_y_radius, 4);
        mv8(a1 + o_x_radius, 4);
        mv8(a1 + o_mapping_frame, 9);
        mv8(a1 + o_routine, 0x0C);
        mv8(a1 + o_routine_secondary, 4);
        mv8(a1 + o_subtype, 1);
        mv16(a1 + o_y_vel, m68k_rd16(a0 + o_y_vel));
        mv8(a1 + o_collision_flags, m68k_rd8(a0 + o_collision_flags));
        call_routine(S2_RandomNumber);
        asr_w(D(0), 6);
        if (!f_mi()) add_w(D(0), 0x80);
        add_w(D(0), 0xFF80);
        mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
        swap_l(D(0));
        and_w(D(0), 0x3FF);
        sub_m16(a1 + o_y_vel, lo_w(M68K.d[0]));
    } while (dbra(D(3)));
    jump_routine(S2_DisplaySprite);
}

static void gunk(void)
{
    uint32_t t = indexed(Obj5D_GunkStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02E692:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_y_radius, 0x20);
        mv8(a0 + o_anim, 0x19);
        mv16(a0 + o_y_vel, 0);
        A[1] = m68k_rd32(a0 + o_parent);
        A[1] = m68k_rd32(A[1] + o_parent);
        if (btst(m68k_rd8(A[1] + o_events), 2)) {
            bclr_m8(A[1] + o_events, 2);
            mv8(a0 + o_routine_secondary, 6);
            mv16(a0 + o_wait, 9);
        }
        gunk_falls();
        break;
    case 0x02E6CA: gunk_falls(); break;
    case 0x02E7D0: droplets(); break;
    case 0x02E746:
        sub_m16(a0 + o_wait, 1);
        if (!f_mi()) {
            call_routine(S2_ObjectMove);
            animate_and_display(Ani_obj5D);
            break;
        }
        mv8(a0 + o_priority, 2);
        mv8(a0 + o_mapping_frame, 0x25);
        A[1] = m68k_rd32(a0 + o_parent);
        A[1] = m68k_rd32(A[1] + o_parent);
        place(a0, A[1]);
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim_frame_duration, 8);
        gunk_covers();
        break;
    case 0x02E790: gunk_covers(); break;
    default: jump_routine(t); break;
    }
}

/* ---- Robotnik, the exhaust, and its smoke at the end ---- */

static void robotnik(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    place_long(a0, a1);
    mv8(a0 + o_status, m68k_rd8(a1 + o_status));
    mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    move_b(D(0), m68k_rd8(a1 + o_flash_time));
    cmp_b(M68K.d[0], 0x1F);
    if (f_eq()) mv8(a0 + o_anim, 2);
    cmp_m8(MainCharacter + o_routine, 4);
    if (!f_eq()) cmp_m8(Sidekick + o_routine, 4);
    if (f_eq()) mv8(a0 + o_anim, 3);
    animate_and_display(Ani_obj5D_b);
}

/* The smoke's place behind the boss */
static void smoke_place(void)
{
    uint32_t a0 = A[0];
    place(a0, A[1]);
    add_m16(a0 + o_y_pos, 4);
    sub_m16(a0 + o_x_pos, 0x28);
}

static void flame(void)
{
    uint32_t a0 = A[0];
    if (broken(a0)) {
        A[1] = m68k_rd32(a0 + o_parent);
        if (!btst(m68k_rd8(A[1] + o_work), 6)) return;
        addi_m8(a0 + o_routine_secondary, 2);
        mv32(a0 + o_mappings, Obj5D_MapUnc_2EEA0);
        mv16(a0 + o_art_tile, 0x418);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_mapping_frame, 0);
        mv8(a0 + o_anim_frame_duration, 5);
        A[1] = m68k_rd32(a0 + o_parent);
        smoke_place();
        return;
    }
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    place_long(a0, a1);
    mv8(a0 + o_status, m68k_rd8(a1 + o_status));
    mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (f_mi()) {
        mv8(a0 + o_anim_frame_duration, 1);
        move_b(D(0), m68k_rd8(a0 + o_wait));
        add_b(D(0), 1);
        cmp_b(M68K.d[0], 2);
        if (f_gt()) moveq(D(0), 0);
        mv8(a0 + o_mapping_frame, m68k_rd8(Obj5D_FlameFrames + idx(M68K.d[0])));
        mv8(a0 + o_wait, lo_b(M68K.d[0]));
    }
    cmp_m8(a0 + o_mapping_frame, 0xFF);
    if (!f_eq()) jump_routine(S2_DisplaySprite);
    else mv8(a0 + o_mapping_frame, 0);
}

static void smoke(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (f_mi()) {
        mv8(a0 + o_anim_frame_duration, 5);
        addi_m8(a0 + o_mapping_frame, 1);
        cmp_m8(a0 + o_mapping_frame, 4);
        if (f_eq()) {
            mv8(a0 + o_mapping_frame, 0);
            A[1] = m68k_rd32(a0 + o_parent);
            move_b(D(0), m68k_rd8(A[1]));
            if (f_eq()) {
                jump_routine(S2_DeleteObject);
                return;
            }
            smoke_place();
        }
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj5D(void)
{
    uint32_t t = indexed(Obj5D_Index, A[0] + o_routine);
    switch (t) {
    case 0x02D75E: init(); break;
    case 0x02D94E: boss(); break;
    case 0x02DDA2: pipe(); break;
    case 0x02DE66: pipe_pump(); break;
    case 0x02DFB2: pipe_retract(); break;
    case 0x02E07A: dripper(); break;
    case 0x02E67A: gunk(); break;
    case 0x02DFFE: segment(); break;
    case 0x02E192: container(); break;
    case 0x02DCB6: pump(); break;
    case 0x02DC5E: falling_part(); break;
    case 0x02E8F6: robotnik(); break;
    case 0x02E94E: flame(); break;
    case 0x02E9F6: smoke(); break;
    default: jump_routine(t); break;
    }
}
