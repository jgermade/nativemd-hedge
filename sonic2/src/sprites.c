/*
 * sprites.c - the sprite table (s2disasm: s2.asm BuildSprites, BuildSprites_MultiDraw,
 * ChkDrawSprite, DrawSprite and its flips; REV01, fixBugs = 0).
 *
 * One player only: with Two_player_mode set BuildSprites branches to BuildSprites_2P
 * (sprites2p.c). The stack pushes (a4, d4) are kept in C locals: the contract leaves
 * the stack range out. Every address, immediate and PC-relative table checked against the
 * ROM's bytes (nmd-disasm 16604-1694E).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a

#define S2_JmpTo_BuildHUD        0x016F74u
#define CellOffsets_XFlip        0x016894u
#define CellOffsets_YFlip        0x0168A4u
#define CellOffsets_YFlip2       0x0168ECu
#define CellOffsets_XFlip2       0x01693Eu
#define Sprite_Table             0xFFFFF800u
#define Sprite_count             0xFFFFF62Cu
#define Level_started_flag       0xFFFFF711u
#define Object_Display_Lists     0xFFFFAC00u
#define Camera_Positions         0xFFFFEE00u
#define Camera_X_pos_copy        0xFFFFEEF0u
enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08, o_y_pixel = 0x0A,
       o_y_pos = 0x0C, o_mainspr_width = 0x0E, o_mainspr_childsprites = 0x0F, o_sub2_x_pos = 0x10,
       o_mainspr_height = 0x14, o_y_radius = 0x16, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_mainspr_mapframe = 0x0B };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }   /* blt; bge = !lt */
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void put_b(uint32_t v) { m68k_wr8(A[2], (uint8_t)v); A[2] += 1; ccr_logic(v & 0xFF, 8); }      /* move.b x,(a2)+ */
static void put_w(uint32_t v) { m68k_wr16(A[2], (uint16_t)v); A[2] += 2; ccr_logic(v & 0xFFFF, 16); } /* move.w x,(a2)+ */
static uint8_t  get_b(void) { uint8_t v = m68k_rd8(A[1]); A[1] += 1; return v; }                      /* (a1)+ */
static uint16_t get_w(void) { uint16_t v = m68k_rd16(A[1]); A[1] += 2; return v; }
static void andi_m8(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) & m); m68k_wr8(a, v); ccr_logic(v, 8); }
static void ori_b_m(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) | m); m68k_wr8(a, v); ccr_logic(v, 8); }
static uint8_t cell_offset(uint32_t table) { return m68k_rd8(table + sext_w(lo_w(M68K.d[4]))); }   /* (pc,d4.w) */

/* The x position's last steps, shared by every flip: andi.w #$1FF,d0, never 0 (that masks). */
static int wide;                                        /* MOD(widescreen): the side, in a level (else 0) */
static bool in_sides;                                   /* the object is not in the 320 view */
static bool wraps;                                      /* Chemical Plant's pylon (Obj7C), below */
static void put_x(void)
{
    int far = wide ? (int16_t)lo_w(M68K.d[0]) : 0;
    /* A piece the 9 bits would bring round to the other side, which the wide picture reaches.
     * The pylon goes round once on purpose (its x: 0 to -$228): out only when past that. */
    if (wide) {
        int x = (int16_t)lo_w(M68K.d[0]);
        if (wraps ? x <= -0x200 : x <= 0 || x > 0x1FF) M68K.d[0] = set_w(M68K.d[0], 1);
        /* An object the game would have culled: its pieces outside the wide picture too go off
         * the lines (Y), or they would take from the line's 320 dots. */
        int px = x - 128, w = ((m68k_rd8(A[2] - 4) >> 2 & 3) + 1) * 8;
        if (in_sides && (px + w <= -s2_wide_px || px >= 320 + s2_wide_px)) m68k_wr16(A[2] - 6, 0);
    }
    and_w(D(0), 0x1FF);
    if (flag(M68K_SR_Z)) add_w(D(0), 1);
    if (s2_wide_far(far)) M68K.d[0] = set_w(M68K.d[0], (uint16_t)far);
    put_w(M68K.d[0]);
}

/* DrawSprite_Cont: d1 + 1 pieces from a1 at d3 (x) / d2 (y), a3 the art tile, d4 the
 * render flags (bit 0 x flip, bit 1 y flip), d5 the sprite count, a2 the table. */
static void draw_sprite_cont(void)
{
    if (btst(M68K.d[4], 0)) {
        if (btst(M68K.d[4], 1)) {                       /* DrawSprite_FlipXY */
            do {
                move_b(D(0), get_b());
                move_b(D(4), m68k_rd8(A[1]));
                ext_w(D(0)); neg_w(D(0));
                move_b(D(4), cell_offset(CellOffsets_YFlip2));
                sub_w(D(0), M68K.d[4]); add_w(D(0), M68K.d[2]);
                put_w(M68K.d[0]);
                move_b(D(4), get_b());
                put_b(M68K.d[4]);
                add_b(D(5), 1); put_b(M68K.d[5]);
                move_w(D(0), get_w()); add_w(D(0), A[3]); eor_w(D(0), 0x1800);
                put_w(M68K.d[0]);
                A[1] += 2;
                move_w(D(0), get_w()); neg_w(D(0));
                move_b(D(4), cell_offset(CellOffsets_XFlip2));
                sub_w(D(0), M68K.d[4]); add_w(D(0), M68K.d[3]);
                put_x();
            } while (dbf(1));
            return;
        }
        do {                                            /* DrawSprite_FlipX */
            move_b(D(0), get_b()); ext_w(D(0)); add_w(D(0), M68K.d[2]);
            put_w(M68K.d[0]);
            move_b(D(4), get_b());
            put_b(M68K.d[4]);
            add_b(D(5), 1); put_b(M68K.d[5]);
            move_w(D(0), get_w()); add_w(D(0), A[3]); eor_w(D(0), 0x0800);
            put_w(M68K.d[0]);
            A[1] += 2;
            move_w(D(0), get_w()); neg_w(D(0));
            move_b(D(4), cell_offset(CellOffsets_XFlip));
            sub_w(D(0), M68K.d[4]); add_w(D(0), M68K.d[3]);
            put_x();
        } while (dbf(1));
        return;
    }
    if (btst(M68K.d[4], 1)) {                           /* DrawSprite_FlipY */
        do {
            move_b(D(0), get_b());
            move_b(D(4), m68k_rd8(A[1]));
            ext_w(D(0)); neg_w(D(0));
            move_b(D(4), cell_offset(CellOffsets_YFlip));
            sub_w(D(0), M68K.d[4]); add_w(D(0), M68K.d[2]);
            put_w(M68K.d[0]);
            uint8_t size = get_b(); put_b(size);        /* move.b (a1)+,(a2)+ */
            add_b(D(5), 1); put_b(M68K.d[5]);
            move_w(D(0), get_w()); add_w(D(0), A[3]); eor_w(D(0), 0x1000);
            put_w(M68K.d[0]);
            A[1] += 2;
            move_w(D(0), get_w()); add_w(D(0), M68K.d[3]);
            put_x();
        } while (dbf(1));
        return;
    }
    abi_DrawSprite_Loop();
}

/* DrawSprite_Loop: no flip (also BuildHUD's entry). */
void abi_DrawSprite_Loop(void)
{
    do {
        move_b(D(0), get_b()); ext_w(D(0)); add_w(D(0), M68K.d[2]);
        put_w(M68K.d[0]);
        uint8_t size = get_b(); put_b(size);
        add_b(D(5), 1); put_b(M68K.d[5]);
        move_w(D(0), get_w()); add_w(D(0), A[3]);
        put_w(M68K.d[0]);
        A[1] += 2;                                      /* the two-player tile */
        move_w(D(0), get_w()); add_w(D(0), M68K.d[3]);
        put_x();
    } while (dbf(1));
}

/* ChkDrawSprite: no art tile load; the table full ($50 sprites): nothing. */
void abi_ChkDrawSprite(void)
{
    cmp_b(M68K.d[5], 0x50);
    if (!flag(M68K_SR_C)) return;
    draw_sprite_cont();
}

void abi_DrawSprite(void)
{
    A[3] = sext_w(m68k_rd16(A[0] + o_art_tile));        /* movea.w art_tile(a0),a3 */
    cmp_b(M68K.d[5], 0x50);
    if (!flag(M68K_SR_C)) return;
    draw_sprite_cont();
}

/* d1 = the mapping frame's piece count - 1 from a1 (mappings) and the frame byte, a1 to its
 * pieces. False: no pieces (subq.w #1,d1 went negative). */
static bool frame_pieces(uint8_t frame)
{
    moveq(D(1), 0);
    move_b(D(1), frame);
    add_w(D(1), M68K.d[1]);
    A[1] += sext_w(m68k_rd16(A[1] + sext_w(lo_w(M68K.d[1]))));   /* adda.w (a1,d1.w),a1 */
    move_w(D(1), get_w());
    sub_w(D(1), 1);
    return !flag(M68K_SR_N);
}

/* BuildSprites_MultiDraw: the main sprite and its child sprites (sub2_x_pos...) */
static bool out_left(void)                              /* bmi; MOD(widescreen): of the wide view */
{
    if (!wide) return flag(M68K_SR_N);
    int right = (int16_t)lo_w(M68K.d[1]), left = right - 2 * lo_w(M68K.d[0]);
    in_sides = right < 0 || left >= 0x140;
    return right + wide < 0;
}

/*
 * MOD(widescreen): the water's surface (Obj04) is two objects of $C0 pixels that cover the 320
 * view: one more of the same on each side. Only its pieces that are wholly in the picture's
 * sides: any other would count for the line's 320 dots, which the surface already fills.
 */
static void water_sides(uint16_t x, uint16_t y)
{
    uint32_t a0 = A[0], pieces = m68k_rd32(a0 + o_mappings);
    int left = (int16_t)x - 128 + ((a0 & 0xFFFF) == 0xB380 ? -0xC0 : 0xC0);
    pieces += m68k_rd16(pieces + m68k_rd8(a0 + o_mapping_frame) * 2u);
    unsigned n = m68k_rd16(pieces);
    pieces += 2;
    for (; n--; pieces += 8) {                          /* y, size, tile, the two-player one, x */
        uint8_t size = m68k_rd8(pieces + 1);
        int px = left + (int16_t)m68k_rd16(pieces + 6), w = ((size >> 2 & 3) + 1) * 8;
        if (!(px + w > -s2_wide_px && px + w <= 0) && !(px >= 320 && px < 320 + s2_wide_px)) continue;
        if (lo_b(M68K.d[5]) >= 0x50) return;
        put_w((uint32_t)(y + (int8_t)m68k_rd8(pieces)));
        put_b(size);
        add_b(D(5), 1); put_b(M68K.d[5]);
        put_w(m68k_rd16(pieces + 2) + (uint32_t)m68k_rd16(a0 + o_art_tile));
        put_w((uint32_t)(px + 128));
    }
}

static void multi_draw(void)
{
    uint32_t saved_a4 = A[4];                           /* move.l a4,-(sp) */
    A[4] = Camera_Positions;
    A[3] = sext_w(m68k_rd16(A[0] + o_art_tile));
    A[5] = m68k_rd32(A[0] + o_mappings);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mainspr_width));
    move_w(D(3), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(3), m68k_rd16(A[4]));
    move_w(D(1), M68K.d[3]); add_w(D(1), M68K.d[0]);
    if (out_left()) goto done;
    move_w(D(1), M68K.d[3]); sub_w(D(1), M68K.d[0]);
    cmp_w(M68K.d[1], (uint32_t)(0x140 + wide));
    if (!lt()) goto done;
    add_w(D(3), 0x80);
    if (btst(M68K.d[4], 4)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0] + o_mainspr_height));
        move_w(D(2), m68k_rd16(A[0] + o_y_pos));
        sub_w(D(2), m68k_rd16(A[4] + 4));
        move_w(D(1), M68K.d[2]); add_w(D(1), M68K.d[0]);
        if (flag(M68K_SR_N)) goto done;
        move_w(D(1), M68K.d[2]); sub_w(D(1), M68K.d[0]);
        cmp_w(M68K.d[1], 0xE0);
        if (!lt()) goto done;
        add_w(D(2), 0x80);
    } else {
        move_w(D(2), m68k_rd16(A[0] + o_y_pos));
        sub_w(D(2), m68k_rd16(A[4] + 4));
        add_w(D(2), 0x80);
        and_w(D(2), 0x7FF);
        cmp_w(M68K.d[2], 0x60);
        if (flag(M68K_SR_C)) goto done;
        cmp_w(M68K.d[2], 0x180);
        if (!flag(M68K_SR_C)) goto done;
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_mainspr_mapframe));
    if (!flag(M68K_SR_Z)) {
        add_w(D(1), M68K.d[1]);
        A[1] = A[5];
        A[1] += sext_w(m68k_rd16(A[1] + sext_w(lo_w(M68K.d[1]))));
        move_w(D(1), get_w());
        sub_w(D(1), 1);
        if (!flag(M68K_SR_N)) {
            uint16_t d4 = lo_w(M68K.d[4]);
            abi_ChkDrawSprite();
            move_w(D(4), d4);                           /* move.w (sp)+,d4 */
        }
    }
    ori_b_m(A[0] + o_render_flags, 0x80);
    A[6] = A[0] + o_sub2_x_pos;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mainspr_childsprites));
    sub_w(D(0), 1);
    if (flag(M68K_SR_C)) goto done;
    do {
        swap_l(D(0));
        move_w(D(3), m68k_rd16(A[6])); A[6] += 2;
        sub_w(D(3), m68k_rd16(A[4]));
        add_w(D(3), 0x80);
        move_w(D(2), m68k_rd16(A[6])); A[6] += 2;
        sub_w(D(2), m68k_rd16(A[4] + 4));
        add_w(D(2), 0x80);
        and_w(D(2), 0x7FF);
        A[6] += 1;                                      /* addq.w #1,a6 */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[6])); A[6] += 1;
        add_w(D(1), M68K.d[1]);
        A[1] = A[5];
        A[1] += sext_w(m68k_rd16(A[1] + sext_w(lo_w(M68K.d[1]))));
        move_w(D(1), get_w());
        sub_w(D(1), 1);
        if (!flag(M68K_SR_N)) {
            uint16_t d4 = lo_w(M68K.d[4]);
            abi_ChkDrawSprite();
            move_w(D(4), d4);
        }
        swap_l(D(0));
    } while (dbf(0));
done:
    in_sides = false;
    A[4] = saved_a4;                                    /* movea.l (sp)+,a4 */
}

void abi_BuildSprites(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    s2_player_drawn(0, 0, 0, 0);
    if (two) { jump_routine(S2_BuildSprites_2P); return; }
    wide = s2_wide_side && s2_wide_level() ? s2_wide_side : 0;
    A[2] = Sprite_Table;
    moveq(D(5), 0);
    moveq(D(4), 0);
    uint8_t started = m68k_rd8(Level_started_flag);
    ccr_logic(started, 8);
    if (started) {
        call_routine(S2_JmpTo_BuildHUD);
        call_routine(S2_BuildRings);
    }
    A[4] = Object_Display_Lists;
    moveq(D(7), 7);
    do {                                                /* BuildSprites_LevelLoop */
        uint16_t n = m68k_rd16(A[4]);
        ccr_logic(n, 16);
        if (!n) continue;
        moveq(D(6), 2);
        do {                                            /* BuildSprites_ObjLoop */
            A[0] = sext_w(m68k_rd16(A[4] + sext_w(lo_w(M68K.d[6]))));
            uint8_t id = m68k_rd8(A[0]);
            ccr_logic(id, 8);
            if (!id) goto next_obj;
            andi_m8(A[0] + o_render_flags, 0x7F);
            move_b(D(0), m68k_rd8(A[0] + o_render_flags));
            move_b(D(4), M68K.d[0]);
            if (btst(M68K.d[0], 6)) { multi_draw(); goto next_obj; }
            and_w(D(0), 0x0C);
            if (flag(M68K_SR_Z)) {                      /* BuildSprites_ScreenSpaceObj */
                move_w(D(2), m68k_rd16(A[0] + o_y_pixel));
                move_w(D(3), m68k_rd16(A[0] + o_x_pos));
            } else {
                A[1] = Camera_X_pos_copy;
                moveq(D(0), 0);
                move_b(D(0), m68k_rd8(A[0] + o_width_pixels));
                move_w(D(3), m68k_rd16(A[0] + o_x_pos));
                sub_w(D(3), m68k_rd16(A[1]));
                move_w(D(1), M68K.d[3]); add_w(D(1), M68K.d[0]);
                if (out_left()) goto next_obj;
                move_w(D(1), M68K.d[3]); sub_w(D(1), M68K.d[0]);
                cmp_w(M68K.d[1], (uint32_t)(0x140 + wide));
                if (!lt()) goto next_obj;
                add_w(D(3), 0x80);
                if (btst(M68K.d[4], 4)) {
                    moveq(D(0), 0);
                    move_b(D(0), m68k_rd8(A[0] + o_y_radius));
                    move_w(D(2), m68k_rd16(A[0] + o_y_pos));
                    sub_w(D(2), m68k_rd16(A[1] + 4));
                    move_w(D(1), M68K.d[2]); add_w(D(1), M68K.d[0]);
                    if (flag(M68K_SR_N)) goto next_obj;
                    move_w(D(1), M68K.d[2]); sub_w(D(1), M68K.d[0]);
                    cmp_w(M68K.d[1], 0xE0);
                    if (!lt()) goto next_obj;
                    add_w(D(2), 0x80);
                } else {                                /* BuildSprites_ApproxYCheck */
                    move_w(D(2), m68k_rd16(A[0] + o_y_pos));
                    sub_w(D(2), m68k_rd16(A[1] + 4));
                    add_w(D(2), 0x80);
                    and_w(D(2), 0x7FF);
                    cmp_w(M68K.d[2], 0x60);
                    if (flag(M68K_SR_C)) goto next_obj;
                    cmp_w(M68K.d[2], 0x180);
                    if (!flag(M68K_SR_C)) goto next_obj;
                }
            }
            A[1] = m68k_rd32(A[0] + o_mappings);        /* BuildSprites_DrawSprite */
            moveq(D(1), 0);
            uint16_t x = lo_w(M68K.d[3]), y = lo_w(M68K.d[2]);
            wraps = id == 0x7C;
            int before = lo_b(M68K.d[5]), n;
            if (s2_see_shield && id == 0x38) {          /* MOD(shield): both its parts, no blink */
                n = s2_shield_sprites(A[0], x, y, &A[2], lo_b(M68K.d[5]));
                M68K.d[5] = (M68K.d[5] & ~0xFFu) | (uint32_t)n;
            } else if (n = before, s2_sonic_sprites_draw(A[0], lo_b(M68K.d[4]), x, y, &A[2], &n, wide, in_sides, false)) {
                M68K.d[5] = (M68K.d[5] & ~0xFFu) | (uint32_t)n;     /* MOD(sonic-sprites) */
            } else if (btst(M68K.d[4], 5) || frame_pieces(m68k_rd8(A[0] + o_mapping_frame)))
                abi_DrawSprite();
            wraps = in_sides = false;
            if (id == 0x38 || (A[0] & 0xFFFF) == 0xB000) s2_player_drawn(before, lo_b(M68K.d[5]) - before, x, y);
            if (wide && id == 0x04) water_sides(x, y);
            ori_b_m(A[0] + o_render_flags, 0x80);
        next_obj:
            in_sides = false;
            add_w(D(6), 2);
            sub_m16(A[4], 2);
        } while (!flag(M68K_SR_Z));
    } while ((A[4] += 0x80), dbf(7));                   /* BuildSprites_NextLevel */
    m68k_wr8(Sprite_count, lo_b(M68K.d[5]));
    ccr_logic(lo_b(M68K.d[5]), 8);
    cmp_b(M68K.d[5], 0x50);
    if (flag(M68K_SR_Z)) {
        m68k_wr8(A[2] - 5, 0);                          /* the last sprite's link */
        ccr_logic(0, 8);
    } else {
        m68k_wr32(A[2], 0);
        ccr_logic(0, 32);
    }
}
