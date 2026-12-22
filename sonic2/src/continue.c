/*
 * continue.c - Sonic 2's continue screen: its text and icons (object DA), Sonic and Tails (DB)
 * (s2disasm ObjDA, ObjDB; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 7A68-7CB6).
 */
#include "objops.h"

#define ObjDA_Index             0x007A76u
#define ObjDA_XPositions        0x007AB2u
#define ObjDA_MapUnc_7CB6       0x007CB6u
#define ObjDB_Index             0x007B96u
#define Ani_objDB               0x007CB0u
#define MapUnc_Sonic            0x06FBE0u
#define MapUnc_Tails            0x0739E2u
#define Ctrl_1_Press            W(0xF605)
#define Vint_runcount           W(0xFE0C)
#define Continue_count          W(0xFE18)

enum { o_y_pixel = 0x0A };

/* An icon for each continue but the first, 15 at most, in both ways from the middle; false with
 * none */
static bool make_icons(void)
{
    uint32_t a0 = A[0];
    A[1] = a0;
    A[2] = ObjDA_XPositions;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Continue_count));
    sub_b(D(1), 2);
    if (f_cs()) {
        jump_routine(S2_DeleteObject);
        return false;
    }
    moveq(D(3), 1);
    cmp_b(M68K.d[1], 0x0E);
    if (!f_cs()) {
        moveq(D(3), 0);
        moveq(D(1), 0x0E);
    }
    move_b(D(2), M68K.d[1]);
    and_b(D(2), 1);
    do {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0xDA);
        mv16(a1 + o_x_pos, next_word());
        tst_b(M68K.d[2]);
        if (!f_eq()) sub_m16(a1 + o_x_pos, 0x0A);
        mv16(a1 + o_y_pixel, 0xD0);
        mv8(a1 + o_mapping_frame, 4);
        mv8(a1 + o_routine, 6);
        mv32(a1 + o_mappings, ObjDA_MapUnc_7CB6);
        mv16(a1 + o_art_tile, 0x8524);
        call_routine(Adjust2PArtPointer2);
        mv8(a1 + o_render_flags, 0);
        A[1] = a1 + 0x40;
    } while (dbra(D(1)));
    A[1] -= 0x40;
    mv8(A[1] + o_subtype, lo_b(M68K.d[3]));
    return true;
}

/* An icon; the last one blinks and goes as Sonic runs */
static void icon(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_subtype) != 0) {
        cmp_m8(MainCharacter + o_routine, 4);
        if (!f_cs()) {
            move_b(D(0), m68k_rd8(Vint_runcount + 3));
            and_b(D(0), 1);
            if (f_eq()) {
                if (tst16(MainCharacter + o_x_vel) != 0) jump_routine(S2_DeleteObject);
                return;
            }
        }
    }
    move_b(D(0), m68k_rd8(Vint_runcount + 3));
    and_b(D(0), 0x0F);
    if (f_eq()) bchg_m8(a0 + o_mapping_frame, 0);
    jump_routine(S2_DisplaySprite);
}

void abi_ObjDA(void)
{
    uint32_t t = indexed(ObjDA_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x007A7E:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, ObjDA_MapUnc_7CB6);
        mv16(a0 + o_art_tile, 0x8500);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 0);
        mv8(a0 + o_width_pixels, 0x3C);
        mv16(a0 + o_x_pos, 0x120);
        mv16(a0 + o_y_pixel, 0xC0);
        /* fall through */
    case 0x007AAC: jump_routine(S2_DisplaySprite); break;
    case 0x007AD0:
        if (make_icons()) icon();
        break;
    case 0x007B46: icon(); break;
    default: jump_routine(t); break;
    }
}

static void run_sound(void)
{
    clr16(A[0] + o_inertia);
    move_b(D(0), 0xE0);
    call_routine(S2_PlaySound);
}

/* Faster to `speed`; then it goes */
static void run(uint16_t speed, uint16_t step)
{
    uint32_t a0 = A[0];
    cmp_m16(a0 + o_inertia, speed);
    if (f_eq()) mv16(a0 + o_x_vel, 0x1000);
    else add_m16(a0 + o_inertia, step);
    call_routine(S2_ObjectMove);
}

static void look(uint16_t x, uint16_t y, uint32_t mappings, uint16_t tile, uint8_t anim)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_x_pos, x);
    mv16(a0 + o_y_pos, y);
    mv32(a0 + o_mappings, mappings);
    mv16(a0 + o_art_tile, tile);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 2);
    mv8(a0 + o_anim, anim);
}

static void sonic(uint32_t t)
{
    uint32_t a0 = A[0];
    if (t == 0x007BA2) look(0x9C, 0x19C, MapUnc_Sonic, 0x780, 0x20);
    bool runs = t == 0x007BFA;
    if (!runs) {
        tst8(Ctrl_1_Press);
        if (f_mi()) {
            addi_m8(a0 + o_routine, 2);
            mv8(a0 + o_anim, 0x21);
            run_sound();
            runs = true;
        }
    }
    if (runs) run(0x800, 0x20);
    call_routine(S2_Sonic_Animate);
    call_routine(S2_LoadSonicDynPLC);
}

static void tails(uint32_t t)
{
    uint32_t a0 = A[0];
    if (t == 0x007C22) look(0xB8, 0x1A0, ObjDA_MapUnc_7CB6, 0x500, 0);
    if (t != 0x007C88) {
        tst8(Ctrl_1_Press);
        if (!f_mi()) {
            animate(Ani_objDB);
            return;
        }
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, MapUnc_Tails);
        mv16(a0 + o_art_tile, 0x7A0);
        mv8(a0 + o_anim, 0);
        run_sound();
    }
    run(0x720, 0x18);
    call_routine(S2_Tails_Animate);
    call_routine(S2_LoadTailsDynPLC);
}

void abi_ObjDB(void)
{
    uint32_t t = indexed(ObjDB_Index, A[0] + o_routine);
    switch (t) {
    case 0x007BA2: case 0x007BD2: case 0x007BFA: sonic(t); break;
    case 0x007C22: case 0x007C52: case 0x007C88: tails(t); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_DisplaySprite);
}
