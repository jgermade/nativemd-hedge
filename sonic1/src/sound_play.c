/*
 * sound_play.c - the sound driver's commands (s1disasm: s1.sounddriver.asm, FixBugs = 0):
 * the sound queue, the SFX and special SFX players and their stop routines, the music
 * fades, the tempo (speed shoes), StopAllSound, InitMusicPlayback and PauseMusic.
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define Z80_BUSREQ 0xA11100u
#define PSG        0xC00011u

enum {
    tPC = 0x00, tVC = 0x01, tTempoDivider = 0x02, tDataPointer = 0x04, tTranspose = 0x08,
    tVolume = 0x09, tAMSFMSPan = 0x0A, tVoiceIndex = 0x0B, tStackPointer = 0x0D,
    tDurationTimeout = 0x0E, tPSGNoise = 0x1F, tVoicePtr = 0x20, TRACK_LEN = 0x30,
};
enum {
    rSndPrio = 0x00, rMainTempoTimeout = 0x01, rMainTempo = 0x02, rPauseMusic = 0x03,
    rFadeoutCounter = 0x04, rFadeoutDelay = 0x06, rSoundID = 0x09, rQueue0 = 0x0A,
    rVoicePtr = 0x18, rSpecialVoicePtr = 0x20, rFadeinFlag = 0x24, rFadeinDelay = 0x25,
    rFadeinCounter = 0x26, r1upPlaying = 0x27, rTempoMod = 0x28, rSpeedupTempo = 0x29,
    rSpeedup = 0x2A, rRingSpeaker = 0x2B, rPushPlaying = 0x2C,
    rMusicTracks = 0x40, rMusicFM = 0x70, rMusicFM4 = 0x100, rMusicPSG3 = 0x1F0,
    rSfxTracks = 0x220, rSfxFM = 0x220, rSfxFM4 = 0x250, rSfxPSG3 = 0x310, rSpcTracks = 0x340,
    rSpcFM4 = 0x340, rSpcPSG3 = 0x370, r1upCopy = 0x3A0,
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
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static void tst_b(uint32_t v) { ccr_logic(lo_b(v), 8); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void copy8(uint32_t from, uint32_t to) { wr8_flags(to, m68k_rd8(from)); }
static bool pc_bit(unsigned b) { return btst(m68k_rd8(A(5) + tPC), b); }
static void or_b(uint32_t *d, uint8_t m) { move_b(d, lo_b(*d) | m); }
static void start_z80(void) { wr16_flags(Z80_BUSREQ, 0); }
static void bchg_d(uint32_t *d, unsigned bit)          /* bchg #bit,dN (byte operand) */
{
    ccr_set(M68K_SR_Z, !((*d >> bit) & 1));
    *d ^= 1u << bit;
}
static void clear_track(uint32_t t)                    /* moveq #$B,d0; clr.l (a2)+; dbf */
{
    A(2) = t;
    moveq(D(0), TRACK_LEN / 4 - 1);
    do { m68k_clr32(A(2)); ccr_logic(0, 32); A(2) += 4; } while (dbf(0));
}

/* ---- Tempo ----------------------------------------------------------------------------- */
void abi_TempoWait(void)                               /* every music track waits a frame */
{
    copy8(A(6) + rMainTempo, A(6) + rMainTempoTimeout);
    A(0) = A(6) + rMusicTracks + tDurationTimeout;
    moveq(D(0), TRACK_LEN);
    moveq(D(1), 10 - 1);
    do {
        addi_m8(A(0), 1);
        A(0) += sext_w(M68K.d[0]);
    } while (dbf(1));
}

static void set_tempo(uint32_t ram, uint8_t from, bool speedup)
{
    copy8(ram + from, ram + rMainTempo);
    copy8(ram + from, ram + rMainTempoTimeout);
    if (speedup) wr8_flags(ram + rSpeedup, 0x80);
    else clr8(ram + rSpeedup);
}

void abi_SpeedUpMusic(void)
{
    bool up1 = tst8(A(6) + r1upPlaying) != 0;
    set_tempo(up1 ? A(6) + r1upCopy : A(6), rSpeedupTempo, true);
}

void abi_SlowDownMusic(void)
{
    bool up1 = tst8(A(6) + r1upPlaying) != 0;
    set_tempo(up1 ? A(6) + r1upCopy : A(6), rTempoMod, false);
}

/* ---- Queue ----------------------------------------------------------------------------- */
void abi_CycleSoundQueue(void)
{
    A(0) = m68k_rd32(S1_Go_SoundPriorities);
    A(1) = A(6) + rQueue0;
    move_b(D(3), m68k_rd8(A(6) + rSndPrio));
    moveq(D(4), 3 - 1);
    do {                                                /* .inputloop */
        move_b(D(0), m68k_rd8(A(1)));
        move_b(D(1), M68K.d[0]);
        clr8(A(1)); A(1) += 1;
        sub_b(D(0), 0x81);                              /* bgm__First */
        if (flag(M68K_SR_C)) continue;
        ccr_cmp(m68k_rd8(A(6) + rSoundID), 0x80, 8);
        if (!flag(M68K_SR_Z)) {                         /* a sound waits: back to the queue */
            wr8_flags(A(6) + rQueue0, M68K.d[1]);
            continue;
        }
        and_w(D(0), 0x7F);                              /* .havesound: by priority */
        move_b(D(2), m68k_rd8(A(0) + sext_w(M68K.d[0])));
        cmp_b(M68K.d[2], M68K.d[3]);
        if (flag(M68K_SR_C)) continue;
        move_b(D(3), M68K.d[2]);
        wr8_flags(A(6) + rSoundID, M68K.d[1]);
    } while (dbf(4));
    tst_b(M68K.d[3]);
    if (flag(M68K_SR_N)) return;
    wr8_flags(A(6) + rSndPrio, M68K.d[3]);
}

/* ---- Silence --------------------------------------------------------------------------- */
void abi_StopAllSound(void)
{
    moveq(D(0), 0x2B);
    move_b(D(1), 0x80);                                 /* DAC enabled */
    abi_WriteFMI();
    moveq(D(0), 0x27);
    moveq(D(1), 0);
    abi_WriteFMI();
    A(0) = A(6);
    move_w(D(0), FIX(0x3A0 / 4 - 1, (0x3A0 - 0x10) / 4 - 1));   /* FixBugs = 0: $10 bytes short (MOD(fixbugs)) */
    do { m68k_clr32(A(0)); ccr_logic(0, 32); A(0) += 4; } while (dbf(0));
    wr8_flags(A(6) + rSoundID, 0x80);
    abi_FMSilenceAll();
    abi_PSGSilenceAll();
}

void abi_InitMusicPlayback(void)
{
    A(0) = A(6);
    move_b(D(1), m68k_rd8(A(6) + rSndPrio));
    move_b(D(2), m68k_rd8(A(6) + r1upPlaying));
    move_b(D(3), m68k_rd8(A(6) + rSpeedup));
    move_b(D(4), m68k_rd8(A(6) + rFadeinCounter));
    move_w(D(5), m68k_rd16(A(6) + rQueue0));
    if (s1_fixbugs) move_b(D(6), m68k_rd8(A(6) + rQueue0 + 2));   /* MOD(fixbugs): queue 2 kept */
    move_w(D(0), 0x220 / 4 - 1);
    do { m68k_clr32(A(0)); ccr_logic(0, 32); A(0) += 4; } while (dbf(0));
    wr8_flags(A(6) + rSndPrio, M68K.d[1]);
    wr8_flags(A(6) + r1upPlaying, M68K.d[2]);
    wr8_flags(A(6) + rSpeedup, M68K.d[3]);
    wr8_flags(A(6) + rFadeinCounter, M68K.d[4]);
    wr16_flags(A(6) + rQueue0, M68K.d[5]);
    if (s1_fixbugs) wr8_flags(A(6) + rQueue0 + 2, M68K.d[6]);
    wr8_flags(A(6) + rSoundID, 0x80);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): the tracks' channel bytes */
        A(1) = A(6) + rMusicTracks + tVC;
        A(2) = S1_FMDACInitBytes;
        for (int part = 0; part < 2; part++) {
            moveq(D(1), part ? 3 - 1 : 7 - 1);
            if (part) A(2) = S1_PSGInitBytes;
            do {
                m68k_wr8(A(1), m68k_rd8(A(2))); A(2) += 1;
                A(1) += TRACK_LEN;
            } while (dbf(1));
        }
        return;
    }
    abi_FMSilenceAll();                                 /* FixBugs = 0 */
    abi_PSGSilenceAll();
}

/* ---- PauseMusic: entered with the flags of tst.b f_pausemusic(a6) ------------------ */
static void restore_pan(uint32_t t)                    /* playing and not overridden: AMS/FMS/pan */
{
    A(5) = t;
    if (!pc_bit(7)) return;
    if (pc_bit(2)) return;
    move_b(D(0), 0xB4);
    move_b(D(1), m68k_rd8(A(5) + tAMSFMSPan));
    abi_WriteFMIorII();
}

void abi_PauseMusic(void)
{
    if (flag(M68K_SR_N)) {                              /* .unpausemusic */
        clr8(A(6) + rPauseMusic);
        moveq(D(3), TRACK_LEN);
        A(5) = A(6) + rMusicTracks;
        moveq(D(4), 7 - 1);
        do { restore_pan(A(5)); A(5) += sext_w(M68K.d[3]); } while (dbf(4));
        A(5) = A(6) + rSfxFM;
        moveq(D(4), 3 - 1);
        do { restore_pan(A(5)); A(5) += sext_w(M68K.d[3]); } while (dbf(4));
        restore_pan(A(6) + rSpcTracks);
        start_z80();
        return;
    }
    ccr_cmp(m68k_rd8(A(6) + rPauseMusic), 2, 8);
    if (flag(M68K_SR_Z)) { start_z80(); return; }       /* already silenced */
    wr8_flags(A(6) + rPauseMusic, 2);
    moveq(D(3), 2);
    move_b(D(0), 0xB4);
    moveq(D(1), 0);
    do {                                                /* .killpanloop */
        abi_WriteFMI();
        abi_WriteFMII();
        add_b(D(0), 1);
    } while (dbf(3));
    moveq(D(3), 2);
    moveq(D(0), 0x28);
    do {                                                /* .noteoffloop */
        move_b(D(1), M68K.d[3]);
        abi_WriteFMI();
        add_b(D(1), 4);
        abi_WriteFMI();
    } while (dbf(3));
    abi_PSGSilenceAll();
    start_z80();                                        /* bra.w DoStartZ80 */
}

/* ---- SFX ------------------------------------------------------------------------------- */
/* Track set-up shared by the SFX players: (a1)+ PlaybackControl / VoiceControl, the data
 * offset, transposition / volume; d5 = tempo divider, d6 = the stack pointer, a3 = base. */
static void sfx_track_init(void)
{
    clear_track(A(5));
    wr16_flags(A(5) + tPC, m68k_rd16(A(1))); A(1) += 2;
    wr8_flags(A(5) + tTempoDivider, M68K.d[5]);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(A(1))); A(1) += 2;
    add_l(D(0), A(3));
    wr32_flags(A(5) + tDataPointer, M68K.d[0]);
    /* MOD(fixbugs): Teleport's FM5 transposition $10, not $90 (FixMusicAndSFXDataBugs) */
    wr16_flags(A(5) + tTranspose, s1_fixbugs && A(1) == 0x0791A0u ? 0x1000 : m68k_rd16(A(1))); A(1) += 2;
    wr8_flags(A(5) + tDurationTimeout, 1);
    wr8_flags(A(5) + tStackPointer, M68K.d[6]);
}

/* The header: a3 = the sound, d1 or the special voice pointer = voices, d5 = tempo
 * divider, d7 = channels - 1 (FixBugs = 0: d7's upper bits kept), d6 = track length. */
static void sfx_header(uint32_t index_ptr, uint8_t first)
{
    A(0) = m68k_rd32(index_ptr);
    sub_b(D(7), first);
    lsl_w(D(7), 2);
    A(3) = m68k_rd32(A(0) + sext_w(M68K.d[7]));
    A(1) = A(3);
}

void abi_Sound_PlaySFX(void)
{
    if (tst8(A(6) + r1upPlaying) || tst8(A(6) + rFadeoutCounter) || tst8(A(6) + rFadeinFlag)) {
        clr8(A(6) + rSndPrio);                          /* .clear_sndprio */
        return;
    }
    cmp_b(M68K.d[7], 0xB5);                             /* sfx_Ring: alternate the speakers */
    if (flag(M68K_SR_Z)) {
        if (!tst8(A(6) + rRingSpeaker)) move_b(D(7), 0xCE);   /* sfx_RingLeft */
        bchg_m8(A(6) + rRingSpeaker, 0);                /* .gotringspeaker */
    }
    cmp_b(M68K.d[7], 0xA7);                             /* .sfx_notRing: sfx_Push */
    if (flag(M68K_SR_Z)) {
        if (tst8(A(6) + rPushPlaying)) return;
        wr8_flags(A(6) + rPushPlaying, 0x80);
    }
    sfx_header(S1_Go_SoundIndex, 0xA0);                 /* .sfx_notPush */
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(A(1))); A(1) += 2;
    add_l(D(1), A(3));
    move_b(D(5), m68k_rd8(A(1))); A(1) += 1;
    if (s1_fixbugs) moveq(D(7), 0);                     /* MOD(fixbugs) */
    move_b(D(7), m68k_rd8(A(1))); A(1) += 1;
    sub_b(D(7), 1);
    moveq(D(6), TRACK_LEN);
    do {                                                /* .sfx_loadloop */
        moveq(D(3), 0);
        move_b(D(3), m68k_rd8(A(1) + 1));
        move_b(D(4), M68K.d[3]);
        if (!flag(M68K_SR_N)) {                         /* FM */
            sub_w(D(3), 2);
            lsl_w(D(3), 2);
            A(5) = S1_SFX_BGMChannelRAM;
            A(5) = m68k_rd32(A(5) + sext_w(M68K.d[3]));
            bset_m8(A(5) + tPC, 2);
        } else {                                        /* .sfxinitpsg */
            lsr_w(D(3), 3);
            A(5) = S1_SFX_BGMChannelRAM;
            A(5) = m68k_rd32(A(5) + sext_w(M68K.d[3]));
            bset_m8(A(5) + tPC, 2);
            cmp_b(M68K.d[4], 0xC0);
            if (flag(M68K_SR_Z)) {                      /* PSG 3: silence it and the noise */
                move_b(D(0), M68K.d[4]);
                or_b(D(0), 0x1F);
                wr8_flags(PSG, M68K.d[0]);
                bchg_d(D(0), 5);
                wr8_flags(PSG, M68K.d[0]);
            }
        }
        A(5) = m68k_rd32(S1_SFX_SFXChannelRAM + sext_w(M68K.d[3]));   /* .sfxoverridedone */
        sfx_track_init();
        tst_b(M68K.d[4]);
        if (!flag(M68K_SR_N)) {
            wr8_flags(A(5) + tAMSFMSPan, 0xC0);
            wr32_flags(A(5) + tVoicePtr, M68K.d[1]);
        }
    } while (dbf(7));                                   /* .sfxpsginitdone */
    if (tst8(A(6) + rSfxFM4) & 0x80) bset_m8(A(6) + rSpcFM4 + tPC, 2);
    if (tst8(A(6) + rSfxPSG3) & 0x80) bset_m8(A(6) + rSpcPSG3 + tPC, 2);   /* .doneoverride */
}

void abi_Sound_PlaySpecial(void)
{
    if (tst8(A(6) + r1upPlaying) || tst8(A(6) + rFadeoutCounter) || tst8(A(6) + rFadeinFlag))
        return;
    sfx_header(S1_Go_SpecSoundIndex, 0xD0);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(A(1))); A(1) += 2;
    add_l(D(0), A(3));
    wr32_flags(A(6) + rSpecialVoicePtr, M68K.d[0]);
    move_b(D(5), m68k_rd8(A(1))); A(1) += 1;
    if (s1_fixbugs) moveq(D(7), 0);                     /* MOD(fixbugs) */
    move_b(D(7), m68k_rd8(A(1))); A(1) += 1;
    sub_b(D(7), 1);
    moveq(D(6), TRACK_LEN);
    do {                                                /* .sfxloadloop */
        move_b(D(4), m68k_rd8(A(1) + 1));
        if (!flag(M68K_SR_N)) {
            bset_m8(A(6) + rMusicFM4 + tPC, 2);
            A(5) = A(6) + rSpcFM4;
        } else {                                        /* .sfxoverridepsg */
            bset_m8(A(6) + rMusicPSG3 + tPC, 2);
            A(5) = A(6) + rSpcPSG3;
        }
        sfx_track_init();                               /* .sfxinitpsg */
        tst_b(M68K.d[4]);
        if (!flag(M68K_SR_N)) wr8_flags(A(5) + tAMSFMSPan, 0xC0);
    } while (dbf(7));
    if (tst8(A(6) + rSfxFM4) & 0x80) bset_m8(A(6) + rSpcFM4 + tPC, 2);
    if (!(tst8(A(6) + rSfxPSG3) & 0x80)) return;        /* .doneoverride */
    bset_m8(A(6) + rSpcPSG3 + tPC, 2);
    or_b(D(4), 0x1F);
    wr8_flags(PSG, M68K.d[4]);
    bchg_d(D(4), 5);
    wr8_flags(PSG, M68K.d[4]);
}

/* A channel handed back to the music: not overridden, resting, its voice again. */
static void give_back_fm(uint32_t t)
{
    A(5) = t;
    bclr_m8(A(5) + tPC, 2);
    bset_m8(A(5) + tPC, 1);
    if (s1_fixbugs) moveq(D(0), 0);                     /* MOD(fixbugs) */
    move_b(D(0), m68k_rd8(A(5) + tVoiceIndex));         /* FixBugs = 0: d0's upper bits kept */
    abi_SetVoice();
}

static void give_back_psg(void)                        /* a0 = the music track */
{
    bclr_m8(A(0) + tPC, 2);
    bset_m8(A(0) + tPC, 1);
    ccr_cmp(m68k_rd8(A(0) + tVC), 0xE0, 8);
    if (flag(M68K_SR_Z)) wr8_flags(PSG, m68k_rd8(A(0) + tPSGNoise));
}

void abi_StopSFX(void)
{
    clr8(A(6) + rSndPrio);
    A(5) = A(6) + rSfxTracks;
    moveq(D(7), 6 - 1);
    do {                                                /* .trackloop */
        if (tst8(A(5) + tPC) & 0x80) {
            bclr_m8(A(5) + tPC, 7);
            moveq(D(3), 0);
            move_b(D(3), m68k_rd8(A(5) + tVC));
            if (!flag(M68K_SR_N)) {
                abi_FMNoteOff();
                cmp_b(M68K.d[3], 4);
                if (flag(M68K_SR_Z) && (tst8(A(6) + rSpcFM4) & 0x80)) {
                    /* FixBugs = 0: a3 is not saved here; the stale a3 comes back. */
                    if (s1_fixbugs) A(3) = A(5);        /* MOD(fixbugs) */
                    A(1) = m68k_rd32(A(6) + rSpecialVoicePtr);
                    give_back_fm(A(6) + rSpcFM4);
                } else {                                /* .getfmpointer */
                    sub_b(D(3), 2);
                    lsl_b(D(3), 2);
                    A(0) = S1_SFX_BGMChannelRAM;
                    A(3) = A(5);
                    uint32_t t = m68k_rd32(A(0) + sext_w(M68K.d[3]));
                    A(1) = m68k_rd32(A(6) + rVoicePtr);
                    give_back_fm(t);
                }
                A(5) = A(3);
            } else {                                    /* .trackpsg */
                abi_PSGNoteOff();
                A(0) = A(6) + rSpcPSG3;
                bool keep = false;
                if (!s1_fixbugs || (tst8(A(0) + tPC) & 0x80)) {   /* MOD(fixbugs): only if it plays */
                cmp_b(M68K.d[3], 0xE0);
                keep = flag(M68K_SR_Z);
                if (!keep) { cmp_b(M68K.d[3], 0xC0); keep = flag(M68K_SR_Z); }
                }
                if (!keep) {                            /* .getchannelptr */
                    lsr_b(D(3), 3);
                    A(0) = S1_SFX_BGMChannelRAM;
                    A(0) = m68k_rd32(A(0) + sext_w(M68K.d[3]));
                }
                give_back_psg();                        /* .gotpsgpointer */
            }
        }
        A(5) += TRACK_LEN;                              /* .nexttrack */
    } while (dbf(7));
}

void abi_StopSpecialSFX(void)
{
    A(5) = A(6) + rSpcFM4;
    if ((tst8(A(5) + tPC) & 0x80)) {
        bclr_m8(A(5) + tPC, 7);
        if (!pc_bit(2)) {
            abi_SendFMNoteOff();
            A(5) = A(6) + rMusicFM4;
            bclr_m8(A(5) + tPC, 2);
            bset_m8(A(5) + tPC, 1);
            if (tst8(A(5) + tPC) & 0x80) {
                A(1) = m68k_rd32(A(6) + rVoicePtr);
                if (s1_fixbugs) moveq(D(0), 0);         /* MOD(fixbugs) */
                move_b(D(0), m68k_rd8(A(5) + tVoiceIndex));
                abi_SetVoice();
            }
        }
    }
    A(5) = A(6) + rSpcPSG3;                             /* .fadedfm */
    if (!(tst8(A(5) + tPC) & 0x80)) return;
    bclr_m8(A(5) + tPC, 7);
    if (pc_bit(2)) return;
    abi_SendPSGNoteOff();
    A(5) = A(6) + rMusicPSG3;
    bclr_m8(A(5) + tPC, 2);
    bset_m8(A(5) + tPC, 1);
    if (!(tst8(A(5) + tPC) & 0x80)) return;
    ccr_cmp(m68k_rd8(A(5) + tVC), 0xE0, 8);
    if (flag(M68K_SR_Z)) wr8_flags(PSG, m68k_rd8(A(5) + tPSGNoise));
}

/* ---- Fades ----------------------------------------------------------------------------- */
void abi_FadeOutMusic(void)
{
    abi_StopSFX();
    abi_StopSpecialSFX();
    wr8_flags(A(6) + rFadeoutDelay, 3);
    wr8_flags(A(6) + rFadeoutCounter, 0x28);
    clr8(A(6) + rMusicTracks + tPC);
    clr8(A(6) + rSpeedup);
}

void abi_DoFadeOut(void)
{
    move_b(D(0), m68k_rd8(A(6) + rFadeoutDelay));
    if (!flag(M68K_SR_Z)) { subi_m8(A(6) + rFadeoutDelay, 1); return; }
    subi_m8(A(6) + rFadeoutCounter, 1);                 /* .continuefade */
    if (flag(M68K_SR_Z)) { abi_StopAllSound(); return; }
    wr8_flags(A(6) + rFadeoutDelay, 3);
    A(5) = A(6) + rMusicFM;
    moveq(D(7), 6 - 1);
    do {                                                /* .fmloop */
        if (tst8(A(5) + tPC) & 0x80) {
            addi_m8(A(5) + tVolume, 1);
            if (flag(M68K_SR_N)) bclr_m8(A(5) + tPC, 7);   /* silent: stop it */
            else abi_SendVoiceTL();
        }
        A(5) += TRACK_LEN;
    } while (dbf(7));
    moveq(D(7), 3 - 1);
    do {                                                /* .psgloop */
        if (tst8(A(5) + tPC) & 0x80) {
            addi_m8(A(5) + tVolume, 1);
            ccr_cmp(m68k_rd8(A(5) + tVolume), 0x10, 8);
            if (!flag(M68K_SR_C)) bclr_m8(A(5) + tPC, 7);
            else {
                move_b(D(6), m68k_rd8(A(5) + tVolume));
                abi_SetPSGVolume();
            }
        }
        A(5) += TRACK_LEN;
    } while (dbf(7));
}

void abi_DoFadeIn(void)
{
    if (tst8(A(6) + rFadeinDelay)) { subi_m8(A(6) + rFadeinDelay, 1); return; }
    if (!tst8(A(6) + rFadeinCounter)) {                 /* .fadedone */
        bclr_m8(A(6) + rMusicTracks + tPC, 2);
        clr8(A(6) + rFadeinFlag);
        if (s1_fixbugs && (tst8(A(6) + rMusicTracks + tPC) & 0x80)) {   /* MOD(fixbugs): the DAC's pan */
            moveq(D(0), (int8_t)0xB6);
            move_b(D(1), m68k_rd8(A(6) + rMusicTracks + tAMSFMSPan));
            abi_WriteFMII();
        }
        return;
    }
    subi_m8(A(6) + rFadeinCounter, 1);
    wr8_flags(A(6) + rFadeinDelay, 2);
    A(5) = A(6) + rMusicFM;
    moveq(D(7), 6 - 1);
    do {
        if (tst8(A(5) + tPC) & 0x80) {
            subi_m8(A(5) + tVolume, 1);
            abi_SendVoiceTL();
        }
        A(5) += TRACK_LEN;
    } while (dbf(7));
    moveq(D(7), 3 - 1);
    do {
        if (tst8(A(5) + tPC) & 0x80) {
            subi_m8(A(5) + tVolume, 1);
            move_b(D(6), m68k_rd8(A(5) + tVolume));
            cmp_b(M68K.d[6], 0x10);
            if (!flag(M68K_SR_C)) moveq(D(6), 0x0F);
            abi_SetPSGVolume();
        }
        A(5) += TRACK_LEN;
    } while (dbf(7));
}
