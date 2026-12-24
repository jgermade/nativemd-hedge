/*
 * sprites.c - BuildSprites: the object display queues to the sprite table buffer
 * (s1disasm: _inc/BuildSprites.asm). The piece writers work on the original's registers
 * (d0-d5, a1-a3): the Special Stage calls BuildSpr_Normal directly with them (its own
 * entry and suite). Bus accesses as
 * the original, one for one; flags as it leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obID = 0, obRender = 1, obGfx = 2, obMap = 4, obX = 8, obScreenY = 0xA, obY = 0xC,
       obHeight = 0x16, obActWid = 0x19, obFrame = 0x1A };
enum { SPRITES_MAX = 80, LAYERS = 8, LAYER_SIZE = 0x80 };

static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }

/* MOD(sonic-sprites): a frame's pieces from the mod's data (alt_pieces, a1 counting from
 * alt_base) instead of the mappings on the bus. */
static const uint8_t *alt_pieces;
static uint32_t alt_base;
static uint8_t piece_rd(uint32_t a) { return alt_pieces ? alt_pieces[a - alt_base] : m68k_rd8(a); }

/* MOD(widescreen): the pieces are of an object at camera coordinates (or the special stage's
 * blocks), not kept to the 320 view: the wide picture shows both sides. */
static bool wide_pieces;

/* The buildsprite macro: d1 + 1 pieces from a1 to the buffer at a2 (d5 = sprites so far). */
static void build_pieces(bool xflip, bool yflip)
{
    uint32_t *a1 = &M68K.a[1], *a2 = &M68K.a[2];
    for (;;) {
        cmp_b(M68K.d[5], SPRITES_MAX);                  /* sprite limit */
        if (flag(M68K_SR_Z)) return;
        move_b(D(0), piece_rd((*a1)++));                /* Y offset */
        if (yflip) {
            move_b(D(4), piece_rd(*a1));
            ext_w(D(0));
            neg_w(D(0));
            lsl_b(D(4), 3);
            and_w(D(4), 0x18);
            add_w(D(4), 8);
            sub_w(D(0), M68K.d[4]);
        } else {
            ext_w(D(0));
        }
        add_w(D(0), M68K.d[2]);
        wr16_flags(*a2, M68K.d[0]); *a2 += 2;
        if (xflip) {                                    /* size (WWHH) */
            move_b(D(4), piece_rd((*a1)++));
            wr8_flags((*a2)++, M68K.d[4]);
        } else {
            uint8_t s = piece_rd((*a1)++);
            wr8_flags((*a2)++, s);
        }
        add_b(D(5), 1);                                 /* link */
        wr8_flags((*a2)++, M68K.d[5]);
        move_b(D(0), piece_rd((*a1)++));                /* VRAM settings */
        lsl_w(D(0), 8);
        move_b(D(0), piece_rd((*a1)++));
        add_w(D(0), M68K.a[3]);
        if (xflip || yflip) move_w(D(0), M68K.d[0] ^ ((xflip ? 0x800u : 0) | (yflip ? 0x1000u : 0)));
        wr16_flags(*a2, M68K.d[0]); *a2 += 2;
        move_b(D(0), piece_rd((*a1)++));                /* X offset */
        ext_w(D(0));
        if (xflip) {
            neg_w(D(0));
            add_b(D(4), M68K.d[4]);
            and_w(D(4), 0x18);
            add_w(D(4), 8);
            sub_w(D(0), M68K.d[4]);
        }
        add_w(D(0), M68K.d[3]);
        int wx = (int16_t)lo_w(M68K.d[0]);
        and_w(D(0), 0x1FF);
        if (flag(M68K_SR_Z)) add_w(D(0), 1);            /* X = 0 would mask sprites */
        if (wide_pieces && wx >= 0x200 && wx < 128 + 320 + s1_wide_px)
            M68K.d[0] = set_w(M68K.d[0], (uint16_t)wx);     /* bit 9: the engine's widest pictures */
        else if (wide_pieces && s1_wide_px > 64 && (wx < 0 || wx >= 0x200))
            M68K.d[0] = set_w(M68K.d[0], 1);            /* the 9 bits would show it on the other side */
        wr16_flags(*a2, M68K.d[0]); *a2 += 2;
        uint16_t n = (uint16_t)(M68K.d[1] - 1);         /* dbf d1,.loopSpritePieces */
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) return;
    }
}

/* BuildSpr_Normal: d1 + 1 pieces from a1 at d3 / d2 (X / Y), a3 = VRAM settings; the
 * Special Stage's SS_ShowLayout calls it directly. */
void abi_BuildSpr_Normal(void)
{
    wide_pieces = s1_wide_px != 0;
    build_pieces(false, false);
    wide_pieces = false;
}

static void buildspr_flipx(void)
{
    if (btst(M68K.d[4], 1)) build_pieces(true, true);
    else build_pieces(true, false);
}

/* BuildSpr_Draw: a0 = object, d4 = its render flags. */
static void buildspr_draw(void)
{
    M68K.a[3] = sext_w(m68k_rd16(M68K.a[0] + obGfx));  /* movea.w obGfx(a0),a3 */
    if (btst(M68K.d[4], 0)) buildspr_flipx();
    else if (btst(M68K.d[4], 1)) build_pieces(false, true);
    else build_pieces(false, false);
}

/*
 * MOD(widescreen): the pieces of a screen-coordinate object (title cards, menus; not the
 * HUD) that lie wholly outside the 320 view, which the VDP would not show, are moved left
 * of the widest picture (X -127: 1 on the VDP, not 0, the mask) instead of showing in the
 * wide view's sides. Their lines are kept: off-screen pieces still count toward a line's
 * sprite and dot limits, which games use (Sonic 1's title: ten off-screen pieces fill the
 * line's 320 dots so that Sonic's lower part, after them, is not drawn: behind the
 * banner). Count and links unchanged.
 */
static void clip_to_view(uint32_t from, uint32_t to)
{
    for (uint32_t e = from; e + 8 <= to; e += 8) {
        int x = (int)(m68k_rd16(e + 6) & 0x1FF) - 128;
        int w = (((m68k_rd8(e + 2) >> 2) & 3) + 1) * 8;
        if (x + w <= 0 || x >= 320) m68k_wr16(e + 6, (uint16_t)((m68k_rd16(e + 6) & 0xFE00) | 1));
    }
}

/* One queued object: screen bounds, mappings frame, pieces. */
static void build_object(void)
{
    uint32_t a0 = M68K.a[0];
    bclr_m8(a0 + obRender, 7);                          /* not rendered (yet) */
    move_b(D(0), m68k_rd8(a0 + obRender));
    move_b(D(4), M68K.d[0]);
    and_w(D(0), 0xC);                                   /* coordinate system */
    if (!flag(M68K_SR_Z)) {
        M68K.a[1] = m68k_rd32(S1_BuildSpr_Cameras + sext_w(M68K.d[0] & 0xFFFF));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obActWid));
        move_w(D(3), m68k_rd16(a0 + obX));
        sub_w(D(3), m68k_rd16(M68K.a[1]));
        move_w(D(1), M68K.d[3]);
        add_w(D(1), M68K.d[0]);
        if (s1_wide_side) {                             /* MOD(widescreen): the wide view's edges */
            if ((int16_t)(lo_w(M68K.d[1]) + s1_wide_side) < 0) return;
        } else if (flag(M68K_SR_N)) return;             /* left of the screen */
        move_w(D(1), M68K.d[3]);
        sub_w(D(1), M68K.d[0]);
        cmp_w(M68K.d[1], (uint32_t)(320 + s1_wide_side));
        if (flag(M68K_SR_N) == flag(M68K_SR_V)) return; /* bge: right of the screen */
        add_w(D(3), 0x80);
        if (btst(M68K.d[4], 4)) {                       /* custom height */
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + obHeight));
            move_w(D(2), m68k_rd16(a0 + obY));
            sub_w(D(2), m68k_rd16(M68K.a[1] + 4));
            move_w(D(1), M68K.d[2]);
            add_w(D(1), M68K.d[0]);
            if (flag(M68K_SR_N)) return;
            move_w(D(1), M68K.d[2]);
            sub_w(D(1), M68K.d[0]);
            cmp_w(M68K.d[1], 224);
            if (flag(M68K_SR_N) == flag(M68K_SR_V)) return;
            add_w(D(2), 0x80);
        } else {                                        /* assumed height: 32 */
            move_w(D(2), m68k_rd16(a0 + obY));
            sub_w(D(2), m68k_rd16(M68K.a[1] + 4));
            add_w(D(2), 0x80);
            cmp_w(M68K.d[2], 0x80 - 32);
            if (flag(M68K_SR_C)) return;                /* blo */
            cmp_w(M68K.d[2], 0x80 + 224 + 32);
            if (!flag(M68K_SR_C)) return;               /* bhs */
        }
    } else {                                            /* screen coordinates */
        move_w(D(2), m68k_rd16(a0 + obScreenY));
        move_w(D(3), m68k_rd16(a0 + obX));
        if (s1_wide_px && !s1_wide_hud_view && m68k_rd8(a0) == 0x21) {       /* MOD(widescreen): the HUD ($21) to the */
            unsigned l, r;                              /* left edge of what is shown */
            s1_wide_blank(&l, &r);
            M68K.d[3] = set_w(M68K.d[3], lo_w(M68K.d[3]) - (uint16_t)(s1_wide_px - (int)l));
        }
    }
    M68K.a[1] = m68k_rd32(a0 + obMap);
    moveq(D(1), 0);
    if (s1_sonic_sprites && M68K.a[1] == S1_Map_Sonic && !btst(M68K.d[4], 5)) {   /* MOD(sonic-sprites) */
        unsigned n;
        alt_pieces = s1_sonic_sprites_map(a0, m68k_rd8(a0 + obFrame), &n);
        if (alt_pieces) {
            if (!n) { alt_pieces = NULL; goto visible; }    /* blank frame */
            alt_base = M68K.a[1];
            M68K.d[1] = set_w(M68K.d[1], (uint16_t)(n - 1));
            goto draw;
        }
    }
    if (!btst(M68K.d[4], 5)) {                          /* not raw mappings: frame's pieces */
        move_b(D(1), m68k_rd8(a0 + obFrame));
        add_b(D(1), M68K.d[1]);
        M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + sext_w(M68K.d[1] & 0xFFFF)));
        move_b(D(1), m68k_rd8(M68K.a[1]++));
        sub_b(D(1), 1);
        if (flag(M68K_SR_N)) goto visible;              /* blank frame */
    }
draw:
    {
        uint32_t first = M68K.a[2];
        wide_pieces = s1_wide_px && m68k_rd8(a0 + obRender) & 0xC;
        buildspr_draw();
        wide_pieces = false;
        alt_pieces = NULL;
        if (s1_wide_px && !(m68k_rd8(a0 + obRender) & 0xC) && m68k_rd8(a0) != 0x21)
            clip_to_view(first, M68K.a[2]);
    }
visible:
    bset_m8(a0 + obRender, 7);
}

void abi_BuildSprites(void)
{
    M68K.a[2] = sext_w(S1_v_spritetablebuffer & 0xFFFF);
    moveq(D(5), 0);
    M68K.a[4] = sext_w(S1_v_spritequeue & 0xFFFF);
    moveq(D(7), LAYERS - 1);
    for (;;) {
        uint16_t n = m68k_rd16(M68K.a[4]);
        tst_w(n);
        if (n) {
            moveq(D(6), 2);
            do {
                M68K.a[0] = sext_w(m68k_rd16(M68K.a[4] + sext_w(M68K.d[6] & 0xFFFF)));
                uint8_t id = m68k_rd8(M68K.a[0] + obID);
                ccr_logic(id, 8);
                if (id) build_object();
                add_w(D(6), 2);
                sub_m16(M68K.a[4], 2);                  /* subq.w #2,(a4) */
            } while (!flag(M68K_SR_Z));
        }
        M68K.a[4] += LAYER_SIZE;
        uint16_t c = (uint16_t)(M68K.d[7] - 1);         /* dbf d7,.priorityLoop */
        M68K.d[7] = set_w(M68K.d[7], c);
        if (c == 0xFFFF) break;
    }
    wr8_flags(S1_v_spritecount, M68K.d[5]);
    cmp_b(M68K.d[5], SPRITES_MAX);
    if (flag(M68K_SR_Z)) {
        wr8_flags(M68K.a[2] - 5, 0);                    /* unlink the penultimate sprite */
        return;
    }
    m68k_wr32(M68K.a[2], 0);                            /* unlink the last sprite */
    ccr_logic(0, 32);
}
