/*
 * ops.h - single 68000 instructions on registers and memory, with the flags they set.
 * For routines whose register and flag results are all visible to callers (collision),
 * where writing each instruction is clearer than working out which flags survive.
 * Sizes: _b / _w operate on the low byte / word and keep the rest of the register.
 */
#ifndef COMMON_OPS_H
#define COMMON_OPS_H

#include "ccr.h"

static inline uint16_t lo_w(uint32_t r) { return (uint16_t)r; }
static inline uint8_t  lo_b(uint32_t r) { return (uint8_t)r; }

/* MOVE.W / MOVE.B / ANDI.W / EXT.W / NOT.W: logic flags. */
static inline void move_w(uint32_t *d, uint32_t v) { *d = set_w(*d, v); ccr_logic(v, 16); }
static inline void move_b(uint32_t *d, uint32_t v) { *d = set_b(*d, v); ccr_logic(v, 8); }
static inline void moveq(uint32_t *d, int8_t v)    { *d = (uint32_t)(int32_t)v; ccr_logic(*d, 32); }
static inline void and_w(uint32_t *d, uint16_t m)  { move_w(d, *d & m); }
static inline void ext_w(uint32_t *d)              { move_w(d, (uint16_t)(int16_t)(int8_t)lo_b(*d)); }
static inline void not_w(uint32_t *d)              { move_w(d, (uint16_t)~*d); }
static inline void tst_w(uint32_t v)               { ccr_logic(v, 16); }

/* ADD.W / SUB.W / ADDQ / SUBQ / ADDI / SUBI to a data register. */
static inline void add_w(uint32_t *d, uint32_t s) { ccr_add(lo_w(*d), lo_w(s), 16); *d = set_w(*d, lo_w(*d) + lo_w(s)); }
static inline void sub_w(uint32_t *d, uint32_t s) { ccr_sub(lo_w(*d), lo_w(s), 16); *d = set_w(*d, lo_w(*d) - lo_w(s)); }
static inline void sub_b(uint32_t *d, uint32_t s) { ccr_sub(lo_b(*d), lo_b(s), 8); *d = set_b(*d, lo_b(*d) - lo_b(s)); }
static inline void cmp_w(uint32_t d, uint32_t s)  { ccr_cmp(lo_w(d), lo_w(s), 16); }
static inline void cmp_b(uint32_t d, uint32_t s)  { ccr_cmp(lo_b(d), lo_b(s), 8); }
static inline void neg_w(uint32_t *d)             { ccr_sub(0, lo_w(*d), 16); *d = set_w(*d, (uint16_t)(0u - lo_w(*d))); }

/* LSR.W / LSL.W #n (1..8): X = C = last bit out, V = 0. ROR.W #n: C = last bit out, X kept. */
static inline void lsr_w(uint32_t *d, unsigned n)
{
    uint16_t v = lo_w(*d), r = (uint16_t)(v >> n);
    move_w(d, r);
    bool c = (v >> (n - 1)) & 1;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
static inline void lsl_w(uint32_t *d, unsigned n)
{
    uint16_t v = lo_w(*d), r = (uint16_t)(v << n);
    move_w(d, r);
    bool c = (v >> (16 - n)) & 1;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
static inline void ror_w(uint32_t *d, unsigned n)
{
    uint16_t v = lo_w(*d), r = (uint16_t)((v >> n) | (v << (16 - n)));
    move_w(d, r);
    ccr_set(M68K_SR_C, (r & 0x8000) != 0);
}

/* LSR.B #n / ASR.W #n (1..8): X = C = last bit out, V = 0. */
static inline void lsr_b(uint32_t *d, unsigned n)
{
    uint8_t v = lo_b(*d);
    move_b(d, (uint8_t)(v >> n));
    bool c = (v >> (n - 1)) & 1;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
static inline void asr_w(uint32_t *d, unsigned n)
{
    int16_t v = (int16_t)lo_w(*d);
    move_w(d, (uint16_t)(v >> n));
    bool c = ((uint16_t)v >> (n - 1)) & 1;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
/* ASL.W Dn,Dm: count = Dn mod 64. V = the sign bit changed during the shift; X = C = last
 * bit out (count 0: C = 0, X kept). */
static inline void asl_w_reg(uint32_t *d, uint32_t count_reg)
{
    unsigned n = count_reg & 63;
    uint16_t v = lo_w(*d);
    bool c = false, vf = false;
    for (unsigned i = 0; i < n; i++) {
        uint16_t r = (uint16_t)(v << 1);
        c = (v & 0x8000) != 0;
        if ((r ^ v) & 0x8000) vf = true;
        v = r;
    }
    move_w(d, v);
    ccr_set(M68K_SR_V, vf);
    ccr_set(M68K_SR_C, c);
    if (n) ccr_set(M68K_SR_X, c);
}
/* SWAP: N from bit 31, Z from the whole register, V = C = 0. */
static inline void swap_l(uint32_t *d) { *d = (*d << 16) | (*d >> 16); ccr_logic(*d, 32); }
static inline void add_b(uint32_t *d, uint32_t s) { ccr_add(lo_b(*d), lo_b(s), 8); *d = set_b(*d, lo_b(*d) + lo_b(s)); }
static inline void addi_b(uint32_t *d, uint8_t s) { add_b(d, s); }
static inline void and_b(uint32_t *d, uint8_t m)  { move_b(d, *d & m); }

/* Long-word forms. */
static inline void ext_l(uint32_t *d) { *d = (uint32_t)(int32_t)(int16_t)lo_w(*d); ccr_logic(*d, 32); }
static inline void add_l(uint32_t *d, uint32_t s) { ccr_add(*d, s, 32); *d += s; }
static inline void eor_w(uint32_t *d, uint16_t m) { move_w(d, lo_w(*d) ^ m); }
static inline void sub_l(uint32_t *d, uint32_t s) { ccr_sub(*d, s, 32); *d -= s; }
static inline void asl_l(uint32_t *d, unsigned n)   /* ASL.L #n (1..8) */
{
    uint32_t v = *d;
    bool c = false, vf = false;
    for (unsigned i = 0; i < n; i++) {
        uint32_t r = v << 1;
        c = (v & 0x80000000u) != 0;
        if ((r ^ v) & 0x80000000u) vf = true;
        v = r;
    }
    *d = v;
    ccr_logic(v, 32);
    ccr_set(M68K_SR_V, vf);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}

/* LSL.L #n (1..8): V cleared. */
static inline void lsl_l(uint32_t *d, unsigned n)
{
    uint32_t v = *d;
    bool c = (v >> (32 - n)) & 1;
    *d = v << n;
    ccr_logic(*d, 32);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}

/* LSR.L #n (1..8): V cleared. */
static inline void lsr_l(uint32_t *d, unsigned n)
{
    uint32_t v = *d;
    bool c = (v >> (n - 1)) & 1;
    *d = v >> n;
    ccr_logic(*d, 32);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}

/* LSL.B #n / ROL.W #n (1..8). ROL: C = last bit rotated (into bit 0), X kept. */
static inline void lsl_b(uint32_t *d, unsigned n)
{
    uint8_t v = lo_b(*d);
    move_b(d, (uint8_t)(v << n));
    bool c = (v >> (8 - n)) & 1;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
static inline void rol_w(uint32_t *d, unsigned n)
{
    uint16_t v = lo_w(*d), r = (uint16_t)((v << n) | (v >> (16 - n)));
    move_w(d, r);
    ccr_set(M68K_SR_C, r & 1);
}

/* MULS.W #imm,Dn: 32-bit product of the low words; N Z, V = C = 0. ASR.L #n (1..8). */
static inline void muls_w(uint32_t *d, int16_t m)
{
    *d = (uint32_t)((int32_t)(int16_t)lo_w(*d) * m);
    ccr_logic(*d, 32);
}
static inline void asr_l(uint32_t *d, unsigned n)
{
    uint32_t v = *d;
    *d = (uint32_t)((int32_t)v >> n);
    ccr_logic(*d, 32);
    bool c = (v >> (n - 1)) & 1;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}

/* BTST: Z only. */
static inline bool btst(uint32_t v, unsigned bit)
{
    bool set = (v >> bit) & 1;
    ccr_set(M68K_SR_Z, !set);
    return set;
}

/* NEG.B / ADDI.B / SUBI.B on memory: read, then write. */
static inline void neg_m8(uint32_t a)
{
    uint8_t v = m68k_rd8(a);
    ccr_sub(0, v, 8);
    m68k_wr8(a, (uint8_t)(0u - v));
}
static inline void addi_m8(uint32_t a, uint8_t s)
{
    uint8_t v = m68k_rd8(a);
    ccr_add(v, s, 8);
    m68k_wr8(a, (uint8_t)(v + s));
}
static inline void subi_m8(uint32_t a, uint8_t s)
{
    uint8_t v = m68k_rd8(a);
    ccr_sub(v, s, 8);
    m68k_wr8(a, (uint8_t)(v - s));
}

/* ADD.W Dn,(ea) / SUBQ.W / NEG.W / ADDQ.B / SUBQ.B on memory; BCHG #n,(ea): Z = old bit. */
static inline void add_m16(uint32_t a, uint16_t s)
{
    uint16_t v = m68k_rd16(a);
    ccr_add(v, s, 16);
    m68k_wr16(a, (uint16_t)(v + s));
}
static inline void sub_m16(uint32_t a, uint16_t s)
{
    uint16_t v = m68k_rd16(a);
    ccr_sub(v, s, 16);
    m68k_wr16(a, (uint16_t)(v - s));
}
static inline void neg_m16(uint32_t a)
{
    uint16_t v = m68k_rd16(a);
    ccr_sub(0, v, 16);
    m68k_wr16(a, (uint16_t)(0u - v));
}
static inline bool bchg_m8(uint32_t a, unsigned bit)
{
    uint8_t v = m68k_rd8(a);
    bool old = (v >> bit) & 1;
    ccr_set(M68K_SR_Z, !old);
    m68k_wr8(a, (uint8_t)(v ^ (1u << bit)));
    return old;
}
static inline bool bset_m8(uint32_t a, unsigned bit)
{
    uint8_t v = m68k_rd8(a);
    bool old = (v >> bit) & 1;
    ccr_set(M68K_SR_Z, !old);
    m68k_wr8(a, (uint8_t)(v | (1u << bit)));
    return old;
}
static inline bool bclr_m8(uint32_t a, unsigned bit)
{
    uint8_t v = m68k_rd8(a);
    bool old = (v >> bit) & 1;
    ccr_set(M68K_SR_Z, !old);
    m68k_wr8(a, (uint8_t)(v & ~(1u << bit)));
    return old;
}
static inline void ori_m8(uint32_t a, uint8_t m)
{
    uint8_t v = (uint8_t)(m68k_rd8(a) | m);
    ccr_logic(v, 8);
    m68k_wr8(a, v);
}
/* ASR.W (ea): one bit, memory. X = C = bit 0, V = 0. */
static inline void asr_m16(uint32_t a)
{
    uint16_t v = m68k_rd16(a), r = (uint16_t)((int16_t)v >> 1);
    ccr_logic(r, 16);
    ccr_set(M68K_SR_C, v & 1);
    ccr_set(M68K_SR_X, v & 1);
    m68k_wr16(a, r);
}

#endif
