/*
 * dust.c - Sonic 2's object 08: ARZ's water splash, the spin dash dust and the skid dust
 * (s2disasm Obj08 and Obj08_LoadDustOrSplashArt; REV01, fixBugs = 0). Init (Sonic's or
 * Tails' dust; Tails alone keeps Sonic's art), the display modes (splash at the water level,
 * the spin dash's while charging, the skid's), the skid dust spawner (a new puff every four
 * frames while the parent's animation is SonAni_Stop) and the art's DMA by mapping frame.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM
 * like the original. AnimateSprite, DisplaySprite, DeleteObject, AllocateObject,
 * Adjust2PArtPointer and QueueDMATransfer are called by address. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 1DD20-1DF40).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Water_Level_1       W(0xF646)
#define Player_mode         W(0xFF70)
#define Sonic_Dust          W(0xD100)

#define Obj08_Index         0x01DD2Eu
#define Obj08_DisplayModes  0x01DDA4u
#define Obj08_MapUnc_1DF5E  0x01DF5Eu
#define Obj08_MapRUnc_1E074 0x01E074u
#define Ani_obj08           0x01DF38u
#define ArtUnc_SplashAndDust 0x071FFCu
#define Adjust2PArtPointer  0x016D6Eu
#define QueueDMATransfer    0x00144Eu

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_anim = 0x1C, o_prev_anim = 0x1D, o_status = 0x22, o_routine = 0x24, o_air_left = 0x28,
       o_spindash_flag = 0x39, o_prev_frame = 0x30, o_dust_timer = 0x32, o_tails = 0x34,
       o_vram_address = 0x3C, o_parent = 0x3E };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n) { uint16_t c = (uint16_t)(lo_w(M68K.d[n]) - 1); M68K.d[n] = set_w(M68K.d[n], c); return c != 0xFFFF; }
/* move to memory: write, then the flags */
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void andi_m16(uint32_t a, uint16_t m) { uint16_t v = (uint16_t)(m68k_rd16(a) & m); m68k_wr16(a, v); ccr_logic(v, 16); }
static void ori_m16(uint32_t a, uint16_t m)  { uint16_t v = (uint16_t)(m68k_rd16(a) | m); m68k_wr16(a, v); ccr_logic(v, 16); }
static void andi_m8(uint32_t a, uint8_t m)   { uint8_t v = (uint8_t)(m68k_rd8(a) & m); m68k_wr8(a, v); ccr_logic(v, 8); }

/* Obj08_LoadDustOrSplashArt: the frame's DPLC entries by DMA when the frame changed */
static void load_art(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    cmp_b(M68K.d[0], m68k_rd8(a0 + o_prev_frame));
    if (flag(M68K_SR_Z)) return;
    mv8(a0 + o_prev_frame, (uint8_t)M68K.d[0]);
    A[2] = Obj08_MapRUnc_1E074;
    add_w(D(0), M68K.d[0]);
    A[2] += sext_w(m68k_rd16(A[2] + sext_w(lo_w(M68K.d[0]))));
    move_w(D(5), m68k_rd16(A[2]));
    A[2] += 2;
    sub_w(D(5), 1);
    if (flag(M68K_SR_N)) return;
    move_w(D(4), m68k_rd16(a0 + o_vram_address));
    do {
        moveq(D(1), 0);
        move_w(D(1), m68k_rd16(A[2]));
        A[2] += 2;
        move_w(D(3), M68K.d[1]);
        lsr_w(D(3), 8);
        and_w(D(3), 0xF0);
        add_w(D(3), 0x10);
        and_w(D(1), 0xFFF);
        lsl_l(D(1), 5);
        add_l(D(1), ArtUnc_SplashAndDust);
        move_w(D(2), M68K.d[4]);
        add_w(D(4), M68K.d[3]);
        add_w(D(4), M68K.d[3]);
        call_routine(QueueDMATransfer);
    } while (dbf(5));
}

static void display(void)
{
    A[1] = Ani_obj08;
    call_routine(S2_AnimateSprite);
    load_art();
    jump_routine(S2_DisplaySprite);
}

static void reset_mode(void) { mv8(A[0] + o_anim, 0); }

static void md_splash(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_y_pos, m68k_rd16(Water_Level_1));
    if (tst8(a0 + o_prev_anim)) { display(); return; }
    mv16(a0 + o_x_pos, m68k_rd16(A[2] + o_x_pos));
    mv8(a0 + o_status, 0);
    andi_m16(a0 + o_art_tile, 0x7FFF);
    display();
}

static void md_spindash(void)
{
    uint32_t a0 = A[0], a2 = A[2];
    cmp_b(m68k_rd8(a2 + o_air_left), 12);
    if (flag(M68K_SR_C)) { reset_mode(); return; }
    cmp_b(m68k_rd8(a2 + o_routine), 4);
    if (!flag(M68K_SR_C)) { reset_mode(); return; }
    if (!tst8(a2 + o_spindash_flag)) { reset_mode(); return; }
    mv16(a0 + o_x_pos, m68k_rd16(a2 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a2 + o_y_pos));
    mv8(a0 + o_status, m68k_rd8(a2 + o_status));
    andi_m8(a0 + o_status, 1);
    if (tst8(a0 + o_tails)) sub_m16(a0 + o_y_pos, 4);
    if (tst8(a0 + o_prev_anim)) { display(); return; }
    andi_m16(a0 + o_art_tile, 0x7FFF);
    if (tst16(a2 + o_art_tile) & 0x8000) ori_m16(a0 + o_art_tile, 0x8000);
    display();
}

static void md_skid(void)
{
    cmp_b(m68k_rd8(A[2] + o_air_left), 12);
    if (flag(M68K_SR_C)) { reset_mode(); return; }
    display();
}

static void obj08_main(void)
{
    uint32_t a0 = A[0];
    A[2] = sext_w(m68k_rd16(a0 + o_parent));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(Obj08_DisplayModes + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = Obj08_DisplayModes + sext_w(lo_w(M68K.d[1]));
    switch (target) {
    case 0x01DE28: display(); break;
    case 0x01DDAC: md_splash(); break;
    case 0x01DDCC: md_spindash(); break;
    case 0x01DE20: md_skid(); break;
    default:       jump_routine(target); break;
    }
}

static void obj08_init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj08_MapUnc_1DF5E);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 1);
    mv8(a0 + o_width_pixels, 0x10);
    mv16(a0 + o_art_tile, 0x049C);
    mv16(a0 + o_parent, 0xB000);
    mv16(a0 + o_vram_address, 0x9380);
    ccr_cmp(a0, Sonic_Dust, 32);                        /* cmpa.w #Sonic_Dust,a0 */
    if (!flag(M68K_SR_Z)) {
        mv8(a0 + o_tails, 1);
        cmp_w(m68k_rd16(Player_mode), 2);
        if (!flag(M68K_SR_Z)) {
            mv16(a0 + o_art_tile, 0x048C);
            mv16(a0 + o_parent, 0xB040);
            mv16(a0 + o_vram_address, 0x9180);
        }
    }
    call_routine(Adjust2PArtPointer);
    obj08_main();
}

/* Obj08_SkidDust: a new puff (anim 3, routine 4) every four frames */
static void skid_dust(void)
{
    uint32_t a0 = A[0], a2 = A[2];
    subi_m8(a0 + o_dust_timer, 1);
    if (!flag(M68K_SR_N)) { load_art(); return; }
    mv8(a0 + o_dust_timer, 3);
    call_routine(S2_AllocateObject);
    if (!flag(M68K_SR_Z)) { load_art(); return; }
    uint32_t a1 = A[1];
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv16(a1 + o_x_pos, m68k_rd16(a2 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a2 + o_y_pos));
    add_m16(a1 + o_y_pos, 0x10);
    if (tst8(a0 + o_tails)) sub_m16(a1 + o_y_pos, 4);
    mv8(a1 + o_status, 0);
    mv8(a1 + o_anim, 3);
    addi_m8(a1 + o_routine, 2);
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    mv8(a1 + o_priority, 1);
    mv8(a1 + o_width_pixels, 4);
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    mv16(a1 + o_parent, m68k_rd16(a0 + o_parent));
    andi_m16(a1 + o_art_tile, 0x7FFF);
    if (tst16(a2 + o_art_tile) & 0x8000) ori_m16(a1 + o_art_tile, 0x8000);
    load_art();
}

static void check_skid(void)
{
    uint32_t a0 = A[0];
    A[2] = sext_w(m68k_rd16(a0 + o_parent));
    cmp_b(m68k_rd8(A[2] + o_anim), 0x0D);
    if (flag(M68K_SR_Z)) { skid_dust(); return; }
    mv8(a0 + o_routine, 2);
    mv8(a0 + o_dust_timer, 0);
}

void abi_Obj08(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj08_Index + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = Obj08_Index + sext_w(lo_w(M68K.d[1]));
    switch (target) {
    case 0x01DD36: obj08_init(); break;
    case 0x01DD90: obj08_main(); break;
    case 0x01DE46: jump_routine(S2_DeleteObject); break;   /* BranchTo16_DeleteObject */
    case 0x01DE4A: check_skid(); break;
    default:       jump_routine(target); break;
    }
}
