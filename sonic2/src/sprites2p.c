/*
 * sprites2p.c - the sprite tables of the two players' screens (s2disasm: s2.asm
 * BuildSprites_2P, BuildSprites_P2 and their parts, ChkDrawSprite_2P, DrawSprite_2P and its
 * flips, Adjust2PArtPointer and 2; REV01, fixBugs = 0).
 *
 * The second table is built after the H-INT in the middle of the screen: a line wait
 * (contract, section 5). Every register and flag as the original leaves them; its pushes are C
 * locals. Every address, immediate and table checked against the ROM's bytes (nmd-disasm
 * 1694E-16F16).
 */
#include "objops.h"

#define Object_Display_Lists     W(0xAC00)
#define Sprite_Table_P2          W(0xDD00)
#define Sprite_Table             W(0xF800)
#define Camera_X_pos             W(0xEE00)
#define Camera_X_pos_P2          W(0xEE20)
#define Teleport_flag            W(0xF623)
#define Sprite_count             W(0xF62C)
#define Hint_flag                W(0xF644)
#define Level_started_flag       W(0xF711)

/* Per size byte of a piece: its size in the 8x16 cells of interlace, and what a flip takes off */
#define SpriteSizes_2P           0x016DF4u
#define CellOffsets_2P_X         0x016E46u
#define CellOffsets_2P_Y         0x016E56u
#define SpriteSizes_2P_2         0x016EA2u
#define CellOffsets_2P_Y2        0x016EB2u
#define CellOffsets_2P_X2        0x016F06u

enum { o_y_pixel = 0x0A, o_mainspr_mapframe = 0x0B, o_mainspr_width = 0x0E,
       o_mainspr_childsprites = 0x0F, o_sub2_x_pos = 0x10, o_mainspr_height = 0x14 };

/* MOD(widescreen), as in sprites.c: the side in a level (else 0); the object is not in the 320 view */
static int  wide;
static bool in_sides;

/* ---- the pieces: d1 + 1 of them from a1 at d3 (x), d2 (y) -------------------------------- */

static void put_w(uint32_t v) { mv16(A[2], lo_w(v)); A[2] += 2; }
static void put_b(uint32_t v) { mv8(A[2], lo_b(v)); A[2] += 1; }
static uint8_t get_b(void) { uint8_t v = m68k_rd8(A[1]); A[1] += 1; return v; }
static uint16_t get_w(void) { uint16_t v = m68k_rd16(A[1]); A[1] += 2; return v; }
static uint8_t of_size(uint32_t table) { return m68k_rd8(table + idx(M68K.d[4])); }

static void draw_pieces(uint32_t sizes, uint32_t flip_x, uint32_t flip_y)   /* a flip's table, or 0 */
{
    do {
        move_b(D(0), get_b());                          /* y */
        if (flip_y) {
            move_b(D(4), m68k_rd8(A[1]));
            ext_w(D(0));
            neg_w(D(0));
            move_b(D(4), of_size(flip_y));
            sub_w(D(0), M68K.d[4]);
        } else ext_w(D(0));
        add_w(D(0), M68K.d[2]);
        put_w(M68K.d[0]);
        move_b(D(4), get_b());                          /* size, link */
        put_b(of_size(sizes));
        addi_b(D(5), 1);
        put_b(M68K.d[5]);
        A[1] += 2;                                      /* the one-player tile */
        move_w(D(0), get_w());
        add_w(D(0), A[3]);
        if (flip_x || flip_y) eor_w(D(0), (flip_x ? 0x800 : 0) | (flip_y ? 0x1000 : 0));
        put_w(M68K.d[0]);
        move_w(D(0), get_w());                          /* x, never 0 */
        if (flip_x) {
            neg_w(D(0));
            move_b(D(4), of_size(flip_x));
            sub_w(D(0), M68K.d[4]);
        }
        add_w(D(0), M68K.d[3]);
        int far = wide ? (int16_t)lo_w(M68K.d[0]) : 0;
        if (wide) {                                     /* MOD(widescreen): put_x of sprites.c */
            int x = (int16_t)lo_w(M68K.d[0]), px = x - 128, w = ((m68k_rd8(A[1] - 7) >> 2 & 3) + 1) * 8;
            if (x <= 0 || x > 0x1FF) M68K.d[0] = set_w(M68K.d[0], 1);
            if (in_sides && (px + w <= -s2_wide_px || px >= 320 + s2_wide_px)) m68k_wr16(A[2] - 6, 0);
        }
        and_w(D(0), 0x1FF);
        if (f_eq()) add_w(D(0), 1);
        if (s2_wide_far(far)) M68K.d[0] = set_w(M68K.d[0], (uint16_t)far);
        put_w(M68K.d[0]);
    } while (dbra(D(1)));
}

void abi_DrawSprite_2P_Loop(void) { draw_pieces(SpriteSizes_2P, 0, 0); }

void abi_ChkDrawSprite_2P(void)                         /* with no flip */
{
    cmp_b(M68K.d[5], 0x50);
    if (f_cs()) abi_DrawSprite_2P_Loop();
}

void abi_DrawSprite_2P(void)                            /* d4 = the render flags */
{
    movea_w(3, m68k_rd16(A[0] + o_art_tile));
    cmp_b(M68K.d[5], 0x50);
    if (!f_cs()) return;
    if (!btst(M68K.d[4], 0)) {
        if (!btst(M68K.d[4], 1)) abi_DrawSprite_2P_Loop();
        else draw_pieces(SpriteSizes_2P_2, 0, CellOffsets_2P_Y);
    } else {
        if (!btst(M68K.d[4], 1)) draw_pieces(SpriteSizes_2P, CellOffsets_2P_X, 0);
        else draw_pieces(SpriteSizes_2P_2, CellOffsets_2P_X2, CellOffsets_2P_Y2);
    }
}

/* ---- the objects ------------------------------------------------------------------------- */

/* What a player's table has of its own: his camera and where his screen starts */
typedef struct { uint32_t camera; uint16_t top; } screen;
static const screen p1 = { Camera_X_pos, 0x80 }, p2 = { Camera_X_pos_P2, 0x160 };

/* The frame d1's pieces: a1 and d1 (count - 1); false if none */
static bool frame_pieces(void)
{
    add_w(D(1), M68K.d[1]);
    A[1] += idx(m68k_rd16(A[1] + idx(M68K.d[1])));
    move_w(D(1), get_w());
    sub_w(D(1), 1);
    return !f_mi();
}

/* d3 = x on the screen of the camera at cam, within d0 of it */
static bool x_on_screen(uint32_t cam)
{
    move_w(D(3), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(3), m68k_rd16(cam));
    move_w(D(1), M68K.d[3]);
    add_w(D(1), M68K.d[0]);
    if (!wide) {
        if (f_mi()) return false;
    } else {                                            /* MOD(widescreen) */
        int right = (int16_t)lo_w(M68K.d[1]), left = right - 2 * lo_w(M68K.d[0]);
        in_sides = right < 0 || left >= 0x140;
        if (right + wide < 0) return false;
    }
    move_w(D(1), M68K.d[3]);
    sub_w(D(1), M68K.d[0]);
    cmp_w(M68K.d[1], (uint32_t)(0x140 + wide));
    if (!f_lt()) return false;
    add_w(D(3), 0x80);
    return true;
}
/* d2 = y: by the height in the field, or 32 pixels around */
static bool y_on_screen(uint32_t cam, uint32_t height, uint16_t top)
{
    if (btst(M68K.d[4], 4)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0] + height));
        move_w(D(2), m68k_rd16(A[0] + o_y_pos));
        sub_w(D(2), m68k_rd16(cam + 4));
        move_w(D(1), M68K.d[2]);
        add_w(D(1), M68K.d[0]);
        if (f_mi()) return false;
        move_w(D(1), M68K.d[2]);
        sub_w(D(1), M68K.d[0]);
        cmp_w(M68K.d[1], 0xE0);
        if (!f_lt()) return false;
        add_w(D(2), top + 0x80u);
        return true;
    }
    move_w(D(2), m68k_rd16(A[0] + o_y_pos));
    sub_w(D(2), m68k_rd16(cam + 4));
    add_w(D(2), 0x80);
    cmp_w(M68K.d[2], 0x60);
    if (f_cs()) return false;
    cmp_w(M68K.d[2], 0x180);
    if (!f_cs()) return false;
    add_w(D(2), top);
    return true;
}

static void draw_frame(void)                            /* the frame d1 of the mappings a5 */
{
    A[1] = A[5];
    if (!frame_pieces()) return;
    uint16_t d4 = lo_w(M68K.d[4]);
    abi_ChkDrawSprite_2P();
    move_w(D(4), d4);
}

static void multi_draw(const screen *s)                 /* a main sprite and its children */
{
    uint32_t a4 = A[4];
    A[4] = s->camera;
    movea_w(3, m68k_rd16(A[0] + o_art_tile));
    A[5] = m68k_rd32(A[0] + o_mappings);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mainspr_width));
    if (x_on_screen(A[4]) && y_on_screen(A[4], o_mainspr_height, s->top)) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[0] + o_mainspr_mapframe));
        if (!f_eq()) draw_frame();
        ori_m8(A[0] + o_render_flags, 0x80);
        A[6] = A[0] + o_sub2_x_pos;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0] + o_mainspr_childsprites));
        sub_w(D(0), 1);
        if (!f_cs()) {
            do {
                swap_l(D(0));
                move_w(D(3), m68k_rd16(A[6]));
                A[6] += 2;
                sub_w(D(3), m68k_rd16(A[4]));
                add_w(D(3), 0x80);
                move_w(D(2), m68k_rd16(A[6]));
                A[6] += 2;
                sub_w(D(2), m68k_rd16(A[4] + 4));
                add_w(D(2), s->top + 0x80u);
                A[6] += 1;
                moveq(D(1), 0);
                move_b(D(1), m68k_rd8(A[6]));
                A[6] += 1;
                draw_frame();
                swap_l(D(0));
            } while (dbra(D(0)));
        }
    }
    A[4] = a4;
}

static void draw_object(const screen *s)                /* a0's */
{
    if (!tst8(A[0])) return;
    if (s == &p1) andi_m8(A[0] + o_render_flags, 0x7F);
    move_b(D(0), m68k_rd8(A[0] + o_render_flags));
    move_b(D(4), M68K.d[0]);
    if (btst(M68K.d[0], 6)) { multi_draw(s); return; }
    and_w(D(0), 0x0C);
    if (f_eq()) {                                       /* in screen coordinates */
        move_w(D(2), m68k_rd16(A[0] + o_y_pixel));
        move_w(D(3), m68k_rd16(A[0] + o_x_pos));
        add_w(D(2), s->top);
    } else {
        A[1] = s->camera;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0] + o_width_pixels));
        if (!x_on_screen(A[1]) || !y_on_screen(A[1], o_y_radius, s->top)) return;
    }
    int n = lo_b(M68K.d[5]);                            /* MOD(sonic-sprites) */
    if (s2_sonic_sprites_draw(A[0], lo_b(M68K.d[4]), lo_w(M68K.d[3]), lo_w(M68K.d[2]), &A[2], &n, wide, in_sides, true)) {
        M68K.d[5] = (M68K.d[5] & ~0xFFu) | (uint32_t)n;
        ori_m8(A[0] + o_render_flags, 0x80);
        return;
    }
    A[1] = m68k_rd32(A[0] + o_mappings);
    moveq(D(1), 0);
    bool draw = btst(M68K.d[4], 5);                     /* static mappings: one piece */
    if (!draw) {
        move_b(D(1), m68k_rd8(A[0] + o_mapping_frame));
        draw = frame_pieces();
    }
    if (draw) abi_DrawSprite_2P();
    ori_m8(A[0] + o_render_flags, 0x80);
}

static void draw_lists(const screen *s)
{
    A[4] = Object_Display_Lists;
    moveq(D(7), 7);
    do {
        move_w(D(0), m68k_rd16(A[4]));
        if (!f_eq()) {
            uint16_t left = lo_w(M68K.d[0]);            /* the list's bytes, on the stack */
            moveq(D(6), 2);
            do {
                movea_w(0, m68k_rd16(A[4] + idx(M68K.d[6])));
                draw_object(s);
                in_sides = false;
                add_w(D(6), 2);
                ccr_sub(left, 2, 16);
                left -= 2;
            } while (left);
            if (s == &p2) {                             /* the lists are done with */
                if (!tst8(Teleport_flag)) mv16(A[4], 0);
            }
        }
        A[4] += 0x80;
    } while (dbra(D(7)));
    mv8(Sprite_count, lo_b(M68K.d[5]));
    cmp_b(M68K.d[5], 0x50);
}

static bool hint_seen(void *user) { (void)user; return m68k_rd16(Hint_flag) == 0; }

void abi_BuildSprites_2P(void)
{
    wide = s2_wide_side && s2_wide_level() ? s2_wide_side : 0;
    A[2] = Sprite_Table;
    moveq(D(5), 2);
    moveq(D(4), 0);
    static const uint32_t mask[4] = { 0x01D80F01, 0x00000001, 0x01D80F02, 0x00000000 };
    for (int i = 0; i < 4; i++) { mv32(A[2], mask[i]); A[2] += 4; } /* between the screens */
    if (tst8(Level_started_flag)) {
        call_routine(S2_BuildHUD_P1);
        call_routine(S2_BuildRings_P1);
    }
    draw_lists(&p1);
    if (f_cs()) mv32(A[2], 0);
    else mv8(A[2] - 5, 0);                              /* full: the last one's link */

    wait_line_until(hint_seen, NULL);                   /* BuildSprites_P2 */
    ccr_logic(0, 16);
    A[2] = Sprite_Table_P2;
    moveq(D(5), 0);
    moveq(D(4), 0);
    if (tst8(Level_started_flag)) {
        call_routine(S2_BuildHUD_P2);
        call_routine(S2_BuildRings_P2);
    }
    draw_lists(&p2);
    if (!f_eq()) mv32(A[2], 0);
    else mv8(A[2] - 5, 0);
}

/* ---- An object's art tile in two players: half its number -------------------------------- */
static void adjust(uint32_t object)
{
    if (!tst16(Two_player_mode)) return;
    move_w(D(0), m68k_rd16(object + o_art_tile));
    and_w(D(0), 0x7FF);
    lsr_w(D(0), 1);
    andi_m16(object + o_art_tile, 0xF800);
    add_m16(object + o_art_tile, lo_w(M68K.d[0]));
}
void abi_Adjust2PArtPointer(void)  { adjust(A[0]); }
void abi_Adjust2PArtPointer2(void) { adjust(A[1]); }
