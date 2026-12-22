/*
 * steamspring.c - Sonic 2's object 42: Metropolis' steam spring (s2disasm Obj42; REV01,
 * fixBugs = 0). Init (the piston down $10), the piston (solid for each player on its own; a
 * player standing on it while it is up is launched: the speed, the twirl or not and its
 * direction by the subtype, the layer by the subtype; the cycle: waiting, rising with the
 * two puffs of steam, waiting, falling), and the steam puffs (their frames, hurting from
 * frame 3, gone at frame 7).
 *
 * Every register and flag as the original leaves them. The shared routines are called
 * through their JmpTo stubs like the original; the movem.l stack save is kept in C locals
 * (the contract leaves the stack range out). Every address and immediate checked against
 * the ROM's bytes (nmd-disasm 26634-2686C, 268FC-26920).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj42_Index             0x026642u
#define Obj42_MapUnc_2686C      0x02686Cu
#define JmpTo18_DisplaySprite   0x0268FCu
#define JmpTo30_DeleteObject    0x026902u
#define JmpTo7_AllocateObject   0x026908u
#define JmpTo18_MarkObjGone     0x02690Eu
#define JmpTo27_Adjust2PArtPointer 0x026914u
#define JmpTo2_SolidObject_Always_SingleCharacter 0x02691Au

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04,
       o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14,
       o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_anim = 0x1C,
       o_anim_frame_duration = 0x1E, o_collision_flags = 0x20, o_status = 0x22,
       o_routine = 0x24, o_routine_secondary = 0x25, o_flip_angle = 0x27, o_subtype = 0x28,
       o_flips_remaining = 0x2C, o_flip_speed = 0x2D, o_timer = 0x32, o_y_home = 0x34,
       o_offset = 0x36, o_jumping = 0x39, o_top_solid_bit = 0x3E, o_lrb_solid_bit = 0x3F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a)  { (void)m68k_rd8(a);  m68k_wr8(a, 0);  ccr_logic(0, 8); }

/* loc_2674C: a steam puff (the add / sub to a1's x happens even with no slot) */
static void puff(void)
{
    call_routine(JmpTo7_AllocateObject);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    addi_m8(a1 + o_routine, 4);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_home));
    mv8(a1 + o_anim_frame_duration, 7);
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, 0x2405);
    ori_m8(a1 + o_render_flags, 4);
    mv8(a1 + o_width_pixels, 0x18);
    mv8(a1 + o_priority, 4);
}

/* loc_2678E: the player at a1 launched while the piston is up */
static void launch(void)
{
    uint32_t a0 = A[0];
    ccr_cmp(m68k_rd8(a0 + o_routine_secondary), 2, 8);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = A[1];
    mv16(a1 + o_y_vel, 0xF600);
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_anim, 0x10);
    mv8(a1 + o_routine, 2);
    mv8(a1 + o_jumping, 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (flag(M68K_SR_N)) mv16(a1 + o_x_vel, 0);
    if (btst(M68K.d[0], 0)) {
        mv16(a1 + o_inertia, 1);
        mv8(a1 + o_flip_angle, 1);
        mv8(a1 + o_anim, 0);
        mv8(a1 + o_flips_remaining, 0);
        mv8(a1 + o_flip_speed, 4);
        if (!btst(M68K.d[0], 1)) mv8(a1 + o_flips_remaining, 1);
        if (btst(m68k_rd8(a1 + o_status), 0)) {
            neg_m8(a1 + o_flip_angle);
            neg_m16(a1 + o_inertia);
        }
    }
    and_b(D(0), 0x0C);
    cmp_b(M68K.d[0], 4);
    if (flag(M68K_SR_Z)) {
        mv8(a1 + o_top_solid_bit, 0x0C);
        mv8(a1 + o_lrb_solid_bit, 0x0D);
    }
    cmp_b(M68K.d[0], 8);
    if (flag(M68K_SR_Z)) {
        mv8(a1 + o_top_solid_bit, 0x0E);
        mv8(a1 + o_lrb_solid_bit, 0x0F);
    }
    move_w(D(0), 0xCC);
    jump_routine(S2_PlaySound);
}

/* the piston's height: home + offset */
static void set_height(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_offset));
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
}

/* the wait between moves */
static void wait(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (!flag(M68K_SR_N)) return;
    mv16(a0 + o_timer, 0x3B);
    addi_m8(a0 + o_routine_secondary, 2);
}

/* loc_26688 */
static void piston(void)
{
    uint32_t a0 = A[0];
    move_w(D(1), 0x1B);
    move_w(D(2), 0x10);
    move_w(D(3), 0x10);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t s1 = M68K.d[1], s2 = M68K.d[2], s3 = M68K.d[3], s4 = M68K.d[4];  /* movem.l */
    call_routine(JmpTo2_SolidObject_Always_SingleCharacter);
    if (btst(m68k_rd8(A[0] + o_status), 3)) launch();
    M68K.d[1] = s1; M68K.d[2] = s2; M68K.d[3] = s3; M68K.d[4] = s4;
    A[1] = Sidekick;
    moveq(D(6), 4);
    call_routine(JmpTo2_SolidObject_Always_SingleCharacter);
    if (btst(m68k_rd8(A[0] + o_status), 4)) launch();
    a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
    if (flag(M68K_SR_Z)) {
        wait();
    } else {
        sub_b(D(0), 2);
        if (flag(M68K_SR_Z)) {                      /* rising */
            sub_m16(a0 + o_offset, 8);
            if (flag(M68K_SR_Z)) {
                addi_m8(a0 + o_routine_secondary, 2);
                puff();
                add_m16(A[1] + o_x_pos, 0x28);
                puff();
                sub_m16(A[1] + o_x_pos, 0x28);
                bset_m8(A[1] + o_render_flags, 0);
            }
            set_height();
        } else {
            sub_b(D(0), 2);
            if (flag(M68K_SR_Z)) {
                wait();
            } else {                                /* falling */
                add_m16(a0 + o_offset, 8);
                ccr_cmp(m68k_rd16(a0 + o_offset), 0x10, 16);
                if (flag(M68K_SR_Z)) clr8(a0 + o_routine_secondary);
                set_height();
            }
        }
    }
    jump_routine(JmpTo18_MarkObjGone);
}

/* loc_2683A: a steam puff */
static void steam(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!flag(M68K_SR_N)) { jump_routine(JmpTo18_DisplaySprite); return; }
    mv8(a0 + o_anim_frame_duration, 7);
    mv8(a0 + o_collision_flags, 0);
    addi_m8(a0 + o_mapping_frame, 1);
    ccr_cmp(m68k_rd8(a0 + o_mapping_frame), 3, 8);
    if (flag(M68K_SR_Z)) mv8(a0 + o_collision_flags, 0xA6);
    ccr_cmp(m68k_rd8(a0 + o_mapping_frame), 7, 8);
    jump_routine(flag(M68K_SR_Z) ? JmpTo30_DeleteObject : JmpTo18_DisplaySprite);
}

void abi_Obj42(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj42_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj42_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x026648:                                  /* Init, then the piston */
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj42_MapUnc_2686C);
        mv16(a0 + o_art_tile, 0x6000);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        call_routine(JmpTo27_Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_mapping_frame, 7);
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        mv16(a0 + o_offset, 0x10);
        add_m16(a0 + o_y_pos, 0x10);
        piston();
        break;
    case 0x026688: piston(); break;
    case 0x02683A: steam(); break;
    default: jump_routine(t); break;
    }
}
