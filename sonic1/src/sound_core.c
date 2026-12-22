/*
 * sound_core.c - the sound driver's frame update (s1disasm: s1.sounddriver.asm, FixBugs =
 * 0): UpdateMusic, the DAC / FM / PSG track updaters, the coordination flags, SetVoice and
 * SendVoiceTL, PlaySoundID with Sound_PlayBGM and PlaySegaSound. The other commands are
 * in sound_play.c.
 *
 * The driver leaves routines by dropping return addresses (`addq.w #4,sp` / `addq.w
 * #8,sp`): NoteTimeoutUpdate and DoModulation skip the rest of their track updater, some
 * coordination flags leave the updater too, Sound_PlayBGM and PlaySegaSound leave
 * UpdateMusic for the frame. Here each such routine returns how many callers it leaves
 * ("pops"); each caller returns at once with one less. Registers, bus accesses and flags
 * as the original; the stack words are C state.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define Z80_BUSREQ   0xA11100u
#define Z80_DAC_STATUS 0xA01FFDu
#define Z80_DAC_SAMPLE 0xA01FFFu
#define Z80_TIMPANI  0xA000EAu
#define PSG          0xC00011u
#define SND_RAM      0xFFF000u

enum {                                                  /* SMPS_Track */
    tPC = 0x00, tVC = 0x01, tTempoDivider = 0x02, tDataPointer = 0x04, tTranspose = 0x08,
    tVolume = 0x09, tAMSFMSPan = 0x0A, tVoiceIndex = 0x0B, tVolEnvIndex = 0x0C,
    tStackPointer = 0x0D, tDurationTimeout = 0x0E, tSavedDuration = 0x0F, tSavedDAC = 0x10,
    tFreq = 0x10, tNoteTimeout = 0x12, tNoteTimeoutMaster = 0x13, tModulationPtr = 0x14,
    tModulationWait = 0x18, tModulationSpeed = 0x19, tModulationDelta = 0x1A,
    tModulationSteps = 0x1B, tModulationVal = 0x1C, tDetune = 0x1E, tPSGNoise = 0x1F,
    tFeedbackAlgo = 0x1F, tVoicePtr = 0x20, tLoopCounters = 0x24, TRACK_LEN = 0x30,
};
enum {                                                  /* SMPS_RAM */
    rSndPrio = 0x00, rMainTempoTimeout = 0x01, rMainTempo = 0x02, rPauseMusic = 0x03,
    rFadeoutCounter = 0x04, rCommunication = 0x07, rUpdatingDAC = 0x08, rSoundID = 0x09,
    rQueue0 = 0x0A, rVoiceSelector = 0x0E, rVoicePtr = 0x18, rSpecialVoicePtr = 0x20,
    rFadeinFlag = 0x24, rFadeinCounter = 0x26, r1upPlaying = 0x27, rTempoMod = 0x28,
    rSpeedupTempo = 0x29, rSpeedup = 0x2A, rPushPlaying = 0x2C,
    rMusicTracks = 0x40, rMusicFM = 0x70, rMusicFM4 = 0x100, rMusicPSG = 0x190,
    rMusicPSG3 = 0x1F0, rSfxTracks = 0x220, rSfxFM4 = 0x250, rSpcFM4 = 0x340,
    rSpcPSG3 = 0x370, r1upCopy = 0x3A0,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void tst_b(uint32_t v) { ccr_logic(lo_b(v), 8); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static void copy8(uint32_t from, uint32_t to) { wr8_flags(to, m68k_rd8(from)); }
/*
 * MOD(fixbugs): the music data fixes (s1.sounddriver.asm: FixMusicAndSFXDataBugs =
 * FixBugs), made where the tracks read their data from the original ROM:
 * - MZ, PSG3: its first notes an octave lower (nE5 -> nE4, nE4 -> nE3), so they no longer
 *   overflow the PSG frequency table;
 * - SBZ, FM3: smpsAlterNote $00 before the loop's smpsJump (the detune reset at each loop);
 * - Credits, PSG2: three rests and an smpsAlterVol $0C deleted (5 bytes).
 * (The SFX one, Teleport's transposition, is in sound_play.c.)
 */
#define MZ_PSG3_NOTE1     0x0754BCu     /* Mus83_MZ_PSG3 + 6: nE5 */
#define MZ_PSG3_NOTE2     0x0754C1u     /* Mus83_MZ_PSG3 + 11: nE4 */
#define SBZ_FM3_JUMP      0x075FFAu     /* smpsJump Mus86_SBZ_FM3 */
#define CREDITS_RESTS     0x0781BDu     /* nRst x 3, smpsAlterVol $0C */
#define CREDITS_RESTS_END 0x0781C2u
static uint8_t rd8_a4(void)
{
    if (s1_fixbugs) {
        if (A(4) == CREDITS_RESTS) A(4) = CREDITS_RESTS_END;
        if (A(4) == SBZ_FM3_JUMP) m68k_wr8(A(5) + tDetune, 0);   /* smpsAlterNote $00 */
        if (A(4) == MZ_PSG3_NOTE1) { A(4) += 1; return 0xB5; }
        if (A(4) == MZ_PSG3_NOTE2) { A(4) += 1; return 0xA9; }
    }
    uint8_t v = m68k_rd8(A(4)); A(4) += 1; return v;
}
static uint16_t rd16_a4(void) { uint16_t v = m68k_rd16(A(4)); A(4) += 2; return v; }
static bool pc_bit(unsigned b) { return btst(m68k_rd8(A(5) + tPC), b); }
static void or_b(uint32_t *d, uint8_t m) { move_b(d, lo_b(*d) | m); }
static void lsr_b1(uint32_t *d) { lsr_b(d, 1); }
static void add_m8(uint32_t a, uint8_t s) { addi_m8(a, s); }
static void start_z80(void) { wr16_flags(Z80_BUSREQ, 0); }

/* ---- SetDuration, FinishTrackUpdate ---------------------------------------------------- */
static void set_duration(void)                         /* d5 = the duration byte */
{
    move_b(D(0), M68K.d[5]);
    move_b(D(1), m68k_rd8(A(5) + tTempoDivider));
    for (;;) {                                          /* .multloop */
        sub_b(D(1), 1);
        if (flag(M68K_SR_Z)) break;
        add_b(D(0), M68K.d[5]);
    }
    wr8_flags(A(5) + tSavedDuration, M68K.d[0]);
    wr8_flags(A(5) + tDurationTimeout, M68K.d[0]);
}

static void finish_track_update(void)
{
    wr32_flags(A(5) + tDataPointer, A(4));
    copy8(A(5) + tSavedDuration, A(5) + tDurationTimeout);
    if (pc_bit(4)) return;                              /* 'do not attack next note' */
    copy8(A(5) + tNoteTimeoutMaster, A(5) + tNoteTimeout);
    clr8(A(5) + tVolEnvIndex);
    if (!pc_bit(3)) return;                             /* no modulation */
    A(0) = m68k_rd32(A(5) + tModulationPtr);
    copy8(A(0), A(5) + tModulationWait); A(0) += 1;
    copy8(A(0), A(5) + tModulationSpeed); A(0) += 1;
    copy8(A(0), A(5) + tModulationDelta); A(0) += 1;
    move_b(D(0), m68k_rd8(A(0))); A(0) += 1;
    lsr_b1(D(0));
    wr8_flags(A(5) + tModulationSteps, M68K.d[0]);
    clr16(A(5) + tModulationVal);
}

static void track_set_rest(void)                       /* TrackSetRest: falls into Finish */
{
    bset_m8(A(5) + tPC, 1);
    clr16(A(5) + tFreq);
    finish_track_update();
}

/* ---- NoteTimeoutUpdate / DoModulation (they drop their caller's return) ------------- */
static int note_timeout_update(void)
{
    if (!tst8(A(5) + tNoteTimeout)) return 0;
    subi_m8(A(5) + tNoteTimeout, 1);
    if (!flag(M68K_SR_Z)) return 0;
    bset_m8(A(5) + tPC, 1);                             /* the note's time is up: rest */
    if (tst8(A(5) + tVC) & 0x80) abi_PSGNoteOff();
    else abi_FMNoteOff();
    return 1;                                           /* addq.w #4,sp */
}

static int do_modulation(void)                         /* 0: d6 = the modulated frequency */
{
    if (!pc_bit(3)) return 1;
    if (tst8(A(5) + tModulationWait)) { subi_m8(A(5) + tModulationWait, 1); return 1; }
    subi_m8(A(5) + tModulationSpeed, 1);                /* .waitdone */
    if (!flag(M68K_SR_Z)) return 1;
    A(0) = m68k_rd32(A(5) + tModulationPtr);            /* .updatemodulation */
    copy8(A(0) + 1, A(5) + tModulationSpeed);
    if (!tst8(A(5) + tModulationSteps)) {
        copy8(A(0) + 3, A(5) + tModulationSteps);
        neg_m8(A(5) + tModulationDelta);
        return 1;
    }
    subi_m8(A(5) + tModulationSteps, 1);                /* .calcfreq */
    move_b(D(6), m68k_rd8(A(5) + tModulationDelta));
    ext_w(D(6));
    add_w(D(6), m68k_rd16(A(5) + tModulationVal));
    wr16_flags(A(5) + tModulationVal, M68K.d[6]);
    add_w(D(6), m68k_rd16(A(5) + tFreq));
    return 0;                                           /* subq.w #4,sp: back to the caller */
}

/* ---- SetVoice / SendVoiceTL ------------------------------------------------------------ */
/* a1 = voice table, d0 = voice number: skip d0 voices of 25 bytes. */
static void skip_voices(void)
{
    sub_w(D(0), 1);
    if (flag(M68K_SR_N)) return;
    move_w(D(1), 25);
    do A(1) += sext_w(M68K.d[1]); while (dbf(0));
}

void abi_SetVoice(void)
{
    skip_voices();
    move_b(D(1), m68k_rd8(A(1))); A(1) += 1;            /* .havevoiceptr: feedback / algorithm */
    wr8_flags(A(5) + tFeedbackAlgo, M68K.d[1]);
    move_b(D(4), M68K.d[1]);
    move_b(D(0), 0xB0);
    abi_WriteFMIorII();
    A(2) = S1_FMInstrumentOperatorTable;
    moveq(D(3), 20 - 1);
    do {                                                /* .sendvoiceloop */
        move_b(D(0), m68k_rd8(A(2))); A(2) += 1;
        move_b(D(1), m68k_rd8(A(1))); A(1) += 1;
        abi_WriteFMIorII();
    } while (dbf(3));
    moveq(D(5), 4 - 1);
    and_w(D(4), 7);
    move_b(D(4), m68k_rd8(S1_FMSlotMask + sext_w(M68K.d[4])));
    move_b(D(3), m68k_rd8(A(5) + tVolume));
    do {                                                /* .sendtlloop */
        move_b(D(0), m68k_rd8(A(2))); A(2) += 1;
        move_b(D(1), m68k_rd8(A(1))); A(1) += 1;
        lsr_b1(D(4));
        if (flag(M68K_SR_C)) add_b(D(1), M68K.d[3]);    /* a carrier: the track's volume */
        abi_WriteFMIorII();
    } while (dbf(5));
    move_b(D(0), 0xB4);
    move_b(D(1), m68k_rd8(A(5) + tAMSFMSPan));
    abi_WriteFMIorII();
}

/* The voice pointer by f_voice_selector: music, SFX (the track's) or special SFX. The
 * selector byte is tested twice, as the original does. With sendtl (SendVoiceTL) the
 * track pointer is read through a6 (FixBugs = 0). */
static void voice_pointer(bool sendtl)
{
    A(1) = m68k_rd32(A(6) + rVoicePtr);
    if (!tst8(A(6) + rVoiceSelector)) return;
    A(1) = m68k_rd32((sendtl && !s1_fixbugs ? A(6) : A(5)) + tVoicePtr);   /* MOD(fixbugs): a5 */
    if (tst8(A(6) + rVoiceSelector) & 0x80) return;
    A(1) = m68k_rd32(A(6) + rSpecialVoicePtr);
}

void abi_SendVoiceTL(void)
{
    if (pc_bit(2)) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A(5) + tVoiceIndex));
    voice_pointer(true);
    skip_voices();                                      /* .gotvoiceptr */
    A(1) += 21;                                         /* .gotvoice: the TL bytes */
    A(2) = S1_FMInstrumentTLTable;
    move_b(D(0), m68k_rd8(A(5) + tFeedbackAlgo));
    and_w(D(0), 7);
    move_b(D(4), m68k_rd8(S1_FMSlotMask + sext_w(M68K.d[0])));
    move_b(D(3), m68k_rd8(A(5) + tVolume));
    if (flag(M68K_SR_N)) return;
    moveq(D(5), 4 - 1);
    do {
        move_b(D(0), m68k_rd8(A(2))); A(2) += 1;
        move_b(D(1), m68k_rd8(A(1))); A(1) += 1;
        lsr_b1(D(4));
        if (flag(M68K_SR_C)) {
            add_b(D(1), M68K.d[3]);
            if (!flag(M68K_SR_C)) abi_WriteFMIorII();   /* bcs.s .senttl: overflow skipped */
        }
    } while (dbf(5));
}

/* ---- Coordination flags ($E0-$F9): returns the callers to leave (0 or 2) --------------- */
static void track_stop_voice(uint32_t t)               /* bclr #2 / bset #1, then SetVoice */
{
    bclr_m8(t + tPC, 2);
    bset_m8(t + tPC, 1);
    move_b(D(0), m68k_rd8(t + tVoiceIndex));
    abi_SetVoice();
}

static int cf_stop_track(void)                         /* $F2 */
{
    bclr_m8(A(5) + tPC, 7);
    bclr_m8(A(5) + tPC, 4);
    if (tst8(A(5) + tVC) & 0x80) abi_PSGNoteOff();      /* .stoppsg */
    else {
        if (tst8(A(6) + rUpdatingDAC) & 0x80) return 2;
        abi_FMNoteOff();
    }
    if (!(tst8(A(6) + rVoiceSelector) & 0x80)) return 2;   /* .stoppedchannel: music */
    clr8(A(6) + rSndPrio);                              /* an SFX: give the channel back */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A(5) + tVC));
    if (!flag(M68K_SR_N)) {                             /* FM */
        A(0) = S1_SFX_BGMChannelRAM;
        A(3) = A(5);
        cmp_b(M68K.d[0], 4);
        if (flag(M68K_SR_Z) && (tst8(A(6) + rSpcFM4) & 0x80)) {
            A(5) = A(6) + rSpcFM4;
            A(1) = m68k_rd32(A(6) + rSpecialVoicePtr);
            track_stop_voice(A(5));                     /* .gotpointer */
        } else {
            sub_b(D(0), 2);                             /* .getpointer */
            lsl_b(D(0), 2);
            A(5) = m68k_rd32(A(0) + sext_w(M68K.d[0]));
            if (tst8(A(5) + tPC) & 0x80) {
                A(1) = m68k_rd32(A(6) + rVoicePtr);
                track_stop_voice(A(5));
            }
        }
        A(5) = A(3);                                    /* .novoiceupd */
        return 2;
    }
    A(0) = A(6) + rSpcPSG3;                             /* .getpsgptr */
    bool special = false;
    if (tst8(A(0) + tPC) & 0x80) {
        cmp_b(M68K.d[0], 0xE0);
        if (flag(M68K_SR_Z)) special = true;
        else { cmp_b(M68K.d[0], 0xC0); special = flag(M68K_SR_Z); }
    }
    if (!special) {                                     /* .getchannelptr */
        A(0) = S1_SFX_BGMChannelRAM;
        lsr_b(D(0), 3);
        A(0) = m68k_rd32(A(0) + sext_w(M68K.d[0]));
    }
    bclr_m8(A(0) + tPC, 2);                             /* .gotchannelptr */
    bset_m8(A(0) + tPC, 1);
    ccr_cmp(m68k_rd8(A(0) + tVC), 0xE0, 8);
    if (flag(M68K_SR_Z)) wr8_flags(PSG, m68k_rd8(A(0) + tPSGNoise));
    return 2;
}

static int cf_fade_in_to_previous(void)                /* $E4: back to the music after the 1-up */
{
    A(0) = A(6);
    A(1) = A(6) + r1upCopy;
    move_w(D(0), 0x220 / 4 - 1);
    do {
        wr32_flags(A(0), m68k_rd32(A(1)));
        A(0) += 4; A(1) += 4;
    } while (dbf(0));
    if (s1_fixbugs) {                                   /* MOD(fixbugs): FM6 restoration: DAC off */
        move_b(D(0), 0x2B);
        moveq(D(1), 0);
        abi_WriteFMI();
    }
    bset_m8(A(6) + rMusicTracks + tPC, 2);              /* the DAC: SFX override */
    A(3) = A(5);
    move_b(D(6), 0x28);
    sub_b(D(6), m68k_rd8(A(6) + rFadeinCounter));
    moveq(D(7), 6 - 1);
    A(5) = A(6) + rMusicFM;
    do {                                                /* .fmloop */
        if (btst(m68k_rd8(A(5) + tPC), 7)) {
            bset_m8(A(5) + tPC, 1);
            add_m8(A(5) + tVolume, lo_b(M68K.d[6]));
            if (!pc_bit(2)) {
                moveq(D(0), 0);
                move_b(D(0), m68k_rd8(A(5) + tVoiceIndex));
                A(1) = m68k_rd32(A(6) + rVoicePtr);
                abi_SetVoice();
            }
        }
        A(5) += TRACK_LEN;                              /* .nextfm */
    } while (dbf(7));
    moveq(D(7), 3 - 1);
    do {                                                /* .psgloop */
        if (btst(m68k_rd8(A(5) + tPC), 7)) {
            bset_m8(A(5) + tPC, 1);
            abi_PSGNoteOff();
            add_m8(A(5) + tVolume, lo_b(M68K.d[6]));
        }
        A(5) += TRACK_LEN;
    } while (dbf(7));
    A(5) = A(3);
    wr8_flags(A(6) + rFadeinFlag, 0x80);
    wr8_flags(A(6) + rFadeinCounter, 0x28);
    clr8(A(6) + r1upPlaying);
    start_z80();
    return 2;                                           /* addq.w #8,sp */
}

static void cf_jump_to(void)                           /* $F6: a relative jump */
{
    move_b(D(0), rd8_a4());
    lsl_w(D(0), 8);
    move_b(D(0), rd8_a4());
    A(4) += sext_w(M68K.d[0]);
    A(4) -= 1;
}

static int coord_flag(void)                            /* d5 = $E0-$F9 */
{
    sub_w(D(5), 0xE0);
    lsl_w(D(5), 2);
    unsigned f = (lo_w(M68K.d[5]) >> 2) & 0x3FFF;
    switch (f) {
    case 0x00: {                                        /* cfPanningAMSFMS */
        move_b(D(1), rd8_a4());
        if (tst8(A(5) + tVC) & 0x80) return 0;
        move_b(D(0), m68k_rd8(A(5) + tAMSFMSPan));
        and_b(D(0), 0x37);
        or_b(D(1), lo_b(M68K.d[0]));
        wr8_flags(A(5) + tAMSFMSPan, M68K.d[1]);
        move_b(D(0), 0xB4);
        abi_WriteFMIorIIMain();
        return 0;
    }
    case 0x01: wr8_flags(A(5) + tDetune, rd8_a4()); return 0;
    case 0x02: wr8_flags(A(6) + rCommunication, rd8_a4()); return 0;
    case 0x03: {                                        /* cfJumpReturn */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A(5) + tStackPointer));
        A(4) = m68k_rd32(A(5) + sext_w(M68K.d[0]));
        wr32_flags(A(5) + sext_w(M68K.d[0]), 0);
        A(4) += 2;
        add_b(D(0), 4);
        wr8_flags(A(5) + tStackPointer, M68K.d[0]);
        return 0;
    }
    case 0x04: return cf_fade_in_to_previous();
    case 0x05: wr8_flags(A(5) + tTempoDivider, rd8_a4()); return 0;
    case 0x06:                                          /* cfChangeFMVolume */
        move_b(D(0), rd8_a4());
        add_m8(A(5) + tVolume, lo_b(M68K.d[0]));
        abi_SendVoiceTL();
        return 0;
    case 0x07: bset_m8(A(5) + tPC, 4); return 0;        /* cfHoldNote */
    case 0x08:                                          /* cfNoteTimeout */
        wr8_flags(A(5) + tNoteTimeout, m68k_rd8(A(4)));
        wr8_flags(A(5) + tNoteTimeoutMaster, rd8_a4());
        return 0;
    case 0x09: move_b(D(0), rd8_a4()); add_m8(A(5) + tTranspose, lo_b(M68K.d[0])); return 0;
    case 0x0A:                                          /* cfSetTempo */
        wr8_flags(A(6) + rMainTempo, m68k_rd8(A(4)));
        wr8_flags(A(6) + rMainTempoTimeout, rd8_a4());
        return 0;
    case 0x0B:                                          /* cfSetTempoDividerAll */
        A(0) = A(6) + rMusicTracks;
        move_b(D(0), rd8_a4());
        moveq(D(1), TRACK_LEN);
        moveq(D(2), 10 - 1);
        do {
            wr8_flags(A(0) + tTempoDivider, M68K.d[0]);
            A(0) += sext_w(M68K.d[1]);
        } while (dbf(2));
        return 0;
    case 0x0C: move_b(D(0), rd8_a4()); add_m8(A(5) + tVolume, lo_b(M68K.d[0])); return 0;
    case 0x0D: clr8(A(6) + rPushPlaying); return 0;     /* cfClearPush */
    case 0x0E:                                          /* cfStopSpecialFM4 */
        bclr_m8(A(5) + tPC, 7);
        bclr_m8(A(5) + tPC, 4);
        abi_FMNoteOff();
        if (tst8(A(6) + rSfxFM4) & 0x80) return 2;
        A(3) = A(5);
        A(5) = A(6) + rMusicFM4;
        A(1) = m68k_rd32(A(6) + rVoicePtr);
        if (s1_fixbugs) moveq(D(0), 0);                 /* MOD(fixbugs): track_stop_voice sets d0.b only */
        track_stop_voice(A(5));                         /* FixBugs = 0: d0's upper bits kept */
        A(5) = A(3);
        return 2;
    case 0x0F:                                          /* cfSetVoice */
        moveq(D(0), 0);
        move_b(D(0), rd8_a4());
        wr8_flags(A(5) + tVoiceIndex, M68K.d[0]);
        if (pc_bit(2)) return 0;
        voice_pointer(false);
        abi_SetVoice();
        return 0;
    case 0x10:                                          /* cfModulation */
        bset_m8(A(5) + tPC, 3);
        wr32_flags(A(5) + tModulationPtr, A(4));
        wr8_flags(A(5) + tModulationWait, rd8_a4());
        wr8_flags(A(5) + tModulationSpeed, rd8_a4());
        wr8_flags(A(5) + tModulationDelta, rd8_a4());
        move_b(D(0), rd8_a4());
        lsr_b1(D(0));
        wr8_flags(A(5) + tModulationSteps, M68K.d[0]);
        clr16(A(5) + tModulationVal);
        return 0;
    case 0x11: bset_m8(A(5) + tPC, 3); return 0;        /* cfEnableModulation */
    case 0x12: return cf_stop_track();
    case 0x13:                                          /* cfSetPSGNoise */
        wr8_flags(A(5) + tVC, 0xE0);
        wr8_flags(A(5) + tPSGNoise, rd8_a4());
        if (pc_bit(2)) return 0;
        wr8_flags(PSG, m68k_rd8(A(4) - 1));
        return 0;
    case 0x14: bclr_m8(A(5) + tPC, 3); return 0;        /* cfDisableModulation */
    case 0x15: wr8_flags(A(5) + tVoiceIndex, rd8_a4()); return 0;   /* cfSetPSGTone */
    case 0x16: cf_jump_to(); return 0;
    case 0x17: {                                        /* cfRepeatAtPos */
        moveq(D(0), 0);
        move_b(D(0), rd8_a4());
        move_b(D(1), rd8_a4());
        uint32_t c = A(5) + tLoopCounters + sext_w(M68K.d[0]);
        if (!tst8(c)) wr8_flags(c, M68K.d[1]);
        subi_m8(c, 1);                                  /* .loopexists */
        if (!flag(M68K_SR_Z)) { cf_jump_to(); return 0; }
        A(4) += 2;
        return 0;
    }
    case 0x18:                                          /* cfJumpToGosub */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A(5) + tStackPointer));
        sub_b(D(0), 4);
        wr32_flags(A(5) + sext_w(M68K.d[0]), A(4));
        wr8_flags(A(5) + tStackPointer, M68K.d[0]);
        cf_jump_to();
        return 0;
    case 0x19:                                          /* cfOpF9 */
        move_b(D(0), 0x88);
        move_b(D(1), 0x0F);
        abi_WriteFMI();
        move_b(D(0), 0x8C);
        move_b(D(1), 0x0F);
        abi_WriteFMI();
        return 0;
    default:                                            /* past the table: original code */
        call_routine(S1_coordflagLookup + lo_w(M68K.d[5]));
        return 0;
    }
}

/* The next note byte, through the coordination flags: false when a flag left the caller. */
static int next_note(int *pops)
{
    for (;;) {
        moveq(D(5), 0);
        move_b(D(5), rd8_a4());
        cmp_b(M68K.d[5], 0xE0);
        if (flag(M68K_SR_C)) return 1;
        int p = coord_flag();
        if (p) { *pops = p; return 0; }
    }
}

/* ---- DAC ----------------------------------------------------------------------------- */
static int dac_update_track(void)
{
    subi_m8(A(5) + tDurationTimeout, 1);
    if (!flag(M68K_SR_Z)) return 0;
    wr8_flags(A(6) + rUpdatingDAC, 0x80);
    A(4) = m68k_rd32(A(5) + tDataPointer);
    int pops = 0;
    if (!next_note(&pops)) return pops - 1;             /* .sampleloop: jsr CoordFlag */
    tst_b(M68K.d[5]);                                   /* .notcoord */
    bool have_duration = true;
    if (flag(M68K_SR_N)) {
        wr8_flags(A(5) + tSavedDAC, M68K.d[5]);         /* a sample */
        move_b(D(5), rd8_a4());
        if (flag(M68K_SR_N)) {                          /* no duration: the last one */
            A(4) -= 1;
            copy8(A(5) + tSavedDuration, A(5) + tDurationTimeout);
            have_duration = false;
        }
    }
    if (have_duration) set_duration();
    wr32_flags(A(5) + tDataPointer, A(4));              /* .gotsampleduration */
    if (pc_bit(2)) return 0;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A(5) + tSavedDAC));
    cmp_b(M68K.d[0], 0x80);
    if (flag(M68K_SR_Z)) return 0;                      /* a rest */
    if (btst(M68K.d[0], 3)) {                           /* .timpani: $88-$8B, pitched */
        sub_b(D(0), 0x88);
        move_b(D(0), m68k_rd8(S1_DAC_sample_rate + sext_w(M68K.d[0])));
        wr8_flags(Z80_TIMPANI, M68K.d[0]);
        wr8_flags(Z80_DAC_SAMPLE, 0x83);
        return 0;
    }
    wr8_flags(Z80_DAC_SAMPLE, M68K.d[0]);
    return 0;
}

/* ---- FM ------------------------------------------------------------------------------ */
static void fm_update_freq(void)                       /* d6 = the frequency */
{
    move_b(D(0), m68k_rd8(A(5) + tDetune));
    ext_w(D(0));
    add_w(D(6), M68K.d[0]);
    if (pc_bit(2)) return;
    move_w(D(1), M68K.d[6]);
    lsr_w(D(1), 8);
    move_b(D(0), 0xA4);
    abi_WriteFMIorII();
    move_b(D(1), M68K.d[6]);
    move_b(D(0), 0xA0);
    abi_WriteFMIorII();
}

static void fm_prepare_note(void)
{
    if (pc_bit(1)) return;
    move_w(D(6), m68k_rd16(A(5) + tFreq));
    if (flag(M68K_SR_Z)) { bset_m8(A(5) + tPC, 1); return; }   /* FMSetRest */
    fm_update_freq();
}

/* A note's frequency word. Notes past a table's end (a song's note plus its transposition
 * beyond the last entry: index & $7F) read the code that follows the table, the
 * coordination-flag jump table and the routines after FMFrequencies. MOD(fixbugs): the
 * reference (the disassembly built with FixBugs = 1) has longer coordination-flag routines,
 * so those words differ there: its words are used, as its driver reads them. Not a fix, a
 * property of that build's layout (Sonic 1's music reads PSG index 126: 0x3A6, not 0x39A). */
static uint16_t note_freq(uint32_t table, uint16_t off)
{
    uint16_t w = m68k_rd16(table + off);
    if (!s1_fixbugs) return w;
    unsigned i = off >> 1;
    if (table == S1_PSGFrequencies) {
        if (i >= 86 && i <= 104 && !(i & 1)) return w + 10;
        if (i >= 106 && i <= 126 && !(i & 1)) return w + 12;
    } else {
        if (i == 108 || i == 112) return w - 0x44;
        if (i == 126) return w + 6;
    }
    return w;
}

static bool fm_set_freq(void)                          /* false: a rest (TrackSetRest ran) */
{
    sub_b(D(5), 0x80);
    if (flag(M68K_SR_Z)) { track_set_rest(); return false; }
    add_b(D(5), m68k_rd8(A(5) + tTranspose));
    and_w(D(5), 0x7F);
    lsl_w(D(5), 1);
    A(0) = S1_FMFrequencies;
    move_w(D(6), note_freq(A(0), (uint16_t)M68K.d[5]));
    wr16_flags(A(5) + tFreq, M68K.d[6]);
    return true;
}

static int fm_do_next(void)
{
    A(4) = m68k_rd32(A(5) + tDataPointer);
    bclr_m8(A(5) + tPC, 1);
    int pops = 0;
    if (!next_note(&pops)) return pops - 1;
    abi_FMNoteOff();                                    /* .gotnote */
    tst_b(M68K.d[5]);
    if (flag(M68K_SR_N)) {
        /* FMSetFreq is a jsr: a rest goes through TrackSetRest's FinishTrackUpdate and
         * returns here, as the original does. */
        fm_set_freq();
        move_b(D(5), rd8_a4());
        if (flag(M68K_SR_N)) { A(4) -= 1; finish_track_update(); return 0; }
    }
    set_duration();                                     /* .gotduration */
    finish_track_update();
    return 0;
}

static int fm_update_track(void)
{
    subi_m8(A(5) + tDurationTimeout, 1);
    if (flag(M68K_SR_Z)) {
        bclr_m8(A(5) + tPC, 4);
        int p = fm_do_next();
        if (p) return p - 1;
        fm_prepare_note();
        abi_FMNoteOn();
        return 0;
    }
    int p = note_timeout_update();                      /* .notegoing */
    if (p) return p - 1;
    p = do_modulation();
    if (p) return p - 1;
    fm_update_freq();
    return 0;
}

/* ---- PSG ----------------------------------------------------------------------------- */
static void psg_update_freq(void)                      /* d6 = the frequency */
{
    move_b(D(0), m68k_rd8(A(5) + tDetune));
    ext_w(D(0));
    add_w(D(6), M68K.d[0]);
    if (pc_bit(2)) return;
    if (pc_bit(1)) return;
    move_b(D(0), m68k_rd8(A(5) + tVC));
    cmp_b(M68K.d[0], 0xE0);
    if (flag(M68K_SR_Z)) move_b(D(0), 0xC0);            /* noise: PSG 3's frequency */
    move_w(D(1), M68K.d[6]);                            /* .notnoise */
    and_b(D(1), 0x0F);
    or_b(D(0), lo_b(M68K.d[1]));
    lsr_w(D(6), 4);
    and_b(D(6), 0x3F);
    wr8_flags(PSG, M68K.d[0]);
    wr8_flags(PSG, M68K.d[6]);
}

static void psg_set_freq(void)
{
    sub_b(D(5), 0x81);
    if (flag(M68K_SR_C)) {                              /* .restpsg */
        bset_m8(A(5) + tPC, 1);
        wr16_flags(A(5) + tFreq, 0xFFFF);
        finish_track_update();
        abi_PSGNoteOff();
        return;
    }
    add_b(D(5), m68k_rd8(A(5) + tTranspose));
    and_w(D(5), 0x7F);
    lsl_w(D(5), 1);
    A(0) = S1_PSGFrequencies;
    wr16_flags(A(5) + tFreq, note_freq(A(0), (uint16_t)M68K.d[5]));
    finish_track_update();                              /* bra.w FinishTrackUpdate */
}

static int psg_do_next(void)
{
    bclr_m8(A(5) + tPC, 1);
    A(4) = m68k_rd32(A(5) + tDataPointer);
    int pops = 0;
    if (!next_note(&pops)) return pops - 1;
    tst_b(M68K.d[5]);                                   /* .gotnote */
    if (flag(M68K_SR_N)) {
        psg_set_freq();
        move_b(D(5), rd8_a4());
        tst_b(M68K.d[5]);
        if (flag(M68K_SR_N)) { A(4) -= 1; finish_track_update(); return 0; }
    }
    set_duration();
    finish_track_update();
    return 0;
}

/* PSGDoVolFX: the volume envelope's next step, then SetPSGVolume. */
static void psg_do_vol_fx(void)
{
    move_b(D(6), m68k_rd8(A(5) + tVolume));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A(5) + tVoiceIndex));
    if (flag(M68K_SR_Z)) { abi_SetPSGVolume(); return; }
    A(0) = m68k_rd32(S1_Go_PSGIndex);
    sub_w(D(0), 1);
    lsl_w(D(0), 2);
    A(0) = m68k_rd32(A(0) + sext_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A(5) + tVolEnvIndex));        /* FixBugs = 0 */
    if (s1_fixbugs) {                                   /* MOD(fixbugs): any negative byte holds */
        addi_m8(A(5) + tVolEnvIndex, 1);
        move_b(D(0), m68k_rd8(A(0) + sext_w(M68K.d[0])));
        if (lo_b(M68K.d[0]) & 0x80) { abi_VolEnvHold(); return; }
    } else {
    move_b(D(0), m68k_rd8(A(0) + sext_w(M68K.d[0])));
    addi_m8(A(5) + tVolEnvIndex, 1);
    if (btst(M68K.d[0], 7)) {
        cmp_b(M68K.d[0], 0x80);
        if (flag(M68K_SR_Z)) { abi_VolEnvHold(); return; }
    }
    }
    add_w(D(6), M68K.d[0]);                             /* .gotflutter */
    cmp_b(M68K.d[6], 0x10);
    if (!flag(M68K_SR_C)) moveq(D(6), 0x0F);
    abi_SetPSGVolume();
}

static int psg_update_track(void)
{
    subi_m8(A(5) + tDurationTimeout, 1);
    if (flag(M68K_SR_Z)) {
        bclr_m8(A(5) + tPC, 4);
        int p = psg_do_next();
        if (p) return p - 1;
        move_w(D(6), m68k_rd16(A(5) + tFreq));          /* PSGDoNoteOn */
        if (flag(M68K_SR_N)) bset_m8(A(5) + tPC, 1);    /* PSGSetRest */
        else psg_update_freq();
        psg_do_vol_fx();
        return 0;
    }
    int p = note_timeout_update();                      /* .notegoing */
    if (p) return p - 1;
    if (tst8(A(5) + tVoiceIndex)) psg_do_vol_fx();      /* PSGUpdateVolFX */
    p = do_modulation();
    if (p) return p - 1;
    psg_update_freq();
    return 0;
}

/* ---- Sound_PlayBGM / PlaySegaSound / PlaySoundID (they leave UpdateMusic: 1) --------- */
static void fm_psg_notes_off(void)                     /* .sendfmnoteoff, .psgnoteoff loops */
{
    A(5) = A(6) + rMusicFM;
    moveq(D(4), 6 - 1);
    do { abi_FMNoteOff(); A(5) += sext_w(M68K.d[6]); } while (dbf(4));
    moveq(D(4), 3 - 1);
    do { abi_PSGNoteOff(); A(5) += sext_w(M68K.d[6]); } while (dbf(4));
}

static void bgm_load_tracks(uint32_t tracks, uint32_t init, bool psg)
{
    A(1) = A(6) + tracks;
    A(2) = init;
    do {
        uint32_t a1 = A(1);
        bset_m8(a1 + tPC, 7);
        wr8_flags(a1 + tVC, m68k_rd8(A(2))); A(2) += 1;
        wr8_flags(a1 + tTempoDivider, M68K.d[4]);
        wr8_flags(a1 + tStackPointer, M68K.d[6]);
        if (!psg) wr8_flags(a1 + tAMSFMSPan, M68K.d[1]);
        wr8_flags(a1 + tDurationTimeout, M68K.d[5]);
        moveq(D(0), 0);
        move_w(D(0), rd16_a4());
        add_l(D(0), A(3));
        wr32_flags(a1 + tDataPointer, M68K.d[0]);
        wr16_flags(a1 + tTranspose, rd16_a4());
        if (psg) {
            move_b(D(0), rd8_a4());
            wr8_flags(a1 + tVoiceIndex, rd8_a4());
        }
        A(1) += sext_w(M68K.d[6]);
    } while (dbf(7));
}

/* d0 / d1 loaded with moveq (q) or move.b, as the original does for each write. */
static void fm_write(void (*w)(void), uint8_t reg, bool regq, uint8_t val, bool valq)
{
    if (regq) moveq(D(0), (int8_t)reg); else move_b(D(0), reg);
    if (valq) moveq(D(1), (int8_t)val); else move_b(D(1), val);
    w();
}

static int sound_play_bgm(void)
{
    cmp_b(M68K.d[7], 0x88);                             /* bgm_ExtraLife */
    if (flag(M68K_SR_Z)) {
        if (tst8(A(6) + r1upPlaying)) return 1;         /* .locdblret */
        A(5) = A(6) + rMusicTracks;
        moveq(D(0), 10 - 1);
        do { bclr_m8(A(5) + tPC, 2); A(5) += TRACK_LEN; } while (dbf(0));
        A(5) = A(6) + rSfxTracks;
        moveq(D(0), 6 - 1);
        do { bclr_m8(A(5) + tPC, 7); A(5) += TRACK_LEN; } while (dbf(0));
        clr8(A(6) + rSndPrio);
        A(0) = A(6);
        A(1) = A(6) + r1upCopy;
        move_w(D(0), 0x220 / 4 - 1);
        do {                                            /* .backupramloop */
            wr32_flags(A(1), m68k_rd32(A(0)));
            A(0) += 4; A(1) += 4;
        } while (dbf(0));
        wr8_flags(A(6) + r1upPlaying, 0x80);
        clr8(A(6) + rSndPrio);
    } else {
        clr8(A(6) + r1upPlaying);                       /* .bgmnot1up */
        clr8(A(6) + rFadeinCounter);
    }
    abi_InitMusicPlayback();                 /* .bgm_loadMusic */
    A(4) = m68k_rd32(S1_Go_SpeedUpIndex);
    sub_b(D(7), 0x81);
    wr8_flags(A(6) + rSpeedupTempo, m68k_rd8(A(4) + sext_w(M68K.d[7])));
    A(4) = m68k_rd32(S1_Go_MusicIndex);
    lsl_w(D(7), 2);
    A(4) = m68k_rd32(A(4) + sext_w(M68K.d[7]));
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(A(4)));
    add_l(D(0), A(4));
    wr32_flags(A(6) + rVoicePtr, M68K.d[0]);
    move_b(D(0), m68k_rd8(A(4) + 5));
    wr8_flags(A(6) + rTempoMod, M68K.d[0]);
    if (tst8(A(6) + rSpeedup)) move_b(D(0), m68k_rd8(A(6) + rSpeedupTempo));
    wr8_flags(A(6) + rMainTempo, M68K.d[0]);            /* .nospeedshoes */
    wr8_flags(A(6) + rMainTempoTimeout, M68K.d[0]);
    moveq(D(1), 0);
    A(3) = A(4);
    A(4) += 6;
    if (s1_fixbugs) {                                   /* MOD(fixbugs): set even with no FM track */
        move_b(D(4), m68k_rd8(A(3) + 4));
        moveq(D(6), TRACK_LEN);
        move_b(D(5), 1);
    }
    moveq(D(7), 0);                                     /* FixBugs = 0 order */
    move_b(D(7), m68k_rd8(A(3) + 2));
    if (!flag(M68K_SR_Z)) {
        sub_b(D(7), 1);
        move_b(D(1), 0xC0);
        move_b(D(4), m68k_rd8(A(3) + 4));
        moveq(D(6), TRACK_LEN);
        move_b(D(5), 1);
        bgm_load_tracks(rMusicTracks, S1_FMDACInitBytes, false);
        ccr_cmp(m68k_rd8(A(3) + 2), 7, 8);
        if (flag(M68K_SR_Z)) fm_write(abi_WriteFMI, 0x2B, true, 0, true);   /* 7 tracks: DAC off */
        else {                                          /* .silencefm6 */
            fm_write(abi_WriteFMI, 0x28, true, 6, true);
            fm_write(abi_WriteFMII, 0x42, false, 0x7F, true);
            fm_write(abi_WriteFMII, 0x4A, false, 0x7F, true);
            fm_write(abi_WriteFMII, 0x46, false, 0x7F, true);
            fm_write(abi_WriteFMII, 0x4E, false, 0x7F, true);
            fm_write(abi_WriteFMII, 0xB6, false, 0xC0, false);
        }
    }
    moveq(D(7), 0);                                     /* .bgm_fmdone */
    move_b(D(7), m68k_rd8(A(3) + 3));
    if (!flag(M68K_SR_Z)) {
        sub_b(D(7), 1);
        bgm_load_tracks(rMusicPSG, S1_PSGInitBytes, true);
    }
    A(1) = A(6) + rSfxTracks;                           /* .bgm_psgdone */
    moveq(D(7), 6 - 1);
    do {                                                /* .sfxstoploop: SFX keep their channels */
        if (tst8(A(1) + tPC) & 0x80) {
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(A(1) + tVC));
            if (flag(M68K_SR_N)) lsr_b(D(0), 3);
            else { sub_b(D(0), 2); lsl_b(D(0), 2); }
            A(0) = S1_SFX_BGMChannelRAM;                /* .gotchannelindex */
            A(0) = m68k_rd32(A(0) + sext_w(M68K.d[0]));
            bset_m8(A(0) + tPC, 2);
        }
        A(1) += sext_w(M68K.d[6]);                      /* .sfxnext */
    } while (dbf(7));
    if (tst16(A(6) + rSpcFM4) & 0x8000) bset_m8(A(6) + rMusicFM4 + tPC, 2);
    if (tst16(A(6) + rSpcPSG3) & 0x8000) bset_m8(A(6) + rMusicPSG3 + tPC, 2);
    fm_psg_notes_off();
    return 1;                                           /* addq.w #4,sp */
}

static int play_sega_sound(void)                       /* $E1: the "SEGA" sample */
{
    wr8_flags(Z80_DAC_SAMPLE, 0x88);
    start_z80();
    move_w(D(1), 0x11);
    do {                                                /* .busyloop_outer */
        move_w(D(0), 0xFFFF);
        while (dbf(0)) {}                               /* nop; dbf: no bus access */
    } while (dbf(1));
    /*
     * The loop's time, with VINT masked (this runs inside VBlank): ~2.15 s during which the
     * Z80 plays the voice and the game is frozen. 18 x (move.w 8 + 65536 nops x 4 +
     * 65535 dbf taken x 10 + 14) + 17 dbf taken x 10 + 14.
     */
    stall_cycles(18u * (8u + 65536u * 4u + 65535u * 10u + 14u) + 17u * 10u + 14u);
    return 1;
}

static int play_sound_id(void)
{
    moveq(D(7), 0);
    move_b(D(7), m68k_rd8(A(6) + rSoundID));
    if (flag(M68K_SR_Z)) { abi_StopAllSound(); return 0; }   /* beq.w: a jump */
    if (!flag(M68K_SR_N)) return 0;
    wr8_flags(A(6) + rSoundID, 0x80);
    cmp_b(M68K.d[7], FIX(0x93, 0x93 + 0x0C));           /* FixBugs = 0: bgm__Last + $C (MOD(fixbugs)) */
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) return sound_play_bgm();
    cmp_b(M68K.d[7], 0xA0);
    if (flag(M68K_SR_C)) return 0;
    cmp_b(M68K.d[7], 0xCF);
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) { abi_Sound_PlaySFX(); return 0; }
    cmp_b(M68K.d[7], 0xD0);
    if (flag(M68K_SR_C)) return 0;
    if (s1_fixbugs) {                                   /* MOD(fixbugs): $D0 only, then $E0- */
        cmp_b(M68K.d[7], 0xD0);
        if (lo_b(M68K.d[7]) <= 0xD0) { abi_Sound_PlaySpecial(); return 0; }
        cmp_b(M68K.d[7], 0xE0);
        if (lo_b(M68K.d[7]) < 0xE0) return 0;
    } else {
    cmp_b(M68K.d[7], 0xD0 + 0x10);                      /* FixBugs = 0: spec__Last + $10 */
    if (flag(M68K_SR_C)) { abi_Sound_PlaySpecial(); return 0; }
    }
    cmp_b(M68K.d[7], 0xE4);
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) return 0;
    sub_b(D(7), 0xE0);                                  /* Sound_E0toE4 */
    lsl_w(D(7), 2);
    switch (lo_w(M68K.d[7]) >> 2) {
    case 0: abi_FadeOutMusic(); return 0;
    case 1: return play_sega_sound();
    case 2: abi_SpeedUpMusic(); return 0;
    case 3: abi_SlowDownMusic(); return 0;
    case 4: abi_StopAllSound(); return 0;
    default: jump_routine(S1_Sound_ExIndex + lo_w(M68K.d[7])); return 0;
    }
}

/* ---- UpdateMusic --------------------------------------------------------------------- */
typedef int (*track_fn)(void);

/* adda.w #len,a5; tst.b PlaybackControl(a5); bpl: skip; jsr update. */
static bool next_tracks(int count, track_fn fn)
{
    moveq(D(7), (int8_t)(count - 1));
    do {
        A(5) += TRACK_LEN;
        if (tst8(A(5) + tPC) & 0x80) {
            int p = fn();
            if (p) return false;                        /* left UpdateMusic */
        }
    } while (dbf(7));
    return true;
}

static bool one_track(track_fn fn)
{
    A(5) += TRACK_LEN;
    if (!(tst8(A(5) + tPC) & 0x80)) return true;
    return fn() == 0;
}

void abi_UpdateMusic(void)
{
    for (;;) {
        wr16_flags(Z80_BUSREQ, 0x100);                  /* stopZ80; three nops */
        while (btst(m68k_rd8(Z80_BUSREQ), 0)) {}        /* .updateloop */
        if (!btst(m68k_rd8(Z80_DAC_STATUS), 7)) break;
        start_z80();                                    /* the DAC driver is busy: retry */
    }
    A(6) = SND_RAM;                                     /* .driverinput */
    clr8(A(6) + rVoiceSelector);
    if (tst8(A(6) + rPauseMusic)) { abi_PauseMusic(); return; }
    subi_m8(A(6) + rMainTempoTimeout, 1);
    if (flag(M68K_SR_Z)) abi_TempoWait();
    move_b(D(0), m68k_rd8(A(6) + rFadeoutCounter));     /* .skipdelay */
    if (!flag(M68K_SR_Z)) abi_DoFadeOut();
    if (tst8(A(6) + rFadeinFlag)) abi_DoFadeIn();
    if (s1_fixbugs) {                                   /* MOD(fixbugs): the three queues */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A(6) + rQueue0 + 2));
        move_w(D(0), lo_w(M68K.d[0]) | m68k_rd16(A(6) + rQueue0));
        if (lo_w(M68K.d[0])) abi_CycleSoundQueue();
    } else
    if (tst16(A(6) + rQueue0)) abi_CycleSoundQueue();   /* FixBugs = 0: two of three */
    ccr_cmp(m68k_rd8(A(6) + rSoundID), 0x80, 8);        /* .nosndinput */
    if (!flag(M68K_SR_Z) && play_sound_id()) return;
    A(5) = A(6) + rMusicTracks;                         /* .nonewsound */
    if (tst8(A(5) + tPC) & 0x80) { if (dac_update_track()) return; }
    clr8(A(6) + rUpdatingDAC);                          /* .dacdone */
    if (!next_tracks(6, fm_update_track)) return;
    if (!next_tracks(3, psg_update_track)) return;
    wr8_flags(A(6) + rVoiceSelector, 0x80);             /* SFX */
    if (!next_tracks(3, fm_update_track)) return;
    if (!next_tracks(3, psg_update_track)) return;
    wr8_flags(A(6) + rVoiceSelector, 0x40);             /* special SFX */
    if (!one_track(fm_update_track)) return;
    if (!one_track(psg_update_track)) return;
    start_z80();                                        /* DoStartZ80 */
}
