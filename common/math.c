/*
 * math.c - the leaf maths routines Sonic 1 and Sonic 2 share, byte for byte the same 68000
 * code in both ROMs (s1disasm _incObj/sub *.asm; s2disasm s2.asm RandomNumber, CalcSine,
 * CalcAngle), with their tables where each game's game_addrs.h says. Each abi_ function
 * takes its inputs from M68K and leaves its outputs there, exactly as the original's
 * register interface; bus accesses match the original one for one.
 */
#include "game_addrs.h"
#include "maths.h"
#include "ccr.h"

static void set_nz_clear_vc(uint32_t v, unsigned bits)
{
    uint32_t msb = 1u << (bits - 1), mask = bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1;
    M68K.sr &= (uint16_t)~(M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C);
    if (v & msb) M68K.sr |= M68K_SR_N;
    if (!(v & mask)) M68K.sr |= M68K_SR_Z;
}

/* RandomNumber: d0 = next pseudo-random number, d1 = new seed (also in the seed (v_random / RNG_seed)). */
void abi_RandomNumber(void)
{
    uint32_t seed = m68k_rd32(GA_RNG_SEED);
    if (seed == 0) seed = 0x2A6D365Au;
    uint32_t d1 = (seed << 2) + seed;
    d1 = (d1 << 3) + seed;
    uint32_t lo = d1 & 0xFFFF, hi = d1 >> 16;
    uint32_t sum = lo + hi;                      /* add.w d1,d0 (after swap) */
    uint32_t d0 = set_w(seed, sum);
    d1 = ((sum & 0xFFFF) << 16) | lo;            /* move.w d0,d1; swap d1 */
    m68k_wr32(GA_RNG_SEED, d1);
    M68K.d[0] = d0;
    M68K.d[1] = d1;
    /* CCR: X from add.w; N/Z from move.l d1; V/C cleared. */
    M68K.sr &= (uint16_t)~M68K_SR_X;
    if (sum > 0xFFFF) M68K.sr |= M68K_SR_X;
    set_nz_clear_vc(d1, 32);
}

/* CalcSine: d0.b = angle; d0.w = sine, d1.w = cosine (high words kept). */
void abi_CalcSine(void)
{
    uint32_t index = (M68K.d[0] & 0xFF) * 2;
    uint16_t cosine = m68k_rd16(GA_SINE_DATA + index + 0x80);
    uint16_t sine = m68k_rd16(GA_SINE_DATA + index);
    M68K.d[1] = set_w(M68K.d[1], cosine);
    M68K.d[0] = set_w(M68K.d[0], sine);
    M68K.sr &= (uint16_t)~M68K_SR_X;             /* subi.w #$80 never borrows here */
    set_nz_clear_vc(sine, 16);
}

/*
 * CalcAngle: d1.w = x distance, d2.w = y distance; d0 = angle ($00-$FF, $40 if
 * both are 0). d3/d4 are preserved (saved on the stack by the original). CCR as the last
 * instruction that sets it leaves it: X is the last add's carry, or clear.
 */
void abi_CalcAngle(void)
{
    uint16_t x = (uint16_t)M68K.d[1], y = (uint16_t)M68K.d[2];
    if ((x | y) == 0) {                          /* CA_NullAngle: move.w #$40,d0 */
        M68K.d[0] = set_w(M68K.d[0], 0x40);
        ccr_logic(0x40, 16);
        return;
    }
    uint32_t ax = (x & 0x8000) ? (uint16_t)-x : x;
    uint32_t ay = (y & 0x8000) ? (uint16_t)-y : y;
    uint32_t d0;
    if (ay < ax) {                               /* degrees 0-45 */
        uint32_t q = ((ay << 8) / ax) & 0xFFFF;
        d0 = m68k_rd8(GA_ANGLE_DATA + q);
    } else {                                     /* degrees 45-90 */
        uint32_t q = ((ax << 8) / ay) & 0xFFFF;
        d0 = (0x40 - m68k_rd8(GA_ANGLE_DATA + q)) & 0xFF;
    }
    M68K.sr &= (uint16_t)~M68K_SR_X;             /* the shift, or sub.b, never carries */
    if (x & 0x8000) {
        d0 = -d0 & 0xFFFF;
        ccr_add(d0, 0x80, 16);
        d0 = (d0 + 0x80) & 0xFFFF;
    }
    ccr_logic(y, 16);
    if (y & 0x8000) {
        d0 = -d0 & 0xFFFF;
        ccr_add(d0, 0x100, 16);
        d0 = (d0 + 0x100) & 0xFFFF;
    }
    M68K.d[0] = d0;
}
