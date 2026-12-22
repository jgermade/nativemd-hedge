/*
 * obj_mz.c - Marble Zone's objects (s1disasm: _incObj/54 MZ Invisible Lava Tag.asm,
 * 46 MZ Bricks.asm, 51 MZ Smashable Green Block.asm; REV01, FixBugs = 0).
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

void abi_FindNextFreeObj(void);
void abi_ObjHitCeiling(void);
void abi_ObjHitWallLeft(void);
void abi_ObjHitWallRight(void);
void abi_ChkObjectVisible(void);

static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obVelX = 0x10, obVelY = 0x12, obHeight = 0x16, obWidth = 0x17, obPriority = 0x18,
    obActWid = 0x19, obFrame = 0x1A, obAnim = 0x1C, obColType = 0x20, obStatus = 0x22,
    obRoutine = 0x24, obSolid = 0x25, obSubtype = 0x28,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }

/* ---- Invisible lava tag ($54): a hurt box of the subtype's width ----------------------- */
void obj_LavaTag(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LTag_Index, obRoutine);
    if (t == S1_LTag_Main) {
        addi_m8(a0 + obRoutine, 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        wr8_flags(a0 + obColType, m68k_rd8(S1_LTag_ColTypes + sext_w(M68K.d[0])));
        wr32_flags(a0 + obMap, S1_Map_LTag);
        wr8_flags(a0 + obRender, 0x84);                 /* sprite_rendered | sprite_cam_field */
    } else if (t != S1_LTag_ChkDel) { jump_routine(t); return; }
    if (s1_out_of_range(a0)) abi_DeleteObject();        /* out_of_range.w DeleteObject (bmi too) */
}

/* ---- Bricks ($46): solid; wobbling (oscillator $16), falling when Sonic is near, floating
 * on lava (oscillator $12) ------------------------------------------------------------- */
enum { brick_origY = 0x30 };

static void brick_wobble(uint32_t a0)                  /* Brick_Type01 */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_oscillate + 0x16));
    if (btst(m68k_rd8(a0 + obSubtype), 3)) {
        neg_w(D(0));
        add_w(D(0), 0x10);
    }
    move_w(D(1), m68k_rd16(a0 + brick_origY));          /* .wobble */
    sub_w(D(1), M68K.d[0]);
    wr16_flags(a0 + obY, M68K.d[1]);
}

static void brick_type(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Brick_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Brick_TypeIndex + sext_w(M68K.d[1]);    /* jsr Brick_TypeIndex(pc,d1.w) */
    if (t == S1_Brick_Type00) return;
    if (t == S1_Brick_Type02) {                         /* falls when Sonic is within $90 */
        move_w(D(0), m68k_rd16(S1_v_player + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (flag(M68K_SR_C)) neg_w(D(0));
        cmp_w(M68K.d[0], 0x90);                         /* .chkX */
        if (flag(M68K_SR_C)) wr8_flags(a0 + obSubtype, 3);
        brick_wobble(a0);
    } else if (t == S1_Brick_Type01) brick_wobble(a0);
    else if (t == S1_Brick_Type03) {                    /* falling */
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 0x18);
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) return;
        add_m16(a0 + obY, lo_w(M68K.d[1]));
        clr16(a0 + obVelY);
        wr16_flags(a0 + brick_origY, m68k_rd16(a0 + obY));
        wr8_flags(a0 + obSubtype, 4);
        move_w(D(0), m68k_rd16(M68K.a[1]));             /* the block it landed on */
        and_w(D(0), 0x3FF);
        cmp_w(M68K.d[0], 0x16A);                        /* REV01: lava */
        if (!flag(M68K_SR_C)) return;
        wr8_flags(a0 + obSubtype, 0);
    } else if (t == S1_Brick_Type04) {                  /* floating on lava */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_oscillate + 0x12));
        lsr_w(D(0), 3);
        move_w(D(1), m68k_rd16(a0 + brick_origY));
        sub_w(D(1), M68K.d[0]);
        wr16_flags(a0 + obY, M68K.d[1]);
    } else call_routine(t);
}

void obj_MarbleBrick(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Brick_Index, obRoutine);
    if (t == S1_Brick_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 30 / 2);
        wr8_flags(a0 + obWidth, 30 / 2);
        wr32_flags(a0 + obMap, S1_Map_Brick);
        wr16_flags(a0 + obGfx, 0x4000);                 /* ArtTile_Level | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 3);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr16_flags(a0 + brick_origY, m68k_rd16(a0 + obY));
        wr16_flags(a0 + 0x32, 0x5C0);                   /* UnusedOptimization = 0 */
    } else if (t != S1_Brick_Action) { jump_routine(t); return; }
    if (tst8(a0 + obRender) & 0x80) {
        brick_type(a0);
        move_w(D(1), 32 / 2 + 11);
        move_w(D(2), 32 / 2);
        move_w(D(3), 34 / 2);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
    }
    if (s1_out_of_range(a0)) abi_DeleteObject();        /* .chkdel (REV01) */
    else abi_DisplaySprite();
}

/* ---- Smashable green block ($51): rolled onto, it breaks into four fragments and gives
 * chained points (v_itembonus) ------------------------------------------------------- */
enum { smab_sonani = 0x32, smab_combo = 0x34 };

static bool smab_no_remember;                          /* MOD(fixbugs): addq.l #4,sp */

static void smab_fragment(uint32_t a0)
{
    abi_SpeedToPos();
    add_m16(a0 + obVelY, 0x38);                         /* gravity */
    if (s1_fixbugs) smab_no_remember = true;
    s1_display_chkdel(s1_offscreen, a0);   /* FixBugs = 0 (MOD(fixbugs)) */
}

static void smab_solid(uint32_t a0)
{
    wr16_flags(a0 + smab_combo, m68k_rd16(S1_v_itembonus));
    wr8_flags(a0 + smab_sonani, m68k_rd8(S1_v_player + obAnim));
    move_w(D(1), 32 / 2 + 11);
    move_w(D(2), 32 / 2);
    move_w(D(3), 34 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    if (!btst(m68k_rd8(a0 + obStatus), 3)) return;
    ccr_cmp(m68k_rd8(a0 + smab_sonani), 2, 8);          /* .smash: id_Roll */
    if (!flag(M68K_SR_Z)) return;
    wr16_flags(S1_v_itembonus, m68k_rd16(a0 + smab_combo));
    uint32_t a1 = M68K.a[1];                            /* Sonic, from SolidObject */
    bset_m8(a1 + obStatus, 2);
    wr8_flags(a1 + obHeight, 0x0E);
    wr8_flags(a1 + obWidth, 7);
    wr8_flags(a1 + obAnim, 2);
    wr16_flags(a1 + obVelY, 0xFD00);
    bset_m8(a1 + obStatus, 1);
    bclr_m8(a1 + obStatus, 3);
    wr8_flags(a1 + obRoutine, 2);
    bclr_m8(a0 + obStatus, 3);
    clr8(a0 + obSolid);
    wr8_flags(a0 + obFrame, 1);
    M68K.a[4] = S1_Smab_Speeds;
    moveq(D(1), 4 - 1);
    move_w(D(2), 0x38);
    abi_SmashObject();
    abi_FindFreeObj();
    if (flag(M68K_SR_Z)) {
        a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x29);                     /* id_Points */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        move_w(D(2), m68k_rd16(S1_v_itembonus));
        add_m16(S1_v_itembonus, 2);
        cmp_w(M68K.d[2], 3 * 2);
        if (!flag(M68K_SR_C)) moveq(D(2), 3 * 2);
        moveq(D(0), 0);                                 /* .bonus */
        move_w(D(0), m68k_rd16(S1_Smab_Scores + sext_w(M68K.d[2])));
        ccr_cmp(m68k_rd16(S1_v_itembonus), 16 * 2, 16);
        if (!flag(M68K_SR_C)) {
            move_w(D(0), 1000);
            moveq(D(2), 5 * 2);
        }
        abi_AddPoints();                                /* .givepoints */
        lsr_w(D(2), 1);
        wr8_flags(M68K.a[1] + obFrame, M68K.d[2]);
    }
    smab_fragment(a0);
}

void obj_SmashBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Smab_Index, obRoutine);   /* jsr Smab_Index(pc,d1.w) */
    smab_no_remember = false;
    if (t == S1_Smab_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Smab);
        wr16_flags(a0 + obGfx, 0x42B8);                 /* ArtTile_MZ_Block | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obFrame, m68k_rd8(a0 + obSubtype));   /* UnusedOptimization = 0 */
        smab_solid(a0);
    } else if (t == S1_Smab_Solid) smab_solid(a0);
    else if (t == S1_Smab_Fragment) smab_fragment(a0);
    else call_routine(t);
    if (smab_no_remember) return;
    abi_RememberState();                                /* bra.w */
}

/* ---- Wall of lava ($4E): chases Sonic once he has been near; a second, back part follows
 * it 128 px behind ------------------------------------------------------------------- */
enum { lwall_flag = 0x36, lwall_parent = 0x3C, obRespawnNo = 0x23 };

static void lwall_solid(uint32_t a0)
{
    move_w(D(1), 64 / 2 + 11);
    move_w(D(2), 48 / 2);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + obX));
    move_b(D(0), m68k_rd8(a0 + obRoutine));
    uint16_t saved = lo_w(M68K.d[0]);                   /* move.w d0,-(sp) */
    abi_SolidObject();
    move_w(D(0), saved);                                /* move.w (sp)+,d0 */
    wr8_flags(a0 + obRoutine, M68K.d[0]);
    ccr_cmp(m68k_rd16(a0 + obX), 0x6A0, 16);
    if (flag(M68K_SR_Z)) {                              /* at the end of its run */
        clr16(a0 + obVelX);
        clr8(a0 + lwall_flag);
    }
    M68K.a[1] = S1_Ani_LWall;                           /* .animateAndMove */
    abi_AnimateSprite();
    ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 4, 8);
    if (flag(M68K_SR_C)) abi_SpeedToPos();              /* not while Sonic is hurt or dead */
    if (!s1_fixbugs)                                    /* MOD(fixbugs): displayed if kept */
    abi_DisplaySprite();                                /* .displayOrDelete: FixBugs = 0 */
    if (tst8(a0 + lwall_flag) || !s1_out_of_range(a0)) {
        if (s1_fixbugs) abi_DisplaySprite();            /* .show */
        return;
    }
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);         /* .startDelete */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    if (!s1_fixbugs || lo_b(M68K.d[0]))                 /* MOD(fixbugs): only with an entry */
    bclr_m8(M68K.a[2] + 2 + sext_w(M68K.d[0]), 7);      /* FixBugs = 0: even with no entry */
    wr8_flags(a0 + obRoutine, 8);
}

static uint16_t abs_dist(uint32_t sonic, uint32_t obj)  /* sub.w; bhs; neg.w: d0 */
{
    move_w(D(0), m68k_rd16(sonic));
    sub_w(D(0), m68k_rd16(obj));
    if (flag(M68K_SR_C)) neg_w(D(0));
    return lo_w(M68K.d[0]);
}

static void lwall_chk_sonic(uint32_t a0)
{
    abs_dist(S1_v_player + obX, a0 + obX);
    cmp_w(M68K.d[0], 192);
    if (flag(M68K_SR_C)) {
        abs_dist(S1_v_player + obY, a0 + obY);
        cmp_w(M68K.d[0], 96);
        if (flag(M68K_SR_C)) {
            wr8_flags(a0 + lwall_flag, 1);
            lwall_solid(a0);
            return;
        }
    }
    if (tst8(a0 + lwall_flag)) {                        /* .checkMoveStart */
        wr16_flags(a0 + obVelX, 0x180);
        subi_m8(a0 + obRoutine, 2);
    }
    lwall_solid(a0);
}

void obj_LavaWall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LWall_Index, obRoutine);
    if (t == S1_LWall_Main) {
        addi_m8(a0 + obRoutine, 4);
        M68K.a[1] = a0;
        moveq(D(1), 2 - 1);
        bool first = true;
        do {
            if (!first) {
                abi_FindNextFreeObj();
                if (!flag(M68K_SR_Z)) continue;
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* .make */
            wr8_flags(a1 + obID, 0x4E);                 /* id_LavaWall */
            wr32_flags(a1 + obMap, S1_Map_LWall);
            wr16_flags(a1 + obGfx, 0x63A8);             /* ArtTile_MZ_Lava | Tile_Pal4 */
            wr8_flags(a1 + obRender, 4);
            wr8_flags(a1 + obActWid, 160 / 2);
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr8_flags(a1 + obPriority, 1);
            wr8_flags(a1 + obAnim, 0);
            wr8_flags(a1 + obColType, 0x94);            /* col_128x64 | col_hurt */
            wr32_flags(a1 + lwall_parent, a0);
        } while (dbf(1));                               /* .next */
        addi_m8(M68K.a[1] + obRoutine, 6);              /* the last one: the back part */
        wr8_flags(M68K.a[1] + obFrame, 4);
        lwall_chk_sonic(a0);
    } else if (t == S1_LWall_Solid) lwall_solid(a0);
    else if (t == S1_LWall_ChkSonic) lwall_chk_sonic(a0);
    else if (t == S1_LWall_BackChild) {
        uint32_t a1 = m68k_rd32(a0 + lwall_parent);
        M68K.a[1] = a1;
        ccr_cmp(m68k_rd8(a1 + obRoutine), 8, 8);
        if (flag(M68K_SR_Z)) { abi_DeleteObject(); return; }
        wr16_flags(a0 + obX, m68k_rd16(a1 + obX));
        sub_m16(a0 + obX, 128);
        abi_DisplaySprite();
    } else if (t == S1_LWall_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* ---- Basaran ($55): hangs from the ceiling, drops at Sonic, flies, goes back up -------- */
enum { bas_sonicY = 0x36, ob2ndRout = 0x25 };

static void bas_face_sonic(uint32_t a0)                /* Bas_CheckDistanceAndFaceSonic: cmp.w d2,d0 */
{
    move_w(D(1), 0x100);
    bset_m8(a0 + obStatus, 0);
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (flag(M68K_SR_C)) {
        neg_w(D(0));
        neg_w(D(1));
        bclr_m8(a0 + obStatus, 0);
    }
    cmp_w(M68K.d[0], M68K.d[2]);                        /* .checkDistance */
}

static bool bas_random(void)                           /* (v_vblank_byte + d7) & 7: one in eight */
{
    move_b(D(0), m68k_rd8(S1_v_vblank_byte));
    add_b(D(0), M68K.d[7]);
    and_b(D(0), 7);
    return flag(M68K_SR_Z);
}

static bool bas_deleted;                               /* MOD(fixbugs): addq.l #4,sp */

static void bas_action(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Bas_ActIndex, ob2ndRout);
    if (t == S1_Bas_Action_ChkSonic) {
        move_w(D(2), 128);
        bas_face_sonic(a0);
        if (!flag(M68K_SR_C)) return;
        move_w(D(0), m68k_rd16(S1_v_player + obY));
        wr16_flags(a0 + bas_sonicY, M68K.d[0]);
        sub_w(D(0), m68k_rd16(a0 + obY));
        if (flag(M68K_SR_C)) return;
        cmp_w(M68K.d[0], 128);
        if (!flag(M68K_SR_C)) return;
        uint16_t dbg = m68k_rd16(S1_v_debuguse);
        tst_w(dbg);
        if (dbg) return;
        if (!bas_random()) return;
        wr8_flags(a0 + obAnim, 1);
        addi_m8(a0 + ob2ndRout, 2);
    } else if (t == S1_Bas_Action_DropDown) {
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 0x18);
        move_w(D(2), 128);
        bas_face_sonic(a0);
        move_w(D(0), m68k_rd16(a0 + bas_sonicY));
        sub_w(D(0), m68k_rd16(a0 + obY));
        if (flag(M68K_SR_C)) {                          /* past Sonic: deleted off screen */
            if (!(tst8(a0 + obRender) & 0x80)) {        /* FixBugs = 0 */
                abi_DeleteObject();
                bas_deleted = s1_fixbugs;
            }
            return;
        }
        cmp_w(M68K.d[0], 16);
        if (!flag(M68K_SR_C)) return;
        wr16_flags(a0 + obVelX, M68K.d[1]);
        wr16_flags(a0 + obVelY, 0);
        wr8_flags(a0 + obAnim, 2);
        addi_m8(a0 + ob2ndRout, 2);
    } else if (t == S1_Bas_Action_Fly) {
        move_b(D(0), m68k_rd8(S1_v_vblank_byte));
        and_b(D(0), 0x0F);
        if (flag(M68K_SR_Z)) {
            move_w(D(0), 0xC0);                         /* sfx_Basaran */
            abi_QueueSound2();
        }
        abi_SpeedToPos();                               /* .move */
        abs_dist(S1_v_player + obX, a0 + obX);
        cmp_w(M68K.d[0], 128);                          /* .chkSonic */
        if (flag(M68K_SR_C)) return;
        if (!bas_random()) return;
        addi_m8(a0 + ob2ndRout, 2);
    } else if (t == S1_Bas_Action_BackToCeiling) {
        abi_SpeedToPos();
        sub_m16(a0 + obVelY, 0x18);
        abi_ObjHitCeiling();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) return;
        sub_m16(a0 + obY, lo_w(M68K.d[1]));
        uint16_t x = (uint16_t)(m68k_rd16(a0 + obX) & 0xFFF8);   /* andi.w #$FFF8,obX(a0) */
        wr16_flags(a0 + obX, x);
        clr16(a0 + obVelX);
        clr16(a0 + obVelY);
        clr8(a0 + obAnim);
        clr8(a0 + ob2ndRout);
    } else call_routine(t);
}

void obj_Basaran(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Bas_Index, obRoutine);
    if (t == S1_Bas_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Bas);
        wr16_flags(a0 + obGfx, 0x84B8);                 /* ArtTile_Basaran | Tile_Prio */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obHeight, 24 / 2);
        wr8_flags(a0 + obPriority, 2);
        wr8_flags(a0 + obColType, 0x0B);                /* col_16x16 | col_badnik */
        wr8_flags(a0 + obActWid, 32 / 2);
    } else if (t != S1_Bas_Action) { jump_routine(t); return; }
    bas_deleted = false;
    bas_action(a0);
    if (bas_deleted) return;
    M68K.a[1] = S1_Ani_Bas;
    abi_AnimateSprite();
    abi_RememberState();
}

/* ---- Lava ball maker ($13) and lava balls ($14; MZ, SLZ, the MZ boss) ------------------ */
enum { obDelayAni = 0x1F, obTimeFrame = 0x1E, lball_fromboss = 0x29, lball_origY = 0x30 };

static void lball_chkdel(uint32_t a0)                  /* LBall_ChkDel: out_of_range.w DeleteObject; rts */
{
    if (s1_out_of_range(a0)) abi_DeleteObject();
    else if (s1_fixbugs) abi_DisplaySprite();           /* MOD(fixbugs): bra.w DisplaySprite */
}

void obj_LavaMaker(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LavaM_Index, obRoutine);   /* jsr */
    if (t == S1_LavaM_Main) {
        addi_m8(a0 + obRoutine, 2);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        lsr_w(D(0), 4);
        and_w(D(0), 0x0F);
        wr8_flags(a0 + obDelayAni, m68k_rd8(S1_LavaM_Rates + sext_w(M68K.d[0])));
        wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
        uint8_t sub = (uint8_t)(m68k_rd8(a0 + obSubtype) & 0x0F);
        wr8_flags(a0 + obSubtype, sub);
        t = S1_LavaM_MakeLava;
    }
    if (t == S1_LavaM_MakeLava) {
        subi_m8(a0 + obTimeFrame, 1);
        if (flag(M68K_SR_Z)) {
            wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
            abi_ChkObjectVisible();
            if (flag(M68K_SR_Z)) {
                abi_FindFreeObj();
                if (flag(M68K_SR_Z)) {
                    uint32_t a1 = M68K.a[1];
                    wr8_flags(a1 + obID, 0x14);         /* id_LavaBall */
                    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                    wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
                }
            }
        }
    } else call_routine(t);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): not displayed */
        if (s1_out_of_range(a0)) abi_DeleteObject();
        return;
    }
    lball_chkdel(a0);                                   /* FixBugs = 0: bra.w LBall_ChkDel */
}

static void lball_stop(uint32_t a0, uint8_t anim, unsigned vel)   /* it hit a wall / floor */
{
    tst_w(M68K.d[1]);
    if (!flag(M68K_SR_N)) return;
    wr8_flags(a0 + obSubtype, 8);
    wr8_flags(a0 + obAnim, anim);
    wr16_flags(a0 + vel, 0);
}

static void lball_action(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_LBall_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_LBall_TypeIndex + sext_w(M68K.d[1]);   /* jsr LBall_TypeIndex(pc,d1.w) */
    if (t == S1_LBall_RiseAndFall) {
        add_m16(a0 + obVelY, 0x18);
        move_w(D(0), m68k_rd16(a0 + lball_origY));
        cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
        if (flag(M68K_SR_C)) addi_m8(a0 + obRoutine, 2);   /* back below its start: gone */
        bclr_m8(a0 + obStatus, 1);                      /* .checkYFlip */
        uint16_t v = m68k_rd16(a0 + obVelY);
        tst_w(v);
        if (v & 0x8000) bset_m8(a0 + obStatus, 1);
    } else if (t == S1_LBall_Up) {
        bset_m8(a0 + obStatus, 1);
        abi_ObjHitCeiling();
        lball_stop(a0, 1, obVelY);
    } else if (t == S1_LBall_Down) {
        bclr_m8(a0 + obStatus, 1);
        abi_ObjFloorDist();
        lball_stop(a0, 1, obVelY);
    } else if (t == S1_LBall_Left) {
        bset_m8(a0 + obStatus, 0);
        moveq(D(3), -8);
        abi_ObjHitWallLeft();
        lball_stop(a0, 3, obVelX);
    } else if (t == S1_LBall_Right) {
        bclr_m8(a0 + obStatus, 0);
        moveq(D(3), 8);
        abi_ObjHitWallRight();
        lball_stop(a0, 3, obVelX);
    } else if (t != S1_LBall_DoNothing) call_routine(t);
    abi_SpeedToPos();
    M68K.a[1] = S1_Ani_Fire;
    abi_AnimateSprite();
    lball_chkdel(a0);
}

void obj_LavaBall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LBall_Index, obRoutine);   /* jsr (FixBugs = 0) */
    if (t == S1_LBall_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 16 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        wr32_flags(a0 + obMap, S1_Map_Fire);
        wr16_flags(a0 + obGfx, 0x0345);                 /* ArtTile_MZ_Fireball */
        ccr_cmp(m68k_rd8(S1_v_zone), 3, 8);             /* id_SLZ */
        if (flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x0480);   /* ArtTile_SLZ_Fireball */
        wr8_flags(a0 + obRender, 4);                    /* .continueSetup */
        wr8_flags(a0 + obPriority, 3);
        wr8_flags(a0 + obColType, 0x8B);                /* col_16x16 | col_hurt */
        wr16_flags(a0 + lball_origY, m68k_rd16(a0 + obY));
        if (tst8(a0 + lball_fromboss)) addi_m8(a0 + obPriority, 2);
        moveq(D(0), 0);                                 /* .setSpeed */
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        add_w(D(0), M68K.d[0]);
        wr16_flags(a0 + obVelY, m68k_rd16(S1_LBall_Speeds + sext_w(M68K.d[0])));
        wr8_flags(a0 + obActWid, 16 / 2);
        ccr_cmp(m68k_rd8(a0 + obSubtype), 6, 8);
        if (!flag(M68K_SR_C)) {                         /* sideways */
            wr8_flags(a0 + obActWid, 32 / 2);
            wr8_flags(a0 + obAnim, 2);
            wr16_flags(a0 + obVelX, m68k_rd16(a0 + obVelY));
            wr16_flags(a0 + obVelY, 0);
        }
        move_w(D(0), 0xAE);                             /* .sound: sfx_Fireball */
        abi_QueueSound2();
        lball_action(a0);
    } else if (t == S1_LBall_Action) lball_action(a0);
    else if (t == S1_LBall_Delete) abi_DeleteObject();
    else call_routine(t);
    if (s1_fixbugs) return;                             /* MOD(fixbugs): jmp, the routines display */
    abi_DisplaySprite();                                /* bra.w DisplaySprite */
}

/* ---- Large green glass blocks ($30): a pillar and its sheen; still, moving with the
 * oscillator, sinking when stood on (stomped), or lowered by a switch ----------------- */
enum { glass_origY = 0x30, glass_distanceY = 0x32, glass_switch_flag = 0x34, glass_stomp_flags = 0x34,
       glass_stomp_first = 0x35, glass_stomp_distance = 0x36, glass_stomp_delay = 0x38, glass_parent = 0x3C };

static void glass_update_y(uint32_t a0)                /* Glass_UpdateY: obY = origY - d0 */
{
    move_w(D(1), m68k_rd16(a0 + glass_origY));
    sub_w(D(1), M68K.d[0]);
    wr16_flags(a0 + obY, M68K.d[1]);
}

static void glass_osc_minus16(void)                    /* move.b (v_oscillate+$12).w,d0; subi.w #16,d0 */
{
    move_b(D(0), m68k_rd8(S1_v_oscillate + 0x12));
    sub_w(D(0), 16);
}

static void glass_types(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Glass_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Glass_TypeIndex + sext_w(M68K.d[1]);    /* jmp Glass_TypeIndex(pc,d1.w) */
    if (t == S1_Glass_Type0_Stationary) return;
    if (t == S1_Glass_Type1_UpDown || t == S1_Glass_Type2_DownUp) {
        move_b(D(0), m68k_rd8(S1_v_oscillate + 0x12));
        move_w(D(1), 64);
        if (t == S1_Glass_Type2_DownUp) {
            neg_w(D(0));
            add_w(D(0), M68K.d[1]);
        }
        if (btst(m68k_rd8(a0 + obSubtype), 3)) {        /* Glass_Type12_MoveSheen: the sheen */
            neg_w(D(0));
            add_w(D(0), M68K.d[1]);
            lsr_b(D(0), 1);
            add_w(D(0), 32);
        }
        glass_update_y(a0);
    } else if (t == S1_Glass_Type3_Stomp) {
        if (btst(m68k_rd8(a0 + obSubtype), 3)) { glass_osc_minus16(); glass_update_y(a0); return; }
        if (!btst(m68k_rd8(a0 + obStatus), 3)) bclr_m8(a0 + glass_stomp_flags, 0);   /* .checkSonicStomp */
        else if (!tst8(a0 + glass_stomp_flags)) {      /* .sonicOnPillar: landed now */
            wr8_flags(a0 + glass_stomp_flags, 1);
            if (bset_m8(a0 + glass_stomp_first, 0)) {   /* not the first time */
                bset_m8(a0 + glass_stomp_flags, 7);
                wr16_flags(a0 + glass_stomp_distance, 16);
                wr8_flags(a0 + glass_stomp_delay, 10);
                ccr_cmp(m68k_rd16(a0 + glass_distanceY), 64, 16);
                if (flag(M68K_SR_Z)) wr16_flags(a0 + glass_stomp_distance, 64);
            }
        }
        if (tst8(a0 + glass_stomp_flags) & 0x80) {     /* .checkMoveDown */
            bool move = true;
            if (tst8(a0 + glass_stomp_delay)) {
                subi_m8(a0 + glass_stomp_delay, 1);
                if (!flag(M68K_SR_Z)) move = false;
            }
            if (move) {                                 /* .moveDown */
                uint16_t d = m68k_rd16(a0 + glass_distanceY);
                tst_w(d);
                bool stop = d == 0;
                if (!stop) {
                    sub_m16(a0 + glass_distanceY, 1);
                    sub_m16(a0 + glass_stomp_distance, 1);
                    stop = flag(M68K_SR_Z);
                }
                if (stop) bclr_m8(a0 + glass_stomp_flags, 7);   /* .stopMoveDown */
            }
        }
        move_w(D(0), m68k_rd16(a0 + glass_distanceY)); /* .setYDistance */
        glass_update_y(a0);
    } else if (t == S1_Glass_Type4_Switch) {
        if (btst(m68k_rd8(a0 + obSubtype), 3)) { glass_osc_minus16(); glass_update_y(a0); return; }
        bool down = tst8(a0 + glass_switch_flag) != 0;  /* Glass_ChkSwitch */
        if (!down) {
            M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + obSubtype));
            lsr_w(D(0), 4);
            if (tst8(M68K.a[2] + sext_w(M68K.d[0]))) {
                wr8_flags(a0 + glass_switch_flag, 1);
                down = true;
            }
        }
        if (down) {                                     /* .movePillarDown */
            uint16_t d = m68k_rd16(a0 + glass_distanceY);
            tst_w(d);
            if (d) sub_m16(a0 + glass_distanceY, 2);
        }
        move_w(D(0), m68k_rd16(a0 + glass_distanceY)); /* .setYDistance */
        glass_update_y(a0);
    } else jump_routine(t);
}

static void glass_solid(uint32_t a0, uint16_t h)
{
    glass_types(a0);
    move_w(D(1), 64 / 2 + 11);
    move_w(D(2), h / 2);
    move_w(D(3), (h + 2) / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();                                  /* bra.w */
}

static void glass_main(uint32_t a0)
{
    M68K.a[2] = S1_Glass_Vars1;
    moveq(D(1), 2 - 1);
    wr8_flags(a0 + obHeight, 144 / 2);
    ccr_cmp(m68k_rd8(a0 + obSubtype), 3, 8);
    if (!flag(M68K_SR_C)) {                             /* types 3+: the shorter pillar */
        M68K.a[2] = S1_Glass_Vars2;
        moveq(D(1), 2 - 1);
        wr8_flags(a0 + obHeight, 112 / 2);
    }
    M68K.a[1] = a0;                                     /* .IsType012 */
    bool first = true, done = true;
    do {
        if (!first) {
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) { done = false; break; }   /* .finalizePillar */
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* .makePillar */
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obID, 0x30);                     /* id_GlassBlock */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        ext_w(D(0));
        add_w(D(0), m68k_rd16(a0 + obY));
        wr16_flags(a1 + obY, M68K.d[0]);
        wr32_flags(a1 + obMap, S1_Map_Glass);
        wr16_flags(a1 + obGfx, 0xC38E);                 /* ArtTile_MZ_Glass_Pillar | Tile_Pal3 | Tile_Prio */
        wr8_flags(a1 + obRender, 4);
        wr16_flags(a1 + glass_origY, m68k_rd16(a1 + obY));
        wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
        wr8_flags(a1 + obActWid, 64 / 2);
        wr8_flags(a1 + obPriority, 4);
        wr8_flags(a1 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a1 + glass_parent, a0);
    } while (dbf(1));
    if (done) {                                         /* the last one: the sheen */
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obActWid, 32 / 2);
        wr8_flags(a1 + obPriority, 3);
        addi_m8(a1 + obSubtype, 1 << 3);
        uint8_t sub = (uint8_t)(m68k_rd8(a1 + obSubtype) & 0x0F);
        wr8_flags(a1 + obSubtype, sub);
    }
    wr16_flags(a0 + glass_distanceY, 144);              /* .finalizePillar */
    bset_m8(a0 + obRender, 4);                          /* sprite_customheight_bit */
    glass_solid(a0, 144);                               /* Glass_Pillar_UpDown */
}

void obj_GlassBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Glass_Index, obRoutine);   /* jsr */
    if (t == S1_Glass_Main) glass_main(a0);
    else if (t == S1_Glass_Pillar_UpDown) glass_solid(a0, 144);
    else if (t == S1_Glass_Pillar_Triggered) glass_solid(a0, 112);
    else if (t == S1_Glass_Sheen_UpDown || t == S1_Glass_Sheen_Triggered) {
        uint32_t a1 = m68k_rd32(a0 + glass_parent);
        M68K.a[1] = a1;
        wr16_flags(a0 + glass_distanceY, m68k_rd16(a1 + glass_distanceY));
        if (t == S1_Glass_Sheen_Triggered) wr16_flags(a0 + glass_origY, m68k_rd16(a1 + obY));
        glass_types(a0);
    } else call_routine(t);
    if (s1_out_of_range(a0)) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Lava geyser maker ($4C) and lava geysers ($4D): the maker waits for Sonic above it,
 * then a geyser shoots up (or, subtype 1, a lava wall comes down); under a push block
 * (subtype 0) the block is thrown up -------------------------------------------------- */
enum { gmake_timer = 0x32, gmake_time = 0x34, gmake_parent = 0x3C, geyser_origY = 0x30,
       obAniFrame = 0x1B };

static void geyser_chkdel(uint32_t a0)                 /* Geyser_ChkDel (FixBugs = 0: rts) */
{
    if (s1_out_of_range(a0)) abi_DeleteObject();
    else if (s1_fixbugs) abi_DisplaySprite();           /* MOD(fixbugs): bra.w DisplaySprite */
}

/* MOD(fixbugs): GeyserMaker's routines check the range themselves (jmp, no Geyser_ChkDel) */
static bool gmake_chkdel(uint32_t a0)
{
    if (!s1_fixbugs || !s1_out_of_range(a0)) return false;
    abi_DeleteObject();
    return true;
}

static void gmake_display(void)
{
    if (gmake_chkdel(M68K.a[0])) return;
    M68K.a[1] = S1_Ani_Geyser;
    abi_AnimateSprite();
    abi_DisplaySprite();
}

void obj_GeyserMaker(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_GMake_Index, obRoutine);   /* jsr (FixBugs = 0) */
    if (t == S1_GMake_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Geyser);
        wr16_flags(a0 + obGfx, 0xE3A8);                 /* ArtTile_MZ_Lava | Tile_Pal4 | Tile_Prio */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obActWid, 112 / 2);
        wr16_flags(a0 + gmake_time, 120);
        t = S1_GMake_Wait;
    }
    if (t == S1_GMake_Wait) {
        sub_m16(a0 + gmake_timer, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(a0 + gmake_timer, m68k_rd16(a0 + gmake_time));
            move_w(D(0), m68k_rd16(S1_v_player + obY));
            move_w(D(1), m68k_rd16(a0 + obY));
            cmp_w(M68K.d[0], M68K.d[1]);
            if (flag(M68K_SR_C)) {                      /* Sonic above it */
                sub_w(D(1), 0x170);
                cmp_w(M68K.d[0], M68K.d[1]);
                if (!flag(M68K_SR_C)) addi_m8(a0 + obRoutine, 2);   /* and within $170 */
            }
        }
        gmake_chkdel(a0);                               /* .cancel */
    } else if (t == S1_GMake_MakeLava) {
        addi_m8(a0 + obRoutine, 2);
        abi_FindNextFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x4D);                 /* id_LavaGeyser */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
            wr32_flags(a1 + gmake_parent, a0);
        }
        wr8_flags(a0 + obAnim, 1);                      /* .setAnim */
        if (tst8(a0 + obSubtype)) wr8_flags(a0 + obAnim, 4);
        else {                                          /* .shootUpPushBlock */
            uint32_t a1 = m68k_rd32(a0 + gmake_parent);
            M68K.a[1] = a1;
            bset_m8(a1 + obStatus, 1);
            wr16_flags(a1 + obVelY, 0xFA80);
        }
        gmake_display();
    } else if (t == S1_GMake_ChkType) {
        if (!tst8(a0 + obSubtype)) gmake_display();
        else { addi_m8(a0 + obRoutine, 2); gmake_chkdel(a0); }
    } else if (t == S1_GMake_Display) gmake_display();
    else if (t == S1_GMake_Delete) {
        wr8_flags(a0 + obAnim, 0);
        wr8_flags(a0 + obRoutine, 2);
        if (!tst8(a0 + obSubtype)) abi_DeleteObject();
        else gmake_chkdel(a0);
    } else call_routine(t);
    if (s1_fixbugs) return;                             /* MOD(fixbugs): jmp */
    geyser_chkdel(a0);                                  /* bra.w Geyser_ChkDel */
}

/* Geyser_Main's creation loop: d1 + 1 parts, a1 = the next free slot (FindNextFreeObj)
 * except when entered at .makeLava (bsr.s .makeLava: a1 given). */
static void geyser_make_parts(uint32_t a0, bool at_make)
{
    do {
        if (!at_make) {                                 /* .loopCreateLava */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) continue;
        }
        at_make = false;
        uint32_t a1 = M68K.a[1];                        /* .makeLava */
        wr8_flags(a1 + obID, 0x4D);
        wr32_flags(a1 + obMap, S1_Map_Geyser);
        wr16_flags(a1 + obGfx, 0x63A8);                 /* ArtTile_MZ_Lava | Tile_Pal4 */
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obActWid, FIX(112 / 2, 64 / 2)); /* FixBugs = 0 (MOD(fixbugs)) */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
        wr8_flags(a1 + obPriority, 1);
        wr8_flags(a1 + obAnim, 5);
        if (tst8(a0 + obSubtype)) wr8_flags(a1 + obAnim, 2);
    } while (dbf(1));                                   /* .next */
}

static void geyser_action(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Geyser_Types + sext_w(M68K.d[0])));
    uint32_t t = S1_Geyser_Types + sext_w(M68K.d[1]);  /* jsr Geyser_Types(pc,d1.w) */
    if (t == S1_Geyser_Type00 || t == S1_Geyser_Type01) {
        add_m16(a0 + obVelY, 0x18);
        move_w(D(0), m68k_rd16(a0 + geyser_origY));
        cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
        if (flag(M68K_SR_C)) {                          /* back down: done */
            addi_m8(a0 + obRoutine, 4);
            uint32_t a1 = m68k_rd32(a0 + gmake_parent);
            M68K.a[1] = a1;
            wr8_flags(a1 + obAnim, t == S1_Geyser_Type00 ? 3 : 1);
        }
    } else call_routine(t);
    abi_SpeedToPos();
    M68K.a[1] = S1_Ani_Geyser;
    abi_AnimateSprite();
    geyser_chkdel(a0);
}

static void geyser_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    wr16_flags(a0 + geyser_origY, m68k_rd16(a0 + obY));
    if (tst8(a0 + obSubtype)) sub_m16(a0 + obY, 0x250);
    moveq(D(0), 0);                                     /* .setSpeed */
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    add_w(D(0), M68K.d[0]);
    wr16_flags(a0 + obVelY, m68k_rd16(S1_Geyser_Speeds + sext_w(M68K.d[0])));
    M68K.a[1] = a0;
    moveq(D(1), 2 - 1);
    geyser_make_parts(a0, true);                        /* bsr.s .makeLava */
    uint32_t a1 = M68K.a[1];                            /* .configureLavaObjects: the column */
    add_m16(a1 + obY, 0x60);
    wr16_flags(a1 + geyser_origY, m68k_rd16(a0 + geyser_origY));
    add_m16(a1 + geyser_origY, 0x60);
    wr8_flags(a1 + obColType, 0x93);                    /* col_64x224 | col_hurt */
    wr8_flags(a1 + obHeight, 256 / 2);
    bset_m8(a1 + obRender, 4);                          /* sprite_customheight_bit */
    addi_m8(a1 + obRoutine, 4);
    wr32_flags(a1 + gmake_parent, a0);
    if (tst8(a0 + obSubtype)) {                         /* the lava wall: one more part */
        moveq(D(1), 1 - 1);
        geyser_make_parts(a0, false);                   /* bsr.w .loopCreateLava */
        a1 = M68K.a[1];
        addi_m8(a1 + obRoutine, 2);
        bset_m8(a1 + obGfx, 4);
        add_m16(a1 + obY, 0x100);
        wr8_flags(a1 + obPriority, 0);
        wr16_flags(a1 + geyser_origY, m68k_rd16(a0 + geyser_origY));
        wr32_flags(a1 + gmake_parent, m68k_rd32(a0 + gmake_parent));
        wr8_flags(a0 + obSubtype, 0);
    }
    move_w(D(0), 0xC8);                                 /* .sound: sfx_Burning */
    abi_QueueSound2();
    geyser_action(a0);
}

static void geyser_big_wall(uint32_t a0)               /* routine 4: the column follows the head */
{
    uint32_t a1 = m68k_rd32(a0 + gmake_parent);
    M68K.a[1] = a1;
    ccr_cmp(m68k_rd8(a1 + obRoutine), 6, 8);
    if (flag(M68K_SR_Z)) { abi_DeleteObject(); return; }
    move_w(D(0), m68k_rd16(a1 + obY));
    add_w(D(0), 0x60);
    wr16_flags(a0 + obY, M68K.d[0]);
    sub_w(D(0), m68k_rd16(a0 + geyser_origY));
    neg_w(D(0));
    moveq(D(1), 8);
    cmp_w(M68K.d[0], 0x40);
    if (flag(M68K_SR_N) != flag(M68K_SR_V)) moveq(D(1), 0x0B);   /* blt (bge skips) */
    cmp_w(M68K.d[0], 0x80);                             /* .checkLong */
    if (!(flag(M68K_SR_Z) || flag(M68K_SR_N) != flag(M68K_SR_V))) moveq(D(1), 0x0E);   /* bgt */
    subi_m8(a0 + obTimeFrame, 1);                       /* .aniFrameOffset */
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obTimeFrame, 8 - 1);
        addi_m8(a0 + obAniFrame, 1);
        ccr_cmp(m68k_rd8(a0 + obAniFrame), 2, 8);
        if (!flag(M68K_SR_C)) wr8_flags(a0 + obAniFrame, 0);
    }
    move_b(D(0), m68k_rd8(a0 + obAniFrame));            /* .setLavaWallFrame */
    add_b(D(0), M68K.d[1]);
    wr8_flags(a0 + obFrame, M68K.d[0]);
    geyser_chkdel(a0);
}

void obj_LavaGeyser(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Geyser_Index, obRoutine);   /* jsr (FixBugs = 0) */
    if (t == S1_Geyser_Main) geyser_main(a0);
    else if (t == S1_Geyser_Action) geyser_action(a0);
    else if (t == S1_Geyser_BigLavaWall) geyser_big_wall(a0);
    else if (t == S1_Geyser_Delete) abi_DeleteObject();
    else call_routine(t);
    if (s1_fixbugs) return;                             /* MOD(fixbugs): jmp */
    abi_DisplaySprite();                                /* bra.w DisplaySprite */
}

/* ---- Chained stompers ($31): a block on a chain (with spikes, a ceiling piece), falling
 * on its own, when Sonic is near or on a switch; crushes Sonic under it -------------- */
enum { cstom_origY = 0x30, cstom_current = 0x32, cstom_length = 0x34, cstom_rising = 0x36,
       cstom_delay = 0x38, cstom_switch = 0x3A, cstom_parent = 0x3C };

static void cstom_update_y(uint32_t a0)                /* CStom_UpdateBlockY */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + cstom_current));
    add_w(D(0), m68k_rd16(a0 + cstom_origY));
    wr16_flags(a0 + obY, M68K.d[0]);
}

static void cstom_rise_sound(uint32_t a0)
{
    move_b(D(0), m68k_rd8(S1_v_vblank_byte));
    and_b(D(0), 0x0F);
    if (!flag(M68K_SR_Z)) return;
    if (!(tst8(a0 + obRender) & 0x80)) return;
    move_w(D(0), 0xC7);                                 /* sfx_ChainRise */
    abi_QueueSound2();
}

/* .falling: true when it landed (at its length) this frame. */
static bool cstom_fall(uint32_t a0)
{
    move_w(D(1), m68k_rd16(a0 + cstom_length));
    cmp_w(M68K.d[1], m68k_rd16(a0 + cstom_current));
    if (flag(M68K_SR_Z)) return false;
    move_w(D(0), m68k_rd16(a0 + obVelY));
    add_m16(a0 + obVelY, 0x70);
    add_m16(a0 + cstom_current, lo_w(M68K.d[0]));
    cmp_w(M68K.d[1], m68k_rd16(a0 + cstom_current));
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) return false;   /* bhi */
    wr16_flags(a0 + cstom_current, M68K.d[1]);
    wr16_flags(a0 + obVelY, 0);
    return true;
}

static void cstom_stomp_sound(uint32_t a0)
{
    if (!(tst8(a0 + obRender) & 0x80)) return;
    move_w(D(0), 0xBD);                                 /* sfx_ChainStomp */
    abi_QueueSound2();
}

static void cstom_types(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_CStom_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_CStom_TypeIndex + sext_w(M68K.d[1]);    /* jmp CStom_TypeIndex(pc,d1.w) */
    if (t == S1_CStom_SwitchActivated) {
        M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + cstom_switch));
        if (!tst8(M68K.a[2] + sext_w(M68K.d[0]))) {     /* .falling */
            if (cstom_fall(a0)) cstom_stomp_sound(a0);
            cstom_update_y(a0);
            return;
        }
        bool stop = false;
        uint16_t y = m68k_rd16(S1_v_obj31ypos);
        tst_w(y);
        if (y & 0x8000) {
            ccr_cmp(m68k_rd8(a0 + cstom_current), 0x10, 8);
            stop = flag(M68K_SR_Z);
        }
        if (!stop) {                                    /* .checkRising */
            uint16_t c = m68k_rd16(a0 + cstom_current);
            tst_w(c);
            stop = c == 0;
        }
        if (!stop) {
            cstom_rise_sound(a0);
            sub_m16(a0 + cstom_current, 0x80);          /* .rise */
            if (!flag(M68K_SR_C)) { cstom_update_y(a0); return; }
            wr16_flags(a0 + cstom_current, 0);
        }
        wr16_flags(a0 + obVelY, 0);                     /* .stop */
        cstom_update_y(a0);
    } else if (t == S1_CStom_AutoStomp) {
        uint16_t r = m68k_rd16(a0 + cstom_rising);
        tst_w(r);
        if (!r) {                                       /* .falling */
            if (cstom_fall(a0)) {
                wr16_flags(a0 + cstom_rising, 1);
                wr16_flags(a0 + cstom_delay, 60);
                cstom_stomp_sound(a0);
            }
        } else {
            uint16_t d = m68k_rd16(a0 + cstom_delay);
            tst_w(d);
            if (d) sub_m16(a0 + cstom_delay, 1);
            else {
                cstom_rise_sound(a0);                   /* .risingSound */
                sub_m16(a0 + cstom_current, 0x80);      /* .rise */
                if (flag(M68K_SR_C)) {
                    wr16_flags(a0 + cstom_current, 0);
                    wr16_flags(a0 + obVelY, 0);
                    wr16_flags(a0 + cstom_rising, 0);
                }
            }
        }
        cstom_update_y(a0);                             /* .finish */
    } else if (t == S1_CStom_WaitForSonic) {
        move_w(D(0), m68k_rd16(S1_v_player + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (flag(M68K_SR_C)) neg_w(D(0));
        cmp_w(M68K.d[0], 144);                          /* .chkX */
        if (flag(M68K_SR_C)) addi_m8(a0 + obSubtype, 1);
        cstom_update_y(a0);
    } else jump_routine(t);
}

static void cstom_chkdel(uint32_t a0)                  /* CStom_ChkDel (FixBugs = 0) */
{
    s1_display_chkdel(s1_out_of_range, a0);             /* the display before it (MOD(fixbugs)) */
}

static void cstom_main_block(uint32_t a0)
{
    cstom_types(a0);
    wr16_flags(S1_v_obj31ypos, m68k_rd16(a0 + obY));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    add_w(D(1), 11);
    move_w(D(2), 24 / 2);
    move_w(D(3), 26 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    if (btst(m68k_rd8(a0 + obStatus), 3)) {             /* stood on */
        ccr_cmp(m68k_rd8(a0 + cstom_current), 0x10, 8);
        if (flag(M68K_SR_C)) {                          /* pressed against the ceiling */
            M68K.a[2] = a0;
            M68K.a[0] = sext_w(S1_v_player & 0xFFFF);
            abi_KillSonic();
            M68K.a[0] = M68K.a[2];
        }
    }
    cstom_chkdel(a0);                                   /* .display: FixBugs = 0 */
}

static void cstom_main(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    if (flag(M68K_SR_N)) {                              /* $8x: on a switch */
        and_w(D(0), 0x7F);
        add_w(D(0), M68K.d[0]);
        M68K.a[2] = S1_CStom_SwchNums + sext_w(M68K.d[0]);
        wr8_flags(a0 + cstom_switch, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obSubtype, M68K.d[0]);
    }
    and_b(D(0), 0x0F);                                  /* .loadChainLength */
    add_w(D(0), M68K.d[0]);
    move_w(D(2), m68k_rd16(S1_CStom_Lengths + sext_w(M68K.d[0])));
    tst_w(M68K.d[0]);
    if (flag(M68K_SR_Z)) wr16_flags(a0 + cstom_current, M68K.d[2]);   /* the switch type starts down */
    M68K.a[2] = S1_CStom_Var;                           /* .loadStomperObjects */
    M68K.a[1] = a0;
    moveq(D(1), 4 - 1);
    bool first = true, done = true;
    for (;;) {
        if (!first) {                                   /* .loopMakeStomper */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) { done = false; break; }
        }
        first = false;
        uint32_t a1;
    make:
        a1 = M68K.a[1];                                 /* .makeStomper */
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a1 + obID, 0x31);                     /* id_ChainStomp */
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        ext_w(D(0));
        add_w(D(0), m68k_rd16(a0 + obY));
        wr16_flags(a1 + obY, M68K.d[0]);
        wr32_flags(a1 + obMap, S1_Map_CStom);
        wr16_flags(a1 + obGfx, 0x0300);                 /* ArtTile_MZ_Spike_Stomper */
        wr8_flags(a1 + obRender, 4);
        wr16_flags(a1 + cstom_origY, m68k_rd16(a1 + obY));
        wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
        wr8_flags(a1 + obActWid, 32 / 2);
        wr16_flags(a1 + cstom_length, M68K.d[2]);
        wr8_flags(a1 + obPriority, 4);
        wr8_flags(a1 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        ccr_cmp(m68k_rd8(a1 + obFrame), 1, 8);
        if (flag(M68K_SR_Z)) {                          /* the spikes */
            sub_w(D(1), 1);
            move_b(D(0), m68k_rd8(a0 + obSubtype));
            and_w(D(0), 0xF0);
            cmp_w(M68K.d[0], 0x20);
            if (flag(M68K_SR_Z)) goto make;             /* type $2x: none (this slot is the next part) */
            wr8_flags(a1 + obActWid, 112 / 2);
            wr8_flags(a1 + obColType, 0x90);            /* col_80x32 | col_hurt */
            add_w(D(1), 1);
        }
        wr32_flags(a1 + cstom_parent, a0);              /* .next */
        if (!dbf(1)) break;
    }
    if (done) wr8_flags(M68K.a[1] + obPriority, 3);
    moveq(D(0), 0);                                     /* .setupMainBlock */
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    lsr_w(D(0), 3);
    and_b(D(0), 0x0E);
    M68K.a[2] = S1_CStom_Var2 + sext_w(M68K.d[0]);
    wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    wr8_flags(a0 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    cstom_main_block(a0);
}

void obj_ChainStomp(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_CStom_Index, obRoutine);
    if (t == S1_CStom_Main) { cstom_main(a0); return; }
    if (t == S1_CStom_MainBlock) { cstom_main_block(a0); return; }
    if (t != S1_CStom_Chain && t != S1_CStom_Spikes && t != S1_CStom_Ceiling) { jump_routine(t); return; }
    if (t == S1_CStom_Chain) {
        wr8_flags(a0 + obHeight, 256 / 2);
        bset_m8(a0 + obRender, 4);
        uint32_t a1 = m68k_rd32(a0 + cstom_parent);
        M68K.a[1] = a1;
        move_b(D(0), m68k_rd8(a1 + cstom_current));
        lsr_b(D(0), 5);
        addi_b(D(0), 3);
        wr8_flags(a0 + obFrame, M68K.d[0]);
    }
    if (t != S1_CStom_Ceiling) {                        /* CStom_Spikes */
        uint32_t a1 = m68k_rd32(a0 + cstom_parent);
        M68K.a[1] = a1;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a1 + cstom_current));
        add_w(D(0), m68k_rd16(a0 + cstom_origY));
        wr16_flags(a0 + obY, M68K.d[0]);
    }
    cstom_chkdel(a0);                                   /* CStom_Ceiling: FixBugs = 0 */
}

/* ---- Large grassy platforms ($2F) and burning grass ($35): solid by a height map; some
 * move up and down (oscillators), the burnable ones sink when stood on and catch fire,
 * a row of flames spreading along the top ---------------------------------------------- */
enum { lgrass_origX = 0x2A, lgrass_origY = 0x2C, lgrass_coldata = 0x30, lgrass_nudge = 0x34,
       lgrass_burning = 0x35, lgrass_flames = 0x36,
       gfire_origX = 0x2A, gfire_origY = 0x2C, gfire_coldata = 0x30, gfire_platform = 0x38,
       gfire_nudge = 0x3C };

void abi_SlopeObject_AssumeStoodOn(void);
void abi_SolidObject_Heightmap(void);
void abi_DeleteChild(void);

/* LGrass_AddChildToList: the flame at a1 into the platform a2's list (slot numbers). */
static void lgrass_add_child(void)
{
    M68K.a[2] += lgrass_flames;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[2]));
    addi_m8(M68K.a[2], 1);
    M68K.a[2] = M68K.a[2] + 1 + sext_w(M68K.d[0]);
    move_w(D(0), M68K.a[1]);
    sub_w(D(0), 0xD000);                                /* v_objspace */
    lsr_w(D(0), 6);
    and_w(D(0), 0x7F);
    wr8_flags(M68K.a[2], M68K.d[0]);
}

static void lgrass_burnable(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + lgrass_nudge));
    if (tst8(a0 + obSolid)) {                           /* .depress */
        addi_b(D(0), 4);
        cmp_b(M68K.d[0], 0x40);
        if (!flag(M68K_SR_C)) move_b(D(0), 0x40);
    } else {
        sub_b(D(0), 2);
        if (flag(M68K_SR_C)) moveq(D(0), 0);
    }
    wr8_flags(a0 + lgrass_nudge, M68K.d[0]);            /* .updateY */
    abi_CalcSine();
    lsr_w(D(0), 4);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), m68k_rd16(a0 + lgrass_origY));
    wr16_flags(a0 + obY, M68K.d[0]);
    ccr_cmp(m68k_rd8(a0 + lgrass_nudge), 0x40 / 2, 8);
    if (flag(M68K_SR_Z) && !tst8(a0 + lgrass_burning)) {   /* halfway down: it catches fire */
        wr8_flags(a0 + lgrass_burning, 1);
        abi_FindNextFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x35);                 /* id_GrassFire */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + gfire_origY, m68k_rd16(a0 + lgrass_origY));
            add_m16(a1 + gfire_origY, 8);
            sub_m16(a1 + gfire_origY, 3);
            sub_m16(a1 + obX, 128 / 2);
            wr32_flags(a1 + gfire_coldata, m68k_rd32(a0 + lgrass_coldata));
            wr32_flags(a1 + gfire_platform, a0);
            M68K.a[2] = a0;
            lgrass_add_child();
        }
    }
    moveq(D(2), 0);                                     /* .updateflamesForNudge */
    M68K.a[2] = a0 + lgrass_flames;
    move_b(D(2), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    sub_b(D(2), 1);
    if (flag(M68K_SR_C)) return;
    do {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        lsl_w(D(0), 6);
        add_w(D(0), 0xD000);
        M68K.a[1] = sext_w(M68K.d[0]);
        wr16_flags(M68K.a[1] + gfire_nudge, M68K.d[1]);
    } while (dbf(2));
}

static void lgrass_types(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_LGrass_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_LGrass_TypeIndex + sext_w(M68K.d[1]);   /* jmp LGrass_TypeIndex(pc,d1.w) */
    static const struct { uint32_t t; uint8_t osc; uint16_t range; } ud[] = {
        { S1_LGrass_UpDown_Narrowest, 2, 0x10 * 2 }, { S1_LGrass_UpDown_Narrow, 6, 0x18 * 2 },
        { S1_LGrass_UpDown_Wide, 0x0A, 0x20 * 2 }, { S1_LGrass_UpDown_Widest, 0x0E, 0x30 * 2 } };
    if (t == S1_LGrass_Stationary) return;
    if (t == S1_LGrass_Burnable) { lgrass_burnable(a0); return; }
    for (unsigned i = 0; i < 4; i++) {
        if (t != ud[i].t) continue;
        move_b(D(0), m68k_rd8(S1_v_oscillate + ud[i].osc));
        move_w(D(1), ud[i].range);
        if (btst(m68k_rd8(a0 + obSubtype), 3)) {        /* LGrass_MoveVertical */
            neg_w(D(0));
            add_w(D(0), M68K.d[1]);
        }
        move_w(D(1), m68k_rd16(a0 + lgrass_origY));     /* .updateYPosition */
        sub_w(D(1), M68K.d[0]);
        wr16_flags(a0 + obY, M68K.d[1]);
        return;
    }
    jump_routine(t);
}

static void lgrass_chkdel(uint32_t a0)
{
    if (tst8(a0 + lgrass_burning) && !(tst8(a0 + obRender) & 0x80)) {   /* LGrass_DelFlames */
        moveq(D(2), 0);
        M68K.a[2] = a0 + lgrass_flames;
        move_b(D(2), m68k_rd8(M68K.a[2]));
        clr8(M68K.a[2]); M68K.a[2] += 1;
        sub_b(D(2), 1);
        if (!flag(M68K_SR_C)) {
        do {
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(M68K.a[2]));
            clr8(M68K.a[2]); M68K.a[2] += 1;
            lsl_w(D(0), 6);
            add_w(D(0), 0xD000);
            M68K.a[1] = sext_w(M68K.d[0]);
            abi_DeleteChild();
        } while (dbf(2));
        wr8_flags(a0 + lgrass_burning, 0);
        wr8_flags(a0 + lgrass_nudge, 0);
        }
        if (!s1_fixbugs) return;                        /* FixBugs = 0: no range check now (MOD(fixbugs)) */
    }
    if (s1_out_of_range_pos(a0 + lgrass_origX)) abi_DeleteObject();   /* LGrass_ChkGone */
    else if (s1_fixbugs) abi_DisplaySprite();           /* MOD(fixbugs): bra.w DisplaySprite */
}

void obj_LargeGrass(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LGrass_Index, obRoutine);
    if (t == S1_LGrass_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_LGrass);
        wr16_flags(a0 + obGfx, 0xC000);                 /* ArtTile_Level | Tile_Pal3 | Tile_Prio */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 5);
        wr16_flags(a0 + lgrass_origY, m68k_rd16(a0 + obY));
        wr16_flags(a0 + lgrass_origX, m68k_rd16(a0 + obX));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        lsr_w(D(0), 2);
        and_w(D(0), 0x1C);
        M68K.a[1] = S1_LGrass_Data + sext_w(M68K.d[0]);
        move_w(D(0), m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
        M68K.a[2] = S1_LGrass_Data + sext_w(M68K.d[0]);
        wr32_flags(a0 + lgrass_coldata, M68K.a[2]);
        wr8_flags(a0 + obFrame, m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
        wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[1]));
        uint8_t sub = (uint8_t)(m68k_rd8(a0 + obSubtype) & 0x0F);
        wr8_flags(a0 + obSubtype, sub);
        wr8_flags(a0 + obHeight, 128 / 2);
        bset_m8(a0 + obRender, 4);                      /* sprite_customheight_bit */
    } else if (t != S1_LGrass_Action) { jump_routine(t); return; }
    lgrass_types(a0);                                   /* LGrass_Action */
    if (tst8(a0 + obSolid)) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);
        abi_ExitPlatform();
        if (btst(m68k_rd8(M68K.a[1] + obStatus), 3)) { /* LGrass_Slope */
            moveq(D(1), 0);
            move_b(D(1), m68k_rd8(a0 + obActWid));
            add_w(D(1), 11);
            M68K.a[2] = m68k_rd32(a0 + lgrass_coldata);
            move_w(D(2), m68k_rd16(a0 + obX));
            abi_SlopeObject_AssumeStoodOn();
        } else clr8(a0 + obSolid);
    } else {                                            /* LGrass_Solid */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);
        move_w(D(2), 64 / 2);
        ccr_cmp(m68k_rd8(a0 + obFrame), 2, 8);
        if (flag(M68K_SR_Z)) move_w(D(2), 96 / 2);
        M68K.a[2] = m68k_rd32(a0 + lgrass_coldata);     /* .solidSlope */
        abi_SolidObject_Heightmap();
    }
    if (!s1_fixbugs)                                    /* MOD(fixbugs) */
    abi_DisplaySprite();                                /* LGrass_Display: FixBugs = 0 */
    lgrass_chkdel(a0);
}

static void gfire_animate(void)
{
    M68K.a[1] = S1_Ani_GFire;
    abi_AnimateSprite();
    abi_DisplaySprite();
}

static void gfire_move(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + gfire_origY));
    add_w(D(0), m68k_rd16(a0 + gfire_nudge));
    wr16_flags(a0 + obY, M68K.d[0]);
    gfire_animate();
}

static void gfire_spread(uint32_t a0)                  /* the first flame runs along the top */
{
    M68K.a[1] = m68k_rd32(a0 + gfire_coldata);
    move_w(D(1), m68k_rd16(a0 + obX));
    sub_w(D(1), m68k_rd16(a0 + gfire_origX));
    add_w(D(1), 12);
    move_w(D(0), M68K.d[1]);
    lsr_w(D(0), 1);
    move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[0])));
    neg_w(D(0));
    add_w(D(0), m68k_rd16(a0 + gfire_origY));
    move_w(D(2), M68K.d[0]);
    add_w(D(0), m68k_rd16(a0 + gfire_nudge));
    wr16_flags(a0 + obY, M68K.d[0]);
    cmp_w(M68K.d[1], 132);
    if (flag(M68K_SR_C)) {
        uint32_t x = m68k_rd32(a0 + obX);               /* addi.l #$10000,obX(a0) */
        ccr_add(0x10000, x, 32);
        m68k_wr32(a0 + obX, x + 0x10000);
        cmp_w(M68K.d[1], 128);
        if (flag(M68K_SR_C)) {
            M68K.d[0] = m68k_rd32(a0 + obX);            /* every 16 px: a new flame */
            add_l(D(0), 0x80000);
            M68K.d[0] &= 0xFFFFF; ccr_logic(M68K.d[0], 32);
            if (flag(M68K_SR_Z)) {
                abi_FindNextFreeObj();
                if (flag(M68K_SR_Z)) {
                    uint32_t a1 = M68K.a[1];
                    wr8_flags(a1 + obID, 0x35);         /* id_GrassFire */
                    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                    wr16_flags(a1 + gfire_origY, M68K.d[2]);
                    wr16_flags(a1 + gfire_nudge, m68k_rd16(a0 + gfire_nudge));
                    wr8_flags(a1 + obSubtype, 1);
                    M68K.a[2] = m68k_rd32(a0 + gfire_platform);
                    lgrass_add_child();
                }
            }
        }
    }
    gfire_animate();                                    /* .animate */
}

void obj_GrassFire(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_GFire_Index, obRoutine);
    if (t == S1_GFire_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Fire);
        wr16_flags(a0 + obGfx, 0x0345);                 /* ArtTile_MZ_Fireball */
        wr16_flags(a0 + gfire_origX, m68k_rd16(a0 + obX));
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obColType, 0x8B);                /* col_16x16 | col_hurt */
        wr8_flags(a0 + obActWid, 16 / 2);
        move_w(D(0), 0xC8);                             /* sfx_Burning */
        abi_QueueSound2();
        if (!tst8(a0 + obSubtype)) { gfire_spread(a0); return; }
        addi_m8(a0 + obRoutine, 2);
        gfire_move(a0);
    } else if (t == S1_GFire_Spread) gfire_spread(a0);
    else if (t == S1_GFire_Move) gfire_move(a0);
    else jump_routine(t);
}

/* ---- Pushable blocks ($33; MZ, LZ): pushed by Sonic, falling off ledges, floating on
 * lava (raising geysers in MZ 2 and 3), sinking; MZ 1's block rides the stomper ------- */
enum { pblock_lavaspeed = 0x30, pblock_onlava = 0x32, pblock_origX = 0x34, pblock_origY = 0x36,
       obSubpixelY = 0x0E, obInertia = 0x14 };

void abi_Solid_ChkCollision(void);
void abi_ChkPartiallyVisible(void);

/* Landed on the floor: lava (blocks $16A and up) makes it float, at a third of its speed. */
static void pushb_landed(uint32_t a0)
{
    move_w(D(0), m68k_rd16(M68K.a[1]));
    and_w(D(0), 0x3FF);
    cmp_w(M68K.d[0], 0x16A);
    if (flag(M68K_SR_C)) return;
    move_w(D(0), m68k_rd16(a0 + pblock_lavaspeed));
    asr_w(D(0), 3);
    wr16_flags(a0 + obVelX, M68K.d[0]);
    wr8_flags(a0 + pblock_onlava, 1);
    clr16(a0 + obSubpixelY);
}

static void pushb_solid_action(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + ob2ndRout));
    if (flag(M68K_SR_Z)) {                              /* PushB_SolidAction_NotOnPlatform */
        abi_Solid_ChkCollision();
        tst_w(M68K.d[4]);
        if (!lo_w(M68K.d[4]) || (lo_w(M68K.d[4]) & 0x8000)) return;
        if (tst8(a0 + pblock_onlava)) return;
        tst_w(M68K.d[0]);                               /* .allowPushing */
        if (!lo_w(M68K.d[0])) return;
        uint32_t a1 = M68K.a[1];
        bool right = !(lo_w(M68K.d[0]) & 0x8000);
        if (btst(m68k_rd8(a1 + obStatus), 0) == right) return;   /* facing away from it */
        uint16_t d0 = lo_w(M68K.d[0]);                  /* move.w d0,-(sp) */
        moveq(D(3), 0);
        move_b(D(3), m68k_rd8(a0 + obActWid));
        if (right) abi_ObjHitWallRight();
        else { not_w(D(3)); abi_ObjHitWallLeft(); }
        move_w(D(0), d0);                               /* move.w (sp)+,d0 */
        tst_w(M68K.d[1]);
        if (lo_w(M68K.d[1]) & 0x8000) return;           /* a wall behind it */
        uint32_t x = m68k_rd32(a0 + obX);
        if (right) { ccr_add(0x10000, x, 32); m68k_wr32(a0 + obX, x + 0x10000); moveq(D(0), 1); move_w(D(1), 0x40); }
        else { ccr_sub(x, 0x10000, 32); m68k_wr32(a0 + obX, x - 0x10000); moveq(D(0), -1); move_w(D(1), 0xFFC0); }
        a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);  /* .pushBlock */
        add_m16(a1 + obX, lo_w(M68K.d[0]));
        wr16_flags(a1 + obInertia, M68K.d[1]);
        wr16_flags(a1 + obVelX, 0);
        d0 = lo_w(M68K.d[0]);
        move_w(D(0), 0xA7);                             /* sfx_Push */
        abi_QueueSound2();
        move_w(D(0), d0);
        if (tst8(a0 + obSubtype) & 0x80) return;        /* MZ 1's riding block: no drop */
        d0 = lo_w(M68K.d[0]);
        abi_ObjFloorDist();
        move_w(D(0), d0);
        cmp_w(M68K.d[1], 4);
        if (flag(M68K_SR_Z) || flag(M68K_SR_N) != flag(M68K_SR_V)) {   /* ble: on the floor */
            add_m16(a0 + obY, lo_w(M68K.d[1]));         /* .alignToFloor */
            return;
        }
        wr16_flags(a0 + obVelX, 0x400);                 /* off a ledge */
        tst_w(M68K.d[0]);
        if (lo_w(M68K.d[0]) & 0x8000) neg_m16(a0 + obVelX);
        wr8_flags(a0 + ob2ndRout, 6);                   /* .setToDrop */
        return;
    }
    sub_b(D(0), 2);
    if (flag(M68K_SR_Z)) {                              /* .sonicOnBlock */
        abi_ExitPlatform();
        if (btst(m68k_rd8(M68K.a[1] + obStatus), 3)) {
            move_w(D(2), M68K.d[4]);                    /* .moveSonicWithBlock */
            abi_MvSonicOnPtfm();
        } else clr8(a0 + ob2ndRout);
        return;
    }
    sub_b(D(0), 2);                                     /* .chkFalling */
    if (flag(M68K_SR_Z)) {                              /* .falling */
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 0x18);
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!(lo_w(M68K.d[1]) & 0x8000)) return;
        add_m16(a0 + obY, lo_w(M68K.d[1]));
        clr16(a0 + obVelY);
        clr8(a0 + ob2ndRout);
        pushb_landed(a0);
        return;
    }
    abi_SpeedToPos();                                   /* .snapToLedge */
    move_w(D(0), m68k_rd16(a0 + obX));
    and_w(D(0), 0x0C);
    if (!flag(M68K_SR_Z)) return;
    uint16_t x = (uint16_t)(m68k_rd16(a0 + obX) & 0xFFF0);
    wr16_flags(a0 + obX, x);
    wr16_flags(a0 + pblock_lavaspeed, m68k_rd16(a0 + obVelX));
    clr16(a0 + obVelX);
    subi_m8(a0 + ob2ndRout, 2);
}

static void pushb_chk_visible(uint32_t a0)
{
    abi_ChkPartiallyVisible();
    if (flag(M68K_SR_Z)) return;
    wr8_flags(a0 + obRoutine, 2);
    clr8(a0 + pblock_onlava);
    clr16(a0 + obVelX);
    clr16(a0 + obVelY);
}

static void pushb_chk_origin(uint32_t a0)              /* PushB_ChkWithinOrigin */
{
    if (s1_out_of_range_pos(a0 + pblock_origX)) {       /* .deleteAndAllowRespawn */
        M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + 0x23));
        if (!flag(M68K_SR_Z)) bclr_m8(M68K.a[2] + 2 + sext_w(M68K.d[0]), 0);
        abi_DeleteObject();
        return;
    }
    wr16_flags(a0 + obX, m68k_rd16(a0 + pblock_origX)); /* back where it started, hidden */
    wr16_flags(a0 + obY, m68k_rd16(a0 + pblock_origY));
    wr8_flags(a0 + obRoutine, 4);
    pushb_chk_visible(a0);
}

static void pushb_display(uint32_t a0)
{
    if (s1_out_of_range(a0)) pushb_chk_origin(a0);
    else abi_DisplaySprite();
}

static void pushb_geysers(uint32_t a0)                 /* PushB_SpawnLavaGeysers */
{
    static const uint16_t mz2[] = { 0xDD0, 0xCC0, 0xBA0 }, mz3[] = { 0x560, 0x5C0 };
    const uint16_t *xs;
    unsigned n;
    ccr_cmp(m68k_rd16(S1_v_zone), 0x201, 16);          /* id_MZ_act2 */
    if (flag(M68K_SR_Z)) { move_w(D(2), 0xFFE0); xs = mz2; n = 3; }
    else {
        ccr_cmp(m68k_rd16(S1_v_zone), 0x202, 16);      /* .geysersMZ3 */
        if (!flag(M68K_SR_Z)) return;
        move_w(D(2), 32); xs = mz3; n = 2;
    }
    bool hit = false;
    for (unsigned i = 0; i < n && !hit; i++) {
        ccr_cmp(m68k_rd16(a0 + obX), xs[i], 16);
        hit = flag(M68K_SR_Z);
    }
    if (!hit) return;
    abi_FindFreeObj();                                  /* .spawnGeyser */
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = M68K.a[1];
    wr8_flags(a1 + obID, 0x4C);                         /* id_GeyserMaker */
    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
    add_m16(a1 + obX, lo_w(M68K.d[2]));
    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
    add_m16(a1 + obY, 16);
    wr32_flags(a1 + gmake_parent, a0);
}

static void pushb_lava_platform(uint32_t a0, uint16_t x)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    add_w(D(1), 11);
    move_w(D(2), 32 / 2);
    move_w(D(3), 34 / 2);
    move_w(D(4), x);                                    /* move.w (sp)+,d4 */
    pushb_solid_action(a0);
    pushb_geysers(a0);
    pushb_display(a0);
}

static void pushb_on_lava(uint32_t a0)
{
    uint16_t x = m68k_rd16(a0 + obX);                   /* move.w obX(a0),-(sp) */
    ccr_cmp(m68k_rd8(a0 + ob2ndRout), 4, 8);
    if (flag(M68K_SR_C)) abi_SpeedToPos();
    if (btst(m68k_rd8(a0 + obStatus), 1)) {             /* .checkGeyser: thrown up */
        add_m16(a0 + obVelY, 0x18);
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (lo_w(M68K.d[1]) & 0x8000) {
            add_m16(a0 + obY, lo_w(M68K.d[1]));
            clr16(a0 + obVelY);
            bclr_m8(a0 + obStatus, 1);
            pushb_landed(a0);
        }
        pushb_lava_platform(a0, x);
        return;
    }
    uint16_t vx = m68k_rd16(a0 + obVelX);               /* PushB_OnLava_CheckWall */
    tst_w(vx);
    if (vx) {
        moveq(D(3), 0);
        move_b(D(3), m68k_rd8(a0 + obActWid));
        if (vx & 0x8000) { not_w(D(3)); abi_ObjHitWallLeft(); }
        else abi_ObjHitWallRight();
        tst_w(M68K.d[1]);
        if (lo_w(M68K.d[1]) & 0x8000) clr16(a0 + obVelX);   /* .hitWallOnLava */
        pushb_lava_platform(a0, x);
        return;
    }
    uint32_t y = m68k_rd32(a0 + obY);                   /* .sinkingInLava: addi.l #$2001,obY(a0) */
    ccr_add(0x2001, y, 32);
    m68k_wr32(a0 + obY, y + 0x2001);
    ccr_cmp(m68k_rd8(a0 + obSubpixelY + 1), 160, 8);
    if (flag(M68K_SR_C)) { pushb_lava_platform(a0, x); return; }
    move_w(D(4), x);                                    /* PushB_Sunken */
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    bclr_m8(a1 + obStatus, 3);
    bclr_m8(a0 + obStatus, 3);
    pushb_chk_origin(a0);
}

static void pushb_action(uint32_t a0)
{
    if (tst8(a0 + pblock_onlava)) { pushb_on_lava(a0); return; }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    add_w(D(1), 11);
    move_w(D(2), 32 / 2);
    move_w(D(3), 34 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    pushb_solid_action(a0);
    ccr_cmp(m68k_rd16(S1_v_zone), 0x200, 16);          /* id_MZ_act1 */
    if (flag(M68K_SR_Z)) {
        bclr_m8(a0 + obSubtype, 7);
        move_w(D(0), m68k_rd16(a0 + obX));
        cmp_w(M68K.d[0], 0xA20);
        if (!flag(M68K_SR_C)) {
            cmp_w(M68K.d[0], 0xAA1);
            if (flag(M68K_SR_C)) {                      /* on the stomper: it rides it */
                move_w(D(0), m68k_rd16(S1_v_obj31ypos));
                sub_w(D(0), 0x1C);
                wr16_flags(a0 + obY, M68K.d[0]);
                bset_m8(S1_v_obj31ypos, 7);
                bset_m8(a0 + obSubtype, 7);
            }
        }
    }
    pushb_display(a0);
}

void obj_PushBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_PushB_Index, obRoutine);
    if (t == S1_PushB_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 30 / 2);
        wr8_flags(a0 + obWidth, 30 / 2);
        wr32_flags(a0 + obMap, S1_Map_Push);
        wr16_flags(a0 + obGfx, 0x42B8);                 /* ArtTile_MZ_Block | Tile_Pal3 */
        ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);             /* id_LZ */
        if (flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x43DE);   /* ArtTile_LZ_Push_Block | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);                    /* .notLZ */
        wr8_flags(a0 + obPriority, 3);
        wr16_flags(a0 + pblock_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + pblock_origY, m68k_rd16(a0 + obY));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        add_w(D(0), M68K.d[0]);
        and_w(D(0), 0x0E);
        M68K.a[2] = S1_PushB_Var + sext_w(M68K.d[0]);
        wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        if (tst8(a0 + obSubtype)) wr16_flags(a0 + obGfx, 0xC2B8);   /* the 4x1 block: priority */
        M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);     /* .chkgone */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + 0x23));
        if (!flag(M68K_SR_Z)) {
            uint32_t e = M68K.a[2] + 2 + sext_w(M68K.d[0]);
            bclr_m8(e, 7);
            if (bset_m8(e, 0)) { abi_DeleteObject(); return; }   /* already loaded */
        }
        pushb_action(a0);
    } else if (t == S1_PushB_Action) pushb_action(a0);
    else if (t == S1_PushB_ChkVisible) pushb_chk_visible(a0);
    else jump_routine(t);
}

/* ---- Caterkiller ($78; MZ, SYZ, SBZ): a head and three body segments that crawl along
 * the floor (the head records the floor's height steps for the segments behind it);
 * hit anywhere but the head, it breaks apart (REV01) --------------------------------- */
enum { cat_waittime = 0x2A, cat_mode = 0x2B, cat_floormap = 0x2C, cat_parent = 0x3C,
       cat_segmentpos = 0x3C, obSubpixelX = 0x0A, obAngle = 0x26 };

static void cat_despawn(uint32_t a0)                   /* Cat_Despawn */
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + 0x23));
    if (!flag(M68K_SR_Z)) bclr_m8(M68K.a[2] + 2 + sext_w(M68K.d[0]), 7);
    wr8_flags(a0 + obRoutine, 0x0A);                    /* .delete */
}

static void cat_segpos_next(uint32_t a0)               /* addq.b #1,cat_segmentpos; andi.b #$F */
{
    addi_m8(a0 + cat_segmentpos, 1);
    uint8_t v = (uint8_t)(m68k_rd8(a0 + cat_segmentpos) & 0x0F);
    m68k_wr8(a0 + cat_segmentpos, v); ccr_logic(v, 8);
}

/* .faceLeft (REV01): a sub-pixel position flips the facing one pixel early. */
static void cat_turn(uint32_t a0, bool body)
{
    neg_m16(a0 + obSubpixelX);
    if (!flag(M68K_SR_Z) && btst(m68k_rd8(a0 + obStatus), 0)) {
        bool step = true;
        if (body) { ccr_cmp(m68k_rd16(a0 + obVelX), 0xFF40, 16); step = flag(M68K_SR_Z); }
        if (step) {
            sub_m16(a0 + obX, 1);
            addi_m8(a0 + cat_segmentpos, 1);
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + cat_segmentpos));
            clr8(a0 + cat_floormap + sext_w(M68K.d[0]));
        }
    }
    bchg_m8(a0 + obStatus, 0);                          /* .faceLeft */
    wr8_flags(a0 + obRender, m68k_rd8(a0 + obStatus));
    cat_segpos_next(a0);
}

/* move.l obX(a0),d2; move.l d2,d3; velX (flipped) << 8 added to X; swap d3: d3.w = the old X. */
static void cat_move_x(uint32_t a0)
{
    M68K.d[2] = m68k_rd32(a0 + obX); ccr_logic(M68K.d[2], 32);
    M68K.d[3] = M68K.d[2]; ccr_logic(M68K.d[3], 32);
    move_w(D(0), m68k_rd16(a0 + obVelX));
    if (btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
    ext_l(D(0));                                        /* .noFlip */
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    wr32_flags(a0 + obX, M68K.d[2]);
    swap_l(D(3));
}

static void cat_floor(uint32_t a0)                     /* Cat_Floor (REV01) */
{
    subi_m8(a0 + cat_waittime, 1);
    if (flag(M68K_SR_N)) {                              /* .undulateNext */
        subi_m8(a0 + ob2ndRout, 2);
        wr8_flags(a0 + cat_waittime, 8 - 1);
        clr16(a0 + obVelX);
        clr16(a0 + obInertia);
        return;
    }
    uint16_t vx = m68k_rd16(a0 + obVelX);
    tst_w(vx);
    if (!vx) return;
    cat_move_x(a0);
    cmp_w(M68K.d[3], m68k_rd16(a0 + obX));
    if (flag(M68K_SR_Z)) return;
    abi_ObjFloorDist();
    cmp_w(M68K.d[1], 0xFFF8);
    bool ledge = flag(M68K_SR_N) != flag(M68K_SR_V);    /* blt: more than 8 px up */
    if (!ledge) {
        cmp_w(M68K.d[1], 0x0C);
        ledge = flag(M68K_SR_N) == flag(M68K_SR_V);     /* bge: 12 px or more down */
    }
    if (ledge) {                                        /* .ledgeHit: turn around */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + cat_segmentpos));
        wr8_flags(a0 + cat_floormap + sext_w(M68K.d[0]), 0x80);
        cat_turn(a0, false);
        return;
    }
    add_m16(a0 + obY, lo_w(M68K.d[1]));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + cat_segmentpos));
    cat_segpos_next(a0);
    wr8_flags(a0 + cat_floormap + sext_w(M68K.d[0]), M68K.d[1]);
}

static void cat_fragment(uint32_t a0)                  /* Cat_Fragment */
{
    abi_ObjectFall();
    uint16_t vy = m68k_rd16(a0 + obVelY);
    tst_w(vy);
    if (!(vy & 0x8000)) {
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (lo_w(M68K.d[1]) & 0x8000) {                 /* bounce */
            add_m16(a0 + obY, lo_w(M68K.d[1]));
            wr16_flags(a0 + obVelY, 0xFC00);
        }
    }
    if (tst8(a0 + obRender) & 0x80) abi_DisplaySprite();   /* .displayOrDelete */
    else cat_despawn(a0);
}

static void cat_fragmentate(uint32_t a0)               /* Cat_FragmentateBody */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRoutine));
    move_w(D(0), m68k_rd16(S1_Cat_FragSpeed - 2 + sext_w(M68K.d[0])));
    if (btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
    wr16_flags(a0 + obVelX, M68K.d[0]);                 /* .setX */
    wr16_flags(a0 + obVelY, 0xFC00);
    wr8_flags(a0 + obRoutine, 0x0C);
    uint8_t f = (uint8_t)(m68k_rd8(a0 + obFrame) & 0xF8);
    m68k_wr8(a0 + obFrame, f); ccr_logic(f, 8);
    cat_fragment(a0);
}

static void cat_head(uint32_t a0)
{
    if (tst8(a0 + obStatus) & 0x80) { cat_fragmentate(a0); return; }
    uint32_t t = s1_routine_target(S1_Cat_HeadIndex, ob2ndRout);   /* jsr */
    if (t == S1_Cat_Undulate) {
        subi_m8(a0 + cat_waittime, 1);
        if (flag(M68K_SR_N)) {                          /* .move */
            addi_m8(a0 + ob2ndRout, 2);
            wr8_flags(a0 + cat_waittime, 17 - 1);
            wr16_flags(a0 + obVelX, 0xFF40);
            wr16_flags(a0 + obInertia, 0x40);
            if (!bchg_m8(a0 + cat_mode, 4)) {           /* every other wave: stretch in place */
                clr16(a0 + obVelX);
                neg_m16(a0 + obInertia);
            }
            bset_m8(a0 + cat_mode, 7);                  /* .updateHeadSprite */
            cat_floor(a0);
        }
    } else if (t == S1_Cat_Floor) cat_floor(a0);
    else call_routine(t);
    move_b(D(1), m68k_rd8(a0 + cat_mode));
    if (flag(M68K_SR_N)) {                              /* the head's frame follows the wave */
        M68K.a[1] = S1_Ani_Cat;
        move_b(D(0), m68k_rd8(a0 + obAngle));
        and_w(D(0), 0x7F);
        addi_m8(a0 + obAngle, 4);
        move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[0])));
        if (flag(M68K_SR_N)) bclr_m8(a0 + cat_mode, 7);
        else {
            and_b(D(1), 0x10);                          /* .animate */
            add_b(D(0), M68K.d[1]);
            wr8_flags(a0 + obFrame, M68K.d[0]);
        }
    }
    if (s1_out_of_range(a0)) cat_despawn(a0);           /* .display */
    else abi_DisplaySprite();
}

static void cat_body1(uint32_t a0)                     /* Cat_BodySeg1 */
{
    uint32_t a1 = m68k_rd32(a0 + cat_parent);           /* its top byte: the segment's position */
    M68K.a[1] = a1;
    if (tst8(a0 + obStatus) & 0x80) {                   /* Cat_FragmentateBody_NotifyHead */
        bset_m8(a1 + obStatus, 7);
        cat_fragmentate(a0);
        return;
    }
    wr8_flags(a0 + cat_mode, m68k_rd8(a1 + cat_mode));
    wr8_flags(a0 + ob2ndRout, m68k_rd8(a1 + ob2ndRout));
    if (!flag(M68K_SR_Z)) {
        wr16_flags(a0 + obInertia, m68k_rd16(a1 + obInertia));
        move_w(D(0), m68k_rd16(a1 + obVelX));
        add_w(D(0), m68k_rd16(a0 + obInertia));         /* REV01 */
        wr16_flags(a0 + obVelX, M68K.d[0]);
        cat_move_x(a0);
        cmp_w(M68K.d[3], m68k_rd16(a0 + obX));
        if (!flag(M68K_SR_Z)) {
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + cat_segmentpos));
            move_b(D(1), m68k_rd8(a1 + cat_floormap + sext_w(M68K.d[0])));
            cmp_b(M68K.d[1], 0x80);
            if (flag(M68K_SR_Z)) {                      /* where the head turned */
                wr8_flags(a0 + cat_floormap + sext_w(M68K.d[0]), M68K.d[1]);
                cat_turn(a0, true);
            } else {                                    /* .alignToFloor */
                ext_w(D(1));
                add_m16(a0 + obY, lo_w(M68K.d[1]));
                cat_segpos_next(a0);
                wr8_flags(a0 + cat_floormap + sext_w(M68K.d[0]), M68K.d[1]);
            }
        }
    }
    ccr_cmp(m68k_rd8(a1 + obRoutine), 0x0C, 8);         /* .chkBroken */
    if (flag(M68K_SR_Z)) {
        bset_m8(a1 + obStatus, 7);
        cat_fragmentate(a0);
        return;
    }
    ccr_cmp(m68k_rd8(a1 + obID), 0x27, 8);              /* id_ExplosionItem: the head destroyed */
    bool del = flag(M68K_SR_Z);
    if (!del) {
        ccr_cmp(m68k_rd8(a1 + obRoutine), 0x0A, 8);
        del = flag(M68K_SR_Z);
        if (del && s1_fixbugs) m68k_wr8(a0 + obColType, 0);   /* MOD(fixbugs): harmless */
    }
    if (del) {
        wr8_flags(a0 + obRoutine, 0x0A);                /* .delete: FixBugs = 0, then displayed */
        if (s1_fixbugs) return;                         /* MOD(fixbugs): not displayed */
    }
    abi_DisplaySprite();
}

void obj_Caterkiller(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Cat_Index, obRoutine);
    if (t == S1_Cat_Main) {
        wr8_flags(a0 + obHeight, 14 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        abi_ObjectFall();
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!(lo_w(M68K.d[1]) & 0x8000)) {             /* Cat_HideForInit: not on the floor yet */
            if (s1_fixbugs && m68k_rd16(a0 + obY) > 0x7FF) abi_DeleteObject();   /* MOD(fixbugs) */
            return;
        }
        add_m16(a0 + obY, lo_w(M68K.d[1]));
        clr16(a0 + obVelY);
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Cat);
        wr16_flags(a0 + obGfx, 0x22B0);                 /* ArtTile_SBZ_Caterkiller | Tile_Pal2 */
        ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);             /* id_SBZ */
        if (!flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x24FF);   /* ArtTile_MZ_SYZ_Caterkiller | Tile_Pal2 */
        uint8_t r = (uint8_t)(m68k_rd8(a0 + obRender) & 3);    /* .continueSetup */
        m68k_wr8(a0 + obRender, r); ccr_logic(r, 8);
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obStatus, m68k_rd8(a0 + obRender));
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr8_flags(a0 + obColType, 0x0B);                /* col_16x16 | col_badnik */
        move_w(D(2), m68k_rd16(a0 + obX));
        moveq(D(5), 12);
        if (btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(5));
        move_b(D(6), 4);                                /* .prepareBodyLoop */
        moveq(D(3), 0);
        moveq(D(4), 4);
        M68K.a[2] = a0;
        moveq(D(1), 3 - 1);
        do {
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) { cat_despawn(a0); return; }   /* REV01 */
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x78);                 /* id_Caterkiller */
            wr8_flags(a1 + obRoutine, M68K.d[6]);
            addi_b(D(6), 2);
            wr32_flags(a1 + obMap, m68k_rd32(a0 + obMap));
            wr16_flags(a1 + obGfx, m68k_rd16(a0 + obGfx));
            wr8_flags(a1 + obPriority, 5);
            wr8_flags(a1 + obActWid, 16 / 2);
            wr8_flags(a1 + obColType, 0xCB);            /* col_16x16 | col_special */
            add_w(D(2), M68K.d[5]);
            wr16_flags(a1 + obX, M68K.d[2]);
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr8_flags(a1 + obStatus, m68k_rd8(a0 + obStatus));
            wr8_flags(a1 + obRender, m68k_rd8(a0 + obStatus));
            wr8_flags(a1 + obFrame, 8);
            wr32_flags(a1 + cat_parent, M68K.a[2]);
            wr8_flags(a1 + cat_segmentpos, M68K.d[4]);
            addi_b(D(4), 4);
            M68K.a[2] = a1;
        } while (dbf(1));
        wr8_flags(a0 + cat_waittime, 8 - 1);
        clr8(a0 + cat_segmentpos);
        cat_head(a0);
    } else if (t == S1_Cat_Head) cat_head(a0);
    else if (t == S1_Cat_BodySeg2) {
        uint32_t a1 = m68k_rd32(a0 + cat_parent);
        M68K.a[1] = a1;
        wr8_flags(a0 + cat_mode, m68k_rd8(a1 + cat_mode));
        if (flag(M68K_SR_N)) {                          /* the middle segment rises with the wave */
            M68K.a[1] = S1_Ani_Cat;
            move_b(D(0), m68k_rd8(a0 + obAngle));
            and_w(D(0), 0x7F);
            addi_m8(a0 + obAngle, 4);
            if (!(tst8(M68K.a[1] + 4 + sext_w(M68K.d[0])) & 0x80)) {}
            else addi_m8(a0 + obAngle, 4);
            move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[0])));   /* .updateFrame */
            addi_b(D(0), 8);
            wr8_flags(a0 + obFrame, M68K.d[0]);
        }
        cat_body1(a0);
    } else if (t == S1_Cat_BodySeg1) cat_body1(a0);
    else if (t == S1_Cat_Delete) abi_DeleteObject();
    else if (t == S1_Cat_Fragment) cat_fragment(a0);
    else jump_routine(t);
}
