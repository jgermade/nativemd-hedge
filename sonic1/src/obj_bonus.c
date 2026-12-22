/*
 * obj_bonus.c - Green Hill's bonus objects: the giant ring and its flash (objects $4B,
 * $7C; s1disasm: _incObj/4B, 7C Giant Ring and Flash.asm), the hidden bonuses behind the
 * signpost (object $7D; _incObj/7D Hidden Bonuses.asm) and the smashable wall (object $3C;
 * _incObj/3C GHZ, SLZ Smashable Wall.asm) with SmashObject (also MZ's green block).
 * FixBugs = 0. Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obVelX = 0x10, obVelY = 0x12, obInertia = 0x14, obPriority = 0x18, obActWid = 0x19,
    obFrame = 0x1A, obAnim = 0x1C, obTimeFrame = 0x1E, obColType = 0x20, obStatus = 0x22,
    obRoutine = 0x24, obSubtype = 0x28,
    bonus_timelen = 0x30, smash_speed = 0x30, gring_parent = 0x3C,
};

#define V_EMERALDS   0xFFFE57u
#define V_ANI1_FRAME 0xFFFEC3u
#define V_SHIELD     0xFFFE2Cu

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
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }

/* ---- Giant ring ($4B) and its flash ($7C) -------------------------------------------- */
static void gring_animate(uint32_t a0)
{
    wr8_flags(a0 + obFrame, m68k_rd8(V_ANI1_FRAME));
    if (s1_out_of_range(a0)) abi_DeleteObject();
    else abi_DisplaySprite();
}

void obj_GiantRing(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_GRing_Index, obRoutine);
    if (t == S1_GRing_Main) {
        wr32_flags(a0 + obMap, S1_Map_GRing);
        wr16_flags(a0 + obGfx, 0x2400);                 /* ArtTile_Giant_Ring | Tile_Pal2 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 128 / 2);
        uint8_t r = m68k_rd8(a0 + obRender);
        ccr_logic(r, 8);
        if (r & 0x80) {                                 /* on screen */
            ccr_cmp(m68k_rd8(V_EMERALDS), 6, 8);
            if (flag(M68K_SR_Z)) { abi_DeleteObject(); return; }   /* all emeralds: gone */
            ccr_cmp(m68k_rd16(S1_v_rings), 50, 16);
            if (flag(M68K_SR_C)) return;                /* fewer than 50 rings: not yet */
            addi_m8(a0 + obRoutine, 2);                 /* GRing_Okay */
            wr8_flags(a0 + obPriority, 2);
            wr8_flags(a0 + obColType, 0x52);            /* col_16x32 | col_item */
            wr16_flags(S1_v_gfxbigring, 0x0C40);        /* Art_BigRing_size: stream its art */
        }
        gring_animate(a0);
    } else if (t == S1_GRing_Animate) gring_animate(a0);
    else if (t == S1_GRing_Collect) {                   /* touched by Sonic */
        subi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obColType, 0);
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x7C);                 /* id_RingFlash */
            wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr32_flags(a1 + gring_parent, a0);
            move_w(D(0), m68k_rd16(S1_v_player + obX));
            cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
            if (!flag(M68K_SR_C)) bset_m8(a1 + obRender, 0);   /* Sonic to the right: mirrored */
        }
        move_w(D(0), 0xC3);                             /* GRing_PlaySnd: sfx_GiantRing */
        abi_QueueSound2();
        gring_animate(a0);
    } else if (t == S1_GRing_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* Flash_Collect: false when the flash is over (addq.l #4,sp: out of RingFlash at once). */
static bool flash_collect(uint32_t a0)
{
    subi_m8(a0 + obTimeFrame, 1);
    if (!flag(M68K_SR_N)) return true;
    wr8_flags(a0 + obTimeFrame, 1);
    addi_m8(a0 + obFrame, 1);
    ccr_cmp(m68k_rd8(a0 + obFrame), 8, 8);
    if (!flag(M68K_SR_C)) {                             /* .deleteSonic: into the special stage */
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(S1_v_player, 0);
        return false;
    }
    ccr_cmp(m68k_rd8(a0 + obFrame), 3, 8);
    if (!flag(M68K_SR_Z)) return true;
    M68K.a[1] = m68k_rd32(a0 + gring_parent);           /* movea.l: no flags */
    wr8_flags(M68K.a[1] + obRoutine, 6);                /* the ring: GRing_Delete */
    wr8_flags(S1_v_player + obAnim, 0x1C);              /* id_Null: Sonic vanishes */
    wr8_flags(S1_f_bigring, 1);
    clr8(S1_v_invinc);
    clr8(V_SHIELD);
    return true;
}

void obj_RingFlash(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Flash_Index, obRoutine);
    if (t == S1_Flash_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Flash);
        wr16_flags(a0 + obGfx, 0x2462);                 /* ArtTile_Giant_Ring_Flash | Tile_Pal2 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 0);
        wr8_flags(a0 + obActWid, 64 / 2);
        wr8_flags(a0 + obFrame, 0xFF);
        t = S1_Flash_ChkDel;
    }
    if (t == S1_Flash_ChkDel) {
        if (!flash_collect(a0)) return;
        if (s1_out_of_range(a0)) abi_DeleteObject();
        else abi_DisplaySprite();
    } else if (t == S1_Flash_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* ---- Hidden bonus ($7D) -------------------------------------------------------------- */
void obj_HiddenBonus(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Bonus_Index, obRoutine);
    if (t == S1_Bonus_ChkTouch) {
        moveq(D(2), 0x10);
        move_w(D(3), M68K.d[2]);
        add_w(D(3), M68K.d[3]);
        uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
        M68K.a[1] = a1;
        bool touched = false;
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        add_w(D(0), M68K.d[2]);
        cmp_w(M68K.d[0], M68K.d[3]);
        if (flag(M68K_SR_C)) {
            move_w(D(1), m68k_rd16(a1 + obY));
            sub_w(D(1), m68k_rd16(a0 + obY));
            add_w(D(1), M68K.d[2]);
            cmp_w(M68K.d[1], M68K.d[3]);
            if (flag(M68K_SR_C)) {
                uint16_t dbg = m68k_rd16(S1_v_debuguse);
                tst_w(dbg);
                if (!dbg) {
                    uint8_t r = m68k_rd8(S1_f_bigring);
                    ccr_logic(r, 8);
                    touched = !r;
                }
            }
        }
        if (touched) {                                  /* Bonus_Touched */
            addi_m8(a0 + obRoutine, 2);
            wr32_flags(a0 + obMap, S1_Map_Bonus);
            wr16_flags(a0 + obGfx, 0x84B6);             /* ArtTile_Hidden_Points | Tile_Prio */
            ori_m8(a0 + obRender, 4);
            wr8_flags(a0 + obPriority, 0);
            wr8_flags(a0 + obActWid, 32 / 2);
            wr8_flags(a0 + obFrame, m68k_rd8(a0 + obSubtype));
            wr16_flags(a0 + bonus_timelen, 120 - 1);
            move_w(D(0), 0xC9);                         /* sfx_Bonus */
            abi_QueueSound2();
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + obSubtype));
            add_w(D(0), M68K.d[0]);
            move_w(D(0), m68k_rd16(S1_Bonus_Points + sext_w(M68K.d[0])));   /* FixBugs = 0 values */
            if (s1_fixbugs && lo_w(M68K.d[0]) == 1 && m68k_rd8(a0 + obSubtype) == 3)
                move_w(D(0), 10);                       /* MOD(fixbugs): 100 points, not 10 */
            abi_AddPoints();
        }
        if (s1_out_of_range(a0)) abi_DeleteObject();    /* Bonus_ChkDel */
    } else if (t == S1_Bonus_Display) {
        sub_m16(a0 + bonus_timelen, 1);
        if (flag(M68K_SR_N) || s1_out_of_range(a0)) abi_DeleteObject();
        else abi_DisplaySprite();
    } else jump_routine(t);
}

/* ---- SmashObject: the object becomes d1 + 1 fragments, speeds from a4, gravity d2 ----- */
void abi_SmashObject(void)
{
    uint32_t a0 = M68K.a[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obFrame));
    add_w(D(0), M68K.d[0]);
    M68K.a[3] = m68k_rd32(a0 + obMap);
    M68K.a[3] += sext_w(m68k_rd16(M68K.a[3] + sext_w(M68K.d[0])));
    M68K.a[3] += 1;                                     /* past the piece count */
    bset_m8(a0 + obRender, 5);                          /* sprite_rawmappings_bit */
    move_b(D(4), m68k_rd8(a0 + obID));
    move_b(D(5), m68k_rd8(a0 + obRender));
    M68K.a[1] = a0;
    bool first = true;
    do {
        if (!first) {                                   /* .loopFragments */
            if (s1_fixbugs) abi_FindNextFreeObj(); else /* MOD(fixbugs) */
            abi_FindFreeObj();
            if (!flag(M68K_SR_Z)) break;
            M68K.a[3] += 5;
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* .loadFirstFrag */
        wr8_flags(a1 + obRoutine, 4);
        wr8_flags(a1 + obID, M68K.d[4]);
        wr32_flags(a1 + obMap, M68K.a[3]);
        wr8_flags(a1 + obRender, M68K.d[5]);
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        wr16_flags(a1 + obGfx, m68k_rd16(a0 + obGfx));
        wr8_flags(a1 + obPriority, m68k_rd8(a0 + obPriority));
        wr8_flags(a1 + obActWid, m68k_rd8(a0 + obActWid));
        wr16_flags(a1 + obVelX, m68k_rd16(M68K.a[4])); M68K.a[4] += 2;
        wr16_flags(a1 + obVelY, m68k_rd16(M68K.a[4])); M68K.a[4] += 2;
        if (!s1_fixbugs) ccr_cmp(a1, a0, 32);           /* cmpa.l a0,a1 (MOD(fixbugs): not done) */
        if (!s1_fixbugs && flag(M68K_SR_C)) {           /* before this object: it moves now */
            M68K.a[0] = a1;                             /* move.l a0,-(sp); movea.l a1,a0 */
            abi_SpeedToPos();
            add_m16(M68K.a[0] + obVelY, lo_w(M68K.d[2]));
            M68K.a[0] = a0;                             /* movea.l (sp)+,a0 */
            abi_DisplaySprite2();
        }
    } while (dbf(1));
    move_w(D(0), 0xCB);                                 /* .playSmashSound: sfx_WallSmash */
    abi_QueueSound2();
}

/* ---- Smashable wall ($3C) ------------------------------------------------------------ */
static bool smash_no_remember;                         /* MOD(fixbugs): addq.l #4,sp */

static void smash_fragment(uint32_t a0)                /* routine 4 */
{
    abi_SpeedToPos();
    add_m16(a0 + obVelY, 0x70);                         /* gravity * 2 */
    if (s1_fixbugs) {                                   /* MOD(fixbugs): not back to SmashWall */
        smash_no_remember = true;
        uint8_t r = m68k_rd8(a0 + obRender);
        ccr_logic(r, 8);
        if (!(r & 0x80)) abi_DeleteObject();
        else abi_DisplaySprite();
        return;
    }
    abi_DisplaySprite();                                /* FixBugs = 0: then maybe deleted */
    uint8_t r = m68k_rd8(a0 + obRender);
    ccr_logic(r, 8);
    if (!(r & 0x80)) abi_DeleteObject();
}

static void smash_solid(uint32_t a0)                   /* routine 2 */
{
    wr16_flags(a0 + smash_speed, m68k_rd16(S1_v_player + obVelX));
    move_w(D(1), 32 / 2 + 11);                          /* + sonic_solid_width */
    move_w(D(2), 64 / 2);
    move_w(D(3), 64 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    if (!btst(m68k_rd8(a0 + obStatus), 5)) return;      /* not pushed */
    uint32_t a1 = M68K.a[1];
    ccr_cmp(m68k_rd8(a1 + obAnim), 2, 8);               /* id_Roll */
    if (!flag(M68K_SR_Z)) return;
    move_w(D(0), m68k_rd16(a0 + smash_speed));
    if (flag(M68K_SR_N)) neg_w(D(0));
    cmp_w(M68K.d[0], 0x480);
    if (flag(M68K_SR_C)) return;                        /* too slow */
    wr16_flags(a1 + obVelX, m68k_rd16(a0 + smash_speed));
    add_m16(a1 + obX, 4);
    M68K.a[4] = S1_Smash_FragSpd1;
    move_w(D(0), m68k_rd16(a0 + obX));
    cmp_w(M68K.d[0], m68k_rd16(a1 + obX));
    if (!flag(M68K_SR_C)) {                             /* from the right */
        sub_m16(a1 + obX, 4 * 2);
        M68K.a[4] = S1_Smash_FragSpd2;
    }
    wr16_flags(a1 + obInertia, m68k_rd16(a1 + obVelX)); /* .smash */
    bclr_m8(a0 + obStatus, 5);
    bclr_m8(a1 + obStatus, 5);
    moveq(D(1), 8 - 1);
    move_w(D(2), 0x70);
    abi_SmashObject();
    smash_fragment(a0);                                 /* falls into Smash_Fragment */
}

void obj_SmashWall(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Smash_Index, obRoutine);   /* jsr Smash_Index(pc,d1.w) */
    smash_no_remember = false;
    if (t == S1_Smash_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Smash);
        wr16_flags(a0 + obGfx, 0x450F);                 /* ArtTile_GHZ_SLZ_Smashable_Wall | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obFrame, m68k_rd8(a0 + obSubtype));
        smash_solid(a0);
    } else if (t == S1_Smash_Solid) smash_solid(a0);
    else if (t == S1_Smash_Fragment) smash_fragment(a0);
    else call_routine(t);
    if (smash_no_remember) return;
    abi_RememberState();                                /* bra.w RememberState */
}
