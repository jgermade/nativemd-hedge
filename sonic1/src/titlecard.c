/*
 * titlecard.c - the zone title cards (object $34; s1disasm: _incObj/34 Title Cards.asm,
 * FixBugs = 0): the root object makes the four cards (zone name, "ZONE", "ACT n", the oval)
 * in its own slot and the next three, they slide in, wait a second, slide out; the level
 * name card queues the explosion and animal art when it leaves.
 * Registers as the original (a1 walks the four slots); bus accesses one for one; flags as
 * the original leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
    obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obTimeFrame = 0x1E, obRoutine = 0x24,
    card_mainX = 0x30, card_finalX = 0x32, object_size = 0x40,
    id_TitleCard = 0x34, plcid_Explode = 0x02, plcid_GHZAnimals = 0x15,
};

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
static uint16_t rd16_inc(uint32_t *a) { uint16_t v = m68k_rd16(*a); *a += 2; return v; }
static uint8_t rd8_inc(uint32_t *a) { uint8_t v = m68k_rd8(*a); *a += 1; return v; }

/* Card_LoadForZone (routine 0): set up the four cards, then fall into Card_MoveIn. */
static void card_load_for_zone(void)
{
    A(1) = A(0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0103, 16);          /* id_LZ_act4 (SBZ 3) */
    if (flag(M68K_SR_Z)) moveq(D(0), 5);
    move_w(D(2), M68K.d[0]);                            /* frame of the zone name */
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0502, 16);          /* id_FZ */
    if (flag(M68K_SR_Z)) {
        moveq(D(0), 6);
        moveq(D(2), 0x0B);                              /* "FINAL" */
    }
    A(3) = S1_Card_ConData;
    lsl_w(D(0), 4);
    A(3) += sext_w(M68K.d[0]);
    A(2) = S1_Card_ItemData;
    moveq(D(1), 4 - 1);
    do {
        m68k_wr8(A(1) + obID, id_TitleCard);            /* _move.b: no flags needed, but move sets them */
        ccr_logic(id_TitleCard, 8);
        wr16_flags(A(1) + obX, m68k_rd16(A(3)));
        wr16_flags(A(1) + card_finalX, rd16_inc(&A(3)));
        wr16_flags(A(1) + card_mainX, rd16_inc(&A(3)));
        wr16_flags(A(1) + obScreenY, rd16_inc(&A(2)));
        wr8_flags(A(1) + obRoutine, rd8_inc(&A(2)));
        move_b(D(0), rd8_inc(&A(2)));                   /* frame */
        if (flag(M68K_SR_Z)) move_b(D(0), M68K.d[2]);   /* the zone name */
        cmp_b(M68K.d[0], 7);                            /* the act number? */
        if (flag(M68K_SR_Z)) {
            add_b(D(0), m68k_rd8(S1_v_act));
            ccr_cmp(m68k_rd8(S1_v_act), 3, 8);          /* act4 (SBZ 3): "3" */
            if (flag(M68K_SR_Z)) sub_b(D(0), 1);
        }
        wr8_flags(A(1) + obFrame, M68K.d[0]);
        wr32_flags(A(1) + obMap, S1_Map_Card);
        wr16_flags(A(1) + obGfx, S1_ArtTile_Title_Card | 0x8000);   /* Tile_Prio */
        wr8_flags(A(1) + obActWid, 240 / 2);
        wr8_flags(A(1) + obRender, 0);                  /* sprite_cam_screen */
        wr8_flags(A(1) + obPriority, 0);
        wr16_flags(A(1) + obTimeFrame, 1 * 60);
        A(1) += object_size;
    } while (dbf(1));
}

/* The X check after a move: on screen (0 <= X < $200, FixBugs = 0) it is displayed. */
static void display_if_on_screen(void)
{
    move_w(D(0), m68k_rd16(A(0) + obX));
    if (flag(M68K_SR_N)) return;
    cmp_w(M68K.d[0], 0x80 + 320 + 64);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): $50 < X <= $200 */
        if ((int16_t)lo_w(M68K.d[0]) > 0x80 + 320 + 64) return;          /* bgt.s .return */
        cmp_w(M68K.d[0], 0x80 - 64 + 16);
        if ((int16_t)lo_w(M68K.d[0]) > 0x80 - 64 + 16) abi_DisplaySprite();   /* bgt.w */
        return;
    }
    if (!flag(M68K_SR_C)) return;                       /* bhs.s .return */
    abi_DisplaySprite();
}

/* Move obX toward the word at target by speed (Card_MoveIn / Card_MoveOut). */
static void move_toward(uint32_t target, int8_t speed)
{
    moveq(D(1), speed);
    move_w(D(0), m68k_rd16(A(0) + target));
    cmp_w(M68K.d[0], m68k_rd16(A(0) + obX));
    if (flag(M68K_SR_Z)) return;
    if (flag(M68K_SR_N) != flag(M68K_SR_V)) neg_w(D(1));   /* bge not taken: from the right */
    add_m16(A(0) + obX, lo_w(M68K.d[1]));
}

static void card_move_in(void)                          /* routine 2 */
{
    move_toward(card_mainX, 0x10);
    display_if_on_screen();
}

static void card_move_out(void)
{
    uint8_t r = m68k_rd8(A(0) + obRender);
    ccr_logic(r, 8);
    if (r & 0x80) {                                     /* on screen: keep moving */
        moveq(D(1), 2 * 0x10);
        move_w(D(0), m68k_rd16(A(0) + card_finalX));
        cmp_w(M68K.d[0], m68k_rd16(A(0) + obX));
        if (!flag(M68K_SR_Z)) {
            if (flag(M68K_SR_N) != flag(M68K_SR_V)) neg_w(D(1));
            add_m16(A(0) + obX, lo_w(M68K.d[1]));
            display_if_on_screen();
            return;
        }
    }
    ccr_cmp(m68k_rd8(A(0) + obRoutine), 4, 8);          /* Card_ChangeArt: the level name? */
    if (flag(M68K_SR_Z)) {
        moveq(D(0), plcid_Explode);
        abi_AddPLC();
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_zone));
        add_w(D(0), plcid_GHZAnimals);
        abi_AddPLC();
    }
    abi_DeleteObject();                                 /* Card_Delete */
}

static void card_wait(void)                             /* routines 4 and 6 */
{
    uint16_t t = m68k_rd16(A(0) + obTimeFrame);
    ccr_logic(t, 16);
    if (t == 0) { card_move_out(); return; }
    sub_m16(A(0) + obTimeFrame, 1);
    abi_DisplaySprite();
}

void obj_TitleCard(void)
{
    uint32_t t = s1_routine_target(S1_Card_Index, obRoutine);   /* jmp Card_Index(pc,d1.w) */
    if (t == S1_Card_LoadForZone) { card_load_for_zone(); card_move_in(); }
    else if (t == S1_Card_MoveIn) card_move_in();
    else if (t == S1_Card_Wait) card_wait();
    else jump_routine(t);
}
