/*
 * obj_water.c - Labyrinth's water objects (s1disasm: _incObj/0A LZ Drowning Countdown.asm,
 * 64 LZ Air Bubbles.asm, 1B LZ Water Surface.asm, 08 LZ Water Splash.asm, 65 LZ
 * Waterfalls.asm; FixBugs = 0): the drowning countdown (it counts Sonic's air down, spawns
 * his breath bubbles and the numbers 5-0, and drowns him), the air bubbles and their
 * makers, the water surface, Sonic's splash and the waterfalls. Registers, bus accesses
 * and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
    obY = 0x0C, obVelX = 0x10, obVelY = 0x12, obInertia = 0x14, obPriority = 0x18,
    obActWid = 0x19, obAnim = 0x1C, obStatus = 0x22, obRoutine = 0x24, obAngle = 0x26,
    obSubtype = 0x28,
    drown_restarttime = 0x2C, drown_origX = 0x30, drown_displaytime = 0x32, drown_type = 0x33,
    drown_extrabubbles = 0x34, drown_extrabubflag = 0x36, drown_numtime = 0x38,
    drown_delaytime = 0x3A, obHeight = 0x16, obWidth = 0x17, obFrame = 0x1A, obTimeFrame = 0x1E,
    bub_inhalable = 0x2E, bub_origX = 0x30, bub_time = 0x32, bub_timebase = 0x33,
    bub_minicount = 0x34, bub_bubbleflag = 0x36, bub_randomtime = 0x38, bub_typelist = 0x3C,
    surf_origX = 0x30, surf_freeze = 0x32, jumping = 0x3C, locktime = 0x3E,
};

#define F_NOBGSCROLL  0xFFF744u
#define V_WATERPOS1   0xFFF646u
#define F_WTUNNELMODE 0xFFF7C7u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static void andi_m16(uint32_t a, uint16_t m) { wr16_flags(a, m68k_rd16(a) & m); }

static void animate(void) { M68K.a[1] = S1_Ani_Drown; abi_AnimateSprite(); }

/* Drown_ShowNumber: a number bubble that has risen long enough stops on screen. */
static void show_number(uint32_t a0)
{
    if (!tst16(a0 + drown_numtime)) return;
    sub_m16(a0 + drown_numtime, 1);
    if (!flag(M68K_SR_Z)) return;
    ccr_cmp(m68k_rd8(a0 + obAnim), 7, 8);
    if (!flag(M68K_SR_C)) return;
    wr16_flags(a0 + drown_numtime, 15);
    clr16(a0 + obVelY);
    wr8_flags(a0 + obRender, 0x80);                     /* screen-positioned */
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), m68k_rd16(S1_v_screenposx));
    add_w(D(0), 0x80);
    wr16_flags(a0 + obX, M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + obY));
    sub_w(D(0), m68k_rd16(S1_v_screenposy));
    add_w(D(0), 0x80);
    wr16_flags(a0 + obScreenY, M68K.d[0]);
    wr8_flags(a0 + obRoutine, 0x0C);
}

static void drown_display(uint32_t a0)
{
    show_number(a0);
    animate();
    abi_DisplaySprite();
}

static void display_or_delete(uint32_t a0)
{
    if (tst8(a0 + obRender) & 0x80) abi_DisplaySprite();
    else abi_DeleteObject();
}

static void chk_water(uint32_t a0)                     /* Drown_ChkWater */
{
    move_w(D(0), m68k_rd16(V_WATERPOS1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (!flag(M68K_SR_C)) {                             /* at the surface: it pops */
        wr8_flags(a0 + obRoutine, 6);
        addi_m8(a0 + obAnim, 7);
        ccr_cmp(m68k_rd8(a0 + obAnim), FIX(0x0E, 0x0D), 8);   /* FixBugs = 0: either way */
        if (s1_fixbugs && m68k_rd8(a0 + obAnim) >= 0x0E) wr8_flags(a0 + obAnim, 0x0D);   /* MOD(fixbugs) */
        drown_display(a0);
        return;
    }
    if (tst8(F_WTUNNELMODE)) add_m16(a0 + drown_origX, 4);   /* .wobble */
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_m8(a0 + obAngle, 1);
    and_w(D(0), 0x7F);
    M68K.a[1] = S1_Drown_WobbleData;
    move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[0])));
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + drown_origX));
    wr16_flags(a0 + obX, M68K.d[0]);
    show_number(a0);
    abi_SpeedToPos();
    display_or_delete(a0);
}

/* Drown_Countdown: one second of air a second underwater; the warnings, the drowning
 * music, the number bubbles' schedule, then the drowning. */
static void bubble_dec(uint32_t a0)                    /* .decrementExtraBubbles */
{
    subi_m8(a0 + drown_extrabubbles, 1);
    if (!flag(M68K_SR_N)) return;
    clr16(a0 + drown_extrabubflag);
}

static bool number_bubble(uint32_t a0, uint32_t a1)    /* bset #6; bne: once a countdown step */
{
    if (bset_m8(a0 + drown_extrabubflag, 6)) return false;
    wr8_flags(a1 + obSubtype, M68K.d[2]);
    wr16_flags(a1 + drown_numtime, 28);
    return true;
}

static void spawn_extra_bubbles(uint32_t a0)
{
    abi_RandomNumber();
    and_w(D(0), 0x0F);
    wr16_flags(a0 + drown_delaytime, M68K.d[0]);
    abi_FindFreeObj();
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = M68K.a[1];
    wr8_flags(a1 + obID, 0x0A);                         /* id_DrownCount */
    wr16_flags(a1 + obX, m68k_rd16(S1_v_player + obX));
    moveq(D(0), 6);
    if (btst(m68k_rd8(S1_v_player + obStatus), 0)) {    /* facing left: the other side */
        neg_w(D(0));
        wr8_flags(a1 + obAngle, 0x40);
    }
    add_m16(a1 + obX, lo_w(M68K.d[0]));                 /* .noflip */
    wr16_flags(a1 + obY, m68k_rd16(S1_v_player + obY));
    wr8_flags(a1 + obSubtype, 6);
    if (tst16(a0 + drown_restarttime)) {                /* drowning: a stream from his mouth */
        andi_m16(a0 + drown_delaytime, 7);
        add_m16(a0 + drown_delaytime, 0);
        move_w(D(0), m68k_rd16(S1_v_player + obY));
        sub_w(D(0), 12);
        wr16_flags(a1 + obY, M68K.d[0]);
        abi_RandomNumber();
        wr8_flags(a1 + obAngle, M68K.d[0]);
        move_w(D(0), m68k_rd16(S1_v_framecount));
        and_b(D(0), 3);
        if (flag(M68K_SR_Z)) wr8_flags(a1 + obSubtype, 0x0E);
        bubble_dec(a0);
        return;
    }
    if (btst(m68k_rd8(a0 + drown_extrabubflag), 7)) {   /* .checkNumberBubble */
        move_w(D(2), m68k_rd16(S1_v_air));
        lsr_w(D(2), 1);
        abi_RandomNumber();
        and_w(D(0), 3);
        if (flag(M68K_SR_Z) && !number_bubble(a0, a1)) { bubble_dec(a0); return; }
        if (!tst8(a0 + drown_extrabubbles)) number_bubble(a0, a1);   /* .secondTry */
    }
    bubble_dec(a0);
}

static void check_spawn(uint32_t a0)                   /* .checkSpawnExtraBubbles */
{
    if (!tst16(a0 + drown_extrabubflag)) return;
    sub_m16(a0 + drown_delaytime, 1);
    if (!flag(M68K_SR_N)) return;
    spawn_extra_bubbles(a0);
}

static void countdown(uint32_t a0)
{
    if (tst16(a0 + drown_restarttime)) {                /* .sonicIsDrowning */
        sub_m16(a0 + drown_restarttime, 1);
        if (flag(M68K_SR_Z)) { wr8_flags(S1_v_player + obRoutine, 6); return; }
        uint32_t saved = M68K.a[0];                     /* .sinking: move.l a0,-(sp) */
        M68K.a[0] = sext_w(S1_v_player & 0xFFFF);
        abi_SpeedToPos();
        add_m16(M68K.a[0] + obVelY, 0x10);
        M68K.a[0] = saved;
        check_spawn(a0);
        return;
    }
    ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
    if (!flag(M68K_SR_C)) return;                       /* dying */
    if (!btst(m68k_rd8(S1_v_player + obStatus), 6)) return;   /* not underwater */
    sub_m16(a0 + drown_numtime, 1);
    if (!flag(M68K_SR_N)) { check_spawn(a0); return; }
    wr16_flags(a0 + drown_numtime, 60 - 1);             /* a second has passed */
    wr16_flags(a0 + drown_extrabubflag, 1);
    abi_RandomNumber();
    and_w(D(0), 1);
    wr8_flags(a0 + drown_extrabubbles, M68K.d[0]);
    move_w(D(0), m68k_rd16(S1_v_air));
    bool warn = false;
    cmp_w(M68K.d[0], 25);
    if (flag(M68K_SR_Z)) warn = true;
    else { cmp_w(M68K.d[0], 20); if (flag(M68K_SR_Z)) warn = true;
           else { cmp_w(M68K.d[0], 15); if (flag(M68K_SR_Z)) warn = true; } }
    if (warn) {
        move_w(D(0), 0xC2);                             /* sfx_Warning */
        abi_QueueSound2();
    } else {
        cmp_w(M68K.d[0], 12);
        if (flag(M68K_SR_C) || flag(M68K_SR_Z)) {       /* 12 seconds or less */
            if (flag(M68K_SR_Z)) {
                move_w(D(0), 0x92);                     /* bgm_Drowning */
                abi_QueueSound1();
            }
            subi_m8(a0 + drown_displaytime, 1);         /* .countdown */
            if (flag(M68K_SR_N)) {
                wr8_flags(a0 + drown_displaytime, m68k_rd8(a0 + drown_type));
                bset_m8(a0 + drown_extrabubflag, 7);    /* a number bubble this second */
            }
        }
    }
    sub_m16(S1_v_air, 1);                               /* .reduceAir */
    if (!flag(M68K_SR_C)) { spawn_extra_bubbles(a0); return; }
    abi_ResumeMusic();                                  /* out of air: drowned */
    wr8_flags(S1_f_playerctrl, 0x81);
    move_w(D(0), 0xB2);                                 /* sfx_Drown */
    abi_QueueSound2();
    wr8_flags(a0 + drown_extrabubbles, 10);
    wr16_flags(a0 + drown_extrabubflag, 1);
    wr16_flags(a0 + drown_restarttime, 2 * 60);
    uint32_t saved = M68K.a[0];                         /* move.l a0,-(sp) */
    uint32_t p = sext_w(S1_v_player & 0xFFFF);
    M68K.a[0] = p;
    call_routine(S1_Sonic_ResetOnFloor);
    wr8_flags(p + obAnim, 0x17);                        /* id_Drown */
    bset_m8(p + obStatus, 1);
    bset_m8(p + obGfx, 7);                              /* in front of everything */
    wr16_flags(p + obVelY, 0);
    wr16_flags(p + obVelX, 0);
    wr16_flags(p + obInertia, 0);
    wr8_flags(F_NOBGSCROLL, 1);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): Sonic_Control, timer off */
        wr8_flags(p + obRoutine, 2);
        wr8_flags(S1_f_timecount, 0);
    }
    M68K.a[0] = saved;
}

void obj_DrownCount(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Drown_Index, obRoutine);
    if (t == S1_Drown_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Bub);
        wr16_flags(a0 + obGfx, 0x8348);                 /* ArtTile_LZ_Bubbles | Tile_Prio */
        wr8_flags(a0 + obRender, 0x84);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 1);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        if (flag(M68K_SR_N)) {                          /* the countdown itself */
            addi_m8(a0 + obRoutine, 8);
            if (!s1_fixbugs) {                          /* MOD(fixbugs) */
            wr32_flags(a0 + obMap, S1_Map_UnusedFace);  /* FixBugs = 0 */
            wr16_flags(a0 + obGfx, 0x0440);             /* ArtTile_LZ_UnusedFace */
            }
            and_w(D(0), 0x7F);
            wr8_flags(a0 + drown_type, M68K.d[0]);
            countdown(a0);
            return;
        }
        wr8_flags(a0 + obAnim, M68K.d[0]);              /* .numberBubble */
        wr16_flags(a0 + drown_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + obVelY, 0xFF78);                /* -$88 */
        t = S1_Drown_Animate;
    }
    if (t == S1_Drown_Animate) { animate(); chk_water(a0); }
    else if (t == S1_Drown_ChkWater) chk_water(a0);
    else if (t == S1_Drown_Display) drown_display(a0);
    else if (t == S1_Drown_Delete) abi_DeleteObject();
    else if (t == S1_Drown_Countdown) countdown(a0);
    else if (t == S1_Drown_AirLeft) {
        ccr_cmp(m68k_rd16(S1_v_air), 12, 16);
        if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) { abi_DeleteObject(); return; }
        sub_m16(a0 + drown_numtime, 1);
        if (flag(M68K_SR_Z)) {
            wr8_flags(a0 + obRoutine, 0x0E);
            addi_m8(a0 + obAnim, 7);
            drown_display(a0);
            return;
        }
        animate();                                      /* .display */
        display_or_delete(a0);
    } else jump_routine(t);
}

/* ---- Air bubbles ($64): a bubble rises and wobbles; a big one gives Sonic air; a maker
 * spawns them in bursts --------------------------------------------------------------- */
static bool bub_chk_sonic(uint32_t a0)                 /* Bub_ChkSonic: d0 = 1 if touched */
{
    bool hit = false;
    if (!(tst8(S1_f_playerctrl) & 0x80)) {
        uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
        M68K.a[1] = a1;
        move_w(D(0), m68k_rd16(a1 + obX));
        move_w(D(1), m68k_rd16(a0 + obX));
        sub_w(D(1), 16);
        cmp_w(M68K.d[1], M68K.d[0]);
        if (flag(M68K_SR_C)) {
            add_w(D(1), 16 * 2);
            cmp_w(M68K.d[1], M68K.d[0]);
            if (!flag(M68K_SR_C)) {
                move_w(D(0), m68k_rd16(a1 + obY));
                move_w(D(1), m68k_rd16(a0 + obY));
                cmp_w(M68K.d[1], M68K.d[0]);
                if (flag(M68K_SR_C)) {
                    add_w(D(1), 16);
                    cmp_w(M68K.d[1], M68K.d[0]);
                    hit = !flag(M68K_SR_C);
                }
            }
        }
    }
    moveq(D(0), hit ? 1 : 0);
    return hit;
}

static void bub_bursting(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Bub;
    abi_AnimateSprite();
    display_or_delete(a0);
}

static void bub_burst(uint32_t a0)                     /* .burst */
{
    wr8_flags(a0 + obRoutine, 6);
    addi_m8(a0 + obAnim, 3);
    bub_bursting(a0);
}

static void bub_chk_water(uint32_t a0)
{
    move_w(D(0), m68k_rd16(V_WATERPOS1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (!flag(M68K_SR_C)) { bub_burst(a0); return; }    /* at the surface */
    move_b(D(0), m68k_rd8(a0 + obAngle));               /* .wobble */
    addi_m8(a0 + obAngle, 1);
    and_w(D(0), 0x7F);
    M68K.a[1] = S1_Drown_WobbleData;
    move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[0])));
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + bub_origX));
    wr16_flags(a0 + obX, M68K.d[0]);
    if (tst8(a0 + bub_inhalable) && (!s1_fixbugs || !m68k_rd16(S1_v_debuguse))   /* MOD(fixbugs) */
        && bub_chk_sonic(a0)) {   /* FixBugs = 0: even in debug */
        abi_ResumeMusic();
        move_w(D(0), 0xAD);                             /* sfx_Bubble */
        abi_QueueSound2();
        uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
        M68K.a[1] = a1;
        clr16(a1 + obVelX);
        clr16(a1 + obVelY);
        clr16(a1 + obInertia);
        wr8_flags(a1 + obAnim, 0x15);                   /* id_GetAir */
        wr16_flags(a1 + locktime, 35);
        wr8_flags(a1 + jumping, 0);
        bclr_m8(a1 + obStatus, 5);
        bclr_m8(a1 + obStatus, 4);
        if (btst(m68k_rd8(a1 + obStatus), 2)) {         /* rolling: stand up */
            bclr_m8(a1 + obStatus, 2);
            wr8_flags(a1 + obHeight, 0x13);
            wr8_flags(a1 + obWidth, 9);
            sub_m16(a1 + obY, 5);
        }
        bub_burst(a0);
        return;
    }
    abi_SpeedToPos();                                   /* .display */
    display_or_delete(a0);
}

static void bub_inflate(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Bub;
    abi_AnimateSprite();
    ccr_cmp(m68k_rd8(a0 + obFrame), 6, 8);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + bub_inhalable, 1);   /* full size: breathable */
    bub_chk_water(a0);
}

static void bub_maker_display(uint32_t a0)             /* .display */
{
    if (s1_out_of_range(a0)) { abi_DeleteObject(); return; }
    move_w(D(0), m68k_rd16(V_WATERPOS1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (flag(M68K_SR_C)) abi_DisplaySprite();           /* only under water */
}

static void bub_maker_animate(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Bub;
    abi_AnimateSprite();
    bub_maker_display(a0);
}

static bool bub_big(uint32_t a1, uint32_t a0)          /* bset #6; bne: one big bubble a burst */
{
    if (bset_m8(a0 + bub_bubbleflag, 6)) return false;
    wr8_flags(a1 + obSubtype, 2);
    return true;
}

static void bub_spawn(uint32_t a0)                     /* .spawnBubble */
{
    abi_RandomNumber();
    and_w(D(0), 0x1F);
    wr16_flags(a0 + bub_randomtime, M68K.d[0]);
    abi_FindFreeObj();
    if (flag(M68K_SR_Z)) {
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x64);                     /* id_Bubble */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        abi_RandomNumber();
        and_w(D(0), 0x0F);
        sub_w(D(0), 8);
        add_m16(a1 + obX, lo_w(M68K.d[0]));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + bub_minicount));
        M68K.a[2] = m68k_rd32(a0 + bub_typelist);
        wr8_flags(a1 + obSubtype, m68k_rd8(M68K.a[2] + sext_w(M68K.d[0])));
        if (btst(m68k_rd8(a0 + bub_bubbleflag), 7)) {   /* this burst may have a big one */
            abi_RandomNumber();
            and_w(D(0), 3);
            bool reset = false;
            if (flag(M68K_SR_Z) && !bub_big(a1, a0)) reset = true;
            if (!reset && !tst8(a0 + bub_minicount)) bub_big(a1, a0);   /* .chkFallback */
        }
    }
    subi_m8(a0 + bub_minicount, 1);                     /* .chkReset */
    if (flag(M68K_SR_N)) {                              /* the burst is over */
        abi_RandomNumber();
        and_w(D(0), 0x7F);
        add_w(D(0), 0x80);
        add_m16(a0 + bub_randomtime, lo_w(M68K.d[0]));
        clr16(a0 + bub_bubbleflag);
    }
    bub_maker_animate(a0);
}

static void bub_maker(uint32_t a0)
{
    if (tst16(a0 + bub_bubbleflag)) {                   /* .waitForBubble */
        sub_m16(a0 + bub_randomtime, 1);
        if (!flag(M68K_SR_N)) { bub_maker_animate(a0); return; }
        bub_spawn(a0);
        return;
    }
    move_w(D(0), m68k_rd16(V_WATERPOS1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (!flag(M68K_SR_C)) { bub_maker_display(a0); return; }   /* above the water */
    if (!(tst8(a0 + obRender) & 0x80)) { bub_maker_display(a0); return; }
    sub_m16(a0 + bub_randomtime, 1);
    if (!flag(M68K_SR_N)) { bub_maker_animate(a0); return; }
    wr16_flags(a0 + bub_bubbleflag, 1);                 /* a new burst */
    do {                                                /* .tryAgain: 0-5 bubbles */
        abi_RandomNumber();
        move_w(D(1), M68K.d[0]);
        and_w(D(0), 7);
        cmp_w(M68K.d[0], 6);
    } while (!flag(M68K_SR_C));
    wr8_flags(a0 + bub_minicount, M68K.d[0]);
    and_w(D(1), 0x0C);
    M68K.a[1] = S1_Bub_BblTypes + sext_w(M68K.d[1]);
    wr32_flags(a0 + bub_typelist, M68K.a[1]);
    subi_m8(a0 + bub_time, 1);
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + bub_time, m68k_rd8(a0 + bub_timebase));
        bset_m8(a0 + bub_bubbleflag, 7);
    }
    bub_spawn(a0);                                      /* .goSpawn */
}

void obj_Bubble(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Bub_Index, obRoutine);
    if (t == S1_Bub_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Bub);
        wr16_flags(a0 + obGfx, 0x8348);
        wr8_flags(a0 + obRender, 0x84);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 1);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        if (flag(M68K_SR_N)) {                          /* a bubble maker */
            addi_m8(a0 + obRoutine, 8);
            and_w(D(0), 0x7F);
            wr8_flags(a0 + bub_time, M68K.d[0]);
            wr8_flags(a0 + bub_timebase, M68K.d[0]);
            wr8_flags(a0 + obAnim, 6);
            bub_maker(a0);
            return;
        }
        wr8_flags(a0 + obAnim, M68K.d[0]);              /* .bubble */
        wr16_flags(a0 + bub_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + obVelY, 0xFF78);
        abi_RandomNumber();
        wr8_flags(a0 + obAngle, M68K.d[0]);
        bub_inflate(a0);
    } else if (t == S1_Bub_Inflate) bub_inflate(a0);
    else if (t == S1_Bub_ChkWater) bub_chk_water(a0);
    else if (t == S1_Bub_Bursting) bub_bursting(a0);
    else if (t == S1_Bub_BurstDelete) abi_DeleteObject();
    else if (t == S1_Bub_BubbleMaker) bub_maker(a0);
    else jump_routine(t);
}

/* ---- Water surface ($1B): it follows the camera in 32 px steps and alternates two
 * positions every frame; it freezes while the game is paused --------------------------- */
void obj_WaterSurface(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Surf_Index, obRoutine);
    if (t == S1_Surf_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Surf);
        wr16_flags(a0 + obGfx, 0xC300);                 /* ArtTile_LZ_Water_Surface | Tile_Pal3 | Tile_Prio */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 256 / 2);
        wr16_flags(a0 + surf_origX, m68k_rd16(a0 + obX));
        t = S1_Surf_Action;
    }
    if (t != S1_Surf_Action) { jump_routine(t); return; }
    move_w(D(1), m68k_rd16(S1_v_screenposx));
    and_w(D(1), 0xFFE0);
    add_w(D(1), m68k_rd16(a0 + surf_origX));
    if (btst(m68k_rd8(0xFFFE05u), 0)) add_w(D(1), 0x20);   /* v_framebyte: odd frames */
    wr16_flags(a0 + obX, M68K.d[1]);                    /* .setX */
    move_w(D(1), m68k_rd16(V_WATERPOS1));
    wr16_flags(a0 + obY, M68K.d[1]);
    bool animate_it = true;
    if (tst8(a0 + surf_freeze)) {                       /* .gamePaused */
        uint16_t p = m68k_rd16(S1_f_pause);
        tst_w(p);
        if (p) animate_it = false;
        else {
            wr8_flags(a0 + surf_freeze, 0);
            subi_m8(a0 + obFrame, 3);
        }
    } else if (btst(m68k_rd8(S1_v_jpadpress1), 7)) {    /* Start: the pause frames */
        addi_m8(a0 + obFrame, 3);
        wr8_flags(a0 + surf_freeze, 1);
        animate_it = false;
    }
    if (animate_it) {                                   /* .animate */
        subi_m8(a0 + obTimeFrame, 1);
        if (flag(M68K_SR_N)) {
            wr8_flags(a0 + obTimeFrame, 8 - 1);
            addi_m8(a0 + obFrame, 1);
            ccr_cmp(m68k_rd8(a0 + obFrame), 3, 8);
            if (!flag(M68K_SR_C)) wr8_flags(a0 + obFrame, 0);
        }
    }
    abi_DisplaySprite();                                /* .display */
}

/* ---- Splash ($08): where Sonic entered or left the water --------------------------------- */
void obj_Splash(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Spla_Index, obRoutine);
    if (t == S1_Spla_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Splash);
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr16_flags(a0 + obGfx, 0x4259);                 /* ArtTile_LZ_Splash | Tile_Pal3 */
        wr16_flags(a0 + obX, m68k_rd16(S1_v_player + obX));
        t = S1_Spla_Display;
    }
    if (t == S1_Spla_Display) {
        wr16_flags(a0 + obY, m68k_rd16(V_WATERPOS1));
        M68K.a[1] = S1_Ani_Splash;
        abi_AnimateSprite();
        abi_DisplaySprite();
    } else if (t == S1_Spla_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* ---- Waterfalls ($65): pieces of waterfall; one rides the water's surface, one hides
 * behind the wall LZ 3's switch opens ------------------------------------------------- */
static void wfall_animate(void)
{
    M68K.a[1] = S1_Ani_WFall;
    abi_AnimateSprite();
    abi_RememberState();                                /* WFall_Display */
}

void obj_Waterfall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_WFall_Index, obRoutine);
    if (t == S1_WFall_Main) {
        addi_m8(a0 + obRoutine, 4);
        wr32_flags(a0 + obMap, S1_Map_WFall);
        wr16_flags(a0 + obGfx, 0x4259);
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 48 / 2);
        wr8_flags(a0 + obPriority, 1);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        if (flag(M68K_SR_N)) bset_m8(a0 + obGfx, 7);
        and_b(D(0), 0x0F);                              /* .setFrame */
        wr8_flags(a0 + obFrame, M68K.d[0]);
        cmp_b(M68K.d[0], 9);
        if (!flag(M68K_SR_Z)) { abi_RememberState(); return; }
        m68k_clr8(a0 + obPriority); ccr_logic(0, 8);    /* the animated piece */
        subi_m8(a0 + obRoutine, 2);
        if (btst(m68k_rd8(a0 + obSubtype), 6)) wr8_flags(a0 + obRoutine, 6);
        if (btst(m68k_rd8(a0 + obSubtype), 5)) wr8_flags(a0 + obRoutine, 8);   /* .chkHidden */
        wfall_animate();
    } else if (t == S1_WFall_Animate) wfall_animate();
    else if (t == S1_WFall_Display) abi_RememberState();
    else if (t == S1_WFall_OnWater) {
        move_w(D(0), m68k_rd16(V_WATERPOS1));
        sub_w(D(0), 16);
        wr16_flags(a0 + obY, M68K.d[0]);
        wfall_animate();
    } else if (t == S1_WFall_Priority) {
        bclr_m8(a0 + obGfx, 7);
        ccr_cmp(m68k_rd8(0xFFA506u), 7, 8);             /* the wall opened (DLE_LZ3) */
        if (flag(M68K_SR_Z)) bset_m8(a0 + obGfx, 7);
        wfall_animate();
    } else jump_routine(t);
}
