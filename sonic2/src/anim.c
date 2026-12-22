/*
 * anim.c - Sonic 2's player animations and DPLCs (s2disasm Sonic_Animate, Tails_Animate,
 * LoadSonicDynPLC, LoadTailsDynPLC, LoadTailsTailsDynPLC; REV01, fixBugs = 0).
 *
 * The script engine (start, delay, next frame, the $FF / $FE / $FD commands) is the same
 * code twice in the ROM; here it is written once. The special scripts (first byte negative)
 * differ: Sonic has walk/run (and Super Sonic's), roll and push, where a script $FD and
 * below counts the delay down twice; Tails counts down once before them, has a third speed
 * for running and, for $FD and below, the tails' frame from the direction of a2's speed
 * (Obj05 calls Tails_Animate_Part2 with its own table).
 *
 * The bsr's into the engine push a return address the C does not write (as everywhere
 * else in the C). Every address and immediate
 * checked against the ROM's bytes (nmd-disasm 1B350-1B618, 1B848-1B89C, 1CDC4-1D038,
 * 1D184-1D200).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Super_Sonic_flag    W(0xFE19)
#define Vint_runcount_lo    W(0xFE05)
#define Sonic_LastLoadedDPLC W(0xF766)
#define Tails_LastLoadedDPLC W(0xF7DE)
#define TailsTails_LastLoadedDPLC W(0xF7DF)

#define QueueDMATransfer    0x00144Eu
#define SonicAniData        0x01B618u
#define SuperSonicAniData   0x01B7C6u
#define SonAni_Walk         0x01B65Cu
#define SonAni_Run          0x01B666u
#define SonAni_Roll         0x01B670u
#define SonAni_Roll2        0x01B67Au
#define SonAni_Push         0x01B684u
#define SupSonAni_Walk      0x01B806u
#define SupSonAni_Run       0x01B810u
#define SupSonAni_Push      0x01B81Au
#define TailsAniData        0x01D038u
#define TailsAni_Walk       0x01D07Au
#define TailsAni_Run        0x01D084u
#define TailsAni_Roll       0x01D08Eu
#define TailsAni_Roll2      0x01D093u
#define TailsAni_Push       0x01D098u
#define TailsAni_HaulAss    0x01D176u
#define Obj05Ani_Directional  0x01D2E8u
#define DPLC_Sonic          0x0714E0u
#define DPLC_Tails          0x07446Cu
#define ArtUnc_Sonic        0x050000u
#define ArtUnc_Tails        0x064320u

enum { o_render_flags = 0x01, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14,
       o_mapping_frame = 0x1A, o_anim_frame = 0x1B, o_anim = 0x1C, o_prev_anim = 0x1D,
       o_anim_frame_duration = 0x1E, o_status = 0x22, o_angle = 0x26, o_flip_angle = 0x27,
       o_flip_turned = 0x29, o_status2 = 0x2B };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v) { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static uint8_t tst_m8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static void andi_m8(uint32_t a, uint8_t m)
{
    uint8_t v = (uint8_t)(m68k_rd8(a) & m);
    ccr_logic(v, 8);
    m68k_wr8(a, v);
}
static void or_m8(uint32_t a, uint32_t d) { ori_m8(a, lo_b(d)); }
static void sub_m8(uint32_t a, uint32_t d) { subi_m8(a, lo_b(d)); }
static void add_m8(uint32_t a, uint32_t d) { addi_m8(a, lo_b(d)); }
static void cmpi_m8(uint32_t a, uint8_t s) { ccr_cmp(m68k_rd8(a), s, 8); }
static void not_b(uint32_t *d) { move_b(d, (uint8_t)~lo_b(*d)); }
static void eor_b(uint32_t *d, uint32_t s) { move_b(d, lo_b(*d) ^ lo_b(s)); }
static void subq_b(uint32_t *d, uint8_t s) { sub_b(d, s); }
static void lea(int n, uint32_t a) { A[n] = a; }
/* move.b disp(a1,d1.w),d0 */
static void rd_script(int disp)
{
    move_b(D(0), m68k_rd8(A[1] + (uint32_t)disp + (uint32_t)(int32_t)(int16_t)lo_w(M68K.d[1])));
}

/* divu.w #imm,d0: quotient low, remainder high; N Z from the quotient, V = C = 0 (no
 * overflow: d0 < $100 here). */
static void divu_w(uint32_t *d, uint16_t s)
{
    uint32_t q = *d / s, r = *d % s;
    *d = (r << 16) | (q & 0xFFFF);
    ccr_logic(q & 0xFFFF, 16);
}

/* move.b status(a0),d1; andi.b #1,d1; andi.b #$fc,render_flags(a0); or.b d1,render_flags(a0) */
static void face_status(uint32_t a0)
{
    move_b(D(1), m68k_rd8(a0 + o_status));
    and_b(D(1), 1);
    andi_m8(a0 + o_render_flags, 0xFC);
    or_m8(a0 + o_render_flags, M68K.d[1]);
}

/* SAnim_Do2 / TAnim_Do2 to SAnim_End: the next byte of the script at a1. */
static void anim_do2(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    rd_script(1);
    cmp_b(M68K.d[0], 0xF0);
    if (!flag(M68K_SR_C)) {
        addi_b(D(0), 1);                                   /* $FF: back to the start */
        if (flag(M68K_SR_Z)) {
            wr8_flags(a0 + o_anim_frame, 0);
            move_b(D(0), m68k_rd8(A[1] + 1));
        } else {
            addi_b(D(0), 1);                               /* $FE: back n frames */
            if (!flag(M68K_SR_Z)) {
                addi_b(D(0), 1);                           /* $FD: change animation */
                if (flag(M68K_SR_Z))
                    wr8_flags(a0 + o_anim,
                              m68k_rd8(A[1] + 2 + (uint32_t)(int32_t)(int16_t)lo_w(M68K.d[1])));
                return;
            }
            rd_script(2);
            sub_m8(a0 + o_anim_frame, M68K.d[0]);
            sub_b(D(1), M68K.d[0]);
            rd_script(1);
        }
    }
    wr8_flags(a0 + o_mapping_frame, M68K.d[0]);             /* SAnim_Next */
    addi_m8(a0 + o_anim_frame, 1);
}

/* From moveq #0,d0 to the script's first byte in d0; false for a special script. */
static bool anim_start(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    cmp_b(M68K.d[0], m68k_rd8(a0 + o_prev_anim));
    if (!flag(M68K_SR_Z)) {
        wr8_flags(a0 + o_prev_anim, M68K.d[0]);
        wr8_flags(a0 + o_anim_frame, 0);
        wr8_flags(a0 + o_anim_frame_duration, 0);
        bclr_m8(a0 + o_status, 5);
    }
    add_w(D(0), M68K.d[0]);
    A[1] += (uint32_t)(int32_t)(int16_t)m68k_rd16(A[1] + (uint32_t)(int32_t)(int16_t)lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A[1]));
    return !flag(M68K_SR_N);
}

/* The common script: facing, delay, next byte. */
static void anim_plain(void)
{
    uint32_t a0 = A[0];
    face_status(a0);
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!flag(M68K_SR_N)) return;
    wr8_flags(a0 + o_anim_frame_duration, M68K.d[0]);
    anim_do2();
}

/* From the facing of the walk scripts: angle in d0, d1 = 0, ending at btst #5,status(a0).
 * Returns true when pushing. */
static bool walk_facing(uint32_t a0)
{
    move_b(D(2), m68k_rd8(a0 + o_status));
    and_b(D(2), 1);
    if (flag(M68K_SR_Z)) not_b(D(0));
    addi_b(D(0), 0x10);
    if (flag(M68K_SR_N)) moveq(D(1), 3);
    andi_m8(a0 + o_render_flags, 0xFC);
    eor_b(D(2), M68K.d[1]);
    or_m8(a0 + o_render_flags, M68K.d[2]);
    return !btst(m68k_rd8(a0 + o_status), 5);
}

/* moveq #0,d1; move.b angle(a0),d0; bmi/beq; subq.b #1,d0 */
static void walk_angle(uint32_t a0)
{
    moveq(D(1), 0);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    if (!flag(M68K_SR_N) && !flag(M68K_SR_Z)) subq_b(D(0), 1);
}

/* lsr.b #4,d0; andi.b #6,d0; |inertia| in d2, doubled when status2 bit 7 */
static void walk_speed(uint32_t a0)
{
    lsr_b(D(0), 4);
    and_b(D(0), 6);
    move_w(D(2), m68k_rd16(a0 + o_inertia));
    if (flag(M68K_SR_N)) neg_w(D(2));
    tst_m8(a0 + o_status2);
    if (flag(M68K_SR_N)) add_w(D(2), M68K.d[2]);
}

/* neg.w d2; addi.w #base,d2; bpl; moveq #0,d2; lsr.w #n,d2; move.b d2,anim_frame_duration(a0) */
static void duration(uint32_t a0, uint16_t base, unsigned shift)
{
    neg_w(D(2));
    add_w(D(2), base);
    if (flag(M68K_SR_N)) moveq(D(2), 0);
    lsr_w(D(2), shift);
    wr8_flags(a0 + o_anim_frame_duration, M68K.d[2]);
}

/* The frame of the walk scripts: d3 added to the script's frame; $FF restarts. */
static void walk_frame(uint32_t a0)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    rd_script(1);
    cmp_b(M68K.d[0], 0xFF);
    if (flag(M68K_SR_Z)) {
        wr8_flags(a0 + o_anim_frame, 0);
        move_b(D(0), m68k_rd8(A[1] + 1));
    }
    wr8_flags(a0 + o_mapping_frame, M68K.d[0]);
    add_m8(a0 + o_mapping_frame, M68K.d[3]);
}

/* subq.b #1,anim_frame_duration(a0); bpl; duration from $800; addq.b #1,anim_frame(a0) */
static void walk_delay(uint32_t a0)
{
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!flag(M68K_SR_N)) return;
    duration(a0, 0x800, 8);
    addi_m8(a0 + o_anim_frame, 1);
}

/* SAnim_Tumble / TAnim_Tumble: the flip's frame. */
static void tumble(uint32_t a0, uint8_t base)
{
    move_b(D(0), m68k_rd8(a0 + o_flip_angle));
    moveq(D(1), 0);
    move_b(D(2), m68k_rd8(a0 + o_status));
    and_b(D(2), 1);
    andi_m8(a0 + o_render_flags, 0xFC);
    if (lo_b(M68K.d[2]) == 0) {
        addi_b(D(0), 0x0B);
    } else if (tst_m8(a0 + o_flip_turned)) {
        ori_m8(a0 + o_render_flags, 1);
        addi_b(D(0), 0x0B);
    } else {
        ori_m8(a0 + o_render_flags, 3);
        uint8_t v = lo_b(M68K.d[0]);                        /* neg.b d0 */
        ccr_sub(0, v, 8);
        M68K.d[0] = set_b(M68K.d[0], (uint8_t)(0u - v));
        addi_b(D(0), 0x8F);
    }
    divu_w(D(0), 0x16);
    addi_b(D(0), base);
    wr8_flags(a0 + o_mapping_frame, M68K.d[0]);
    wr8_flags(a0 + o_anim_frame_duration, 0);
}

/* |inertia| in d2 (move.w; bpl; neg.w) */
static void abs_inertia(uint32_t a0)
{
    move_w(D(2), m68k_rd16(a0 + o_inertia));
    if (flag(M68K_SR_N)) neg_w(D(2));
}

/* The roll: script by speed, delay from $400 >> 8. */
static void roll(uint32_t a0, uint32_t slow, uint32_t fast)
{
    abs_inertia(a0);
    lea(1, fast);
    cmp_w(M68K.d[2], 0x600);
    if (flag(M68K_SR_C)) lea(1, slow);
    duration(a0, 0x400, 8);
    face_status(a0);
    anim_do2();
}

/* The push's delay: -|inertia| + $800 >> 6. */
static void push_delay(uint32_t a0)
{
    move_w(D(2), m68k_rd16(a0 + o_inertia));
    if (!flag(M68K_SR_N)) neg_w(D(2));
    add_w(D(2), 0x800);
    if (flag(M68K_SR_N)) moveq(D(2), 0);
    lsr_w(D(2), 6);
    wr8_flags(a0 + o_anim_frame_duration, M68K.d[2]);
}

/* ---- Sonic ---- */

static void sonic_push(uint32_t a0)
{
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!flag(M68K_SR_N)) return;
    push_delay(a0);
    lea(1, SonAni_Push);
    if (tst_m8(Super_Sonic_flag)) lea(1, SupSonAni_Push);
    face_status(a0);
    anim_do2();
}

static void sonic_walk(uint32_t a0)
{
    walk_angle(a0);
    if (!walk_facing(a0)) { sonic_push(a0); return; }
    walk_speed(a0);
    if (!tst_m8(Super_Sonic_flag)) {
        lea(1, SonAni_Run);
        cmp_w(M68K.d[2], 0x600);
        if (flag(M68K_SR_C)) {
            lea(1, SonAni_Walk);
            add_b(D(0), M68K.d[0]);
        }
        add_b(D(0), M68K.d[0]);
        move_b(D(3), M68K.d[0]);
        walk_frame(a0);
    } else {
        lea(1, SupSonAni_Run);                              /* SAnim_Super */
        cmp_w(M68K.d[2], 0x800);
        if (flag(M68K_SR_C)) {
            lea(1, SupSonAni_Walk);
            add_b(D(0), M68K.d[0]);
            add_b(D(0), M68K.d[0]);
        } else {
            lsr_b(D(0), 1);
        }
        move_b(D(3), M68K.d[0]);
        walk_frame(a0);
        move_b(D(1), m68k_rd8(Vint_runcount_lo));
        and_b(D(1), 3);
        if (flag(M68K_SR_Z)) {
            cmpi_m8(a0 + o_mapping_frame, 0xB5);
            if (flag(M68K_SR_C)) addi_m8(a0 + o_mapping_frame, 0x20);
        }
    }
    walk_delay(a0);
}

static void m_Sonic_Animate(void)
{
    uint32_t a0 = A[0];
    lea(1, SonicAniData);
    if (tst_m8(Super_Sonic_flag)) lea(1, SuperSonicAniData);
    if (anim_start()) { anim_plain(); return; }
    addi_b(D(0), 1);                                       /* SAnim_WalkRun */
    if (flag(M68K_SR_Z)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_flip_angle));
        if (!flag(M68K_SR_Z)) { tumble(a0, 0x5F); return; }
        sonic_walk(a0);
        return;
    }
    subi_m8(a0 + o_anim_frame_duration, 1);                /* SAnim_Roll */
    if (!flag(M68K_SR_N)) return;
    addi_b(D(0), 1);
    if (flag(M68K_SR_Z)) { roll(a0, SonAni_Roll, SonAni_Roll2); return; }
    sonic_push(a0);
}

/* ---- Tails ---- */

static void tails_push(uint32_t a0)
{
    push_delay(a0);
    lea(1, TailsAni_Push);
    face_status(a0);
    anim_do2();
}

static void tails_walk(uint32_t a0)
{
    walk_angle(a0);
    if (!walk_facing(a0)) { tails_push(a0); return; }
    walk_speed(a0);
    move_b(D(3), M68K.d[0]);
    add_b(D(3), M68K.d[3]);
    add_b(D(3), M68K.d[3]);
    lea(1, TailsAni_Walk);
    cmp_w(M68K.d[2], 0x600);
    if (!flag(M68K_SR_C)) {
        lea(1, TailsAni_Run);
        move_b(D(1), M68K.d[0]);
        lsr_b(D(1), 1);
        add_b(D(0), M68K.d[1]);
        add_b(D(0), M68K.d[0]);
        move_b(D(3), M68K.d[0]);
        cmp_w(M68K.d[2], 0x700);
        if (!flag(M68K_SR_C)) lea(1, TailsAni_HaulAss);
    }
    duration(a0, 0x800, 8);                                /* TAnim_SpeedSelected */
    anim_do2();
    add_m8(a0 + o_mapping_frame, M68K.d[3]);
}

/* TAnim_GetTailFrame: Obj05's tails point against the speed of the object at a2. */
static void tails_tail_frame(uint32_t a0)
{
    move_w(D(1), m68k_rd16(A[2] + o_x_vel));
    move_w(D(2), m68k_rd16(A[2] + o_y_vel));
    call_routine(S2_CalcAngle);
    moveq(D(1), 0);
    move_b(D(2), m68k_rd8(a0 + o_status));
    and_b(D(2), 1);
    if (flag(M68K_SR_Z)) not_b(D(0));
    else addi_b(D(0), 0x80);
    addi_b(D(0), 0x10);
    if (flag(M68K_SR_N)) moveq(D(1), 3);
    andi_m8(a0 + o_render_flags, 0xFC);
    eor_b(D(2), M68K.d[1]);
    or_m8(a0 + o_render_flags, M68K.d[2]);
    lsr_b(D(0), 3);
    and_b(D(0), 0x0C);
    move_b(D(3), M68K.d[0]);
    lea(1, Obj05Ani_Directional);
    wr8_flags(a0 + o_anim_frame_duration, 3);
    anim_do2();
    add_m8(a0 + o_mapping_frame, M68K.d[3]);
}

static void m_Tails_Animate_Part2(void)
{
    uint32_t a0 = A[0];
    if (anim_start()) { anim_plain(); return; }
    subi_m8(a0 + o_anim_frame_duration, 1);                /* TAnim_WalkRunZoom */
    if (!flag(M68K_SR_N)) return;
    addi_b(D(0), 1);
    if (flag(M68K_SR_Z)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_flip_angle));
        if (!flag(M68K_SR_Z)) { tumble(a0, 0x75); return; }
        tails_walk(a0);
        return;
    }
    addi_b(D(0), 1);                                       /* TAnim_Roll */
    if (flag(M68K_SR_Z)) { roll(a0, TailsAni_Roll, TailsAni_Roll2); return; }
    tails_tail_frame(a0);
}

/* ---- DPLCs ---- */

/* LoadSonicDynPLC_Part2 / LoadTailsDynPLC_Part2: frame in d0. */
static void dplc(uint32_t last, uint32_t table, uint16_t vram, uint32_t art)
{
    cmp_b(M68K.d[0], m68k_rd8(last));
    if (flag(M68K_SR_Z)) return;
    wr8_flags(last, M68K.d[0]);
    lea(2, table);
    add_w(D(0), M68K.d[0]);
    A[2] += (uint32_t)(int32_t)(int16_t)m68k_rd16(A[2] + (uint32_t)(int32_t)(int16_t)lo_w(M68K.d[0]));
    move_w(D(5), m68k_rd16(A[2]));
    A[2] += 2;
    sub_w(D(5), 1);
    if (flag(M68K_SR_N)) return;
    move_w(D(4), vram);
    do {
        moveq(D(1), 0);
        move_w(D(1), m68k_rd16(A[2]));
        A[2] += 2;
        move_w(D(3), M68K.d[1]);
        lsr_w(D(3), 8);
        and_w(D(3), 0xF0);
        add_w(D(3), 0x10);
        and_w(D(1), 0x0FFF);
        lsl_l(D(1), 5);
        add_l(D(1), art);
        move_w(D(2), M68K.d[4]);
        add_w(D(4), M68K.d[3]);
        add_w(D(4), M68K.d[3]);
        call_routine(QueueDMATransfer);
        uint16_t c = (uint16_t)(lo_w(M68K.d[5]) - 1);       /* dbra d5 */
        M68K.d[5] = set_w(M68K.d[5], c);
        if (c == 0xFFFF) break;
    } while (1);
}

static void frame_d0(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mapping_frame));
}

void abi_Sonic_Animate(void)        { m_Sonic_Animate(); }
void abi_Tails_Animate(void)        { A[1] = TailsAniData; m_Tails_Animate_Part2(); }
void abi_Tails_Animate_Part2(void)  { m_Tails_Animate_Part2(); }
static void sonic_dplc(void) { dplc(Sonic_LastLoadedDPLC, DPLC_Sonic, 0xF000, ArtUnc_Sonic); }
void abi_LoadSonicDynPLC_Part2(void) { s2_sonic_sprites_other(); sonic_dplc(); }
void abi_LoadSonicDynPLC(void)      { s2_sonic_sprites_loadgfx(A[0]); frame_d0(); sonic_dplc(); }   /* MOD(sonic-sprites) */
void abi_LoadTailsDynPLC_Part2(void) { dplc(Tails_LastLoadedDPLC, DPLC_Tails, 0xF400, ArtUnc_Tails); }
void abi_LoadTailsTailsDynPLC(void) { frame_d0(); dplc(TailsTails_LastLoadedDPLC, DPLC_Tails, 0xF600, ArtUnc_Tails); }
void abi_LoadTailsDynPLC(void)      { frame_d0(); abi_LoadTailsDynPLC_Part2(); }
