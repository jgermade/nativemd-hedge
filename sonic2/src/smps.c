/*
 * smps.c - the sound driver, a Z80 program (s2disasm: s2.sounddriver.asm; REV01, OptimiseDriver
 * = 0, FixDriverBugs = 0): SMPS's music and sound effects on the YM2612 and the PSG, once a
 * frame in the Z80's interrupt, and the drums as DPCM on the DAC the rest of the time.
 *
 * Its data stay where the original has them, in Z80 RAM (struct driver_ram and the tables of
 * the program's image, which the 68000 unpacks: sounddriver.c), so the 68000 finds its queue
 * and a saved state holds the music. Not written: the operands the original patches in its own
 * code (but the drum's rate, which has to last) and its stack.
 *
 * T(n): n cycles pass, the ones the original's instructions take, so that the chips get each
 * write at its time and the drums stop as long as the original's do while the music is
 * updated. An rst is counted with its target; a call or jump, by the caller. Checked against
 * the original program interpreted (nativemd harness/z80interp.c): sonic2/scripts/smps.sh.
 */
#include "sonic2.h"
#include "smps.h"

#define T(n) z80_delay(n)

/* ---- Addresses --------------------------------------------------------------------- */

#define zYM2612_A0      0x4000u
#define zYM2612_D0      0x4001u
#define zYM2612_A1      0x4002u
#define zYM2612_D1      0x4003u
#define zBankRegister   0x6000u
#define zPSG            0x7F11u
#define zROMWindow      0x8000u

#define SndDAC_Start    0x0ED100u                       /* the 68000's: the banks */
#define MusicPoint1     0x0F0000u
#define Snd_Sega        0x0F1E8Cu
#define MusicPoint2     0x0F8000u
#define SoundIndex      0x0FEE91u
#define window(rom)     ((uint16_t)(zROMWindow + ((rom) & 0x7FFFu)))    /* zmake68kPtr */
#define Snd_Sega_pairs  0x30BAu                         /* two samples each */
#define Snd_Sega_rate   0x0Cu

#define zPalModeByte        0x0007u                     /* the program's image: tables, patched data */
#define zDACStoreDelay_rate 0x010Cu                     /* the low byte of its operand */
#define zDACDecodeTbl       0x01B3u
#define zMusicTrackOffs     0x01C3u
#define zSFXTrackOffs       0x01D3u
#define zPSGFrequencies     0x0359u
#define zFrequencies        0x0534u
#define zFMDACInitBytes     0x0916u
#define zPSGInitBytes       0x091Du
#define zVolTLMaskTbl       0x0DF1u
#define zSFXPriority        0x0FD8u
#define zPSG_EnvTbl         0x1029u
#define zMasterPlaylist     0x11F5u
#define zSpedUpTempoTable   0x1214u
#define zDACPtrTbl          0x1233u
#define zDACMasterPlaylist  0x124Fu
#define zMusicData          0x1380u                     /* a compressed song, unpacked */

/* ---- Sounds ------------------------------------------------------------------------ */

enum {
    MusID__First = 0x81, MusID_ExtraLife = 0x98, MusID__End = 0xA0,
    SndID__First = 0xA0, SndID_Ring = 0xB5, SndID_RingLeft = 0xCE, SndID_Gloop = 0xDA,
    SndID_SpindashRev = 0xE0, SndID__End = 0xF1,
    CmdID_StopSFX = 0xF8, CmdID_FadeOut, CmdID_SegaSound, CmdID_SpeedUp, CmdID_SlowDown, CmdID_Stop,
    MusID_Pause = 0xFE
};
#define NOTHING_QUEUED 0x80

/* ---- The driver's RAM -------------------------------------------------------------- */

typedef struct track {                                  /* zTrack */
    uint8_t playback;                                   /* PlaybackControl: below */
    uint8_t channel;                                    /* VoiceControl: FM 0-2, 4-6; PSG 80, A0, C0, E0 */
    uint8_t divider;                                    /* TempoDivider: durations times this */
    uint8_t data_lo, data_hi;                           /* DataPointer */
    uint8_t transpose;
    uint8_t volume;                                     /* higher is quieter */
    uint8_t pan;                                        /* AMSFMSPan */
    uint8_t voice;                                      /* VoiceIndex; PSG: the envelope */
    uint8_t flutter;                                    /* VolFlutter: the envelope's place */
    uint8_t stack;                                      /* StackPointer: from the track's start, down */
    uint8_t timeout;                                    /* DurationTimeout */
    uint8_t duration;                                   /* SavedDuration */
    uint8_t freq_lo, freq_hi;                           /* the DAC's: freq_lo is the drum (SavedDAC) */
    uint8_t fill_timeout, fill;                         /* NoteFill */
    uint8_t mod_ptr_lo, mod_ptr_hi;                     /* Modulation */
    uint8_t mod_wait, mod_speed, mod_delta, mod_steps;
    uint8_t mod_lo, mod_hi;
    uint8_t detune;
    uint8_t tl_mask;                                    /* VolTLMask: the operators the volume goes to */
    uint8_t noise;                                      /* PSGNoise */
    uint8_t voices_lo, voices_hi;                       /* VoicePtr: a sound effect's own voices */
    uint8_t tl_lo, tl_hi;                               /* TLPtr: the voice's total levels */
    uint8_t loops[10];                                  /* LoopCounters; the gosub stack at its end */
} track;

enum { RESTING = 0x02, OVERRIDDEN = 0x04, MODULATED = 0x08, NO_ATTACK = 0x10, PLAYING = 0x80 };   /* playback */
enum { PART_II = 0x04, IS_PSG = 0x80 };                 /* channel */

typedef struct vars {                                   /* zVar */
    uint8_t sfx_priority;
    uint8_t tempo_timeout, tempo;
    uint8_t stop_music;                                 /* 7F pause, 80 go on (the 68000's) */
    uint8_t fade_out_counter, fade_out_delay;
    uint8_t communication;
    uint8_t dac_updating;
    uint8_t queue_to_play;                              /* 80: nothing */
    uint8_t queue[3];
    uint8_t voices_lo, voices_hi;                       /* VoiceTblPtr */
    uint8_t fade_in, fade_in_delay, fade_in_counter;
    uint8_t one_up_playing;
    uint8_t song_tempo, turbo_tempo;                    /* TempoMod, TempoTurbo */
    uint8_t speed_up;
    uint8_t dac_enabled;
    uint8_t music_bank;
    uint8_t pal_update;                                 /* IsPalFlag: the song may play faster on PAL */
} vars;

typedef struct music {                                  /* what a 1-up saves */
    vars  v;
    track song[10];                                     /* the DAC, FM 1-6, PSG 1-3 */
} music;

struct driver_ram {                                     /* zAbsVar, 1B80 */
    music now;
    track sfx[6];                                       /* FM 3-5, PSG 1-3 */
    music saved;
};

struct globals {                                        /* zPALUpdTick, 12FE */
    uint8_t pal_tick;
    uint8_t cur_dac;                                    /* 81 and up: a drum to start */
    uint8_t cur_song;
    uint8_t doing_sfx;
    uint8_t ring_speaker, gloop;
    uint8_t spindash_counter, spindash_extra, spindash_active;
    uint8_t paused;
};

_Static_assert(sizeof(track) == 0x2A && sizeof(vars) == 0x18 && sizeof(music) == 0x1BC, "zTrack, zVar");
_Static_assert(sizeof(struct driver_ram) == 0x1FF4 - 0x1B80 && sizeof(struct globals) == 10, "the driver's RAM");

#define RAM  (nmd_z80_ram())
#define DR   ((struct driver_ram *)(void *)(RAM + 0x1B80))
#define G    ((struct globals *)(void *)(RAM + 0x12FE))
#define V    (&DR->now.v)
#define SONG (DR->now.song)
#define SFX  (DR->sfx)
enum { TRACKS = 10, FM_TRACKS = 6, PSG_TRACKS = 3, SFX_FM = 3, SFX_PSG = 3 };

/* zMusicTrackOffs, zSFXTrackOffs: the word at an address of theirs, given by its low byte. */
static track *track_at(uint8_t low)
{
    const uint8_t *entry = RAM + ((zMusicTrackOffs & 0xFF00) | low);
    return (track *)(void *)(RAM + (entry[0] | entry[1] << 8));
}

/* What an update of a track, or a flag in its data, leads to. */
typedef enum { GOES_ON, TRACK_DONE, UPDATE_DONE } outcome;

/* The song's or sound's data: in RAM, or in the ROM's window (3 cycles more). */
static uint8_t rd(uint16_t a)
{
    if (a < 0x4000) return RAM[a & 0x1FFF];
    T(3);
    return z80_rd(a);
}

static uint16_t word(uint8_t lo, uint8_t hi) { return (uint16_t)(lo | hi << 8); }

/* ---- The chips --------------------------------------------------------------------- */

static void busy_wait(void)                             /* zFMBusyWait, by rst */
{
    T(11);
    for (;;) {
        uint8_t status = z80_rd(zYM2612_A0);
        T(13 + 4);
        if (!(status & 0x80)) break;
        T(12);
    }
    T(7 + 10);
}

static void ym(uint16_t port, uint8_t reg, uint8_t v)
{
    T(11);
    busy_wait();
    T(10);
    z80_wr(port, reg);
    T(13 + 11);
    busy_wait();
    T(4);
    z80_wr((uint16_t)(port + 1), v);
    T(13 + 10 + 10);
}

static void fm1(uint8_t reg, uint8_t v) { T(11); ym(zYM2612_A0, reg, v); }   /* zWriteFMI, by rst */
static void fm2(uint8_t reg, uint8_t v) { T(11); ym(zYM2612_A1, reg, v); }   /* zWriteFMII */

static void fm(const track *t, uint8_t reg, uint8_t v)  /* zWriteFMIorII */
{
    T(11 + 20);
    if (t->channel & PART_II) { T(7 + 12); ym(zYM2612_A1, reg, v); }
    else                      { T(12); ym(zYM2612_A0, reg, v); }
}

static void psg(uint8_t v) { z80_wr(zPSG, v); T(13); }

static void bankswitch(uint32_t rom)                    /* the macro: a bit at a time */
{
    T(4 + 7 + 10);
    for (int bit = 15; bit < 24; bit++) { z80_wr(zBankRegister, (uint8_t)(rom >> bit & 1)); T(7); }
}

static void bank_switch_to_music(void)
{
    T(13 + 4);
    if (V->music_bank) { T(12); bankswitch(MusicPoint2); }
    else               { T(7); bankswitch(MusicPoint1); }
    T(10);
}

/* ldir: n bytes, a byte at a time (a song's unpacking crosses frames). */
static void copy(uint8_t *to, const uint8_t *from, unsigned n)
{
    for (; n; n--) { *to++ = *from++; T(n > 1 ? 21 : 16); }
}

/* ld (hl),0 and, `gap` cycles later, an ldir onto the next byte. */
static void clear(void *at, unsigned n, unsigned gap)
{
    uint8_t *b = at;
    *b = 0;
    T(10 + gap);
    copy(b + 1, b, n - 1);
}

/* ret cc, jr cc: the condition, its time passed */
static bool ret_if(bool c) { T(c ? 11 : 5); return c; }
static bool jr_if(bool c) { T(c ? 12 : 7); return c; }
static void djnz(unsigned left) { T(left ? 13 : 8); }

/* ---- Notes off and on --------------------------------------------------------------- */

static void fm_note_on(const track *t)
{
    T(19 + 7);
    if (ret_if(t->playback & (RESTING | OVERRIDDEN))) return;
    T(19 + 7 + 4 + 7);
    fm1(0x28, t->channel | 0xF0);
    T(10);
}

static void fm_note_off(const track *t)
{
    T(19 + 7);
    if (ret_if(t->playback & (NO_ATTACK | OVERRIDDEN))) return;
    T(7 + 19);
    fm1(0x28, t->channel);
    T(10);
}

static void psg_note_off(const track *t)
{
    T(20);
    if (ret_if(t->playback & OVERRIDDEN)) return;
    T(19 + 7);
    psg(t->channel | 0x1F);
    T(10);
}

static void psg_silence_all(void)
{
    static const uint8_t off[4] = { 0x9F, 0xBF, 0xDF, 0xFF };
    T(10);
    for (int i = 0; i < 4; i++) { z80_wr(zPSG, off[i]); T(10); }
    T(10);
}

static void fm_silence_all(void)
{
    T(7 + 7);
    for (unsigned b = 3; b; b--) {                      /* key off */
        T(4 + 4);
        fm1(0x28, (uint8_t)(b - 1));
        T(8);
        fm1(0x28, (uint8_t)((b - 1) | PART_II));
        djnz(b - 1);
    }
    T(7 + 7 + 7);
    for (unsigned b = 0x60; b; b--) {                   /* 30-8F: FF */
        uint8_t reg = (uint8_t)(0x90 - b);
        fm1(reg, 0xFF);
        fm2(reg, 0xFF);
        T(4);
        djnz(b - 1);
    }
    T(10);
}

/* ---- Voices ------------------------------------------------------------------------- */

/* The four total levels at hl, the volume added to the operators of the mask. */
static void set_fm_tls(const track *t, uint8_t reg, uint8_t mask, uint8_t volume, uint16_t hl)
{
    T(7);
    for (unsigned b = 4; b; b--) {
        T(7 + 6 + 8);
        uint8_t v = rd(hl++);
        bool carrier = mask & 1;
        mask >>= 1;
        if (!jr_if(!carrier)) { T(11 + 4 + 4 + 4 + 10); v = (uint8_t)(v + volume); }
        fm(t, reg, v);
        T(7);
        reg += 4;
        djnz(b - 1);
    }
    T(10);
}

static void set_chan_vol(const track *t)
{
    T(20);
    if (ret_if(t->channel & IS_PSG)) return;
    T(20);
    if (ret_if(t->playback & OVERRIDDEN)) return;
    T(19 + 19 + 7 + 7 + 19 + 8);
    if (ret_if(t->volume & 0x80)) return;
    T(11 + 19 + 19 + 17);
    set_fm_tls(t, (uint8_t)(0x40 + (t->channel & 3)), t->tl_mask, t->volume, word(t->tl_lo, t->tl_hi));
    T(10 + 10);
}

/* Voice n of the table at hl, 25 bytes each. */
static void set_voice(track *t, uint16_t hl, uint8_t n)
{
    T(11 + 4 + 7 + 4 + 4 + 4 + 11 + 11 + 4 + 4 + 11 + 11 + 11 + 10 + 11);
    hl = (uint16_t)(hl + (uint8_t)(n * 2) * 12 + n);
    T(7 + 6 + 13 + 4 + 19 + 7 + 7);
    uint8_t algorithm = rd(hl++), channel = t->channel & 3;
    fm(t, (uint8_t)(0xB0 + channel), algorithm);        /* feedback, algorithm */
    T(7 + 7);
    uint8_t reg = (uint8_t)(0x30 + channel);
    for (unsigned b = 4; b; b--, reg += 4) {            /* detune, multiple */
        T(7 + 6);
        fm(t, reg, rd(hl++));
        T(7);
        djnz(b - 1);
    }
    T(11 + 7 + 7);
    reg = (uint8_t)(0x50 + channel);
    for (unsigned b = 16; b; b--, reg += 4) {           /* the envelope: 50-8F */
        T(7 + 6);
        fm(t, reg, rd(hl++));
        T(7);
        djnz(b - 1);
    }
    T(7 + 19);
    fm(t, (uint8_t)(0xB4 + channel), t->pan);
    T(19 + 19);
    t->tl_lo = (uint8_t)hl;
    t->tl_hi = (uint8_t)(hl >> 8);
    T(7 + 7 + 7 + 4 + 7 + 7 + 19 + 4 + 19 + 10);
    t->tl_mask = RAM[zVolTLMaskTbl + (algorithm & 7)];
    set_fm_tls(t, (uint8_t)(0x40 + channel), t->tl_mask, t->volume, hl);
}

static void set_voice_music(track *t, uint8_t n) { T(16); set_voice(t, word(V->voices_lo, V->voices_hi), n); }

static void set_voice_cont(track *t, uint8_t n)         /* the song's table, or the sound's own */
{
    T(13 + 4 + 4);
    if (jr_if(!G->doing_sfx)) { set_voice_music(t, n); return; }
    T(19 + 19 + 12);
    set_voice(t, word(t->voices_lo, t->voices_hi), n);
}

/* ---- Modulation, note fill, durations ------------------------------------------------ */

static uint16_t set_modulation(track *t, uint16_t hl)   /* returns past its four bytes */
{
    T(8 + 7 + 4 + 8 + 4 + 4);
    t->mod_wait = rd(hl++);
    t->mod_speed = rd(hl++);
    t->mod_delta = rd(hl++);
    T(3 * 16 + 7 + 6 + 8 + 19 + 20);
    t->mod_steps = rd(hl++) >> 1;
    if (ret_if(t->playback & NO_ATTACK)) return hl;
    T(4 + 19 + 19 + 10);
    t->mod_lo = t->mod_hi = 0;
    return hl;
}

/* False: the track's update ends here (the original drops its return address). */
static bool do_modulation(track *t, uint16_t *freq)
{
    T(10 + 20);
    if (ret_if(t->playback & RESTING)) return false;
    T(20);
    if (ret_if(!(t->playback & MODULATED))) return false;
    T(19 + 4);
    if (!jr_if(!t->mod_wait)) { t->mod_wait--; T(23 + 10); return false; }
    T(23);
    if (ret_if(--t->mod_speed)) return false;
    uint16_t hl = word(t->mod_ptr_lo, t->mod_ptr_hi);
    T(19 + 19 + 6 + 7 + 19 + 19 + 4);
    t->mod_speed = rd((uint16_t)(hl + 1));
    if (!jr_if(t->mod_steps)) {                         /* the other way */
        T(6 + 6 + 7 + 19 + 19 + 8 + 19 + 10);
        t->mod_steps = rd((uint16_t)(hl + 3));
        t->mod_delta = (uint8_t)-t->mod_delta;
        return false;
    }
    t->mod_steps--;
    T(23 + 19 + 19 + 7 + 19 + 8 + 10);
    if (t->mod_delta & 0x80) T(7);
    uint16_t mod = (uint16_t)(word(t->mod_lo, t->mod_hi) + (int8_t)t->mod_delta);
    t->mod_lo = (uint8_t)mod;
    t->mod_hi = (uint8_t)(mod >> 8);
    T(11 + 19 + 19 + 19 + 19 + 11 + 4 + 4);
    *freq = (uint16_t)(mod + word(t->freq_lo, t->freq_hi));
    return true;
}

/* False: the note is cut here, and the track's update ends. */
static bool note_fill_update(track *t)
{
    T(19 + 4);
    if (ret_if(!t->fill_timeout)) return true;
    T(23);
    if (ret_if(--t->fill_timeout)) return true;
    T(23 + 10 + 20 + 10);
    t->playback |= RESTING;
    if (t->channel & IS_PSG) psg_note_off(t);
    else { T(10); fm_note_off(t); }
    return false;
}

static void set_duration(track *t, uint8_t ticks)
{
    T(4 + 19);
    uint8_t b = t->divider, a = ticks;
    while (--b) { T(13 + 4 + 10); a = (uint8_t)(a + ticks); }
    T(8 + 19 + 19 + 10);
    t->duration = t->timeout = a;
}

static void store_data_pointer(track *t, uint16_t hl)
{
    T(19 + 19);
    t->data_lo = (uint8_t)hl;
    t->data_hi = (uint8_t)(hl >> 8);
}

static void finish_track_update(track *t, uint16_t hl)
{
    store_data_pointer(t, hl);
    T(19 + 19 + 20);
    t->timeout = t->duration;
    if (ret_if(t->playback & NO_ATTACK)) return;
    T(19 + 19 + 19 + 20);
    t->fill_timeout = t->fill;
    t->flutter = 0;
    if (ret_if(!(t->playback & MODULATED))) return;
    T(19 + 19 + 10);
    set_modulation(t, word(t->mod_ptr_lo, t->mod_ptr_hi));
}

/* ---- The PSG's volume ----------------------------------------------------------------- */

static void psg_update_vol(const track *t, uint8_t volume)
{
    T(19 + 7);
    if (ret_if(t->playback & (RESTING | OVERRIDDEN))) return;
    T(20);
    if (jr_if(t->playback & NO_ATTACK)) {               /* zPSGCheckNoteFill */
        T(19 + 4);
        if (!jr_if(!t->fill)) {
            T(19 + 4);
            if (!jr_if(t->fill_timeout)) { T(10); return; }
        }
    }
    T(4 + 7);                                           /* zPSGSendVol */
    if (!jr_if(volume < 0x10)) { T(7); volume = 0x0F; }
    T(19 + 7);
    psg(volume | t->channel | 0x10);
    T(10);
}

static void psg_do_vol_fx(track *t)
{
    uint8_t volume = t->volume;
    T(19 + 19 + 4);
    if (!jr_if(!t->voice)) {
        uint16_t entry = (uint16_t)(zPSG_EnvTbl + (uint8_t)((t->voice - 1) * 2));
        T(10 + 4 + 4 + 4 + 7 + 11 + 7 + 6 + 7 + 19 + 4 + 4 + 4 + 4 + 7 + 23 + 4 + 10);
        uint8_t v = rd((uint16_t)(word(RAM[entry], RAM[entry + 1]) + t->flutter));
        t->flutter++;
        if (v & 0x80) {
            T(7);
            if (jr_if(v == 0x80)) { t->flutter--; T(23 + 10); return; }   /* zVolEnvHold: no volume sent */
        }
        T(4 + 4);
        volume = (uint8_t)(volume + v);
    }
    psg_update_vol(t, volume);
}

static void psg_update_vol_fx(track *t)
{
    T(19 + 4);
    if (ret_if(!t->voice)) return;
    psg_do_vol_fx(t);
}

/* ---- Stopping, fading, tempo ----------------------------------------------------------- */

/* A sound effect's track gives its channel back to the song's: rest, and its own sound again. */
static uint8_t fm_entry(uint8_t channel) { return (uint8_t)(zMusicTrackOffs + (uint8_t)((channel - 2) * 2)); }
static uint8_t psg_entry(uint8_t channel) { return (uint8_t)(zMusicTrackOffs + (channel >> 4 & 0x0F)); }

static void give_back_psg(uint8_t channel)
{
    track *m = track_at(psg_entry(channel));
    T(4 * 4 + 7 + 7 + 13 + 20 + 23 + 23 + 19 + 7);
    m->playback = (uint8_t)((m->playback & ~OVERRIDDEN) | RESTING);
    if (!jr_if(m->channel != 0xE0)) { T(19); psg(m->noise); }
}

static void stop_sound_effects(void)
{
    T(4 + 13 + 14 + 7);
    V->sfx_priority = 0;
    for (unsigned b = SFX_FM + SFX_PSG; b; b--) {
        track *t = &SFX[SFX_FM + SFX_PSG - b];
        T(11 + 20 + 10);
        if (t->playback & PLAYING) {
            T(23 + 23 + 19 + 4 + 10);
            t->playback &= (uint8_t)~(PLAYING | NO_ATTACK);
            T(11 + 17);
            if (t->channel & IS_PSG) {
                psg_note_off(t);
                T(10 + 15);
                give_back_psg(t->channel);
                T(14);
            } else {
                fm_note_off(t);
                T(10 + 15 + 7 + 4 + 7 + 13 + 20 + 20);
                track *m = track_at(fm_entry(t->channel));
                if (!jr_if(!(m->playback & OVERRIDDEN))) {
                    T(23 + 23 + 19 + 17);
                    m->playback = (uint8_t)((m->playback & ~OVERRIDDEN) | RESTING);
                    set_voice_music(m, m->voice);
                }
                T(14 + 10);
            }
        }
        T(10 + 15 + 10);
        djnz(b - 1);
    }
    T(10);
}

static void fade_out_music(void)
{
    T(7 + 13 + 7 + 13 + 4 + 13 + 13 + 10);
    V->fade_out_delay = 3;
    V->fade_out_counter = 0x28;
    SONG[0].playback = 0;                               /* the drums stop at once */
    V->speed_up = 0;
}


static void clear_track_playback_mem(void)
{
    T(7 + 7);
    fm1(0x2B, 0x80);                                    /* the DAC on */
    T(4 + 13 + 7 + 7);
    fm1(0x27, 0);                                       /* channel 3 as the others */
    T(10 + 10);
    clear(DR, offsetof(struct driver_ram, saved), 10);
    T(7 + 13 + 17);
    V->queue_to_play = NOTHING_QUEUED;
    fm_silence_all();
    T(10);
    psg_silence_all();
}

static void update_fadeout(void)
{
    T(13 + 4);
    if (!jr_if(!V->fade_out_delay)) { V->fade_out_delay--; T(23 + 10); return; }
    T(23 + 10);
    if (--V->fade_out_counter == 0) { clear_track_playback_mem(); return; }
    V->fade_out_delay = 3;
    T(19 + 15 + 14 + 7);
    for (unsigned b = FM_TRACKS; b; b--) {
        track *t = &SONG[1 + FM_TRACKS - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            T(23 + 10);
            if (++t->volume & 0x80) { t->playback &= (uint8_t)~PLAYING; T(23 + 12); }
            else { T(11 + 17); set_chan_vol(t); T(10); }
        }
        T(10 + 15);
        djnz(b - 1);
    }
    T(7);
    for (unsigned b = PSG_TRACKS; b; b--) {
        track *t = &SONG[1 + FM_TRACKS + PSG_TRACKS - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            T(23 + 7 + 19 + 10);
            if (++t->volume > 0x10) { t->playback &= (uint8_t)~PLAYING; T(23 + 12); }
            else { T(11 + 19 + 17); psg_update_vol(t, t->volume); T(10); }
        }
        T(10 + 15);
        djnz(b - 1);
    }
    T(14 + 10);
}

static void update_fade_in(void)
{
    T(13 + 4);
    if (!jr_if(!V->fade_in_delay)) { V->fade_in_delay--; T(23 + 10); return; }
    T(13 + 4);
    if (!jr_if(V->fade_in_counter)) {                   /* done: the drums and sound effects again */
        T(13 + 7 + 13 + 4 + 13 + 10);
        SONG[0].playback &= (uint8_t)~OVERRIDDEN;
        V->fade_in = 0;
        return;
    }
    V->fade_in_counter--;
    V->fade_in_delay = 2;
    T(23 + 19 + 15 + 14 + 7);
    for (unsigned b = FM_TRACKS; b; b--) {
        track *t = &SONG[1 + FM_TRACKS - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) { t->volume--; T(23 + 11 + 17); set_chan_vol(t); T(10); }
        T(10 + 15);
        djnz(b - 1);
    }
    T(7);
    for (unsigned b = PSG_TRACKS; b; b--) {
        track *t = &SONG[1 + FM_TRACKS + PSG_TRACKS - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            t->volume--;
            T(23 + 11 + 19 + 17);
            psg_update_vol(t, t->volume);
            T(10);
        }
        T(10 + 15);
        djnz(b - 1);
    }
    T(14 + 10);
}

static void set_tempo(uint8_t tempo, uint8_t speed_up)  /* of the song under a 1-up, if one plays */
{
    T(7 + 13 + 4 + 13);
    vars *v = V;
    if (!jr_if(!V->one_up_playing)) { T(12); v = &DR->saved.v; }
    T(13 + 4 + 13 + 10);
    v->tempo = tempo;
    v->speed_up = speed_up;
}

/* ---- Pause ---------------------------------------------------------------------------- */

static void resume_tracks(track *t, unsigned b)
{
    for (; b; b--, t++) {
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            T(20);
            if (!jr_if(t->playback & OVERRIDDEN)) {
                T(19 + 19 + 7 + 7);
                fm(t, (uint8_t)(0xB4 + (t->channel & 3)), t->pan);
                T(11 + 19 + 17);
                set_voice_cont(t, t->voice);
                T(10);
            }
        }
        T(10 + 15);
        djnz(b - 1);
    }
    T(10);
}

static void pause_music(void)
{
    T(10);
    if (!(V->stop_music & 0x80)) {
        T(13 + 4);
        if (ret_if(G->paused)) return;
        T(7 + 13 + 17);
        G->paused = 0xFF;
        fm_silence_all();
        T(10);
        psg_silence_all();
        return;
    }
    T(15 + 19 + 4 + 13 + 14 + 7 + 17);
    V->stop_music = 0;
    G->paused = 0;
    resume_tracks(SONG, 1 + FM_TRACKS);
    bankswitch(SoundIndex);
    T(7 + 13 + 14 + 7 + 17);
    G->doing_sfx = 0xFF;
    resume_tracks(SFX, SFX_FM);
    T(4 + 13 + 17);
    G->doing_sfx = 0;
    bank_switch_to_music();
    T(14 + 10);
}

/* ---- Saxman's compression (the songs) --------------------------------------------------- */

struct saxman { uint16_t from, left; };

static bool next_byte(struct saxman *s, uint8_t *b)     /* false: the end */
{
    T(17 + 10 + 6 + 16 + 4 + 4);
    if (jr_if(--s->left == 0)) { T(10 + 10); return false; }
    T(10 + 7 + 6 + 16 + 10);
    *b = rd(s->from++);
    return true;
}

static void saxman_dec(uint16_t hl)
{
    struct saxman s;
    uint16_t to = zMusicData, done = 0;                 /* done: bytes so far */
    uint8_t flags = 0, turn = 0, b, low;
    T(4 + 10 + 10 + 4 + 10 + 7 + 6 + 7 + 6 + 16 + 6 + 20);
    low = rd(hl);
    s.left = (uint16_t)(word(low, rd((uint16_t)(hl + 1))) + 1);
    s.from = (uint16_t)(hl + 2);
    for (;;) {
        T(4 + 8 + 8 + 8);
        flags >>= 1;
        turn >>= 1;
        if (!jr_if(turn & 1)) {
            if (!next_byte(&s, &flags)) return;
            T(4 + 7);
            turn = 0xFF;
        }
        T(8 + 4);
        if (!jr_if(!(flags & 1))) {                     /* a byte */
            if (!next_byte(&s, &b)) return;
            RAM[to++ & 0x1FFF] = b;
            done++;
            T(7 + 6 + 4 + 6 + 4 + 12);
            continue;
        }
        if (!next_byte(&s, &low)) return;               /* a copy: 3 to 18 */
        T(4);
        if (!next_byte(&s, &b)) return;
        unsigned n = (b & 0x0Fu) + 3;
        uint16_t at = (uint16_t)((word(low, b >> 4) + 0x12) & 0xFFF);
        T(4 + 7 + 7 + 11 + 4 + 4 * 4 + 7 + 4 + 4 + 7 + 4 + 4 + 4 + 7 + 4 + 10);
        T(4 + 11 + 4 + 7 + 11 + 4 + 4 + 10 + 4 + 15);
        if (jr_if(done >= at)) {
            T(10 + 11 + 4 + 7);
            copy(RAM + (to & 0x1FFF), RAM + ((zMusicData + at) & 0x1FFF), n);
            to = (uint16_t)(to + n);
        } else {                                        /* zeros, before the start */
            T(4 + 4);
            for (unsigned i = n; i; i--) { RAM[to++ & 0x1FFF] = 0; T(10 + 6); djnz(i - 1); }
            T(4);
        }
        done = (uint16_t)(done + n);
        T(12);
    }
}

/* ---- Starting a song -------------------------------------------------------------------- */

static void init_music_playback(void)                   /* all but the sound effects and what they queue */
{
    vars kept = *V;
    T(14 + 3 * (19 + 19 + 11) + 10 + 10);
    clear(&DR->now, sizeof DR->now, 10);
    T(3 * (10 + 19 + 19) + 7 + 13 + 17);
    V->queue[0] = kept.queue[0];                        /* queue[2] is forgotten */
    V->queue[1] = kept.queue[1];
    V->speed_up = kept.speed_up;
    V->fade_in_counter = kept.fade_in_counter;
    V->sfx_priority = kept.sfx_priority;
    V->one_up_playing = kept.one_up_playing;
    V->queue_to_play = NOTHING_QUEUED;
    fm_silence_all();
    T(10);
    psg_silence_all();
}

/* A track from the song's header: where its data start, its transposition and volume. */
static uint16_t start_track(track *t, uint8_t channel, uint8_t divider, uint16_t hl)
{
    t->playback = PLAYING | RESTING;
    t->channel = channel;
    t->divider = divider;
    t->stack = sizeof(track);
    t->timeout = 1;
    T(19 + 7 + 6 + 19 + 19 + 19 + 19 + 11 + 11 + 8 + 7 + 4 + 8 + 4 + 4 + 4 * 16);
    t->data_lo = rd(hl);
    t->data_hi = rd((uint16_t)(hl + 1));
    t->transpose = rd((uint16_t)(hl + 2));
    t->volume = rd((uint16_t)(hl + 3));
    return (uint16_t)(hl + 4);
}

static void bgm_load(void)
{
    T(17);
    init_music_playback();
    uint8_t song = (uint8_t)(G->cur_song - MusID__First);
    V->turbo_tempo = RAM[zSpedUpTempoTable + song];
    uint8_t entry = RAM[zMasterPlaylist + song];        /* bank, slower on PAL, uncompressed, index */
    V->music_bank = entry & 0x80;
    V->pal_update = entry & 0x40 ? 0 : 0xFF;
    T(13 + 7 + 4 + 7 + 10 + 11 + 7 + 13 + 10 + 11 + 7 + 4 + 7 + 13 + 4 + 4 + 4 + 4 + 4 + 4 + 13 + 4 + 4 + 4 + 11);
    T(4 + 7 + 4 + 4 + 7 + 10 + 11 + 11 + 17);
    bank_switch_to_music();
    uint16_t hl = (uint16_t)(zROMWindow + (entry & 0x1F) * 2);
    T(10 + 7 + 6 + 7 + 10 + 4);
    uint8_t low = rd(hl);
    uint16_t bgm = word(low, rd((uint16_t)(hl + 1)));
    if (!jr_if(entry & 0x20)) {
        T(4 + 4 + 33 + 4 + 17);
        saxman_dec(bgm);
        T(4 + 30 + 4 + 10);
        bgm = zMusicData;
    }
    T(11 + 14 + 19 + 19 + 20 + 19 + 13 + 4 + 13 + 4 + 4);
    V->voices_lo = rd(bgm);
    V->voices_hi = rd((uint16_t)(bgm + 1));
    uint8_t tempo = V->song_tempo = rd((uint16_t)(bgm + 5));
    if (!jr_if(!V->speed_up)) { T(13); tempo = V->turbo_tempo; }
    V->tempo = V->tempo_timeout = tempo;
    G->pal_tick = 5;
    T(13 + 13 + 7 + 13 + 15 + 10 + 10 + 11 + 19 + 4 + 10);
    hl = (uint16_t)(bgm + 6);
    uint8_t fms = rd((uint16_t)(bgm + 2));              /* the DAC's and the FM's */
    if (fms) {
        T(4 + 15 + 14 + 19 + 10);
        uint8_t divider = rd((uint16_t)(bgm + 4));
        for (unsigned b = fms, i = 0; b; b--, i++) {
            hl = start_track(&SONG[i], RAM[zFMDACInitBytes + i], divider, hl);
            SONG[i].pan = 0xC0;
            T(19 + 10 + 15 + 10 + 10);
            djnz(b - 1);
        }
        T(14 + 19 + 7);
        uint8_t dac = 0;
        rd((uint16_t)(bgm + 2));
        if (!jr_if(fms != 7)) T(4 + 4 + 12);            /* FM 6 plays: no DAC */
        else {
            T(7 + 7);
            fm1(0x28, 6);                               /* FM 6 off and silent */
            T(7 + 7 + 7);
            for (unsigned b = 4; b; b--) { fm2((uint8_t)(0x52 - b * 4), 0xFF); T(7); djnz(b - 1); }
            T(7 + 7);
            fm2(0xB6, 0xC0);
            T(7 + 4);
            dac = 0x80;
        }
        T(13 + 7);
        V->dac_enabled = dac;
        fm1(0x2B, dac);
    }
    T(19 + 4 + 10);                                     /* zInitBGMPSG */
    uint8_t psgs = rd((uint16_t)(bgm + 3));
    if (psgs) {
        T(4 + 15 + 14 + 19 + 10);
        uint8_t divider = rd((uint16_t)(bgm + 4));
        for (unsigned b = psgs, i = 0; b; b--, i++) {
            track *t = &SONG[1 + FM_TRACKS + i];
            hl = start_track(t, RAM[zPSGInitBytes + i], divider, hl);
            T(6 + 7 + 6 + 19 + 10 + 15 + 10 + 10);
            t->voice = rd((uint16_t)(hl + 1));
            hl += 2;
            djnz(b - 1);
        }
        T(14);
    }
    T(14 + 7 + 10);                                     /* zInitSFX */
    for (unsigned b = SFX_FM + SFX_PSG; b; b--) {
        track *t = &SFX[SFX_FM + SFX_PSG - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            T(19 + 4 + 10);
            if (t->channel & IS_PSG) T(4 * 4 + 7); else T(7 + 4 + 12);
            T(7 + 13 + 16 + 15);
            track_at(t->channel & IS_PSG ? psg_entry(t->channel) : fm_entry(t->channel))->playback &= (uint8_t)~OVERRIDDEN;
        }
        T(15);
        djnz(b - 1);
    }
    T(14 + 7);
    for (unsigned b = FM_TRACKS; b; b--) { T(17); fm_note_off(&SONG[1 + FM_TRACKS - b]); T(15); djnz(b - 1); }
    T(7);
    for (unsigned b = PSG_TRACKS; b; b--) {
        T(17);
        psg_note_off(&SONG[1 + FM_TRACKS + PSG_TRACKS - b]);
        T(15);
        djnz(b - 1);
    }
    T(10);
}

static void play_music(uint8_t id)
{
    T(11 + 17);
    stop_sound_effects();
    T(10 + 13 + 7);
    G->cur_song = id;
    if (!jr_if(id != MusID_ExtraLife)) {
        T(13 + 4);
        if (!jr_if(V->one_up_playing)) {                /* the song below is saved, with no sound effect */
            T(14 + 10 + 7);
            for (unsigned b = TRACKS; b; b--) { SONG[TRACKS - b].playback &= (uint8_t)~OVERRIDDEN; T(23 + 15); djnz(b - 1); }
            T(14 + 7);
            for (unsigned b = SFX_FM + SFX_PSG; b; b--) { SFX[SFX_FM + SFX_PSG - b].playback &= (uint8_t)~PLAYING; T(23 + 15); djnz(b - 1); }
            T(10 + 10 + 10);
            copy((uint8_t *)&DR->saved, (const uint8_t *)&DR->now, sizeof(music));
            T(7 + 13 + 4 + 13 + 12);
            V->one_up_playing = 0x80;
            V->sfx_priority = 0;
        }
    } else {
        T(4 + 13 + 13 + 13);
        V->one_up_playing = 0;
        V->fade_in_counter = 0;
        V->fade_out_counter = 0;
    }
    bgm_load();
}

/* ---- Starting a sound effect --------------------------------------------------------------- */

static void play_sound(uint8_t id)
{
    bankswitch(SoundIndex);
    uint16_t hl = (uint16_t)(window(SoundIndex) + (uint8_t)((id - SndID__First) * 2));
    T(10 + 4 + 7 + 4 + 4 + 7 + 11 + 7 + 6 + 7 + 4);
    uint8_t low = rd(hl);
    hl = word(low, rd((uint16_t)(hl + 1)));
    uint8_t voices_lo = rd(hl), voices_hi = rd((uint16_t)(hl + 1));
    uint8_t divider = rd((uint16_t)(hl + 2)), b = rd((uint16_t)(hl + 3));
    hl += 4;
    T(7 + 6 + 7 + 6 + 20 + 7 + 6 + 7 + 6);
    do {
        uint8_t channel = rd((uint16_t)(hl + 1)), entry;
        T(11 + 4 + 13 + 11 + 6 + 7 + 4 + 10);
        if (channel & IS_PSG) {
            T(13 + 7);
            if (!jr_if(channel != 0xC0)) {              /* PSG 3: the noise off too */
                T(11 + 7);
                psg(channel | 0x1F);
                T(7);
                psg((uint8_t)((channel | 0x1F) ^ 0x20));
                T(10);
            }
            T(4 * 4 + 7);
            entry = psg_entry(channel);
        } else {
            T(7 + 4 + 10);
            entry = fm_entry(channel);
        }
        T(7 + 13 + 16 + 15 + 7 + 13 + 20 + 8 + 8 + 11 + 4 + 4);
        track_at(entry)->playback |= OVERRIDDEN;
        track *t = track_at((uint8_t)(entry + (zSFXTrackOffs - zMusicTrackOffs)));
        clear(t, sizeof *t, 6 + 10);
        T(10 + 10 + 16 + 16 + 10 + 11 + 19 + 19 + 19 + 4 + 7 + 4 + 4 + 4 + 4 + 3 * 16 + 13 + 4);
        t->playback = rd(hl);
        t->channel = rd((uint16_t)(hl + 1));
        t->divider = divider;
        t->timeout = 1;
        t->stack = sizeof(track);
        t->data_lo = rd((uint16_t)(hl + 2));
        t->data_hi = rd((uint16_t)(hl + 3));
        t->transpose = rd((uint16_t)(hl + 4));
        if (!jr_if(!G->spindash_active)) {              /* higher each time */
            T(13 + 6 + 4 + 7 + 4 + 7 + 6);
            t->transpose = (uint8_t)(t->transpose + G->spindash_extra);
        }
        T(16 + 7 + 4);
        t->volume = rd((uint16_t)(hl + 5));
        hl += 6;
        if (!jr_if(channel & IS_PSG)) {
            T(19 + 10 + 19 + 19);
            t->pan = 0xC0;
            t->voices_lo = voices_lo;
            t->voices_hi = voices_hi;
        }
        T(10 + 4 + 10);
    } while (--b);
    T(10);
    bank_switch_to_music();
}

static void play_sound_effect(uint8_t id)               /* zPlaySound_CheckRing and on */
{
    T(4 + 19 + 19 + 10);
    if (V->one_up_playing | V->fade_in) {
        T(4 + 13 + 10);
        V->sfx_priority = 0;
        return;
    }
    T(4 + 13 + 4 + 7);
    G->spindash_active = 0;
    if (!jr_if(id != SndID_Ring)) {                     /* left and right in turns */
        T(13 + 4);
        if (!jr_if(G->ring_speaker)) { T(7); id = SndID_RingLeft; }
        G->ring_speaker = (uint8_t)~G->ring_speaker;
        T(4 + 13 + 10);
        play_sound(id);
        return;
    }
    T(4 + 7);
    if (!jr_if(id != SndID_Gloop)) {                    /* one of every two */
        G->gloop = (uint8_t)~G->gloop;
        T(13 + 4 + 13 + 4);
        if (ret_if(!G->gloop)) return;
        T(10);
        play_sound(id);
        return;
    }
    T(4 + 7);
    if (!jr_if(id != SndID_SpindashRev)) {
        uint8_t extra = G->spindash_extra;
        T(13 + 4 + 13);
        if (!jr_if(G->spindash_counter)) { T(7); extra = 0xFF; }
        extra++;
        T(4 + 7);
        if (!jr_if(extra >= 0x0C)) { T(13); G->spindash_extra = extra; }
        T(7 + 13 + 7 + 13);
        G->spindash_counter = 0x3C;
        G->spindash_active = 0xFF;
    }
    play_sound(id);
}

/* ---- The commands, the queue ------------------------------------------------------------------ */

static void sega_wait(void) { T(7 + (Snd_Sega_rate - 1) * 13 + 8); }

static void play_sega_sound(void)                       /* PCM, all in this interrupt */
{
    T(7 + 7);
    fm1(0x2B, 0x80);
    bankswitch(Snd_Sega);
    uint16_t hl = window(Snd_Sega);
    T(10 + 10 + 7);
    z80_wr(zYM2612_A0, 0x2A);
    T(13 + 7);
    for (uint16_t de = Snd_Sega_pairs;;) {
        T(7);
        z80_wr(zYM2612_D0, rd(hl++));
        T(13 + 6 + 4);
        sega_wait();
        T(4 + 13 + 4);
        if (jr_if(V->queue_to_play != NOTHING_QUEUED)) break;
        T(7);
        z80_wr(zYM2612_D0, rd(hl++));
        T(13 + 6 + 4);
        sega_wait();
        T(4 + 6 + 4 + 4 + 10);
        if (--de == 0) break;
    }
    T(17);
    bank_switch_to_music();
    T(13 + 4 + 7);
    fm1(0x2B, V->dac_enabled);
    T(10);
}

static void play_sound_by_index(uint8_t id)
{
    T(4 + 10);
    if (id == 0) { clear_track_playback_mem(); return; }
    if (ret_if(!(id & 0x80))) return;
    V->queue_to_play = NOTHING_QUEUED;
    T(19 + 7 + 10);
    if (id < MusID__End) { play_music(id); return; }
    T(7);
    if (ret_if(id < SndID__First)) return;
    T(7 + 10);
    if (id < SndID__End) { play_sound_effect(id); return; }
    T(7);
    if (ret_if(id < CmdID_StopSFX)) return;
    T(7);
    if (ret_if(id >= MusID_Pause)) return;
    T(7 + 4 + 4 + 13 + 12 + 10);
    switch (id) {
    case CmdID_StopSFX:   stop_sound_effects(); break;
    case CmdID_FadeOut:   fade_out_music(); break;
    case CmdID_SegaSound: play_sega_sound(); break;
    case CmdID_SpeedUp:   set_tempo(V->turbo_tempo, 0x80); break;
    case CmdID_SlowDown:  set_tempo(V->song_tempo, 0); break;
    default:              T(4 + 13); V->stop_music = 0; clear_track_playback_mem(); break;
    }
}

static void queue_item(uint8_t id) { T(4 + 13 + 10); V->queue_to_play = id; }

static void cycle_queue(void)                           /* the queue's first sound that may play */
{
    T(13 + 7);
    if (ret_if(V->queue_to_play != NOTHING_QUEUED)) return;
    T(10 + 13 + 4 + 7);
    uint8_t priority = V->sfx_priority;
    for (unsigned b = 3; b; b--) {
        uint8_t id = V->queue[3 - b];
        V->queue[3 - b] = 0;
        T(7 + 4 + 10 + 6 + 7);
        if (jr_if(id < MusID__First)) { djnz(b - 1); continue; }
        T(7);
        if (jr_if(id >= CmdID_StopSFX)) { queue_item(id); return; }
        T(7);
        if (jr_if(id < SndID__First)) { queue_item(id); return; }
        uint8_t its = RAM[zSFXPriority + (id - SndID__First)];
        T(7 + 4 + 7 + 4 + 4 + 7 + 4);
        if (!jr_if(its < priority)) { T(4 + 17); priority = its; queue_item(id); }
        T(4 + 4);
        if (ret_if(priority & 0x80)) return;            /* the jump's is not kept */
        T(13 + 10);
        V->sfx_priority = priority;
        return;
    }
    T(10);
}

/* ---- The coordination flags: E0 and up in a track's data ----------------------------------------- */

static outcome fade_in_to_previous(void)                /* the song a 1-up saved */
{
    T(10 + 10 + 10);
    copy((uint8_t *)&DR->now, (const uint8_t *)&DR->saved, sizeof(music));
    T(17);
    bank_switch_to_music();
    SONG[0].playback |= OVERRIDDEN;                     /* no drums until it is loud */
    uint8_t quieter = (uint8_t)(0x28 - V->fade_in_counter);
    T(13 + 7 + 13 + 13 + 4 + 7 + 4 + 4 + 7 + 14);
    for (unsigned b = FM_TRACKS; b; b--) {
        track *t = &SONG[1 + FM_TRACKS - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            t->playback |= RESTING;
            t->volume = (uint8_t)(t->volume + quieter);
            T(23 + 19 + 4 + 19 + 20);
            if (!jr_if(t->playback & OVERRIDDEN)) { T(11 + 19 + 17); set_voice_music(t, t->voice); T(10); }
        }
        T(10 + 15);
        djnz(b - 1);
    }
    T(7);
    for (unsigned b = PSG_TRACKS; b; b--) {
        track *t = &SONG[1 + FM_TRACKS + PSG_TRACKS - b];
        T(20);
        if (!jr_if(!(t->playback & PLAYING))) {
            t->playback |= RESTING;
            T(23 + 17);
            psg_note_off(t);
            T(19 + 4 + 19);
            t->volume = (uint8_t)(t->volume + quieter);
        }
        T(10 + 15);
        djnz(b - 1);
    }
    T(7 + 13 + 7 + 13 + 4 + 13 + 13 + 4 + 7);
    V->fade_in = 0x80;
    V->fade_in_counter = 0x28;
    V->one_up_playing = 0;
    fm1(0x2B, V->dac_enabled);
    T(3 * 10 + 10);
    return UPDATE_DONE;
}

static outcome stop_track(track *t)
{
    T(23 + 23 + 20);
    t->playback &= (uint8_t)~(PLAYING | NO_ATTACK);
    if (!jr_if(t->channel & IS_PSG)) {
        T(13 + 4 + 10);
        if (V->dac_updating & 0x80) { T(10 + 10); return TRACK_DONE; }
        T(17);
        fm_note_off(t);
        T(12);
    } else {
        T(17);
        psg_note_off(t);
    }
    T(13 + 4 + 10);
    if (G->doing_sfx & 0x80) {                          /* the song's track sounds again */
        V->sfx_priority = 0;
        T(4 + 13 + 19 + 4 + 10 + 15);
        if (t->channel & IS_PSG) {
            give_back_psg(t->channel);
            T(14);
        } else {
            T(7 + 4 + 7 + 13 + 20 + 20 + 10);
            track *m = track_at(fm_entry(t->channel));
            if (m->playback & OVERRIDDEN) {
                T(17);
                bank_switch_to_music();
                m->playback = (uint8_t)((m->playback & ~OVERRIDDEN) | RESTING);
                T(23 + 23 + 19 + 17);
                set_voice_music(m, m->voice);
                bankswitch(SoundIndex);
            }
            T(14);
        }
    }
    T(10 + 10 + 10);
    return TRACK_DONE;
}

static outcome coord_flag(track *t, uint8_t flag, uint16_t *data)
{
    uint16_t hl = *data;
    T(7 + 4 + 4 + 13 + 7 + 6 + 12 + 10);
    uint8_t a = rd(hl++);
    outcome o = GOES_ON;
    switch (flag) {
    case 0xE0:                                          /* cfPanningAMSFMS */
        T(20);
        if (ret_if(t->channel & IS_PSG)) break;
        T(20);
        if (ret_if(t->playback & OVERRIDDEN)) break;
        T(4 + 19 + 7 + 4 + 19 + 4 + 19 + 7 + 7);
        t->pan = (uint8_t)((t->pan & 0x37) | a);
        fm(t, (uint8_t)(0xB4 + (t->channel & 3)), t->pan);
        T(10);
        break;
    case 0xE1: t->detune = a; T(19 + 10); break;
    case 0xE2: V->communication = a; T(13 + 10); break;
    case 0xE3: {                                        /* cfJumpReturn */
        const uint8_t *top = (const uint8_t *)t + t->stack;
        hl = word(top[0], top[1]);
        t->stack += 2;
        T(19 + 7 + 15 + 10 + 11 + 7 + 6 + 7 + 4 + 4 + 4 + 19 + 10);
        break;
    }
    case 0xE4: return fade_in_to_previous();
    case 0xE5: t->divider = a; T(19 + 10); break;
    case 0xE6: t->volume = (uint8_t)(t->volume + a); T(19 + 19 + 10); set_chan_vol(t); break;
    case 0xE7: t->playback |= NO_ATTACK; hl--; T(23 + 6 + 10); break;
    case 0xE8: t->fill_timeout = t->fill = a; T(19 + 19 + 10); break;
    case 0xE9: t->transpose = (uint8_t)(t->transpose + a); T(19 + 19 + 10); break;
    case 0xEA: V->tempo = a; T(13 + 10); break;
    case 0xEB:                                          /* cfSetTempoMod: every track's divider */
        T(15 + 14 + 10 + 7);
        for (unsigned b = TRACKS; b; b--) { SONG[TRACKS - b].divider = a; T(19 + 15); djnz(b - 1); }
        T(14 + 10);
        break;
    case 0xEC: t->volume = (uint8_t)(t->volume + a); T(19 + 19 + 10); break;
    case 0xED: T(10); break;                            /* a byte is lost */
    case 0xEE: hl--; T(6 + 10); break;
    case 0xEF:                                          /* cfSetVoice */
        t->voice = a;
        T(19 + 4 + 20);
        if (ret_if(t->playback & OVERRIDDEN)) break;
        T(11 + 17);
        set_voice_cont(t, a);
        T(10 + 10);
        break;
    case 0xF0:                                          /* cfModulation: its four bytes */
        t->playback |= MODULATED;
        hl--;
        t->mod_ptr_lo = (uint8_t)hl;
        t->mod_ptr_hi = (uint8_t)(hl >> 8);
        T(23 + 6 + 19 + 19);
        hl = set_modulation(t, hl);
        break;
    case 0xF1: t->playback |= MODULATED; hl--; T(6 + 23 + 10); break;
    case 0xF2: o = stop_track(t); break;
    case 0xF3:                                          /* cfSetPSGNoise */
        t->channel = 0xE0;
        t->noise = a;
        T(19 + 19 + 20);
        if (ret_if(t->playback & OVERRIDDEN)) break;
        psg(a);
        T(10);
        break;
    case 0xF4: t->playback &= (uint8_t)~MODULATED; hl--; T(6 + 23 + 10); break;
    case 0xF5: t->voice = a; T(19 + 10); break;
    case 0xF6: T(7 + 4 + 10); hl = word(a, rd(hl)); break;
    case 0xF7: {                                        /* cfRepeatAtPos: counter, times, where */
        uint8_t times = rd(hl++);
        uint8_t *counter = (uint8_t *)t + (uint8_t)(a + offsetof(track, loops));
        T(7 + 6 + 11 + 7 + 4 + 7 + 8 + 8 + 11 + 7 + 4);
        if (!jr_if(*counter)) { *counter = times; T(7); }
        T(11 + 10);
        if (!jr_if(--*counter == 0)) {
            T(7 + 6 + 7 + 4 + 10);
            uint8_t low = rd(hl);
            hl = word(low, rd((uint16_t)(hl + 1)));
        } else { T(6 + 6 + 10); hl += 2; }
        break;
    }
    case 0xF8: {                                        /* cfJumpToGosub */
        T(4 + 19 + 7 + 19 + 7 + 6 + 4 + 8 + 4 + 8 + 4 + 4 + 7 + 6 + 7 + 4 + 4 + 10);
        uint8_t high = rd(hl++);
        t->stack -= 2;
        uint8_t *top = (uint8_t *)t + t->stack;
        top[0] = (uint8_t)hl;
        top[1] = (uint8_t)(hl >> 8);
        hl = word(a, high);
        break;
    }
    case 0xF9:                                          /* cfOpF9: FM 1's last two releases, the fastest */
        T(7 + 7);
        fm1(0x88, 0x0F);
        T(7 + 7);
        fm1(0x8C, 0x0F);
        hl--;
        T(6 + 10);
        break;
    default:
        nmd_fatal("sound driver: flag %02X in a track's data at %04X", flag, (unsigned)(*data - 1));
    }
    *data = hl;
    return o;
}

/* ---- A track's update -------------------------------------------------------------------------- */

static void set_rest(track *t) { t->playback |= RESTING; T(23 + 10); }

static void fm_set_freq(track *t, uint8_t note)
{
    uint8_t n = (uint8_t)(note - 0x80);
    T(7);
    if (jr_if(n == 0)) {
        t->playback |= RESTING;
        t->freq_lo = t->freq_hi = 0;
        T(23 + 4 + 19 + 19 + 10);
        return;
    }
    uint16_t entry = (uint16_t)((zFrequencies & 0xFF00) | (uint8_t)((uint8_t)(n + t->transpose) * 2 + (zFrequencies & 0xFF)));
    t->freq_lo = RAM[entry];
    t->freq_hi = RAM[entry + 1];
    T(19 + 4 + 7 + 13 + 20 + 19 + 19 + 10);
}

static void psg_set_freq(track *t, uint8_t note)
{
    T(7);
    if (jr_if(note < 0x81)) {
        t->playback |= RESTING;
        t->freq_lo = t->freq_hi = 0xFF;
        T(23 + 7 + 19 + 19 + 10);
        psg_note_off(t);
        return;
    }
    uint8_t n = (uint8_t)(note - 0x81 + t->transpose);
    uint16_t entry = (uint16_t)((zPSGFrequencies & 0xFF00) | (uint8_t)(n * 2 + (zPSGFrequencies & 0xFF)));
    t->freq_lo = RAM[entry];
    t->freq_hi = RAM[entry + 1];
    T(19 + 4 + 7 + 13 + 20 + 19 + 19 + 10);
}

/* The next note and its duration (zFMDoNext, zPSGDoNext). */
static outcome do_next(track *t, bool is_psg)
{
    uint16_t hl = word(t->data_lo, t->data_hi);
    T(19 + 19 + 23);
    t->playback &= (uint8_t)~RESTING;
    uint8_t a;
    for (;;) {
        T(7 + 6 + 7);
        a = rd(hl++);
        if (jr_if(a < 0xE0)) break;
        T(17);
        outcome o = coord_flag(t, a, &hl);
        if (o != GOES_ON) return o;
        T(12);
    }
    if (!is_psg) { T(11 + 17); fm_note_off(t); T(10); }
    T(4 + 10);
    if (a & 0x80) {
        T(17);
        if (is_psg) psg_set_freq(t, a); else fm_set_freq(t, a);
        T(7 + 4 + 10);
        a = rd(hl);
        if (a & 0x80) { finish_track_update(t, hl); return GOES_ON; }   /* another note: the same duration */
        T(6);
        hl++;
    }
    T(17);
    set_duration(t, a);
    T(10);
    finish_track_update(t, hl);
    return GOES_ON;
}

static uint16_t detuned(const track *t, uint16_t freq)
{
    T(7 + 19 + 8);
    if (!jr_if(!(t->detune & 0x80))) T(7);
    T(11);
    return (uint16_t)(freq + (int8_t)t->detune);
}

static void fm_update_freq(const track *t, uint16_t freq)
{
    T(20);
    if (ret_if(t->playback & OVERRIDDEN)) return;
    freq = detuned(t, freq);
    T(4 + 19 + 7 + 7);
    uint8_t reg = (uint8_t)(0xA4 + (t->channel & 3));
    fm(t, reg, (uint8_t)(freq >> 8));
    T(4 + 7);
    fm(t, (uint8_t)(reg - 4), (uint8_t)freq);
    T(10);
}

static void fm_prepare_note(track *t)
{
    T(20);
    if (ret_if(t->playback & RESTING)) return;
    uint16_t freq = word(t->freq_lo, t->freq_hi);
    T(19 + 19 + 4 + 4 + 10);
    if (!freq) { set_rest(t); return; }
    fm_update_freq(t, freq);
}

static void psg_update_freq(const track *t, uint16_t freq)
{
    T(19 + 7);
    if (ret_if(t->playback & (RESTING | OVERRIDDEN))) return;
    freq = detuned(t, freq);
    uint8_t channel = t->channel;
    T(19 + 7);
    if (!jr_if(channel != 0xE0)) { T(7); channel = 0xC0; }   /* the noise takes PSG 3's */
    T(4 + 4 + 7 + 4);
    psg((uint8_t)(freq & 0x0F) | channel);
    T(4 + 8 + 4 + 8 + 4 + 4 + 4 + 7);
    psg(freq >> 4 & 0x3F);
    T(10);
}

static void psg_do_note_on(track *t)
{
    T(20);
    if (jr_if(t->freq_hi & 0x80)) { set_rest(t); return; }
    T(19 + 19);
    psg_update_freq(t, word(t->freq_lo, t->freq_hi));
}

static outcome update_track(track *t, bool is_psg)      /* zFMUpdateTrack, zPSGUpdateTrack */
{
    T(23);
    if (!jr_if(--t->timeout)) {
        t->playback &= (uint8_t)~NO_ATTACK;
        T(23 + 17);
        outcome o = do_next(t, is_psg);
        if (o != GOES_ON) return o;
        T(17);
        if (is_psg) psg_do_note_on(t); else fm_prepare_note(t);
        T(17);
        if (is_psg) psg_do_vol_fx(t); else fm_note_on(t);
    } else {
        T(17);
        if (!note_fill_update(t)) return GOES_ON;
        if (is_psg) { T(17); psg_update_vol_fx(t); }
    }
    T(17);
    uint16_t freq;
    if (!do_modulation(t, &freq)) return GOES_ON;
    T(10);
    if (is_psg) psg_update_freq(t, freq); else fm_update_freq(t, freq);
    return GOES_ON;
}

static outcome dac_update_track(track *t)
{
    T(23);
    if (ret_if(--t->timeout)) return GOES_ON;
    uint16_t hl = word(t->data_lo, t->data_hi);
    T(19 + 19);
    uint8_t a;
    for (;;) {
        T(7 + 6 + 7);
        a = rd(hl++);
        if (jr_if(a < 0xE0)) break;
        T(17);
        outcome o = coord_flag(t, a, &hl);
        if (o != GOES_ON) return o;
        T(10);
    }
    T(4 + 10);
    bool had = false;
    if (a & 0x80) {                                     /* a drum */
        t->freq_lo = a;
        T(19 + 7 + 4 + 10);
        a = rd(hl);
        if (a & 0x80) { t->timeout = t->duration; T(19 + 19 + 12); had = true; }
        else { hl++; T(6); }
    }
    if (!had) { T(17); set_duration(t, a); }
    store_data_pointer(t, hl);
    T(20);
    if (ret_if(t->playback & OVERRIDDEN)) return GOES_ON;
    T(19 + 7);
    if (ret_if(t->freq_lo == 0x80)) return GOES_ON;
    uint16_t entry = (uint16_t)((zDACMasterPlaylist & 0xFF00) | (uint8_t)((uint8_t)(t->freq_lo - 0x81) * 2 + (zDACMasterPlaylist & 0xFF)));
    T(7 + 4 + 7 + 13 + 20 + 4 + 13 + 4 + 13 + 10);
    G->cur_dac = RAM[entry];
    RAM[zDACStoreDelay_rate] = RAM[entry + 1];
    return GOES_ON;
}

/* ---- The interrupt: a frame's update -------------------------------------------------------------- */

static void tempo_wait(void)
{
    T(14 + 19 + 19 + 19);
    unsigned sum = (unsigned)V->tempo + V->tempo_timeout;
    V->tempo_timeout = (uint8_t)sum;
    if (ret_if(sum > 0xFF)) return;
    T(10 + 10 + 7);                                     /* no tick this time: every track waits one more */
    for (unsigned b = TRACKS; b; b--) { SONG[TRACKS - b].timeout++; T(11 + 11); djnz(b - 1); }
    T(10);
}

static bool update_tracks(track *t, unsigned b, bool is_psg)   /* false: the frame's update ends */
{
    T(7);
    for (; b; b--, t++) {
        T(11 + 10 + 15 + 20);
        if (t->playback & PLAYING) {
            T(17);
            if (update_track(t, is_psg) == UPDATE_DONE) return false;
        } else T(10);
        T(10);
        djnz(b - 1);
    }
    return true;
}

static bool update_music(void)                          /* false: likewise (a 1-up ended) */
{
    T(17);
    tempo_wait();
    T(7 + 13 + 14 + 20);
    V->dac_updating = 0xFF;
    if (SONG[0].playback & PLAYING) {
        T(17);
        if (dac_update_track(&SONG[0]) == UPDATE_DONE) return false;
    } else T(10);
    T(4 + 13);
    V->dac_updating = 0;
    if (!update_tracks(&SONG[1], FM_TRACKS, false)) return false;
    if (!update_tracks(&SONG[1 + FM_TRACKS], PSG_TRACKS, true)) return false;
    T(10);
    return true;
}

static void update_everything(void)
{
    T(13 + 4);
    if (V->fade_out_counter) { T(17); update_fadeout(); } else T(10);
    T(13 + 4);
    if (V->fade_in) { T(17); update_fade_in(); } else T(10);
    T(13 + 19 + 19);
    if (V->queue[0] | V->queue[1] | V->queue[2]) { T(17); cycle_queue(); } else T(10);
    T(13 + 7);
    if (V->queue_to_play != NOTHING_QUEUED) { T(17); play_sound_by_index(V->queue_to_play); } else T(10);
    T(13 + 4);
    if (!jr_if(!G->spindash_counter)) { T(4 + 13); G->spindash_counter--; }
    T(10 + 13 + 7);
    if (!jr_if(!(V->pal_update & RAM[zPalModeByte]))) { /* PAL: six updates in five frames */
        T(10 + 11);
        if (!jr_if(--G->pal_tick)) {
            G->pal_tick = 5;
            T(10 + 17);
            if (!update_music()) return;
        }
    }
    T(17);
    if (!update_music()) return;
    bankswitch(SoundIndex);
    T(7 + 13);
    G->doing_sfx = 0x80;
    if (!update_tracks(&SFX[0], SFX_FM, false)) return;
    update_tracks(&SFX[SFX_FM], SFX_PSG, true);
}

/* ---- The drums: DPCM, 4 bits a sample, outside the interrupt ------------------------------------------ */

static struct {
    uint16_t from, left;                                /* hl, de: bytes, two samples each */
    uint8_t  rate, wait;                                /* c, b: turns of a loop */
    uint8_t  level;                                     /* the other a */
    bool     started;                                   /* by the interrupt: drop the one before */
} dac;

static void vint(void)                                  /* zVInt: 0038 */
{
    T(13 + 11 + 4 + 17);
    bank_switch_to_music();
    T(4 + 13 + 14 + 13 + 4);
    G->doing_sfx = 0;
    if (!jr_if(!V->stop_music)) { T(17); pause_music(); T(10); }
    else update_everything();

    bankswitch(SndDAC_Start);                           /* zUpdateDAC */
    T(13 + 4 + 10);
    if (!(G->cur_dac & 0x80)) {
        dac.wait = 1;                                   /* its wait ends here */
        T(4 + 7 + 10 + 4 + 10);
        return;
    }
    dac.level = 0x80;
    G->cur_dac = (uint8_t)(G->cur_dac - 0x81);
    uint16_t entry = (uint16_t)((zDACPtrTbl & 0xFF00) | (uint8_t)((uint8_t)(G->cur_dac * 4) + (zDACPtrTbl & 0xFF)));
    dac.from = word(RAM[entry], RAM[entry + 1]);
    dac.left = word(RAM[entry + 2], RAM[entry + 3]);
    dac.wait = 1;
    dac.rate = RAM[zDACStoreDelay_rate];
    dac.started = true;
    T(7 + 4 + 13 + 7 + 13 + 4 + 4 + 7 + 13 + 7 + 13 + 10 + 10 + 19 + 16 + 20 + 10 + 4 + 10);
}

/* Far from a frame's end (at least 59736 cycles) several turns of a loop pass at once; near it,
 * one by one, for the interrupt to come at the right one. */
#define FAR_FROM_THE_END 50000u

static bool turns(void)                                 /* djnz $; false: another drum was started */
{
    while (--dac.wait) {
        T(13);
        if (dac.started) return false;
        if (dac.wait > 1 && z80_cycles() < FAR_FROM_THE_END) { T((dac.wait - 1u) * 13u); dac.wait = 1; }
    }
    T(8);
    return !dac.started;
}

static bool wait_for_data(void)                         /* zWaitLoop; false: likewise */
{
    for (;;) {
        T(4);
        if (dac.started) return false;
        T(4);
        if (dac.started) return false;
        if (dac.left) { T(7); return !dac.started; }
        T(12);
        if (dac.started) return false;
        unsigned now = z80_cycles();
        if (now < FAR_FROM_THE_END) T((FAR_FROM_THE_END - now) / 20 * 20);
    }
}

static void sample(uint8_t nibble)
{
    dac.level = (uint8_t)(dac.level + RAM[zDACDecodeTbl + nibble]);
    z80_wr(zYM2612_D0, dac.level);
}

static void play_drums(void)
{
    dac.left = 0;
    dac.started = false;
    for (;;) {
        if (!dac.started && !wait_for_data()) continue;
        dac.started = false;
        if (!turns()) continue;                         /* zWriteToDAC */
        Z80.iff1 = Z80.iff2 = false;                    /* di */
        T(4 + 7);
        z80_wr(zYM2612_A0, 0x2A);
        T(13 + 7);
        uint8_t byte = rd(dac.from);
        T(4 * 4 + 7 + 13 + 4 + 19);
        sample(byte >> 4);
        dac.wait = dac.rate;
        T(13 + 4 + 4 + 4);
        Z80.iff1 = Z80.iff2 = true;                     /* ei: from the next instruction's end */
        if (!turns()) continue;
        Z80.iff1 = Z80.iff2 = false;
        T(4 + 11 + 10 + 7);
        z80_wr(zYM2612_A0, 0x2A);
        dac.wait = dac.rate;
        T(13 + 4 + 7);
        byte = rd(dac.from++);
        dac.left--;
        T(6 + 6 + 7 + 13 + 4 + 19);
        sample(byte & 0x0F);
        T(13 + 4 + 4);
        Z80.iff1 = Z80.iff2 = true;
        T(10);
    }
}

/* ---- Entries ----------------------------------------------------------------------------------------- */

void smps_interrupt(void) { vint(); }

/* From the reset; from a restored state, on with the song it has. */
void smps_run(void)
{
    Z80.im = 1;
    if (!z80_restored()) {
        T(4 + 10 + 10 + 8 + 17);
        clear_track_playback_mem();
        T(4 + 14 + 10);
    }
    Z80.iff1 = Z80.iff2 = true;
    play_drums();
}
