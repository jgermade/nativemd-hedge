/*
 * mtzspikes.c - Sonic 2's spikes and nuts of Metropolis: the block with a spike that comes out
 * of each side in turn (object 68), the spike out of the floor (6D) and the nut a player
 * turns along its bolt (69) (s2disasm Obj68, Obj6D, Obj69; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 27594-27750, 27794-27864, 27884-27A26).
 */
#include "objops.h"

#define Obj68_Index             0x0275A2u
#define Obj68_Spike_Sides       0x02767Eu
#define Obj68_CollisionFlags    0x02774Cu
#define Obj68_Obj6D_MapUnc_27750 0x027750u
#define Obj6D_Index             0x0277A2u
#define Obj69_Index             0x027892u
#define Obj69_States            0x027926u
#define Obj69_MapUnc_27A26      0x027A26u

enum { o_x_home = 0x30, o_y_home = 0x32, o_out = 0x34, o_going_back = 0x36, o_waits = 0x38,
       o_stays = 0x3A, o_turned = 0x34, o_end = 0x36, o_sonic = 0x38, o_tails = 0x3C };

/* ---- Object 68 ---- */

/* Out 8 pixels a frame to 20, and back; each time a side further */
static void spike_action(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_waits) != 0) {
        move_b(D(0), m68k_rd8(Level_frame_counter + 1));
        and_b(D(0), 0x3F);
        if (!f_eq()) return;
        clr16(a0 + o_waits);
        if (on_screen(a0)) {
            move_w(D(0), 0xB6);
            call_routine(S2_PlaySound);
        }
    }
    if (tst16(a0 + o_going_back) != 0) {
        sub_m16(a0 + o_out, 0x800);
        if (!f_cs()) return;
        mv16(a0 + o_out, 0);
        mv16(a0 + o_going_back, 0);
        mv16(a0 + o_waits, 1);
        addi_m8(a0 + o_routine_secondary, 1);
        andi_m8(a0 + o_routine_secondary, 3);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        mv8(a0 + o_collision_flags, m68k_rd8(Obj68_CollisionFlags + idx(M68K.d[0])));
        return;
    }
    add_m16(a0 + o_out, 0x800);
    cmp_m16(a0 + o_out, 0x2000);
    if (f_cs()) return;
    mv16(a0 + o_out, 0x2000);
    mv16(a0 + o_going_back, 1);
    mv16(a0 + o_waits, 1);
}

/* How far out it is, from its place at `home`, to `pos` */
static void out(uint32_t pos, uint32_t home, bool back)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_out));
    if (back) neg_w(D(0));
    add_w(D(0), m68k_rd16(a0 + home));
    mv16(a0 + pos, lo_w(M68K.d[0]));
}

static void spike(void)
{
    spike_action();
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine_secondary));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(Obj68_Spike_Sides + idx(M68K.d[0])));
    uint32_t t = Obj68_Spike_Sides + idx(M68K.d[1]);
    switch (t) {
    case 0x027686: out(o_y_pos, o_y_home, true); break;
    case 0x027698: out(o_x_pos, o_x_home, false); break;
    case 0x0276A8: out(o_y_pos, o_y_home, false); break;
    case 0x0276B8: out(o_x_pos, o_x_home, true); break;
    default: call_routine(t); break;
    }
    move_w(D(0), m68k_rd16(A[0] + o_x_home));
    jump_routine(S2_MarkObjGone2);
}

static void init68(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj68_Obj6D_MapUnc_27750);
    mv16(a0 + o_art_tile, 0x6414);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 4);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        addi_m8(a1 + o_routine, 4);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv16(a1 + o_x_home, m68k_rd16(a1 + o_x_pos));
        mv16(a1 + o_y_home, m68k_rd16(a1 + o_y_pos));
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, 0x241C);
        ori_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_priority, 4);
        move_w(D(0), m68k_rd16(Level_frame_counter));
        lsr_w(D(0), 6);
        move_w(D(1), M68K.d[0]);
        and_w(D(0), 1);
        mv16(a1 + o_going_back, lo_w(M68K.d[0]));
        lsr_w(D(1), 1);
        add_b(D(1), m68k_rd8(a0 + o_subtype));
        and_w(D(1), 3);
        mv8(a1 + o_routine_secondary, lo_b(M68K.d[1]));
        mv8(a1 + o_mapping_frame, lo_b(M68K.d[1]));
        A[2] = Obj68_CollisionFlags;
        mv8(a1 + o_collision_flags, m68k_rd8(A[2] + idx(M68K.d[1])));
    }
    mv8(a0 + o_mapping_frame, 4);
}

void abi_Obj68(void)
{
    uint32_t t = indexed(Obj68_Index, A[0] + o_routine);
    switch (t) {
    case 0x0275A8: init68(); /* fall through */
    case 0x02764A:
        move_w(D(1), 0x1B);
        move_w(D(2), 0x10);
        move_w(D(3), 0x11);
        move_w(D(4), m68k_rd16(A[0] + o_x_pos));
        call_routine(S2_SolidObject);
        jump_routine(S2_MarkObjGone);
        break;
    case 0x027662: spike(); break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 6D ---- */

static void floor_spike(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_stays) != 0) {
        sub_m16(a0 + o_stays, 1);
        return;
    }
    if (tst16(a0 + o_waits) != 0) {
        move_b(D(0), m68k_rd8(Level_frame_counter + 1));
        sub_b(D(0), m68k_rd8(a0 + o_subtype));
        and_b(D(0), 0x7F);
        if (!f_eq()) return;
        clr16(a0 + o_waits);
    }
    if (tst16(a0 + o_going_back) != 0) {
        sub_m16(a0 + o_out, 0x400);
        if (!f_cs()) return;
        mv16(a0 + o_out, 0);
        mv16(a0 + o_going_back, 0);
        mv16(a0 + o_waits, 1);
        return;
    }
    add_m16(a0 + o_out, 0x400);
    cmp_m16(a0 + o_out, 0x2000);
    if (f_cs()) return;
    mv16(a0 + o_out, 0x2000);
    mv16(a0 + o_going_back, 1);
    mv16(a0 + o_stays, 3);
}

void abi_Obj6D(void)
{
    uint32_t t = indexed(Obj6D_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0277A6:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj68_Obj6D_MapUnc_27750);
        mv16(a0 + o_art_tile, 0x241C);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 4);
        mv8(a0 + o_priority, 4);
        mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        mv8(a0 + o_collision_flags, 0x84);
        /* fall through */
    case 0x0277E0:
        floor_spike();
        out(o_y_pos, o_y_home, true);
        move_w(D(0), m68k_rd16(a0 + o_x_home));
        jump_routine(S2_MarkObjGone2);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 69 ---- */

/* The player walks on the nut and it turns: up to the left, down to the right */
static void turn(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    bool down = f_cs();
    add_m16(a0 + o_turned, lo_w(M68K.d[0]));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    move_w(D(0), m68k_rd16(a0 + o_turned));
    asr_w(D(0), 3);
    move_w(D(1), M68K.d[0]);
    asr_w(D(0), 1);
    and_w(D(0), 3);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    neg_w(D(1));
    add_w(D(1), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    if (!down) return;
    sub_w(D(1), m68k_rd16(a0 + o_y_home));
    move_w(D(0), m68k_rd16(a0 + o_end));
    cmp_w(M68K.d[1], M68K.d[0]);
    if (f_lt()) return;
    move_w(D(1), M68K.d[0]);                        /* the bolt's end */
    add_w(D(1), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    lsl_w(D(0), 3);
    neg_w(D(0));
    mv16(a0 + o_turned, lo_w(M68K.d[0]));
    mv8(a0 + o_mapping_frame, 0);
    tst8(a0 + o_subtype);
    if (f_mi()) mv8(a0 + o_routine, 4);             /* falls off */
    else clr8(A[4]);
}

static void action(uint32_t player, uint32_t field, unsigned bit)
{
    uint32_t a0 = A[0], a1 = A[1] = player, a4 = A[4] = a0 + field;
    moveq(D(6), (int8_t)bit);
    if (!btst(m68k_rd8(a0 + o_status), bit)) clr8(a4);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a4));
    move_w(D(0), m68k_rd16(Obj69_States + idx(M68K.d[0])));
    uint32_t t = Obj69_States + idx(M68K.d[0]);
    switch (t) {
    case 0x02792C:
        if (!btst(m68k_rd8(a0 + o_status), bit)) return;
        addi_m8(a4, 2);
        mv8(a4 + 1, 0);
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), m68k_rd16(a1 + o_x_pos));
        if (f_cs()) mv8(a4 + 1, 1);
        /* fall through */
    case 0x02794C:                                  /* to its middle */
        move_w(D(0), m68k_rd16(a1 + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        if (tst8(a4 + 1) != 0) add_w(D(0), 0x0F);
        cmp_w(M68K.d[0], 0x10);
        if (!f_cs()) return;
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        addi_m8(a4, 2);
        break;
    case 0x02796E: turn(); break;
    default: call_routine(t); break;
    }
}

void abi_Obj69(void)
{
    uint32_t t = indexed(Obj69_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02789A:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj69_MapUnc_27A26);
        mv16(a0 + o_art_tile, 0x2500);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x20);
        mv8(a0 + o_y_radius, 0x0B);
        mv8(a0 + o_priority, 4);
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x7F);
        lsl_w(D(0), 3);
        mv16(a0 + o_end, lo_w(M68K.d[0]));
        /* fall through */
    case 0x0278DC:
        action(MainCharacter, o_sonic, 3);
        action(Sidekick, o_tails, 4);
        break;
    case 0x0278F4: break;
    case 0x0279FC:                                  /* falling, to the floor */
        call_routine(S2_ObjectMove);
        add_m16(a0 + o_y_vel, 0x38);
        call_routine(S2_ObjCheckFloorDist);
        tst_w(M68K.d[1]);
        if (f_mi()) {
            add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
            andi_m16(a0 + o_y_pos, 0x7FF);
            clr16(a0 + o_y_vel);
            addi_m8(a0 + o_routine, 2);
        }
        break;
    default: jump_routine(t); return;
    }
    andi_m16(a0 + o_y_pos, 0x7FF);
    move_w(D(1), 0x2B);
    move_w(D(2), 0x0C);
    move_w(D(3), 0x0D);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    jump_routine(S2_MarkObjGone);
}
