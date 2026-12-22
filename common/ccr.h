/* ccr.h - condition codes as the 68000 sets them, for ABI wrappers whose callers test flags. */
#ifndef COMMON_CCR_H
#define COMMON_CCR_H

#include "nativemd/machine.h"

static inline uint32_t sz_mask(unsigned bits) { return bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1; }
static inline uint32_t sz_msb(unsigned bits)  { return 1u << (bits - 1); }

static inline void ccr_set(uint16_t flag, bool on)
{
    if (on) M68K.sr |= flag;
    else M68K.sr &= (uint16_t)~flag;
}

/* MOVE, TST, AND, OR, MOVEQ...: N and Z from the value, V and C cleared, X kept. */
static inline void ccr_logic(uint32_t v, unsigned bits)
{
    ccr_set(M68K_SR_N, (v & sz_msb(bits)) != 0);
    ccr_set(M68K_SR_Z, (v & sz_mask(bits)) == 0);
    ccr_set(M68K_SR_V, false);
    ccr_set(M68K_SR_C, false);
}

/* CMP (dst - src): N Z V C, X kept. */
static inline void ccr_cmp(uint32_t dst, uint32_t src, unsigned bits)
{
    uint32_t m = sz_mask(bits), r = (dst - src) & m;
    dst &= m;
    src &= m;
    ccr_set(M68K_SR_N, (r & sz_msb(bits)) != 0);
    ccr_set(M68K_SR_Z, r == 0);
    ccr_set(M68K_SR_V, (((dst ^ src) & (dst ^ r)) & sz_msb(bits)) != 0);
    ccr_set(M68K_SR_C, src > dst);
}

/* SUB / SUBQ / SUBI: CMP plus X = C. */
static inline void ccr_sub(uint32_t dst, uint32_t src, unsigned bits)
{
    ccr_cmp(dst, src, bits);
    ccr_set(M68K_SR_X, (M68K.sr & M68K_SR_C) != 0);
}

/* ADD / ADDQ / ADDI: N Z V C and X = C. */
static inline void ccr_add(uint32_t dst, uint32_t src, unsigned bits)
{
    uint32_t m = sz_mask(bits), r = (dst + src) & m;
    dst &= m;
    src &= m;
    ccr_set(M68K_SR_N, (r & sz_msb(bits)) != 0);
    ccr_set(M68K_SR_Z, r == 0);
    ccr_set(M68K_SR_V, ((~(dst ^ src) & (dst ^ r)) & sz_msb(bits)) != 0);
    ccr_set(M68K_SR_C, r < dst);
    ccr_set(M68K_SR_X, r < dst);
}

/* Low word / byte of a register, keeping the rest (".w" / ".b" operations). */
static inline uint32_t set_w(uint32_t reg, uint32_t w) { return (reg & 0xFFFF0000u) | (w & 0xFFFFu); }
static inline uint32_t set_b(uint32_t reg, uint32_t b) { return (reg & 0xFFFFFF00u) | (b & 0xFFu); }
/* Sign-extended word, as ADDA.W / LEA (xxx).w produce. */
static inline uint32_t sext_w(uint32_t w) { return (uint32_t)(int32_t)(int16_t)(uint16_t)w; }

#endif
