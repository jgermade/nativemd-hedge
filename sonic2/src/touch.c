/*
 * touch.c - Sonic 2's object touch response (s2disasm TouchResponse and what it branches to;
 * REV01, fixBugs = 0): the player's hitbox against every dynamic object's collision size
 * (Touch_Sizes), the bosses' own hitboxes (BossSpecificCollision, Boss_DoCollision), and what
 * a touch does: rings and monitors, badniks (points, the explosion, the bounce), bosses' hits,
 * the special objects (bumpers, leaves, Yadrin's spikes, the rocket, balloons, WFZ plating),
 * getting hurt (HurtCharacter: the lost rings, the shield) and killed (KillCharacter).
 *
 * Check_CNZ_bumpers is cnzbumpers.c's. The pushes of d7 around the bosses'
 * checks only keep its low word (move.w); the C does the same without writing the stack, like
 * the bsr's. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 3F554-3FCC2).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define Current_Boss_ID         W(0xF7AA)
#define Boss_CollisionRoutine   W(0xF73F)
#define Two_player_mode         W(0xFFD8)
#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Chain_Bonus_counter     W(0xF7D0)
#define Debug_placement_mode    W(0xFE08)
#define MainCharacter           W(0xB000)
#define Dynamic_Object_RAM      W(0xB400)

#define Check_CNZ_bumpers       0x0174C8u
#define AddPoints2              0x040D42u
#define Touch_Sizes             0x03F600u
#define Enemy_Points            0x03F854u
#define BossCollision_Index     0x03FA48u
#define HTZ_x_offsets           0x03FAB0u   /* word_3FAB0 */
#define HTZ_widths              0x03FAC0u   /* byte_3FAC0 */
#define OOZ_offsets             0x03FC10u   /* word_3FC10 */

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_x = 0x08, o_mapframe_main = 0x0B,
       o_y = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14, o_htz_part = 0x15,
       o_y_radius = 0x16, o_mapping_frame = 0x1A, o_anim = 0x1C, o_collision_flags = 0x20,
       o_collision_property = 0x21, o_status = 0x22, o_routine = 0x24, o_routine_secondary = 0x25,
       o_status2 = 0x2B, o_invulnerable = 0x30, o_boss_hitcount2 = 0x32, o_boss_hurt_sonic = 0x38,
       o_parent = 0x3E };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool bhi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static uint8_t tst_m8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst_m16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool btst_m8(uint32_t a, unsigned bit) { return btst(m68k_rd8(a), bit); }
static void clr_m8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }
/* move.l #imm,dN */
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
/* cmpa.w #imm,a0 (the word sign-extended) */
static bool a0_is_main(void) { ccr_cmp(A[0], MainCharacter, 32); return flag(M68K_SR_Z); }
/* sf / st (ea): a write, no flags (the oracle reads nothing first, unlike clr) */
static void scc_m8(uint32_t a, uint8_t v) { m68k_wr8(a, v); }
static uint32_t at(uint32_t base, int d) { return base + sext_w(lo_w(M68K.d[d])); }

static void sonic_reset_on_floor_part2(void) { call_routine(S2_Sonic_ResetOnFloor_Part2); }

/* The sound of a hit: spikes' or the generic one. */
static void hurt_sound(void)
{
    move_w(D(0), 0xA3);                                            /* SndID_Hurt */
    cmp_b(m68k_rd8(A[2] + o_id), 0x36);                            /* ObjID_Spikes */
    if (flag(M68K_SR_Z)) move_w(D(0), 0xA6);                       /* SndID_HurtBySpikes */
    call_routine(S2_PlaySound);
    moveq(D(0), -1);
}

/* KillCharacter: a0 the player, a2 what killed him. */
void abi_KillCharacter(void)
{
    uint32_t a0 = A[0];
    if (tst_m16(Debug_placement_mode)) { moveq(D(0), -1); return; }
    clr_m8(a0 + o_status2);
    wr8_flags(a0 + o_routine, 6);                                  /* => Dead */
    sonic_reset_on_floor_part2();
    bset_m8(a0 + o_status, 1);
    wr16_flags(a0 + o_y_vel, 0xF900);
    wr16_flags(a0 + o_x_vel, 0);
    wr16_flags(a0 + o_inertia, 0);
    wr8_flags(a0 + o_anim, 0x18);                                  /* AniIDSonAni_Death */
    bset_m8(a0 + o_art_tile, 7);                                   /* high priority */
    hurt_sound();
}

/* HurtCharacter: a0 the player, a2 what hurt him. */
void abi_HurtCharacter(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(Ring_count));
    bool rings = true;
    if (!a0_is_main()) {
        if (!tst_m16(Two_player_mode)) rings = false;              /* Hurt_Sidekick */
        else move_w(D(0), m68k_rd16(Ring_count_2P));
    }
    if (rings) {
        if (!btst_m8(a0 + o_status2, 0)) {                         /* no shield */
            tst_w(M68K.d[0]);
            if (flag(M68K_SR_Z)) { abi_KillCharacter(); return; }
            call_routine(S2_AllocateObject);
            if (flag(M68K_SR_Z)) {                                 /* the lost rings */
                uint32_t a1 = A[1];
                wr8_flags(a1 + o_id, 0x37);                        /* ObjID_LostRings */
                wr16_flags(a1 + o_x, m68k_rd16(a0 + o_x));
                wr16_flags(a1 + o_y, m68k_rd16(a0 + o_y));
                wr16_flags(a1 + o_parent, (uint16_t)a0);
            }
        }
        bclr_m8(a0 + o_status2, 0);                                /* Hurt_Shield */
    }
    wr8_flags(a0 + o_routine, 4);                                  /* => Hurt */
    sonic_reset_on_floor_part2();
    bset_m8(a0 + o_status, 1);
    wr16_flags(a0 + o_y_vel, 0xFC00);
    wr16_flags(a0 + o_x_vel, 0xFE00);
    if (btst_m8(a0 + o_status, 6)) {                               /* under water */
        wr16_flags(a0 + o_y_vel, 0xFE00);
        wr16_flags(a0 + o_x_vel, 0xFF00);
    }
    move_w(D(0), m68k_rd16(a0 + o_x));                             /* Hurt_Reverse */
    cmp_w(M68K.d[0], m68k_rd16(A[2] + o_x));
    if (!flag(M68K_SR_C)) neg_m16(a0 + o_x_vel);
    wr16_flags(a0 + o_inertia, 0);
    wr8_flags(a0 + o_anim, 0x1A);                                  /* AniIDSonAni_Hurt2 */
    wr16_flags(a0 + o_invulnerable, 0x78);
    hurt_sound();
}

/* Touch_ChkHurt: hurt unless invincible or flashing (a1: the object). */
void abi_Touch_ChkHurt(void)
{
    uint32_t a0 = A[0];
    if (btst_m8(a0 + o_status2, 1) || tst_m16(a0 + o_invulnerable)) { moveq(D(0), -1); return; }
    A[2] = A[1];
    abi_HurtCharacter();
}

/* ---- Badniks and bosses ------------------------------------------------------------------------ */

static void touch_kill_enemy(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    bset_m8(a1 + o_status, 7);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(Chain_Bonus_counter));
    add_m16(Chain_Bonus_counter, 2);
    cmp_w(M68K.d[0], 6);
    if (!flag(M68K_SR_C)) moveq(D(0), 6);
    wr16_flags(a1 + o_parent, M68K.d[0]);
    move_w(D(0), m68k_rd16(at(Enemy_Points, 0)));
    cmp_w(m68k_rd16(Chain_Bonus_counter), 0x20);
    if (!flag(M68K_SR_C)) {
        move_w(D(0), 1000);
        wr16_flags(a1 + o_parent, 0x0A);
    }
    A[3] = sext_w((uint16_t)a0);                                   /* movea.w a0,a3 */
    call_routine(AddPoints2);
    a1 = A[1];
    wr8_flags(a1 + o_id, 0x27);                                    /* ObjID_Explosion */
    wr8_flags(a1 + o_routine, 0);
    if (tst_m16(a0 + o_y_vel) & 0x8000) { add_m16(a0 + o_y_vel, 0x100); return; }
    move_w(D(0), m68k_rd16(a0 + o_y));
    cmp_w(M68K.d[0], m68k_rd16(a1 + o_y));
    if (!flag(M68K_SR_C)) { sub_m16(a0 + o_y_vel, 0x100); return; }
    neg_m16(a0 + o_y_vel);
}

static void touch_enemy(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (!btst_m8(a0 + o_status2, 1)) {                             /* not invincible */
        cmp_b(m68k_rd8(a0 + o_anim), 9);                           /* spindash */
        if (!flag(M68K_SR_Z)) {
            cmp_b(m68k_rd8(a0 + o_anim), 2);                       /* roll */
            if (!flag(M68K_SR_Z)) { abi_Touch_ChkHurt(); return; }
        }
    }
    if (btst_m8(a1 + o_render_flags, 6)) {                         /* multi-sprite: a boss */
        if (!tst_m8(a1 + o_boss_hitcount2)) return;
        neg_m16(a0 + o_x_vel);
        neg_m16(a0 + o_y_vel);
        wr8_flags(a1 + o_collision_flags, 0);
        subi_m8(a1 + o_boss_hitcount2, 1);
        return;
    }
    if (!tst_m8(a1 + o_collision_property)) { touch_kill_enemy(); return; }
    neg_m16(a0 + o_x_vel);
    neg_m16(a0 + o_y_vel);
    wr8_flags(a1 + o_collision_flags, 0);
    subi_m8(a1 + o_collision_property, 1);
    if (!flag(M68K_SR_Z)) return;
    bset_m8(a1 + o_status, 7);
}

/* ---- Rings, monitors, special objects ---------------------------------------------------------- */

static void touch_monitor(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (tst_m16(a0 + o_y_vel) & 0x8000) {                          /* from below */
        move_w(D(0), m68k_rd16(a0 + o_y));
        sub_w(D(0), 0x10);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_y));
        if (flag(M68K_SR_C)) return;
        neg_m16(a0 + o_y_vel);
        wr16_flags(a1 + o_y_vel, 0xFE80);
        if (tst_m8(a1 + o_routine_secondary)) return;
        wr8_flags(a1 + o_routine_secondary, 4);
        return;
    }
    if (!a0_is_main() && !tst_m16(Two_player_mode)) return;
    cmp_b(m68k_rd8(a0 + o_anim), 2);
    if (!flag(M68K_SR_Z)) return;
    neg_m16(a0 + o_y_vel);
    wr8_flags(a1 + o_routine, 4);
    wr16_flags(a1 + o_parent, (uint16_t)a0);
}

/* loc_3FA00: bumpers and the like count touches (Tails' twice) */
static void count_touch(void)
{
    uint32_t a1 = A[1];
    move_w(D(1), (uint16_t)A[0]);
    sub_w(D(1), 0xB000);
    if (!flag(M68K_SR_Z)) addi_m8(a1 + o_collision_property, 1);
    addi_m8(a1 + o_collision_property, 1);
}

static void touch_yadrin(void)
{
    uint32_t a1 = A[1];
    sub_w(D(5), M68K.d[0]);
    cmp_w(M68K.d[5], 8);
    if (!flag(M68K_SR_C)) { touch_enemy(); return; }
    move_w(D(0), m68k_rd16(a1 + o_x));
    sub_w(D(0), 4);
    if (btst_m8(a1 + o_status, 0)) sub_w(D(0), 0x10);
    sub_w(D(0), M68K.d[2]);
    bool spikes;
    if (!flag(M68K_SR_C)) {
        cmp_w(M68K.d[0], M68K.d[4]);
        spikes = !bhi();
    } else {
        add_w(D(0), 0x18);
        spikes = flag(M68K_SR_C);
    }
    if (spikes) abi_Touch_ChkHurt();
    else touch_enemy();
}

static void touch_special(void)
{
    uint32_t a1 = A[1];
    move_b(D(1), m68k_rd8(a1 + o_collision_flags));
    and_b(D(1), 0x3F);
    static const uint8_t ids[] = { 0x06, 0x07, 0x0B, 0x0A, 0x0C, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1A, 0x21 };
    unsigned k;
    for (k = 0; k < sizeof ids; k++) {
        cmp_b(M68K.d[1], ids[k]);
        if (flag(M68K_SR_Z)) break;
    }
    switch (k < sizeof ids ? ids[k] : 0) {
    case 0x07:                                                     /* Eggman's rocket */
        wr8_flags(a1 + o_collision_property, 2);
        touch_enemy();
        return;
    case 0x0B:                                                     /* Touch_Caterkiller */
        bset_m8(a1 + o_status, 7);
        abi_Touch_ChkHurt();
        return;
    case 0x0C: touch_yadrin(); return;
    case 0x1A:                                                     /* MTZ boss balloons */
        wr8_flags(a1 + o_collision_property, 0xFF);
        touch_enemy();
        return;
    case 0x21: addi_m8(a1 + o_collision_property, 1); return;      /* WFZ plating */
    case 0: return;
    default: count_touch(); return;
    }
}

/* Touch_ChkValue: what the touched object (a1) is. */
static void touch_chk_value(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_b(D(1), m68k_rd8(a1 + o_collision_flags));
    and_b(D(1), 0xC0);
    if (flag(M68K_SR_Z)) { touch_enemy(); return; }
    cmp_b(M68K.d[1], 0xC0);
    if (flag(M68K_SR_Z)) { touch_special(); return; }
    ccr_logic(lo_b(M68K.d[1]), 8);                                 /* tst.b d1 */
    if (flag(M68K_SR_N)) { abi_Touch_ChkHurt(); return; }
    move_b(D(0), m68k_rd8(a1 + o_collision_flags));
    and_b(D(0), 0x3F);
    cmp_b(M68K.d[0], 6);
    if (flag(M68K_SR_Z)) { touch_monitor(); return; }
    move_w(D(0), m68k_rd16(MainCharacter + o_invulnerable));
    if (tst_m16(Two_player_mode)) move_w(D(0), m68k_rd16(a0 + o_invulnerable));
    cmp_w(M68K.d[0], 90);                                          /* a ring */
    if (!flag(M68K_SR_C)) return;
    wr8_flags(a1 + o_routine, 4);
    wr16_flags(a1 + o_parent, (uint16_t)a0);
}

/* ---- The hitboxes ---------------------------------------------------------------------------------- */

/* One axis: the object's position minus its extent (a2)+ against the player's edge (d2 / d3)
 * and size (d4 / d5). True when they overlap. */
static bool overlap(unsigned pos, int edge, int size)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[2]));
    A[2] += 1;
    move_w(D(0), m68k_rd16(A[1] + pos));
    sub_w(D(0), M68K.d[1]);
    sub_w(D(0), M68K.d[edge]);
    if (!flag(M68K_SR_C)) {
        cmp_w(M68K.d[0], M68K.d[size]);
        return !bhi();
    }
    add_w(D(1), M68K.d[1]);
    add_w(D(0), M68K.d[1]);
    return flag(M68K_SR_C);
}

/* The player's box: d2 left, d3 top, d4 width, d5 height; a1 the first object, d6 the count. */
static void player_box(void)
{
    uint32_t a0 = A[0];
    move_w(D(2), m68k_rd16(a0 + o_x));
    move_w(D(3), m68k_rd16(a0 + o_y));
    sub_w(D(2), 8);
    moveq(D(5), 0);
    move_b(D(5), m68k_rd8(a0 + o_y_radius));
    sub_b(D(5), 3);
    sub_w(D(3), M68K.d[5]);
    cmp_b(m68k_rd8(a0 + o_mapping_frame), 0x4D);                   /* Sonic's ducking frame */
    if (flag(M68K_SR_Z)) {
        add_w(D(3), 0x0C);
        moveq(D(5), 0x0A);
    }
    move_w(D(4), 0x10);
    add_w(D(5), M68K.d[5]);
    A[1] = Dynamic_Object_RAM;
    move_w(D(6), 0x6F);
}

/* dbf d6 over the objects; false at the end (moveq #0,d0) */
static bool next_object(void)
{
    A[1] += 0x40;
    uint16_t c = (uint16_t)(lo_w(M68K.d[6]) - 1);
    M68K.d[6] = set_w(M68K.d[6], c);
    if (c != 0xFFFF) return true;
    moveq(D(0), 0);
    return false;
}

/* Boss_DoCollision: the box at d0 (x), d7 (y), d1 (height:width) against the player's. */
static void boss_box(void (*touched)(void))
{
    sub_w(D(0), M68K.d[1]);
    sub_w(D(0), M68K.d[2]);
    if (!flag(M68K_SR_C)) {
        cmp_w(M68K.d[0], M68K.d[4]);
        if (bhi()) return;
    } else {
        add_w(D(1), M68K.d[1]);
        add_w(D(0), M68K.d[1]);
        if (!flag(M68K_SR_C)) return;
    }
    swap_l(D(1));
    sub_w(D(7), M68K.d[1]);
    sub_w(D(7), M68K.d[3]);
    if (!flag(M68K_SR_C)) {
        cmp_w(M68K.d[7], M68K.d[5]);
        if (bhi()) return;
    } else {
        add_w(D(1), M68K.d[1]);
        add_w(D(7), M68K.d[1]);
        if (!flag(M68K_SR_C)) return;
    }
    touched();
}
/* loc_3FCA4: OOZ's boss bounces the player */
static void bounce(void)
{
    neg_m16(A[0] + o_x_vel);
    neg_m16(A[0] + o_y_vel);
}

static void boss_xy(void)
{
    move_w(D(0), m68k_rd16(A[1] + o_x));
    move_w(D(7), m68k_rd16(A[1] + o_y));
}
static void boss_flags(void) { move_b(D(0), m68k_rd8(A[1] + o_collision_flags)); }
static void restore_d7(uint16_t d7) { move_w(D(7), d7); }
static void hurt_sonic_flag(void)
{
    cmp_w(m68k_rd16(A[0] + o_invulnerable), 0x78);
    if (flag(M68K_SR_Z)) scc_m8(A[1] + o_boss_hurt_sonic, 0xFF);
}

static void boss_htz(void)
{
    if (!tst_m8(Boss_CollisionRoutine)) return;
    uint16_t d7 = lo_w(M68K.d[7]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[1] + o_htz_part));
    sub_b(D(1), 2);
    cmp_b(M68K.d[1], 7);
    bool gt = !flag(M68K_SR_Z) && (flag(M68K_SR_N) == flag(M68K_SR_V));
    if (!gt) {
        move_w(D(7), M68K.d[1]);
        add_w(D(7), M68K.d[7]);
        move_w(D(0), m68k_rd16(A[1] + o_x));
        if (btst_m8(A[1] + o_render_flags, 0)) add_w(D(0), m68k_rd16(at(HTZ_x_offsets, 7)));
        else sub_w(D(0), m68k_rd16(at(HTZ_x_offsets, 7)));
        move_b(D(1), m68k_rd8(at(HTZ_widths, 1)));
        move_l(D(1), M68K.d[1] | 0x40000);
        move_w(D(7), m68k_rd16(A[1] + o_y));
        sub_w(D(7), 0x1C);
        boss_box(abi_Touch_ChkHurt);
    }
    restore_d7(d7);
    boss_flags();
}

static void boss_arz(void)
{
    uint16_t d7 = lo_w(M68K.d[7]);
    boss_xy();
    if (tst_m8(Boss_CollisionRoutine)) {
        add_w(D(7), 4);
        sub_w(D(0), 0x50);
        if (btst_m8(A[1] + o_render_flags, 0)) add_w(D(0), 0xA0);
        move_l(D(1), 0x140010);
        boss_box(abi_Touch_ChkHurt);
    }
    restore_d7(d7);
    boss_flags();
}

static void boss_mcz(void)
{
    scc_m8(A[1] + o_boss_hurt_sonic, 0);
    cmp_b(m68k_rd8(Boss_CollisionRoutine), 1);
    uint16_t d7 = lo_w(M68K.d[7]);
    if (flag(M68K_SR_N) == flag(M68K_SR_V)) {                      /* diggers to the side */
        boss_xy();
        add_w(D(7), 4);
        sub_w(D(0), 0x30);
        if (btst_m8(A[1] + o_render_flags, 0)) add_w(D(0), 0x60);
        move_l(D(1), 0x40004);
        boss_box(abi_Touch_ChkHurt);
    } else {                                                       /* BossCollision_MCZ2: up */
        A[5] = 0x14;
        A[4] = 0;
        do {
            boss_xy();
            sub_w(D(7), 0x20);
            add_w(D(0), (uint16_t)A[5]);
            move_l(D(1), 0x100004);
            boss_box(abi_Touch_ChkHurt);
            A[5] = 0xFFFFFFECu;
            A[4] += 1;
            ccr_cmp(A[4], 1, 32);
        } while (flag(M68K_SR_Z));
    }
    restore_d7(d7);
    boss_flags();
    hurt_sonic_flag();
}

static void boss_cnz(void)
{
    if (tst_m8(Boss_CollisionRoutine)) {
        uint16_t d7 = lo_w(M68K.d[7]);
        boss_xy();
        add_w(D(7), 0x28);
        move_l(D(1), 0x80010);
        cmp_b(m68k_rd8(Boss_CollisionRoutine), 1);
        if (!flag(M68K_SR_Z)) {
            move_w(D(1), 0x20);
            sub_w(D(7), 8);
            add_w(D(0), 4);
        }
        boss_box(abi_Touch_ChkHurt);
        restore_d7(d7);
    }
    boss_flags();
}

static void boss_ooz(void)
{
    cmp_b(m68k_rd8(Boss_CollisionRoutine), 1);
    if (flag(M68K_SR_N) != flag(M68K_SR_V)) { boss_flags(); return; }
    uint16_t d7 = lo_w(M68K.d[7]);
    if (flag(M68K_SR_Z)) {                                         /* loc_3FC1C */
        boss_xy();
        moveq(D(1), 0x10);
        if (btst_m8(A[1] + o_render_flags, 0)) neg_w(D(1));
        sub_w(D(0), M68K.d[1]);
        move_l(D(1), 0x8000C);
        boss_box(bounce);
        restore_d7(d7);
        move_b(D(0), 0);
        return;
    }
    boss_xy();
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[1] + o_mapframe_main));
    sub_b(D(1), 2);
    add_w(D(1), M68K.d[1]);
    if (btst_m8(A[1] + o_render_flags, 0)) add_w(D(0), m68k_rd16(at(OOZ_offsets, 1)));
    else sub_w(D(0), m68k_rd16(at(OOZ_offsets, 1)));
    sub_w(D(7), m68k_rd16(at(OOZ_offsets + 2, 1)));
    move_l(D(1), 0x60008);
    boss_box(abi_Touch_ChkHurt);
    restore_d7(d7);
    move_w(D(0), 0);
}

/* BossSpecificCollision: size $F objects during a boss fight get the boss' own boxes. */
static void boss_specific(void)
{
    cmp_b(M68K.d[0], 0x0F);
    if (!flag(M68K_SR_Z)) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Boss_ID));
    if (flag(M68K_SR_Z)) return;
    sub_w(D(0), 1);
    add_w(D(0), M68K.d[0]);
    uint16_t id = lo_w(M68K.d[0]);
    move_w(D(0), m68k_rd16(at(BossCollision_Index, 0)));
    switch (id >> 1) {
    case 0: case 1: case 6: boss_flags(); return;                  /* EHZ, CPZ, MTZ */
    case 2: boss_htz(); return;
    case 3: boss_arz(); return;
    case 4: boss_mcz(); return;
    case 5: boss_cnz(); return;
    case 7: boss_ooz(); return;
    case 8: return;                                                /* return_3FA5E */
    default: nmd_fatal("BossSpecificCollision: boss %u", (id >> 1) + 1u);
    }
}

static void touch_boss(void)
{
    A[3] = Touch_Sizes;
    player_box();
    do {
        move_b(D(0), m68k_rd8(A[1] + o_collision_flags));
        if (flag(M68K_SR_Z)) continue;
        boss_specific();
        and_w(D(0), 0x3F);
        if (flag(M68K_SR_Z)) continue;
        add_w(D(0), M68K.d[0]);
        A[2] = at(A[3], 0);
        if (overlap(o_x, 2, 4) && overlap(o_y, 3, 5)) { touch_chk_value(); return; }
    } while (next_object());
}

void abi_TouchResponse(void)
{
    call_routine(S2_Touch_Rings);
    cmp_b(m68k_rd8(Current_Zone), 0x0C);                           /* casino_night_zone */
    if (flag(M68K_SR_Z)) call_routine(Check_CNZ_bumpers);
    if (tst_m8(Current_Boss_ID)) { touch_boss(); return; }
    player_box();
    do {
        move_b(D(0), m68k_rd8(A[1] + o_collision_flags));
        if (flag(M68K_SR_Z)) continue;
        and_w(D(0), 0x3F);
        add_w(D(0), M68K.d[0]);
        A[2] = at(Touch_Sizes, 0);
        if (overlap(o_x, 2, 4) && overlap(o_y, 3, 5)) { touch_chk_value(); return; }
    } while (next_object());
}
