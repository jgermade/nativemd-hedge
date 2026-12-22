/*
 * obj_lz.c - Labyrinth's objects (s1disasm: _incObj/2C Badnik - Jaws.asm, 16 LZ Harpoon.asm,
 * 0C LZ Flapping Door.asm, 71 Invisible Solid Barriers.asm, 0B LZ Pole that Breaks.asm,
 * 2D Badnik - Burrobot.asm, 62 LZ Gargoyle.asm, 32 Button.asm, 60 Badnik - Orbinaut.asm,
 * 61 LZ Blocks.asm, 57 SYZ, LZ Spiked Ball and Chain.asm, 52 Moving Blocks.asm,
 * 63 LZ Conveyor.asm, 56 SYZ, SLZ Floating Blocks and LZ Doors.asm; REV01, FixBugs = 0). The button, the Orbinaut, the spiked ball and the moving blocks are also
 * other zones' objects.
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

void abi_SolidObject_NoRenderChk(void);
void abi_ChkObjectVisible(void);
void abi_ChkPartiallyVisible(void);
void abi_ObjHitWallLeft(void);
void abi_ObjHitWallRight(void);
void abi_FindNextFreeObj(void);
void abi_ObjHitCeiling(void);

enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obVelX = 0x10,
    obVelY = 0x12, obHeight = 0x16, obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A,
    obAnim = 0x1C, obPrevAni = 0x1D, obColType = 0x20, obColProp = 0x21, obStatus = 0x22,
    obRoutine = 0x24, ob2ndRout = 0x25, obSubtype = 0x28, obWidth = 0x17, obTimeFrame = 0x1E,
    obDelayAni = 0x1F, obID = 0x00, obSolid = 0x25, obAngle = 0x26, obRespawnNo = 0x23,
};

#define F_WTUNNELDISALLOW 0xFFF7C9u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static void move_l_(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void tst_b_(uint32_t v) { ccr_logic(lo_b(v), 8); }
static void mulu_w(uint32_t *d, uint16_t s) { *d = (uint32_t)lo_w(*d) * s; ccr_logic(*d, 32); }

/* ---- Jaws ($2C): swims left and right, turning every subtype * 64 frames ------------- */
enum { jaws_turndelay_current = 0x30, jaws_turndelay_base = 0x32 };

static void jaws_swim(uint32_t a0)
{
    sub_m16(a0 + jaws_turndelay_current, 1);
    if (flag(M68K_SR_N)) {
        wr16_flags(a0 + jaws_turndelay_current, m68k_rd16(a0 + jaws_turndelay_base));
        neg_m16(a0 + obVelX);
        bchg_m8(a0 + obStatus, 0);
        wr8_flags(a0 + obPrevAni, 1);
    }
    M68K.a[1] = S1_Ani_Jaws;                            /* .animate */
    abi_AnimateSprite();
    abi_SpeedToPos();
    abi_RememberState();
}

void obj_Jaws(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Jaws_Index, obRoutine);
    if (t == S1_Jaws_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Jaws);
        wr16_flags(a0 + obGfx, 0x2486);                 /* ArtTile_Jaws | Tile_Pal2 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obColType, 0x0A);                /* col_32x24 | col_badnik */
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, FIX(48 / 2, 32 / 2));  /* FixBugs = 0 (MOD(fixbugs)) */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        lsl_w(D(0), 6);
        sub_w(D(0), 1);
        wr16_flags(a0 + jaws_turndelay_current, M68K.d[0]);
        wr16_flags(a0 + jaws_turndelay_base, M68K.d[0]);
        wr16_flags(a0 + obVelX, 0xFFC0);                /* -$40 */
        if (btst(m68k_rd8(a0 + obStatus), 0)) neg_m16(a0 + obVelX);
        jaws_swim(a0);
    } else if (t == S1_Jaws_Swim) jaws_swim(a0);
    else jump_routine(t);
}

/* ---- Harpoon ($16): shoots out and back every second; its hurt box follows its frame -- */
enum { harp_time = 0x30 };

void obj_Harpoon(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Harp_Index, obRoutine);
    if (t == S1_Harp_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Harp);
        wr16_flags(a0 + obGfx, 0x03CC);                 /* ArtTile_LZ_Harpoon */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obAnim, m68k_rd8(a0 + obSubtype));
        wr8_flags(a0 + obActWid, 40 / 2);
        wr16_flags(a0 + harp_time, 60);
        t = S1_Harp_Move;
    }
    if (t == S1_Harp_Move) {
        M68K.a[1] = S1_Ani_Harp;
        abi_AnimateSprite();
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obFrame));
        wr8_flags(a0 + obColType, m68k_rd8(S1_Harp_ColTypes + sext_w(M68K.d[0])));
    } else if (t == S1_Harp_Wait) {
        sub_m16(a0 + harp_time, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(a0 + harp_time, 60);
            subi_m8(a0 + obRoutine, 2);
            bchg_m8(a0 + obAnim, 0);                    /* out / in */
        }
    } else { jump_routine(t); return; }
    abi_RememberState();
}

/* ---- Flapping door ($0C): opens and closes every subtype seconds; shut, it is solid to
 * Sonic coming from the left and stops the wind tunnels -------------------------------- */
enum { flap_wait = 0x30, flap_time = 0x32 };

static void flap_animate(uint32_t a0)
{
    M68K.a[1] = S1_Ani_Flap;
    abi_AnimateSprite();
    clr8(F_WTUNNELDISALLOW);
    if (!tst8(a0 + obFrame)) {
        move_w(D(0), m68k_rd16(S1_v_player + obX));
        cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
        if (flag(M68K_SR_C)) {                          /* Sonic to its left */
            wr8_flags(F_WTUNNELDISALLOW, 1);
            move_w(D(1), 16 / 2 + 11);
            move_w(D(2), 64 / 2);
            move_w(D(3), M68K.d[2]);
            add_w(D(3), 1);
            move_w(D(4), m68k_rd16(a0 + obX));
            abi_SolidObject();
        }
    }
    abi_RememberState();                                /* .display */
}

void obj_FlapDoor(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Flap_Index, obRoutine);
    if (t == S1_Flap_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Flap);
        wr16_flags(a0 + obGfx, 0x4328);                 /* ArtTile_LZ_Flapping_Door | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 80 / 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        mulu_w(D(0), 60);
        wr16_flags(a0 + flap_time, M68K.d[0]);
        t = S1_Flap_OpenClose;
    }
    if (t == S1_Flap_OpenClose) {
        sub_m16(a0 + flap_wait, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(a0 + flap_wait, m68k_rd16(a0 + flap_time));
            bchg_m8(a0 + obAnim, 0);
            if (tst8(a0 + obRender) & 0x80) {           /* on screen: its sound */
                move_w(D(0), 0xBB);                     /* sfx_Door */
                abi_QueueSound2();
            }
        }
        flap_animate(a0);
    } else if (t == S1_Flap_Animate) flap_animate(a0);
    else jump_routine(t);
}

/* ---- Invisible barrier ($71): solid when on screen; seen only in debug mode --------- */
static void invis_solid(uint32_t a0)
{
    if (s1_fixbugs) abi_ChkPartiallyVisible(); else     /* MOD(fixbugs) */
    abi_ChkObjectVisible();                             /* FixBugs = 0 */
    if (flag(M68K_SR_Z)) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);                                /* sonic_solid_width */
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + obHeight));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject_NoRenderChk();
    }
    if (s1_out_of_range(a0)) { abi_DeleteObject(); return; }   /* .chkdel */
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (dbg) abi_DisplaySprite();
}

void obj_Invisibarrier(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Invis_Index, obRoutine);
    if (t == S1_Invis_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Invis);
        wr16_flags(a0 + obGfx, 0x8680);                 /* ArtTile_Monitor | Tile_Prio */
        ori_m8(a0 + obRender, 4);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        move_b(D(1), M68K.d[0]);
        and_w(D(0), 0xF0);                              /* width: (high nibble + 1) * 16 */
        add_w(D(0), 0x10);
        lsr_w(D(0), 1);
        wr8_flags(a0 + obActWid, M68K.d[0]);
        and_w(D(1), 0x0F);                              /* height: (low nibble + 1) * 16 */
        add_w(D(1), 1);
        lsl_w(D(1), 3);
        wr8_flags(a0 + obHeight, M68K.d[1]);
        invis_solid(a0);
    } else if (t == S1_Invis_Solid) invis_solid(a0);
    else jump_routine(t);
}

/* ---- Pole ($0B): Sonic hangs from it, climbs, lets go with A / B / C; it breaks after
 * subtype seconds ------------------------------------------------------------------- */
enum { pole_breaktime = 0x30, pole_grabbed = 0x32 };

static void pole_release(uint32_t a0)
{
    clr8(a0 + obColType);
    addi_m8(a0 + obRoutine, 2);
    clr8(S1_f_playerctrl);
    clr8(F_WTUNNELDISALLOW);
    clr8(a0 + pole_grabbed);
}

static void pole_action(uint32_t a0)
{
    if (tst8(a0 + pole_grabbed)) {
        if (tst16(a0 + pole_breaktime)) {
            sub_m16(a0 + pole_breaktime, 1);
            if (flag(M68K_SR_Z)) {                      /* it breaks */
                wr8_flags(a0 + obFrame, 1);
                pole_release(a0);
                return;
            }
        }
        uint32_t a1 = sext_w(S1_v_player & 0xFFFF);     /* .checkMoveUp */
        M68K.a[1] = a1;
        move_w(D(0), m68k_rd16(a0 + obY));
        sub_w(D(0), 24);
        if (btst(m68k_rd8(S1_v_jpadhold1), 0)) {
            sub_m16(a1 + obY, 1);
            cmp_w(M68K.d[0], m68k_rd16(a1 + obY));
            if (!flag(M68K_SR_C)) wr16_flags(a1 + obY, M68K.d[0]);   /* the top */
        }
        add_w(D(0), 12 + 24);                           /* .checkMoveDown */
        if (btst(m68k_rd8(S1_v_jpadhold1), 1)) {
            add_m16(a1 + obY, 1);
            cmp_w(M68K.d[0], m68k_rd16(a1 + obY));
            if (flag(M68K_SR_C)) wr16_flags(a1 + obY, M68K.d[0]);    /* the bottom */
        }
        move_b(D(0), m68k_rd8(0xFFF603u));              /* .checkLetGo: v_jpadpress2 */
        and_w(D(0), 0x70);                              /* btnABC */
        if (!flag(M68K_SR_Z)) pole_release(a0);
        return;
    }
    if (!tst8(a0 + obColProp)) return;                  /* .checkGrab: touched */
    uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
    M68K.a[1] = a1;
    move_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), 20);
    cmp_w(M68K.d[0], m68k_rd16(a1 + obX));
    if (!flag(M68K_SR_C)) return;
    clr8(a0 + obColProp);
    ccr_cmp(m68k_rd8(a1 + obRoutine), 4, 8);
    if (!flag(M68K_SR_C)) return;
    clr16(a1 + obVelX);
    clr16(a1 + obVelY);
    move_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), 20);
    wr16_flags(a1 + obX, M68K.d[0]);
    bclr_m8(a1 + obStatus, 0);
    wr8_flags(a1 + obAnim, 0x11);                       /* id_Hang */
    wr8_flags(S1_f_playerctrl, 1);
    wr8_flags(F_WTUNNELDISALLOW, 1);
    wr8_flags(a0 + pole_grabbed, 1);
}

void obj_Pole(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Pole_Index, obRoutine);
    if (t == S1_Pole_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Pole);
        wr16_flags(a0 + obGfx, 0x43DE);                 /* ArtTile_LZ_Pole | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obColType, 0xE1);                /* col_8x64 | col_special */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        mulu_w(D(0), 60);
        wr16_flags(a0 + pole_breaktime, M68K.d[0]);
        pole_action(a0);
    } else if (t == S1_Pole_Action) pole_action(a0);
    else if (t != S1_Pole_Display) { jump_routine(t); return; }
    abi_RememberState();                                /* Pole_Display */
}

/* ---- Burrobot ($2D): digs, walks to a ledge, jumps; jumps out at Sonic nearby -------- */
enum { burro_timedelay = 0x30, burro_checktype = 0x32 };

static bool burro_face_sonic(uint32_t a0)              /* C: Sonic within d2 (cmp.w d2,d0) */
{
    move_w(D(1), 0x80);
    bset_m8(a0 + obStatus, 0);
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (flag(M68K_SR_C)) {                              /* Sonic to the left */
        neg_w(D(0));
        neg_w(D(1));
        bclr_m8(a0 + obStatus, 0);
    }
    cmp_w(M68K.d[0], M68K.d[2]);                        /* .checkDistance */
    return flag(M68K_SR_C);
}

static void burro_next_action(uint32_t a0)
{
    if (btst(m68k_rd8(S1_v_vblank_byte), 2)) {          /* .turnAround */
        subi_m8(a0 + ob2ndRout, 2);
        wr16_flags(a0 + burro_timedelay, 60 - 1);
        wr16_flags(a0 + obVelX, 0);
        wr8_flags(a0 + obAnim, 0);
        return;
    }
    addi_m8(a0 + ob2ndRout, 2);                         /* .jumpAgain */
    wr16_flags(a0 + obVelY, 0xFC00);                    /* -$400 */
    wr8_flags(a0 + obAnim, 2);
}

static void burro_act(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Burro_ActIndex, ob2ndRout);   /* jsr Burro_ActIndex(pc,d1.w) */
    if (t == S1_Burro_Action_TurnAround) {
        sub_m16(a0 + burro_timedelay, 1);
        if (!flag(M68K_SR_N)) return;
        addi_m8(a0 + ob2ndRout, 2);
        wr16_flags(a0 + burro_timedelay, 255);
        wr16_flags(a0 + obVelX, 0x80);
        wr8_flags(a0 + obAnim, 1);
        if (bchg_m8(a0 + obStatus, 0)) neg_m16(a0 + obVelX);
    } else if (t == S1_Burro_Action_Move) {
        sub_m16(a0 + burro_timedelay, 1);
        if (flag(M68K_SR_N)) { burro_next_action(a0); return; }
        abi_SpeedToPos();
        if (bchg_m8(a0 + burro_checktype, 0)) {         /* .alignToFloor (every other frame) */
            abi_ObjFloorDist();
            add_m16(a0 + obY, lo_w(M68K.d[1]));
            return;
        }
        move_w(D(3), m68k_rd16(a0 + obX));              /* .checkLedgeAhead */
        add_w(D(3), 12);
        if (!btst(m68k_rd8(a0 + obStatus), 0)) sub_w(D(3), 12 * 2);
        abi_ObjFloorDist2();                            /* .doLedgeCheck */
        cmp_w(M68K.d[1], 0x0C);
        if (flag(M68K_SR_N) == flag(M68K_SR_V)) burro_next_action(a0);   /* bge: a ledge */
    } else if (t == S1_Burro_Action_Jump) {
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 0x18);
        if (flag(M68K_SR_N)) return;                    /* still rising */
        wr8_flags(a0 + obAnim, 3);
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) return;
        add_m16(a0 + obY, lo_w(M68K.d[1]));             /* landed */
        wr16_flags(a0 + obVelY, 0);
        wr8_flags(a0 + obAnim, 1);
        wr16_flags(a0 + burro_timedelay, 255);
        subi_m8(a0 + ob2ndRout, 2);
        burro_face_sonic(a0);                           /* d2 as it is */
    } else if (t == S1_Burro_Action_ChkSonic) {
        move_w(D(2), 96);
        if (!burro_face_sonic(a0)) return;
        move_w(D(0), m68k_rd16(S1_v_player + obY));
        sub_w(D(0), m68k_rd16(a0 + obY));
        if (!flag(M68K_SR_C)) return;                   /* Sonic below */
        cmp_w(M68K.d[0], 0xFF80);                       /* -128 */
        if (flag(M68K_SR_C)) return;
        uint16_t dbg = m68k_rd16(S1_v_debuguse);
        tst_w(dbg);
        if (dbg) return;
        subi_m8(a0 + ob2ndRout, 2);                     /* out of the ground at him */
        wr16_flags(a0 + obVelX, M68K.d[1]);
        wr16_flags(a0 + obVelY, 0xFC00);
    } else call_routine(t);
}

void obj_Burrobot(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Burro_Index, obRoutine);
    if (t == S1_Burro_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 38 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        wr32_flags(a0 + obMap, S1_Map_Burro);
        wr16_flags(a0 + obGfx, 0x04A6);                 /* ArtTile_Burrobot */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obColType, 0x05);                /* col_24x36 | col_badnik */
        wr8_flags(a0 + obActWid, 24 / 2);
        addi_m8(a0 + ob2ndRout, 6);                     /* waiting for Sonic */
        wr8_flags(a0 + obAnim, 2);
        t = S1_Burro_Action;
    }
    if (t != S1_Burro_Action) { jump_routine(t); return; }
    burro_act(a0);
    M68K.a[1] = S1_Ani_Burro;
    abi_AnimateSprite();
    abi_RememberState();
}

/* ---- Gargoyle ($62): spits a fireball every subtype's rate while on screen ------------- */
static bool gar_deleted;                               /* MOD(fixbugs): addq.l #4,sp */

static void gar_ani_fire(uint32_t a0)
{
    move_b(D(0), m68k_rd8(0xFFFE05u));                  /* v_framebyte */
    and_b(D(0), 7);
    if (flag(M68K_SR_Z)) bchg_m8(a0 + obFrame, 0);
    abi_SpeedToPos();                                   /* .moveAndCheckWall */
    if (btst(m68k_rd8(a0 + obStatus), 0)) { moveq(D(3), 8); abi_ObjHitWallRight(); }
    else { moveq(D(3), -8); abi_ObjHitWallLeft(); }
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) { abi_DeleteObject(); gar_deleted = s1_fixbugs; }   /* FixBugs = 0: then RememberState */
}

void obj_Gargoyle(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Gar_Index, obRoutine);   /* jsr Gar_Index(pc,d1.w) */
    gar_deleted = false;
    if (t == S1_Gar_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Gar);
        wr16_flags(a0 + obGfx, 0x42E9);                 /* ArtTile_LZ_Gargoyle | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 3);
        wr8_flags(a0 + obActWid, 32 / 2);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0x0F);
        wr8_flags(a0 + obDelayAni, m68k_rd8(S1_Gar_SpitRate + sext_w(M68K.d[0])));
        wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
        wr8_flags(a0 + obSubtype, m68k_rd8(a0 + obSubtype) & 0x0F);
        t = S1_Gar_MakeFire;
    }
    if (t == S1_Gar_MakeFire) {
        subi_m8(a0 + obTimeFrame, 1);
        if (flag(M68K_SR_Z)) {
            wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
            abi_ChkObjectVisible();
            if (flag(M68K_SR_Z)) {
                abi_FindFreeObj();
                if (flag(M68K_SR_Z)) {
                    uint32_t a1 = M68K.a[1];
                    wr8_flags(a1 + 0x00, 0x62);         /* id_Gargoyle: the fireball */
                    addi_m8(a1 + obRoutine, 4);
                    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                    wr8_flags(a1 + obRender, m68k_rd8(a0 + obRender));
                    wr8_flags(a1 + obStatus, m68k_rd8(a0 + obStatus));
                }
            }
        }
    } else if (t == S1_Gar_FireBall) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 16 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        wr32_flags(a0 + obMap, S1_Map_Gar);
        wr16_flags(a0 + obGfx, 0x02E9);                 /* ArtTile_LZ_Gargoyle */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obColType, 0x98);                /* col_8x8 | col_hurt */
        wr8_flags(a0 + obActWid, 16 / 2);
        wr8_flags(a0 + obFrame, 2);
        add_m16(a0 + obY, 8);
        wr16_flags(a0 + obVelX, 0x200);
        if (!btst(m68k_rd8(a0 + obStatus), 0)) neg_m16(a0 + obVelX);
        move_w(D(0), 0xAE);                             /* .sound: sfx_Fireball */
        abi_QueueSound2();
        gar_ani_fire(a0);
    } else if (t == S1_Gar_AniFire) gar_ani_fire(a0);
    else call_routine(t);
    if (gar_deleted) return;
    abi_RememberState();                                /* bra.w RememberState */
}

/* ---- Button ($32): pressed by Sonic standing on it (MZ: or a push block on it); sets a
 * bit of f_switch (subtype bit 6: bit 7, else bit 0); subtype bit 5: it flashes -------- */
static bool but_mz_block(uint32_t a0)                  /* d0 = 1: a push block on it */
{
    uint32_t d3 = M68K.d[3];                            /* move.w d3,-(sp) */
    move_w(D(2), m68k_rd16(a0 + obX));
    move_w(D(3), m68k_rd16(a0 + obY));
    sub_w(D(2), 0x10);
    sub_w(D(3), 8);
    move_w(D(4), 0x20);
    move_w(D(5), 0x10);
    M68K.a[1] = sext_w(0xD800);                         /* v_lvlobjspace */
    move_w(D(6), 0x5F);
    uint32_t a1;
    do {                                                /* .findBlock */
        a1 = M68K.a[1];
        if (!(tst8(a1 + obRender) & 0x80)) goto next;
        ccr_cmp(m68k_rd8(a1 + obID), 0x33, 8);          /* id_PushBlock */
        if (!flag(M68K_SR_Z)) goto next;
        moveq(D(0), 1);                                 /* .blockFound */
        and_w(D(0), 0x3F);
        add_w(D(0), M68K.d[0]);
        M68K.a[2] = 0xC4E6 - 2 + sext_w(M68K.d[0]);     /* .mzBlock_sizes - 2 */
        move_b(D(1), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;   /* .checkX */
        ext_w(D(1));
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), M68K.d[1]);
        sub_w(D(0), M68K.d[2]);
        if (flag(M68K_SR_C)) {
            add_w(D(1), M68K.d[1]);
            add_w(D(0), M68K.d[1]);
            if (!flag(M68K_SR_C)) goto next;
        } else {                                        /* .checkX_fromRight */
            cmp_w(M68K.d[0], M68K.d[4]);
            if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) goto next;
        }
        move_b(D(1), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;   /* .checkY */
        ext_w(D(1));
        move_w(D(0), m68k_rd16(a1 + obY));
        sub_w(D(0), M68K.d[1]);
        sub_w(D(0), M68K.d[3]);
        if (flag(M68K_SR_C)) {
            add_w(D(1), M68K.d[1]);
            add_w(D(0), M68K.d[1]);
            if (!flag(M68K_SR_C)) goto next;
        } else {                                        /* .checkY_fromAbove */
            cmp_w(M68K.d[0], M68K.d[5]);
            if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) goto next;
        }
        move_w(D(3), d3);                               /* .blockOnTop */
        moveq(D(0), 1);
        return true;
    next:
        M68K.a[1] += 0x40;                              /* .nextObject */
    } while (dbf(6));
    move_w(D(3), d3);
    moveq(D(0), 0);
    return false;
}

static void but_pressed(uint32_t a0)
{
    if (tst8(a0 + obRender) & 0x80) {                   /* on screen */
        move_w(D(1), 32 / 2 + 11);
        move_w(D(2), 10 / 2);
        move_w(D(3), 10 / 2);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
        bclr_m8(a0 + obFrame, 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0x0F);
        M68K.a[3] = sext_w(S1_f_switch & 0xFFFF);
        M68K.a[3] += sext_w(M68K.d[0]);
        moveq(D(3), 0);
        if (btst(m68k_rd8(a0 + obSubtype), 6)) moveq(D(3), 7);
        bool pressed = false;
        if ((tst8(a0 + obSubtype) & 0x80) && (!s1_fixbugs || m68k_rd8(S1_v_zone) == 2)   /* MOD(fixbugs): MZ */
            && but_mz_block(a0)) pressed = true;   /* FixBugs = 0: any zone */
        if (!pressed && tst8(a0 + obSolid)) pressed = true;   /* .checkSonicOnTop */
        unsigned bit = M68K.d[3] & 7;
        if (!pressed) bclr_m8(M68K.a[3], bit);
        else {
            if (!tst8(M68K.a[3])) {                     /* .pressed: newly */
                move_w(D(0), 0xCD);                     /* sfx_Switch */
                abi_QueueSound2();
            }
            bset_m8(M68K.a[3], bit);                    /* .setPressedState */
            bset_m8(a0 + obFrame, 0);
        }
        if (btst(m68k_rd8(a0 + obSubtype), 5)) {        /* .handleFlashing */
            subi_m8(a0 + obTimeFrame, 1);
            if (flag(M68K_SR_N)) {
                wr8_flags(a0 + obTimeFrame, 7);
                bchg_m8(a0 + obFrame, 1);
            }
        }
    }
    s1_display_chkdel(s1_out_of_range, a0);             /* .display: FixBugs = 0 (MOD(fixbugs)) */
}

void obj_Button(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_But_Index, obRoutine);
    if (t == S1_But_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_But);
        wr16_flags(a0 + obGfx, 0x4513);                 /* ArtTile_Button_Main | Tile_Pal3 */
        ccr_cmp(m68k_rd8(S1_v_zone), 2, 8);             /* id_MZ */
        if (!flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x0513);
        wr8_flags(a0 + obRender, 4);                    /* .continueSetup */
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 4);
        add_m16(a0 + obY, 3);
        but_pressed(a0);
    } else if (t == S1_But_Pressed) but_pressed(a0);
    else jump_routine(t);
}

/* ---- Orbinaut ($60): four spike balls circle it; LZ / SLZ ones fire them at Sonic ---- */
enum { orb_circledir = 0x36, orb_balldata = 0x37, orb_parent = 0x3C };

static void orb_display_no_move(uint32_t a0)
{
    if (!s1_out_of_range(a0)) { abi_DisplaySprite(); return; }
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);         /* .deleteWithSpikeballs */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    if (!flag(M68K_SR_Z)) bclr_m8(M68K.a[2] + sext_w(M68K.d[0]) + 2, 7);
    M68K.a[2] = a0 + orb_balldata;                      /* .deleteBalls */
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    sub_w(D(2), 1);
    if (!flag(M68K_SR_C)) {
        do {
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            lsl_w(D(0), 6);
            add_l(D(0), 0xFFD000);
            M68K.a[1] = M68K.d[0];
            abi_DeleteChild();
        } while (dbf(2));
    }
    abi_DeleteObject();                                 /* .deleteParent */
}

static void orb_main(uint32_t a0)
{
    wr32_flags(a0 + obMap, S1_Map_Orb);
    wr16_flags(a0 + obGfx, 0x0429);                     /* ArtTile_SBZ_Orbinaut */
    ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);
    if (!flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x2429);   /* SLZ, Tile_Pal2 */
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);                 /* .artTile */
    if (flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x0467);    /* LZ */
    ori_m8(a0 + obRender, 4);                           /* .continueSetup */
    wr8_flags(a0 + obPriority, 4);
    wr8_flags(a0 + obColType, 0x0B);                    /* col_16x16 | col_badnik */
    wr8_flags(a0 + obActWid, 24 / 2);
    moveq(D(2), 0);
    M68K.a[2] = a0 + orb_balldata;
    M68K.a[3] = M68K.a[2];
    M68K.a[2] += 1;
    moveq(D(1), 4 - 1);
    do {                                                /* .loopSpikeBalls */
        abi_FindNextFreeObj();
        if (!flag(M68K_SR_Z)) break;
        uint32_t a1 = M68K.a[1];
        addi_m8(M68K.a[3], 1);
        move_w(D(5), a1);
        sub_w(D(5), 0xD000);
        lsr_w(D(5), 6);
        and_w(D(5), 0x7F);
        wr8_flags(M68K.a[2], M68K.d[5]); M68K.a[2] += 1;
        wr8_flags(a1 + obID, m68k_rd8(a0 + obID));
        wr8_flags(a1 + obRoutine, 6);
        wr32_flags(a1 + obMap, m68k_rd32(a0 + obMap));
        wr16_flags(a1 + obGfx, m68k_rd16(a0 + obGfx));
        ori_m8(a1 + obRender, 4);
        wr8_flags(a1 + obPriority, 4);
        wr8_flags(a1 + obActWid, 16 / 2);
        wr8_flags(a1 + obFrame, 3);
        wr8_flags(a1 + obColType, 0x98);                /* col_8x8 | col_hurt */
        wr8_flags(a1 + obAngle, M68K.d[2]);
        addi_b(D(2), 0x40);
        wr32_flags(a1 + orb_parent, a0);
    } while (dbf(1));
    moveq(D(0), 1);                                     /* .finishSpikeBalls */
    if (btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
    wr8_flags(a0 + orb_circledir, M68K.d[0]);           /* .dir */
    wr8_flags(a0 + obRoutine, m68k_rd8(a0 + obSubtype));
    addi_m8(a0 + obRoutine, 2);
    wr16_flags(a0 + obVelX, 0xFFC0);
    if (btst(m68k_rd8(a0 + obStatus), 0)) neg_m16(a0 + obVelX);
}

static bool orb_near(uint32_t pos, uint16_t lim)       /* |Sonic - it| < lim */
{
    move_w(D(0), m68k_rd16(S1_v_player + pos));
    sub_w(D(0), m68k_rd16(M68K.a[0] + pos));
    if (flag(M68K_SR_C)) neg_w(D(0));
    cmp_w(M68K.d[0], lim);
    return flag(M68K_SR_C);
}

void obj_Orbinaut(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Orb_Index, obRoutine);
    if (t == S1_Orb_Main) orb_main(a0);
    else if (t == S1_Orb_CheckSonic) {
        if (orb_near(obX, 160) && orb_near(obY, 80)) {
            uint16_t dbg = m68k_rd16(S1_v_debuguse);
            tst_w(dbg);
            if (!dbg) wr8_flags(a0 + obAnim, 1);        /* angry: it will fire */
        }
        M68K.a[1] = S1_Ani_Orb;                         /* .animate */
        abi_AnimateSprite();
        orb_display_no_move(a0);
    } else if (t == S1_Orb_DisplayAndMove) {
        abi_SpeedToPos();
        orb_display_no_move(a0);
    } else if (t == S1_Orb_CircleSpikeball) {
        uint32_t a1 = m68k_rd32(a0 + orb_parent);
        M68K.a[1] = a1;
        ccr_cmp(m68k_rd8(a1 + obID), 0x60, 8);          /* id_Orbinaut */
        if (!flag(M68K_SR_Z)) { abi_DeleteObject(); return; }
        ccr_cmp(m68k_rd8(a1 + obFrame), 2, 8);
        bool fire = flag(M68K_SR_Z);
        if (fire) { ccr_cmp(m68k_rd8(a0 + obAngle), 0x40, 8); fire = flag(M68K_SR_Z); }
        if (fire) {                                     /* the ball at the front: fired */
            addi_m8(a0 + obRoutine, 2);
            subi_m8(a1 + orb_balldata, 1);
            if (flag(M68K_SR_Z)) addi_m8(a1 + obRoutine, 2);   /* the last: it moves on */
            wr16_flags(a0 + obVelX, 0xFE00);            /* .fireSpikeball */
            if (btst(m68k_rd8(a1 + obStatus), 0)) neg_m16(a0 + obVelX);
            abi_DisplaySprite();
            return;
        }
        move_b(D(0), m68k_rd8(a0 + obAngle));           /* .circleBalls */
        abi_CalcSine();
        asr_w(D(1), 4);
        add_w(D(1), m68k_rd16(a1 + obX));
        wr16_flags(a0 + obX, M68K.d[1]);
        asr_w(D(0), 4);
        add_w(D(0), m68k_rd16(a1 + obY));
        wr16_flags(a0 + obY, M68K.d[0]);
        move_b(D(0), m68k_rd8(a1 + orb_circledir));
        addi_m8(a0 + obAngle, lo_b(M68K.d[0]));
        abi_DisplaySprite();
    } else if (t == S1_Orb_FiredSpikeball) {
        abi_SpeedToPos();
        if (tst8(a0 + obRender) & 0x80) abi_DisplaySprite();
        else abi_DeleteObject();
    } else jump_routine(t);
}

/* ---- LZ blocks ($61): solid blocks that stay, sink or rise when stood on or pushed, or
 * float on the water; a block not yet touched dips a little under Sonic ------------- */
enum { lblk_origY = 0x30, lblk_origX = 0x34, lblk_time = 0x36, lblk_untouched = 0x38,
       lblk_nudge = 0x3E, lblk_touchtype = 0x3F };

static void lblk_sink_stop(uint32_t a0)                /* addq.w #1,d1; add.w d1,obY(a0) */
{
    add_w(D(1), 1);
    add_m16(a0 + obY, lo_w(M68K.d[1]));
}

static void lblk_type(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_LBlk_Types + sext_w(M68K.d[0])));
    uint32_t t = S1_LBlk_Types + sext_w(M68K.d[1]);    /* jsr LBlk_Types(pc,d1.w) */
    if (t == S1_LBlk_Stationary) return;
    if (t == S1_LBlk_CheckStand) {
        if (tst16(a0 + lblk_time)) {                    /* .delayAndAdvance */
            sub_m16(a0 + lblk_time, 1);
            if (!flag(M68K_SR_Z)) return;
            addi_m8(a0 + obSubtype, 1);
            clr8(a0 + lblk_untouched);
            return;
        }
        if (btst(m68k_rd8(a0 + obStatus), 3)) wr16_flags(a0 + lblk_time, 30);
    } else if (t == S1_LBlk_Sink) {
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 8);
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) return;
        lblk_sink_stop(a0);
        clr16(a0 + obVelY);
        clr8(a0 + obSubtype);
    } else if (t == S1_LBlk_Rise) {
        abi_SpeedToPos();
        sub_m16(a0 + obVelY, 8);
        abi_ObjHitCeiling();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) return;
        sub_m16(a0 + obY, lo_w(M68K.d[1]));
        clr16(a0 + obVelY);
        clr8(a0 + obSubtype);
    } else if (t == S1_LBlk_SideSink) {
        ccr_cmp(m68k_rd8(a0 + lblk_touchtype), 1, 8);
        if (!flag(M68K_SR_Z)) return;                   /* pushed from the side */
        addi_m8(a0 + obSubtype, 1);
        clr8(a0 + lblk_untouched);
    } else if (t == S1_LBlk_OnWater) {
        move_w(D(0), m68k_rd16(0xFFF646u));             /* v_waterpos1 */
        sub_w(D(0), m68k_rd16(a0 + obY));
        if (flag(M68K_SR_Z)) return;
        if (flag(M68K_SR_C)) {                          /* .corkRise: at most 2 px */
            cmp_w(M68K.d[0], 0xFFFE);
            if (flag(M68K_SR_N) != flag(M68K_SR_V)) moveq(D(0), -2);
            add_m16(a0 + obY, lo_w(M68K.d[0]));
            abi_ObjHitCeiling();
            tst_w(M68K.d[1]);
            if (flag(M68K_SR_N)) sub_m16(a0 + obY, lo_w(M68K.d[1]));
            return;
        }
        cmp_w(M68K.d[0], 2);                            /* .corkSink */
        if (!(flag(M68K_SR_Z) || flag(M68K_SR_N) != flag(M68K_SR_V))) moveq(D(0), 2);
        add_m16(a0 + obY, lo_w(M68K.d[0]));
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (flag(M68K_SR_N)) lblk_sink_stop(a0);
    } else call_routine(t);
}

static void lblk_do_nudge(uint32_t a0)
{
    if (!tst8(a0 + lblk_untouched)) return;
    if (btst(m68k_rd8(a0 + obStatus), 3)) {             /* .nudgeDown */
        ccr_cmp(m68k_rd8(a0 + lblk_nudge), 0x40, 8);
        if (flag(M68K_SR_Z)) return;
        addi_m8(a0 + lblk_nudge, 4);
    } else {
        if (!tst8(a0 + lblk_nudge)) return;
        subi_m8(a0 + lblk_nudge, 4);
    }
    move_b(D(0), m68k_rd8(a0 + lblk_nudge));            /* .updateYPosition */
    abi_CalcSine();
    move_w(D(1), 0x400);
    muls_w(D(0), (int16_t)lo_w(M68K.d[1]));
    swap_l(D(0));
    add_w(D(0), m68k_rd16(a0 + lblk_origY));
    wr16_flags(a0 + obY, M68K.d[0]);
}

static void lblk_action(uint32_t a0)
{
    uint16_t x = m68k_rd16(a0 + obX);                   /* move.w obX(a0),-(sp) */
    lblk_type(a0);
    move_w(D(4), x);                                    /* move.w (sp)+,d4 */
    if (tst8(a0 + obRender) & 0x80) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + obHeight));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        abi_SolidObject();
        wr8_flags(a0 + lblk_touchtype, M68K.d[4]);
        lblk_do_nudge(a0);
    }
    if (s1_out_of_range_pos(a0 + lblk_origX)) abi_DeleteObject();   /* .chkdel */
    else abi_DisplaySprite();
}

void obj_LabyrinthBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LBlk_Index, obRoutine);
    if (t == S1_LBlk_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_LBlock);
        wr16_flags(a0 + obGfx, 0x43E6);                 /* ArtTile_LZ_Blocks | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 3);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        lsr_w(D(0), 3);
        and_w(D(0), 0x0E);
        M68K.a[2] = S1_LBlk_Var + sext_w(M68K.d[0]);
        wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obHeight, m68k_rd8(M68K.a[2]));
        lsr_w(D(0), 1);
        wr8_flags(a0 + obFrame, M68K.d[0]);
        wr16_flags(a0 + lblk_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + lblk_origY, m68k_rd16(a0 + obY));
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_b(D(0), 0x0F);
        if (!flag(M68K_SR_Z)) {
            cmp_b(M68K.d[0], 7);
            if (!flag(M68K_SR_Z)) wr8_flags(a0 + lblk_untouched, 1);
        }
        lblk_action(a0);
    } else if (t == S1_LBlk_Action) lblk_action(a0);
    else jump_routine(t);
}

/* ---- Spiked ball and chain ($57): a ball on a chain of links turning around its centre */
enum { sball_children = 0x29, sball_origY = 0x38, sball_origX = 0x3A, sball_radius = 0x3C,
       sball_speed = 0x3E };

static void ror_b2(uint32_t *d)                        /* ror.b #2: C = the last bit out */
{
    uint8_t v = lo_b(*d);
    v = (uint8_t)((v >> 2) | (v << 6));
    move_b(d, v);
    ccr_set(M68K_SR_C, (v & 0x80) != 0);
}
static void asl_w3(uint32_t *d)                        /* asl.w #3: V if the sign changes */
{
    uint16_t v = lo_w(*d);
    bool c = false, vf = false;
    for (int i = 0; i < 3; i++) {
        uint16_t r = (uint16_t)(v << 1);
        c = (v & 0x8000) != 0;
        if ((r ^ v) & 0x8000) vf = true;
        v = r;
    }
    move_w(d, v);
    ccr_set(M68K_SR_V, vf);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}

static uint32_t slot_address(uint32_t idx_addr, int n)  /* moveq; move.b (a2)+; lsl #6; addi.l */
{
    moveq(D(n), 0);
    move_b(D(n), m68k_rd8(idx_addr));
    lsl_w(D(n), 6);
    add_l(D(n), 0xFFD000);
    return M68K.d[n];
}

static void sball_twirl(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + sball_speed));
    add_m16(a0 + obAngle, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    move_w(D(2), m68k_rd16(a0 + sball_origY));
    move_w(D(3), m68k_rd16(a0 + sball_origX));
    M68K.a[2] = a0 + sball_children;
    moveq(D(6), 0);
    move_b(D(6), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    do {
        uint32_t a1 = slot_address(M68K.a[2], 4); M68K.a[2] += 1;
        M68K.a[1] = a1;
        moveq(D(4), 0);
        move_b(D(4), m68k_rd8(a1 + sball_radius));
        move_l_(D(5), M68K.d[4]);
        muls_w(D(4), (int16_t)lo_w(M68K.d[0]));
        asr_l(D(4), 8);
        muls_w(D(5), (int16_t)lo_w(M68K.d[1]));
        asr_l(D(5), 8);
        add_w(D(4), M68K.d[2]);
        add_w(D(5), M68K.d[3]);
        wr16_flags(a1 + obY, M68K.d[4]);
        wr16_flags(a1 + obX, M68K.d[5]);
    } while (dbf(6));
}

static void sball_chk_del(uint32_t a0)
{
    if (!s1_out_of_range_pos(a0 + sball_origX)) { abi_DisplaySprite(); return; }
    moveq(D(2), 0);                                     /* .delete: the links and itself */
    M68K.a[2] = a0 + sball_children;
    move_b(D(2), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    do {
        M68K.a[1] = slot_address(M68K.a[2], 0); M68K.a[2] += 1;
        abi_DeleteChild();
    } while (dbf(2));
}

static void sball_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    wr32_flags(a0 + obMap, S1_Map_SBall);
    wr16_flags(a0 + obGfx, 0x03BA);                     /* ArtTile_SYZ_Spikeball_Chain */
    wr8_flags(a0 + obRender, 4);
    wr8_flags(a0 + obPriority, 4);
    wr8_flags(a0 + obActWid, 16 / 2);
    wr16_flags(a0 + sball_origX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + sball_origY, m68k_rd16(a0 + obY));
    wr8_flags(a0 + obColType, 0x98);                    /* col_8x8 | col_hurt */
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);
    if (flag(M68K_SR_Z)) {                              /* LZ: a harmless chain */
        wr8_flags(a0 + obColType, 0);
        wr16_flags(a0 + obGfx, 0x0310);                 /* ArtTile_LZ_Spikeball_Chain */
        wr32_flags(a0 + obMap, S1_Map_SBall2);
    }
    move_b(D(1), m68k_rd8(a0 + obSubtype));             /* .continueSetup */
    and_b(D(1), 0xF0);
    ext_w(D(1));
    asl_w3(D(1));
    wr16_flags(a0 + sball_speed, M68K.d[1]);
    move_b(D(0), m68k_rd8(a0 + obStatus));
    ror_b2(D(0));
    and_b(D(0), 0xC0);
    wr8_flags(a0 + obAngle, M68K.d[0]);
    M68K.a[2] = a0 + sball_children;
    move_b(D(1), m68k_rd8(a0 + obSubtype));
    and_w(D(1), 7);
    wr8_flags(M68K.a[2], 0); M68K.a[2] += 1;
    move_w(D(3), M68K.d[1]);
    lsl_w(D(3), 4);
    wr8_flags(a0 + sball_radius, M68K.d[3]);
    sub_w(D(1), 1);
    bool chain = !flag(M68K_SR_C);
    if (chain && btst(m68k_rd8(a0 + obSubtype), 3)) {   /* one link fewer */
        sub_w(D(1), 1);
        chain = !flag(M68K_SR_C);
    }
    if (chain) {
        do {                                            /* .makeChain */
            if (s1_fixbugs) abi_FindNextFreeObj(); else /* MOD(fixbugs) */
            abi_FindFreeObj();                          /* FixBugs = 0 */
            if (!flag(M68K_SR_Z)) break;
            uint32_t a1 = M68K.a[1];
            addi_m8(a0 + sball_children, 1);
            move_w(D(5), a1);
            sub_w(D(5), 0xD000);
            lsr_w(D(5), 6);
            and_w(D(5), 0x7F);
            wr8_flags(M68K.a[2], M68K.d[5]); M68K.a[2] += 1;
            wr8_flags(a1 + obRoutine, 4);
            wr8_flags(a1 + obID, m68k_rd8(a0 + obID));
            wr32_flags(a1 + obMap, m68k_rd32(a0 + obMap));
            wr16_flags(a1 + obGfx, m68k_rd16(a0 + obGfx));
            wr8_flags(a1 + obRender, m68k_rd8(a0 + obRender));
            wr8_flags(a1 + obPriority, m68k_rd8(a0 + obPriority));
            wr8_flags(a1 + obActWid, m68k_rd8(a0 + obActWid));
            wr8_flags(a1 + obColType, m68k_rd8(a0 + obColType));
            sub_b(D(3), 0x10);
            wr8_flags(a1 + sball_radius, M68K.d[3]);
            ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);
            if (flag(M68K_SR_Z)) {
                tst_b_(M68K.d[3]);
                if (flag(M68K_SR_Z)) wr8_flags(a1 + obFrame, 2);   /* LZ: the anchor */
            }
        } while (dbf(1));
    }
    move_w(D(5), a0);                                   /* .finalizeTip */
    sub_w(D(5), 0xD000);
    lsr_w(D(5), 6);
    and_w(D(5), 0x7F);
    wr8_flags(M68K.a[2], M68K.d[5]); M68K.a[2] += 1;
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);
    if (!flag(M68K_SR_Z)) return;
    wr8_flags(a0 + obColType, 0x8B);                    /* col_16x16 | col_hurt: the ball */
    wr8_flags(a0 + obFrame, 1);
}

void obj_SpikeBall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_SBall_Index, obRoutine);
    if (t == S1_SBall_Main) { sball_main(a0); t = S1_SBall_Move; }
    if (t == S1_SBall_Move) { sball_twirl(a0); sball_chk_del(a0); }
    else if (t == S1_SBall_Child) abi_DisplaySprite();
    else jump_routine(t);
}

/* ---- Moving blocks ($52): platforms that stay, move (oscillation), slide to a wall,
 * fall, or (LZ 1's secret raft) wait for a switch ------------------------------------ */
enum { mblock_origX = 0x30, mblock_origY = 0x32, mblock_slide_wait = 0x34, mblock_slide_goback = 0x36 };

static void mblock_wall_right(uint32_t a0, bool fall)  /* Right_StopOnWall / Right_FallOnWall */
{
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + obActWid));
    abi_ObjHitWallRight();
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) {                              /* the wall */
        if (fall) addi_m8(a0 + obSubtype, 1);
        else clr8(a0 + obSubtype);
        return;
    }
    add_m16(a0 + obX, 1);
    wr16_flags(a0 + mblock_origX, m68k_rd16(a0 + obX));
}

static void mblock_osc(uint32_t a0, uint32_t osc, uint16_t range, uint32_t pos, uint32_t orig)
{
    move_b(D(0), m68k_rd8(osc));
    move_w(D(1), range);
    if (btst(m68k_rd8(a0 + obStatus), 0)) { neg_w(D(0)); add_w(D(0), M68K.d[1]); }
    move_w(D(1), m68k_rd16(a0 + orig));                 /* .setX / .setY */
    sub_w(D(1), M68K.d[0]);
    wr16_flags(a0 + pos, M68K.d[1]);
}

/* MBlock_Move: false when the raft is hidden (addq.l #4,sp: the object returns at once). */
static bool mblock_move(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_MBlock_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_MBlock_TypeIndex + sext_w(M68K.d[1]);
    if (t == S1_MBlock_Stationary) return true;
    if (t == S1_MBlock_LeftRight) mblock_osc(a0, S1_v_oscillate + 0x0E, 0x60, obX, mblock_origX);
    else if (t == S1_MBlock_NextWhenStoodOn) {
        ccr_cmp(m68k_rd8(a0 + obRoutine), 4, 8);
        if (flag(M68K_SR_Z)) addi_m8(a0 + obSubtype, 1);
    } else if (t == S1_MBlock_Right_StopOnWall) mblock_wall_right(a0, false);
    else if (t == S1_MBlock_Right_FallOnWall) mblock_wall_right(a0, true);
    else if (t == S1_MBlock_FallingDown) {
        abi_SpeedToPos();
        add_m16(a0 + obVelY, 0x18);
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (flag(M68K_SR_N)) {
            add_m16(a0 + obY, lo_w(M68K.d[1]));
            clr16(a0 + obVelY);
            clr8(a0 + obSubtype);
        }
    } else if (t == S1_MBlock_SecretLZ1Raft) {
        if (tst8(S1_f_switch + 2)) subi_m8(a0 + obSubtype, 3);   /* the switch: it appears */
        if (s1_out_of_range_pos(a0 + mblock_origX)) abi_DeleteObject();   /* .hidePlatform */
        return false;
    } else if (t == S1_MBlock_UpDown) mblock_osc(a0, S1_v_oscillate + 0x1E, 0x80, obY, mblock_origY);
    else if (t == S1_MBlock_SlideFast) {
        moveq(D(3), 0);
        move_b(D(3), m68k_rd8(a0 + obActWid));
        add_w(D(3), M68K.d[3]);
        moveq(D(1), 8);
        if (btst(m68k_rd8(a0 + obStatus), 0)) { neg_w(D(1)); neg_w(D(3)); }
        if (tst16(a0 + mblock_slide_goback)) {          /* .goingBack */
            move_w(D(0), m68k_rd16(a0 + obX));
            sub_w(D(0), m68k_rd16(a0 + mblock_origX));
            if (flag(M68K_SR_Z)) {                      /* .reset */
                clr16(a0 + mblock_slide_goback);
                subi_m8(a0 + obSubtype, 1);
                return true;
            }
            sub_m16(a0 + obX, lo_w(M68K.d[1]));
            return true;
        }
        move_w(D(0), m68k_rd16(a0 + obX));
        sub_w(D(0), m68k_rd16(a0 + mblock_origX));
        cmp_w(M68K.d[0], M68K.d[3]);
        if (flag(M68K_SR_Z)) {                          /* .waiting: 5 s at the far end */
            sub_m16(a0 + mblock_slide_wait, 1);
            if (flag(M68K_SR_Z)) wr16_flags(a0 + mblock_slide_goback, 1);
            return true;
        }
        add_m16(a0 + obX, lo_w(M68K.d[1]));
        wr16_flags(a0 + mblock_slide_wait, 5 * 60);
    } else call_routine(t);
    return true;
}

static void mblock_display_or_delete(uint32_t a0)
{
    if (s1_out_of_range_pos(a0 + mblock_origX)) abi_DeleteObject();
    else abi_DisplaySprite();
}

void obj_MovingBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_MBlock_Index, obRoutine);
    if (t == S1_MBlock_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_MBlock);
        wr16_flags(a0 + obGfx, 0x42B8);                 /* ArtTile_MZ_Block | Tile_Pal3 */
        ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);
        if (flag(M68K_SR_Z)) {
            wr32_flags(a0 + obMap, S1_Map_MBlockLZ);
            wr16_flags(a0 + obGfx, 0x43BC);             /* ArtTile_LZ_Moving_Block | Tile_Pal3 */
            wr8_flags(a0 + obHeight, 14 / 2);
        }
        ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);             /* .checkSBZ */
        if (flag(M68K_SR_Z)) {
            wr16_flags(a0 + obGfx, 0x22C0);
            ccr_cmp(m68k_rd8(a0 + obSubtype), 0x28, 8);
            if (!flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x4460);
        }
        wr8_flags(a0 + obRender, 4);                    /* .continueSetup */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        lsr_w(D(0), 3);
        and_w(D(0), 0x1E);
        M68K.a[2] = S1_MBlock_Var + sext_w(M68K.d[0]);
        wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obPriority, 4);
        wr16_flags(a0 + mblock_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + mblock_origY, m68k_rd16(a0 + obY));
        wr8_flags(a0 + obSubtype, m68k_rd8(a0 + obSubtype) & 0x0F);
        t = S1_MBlock_Platform;
    }
    if (t == S1_MBlock_Platform) {
        if (!mblock_move(a0)) return;
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_PlatformObject();
        mblock_display_or_delete(a0);
    } else if (t == S1_MBlock_StandOn) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_ExitPlatform();
        uint16_t x = m68k_rd16(a0 + obX);               /* move.w obX(a0),-(sp) */
        if (s1_fixbugs) m68k_wr16(a0 + 0x38, x);        /* MOD(fixbugs): mblock_fix_storeX */
        if (!mblock_move(a0)) return;                   /* (never: the raft is not stood on) */
        if (s1_fixbugs) x = m68k_rd16(a0 + 0x38);
        move_w(D(2), x);
        abi_MvSonicOnPtfm2();
        mblock_display_or_delete(a0);
    } else jump_routine(t);
}

/* ---- Conveyor ($63): platforms running round a loop of corners (LCon_Data), spawned as
 * a group by a spawner; a switch reverses them; the wheels turn --------------------- */
enum { lcon_groupid = 0x2F, lcon_baseX = 0x30, lcon_nextX = 0x34, lcon_nextY = 0x36,
       lcon_posindex = 0x38, lcon_count = 0x39, lcon_increment = 0x3A, lcon_reversed = 0x3B,
       lcon_targetdata = 0x3C, obSubpixelX = 0x0A, obSubpixelY = 0x0E };

static void divs_w(uint32_t *d, uint16_t s)            /* no overflow here: |dx << 8| / dy <= 256 */
{
    int32_t n = (int32_t)*d;
    int16_t v = (int16_t)s;
    int32_t q = n / v, r = n % v;
    *d = ((uint32_t)(uint16_t)r << 16) | (uint16_t)q;
    ccr_logic((uint16_t)q, 16);
}

void s1_lcon_change_dir(uint32_t a0)                    /* the speed toward the next corner */
{
    moveq(D(0), 0);
    move_w(D(2), 0xFF00);
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), m68k_rd16(a0 + lcon_nextX));
    if (flag(M68K_SR_C)) { neg_w(D(0)); neg_w(D(2)); }
    moveq(D(1), 0);                                     /* .calcYDirection */
    move_w(D(3), 0xFF00);
    move_w(D(1), m68k_rd16(a0 + obY));
    sub_w(D(1), m68k_rd16(a0 + lcon_nextY));
    if (flag(M68K_SR_C)) { neg_w(D(1)); neg_w(D(3)); }
    cmp_w(M68K.d[1], M68K.d[0]);                        /* .checkGreaterDistance */
    if (flag(M68K_SR_C)) {                              /* .moveVertical: x is the longer */
        move_w(D(1), m68k_rd16(a0 + obY));
        sub_w(D(1), m68k_rd16(a0 + lcon_nextY));
        if (!flag(M68K_SR_Z)) {
            ext_l(D(1));
            asl_l(D(1), 8);
            divs_w(D(1), lo_w(M68K.d[0]));
            neg_w(D(1));
        }
        wr16_flags(a0 + obVelY, M68K.d[1]);             /* .setSpeedsVertical */
        wr16_flags(a0 + obVelX, M68K.d[2]);
        swap_l(D(1));
        wr16_flags(a0 + obSubpixelY, M68K.d[1]);
        clr16(a0 + obSubpixelX);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), m68k_rd16(a0 + lcon_nextX));
    if (!flag(M68K_SR_Z)) {
        ext_l(D(0));
        asl_l(D(0), 8);
        divs_w(D(0), lo_w(M68K.d[1]));
        neg_w(D(0));
    }
    wr16_flags(a0 + obVelX, M68K.d[0]);                 /* .setSpeedsHorizontal */
    wr16_flags(a0 + obVelY, M68K.d[3]);
    swap_l(D(0));
    wr16_flags(a0 + obSubpixelX, M68K.d[0]);
    clr16(a0 + obSubpixelY);
}

/* The next corner index: posindex + increment, wrapping at count (either way); d1. */
void s1_lcon_next_index(uint32_t a0)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + lcon_posindex));
    add_b(D(1), m68k_rd8(a0 + lcon_increment));
    cmp_b(M68K.d[1], m68k_rd8(a0 + lcon_count));
    if (flag(M68K_SR_C)) return;
    move_b(D(0), M68K.d[1]);
    moveq(D(1), 0);
    tst_b_(M68K.d[0]);
    if (!flag(M68K_SR_N)) return;
    move_b(D(1), m68k_rd8(a0 + lcon_count));
    sub_b(D(1), 4);
}

static void lcon_update(uint32_t a0)                   /* LCon_Platform_Update */
{
    bool next = false;
    if (tst8(S1_f_switch + 0x0E) && !tst8(a0 + lcon_reversed)) {   /* the switch: reverse */
        wr8_flags(a0 + lcon_reversed, 1);
        wr8_flags(S1_f_conveyrev, 1);
        neg_m8(a0 + lcon_increment);
        next = true;
    } else {                                            /* .checkAtCorner */
        move_w(D(0), m68k_rd16(a0 + obX));
        cmp_w(M68K.d[0], m68k_rd16(a0 + lcon_nextX));
        if (flag(M68K_SR_Z)) {
            move_w(D(0), m68k_rd16(a0 + obY));
            cmp_w(M68K.d[0], m68k_rd16(a0 + lcon_nextY));
            next = flag(M68K_SR_Z);
        }
    }
    if (next) {                                         /* .nextCorner */
        s1_lcon_next_index(a0);
        wr8_flags(a0 + lcon_posindex, M68K.d[1]);       /* .getNextTarget */
        M68K.a[1] = m68k_rd32(a0 + lcon_targetdata);
        wr16_flags(a0 + lcon_nextX, m68k_rd16(M68K.a[1] + sext_w(M68K.d[1])));
        wr16_flags(a0 + lcon_nextY, m68k_rd16(M68K.a[1] + sext_w(M68K.d[1]) + 2));
        s1_lcon_change_dir(a0);
    }
    abi_SpeedToPos();                                   /* .updatePos */
}

static void lcon_platform(uint32_t a0)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    abi_PlatformObject();
    lcon_update(a0);
}

static void lcon_wheel(uint32_t a0)                    /* then addq.l #4,sp: out of the object */
{
    move_w(D(0), m68k_rd16(S1_v_framecount));
    and_w(D(0), 3);
    if (flag(M68K_SR_Z)) {
        moveq(D(1), 1);
        if (tst8(S1_f_conveyrev)) {                     /* neg.b d1: the other way */
            ccr_sub(0, lo_b(M68K.d[1]), 8);
            M68K.d[1] = set_b(M68K.d[1], (uint8_t)-lo_b(M68K.d[1]));
        }
        addi_m8(a0 + obFrame, lo_b(M68K.d[1]));         /* .updateFrame */
        wr8_flags(a0 + obFrame, m68k_rd8(a0 + obFrame) & 3);
    }
    abi_RememberState();                                /* .display */
}

/* LCon_Main: returns false when it left the object (the wheel, a spawner). */
static bool lcon_main(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    if (flag(M68K_SR_N)) {                              /* LCon_Main_Spawner */
        wr8_flags(a0 + lcon_groupid, M68K.d[0]);
        and_w(D(0), 0x7F);
        M68K.a[2] = sext_w(S1_v_obj63 & 0xFFFF);
        if (bset_m8(M68K.a[2] + sext_w(M68K.d[0]), 0)) {   /* the group is loaded already */
            abi_DeleteObject();                         /* FixBugs = 0: back to the caller */
            return !s1_fixbugs;                         /* MOD(fixbugs): addq.l #4,sp */
        }
        add_w(D(0), M68K.d[0]);                         /* .spawn */
        and_w(D(0), 0x1E);
        add_w(D(0), 0x70);                              /* ObjPosLZPlatform_Index - ObjPos_Index */
        M68K.a[2] = S1_ObjPos_Index;
        M68K.a[2] += sext_w(m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
        move_w(D(1), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        M68K.a[1] = a0;
        bool first = true;
        do {
            if (!first) {                               /* .loopMakePlatforms */
                if (s1_fixbugs) abi_FindNextFreeObj(); else   /* MOD(fixbugs) */
                abi_FindFreeObj();                      /* FixBugs = 0 */
                if (!flag(M68K_SR_Z)) continue;
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* .makePlatform */
            wr8_flags(a1 + obID, 0x63);                 /* id_LabyrinthConvey */
            wr16_flags(a1 + obX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr16_flags(a1 + obY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            move_w(D(0), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr8_flags(a1 + obSubtype, M68K.d[0]);
        } while (dbf(1));
        return false;                                   /* addq.l #4,sp; rts */
    }
    addi_m8(a0 + obRoutine, 2);
    wr32_flags(a0 + obMap, S1_Map_LConv);
    wr16_flags(a0 + obGfx, 0x43F6);                     /* ArtTile_LZ_Conveyor_Belt | Tile_Pal3 */
    ori_m8(a0 + obRender, 4);
    wr8_flags(a0 + obActWid, 32 / 2);
    wr8_flags(a0 + obPriority, 4);
    ccr_cmp(m68k_rd8(a0 + obSubtype), 0x7F, 8);
    if (flag(M68K_SR_Z)) {                              /* a wheel */
        addi_m8(a0 + obRoutine, 4);
        wr16_flags(a0 + obGfx, 0x03F6);
        wr8_flags(a0 + obPriority, 1);
        lcon_wheel(a0);
        return false;
    }
    wr8_flags(a0 + obFrame, 4);                         /* LCon_Main_Platform */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    move_w(D(1), M68K.d[0]);
    lsr_w(D(0), 3);
    and_w(D(0), 0x1E);
    M68K.a[2] = S1_LCon_Data;
    M68K.a[2] += sext_w(m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
    wr16_flags(a0 + lcon_posindex, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;   /* and lcon_count */
    wr16_flags(a0 + lcon_baseX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
    wr32_flags(a0 + lcon_targetdata, M68K.a[2]);
    and_w(D(1), 0x0F);
    lsl_w(D(1), 2);
    wr8_flags(a0 + lcon_posindex, M68K.d[1]);
    wr8_flags(a0 + lcon_increment, 4);
    if (tst8(S1_f_conveyrev)) {
        wr8_flags(a0 + lcon_reversed, 1);
        neg_m8(a0 + lcon_increment);
        s1_lcon_next_index(a0);
        wr8_flags(a0 + lcon_posindex, M68K.d[1]);       /* .setTargetIndex */
    }
    wr16_flags(a0 + lcon_nextX, m68k_rd16(M68K.a[2] + sext_w(M68K.d[1])));   /* .finishPlatform */
    wr16_flags(a0 + lcon_nextY, m68k_rd16(M68K.a[2] + sext_w(M68K.d[1]) + 2));
    s1_lcon_change_dir(a0);
    lcon_platform(a0);
    return true;
}

void obj_LabyrinthConvey(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_LCon_Index, obRoutine);   /* jsr LCon_Index(pc,d1.w) */
    if (t == S1_LCon_Main) { if (!lcon_main(a0)) return; }
    else if (t == S1_LCon_Platform) lcon_platform(a0);
    else if (t == S1_LCon_OnPlatform) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_ExitPlatform();
        uint16_t x = m68k_rd16(a0 + obX);               /* move.w obX(a0),-(sp) */
        lcon_update(a0);
        move_w(D(2), x);
        abi_MvSonicOnPtfm2();
    } else if (t == S1_LCon_Wheel) { lcon_wheel(a0); return; }
    else call_routine(t);
    if (!s1_out_of_range_pos(a0 + lcon_baseX)) { abi_DisplaySprite(); return; }
    ccr_cmp(m68k_rd8(S1_v_act), 2, 8);                  /* .outOfRange: act 3's loop */
    if (flag(M68K_SR_Z)) {
        cmp_w(M68K.d[0], 0xFF80);
        if (!flag(M68K_SR_C)) { abi_DisplaySprite(); return; }
    }
    move_b(D(0), m68k_rd8(a0 + lcon_groupid));          /* .delete */
    if (flag(M68K_SR_N)) {                              /* a spawner: the group may reload */
        and_w(D(0), 0x7F);
        M68K.a[2] = sext_w(S1_v_obj63 & 0xFFFF);
        bclr_m8(M68K.a[2] + sext_w(M68K.d[0]), 0);
    }
    abi_DeleteObject();
}

/* ---- Floating blocks and LZ doors ($56): blocks moving with the oscillation (SYZ), SLZ's
 * stairs, SYZ 3's sliding wall, and LZ's switch doors (vertical and horizontal) ------- */
enum { fb_origY = 0x30, fb_origX = 0x34, fb_moving = 0x38, fb_distance = 0x3A, fb_switch = 0x3C };
#define F_OBJ56 0xFFF7CEu

static void fb_respawn_bit(uint32_t a0, bool set)      /* v_objstate entry's bit 0 */
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    if (flag(M68K_SR_Z)) return;
    uint32_t e = M68K.a[2] + sext_w(M68K.d[0]) + 2;
    if (set) bset_m8(e, 0); else bclr_m8(e, 0);
}

static void fb_set_pos(uint32_t a0, bool horiz)        /* .updatePosition: by fb_distance */
{
    move_w(D(0), m68k_rd16(a0 + fb_distance));
    if (btst(m68k_rd8(a0 + obStatus), 0)) {
        neg_w(D(0));
        if (horiz) add_w(D(0), 128);
    }
    move_w(D(1), m68k_rd16(a0 + (horiz ? fb_origX : fb_origY)));
    add_w(D(1), M68K.d[0]);
    wr16_flags(a0 + (horiz ? obX : obY), M68K.d[1]);
}

static bool fb_switch_bit(uint32_t a0, bool bit0)      /* f_switch + fb_switch: bit 0 / bit 7 */
{
    M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + fb_switch));
    uint32_t e = M68K.a[2] + sext_w(M68K.d[0]);
    if (bit0) return btst(m68k_rd8(e), 0);
    return (tst8(e) & 0x80) != 0;
}

static void fb_door(uint32_t a0, bool open, bool horiz)
{
    if (!tst8(a0 + fb_moving)) {
        if (open) {
            if (!horiz) {                               /* LZ 1's door by the wind tunnel */
                ccr_cmp(m68k_rd16(S1_v_zone), 0x0100, 16);
                bool tunnel = flag(M68K_SR_Z);
                if (tunnel) { ccr_cmp(m68k_rd8(a0 + fb_switch), 3, 8); tunnel = flag(M68K_SR_Z); }
                if (tunnel) {
                    clr8(F_WTUNNELDISALLOW);
                    move_w(D(0), m68k_rd16(S1_v_player + obX));
                    cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
                    if (flag(M68K_SR_C)) wr8_flags(F_WTUNNELDISALLOW, 1);
                }
            }
            if (!fb_switch_bit(a0, true)) { fb_set_pos(a0, horiz); return; }   /* .checkSwitch */
            if (!horiz) {
                ccr_cmp(m68k_rd16(S1_v_zone), 0x0100, 16);
                bool tunnel = flag(M68K_SR_Z);
                if (tunnel) { cmp_b(M68K.d[0], 3); tunnel = flag(M68K_SR_Z); }
                if (tunnel) clr8(F_WTUNNELDISALLOW);
            }
        } else if (!fb_switch_bit(a0, false)) { fb_set_pos(a0, horiz); return; }
        wr8_flags(a0 + fb_moving, 1);                   /* .startOpen */
    }
    if (open) {                                         /* .opening */
        if (!tst16(a0 + fb_distance)) {                 /* .fullyOpened */
            addi_m8(a0 + obSubtype, 1);
            clr8(a0 + fb_moving);
            fb_respawn_bit(a0, true);
        } else sub_m16(a0 + fb_distance, 2);
    } else {                                            /* .closing */
        if (horiz) move_w(D(0), 128);
        else { moveq(D(0), 0); move_b(D(0), m68k_rd8(a0 + obHeight)); add_w(D(0), M68K.d[0]); }
        cmp_w(M68K.d[0], m68k_rd16(a0 + fb_distance));
        if (flag(M68K_SR_Z)) {                          /* .fullyClosed */
            subi_m8(a0 + obSubtype, 1);
            clr8(a0 + fb_moving);
            fb_respawn_bit(a0, false);
        } else add_m16(a0 + fb_distance, 2);
    }
    fb_set_pos(a0, horiz);
}

static void fb_move_osc(uint32_t a0, uint16_t range, uint32_t osc, bool horiz)   /* MoveLR / MoveUD */
{
    move_w(D(1), range);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(osc));
    if (btst(m68k_rd8(a0 + obStatus), 0)) { neg_w(D(0)); add_w(D(0), M68K.d[1]); }
    move_w(D(1), m68k_rd16(a0 + (horiz ? fb_origX : fb_origY)));
    sub_w(D(1), M68K.d[0]);
    wr16_flags(a0 + (horiz ? obX : obY), M68K.d[1]);
}

static void fb_stair(uint32_t a0, uint16_t size, uint32_t osc, bool half)   /* SLZ's square paths */
{
    move_w(D(1), size);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(osc));
    if (half) lsr_w(D(0), 1);
    move_w(D(3), m68k_rd16(osc + 2));
    if (!lo_w(M68K.d[3])) {                             /* tst.w d3: a corner */
        addi_m8(a0 + obStatus, 1);
        wr8_flags(a0 + obStatus, m68k_rd8(a0 + obStatus) & 3);
    } else tst_w(M68K.d[3]);
    move_b(D(2), m68k_rd8(a0 + obStatus));              /* .checkFlipped */
    and_b(D(2), 3);
    uint32_t ox = a0 + fb_origX, oy = a0 + fb_origY;
    if (flag(M68K_SR_Z)) {
        sub_w(D(0), M68K.d[1]); add_w(D(0), m68k_rd16(ox)); wr16_flags(a0 + obX, M68K.d[0]);
        neg_w(D(1)); add_w(D(1), m68k_rd16(oy)); wr16_flags(a0 + obY, M68K.d[1]);
        return;
    }
    sub_b(D(2), 1);                                     /* .xFlipped */
    if (flag(M68K_SR_Z)) {
        sub_w(D(1), 1); sub_w(D(0), M68K.d[1]); neg_w(D(0)); add_w(D(0), m68k_rd16(oy));
        wr16_flags(a0 + obY, M68K.d[0]);
        add_w(D(1), 1); add_w(D(1), m68k_rd16(ox)); wr16_flags(a0 + obX, M68K.d[1]);
        return;
    }
    sub_b(D(2), 1);                                     /* .yFlipped */
    if (flag(M68K_SR_Z)) {
        sub_w(D(1), 1); sub_w(D(0), M68K.d[1]); neg_w(D(0)); add_w(D(0), m68k_rd16(ox));
        wr16_flags(a0 + obX, M68K.d[0]);
        add_w(D(1), 1); add_w(D(1), m68k_rd16(oy)); wr16_flags(a0 + obY, M68K.d[1]);
        return;
    }
    sub_w(D(0), M68K.d[1]); add_w(D(0), m68k_rd16(oy)); wr16_flags(a0 + obY, M68K.d[0]);   /* .xyFlipped */
    neg_w(D(1)); add_w(D(1), m68k_rd16(ox)); wr16_flags(a0 + obX, M68K.d[1]);
}

static void fb_type(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_FBlock_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_FBlock_TypeIndex + sext_w(M68K.d[1]);   /* jsr FBlock_TypeIndex(pc,d1.w) */
    uint32_t osc = S1_v_oscillate;
    if (t == S1_FBlock_Stationary) return;
    if (t == S1_FBlock_LeftRight_Small) fb_move_osc(a0, 0x40, osc + 0x0A, true);
    else if (t == S1_FBlock_LeftRight_Large) fb_move_osc(a0, 0x80, osc + 0x1E, true);
    else if (t == S1_FBlock_UpDown_Small) fb_move_osc(a0, 0x40, osc + 0x0A, false);
    else if (t == S1_FBlock_UpDown_Large) fb_move_osc(a0, 0x80, osc + 0x1E, false);
    else if (t == S1_FBlock_LZSmallDoor_Open) fb_door(a0, true, false);
    else if (t == S1_FBlock_LZSmallDoor_Close) fb_door(a0, false, false);
    else if (t == S1_FBlock_LZHorizDoor_Open) fb_door(a0, true, true);
    else if (t == S1_FBlock_LZHorizDoor_Close) fb_door(a0, false, true);
    else if (t == S1_FBlock_HorizontalSYZ3) {
        if (!tst8(a0 + fb_moving)) {
            if (!tst8(S1_f_switch + 0x0F)) return;
            wr8_flags(a0 + fb_moving, 1);
            clr16(a0 + fb_distance);
        }
        add_m16(a0 + obX, 1);                           /* .moveRight */
        wr16_flags(a0 + fb_origX, m68k_rd16(a0 + obX));
        add_m16(a0 + fb_distance, 1);
        ccr_cmp(m68k_rd16(a0 + fb_distance), 0x380, 16);
        if (!flag(M68K_SR_Z)) return;
        wr8_flags(F_OBJ56, 1);                          /* REV01 */
        clr8(a0 + fb_moving);
        clr8(a0 + obSubtype);
    } else if (t == S1_FBlock_SLZStair_Smallest) fb_stair(a0, 0x10, osc + 0x2A, true);
    else if (t == S1_FBlock_SLZStair_Small) fb_stair(a0, 0x30, osc + 0x2E, false);
    else if (t == S1_FBlock_SLZStair_Large) fb_stair(a0, 0x50, osc + 0x32, false);
    else if (t == S1_FBlock_SLZStair_Largest) fb_stair(a0, 0x70, osc + 0x36, false);
    else call_routine(t);
}

static void fb_action(uint32_t a0)
{
    uint16_t x = m68k_rd16(a0 + obX);                   /* move.w obX(a0),-(sp) */
    fb_type(a0);
    move_w(D(4), x);
    if (tst8(a0 + obRender) & 0x80) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + obHeight));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        abi_SolidObject();
    }
    if (s1_out_of_range_pos(a0 + fb_origX)) {           /* .chkDel (REV01) */
        ccr_cmp(m68k_rd8(a0 + obSubtype), 0x37, 8);     /* .checkSYZSpecial */
        if (!flag(M68K_SR_Z) || !tst8(a0 + fb_moving)) { abi_DeleteObject(); return; }
    }
    abi_DisplaySprite();
}

static bool fb_main(uint32_t a0)                       /* false: deleted */
{
    addi_m8(a0 + obRoutine, 2);
    wr32_flags(a0 + obMap, S1_Map_FBlock);
    wr16_flags(a0 + obGfx, 0x4000);                     /* ArtTile_Level | Tile_Pal3 */
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);
    if (flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x43C4);   /* ArtTile_LZ_Door | Tile_Pal3 */
    wr8_flags(a0 + obRender, 4);                        /* .continueSetup */
    wr8_flags(a0 + obPriority, 3);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    lsr_w(D(0), 3);
    and_w(D(0), 0x0E);
    M68K.a[2] = S1_FBlock_Var + sext_w(M68K.d[0]);
    wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    wr8_flags(a0 + obHeight, m68k_rd8(M68K.a[2]));
    lsr_w(D(0), 1);
    wr8_flags(a0 + obFrame, M68K.d[0]);
    wr16_flags(a0 + fb_origX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + fb_origY, m68k_rd16(a0 + obY));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[2]));
    add_w(D(0), M68K.d[0]);
    wr16_flags(a0 + fb_distance, M68K.d[0]);
    ccr_cmp(m68k_rd8(a0 + obSubtype), 0x37, 8);         /* REV01: SYZ 3's wall and its double */
    if (flag(M68K_SR_Z)) {
        ccr_cmp(m68k_rd16(a0 + obX), 0x1BB8, 16);
        if (flag(M68K_SR_Z)) {                          /* .realBlock */
            if (tst8(F_OBJ56)) { abi_DeleteObject(); return false; }
        } else {                                        /* .fakeBlock */
            clr8(a0 + obSubtype);
            if (!tst8(F_OBJ56)) { abi_DeleteObject(); return false; }
        }
    }
    moveq(D(0), 0);                                     /* .showBlock */
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);
    if (!flag(M68K_SR_Z)) {
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0x0F);
        sub_w(D(0), 8);
        if (!flag(M68K_SR_C)) {                         /* the stairs: start where they are */
            lsl_w(D(0), 2);
            M68K.a[2] = sext_w((S1_v_oscillate + 0x2C) & 0xFFFF);
            M68K.a[2] += sext_w(M68K.d[0]);
            if (tst16(M68K.a[2]) & 0x8000) bchg_m8(a0 + obStatus, 0);
        }
    }
    move_b(D(0), m68k_rd8(a0 + obSubtype));             /* .setupLZDoor */
    if (!flag(M68K_SR_N)) return true;
    and_b(D(0), 0x0F);
    wr8_flags(a0 + fb_switch, M68K.d[0]);
    wr8_flags(a0 + obSubtype, 5);
    ccr_cmp(m68k_rd8(a0 + obFrame), 7, 8);
    if (flag(M68K_SR_Z)) {                              /* the horizontal door */
        wr8_flags(a0 + obSubtype, 0x0C);
        wr16_flags(a0 + fb_distance, 128);
    }
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);         /* .chkState */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    if (flag(M68K_SR_Z)) return true;
    uint32_t e = M68K.a[2] + sext_w(M68K.d[0]) + 2;
    bclr_m8(e, 7);
    if (!btst(m68k_rd8(e), 0)) return true;
    addi_m8(a0 + obSubtype, 1);                         /* opened before: stays open */
    clr16(a0 + fb_distance);
    return true;
}

void obj_FloatingBlock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_FBlock_Index, obRoutine);
    if (t == S1_FBlock_Main) { if (fb_main(a0)) fb_action(a0); }
    else if (t == S1_FBlock_Action) fb_action(a0);
    else jump_routine(t);
}
