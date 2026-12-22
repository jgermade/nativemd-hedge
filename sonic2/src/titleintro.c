/*
 * titleintro.c - Sonic 2's title screen's objects: 0E, its pictures (Sonic, Tails, their
 * hands, the logo's top, the masking sprite, the flashing and the falling star); 0F, the
 * menu; C9, the palette changer; with TitleScreen_SetFinalState, the intro cut short by Start
 * (s2disasm; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 12E18-13684).
 */
#include "objops.h"

#define Obj0E_Index             0x012E26u
#define Obj0E_Sonic_Index       0x012E76u
#define Obj0E_Tails_Index       0x013074u
#define Obj0E_LogoTop_Index     0x0130E2u
#define Obj0E_MaskingSprite_Index 0x013120u
#define Obj0E_FlashingStar_Index 0x013158u
#define Obj0E_SonicHand_Index   0x01320Eu
#define Obj0E_TailsHand_Index   0x01325Au
#define Obj0E_FallingStar_Index 0x0132A2u
#define Obj0E_Sonic_Positions   0x013046u
#define Obj0E_Tails_Positions   0x0130B8u
#define Obj0E_FlashingStar_Positions 0x0131DCu
#define Obj0E_SonicHand_Positions 0x013240u
#define Obj0E_TailsHand_Positions 0x01328Cu
#define CyclingPal_TitleStar    0x01303Au
#define Ani_obj0E               0x013686u
#define Obj0E_MapUnc_136A8      0x0136A8u
#define ObjC9_Index             0x0132FEu
#define PaletteChangerDataIndex 0x01337Cu
#define Pal_133EC               0x0133ECu
#define Pal_1340C               0x01340Cu
#define Pal_1342C               0x01342Cu
#define Obj0F_Index             0x013612u
#define Obj0F_MapUnc_13B70      0x013B70u
#define Ctrl_1_Press            W(0xF605)
#define Ctrl_2_Press            W(0xF607)
#define Normal_palette          W(0xFB00)
#define Target_palette          W(0xFB80)
#define Graphics_Flags          W(0xFFF8)
#define Title_screen_option     W(0xFF86)
#define IntroSonic              W(0xB040)
#define IntroTails              W(0xB080)
#define IntroFlashingStar       W(0xB0C0)
#define TitleScreenPaletteChanger W(0xB100)
#define IntroEmblemTop          W(0xB140)
#define IntroMaskingSprite      W(0xB180)
#define IntroSonicHand          W(0xB1C0)
#define IntroTailsHand          W(0xB200)
#define TitleScreenPaletteChanger2 W(0xB240)
#define TitleScreenMenu         W(0xB400)
#define IntroFallingStar        W(0xB440)

enum { o_y_pixel = 0x0A, o_timer = 0x2A, o_position = 0x2C, o_final = 0x2F, o_music = 0x30,
       o_frames = 0x34 };

/* An object 0E of a kind at a */
static void make(uint32_t a, uint8_t kind)
{
    A[1] = a;
    mv8(A[1] + o_id, 0x0E);
    mv8(A[1] + o_subtype, kind);
}

/* TitleScreen_InitSprite */
static void init_sprite(uint32_t a)
{
    A[1] = a;
    mv32(a + o_mappings, Obj0E_MapUnc_136A8);
    mv16(a + o_art_tile, 0x0150);
    mv8(a + o_priority, 4);
    mv8(a + o_id, 0x0E);
}

static void copy_palette(uint32_t from, uint32_t to)
{
    A[1] = from;
    A[2] = to;
    moveq(D(6), 7);
    do {
        mv32(A[2], m68k_rd32(A[1]));
        A[1] += 4;
        A[2] += 4;
    } while (dbra(D(6)));
}

/* TitleScreen_SetFinalState: with Start, the intro's end at once */
void abi_TitleScreen_SetFinalState(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_final) != 0) return;
    move_b(D(0), m68k_rd8(Ctrl_1_Press));
    or_b(D(0), m68k_rd8(Ctrl_2_Press));
    andi_m8(Ctrl_1_Press, 0x7F);
    andi_m8(Ctrl_2_Press, 0x7F);
    and_b(D(0), 0x80);
    if (f_eq()) return;
    st8(a0 + o_final);
    mv8(a0 + o_routine_secondary, 0x10);
    mv8(a0 + o_mapping_frame, 0x12);
    mv16(a0 + o_x_pos, 0x108);
    mv16(a0 + o_y_pixel, 0x98);
    init_sprite(IntroSonicHand);
    mv8(A[1] + o_routine, 0x0A);
    mv8(A[1] + o_priority, 2);
    mv8(A[1] + o_mapping_frame, 9);
    mv8(A[1] + o_routine_secondary, 4);
    mv16(A[1] + o_x_pos, 0x141);
    mv16(A[1] + o_y_pixel, 0xC1);
    init_sprite(IntroTails);
    mv8(A[1] + o_routine, 4);
    mv8(A[1] + o_mapping_frame, 4);
    mv8(A[1] + o_routine_secondary, 6);
    mv8(A[1] + o_priority, 3);
    mv16(A[1] + o_x_pos, 0xC8);
    mv16(A[1] + o_y_pixel, 0xA0);
    init_sprite(IntroTailsHand);
    mv8(A[1] + o_routine, 0x10);
    mv8(A[1] + o_priority, 2);
    mv8(A[1] + o_mapping_frame, 0x13);
    mv8(A[1] + o_routine_secondary, 4);
    mv16(A[1] + o_x_pos, 0x10D);
    mv16(A[1] + o_y_pixel, 0xD1);
    make(IntroEmblemTop, 6);
    make(IntroMaskingSprite, 0x0E);
    mv8(TitleScreenMenu + o_id, 0x0F);
    A[1] = IntroFlashingStar;
    call_routine(S2_DeleteObject2);
    copy_palette(Pal_1342C, Normal_palette + 0x60);
    copy_palette(Pal_1340C, Normal_palette + 0x40);
    copy_palette(Pal_133EC, Normal_palette);
    if (tst8(a0 + o_music) != 0) return;
    moveq(D(0), -0x67);
    call_routine(S2_PlayMusic);
}

/* Obj0E_Move: every fourth frame, the next of its n / 4 places */
static void move(uint8_t n, uint32_t positions)
{
    moveq(D(2), (int8_t)n);
    A[1] = positions;
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_timer));
    add_w(D(0), 1);
    mv16(a0 + o_timer, lo_w(M68K.d[0]));
    and_w(D(0), 3);
    if (f_eq()) {
        move_w(D(1), m68k_rd16(a0 + o_position));
        add_w(D(1), 4);
        cmp_w(M68K.d[1], M68K.d[2]);
        if (!f_cs()) {
            addi_m8(a0 + o_routine_secondary, 2);
        } else {
            mv16(a0 + o_position, lo_w(M68K.d[1]));
            M68K.d[0] = m68k_rd32(A[1] - 4 + idx(M68K.d[1]));
            mv16(a0 + o_y_pixel, lo_w(M68K.d[0]));
            swap_l(D(0));
            mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        }
    }
    jump_routine(S2_DisplaySprite);
}

static void animated(void)
{
    animate(Ani_obj0E);
    jump_routine(S2_DisplaySprite);
}

static void falling_star_after(uint16_t n)
{
    cmp_m16(A[0] + o_frames, n);
    if (f_eq()) {
        make(IntroFallingStar, 0x0C);
        addi_m8(A[0] + o_routine_secondary, 2);
        A[1] = IntroMaskingSprite;
        call_routine(S2_DeleteObject2);
    }
}

static void sonic(void)
{
    uint32_t a0 = A[0];
    add_m16(a0 + o_frames, 1);
    cmp_m16(a0 + o_frames, 0x120);
    if (f_cs()) abi_TitleScreen_SetFinalState();
    uint32_t t = indexed(Obj0E_Sonic_Index, a0 + o_routine_secondary);
    switch (t) {
    case 0x012E8A:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 5);
        mv16(a0 + o_x_pos, 0x110);
        mv16(a0 + o_y_pixel, 0xE0);
        make(IntroFlashingStar, 8);
        make(IntroEmblemTop, 6);
        moveq(D(0), -0x59);
        jump_routine(S2_PlaySound);
        return;
    case 0x012EC2:
        cmp_m16(a0 + o_frames, 0x38);
        if (f_cs()) return;
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = TitleScreenPaletteChanger;
        mv8(A[1] + o_id, 0xC9);
        mv8(A[1] + o_subtype, 0);
        st8(a0 + o_music);
        moveq(D(0), -0x67);
        jump_routine(S2_PlayMusic);
        return;
    case 0x012EE8:
        cmp_m16(a0 + o_frames, 0x80);
        if (f_cs()) return;
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = Pal_133EC;
        A[2] = Normal_palette;
        moveq(D(6), 0x0F);
        do {
            mv16(A[2], m68k_rd16(A[1]));
            A[1] += 2;
            A[2] += 2;
        } while (dbra(D(6)));
        make(IntroMaskingSprite, 0x0E);
        return;
    case 0x012F18: move(0x24, Obj0E_Sonic_Positions); return;
    case 0x012F52: animated(); return;
    case 0x012F60:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 0x12);
        make(IntroSonicHand, 0x0A);
        break;
    case 0x012F7C:
        cmp_m16(a0 + o_frames, 0xC0);
        if (!f_cs()) {
            addi_m8(a0 + o_routine_secondary, 2);
            make(IntroTails, 4);
        }
        break;
    case 0x012F9A:
        cmp_m16(a0 + o_frames, 0x120);
        if (!f_cs()) {
            addi_m8(a0 + o_routine_secondary, 2);
            clr16(a0 + o_position);
            st8(a0 + o_final);
            A[1] = Normal_palette + 0x40;
            move_w(D(0), 0x0EEE);
            moveq(D(6), 0x0F);
            do {
                mv16(A[1], lo_w(M68K.d[0]));
                A[1] += 2;
            } while (dbra(D(6)));
            A[1] = TitleScreenPaletteChanger2;
            mv8(A[1] + o_id, 0xC9);
            mv8(A[1] + o_subtype, 2);
            mv8(TitleScreenMenu + o_id, 0x0F);
        }
        break;
    case 0x012FD6:
        falling_star_after(btst(m68k_rd8(Graphics_Flags), 6) ? 0x190 : 0x1D0);
        break;
    case 0x013014:
        move_b(D(0), m68k_rd8(Vint_runcount_low));
        and_b(D(0), 7);
        if (f_eq()) {
            move_w(D(0), m68k_rd16(a0 + o_position));
            add_w(D(0), 2);
            cmp_w(M68K.d[0], 0x0C);
            if (!f_cs()) moveq(D(0), 0);
            mv16(a0 + o_position, lo_w(M68K.d[0]));
            mv16(Normal_palette + 0x4A, m68k_rd16(CyclingPal_TitleStar + idx(M68K.d[0])));
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void tails(void)
{
    uint32_t t = indexed(Obj0E_Tails_Index, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x01307E:
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_x_pos, 0xD8);
        mv16(a0 + o_y_pixel, 0xD8);
        mv8(a0 + o_anim, 1);
        return;
    case 0x013096: move(0x20, Obj0E_Tails_Positions); return;
    case 0x012F52: animated(); return;
    case 0x0130A2:
        addi_m8(a0 + o_routine_secondary, 2);
        make(IntroTailsHand, 0x10);
        break;
    case 0x0130B4: break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void logo_top(void)
{
    uint32_t t = indexed(Obj0E_LogoTop_Index, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0130E6:
        mv8(a0 + o_mapping_frame, 0x0B);
        tst8(Graphics_Flags);
        if (!f_mi()) mv8(a0 + o_mapping_frame, 0x0A);
        mv8(a0 + o_priority, 2);
        mv16(a0 + o_x_pos, 0x120);
        mv16(a0 + o_y_pixel, 0xE8);
        addi_m8(a0 + o_routine_secondary, 2);
        break;
    case 0x01310E: break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void masking_sprite(void)
{
    uint32_t t = indexed(Obj0E_MaskingSprite_Index, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x013124:
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_art_tile, 0);
        mv8(a0 + o_mapping_frame, 0x11);
        mv8(a0 + o_priority, 2);
        mv16(a0 + o_x_pos, 0x100);
        mv16(a0 + o_y_pixel, 0xF0);
        break;
    case 0x013146: break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void flashing_star(void)
{
    uint32_t t = indexed(Obj0E_FlashingStar_Index, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x013160: {
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 0x0C);
        uint16_t tile = m68k_rd16(a0 + o_art_tile) | 0x8000;
        mv16(a0 + o_art_tile, tile);
        mv8(a0 + o_anim, 2);
        mv8(a0 + o_priority, 1);
        mv16(a0 + o_x_pos, 0x100);
        mv16(a0 + o_y_pixel, 0xA8);
        mv16(a0 + o_timer, 4);
        break;
    }
    case 0x012F52: animated(); break;
    case 0x013190:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) addi_m8(a0 + o_routine_secondary, 2);
        break;
    case 0x01319E:
        mv8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim_frame, 0);
        mv8(a0 + o_anim_frame_duration, 0);
        mv16(a0 + o_timer, 6);
        move_w(D(0), m68k_rd16(a0 + o_position));
        add_w(D(0), 4);
        cmp_w(M68K.d[0], 0x28);
        if (!f_cs()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        mv16(a0 + o_position, lo_w(M68K.d[0]));
        M68K.d[0] = m68k_rd32(Obj0E_FlashingStar_Positions - 4 + idx(M68K.d[0]));
        mv16(a0 + o_y_pixel, lo_w(M68K.d[0]));
        swap_l(D(0));
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        moveq(D(0), -0x59);
        jump_routine(S2_PlaySound);
        break;
    default: jump_routine(t); break;
    }
}

static void hand(uint32_t index, uint8_t frame, uint16_t x, uint16_t y, uint8_t n, uint32_t positions)
{
    uint32_t t = indexed(index, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x013214: case 0x013260:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, frame);
        mv8(a0 + o_priority, 3);
        mv16(a0 + o_x_pos, x);
        mv16(a0 + o_y_pixel, y);
        /* fall through */
    case 0x013230: case 0x01327C: jump_routine(S2_DisplaySprite); break;
    case 0x013234: case 0x013280: move(n, positions); break;
    default: jump_routine(t); break;
    }
}

static void falling_star(void)
{
    uint32_t t = indexed(Obj0E_FallingStar_Index, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0132A6:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 0x0C);
        mv8(a0 + o_priority, 5);
        mv16(a0 + o_x_pos, 0x170);
        mv16(a0 + o_y_pixel, 0x80);
        mv8(a0 + o_anim, 3);
        mv16(a0 + o_timer, 0x8C);
        jump_routine(S2_DisplaySprite);
        break;
    case 0x0132D2:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        sub_m16(a0 + o_x_pos, 2);
        add_m16(a0 + o_y_pixel, 1);
        animated();
        break;
    default: jump_routine(t); break;
    }
}

void abi_Obj0E(void)
{
    uint32_t t = indexed(Obj0E_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    while (t == 0x012E38) {                         /* Init: then its kind's */
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj0E_MapUnc_136A8);
        mv16(a0 + o_art_tile, 0x0150);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_routine, m68k_rd8(a0 + o_subtype));
        t = indexed(Obj0E_Index, a0 + o_routine);
    }
    switch (t) {
    case 0x012E58: sonic(); break;
    case 0x013066: tails(); break;
    case 0x0130D4: logo_top(); break;
    case 0x01314A: flashing_star(); break;
    case 0x013200:
        hand(Obj0E_SonicHand_Index, 9, 0x145, 0xBF, 0x10, Obj0E_SonicHand_Positions);
        break;
    case 0x013294: falling_star(); break;
    case 0x013112: masking_sprite(); break;
    case 0x01324C:
        hand(Obj0E_TailsHand_Index, 0x13, 0x10F, 0xD5, 0x0C, Obj0E_TailsHand_Positions);
        break;
    default: jump_routine(t); break;
    }
}

void abi_ObjC9(void)
{
    uint32_t t = indexed(ObjC9_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x013302:
        addi_m8(a0 + o_routine, 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        A[1] = PaletteChangerDataIndex;
        A[1] += (uint32_t)(int16_t)m68k_rd16(A[1] + idx(M68K.d[0]));
        mv32(a0 + 0x3A, m68k_rd32(A[1]));
        A[2] = m68k_rd32(A[1] + 4);
        move_b(D(0), m68k_rd8(A[1] + 8));
        mv16(a0 + 0x34, lo_w(M68K.d[0]));
        A[3] = Target_palette;
        A[3] += idx(M68K.d[0]);
        move_b(D(0), m68k_rd8(A[1] + 9));
        mv16(a0 + 0x36, lo_w(M68K.d[0]));
        do {
            mv16(A[3], next_word());
            A[3] += 2;
        } while (dbra(D(0)));
        move_b(D(0), m68k_rd8(A[1] + 10));
        mv8(a0 + 0x30, lo_b(M68K.d[0]));
        mv8(a0 + 0x31, lo_b(M68K.d[0]));
        mv8(a0 + 0x32, m68k_rd8(A[1] + 11));
        A[1] += 12;
        break;
    case 0x013344:
        subi_m8(a0 + 0x30, 1);
        if (!f_mi()) break;
        mv8(a0 + 0x30, m68k_rd8(a0 + 0x31));
        subi_m8(a0 + 0x32, 1);
        if (f_mi()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        A[2] = m68k_rd32(a0 + 0x3A);
        A[3] = a0;
        move_w(D(0), m68k_rd16(a0 + 0x36));
        move_w(D(1), m68k_rd16(a0 + 0x34));
        A[0] = Normal_palette;
        A[0] += idx(M68K.d[1]);
        A[1] = Target_palette;
        A[1] += idx(M68K.d[1]);
        do call_routine(A[2] & 0xFFFFFFu);
        while (dbra(D(0)));
        A[0] = A[3];
        break;
    default: jump_routine(t); break;
    }
}

/* loc_1344C: the color at a0 a step down toward the one at a1 */
void abi_loc_1344C(void)
{
    move_b(D(2), m68k_rd8(A[1]));
    A[1] += 1;
    and_b(D(2), 0x0E);
    move_b(D(3), m68k_rd8(A[0]));
    cmp_b(M68K.d[3], M68K.d[2]);
    if (f_hi()) {
        sub_b(D(3), 2);
        mv8(A[0], lo_b(M68K.d[3]));
    }
    A[0] += 1;
    move_b(D(2), m68k_rd8(A[1]));
    A[1] += 1;
    move_b(D(3), M68K.d[2]);
    and_b(D(2), 0xE0);
    and_b(D(3), 0x0E);
    move_b(D(4), m68k_rd8(A[0]));
    move_b(D(5), M68K.d[4]);
    and_b(D(4), 0xE0);
    and_b(D(5), 0x0E);
    cmp_b(M68K.d[4], M68K.d[2]);
    if (f_hi()) sub_b(D(4), 0x20);
    cmp_b(M68K.d[5], M68K.d[3]);
    if (f_hi()) sub_b(D(5), 2);
    or_b(D(5), M68K.d[4]);
    mv8(A[0], lo_b(M68K.d[5]));
    A[0] += 1;
}

/* loc_1348A: the color at a0 a step up toward white */
void abi_loc_1348A(void)
{
    moveq(D(2), 0x0E);
    move_b(D(3), m68k_rd8(A[0]));
    and_b(D(3), lo_b(M68K.d[2]));
    cmp_b(M68K.d[3], M68K.d[2]);
    if (f_cs()) {
        add_b(D(3), 2);
        mv8(A[0], lo_b(M68K.d[3]));
    }
    A[0] += 1;
    move_b(D(3), m68k_rd8(A[0]));
    move_b(D(4), M68K.d[3]);
    and_b(D(3), 0xE0);
    and_b(D(4), 0x0E);
    cmp_b(M68K.d[3], 0xE0);
    if (f_cs()) add_b(D(3), 0x20);
    cmp_b(M68K.d[4], M68K.d[2]);
    if (f_cs()) add_b(D(4), 2);
    or_b(D(4), M68K.d[3]);
    mv8(A[0], lo_b(M68K.d[4]));
    A[0] += 1;
}

static void menu(void)
{
    uint32_t a0 = A[0];
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(Title_screen_option));
    move_b(D(0), m68k_rd8(Ctrl_1_Press));
    or_b(D(0), m68k_rd8(Ctrl_2_Press));
    if (btst(M68K.d[0], 0)) {
        sub_b(D(2), 1);
        if (f_cs()) move_b(D(2), 2);
    }
    if (btst(M68K.d[0], 1)) {
        add_b(D(2), 1);
        cmp_b(M68K.d[2], 3);
        if (!f_cs()) moveq(D(2), 0);
    }
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[2]));
    mv8(Title_screen_option, lo_b(M68K.d[2]));
    and_b(D(0), 3);
    if (!f_eq()) {
        moveq(D(0), -0x33);
        call_routine(S2_PlaySound);
    }
}

void abi_Obj0F(void)
{
    uint32_t t = indexed(Obj0F_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x013616:
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_x_pos, 0x128);
        mv16(a0 + o_y_pixel, 0x14C);
        mv32(a0 + o_mappings, Obj0F_MapUnc_13B70);
        mv16(a0 + o_art_tile, 0);
        call_routine(Adjust2PArtPointer);
        andi_m8(Title_screen_option, 1);
        mv8(a0 + o_mapping_frame, m68k_rd8(Title_screen_option));
        menu();
        break;
    case 0x013644: menu(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_DisplaySprite);
}
