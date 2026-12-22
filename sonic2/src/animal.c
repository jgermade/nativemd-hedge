/*
 * animal.c - Sonic 2's object 28: the animals (s2disasm Obj28; REV01): those a badnik or an
 * egg prison lets go (one of the zone's two, at random, with the badnik's points; falling
 * out, then running away hopping or flying) and Sonic 1's ending ones (subtypes $A up, never
 * placed in Sonic 2): walking, hopping or flying on the spot or away once Sonic is near.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1188C-11DC6).
 */
#include "objops.h"

#define Obj28_Index                 0x01189Au
#define Obj28_ZoneAnimals           0x0118CEu
#define Obj28_Properties            0x0118F0u
#define Obj28_EndingSpeeds          0x011950u
#define Obj28_EndingMaps            0x01197Cu
#define Obj28_EndingTiles           0x0119A8u
#define JmpTo_RandomNumber          0x011F3Cu

enum { o_turn = 0x29, o_type = 0x30, o_run_x = 0x32, o_run_y = 0x34, o_wait = 0x36,
       o_from_prison = 0x38, o_points = 0x3E };

/* The fields every animal starts with */
static void common_fields(void)
{
    call_routine(Adjust2PArtPointer);
    uint32_t a0 = A[0];
    mv8(a0 + o_y_radius, 0x0C);
    mv8(a0 + o_render_flags, 4);
    bset_m8(a0 + o_render_flags, 0);
    mv8(a0 + o_priority, 6);
    mv8(a0 + o_width_pixels, 8);
    mv8(a0 + o_anim_frame_duration, 7);
}

/* Obj28_Ending's Init: subtype $A up */
static void init_ending(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    add_w(D(0), M68K.d[0]);
    mv8(a0 + o_routine, lo_b(M68K.d[0]));
    sub_w(D(0), 0x14);
    mv16(a0 + o_art_tile, m68k_rd16(Obj28_EndingTiles + idx(M68K.d[0])));
    add_w(D(0), M68K.d[0]);
    mv32(a0 + o_mappings, m68k_rd32(Obj28_EndingMaps + idx(M68K.d[0])));
    A[1] = Obj28_EndingSpeeds;
    uint32_t speed = A[1] + idx(M68K.d[0]);
    mv16(a0 + o_run_x, m68k_rd16(speed));
    mv16(a0 + o_x_vel, m68k_rd16(speed));
    mv16(a0 + o_run_y, m68k_rd16(speed + 2));
    mv16(a0 + o_y_vel, m68k_rd16(speed + 2));
    common_fields();
    jump_routine(S2_DisplaySprite);
}

static void init(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_subtype) != 0) { init_ending(); return; }
    addi_m8(a0 + o_routine, 2);
    call_routine(JmpTo_RandomNumber);
    a0 = A[0];
    mv16(a0 + o_art_tile, 0x580);
    and_w(D(0), 1);
    if (!f_eq()) mv16(a0 + o_art_tile, 0x594);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Current_Zone));
    add_w(D(1), M68K.d[1]);
    add_w(D(1), M68K.d[0]);
    A[1] = Obj28_ZoneAnimals;
    move_b(D(0), m68k_rd8(A[1] + idx(M68K.d[1])));
    mv8(a0 + o_type, lo_b(M68K.d[0]));
    lsl_w(D(0), 3);
    A[1] = Obj28_Properties;
    A[1] += sext_w(M68K.d[0]);
    mv16(a0 + o_run_x, m68k_rd16(A[1]));
    mv16(a0 + o_run_y, m68k_rd16(A[1] + 2));
    mv32(a0 + o_mappings, m68k_rd32(A[1] + 4));
    A[1] += 8;
    common_fields();
    a0 = A[0];
    mv8(a0 + o_mapping_frame, 2);
    mv16(a0 + o_y_vel, 0xFC00);
    if (tst8(a0 + o_from_prison) != 0) {
        mv8(a0 + o_routine, 0x1C);
        clr16(a0 + o_x_vel);
        jump_routine(S2_DisplaySprite);
        return;
    }
    call_routine(S2_AllocateObject);
    if (f_eq()) {                                   /* the points */
        a0 = A[0];
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x29);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        move_w(D(0), m68k_rd16(a0 + o_points));
        lsr_w(D(0), 1);
        mv8(a1 + o_mapping_frame, lo_b(M68K.d[0]));
    }
    jump_routine(S2_DisplaySprite);
}

static bool on_floor(void)                          /* bpl past the landing when false */
{
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    return f_mi();
}

/* On the floor by d1, up again at its own speed */
static void hop(void)
{
    add_m16(A[0] + o_y_pos, lo_w(M68K.d[1]));
    mv16(A[0] + o_y_vel, m68k_rd16(A[0] + o_run_y));
}

static void turn(void)
{
    neg_m16(A[0] + o_x_vel);
    bchg_m8(A[0] + o_render_flags, 0);
}

/* The wings: the two frames in turn */
static void flap(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!f_mi()) return;
    mv8(a0 + o_anim_frame_duration, 1);
    addi_m8(a0 + o_mapping_frame, 1);
    andi_m8(a0 + o_mapping_frame, 1);
}

static void gravity_move(void)
{
    call_routine(S2_ObjectMove);
    add_m16(A[0] + o_y_vel, 0x18);
}

/* Animal_Fall's first half: down at 0 or below, and landing */
static void hop_frames(void)
{
    mv8(A[0] + o_mapping_frame, 1);
    tst16(A[0] + o_y_vel);
    if (f_mi()) return;
    mv8(A[0] + o_mapping_frame, 0);
    if (on_floor()) hop();
}

/* sub_11DA0: facing Sonic */
static void face_sonic(void)
{
    uint32_t a0 = A[0];
    bset_m8(a0 + o_render_flags, 0);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    if (f_cs()) bclr_m8(a0 + o_render_flags, 0);
}

/* ChkAnimalInRange: Sonic's x less the animal's, less $B8 */
static void range(void)
{
    move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    sub_w(D(0), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(0), 0xB8);
}

/* loc_11BD8: the ending's, deleted off screen less than $180 pixels right of Sonic */
static void ending_display(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    if (!f_cs()) {
        sub_w(D(0), 0x180);
        if (f_mi()) {
            tst8(a0 + o_render_flags);
            if (!f_mi()) {
                jump_routine(S2_DeleteObject);
                return;
            }
        }
    }
    jump_routine(S2_DisplaySprite);
}

/* The end of Walk and Fly */
static void run_display(void)
{
    if (tst8(A[0] + o_subtype) != 0) { ending_display(); return; }
    tst8(A[0] + o_render_flags);
    jump_routine(f_mi() ? S2_DisplaySprite : S2_DeleteObject);
}

/* loc_11ADE: out of the badnik, until the floor */
static void fall_out(void)
{
    tst8(A[0] + o_render_flags);
    if (!f_mi()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    call_routine(S2_ObjectMoveAndFall);
    tst16(A[0] + o_y_vel);
    if (!f_mi() && on_floor()) {
        uint32_t a0 = A[0];
        add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        mv16(a0 + o_x_vel, m68k_rd16(a0 + o_run_x));
        mv16(a0 + o_y_vel, m68k_rd16(a0 + o_run_y));
        mv8(a0 + o_mapping_frame, 1);
        move_b(D(0), m68k_rd8(a0 + o_type));
        add_b(D(0), M68K.d[0]);
        addi_b(D(0), 4);
        mv8(a0 + o_routine, lo_b(M68K.d[0]));
        if (tst8(a0 + o_from_prison) != 0 && btst(m68k_rd8(W(0xFE0F)), 4)) turn();
    }
    jump_routine(S2_DisplaySprite);
}

static void walk(void)
{
    call_routine(S2_ObjectMoveAndFall);
    hop_frames();
    run_display();
}

static void fly(void)
{
    gravity_move();
    tst16(A[0] + o_y_vel);
    if (!f_mi() && on_floor()) {
        hop();
        if (tst8(A[0] + o_subtype) != 0) {
            cmp_m8(A[0] + o_subtype, 0x0A);
            if (!f_eq()) turn();
        }
    }
    flap();
    run_display();
}

/* loc_11BF4: an egg prison's, waiting its turn */
static void prison(void)
{
    uint32_t a0 = A[0];
    tst8(a0 + o_render_flags);
    if (!f_mi()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    sub_m16(a0 + o_wait, 1);
    if (f_eq()) {
        mv8(a0 + o_routine, 2);
        mv8(a0 + o_priority, 1);
    }
    jump_routine(S2_DisplaySprite);
}

/* Off at its own speed, as routine r */
static void start(uint8_t r)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_x_vel, m68k_rd16(a0 + o_run_x));
    mv16(a0 + o_y_vel, m68k_rd16(a0 + o_run_y));
    mv8(a0 + o_routine, r);
}

/* Still in x, for good */
static void stand(void)
{
    clr16(A[0] + o_x_vel);
    clr16(A[0] + o_run_x);
}

/* The second landing in turn, the way changed */
static void every_other_turn(void)
{
    not_m8(A[0] + o_turn);
    if (f_eq()) turn();
}

void abi_Obj28(void)
{
    uint32_t t = indexed(Obj28_Index, A[0] + o_routine);
    switch (t) {
    case 0x0119BE: init(); return;
    case 0x011ADE: fall_out(); return;
    case 0x011B38: walk(); return;
    case 0x011B74: fly(); return;
    case 0x011BF4: prison(); return;
    case 0x011C14:                                  /* flies away once Sonic is near */
        range();
        if (f_cs()) {
            start(0x0E);
            fly();
            return;
        }
        break;
    case 0x011C34:                                  /* flies on the spot */
        range();
        if (f_mi()) {
            stand();
            gravity_move();
            hop_frames();
            face_sonic();
            flap();
        }
        break;
    case 0x011C6E:                                  /* hops away once Sonic is near */
        range();
        if (f_mi()) {
            start(4);
            walk();
            return;
        }
        break;
    case 0x011C8A:                                  /* hops to and fro */
        call_routine(S2_ObjectMoveAndFall);
        mv8(A[0] + o_mapping_frame, 1);
        tst16(A[0] + o_y_vel);
        if (!f_mi()) {
            mv8(A[0] + o_mapping_frame, 0);
            if (on_floor()) {
                every_other_turn();
                hop();
            }
        }
        break;
    case 0x011CC8:                                  /* hops on the spot */
        range();
        if (f_mi()) {
            stand();
            call_routine(S2_ObjectMoveAndFall);
            hop_frames();
            face_sonic();
        }
        break;
    case 0x011CE6:                                  /* hops, turning at each landing */
        range();
        if (f_mi()) {
            call_routine(S2_ObjectMoveAndFall);
            mv8(A[0] + o_mapping_frame, 1);
            tst16(A[0] + o_y_vel);
            if (!f_mi()) {
                mv8(A[0] + o_mapping_frame, 0);
                if (on_floor()) {
                    turn();
                    hop();
                }
            }
        }
        break;
    case 0x011D24:                                  /* flies to and fro */
        range();
        if (f_mi()) {
            gravity_move();
            tst16(A[0] + o_y_vel);
            if (!f_mi() && on_floor()) {
                every_other_turn();
                hop();
            }
            flap();
        }
        break;
    default: jump_routine(t); return;
    }
    ending_display();
}
