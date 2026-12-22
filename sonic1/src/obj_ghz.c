/*
 * obj_ghz.c - whole objects (s1disasm: _incObj/21 HUD.asm, 2B Badnik - Chopper.asm;
 * 40 Moto Bug.asm, 1F Badnik - Crabmeat.asm, 22, 23 Badnik - Buzz
 * Bomber and Missile.asm, 42 Badnik - Newtron.asm; FixBugs = 0). Each object is the routine ExecuteObjects reaches by address, with a0
 * pointing at the object. Jump-table targets that have no C here go to call_routine()
 * / jump_routine(), so in hybrid runs they execute as original code.
 */
#include "sonic1.h"
#include "ops.h"

#define D_(n) (&M68K.d[n])


enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A, obY = 0x0C,
    obVelY = 0x12, obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obAnim = 0x1C,
    obColType = 0x20, obRoutine = 0x24, objoff_30 = 0x30,
    obID = 0x00, obVelX = 0x10, obHeight = 0x16, obWidth = 0x17, obStatus = 0x22, ob2ndRout = 0x25,
    objoff_33 = 0x33,
};

static uint32_t routine_target(uint32_t index) { return s1_routine_target(index, obRoutine); }

static void addq_routine(void)
{
    uint32_t a = M68K.a[0] + obRoutine;
    uint8_t v = m68k_rd8(a);
    m68k_wr8(a, (uint8_t)(v + 2));
    ccr_add(v, 2, 8);
}

/* ---- HUD (object $21): the "SCORE / TIME / RINGS" sprite ---------------------------- */

static void hud_main(uint32_t a0)
{
    addq_routine();
    m68k_wr16(a0 + obX, 0x80 + 0x10);
    m68k_wr16(a0 + obScreenY, 0x80 + 0x88);
    m68k_wr32(a0 + obMap, S1_Map_HUD);
    m68k_wr16(a0 + obGfx, S1_ArtTile_HUD);
    m68k_wr8(a0 + obRender, 0);              /* sprite_cam_screen */
    m68k_wr8(a0 + obPriority, 0);
}

/* Frame 0 normally; with no rings, flash the RINGS text (frame 1 every other 8 frames),
 * and TIME too (frame +2) at 9 minutes. */
static void hud_flash(uint32_t a0)
{
    if (s1_fixbugs) {                        /* MOD(fixbugs): TIME flashes with rings too */
        moveq(D_(0), 0);
        if (!(m68k_rd8(S1_v_framebyte) & 0x08)) {
            if (!m68k_rd16(S1_v_rings)) M68K.d[0] = 1;
            if (m68k_rd8(S1_v_timemin) == 9) M68K.d[0] += 2;
        }
        m68k_wr8(a0 + obFrame, (uint8_t)M68K.d[0]);
        ccr_logic(M68K.d[0], 8);
        abi_DisplaySprite();
        return;
    }
    uint16_t rings = m68k_rd16(S1_v_rings);  /* tst.w (v_rings).w */
    ccr_logic(rings, 16);
    if (rings != 0) {
        m68k_clr8(a0 + obFrame);
        abi_DisplaySprite();                 /* jmp (DisplaySprite).l */
        return;
    }
    M68K.d[0] = 0;
    uint8_t fb = m68k_rd8(S1_v_framebyte);   /* btst #3,(v_framebyte).w */
    ccr_set(M68K_SR_Z, !(fb & 0x08));
    if (!(fb & 0x08)) {
        M68K.d[0] = 1;                       /* addq.w #1,d0 */
        ccr_add(0, 1, 16);
        uint8_t min = m68k_rd8(S1_v_timemin);/* cmpi.b #9,(v_timemin).w */
        ccr_cmp(min, 9, 8);
        if (min == 9) {
            M68K.d[0] = 3;                   /* addq.w #2,d0 */
            ccr_add(1, 2, 16);
        }
    }
    m68k_wr8(a0 + obFrame, (uint8_t)M68K.d[0]);
    ccr_logic(M68K.d[0], 8);                 /* move.b d0,obFrame(a0) */
    abi_DisplaySprite();
}

void obj_HUD(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_HUD_Index); /* jmp HUD_Index(pc,d1.w) */
    if (t == S1_HUD_Main) { hud_main(a0); hud_flash(a0); }
    else if (t == S1_HUD_Flash) hud_flash(a0);
    else jump_routine(t);
}

/* ---- Chopper (object $2B): the fish that jumps out of the water ---------------------- */

#define CHOP_JUMP_VEL 0xF900u /* -$700 */

static void chop_main(uint32_t a0)
{
    addq_routine();
    m68k_wr32(a0 + obMap, S1_Map_Chop);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Chopper);
    m68k_wr8(a0 + obRender, 4);              /* sprite_cam_field */
    m68k_wr8(a0 + obPriority, 4);
    m68k_wr8(a0 + obColType, 0x09);          /* col_24x32 | col_badnik */
    m68k_wr8(a0 + obActWid, 32 / 2);
    m68k_wr16(a0 + obVelY, CHOP_JUMP_VEL);
    m68k_wr16(a0 + objoff_30, m68k_rd16(a0 + obY)); /* chop_origY */
}

static void chop_chg_speed(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Chop;                 /* lea (Ani_Chop).l,a1 */
    abi_AnimateSprite();
    abi_SpeedToPos();
    uint16_t vy = m68k_rd16(a0 + obVelY);    /* addi.w #$18,obVelY(a0) */
    m68k_wr16(a0 + obVelY, (uint16_t)(vy + 0x18));
    ccr_add(vy, 0x18, 16);
    uint16_t orig = m68k_rd16(a0 + objoff_30);
    M68K.d[0] = set_w(M68K.d[0], orig);
    uint16_t y = m68k_rd16(a0 + obY);        /* cmp.w obY(a0),d0 */
    ccr_cmp(orig, y, 16);
    if (orig < y) {                          /* below its starting point: jump again */
        m68k_wr16(a0 + obY, orig);
        m68k_wr16(a0 + obVelY, CHOP_JUMP_VEL);
        ccr_logic(CHOP_JUMP_VEL, 16);
    }
    m68k_wr8(a0 + obAnim, 1);                /* fast animation near the bottom */
    ccr_logic(1, 8);
    uint16_t top = (uint16_t)(orig - 0xC0);  /* subi.w #$C0,d0 */
    ccr_sub(orig, 0xC0, 16);
    M68K.d[0] = set_w(M68K.d[0], top);
    y = m68k_rd16(a0 + obY);
    ccr_cmp(top, y, 16);
    if (top >= y) return;
    m68k_wr8(a0 + obAnim, 0);                /* slow animation while in the air */
    ccr_logic(0, 8);
    vy = m68k_rd16(a0 + obVelY);             /* tst.w obVelY(a0) */
    ccr_logic(vy, 16);
    if (vy & 0x8000) return;
    m68k_wr8(a0 + obAnim, 2);                /* falling: closed mouth */
    ccr_logic(2, 8);
}

void obj_Chopper(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_Chop_Index); /* jsr Chop_Index(pc,d1.w) */
    if (t == S1_Chop_Main) { chop_main(a0); chop_chg_speed(a0); }
    else if (t == S1_Chop_ChgSpeed) chop_chg_speed(a0);
    else call_routine(t);
    abi_RememberState();                     /* bra.w RememberState */
}

/* ---- Moto Bug (object $40): drives along the floor, turns at ledges, leaves smoke -------- */

#define MOTO_LEDGE_WAIT  (60 - 1)
#define MOTO_SMOKE_WAIT  (16 - 1)

static void moto_smoke_animate(void)
{
    M68K.a[1] = S1_Ani_Moto;                 /* lea (Ani_Moto).l,a1 */
    abi_AnimateSprite();
    abi_DisplaySprite();                     /* bra.w DisplaySprite */
}

static void moto_main(uint32_t a0)
{
    m68k_wr32(a0 + obMap, S1_Map_Moto);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Moto_Bug);
    m68k_wr8(a0 + obRender, 4);              /* sprite_cam_field */
    m68k_wr8(a0 + obPriority, 4);
    m68k_wr8(a0 + obActWid, 40 / 2);
    uint8_t anim = m68k_rd8(a0 + obAnim);    /* tst.b obAnim(a0): smoke particle? */
    ccr_logic(anim, 8);
    if (anim != 0) {
        addi_m8(a0 + obRoutine, 4);          /* addq.b #4: Moto_Smoke_Animate */
        moto_smoke_animate();
        return;
    }
    m68k_wr8(a0 + obHeight, 28 / 2);
    m68k_wr8(a0 + obWidth, 16 / 2);
    m68k_wr8(a0 + obColType, 0x0C);          /* col_40x32 | col_badnik */
    ccr_logic(0x0C, 8);
    abi_ObjectFall();                        /* fall (invisible) until it reaches the floor */
    abi_ObjFloorDist();
    uint16_t d1 = (uint16_t)M68K.d[1];       /* tst.w d1; bpl.s .hide */
    tst_w(d1);
    if (!(d1 & 0x8000)) { s1_fix_fell_out(a0); return; }
    add_m16(a0 + obY, d1);                   /* add.w d1,obY(a0) */
    m68k_wr16(a0 + obVelY, 0);
    ccr_logic(0, 16);
    addi_m8(a0 + obRoutine, 2);              /* Moto_Action */
    bchg_m8(a0 + obStatus, 0);               /* face left on spawn */
    s1_fix_fell_out(a0);                     /* .hide (MOD(fixbugs)) */
}

static void moto_ledge(uint32_t a0)
{
    sub_m16(a0 + objoff_30, 1);              /* subq.w #1,moto_ledgewait(a0) */
    if (!(M68K.sr & M68K_SR_N)) return;      /* bpl.s .wait */
    addi_m8(a0 + ob2ndRout, 2);              /* Moto_Action_Drive */
    m68k_wr16(a0 + obVelX, 0xFF00);          /* -$100: to the left */
    m68k_wr8(a0 + obAnim, 1);
    ccr_logic(1, 8);
    if (bchg_m8(a0 + obStatus, 0)) return;   /* was facing right: now left */
    neg_m16(a0 + obVelX);
}

static void moto_drive(uint32_t a0)
{
    abi_SpeedToPos();
    abi_ObjFloorDist();
    uint16_t d1 = (uint16_t)M68K.d[1];
    cmp_w(d1, 0xFFF8);                       /* cmpi.w #-8,d1; blt: slope too steep */
    bool hit = (int16_t)d1 < -8;
    if (!hit) {
        cmp_w(d1, 0x000C);                   /* cmpi.w #$C,d1; bge: drop too large */
        hit = (int16_t)d1 >= 0x0C;
    }
    if (hit) {                               /* .ledgeHit */
        subi_m8(a0 + ob2ndRout, 2);
        m68k_wr16(a0 + objoff_30, MOTO_LEDGE_WAIT);
        m68k_wr16(a0 + obVelX, 0);
        m68k_wr8(a0 + obAnim, 0);
        ccr_logic(0, 8);
        return;
    }
    add_m16(a0 + obY, d1);
    subi_m8(a0 + objoff_33, 1);              /* subq.b #1,moto_smokewait(a0); bpl */
    if (!(M68K.sr & M68K_SR_N)) return;
    m68k_wr8(a0 + objoff_33, MOTO_SMOKE_WAIT);
    ccr_logic(MOTO_SMOKE_WAIT, 8);
    abi_FindFreeObj();
    if (!(M68K.sr & M68K_SR_Z)) return;      /* bne.s .return: object RAM full */
    uint32_t a1 = M68K.a[1];
    m68k_wr8(a1 + obID, 0x40);               /* id_MotoBug: the smoke particle */
    uint16_t x = m68k_rd16(a0 + obX);
    m68k_wr16(a1 + obX, x);
    uint16_t y = m68k_rd16(a0 + obY);
    m68k_wr16(a1 + obY, y);
    uint8_t st = m68k_rd8(a0 + obStatus);
    m68k_wr8(a1 + obStatus, st);
    m68k_wr8(a1 + obAnim, 2);                /* smoke animation */
    ccr_logic(2, 8);
}

static void moto_action(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Moto_ActIndex, ob2ndRout); /* jsr Moto_ActIndex(pc,d1.w) */
    if (t == S1_Moto_Action_Ledge) moto_ledge(a0);
    else if (t == S1_Moto_Action_Drive) moto_drive(a0);
    else call_routine(t);
    M68K.a[1] = S1_Ani_Moto;
    abi_AnimateSprite();
    abi_RememberState();                     /* falls through into RememberState */
}

void obj_MotoBug(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_Moto_Index); /* jmp Moto_Index(pc,d1.w) */
    if (t == S1_Moto_Main) moto_main(a0);
    else if (t == S1_Moto_Action) moto_action(a0);
    else if (t == S1_Moto_Smoke_Animate) moto_smoke_animate();
    else if (t == S1_Moto_Smoke_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* ---- Crabmeat (object $1F): walks, stops, fires two balls ------------------------------- */

enum { obAngle = 0x26, crab_timedelay = 0x30, crab_flags = 0x32 };

/* Crab_SetAni: d0 = 0 flat, 1 / 2 sloped (which leg depends on the slope and facing). */
static void crab_set_ani(uint32_t a0)
{
    moveq(D_(0), 0);
    uint8_t angle = m68k_rd8(a0 + obAngle);
    move_b(D_(3), angle);
    bool left = false;
    if (angle & 0x80) {                      /* ascending */
        cmp_b(angle, 0xFA);
        if (angle > 0xFA) return;            /* bhi: not steep */
        moveq(D_(0), 2);
        left = btst(m68k_rd8(a0 + obStatus), 0);
        if (left) return;
        moveq(D_(0), 1);
    } else {                                 /* descending */
        cmp_b(angle, 6);
        if (angle < 6) return;               /* blo: not steep */
        moveq(D_(0), 1);
        left = btst(m68k_rd8(a0 + obStatus), 0);
        if (left) return;
        moveq(D_(0), 2);
    }
}

/* addq.b #3,d0; move.b d0,obAnim(a0): the walking set of animations */
static void crab_walk_anim(uint32_t a0)
{
    ccr_add(lo_b(M68K.d[0]), 3, 8);
    M68K.d[0] = set_b(M68K.d[0], lo_b(M68K.d[0]) + 3u);
    m68k_wr8(a0 + obAnim, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
}

static void crab_main(uint32_t a0)
{
    m68k_wr8(a0 + obHeight, 32 / 2);
    m68k_wr8(a0 + obWidth, 16 / 2);
    m68k_wr32(a0 + obMap, S1_Map_Crab);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Crabmeat);
    m68k_wr8(a0 + obRender, 4);
    m68k_wr8(a0 + obPriority, 3);
    m68k_wr8(a0 + obColType, 0x06);          /* col_badnik | col_32x32 */
    m68k_wr8(a0 + obActWid, 42 / 2);
    ccr_logic(42 / 2, 8);
    abi_ObjectFall();
    abi_ObjFloorDist();
    uint16_t d1 = (uint16_t)M68K.d[1];
    tst_w(d1);
    if (!(d1 & 0x8000)) { s1_fix_fell_out(a0); return; }   /* bpl.s .hide */
    add_m16(a0 + obY, d1);
    m68k_wr8(a0 + obAngle, lo_b(M68K.d[3]));
    m68k_wr16(a0 + obVelY, 0);
    ccr_logic(0, 16);
    addi_m8(a0 + obRoutine, 2);
    s1_fix_fell_out(a0);                     /* .hide (MOD(fixbugs)) */
}

static void crab_fireball(uint32_t a0, bool right)
{
    uint32_t a1 = M68K.a[1];
    m68k_wr8(a1 + obID, 0x1F);               /* id_Crabmeat, as Crab_BallMain */
    m68k_wr8(a1 + obRoutine, 6);
    m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
    if (right) add_m16(a1 + obX, 0x10);      /* right / left claw */
    else sub_m16(a1 + obX, 0x10);
    m68k_wr16(a1 + obY, m68k_rd16(a0 + obY));
    m68k_wr16(a1 + obVelX, right ? 0x0100 : 0xFF00);
    ccr_logic(right ? 0x0100 : 0xFF00, 16);
}

static void crab_fire(uint32_t a0)
{
    m68k_wr16(a0 + crab_timedelay, 60 - 1);
    m68k_wr8(a0 + obAnim, 6);                /* firing animation */
    ccr_logic(6, 8);
    abi_FindFreeObj();
    if (M68K.sr & M68K_SR_Z) crab_fireball(a0, false);
    abi_FindFreeObj();
    if (M68K.sr & M68K_SR_Z) crab_fireball(a0, true);
}

static void crab_wait_fire(uint32_t a0)
{
    sub_m16(a0 + crab_timedelay, 1);
    if (!(M68K.sr & M68K_SR_N)) return;      /* bpl.s .return */
    uint8_t render = m68k_rd8(a0 + obRender);/* tst.b obRender(a0): on screen? */
    ccr_logic(render, 8);
    if ((render & 0x80) && bchg_m8(a0 + crab_flags, 1)) { crab_fire(a0); return; }
    addi_m8(a0 + ob2ndRout, 2);              /* .startMoving: Crab_Action_Scuttle */
    m68k_wr16(a0 + crab_timedelay, 128 - 1);
    m68k_wr16(a0 + obVelX, 0x80);
    crab_set_ani(a0);
    crab_walk_anim(a0);
    if (bchg_m8(a0 + obStatus, 0)) return;
    neg_m16(a0 + obVelX);
}

static void crab_init_fire(uint32_t a0)
{
    subi_m8(a0 + ob2ndRout, 2);              /* back to Crab_Action_WaitFire */
    m68k_wr16(a0 + crab_timedelay, 60 - 1);
    m68k_wr16(a0 + obVelX, 0);
    crab_set_ani(a0);
    m68k_wr8(a0 + obAnim, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
}

static void crab_scuttle(uint32_t a0)
{
    sub_m16(a0 + crab_timedelay, 1);
    if (M68K.sr & M68K_SR_N) { crab_init_fire(a0); return; } /* bmi.s .initFire */
    abi_SpeedToPos();
    if (bchg_m8(a0 + crab_flags, 0)) {       /* every other frame: align and animate */
        abi_ObjFloorDist();
        add_m16(a0 + obY, (uint16_t)M68K.d[1]);
        m68k_wr8(a0 + obAngle, lo_b(M68K.d[3]));
        crab_set_ani(a0);
        crab_walk_anim(a0);
        return;
    }
    move_w(D_(3), m68k_rd16(a0 + obX));      /* look 16 px ahead */
    add_w(D_(3), 16);
    if (btst(m68k_rd8(a0 + obStatus), 0)) sub_w(D_(3), 32);
    abi_ObjFloorDist2();
    uint16_t d1 = (uint16_t)M68K.d[1];
    cmp_w(d1, 0xFFF8);
    if ((int16_t)d1 < -8) { crab_init_fire(a0); return; }
    cmp_w(d1, 0x000C);
    if ((int16_t)d1 >= 0x0C) crab_init_fire(a0);
}

static void crab_action(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Crab_ActIndex, ob2ndRout);
    if (t == S1_Crab_Action_WaitFire) crab_wait_fire(a0);
    else if (t == S1_Crab_Action_Scuttle) crab_scuttle(a0);
    else call_routine(t);
    M68K.a[1] = S1_Ani_Crab;
    abi_AnimateSprite();
    abi_RememberState();                     /* bra.w RememberState */
}

static void crab_ball_move(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Crab;
    abi_AnimateSprite();
    abi_ObjectFall();
    if (!s1_fixbugs)                         /* MOD(fixbugs) */
    abi_DisplaySprite();                     /* FixBugs = 0: displayed, then maybe deleted */
    move_w(D_(0), m68k_rd16(S1_v_limitbtm2));
    add_w(D_(0), 224);
    uint16_t y = m68k_rd16(a0 + obY);
    cmp_w(M68K.d[0], y);
    if (lo_w(M68K.d[0]) < y) abi_DeleteObject(); /* blo.s .delete: below the level */
    else if (s1_fixbugs) abi_DisplaySprite();
}

static void crab_ball_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    m68k_wr32(a0 + obMap, S1_Map_Crab);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Crabmeat);
    m68k_wr8(a0 + obRender, 4);
    m68k_wr8(a0 + obPriority, 3);
    m68k_wr8(a0 + obColType, 0x87);          /* col_12x12 | col_hurt */
    m68k_wr8(a0 + obActWid, 16 / 2);
    m68k_wr16(a0 + obVelY, 0xFC00);          /* -$400: thrown upwards */
    m68k_wr8(a0 + obAnim, 7);
    ccr_logic(7, 8);
    crab_ball_move(a0);
}

void obj_Crabmeat(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_Crab_Index);
    if (t == S1_Crab_Main) crab_main(a0);
    else if (t == S1_Crab_Action) crab_action(a0);
    else if (t == S1_Crab_Delete) abi_DeleteObject();
    else if (t == S1_Crab_BallMain) crab_ball_main(a0);
    else if (t == S1_Crab_BallMove) crab_ball_move(a0);
    else jump_routine(t);
}

/* ---- Buzz Bomber (object $22): flies, stops near Sonic, fires a missile (object $23) --- */

enum { obSubtype = 0x28, buzz_timedelay = 0x32, buzz_buzzstate = 0x34,
       msl_timedelay = 0x32, msl_parent = 0x3C };

static void buzz_fire(uint32_t a0)
{
    abi_FindFreeObj();
    if (!(M68K.sr & M68K_SR_Z)) return;      /* bne.s .return: object RAM full */
    uint32_t a1 = M68K.a[1];
    m68k_wr8(a1 + obID, 0x23);               /* id_Missile */
    m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
    m68k_wr16(a1 + obY, m68k_rd16(a0 + obY));
    add_m16(a1 + obY, 0x1C);
    m68k_wr16(a1 + obVelY, 0x200);
    m68k_wr16(a1 + obVelX, 0x200);
    if (s1_fixbugs) moveq(D_(0), 0x18 - 4);  /* MOD(fixbugs): aligned */
    else
    move_w(D_(0), 0x18);                     /* FixBugs = 0: misaligned offset */
    if (!btst(m68k_rd8(a0 + obStatus), 0)) { /* facing left */
        neg_w(D_(0));
        neg_m16(a1 + obVelX);
    }
    add_m16(a1 + obX, lo_w(M68K.d[0]));
    m68k_wr8(a1 + obStatus, m68k_rd8(a0 + obStatus));
    m68k_wr16(a1 + msl_timedelay, 15 - 1);
    m68k_wr32(a1 + msl_parent, a0);
    m68k_wr8(a0 + buzz_buzzstate, 1);        /* already fired */
    m68k_wr16(a0 + buzz_timedelay, 60 - 1);
    m68k_wr8(a0 + obAnim, 2);                /* firing animation */
    ccr_logic(2, 8);
}

static void buzz_wait(uint32_t a0)
{
    sub_m16(a0 + buzz_timedelay, 1);
    if (!(M68K.sr & M68K_SR_N)) return;
    if (btst(m68k_rd8(a0 + buzz_buzzstate), 1)) { buzz_fire(a0); return; }
    addi_m8(a0 + ob2ndRout, 2);              /* Buzz_Action_Move */
    m68k_wr16(a0 + buzz_timedelay, 128 - 1);
    m68k_wr16(a0 + obVelX, 0x400);
    m68k_wr8(a0 + obAnim, 1);                /* flying */
    ccr_logic(1, 8);
    if (btst(m68k_rd8(a0 + obStatus), 0)) return;
    neg_m16(a0 + obVelX);
}

static void buzz_stop(uint32_t a0)
{
    subi_m8(a0 + ob2ndRout, 2);              /* back to Buzz_Action_Wait */
    m68k_wr16(a0 + obVelX, 0);
    m68k_wr8(a0 + obAnim, 0);                /* hovering */
    ccr_logic(0, 8);
}

static void buzz_move(uint32_t a0)
{
    sub_m16(a0 + buzz_timedelay, 1);
    if (M68K.sr & M68K_SR_N) {               /* .changeDirection */
        m68k_wr8(a0 + buzz_buzzstate, 0);
        bchg_m8(a0 + obStatus, 0);
        m68k_wr16(a0 + buzz_timedelay, 60 - 1);
        buzz_stop(a0);
        return;
    }
    abi_SpeedToPos();
    uint8_t state = m68k_rd8(a0 + buzz_buzzstate);
    ccr_logic(state, 8);
    if (state != 0) return;                  /* just fired: no refire until it turns */
    move_w(D_(0), m68k_rd16(S1_v_player + obX));
    sub_w(D_(0), m68k_rd16(a0 + obX));       /* distance to Sonic */
    if (lo_w(M68K.d[0]) & 0x8000) neg_w(D_(0));
    cmp_w(M68K.d[0], 96);
    if (lo_w(M68K.d[0]) >= 96) return;       /* bhs.s .return */
    uint8_t render = m68k_rd8(a0 + obRender);
    ccr_logic(render, 8);
    if (!(render & 0x80)) return;            /* off screen */
    m68k_wr8(a0 + buzz_buzzstate, 2);        /* near Sonic: fire after the delay */
    m68k_wr16(a0 + buzz_timedelay, 30 - 1);
    buzz_stop(a0);
}

static void buzz_action(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Buzz_ActIndex, ob2ndRout);
    if (t == S1_Buzz_Action_Wait) buzz_wait(a0);
    else if (t == S1_Buzz_Action_Move) buzz_move(a0);
    else call_routine(t);
    M68K.a[1] = S1_Ani_Buzz;
    abi_AnimateSprite();
    abi_RememberState();
}

static void buzz_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    m68k_wr32(a0 + obMap, S1_Map_Buzz);
    m68k_wr16(a0 + obGfx, S1_ArtTile_Buzz_Bomber);
    m68k_wr8(a0 + obRender, 4);
    m68k_wr8(a0 + obPriority, 3);
    m68k_wr8(a0 + obColType, 0x08);          /* col_48x24 | col_badnik */
    m68k_wr8(a0 + obActWid, 48 / 2);
    ccr_logic(48 / 2, 8);
    buzz_action(a0);
}

void obj_BuzzBomber(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_Buzz_Index);
    if (t == S1_Buzz_Main) buzz_main(a0);
    else if (t == S1_Buzz_Action) buzz_action(a0);
    else if (t == S1_Buzz_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* Missile (object $23). Msl_ChkCancel: delete the missile if its Buzz Bomber exploded. */
static bool msl_chk_cancel(uint32_t a0)
{
    M68K.a[1] = m68k_rd32(a0 + msl_parent);  /* movea.l msl_parent(a0),a1 */
    uint8_t id = m68k_rd8(M68K.a[1] + obID);
    cmp_b(id, 0x27);                         /* id_ExplosionItem */
    if (id != 0x27) return false;
    abi_DeleteObject();                      /* beq.s Msl_Delete */
    if (s1_fixbugs) moveq(D_(0), 0);         /* MOD(fixbugs): Z set: deleted */
    return true;
}

static void msl_animate_display(uint32_t a0)
{
    (void)a0;
    M68K.a[1] = S1_Ani_Missile;
    abi_AnimateSprite();
    abi_DisplaySprite();
}

static void msl_animate(uint32_t a0)
{
    if (msl_chk_cancel(a0) && s1_fixbugs) return;   /* FixBugs = 0: displayed even if deleted (MOD(fixbugs)) */
    msl_animate_display(a0);
}

void obj_Missile(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_Msl_Index);
    if (t == S1_Msl_Main) {
        sub_m16(a0 + msl_timedelay, 1);
        if (!(M68K.sr & M68K_SR_N)) { msl_chk_cancel(a0); return; } /* bpl.s Msl_ChkCancel */
        addi_m8(a0 + obRoutine, 2);          /* Msl_Animate */
        m68k_wr32(a0 + obMap, S1_Map_Missile);
        m68k_wr16(a0 + obGfx, S1_ArtTile_Buzz_Bomber | 0x2000); /* palette line 2 */
        m68k_wr8(a0 + obRender, 4);
        m68k_wr8(a0 + obPriority, 3);
        m68k_wr8(a0 + obActWid, 16 / 2);
        uint8_t st = m68k_rd8(a0 + obStatus);/* andi.b #status_xflip|status_yflip */
        m68k_wr8(a0 + obStatus, st & 3);
        ccr_logic(st & 3, 8);
        uint8_t sub = m68k_rd8(a0 + obSubtype);
        ccr_logic(sub, 8);
        if (sub == 0) { msl_animate(a0); return; }  /* fired by a Buzz Bomber */
        m68k_wr8(a0 + obRoutine, 8);         /* Msl_FromNewt */
        m68k_wr8(a0 + obColType, 0x87);
        m68k_wr8(a0 + obAnim, 1);
        ccr_logic(1, 8);
        msl_animate_display(a0);             /* bra.s Msl_FromNewt_Animate */
    } else if (t == S1_Msl_Animate) {
        msl_animate(a0);
    } else if (t == S1_Msl_FromBuzz) {
        if (btst(m68k_rd8(a0 + obStatus), 7)) { /* never set in the game */
            m68k_wr8(a0 + obID, 0x24);       /* id_UnusedExplosion */
            m68k_wr8(a0 + obRoutine, 0);
            ccr_logic(0, 8);
            jump_routine(S1_UnusedExplosion);
            return;
        }
        m68k_wr8(a0 + obColType, 0x87);      /* col_12x12 | col_hurt */
        m68k_wr8(a0 + obAnim, 1);
        abi_SpeedToPos();
        if (!s1_fixbugs)
        msl_animate_display(a0);             /* FixBugs = 0: displayed, then maybe deleted */
        move_w(D_(0), m68k_rd16(S1_v_limitbtm2));
        add_w(D_(0), 224);
        uint16_t y = m68k_rd16(a0 + obY);
        cmp_w(M68K.d[0], y);
        if (lo_w(M68K.d[0]) < y) abi_DeleteObject();
        else if (s1_fixbugs) msl_animate_display(a0);   /* MOD(fixbugs): only if kept */
    } else if (t == S1_Msl_Delete) {
        abi_DeleteObject();
    } else if (t == S1_Msl_FromNewt) {
        uint8_t render = m68k_rd8(a0 + obRender);
        ccr_logic(render, 8);
        if (!(render & 0x80)) { abi_DeleteObject(); return; }
        abi_SpeedToPos();
        msl_animate_display(a0);
    } else {
        jump_routine(t);
    }
}

/* ---- Newtron (object $42): appears near Sonic; blue drops and flies, green fires ------ */

enum { newt_fired = 0x32 };

/* bset #0,obStatus; d0 = Sonic X - Newtron X; face left (bclr) if Sonic is to the left.
 * Returns false when Sonic is to the left (the branch on bhs not taken). */
static bool newt_face_sonic(uint32_t a0)
{
    bset_m8(a0 + obStatus, 0);
    move_w(D_(0), m68k_rd16(S1_v_player + obX));
    uint16_t x = m68k_rd16(a0 + obX);
    bool right = lo_w(M68K.d[0]) >= x;       /* sub.w obX(a0),d0; bhs */
    sub_w(D_(0), x);
    return right;
}

static void newt_chk_distance(uint32_t a0)
{
    if (!newt_face_sonic(a0)) {
        neg_w(D_(0));
        bclr_m8(a0 + obStatus, 0);
    }
    cmp_w(M68K.d[0], 128);
    if (lo_w(M68K.d[0]) >= 128) return;      /* bhs.s .return: Sonic too far */
    addi_m8(a0 + ob2ndRout, 2);              /* Newt_Action_WaitDrop */
    m68k_wr8(a0 + obAnim, 1);                /* .drop */
    uint8_t sub = m68k_rd8(a0 + obSubtype);
    ccr_logic(sub, 8);
    if (sub == 0) return;
    m68k_wr16(a0 + obGfx, S1_ArtTile_Newtron | 0x2000); /* green: palette line 2 */
    m68k_wr8(a0 + ob2ndRout, 8);             /* Newt_Action_GreenNewtron */
    m68k_wr8(a0 + obAnim, 4);                /* .fires */
    ccr_logic(4, 8);
}

static void newt_drop(uint32_t a0)
{
    uint8_t frame = m68k_rd8(a0 + obFrame); /* never 1 here (UnusedOptimization = 0 code) */
    cmp_b(frame, 1);
    if (frame == 1) m68k_wr8(a0 + obColType, 0x0C);
    abi_ObjectFall();
    abi_ObjFloorDist();
    uint16_t d1 = (uint16_t)M68K.d[1];
    tst_w(d1);
    if (!(d1 & 0x8000)) return;              /* still falling */
    add_m16(a0 + obY, d1);
    m68k_wr16(a0 + obVelY, 0);
    addi_m8(a0 + ob2ndRout, 2);              /* Newt_Action_MoveOnFloor */
    m68k_wr8(a0 + obAnim, 2);                /* .fly1 */
    if (btst(m68k_rd8(a0 + obGfx), 5))       /* green (never here) */
        addi_m8(a0 + obAnim, 1);
    m68k_wr8(a0 + obColType, 0x0D);          /* col_40x16 | col_badnik */
    m68k_wr16(a0 + obVelX, 0x200);
    ccr_logic(0x200, 16);
    if (btst(m68k_rd8(a0 + obStatus), 0)) return;
    neg_m16(a0 + obVelX);
}

static void newt_wait_drop(uint32_t a0)
{
    uint8_t frame = m68k_rd8(a0 + obFrame);
    cmp_b(frame, 4);
    if (frame >= 4) { newt_drop(a0); return; } /* "appearing" animation finished */
    if (!newt_face_sonic(a0)) bclr_m8(a0 + obStatus, 0);
}

static void newt_move_on_floor(uint32_t a0)
{
    abi_SpeedToPos();
    abi_ObjFloorDist();
    uint16_t d1 = (uint16_t)M68K.d[1];
    cmp_w(d1, 0xFFF8);
    bool detach = (int16_t)d1 < -8;
    if (!detach) {
        cmp_w(d1, 0x000C);
        detach = (int16_t)d1 >= 0x0C;
    }
    if (detach) addi_m8(a0 + ob2ndRout, 2);  /* Newt_Action_MoveInAir */
    else add_m16(a0 + obY, d1);
}

static void newt_green(uint32_t a0)
{
    uint8_t frame = m68k_rd8(a0 + obFrame);
    cmp_b(frame, 1);
    if (frame == 1) {
        m68k_wr8(a0 + obColType, 0x0C);      /* destroyable: col_40x32 | col_badnik */
        ccr_logic(0x0C, 8);
    }
    frame = m68k_rd8(a0 + obFrame);
    cmp_b(frame, 2);
    if (frame != 2) return;
    uint8_t fired = m68k_rd8(a0 + newt_fired);
    ccr_logic(fired, 8);
    if (fired) return;
    m68k_wr8(a0 + newt_fired, 1);
    abi_FindFreeObj();
    if (!(M68K.sr & M68K_SR_Z)) return;
    uint32_t a1 = M68K.a[1];
    m68k_wr8(a1 + obID, 0x23);               /* id_Missile */
    m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
    m68k_wr16(a1 + obY, m68k_rd16(a0 + obY));
    sub_m16(a1 + obY, 8);
    m68k_wr16(a1 + obVelX, 0x200);
    move_w(D_(0), 0x14);
    if (!btst(m68k_rd8(a0 + obStatus), 0)) {
        neg_w(D_(0));
        neg_m16(a1 + obVelX);
    }
    add_m16(a1 + obX, lo_w(M68K.d[0]));
    m68k_wr8(a1 + obStatus, m68k_rd8(a0 + obStatus));
    m68k_wr8(a1 + obSubtype, 1);             /* "from Newtron" */
    ccr_logic(1, 8);
}

static void newt_action(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Newt_ActIndex, ob2ndRout);
    if (t == S1_Newt_Action_ChkDistance) newt_chk_distance(a0);
    else if (t == S1_Newt_Action_WaitDrop) newt_wait_drop(a0);
    else if (t == S1_Newt_Action_MoveOnFloor) newt_move_on_floor(a0);
    else if (t == S1_Newt_Action_MoveInAir) abi_SpeedToPos();
    else if (t == S1_Newt_Action_GreenNewtron) newt_green(a0);
    else call_routine(t);
    M68K.a[1] = S1_Ani_Newt;
    abi_AnimateSprite();
    abi_RememberState();
}

void obj_Newtron(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = routine_target(S1_Newt_Index);
    if (t == S1_Newt_Main) {
        addi_m8(a0 + obRoutine, 2);
        m68k_wr32(a0 + obMap, S1_Map_Newt);
        m68k_wr16(a0 + obGfx, S1_ArtTile_Newtron);
        m68k_wr8(a0 + obRender, 4);
        m68k_wr8(a0 + obPriority, 4);
        m68k_wr8(a0 + obActWid, 40 / 2);
        m68k_wr8(a0 + obHeight, 32 / 2);
        m68k_wr8(a0 + obWidth, 16 / 2);
        ccr_logic(16 / 2, 8);
        newt_action(a0);
    } else if (t == S1_Newt_Action) {
        newt_action(a0);
    } else if (t == S1_Newt_GreenDelete) {
        abi_DeleteObject();                  /* respawn flag stays set (original behaviour) */
    } else {
        jump_routine(t);
    }
}
