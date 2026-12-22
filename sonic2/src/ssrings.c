/*
 * ssrings.c - Sonic 2's objects 60, 61, 5B and 59: the special stage's rings, bombs, the
 * rings a hurt player loses and the emerald (s2disasm Obj60 / Obj61 / Obj5B / Obj59; REV01).
 * A ring or bomb comes from the depths at its angle, its place and size by the track's
 * current frame, its shadow after it; so does the emerald, that waits near the players until
 * their rings are counted.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 34EB0-34FA0, 34FA0-353E8, 353FE-35546, 35F76-36228).
 */
#include "objops.h"
#include "ssobjects.h"

#define Obj60_Index             0x034FAEu
#define Obj61_Index             0x034EBEu
#define Obj5B_Index             0x03540Cu
#define byte_35180              0x035180u
#define byte_353EA              0x0353EAu
#define byte_353F4              0x0353F4u
#define word_35548              0x035548u
#define Ani_obj5B_obj60         0x0362D2u
#define Obj5A_Obj5B_Obj60_MapUnc_3632A 0x03632Au
#define Ani_obj61               0x0364CEu
#define Obj61_MapUnc_36508      0x036508u
#define Obj63_MapUnc_34492      0x034492u
#define SSAllocateObject        0x006F8Eu
#define SSAllocateObjectAfterCurrent 0x006FA4u
#define PlaySound2              0x001376u
#define SSTrack_drawing_index   W(0xDB0D)
#define SSTrack_Orientation     W(0xDB0E)
#define SS_unk_DB4D             W(0xDB4D)
#define SS_CurrentPerspective   W(0xDB82)
#define Normal_palette_line4    W(0xFB60)
#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)

enum { o_gone = 0x2A, o_tilt = 0x2B, o_depth = 0x30, o_shadow = 0x34, o_parent = 0x38,
       p_z = 0x34, p_hundreds = 0x3C, p_tens = 0x3D, p_units = 0x3E };

/* loc_350E2: the player at a1 touched, by d6 to each side; C when so */
static bool touches(uint32_t p)
{
    A[1] = p;
    uint32_t a0 = A[0];
    if (tst8(p + o_id) != 0) {
        cmp_m8(p + o_routine, 2);
        if (f_eq() && tst8(p + o_routine_secondary) == 0) {
            move_b(D(0), m68k_rd8(p + o_angle));
            move_b(D(1), m68k_rd8(a0 + o_angle));
            move_b(D(2), M68K.d[1]);
            add_b(D(1), M68K.d[6]);
            bool wraps = f_cs();
            sub_b(D(2), M68K.d[6]);
            wraps = f_cs() || wraps;
            cmp_b(M68K.d[0], M68K.d[1]);
            bool hit = f_cs();
            if (hit != wraps) {
                cmp_b(M68K.d[0], M68K.d[2]);
                hit = !f_cs();
            }
            if (hit) {
                clr8(a0 + o_collision_flags);
                set_ccr(1);
                return true;
            }
        }
    }
    set_ccr(0);
    return false;
}

/* Obj61_TestCollision: the player nearer the front first; C and the player in a1 */
void abi_Obj61_TestCollision(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_anim, 8);
    if (!f_eq() || tst8(a0 + o_collision_flags) == 0) {
        set_ccr(0);
        return;
    }
    A[2] = MainCharacter;
    A[3] = Sidekick;
    move_w(D(0), m68k_rd16(A[2] + p_z));
    cmp_w(M68K.d[0], m68k_rd16(A[3] + p_z));
    if (f_cs()) {
        if (!touches(A[2])) touches(A[3]);
    } else {
        if (!touches(A[3])) touches(A[2]);
    }
}

/* Its shadow, deleted by itself */
static void drop_shadow(void)
{
    A[1] = M68K.d[0];
    st8(A[1] + o_gone);
}

/* loc_3512A: nearer; false (and deleted) when past */
static bool come(void)
{
    uint32_t a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_status), 7)) {
        cmp_m8(SSTrack_drawing_index, 4);
        uint32_t step = f_eq() ? 0xCCCC : 0xCCCD;
        uint32_t depth = m68k_rd32(a0 + o_depth);
        ccr_sub(depth, step, 32);
        m68k_wr32(a0 + o_depth, depth - step);
        if (f_gt()) {
            cmp_m8(a0 + o_anim, 0x0A);
            if (!f_eq()) {
                move_w(D(0), m68k_rd16(a0 + o_depth));
                cmp_w(M68K.d[0], 0x1D);
                if (f_gt()) moveq(D(0), 0x1E);
                mv8(a0 + o_anim, m68k_rd8(byte_35180 + idx(M68K.d[0])));
            }
            return true;
        }
    }
    M68K.d[0] = m68k_rd32(a0 + o_shadow);           /* the return address dropped */
    ccr_logic(M68K.d[0], 32);
    if (!f_eq()) drop_shadow();
    jump_routine(S2_DeleteObject);
    return false;
}

/* The perspective data for its depth and angle: the middle to d2, d3, the radii to d4, d5;
 * false out of the data, or behind a turn */
static bool look_up(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(SS_CurrentPerspective);
    move_w(D(0), m68k_rd16(a0 + o_depth));
    if (f_eq()) return false;
    cmp_w(M68K.d[0], m68k_rd16(A[1]));
    A[1] += 2;
    if (f_gt()) return false;
    sub_w(D(0), 1);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    uint32_t data = A[1] + idx(M68K.d[0]);
    bool flipped = tst8(SSTrack_Orientation) != 0;
    if (flipped) move_b(D(1), 0x80);
    move_b(D(6), m68k_rd8(data + 4));
    move_b(D(7), m68k_rd8(data + 5));
    if (!f_eq()) {                                  /* the angles not seen */
        unsigned from = 6, to = 7;
        if (flipped) {
            sub_w(D(6), M68K.d[1]);
            sub_w(D(7), M68K.d[1]);
            neg_w(D(6));
            neg_w(D(7));
            from = 7;
            to = 6;
        }
        move_b(D(1), m68k_rd8(a0 + o_angle));
        cmp_b(M68K.d[1], M68K.d[from]);
        if (!f_cs()) {
            cmp_b(M68K.d[1], M68K.d[to]);
            if (f_cs()) return false;
        }
    }
    move_b(D(2), m68k_rd8(data));
    move_b(D(4), m68k_rd8(data + 2));
    move_b(D(5), m68k_rd8(data + 3));
    if (flipped) {
        sub_w(D(2), 0x100);
        neg_w(D(2));
    }
    move_b(D(3), m68k_rd8(data + 1));
    if (f_mi()) {
        cmp_b(M68K.d[3], 0x48);
        if (!f_cs()) ext_w(D(3));
    }
    return true;
}

/* d1, d0: the place at the object's angle, d4 and d5 from the middle */
static void at_angle(void)
{
    muls_w(D(1), (int16_t)lo_w(M68K.d[4]));
    muls_w(D(0), (int16_t)lo_w(M68K.d[5]));
    asr_l(D(0), 8);
    asr_l(D(1), 8);
    add_w(D(1), M68K.d[2]);
    add_w(D(0), M68K.d[3]);
}

/* loc_351A0: its place, and its shadow's a quarter further out */
static void place(void)
{
    uint32_t a0 = A[0];
    uint16_t d7 = lo_w(M68K.d[7]);
    for (unsigned n = 2; n < 8; n++) moveq(D(n), 0);
    if (!look_up()) {
        andi_m8(a0 + o_render_flags, 0x7F);
        move_w(D(7), d7);
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(S2_CalcSine);
    at_angle();
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    M68K.d[0] = m68k_rd32(a0 + o_shadow);
    ccr_logic(M68K.d[0], 32);
    if (!f_eq()) {
        A[1] = M68K.d[0];
        move_b(D(0), m68k_rd8(a0 + o_angle));
        call_routine(S2_CalcSine);
        move_w(D(7), M68K.d[4]);
        lsr_w(D(7), 2);
        add_w(D(4), M68K.d[7]);
        move_w(D(7), M68K.d[5]);
        asr_w(D(7), 2);
        add_w(D(5), M68K.d[7]);
        at_angle();
        mv16(A[1] + o_x_pos, lo_w(M68K.d[1]));
        mv16(A[1] + o_y_pos, lo_w(M68K.d[0]));
    }
    ori_m8(a0 + o_render_flags, 0x80);
    move_w(D(7), d7);
}

/* loc_3529C: its shadow, of three shapes by the angle */
static void make_shadow(void)
{
    call_routine(SSAllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv32(a1 + o_shadow, a0);
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv8(a1 + o_routine, 4);
    mv32(a1 + o_mappings, Obj63_MapUnc_34492);
    mv16(a1 + o_art_tile, 0x623C);
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 5);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    static const uint8_t shape[5] = { 2, 1, 0, 1, 2 };
    unsigned n = 0;
    for (; n < 4; n++) {
        cmp_b(M68K.d[0], (uint8_t)(0x10 + 0x20 * n));
        if (!f_gt()) break;
    }
    if (n < 2) bset_m8(a1 + o_render_flags, 0);
    mv8(a1 + o_tilt, shape[n]);
    mv32(a0 + o_shadow, a1);
}

/* loc_3533A: the shadow, as large as what it is of */
static void shadow(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_gone) != 0) {
        jump_routine(S2_DeleteObject);
        return;
    }
    A[1] = m68k_rd32(a0 + o_shadow);
    if (!on_screen(A[1])) return;
    moveq(D(0), 9);
    sub_b(D(0), m68k_rd8(A[1] + o_anim));
    add_b(D(0), 1);
    cmp_b(M68K.d[0], 0x0A);
    if (f_eq()) move_w(D(0), 9);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_tilt));
    uint16_t tile = 0x623C;
    if (!f_eq()) {
        cmp_b(M68K.d[1], 1);
        tile = f_eq() ? 0x6262 : 0x629C;
    }
    add_w(D(0), M68K.d[1]);
    mv16(a0 + o_art_tile, tile);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    jump_routine(S2_DisplaySprite);
}

/* loc_3539E: AnimateSprite's, the script's times its own */
static void animate_ss(uint32_t scripts)
{
    A[1] = scripts;
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!f_mi()) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    add_w(D(0), M68K.d[0]);
    A[1] += sext_w(m68k_rd16(A[1] + idx(M68K.d[0])));
    mv8(a0 + o_anim_frame_duration, m68k_rd8(A[1]));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    move_b(D(0), m68k_rd8(A[1] + 1 + idx(M68K.d[1])));
    if (f_mi()) {
        mv8(a0 + o_anim_frame, 0);
        move_b(D(0), m68k_rd8(A[1] + 1));
    }
    and_b(D(0), 0x7F);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    move_b(D(1), m68k_rd8(a0 + o_status));
    and_b(D(1), 3);
    andi_m8(a0 + o_render_flags, 0xFC);
    ori_m8(a0 + o_render_flags, lo_b(M68K.d[1]));
    addi_m8(a0 + o_anim_frame, 1);
}

/* The shadow of what was touched, if it has one */
static void lose_shadow(void)
{
    uint32_t a0 = A[0];
    M68K.d[0] = m68k_rd32(a0 + o_shadow);
    ccr_logic(M68K.d[0], 32);
    if (f_eq()) return;
    mv32(a0 + o_shadow, 0);
    drop_shadow();
}

/* loc_35036: a ring taken, the player's three digits counted */
static void take(void)
{
    move_w(D(6), 0x0A);
    abi_Obj61_TestCollision();
    if (!f_cs()) return;
    ccr_cmp(A[1], MainCharacter, 32);
    add_m16(f_eq() ? Ring_count : Ring_count_2P, 1);
    uint32_t a1 = A[1];
    addi_m8(a1 + p_units, 1);
    cmp_m8(a1 + p_units, 0x0A);
    if (!f_lt()) {
        addi_m8(a1 + p_tens, 1);
        mv8(a1 + p_units, 0);
        cmp_m8(a1 + p_tens, 0x0A);
        if (!f_lt()) {
            addi_m8(a1 + p_hundreds, 1);
            mv8(a1 + p_tens, 0);
        }
    }
    mv8(A[0] + o_routine, 6);
    lose_shadow();
    move_w(D(0), 0xB5);
    call_routine(PlaySound2);
}

/* loc_34F28: a bomb touched */
static void explode(void)
{
    move_w(D(6), 8);
    abi_Obj61_TestCollision();
    if (!f_cs()) return;
    mv8(A[1] + o_collision_property, 1);
    move_w(D(0), 0xCB);
    call_routine(PlaySound2);
    uint32_t a0 = A[0];
    mv8(a0 + o_routine, 6);
    mv8(a0 + o_anim_frame, 0);
    mv8(a0 + o_anim_frame_duration, 0);
    lose_shadow();
}

/* Taken, or exploding: its last animation, in front when near */
static void last(uint16_t tile, uint32_t scripts)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_anim, 0x0A);
    mv16(a0 + o_art_tile, tile);
    cmp_m16(a0 + o_depth, 4);
    if (f_cs()) mv8(a0 + o_priority, 1);
    if (!come()) return;
    place();
    animate(scripts);
    jump_routine(S2_DisplaySprite);
}

static void ring(void)
{
    if (!come()) return;
    place();
    take();
    animate_ss(Ani_obj5B_obj60);
    if (on_screen(A[0])) jump_routine(S2_DisplaySprite);
}

static void bomb(void)
{
    if (!come()) return;
    place();
    animate_ss(Ani_obj61);
    if (!on_screen(A[0])) return;
    explode();
    jump_routine(S2_DisplaySprite);
}

static void init(uint32_t mappings, uint16_t tile, uint8_t kind)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_x_pos, 0x7F);
    mv16(a0 + o_y_pos, 0x58);
    mv32(a0 + o_mappings, mappings);
    mv16(a0 + o_art_tile, tile);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_collision_flags, kind);
}

void abi_Obj60(void)
{
    uint32_t t = indexed(Obj60_Index, A[0] + o_routine);
    switch (t) {
    case 0x034FB6:
        init(Obj5A_Obj5B_Obj60_MapUnc_3632A, 0x6322, 1);
        tst8(A[0] + o_angle);
        if (!f_mi()) make_shadow();
        /* fall through */
    case 0x034FF0: ring(); break;
    case 0x03533A: shadow(); break;
    case 0x035010: last(0x477F, Ani_obj5B_obj60); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj61(void)
{
    uint32_t t = indexed(Obj61_Index, A[0] + o_routine);
    switch (t) {
    case 0x034EC6:
        init(Obj61_MapUnc_36508, 0x238A, 2);
        mv8(SS_unk_DB4D, 0xFF);
        tst8(A[0] + o_angle);
        if (!f_mi()) make_shadow();
        /* fall through */
    case 0x034F06: bomb(); break;
    case 0x03533A: shadow(); break;
    case 0x034F6A: last(0x42B5, Ani_obj61); break;
    default: jump_routine(t); break;
    }
}

/* Up to ten of the player's rings (at a3) thrown around */
static void lose_rings(void)
{
    uint32_t a0 = A[0];
    A[3] = m68k_rd32(a0 + o_parent);
    uint32_t a3 = A[3];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a3 + p_tens));
    if (!f_eq()) {
        subi_m8(a3 + p_tens, 1);
        move_w(D(1), 0x0A);
        A[2] = byte_353EA;
    } else {
        move_b(D(1), m68k_rd8(a3 + p_hundreds));
        if (!f_eq()) {
            subi_m8(a3 + p_hundreds, 1);
            mv8(a3 + p_tens, 9);
            move_w(D(1), 0x0A);
            A[2] = byte_353EA;
        } else {
            move_b(D(1), m68k_rd8(a3 + p_units));
            if (!f_eq()) {
                mv8(a3 + p_units, 0);
                A[2] = btst(M68K.d[1], 0) ? byte_353F4 : byte_353EA;
            }
        }
    }
    cmp_m8(a3 + o_id, 9);
    sub_m16(f_eq() ? Ring_count : Ring_count_2P, lo_w(M68K.d[1]));
    move_w(D(2), M68K.d[1]);
    sub_w(D(2), 1);
    if (f_mi()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    A[1] = a0;
    for (;;) {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x5B);
        mv8(a1 + o_routine, 2);
        mv32(a1 + o_mappings, Obj5A_Obj5B_Obj60_MapUnc_3632A);
        mv16(a1 + o_art_tile, 0x6322);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 5);
        mv8(a1 + o_collision_flags, 0);
        mv8(a1 + o_anim, 8);
        mv16(a1 + o_x_pos, m68k_rd16(a3 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a3 + o_y_pos));
        move_b(D(0), m68k_rd8(a3 + o_angle));
        add_b(D(0), 0x40);
        add_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        call_routine(S2_CalcSine);
        muls_w(D(1), 0x400);
        asr_l(D(1), 8);
        mv16(a1 + o_x_vel, lo_w(M68K.d[1]));
        muls_w(D(0), 0x1000);
        asr_l(D(0), 8);
        mv16(a1 + o_y_vel, lo_w(M68K.d[0]));
        do {
            if (!dbra(D(2))) return;
            call_routine(SSAllocateObject);
        } while (!f_eq());
    }
}

void abi_Obj5B(void)
{
    uint32_t t = indexed(Obj5B_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x035410: lose_rings(); break;
    case 0x0354E4:
        call_routine(S2_ObjectMoveAndFall);
        add_m16(a0 + o_y_vel, 0x80);
        tst16(a0 + o_y_vel);
        if (!f_mi()) {                              /* falling: in front */
            mv8(a0 + o_priority, 0);
            mv8(a0 + o_anim, 9);
        }
        tst16(a0 + o_x_pos);
        if (!f_mi()) {
            cmp_m16(a0 + o_x_pos, 0x100);
            if (f_cs()) {
                cmp_m16(a0 + o_y_pos, 0xE0);
                if (!f_gt()) {
                    animate(Ani_obj5B_obj60);
                    jump_routine(S2_DisplaySprite);
                    break;
                }
            }
        }
        jump_routine(S2_DeleteObject);
        break;
    default: jump_routine(t); break;
    }
}

/* SSRainbowPaletteColors: d0 = 0 or 6 */
void abi_SSRainbowPaletteColors(void)
{
    for (unsigned n = 0; n < 3; n++)
        mv16(Normal_palette_line4 + 0x16 + 2 * n, m68k_rd16(word_35548 + 2 * n + idx(M68K.d[0])));
}

/* ---- Obj59: the emerald ------------------------------------------------------------------ */

#define Obj59_Index             0x035FCAu
#define word_35F92              0x035F92u   /* the emeralds' colors, three words each */
#define byte_361C8              0x0361C8u
#define Ani_obj59               0x036228u
#define Obj59_MapUnc_3625A      0x03625Au
#define PlayMusic               0x00135Eu
#define SSClearObjs             0x0361CCu
#define SS_New_Speed_Factor     W(0xDB12)
#define SS_Check_Rings_flag     W(0xDB86)
#define SS_Pause_Only_flag      W(0xDB87)
#define SS_Ring_Requirement     W(0xDB8C)
#define SS_NoCheckpointMsg_flag W(0xDBA0)
#define Current_Special_Stage   W(0xFE16)
#define Got_Emerald             W(0xFFB0)
#define Emerald_count           W(0xFFB1)
#define Got_Emeralds_array      W(0xFFB2)

enum { e_timer = 0x2A, e_x = 0x3A, e_y = 0x3B, e_bob = 0x3C, e_faded = 0x3E };

/* loc_35F76: the stage's emerald's colors */
static void emerald_colors(void)
{
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    for (uint32_t i = 0; i < 6; i += 2)
        mv16(Normal_palette_line4 + 0x16 + i, m68k_rd16(word_35F92 + i + idx(M68K.d[0])));
}

/* loc_360F0: near, the music fades; nearer, the rings are enough or not */
static void judge(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_anim, 3);
    if (f_cs()) return;
    if (!tst8(a0 + e_faded)) {
        move_w(D(0), 0xF9);
        call_routine(PlayMusic);
        st8(a0 + e_faded);
    }
    cmp_m8(a0 + o_anim, 6);
    if (f_cs()) return;
    move_w(D(2), m68k_rd16(Ring_count));
    add_w(D(2), m68k_rd16(Ring_count_2P));
    cmp_w(M68K.d[2], m68k_rd16(SS_Ring_Requirement));
    if (f_lt()) {                                   /* loc_36142: "not enough rings" */
        mv32(SS_New_Speed_Factor, 0);
        mv8(a0 + o_routine, 6);
        mv16(a0 + e_timer, 0x4F);
        move_w(D(0), 6);
        ss_print_message();
        return;
    }
    cmp_m8(a0 + o_anim, 9);
    if (f_cs()) return;
    mv16(a0 + e_timer, 0x63);
    mv8(a0 + o_routine, 8);
    move_w(D(0), 0x9D);
    call_routine(PlayMusic);
}

/* loc_3603C: its place, three quarters of the way out; its shadow's a quarter further out than
 * the pipe */
static void emerald_place(void)
{
    uint32_t a0 = A[0];
    uint16_t d7 = lo_w(M68K.d[7]);
    for (unsigned n = 2; n < 8; n++) moveq(D(n), 0);
    A[1] = m68k_rd32(SS_CurrentPerspective) + 2;
    move_w(D(0), m68k_rd16(a0 + o_depth));
    sub_w(D(0), 1);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    for (unsigned n = 0; n < 4; n++) move_b(D(2 + n), m68k_rd8(A[1] + n + idx(M68K.d[0])));
    for (unsigned n = 5; n >= 4; n--) {             /* twice, for the shadow */
        move_w(D(6), M68K.d[n]);
        swap_l(D(n));
        move_w(D(n), M68K.d[6]);
    }                                               /* (never negative: d3 is not extended) */
    for (unsigned n = 4; n <= 5; n++) {
        move_w(D(6), M68K.d[n]);
        add_w(D(n), M68K.d[n]);
        add_w(D(n), M68K.d[6]);
        lsr_w(D(n), 2);
    }
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(S2_CalcSine);
    at_angle();
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv8(a0 + e_x, lo_b(M68K.d[1]));
    mv8(a0 + e_y, lo_b(M68K.d[0]));
    swap_l(D(4));
    swap_l(D(5));
    A[1] = m68k_rd32(a0 + o_shadow);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(S2_CalcSine);
    move_w(D(6), M68K.d[4]);
    lsr_w(D(6), 2);
    add_w(D(4), M68K.d[6]);
    move_w(D(6), M68K.d[5]);
    asr_w(D(6), 2);
    add_w(D(5), M68K.d[6]);
    at_angle();
    mv16(A[1] + o_x_pos, lo_w(M68K.d[1]));
    mv16(A[1] + o_y_pos, lo_w(M68K.d[0]));
    move_w(D(7), d7);
}

static void emerald(void)
{
    judge();
    if (!come()) return;
    emerald_place();
    animate_ss(Ani_obj59);
    jump_routine(S2_DisplaySprite);
}

/* loc_36172: taken: it bobs over the players, then the stage is over: every object cleared,
 * its own return address too, so that RunObjects returns (ssobjects.h) */
static void taken(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + e_timer, 1);
    if (f_mi()) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(Current_Special_Stage));
        A[0] = Got_Emeralds_array;
        st8(A[0] + idx(M68K.d[0]));
        st8(Got_Emerald);
        addi_m8(Current_Special_Stage, 1);
        addi_m8(Emerald_count, 1);
        st8(SS_Check_Rings_flag);
        call_routine(SSClearObjs);
        M68K.d[0] = RunObjects_return;
        ccr_logic(M68K.d[0], 32);
        run_objects_dropped = true;
        return;
    }
    addi_m8(a0 + e_bob, 1);
    moveq(D(0), 0);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + e_y));
    move_b(D(0), m68k_rd8(a0 + e_bob));
    lsr_w(D(0), 2);
    and_w(D(0), 3);
    add_b(D(2), m68k_rd8(byte_361C8 + idx(M68K.d[0])));
    mv16(a0 + o_y_pos, lo_w(M68K.d[2]));
    jump_routine(S2_DisplaySprite);
}

void abi_Obj59(void)
{
    uint32_t a0 = A[0], t = indexed(Obj59_Index, a0 + o_routine);
    switch (t) {
    case 0x035FD4:
        st8(SS_NoCheckpointMsg_flag);
        st8(SS_Pause_Only_flag);
        sub_m16(a0 + e_timer, 1);
        cmp_m16(a0 + e_timer, 0xFFC4);
        if (!f_eq()) return;                        /* a second later */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(Current_Special_Stage));
        emerald_colors();
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj59_MapUnc_3625A);
        mv16(a0 + o_art_tile, 0x6174);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 4);
        mv16(a0 + o_depth, 0x36);
        mv8(a0 + o_angle, 0x40);
        make_shadow();
        /* fall through */
    case 0x036022: emerald(); break;
    case 0x03533A: shadow(); break;
    case 0x036160:                                  /* not enough: the stage ends */
        sub_m16(a0 + e_timer, 1);
        if (!f_mi()) { jump_routine(S2_DisplaySprite); return; }
        st8(SS_Check_Rings_flag);
        jump_routine(SSClearObjs);
        break;
    case 0x036172: taken(); break;
    default: jump_routine(t); break;
    }
}
