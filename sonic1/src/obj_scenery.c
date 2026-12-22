/*
 * obj_scenery.c - Green Hill's still objects (s1disasm: _incObj/1C GHZ, SYZ Scenery.asm,
 * 3B GHZ Purple Rock.asm, 49 GHZ Waterfall Sound.asm, 44 GHZ Edge Walls.asm with
 * sub SolidWall.asm; FixBugs = 0): scenery sprites ($1C), the purple rock ($3B, solid),
 * the waterfall's sound ($49, no sprite), the edge walls ($44, solid sideways).
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obVelX = 0x10,
    obVelY = 0x12, obInertia = 0x14, obHeight = 0x16, obPriority = 0x18, obActWid = 0x19,
    obFrame = 0x1A, obAnim = 0x1C, obColType = 0x20, obStatus = 0x22, obRoutine = 0x24,
    obSubtype = 0x28,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void addq_routine(uint32_t a0) { addi_m8(a0 + obRoutine, 2); }

/* out_of_range.w DeleteObject; then (FixBugs = 0) the object has displayed before. */
static void delete_if_out_of_range(uint32_t a0)
{
    if (s1_out_of_range(a0)) abi_DeleteObject();
}

/* ---- Scenery (object $1C) ------------------------------------------------------------- */
void obj_Scenery(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Scen_Index, obRoutine);
    if (t == S1_Scen_Main) {
        addq_routine(a0);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        M68K.d[0] = (uint32_t)lo_w(M68K.d[0]) * 10u;    /* mulu.w #$A,d0 */
        ccr_logic(M68K.d[0], 32);
        uint32_t a1 = S1_Scen_Values + sext_w(M68K.d[0]);
        wr32_flags(a0 + obMap, m68k_rd32(a1)); a1 += 4;
        wr16_flags(a0 + obGfx, m68k_rd16(a1)); a1 += 2;
        ori_m8(a0 + obRender, 4);                       /* sprite_cam_field */
        wr8_flags(a0 + obFrame, m68k_rd8(a1)); a1 += 1;
        wr8_flags(a0 + obActWid, m68k_rd8(a1)); a1 += 1;
        wr8_flags(a0 + obPriority, m68k_rd8(a1)); a1 += 1;
        wr8_flags(a0 + obColType, m68k_rd8(a1)); a1 += 1;
        M68K.a[1] = a1;
        t = S1_Scen_ChkDel;
    }
    if (t == S1_Scen_ChkDel) {
        if (s1_out_of_range(a0)) abi_DeleteObject();
        else abi_DisplaySprite();
    } else jump_routine(t);
}

/* ---- PurpleRock (object $3B) ---------------------------------------------------------- */
void obj_PurpleRock(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Rock_Index, obRoutine);
    if (t == S1_Rock_Main) {
        addq_routine(a0);
        wr32_flags(a0 + obMap, S1_Map_PRock);
        wr16_flags(a0 + obGfx, 0x63D0);                 /* ArtTile_GHZ_Purple_Rock | Tile_Pal4 */
        wr8_flags(a0 + obRender, 4);
        if (s1_fixbugs) {                               /* MOD(fixbugs): 48 px, 38 in demos */
            moveq(D(0), 48 / 2);
            if (m68k_rd16(S1_f_demo)) moveq(D(0), 38 / 2);
            wr8_flags(a0 + obActWid, M68K.d[0]);
        } else
        wr8_flags(a0 + obActWid, 38 / 2);               /* FixBugs = 0: too narrow */
        wr8_flags(a0 + obPriority, 4);
        t = S1_Rock_Solid;
    }
    if (t == S1_Rock_Solid) {
        move_w(D(1), 32 / 2 + 0x0B);                    /* + sonic_solid_width */
        move_w(D(2), 32 / 2);
        move_w(D(3), 32 / 2);
        move_w(D(4), m68k_rd16(a0 + obX));
        abi_SolidObject();
        s1_display_chkdel(s1_out_of_range, a0);         /* MOD(fixbugs) */
    } else jump_routine(t);
}

/* ---- WaterSound (object $49): the waterfall's sound every 64 frames --------------------- */
void obj_WaterSound(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_WSnd_Index, obRoutine);
    if (t == S1_WSnd_Main) {
        addq_routine(a0);
        wr8_flags(a0 + obRender, 4);
        t = S1_WSnd_PlaySnd;
    }
    if (t == S1_WSnd_PlaySnd) {
        move_b(D(0), m68k_rd8(S1_v_vblank_byte));
        and_b(D(0), 0x3F);
        if (flag(M68K_SR_Z)) {
            move_w(D(0), 0xD0);                         /* sfx_Waterfall */
            abi_QueueSound2();
        }
        delete_if_out_of_range(a0);
    } else jump_routine(t);
}

/* ---- EdgeWalls (object $44) ----------------------------------------------------------- */
/* EdgeWall_ChkCollision: d1 = half width, d2 = half height. d4 = 1 side, -1 top / bottom,
 * 0 none; d0 / d3 the overlaps. */
static void edge_chk_collision(uint32_t a0)
{
    uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
    M68K.a[1] = a1;
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), M68K.d[1]);
    if (flag(M68K_SR_N)) goto ignore;                   /* left of it */
    move_w(D(3), M68K.d[1]);
    add_w(D(3), M68K.d[3]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) goto ignore;   /* right of it */
    move_b(D(3), m68k_rd8(a1 + obHeight));
    ext_w(D(3));
    add_w(D(2), M68K.d[3]);
    move_w(D(3), m68k_rd16(a1 + obY));
    sub_w(D(3), m68k_rd16(a0 + obY));
    add_w(D(3), M68K.d[2]);
    if (flag(M68K_SR_N)) goto ignore;                   /* above it */
    move_w(D(4), M68K.d[2]);
    add_w(D(4), M68K.d[4]);
    cmp_w(M68K.d[3], M68K.d[4]);
    if (!flag(M68K_SR_C)) goto ignore;                  /* below it */
    if (tst8(S1_f_playerctrl) & 0x80) goto ignore;      /* controls locked */
    ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
    if (!flag(M68K_SR_C)) goto ignore;                  /* dying */
    if (tst16(S1_v_debuguse)) goto ignore;
    move_w(D(5), M68K.d[0]);
    cmp_w(M68K.d[1], M68K.d[0]);
    if (flag(M68K_SR_C)) {                              /* right of the centre */
        add_w(D(1), M68K.d[1]);
        sub_w(D(0), M68K.d[1]);
        move_w(D(5), M68K.d[0]);
        neg_w(D(5));
    }
    move_w(D(1), M68K.d[3]);                            /* .isright */
    cmp_w(M68K.d[2], M68K.d[3]);
    if (flag(M68K_SR_C)) {                              /* below the centre */
        sub_w(D(3), M68K.d[4]);
        move_w(D(1), M68K.d[3]);
        neg_w(D(1));
    }
    cmp_w(M68K.d[5], M68K.d[1]);                        /* .isbelow */
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) { moveq(D(4), -1); return; }   /* top / bottom */
    moveq(D(4), 1);                                     /* the side */
    return;
ignore:
    moveq(D(4), 0);
}

static void edge_solid_wall(uint32_t a0)               /* EdgeWall_SolidWall */
{
    edge_chk_collision(a0);
    uint32_t a1 = M68K.a[1];
    if (flag(M68K_SR_Z)) {                              /* .no_collision */
        if (!btst(m68k_rd8(a0 + obStatus), 5)) return;
        if (!s1_fixbugs)                                /* MOD(fixbugs) */
        wr16_flags(a1 + obAnim, 1);                     /* FixBugs = 0: id_Run */
        goto air;
    }
    if (flag(M68K_SR_N)) {                              /* .topbottom */
        if (!(tst16(a1 + obVelY) & 0x8000)) return;
        tst_w(M68K.d[3]);
        if (!flag(M68K_SR_N)) return;
        sub_m16(a1 + obY, lo_w(M68K.d[3]));
        wr16_flags(a1 + obVelY, 0);
        return;
    }
    tst_w(M68K.d[0]);
    if (!flag(M68K_SR_Z)) {
        bool stop;
        if (flag(M68K_SR_N)) stop = (tst16(a1 + obVelX) & 0x8000) != 0;   /* .right: moving left */
        else stop = !(tst16(a1 + obVelX) & 0x8000);                       /* moving right */
        if (stop) {                                     /* .left */
            sub_m16(a1 + obX, lo_w(M68K.d[0]));
            wr16_flags(a1 + obInertia, 0);
            wr16_flags(a1 + obVelX, 0);
        }
    }
    if (!btst(m68k_rd8(a1 + obStatus), 1)) {            /* .centre: on the ground: push */
        bset_m8(a1 + obStatus, 5);
        bset_m8(a0 + obStatus, 5);
        return;
    }
air:
    bclr_m8(a0 + obStatus, 5);
    bclr_m8(a1 + obStatus, 5);
}

void obj_EdgeWalls(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Edge_Index, obRoutine);
    if (t == S1_Edge_Main) {
        addq_routine(a0);
        wr32_flags(a0 + obMap, S1_Map_Edge);
        wr16_flags(a0 + obGfx, 0x434C);                 /* ArtTile_GHZ_Edge_Wall | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr8_flags(a0 + obPriority, 6);
        wr8_flags(a0 + obFrame, m68k_rd8(a0 + obSubtype));
        if (bclr_m8(a0 + obFrame, 4)) {                 /* bit 4: cosmetic only */
            addq_routine(a0);
            t = S1_Edge_Display;
        } else t = S1_Edge_Solid;
    }
    if (t == S1_Edge_Solid) {
        move_w(D(1), 38 / 2);
        move_w(D(2), 80 / 2);
        edge_solid_wall(a0);
        t = S1_Edge_Display;
    }
    if (t == S1_Edge_Display) {
        s1_display_chkdel(s1_out_of_range, a0);         /* MOD(fixbugs) */
    } else jump_routine(t);
}

/* ---- Spiked pole helix ($17, GHZ 3): a row of spikes turning in step ------------------ */
#define S1_Hel_Index        0x00832Eu
#define S1_Hel_Main         0x008338u
#define S1_Hel_ParentSpike  0x0083FAu
#define S1_Hel_Delete       0x008468u
#define S1_Hel_ChildSpike   0x00846Eu
#define S1_Map_Hel          0x008476u
#define V_ANI0_FRAME        0xFFFEC1u
enum { helix_children = 0x28, helix_frame = 0x3E };

/* Hel_RotateSpikes: the frame from the synchronised animation; hurts on frame 0 only. */
static void hel_rotate_spikes(uint32_t a0)
{
    move_b(D(0), m68k_rd8(V_ANI0_FRAME));
    wr8_flags(a0 + obColType, 0);                       /* col_none */
    add_b(D(0), m68k_rd8(a0 + helix_frame));
    and_b(D(0), 7);
    wr8_flags(a0 + obFrame, M68K.d[0]);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obColType, 0x84);   /* col_8x32 | col_hurt */
}

/* Hel_Main: the parent builds its row of children, itself among them. */
static void hel_main(uint32_t a0)
{
    addq_routine(a0);
    wr32_flags(a0 + obMap, S1_Map_Hel);
    wr16_flags(a0 + obGfx, 0x4398);                     /* ArtTile_GHZ_Spike_Pole | Tile_Pal3 */
    if (!s1_fixbugs) wr8_flags(a0 + obStatus, 7);       /* MOD(fixbugs) */
    wr8_flags(a0 + obRender, 4);
    wr8_flags(a0 + obPriority, 3);
    wr8_flags(a0 + obActWid, 16 / 2);
    move_w(D(2), m68k_rd16(a0 + obY));
    move_w(D(3), m68k_rd16(a0 + obX));
    move_b(D(4), m68k_rd8(a0));                         /* obID */
    uint32_t a2 = a0 + helix_children;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a2));
    wr8_flags(a2, 0); a2++;
    move_w(D(0), M68K.d[1]);
    lsr_w(D(0), 1);
    lsl_w(D(0), 4);
    sub_w(D(3), M68K.d[0]);
    sub_b(D(1), 2);
    if (flag(M68K_SR_C)) { M68K.a[2] = a2; return; }    /* bcs Hel_ParentSpike */
    moveq(D(6), 0);
    do {                                                /* .loopBuildHelix */
        if (s1_fixbugs) abi_FindNextFreeObj(); else     /* MOD(fixbugs) */
        abi_FindFreeObj();
        if (!flag(M68K_SR_Z)) break;
        addi_m8(a0 + helix_children, 1);
        uint32_t a1 = M68K.a[1];
        move_w(D(5), a1 & 0xFFFF);
        sub_w(D(5), 0xD000);
        lsr_w(D(5), 6);
        and_w(D(5), 0x7F);
        wr8_flags(a2, M68K.d[5]); a2++;
        wr8_flags(a1 + obRoutine, 8);
        wr8_flags(a1, M68K.d[4]);                       /* obID */
        wr16_flags(a1 + obY, M68K.d[2]);
        wr16_flags(a1 + obX, M68K.d[3]);
        wr32_flags(a1 + obMap, m68k_rd32(a0 + obMap));
        wr16_flags(a1 + obGfx, 0x4398);
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obPriority, 3);
        wr8_flags(a1 + obActWid, 16 / 2);
        wr8_flags(a1 + helix_frame, M68K.d[6]);
        addi_b(D(6), 1);
        and_b(D(6), 7);
        add_w(D(3), 0x10);
        cmp_w(M68K.d[3], m68k_rd16(a0 + obX));          /* cmp.w obX(a0),d3 */
        if (flag(M68K_SR_Z)) {                          /* the parent's own place in the row */
            wr8_flags(a0 + helix_frame, M68K.d[6]);
            addi_b(D(6), 1);
            and_b(D(6), 7);
            add_w(D(3), 0x10);
            addi_m8(a0 + helix_children, 1);
        }
        M68K.d[1] = set_w(M68K.d[1], lo_w(M68K.d[1]) - 1u);   /* dbf d1 */
    } while (lo_w(M68K.d[1]) != 0xFFFF);
    M68K.a[2] = a2;
}

void obj_Helix(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Hel_Index, obRoutine);
    if (t == S1_Hel_Main) {
        hel_main(a0);
        t = S1_Hel_ParentSpike;
    }
    if (t == S1_Hel_ParentSpike) {
        hel_rotate_spikes(a0);
        if (!s1_fixbugs) abi_DisplaySprite();           /* MOD(fixbugs) */
        if (!s1_out_of_range(a0)) {                     /* Hel_ChkDel */
            if (s1_fixbugs) abi_DisplaySprite();
            return;
        }
        moveq(D(2), 0);                                 /* .deleteHelix */
        uint32_t a2 = a0 + helix_children;
        move_b(D(2), m68k_rd8(a2)); a2++;
        sub_b(D(2), 2);
        if (!flag(M68K_SR_C)) {
            do {                                        /* .delLoop */
                moveq(D(0), 0);
                move_b(D(0), m68k_rd8(a2)); a2++;
                lsl_w(D(0), 6);
                add_l(D(0), 0xFFD000u);
                M68K.a[1] = M68K.d[0];
                M68K.a[2] = a2;
                abi_DeleteChild();
                M68K.d[2] = set_w(M68K.d[2], lo_w(M68K.d[2]) - 1u);
            } while (lo_w(M68K.d[2]) != 0xFFFF);
        }
        M68K.a[2] = a2;
        abi_DeleteObject();                             /* Hel_Delete */
    } else if (t == S1_Hel_Delete) {
        abi_DeleteObject();
    } else if (t == S1_Hel_ChildSpike) {
        hel_rotate_spikes(a0);
        abi_DisplaySprite();
    } else jump_routine(t);
}

/* ---- Object $19: the prototype's rolling ball, blank in the final game (debug list) --- */
void obj_RollingBall(void) {}
