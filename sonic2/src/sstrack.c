/*
 * sstrack.c - the special stage's half pipe (s2disasm: s2.asm SSTrack_Draw and its line loops,
 * SSTrackSetOrientation; REV01): a frame of the track is unpacked straight into the name table,
 * a fourth of it per frame, or into RAM backwards when the stage turns to the other side.
 *
 * A frame of the track is three streams of bits. The first says, tile by tile, which of the
 * others has it: single tiles (a bit: 1, a number of 10 bits; 0, one of 6, both into a table)
 * or runs (1, 7 bits; 0, 6 bits, both into a table of tile and length; seven 1s, or a byte of
 * them, end the line). The original has a routine for each number of bits left in a stream's
 * byte, twice over (forwards and backwards); here one is written for all, and leaves every
 * register and flag as each of the originals does. Every address, immediate and mask checked
 * against the ROM's bytes (nmd-disasm 5604-63DC, 6C0A-6C9C).
 */
#include "objops.h"

#define VDP_DATA                0xC00000u
#define VDP_CTRL                0xC00004u
#define PNT_Buffer              W(0xD000)   /* the track backwards, a line each $100 */
#define SSTrack_mappings_bitflags W(0xDB00)
#define SSTrack_mappings_uncompressed W(0xDB04)
#define SSTrack_anim            W(0xDB08)
#define SSTrack_last_anim_frame W(0xDB09)
#define SpecialStage_CurrentSegment W(0xDB0A)
#define SSTrack_anim_frame      W(0xDB0B)
#define SS_Alternate_PNT        W(0xDB0C)
#define SSTrack_drawing_index   W(0xDB0D)
#define SSTrack_Orientation     W(0xDB0E)
#define SS_Alternate_HorizScroll_Buf W(0xDB0F)
#define SSTrack_mapping_frame   W(0xDB10)
#define SS_Last_Alternate_HorizScroll_Buf W(0xDB11)
#define SS_player_anim_frame_timer W(0xDB21)
#define SpecialStage_LastSegment W(0xDB22)
#define SSTrack_last_mappings_copy W(0xDB28)
#define SSTrack_last_mappings   W(0xDB2C)
#define SSTrack_last_mapping_frame W(0xDB39)
#define SSTrack_mappings_RLE    W(0xDB3A)
#define SSDrawRegBuffer         W(0xDB3E)   /* d2 to d7 from a fourth to the next */
#define SSDrawRegBuffer_End     W(0xDB4A)
#define SS_CurrentLevelLayout   W(0xDB8E)

#define SSTrackPNTCommands      0x0055DEu
#define Ani_SSTrack_Len         0x0055FEu
#define Off_SSTrackAni          0x0063DCu
#define Map_SpecialStageTrack   0x00643Eu
#define SSPNT_UncLUT            0x00651Eu
#define SSPNT_RLELUT            0x0069E6u
#define UncLong_Offsets         0x005758u   /* by 7 - the bits left: offsets to their code */
#define UncShort_Offsets        0x005778u
#define RLELong_Offsets         0x0057AEu
#define RLEShort_Offsets        0x0057CEu
#define FlipUncLong_Offsets     0x005DD4u
#define FlipUncShort_Offsets    0x005DF6u
#define FlipRLELong_Offsets     0x005E2Eu
#define FlipRLEShort_Offsets    0x005E50u
/* The frames where the stage may turn, from each to the next (past its end) */
#define MapSpec_Rise14          0x0CF0BCu
#define MapSpec_Rise15          0x0CF580u
#define MapSpec_Straight2       0x0D090Au
#define MapSpec_Straight3       0x0D0EA6u
#define MapSpec_Drop6           0x0D3092u
#define MapSpec_Drop7           0x0D3522u

/* ---- the streams ------------------------------------------------------------------------- */

static uint8_t next_byte(int an) { uint8_t v = m68k_rd8(A[an]); A[an] += 1; return v; }

static void rotate_left(uint32_t *d, unsigned n)        /* rol.b / ror.b: X as it was, C never used */
{
    uint8_t v = lo_b(*d);
    *d = set_b(*d, (uint8_t)(v << n | v >> (8 - n)));
}

/* d0 = the offset of the code for the bits left, that jumps there */
static unsigned bits_left(uint32_t table, uint32_t d_left, bool flip, bool runs)
{
    unsigned left = lo_b(d_left);
    if (flip) move_w(D(0), 7);
    else moveq(D(0), 7);
    sub_b(D(0), d_left);                                /* (7 is 10 - 3 or 6 + 1 in most) */
    if (runs) add_b(D(0), M68K.d[0]);
    else add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(table + idx(M68K.d[0])));
    return left;
}

/* d0 = a number of `bits` bits, with `left` (1 to 5 or 6) of them at the top of the byte dn's
 * stream had, the rest at the top of its next; those left after them stay at dn's top. */
static void split_number(int dn, int an, unsigned bits, unsigned left)
{
    unsigned more = bits - left;
    move_b(D(0), M68K.d[dn]);
    if (bits == 10) lsl_w(D(0), 2);
    else lsr_b(D(0), 8 - bits);
    and_w(D(0), (uint16_t)(((1u << left) - 1) << more));
    move_b(D(dn), next_byte(an));
    rotate_left(D(dn), more);
    move_b(D(1), M68K.d[dn]);
    and_b(D(1), (uint8_t)((1u << more) - 1));
    or_b(D(0), M68K.d[1]);
}
static void whole_number(int dn, unsigned bits)         /* all of it in dn's byte: 6 or 7 bits */
{
    rotate_left(D(dn), bits);
    move_b(D(0), M68K.d[dn]);
    and_w(D(0), (uint16_t)((1u << bits) - 1));
}
static void last_number(int dn, unsigned bits)          /* and nothing after it: dn itself */
{
    lsr_b(D(dn), 8 - bits);
    and_w(D(dn), (uint16_t)((1u << bits) - 1));
}

/* ---- one tile ---------------------------------------------------------------------------- */

static void put_tile(uint32_t tile, bool flip)
{
    if (flip) A[6] -= 2;
    mv16(A[6], lo_w(tile));
}
static void tile_of(uint32_t *d, uint32_t number, bool flip)    /* palette 3, turned if backwards */
{
    move_w(d, m68k_rd16(A[3] + idx(number)));
    if (flip) eor_w(d, 0x6800);
    else move_w(d, lo_w(*d) | 0x6000u);
    put_tile(*d, flip);
}

static void single_long(bool flip)                      /* 10 bits, from the table's 65th on */
{
    unsigned left = bits_left(flip ? FlipUncLong_Offsets : UncLong_Offsets, M68K.d[5], flip, false);
    if (left > 2) {
        split_number(4, 1, 10, left);
    } else if (left == 2) {
        move_b(D(0), M68K.d[4]);
        lsl_w(D(0), 2);
        and_w(D(0), 0x300);
        move_b(D(0), next_byte(1));
    } else {                                            /* over three bytes */
        if (left == 1) {
            move_b(D(0), M68K.d[4]);
            lsl_w(D(0), 2);
            and_w(D(0), 0x200);
            move_b(D(1), next_byte(1));
            lsl_w(D(1), 1);
            move_w(D(0), lo_w(M68K.d[0]) | lo_w(M68K.d[1]));
        } else {
            move_w(D(0), 0);
            move_b(D(0), next_byte(1));
            lsl_w(D(0), 2);
        }
        move_b(D(4), next_byte(1));
        rotate_left(D(4), 2 - left);
        move_b(D(1), M68K.d[4]);
        and_b(D(1), left ? 1 : 3);
        or_b(D(0), M68K.d[1]);
    }
    add_w(D(0), 0x40);
    add_w(D(0), M68K.d[0]);
    tile_of(D(0), M68K.d[0], flip);
    moveq(D(5), (int8_t)((left + 6) % 8));
}

static void single_short(bool flip)                     /* 6 bits */
{
    unsigned left = bits_left(flip ? FlipUncShort_Offsets : UncShort_Offsets, M68K.d[5], flip, false);
    if (left == 6) {
        last_number(4, 6);
        add_w(D(4), M68K.d[4]);
        tile_of(flip ? D(0) : D(4), M68K.d[4], flip);
    } else {
        if (left == 0) move_b(D(4), next_byte(1));
        if (left == 0 || left == 7) whole_number(4, 6);
        else split_number(4, 1, 6, left);
        add_w(D(0), M68K.d[0]);
        tile_of(D(0), M68K.d[0], flip);
    }
    moveq(D(5), (int8_t)((left + 2) % 8));
}

/* ---- a run ------------------------------------------------------------------------------- */

static void run_of(uint32_t *d, bool flip)              /* the entry d: its tile and length - 1 */
{
    add_w(d, *d);
    add_w(d, *d);
    uint32_t entry = A[4] + idx(*d);
    move_w(D(1), m68k_rd16(entry));
    move_w(D(0), m68k_rd16(entry + 2));
    move_w(D(1), lo_w(M68K.d[1]) | 0xE000u);
    do put_tile(M68K.d[1], flip); while (dbra(D(0)));
}

static bool run_long(bool flip)                         /* 7 bits, from the 65th; false: the line's end */
{
    unsigned left = bits_left(flip ? FlipRLELong_Offsets : RLELong_Offsets, M68K.d[3], flip, true);
    uint32_t *d = D(0);
    if (left == 7) {
        last_number(2, 7);
        d = D(2);
    } else if (left == 0) {
        move_b(D(2), next_byte(2));
        whole_number(2, 7);
    } else {                                            /* (the two halves in the other order) */
        unsigned more = 7 - left;
        move_b(D(1), M68K.d[2]);
        lsr_b(D(1), 1);
        and_b(D(1), (uint8_t)(((1u << left) - 1) << more));
        move_b(D(2), next_byte(2));
        rotate_left(D(2), more);
        move_b(D(0), M68K.d[2]);
        and_w(D(0), (uint16_t)((1u << more) - 1));
        or_b(D(0), M68K.d[1]);
    }
    moveq(D(3), (int8_t)((left + 1) % 8));
    cmp_b(*d, 0x7F);
    if (f_eq()) return false;
    add_w(d, 0x40);
    run_of(d, flip);
    return true;
}

static void run_short(bool flip)                        /* 6 bits */
{
    unsigned left = bits_left(flip ? FlipRLEShort_Offsets : RLEShort_Offsets, M68K.d[3], flip, true);
    uint32_t *d = D(0);
    if (left == 6) {
        last_number(2, 6);
        d = D(2);
    } else {
        if (left == 0) move_b(D(2), next_byte(2));
        if (left == 0 || left == 7) whole_number(2, 6);
        else split_number(2, 2, 6, left);
    }
    moveq(D(3), (int8_t)((left + 2) % 8));
    run_of(d, flip);
}

/* ---- a line ------------------------------------------------------------------------------ */

static void draw_line(bool flip)
{
    for (;;) {
        moveq(D(1), 0);
        sub_w(D(7), 1);
        if (f_mi()) {
            move_b(D(6), next_byte(0));
            moveq(D(7), 7);
        }
        add_b(D(6), M68K.d[6]);
        if (f_cs()) {                                   /* a single tile */
            sub_b(D(5), 1);
            if (f_mi()) {
                move_b(D(4), next_byte(1));
                moveq(D(5), 7);
            }
            add_b(D(4), M68K.d[4]);
            if (f_cs()) single_long(flip);
            else single_short(flip);
            continue;
        }
        sub_b(D(3), 1);
        if (f_mi()) {
            move_b(D(2), next_byte(2));
            cmp_b(M68K.d[2], 0xFF);
            if (f_eq()) { moveq(D(3), 0); return; }
            moveq(D(3), 7);
        }
        add_b(D(2), M68K.d[2]);
        if (f_cs()) { if (!run_long(flip)) return; }
        else run_short(flip);
    }
}

/* ---- the turns --------------------------------------------------------------------------- */

static bool frame_between(uint32_t from, uint32_t to)
{
    ccr_cmp(A[0], from, 32);
    if (f_lt()) return false;
    ccr_cmp(A[0], to, 32);
    return f_lt();
}
static bool layout_flips(void)                          /* the segment's bit 7: to the left */
{
    A[5] = m68k_rd32(SS_CurrentLevelLayout);
    move_b(D(1), m68k_rd8(SpecialStage_CurrentSegment));
    move_b(D(1), m68k_rd8(A[5] + idx(M68K.d[1])));
    return f_mi();
}

/* The track backwards or not, from the frames in the middle of a turn, a rise or a drop; the
 * scroll follows once the frame is due on the screen */
void abi_SSTrackSetOrientation(void)
{
    mv8(SS_Last_Alternate_HorizScroll_Buf, m68k_rd8(SS_Alternate_HorizScroll_Buf));
    moveq(D(1), 0);
    A[0] = m68k_rd32(SSTrack_mappings_bitflags);
    if (!frame_between(MapSpec_Straight2, MapSpec_Straight3) &&
        !frame_between(MapSpec_Rise14, MapSpec_Rise15) &&
        !frame_between(MapSpec_Drop6, MapSpec_Drop7)) return;
    bool left = layout_flips();
    if (left) st8(SSTrack_Orientation);
    else sf8(SSTrack_Orientation);
    move_b(D(0), m68k_rd8(SSTrack_drawing_index));
    cmp_b(M68K.d[0], m68k_rd8(SS_player_anim_frame_timer));
    if (f_lt()) return;
    if (left) st8(SS_Alternate_HorizScroll_Buf);
    else sf8(SS_Alternate_HorizScroll_Buf);
}

/* ---- the frame --------------------------------------------------------------------------- */

static uint16_t stream_length(int an)                   /* d2 = its low word, of a long there, + 4 */
{
    moveq(D(2), 0);
    move_b(D(2), next_byte(an));
    move_b(D(2), next_byte(an));
    move_b(D(2), next_byte(an));
    lsl_w(D(2), 8);
    move_b(D(2), next_byte(an));
    add_w(D(2), 4);
    return lo_w(M68K.d[2]);
}

static void next_frame(void)                            /* its streams, and the animation's next */
{
    mv32(SSTrack_last_mappings_copy, m68k_rd32(SSTrack_last_mappings));
    mv8(SSTrack_last_mapping_frame, m68k_rd8(SSTrack_mapping_frame));
    moveq(D(1), 0);
    moveq(D(2), 0);
    moveq(D(3), 0);
    moveq(D(4), 0);
    move_b(D(1), m68k_rd8(SpecialStage_CurrentSegment));
    move_b(D(2), m68k_rd8(SSTrack_anim_frame));
    A[1] = m68k_rd32(SS_CurrentLevelLayout);
    move_b(D(3), m68k_rd8(A[1] + idx(M68K.d[1])));
    and_b(D(3), 0x7F);
    mv8(SSTrack_anim, lo_b(M68K.d[3]));
    move_w(D(1), M68K.d[3]);
    add_w(D(3), M68K.d[3]);
    A[1] = Off_SSTrackAni;
    A[1] += idx(m68k_rd16(A[1] + idx(M68K.d[3])));
    A[1] += idx(M68K.d[2]);
    moveq(D(4), 0);
    move_b(D(4), m68k_rd8(A[1]));
    mv8(SSTrack_mapping_frame, lo_b(M68K.d[4]));
    lsl_w(D(4), 2);
    A[1] = Map_SpecialStageTrack;
    A[0] = m68k_rd32(A[1] + idx(M68K.d[4]));
    A[1] = A[0];
    A[1] += idx(stream_length(0));
    A[2] = A[1];
    A[2] += idx(stream_length(1));
    for (int i = 0; i < 4; i++) move_b(D(2), next_byte(2));
    mv32(SSTrack_mappings_bitflags, A[0]);
    mv32(SSTrack_last_mappings, A[0]);
    mv32(SSTrack_mappings_uncompressed, A[1]);
    mv32(SSTrack_mappings_RLE, A[2]);
    A[4] = Ani_SSTrack_Len;
    move_b(D(2), m68k_rd8(A[4] + idx(M68K.d[1])));
    mv8(SSTrack_last_anim_frame, m68k_rd8(SSTrack_anim_frame));
    addi_m8(SSTrack_anim_frame, 1);
    cmp_b(M68K.d[2], m68k_rd8(SSTrack_anim_frame));
    if (!f_eq()) return;
    mv8(SSTrack_anim_frame, 0);
    mv8(SpecialStage_LastSegment, m68k_rd8(SpecialStage_CurrentSegment));
    addi_m8(SpecialStage_CurrentSegment, 1);
}

void abi_SSTrack_Draw(void)                             /* seven lines of 128 tiles */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(SSTrack_drawing_index));
    cmp_b(M68K.d[0], 4);
    if (!f_lt()) { abi_SSTrackSetOrientation(); return; }
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    if (f_eq()) next_frame();
    if (tst8(SS_Alternate_PNT)) add_w(D(0), 0x10);
    A[3] = SSTrackPNTCommands;
    A[3] = m68k_rd32(A[3] + idx(M68K.d[0]));
    mv32(VDP_CTRL, A[3]);
    A[6] = VDP_DATA;
    abi_SSTrackSetOrientation();
    A[0] = m68k_rd32(SSTrack_mappings_bitflags);
    A[1] = m68k_rd32(SSTrack_mappings_uncompressed);
    A[2] = m68k_rd32(SSTrack_mappings_RLE);
    A[3] = SSDrawRegBuffer;
    for (int n = 2; n <= 7; n++) { M68K.d[n] = sext_w(m68k_rd16(A[3])); A[3] += 2; }
    A[3] = SSPNT_UncLUT;
    A[4] = SSPNT_RLELUT;
    A[5] = W(0xFFF8);
    moveq(D(0), 0);
    bool flip = tst8(SSTrack_Orientation) != 0;
    for (;;) {
        A[5] += 1;
        ccr_cmp(A[5], 0, 32);
        if (f_eq()) break;
        if (flip) {                                     /* d0's top: the line in the buffer */
            A[6] = PNT_Buffer;
            swap_l(D(0));
            add_w(D(0), 0x100);
            and_w(D(0), 0xF00);
            A[6] += idx(M68K.d[0]);
            swap_l(D(0));
        }
        draw_line(flip);
    }
    cmp_m8(SSTrack_drawing_index, 3);
    if (!f_eq()) {
        mv32(SSTrack_mappings_bitflags, A[0]);
        mv32(SSTrack_mappings_uncompressed, A[1]);
        mv32(SSTrack_mappings_RLE, A[2]);
        A[3] = SSDrawRegBuffer_End;
        for (int n = 7; n >= 2; n--) { A[3] -= 2; m68k_wr16(A[3], lo_w(M68K.d[n])); }
        return;
    }
    A[2] = SSDrawRegBuffer;                             /* the frame is whole */
    moveq(D(0), 0);
    for (int n = 0; n < 6; n++) { mv16(A[2], lo_w(M68K.d[0])); A[2] += 2; }
}
