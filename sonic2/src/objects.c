/*
 * objects.c - the object loop (s2disasm: s2.asm RunObjects, RunObject, RunObjectsWhenPlayerIsDead,
 * RunObjectDisplayOnly; REV01, fixBugs = 0).
 *
 * RunObject calls each object by its code address (jsr (a1)): any object can be
 * original code or C. d7 is the loop counter in the register itself, read back after
 * every object: an object that changes d7 changes the loop, as in the original. Every address
 * and immediate checked against the ROM's bytes (nmd-disasm 15F9C-1600C).
 *
 * Also Sonic 2's own object helpers: DisplaySprite3 (the layer offset already in d0) and
 * AnimateSprite (not Sonic 1's). AllocateObject is in objman.c; the helpers shared with
 * Sonic 1 are in common/obj.c. Bus accesses and register/flag results match the originals.
 */
#include "sonic2.h"
#include "ssobjects.h"

#include "ccr.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

#define S2_Obj_Index        0x01600Cu
#define S2_DisplaySprite    0x0164F4u
#define Object_RAM          0xFFFFB000u   /* lea (Object_RAM).w: sign-extended */
#define OBJECT_SIZE         0x40u
enum { o_id = 0x00, o_render_flags = 0x01, o_routine = 0x24 };
enum { GameModeID_Demo = 0x08, GameModeID_Level = 0x0C };

static bool dbf7(void)
{
    uint16_t c = (uint16_t)(M68K.d[7] - 1);
    M68K.d[7] = set_w(M68K.d[7], c);
    return c != 0xFFFF;
}

bool run_objects_dropped;                               /* ssobjects.h */

/* RunObject: d7 + 1 objects from a0 (d0 = 0 on entry: move.b leaves its upper bytes); false
 * when an object dropped the return to it */
static bool run_object(void)
{
    do {
        move_b(D(0), m68k_rd8(M68K.a[0] + o_id));
        if (lo_b(M68K.d[0])) {
            add_w(D(0), M68K.d[0]);
            add_w(D(0), M68K.d[0]);
            M68K.a[1] = m68k_rd32(S2_Obj_Index - 4 + sext_w(lo_w(M68K.d[0])));
            call_routine(M68K.a[1]);                    /* jsr (a1) */
            if (run_objects_dropped) {
                run_objects_dropped = false;
                return false;
            }
            moveq(D(0), 0);
        }
        M68K.a[0] += OBJECT_SIZE;                       /* RunNextObject */
    } while (dbf7());
    return true;
}

/* RunObjectDisplayOnly: objects that exist and were on screen are displayed, not run */
static void run_object_display_only(void)
{
    do {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(M68K.a[0] + o_id));
        if (lo_b(M68K.d[0])) {
            uint8_t r = m68k_rd8(M68K.a[0] + o_render_flags);
            ccr_logic(r, 8);                            /* tst.b render_flags(a0) */
            if (r & 0x80) call_routine(S2_DisplaySprite);
        }
        M68K.a[0] += OBJECT_SIZE;
    } while (dbf7());
}

void abi_RunObjects(void)
{
    uint8_t t = m68k_rd8(S2_Teleport_flag);
    ccr_logic(t, 8);
    if (t) return;
    M68K.a[0] = Object_RAM;
    moveq(D(7), 0x7F);                                  /* $80 objects out of levels */
    moveq(D(0), 0);
    ccr_cmp(m68k_rd8(S2_Game_Mode), GameModeID_Demo, 8);
    if (!(M68K.sr & M68K_SR_Z)) {
        ccr_cmp(m68k_rd8(S2_Game_Mode), GameModeID_Level, 8);
        if (!(M68K.sr & M68K_SR_Z)) { run_object(); return; }
    }
    move_w(D(7), 0x8F);                                 /* $90 objects in levels */
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) { run_object(); return; }
    ccr_cmp(m68k_rd8(S2_MainCharacter + o_routine), 6, 8);
    if (M68K.sr & M68K_SR_C) { run_object(); return; }
    /* RunObjectsWhenPlayerIsDead: the reserved and level-only objects run, the rest paused */
    moveq(D(7), 0x0F);
    if (!run_object()) return;                          /* (none does in a level) */
    moveq(D(7), 0x6F);
    run_object_display_only();
    moveq(D(7), 0x0F);
    run_object();
}

#define SPRITELAYER_SIZE 0x80u

void abi_DisplaySprite3(void)
{
    uint32_t a = sext_w(GA_SPRITE_QUEUE & 0xFFFF);             /* lea (Object_Display_Lists).w,a1 */
    a += sext_w(M68K.d[0]);                                    /* adda.w d0,a1 */
    uint16_t count = m68k_rd16(a);                             /* cmpi.w #$7E,(a1) */
    ccr_cmp(count, SPRITELAYER_SIZE - 2, 16);
    if (count >= SPRITELAYER_SIZE - 2) {                       /* bhs.s .return */
        M68K.a[1] = a;
        return;
    }
    uint16_t v = m68k_rd16(a);                                 /* addq.w #2,(a1) */
    m68k_wr16(a, (uint16_t)(v + 2));
    ccr_add(v, 2, 16);
    M68K.a[1] = a + sext_w(m68k_rd16(a));                      /* adda.w (a1),a1 */
    uint16_t self = (uint16_t)M68K.a[0];
    m68k_wr16(M68K.a[1], self);                                /* move.w a0,(a1) */
    ccr_logic(self, 16);
}

/* ---- AnimateSprite: a0 = object, a1 = its animation script table ---------------------
 * Not Sonic 1's: the frame byte's low 7 bits are the mapping frame (Sonic 1: 5, the other
 * two the flips), the flips come from the status alone, $FC also restarts the frame timer
 * and $F9 advances the routine at $2A. */
enum { o_render = 0x01, o_frame = 0x1A, o_anim_frame = 0x1B, o_anim = 0x1C, o_prev_anim = 0x1D,
       o_duration = 0x1E, o_status = 0x22, o_routine2 = 0x25, o_routine3 = 0x2A };

static void addq_mem8(uint32_t a, uint8_t n)                  /* addq.b #n,<ea>: all flags */
{
    uint8_t v = m68k_rd8(a);
    m68k_wr8(a, (uint8_t)(v + n));
    ccr_add(v, n, 8);
}
static void move_mem8(uint32_t a, uint8_t v)                  /* move.b #v / Dn,<ea> */
{
    m68k_wr8(a, v);
    ccr_logic(v, 8);
}
static bool addq_d0_zero(void)                                /* addq.b #1,d0; bne.s */
{
    uint8_t b = (uint8_t)M68K.d[0];
    M68K.d[0] = set_b(M68K.d[0], (uint8_t)(b + 1));
    ccr_add(b, 1, 8);
    return (uint8_t)(b + 1) == 0;
}
static uint32_t at_d1(int off) { return M68K.a[1] + (uint32_t)off + sext_w(M68K.d[1]); }

/* Anim_Next: d0.b = the frame byte. */
static void anim_next(uint32_t a0)
{
    M68K.d[0] = set_b(M68K.d[0], (uint8_t)M68K.d[0] & 0x7F); /* andi.b #$7F,d0 */
    move_mem8(a0 + o_frame, (uint8_t)M68K.d[0]);              /* move.b d0,mapping_frame(a0) */
    M68K.d[1] = set_b(M68K.d[1], m68k_rd8(a0 + o_status));   /* move.b status(a0),d1 */
    M68K.d[1] = set_b(M68K.d[1], (uint8_t)M68K.d[1] & 3);    /* andi.b #3,d1 */
    uint8_t r = m68k_rd8(a0 + o_render);                      /* andi.b #$FC,render_flags(a0) */
    m68k_wr8(a0 + o_render, r & 0xFC);
    r = m68k_rd8(a0 + o_render);                              /* or.b d1,render_flags(a0) */
    m68k_wr8(a0 + o_render, r | (uint8_t)M68K.d[1]);
    addq_mem8(a0 + o_anim_frame, 1);                          /* addq.b #1,anim_frame(a0) */
}

void abi_AnimateSprite(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.d[0] = 0;                                            /* moveq #0,d0 */
    uint8_t anim = m68k_rd8(a0 + o_anim);                     /* move.b anim(a0),d0 */
    M68K.d[0] = anim;
    if (anim != m68k_rd8(a0 + o_prev_anim)) {                 /* cmp.b prev_anim(a0),d0 */
        m68k_wr8(a0 + o_prev_anim, anim);
        m68k_wr8(a0 + o_anim_frame, 0);
        m68k_wr8(a0 + o_duration, 0);
    }
    uint8_t t = m68k_rd8(a0 + o_duration);                    /* subq.b #1,anim_frame_duration(a0) */
    m68k_wr8(a0 + o_duration, (uint8_t)(t - 1));
    ccr_sub(t, 1, 8);
    if (!(M68K.sr & M68K_SR_N)) return;                       /* bpl.s Anim_Wait */

    M68K.d[0] = set_w(M68K.d[0], (uint16_t)(M68K.d[0] * 2));  /* add.w d0,d0 */
    M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + sext_w(M68K.d[0]))); /* adda.w (a1,d0.w),a1 */
    m68k_wr8(a0 + o_duration, m68k_rd8(M68K.a[1]));          /* move.b (a1),anim_frame_duration(a0) */
    M68K.d[1] = m68k_rd8(a0 + o_anim_frame);                  /* moveq #0,d1; move.b anim_frame(a0),d1 */
    M68K.d[0] = set_b(M68K.d[0], m68k_rd8(at_d1(1)));        /* move.b 1(a1,d1.w),d0 */
    if (!((uint8_t)M68K.d[0] & 0x80)) { anim_next(a0); return; }   /* bmi.s Anim_End_FF */

    if (addq_d0_zero()) {                                     /* $FF: restart */
        m68k_wr8(a0 + o_anim_frame, 0);
        M68K.d[0] = set_b(M68K.d[0], m68k_rd8(M68K.a[1] + 1));
        anim_next(a0);
        return;
    }
    if (addq_d0_zero()) {                                     /* $FE n: back n frames */
        uint8_t n = m68k_rd8(at_d1(2));
        M68K.d[0] = set_b(M68K.d[0], n);
        uint8_t f = m68k_rd8(a0 + o_anim_frame);              /* sub.b d0,anim_frame(a0) */
        m68k_wr8(a0 + o_anim_frame, (uint8_t)(f - n));
        M68K.d[1] = set_b(M68K.d[1], (uint8_t)((uint8_t)M68K.d[1] - n));   /* sub.b d0,d1 */
        M68K.d[0] = set_b(M68K.d[0], m68k_rd8(at_d1(1)));
        anim_next(a0);
        return;
    }
    if (addq_d0_zero()) {                                     /* $FD a: change animation */
        move_mem8(a0 + o_anim, m68k_rd8(at_d1(2)));
        return;
    }
    if (addq_d0_zero()) {                                     /* $FC: next routine */
        addq_mem8(a0 + o_routine, 2);
        m68k_wr8(a0 + o_duration, 0);
        addq_mem8(a0 + o_anim_frame, 1);
        return;
    }
    if (addq_d0_zero()) {                                     /* $FB: reset, clear 2nd routine */
        m68k_wr8(a0 + o_anim_frame, 0);
        m68k_clr8(a0 + o_routine2);
        ccr_logic(0, 8);
        return;
    }
    if (addq_d0_zero()) { addq_mem8(a0 + o_routine2, 2); return; }   /* $FA */
    if (addq_d0_zero()) addq_mem8(a0 + o_routine3, 2);        /* $F9 */
}

/* ---- MarkObjGone and its variants: unload an object $80 px past the camera's coarse x ---------- */

#define Two_player_mode         0xFFFFFFD8u
#define Camera_X_pos_coarse     0xFFFFF7DAu
#define Camera_X_pos_coarse_P2  0xFFFFF7DCu
#define Object_Respawn_Table    0xFFFFFC00u
enum { o_x_pos = 0x08, o_respawn_index = 0x23 };

static bool tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v != 0; }
static bool bhi(void) { return !(M68K.sr & M68K_SR_C) && !(M68K.sr & M68K_SR_Z); }

/* andi.w #mask,d0; sub.w (coarse).w,d0; cmpi.w #limit,d0: true when past it (bhi) */
static bool past(uint16_t mask, uint32_t coarse, uint16_t limit)
{
    and_w(D(0), mask);
    sub_w(D(0), m68k_rd16(coarse));
    cmp_w(M68K.d[0], limit);
    return bhi();
}

/* The object leaves: its respawn entry cleared (bit 7: loaded), then DeleteObject. */
static void gone(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.a[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    if (lo_b(M68K.d[0])) bclr_m8(M68K.a[2] + 2 + lo_b(M68K.d[0]), 7);
    jump_routine(S2_DeleteObject);
}

void abi_MarkObjGone(void)
{
    if (tst16(Two_player_mode)) { jump_routine(S2_DisplaySprite); return; }
    move_w(D(0), m68k_rd16(M68K.a[0] + o_x_pos));
    if (!past(0xFF80, Camera_X_pos_coarse, 0x280)) { jump_routine(S2_DisplaySprite); return; }
    gone();
}

/* d0: the x position to test */
void abi_MarkObjGone2(void)
{
    if (tst16(Two_player_mode)) { jump_routine(S2_DisplaySprite); return; }
    if (!past(0xFF80, Camera_X_pos_coarse, 0x280)) { jump_routine(S2_DisplaySprite); return; }
    gone();
}

/* not displayed when kept */
void abi_MarkObjGone3(void)
{
    if (tst16(Two_player_mode)) return;
    move_w(D(0), m68k_rd16(M68K.a[0] + o_x_pos));
    if (!past(0xFF80, Camera_X_pos_coarse, 0x280)) return;
    gone();
}

/* two players: kept while near either camera */
void abi_MarkObjGone_P2(void)
{
    move_w(D(0), m68k_rd16(M68K.a[0] + o_x_pos));
    and_w(D(0), 0xFF00);
    move_w(D(1), M68K.d[0]);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x300);
    if (!bhi()) { jump_routine(S2_DisplaySprite); return; }
    sub_w(D(1), m68k_rd16(Camera_X_pos_coarse_P2));
    cmp_w(M68K.d[1], 0x300);
    if (!bhi()) { jump_routine(S2_DisplaySprite); return; }
    gone();
}

void abi_MarkObjGone_P1(void)
{
    if (tst16(Two_player_mode)) { abi_MarkObjGone_P2(); return; }
    move_w(D(0), m68k_rd16(M68K.a[0] + o_x_pos));
    if (!past(0xFF80, Camera_X_pos_coarse, 0x280)) { jump_routine(S2_DisplaySprite); return; }
    gone();
}
