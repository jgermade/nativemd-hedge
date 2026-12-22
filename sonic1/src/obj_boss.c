/*
 * obj_boss.c - the bosses (s1disasm: _incObj/sub BossDefeated & BossMove.asm, 77 Boss - LZ
 * Main.asm; REV01, FixBugs = 0): the shared BossDefeated / BossMove and Labyrinth's boss
 * (the ship, Eggman's face and the thruster flame, three objects of id $77).
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

void abi_FindNextFreeObj(void);

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obVelX = 0x10, obVelY = 0x12, obPriority = 0x18, obActWid = 0x19, obAnim = 0x1C,
    obColType = 0x20, obBossHits = 0x21, obStatus = 0x22, obRoutine = 0x24, ob2ndRout = 0x25,
    obBossX = 0x30, obBossY = 0x38, obBossFlash = 0x3E,
    blz_parent = 0x34, blz_timer = 0x3C, blz_early = 0x3D, blz_sine = 0x3F,
};

enum { boss_lz_x = 0x1DE0, boss_lz_y = 0xC0, boss_lz_end = 0x2030 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void asl_m16(uint32_t a)                        /* asl.w <ea>: by one */
{
    uint16_t v = m68k_rd16(a), r = (uint16_t)(v << 1);
    m68k_wr16(a, r);
    ccr_logic(r, 16);
    ccr_set(M68K_SR_C, (v & 0x8000) != 0);
    ccr_set(M68K_SR_X, (v & 0x8000) != 0);
    ccr_set(M68K_SR_V, ((v ^ r) & 0x8000) != 0);
}
static void andi_m8(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) & m); m68k_wr8(a, v); ccr_logic(v, 8); }
static void or_m8(uint32_t a, uint8_t m)   { uint8_t v = (uint8_t)(m68k_rd8(a) | m); m68k_wr8(a, v); ccr_logic(v, 8); }
static bool gt(void)                                   /* bgt: !Z && N == V */
{
    return !flag(M68K_SR_Z) && flag(M68K_SR_N) == flag(M68K_SR_V);
}
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }   /* blt */

/* ---- BossDefeated: an explosion near the boss one frame in eight; BossMove ----------- */
void abi_BossDefeated(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(0), m68k_rd8(S1_v_vblank_byte));
    and_b(D(0), 7);
    if (!flag(M68K_SR_Z)) return;
    abi_FindFreeObj();
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = M68K.a[1];
    wr8_flags(a1 + obID, 0x3F);                         /* id_Explosion */
    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
    abi_RandomNumber();
    move_w(D(1), M68K.d[0]);
    moveq(D(1), 0);
    move_b(D(1), M68K.d[0]);
    lsr_b(D(1), 2);
    sub_w(D(1), 0x20);
    add_m16(a1 + obX, lo_w(M68K.d[1]));
    lsr_w(D(0), 8);
    lsr_b(D(0), 3);
    add_m16(a1 + obY, lo_w(M68K.d[0]));
}

void abi_BossMove(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.d[2] = m68k_rd32(a0 + obBossX); ccr_logic(M68K.d[2], 32);
    M68K.d[3] = m68k_rd32(a0 + obBossY); ccr_logic(M68K.d[3], 32);
    move_w(D(0), m68k_rd16(a0 + obVelX));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + obVelY));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    wr32_flags(a0 + obBossX, M68K.d[2]);
    wr32_flags(a0 + obBossY, M68K.d[3]);
}

/* ---- Labyrinth's boss ($77) ------------------------------------------------------------ */
static void blz_ship_update(uint32_t a0)
{
    if (tst8(a0 + blz_early)) { abi_BossDefeated(); return; }
    if (tst8(a0 + obStatus) & 0x80) {                   /* .setDefeatFlag */
        moveq(D(0), 100);
        abi_AddPoints();
        wr8_flags(a0 + blz_early, 0xFF);
        return;
    }
    if (tst8(a0 + obColType)) return;
    if (!tst8(a0 + obBossFlash)) {
        wr8_flags(a0 + obBossFlash, 0x20);
        move_w(D(0), 0xAC);                             /* sfx_HitBoss */
        abi_QueueSound2();
    }
    M68K.a[1] = sext_w(0xFB22);                         /* .flash: v_palette+$22 */
    moveq(D(0), 0);
    if (!tst16(M68K.a[1])) move_w(D(0), 0x0EEE);        /* cWhite */
    wr16_flags(M68K.a[1], M68K.d[0]);
    subi_m8(a0 + obBossFlash, 1);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0x0F);   /* col_48x48 | col_boss */
}

static void blz_move_boss(uint32_t a0)
{
    abi_BossMove();
    wr16_flags(a0 + obY, m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    blz_ship_update(a0);
}

/* Move1, Move2, AtTop: stop at the target X and Y; true when both are reached. */
static bool blz_to_target(uint32_t a0, uint16_t x, uint16_t y)
{
    moveq(D(0), -2);
    ccr_cmp(m68k_rd16(a0 + obBossX), x, 16);
    if (!flag(M68K_SR_C)) {                             /* blo .checkY */
        wr16_flags(a0 + obBossX, x);
        clr16(a0 + obVelX);
        add_w(D(0), 1);
    }
    ccr_cmp(m68k_rd16(a0 + obBossY), y, 16);            /* .checkY */
    if (!gt()) {
        wr16_flags(a0 + obBossY, y);
        clr16(a0 + obVelY);
        add_w(D(0), 1);
    }
    return flag(M68K_SR_Z);                             /* .checkConditions: bne */
}

static void blz_ship_move3(uint32_t a0)
{
    ccr_cmp(m68k_rd16(a0 + obBossY), boss_lz_y + 0x40, 16);
    if (!gt()) {
        wr16_flags(a0 + obBossY, boss_lz_y + 0x40);
        wr16_flags(a0 + obVelX, 0x140);
        wr16_flags(a0 + obVelY, 0xFF80);
        if (tst8(a0 + blz_early)) {
            asl_m16(a0 + obVelX);
            asl_m16(a0 + obVelY);
        }
        addi_m8(a0 + ob2ndRout, 2);                     /* .moveBoss */
        blz_move_boss(a0);
        return;
    }
    bset_m8(a0 + obStatus, 0);                          /* .setDirection */
    addi_m8(a0 + blz_sine, 2);
    move_b(D(0), m68k_rd8(a0 + blz_sine));
    abi_CalcSine();
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) bclr_m8(a0 + obStatus, 0);
    asr_w(D(0), 4);                                     /* .trackDistance */
    swap_l(D(0));
    M68K.d[0] &= 0xFFFF0000u; ccr_logic(0, 16);         /* clr.w d0 */
    add_l(D(0), m68k_rd32(a0 + obBossX));
    swap_l(D(0));
    wr16_flags(a0 + obX, M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + obVelY));
    move_w(D(1), m68k_rd16(S1_v_player + obY));
    sub_w(D(1), m68k_rd16(a0 + obY));
    if (!flag(M68K_SR_C)) {
        sub_w(D(1), 72);
        if (!flag(M68K_SR_C)) {
            asr_w(D(0), 1);
            sub_w(D(1), 40);
            if (!flag(M68K_SR_C)) {
                asr_w(D(0), 1);
                sub_w(D(1), 40);
                if (!flag(M68K_SR_C)) moveq(D(0), 0);
            }
        }
    }
    ext_l(D(0));                                        /* .calcSpeed */
    asl_l(D(0), 8);
    if (tst8(a0 + blz_early)) add_l(D(0), M68K.d[0]);
    uint32_t y = m68k_rd32(a0 + obBossY);               /* .setSpeed: add.l d0,obBossY(a0) */
    ccr_add(M68K.d[0], y, 32);
    m68k_wr32(a0 + obBossY, y + M68K.d[0]);
    wr16_flags(a0 + obY, m68k_rd16(a0 + obBossY));
    blz_ship_update(a0);
}

static void blz_ship_wait(uint32_t a0)
{
    uint32_t a1 = M68K.a[1];
    if (!tst8(a0 + blz_early)) {
        ccr_cmp(m68k_rd16(a1 + obX), boss_lz_x + 0xE8, 16);
        if (lt()) { blz_move_boss(a0); return; }
        ccr_cmp(m68k_rd16(a1 + obY), boss_lz_y + 0x30, 16);
        if (gt()) { blz_move_boss(a0); return; }
        wr8_flags(a0 + blz_timer, 50);
    }
    move_w(D(0), 0x82);                                 /* .startEscape: bgm_LZ */
    abi_QueueSound1();
    clr8(S1_f_lockscreen);                              /* REV01 */
    bset_m8(a0 + obStatus, 0);
    addi_m8(a0 + ob2ndRout, 2);
    blz_move_boss(a0);
}

static void blz_ship_main(uint32_t a0)
{
    M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    uint32_t t = s1_routine_target(S1_BossLabyrinth_ShipIndex, ob2ndRout);   /* jsr */
    if (t == S1_BLZ_ShipStart) {
        move_w(D(0), m68k_rd16(M68K.a[1] + obX));
        cmp_w(M68K.d[0], boss_lz_x - 0x40);
        if (!flag(M68K_SR_C)) {
            wr16_flags(a0 + obVelY, 0xFE80);
            wr16_flags(a0 + obVelX, 0x60);
            addi_m8(a0 + ob2ndRout, 2);
        }
        blz_move_boss(a0);
    } else if (t == S1_BLZ_ShipMove1) {
        if (blz_to_target(a0, boss_lz_x + 0x68, boss_lz_y + 0x440)) {
            wr16_flags(a0 + obVelX, 0x140);
            wr16_flags(a0 + obVelY, 0xFE00);
            addi_m8(a0 + ob2ndRout, 2);
        }
        blz_move_boss(a0);
    } else if (t == S1_BLZ_ShipMove2) {
        if (blz_to_target(a0, boss_lz_x + 0x90, boss_lz_y + 0x400)) {
            wr16_flags(a0 + obVelY, 0xFE80);
            addi_m8(a0 + ob2ndRout, 2);
            clr8(a0 + blz_sine);
        }
        blz_move_boss(a0);
    } else if (t == S1_BLZ_ShipMove3) blz_ship_move3(a0);
    else if (t == S1_BLZ_ShipAtTop) {
        if (blz_to_target(a0, boss_lz_x + 0x16C, boss_lz_y)) {
            addi_m8(a0 + ob2ndRout, 2);
            bclr_m8(a0 + obStatus, 0);
        }
        blz_move_boss(a0);
    } else if (t == S1_BLZ_ShipWait) blz_ship_wait(a0);
    else if (t == S1_BLZ_Escape1) {
        if (tst8(a0 + blz_early) || (subi_m8(a0 + blz_timer, 1), flag(M68K_SR_Z))) {
            clr8(a0 + blz_timer);                       /* .escape */
            wr16_flags(a0 + obVelX, 0x400);
            wr16_flags(a0 + obVelY, 0xFFC0);
            clr8(a0 + blz_early);
            addi_m8(a0 + ob2ndRout, 2);
        }
        blz_move_boss(a0);
    } else if (t == S1_BLZ_Escape2) {
        ccr_cmp(m68k_rd16(S1_v_limitright2), boss_lz_end, 16);
        if (flag(M68K_SR_C)) {
            add_m16(S1_v_limitright2, 2);
            blz_move_boss(a0);
        } else if (tst8(a0 + obRender) & 0x80) blz_move_boss(a0);   /* .checkOffscreen */
        else {
            if (s1_fixbugs) {                           /* MOD(fixbugs): the flame's colour off, */
                m68k_wr16(0xFFFB00u + 0x22, 0);         /* and not displayed (addq.l #4,sp) */
                abi_DeleteObject();
                return;
            }
            abi_DeleteObject();                         /* FixBugs = 0: then displayed */
        }
    } else call_routine(t);
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    moveq(D(0), 3);                                     /* status_xflip | status_yflip */
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);                       /* ~(sprite_xflip | sprite_yflip) */
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void blz_display(uint32_t a0)                   /* the face and the flame */
{
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    uint32_t a1 = m68k_rd32(a0 + blz_parent);
    M68K.a[1] = a1;
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);                       /* ~(sprite_xflip | sprite_yflip) */
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

/* movea.l parent,a1; move.b (a1),d0; cmp.b (a0),d0: false when the ship is gone. */
static bool blz_parent_alive(uint32_t a0)
{
    M68K.a[1] = m68k_rd32(a0 + blz_parent);
    move_b(D(0), m68k_rd8(M68K.a[1]));
    cmp_b(M68K.d[0], m68k_rd8(a0 + obID));
    return flag(M68K_SR_Z);
}

static void blz_face(uint32_t a0)
{
    if (!blz_parent_alive(a0)) { abi_DeleteObject(); return; }
    uint32_t a1 = M68K.a[1];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a1 + ob2ndRout));
    moveq(D(1), 1);
    if (tst8(FIX(a1, a0) + blz_early)) moveq(D(1), 0x0A);   /* FixBugs = 0: its own flag (MOD(fixbugs)) */
    else if (!tst8(a1 + obColType)) moveq(D(1), 5);     /* hit */
    else {
        ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 4, 8);
        if (!flag(M68K_SR_C)) moveq(D(1), 4);           /* Sonic hurt (or dead) */
    }
    wr8_flags(a0 + obAnim, M68K.d[1]);                  /* .writeAnim */
    cmp_b(M68K.d[0], 0x0E);
    if (flag(M68K_SR_Z)) {                              /* Escape2: panic */
        wr8_flags(a0 + obAnim, 6);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    }
    blz_display(a0);
}

static void blz_flame(uint32_t a0)
{
    wr8_flags(a0 + obAnim, 7);
    if (!blz_parent_alive(a0)) { abi_DeleteObject(); return; }
    ccr_cmp(m68k_rd8(M68K.a[1] + ob2ndRout), 0x0E, 8);
    if (flag(M68K_SR_Z)) {                              /* FixBugs = 0: else no flame */
        wr8_flags(a0 + obAnim, 0x0B);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    } else if (s1_fixbugs && m68k_rd16(M68K.a[1] + obVelX))   /* MOD(fixbugs): .checkMove */
        wr8_flags(a0 + obAnim, 8);
    blz_display(a0);
}

static void blz_main(uint32_t a0)
{
    wr16_flags(a0 + obX, boss_lz_x + 0x30);
    wr16_flags(a0 + obY, boss_lz_y + 0x500);
    wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x0F);                    /* col_48x48 | col_boss */
    wr8_flags(a0 + obBossHits, 8);
    wr8_flags(a0 + obPriority, 4);
    M68K.a[2] = S1_BossLabyrinth_ObjData;
    M68K.a[1] = a0;
    moveq(D(1), 2);
    bool first = true;
    do {
        uint32_t a1;
        if (!first) {                                   /* BossLabyrinth_Loop */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
            a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x77);                 /* id_BossLabyrinth */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        }
        first = false;
        a1 = M68K.a[1];                                 /* BossLabyrinth_LoadBoss */
        bclr_m8(a0 + obStatus, 0);
        clr8(a1 + ob2ndRout);
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obPriority, m68k_rd8(a0 + obPriority));
        wr32_flags(a1 + obMap, S1_Map_Eggman);
        wr16_flags(a1 + obGfx, 0x0400);                 /* ArtTile_Eggman */
        wr8_flags(a1 + obRender, 4);                    /* sprite_cam_field */
        wr8_flags(a1 + obActWid, 64 / 2);
        wr32_flags(a1 + blz_parent, a0);
    } while (dbf(1));
    blz_ship_main(a0);
}

void obj_BossLabyrinth(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BossLabyrinth_Index, obRoutine);
    if (t == S1_BossLabyrinth_Main) blz_main(a0);
    else if (t == S1_BossLabyrinth_ShipMain) blz_ship_main(a0);
    else if (t == S1_BossLabyrinth_FaceMain) blz_face(a0);
    else if (t == S1_BossLabyrinth_FlameMain) blz_flame(a0);
    else jump_routine(t);
}

/* ---- Marble Zone's boss ($73: ship, face, flame, tube) and its fire ($74) ------------- */
enum { boss_mz_x = 0x1800, boss_mz_y = 0x210, boss_mz_end = 0x1800 + 0x160,
       bmz_parent = 0x34, bmz_lava = 0x34, bmz_timer = 0x3C, bmz_sine = 0x3F,
       obSubtype = 0x28, obVelX_ = 0x10, obFrame = 0x1A, obHeight = 0x16, obWidth = 0x17,
       bfire_timer = 0x29, bfire_spreadX = 0x32 };

static void divu_imm(uint32_t *d, uint16_t s)          /* divu.w #s,d: no overflow here */
{
    uint32_t n = *d, q = n / s, r = n % s;
    *d = (q & 0xFFFF) | r << 16;
    ccr_logic(q, 16);
}

static void bmz_ship_update(uint32_t a0)               /* BMZ_ShipUpdate */
{
    wr16_flags(a0 + obY, m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    ccr_cmp(m68k_rd8(a0 + ob2ndRout), 4, 8);
    if (!flag(M68K_SR_C)) return;
    if (tst8(a0 + obStatus) & 0x80) {                   /* BMZ_Defeated */
        moveq(D(0), 100);
        abi_AddPoints();
        wr8_flags(a0 + ob2ndRout, 4);
        wr16_flags(a0 + bmz_timer, 180);
        clr16(a0 + obVelX);
        return;
    }
    if (tst8(a0 + obColType)) return;
    if (!tst8(a0 + obBossFlash)) {
        wr8_flags(a0 + obBossFlash, 0x28);
        move_w(D(0), 0xAC);                             /* sfx_HitBoss */
        abi_QueueSound2();
    }
    M68K.a[1] = sext_w(0xFB22);                         /* .flash: v_palette+$22 */
    moveq(D(0), 0);
    if (!tst16(M68K.a[1])) move_w(D(0), 0x0EEE);
    wr16_flags(M68K.a[1], M68K.d[0]);                   /* .writeColor */
    subi_m8(a0 + obBossFlash, 1);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0x0F);
}

static void bmz_make_lava(uint32_t a0)                 /* BossMarble_MakeLava, then the walls */
{
    subi_m8(a0 + bmz_lava, 1);
    if (flag(M68K_SR_C)) {
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x14);                 /* id_LavaBall */
            wr16_flags(a1 + obY, boss_mz_y + 0xD8);
            abi_RandomNumber();
            M68K.d[0] &= 0xFFFF; ccr_logic(M68K.d[0], 32);
            divu_imm(D(0), 0x50);
            swap_l(D(0));
            add_w(D(0), boss_mz_x + 0x78);
            wr16_flags(a1 + obX, M68K.d[0]);
            lsr_b(D(1), 7);
            wr16_flags(a1 + obSubtype, 0x00FF);         /* subtype 0, lball_fromboss $FF */
        }
        abi_RandomNumber();                             /* .generateTimer */
        and_b(D(0), 0x1F);
        addi_b(D(0), 0x40);
        wr8_flags(a0 + bmz_lava, M68K.d[0]);
    }
    if (btst(m68k_rd8(a0 + obStatus), 0)) {             /* .checkRight */
        ccr_cmp(m68k_rd16(a0 + obBossX), boss_mz_x + 0x110, 16);
        if (lt()) return;
        wr16_flags(a0 + obBossX, boss_mz_x + 0x110);
    } else {
        ccr_cmp(m68k_rd16(a0 + obBossX), boss_mz_x + 0x30, 16);   /* .checkLeft */
        if (gt()) return;
        wr16_flags(a0 + obBossX, boss_mz_x + 0x30);
    }
    clr16(a0 + obVelX);                                 /* .rise */
    wr16_flags(a0 + obVelY, 0xFE80);
    ccr_cmp(m68k_rd16(a0 + obBossY), boss_mz_y + 0x1C, 16);
    if (flag(M68K_SR_C)) neg_m16(a0 + obVelY);
    addi_m8(a0 + obSubtype, 2);                         /* .advance */
}

static void bmz_ship_move(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    move_w(D(0), m68k_rd16(S1_BMZ_ShipMove_Index + sext_w(M68K.d[0])));
    uint32_t t = S1_BMZ_ShipMove_Index + sext_w(M68K.d[0]);   /* jsr */
    if (t == S1_BMZ_ChgDir) {
        uint16_t vx = m68k_rd16(a0 + obVelX);
        tst_w(vx);
        bool skip = vx != 0;
        if (!skip) {
            moveq(D(0), 0x40);
            ccr_cmp(m68k_rd16(a0 + obBossY), boss_mz_y + 0x1C, 16);
            if (!flag(M68K_SR_Z)) {                     /* up or down to the swoop height */
                if (!flag(M68K_SR_C)) neg_w(D(0));
                wr16_flags(a0 + obVelY, M68K.d[0]);     /* .above */
                abi_BossMove();
                goto done;
            }
            wr16_flags(a0 + obVelX, 0x200);             /* .swoop */
            wr16_flags(a0 + obVelY, 0x100);
            if (!btst(m68k_rd8(a0 + obStatus), 0)) neg_m16(a0 + obVelX);
        }
        ccr_cmp(m68k_rd8(a0 + obBossFlash), 0x18, 8);   /* .skip */
        if (flag(M68K_SR_C)) {
            abi_BossMove();
            sub_m16(a0 + obVelY, 4);
        }
        bmz_make_lava(a0);
    } else if (t == S1_BMZ_DropFire) {
        abi_BossMove();
        move_w(D(0), m68k_rd16(a0 + obBossY));
        sub_w(D(0), boss_mz_y + 0x1C);
        if (!gt()) {
            move_w(D(0), boss_mz_y + 0x1C);
            uint16_t vy = m68k_rd16(a0 + obVelY);
            tst_w(vy);
            if (vy) {                                   /* reached the low point: a fire bomb */
                clr16(a0 + obVelY);
                wr16_flags(a0 + bmz_timer, 80);
                bchg_m8(a0 + obStatus, 0);
                abi_FindFreeObj();
                if (flag(M68K_SR_Z)) {
                    uint32_t a1 = M68K.a[1];
                    wr16_flags(a1 + obX, m68k_rd16(a0 + obBossX));
                    wr16_flags(a1 + obY, m68k_rd16(a0 + obBossY));
                    add_m16(a1 + obY, 0x18);
                    wr8_flags(a1 + obID, 0x74);         /* id_BossFire */
                    wr8_flags(a1 + obSubtype, 1);
                }
            }
            sub_m16(a0 + bmz_timer, 1);                 /* .skip */
            if (flag(M68K_SR_Z)) addi_m8(a0 + obSubtype, 2);
        }
    } else call_routine(t);
done:;                                                  /* (a label before a declaration is C23) */
    uint8_t sub = (uint8_t)(m68k_rd8(a0 + obSubtype) & 6);
    m68k_wr8(a0 + obSubtype, sub); ccr_logic(sub, 8);
    bmz_ship_update(a0);
}

static void bmz_ship_main(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_BossMarble_ShipIndex, ob2ndRout);   /* jsr */
    if (t == S1_BMZ_ShipStart) {
        move_b(D(0), m68k_rd8(a0 + bmz_sine));
        addi_m8(a0 + bmz_sine, 2);
        abi_CalcSine();
        asr_w(D(0), 2);
        wr16_flags(a0 + obVelY, M68K.d[0]);
        wr16_flags(a0 + obVelX, 0xFF00);
        abi_BossMove();
        ccr_cmp(m68k_rd16(a0 + obBossX), boss_mz_x + 0x110, 16);
        if (flag(M68K_SR_Z)) {                          /* in the arena */
            addi_m8(a0 + ob2ndRout, 2);
            clr8(a0 + obSubtype);
            m68k_clr32(a0 + obVelX); ccr_logic(0, 32);
        }
        abi_RandomNumber();                             /* .continue */
        wr8_flags(a0 + bmz_lava, M68K.d[0]);
        bmz_ship_update(a0);
    } else if (t == S1_BMZ_ShipMove) bmz_ship_move(a0);
    else if (t == S1_BMZ_Explode) {
        sub_m16(a0 + bmz_timer, 1);
        if (!flag(M68K_SR_N)) abi_BossDefeated();
        else {                                          /* .transition */
            bset_m8(a0 + obStatus, 0);
            bclr_m8(a0 + obStatus, 7);
            clr16(a0 + obVelX);
            addi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + bmz_timer, 0xFFDA);         /* -38 */
            if (!tst8(S1_v_bossstatus)) {
                wr8_flags(S1_v_bossstatus, 1);
                clr16(a0 + obVelY);
            }
        }
    } else if (t == S1_BMZ_Recover) {
        add_m16(a0 + bmz_timer, 1);
        if (flag(M68K_SR_Z)) { clr16(a0 + obVelY); clr16(a0 + bmz_timer); }   /* .doneFalling */
        else if (flag(M68K_SR_N)) {                     /* falling */
            ccr_cmp(m68k_rd16(a0 + obBossY), boss_mz_y + 0x60, 16);
            if (!flag(M68K_SR_C)) { clr16(a0 + obVelY); clr16(a0 + bmz_timer); }
            else add_m16(a0 + obVelY, 0x18);
        } else {                                        /* .timerPositive */
            ccr_cmp(m68k_rd16(a0 + bmz_timer), 48, 16);
            if (flag(M68K_SR_C)) sub_m16(a0 + obVelY, 8);   /* .rise */
            else if (flag(M68K_SR_Z)) {                 /* .playMusic */
                clr16(a0 + obVelY);
                move_w(D(0), 0x83);                     /* bgm_MZ */
                abi_QueueSound1();
            } else {
                ccr_cmp(m68k_rd16(a0 + bmz_timer), 56, 16);
                if (!flag(M68K_SR_C)) addi_m8(a0 + ob2ndRout, 2);
            }
        }
        abi_BossMove();                                 /* .exit */
        bmz_ship_update(a0);
    } else if (t == S1_BMZ_Escape) {
        wr16_flags(a0 + obVelX, 0x500);
        wr16_flags(a0 + obVelY, 0xFFC0);
        ccr_cmp(m68k_rd16(S1_v_limitright2), boss_mz_end, 16);
        if (flag(M68K_SR_C)) add_m16(S1_v_limitright2, 2);
        else if (!(tst8(a0 + obRender) & 0x80)) {        /* BossMarble_ShipDel: FixBugs = 0 */
            abi_DeleteObject();
            if (s1_fixbugs) return;                     /* MOD(fixbugs): addq.l #4,sp */
            goto anim;
        }
        abi_BossMove();                                 /* .flee */
        bmz_ship_update(a0);
    } else call_routine(t);
anim:
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bmz_set_bits(uint32_t a0)                  /* BossMarble_SetBits */
{
    uint32_t a1 = m68k_rd32(a0 + bmz_parent);
    M68K.a[1] = a1;
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bmz_display(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    bmz_set_bits(a0);
}

static void bmz_face(uint32_t a0)
{
    moveq(D(0), 0);
    moveq(D(1), 1);
    uint32_t a1 = m68k_rd32(a0 + bmz_parent);
    M68K.a[1] = a1;
    move_b(D(0), m68k_rd8(a1 + ob2ndRout));
    sub_w(D(0), 2);
    bool hit_check = true;
    if (flag(M68K_SR_Z)) {                              /* moving: laughing while it drops fire */
        if (btst(m68k_rd8(a1 + obSubtype), 1)) {
            uint16_t vy = m68k_rd16(a1 + obVelY);
            tst_w(vy);
            if (!vy) { moveq(D(1), 4); hit_check = false; }
        }
    } else {
        sub_b(D(0), 2);                                 /* .checkSpecial */
        if (!flag(M68K_SR_N)) { moveq(D(1), 0x0A); hit_check = false; }
    }
    if (hit_check) {                                    /* .checkHitState */
        if (!tst8(a1 + obColType)) moveq(D(1), 5);
        else {
            ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 4, 8);
            if (!flag(M68K_SR_C)) moveq(D(1), 4);
        }
    }
    wr8_flags(a0 + obAnim, M68K.d[1]);                  /* .writeAnim */
    sub_b(D(0), 4);
    if (flag(M68K_SR_Z)) {                              /* escaping */
        wr8_flags(a0 + obAnim, 6);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    }
    bmz_display(a0);
}

static void bmz_flame(uint32_t a0)
{
    wr8_flags(a0 + obAnim, 7);
    uint32_t a1 = m68k_rd32(a0 + bmz_parent);
    M68K.a[1] = a1;
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 8, 8);
    if (!lt()) {
        wr8_flags(a0 + obAnim, 0x0B);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    } else {
        uint16_t vx = m68k_rd16(a1 + obVelX);           /* .checkMove */
        tst_w(vx);
        if (vx) wr8_flags(a0 + obAnim, 8);
    }
    bmz_display(a0);                                    /* BMZ_FlameDisp */
}

static void bmz_tube(uint32_t a0)
{
    uint32_t a1 = m68k_rd32(a0 + bmz_parent);
    M68K.a[1] = a1;
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 8, 8);
    if (flag(M68K_SR_Z) && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    wr32_flags(a0 + obMap, S1_Map_BossItems);           /* .skip */
    wr16_flags(a0 + obGfx, 0x246C);                     /* ArtTile_Eggman_Weapons | Tile_Pal2 */
    wr8_flags(a0 + obFrame, 4);
    bmz_set_bits(a0);
}

static void bmz_main(uint32_t a0)
{
    wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x0F);
    wr8_flags(a0 + obBossHits, 8);
    M68K.a[2] = S1_BossMarble_ObjData;
    M68K.a[1] = a0;
    moveq(D(1), 3);
    bool first = true;
    do {
        uint32_t a1;
        if (!first) {                                   /* BossMarble_Loop */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
            a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x73);                 /* id_BossMarble */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        }
        first = false;
        a1 = M68K.a[1];                                 /* BossMarble_LoadBoss */
        bclr_m8(a0 + obStatus, 0);
        clr8(a1 + ob2ndRout);
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obPriority, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a1 + obMap, S1_Map_Eggman);
        wr16_flags(a1 + obGfx, 0x0400);                 /* ArtTile_Eggman */
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obActWid, 64 / 2);
        wr32_flags(a1 + bmz_parent, a0);
    } while (dbf(1));
    bmz_ship_main(a0);
}

void obj_BossMarble(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BossMarble_Index, obRoutine);
    if (t == S1_BossMarble_Main) bmz_main(a0);
    else if (t == S1_BossMarble_ShipMain) bmz_ship_main(a0);
    else if (t == S1_BossMarble_FaceMain) bmz_face(a0);
    else if (t == S1_BossMarble_FlameMain) bmz_flame(a0);
    else if (t == S1_BossMarble_TubeMain) bmz_tube(a0);
    else jump_routine(t);
}

/* moveq #0,d0; move.b field(a0),d0; move.w Index(pc,d0.w),d0: the BossFire tables leave
 * the offset in d0 (s1_routine_target uses d1). */
static uint32_t routine_target_d0(uint32_t index, unsigned field)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[0] + field));
    move_w(D(0), m68k_rd16(index + sext_w(M68K.d[0])));
    return (index + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;
}

/* The boss's fire: a bomb that drops, then spreads into flames along the floor. */
static bool bfire_gone;                                /* MOD(fixbugs): BossFire_Delete2's addq.l #4,sp */

static void bfire_animate(void)                        /* BossFire_Animate: jmp AnimateSprite */
{
    M68K.a[1] = S1_Ani_Fire;
    abi_AnimateSprite();
    if (s1_fixbugs) abi_DisplaySprite();                /* MOD(fixbugs) */
}

static void bfire_temp(uint32_t a0)                    /* BossFire_TempFire */
{
    bset_m8(a0 + obGfx, 7);
    subi_m8(a0 + bfire_timer, 1);
    if (flag(M68K_SR_Z)) {
        wr8_flags(a0 + obAnim, 1);
        sub_m16(a0 + obY, 4);
        clr8(a0 + obColType);
    }
    bfire_animate();
}

static void bfire_action(uint32_t a0)
{
    uint32_t t = routine_target_d0(S1_BossFire_Index2, ob2ndRout);   /* jsr */
    if (t == S1_BossFire_Drop) {
        bset_m8(a0 + obStatus, 1);
        subi_m8(a0 + bfire_timer, 1);
        if (flag(M68K_SR_N)) {
            wr8_flags(a0 + obColType, 0x8B);            /* col_16x16 | col_hurt */
            clr8(a0 + obSubtype);
            add_m16(a0 + obVelY, 0x18);
            bclr_m8(a0 + obStatus, 1);
            abi_ObjFloorDist();
            tst_w(M68K.d[1]);
            if (lo_w(M68K.d[1]) & 0x8000) addi_m8(a0 + ob2ndRout, 2);
        }
    } else if (t == S1_BossFire_MakeFlame) {
        sub_m16(a0 + obY, 2);
        bset_m8(a0 + obGfx, 7);
        wr16_flags(a0 + obVelX, 0xA0);
        clr16(a0 + obVelY);
        wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
        wr8_flags(a0 + bfire_timer, 3);
        abi_FindNextFreeObj();
        if (flag(M68K_SR_Z)) {                          /* a copy going the other way */
            M68K.a[3] = M68K.a[1];
            M68K.a[2] = a0;
            moveq(D(0), 3);
            do {
                for (int i = 0; i < 4; i++) {
                    uint32_t v = m68k_rd32(M68K.a[2]); M68K.a[2] += 4;
                    wr32_flags(M68K.a[3], v); M68K.a[3] += 4;
                }
            } while (dbf(0));
            neg_m16(M68K.a[1] + obVelX);
            addi_m8(M68K.a[1] + ob2ndRout, 2);
        }
        addi_m8(a0 + ob2ndRout, 2);                     /* .advance */
    } else if (t == S1_BossFire_Duplicate) {
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!(lo_w(M68K.d[1]) & 0x8000)) addi_m8(a0 + ob2ndRout, 2);   /* off the edge */
        else {
            move_w(D(0), m68k_rd16(a0 + obX));
            cmp_w(M68K.d[0], boss_mz_x + 0x140);
            if (gt()) addi_m8(a0 + obRoutine, 2);       /* .advanceRout */
            else {
                move_w(D(1), m68k_rd16(a0 + obBossX));
                cmp_w(M68K.d[1], M68K.d[0]);
                if (!flag(M68K_SR_Z)) {
                    and_w(D(0), 0x10);
                    and_w(D(1), 0x10);
                    cmp_w(M68K.d[1], M68K.d[0]);
                    if (!flag(M68K_SR_Z)) {             /* every 16 px: a flame stays behind */
                        abi_FindNextFreeObj();          /* BossFire_Duplicate2 */
                        if (flag(M68K_SR_Z)) {
                            uint32_t a1 = M68K.a[1];
                            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                            wr8_flags(a1 + obID, 0x74);
                            wr16_flags(a1 + obSubtype, 103);   /* subtype 0, timer 103 */
                        }
                        wr16_flags(a0 + bfire_spreadX, m68k_rd16(a0 + obX));
                    }
                }
                wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));   /* .copyPosition */
            }
        }
    } else if (t == S1_BossFire_FallEdge) {
        bclr_m8(a0 + obStatus, 1);
        add_m16(a0 + obVelY, 0x24);
        move_w(D(0), m68k_rd16(a0 + obX));
        sub_w(D(0), m68k_rd16(a0 + bfire_spreadX));
        if (flag(M68K_SR_N)) neg_w(D(0));
        cmp_w(M68K.d[0], 0x12);                         /* .checkLava */
        if (flag(M68K_SR_Z)) bclr_m8(a0 + obGfx, 7);
        abi_ObjFloorDist();                             /* .checkImpact */
        tst_w(M68K.d[1]);
        if (lo_w(M68K.d[1]) & 0x8000) {
            subi_m8(a0 + bfire_timer, 1);
            if (flag(M68K_SR_Z)) { abi_DeleteObject(); bfire_gone = s1_fixbugs; return; }   /* BossFire_Delete2: FixBugs = 0 */
            clr16(a0 + obVelY);
            wr16_flags(a0 + obX, m68k_rd16(a0 + bfire_spreadX));
            wr16_flags(a0 + obY, m68k_rd16(a0 + obBossY));
            bset_m8(a0 + obGfx, 7);
            subi_m8(a0 + ob2ndRout, 2);
        }
    } else call_routine(t);
}

static void bfire_action_full(uint32_t a0)             /* BossFire_Action */
{
    bfire_gone = false;
    bfire_action(a0);
    if (bfire_gone) return;
    abi_SpeedToPos();
    M68K.a[1] = S1_Ani_Fire;
    abi_AnimateSprite();
    ccr_cmp(m68k_rd16(a0 + obY), boss_mz_y + 0xD8, 16);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) abi_DeleteObject();   /* bhi BossFire_Delete */
    else if (s1_fixbugs) abi_DisplaySprite();           /* MOD(fixbugs) */
}

void obj_BossFire(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target_d0(S1_BossFire_Index, obRoutine);   /* jsr (FixBugs = 0) */
    if (t == S1_BossFire_Main) {
        wr8_flags(a0 + obHeight, 16 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        wr32_flags(a0 + obMap, S1_Map_Fire);
        wr16_flags(a0 + obGfx, 0x0345);                 /* ArtTile_MZ_Fireball */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 5);
        wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
        wr8_flags(a0 + obActWid, 16 / 2);
        addi_m8(a0 + obRoutine, 2);
        if (!tst8(a0 + obSubtype)) {                    /* a flame left behind */
            wr8_flags(a0 + obColType, 0x8B);
            addi_m8(a0 + obRoutine, 2);
            bfire_temp(a0);
        } else {
            wr8_flags(a0 + bfire_timer, 30);            /* .setupSpawn */
            move_w(D(0), 0xAE);                         /* sfx_Fireball */
            abi_QueueSound2();
            bfire_action_full(a0);
        }
    } else if (t == S1_BossFire_Action) bfire_action_full(a0);
    else if (t == S1_BossFire_TempFire) bfire_temp(a0);
    else if (t == S1_BossFire_TempFireDel) abi_DeleteObject();
    else call_routine(t);
    if (s1_fixbugs) return;                             /* MOD(fixbugs): jmp */
    abi_DisplaySprite();                                /* jmp (DisplaySprite).l */
}

/* ---- Spring Yard's boss ($75): it lifts the block under Sonic with its spike and breaks
 * it; the blocks ($76) ------------------------------------------------------------------ */
enum { boss_syz_x = 0x2C00, boss_syz_y = 0x4CC, boss_syz_end = 0x2C00 + 0x140,
       bsyz_cmd = 0x29, bsyz_parent = 0x34, bsyz_block = 0x34, bsyz_ptr = 0x36,
       bsyz_timer = 0x3C, bsyz_phase = 0x3D, bsyz_sine = 0x3F };

static void bsyz_status_update(uint32_t a0)            /* BSYZ_StatusUpdate */
{
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), boss_syz_x);
    lsr_w(D(0), 5);
    wr8_flags(a0 + bsyz_block, M68K.d[0]);
    ccr_cmp(m68k_rd8(a0 + ob2ndRout), 6, 8);
    if (!flag(M68K_SR_C)) return;
    if (tst8(a0 + obStatus) & 0x80) {                   /* BSYZ_Defeated */
        moveq(D(0), 100);
        abi_AddPoints();
        wr8_flags(a0 + ob2ndRout, 6);
        wr16_flags(a0 + bsyz_timer, 180);
        clr16(a0 + obVelX);
        return;
    }
    if (tst8(a0 + obColType)) return;
    if (!tst8(a0 + obBossFlash)) {
        wr8_flags(a0 + obBossFlash, 0x20);
        move_w(D(0), 0xAC);                             /* sfx_HitBoss */
        abi_QueueSound2();
    }
    M68K.a[1] = sext_w(0xFB22);                         /* .flash: v_palette+$22 */
    moveq(D(0), 0);
    if (!tst16(M68K.a[1])) move_w(D(0), 0x0EEE);
    wr16_flags(M68K.a[1], M68K.d[0]);                   /* .writeColor */
    subi_m8(a0 + obBossFlash, 1);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0x0F);
}

static void bsyz_move_update(uint32_t a0)              /* BSYZ_MoveUpdate */
{
    abi_BossMove();
    wr16_flags(a0 + obY, m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    bsyz_status_update(a0);
}

static void bsyz_calc_sine(uint32_t a0)                /* BSYZ_CalcSine */
{
    move_b(D(0), m68k_rd8(a0 + bsyz_sine));
    addi_m8(a0 + bsyz_sine, 2);
    abi_CalcSine();
    asr_w(D(0), 2);
    wr16_flags(a0 + obVelY, M68K.d[0]);
    bsyz_move_update(a0);
}

static void bsyz_find_blocks(uint32_t a0)              /* the block under the ship (FixBugs = 0) */
{
    clr16(a0 + bsyz_ptr);
    M68K.a[1] = sext_w(FIX(0xD800u, 0xD040u));   /* MOD(fixbugs): v_lvlobjspace */                         /* v_objspace + object_size */
    moveq(D(0), FIX((0xF000 - 0xD800) / 0x40 - 1, (0x2000 - 0x40) / 0x40 / 2 - 1));
    moveq(D(1), 0x76);                                  /* id_BossBlock */
    move_b(D(2), m68k_rd8(a0 + bsyz_block));
    do {
        uint32_t a1 = M68K.a[1];
        cmp_b(M68K.d[1], m68k_rd8(a1 + obID));
        if (flag(M68K_SR_Z)) {
            cmp_b(M68K.d[2], m68k_rd8(a1 + obSubtype));
            if (flag(M68K_SR_Z)) { wr16_flags(a0 + bsyz_ptr, a1); return; }
        }
        M68K.a[1] = a1 + 0x40;                          /* .skip */
    } while (dbf(0));
}

static void bsyz_ship_move(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + obBossX));
    wr16_flags(a0 + obVelX, 0x140);
    bool flip;
    if (!btst(m68k_rd8(a0 + obStatus), 0)) {
        neg_m16(a0 + obVelX);
        cmp_w(M68K.d[0], boss_syz_x + 8);
        flip = !gt();
    } else {
        cmp_w(M68K.d[0], boss_syz_x + 0x138);          /* .checkRight */
        flip = !lt();
    }
    if (flip) { bchg_m8(a0 + obStatus, 0); clr8(a0 + bsyz_phase); }
    sub_w(D(0), boss_syz_x + 0x10);                     /* .dropSetup */
    and_w(D(0), 0x1F);
    sub_w(D(0), 0x1F);
    if (flag(M68K_SR_N)) neg_w(D(0));
    sub_w(D(0), 1);                                     /* .skip: only over a block's centre */
    if (!gt() && !tst8(a0 + bsyz_phase)) {
        move_w(D(1), m68k_rd16(S1_v_player + obX));
        sub_w(D(1), boss_syz_x);
        asr_w(D(1), 5);
        cmp_b(M68K.d[1], m68k_rd8(a0 + bsyz_block));
        if (flag(M68K_SR_Z)) {                          /* Sonic under it: drop */
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + bsyz_block));
            uint32_t five = 5;
            asl_w_reg(D(0), five);
            add_w(D(0), boss_syz_x + 0x10);
            wr16_flags(a0 + obBossX, M68K.d[0]);
            bsyz_find_blocks(a0);
            addi_m8(a0 + ob2ndRout, 2);
            clr16(a0 + obSubtype);
            clr16(a0 + obVelX);
        }
    }
    bsyz_calc_sine(a0);                                 /* .exit */
}

/* BSYZ_Lift's and BSYZ_BreakBlock's last steps: Y with d0's shake, X; the status. */
static void bsyz_set_position(uint32_t a0)
{
    add_w(D(0), m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obY, M68K.d[0]);
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    bsyz_status_update(a0);
}

static void bsyz_attack(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    move_w(D(0), m68k_rd16(S1_BSYZ_Attack_Index + sext_w(M68K.d[0])));
    uint32_t t = (S1_BSYZ_Attack_Index + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;   /* jmp */
    if (t == S1_BSYZ_Descend) {
        wr16_flags(a0 + obVelY, 0x180);
        move_w(D(0), m68k_rd16(a0 + obBossY));
        cmp_w(M68K.d[0], boss_syz_y + 0x8A);
        if (!flag(M68K_SR_C)) {                         /* down at the blocks */
            wr16_flags(a0 + obBossY, boss_syz_y + 0x8A);
            clr16(a0 + bsyz_timer);
            moveq(D(0), -1);
            move_w(D(0), m68k_rd16(a0 + bsyz_ptr));
            if (!flag(M68K_SR_Z)) {                     /* grab the block */
                uint32_t a1 = M68K.a[1] = M68K.d[0];
                wr8_flags(a1 + bsyz_cmd, 0xFF);
                wr8_flags(a0 + bsyz_cmd, 0xFF);
                wr32_flags(a1 + bsyz_parent, a0);
                wr16_flags(a0 + bsyz_timer, 50);
            }
            clr16(a0 + obVelY);                         /* .lift */
            addi_m8(a0 + obSubtype, 2);
        }
        bsyz_move_update(a0);
    } else if (t == S1_BSYZ_Lift) {
        sub_m16(a0 + bsyz_timer, 1);
        if (flag(M68K_SR_N)) {
            addi_m8(a0 + obSubtype, 2);
            wr16_flags(a0 + obVelY, 0xF800);            /* -$800 */
            if (!tst16(a0 + bsyz_ptr)) asr_m16(a0 + obVelY);   /* no block: half as fast */
            moveq(D(0), 0);
        } else {                                        /* .shakeCheck */
            moveq(D(0), 0);
            ccr_cmp(m68k_rd16(a0 + bsyz_timer), 30, 16);
            if (!gt()) {
                moveq(D(0), 2);
                if (btst(m68k_rd8(a0 + bsyz_phase), 1)) neg_w(D(0));
            }
        }
        bsyz_set_position(a0);                          /* .movePosition */
    } else if (t == S1_BSYZ_LiftStop) {
        move_w(D(0), boss_syz_y + 0xE);
        if (tst16(a0 + bsyz_ptr)) sub_w(D(0), 0x18);
        cmp_w(M68K.d[0], m68k_rd16(a0 + obBossY));      /* .checkPosition */
        if (!lt()) {
            wr16_flags(a0 + bsyz_timer, 8);
            if (tst16(a0 + bsyz_ptr)) wr16_flags(a0 + bsyz_timer, 45);
            addi_m8(a0 + obSubtype, 2);                 /* .skip */
            clr16(a0 + obVelY);
        } else {                                        /* .checkSpeed */
            ccr_cmp(m68k_rd16(a0 + obVelY), 0xFFC0, 16);
            if (lt()) add_m16(a0 + obVelY, 0xC);
        }
        bsyz_move_update(a0);
    } else if (t == S1_BSYZ_BreakBlock) {
        sub_m16(a0 + bsyz_timer, 1);
        bool update = true;
        if (!gt()) {
            if (flag(M68K_SR_N)) {                      /* .endAttack */
                ccr_cmp(m68k_rd16(a0 + bsyz_timer), 0xFFE2, 16);   /* -30 */
                if (flag(M68K_SR_Z)) {
                    clr8(a0 + bsyz_cmd);
                    subi_m8(a0 + ob2ndRout, 2);
                    wr8_flags(a0 + bsyz_phase, 0xFF);
                    update = false;
                }
            } else {                                    /* 0: the block breaks */
                moveq(D(0), -1);
                move_w(D(0), m68k_rd16(a0 + bsyz_ptr));
                if (!flag(M68K_SR_Z)) {
                    uint32_t a1 = M68K.a[1] = M68K.d[0];
                    wr8_flags(a1 + bsyz_cmd, 0x0A);
                }
                clr16(a0 + bsyz_ptr);                   /* .skip */
            }
        }
        if (update) {                                   /* .updatePosition */
            moveq(D(0), 1);
            if (tst16(a0 + bsyz_ptr)) moveq(D(0), 2);
            ccr_cmp(m68k_rd16(a0 + obBossY), boss_syz_y + 0xE, 16);   /* .clampRestY */
            if (!flag(M68K_SR_Z)) {
                if (!lt()) neg_w(D(0));
                tst16(a0 + bsyz_ptr);                   /* .applyMove */
                add_m16(a0 + obBossY, lo_w(M68K.d[0]));
            }
            moveq(D(0), 0);                             /* .shakeOffset */
            if (tst16(a0 + bsyz_ptr)) {
                moveq(D(0), 2);
                if (btst(m68k_rd8(a0 + bsyz_phase), 0)) neg_w(D(0));
            }
            bsyz_set_position(a0);                      /* .setPosition */
        } else bsyz_status_update(a0);                  /* .exit */
    } else jump_routine(t);
}

static void bsyz_ship_main(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_BossSpringYard_ShipIndex, ob2ndRout);   /* jsr */
    if (t == S1_BSYZ_ShipStart) {
        wr16_flags(a0 + obVelX, 0xFF00);
        ccr_cmp(m68k_rd16(a0 + obBossX), boss_syz_x + 0x138, 16);
        if (flag(M68K_SR_C)) addi_m8(a0 + ob2ndRout, 2);
        bsyz_calc_sine(a0);
    } else if (t == S1_BSYZ_ShipMove) bsyz_ship_move(a0);
    else if (t == S1_BSYZ_Attack) bsyz_attack(a0);
    else if (t == S1_BSYZ_Explode) {
        sub_m16(a0 + bsyz_timer, 1);
        if (!flag(M68K_SR_N)) abi_BossDefeated();
        else {                                          /* .transition */
            addi_m8(a0 + ob2ndRout, 2);
            clr16(a0 + obVelY);
            bset_m8(a0 + obStatus, 0);
            bclr_m8(a0 + obStatus, 7);
            clr16(a0 + obVelX);
            wr16_flags(a0 + bsyz_timer, 0xFFFF);
            if (!tst8(S1_v_bossstatus)) wr8_flags(S1_v_bossstatus, 1);
            bsyz_status_update(a0);
        }
    } else if (t == S1_BSYZ_Recover) {
        add_m16(a0 + bsyz_timer, 1);
        if (flag(M68K_SR_Z)) clr16(a0 + obVelY);        /* .doneFalling */
        else if (flag(M68K_SR_N)) add_m16(a0 + obVelY, 0x18);
        else {                                          /* .timerPositive */
            ccr_cmp(m68k_rd16(a0 + bsyz_timer), 32, 16);
            if (flag(M68K_SR_C)) sub_m16(a0 + obVelY, 8);   /* .rise */
            else if (flag(M68K_SR_Z)) {                 /* .playMusic */
                clr16(a0 + obVelY);
                move_w(D(0), 0x85);                     /* bgm_SYZ */
                abi_QueueSound1();
            } else {
                ccr_cmp(m68k_rd16(a0 + bsyz_timer), 42, 16);
                if (!flag(M68K_SR_C)) addi_m8(a0 + ob2ndRout, 2);
            }
        }
        bsyz_move_update(a0);                           /* .exit */
    } else if (t == S1_BSYZ_Escape) {
        wr16_flags(a0 + obVelX, 0x400);
        wr16_flags(a0 + obVelY, 0xFFC0);
        bool flee = true;
        ccr_cmp(m68k_rd16(S1_v_limitright2), boss_syz_end, 16);
        if (flag(M68K_SR_C)) add_m16(S1_v_limitright2, 2);
        else if (!(tst8(a0 + obRender) & 0x80)) {      /* ShipDelete (FixBugs = 0): back here, */
            abi_DeleteObject();                         /* animated and displayed all the same */
            if (s1_fixbugs) return;                     /* MOD(fixbugs): addq.l #4,sp */
            flee = false;
        }
        if (flee) {                                     /* .flee */
            abi_BossMove();
            bsyz_calc_sine(a0);
        }
    } else call_routine(t);
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bsyz_display(uint32_t a0)                  /* BossSpringYard_Display (a1: the ship) */
{
    uint32_t a1 = M68K.a[1];
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bsyz_setup_anim(uint32_t a0)               /* BossSpringYard_SetupAnim */
{
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bsyz_parent);
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    bsyz_display(a0);
}

static void bsyz_face_chk_hit(uint32_t a1)             /* BSYZ_Face_ChkHit */
{
    if (!tst8(a1 + obColType)) { moveq(D(1), 5); return; }
    ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 4, 8);   /* .checkSonicState */
    if (!flag(M68K_SR_C)) moveq(D(1), 4);
}

static void bsyz_face(uint32_t a0)
{
    moveq(D(1), 1);
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bsyz_parent);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a1 + ob2ndRout));
    move_w(D(0), m68k_rd16(S1_BSYZ_FaceMain_Index + sext_w(M68K.d[0])));
    uint32_t t = (S1_BSYZ_FaceMain_Index + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;   /* jsr */
    if (t == S1_BSYZ_Face_ChkHit) bsyz_face_chk_hit(a1);
    else if (t == S1_BSYZ_Face_Defeat) moveq(D(1), 0xA);
    else if (t == S1_BSYZ_Face_Escape) moveq(D(1), 6);
    else if (t == S1_BSYZ_Face_Attack) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a1 + obSubtype));
        move_w(D(0), m68k_rd16(S1_BSYZ_FaceAttack_Index + sext_w(M68K.d[0])));
        uint32_t u = (S1_BSYZ_FaceAttack_Index + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;   /* jmp */
        if (u == S1_BSYZ_Face_Attack_Lift) { moveq(D(1), 6); bsyz_face_chk_hit(a1); }
        else if (u == S1_BSYZ_Face_Attack_Other) bsyz_face_chk_hit(a1);
        else jump_routine(u);
    } else call_routine(t);
    a1 = M68K.a[1];
    wr8_flags(a0 + obAnim, M68K.d[1]);
    move_b(D(0), m68k_rd8(a0));
    cmp_b(M68K.d[0], m68k_rd8(a1));
    if (!flag(M68K_SR_Z)) { abi_DeleteObject(); return; }   /* the ship is gone */
    bsyz_setup_anim(a0);
}

static void bsyz_flame(uint32_t a0)
{
    wr8_flags(a0 + obAnim, 7);
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bsyz_parent);
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 0xA, 8);
    if (flag(M68K_SR_Z)) {                              /* escaping */
        wr8_flags(a0 + obAnim, 0xB);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    } else if (tst16(a1 + obVelX)) wr8_flags(a0 + obAnim, 8);   /* .checkMove */
    bsyz_setup_anim(a0);
}

static void bsyz_spike(uint32_t a0)
{
    wr32_flags(a0 + obMap, S1_Map_BossItems);
    wr16_flags(a0 + obGfx, 0x246C);                     /* ArtTile_Eggman_Weapons | Tile_Pal2 */
    wr8_flags(a0 + obFrame, 5);
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bsyz_parent);
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 0xA, 8);
    if (flag(M68K_SR_Z) && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));          /* .spikeMove */
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    move_w(D(0), m68k_rd16(a0 + bsyz_timer));
    bool retract = true;
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 4, 8);
    if (flag(M68K_SR_Z)) {                              /* attacking */
        retract = false;
        ccr_cmp(m68k_rd8(a1 + obSubtype), 6, 8);
        if (flag(M68K_SR_Z)) {                          /* .checkBreakTimer */
            if (tst16(a1 + bsyz_timer) & 0x8000) retract = true;
        } else if (!tst8(a1 + obSubtype)) {             /* descending: out */
            cmp_w(M68K.d[0], 0x94);
            if (lt()) add_w(D(0), 7);
        }
    }
    if (retract) {                                      /* .retract */
        tst_w(M68K.d[0]);
        if (gt()) sub_w(D(0), 5);
    }
    wr16_flags(a0 + bsyz_timer, M68K.d[0]);             /* .applyPosition */
    asr_w(D(0), 2);
    add_m16(a0 + obY, lo_w(M68K.d[0]));
    wr8_flags(a0 + obActWid, 16 / 2);
    wr8_flags(a0 + obHeight, 24 / 2);
    clr8(a0 + obColType);
    a1 = M68K.a[1] = m68k_rd32(a0 + bsyz_parent);
    if (tst8(a1 + obColType) && !tst8(a1 + bsyz_cmd))
        wr8_flags(a0 + obColType, 0x84);                /* col_8x32 | col_hurt */
    bsyz_display(a0);                                   /* .display */
}

static void bsyz_main(uint32_t a0)
{
    wr16_flags(a0 + obX, boss_syz_x + 0x1B0);
    wr16_flags(a0 + obY, boss_syz_y + 0xE);
    wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x0F);                    /* col_48x48 | col_boss */
    wr8_flags(a0 + obBossHits, 8);
    M68K.a[2] = S1_BossSpringYard_ObjData;
    M68K.a[1] = a0;
    moveq(D(1), 3);
    bool first = true;
    do {
        uint32_t a1;
        if (!first) {                                   /* BossSpringYard_Loop */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
            a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x75);                 /* id_BossSpringYard */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        }
        first = false;
        a1 = M68K.a[1];                                 /* BossSpringYard_LoadBoss */
        bclr_m8(a0 + obStatus, 0);
        clr8(a1 + ob2ndRout);
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obPriority, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a1 + obMap, S1_Map_Eggman);
        wr16_flags(a1 + obGfx, 0x0400);                 /* ArtTile_Eggman */
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obActWid, 64 / 2);
        wr32_flags(a1 + bsyz_parent, a0);
    } while (dbf(1));
    bsyz_ship_main(a0);
}

void obj_BossSpringYard(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BossSpringYard_Index, obRoutine);
    if (t == S1_BossSpringYard_Main) bsyz_main(a0);
    else if (t == S1_BossSpringYard_ShipMain) bsyz_ship_main(a0);
    else if (t == S1_BossSpringYard_FaceMain) bsyz_face(a0);
    else if (t == S1_BossSpringYard_FlameMain) bsyz_flame(a0);
    else if (t == S1_BossSpringYard_SpikeMain) bsyz_spike(a0);
    else jump_routine(t);
}

/* The blocks: ten in a row at Y $582, subtype and BossSpringYard_ChildCmd = the index. */
static void bblock_break(uint32_t a0)                  /* BossBlock_Break: four fragments */
{
    M68K.a[4] = S1_BossBlock_FragSpeed;
    M68K.a[5] = S1_BossBlock_FragPos;
    moveq(D(4), 1);
    moveq(D(1), 3);
    moveq(D(2), 0x38);                                  /* gravity (unused) */
    addi_m8(a0 + obRoutine, 2);
    wr8_flags(a0 + obActWid, 16 / 2);
    wr8_flags(a0 + obHeight, 16 / 2);
    M68K.a[1] = a0;
    bool first = true;
    do {
        if (!first) {                                   /* BossBlock_LoopFrag */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* BossBlock_MakeFrag */
        M68K.a[2] = a0;
        M68K.a[3] = a1;
        moveq(D(3), 3);
        do {
            for (int i = 0; i < 4; i++) {
                uint32_t v = m68k_rd32(M68K.a[2]); M68K.a[2] += 4;
                m68k_wr32(M68K.a[3], v); M68K.a[3] += 4;
                ccr_logic(v, 32);
            }
        } while (dbf(3));
        wr16_flags(a1 + obVelX, m68k_rd16(M68K.a[4])); M68K.a[4] += 2;
        wr16_flags(a1 + obVelY, m68k_rd16(M68K.a[4])); M68K.a[4] += 2;
        move_w(D(3), m68k_rd16(M68K.a[5])); M68K.a[5] += 2;
        add_m16(a1 + obX, lo_w(M68K.d[3]));
        move_w(D(3), m68k_rd16(M68K.a[5])); M68K.a[5] += 2;
        add_m16(a1 + obY, lo_w(M68K.d[3]));
        wr8_flags(a1 + obFrame, M68K.d[4]);
        add_w(D(4), 1);                                 /* addq.w #1,d4 */
    } while (dbf(1));
    move_w(D(0), 0xCB);                                 /* BossBlock_Done: sfx_WallSmash */
    abi_QueueSound2();
}

void obj_BossBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BossBlock_Index, obRoutine);
    if (t == S1_BossBlock_Main) {
        moveq(D(4), 0);
        move_w(D(5), boss_syz_x + 0x10);
        moveq(D(6), 9);
        M68K.a[1] = a0;
        bool first = true;
        do {
            if (!first) {                               /* BossBlock_Loop */
                abi_FindFreeObj();
                if (!flag(M68K_SR_Z)) return;
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* BossBlock_MakeBlock */
            wr8_flags(a1 + obID, 0x76);                 /* id_BossBlock */
            wr32_flags(a1 + obMap, S1_Map_BossBlock);
            wr16_flags(a1 + obGfx, 0x4000);             /* ArtTile_Level | Tile_Pal3 */
            wr8_flags(a1 + obRender, 4);
            wr8_flags(a1 + obActWid, 32 / 2);
            wr8_flags(a1 + obHeight, 32 / 2);
            wr8_flags(a1 + obPriority, 3);
            wr16_flags(a1 + obX, M68K.d[5]);
            wr16_flags(a1 + obY, 0x582);
            wr16_flags(a1 + obSubtype, M68K.d[4]);
            add_w(D(4), 0x101);
            add_w(D(5), 0x20);
            addi_m8(a1 + obRoutine, 2);
        } while (dbf(6));
        return;                                         /* BossBlock_ExitLoop */
    }
    if (t == S1_BossBlock_Action) {
        move_b(D(0), m68k_rd8(a0 + bsyz_cmd));
        cmp_b(M68K.d[0], m68k_rd8(a0 + obSubtype));
        if (flag(M68K_SR_Z)) {                          /* BossBlock_Solid */
            move_w(D(1), 16 + 0xB);                     /* sonic_solid_width */
            move_w(D(2), 16);
            move_w(D(3), 17);
            move_w(D(4), m68k_rd16(a0 + obX));
            abi_SolidObject();
        } else {
            bool brk = true;
            ccr_logic(lo_b(M68K.d[0]), 8);              /* tst.b d0 */
            if (flag(M68K_SR_N)) {                      /* .blockGrabbed */
                uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bsyz_parent);
                if (tst8(a1 + obBossHits)) {
                    brk = false;
                    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
                    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
                    add_m16(a0 + obY, 44);
                    ccr_cmp(a1, sext_w(a0 & 0xFFFF), 32);   /* cmpa.w a0,a1 */
                    if (!flag(M68K_SR_C)) {             /* the ship after the block: */
                        move_w(D(0), m68k_rd16(a1 + obVelY));   /* this frame's move too */
                        ext_l(D(0));
                        asr_l(D(0), 8);
                        add_m16(a0 + obY, lo_w(M68K.d[0]));
                    }
                }
            }
            if (brk) bblock_break(a0);                  /* .break */
        }
        abi_DisplaySprite();                            /* BossBlock_Display */
    } else if (t == S1_BossBlock_Frag) {
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
        abi_ObjectFall();
        abi_DisplaySprite();
    } else jump_routine(t);
}

/* ---- Star Light's boss ($7A): it drops spikeballs ($7B) on the seesaws; a ball thrown
 * back up hits it ------------------------------------------------------------------------ */
void abi_Sonic_ChkRoll(void);
void abi_SpeedToPos(void);
void abi_ObjectFall(void);
enum { boss_slz_x = 0x2000, boss_slz_y = 0x210, boss_slz_end = 0x2000 + 0x160,
       bslz_saws = 0x2A, bslz_parent = 0x34, bslz_side = 0x3A, bslz_timer = 0x3C, bslz_sine = 0x3F,
       bball_sawY = 0x34, bball_saw = 0x3C, see_landspeed_ = 0x38, obDelayAni = 0x1F,
       obTimeFrame = 0x1E, obSubpixelX = 0x0A, obSubpixelY = 0x0E, jumping_ = 0x3C };

static void bslz_status_update(uint32_t a0)            /* BSLZ_StatusUpdate */
{
    ccr_cmp(m68k_rd8(a0 + ob2ndRout), 6, 8);
    if (!flag(M68K_SR_C)) return;
    if (tst8(a0 + obStatus) & 0x80) {                   /* BSLZ_Defeated */
        moveq(D(0), 100);
        abi_AddPoints();
        wr8_flags(a0 + ob2ndRout, 6);
        wr8_flags(a0 + bslz_timer, 120);
        clr16(a0 + obVelX);
        return;
    }
    if (tst8(a0 + obColType)) return;
    if (!tst8(a0 + obBossFlash)) {
        wr8_flags(a0 + obBossFlash, 0x20);
        move_w(D(0), 0xAC);                             /* sfx_HitBoss */
        abi_QueueSound2();
    }
    M68K.a[1] = sext_w(0xFB22);                         /* .flash: v_palette+$22 */
    moveq(D(0), 0);
    if (!tst16(M68K.a[1])) move_w(D(0), 0x0EEE);
    wr16_flags(M68K.a[1], M68K.d[0]);
    subi_m8(a0 + obBossFlash, 1);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0x0F);
}

static void bslz_ship_update(uint32_t a0)              /* BSLZ_ShipUpdate: bobbing */
{
    abi_BossMove();
    move_b(D(0), m68k_rd8(a0 + bslz_sine));
    addi_m8(a0 + bslz_sine, 2);
    abi_CalcSine();
    asr_w(D(0), 6);
    add_w(D(0), m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obY, M68K.d[0]);
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    bslz_status_update(a0);
}

static void bslz_move_update(uint32_t a0)              /* BSLZ_MoveUpdate */
{
    abi_BossMove();
    wr16_flags(a0 + obY, m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    bslz_status_update(a0);
}

static void bslz_ship_move(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + obBossX));
    wr16_flags(a0 + obVelX, 0x200);
    bool flip;
    if (!btst(m68k_rd8(a0 + obStatus), 0)) {
        neg_m16(a0 + obVelX);
        cmp_w(M68K.d[0], boss_slz_x + 8);
        flip = !gt();
    } else {
        cmp_w(M68K.d[0], boss_slz_x + 0x138);           /* .checkRight */
        flip = !lt();
    }
    if (flip) bchg_m8(a0 + obStatus, 0);
    move_w(D(0), m68k_rd16(a0 + obX));                  /* .dropSetup */
    moveq(D(1), -1);
    moveq(D(2), 2);
    M68K.a[2] = a0 + bslz_saws;
    moveq(D(4), 0x28);
    if (tst16(a0 + obVelX) & 0x8000) neg_w(D(4));
    do {                                                /* .findSeesaw */
        move_w(D(1), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        uint32_t a3 = M68K.a[3] = M68K.d[1];
        if (!btst(m68k_rd8(a3 + obStatus), 3)) {        /* nobody on it */
            move_w(D(3), m68k_rd16(a3 + obX));
            add_w(D(3), M68K.d[4]);
            sub_w(D(3), M68K.d[0]);
            if (flag(M68K_SR_Z)) {                      /* .prepDrop: over its raised end */
                wr8_flags(a0 + obSubtype, M68K.d[2]);
                addi_m8(a0 + ob2ndRout, 2);
                wr8_flags(a0 + bslz_timer, 40);
                bslz_ship_update(a0);
                return;
            }
        }
    } while (dbf(2));                                   /* .skip */
    wr8_flags(a0 + obSubtype, M68K.d[2]);
    bslz_ship_update(a0);
}

static void bslz_make_ball(uint32_t a0)                /* BSLZ_MakeBall */
{
    bool abort = false;
    ccr_cmp(m68k_rd8(a0 + bslz_timer), 40, 8);
    if (flag(M68K_SR_Z)) {
        moveq(D(0), -1);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        ext_w(D(0));
        if (flag(M68K_SR_N)) abort = true;
        else {
            sub_w(D(0), 2);
            neg_w(D(0));
            add_w(D(0), M68K.d[0]);
            M68K.a[1] = a0 + bslz_saws;
            move_w(D(0), m68k_rd16(M68K.a[1] + sext_w(M68K.d[0])));
            uint32_t a2 = M68K.a[2] = M68K.d[0];
            M68K.a[1] = sext_w(FIX(0xD800u, 0xD040u));   /* MOD(fixbugs): v_lvlobjspace */                 /* v_objspace + object_size (FixBugs = 0) */
            moveq(D(1), FIX((0xF000 - 0xD800) / 0x40 - 1, (0x2000 - 0x40) / 0x40 / 2 - 1));
            do {                                        /* .checkForBall: one on that seesaw? */
                ccr_cmp(M68K.d[0], m68k_rd32(M68K.a[1] + bball_saw), 32);
                if (flag(M68K_SR_Z)) { abort = true; break; }
                M68K.a[1] += 0x40;
            } while (dbf(1));
            if (!abort) {
                M68K.a[0] = a2;                         /* move.l a0,-(sp); lea (a2),a0 */
                abi_FindNextFreeObj();
                M68K.a[0] = a0;                         /* movea.l (sp)+,a0 */
                if (!flag(M68K_SR_Z)) abort = true;
                else {
                    uint32_t a1 = M68K.a[1];
                    wr8_flags(a1 + obID, 0x7B);         /* id_BossSpikeball */
                    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                    add_m16(a1 + obY, 0x20);
                    wr8_flags(a1 + obStatus, m68k_rd8(a2 + obStatus));
                    wr32_flags(a1 + bball_saw, a2);
                }
            }
        }
    }
    if (!abort) {                                       /* .subtractTime */
        subi_m8(a0 + bslz_timer, 1);
        if (!flag(M68K_SR_Z)) { bslz_status_update(a0); return; }
    }
    subi_m8(a0 + ob2ndRout, 2);                         /* .abortDrop */
    bslz_ship_update(a0);
}

static void bslz_ship_main(uint32_t a0)
{
    uint32_t t = routine_target_d0(S1_BossStarLight_ShipIndex, ob2ndRout);   /* jsr */
    if (t == S1_BSLZ_ShipStart) {
        wr16_flags(a0 + obVelX, 0xFF00);
        ccr_cmp(m68k_rd16(a0 + obBossX), boss_slz_x + 0x120, 16);
        if (flag(M68K_SR_C)) addi_m8(a0 + ob2ndRout, 2);
        bslz_ship_update(a0);
    } else if (t == S1_BSLZ_ShipMove) bslz_ship_move(a0);
    else if (t == S1_BSLZ_MakeBall) bslz_make_ball(a0);
    else if (t == S1_BSLZ_Explode) {
        subi_m8(a0 + bslz_timer, 1);
        if (!flag(M68K_SR_N)) abi_BossDefeated();
        else {                                          /* .transition */
            addi_m8(a0 + ob2ndRout, 2);
            clr16(a0 + obVelY);
            bset_m8(a0 + obStatus, 0);
            bclr_m8(a0 + obStatus, 7);
            clr16(a0 + obVelX);
            wr8_flags(a0 + bslz_timer, 0xE8);           /* -24 */
            if (!tst8(S1_v_bossstatus)) wr8_flags(S1_v_bossstatus, 1);
            bslz_status_update(a0);
        }
    } else if (t == S1_BSLZ_Recover) {
        addi_m8(a0 + bslz_timer, 1);
        if (flag(M68K_SR_Z)) clr16(a0 + obVelY);        /* .doneFalling */
        else if (flag(M68K_SR_N)) add_m16(a0 + obVelY, 0x18);
        else {                                          /* .timerPositive */
            ccr_cmp(m68k_rd8(a0 + bslz_timer), 32, 8);
            if (flag(M68K_SR_C)) sub_m16(a0 + obVelY, 8);   /* .rise */
            else if (flag(M68K_SR_Z)) {                 /* .playMusic */
                clr16(a0 + obVelY);
                move_w(D(0), 0x84);                     /* bgm_SLZ */
                abi_QueueSound1();
            } else {
                ccr_cmp(m68k_rd8(a0 + bslz_timer), 42, 8);
                if (!flag(M68K_SR_C)) addi_m8(a0 + ob2ndRout, 2);
            }
        }
        bslz_move_update(a0);                           /* .exit */
    } else if (t == S1_BSLZ_Escape) {
        wr16_flags(a0 + obVelX, 0x400);
        wr16_flags(a0 + obVelY, 0xFFC0);
        bool flee = true;
        ccr_cmp(m68k_rd16(S1_v_limitright2), boss_slz_end, 16);
        if (flag(M68K_SR_C)) add_m16(S1_v_limitright2, 2);
        else if (!(tst8(a0 + obRender) & 0x80)) {      /* BossStarLight_Delete (FixBugs = 0): back */
            abi_DeleteObject();                         /* here, animated and displayed */
            if (s1_fixbugs) return;                     /* MOD(fixbugs): BossStarLight_PopAndDelete */
            flee = false;
        }
        if (flee) { abi_BossMove(); bslz_ship_update(a0); }
    } else call_routine(t);
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bslz_display(uint32_t a0)                  /* BossStarLight_Display */
{
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bslz_parent);
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bslz_animate(uint32_t a0)                  /* BossStarLight_Animate */
{
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    bslz_display(a0);
}

static void bslz_face(uint32_t a0)
{
    moveq(D(0), 0);
    moveq(D(1), 1);
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bslz_parent);
    move_b(D(0), m68k_rd8(a1 + ob2ndRout));
    cmp_b(M68K.d[0], 6);
    if (!flag(M68K_SR_N)) moveq(D(1), 0xA);
    else if (!tst8(a1 + obColType)) moveq(D(1), 5);     /* .checkHitState */
    else {                                              /* .checkSonicState */
        ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 4, 8);
        if (!flag(M68K_SR_C)) moveq(D(1), 4);
    }
    wr8_flags(a0 + obAnim, M68K.d[1]);                  /* .writeAnim */
    cmp_b(M68K.d[0], 0xA);
    if (flag(M68K_SR_Z)) {
        wr8_flags(a0 + obAnim, 6);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    }
    bslz_animate(a0);
}

static void bslz_flame(uint32_t a0)
{
    wr8_flags(a0 + obAnim, 8);
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bslz_parent);
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 0xA, 8);
    if (flag(M68K_SR_Z)) {
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
        wr8_flags(a0 + obAnim, 0xB);
    } else {                                            /* .checkMove */
        ccr_cmp(m68k_rd8(a1 + ob2ndRout), 8, 8);
        if (!gt()) {
            ccr_cmp(m68k_rd8(a1 + ob2ndRout), 4, 8);
            if (!lt()) wr8_flags(a0 + obAnim, 7);
        }
    }
    bslz_animate(a0);
}

static void bslz_main(uint32_t a0)
{
    wr16_flags(a0 + obX, boss_slz_x + 0x188);
    wr16_flags(a0 + obY, boss_slz_y + 0x18);
    wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x0F);
    wr8_flags(a0 + obBossHits, 8);
    M68K.a[2] = S1_BossStarLight_ObjData;
    M68K.a[1] = a0;
    moveq(D(1), 3);
    bool first = true;
    do {
        uint32_t a1;
        if (!first) {                                   /* BossStarLight_Loop */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;                /* to BossStarLight_Done */
            a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x7A);                 /* id_BossStarLight */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        }
        first = false;
        a1 = M68K.a[1];                                 /* BossStarLight_LoadBoss */
        bclr_m8(a0 + obStatus, 0);
        clr8(a1 + ob2ndRout);
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obPriority, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a1 + obMap, S1_Map_Eggman);
        wr16_flags(a1 + obGfx, 0x0400);
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obActWid, 64 / 2);
        wr32_flags(a1 + bslz_parent, a0);
    } while (dbf(1));
    M68K.a[1] = sext_w(FIX(0xD800u, 0xD040u));   /* MOD(fixbugs): v_lvlobjspace */                         /* BossStarLight_Done (FixBugs = 0) */
    M68K.a[2] = a0 + bslz_saws;
    moveq(D(0), 0x5E);                                  /* id_Seesaw */
    moveq(D(1), FIX((0xF000 - 0xD800) / 0x40 - 1, (0x2000 - 0x40) / 0x40 / 2 - 1));
    do {                                                /* the seesaws with no ball of their own */
        uint32_t a1 = M68K.a[1];
        cmp_b(M68K.d[0], m68k_rd8(a1 + obID));
        if (flag(M68K_SR_Z) && tst8(a1 + obSubtype)) {
            wr16_flags(M68K.a[2], a1); M68K.a[2] += 2;
        }
        M68K.a[1] = a1 + 0x40;                          /* .skip */
    } while (dbf(1));
    bslz_ship_main(a0);
}

void obj_BossStarLight(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BossStarLight_Index, obRoutine);
    if (t == S1_BossStarLight_Main) bslz_main(a0);
    else if (t == S1_BossStarLight_ShipMain) bslz_ship_main(a0);
    else if (t == S1_BossStarLight_FaceMain) bslz_face(a0);
    else if (t == S1_BossStarLight_FlameMain) bslz_flame(a0);
    else if (t == S1_BossStarLight_PipeMain) {
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bslz_parent);
        ccr_cmp(m68k_rd8(a1 + ob2ndRout), 0xA, 8);
        if (flag(M68K_SR_Z) && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
        wr32_flags(a0 + obMap, S1_Map_BossItems);       /* .skip */
        wr16_flags(a0 + obGfx, 0x246C);                 /* ArtTile_Eggman_Weapons | Tile_Pal2 */
        wr8_flags(a0 + obFrame, 3);
        bslz_display(a0);
    } else jump_routine(t);
}

/* The spikeball ($7B): lands on its seesaw's end, waits there flickering, is thrown when
 * Sonic lands on the other end (and hits the boss on the way), explodes into four. */
static void bball_flicker(uint32_t a0)                 /* BossSpikeball_CheckFlicker */
{
    ccr_cmp(m68k_rd16(a0 + obSubtype), 120, 16);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obDelayAni, 5);
    ccr_cmp(m68k_rd16(a0 + obSubtype), 60, 16);         /* .mediumFlicker */
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obDelayAni, 2);
    subi_m8(a0 + obTimeFrame, 1);                       /* .fastFlicker */
    if (gt()) return;
    bchg_m8(a0 + obFrame, 0);
    wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
}

/* d1 = the seesaw's Y at the ball's end (a1: the seesaw); d0 left as the original. */
static void bball_saw_y(uint32_t a0)
{
    uint32_t a1 = M68K.a[1];
    M68K.a[2] = S1_BossSpikeball_SeesawYOffset;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a1 + obFrame));
    move_w(D(1), m68k_rd16(a0 + obX));
    sub_w(D(1), m68k_rd16(a0 + obBossX));
    if (flag(M68K_SR_C)) add_w(D(0), 2);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(a0 + bball_sawY));
    add_w(D(1), m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
}

static void bball_launch_sonic(uint32_t a0)            /* BossSpikeball_LaunchSonic (d1, a1) */
{
    uint32_t a1 = M68K.a[1];
    wr8_flags(a1 + bslz_side, M68K.d[1]);
    wr8_flags(a0 + bslz_side, M68K.d[1]);
    cmp_b(M68K.d[1], m68k_rd8(a1 + obFrame));
    if (!flag(M68K_SR_Z) && bclr_m8(a1 + obStatus, 3)) {   /* Sonic on the seesaw */
        clr8(a1 + ob2ndRout);
        wr8_flags(a1 + obRoutine, 2);
        uint32_t a2 = M68K.a[2] = sext_w(S1_v_player & 0xFFFF);
        wr16_flags(a2 + obVelY, m68k_rd16(a0 + obVelY));
        neg_m16(a2 + obVelY);
        ccr_cmp(m68k_rd8(a1 + obFrame), 1, 8);
        if (flag(M68K_SR_Z)) asr_m16(a2 + obVelY);      /* flat: half as high */
        bset_m8(a2 + obStatus, 1);                      /* .applyLaunch */
        bclr_m8(a2 + obStatus, 3);
        clr8(a2 + jumping_);
        M68K.a[0] = a2;                                 /* move.l a0,-(sp); lea (a2),a0 */
        abi_Sonic_ChkRoll();
        M68K.a[0] = a0;
        wr8_flags(a2 + obRoutine, 2);
        move_w(D(0), 0xCC);                             /* sfx_Spring */
        abi_QueueSound2();
    }
    clr16(a0 + obVelX);                                 /* .noLaunch */
    clr16(a0 + obVelY);
    addi_m8(a0 + obRoutine, 2);
    bball_flicker(a0);
}

static void bball_hit_boss(uint32_t a0)                /* BossSpikeball_HitBoss */
{
    M68K.a[1] = sext_w(FIX(0xD800u, 0xD040u));   /* MOD(fixbugs): v_lvlobjspace */                         /* FixBugs = 0 */
    moveq(D(0), 0x7A);                                  /* id_BossStarLight */
    moveq(D(1), 0x40);
    moveq(D(2), FIX((0xF000 - 0xD800) / 0x40 - 1, (0x2000 - 0x40) / 0x40 / 2 - 1));
    bool found = false;
    do {                                                /* .findBoss */
        cmp_b(M68K.d[0], m68k_rd8(M68K.a[1] + obID));
        if (flag(M68K_SR_Z)) { found = true; break; }
        M68K.a[1] += sext_w(M68K.d[1]);
    } while (dbf(2));
    if (found) {                                        /* BossSpikeball_CheckCollision */
        uint32_t a1 = M68K.a[1];
        move_w(D(0), m68k_rd16(a1 + obX));
        move_w(D(1), m68k_rd16(a1 + obY));
        move_w(D(2), m68k_rd16(a0 + obX));
        move_w(D(3), m68k_rd16(a0 + obY));
        M68K.a[2] = S1_BossSpikeball_BossHitbox;
        M68K.a[3] = S1_BossSpikeball_BallHitbox;
        bool hit = true;
        for (int k = 0; k < 4 && hit; k++) {
            uint32_t *boss = D(k < 2 ? 0 : 1), *ball = D(k < 2 ? 2 : 3);
            move_b(D(4), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            ext_w(D(4));
            add_w(boss, M68K.d[4]);
            move_b(D(4), m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
            ext_w(D(4));
            add_w(ball, M68K.d[4]);
            if (k % 2 == 0) cmp_w(*ball, *boss);        /* the ball's far edge past the box's near one */
            else cmp_w(*boss, *ball);
            hit = !flag(M68K_SR_C);
        }
        if (hit) {
            addi_m8(a0 + obRoutine, 2);
            clr16(a0 + obSubtype);
            clr8(a1 + obColType);
            subi_m8(a1 + obBossHits, 1);
            if (flag(M68K_SR_Z)) {
                bset_m8(a1 + obStatus, 7);
                clr16(a0 + obVelX);
                clr16(a0 + obVelY);
            }
        }
    }
    if (tst16(a0 + obVelY) & 0x8000) {                  /* .checkPhysics: rising */
        abi_ObjectFall();
        move_w(D(0), m68k_rd16(a0 + bball_sawY));
        sub_w(D(0), 0x2F);
        cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
        if (!gt()) abi_ObjectFall();
        bball_flicker(a0);                              /* BossSpikeball_Land */
        return;
    }
    abi_ObjectFall();                                   /* BossSpikeball_FallingDown */
    M68K.a[1] = m68k_rd32(a0 + bball_saw);
    bball_saw_y(a0);
    cmp_w(M68K.d[1], m68k_rd16(a0 + obY));              /* .checkSawCol */
    if (gt()) { bball_flicker(a0); return; }
    M68K.a[1] = m68k_rd32(a0 + bball_saw);
    moveq(D(1), 2);
    if (!(tst16(a0 + obVelX) & 0x8000)) moveq(D(1), 0);
    wr16_flags(a0 + obSubtype, 0);                      /* .setExplode */
    bball_launch_sonic(a0);
}

static bool bball_gone;                                /* MOD(fixbugs) */

static void bball_act(uint32_t a0)
{
    uint32_t t = routine_target_d0(S1_BossSpikeball_Index, obRoutine);   /* jsr */
    if (t == S1_BossSpikeball_Main) {
        wr32_flags(a0 + obMap, S1_Map_SSawBall);
        wr16_flags(a0 + obGfx, 0x518);                  /* ArtTile_Eggman_Spikeball */
        wr8_flags(a0 + obFrame, 1);
        or_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obColType, 0x8B);                /* col_16x16 | col_hurt */
        wr8_flags(a0 + obActWid, 24 / 2);
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bball_saw);
        wr16_flags(a0 + obBossX, m68k_rd16(a1 + obX));
        wr16_flags(a0 + bball_sawY, m68k_rd16(a1 + obY));
        bset_m8(a0 + obStatus, 0);
        move_w(D(0), m68k_rd16(a0 + obX));
        cmp_w(M68K.d[0], m68k_rd16(a1 + obX));
        if (!gt()) {
            bclr_m8(a0 + obStatus, 0);
            wr8_flags(a0 + bslz_side, 2);
        }
        addi_m8(a0 + obRoutine, 2);                     /* .skip */
        t = S1_BossSpikeball_Fall;
    }
    if (t == S1_BossSpikeball_Fall) {
        abi_ObjectFall();
        M68K.a[1] = m68k_rd32(a0 + bball_saw);
        bball_saw_y(a0);
        cmp_w(M68K.d[1], m68k_rd16(a0 + obY));          /* .calculateOffset */
        if (gt()) return;
        M68K.a[1] = m68k_rd32(a0 + bball_saw);
        moveq(D(1), 2);
        if (btst(m68k_rd8(a0 + obStatus), 0)) moveq(D(1), 0);
        wr16_flags(a0 + obSubtype, 240);                /* .landed */
        wr8_flags(a0 + obDelayAni, 10);
        wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
        bball_launch_sonic(a0);
    } else if (t == S1_BossSpikeball_Bounce) {
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bball_saw);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + bslz_side));
        sub_b(D(0), m68k_rd8(a1 + bslz_side));
        if (flag(M68K_SR_Z)) {                          /* BossSpikeball_CalcPos: on its end */
            M68K.a[2] = S1_BossSpikeball_SeesawYOffset;
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a1 + obFrame));
            move_w(D(2), 40);
            move_w(D(1), m68k_rd16(a0 + obX));
            sub_w(D(1), m68k_rd16(a0 + obBossX));
            if (flag(M68K_SR_C)) { neg_w(D(2)); add_w(D(0), 2); }
            add_w(D(0), M68K.d[0]);                     /* .setPos */
            move_w(D(1), m68k_rd16(a0 + bball_sawY));
            add_w(D(1), m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
            wr16_flags(a0 + obY, M68K.d[1]);
            add_w(D(2), m68k_rd16(a0 + obBossX));
            wr16_flags(a0 + obX, M68K.d[2]);
            clr16(a0 + obSubpixelY);
            clr16(a0 + obSubpixelX);
            sub_m16(a0 + obSubtype, 1);
            if (!flag(M68K_SR_Z)) { bball_flicker(a0); return; }
            wr16_flags(a0 + obSubtype, 32);             /* time up: explode */
            wr8_flags(a0 + obRoutine, 8);
            return;
        }
        if (flag(M68K_SR_C)) { uint8_t v = lo_b(M68K.d[0]); ccr_sub(0, v, 8); M68K.d[0] = set_b(M68K.d[0], (uint8_t)(0u - v)); }
        move_w(D(1), 0xF7E8);                           /* .calcLaunch: -$818 */
        move_w(D(2), 0xFEEC);                           /* -$114 */
        cmp_b(M68K.d[0], 1);
        if (!flag(M68K_SR_Z)) {
            move_w(D(1), 0xF6A0);                       /* -$960 */
            move_w(D(2), 0xFF0C);                       /* -$F4 */
            ccr_cmp(m68k_rd16(a1 + see_landspeed_), 0x9C0, 16);
            if (!lt()) {
                move_w(D(1), 0xF5E0);                   /* -$A20 */
                move_w(D(2), 0xFF80);                   /* -$80 */
            }
        }
        wr16_flags(a0 + obVelY, M68K.d[1]);             /* .launch */
        wr16_flags(a0 + obVelX, M68K.d[2]);
        move_w(D(0), m68k_rd16(a0 + obX));
        sub_w(D(0), m68k_rd16(a0 + obBossX));
        if (flag(M68K_SR_C)) neg_m16(a0 + obVelX);
        wr8_flags(a0 + obFrame, 1);                     /* .skip */
        wr16_flags(a0 + obSubtype, 32);
        addi_m8(a0 + obRoutine, 2);
        bball_hit_boss(a0);
    } else if (t == S1_BossSpikeball_HitBoss) bball_hit_boss(a0);
    else if (t == S1_BossSpikeball_Explode) {
        wr8_flags(a0 + obID, 0x3F);                     /* id_Explosion */
        clr8(a0 + obRoutine);
        ccr_cmp(m68k_rd16(a0 + obSubtype), 32, 16);
        if (!flag(M68K_SR_Z)) return;
        wr16_flags(a0 + obY, m68k_rd16(a0 + bball_sawY));   /* BossSpikeball_MakeFrag */
        moveq(D(1), 3);
        M68K.a[2] = S1_BossSpikeball_FragSpeed;
        do {
            abi_FindFreeObj();
            if (!flag(M68K_SR_Z)) continue;
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x7B);
            wr8_flags(a1 + obRoutine, 0xA);
            wr32_flags(a1 + obMap, S1_Map_BSBall);
            wr8_flags(a1 + obPriority, 3);
            wr16_flags(a1 + obGfx, 0x518);
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr16_flags(a1 + obVelX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr16_flags(a1 + obVelY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr8_flags(a1 + obColType, 0x98);            /* col_8x8 | col_hurt */
            or_m8(a1 + obRender, 4);
            bset_m8(a1 + obRender, 7);
            wr8_flags(a1 + obActWid, 24 / 2);
        } while (dbf(1));                               /* .loop */
    } else if (t == S1_BossSpikeball_MoveFrag) {
        abi_SpeedToPos();
        wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + bball_sawY, m68k_rd16(a0 + obY));
        add_m16(a0 + obVelY, 0x18);
        moveq(D(0), 4);
        move_w(D(0), lo_w(M68K.d[0]) & m68k_rd16(0xFFFFFE0Eu));   /* and.w (v_vblank_word).w,d0 */
        lsr_w(D(0), 2);
        wr8_flags(a0 + obFrame, M68K.d[0]);
        if (!(tst8(a0 + obRender) & 0x80)) {            /* FixBugs = 0: back to the caller */
            abi_DeleteObject();
            bball_gone = s1_fixbugs;                    /* MOD(fixbugs): addq.l #4,sp */
        }
    } else call_routine(t);
}

void obj_BossSpikeball(void)
{
    uint32_t a0 = M68K.a[0];
    bball_gone = false;
    bball_act(a0);
    if (bball_gone) return;
    move_w(D(0), m68k_rd16(a0 + obBossX));              /* out_of_range.w ...,obBossX(a0),1 */
    and_w(D(0), 0xFF80);
    move_w(D(1), m68k_rd16(S1_v_screenposx));
    sub_w(D(1), 128);
    and_w(D(1), 0xFF80);
    sub_w(D(0), M68K.d[1]);
    if (flag(M68K_SR_N)) { abi_DeleteObject(); return; }
    cmp_w(M68K.d[0], 128 + 320 + 192);
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- The Final Zone: Eggman ($85: his parts in routines 2-$C), the crushing cylinders
 * ($84), the plasma launcher and its balls ($86) ---------------------------------------- */
enum { bfz_cmd = 0x29, bfz_attack = 0x30, bfz_escape = 0x30, bfz_count = 0x32, bfz_parent = 0x34,
       bfz_flash = 0x35, bfz_plasma = 0x36, bfz_cyl = 0x38, bfz_routine = 0x34,
       cyl_haseggman = 0x30, cyl_basey = 0x38, cyl_disp = 0x3C, cyl_frac = 0x3E,
       plasma_targetx = 0x30, plasma_alive = 0x38, obTimeFrame_ = 0x1E, obInertia_ = 0x14,
       obActWid_ = 0x19, obWidth_ = 0x17 };
enum { boss_fz_x = 0x2450, boss_fz_y = 0x510, boss_fz_end = 0x2450 + 0x2B0 };

static void move_l_(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }

static void bfz_display(uint32_t a0)                   /* BossFinal_Display */
{
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    moveq(D(0), 3);
    and_b(D(0), m68k_rd8(a0 + obStatus));
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bfz_flame_pos(uint32_t a0)                 /* BossFinal_FlamePos */
{
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    bfz_display(a0);
}

/* move.b (a1),d0; cmp.b (a0),d0: the parent is still this boss. */
static bool bfz_parent_alive(uint32_t a0)
{
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
    move_b(D(0), m68k_rd8(a1));
    cmp_b(M68K.d[0], m68k_rd8(a0));
    return flag(M68K_SR_Z);
}

static void bfz_animate_scroll(uint32_t a0)            /* BossFinal_EggmanAnimate, ScreenScroll */
{
    M68K.a[1] = S1_Ani_SEgg;
    abi_AnimateSprite();
    ccr_cmp(m68k_rd16(S1_v_limitright2), boss_fz_end, 16);
    if (lt()) add_m16(S1_v_limitright2, 2);
    ccr_cmp(m68k_rd8(a0 + bfz_routine), 0xC, 8);        /* .setCollision */
    if (!lt()) return;
    move_w(D(1), 32 / 2 + 0xB);
    move_w(D(2), 224 / 2);
    move_w(D(3), 226 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
}

static void bfz_crush(uint32_t a0)                     /* BossFinal_Eggman_Crush */
{
    if (tst16(a0 + bfz_attack) & 0x8000) {              /* a new pair of cylinders */
        clr16(a0 + bfz_attack);
        abi_RandomNumber();
        and_w(D(0), 0xC);
        move_w(D(1), M68K.d[0]);
        add_w(D(1), 2);
        ccr_logic(M68K.d[0], 32);                       /* tst.l d0 */
        if (flag(M68K_SR_N)) { uint32_t t = M68K.d[0]; M68K.d[0] = M68K.d[1]; M68K.d[1] = t; }
        M68K.a[1] = S1_BossFinal_CylinderPairs;         /* .loadSelectedPair */
        move_w(D(0), m68k_rd16(M68K.a[1] + sext_w(M68K.d[0])));
        move_w(D(1), m68k_rd16(M68K.a[1] + sext_w(M68K.d[1])));
        wr16_flags(a0 + bfz_attack, M68K.d[0]);
        moveq(D(2), -1);
        move_w(D(2), m68k_rd16(a0 + bfz_cyl + sext_w(M68K.d[0])));
        uint32_t a1 = M68K.a[1] = M68K.d[2];
        wr8_flags(a1 + bfz_cmd, 0xFF);
        wr16_flags(a1 + cyl_haseggman, 0xFFFF);
        move_w(D(2), m68k_rd16(a0 + bfz_cyl + sext_w(M68K.d[1])));
        a1 = M68K.a[1] = M68K.d[2];
        wr8_flags(a1 + bfz_cmd, 1);
        wr16_flags(a1 + cyl_haseggman, 0);
        wr16_flags(a0 + bfz_count, 1);
        clr8(a0 + bfz_flash);
        move_w(D(0), 0xB7);                             /* sfx_Rumbling */
        abi_QueueSound2();
    }
    if (tst16(a0 + bfz_count) & 0x8000) {               /* .checkDefeat: both back */
        if (tst8(a0 + obBossHits)) {
            addi_m8(a0 + bfz_routine, 2);
            wr16_flags(a0 + bfz_attack, 0xFFFF);
            clr16(a0 + bfz_count);
            return;
        }
        moveq(D(0), 100);                               /* .defeated (REV01) */
        abi_AddPoints();
        wr8_flags(a0 + bfz_routine, 6);
        wr16_flags(a0 + obX, boss_fz_x + 0x170);
        wr16_flags(a0 + obY, boss_fz_y + 0x2C);
        wr8_flags(a0 + obHeight, 40 / 2);
        return;
    }
    bclr_m8(a0 + obStatus, 0);                          /* .checkPosition */
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (!flag(M68K_SR_C)) bset_m8(a0 + obStatus, 0);
    move_w(D(1), 64 / 2 + 0xB);                         /* .checkCollision */
    move_w(D(2), 40 / 2);
    move_w(D(3), 40 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    tst_w(M68K.d[4]);
    bool flash;
    if (gt()) {                                         /* .checkHit: touched from the side */
        add_m16(S1_v_random, 7);
        ccr_cmp(m68k_rd8(S1_v_player + obAnim), 2, 8);  /* id_Roll */
        if (flag(M68K_SR_Z)) {
            move_w(D(0), 0x300);
            if (!btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
            wr16_flags(S1_v_player + obVelX, M68K.d[0]);   /* .applyDamage */
            if (!tst8(a0 + bfz_flash) && (!s1_fixbugs || tst8(a0 + obBossHits))) {   /* MOD(fixbugs) */
                subi_m8(a0 + obBossHits, 1);            /* FixBugs = 0: no check for 0 */
                wr8_flags(a0 + bfz_flash, 100);
                move_w(D(0), 0xAC);                     /* sfx_HitBoss */
                abi_QueueSound2();
            }
            flash = true;
        } else flash = tst8(a0 + bfz_flash) != 0;      /* .checkFlash */
    } else flash = tst8(a0 + bfz_flash) != 0;
    bool anim1 = true;
    if (flash) {                                        /* .updateFlash */
        subi_m8(a0 + bfz_flash, 1);
        if (!flag(M68K_SR_Z)) { wr8_flags(a0 + obAnim, 3); anim1 = false; }
    }
    if (anim1 && !(s1_fixbugs && !tst8(a0 + obBossHits)))   /* MOD(fixbugs): defeated: not reset */
        wr8_flags(a0 + obAnim, 1);                      /* .updateAnim */
    M68K.a[1] = S1_Ani_SEgg;                            /* .animate */
    abi_AnimateSprite();
}

static void bfz_eggman(uint32_t a0)                    /* BossFinal_Eggman */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + bfz_routine));
    move_w(D(0), m68k_rd16(S1_BossFinal_Eggman_Index + sext_w(M68K.d[0])));
    uint32_t t = (S1_BossFinal_Eggman_Index + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;   /* jsr */
    if (t == S1_BossFinal_Eggman_Wait) {
        uint32_t plc = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(plc, 32);
        if (!plc) {
            ccr_cmp(m68k_rd16(S1_v_screenposx), boss_fz_x, 16);
            if (!flag(M68K_SR_C)) addi_m8(a0 + bfz_routine, 2);
        }
        uint32_t r = m68k_rd32(S1_v_random);            /* .exit: addq.l #1,(v_random).w */
        ccr_add(r, 1, 32);
        m68k_wr32(S1_v_random, r + 1);
    } else if (t == S1_BossFinal_Eggman_Crush) bfz_crush(a0);
    else if (t == S1_BossFinal_Eggman_Plasma) {
        moveq(D(0), -1);
        move_w(D(0), m68k_rd16(a0 + bfz_plasma));
        uint32_t a1 = M68K.a[1] = M68K.d[0];
        if (tst16(a0 + bfz_attack) & 0x8000) {
            clr16(a0 + bfz_attack);
            wr8_flags(a1 + bfz_cmd, 0xFF);
            move_w(D(0), 0xB1);                         /* .playSound: sfx_Electric */
            abi_QueueSound2();
        }
        moveq(D(0), 0xF);                               /* .soundWait */
        move_w(D(0), lo_w(M68K.d[0]) & m68k_rd16(0xFFFFFE0Eu));   /* and.w (v_vblank_word).w,d0 */
        if (flag(M68K_SR_Z)) { move_w(D(0), 0xB1); abi_QueueSound2(); }
        if (tst16(a0 + bfz_count)) {                    /* .checkPlasma: the balls are gone */
            subi_m8(a0 + bfz_routine, 2);
            wr16_flags(a0 + bfz_attack, 0xFFFF);
            clr16(a0 + bfz_count);
        }
    } else if (t == S1_BossFinal_Eggman_Fall) {
        wr8_flags(a0 + obActWid_, 96 / 2);
        bset_m8(a0 + obStatus, 0);
        abi_SpeedToPos();
        wr8_flags(a0 + obFrame, 6);
        add_m16(a0 + obVelY, 0x10);
        ccr_cmp(m68k_rd16(a0 + obY), boss_fz_y + 0x8C, 16);
        if (!flag(M68K_SR_C)) {
            wr16_flags(a0 + obY, boss_fz_y + 0x8C);
            addi_m8(a0 + bfz_routine, 2);
            wr8_flags(a0 + obActWid_, 64 / 2);
            wr16_flags(a0 + obVelX, 0x100);
            wr16_flags(a0 + obVelY, 0xFF00);
            addi_m8(S1_v_dle_routine, 2);
        }
        ccr_cmp(m68k_rd16(S1_v_limitright2), boss_fz_end, 16);   /* BossFinal_EggmanScreenScroll */
        if (lt()) add_m16(S1_v_limitright2, 2);
        ccr_cmp(m68k_rd8(a0 + bfz_routine), 0xC, 8);
        if (lt()) {
            move_w(D(1), 32 / 2 + 0xB);
            move_w(D(2), 224 / 2);
            move_w(D(3), 226 / 2);
            move_w(D(4), m68k_rd16(a0 + obX));
            abi_SolidObject();
        }
    } else if (t == S1_BossFinal_Eggman_Run) {
        bset_m8(a0 + obStatus, 0);
        wr8_flags(a0 + obAnim, 4);
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 0x10);
        ccr_cmp(m68k_rd16(a0 + obY), boss_fz_y + 0x93, 16);
        if (!flag(M68K_SR_C)) wr16_flags(a0 + obVelY, 0xFFC0);
        wr16_flags(a0 + obVelX, 0x400);                 /* .runRight */
        move_w(D(0), m68k_rd16(a0 + obX));
        sub_w(D(0), m68k_rd16(S1_v_player + obX));
        if (flag(M68K_SR_N)) wr16_flags(a0 + obVelX, 0x500);   /* Sonic ahead */
        else {                                          /* .slowDown: by Sonic's distance behind */
            static const struct { uint16_t step, slow; } s[] = {
                { 0x70, 0x100 }, { 8, 0x100 }, { 8, 0x80 }, { 8, 0x80 }, { 8, 0x80 } };
            bool stop = true;
            for (unsigned i = 0; i < 5; i++) {
                sub_w(D(0), s[i].step);
                if (flag(M68K_SR_C)) { stop = false; break; }
                sub_m16(a0 + obVelX, s[i].slow);
            }
            if (stop) {
                sub_w(D(0), 0x38);
                if (!flag(M68K_SR_C)) clr16(a0 + obVelX);
            }
        }
        ccr_cmp(m68k_rd16(a0 + obX), boss_fz_x + 0x250, 16);   /* .checkPos */
        if (!flag(M68K_SR_C)) {
            wr16_flags(a0 + obX, boss_fz_x + 0x250);
            wr16_flags(a0 + obVelX, 0x240);
            wr16_flags(a0 + obVelY, 0xFB40);            /* -$4C0 */
            addi_m8(a0 + bfz_routine, 2);
        }
        bfz_animate_scroll(a0);
    } else if (t == S1_BossFinal_Eggman_Jump) {
        abi_SpeedToPos();
        ccr_cmp(m68k_rd16(a0 + obX), boss_fz_x + 0x290, 16);
        if (!flag(M68K_SR_C)) clr16(a0 + obVelX);
        add_m16(a0 + obVelY, 0x34);                     /* .fall */
        if (!(tst16(a0 + obVelY) & 0x8000)) {
            ccr_cmp(m68k_rd16(a0 + obY), boss_fz_y + 0x82, 16);
            if (!flag(M68K_SR_C)) {
                wr16_flags(a0 + obY, boss_fz_y + 0x82);
                clr16(a0 + obVelY);
            }
        }
        move_w(D(0), m68k_rd16(a0 + obVelX));           /* .checkMovement */
        move_w(D(0), lo_w(M68K.d[0]) | m68k_rd16(a0 + obVelY));
        if (flag(M68K_SR_Z)) {                          /* in the ship */
            addi_m8(a0 + bfz_routine, 2);
            wr16_flags(a0 + obVelY, 0xFE80);            /* -$180 */
            wr8_flags(a0 + obBossHits, 1);
        }
        bfz_animate_scroll(a0);
    } else if (t == S1_BossFinal_Eggman_Ship) {
        wr32_flags(a0 + obMap, S1_Map_Eggman);
        wr16_flags(a0 + obGfx, 0x0400);                 /* ArtTile_Eggman */
        wr8_flags(a0 + obAnim, 0);
        bset_m8(a0 + obStatus, 0);
        abi_SpeedToPos();
        ccr_cmp(m68k_rd16(a0 + obY), boss_fz_y + 0x34, 16);
        if (flag(M68K_SR_C)) {
            wr16_flags(a0 + obVelX, 0x180);
            wr16_flags(a0 + obVelY, 0xFFE8);            /* -$18 */
            wr8_flags(a0 + obColType, 0x0F);
            addi_m8(a0 + bfz_routine, 2);
        }
        bfz_animate_scroll(a0);
    } else if (t == S1_BossFinal_Eggman_Escape) {
        bset_m8(a0 + obStatus, 0);
        abi_SpeedToPos();
        bool hover = tst16(a0 + bfz_escape) != 0;
        if (!hover && !tst8(a0 + obColType)) {          /* hit once more: the ship sinks */
            wr16_flags(a0 + bfz_escape, 30);
            move_w(D(0), 0xAC);                         /* sfx_HitBoss */
            abi_QueueSound2();
            hover = true;
        }
        if (hover) {                                    /* .shipHover */
            sub_m16(a0 + bfz_escape, 1);
            if (flag(M68K_SR_Z)) {
                if (tst8(a0 + obStatus) & 0x80) {
                    wr16_flags(a0 + obVelY, 0x60);      /* FixBugs = 0 */
                    if (s1_fixbugs) wr16_flags(a0 + bfz_escape, 0xFFFF);   /* MOD(fixbugs): timer off */
                } else wr8_flags(a0 + obColType, 0x0F);   /* .setCollision */
            }
        }
        ccr_cmp(m68k_rd16(S1_v_player + obX), boss_fz_end + 0x90, 16);   /* .watchEggman */
        bool ledge = lt();
        if (!ledge) {
            wr8_flags(S1_f_lockctrl, 1);
            wr16_flags(S1_v_jpadhold2, 0);
            clr16(S1_v_player + obInertia_);
            if (tst16(a0 + obVelY) & 0x8000) { wr16_flags(S1_v_jpadhold2, 0x0100); ledge = true; }   /* up */
        }
        if (ledge) {                                    /* .ledge */
            ccr_cmp(m68k_rd16(S1_v_player + obX), boss_fz_end + 0xE0, 16);
            if (!lt()) wr16_flags(S1_v_player + obX, boss_fz_end + 0xE0);
        }
        ccr_cmp(m68k_rd16(a0 + obX), boss_fz_end + 0x200, 16);   /* .ending */
        if (!flag(M68K_SR_C) && !(tst8(a0 + obRender) & 0x80)) {
            wr8_flags(S1_v_gamemode, 0x18);             /* id_Ending */
            abi_DeleteObject();                         /* FixBugs = 0: back here */
            if (s1_fixbugs) return;                     /* MOD(fixbugs): addq.l #4,sp */
        } else bfz_animate_scroll(a0);                  /* .exit */
    } else call_routine(t);
    abi_DisplaySprite();
}

static void bfz_main(uint32_t a0)                      /* BossFinal_Main: Eggman and his parts */
{
    M68K.a[2] = S1_BossFinal_ObjData;
    M68K.a[3] = S1_BossFinal_ObjData2;
    M68K.a[1] = a0;
    moveq(D(1), 6 - 1);
    bool first = true;
    do {
        if (!first) {                                   /* BossFinal_Loop */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* BossFinal_LoadBoss */
        wr8_flags(a1 + obID, 0x85);                     /* id_BossFinal */
        wr16_flags(a1 + obX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr16_flags(a1 + obY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr16_flags(a1 + obGfx, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr32_flags(a1 + obMap, m68k_rd32(M68K.a[2])); M68K.a[2] += 4;
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
        wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
        wr8_flags(a1 + obPriority, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
        wr8_flags(a1 + obActWid_, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;   /* REV01 */
        wr8_flags(a1 + obHeight, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
        if (s1_fixbugs) {                               /* MOD(fixbugs): every part a size */
            static const uint8_t wh[6][2] = { {32, 25}, {18, 8}, {20, 12}, {32, 28}, {32, 32}, {8, 3} };
            unsigned k = (unsigned)(M68K.a[3] - S1_BossFinal_ObjData2) / 5 - 1;
            wr8_flags(a1 + obActWid_, wh[k][0]);
            wr8_flags(a1 + obHeight, wh[k][1]);
        }
        wr8_flags(a1 + obRender, 4);
        bset_m8(a0 + obRender, 7);
        wr32_flags(a1 + bfz_parent, a0);
    } while (dbf(1));
    M68K.a[2] = a0 + bfz_plasma;                        /* BossFinal_Skip */
    abi_FindFreeObj();
    if (flag(M68K_SR_Z)) {
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x86);                     /* id_BossPlasma */
        wr16_flags(M68K.a[2], a1);
        wr32_flags(a1 + bfz_parent, a0);
        M68K.a[2] = a0 + bfz_cyl;
        moveq(D(2), 0);
        moveq(D(1), 4 - 1);
        do {                                            /* .loop: the four cylinders */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
            a1 = M68K.a[1];
            wr16_flags(M68K.a[2], a1); M68K.a[2] += 2;
            wr8_flags(a1 + obID, 0x84);                 /* id_EggmanCylinder */
            wr32_flags(a1 + bfz_parent, a0);
            wr8_flags(a1 + obSubtype, M68K.d[2]);
            add_w(D(2), 2);
        } while (dbf(1));
    }
    wr16_flags(a0 + bfz_parent, 0);                     /* .finalSetup */
    wr8_flags(a0 + obBossHits, 8);
    wr16_flags(a0 + bfz_attack, 0xFFFF);
    bfz_eggman(a0);
}

void obj_BossFinal(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target_d0(S1_BossFinal_Index, obRoutine);
    if (t == S1_BossFinal_Main) bfz_main(a0);
    else if (t == S1_BossFinal_Eggman) bfz_eggman(a0);
    else if (t == S1_BossFinal_Panel) {
        wr8_flags(a0 + obFrame, 0xB);
        move_w(D(0), m68k_rd16(S1_v_player + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (!flag(M68K_SR_C) && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
        abi_DisplaySprite();
    } else if (t == S1_BossFinal_Legs) {
        bset_m8(a0 + obStatus, 0);
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
        ccr_cmp(m68k_rd32(a1 + obMap), S1_Map_Eggman, 32);
        if (!flag(M68K_SR_Z)) { bfz_display(a0); return; }
        wr16_flags(a0 + obX, m68k_rd16(a1 + obX));      /* .legsPosition */
        wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
        if (!tst8(a0 + obTimeFrame_)) wr8_flags(a0 + obTimeFrame_, 0x14);
        subi_m8(a0 + obTimeFrame_, 1);                  /* .wait */
        if (!gt()) {
            addi_m8(a0 + obFrame, 1);
            ccr_cmp(m68k_rd8(a0 + obFrame), 2, 8);
            if (gt()) { abi_DeleteObject(); return; }
        }
        bfz_flame_pos(a0);
    } else if (t == S1_BossFinal_Cockpit) {
        if (!bfz_parent_alive(a0)) { abi_DeleteObject(); return; }
        uint32_t a1 = M68K.a[1];
        ccr_cmp(m68k_rd32(a1 + obMap), S1_Map_Eggman, 32);
        if (!flag(M68K_SR_Z)) { wr8_flags(a0 + obFrame, 0xA); bfz_display(a0); return; }
        wr8_flags(a0 + obAnim, 1);                      /* .escapeFace */
        uint8_t hits = m68k_rd8(a1 + obBossHits);
        ccr_logic(hits, 8);
        if (!flag(M68K_SR_Z) && !flag(M68K_SR_N)) {     /* bgt: still in the ship */
            wr8_flags(a0 + obAnim, 6);
            wr32_flags(a0 + obMap, S1_Map_Eggman);
            wr16_flags(a0 + obGfx, 0x0400);
            M68K.a[1] = S1_Ani_Eggman;
            abi_AnimateSprite();
            bfz_flame_pos(a0);
            return;
        }
        if (!s1_fixbugs && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }   /* .explode (FixBugs = 0; MOD(fixbugs)) */
        abi_BossDefeated();
        wr8_flags(a0 + obPriority, 2);
        wr8_flags(a0 + obAnim, 0);
        wr32_flags(a0 + obMap, S1_Map_FZDamaged);
        wr16_flags(a0 + obGfx, 0x03A0);                 /* ArtTile_FZ_Eggman_Fleeing */
        M68K.a[1] = S1_Ani_FZEgg;
        abi_AnimateSprite();
        bfz_flame_pos(a0);
    } else if (t == S1_BossFinal_EmptyShip) {
        wr8_flags(a0 + obFrame, 0);
        bset_m8(a0 + obStatus, 0);
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
        ccr_cmp(m68k_rd8(a1 + bfz_routine), 0xC, 8);
        if (flag(M68K_SR_Z)) {
            ccr_cmp(m68k_rd32(a1 + obMap), S1_Map_Eggman, 32);
            if (flag(M68K_SR_Z)) { abi_DeleteObject(); return; }
        }
        bfz_display(a0);
    } else if (t == S1_BossFinal_Flame) {
        if (!bfz_parent_alive(a0)) { abi_DeleteObject(); return; }
        uint32_t a1 = M68K.a[1];
        wr8_flags(a0 + obAnim, 7);
        ccr_cmp(m68k_rd8(a1 + bfz_routine), 0xC, 8);
        if (lt()) { bfz_display(a0); return; }
        if (tst16(a1 + obVelX)) wr8_flags(a0 + obAnim, 0xB);   /* .checkMove */
        M68K.a[1] = S1_Ani_Eggman;                      /* .skip */
        abi_AnimateSprite();
        bfz_flame_pos(a0);
    } else jump_routine(t);
}

/* The cylinders: rise from the floor (0, 1) or drop from the ceiling (2, 3); Eggman rides in
 * the one with cyl_haseggman set. */
static void cyl_update_pos(uint32_t a0)                /* EggmanCylinder_UpdatePos */
{
    move_l_(D(0), m68k_rd32(a0 + cyl_disp));
    move_l_(D(1), m68k_rd32(a0 + cyl_basey));
    add_l(D(1), M68K.d[0]);
    swap_l(D(1));
    wr16_flags(a0 + obY, M68K.d[1]);
    ccr_cmp(m68k_rd8(a0 + obRoutine), 4, 8);
    if (flag(M68K_SR_Z) && (tst16(a0 + cyl_haseggman) & 0x8000)) {   /* Eggman in it */
        moveq(D(0), -0xA);
        ccr_cmp(m68k_rd8(a0 + obSubtype), 2, 8);
        if (gt()) moveq(D(0), 0xE);
        add_w(D(1), M68K.d[0]);                         /* .setPosition */
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
        wr16_flags(a1 + obY, M68K.d[1]);
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
    }
    move_w(D(1), 64 / 2 + 0xB);                         /* .calcFloorFrame */
    move_w(D(2), 192 / 2);
    move_w(D(3), 194 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    moveq(D(0), 0);
    move_w(D(1), m68k_rd16(a0 + cyl_disp));
    if (flag(M68K_SR_N)) {                              /* up: by the length out */
        neg_w(D(1));
        sub_w(D(1), 8);
        if (!flag(M68K_SR_C)) { add_b(D(0), 1); asr_w(D(1), 4); add_w(D(0), M68K.d[1]); }
    } else {                                            /* .calcCeilingFrame */
        sub_w(D(1), 0x27);
        if (!flag(M68K_SR_C)) { add_b(D(0), 1); asr_w(D(1), 4); add_w(D(0), M68K.d[1]); }
    }
    wr8_flags(a0 + obFrame, M68K.d[0]);                 /* .checkOffscreen */
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (!flag(M68K_SR_N)) {
        sub_w(D(0), 0x140);
        if (!flag(M68K_SR_N) && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    }
    abi_DisplaySprite();
}

static void cyl_move(uint32_t a0, bool top)            /* EggmanCylinder_Bottom / _Top */
{
    if (top) bset_m8(a0 + obRender, 1);
    if (!tst8(a0 + bfz_cmd)) {                          /* back in */
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
        if (!tst8(a1 + obBossHits)) {                   /* defeated: explode, slower */
            abi_BossDefeated();
            uint32_t v = m68k_rd32(a0 + cyl_disp);
            uint32_t r = top ? v + 0x10000u : v - 0x10000u;
            if (top) ccr_add(v, 0x10000, 32); else ccr_sub(v, 0x10000, 32);
            m68k_wr32(a0 + cyl_disp, r);
        }
        uint32_t v = m68k_rd32(a0 + cyl_disp);          /* .retract */
        uint32_t r = top ? v - 0x20000u : v + 0x20000u;
        if (top) ccr_sub(v, 0x20000, 32); else ccr_add(v, 0x20000, 32);
        m68k_wr32(a0 + cyl_disp, r);
        if (!flag(M68K_SR_C)) return;
        m68k_clr32(a0 + cyl_disp); ccr_logic(0, 32);
        a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
        sub_m16(a1 + bfz_count, 1);
        clr16(a1 + bfz_attack);
        subi_m8(a0 + obRoutine, 2);
        return;
    }
    ccr_cmp(m68k_rd16(a0 + cyl_disp), top ? 0x10 : 0xFFF0, 16);   /* .extend */
    if (top ? !lt() : lt()) {                           /* past the first $10: faster */
        uint32_t v = m68k_rd32(a0 + cyl_disp);
        if (top) { ccr_add(v, 0x28000, 32); m68k_wr32(a0 + cyl_disp, v + 0x28000u); }
        else { ccr_sub(v, 0x28000, 32); m68k_wr32(a0 + cyl_disp, v - 0x28000u); }
    }
    uint32_t v = m68k_rd32(a0 + cyl_disp);              /* .checkExtension */
    if (top) { ccr_add(v, 0x8000, 32); m68k_wr32(a0 + cyl_disp, v + 0x8000u); }
    else { ccr_sub(v, 0x8000, 32); m68k_wr32(a0 + cyl_disp, v - 0x8000u); }
    ccr_cmp(m68k_rd16(a0 + cyl_disp), top ? 0xA0 : 0xFF60, 16);
    if (top ? lt() : gt()) return;
    clr16(a0 + cyl_frac);                               /* fully out */
    wr16_flags(a0 + cyl_disp, top ? 0xA0 : 0xFF60);
    clr8(a0 + bfz_cmd);
}

void obj_EggmanCylinder(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target_d0(S1_EggmanCylinder_Index, obRoutine);
    if (t == S1_EggmanCylinder_Main) {
        M68K.a[1] = S1_EggmanCylinder_PosData;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        add_w(D(0), M68K.d[0]);
        M68K.a[1] += sext_w(M68K.d[0]);
        wr8_flags(a0 + obRender, 4);
        bset_m8(a0 + obRender, 7);
        bset_m8(a0 + obRender, 4);
        wr16_flags(a0 + obGfx, 0x0300);                 /* ArtTile_FZ_Boss */
        wr32_flags(a0 + obMap, S1_Map_EggCyl);
        wr16_flags(a0 + obX, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
        wr16_flags(a0 + obY, m68k_rd16(M68K.a[1]));
        wr16_flags(a0 + cyl_basey, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
        if (!s1_fixbugs) {                              /* MOD(fixbugs) */
        wr8_flags(a0 + obHeight, 64 / 2);               /* FixBugs = 0 */
        wr8_flags(a0 + obWidth_, 192 / 2);
        }
        wr8_flags(a0 + obActWid_, 64 / 2);
        wr8_flags(a0 + obHeight, 192 / 2);
        wr8_flags(a0 + obPriority, 3);
        addi_m8(a0 + obRoutine, 2);
        t = S1_EggmanCylinder_Action;
    }
    if (t == S1_EggmanCylinder_Action) {
        ccr_cmp(m68k_rd8(a0 + obSubtype), 2, 8);
        if (gt()) bset_m8(a0 + obRender, 1);
        m68k_clr32(a0 + cyl_disp); ccr_logic(0, 32);    /* .checkAction */
        if (tst8(a0 + bfz_cmd)) addi_m8(a0 + obRoutine, 2);
        cyl_update_pos(a0);
    } else if (t == S1_EggmanCylinder_Move) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        move_w(D(0), m68k_rd16(S1_EggmanCylinder_Move_Index + sext_w(M68K.d[0])));
        uint32_t u = (S1_EggmanCylinder_Move_Index + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;   /* jsr */
        if (u == S1_EggmanCylinder_Bottom) cyl_move(a0, false);
        else if (u == S1_EggmanCylinder_Top) cyl_move(a0, true);
        else call_routine(u);
        cyl_update_pos(a0);
    } else jump_routine(t);
}

/* The plasma launcher: four balls spread over the floor, then home in on Sonic. */
static void plasma_collision(uint32_t a0)              /* BossPlasma_Collision */
{
    move_w(D(1), 16 / 2 + 0xB);
    move_w(D(2), 16 / 2);
    move_w(D(3), 34 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (!flag(M68K_SR_N)) {
        sub_w(D(0), 0x140);
        if (!flag(M68K_SR_N) && !(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    }
    M68K.a[1] = S1_Ani_PLaunch;                         /* .display */
    abi_AnimateSprite();
    abi_DisplaySprite();
}

void obj_BossPlasma(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target_d0(S1_BossPlasma_Index, obRoutine);
    if (t == S1_BossPlasma_Main) {
        wr16_flags(a0 + obX, boss_fz_x + 0x138);
        wr16_flags(a0 + obY, boss_fz_y + 0x2C);
        wr16_flags(a0 + obGfx, 0x0300);
        wr32_flags(a0 + obMap, S1_Map_PLaunch);
        wr8_flags(a0 + obAnim, 0);
        wr8_flags(a0 + obPriority, 3);
        wr8_flags(a0 + obWidth_, 16 / 2);
        wr8_flags(a0 + obHeight, 16 / 2);
        wr8_flags(a0 + obRender, 4);
        bset_m8(a0 + obRender, 7);
        addi_m8(a0 + obRoutine, 2);
        t = S1_BossPlasma_Generator;
    }
    if (t == S1_BossPlasma_Generator) {
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
        ccr_cmp(m68k_rd8(a1 + bfz_routine), 6, 8);
        if (flag(M68K_SR_Z)) {                          /* Eggman defeated: explode */
            wr8_flags(a0 + obID, 0x3F);                 /* id_Explosion */
            wr8_flags(a0 + obRoutine, 0);
            abi_DisplaySprite();
            return;
        }
        wr8_flags(a0 + obAnim, 0);                      /* .checkStatus */
        if (tst8(a0 + bfz_cmd)) {
            addi_m8(a0 + obRoutine, 2);
            wr8_flags(a0 + obAnim, 1);
            wr8_flags(a0 + obSubtype, 62);
        }
        plasma_collision(a0);
    } else if (t == S1_BossPlasma_MakeBalls) {
        if (tst8(a0 + bfz_cmd)) {
            clr8(a0 + bfz_cmd);
            add_w(D(0), m68k_rd16(a0 + plasma_targetx));   /* UnusedOptimization = 0 */
            and_w(D(0), 0x1E);
            M68K.a[2] += sext_w(M68K.d[0]);
            add_m16(a0 + plasma_targetx, 4);
            clr16(a0 + bfz_count);
            moveq(D(2), 3);
            do {                                        /* .loop */
                abi_FindNextFreeObj();
                if (!flag(M68K_SR_Z)) break;
                uint32_t a1 = M68K.a[1];
                wr8_flags(a1 + obID, 0x86);
                wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                wr16_flags(a1 + obY, boss_fz_y + 0x2C);
                wr8_flags(a1 + obRoutine, 8);
                wr16_flags(a1 + obGfx, 0x2300);         /* ArtTile_FZ_Boss | Tile_Pal2 */
                wr32_flags(a1 + obMap, S1_Map_Plasma);
                wr8_flags(a1 + obHeight, 24 / 2);
                wr8_flags(a1 + obWidth_, 24 / 2);
                wr8_flags(a1 + obColType, 0);
                wr8_flags(a1 + obPriority, 3);
                wr16_flags(a1 + obSubtype, 62);
                wr8_flags(a1 + obRender, 4);
                bset_m8(a1 + obRender, 7);
                wr32_flags(a1 + bfz_parent, a0);
                abi_RandomNumber();
                a1 = M68K.a[1];
                move_w(D(1), m68k_rd16(a0 + bfz_count));
                muls_w(D(1), FIX(-0x59, -0x4F));        /* FixBugs = 0 (MOD(fixbugs)) */
                add_w(D(1), boss_fz_x + 0x128);
                and_w(D(0), 0x1F);
                sub_w(D(0), 0x10);
                add_w(D(0), M68K.d[1]);
                wr16_flags(a1 + plasma_targetx, M68K.d[0]);
                add_m16(a0 + bfz_count, 1);
                wr16_flags(a0 + plasma_alive, m68k_rd16(a0 + bfz_count));
            } while (dbf(2));
        }
        if (!tst16(a0 + bfz_count)) addi_m8(a0 + obRoutine, 2);   /* .checkStatus */
        plasma_collision(a0);
    } else if (t == S1_BossPlasma_Finish) {
        wr8_flags(a0 + obAnim, 2);
        if (!tst16(a0 + plasma_alive)) {
            wr8_flags(a0 + obRoutine, 2);
            uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
            wr16_flags(a1 + bfz_count, 0xFFFF);
        }
        plasma_collision(a0);
    } else if (t == S1_BossPlasma_Balls) {
        uint32_t u = routine_target_d0(S1_BossPlasma_Index2, ob2ndRout);   /* jsr */
        if (u == S1_BossPlasma_Spread) {
            move_w(D(0), m68k_rd16(a0 + plasma_targetx));
            sub_w(D(0), m68k_rd16(a0 + obX));
            uint32_t four = 4;
            asl_w_reg(D(0), four);
            wr16_flags(a0 + obVelX, M68K.d[0]);
            wr16_flags(a0 + obSubtype, 180);
            addi_m8(a0 + ob2ndRout, 2);
        } else if (u == S1_BossPlasma_Drop) {
            if (tst16(a0 + obVelX)) {
                abi_SpeedToPos();
                move_w(D(0), m68k_rd16(a0 + obX));
                sub_w(D(0), m68k_rd16(a0 + plasma_targetx));
                if (flag(M68K_SR_C)) {                  /* there */
                    clr16(a0 + obVelX);
                    if (s1_fixbugs) sub_m16(a0 + obX, lo_w(M68K.d[0]));   /* MOD(fixbugs) */
                    else
                    add_m16(a0 + obX, lo_w(M68K.d[0]));   /* FixBugs = 0: add */
                    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
                    sub_m16(a1 + bfz_count, 1);
                }
            }
            wr8_flags(a0 + obAnim, 0);                  /* .aim */
            sub_m16(a0 + obSubtype, 1);
            if (flag(M68K_SR_Z)) {
                addi_m8(a0 + ob2ndRout, 2);
                wr8_flags(a0 + obAnim, 1);
                wr8_flags(a0 + obColType, 0x9A);        /* col_24x24 | col_hurt */
                wr16_flags(a0 + obSubtype, 180);
                moveq(D(0), 0);
                move_w(D(0), m68k_rd16(S1_v_player + obX));
                sub_w(D(0), m68k_rd16(a0 + obX));
                wr16_flags(a0 + obVelX, M68K.d[0]);
                wr16_flags(a0 + obVelY, 0x140);
            }
        } else if (u == S1_BossPlasma_Move) {
            abi_SpeedToPos();
            ccr_cmp(m68k_rd16(a0 + obY), boss_fz_y + 0xD0, 16);
            bool del = !flag(M68K_SR_C);
            if (!del) { sub_m16(a0 + obSubtype, 1); del = flag(M68K_SR_Z); }
            if (del) {                                  /* .deleteChild */
                uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + bfz_parent);
                sub_m16(a1 + plasma_alive, 1);
                abi_DeleteObject();                     /* FixBugs = 0: back here */
                if (s1_fixbugs) return;                 /* MOD(fixbugs): addq.l #4,sp */
            }
        } else call_routine(u);
        M68K.a[1] = S1_Ani_Plasma;
        abi_AnimateSprite();
        abi_DisplaySprite();
    } else jump_routine(t);
}

/* ---- Green Hill's boss ($3D: ship, face, flame) and its wrecking ball ($48) -------------- */
enum { boss_ghz_x = 0x2960, boss_ghz_y = 0x300, boss_ghz_end = 0x2AC0,
       bghz_parent = 0x34, bghz_timer = 0x3C, bghz_sine = 0x3F,
       obAniFrame = 0x1B, gball_anchor = 0x32, gball_origY = 0x38, gball_origX = 0x3A,
       gball_linkdist = 0x3C, gball_speed = 0x3E, obAngle_ = 0x26, obSubtype_ = 0x28 };

void s1_swing_update_position(uint32_t a0);
void abi_GBall_Move(void);

static void bghz_set_flips(uint32_t a0)                /* the status flips onto the render flags */
{
    move_b(D(0), m68k_rd8(a0 + obStatus));
    and_b(D(0), 3);
    andi_m8(a0 + obRender, 0xFC);
    or_m8(a0 + obRender, lo_b(M68K.d[0]));
    abi_DisplaySprite();
}

static void bghz_ship_update(uint32_t a0)              /* BGHZ_ShipUpdate */
{
    move_b(D(0), m68k_rd8(a0 + bghz_sine));
    abi_CalcSine();
    asr_w(D(0), 6);
    add_w(D(0), m68k_rd16(a0 + obBossY));
    wr16_flags(a0 + obY, M68K.d[0]);
    wr16_flags(a0 + obX, m68k_rd16(a0 + obBossX));
    addi_m8(a0 + bghz_sine, 2);
    ccr_cmp(m68k_rd8(a0 + ob2ndRout), 8, 8);
    if (!flag(M68K_SR_C)) return;
    if (tst8(a0 + obStatus) & 0x80) {                   /* BGHZ_Defeated */
        moveq(D(0), 100);
        abi_AddPoints();
        wr8_flags(a0 + ob2ndRout, 8);
        wr16_flags(a0 + bghz_timer, 0xB3);
        return;
    }
    if (tst8(a0 + obColType)) return;
    if (!tst8(a0 + obBossFlash)) {
        wr8_flags(a0 + obBossFlash, 0x20);
        move_w(D(0), 0xAC);                             /* sfx_HitBoss */
        abi_QueueSound2();
    }
    M68K.a[1] = sext_w(0xFB22);                         /* .flash: v_palette+$22 */
    moveq(D(0), 0);
    if (!tst16(M68K.a[1])) move_w(D(0), 0x0EEE);
    wr16_flags(M68K.a[1], M68K.d[0]);
    subi_m8(a0 + obBossFlash, 1);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0x0F);
}

static void bghz_ship_main(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_BGHZ_ShipIndex, ob2ndRout);
    if (t == S1_BGHZ_ShipStart) {
        wr16_flags(a0 + obVelY, 0x100);
        abi_BossMove();
        ccr_cmp(m68k_rd16(a0 + obBossY), boss_ghz_y + 0x38, 16);
        if (flag(M68K_SR_Z)) {
            wr16_flags(a0 + obVelY, 0);
            addi_m8(a0 + ob2ndRout, 2);
        }
        bghz_ship_update(a0);
    } else if (t == S1_BGHZ_MakeBall) {
        wr16_flags(a0 + obVelX, (uint16_t)-0x100);
        wr16_flags(a0 + obVelY, (uint16_t)-0x40);
        abi_BossMove();
        ccr_cmp(m68k_rd16(a0 + obBossX), boss_ghz_x + 0xA0, 16);
        if (flag(M68K_SR_Z)) {
            wr16_flags(a0 + obVelX, 0);
            wr16_flags(a0 + obVelY, 0);
            addi_m8(a0 + ob2ndRout, 2);
            abi_FindNextFreeObj();
            if (flag(M68K_SR_Z)) {
                uint32_t a1 = M68K.a[1];
                wr8_flags(a1 + obID, 0x48);             /* id_BossBall */
                wr16_flags(a1 + obX, m68k_rd16(a0 + obBossX));
                wr16_flags(a1 + obY, m68k_rd16(a0 + obBossY));
                wr32_flags(a1 + bghz_parent, a0);
            }
            wr16_flags(a0 + bghz_timer, 120 - 1);       /* .skip */
        }
        bghz_ship_update(a0);
    } else if (t == S1_BGHZ_ShipMove) {
        sub_m16(a0 + bghz_timer, 1);
        if (flag(M68K_SR_N)) {
            addi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + bghz_timer, 0x40 - 1);
            wr16_flags(a0 + obVelX, 0x100);
            ccr_cmp(m68k_rd16(a0 + obBossX), boss_ghz_x + 0xA0, 16);
            if (flag(M68K_SR_Z)) {
                wr16_flags(a0 + bghz_timer, 0x40 * 2 - 1);
                wr16_flags(a0 + obVelX, 0x40);
            }
        }
        if (!btst(m68k_rd8(a0 + obStatus), 0)) neg_m16(a0 + obVelX);   /* BGHZ_Reverse */
        bghz_ship_update(a0);
    } else if (t == S1_BGHZ_ChgDir) {
        sub_m16(a0 + bghz_timer, 1);
        if (flag(M68K_SR_N)) {
            bchg_m8(a0 + obStatus, 0);
            wr16_flags(a0 + bghz_timer, 64 - 1);
            subi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + obVelX, 0);
        } else abi_BossMove();
        bghz_ship_update(a0);
    } else if (t == S1_BGHZ_Explode) {
        sub_m16(a0 + bghz_timer, 1);
        if (!flag(M68K_SR_N)) abi_BossDefeated();
        else {
            bset_m8(a0 + obStatus, 0);
            bclr_m8(a0 + obStatus, 7);
            clr16(a0 + obVelX);
            addi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + bghz_timer, (uint16_t)-38);
            if (!tst8(S1_v_bossstatus)) wr8_flags(S1_v_bossstatus, 1);
        }
    } else if (t == S1_BGHZ_Recover) {
        add_m16(a0 + bghz_timer, 1);
        if (flag(M68K_SR_Z)) clr16(a0 + obVelY);        /* .doneFalling */
        else if (flag(M68K_SR_N)) add_m16(a0 + obVelY, 0x18);
        else {                                          /* .timerPositive */
            ccr_cmp(m68k_rd16(a0 + bghz_timer), 0x30, 16);
            if (flag(M68K_SR_C)) sub_m16(a0 + obVelY, 8);   /* .rise */
            else if (flag(M68K_SR_Z)) {                 /* .playMusic */
                clr16(a0 + obVelY);
                move_w(D(0), 0x81);                     /* bgm_GHZ */
                abi_QueueSound1();
            } else {
                ccr_cmp(m68k_rd16(a0 + bghz_timer), 0x38, 16);
                if (!flag(M68K_SR_C)) addi_m8(a0 + ob2ndRout, 2);
            }
        }
        abi_BossMove();                                 /* .exit */
        bghz_ship_update(a0);
    } else if (t == S1_BGHZ_Escape) {
        wr16_flags(a0 + obVelX, 0x400);
        wr16_flags(a0 + obVelY, (uint16_t)-0x40);
        ccr_cmp(m68k_rd16(S1_v_limitright2), boss_ghz_end, 16);
        if (flag(M68K_SR_Z)) {                          /* .checkOffScreen */
            if (!(tst8(a0 + obRender) & 0x80)) {        /* FixBugs = 0: deleted, then animated */
                abi_DeleteObject();
                if (s1_fixbugs) return;                 /* MOD(fixbugs): addq.l #4,sp */
                goto animate;
            }
        } else add_m16(S1_v_limitright2, 2);
        abi_BossMove();                                 /* .flee */
        bghz_ship_update(a0);
    } else call_routine(t);
animate:
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    bghz_set_flips(a0);
}

static void bghz_display(uint32_t a0)                  /* BGHZ_Display: follow the ship */
{
    uint32_t a1 = m68k_rd32(a0 + bghz_parent);
    M68K.a[1] = a1;
    wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
    wr16_flags(a0 + obY, m68k_rd16(a1 + obY));
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    M68K.a[1] = S1_Ani_Eggman;
    abi_AnimateSprite();
    bghz_set_flips(a0);
}

static void bghz_face(uint32_t a0)
{
    moveq(D(0), 0);
    moveq(D(1), 1);
    uint32_t a1 = m68k_rd32(a0 + bghz_parent);
    M68K.a[1] = a1;
    move_b(D(0), m68k_rd8(a1 + ob2ndRout));
    sub_b(D(0), 4);
    bool special_check = true;
    if (flag(M68K_SR_Z)) {                              /* the ship moving */
        ccr_cmp(m68k_rd16(a1 + obBossX), boss_ghz_x + 0xA0, 16);
        if (!flag(M68K_SR_Z)) special_check = false;
        else moveq(D(1), 4);                            /* (then .checkSpecial all the same) */
    }
    bool hit_check = true;
    if (special_check) {                                /* .checkSpecial */
        sub_b(D(0), 6);
        if (!flag(M68K_SR_N)) { moveq(D(1), 0x0A); hit_check = false; }
    }
    if (hit_check) {                                    /* .checkHitState */
        if (!tst8(a1 + obColType)) moveq(D(1), 5);
        else {
            ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 4, 8);
            if (!flag(M68K_SR_C)) moveq(D(1), 4);
        }
    }
    wr8_flags(a0 + obAnim, M68K.d[1]);                  /* .writeAnim */
    sub_b(D(0), 2);
    if (flag(M68K_SR_Z)) {                              /* escaping */
        wr8_flags(a0 + obAnim, 6);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    }
    bghz_display(a0);
}

static void bghz_flame(uint32_t a0)
{
    wr8_flags(a0 + obAnim, 7);
    uint32_t a1 = m68k_rd32(a0 + bghz_parent);
    M68K.a[1] = a1;
    ccr_cmp(m68k_rd8(a1 + ob2ndRout), 0x0C, 8);
    if (flag(M68K_SR_Z)) {
        wr8_flags(a0 + obAnim, 0x0B);
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    } else {
        move_w(D(0), m68k_rd16(a1 + obVelX));           /* .checkMove */
        if (!flag(M68K_SR_Z)) wr8_flags(a0 + obAnim, 8);
    }
    bghz_display(a0);
}

static void bghz_main(uint32_t a0)
{
    M68K.a[2] = S1_BGHZ_ObjData;
    M68K.a[1] = a0;
    moveq(D(1), 3 - 1);
    bool first = true;
    do {
        if (!first) {                                   /* BGHZ_Loop */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) break;
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* BGHZ_LoadBoss */
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obID, 0x3D);                     /* id_BossGreenHill */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        wr32_flags(a1 + obMap, S1_Map_Eggman);
        wr16_flags(a1 + obGfx, 0x0400);                 /* ArtTile_Eggman */
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obActWid, 64 / 2);
        wr8_flags(a1 + obPriority, 3);
        wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a1 + bghz_parent, a0);
    } while (dbf(1));
    wr16_flags(a0 + obBossX, m68k_rd16(a0 + obX));     /* BGHZ_Done */
    wr16_flags(a0 + obBossY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x0F);                    /* col_48x48 | col_boss */
    wr8_flags(a0 + obBossHits, 8);
    bghz_ship_main(a0);
}

void obj_BossGreenHill(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BGHZ_Index, obRoutine);
    if (t == S1_BGHZ_Main) bghz_main(a0);
    else if (t == S1_BGHZ_ShipMain) bghz_ship_main(a0);
    else if (t == S1_BGHZ_FaceMain) bghz_face(a0);
    else if (t == S1_BGHZ_FlameMain) bghz_flame(a0);
    else jump_routine(t);
}

/* The wrecking ball: links lowered one by one from the ship, then swung (GBall_Move). */
static void gball_update_base(uint32_t a0)             /* GBall_UpdateBase */
{
    uint32_t a1 = m68k_rd32(a0 + bghz_parent);
    M68K.a[1] = a1;
    uint8_t v = m68k_rd8(a0 + obAniFrame);              /* addi.b #32: carry flips the frame */
    ccr_add(v, 32, 8);
    m68k_wr8(a0 + obAniFrame, (uint8_t)(v + 32));
    if (flag(M68K_SR_C)) bchg_m8(a0 + obFrame, 0);
    wr16_flags(a0 + gball_origX, m68k_rd16(a1 + obX));
    move_w(D(0), m68k_rd16(a1 + obY));
    add_w(D(0), m68k_rd16(a0 + gball_anchor));
    wr16_flags(a0 + gball_origY, M68K.d[0]);
    wr8_flags(a0 + obStatus, m68k_rd8(a1 + obStatus));
    if (tst8(a1 + obStatus) & 0x80) {                   /* the boss beaten: explode */
        wr8_flags(a0 + obID, 0x3F);                     /* id_Explosion */
        wr8_flags(a0 + obRoutine, 0);
    }
}

static void gball_display(uint32_t a0)                 /* GBall_Display */
{
    gball_update_base(a0);
    move_b(D(0), m68k_rd8(a0 + obAngle_));
    s1_swing_update_position(a0);
    abi_DisplaySprite();
}

void obj_BossBall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_GBall_Index, obRoutine);
    if (t == S1_GBall_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obAngle_, 0x4080);
        wr16_flags(a0 + gball_speed, (uint16_t)-0x200);
        wr32_flags(a0 + obMap, S1_Map_BossItems);
        wr16_flags(a0 + obGfx, 0x046C);                 /* ArtTile_Eggman_Weapons */
        M68K.a[2] = a0 + obSubtype_;
        wr8_flags(M68K.a[2], 0); M68K.a[2] += 1;
        moveq(D(1), 6 - 1);
        M68K.a[1] = a0;
        bool first = true;
        do {
            if (!first) {                               /* GBall_MakeLinks */
                abi_FindNextFreeObj();
                if (!flag(M68K_SR_Z)) break;
                uint32_t a1 = M68K.a[1];
                wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                wr8_flags(a1 + obID, 0x48);
                wr8_flags(a1 + obRoutine, 6);
                wr32_flags(a1 + obMap, S1_Map_Swing_GHZ);
                wr16_flags(a1 + obGfx, 0x0380);         /* ArtTile_GHZ_MZ_Swing */
                wr8_flags(a1 + obFrame, 1);
                addi_m8(a0 + obSubtype_, 1);
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* GBall_LinkSetup */
            move_w(D(5), a1);
            sub_w(D(5), 0xD000);
            lsr_w(D(5), 6);
            and_w(D(5), 0x7F);
            wr8_flags(M68K.a[2], M68K.d[5]); M68K.a[2] += 1;
            wr8_flags(a1 + obRender, 4);
            wr8_flags(a1 + obActWid, 16 / 2);
            wr8_flags(a1 + obPriority, 6);
            wr32_flags(a1 + bghz_parent, m68k_rd32(a0 + bghz_parent));
        } while (dbf(1));
        uint32_t a1 = M68K.a[1];                        /* GBall_MakeBall: the last one */
        wr8_flags(a1 + obRoutine, 8);
        wr32_flags(a1 + obMap, S1_Map_GBall);
        wr16_flags(a1 + obGfx, 0x43AA);                 /* ArtTile_GHZ_Giant_Ball | Tile_Pal3 */
        wr8_flags(a1 + obFrame, 1);
        wr8_flags(a1 + obPriority, 5);
        wr8_flags(a1 + obColType, 0x81);                /* col_40x40 | col_hurt */
    } else if (t == S1_GBall_Base) {
        M68K.a[3] = S1_GBall_PosData;
        M68K.a[2] = a0 + obSubtype_;
        moveq(D(6), 0);
        move_b(D(6), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        do {                                            /* .convertIndex: lower each link */
            moveq(D(4), 0);
            move_b(D(4), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            lsl_w(D(4), 6);
            add_l(D(4), 0xFFD000);
            M68K.a[1] = M68K.d[4];
            move_b(D(0), m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
            cmp_b(M68K.d[0], m68k_rd8(M68K.a[1] + gball_linkdist));
            if (!flag(M68K_SR_Z)) addi_m8(M68K.a[1] + gball_linkdist, 1);
        } while (dbf(6));
        cmp_b(M68K.d[0], m68k_rd8(M68K.a[1] + gball_linkdist));
        if (flag(M68K_SR_Z)) {                          /* all down: swing once the ship waits */
            uint32_t p = m68k_rd32(a0 + bghz_parent);
            M68K.a[1] = p;
            ccr_cmp(m68k_rd8(p + ob2ndRout), 6, 8);
            if (flag(M68K_SR_Z)) addi_m8(a0 + obRoutine, 2);
        }
        ccr_cmp(m68k_rd16(a0 + gball_anchor), 32, 16);  /* .checkAnchor */
        if (!flag(M68K_SR_Z)) add_m16(a0 + gball_anchor, 1);
        gball_display(a0);
    } else if (t == S1_GBall_Base2) {
        gball_update_base(a0);
        abi_GBall_Move();
        abi_DisplaySprite();
    } else if (t == S1_GBall_Link) {
        uint32_t p = m68k_rd32(a0 + bghz_parent);
        M68K.a[1] = p;
        if (tst8(p + obStatus) & 0x80) {
            wr8_flags(a0 + obID, 0x3F);
            wr8_flags(a0 + obRoutine, 0);
        }
        abi_DisplaySprite();
    } else if (t == S1_GBall_Ball) {
        moveq(D(0), 0);
        if (!tst8(a0 + obFrame)) add_b(D(0), 1);        /* addq.b #1,d0 */
        wr8_flags(a0 + obFrame, M68K.d[0]);             /* GBall_Vanish: flicker */
        uint32_t p = m68k_rd32(a0 + bghz_parent);
        M68K.a[1] = p;
        if (tst8(p + obStatus) & 0x80) {
            wr8_flags(a0 + obColType, 0);               /* col_none */
            abi_BossDefeated();
            subi_m8(a0 + bghz_timer, 1);
            if (flag(M68K_SR_N)) {
                wr8_flags(a0 + obID, 0x3F);
                wr8_flags(a0 + obRoutine, 0);
            }
        }
        abi_DisplaySprite();
    } else jump_routine(t);
}
