/*
 * z80prog.c - the Z80's programs (nativemd z80.h): the start-up code the boot copies into
 * Z80 RAM (sonic.asm, SetupValues_Z80: common/z80boot.c) and the DAC driver DACDriverLoad
 * puts there later (sound/z80.asm: drums as DPCM, the "SEGA" voice as PCM).
 *
 * The Z80 has no routine table of its own here: when its reset is released it runs what
 * is in its RAM, so the entry at 0000 looks at the RAM and runs that program's C. The
 * programs' instruction timing is given with z80_delay: the DAC writes land at the cycles
 * the original's loops put them, checked against the original program interpreted
 * (scripts/dac.py), and the start-up code's RAM fill takes its 21 cycles a byte.
 * Registers the programs only use as locals stay locals; IFF1 and the interrupt mode are
 * kept in Z80 (no interrupt handler is ever enabled).
 */
#include "sonic1.h"
#include "z80boot.h"

/* Z80 addresses (sound/z80.asm, as assembled into the REV01 listing). */
#define zYM2612_A0     0x4000u
#define zYM2612_D0     0x4001u
#define zBankRegister  0x6000u
#define zDAC_Status    0x1FFDu
#define zDAC_Sample    0x1FFFu
#define zDACDecodeTbl  0x0022u
#define zPCM_Table     0x00D6u
#define zSegaPCM_Ptr   0x9688u                          /* zmake68kPtr(SegaPCM) */
#define zSegaPCM_Size  0x6978u
#define zSegaPCM_Bank  0x0Fu                            /* zmake68kBank(SegaPCM): $78000 */
/* The program's own operands for these (ld a,n / ld de,nn), read as the Z80 reads them:
 * the values above in REV01; another build of the disassembly (FixBugs: the PCM at $80000)
 * has its own. Read straight from Z80 RAM (no bus access: the instruction fetch). */
#define zSegaPCM_BankOp0 0x0012u
#define zSegaPCM_BankOp1 0x0019u
#define zSegaPCM_PtrOp   0x00BAu
#define zSegaPCM_Pitch 0x0Bu                            /* pcmLoopCounter(16000) */

/* The DAC driver's first bytes, as the 68000 copies them. */
static const uint8_t dac_driver[] = { 0xF3, 0xF3, 0xF3, 0x31, 0xFC, 0x1F, 0xDD, 0x21, 0x00, 0x40 };

#define T(n) z80_delay(n)                               /* the cycles of the instructions just run */

/* djnz $ with b = n: 13 cycles a turn, 8 for the last (n = 0: 256 turns). */
static unsigned djnz_cycles(uint8_t n)
{
    unsigned turns = n ? n : 256u;
    return (turns - 1) * 13u + 8u;
}

/* ---- The DAC driver -------------------------------------------------------------------
 *
 * The original raises zDAC_Status's bit 7 while it writes to the DAC (52 cycles), for the
 * 68000 to wait before it writes to the YM2612. Here the 68000's frame has no time and never
 * runs inside those cycles, but could start with a frame's end in them, and wait for ever:
 * the bit is not raised, only the value it leaves (1F).
 */

static void dac_write(uint8_t v)                        /* ld (ix+0),e; ld (ix+1),d */
{
    z80_wr(zYM2612_A0, 0x2A);
    T(19);
    z80_wr(zYM2612_D0, v);
    T(19);
    z80_wr(zDAC_Status, 0x1F);
}

/* A sample asked for (bit 7), looked at every 21 cycles; the 68000 writes it at a frame's
 * start, so far from the end many turns pass at once. */
static uint8_t wait_for_sample(void)
{
    for (;;) {
        unsigned now = z80_cycles(), far_from_the_end = 50000;
        uint8_t s = nmd_z80_ram()[zDAC_Sample];
        bool many = !(s & 0x80) && now < far_from_the_end;
        T(many ? (far_from_the_end - now) / 21 * 21 + 21 : 7 + 4 + 10);
        if (s & 0x80) return s;
    }
}

/* zPlayPCMLoop: a DPCM sample from the table. Returns when done or interrupted. */
static void play_dpcm(uint8_t index)
{
    uint16_t entry = (uint16_t)(zPCM_Table + (uint8_t)(index << 3));
    uint16_t de = (uint16_t)(z80_rd(entry) | z80_rd((uint16_t)(entry + 1)) << 8);
    uint16_t bc = (uint16_t)(z80_rd((uint16_t)(entry + 2)) | z80_rd((uint16_t)(entry + 3)) << 8);
    T(10 + 14 + 8 * 3 + 7 + 4 + 15 + 19 * 4 + 4 + 7 + 10 + 7);
    z80_wr(zYM2612_A0, 0x2B);
    T(19 + 7);
    unsigned wait = djnz_cycles(z80_rd((uint16_t)(entry + 4)));   /* the pitch */
    T(19);
    z80_wr(zYM2612_D0, 0x80);                           /* DAC on */
    T(19);
    z80_wr(zDAC_Status, 0);
    T(10 + 4 + 7);
    uint8_t acc = 0x80;
    for (;;) {
        uint8_t byte = z80_rd(de);
        T(7 + 7 + 4 * 4 + 7 + 4 + 7 + 4 + 4 + 4 + 7);
        acc = (uint8_t)(acc + z80_rd((uint16_t)(zDACDecodeTbl + (byte >> 4))));
        dac_write(acc);
        T(7 + 4 + wait + 4 + 7 + 7 + 7 + 4 + 7 + 4 + 4 + 4 + 7);
        acc = (uint8_t)(acc + z80_rd((uint16_t)(zDACDecodeTbl + (byte & 0x0F))));
        dac_write(acc);
        T(7 + 4 + wait + 4);
        bool request = (z80_rd(zDAC_Sample) & 0x80) != 0;
        T(13 + 8 + 10);
        if (request) return;
        de++;
        bc--;
        T(6 + 6 + 4 + 4 + 10);
        if (bc == 0) { T(10); return; }                 /* jp zCheckForSamples */
    }
}

/* zPlay_SegaPCM: the "SEGA" voice, 8-bit PCM through the bank window (a read there takes 3
 * cycles more), 16 kHz. */
static void play_sega(void)
{
    uint16_t de = (uint16_t)(nmd_z80_ram()[zSegaPCM_PtrOp] | nmd_z80_ram()[zSegaPCM_PtrOp + 1] << 8);
    uint16_t hl = zSegaPCM_Size;
    T(10 + 10 + 7);
    unsigned wait = djnz_cycles(zSegaPCM_Pitch);
    do {
        uint8_t a = z80_rd(de++);
        T(7 + 3);
        dac_write(a);
        T(7 + wait + 6 + 6 + 4 + 4 + 10);
    } while (--hl);
    T(10);                                              /* jp zCheckForSamples */
}

static void dac_main(void)
{
    Z80.iff1 = Z80.iff2 = false;                        /* di (x3): never enabled again */
    T(4 * 3 + 10 + 14 + 4);
    z80_wr(zDAC_Status, 0);
    T(13);
    z80_wr(zDAC_Sample, 0);
    T(13 + 7);
    z80_wr(zBankRegister, nmd_z80_ram()[zSegaPCM_BankOp0]);   /* zmake68kBank(SegaPCM) & 1 */
    T(13 + 7 + 7);
    uint8_t a = nmd_z80_ram()[zSegaPCM_BankOp1];        /* zmake68kBank(SegaPCM) >> 1 */
    for (int b = 8; b; b--) {                           /* zBankSwitchLoop */
        z80_wr(zBankRegister, a);
        T(13 + 4 + (b > 1 ? 13 : 8));
        a = (uint8_t)(a >> 1 | a << 7);                 /* rrca */
    }
    T(12);
    for (;;) {                                          /* zCheckForSamples */
        T(10);                                          /* ld hl,zDAC_Sample */
        uint8_t s = (uint8_t)(wait_for_sample() - 0x81);
        T(7);
        z80_wr(zDAC_Sample, s);                         /* marked as being played */
        T(7 + 7);
        if (s >= 6) { T(12); play_sega(); }             /* cp 6; jr nc */
        else { T(7); play_dpcm(s); }
    }
}

/* ---- Entry: whatever program the 68000 left in Z80 RAM -------------------------------- */

static void z80_reset_entry(void)
{
    if (z80_ram_holds(dac_driver, sizeof dac_driver)) dac_main();
    else z80_boot_program();
}

const nmd_z80_routine sonic1_z80_routines[1] = {
    { 0x0000, z80_reset_entry, "Z80 reset (start-up code or DAC driver)" },
};
