/*
 * animate.c - AnimateSprite, ChkObjectVisible, ChkPartiallyVisible (s1disasm:
 * _incObj/sub AnimateSprite.asm, sub ChkObjectVisible.asm; FixBugs = 0).
 * Bus accesses, registers and flags match the originals one for one.
 */
#include "sonic1.h"
#include "ccr.h"

enum {
    obRender = 0x01, obX = 0x08, obY = 0x0C, obActWid = 0x19, obFrame = 0x1A,
    obAniFrame = 0x1B, obAnim = 0x1C, obPrevAni = 0x1D, obTimeFrame = 0x1E, obStatus = 0x22,
    obRoutine = 0x24, ob2ndRout = 0x25,
};
#define FLIP_BITS 0x03u /* status_xflip | status_yflip == sprite_xflip | sprite_yflip */

/* addq.b #n,<mem> / subq.b #n,<mem>: read, write back, all flags. Returns the new value. */
static uint8_t addq_mem8(uint32_t a, uint8_t n)
{
    uint8_t v = m68k_rd8(a);
    m68k_wr8(a, (uint8_t)(v + n));
    ccr_add(v, n, 8);
    return (uint8_t)(v + n);
}

static uint8_t subq_mem8(uint32_t a, uint8_t n)
{
    uint8_t v = m68k_rd8(a);
    m68k_wr8(a, (uint8_t)(v - n));
    ccr_sub(v, n, 8);
    return (uint8_t)(v - n);
}

/* addq.b #1,d0: returns the new low byte. */
static uint8_t addq_d0b(void)
{
    uint8_t b = (uint8_t)M68K.d[0];
    M68K.d[0] = set_b(M68K.d[0], (uint8_t)(b + 1));
    ccr_add(b, 1, 8);
    return (uint8_t)(b + 1);
}

/* d1.w as an index register: (a1,d1.w) */
static uint32_t idx_d1(void) { return sext_w(M68K.d[1] & 0xFFFF); }

/* ---- AnimateSprite: a0 = object, a1 = its animation script table ------------------- */

static void set_frame_and_flip_flags(uint32_t a0)
{
    uint8_t v = (uint8_t)M68K.d[0];
    M68K.d[1] = set_b(M68K.d[1], v);                          /* move.b d0,d1           */
    M68K.d[0] = set_b(M68K.d[0], v & 0x1F);                   /* andi.b #$1F,d0         */
    m68k_wr8(a0 + obFrame, v & 0x1F);                         /* move.b d0,obFrame(a0)  */
    uint8_t status = m68k_rd8(a0 + obStatus);                 /* move.b obStatus(a0),d0 */
    M68K.d[0] = set_b(M68K.d[0], status);
    uint8_t d1 = (uint8_t)((v << 3) | (v >> 5));              /* rol.b #3,d1            */
    d1 = (uint8_t)((d1 ^ status) & FLIP_BITS);                /* eor.b d0,d1; andi.b #3 */
    M68K.d[1] = set_b(M68K.d[1], d1);
    uint8_t r = m68k_rd8(a0 + obRender);                      /* andi.b #~3,obRender(a0) */
    m68k_wr8(a0 + obRender, (uint8_t)(r & ~FLIP_BITS));
    r = m68k_rd8(a0 + obRender);                              /* or.b d1,obRender(a0)   */
    m68k_wr8(a0 + obRender, (uint8_t)(r | d1));
    (void)addq_mem8(a0 + obAniFrame, 1);                      /* addq.b #1,obAniFrame(a0) */
}

void abi_AnimateSprite(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t anim = m68k_rd8(a0 + obAnim);
    M68K.d[0] = anim;                                         /* moveq #0,d0; move.b    */
    uint8_t prev = m68k_rd8(a0 + obPrevAni);                  /* cmp.b obPrevAni(a0),d0 */
    ccr_cmp(anim, prev, 8);
    if (anim != prev) {
        m68k_wr8(a0 + obPrevAni, anim);
        m68k_wr8(a0 + obAniFrame, 0);
        m68k_wr8(a0 + obTimeFrame, 0);
    }
    if ((int8_t)subq_mem8(a0 + obTimeFrame, 1) >= 0) return; /* subq.b #1; bpl Anim_Wait */

    /* Anim_LoadNextFrame */
    M68K.d[0] = set_w(M68K.d[0], (M68K.d[0] * 2) & 0xFFFF);  /* add.w d0,d0            */
    M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + sext_w(M68K.d[0] & 0xFFFF))); /* adda.w (a1,d0.w),a1 */
    uint32_t a1 = M68K.a[1];
    m68k_wr8(a0 + obTimeFrame, m68k_rd8(a1));                 /* move.b (a1),obTimeFrame(a0) */
    M68K.d[1] = m68k_rd8(a0 + obAniFrame);                    /* moveq #0,d1; move.b    */
    uint8_t v = m68k_rd8(a1 + 1 + idx_d1());                  /* move.b 1(a1,d1.w),d0   */
    M68K.d[0] = set_b(M68K.d[0], v);
    if (!(v & 0x80)) {                                        /* bmi.s Anim_End_FF      */
        set_frame_and_flip_flags(a0);
        return;
    }

    if (addq_d0b() == 0) {                                    /* $FF: restart           */
        m68k_wr8(a0 + obAniFrame, 0);
        M68K.d[0] = set_b(M68K.d[0], m68k_rd8(a1 + 1));
        set_frame_and_flip_flags(a0);
        return;
    }
    if (addq_d0b() == 0) {                                    /* $FE n: go back n frames */
        uint8_t n = m68k_rd8(a1 + 2 + idx_d1());
        M68K.d[0] = set_b(M68K.d[0], n);
        uint8_t af = m68k_rd8(a0 + obAniFrame);               /* sub.b d0,obAniFrame(a0) */
        m68k_wr8(a0 + obAniFrame, (uint8_t)(af - n));
        M68K.d[1] = set_b(M68K.d[1], (uint8_t)((uint8_t)M68K.d[1] - n)); /* sub.b d0,d1 */
        M68K.d[0] = set_b(M68K.d[0], m68k_rd8(a1 + 1 + idx_d1()));
        set_frame_and_flip_flags(a0);
        return;
    }
    if (addq_d0b() == 0)                                      /* $FD a: change animation */
        m68k_wr8(a0 + obAnim, m68k_rd8(a1 + 2 + idx_d1()));
    if (addq_d0b() == 0)                                      /* $FC: next routine      */
        (void)addq_mem8(a0 + obRoutine, 2);
    if (addq_d0b() == 0) {                                    /* $FB: reset, clear 2nd routine */
        m68k_wr8(a0 + obAniFrame, 0);
        m68k_clr8(a0 + ob2ndRout);
    }
    if (addq_d0b() == 0)                                      /* $FA: next 2nd routine  */
        (void)addq_mem8(a0 + ob2ndRout, 2);
}

/* ---- ChkObjectVisible / ChkPartiallyVisible: d0 = 0 on screen, 1 off screen -------- */

/* sub.w (v_screenpos?).w,dN on the low word of a register; returns the result. */
static uint16_t sub_screen(uint32_t *reg, uint32_t screen_var)
{
    uint16_t v = (uint16_t)*reg, s = m68k_rd16(screen_var);
    ccr_sub(v, s, 16);
    *reg = set_w(*reg, (uint16_t)(v - s));
    return (uint16_t)(v - s);
}

static void result(bool offscreen)
{
    M68K.d[0] = offscreen ? 1 : 0;                            /* moveq #0/#1,d0 */
    ccr_logic(M68K.d[0], 32);
}

/* The Y half, shared by both (FixBugs = 0: no height for ChkPartiallyVisible). */
static bool y_offscreen(uint32_t a0)
{
    M68K.d[1] = set_w(M68K.d[1], m68k_rd16(a0 + obY));       /* move.w obY(a0),d1      */
    int16_t dy = (int16_t)sub_screen(&M68K.d[1], S1_v_screenposy);
    return dy < 0 || dy >= 224;                               /* bmi / cmpi.w #224; bge */
}

void abi_ChkObjectVisible(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.d[0] = set_w(M68K.d[0], m68k_rd16(a0 + obX));       /* move.w obX(a0),d0      */
    int16_t dx = (int16_t)sub_screen(&M68K.d[0], S1_v_screenposx);
    if (dx < 0 || dx >= 320) { result(true); return; }        /* bmi / cmpi.w #320; bge */
    result(y_offscreen(a0));
}

void abi_ChkPartiallyVisible(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t w = m68k_rd8(a0 + obActWid);
    M68K.d[1] = w;                                            /* moveq #0,d1; move.b    */
    M68K.d[0] = set_w(M68K.d[0], m68k_rd16(a0 + obX));
    uint16_t d0 = sub_screen(&M68K.d[0], S1_v_screenposx);
    ccr_add(d0, w, 16);                                       /* add.w d1,d0            */
    d0 = (uint16_t)(d0 + w);
    M68K.d[0] = set_w(M68K.d[0], d0);
    if (d0 & 0x8000) { result(true); return; }                /* bmi                    */
    M68K.d[1] = (uint32_t)w * 2;                              /* add.w d1,d1            */
    ccr_sub(d0, w * 2u, 16);                                  /* sub.w d1,d0            */
    d0 = (uint16_t)(d0 - w * 2u);
    M68K.d[0] = set_w(M68K.d[0], d0);
    if ((int16_t)d0 >= 320) { result(true); return; }         /* cmpi.w #320,d0; bge    */
    if (s1_fixbugs) {                                         /* MOD(fixbugs): with the height, */
        uint8_t h = m68k_rd8(a0 + 0x16);                      /* as the disassembly has it */
        M68K.d[1] = h;                                        /* (it compares d1 with 224) */
        M68K.d[0] = set_w(M68K.d[0], m68k_rd16(a0 + obY));
        uint16_t y = (uint16_t)(sub_screen(&M68K.d[0], S1_v_screenposy) + h);
        M68K.d[0] = set_w(M68K.d[0], y);
        if (y & 0x8000) { result(true); return; }
        M68K.d[1] = (uint32_t)h * 2;
        M68K.d[0] = set_w(M68K.d[0], (uint16_t)(y - h * 2u));
        result((int16_t)(h * 2) >= 224);
        return;
    }
    result(y_offscreen(a0));
}
