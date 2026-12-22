/*
 * obj_destroy.c - what a destroyed badnik or monitor leaves (s1disasm: _incObj/27, 3F
 * Explosions.asm; 28, 29 Animals and Points.asm; FixBugs = 0): the explosion (object $27,
 * which frees an animal), the bomb explosion ($3F), the animal ($28, with its points) and
 * the points ($29), and the animals of the ending sequence (Anml_Main with a subtype, the
 * Anml_End_* routines).
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obVelX = 0x10, obVelY = 0x12, obHeight = 0x16, obPriority = 0x18, obActWid = 0x19,
    obFrame = 0x1A, obTimeFrame = 0x1E, obColType = 0x20, obRoutine = 0x24, obSubtype = 0x28,
    animal_doublehop = 0x29, animal_id = 0x30, animal_speedX = 0x32, animal_speedY = 0x34, animal_prisondelay = 0x36,
    pointsframe = 0x3E,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void copy16(uint32_t from, uint32_t to) { wr16_flags(to, m68k_rd16(from)); }   /* move.w (from),(to) */
static void addq_routine(uint32_t a0) { addi_m8(a0 + obRoutine, 2); }

/* ---- ExplosionItem (object $27) and Explosion ($3F) ----------------------------------- */
static void exitem_animate(uint32_t a0)                /* ExItem_Animate */
{
    subi_m8(a0 + obTimeFrame, 1);
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obTimeFrame, 8 - 1);
        addi_m8(a0 + obFrame, 1);
        ccr_cmp(m68k_rd8(a0 + obFrame), 5, 8);
        if (flag(M68K_SR_Z)) { abi_DeleteObject(); return; }   /* the last frame */
    }
    abi_DisplaySprite();
}

static void explosion_setup(uint32_t a0, uint32_t map, uint16_t sfx)
{
    addq_routine(a0);
    wr32_flags(a0 + obMap, map);
    wr16_flags(a0 + obGfx, 0x05A0);                     /* ArtTile_Explosion */
    wr8_flags(a0 + obRender, 4);                        /* sprite_cam_field */
    wr8_flags(a0 + obPriority, 1);
    wr8_flags(a0 + obColType, 0);                       /* col_none */
    wr8_flags(a0 + obActWid, 24 / 2);
    wr8_flags(a0 + obTimeFrame, 8 - 1);
    wr8_flags(a0 + obFrame, 0);
    move_w(D(0), sfx);
    abi_QueueSound2();
}

void obj_ExplosionItem(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_ExItem_Index, obRoutine);
    if (t == S1_ExItem_Animal) {                        /* routine 0: free an animal */
        addq_routine(a0);
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x28);                 /* id_Animals */
            copy16(a0 + obX, a1 + obX);
            copy16(a0 + obY, a1 + obY);
            copy16(a0 + pointsframe, a1 + pointsframe);
        }
        t = S1_ExItem_Main;
    }
    if (t == S1_ExItem_Main) {
        explosion_setup(a0, S1_Map_ExplodeItem, 0xC1);  /* sfx_BreakItem */
        t = S1_ExItem_Animate;
    }
    if (t == S1_ExItem_Animate) exitem_animate(a0);
    else jump_routine(t);
}

void obj_Explosion(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Expl_Index, obRoutine);
    if (t == S1_Expl_Main) explosion_setup(a0, S1_Map_ExplodeBomb, 0xC4);   /* sfx_Bomb; no display */
    else if (t == S1_ExItem_Animate) exitem_animate(a0);
    else jump_routine(t);
}

/* ---- Animals (object $28) ------------------------------------------------------------- */
static void animal_offscreen_or_display(uint32_t a0)   /* tst.b obRender; bpl DeleteObject */
{
    if (tst8(a0 + obRender) & 0x80) abi_DisplaySprite();
    else abi_DeleteObject();
}

static void anml_end_chkdel(uint32_t a0)               /* Anml_End_ChkDel */
{
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), m68k_rd16(S1_v_player + obX));
    if (!flag(M68K_SR_C)) {                             /* Sonic is not to the right */
        sub_w(D(0), 320 + 64);
        if (flag(M68K_SR_N)) { animal_offscreen_or_display(a0); return; }
    }
    abi_DisplaySprite();
}

static void anml_chkdel(uint32_t a0)                   /* the gravity routines' .chkDel */
{
    if (tst8(a0 + obSubtype)) anml_end_chkdel(a0);
    else animal_offscreen_or_display(a0);
}

/* Floor check after a move: true when it hit the floor (then it is aligned to it). */
static bool anml_hit_floor(uint32_t a0)
{
    abi_ObjFloorDist();
    tst_w(M68K.d[1]);
    if (!flag(M68K_SR_N)) return false;
    add_m16(a0 + obY, lo_w(M68K.d[1]));
    return true;
}

static void anml_from_enemy(uint32_t a0)
{
    addq_routine(a0);
    abi_RandomNumber();
    and_w(D(0), 1);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(S1_v_zone));
    add_w(D(1), M68K.d[1]);
    add_w(D(1), M68K.d[0]);
    M68K.a[1] = S1_Anml_VarIndex;
    move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[1])));   /* the zone's animal 0 or 1 */
    wr8_flags(a0 + animal_id, M68K.d[0]);
    lsl_w(D(0), 3);
    M68K.a[1] = S1_Anml_Variables + sext_w(M68K.d[0]);
    copy16(M68K.a[1], a0 + animal_speedX); M68K.a[1] += 2;
    copy16(M68K.a[1], a0 + animal_speedY); M68K.a[1] += 2;
    wr32_flags(a0 + obMap, m68k_rd32(M68K.a[1])); M68K.a[1] += 4;
    wr16_flags(a0 + obGfx, 0x0580);                     /* ArtTile_Animal_1 */
    if (btst(m68k_rd8(a0 + animal_id), 0)) wr16_flags(a0 + obGfx, 0x0592);   /* ArtTile_Animal_2 */
    wr8_flags(a0 + obHeight, 24 / 2);                   /* .setupAnimal */
    wr8_flags(a0 + obRender, 4);
    bset_m8(a0 + obRender, 0);                          /* face left */
    wr8_flags(a0 + obPriority, 6);
    wr8_flags(a0 + obActWid, 16 / 2);
    wr8_flags(a0 + obTimeFrame, 8 - 1);
    wr8_flags(a0 + obFrame, 2);
    wr16_flags(a0 + obVelY, 0xFC00);                    /* -$400: up */
    if (tst8(S1_v_bossstatus)) {                        /* .fromPrison */
        wr8_flags(a0 + obRoutine, 0x12);
        m68k_clr16(a0 + obVelX);
        ccr_logic(0, 16);
        abi_DisplaySprite();
        return;
    }
    abi_FindFreeObj();
    if (flag(M68K_SR_Z)) {                              /* the points */
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x29);                     /* id_Points */
        copy16(a0 + obX, a1 + obX);
        copy16(a0 + obY, a1 + obY);
        move_w(D(0), m68k_rd16(a0 + pointsframe));
        lsr_w(D(0), 1);
        wr8_flags(a1 + obFrame, M68K.d[0]);
    }
    abi_DisplaySprite();
}

static void anml_chk_floor(uint32_t a0)                /* routine 2 */
{
    if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    abi_ObjectFall();
    if (!(tst16(a0 + obVelY) & 0x8000) && anml_hit_floor(a0)) {
        copy16(a0 + animal_speedX, a0 + obVelX);
        copy16(a0 + animal_speedY, a0 + obVelY);
        wr8_flags(a0 + obFrame, 1);
        move_b(D(0), m68k_rd8(a0 + animal_id));
        add_b(D(0), M68K.d[0]);
        add_b(D(0), 4);
        wr8_flags(a0 + obRoutine, M68K.d[0]);           /* Anml_NormalGravity / Anml_SlowGravity */
        if (tst8(S1_v_bossstatus) && btst(m68k_rd8(S1_v_vblank_byte), 4)) {
            neg_m16(a0 + obVelX);                       /* from the prison: hop both ways */
            bchg_m8(a0 + obRender, 0);
        }
    }
    abi_DisplaySprite();
}

static void anml_normal_gravity(uint32_t a0)
{
    abi_ObjectFall();
    wr8_flags(a0 + obFrame, 1);
    if (!(tst16(a0 + obVelY) & 0x8000)) {
        wr8_flags(a0 + obFrame, 0);
        if (anml_hit_floor(a0)) copy16(a0 + animal_speedY, a0 + obVelY);   /* bounce */
    }
    anml_chkdel(a0);
}

static void anml_slow_gravity(uint32_t a0)
{
    abi_SpeedToPos();
    add_m16(a0 + obVelY, 0x18);
    if (!(tst16(a0 + obVelY) & 0x8000) && anml_hit_floor(a0)) {
        copy16(a0 + animal_speedY, a0 + obVelY);
        if (tst8(a0 + obSubtype)) {                     /* ending animals but Flicky A turn */
            ccr_cmp(m68k_rd8(a0 + obSubtype), 0x0A, 8);
            if (!flag(M68K_SR_Z)) {
                neg_m16(a0 + obVelX);
                bchg_m8(a0 + obRender, 0);
            }
        }
    }
    subi_m8(a0 + obTimeFrame, 1);                       /* .animate */
    if (flag(M68K_SR_N)) {
        wr8_flags(a0 + obTimeFrame, 2 - 1);
        addi_m8(a0 + obFrame, 1);
        uint8_t f = (uint8_t)(m68k_rd8(a0 + obFrame) & 1);   /* andi.b #1,obFrame(a0) */
        m68k_wr8(a0 + obFrame, f);
        ccr_logic(f, 8);
    }
    anml_chkdel(a0);
}

static void anml_from_prison(uint32_t a0)              /* routine $12 */
{
    if (!(tst8(a0 + obRender) & 0x80)) { abi_DeleteObject(); return; }
    sub_m16(a0 + animal_prisondelay, 1);
    if (flag(M68K_SR_Z)) {
        wr8_flags(a0 + obRoutine, 2);
        wr8_flags(a0 + obPriority, 3);
    }
    abi_DisplaySprite();
}

/* ---- The ending's animals (subtypes $0A-$14: routines $14-$28) ----------------------------- */
static void anml_end_main(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    add_w(D(0), M68K.d[0]);
    wr8_flags(a0 + obRoutine, M68K.d[0]);
    sub_w(D(0), 0x14);
    wr16_flags(a0 + obGfx, m68k_rd16(S1_Anml_EndVram + sext_w(M68K.d[0])));
    add_w(D(0), M68K.d[0]);
    wr32_flags(a0 + obMap, m68k_rd32(S1_Anml_EndMap + sext_w(M68K.d[0])));
    M68K.a[1] = S1_Anml_EndSpeed;
    uint32_t sp = M68K.a[1] + sext_w(M68K.d[0]);
    copy16(sp, a0 + animal_speedX);
    copy16(sp, a0 + obVelX);
    copy16(sp + 2, a0 + animal_speedY);
    copy16(sp + 2, a0 + obVelY);
    wr8_flags(a0 + obHeight, 24 / 2);
    wr8_flags(a0 + obRender, 4);                        /* sprite_cam_field */
    bset_m8(a0 + obRender, 0);
    wr8_flags(a0 + obPriority, 6);
    wr8_flags(a0 + obActWid, 16 / 2);
    wr8_flags(a0 + obTimeFrame, 8 - 1);
    abi_DisplaySprite();
}

static void anml_close_to_sonic(uint32_t a0)           /* Anml_CheckCloseToSonic: flags of d0 */
{
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), 320 / 2 + 24);
}

static void anml_two_frames(uint32_t a0)               /* subq / reload 1 / addq / andi.b #1 */
{
    subi_m8(a0 + obTimeFrame, 1);
    if (!flag(M68K_SR_N)) return;
    wr8_flags(a0 + obTimeFrame, 2 - 1);
    addi_m8(a0 + obFrame, 1);
    uint8_t f = (uint8_t)(m68k_rd8(a0 + obFrame) & 1);
    m68k_wr8(a0 + obFrame, f);
    ccr_logic(f, 8);
}

/* The floor after a hop: d1 < 0 hit it. DOUBLE: turn every other landing (not.b
 * animal_doublehop), else every landing. Back up by d1, the hop speed again. */
static void anml_land(uint32_t a0, int turn)           /* turn: 0 never, 1 always, 2 every other */
{
    abi_ObjFloorDist();
    tst_w(M68K.d[1]);
    if (!flag(M68K_SR_N)) return;
    bool flip = turn == 1;
    if (turn == 2) {
        uint8_t v = (uint8_t)~m68k_rd8(a0 + animal_doublehop);
        m68k_wr8(a0 + animal_doublehop, v);
        ccr_logic(v, 8);
        flip = !v;
    }
    if (flip) {
        neg_m16(a0 + obVelX);
        bchg_m8(a0 + obRender, 0);
    }
    add_m16(a0 + obY, lo_w(M68K.d[1]));
    copy16(a0 + animal_speedY, a0 + obVelY);
}

static void anml_end_bounce(uint32_t a0)               /* Anml_End_Bounce */
{
    wr8_flags(a0 + obFrame, 1);
    if (tst16(a0 + obVelY) & 0x8000) return;
    wr8_flags(a0 + obFrame, 0);
    anml_land(a0, 0);
}

static void anml_end_face_sonic(uint32_t a0)
{
    bset_m8(a0 + obRender, 0);
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), m68k_rd16(S1_v_player + obX));
    if (flag(M68K_SR_C)) bclr_m8(a0 + obRender, 0);
}

static void anml_end_hop(uint32_t a0, int turn)        /* ObjectFall, frames 1 / 0, the landing */
{
    abi_ObjectFall();
    wr8_flags(a0 + obFrame, 1);
    if (!(tst16(a0 + obVelY) & 0x8000)) {
        wr8_flags(a0 + obFrame, 0);
        anml_land(a0, turn);
    }
}

static void anml_end(uint32_t a0, uint32_t t)
{
    if (t == S1_Anml_End_FlyLeft) {
        anml_close_to_sonic(a0);
        if (flag(M68K_SR_C)) {                          /* bhs .chkDel */
            copy16(a0 + animal_speedX, a0 + obVelX);
            copy16(a0 + animal_speedY, a0 + obVelY);
            wr8_flags(a0 + obRoutine, 0x0E);
            anml_slow_gravity(a0);
            return;
        }
    } else if (t == S1_Anml_End_HopLeft) {
        anml_close_to_sonic(a0);
        if (flag(M68K_SR_N)) {
            copy16(a0 + animal_speedX, a0 + obVelX);
            copy16(a0 + animal_speedY, a0 + obVelY);
            wr8_flags(a0 + obRoutine, 4);
            anml_normal_gravity(a0);
            return;
        }
    } else if (t == S1_Anml_End_DoubleHop) {
        anml_end_hop(a0, 2);
    } else {
        anml_close_to_sonic(a0);
        if (flag(M68K_SR_N)) {                          /* bpl .chkDel */
            if (t == S1_Anml_End_StayFace_Slow) {
                m68k_clr16(a0 + obVelX); ccr_logic(0, 16);
                m68k_clr16(a0 + animal_speedX); ccr_logic(0, 16);
                abi_SpeedToPos();
                add_m16(a0 + obVelY, 0x18);
                anml_end_bounce(a0);
                anml_end_face_sonic(a0);
                anml_two_frames(a0);
            } else if (t == S1_Anml_End_StayFace_Fast) {
                m68k_clr16(a0 + obVelX); ccr_logic(0, 16);
                m68k_clr16(a0 + animal_speedX); ccr_logic(0, 16);
                abi_ObjectFall();
                anml_end_bounce(a0);
                anml_end_face_sonic(a0);
            } else if (t == S1_Anml_End_HopAround) {
                anml_end_hop(a0, 1);
            } else if (t == S1_Anml_End_DoubleFly) {
                abi_SpeedToPos();
                add_m16(a0 + obVelY, 0x18);
                if (!(tst16(a0 + obVelY) & 0x8000)) anml_land(a0, 2);
                anml_two_frames(a0);
            } else {
                jump_routine(t);
                return;
            }
        }
    }
    anml_end_chkdel(a0);
}

void obj_Animals(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Anml_Index, obRoutine);
    if (t == S1_Anml_Main) {
        if (tst8(a0 + obSubtype)) anml_end_main(a0);    /* an ending animal */
        else anml_from_enemy(a0);
    }
    else if (t == S1_Anml_ChkFloor) anml_chk_floor(a0);
    else if (t == S1_Anml_NormalGravity) anml_normal_gravity(a0);
    else if (t == S1_Anml_SlowGravity) anml_slow_gravity(a0);
    else if (t == S1_Anml_FromPrison) anml_from_prison(a0);
    else anml_end(a0, t);                               /* the ending's routines */
}

/* ---- Points (object $29) -------------------------------------------------------------- */
void obj_Points(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Poi_Index, obRoutine);   /* jsr Poi_Index(pc,d1.w) */
    if (t == S1_Poi_Main) {
        addq_routine(a0);
        wr32_flags(a0 + obMap, S1_Map_Points);
        wr16_flags(a0 + obGfx, 0x2797);                 /* ArtTile_Points | Tile_Pal2 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obActWid, 16 / 2);
        wr16_flags(a0 + obVelY, 0xFD00);                /* -$300 */
        t = S1_Poi_Slower;
    }
    if (t == S1_Poi_Slower) {
        if (!(tst16(a0 + obVelY) & 0x8000)) abi_DeleteObject();   /* stopped rising */
        else {
            abi_SpeedToPos();
            add_m16(a0 + obVelY, 0x18);
            if (s1_fixbugs) abi_DisplaySprite();        /* MOD(fixbugs): bra.w DisplaySprite */
        }
    } else call_routine(t);
    if (s1_fixbugs) return;                             /* MOD(fixbugs): jmp */
    abi_DisplaySprite();                                /* FixBugs = 0: even after DeleteObject */
}
