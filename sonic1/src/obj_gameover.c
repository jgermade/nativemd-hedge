/*
 * obj_gameover.c - the "GAME OVER" / "TIME OVER" cards (object $39; s1disasm: _incObj/39
 * Game Over.asm; REV01, FixBugs = 0): two halves slide in, then wait for A, B or C or 12
 * seconds; then the continue screen, the Sega screen, or (time over) the level again.
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A, obPriority = 0x18,
       obFrame = 0x1A, obTimeFrame = 0x1E, obRoutine = 0x24 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }

static void over_wait(uint32_t a0)
{
    move_b(D(0), m68k_rd8(S1_v_jpadpress1));
    and_b(D(0), 0x70);                                  /* btnABC */
    bool change = !flag(M68K_SR_Z);
    if (!change) {
        if (btst(m68k_rd8(a0 + obFrame), 0)) { abi_DisplaySprite(); return; }   /* the second half */
        uint16_t t = m68k_rd16(a0 + obTimeFrame);
        tst_w(t);
        if (t) { sub_m16(a0 + obTimeFrame, 1); abi_DisplaySprite(); return; }
    }
    uint8_t over = m68k_rd8(S1_f_timeover);             /* .changeMode */
    ccr_logic(over, 8);
    if (over) {                                         /* .restartLevel */
        m68k_clr32(S1_v_lamp_time); ccr_logic(0, 32);     /* REV01 */
        wr16_flags(S1_f_restart, 1);
    } else {
        wr8_flags(S1_v_gamemode, 0x14);                 /* id_Continue */
        uint8_t c = m68k_rd8(S1_v_continues);
        ccr_logic(c, 8);
        if (!c) wr8_flags(S1_v_gamemode, 0);            /* id_Sega */
    }
    abi_DisplaySprite();                                /* .display */
}

void obj_GameOverCard(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Over_Index, obRoutine);
    if (t == S1_Over_ChkPLC) {
        uint32_t p = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(p, 32);
        if (p) return;                                  /* the art is still loading */
        addi_m8(a0 + obRoutine, 2);                     /* Over_Main */
        wr16_flags(a0 + obX, 0x80 - 48);
        if (btst(m68k_rd8(a0 + obFrame), 0)) wr16_flags(a0 + obX, 0x80 + 320 + 48);
        wr16_flags(a0 + obScreenY, 0x80 + 224 / 2);     /* .moreSetup */
        m68k_wr32(a0 + obMap, S1_Map_Over); ccr_logic(S1_Map_Over, 32);
        wr16_flags(a0 + obGfx, 0x855E);                 /* ArtTile_Game_Over | Tile_Prio */
        wr8_flags(a0 + obRender, 0);                    /* sprite_cam_screen */
        wr8_flags(a0 + obPriority, 0);
        t = S1_Over_MoveIn;
    }
    if (t == S1_Over_MoveIn) {
        moveq(D(1), 0x10);
        ccr_cmp(m68k_rd16(a0 + obX), 0x80 + 320 / 2, 16);
        if (flag(M68K_SR_Z)) {                          /* .conjoined */
            wr16_flags(a0 + obTimeFrame, 12 * 60);
            addi_m8(a0 + obRoutine, 2);
            if (s1_fixbugs) over_wait(a0);              /* MOD(fixbugs): falls into Over_Wait */
            return;                                     /* FixBugs = 0 */
        }
        if (!flag(M68K_SR_C)) neg_w(D(1));
        add_m16(a0 + obX, lo_w(M68K.d[1]));             /* .updateXPos */
        abi_DisplaySprite();
    } else if (t == S1_Over_Wait) over_wait(a0);
    else jump_routine(t);
}
