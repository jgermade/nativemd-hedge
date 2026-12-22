/*
 * react.c - Sonic's collision with objects, and getting hurt or killed (s1disasm:
 * _incObj/Sonic ReactToItem.asm; FixBugs = 0, REV01).
 *
 * FixBugs = 0 behaviour kept: the ducking hitbox depends on the ducking frame (fr_Duck);
 * a damaging object touched while invincible or flashing ends the whole scan; the harpoon
 * never plays the spike sound; KillSonic overwrites sticktoconvex (objoff_38) with obY.
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obID = 0x00, obGfx = 0x02, obX = 0x08, obY = 0x0C, obVelX = 0x10, obVelY = 0x12,
       obInertia = 0x14, obHeight = 0x16, obFrame = 0x1A, obAnim = 0x1C, obColType = 0x20,
       obColProp = 0x21, obStatus = 0x22, obRoutine = 0x24, ob2ndRout = 0x25, flashtime = 0x30,
       objoff_38 = 0x38, exitem_pointsframe = 0x3E };
#define ID_ROLL 2
#define ID_HURT 0x1A
#define ID_DEATH 0x18
#define FR_DUCK 0x39
#define SFX_DEATH 0xA3
#define SFX_HITSPIKES 0xA6

static void move_b_mem(uint32_t a, uint8_t v)  { m68k_wr8(a, v); ccr_logic(v, 8); }
static void move_w_mem(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }

/* ---- HurtSonic / KillSonic (a0 = Sonic, a2 = the object) ----------------------------- */

static void kill_sonic(void);

void abi_HurtSonic(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t shield = m68k_rd8(S1_v_shield);
    ccr_logic(shield, 8);
    if (!shield) {
        uint16_t rings = m68k_rd16(S1_v_rings);
        tst_w(rings);
        if (rings == 0) {                    /* .hitWithoutRings */
            uint16_t dbg = m68k_rd16(S1_f_debugmode);
            tst_w(dbg);
            if (!dbg) { kill_sonic(); return; }
        } else {
            abi_FindFreeObj();               /* the rings he loses */
            if (M68K.sr & M68K_SR_Z) {
                uint32_t a1 = M68K.a[1];
                m68k_wr8(a1 + obID, 0x37);   /* id_RingLoss */
                m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
                move_w_mem(a1 + obY, m68k_rd16(a0 + obY));
            }
        }
    }
    m68k_wr8(S1_v_shield, 0);                /* .bounceSonicAway */
    move_b_mem(a0 + obRoutine, 4);           /* Sonic_Hurt */
    call_routine(S1_Sonic_ResetOnFloor);
    bset_m8(a0 + obStatus, 1);
    m68k_wr16(a0 + obVelY, 0xFC00);
    move_w_mem(a0 + obVelX, 0xFE00);
    if (btst(m68k_rd8(a0 + obStatus), 6)) {  /* underwater: slower bounce */
        m68k_wr16(a0 + obVelY, 0xFE00);
        move_w_mem(a0 + obVelX, 0xFF00);
    }
    move_w(D(0), m68k_rd16(a0 + obX));
    uint16_t ox = m68k_rd16(M68K.a[2] + obX);
    cmp_w(M68K.d[0], ox);
    if (lo_w(M68K.d[0]) >= ox) neg_m16(a0 + obVelX); /* right of the object: bounce right */
    m68k_wr16(a0 + obInertia, 0);
    m68k_wr8(a0 + obAnim, ID_HURT);
    move_w_mem(a0 + flashtime, 2 * 60);
    if (s1_fixbugs) {                        /* MOD(fixbugs): spikes or harpoon */
        uint8_t i = m68k_rd8(M68K.a[2] + obID);
        move_w(D(0), (i == 0x36 || i == 0x16) ? SFX_HITSPIKES : SFX_DEATH);
    } else {
    move_w(D(0), SFX_DEATH);                 /* FixBugs = 0: needs spikes AND harpoon */
    uint8_t id = m68k_rd8(M68K.a[2] + obID);
    cmp_b(id, 0x36);
    if (id == 0x36) {
        id = m68k_rd8(M68K.a[2] + obID);
        cmp_b(id, 0x16);
        if (id == 0x16) move_w(D(0), SFX_HITSPIKES);
    }
    }
    abi_QueueSound2();
    moveq(D(0), -1);
}

static void kill_sonic(void)
{
    uint32_t a0 = M68K.a[0];
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (!dbg) {
        m68k_wr8(S1_v_invinc, 0);
        move_b_mem(a0 + obRoutine, 6);       /* Sonic_Death */
        call_routine(S1_Sonic_ResetOnFloor);
        bset_m8(a0 + obStatus, 1);
        m68k_wr16(a0 + obVelY, 0xF900);      /* launched up */
        m68k_wr16(a0 + obVelX, 0);
        m68k_wr16(a0 + obInertia, 0);
        if (!s1_fixbugs)                     /* MOD(fixbugs) */
        m68k_wr16(a0 + objoff_38, m68k_rd16(a0 + obY)); /* prototype leftover */
        m68k_wr8(a0 + obAnim, ID_DEATH);
        bset_m8(a0 + obGfx, 7);              /* high priority */
        if (s1_fixbugs) {                    /* MOD(fixbugs): timer off; spikes or harpoon */
            m68k_wr8(S1_f_timecount, 0);
            uint8_t i = m68k_rd8(M68K.a[2] + obID);
            move_w(D(0), (i == 0x36 || i == 0x16) ? SFX_HITSPIKES : SFX_DEATH);
        } else {
        move_w(D(0), SFX_DEATH);
        uint8_t id = m68k_rd8(M68K.a[2] + obID);
        cmp_b(id, 0x36);
        if (id == 0x36) move_w(D(0), SFX_HITSPIKES);
        }
        abi_QueueSound2();
    }
    moveq(D(0), -1);
}

void abi_KillSonic(void) { kill_sonic(); }

/* ---- ReactToItem ---------------------------------------------------------------------- */

static bool react_next;                      /* MOD(fixbugs): the scan goes on */

/* React_ChkHurt: true = hurt (or stop the scan: FixBugs = 0) */
static void chk_hurt(void)
{
    uint8_t inv = m68k_rd8(S1_v_invinc);
    ccr_logic(inv, 8);
    if (!inv) {
        uint16_t ft = m68k_rd16(M68K.a[0] + flashtime);
        tst_w(ft);
        if (ft == 0) {
            M68K.a[2] = M68K.a[1];           /* the object that hurts */
            abi_HurtSonic();
            return;
        }
    }
    if (s1_fixbugs) { react_next = true; return; }   /* MOD(fixbugs): bra.w React_CheckNext */
    moveq(D(0), -1);                         /* .noDamage: ends ReactToItem */
}

static void react_enemy(void)
{
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];
    uint8_t inv = m68k_rd8(S1_v_invinc);
    ccr_logic(inv, 8);
    if (!inv) {
        uint8_t anim = m68k_rd8(a0 + obAnim);
        cmp_b(anim, ID_ROLL);
        if (anim != ID_ROLL) { chk_hurt(); return; }
    }
    uint8_t hits = m68k_rd8(a1 + obColProp); /* obBossHits */
    ccr_logic(hits, 8);
    if (hits) {                              /* React_BossHit */
        neg_m16(a0 + obVelX);
        neg_m16(a0 + obVelY);
        asr_m16(a0 + obVelX);
        asr_m16(a0 + obVelY);
        m68k_wr8(a1 + obColType, 0);
        subi_m8(a1 + obColProp, 1);
        if (M68K.sr & M68K_SR_Z) bset_m8(a1 + obStatus, 7); /* defeated */
        return;
    }
    bset_m8(a1 + obStatus, 7);               /* React_BadnikHit */
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(S1_v_itembonus));
    add_m16(S1_v_itembonus, 2);              /* combo chain */
    cmp_w(M68K.d[0], 3 * 2);
    if (lo_w(M68K.d[0]) >= 3 * 2) moveq(D(0), 3 * 2);
    m68k_wr16(a1 + exitem_pointsframe, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(S1_React_PointsCombo + sext_w(lo_w(M68K.d[0]))));
    uint16_t bonus = m68k_rd16(S1_v_itembonus);
    cmp_w(bonus, 16 * 2);
    if (bonus >= 16 * 2) {                   /* 10000 points from the 16th badnik on */
        move_w(D(0), 1000);
        move_w_mem(a1 + exitem_pointsframe, 5 * 2);
    }
    abi_AddPoints();
    m68k_wr8(a1 + obID, 0x27);               /* id_ExplosionItem, with the animal */
    move_b_mem(a1 + obRoutine, 0);
    uint16_t vy = m68k_rd16(a0 + obVelY);
    tst_w(vy);
    if (vy & 0x8000) { add_m16(a0 + obVelY, 0x100); return; }  /* hit from below: slow */
    move_w(D(0), m68k_rd16(a0 + obY));
    uint16_t by = m68k_rd16(a1 + obY);
    cmp_w(M68K.d[0], by);
    if (lo_w(M68K.d[0]) >= by) { sub_m16(a0 + obVelY, 0x100); return; }
    neg_m16(a0 + obVelY);                    /* bounce up */
}

static void react_monitor(void)
{
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];
    uint16_t vy = m68k_rd16(a0 + obVelY);
    tst_w(vy);
    if ((vy & 0x8000) && (!s1_fixbugs || btst(m68k_rd8(a0 + obStatus), 1))) {   /* moving up: bump it from below (MOD(fixbugs): in the air) */
        move_w(D(0), m68k_rd16(a0 + obY));
        sub_w(D(0), 16);
        uint16_t my = m68k_rd16(a1 + obY);
        cmp_w(M68K.d[0], my);
        if (lo_w(M68K.d[0]) < my) return;
        neg_m16(a0 + obVelY);
        move_w_mem(a1 + obVelY, 0xFE80);
        uint8_t r2 = m68k_rd8(a1 + ob2ndRout);
        ccr_logic(r2, 8);
        if (r2) return;
        addi_m8(a1 + ob2ndRout, 4);          /* starts falling */
        return;
    }
    uint8_t anim = m68k_rd8(a0 + obAnim);    /* .chkBreakMonitor */
    cmp_b(anim, ID_ROLL);
    if (anim != ID_ROLL) return;
    neg_m16(a0 + obVelY);
    addi_m8(a1 + obRoutine, 2);              /* Mon_BreakOpen */
}

static void react_special(void)
{
    uint32_t a1 = M68K.a[1];
    move_b(D(1), m68k_rd8(a1 + obColType));
    and_b(D(1), 0x3F);
    uint8_t c = lo_b(M68K.d[1]);
    static const uint8_t kinds[] = { 0x0B, 0x0C, 0x17, 0x21 };
    unsigned k = 0;
    for (; k < 4; k++) { cmp_b(c, kinds[k]); if (c == kinds[k]) break; }
    if (k == 4) return;                      /* invalid special collision */
    if (k == 0) {                            /* Caterkiller body segment */
        bset_m8(a1 + obStatus, 7);
        chk_hurt();
        return;
    }
    if (k >= 2) { addi_m8(a1 + obColProp, 1); return; }   /* SYZ bumper / LZ pole */
    sub_w(D(5), M68K.d[0]);                  /* Yadrin: spiked top, 24x8, face exposed */
    cmp_w(M68K.d[5], 8);
    if (lo_w(M68K.d[5]) < 8) {
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), 4);
        if (btst(m68k_rd8(a1 + obStatus), 0)) sub_w(D(0), 16);
        uint16_t d0 = lo_w(M68K.d[0]);
        sub_w(D(0), M68K.d[2]);
        bool spiked;
        if (d0 >= lo_w(M68K.d[2])) {         /* bhs .sonicLeft */
            cmp_w(M68K.d[0], M68K.d[4]);
            spiked = !(lo_w(M68K.d[0]) > lo_w(M68K.d[4]));
        } else {
            uint16_t v = lo_w(M68K.d[0]);
            add_w(D(0), 24);
            spiked = (uint32_t)v + 24 > 0xFFFF;  /* blo: carry */
        }
        if (spiked) { chk_hurt(); return; }
    }
    react_enemy();
}

static void collision_detected(void)
{
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];
    move_b(D(1), m68k_rd8(a1 + obColType));
    and_b(D(1), 0xC0);
    uint8_t g = lo_b(M68K.d[1]);
    if (g == 0) { react_enemy(); return; }
    cmp_b(g, 0xC0);
    if (g == 0xC0) { react_special(); return; }
    ccr_logic(g, 8);
    if (g & 0x80) { chk_hurt(); return; }
    move_b(D(0), m68k_rd8(a1 + obColType));  /* col_item */
    and_b(D(0), 0x3F);
    cmp_b(M68K.d[0], 0x06);
    if (lo_b(M68K.d[0]) == 0x06) { react_monitor(); return; }
    uint16_t ft = m68k_rd16(a0 + flashtime); /* rings: not while just hurt */
    cmp_w(ft, 90);
    if (ft >= 90) return;
    addi_m8(a1 + obRoutine, 2);
}

/* React_CheckHitboxOverlap: true if Sonic touches the object at a1 */
static bool overlaps(void)
{
    uint32_t a1 = M68K.a[1];
    and_w(D(0), 0x3F);
    add_w(D(0), M68K.d[0]);
    M68K.a[2] = S1_React_Sizes - 2 + sext_w(lo_w(M68K.d[0]));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(M68K.a[2]++));     /* half width */
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), M68K.d[1]);
    uint16_t v = lo_w(M68K.d[0]);
    sub_w(D(0), M68K.d[2]);
    if (v < lo_w(M68K.d[2])) {               /* Sonic is right of the object's left edge */
        add_w(D(1), M68K.d[1]);
        uint16_t w = lo_w(M68K.d[0]);
        add_w(D(0), M68K.d[1]);
        if ((uint32_t)w + lo_w(M68K.d[1]) <= 0xFFFF) return false;   /* no carry */
    } else {
        cmp_w(M68K.d[0], M68K.d[4]);
        if (lo_w(M68K.d[0]) > lo_w(M68K.d[4])) return false;
    }
    moveq(D(1), 0);                          /* .checkYOverlap */
    move_b(D(1), m68k_rd8(M68K.a[2]++));
    move_w(D(0), m68k_rd16(a1 + obY));
    sub_w(D(0), M68K.d[1]);
    v = lo_w(M68K.d[0]);
    sub_w(D(0), M68K.d[3]);
    if (v < lo_w(M68K.d[3])) {
        add_w(D(1), M68K.d[1]);
        uint16_t h = lo_w(M68K.d[1]);
        add_w(D(1), M68K.d[0]);
        return (uint32_t)h + lo_w(M68K.d[0]) > 0xFFFF;               /* blo: carry */
    }
    cmp_w(M68K.d[0], M68K.d[5]);
    return !(lo_w(M68K.d[0]) > lo_w(M68K.d[5]));
}

void abi_ReactToItem(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(2), m68k_rd16(a0 + obX));
    move_w(D(3), m68k_rd16(a0 + obY));
    sub_w(D(2), 8);                          /* sonic_react_width: left edge */
    moveq(D(5), 0);
    move_b(D(5), m68k_rd8(a0 + obHeight));
    sub_b(D(5), 3);
    sub_w(D(3), M68K.d[5]);                  /* top edge */
    uint8_t frame = m68k_rd8(a0 + FIX(obAnim, obFrame));   /* MOD(fixbugs): id_Duck */
    cmp_b(frame, FIX(8, FR_DUCK));
    if (frame == FIX(8, FR_DUCK)) {          /* FixBugs = 0: by frame, not animation */
        add_w(D(3), ((19 - 3) - 10) * 2);
        moveq(D(5), 10);
    }
    move_w(D(4), 16);
    add_w(D(5), M68K.d[5]);
    M68K.a[1] = sext_w(S1_v_lvlobjspace & 0xFFFF);
    move_w(D(6), 0x5F);
    for (;;) {
        uint8_t render = m68k_rd8(M68K.a[1] + 1);
        ccr_logic(render, 8);
        if (render & 0x80) {                 /* only objects on screen */
            move_b(D(0), m68k_rd8(M68K.a[1] + obColType));
            if (lo_b(M68K.d[0]) != 0 && overlaps()) {
                react_next = false;
                collision_detected();
                if (!react_next) return;
            }
        }
        M68K.a[1] += 0x40;                   /* React_CheckNext */
        uint16_t n = (uint16_t)(lo_w(M68K.d[6]) - 1);
        M68K.d[6] = set_w(M68K.d[6], n);
        if (n == 0xFFFF) break;
    }
    moveq(D(0), 0);
}
