/*
 * endingobjects.c - Sonic 2's ending: CA, which leads it (the pictures, the fades, the leader);
 * CC, the Tornado that comes for him; CB, the clouds; CE, the other player on the wing; CF, the
 * propeller; CD, the birds; and the art of the leader and of the birds (s2disasm; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm A1D6-AC7E).
 */
#include "objops.h"

#define ObjCA_Index             0x00A208u
#define ObjCA_Pictures          0x00A29Cu
#define ObjCA_State5_States     0x00A2DAu
#define ObjCC_Index             0x00A3DAu
#define ObjCC_State2_States     0x00A468u
#define ObjCC_LeaderStates      0x00A534u
#define ObjCC_RiseFrames        0x00A5FCu
#define ObjCC_RisePlaces        0x00A656u
#define ObjCC_SuperFrames       0x00A748u
#define ObjCC_SuperPlaces       0x00A766u
#define ObjCC_ScrollDeltas      0x00A822u
#define ObjCC_FarPlaces         0x00A874u
#define ObjCE_Index             0x00A8A2u
#define ObjCE_Deltas            0x00A980u
#define ObjCE_DeltasSuper       0x00A984u
#define ObjCF_Index             0x00A996u
#define ObjCB_Index             0x00AA00u
#define ObjCB_Frames            0x00AA6Au
#define ObjCB_YSpeeds           0x00AA6Eu
#define ObjCD_Index             0x00AABCu
#define ObjCD_Main_States       0x00AB2Eu
#define CharacterArt_Index      0x00ABEEu
#define FlickyArt_Index         0x00AC3Cu
#define ChildObj_Cloud          0x00AD5Eu       /* CB, by CA */
#define ChildObj_Tornado        0x00AD62u       /* CC */
#define ChildObj_Bird           0x00AD66u       /* CD, by CC */
#define ChildObj_OtherPlayer    0x00AD6Au       /* CE */
#define ChildObj_Propeller      0x00AD6Eu       /* CF */
#define ObjCD_SubObjData        0x00AD72u
#define Ani_objCD               0x00AD7Cu
#define Ani_objCF               0x00AD82u
#define ObjCF_MapUnc_ADA2       0x00ADA2u
#define ObjB2_Animate_Pilot     0x03AF58u
#define ObjB2_SubObjData        0x03AFC8u
#define Ani_objB2_a             0x03AFDCu
#define ObjB3_SubObjData        0x03B322u
#define NemDec                  0x0014DEu
#define VDP_control_port        0xC00004u
#define Chunk_Table             0xFFFF0000u
#define CutScene                W(0xB0C0)
#define TailsTails              W(0xB080)
#define Tails_Tails_parent      W(0xB0BE)
#define Ending_vertical_flag    W(0xB134)       /* the Tornado has arrived: all goes sideways */
#define Camera_X_pos_diff       W(0xEEB0)
#define Camera_Y_pos_diff       W(0xEEB2)
#define Horiz_Scroll_Buf        W(0xE000)
#define Vscroll_Factor_FG       W(0xF616)
#define RNG_seed                W(0xF636)
#define Super_Sonic_palette     W(0xF65F)
#define Credits_Trigger         W(0xF660)
#define Ending_PalCycle_flag    W(0xF661)
#define Ending_VInt_Subrout     W(0xF662)
#define Ending_Routine          W(0xF750)       /* 0 Sonic, 2 Super Sonic, 4 Tails */
#define Control_Locked          W(0xF7CC)
#define Normal_palette_line3    W(0xFB40)
#define Super_Sonic_flag        W(0xFE19)
#define Ring_count              W(0xFE20)
#define Player_mode             W(0xFF70)
#define Graphics_Flags          W(0xFFF8)

enum { o_parent = 0x2C, o_picture = 0x2E, o_wait = 0x30, o_wait_b = 0x31, o_step = 0x32, o_total = 0x32,
       o_move = 0x34, o_clouds = 0x35, o_timer = 0x3C };

static bool pal(void) { return btst(m68k_rd8(Graphics_Flags), 6); }
static uint32_t rnd(void) { M68K.d[0] = m68k_rd32(RNG_seed); ccr_logic(M68K.d[0], 32); return M68K.d[0]; }
static void child(uint32_t table) { A[2] = table; call_routine(LoadChildObject); }
static void subobject(uint32_t data) { A[1] = data; call_routine(LoadSubObject_Part3); }
static uint32_t ror_l(uint32_t v, unsigned n) { return v >> n | v << (32 - n); }

/* An object of the ending's own mappings */
static void ending_look(uint16_t tile, uint8_t priority)
{
    mv32(A[0] + o_mappings, ObjCF_MapUnc_ADA2);
    mv16(A[0] + o_art_tile, tile);
    mv8(A[0] + o_priority, priority);
    call_routine(Adjust2PArtPointer);
}

/* d1's halves: y, x */
static void place_d1(void)
{
    mv16(A[0] + o_y_pos, lo_w(M68K.d[1]));
    swap_l(D(1));
    mv16(A[0] + o_x_pos, lo_w(M68K.d[1]));
}

/* ---- CA ---- */

/* sub_A22A: a fade (object C9, of kind d0) and a wait of d1 frames */
static void fade(void)
{
    A[1] = CutScene;
    mv8(A[1] + o_id, 0xC9);
    mv8(A[1] + o_subtype, lo_b(M68K.d[0]));
    addi_m8(A[0] + o_routine, 2);
    mv16(A[0] + o_timer, lo_w(M68K.d[1]));
}

/* loc_A256: the next picture, or after the fourth, the leader falling */
static void next_picture(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_picture));
    cmp_w(M68K.d[0], 0x10);
    if (f_cs()) {
        add_m16(a0 + o_picture, 4);
        clr8(a0 + o_routine);
        A[0] = m68k_rd32(ObjCA_Pictures + idx(M68K.d[0]));
        A[1] = Chunk_Table;
        move_w(D(0), 0x328);
        call_routine(S2_EniDec);
        M68K.sr = 0x2700;
        A[1] = Chunk_Table;
        M68K.d[0] = 0x441C0003;
        moveq(D(1), 0x0B);
        moveq(D(2), 8);
        call_routine(S2_PlaneMapToVRAM_H40);
        M68K.sr = 0x2300;
        A[0] = a0;
        return;
    }
    mv16(Ending_VInt_Subrout, 2);
    st8(Control_Locked);
    st8(Ending_PalCycle_flag);
    A[1] = MainCharacter;
    move_w(D(0), m68k_rd16(Ending_Routine));
    move_w(D(0), m68k_rd16(ObjCA_State5_States + idx(M68K.d[0])));
    uint32_t t = (ObjCA_State5_States + idx(M68K.d[0])) & 0xFFFFFF;
    switch (t) {
    case 0x00A2E0: case 0x00A2EE:
        moveq(D(0), t == 0x00A2E0 ? 8 : 0x0C);
        mv8(A[1] + o_id, 1);
        mv8(A[1] + o_obj_control, 0x81);
        break;
    case 0x00A2F2:
        moveq(D(0), 0x0E);
        mv8(A[1] + o_id, 2);
        mv8(A[1] + o_obj_control, 0x81);
        mv8(TailsTails, 5);
        mv16(Tails_Tails_parent, lo_w(A[1]));
        break;
    default: call_routine(t); break;
    }
    move_w(D(1), 0x80);
    fade();
    mv16(a0 + o_timer, 0x40);
}

void abi_ObjCA(void)
{
    uint32_t a0 = A[0];
    add_m16(a0 + o_total, 1);
    cmp_m16(Ending_Routine, 4);
    if (!f_eq()) {
        cmp_m16(Ending_Routine, 2);
        if (f_eq()) {
            st8(Super_Sonic_flag);
            mv16(Ring_count, 0x100);
            mv8(Super_Sonic_palette, 0xFF);
        }
    }
    uint32_t t = indexed(ObjCA_Index, a0 + o_routine);
    switch (t) {
    case 0x00A218:
        moveq(D(0), 4);
        move_w(D(1), 0x180);
        if (pal()) move_w(D(1), 0x100);
        fade();
        break;
    case 0x00A240:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) addi_m8(a0 + o_routine, 2);
        break;
    case 0x00A24E:
        moveq(D(0), 6);
        move_w(D(1), 0x80);
        fade();
        break;
    case 0x00A256: next_picture(); break;
    case 0x00A30A:                              /* the leader falls */
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            moveq(D(0), 0x0A);
            move_w(D(1), 0x80);
            fade();
            mv16(a0 + o_timer, 0xC0);
        }
        A[1] = MainCharacter;
        mv8(A[1] + o_anim, 0x0F);
        mv16(A[1] + o_x_pos, 0xA0);
        mv16(A[1] + o_y_pos, 0x50);
        cmp_m16(Ending_Routine, 2);
        if (!f_eq()) break;
        mv8(A[1] + o_anim, 0);
        mv16(A[1] + o_inertia, 0x1000);
        break;
    case 0x00A34C:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) {
            moveq(D(4), 0);
            moveq(D(5), 0);
            mv16(Camera_X_pos_diff, 0);
            mv16(Camera_Y_pos_diff, 0x100);
            jump_routine(S2_SwScrl_DEZ);
            break;
        }
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_timer, 0x100);
        cmp_m16(Ending_Routine, 4);
        if (!f_eq()) break;
        mv16(a0 + o_timer, 0x880);
        if (pal()) mv16(a0 + o_timer, 0x660);
        break;
    case 0x00A38E:                              /* clouds, the Tornado; then the credits */
        cmp_m16(a0 + o_total, pal() ? 0xE40 : 0x1140);
        if (f_eq()) {
            addi_m8(a0 + o_routine, 2);
            st8(Credits_Trigger);
            break;
        }
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) child(ChildObj_Tornado);
        sub_m16(a0 + o_wait, 1);
        if (!f_mi()) break;
        rnd();
        and_w(D(0), 0x1F);
        mv16(a0 + o_wait, lo_w(M68K.d[0]));
        child(ChildObj_Cloud);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- CC, the Tornado ---- */

static void tornado_init(void)
{
    uint32_t a0 = A[0];
    subobject(ObjB2_SubObjData);
    cmp_m16(Player_mode, 2);
    if (f_eq()) {
        mv8(a0 + o_mapping_frame, 4);
        mv8(a0 + o_anim, 1);
    }
    mv16(a0 + o_x_pos, 0xFFF0);
    mv16(a0 + o_y_pos, 0xC0);
    mv16(a0 + o_x_vel, 0x100);
    mv16(a0 + o_y_vel, 0xFF80);
    mv8(a0 + o_clouds, 0x14);
    mv8(a0 + o_priority, 3);
    mv16(Ending_VInt_Subrout, 4);
    A[0] = 0x09076E;
    cmp_m16(Ending_Routine, 4);
    if (f_eq()) A[0] = 0x0907C0;
    A[1] = Chunk_Table;
    move_w(D(0), 0x8156);
    call_routine(S2_EniDec);
    A[0] = a0;
    mv16(Normal_palette_line3, 0x0C00);
}

/* loc_A594: the leader out of the picture */
static void hide_leader(void)
{
    A[1] = MainCharacter;
    mv16(A[1] + o_x_pos, 0x200);
    mv16(A[1] + o_y_pos, 0);
}
static void hide_unless_super(void)
{
    if (tst8(Super_Sonic_flag) == 0) hide_leader();
}

/* sub_ABBA: the birds, twenty of them */
static void flock(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_wait, 1);
    if (!f_mi()) return;
    if (tst8(a0 + o_clouds) == 0) return;
    subi_m8(a0 + o_clouds, 1);
    rnd();
    and_w(D(0), 0x0F);
    mv16(a0 + o_wait, lo_w(M68K.d[0]));
    child(ChildObj_Bird);
}

/* sub_A524: the leader on the wing, or Super Sonic beside it */
static void carry_leader(void)
{
    uint32_t a0 = A[0];
    A[1] = MainCharacter;
    move_w(D(0), m68k_rd16(Ending_Routine));
    move_w(D(0), m68k_rd16(ObjCC_LeaderStates + idx(M68K.d[0])));
    uint32_t t = (ObjCC_LeaderStates + idx(M68K.d[0])) & 0xFFFFFF;
    switch (t) {
    case 0x00A53A: case 0x00A582:
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        sub_w(D(0), t == 0x00A53A ? 0x1C : 0x18);
        mv16(A[1] + o_y_pos, lo_w(M68K.d[0]));
        mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv32(A[1] + o_mapping_frame, 0x01000505);
        mv16(A[1] + o_anim_frame_duration, 0x100);
        break;
    case 0x00A55C:
        if (tst16(a0 + o_step) != 0) {
            sub_m16(a0 + o_step, 1);
            addi_m32(A[1] + o_x_pos, 0x8000);
            add_m16(A[1] + o_y_pos, 1);
        } else {
            mv16(A[1] + o_x_pos, 0xC0);
            mv16(A[1] + o_y_pos, 0x90);
        }
        break;
    default: jump_routine(t); break;
    }
}

/* loc_A4C6: the near Tornado, of the ending's own pictures */
static void tornado_near(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_timer, 2);
    clr16(a0 + o_step);
    clr8(a0 + o_mapping_frame);
    cmp_m16(Ending_Routine, 2);
    if (!f_eq()) {
        mv8(a0 + o_mapping_frame, 7);
        cmp_m16(Ending_Routine, 4);
        if (f_eq()) mv8(a0 + o_mapping_frame, 0x18);
    }
    clr8(a0 + o_anim);
    clr8(a0 + o_anim_frame);
    clr8(a0 + o_anim_frame_duration);
    mv32(a0 + o_mappings, ObjCF_MapUnc_ADA2);
    mv16(a0 + o_art_tile, 0);
    call_routine(Adjust2PArtPointer);
    sub_m16(a0 + o_x_pos, 0x14);
    add_m16(a0 + o_y_pos, 0x14);
    hide_unless_super();
}

/* loc_A5A6: it turns towards us, 28 places */
static void tornado_turns(void)
{
    uint32_t a0 = A[0];
    hide_unless_super();
    sub_m16(a0 + o_timer, 1);
    if (!f_mi()) return;
    mv16(a0 + o_timer, 2);
    move_w(D(0), m68k_rd16(a0 + o_step));
    cmp_w(M68K.d[0], 0x1C);
    if (!f_cs()) {
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x60);
        clr8(a0 + o_wait_b);
        clr16(a0 + o_step);
        return;
    }
    add_m16(a0 + o_step, 1);
    move_w(D(1), m68k_rd16(Ending_Routine));
    move_w(D(1), m68k_rd16(ObjCC_RiseFrames + idx(M68K.d[1])));
    A[1] = ObjCC_RiseFrames + idx(M68K.d[1]);
    mv8(a0 + o_mapping_frame, m68k_rd8(A[1] + idx(M68K.d[0])));
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    M68K.d[1] = m68k_rd32(ObjCC_RisePlaces + idx(M68K.d[0]));
    place_d1();
}

/* loc_A6C6: Super Sonic comes down to it and is Sonic again */
static void super_lands(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (f_mi()) {
        addi_m8(a0 + o_routine_secondary, 2);
        clr16(a0 + o_timer);
        clr16(a0 + o_step);
        child(ChildObj_Propeller);
        if (tst8(Super_Sonic_flag) == 0) child(ChildObj_OtherPlayer);
        return;
    }
    if (tst8(Super_Sonic_flag) == 0) return;
    subi_m8(a0 + o_wait_b, 1);
    if (!f_mi()) return;
    addi_m8(a0 + o_wait_b, 3);
    move_w(D(0), m68k_rd16(a0 + o_step));
    add_m16(a0 + o_step, 4);
    cmp_w(M68K.d[0], 0x78);
    if (!f_cs()) return;
    cmp_w(M68K.d[0], 0x0C);
    if (f_cs()) {
        M68K.d[0] = m68k_rd32(ObjCC_SuperPlaces + idx(M68K.d[0]));
        A[1] = MainCharacter;
        mv16(A[1] + o_y_pos, lo_w(M68K.d[0]));
        swap_l(D(0));
        mv16(A[1] + o_x_pos, lo_w(M68K.d[0]));
        return;
    }
    hide_leader();
    M68K.d[1] = m68k_rd32(ObjCC_SuperPlaces + idx(M68K.d[0]));
    place_d1();
    lsr_w(D(0), 2);
    mv8(a0 + o_mapping_frame, m68k_rd8(ObjCC_SuperFrames + idx(M68K.d[0])));
}

/* loc_A7DE: the picture slides, seven steps */
static void picture_slides(void)
{
    uint32_t a0 = A[0];
    hide_leader();
    sub_m16(a0 + o_timer, 1);
    if (!f_mi()) return;
    mv16(a0 + o_timer, 2);
    move_w(D(0), m68k_rd16(a0 + o_step));
    cmp_w(M68K.d[0], 0x1C);
    if (!f_cs()) {
        addi_m8(a0 + o_routine_secondary, 2);
        bset_m8(a0 + o_status, 3);
        clr8(a0 + o_wait_b);
        clr16(a0 + o_step);
        return;
    }
    add_m16(a0 + o_step, 4);
    A[1] = ObjCC_ScrollDeltas + idx(M68K.d[0]);
    move_w(D(0), m68k_rd16(A[1]));
    A[1] += 2;
    add_m16(Horiz_Scroll_Buf, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(A[1]));
    A[1] += 2;
    add_m16(Vscroll_Factor_FG, lo_w(M68K.d[0]));
}

/* loc_A83E: Super Sonic flies off */
static void super_leaves(void)
{
    uint32_t a0 = A[0];
    if (tst8(Super_Sonic_flag) == 0) return;
    mv8(a0 + o_mapping_frame, 0x17);
    subi_m8(a0 + o_wait_b, 1);
    if (!f_mi()) return;
    addi_m8(a0 + o_wait_b, 3);
    move_w(D(0), m68k_rd16(a0 + o_step));
    cmp_w(M68K.d[0], 0x20);
    if (!f_cs()) return;
    add_m16(a0 + o_step, 4);
    M68K.d[1] = m68k_rd32(ObjCC_FarPlaces + idx(M68K.d[0]));
    place_d1();
}

void abi_ObjCC(void)
{
    call_routine(ObjB2_Animate_Pilot);
    uint32_t t = indexed(ObjCC_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    if (t == 0x00A3DE) { tornado_init(); jump_routine(S2_DisplaySprite); return; }
    if (t != 0x00A456) { jump_routine(t); return; }
    t = indexed(ObjCC_State2_States, a0 + o_routine_secondary);
    switch (t) {
    case 0x00A474:                              /* it comes in */
        cmp_m16(a0 + o_x_pos, 0xA0);
        if (!f_eq()) {
            call_routine(S2_ObjectMove);
        } else {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_timer, 0x480);
            if (pal()) mv16(a0 + o_timer, 0x3D0);
            mv16(a0 + o_step, 0x40);
            st8(Ending_vertical_flag);
            clr16(a0 + o_x_vel);
            clr16(a0 + o_y_vel);
        }
        animate(Ani_objB2_a);
        break;
    case 0x00A4B6:
        flock();
        carry_leader();
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) tornado_near();
        else animate(Ani_objB2_a);
        break;
    case 0x00A5A6: tornado_turns(); break;
    case 0x00A6C6: super_lands(); break;
    case 0x00A7DE: picture_slides(); break;
    case 0x00A83E: super_leaves(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_DisplaySprite);
}

/* ---- CE and CF: on the picture's near Tornado ---- */

/* loc_A90E: its place, scrolled as the picture */
static void on_picture(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + 0x30));
    add_w(D(0), m68k_rd16(Horiz_Scroll_Buf));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(a0 + 0x32));
    sub_w(D(0), m68k_rd16(Vscroll_Factor_FG));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    jump_routine(S2_DisplaySprite);
}

static void at(uint16_t x, uint16_t y)
{
    move_w(D(0), x);
    mv16(A[0] + o_x_pos, lo_w(M68K.d[0]));
    mv16(A[0] + 0x30, lo_w(M68K.d[0]));
    move_w(D(0), y);
    mv16(A[0] + o_y_pos, lo_w(M68K.d[0]));
    mv16(A[0] + 0x32, lo_w(M68K.d[0]));
}

void abi_ObjCE(void)
{
    uint32_t t = indexed(ObjCE_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x00A8AA:
        subobject(ObjB3_SubObjData);
        ending_look(0x8000, 1);
        mv8(a0 + o_mapping_frame, 0x0C);
        cmp_m16(Ending_Routine, 4);
        if (f_eq()) {
            mv8(a0 + o_mapping_frame, 0x0F);
            mv16(a0 + o_art_tile, 0xA000);
        }
        at(0xE8, 0x118);
        return;
    case 0x00A902:
        movea_w(1, m68k_rd16(a0 + o_parent));
        if (!btst(m68k_rd8(A[1] + o_status), 3)) { on_picture(); return; }
        addi_m8(a0 + o_routine, 2);
        clr16(a0 + o_timer);
        break;
    case 0x00A936:                              /* two jumps, each with its frame */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        mv16(a0 + o_timer, 4);
        move_w(D(0), m68k_rd16(a0 + o_move));
        cmp_w(M68K.d[0], 4);
        if (!f_cs()) { addi_m8(a0 + o_routine, 2); break; }
        add_m16(a0 + o_move, 2);
        A[1] = ObjCE_Deltas + idx(M68K.d[0]);
        cmp_m16(Ending_Routine, 2);
        if (f_eq()) A[1] = ObjCE_DeltasSuper + idx(M68K.d[0]);
        move_b(D(0), m68k_rd8(A[1]++));
        ext_w(D(0));
        add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        move_b(D(0), m68k_rd8(A[1]++));
        ext_w(D(0));
        add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
        addi_m8(a0 + o_mapping_frame, 1);
        break;
    case 0x00A926: break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

void abi_ObjCF(void)
{
    uint32_t t = indexed(ObjCF_Index, A[0] + o_routine);
    switch (t) {
    case 0x00A99A:
        subobject(ObjB3_SubObjData);
        ending_look(0x8000, 3);
        mv8(A[0] + o_mapping_frame, 5);
        mv8(A[0] + o_anim, 2);
        at(0x10F, 0x15E);
        break;
    case 0x00A9E4:
        animate(Ani_objCF);
        on_picture();
        break;
    default: jump_routine(t); break;
    }
}

/* ---- CB, the clouds, and CD, the birds ---- */

static void cloud_moves(void)
{
    call_routine(S2_ObjectMove);
    uint32_t a0 = A[0];
    if (tst8(Ending_vertical_flag) != 0) {
        cmp_m16(a0 + o_x_pos, 0xFFE0);
        jump_routine(f_lt() ? S2_DeleteObject : S2_DisplaySprite);
    } else {
        tst16(a0 + o_y_pos);
        jump_routine(f_mi() ? S2_DeleteObject : S2_DisplaySprite);
    }
}

void abi_ObjCB(void)
{
    uint32_t t = indexed(ObjCB_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x00AA06:
        subobject(ObjB3_SubObjData);
        move_w(D(0), m68k_rd16(a0 + o_art_tile));
        and_w(D(0), 0x1FFF);
        move_w(D(0), M68K.d[0] | 0x6000);
        mv16(a0 + o_art_tile, lo_w(M68K.d[0]));
        mv8(a0 + o_width_pixels, 0x30);
        M68K.d[0] = ror_l(rnd(), 1);
        mv32(RNG_seed, M68K.d[0]);
        move_w(D(1), M68K.d[0]);
        and_w(D(0), 3);
        mv8(a0 + o_mapping_frame, m68k_rd8(ObjCB_Frames + idx(M68K.d[0])));
        add_w(D(0), M68K.d[0]);
        mv16(a0 + o_y_vel, m68k_rd16(ObjCB_YSpeeds + idx(M68K.d[0])));
        if (tst8(Ending_vertical_flag) != 0) {
            and_w(D(1), 0xFF);
            mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
            mv16(a0 + o_x_pos, 0x150);
        } else {
            and_w(D(1), 0x1FF);
            mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
            mv16(a0 + o_y_pos, 0x100);
        }
        break;
    case 0x00AA76:                              /* up, until the Tornado has arrived */
        if (tst8(Ending_vertical_flag) != 0) {
            addi_m8(a0 + o_routine, 2);
            mv16(a0 + o_x_vel, m68k_rd16(a0 + o_y_vel));
            clr16(a0 + o_y_vel);
        }
        cloud_moves();
        break;
    case 0x00AA8A: cloud_moves(); break;
    default: jump_routine(t); break;
    }
}

static void bird_init(void)
{
    uint32_t a0 = A[0];
    subobject(ObjCD_SubObjData);
    M68K.d[0] = ror_l(rnd(), 3);
    mv32(RNG_seed, M68K.d[0]);
    M68K.d[1] = M68K.d[0];
    and_w(D(0), 0x7F);
    move_w(D(2), 0xFF60);
    add_w(D(2), M68K.d[0]);
    mv16(a0 + o_x_pos, lo_w(M68K.d[2]));
    M68K.d[1] = ror_l(M68K.d[1], 3);
    and_w(D(1), 0xFF);
    moveq(D(2), 8);
    add_w(D(2), M68K.d[1]);
    mv16(a0 + o_y_pos, lo_w(M68K.d[2]));
    mv16(a0 + o_x_vel, 0x100);
    moveq(D(0), 0x20);
    cmp_w(M68K.d[1], 0x20);
    if (!f_cs()) neg_w(D(0));
    mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
    mv16(a0 + o_timer, 0xC0);
}

void abi_ObjCD(void)
{
    uint32_t t = indexed(ObjCD_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    if (t == 0x00AAC0) { bird_init(); return; }
    if (t != 0x00AB0E) { jump_routine(t); return; }
    t = indexed(ObjCD_Main_States, a0 + o_routine_secondary);
    switch (t) {
    case 0x00AB34:                              /* in */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + 0x2E, m68k_rd16(a0 + o_y_vel));
        clr16(a0 + o_x_vel);
        mv16(a0 + 0x32, m68k_rd16(a0 + o_y_pos));
        mv16(a0 + o_y_vel, 0x80);
        mv16(a0 + o_timer, 0x180);
        break;
    case 0x00AB5C:                              /* about its height, then away */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) {
            move_w(D(0), m68k_rd16(a0 + o_y_pos));
            moveq(D(1), -4);
            cmp_w(M68K.d[0], m68k_rd16(a0 + 0x32));
            if (f_cs()) neg_w(D(1));
            add_m16(a0 + o_y_vel, lo_w(M68K.d[1]));
            break;
        }
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_x_vel, 0xFF00);
        mv16(a0 + o_y_vel, m68k_rd16(a0 + 0x2E));
        mv16(a0 + o_timer, 0xC0);
        break;
    case 0x00AB8E:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        jump_routine(S2_DeleteObject);
        return;
    default: call_routine(t); break;
    }
    call_routine(S2_ObjectMove);
    animate(Ani_objCD);
    jump_routine(S2_DisplaySprite);
}

/* ---- The art ---- */

static void art(uint32_t vram, uint32_t from)
{
    mv32(VDP_control_port, vram);
    A[0] = from;
    jump_routine(NemDec);
}
static uint32_t by_ending(uint32_t table)
{
    move_w(D(0), m68k_rd16(Ending_Routine));
    move_w(D(0), m68k_rd16(table + idx(M68K.d[0])));
    return (table + idx(M68K.d[0])) & 0xFFFFFF;
}

void abi_EndingSequence_LoadCharacterArt(void)
{
    uint32_t t = by_ending(CharacterArt_Index);
    switch (t) {
    case 0x00ABF4: art(0x43200000, 0x092F0A); break;
    case 0x00AC08: art(0x43200000, 0x093848); break;
    case 0x00AC1C: art(0x43200000, 0x093F3C); break;
    default: jump_routine(t); break;
    }
}

void abi_EndingSequence_LoadFlickyArt(void)
{
    uint32_t t = by_ending(FlickyArt_Index);
    switch (t) {
    case 0x00AC42: art(0x72800002, 0x07EF60); break;
    case 0x00AC56: art(0x72800002, 0x07F5E2); break;
    case 0x00AC6A: art(0x72800002, 0x07F340); break;
    default: jump_routine(t); break;
    }
}
