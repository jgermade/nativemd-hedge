/*
 * obj_prison.c - the prison capsule at the end of the third acts (s1disasm: _incObj/3E Prison
 * Capsule.asm; REV01, FixBugs = 0): the body, the switch on top, the explosions, the animals
 * and the end of the act once they are all gone.
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obTimeFrame = 0x1E, obColType = 0x20,
    obBossHits = 0x21, obStatus = 0x22, obRoutine = 0x24, obSolid = 0x25, obSubtype = 0x28,
    pri_origY = 0x30, animal_prisondelay = 0x36,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}

static void pri_main(uint32_t a0)
{
    m68k_wr32(a0 + obMap, S1_Map_Pri); ccr_logic(S1_Map_Pri, 32);
    wr16_flags(a0 + obGfx, 0x049D);                     /* ArtTile_Prison_Capsule */
    wr8_flags(a0 + obRender, 4);                        /* sprite_cam_field */
    wr16_flags(a0 + pri_origY, m68k_rd16(a0 + obY));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    lsl_w(D(0), 2);
    M68K.a[1] = S1_Pri_Var + sext_w(M68K.d[0]);
    wr8_flags(a0 + obRoutine, m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
    wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
    wr8_flags(a0 + obPriority, m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
    wr8_flags(a0 + obFrame, m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
    cmp_w(M68K.d[0], 2 * 4);
    if (!flag(M68K_SR_Z)) return;
    wr8_flags(a0 + obColType, 0x06);                    /* col_32x32 | col_boss */
    wr8_flags(a0 + obBossHits, 8);
}

static void pri_release_sonic(uint32_t a0)             /* clr.b obSolid; Sonic in the air */
{
    clr8(a0 + obSolid);
    bclr_m8(S1_v_player + obStatus, 3);
    bset_m8(S1_v_player + obStatus, 1);
}

static void pri_body(uint32_t a0)
{
    ccr_cmp(m68k_rd8(S1_v_bossstatus), 2, 8);
    if (!flag(M68K_SR_Z)) {
        move_w(D(1), 64 / 2 + 11);
        move_w(D(2), 48 / 2);
        move_w(D(3), 48 / 2);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
        return;
    }
    if (tst8(a0 + obSolid)) pri_release_sonic(a0);      /* .openCapsule */
    wr8_flags(a0 + obFrame, 2);                         /* .showOpened */
}

static void pri_switch(uint32_t a0)
{
    move_w(D(1), 24 / 2 + 11);
    move_w(D(2), 16 / 2);
    move_w(D(3), 16 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    M68K.a[1] = S1_Ani_Pri;
    abi_AnimateSprite();
    wr16_flags(a0 + obY, m68k_rd16(a0 + pri_origY));
    if (!tst8(a0 + obSolid)) return;
    add_m16(a0 + obY, 8);                               /* pressed: the capsule opens */
    wr8_flags(a0 + obRoutine, 0x0A);
    wr16_flags(a0 + obTimeFrame, 60);
    clr8(S1_f_timecount);
    clr8(S1_f_lockscreen);
    wr8_flags(S1_f_lockctrl, 1);
    wr16_flags(S1_v_jpadhold2, 0x0800);                 /* btnR held */
    pri_release_sonic(a0);
}

/* moveq #7,d0; and.b (v_vblank_byte).w,d0; bne; jsr FindFreeObj; bne: a new object, one
 * frame in eight; true with a1 = the slot. */
static bool pri_new_object(void)
{
    moveq(D(0), 7);
    and_b(D(0), m68k_rd8(S1_v_vblank_byte));
    if (!flag(M68K_SR_Z)) return false;
    abi_FindFreeObj();
    return flag(M68K_SR_Z);
}

static void pri_spawn_animals(uint32_t a0)
{
    wr8_flags(S1_v_bossstatus, 2);
    wr8_flags(a0 + obRoutine, 0x0C);
    wr8_flags(a0 + obFrame, 6);
    wr16_flags(a0 + obTimeFrame, 2 * 60 + 30);
    add_m16(a0 + obY, 32);
    moveq(D(6), 8 - 1);
    move_w(D(5), 2 * 60 + 34);
    moveq(D(4), -28);
    do {
        abi_FindFreeObj();
        if (!flag(M68K_SR_Z)) return;
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x28);                     /* id_Animals */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        add_m16(a1 + obX, lo_w(M68K.d[4]));
        add_w(D(4), 7);
        wr16_flags(a1 + animal_prisondelay, M68K.d[5]);
        sub_w(D(5), 8);
    } while (dbf(6));
}

static void pri_explosion(uint32_t a0)
{
    if (pri_new_object()) {
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x3F);                     /* id_Explosion */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        abi_RandomNumber();
        moveq(D(1), 0);
        move_b(D(1), M68K.d[0]);
        lsr_b(D(1), 2);
        sub_w(D(1), 32);
        add_m16(a1 + obX, lo_w(M68K.d[1]));
        lsr_w(D(0), 8);
        lsr_b(D(0), 3);
        add_m16(a1 + obY, lo_w(M68K.d[0]));
    }
    sub_m16(a0 + obTimeFrame, 1);                       /* .chkSpawnAnimals */
    if (flag(M68K_SR_Z)) pri_spawn_animals(a0);
}

static void pri_animals(uint32_t a0)
{
    if (pri_new_object()) {
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x28);                     /* id_Animals */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        abi_RandomNumber();
        and_w(D(0), 0x1F);
        sub_w(D(0), 6);
        tst_w(M68K.d[1]);
        if (flag(M68K_SR_N)) neg_w(D(0));
        add_m16(a1 + obX, lo_w(M68K.d[0]));             /* .setX */
        wr16_flags(a1 + animal_prisondelay, 12);
    }
    sub_m16(a0 + obTimeFrame, 1);                       /* .chkDelay */
    if (!flag(M68K_SR_Z)) return;
    addi_m8(a0 + obRoutine, 2);
    if (!s1_fixbugs)                                    /* MOD(fixbugs) */
    wr16_flags(a0 + obTimeFrame, 3 * 60);               /* FixBugs = 0 */
}

static bool pri_no_display;                            /* MOD(fixbugs): addq.l #4,sp */

static void pri_end_act(void)
{
    moveq(D(0), FIX((S1_v_lvlobjend - S1_v_lvlobjspace) / 0x40 - 1, 0x3E));   /* FixBugs = 0: half of the slots, from 1 */
    moveq(D(1), 0x28);                                  /* id_Animals */
    moveq(D(2), 0x40);
    M68K.a[1] = sext_w(FIX(S1_v_lvlobjspace, 0xD040u) & 0xFFFF);   /* MOD(fixbugs): the dynamic objects */
    do {
        cmp_b(M68K.d[1], m68k_rd8(M68K.a[1]));
        if (flag(M68K_SR_Z)) return;                    /* an animal left */
        M68K.a[1] += sext_w(M68K.d[2]);
    } while (dbf(0));
    abi_GotThroughAct();
    abi_DeleteObject();
    pri_no_display = s1_fixbugs;
}

void obj_Prison(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Pri_Index, obRoutine);   /* jsr Pri_Index(pc,d1.w) */
    pri_no_display = false;
    if (t == S1_Pri_Main) pri_main(a0);
    else if (t == S1_Pri_BodyMain) pri_body(a0);
    else if (t == S1_Pri_Switch) pri_switch(a0);
    else if (t == S1_Pri_Explosion) pri_explosion(a0);
    else if (t == S1_Pri_Animals) pri_animals(a0);
    else if (t == S1_Pri_EndAct) pri_end_act();
    else call_routine(t);
    if (pri_no_display) return;
    if (s1_out_of_range(a0)) abi_DeleteObject();
    else abi_DisplaySprite();
}
