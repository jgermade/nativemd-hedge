/*
 * water.c - what a level's water, wind and oil do each frame (s2disasm: s2.asm
 * UpdateWaterSurface, WaterEffects with MoveWater, DynamicWater, WindTunnel and OilSlides;
 * REV01, fixBugs = 0).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 44E4-481E).
 */
#include "objops.h"

#define Level_frame_counter_low W(0xFE05)               /* Level_frame_counter's low byte */
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Deform_lock             W(0xEEDC)
#define Water_flag              W(0xF730)
#define WaterSurface1_x         W(0xB388)
#define WaterSurface2_x         W(0xB3C8)
#define Hint_counter_low        W(0xF625)               /* Hint_counter_reserve's low byte */
#define Water_Level_1           W(0xF646)               /* as drawn: with the swell */
#define Water_Level_2           W(0xF648)
#define Water_Level_3           W(0xF64A)               /* where it goes */
#define Water_on                W(0xF64C)               /* its speed */
#define Water_fullscreen_flag   W(0xF64E)
#define WindTunnel_flag         W(0xF7C7)
#define WindTunnel_holding_flag W(0xF7C9)
#define Current_ZoneAndAct      W(0xFE10)
#define Oscillating_Data        W(0xFE60)
#define Ctrl_1_Held             W(0xF604)
#define Ctrl_1_Held_Logical     W(0xF602)
#define Ctrl_2_Held_Logical     W(0xF66A)
#define Level_Layout            W(0x8000)

#define Dynamic_water_routine_table 0x0045D8u
#define DynamicWaterNull            0x0045F8u
#define DynamicWaterCPZ2            0x0045FAu
#define WindTunnelsCoordinates      0x0046A8u
#define OilSlides_Speeds            0x0047DEu
#define OilSlides_Chunks_End        0x00481Eu

enum { wing_fortress_zone = 0x06, oil_ocean_zone = 0x0A, aquatic_ruin_zone = 0x0F,
       o_move_lock = 0x2E, o_status_secondary = 0x2B,
       AniIDSonAni_Walk = 0x00, AniIDSonAni_Wait = 0x05, AniIDSonAni_Float2 = 0x0F,
       AniIDSonAni_Slide = 0x1B, SndID_OilSlide = 0xF0 };

void abi_UpdateWaterSurface(void)
{
    if (!tst8(Water_flag)) return;
    move_w(D(1), m68k_rd16(Camera_X_pos));
    if (btst(m68k_rd8(Level_frame_counter_low), 0)) add_w(D(1), 0x20);
    move_w(D(0), M68K.d[1]);
    add_w(D(0), 0x60);
    mv16(WaterSurface1_x, lo_w(M68K.d[0]));
    add_w(D(1), 0x120);
    mv16(WaterSurface2_x, lo_w(M68K.d[1]));
}

/* The level's water goes to where its act's routine says (only CPZ act 2 has one) */
static void dynamic_water(void)
{
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(Current_ZoneAndAct));
    sub_w(D(0), 0x800);
    ror_b(D(0), 1);
    lsr_w(D(0), 6);
    and_w(D(0), 0xFFFE);
    move_w(D(0), m68k_rd16(Dynamic_water_routine_table + idx(M68K.d[0])));
    uint32_t t = Dynamic_water_routine_table + idx(M68K.d[0]);
    if (t == DynamicWaterCPZ2) {
        cmp_m16(Camera_X_pos, 0x1DE0);
        if (!f_cs()) mv16(Water_Level_3, 0x510);
    } else if (t != DynamicWaterNull) call_routine(t);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Water_on));
    move_w(D(0), m68k_rd16(Water_Level_3));
    sub_w(D(0), m68k_rd16(Water_Level_2));
    if (f_eq()) return;
    if (f_cs()) neg_w(D(1));
    add_m16(Water_Level_2, lo_w(M68K.d[1]));
}

static void move_water(void)
{
    clr8(Water_fullscreen_flag);
    moveq(D(0), 0);
    cmp_m8(Current_Zone, aquatic_ruin_zone);
    if (!f_eq()) {                                      /* a swell, but in ARZ */
        move_b(D(0), m68k_rd8(Oscillating_Data));
        lsr_w(D(0), 1);
    }
    add_w(D(0), m68k_rd16(Water_Level_2));
    mv16(Water_Level_1, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(Water_Level_1));
    sub_w(D(0), m68k_rd16(Camera_Y_pos));
    if (f_cs()) {
        tst_w(M68K.d[0]);
        if (f_mi()) {                                   /* above the screen: all under water */
            mv8(Hint_counter_low, 0xDF);
            mv8(Water_fullscreen_flag, 1);
        }
    }
    cmp_w(M68K.d[0], 0xDF);
    if (!f_cs()) move_w(D(0), 0xDF);
    mv8(Hint_counter_low, lo_b(M68K.d[0]));
}

/* The wind of Wing Fortress: two areas */
static void wind_tunnel(void)
{
    if (tst16(Debug_placement_mode)) return;
    A[2] = WindTunnelsCoordinates;
    moveq(D(1), 1);
    A[1] = MainCharacter;
    do {
        move_w(D(0), m68k_rd16(A[1] + o_x_pos));
        cmp_w(M68K.d[0], m68k_rd16(A[2]));
        if (f_cs()) goto leave;
        cmp_w(M68K.d[0], m68k_rd16(A[2] + 4));
        if (!f_cs()) goto leave;
        move_w(D(2), m68k_rd16(A[1] + o_y_pos));
        cmp_w(M68K.d[2], m68k_rd16(A[2] + 2));
        if (f_cs()) goto leave;
        cmp_w(M68K.d[2], m68k_rd16(A[2] + 6));
        if (!f_cs()) goto leave;
        if (tst8(WindTunnel_holding_flag)) return;
        cmp_m8(A[1] + o_routine, 4);
        if (!f_cs()) { clr8(WindTunnel_flag); return; } /* hurt */
        mv8(WindTunnel_flag, 1);
        sub_m16(A[1] + o_x_pos, 4);
        mv16(A[1] + o_x_vel, 0xFC00);
        mv16(A[1] + o_y_vel, 0);
        mv8(A[1] + o_anim, AniIDSonAni_Float2);
        bset_m8(A[1] + o_status, 1);
        if (btst(m68k_rd8(Ctrl_1_Held), 0)) sub_m16(A[1] + o_y_pos, 1);
        if (btst(m68k_rd8(Ctrl_1_Held), 1)) add_m16(A[1] + o_y_pos, 1);
        return;
    leave:
        A[2] += 8;
    } while (dbra(D(1)));
    if (!tst8(WindTunnel_flag)) return;
    mv8(A[1] + o_anim, AniIDSonAni_Walk);
    clr8(WindTunnel_flag);
}

static void face(bool left)
{
    if (left) bset_m8(A[1] + o_status, 0); else bclr_m8(A[1] + o_status, 0);
}

/* Oil Ocean's slides, for the player at a1 with the pad d2: the 128x128 chunk he stands on */
static void oil_slide(void)
{
    if (!btst(m68k_rd8(A[1] + o_status), 1)) {
        move_w(D(0), m68k_rd16(A[1] + o_y_pos));
        add_w(D(0), M68K.d[0]);
        and_w(D(0), 0xF00);
        move_w(D(1), m68k_rd16(A[1] + o_x_pos));
        lsr_w(D(1), 7);
        and_w(D(1), 0x7F);
        add_w(D(0), M68K.d[1]);
        A[2] = Level_Layout;
        move_b(D(0), m68k_rd8(A[2] + idx(M68K.d[0])));
        A[2] = OilSlides_Chunks_End;
        moveq(D(1), 0x1F);
        do {
            A[2] -= 1;
            cmp_b(M68K.d[0], m68k_rd8(A[2]));
        } while (!f_eq() && dbra(D(1)));
    }
    if (!f_eq()) {                                      /* in the air or not on one: it is over */
        if (!(tst8(A[1] + o_status_secondary) & 0x80)) return;
        mv16(A[1] + o_move_lock, 5);
        andi_m8(A[1] + o_status_secondary, 0x7F);
        return;
    }
    A[2] = OilSlides_Speeds;
    move_b(D(0), m68k_rd8(A[2] + idx(M68K.d[1])));
    if (!f_eq()) {                                      /* a slope: to its speed, no control */
        move_b(D(1), m68k_rd8(A[1] + o_inertia));
        tst_b(M68K.d[0]);
        if (f_mi()) {
            cmp_b(M68K.d[1], M68K.d[0]);
            if (f_gt()) sub_m16(A[1] + o_inertia, 0x40);
        } else {
            cmp_b(M68K.d[1], M68K.d[0]);
            if (f_lt()) add_m16(A[1] + o_inertia, 0x40);
        }
        face(false);
        tst_b(M68K.d[1]);
        if (f_mi()) face(true);
        mv8(A[1] + o_anim, AniIDSonAni_Slide);
        ori_m8(A[1] + o_status_secondary, 0x80);
        move_b(D(0), m68k_rd8(Vint_runcount_low));
        and_b(D(0), 0x1F);
        if (!f_eq()) return;
        move_w(D(0), SndID_OilSlide);
        call_routine(S2_PlaySound);
        return;
    }
    move_w(D(1), 4);                                    /* flat: slow, the pad accelerates */
    move_w(D(0), m68k_rd16(A[1] + o_inertia));
    if (btst(M68K.d[2], 2)) {
        mv8(A[1] + o_anim, AniIDSonAni_Walk);
        face(true);
        sub_w(D(0), M68K.d[1]);
        tst_w(M68K.d[0]);
        if (f_mi()) sub_w(D(0), M68K.d[1]);
    }
    if (btst(M68K.d[2], 3)) {
        mv8(A[1] + o_anim, AniIDSonAni_Walk);
        face(false);
        add_w(D(0), M68K.d[1]);
        tst_w(M68K.d[0]);
        if (!f_mi()) add_w(D(0), M68K.d[1]);
    }
    move_w(D(1), 4);
    tst_w(M68K.d[0]);
    if (!f_eq()) {
        if (f_mi()) add_w(D(0), M68K.d[1]); else sub_w(D(0), M68K.d[1]);
        if (!f_hi()) {                                  /* stopped */
            move_w(D(0), 0);
            mv8(A[1] + o_anim, AniIDSonAni_Wait);
        }
    }
    mv16(A[1] + o_inertia, lo_w(M68K.d[0]));
    ori_m8(A[1] + o_status_secondary, 0x80);
}

void abi_WaterEffects(void)
{
    if (tst8(Water_flag)) {
        if (!tst8(Deform_lock)) {
            cmp_m8(MainCharacter + o_routine, 6);
            if (f_cs()) dynamic_water();
        }
        move_water();
    }
    cmp_m8(Current_Zone, oil_ocean_zone);               /* NonWaterEffects */
    if (f_eq()) {
        A[1] = MainCharacter;
        move_b(D(2), m68k_rd8(Ctrl_1_Held_Logical));
        oil_slide();
        A[1] = Sidekick;
        move_b(D(2), m68k_rd8(Ctrl_2_Held_Logical));
        oil_slide();
    }
    cmp_m8(Current_Zone, wing_fortress_zone);
    if (f_eq()) wind_tunnel();
}
