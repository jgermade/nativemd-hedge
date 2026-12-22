/*
 * obj_shield.c - the shield and the invincibility stars (object $38; s1disasm: _incObj/38
 * Shield and Invincibility.asm, UnusedOptimization = 0): the shield follows Sonic and hides
 * while he is invincible; the four stars trail behind him along his recorded positions.
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obPriority = 0x18,
    obActWid = 0x19, obAnim = 0x1C, obStatus = 0x22, obRoutine = 0x24, stars_lag = 0x30,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }

static void animate_display(uint32_t a0)               /* Sonic's status, the animation, display */
{
    wr8_flags(a0 + obStatus, m68k_rd8(S1_v_player + obStatus));
    M68K.a[1] = S1_Ani_Shield;
    abi_AnimateSprite();
    if (s1_transparency) s1_transparency_frame0(a0);   /* MOD(transparency): no blink */
    abi_DisplaySprite();
}

void obj_ShieldItem(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Shi_Index, obRoutine);
    if (t == S1_Shi_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Shield);
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obActWid, 32 / 2);
        if (tst8(a0 + obAnim)) {                        /* the stars */
            addi_m8(a0 + obRoutine, 2);
            wr16_flags(a0 + obGfx, 0x055C);             /* ArtTile_Invincibility */
        } else wr16_flags(a0 + obGfx, 0x0541);          /* ArtTile_Shield */
    } else if (t == S1_Shi_Shield) {
        if (tst8(S1_v_invinc)) return;                  /* hidden while invincible */
        if (!tst8(S1_v_shield)) { abi_DeleteObject(); return; }   /* lost */
        wr16_flags(a0 + obX, m68k_rd16(S1_v_player + obX));
        wr16_flags(a0 + obY, m68k_rd16(S1_v_player + obY));
        animate_display(a0);
    } else if (t == S1_Shi_Stars) {
        if (!tst8(S1_v_invinc)) { abi_DeleteObject(); return; }   /* Shi_Start_Delete */
        move_w(D(0), m68k_rd16(S1_v_trackpos));
        move_b(D(1), m68k_rd8(a0 + obAnim));
        sub_b(D(1), 1);                                 /* the star: 0-3 */
        lsl_b(D(1), 3);                                 /* .trail: * 24 + 4 */
        move_b(D(2), M68K.d[1]);
        add_b(D(1), M68K.d[1]);
        add_b(D(1), M68K.d[2]);
        add_b(D(1), 4);
        sub_b(D(0), M68K.d[1]);
        move_b(D(1), m68k_rd8(a0 + stars_lag));
        sub_b(D(0), M68K.d[1]);                         /* further back by the lag */
        add_b(D(1), 4);
        cmp_b(M68K.d[1], 6 * 4);
        if (!flag(M68K_SR_C)) moveq(D(1), 0);
        wr8_flags(a0 + stars_lag, M68K.d[1]);           /* .updateLag */
        M68K.a[1] = sext_w(S1_v_tracksonic & 0xFFFF);   /* .updateStars */
        M68K.a[1] += sext_w(M68K.d[0]);
        wr16_flags(a0 + obX, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
        wr16_flags(a0 + obY, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;
        animate_display(a0);
    } else jump_routine(t);
}
