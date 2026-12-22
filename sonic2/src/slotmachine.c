/*
 * slotmachine.c - Casino Night's slot machine (s2disasm: s2.asm SlotMachine and all its parts;
 * REV01, fixBugs = 0): it picks its three faces first, spins the reels until each comes to its
 * own, draws one reel per frame into VRAM and leaves the prize in rings.
 *
 * The cages play it (slotcage.c); CNZ's level event runs it every frame (events.c). Every
 * register and flag as the original leaves them. Every address, immediate and table checked
 * against the ROM's bytes (nmd-disasm 2BF24-2C41C).
 */
#include "objops.h"

/* SlotMachineVariables, at a4 */
#define SlotMachineVariables    W(0xFF4E)
enum { sm_routine = 0, sm_timer = 1, sm_index = 3,      /* the reel of this frame: 0, 4, 8 */
       sm_target1 = 4, sm_target23 = 5,                 /* the faces to come; then the prize (word) */
       sm_reel = 6 };                                   /* the three reels, 4 bytes each: */
enum { reel_pos = 0, reel_speed = 2, reel_routine = 3 };/* the face and the row, how fast */

#define Vint_runcount_mid       W(0xFE0E)
#define Vint_runcount_lo        W(0xFE0F)
#define Block_Table             W(0xA000)   /* where a reel is drawn (TempArray_LayerDef's end) */
#define SlotRingRewards         0x02C3E0u
#define SlotTargetValues        0x02C3ECu   /* chance, first face, second and third */
#define SlotSequence1           0x02C401u   /* each reel's faces, 8 bytes each */
#define SlotSequence2           0x02C409u
#define SlotSequence3           0x02C411u
#define ArtUnc_CNZSlotPics      0x04EEFEu

static uint8_t face_at(uint32_t sequence, uint32_t n) { return m68k_rd8(sequence + idx(n)); }

/* ---- the drawing ------------------------------------------------------------------------- */

static void pixel_row(void)                             /* a2 = the art of the row d3 of the reel a3 */
{
    move_w(D(0), M68K.d[3]);
    lsr_w(D(0), 8);
    and_w(D(0), 7);
    move_b(D(0), face_at(A[3], M68K.d[0]));
    and_w(D(0), 7);
    ror_w(D(0), 7);
    A[2] = ArtUnc_CNZSlotPics + idx(M68K.d[0]);
    move_w(D(0), M68K.d[3]);
    and_w(D(0), 0xF8);
    lsr_w(D(0), 1);
    A[2] += idx(M68K.d[0]);
}

static void draw_slot(void)                             /* the next reel turns by its speed */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[4] + sm_index));
    A[1] = A[4] + sm_reel + idx(M68K.d[0]);
    A[3] = SlotSequence1 + 2 * idx(M68K.d[0]);
    switch (lo_b(M68K.d[0])) {
    case 0: addi_m8(A[4] + sm_index, 4); move_w(D(2), 0xAA00); break;
    case 4: addi_m8(A[4] + sm_index, 4); move_w(D(2), 0xAC00); break;
    default:
        clr8(A[4] + sm_index);
        subi_m8(A[4] + sm_timer, 1);
        move_w(D(2), 0xAE00);
    }
    move_w(D(0), m68k_rd16(A[1]));
    move_b(D(1), m68k_rd8(A[1] + reel_speed));
    ext_w(D(1));
    sub_m16(A[1], lo_w(M68K.d[1]));
    move_w(D(3), m68k_rd16(A[1]));
    and_w(D(0), 0x7F8);
    and_w(D(3), 0x7F8);
    cmp_w(M68K.d[3], M68K.d[0]);
    if (f_eq()) return;
    pixel_row();
    A[1] = Block_Table;
    move_w(D(1), 31);
    do {                                                /* a row of 4 tiles */
        for (uint32_t i = 0x80; i <= 0x180; i += 0x80) mv32(A[1] + i, m68k_rd32(A[2] + i));
        mv32(A[1], m68k_rd32(A[2]));
        A[2] += 4;
        A[1] += 4;
        add_b(D(3), 8);
        if (f_eq()) {                                   /* the next face */
            add_w(D(3), 0x100);
            and_w(D(3), 0x700);
            pixel_row();
        }
    } while (dbra(D(1)));
    M68K.d[1] = Block_Table & 0xFFFFFF;
    if (tst16(Two_player_mode)) add_w(D(2), 0x4000);
    move_w(D(3), 0x100);
    call_routine(S2_QueueDMATransfer);
}

/* ---- the prize --------------------------------------------------------------------------- */

static void reward(void)                                /* the face d0's rings */
{
    add_w(D(0), M68K.d[0]);
    A[2] = SlotRingRewards;
    move_w(D(0), m68k_rd16(A[2] + idx(M68K.d[0])));
}
static void prize(uint32_t face, int times)             /* one or two of the wild 3s multiply */
{
    move_w(D(0), face);
    reward();
    if (times == 4) asl_w(D(0), 2);
    else if (times == 2) add_w(D(0), M68K.d[0]);
    mv16(A[4] + sm_target1, lo_w(M68K.d[0]));
}
static bool face_is(uint32_t d, uint8_t face) { cmp_b(d, face); return f_eq(); }
static bool first_is(uint8_t face) { cmp_m8(A[4] + sm_target1, face); return f_eq(); }

static void unmatched_first(void)
{
    cmp_b(M68K.d[3], M68K.d[2]);
    if (f_eq()) {                                       /* the second and the third */
        if (first_is(3)) { prize(M68K.d[2], 2); return; }
        if (face_is(M68K.d[2], 3)) {
            move_b(D(0), m68k_rd8(A[4] + sm_target1));
            and_w(D(0), 0x0F);
            reward();
            asl_w(D(0), 2);
            mv16(A[4] + sm_target1, lo_w(M68K.d[0]));
            return;
        }
    }
    moveq(D(1), 2);                                     /* two rings per bar */
    moveq(D(0), 0);
    if (first_is(5)) add_w(D(0), M68K.d[1]);
    if (face_is(M68K.d[2], 5)) add_w(D(0), M68K.d[1]);
    if (face_is(M68K.d[3], 5)) add_w(D(0), M68K.d[1]);
    mv16(A[4] + sm_target1, lo_w(M68K.d[0]));
    reward();                                           /* (falls into it: no use) */
}

static void choose_reward(void)
{
    move_b(D(2), m68k_rd8(A[4] + sm_target23));
    move_b(D(3), M68K.d[2]);
    and_w(D(2), 0xF0);
    lsr_w(D(2), 4);
    and_w(D(3), 0x0F);
    moveq(D(0), 0);
    cmp_b(M68K.d[2], m68k_rd8(A[4] + sm_target1));
    if (f_eq()) add_w(D(0), 4);
    cmp_b(M68K.d[3], m68k_rd8(A[4] + sm_target1));
    if (f_eq()) add_w(D(0), 8);
    switch (lo_w(M68K.d[0])) {
    case 12: prize(M68K.d[2], 1); return;
    case 8:                                             /* the first and the third */
        if (face_is(M68K.d[3], 3)) { prize(M68K.d[2], 4); return; }
        if (face_is(M68K.d[2], 3)) { prize(M68K.d[3], 2); return; }
        break;
    case 4:                                             /* the first and the second */
        if (face_is(M68K.d[2], 3)) { prize(M68K.d[3], 4); return; }
        if (face_is(M68K.d[3], 3)) { prize(M68K.d[2], 2); return; }
        break;
    }
    unmatched_first();
}

/* ---- the machine's states ---------------------------------------------------------------- */

static void start(void)                                 /* the reels anywhere, drawn once */
{
    A[1] = A[4];
    moveq(D(0), 8);
    do { clr16(A[1]); A[1] += 2; } while (dbra(D(0)));
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    mv8(A[4] + sm_reel, lo_b(M68K.d[0]));
    ror_b(D(0), 3);
    mv8(A[4] + sm_reel + 4, lo_b(M68K.d[0]));
    ror_b(D(0), 3);
    mv8(A[4] + sm_reel + 8, lo_b(M68K.d[0]));
    for (uint32_t i = 0; i < 12; i += 4) mv8(A[4] + sm_reel + 1 + i, 8);
    for (uint32_t i = 0; i < 12; i += 4) mv8(A[4] + sm_reel + reel_speed + i, 8);
    mv8(A[4] + sm_timer, 1);
    addi_m8(A[4] + sm_routine, 4);
}

static void stop_reels(void)
{
    for (uint32_t i = 0; i < 12; i += 4) clr16(A[4] + sm_reel + reel_speed + i);
}

static void draw_first(void)
{
    draw_slot();
    if (tst8(A[4] + sm_timer)) return;
    mv8(A[4] + sm_routine, 0x18);
    stop_reels();
}

static void random_speed(uint32_t reel)                 /* $2C to $33 */
{
    and_b(D(0), 7);
    sub_b(D(0), 4);
    add_b(D(0), 0x30);
    mv8(A[4] + reel + reel_speed, lo_b(M68K.d[0]));
}

static void choose_targets(void)                        /* played: the speeds and the faces */
{
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    random_speed(sm_reel);
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    ror_b(D(0), 4);
    random_speed(sm_reel + 4);
    move_b(D(0), m68k_rd8(Vint_runcount_mid));
    random_speed(sm_reel + 8);
    mv8(A[4] + sm_timer, 2);
    clr8(A[4] + sm_index);
    for (uint32_t i = 0; i < 12; i += 4) clr8(A[4] + sm_reel + reel_routine + i);
    addi_m8(A[4] + sm_routine, 4);
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    ror_b(D(0), 3);
    A[2] = SlotTargetValues;
    while (sub_b(D(0), m68k_rd8(A[2])), !f_cs()) A[2] += 3;
    cmp_m8(A[2], 0xFF);
    if (!f_eq()) {
        mv8(A[4] + sm_target1, m68k_rd8(A[2] + 1));
        mv8(A[4] + sm_target23, m68k_rd8(A[2] + 2));
        return;
    }
    move_b(D(1), M68K.d[0]);                            /* any three */
    and_w(D(1), 7);
    A[1] = SlotSequence1;
    mv8(A[4] + sm_target1, face_at(A[1], M68K.d[0]));   /* (not d1: past the table, a bug) */
    ror_b(D(0), 3);
    move_b(D(1), M68K.d[0]);
    and_w(D(1), 7);
    A[1] = SlotSequence2;
    move_b(D(2), face_at(A[1], M68K.d[1]));
    lsl_b(D(2), 4);
    ror_b(D(0), 3);
    and_w(D(0), 7);
    A[1] = SlotSequence3;
    or_b(D(2), face_at(A[1], M68K.d[0]));
    mv8(A[4] + sm_target23, lo_b(M68K.d[2]));
}

static void spin(void)                                  /* up to speed */
{
    draw_slot();
    if (tst8(A[4] + sm_timer)) return;
    for (uint32_t i = 0; i < 12; i += 4) addi_m8(A[4] + sm_reel + reel_speed + i, 0x30);
    move_b(D(0), m68k_rd8(Vint_runcount_lo));
    and_b(D(0), 0x0F);
    add_b(D(0), 0x0C);
    mv8(A[4] + sm_timer, lo_b(M68K.d[0]));
    clr8(A[4] + 2);
    addi_m8(A[4] + sm_routine, 4);
}

static void finish(void)
{
    stop_reels();
    clr8(A[4] + sm_timer);
    choose_reward();
    mv8(A[4] + sm_routine, 0x18);
}

static void target_face(void)                           /* d1 = this reel's face to come */
{
    move_w(D(1), m68k_rd16(A[4] + sm_target1));
    move_b(D(0), m68k_rd8(A[4] + sm_index));
    if (!f_eq()) lsr_w(D(1), lo_b(M68K.d[0]));
    and_w(D(1), 7);
    cmp_b(M68K.d[1], 5);
    if (f_gt()) sub_b(D(1), 2);
}
static void change_target(void)                         /* to the face d1 it stops at */
{
    uint32_t target = A[4] + sm_target1;
    move_w(D(2), 0xFFF0);
    and_w(D(1), 0x0F);
    move_b(D(0), m68k_rd8(A[4] + sm_index));
    if (!f_eq()) {
        lsl_w(D(1), lo_b(M68K.d[0]));
        rol_w(D(2), lo_b(M68K.d[0]));
    }
    andi_m16(target, lo_w(M68K.d[2]));
    uint16_t v = m68k_rd16(target);
    mv16(target, v | lo_w(M68K.d[1]));
    andi_m16(target, 0x777);
}

static void reel_turns(void)                            /* until its face is near */
{
    if (tst8(A[4] + sm_index)) {                        /* after the reel before it */
        cmp_m8(A[1] - 1, 8);
        if (f_lt()) return;
    } else {
        tst8(A[4] + sm_timer);
        if (!f_mi()) return;
    }
    target_face();
    move_w(D(0), m68k_rd16(A[1]));
    sub_w(D(0), 0xA0);
    lsr_w(D(0), 8);
    and_w(D(0), 7);
    move_b(D(0), face_at(A[3], M68K.d[0]));
    cmp_b(M68K.d[0], M68K.d[1]);
    if (!f_eq()) return;
    addi_m8(A[1] + reel_routine, 4);
    mv8(A[1] + reel_speed, 0x60);
}
static void reel_slows(void)                            /* until its face is there */
{
    target_face();
    move_w(D(0), m68k_rd16(A[1]));
    add_w(D(0), 0xF0);
    and_w(D(0), 0x700);
    lsr_w(D(0), 8);
    move_b(D(0), face_at(A[3], M68K.d[0]));
    cmp_b(M68K.d[1], M68K.d[0]);
    if (!f_eq()) {
        cmp_m8(A[1] + reel_speed, 0x20);
        if (f_hi()) subi_m8(A[1] + reel_speed, 0x0C);
        cmp_m8(A[1] + reel_speed, 0x18);
        if (!f_gt()) return;
        cmp_m8(A[1] + reel_pos + 1, 0x80);
        if (!f_hi()) subi_m8(A[1] + reel_speed, 2);
        return;
    }
    move_w(D(0), m68k_rd16(A[1]));                      /* back to its middle */
    add_w(D(0), 0x80);
    move_w(D(1), M68K.d[0]);
    and_w(D(1), 0x700);
    sub_w(D(1), 0x10);
    mv16(A[1], lo_w(M68K.d[1]));
    lsr_w(D(0), 8);
    and_w(D(0), 7);
    move_b(D(1), face_at(A[3], M68K.d[0]));
    change_target();
    mv8(A[1] + reel_speed, 0xF8);
    addi_m8(A[1] + reel_routine, 4);
}
static void reel_settles(void)
{
    if (tst8(A[1] + reel_pos + 1)) return;
    clr8(A[1] + reel_speed);
    addi_m8(A[1] + reel_routine, 4);
}

static void stop(void)                                  /* each reel at its face, in turn */
{
    draw_slot();
    bool all = true;
    for (uint32_t i = 0; i < 12 && all; i += 4) {
        cmp_m8(A[4] + sm_reel + reel_routine + i, 0x0C);
        all = f_eq();
    }
    if (all) { finish(); return; }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[4] + sm_index));
    A[1] = A[4] + sm_reel + idx(M68K.d[0]);
    A[3] = SlotSequence1;
    add_w(D(0), M68K.d[0]);
    A[3] += idx(M68K.d[0]);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[1] + reel_routine));
    switch (lo_b(M68K.d[0])) {
    case 0x0: reel_turns(); break;
    case 0x4: reel_slows(); break;
    case 0x8: reel_settles(); break;
    }
}

void abi_SlotMachine(void)
{
    A[4] = SlotMachineVariables;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[4] + sm_routine));
    switch (lo_b(M68K.d[0])) {
    case 0x00: start(); break;
    case 0x04: draw_first(); break;
    case 0x08: choose_targets(); break;
    case 0x0C: spin(); break;
    case 0x10: stop(); break;
    case 0x14: finish(); break;
    }                                                   /* 0x18: it waits to be played */
}
