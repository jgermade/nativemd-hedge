/*
 * items.c - level items (s1disasm: _incObj/41 Springs.asm, 36 Spikes.asm, 26, 2E Monitors and
 * Power-Ups.asm; FixBugs = 0, REV01).
 * Sonic is reached through a1 as SolidObject leaves it (v_player).
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obVelX = 0x10,
       obVelY = 0x12, obInertia = 0x14, obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A,
       obAnim = 0x1C, obPrevAni = 0x1D, obStatus = 0x22, obRoutine = 0x24, obSolid = 0x25,
       obSubtype = 0x28, objoff_30 = 0x30, locktime = 0x3E };
enum { XFLIP = 0, IN_AIR = 1, YFLIP = 1, ROLLING = 2, ON_OBJECT = 3, PUSHING = 5 };

static void move_b_mem(uint32_t a, uint8_t v)  { m68k_wr8(a, v); ccr_logic(v, 8); }
static void move_w_mem(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void clr_b_mem(uint32_t a)              { m68k_clr8(a); ccr_logic(0, 8); }

/* move.w #w,d1; move.w #h,d2; move.w #h2,d3; move.w obX(a0),d4; bsr.w SolidObject */
static void solid(uint32_t a0, uint16_t w, uint16_t h, uint16_t h2)
{
    move_w(D(1), w);
    move_w(D(2), h);
    move_w(D(3), h2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
}

/* ---- Springs (object $41) ------------------------------------------------------------ */

#define SPRING_POW    objoff_30
#define SFX_SPRING    0xCC
#define ID_SPRING_ANI 0x10   /* Sonic's "bouncing" animation */

static void spring_sound_and_animate(void)
{
    move_w(D(0), SFX_SPRING);
    abi_QueueSound2();
    M68K.a[1] = S1_Ani_Spring;               /* Spring_Ani*: the script advances the routine */
    abi_AnimateSprite();
}

static void spring_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);              /* Spring_Up */
    m68k_wr32(a0 + obMap, S1_Map_Spring);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Spring_Horizontal);
    ori_m8(a0 + obRender, 4);                /* sprite_cam_field */
    m68k_wr8(a0 + obActWid, 32 / 2);
    move_b_mem(a0 + obPriority, 4);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    if (btst(M68K.d[0], 4)) {                /* sideways */
        m68k_wr8(a0 + obRoutine, 8);
        m68k_wr8(a0 + obAnim, 1);
        m68k_wr8(a0 + obFrame, 3);
        m68k_wr16(a0 + obGfx, S1_ArtTile_Spring_Vertical);
        move_b_mem(a0 + obActWid, 16 / 2);
    }
    if (btst(M68K.d[0], 5)) {                /* downwards */
        move_b_mem(a0 + obRoutine, 0x0E);
        bset_m8(a0 + obStatus, YFLIP);
    }
    if (btst(M68K.d[0], 1))                  /* yellow: palette line 2 */
        bset_m8(a0 + obGfx, 5);
    and_w(D(0), 0xF);
    uint16_t pow = m68k_rd16(S1_Spring_Powers + lo_w(M68K.d[0]));
    move_w_mem(a0 + SPRING_POW, pow);
}

static void spring_up(uint32_t a0)
{
    solid(a0, 32 / 2 + 11, 16 / 2, 32 / 2);
    uint8_t s = m68k_rd8(a0 + obSolid);
    ccr_logic(s, 8);
    if (!s) return;                          /* Sonic is not on top */
    uint32_t a1 = M68K.a[1];
    addi_m8(a0 + obRoutine, 2);              /* Spring_AniUp */
    add_m16(a1 + obY, 8);                    /* into the spring */
    move_w_mem(a1 + obVelY, m68k_rd16(a0 + SPRING_POW));
    bset_m8(a1 + obStatus, IN_AIR);
    bclr_m8(a1 + obStatus, ON_OBJECT);
    m68k_wr8(a1 + obAnim, ID_SPRING_ANI);
    m68k_wr8(a1 + obRoutine, 2);             /* Sonic_Control */
    bclr_m8(a0 + obStatus, ON_OBJECT);
    clr_b_mem(a0 + obSolid);
    spring_sound_and_animate();
}

static void spring_lr(uint32_t a0)
{
    solid(a0, 16 / 2 + 11, 28 / 2, 30 / 2);
    uint8_t r = m68k_rd8(a0 + obRoutine);
    cmp_b(r, 2);
    if (r == 2) move_b_mem(a0 + obRoutine, 8);  /* SolidObject's ExitPlatform-like reset */
    if (!btst(m68k_rd8(a0 + obStatus), PUSHING)) return;
    uint32_t a1 = M68K.a[1];
    addi_m8(a0 + obRoutine, 2);              /* Spring_AniLR */
    move_w_mem(a1 + obVelX, m68k_rd16(a0 + SPRING_POW));
    add_m16(a1 + obX, 8);
    if (!btst(m68k_rd8(a0 + obStatus), XFLIP)) {  /* facing left */
        sub_m16(a1 + obX, 8 + 8);
        neg_m16(a1 + obVelX);
    }
    m68k_wr16(a1 + locktime, 15);            /* no D-Pad for 15 frames */
    move_w_mem(a1 + obInertia, m68k_rd16(a1 + obVelX));
    bchg_m8(a1 + obStatus, XFLIP);
    if (!btst(m68k_rd8(a1 + obStatus), ROLLING)) move_b_mem(a1 + obAnim, 0); /* id_Walk */
    bclr_m8(a0 + obStatus, PUSHING);
    bclr_m8(a1 + obStatus, PUSHING);
    spring_sound_and_animate();
}

static void spring_down(uint32_t a0)
{
    solid(a0, 32 / 2 + 11, 16 / 2, 32 / 2);
    uint8_t r = m68k_rd8(a0 + obRoutine);
    cmp_b(r, 2);
    if (r == 2) move_b_mem(a0 + obRoutine, 0x0E);
    uint8_t s = m68k_rd8(a0 + obSolid);
    ccr_logic(s, 8);
    if (s) return;                           /* standing on it: no bounce */
    tst_w(M68K.d[4]);
    if (!(lo_w(M68K.d[4]) & 0x8000)) return; /* not touched from below */
    uint32_t a1 = M68K.a[1];
    addi_m8(a0 + obRoutine, 2);              /* Spring_AniDown */
    sub_m16(a1 + obY, 8);
    m68k_wr16(a1 + obVelY, m68k_rd16(a0 + SPRING_POW));
    neg_m16(a1 + obVelY);                    /* downwards */
    bset_m8(a1 + obStatus, IN_AIR);
    bclr_m8(a1 + obStatus, ON_OBJECT);
    m68k_wr8(a1 + obRoutine, 2);
    bclr_m8(a0 + obStatus, ON_OBJECT);
    clr_b_mem(a0 + obSolid);
    spring_sound_and_animate();
}

static void spring_reset(uint32_t a0, uint8_t prev)
{
    move_b_mem(a0 + obPrevAni, prev);        /* restart the animation */
    subi_m8(a0 + obRoutine, 4);              /* back to Spring_Up / LR / Down */
}

void obj_Springs(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Spring_Index, obRoutine);  /* jsr Spring_Index(pc,d1.w) */
    switch (t) {
    case S1_Spring_Main:      spring_main(a0); break;
    case S1_Spring_Up:        spring_up(a0); break;
    case S1_Spring_LR:        spring_lr(a0); break;
    case S1_Spring_Down:      spring_down(a0); break;
    case S1_Spring_AniUp:
    case S1_Spring_AniLR:
    case S1_Spring_AniDown:   M68K.a[1] = S1_Ani_Spring; abi_AnimateSprite(); break;
    case S1_Spring_ResetUp:   spring_reset(a0, 1); break;
    case S1_Spring_ResetLR:   spring_reset(a0, 2); break;
    case S1_Spring_ResetDown: spring_reset(a0, 1); break;
    default:                  call_routine(t); break;
    }
    s1_display_chkdel(s1_out_of_range, a0);  /* FixBugs = 0: displayed, then maybe deleted */
}

/* ---- Spikes (object $36) ------------------------------------------------------------- */

enum { spikes_origX = 0x30, spikes_origY = 0x32, spikes_move_pos = 0x34,
       spikes_move_direction = 0x36, spikes_move_delay = 0x38 };
#define SFX_SPIKESMOVE 0xB6

static void spikes_wait_and_move(uint32_t a0)
{
    uint16_t delay = m68k_rd16(a0 + spikes_move_delay);
    tst_w(delay);
    if (delay != 0) {
        sub_m16(a0 + spikes_move_delay, 1);
        if (!(M68K.sr & M68K_SR_Z)) return;  /* still waiting */
        uint8_t render = m68k_rd8(a0 + obRender);
        ccr_logic(render, 8);
        if (!(render & 0x80)) return;        /* off screen: no sound */
        move_w(D(0), SFX_SPIKESMOVE);
        abi_QueueSound2();
        return;
    }
    uint16_t dir = m68k_rd16(a0 + spikes_move_direction);
    tst_w(dir);
    if (dir != 0) {                          /* moving in */
        sub_m16(a0 + spikes_move_pos, 0x800);
        if (!(M68K.sr & M68K_SR_C)) return;  /* bhs: still moving */
        m68k_wr16(a0 + spikes_move_pos, 0);
        m68k_wr16(a0 + spikes_move_direction, 0);
        move_w_mem(a0 + spikes_move_delay, 60);
        return;
    }
    add_m16(a0 + spikes_move_pos, 0x800);    /* moving out */
    uint16_t pos = m68k_rd16(a0 + spikes_move_pos);
    cmp_w(pos, 0x2000);
    if (pos < 0x2000) return;
    m68k_wr16(a0 + spikes_move_pos, 0x2000);
    m68k_wr16(a0 + spikes_move_direction, 1);
    move_w_mem(a0 + spikes_move_delay, 60);
}

static void spikes_move(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    add_w(D(0), M68K.d[0]);
    uint16_t off = m68k_rd16(S1_Spik_TypeIndex + sext_w(lo_w(M68K.d[0])));
    move_w(D(1), off);
    uint32_t t = (S1_Spik_TypeIndex + sext_w(off)) & 0xFFFFFF;  /* jmp Spik_TypeIndex(pc,d1.w) */
    if (t == S1_Spikes_Type0) return;        /* static */
    if (t != S1_Spikes_Type1 && t != S1_Spikes_Type2) { call_routine(t); return; }
    bool vertical = t == S1_Spikes_Type1;
    spikes_wait_and_move(a0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + spikes_move_pos));  /* whole pixels of the delta */
    add_w(D(0), m68k_rd16(a0 + (vertical ? spikes_origY : spikes_origX)));
    move_w_mem(a0 + (vertical ? obY : obX), lo_w(M68K.d[0]));
}

/* Spikes_Hurt: Sonic takes damage unless invincible or already hurt / dying. */
static void spikes_hurt(uint32_t a0)
{
    uint8_t inv = m68k_rd8(S1_v_invinc);
    ccr_logic(inv, 8);
    if (inv) return;
    if (s1_fixbugs && m68k_rd16(S1_v_player + 0x30)) return;   /* MOD(fixbugs): flashing */
    ccr_logic(a0, 32);                       /* move.l a0,-(sp): kept in C (stack not traced) */
    M68K.a[2] = a0;                          /* HurtSonic's input: the object that hurts */
    uint32_t sonic = M68K.a[0] = sext_w(S1_v_player & 0xFFFF);
    uint8_t r = m68k_rd8(sonic + obRoutine);
    cmp_b(r, 4);
    if (r < 4) {
        M68K.d[3] = m68k_rd32(sonic + obY);  /* move.l obY(a0),d3 */
        ccr_logic(M68K.d[3], 32);
        move_w(D(0), m68k_rd16(sonic + obVelY));
        ext_l(D(0));
        asl_l(D(0), 8);
        sub_l(D(3), M68K.d[0]);              /* undo this frame's fall (FixBugs = 0: the spike bug) */
        m68k_wr32(sonic + obY, M68K.d[3]);
        ccr_logic(M68K.d[3], 32);
        call_routine(S1_HurtSonic);
    }
    M68K.a[0] = a0;                          /* movea.l (sp)+,a0 */
}

static void spikes_display(uint32_t a0)
{
    if (s1_fixbugs) {                        /* MOD(fixbugs): deleted or displayed, not both */
        if (s1_out_of_range_pos(a0 + spikes_origX)) abi_DeleteObject();
        else abi_DisplaySprite();
        return;
    }
    abi_DisplaySprite();                     /* Spikes_Display (FixBugs = 0) */
    if (s1_out_of_range_pos(a0 + spikes_origX)) abi_DeleteObject();
}

static void spikes_solid(uint32_t a0)
{
    spikes_move(a0);
    move_w(D(2), 8 / 2);
    uint8_t frame = m68k_rd8(a0 + obFrame);
    cmp_b(frame, 5);
    bool sideways = frame == 5;
    if (!sideways) {
        frame = m68k_rd8(a0 + obFrame);
        cmp_b(frame, 1);
        if (frame == 1) { sideways = true; move_w(D(2), 40 / 2); }
    }
    if (sideways) {
        move_w(D(1), 32 / 2 + 11);
        move_w(D(3), lo_w(M68K.d[2]));
        add_w(D(3), 1);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
        if (s1_fixbugs) {                    /* MOD(fixbugs): only the pointy side hurts */
            if ((int16_t)lo_w(M68K.d[4]) > 0) {
                move_w(D(0), m68k_rd16(S1_v_player + obX));
                sub_w(D(0), m68k_rd16(a0 + obX));
                if (btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
                tst_w(M68K.d[0]);
                if ((int16_t)lo_w(M68K.d[0]) <= 0) spikes_hurt(a0);
            }
        } else
        if (!btst(m68k_rd8(a0 + obStatus), ON_OBJECT)) {   /* standing on top: harmless */
            cmp_w(M68K.d[4], 1);
            if (lo_w(M68K.d[4]) == 1) spikes_hurt(a0);     /* touched from the side */
        }
    } else {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);                     /* sonic_solid_width */
        move_w(D(2), 32 / 2);
        move_w(D(3), 32 / 2 + 1);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
        if (s1_fixbugs) {                    /* MOD(fixbugs): only the pointy end hurts */
            if (btst(m68k_rd8(a0 + obStatus), ON_OBJECT) || (int16_t)lo_w(M68K.d[4]) < 0) {
                move_w(D(0), m68k_rd16(S1_v_player + obY));
                sub_w(D(0), m68k_rd16(a0 + obY));
                if (btst(m68k_rd8(a0 + obStatus), 1)) neg_w(D(0));
                tst_w(M68K.d[0]);
                if ((int16_t)lo_w(M68K.d[0]) <= 0) spikes_hurt(a0);
            }
        } else
        if (btst(m68k_rd8(a0 + obStatus), ON_OBJECT)) spikes_hurt(a0);
        else {
            tst_w(M68K.d[4]);
            if (lo_w(M68K.d[4]) & 0x8000) spikes_hurt(a0); /* top / bottom collision */
        }
    }
    spikes_display(a0);
}

static void spikes_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    m68k_wr32(a0 + obMap, S1_Map_Spike);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Spikes);
    ori_m8(a0 + obRender, 4);
    move_b_mem(a0 + obPriority, 4);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    uint8_t sub = m68k_rd8(a0 + obSubtype);  /* andi.b #$F,obSubtype(a0): movement type */
    m68k_wr8(a0 + obSubtype, sub & 0xF);
    ccr_logic(sub & 0xF, 8);
    and_w(D(0), 0xF0);
    M68K.a[1] = S1_Spikes_Config;
    lsr_w(D(0), 3);                          /* two bytes per configuration */
    M68K.a[1] += sext_w(lo_w(M68K.d[0]));
    uint8_t f = m68k_rd8(M68K.a[1]++);
    move_b_mem(a0 + obFrame, f);
    uint8_t w = m68k_rd8(M68K.a[1]++);
    move_b_mem(a0 + obActWid, w);
    move_w_mem(a0 + spikes_origX, m68k_rd16(a0 + obX));
    move_w_mem(a0 + spikes_origY, m68k_rd16(a0 + obY));
    spikes_solid(a0);
}

void obj_Spikes(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Spikes_Index, obRoutine);
    if (t == S1_Spikes_Main) spikes_main(a0);
    else if (t == S1_Spikes_Solid) spikes_solid(a0);
    else jump_routine(t);
}

/* ---- Monitors (object $26) and their contents (object $2E) ------------------------------- */

enum { obHeight = 0x16, obWidth = 0x17, obTimeFrame = 0x1E, obColType = 0x20, obRespawnNo = 0x23,
       ob2ndRout = 0x25, obID = 0x00, invtime = 0x32, shoetime = 0x34 };
#define MONITOR_TYPES 8
#define BGM_EXTRALIFE_MON 0x88
#define BGM_SPEEDUP    0xE2
#define BGM_INVINCIBLE 0x87
#define SFX_SHIELD     0xAF
#define SFX_RING       0xB5
#define ID_ROLL 2
#define ID_RUN  1

/* Mon_SolidSides: d1 = 0 none (Z), 1 side, -1 top; d0 = distance from the side, d3 from the top */
static void mon_solid_sides(uint32_t a0)
{
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), M68K.d[1]);
    if (lo_w(M68K.d[0]) & 0x8000) goto none;
    move_w(D(3), lo_w(M68K.d[1]));
    add_w(D(3), M68K.d[3]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (lo_w(M68K.d[0]) > lo_w(M68K.d[3])) goto none;
    move_b(D(3), m68k_rd8(a1 + obHeight));
    ext_w(D(3));
    add_w(D(2), M68K.d[3]);
    move_w(D(3), m68k_rd16(a1 + obY));
    sub_w(D(3), m68k_rd16(a0 + obY));
    add_w(D(3), M68K.d[2]);
    if (lo_w(M68K.d[3]) & 0x8000) goto none;
    add_w(D(2), M68K.d[2]);
    cmp_w(M68K.d[3], M68K.d[2]);
    if (lo_w(M68K.d[3]) >= lo_w(M68K.d[2])) goto none;
    {
        uint8_t ctrl = m68k_rd8(S1_f_playerctrl);
        ccr_logic(ctrl, 8);
        if (ctrl & 0x80) goto none;
        uint8_t r = m68k_rd8(S1_v_player + obRoutine);
        cmp_b(r, 6);
        if (r >= 6) goto none;
        uint16_t dbg = m68k_rd16(S1_v_debuguse);
        tst_w(dbg);
        if (dbg) goto none;
    }
    cmp_w(M68K.d[1], M68K.d[0]);
    if (lo_w(M68K.d[1]) < lo_w(M68K.d[0])) {  /* right half */
        add_w(D(1), M68K.d[1]);
        sub_w(D(0), M68K.d[1]);
    }
    cmp_w(M68K.d[3], 0x10);
    if (lo_w(M68K.d[3]) < 0x10) {             /* .top_hit */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 4);
        move_w(D(2), lo_w(M68K.d[1]));
        add_w(D(2), M68K.d[2]);
        add_w(D(1), m68k_rd16(a1 + obX));
        sub_w(D(1), m68k_rd16(a0 + obX));
        if (!(lo_w(M68K.d[1]) & 0x8000)) {
            cmp_w(M68K.d[1], M68K.d[2]);
            if (lo_w(M68K.d[1]) < lo_w(M68K.d[2])) { moveq(D(1), -1); return; }
        }
    }
    moveq(D(1), 1);                          /* .side_hit */
    return;
none:
    moveq(D(1), 0);
}

static void mon_display(uint32_t a0)
{
    if (s1_fixbugs) { abi_RememberState(); return; }   /* MOD(fixbugs) */
    abi_DisplaySprite();                     /* Mon_Display (FixBugs = 0) */
    if (s1_out_of_range(a0)) abi_DeleteObject();
}

static void mon_animate_display(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Monitor;              /* Mon_Animate */
    abi_AnimateSprite();
    mon_display(a0);
}

static void mon_normal(uint32_t a0)
{
    move_w(D(1), 30 / 2 + 11);
    move_w(D(2), 30 / 2);
    mon_solid_sides(a0);
    uint32_t a1 = M68K.a[1];
    if (lo_w(M68K.d[1]) != 0) {
        uint16_t vy = m68k_rd16(a1 + obVelY);
        tst_w(vy);
        bool pushed_aside = false;
        if (!(vy & 0x8000)) {                /* not moving up: rolling into it breaks it */
            uint8_t anim = m68k_rd8(a1 + obAnim);
            cmp_b(anim, ID_ROLL);
            pushed_aside = anim == ID_ROLL;  /* -> .checkpush (ReactToItem breaks it) */
        }
        if (!pushed_aside) {                 /* .dontbreak */
            tst_w(M68K.d[1]);
            if (lo_w(M68K.d[1]) & 0x8000) {  /* on top */
                sub_m16(a1 + obY, lo_w(M68K.d[3]));
                abi_Plat_NoCheck();
                move_b_mem(a0 + ob2ndRout, 2);
                return;
            }
            tst_w(M68K.d[0]);                /* .sidetouch */
            bool stop = false;
            if (lo_w(M68K.d[0]) != 0) {
                uint16_t vx = m68k_rd16(a1 + obVelX);
                tst_w(vx);
                stop = (lo_w(M68K.d[0]) & 0x8000) ? (vx & 0x8000) != 0 : !(vx & 0x8000);
            }
            if (stop) {                      /* .stopsonic */
                sub_m16(a1 + obX, lo_w(M68K.d[0]));
                m68k_wr16(a1 + obInertia, 0);
                move_w_mem(a1 + obVelX, 0);
            }
            if (!btst(m68k_rd8(a1 + obStatus), IN_AIR)) {   /* .push */
                bset_m8(a1 + obStatus, PUSHING);
                bset_m8(a0 + obStatus, PUSHING);
                return;
            }
            goto stop_pushing;
        }
    }
    if (!btst(m68k_rd8(a0 + obStatus), PUSHING)) return;     /* .checkpush */
    if (!s1_fixbugs)                         /* MOD(fixbugs) */
    move_w_mem(a1 + obAnim, ID_RUN);         /* FixBugs = 0: the walk-jump bug */
stop_pushing:
    bclr_m8(a0 + obStatus, PUSHING);
    bclr_m8(a1 + obStatus, PUSHING);
}

static void mon_solid(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + ob2ndRout));
    if (lo_b(M68K.d[0]) == 0) mon_normal(a0);
    else {
        sub_b(D(0), 2);
        if (lo_b(M68K.d[0]) == 0) {          /* Sonic standing on it */
            moveq(D(1), 0);
            move_b(D(1), m68k_rd8(a0 + obActWid));
            add_w(D(1), 11);
            abi_ExitPlatform();
            if (btst(m68k_rd8(M68K.a[1] + obStatus), ON_OBJECT)) {
                move_w(D(3), 32 / 2);
                move_w(D(2), m68k_rd16(a0 + obX));
                abi_MvSonicOnPtfm();
            } else {
                clr_b_mem(a0 + ob2ndRout);
            }
        } else {                             /* falling */
            abi_ObjectFall();
            abi_ObjFloorDist();
            uint16_t d1 = lo_w(M68K.d[1]);
            tst_w(d1);
            if (d1 & 0x8000) {
                add_m16(a0 + obY, d1);
                m68k_clr16(a0 + obVelY);
                clr_b_mem(a0 + ob2ndRout);
            }
        }
    }
    mon_animate_display(a0);
}

static void mon_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    m68k_wr8(a0 + obHeight, 28 / 2);
    m68k_wr8(a0 + obWidth, 28 / 2);
    m68k_wr32(a0 + obMap, S1_Map_Monitor);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Monitor);
    m68k_wr8(a0 + obRender, 4);
    m68k_wr8(a0 + obPriority, 3);
    move_b_mem(a0 + obActWid, 30 / 2);
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    uint32_t entry = M68K.a[2] + 2 + sext_w(lo_w(M68K.d[0]));
    if (!s1_fixbugs)                         /* MOD(fixbugs) */
    bclr_m8(entry, 7);                       /* FixBugs = 0: respawn flag cleared at once */
    if (btst(m68k_rd8(entry), 0)) {          /* already broken */
        m68k_wr8(a0 + obRoutine, 8);         /* Mon_Display */
        move_b_mem(a0 + obFrame, MONITOR_TYPES + 2 + 1);
        return;
    }
    m68k_wr8(a0 + obColType, 0x46);          /* col_32x32 | col_item */
    move_b_mem(a0 + obAnim, m68k_rd8(a0 + obSubtype));
    mon_solid(a0);
}

static void mon_break_open(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);              /* Mon_Animate */
    move_b_mem(a0 + obColType, 0);
    abi_FindFreeObj();
    if (M68K.sr & M68K_SR_Z) {               /* the contents */
        uint32_t a1 = M68K.a[1];
        m68k_wr8(a1 + obID, 0x2E);           /* id_PowerUp */
        m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
        m68k_wr16(a1 + obY, m68k_rd16(a0 + obY));
        move_b_mem(a1 + obAnim, m68k_rd8(a0 + obAnim));
    }
    abi_FindFreeObj();                       /* Mon_Explode */
    if (M68K.sr & M68K_SR_Z) {
        uint32_t a1 = M68K.a[1];
        m68k_wr8(a1 + obID, 0x27);           /* id_ExplosionItem, without the animal */
        addi_m8(a1 + obRoutine, 2);
        m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
        move_w_mem(a1 + obY, m68k_rd16(a0 + obY));
    }
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);   /* Mon_RememberBroken */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    bset_m8(M68K.a[2] + 2 + sext_w(lo_w(M68K.d[0])), 0);
    move_b_mem(a0 + obAnim, MONITOR_TYPES + 1);   /* broken */
    abi_DisplaySprite();
}

void obj_Monitor(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Mon_Index, obRoutine);
    if (t == S1_Mon_Main) mon_main(a0);
    else if (t == S1_Mon_Solid) mon_solid(a0);
    else if (t == S1_Mon_BreakOpen) mon_break_open(a0);
    else if (t == S1_Mon_Animate) mon_animate_display(a0);
    else if (t == S1_Mon_Display) {
        abi_DisplaySprite();
        if (s1_out_of_range(a0)) abi_DeleteObject();
    }
    else jump_routine(t);
}

static void extra_life(void)
{
    addi_m8(S1_v_lives, 1);
    addi_m8(S1_f_lifecount, 1);
    move_w(D(0), BGM_EXTRALIFE_MON);
    abi_QueueSound1();
}

/* Pow_Checks: the reward, by monitor type (obAnim). */
static void pow_checks(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);              /* Pow_Delete */
    move_w_mem(a0 + obTimeFrame, 30 - 1);
    move_b(D(0), m68k_rd8(a0 + obAnim));
    uint8_t type = lo_b(M68K.d[0]);
    for (uint8_t k = 1; k <= 7; k++) {       /* the cmpi.b chain, up to the matching type */
        cmp_b(type, k);
        if (type == k) break;
    }
    switch (type) {
    case 1:                                  /* Eggman: nothing (FixBugs = 0) */
        if (s1_fixbugs) {                    /* MOD(fixbugs): imaginary spikes hurt Sonic */
            m68k_wr16(a0 + spikes_origX, m68k_rd16(a0 + obX));
            spikes_hurt(a0);
            spikes_display(a0);
        }
        return;
    case 2: extra_life(); return;
    case 3:
        m68k_wr8(S1_v_shoes, 1);
        m68k_wr16(S1_v_player + shoetime, 20 * 60);
        m68k_wr16(S1_v_sonspeedmax, 0xC00);  /* doubled top speed */
        m68k_wr16(S1_v_sonspeedacc, 0x18);   /* doubled acceleration */
        m68k_wr16(S1_v_sonspeeddec, 0x80);   /* deceleration unchanged */
        if (s1_fixbugs && btst(m68k_rd8(S1_v_player + obStatus), 6)) {   /* MOD(fixbugs): underwater */
            m68k_wr16(S1_v_sonspeedmax, 0x600);
            m68k_wr16(S1_v_sonspeedacc, 0xC);
            m68k_wr16(S1_v_sonspeeddec, 0x80);
        }
        move_w(D(0), BGM_SPEEDUP);
        abi_QueueSound1();
        return;
    case 4:
        m68k_wr8(S1_v_shield, 1);
        move_b_mem(S1_v_shieldobj, 0x38);    /* id_ShieldItem */
        move_w(D(0), SFX_SHIELD);
        abi_QueueSound1();
        return;
    case 5: {
        m68k_wr8(S1_v_invinc, 1);
        m68k_wr16(S1_v_player + invtime, 20 * 60);
        for (unsigned i = 0; i < 4; i++) {   /* the four star objects */
            m68k_wr8(S1_v_starsobj1 + 0x40 * i, 0x38);
            move_b_mem(S1_v_starsobj1 + 0x40 * i + obAnim, (uint8_t)(i + 1));
        }
        uint8_t lock = m68k_rd8(S1_f_lockscreen);
        ccr_logic(lock, 8);
        if (lock) return;                    /* boss: keep the music */
        uint16_t air = m68k_rd16(S1_v_air);
        cmp_w(air, 12);
        if (air <= 12) return;               /* drowning music playing (REV01) */
        move_w(D(0), BGM_INVINCIBLE);
        abi_QueueSound1();
        return;
    }
    case 6: {
        add_m16(S1_v_rings, 10);
        if (s1_fixbugs && m68k_rd16(S1_v_rings) >= 999) m68k_wr16(S1_v_rings, 999);   /* MOD(fixbugs) */
        ori_m8(S1_f_ringcount, 1);
        uint16_t rings = m68k_rd16(S1_v_rings);
        cmp_w(rings, 100);
        if (rings >= 100) {
            if (!bset_m8(S1_v_lifecount, 1)) { extra_life(); return; }
            rings = m68k_rd16(S1_v_rings);
            cmp_w(rings, 200);
            if (rings >= 200 && !bset_m8(S1_v_lifecount, 2)) { extra_life(); return; }
        }
        move_w(D(0), SFX_RING);
        abi_QueueSound1();
        return;
    }
    default: return;                         /* 'S' (7) and invalid types: nothing */
    }
}

void obj_PowerUp(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Pow_Index, obRoutine);  /* jsr Pow_Index(pc,d1.w) */
    if (t == S1_Pow_Main || t == S1_Pow_Move) {
        if (t == S1_Pow_Main) {
            addi_m8(a0 + obRoutine, 2);
            m68k_wr16(a0 + obGfx, S1_ArtTile_Monitor);
            m68k_wr8(a0 + obRender, 0x24);   /* raw mappings | playfield */
            m68k_wr8(a0 + obPriority, 3);
            m68k_wr8(a0 + obActWid, 16 / 2);
            m68k_wr16(a0 + obVelY, 0xFD00);  /* -$300: rises */
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + obAnim));
            addi_b(D(0), 2);                 /* skip the two static frames */
            move_b_mem(a0 + obFrame, lo_b(M68K.d[0]));
            M68K.a[1] = S1_Map_Monitor;
            add_b(D(0), M68K.d[0]);
            M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + sext_w(lo_w(M68K.d[0])))); /* adda.w (a1,d0.w),a1 */
            M68K.a[1] += 1;                  /* the first sprite piece (raw mappings) */
            m68k_wr32(a0 + obMap, M68K.a[1]);
            ccr_logic(M68K.a[1], 32);
        }
        uint16_t vy = m68k_rd16(a0 + obVelY);  /* Pow_Move */
        tst_w(vy);
        if (!(vy & 0x8000)) pow_checks(a0);
        else {
            abi_SpeedToPos();
            add_m16(a0 + obVelY, 0x18);
        }
    } else if (t == S1_Pow_Delete) {
        sub_m16(a0 + obTimeFrame, 1);
        if (s1_fixbugs) {                    /* MOD(fixbugs): as the disassembly (bmi .return) */
            if (!(M68K.sr & M68K_SR_N)) { abi_DeleteObject(); return; }
        } else
        if (M68K.sr & M68K_SR_N) abi_DeleteObject(); /* FixBugs = 0: then still displayed */
    } else {
        call_routine(t);
    }
    abi_DisplaySprite();
}
