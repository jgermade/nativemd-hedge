/*
 * obj_syz.c - Spring Yard Zone's objects (s1disasm: _incObj/12 SYZ Search Light.asm,
 * 47 SYZ Bumper.asm, 58 SYZ Big Spiked Ball.asm, 43 Badnik - Roller.asm,
 * 50 Badnik - Yadrin.asm; REV01, FixBugs = 0).
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

void abi_FindFreeObj(void);
void abi_ObjHitWallLeft(void);
void abi_ObjHitWallRight(void);
void abi_QueueSound2(void);
void abi_AddPoints(void);
void abi_AnimateSprite(void);
void abi_CalcAngle(void);

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obVelX = 0x10, obVelY = 0x12, obHeight = 0x16, obWidth = 0x17, obPriority = 0x18,
    obActWid = 0x19, obFrame = 0x1A, obAnim = 0x1C, obTimeFrame = 0x1E, obColType = 0x20,
    obColProp = 0x21, obStatus = 0x22, obRespawnNo = 0x23, obRoutine = 0x24,
    ob2ndRout = 0x25, obAngle = 0x26, obSubtype = 0x28, jumping = 0x3C,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void muls_reg(uint32_t *d, uint32_t s) { muls_w(d, (int16_t)lo_w(s)); }

/* lea (v_objstate).w,a2; moveq #0,d0; move.b obRespawnNo(a0),d0: the entry's address, or
 * 0 when the object has none (beq). */
static uint32_t respawn_entry(uint32_t a0)
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    if (flag(M68K_SR_Z)) return 0;
    return M68K.a[2] + 2 + sext_w(lo_w(M68K.d[0]));
}

/* ---- Spinning light ($12): six frames, 8 frames each ---------------------------------- */
void obj_SpinningLight(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Light_Index, obRoutine);
    if (t == S1_Light_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Light);
        wr16_flags(a0 + obGfx, 0);                      /* ArtTile_Level */
        wr8_flags(a0 + obRender, 4);                    /* sprite_cam_field */
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 6);
    } else if (t != S1_Light_Animate) { jump_routine(t); return; }
    subi_m8(a0 + obTimeFrame, 1);
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obTimeFrame, 8 - 1);
        addi_m8(a0 + obFrame, 1);
        ccr_cmp(m68k_rd8(a0 + obFrame), 6, 8);
        if (!flag(M68K_SR_C)) wr8_flags(a0 + obFrame, 0);
    }
    if (s1_out_of_range(a0)) abi_DeleteObject();        /* .chkdel */
    else abi_DisplaySprite();
}

/* ---- Bumper ($47): bounces Sonic away from its centre at $700; 10 points for each of
 * the first 10 hits (counted in the respawn entry) ------------------------------------- */
static void bump_hit(uint32_t a0)
{
    clr8(a0 + obColProp);
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(1), m68k_rd16(a0 + obX));
    move_w(D(2), m68k_rd16(a0 + obY));
    sub_w(D(1), m68k_rd16(a1 + obX));
    sub_w(D(2), m68k_rd16(a1 + obY));
    abi_CalcAngle();
    abi_CalcSine();
    a1 = M68K.a[1];
    muls_w(D(1), -0x700);
    asr_l(D(1), 8);
    wr16_flags(a1 + obVelX, M68K.d[1]);
    muls_w(D(0), -0x700);
    asr_l(D(0), 8);
    wr16_flags(a1 + obVelY, M68K.d[0]);
    bset_m8(a1 + obStatus, 1);                          /* status_in_air */
    bclr_m8(a1 + obStatus, 4);                          /* status_rolljumping */
    bclr_m8(a1 + obStatus, 5);                          /* status_pushing */
    clr8(a1 + jumping);
    wr8_flags(a0 + obAnim, 1);
    move_w(D(0), 0xB4);                                 /* sfx_Bumper */
    abi_QueueSound2();
    uint32_t e = respawn_entry(a0);
    if (e) {
        ccr_cmp(m68k_rd8(e), 10 + 0x80, 8);
        if (!flag(M68K_SR_C)) return;                   /* hit 10 times: no more points */
        addi_m8(e, 1);
    }
    moveq(D(0), 1);                                     /* .addscore: 10 points */
    abi_AddPoints();
    abi_FindFreeObj();
    if (!flag(M68K_SR_Z)) return;
    a1 = M68K.a[1];
    wr8_flags(a1 + obID, 0x29);                         /* id_Points */
    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
    wr8_flags(a1 + obFrame, 4);                         /* "10" */
}

void obj_Bumper(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Bump_Index, obRoutine);
    if (t == S1_Bump_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Bump);
        wr16_flags(a0 + obGfx, 0x380);                  /* ArtTile_SYZ_Bumper */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obColType, 0xD7);                /* col_16x16_alt | col_special */
    } else if (t != S1_Bump_Hit) { jump_routine(t); return; }
    if (tst8(a0 + obColProp)) bump_hit(a0);             /* touched (set in ReactToItem) */
    M68K.a[1] = S1_Ani_Bump;                            /* Bump_Display */
    abi_AnimateSprite();
    if (!s1_out_of_range(a0)) { abi_DisplaySprite(); return; }
    uint32_t e = respawn_entry(a0);                     /* .delete */
    if (e) bclr_m8(e, 7);
    abi_DeleteObject();
}

/* ---- Big spiked ball ($58): still, left-right or up-down with oscillator $E, or circling
 * at radius $50 ------------------------------------------------------------------------ */
enum { bball_origY = 0x38, bball_origX = 0x3A, bball_radius = 0x3C, bball_speed = 0x3E };

static void bball_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    wr32_flags(a0 + obMap, S1_Map_BBall);
    wr16_flags(a0 + obGfx, 0x396);                      /* ArtTile_SYZ_Big_Spikeball */
    wr8_flags(a0 + obRender, 4);
    wr8_flags(a0 + obPriority, 4);
    wr8_flags(a0 + obActWid, 48 / 2);
    wr16_flags(a0 + bball_origX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + bball_origY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x86);                    /* col_32x32 | col_hurt */
    move_b(D(1), m68k_rd8(a0 + obSubtype));
    and_b(D(1), 0xF0);
    ext_w(D(1));
    uint32_t three = 3;
    asl_w_reg(D(1), three);                             /* asl.w #3,d1 */
    wr16_flags(a0 + bball_speed, M68K.d[1]);
    move_b(D(0), m68k_rd8(a0 + obStatus));
    {                                                   /* ror.b #2,d0 */
        uint8_t v = lo_b(M68K.d[0]), r = (uint8_t)((v >> 2) | (v << 6));
        move_b(D(0), r);
        ccr_set(M68K_SR_C, (r & 0x80) != 0);
    }
    and_b(D(0), 0xC0);
    wr8_flags(a0 + obAngle, M68K.d[0]);
    wr8_flags(a0 + bball_radius, 0x50);
}

static void bball_osc(uint32_t a0, uint32_t orig, uint32_t pos, uint16_t flipped)   /* d1 = $60 */
{
    move_w(D(1), 0x60);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_oscillate + 0xE));
    if (btst(m68k_rd8(a0 + obStatus), 0)) {             /* flipped */
        neg_w(D(0));
        add_w(D(0), flipped);                           /* add.w d1,d0 / addi.w #$60+$20,d0 */
    }
    move_w(D(1), m68k_rd16(a0 + orig));
    sub_w(D(1), M68K.d[0]);
    wr16_flags(a0 + pos, M68K.d[1]);
}

static void bball_circle(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + bball_speed));
    add_m16(a0 + obAngle, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    move_w(D(2), m68k_rd16(a0 + bball_origY));
    move_w(D(3), m68k_rd16(a0 + bball_origX));
    moveq(D(4), 0);
    move_b(D(4), m68k_rd8(a0 + bball_radius));
    move_l(D(5), M68K.d[4]);
    muls_reg(D(4), M68K.d[0]);
    asr_l(D(4), 8);
    muls_reg(D(5), M68K.d[1]);
    asr_l(D(5), 8);
    add_w(D(4), M68K.d[2]);
    add_w(D(5), M68K.d[3]);
    wr16_flags(a0 + obY, M68K.d[4]);
    wr16_flags(a0 + obX, M68K.d[5]);
}

void obj_BigSpikeBall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_BBall_Index, obRoutine);
    if (t == S1_BBall_Main) bball_main(a0);
    else if (t != S1_BBall_Move) { jump_routine(t); return; }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_BBall_Types + sext_w(M68K.d[0])));
    uint32_t ty = S1_BBall_Types + sext_w(M68K.d[1]);   /* jsr BBall_Types(pc,d1.w) */
    if (ty == S1_BBall_Type0_Stationary) { }
    else if (ty == S1_BBall_Type1_LeftRight) bball_osc(a0, bball_origX, obX, 0x60);
    else if (ty == S1_BBall_Type2_UpDown) bball_osc(a0, bball_origY, obY, 0x60 + 0x20);
    else if (ty == S1_BBall_Type2_Circling) bball_circle(a0);
    else call_routine(ty);
    if (s1_out_of_range_pos(a0 + bball_origX)) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Roller ($43): rolls in from the left once Sonic is 256 px past it, stops and unfolds
 * 48 px left of him (once), jumps at ledges ------------------------------------------- */
enum { roll_waitunfolded = 0x30, roll_stateflags = 0x32 };

/* Falls (invisible) until it meets the floor. Shared by Roller and Yadrin. */
static bool land_on_floor(uint32_t a0)
{
    abi_ObjectFall();
    abi_ObjFloorDist();
    tst_w(M68K.d[1]);
    if (!flag(M68K_SR_N)) return false;                 /* bpl.s .hide */
    add_m16(a0 + obY, lo_w(M68K.d[1]));
    wr16_flags(a0 + obVelY, 0);
    addi_m8(a0 + obRoutine, 2);
    return true;
}

static void roll_main(uint32_t a0)
{
    wr8_flags(a0 + obHeight, 28 / 2);
    wr8_flags(a0 + obWidth, 16 / 2);
    if (!land_on_floor(a0)) { s1_fix_fell_out(a0); return; }
    wr32_flags(a0 + obMap, S1_Map_Roll);
    wr16_flags(a0 + obGfx, 0x4B8);                      /* ArtTile_Roller */
    wr8_flags(a0 + obRender, 4);
    wr8_flags(a0 + obPriority, 4);
    wr8_flags(a0 + obActWid, 32 / 2);
    s1_fix_fell_out(a0);                                /* .hide (MOD(fixbugs)) */
}

static void roll_stop_and_unfold(uint32_t a0)
{
    if (tst8(a0 + roll_stateflags) & 0x80) return;      /* stopped before */
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), 48);
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (!flag(M68K_SR_C)) return;
    wr8_flags(a0 + obAnim, 0);
    wr8_flags(a0 + obColType, 0x0E);                    /* col_28x28 | col_badnik */
    clr16(a0 + obVelX);
    wr16_flags(a0 + roll_waitunfolded, 2 * 60);
    wr8_flags(a0 + ob2ndRout, 2);
    bset_m8(a0 + roll_stateflags, 7);
}

/* false: Roll_Action_FromLeft's addq.l #4,sp (no animation, no display this frame). */
static bool roll_act(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Roll_ActIndex, ob2ndRout);   /* jsr Roll_ActIndex(pc,d1.w) */
    if (t == S1_Roll_Action_FromLeft) {
        move_w(D(0), m68k_rd16(S1_v_player + obX));
        sub_w(D(0), 256);
        if (flag(M68K_SR_C)) return false;
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (flag(M68K_SR_C)) return false;
        addi_m8(a0 + ob2ndRout, 4);
        wr8_flags(a0 + obAnim, 2);
        wr16_flags(a0 + obVelX, 0x700);
        wr8_flags(a0 + obColType, 0x8E);                /* col_28x28 | col_hurt */
        return false;
    }
    if (t == S1_Roll_Action_Unfolded) {
        ccr_cmp(m68k_rd8(a0 + obAnim), 2, 8);
        if (flag(M68K_SR_Z)) { addi_m8(a0 + ob2ndRout, 2); return true; }   /* .rollAgain */
        sub_m16(a0 + roll_waitunfolded, 1);
        if (!flag(M68K_SR_N)) return true;
        wr8_flags(a0 + obAnim, 1);
        wr16_flags(a0 + obVelX, 0x700);
        wr8_flags(a0 + obColType, 0x8E);
    } else if (t == S1_Roll_Action_Rolling) {
        roll_stop_and_unfold(a0);
        abi_SpeedToPos();
        abi_ObjFloorDist();
        cmp_w(M68K.d[1], (uint16_t)-8);
        if (!lt()) {
            cmp_w(M68K.d[1], 0xC);
            if (lt()) { add_m16(a0 + obY, lo_w(M68K.d[1])); return true; }
        }
        addi_m8(a0 + ob2ndRout, 2);                     /* .ledgeHit */
        if (bset_m8(a0 + roll_stateflags, 0)) wr16_flags(a0 + obVelY, (uint16_t)-0x600);
    } else if (t == S1_Roll_Action_Jumping) {
        abi_ObjectFall();
        if (tst16(a0 + obVelY) & 0x8000) return true;
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) return true;
        add_m16(a0 + obY, lo_w(M68K.d[1]));
        subi_m8(a0 + ob2ndRout, 2);
        wr16_flags(a0 + obVelY, 0);
    } else call_routine(t);
    return true;
}

static void roll_action(uint32_t a0)
{
    if (!roll_act(a0)) return;
    M68K.a[1] = S1_Ani_Roll;
    abi_AnimateSprite();
    if (s1_fixbugs) { abi_RememberState(); return; }    /* MOD(fixbugs) */
    /* RememberState's copy with bgt (signed): it never despawns far to the left. */
    move_w(D(0), m68k_rd16(a0 + obX));
    and_w(D(0), 0xFF80);
    move_w(D(1), m68k_rd16(S1_v_screenposx));
    sub_w(D(1), 0x80);
    and_w(D(1), 0xFF80);
    sub_w(D(0), M68K.d[1]);
    cmp_w(M68K.d[0], 0x280);
    if (flag(M68K_SR_Z) || lt()) { abi_DisplaySprite(); return; }
    uint32_t e = respawn_entry(a0);                     /* .offscreen */
    if (e) bclr_m8(e, 7);
    abi_DeleteObject();
}

void obj_Roller(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Roll_Index, obRoutine);
    if (t == S1_Roll_Main) roll_main(a0);
    else if (t == S1_Roll_Action) roll_action(a0);
    else jump_routine(t);
}

/* ---- ChkHitLeftRightWall: every 4th frame (frame + d7), a wall ahead? Z clear if hit -- */
void abi_ChkHitLeftRightWall(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(S1_v_framecount));
    add_w(D(0), M68K.d[7]);
    and_w(D(0), 3);
    if (!flag(M68K_SR_Z)) { moveq(D(0), 0); return; }
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + obActWid));
    bool hit;
    if (tst16(a0 + obVelX) & 0x8000) {
        not_w(D(3));
        abi_ObjHitWallLeft();
        tst_w(M68K.d[1]);
        hit = flag(M68K_SR_N);
    } else {
        abi_ObjHitWallRight();
        tst_w(M68K.d[1]);
        hit = flag(M68K_SR_N);
    }
    moveq(D(0), hit ? 1 : 0);
}

/* ---- Yadrin ($50): walks, pauses a second at ledges and walls, turns ------------------ */
enum { yad_timedelay = 0x30 };

void obj_Yadrin(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Yad_Index, obRoutine);
    if (t == S1_Yad_Main) {
        wr32_flags(a0 + obMap, S1_Map_Yad);
        wr16_flags(a0 + obGfx, 0x247B);                 /* ArtTile_Yadrin | Tile_Pal2 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 40 / 2);
        wr8_flags(a0 + obHeight, 34 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        wr8_flags(a0 + obColType, 0xCC);                /* col_40x32 | col_special */
        if (land_on_floor(a0)) bchg_m8(a0 + obStatus, 0);   /* faces left */
        s1_fix_fell_out(a0);                            /* .hide (MOD(fixbugs)) */
        return;
    }
    if (t != S1_Yad_Action) { jump_routine(t); return; }
    uint32_t s = s1_routine_target(S1_Yad_ActIndex, ob2ndRout);   /* jsr */
    if (s == S1_Yad_Action_Wait) {
        sub_m16(a0 + yad_timedelay, 1);
        if (flag(M68K_SR_N)) {
            addi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + obVelX, (uint16_t)-0x100);
            wr8_flags(a0 + obAnim, 1);
            if (!bchg_m8(a0 + obStatus, 0)) neg_m16(a0 + obVelX);
        }
    } else if (s == S1_Yad_Action_Move) {
        abi_SpeedToPos();
        abi_ObjFloorDist();
        bool pause = true;
        cmp_w(M68K.d[1], (uint16_t)-8);
        if (!lt()) {
            cmp_w(M68K.d[1], 0xC);
            if (lt()) {
                add_m16(a0 + obY, lo_w(M68K.d[1]));
                abi_ChkHitLeftRightWall();
                pause = !flag(M68K_SR_Z);
            }
        }
        if (pause) {                                    /* .pause */
            subi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + yad_timedelay, 60 - 1);
            wr16_flags(a0 + obVelX, 0);
            wr8_flags(a0 + obAnim, 0);
        }
    } else call_routine(s);
    M68K.a[1] = S1_Ani_Yad;
    abi_AnimateSprite();
    abi_RememberState();
}
