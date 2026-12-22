/*
 * titlecardart.c - the title card's plane and art: what VBlank draws of its red, blue and
 * yellow parts as they come in and leave, and the letters of the zone's name (s2disasm:
 * s2.asm DrawLevelTitleCard, LoadTitleCardSS, LoadTitleCard0, LoadTitleCard; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 15584-15820).
 */
#include "objops.h"

#define Level_Layout             W(0x8000)              /* also where the letters are unpacked */
#define TitleCard_ZoneName       W(0xB080)
#define TitleCard_Background     W(0xB140)
#define TitleCard_Bottom         W(0xB180)
#define TitleCard_Left           W(0xB1C0)
#define Camera_X_pos             W(0xEE00)
#define Camera_X_pos_P2          W(0xEE20)

#define ArtNem_TitleCard         0x07D22Cu
#define ArtNem_TitleCard2        0x07D58Au
#define Off_TitleCardLetters     0x015820u
#define TitleCardLetters         0x015832u

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

/* The parts' fields: where in VRAM to draw (player 1's plane, 2's), and how much */
enum { titlecard_vram_dest = 0x36, titlecard_split_point = 0x3A, titlecard_leaveflag = 0x3E };

/* d0 = a plane's VRAM address: the command to write there */
static void vram_command(void)
{
    M68K.d[0] &= 0xFFFF;
    ccr_logic(M68K.d[0], 32);
    lsl_l(D(0), 2);
    lsr_w(D(0), 2);
    move_w(D(0), M68K.d[0] | 0x4000);
    swap_l(D(0));
}
static void go(void) { mv32(A[6] + 4, M68K.d[0]); }     /* move.l d0,4(a6) */
/* move.l dN,(a6) / dbra dC */
static void fill(int n, int count) { do mv32(A[6], M68K.d[n]); while (dbra(D(count))); }

/* The next destination of the part at a0, taken: false if there is none */
static bool next_dest(void)
{
    move_w(D(0), m68k_rd16(A[0]));
    A[0] += 2;
    if (f_eq()) return false;
    clr16(A[0] - 2);
    vram_command();
    return true;
}

/*
 * MOD(widescreen): the card is made for 320 pixels: its red (left) and yellow (right) parts go on
 * to the wide view's edges, drawn there with the part's own first tiles and covered with its last.
 * Two players: 8x16 tiles, half the rows, and a card on each one's plane ($C000, $A000).
 */
static void side_tiles(unsigned row, unsigned rows, unsigned col, uint32_t tiles)
{
    unsigned n = (unsigned)s2_wide_side / 8;
    bool two = m68k_rd16(Two_player_mode) != 0;
    if (col == 0) col = 64 - n;
    if (two) { row /= 2; rows /= 2; }
    for (unsigned plane = 0xC000; plane; plane = two && plane == 0xC000 ? 0xA000 : 0)
        for (unsigned y = row; y < row + rows; y++) {
            M68K.d[0] = plane + y * 128 + col * 2;
            vram_command();
            go();
            for (unsigned x = 0; x < n; x += 2) mv32(A[6], tiles);
        }
}
static void red_side(uint32_t tiles)    { if (s2_wide_side) side_tiles(0, 28, 0, tiles); }
static void yellow_side(uint32_t tiles) { if (s2_wide_side) side_tiles(20, 8, 40, tiles); }

/* Two rows of blocks of the level from y = d4: what the background covered */
static void redraw_level(uint32_t camera, uint16_t plane, uint32_t address)
{
    A[3] = camera;
    A[4] = Level_Layout;
    move_w(D(2), plane);
    if (camera == Camera_X_pos) move_w(D(4), m68k_rd16(TitleCard_Background + titlecard_vram_dest));
    moveq(D(6), 1);
    do {
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5], d6 = M68K.d[6];
        moveq(D(5), (int8_t)(-0x10 - s2_wide_side));        /* MOD(widescreen) */
        move_w(D(1), M68K.d[4]);
        call_routine(address);
        move_w(D(4), M68K.d[1]);
        moveq(D(5), (int8_t)(-0x10 - s2_wide_side));        /* MOD(widescreen) */
        moveq(D(6), 0x1F);
        call_routine(S2_DrawBlockRow_CustomWidth);
        M68K.d[4] = d4;
        M68K.d[5] = d5;
        M68K.d[6] = d6;
        add_w(D(4), 0x10);
    } while (dbra(D(6)));
}

static void leaving(void)
{
    moveq(D(3), 9);                                     /* the left: red and yellow columns */
    moveq(D(4), 3);
    M68K.d[5] = 0x85DA85DAu;
    M68K.d[6] = 0xA5DCA5DCu;
    if (tst16(Two_player_mode)) {
        moveq(D(3), 4);
        moveq(D(4), 1);
        M68K.d[5] = 0x82ED82EDu;
        M68K.d[6] = 0xA2EEA2EEu;
    }
    A[0] = TitleCard_Left + titlecard_vram_dest;
    bool red = s2_wide_side && m68k_rd16(A[0]) == 0xC000;
    moveq(D(7), 1);
    mv16(A[6] + 4, 0x8F80);
    do {
        if (!next_dest()) continue;
        moveq(D(2), 3);
        do {
            go();
            move_w(D(1), M68K.d[3]);
            fill(5, 1);
            move_w(D(1), M68K.d[4]);
            fill(6, 1);
            add_l(D(0), 0x20000);
        } while (dbra(D(2)));
    } while (dbra(D(7)));
    mv16(A[6] + 4, 0x8F02);
    if (red) red_side(m68k_rd16(Two_player_mode) ? 0x82ED82EDu : 0x85DA85DAu);
    moveq(D(5), 7);                                     /* the bottom */
    M68K.d[6] = 0x85DA85DAu;
    if (tst16(Two_player_mode)) {
        moveq(D(5), 3);
        M68K.d[6] = 0x82ED82EDu;
    }
    A[0] = TitleCard_Bottom + titlecard_vram_dest;
    bool yellow = s2_wide_side && (m68k_rd16(A[0]) & 0x7F) == 0x48;   /* its last four columns */
    moveq(D(7), 1);
    do {
        if (!next_dest()) continue;
        move_w(D(4), M68K.d[5]);
        do {
            go();
            mv32(A[6], M68K.d[6]);
            mv32(A[6], M68K.d[6]);
            add_l(D(0), 0x800000);
        } while (dbra(D(4)));
    } while (dbra(D(7)));
    if (yellow) yellow_side(m68k_rd16(Two_player_mode) ? 0x82ED82EDu : 0x85DA85DAu);
    move_w(D(4), m68k_rd16(TitleCard_Background + titlecard_vram_dest));
    if (!f_eq()) {
        A[5] = A[6] + 4;
        if (tst16(Two_player_mode))
            redraw_level(Camera_X_pos_P2, 0x6000, S2_CalculateVRAMAddressOfBlockForPlayer2);
        redraw_level(Camera_X_pos, 0x4000, S2_CalculateVRAMAddressOfBlockForPlayer1);
    }
    clr16(TitleCard_Background + titlecard_vram_dest);
}

void abi_DrawLevelTitleCard(void)
{
    A[6] = VDP_DATA;
    if (tst16(TitleCard_ZoneName + titlecard_leaveflag)) { leaving(); return; }
    moveq(D(5), 0x3F);                                  /* the background: a row */
    M68K.d[6] = 0x85DA85DAu;
    if (tst16(Two_player_mode)) {
        moveq(D(5), 0x1F);
        M68K.d[6] = 0x82ED82EDu;
    }
    A[0] = TitleCard_Background + titlecard_vram_dest;
    moveq(D(7), 1);
    do {
        if (!next_dest()) continue;
        go();
        move_w(D(4), M68K.d[5]);
        fill(6, 4);
    } while (dbra(D(7)));
    moveq(D(1), 0x26);                                  /* the bottom: from its left end on */
    sub_w(D(1), m68k_rd16(TitleCard_Bottom + titlecard_split_point));
    lsr_w(D(1), 1);
    sub_w(D(1), 1);
    moveq(D(5), 7);
    M68K.d[6] = 0xA5DCA5DCu;
    if (tst16(Two_player_mode)) {
        moveq(D(5), 3);
        M68K.d[6] = 0xA2EEA2EEu;
    }
    A[0] = TitleCard_Bottom + titlecard_vram_dest;
    bool yellow = s2_wide_side && m68k_rd16(A[0]), red = s2_wide_side && m68k_rd16(TitleCard_Left + titlecard_vram_dest);
    moveq(D(7), 1);
    do {
        if (!next_dest()) continue;
        move_w(D(4), M68K.d[5]);
        do {
            go();
            move_w(D(3), M68K.d[1]);
            fill(6, 3);
            add_l(D(0), 0x800000);
        } while (dbra(D(4)));
    } while (dbra(D(7)));
    move_w(D(1), m68k_rd16(TitleCard_Left + titlecard_split_point));    /* the left: columns */
    sub_w(D(1), 1);
    moveq(D(5), 0x0D);
    M68K.d[6] = 0x85D885D8u;
    if (tst16(Two_player_mode)) {
        moveq(D(5), 6);
        M68K.d[6] = 0x82EC82ECu;
    }
    A[0] = TitleCard_Left + titlecard_vram_dest;
    moveq(D(7), 1);
    mv16(A[6] + 4, 0x8F80);
    do {
        if (!next_dest()) continue;
        move_w(D(4), M68K.d[1]);
        do {
            go();
            move_w(D(3), M68K.d[5]);
            fill(6, 3);
            add_l(D(0), 0x20000);
        } while (dbra(D(4)));
    } while (dbra(D(7)));
    mv16(A[6] + 4, 0x8F02);
    if (yellow) yellow_side(m68k_rd16(Two_player_mode) ? 0xA2EEA2EEu : 0xA5DCA5DCu);
    if (red) red_side(m68k_rd16(Two_player_mode) ? 0x82EC82ECu : 0x85D885D8u);
}

/* ---- the art ------------------------------------------------------------------------------ */

/* d0 = the VDP command; a0 = pairs of letter and width in tiles, until a negative one */
static void load_letters(void)
{
    M68K.sr = 0x2700;
    A[1] = Level_Layout;
    A[6] = VDP_DATA;
    go();
    for (;;) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0]));
        A[0] += 1;
        if (f_mi()) break;
        lsl_w(D(0), 5);
        A[2] = A[1] + idx(M68K.d[0]);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[0]));
        A[0] += 1;
        lsl_w(D(1), 3);
        sub_w(D(1), 1);
        do {
            uint32_t v = m68k_rd32(A[2]);
            A[2] += 4;
            mv32(A[6], v);
        } while (dbra(D(1)));
    }
    M68K.sr = 0x2300;
}

void abi_LoadTitleCard0(void)
{
    mv32(VDP_CTRL, 0x70000002u);
    A[0] = ArtNem_TitleCard;
    call_routine(S2_NemDec);
    A[4] = Level_Layout;
    A[0] = ArtNem_TitleCard2;
    call_routine(S2_NemDecToRAM);
}

void abi_LoadTitleCard(void)
{
    call_routine(S2_LoadTitleCard0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    move_b(D(0), m68k_rd8(Off_TitleCardLetters + idx(M68K.d[0])));
    A[0] = TitleCardLetters + idx(M68K.d[0]);
    M68K.d[0] = 0x7BC00002u;
    load_letters();
}

void abi_LoadTitleCardSS(void)                          /* the caller's d0 and a0 */
{
    uint32_t d0 = M68K.d[0], a0 = A[0];
    call_routine(S2_LoadTitleCard0);
    M68K.d[0] = d0;
    A[0] = a0;
    load_letters();
}
