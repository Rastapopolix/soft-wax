/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the sub-bass (bass.h). */
#include "bass.h"

void bass_init(Bass *b)
{
    *b = (Bass){0};
    b->hz = b->hz_to = 55.0f;
    b->kg = 1.0f - fm_expf(-1.0f / (0.012f * SR));       /* the glide: ~12 ms */
    b->bite = 0.5f; b->decay = 0.2f;
}

void bass_note(Bass *b, int note, float vel, int hold)
{
    b->hold = hold;
    b->hz_to = 440.0f * fm_exp2f((float)(note - 69) * (1.0f / 12.0f));
    if (b->env < 0.01f) b->hz = b->hz_to;                 /* (from silence: no glide in) */
    b->gate = clampf(vel, 0.0f, 1.0f);
    b->fe = 1.0f; b->acc = b->gate;                       /* (every note opens the filter, tied ones too) */
}

void bass_off(Bass *b) { b->gate = 0.0f; b->hold = 0; }
void bass_duck(Bass *b) { b->duck_to = 1.0f; }

/* the duck: as a sidechain compressor keyed by the kick, the line dips to -8 dB in 2 ms and comes back over ~100 ms, so
 * the two don't fight over the low end */
#define BS_DUCK 0.6f

/* PLUCK and ACID: a saw (its corner rounded over two samples) into a two-pole state-variable low-pass, the sub's sine beside
 * it so the low end stays when the filter shuts or rings. The cutoff moves every 8 samples: one exp2 and one division then */
#define BS_CTL 8
SW_HOT static void bass_voice(Bass *b, float *L, float *R, int n)
{
    const int acid = b->sound == BS_ACID;
    const float ka = 1.0f - fm_expf(-1.0f / ((acid ? 0.002f : 0.0012f) * SR)), kr = 1.0f - fm_expf(-1.0f / (0.02f * SR));
    const float t = clampf(b->tone + 0.5f * b->mt, 0.0f, 1.0f), kf = fm_expf(-(float)BS_CTL / (b->decay * SR));
    const float base = acid ? 110.0f * fm_exp2f(3.0f * t) : 160.0f * fm_exp2f(2.6f * t);
    const float open = (acid ? 1.0f + 4.5f * b->bite : 1.5f + 4.0f * b->bite) * (0.55f + 0.45f * b->acc);
    const float k = acid ? 0.62f - 0.5f * b->bite : 1.3f;  /* (1/Q: ACID rings more with BITE; PLUCK hardly) */
    const float kda = 1.0f - fm_expf(-1.0f / (0.002f * SR)), kdr = fm_expf(-1.0f / (0.06f * SR));
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, body = 0.0f;
    for (int i = 0; i < n; i++) {
        if (!(i & (BS_CTL - 1))) {
            const float g = 3.14159265f / SR * fm_minf(base * fm_exp2f(open * b->fe), 6000.0f), gt = g * (1.0f + 0.3333f * g * g);   /* (tan, near enough under 6 kHz) */
            a1 = 1.0f / (1.0f + gt * (gt + k)); a2 = gt * a1; a3 = gt * a2;
            body = acid ? 1.0f : 0.62f + 0.6f * b->fe;    /* PLUCK: the knock, then the round low end */
            b->fe *= kf;
        }
        if (b->hold > 0 && --b->hold == 0) b->gate = 0.0f;
        b->hz += (b->hz_to - b->hz) * b->kg;
        const float d = b->hz * (1.0f / SR);
        b->ph += d;
        if (b->ph >= 1.0f) b->ph -= 1.0f;
        b->env += (b->gate - b->env) * (b->gate > b->env ? ka : kr);
        float w = 2.0f * b->ph - 1.0f;
        if (b->ph < d) { const float x = b->ph / d; w -= x + x - x * x - 1.0f; }
        else if (b->ph > 1.0f - d) { const float x = (b->ph - 1.0f) / d; w -= x * x + x + x + 1.0f; }
        const float s = fm_sinf(6.2831853f * b->ph), v3 = w - b->s2, v1 = a1 * b->s1 + a2 * v3, v2 = b->s2 + a2 * b->s1 + a3 * v3;
        b->s1 = 2.0f * v1 - b->s1; b->s2 = 2.0f * v2 - b->s2;
        float x = acid ? 1.15f * v2 - 0.1f * s : 0.95f * v2 - 0.5f * s;   /* (the saw's own lowest is a sine the other way up) */
        x = clampf(x, -1.6f, 1.6f); x *= 1.0f - 0.13f * x * x;   /* a soft top */
        b->duck += (b->duck_to - b->duck) * kda; b->duck_to *= kdr;
        const float y = x * body * b->env * b->level * (1.0f - BS_DUCK * b->duck);
        L[i] += y; R[i] += y;
    }
}

SW_HOT void bass_block(Bass *b, float *L, float *R, int n)
{
    if (b->sound != BS_SUB && !(b->gate <= 0.0f && b->env < 1e-5f)) { bass_voice(b, L, R, n); return; }
    const float ka = 1.0f - fm_expf(-1.0f / (0.004f * SR)), kr = 1.0f - fm_expf(-1.0f / (0.03f * SR));
    const float t = clampf(b->tone + 0.5f * b->mt, 0.0f, 1.0f), klp = 1.0f - fm_expf(-6.2831853f * 200.0f * fm_exp2f(2.6f * t) / SR);
    const float oct = 0.1f + 0.3f * t;
    const float kda = 1.0f - fm_expf(-1.0f / (0.002f * SR)), kdr = fm_expf(-1.0f / (0.06f * SR));
    if (b->gate <= 0.0f && b->env < 1e-5f) { b->env = 0.0f; b->duck = b->duck_to = 0.0f; b->s1 = b->s2 = 0.0f; return; }   /* idle: nothing */
    for (int i = 0; i < n; i++) {
        if (b->hold > 0 && --b->hold == 0) b->gate = 0.0f;   /* LENGTH: let go */
        b->hz += (b->hz_to - b->hz) * b->kg;
        b->ph += b->hz * (1.0f / SR);
        if (b->ph >= 1.0f) b->ph -= 1.0f;
        b->env += (b->gate - b->env) * (b->gate > b->env ? ka : kr);
        float s = fm_sinf(6.2831853f * b->ph), o = fm_sinf(12.566371f * b->ph);
        float x = s + oct * o;
        x = x * (1.5f - 0.5f * x * x * 0.44f);            /* a soft fold: a little weight above the fundamental */
        b->lp += (x - b->lp) * klp;
        b->duck += (b->duck_to - b->duck) * kda; b->duck_to *= kdr;
        float y = b->lp * b->env * b->level * (1.0f - BS_DUCK * b->duck);
        L[i] += y; R[i] += y;
    }
}
