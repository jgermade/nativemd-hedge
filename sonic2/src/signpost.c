/*
 * signpost.c - Sonic 2's object 0D: the signpost at an act's end (s2disasm Obj0D,
 * Load_EndOfAct and PLCLoad_Signpost; REV01): turning when a player passes it, its sparkles,
 * then the results (or, of two players, the wait for the other).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 191B8-1958E).
 */
#include "objops.h"

#define Obj0D_Index             0x0191D8u
#define Obj0D_StateIndex        0x01935Eu
#define Obj0D_RingSparklePositions 0x019408u
#define TimeBonuses             0x0194D2u
#define Ani_obj0D               0x01958Eu
#define Obj0D_MapUnc_195BE      0x0195BEu
#define Obj0D_MapUnc_19656      0x019656u
#define Obj0D_MapRUnc_196EE     0x0196EEu
#define ArtUnc_Signpost         0x07A18Au
#define Obj25_MapUnc_12382      0x012382u
#define QueueDMATransfer        0x00144Eu
#define Game_Mode               W(0xF600)
#define Ctrl_1_Logical          W(0xF602)
#define Control_Locked          W(0xF7CC)
#define Bonus_Countdown_1       W(0xF7D2)
#define Bonus_Countdown_2       W(0xF7D4)
#define Update_Bonus_score      W(0xF7D6)
#define Camera_Min_X_pos        W(0xEEC8)
#define Camera_Max_X_pos        W(0xEECA)
#define Tails_Min_X_pos         W(0xEEF8)
#define Tails_Max_X_pos         W(0xEEFA)
#define Current_Act             W(0xFE11)
#define Time_Over_flag          W(0xFE1A)
#define Update_HUD_timer        W(0xFE1E)
#define Ring_count              W(0xFE20)
#define Timer_minute            W(0xFE23)
#define Timer_second            W(0xFE24)
#define Last_star_pole_hit      W(0xFE30)
#define Update_HUD_timer_2P     W(0xFECA)
#define Time_Over_flag_2P       W(0xFECC)
#define Last_star_pole_hit_2P   W(0xFEE0)
#define Loser_Time_Left         W(0xFEF8)
#define Results_Screen_2P       W(0xFF10)
#define Perfect_rings_left      W(0xFF40)
#define Player_mode             W(0xFF70)
#define Total_Bonus_Countdown   W(0xFF8E)
#define Level_Music             W(0xFF90)
#define Bonus_Countdown_3       W(0xFF92)
#define Signpost_prev_frame     W(0xFFCA)

enum { p_status_secondary = 0x2B, o_spin_time = 0x30, o_sparkle_time = 0x32, o_sparkle = 0x34, o_final = 0x36 };

/* The tiles of d5 + 1 pieces to VRAM d4: the first's word already in d1, or all from a2 */
static void load_tiles(bool from_list)
{
    do {
        if (from_list) {
            moveq(D(1), 0);
            move_w(D(1), next_word());
        }
        from_list = true;
        move_w(D(3), M68K.d[1]);
        lsr_w(D(3), 8);
        and_w(D(3), 0xF0);
        add_w(D(3), 0x10);
        and_w(D(1), 0x0FFF);
        lsl_l(D(1), 5);
        add_l(D(1), ArtUnc_Signpost);
        move_w(D(2), M68K.d[4]);
        add_w(D(4), M68K.d[3]);
        add_w(D(4), M68K.d[3]);
        call_routine(QueueDMATransfer);
    } while (dbra(D(5)));
}

/* PLCLoad_Signpost: two players' signpost, its frame's tiles */
static void load_frame(void)
{
    if (tst16(Two_player_mode) == 0) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mapping_frame));
    cmp_b(M68K.d[0], m68k_rd8(Signpost_prev_frame));
    if (f_eq()) return;
    mv8(Signpost_prev_frame, lo_b(M68K.d[0]));
    A[2] = Obj0D_MapRUnc_196EE;
    add_w(D(0), M68K.d[0]);
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    move_w(D(5), next_word());
    sub_w(D(5), 1);
    if (f_mi()) return;
    move_w(D(4), 0xBD00);
    load_tiles(true);
}

/* A player at the post, passing it with its timer on */
static bool passed(uint32_t player)
{
    A[1] = player;
    move_w(D(0), m68k_rd16(player + o_x_pos));
    sub_w(D(0), m68k_rd16(A[0] + o_x_pos));
    if (f_cs()) return false;
    cmp_w(M68K.d[0], 0x20);
    return f_cs();
}

static void start_turning(uint32_t timer, uint32_t max_x, uint32_t min_x)
{
    uint32_t a0 = A[0];
    move_w(D(0), 0xCF);
    call_routine(S2_PlayMusic);
    clr8(timer);
    mv16(a0 + o_anim, 1);
    mv16(a0 + o_spin_time, 0);
    mv16(min_x, m68k_rd16(max_x));
    mv8(a0 + o_routine_secondary, 2);
    cmp_m8(Loser_Time_Left, 0x0C);
    if (!f_hi()) {
        move_w(D(0), m68k_rd16(Level_Music));
        call_routine(S2_PlayMusic);
    }
}

/* The other of two players has a minute */
static void hurry(void)
{
    if (tst16(Two_player_mode) == 0) return;
    mv16(Loser_Time_Left, 0x3C3C);
    move_w(D(0), 0xD3);
    call_routine(S2_PlaySound);
}

static void look_for_players(void)
{
    uint32_t a0 = A[0];
    if (tst8(Update_HUD_timer) != 0 && passed(MainCharacter)) {
        start_turning(Update_HUD_timer, Camera_Max_X_pos, Camera_Min_X_pos);
        if (tst8(a0 + o_final) != 0) return;
        mv8(a0 + o_final, 3);
        cmp_m16(Player_mode, 2);
        if (f_eq()) mv8(a0 + o_final, 4);
        hurry();
        return;
    }
    if (tst16(Two_player_mode) == 0) return;
    if (tst8(Update_HUD_timer_2P) == 0) return;
    if (!passed(Sidekick)) return;
    start_turning(Update_HUD_timer_2P, Tails_Max_X_pos, Tails_Min_X_pos);
    if (tst8(a0 + o_final) != 0) return;
    mv8(a0 + o_final, 4);
    hurry();
}

/* State 2: turning, a sparkle every twelve frames */
static void turn(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_spin_time, 1);
    if (f_mi()) {
        mv16(a0 + o_spin_time, 0x3C);
        addi_m8(a0 + o_anim, 1);
        cmp_m8(a0 + o_anim, 3);
        if (f_eq()) {
            mv8(a0 + o_routine_secondary, 4);
            mv8(a0 + o_anim, m68k_rd8(a0 + o_final));
            if (tst16(Two_player_mode) != 0) mv8(a0 + o_routine_secondary, 6);
        }
    }
    sub_m16(a0 + o_sparkle_time, 1);
    if (!f_mi()) return;
    mv16(a0 + o_sparkle_time, 0x0B);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_sparkle));
    addi_m8(a0 + o_sparkle, 2);
    andi_m8(a0 + o_sparkle, 0x0E);
    A[2] = Obj0D_RingSparklePositions + idx(M68K.d[0]);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x25);
    mv8(a1 + o_routine, 6);
    move_b(D(0), m68k_rd8(A[2]));
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A[2] + 1));
    A[2] += 2;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
    mv32(a1 + o_mappings, Obj25_MapUnc_12382);
    mv16(a1 + o_art_tile, 0x26BC);
    call_routine(Adjust2PArtPointer2);
    mv8(A[1] + o_render_flags, 4);
    mv8(A[1] + o_priority, 2);
    mv8(A[1] + o_width_pixels, 8);
}

/* Load_EndOfAct: the results (object 3A) and their bonuses */
void abi_Load_EndOfAct(void)
{
    A[1] = MainCharacter;
    clr8(A[1] + p_status_secondary);
    clr8(Update_HUD_timer);
    call_routine(S2_AllocateObject);
    if (f_eq()) mv8(A[1] + o_id, 0x3A);
    moveq(D(0), 0x26);
    cmp_m16(Player_mode, 2);
    if (f_eq()) moveq(D(0), 0x42);
    call_routine(S2_LoadPLC2);
    mv8(Update_Bonus_score, 1);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Timer_minute));
    mulu_w(D(0), 0x3C);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Timer_second));
    add_w(D(0), M68K.d[1]);
    divu_w(D(0), 0x0F);
    moveq(D(1), 0x14);
    cmp_w(M68K.d[0], M68K.d[1]);
    if (!f_cs()) move_w(D(0), M68K.d[1]);
    add_w(D(0), M68K.d[0]);
    mv16(Bonus_Countdown_1, m68k_rd16(TimeBonuses + idx(M68K.d[0])));
    move_w(D(0), m68k_rd16(Ring_count));
    mulu_w(D(0), 0x0A);
    mv16(Bonus_Countdown_2, lo_w(M68K.d[0]));
    clr16(Total_Bonus_Countdown);
    clr16(Bonus_Countdown_3);
    if (tst16(Perfect_rings_left) == 0) mv16(Bonus_Countdown_3, 5000);
    move_w(D(0), 0x9A);
    call_routine(S2_PlayMusic);
}

/* State 4: the player runs out of the screen */
static void leave(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    if (!btst(m68k_rd8(MainCharacter + o_status), 1)) {
        mv8(Control_Locked, 1);
        mv16(Ctrl_1_Logical, 0x800);
    }
    if (tst8(MainCharacter) != 0) {
        move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        move_w(D(1), m68k_rd16(Camera_Max_X_pos));
        add_w(D(1), 0x128);
        cmp_w(M68K.d[0], M68K.d[1]);
        if (f_cs()) return;
    }
    mv8(A[0] + o_routine_secondary, 0);
    abi_Load_EndOfAct();
}

/* State 6: two players', until both are done */
static void wait_for_both(void)
{
    sub_m16(A[0] + o_spin_time, 1);
    if (!f_mi()) return;
    if (tst8(Time_Over_flag) != 0) return;
    if (tst8(Time_Over_flag_2P) != 0) return;
    if (tst8(Update_HUD_timer) != 0) return;
    if (tst8(Update_HUD_timer_2P) != 0) return;
    mv8(Last_star_pole_hit, 0);
    mv8(Last_star_pole_hit_2P, 0);
    mv8(Game_Mode, 0x18);
    mv16(Results_Screen_2P, 0);
}

static void main_routine(void)
{
    look_for_players();
    uint32_t t = indexed(Obj0D_StateIndex, A[0] + o_routine_secondary);
    switch (t) {
    case 0x019366: break;
    case 0x019368: turn(); break;
    case 0x019418: leave(); break;
    case 0x0194FC: wait_for_both(); break;
    default: jump_routine(t); break;
    }
}

static void init(void)
{
    uint32_t a0 = A[0];
    if (tst16(Two_player_mode) != 0) {
        mv32(a0 + o_mappings, Obj0D_MapUnc_19656);
        mv16(a0 + o_art_tile, 0x05E8);
        mv8(Signpost_prev_frame, 0xFF);
        moveq(D(1), 0);
        move_w(D(1), 0x1020);
        move_w(D(4), 0xFF80);
        moveq(D(5), 0);
        load_tiles(false);
    } else {
        cmp_m16(Current_Zone, 0x0401);
        if (!f_eq() && tst8(Current_Act) != 0) {    /* none in an act 2 but Metropolis' */
            mv16(a0 + o_x_pos, 0);
            return;
        }
        mv32(a0 + o_mappings, Obj0D_MapUnc_195BE);
        mv16(a0 + o_art_tile, 0x0434);
    }
    addi_m8(a0 + o_routine, 2);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x18);
    mv8(a0 + o_priority, 4);
    mv16(Loser_Time_Left, 0x3C3C);
    main_routine();
}

void abi_Obj0D(void)
{
    uint32_t t = indexed(Obj0D_Index, A[0] + o_routine);
    switch (t) {
    case 0x0191DC: init(); break;
    case 0x01924C: main_routine(); break;
    default: call_routine(t); break;
    }
    animate(Ani_obj0D);
    load_frame();
    jump_routine(S2_MarkObjGone);
}
