/*
 * boss.c - Sonic 2's bosses' explosions (object 58) and what their code shares: the hits, the
 * end, the movement, the animation of a sprite's parts (s2disasm Obj58, Boss_HandleHits,
 * Boss_Defeat, Boss_MoveObject, AnimateBoss, Boss_LoadExplosion; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2D494-2D50A, 2D57C-2D714).
 */
#include "boss.h"

#define Obj58_Index             0x02D4A2u
#define Obj58_MapUnc_2D50A      0x02D50Au
#define Normal_palette_line2_1  W(0xFB22)

/* ---- Object 58 ---- */

void abi_Obj58(void)
{
    uint32_t t = indexed(Obj58_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02D4A6:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj58_MapUnc_2D50A);
        mv16(a0 + o_art_tile, 0x8580);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 0);
        mv8(a0 + o_collision_flags, 0);
        mv8(a0 + o_width_pixels, 0x0C);
        mv8(a0 + o_anim_frame_duration, 7);
        mv8(a0 + o_mapping_frame, 0);
        move_w(D(0), 0xC4);
        jump_routine(S2_PlaySound);
        break;
    case 0x02D4EC:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) {
            mv8(a0 + o_anim_frame_duration, 7);
            addi_m8(a0 + o_mapping_frame, 1);
            cmp_m8(a0 + o_mapping_frame, 7);
            if (f_eq()) {
                jump_routine(S2_DeleteObject);
                break;
            }
        }
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- What the bosses share ---- */

/* Hit: a flash and a sound */
bool boss_flash(uint32_t timer, uint8_t time, uint8_t collision)
{
    if (tst8(timer) == 0) {
        mv8(timer, time);
        move_w(D(0), 0xAC);
        call_routine(S2_PlaySound);
    }
    A[1] = Normal_palette_line2_1;
    moveq(D(0), 0);
    if (tst16(A[1]) == 0) move_w(D(0), 0xEEE);
    mv16(A[1], lo_w(M68K.d[0]));
    subi_m8(timer, 1);
    if (!f_eq()) return false;
    mv8(A[0] + o_collision_flags, collision);
    return true;
}

bool boss_hits(uint8_t over, uint8_t time, uint8_t collision)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_boss_routine, over);
    if (!f_cs()) return false;
    if (tst8(a0 + o_hits) == 0) return true;
    if (tst8(a0 + o_collision_flags) == 0) boss_flash(a0 + o_flash, time, collision);
    return false;
}

void boss_defeat(uint8_t routine)
{
    moveq(D(0), 0x64);
    call_routine(S2_AddPoints);
    mv16(Boss_Countdown, 0xB3);
    mv8(A[0] + o_boss_routine, routine);
}

void boss_capsule_art(void)
{
    moveq(D(0), 0x40);
    call_routine(S2_LoadPLC);
}

void abi_Boss_HandleHits(void)
{
    if (boss_hits(8, 0x20, 0x0F)) abi_Boss_Defeat();
}

void abi_Boss_Defeat(void)
{
    boss_defeat(8);
    boss_capsule_art();
}

void boss_float(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    call_routine(S2_CalcSine);
    asr_w(D(0), 6);
    add_w(D(0), m68k_rd16(Boss_Y_pos));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv16(a0 + o_x_pos, m68k_rd16(Boss_X_pos));
    addi_m8(a0 + o_mapping_frame, 2);
}

void boss_place(void)
{
    mv16(A[0] + o_y_pos, m68k_rd16(Boss_Y_pos));
    mv16(A[0] + o_x_pos, m68k_rd16(Boss_X_pos));
}

void boss_part_falls(uint32_t y, uint32_t vel, uint32_t part_y, uint16_t floor)
{
    M68K.d[0] = m68k_rd32(y);
    move_w(D(1), m68k_rd16(vel));
    add_m16(vel, 0x38);
    ext_l(D(1));
    asl_l(D(1), 8);
    add_l(D(0), M68K.d[1]);
    mv32(y, M68K.d[0]);
    mv16(part_y, m68k_rd16(y));
    cmp_m16(part_y, floor);
    if (!f_lt()) mv16(vel, 0);
}

void boss_copy(uint32_t from)
{
    moveq(D(0), 0);
    move_w(D(1), 0x0F);
    do {
        uint32_t v = m68k_rd32(from + idx(M68K.d[0]));
        mv32(A[1] + idx(M68K.d[0]), v);
        add_w(D(0), 4);
    } while (dbra(D(1)));
}

void boss_music_back(void)
{
    call_routine(PlayLevelMusic);
    call_routine(LoadPLC_AnimalExplosion);
}

void abi_Boss_MoveObject(void)
{
    move_by_speed(Boss_X_pos, Boss_Y_pos, Boss_X_vel);
}

/* d6+1 parts from the animation array at a2 (the animation, the one before; the frame, its
 * time) to the frames at a3, by the scripts at a4 */
static void animate_parts(void)
{
    do {
        A[1] = A[4];
        moveq(D(0), 0);
        moveq(D(1), 0);
        moveq(D(2), 0);
        moveq(D(4), 0);
        move_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        move_b(D(1), M68K.d[0]);
        lsr_b(D(1), 4);
        and_b(D(0), 0x0F);
        move_b(D(2), M68K.d[0]);
        cmp_b(M68K.d[1], M68K.d[0]);
        if (!f_eq()) *D(4) = set_b(M68K.d[4], 0xFF);
        move_b(D(5), M68K.d[0]);
        lsl_b(D(5), 4);
        or_b(D(5), M68K.d[0]);
        move_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        move_b(D(1), M68K.d[0]);
        lsr_b(D(1), 4);
        tst_b(M68K.d[4]);
        if (!f_eq()) {                              /* another animation: from its start */
            moveq(D(0), 0);
            moveq(D(1), 0);
        }
        and_b(D(0), 0x0F);
        sub_b(D(0), 1);
        if (f_mi()) {
            bool frame = true;
            add_w(D(2), M68K.d[2]);
            A[1] += sext_w(m68k_rd16(A[1] + idx(M68K.d[2])));
            move_b(D(0), m68k_rd8(A[1]));
            move_b(D(2), m68k_rd8(A[1] + 1 + idx(M68K.d[1])));
            if (f_mi()) {
                add_b(D(2), 1);
                if (f_eq()) {                       /* FF: again */
                    move_b(D(1), 0);
                    move_b(D(2), m68k_rd8(A[1] + 1));
                } else {
                    add_b(D(2), 1);
                    if (f_eq()) {                   /* FE: the boss's next routine */
                        addi_m8(A[0] + o_boss_routine, 2);
                        return;
                    }
                    add_b(D(2), 1);
                    if (f_eq()) {                   /* FD: another animation */
                        and_b(D(5), 0xF0);
                        or_b(D(5), m68k_rd8(A[1] + 2 + idx(M68K.d[1])));
                        frame = false;
                    } else {
                        add_b(D(2), 1);
                        if (!f_eq()) return;
                        moveq(D(3), 0);             /* FC: from another frame */
                        move_b(D(1), m68k_rd8(A[1] + 2 + idx(M68K.d[1])));
                        move_b(D(2), m68k_rd8(A[1] + 1 + idx(M68K.d[1])));
                    }
                }
            }
            if (frame) {
                and_b(D(2), 0x7F);
                mv8(A[3], lo_b(M68K.d[2]));
                add_b(D(1), 1);
            }
        }
        lsl_b(D(1), 4);
        or_b(D(0), M68K.d[1]);
        mv8(A[2] - 1, lo_b(M68K.d[0]));
        mv8(A[2] - 2, lo_b(M68K.d[5]));
        A[3] += 6;
    } while (dbra(D(6)));
}

/* The main sprite, if it has a frame, and its children; the scripts at a1 */
void abi_AnimateBoss(void)
{
    uint32_t a0 = A[0];
    moveq(D(6), 0);
    A[4] = A[1];
    A[2] = Boss_AnimationArray;
    A[3] = a0 + m_frame;
    if (tst8(A[3]) == 0) A[2] += 2;
    else animate_parts();
    moveq(D(6), 0);
    move_b(D(6), m68k_rd8(a0 + m_children));
    sub_w(D(6), 1);
    if (f_mi()) return;
    A[3] = a0 + m_sub2_frame;
    animate_parts();
}

/* One every 8 frames, somewhere on the boss */
void abi_Boss_LoadExplosion(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 7);
    if (!f_eq()) return;
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x58);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    call_routine(S2_RandomNumber);
    move_w(D(1), M68K.d[0]);
    moveq(D(1), 0);
    move_b(D(1), M68K.d[0]);
    lsr_b(D(1), 2);
    sub_w(D(1), 0x20);
    add_m16(a1 + o_x_pos, lo_w(M68K.d[1]));
    lsr_w(D(0), 8);
    lsr_b(D(0), 2);
    sub_w(D(0), 0x20);
    add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
}
