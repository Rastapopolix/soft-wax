/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the instrument (dsp/, the knobs and pages, the keys, the record and its screens, the presets, MIDI, crow and the
 * audio block), out of app/app.c so another host can build it too: Andamento (github.com/Rastapopolix/andamento-fw,
 * platform/family/softwax.c). app.c includes it once, after Tessera's platform files, so the FM-1's unit is the same.
 *
 * What it takes from the platform, by the platform's names: libc.c (str_len, str_cpy, fmt_int, fmt_fix, RING_PUBLISH),
 * fm1_time.h, fm1_irq.h (irq_save, irq_restore), fm1_input.h (fm1_in, the edges, the encoders, the key lights, the
 * keymap), gfx.c and lcd.c (cv_begin, cv_px, cv_blit, cv_work, lcd_fill, RGB, the theme), usb.c and midi_uart.c (the
 * MIDI queues, midi_out_event, the host's devices), the SysEx hooks above it in app.c, the second core (audio_worker_*),
 * and, from app.c after it, pr_erase and pr_prog (the presets' flash) and the arena (_resource_start, _resource_end).
 * Its sections: SW_HOT, SW_LOW, SW_POOL, REC_POOL, REC_LOW (app.c: the FM-1's). A host may set its own rate (WX_SR; dsp.h's
 * SR and DR too), MIDI clock ticks a frame (MF_TICKS_FRAME), arena, voices (SW_VOICES) and the strips (WB_STRIPS). */
#ifndef SW_VOICES
#define SW_VOICES 10                    /* a 6-note chord and the last one's release (the PC has 16) */
#endif
#ifndef WX_SR
#define WX_SR 44100u                    /* the rate, frames a second (a host can set its own: Andamento's 48 kHz) */
#define WX_SRF 44100.0f
#define WX_BPM_F16 169344000u           /* WX_SR * 60 * 256 / 4: a 16th's frames (Q8) at 1 BPM; at N BPM, this / N */
#define WX_MS50 2205                    /* 50 ms in frames */
#endif
#ifndef WB_STRIPS
#define WB_STRIPS 0                     /* the record pages as the bar laid flat, for two 128 x 64 screens (bside.c): Andamento's; off on the FM-1 */
#endif

/* ---- the engine: dsp/ as on the PC ---- */
#include "../dsp/chord.c"
#include "../dsp/delay.c"
#include "../dsp/space.c"
#include "../dsp/drums.c"
#include "../dsp/bass.c"
#include "../dsp/pad.c"
#include "../dsp/engine.c"
#define REC_AUDIO SW_INLINE                             /* rec_cut, rec_stab: inside the audio's RAM code */
#include "record.c"
#include "boot.c"

#ifndef _resource_end                                   /* (a host can give its own: Andamento) */
extern uint8_t _resource_start[], _resource_end[];     /* the audio working arena (app.ld): the delay's pool */
#endif
static Engine E;
static Record REC SW_LOW;                               /* the main screen (record.c) */
static volatile uint32_t sw_cpu_q8, sw_cpu_peak_q8;     /* the audio's load: 256 = all of a block's time */

/* ---- the knob pages: eight pages of four knobs. SELECT turns the pages; ALGORITHM is CHORD and PRESETS ENGINE on
 * every page. VOICE's four are the engine's own (each engine keeps its own) ---- */

#define BPM 110u                                        /* the tempo at power-on; a MIDI clock sets it (sw_f16) */
#define FRAMES_16TH_Q8 ((uint32_t)(WX_SR * 60u * 256u / (BPM * 4u)))   /* 6013.6 frames, Q8 */
static volatile uint32_t sw_f16 = FRAMES_16TH_Q8;       /* a 16th now: frames, Q8 (the audio's; the follower sets it) */
static float sw_step_s = 60.0f / (float)BPM / 4.0f;     /* a 16th as the delay lines take it, seconds (main loop) */

/* ROUTE: the delay's four routings and PING-PONG, one stereo pair (A left, B right, each echo crossing over; C and
 * D silent). TIME's synced divisions, in 16ths (T: triplet, D: dotted) */
#define RT_PINGPONG DM_MODES
#define RT_ADRIFT (DM_MODES + 1)                        /* (numbers kept: presets hold ROUTE by number) */
#define ROUTES (DM_MODES + 2)
#define DIVS 16
/* MOVE's RATE: 0..48 free (0.05 Hz .. 12.8 Hz), then synced, locked to the bar: 1/16 .. 8 BARS */
#define SW_LFO_FREE 48u
#define SW_LFO_SYNCS 10u
static const float LFO16[SW_LFO_SYNCS] = {1, 4.0f / 3.0f, 2, 8.0f / 3.0f, 4, 8, 16, 32, 64, 128};
static const char *const LFO_SYNC_NAME[SW_LFO_SYNCS] = {"1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2", "1 BAR", "2 BARS",
                                                     "4 BARS", "8 BARS"};
static volatile float sw_lfo_len, sw_lfo2_len, sw_lfo3_len;   /* the synced LFOs' cycles in 16ths; 0: free */
static const float DIV16[DIVS] = {0.5f, 2.0f / 3.0f, 1, 4.0f / 3.0f, 1.5f, 2, 8.0f / 3.0f, 3, 4, 5, 16.0f / 3.0f, 6, 7, 8,
                                  12, 16};
static const char *const DIV_NAME[DIVS] = {"1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4",
                                           "5/16", "1/2T", "1/4D", "7/16", "1/2", "1/2D", "1 BAR"};

/* GROOVE's PATTERN: the 16ths PLAY stabs on (bit n: the bar's 16th n) and the one it leans on. Your own first, to
 * play your own rhythms in: HAND (no stabs of its own, your keys play them; the power-on one) and LOOP (the loop REC
 * records and STEPS writes); then three to start from: SKANK the offbeat eighths, SPARSE the and of 4, ONE the bar's
 * one (GATE x 4). Kept in a preset under its own ID (presets.c: 117); a preset from before (ID 66, eleven patterns)
 * comes in through PAT_OLD, each retired pattern as the nearest kept one */
#define PATTERNS 5
#define PAT_HAND 0u
#define PAT_LOOP 1u
#define PAT_SKANK 2u
#define PAT_SPARSE 3u
#define PAT_ONE 4u
static const uint16_t PAT_MASK[PATTERNS] = {0, 0, 0x4444, 0x4000, 0x0001};
static const uint8_t PAT_ACCENT[PATTERNS] = {16, 10, 10, 14, 0};   /* the 16th accented (16: none) */
static const char *const PAT_NAME[PATTERNS] = {"HAND", "LOOP", "SKANK", "SPARSE", "ONE"};
/* the eleven before: SKANK, 1 DROP, DOUBLE, BUBBLE (the offbeat's kin: SKANK), HALF, SPARSE (one late hit: SPARSE),
 * LOOP, HAND, DOTTED, PUSH (off the beat: SKANK), ONE */
static const uint8_t PAT_OLD[11] = {PAT_SKANK, PAT_SKANK, PAT_SKANK, PAT_SKANK, PAT_SPARSE, PAT_SPARSE, PAT_LOOP, PAT_HAND,
                                    PAT_SKANK, PAT_SKANK, PAT_ONE};
/* PAD's PITCH: musical intervals along SCALE (Theo 2026-12-20): each pad note moved that many steps of the scale, so
 * the pad stays in key (in C minor, a Cm7 a third up is Ebmaj7). SEMI DN / UP (Theo 2026-12-22, the early atmospheric
 * DnB pad move): the whole pad a semitone off, its notes not struck again, gliding over PAD 3's GLIDE. Kept by number
 * (preset ID 145); 137's seven (no semitones), 133's five and 129's semitones before them load as the nearest */
#define PD_INTS 9u
#define PD_INT0 4u                                      /* (none: power-on) */
static const int8_t PD_DEG[PD_INTS] = {-4, -3, -2, 0, 0, 0, 2, 3, 4};    /* steps along the scale */
static const int8_t PD_SEMI[PD_INTS] = {0, 0, 0, -1, 0, 1, 0, 0, 0};     /* and the semitones the whole pad glides */
static const char *const PD_INT_NAME[PD_INTS] = {"5TH DN", "4TH DN", "3RD DN", "SEMI DN", "0", "SEMI UP", "3RD UP", "4TH UP", "5TH UP"};
#define PD_OLD_N 5u
static const int8_t PD_OLD_ST[PD_OLD_N] = {-7, -5, 0, 5, 7};    /* ID 133's five, in semitones */
static const uint8_t PD_OLD_TO[PD_OLD_N] = {0, 1, 4, 7, 8};     /* and where each is now */
static const uint8_t PD_137_TO[7] = {0, 1, 2, 4, 6, 7, 8};      /* ID 137's seven, where each is now */
/* PAD 3's GLIDE (OCTAVE and PITCH's semitones; 0: ~50 ms, as before) and SPREAD (8: the width as before) */
#define PD_GLIDE0 10u
#define PD_SPREAD0 8u
static float pd_glide_s(uint32_t k) { return k ? 0.1f * fm_exp2f(0.3f * (float)(k > 20u ? 20u : k)) : 0.0f; }   /* 0.12 .. 6.4 s */
/* PAD 2's MOVE RATE: bars a sweep, kept by number; SWELL's power-on (1.2 s, as the pad always swelled) */
#define PD_RATES 4u
static const uint8_t PD_RATE_BARS[PD_RATES] = {1, 2, 4, 8};
#define PD_SWELL0 12u
static uint32_t pd_pitch_was = 0xFFFFFFFFu;            /* (PITCH as last applied: turned, the pad's notes moved) */
static float pd_swell_s(uint32_t k) { return 0.1f * fm_exp2f(0.3f * (float)(k > 20u ? 20u : k)); }   /* 0.1 .. 6.4 s */
/* BASS 3's FOLLOW, kept by number (a preset's): ROOT each stab's, PEDAL a held note, BAR the bar's first stab's */
enum { BS_ROOT, BS_PEDAL, BS_BAR, BS_FOLLOWS };
/* BASS 3's MODE, kept by number: GEN the line made from WANDER, DENSITY and PHRASE; STEPS your own (BASS STEPS) */
enum { BM_GEN, BM_STEPS };
/* BASS 4's GEN, kept by number: how MODE GEN makes the line: WANDER the walk it always was, EUCLID evenly spaced, DRIFT a step at a time */
enum { BG_WANDER, BG_EUCLID, BG_DRIFT, BG_N };
/* PAD 4's RATE, kept by number: 16ths between openings (3/16 starts over each bar) */
enum { PP_RATES = 6 };
static const uint8_t PP_16[PP_RATES] = {1, 2, 3, 4, 8, 16};
static const char *const PP_RATE_NAME[PP_RATES] = {"1/16", "1/8", "3/16", "1/4", "1/2", "1 BAR"};
/* PAD 5's WHEN, kept by number: where in the bar RATE 2 takes over from RATE. FIXED: only add at the end */
enum { PW_OFF, PW_LAST4, PW_LAST2, PW_FIRST2, PW_N };
/* ANSWER (answer.c), a note delay: its times (16ths) and what each repeat does */
#define AN_TIMES 9u
static const uint8_t AN_T16[AN_TIMES] = {0, 1, 2, 3, 4, 6, 8, 12, 16};     /* 16ths: OFF, 1/16, 1/8, 3/16 (dotted 1/8) .. 1 BAR */
static const char *const AN_TIME_NAME[AN_TIMES] = {"OFF", "1/16", "1/8", "3/16", "1/4", "3/8", "1/2", "3/4", "1 BAR"};
enum { AN_SAME, AN_FIFTH, AN_FOURTH, AN_OCT, AN_DRIFT, AN_CHANGES };   /* (5TH, 4TH: where UP and DOWN were; Theo: those */
static const char *const AN_CHANGE_NAME[AN_CHANGES] = {"SAME", "5TH", "4TH", "OCTAVE", "DRIFT"};   /* didn't sound good) */
/* LOOP: 1, 2 or 4 bars, a 16th a place: the root it stabs (0: none), how long (16ths) and how hard. REC (armed)
 * records what the keys play, each stab on the nearest QUANTISE place; STEPS writes it a place at a time. PLAY with
 * PATTERN LOOP plays it, TRANSPOSE (and a key played over it) moving it */
#define LP_MAX 64u
static const uint8_t LP_BARS[3] = {1, 2, 4};
static const char *const LP_BARS_NAME[3] = {"1 BAR", "2 BARS", "4 BARS"};
static const uint8_t LP_Q[3] = {1, 2, 4};
static const char *const LP_Q_NAME[3] = {"1/16", "1/8", "1/4"};
static volatile uint8_t lp_root[LP_MAX], lp_len[LP_MAX] , lp_vel[LP_MAX];
/* NOTES voicings in the LOOP: a place's voicing (0 none, 1..3) and the loop's three (white keys held, bit j: the j-th) */
static volatile uint8_t lp_vox[LP_MAX];
static uint16_t lp_vmask[3];
static uint8_t lp_vox_of(uint32_t own)                  /* the voicing's number; a new one takes a free one, else the least used */
{
    uint32_t k, i, use[3] = {0, 0, 0}, best = 0;
    own &= 0xFFFFu;
    if (!own) return 0;
    for (k = 0; k < 3u; k++) if (lp_vmask[k] == own) return (uint8_t)(k + 1u);
    for (i = 0; i < LP_MAX; i++) if (lp_root[i] && lp_vox[i]) use[lp_vox[i] - 1u]++;
    for (k = 1; k < 3u; k++) if (use[k] < use[best]) best = k;
    for (i = 0; i < LP_MAX; i++) if (lp_vox[i] == best + 1u && !lp_root[i]) lp_vox[i] = 0;
    lp_vmask[best] = (uint16_t)own;
    return (uint8_t)(best + 1u);
}
static volatile uint32_t lp_skip = 0xFFu;              /* a place just recorded (played live): not again this pass */
static volatile int32_t lp_live;                        /* a transposition kept over it, in semitones (none now: lp_over) */
/* a key over a playing LOOP, REC off (Theo 2026-12-21: it used to move the whole loop for good): heard at once, and
 * the loop's stabs take its root (NOTES: its hand) till the bar ends; pressed in the bar's last beat, the next bar
 * too; held, till let go and that bar ends. Then the recorded roots and voicings again. LOOP TRANSPOSE moves it all */
static volatile uint8_t lp_over, lp_over_root, lp_over_stab, lp_over_held;   /* on; the root; its own stab not yet followed by the
                                                         * loop's; a white key held now */
static volatile uint32_t lp_over_until, lp_over_own, lp_over_was;   /* the bar it ends on (sw_bars); the hand; the hand before */
static volatile uint32_t lp_root_due;                   /* a load or PLAY: the root from the loop at the next 16th (lp_root_take) */
static uint32_t lp_arm, lp_ask_ms;                      /* REC armed; CLEAR asked "SURE?" at */
static uint16_t pat_mask(uint32_t p) { return PAT_MASK[p < PATTERNS ? p : 0u]; }
static const char *const GATE_NAME[4] = {"1/16", "1/8", "3/16", "1/4"};
static const char *const GATE_ONE_NAME[4] = {"1/4", "1/2", "3/4", "1 BAR"};   /* (ONE: GATE x 4, the chord let swell) */

/* SENDS' THROW: what the THROW key (and CC 20) catches: the next stab, the next stab and the next snare, or the snare alone */
enum { TH_STAB, TH_BOTH, TH_SNARE, TH_SPRING, TH_COUNT };   /* (SPRING: the next snare into the spring alone) */
/* MIDI OUT's NOTES: what goes to the computer, each adding to the last (the drums on channel 10, General MIDI's) */
/* MIDI OUT's places (kept by number). CHORDS OUT: OFF, ALL (every device, or the computer), DEV 1 .. 4 (the USB host's
 * ports). A part (PARTS, LANES): SOFT WAX (its own sound only), MIDI (to the device alone: Soft Wax's own silent, its
 * line still made), BOTH; each to ALL or DEV 1 .. 4. LANES: GM CH n (the drums on one channel, General MIDI's notes),
 * or 4 CH n (kick on n, snare n + 1, hats n + 2, percussion n + 3, each on note 60: a drum machine's tracks) */
enum { MO_OFF, MO_ALL, MO_TO_N = 6 };
enum { MP_SW, MP_MIDI, MP_BOTH = 6, MP_N = 11 };
enum { ML_GM, ML_LANES = 16, ML_OWN = 29, ML_N = 30 };   /* (OWN: LANE 2's channels) */
static uint8_t sw_dev_hash[4];                          /* DEV 1 .. 4: a hash of the device each had (presets.c keeps it; sw_devs) */
static uint32_t mp_dev(uint32_t v) { return v == MP_SW ? 0u : (v - 1u) % 5u; }   /* a part's device: 0 ALL, 1 .. 4 */
static int mp_out(uint32_t v) { return v != MP_SW; }  /* its MIDI goes out */
/* AUTO (LANE3's notes, LEVEL's CCs; 2026-12-23): from the device a part goes to, by its USB name, worked out each frame
 * (mo_auto_frame) for the audio: a drum machine that plays a track as it is on 36 (RYTM) or 60 (DIGITAKT, and any
 * other), a track's level on CC 95 (RYTM, DIGITAKT, DIGITONE) or MIDI's volume, 7. ALL to more than one device, or a
 * device behind an adapter (its name is the adapter's): the general ones, 60 and 7 */
#define LN_AUTO 128u                                    /* LANE3, LEVEL: AUTO */
static volatile uint8_t mo_auto_nt = 60u, mo_auto_cc[4] = {7u, 7u, 7u, 7u};
static int mp_own(uint32_t v) { return v == MP_SW || v >= MP_BOTH; }   /* Soft Wax's own sound plays */
static const char *const TH_NAME[TH_COUNT] = {"STAB", "+SNARE", "SNARE", "SPRING"};
#define PR_SLOTS 7u                                     /* PRESETS: the slots (presets.c) */
#define KT_KEY 13u                                      /* KICK TUNE at KEY's root (0: OFF, the kick as made; 1 .. 25: KEY-12 .. KEY+12) */
#define FD_ACTS 4u                                      /* FADERS' key actions, past the settings (FD_SPEED ..) */
enum { CW_OFF, CW_CLOCK, CW_BEAT, CW_BAR, CW_KICK, CW_SNARE, CW_HATS, CW_PERC, CW_STAB, CW_BTRIG, CW_ROOT, CW_BASS, CW_N };   /* CROW: an output's (sw_crow.c) */
enum { CI_OFF, CI_STAB, CI_BASS, CI_PAD, CI_N };                /* CROW 2: what JF and W/ play */
static const char *const CW_NAME[CW_N] = {"OFF", "CLOCK", "BEAT", "BAR", "KICK", "SNARE", "HATS", "PERC", "STAB",
                                          "B TRIG", "ROOT", "BASS"};
static const char *const CI_NAME[CI_N] = {"OFF", "STAB", "BASS", "PAD"};
#define FD_SLOTS 32u                                    /* FADERS: CC links (+ the fixed map, MIDI_CC_KNOB) */

enum {
    K_FEEDBACK, K_ECHO_TONE, K_FB_RESO, K_FB_DRIVE,      /* DUB: what is ridden while the echoes run (HOME's first) */
    K_MX_STAB, K_MX_DRUM, K_BS_LEVEL, K_PD_LEVEL,        /* MIXER (HOME again): each part's level, the stabs' and drums' with their sends; BASS and PAD LEVEL are the parts' own */
    K_LINE, K_LTIME, K_LSYNC, K_LREV,                    /* TIME: the line LINE picks (each line keeps its own) */
    K_LON_A, K_LON_B, K_LON_C, K_LON_D,                  /* LINES: each line heard or muted (its loop runs on) */
    K_SEND, K_ROUTE, K_FB_FILTER, K_CHARACTER,           /* ECHO (FX's first): set and left */
    K_ENGINE, K_CHORD, K_SPREAD, K_INVERSION,            /* CHORD: ENGINE first (top left) */
    K_SCALE, K_KEY, K_NOTES, K_STACK,                    /* SCALE: CHORD's SCALE (Ensemble Oscillator-style) */
    K_TRANSPOSE, K_KMODE, K_GLIDE, K_CHOKE,              /* KEYS: every note, the sounding chord too (HOME again); MODE: CHORDS / NOTES */
    K_AN_MODE, K_AN_SPACE, K_AN_VARY, K_AN_FADE,         /* ANSWER (answer.c) */
    K_PD_OCT, K_PD_PITCH, K_PD_TONE, K_PD_NOTES,         /* PAD (SEL again): the chord held under the stabs (its LEVEL on MIXER); NOTES: 1 .. 4 of them */
    K_PD_MOVE, K_PD_RATE, K_PD_SWELL, K_PD_DUCK,         /* PAD 2: TONE swept up and back (how far, over how many bars), the swell, a dip with each kick */
    K_PD_EVOLVE, K_PD_EPHRASE, K_PD_GLIDE, K_PD_SPREAD,  /* PAD 3: the pad moving away from the chord played and back, a phrase at a time (its chord shown); GLIDE, SPREAD */
    K_PD_SOUND, K_PD_PLAY, K_PD_PRATE, K_PD_GATE,        /* PAD 4 (2026-12-29, issue #272): its SOUND; PLAY: held, pulsed or an arpeggio, how often, how long open */
    K_PD_RATE2, K_PD_WHEN, K_PD_EVERY, K_PD_ODDS,        /* PAD 5 (Theo 2027-01-01): a second rate for part of the bar: which, where in it, in every how many bars, how likely */
    K_BS_MODE, K_BS_PHRASE, K_BS_FOLLOW, K_BS_PEDAL,     /* BASS (ARP): what the line is: MODE the line made (GEN) or your own (STEPS, CLEAR), its length, what it follows (its LEVEL on MIXER) */
    K_BS_MOVE, K_BS_DENS, K_BS_GRID, K_BS_LEN,           /* BASS 2: the line made (GEN's alone): how far it wanders, how many notes, their grid and length */
    K_BS_ACCENT, K_BS_SLIDE, K_BS_OCT, K_BS_TONE,        /* BASS 3: how it sounds (GEN and STEPS): the one's accent, the glide, octave, tone */
    K_BS_SOUND, K_BS_BITE, K_BS_DECAY, K_BS_GEN,         /* BASS 4 (2026-12-29, issue #272): its SOUND, how far and how long PLUCK's and ACID's filter opens; how MODE GEN makes the line */
    K_BT_STEP, K_BT_NOTE, K_BT_LEN, K_BT_FEEL,           /* BASS STEPS (SEQ again): the bass's place under the needle, its note (from the root), length, accent and slide */
    K_V1, K_V2, K_V3, K_V4,                              /* VOICE: the engine's */
    K_CUTOFF, K_RESO, K_ENV_AMT, K_FTYPE,                /* FILTER */
    K_DRIVE, K_GRIT, K_DT_SPARE1, K_DT_SPARE2,           /* DIRT (EDIT a third time): the chord's own dirt, before and after its filter */
    K_FATTACK, K_FDECAY, K_FSUSTAIN, K_FRELEASE,         /* F.ENV (ENV again): the filter's envelope (ENV AMOUNT: how far) */
    K_ATTACK, K_DECAY, K_SUSTAIN, K_RELEASE,             /* SHAPE (ENV's first): the chord's level envelope */
    K_LFO_RATE, K_LFO_DEPTH, K_LFO_DEST, K_LFO_SHAPE,    /* LFO: the first LFO */
    K_L2_RATE, K_L2_DEPTH, K_L2_DEST, K_L2_SHAPE,        /* LFO 2: a second LFO (LFO again) */
    K_L3_RATE, K_L3_DEPTH, K_L3_DEST, K_L3_SHAPE,        /* LFO 3: a third (Theo 2026-12-22); all three on one list, the stabs' and the other parts' */
    K_REVERB, K_REV_DECAY, K_CHORUS, K_SATURATE,         /* SPACE: the whole mix's: reverb, chorus, SATURATE's tape */
    K_WOBBLE, K_FLUTTER, K_AGE, K_DROPOUT,               /* TAPE: the delay's (WOBBLE, FLUTTER: every CHARACTER) */
    K_CRUSH, K_FOLD, K_HALO, K_SPRING,                   /* COLOUR: the echoes' feedback path; SPRING: a thrown snare's spring */
    K_TEMPO, K_PATTERN, K_SWING, K_GATE,                 /* GROOVE: PLAY's part */
    K_LP_BARS, K_LP_QUANT, K_LP_SHIFT, K_LP_CLEAR,       /* LOOP: what REC records into, how */
    K_ST_STEP, K_ST_ROOT, K_ST_LEN, K_ST_VEL,            /* STEPS: the loop's place under the needle */
    K_DR_BANK, K_DR_X, K_DR_Y, K_DR_DENS,                /* DRUMS (LFO's first): an ATLAS map, where on it, how busy */
    K_KICK, K_SNARE, K_HATS, K_PERC,                     /* KIT: KICK, SNARE, PERC: their sounds; HATS from tight (high, short) to deep (low, long) */
    K_KK_TUNE, K_SN_TUNE, K_HAT_DEC, K_PC_TUNE,          /* KIT 2: a knob a drum, as KIT: KICK TUNE, the kick on KEY's root; SNARE and PERC in semitones, HATS' length alone (Theo 2026-12-31) */
    K_KICK_LVL, K_SN_LVL, K_HAT_LVL, K_PC_LVL,           /* MIX: the drums' levels */
    K_DR_THROW, K_SN_SEND, K_HAT_SEND, K_PC_SEND,        /* SENDS: what THROW catches (THROW TO); the drums into the echoes (the kick stays dry) */
    K_EU_HATS, K_EU_PERC, K_EU_TURN, K_DR_FILL,          /* VARY (LFO a sixth time): the hats and percussion Euclidean (0: the map's), turned; a fill every fourth bar */
    K_IN_SEND, K_IN_REV, K_IN_DRY, K_IN_CUT,             /* USB IN (GLO): the computer's audio into the echoes */
    K_FD_SLOT, K_FD_CC, K_FD_TGT, K_FD_IN,               /* FADERS: an outside controller's CCs */
    K_MO_CLOCK, K_MO_CHORDS, K_MO_CH, K_MO_SPARE,        /* MIDI OUT (GLO): the clock, the stabs (to a device or all); (LEVEL CC was the fourth: each part's own on LEVEL now); the device's, not a preset's */
    K_SF_CRACKLE, K_SF_HISS, K_SF_WARP, K_SF_JITTER,     /* SURFACE (FX, last): the record player's crackle, hiss, warp (slow wow), jitter (flutter); the device's, as MIDI OUT */
    K_MP_BASS, K_MP_BCH, K_MP_PAD, K_MP_PCH,             /* PARTS (GLO): the bass and the pad, Soft Wax's, MIDI's or both, a device and a channel; the device's */
    K_MD_DRUMS, K_MD_LANES, K_PR_MODE, K_MD_SPARE2,      /* LANES (GLO): the drums the same, on one channel (GM notes), four in a row or each its own (a lane each); PRESET LOAD (presets.c); the device's */
    K_LN_KCH, K_LN_SCH, K_LN_HCH, K_LN_PCH,              /* LANE 2 (GLO, 2026-12-23): each lane's channel, DRUM LANES OWN's; the device's (presets.c: the second sector) */
    K_LN_KNT, K_LN_SNT, K_LN_HNT, K_LN_PNT,              /* LANE 3: each lane's note, for n-n+3 and OWN (a Rytm-like machine plays its sound as is on 36, a Digitakt-like on 60) */
    K_LV_BASS, K_LV_PAD, K_LV_DRUM, K_LV_CHORD,          /* LEVEL: each part's level CC (CHORD: STAB LEVEL on CHORD CH, 1.1) (MIDI OUT's one LEVEL CC before: a Monomachine wants 7, a Digitone or Rytm 95) */
    K_CW_OUT1, K_CW_OUT2, K_CW_OUT3, K_CW_OUT4,          /* CROW (GLO, 1.1: sw_crow.c): crow's four outputs; the device's (presets.c: the second sector) */
    K_CW_IN1, K_CW_IN2, K_CW_JF, K_CW_WS,                /* CROW 2: its two inputs, each as a FADERS link (OFF, then SETS' list); Just Friends and W/ over ii */
    K_CW_JFOCT, K_CW_WSOCT, K_CW_SPARE1, K_CW_SPARE2,    /* CROW 3: JF's and W/'s octave (0 .. 4: -2 .. +2) */
    K_PR_SLOT, K_PR_LOAD, K_PR_SAVE, K_PR_START,         /* PRESETS (presets.c). These two pages last: not the sound's */
    K_COUNT
};
enum { PX_CUT, PX_BAR, PX_GLIDE, PX_MIX, PX_MODES };     /* PRESET LOAD (LANES): how a preset comes in (presets.c) */
#define PAGES (K_COUNT / 4)
static const char *const PAGE_NAME[PAGES + 2] = {"DUB", "MIXER", "TIME", "LINES", "ECHO", "CHORD", "SCALE", "KEYS", "ANSWER", "PAD", "PAD 2", "PAD 3", "PAD 4", "PAD 5", "BASS", "BASS 2", "BASS 3", "BASS 4", "BSTEP", "VOICE", "FILTER", "DIRT", "F.ENV", "SHAPE", "LFO", "LFO 2", "LFO 3", "SPACE", "TAPE", "COLOUR", "GROOVE", "LOOP", "STEPS", "DRUMS", "KIT", "KIT 2", "MIX", "SENDS", "VARY", "USB IN", "FADERS", "MIDI", "SURFACE", "PART", "LANE", "LANE2", "LANE3", "LEVEL", "CROW", "CROW 2", "CROW 3", "PRESETS", "PERFORM", "ABOUT"};   /* (GLO's tabs in 236 px: MIDI, PART, LANE short; past seven they scroll) */
static const char *const PR_KEY_NAME[K_COUNT] = {   /* FROZEN: the names as they were when v1 slots and FADERS links
                                                     * were keyed by them (pr_keys). Never change one; a new setting adds its name */
    "FEEDBACK", "ECHO TONE", "FB RESO", "FB DRIVE",
    "MIX STABS", "MIX DRUMS", "BASS LEVEL", "PAD LEVEL",
    "LINE", "TIME", "SYNC", "REVERSE",
    "LINE A", "LINE B", "LINE C", "LINE D",
    "SEND", "ROUTE", "FB FILTER", "CHARACTER",
    "ENGINE", "CHORD", "SPREAD", "INVERSION",
    "SCALE", "KEY", "NOTES", "STACK",
    "TRANSPOSE", "KEYS MODE", "GLIDE", "CHOKE",
    "ANSWER TIME", "ANSWER REPEATS", "ANSWER CHANGE", "ANSWER FADE",
    "PAD OCTAVE", "PAD PITCH", "PAD TONE", "PAD NOTES",
    "PAD MOVE", "MOVE RATE", "PAD SWELL", "PAD DUCK",
    "PAD EVOLVE", "PAD PHRASE", "PAD GLIDE", "PAD SPREAD",
    "PAD SOUND", "PAD PLAY", "PAD RATE", "PAD OPEN",    /* (PAD GATE's; that name's hash is DRUM LEVEL's) */
    "PAD RATE 2", "PAD WHEN", "PAD EVERY", "PAD CHANCE",
    "BASS MODE", "PHRASE", "BASS FOLLOW", "PEDAL NOTE",
    "MOVEMENT", "BASS DENSITY", "BASS GRID", "BASS LENGTH",
    "BASS ACCENT", "BASS SLIDE", "BASS OCTAVE", "BASS TONE",
    "BASS SOUND", "BASS BITE", "BASS DECAY", "BASS GEN",
    "BASS STEP", "BASS STEP NOTE", "BASS STEP LENGTH", "BASS STEP FEEL",
    "", "", "", "",
    "CUTOFF", "RESO", "ENV AMT", "TYPE",
    "DRIVE", "GRIT", "SPARE DIRT 1", "SPARE DIRT 2",
    "F ATTACK", "F DECAY", "F SUSTAIN", "F RELEASE",
    "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
    "LFO RATE", "LFO DEPTH", "LFO DEST", "LFO SHAPE",
    "LFO2 RATE", "LFO2 DEPTH", "LFO2 DEST", "LFO2 SHAPE",
    "LFO3 SPEED", "LFO3 DEPTH", "LFO3 DEST", "LFO3 SHAPE",   /* (SPEED: "LFO3 RATE"'s key was ECHO DRIVE's) */
    "REVERB", "RVRB DECAY", "CHORUS", "SATURATE",
    "WOBBLE", "FLUTTER", "AGE", "DROPOUT",
    "CRUSH", "FOLD", "HALO", "SPRING",
    "TEMPO", "PATTERN", "SWING", "GATE",
    "BARS", "QUANTISE", "TRANSPOSE", "CLEAR",
    "STEP", "ROOT", "LENGTH", "VELOCITY",
    "DRUM BANK", "DRUM X", "DRUM Y", "DENSITY",
    "KICK SOUND", "SNARE", "HATS", "PERC SOUND",
    "KICK TUNE", "SNARE TUNE", "HATS DECAY", "PERC TUNE",
    "KICK LEVEL", "SNARE LEVEL", "HATS LEVEL", "PERC LEVEL",
    "THROW TARGET", "SNARE SEND", "HATS SEND", "PERC SEND",
    "EUCLID HATS", "EUCLID PERC", "EUCLID TURN", "DRUM FILL",
    "USB SEND", "USB REVERB", "USB DRY", "USB IN LOW CUT",
    "SLOT", "CC", "SETS", "IN",
    "CLOCK OUT", "NOTES OUT", "CHORD CHANNEL", "BASS CHANNEL",
    "CRACKLE", "HISS", "WARP", "JITTER",
    "BASS OUT", "BASS OUT CHANNEL", "PAD OUT", "PAD OUT CHANNEL",
    "DRUMS OUT", "DRUM LANES", "", "",
    "KICK CHANNEL", "SNARE CHANNEL", "HATS CHANNEL", "PERC CHANNEL",
    "KICK NOTE OUT", "SNARE NOTE OUT", "HATS NOTE OUT", "PERC NOTE OUT",
    "BASS LEVEL CC", "PAD LEVEL CC", "DRUM LEVEL CC", "CHORD LEVEL CC",
    "CROW OUT 1", "CROW OUT 2", "CROW OUT 3", "CROW OUT 4",
    "CROW IN 1", "CROW IN 2", "CROW JF", "CROW W/",
    "CROW JF OCTAVE", "CROW W/ OCTAVE", "", "",
    "PRESET", "LOAD", "SAVE", "POWER ON"};
static const char *const K_NAME[K_COUNT] = {
    "FEEDBACK", "ECHO CUTOFF", "ECHO RESO", "ECHO DRIVE",
    "STAB LEVEL", "DRUM LEVEL", "BASS LEVEL", "PAD LEVEL",
    "LINE", "TIME", "SYNC", "HOLD/REV",                 /* (HOLD/REV: it holds, burns and bounces too; its key name stays REVERSE) */
    "LINE A", "LINE B", "LINE C", "LINE D",
    "ECHO SEND", "ROUTE", "ECHO TYPE", "CHARACTER",
    "ENGINE", "CHORD", "SPREAD", "INVERSION",
    "SCALE", "KEY", "NOTES", "STACK",
    "TRANSPOSE", "KEYS MODE", "GLIDE", "CHOKE",
    "ANSWER", "REPEATS", "CHANGE", "FADE",
    "PAD OCTAVE", "PAD PITCH", "PAD TONE", "PAD NOTES",
    "PAD MOVE", "MOVE RATE", "PAD SWELL", "PAD DUCK",
    "PAD EVOLVE", "PAD PHRASE", "PAD GLIDE", "PAD SPREAD",
    "PAD SOUND", "PAD PLAY", "PAD RATE", "PAD GATE",
    "PAD RATE 2", "PAD WHEN", "PAD EVERY", "PAD CHANCE",
    "BASS MODE", "BASS PHRASE", "BASS FOLLOW", "BASS PEDAL",
    "BASS WANDER", "BASS DENSITY", "BASS GRID", "BASS LENGTH",
    "BASS ACCENT", "BASS SLIDE", "BASS OCTAVE", "BASS TONE",
    "BASS SOUND", "BASS BITE", "BASS DECAY", "BASS GEN",
    "BASS PLACE", "BASS NOTE", "NOTE LENGTH", "FEEL",      /* (BASS PLACE: not BSTEP BASS STEP at the foot; names are each one setting's) */
    "", "", "", "",
    "CUTOFF", "RESO", "ENV AMOUNT", "FILTER TYPE",
    "DRIVE", "GRIT", "", "",
    "F ATTACK", "F DECAY", "F SUSTAIN", "F RELEASE",
    "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
    "LFO RATE", "LFO DEPTH", "LFO DEST", "LFO SHAPE",
    "LFO 2 RATE", "LFO 2 DEPTH", "LFO 2 DEST", "LFO 2 SHAPE",
    "LFO 3 RATE", "LFO 3 DEPTH", "LFO 3 DEST", "LFO 3 SHAPE",
    "REVERB", "REVERB DECAY", "CHORUS", "SATURATE",
    "WOBBLE", "FLUTTER", "AGE", "DROPOUT",
    "CRUSH", "FOLD", "HALO", "SPRING",
    "TEMPO", "PATTERN", "SWING", "GATE",
    "BARS", "QUANTISE", "LOOP SHIFT", "CLEAR",
    "PLACE", "ROOT", "LENGTH", "VELOCITY",                /* (PLACE: "STEPS PLACE" at the foot, not STEPS STEP) */
    "DRUM BANK", "DRUM X", "DRUM Y", "DRUM DENSITY",
    "KICK", "SNARE", "HATS", "PERC",
    "KICK TUNE", "SNARE TUNE", "HATS DECAY", "PERC TUNE",
    "KICK LEVEL", "SNARE LEVEL", "HATS LEVEL", "PERC LEVEL",
    "THROW TO", "SNARE SEND", "HATS SEND", "PERC SEND",
    "EUCLID HATS", "EUCLID PERC", "EUCLID TURN", "DRUM FILL",
    "USB SEND", "USB REVERB", "USB DRY", "USB LOW CUT",
    "SLOT", "CC", "SETS", "IN",
    "CLOCK OUT", "CHORDS OUT", "CHORD CH", "",
    "CRACKLE", "HISS", "WARP", "JITTER",
    "BASS OUT", "BASS CH", "PAD OUT", "PAD CH",
    "DRUMS OUT", "DRUM LANES", "PRESET LOAD", "",
    "KICK CH", "SNARE CH", "HATS CH", "PERC CH",
    "KICK NOTE", "SNARE NOTE", "HATS NOTE", "PERC NOTE",
    "BASS CC", "PAD CC", "DRUM CC", "CHORD CC",
    "OUT 1", "OUT 2", "OUT 3", "OUT 4",
    "IN 1", "IN 2", "JF", "W/",
    "JF OCTAVE", "W/ OCTAVE", "", "",
    "PRESET", "LOAD", "SAVE", "POWER ON"};
static uint8_t K_MAX[K_COUNT] = {
    55, 42, 20, 20,
    20, 20, 20, 20,
    3, DIVS - 1, 1, 7,                                  /* (LINE: A-D; HOLD/REV: to BURN+P) */
    1, 1, 1, 1,
    50, ROUTES - 1, DF_TYPES - 1, DC_TYPES - 1,
    ENG_TYPES - 1, CH_TYPES - 1, 3, 7,
    SC_TYPES - 1, 11, 7, 2,
    24, 1, 24, 1,
    AN_TIMES - 1, 7, AN_CHANGES - 1, 20,
    4, PD_INTS - 1, 20, PAD_NOTES - 1,
    20, PD_RATES - 1, 20, 20,
    20, 2, 20, 20,                                      /* (PAD 3: EVOLVE 0 .. 20; PHRASE 4, 8, 16 bars; GLIDE, SPREAD) */
    PS_SOUNDS - 1, PP_N - 1, PP_RATES - 1, 20,
    PP_RATES - 1, PW_N - 1, 2, 20,
    2, 2, BS_FOLLOWS - 1, 12,                            /* (MODE: GEN, STEPS, CLEAR: turned to, it asks, and comes back to STEPS) */
    20, 20, 2, 20,
    20, 20, 2, 20,
    BS_SOUNDS - 1, 20, 20, BG_N - 1,
    127, 37, 15, 3,                                     /* (BASS PLACE: BT_MAX - 1, 32nds) */
    0, 0, 0, 0,
    48, 20, 40, 4,
    20, 20, 0, 0,
    48, 48, 20, 48,
    48, 48, 20, 48,
    SW_LFO_FREE + SW_LFO_SYNCS, 20, LD_ALL - 1, 2,
    SW_LFO_FREE + SW_LFO_SYNCS, 20, LD_ALL - 1, 2,
    SW_LFO_FREE + SW_LFO_SYNCS, 20, LD_ALL - 1, 2,
    20, 40, 20, 20,
    20, 20, 20, 20,
    20, 20, 20, 20,
    200, PATTERNS - 1, 12, 3,
    2, 2, 24, 1,
    LP_MAX - 1, 48, 15, 20,
    3, 20, 20, 20,
    KK_TYPES - 1, SN_TYPES - 1, 20, PC_TYPES - 1,
    KT_KEY + 12, 24, 20, 24,                            /* (KICK TUNE: OFF, KEY-12 .. KEY+12; SNARE, PERC TUNE: 12 as made; HATS DECAY: 10) */
    20, 20, 20, 20,
    TH_COUNT - 1, 20, 20, 20,
    16, 16, 15, 10,
    20, 20, 20, 20,
    FD_SLOTS - 1, 128, K_FD_SLOT + FD_ACTS - 1, 0,       /* (SETS: the settings, then the key actions) */
    1, MO_TO_N - 1, 15, 0,
    20, 20, 20, 20,
    MP_N - 1, 15, MP_N - 1, 15,
    MP_N - 1, ML_N - 1, PX_MODES - 1, 0,
    15, 15, 15, 15,
    LN_AUTO, LN_AUTO, LN_AUTO, LN_AUTO,
    LN_AUTO, LN_AUTO, LN_AUTO, LN_AUTO,
    CW_N - 1, CW_N - 1, CW_N - 1, CW_N - 1,
    K_FD_SLOT + FD_ACTS, K_FD_SLOT + FD_ACTS, CI_N - 1, CI_N - 1,   /* (IN: OFF, then a FADERS target + 1) */
    4, 4, 0, 0,
    PR_SLOTS + 10u - 1u, 2, 1, 2};  /* (POWER ON: INIT, LAST, RESUME) */                    /* (LOAD: at rest 1, turned right 2, left 0: COMPARE) */                    /* (SLOT: the seven, then the built-in A .. J: sounds.c) */
static uint8_t knob[K_COUNT] = {                        /* the power-on sound: the PC's "dark basic" scene (09) */
    30, 22, 8, 10,
    16, 16, 0, 0,
    0, 0, 1, 0,
    1, 1, 1, 1,
    25, DM_MULTI, DF_LP, DC_TAPE,
    ENG_VA, CH_M7, SP_CLOSE, 0,
    SC_MINOR, 0, 3, 0,
    12, 0, 4, 1,
    0, 2, 0, 6,
    2, PD_INT0, 8, PAD_NOTES - 1,                       /* (PAD OCTAVE 0: in the chord's octave, Theo 2026-12-21; was -1) */
    0, 1, PD_SWELL0, 0,                                 /* (PAD 2: no MOVE, 2 bars, the swell as before, no DUCK) */
    0, 1, PD_GLIDE0, PD_SPREAD0,                        /* (PAD 3: EVOLVE off, 8-bar phrases; GLIDE 0.8 s; SPREAD as before) */
    PS_SAW, PP_HOLD, 1, 10,                             /* (PAD 4: as it always was; 1/8s, half open, when PLAY is turned) */
    0, PW_OFF, 0, 20,                                   /* (PAD 5: off; 1/16s, every bar, always, once WHEN is turned) */
    BM_GEN, 1, 0, 0,
    6, 10, 0, 10,
    10, 0, 1, 8,
    BS_SUB, 10, 8, BG_WANDER,                           /* (BASS 4: as it always was) */
    0, 0, 1, 0,
    0, 0, 0, 0,
    17, 6, 16, 0,
    12, 7, 0, 0,
    0, 26, 0, 25,
    0, 31, 0, 27,
    0, 6, LD_CUTOFF, 0,
    12, 0, LD_PAN, 0,
    12, 0, LD_PTONE, 0,                                 /* (LFO 3: on the pad's TONE, off) */
    10, 28, 7, 10,
    12, 12, 0, 0,
    0, 0, 0, 14,
    BPM - 40u, PAT_HAND, 0, 0,
    0, 0, 12, 0,
    0, 0, 1, 16,
    0, 10, 10, 12,
    KK_DUB, SN_RIM, 10, PC_WOOD,
    KT_KEY, 12, 10, 12,
    18, 12, 7, 9,
    TH_STAB, 0, 0, 0,
    0, 0, 0, 0,
    10, 4, 20, 4,
    0, 32, K_FEEDBACK, 0,
    0, MO_OFF, 0, 0,
    0, 0, 8, 6,
    MP_SW, 1, MP_SW, 2,
    MP_SW, ML_GM + 9, PX_CUT, 0,
    0, 1, 2, 3,                                         /* (LANE 2: 1 .. 4) */
    LN_AUTO, LN_AUTO, LN_AUTO, LN_AUTO,                 /* (LANE 3: AUTO, 60 but for a RYTM, as the lanes always sent) */
    LN_AUTO, LN_AUTO, LN_AUTO, LN_AUTO,                 /* (LEVEL: AUTO, 7 but for a track's 95) */
    0, 0, 0, 0,                                         /* (CROW: all OFF, so crow hears nothing) */
    0, 0, 0, 0,
    2, 2, 0, 0,                                         /* (CROW 3: the octave as played) */
    0, 1, 0, 1};   /* (SURFACE: no crackle or hiss; WARP and JITTER as the tape stage always had) */
static uint32_t lp_places(void) { return 16u * LP_BARS[knob[K_LP_BARS] % 3u]; }
static uint32_t lp_count(void) { uint32_t i, n = 0; for (i = 0; i < LP_MAX; i++) n += lp_root[i] != 0; return n; }
/* QUANTISE on the loop as it plays: the notes stay where they were played (lp_*), and each place on QUANTISE's grid
 * plays the note nearest it, rounded as REC rounds (half up); two on one place: the nearer, then the earlier. 1/16:
 * every place as it is. So turning QUANTISE moves a recorded loop, and turning it back puts the notes back (Theo).
 * The place played at at, or LP_MAX: none */
static uint32_t lp_src(uint32_t at)
{
    uint32_t q = LP_Q[knob[K_LP_QUANT] % 3u], n = lp_places(), d;
    if (q <= 1u) return lp_root[at % LP_MAX] ? at % LP_MAX : LP_MAX;
    if (at % q) return LP_MAX;
    for (d = 0; d < q / 2u + 1u; d++) {                 /* (q/2 before rounds on to here; q/2 after, to the next) */
        uint32_t e = (at + n - d) % n, l = (at + d) % n;
        if (lp_root[e]) return e;
        if (d < q / 2u && lp_root[l]) return l;
    }
    return LP_MAX;
}
static uint32_t lp_root_at(uint32_t at) { uint32_t s = lp_src(at); return s < LP_MAX ? lp_root[s] : 0u; }
static uint32_t lp_root_back(uint32_t at)              /* the loop's last stab at or before at, round the loop: its root (0: none) */
{
    uint32_t n = lp_places(), d, r;
    for (d = 0; d < n; d++) if ((r = lp_root_at((at + n - d) % n)) != 0u) return r;
    return 0;
}
static uint32_t lp_first(void) { uint32_t i; for (i = 0; i < lp_places(); i++) if (lp_root[i]) return lp_root[i]; return 0; }
/* VOICE: each engine's four, their ranges and power-on values */
static const char *const V_NAME[ENG_TYPES][4] = {{"WAVE", "DETUNE", "SUB", "PW"}, {"RATIO", "INDEX", "I DECAY", "FM FB"},
                                                 {"8'", "4'", "2 2/3'", "PERC"}, {"WAVE", "BEND", "B DECAY", "DETUNE"},
                                                 {"MATERIAL", "BRIGHT", "RING", "STRIKE"}, {"TABLE", "POSITION", "MOTION", "DETUNE"}};
static const uint8_t V_MAX[ENG_TYPES][4] = {{W_TYPES - 1, 40, 20, 18}, {7, 32, 40, 20}, {8, 8, 8, 8}, {PD_TYPES - 1, 20, 40, 40}, {30, 20, 40, 20}, {WT_TABLES - 1, 20, 20, 40}};
static uint8_t vknob[ENG_TYPES][4] = {{W_SAW, 9, 5, 9}, {3, 16, 29, 3}, {8, 5, 3, 4}, {PD_RESO, 14, 31, 8}, {0, 11, 24, 6}, {0, 6, 8, 8}};
static uint8_t edrive[ENG_TYPES] = {12, 8, 0, 6, 2, 6};          /* DRIVE: each engine keeps its own too */
static const float FM_RATIO[8] = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 7.0f};
static const char *const FM_RATIO_NAME[8] = {"0.5", "1", "1.5", "2", "3", "4", "5", "7"};
static const char *const WAVE_NAME[W_TYPES] = {"SAW", "SQUARE", "TRI"};
static const char *const MAT_NAME[4] = {"STRING", "WIRE", "BAR", "BELL"};   /* RESON: at 0, a third, two thirds, full */
static const char *const PD_NAME[PD_TYPES] = {"SAW", "SQUARE", "PULSE", "DOUBLE", "RESO", "RESO 2"};
static const char *const FB_FILTER_NAME[DF_TYPES] = {"LP", "BP", "HP", "COMB"};
static const char *const CHARACTER_NAME[DC_TYPES] = {"RESAMP", "TAPE", "DIGITAL"};
static const char *const SPREAD_NAME[4] = {"CLOSE", "DROP 2", "OPEN", "WIDE"};
static const char *const SCALE_NAME[SC_TYPES] = {"MINOR", "DORIAN", "PHRYG", "MAJOR", "MIXOLYD", "LYDIAN", "HARMMIN",
                                                 "PENTMIN", "PENTMAJ"};
static const char *const SCALE_LABEL[SC_TYPES] = {"min", "dor", "phr", "maj", "mix", "lyd", "hm", "pm", "pM"};
static const char *const STACK_NAME[3] = {"3RDS", "4THS", "5THS"};
static const uint8_t NOTES_MAX[ENG_TYPES] = {7, 6, 8, 6, 6, 6};  /* SCALE's NOTES: FM's six is the CPU's most (M11: 71 %) */
static const char *const FTYPE_NAME[5] = {"LP 24", "LP 12", "BP", "HP", "COMB"};   /* (COMB added at the end: presets keep them by number) */
static const char *const LFO_DEST_NAME[LD_ALL] = {"CUTOFF", "PITCH", "PAN", "AMP", "PW", "INDEX", "E SEND", "E FDBK", "E CUT", "E RESO", "REVERB", "RESO", "ATTACK", "RELEASE", "ENV AMT",
    "P TONE", "P LEVEL", "P PAN", "B TONE", "H SEND", "S SEND"};   /* (P: the pad, B: the bass, H, S: the hats, the snare: Theo 2026-12-22; added at the end: presets keep them by number) */
static const char *const LFO_SHAPE_NAME[3] = {"SINE", "TRI", "S+H"};
/* the dials' labels (six letters at most) and which knobs show a list value (boxed) rather than a dial */
static const char *const K_SHORT[K_COUNT] = {        /* four letters, as Tessera MIDI's */
    "FDBK", "ECUT", "ERES", "EDRV",
    "STAB", "DRUM", "BASS", "PAD",
    "LINE", "TIME", "SYNC", "REV",
    "A", "B", "C", "D",
    "ESND", "ROUT", "ETYP", "CHAR",
    "ENG", "CHRD", "SPRD", "INV",
    "SCL", "KEY", "NOTE", "STCK",
    "TRNS", "KEYS", "GLID", "CHOK",
    "ANS", "RPTS", "CHNG", "FADE",
    "POCT", "PTCH", "PTON", "PNTS",
    "PMOV", "PRAT", "PSWL", "PDCK",
    "EVOL", "PPHR", "PGLD", "PSPR",
    "PTYP", "PLAY", "PRTE", "PGAT",
    "RTE2", "WHEN", "EVRY", "PCHN",
    "MODE", "PHRS", "FOLW", "PEDL",
    "WNDR", "BDNS", "GRID", "BLEN",
    "ACNT", "SLID", "BOCT", "TONE",
    "BSND", "BITE", "BDCY", "BGEN",
    "BSTP", "BNOT", "BSLN", "FEEL",
    "", "", "", "",
    "CUT", "RESO", "ENV", "TYPE",
    "DRIV", "GRIT", "", "",
    "FATK", "FDEC", "FSUS", "FREL",
    "ATK", "DEC", "SUS", "REL",
    "RATE", "DPTH", "DEST", "SHPE",
    "RAT2", "DPT2", "DST2", "SHP2",
    "RAT3", "DPT3", "DST3", "SHP3",
    "RVRB", "DCAY", "CHRS", "SAT",
    "WOW", "FLUT", "AGE", "DROP",
    "CRSH", "FOLD", "HALO", "SPRG",
    "TMPO", "PATT", "SWNG", "GATE",
    "BARS", "QUAN", "SHFT", "CLR",
    "STEP", "ROOT", "LEN", "VEL",
    "BANK", "X", "Y", "DENS",
    "KICK", "SNR", "HATS", "PERC",
    "KTUN", "STUN", "HDEC", "PTUN",
    "K LV", "S LV", "H LV", "P LV",
    "THRW", "SSND", "HSND", "PSND",
    "E HT", "E PC", "TURN", "FILL",
    "USND", "UREV", "UDRY", "UCUT",
    "SLOT", "CC", "SETS", "IN",
    "CLK", "CHDS", "CH", "",
    "CRKL", "HISS", "WARP", "JITR",
    "BASS", "B CH", "PAD", "P CH",
    "DRMS", "LANE", "PRLD", "",
    "K CH", "S CH", "H CH", "PC CH",
    "K NT", "S NT", "H NT", "PC NT",
    "B CC", "P CC", "D CC", "C CC",
    "OUT1", "OUT2", "OUT3", "OUT4",
    "IN 1", "IN 2", "JF", "W/",
    "JOCT", "WOCT", "", "",
    "SLOT", "LOAD", "SAVE", "BOOT"};
static const char *const V_SHORT[ENG_TYPES][4] = {{"WAVE", "DTUN", "SUB", "PW"}, {"RATI", "INDX", "IDEC", "FMFB"},
                                                  {"8'", "4'", "2'", "PERC"}, {"WAVE", "BEND", "BDEC", "DTUN"}, {"MATL", "BRIT", "RING", "STRK"},
                                                  {"TABL", "POS", "MOTN", "DTUN"}};
/* BASS STEPS: a note an interval from the bass's root (bs_note_of), kept as BT_ROOT + semitones (1 .. 37: -12 .. +24; 0: none) */
#define BT_ROOT 13
#define BS_MAX 64u                                      /* the made line's places: four bars of 16ths */
#define BT_MAX 128u                                     /* BASS STEPS' places: four bars of 32nds (a 16th's place even, the
                                                         * 32nd after it odd: FINE + BASS PLACE, Theo 2026-12-21) */
#define BT_NOTES 32u                                    /* BASS STEPS' notes at most: what a preset keeps */
enum { BF_ACCENT = 1, BF_SLIDE = 2 };                   /* a place's FEEL */
static volatile uint8_t bt_note[BT_MAX], bt_len[BT_MAX], bt_feel[BT_MAX];   /* (bt_len: 16ths) */
_Static_assert(BT_MAX == 128u, "BASS PLACE's K_MAX is BT_MAX - 1");
static int bs_note_of(uint32_t deg);                    /* (with the bass, below) */
static uint32_t bs_steps(void);
static float bs_decay_ms(float k) { return 40.0f * fm_exp2f(0.25f * k); }   /* BASS DECAY: 40 ms .. 1.28 s */
static uint32_t bt_places(void);
static uint32_t bt_count(void);
static uint32_t bt_edit_ms;                             /* BSTEP: the last edit (STEP, NOTE, LENGTH, FEEL turned, a key) */
static uint32_t st_edit_ms;                             /* STEPS: the same (STEP, ROOT, LENGTH, VEL turned, a key) */
/* a new step's pitch (Theo 2026-12-26): ROOT or NOTE turned up from none starts at the last one placed or changed, kept
 * when PLACE moves on (one turned down to none on the way isn't it); before any, the chord's root, the bass's */
static uint8_t st_last, bt_last, st_new, bt_new, pl_new;   /* (0: none yet; new: this place's was changed; pl_new: ROOT's or NOTE's setting + 1, just placed so: UNDO takes it off) */
static uint32_t bt_hear_ms;                             /* BSTEP, stopped: a note to hear, though BASS LEVEL is OFF */
static uint32_t st_hear;                                /* STEPS: ROOT turned stopped: the chord heard once it rests */
static uint32_t st_keyed;                               /* STEPS: ROOT set by a key (already heard as it was pressed) */
static int bt_still(void);
static void bt_from_gen(void);
static int sw_is_list(uint32_t k)
{
    switch (k) {
    case K_ROUTE: case K_LINE: case K_LTIME: case K_LSYNC: case K_LREV: case K_LON_A: case K_LON_B: case K_LON_C:
    case K_LON_D: case K_FB_FILTER: case K_CHARACTER:
    case K_CHORD: case K_ENGINE: case K_SPREAD: case K_SCALE: case K_KEY: case K_STACK: case K_KMODE: case K_CHOKE: case K_AN_MODE: case K_AN_SPACE: case K_AN_VARY:
    case K_DR_BANK: case K_DR_THROW: case K_SNARE: case K_KICK: case K_KK_TUNE: case K_PERC: case K_BS_PHRASE: case K_BS_GRID: case K_BS_OCT: case K_PD_OCT: case K_PD_RATE: case K_BS_FOLLOW: case K_BS_PEDAL: case K_PD_SOUND: case K_PD_PLAY: case K_PD_PRATE: case K_PD_RATE2: case K_PD_WHEN: case K_PD_EVERY: case K_BS_MODE: case K_BS_SOUND: case K_BS_GEN: case K_BT_NOTE: case K_BT_LEN: case K_BT_FEEL: case K_FTYPE: case K_PR_MODE: case K_LFO_DEST: case K_L2_DEST: case K_L3_DEST: case K_LFO_SHAPE: case K_L2_SHAPE: case K_L3_SHAPE: case K_PATTERN: case K_GATE: case K_LP_BARS: case K_LP_QUANT: case K_FD_CC:
    case K_MO_CLOCK: case K_MO_CHORDS: case K_MO_CH: case K_LN_KCH: case K_LN_SCH: case K_LN_HCH: case K_LN_PCH: case K_LV_BASS: case K_LV_PAD: case K_LV_DRUM: case K_LV_CHORD: case K_CW_OUT1: case K_CW_OUT2: case K_CW_OUT3: case K_CW_OUT4: case K_CW_IN1: case K_CW_IN2: case K_CW_JF: case K_CW_WS: case K_CW_JFOCT: case K_CW_WSOCT: case K_MP_BASS: case K_MP_BCH: case K_MP_PAD: case K_MP_PCH: case K_MD_DRUMS: case K_MD_LANES:
    case K_FD_TGT: case K_FD_IN: case K_LP_CLEAR: case K_ST_ROOT: case K_ST_LEN: case K_FD_SLOT:
    case K_PR_SLOT: case K_PR_LOAD: case K_PR_SAVE: case K_PR_START:
        return 1;
    case K_V1: return knob[K_ENGINE] != ENG_ORGAN && knob[K_ENGINE] != ENG_RESON;
    default: return 0;
    }
}
static void cw_boot(void);                              /* (sw_crow.c) */
static int cw_pad_on(void);                             /* (sw_crow.c: a crow there, JF or W/ on PAD) */
static uint32_t sw_page, sw_engine_shown = 99u;
#define PAGE_PERFORM PAGES                              /* the last page: the macros' targets and depths */
_Static_assert(PAGE_PERFORM == 52, "the page buttons' table (PB_LIST) counts fifty-three pages");

/* ---- performance macros: hold one of the four black keys after the five moves and turn KNOB 1-4; each knob moves
 * its target by up to DEPTH (% of the target's range, - turns it down) from where its page left it. Let go: the move
 * glides back (~0.2 s). Press HOLD while a macro key is held: that key's moves stay (they become the knobs'
 * values). Two macro keys held: their moves add. PERFORM (the page after SPACE) sets each one's target and depth ---- */
#define MACROS 4u                                       /* the macro keys (the last two black keys: the mutes, below) */
#define MC_SLOTS 7u                                     /* FIXED: the macros a preset slot keeps; DIRT, SWAY and SWELL's places
                                                         * stay, unused, so presets load (DIRT gave its key up, Theo 2026-12-22) */
/* (a preset keeps them SPIRAL FILTER SPACE DIRT DARK SWAY SWELL; here DARK is the fourth row, DIRT's the fifth:
 * presets.c's MC_ROW swaps them, so DARK keeps what a preset had for it) */
static const char *const MACRO_NAME[MACROS] = {"SPIRAL", "FILTER", "SPACE", "DARK"};
static uint8_t mc_dest[MC_SLOTS][4] = {
    {K_FEEDBACK, K_ECHO_TONE, K_SEND, K_FB_RESO}, {K_CUTOFF, K_RESO, K_ENV_AMT, K_LFO_DEPTH},
    {K_REVERB, K_REV_DECAY, K_CHORUS, K_SEND}, {K_CUTOFF, K_ECHO_TONE, K_RELEASE, K_REVERB},
    {K_DRIVE, K_GRIT, K_FB_DRIVE, K_FB_RESO}, {K_LFO_RATE, K_LFO_DEPTH, K_CHORUS, K_V2},
    {K_ATTACK, K_RELEASE, K_SUSTAIN, K_SEND}};
static int8_t mc_depth[MC_SLOTS][4] = {
    {60, -40, 60, 60}, {50, 60, 50, 60}, {60, 50, 60, 50}, {-60, -60, 50, 40},
    {70, 70, 70, 40}, {50, 70, 50, 50}, {60, 60, 80, 40}};
static float mc_amt[MACROS][4];                         /* each macro knob's turn: 0 .. 1 */
static uint32_t mc_held, mc_keep, mc_last;              /* the macro keys down; HOLD pressed while they were; the last */
static uint32_t mc_edit_key, mc_edit_slot;              /* PERFORM's: the key and knob being set */
#define MC_STEPS 24.0f                                  /* detents from none to a whole move */

static int32_t mc_offset(uint32_t k)                    /* the macros' move on knob k now, in its steps */
{
    uint32_t m, j;
    float o = 0.0f;
    for (m = 0; m < MACROS; m++)
        for (j = 0; j < 4u; j++)
            if (mc_dest[m][j] == k && mc_amt[m][j] > 0.0f) o += mc_amt[m][j] * 0.01f * (float)mc_depth[m][j];
    return (int32_t)(o * (float)K_MAX[k] + (o < 0.0f ? -0.5f : 0.5f));
}
static uint8_t sw_kv[K_COUNT];                          /* the knobs as the sound takes them: + the macros' moves */
/* FINE: OCT- held, KNOB 1-4 turn a smooth knob in eighths of its step (knob_f; SAVE held before, Theo moved it); a plain turn keeps the eighths, so the
 * knobs move as before. sw_kf: sw_kv with the eighths, what the smooth settings take */
static uint8_t knob_f[K_COUNT];
static float sw_kf[K_COUNT];
/* PRESET LOAD (presets.c px_*): the stabs, bass and pad faded out before a MIX's bar line (1: as they are); GLIDE: the dials
 * sliding from where they were (gl_from) over gl_len ms from gl_ms */
static const char *const PX_NAME[PX_MODES] = {"CUT", "BAR", "GLIDE", "MIX"};
static float px_xg = 1.0f;
static float gl_from[K_COUNT] SW_POOL;
static uint32_t gl_on, gl_ms, gl_len;
typedef struct { uint8_t bank, x, y, dens, turn, hats, perc, fill, swing; } DrSet;   /* what the kit's hits are made from */
static void dr_now(DrSet *s);
#define D2_16THS 32
static Drums d2 SW_POOL;
static DrSet d2_set;
static uint32_t d2_bar;
static float d2_lvl;
static volatile uint32_t d2_pend, d2_pend_hits;
static int sw_is_fine(uint32_t k)
{
    switch (k) {
    case K_FEEDBACK: case K_SEND: case K_ECHO_TONE: case K_FB_RESO: case K_FB_DRIVE: case K_V2: case K_V3: case K_V4:
    case K_CUTOFF: case K_RESO: case K_ENV_AMT: case K_FATTACK: case K_FDECAY: case K_FSUSTAIN: case K_FRELEASE: case K_ATTACK: case K_DECAY: case K_SUSTAIN: case K_RELEASE:
    case K_LFO_DEPTH: case K_L2_DEPTH: case K_L3_DEPTH: case K_DRIVE: case K_REVERB: case K_REV_DECAY: case K_CHORUS: case K_GRIT:
    case K_PD_MOVE: case K_PD_SWELL: case K_PD_DUCK: case K_PD_GLIDE: case K_PD_SPREAD:
    case K_WOBBLE: case K_FLUTTER: case K_AGE: case K_DROPOUT: case K_CRUSH: case K_FOLD: case K_HALO: case K_SPRING: case K_SATURATE: case K_SF_CRACKLE: case K_SF_HISS: case K_SF_WARP: case K_SF_JITTER: case K_BS_LEVEL: case K_BS_LEN: case K_BS_TONE: case K_BS_SLIDE: case K_BS_ACCENT: case K_BS_BITE: case K_BS_DECAY: case K_PD_LEVEL: case K_PD_TONE: case K_MX_STAB: case K_MX_DRUM:
    case K_IN_SEND: case K_IN_REV: case K_IN_DRY:
        return 1;
    case K_V1: return knob[K_ENGINE] == ENG_ORGAN || knob[K_ENGINE] == ENG_RESON;      /* (VA's wave and FM's ratio are lists) */
    case K_LFO_RATE: return knob[K_LFO_RATE] < SW_LFO_FREE;   /* (synced: whole divisions) */
    case K_L2_RATE: return knob[K_L2_RATE] < SW_LFO_FREE;
    case K_L3_RATE: return knob[K_L3_RATE] < SW_LFO_FREE;
    default: return 0;
    }
}
static const char *const ROUTE_NAME[ROUTES] = {"MULTI", "DUAL", "CASCADE", "CROSS", "PING", "ADRIFT"};
static const char *const CHORD_NAME[CH_TYPES] = {"M7", "M9", "M11", "SUS2", "SUS4", "QUARTAL", "MAJ7", "ADD9", "SCALE"};
static const char *const ENGINE_NAME[ENG_TYPES] = {"VA", "FM", "ORGAN", "PHASE", "RESON", "WAVE"};
static const char *const CHORD_LABEL[CH_TYPES] = {"m7", "m9", "m11", "sus2", "7sus4", "4ths", "maj7", "add9", ""};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static void ev_name(char *v);                           /* (PAD EVOLVE's value: the pad's chord by name) */

/* the four lines for each route, in 16ths, as the PC's demo scenes set them: time, level, pan. A route turned to
 * sets the lines' synced times to its own (TIME then changes them) */
static const float ROUTE_LINES[ROUTES][4][3] = {
    [DM_MULTI]   = {{3, 0.6f, -0.7f}, {4, 0.5f, 0.7f}, {8, 0.3f, 0.0f}, {6, 0.3f, 0.4f}},
    [DM_DUAL]    = {{3, 0.5f, -1.0f}, {3, 0.5f, 1.0f}, {8, 0.35f, -0.5f}, {8, 0.35f, 0.5f}},
    [DM_CASCADE] = {{2, 0.45f, -0.6f}, {3, 0.45f, 0.6f}, {4, 0.45f, -0.3f}, {8, 0.5f, 0.3f}},
    [DM_CROSS]   = {{3, 0.4f, -0.7f}, {4, 0.4f, 0.7f}, {5, 0.4f, -0.3f}, {7, 0.4f, 0.3f}},
    [RT_PINGPONG] = {{3, 0.6f, -1.0f}, {3, 0.6f, 1.0f}, {8, 0.0f, 0.0f}, {8, 0.0f, 0.0f}},
    [RT_ADRIFT]   = {{3, 0.4f, -0.8f}, {5, 0.35f, 0.8f}, {4, 0.35f, -0.35f}, {7, 0.4f, 0.35f}},
};

/* TIME: each line's own. SYNCED: a division of the tempo (too long for the line: halved till it fits, shown "/2");
 * FREE: milliseconds, 20 ms to the line's most; LINE A (B, C and D): A's time by a ratio (Samarkanda's fifteen), so
 * they follow A. REVERSE: the line plays backwards (the REVERSE key: all four). HOLD: the line loops what it has (the
 * HOLD key: all four; with KNOB 1-4 turned, A-D one by one). A held line's TIME is its SPEED, in steps that fit the
 * music: octaves, fifths and fourths (DIGITAL has no speed: there TIME stays the loop's length) */
enum { LS_FREE, LS_TEMPO, LS_A };                        /* SYNC */
enum { LM_SPEED = LS_A + 1 };                            /* what TIME's knob is: SYNC's three, or this */
#define RATIOS 15u
#define RATIO_1 7u
static const float RATIO[RATIOS] = {1.0f / 8, 1.0f / 6, 1.0f / 5, 1.0f / 4, 1.0f / 3, 1.0f / 2, 2.0f / 3, 1, 3.0f / 2, 2, 3, 4, 5, 6, 8};
static const char *const RATIO_NAME[RATIOS] = {"A 1:8", "A 1:6", "A 1:5", "A 1:4", "A 1:3", "A 1:2", "A 2:3", "A 1:1", "A 3:2", "A 2:1", "A 3:1",
                                               "A 4:1", "A 5:1", "A 6:1", "A 8:1"};
#define SPEEDS 13u
#define SPEED_1 6u
static const int8_t SPEED_ST[SPEEDS] = {-24, -19, -17, -12, -7, -5, 0, 5, 7, 12, 17, 19, 24};     /* semitones */
static uint8_t ln_div[4], ln_ms[4], ln_sync[4] = {1, 1, 1, 1}, ln_rev[4], ln_ratio[4] = {RATIO_1, RATIO_1, RATIO_1, RATIO_1};
static uint8_t ln_burn[4];                              /* held and BURN: written back through the path each pass */
static uint8_t ln_hold[4], ln_speed[4] = {SPEED_1, SPEED_1, SPEED_1, SPEED_1};     /* (not a preset's: the loop isn't either) */
static int8_t ln_st_was[4];                             /* a held line's semitones as last given (0: back to 0, a snap) */
static uint8_t ln_pong[4];                              /* held and PING-PONG: the loop played back and forth (HOLD+P, BURN+P) */
static uint8_t sp_key;                                  /* the SPEED key: 0 up, 1 down, 2 down and a knob turned (KNOB 1-4: A-D) */
static uint8_t ln_lead = SPEED_1;                       /* A's SPEED on the TIME page: A and every line on SYNC LINE A move this far
                                                         * together, each keeping its own SPEED on top (a Samarkanda's link, Theo
                                                         * 2026-12-22); the SPEED key moves one line's own. 0 once none is held */
static uint8_t ln_all = SPEED_1;                        /* SPEED held + SELECT: every held line this far, their intervals kept, linked or
                                                         * not (Theo 2026-12-22). 0 once none is held */
static int32_t ln_st(uint32_t i)                        /* line i's semitones heard: its SPEED, and A's lead if it follows A */
{
    int32_t st = SPEED_ST[ln_speed[i] % SPEEDS] + (!i || ln_sync[i] == LS_A ? SPEED_ST[ln_lead % SPEEDS] : 0) + SPEED_ST[ln_all % SPEEDS];
    return st < -24 ? -24 : st > 24 ? 24 : st;
}
static unsigned ln_snap[4];                             /* SPEED turned back to 0 on a held line: counted, the delay jumps (Delay snap) */
static uint32_t ln_mode, ln_play_shown;                 /* TIME's knob as it stands; HOLD/REV as last shown */
static uint32_t ln_held(void) { return (uint32_t)(ln_hold[0] | ln_hold[1] << 1 | ln_hold[2] << 2 | ln_hold[3] << 3); }
static void ln_hold_all(uint32_t on) { uint32_t i; for (i = 0; i < 4u; i++) { ln_hold[i] = (uint8_t)on; ln_burn[i] = 0; } }
/* HOLD on the beat: while PLAY runs (or a clock is followed) a HOLD caught or let go waits for the next beat, the loop
 * then a whole number of beats from where the bar is; SAVE held: now. hq_want: the lines as they will be */
static volatile uint8_t hq_pend, hq_want;
/* MUTE: the last two black keys, DRUMS and BASS. A tap mutes or brings back on the next bar line (the key blinks while
 * it waits; again before then: nothing changes); SAVE held or the groove stopped: at once. A note sounding rings out;
 * DRUM BANK and BASS LEVEL stay as they are, and presets don't keep the mutes (INIT clears them). CC 28 / 29 (64 and
 * up: muted) act at once */
enum { MU_DRUMS = 1, MU_BASS = 2, MU_KICK = 4, MU_SNARE = 8, MU_HATS = 16, MU_PERC = 32, MU_STAB = 64, MU_PAD = 128 };
#define MU_NOW (MU_STAB | MU_PAD)                       /* muted at once; the rest (drums, bass) on the bar line */
static volatile uint8_t mu_on, mu_want, mu_pend;
/* the keys' modes, on ALGORITHM (Theo 2026-12-22: CHORD is set and left, on the CHORD page): PLAY, the black keys as
 * printed; MIXER, they mute STAB PAD BASS KICK SNARE HATS PERC and LINE A-D (a tap: mute or back; drums and bass on the
 * bar line, the rest at once; held, KNOB 1: that sound's level). Not kept: PLAY at power-on */
enum { KM_PLAY, KM_MIXER, KM_N };
static uint8_t km, mx_key, mx_turned;                   /* the mode; a MIXER key held (+ 1); a knob turned while it was */
static uint32_t km_ms;                                  /* the mode turned to: shown a moment */
static const uint8_t MX_BIT[7] = {MU_STAB, MU_PAD, MU_BASS, MU_KICK, MU_SNARE, MU_HATS, MU_PERC};
static const char *const MX_NAME[11] = {"STAB", "PAD", "BASS", "KICK", "SNARE", "HATS", "PERC", "LINE A", "LINE B", "LINE C", "LINE D"};
/* BRAKE (SAVE + PLAY while it runs): the record's motor cut. PLAY stops as usual, but over one beat the echoes slow to
 * a standstill, falling in pitch as a tape echo's do (held at their place: every line caught, its speed going to 0;
 * DIGITAL has no speed, so its echoes fade), the dry parts fade, and the record stops where the beat leaves it. Then
 * the lines are emptied. PLAY during it: the motor back on, the echoes speed up again. The dry parts come back with
 * the next stab, key or PLAY */
static uint32_t br_on, br_ms, br_len;                   /* braking; since; how long (ms) */
static float br_b = 1.0f;                               /* the speed now, 1 .. 0 */
static volatile float rv_brake_s;                       /* the record: stop in this many seconds (0: at the bar line) */
static uint32_t sw_br_len(void)                         /* one beat, ms (a quarter to a whole second) */
{
    float ms = 4000.0f * sw_step_s;
    return ms < 250.0f ? 250u : ms > 1000.0f ? 1000u : (uint32_t)ms;
}
static uint32_t ln_want(void) { return hq_pend ? hq_want : ln_held(); }
static uint32_t ln_wants(uint32_t l) { return (ln_want() >> l) & 1u; }   /* line l held, or to be held on the beat (shown so at once) */
static uint32_t ln_waits(uint32_t l) { return hq_pend && ((hq_want >> l) & 1u) != ln_hold[l]; }   /* (its change waiting for the beat) */
enum { HK_UP, HK_CAUGHT, HK_LET, HK_KNOBS };
static uint32_t hold_key;                               /* OP2 (HOLD): up, or down and what it did */
static uint32_t hk_turned, hk_turn_ms[4];               /* KNOB 1-4 turned since OP2 went down (a bit each), and last when */
#define HK_REST_MS 330u                                 /* a knob still this long: its next click is a new turn */
static uint32_t sp_ms;                                  /* OP4 (SPEED) went down then */
static uint32_t hk_ms, hk_time;                         /* OP2 went down then; it has opened TIME since */
static void ln_hold_apply(uint32_t w)                   /* (the audio loop's too: on the beat, straight to the delay) */
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        ln_hold[i] = (uint8_t)((w >> i) & 1u);
        if (!ln_hold[i]) ln_burn[i] = 0;
        E.delay.p.l[i].hold = ln_hold[i]; E.delay.p.l[i].burn = ln_burn[i];
    }
}
/* HOLD/REV's value for line l: NORMAL, REVERSE, HOLD, HOLD+R, BURN, BURN+R, HOLD+P, BURN+P (PING-PONG) */
static uint8_t ln_play(uint32_t l) { return (uint8_t)(ln_hold[l] && ln_pong[l] ? (ln_burn[l] ? 7u : 6u) : ln_rev[l] | (ln_hold[l] ? (ln_burn[l] ? 4u : 2u) : 0u)); }
static void ln_play_set(uint32_t l, uint32_t v)         /* line l to HOLD/REV's value v */
{
    ln_pong[l] = v >= 6u; ln_rev[l] = v < 6u && (v & 1u); ln_hold[l] = v >= 2u; ln_burn[l] = v == 4u || v == 5u || v == 7u;
}
static void sw_purge(void)                              /* PURGE: the echoes die away, held lines let go with them (else they'd stay
                                                         * held and empty, taking nothing: a dead delay, Theo 2026-12-22) */
{
    hq_pend = 0; ln_hold_apply(0);
    delay_fade(&E.delay);
}
static uint32_t ln_shown = 99u, ln_sync_shown, route_shown = 99u;
static uint32_t ln_mode_of(uint32_t l)                  /* what line l's TIME is: SYNC's three, or a held line's SPEED */
{
    return ln_wants(l) && sw_kv[K_CHARACTER] != DC_DIGITAL ? LM_SPEED : ln_sync[l];   /* (to be held: SPEED already, Theo 2026-12-20) */
}
static uint8_t ln_fold[4];                              /* SYNCED halved this many times to fit */
static float ln_ms_of(uint32_t v) { return 20.0f * fm_exp2f((float)v * (1.0f / 16.0f)); }   /* FREE's steps */
static float ln_max_s(uint32_t i) { return (float)(E.delay.ln[i].len - 8) / DR; }
static uint8_t ln_ms_max(uint32_t i)                    /* FREE's top step for line i */
{
    uint32_t v = 0;
    while (v < 250u && ln_ms_of(v + 1u) <= 1000.0f * ln_max_s(i)) v++;
    return (uint8_t)v;
}
static uint8_t ln_div_of(float s16)                     /* the division nearest a time in 16ths */
{
    uint32_t i, b = 0;
    for (i = 1; i < DIVS; i++) if (fm_fabsf(DIV16[i] - s16) < fm_fabsf(DIV16[b] - s16)) b = i;
    return (uint8_t)b;
}
static int sw_spare(uint32_t k)                         /* an empty place on a page: nothing drawn, nothing kept (a setting takes it later) */
{
    return k == K_DT_SPARE1 || k == K_DT_SPARE2 || k == K_MD_SPARE2 || k == K_MO_SPARE || k == K_CW_SPARE1 || k == K_CW_SPARE2;
}
static int sw_no_macro(uint32_t k)
{
    return k == K_CHORD || k == K_ENGINE || k == K_DR_BANK || k == K_DR_THROW || (k >= K_EU_HATS && k <= K_DR_FILL) || k == K_SNARE || k == K_KICK || k == K_KK_TUNE || k == K_PERC || k == K_BS_GRID || k == K_BS_OCT || k == K_PD_OCT || k == K_BS_FOLLOW || k == K_BS_PEDAL || k == K_KMODE || k == K_CHOKE || (k >= K_LINE && k <= K_LON_D) || k == K_TEMPO || k == K_PATTERN ||
           (k >= K_LP_BARS && k <= K_ST_VEL && k != K_LP_SHIFT) || k == K_BS_MODE || k == K_BS_SOUND || k == K_BS_GEN || k == K_PD_SOUND || k == K_PD_PLAY || k == K_PD_PRATE || (k >= K_PD_RATE2 && k <= K_PD_EVERY) || (k >= K_BT_STEP && k <= K_BT_FEEL) || k >= K_FD_SLOT || sw_spare(k);   /* (an empty place: no setting) */
}

/* events from the main loop to the audio interrupt (one writer, one reader) */
enum { EV_STAB, EV_RELEASE, EV_THROW, EV_PURGE, EV_RETUNE, EV_PAD_OFF, EV_BASS, EV_PAD_NOTES, EV_XCUT };   /* (XCUT: PRESET LOAD MIX's cut; 1: the old kit on) */
static volatile uint16_t ev_q[16];
static volatile uint32_t ev_w, ev_r;
static void ev_put(uint32_t type, uint32_t arg)
{
    if (ev_w - ev_r < 16u) { ev_q[ev_w & 15u] = (uint16_t)(type << 8 | arg); ev_w++; }
}

static volatile uint32_t sw_restart;                   /* PLAY pressed: the audio starts the bar at its top */
static volatile uint32_t sw_groove, sw_root = 48u;     /* PLAY: the groove (PATTERN) at 110 BPM on the last root played */
static void sw_brake(void)                              /* the BRAKE: the record slows to a stop over a beat, PLAY off */
{
    rv_brake_s = 0.001f * (float)(br_len = sw_br_len());
    br_on = 1; br_ms = fm1_ms; br_b = 1.0f;
    sw_groove = 0; ev_put(EV_RELEASE, 0);
}
static int sw_live(void) { return !sw_groove || knob[K_PATTERN] == PAT_HAND; }   /* keys and MIDI notes stab (stopped, or HAND) */
static uint32_t sw_rev;
static volatile uint8_t sw_cc_knob[K_COUNT];            /* the audio's CCs for the main loop: value + 1 */
static uint32_t sw_cc_turned;                           /* sw_turned as a CC last set it: the corners show that setting's page (a faderbank, Theo 2026-12-23) */
/* FADERS: each slot links a CC (any channel; 0xFF none) to a setting. Power-on: the 16n's CCs 32-47 on sixteen
 * settings. MIDI LEARN: hold SAVE, move a controller: its CC goes to the setting last turned (else the page's first) */
static volatile uint8_t fd_cc[FD_SLOTS] = {32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static volatile uint8_t fd_tgt[FD_SLOTS] = {K_FEEDBACK, K_SEND, K_ECHO_TONE, K_FB_RESO, K_FB_DRIVE, K_CUTOFF, K_RESO,
    K_ENV_AMT, K_DRIVE, K_GRIT, K_ATTACK, K_RELEASE, K_LFO_DEPTH, K_REVERB, K_CHORUS, K_SWING};
static volatile uint32_t fd_n, fd_last;                 /* CCs in (a count), the last: CC << 8 | value */
static uint32_t fd_shown = 99u;
/* a link's target past the settings: a black key's action (Theo 2026-12-24), so a faderbank can stay on its own CCs.
 * SPEED: every held line's, as SPEED held + SELECT; the rest as CCs 20-22 (the same order), but once, as the CC comes
 * to 64 or falls below it: a fader on its way up sends many, and each would throw again */
enum { FD_SPEED = K_FD_SLOT, FD_THROW, FD_HOLD, FD_REVERSE };
_Static_assert(FD_REVERSE == K_FD_SLOT + FD_ACTS - 1u && FD_REVERSE < 256u, "FADERS' targets fit a byte");
static const char *const FD_ACT[FD_ACTS] = {"SPEED", "THROW", "HOLD", "REV"};
static uint32_t fd_high;                                /* the slots whose CC was last at 64 or up (the audio's) */
static volatile uint8_t sw_cc_speed;                    /* SPEED's CC for the main loop: value + 1 */
static volatile uint8_t sw_cc_hold, sw_cc_rev, sw_cc_line[4], sw_cc_mute[2];          /* 1 off, 2 on (main loop takes them) */
static volatile uint32_t sw_sync;                       /* the clock followed: 0 none, 1 USB, 2 TRS */

static float sw_time(float v) { return 0.001f * fm_exp2f(0.25f * v); }   /* 1 ms .. 4 s */
static float sw_k20(uint32_t k) { return 0.05f * sw_kf[k]; }
/* KICK TUNE: the kick's body in Hz (0: as each KICK was made). KEY's root in the octave from D1 to C#2 (36.7 - 69.3 Hz:
 * a kick's, whatever the key), then the semitones. KEY, not the stab's root: the kick stays on the tonic */
static float kk_hz(uint32_t v, uint32_t key)
{
    if (!v) return 0.0f;
    return 36.708f * fm_exp2f((1.0f / 12.0f) * (float)((int32_t)((key % 12u + 10u) % 12u) + (int32_t)v - (int32_t)KT_KEY));
}
static const char *const DR_BANK_NAME[4] = {"OFF", "DUB", "REGGAE", "TECHNO"};
/* BANK as the knob steps through it: OFF, TECHNO, DUB, REGGAE. The value stays the bank (presets keep it), only the order turns */
static const uint8_t DR_BANK_AT[4] = {0, 2, 3, 1}, DR_BANK_OF[4] = {0, 3, 1, 2};
static float sw_in_cut_hz(uint32_t k) { return 25.0f * fm_exp2f(0.3f * (float)k); }   /* USB IN's LOW CUT: 31 Hz .. 1.6 kHz */
static const char *const SN_NAME[SN_TYPES] = {"BLOCK", "WOOD", "CLAVE", "STICK", "RIM", "SNARE"};   /* KIT: SNARE's sounds */
static const char *const KK_NAME[KK_TYPES] = {"THUMP", "SOFT", "DUB", "PUNCH", "DRIVEN", "HARD"};   /* KICK's */
static const char *const PC_NAME[PC_TYPES] = {"TICK", "WOOD", "LOW", "TOM", "SHAKER"};               /* PERC's */
static int8_t sw_octv;                                 /* OCT- / OCT+: every note -2 .. +1 octave (OCT- twice: two down, for low stabs,
                                                         * Theo 2026-12-22; not kept in presets) */
static int8_t pd_octv;                                 /* (sw_octv as the chord last took it: the pad leaves it out) */
static volatile uint32_t sw_own;                        /* KEYS MODE NOTES: white keys held (bit j = white key j) */
static int sw_transpose(void) { return (int)sw_kv[K_TRANSPOSE] - 12 + 12 * (int)sw_octv; }

/* the knobs' values into the engine's parameters (main loop; each a single word, so the interrupt sees old or new) */
static int16_t wt_cyc[WT_LEN] REC_POOL;                 /* WAVE: the table's cycles (wt_build) */
static float wt_tmp[256] REC_POOL;
/* BASS: the made line's roll. Its random draws start from it, so the same settings and roll make the same line (a plain
 * turn of WANDER, DENSITY, GRID or LENGTH reshapes this roll; turning back brings the line back). SAVE held + WANDER
 * turned: the next roll (or, turned back, the one before), WANDER's own value kept, NEW LINE in the corner; UNDO
 * the roll before. Presets keep it (PS5_ROLL), INIT clears it (Theo 2026-12-21) */
static uint8_t bs_roll;
static uint8_t bs_dice = 1;                             /* power-on: the made line's first roll thrown when it first plays (INIT, a preset: not) */
static uint32_t bs_roll_ms;
static int8_t sw_trim;                                  /* the synth's level, half dB steps: DICE sets it to match a roll; presets keep it, INIT clears it */
static uint32_t wt_made = 99u;
/* MIXER's BASS and PAD are BASS LEVEL and PAD LEVEL again: whichever was moved since last time (a knob, a CC, a macro,
 * a preset) the other takes; not kept in a preset themselves (K_ID 0) */
static void sw_apply(void)
{
    ChordParams *c = &E.chord.p;
    DelayParams *d = &E.delay.p;
    uint8_t *kv = sw_kv;
    uint32_t i, r, eng = knob[K_ENGINE];
    float fb;
    if (eng != sw_engine_shown) {                       /* VOICE's four: the engine's own */
        sw_engine_shown = eng;
        for (i = 0; i < 4u; i++) { knob[K_V1 + i] = vknob[eng][i]; K_MAX[K_V1 + i] = V_MAX[eng][i]; }
        knob[K_DRIVE] = edrive[eng];
    }
    for (i = 0; i < 4u; i++) vknob[eng][i] = knob[K_V1 + i];
    edrive[eng] = knob[K_DRIVE];
    for (i = 0; i < K_COUNT; i++) {
        int32_t v = (int32_t)knob[i] + (sw_no_macro(i) ? 0 : mc_offset(i));
        kv[i] = (uint8_t)(v < 0 ? 0 : v > (int32_t)K_MAX[i] ? (int32_t)K_MAX[i] : v);
        sw_kf[i] = (float)kv[i] + (kv[i] < K_MAX[i] && sw_is_fine(i) ? 0.125f * (float)knob_f[i] : 0.0f);
        if (gl_on && sw_is_fine(i)) sw_kf[i] = gl_from[i] + (sw_kf[i] - gl_from[i]) * fm_minf(1.0f, (float)(fm1_ms - gl_ms) / (float)gl_len);   /* (PRESET LOAD GLIDE) */
    }
    if (gl_on && fm1_ms - gl_ms >= gl_len) gl_on = 0;
    for (i = 0; i < 3u; i++) {   /* a macro moves RATE within its side: free or synced (LFO, LFO 2, LFO 3) */
        uint32_t k = i == 2u ? K_L3_RATE : i ? K_L2_RATE : K_LFO_RATE;
        uint32_t lo = knob[k] > SW_LFO_FREE ? SW_LFO_FREE + 1u : 0u, hi = lo ? K_MAX[k] : SW_LFO_FREE;
        float len;
        kv[k] = (uint8_t)(kv[k] < lo ? lo : kv[k] > hi ? hi : kv[k]);
        len = lo ? LFO16[kv[k] - SW_LFO_FREE - 1u] : 0.0f;
        if (i == 2u) sw_lfo3_len = len; else if (i) sw_lfo2_len = len; else sw_lfo_len = len;
        if (lo) sw_kf[k] = (float)kv[k];
    }
    if (knob[K_ROUTE] != route_shown) {                 /* a route turned to: its times */
        route_shown = knob[K_ROUTE];
        for (i = 0; i < 4u; i++) ln_div[i] = ln_div_of(ROUTE_LINES[route_shown][i][0]);
        ln_shown = 99u;
    }
    {   /* TIME's knobs: the line LINE picks */
        uint32_t l = knob[K_LINE] & 3u;
        if (knob[K_LINE] != ln_shown) {
            ln_shown = knob[K_LINE];
            K_MAX[K_LSYNC] = l ? LS_A : LS_TEMPO;
            knob[K_LSYNC] = ln_sync[l]; knob[K_LREV] = ln_play(l);
            ln_play_shown = knob[K_LREV]; ln_sync_shown = 99u; ln_mode = 99u;
        }
        if (knob[K_LREV] != ln_play_shown) ln_play_set(l, knob[K_LREV]);
        knob[K_LREV] = ln_play(l);                      /* (the HOLD key may have moved it) */
        ln_play_shown = knob[K_LREV];
        if (knob[K_LSYNC] != ln_sync_shown) {
            if (ln_sync_shown == 1u && !knob[K_LSYNC]) {    /* to FREE: from where SYNCED had it */
                float ms = 1000.0f * DIV16[ln_div[l]] * sw_step_s, m = 0.0f;
                uint8_t v = 0, top = ln_ms_max(l);
                while (v < top && ln_ms_of(v + 1u) <= ms) v++;
                m = ln_ms_of(v);
                if (v < top && ln_ms_of(v + 1u) - ms < ms - m) v++;
                ln_ms[l] = v;
            }
            if (ln_sync_shown != 99u && knob[K_LSYNC] == LS_A) {    /* to LINE A: the ratio nearest what it had */
                float q = d->l[l].time / d->l[0].time;
                ln_ratio[l] = 0;
                for (i = 1; i < RATIOS; i++)
                    if (fm_fabsf(fm_log2f(RATIO[i] / q)) < fm_fabsf(fm_log2f(RATIO[ln_ratio[l]] / q))) ln_ratio[l] = (uint8_t)i;
            }
            ln_sync[l] = knob[K_LSYNC]; ln_sync_shown = ln_sync[l];
            ln_mode = 99u;
        }
        {   /* TIME's knob: what SYNC makes it, or a held line's SPEED (A's: the lead, the lines on LINE A with it) */
            uint32_t m = ln_mode_of(l);
            uint8_t *at = m == LM_SPEED ? (l ? &ln_speed[l] : &ln_lead) : m == LS_A ? &ln_ratio[l] : m == LS_TEMPO ? &ln_div[l] : &ln_ms[l];
            if (m != ln_mode) {
                ln_mode = m;
                K_MAX[K_LTIME] = m == LM_SPEED ? (uint8_t)(SPEEDS - 1u) : m == LS_A ? (uint8_t)(RATIOS - 1u) : m == LS_TEMPO ? (uint8_t)(DIVS - 1) : ln_ms_max(l);
                knob[K_LTIME] = *at;
            }
            *at = knob[K_LTIME];
        }
    }
    r = kv[K_ROUTE];
    fb = 0.02f * sw_kf[K_FEEDBACK];
    for (i = 0; i < 4u; i++) {
        float t, top = ln_max_s(i);
        uint8_t f = 0;
        if (ln_sync[i]) {
            t = ln_sync[i] == LS_A ? RATIO[ln_ratio[i]] * d->l[0].time : DIV16[ln_div[i]] * sw_step_s;
            while (t > top && f < 4u) { t *= 0.5f; f++; }
        } else t = 0.001f * ln_ms_of(ln_ms[i]);
        ln_fold[i] = f;
        d->l[i].time = t;
        d->l[i].level = knob[K_LON_A + i] ? ROUTE_LINES[r][i][1] : 0.0f;   /* LINES: muted, the loop runs on */
        d->l[i].pan = ROUTE_LINES[r][i][2];
        d->l[i].fb = r == DM_CASCADE ? fb * (0.5f + 0.15f * (float)i) : fb;
        if (!ln_hold[i] && !ln_wants(i)) ln_speed[i] = SPEED_1;   /* (the next HOLD starts as the line plays; set while it waits: kept for it) */
        {
            int32_t st = ln_st(i);
            d->l[i].speed = !ln_hold[i] || !st ? 1.0f : fm_exp2f((1.0f / 12.0f) * (float)st);
            if (st != ln_st_was[i]) {                   /* (back to 0 while held: there at once; the BRAKE's spin-up still glides) */
                if (ln_hold[i] && !st) ln_snap[i]++;
                ln_st_was[i] = (int8_t)st;
            }
        }
        d->l[i].hold = ln_hold[i];
        d->l[i].snap = ln_snap[i];
        if (br_on) {                                    /* BRAKE: caught, slowing; heard to the last fifth, then gone */
            d->l[i].hold = 1;
            d->l[i].speed *= fm_maxf(br_b, 0.02f);
            d->l[i].level *= sw_kv[K_CHARACTER] == DC_DIGITAL ? br_b : fm_minf(1.0f, br_b * 5.0f);
        }
        if (!ln_hold[i]) ln_burn[i] = ln_pong[i] = 0;   /* (let go: the next HOLD starts plain) */
        d->l[i].burn = ln_burn[i];
        d->l[i].pong = ln_pong[i] && kv[K_CHARACTER] != DC_DIGITAL;   /* (DIGITAL: a held loop is its TIME, no reader to bounce) */
        d->l[i].rev = (int)(sw_rev || ln_rev[i]);
    }
    if (!ln_held() && !ln_want()) ln_lead = ln_all = SPEED_1;    /* (none held: A's lead back to 0) */
    d->mode = r == RT_PINGPONG ? DM_DUAL : r == RT_ADRIFT ? DM_ADRIFT : (int)r;   /* PING-PONG: DUAL's A-B pair alone */
    E.m.send = 0.02f * sw_kf[K_SEND];
    d->cutoff = 200.0f * fm_exp2f(0.125f * sw_kf[K_ECHO_TONE]);
    d->fmode = kv[K_FB_FILTER]; d->reso = sw_k20(K_FB_RESO); d->drive = sw_k20(K_FB_DRIVE);
    d->character = kv[K_CHARACTER];
    d->crush = sw_k20(K_CRUSH); d->fold = sw_k20(K_FOLD); d->halo = sw_k20(K_HALO);
    E.spring.amt = sw_k20(K_SPRING);                    /* SPRING: how big THROW TO SPRING's splash is (0: none) */
    d->tape = sw_k20(K_WOBBLE); d->flutter = sw_k20(K_FLUTTER); d->age = sw_k20(K_AGE); d->dropout = sw_k20(K_DROPOUT);
    E.tape.p.drive = sw_k20(K_SATURATE);                /* (the whole mix's tape: 0.5 as it always was, at 10) */
    E.tape.p.crackle = sw_k20(K_SF_CRACKLE); E.tape.p.hiss = sw_k20(K_SF_HISS);   /* SURFACE: over everything */
    E.tape.p.wow = sw_k20(K_SF_WARP); E.tape.p.flutter = sw_k20(K_SF_JITTER);
    c->type = kv[K_CHORD]; c->engine = (int)eng; c->spread = kv[K_SPREAD]; c->inversion = kv[K_INVERSION];
    K_MAX[K_NOTES] = (uint8_t)(NOTES_MAX[eng] - 1u);
    if (knob[K_NOTES] > K_MAX[K_NOTES]) knob[K_NOTES] = K_MAX[K_NOTES];
    c->own = kv[K_KMODE] ? sw_own : 0u;                 /* KEYS MODE NOTES: the held voicing */
    c->scale = kv[K_SCALE]; c->key = kv[K_KEY]; c->notes = 1 + (int)(kv[K_NOTES] > K_MAX[K_NOTES] ? K_MAX[K_NOTES] : kv[K_NOTES]);
    c->stack = 2 + kv[K_STACK];
    c->transpose = sw_transpose();                      /* KEYS: TRANSPOSE and OCTAVE (OCT- / OCT+) on every note */
    pd_octv = sw_octv;                                  /* (the OCT buttons' part of it, taken off the pad's notes again) */
    c->glide = 0.01f * fm_exp2f(0.25f * sw_kf[K_GLIDE]) * 0.5f;   /* 5 ms .. 320 ms (power-on 4: 10 ms, as before) */
    c->choke = kv[K_CHOKE];
    {   /* BASS: LEVEL (0: off); 10 up a little steeper: +4 dB at 20. (OFF, a step on BSTEP while stopped: heard, at 10) */
        const float lv = !kv[K_BS_LEVEL] && !sw_groove && bt_hear_ms && fm1_ms - bt_hear_ms < 800u ? 10.0f : sw_kf[K_BS_LEVEL];
        E.bass.level = px_xg * 0.002f * lv * (1.0f + 0.06f * fm_maxf(0.0f, lv - 10.0f));
    }
    E.bass.tone = 0.05f * sw_kf[K_BS_TONE];             /* BASS 2: TONE */
    E.bass.sound = (int)(kv[K_BS_SOUND] < BS_SOUNDS ? kv[K_BS_SOUND] : BS_SUB);   /* BASS 4: SOUND, BITE, DECAY (40 ms .. 1.3 s) */
    E.bass.bite = 0.05f * sw_kf[K_BS_BITE]; E.bass.decay = 0.001f * bs_decay_ms(sw_kf[K_BS_DECAY]);
    E.bass.kg = 1.0f - fm_expf(-1.0f / (0.012f * fm_exp2f(0.235f * sw_kf[K_BS_SLIDE]) * SR));   /* BASS 3: SLIDE, 12 ms .. ~300 ms */
    {   /* MIXER: STABS and DRUMS, 16 as Soft Wax has always been, (k / 16)^2: 0 silent, 20 about +4 dB */
        float dg = sw_kf[K_MX_DRUM] / 16.0f;
        E.drums.level = 0.4f * dg * dg;
    }
    E.pad.level = mu_on & MU_PAD ? 0.0f : px_xg * 0.05f * sw_kf[K_PD_LEVEL];   /* (MIXER: PAD muted) */            /* PAD: LEVEL (0: off), OCTAVE (-2 .. +2), PITCH (a fifth down .. up), TONE */
    {   /* (OCTAVE and PITCH's semitones glide; PITCH's steps move its notes: pd_notes) */
        uint32_t pi = kv[K_PD_PITCH] < PD_INTS ? kv[K_PD_PITCH] : PD_INT0, d = (uint32_t)(PD_DEG[pi] + 8);
        E.pad.shift = 12.0f * ((float)(kv[K_PD_OCT] > 4u ? 4u : kv[K_PD_OCT]) - 2.0f) + (float)PD_SEMI[pi];
        E.pad.glide = pd_glide_s(kv[K_PD_GLIDE]); E.pad.spread = 0.05f * sw_kf[K_PD_SPREAD];
        if (d != pd_pitch_was) { pd_pitch_was = d; ev_put(EV_RETUNE, 0); }   /* (sounding: its notes moved now; a semitone: glided) */
    }
    E.pad.swell = pd_swell_s(kv[K_PD_SWELL]);
    E.pad.move = 0.05f * sw_kf[K_PD_MOVE]; E.pad.duck = 0.05f * sw_kf[K_PD_DUCK];
    E.pad.tone = 0.05f * sw_kf[K_PD_TONE];
    E.pad.sound = (int)(kv[K_PD_SOUND] < PS_SOUNDS ? kv[K_PD_SOUND] : PS_SAW);   /* PAD 4 */
    E.pad.play = (int)(kv[K_PD_PLAY] < PP_N ? kv[K_PD_PLAY] : PP_HOLD);
    if ((int)kv[K_PD_NOTES] + 1 != E.pad.max) { E.pad.max = (int)kv[K_PD_NOTES] + 1; ev_put(EV_PAD_NOTES, 0); }   /* PAD NOTES: 1 .. 4 (picked: root, fifth, the lowest) */
    E.pad.keep_len = (int)(32.0f * sw_step_s * SR);     /* (it lets go two bars after the last stab) */
    E.pad.track = mp_out(kv[K_MP_PAD]) || cw_pad_on(); /* (PAD OUT MIDI or BOTH, JF or W/ on PAD: the chord followed at LEVEL OFF too) */
    if (!mp_own(kv[K_MP_PAD])) E.pad.level = 0.0f;     /* (MIDI alone: Soft Wax's pad silent, its notes still out) */
    E.in_send = 0.05f * sw_kf[K_IN_SEND];               /* USB IN: into the echoes, the reverb; the low cut (0: none) */
    E.in_rev = 0.05f * sw_kf[K_IN_REV];
    E.in_hp = kv[K_IN_CUT] ? onepole(sw_in_cut_hz(kv[K_IN_CUT]), SR) : 0.0f;
    E.drums.sn = (int)kv[K_SNARE]; E.drums.kk = (int)kv[K_KICK]; E.drums.pc = (int)kv[K_PERC];   /* KIT: SNARE's, KICK's, PERC's sounds */
    E.drums.kick_hz = kk_hz(kv[K_KK_TUNE], kv[K_KEY]);  /* KIT 2: KICK TUNE */
    {   /* the drums: KIT (each sound's shape: 10 as it was made; down tighter, higher, up deeper, longer) and MIX */
        static const float DEC[DR_N] = {0.42f, 0.18f, 0.053f, 0.12f};   /* decays at 10 (s) */
        for (i = 0; i < DR_N; i++) {
            float sh = i == DR_HATS ? sw_kf[K_HATS] - 10.0f : 0.0f;   /* (KICK, SNARE, PERC: a choice of sounds, each as made) */
            E.drums.p[i].tune = i == DR_SNARE ? sw_kf[K_SN_TUNE] - 12.0f : i == DR_PERC ? sw_kf[K_PC_TUNE] - 12.0f : -0.8f * sh;   /* (KIT 2) */
            E.drums.p[i].decay = DEC[i] * fm_exp2f(i == DR_HATS ? 0.18f * sh + 0.2f * (sw_kf[K_HAT_DEC] - 10.0f) : 0.0f);   /* (HATS DECAY: a quarter .. four times as long) */
            E.drums.p[i].level = 0.05f * (float)kv[K_KICK_LVL + i];
            E.drums.send[i] = i == DR_KICK ? 0.0f : sw_k20(K_SN_SEND + i - 1u);   /* SENDS: into the echoes (the kick: none) */
        }
    }
    {   /* the chord's notes changed: the sounding chord glides to them (chord_retune) */
        static uint32_t was = 0xFFFFFFFFu;
        uint32_t now = kv[K_CHORD] | kv[K_SPREAD] << 4 | kv[K_INVERSION] << 6 | kv[K_SCALE] << 9 | kv[K_KEY] << 13 |
                       kv[K_NOTES] << 17 | kv[K_STACK] << 20 | kv[K_TRANSPOSE] << 23 | (uint32_t)(sw_octv + 2) << 28;
        if (now != was) { if (was != 0xFFFFFFFFu) ev_put(EV_RETUNE, 0); was = now; }
    }
    if (eng != ENG_VA) { c->detune = (float)vknob[ENG_VA][1]; c->sub = 0.05f * (float)vknob[ENG_VA][2]; }   /* (VA's, for all) */
    if (eng == ENG_VA) {
        c->wave = kv[K_V1]; c->detune = sw_kf[K_V2]; c->sub = sw_k20(K_V3); c->pw = 0.05f * (sw_kf[K_V4] + 1.0f);
    } else if (eng == ENG_FM) {
        c->ratio = FM_RATIO[kv[K_V1] & 7u]; c->index = 0.25f * sw_kf[K_V2];
        c->idecay = 0.01f * fm_exp2f(0.125f * sw_kf[K_V3]); c->fmfb = sw_k20(K_V4);
    } else if (eng == ENG_PHASE) {
        c->pwave = kv[K_V1]; c->bend = sw_k20(K_V2); c->idecay = 0.01f * fm_exp2f(0.125f * sw_kf[K_V3]); c->detune = sw_kf[K_V4];
    } else if (eng == ENG_WAVE) {
        c->wpos = sw_k20(K_V2); c->wmotion = sw_k20(K_V3); c->detune = sw_kf[K_V4];
        if (kv[K_V1] != wt_made || !c->wt) {               /* TABLE turned: its cycles made (a few ms, here in the main loop) */
            c->wt = 0;
            wt_build(wt_cyc, wt_tmp, kv[K_V1]);
            wt_made = kv[K_V1]; c->wtable = kv[K_V1]; c->wt = wt_cyc;
        }
    } else if (eng == ENG_RESON) {
        c->mat = sw_kf[K_V1] * (1.0f / 30.0f); c->bright = sw_k20(K_V2); c->ring = 0.15f * fm_exp2f(sw_kf[K_V3] * (1.0f / 6.3f)); c->strike = sw_k20(K_V4);
    } else {
        c->bar[0] = 0.125f * sw_kf[K_V1]; c->bar[1] = 0.125f * sw_kf[K_V2];
        c->bar[2] = 0.125f * sw_kf[K_V3]; c->perc = 0.125f * sw_kf[K_V4];
    }
    c->cutoff = 100.0f * fm_exp2f(0.125f * sw_kf[K_CUTOFF]);
    c->reso = sw_k20(K_RESO); c->fenv = 0.1f * sw_kf[K_ENV_AMT];
    c->ftype = kv[K_FTYPE] <= 1u ? FT_LP : kv[K_FTYPE] == 2u ? FT_BP : kv[K_FTYPE] == 3u ? FT_HP : FT_COMB;
    c->poles = kv[K_FTYPE] == 0u ? 4 : 2;
    c->fa = sw_time(sw_kf[K_FATTACK]); c->fd = sw_time(sw_kf[K_FDECAY]); c->fs = sw_k20(K_FSUSTAIN); c->fr = sw_time(sw_kf[K_FRELEASE]);
    c->a = sw_time(sw_kf[K_ATTACK]); c->d = sw_time(sw_kf[K_DECAY]); c->s = sw_k20(K_SUSTAIN); c->r = sw_time(sw_kf[K_RELEASE]);
    c->level = sw_trim ? 0.85f * fm_exp2f((float)sw_trim * (0.5f / 6.0206f)) : 0.85f;   /* (sw_preset's 0.85, DICE's trim on it) */
    { float st = sw_kf[K_MX_STAB] / 16.0f; c->level *= st * st; }   /* MIXER: STABS */
    c->level *= px_xg;                                  /* (PRESET LOAD MIX: faded out before the bar line) */
    c->lfo_rate = 0.05f * fm_exp2f(fm_minf(sw_kf[K_LFO_RATE], (float)SW_LFO_FREE) * (1.0f / 6.0f)); c->lfo_depth = sw_k20(K_LFO_DEPTH);
    c->lfo_dest = kv[K_LFO_DEST]; c->drive = sw_k20(K_DRIVE);
    c->lfo2_rate = 0.05f * fm_exp2f(fm_minf(sw_kf[K_L2_RATE], (float)SW_LFO_FREE) * (1.0f / 6.0f)); c->lfo2_depth = sw_k20(K_L2_DEPTH);
    c->lfo2_dest = kv[K_L2_DEST]; c->lfo2_shape = kv[K_L2_SHAPE];
    c->lfo3_rate = 0.05f * fm_exp2f(fm_minf(sw_kf[K_L3_RATE], (float)SW_LFO_FREE) * (1.0f / 6.0f)); c->lfo3_depth = sw_k20(K_L3_DEPTH);
    c->lfo3_dest = kv[K_L3_DEST]; c->lfo3_shape = kv[K_L3_SHAPE];
    c->lfo_shape = kv[K_LFO_SHAPE];                     /* (LFO: its SHAPE, as LFO 2's: SMOOTH first, as it always was) */
    E.m.rv_level = 0.06f * sw_kf[K_REVERB];
    E.fb_top = 0.02f * (float)K_MAX[K_FEEDBACK];        /* (an LFO on FEEDBACK: no further than the knob goes) */
    E.reverb.p.decay = 0.5f * fm_exp2f(0.1f * sw_kf[K_REV_DECAY]);
    E.spring.decay = clampf(1.25f * E.reverb.p.decay, 1.0f, 8.0f);   /* SPRING rings a little longer than the reverb */
    E.chorus.p.mix = sw_k20(K_CHORUS); c->grit = sw_k20(K_GRIT);
}

/* the sound at power-on: the PC's "dark basic" scene (09), without its hiss and crackle (what the knobs don't set);
 * FM is its stab (ratio 2, a quick index), not the bell */
static void sw_preset(void)
{
    ChordParams *c = &E.chord.p;
    c->level = 0.85f; c->keytrack = 0.2f; c->width = 0.4f;
    c->isus = 0.15f;
    E.chorus.p.rate = 0.25f;
    E.delay.p.hp = 220.0f;
    E.reverb.p.type = RV_HALL; E.reverb.p.size = 0.7f; E.reverb.p.damp = 2500.0f;
    E.m.rv_dry = 0.2f; E.m.rv_wet = 0.4f;
    E.tape.p.drive = 0.5f; E.tape.p.wow = 0.4f; E.tape.p.flutter = 0.3f; E.tape.p.hiss = 0.0f; E.tape.p.crackle = 0.0f;
    sw_apply();
}

static void sw_engine_init(void)
{
    uint32_t bytes = (uint32_t)((uintptr_t)_resource_end - (uintptr_t)_resource_start);
    uint32_t n = bytes / 2u > POOL_FM1 ? POOL_FM1 : bytes / 2u;
    engine_init(&E, (int16_t *)_resource_start, (int)n);
    sw_preset();
}

/* ---- the keys: F to G, 27 of them; white = a chord's root, black (the first four) = the dub moves ---- */

static int sw_key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }   /* key 0 is an F */
static uint32_t sw_key_place(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++) n += (uint32_t)(sw_key_black(i) == sw_key_black(k));
    return n;
}
enum { MV_THROW, MV_HOLD, MV_REVERSE, MV_SPEED, MV_PURGE, MV_COUNT };   /* the black keys' moves, left to right (the time and
                                                         * hold keys together: Theo 2026-12-22; ping-pong is HOLD/REV's) */
static uint32_t sw_key_down;                            /* the white key that sounds now, + 1 */
/* KEYS MODE NOTES: the white keys are the SCALE's notes from KEY's tonic (white key 0, the F, is the tonic); the keys held
 * together are the voicing (chord_notes' own), kept after they're let go for the groove's stabs, until a new hand */
static uint32_t sw_white(uint32_t k) { uint32_t i, w = 0; for (i = 0; i < k; i++) w += !sw_key_black(i); return w; }
static uint32_t sw_white_mask(void) { uint32_t i, m = 0; for (i = 0; i < 27u; i++) if (!sw_key_black(i)) m |= 1u << i; return m; }
#define SW_BTN_PLAY 12u                                  /* PLAY's matrix id (Tessera's panel default) */
#define SW_BTN_TAP 13u                                   /* REC's: TAP, the tempo */

/* the page buttons (matrix ids, Tessera's panel default): each opens its pages; pressed again, its next page. Back to
 * a button: the page it last showed. Its LED is lit while one of its pages shows. SAVE, tapped: PRESETS, and back */
#define PB_COUNT 9u
enum { PG_DUB, PG_MIXER, PG_TIME, PG_LINES, PG_DELAY, PG_CHORD, PG_SCALE, PG_KEYS, PG_ANSWER, PG_PAD, PG_PAD2, PG_PAD3, PG_PAD4, PG_PAD5, PG_BASS, PG_BASS2, PG_BASS3, PG_BASS4, PG_BSTEPS, PG_VOICE, PG_FILTER, PG_DIRT, PG_FENV, PG_SHAPE, PG_MOVE, PG_MOVE2, PG_MOVE3, PG_SPACE, PG_TAPE, PG_COLOUR,
       PG_GROOVE, PG_LOOP, PG_STEPS, PG_DRUMS, PG_KIT, PG_KIT2, PG_DMIX, PG_DSEND, PG_DVARY, PG_USBIN, PG_FADERS, PG_MIDIOUT, PG_SURFACE, PG_PARTS, PG_LANES, PG_LANE2, PG_LANE3, PG_LEVELS, PG_CROW, PG_CROW2, PG_CROW3, PG_PRESETS, PG_PERFORM, PG_ABOUT };     /* (PERFORM, ABOUT: past K_COUNT, no settings of their own) */
static const uint8_t PB_ID[PB_COUNT] = {2, 6, 8, 3, 10, 4, 5, 7, 11};  /* FX EDIT HOME SEL ARP ENV LFO GLO SEQ */
#define PB_MAX 13u                                      /* a button's pages at most (GLO's thirteen) */
static const uint8_t PB_LIST[PB_COUNT][PB_MAX] = {     /* its pages, 0xFF ends (PB_MAX: none). HOME: DUB, the riding page;
                                                         * FX the echoes, the mix, SURFACE; EDIT the chord's sound; SEL the notes;
                                                         * ARP the bass (beside SEQ, PLAY and the REC that records it: Theo
                                                         * 2026-12-26, on LFO before); ENV the envelopes and the LFOs; LFO the
                                                         * drums; GLO the device's; SEQ the groove and the loop */
    {PG_DELAY, PG_TIME, PG_LINES, PG_TAPE, PG_COLOUR, PG_SPACE, PG_SURFACE, 0xFF}, {PG_VOICE, PG_FILTER, PG_DIRT, 0xFF}, {PG_DUB, PG_MIXER, 0xFF},
    {PG_CHORD, PG_SCALE, PG_KEYS, PG_ANSWER, PG_PAD, PG_PAD2, PG_PAD3, PG_PAD4, PG_PAD5, 0xFF}, {PG_BASS, PG_BASS2, PG_BASS3, PG_BASS4, PG_BSTEPS, 0xFF}, {PG_SHAPE, PG_FENV, PG_MOVE, PG_MOVE2, PG_MOVE3, 0xFF},
    {PG_DRUMS, PG_KIT, PG_KIT2, PG_DMIX, PG_DSEND, PG_DVARY, 0xFF}, {PG_PERFORM, PG_FADERS, PG_USBIN, PG_MIDIOUT, PG_PARTS, PG_LANES, PG_LANE2, PG_LANE3, PG_LEVELS, PG_CROW, PG_CROW2, PG_CROW3, PG_ABOUT}, {PG_GROOVE, PG_LOOP, PG_STEPS, 0xFF}};
static uint8_t pb_last[PB_COUNT] = {PG_DELAY, PG_VOICE, PG_DUB, PG_CHORD, PG_BASS, PG_SHAPE, PG_DRUMS, PG_PERFORM,
                                    PG_GROOVE};
static uint32_t pb_at(uint32_t b, uint32_t pg)          /* where page pg is in button b's list + 1; 0: not there */
{
    uint32_t j;
    for (j = 0; j < PB_MAX && PB_LIST[b][j] != 0xFF; j++) if (PB_LIST[b][j] == pg) return j + 1u;
    return 0;
}
/* SELECT: among the pages of the button the page is under (FX's seven, EDIT's three ..), stopping at either end; it
 * never leaves for another button's pages (Theo: turned on, it jumped into the next menu). A page under no button
 * (PRESETS) stays */
static uint32_t sel_move(uint32_t pg, int32_t st)
{
    uint32_t b, at = 0, n = 0;
    int32_t to;
    for (b = 0; b < PB_COUNT && !(at = pb_at(b, pg)); b++) {}
    if (!at) return pg;
    while (n < PB_MAX && PB_LIST[b][n] != 0xFF) n++;
    to = (int32_t)at - 1 + st;
    return PB_LIST[b][to < 0 ? 0 : to >= (int32_t)n ? (int32_t)n - 1 : to];
}
#define SW_BTN_HOME 8u
#define SW_BTN_LOOK 7u                                   /* GLO, SAVE held: the next look (HOME before: too close to SAVE) */
#define SW_BTN_SAVE 9u                                   /* tapped: PRESETS; held: TAP, FINE, INIT, UNDO, DAY, MIDI LEARN, HOLD now */
#define SW_BTN_SEQ 11u                                   /* GROOVE, LOOP, STEPS (the BASS pages: ARP) */
static uint32_t sw_step;                                /* (the audio's 16th, defined with the bar's clock) */
#define SW_BTN_OCTDN 0u                                  /* OCT- and OCT+: the keys' roots an octave down, up */
#define SW_BTN_PTIME 3u                                  /* SEL, SAVE held: PAGE TIME */
#define SW_BTN_DARK 6u                                   /* EDIT, SAVE held: SCREEN OFF */
#define SW_BTN_LIGHTS 5u                                 /* LFO, SAVE held: LIGHTS */
#define SW_BTN_OCTUP 1u
#define sw_oct ((int32_t)sw_octv)                       /* OCT- / OCT+, -2 .. 1 */
static uint32_t rec_key_at = LP_MAX;                    /* REC: the place the held key was cut at */
/* BASS STEPS' editing: REC armed on a BASS page records the bass; the key held, the place it went to; STEP's place
 * shown; MODE as last seen (turned to STEPS with nothing placed: the made line copied in, to start from) */
static uint32_t bt_arm, bt_key, bt_key_at = BT_MAX, bt_shown = 999u, bt_mode_seen, bt_ask_ms, bt_cleared_ms;   /* (ask, cleared: MODE's CLEAR) */
static float bt_key_pos;
static volatile uint32_t bt_skip = 0xFFu;               /* a place just recorded (heard as played): not again this pass */
static int sw_bass_page(void);
static void bt_key_down(uint32_t i);
static int bt_play_note_v(uint32_t v);
static float rec_key_pos;                               /* (where in the loop it went down, 16ths) */
static uint32_t sw_bars;                                /* (the bar count, defined with the bar's clock) */
static void lp_over_on(uint32_t bars, uint32_t was)     /* a key over a playing LOOP: its root (and hand) for bars */
{
    if (!lp_over) lp_over_was = was;                    /* (the hand before: back with the loop) */
    lp_over_root = (uint8_t)sw_root; lp_over_own = sw_own; lp_over_stab = 1;
    lp_over_until = sw_bars + bars; lp_over = 1;
}
static volatile uint32_t sw_q8;
static uint32_t sw_step_now(void);

/* TAP (REC): the tempo from the last taps' average (up to four gaps; a gap over 2 s starts again), 40-240 BPM.
 * Not while a MIDI clock is followed: the clock sets it */
static uint32_t tap_ms, tap_on, tap_k, tap_at, tap_gap[4];   /* last tap; a run started; gaps held; next place */
static void sw_tap(void)
{
    uint32_t now = fm1_ms, g = now - tap_ms, i, sum = 0;
    tap_ms = now;
    if (!tap_on || g > 2000u) { tap_on = 1u; tap_k = 0; tap_at = 0; return; }
    tap_gap[tap_at] = g; tap_at = (tap_at + 1u) & 3u;
    if (tap_k < 4u) tap_k++;
    for (i = 0; i < tap_k; i++) sum += tap_gap[i];
    g = sum / tap_k;
    if (g < 250u) g = 250u;
    if (g > 1500u) g = 1500u;
    if (!sw_sync) sw_f16 = g * WX_SR / 1000u * 64u;    /* a beat's frames / 4, Q8 */
}

/* ---- the platform's hooks: boot ---- */

#define SW_BLACK RGB(8, 8, 8)
#define SW_PAPER RGB(0xE8, 0xE0, 0xCC)
static uint8_t sw_day;                                  /* DAY: black on paper; else NIGHT, off-white on near black */
/* VINYL (NIGHT only): the record pressed in a colour, a third tone; its label, the needle and every word stay paper */
#if WAX_B
#define VINYLS 5u                                       /* (the B side: MOSAIC after the vinyls) */
static const uint16_t VINYL_INK[VINYLS] = {SW_PAPER, RGB(200, 78, 62), RGB(96, 170, 118), RGB(96, 146, 214), SW_PAPER};
#else
#define VINYLS 4u
static const uint16_t VINYL_INK[VINYLS] = {SW_PAPER, RGB(200, 78, 62), RGB(96, 170, 118), RGB(96, 146, 214)};
#endif
#if WAX_B
#define WB_MOSAIC 4u                                    /* MOSAIC, an ink a line. Kept as DAY + 3, 0x37 in the log: the A side reads NIGHT */
static const char *const VINYL_NAME[VINYLS] = {"PAPER", "OXBLOOD", "BOTTLE", "DUB BLUE", "MOSAIC"};
static uint32_t wb_page;                                /* (the page whose four knobs are up; PAGES + 9: a macro's, SPEED's, HOLD's) */
#else
static const char *const VINYL_NAME[VINYLS] = {"PAPER", "OXBLOOD", "BOTTLE", "DUB BLUE"};
#endif
static uint8_t sw_vinyl;
/* PAGE TIME (SAVE + SEL; the device's, as the look): how long a page's four dials stay up after the last turn, before the
 * record alone again (a viewer of the 1.0 video gave up reading them, 2026-12-24). STAY: until it is changed back */
#define PTIMES 3u
static const char *const PTIME_NAME[PTIMES] = {"2.5 S", "8 S", "STAY"};
static uint8_t sw_ptime = 1u;                            /* (8 S: 2.5 was too quick for newcomers, Theo 2026-12-24) */
/* the FM-1's screen may be dark (app.c, device.c): what is touched then only wakes it. Another host has none of it */
#ifndef UI_BTNS
#define UI_BTNS fm1_in.buttons
#define UI_NOTES fm1_in.notes
#define UI_DARK() ((void)0)
#define UI_SHOWN() ((void)0)
enum { ui_shut };
#endif
/* SCREEN OFF (SAVE + EDIT): dark after so long untouched, the sound going on; the battery, as the FM-1 reads it (ABOUT) */
#define DARK_N 5u
static const char *const DARK_NAME[DARK_N] = {"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"}, *const BATT_NAME[5] = {"LOW", "1 BAR", "2 BARS", "3 BARS", "USB"};
static uint8_t sw_dark;
static int8_t sw_batt = -1;                             /* 0 to 3 bars, 4 on USB, -1 not known */
/* LIGHTS: how bright the 14 buttons are that aren't lit (hal/fm1_input.h's first dim plane): dark, 1/64, 1/16, 1/4, as in the family's other firmware. SAVE + LFO.
 * From 4 on the 27 keys glow with them (Theo 2026-12-29: "as an option") */
#define LIGHTS_N 7u
static const char *const LIGHT_NAME[LIGHTS_N] = {"OFF", "LOW", "MID", "HIGH", "LOW", "MID", "HIGH"};
static uint8_t sw_lights = 2u;
static void lights_glow(uint32_t on)                    /* every frame; on 0: the simulator has the panel, all dark */
{
    static const uint8_t MASK[LIGHTS_N] = {255, 63, 15, 3, 63, 15, 3};
    const int n = sw_lights > 3u ? 41 : 14;
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++) {
        uint32_t m = 0;                                 /* (whole at once: the scan reads it from an interrupt) */
        for (r = 1; r < 5u; r++) if (FM1_KEYMAP[r][p] >= 0 && FM1_KEYMAP[r][p] < n) m |= 1u << r;
        fm1_led_dim[0][p] = (uint8_t)m;
    }
    fm1_led_dim_mask[0] = on ? MASK[sw_lights % LIGHTS_N] : 255u;
}
static void sw_theme(void)
{
    ux.bg = sw_day ? SW_PAPER : SW_BLACK;
    ux.theme = ux.text = ux.ink = sw_day ? SW_BLACK : SW_PAPER;
    REC.vin = !sw_day && sw_vinyl % VINYLS ? swap16(VINYL_INK[sw_vinyl % VINYLS]) : 0u;
}
static void app_boot_settings(void) { sw_theme(); }     /* (NIGHT until the flash is read: pr_boot) */
static void app_boot_clock(uint32_t mhz) { (void)mhz; }
static void app_boot_splash(void)
{
    lcd_fill(0, 0, 240, 240, SW_PAPER);                 /* the paper, in both themes; the record is drawn on it in the main loop (boot.c) */
}
static void cx_boot(void);                             /* (sw_crow.c) */
static void app_boot_state(void) { sw_engine_init(); rec_init(); cw_boot(); cx_boot(); }
static void app_boot_cores(void) {}
static void app_boot_start(void) {}
static void app_boot_shown(void) {}

/* ---- the main loop ---- */

static void app_loop_start(uint32_t ms) { (void)ms; }
#if MELODEE_USB_HOST
static const char *uh_said;                             /* what the host port found, in the corner 2 s */
static uint32_t uh_said_ms;
/* DEV 1 .. 4 kept over power-off (Theo: the Rytm always DEV 2): the host gives a device the port its VID:PID had in
 * this run (usb_host.c uh_mid), else a free one; presets.c keeps a hash of each port's device (sw_dev_hash), and a
 * device that comes back with a hash another port kept is swapped there (uh_port_swap), unless the device in that port
 * is the one it kept. A device in a port nobody kept: that port keeps it */
static uint32_t sw_dev_h(uint32_t id) { uint32_t h = (id * 2654435761u) >> 24; return h ? h : 1u; }
static void sw_devs(void)
{
    uint32_t p, q;
    if (!uh.on) return;
    for (p = 0; p < UH_DEVS && p < 4u; p++) {
        uint32_t h;
        if (!uh_mid[p] || uh_port_slot(p) == UH_DEVS) continue;   /* (no device there now) */
        h = sw_dev_h(uh_mid[p]);
        if (h == sw_dev_hash[p]) continue;
        for (q = 0; q < 4u && !(q != p && sw_dev_hash[q] == h); q++) {}
        if (q < 4u && !(uh_mid[q] && uh_port_slot(q) != UH_DEVS && sw_dev_h(uh_mid[q]) == sw_dev_hash[q])) { uh_port_swap(p, q); continue; }
        sw_dev_hash[p] = (uint8_t)h;                    /* (new here: this port keeps it) */
    }
}
static void app_usb_host(void)                          /* after uh_task */
{
    sw_devs();
    if (!uh.msg) return;
    uh_said = uh.msg == UH_MSG_ON ? "HOST ON" : uh.msg == UH_MSG_OFF ? "NO HOST" : uh.msg == UH_MSG_MIDI ? "MIDI OK" :
              uh.msg == UH_MSG_NOMIDI ? "NO MIDI" : uh.msg == UH_MSG_LOW ? "LOW SPD" : "LOST";
    uh_said_ms = fm1_ms ? fm1_ms : 1u;
    uh.msg = 0;
}
#endif
static void app_usb_retried(uint32_t ms) { (void)ms; }
#if MELODEE_USB_AUDIO
static void app_usb_audio_switched(void) {}
#endif
static uint32_t sw_master = 1024u;
static void app_master(uint32_t k10) { sw_master = k10; pn.master = (uint16_t)k10; }   /* (PANEL's MASTER: panel_link.c) */
static uint32_t app_uboot_buttons(void) { return 3u; }          /* OCT- and OCT+ (their raw bits) */
static void app_uboot_countdown(uint32_t left) { (void)left; }
static void app_uboot_screen(const char *what, uint32_t wake)
{
    (void)wake;
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 110, 240, &AF_M, what, T_THEME, 1);
}
static void app_service(uint32_t ms) { (void)ms; }
static void app_service_after(uint32_t ms) { (void)ms; }
static void app_quiet(void) { sw_groove = 0; ev_put(EV_RELEASE, 0); }

/* ---- the screen: the record (record.c). Its corners: the audio's load, the engine and route, a knob's value as it
 * turns (else the tempo), PLAY ---- */

static volatile uint32_t sw_cores = 1;                  /* the cores the last audio block used */
static uint32_t sw_init_ms;                             /* INIT pressed at (sw_init) */
static uint8_t un_pl;                                   /* (it took a step just placed off) */
static uint32_t un_shown, un_ms;                        /* UNDO (SAVE + OCT-) pressed at: the corner 1.5 s; un_ms 0: there was none */
static uint8_t un_redo;                                 /* 1: UNDO done, the next press is REDO */
static uint32_t dc_ms;                                  /* DICE (SAVE + THROW / REVERSE, dice.c) rolled at: the corner 1.5 s */
static uint8_t sw_mark;                                 /* SAVE + OCT+: the herdboy on the label, not the chord; kept (pr_note) */
static uint32_t dr_hits(const DrSet *s, uint32_t step);   /* (with the drums, below) */
static void bs_show(void);                              /* (with the bass, below) */
static uint32_t sw_dark_ms, sw_low_ms;                 /* SAVE + EDIT pressed at: SCREEN OFF shown 1.5 s; the battery down to its last at */
static uint32_t sw_ptime_ms;                            /* SAVE + SEL pressed at: PAGE TIME shown 1.5 s */
static uint32_t sw_lit_ms;                              /* SAVE + LFO pressed at: LIGHTS shown 1.5 s */
static uint32_t sw_look_ms;                             /* SAVE + GLO pressed at: the look's name shown 1.5 s */
static uint32_t sw_turned, sw_turned_ms;                /* the knob last turned + 1, and when */
static uint32_t sw_frame_ms, sw_frames, sw_draw_ms;
/* drawn ahead: a frame takes 80-170 ms on the FM-1 (longer while a stab rings: its voices take the CPU), and reaches the
 * panel as it is drawn (the top strip half way, the bottom at the end). So the record is drawn where it will be then,
 * by the time the frames that began in this 16th of the bar took: each 16th's own (Q4, an eighth new each time) */
static uint16_t fr_q4[16];
static uint8_t fr_seen[16], fr_at;
static uint32_t rv_lead16(uint32_t ms);                 /* (with the record's turn, below) */
/* PRESETS (presets.c): the slots that hold one, the last loaded or saved, POWER ON (1: it loads), a load due at the
 * first frame; what LOAD and SAVE show, and since when */
static const char *pr_slot_state(uint32_t k);           /* (presets.c: " LOADED" or " EDITED" for the one loaded, else "") */
enum { PM_NONE, PM_LOADED, PM_NOLOAD, PM_SURE, PM_SAVED, PM_FAILED, PM_LATER, PM_INIT, PM_ATBAR, PM_SAVEDV, PM_EDITED, PM_LOCKED, PM_NOCMP, PM_ALIEN, PM_OURS, PM_UNKEPT };   /* (ATBAR: waiting for the bar line; SAVEDV, EDITED: COMPARE) */   /* (INIT: an empty slot loaded) */   /* (LATER: saved while playing, written on stop) */
static int32_t pr_pend;                                 /* (presets.c: the slot saved while playing, waiting for a stop) */
static uint32_t pr_used, pr_wait, pr_msg, pr_msg_ms, pr_shown;
static const char *pr2_whose;                           /* (presets.c: another firmware's data where the lanes, CROW and RESUME go: whose) */
static uint32_t pr_msg_len(void) { return pr_msg == PM_ALIEN ? 5000u : 1500u; }   /* (ALIEN: another firmware's data where the lanes, CROW and RESUME go; time to read it) */
static uint8_t pr_msg_slot;                             /* the slot (or built-in sound) the message is about: one that waited may not be the one shown */
static uint8_t pr_last, pr_start = 1;
static const char *sw_knob_name(uint32_t i);
static const char *sw_knob_short(uint32_t i);
static const char *fd_name(uint32_t t);
static void sw_hz(char *v, float hz)                    /* 800 HZ, 2.3 KHZ, 12 KHZ: seven letters at most (the dial's large type) */
{
    uint32_t h = (uint32_t)(hz + 0.5f);
    if (h < 1000u) { fmt_int(v, (int32_t)h); str_cpy(v + str_len(v), " HZ", 4); return; }
    if (h < 10000u) {
        fmt_int(v, (int32_t)(h / 1000u)); str_cpy(v + str_len(v), ".", 2);
        fmt_int(v + str_len(v), (int32_t)(h % 1000u / 100u));
    } else fmt_int(v, (int32_t)(h / 1000u));
    str_cpy(v + str_len(v), " KHZ", 5);
}
static void fmt_secs(char *v, float t);
static void ln_text(uint32_t l, char *v)                /* line l's TIME: 1/8D, A 1:2, 350MS, +7 ST */
{
    uint32_t m = ln_mode_of(l);
    if (m == LM_SPEED) {                                /* semitones from the loop as it was caught (ALL's too) */
        int32_t st = ln_st(l);
        if (st > 0) { v[0] = '+'; fmt_int(v + 1, st); } else fmt_int(v, st);
        str_cpy(v + str_len(v), " ST", 4);
        return;
    }
    if (m == LS_FREE) { fmt_secs(v, 0.001f * ln_ms_of(ln_ms[l])); return; }
    str_cpy(v, m == LS_A ? RATIO_NAME[ln_ratio[l] % RATIOS] : DIV_NAME[ln_div[l] < DIVS ? ln_div[l] : DIVS - 1u], 8);
    if (ln_fold[l]) { str_cpy(v + str_len(v), "/", 2); fmt_int(v + str_len(v), 1 << ln_fold[l]); }
}
/* where a part goes, as shown: ALL, or the device in that port by its name in 8 letters (uh_name8: RYTM, DIGITONE),
 * DEV n while none is there; pre: "+" for BOTH (Soft Wax's own as well) */
static void mo_to_text(char *v, uint32_t dev, const char *pre)
{
    str_cpy(v, pre, 2);
    if (!dev) { str_cpy(v + str_len(v), "ALL", 4); return; }
#if MELODEE_USB_HOST
    {
        uint32_t s = uh_port_slot(dev - 1u);
        if (uh.on && s < UH_DEVS && uh_d[s].name[0]) { char b[9]; uh_name8(b, uh_d[s].name); if (b[0]) { str_cpy(v + str_len(v), b, 9); v[9] = 0; return;   /* (+ and eight letters: the corner's small type) */ } }
    }
#endif
    str_cpy(v + str_len(v), "DEV ", 5); fmt_int(v + str_len(v), (int32_t)dev);
}
static void fmt_secs(char *v, float t)                  /* a time: "1.5 MS" under 10 ms, "540 MS" under a second, then "2.4 S" (every time
                                                         * shown, one way: the audit, Theo 2026-12-23) */
{
    int32_t ms = (int32_t)(t * 1000.0f + 0.5f), d = (ms + 50) / 100, tn = (int32_t)(t * 10000.0f + 0.5f);
    if (tn > 0 && tn < 100 && tn % 10) {                /* (tenths under 10 ms: the envelopes' first steps no longer read alike) */
        fmt_int(v, tn / 10); str_cpy(v + str_len(v), ".", 2); fmt_int(v + str_len(v), tn % 10); str_cpy(v + str_len(v), " MS", 4); return;
    }
    if (ms < 1000) { fmt_int(v, ms); str_cpy(v + str_len(v), " MS", 4); return; }
    fmt_int(v, d / 10); str_cpy(v + str_len(v), ".", 2); fmt_int(v + str_len(v), d % 10); str_cpy(v + str_len(v), " S", 3);
}
static void sw_val_text(uint32_t i, char *v)            /* a knob's value as shown */
{
    if ((i == K_BS_MOVE || i == K_BS_DENS || i == K_BS_GRID || i == K_BS_LEN || i == K_BS_GEN) && knob[K_BS_MODE] == BM_STEPS) {
        str_cpy(v, "GEN ONLY", 9); return;              /* (BASS 2: the line made, idle while your own steps play) */
    }
    if ((i == K_PD_PRATE || i == K_PD_GATE || (i >= K_PD_RATE2 && i <= K_PD_ODDS)) && knob[K_PD_PLAY] == PP_HOLD) { str_cpy(v, "NOT HOLD", 9); return; }   /* (held: nothing opens or shuts) */
    if ((i == K_BS_BITE || i == K_BS_DECAY) && knob[K_BS_SOUND] == BS_SUB) { str_cpy(v, "NOT SUB", 8); return; }   /* (SUB has no filter to open) */
    uint32_t k = sw_kv[i], eng = knob[K_ENGINE];
    const char *n = 0;
    if (i < K_COUNT && sw_spare(i)) { v[0] = 0; return; }   /* (an empty place: nothing) */
    switch (i) {
    case K_ROUTE: n = ROUTE_NAME[k]; break;
    case K_FD_SLOT: fmt_int(v, (int32_t)k + 1); return;
    case K_MO_CLOCK: n = k ? "ON" : "OFF"; break;
    case K_MO_CHORDS: if (k == MO_OFF) n = "OFF"; else { mo_to_text(v, k - 1u, ""); return; } break;
    case K_MO_CH: case K_MP_BCH: case K_MP_PCH: fmt_int(v, (int32_t)k + 1); return;
    case K_LV_BASS: case K_LV_PAD: case K_LV_DRUM: case K_LV_CHORD:
        if (!k) n = "OFF";
        else if (k >= LN_AUTO) { str_cpy(v, "AUTO ", 6); fmt_int(v + 5, (int32_t)mo_auto_cc[i - K_LV_BASS]); return; }   /* ("AUTO 95") */
        else { str_cpy(v, "CC ", 4); fmt_int(v + 3, (int32_t)k); return; }
        break;
    case K_CW_OUT1: case K_CW_OUT2: case K_CW_OUT3: case K_CW_OUT4: n = CW_NAME[k % CW_N]; break;
    case K_CW_IN1: case K_CW_IN2: n = k ? fd_name(k - 1u) : "OFF"; break;
    case K_CW_JF: case K_CW_WS: n = CI_NAME[k % CI_N]; break;
    case K_LN_KCH: case K_LN_SCH: case K_LN_HCH: case K_LN_PCH: fmt_int(v, (int32_t)k + 1); return;
    case K_LN_KNT: case K_LN_SNT: case K_LN_HNT: case K_LN_PNT:
        if (k >= LN_AUTO) { str_cpy(v, "AUTO ", 6); fmt_int(v + 5, (int32_t)mo_auto_nt); return; }   /* ("AUTO 36") */
        fmt_int(v, (int32_t)k); return;   /* (the note's number: makers name octaves differently) */
    case K_MP_BASS: case K_MP_PAD: case K_MD_DRUMS:
        if (k == MP_SW) n = "LOCAL"; else if (k == MP_MIDI) n = "ALL"; else { mo_to_text(v, mp_dev(k), k >= MP_BOTH ? "+" : ""); return; } break;
    case K_MD_LANES:
        if (k >= ML_OWN) str_cpy(v, "OWN", 4);          /* (LANE 2's channels) */
        else if (k < ML_LANES) { str_cpy(v, "GM ", 4); fmt_int(v + 3, (int32_t)k + 1); }    /* (short: "GM 10", "10-13" fit a corner) */
        else { fmt_int(v, (int32_t)(k - ML_LANES) + 1); str_cpy(v + str_len(v), "-", 2); fmt_int(v + str_len(v), (int32_t)(k - ML_LANES) + 4); }
        return;
    case K_FD_CC: if (k > 127u) n = "OFF"; else { str_cpy(v, "CC ", 4); fmt_int(v + 3, (int32_t)k); return; } break;
    case K_FD_TGT: n = fd_name(k); break;
    case K_FD_IN:
        if (!fd_n) n = "-";
        else { fmt_int(v, (int32_t)(fd_last >> 8)); str_cpy(v + str_len(v), ":", 2); fmt_int(v + str_len(v), (int32_t)(fd_last & 127u)); return; }
        break;
    case K_PR_MODE: n = PX_NAME[k < PX_MODES ? k : 0u]; break;
    case K_PR_SLOT:                                     /* (used or empty: on the label); the one loaded: LOADED, or EDITED since */
        if (k >= PR_SLOTS) { v[0] = (char)('A' + k - PR_SLOTS); v[1] = 0; } else fmt_int(v, (int32_t)k + 1);
#if !WAX_B                                              /* (the B side: on the slot's own line, wb_list; the box holds a number) */
        str_cpy(v + str_len(v), pr_slot_state(k), 8);
#endif
        return;
    case K_PR_LOAD: case K_PR_SAVE: {
        uint32_t m = pr_msg && fm1_ms - pr_msg_ms < pr_msg_len() ? pr_msg : PM_NONE;
        if (i == K_PR_LOAD) n = m == PM_ATBAR ? "AT BAR" : m == PM_SAVEDV ? "SAVED" : m == PM_EDITED ? "EDITED" : m == PM_LOADED ? "LOADED" : m == PM_INIT ? "INIT" : m == PM_NOLOAD ? "FAILED" : knob[K_PR_SLOT] >= PR_SLOTS || pr_used >> knob[K_PR_SLOT] & 1u ? "TURN >" : "EMPTY";
        else if (knob[K_PR_SLOT] >= PR_SLOTS) n = "LOCKED";   /* (a built-in sound: not written) */
        else n = m == PM_SURE || m == PM_ALIEN ? "SURE?" : m == PM_SAVED || m == PM_OURS ? "SAVED" : m == PM_FAILED ? "FAILED" : m == PM_LATER || pr_pend == (int32_t)knob[K_PR_SLOT] ? "ON STOP" : "TURN >";
        break;
    }
    case K_PR_START: n = k == 2u ? "RESUME" : k ? "LAST" : "INIT"; break;
    case K_LP_BARS: n = LP_BARS_NAME[k % 3u]; break;
    case K_LP_QUANT: n = LP_Q_NAME[k % 3u]; break;
    case K_LP_CLEAR: if (fm1_ms - lp_ask_ms < 1500u) n = "SURE?"; else if (!lp_count()) n = "EMPTY";
                     else { fmt_int(v, (int32_t)lp_count()); str_cpy(v + str_len(v), " HITS", 6); return; } break;
    case K_ST_STEP: fmt_int(v, (int32_t)(k / 16u) + 1); str_cpy(v + str_len(v), ":", 2); fmt_int(v + str_len(v), (int32_t)(k % 16u) + 1); return;
    case K_ST_ROOT: if (!k) n = "-"; else { str_cpy(v, NOTE_NAME[(k + 35u) % 12u], 3); fmt_int(v + str_len(v), (int32_t)((k + 35u) / 12u) - 1); return; } break;
    case K_ST_LEN: {                                    /* in 16ths, as a fraction of the bar */
        uint32_t a = k + 1u, b = 16u;
        while (!(a & 1u) && b > 1u) { a >>= 1; b >>= 1; }
        if (b == 1u) { fmt_int(v, (int32_t)a); str_cpy(v + str_len(v), " BAR", 5); return; }
        fmt_int(v, (int32_t)a); str_cpy(v + str_len(v), "/", 2); fmt_int(v + str_len(v), (int32_t)b); return;
    }
    case K_DR_BANK: n = DR_BANK_NAME[k & 3u]; break;
    case K_DR_THROW: n = TH_NAME[k < TH_COUNT ? k : TH_STAB]; break;
    case K_EU_HATS: case K_EU_PERC:                     /* 0: the map's; else hits in the bar */
        if (!k) n = "MAP"; else { fmt_int(v, (int32_t)k); str_cpy(v + str_len(v), "/16", 4); return; }
        break;
    case K_DR_FILL: if (!k) n = "OFF"; break;
    case K_BS_PHRASE: n = k == 0u ? "1 BAR" : k == 1u ? "2 BARS" : "4 BARS"; break;
    case K_BS_MOVE: if (!k) n = "1 NOTE"; break;
    case K_PD_SOUND: n = k == PS_STRINGS ? "STRINGS" : k == PS_GLASS ? "GLASS" : "SAW"; break;
    case K_PD_PLAY: { static const char *const PN[PP_N] = {"HOLD", "PULSE", "ARP UP", "ARP DN", "ARP RND"}; n = PN[k < PP_N ? k : 0u]; } break;
    case K_PD_PRATE: case K_PD_RATE2: n = PP_RATE_NAME[k < PP_RATES ? k : 0u]; break;
    case K_PD_WHEN: { static const char *const WN[PW_N] = {"OFF", "BEAT 4", "BT 3-4", "BT 1-2"}; n = WN[k < PW_N ? k : 0u]; } break;
    case K_PD_EVERY: n = k == 0u ? "1 BAR" : k == 1u ? "2 BARS" : "4 BARS"; break;
    case K_BS_SOUND: n = k == BS_PLUCK ? "PLUCK" : k == BS_ACID ? "ACID" : "SUB"; break;
    case K_BS_GEN: n = k == BG_EUCLID ? "EUCLID" : k == BG_DRIFT ? "DRIFT" : "WANDER"; break;
    case K_BS_DECAY: fmt_secs(v, 0.001f * bs_decay_ms(sw_kf[i])); return;
    case K_BS_GRID: n = k == 0u ? "1/16" : k == 1u ? "1/8" : "1/4"; break;
    case K_BS_LEN: if (k >= 20u) n = "LEGATO"; break;
    case K_BS_OCT: n = k == 0u ? "-1" : k == 2u ? "+1" : "0"; break;
    case K_BS_FOLLOW: n = k == BS_PEDAL ? "PEDAL" : k == BS_BAR ? "BAR" : "ROOT"; break;
    case K_BS_PEDAL: { static const char *const PN[13] = {"KEY", "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"}   /* (spelt as KEY spells them) */; n = PN[k > 12u ? 12u : k]; } break;        /* (0: the root alone; then %) */
    case K_BS_MODE: n = fm1_ms - bt_ask_ms < 1500u ? "CLEAR?" : fm1_ms - bt_cleared_ms < 1500u ? "CLEARED" : k == BM_STEPS ? "STEPS" : k > BM_STEPS ? "CLEAR" : "GEN"; break;
    case K_PD_NOTES: fmt_int(v, (int32_t)k + 1); str_cpy(v + str_len(v), k ? " NOTES" : " NOTE", 7); return;
    case K_BT_STEP: fmt_int(v, (int32_t)(k / 32u) + 1); str_cpy(v + str_len(v), ":", 2); fmt_int(v + str_len(v), (int32_t)(k % 32u / 2u) + 1);
        if (k & 1u) str_cpy(v + str_len(v), "+", 2);    /* (the 32nd after the 16th: 1:3+) */
        return;
    case K_BT_NOTE: if (!k) n = "-"; else {                 /* the note it plays now: from the bass's root, as it follows the chord */
        int nt = bs_note_of(0) + (int)k - BT_ROOT + 12 * ((int)(sw_kv[K_BS_OCT] > 2u ? 2u : sw_kv[K_BS_OCT]) - 1);
        nt = nt < 12 ? 12 : nt;
        str_cpy(v, NOTE_NAME[nt % 12], 3); fmt_int(v + str_len(v), nt / 12 - 1); return;
    } break;
    case K_BT_LEN: fmt_int(v, (int32_t)k + 1); str_cpy(v + str_len(v), "/16", 4); return;
    case K_BT_FEEL: { static const char *const FN[4] = {"PLAIN", "ACCENT", "SLIDE", "BOTH"}; n = FN[k & 3u]; } break;
    case K_BS_LEVEL: case K_PD_LEVEL: case K_MX_STAB: case K_MX_DRUM: if (!k) { n = "OFF"; break; } fmt_int(v, (int32_t)k); return;
    case K_CW_JFOCT: case K_CW_WSOCT:
    case K_PD_OCT: { static const char *const PO[5] = {"-2", "-1", "0", "+1", "+2"}; n = PO[k > 4u ? 4u : k]; } break;
    case K_PD_PITCH: n = PD_INT_NAME[k < PD_INTS ? k : PD_INT0]; break;   /* (a fifth, fourth or third either way, or none) */
    case K_PD_RATE: { static const char *const PR[PD_RATES] = {"1 BAR", "2 BARS", "4 BARS", "8 BARS"}; n = PR[k < PD_RATES ? k : 1u]; } break;
    case K_PD_EVOLVE: if (k && !(sw_turned == K_PD_EVOLVE + 1u && fm1_ms - sw_turned_ms < 1500u)) { ev_name(v); return; }   /* (the pad's chord; turned: how much) */
        if (!k) { n = "OFF"; break; } fmt_int(v, (int32_t)k); return;
    case K_PD_EPHRASE: n = k == 0u ? "4 BARS" : k >= 2u ? "16 BARS" : "8 BARS"; break;
    case K_PD_GLIDE: if (!k) n = "FAST"; else { fmt_secs(v, pd_glide_s(k)); return; } break;
    case K_PD_SPREAD: if (k == 0u) n = "MONO"; else { fmt_int(v, (int32_t)k); return; } break;
    case K_PD_SWELL: fmt_secs(v, pd_swell_s(k)); return;
    case K_IN_CUT: if (!k) { n = "OFF"; break; } sw_hz(v, sw_in_cut_hz(k)); return;
    case K_SNARE: n = SN_NAME[k < SN_TYPES ? k : SN_RIM]; break;
    case K_KICK: n = KK_NAME[k < KK_TYPES ? k : KK_DUB]; break;
    case K_KK_TUNE:                                     /* OFF, KEY-12 .. KEY .. KEY+12 */
        if (!k) { n = "OFF"; break; }
        str_cpy(v, k > KT_KEY ? "KEY+" : "KEY", 5);
        if (k != KT_KEY) fmt_int(v + str_len(v), (int32_t)k - (int32_t)KT_KEY);
        return;
    case K_PERC: n = PC_NAME[k < PC_TYPES ? k : PC_WOOD]; break;
    case K_SN_TUNE: case K_PC_TUNE:                     /* semitones, 0 as made */
        if (k > 12u) v[0] = '+', fmt_int(v + 1, (int32_t)k - 12); else fmt_int(v, (int32_t)k - 12); return;
    case K_HATS: case K_HAT_DEC:                        /* TIGHT .. DEEP, SHORT .. LONG, 0 as made */
        if (k > 10u) v[0] = '+', fmt_int(v + 1, (int32_t)k - 10); else fmt_int(v, (int32_t)k - 10); return;
    case K_TRANSPOSE: if (k > 12u) v[0] = '+', fmt_int(v + 1, (int32_t)k - 12); else fmt_int(v, (int32_t)k - 12); return;
    case K_KMODE: n = k ? "NOTES" : "CHORDS"; break;
    case K_GLIDE: fmt_secs(v, E.chord.p.glide); return;
    case K_CHOKE: n = k ? "ON" : "OFF"; break;
    case K_LP_SHIFT: if (k > 12u) v[0] = '+', fmt_int(v + 1, (int32_t)k - 12); else fmt_int(v, (int32_t)k - 12); return;
    case K_TEMPO: fmt_int(v, (int32_t)k + 40); str_cpy(v + str_len(v), " BPM", 5); return;
    case K_PATTERN: n = PAT_NAME[k < PATTERNS ? k : 0u]; break;
    case K_SWING: fmt_int(v, 50 + 2 * (int32_t)k); str_cpy(v + str_len(v), "%", 2); return;
    case K_GATE: n = (knob[K_PATTERN] == PAT_ONE ? GATE_ONE_NAME : GATE_NAME)[k & 3u]; break;
    case K_LINE: v[0] = (char)('A' + (k & 3u)); v[1] = 0; return;
    case K_LSYNC: n = k == LS_A ? "LINE A" : k ? "SYNCED" : "FREE"; break;
    case K_LREV:
        n = k == 7u ? "BURN+P" : k == 6u ? "HOLD+P" : k == 5u ? "BURN+R" : k == 4u ? "BURN" : k == 3u ? "HOLD+R" : k == 2u ? "HOLD" : k ? "REVERSE" : "NORMAL"; break;
    case K_LON_A: case K_LON_B: case K_LON_C: case K_LON_D: n = k ? "ON" : "OFF"; break;
    case K_LTIME: ln_text(knob[K_LINE] & 3u, v); return;
    case K_FB_FILTER: n = FB_FILTER_NAME[k]; break;
    case K_CHARACTER: n = CHARACTER_NAME[k]; break;
    case K_CHORD: n = CHORD_NAME[k]; break;
    case K_ENGINE: n = ENGINE_NAME[k]; break;
    case K_SPREAD: n = SPREAD_NAME[k]; break;
    case K_SCALE: n = SCALE_NAME[k]; break;
    case K_KEY: n = NOTE_NAME[k % 12u]; break;
    case K_NOTES: fmt_int(v, (int32_t)k + 1); return;
    case K_STACK: n = STACK_NAME[k]; break;
    case K_AN_MODE: n = AN_TIME_NAME[k % AN_TIMES]; break;
    case K_AN_SPACE: fmt_int(v, (int32_t)k + 1); str_cpy(v + str_len(v), " X", 3); return;
    case K_AN_VARY: n = AN_CHANGE_NAME[k % AN_CHANGES]; break;
    case K_FTYPE: n = FTYPE_NAME[k]; break;
    case K_LFO_DEST: case K_L2_DEST: case K_L3_DEST: n = eng == ENG_WAVE && k == LD_INDEX ? "WT POS" : LFO_DEST_NAME[k]; break;   /* (WAVE: INDEX moves POSITION) */
    case K_LFO_SHAPE: case K_L2_SHAPE: case K_L3_SHAPE: n = LFO_SHAPE_NAME[k % 3u]; break;
    case K_ECHO_TONE: sw_hz(v, E.delay.p.cutoff); return;
    case K_CUTOFF: sw_hz(v, E.chord.p.cutoff); return;
    case K_INVERSION: fmt_int(v, (int32_t)k); return;
    case K_ENV_AMT: {
        uint32_t c = (uint32_t)(sw_kf[i] * 10.0f + 0.5f);   /* hundredths of an octave: tenths (a knob step), hundredths only with FINE */
        fmt_int(v, (int32_t)(c / 100u)); str_cpy(v + str_len(v), ".", 2);
        fmt_int(v + str_len(v), (int32_t)(c % 100u / 10u));
        if (c % 10u) fmt_int(v + str_len(v), (int32_t)(c % 10u));
        str_cpy(v + str_len(v), " OCT", 5); return;
    }
    case K_SUSTAIN: if (eng == ENG_RESON) n = "-"; break;
    case K_FATTACK: case K_FDECAY: case K_FRELEASE: {   /* (the filter's envelope runs on every engine) */
        fmt_secs(v, sw_time(sw_kf[i])); return;
    }
    case K_ATTACK: case K_DECAY: case K_RELEASE: {
        if (eng == ENG_RESON && i != K_ATTACK) { n = "-"; break; }   /* (it rings by itself: RING) */
        fmt_secs(v, sw_time(sw_kf[i])); return;
    }
    case K_REV_DECAY: fmt_secs(v, E.reverb.p.decay); return;   /* (was whole seconds: several clicks looked the same, Theo 2026-12-20) */
    case K_LFO_RATE: case K_L2_RATE: case K_L3_RATE: {
        if (k > SW_LFO_FREE) { str_cpy(v, LFO_SYNC_NAME[k - SW_LFO_FREE - 1u], 8); return; }
        uint32_t c = (uint32_t)((i == K_L3_RATE ? E.chord.p.lfo3_rate : i == K_L2_RATE ? E.chord.p.lfo2_rate : E.chord.p.lfo_rate) * 100.0f + 0.5f);
        if (c >= 1000u) { c = (c + 5u) / 10u; fmt_int(v, (int32_t)(c / 10u)); str_cpy(v + str_len(v), ".", 2); fmt_int(v + str_len(v), (int32_t)(c % 10u)); }
        else {                                          /* (tenths from 10 Hz: "10.2 HZ" keeps the dial's large type) */
            fmt_int(v, (int32_t)(c / 100u)); str_cpy(v + str_len(v), ".", 2);
            if (c % 100u < 10u) str_cpy(v + str_len(v), "0", 2);
            fmt_int(v + str_len(v), (int32_t)(c % 100u));
        }
        str_cpy(v + str_len(v), " HZ", 4); return;
    }
    case K_V1: if (eng == ENG_VA) n = WAVE_NAME[k]; else if (eng == ENG_FM) n = FM_RATIO_NAME[k & 7u]; else if (eng == ENG_PHASE) n = PD_NAME[k % PD_TYPES]; else if (eng == ENG_WAVE) n = WT_NAME[k % WT_TABLES];
        else if (eng == ENG_RESON && k % 10u == 0u && !knob_f[K_V1]) n = MAT_NAME[k / 10u & 3u]; break;
    case K_V2: if (eng == ENG_VA) { fmt_int(v, (int32_t)(sw_kf[i] + 0.5f)); str_cpy(v + str_len(v), " CT", 4); return; } break;
    case K_V4: if (eng == ENG_PHASE || eng == ENG_WAVE) { fmt_int(v, (int32_t)(sw_kf[i] + 0.5f)); str_cpy(v + str_len(v), " CT", 4); return; } break;
    case K_V3: if (eng == ENG_FM || eng == ENG_PHASE) { fmt_secs(v, E.chord.p.idecay); return; }
        if (eng == ENG_RESON) { uint32_t t = (uint32_t)(E.chord.p.ring * 10.0f + 0.5f); fmt_int(v, (int32_t)(t / 10u)); str_cpy(v + str_len(v), ".", 2); fmt_int(v + str_len(v), (int32_t)(t % 10u)); str_cpy(v + str_len(v), " S", 3); return; } break;
    default: break;
    }
    if (n) { str_cpy(v, n, 10); return; }
    if (sw_is_fine(i)) {                                /* FINE's eighths show as tenths of a % */
        uint32_t c = (uint32_t)(sw_kf[i] * 1000.0f / (float)(K_MAX[i] ? K_MAX[i] : 1u) + 0.5f);
        fmt_int(v, (int32_t)(c / 10u));
        if (c % 10u) { str_cpy(v + str_len(v), ".", 2); fmt_int(v + str_len(v), (int32_t)(c % 10u)); }
    } else fmt_int(v, (int32_t)(k * 100u / (K_MAX[i] ? K_MAX[i] : 1u)));
    str_cpy(v + str_len(v), "%", 2);
}
static const char *sw_knob_name(uint32_t i)
{
    if (i == K_LTIME && ln_mode == LM_SPEED) return "SPEED";
    if (i == K_LREV) return "HOLD/REV";
    return i >= K_V1 && i <= K_V4 ? V_NAME[knob[K_ENGINE]][i - K_V1] : K_NAME[i];
}
static const char *sw_knob_short(uint32_t i)            /* a knob's four letters (the dials' labels) */
{
    if (i == K_LTIME && ln_mode == LM_SPEED) return "SPD";
    if (i == K_LREV) return "H/R";
    return i >= K_V1 && i <= K_V4 ? V_SHORT[knob[K_ENGINE]][i - K_V1] : K_SHORT[i];
}
static const char *fd_name(uint32_t t)                  /* what a FADERS link sets: a setting's letters, or a key's action */
{
    return t < K_FD_SLOT ? sw_knob_short(t) : FD_ACT[(t - K_FD_SLOT) % FD_ACTS];
}
static void sw_knob_text(uint32_t i, char *v)           /* "FEEDBACK 60%" */
{
    str_cpy(v, sw_knob_name(i), 12);
    str_cpy(v + str_len(v), " ", 2);
    sw_val_text(i, v + str_len(v));
}
static void sw_panel_cell(char *line, uint32_t at, uint32_t i, int mark)   /* "NAME     VALUE" in 19 places from at */
{
    char v[16];
    uint32_t n;
    const char *nm = sw_knob_name(i);
    for (n = 0; n < 19u; n++) line[at + n] = ' ';
    if (mark) line[at] = '>';
    for (n = 0; nm[n] && n < 10u; n++) line[at + 1u + n] = nm[n];
    sw_val_text(i, v);
    for (n = 0; v[n] && n < 8u; n++) line[at + 11u + n] = v[n];
    line[at + 19u] = 0;
}
static void sw_dial(uint32_t j, float f)               /* a dial's stroke: 0 .. 1 of the way round (record.c) */
{
    REC.k_f[j] = (uint8_t)(250.0f * (f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f) + 0.5f);
}
static float sw_frac(uint32_t k)                       /* how far round a setting's dial is. PLACE: once round for the bars there are, 1, 2
                                                         * or 4, its last 16th all the way (Theo 2026-12-31; it was four bars' always) */
{
    float top = (float)K_MAX[k];
    if (k == K_ST_STEP) top = (float)(lp_places() - 1u);
    else if (k == K_BT_STEP) top = (float)(bt_places() - 2u);   /* (32nds: the last 16th's) */
    return top > 0.0f ? sw_kf[k] / top : 0.0f;          /* (sw_dial keeps it to 1) */
}
static void sw_tabs(uint32_t pg)                        /* the foot: the pages of the button that has this one */
{
    uint32_t b, n = 0;
    REC.k_tab_n = 0; REC.k_tab_on = 0;
    for (b = 0; b < PB_COUNT && !REC.k_tab_n; b++)       /* the first button with this page: its pages */
        if (pb_at(b, pg))
        {   uint32_t all = 0, at = 0, top;                  /* past seven (GLO's ten): the seven round this one */
            while (all < PB_MAX && PB_LIST[b][all] != 0xFF) { if (PB_LIST[b][all] == pg) at = all; all++; }
            top = all <= 7u || at < 3u ? 0u : at + 4u > all ? all - 7u : at - 3u;
            for (n = 0; n < 7u && top + n < all; n++) {
                str_cpy(REC.k_tabs[n], PAGE_NAME[PB_LIST[b][top + n]], 9);
                if (top + n == at) REC.k_tab_on = (uint8_t)n;
                REC.k_tab_n = (uint8_t)(n + 1u);
            }
        }
    if (!REC.k_tab_n) { str_cpy(REC.k_tabs[0], PAGE_NAME[pg], 8); REC.k_tab_n = 1; }   /* PRESETS: SAVE's alone */
}
static void sw_pct(char *v, int32_t p)                  /* +60% */
{
    v[0] = p < 0 ? '-' : '+';
    fmt_int(v + 1, p < 0 ? -p : p);
}
/* the setup pages' list, on the label grown over the inner grooves (record.c): PERFORM the macro's four moves, FADERS and
 * PRESETS the four slots round the chosen one */
#define PB_LIST_MS 200u                         /* a page button held this long: its pages on the label (was 350) */
static uint32_t pb_down, pb_list, pb_help;             /* a page button held (+ 1); its pages on the label; the knob helped with + 1 */
static uint32_t oc_used;                                /* OCT+ held and a knob turned: help, not an octave up */
static uint32_t od_used;                                /* OCT- held and a knob turned (FINE), or with SAVE (UNDO): not an octave down */
static uint32_t sv_card;                                /* SAVE held, nothing else yet: what it does with the other controls */
#include "help.c"
static int sw_is_setup(uint32_t pg) { return pg == PG_PERFORM || pg == PG_FADERS || pg == PG_PRESETS || pg == PG_TIME; }
static void sw_list_label(void)                         /* a page button held: its pages, SELECT picks (five lines, no title) */
{
    uint32_t j, n = 0, at = pb_at(pb_down - 1u, sw_page), top;
    while (n < PB_MAX && PB_LIST[pb_down - 1u][n] != 0xFF) n++;
    at = at ? at - 1u : 0u;
    top = n <= 5u || at < 2u ? 0u : at + 3u > n ? n - 5u : at - 2u;   /* (seven, FX's: the lit one in the middle) */
    REC.b_title[0] = 0;
    for (j = 0; j < 5u; j++) str_cpy(REC.b_line[j], top + j < n ? PAGE_NAME[PB_LIST[pb_down - 1u][top + j]] : "", 12);
    REC.b_sel = (uint8_t)(at - top);
    str_cpy(REC.b_foot, "KNOBS: PAGE", 16);
}
#include "mon.c"
static uint8_t ab_mon;                                  /* ABOUT: MONITOR shows (KNOB 1: the words, USB HOST's scan while it is on, this, the code) */
static int32_t ab_view;                                 /* ABOUT: KNOB 1 turned: -1 the maker's mark, 0 the words, 1 the manual's code,
                                                         * then 2 .. 11 the ten ox-herding pictures (an easter egg: past the manual's code, KNOB 1
                                                         * still right; all ten, always: Theo 2026-12-19; the guide doesn't say) */
static uint8_t ox_buf[MARK_ABOUT_N * ((MARK_ABOUT_N + 7) / 8)] REC_POOL;   /* a picture unpacked (pool, not .bss: that is full) */
static int32_t ox_have = -1;
static uint32_t ox_unpack(uint32_t i)                   /* picture i (0 ..) into ox_buf; its packed bytes used */
{
    const uint8_t *p = OX_PICS + OX_AT[i], *end = OX_PICS + OX_AT[i + 1];
    uint32_t n = 0;
    while (p < end && n < sizeof ox_buf) {
        uint32_t c = *p++;
        if (c < 128u) { uint32_t k = c + 1u; while (k-- && p < end && n < sizeof ox_buf) ox_buf[n++] = *p++; }   /* c + 1 as they are */
        else { uint32_t k = 257u - c; uint8_t v = p < end ? *p++ : 0u; while (k-- && n < sizeof ox_buf) ox_buf[n++] = v; }
    }
    ox_have = (int32_t)i;
    return n;
}
#if MELODEE_USB_HOST
/* ABOUT, KNOB 1 right of the words while USB HOST is on: what the port found, the devices by name, then the platform's scan port by port
 * (usb_host.c uh_diag_line, as Tessera's ABOUT). KNOB 2 scrolls */
static int uh_diag_line(uint32_t i, char *b);
static uint8_t ab_usb, ab_top;
static int ab_usb_line(uint32_t i, char *b)             /* line i (24 letters); 0: past the last */
{
    uint32_t s, n = 0;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr && i == n++) { b[0] = (char)('0' + n); b[1] = ' '; str_cpy(b + 2, uh_d[s].name[0] ? uh_d[s].name : "DEVICE", 14); return 1; }
    if (!n && i == n++) { str_cpy(b, uh_dg.root ? "NO MIDI DEVICE" : "NOTHING FOUND", 20); return 1; }
    return uh_diag_line(i - n, b);
}
static uint32_t ab_usb_lines(void) { char b[25]; uint32_t n = 0; while (n < 48u && ab_usb_line(n, b)) n++; return n; }
static void ab_usb_turn(int32_t st, uint32_t rows)      /* KNOB 2 */
{
    const uint32_t n = ab_usb_lines(), top = n > rows ? n - rows : 0u;
    if (st > 0 && ab_top < top) ab_top++; else if (st < 0 && ab_top) ab_top--;
    if (ab_top > top) ab_top = (uint8_t)top;
}
static void ab_usb_card(void)
{
    static const uint8_t W[HELP_LINES] = {15, 16, 17, 17, 16, 15, 13};
#if WAX_B
    const uint32_t disc = 0;
#else
    const uint32_t disc = 1;                            /* (on the disc the port's status is left out: it is narrow there) */
#endif
    char b[25];
    uint32_t i, j, n = ab_usb_lines();
    ab_usb_turn(0, HELP_LINES);
    str_cpy(REC.h_title, "USB HOST", sizeof REC.h_title);
    for (i = 0; i < HELP_LINES; i++) {
        b[0] = 0;
        if (!ab_usb_line(ab_top + i, b)) b[0] = 0;
        if (disc && b[0] == 'D' && b[3] == 'C') for (j = 3; (b[j] = b[j + 3u]) != 0; j++) {}   /* (DEVCTL: DEV) */
        if (disc && b[0] == 'P' && b[2] == ' ') for (j = 3; (b[j] = b[j + 5u]) != 0; j++) {}
        str_cpy(REC.h_line[i], b, disc ? W[i] + 1u : sizeof REC.h_line[i]);
    }
    str_cpy(REC.h_foot, n > HELP_LINES ? "KNOB 2: MORE" : "MONITOR >", sizeof REC.h_foot);
}
#else
enum { ab_usb = 0 };
static void ab_usb_turn(int32_t st, uint32_t rows) { (void)st; (void)rows; }
#endif
static int ab_step(int32_t st)                           /* KNOB 1 between those four; 0: past them, or not on one */
{
    uint32_t at = ab_mon ? 2u : ab_usb ? 1u : !ab_view ? 0u : ab_view == 1 ? 3u : 9u;
    if (at > 3u || (st < 0 ? !at : at == 3u)) return 0;
    at = st > 0 ? at + 1u : at - 1u;
#if MELODEE_USB_HOST
    if (at == 1u && !uh.on) at = st > 0 ? 2u : 0u;
    ab_usb = at == 1u; if (ab_usb) ab_top = 0;
#else
    if (at == 1u) at = st > 0 ? 2u : 0u;
#endif
    ab_mon = at == 2u; ab_view = at == 3u;
    return 1;
}
static void ab_mon_card(void)                           /* what came and went last */
{
    char b[24];
    str_cpy(REC.h_title, "MONITOR", sizeof REC.h_title);
    str_cpy(REC.h_line[0], "MIDI IN", 21); str_cpy(REC.h_line[1], mon_says(b, mon_min), 21);
    str_cpy(REC.h_line[2], "MIDI OUT", 21); str_cpy(REC.h_line[3], mon_says(b, mon_mout), 21);
    str_cpy(REC.h_line[4], "TO, FROM CROW", 21);
#if !WAX_B                                              /* (the disc is narrow there: "output[1].volts=0.58" as "out1.volts=0.58") */
    if (mon_out[0] == 'o' && mon_out[3] == 'p' && mon_out[6] == '[') { str_cpy(b, "out", 4); b[3] = mon_out[7]; str_cpy(b + 4, mon_out + 9, 12); str_cpy(REC.h_line[5], b, 16); }
    else str_cpy(REC.h_line[5], mon_out[0] ? mon_out : "-", 16);
    str_cpy(REC.h_line[6], mon_in[0] ? mon_in : "-", 14);
#else
    str_cpy(REC.h_line[5], mon_out[0] ? mon_out : "-", 21); str_cpy(REC.h_line[6], mon_in[0] ? mon_in : "-", 21);
#endif
    str_cpy(REC.h_foot, "MANUAL >", sizeof REC.h_foot);
}
static void sw_about(void)                              /* the name, the build, the load, who made it; or the code */
{
    char t[128];
    REC.h_pic = 0; REC.h_name = (uint8_t)(ab_view > 1);
    if (ab_view > 1) {                                  /* an ox-herding picture: its number and name under it */
        uint32_t i = (uint32_t)ab_view - 2u;
        if (i != 5u) { if (ox_have != (int32_t)i) (void)ox_unpack(i); REC.h_pic = ox_buf; }   /* (the sixth: the mark) */
        REC.h_title[0] = 0;
        fmt_int(REC.h_foot, (int32_t)i + 1);
        str_cpy(REC.h_foot + str_len(REC.h_foot), " ", 2);
        str_cpy(REC.h_foot + str_len(REC.h_foot), OX_NAME[i], sizeof REC.h_foot - str_len(REC.h_foot));
        return;
    }
#if MELODEE_USB_HOST
    if (!uh.on) ab_usb = 0;
    if (ab_usb && !ab_view) { ab_usb_card(); return; }
#endif
    if (ab_mon && !ab_view) { ab_mon_card(); return; }
    if (ab_view > 0) {
        str_cpy(REC.h_title, "MANUAL", sizeof REC.h_title);
        str_cpy(REC.h_foot, "KNOB 1: BACK", sizeof REC.h_foot);
        return;
    }
    if (ab_view < 0) {                                  /* the maker's mark: the herdboy riding the ox home */
        REC.h_title[0] = 0;
        str_cpy(REC.h_foot, "KNOB 1: BACK", sizeof REC.h_foot);
        return;
    }
    str_cpy(REC.h_title, "SOFT WAX", sizeof REC.h_title);
#if WAX_B
    str_cpy(t, SW_BUILD "\nLOAD ", sizeof t);
#else
    str_cpy(t, "FIRST PRESSING\n" SW_BUILD "\nLOAD ", sizeof t);
#endif
    fmt_int(t + str_len(t), (int32_t)(sw_cpu_peak_q8 * 100u >> 8));
    str_cpy(t + str_len(t), sw_cores == 2u ? "% 2 CORES" : "% 1 CORE", 12);
#if !WAX_B
    if (sw_batt >= 0) str_cpy(t + str_len(t), "\nBY THEO DAINIS ON\nTESSERA, MELODEE", 40);   /* (one line fewer: the card holds seven) */
#endif
    if (sw_batt >= 0) { str_cpy(t + str_len(t), sw_batt > 3 ? "\nON USB POWER" : "\nBATTERY ", 16); if (sw_batt < 4) str_cpy(t + str_len(t), BATT_NAME[sw_batt], 8); }
#if !WAX_B
    if (sw_batt >= 0) str_cpy(t + str_len(t), "\nGPL-3.0", 9); else
#endif
    str_cpy(t + str_len(t), "\nBY THEO DAINIS\nBUILT ON TESSERA\nAND MELODEE\nGPL-3.0", 56);
    help_wrap(t);
#if MELODEE_USB_HOST
    if (uh.on) { str_cpy(REC.h_foot, "< MARK  HOST >", sizeof REC.h_foot); return; }
#endif
    str_cpy(REC.h_foot, "< MARK  MONITOR >", sizeof REC.h_foot);   /* (KNOB 1 either way; short enough for the foot) */
}
#include "sounds.c"
static void sw_big_label(void)
{
    uint32_t j, at = sw_page == PG_FADERS ? knob[K_FD_SLOT] : knob[K_PR_SLOT], all = sw_page == PG_FADERS ? FD_SLOTS : (uint32_t)K_MAX[K_PR_SLOT] + 1u, top;
    if (sw_page == PG_PERFORM) {
        str_cpy(REC.b_title, MACRO_NAME[mc_edit_key], 8);
        for (j = 0; j < 4u; j++) {
            str_cpy(REC.b_line[j], sw_knob_short(mc_dest[mc_edit_key][j]), 6);
            str_cpy(REC.b_line[j] + str_len(REC.b_line[j]), " ", 2);
            sw_pct(REC.b_line[j] + str_len(REC.b_line[j]), mc_depth[mc_edit_key][j]);
        }
        REC.b_sel = (uint8_t)mc_edit_slot;
        str_cpy(REC.b_foot, "HOLD KEY + TURN", 16);
        return;
    }
    if (sw_page == PG_TIME) {                           /* the four lines at once: B A 1:2, C HOLD +7 (R: backwards) */
        uint32_t w = 0;
        str_cpy(REC.b_title, "TIME", 8);
        for (j = 0; j < 4u; j++) {
            char t[16], *b = REC.b_line[j];
            uint32_t sp = ln_mode_of(j) == LM_SPEED, n;
            ln_text(j, t);
            n = str_len(t);
            if (sp) t[n - 3u] = 0;                      /* (no room for ST) */
            b[0] = (char)('A' + j); b[1] = ' '; b[2] = 0;
            if (sp && ln_pong[j]) str_cpy(b + 2, ln_burn[j] ? "B+P " : "H+P ", 6);   /* (PING-PONG) */
            else if (sp && ln_burn[j]) str_cpy(b + 2, sw_rev || ln_rev[j] ? "B+R " : "BURN ", 6);
            else if (sp) str_cpy(b + 2, sw_rev || ln_rev[j] ? "H+R " : "HOLD ", 6);
            else if (ln_wants(j)) str_cpy(b + 2, ln_burn[j] ? (sw_rev || ln_rev[j] ? "BR " : "B ") : sw_rev || ln_rev[j] ? "HR " : "H ", 4);     /* (DIGITAL) */
            else if (sw_rev || ln_rev[j]) str_cpy(b + 2, "R ", 3);
            if (ln_waits(j) && ln_wants(j) && (fm1_ms >> 8) & 1u) { uint32_t c; for (c = 2u; b[c] && b[c + 1u]; c++) b[c] = ' '; }   /* (waiting for the beat: HOLD blinks) */
            if (ln_fold[j] && !sp && str_len(b) + n > 10u) { while (t[--n] != '/') {} t[n] = 0; }   /* (its /2: in the corner) */
            str_cpy(b + str_len(b), t, 12u - str_len(b));
            if (str_len(b) > w) w = str_len(b);
        }
        REC.b_line[4][0] = 0;
        for (j = 0; j < 4u; j++)                        /* as wide as each other: the letters one under another */
            while (REC.b_line[j][0] && str_len(REC.b_line[j]) < w) str_cpy(REC.b_line[j] + str_len(REC.b_line[j]), " ", 2);
        REC.b_sel = knob[K_LINE] & 3u;
        str_cpy(REC.b_foot, "HOLD + KNOB 1-4", 16);
        return;
    }
    top = at < 1u ? 0u : at + 3u > all ? all - 4u : at - 1u;
    str_cpy(REC.b_title, PAGE_NAME[sw_page], 8);
    for (j = 0; j < 4u; j++) {
        uint32_t k = top + j;
        if (sw_page == PG_PRESETS && k >= PR_SLOTS) {   /* a built-in sound: its letter and name */
            REC.b_line[j][0] = (char)('A' + k - PR_SLOTS); REC.b_line[j][1] = ' ';
            str_cpy(REC.b_line[j] + 2, SOUNDS[(k - PR_SLOTS) % SOUNDS_N].name, 9);
        } else if (sw_page == PG_PRESETS) {
            fmt_int(REC.b_line[j], (int32_t)k + 1);
            str_cpy(REC.b_line[j] + 1, pr_used >> k & 1u ? " USED" : " EMPTY", 8);
        } else if (fd_cc[k] > 127u) str_cpy(REC.b_line[j], "OFF", 8);
        else {
            fmt_int(REC.b_line[j], fd_cc[k]);
            str_cpy(REC.b_line[j] + str_len(REC.b_line[j]), " ", 2);
            str_cpy(REC.b_line[j] + str_len(REC.b_line[j]), fd_name(fd_tgt[k]), 6);
        }
    }
    REC.b_sel = (uint8_t)(at - top);
    str_cpy(REC.b_foot, sw_page == PG_FADERS ? "CC > SETTING" : SW_BUILD, 16);   /* (PRESETS: which firmware this is) */
}
static uint32_t mc_edit_turned;                         /* PERFORM: the knob last turned + 1 */
static void sw_perform_dials(void)                      /* PERFORM's corners: KEY, KNOB, SETS, DEPTH */
{
    static const char *const L[4] = {"KEY", "KNOB", "SETS", "DPTH"};
    int32_t d = mc_depth[mc_edit_key][mc_edit_slot];
    uint32_t j;
    for (j = 0; j < 4u; j++) { str_cpy(REC.k_label[j], L[j], 8); REC.k_list[j] = j < 3u; }
    str_cpy(REC.k_val[0], MACRO_NAME[mc_edit_key], 8);
    fmt_int(REC.k_val[1], (int32_t)mc_edit_slot + 1);
    str_cpy(REC.k_val[2], sw_knob_short(mc_dest[mc_edit_key][mc_edit_slot]), 8);
    sw_pct(REC.k_val[3], d); str_cpy(REC.k_val[3] + str_len(REC.k_val[3]), "%", 2);
    sw_dial(0, (float)mc_edit_key / (float)(MACROS - 1u)); sw_dial(1, (float)mc_edit_slot / 3.0f);
    sw_dial(2, (float)mc_dest[mc_edit_key][mc_edit_slot] / (float)(K_FD_SLOT - 1u)); sw_dial(3, 0.5f + 0.005f * (float)d);
    REC.k_mark = (uint8_t)mc_edit_turned;
    sw_tabs(PG_PERFORM);
    REC.knobs_on = 1; REC.k_outline = 1;
}
static void sw_corner_dials(void)                       /* the page's four knobs in the corners, its button's tabs */
{
    uint32_t pg = sw_page, k0 = pg * 4u, tk = sw_turned ? sw_turned - 1u : 0xFFFFFFFFu, j;   /* (none: no knob's; 99 was KIT's PERC) */
    if (tk == K_CHORD || tk == K_ENGINE) { if (tk / 4u != pg) k0 = tk & ~3u; }
    else if (sw_turned && sw_turned == sw_cc_turned && tk < K_PR_SLOT && tk / 4u != pg && pg != PG_FADERS && pg < PAGE_PERFORM)
        k0 = tk & ~3u;                                  /* (moved by a CC, on another page: that page's four, it marked, its name at the foot) */
    for (j = 0; j < 4u; j++) {
        uint32_t k = k0 + j;
        char v[16];
        str_cpy(REC.k_label[j], sw_knob_short(k), 8);
        sw_val_text(k, v); v[9] = 0;
        str_cpy(REC.k_val[j], v, 10);                   /* (past seven letters: drawn small, whole) */
        REC.k_list[j] = (uint8_t)sw_is_list(k);
        sw_dial(j, sw_frac(k));
    }
    REC.k_mark = (uint8_t)(tk >= k0 && tk < k0 + 4u ? tk - k0 + 1u : 0u);
    sw_tabs(k0 / 4u);
    const int dig = knob[K_CHARACTER] == DC_DIGITAL;    /* (DIGITAL: a held loop has no speed) */
    if (sp_key) {                                       /* SPEED down: the knobs are A-D's SPEED, wherever it is */
        for (j = 0; j < 4u; j++) {
            int32_t st = ln_st(j);
            char *v = REC.k_val[j];
            REC.k_label[j][0] = (char)('A' + j); REC.k_label[j][1] = 0;
            if (st > 0) { v[0] = '+'; fmt_int(v + 1, st); } else fmt_int(v, st);
            str_cpy(v + str_len(v), " ST", 4);
            REC.k_list[j] = 1;
            if (dig || !ln_wants(j)) str_cpy(v, dig ? "--" : "LIVE", 10);   /* (not held: no speed to set) */
            sw_dial(j, dig || !ln_wants(j) ? 0.0f : ((float)st + 24.0f) * (1.0f / 48.0f));
        }
        REC.k_mark = 0;
        str_cpy(REC.k_tabs[0], "SPEED", 9); str_cpy(REC.k_tabs[1], dig ? "DIGITAL: NONE" : "SELECT: ALL", 14);
        REC.k_tab_n = 2; REC.k_tab_on = 1;
    } else if (hold_key != HK_UP && hk_time && pg == PG_TIME) {   /* OP2 down: the knobs hold A-D, so the corners say so (Theo 2026-12-20) */
        for (j = 0; j < 4u; j++) {
            char *v = REC.k_val[j];
            REC.k_label[j][0] = (char)('A' + j); REC.k_label[j][1] = 0;
            str_cpy(v, ln_waits(j) ? ((fm1_ms >> 8) & 1u ? "" : "WAIT") : ln_wants(j) ? "HELD" : "LIVE", 10);
            REC.k_list[j] = 1;
            sw_dial(j, ln_wants(j) ? 1.0f : 0.0f);
        }
        REC.k_mark = 0;
        str_cpy(REC.k_tabs[0], "TIME", 9); str_cpy(REC.k_tabs[1], "HOLD A-D", 14);
        REC.k_tab_n = 2; REC.k_tab_on = 1;
    } else if (REC.k_mark && !pb_down) {                       /* a knob turned: its whole name at the foot (a page button held: its pages) */
        str_cpy(REC.k_tabs[0], PAGE_NAME[k0 / 4u], 9); str_cpy(REC.k_tabs[1], sw_knob_name(tk), 14);
        REC.k_tab_n = 2; REC.k_tab_on = 1;
    }
#if WAX_B
    wb_page = sp_key || (hold_key != HK_UP && hk_time && pg == PG_TIME) ? PAGES + 9u : k0 / 4u;
#endif
    REC.knobs_on = 1; REC.k_outline = 1;
}
static int pr_away(uint32_t now)                        /* a save or load that waited (ON STOP, AT BAR), done with PRESETS left: a word where you are */
{
    return sw_page != PG_PRESETS && now - pr_msg_ms < 1500u && (pr_msg == PM_SAVED || pr_msg == PM_FAILED || pr_msg == PM_LOADED || pr_msg == PM_NOLOAD || pr_msg == PM_UNKEPT);
}
static int sw_word(uint32_t now)                        /* a word in the record's corner for a moment (UNDO, DICE, INIT, the look ..) */
{
    const uint32_t at[10] = {sw_dark_ms, sw_low_ms, sw_lit_ms, un_shown, km_ms, sw_init_ms, dc_ms, bs_roll_ms, sw_look_ms, sw_ptime_ms};
    uint32_t i;
    for (i = 0; i < 10u; i++) if (at[i] && now - at[i] < 1500u) return 1;
    if (pr_away(now)) return 1;
#if MELODEE_USB_HOST
    if (uh_said_ms && now - uh_said_ms < 2000u) return 1;
#endif
    return REC.purge != 0;
}
#if WAX_B
#include "bside.c"                                      /* the B side's screen, in rec_strip's place */
#endif
static void sw_draw(void)
{
    uint32_t now = fm1_ms, t, y, cpu = sw_cpu_peak_q8 * 100u >> 8;
    static uint32_t boot_ms, boot_done;                 /* the power-on animation: begun at, over */
    static uint32_t seen_page = 0xFFu, seen_list, seen_help;
    static uint32_t key_ms;                             /* sw_turned_ms as a held key last left it (PAGE TIME, below) */
    if (mc_held || sp_key || hold_key != HK_UP) key_ms = sw_turned_ms;   /* (every UI frame: a quick tap seen too) */
    uint32_t moved = sw_page != seen_page || pb_list != seen_list || pb_help != seen_help;   /* a page, the list, a card */
    if (now - sw_frame_ms < (moved ? 8u : 33u)) return; /* about 30 frames a second; a move drawn at once (the next UI frame) */
    seen_page = sw_page; seen_list = pb_list; seen_help = pb_help;
#if WB_STRIPS
    boot_done = 1;                                      /* (the strips: no power-on record, it would be cut in two) */
#endif
    if (!boot_done) {
        if (!boot_ms) boot_ms = now;
        if (now - boot_ms >= (sw_day ? BOOT_FLOOD : BOOT_END) || fm1_in.notes || fm1_in.buttons || sw_turned_ms || sw_groove) boot_done = 1;
        else {
            sw_frame_ms = now;
#if WAX_B
            for (y = 0; y < 240u; y += 120u) { cv_begin(240, 120, T_BG); wb_boot(&REC, cv_px, (int)y, now - boot_ms); cv_blit(0, y); }
            return;
#endif
            for (y = 0; y < 240u; y += 120u) {
                cv_begin(240, 120, SW_PAPER);
                boot_strip(cv_px, (int)y, 120, swap16(SW_BLACK), swap16(SW_PAPER), now - boot_ms);
                if (now - boot_ms < BOOT_FLOOD) rec_strip_text(cv_px, (int)y, 120, 4, 229, SW_BUILD, swap16(SW_BLACK));
                cv_blit(0, y);
            }
            return;
        }
    }
    rec_wear(&REC, now - sw_frame_ms > 200u ? 200u : now - sw_frame_ms);
    sw_frame_ms = now;
    REC.mark = sw_mark;
    str_cpy(REC.label, NOTE_NAME[(uint32_t)((int32_t)sw_root + 120 + E.chord.p.transpose) % 12u], 4);
    if (knob[K_CHORD] == CH_SCALE) {                    /* the chord's lowest note and the scale */
        float nt[CHORD_MAX];
        int nn = chord_notes(&E.chord.p, (int)sw_root, nt);
        str_cpy(REC.label, NOTE_NAME[(uint32_t)(nn > 0 ? (int)nt[0] : (int)sw_root) % 12u], 4);
        str_cpy(REC.label + str_len(REC.label), SCALE_LABEL[knob[K_SCALE]], 4);
    } else
        str_cpy(REC.label + str_len(REC.label), CHORD_LABEL[knob[K_CHORD]], 6);
    {                                                   /* the tempo: a 16th's frames */
        uint32_t bpm10 = (uint32_t)(WX_SRF * 60.0f * 256.0f * 10.0f / 4.0f / (float)sw_f16 + 0.5f);
        fmt_int(REC.tempo, (int32_t)(bpm10 / 10u));
        if (sw_sync && bpm10 % 10u) {
            uint32_t n = str_len(REC.tempo);
            REC.tempo[n] = '.'; REC.tempo[n + 1] = (char)('0' + bpm10 % 10u); REC.tempo[n + 2] = 0;
        }
    }
    REC.hold = (uint8_t)ln_held();
    REC.burn = (uint8_t)(ln_burn[0] | ln_burn[1] << 1 | ln_burn[2] << 2 | ln_burn[3] << 3);
    REC.rev = (uint8_t)(sw_rev ? 15u : (uint32_t)(ln_rev[0] | ln_rev[1] << 1 | ln_rev[2] << 2 | ln_rev[3] << 3));
    REC.pong = (uint8_t)(ln_pong[0] | ln_pong[1] << 1 | ln_pong[2] << 2 | ln_pong[3] << 3);
    REC.purge = (uint8_t)(E.delay.purge == 3 ? 2 : E.delay.purge != 0);   /* (2: PURGE's fade, the grooves with it) */
    REC.muted = (uint8_t)(!knob[K_LON_A] | !knob[K_LON_B] << 1 | !knob[K_LON_C] << 2 | !knob[K_LON_D] << 3);
    {   /* the page the knobs are on, large; the load only while it is high (always on ABOUT) */
        static uint32_t high;
        high = cpu >= (high ? 80u : 88u);
        if (high) { fmt_int(REC.corner[0], (int32_t)cpu); str_cpy(REC.corner[0] + str_len(REC.corner[0]), "%", 2); }
        else str_cpy(REC.corner[0], PAGE_NAME[sw_page], 9);
        str_cpy(REC.corner2, high ? "LOAD" : "", 10);
    }
    (void)sw_draw_ms;
    str_cpy(REC.corner[1], ENGINE_NAME[knob[K_ENGINE]], 8);  /* the engine, large; the route under it */
    str_cpy(REC.corner_tr2, ROUTE_NAME[knob[K_ROUTE]], 10);
    {   /* the tempo, upright (the label's turns with the record): 110BPM, or 120.5 from a clock */
        uint32_t n = str_len(REC.tempo);
        str_cpy(REC.corner[2], REC.tempo, 8);
        if (n <= 3u) str_cpy(REC.corner[2] + n, "BPM", 4);
    }
    {   /* LOOP: the shown bar's places cut into the rim, a root's letter where it changes; STEPS: the record stops
         * at STEP (under the needle), its length along the edge. With PLAY it turns with the loop, as BSTEP's does,
         * and an edit stops it at STEP for 2 s */
        uint32_t ed = sw_page == PG_STEPS, still;
        {   static uint8_t was[4] = {0xFF};
            if (ed && was[0] != 0xFF && (knob[K_ST_STEP] != was[0] || knob[K_ST_ROOT] != was[1] || knob[K_ST_LEN] != was[2] || knob[K_ST_VEL] != was[3])) st_edit_ms = now;
            was[0] = ed ? knob[K_ST_STEP] : 0xFF; was[1] = knob[K_ST_ROOT]; was[2] = knob[K_ST_LEN]; was[3] = knob[K_ST_VEL];
        }
        still = ed && (!sw_groove || (st_edit_ms && now - st_edit_ms < 2000u));
        uint32_t n = lp_places(), st = ed, b = still ? knob[K_ST_STEP] / 16u : (sw_step_now() / 16u) % (n / 16u), j;
        uint32_t prev = 0;
#define LP_SHOWN(i) (st ? (uint32_t)lp_root[i] : lp_root_at(i))   /* (STEPS: as played; elsewhere: as QUANTISE plays it) */
        for (j = n; j-- > 0;) if (LP_SHOWN(j)) { prev = LP_SHOWN(j); break; }   /* (the last root before the loop's top) */
        for (j = 0; j < b * 16u; j++) if (LP_SHOWN(j)) prev = LP_SHOWN(j);
        for (j = 0; j < 16u; j++) {
            uint32_t rt = knob[K_PATTERN] == PAT_LOOP || st || lp_arm ? LP_SHOWN(b * 16u + j) : 0u;
            REC.hit[j] = rt != 0;
            REC.hroot[j][0] = 0;
            if (rt && rt % 12u != prev % 12u) str_cpy(REC.hroot[j], NOTE_NAME[rt % 12u], 3);
            if (rt) prev = rt;
        }
#undef LP_SHOWN
        REC.view = still ? (int32_t)((knob[K_ST_STEP] % 16u) * 4096u) : -1;   /* (the place's start under the needle: 1:1, the label upright) */
        REC.bar_mark = (uint8_t)(sw_page == PG_STEPS || sw_page == PG_BSTEPS);   /* (the editors: where the bar starts) */
        REC.cur_len = still ? (uint8_t)(lp_root[knob[K_ST_STEP]] ? lp_len[knob[K_ST_STEP]] : 0u) : 0u;
        if (st) { sw_turned_ms = now; if (!sw_turned) sw_turned = K_ST_STEP + 1u; }   /* (its dials stay) */
        if (bt_still()) {                               /* BSTEP: the same, at the bass's STEP (playing: it turns, bt_still) */
            uint32_t at = knob[K_BT_STEP] % BT_MAX;
            REC.view = (int32_t)((at % 32u) * 2048u);
            REC.cur_len = (uint8_t)(bt_note[at] ? bt_len[at] : 0u);
            sw_turned_ms = now; if (!sw_turned) sw_turned = K_BT_STEP + 1u;
        }
    }
    REC.panel_on = (uint8_t)(sw_turned_ms && now - sw_turned_ms < (sw_is_setup(sw_page) && sw_page != PG_TIME ? 6000u : 2500u));
    {   /* PAGE TIME: up longer, but not over REC armed or a word in the corner. What only passed by (another page's four, by a
         * CC or PRESETS' knob; a macro key's, SPEED's or HOLD's) goes at 2.5 s as ever; STAY then shows the page's own */
        const uint32_t other = sw_turned && (sw_turned - 1u) / 4u != sw_page;
        if (!REC.panel_on && sw_turned_ms && sw_page != PG_ABOUT && !lp_arm && !sw_word(now) &&
            (sw_ptime == 2u || (sw_ptime && now - sw_turned_ms < 8000u && !other && sw_turned_ms != key_ms))) {
            if (other) sw_turned = 0;
            REC.panel_on = 1;
        }
    }
    {   /* a setup page: the label is grown at once (no animation: Theo 2026-12-17), and back at once */
        uint32_t want = (REC.panel_on && sw_is_setup(sw_page) && !mc_held) || pb_list ? REC_BIG : 0u;
        if (pb_list) sw_list_label(); else if (want) sw_big_label();
        uint32_t ab = sw_page == PG_ABOUT && !pb_list && !(REC.panel_on && sw_turned) && !mc_held;   /* (CHORD, ENGINE turned: their dials) */
        REC.help = (uint8_t)(pb_help != 0 || sv_card || ab || pn.sim.on);
        {   static uint32_t hp_was;                     /* another card (or none): from its first */
            uint32_t id = pn.sim.on ? 1002u : pb_help ? pb_help : sv_card ? 1000u : ab ? 1001u : 0u;   /* (a knob: 1 .. K_COUNT + 1) */
            if (id != hp_was) { hp_was = id; hp_card = 0; }
        }
        REC.h_foot[0] = 0; REC.h_day = sw_day;
        if (pn.sim.on) {                                /* SIM CONTROL (sw_sim): how to take the panel back */
            str_cpy(REC.h_title, "SIM CONTROL", sizeof REC.h_title);
            help_wrap("THE PANEL PLAYS THE SIMULATOR. HOLD FX + GLO TO TAKE IT BACK");
            str_cpy(REC.h_foot, pn.sim.on == 2u ? "LET GO: BACK" : pn.sim.t0 ? "HOLD ON" : "", sizeof REC.h_foot);
        }
        else if (pb_help >= 2001u) help_key(pb_help - 2001u);   /* (a black key: 2001 ..) */
        else if (pb_help == 1003u) { str_cpy(REC.h_title, "ALGORITHM", sizeof REC.h_title); help_wrap(HELP_ALGO); }
        else if (pb_help) help_knob(pb_help - 1u);
        else if (sv_card) { str_cpy(REC.h_title, "SAVE HELD", sizeof REC.h_title); help_wrap(HELP_SAVE); }
        else if (ab) { sw_about(); if (ab_view) REC.help = ab_view == 1 ? 2u : 3u; }
        if (REC.help) want = REC_HELP;
        REC.big = (uint8_t)want;
        REC.b_inv = (uint8_t)(pb_list && !REC.help);   /* (the page menu: the label dark) */
    }
    REC.knobs_on = 0;
#if WAX_B
    wb_page = PAGES + 9u;
#endif
    if (REC.panel_on && mc_held) {                      /* a macro key held: its four moves, as dials */
        uint32_t mm = (mc_held >> mc_last) & 1u ? mc_last : (uint32_t)__builtin_ctz(mc_held), j;
        for (j = 0; j < 4u; j++) {
            int32_t pct = (int32_t)(mc_amt[mm][j] * (float)mc_depth[mm][j]);
            uint32_t k = mc_dest[mm][j];
            str_cpy(REC.k_label[j], sw_knob_short(k), 8);
            {   /* the setting as it is now, the push in it (Theo: CUT showed 0 %, the push, while the FILTER page said
                 * 800 Hz); the dial: how far the push has gone */
                char v[16];
                sw_val_text(k, v); v[9] = 0;
                str_cpy(REC.k_val[j], v, 10);
            }
            (void)pct;
            REC.k_list[j] = 0;
            sw_dial(j, mc_amt[mm][j]);
        }
        REC.k_mark = 0;
        str_cpy(REC.k_tabs[0], MACRO_NAME[mm], 8);
        str_cpy(REC.k_tabs[1], (mc_keep >> mm) & 1u ? "KEPT" : "HOLD: KEEP", 14);   /* (Theo: say HOLD keeps the moves, where it's used) */
        REC.k_tab_n = 2u; REC.k_tab_on = 0;
        REC.knobs_on = 1; REC.k_outline = 1;
    } else if (REC.panel_on && sw_page == PAGE_PERFORM) {
        sw_perform_dials();
    } else if (REC.panel_on && sw_page != PG_ABOUT) {    /* (ABOUT has no settings: a fader moved there showed what lies past the last one) */
        sw_corner_dials();
    }
    REC.tabs_on = (uint8_t)(!REC.knobs_on && pb_down && pb_list);   /* (a page with no knobs, its button held: its pages at the foot) */
    if (REC.tabs_on) sw_tabs(sw_page);
    REC.map_on = (uint8_t)(!REC.knobs_on && !REC.big && sw_page < PG_FADERS);
    if (REC.map_on) {                                   /* the knob map (Theo picked B): what the four knobs do, always */
        uint32_t j;
        for (j = 0; j < 4u; j++) {
            uint32_t k = sw_page * 4u + j, n;
            char v[16];
            str_cpy(REC.k_map[j], sw_knob_short(k), 8);
            n = str_len(REC.k_map[j]);
            REC.k_map[j][n++] = ' ';
            sw_val_text(k, v); v[7] = 0;
            str_cpy(REC.k_map[j] + n, v, 8);
        }
    }
#if WAX_B
    if (!REC.knobs_on && !REC.big && sw_page <= PAGE_PERFORM) {   /* its corners: this page's four at rest too, on every page (what a macro or another page left there is gone) */
        uint32_t j;
        if (sw_page == PAGE_PERFORM) { sw_perform_dials(); REC.knobs_on = 0; }
        else for (j = 0; j < 4u; j++) {
            const uint32_t k = sw_page * 4u + j;
            char v[16];
            str_cpy(REC.k_label[j], sw_knob_short(k), 8);
            sw_val_text(k, v); v[9] = 0; str_cpy(REC.k_val[j], v, 10); REC.k_list[j] = (uint8_t)sw_is_list(k);
            sw_dial(j, sw_frac(k));
        }
    }
#endif
#if MELODEE_USB_HOST
    if (uh_said_ms && fm1_ms - uh_said_ms < 2000u) str_cpy(REC.corner[3], uh_said, 8); else
#endif
    str_cpy(REC.corner[3], un_shown && fm1_ms - un_shown < 1500u ? (!un_ms ? "NO UNDO" : un_redo || un_pl ? "UNDO" : "REDO") :
            km_ms && fm1_ms - km_ms < 1500u ? (km == KM_MIXER ? "MUTE KEYS" : "PERF KEYS") : sw_init_ms && fm1_ms - sw_init_ms < 1500u ? "INIT" : dc_ms && fm1_ms - dc_ms < 1500u ? "DICE" : bs_roll_ms && fm1_ms - bs_roll_ms < 1500u ? "NEW LINE" : REC.purge ? "PURGE" : lp_arm ? "REC" : sw_groove ? "PLAY" : "", 10);   /* (10: MUTE KEYS whole; 9 cut KEYS PLAY to KEYS PLA) */
    REC.corner_inv = (uint8_t)(lp_arm && !REC.purge && !(sw_init_ms && fm1_ms - sw_init_ms < 1500u));
#if MELODEE_USB_HOST
    if (uh_said_ms && fm1_ms - uh_said_ms < 2000u) REC.corner_inv = 0;
#endif
    str_cpy(REC.corner_br2, sw_sync == 2u ? "TRS CLOCK" : sw_sync == 1u ? "USB CLOCK" : "", 12);
#if MELODEE_USB_HOST
    if (uh.want && !sw_sync) str_cpy(REC.corner_br2, uh.run ? "USB HOST" : "HOST: NONE", 12);   /* (a device found, or none yet) */
#endif
    if (lp_arm && !sw_sync) { str_cpy(REC.corner_br2, "Q ", 3); str_cpy(REC.corner_br2 + 2, LP_Q_NAME[knob[K_LP_QUANT] % 3u], 6); }
    {   /* DRUMS, KIT, MIX: the bar's hits as spokes on the record (only there: the chord's record stays clear) */
        uint32_t bank = knob[K_DR_BANK] & 3u, st;
        DrSet ds;
        REC.drums_on = (uint8_t)(bank && (sw_page == PG_DRUMS || sw_page == PG_KIT || sw_page == PG_KIT2 || sw_page == PG_DMIX || sw_page == PG_DSEND || sw_page == PG_DVARY));
        dr_now(&ds); ds.bank = (uint8_t)bank;
        if (REC.drums_on) for (st = 0; st < 16u; st++) REC.dhit[st] = (uint8_t)dr_hits(&ds, st);
        bs_show();                                      /* BASS: the bar's notes as arcs, only there */
    }
    if (!REC.corner[3][0] && pr_away(fm1_ms)) {
        str_cpy(REC.corner[3], pr_msg == PM_SAVED ? "SAVED " : pr_msg == PM_LOADED ? "LOADED " : pr_msg == PM_FAILED ? "NOT SAVED" : pr_msg == PM_UNKEPT ? "NOT KEPT" : "NO LOAD", 10);
        if (pr_msg == PM_SAVED || pr_msg == PM_LOADED) {
            const uint32_t n = str_len(REC.corner[3]);
            REC.corner[3][n] = (char)(pr_msg_slot < PR_SLOTS ? '1' + pr_msg_slot : 'A' + pr_msg_slot - PR_SLOTS); REC.corner[3][n + 1u] = 0;
        }
    }
    if (sw_look_ms && fm1_ms - sw_look_ms < 1500u) {    /* the look just picked: NIGHT or DAY, and NIGHT's pressing */
        str_cpy(REC.corner[3], sw_day ? "DAY" : "NIGHT", 8); REC.corner_inv = 0;
        str_cpy(REC.corner_br2, sw_day ? "" : VINYL_NAME[sw_vinyl % VINYLS], 12);
    }
    if (sw_lit_ms && fm1_ms - sw_lit_ms < 1500u) {      /* LIGHTS, just picked */
        str_cpy(REC.corner[3], LIGHT_NAME[sw_lights % LIGHTS_N], 8); REC.corner_inv = 0;
        str_cpy(REC.corner_br2, sw_lights > 3u ? "LIGHTS+KEYS" : "LIGHTS", 12);
    }
    if (sw_dark_ms && fm1_ms - sw_dark_ms < 1500u) {    /* SCREEN OFF, just picked */
        str_cpy(REC.corner[3], DARK_NAME[sw_dark % DARK_N], 8); REC.corner_inv = 0;
        str_cpy(REC.corner_br2, "SCREEN OFF", 12);
    }
    if (sw_low_ms && fm1_ms - sw_low_ms < 1500u) { str_cpy(REC.corner[3], "BATTERY", 8); REC.corner_inv = 0; str_cpy(REC.corner_br2, "LOW", 12); }
    if (sw_ptime_ms && fm1_ms - sw_ptime_ms < 1500u) {  /* PAGE TIME, just picked */
        str_cpy(REC.corner[3], PTIME_NAME[sw_ptime % PTIMES], 8); REC.corner_inv = 0;
        str_cpy(REC.corner_br2, "PAGE TIME", 12);
    }
    t = fm1_ms;
    {   /* one turn for both strips (the audio moves pos meanwhile), drawn ahead by 3/4 of the frame's expected time */
        uint32_t st = (uint32_t)REC.pos >> 12, d = fr_seen[st] ? fr_q4[st] >> 4 : sw_draw_ms;
        REC.pos_drawn = (uint16_t)(REC.pos + rv_lead16((d > 250u ? 250u : d) * 3u / 4u));
        fr_at = st;
    }
    for (y = 0; y < 240u; y += 120u) {                  /* two strips: the canvas holds 240 x 124 */
        cv_begin(240, 120, T_BG);
#if WAX_B
        wb_strip(&REC, cv_px, (int)y);
#else
        rec_strip(&REC, cv_px, (int)y, 120, swap16(T_THEME), swap16(T_BG), sw_frames);
#endif
        cv_blit(0, y);
    }
    sw_frames++;
    sw_draw_ms = fm1_ms - t;
    if (!REC.help && REC.view < 0) {                    /* (help, ABOUT, STEPS: not the turning record's frames) */
        uint32_t d = sw_draw_ms > 250u ? 250u : sw_draw_ms;
        fr_q4[fr_at] = fr_seen[fr_at] ? (uint16_t)(fr_q4[fr_at] - (fr_q4[fr_at] >> 3) + (d << 1)) : (uint16_t)(d << 4);
        fr_seen[fr_at] = 1;
    }
}

static void app_redraw(void) { gfx_forget(); }
/* INIT (hold SAVE, press PURGE): every setting back to power-on; the FADERS links (and a LOOP) stay */
static uint8_t knob0[K_COUNT], vknob0[ENG_TYPES][4], edrive0[ENG_TYPES], mc_dest0[MC_SLOTS][4];
static int8_t mc_depth0[MC_SLOTS][4];
static void sw_init_keep(void)                          /* (at the first frame: the power-on values) */
{
    memcpy(knob0, knob, sizeof knob); memcpy(vknob0, vknob, sizeof vknob); memcpy(edrive0, edrive, sizeof edrive);
    memcpy(mc_dest0, mc_dest, sizeof mc_dest); memcpy(mc_depth0, mc_depth, sizeof mc_depth);
}
static uint32_t st_shown = 999u;                        /* STEPS: the place its knobs show (999: to be read again) */
static int sw_bass_page(void) { return sw_page == PG_BASS || sw_page == PG_BASS2 || sw_page == PG_BASS3 || sw_page == PG_BASS4 || sw_page == PG_BSTEPS; }
/* the HOLD key: nothing held, all four lines at once; something held, let go of it as the key comes up, so that the key
 * held down with KNOB 1-4 turned can hold or let go of A-D one by one without losing a loop */
static void ln_hold_to(uint32_t w)                      /* HOLD's lines to w: on the next beat while PLAY runs */
{
    w &= 15u;
    if (!sw_groove || (UI_BTNS >> SW_BTN_SAVE) & 1u) { hq_pend = 0; ln_hold_apply(w); }
    else if (w == ln_held()) hq_pend = 0;
    else { hq_want = (uint8_t)w; hq_pend = 1; }
}
static void mu_to(uint32_t w)                           /* the mutes to w: on the next bar line while PLAY runs */
{
    w &= 0xFFu & ~(uint32_t)MU_NOW;                     /* (STAB, PAD: mx_mute, at once) */
    w |= mu_on & MU_NOW;
    if (!sw_groove || (UI_BTNS >> SW_BTN_SAVE) & 1u) { mu_pend = 0; mu_on = (uint8_t)w; }
    else if (w == mu_on) mu_pend = 0;
    else { mu_want = (uint8_t)w; mu_pend = 1; }
}
static uint32_t mu_wants(void) { return mu_pend ? mu_want : mu_on; }
static void mx_mute(uint32_t j)                         /* MIXER key j tapped: its sound muted or back */
{
    if (j >= 7u) { knob[K_LON_A + j - 7u] = !knob[K_LON_A + j - 7u]; return; }   /* LINE A-D: LINES' own, at once */
    if (MX_BIT[j] & MU_NOW) {
        mu_on ^= MX_BIT[j]; if (mu_pend) mu_want ^= MX_BIT[j];
        if (MX_BIT[j] == MU_STAB && (mu_on & MU_STAB)) ev_put(EV_RELEASE, 0);   /* (the stab sounding: cut, its echoes ring on) */
    } else mu_to(mu_wants() ^ MX_BIT[j]);
}
static uint32_t mx_level(uint32_t j) { static const uint8_t L[7] = {K_MX_STAB, K_PD_LEVEL, K_BS_LEVEL, K_KICK_LVL, K_SN_LVL, K_HAT_LVL, K_PC_LVL}; return j < 7u ? L[j] : K_COUNT; }
static void sp_all(int32_t st)                          /* SPEED held + SELECT: all the held lines a step; none held: all four caught first */
{
    sp_key = 2u;
    if (knob[K_CHARACTER] == DC_DIGITAL) return;        /* (no speed there: the corners say so) */
    if (!ln_want()) ln_hold_to(15u);                    /* (PLAY running: on the beat, at the speed turned to) */
    while (st) {
        const int32_t up = st > 0 ? 1 : -1, v = (int32_t)ln_all + up;
        uint32_t i, moves = 0;
        for (i = 0; i < 4u; i++) if (ln_wants(i) && ln_st(i) * up < 24) moves = 1;
        if (!moves || v < 0 || v > (int32_t)SPEEDS - 1) break;   /* (every one at the end: no turns to undo) */
        ln_all = (uint8_t)v; st -= up;
    }
    ln_shown = 99u;
}
#define HK_TIME_MS 500u                                 /* kept down this long: to TIME (Theo 2026-12-20; 0.3 s: a firm tap went there) */
static void hk_to_time(void)                            /* OP2 kept down (or a knob turned with it): TIME, to hold lines and set SPEED */
{
    hk_time = 1;
    if (sw_page != PG_TIME) { sw_page = PG_TIME; sw_turned = 0; }
    sw_turned_ms = fm1_ms;
}
static void sw_init(void)
{
    uint32_t i;
    uint8_t slot = knob[K_PR_SLOT], start = knob[K_PR_START], mo[K_PR_SLOT - K_MO_CLOCK];
    memcpy(mo, knob + K_MO_CLOCK, sizeof mo);           /* (MIDI OUT, SURFACE, PARTS, LANES, LANE 2, LANE 3, LEVEL: the device's) */                   /* (and SURFACE, K_SF_CRACKLE ..: the device's too) */                   /* (MIDI OUT: the setup's, as FADERS' links: INIT and presets leave it) */
    memcpy(knob, knob0, sizeof knob); memcpy(vknob, vknob0, sizeof vknob); memcpy(edrive, edrive0, sizeof edrive);
    memcpy(mc_dest, mc_dest0, sizeof mc_dest); memcpy(mc_depth, mc_depth0, sizeof mc_depth);
    memset(knob_f, 0, sizeof knob_f); memset(mc_amt, 0, sizeof mc_amt); mc_keep = 0;
    for (i = 0; i < 4u; i++) { ln_sync[i] = 1; ln_rev[i] = 0; ln_ms[i] = 0; ln_ratio[i] = RATIO_1; }
    knob[K_PR_SLOT] = slot; knob[K_PR_START] = start; sw_octv = 0;
    memcpy(knob + K_MO_CLOCK, mo, sizeof mo);
    route_shown = 99u; ln_shown = 99u; sw_engine_shown = 99u;
    fd_shown = 99u; st_shown = 999u;                    /* (FADERS' and STEPS' knobs: from the links and the LOOP, not into them) */
    ln_hold_all(0); hq_pend = 0; hold_key = HK_UP; sw_rev = 0;
    mu_pend = 0; mu_on = 0; sw_trim = 0; bs_roll = 0; bs_dice = 0;
    sw_init_ms = fm1_ms; sw_turned = 0;
}
static void un_init(void);                              /* (an empty slot loaded: INIT) */
static void un_load_keep(void);                         /* (a load: the sound before it, for UNDO) */
#include "presets.c"
/* ---- UNDO (hold SAVE, press OCT-): back to before the last INIT or the loop's CLEAR; again: forward again (one step,
 * swapped each press). INIT's undo brings the sound back as a preset load would (held lines let go), the loop as it is
 * now (INIT never touches it); CLEAR's brings the loop back, the sound as it is. Not kept at power-off ---- */
enum { UN_NONE, UN_INIT, UN_CLEAR, UN_BCLEAR, UN_KEEP, UN_ROLL, UN_LOAD };
static uint8_t un_kind;                                 /* what the buffer undoes */
static uint8_t un_buf[PR_SLOT_LEN] SW_LOW;              /* INIT's: the sound as a slot (pr_pack); CLEAR's: the loop */
#define UN_LOOP (4u * LP_MAX + 6u)
_Static_assert(UN_LOOP <= PR_SLOT_LEN, "the loop fits the undo's buffer");
static void un_loop_out(uint8_t *b)                     /* the loop into b (UN_LOOP bytes) */
{
    uint32_t i;
    for (i = 0; i < LP_MAX; i++) { b[i] = lp_root[i]; b[LP_MAX + i] = lp_len[i]; b[2u * LP_MAX + i] = lp_vel[i]; b[3u * LP_MAX + i] = lp_vox[i]; }
    for (i = 0; i < 3u; i++) pr_w16(b + 4u * LP_MAX + 2u * i, lp_vmask[i]);
}
static void un_loop_in(const uint8_t *b)
{
    uint32_t i;
    for (i = 0; i < LP_MAX; i++) { lp_root[i] = b[i]; lp_len[i] = b[LP_MAX + i]; lp_vel[i] = b[2u * LP_MAX + i]; lp_vox[i] = b[3u * LP_MAX + i]; }
    for (i = 0; i < 3u; i++) lp_vmask[i] = pr_r16(b + 4u * LP_MAX + 2u * i);
    lp_live = 0; lp_skip = 0xFFu;
}
static void un_load_keep(void) { pr_pack(un_buf); un_kind = UN_LOAD; un_redo = 0; }   /* (a load, undoable: the audit, Theo 2026-12-23) */
static void un_init(void)                               /* INIT, undoable */
{
    pr_pack(un_buf); un_kind = UN_INIT; un_redo = 0;
    px_cur = 0xFF;
    sw_init();
    ev_put(EV_PAD_OFF, 0);
}
static void un_clear(void)                              /* the loop's CLEAR, undoable */
{
    uint32_t i;
    un_loop_out(un_buf); un_kind = UN_CLEAR; un_redo = 0;
    for (i = 0; i < LP_MAX; i++) { lp_root[i] = 0; lp_vox[i] = 0; }
    lp_vmask[0] = lp_vmask[1] = lp_vmask[2] = 0;
    lp_live = 0;
}
static void un_bass_out(uint8_t *b) { memcpy(b, (const void *)bt_note, BT_MAX); memcpy(b + BT_MAX, (const void *)bt_len, BT_MAX); memcpy(b + 2u * BT_MAX, (const void *)bt_feel, BT_MAX); }
static void un_bass_in(const uint8_t *b) { memcpy((void *)bt_note, b, BT_MAX); memcpy((void *)bt_len, b + BT_MAX, BT_MAX); memcpy((void *)bt_feel, b + 2u * BT_MAX, BT_MAX); bt_shown = 999u; }
_Static_assert(3u * BT_MAX <= PR_SLOT_LEN, "the bass steps fit the undo's buffer");
static void un_bclear(void)                             /* BASS MODE's CLEAR: your steps emptied, undoable (the next turn to
                                                         * STEPS from GEN copies the line made then, to start from) */
{
    un_bass_out(un_buf); un_kind = UN_BCLEAR; un_redo = 0;
    memset((void *)bt_note, 0, BT_MAX);
    bt_shown = 999u;
}
static void bs_reroll(int32_t st)                       /* SAVE + WANDER: st rolls on (or back), undoable */
{
    if (un_kind != UN_ROLL || un_redo) { un_buf[0] = bs_roll; un_kind = UN_ROLL; un_redo = 0; }   /* (a run of clicks: one undo, to before them) */
    bs_roll = (uint8_t)((int32_t)bs_roll + st);
    bs_roll_ms = fm1_ms; dc_ms = 0; sw_init_ms = 0;
}
static void un_swap(void)                               /* UNDO, or REDO after one */
{
    uint8_t *now = cv_work();                           /* (the canvas: free between two drawings, as for a save) */
    un_ms = fm1_ms; un_pl = 0;
    if ((pl_new == K_ST_ROOT + 1u && sw_page == PG_STEPS) || (pl_new == K_BT_NOTE + 1u && sw_page == PG_BSTEPS)) {
        const uint32_t k = pl_new - 1u;                 /* a step just turned up from none: off again (what else UNDO holds waits) */
        pl_new = 0;
        if (knob[k]) { knob[k] = 0; un_pl = 1; return; }
    }
    if (un_kind == UN_INIT || un_kind == UN_LOAD) {     /* (INIT keeps the loop as it is now; a load brings its own back) */
        uint16_t key[K_FD_SLOT];
        pr_keys(key);
        pr_pack(now); un_loop_out(now + PR_SLOT_LEN);
        pr_unpack(un_buf, key);
        if (un_kind == UN_INIT) un_loop_in(now + PR_SLOT_LEN);
        memcpy(un_buf, now, PR_SLOT_LEN);
    } else if (un_kind == UN_CLEAR) {
        un_loop_out(now); un_loop_in(un_buf); memcpy(un_buf, now, UN_LOOP);
    } else if (un_kind == UN_KEEP) {                    /* a macro's kept moves: its four settings swapped back (or on again) */
        uint32_t j;
        for (j = 0; j < 4u; j++) { uint8_t k = un_buf[2u * j], v = knob[k]; knob[k] = un_buf[2u * j + 1u]; un_buf[2u * j + 1u] = v; }
    } else if (un_kind == UN_ROLL) {
        uint8_t r = bs_roll; bs_roll = un_buf[0]; un_buf[0] = r; bs_roll_ms = 0;
    } else if (un_kind == UN_BCLEAR) {
        un_bass_out(now); un_bass_in(un_buf); memcpy(un_buf, now, 3u * BT_MAX);
    } else { un_ms = 0; return; }                       /* (nothing to undo) */
    un_redo ^= 1u;
    sw_init_ms = 0;
}
#include "dice.c"                                       /* DICE: SAVE + THROW the lines' times, SAVE + REVERSE the synth */
/* PANEL and SIM CONTROL (the platform's: panel_link.c in usb.c). While a web simulator listens, PANEL streams this
 * panel to it (pn_service, every frame), so Soft Wax plays in the simulator as on the FM-1, for demos filmed from the
 * page. SIM CONTROL: the simulator asks for it (its box "only the simulator": PANEL 3); then the FM-1 stops its groove,
 * takes none of its own panel (the simulator plays), shows how to take it back, FX and GLO lit. FX + GLO held 1 s and
 * let go, or the simulator gone, ends it. Not saved: every start without it. Returns 1 while it is on (the frame is the
 * simulator's) */
static uint32_t sw_sim(void)
{
    uint32_t labels = pn_labels(fm1_in.buttons, PN_BTN_DEF), e, k, lit;
    pn_service(fm1_ms, labels, fm1_in.notes);
    if (pn.sim_req) {
        pn.sim_req = 0;
        if (!pn.sim.on && pn.on) { pn_sim_start(); app_quiet(); }
    }
    if (!pn.sim.on) return 0;
    for (e = 0; e < 7u; e++) (void)pn_take(e, fm1_enc_take(e));   /* (the turns go on to the simulator) */
    (void)fm1_input_edges(0); (void)fm1_input_note_edges();          /* (and nothing waits for the panel's return) */
    if (pn_sim_poll(labels, fm1_ms) == 2u) {
        pn.sim.on = 0;
        gfx_forget();                                   /* (the whole screen again; sw_draw puts the card away) */
        return 0;
    }
    lit = (fm1_ms / 500u) & 1u;                         /* FX and GLO blink, the rest dark */
    for (k = 0; k < 14u; k++) fm1_led_key(k, k == PN_BTN_DEF[PN_FX] || k == PN_BTN_DEF[PN_GLO] ? (int)lit : 0);
    for (k = 0; k < 27u; k++) fm1_led_key(14u + k, 0);
    lights_glow(0);
    sw_draw();
    return 1;
}

static uint32_t mo_kind_of(const char *nm)              /* AUTO: 1 RYTM, 2 DIGITAKT, 3 DIGITONE by a USB name; 0 any other */
{
    static const char *const K[3] = {"RYTM", "DIGITAKT", "DIGITONE"};
    uint32_t k, i, j;
    for (k = 0; k < 3u; k++)
        for (i = 0; nm[i]; i++) {
            for (j = 0; K[k][j] && nm[i + j] == K[k][j]; j++) ;
            if (!K[k][j]) return k + 1u;
        }
    return 0;
}
static uint32_t mo_kind(uint32_t mp)                    /* the kind of device a part goes to; ALL: the one there, if one */
{
    uint32_t kind = 0;
#if MELODEE_USB_HOST
    uint32_t dev = mp_dev(mp), p, s, n = 0;
    if (!uh.on || !mp_out(mp)) return 0;
    for (p = dev ? dev - 1u : 0u; p < (dev ? dev : 4u); p++) {
        s = uh_port_slot(p);
        if (s >= UH_DEVS || !uh_d[s].name[0]) continue;
        n++; kind = mo_kind_of(uh_d[s].name);
    }
    if (n != 1u) kind = 0;
#else
    (void)mp;
#endif
    return kind;
}
static void mo_auto_frame(void)                         /* each frame: AUTO's note and CCs, for the audio */
{
    static const uint8_t PART[4] = {K_MP_BASS, K_MP_PAD, K_MD_DRUMS, K_MO_CHORDS};   /* (CHORDS OUT: OFF, ALL, DEV 1-4 as a part's) */
    uint32_t p;
    mo_auto_nt = (uint8_t)(mo_kind(sw_kv[K_MD_DRUMS]) == 1u ? 36u : 60u);
    for (p = 0; p < 4u; p++) mo_auto_cc[p] = (uint8_t)(mo_kind(sw_kv[PART[p]]) ? 95u : 7u);
}
static uint32_t sw_awake(void) { return lp_arm || bt_arm || pn.sim.on; }
static void sw_power(int l) { if (!l && ui_shut) return; if (!l && sw_batt > 0) sw_low_ms = fm1_ms ? fm1_ms : 1u; sw_batt = (int8_t)l; }   /* (app.c's, once a second; gone low while the screen is dark: said once it is lit) */
static void app_frame(uint32_t m)
{
    UI_DARK();
    {   static uint32_t kept; if (!kept) { kept = 1; sw_init_keep(); } }
    if (sw_sim()) return;                               /* SIM CONTROL: the simulator plays (PANEL) */
    static uint32_t load_ms;
    uint32_t i, rel = 0, press = fm1_input_edges(&rel), notes = UI_NOTES, down = fm1_input_note_edges();
    static uint32_t mc_ms;                              /* (the glide's clock) */
    static uint32_t sv_ms, sv_tap, sv_page;             /* SAVE: down at, still a tap, the page to go back to */
    static uint32_t pb_ms, pb_tap;                      /* a page button: down at, still a tap */
    uint32_t sv_held = (UI_BTNS >> SW_BTN_SAVE) & 1u;
    if ((press >> SW_BTN_SAVE) & 1u) { sv_tap = 1; sv_ms = fm1_ms; }
    if ((press & ~(1u << SW_BTN_SAVE)) | down) sv_tap = 0;   /* (held with another: not a tap) */
    pr_frame();
    mo_auto_frame();
    {   /* REC: arms recording into the LOOP (its LED lit): PATTERN goes to LOOP and PLAY starts; again: disarmed.
         * SAVE held + REC: TAP, the tempo */
        if ((press >> SW_BTN_TAP) & 1u) {
            if ((UI_BTNS >> SW_BTN_SAVE) & 1u) sw_tap();
            else if (bt_arm) bt_arm = 0;
            else if (sw_bass_page()) {                  /* on a BASS page: REC records the bass line (MODE to STEPS) */
                bt_arm = 1; lp_arm = 0;
                if (knob[K_BS_MODE] != BM_STEPS) { knob[K_BS_MODE] = BM_STEPS; bt_mode_seen = BM_STEPS; }   /* (from what's placed: no copy) */
                if (!sw_groove) { sw_groove = 1; if (!sw_sync) { sw_restart = 1; } }
            } else if (!lp_arm) {
                lp_arm = 1; knob[K_PATTERN] = PAT_LOOP; lp_live = 0; lp_over = 0;
                if (!sw_groove) { sw_groove = 1; if (!sw_sync) { sw_restart = 1; } }
                sw_page = PG_LOOP; sw_turned = K_LP_QUANT + 1u; sw_turned_ms = fm1_ms;
            } else lp_arm = 0;
        }
        fm1_led_key(SW_BTN_TAP, (int)(lp_arm || bt_arm));
    }
    {   /* FADERS: SLOT's link on the page's CC and SETS; MIDI LEARN with SAVE held */
        static uint32_t seen;
        uint32_t sl = knob[K_FD_SLOT] % FD_SLOTS, n = fd_n;
        if (sl != fd_shown) {
            fd_shown = sl;
            knob[K_FD_CC] = fd_cc[sl] > 127u ? 128u : fd_cc[sl];
            knob[K_FD_TGT] = fd_tgt[sl];
        }
        fd_cc[sl] = knob[K_FD_CC] > 127u ? 0xFF : knob[K_FD_CC];
        fd_tgt[sl] = knob[K_FD_TGT];
        if (n != seen) {
            seen = n;
            if ((UI_BTNS >> SW_BTN_SAVE) & 1u) {
                uint32_t c = fd_last >> 8, t = sw_turned ? sw_turned - 1u : sw_page < PAGE_PERFORM ? sw_page * 4u : K_CUTOFF;
                uint32_t k, at = FD_SLOTS;
                if (t == K_FD_TGT) t = knob[K_FD_TGT];      /* (SETS just turned: what it says, so a key's action can be learnt) */
                else if (t >= K_FD_SLOT) t = K_CUTOFF;
                for (k = 0; k < FD_SLOTS && at == FD_SLOTS; k++) if (fd_cc[k] == c) at = k;
                for (k = 0; k < FD_SLOTS && at == FD_SLOTS; k++) if (fd_cc[k] == 0xFF) at = k;
                if (at == FD_SLOTS) at = sl;
                fd_cc[at] = (uint8_t)c; fd_tgt[at] = (uint8_t)t;
                knob[K_FD_SLOT] = (uint8_t)at; fd_shown = 99u;
                sw_turned = t + 1u; sw_turned_ms = fm1_ms;
                sv_tap = 0;
            }
        }
    }
    if (knob[K_BS_MODE] > BM_STEPS) {                   /* BASS MODE turned on to CLEAR: "SURE?"; again within 1.5 s: your
                                                         * steps emptied (UNDO brings them back). Either way it stays STEPS */
        knob[K_BS_MODE] = BM_STEPS;
        if (fm1_ms - bt_ask_ms < 1500u) { un_bclear(); bt_ask_ms = 0; bt_cleared_ms = fm1_ms; }
        else bt_ask_ms = fm1_ms;
    }
    if (knob[K_LP_CLEAR]) {                             /* CLEAR turned right: "SURE?"; again within 1.5 s: cleared */
        knob[K_LP_CLEAR] = 0;
        if (fm1_ms - lp_ask_ms < 1500u) { un_clear(); lp_ask_ms = 0; }   /* (UNDO brings it back) */
        else lp_ask_ms = fm1_ms;
    }
    {   /* STEPS: the place STEP points at; ROOT, LEN, VEL show it, and turned (or a key on STEPS), write it */
        static uint8_t kr, kl, kvl;                     /* the knobs as last shown or written */
        uint32_t at;
        if (knob[K_ST_STEP] >= lp_places()) knob[K_ST_STEP] = (uint8_t)(lp_places() - 1u);
        at = knob[K_ST_STEP];
        {   static uint32_t from;                       /* PLACE moved on: the pitch left there is the next one's */
            if (at != from) { if (st_new && lp_root[from]) st_last = (uint8_t)(lp_root[from] - 35u); st_new = 0; if (pl_new == K_ST_ROOT + 1u) pl_new = 0; from = at; } }
        if (knob[K_ST_ROOT] != kr || knob[K_ST_LEN] != kl || knob[K_ST_VEL] != kvl) {
            if (at == st_shown) {                       /* turned: written */
                uint32_t was = lp_root[at];
                lp_len[at] = (uint8_t)(knob[K_ST_LEN] + 1u);
                lp_vel[at] = (uint8_t)(knob[K_ST_VEL] * 127u / 20u);
                lp_root[at] = knob[K_ST_ROOT] ? (uint8_t)(knob[K_ST_ROOT] + 35u) : 0u;
                if (lp_root[at] != was) st_new = 1;
                if (lp_root[at] && !was) knob[K_PATTERN] = PAT_LOOP;   /* (a stab placed: PLAY plays the loop) */
                if (lp_root[at] && lp_root[at] != was && knob[K_ST_ROOT] != kr && !st_keyed) st_hear = 1;   /* (ROOT turned: heard) */
            }
            st_keyed = 0;
            kr = knob[K_ST_ROOT]; kl = knob[K_ST_LEN]; kvl = knob[K_ST_VEL];
        }
        if (at != st_shown || (lp_root[at] ? lp_root[at] - 35u : 0u) != kr) {   /* another place, or REC wrote it */
            st_shown = at;
            kr = knob[K_ST_ROOT] = lp_root[at] ? (uint8_t)(lp_root[at] - 35u) : 0u;
            if (lp_root[at]) { kl = knob[K_ST_LEN] = (uint8_t)(lp_len[at] - 1u); kvl = knob[K_ST_VEL] = (uint8_t)(lp_vel[at] * 20u / 127u); }
        }
    }
    if (knob[K_BS_MODE] != bt_mode_seen) {              /* MODE turned to STEPS, nothing placed: the made line, to start from */
        bt_mode_seen = knob[K_BS_MODE];
        if (bt_mode_seen == BM_STEPS && !bt_count()) { bt_from_gen(); knob[K_BS_PHRASE] = 0; bt_shown = 999u; }   /* (one bar: Theo 2026-12-20) */
    }
    {   /* BASS PHRASE turned up in STEPS (on BASS, not a preset loading): the bars it adds start as copies of the ones there
         * were, 1 bar into the 2nd, 2 into the 3rd and 4th (Theo: bar one's notes onto the next). A bar that already has
         * notes (left from a longer PHRASE) is kept as it is; BT_NOTES at most */
        static uint32_t was_n;
        uint32_t n = bt_places();                       /* (32nds: a bar is 32 places) */
        if (was_n && n > was_n && sw_page == PG_BASS && knob[K_BS_MODE] == BM_STEPS) {
            uint32_t at, i, c = bt_count();
            for (at = was_n; at < n; at += 32u) {
                for (i = 0; i < 32u && !bt_note[at + i]; i++) {}
                if (i < 32u) continue;                  /* (a bar with notes: kept) */
                for (i = 0; i < 32u && c < BT_NOTES; i++) {
                    uint32_t from = (at + i) % was_n;
                    if (!bt_note[from]) continue;
                    bt_note[at + i] = bt_note[from]; bt_len[at + i] = bt_len[from]; bt_feel[at + i] = bt_feel[from]; c++;
                }
            }
            bt_shown = 999u;
        }
        was_n = n;
    }
    {   /* NEEDLE DROP: stopped on STEPS or BSTEP, the needle ticks over each place STEP passes, and where it comes to
         * rest (0.12 s still) the place's stab or bass note plays, briefly: what is there, heard (a quick turn: only
         * where it stops) */
        static uint32_t nd_page, nd_at, nd_ms, nd_pend, nd_rel, nd_rel_ms;
        uint32_t pg = !sw_groove && (sw_page == PG_STEPS || sw_page == PG_BSTEPS) ? sw_page + 1u : 0u;
        uint32_t at = sw_page == PG_STEPS ? knob[K_ST_STEP] % LP_MAX : knob[K_BT_STEP];
        if (pg != nd_page) { nd_page = pg; nd_at = at; nd_pend = 0; }   /* (a page come to, or PLAY: no drop) */
        else if (pg && at != nd_at) { nd_at = at; nd_ms = fm1_ms; nd_pend = 1; E.tape.p.tick++; }
        if (st_hear) { if (pg == PG_STEPS + 1u) { nd_ms = fm1_ms; nd_pend = 1; } st_hear = 0; }   /* (ROOT turned: heard too) */
        if (nd_pend && fm1_ms - nd_ms >= 120u) {
            nd_pend = 0;
            if (pg == PG_STEPS + 1u && lp_root[at]) {
                int32_t r = (int32_t)lp_root[at] + (int32_t)sw_kv[K_LP_SHIFT] - 12 + lp_live;
                uint32_t rt = (uint32_t)(r < 24 ? 24 : r > 96 ? 96 : r);
                if (knob[K_KMODE] && lp_vox[at]) {      /* (NOTES: the place's voicing, as the loop plays it) */
                    sw_own = lp_vmask[(lp_vox[at] - 1u) % 3u];
                    E.chord.p.own = sw_own; E.chord.p.own_shift = (int)rt - (int)lp_root[at];
                }
                ev_put(EV_STAB, rt); nd_rel = 1; nd_rel_ms = fm1_ms;
            } else if (pg == PG_BSTEPS + 1u && bt_note[at]) { bt_hear_ms = fm1_ms; ev_put(EV_BASS, (uint32_t)bt_play_note_v(bt_note[at])); }
        }
        if (nd_rel && fm1_ms - nd_rel_ms >= 250u) { nd_rel = 0; if (!notes && !sw_groove) ev_put(EV_RELEASE, 0); }
    }
    {   /* BSTEP: the place STEP points at; NOTE, LENGTH, FEEL show it, and turned (or a key there), write it */
        static uint8_t kn, kl, kf;                      /* the knobs as last shown or written */
        uint32_t at, n = bt_places();
        if (knob[K_BT_STEP] >= n) knob[K_BT_STEP] = (uint8_t)(n - 1u);
        at = knob[K_BT_STEP];
        {   static uint32_t from;                       /* (as STEPS') */
            if (at != from) { if (bt_new && bt_note[from]) bt_last = bt_note[from]; bt_new = 0; if (pl_new == K_BT_NOTE + 1u) pl_new = 0; from = at; } }
        static uint8_t ks = 0xFF;
        if (sw_page == PG_BSTEPS && ks != 0xFF && (knob[K_BT_STEP] != ks || knob[K_BT_NOTE] != kn || knob[K_BT_LEN] != kl || knob[K_BT_FEEL] != kf)) bt_edit_ms = fm1_ms;   /* (an edit: the record stops at STEP a while) */
        ks = knob[K_BT_STEP];
        if (knob[K_BT_NOTE] != kn || knob[K_BT_LEN] != kl || knob[K_BT_FEEL] != kf) {
            if (at == bt_shown && sw_page == PG_BSTEPS) {   /* turned: written */
                if (knob[K_BS_MODE] != BM_STEPS) { knob[K_BS_MODE] = BM_STEPS; bt_mode_seen = BM_STEPS; }   /* (in GEN: to STEPS, from what's placed) */
                if (knob[K_BT_NOTE] && !bt_note[at] && bt_count() >= BT_NOTES) knob[K_BT_NOTE] = 0;   /* (full: what a preset keeps) */
                if (knob[K_BT_NOTE] != bt_note[at]) { bt_new = 1; bt_hear_ms = fm1_ms; }
                if (knob[K_BT_NOTE] != bt_note[at] && knob[K_BT_NOTE] && !sw_groove) ev_put(EV_BASS, (uint32_t)bt_play_note_v(knob[K_BT_NOTE]));
                bt_len[at] = (uint8_t)(knob[K_BT_LEN] + 1u);
                bt_feel[at] = knob[K_BT_FEEL];
                bt_note[at] = knob[K_BT_NOTE];
            }
            kn = knob[K_BT_NOTE]; kl = knob[K_BT_LEN]; kf = knob[K_BT_FEEL];
        }
        if (at != bt_shown || bt_note[at] != kn) {      /* another place, or a key or REC wrote it */
            bt_shown = at;
            kn = knob[K_BT_NOTE] = bt_note[at];
            if (bt_note[at]) { kl = knob[K_BT_LEN] = (uint8_t)(bt_len[at] - 1u); kf = knob[K_BT_FEEL] = bt_feel[at]; }
        }
    }
#if MELODEE_USB_HOST
    if (sv_held && (press >> SW_BTN_SEQ) & 1u) {        /* SAVE + SEQ: USB HOST on or off (uh_task switches the port) */
        press &= ~(1u << SW_BTN_SEQ);
        uh.want = !uh.want;
        sv_tap = 0;
    }
#endif
    if (sv_held && (press >> SW_BTN_LOOK) & 1u) {       /* SAVE + GLO: the next look, kept: NIGHT, DAY, then NIGHT's
                                                         * pressings OXBLOOD, BOTTLE, DUB BLUE, and NIGHT (PAPER) again */
        press &= ~(1u << SW_BTN_LOOK);
        if (sw_day) { sw_day = 0; sw_vinyl = 1; pr_note(0x20u); pr_note(0x31u); }
        else if (!sw_vinyl) { sw_day = 1; pr_note(0x21u); }
        else { sw_vinyl = (uint8_t)((sw_vinyl + 1u) % VINYLS); pr_note(sw_vinyl > 3u ? 0x37u : 0x30u | sw_vinyl); }
        sw_theme();
        sw_look_ms = fm1_ms; sw_ptime_ms = 0; sw_lit_ms = 0; sw_dark_ms = 0;
    }
    if (sv_held && (press >> SW_BTN_LIGHTS) & 1u) {     /* SAVE + LFO: LIGHTS, kept: the next, and round */
        press &= ~(1u << SW_BTN_LIGHTS);
        sw_lights = (uint8_t)((sw_lights + 1u) % LIGHTS_N);
        pr_note(0x38u + sw_lights);
        sw_lit_ms = fm1_ms; sw_look_ms = 0; sw_ptime_ms = 0; sw_dark_ms = 0;
    }
    if (sv_held && (press >> SW_BTN_DARK) & 1u) {       /* SAVE + EDIT: SCREEN OFF, kept: the next, and round */
        press &= ~(1u << SW_BTN_DARK);
        sw_dark = (uint8_t)((sw_dark + 1u) % DARK_N);
        pr_note(0x18u + sw_dark);
        sw_dark_ms = fm1_ms; sw_look_ms = 0; sw_ptime_ms = 0; sw_lit_ms = 0;
    }
    if (sv_held && (press >> SW_BTN_PTIME) & 1u) {      /* SAVE + SEL: PAGE TIME, kept: 8 S, STAY, 2.5 S, and round */
        press &= ~(1u << SW_BTN_PTIME);
        sw_ptime = (uint8_t)((sw_ptime + 1u) % PTIMES);
        pr_note(0x34u + sw_ptime);
        sw_ptime_ms = fm1_ms; sw_look_ms = 0; sw_lit_ms = 0; sw_dark_ms = 0;
        sw_turned_ms = sw_turned_ms && sw_ptime ? fm1_ms - 2500u : 0u;   /* (the corner says it now; then the page, if it stays) */
    }
    if (hold_key != HK_UP && !hk_time && fm1_ms - hk_ms >= HK_TIME_MS) hk_to_time();   /* OP2 kept down: TIME (a tap: no) */
    if ((sp_key && fm1_ms - sp_ms >= 200u) || (hold_key != HK_UP && hk_time)) sw_turned_ms = fm1_ms;   /* (kept down: A-D in the corners as long) */
    for (i = 0; i < PB_COUNT; i++) {                    /* a page button */
        uint32_t at;
        if (!((press >> PB_ID[i]) & 1u)) continue;
        at = pb_at(i, sw_page);
        if (!at) { sw_page = pb_last[i]; sw_turned = 0; }
        pb_tap = at != 0; pb_down = i + 1u; pb_ms = fm1_ms; pb_list = pb_help = 0;
        sw_turned_ms = fm1_ms;
    }
    if (pb_down) {                                      /* held: its pages on the label after a moment; let go: a tap, its next page */
        i = pb_down - 1u;
        if ((UI_BTNS >> PB_ID[i]) & 1u) {
            if (fm1_ms - pb_ms >= PB_LIST_MS && !pb_help) { pb_list = 1; pb_tap = 0; }
            if (pb_list) sw_turned_ms = fm1_ms;
        } else {
            uint32_t at = pb_at(i, sw_page);
            if (pb_tap && at) sw_page = at < PB_MAX && PB_LIST[i][at] != 0xFF ? PB_LIST[i][at] : PB_LIST[i][0];
            if (pb_tap) sw_turned = 0;
            if (!pb_help) sw_turned_ms = fm1_ms;
            pb_down = pb_list = pb_help = 0;
        }
    }
    for (i = 0; i < PB_COUNT; i++) {                    /* its LED: one of its pages shows */
        uint32_t on = pb_at(i, sw_page) != 0;
        if (on) pb_last[i] = (uint8_t)sw_page;
        fm1_led_key(PB_ID[i], (int)on);
    }
    static uint32_t od_ms;                              /* OCT- down at: only a tap (under 0.4 s) moves the octave */
    if ((press >> SW_BTN_OCTDN) & 1u) { od_used = 0; od_ms = fm1_ms; }   /* OCT-: an octave down when let go, unless held for FINE */
    if ((press >> SW_BTN_OCTDN) & 1u && sv_held) { od_used = 1; un_swap(); un_shown = fm1_ms; }   /* SAVE + OCT-: UNDO */
    if ((rel >> SW_BTN_OCTDN) & 1u) { if (!od_used && fm1_ms - od_ms < 400u && sw_oct > -2) sw_octv--; od_used = 0; }   /* (held longer: never an octave) */
    if ((press >> SW_BTN_OCTUP) & 1u) oc_used = 0;     /* OCT+: an octave up when let go, unless it was held for help */
    if ((press >> SW_BTN_OCTUP) & 1u && sv_held) { oc_used = 1; sw_mark = !sw_mark; pr_note(0x1Eu | sw_mark); }   /* SAVE + OCT+: the herdboy on the label, or the chord again; kept */
    if ((rel >> SW_BTN_OCTUP) & 1u) { if (!oc_used && sw_oct < 1) sw_octv++; oc_used = 0; }
    if (!((UI_BTNS >> SW_BTN_OCTUP) & 1u) && !pb_down) pb_help = 0;   /* (the card: only while OCT+ is down) */
    {   /* OCT-'s LED: lit an octave down; two down, it blinks with the beat (playing: the quarter's first half) */
        uint32_t q = sw_f16 / 2822u + 1u;               /* (a quarter in ms: sw_f16 is a 16th in samples x 256) */
        int on = sw_oct == -1 || (sw_oct < -1 && (sw_groove ? (sw_step & 3u) < 2u : fm1_ms % q < q / 2u));
        fm1_led_key(SW_BTN_OCTDN, on); fm1_led_key(SW_BTN_OCTUP, sw_oct > 0);
    }
    fm1_led_key(SW_BTN_PLAY, (int)sw_groove);
    lights_glow(1);
    if ((press >> SW_BTN_PLAY) & 1u && sv_held && sw_groove) sw_brake();   /* SAVE + PLAY: the BRAKE */
    else if ((press >> SW_BTN_PLAY) & 1u) {           /* PLAY: the offbeat groove on and off */
        if (br_on) br_on = 0;                           /* (braking: the motor back on; the lines let go glide back) */
        sw_groove = !sw_groove;
        E.m.brake = 1.0f;
        if (!sw_groove) ev_put(EV_RELEASE, 0);
        else if (!sw_sync) sw_restart = 1;              /* the bar starts at its top: where the record stopped */
    }
    {   /* OCT+ held, a black key pressed: its card (help_key), the key doing nothing till it comes up */
        static uint32_t kc_mask;
        kc_mask &= UI_NOTES;
        if ((UI_BTNS >> SW_BTN_OCTUP) & 1u)
            for (i = 0; i < 27u; i++)
                if (sw_key_black(i) && (down >> i & 1u)) { kc_mask |= 1u << i; oc_used = 1; pb_help = 2001u + sw_key_place(i); }
        down &= ~kc_mask; notes &= ~kc_mask;
    }
    if (br_on) {
        uint32_t t = fm1_ms - br_ms;
        br_b = t >= br_len ? 0.0f : 1.0f - (float)t / (float)br_len;
        E.m.brake = br_b;
        if (t >= br_len) { br_on = 0; br_b = 1.0f; E.m.brake = 0.0f; hq_pend = 0; ln_hold_apply(0); delay_purge(&E.delay); }   /* (held lines let go: they're empty) */
    }
    if (down && !br_on) E.m.brake = 1.0f;               /* (a key after a BRAKE: the dry parts back) */
    for (i = 0; i < 27u; i++) {
        uint32_t bit = 1u << i;
        if (sw_key_black(i)) {
            uint32_t mv = sw_key_place(i);
            if (km == KM_MIXER) {                       /* MIXER: mutes (a tap, as the key comes up); held + KNOB 1: its level */
                if (down & bit) { mx_key = (uint8_t)(mv + 1u); mx_turned = 0; }
                else if (!(notes & bit) && mx_key == mv + 1u) { if (!mx_turned) mx_mute(mv); mx_key = 0; }
                continue;
            }
            if (mv >= MV_COUNT + MACROS) {                 /* DRUMS: mute or bring back; the last: the BRAKE (Theo 2026-12-22: the
                                                         * bass mute is MIXER's now) */
                if (down & bit) { if (mv == MV_COUNT + MACROS) mu_to(mu_wants() ^ MU_DRUMS); else if (sw_groove) sw_brake(); }
                continue;
            }
            if (mv >= MV_COUNT && mv < MV_COUNT + MACROS) {    /* a macro key: held, its knobs move */
                uint32_t mk = 1u << (mv - MV_COUNT);
                if (notes & bit) {
                    if (!(mc_held & mk)) { mc_held |= mk; mc_last = mv - MV_COUNT; sw_turned_ms = fm1_ms; }
                } else if (mc_held & mk) {
                    mc_held &= ~mk;
                    if (mc_keep & mk) {                 /* HOLD was pressed: the moves become the knobs' values (UNDO
                                                         * puts the four back, Theo: a keep you regret costs nothing) */
                        uint32_t j, k;
                        for (j = 0; j < 4u; j++) { un_buf[2u * j] = (uint8_t)mc_dest[mv - MV_COUNT][j]; un_buf[2u * j + 1u] = knob[mc_dest[mv - MV_COUNT][j]]; }
                        un_kind = UN_KEEP; un_redo = 0;
                        for (j = 0; j < 4u; j++) {
                            float o = mc_amt[mv - MV_COUNT][j] * 0.01f * (float)mc_depth[mv - MV_COUNT][j];
                            int32_t v;
                            k = mc_dest[mv - MV_COUNT][j];
                            v = (int32_t)knob[k] + (int32_t)(o * (float)K_MAX[k] + (o < 0.0f ? -0.5f : 0.5f));
                            knob[k] = (uint8_t)(v < 0 ? 0 : v > (int32_t)K_MAX[k] ? (int32_t)K_MAX[k] : v);
                            mc_amt[mv - MV_COUNT][j] = 0.0f;
                        }
                        mc_keep &= ~mk;
                    }
                }
                continue;
            }
            if (mv == MV_HOLD && hold_key && !(notes & bit)) {
                if (hold_key == HK_LET && !hk_time) ln_hold_to(0);   /* (kept down to look at TIME: nothing let go, Theo 2026-12-22) */
                hold_key = HK_UP;
            }
            if (mv == MV_SPEED && sp_key && !(notes & bit)) {   /* SPEED up: a tap (no knob turned) puts every line at its own pitch */
                if (sp_key == 1u && fm1_ms - sp_ms < HK_TIME_MS) { uint32_t j;   /* (kept down to look: nothing changes) */
                    for (j = 0; j < 4u; j++) ln_speed[j] = SPEED_1; ln_lead = ln_all = SPEED_1; ln_shown = 99u; }
                sp_key = 0;
            }
            if (!(down & bit) || mv >= MV_COUNT) continue;
            if (mv == MV_HOLD && mc_held) { mc_keep |= mc_held; continue; }   /* (not the delay's HOLD) */
            if (mv == MV_THROW && (UI_BTNS >> SW_BTN_SAVE) & 1u) dc_roll(0);   /* DICE: the lines' times (UNDO takes it back) */
            else if (mv == MV_REVERSE && (UI_BTNS >> SW_BTN_SAVE) & 1u) dc_roll(1);   /* DICE: the synth */
            else if (mv == MV_THROW) ev_put(EV_THROW, 0);
            else if (mv == MV_PURGE && (UI_BTNS >> SW_BTN_SAVE) & 1u) un_init();   /* INIT (UNDO brings the sound back) */
            else if (mv == MV_PURGE) ev_put(EV_PURGE, 0);
            else if (mv == MV_SPEED) sp_key = 1u, sp_ms = fm1_ms;       /* SPEED down: KNOB 1-4 set A-D's (sw_knob_turn); up untouched: all to 0 */
            else if (mv == MV_HOLD) {
                if (ln_want()) hold_key = HK_LET;
                else { ln_hold_to(15u); hold_key = HK_CAUGHT; }
                hk_ms = fm1_ms; hk_time = hk_turned = 0;
            }
            else sw_rev = !sw_rev;
        } else if ((down & bit) && (sw_page == PG_BSTEPS || (bt_arm && sw_groove))) {   /* a bass note */
            bt_key_down(i);
            continue;
        } else if (down & bit) {                        /* a root: F1 .. G3 (key 0 = MIDI 41) */
            uint32_t loop = knob[K_PATTERN] == PAT_LOOP && sw_groove;
            sw_root = 41u + i;                         /* (OCTAVE and TRANSPOSE: on the notes, chord_notes) */
            if (knob[K_KMODE]) {                        /* NOTES: this key joins the hand held (a new hand: none held) */
                uint32_t own = notes & sw_white_mask() & ~bit ? sw_own : 0u, j, n = 0, own_was = sw_own;
                float nt[CHORD_MAX];
                own |= 1u << sw_white(i);
                for (j = 0; j < 32u; j++) if ((own >> j) & 1u && ++n > NOTES_MAX[knob[K_ENGINE] % ENG_TYPES]) own &= ~(1u << j);   /* (the CPU's most) */
                sw_own = own;
                E.chord.p.own = own; E.chord.p.own_shift = 0;   /* (at once: the stab below reads it) */
                chord_notes(&E.chord.p, 0, nt);
                sw_root = (uint32_t)((int)nt[0] - E.chord.p.transpose);   /* the lowest: the bass's, ANSWER's, the loop's root */
                if (loop && !lp_arm && sw_page != PG_STEPS) {   /* over a playing LOOP: this hand, for the bar (lp_over) */
                    sw_key_down = i + 1u;
                    lp_over_on(sw_step >= 12u ? 2u : 1u, own_was);
                    ev_put(EV_STAB, sw_root);
                    continue;
                }
                loop = 0;
                if (!sw_live() && !lp_arm && sw_page != PG_STEPS) { sw_key_down = i + 1u; continue; }
            }
            sw_key_down = i + 1u;
            if (sw_page == PG_STEPS) {                  /* STEPS: the key is the place's root (heard) */
                st_edit_ms = fm1_ms;                    /* (playing: the record stops at STEP a while) */
                st_keyed = 1;
                knob[K_ST_ROOT] = (uint8_t)(sw_root - 35u);
                if (!lp_root[knob[K_ST_STEP] % LP_MAX]) { knob[K_ST_LEN] = 1u; knob[K_ST_VEL] = 16u; }
                lp_vox[knob[K_ST_STEP] % LP_MAX] = knob[K_KMODE] ? lp_vox_of(sw_own) : 0u;   /* (NOTES: the hand, its voicing) */
                sw_turned = K_ST_ROOT + 1u; sw_turned_ms = fm1_ms;
                if (!sw_groove) ev_put(EV_STAB, sw_root);
            } else if (lp_arm && sw_groove) {           /* REC: heard now, cut into the loop at the nearest place */
                uint32_t q = LP_Q[knob[K_LP_QUANT] % 3u], n = lp_places(), f = sw_f16;
                float pos = (float)((sw_bars % (n / 16u)) * 16u + sw_step) + (float)(sw_q8 < f ? sw_q8 : f - 1u) / (float)f;
                uint32_t at = ((uint32_t)(pos / (float)q + 0.5f) * q) % n;
                lp_root[at] = (uint8_t)sw_root; lp_len[at] = 1u; lp_vel[at] = 100u;
                lp_vox[at] = knob[K_KMODE] ? lp_vox_of(sw_own) : 0u;   /* NOTES: the hand's voicing too (three a loop) */
                rec_key_at = at; rec_key_pos = pos;
                if (at != sw_step_now()) lp_skip = at;   /* (rounded on: not stabbed again when the loop gets there) */
                ev_put(EV_STAB, sw_root);
            } else if (loop) {                          /* over a playing LOOP: heard now, the loop on it for the bar */
                lp_over_on(sw_step >= 12u ? 2u : 1u, sw_own);   /* (the bar's last beat: the next bar too) */
                ev_put(EV_STAB, sw_root);
            } else if (sw_live()) ev_put(EV_STAB, sw_root);   /* (stopped, or HAND: the key plays) */
        } else if (bt_key == i + 1u && !(notes & bit)) {   /* the bass's key let go: REC, the note's length (1 .. 16) */
            bt_key = 0;
            if (bt_key_at < BT_MAX) {
                uint32_t n = bs_steps(), f = sw_f16;
                float pos = (float)((sw_bars % (n / 16u)) * 16u + sw_step) + (float)(sw_q8 < f ? sw_q8 : f - 1u) / (float)f;
                float d = pos - bt_key_pos;
                if (d < 0.0f) d += (float)n;
                bt_len[bt_key_at] = (uint8_t)(d < 1.5f ? 1u : d > 15.5f ? 16u : (uint32_t)(d + 0.5f));
                bt_key_at = BT_MAX;
            }
        } else if (knob[K_KMODE] && !(notes & bit) && sw_key_down && !(notes & sw_white_mask()) && rec_key_at >= LP_MAX) {
            sw_key_down = 0;                            /* NOTES: the hand let go, all of it */
            if (sw_live()) ev_put(EV_RELEASE, 0);
            else if (lp_over && lp_over_stab) { lp_over_stab = 0; ev_put(EV_RELEASE, 0); }   /* (its own stab, the loop not yet on) */
        } else if (!knob[K_KMODE] && sw_key_down == i + 1u && !(notes & bit)) {
            sw_key_down = 0;
            if (rec_key_at < LP_MAX) {                  /* REC: the key's length, in 16ths (1 .. 16) */
                uint32_t n = lp_places(), f = sw_f16;
                float pos = (float)((sw_bars % (n / 16u)) * 16u + sw_step) + (float)(sw_q8 < f ? sw_q8 : f - 1u) / (float)f;
                float d = pos - rec_key_pos;
                if (d < 0.0f) d += (float)n;
                lp_len[rec_key_at] = (uint8_t)(d < 1.5f ? 1u : d > 15.5f ? 16u : (uint32_t)(d + 0.5f));
                rec_key_at = LP_MAX;
                ev_put(EV_RELEASE, 0);
            } else if (sw_live()) ev_put(EV_RELEASE, 0);
            else if (lp_over && lp_over_stab) { lp_over_stab = 0; ev_put(EV_RELEASE, 0); }   /* (its own stab, the loop not yet on) */
        }
    }
    lp_over_held = (notes & sw_white_mask()) != 0u;     /* (a key held over the LOOP: it goes on at the bar line) */
    if (!sw_groove) lp_over = 0;                        /* (stopped: over) */
    {   /* the moves of macro keys let go glide back: a whole move in 0.2 s */
        uint32_t mm, j, dt = fm1_ms - mc_ms;
        float g = (float)(dt > 100u ? 100u : dt) * (1.0f / 200.0f);
        mc_ms = fm1_ms;
        for (mm = 0; mm < MACROS; mm++)
            if (!((mc_held >> mm) & 1u))
                for (j = 0; j < 4u; j++) mc_amt[mm][j] = mc_amt[mm][j] > g ? mc_amt[mm][j] - g : 0.0f;
    }
    {   /* SELECT: the page; KNOB 1-4 (encoders 2..5): its four, or with a macro key held, its four moves;
         * ALGORITHM: CHORD, PRESETS: ENGINE (encoders as Tessera's panel maps them by default). One step a detent */
        int32_t pg = pn_take(0, fm1_enc_take(0));       /* (pn_take: PANEL sends the turn on, panel_link.c) */
        if (pg && sv_card) {                            /* SAVE's card up: SELECT moves through its cards (the card stays) */
            int32_t c = (int32_t)hp_card + pg;
            hp_card = (uint32_t)(c < 0 ? 0 : c >= (int32_t)hp_cards ? (int32_t)hp_cards - 1 : c);
            pg = 0;
        }
        if (pg && sp_key) { sp_all(pg); sw_turned = 0; sw_turned_ms = fm1_ms; sv_tap = 0; pg = 0; }   /* SPEED held: all the held lines' speed */
        if (pg) {
            sv_tap = 0;
            if (pb_down) {                              /* a page button held: among its pages */
                int32_t n = 0;
                while (n < (int32_t)PB_MAX && PB_LIST[pb_down - 1u][n] != 0xFF) n++;
                pg += (int32_t)pb_at(pb_down - 1u, sw_page) - 1;
                sw_page = PB_LIST[pb_down - 1u][pg < 0 ? 0 : pg >= n ? n - 1 : pg];
                pb_list = 1; pb_help = pb_tap = 0;
            } else {
                sw_page = sel_move(sw_page, pg);        /* (within this button's pages) */
            }
            sw_turned = 0; sw_turned_ms = fm1_ms;
        }
        for (i = 0; i < 6u; i++) {
            uint32_t e = i < 4u ? 2u + i : i == 4u ? 1u : 6u;
            int32_t st = pn_take(e, fm1_enc_take(e)), v;
            uint32_t k;
            if (!st) continue;
            sv_tap = 0;
            if (pb_down) {                              /* a page button held: any knob moves among its pages, as SELECT */
                int32_t n = 0, pg = st;
                while (n < (int32_t)PB_MAX && PB_LIST[pb_down - 1u][n] != 0xFF) n++;
                pg += (int32_t)pb_at(pb_down - 1u, sw_page) - 1;
                sw_page = PB_LIST[pb_down - 1u][pg < 0 ? 0 : pg >= n ? n - 1 : pg];
                pb_list = 1; pb_help = pb_tap = 0;
                sw_turned = 0; sw_turned_ms = fm1_ms;
                continue;
            }
            if ((UI_BTNS >> SW_BTN_OCTUP) & 1u) {     /* OCT+ held: what the knob does, its value left alone */
                oc_used = 1;
                if (!(i < 4u && (sw_page == PG_ABOUT || (sw_page < PAGES && sw_spare(sw_page * 4u + i))))) { /* (no settings to explain: ABOUT, an empty place) */
                    uint32_t h = i == 4u ? 1003u : 1u + (i < 4u ? sw_page * 4u + i : K_ENGINE);   /* (ALGORITHM: the keys' modes' card) */
                    if (h == pb_help) {                 /* the same knob turned on: its next card, or back */
                        int32_t c = (int32_t)hp_card + st;
                        hp_card = (uint32_t)(c < 0 ? 0 : c >= (int32_t)hp_cards ? (int32_t)hp_cards - 1 : c);
                    }
                    pb_help = h;
                }
                continue;
            }
            if (i == 4u) {                              /* ALGORITHM: the keys' mode, PLAY or MIXER */
                v = (int32_t)km + st;
                km = (uint8_t)(v < 0 ? 0 : v >= KM_N ? KM_N - 1 : v);
                km_ms = fm1_ms; mx_key = 0; sp_key = 0; mc_held = 0; hold_key = HK_UP;
                continue;
            }
            sw_turned_ms = fm1_ms;
            if (i < 4u && mx_key && km == KM_MIXER) {   /* a MIXER key held: KNOB 1, its sound's level */
                uint32_t k = mx_level(mx_key - 1u);
                mx_turned = 1;
                if (i == 0u && k < K_COUNT) { v = (int32_t)knob[k] + st; knob[k] = (uint8_t)(v < 0 ? 0 : v > (int32_t)K_MAX[k] ? (int32_t)K_MAX[k] : v); }
                continue;
            }
            if (i < 4u && hold_key) {                   /* HOLD held: a turn, either way, flips line A-D: held, or let go (Theo
                                                         * 2026-12-22). Its clicks are one turn till the knob rests. From nothing
                                                         * held, a turn at once: right, this line alone; left, all but this one */
                const uint32_t same = (hk_turned >> i) & 1u && fm1_ms - hk_turn_ms[i] < HK_REST_MS;
                hk_turned |= 1u << i; hk_turn_ms[i] = fm1_ms;
                if (hold_key == HK_CAUGHT && !hk_time) ln_hold_to(st > 0 ? 1u << i : 15u & ~(1u << i));
                else if (!same) ln_hold_to(ln_want() ^ 1u << i);
                hold_key = HK_KNOBS;
                knob[K_LINE] = (uint8_t)i;                      /* (LINE on it: let go, KNOB 2 is its SPEED) */
                hk_to_time();
                sw_turned = 0;
                continue;
            }
            if (i < 4u && sp_key) {                     /* SPEED held: line A-D's SPEED, a step a click, from any page */
                int32_t v = (int32_t)ln_speed[i] + st;
                if (knob[K_CHARACTER] == DC_DIGITAL) { sp_key = 2u; continue; }   /* (no speed there: the corners say so) */
                ln_speed[i] = (uint8_t)(v < 0 ? 0 : v > (int32_t)SPEEDS - 1 ? (int32_t)SPEEDS - 1 : v);
                sp_key = 2u; ln_shown = 99u; sw_turned = 0;
                continue;
            }
            if (i < 4u && mc_held) {                    /* a macro key held: its move */
                uint32_t mm = (mc_held >> mc_last) & 1u ? mc_last : (uint32_t)__builtin_ctz(mc_held);
                float a = mc_amt[mm][i] + (float)st * (1.0f / MC_STEPS);
                mc_amt[mm][i] = a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a;
                sw_turned = 0;
                continue;
            }
            if (i < 4u && sw_page == PG_ABOUT) { if (i == 1u && ab_usb) ab_usb_turn(st, HELP_LINES); if (!i && !ab_step(st)) { int32_t top = 1 + OX_N; ab_view = st > 0 ? (ab_view < top ? ab_view + 1 : top) : (ab_view > -1 ? ab_view - 1 : -1); } sw_turned = 0; continue; }
            if (i < 4u && sw_page == PAGE_PERFORM) {    /* PERFORM: KEY, KNOB, TARGET, DEPTH */
                mc_edit_turned = i + 1u;
                if (i == 0u) { v = (int32_t)mc_edit_key + st; mc_edit_key = (uint32_t)(v < 0 ? 0 : v > (int32_t)MACROS - 1 ? (int32_t)MACROS - 1 : v); }
                else if (i == 1u) { v = (int32_t)mc_edit_slot + st; mc_edit_slot = (uint32_t)(v < 0 ? 0 : v > 3 ? 3 : v); }
                else if (i == 2u) {
                    v = (int32_t)mc_dest[mc_edit_key][mc_edit_slot];
                    do { v += st > 0 ? 1 : -1; } while (v >= 0 && v < (int32_t)K_COUNT && sw_no_macro((uint32_t)v));
                    if (v >= 0 && v < (int32_t)K_COUNT) mc_dest[mc_edit_key][mc_edit_slot] = (uint8_t)v;
                } else {
                    v = (int32_t)mc_depth[mc_edit_key][mc_edit_slot] + 5 * st;
                    mc_depth[mc_edit_key][mc_edit_slot] = (int8_t)(v < -100 ? -100 : v > 100 ? 100 : v);
                }
                sw_turned = 0;
                continue;
            }
            k = i < 4u ? sw_page * 4u + i : i == 4u ? K_CHORD : K_ENGINE;
            if (k == K_BS_MOVE && (UI_BTNS >> SW_BTN_SAVE) & 1u && knob[K_BS_MODE] != BM_STEPS) {   /* SAVE + WANDER: a new line */
                bs_reroll(st);
                sw_turned = k + 1u; sw_turned_ms = fm1_ms;
                continue;
            }
            uint8_t was = knob[k];
            if (i < 4u && (UI_BTNS >> SW_BTN_OCTDN) & 1u) od_used = 1;   /* (OCT- held to turn: no octave) */
            if (i < 4u && (UI_BTNS >> SW_BTN_OCTDN) & 1u && sw_is_fine(k)) {   /* FINE: eighths */
                v = 8 * (int32_t)knob[k] + (int32_t)knob_f[k] + st;
                v = v < 0 ? 0 : v > 8 * (int32_t)K_MAX[k] ? 8 * (int32_t)K_MAX[k] : v;
                knob[k] = (uint8_t)(v >> 3); knob_f[k] = (uint8_t)(v & 7);
            } else if (k == K_DR_BANK) {               /* (TECHNO first after OFF) */
                v = (int32_t)DR_BANK_AT[knob[k] & 3u] + st;
                knob[k] = DR_BANK_OF[v < 0 ? 0 : v > 3 ? 3 : v];
            } else if (k == K_ST_STEP || k == K_BT_STEP) {   /* STEP: round the record, past the last place to 1:1 */
                int32_t n = (int32_t)(k == K_ST_STEP ? lp_places() : bt_places());
                v = (int32_t)knob[k];
                if (k == K_BT_STEP && !((UI_BTNS >> SW_BTN_OCTDN) & 1u)) {   /* BASS PLACE: a 16th a click; FINE (OCT-
                                                         * held): a 32nd. From a 32nd, a click goes to the 16th either side */
                    if (v & 1) v += st > 0 ? 1 + 2 * (st - 1) : -1 + 2 * (st + 1);
                    else v += 2 * st;
                } else v += st;
                v = (v % n + n) % n;
                knob[k] = (uint8_t)v;
            } else if (k == K_FD_TGT) {                 /* SETS: round, so the key actions are just left of the first setting; no empty place */
                const int32_t n = (int32_t)K_MAX[k] + 1;
                v = (((int32_t)knob[k] + st) % n + n) % n;
                while (v < (int32_t)K_FD_SLOT && sw_spare((uint32_t)v)) v += st > 0 ? 1 : -1;
                knob[k] = (uint8_t)v;
            } else {
                v = (int32_t)knob[k] + st;
                if ((k == K_ST_ROOT || k == K_BT_NOTE) && !knob[k] && st > 0) {   /* a new step: from the last pitch */
                    v = st - 1 + (k == K_BT_NOTE ? bt_last ? (int32_t)bt_last : BT_ROOT : st_last ? (int32_t)st_last : (int32_t)sw_root - 35);
                    if (v < 1) v = 1;
                    pl_new = (uint8_t)(k + 1u);
                }
                v = v < 0 ? 0 : v > (int32_t)K_MAX[k] ? (int32_t)K_MAX[k] : v;
                knob[k] = (uint8_t)v;
            }
            if (k >= K_SCALE && k <= K_STACK && knob[k] != was) knob[K_CHORD] = CH_SCALE;   /* (else it would do nothing) */
            sw_turned = k + 1u;
            if (k == K_ENGINE) sw_apply();              /* (VOICE's four follow the engine at once) */
        }
    }
    /* SAVE tapped (let go within 0.5 s, nothing else touched): PRESETS, or from there the page before. Its LED: PRESETS */
    if ((rel >> SW_BTN_SAVE) & 1u && sv_tap && !sv_held) {
        sv_tap = 0;
        if (fm1_ms - sv_ms < 500u) {
            sw_page = sw_page == PG_PRESETS ? sv_page : PG_PRESETS;
            sw_turned = 0; sw_turned_ms = fm1_ms;
        }
    }
    sv_card = sv_held && sv_tap && fm1_ms - sv_ms >= 500u;
    if (sw_page != PG_PRESETS) sv_page = sw_page;
    fm1_led_key(SW_BTN_SAVE, sw_page == PG_PRESETS);
    for (i = 0; i < MV_COUNT + MACROS + 2u; i++) {      /* HOLD and REVERSE light their keys while on; a macro */
        uint32_t k, p = 0, on;                          /* key while its moves are in; DRUMS and BASS while muted */
        if (km == KM_MIXER) {                           /* MIXER: lit while its sound plays; waiting for the bar: blinks */
            if (i >= 7u) on = knob[K_LON_A + i - 7u] != 0u;
            else on = mu_pend && ((mu_want ^ mu_on) & MX_BIT[i]) ? (fm1_ms >> 6) & 1u : !(mu_on & MX_BIT[i]);
        } else if (i < MV_COUNT) on = (i == MV_HOLD && (hq_pend ? (fm1_ms >> 6) & 1u : ln_held())) || (i == MV_REVERSE && sw_rev) ||   /* (waiting: blinks) */
                             (i == MV_SPEED && (sp_key || (ln_held() && knob[K_CHARACTER] != DC_DIGITAL && (ln_st(0) || ln_st(1) || ln_st(2) || ln_st(3))))) ||   /* (SPEED: a line off its pitch) */
                             (i == MV_THROW && (E.throw_armed || E.drums.throw_armed || E.drums.spring_armed));   /* (THROW: while a throw waits) */
        else if (i > MV_COUNT + MACROS) on = br_on;    /* (BRAKE: lit while it slows) */
        else if (i == MV_COUNT + MACROS) {
            uint32_t b = MU_DRUMS;
            on = mu_pend && ((mu_want ^ mu_on) & b) ? (fm1_ms >> 6) & 1u : (mu_on & b) != 0u;
        } else {
            uint32_t j;
            on = (mc_held >> (i - MV_COUNT)) & 1u;
            for (j = 0; j < 4u; j++) on |= mc_amt[i - MV_COUNT][j] > 0.0f;
        }
        for (k = 0; k < 27u; k++)
            if (sw_key_black(k) && p++ == i)
                fm1_led_key(14u + k, (int)on);
    }
    for (i = 0; i < K_COUNT; i++) {                     /* MIDI CCs (sw_midi): a knob's range from 0..127 */
        uint32_t v = sw_cc_knob[i];
        if (!v) continue;
        sw_cc_knob[i] = 0;
        knob[i] = (uint8_t)(((v - 1u) * K_MAX[i] + 63u) / 127u); knob_f[i] = 0;
        if (i >= K_SCALE && i <= K_STACK) knob[K_CHORD] = CH_SCALE;
        sw_turned = i + 1u; sw_turned_ms = fm1_ms; sw_cc_turned = sw_turned;
    }
    if (sw_cc_speed) {                                  /* FADERS' SPEED: the middle, their own pitch; nothing held (or DIGITAL): nothing */
        uint32_t v = sw_cc_speed;
        sw_cc_speed = 0;
        if (ln_want() && knob[K_CHARACTER] != DC_DIGITAL) {
            ln_all = (uint8_t)(((v - 1u) * (SPEEDS - 1u) + 63u) / 127u);
            ln_shown = 99u;
            sw_turned = K_LTIME + 1u; sw_turned_ms = fm1_ms; sw_cc_turned = sw_turned;   /* (TIME's four for a moment, as any CC) */
        }
    }
    if (sw_cc_hold) { ln_hold_to(sw_cc_hold == 2u ? 15u : 0u); sw_cc_hold = 0; }
    for (i = 0; i < 4u; i++)
        if (sw_cc_line[i]) { ln_hold_to(sw_cc_line[i] == 2u ? ln_want() | 1u << i : ln_want() & ~(1u << i)); sw_cc_line[i] = 0; }
    if (hq_pend && !sw_groove) { hq_pend = 0; ln_hold_apply(hq_want); }   /* (stopped while waiting: now) */
    if (mu_pend && !sw_groove) { mu_pend = 0; mu_on = mu_want; }
    for (i = 0; i < 2u; i++)                            /* MUTE's CCs: at once (the sequencer sending them keeps the time) */
        if (sw_cc_mute[i]) {
            uint32_t b = i ? MU_BASS : MU_DRUMS, on = sw_cc_mute[i] == 2u ? b : 0u, w = (mu_wants() & ~b) | on;
            mu_pend = 0; mu_on = (uint8_t)((mu_on & ~b) | on);   /* (the other part's wait goes on) */
            if (w != mu_on) { mu_want = (uint8_t)w; mu_pend = 1; }
            sw_cc_mute[i] = 0;
        }
    if (sw_cc_rev) { sw_rev = sw_cc_rev == 2u; sw_cc_rev = 0; }
    {   /* GROOVE's TEMPO: turned, it sets the tempo (not while a clock is followed); else it shows TAP's or the clock's */
        static uint32_t shown = 999u;
        uint32_t f = sw_f16, bpm = (WX_BPM_F16 + f / 2u) / f, kb = bpm < 40u ? 0u : bpm > 240u ? 200u : bpm - 40u;
        if (shown != 999u && knob[K_TEMPO] != shown && !sw_sync) sw_f16 = WX_BPM_F16 / (knob[K_TEMPO] + 40u);
        else knob[K_TEMPO] = (uint8_t)kb;
        shown = knob[K_TEMPO];
    }
    {   /* the delay lines follow the tempo, smoothed; a change under 0.3 % is let be (a clock's jitter would bend
         * TAPE's echoes all the time) */
        float s16 = (float)sw_f16 * (1.0f / (256.0f * WX_SRF)), d = s16 - sw_step_s;
        if (fm_fabsf(d) > 0.003f * sw_step_s) sw_step_s += d * (fm_fabsf(d) > 0.05f * sw_step_s ? 1.0f : 0.25f);
    }
    sw_apply();
    if (fm1_ms - load_ms >= 500u) { load_ms = fm1_ms; sw_cpu_peak_q8 = sw_cpu_q8; }
    if (!ui_shut) { sw_draw(); UI_SHOWN(); }
    while (fm1_ms - m < 15u) {}
}

/* ---- the audio interrupt's hooks ---- */

static void app_audio_half(void) {}
static volatile uint32_t sw_q8;
static uint32_t sw_step, sw_bars;                         /* the bar's clock: frames into the 16th (Q8), the 16th */
SW_INLINE uint32_t sw_pos16(void)                       /* where in the bar: 65536 a bar */
{
    uint32_t f = sw_f16;
    return (uint32_t)((float)(sw_step * f + (sw_q8 < f ? sw_q8 : f - 1u)) * (65536.0f / 16.0f) / (float)f) & 0xFFFFu;
}
/* The record turns with the bar while PLAY (or a clock) runs. Stopped, it slows down evenly to the next bar line
 * (the one after if that is too near to stop by), so it rests with the label upright, where PLAY starts the bar.
 * BRAKE: it stops in rv_brake_s, evenly, wherever that leaves it */
static float rv_pos, rv_v, rv_a, rv_left;               /* bars (0..1); bars/s; bars/s/s; bars left to the line */
static float rv_vrun;                                   /* bars/s as PLAY last turned it (the needle's crackle: rv_v / this) */
static uint32_t rv_run;                                 /* 0 still, 1 turning with the bar, 2 slowing down */
SW_INLINE void sw_vis_turn(uint32_t f)
{
    const float dt = (float)BLOCK / WX_SRF;
    if (sw_groove) {
        rv_brake_s = 0.0f;
        rv_pos = (float)sw_pos16() * (1.0f / 65536.0f);
        rv_v = WX_SRF * 256.0f / (16.0f * (float)f);
        rv_vrun = rv_v;
        rv_run = 1;
        return;
    }
    if (!rv_run) return;
    if (rv_run == 1) {
        if (rv_brake_s > 0.0f) {                        /* (BRAKE) */
            rv_left = 0.5f * rv_v * rv_brake_s;
            rv_a = rv_v / rv_brake_s;
        } else {
            rv_left = 1.0f - rv_pos;
            if (rv_left < 0.15f) rv_left += 1.0f;
            rv_a = rv_v * rv_v / (2.0f * rv_left);
        }
        rv_run = 2;
    }
    float s = rv_v * dt;
    rv_v -= rv_a * dt;
    if (rv_v <= 0.0f || s >= rv_left) {                 /* at rest: on the bar line, or where the BRAKE left it */
        rv_pos += rv_left; rv_pos -= fm_floorf(rv_pos); if (rv_pos > 0.9999f) rv_pos = 0.0f;
        rv_v = 0.0f; rv_run = 0; return;
    }
    rv_pos += s; rv_left -= s;
    if (rv_pos >= 1.0f) rv_pos -= 1.0f;
}
SW_INLINE uint32_t sw_vpos16(void) { return (uint32_t)(rv_pos * 65536.0f) & 0xFFFFu; }   /* the record's turn */
static uint32_t rv_lead16(uint32_t ms)                 /* how far the record turns in ms (65536 a bar), as it is turning now */
{
    float t = (float)ms * 0.001f, v = rv_v, d;
    if (rv_run == 1u) d = v * t;
    else if (rv_run == 2u) {                            /* slowing to the bar line: no further than it */
        d = v * t - 0.5f * rv_a * t * t;
        if (d > rv_left) d = rv_left;
        if (d < 0.0f) d = 0.0f;
    } else return 0u;
    return (uint32_t)(d * 65536.0f) & 0xFFFFu;
}
static float sw_L[BLOCK] SW_POOL, sw_R[BLOCK] SW_POOL;   /* (the pool: written each block before read; .bss is full) */
/* The chord's voices are most of the audio's time, so the FM-1's second core (CPU1) renders some of them while this core
 * renders the rest: as many as let both finish together (sw_share). It was half each, but CPU1 has the drums, bass, pad,
 * reverb and tape too, so this core waited for it (Theo 2026-12-26: LOAD 88 % and over on SEL's pages). CPU1 runs only RAM code: this kernel and chord_voices are in
 * .audio_text, with every helper inlined (tools/audio_calls.py checks it). If CPU1 is offline, busy,
 * faulted or stalled, this core renders every voice: one core, as before. */
static float sw_cl[BLOCK] SW_POOL, sw_cr[BLOCK] SW_POOL, sw_L1[BLOCK] SW_POOL, sw_R1[BLOCK] SW_POOL;   /* (the same) */
static volatile int sw_held;                             /* (engine_held, read before CPU1 takes the voices) */
static uint32_t sw_voice_t;                             /* a voice's time, the last block (fm1_aw_ticks: inlined; fm1_ticks may be a call to flash) */
static volatile uint32_t sw_side_t, sw_which1;          /* engine_side's, on CPU1; the voices CPU1 has this block, a bit each */
static inline __attribute__((always_inline)) uint32_t sw_share(uint32_t n, uint32_t voice, uint32_t side)   /* of n voices, how many are CPU1's:
                                                         * (n - k) voices here, k and the side there, as near even as whole voices go */
{
    const uint32_t all = n * voice;
    if (!voice) return n >> 1;                          /* (not timed yet) */
    return all <= side ? 0u : (all - side + voice - 1u) / (2u * voice);   /* (a half: here, it is the core whose time is sure) */
}
static SW_HOT void sw_core1(void *ctx)                  /* CPU1: its half of the voices, then the drums, bass, pad, the
                                                         * last block's reverb and tape (engine_side) */
{
    (void)ctx;
    for (int i = 0; i < BLOCK; i++) { sw_L1[i] = 0.0f; sw_R1[i] = 0.0f; }
    chord_voices(&E.chord, sw_L1, sw_R1, BLOCK, sw_which1);
    const uint32_t t = fm1_aw_ticks();
    engine_side(&E, sw_held);
    sw_side_t = fm1_aw_ticks() - t;
}
static SW_HOT void sw_render(void)
{
    int i, on1;
    for (i = 0; i < BLOCK; i++) { sw_cl[i] = 0.0f; sw_cr[i] = 0.0f; }
    chord_prep(&E.chord, BLOCK);                        /* control rate: before CPU1 reads it */
    sw_held = engine_held(&E);
    reverb_ready(&E.reverb);                            /* (so CPU1 never sets the reverb up from flash) */
    uint32_t live = 0, there = 0, n = 0, k, t;
    for (i = 0; i < VOICES; i++) if (E.chord.v[i].on) { live |= 1u << i; n++; }
    k = sw_share(n, sw_voice_t, sw_side_t); n -= k;      /* (n: this core's) */
    for (i = VOICES - 1; i >= 0 && k; i--) if (live >> i & 1u) { there |= 1u << i; k--; }
    sw_which1 = there;
    on1 = audio_worker_submit(sw_core1, 0);
    t = fm1_aw_ticks();
    chord_voices(&E.chord, sw_cl, sw_cr, BLOCK, on1 ? live & ~there : live);
    t = fm1_aw_ticks() - t;
    if (on1 && n && t) sw_voice_t = t / n;
    if (on1 && audio_worker_join()) {
        for (i = 0; i < BLOCK; i++) { sw_cl[i] += sw_L1[i]; sw_cr[i] += sw_R1[i]; }
        sw_cores = 2;
    } else {
        if (on1) engine_side_lost();                    /* (a stalled CPU1: its half block dropped, once; then CPU0 alone) */
        else engine_side(&E, sw_held);                  /* (one core: CPU0 does CPU1's part too) */
        sw_cores = 1;
    }
    chord_grit(&E.chord, sw_cl, sw_cr, BLOCK);
    engine_main(&E, sw_cl, sw_cr, sw_L, sw_R);
}
/* ---- the MIDI follower: USB and TRS MIDI in, all channels (the platform's ring, timed: each event plays at its own
 * block, a fixed ~6 ms after it came, as in Tessera).
 *   Clock (24 a beat): the bar follows its pulses, six a 16th; the tempo is their interval, smoothed, and sets the
 *     record, PLAY's groove and the delay lines' times. No pulses for half a second: the bar runs on alone, at the
 *     last tempo.
 *   Start: PLAY from the top; Continue: PLAY from where it is; Stop: PLAY off. Song Position: where the next pulse
 *     lands.
 *   Notes: a chord stabs (its lowest note is the root; the notes of a chord gathered for 3 ms); all released: the
 *     stab released. With PLAY on (a pattern but HAND), notes set the groove's root, as the keys do.
 *   CCs: 12 FEEDBACK, 13 SEND, 14 ECHO TONE, 15 ROUTE, 16 CHORD, 17 ENGINE, 18 SPREAD, 19 INVERSION, 74 CUTOFF,
 *     71 RESO, 73 ATTACK, 75 DECAY, 72 RELEASE, 76 LFO RATE, 77 LFO DEPTH, 91 REVERB, 93 CHORUS, 94 DRIVE, 95 GRIT;
 *     20 THROW, 21 HOLD, 22 REVERSE, 23 PURGE, 24-27 HOLD line A-D, 28 MUTE DRUMS, 29 MUTE BASS (64 and up: on / do it).
 *     123: all notes off. ---- */
/* ---- MIDI OUT (GLO): to the computer, over USB (the FM-1's TRS jack takes MIDI in only). From the audio interrupt,
 * as the platform's midi_out_event wants. CLOCK: 24 a quarter note from Soft Wax's own tempo, always while ON, Start on
 * the bar's top when PLAY starts, Stop when it stops; none while Soft Wax follows a clock (it would go back to where it
 * came from). NOTES: the stabs (each stab's notes on, the last's off), then the bass, then the drums on channel 10
 * (General MIDI's notes, a short note each) ---- */
static void cw_stab(int root, const float *f, int n, float vel);   /* sw_crow.c: the events crow hears of */
static void cw_bass(int note, float vel);
static void cw_drum(uint32_t k);
static void cw_step(uint32_t step);
static void cw_tick(void);
static uint8_t mo_cn[CHORD_MAX], mo_cn_n, mo_cn_ch, mo_cn_to;   /* the stab's notes sent, on their channel, to its devices */
static uint8_t mo_bn, mo_bn_ch, mo_bn_to;               /* the bass note sent + 1 (0: none) */
static int32_t mo_bn_left;                              /* its samples to go (a held note: < 0) */
static uint8_t mo_dn;                                   /* the drums sent (bits KICK SNARE HATS PERC), their notes, channels */
static uint8_t mo_dnote[DR_N], mo_dch[DR_N], mo_dto[DR_N];
static int32_t mo_dn_left;
static uint32_t mo_pc;                                  /* clock pulses sent in this 16th (6: all) */
static uint8_t mo_play;                                 /* Start sent, no Stop since */
static const uint8_t MO_SN[SN_TYPES] = {76, 77, 75, 37, 40, 38};   /* BLOCK WOOD CLAVE STICK RIM SNARE: GM's nearest */
static const uint8_t MO_PC[PC_TYPES] = {76, 77, 47, 45, 70};       /* TICK WOOD LOW TOM SHAKER */
/* where a part goes: the USB host's ports as cable bits (0: all; to a computer always 0, its one cable) */
static uint32_t mo_bits(uint32_t dev)                   /* dev 0: all, 1 .. 4: DEV 1 .. 4 */
{
#if MELODEE_USB_HOST
    if (uh.on && dev) return 1u << ((dev - 1u) & 3u);
#endif
    (void)dev;
    return 0u;
}
static void mo_send_to(uint32_t to, uint32_t st, uint32_t d1, uint32_t d2)
{
    mon_midi(&mon_mout, st, d1, d2);
    midi_out_event((st >> 4) | (to & 15u) << 4 | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24);   /* (USB MIDI: cable, CIN, the bytes) */
}
static void mo_rt(uint32_t b) { mon_midi(&mon_mout, b, 0, 0); midi_out_event(0x0Fu | b << 8); }   /* a realtime byte: clock, Start, Stop (to all) */
static void mo_chord_off(void)
{
    uint32_t i;
    for (i = 0; i < mo_cn_n; i++) mo_send_to(mo_cn_to, 0x80u | mo_cn_ch, mo_cn[i], 0);
    mo_cn_n = 0;
}
static int an_degrees(int note, int d);                 /* (answer.c: a note moved d steps along SCALE) */
static int pd_notes(float *f, int n)                    /* the pad's notes: PITCH's steps along SCALE (0: as they are); OCT- / OCT+ */
{                                                       /* move the stabs only, the pad stays put (Theo 2026-12-20) */
    int d = PD_DEG[sw_kv[K_PD_PITCH] < PD_INTS ? sw_kv[K_PD_PITCH] : PD_INT0], i;
    float o = 12.0f * (float)pd_octv;
    for (i = 0; i < n; i++) f[i] = d ? (float)an_degrees((int)(f[i] - o + 0.5f), d) : f[i] - o;
    return n;
}
/* PAD 3, EVOLVE (Theo 2026-12-21): on each bar line while PLAY runs, the pad may move away from the chord played (home)
 * and back, a phrase (PAD PHRASE: 4, 8 or 16 bars, counted from PLAY) at a time, along SCALE. A phrase's first bar is
 * home, its last leans home (only a voicing or colour there). EVOLVE opens the moves in steps (EV_FROM): 1 voicings (the
 * lowest note up an octave, the highest down), 6 colour (the third a scale step up: sus4; down: sus2; the root up to
 * the ninth, rootless under the bass), 11 shades (every note a scale third up or down: Cm7 to EbMAJ7 or AbMAJ7), 16 drift (a fourth or a
 * fifth up, a step down: Fm7, Gm7, Bb7). Higher, a bar moves more often. Never the same move twice running. The moves
 * are relative to whatever chord plays, and seeded from the phrase's number and the settings, so a preset plays the
 * same from PLAY. Only while the pad sounds (pad_retune); the bass stays on the root played. 0: the pad as before.
 * Clash-free (Theo 2026-12-21: the stabs keep the chord played, and a move a semitone from them was too dissonant;
 * moving the stabs too changed the progression): a moved note a semitone from any of the stab's notes or the root is
 * left out (ev_try). A move left with under two notes, or with nothing new, isn't used: from Cm7 the shades and drifts
 * keep their new F or their upper part (EbMAJ7: Eb G Bb; Fm7: F C Eb) */
enum { EVM_HOME, EVM_INV_UP, EVM_INV_DN, EVM_SUS4, EVM_SUS2, EVM_NINE, EVM_SH_UP, EVM_SH_DN, EVM_FOURTH, EVM_FIFTH, EVM_STEP_DN, EVM_N };
static const uint8_t EV_FROM[EVM_N] = {0, 1, 1, 6, 6, 6, 11, 11, 16, 16, 16};
static const int8_t EV_DEG[EVM_N] = {0, 0, 0, 0, 0, 0, 2, -2, 3, 4, -1};   /* (the whole chord along SCALE) */
static volatile uint8_t ev_move;                        /* the pad's move now (EVM_HOME: the chord played) */
static int ev_apply(uint32_t m, int root, float *f, int n)   /* move m on the chord's notes (low to high); root: its root */
{
    int i, lo = 0, hi = 0, rp = ((root % 12) + 12) % 12;
    if (m == EVM_HOME || n < 1) return n;
    for (i = 1; i < n; i++) { if (f[i] < f[lo]) lo = i; if (f[i] > f[hi]) hi = i; }
    if (m == EVM_INV_UP && n > 1) f[lo] += 12.0f;
    else if (m == EVM_INV_DN && n > 1) f[hi] -= 12.0f;
    else if (m == EVM_SUS4 || m == EVM_SUS2) {          /* the third (3 or 4 above the root): a scale step up or down */
        for (i = 0; i < n; i++) {
            int nt = (int)(f[i] + 0.5f), iv = ((nt % 12) - rp + 12) % 12;
            if (iv == 3 || iv == 4) { f[i] = (float)an_degrees(nt, m == EVM_SUS4 ? 1 : -1); break; }
        }
    } else if (m == EVM_NINE) {                         /* the root (its lowest) up to the ninth: rootless, the bass has it */
        for (i = 0; i < n; i++) if ((((int)(f[i] + 0.5f) % 12) + 12) % 12 == rp) { f[i] = (float)(an_degrees((int)(f[i] + 0.5f), 1) + 12); break; }
    } else if (EV_DEG[m]) for (i = 0; i < n; i++) f[i] = (float)an_degrees((int)(f[i] + 0.5f), EV_DEG[m]);
    return n;
}
static uint32_t ev_pcs(const float *f, int n) { uint32_t m = 0; for (int i = 0; i < n; i++) m |= 1u << ((((int)(f[i] + 0.5f)) % 12 + 12) % 12); return m; }
static int ev_try(uint32_t m, int root, float *f, int *rt)   /* the chord on root with move m, clash-free: its notes (0: m
                                                         * not usable here: the chord played is in f then); *rt its root */
{
    int n = chord_notes(&E.chord.p, root, f), i, k = 0;
    uint32_t home, near, got;
    if (E.chord.p.own && n) { int lo = (int)(f[0] + 0.5f); for (i = 1; i < n; i++) if ((int)(f[i] + 0.5f) < lo) lo = (int)(f[i] + 0.5f); root = lo; }   /* (NOTES: its lowest) */
    if (rt) *rt = root;
    if (m == EVM_HOME || n < 1) return n;
    home = ev_pcs(f, n) | 1u << ((root % 12 + 12) % 12);
    near = (home << 1 | home >> 1 | home << 11 | home >> 11) & 0xFFFu & ~home;   /* (a semitone from the stab or the root) */
    {
        float g[CHORD_MAX];
        for (i = 0; i < n; i++) g[i] = f[i];
        n = ev_apply(m, root, g, n);
        for (i = 0; i < n; i++) if (!((near >> ((((int)(g[i] + 0.5f)) % 12 + 12) % 12)) & 1u)) g[k++] = g[i];
        got = ev_pcs(g, k);
        if (k < 2 || (m > EVM_INV_DN && got == (home & ev_pcs(f, n)))) return 0;   /* (too thin, or nothing new) */
        for (i = 0; i < k; i++) f[i] = g[i];
    }
    if (rt) {                                           /* its root: moved with it if kept, else the root if kept, else its lowest */
        int r2 = EV_DEG[m] ? an_degrees(root, EV_DEG[m]) : root, lo = 0;
        for (i = 1; i < k; i++) if (f[i] < f[lo]) lo = i;
        *rt = (got >> ((r2 % 12 + 12) % 12)) & 1u ? r2 : (got >> ((root % 12 + 12) % 12)) & 1u ? root : (int)(f[lo] + 0.5f);
    }
    return k;
}
static int pd_build(int root, float *f)                 /* the pad's notes for a chord on root: EVOLVE's move, PITCH, OCT */
{
    int n = ev_try(ev_move, root, f, 0);
    if (!n) n = ev_try(EVM_HOME, root, f, 0);
    return pd_notes(f, n);
}
static void ev_bar(void)                                /* a bar line, PLAY on: this bar's move (and the pad to it) */
{
    uint32_t amt = sw_kv[K_PD_EVOLVE] > 20u ? 20u : sw_kv[K_PD_EVOLVE], len = 4u << (sw_kv[K_PD_EPHRASE] > 2u ? 2u : sw_kv[K_PD_EPHRASE]);
    uint32_t bar = sw_bars % len, was = ev_move, m = EVM_HOME;
    if (amt && bar) {
        uint32_t h = (sw_bars / len) * 0x9E3779B1u ^ bar * 0x85EBCA77u ^ (amt | len << 5 | sw_kv[K_KEY] << 10 | sw_kv[K_SCALE] << 14 | sw_kv[K_CHORD] << 18) * 0xC2B2AE3Du;
        h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
        if (h % 100u < (bar == len - 1u ? 15u : 30u) + 3u * amt) {   /* (a bar moves; the last, less often) */
            uint32_t k, c = 0, top = bar == len - 1u ? 6u : amt, ok = 0, now;   /* (the last bar: voicings and colour at most) */
            float f[CHORD_MAX];
            int n = ev_try(was, E.chord.root, f, 0);
            now = n ? ev_pcs(f, n) : 0u;                /* (what sounds now: a move that sounds the same isn't one) */
            for (k = 1; k < EVM_N; k++) {
                if (EV_FROM[k] > amt || EV_FROM[k] > top || k == was || !(n = ev_try(k, E.chord.root, f, 0))) continue;
                if (k > EVM_INV_DN && ev_pcs(f, n) == now) continue;
                ok |= 1u << k; c++;
            }
            if (c) {                                    /* (the moves that are clash-free on the chord now) */
                uint32_t pick = (h >> 8) % c;
                for (k = 1; k < EVM_N; k++) if ((ok >> k) & 1u && !pick--) { m = k; break; }
            }
        }
    }
    ev_move = (uint8_t)m;
    if (m != was && (E.pad.level > 0.0f || cw_pad_on())) { float f[CHORD_MAX]; pad_retune(&E.pad, f, pd_build(E.chord.root, f)); }
}
static void ev_name(char *v)                            /* PAD EVOLVE's value: the pad's chord, as CHORD names them (M7 minor, MAJ7) */
{
    static const char *const MIN[4] = {"M", "M7", "M9", "M7b5"}, *const MAJ[5] = {"", "7", "MAJ7", "MAJ9", "ADD9"};
    float f[CHORD_MAX];
    int n, i, r = (int)E.chord.root, rp, has[12] = {0};
    const char *q;
    if (!sw_kv[K_PD_EVOLVE]) { str_cpy(v, "OFF", 4); return; }
    if (E.pad.level <= 0.0f || E.pad.keep <= 0) { str_cpy(v, "-", 2); return; }
    if (ev_move == EVM_HOME) { str_cpy(v, "HOME", 5); return; }
    n = ev_try(ev_move, r, f, &r);
    if (!n) { str_cpy(v, "HOME", 5); return; }          /* (not usable on this chord: the pad is home) */
    rp = ((r % 12) + 12) % 12;
    for (i = 0; i < n; i++) has[(((int)(f[i] + 0.5f) % 12) - rp + 12) % 12] = 1;
    if (has[3] && !has[4]) q = has[6] && !has[7] ? MIN[3] : has[2] && (has[10] || has[11]) ? MIN[2] : has[10] || has[11] ? MIN[1] : MIN[0];
    else if (has[4]) q = has[11] ? (has[2] ? MAJ[3] : MAJ[2]) : has[10] ? MAJ[1] : has[2] ? MAJ[4] : MAJ[0];
    else q = has[5] ? "SUS4" : has[2] ? "SUS2" : has[10] ? "7NO3" : "5";
    str_cpy(v, NOTE_NAME[rp], 3); str_cpy(v + str_len(v), q, 6);
}
static void sw_stab_x(int root, float vel, int pad)     /* a stab: the engine's, the pad's (not ANSWER's repeats), its notes out */
{
    if (!(mu_on & MU_STAB)) engine_stab(&E, root, vel);   /* (MIXER: STAB muted, its MIDI chords too; the pad follows on) */
    if (!(mu_on & MU_STAB)) { float f[CHORD_MAX]; int n = chord_notes(&E.chord.p, root, f); cw_stab(root, f, n > E.chord.room ? E.chord.room : n, vel); }
    if (pad && (E.pad.level > 0.0f || E.pad.track)) { float f[CHORD_MAX]; pad_chord(&E.pad, f, pd_build(root, f)); }
    mo_chord_off();
    if (sw_kv[K_MO_CHORDS] != MO_OFF && !(mu_on & MU_STAB)) {
        float f[CHORD_MAX];
        int n = chord_notes(&E.chord.p, root, f), i, j;
        uint32_t v = (uint32_t)(vel * 127.0f + 0.5f);
        if (n > E.chord.room) n = E.chord.room;         /* (the notes the engine plays) */
        mo_cn_ch = (uint8_t)(sw_kv[K_MO_CH] & 15u);
        mo_cn_to = (uint8_t)mo_bits(sw_kv[K_MO_CHORDS] - 1u);
        for (i = 0; i < n; i++) {
            int nt = (int)(f[i] + 0.5f);
            if (nt < 0 || nt > 127) continue;
            for (j = 0; j < mo_cn_n && mo_cn[j] != nt; j++) {}
            if (j < mo_cn_n) continue;                  /* (one note once) */
            mo_cn[mo_cn_n++] = (uint8_t)nt;
            mo_send_to(mo_cn_to, 0x90u | mo_cn_ch, (uint32_t)nt, v < 1u ? 1u : v > 127u ? 127u : v);
        }
    }
}
static void sw_stab(int root, float vel) { sw_stab_x(root, vel, 1); }
static void sw_retune(void)                             /* the chord's notes changed: the sounding chord and the pad glide to them */
{
    float f[CHORD_MAX];
    chord_retune(&E.chord);
    pad_retune(&E.pad, f, pd_build(E.chord.root, f));
}
static void sw_release(void) { engine_release(&E); mo_chord_off(); }
static void mo_bass_off(void) { if (mo_bn) { mo_send_to(mo_bn_to, 0x80u | mo_bn_ch, mo_bn - 1u, 0); mo_bn = 0; } }
static void sw_bass_note(int note, float vel, int hold) /* the bass: Soft Wax's (PARTS: BASS OUT SOFT WAX or BOTH), out (MIDI, BOTH) */
{
    uint32_t to = sw_kv[K_MP_BASS];
    if (mp_own(to)) bass_note(&E.bass, note, vel, hold);
    if (note >= 0 && note < 128) cw_bass(note, vel);
    mo_bass_off();
    if (mp_out(to) && note >= 0 && note < 128) {
        uint32_t v = (uint32_t)(vel * 110.0f + 0.5f);
        mo_bn_ch = (uint8_t)(sw_kv[K_MP_BCH] & 15u);
        mo_bn_to = (uint8_t)mo_bits(mp_dev(to));
        mo_send_to(mo_bn_to, 0x90u | mo_bn_ch, (uint32_t)note, v < 1u ? 1u : v);
        mo_bn = (uint8_t)(note + 1); mo_bn_left = hold > 0 ? hold : -1;
    }
}
static void sw_bass_off(void) { bass_off(&E.bass); mo_bass_off(); }
static void mo_drums_off(void)
{
    uint32_t k;
    for (k = 0; k < DR_N; k++) if (mo_dn >> k & 1u) mo_send_to(mo_dto[k], 0x80u | mo_dch[k], mo_dnote[k], 0);
    mo_dn = 0;
}
static void mo_drum_lane(uint32_t k, uint32_t *ch, uint32_t *note)   /* LANES: GM CH n (one channel, GM's notes), 4 CH n (a lane each) */
{
    uint32_t l = sw_kv[K_MD_LANES];
    if (l < ML_LANES) { *ch = l & 15u; *note = k == DR_KICK ? 36u : k == DR_SNARE ? MO_SN[E.drums.sn % SN_TYPES] : k == DR_HATS ? 42u : MO_PC[E.drums.pc % PC_TYPES]; }
    else {                                              /* n-n+3: four in a row; OWN: LANE 2's; each on LANE 3's note */
        *ch = (l >= ML_OWN ? sw_kv[K_LN_KCH + k] : l - ML_LANES + k) & 15u;
        *note = sw_kv[K_LN_KNT + k] >= LN_AUTO ? mo_auto_nt : sw_kv[K_LN_KNT + k] & 127u;
    }
}
static void sw_drum(uint32_t k, float vel)              /* a drum: Soft Wax's (LANES: DRUMS OUT SOFT WAX or BOTH), out (MIDI, BOTH) */
{
    uint32_t to = sw_kv[K_MD_DRUMS], ch, nt;
    if (mp_own(to)) drums_hit(&E.drums, (int)k, vel);
    cw_drum(k);
    if (!mp_out(to)) return;
    if (mo_dn >> k & 1u) mo_send_to(mo_dto[k], 0x80u | mo_dch[k], mo_dnote[k], 0);
    mo_drum_lane(k, &ch, &nt);
    mo_dnote[k] = (uint8_t)nt; mo_dch[k] = (uint8_t)ch; mo_dto[k] = (uint8_t)mo_bits(mp_dev(to));
    mo_send_to(mo_dto[k], 0x90u | ch, nt, (uint32_t)(vel * 127.0f));
    mo_dn |= (uint8_t)(1u << k); mo_dn_left = WX_MS50;   /* (50 ms) */
}
/* the pad's held chord out (PARTS: PAD OUT MIDI or BOTH; its notes as given, OCTAVE and PITCH on, not thinned by an
 * overload) on PAD CH. Each block, its changes only: a note it no longer has off, a new one on; one the chords share
 * stays held. MIDI alone: Soft Wax's pad silent (pad.track: it still follows the chords). It lets go two bars after the
 * last stab or at INIT, and PAD OUT back to SOFT WAX lets it go at once */
static uint8_t mo_pn[PAD_NOTES], mo_pn_n, mo_pn_ch, mo_pn_to;   /* the pad's notes sent, on their channel, to its devices */
static void mo_pad(void)
{
    uint8_t want[PAD_NOTES];
    uint32_t n = 0, i, j, pv = sw_kv[K_MP_PAD], ch = sw_kv[K_MP_PCH] & 15u, to = mo_bits(mp_dev(pv));
    if (!mo_pn_n && !mp_out(pv)) return;
    if (mp_out(pv) && E.pad.keep > 0 && (E.pad.level > 0.0f || E.pad.track))
        for (i = 0; i < (uint32_t)E.pad.nwant && i < PAD_NOTES; i++) {
            if (!pad_open(&E.pad, E.pad.want[i])) continue;   /* (PAD PLAY: only while it's open) */
            float x = E.pad.want[i] + E.pad.shift + 0.5f;
            if (x < 0.0f || x >= 128.0f) continue;
            for (j = 0; j < n && want[j] != (uint8_t)x; j++) {}
            if (j == n) want[n++] = (uint8_t)x;
        }
    if (ch != mo_pn_ch || to != mo_pn_to) { for (i = 0; i < mo_pn_n; i++) mo_send_to(mo_pn_to, 0x80u | mo_pn_ch, mo_pn[i], 0); mo_pn_n = 0; mo_pn_ch = (uint8_t)ch; mo_pn_to = (uint8_t)to; }
    for (i = 0; i < mo_pn_n;) {                         /* gone: off */
        for (j = 0; j < n && want[j] != mo_pn[i]; j++) {}
        if (j < n) { i++; continue; }
        mo_send_to(mo_pn_to, 0x80u | mo_pn_ch, mo_pn[i], 0);
        mo_pn[i] = mo_pn[--mo_pn_n];
    }
    for (j = 0; j < n; j++) {                           /* new: on */
        for (i = 0; i < mo_pn_n && mo_pn[i] != want[j]; i++) {}
        if (i < mo_pn_n) continue;
        mo_send_to(mo_pn_to, 0x90u | mo_pn_ch, want[j], 90u);
        mo_pn[mo_pn_n++] = want[j];
    }
}
/* MIXER's levels as a CC (MIDI OUT: LEVEL CC, 0 OFF) to the parts that go out: BASS LEVEL on BASS CH, PAD LEVEL on PAD
 * CH, DRUMS on each lane's channel (GM: the one), STAB LEVEL on CHORD CH (1.1). Sent when a level, a part's place or channel, or the CC changes, so a
 * part switched to MIDI starts where the mixer is. 0 .. 20 (16 for DRUMS and STABS: MIXER's unity) as 0 .. 127. From the audio
 * thread, as every note: the main loop only sets what is wanted */
static uint8_t mo_lv_sent[4][4];                        /* per part (BASS, PAD, DRUMS, CHORDS): the CC value sent + 1 a channel slot */
static uint32_t mo_lv_key[4];                           /* the place, channel and CC it was sent for */
static void mo_levels(void)
{
    uint32_t p, l;
    for (p = 0; p < 4u; p++) {
        uint32_t cc = sw_kv[K_LV_BASS + p] >= LN_AUTO ? mo_auto_cc[p] : sw_kv[K_LV_BASS + p];   /* (LEVEL: each part's own CC) */
        uint32_t pv = p == 0u ? sw_kv[K_MP_BASS] : p == 1u ? sw_kv[K_MP_PAD] : p == 2u ? sw_kv[K_MD_DRUMS] : sw_kv[K_MO_CHORDS];   /* (CHORDS OUT: OFF, ALL, DEV n as a part's) */
        uint32_t lv = p == 0u ? sw_kv[K_BS_LEVEL] : p == 1u ? sw_kv[K_PD_LEVEL] : p == 2u ? sw_kv[K_MX_DRUM] : sw_kv[K_MX_STAB];
        uint32_t top = p >= 2u ? 16u : 20u, val = (lv >= top ? top : lv) * 127u / top;
        uint32_t ch0 = p == 0u ? sw_kv[K_MP_BCH] : p == 1u ? sw_kv[K_MP_PCH] : p == 2u ? sw_kv[K_MD_LANES] : sw_kv[K_MO_CH];
        uint32_t lanes = p == 2u && sw_kv[K_MD_LANES] >= ML_LANES ? 4u : 1u;
        uint32_t key = pv | ch0 << 5 | cc << 10 | (p == 2u ? (sw_kv[K_LN_KCH] | sw_kv[K_LN_SCH] << 4 | sw_kv[K_LN_HCH] << 8 | sw_kv[K_LN_PCH] << 12) << 17 : 0u);   /* (OWN: its channels too) */
        if (!cc || !mp_out(pv)) { mo_lv_key[p] = 0xFFFFFFFFu; continue; }
        if (key != mo_lv_key[p]) { mo_lv_key[p] = key; memset(mo_lv_sent[p], 0, 4); }
        for (l = 0; l < lanes; l++) {
            uint32_t ch, nt;
            if (mo_lv_sent[p][l] == val + 1u) continue;
            if (p == 2u) mo_drum_lane(l, &ch, &nt); else ch = ch0 & 15u;
            mo_send_to(mo_bits(mp_dev(pv)), 0xB0u | ch, cc, val);
            mo_lv_sent[p][l] = (uint8_t)(val + 1u);
        }
    }
}
static void mo_block(void)                              /* each block: the notes' ends; Stop */
{
    mo_pad();
    mo_levels();
    if (mo_bn && mo_bn_left > 0 && (mo_bn_left -= BLOCK) <= 0) mo_bass_off();
    if (mo_dn && (mo_dn_left -= BLOCK) <= 0) mo_drums_off();
    if (mo_play && (!sw_groove || !sw_kv[K_MO_CLOCK] || sw_sync)) { mo_rt(0xFCu); mo_play = 0; }   /* Stop */
    cw_tick();
}
static SW_HOT void mo_pulses(uint32_t f, uint32_t q)    /* the clock's pulses due in this 16th, up to q (of f); every block: in RAM */
{
    while (mo_pc < 6u && q >= mo_pc * (f / 6u)) {
        if (mo_pc == 0u && !sw_step && sw_groove && !mo_play && sw_kv[K_MO_CLOCK]) { mo_rt(0xFAu); mo_play = 1; }   /* Start: the bar's top */
        if (sw_kv[K_MO_CLOCK]) mo_rt(0xF8u);
        mo_pc++;
    }
}
#include "answer.c"

/* THROW (the first black key, CC 20): the next stab at full send, and/or the next snare hit (SENDS: THROW) */
static void sw_throw(void)
{
    uint32_t t = (sw_kv[K_DR_BANK] & 3u) && !(mu_on & MU_DRUMS) ? sw_kv[K_DR_THROW] : TH_STAB;   /* (no drums playing: the stab) */
    if (t == TH_SPRING) { drums_spring(&E.drums); return; }   /* (Theo 2026-12-20: the spring on its own, not with the echoes) */
    if (t != TH_SNARE) engine_throw(&E);
    if (t != TH_STAB) drums_throw(&E.drums);
}
enum { MC_THROW = 20, MC_HOLD, MC_REVERSE, MC_PURGE, MC_HOLD_A, MC_MUTE_DRUMS = 28, MC_MUTE_BASS };   /* (A .. D: 24 .. 27) */
static const uint8_t MIDI_CC_KNOB[][2] = {             /* CC, knob */
    {12, K_FEEDBACK}, {13, K_SEND}, {14, K_ECHO_TONE}, {15, K_ROUTE}, {16, K_CHORD}, {17, K_ENGINE}, {18, K_SPREAD},
    {19, K_INVERSION}, {74, K_CUTOFF}, {71, K_RESO}, {73, K_ATTACK}, {75, K_DECAY}, {72, K_RELEASE}, {76, K_LFO_RATE},
    {77, K_LFO_DEPTH}, {91, K_REVERB}, {93, K_CHORUS}, {94, K_DRIVE}, {95, K_GRIT}};
static struct {
    uint32_t last;                                      /* the last pulse's time (ticks) */
    float iv;                                           /* the pulses' interval, smoothed (ticks) */
    uint32_t pc;                                        /* pulses into the 16th (0..5) */
    uint32_t held[4], low_vel, last_note;               /* the notes held; the gathered chord's loudest; the last */
    uint32_t gather, stabbed;                           /* blocks left to gather a chord; the notes stabbed */
} mf;
#ifndef MF_TICKS_FRAME                                  /* (a host with its own clock and rate gives its own) */
#define MF_TICKS_FRAME 544u                             /* TIMER4 ticks a frame (24 MHz / 44,117.6 Hz) */
#endif
#define MF_LOST (500u * MIDI_TICKS_PER_MS)

/* PLAY's groove: GROOVE's PATTERN, each stab GATE 16ths long; SWING holds back the odd 16ths' stabs (up to half a 16th,
 * counted in frames by the audio loop: sw_pend) */
static uint32_t sw_gate_left, sw_pend, sw_pend_vel;
static uint32_t sw_loop_gate, sw_loop_vel;              /* LOOP's place: its length and velocity (0: GROOVE's) */
static void sw_groove_stab(uint32_t accent)
{
    sw_stab((int)sw_root, sw_loop_vel ? 0.3f + 0.7f * (float)sw_loop_vel / 127.0f : accent ? 0.9f : 0.75f);
    rec_stab(&REC, sw_vpos16());
    sw_gate_left = sw_loop_gate ? sw_loop_gate : (1u + (sw_kv[K_GATE] & 3u)) * (knob[K_PATTERN] == PAT_ONE ? 4u : 1u);   /* (ONE: x 4) */
    an_hear(sw_root, sw_loop_vel ? sw_loop_vel : accent ? 115u : 95u, sw_gate_left);   /* (ANSWER repeats the groove's and the loop's stabs too) */
}
static uint32_t sw_step_now(void) { uint32_t n = lp_places(); return ((sw_bars % (n / 16u)) * 16u + sw_step) % n; }
/* DRUMS: Tessera's ATLAS maps (gen_atlas_banks.h: 25 kick / snare / hat patterns a genre, Grids' layout; read from
 * flash, nothing unpacked), blended at MAP X, Y as Grids does; a part hits where its chance passes DENSITY's line
 * (over 192: an accent). PERC: where the kick or the snare just misses it (Grids' and ATLAS's tom). Each 16th */
#define GEN_AB_N 14
#define GEN_ATLAS_UNPACKED 0
#include "gen_atlas_banks.h"
static volatile uint32_t dr_pend, dr_pend_hits;          /* a swung 16th's hits (4 bits, + accents << 4) */
static uint32_t dr_mix(uint32_t a, uint32_t b, uint32_t t) { return (a * (255u - t) + b * t) >> 8; }
static void dr_now(DrSet *s)                            /* the settings' now */
{
    s->bank = (uint8_t)(sw_kv[K_DR_BANK] & 3u); s->x = sw_kv[K_DR_X]; s->y = sw_kv[K_DR_Y]; s->dens = sw_kv[K_DR_DENS];
    s->turn = sw_kv[K_EU_TURN]; s->hats = sw_kv[K_EU_HATS]; s->perc = sw_kv[K_EU_PERC]; s->fill = sw_kv[K_DR_FILL]; s->swing = sw_kv[K_SWING];
}
static uint32_t dr_level(const DrSet *s, uint32_t step, uint32_t part)
{
    const uint8_t (*n)[96] = GEN_ATLAS_BANK[s->bank - 1u];
    uint32_t x = s->x * 255u / 20u, y = s->y * 255u / 20u, o = part * 32u + (step & 15u) * 2u;
    uint32_t i = x >> 6, j = y >> 6, fx = (x << 2) & 0xFFu, fy = (y << 2) & 0xFFu;
    if (i > 3u) { i = 3u; fx = 255u; }
    if (j > 3u) { j = 3u; fy = 255u; }
    return dr_mix(dr_mix(n[i * 5u + j][o], n[(i + 1u) * 5u + j][o], fx),
                  dr_mix(n[i * 5u + j + 1u][o], n[(i + 1u) * 5u + j + 1u][o], fx), fy);
}
static void dr_play(uint32_t hits)
{
    uint32_t k;
    for (k = 0; k < DR_N; k++)
        if ((hits >> k) & 1u && !(mu_on & (MU_KICK << k))) sw_drum(k, (hits >> (4u + k)) & 1u ? 1.0f : k == DR_PERC ? 0.6f : 0.75f);   /* (MIXER: a part muted) */
}
static uint32_t dr_euclid(uint32_t k, uint32_t step, uint32_t turn)   /* a hit at this 16th, k in the bar, turned */
{
    return (((step + 16u - (turn & 15u)) & 15u) * k) % 16u < k;
}
static uint32_t dr_hits(const DrSet *s, uint32_t step)  /* a 16th's hits (4 bits, + accents << 4) */
{
    uint32_t thr, k, lv[3], hits = 0, win;
    (void)GEN_AB_SNARE;
    thr = 255u - s->dens * 255u / 20u;
    for (k = 0; k < 3u; k++) {
        lv[k] = dr_level(s, step, k);
        if (lv[k] && lv[k] > thr) hits |= (1u << k) | (lv[k] > 192u ? 1u << (4u + k) : 0u);
    }
    win = 64u * s->dens / 20u;
    if (!(hits & 3u))
        for (k = 0; k < 2u; k++) if (lv[k] && lv[k] + win > thr) { hits |= 1u << DR_PERC; break; }
    {   /* VARY: the hats and percussion spread evenly instead (Euclidean: k hits as even as 16ths allow), TURN along the
         * bar; the hats a further eighth on, so 4 hits are the offbeats */
        uint32_t t = s->turn;
        if (s->hats) hits = (hits & ~(0x11u << DR_HATS)) | (dr_euclid(s->hats, step, t + 2u) << DR_HATS);
        if (s->perc) hits = (hits & ~(0x11u << DR_PERC)) | (dr_euclid(s->perc, step, t) << DR_PERC);
    }
    return hits;
}
/* FILL: the last beat of every fourth bar changes, a different change each time (a hash of which fourth bar); more FILL,
 * bigger ones: an extra kick, a snare, both, a flam, a roll, a drop to a lone snare, falling toms */
static uint32_t dr_fill(const DrSet *ds, uint32_t hits, uint32_t bar, uint32_t step)
{
    uint32_t f = ds->fill, h, kind, s = step & 15u;
    if (!f || (bar & 3u) != 3u || s < 12u) return hits;
    h = (bar >> 2) * 2654435761u; h ^= h >> 15;
    kind = h % (2u + (f * 5u) / 10u);                   /* FILL 1: kick or snare .. 10: any of the seven */
    switch (kind) {
    case 0: if (s == 14u) hits |= 1u << DR_KICK; break;
    case 1: if (s == 15u) hits |= 0x11u << DR_SNARE; break;
    case 2: if (s == 14u) hits |= 1u << DR_KICK; if (s == 15u) hits |= 0x11u << DR_SNARE; break;
    case 3: if (s == 13u) hits |= 1u << DR_SNARE; if (s == 15u) hits |= 0x11u << DR_SNARE; break;
    case 4: hits |= (1u << DR_SNARE) | (s == 15u ? 0x10u << DR_SNARE : 0u); break;
    case 5: hits &= ~((0x11u << DR_KICK) | (0x11u << DR_HATS)); if (s == 15u) hits |= 0x11u << DR_SNARE; break;
    default: if (s >= 13u) hits = (hits & ~(0x11u << DR_HATS)) | (1u << DR_PERC) | (s == 13u ? 0x10u << DR_PERC : 0u); break;
    }
    return hits;
}
static void dr_step(void)
{
    DrSet s;
    uint32_t hits;
    dr_now(&s);
    if (!s.bank || mu_on & MU_DRUMS) return;
    hits = dr_fill(&s, dr_hits(&s, sw_step), sw_bars, sw_step);
    if (!hits) return;
    if ((sw_step & 1u) && s.swing) {                    /* swung as the stabs */
        dr_pend = 1u + (uint32_t)((float)sw_f16 * 0.04f * (float)s.swing);
        dr_pend_hits = hits;
    } else dr_play(hits);
}
/* PRESET LOAD MIX (Theo 2026-12-22): the last preset's kit (d2, its sound as it was; d2_set, its hits) plays on under
 * the new one from the bar line, fading out over two bars (D2_16THS). Soft Wax's sound only: no MIDI out */
static void d2_play(uint32_t hits)
{
    uint32_t k;
    Drums *o = E.old;
    if (o) for (k = 0; k < DR_N; k++) if ((hits >> k) & 1u) drums_hit(o, (int)k, (hits >> (4u + k)) & 1u ? 1.0f : k == DR_PERC ? 0.6f : 0.75f);
}
static void d2_step(void)
{
    int32_t t = (int32_t)(sw_bars - d2_bar) * 16 + (int32_t)sw_step;
    uint32_t hits;
    if (!E.old) return;
    if (t >= D2_16THS) { E.old = 0; d2_pend = 0; return; }
    E.old->level = d2_lvl * (1.0f - (float)(t < 0 ? 0 : t) * (1.0f / (float)D2_16THS));
    hits = dr_fill(&d2_set, dr_hits(&d2_set, sw_step), sw_bars, sw_step);
    if (!hits) return;
    if ((sw_step & 1u) && d2_set.swing) { d2_pend = 1u + (uint32_t)((float)sw_f16 * 0.04f * (float)d2_set.swing); d2_pend_hits = hits; }
    else d2_play(hits);
}
/* BASS: a sub line on the chord's roots, a Markov walk over the scale's degrees from the root (ROOT, its fifth, octave,
 * third, seventh, fourth), each step leaning back home; MOVEMENT how far it wanders, DENSITY how many 16ths it plays
 * (a dub step's weights: the one always). The phrase (PHRASE bars) is made once and kept, played on whatever root the
 * chord has now; turning MOVEMENT, DENSITY or PHRASE makes a new one. BASS 4's GEN: EUCLID spaces the same walk's notes evenly, DRIFT walks a scale step at a time. Off at LEVEL 0 (power-on). On the 16ths, as the drums */
static uint8_t bs_hit[BS_MAX], bs_len[BS_MAX], bs_deg[BS_MAX];   /* a 16th: a note starts; its length (16ths); its degree */
static uint32_t bs_made = 0xFFFFFFFFu, bs_rng = 0x2545F491u, bs_left;
static uint8_t bs_made_roll;                            /* (the roll bs_made was made with) */
static volatile uint32_t bs_pend, bs_pend_note, bs_pend_hold;   /* a swung 16th's note, held back as the stab */
static volatile uint32_t bt_hp, bt_hp_note, bt_hp_hold;   /* BASS STEPS: a 32nd's note, half way to the next 16th (as swung) */
static uint32_t bs_rnd(uint32_t n) { bs_rng = bs_rng * 1664525u + 1013904223u; return (bs_rng >> 16) % n; }
static uint32_t bs_steps(void) { return 16u << (sw_kv[K_BS_PHRASE] > 2u ? 2u : sw_kv[K_BS_PHRASE]); }
static uint32_t bt_places(void) { return 2u * bs_steps(); }   /* BASS STEPS: 32nds */
static void bs_make(void)
{
    static const uint8_t W16[16] = {100, 8, 22, 45, 28, 8, 55, 18, 70, 12, 32, 45, 28, 8, 50, 22};   /* a step's weight */
    static const uint8_t DEG[6] = {0, 4, 7, 2, 6, 3}, AWAY[6] = {0, 40, 30, 20, 15, 10};   /* root, 5th, 8ve, 3rd, 7th, 4th */
    uint32_t i, n = bs_steps(), mov = sw_kv[K_BS_MOVE], dens = sw_kv[K_BS_DENS], at = 0, last = 0, all = 0;
    uint32_t g = 1u << (sw_kv[K_BS_GRID] > 2u ? 2u : sw_kv[K_BS_GRID]);   /* GRID: notes on every 16th, 8th or beat */
    bs_made_roll = bs_roll;
    bs_rng = 0x2545F491u ^ (uint32_t)bs_roll * 0x9E3779B9u;   /* (from the roll: the same settings, the same line; roll 0 the line from before) */
    const uint32_t gen = sw_kv[K_BS_GEN];
    for (i = 0; i < n; i++) {
        uint32_t w = W16[i & 15u] * (dens + 1u) * (g + 1u) / 22u;   /* (coarser grids: fewer places, each likelier) */
        bs_hit[i] = (uint8_t)(!(i & 15u) || (!(i % g) && bs_rnd(100u) < w));
        if (gen == BG_EUCLID) {                         /* DENSITY's notes, evenly over the bar's GRID places, one on the one (dr_euclid's spacing) */
            const uint32_t pl = 16u / g, hits = 1u + (dens * (pl - 1u) + 10u) / 20u, p = (i & 15u) / g;
            bs_hit[i] = (uint8_t)(!(i % g) && (p * hits) % pl < hits);
        }
        if (!bs_hit[i]) continue;
        if (gen == BG_DRIFT) { all++; continue; }       /* (its notes below, once it's known how many) */
        if (!(i & 15u)) last = 0;                       /* a bar starts at home */
        else {
            uint32_t k, tot = 0, wt[6], r;
            for (k = 0; k < 6u; k++) {
                wt[k] = k == 0u ? (last == 0u ? 22u - mov : 14u + (20u - mov) / 2u) : AWAY[k] * mov / 10u;
                if (k && k == last) wt[k] /= 3u;        /* (a leap once, then home or elsewhere) */
                if (last && k > 2u) wt[k] /= 2u;        /* (no chain of colour notes: low tension) */
                tot += wt[k];
            }
            r = bs_rnd(tot ? tot : 1u);
            for (k = 0; k < 5u && r >= wt[k]; k++) r -= wt[k];
            last = k;
        }
        bs_deg[i] = DEG[last];
    }
    if (gen == BG_DRIFT) {                              /* a step up or down the scale each note, from home; WANDER how far up it may
                                                         * go (0: home alone, 20: the octave), and always near enough to walk home by the phrase's end */
        const uint32_t far = (mov * 7u + 19u) / 20u;
        uint32_t left = all, d = 0;
        for (i = 0; i < n; i++) if (bs_hit[i]) {
            bs_deg[i] = (uint8_t)d; left--;             /* (left: the notes still to come, then home) */
            if (far) {
                const uint32_t r = bs_rnd(8u);
                if (d > left) d--;
                else if (r < 1u) ;                      /* (now and then the same again) */
                else if (d && (d == far || r < 4u)) d--;
                else if (d < far && d < left) d++;
            }
        }
    }
    for (i = 0; i < n; i++) {                           /* each note's room: to the next, at most four grid steps */
        uint32_t d = 1u;
        if (!bs_hit[i]) { bs_len[i] = 0; continue; }
        while (d < 4u * g && !bs_hit[(i + d) % n]) d++;
        bs_len[i] = (uint8_t)d;
        at++;
    }
    (void)at;
}
/* FOLLOW BAR: the root of the bar's first stab, kept till the next bar's (Theo: ROOT is dragged about by stabs of
 * different pitches in one bar). A stab in the 16th before the one counts for the new bar (played a hair early); a
 * bar with no stab keeps the last. Heard in bs_step, after the 16th's own stab */
static uint32_t bs_broot = 48u, bs_bbar = 0xFFFFFFFFu;
static int bs_cid;
static void bs_hear_bar(void)
{
    if (E.chord.chord_id == bs_cid) return;
    bs_cid = E.chord.chord_id;
    if (bs_bbar != sw_bars) { bs_bbar = sw_bars; bs_broot = sw_root; }
}
static int bs_note_of(uint32_t deg)                    /* the line's note: the chord's root, low, moved along the scale */
{
    uint32_t f = sw_kv[K_BS_FOLLOW];
    int pc = f == BS_PEDAL ? (sw_kv[K_BS_PEDAL] ? (int)sw_kv[K_BS_PEDAL] - 1 : (int)sw_kv[K_KEY] % 12) :
             (int)((f == BS_BAR ? bs_broot : sw_root) % 12u);   /* PEDAL: a held home; BAR: the bar's first */
    int root = (pc + 12 - 4) % 12 + 28;                 /* E1 .. D#2 */
    int n = an_degrees(root, (int)deg);
    return n > 52 ? n - 12 : n;
}
/* BASS STEPS (MODE STEPS): your own line, a 32nd a place over PHRASE's bars (BASS PLACE a 16th a click, FINE a 32nd). A place's note is an interval from the
 * bass's root (bs_note_of(0)), so it follows the chord as the made line does (FOLLOW's ROOT, BAR, PEDAL); its length in
 * 16ths; its feel: ACCENT as loud as the one, SLIDE glides in from the note before (without, it starts on its own
 * pitch). Placed on BSTEP (a key, NOTE) or by REC on a BASS page; BT_NOTES at most (what a preset keeps) */
static uint32_t bt_count(void) { uint32_t i, n = 0; for (i = 0; i < BT_MAX; i++) n += bt_note[i] != 0; return n; }
/* BSTEP's record: stopped at STEP while PLAY is off; with PLAY on it turns with the bass, the bar playing's notes on it
 * (Theo: as when recording), and stops at STEP for 2 s after an edit, so you see the place you're changing. REC armed:
 * it always turns */
static int bt_still(void)
{
    if (sw_page != PG_BSTEPS) return 0;
    if (!sw_groove) return 1;
    return !bt_arm && bt_edit_ms && fm1_ms - bt_edit_ms < 2000u;
}
static uint32_t bs_want(void) { return sw_kv[K_BS_MOVE] | sw_kv[K_BS_DENS] << 8 | sw_kv[K_BS_PHRASE] << 16 | sw_kv[K_BS_GRID] << 24 | sw_kv[K_BS_GEN] << 28; }
static void bt_from_gen(void)                           /* STEPS turned to, nothing placed: the made line's first bar, to start
                                                         * from (PHRASE to 1 BAR: build one bar, turn PHRASE up to copy it on) */
{
    uint32_t i, n = 16u, c = 0;
    int home = bs_note_of(0);
    if (bs_want() != bs_made || bs_roll != bs_made_roll) { bs_made = bs_want(); bs_make(); }
    for (i = 0; i < BT_MAX; i++) bt_note[i] = 0;
    for (i = 0; i < n && c < BT_NOTES; i++) {           /* (its 16ths: the even places) */
        int d;
        if (!bs_hit[i]) continue;
        d = BT_ROOT + bs_note_of(bs_deg[i]) - home;
        bt_note[2u * i] = (uint8_t)(d < 1 ? 1 : d > 37 ? 37 : d);
        bt_len[2u * i] = bs_len[i] ? bs_len[i] : 1u;
        bt_feel[2u * i] = (uint8_t)(i & 15u ? 0u : BF_ACCENT);   /* (the one: as loud as the made line has it) */
        c++;
    }
}
static int bt_play_note_v(uint32_t v)                   /* a place's note (v: as kept) as it plays now */
{
    int nt = bs_note_of(0) + (int)v - BT_ROOT + 12 * ((int)(sw_kv[K_BS_OCT] > 2u ? 2u : sw_kv[K_BS_OCT]) - 1);
    return nt < 12 ? 12 : nt > 96 ? 96 : nt;
}
static int bt_play_note(uint32_t i) { return bt_play_note_v(bt_note[i]); }
static int bt_key_pitch(uint32_t i)                     /* a key's note: its own (CHORDS) or the scale's (NOTES) */
{
    ChordParams p = E.chord.p;
    float nt[CHORD_MAX];
    if (!knob[K_KMODE]) return 41 + (int)i;
    p.own = 1u << sw_white(i); p.own_shift = 0;
    chord_notes(&p, 0, nt);
    return (int)nt[0] - p.transpose;
}
/* a key as a bass note: on BSTEP, at STEP (the same note again: taken off); with REC armed for the bass and PLAY on,
 * at the nearest QUANTISE place, its length as long as it is held. The note: the key's own (CHORDS) or the scale's
 * (NOTES), where it is on the keys (Theo 2026-12-19: not folded above the root): the root's key in the keys' lowest
 * octave is the root, keys left of it go below, right of it above (past two octaves up: an octave down); NOTE moves
 * it chromatically, an octave down or two up */
static void bt_key_down(uint32_t i)
{
    int key = bt_key_pitch(i), lo = bt_key_pitch(0), rk, off;
    uint32_t v, at, n = bt_places();
    rk = lo + ((bs_note_of(0) - lo) % 12 + 12) % 12;    /* (the root's key: the first at or right of the lowest) */
    off = key - rk;
    while (off > 24) off -= 12;
    while (off < -12) off += 12;
    v = (uint32_t)(BT_ROOT + off);
    if (knob[K_BS_MODE] != BM_STEPS) { knob[K_BS_MODE] = BM_STEPS; bt_mode_seen = BM_STEPS; }   /* (in GEN: to STEPS, from what's placed; MODE turned copies the made line) */
    bt_shown = 999u;
    if (!(bt_arm && sw_groove)) {                       /* BSTEP: at STEP */
        at = knob[K_BT_STEP] % n;
        bt_edit_ms = fm1_ms;                            /* (playing: the record stops at STEP a while, bt_still) */
        if (bt_note[at] && (int)bt_note[at] - BT_ROOT == off) { bt_note[at] = 0; return; }   /* (the same note again: off) */
        if (!bt_note[at] && bt_count() >= BT_NOTES) return;   /* (full) */
        if (!bt_note[at]) { bt_len[at] = (uint8_t)(knob[K_BT_LEN] + 1u); bt_feel[at] = 0; }
        bt_note[at] = (uint8_t)v;
        sw_turned = K_BT_NOTE + 1u; sw_turned_ms = fm1_ms;
        bt_new = 1; bt_hear_ms = fm1_ms;
        ev_put(EV_BASS, (uint32_t)bt_play_note_v(v));
        return;
    }
    {   /* REC: heard now, cut in at the nearest QUANTISE place (16ths at the finest: the even places) */
        uint32_t q = LP_Q[knob[K_LP_QUANT] % 3u], f = sw_f16, n16 = n / 2u, now_at = 2u * ((sw_bars * 16u + sw_step) % n16);
        float pos = (float)((sw_bars % (n16 / 16u)) * 16u + sw_step) + (float)(sw_q8 < f ? sw_q8 : f - 1u) / (float)f;
        at = 2u * (((uint32_t)(pos / (float)q + 0.5f) * q) % n16);
        if (!bt_note[at] && bt_count() >= BT_NOTES) return;
        bt_note[at] = (uint8_t)v; bt_len[at] = 1u; bt_feel[at] = (uint8_t)(at & 31u ? 0u : BF_ACCENT);
        bt_key = i + 1u; bt_key_at = at; bt_key_pos = pos;
        if (at != now_at) bt_skip = at;                 /* (rounded on: not played again when the bass gets there) */
        ev_put(EV_BASS, (uint32_t)bt_play_note_v(v));
    }
}
static uint32_t bt_hold(uint32_t i, uint32_t *note)    /* place i's note as sw_bass_note takes it (pitch, ACCENT 0x100, no
                                                         * SLIDE 0x200) and its gate, in frames */
{
    uint32_t f = bt_feel[i], len = bt_len[i] ? bt_len[i] : 1u;
    *note = (uint32_t)bt_play_note(i) | (f & BF_ACCENT ? 0x100u : 0x80u) | (f & BF_SLIDE ? 0u : 0x200u);
    return 1u + (uint32_t)((float)len * (f & BF_SLIDE ? 1.0f : 0.92f) * (float)(sw_f16 >> 8));
}
static void bt_step(void)                               /* each 16th: its place's note, and the 32nd after it's, held back */
{
    uint32_t n = bs_steps(), i = 2u * ((sw_bars * 16u + sw_step) % n), note, hold, sw;
    if (bs_left && !--bs_left) sw_bass_off();
    if (mu_on & MU_BASS) return;
    sw = sw_kv[K_SWING] ? (uint32_t)((float)sw_f16 * 0.04f * (float)sw_kv[K_SWING]) : 0u;
    if (i == bt_skip) bt_skip = 0xFFu;
    else if (bt_note[i]) {
        bs_left = bt_len[i] ? bt_len[i] : 1u;
        hold = bt_hold(i, &note);
        if ((sw_step & 1u) && sw) { bs_pend = 1u + sw; bs_pend_note = note; bs_pend_hold = hold; }
        else {
            sw_bass_note((int)(note & 0x7Fu), note & 0x100u ? 1.0f : 1.0f - 0.02f * sw_kf[K_BS_ACCENT], (int)hold);
            if (note & 0x200u) E.bass.hz = E.bass.hz_to;    /* (no SLIDE: on its pitch at once) */
        }
    }
    if (bt_note[i + 1u]) {                              /* the 32nd: half way between this 16th and the next as they sound
                                                         * (swing moves one of them by sw: (16th + sw) / 2 either way) */
        bs_left = (bt_len[i + 1u] ? bt_len[i + 1u] : 1u) + 1u;   /* (its 16ths counted from the next one: a half more) */
        bt_hp_hold = bt_hold(i + 1u, &bt_hp_note);
        bt_hp = 1u + (sw_f16 + sw) / 2u;
    }
}
static void bs_step(void)
{
    uint32_t n, i, want;
    bs_hear_bar();
    if (!sw_kv[K_BS_LEVEL]) { if (bs_left) { bs_left = 0; sw_bass_off(); } return; }
    if (sw_kv[K_BS_MODE] == BM_STEPS) { bt_step(); return; }
    if (bs_dice) {                                      /* (Theo 2026-12-22: a new line each power-on; from when you start it, in timer ticks) */
        uint32_t h = (fm1_ticks() ^ fm1_ms * 0x01000193u) * 0x9E3779B9u;
        bs_dice = 0; bs_roll = (uint8_t)(h >> 24);
    }
    want = bs_want();
    if (want != bs_made || bs_roll != bs_made_roll) { bs_made = want; bs_make(); }
    n = bs_steps();
    i = (sw_bars * 16u + sw_step) % n;
    if (bs_left && !--bs_left) sw_bass_off();
    if (!bs_hit[i] || mu_on & MU_BASS) return;         /* (muted: the note sounding rings out) */
    bs_left = bs_len[i];
    {   /* LENGTH: a share of the grid's step (at the top, LEGATO: to the next note); OCTAVE */
        uint32_t g = 1u << (sw_kv[K_BS_GRID] > 2u ? 2u : sw_kv[K_BS_GRID]);
        float len = sw_kf[K_BS_LEN] >= 20.0f ? (float)bs_len[i] : (float)(bs_len[i] < g ? bs_len[i] : g) * (0.1f + 0.045f * sw_kf[K_BS_LEN]);
        uint32_t hold = 1u + (uint32_t)(len * (float)(sw_f16 >> 8));
        int nt = bs_note_of(bs_deg[i]) + 12 * ((int)(sw_kv[K_BS_OCT] > 2u ? 2u : sw_kv[K_BS_OCT]) - 1);
        uint32_t note = (uint32_t)nt | (i & 15u ? 0x80u : 0x100u);   /* (the one: louder) */
        if ((sw_step & 1u) && sw_kv[K_SWING]) {
            bs_pend = 1u + (uint32_t)((float)sw_f16 * 0.04f * (float)sw_kv[K_SWING]);
            bs_pend_note = note; bs_pend_hold = hold;
        } else sw_bass_note((int)(note & 0x7Fu), note & 0x100u ? 1.0f : 1.0f - 0.02f * sw_kf[K_BS_ACCENT], (int)hold);   /* ACCENT: the rest under the one */
    }
}
static void bs_show(void)                              /* BASS: this bar's notes for the record's arcs */
{
    uint32_t n, b, st;
    REC.bass_on = (uint8_t)((sw_page == PG_BASS || sw_page == PG_BASS2 || sw_page == PG_BASS3 || sw_page == PG_BASS4 || sw_page == PG_BSTEPS) && (sw_kv[K_BS_LEVEL] || sw_page == PG_BSTEPS));
    if (!REC.bass_on) return;
    n = bs_steps();
    if (sw_kv[K_BS_MODE] == BM_STEPS || sw_page == PG_BSTEPS) {   /* (BSTEP: the bar STEP is in; recording, the bar playing) */
        n *= 2u;                                        /* (32nds) */
        b = bt_still() ? (knob[K_BT_STEP] % n) / 32u * 32u : sw_groove ? (sw_bars * 32u) % n : 0u;
        for (st = 0; st < 32u; st++) {
            int d = (int)bt_note[b + st] - BT_ROOT;
            REC.blen[st] = bt_note[b + st] ? bt_len[b + st] : 0u;
            REC.bdeg[st] = (uint8_t)(d <= 0 ? 0 : d >= 21 ? 7 : d / 3);   /* (higher, further out: as the made line's degrees) */
        }
        return;
    }
    if (bs_made == 0xFFFFFFFFu) { REC.bass_on = 0; return; }   /* (the phrase is made on the beat, by the groove) */
    b = sw_groove ? (sw_bars * 16u) % n : 0u;          /* (stopped: the bar PLAY starts on, still; the record's bars turn on) */
    for (st = 0; st < 16u; st++) {                      /* (the record's places are 32nds: the made line's on the even ones) */
        REC.blen[2u * st] = bs_hit[b + st] ? bs_len[b + st] : 0u;
        REC.bdeg[2u * st] = bs_deg[b + st];
        REC.blen[2u * st + 1u] = 0u;
    }
}
static void sw_stab_step(uint32_t pat);
/* PAD PLAY: on its RATE's 16ths, with SWING as the bass and the stab; stopped too, so an arpeggio runs under a held key */
static volatile uint32_t pp_pend, pp_pend_n;            /* a swung 16th's, held back */
static uint32_t pp_n, pp_l = 1u, pp_top = 1u;           /* the last opening's number, its rate in 16ths, and how many till the next can come */
static int pp_hold(uint32_t late)                       /* how long it stays open; one that swings, never past the next */
{
    float f = (float)(sw_f16 >> 8), h = (0.05f + 0.045f * sw_kf[K_PD_GATE]) * (float)pp_l * f, top = 0.95f * (float)pp_top * f - (float)late;
    return (int)(h < top ? h : top);
}
/* PAD 5: does this bar change to RATE 2? In the last of each EVERY bars, by CHANCE. By the bar's number, so a preset plays the same each time from PLAY */
static int pp_turns(void)
{
    const uint32_t n = 1u << (sw_kv[K_PD_EVERY] > 2u ? 2u : sw_kv[K_PD_EVERY]);
    uint32_t h = sw_bars * 0x9E3779B1u + 0x51u;
    if ((sw_bars & (n - 1u)) != n - 1u) return 0;
    h ^= h >> 15; h *= 0x85EBCA77u; h ^= h >> 13;
    return (h >> 8) % 20u < sw_kv[K_PD_ODDS];
}
static void pp_step(void)
{
    static const uint8_t FROM[PW_N] = {16, 12, 8, 0}, TO[PW_N] = {16, 16, 16, 8};
    const uint32_t w = sw_kv[K_PD_WHEN] < PW_N ? sw_kv[K_PD_WHEN] : PW_OFF;
    uint32_t l = PP_16[sw_kv[K_PD_PRATE] < PP_RATES ? sw_kv[K_PD_PRATE] : 0u], from = 0, n;
    if (sw_kv[K_PD_PLAY] == PP_HOLD) return;
    pp_top = l;
    if (w && pp_turns()) {                              /* each part of the bar counts its rate from its own start, and shuts by its end */
        const uint32_t a = FROM[w], b = TO[w];
        uint32_t to = 16u;
        if (sw_step >= a && sw_step < b) { l = PP_16[sw_kv[K_PD_RATE2] < PP_RATES ? sw_kv[K_PD_RATE2] : 0u]; from = a; to = b; }
        else if (sw_step < a) to = a;
        else from = b;
        pp_top = l < to - sw_step ? l : to - sw_step;
    }
    if ((sw_step - from) % l) return;
    if (!w) n = sw_bars * ((16u + l - 1u) / l) + sw_step / l;
    else n = !sw_bars && !sw_step ? 0u : pp_n + 1u;     /* (the ARP goes on to its next note over a change of rate) */
    pp_n = n; pp_l = l;
    if ((sw_step & 1u) && sw_kv[K_SWING] && sw_groove) { pp_pend = 1u + (uint32_t)((float)sw_f16 * 0.04f * (float)sw_kv[K_SWING]); pp_pend_n = n; }
    else pad_step(&E.pad, n, pp_hold(0u));
}
/* after a load or PLAY on a LOOP: the root its last stab left, as if the loop had been playing (Theo: a loaded preset's
 * bass started in the key played before and went to the loop's only at its first stab). sw_root is not in a preset */
static void lp_root_take(void)
{
    uint32_t rt = lp_root_back(sw_step_now());
    int32_t r;
    if (!rt) return;
    r = (int32_t)rt + (int32_t)sw_kv[K_LP_SHIFT] - 12 + lp_live;
    sw_root = (uint32_t)(r < 24 ? 24 : r > 96 ? 96 : r);
    bs_broot = sw_root;                                 /* (FOLLOW BAR: this bar's too, till its first stab) */
}
static void lp_over_off(void)                           /* a key's bar over the LOOP done: the recorded roots and hands */
{
    lp_over = 0; lp_over_stab = 0;
    if (knob[K_KMODE]) { sw_own = lp_over_was; E.chord.p.own = sw_own; E.chord.p.own_shift = 0; }
    lp_root_due = 1;                                    /* (the bass: the loop's root from the bar's one) */
}
static void sw_step_on(void)                            /* the next 16th: PLAY's groove, ANSWER */
{
    uint32_t pat = knob[K_PATTERN] < PATTERNS ? knob[K_PATTERN] : 0u;
    sw_step = (sw_step + 1u) & 15u;
    if (!sw_step) sw_bars++;
    if (hq_pend && !(sw_step & 3u)) { hq_pend = 0; ln_hold_apply(hq_want); }   /* HOLD on the beat */
    if (mu_pend && !sw_step) { mu_on = mu_want; mu_pend = 0; }               /* MUTE on the bar line */
    an_tick();
    if (sw_groove) cw_step(sw_step);
    if (!sw_groove) { pp_pend = 0; pp_step(); E.old = 0; d2_pend = 0; sw_gate_left = 0; sw_pend = 0; dr_pend = 0; bs_pend = 0; bt_hp = 0; lp_over = 0; if (bs_left) { bs_left = 0; sw_bass_off(); } return; }
    if (lp_over && !sw_step && (int32_t)(sw_bars - lp_over_until) >= 0) {   /* (the bar it ends on: held, the next) */
        if (lp_over_held) lp_over_until = sw_bars + 1u;
        else lp_over_off();
    }
    if (lp_root_due) { lp_root_due = 0; if (pat == PAT_LOOP) lp_root_take(); }
    if (!sw_step) ev_bar();                             /* (PAD 3: this bar's move, before its stab) */
    dr_step();
    d2_step();
    if (sw_gate_left && --sw_gate_left == 0u) sw_release();
    sw_stab_step(pat);
    bs_step();                                          /* (after this 16th's stab: the bass hears its root) */
    pp_step();                                          /* (and the pad its chord) */
}
static void sw_stab_step(uint32_t pat)                  /* this 16th's groove or loop stab */
{
    uint32_t acc;
    if (pat == PAT_LOOP) {                              /* LOOP: its place now */
        uint32_t at = sw_step_now(), src = lp_src(at), rt = src < LP_MAX ? lp_root[src] : 0u;
        if (at == lp_skip) { lp_skip = 0xFFu; return; }
        if (!rt) return;
        if (lp_over) {                                  /* a key over it: its root (NOTES: its hand), the loop's rhythm */
            sw_root = lp_over_root; lp_over_stab = 0;
            if (knob[K_KMODE]) { sw_own = lp_over_own; E.chord.p.own = sw_own; E.chord.p.own_shift = 0; }
        } else {
            int32_t r = (int32_t)rt + (int32_t)sw_kv[K_LP_SHIFT] - 12 + lp_live;
            sw_root = (uint32_t)(r < 24 ? 24 : r > 96 ? 96 : r);
            if (knob[K_KMODE] && lp_vox[src]) {        /* NOTES: the place's voicing, moved as its root is */
                sw_own = lp_vmask[(lp_vox[src] - 1u) % 3u];
                E.chord.p.own = sw_own; E.chord.p.own_shift = (int)sw_root - (int)rt;
            }
        }
        sw_loop_gate = lp_len[src]; sw_loop_vel = lp_vel[src] ? lp_vel[src] : 1u;
        if ((sw_step & 1u) && sw_kv[K_SWING]) {
            sw_pend = 1u + (uint32_t)((float)sw_f16 * 0.04f * (float)sw_kv[K_SWING]);
            sw_pend_vel = 0;
        } else sw_groove_stab(0);
        return;
    }
    sw_loop_gate = 0; sw_loop_vel = 0;
    if (!((pat_mask(pat) >> sw_step) & 1u)) return;
    acc = sw_step == PAT_ACCENT[pat];
    if ((sw_step & 1u) && sw_kv[K_SWING]) {
        sw_pend = 1u + (uint32_t)((float)sw_f16 * 0.04f * (float)sw_kv[K_SWING]);   /* frames, Q8 */
        sw_pend_vel = acc;
    } else sw_groove_stab(acc);
}
static uint32_t mf_lowest(void)
{
    uint32_t w;
    for (w = 0; w < 4u; w++)
        if (mf.held[w]) return w * 32u + (uint32_t)__builtin_ctz(mf.held[w]);
    return 128u;
}
static void mf_notes_off(void)
{
    mf.held[0] = mf.held[1] = mf.held[2] = mf.held[3] = 0;
    mf.gather = 0;
    if (mf.stabbed && sw_live()) sw_release();
    mf.stabbed = 0;
}
static void mf_pulse(uint32_t t, uint32_t src)
{
    uint32_t d = t - mf.last;
    if (sw_sync == src && d < MF_LOST) {
        float iv = (float)d;
        mf.iv = mf.iv > 0.0f ? mf.iv + (iv - mf.iv) * 0.08f : iv;   /* about a beat's pulses */
        float f = 6.0f * mf.iv * (256.0f / (float)MF_TICKS_FRAME);
        f = fm_clampf(f, WX_SRF * 60.0f * 256.0f / (300.0f * 4.0f), WX_SRF * 60.0f * 256.0f / (30.0f * 4.0f));
        sw_f16 = (uint32_t)f;
    } else if (sw_sync != src) {
        if (sw_sync && t - mf.last < MF_LOST) return;  /* another source is followed: this one waits */
        sw_sync = src; mf.iv = 0.0f;
    }
    mf.last = t;
    if (++mf.pc >= 6u) { mf.pc = 0; sw_q8 = 0; sw_step_on(); }
    else sw_q8 = mf.pc * (sw_f16 / 6u);
}
static int mf_key(uint32_t c, uint32_t on)              /* the keys' CCs 20-22, and FADERS' links to them; 0: not one */
{
    if (c == MC_THROW) { if (on) sw_throw(); }
    else if (c == MC_HOLD) sw_cc_hold = (uint8_t)(on ? 2u : 1u);
    else if (c == MC_REVERSE) sw_cc_rev = (uint8_t)(on ? 2u : 1u);
    else return 0;
    return 1;
}
static void mf_cc(uint32_t c, uint32_t v)
{
    uint32_t k, hit = 0;
    fd_last = c << 8 | v; fd_n++;
    for (k = 0; k < FD_SLOTS; k++)                      /* FADERS' links first */
        if (fd_cc[k] == c) {
            const uint32_t t = fd_tgt[k], on = v >= 64u, was = (fd_high >> k) & 1u;
            hit = 1;
            fd_high = (fd_high & ~(1u << k)) | on << k;
            if (t < K_FD_SLOT) sw_cc_knob[t] = (uint8_t)(v + 1u);
            else if (t == FD_SPEED) sw_cc_speed = (uint8_t)(v + 1u);
            else if (on != was) (void)mf_key(MC_THROW + t - FD_THROW, on);
        }
    if (hit) return;
    for (k = 0; k < sizeof MIDI_CC_KNOB / sizeof MIDI_CC_KNOB[0]; k++)
        if (MIDI_CC_KNOB[k][0] == c) { sw_cc_knob[MIDI_CC_KNOB[k][1]] = (uint8_t)(v + 1u); return; }
    if (mf_key(c, v >= 64u)) return;
    if (c == MC_PURGE && v >= 64u) sw_purge();
    else if (c >= MC_HOLD_A && c < MC_HOLD_A + 4u) sw_cc_line[c - MC_HOLD_A] = (uint8_t)(v >= 64u ? 2u : 1u);
    else if (c == MC_MUTE_DRUMS || c == MC_MUTE_BASS) sw_cc_mute[c - MC_MUTE_DRUMS] = (uint8_t)(v >= 64u ? 2u : 1u);
    else if (c == 123u) mf_notes_off();
}
#include "sw_crow.c"                                    /* CROW (1.1): crow, Just Friends and W/ (after mf_cc: its inputs are links) */
static void sw_midi(void)                               /* the events due by this block */
{
    uint32_t left = 64u;
    if (midi_in_overflow) {                             /* a lost note-off must never leave a chord ringing */
        mi_r = mi_w;
        mf_notes_off();
        RING_PUBLISH();
        midi_in_overflow = 0;
    }
    while (mi_r != mi_w && left--) {
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], st = (pkt >> 8) & 0xFFu, t = midi_in_time[at];
        uint32_t src = midi_in_source[at] == 2u ? 2u : 1u, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (midi_render_timed && (int32_t)(t - midi_render_time) > 0)
            break;                                      /* (not yet: a later block's) */
        mi_r++; mon_midi(&mon_min, st, d1, d2);
        if (st == 0xF8u) mf_pulse(t, src);
        else if (st == 0xFAu || st == 0xFBu) {          /* Start, Continue */
            if (sw_sync && sw_sync != src && t - mf.last < MF_LOST) continue;
            sw_sync = src;
            if (st == 0xFAu) { sw_step = 15u; mf.pc = 5u; sw_q8 = sw_f16 - 1u; }   /* the next pulse: the top */
            sw_groove = 1; lp_root_due = 1;
        } else if (st == 0xFCu) {                       /* Stop */
            if (sw_sync && sw_sync != src) continue;
            sw_groove = 0;
            sw_release();
        } else if (st == 0xF2u) {                       /* Song Position: in 16ths */
            sw_step = ((d1 | d2 << 7) + 15u) & 15u; mf.pc = 5u; sw_q8 = sw_f16 - 1u; lp_root_due = 1;
        } else if ((st & 0xF0u) == 0x90u && d2) {
            mf.held[d1 >> 5] |= 1u << (d1 & 31u);
            if (!mf.gather) mf.low_vel = 0;
            if (d2 > mf.low_vel) mf.low_vel = d2;
            mf.last_note = d1;
            mf.gather = 4u;                             /* ~3 ms: the chord's other notes */
        } else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) {
            mf.held[d1 >> 5] &= ~(1u << (d1 & 31u));
            if (mf_lowest() == 128u && !mf.gather) {
                if (mf.stabbed && sw_live()) { sw_release(); an_release(); }
                mf.stabbed = 0;
            }
        } else if ((st & 0xF0u) == 0xB0u)
            mf_cc(d1, d2);
        RING_PUBLISH();
    }
    if (mf.gather && !--mf.gather) {                    /* the chord gathered: its lowest note is the root */
        uint32_t r = mf_lowest();
        if (r == 128u) r = mf.last_note;                /* (a chord shorter than the gathering) */
        while (r < 36u) r += 12u;
        while (r > 71u) r -= 12u;
        sw_root = r;
        if (sw_live()) {                                /* (stopped, or HAND: the notes play) */
            sw_stab((int)r, 0.5f + 0.5f * (float)mf.low_vel / 127.0f);
            rec_stab(&REC, sw_vpos16());
            mf.stabbed = 1;
            an_hear(r, mf.low_vel, 0);
            if (mf_lowest() == 128u) { sw_release(); mf.stabbed = 0; }
        }
    }
    if (sw_sync && (int32_t)(midi_render_time - mf.last) > (int32_t)MF_LOST)
        sw_sync = 0;                                    /* the clock stopped: the bar runs on at its tempo */
}

/* USB IN: the computer's audio for the echoes, read from the platform's playback ring ahead of ua_audio, which then
 * moves past it (and mixes it in dry at DRY, app_audio_usb_q12). Only what has arrived; silence otherwise */
static uint32_t usb_in_have, usb_in_at;
SW_INLINE void usb_in_take(uint32_t j)
{
    uint32_t i;
#if MELODEE_USB_AUDIO
    if (usb_in_have > j) {
        for (i = 0; i < BLOCK; i++) {
            uint32_t p = ((usb_in_at + j + i) & (UA_RING - 1u)) * 2u;
            int ok = j + i < usb_in_have;
            E.in_l[i] = ok ? (float)ua.play[p] * (0.4f / 32768.0f) : 0.0f;
            E.in_r[i] = ok ? (float)ua.play[p + 1u] * (0.4f / 32768.0f) : 0.0f;
        }
        return;
    }
#endif
    (void)j;
    for (i = 0; i < BLOCK; i++) E.in_l[i] = E.in_r[i] = 0.0f;
}
static SW_HOT void app_audio_block(int32_t *out, uint32_t n, uint32_t t_out)
{
    uint32_t i, j;
    (void)t_out;
    usb_in_have = 0;
#if MELODEE_USB_AUDIO
    if (ua.play_alt && ua.play_ready && usb.up && usb.config && !usb.suspended) {
        usb_in_at = ua.pr;
        usb_in_have = *(volatile uint32_t *)&ua.pw - usb_in_at;
        if (usb_in_have > UA_RING) usb_in_have = 0;     /* (a reset under way) */
    }
#endif
    while (ev_r != ev_w) {                              /* the main loop's events */
        uint32_t e = ev_q[ev_r & 15u];
        ev_r++;
        switch (e >> 8) {
        case EV_STAB: sw_stab((int)(e & 0xFFu), 0.85f); rec_stab(&REC, sw_vpos16()); an_hear(e & 0xFFu, 108u, 0); break;
        case EV_RELEASE: sw_release(); an_release(); break;
        case EV_THROW: sw_throw(); break;
        case EV_RETUNE: sw_retune(); break;
        case EV_PAD_OFF: pad_off(&E.pad); break;        /* (INIT: the pad lets go, its +PAD notes too) */
        case EV_XCUT: chord_cut(&E.chord); pad_cut(&E.pad); sw_bass_off(); E.old = (e & 1u) ? &d2 : 0; break;   /* (PRESET LOAD MIX: faded, now cut; the old kit on) */
        case EV_PAD_NOTES: pad_room(&E.pad, E.pad.room); break;   /* (PAD NOTES turned: the held chord as many notes now) */
        case EV_BASS: sw_bass_note((int)(e & 0x7Fu), 1.0f, (int)(0.3f * SR)); E.bass.hz = E.bass.hz_to; break;   /* (BSTEP: the note placed, heard) */
        default: sw_purge(); break;
        }
    }
    sw_midi();
    float vol = (float)sw_master * (32767.0f / 1024.0f);
    for (j = 0; j + BLOCK <= n; j += BLOCK) {
        /* the bar turns always (the record); PLAY: stabs on the offbeat eighths (16ths 2, 6, 10, 14), a 16th long.
         * Following a clock, its pulses turn the 16ths (mf_pulse): the frames only move the needle between them */
        uint32_t f = sw_f16;
        if (sw_restart) { sw_restart = 0; lp_root_due = 1; lp_over = 0; sw_step = 15u; sw_q8 = f - 1u; sw_bars = 0xFFFFFFFFu; mo_pc = 6u; }   /* the next frames: the bar's top */
        sw_q8 += BLOCK * 256u;
        if (sw_sync) {
            uint32_t lim = (mf.pc + 1u) * (f / 6u);
            if (sw_q8 >= lim) sw_q8 = lim - 1u;
        } else {
            mo_pulses(f, sw_q8 < f ? sw_q8 : f - 1u);   /* MIDI OUT's clock: this 16th's pulses, then the next's */
            if (sw_q8 >= f) {
                sw_q8 -= f;
                if (sw_q8 >= f) sw_q8 = 0;
                sw_step_on();
                mo_pc = 0;
                mo_pulses(f, sw_q8);
            }
        }
        mo_block();
        if (pp_pend) {                                  /* the pad's, the same */
            if (pp_pend <= BLOCK * 256u) { pp_pend = 0; if (sw_groove) pad_step(&E.pad, pp_pend_n, pp_hold((uint32_t)(0.04f * (float)sw_kv[K_SWING] * (float)(sw_f16 >> 8)))); }
            else pp_pend -= BLOCK * 256u;
        }
        if (bs_pend) {                                  /* the bass's swung 16th, the same */
            if (bs_pend <= BLOCK * 256u) {
                bs_pend = 0;
                if (sw_groove) { sw_bass_note((int)(bs_pend_note & 0x7Fu), bs_pend_note & 0x100u ? 1.0f : 1.0f - 0.02f * sw_kf[K_BS_ACCENT], (int)bs_pend_hold); if (bs_pend_note & 0x200u) E.bass.hz = E.bass.hz_to; }
            }
            else bs_pend -= BLOCK * 256u;
        }
        if (bt_hp) {                                    /* BASS STEPS' 32nd: the same */
            if (bt_hp <= BLOCK * 256u) {
                bt_hp = 0;
                if (sw_groove) { sw_bass_note((int)(bt_hp_note & 0x7Fu), bt_hp_note & 0x100u ? 1.0f : 1.0f - 0.02f * sw_kf[K_BS_ACCENT], (int)bt_hp_hold); if (bt_hp_note & 0x200u) E.bass.hz = E.bass.hz_to; }
            }
            else bt_hp -= BLOCK * 256u;
        }
        if (dr_pend) {                                  /* the drums' swung 16th, held back as the stab */
            if (dr_pend <= BLOCK * 256u) { dr_pend = 0; if (sw_groove) dr_play(dr_pend_hits); }
            else dr_pend -= BLOCK * 256u;
        }
        if (d2_pend) {                                  /* (the old kit's, the same) */
            if (d2_pend <= BLOCK * 256u) { d2_pend = 0; if (sw_groove) d2_play(d2_pend_hits); }
            else d2_pend -= BLOCK * 256u;
        }
        if (sw_pend) {                                  /* a swung stab, held back */
            if (sw_pend <= BLOCK * 256u) { sw_pend = 0; if (sw_groove) sw_groove_stab(sw_pend_vel); }
            else sw_pend -= BLOCK * 256u;
        }
        {   /* the LFOs synced: their phase from the bar (64 bars hold every cycle a whole number of times) */
            float len = sw_lfo_len, len2 = sw_lfo2_len, len3 = sw_lfo3_len;
            float pos = (float)((sw_bars & 63u) * 16u + sw_step) + (float)(sw_q8 < f ? sw_q8 : f - 1u) / (float)f;
            if (len > 0.0f) {
                float ph = pos / len;
                E.chord.p.lfo_lock = ph - (float)(int)ph;
            } else E.chord.p.lfo_lock = -1.0f;
            if (len2 > 0.0f) {
                float ph = pos / len2;
                E.chord.p.lfo2_lock = ph - (float)(int)ph;
            } else E.chord.p.lfo2_lock = -1.0f;
            if (len3 > 0.0f) {
                float ph = pos / len3;
                E.chord.p.lfo3_lock = ph - (float)(int)ph;
            } else E.chord.p.lfo3_lock = -1.0f;
        }
        usb_in_take(j);
        sw_render();
        sw_vis_turn(f);
        {   /* PAD MOVE: TONE swept up and back, a smooth cycle over MOVE RATE's bars, from the bar line while PLAY
             * runs (stopped: on at the tempo, from where it was) */
            static float ph;
            float bars = (float)PD_RATE_BARS[sw_kv[K_PD_RATE] < PD_RATES ? sw_kv[K_PD_RATE] : 1u];
            if (sw_groove) ph = ((float)(sw_bars % (uint32_t)bars) + (float)sw_pos16() * (1.0f / 65536.0f)) / bars;
            else { ph += (float)BLOCK / (WX_SRF * 16.0f * sw_step_s * bars); if (ph >= 1.0f) ph -= 1.0f; }
            E.pad.mv = E.pad.move * (0.5f - 0.5f * fm_cosf(6.2831853f * ph));
        }
        E.tape.p.rev_hz = rv_v;                         /* SURFACE: WARP once a turn; the crackle while the record turns */
        E.tape.p.turn = rv_run && rv_vrun > 0.0f ? fm_minf(1.0f, rv_v / rv_vrun) : 0.0f;
        rec_cut(&REC, sw_vpos16(), E.delay.vis, E.delay.vis_n, E.m.wet);   /* the echoes cut into the grooves */
        E.delay.vis[0] = E.delay.vis[1] = E.delay.vis[2] = E.delay.vis[3] = 0.0f;
        E.delay.vis_n = 0;
        for (i = 0; i < BLOCK; i++) {                   /* Q15 (the platform's -6 dBFS ceiling), the master knob */
            out[2u * (j + i)] = (int32_t)(fm_clampf(sw_L[i], -1.0f, 1.0f) * vol);
            out[2u * (j + i) + 1u] = (int32_t)(fm_clampf(sw_R[i], -1.0f, 1.0f) * vol);
        }
    }
}
#if MELODEE_USB_AUDIO
static const int32_t *app_audio_stems(void) { return 0; }   /* (the computer records Soft Wax's stereo mix) */
static uint32_t app_audio_usb_q12(void) { return (uint32_t)(sw_kf[K_IN_DRY] * (4096.0f / 20.0f)); }   /* USB IN: DRY */
#endif
static void app_audio_post(int32_t *out, uint32_t n) { (void)out; (void)n; }
/* too much for the FM-1 (two blocks in a row over 92 %, or one over 97 %): a note goes (the pad's first, then the stab's),
 * at most one every 40 ms so that each one's effect shows first, and chord_on keeps to the notes that fitted
 * (E.chord.room). A note comes back after a second under 88 %: under the line it was shed at, with a margin, so a load
 * sitting at 80-90 % with drums and bass gets its notes back (Theo: the pad faded more often than not). If one comes
 * back only to be shed again within 3 s, the next waits twice as long (up to 8 s); 8 s with nothing shed, a second
 * again. Another ENGINE starts afresh */
static uint32_t sw_shed_n;                              /* notes let go so (the tests) */
static void sw_overload(uint32_t q8)
{
    static uint32_t over, wait, calm, eng = 99u, need = 1u, since_back = 0xFFFFFFFFu, since_shed = 0xFFFFFFFFu;
    const uint32_t S = WX_SR / HALF_FRAMES;            /* (halves a second) */
    if (E.chord.p.engine != (int)eng) { eng = (uint32_t)E.chord.p.engine; E.chord.room = VOICES; E.pad.room = PAD_NOTES; calm = 0; need = 1u; }
    if (since_back != 0xFFFFFFFFu) since_back++;
    if (since_shed != 0xFFFFFFFFu) since_shed++;
    over = q8 >= 236u ? over + 1u : 0u;
    if (wait) wait--;
    else if (over >= 2u || q8 >= 248u) {
        int n = chord_count(&E.chord), p = pad_count(&E.pad);
        uint32_t was = sw_shed_n;
        if (p > 1) { pad_shed(&E.pad, p - 1); E.pad.room = p - 1; sw_shed_n++; }   /* (the pad's notes go first, down to one) */
        else if (n > 1 && chord_shed(&E.chord, n - 1)) { sw_shed_n++; E.chord.room = n - 1; }
        else if (p) { pad_shed(&E.pad, 0); E.pad.room = 0; sw_shed_n++; }   /* (then the stab's, then the pad's last) */
        wait = WX_SR * 40u / 1000u / HALF_FRAMES + 1u;   /* (40 ms: a drum hit's spike passes before the next goes) */
        if (sw_shed_n != was) {
            if (since_back < 3u * S && need < 8u) need *= 2u;   /* (back, and shed again soon: wait longer next time) */
            since_shed = 0; since_back = 0xFFFFFFFFu; calm = 0;
        }
    }
    if (since_shed != 0xFFFFFFFFu && since_shed >= 8u * S) need = 1u;   /* (a quiet stretch: a second again) */
    calm = q8 < 225u ? calm + 1u : 0u;                  /* (88 %: under the shedding line, 92 %, with a margin) */
    if (calm >= need * S) {                             /* calm long enough: a note back, the stab's first, then the pad's,
                                                         * sounding again at once if its chord still holds (pad_room) */
        calm = 0;
        if (E.chord.room < VOICES) { E.chord.room++; since_back = 0; }
        else if (E.pad.room < PAD_NOTES) { pad_room(&E.pad, E.pad.room + 1); since_back = 0; }
    }
}
static uint32_t app_audio_done(uint32_t all)
{
    uint32_t q8 = all / FM1_TICKS_PER_US * 256u / (HALF_FRAMES * 1000000u / WX_SR);
    sw_cpu_q8 = q8 > sw_cpu_q8 ? q8 : sw_cpu_q8 - ((sw_cpu_q8 - q8) >> 6);   /* the peak, falling slowly */
    sw_overload(q8);
    return q8;
}
