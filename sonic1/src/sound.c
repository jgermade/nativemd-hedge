/*
 * sound.c - the 68000 sound driver (s1disasm: s1.sounddriver.asm, SMPS 68k type 1b,
 * FixBugs = 0), ported layer by layer: the YM2612 and PSG writers and the note on / off
 * routines first. The rest of the driver runs as original code until it has C; it reaches
 * these through their entries. Registers, bus accesses and flags as the original.
 *
 * The YM2612's status read before each register write is a real read (the engine's chip
 * reports "not busy": one read per poll, as the original's loop makes).
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define YM_A0  0xA04000u
#define YM_D0  0xA04001u
#define YM_A1  0xA04002u
#define YM_D1  0xA04003u
#define PSG    0xC00011u

/* SMPS_Track (s1.sounddriver.ram.asm) */
enum {
    tPlaybackControl = 0x00, tVoiceControl = 0x01, tNoteTimeout = 0x12,
    tNoteTimeoutMaster = 0x13, tVolEnvIndex = 0x0C,
};

static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v) { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static bool pc_bit(unsigned bit) { return btst(m68k_rd8(M68K.a[5] + tPlaybackControl), bit); }
static void or_b(uint32_t *d, uint8_t m) { move_b(d, lo_b(*d) | m); }

/* ---- YM2612 writes: d0 = register, d1 = value; d2 is the status read ----------------- */
static void ym_wait(void)
{
    do move_b(D(2), m68k_rd8(YM_A0)); while (btst(M68K.d[2], 7));
}

void abi_WriteFMI(void)
{
    ym_wait();
    wr8_flags(YM_A0, M68K.d[0]);
    ym_wait();                                          /* .waitloop (after three nops) */
    wr8_flags(YM_D0, M68K.d[1]);
}

void abi_WriteFMII(void)
{
    ym_wait();
    wr8_flags(YM_A1, M68K.d[0]);
    ym_wait();
    wr8_flags(YM_D1, M68K.d[1]);
}

/* Part I or II by the track's voice control (a5): bit 2 selects part II. */
void abi_WriteFMIorII(void)
{
    if (btst(m68k_rd8(M68K.a[5] + tVoiceControl), 2)) {   /* WriteFMIIPart */
        move_b(D(2), m68k_rd8(M68K.a[5] + tVoiceControl));
        uint8_t v = lo_b(M68K.d[2]);
        ccr_set(M68K_SR_Z, !(v & 4));                   /* bclr #2,d2 */
        M68K.d[2] = set_b(M68K.d[2], v & ~4);
        add_b(D(0), M68K.d[2]);
        abi_WriteFMII();
        return;
    }
    add_b(D(0), m68k_rd8(M68K.a[5] + tVoiceControl));
    abi_WriteFMI();
}

void abi_WriteFMIorIIMain(void)
{
    if (pc_bit(2)) return;                              /* overridden by a sound effect */
    abi_WriteFMIorII();
}

void abi_FMNoteOn(void)
{
    if (pc_bit(1)) return;                              /* resting */
    if (pc_bit(2)) return;                              /* overridden */
    moveq(D(0), 0x28);                                  /* key on / off */
    move_b(D(1), m68k_rd8(M68K.a[5] + tVoiceControl));
    or_b(D(1), 0xF0);                                   /* all operators */
    abi_WriteFMI();
}

void abi_SendFMNoteOff(void)
{
    moveq(D(0), 0x28);
    move_b(D(1), m68k_rd8(M68K.a[5] + tVoiceControl));
    abi_WriteFMI();
}

void abi_FMNoteOff(void)
{
    if (pc_bit(4)) return;                              /* 'do not attack next note' */
    if (pc_bit(2)) return;
    abi_SendFMNoteOff();
}

void abi_FMSilenceAll(void)
{
    moveq(D(3), 2);
    moveq(D(0), 0x28);
    do {                                                /* .noteoffloop: keys off, both parts */
        move_b(D(1), M68K.d[3]);
        abi_WriteFMI();
        add_b(D(1), 4);
        abi_WriteFMI();
    } while (dbf(3));
    moveq(D(0), 0x40);                                  /* every operator's TL: silent */
    moveq(D(1), 0x7F);
    moveq(D(4), 2);
    do {                                                /* .channelloop */
        moveq(D(3), 3);
        do {
            abi_WriteFMI();
            abi_WriteFMII();
            add_w(D(0), 4);
        } while (dbf(3));
        sub_b(D(0), 0x0F);
    } while (dbf(4));
}

/* ---- PSG ----------------------------------------------------------------------------- */
void abi_PSGSilenceAll(void)
{
    M68K.a[0] = PSG;
    wr8_flags(M68K.a[0], 0x9F);
    wr8_flags(M68K.a[0], 0xBF);
    wr8_flags(M68K.a[0], 0xDF);
    wr8_flags(M68K.a[0], 0xFF);
}

void abi_PSGSendVolume(void)
{
    or_b(D(6), m68k_rd8(M68K.a[5] + tVoiceControl));
    addi_b(D(6), 0x10);                                 /* a volume command */
    wr8_flags(PSG, M68K.d[6]);
}

void abi_SetPSGVolume(void)
{
    if (pc_bit(1)) return;                              /* resting */
    if (pc_bit(2)) return;                              /* overridden */
    if (pc_bit(4)) {                                    /* PSGCheckNoteTimeout */
        uint8_t m = m68k_rd8(M68K.a[5] + tNoteTimeoutMaster);
        ccr_logic(m, 8);
        if (m) {
            uint8_t t = m68k_rd8(M68K.a[5] + tNoteTimeout);
            ccr_logic(t, 8);
            if (!t) return;                             /* the note has timed out */
        }
    }
    abi_PSGSendVolume();
}

void abi_SendPSGNoteOff(void)
{
    move_b(D(0), m68k_rd8(M68K.a[5] + tVoiceControl));
    or_b(D(0), 0x1F);                                   /* full attenuation */
    wr8_flags(PSG, M68K.d[0]);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): PSG3 stops the noise too */
        cmp_b(M68K.d[0], 0xDF);
        if (lo_b(M68K.d[0]) == 0xDF) wr8_flags(PSG, 0xFF);
    }
}

void abi_PSGNoteOff(void)
{
    if (pc_bit(2)) return;
    abi_SendPSGNoteOff();
}

void abi_VolEnvHold(void) { subi_m8(M68K.a[5] + tVolEnvIndex, 1); }
