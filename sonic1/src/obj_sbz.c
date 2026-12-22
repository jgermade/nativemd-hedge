/*
 * obj_sbz.c - Scrap Brain's objects (s1disasm: _incObj/6B SBZ Stomper and Sliding Door.asm;
 * REV01, FixBugs = 0). The stomper object is also the ancient lift at the start of SBZ 3
 * (LZ act 4).
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obHeight = 0x16,
    obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obStatus = 0x22, obRespawnNo = 0x23,
    obRoutine = 0x24, obSubtype = 0x28,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void addq_m16(uint32_t a, uint16_t n) { add_m16(a, n); }
static void subq_m16(uint32_t a, uint16_t n) { sub_m16(a, n); }

/* ---- Stomper and sliding door ($6B); the ancient lift of SBZ 3 ------------------------ */
enum { sto_origY = 0x30, sto_origX = 0x34, sto_delay = 0x36, sto_active = 0x38,
       sto_offset_now = 0x3A, sto_offset_max = 0x3C, sto_switch = 0x3E };

/* lea (v_objstate).w,a2; moveq #0,d0; move.b obRespawnNo(a0),d0: false if none (beq). */
static bool sto_respawn(uint32_t a0)
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    return !flag(M68K_SR_Z);
}

static uint32_t sto_respawn_entry(void) { return M68K.a[2] + 2 + sext_w(M68K.d[0]); }

/* .updatePosition of the sliding platform: X = origX - offset (x-flipped: 128 - offset). */
static void sto_slide_pos(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + sto_offset_now));
    if (btst(m68k_rd8(a0 + obStatus), 0)) {
        neg_w(D(0));
        add_w(D(0), 128);
    }
    move_w(D(1), m68k_rd16(a0 + sto_origX));
    sub_w(D(1), M68K.d[0]);
    wr16_flags(a0 + obX, M68K.d[1]);
}

/* .updatePosition of the stompers: Y = origY + offset (x-flipped: 56 - offset). */
static void sto_stomp_pos(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + sto_offset_now));
    if (btst(m68k_rd8(a0 + obStatus), 0)) {
        neg_w(D(0));
        add_w(D(0), 56);
    }
    move_w(D(1), m68k_rd16(a0 + sto_origY));
    add_w(D(1), M68K.d[0]);
    wr16_flags(a0 + obY, M68K.d[1]);
}

static void sto_slide_extend(uint32_t a0)              /* type 1 */
{
    if (!tst8(a0 + sto_active)) {
        M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + sto_switch));
        if (!btst(m68k_rd8(M68K.a[2] + sext_w(M68K.d[0])), 0)) { sto_slide_pos(a0); return; }
        wr8_flags(a0 + sto_active, 1);
    }
    move_w(D(0), m68k_rd16(a0 + sto_offset_max));      /* .extendPlatform */
    cmp_w(M68K.d[0], m68k_rd16(a0 + sto_offset_now));
    if (flag(M68K_SR_Z)) {                              /* .stopPlatform */
        addi_m8(a0 + obSubtype, 1);
        wr16_flags(a0 + sto_delay, 3 * 60);
        clr8(a0 + sto_active);
        if (sto_respawn(a0)) bset_m8(sto_respawn_entry(), 0);
    } else addq_m16(a0 + sto_offset_now, 2);
    sto_slide_pos(a0);
}

static void sto_slide_retract(uint32_t a0)             /* type 2 */
{
    if (!tst8(a0 + sto_active)) {
        subq_m16(a0 + sto_delay, 1);
        if (!flag(M68K_SR_Z)) { sto_slide_pos(a0); return; }
        wr8_flags(a0 + sto_active, 1);
    }
    if (!tst16(a0 + sto_offset_now)) {                  /* .stopPlatform */
        subi_m8(a0 + obSubtype, 1);
        clr8(a0 + sto_active);
        if (sto_respawn(a0)) bclr_m8(sto_respawn_entry(), 0);
    } else subq_m16(a0 + sto_offset_now, 2);
    sto_slide_pos(a0);
}

static void sto_stomp_down_retract(uint32_t a0)        /* type 3 */
{
    if (!tst8(a0 + sto_active)) {
        if (tst16(a0 + sto_offset_now)) {               /* .retract */
            subq_m16(a0 + sto_offset_now, 1);
            sto_stomp_pos(a0);
            return;
        }
        subq_m16(a0 + sto_delay, 1);                    /* .delay */
        if (!flag(M68K_SR_N)) { sto_stomp_pos(a0); return; }
        wr16_flags(a0 + sto_delay, 60);
        wr8_flags(a0 + sto_active, 1);
    }
    addq_m16(a0 + sto_offset_now, 8);                   /* .stompDown */
    move_w(D(0), m68k_rd16(a0 + sto_offset_now));
    cmp_w(M68K.d[0], m68k_rd16(a0 + sto_offset_max));
    if (flag(M68K_SR_Z)) clr8(a0 + sto_active);
    sto_stomp_pos(a0);
}

static void sto_stomp_up_down(uint32_t a0)             /* type 4 */
{
    if (!tst8(a0 + sto_active)) {
        if (tst16(a0 + sto_offset_now)) {               /* .stompUp */
            subq_m16(a0 + sto_offset_now, 8);
            sto_stomp_pos(a0);
            return;
        }
        subq_m16(a0 + sto_delay, 1);                    /* .delayStompDown */
        if (!flag(M68K_SR_N)) { sto_stomp_pos(a0); return; }
        wr16_flags(a0 + sto_delay, 60);
        wr8_flags(a0 + sto_active, 1);
    }
    move_w(D(0), m68k_rd16(a0 + sto_offset_now));      /* .stompDown */
    cmp_w(M68K.d[0], m68k_rd16(a0 + sto_offset_max));
    if (!flag(M68K_SR_Z)) {
        addq_m16(a0 + sto_offset_now, 8);
        sto_stomp_pos(a0);
        return;
    }
    subq_m16(a0 + sto_delay, 1);                        /* .delayStompUp */
    if (flag(M68K_SR_N)) {
        wr16_flags(a0 + sto_delay, 60);
        clr8(a0 + sto_active);
    }
    sto_stomp_pos(a0);
}

static void sto_ancient_lift(uint32_t a0)              /* type 5 */
{
    if (!tst8(a0 + sto_active)) {
        M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + sto_switch));
        if (!btst(m68k_rd8(M68K.a[2] + sext_w(M68K.d[0])), 0)) return;
        wr8_flags(a0 + sto_active, 1);
        if (sto_respawn(a0)) bset_m8(sto_respawn_entry(), 0);
    }
    uint32_t x = m68k_rd32(a0 + obX);                   /* subi.l #$10000,obX(a0) */
    ccr_sub(x, 0x10000, 32);
    m68k_wr32(a0 + obX, x - 0x10000);
    uint32_t y = m68k_rd32(a0 + obY);                   /* addi.l #$8000,obY(a0) */
    ccr_add(y, 0x8000, 32);
    m68k_wr32(a0 + obY, y + 0x8000);
    wr16_flags(a0 + sto_origX, m68k_rd16(a0 + obX));
    ccr_cmp(m68k_rd16(a0 + obX), 0x980, 16);
    if (flag(M68K_SR_Z)) {                              /* .stopLift */
        clr8(a0 + obSubtype);
        clr8(a0 + sto_active);
    }
}

static void sto_delete(uint32_t a0)                    /* .despawn / .chkgone: respawn flag */
{
    if (sto_respawn(a0)) bclr_m8(sto_respawn_entry(), 7);
    abi_DeleteObject();
}

static void sto_action(uint32_t a0)
{
    uint16_t x = m68k_rd16(a0 + obX);                   /* move.w obX(a0),-(sp) */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Sto_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Sto_TypeIndex + sext_w(M68K.d[1]);  /* jsr Sto_TypeIndex(pc,d1.w) */
    if (t == S1_Sto_SlidingPlatform_Extend) sto_slide_extend(a0);
    else if (t == S1_Sto_SlidingPlatform_Retract) sto_slide_retract(a0);
    else if (t == S1_Sto_Stomper_DownAndRetract) sto_stomp_down_retract(a0);
    else if (t == S1_Sto_Stomper_UpAndDown) sto_stomp_up_down(a0);
    else if (t == S1_Sto_AncientLift) sto_ancient_lift(a0);
    else if (t != S1_Sto_Stationary) call_routine(t);
    move_w(D(4), x);                                    /* move.w (sp)+,d4 */
    if (tst8(a0 + obRender) & 0x80) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        add_w(D(1), 11);                                /* sonic_solid_width */
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + obHeight));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        abi_SolidObject();
    }
    if (!s1_out_of_range_pos(a0 + sto_origX)) { abi_DisplaySprite(); return; }   /* .chkdel */
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);                 /* .chkgone: id_LZ */
    if (!flag(M68K_SR_Z)) { abi_DeleteObject(); return; }
    clr8(S1_v_obj6B);
    sto_delete(a0);
}

void obj_ScrapStomp(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Sto_Index, obRoutine);
    if (t == S1_Sto_Action) { sto_action(a0); return; }
    if (t != S1_Sto_Main) { jump_routine(t); return; }
    addi_m8(a0 + obRoutine, 2);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    lsr_w(D(0), 2);
    and_w(D(0), 0x1C);
    M68K.a[3] = S1_Sto_Var + sext_w(M68K.d[0]);
    wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
    wr8_flags(a0 + obHeight, m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
    lsr_w(D(0), 2);
    wr8_flags(a0 + obFrame, M68K.d[0]);
    m68k_wr32(a0 + obMap, S1_Map_Stomp); ccr_logic(S1_Map_Stomp, 32);
    wr16_flags(a0 + obGfx, 0x22C0);                     /* ArtTile_SBZ_Moving_Block_Short | Tile_Pal2 */
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);                 /* id_LZ: SBZ 3 */
    if (flag(M68K_SR_Z)) {
        if (bset_m8(S1_v_obj6B, 0)) { sto_delete(a0); return; }   /* the lift is loaded already */
        wr16_flags(a0 + obGfx, 0x41F0);                 /* .isSBZ3: ArtTile_LZ_Block_2 | Tile_Pal3 */
        ccr_cmp(m68k_rd16(a0 + obX), 0xA80, 16);
        if (flag(M68K_SR_Z) && sto_respawn(a0) && btst(m68k_rd8(sto_respawn_entry()), 0)) {
            clr8(S1_v_obj6B);                           /* the lift moved already */
            sto_delete(a0);
            return;
        }
    }
    ori_m8(a0 + obRender, 4);                           /* .continueSetup */
    wr8_flags(a0 + obPriority, 4);
    wr16_flags(a0 + sto_origX, m68k_rd16(a0 + obX));
    wr16_flags(a0 + sto_origY, m68k_rd16(a0 + obY));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[3])); M68K.a[3] += 1;
    wr16_flags(a0 + sto_offset_max, M68K.d[0]);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    if (flag(M68K_SR_N)) {                              /* a sliding platform or the lift */
        and_b(D(0), 0x0F);
        wr8_flags(a0 + sto_switch, M68K.d[0]);
        wr8_flags(a0 + obSubtype, m68k_rd8(M68K.a[3]));
        ccr_cmp(m68k_rd8(M68K.a[3]), 5, 8);
        if (flag(M68K_SR_Z)) bset_m8(a0 + obRender, 4); /* sprite_customheight_bit */
        if (sto_respawn(a0)) bclr_m8(sto_respawn_entry(), 7);   /* .chkgone */
    }
    sto_action(a0);
}
