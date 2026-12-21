/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the combs (Theo 2026-12-22), on the PC (app_host.py; make test). FILTER TYPE COMB on the stabs: noise
 * through it rings at CUTOFF's pitch (its period's autocorrelation high, half of it low), RESO rings it longer, never
 * a blast. ECHO FILTER COMB: the echoes come out combed at ECHO CUTOFF's pitch; its length glides; finite at the top */
#include <stdio.h>
#include <math.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; } int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }

#define N 16384
static float sig[N];
static double ac(int lag) { double a = 0, e = 0; for (int i = 0; i + lag < N; i++) { a += sig[i] * sig[i + lag]; e += sig[i] * sig[i]; } return a / (e + 1e-12); }

static int ft = FT_COMB;
static float stab_comb(float cutoff, float reso, double *peak)   /* noise through a voice's COMB; the level */
{
    static Chord c; static float L[BLOCK], R[BLOCK];
    chord_init(&c);
    ChordParams *p = &c.p;
    p->engine = ENG_VA; p->wave = W_SAW; p->noise = 1.0f; p->notes = 1; p->stack = 1; p->type = CH_M7;
    p->ftype = ft; p->cutoff = cutoff; p->reso = reso; p->fenv = 0.0f; p->keytrack = 0.0f;
    p->a = 0.001f; p->d = 4.0f; p->s = 1.0f; p->r = 0.1f; p->level = 0.5f; p->lfo_depth = p->lfo2_depth = p->lfo3_depth = 0.0f;
    chord_on(&c, 24, 1.0f);                                  /* (a low note: its saw well under the comb's pitch) */
    *peak = 0;
    for (int b = 0, i = 0; b < (N + 8192) / BLOCK; b++) {
        for (int k = 0; k < BLOCK; k++) L[k] = R[k] = 0.0f;
        chord_prep(&c, BLOCK); chord_voices(&c, L, R, BLOCK, 0, 1);
        for (int k = 0; k < BLOCK; k++) {
            if (!isfinite(L[k])) *peak = 1e9;
            if (fabs(L[k]) > *peak) *peak = fabs(L[k]);
            if (b * BLOCK >= 8192 && i < N) sig[i++] = L[k] + R[k];
        }
    }
    double e = 0; for (int i = 0; i < N; i++) e += sig[i] * sig[i];
    return (float)sqrt(e / N);
}

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms); sw_master = 1024;
    char v[16];

    /* the knobs: FILTER TYPE's fifth, ECHO FILTER's fourth, both named COMB */
    ok(K_MAX[K_FTYPE] == 4u && K_MAX[K_FB_FILTER] == 3u, "COMB: FILTER TYPE's fifth, ECHO FILTER's fourth");
    knob[K_FTYPE] = 4; knob[K_FB_FILTER] = DF_COMB; app_frame(fm1_ms += 17);
    sw_val_text(K_FTYPE, v); ok(!strcmp(v, "COMB") && E.chord.p.ftype == FT_COMB, "FILTER TYPE COMB: named, the voice's");
    sw_val_text(K_FB_FILTER, v); ok(!strcmp(v, "COMB") && E.delay.p.fmode == DF_COMB, "ECHO FILTER COMB: named, the delay's");
    knob[K_FTYPE] = 0; knob[K_FB_FILTER] = DF_LP; app_frame(fm1_ms += 17);

    /* the stabs' comb: at 441 Hz its period is 100 samples */
    {   double pk, a100, a50, pk2; float lv, lv2;
        lv = stab_comb(441.0f, 0.8f, &pk);
        a100 = ac(100); a50 = ac(50);
        printf("stab comb 441 Hz RESO 0.8: rms %.3f peak %.2f, autocorrelation at 100: %.2f, at 50: %.2f\n", lv, pk, a100, a50);
        { double pk0; ft = FT_LP; (void)stab_comb(441.0f, 0.8f, &pk0); double l100 = ac(100); ft = FT_COMB; (void)stab_comb(441.0f, 0.8f, &pk0);
          printf("  (LP at 441 Hz: autocorrelation at 100: %.2f)\n", l100);
          ok(a100 > 0.5 && a50 < a100 - 0.25 && a100 > l100 + 0.3, "noise through COMB rings at CUTOFF's pitch (LP doesn't)"); }
        ok(pk < 1.0 && lv > 0.02f, "COMB: heard, no blast");
        lv2 = stab_comb(441.0f, 0.0f, &pk2); double a0 = ac(100);
        ok(a0 < a100 - 0.15, "less RESO: less ring");
        lv2 = stab_comb(441.0f, 1.0f, &pk2);
        ok(pk2 < 1.0 && isfinite(lv2), "RESO at the top: finite, no blast");
        lv2 = stab_comb(220.5f, 0.8f, &pk2); printf("  (220 Hz: at 200: %.2f, at 100: %.2f)\n", ac(200), ac(100)); ok(ac(200) > 0.45 && ac(200) > ac(100) + 0.1, "CUTOFF 220 Hz: the period twice as long");
        lv2 = stab_comb(20.0f, 1.0f, &pk2); ok(pk2 < 1.0, "CUTOFF below the line's length: held there, finite");
    }

    /* the echoes' comb: a stab's echoes come out at ECHO CUTOFF's pitch (the delay at 22.05 kHz) */
    {   static Delay d; static int16_t pool[44100]; static float inL[BLOCK], inR[BLOCK], oL[BLOCK], oR[BLOCK];
        static Rng r = {0x1234u};
        delay_init(&d, pool, 44100);
        ok(dcb_g == 0.0f && dcb_w == 0u && dcb[0][7] == 0.0f, "delay_init: the comb's line cleared (the pool isn't)");
        d.p = E.delay.p; d.p.fmode = DF_COMB; d.p.cutoff = 441.0f; d.p.reso = 0.8f; d.p.character = DC_DIGITAL; for (int l = 0; l < 4; l++) d.p.l[l].fb = 0.0f;
        double pk = 0;
        for (int b = 0, i = 0; b < (N * 2 + 16384) / BLOCK; b++) {
            for (int k = 0; k < BLOCK; k++) inL[k] = inR[k] = 0.5f * rng_f(&r);
            delay_block(&d, inL, inR, oL, oR, BLOCK);
            for (int k = 0; k < BLOCK; k++) { if (!isfinite(oL[k])) pk = 1e9; if (fabs(oL[k]) > pk) pk = fabs(oL[k]); if (b * BLOCK >= 16384 && (k & 1) && i < N) sig[i++] = oL[k]; }
        }
        double a100 = ac(100), a50 = ac(50);   /* (every other sample: the delay's rate, 50 at 22.05 kHz is 441 Hz) */
        printf("echo comb 441 Hz RESO 0.8: length %.1f, autocorrelation at 50: %.2f, at 25: %.2f, peak %.2f\n", dcb_len, a50, ac(25), pk);
        ok(fabsf(dcb_len - 50.0f) < 0.5f, "its length glides to ECHO CUTOFF's period");
        ok(a50 > 0.4 && ac(25) < a50 - 0.3 && a100 > 0.2, "the echoes ring at ECHO CUTOFF's pitch");
        ok(pk < 2.0, "finite, no blast");
        d.p.reso = 1.0f; for (int l = 0; l < 4; l++) d.p.l[l].fb = 1.25f; pk = 0;
        for (int b = 0; b < 44100 * 4 / BLOCK; b++) { for (int k = 0; k < BLOCK; k++) inL[k] = inR[k] = 0.5f * rng_f(&r); delay_block(&d, inL, inR, oL, oR, BLOCK);
            for (int k = 0; k < BLOCK; k++) { if (!isfinite(oL[k])) pk = 1e9; if (fabs(oL[k]) > pk) pk = fabs(oL[k]); } }
        printf("echo comb, RESO and FEEDBACK at the top: peak %.2f\n", pk);
        ok(pk < 2.0, "RESO and FEEDBACK at the top: finite, held");
    }
    printf("comb_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
