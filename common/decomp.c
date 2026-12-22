/*
 * decomp.c - the decompressors Sonic 1 and Sonic 2 share, byte for byte the same 68000 code
 * in both ROMs (s1disasm _inc/Decompression/, s2disasm s2.asm): Nemesis (NemDec, straight to
 * the VDP; NemDecToRAM; and the parts the games' pattern load cues use), Kosinski (KosDec)
 * and Enigma (EniDec). What differs between the games is where the code sits in the ROM (the
 * Nemesis row writers' addresses, which the PLC queue keeps in RAM, and Enigma's mask
 * table): each game's game_addrs.h.
 *
 * The registers are the original's throughout; movem saves to the stack are C locals, and
 * so is KosDec's two-byte stack buffer (stack accesses are outside the comparison). Bus
 * accesses as the original, one for one: every read of the compressed data, of the Nemesis
 * code table and of Enigma's mask table, every VDP and RAM write. Flags as the original
 * leaves them at RTS.
 */
#include "game_addrs.h"
#include "decomp.h"
#include "ops.h"


#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define VDP_DATA 0xC00000u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void or_w(uint32_t *d, uint32_t s) { move_w(d, lo_w(*d) | lo_w(s)); }
static void or_b(uint32_t *d, uint32_t s) { move_b(d, lo_b(*d) | lo_b(s)); }
static uint8_t rd8_inc(uint32_t *a) { uint8_t v = m68k_rd8(*a); *a += 1; return v; }

/* LSL.W / LSR.W Dn,Dm: count = Dn mod 64; X = C = last bit out (count 0: C = 0, X kept);
 * V = 0. Counts of 16 and more shift everything out. */
static void lsl_w_r(uint32_t *d, uint32_t count_reg)
{
    unsigned n = count_reg & 63;
    uint32_t v = lo_w(*d);
    bool c = n && n <= 16 && ((v >> (16 - n)) & 1);
    move_w(d, n >= 16 ? 0 : (v << n));
    ccr_set(M68K_SR_C, c);
    if (n) ccr_set(M68K_SR_X, c);
}
static void lsr_w_r(uint32_t *d, uint32_t count_reg)
{
    unsigned n = count_reg & 63;
    uint32_t v = lo_w(*d);
    bool c = n && n <= 16 && ((v >> (n - 1)) & 1);
    move_w(d, n >= 16 ? 0 : (v >> n));
    ccr_set(M68K_SR_C, c);
    if (n) ccr_set(M68K_SR_X, c);
}
/* ROL.B Dn,Dm: count mod 64; C = last bit rotated (bit 0; count 0: C = 0); X kept. */
static void rol_b_r(uint32_t *d, uint32_t count_reg)
{
    unsigned n = count_reg & 63, k = n & 7;
    uint8_t v = lo_b(*d), r = (uint8_t)((v << k) | (v >> ((8 - k) & 7)));
    move_b(d, r);
    ccr_set(M68K_SR_C, n && (r & 1));
}
/* ROXL.W #1: X into bit 0, bit 15 into X and C; N Z from the result, V = 0. */
static void roxl_w1(uint32_t *d)
{
    uint32_t v = lo_w(*d);
    bool out = (v & 0x8000) != 0;
    move_w(d, (v << 1) | (flag(M68K_SR_X) ? 1u : 0u));
    ccr_set(M68K_SR_C, out);
    ccr_set(M68K_SR_X, out);
}
/* SUBQ / ADDQ / ADDA.W to an address register: the whole register, no flags. */
static void adda(int n, int32_t v) { M68K.a[n] += (uint32_t)v; }


/* ======================================================================================
 * Nemesis
 * ====================================================================================== */


/* NemDec_BuildCodeTable: a0 = the code table description, a1 = the table (v_ngfx_buffer).
 * d0, d1, d5, d7 and a0 change. */
void sc_nem_build_code_table(void)
{
    move_b(D(0), rd8_inc(&A(0)));                       /* move.b (a0)+,d0 */
    for (;;) {
        cmp_b(M68K.d[0], 0xFF);                         /* NemBCT_ChkEnd */
        if (flag(M68K_SR_Z)) return;
        move_w(D(7), M68K.d[0]);                        /* NemBCT_NewPALIndex */
        for (;;) {
            move_b(D(0), rd8_inc(&A(0)));               /* NemBCT_Loop */
            cmp_b(M68K.d[0], 0x80);
            if (!flag(M68K_SR_C)) break;                /* bhs.s NemBCT_ChkEnd */
            move_b(D(1), M68K.d[0]);
            and_w(D(7), 0xF);                           /* palette index */
            and_w(D(1), 0x70);                          /* repeat count */
            or_w(D(7), M68K.d[1]);
            and_w(D(0), 0xF);                           /* code length */
            move_b(D(1), M68K.d[0]);
            lsl_w(D(1), 8);
            or_w(D(7), M68K.d[1]);
            moveq(D(1), 8);
            sub_w(D(1), M68K.d[0]);
            if (!flag(M68K_SR_Z)) {                     /* NemBCT_ShortCode */
                move_b(D(0), rd8_inc(&A(0)));
                lsl_w_r(D(0), M68K.d[1]);
                add_w(D(0), M68K.d[0]);
                moveq(D(5), 1);
                lsl_w_r(D(5), M68K.d[1]);
                sub_w(D(5), 1);                         /* d5 = 2^d1 - 1 */
                do {
                    m68k_wr16(A(1) + sext_w(M68K.d[0]), lo_w(M68K.d[7]));
                    add_w(D(0), 2);
                } while (dbf(5));
            } else {
                move_b(D(0), rd8_inc(&A(0)));           /* an 8-bit code */
                add_w(D(0), M68K.d[0]);
                m68k_wr16(A(1) + sext_w(M68K.d[0]), lo_w(M68K.d[7]));
            }
        }
    }
}

/* Read the next byte of the bit stream into d5 when fewer than 9 bits are left (d6). */
static void nem_refill(void)
{
    cmp_w(M68K.d[6], 9);
    if (!flag(M68K_SR_C)) return;                       /* bhs.s: enough bits */
    add_w(D(6), 8);
    asl_w_reg(D(5), 8);
    move_b(D(5), rd8_inc(&A(0)));
}

/* The decompression loop, from NemDec_ProcessCompressedData (new_row = false) or from
 * NemPCD_NewRow (new_row = true), until a5 (rows left) reaches 0. a3 is the row writer. */
void sc_nem_process(bool new_row)
{
    enum { PCD, NEW_ROW } at = new_row ? NEW_ROW : PCD;
    for (;;) {
        if (at == PCD) {                                /* NemDec_ProcessCompressedData */
            move_w(D(7), M68K.d[6]);
            sub_w(D(7), 8);
            move_w(D(1), M68K.d[5]);
            lsr_w_r(D(1), M68K.d[7]);
            cmp_b(M68K.d[1], 0xFC);
            if (!flag(M68K_SR_C)) {                     /* NemPCD_InlineData */
                sub_w(D(6), 6);
                nem_refill();
                sub_w(D(6), 7);
                move_w(D(1), M68K.d[5]);
                lsr_w_r(D(1), M68K.d[6]);
                move_w(D(0), M68K.d[1]);
                and_w(D(1), 0xF);                       /* palette index */
                and_w(D(0), 0x70);                      /* repeat count */
                nem_refill();
            } else {
                and_w(D(1), 0xFF);
                add_w(D(1), M68K.d[1]);
                move_b(D(0), m68k_rd8(A(1) + sext_w(M68K.d[1])));   /* code length */
                ext_w(D(0));
                sub_w(D(6), M68K.d[0]);
                nem_refill();
                move_b(D(1), m68k_rd8(A(1) + sext_w(M68K.d[1]) + 1)); /* NemPCD_NoLoadField01 */
                move_w(D(0), M68K.d[1]);
                and_w(D(1), 0xF);
                and_w(D(0), 0xF0);
            }
            lsr_w(D(0), 4);                             /* NemPCD_ProcessCompressedData */
        } else {
            moveq(D(4), 0);                             /* NemPCD_NewRow */
            moveq(D(3), 8);
            at = PCD;
            if (!dbf(0)) continue;                      /* NemPCD_WritePixel_Loop */
        }
        for (;;) {                                      /* NemPCD_WritePixel */
            lsl_l(D(4), 4);
            or_b(D(4), M68K.d[1]);
            sub_w(D(3), 1);
            if (!flag(M68K_SR_Z)) {
                if (dbf(0)) continue;                   /* NemPCD_WritePixel_Loop */
                break;                                  /* bra.s NemDec_ProcessCompressedData */
            }
            switch (A(3)) {                             /* jmp (a3) */
            case Nem_WriteRowToVDP:
                m68k_wr32(A(4), M68K.d[4]);
                ccr_logic(M68K.d[4], 32);
                break;
            case Nem_WriteRowToVDP_XOR:
                M68K.d[2] ^= M68K.d[4];
                ccr_logic(M68K.d[2], 32);
                m68k_wr32(A(4), M68K.d[2]);
                break;
            case Nem_WriteRowToRAM:
                m68k_wr32(A(4), M68K.d[4]);
                ccr_logic(M68K.d[4], 32);
                A(4) += 4;
                break;
            case Nem_WriteRowToRAM_XOR:
                M68K.d[2] ^= M68K.d[4];
                ccr_logic(M68K.d[2], 32);
                m68k_wr32(A(4), M68K.d[2]);
                A(4) += 4;
                break;
            default:
                nmd_fatal("Nemesis: no row writer at a3 = $%06X", A(3));
            }
            adda(5, -1);                                /* subq.w #1,a5 */
            move_w(D(4), A(5));
            if (flag(M68K_SR_Z)) return;                /* every row written */
            moveq(D(4), 0);                             /* NemPCD_NewRow */
            moveq(D(3), 8);
            if (!dbf(0)) break;
        }
    }
}

/* NemDec / NemDecMain: a0 = the art, a3 = the row writer; everything but the flags (and
 * the code table, the VDP) is restored. */
static void nem_dec_main(void)
{
    uint32_t saved_d[8], saved_a[6];
    for (int i = 0; i < 8; i++) saved_d[i] = M68K.d[i];
    for (int i = 0; i < 6; i++) saved_a[i] = M68K.a[i];  /* a0-a5 (a2 is not saved, nor changed) */
    A(1) = sext_w(GA_NGFX_BUFFER & 0xFFFF);           /* lea (v_ngfx_buffer).w,a1 */
    move_w(D(2), m68k_rd16(A(0)));                      /* number of patterns */
    A(0) += 2;
    lsl_w(D(2), 1);
    if (flag(M68K_SR_C)) adda(3, Nem_WriteRowToVDP_XOR - Nem_WriteRowToVDP);  /* XOR mode */
    lsl_w(D(2), 2);
    A(5) = sext_w(M68K.d[2]);                           /* movea.w d2,a5: rows */
    moveq(D(3), 8);
    moveq(D(2), 0);
    moveq(D(4), 0);
    sc_nem_build_code_table();
    move_b(D(5), rd8_inc(&A(0)));
    asl_w_reg(D(5), 8);
    move_b(D(5), rd8_inc(&A(0)));
    move_w(D(6), 0x10);
    sc_nem_process(false);
    for (int i = 0; i < 8; i++) M68K.d[i] = saved_d[i];
    for (int i = 0; i < 6; i++) if (i != 2) M68K.a[i] = saved_a[i];
}

void abi_NemDec(void)
{
    uint32_t a3 = A(3), a4 = A(4);
    A(3) = Nem_WriteRowToVDP;                           /* lea (NemPCD_WriteRowToVDP).l,a3 */
    A(4) = VDP_DATA;                                    /* lea (vdp_data_port).l,a4 */
    nem_dec_main();
    A(3) = a3;
    A(4) = a4;
}

/* NemDecToRAM: a0 = the art, a4 = the destination in RAM (restored, as the other registers). */
void abi_NemDecToRAM(void)
{
    uint32_t a3 = A(3);
    A(3) = Nem_WriteRowToRAM;                           /* lea NemPCD_WriteRowToRAM(pc),a3 */
    nem_dec_main();
    A(3) = a3;
}

/* ======================================================================================
 * Kosinski: a0 = source, a1 = destination. d0-d6, a0 and a1 change.
 * ====================================================================================== */

/* The next description field: two bytes, low byte first (the original swaps them through
 * a two-byte buffer on the stack, then move.w (sp),d5). */
static void kos_field(void)
{
    uint8_t lo = rd8_inc(&A(0)), hi = rd8_inc(&A(0));
    move_w(D(5), (uint32_t)(hi << 8 | lo));
    moveq(D(4), 0xF);
}
/* lsr.w #1,d5 and dbf d4 (with a new field when it runs out); returns the bit shifted out
 * after move.w d6,ccr. With keep_sr (the original's move.w sr,d6): d6 holds SR. */
static bool kos_bit(bool keep_sr)
{
    lsr_w(D(5), 1);
    if (keep_sr) {
        M68K.d[6] = set_w(M68K.d[6], M68K.sr);         /* move.w sr,d6 */
        if (!dbf(4)) kos_field();
        M68K.sr = (uint16_t)((M68K.sr & 0xFF00) | (M68K.d[6] & 0x1F));   /* move.w d6,ccr */
        return flag(M68K_SR_C);
    }
    bool x = flag(M68K_SR_X);
    if (!dbf(4)) kos_field();                           /* leaves X alone */
    return x;
}

void abi_KosDec(void)
{
    kos_field();                                        /* first description field */
    for (;;) {
        if (kos_bit(true)) {                            /* Kos_Loop: copy a byte as-is */
            uint8_t v = rd8_inc(&A(0));
            m68k_wr8(A(1), v);
            ccr_logic(v, 8);
            A(1) += 1;
            continue;
        }
        moveq(D(3), 0);                                 /* Kos_RLE */
        if (!kos_bit(true)) {                           /* inline RLE: 2-bit count */
            kos_bit(false);
            roxl_w1(D(3));
            kos_bit(false);
            roxl_w1(D(3));
            add_w(D(3), 1);
            moveq(D(2), -1);
            move_b(D(2), rd8_inc(&A(0)));               /* offset */
        } else {                                        /* Kos_SeparateRLE */
            move_b(D(0), rd8_inc(&A(0)));
            move_b(D(1), rd8_inc(&A(0)));
            moveq(D(2), -1);
            move_b(D(2), M68K.d[1]);
            lsl_w(D(2), 5);
            move_b(D(2), M68K.d[0]);
            and_w(D(1), 7);
            if (flag(M68K_SR_Z)) {                      /* Kos_SeparateRLE2: a third byte */
                move_b(D(1), rd8_inc(&A(0)));
                if (flag(M68K_SR_Z)) return;            /* Kos_Done: 0 ends the data */
                cmp_b(M68K.d[1], 1);
                if (flag(M68K_SR_Z)) continue;          /* 1: a new description field */
                move_b(D(3), M68K.d[1]);
            } else {
                move_b(D(3), M68K.d[1]);
                add_w(D(3), 1);
            }
        }
        do {                                            /* Kos_RLELoop */
            move_b(D(0), m68k_rd8(A(1) + sext_w(M68K.d[2])));
            m68k_wr8(A(1), lo_b(M68K.d[0]));
            ccr_logic(M68K.d[0], 8);
            A(1) += 1;
        } while (dbf(3));
    }
}

/* ======================================================================================
 * Enigma: d0 = starting art tile, a0 = source, a1 = destination. Only a0 changes.
 * ====================================================================================== */

#define ENI_MASKS (GA_ENIDEC_MASKS - 2)

static void eni_fetch_byte(void)                       /* EniDec_FetchByte */
{
    sub_w(D(6), M68K.d[0]);
    cmp_w(M68K.d[6], 9);
    if (!flag(M68K_SR_C)) return;
    add_w(D(6), 8);
    asl_w_reg(D(5), 8);
    move_b(D(5), rd8_inc(&A(0)));
}

/* One of the PCCVH flags: if its bit is set in the format (d1, shifted out of the byte),
 * read it from the stream; true when the tile gets it. */
static bool eni_flag(void)
{
    add_b(D(1), M68K.d[1]);
    if (!flag(M68K_SR_C)) return false;
    sub_w(D(6), 1);
    return btst(M68K.d[5], M68K.d[6] & 31);
}

static void eni_mask(int reg, uint32_t index_reg)      /* and.w EniDec_Masks-2(pc,dN.w),dR */
{
    and_w(D(reg), m68k_rd16(ENI_MASKS + sext_w(index_reg)));
}

static void eni_fetch_inline_value(void)               /* EniDec_FetchInlineValue */
{
    move_w(D(3), A(3));
    move_b(D(1), M68K.d[4]);
    if (eni_flag()) or_w(D(3), 0x8000);                 /* priority */
    if (eni_flag()) add_w(D(3), 0x4000);                /* palette line, high bit */
    if (eni_flag()) add_w(D(3), 0x2000);                /* palette line, low bit */
    if (eni_flag()) or_w(D(3), 0x1000);                 /* Y flip */
    if (eni_flag()) or_w(D(3), 0x0800);                 /* X flip */
    move_w(D(1), M68K.d[5]);
    move_w(D(7), M68K.d[6]);
    sub_w(D(7), A(5));                                  /* bits of the value */
    if (!flag(M68K_SR_C)) {                             /* .enoughbits */
        if (!flag(M68K_SR_Z)) {
            lsr_w_r(D(1), M68K.d[7]);
            move_w(D(0), A(5));
            add_w(D(0), M68K.d[0]);
            eni_mask(1, M68K.d[0]);
            add_w(D(1), M68K.d[3]);
            move_w(D(0), A(5));
            eni_fetch_byte();
            return;
        }
        moveq(D(6), 16);                                /* .justenough */
    } else {
        move_w(D(6), M68K.d[7]);                        /* a new word is needed */
        add_w(D(6), 16);
        neg_w(D(7));
        lsl_w_r(D(1), M68K.d[7]);
        move_b(D(5), m68k_rd8(A(0)));
        rol_b_r(D(5), M68K.d[7]);
        add_w(D(7), M68K.d[7]);
        eni_mask(5, M68K.d[7]);
        add_w(D(1), M68K.d[5]);
    }
    move_w(D(0), A(5));                                 /* .maskvalue */
    add_w(D(0), M68K.d[0]);
    eni_mask(1, M68K.d[0]);
    add_w(D(1), M68K.d[3]);
    move_b(D(5), rd8_inc(&A(0)));
    lsl_w(D(5), 8);
    move_b(D(5), rd8_inc(&A(0)));
}

void abi_EniDec(void)
{
    uint32_t saved_d[8], saved_a[5];
    for (int i = 0; i < 8; i++) saved_d[i] = M68K.d[i];
    for (int i = 0; i < 5; i++) saved_a[i] = M68K.a[i + 1];   /* movem.l d0-d7/a1-a5,-(sp) */
    A(3) = sext_w(M68K.d[0]);                           /* starting art tile */
    move_b(D(0), rd8_inc(&A(0)));
    ext_w(D(0));
    A(5) = sext_w(M68K.d[0]);                           /* bits in an inline value */
    move_b(D(4), rd8_inc(&A(0)));
    lsl_b(D(4), 3);                                     /* PCCVH flags */
    A(2) = sext_w(m68k_rd16(A(0)));                     /* incremental copy word */
    A(0) += 2;
    A(2) += sext_w(A(3));
    A(4) = sext_w(m68k_rd16(A(0)));                     /* literal copy word */
    A(0) += 2;
    A(4) += sext_w(A(3));
    move_b(D(5), rd8_inc(&A(0)));
    asl_w_reg(D(5), 8);
    move_b(D(5), rd8_inc(&A(0)));
    moveq(D(6), 16);
    for (;;) {                                          /* Eni_Loop */
        moveq(D(0), 7);
        move_w(D(7), M68K.d[6]);
        sub_w(D(7), M68K.d[0]);
        move_w(D(1), M68K.d[5]);
        lsr_w_r(D(1), M68K.d[7]);
        and_w(D(1), 0x7F);                              /* format list entry */
        move_w(D(2), M68K.d[1]);
        cmp_w(M68K.d[1], 0x40);
        if (flag(M68K_SR_C)) {                          /* a 6-bit entry */
            moveq(D(0), 6);
            lsr_w(D(2), 1);
        }
        eni_fetch_byte();
        and_w(D(2), 0xF);                               /* repeat count */
        lsr_w(D(1), 4);
        add_w(D(1), M68K.d[1]);
        unsigned mode = lo_w(M68K.d[1]) >> 1;           /* jmp EniDec_Index(pc,d1.w) */
        if (mode == 7) {                                /* EniDec_111 */
            cmp_w(M68K.d[2], 0xF);
            if (flag(M68K_SR_Z)) break;                 /* EniDec_Done */
        } else if (mode >= 4) {
            eni_fetch_inline_value();
        }
        do {
            switch (mode) {
            case 0: case 1:                             /* incremental copy word */
                m68k_wr16(A(1), lo_w(A(2)));
                ccr_logic(lo_w(A(2)), 16);
                A(1) += 2;
                A(2) += 1;
                break;
            case 2: case 3:                             /* literal copy word */
                m68k_wr16(A(1), lo_w(A(4)));
                ccr_logic(lo_w(A(4)), 16);
                A(1) += 2;
                break;
            case 7:                                     /* a new inline value each time */
                eni_fetch_inline_value();
                /* fall through */
            default:
                m68k_wr16(A(1), lo_w(M68K.d[1]));
                ccr_logic(lo_w(M68K.d[1]), 16);
                A(1) += 2;
                if (mode == 5) add_w(D(1), 1);
                else if (mode == 6) sub_w(D(1), 1);
                break;
            }
        } while (dbf(2));
    }
    adda(0, -1);                                        /* EniDec_Done */
    cmp_w(M68K.d[6], 16);
    if (flag(M68K_SR_Z)) adda(0, -1);
    move_w(D(0), A(0));
    lsr_w(D(0), 1);
    if (flag(M68K_SR_C)) adda(0, 1);                    /* even address */
    for (int i = 0; i < 8; i++) M68K.d[i] = saved_d[i];
    for (int i = 0; i < 5; i++) M68K.a[i + 1] = saved_a[i];
}
