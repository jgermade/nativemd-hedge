/*
 * obj_scrap.c - Scrap Brain Zone's objects (s1disasm: _incObj/2A SBZ Small Door.asm,
 * 68 SBZ Conveyor Belt.asm, 6D SBZ Flamethrower.asm, 6E SBZ Electrocuter.asm,
 * 70 SBZ Girder Block.asm, and the others named at each object; REV01, FixBugs = 0).
 * The stomper and sliding door ($6B) are in obj_sbz.c.
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

void abi_FindFreeObj(void);
void abi_FindNextFreeObj(void);
void abi_QueueSound2(void);
void abi_AnimateSprite(void);

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obVelX = 0x10, obVelY = 0x12, obInertia = 0x14, obHeight = 0x16, obWidth = 0x17,
    obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obAniFrame = 0x1B, obAnim = 0x1C,
    obTimeFrame = 0x1E, obColType = 0x20, obStatus = 0x22, obRespawnNo = 0x23,
    obRoutine = 0x24, ob2ndRout = 0x25, obAngle = 0x26, obSubtype = 0x28,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool gt(void) { return !flag(M68K_SR_Z) && !lt(); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }

/* ---- Small door ($2A): opens when Sonic is within 64 px on the side it opens from ----- */
void obj_AutoDoor(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_ADoor_Index, obRoutine);
    if (t == S1_ADoor_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_ADoor);
        wr16_flags(a0 + obGfx, 0x42E8);                 /* ArtTile_SBZ_Door | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr8_flags(a0 + obPriority, 4);
    } else if (t != S1_ADoor_OpenShut) { jump_routine(t); return; }
    move_w(D(1), 64);
    clr8(a0 + obAnim);
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    add_w(D(0), M68K.d[1]);
    cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
    if (!flag(M68K_SR_C)) {
        sub_w(D(0), M68K.d[1]);
        sub_w(D(0), M68K.d[1]);
        cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
        if (flag(M68K_SR_C)) {                          /* within 64 px */
            add_w(D(0), M68K.d[1]);
            cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
            bool open;
            if (!flag(M68K_SR_C)) open = btst(m68k_rd8(a0 + obStatus), 0);    /* .sonicLeft */
            else open = !btst(m68k_rd8(a0 + obStatus), 0);                   /* .sonicRight */
            if (open) wr8_flags(a0 + obAnim, 1);        /* .openDoor */
        }
    }
    M68K.a[1] = S1_Ani_ADoor;                           /* ADoor_Animate */
    abi_AnimateSprite();
    if (!tst8(a0 + obFrame)) {                          /* shut: solid */
        move_w(D(1), 12 / 2 + 0xB);                     /* sonic_solid_width */
        move_w(D(2), 64 / 2);
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
    }
    abi_RememberState();                                /* .display */
}

/* ---- Conveyor belt ($68): moves Sonic standing on it (invisible) -------------------- */
enum { conv_speed = 0x36, conv_width = 0x38 };

void obj_Conveyor(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Conv_Index, obRoutine);
    if (t == S1_Conv_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + conv_width, 256 / 2);
        move_b(D(1), m68k_rd8(a0 + obSubtype));
        and_b(D(1), 0x0F);
        if (!flag(M68K_SR_Z)) wr8_flags(a0 + conv_width, 112 / 2);
        move_b(D(1), m68k_rd8(a0 + obSubtype));         /* .setSpeed */
        and_b(D(1), 0xF0);
        ext_w(D(1));
        asr_w(D(1), 4);
        wr16_flags(a0 + conv_speed, M68K.d[1]);
    } else if (t != S1_Conv_Action) { jump_routine(t); return; }
    moveq(D(2), 0);                                     /* Conveyor_MoveSonic */
    move_b(D(2), m68k_rd8(a0 + conv_width));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), M68K.d[3]);
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), M68K.d[2]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (flag(M68K_SR_C)) {
        move_w(D(1), m68k_rd16(a1 + obY));
        sub_w(D(1), m68k_rd16(a0 + obY));
        add_w(D(1), 48);
        cmp_w(M68K.d[1], 48);
        if (flag(M68K_SR_C) && !btst(m68k_rd8(a1 + obStatus), 1)) {
            move_w(D(0), m68k_rd16(a0 + conv_speed));
            add_m16(a1 + obX, lo_w(M68K.d[0]));
        }
    }
    if (s1_out_of_range(a0)) abi_DeleteObject();
}

/* ---- Flamethrower ($6D): on and off by its subtype's times; hurts on its widest frame -- */
enum { flame_timer = 0x30, flame_firetime = 0x32, flame_pausetime = 0x34, flame_hurtframe = 0x36 };

void obj_Flamethrower(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Flame_Index, obRoutine);
    if (t == S1_Flame_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Flame);
        wr16_flags(a0 + obGfx, 0x83D9);                 /* ArtTile_SBZ_Flamethrower | Tile_Prio */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 1);
        wr16_flags(a0 + flame_timer, m68k_rd16(a0 + obY));
        wr8_flags(a0 + obActWid, 24 / 2);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0xF0);
        add_w(D(0), M68K.d[0]);
        wr16_flags(a0 + flame_timer, M68K.d[0]);
        wr16_flags(a0 + flame_firetime, M68K.d[0]);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0x0F);
        lsl_w(D(0), 5);
        wr16_flags(a0 + flame_pausetime, M68K.d[0]);
        wr8_flags(a0 + flame_hurtframe, 0xA);
        if (btst(m68k_rd8(a0 + obStatus), 1)) {         /* upside down */
            wr8_flags(a0 + obAnim, 2);
            wr8_flags(a0 + flame_hurtframe, 0x15);
        }
    } else if (t != S1_Flame_Action) { jump_routine(t); return; }
    sub_m16(a0 + flame_timer, 1);
    if (flag(M68K_SR_N)) {
        wr16_flags(a0 + flame_timer, m68k_rd16(a0 + flame_pausetime));
        if (bchg_m8(a0 + obAnim, 0)) {                  /* on again */
            wr16_flags(a0 + flame_timer, m68k_rd16(a0 + flame_firetime));
            move_w(D(0), 0xB3);                         /* sfx_Flamethrower */
            abi_QueueSound2();
        }
    }
    M68K.a[1] = S1_Ani_Flame;                           /* Flame_Animate */
    abi_AnimateSprite();
    wr8_flags(a0 + obColType, 0);
    move_b(D(0), m68k_rd8(a0 + flame_hurtframe));
    cmp_b(M68K.d[0], m68k_rd8(a0 + obFrame));
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0xA3);   /* col_24x48 | col_hurt */
    if (s1_out_of_range(a0)) abi_DeleteObject();        /* .display */
    else abi_DisplaySprite();
}

/* ---- Electrocuter ($6E): zaps every 16 * subtype frames ---------------------------- */
enum { elec_freq = 0x34 };

void obj_Electro(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Elec_Index, obRoutine);
    if (t == S1_Elec_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Elec);
        wr16_flags(a0 + obGfx, 0x047E);                 /* ArtTile_SBZ_Electric_Orb */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 80 / 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        lsl_w(D(0), 4);
        sub_w(D(0), 1);
        wr16_flags(a0 + elec_freq, M68K.d[0]);
    } else if (t != S1_Elec_Shock) { jump_routine(t); return; }
    move_w(D(0), m68k_rd16(S1_v_framecount));
    move_w(D(0), lo_w(M68K.d[0]) & m68k_rd16(a0 + elec_freq));   /* and.w elec_freq(a0),d0 */
    if (flag(M68K_SR_Z)) {
        wr8_flags(a0 + obAnim, 1);
        if (tst8(a0 + obRender) & 0x80) {
            move_w(D(0), 0xB1);                         /* sfx_Electric */
            abi_QueueSound2();
        }
    }
    M68K.a[1] = S1_Ani_Elec;                            /* .animate */
    abi_AnimateSprite();
    wr8_flags(a0 + obColType, 0);
    ccr_cmp(m68k_rd8(a0 + obFrame), 4, 8);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0xA4);   /* col_144x16 | col_hurt */
    abi_RememberState();                                /* .display */
}

/* ---- Girder block ($70): a large solid block moving in a rectangle ------------------ */
enum { gird_origY = 0x30, gird_origX = 0x32, gird_time = 0x34, gird_set = 0x38, gird_delay = 0x3A };

static void gird_chg_move(uint32_t a0)                 /* Gird_ChgMove */
{
    move_b(D(0), m68k_rd8(a0 + gird_set));
    and_w(D(0), 0x18);
    M68K.a[1] = S1_Gird_Settings + sext_w(M68K.d[0]);
    wr16_flags(a0 + obVelX, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
    wr16_flags(a0 + obVelY, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
    wr16_flags(a0 + gird_time, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
    addi_m8(a0 + gird_set, 8);
    wr16_flags(a0 + gird_delay, 7);
}

void obj_Girder(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Gird_Index, obRoutine);
    if (t == S1_Gird_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Gird);
        wr16_flags(a0 + obGfx, 0x42F0);                 /* ArtTile_SBZ_Girder | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 192 / 2);
        wr8_flags(a0 + obHeight, 48 / 2);
        wr16_flags(a0 + gird_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + gird_origY, m68k_rd16(a0 + obY));
        gird_chg_move(a0);
    } else if (t != S1_Gird_Action) { jump_routine(t); return; }
    uint16_t x = m68k_rd16(a0 + obX);                   /* move.w obX(a0),-(sp) */
    bool move = true;
    if (tst16(a0 + gird_delay)) {
        sub_m16(a0 + gird_delay, 1);
        move = flag(M68K_SR_Z);
    }
    if (move) {
        abi_SpeedToPos();
        sub_m16(a0 + gird_time, 1);
        if (flag(M68K_SR_Z)) gird_chg_move(a0);
    }
    move_w(D(4), x);                                    /* .solid */
    if (tst8(a0 + obRender) & 0x80) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 0xB);                               /* sonic_solid_width */
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + obHeight));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        abi_SolidObject();
    }
    if (s1_out_of_range_pos(a0 + gird_origX)) abi_DeleteObject();   /* .chkdel */
    else abi_DisplaySprite();
}

/* Sonic off a platform that stopped being solid (bclr on both, obSolid cleared). */
static void drop_sonic(uint32_t a0)
{
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    bclr_m8(a1 + obStatus, 3);
    bclr_m8(a0 + obStatus, 3);
}

/* ---- Vanishing platform ($6C): in step with the frame counter, solid while shown ----- */
enum { vanp_timer = 0x30, vanp_timelen = 0x32, vanp_syncoffset = 0x36, vanp_syncmask = 0x38 };

void obj_VanishPlatform(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_VanP_Index, obRoutine);
    if (t == S1_VanP_Main) {
        addi_m8(a0 + obRoutine, 6);
        wr32_flags(a0 + obMap, S1_Map_VanP);
        wr16_flags(a0 + obGfx, 0x44C3);                 /* ArtTile_SBZ_Vanishing_Block | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 4);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0x0F);
        add_w(D(0), 1);
        lsl_w(D(0), 7);
        move_w(D(1), M68K.d[0]);
        sub_w(D(0), 1);
        wr16_flags(a0 + vanp_timer, M68K.d[0]);
        wr16_flags(a0 + vanp_timelen, M68K.d[0]);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0xF0);
        add_w(D(1), 0x80);
        move_l(D(0), lo_w(M68K.d[0]) * (uint32_t)lo_w(M68K.d[1]));   /* mulu.w d1,d0 */
        M68K.d[0] >>= 8;                                /* lsr.l #8,d0 */
        ccr_logic(M68K.d[0], 32);
        ccr_set(M68K_SR_C, false);                      /* X = C = bit 7 of the product: 0 here */
        ccr_set(M68K_SR_X, false);
        wr16_flags(a0 + vanp_syncoffset, M68K.d[0]);
        sub_w(D(1), 1);
        wr16_flags(a0 + vanp_syncmask, M68K.d[1]);
        t = S1_VanP_Sync;
    }
    if (t == S1_VanP_Sync) {
        move_w(D(0), m68k_rd16(S1_v_framecount));
        sub_w(D(0), m68k_rd16(a0 + vanp_syncoffset));
        move_w(D(0), lo_w(M68K.d[0]) & m68k_rd16(a0 + vanp_syncmask));
        if (!flag(M68K_SR_Z)) {
            M68K.a[1] = S1_Ani_Van;
            abi_AnimateSprite();
            abi_RememberState();
            return;
        }
        subi_m8(a0 + obRoutine, 4);
        t = S1_VanP_Detect;
    }
    if (t != S1_VanP_Detect && t != S1_VanP_StoodOn) { jump_routine(t); return; }
    sub_m16(a0 + vanp_timer, 1);
    if (flag(M68K_SR_N)) {
        wr16_flags(a0 + vanp_timer, 0x80 - 1);
        if (tst8(a0 + obAnim)) wr16_flags(a0 + vanp_timer, m68k_rd16(a0 + vanp_timelen));
        bchg_m8(a0 + obAnim, 0);                        /* .toggleAnimation */
    }
    M68K.a[1] = S1_Ani_Van;                             /* .animate */
    abi_AnimateSprite();
    if (!btst(m68k_rd8(a0 + obFrame), 1)) {
        ccr_cmp(m68k_rd8(a0 + obRoutine), 2, 8);
        bool detect = flag(M68K_SR_Z);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        if (detect) abi_PlatformObject();
        else {                                          /* .sonicOnPlatform */
            abi_ExitPlatform();
            move_w(D(2), m68k_rd16(a0 + obX));
            abi_MvSonicOnPtfm2();
        }
    } else if (btst(m68k_rd8(a0 + obStatus), 3)) {      /* .notSolid, Sonic on it */
        drop_sonic(a0);
        wr8_flags(a0 + obRoutine, 2);
        clr8(a0 + ob2ndRout);
    }
    abi_RememberState();
}

/* ---- Trapdoors and spinning platforms ($69): open / turn by their timers ------------ */
enum { spin_timer = 0x30, spin_timelen = 0x32, spin_spinning = 0x34, spin_syncmask = 0x36 };

static void spin_solid(uint32_t a0, uint16_t halfwidth, uint16_t halfheight)
{
    if (tst8(a0 + obFrame)) {                           /* .notSolid */
        if (btst(m68k_rd8(a0 + obStatus), 3)) { drop_sonic(a0); clr8(a0 + ob2ndRout); }
    } else {
        move_w(D(1), halfwidth + 0xB);                  /* + sonic_solid_width */
        move_w(D(2), halfheight);
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
    }
    abi_RememberState();
}

static void spin_spinner(uint32_t a0)
{
    move_w(D(0), m68k_rd16(S1_v_framecount));
    move_w(D(0), lo_w(M68K.d[0]) & m68k_rd16(a0 + spin_syncmask));
    if (flag(M68K_SR_Z)) wr8_flags(a0 + spin_spinning, 1);
    if (tst8(a0 + spin_spinning)) {                     /* .checkSpinStart */
        sub_m16(a0 + spin_timer, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(a0 + spin_timer, m68k_rd16(a0 + spin_timelen));
            clr8(a0 + spin_spinning);
            bchg_m8(a0 + obAnim, 0);
        }
    }
    M68K.a[1] = S1_Ani_Spin;                            /* .animate */
    abi_AnimateSprite();
    spin_solid(a0, 32 / 2, 14 / 2);
}

void obj_SpinPlatform(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Spin_Index, obRoutine);
    if (t == S1_Spin_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Trap);
        wr16_flags(a0 + obGfx, 0x4492);                 /* ArtTile_SBZ_Trap_Door | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, FIX(128 / 2, 256 / 2)); /* FixBugs = 0 (MOD(fixbugs)) */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        and_w(D(0), 0x0F);
        move_l(D(0), lo_w(M68K.d[0]) * 60u);            /* mulu.w #60,d0 */
        wr16_flags(a0 + spin_timelen, M68K.d[0]);
        if (tst8(a0 + obSubtype) & 0x80) {              /* a spinning platform */
            addi_m8(a0 + obRoutine, 2);
            wr32_flags(a0 + obMap, S1_Map_Spin);
            wr16_flags(a0 + obGfx, 0x04DF);             /* ArtTile_SBZ_Spinning_Platform */
            wr8_flags(a0 + obActWid, 32 / 2);
            wr8_flags(a0 + obAnim, 2);
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + obSubtype));
            move_w(D(1), M68K.d[0]);
            and_w(D(0), 0x0F);
            move_l(D(0), lo_w(M68K.d[0]) * 6u);
            wr16_flags(a0 + spin_timer, M68K.d[0]);
            wr16_flags(a0 + spin_timelen, M68K.d[0]);
            and_w(D(1), 0x70);
            add_w(D(1), 0x10);
            lsl_w(D(1), 2);
            sub_w(D(1), 1);
            wr16_flags(a0 + spin_syncmask, M68K.d[1]);
            spin_spinner(a0);
            return;
        }
        t = S1_Spin_Trapdoor;
    }
    if (t == S1_Spin_Trapdoor) {
        sub_m16(a0 + spin_timer, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(a0 + spin_timer, m68k_rd16(a0 + spin_timelen));
            bchg_m8(a0 + obAnim, 0);
            if (tst8(a0 + obRender) & 0x80) {
                move_w(D(0), 0xBB);                     /* sfx_Door */
                abi_QueueSound2();
            }
        }
        M68K.a[1] = S1_Ani_Spin;                        /* .animate */
        abi_AnimateSprite();
        spin_solid(a0, 128 / 2, 24 / 2);
    } else if (t == S1_Spin_Spinner) spin_spinner(a0);
    else jump_routine(t);
}

/* ---- Ball Hog ($1E): throws a bouncing cannonball ($20) on its throwing frame -------- */
enum { hog_launched = 0x32, cbal_time = 0x30 };

void obj_BallHog(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Hog_Index, obRoutine);
    if (t == S1_Hog_Main) {
        wr8_flags(a0 + obHeight, 38 / 2);
        wr8_flags(a0 + obWidth, 16 / 2);
        wr32_flags(a0 + obMap, S1_Map_Hog);
        wr16_flags(a0 + obGfx, 0x2302);                 /* ArtTile_Ball_Hog | Tile_Pal2 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obColType, 0x05);                /* col_24x36 | col_badnik */
        wr8_flags(a0 + obActWid, 24 / 2);
        abi_ObjectFall();
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (!flag(M68K_SR_N)) { s1_fix_fell_out(a0); return; }   /* .hide */
        add_m16(a0 + obY, lo_w(M68K.d[1]));
        wr16_flags(a0 + obVelY, 0);
        addi_m8(a0 + obRoutine, 2);
        s1_fix_fell_out(a0);                            /* MOD(fixbugs) */
        return;
    }
    if (t != S1_Hog_Action) { jump_routine(t); return; }
    M68K.a[1] = S1_Ani_Hog;
    abi_AnimateSprite();
    ccr_cmp(m68k_rd8(a0 + obFrame), 1, 8);
    if (!flag(M68K_SR_Z)) clr8(a0 + hog_launched);      /* .clearLaunchFlag */
    else if (!tst8(a0 + hog_launched)) {                /* .launchBall */
        wr8_flags(a0 + hog_launched, 1);
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x20);                 /* id_Cannonball */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr16_flags(a1 + obVelX, 0xFF00);
            wr16_flags(a1 + obVelY, 0);
            moveq(D(0), -4);
            if (btst(m68k_rd8(a0 + obStatus), 0)) { neg_w(D(0)); neg_m16(a1 + obVelX); }
            add_m16(a1 + obX, lo_w(M68K.d[0]));         /* .alignX */
            add_m16(a1 + obY, 12);
            wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
        }
    }
    abi_RememberState();                                /* .display */
}

void obj_Cannonball(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_CBal_Index, obRoutine);
    if (t == S1_CBal_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 14 / 2);
        wr32_flags(a0 + obMap, S1_Map_Hog);
        wr16_flags(a0 + obGfx, 0x2302);
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 3);
        wr8_flags(a0 + obColType, 0x87);                /* col_12x12 | col_hurt */
        wr8_flags(a0 + obActWid, 16 / 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        move_l(D(0), lo_w(M68K.d[0]) * 60u);            /* mulu.w #60,d0 */
        wr16_flags(a0 + cbal_time, M68K.d[0]);
        wr8_flags(a0 + obFrame, 4);
    } else if (t != S1_CBal_Bounce) { jump_routine(t); return; }
    abi_ObjectFall();
    if (!(tst16(a0 + obVelY) & 0x8000)) {
        abi_ObjFloorDist();
        tst_w(M68K.d[1]);
        if (flag(M68K_SR_N)) {                          /* bounced */
            add_m16(a0 + obY, lo_w(M68K.d[1]));
            wr16_flags(a0 + obVelY, 0xFD00);            /* -$300 */
            ccr_logic(lo_b(M68K.d[3]), 8);              /* tst.b d3: the floor's angle */
            if (!flag(M68K_SR_Z)) {
                if (flag(M68K_SR_N)) {                  /* .ascending */
                    if (!(tst16(a0 + obVelX) & 0x8000)) neg_m16(a0 + obVelX);
                } else if (tst16(a0 + obVelX) & 0x8000) neg_m16(a0 + obVelX);   /* .descending */
            }
        }
    }
    sub_m16(a0 + cbal_time, 1);                         /* CBal_ChkExplode */
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obID, 0x24);                     /* id_UnusedExplosion (UnusedOptimization = 0) */
        wr8_flags(a0 + obID, 0x3F);                     /* id_Explosion */
        wr8_flags(a0 + obRoutine, 0);
        obj_Explosion();                                /* bra.w Explosion */
        return;
    }
    subi_m8(a0 + obTimeFrame, 1);                       /* CBal_Animate */
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obTimeFrame, 6 - 1);
        bchg_m8(a0 + obFrame, 0);
    }
    if (!s1_fixbugs)                                    /* MOD(fixbugs) */
    abi_DisplaySprite();                                /* .display (FixBugs = 0) */
    move_w(D(0), m68k_rd16(S1_v_limitbtm2));
    add_w(D(0), 224);
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (flag(M68K_SR_C)) abi_DeleteObject();
    else if (s1_fixbugs) abi_DisplaySprite();
}

/* ---- Rotating junction ($66): a wheel that carries Sonic round when he pushes into its
 * opening; a switch reverses it ---------------------------------------------------------- */
enum { jun_unused = 0x30, jun_grabframe = 0x32, jun_direction = 0x34, jun_switchdown = 0x36,
       jun_switchid = 0x38 };

static void jun_rotate(uint32_t a0)                    /* Jun_Rotate */
{
    M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + jun_switchid));
    if (btst(m68k_rd8(M68K.a[2] + sext_w(M68K.d[0])), 0)) {
        if (!tst8(a0 + jun_switchdown)) {               /* just pressed: reverse */
            neg_m8(a0 + jun_direction);
            wr8_flags(a0 + jun_switchdown, 1);
        }
    } else clr8(a0 + jun_switchdown);                   /* .unpressed */
    subi_m8(a0 + obTimeFrame, 1);                       /* .rotateJunction */
    if (!flag(M68K_SR_N)) return;
    wr8_flags(a0 + obTimeFrame, 8 - 1);
    move_b(D(1), m68k_rd8(a0 + jun_direction));
    move_b(D(0), m68k_rd8(a0 + obFrame));
    add_b(D(0), M68K.d[1]);
    and_b(D(0), 0xF);
    wr8_flags(a0 + obFrame, M68K.d[0]);
}

static void jun_chg_pos(uint32_t a0)                   /* Jun_ChgPos: Sonic on the wheel's rim */
{
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obFrame));
    add_w(D(0), M68K.d[0]);
    M68K.a[2] = S1_Jun_ChgPos_xyOffset + sext_w(M68K.d[0]);
    move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + obX));
    wr16_flags(a1 + obX, M68K.d[0]);
    move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + obY));
    wr16_flags(a1 + obY, M68K.d[0]);
}

void obj_Junction(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Jun_Index, obRoutine);
    if (t == S1_Jun_Main) {
        addi_m8(a0 + obRoutine, 2);
        move_w(D(1), 2 - 1);
        M68K.a[1] = a0;
        bool first = true;
        do {
            if (!first) {                               /* .loop: the wheel's background */
                abi_FindFreeObj();
                if (!flag(M68K_SR_Z)) continue;         /* .next */
                uint32_t a1 = M68K.a[1];
                wr8_flags(a1 + obID, 0x66);             /* id_Junction */
                addi_m8(a1 + obRoutine, 4);
                wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                wr8_flags(a1 + obPriority, 3);
                wr8_flags(a1 + obFrame, 0x10);
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* .makeitem */
            wr32_flags(a1 + obMap, S1_Map_Jun);
            wr16_flags(a1 + obGfx, 0x4348);             /* ArtTile_SBZ_Junction | Tile_Pal3 */
            ori_m8(a1 + obRender, 4);
            wr8_flags(a1 + obActWid, 112 / 2);
        } while (dbf(1));
        wr8_flags(a0 + obActWid, 96 / 2);
        wr8_flags(a0 + obPriority, 4);
        wr16_flags(a0 + jun_unused, 60);
        wr8_flags(a0 + jun_direction, 1);
        wr8_flags(a0 + jun_switchid, m68k_rd8(a0 + obSubtype));
        t = S1_Jun_Action;
    }
    if (t == S1_Jun_Action) {
        jun_rotate(a0);
        if (tst8(a0 + obRender) & 0x80) {
            move_w(D(1), 74 / 2 + 0xB);                 /* + sonic_solid_width */
            move_w(D(2), M68K.d[1]);
            move_w(D(3), M68K.d[2]);
            add_w(D(3), 1);
            move_w(D(4), m68k_rd16(a0 + obX));
            abi_SolidObject();
            if (btst(m68k_rd8(a0 + obStatus), 5)) {     /* Sonic pushing it */
                uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
                moveq(D(1), 0xE);
                move_w(D(0), m68k_rd16(a1 + obX));
                cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
                if (!flag(M68K_SR_C)) moveq(D(1), 7);
                cmp_b(M68K.d[1], m68k_rd8(a0 + obFrame));   /* .chkSonicEnter: the opening there? */
                if (flag(M68K_SR_Z)) {
                    wr8_flags(a0 + jun_grabframe, M68K.d[1]);
                    addi_m8(a0 + obRoutine, 4);
                    wr8_flags(S1_f_playerctrl, 1);
                    wr8_flags(a1 + obAnim, 2);          /* id_Roll */
                    wr16_flags(a1 + obInertia, 0x800);
                    wr16_flags(a1 + obVelX, 0);
                    wr16_flags(a1 + obVelY, 0);
                    bclr_m8(a0 + obStatus, 5);
                    bclr_m8(a1 + obStatus, 5);
                    bset_m8(a1 + obStatus, 1);
                    move_w(D(2), m68k_rd16(a1 + obX));
                    move_w(D(3), m68k_rd16(a1 + obY));
                    jun_chg_pos(a0);
                    add_m16(a1 + obX, lo_w(M68K.d[2]));
                    add_m16(a1 + obY, lo_w(M68K.d[3]));
                    asr_m16(a1 + obX);                  /* halfway between */
                    asr_m16(a1 + obY);
                }
            }
        }
    } else if (t == S1_Jun_Inside) {
        move_b(D(0), m68k_rd8(a0 + obFrame));
        cmp_b(M68K.d[0], 4);
        bool check = flag(M68K_SR_Z);
        if (!check) { cmp_b(M68K.d[0], 7); check = flag(M68K_SR_Z); }
        if (check) {                                    /* .checkRelease: at an opening */
            cmp_b(M68K.d[0], m68k_rd8(a0 + jun_grabframe));
            if (!flag(M68K_SR_Z)) {
                uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
                wr16_flags(a1 + obVelX, 0);
                wr16_flags(a1 + obVelY, 0x800);
                cmp_b(M68K.d[0], 4);
                if (!flag(M68K_SR_Z)) {
                    wr16_flags(a1 + obVelX, 0x800);
                    wr16_flags(a1 + obVelY, 0x800);
                }
                clr8(S1_f_playerctrl);                  /* .release */
                subi_m8(a0 + obRoutine, 4);
            }
        }
        jun_rotate(a0);                                 /* .updateInside */
        jun_chg_pos(a0);
    } else if (t != S1_Jun_Display) { jump_routine(t); return; }
    abi_RememberState();                                /* Jun_Display */
}

/* ---- Running disc ($67): keeps Sonic running round it; a spot circles its rim ------- */
enum { disc_origY = 0x30, disc_origX = 0x32, disc_spot_distance = 0x34, disc_spot_speed = 0x36,
       disc_triggersize = 0x38, disc_attached = 0x3A, obPrevAni = 0x1D, sticktoconvex = 0x38 };

static void disc_move_sonic(uint32_t a0)               /* Disc_MoveSonic */
{
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + disc_triggersize));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), M68K.d[3]);
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), m68k_rd16(a0 + disc_origX));
    add_w(D(0), M68K.d[2]);
    cmp_w(M68K.d[0], M68K.d[3]);
    bool inside = flag(M68K_SR_C);
    if (inside) {
        move_w(D(1), m68k_rd16(a1 + obY));
        sub_w(D(1), m68k_rd16(a0 + disc_origY));
        add_w(D(1), M68K.d[2]);
        cmp_w(M68K.d[1], M68K.d[3]);
        inside = flag(M68K_SR_C);
    }
    if (!inside) {                                      /* Disc_DetachSonic */
        if (tst8(a0 + disc_attached)) { clr8(a1 + sticktoconvex); clr8(a0 + disc_attached); }
        return;
    }
    if (btst(m68k_rd8(a1 + obStatus), 1)) { clr8(a0 + disc_attached); return; }   /* in the air */
    if (!tst8(a0 + disc_attached)) {                    /* Disc_AttachSonic */
        wr8_flags(a0 + disc_attached, 1);
        if (!btst(m68k_rd8(a1 + obStatus), 2)) clr8(a1 + obAnim);
        bclr_m8(a1 + obStatus, 5);                      /* .stickToConvex */
        wr8_flags(a1 + obPrevAni, 1);                   /* id_Run */
        wr8_flags(a1 + sticktoconvex, 1);
    }
    move_w(D(0), m68k_rd16(a1 + obInertia));            /* .moveSonic: within $400-$F00 */
    if (tst16(a0 + disc_spot_speed) & 0x8000) {
        cmp_w(M68K.d[0], 0xFC00);
        if (gt()) { wr16_flags(a1 + obInertia, 0xFC00); return; }
        cmp_w(M68K.d[0], 0xF100);
        if (lt()) wr16_flags(a1 + obInertia, 0xF100);
    } else {
        cmp_w(M68K.d[0], 0x400);
        if (lt()) { wr16_flags(a1 + obInertia, 0x400); return; }
        cmp_w(M68K.d[0], 0xF00);
        if (gt()) wr16_flags(a1 + obInertia, 0xF00);
    }
}

void obj_RunningDisc(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Disc_Index, obRoutine);
    if (t == S1_Disc_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Disc);
        wr16_flags(a0 + obGfx, 0xC344);                 /* ArtTile_SBZ_Disc | Tile_Pal3 | Tile_Prio */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr16_flags(a0 + disc_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + disc_origY, m68k_rd16(a0 + obY));
        wr8_flags(a0 + disc_spot_distance, 0x18);
        wr8_flags(a0 + disc_triggersize, 0x48);
        move_b(D(1), m68k_rd8(a0 + obSubtype));
        and_b(D(1), 0x0F);
        if (!flag(M68K_SR_Z)) {                         /* the small disc */
            wr8_flags(a0 + disc_spot_distance, 0x10);
            wr8_flags(a0 + disc_triggersize, 0x38);
        }
        move_b(D(1), m68k_rd8(a0 + obSubtype));         /* .setupSmallDot */
        and_b(D(1), 0xF0);
        ext_w(D(1));
        uint32_t three = 3;
        asl_w_reg(D(1), three);
        wr16_flags(a0 + disc_spot_speed, M68K.d[1]);
        move_b(D(0), m68k_rd8(a0 + obStatus));
        {                                               /* ror.b #2,d0 */
            uint8_t v = lo_b(M68K.d[0]), r = (uint8_t)((v >> 2) | (v << 6));
            move_b(D(0), r);
            ccr_set(M68K_SR_C, (r & 0x80) != 0);
        }
        and_b(D(0), 0xC0);
        wr8_flags(a0 + obAngle, M68K.d[0]);
    } else if (t != S1_Disc_Action) { jump_routine(t); return; }
    disc_move_sonic(a0);
    move_w(D(0), m68k_rd16(a0 + disc_spot_speed));      /* Disc_MoveSpot */
    add_m16(a0 + obAngle, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    move_w(D(2), m68k_rd16(a0 + disc_origY));
    move_w(D(3), m68k_rd16(a0 + disc_origX));
    moveq(D(4), 0);
    move_b(D(4), m68k_rd8(a0 + disc_spot_distance));
    lsl_w(D(4), 8);
    move_l(D(5), M68K.d[4]);
    muls_w(D(4), (int16_t)lo_w(M68K.d[0]));
    swap_l(D(4));
    muls_w(D(5), (int16_t)lo_w(M68K.d[1]));
    swap_l(D(5));
    add_w(D(4), M68K.d[2]);
    add_w(D(5), M68K.d[3]);
    wr16_flags(a0 + obY, M68K.d[4]);
    wr16_flags(a0 + obX, M68K.d[5]);
    if (s1_out_of_range_pos(a0 + disc_origX)) abi_DeleteObject();   /* Disc_Display */
    else abi_DisplaySprite();
}

/* ---- Saws and pizza cutters ($6A): still, left-right, up-down; or ground saws that speed
 * in from the left / right when Sonic passes --------------------------------------------- */
enum { saw_origY = 0x38, saw_origX = 0x3A, saw_shot = 0x3D };

static void saw_spin(uint32_t a0)                      /* .animate / the shot saw's frames */
{
    subi_m8(a0 + obTimeFrame, 1);
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obTimeFrame, 3 - 1);
        bchg_m8(a0 + obFrame, 0);
    }
}

/* Types 3 / 4: false = .hide (addq.l #4,sp: no range check, no display this frame). */
static bool saw_speeding(uint32_t a0, bool from_left)
{
    if (tst8(a0 + saw_shot)) {                          /* shot: moving */
        abi_SpeedToPos();
        wr16_flags(a0 + saw_origX, m68k_rd16(a0 + obX));
        saw_spin(a0);
        return true;
    }
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    if (from_left) {
        sub_w(D(0), 192);
        if (flag(M68K_SR_C)) return false;
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (flag(M68K_SR_C)) return false;
    } else {
        add_w(D(0), 224);
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (!flag(M68K_SR_C)) return false;
    }
    move_w(D(0), m68k_rd16(S1_v_player + obY));
    sub_w(D(0), 128);
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (!flag(M68K_SR_C)) return true;                  /* Sonic too high */
    add_w(D(0), 128 * 2);
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (flag(M68K_SR_C)) return true;                   /* too low */
    wr8_flags(a0 + saw_shot, 1);
    wr16_flags(a0 + obVelX, from_left ? 0x600 : 0xFA00);
    wr8_flags(a0 + obColType, 0xA2);                    /* col_48x48_alt | col_hurt */
    wr8_flags(a0 + obFrame, 2);
    move_w(D(0), 0xB0);                                 /* sfx_Saw */
    abi_QueueSound2();
    return false;                                       /* falls into .hide */
}

void obj_Saws(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Saw_Index, obRoutine);
    if (t == S1_Saw_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Saw);
        wr16_flags(a0 + obGfx, 0x43B5);                 /* ArtTile_SBZ_Saw | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 64 / 2);
        wr16_flags(a0 + saw_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + saw_origY, m68k_rd16(a0 + obY));
        ccr_cmp(m68k_rd8(a0 + obSubtype), 3, 8);
        if (flag(M68K_SR_C)) wr8_flags(a0 + obColType, 0xA2);
    } else if (t != S1_Saw_Action) { jump_routine(t); return; }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Saw_Types + sext_w(M68K.d[0])));
    uint32_t ty = S1_Saw_Types + sext_w(M68K.d[1]);     /* jsr Saw_Types(pc,d1.w) */
    if (ty == S1_Saw_Type0_PizzaStationary) { }
    else if (ty == S1_Saw_Type1_PizzaLeftRight || ty == S1_Saw_Type2_PizzaUpDown) {
        bool lr = ty == S1_Saw_Type1_PizzaLeftRight;
        move_w(D(1), lr ? 0x60 : 0x30);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_oscillate + (lr ? 0xE : 6)));
        if (btst(m68k_rd8(a0 + obStatus), 0)) {
            neg_w(D(0));
            add_w(D(0), lr ? M68K.d[1] : 0x60 + 0x20);
        }
        move_w(D(1), m68k_rd16(a0 + (lr ? saw_origX : saw_origY)));   /* .setX / .setY */
        sub_w(D(1), M68K.d[0]);
        wr16_flags(a0 + (lr ? obX : obY), M68K.d[1]);
        saw_spin(a0);
        if (tst8(a0 + obRender) & 0x80) {               /* .sound */
            bool buzz;
            if (lr) {
                move_w(D(0), m68k_rd16(S1_v_framecount));
                and_w(D(0), 0xF);
                buzz = flag(M68K_SR_Z);
            } else {
                move_b(D(0), m68k_rd8(S1_v_oscillate + 6));
                cmp_b(M68K.d[0], 0x18);
                buzz = flag(M68K_SR_Z);
            }
            if (buzz) {
                move_w(D(0), 0xB0);                     /* sfx_Saw */
                abi_QueueSound2();
            }
        }
    } else if (ty == S1_Saw_Type3_SpeedingFromLeft || ty == S1_Saw_Type4_SpeedingFromRight) {
        if (!saw_speeding(a0, ty == S1_Saw_Type3_SpeedingFromLeft)) {   /* .hide */
            if (s1_fixbugs && s1_out_of_range_pos(a0 + saw_origX)) abi_DeleteObject();   /* MOD(fixbugs) */
            return;
        }
    }
    else call_routine(ty);
    if (s1_out_of_range_pos(a0 + saw_origX)) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Spin platform conveyor ($6F): spinning platforms running round SpinC_Data's loops,
 * spawned as a group (the LZ conveyor's movement, LCon_ChangeDir) ------------------------ */
enum { spinc_groupid = 0x2F, spinc_baseX = 0x30, spinc_nextX = 0x34, spinc_nextY = 0x36,
       spinc_posindex = 0x38, spinc_count = 0x39, spinc_increment = 0x3A, spinc_reversed = 0x3B,
       spinc_targetdata = 0x3C };

static void spinc_targets(uint32_t a0, uint32_t data, bool init)  /* the next corner from d1 */
{
    wr16_flags(a0 + spinc_nextX, m68k_rd16(data + sext_w(M68K.d[1])));
    wr16_flags(a0 + spinc_nextY, m68k_rd16(data + 2 + sext_w(M68K.d[1])));
    if (init && s1_fixbugs) {                           /* MOD(fixbugs): still before corner 4 */
        wr8_flags(a0 + obAnim, 1);
        cmp_w(M68K.d[1], 4 * 2);
        if (lo_w(M68K.d[1]) >= 4 * 2) wr8_flags(a0 + obAnim, 0);
        s1_lcon_change_dir(a0);
        return;
    }
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obAnim, 1);     /* corner 0: spin */
    cmp_w(M68K.d[1], 4 * 2);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obAnim, 0);     /* corner 2: stop */
    s1_lcon_change_dir(a0);
}

static void spinc_update(uint32_t a0)                  /* SpinC_Platform_Update */
{
    move_w(D(0), m68k_rd16(a0 + obX));
    cmp_w(M68K.d[0], m68k_rd16(a0 + spinc_nextX));
    if (flag(M68K_SR_Z)) {
        move_w(D(0), m68k_rd16(a0 + obY));
        cmp_w(M68K.d[0], m68k_rd16(a0 + spinc_nextY));
        if (flag(M68K_SR_Z)) {                          /* at the corner: the next one */
            s1_lcon_next_index(a0);
            wr8_flags(a0 + spinc_posindex, M68K.d[1]);  /* .getNextTarget */
            M68K.a[1] = m68k_rd32(a0 + spinc_targetdata);
            spinc_targets(a0, M68K.a[1], false);
        }
    }
    abi_SpeedToPos();                                   /* .updatePos */
}

static void spinc_solid(uint32_t a0)                   /* SpinC_Solid */
{
    M68K.a[1] = S1_Ani_SpinConvey;
    abi_AnimateSprite();
    if (!tst8(a0 + obFrame)) {
        uint16_t x = m68k_rd16(a0 + obX);               /* move.w obX(a0),-(sp) */
        spinc_update(a0);
        move_w(D(1), 32 / 2 + 0xB);
        move_w(D(2), 14 / 2);
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        move_w(D(4), x);
        abi_SolidObject();
        return;
    }
    if (btst(m68k_rd8(a0 + obStatus), 3)) { drop_sonic(a0); clr8(a0 + ob2ndRout); }   /* .spinning */
    spinc_update(a0);
}

/* false: the spawner's addq.l #4,sp (out of SpinConvey at once). */
static bool spinc_act(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_SpinC_Index, obRoutine);  /* jsr */
    if (t == S1_SpinC_Solid) { spinc_solid(a0); return true; }
    if (t != S1_SpinC_Main) { call_routine(t); return true; }
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    if (flag(M68K_SR_N)) {                              /* SpinC_Main_Spawner */
        wr8_flags(a0 + spinc_groupid, M68K.d[0]);
        and_w(D(0), 0x7F);
        M68K.a[2] = sext_w(S1_v_obj63 & 0xFFFF);
        if (bset_m8(M68K.a[2] + sext_w(M68K.d[0]), 0)) {   /* the group is there already */
            abi_DeleteObject();                         /* FixBugs = 0: back into SpinConvey */
            return !s1_fixbugs;                         /* MOD(fixbugs): addq.l #4,sp */
        }
        add_w(D(0), M68K.d[0]);                         /* .spawn */
        and_w(D(0), 0x1E);
        add_w(D(0), S1_ObjPosSBZPlatform_Index - S1_ObjPos_Index);
        M68K.a[2] = S1_ObjPos_Index;
        M68K.a[2] += sext_w(m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
        move_w(D(1), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        M68K.a[1] = a0;
        bool first = true;
        do {
            if (!first) {                               /* .loopMakePlatforms (FixBugs = 0) */
                if (s1_fixbugs) abi_FindNextFreeObj(); else   /* MOD(fixbugs) */
                abi_FindFreeObj();
                if (!flag(M68K_SR_Z)) continue;
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* .makePlatform */
            wr8_flags(a1 + obID, 0x6F);                 /* id_SpinConvey */
            wr16_flags(a1 + obX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr16_flags(a1 + obY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            move_w(D(0), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr8_flags(a1 + obSubtype, M68K.d[0]);
        } while (dbf(1));
        return false;
    }
    addi_m8(a0 + obRoutine, 2);                         /* a platform */
    wr32_flags(a0 + obMap, S1_Map_Spin);
    wr16_flags(a0 + obGfx, 0x04DF);                     /* ArtTile_SBZ_Spinning_Platform */
    wr8_flags(a0 + obActWid, 32 / 2);
    ori_m8(a0 + obRender, 4);
    wr8_flags(a0 + obPriority, 4);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    move_w(D(1), M68K.d[0]);
    lsr_w(D(0), 3);
    and_w(D(0), 0x1E);
    M68K.a[2] = S1_SpinC_Data;
    M68K.a[2] += sext_w(m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
    wr16_flags(a0 + spinc_posindex, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;   /* and the count */
    wr16_flags(a0 + spinc_baseX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
    wr32_flags(a0 + spinc_targetdata, M68K.a[2]);
    and_w(D(1), 0xF);
    lsl_w(D(1), 2);
    wr8_flags(a0 + spinc_posindex, M68K.d[1]);
    wr8_flags(a0 + spinc_increment, 4);
    if (tst8(S1_f_conveyrev)) {                         /* reversed: the other way round */
        wr8_flags(a0 + spinc_reversed, 1);
        neg_m8(a0 + spinc_increment);
        s1_lcon_next_index(a0);
        wr8_flags(a0 + spinc_posindex, M68K.d[1]);      /* .setTargetIndex */
    }
    spinc_targets(a0, M68K.a[2], true);                 /* .finishPlatform (FixBugs = 0) */
    spinc_solid(a0);
    return true;
}

void obj_SpinConvey(void)
{
    uint32_t a0 = M68K.a[0];
    if (!spinc_act(a0)) return;
    if (!s1_out_of_range_pos(a0 + spinc_baseX)) { abi_DisplaySprite(); return; }
    ccr_cmp(m68k_rd8(S1_v_act), 2, 8);                  /* .outOfRange: act 3 (SBZ 3) */
    if (flag(M68K_SR_Z)) {
        cmp_w(M68K.d[0], 0xFF80);
        if (!flag(M68K_SR_C)) { abi_DisplaySprite(); return; }   /* just left of the screen */
    }
    move_b(D(0), m68k_rd8(a0 + spinc_groupid));         /* .despawn */
    if (flag(M68K_SR_N)) {
        and_w(D(0), 0x7F);
        M68K.a[2] = sext_w(S1_v_obj63 & 0xFFFF);
        bclr_m8(M68K.a[2] + sext_w(M68K.d[0]), 0);
    }
    abi_DeleteObject();                                 /* .delete */
}

/* ---- Teleporter ($72): rolls Sonic up, then through its tube's bends to the exit ----- */
enum { tele_time = 0x2E, tele_prebump = 0x32, tele_targetX = 0x36, tele_targetY = 0x38,
       tele_current = 0x3A, tele_entries = 0x3B, tele_dataptr = 0x3C };

/* divs.w Dn,Dm (no zero divisor here); on overflow, as the oracle (Musashi), only V is set
 * and Dm is left alone (scroll.c's divs_w). */
static void divs_reg(uint32_t *d, uint16_t s)
{
    int32_t n = (int32_t)*d;
    int32_t q = n / (int16_t)s, r = n % (int16_t)s;
    if (q != (int16_t)q) { ccr_set(M68K_SR_V, true); return; }
    *d = (uint32_t)(uint16_t)q | (uint32_t)r << 16;
    ccr_logic((uint32_t)q, 16);
}

static void tele_next_direction(uint32_t a0)           /* Tele_NextDirection (a1: Sonic) */
{
    uint32_t a1 = M68K.a[1];
    moveq(D(0), 0);
    move_w(D(2), 0x1000);
    move_w(D(0), m68k_rd16(a0 + tele_targetX));
    sub_w(D(0), m68k_rd16(a1 + obX));
    if (lt()) { neg_w(D(0)); neg_w(D(2)); }
    moveq(D(1), 0);                                     /* .getYDirection */
    move_w(D(3), 0x1000);
    move_w(D(1), m68k_rd16(a0 + tele_targetY));
    sub_w(D(1), m68k_rd16(a1 + obY));
    if (lt()) { neg_w(D(1)); neg_w(D(3)); }
    cmp_w(M68K.d[1], M68K.d[0]);                        /* .checkHorizOrVert */
    bool vert = !flag(M68K_SR_C);
    uint32_t *lng = vert ? D(1) : D(0), *oth = vert ? D(0) : D(1);
    uint32_t *step = vert ? D(3) : D(2);
    uint32_t tl = vert ? tele_targetY : tele_targetX, to = vert ? tele_targetX : tele_targetY;
    unsigned pl = vert ? obY : obX, po = vert ? obX : obY;
    moveq(lng, 0);                                      /* the longer axis at $10 px a frame */
    move_w(lng, m68k_rd16(a0 + tl));
    sub_w(lng, m68k_rd16(a1 + pl));
    swap_l(lng);
    divs_reg(lng, lo_w(*step));
    moveq(oth, 0);
    move_w(oth, m68k_rd16(a0 + to));
    sub_w(oth, m68k_rd16(a1 + po));
    if (!flag(M68K_SR_Z)) {
        swap_l(oth);
        divs_reg(oth, lo_w(*lng));
    }
    wr16_flags(a1 + (po == obX ? obVelX : obVelY), *oth);   /* .setSpeeds */
    wr16_flags(a1 + (pl == obX ? obVelX : obVelY), *step);
    tst_w(*lng);
    if (flag(M68K_SR_N)) neg_w(lng);
    wr16_flags(a0 + tele_time, *lng);                   /* .setTravelTime */
}

/* false: Tele_Teleporting's addq.l #4,sp (no range check while teleporting). */
static bool tele_act(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Tele_Index, obRoutine);   /* jsr */
    if (t == S1_Tele_Main) {
        addi_m8(a0 + obRoutine, 2);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        add_w(D(0), M68K.d[0]);
        and_w(D(0), 0x1E);
        M68K.a[2] = S1_Tele_Data;
        M68K.a[2] += sext_w(m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
        wr16_flags(a0 + tele_current, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;   /* and the entries */
        wr32_flags(a0 + tele_dataptr, M68K.a[2]);
        wr16_flags(a0 + tele_targetX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr16_flags(a0 + tele_targetY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        t = S1_Tele_Action;
    }
    if (t == S1_Tele_Action) {
        uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (btst(m68k_rd8(a0 + obStatus), 0)) add_w(D(0), 15);
        cmp_w(M68K.d[0], 16);                           /* .chkX */
        if (!flag(M68K_SR_C)) return true;
        move_w(D(1), m68k_rd16(a1 + obY));
        sub_w(D(1), m68k_rd16(a0 + obY));
        add_w(D(1), 32);
        cmp_w(M68K.d[1], 32 * 2);
        if (!flag(M68K_SR_C)) return true;
        if (s1_fixbugs && m68k_rd16(S1_v_debuguse)) return true;   /* MOD(fixbugs) */
        if (tst8(S1_f_playerctrl)) return true;
        ccr_cmp(m68k_rd8(a0 + obSubtype), 7, 8);
        if (flag(M68K_SR_Z)) {                          /* the last one needs 50 rings */
            ccr_cmp(m68k_rd16(S1_v_rings), 50, 16);
            if (flag(M68K_SR_C)) return true;
        }
        addi_m8(a0 + obRoutine, 2);                     /* .activateTeleporter */
        wr8_flags(S1_f_playerctrl, 0x81);
        wr8_flags(a1 + obAnim, 2);                      /* id_Roll */
        wr16_flags(a1 + obInertia, 0x800);
        wr16_flags(a1 + obVelX, 0);
        wr16_flags(a1 + obVelY, 0);
        bclr_m8(a0 + obStatus, 5);
        bclr_m8(a1 + obStatus, 5);
        bset_m8(a1 + obStatus, 1);
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        clr8(a0 + tele_prebump);
        move_w(D(0), 0xBE);                             /* sfx_Roll */
        abi_QueueSound2();
    } else if (t == S1_Tele_PreBump) {
        uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        move_b(D(0), m68k_rd8(a0 + tele_prebump));
        addi_m8(a0 + tele_prebump, 2);
        abi_CalcSine();
        asr_w(D(0), 5);
        move_w(D(2), m68k_rd16(a0 + obY));
        sub_w(D(2), M68K.d[0]);
        wr16_flags(a1 + obY, M68K.d[2]);
        ccr_cmp(m68k_rd8(a0 + tele_prebump), 0x80, 8);
        if (!flag(M68K_SR_Z)) return true;
        tele_next_direction(a0);
        addi_m8(a0 + obRoutine, 2);
        move_w(D(0), 0xBC);                             /* sfx_Teleport */
        abi_QueueSound2();
    } else if (t == S1_Tele_Teleporting) {
        uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        subi_m8(a0 + tele_time, 1);
        if (!flag(M68K_SR_N)) {                         /* .continueInTube */
            move_l(D(2), m68k_rd32(a1 + obX));
            move_l(D(3), m68k_rd32(a1 + obY));
            move_w(D(0), m68k_rd16(a1 + obVelX));
            ext_l(D(0));
            asl_l(D(0), 8);
            add_l(D(2), M68K.d[0]);
            move_w(D(0), m68k_rd16(a1 + obVelY));
            ext_l(D(0));
            asl_l(D(0), 8);
            add_l(D(3), M68K.d[0]);
            wr32_flags(a1 + obX, M68K.d[2]);
            wr32_flags(a1 + obY, M68K.d[3]);
            return false;
        }
        wr16_flags(a1 + obX, m68k_rd16(a0 + tele_targetX));   /* .targetReached */
        wr16_flags(a1 + obY, m68k_rd16(a0 + tele_targetY));
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + tele_current));
        add_b(D(1), 4);
        cmp_b(M68K.d[1], m68k_rd8(a0 + tele_entries));
        if (flag(M68K_SR_C)) {                          /* .nextTubeBend */
            wr8_flags(a0 + tele_current, M68K.d[1]);
            M68K.a[2] = m68k_rd32(a0 + tele_dataptr);
            wr16_flags(a0 + tele_targetX, m68k_rd16(M68K.a[2] + sext_w(M68K.d[1])));
            wr16_flags(a0 + tele_targetY, m68k_rd16(M68K.a[2] + 2 + sext_w(M68K.d[1])));
            tele_next_direction(a0);
            return false;
        }
        moveq(D(1), 0);                                 /* .exitTeleporter */
        uint16_t y = (uint16_t)(m68k_rd16(a1 + obY) & 0x7FF);
        m68k_wr16(a1 + obY, y); ccr_logic(y, 16);
        clr8(a0 + obRoutine);
        clr8(S1_f_playerctrl);
        wr16_flags(a1 + obVelX, 0);
        wr16_flags(a1 + obVelY, 0x200);
        return false;
    } else call_routine(t);
    return true;
}

void obj_Teleport(void)
{
    uint32_t a0 = M68K.a[0];
    if (!tele_act(a0)) return;
    if (s1_out_of_range(a0)) abi_DeleteObject();
}

/* ---- SBZ 2's ending: Eggman ($82) leaps onto his switch, the floor ($83) crumbles
 * block by block into FZ ---------------------------------------------------------------- */
enum { segg_parent = 0x34, segg_timer = 0x3C, segg_cmd = 0x28, ffloor_list = 0x30,
       ffloor_count = 0x1A, obBossHits = 0x21 };
enum { CMD_SW = 0x5357, CMD_GO = 0x474F };              /* "SW", "GO" */

static void segg_eggman(uint32_t a0)                   /* SEgg_Eggman */
{
    uint32_t t = s1_routine_target(S1_SEgg_EggIndex, ob2ndRout);   /* jsr */
    if (t == S1_SEgg_ChkSonic) {
        move_w(D(0), m68k_rd16(a0 + obX));
        sub_w(D(0), m68k_rd16(S1_v_player + obX));
        cmp_w(M68K.d[0], 128);
        if (flag(M68K_SR_C)) {                          /* Sonic close */
            addi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + segg_timer, 180);
            wr8_flags(a0 + obAnim, 1);
        }
    } else if (t == S1_SEgg_PreLeap) {
        sub_m16(a0 + segg_timer, 1);
        if (flag(M68K_SR_Z)) {
            addi_m8(a0 + ob2ndRout, 2);
            wr8_flags(a0 + obAnim, 2);
            add_m16(a0 + obY, 4);
            wr16_flags(a0 + segg_timer, 15);
        }
    } else if (t == S1_SEgg_Leap) {
        sub_m16(a0 + segg_timer, 1);
        if (!gt()) {
            if (flag(M68K_SR_Z)) {                      /* the leap */
                wr16_flags(a0 + obVelX, 0xFF04);        /* -$FC */
                wr16_flags(a0 + obVelY, 0xFC40);        /* -$3C0 */
            }
            ccr_cmp(m68k_rd16(a0 + obX), 0x2050 + 0xE2, 16);   /* .checkLeap */
            if (!gt()) clr16(a0 + obVelX);
            add_m16(a0 + obVelY, 0x24);                 /* .applyGravity */
            if (!(tst16(a0 + obVelY) & 0x8000)) {
                ccr_cmp(m68k_rd16(a0 + obY), 0x510 + 0x85, 16);
                if (!flag(M68K_SR_C)) {                 /* on the switch */
                    wr16_flags(a0 + segg_cmd, CMD_SW);
                    ccr_cmp(m68k_rd16(a0 + obY), 0x510 + 0x8B, 16);
                    if (!flag(M68K_SR_C)) {
                        wr16_flags(a0 + obY, 0x510 + 0x8B);
                        clr16(a0 + obVelY);
                    }
                }
            }
            move_w(D(0), m68k_rd16(a0 + obVelX));       /* .findBlocks: landed? */
            move_w(D(0), lo_w(M68K.d[0]) | m68k_rd16(a0 + obVelY));
            if (flag(M68K_SR_Z)) {
                M68K.a[1] = sext_w(FIX(0xD800u - 0x40, 0xD000u));   /* v_objspace (FixBugs = 0; MOD(fixbugs)) */
                moveq(D(0), FIX((0xF000 - 0xD800) / 0x40 - 1, (0x2000 - 0x40) / 0x40 / 2 - 1));
                moveq(D(1), 0x40);
                bool found;
                do {                                    /* .findLoop: dbeq */
                    M68K.a[1] += sext_w(M68K.d[1]);
                    ccr_cmp(m68k_rd8(M68K.a[1] + obID), 0x83, 8);   /* id_FalseFloor */
                    found = flag(M68K_SR_Z);
                } while (!found && dbf(0));
                if (found) {
                    wr16_flags(M68K.a[1] + segg_cmd, CMD_GO);
                    addi_m8(a0 + ob2ndRout, 2);
                    wr8_flags(a0 + obAnim, 1);
                }
            }
        }
    } else if (t != S1_SEgg_Move) { call_routine(t); goto anim; }
    abi_SpeedToPos();                                   /* SEgg_Move */
anim:
    M68K.a[1] = S1_Ani_SEgg;
    abi_AnimateSprite();
    abi_DisplaySprite();
}

void obj_ScrapEggman(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_SEgg_Index, obRoutine);
    if (t == S1_SEgg_Main) {
        M68K.a[2] = S1_SEgg_ObjData;
        wr16_flags(a0 + obX, 0x2050 + 0x110);
        wr16_flags(a0 + obY, 0x510 + 0x94);
        wr8_flags(a0 + obColType, 0x0F);                /* col_48x48 | col_boss */
        wr8_flags(a0 + obBossHits, 16);
        bclr_m8(a0 + obStatus, 0);
        clr8(a0 + ob2ndRout);
        wr8_flags(a0 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obPriority, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a0 + obMap, S1_Map_SEgg);
        wr16_flags(a0 + obGfx, 0x0400);                 /* ArtTile_Eggman */
        wr8_flags(a0 + obRender, 4);
        bset_m8(a0 + obRender, 7);
        wr8_flags(a0 + obActWid, 64 / 2);
        abi_FindNextFreeObj();
        if (flag(M68K_SR_Z)) {                          /* the switch */
            uint32_t a1 = M68K.a[1];
            wr32_flags(a1 + segg_parent, a0);
            wr8_flags(a1 + obID, 0x82);                 /* id_ScrapEggman */
            wr16_flags(a1 + obX, 0x2050 + 0xE0);
            wr16_flags(a1 + obY, 0x510 + 0xAC);
            clr8(a0 + ob2ndRout);
            wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            wr8_flags(a1 + obAnim, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            wr8_flags(a1 + obPriority, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            wr32_flags(a1 + obMap, S1_Map_But);
            wr16_flags(a1 + obGfx, 0x04A4);             /* ArtTile_Eggman_Button */
            wr8_flags(a1 + obRender, 4);
            bset_m8(a1 + obRender, 7);
            wr8_flags(a1 + obActWid, 32 / 2);
            wr8_flags(a1 + obFrame, 0);
        }
        segg_eggman(a0);
    } else if (t == S1_SEgg_Eggman) segg_eggman(a0);
    else if (t == S1_SEgg_Switch) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + ob2ndRout));
        move_w(D(0), m68k_rd16(S1_SEgg_SwIndex + sext_w(M68K.d[0])));
        uint32_t s = (S1_SEgg_SwIndex + sext_w(lo_w(M68K.d[0]))) & 0xFFFFFF;   /* jmp */
        if (s == S1_SEgg_SwChk) {
            uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + segg_parent);
            ccr_cmp(m68k_rd16(a1 + segg_cmd), CMD_SW, 16);
            if (flag(M68K_SR_Z)) {
                wr8_flags(a0 + obFrame, 1);
                addi_m8(a0 + ob2ndRout, 2);
            }
        } else if (s != S1_SEgg_SwDisplay) { jump_routine(s); return; }
        abi_DisplaySprite();
    } else jump_routine(t);
}

static void ffloor_solid(uint32_t a0)                  /* FFloor_Solid: narrower as blocks go */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + ffloor_count));
    ccr_sub(0, lo_b(M68K.d[0]), 8);                     /* neg.b d0 */
    M68K.d[0] = set_b(M68K.d[0], (uint8_t)(0u - lo_b(M68K.d[0])));
    ext_w(D(0));
    add_w(D(0), 8);
    {
        uint32_t four = 4;
        asl_w_reg(D(0), four);
    }
    move_w(D(4), 0x2050 + 0xB0);
    sub_w(D(4), M68K.d[0]);
    wr8_flags(a0 + obActWid, M68K.d[0]);
    wr16_flags(a0 + obX, M68K.d[4]);
    moveq(D(1), 0xB);                                   /* sonic_solid_width */
    add_w(D(1), M68K.d[0]);
    moveq(D(2), 16);
    moveq(D(3), 17);
    abi_SolidObject();
}

void obj_FalseFloor(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_FFloor_Index, obRoutine);
    if (t == S1_FFloor_Main) {
        wr16_flags(a0 + obX, 0x2050 + 0x30);
        wr16_flags(a0 + obY, 0x510 + 0xC0);
        wr8_flags(a0 + obActWid, 256 / 2);
        wr8_flags(a0 + obHeight, 32 / 2);
        wr8_flags(a0 + obRender, 4);
        bset_m8(a0 + obRender, 7);
        moveq(D(4), 0);
        move_w(D(5), 0x2050 - 0x40);
        moveq(D(6), 7);
        M68K.a[2] = a0 + ffloor_list;
        do {                                            /* FFloor_MakeBlock */
            abi_FindFreeObj();
            if (!flag(M68K_SR_Z)) break;
            uint32_t a1 = M68K.a[1];
            wr16_flags(M68K.a[2], a1); M68K.a[2] += 2;
            wr8_flags(a1 + obID, 0x83);
            wr32_flags(a1 + obMap, S1_Map_FFloor);
            wr16_flags(a1 + obGfx, 0x4518);             /* ArtTile_Eggman_Trap_Floor | Tile_Pal3 */
            wr8_flags(a1 + obRender, 4);
            wr8_flags(a1 + obActWid, 32 / 2);
            wr8_flags(a1 + obHeight, 32 / 2);
            wr8_flags(a1 + obPriority, 3);
            wr16_flags(a1 + obX, M68K.d[5]);
            wr16_flags(a1 + obY, 0x510 + 0xC0);
            add_w(D(5), 0x20);
            wr8_flags(a1 + obRoutine, 8);
        } while (dbf(6));
        addi_m8(a0 + obRoutine, 2);                     /* FFloor_ExitMake */
    } else if (t == S1_FFloor_ChkBreak) {
        ccr_cmp(m68k_rd16(a0 + segg_cmd), CMD_GO, 16);
        if (flag(M68K_SR_Z)) {
            clr8(a0 + ffloor_count);
            addi_m8(a0 + obRoutine, 2);
        }
        ffloor_solid(a0);
    } else if (t == S1_FFloor_Break) {
        uint8_t v = m68k_rd8(a0 + obTimeFrame);         /* subi.b #$E,obTimeFrame(a0) */
        ccr_sub(v, 0xE, 8);
        m68k_wr8(a0 + obTimeFrame, (uint8_t)(v - 0xE));
        if (flag(M68K_SR_C)) {                          /* the next block breaks */
            moveq(D(0), -1);
            move_b(D(0), m68k_rd8(a0 + ffloor_count));
            ext_w(D(0));
            add_w(D(0), M68K.d[0]);
            move_w(D(0), m68k_rd16(a0 + ffloor_list + sext_w(M68K.d[0])));
            uint32_t a1 = M68K.a[1] = M68K.d[0];
            wr16_flags(a1 + segg_cmd, CMD_GO);
            addi_m8(a0 + ffloor_count, 1);
            ccr_cmp(m68k_rd8(a0 + ffloor_count), 8, 8);
            if (flag(M68K_SR_Z)) t = S1_FFloor_AllGone;
        }
        if (t == S1_FFloor_Break) ffloor_solid(a0);     /* .exit */
    } else if (t == S1_FFloor_Block) {
        ccr_cmp(m68k_rd16(a0 + segg_cmd), CMD_GO, 16);
        if (!flag(M68K_SR_Z)) { abi_DisplaySprite(); return; }
        M68K.a[4] = S1_FFloor_FragSpeed;                /* FFloor_BlockBreak */
        M68K.a[5] = S1_FFloor_FragPos;
        moveq(D(4), 1);
        moveq(D(1), 3);
        moveq(D(2), 0x38);                              /* gravity (unused) */
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr8_flags(a0 + obHeight, 16 / 2);
        M68K.a[1] = a0;
        bool first = true;
        do {
            if (!first) {                               /* FFloor_LoopFrag */
                abi_FindNextFreeObj();
                if (!flag(M68K_SR_Z)) break;
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* FFloor_MakeFrag */
            M68K.a[2] = a0;
            M68K.a[3] = a1;
            moveq(D(3), 4 - 1);
            do {
                for (int i = 0; i < 4; i++) {
                    uint32_t v = m68k_rd32(M68K.a[2]); M68K.a[2] += 4;
                    m68k_wr32(M68K.a[3], v); M68K.a[3] += 4;
                    ccr_logic(v, 32);
                }
            } while (dbf(3));
            wr16_flags(a1 + obVelY, m68k_rd16(M68K.a[4])); M68K.a[4] += 2;
            move_w(D(3), m68k_rd16(M68K.a[5])); M68K.a[5] += 2;
            add_m16(a1 + obX, lo_w(M68K.d[3]));
            move_w(D(3), m68k_rd16(M68K.a[5])); M68K.a[5] += 2;
            add_m16(a1 + obY, lo_w(M68K.d[3]));
            wr8_flags(a1 + obFrame, M68K.d[4]);
            add_w(D(4), 1);
        } while (dbf(1));
        move_w(D(0), 0xCB);                             /* FFloor_BreakSnd: sfx_WallSmash */
        abi_QueueSound2();
        abi_DisplaySprite();
        return;
    } else if (t == S1_FFloor_Frag) {
        if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
        abi_ObjectFall();
        abi_DisplaySprite();
        return;
    } else if (t != S1_FFloor_AllGone) { jump_routine(t); return; }
    if (t == S1_FFloor_AllGone) {
        bclr_m8(a0 + obStatus, 3);
        bclr_m8(S1_v_player + obStatus, 3);
        abi_DeleteObject();                             /* FalseFloor_Delete */
    }
}
