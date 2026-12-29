/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the sub-bass. One mono voice under the chords: a sine with a little of its octave and a soft fold for weight
 * on small speakers, a gentle low-pass, a short attack and a release; notes glide a few ms (legato). Dry, beside the
 * drums: not into the delay or the reverb. The line itself (which notes, when) is the app's (bass in app.c).
 * Three SOUNDS (issue #272): SUB, that sine; PLUCK, a bright saw through a filter that shuts fast, over the same round sine,
 * the whole falling from a knock to a held low end; ACID, a saw through a resonant low-pass that opens on each note. */
#ifndef SOFTWAX_BASS_H
#define SOFTWAX_BASS_H
#include "dsp.h"

enum { BS_SUB, BS_PLUCK, BS_ACID, BS_SOUNDS };
typedef struct {
    float level;                                          /* 0..1 */
    float hz, hz_to, ph, env, gate, lp, kg;               /* pitch now, its target, phase, envelope, gate, filter, glide */
    float tone;                                           /* 0 dark (the low-pass at 200 Hz) .. 1 bright (1.2 kHz, more octave) */
    float mt;                                             /* an LFO on TONE, +-: engine_side's */
    int hold;                                             /* samples until the note lets go (0: held until bass_off) */
    float duck, duck_to;                                  /* the kick's dip: now, and where it heads (bass_duck) */
    int sound;                                            /* BS_SUB .. */
    float bite, decay;                                    /* PLUCK, ACID: 0..1, how far a note opens the filter; how long it takes to shut, seconds */
    float fe, s1, s2, acc;                                /* the filter's envelope (1 at a note), its state, the note's own weight */
} Bass;

void bass_init(Bass *b);
void bass_note(Bass *b, int note, float vel, int hold);   /* between blocks; legato if sounding; hold: samples (0: on) */
void bass_off(Bass *b);
void bass_duck(Bass *b);                                  /* a kick now: the line dips under it, back in ~0.1 s */
void bass_block(Bass *b, float *L, float *R, int n);      /* adds into L, R */
#endif
