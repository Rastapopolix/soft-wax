/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: HOLD, a line at a time, its SPEED, BURN and TAPE's AGE and DROPOUT, and B, C and D following A (app_host.py; make test). The delay alone for
 * what is heard, the firmware's own main loop for the keys and knobs. */
#include <stdio.h>
#include <math.h>
#include <sys/mman.h>
static uint8_t nor[0x100000];
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, n_checks;
#define CHECK(c, ...) do { n_checks++; if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Delay D;
static int16_t pool[153600];
static double ph; static float hz = 300.0f, amp = 0.3f;
static float outb[44100 * 20];
static void fresh(int ch, float sec)
{
    delay_init(&D, pool, 153600);
    D.p.character = ch; D.p.drive = 0; D.p.hp = 5; D.p.cutoff = 9000;
    for (int i = 0; i < 4; i++) { D.p.l[i].time = sec; D.p.l[i].fb = 0; D.p.l[i].level = i == 0; D.p.l[i].pan = -1; }
    for (int i = 0; i < 2000; i++) { float z[BLOCK] = {0}, a[BLOCK], b[BLOCK]; delay_block(&D, z, z, a, b, BLOCK); }   /* (the times settle) */
}
static int play(float sec, float g)                     /* the left output into outb */
{
    int n = (int)(sec * 44100 / BLOCK);
    for (int i = 0; i < n; i++) {
        float in[BLOCK], r[BLOCK];
        for (int j = 0; j < BLOCK; j++) { in[j] = g * amp * (float)sin(ph); ph += 2 * M_PI * hz / 44100; }
        delay_block(&D, in, in, outb + i * BLOCK, r, BLOCK);
    }
    return n * BLOCK;
}
static float freq(int n)                                /* rising zero crossings, the first to the last */
{
    double a = -1, b = -1; int c = -1;
    for (int i = 1; i < n; i++) if (outb[i - 1] < 0 && outb[i] >= 0) { b = i - outb[i] / (outb[i] - outb[i - 1]); if (c < 0) a = b; c++; }
    return c > 0 ? (float)(c / (b - a) * 44100) : 0;
}
static float jump(int n)                                /* the sharpest corner: a click's */
{
    float m = 0;
    for (int i = 4; i < n; i++) m = fmaxf(m, fabsf(outb[i] - 2 * outb[i - 2] + outb[i - 4]));
    return m;
}
static float peak(int n) { float m = 0; for (int i = 0; i < n; i++) m = fmaxf(m, fabsf(outb[i])); return m; }
static void frames(int n) { static int32_t o[2 * BLOCK]; while (n--) { fm1_ms += 16; app_frame(fm1_ms); for (int i = 0; i < 22; i++) app_audio_block(o, BLOCK, 0); } }
static void turn(uint32_t kn, int by) { fm1_in.enc_steps[kn + 1u] += by; frames(2); }
static uint32_t hold_bit(void) { uint32_t k, p = 0; for (k = 0; k < 27u; k++) if (sw_key_black(k) && p++ == MV_HOLD) return 1u << k; return 0; }
static void hold_down(void) { fm1_in.notes |= hold_bit(); fm1_in.notes_pressed |= hold_bit(); frames(1); }
static void hold_up(void) { fm1_in.notes &= ~hold_bit(); frames(1); }
static uint32_t key_bit(uint32_t mv) { uint32_t k, p = 0; for (k = 0; k < 27u; k++) if (sw_key_black(k) && p++ == mv) return 1u << k; return 0; }
static void key_down(uint32_t mv) { fm1_in.notes |= key_bit(mv); fm1_in.notes_pressed |= key_bit(mv); frames(1); }
static void key_up(uint32_t mv) { fm1_in.notes &= ~key_bit(mv); frames(1); }
static const char *val(uint32_t k) { static char v[4][24]; static int i; i = (i + 1) & 3; sw_val_text(k, v[i]); return v[i]; }

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);

    /* each speed's pitch, forwards and backwards; 0.4 s of 300 Hz: whole cycles, so its joins don't count */
    for (int rev = 0; rev < 2; rev++)
        for (uint32_t s = 0; s < SPEEDS; s++) {
            float want = 300.0f * powf(2.0f, SPEED_ST[s] / 12.0f), got;
            fresh(DC_RESAMPLE, 0.4f); D.p.tape = D.p.flutter = 0.0f; play(1, 1);   /* (WOBBLE, FLUTTER: every character; off here) */
            D.p.l[0].hold = 1; D.p.l[0].rev = rev; D.p.l[0].speed = s == SPEED_1 ? 1.0f : fm_exp2f(SPEED_ST[s] / 12.0f);
            play(0.5f, 1);
            got = freq(play(6, 1));
            CHECK(fabsf(1200 * log2f(got / want)) < 1.0f, "%+d semitones%s: %.2f Hz, not %.2f", SPEED_ST[s], rev ? " backwards" : "", got, want);
        }
    /* the joins: 0.4 s of 301.3 Hz doesn't meet itself. No corner much sharper than the tone's own at that speed */
    hz = 301.3f;
    for (int ch = 0; ch < 2; ch++)
        for (uint32_t s = 0; s < SPEEDS; s++) {
            float own, j, w;
            fresh(ch, 0.4f); play(1, 1);
            D.p.l[0].hold = 1; D.p.l[0].speed = s == SPEED_1 ? 1.0f : fm_exp2f(SPEED_ST[s] / 12.0f);
            j = jump(play(6, 1));            /* (the tone plays on: only the joins are new) */
            w = 4 * (float)M_PI * 301.3f / 44100 * fmaxf(1.0f, fm_exp2f(SPEED_ST[s] / 12.0f)); own = 0.36f * w * w;
            CHECK(j < 3 * own + 0.004f, "a click at %+d, %s: %.4f (the tone's %.4f)", SPEED_ST[s], CHARACTER_NAME[ch], j, own);
        }
    /* away and back: the loop is whole and in step again, as one never touched */
    {
        static float ref[44100 * 2];
        double e = 0, p = 0; int n;
        for (int k = 0; k < 2; k++) {
            ph = 0; fresh(DC_RESAMPLE, 0.4f);
            for (int i = 0; i < 20; i++) { hz = 200 + 40 * i; play(0.05f, 1); }
            D.p.l[0].hold = 1; play(1, 0);
            if (k) D.p.l[0].speed = 2.0f; play(1.37f, 0);
            if (k) D.p.l[0].speed = 0.3337f; play(2.11f, 0);
            D.p.l[0].speed = 1.0f; play(8, 0);
            n = play(2, 0);
            if (!k) for (int i = 0; i < n; i++) ref[i] = outb[i];
            else for (int i = 0; i < n; i++) { e += (outb[i] - ref[i]) * (outb[i] - ref[i]); p += ref[i] * ref[i]; }
        }
        CHECK(p > 1 && 10 * log10(e / p + 1e-12) < -40, "back at 0 ST the loop is off by %.1f dB", 10 * log10(e / p + 1e-12));
    }
    /* SPEED back to 0 (Theo: up was at once, back down glided; from -5 too): the loop's own pitch at once, and still
     * in step: a loop sent away and snapped back sounds as one never touched */
    for (int ch = 0; ch < 2; ch++)
        for (int k = 0; k < 2; k++) {
            float got, sp = k ? fm_exp2f(-5.0f / 12.0f) : 2.0f;
            hz = 300; ph = 0; fresh(ch, 0.4f); D.p.tape = D.p.flutter = 0.0f; play(1, 1);
            D.p.l[0].hold = 1; play(0.5f, 0);
            D.p.l[0].speed = sp; play(1.37f, 0);
            D.p.l[0].speed = 1.0f; D.p.l[0].snap++; play(0.05f, 0);
            got = freq(play(0.2f, 0));
            CHECK(fabsf(1200 * log2f(got / 300.0f)) < 5.0f, "SPEED %s back to 0, %s: 300 Hz at once, not %.2f", k ? "-5" : "+12", CHARACTER_NAME[ch], got);
        }
    {
        static float ref[44100 * 2];
        double e = 0, p = 0; int n;
        for (int k = 0; k < 2; k++) {
            ph = 0; fresh(DC_RESAMPLE, 0.4f); D.p.tape = D.p.flutter = 0.0f;
            for (int i = 0; i < 20; i++) { hz = 200 + 40 * i; play(0.05f, 1); }
            D.p.l[0].hold = 1; play(1, 0);
            if (k) D.p.l[0].speed = fm_exp2f(-5.0f / 12.0f); play(1.37f, 0);
            if (k) { D.p.l[0].speed = 1.0f; D.p.l[0].snap++; } play(1, 0);
            n = play(2, 0);
            if (!k) for (int i = 0; i < n; i++) ref[i] = outb[i];
            else for (int i = 0; i < n; i++) { e += (outb[i] - ref[i]) * (outb[i] - ref[i]); p += ref[i] * ref[i]; }
        }
        CHECK(p > 1 && 10 * log10(e / p + 1e-12) < -40, "snapped back to 0 ST: the loop is off by %.1f dB", 10 * log10(e / p + 1e-12));
    }
    /* PING-PONG (Theo 2026-12-22): the reader bounces back and forth, turning short of the loop's join, never across it;
     * its turns as smooth as plain HOLD's playing (sound still coming in, as when played); at SPEED its pitch both ways */
    double ph_was = ph;                                 /* (the checks after: their sine where it was) */
    for (int ch = 0; ch < 2; ch++) {
        Line *l = &D.ln[0];
        int flips = 0, at_join = 0, was, n, minph = 1 << 30, maxph = 0;
        float plain;
        hz = 300; ph = 0; fresh(ch, 0.4f); D.p.tape = D.p.flutter = 0.0f; play(1, 1);
        D.p.l[0].hold = 1; play(1, 1); n = play(2, 1); plain = jump(n);   /* (plain HOLD: the sine's own corners) */
        D.p.l[0].hold = 0; play(1, 1);
        D.p.l[0].hold = 1; D.p.l[0].pong = 1; play(0.3f, 1);
        was = l->pdir;
        for (int b = 0; b < (int)(3.0f * 44100 / BLOCK); b++) {
            float in[BLOCK], a[BLOCK], r[BLOCK];
            for (int j = 0; j < BLOCK; j++) { in[j] = amp * (float)sin(ph); ph += 2 * M_PI * hz / 44100; }
            delay_block(&D, in, in, a, r, BLOCK);
            int p2 = ((l->w - l->pw - l->d0) % l->L + l->L) % l->L;
            if (p2 < minph) minph = p2;
            if (p2 > maxph) maxph = p2;
            if (p2 < 48 || p2 > l->L - 48) at_join++;
            if (l->pdir != was) { flips++; was = l->pdir; }
        }
        CHECK(flips >= 7 && flips <= 11, "PING-PONG, %s: a turn each ~0.33 s pass of a 0.4 s loop (%d in 3 s)", CHARACTER_NAME[ch], flips);
        CHECK(!at_join, "%s: never at the loop's join (%d samples; phase %d .. %d of %d)", CHARACTER_NAME[ch], at_join, minph, maxph, l->L);
        CHECK(maxph - minph > l->L * 3 / 4, "%s: over most of the loop (%d .. %d of %d)", CHARACTER_NAME[ch], minph, maxph, l->L);
        n = play(2, 1);
        CHECK(jump(n) < plain * 1.2f + 1e-4f, "%s: turns as smooth as plain HOLD (%.4f, plain %.4f)", CHARACTER_NAME[ch], jump(n), plain);
        D.p.l[0].speed = 2.0f; play(0.5f, 1);
        for (int k = 0; k < 2; k++) {                   /* each way: from just after a turn, between turns */
            was = l->pdir; while (l->pdir == was) play(0.001f, 1);
            play(0.08f, 1); n = play(0.06f, 1);         /* (the turn's speeding up done: 15 ms, five times) */
            CHECK(fabsf(1200 * log2f(freq(n) / 600.0f)) < 10.0f, "%s: SPEED +12 ping-ponged, %s: 600 Hz (%.1f)", CHARACTER_NAME[ch], l->pdir > 0 ? "forwards" : "backwards", freq(n));
        }
        D.p.l[0].speed = 1.0f; D.p.l[0].pong = 0; D.p.l[0].hold = 0; play(0.2f, 0);
    }
    ph = ph_was;
    /* one line held, the others not: A's loop rings on with no input, B dies away; let go: A takes sound again */
    hz = 300;
    fresh(DC_TAPE, 0.3f); D.p.l[1].level = 1; D.p.l[1].pan = 1; D.p.l[0].hold = 1; play(1, 1);
    fresh(DC_TAPE, 0.3f); play(1, 1); D.p.l[0].hold = 1; play(5, 0);
    { float m = 0; int n = play(0.3f, 0); for (int i = 0; i < n; i++) m = fmaxf(m, fabsf(outb[i])); CHECK(m > 0.2f, "A's loop is gone (%.3f)", m); }
    D.p.l[0].level = 0; D.p.l[1].level = 1; D.p.l[1].pan = -1; play(0.5f, 0);
    { float m = 0; int n = play(0.3f, 0); for (int i = 0; i < n; i++) m = fmaxf(m, fabsf(outb[i])); CHECK(m < 0.01f, "B is held too (%.3f)", m); }
    D.p.l[0].level = 1; D.p.l[1].level = 0; D.p.l[0].hold = 0; play(3, 0);
    { float m = 0; int n = play(0.3f, 0); for (int i = 0; i < n; i++) m = fmaxf(m, fabsf(outb[i])); CHECK(m < 0.01f, "A let go rings on (%.3f)", m); }
    { hz = 500; play(1, 1); float f = freq(play(1, 1)); CHECK(fabsf(f - 500) < 2, "A let go doesn't take sound (%.1f Hz)", f); }

    /* a held line is heard through the feedback path: the filter darkens it, and opening it again brings it back
     * whole (the loop itself untouched) */
    hz = 2000; fresh(DC_RESAMPLE, 0.4f); play(1, 1); D.p.l[0].hold = 1; play(0.5f, 0);
    { float open = peak(play(0.5f, 0));
      D.p.cutoff = 300; play(0.3f, 0); float shut = peak(play(0.5f, 0));
      D.p.cutoff = 9000; play(0.3f, 0); float back = peak(play(0.5f, 0));
      CHECK(shut < 0.25f * open && fabsf(back - open) < 0.05f * open, "held through the filter: %.3f, shut %.3f, open again %.3f", open, shut, back); }
    /* BURN: the loop written back through the path at FEEDBACK each pass, so it wears; plain HOLD doesn't */
    hz = 300;
    for (int burn = 0; burn < 2; burn++) {
        fresh(DC_RESAMPLE, 0.3f); play(1, 1); D.p.l[0].fb = 0.5f; D.p.l[0].hold = 1; D.p.l[0].burn = burn; play(0.2f, 0);
        float a = peak(play(0.3f, 0)); play(2, 0); float b = peak(play(0.3f, 0));
        if (burn) CHECK(b < 0.05f * a, "BURN at 50 %% wears the loop away (%.3f, then %.3f)", a, b);
        else CHECK(fabsf(b - a) < 0.02f * a, "plain HOLD keeps the loop (%.3f, then %.3f)", a, b);
    }
    {   /* BURN at full FEEDBACK with the filter low: the loop darkens pass by pass (a 2 kHz tone fades, a 150 Hz stays) */
        float left[2];
        for (int k = 0; k < 2; k++) {
            hz = k ? 150 : 2000; fresh(DC_RESAMPLE, 0.3f); D.p.cutoff = 1200; play(1, 1);
            D.p.l[0].fb = 1.0f; D.p.l[0].hold = 1; D.p.l[0].burn = 1; play(0.1f, 0);
            float a = peak(play(0.3f, 0)); play(3, 0); left[k] = peak(play(0.3f, 0)) / a;
        }
        CHECK(left[0] < 0.2f && left[1] > 0.6f, "BURN darkens: 2 kHz keeps %.2f, 150 Hz %.2f", left[0], left[1]);
    }
    /* AGE: each pass loses top. DROPOUT: a held loop dips now and then */
    {
        float e[2];
        for (int k = 0; k < 2; k++) { hz = 3000; fresh(DC_RESAMPLE, 0.3f); D.p.age = (float)k; play(1, 1); D.p.l[0].hold = 1; play(0.3f, 0); e[k] = peak(play(0.5f, 0)); }
        CHECK(e[1] < 0.6f * e[0], "AGE darkens a pass: 3 kHz %.3f, aged %.3f", e[0], e[1]);
        int dips[2];
        for (int k = 0; k < 2; k++) {
            hz = 300; fresh(DC_RESAMPLE, 0.3f); D.p.dropout = (float)k; play(1, 1); D.p.l[0].hold = 1; play(0.3f, 0);
            int n = play(4, 0); dips[k] = 0;
            for (int i = 0; i + 441 <= n; i += 441) { float m = 0; for (int j = 0; j < 441; j++) m = fmaxf(m, fabsf(outb[i + j])); dips[k] += m < 0.5f * amp; }
        }
        CHECK(!dips[0] && dips[1] >= 3, "DROPOUT: %d dips with it, %d without", dips[1], dips[0]);
        hz = 300;
    }
    {   /* a read a hair behind the writer: w - off wraps to len - 1e-6, a float's len itself. Not past the line's end */
        static int16_t b[101]; Line t; memset(&t, 0, sizeof t);
        b[100] = 32767; t.buf = b; t.len = 100; t.w = 0;
        float y = rd(&t, 1e-6f);
        CHECK(fabsf(y) < 0.01f, "a read at the line's very end wraps (%.3f)", y);
    }

    /* ROUTE ADRIFT: a ring, the input into A alone, A into B into C into D and D back into A */
    {
        static const float T4[4] = {0.1f, 0.15f, 0.2f, 0.25f};
        float on[2];
        for (int m = 0; m < 2; m++) {
            hz = 300; fresh(DC_DIGITAL, 0.1f); D.p.mode = m ? DM_ADRIFT : DM_MULTI;
            for (int i = 0; i < 4; i++) { D.p.l[i].time = T4[i]; D.p.l[i].fb = 0.8f; D.p.l[i].level = i == 3; }
            for (int i = 0; i < 2000; i++) { float z[BLOCK] = {0}, a[BLOCK], b[BLOCK]; delay_block(&D, z, z, a, b, BLOCK); }
            play(0.02f, 1); int n = play(1.6f, 0);
            on[m] = -1; for (int i = 0; i < n; i++) if (fabsf(outb[i]) > 0.01f) { on[m] = 0.02f + i / 44100.0f; break; }
            if (m) {
                float late = 0; for (int i = (int)(1.3f * 44100); i < n; i++) late = fmaxf(late, fabsf(outb[i]));
                CHECK(late > 0.005f, "ADRIFT: D comes round again through A (%.4f)", late);
            }
        }
        CHECK(fabsf(on[0] - 0.25f) < 0.02f, "MULTI: D's first echo at its own time (%.3f s)", on[0]);
        CHECK(fabsf(on[1] - 0.7f) < 0.03f, "ADRIFT: D's first echo after A, B and C (%.3f s)", on[1]);
    }
    {   /* CRUSH: few levels; FOLD: more zero crossings; HALO: an echo smeared over more samples */
        int lv[2], zc[2], wide[2];
        for (int k = 0; k < 2; k++) {
            hz = 300; fresh(DC_DIGITAL, 0.3f); D.p.crush = (float)k; play(1, 1); int n = play(1, 1);
            lv[k] = 0; for (int i = 1; i < n; i++) lv[k] += outb[i] != outb[i - 1];
            fresh(DC_DIGITAL, 0.3f); D.p.fold = (float)k; play(1, 1); n = play(1, 1);
            zc[k] = 0; for (int i = 1; i < n; i++) zc[k] += (outb[i - 1] < 0) != (outb[i] < 0);
            fresh(DC_DIGITAL, 0.3f); D.p.halo = (float)k;
            { float in[BLOCK] = {0}, r[BLOCK]; in[0] = 1; delay_block(&D, in, in, outb, r, BLOCK); }
            n = play(0.6f, 0); wide[k] = 0; for (int i = 0; i < n; i++) wide[k] += fabsf(outb[i]) > 0.002f;
        }
        CHECK(lv[1] < lv[0] / 3, "CRUSH: %d steps, %d plain", lv[1], lv[0]);
        CHECK(zc[1] > zc[0] * 3 / 2, "FOLD: %d crossings, %d plain", zc[1], zc[0]);
        CHECK(wide[1] > 4 * wide[0], "HALO: an echo over %d samples, %d plain", wide[1], wide[0]);
    }

    /* PURGE (Theo 2026-12-22): the echoes fade quickly but naturally: still repeating, 60 dB down in 1.8 s, held lines
     * with them; sound after the press echoes as ever; pressed again, gone at once */
    for (int ch = 0; ch < DC_TYPES; ch++)
        for (int held = 0; held < 2; held++)
            for (int rev = 0; rev < 2; rev++) {
                const char *w = CHARACTER_NAME[ch]; float in = held ? 0.0f : 0.3f, a, b, c, e, j0, j1; int n;
                /* the press itself: a tone playing on into the line (or held in it), no corner sharper than its own */
                hz = 300; ph = 0; fresh(ch, 0.25f); D.p.tape = D.p.flutter = 0.0f; D.p.hp = 5; D.p.l[0].fb = 0.5f; D.p.l[0].rev = rev; play(1, 0.3f);
                D.p.l[0].hold = held; play(0.5f, in);
                j0 = jump(play(0.5f, in)); D.p.l[0].hold = 0; delay_fade(&D); j1 = jump(play(0.6f, in));
                CHECK(j1 < 2.0f * j0 + 0.002f, "PURGE, %s%s%s: no click (%.4f, before %.4f)", w, held ? ", held" : "", rev ? ", backwards" : "", j1, j0);
                /* the fall: no more in */
                fresh(ch, 0.25f); D.p.tape = D.p.flutter = 0.0f; D.p.hp = 5; D.p.l[0].fb = 0.8f; D.p.l[0].rev = rev; play(1, 0.3f);
                D.p.l[0].hold = held; play(0.3f, in); a = peak(play(0.25f, in));
                D.p.l[0].hold = 0; delay_fade(&D); play(0.1f, 0); b = peak(play(0.05f, 0)); play(0.15f, 0); c = peak(play(0.1f, 0)); play(1.6f, 0); e = peak(play(0.25f, 0));
                CHECK(b > (rev ? 0.2f : 0.4f) * a && b < 0.8f * a, "%s%s%s: 0.1 s on, falling, not cut (%.3f, was %.3f)", w, held ? ", held" : "", rev ? ", backwards" : "", b, a);
                CHECK(c > 0.03f * a && c < 0.4f * a, "%s%s%s: 0.3 s on, repeating, quieter (%.3f)", w, held ? ", held" : "", rev ? ", backwards" : "", c);
                CHECK(e < 0.0005f && !D.purge, "%s%s%s: then silent, the pool empty (%.5f, purge %d)", w, held ? ", held" : "", rev ? ", backwards" : "", e, D.purge);
            }
    {   float a, b; int n;
        fresh(DC_RESAMPLE, 0.25f); D.p.tape = D.p.flutter = 0.0f; play(0.1f, 1); play(0.15f, 0); a = peak(play(0.1f, 0));   /* a stab's echo */
        play(1, 0); play(0.2f, 0); delay_fade(&D); play(0.4f, 0); play(0.1f, 1); play(0.15f, 0); n = play(0.1f, 0); b = peak(n);
        CHECK(b > 0.95f * a, "a stab during the fade: its echo as loud as ever (%.3f, %.3f)", b, a);
        play(2, 0); D.p.l[0].fb = 0.95f; play(1, 1); delay_fade(&D); play(0.2f, 0); delay_fade(&D); play(0.15f, 0);
        CHECK(peak(play(0.3f, 0)) < 1e-4f && !D.purge, "PURGE twice: gone at once");
    }

    /* the keys and knobs */
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; frames(4);
    hold_down(); CHECK(ln_held() == 15u, "HOLD catches all at once"); hold_up(); CHECK(ln_held() == 15u, "HOLD stays");
    hold_down(); CHECK(ln_held() == 15u, "nothing lost while the key is down"); hold_up(); CHECK(!ln_held(), "HOLD lets go");
    hold_down(); turn(2, 1); hold_up(); CHECK(ln_held() == 2u, "HOLD + KNOB 2: B alone (%u)", ln_held());
    hold_down(); turn(4, 1); hold_up(); CHECK(ln_held() == 10u, "then KNOB 4: D too (%u)", ln_held());
    hold_down(); turn(2, -1); hold_up(); CHECK(ln_held() == 8u, "KNOB 2 left: B let go (%u)", ln_held());
    hold_down(); hold_up(); CHECK(!ln_held(), "a tap lets go of the rest");
    hold_down(); turn(3, -1); hold_up(); CHECK(ln_held() == 11u, "from nothing, KNOB 3 left: all but C (%u)", ln_held());
    hold_down(); hold_up();
    sw_page = PG_TIME; knob[K_LINE] = 0; frames(1); turn(1, 1); uint8_t div = ln_div[1];   /* (LINE from A: HOLD + a knob moves it) */
    turn(4, 2); CHECK(ln_held() == 2u && !strcmp(val(K_LREV), "HOLD"), "TIME's KNOB 4 holds B (%u, %s)", ln_held(), val(K_LREV));
    CHECK(!strcmp(val(K_LTIME), "0 ST") && !strcmp(sw_knob_name(K_LTIME), "SPEED"), "its TIME is its SPEED (%s)", val(K_LTIME));
    turn(2, 2); CHECK(!strcmp(val(K_LTIME), "+7 ST") && fabsf(E.delay.p.l[1].speed - 1.4983f) < 1e-3f && E.delay.p.l[0].speed == 1.0f, "up a fifth, B alone (%s)", val(K_LTIME));
    turn(1, 1); CHECK(strcmp(sw_knob_name(K_LTIME), "SPEED"), "C isn't held: TIME");
    turn(1, -1); CHECK(!strcmp(val(K_LTIME), "+7 ST"), "B kept its speed (%s)", val(K_LTIME));
    hold_down(); hold_up(); CHECK(ln_div[1] == div && knob[K_LTIME] == div && E.delay.p.l[1].speed == 1.0f, "let go: B's time as it was (%u, %u)", ln_div[1], div);
    knob[K_CHARACTER] = DC_DIGITAL; hold_down(); hold_up(); CHECK(strcmp(sw_knob_name(K_LTIME), "SPEED"), "DIGITAL has no speed"); hold_down(); hold_up();
    knob[K_CHARACTER] = DC_TAPE; frames(2);
    turn(4, 4); CHECK(!strcmp(val(K_LREV), "BURN") && ln_held() == 2u && E.delay.p.l[1].burn && !E.delay.p.l[0].burn, "KNOB 4: B BURNs (%s)", val(K_LREV));
    frames(2); CHECK(REC.burn == 2u, "B's letter on the record: B (%u)", REC.burn);
    turn(4, 1); CHECK(!strcmp(val(K_LREV), "BURN+R") && ln_rev[1], "BURN+R");
    hold_down(); hold_up(); frames(1); CHECK(!ln_held() && !E.delay.p.l[1].burn && !strcmp(val(K_LREV), "REVERSE"), "let go: no BURN left (%s)", val(K_LREV));
    turn(4, -1); CHECK(!strcmp(val(K_LREV), "NORMAL"), "%s", val(K_LREV));
    /* TAPE's page: the delay's wobble, flutter, age and dropouts */
    knob[K_WOBBLE] = 20; knob[K_FLUTTER] = 0; knob[K_AGE] = 10; knob[K_DROPOUT] = 5; frames(2);
    CHECK(E.delay.p.tape == 1.0f && E.delay.p.flutter == 0.0f && E.delay.p.age == 0.5f && E.delay.p.dropout == 0.25f, "TAPE's knobs reach the delay");
    knob[K_WOBBLE] = 12; knob[K_FLUTTER] = 12; knob[K_AGE] = 0; knob[K_DROPOUT] = 0; frames(2);
    knob[K_CRUSH] = 20; knob[K_FOLD] = 10; knob[K_HALO] = 4; knob[K_SATURATE] = 16; frames(2);
    CHECK(E.delay.p.crush == 1.0f && E.delay.p.fold == 0.5f && E.delay.p.halo == 0.2f && E.tape.p.drive == 0.8f, "COLOUR's knobs reach the delay, SATURATE the mix's tape");
    knob[K_CRUSH] = knob[K_FOLD] = knob[K_HALO] = 0; knob[K_SATURATE] = 10; frames(2);
    CHECK(E.tape.p.drive == 0.5f && E.tape.p.wow == 0.4f && E.tape.p.flutter == 0.3f && !E.tape.p.hiss && !E.tape.p.crackle, "power-on: the tape stage as it always was");
    knob[K_SF_CRACKLE] = 10; knob[K_SF_HISS] = 20; knob[K_SF_WARP] = 0; knob[K_SF_JITTER] = 20; frames(2);
    CHECK(E.tape.p.crackle == 0.5f && E.tape.p.hiss == 1.0f && E.tape.p.wow == 0.0f && E.tape.p.flutter == 1.0f, "SURFACE's knobs reach the tape stage");
    knob[K_SF_CRACKLE] = 0; knob[K_SF_HISS] = 0; knob[K_SF_WARP] = 8; knob[K_SF_JITTER] = 6; frames(2);
    knob[K_ROUTE] = RT_ADRIFT; frames(2);
    CHECK(E.delay.p.mode == DM_ADRIFT && !strcmp(val(K_ROUTE), "ADRIFT"), "ROUTE ADRIFT reaches the delay (%s)", val(K_ROUTE));
    knob[K_ROUTE] = RT_PINGPONG; frames(2); CHECK(E.delay.p.mode == DM_DUAL && !strcmp(val(K_ROUTE), "PING"), "PING kept its number");
    knob[K_ROUTE] = 0; frames(2);

    turn(3, 5); CHECK(ln_sync[1] == LS_A && !strcmp(val(K_LSYNC), "LINE A"), "B to LINE A");
    CHECK(ln_ratio[1] == RATIO_1 || ln_ratio[1] == 8u, "the nearest ratio (%s)", val(K_LTIME));
    turn(2, -20); turn(2, 5); CHECK(!strcmp(val(K_LTIME), "A 1:2"), "%s", val(K_LTIME));
    CHECK(fabsf(E.delay.p.l[1].time / E.delay.p.l[0].time - 0.5f) < 1e-4f, "B is half of A");
    turn(1, -1); turn(3, 5); CHECK(ln_sync[0] == LS_TEMPO, "A can't follow itself");
    turn(2, -3); CHECK(fabsf(E.delay.p.l[1].time / E.delay.p.l[0].time - 0.5f) < 1e-4f, "A turned: B follows");
    turn(3, -1); turn(2, 9); CHECK(fabsf(E.delay.p.l[1].time / E.delay.p.l[0].time - 0.5f) < 1e-4f, "A free: B follows");
    CHECK(ln_sync[2] == LS_TEMPO, "C stays with the tempo");
    /* TIME's label: the four lines at once, the one LINE points at marked */
    turn(1, 2); turn(4, 2); turn(2, -1); turn(1, -1); frames(20);
    CHECK(!strcmp(REC.b_title, "TIME") && REC.b_sel == 1, "the label is TIME's, B marked");
    CHECK(!strcmp(REC.b_line[1], "B A 1:2  ") && !strcmp(REC.b_line[2], "C HOLD -5"), "its lines (%s, %s)", REC.b_line[1], REC.b_line[2]);
    for (uint32_t l = 0; l < 4; l++) CHECK(REC.b_line[l][0] == 'A' + l && strlen(REC.b_line[l]) <= 10, "line %u fits (%s)", l, REC.b_line[l]);
    /* the widest: every line LINE A 8:1, halved, reversed and held on DIGITAL */
    knob[K_CHARACTER] = DC_DIGITAL; sw_rev = 1; ln_hold_all(1);
    ln_sync[0] = LS_TEMPO; ln_div[0] = 8;
    for (uint32_t l = 1; l < 4; l++) { ln_sync[l] = LS_A; ln_ratio[l] = 14; }
    ln_shown = 99; turn(1, 0); fm1_in.enc_steps[2] += 1; frames(20);
    for (uint32_t l = 0; l < 4; l++) CHECK(strlen(REC.b_line[l]) <= 10 && (!l || !strcmp(REC.b_line[l], "B HR A 8:1\0C HR A 8:1\0D HR A 8:1" + 11 * (l - 1))), "line %u, the widest (%s)", l, REC.b_line[l]);
    /* HOLD on the beat: while PLAY runs, caught and let go on the next beat; SAVE held: now */
    knob[K_CHARACTER] = DC_TAPE; sw_rev = 0; ln_hold_all(0); hold_key = HK_UP; frames(2);
    knob[K_PATTERN] = PAT_SKANK; sw_groove = 1; sw_restart = 1; frames(3);
    { int n = 0; while ((sw_step & 3u) != 1u && n++ < 100) frames(1); }
    hold_down(); CHECK(!ln_held() && hq_pend && !E.delay.p.l[0].hold, "PLAY running: HOLD waits for the beat (step %u)", sw_step);
    hold_up(); CHECK(hq_pend, "still waiting after the key is up");
    { int n = 0; while (hq_pend && n++ < 100) frames(1); }
    CHECK(ln_held() == 15u && E.delay.p.l[3].hold && (sw_step & 3u) == 0u, "caught on the beat (step %u, %u)", sw_step, ln_held());
    { int n = 0; while ((sw_step & 3u) != 2u && n++ < 100) frames(1); }
    hold_down(); hold_up(); CHECK(ln_held() == 15u && hq_pend, "let go: waits too");
    { int n = 0; while (hq_pend && n++ < 100) frames(1); }
    CHECK(!ln_held() && (sw_step & 3u) == 0u, "let go on the beat (step %u)", sw_step);
    { int n = 0; while ((sw_step & 3u) != 1u && n++ < 100) frames(1); }
    hold_down(); hold_up(); hold_down(); hold_up(); CHECK(!hq_pend && !ln_held(), "caught and let go before the beat: nothing");
    fm1_in.buttons |= 1u << SW_BTN_SAVE; hold_down(); CHECK(ln_held() == 15u && !hq_pend, "SAVE held: HOLD now"); hold_up();
    hold_down(); hold_up(); CHECK(!ln_held() && !hq_pend, "SAVE held: let go now"); fm1_in.buttons &= ~(1u << SW_BTN_SAVE);
    { int n = 0; while ((sw_step & 3u) != 1u && n++ < 100) frames(1); }
    hold_down(); turn(2, 1); hold_up(); CHECK(hq_pend && hq_want == 2u && !ln_held(), "HOLD + KNOB 2 waits too: B (%u)", hq_want);
    sw_groove = 0; frames(1); CHECK(ln_held() == 2u && !hq_pend, "stopped while waiting: now");
    ln_hold_all(0); frames(1);
    knob[K_SF_CRACKLE] = 10; knob[K_SF_HISS] = 20; knob[K_SF_JITTER] = 20; knob[K_SATURATE] = 3; sw_init(); frames(2);
    CHECK(knob[K_SF_CRACKLE] == 10 && knob[K_SF_HISS] == 20 && knob[K_SF_JITTER] == 20 && knob[K_SATURATE] == 10, "INIT leaves SURFACE (the device's), sets SATURATE back");
    /* OP2 kept down: TIME (Theo 2026-12-20), to hold lines and set a held line's SPEED; a tap stays where it is */
    sw_groove = 0; knob[K_CHARACTER] = DC_TAPE; ln_hold_all(0); hold_key = HK_UP; sw_page = PG_DUB; frames(2);
    hold_down(); hold_up(); CHECK(sw_page == PG_DUB && ln_held() == 15u, "a tap: all four held, the page stays");
    hold_down(); hold_up(); CHECK(sw_page == PG_DUB && !ln_held(), "a tap again: let go, the page stays");
    { uint32_t t0 = fm1_ms; hold_down(); while (fm1_ms - t0 < 400u) frames(1); CHECK(sw_page == PG_DUB, "down 0.4 s: not yet (a firm tap stays)"); }
    frames(6); CHECK(sw_page == PG_TIME && ln_held() == 15u, "kept down: TIME, all four held");
    hold_up(); CHECK(sw_page == PG_TIME, "let go: TIME stays");
    ln_hold_all(0); sw_page = PG_CHORD; knob[K_LINE] = 0; frames(2);
    hold_down(); turn(3, 1); CHECK(sw_page == PG_TIME && ln_held() == 4u && knob[K_LINE] == 2u, "HOLD + KNOB 3 right, at once: TIME, C alone held, LINE on C (%u, %u)", ln_held(), knob[K_LINE]);
    turn(2, 1); CHECK(ln_held() == 6u && knob[K_LINE] == 1u, "and KNOB 2: B too, LINE on B, the last touched");
    hold_up(); frames(2);
    {   uint8_t sp = ln_speed[1];
        CHECK(sw_page == PG_TIME && ln_held() == 6u, "let go: TIME, B and C held");
        turn(2, 2); frames(2);
        CHECK(ln_speed[1] != sp && ln_speed[2] == SPEED_1, "then KNOB 2: B's SPEED (%u to %u), C's left", sp, ln_speed[1]);
    }
    ln_hold_all(0); ln_speed[1] = SPEED_1; sw_page = PG_DUB; frames(2);
    { uint32_t bit = 0, k, p = 0; for (k = 0; k < 27u; k++) if (sw_key_black(k) && p++ == MV_THROW) bit = 1u << k;
      fm1_in.notes |= bit; fm1_in.notes_pressed |= bit; frames(1); fm1_in.notes &= ~bit; frames(30);
      CHECK(sw_page == PG_DUB, "another key down long: no TIME"); }
    /* OP2 + a knob while PLAY runs (Theo 2026-12-20: "it takes several turns"): on the beat still, but shown at once */
    ln_hold_all(0); hq_pend = 0; ln_speed[2] = SPEED_1; knob[K_CHARACTER] = DC_TAPE; sw_page = PG_DUB;
    knob[K_PATTERN] = PAT_SKANK; sw_groove = 1; sw_restart = 1; frames(4);
    { int n = 0; while ((sw_step & 3u) != 1u && n++ < 100) frames(1); }
    hold_down(); turn(3, 1);
    CHECK(!ln_held() && hq_pend && ln_wants(2) && ln_waits(2), "OP2 + KNOB 3 off the beat: C waits for the beat");
    CHECK(sw_page == PG_TIME && knob[K_LINE] == 2u && strstr(val(K_LTIME), "ST") != 0, "TIME at once, LINE on C, KNOB 2 its SPEED already (%s)", val(K_LTIME));
    CHECK(!strcmp(REC.k_label[2], "C") && (!strcmp(REC.k_val[2], "WAIT") || !REC.k_val[2][0]) && !strcmp(REC.k_val[0], "LIVE") && !strcmp(REC.k_tabs[1], "HOLD A-D"),
          "OP2 down: the corners are A-D, C waiting (%s, %s)", REC.k_label[2], REC.k_val[2]);
    {   int blank = 0, hold = 0;
        for (int f = 0; f < 20 && hq_pend; f++) { frames(1); if (strstr(REC.b_line[2], "HOLD")) hold = 1; else blank = 1; }
        CHECK(hold, "the lines list shows C HOLD before the beat (%s)", REC.b_line[2]);
        (void)blank;
    }
    hold_up(); ln_hold_all(0); hq_pend = 0; frames(2);
    { int n = 0; while ((sw_step & 3u) != 1u && n++ < 100) frames(1); }
    hold_down(); turn(3, 1); hold_up();
    turn(2, 3);                                         /* KNOB 2 before the beat: C's SPEED */
    {   uint8_t sp = ln_speed[2];
        CHECK(sp != SPEED_1 && !ln_held() && E.delay.p.l[2].speed == 1.0f, "SPEED set while C waits: kept, not heard yet (%u)", sp);
        int n = 0; while (hq_pend && n++ < 100) frames(1);
        frames(2); CHECK(ln_held() == 4u && ln_speed[2] == sp && E.delay.p.l[2].speed != 1.0f, "on the beat: C held at that SPEED (held %u, speed %u/%u, %.3f)", ln_held(), ln_speed[2], sp, E.delay.p.l[2].speed);
    }
    {   uint32_t w = 0; for (int f = 0; f < 3; f++) { frames(1); if (!strcmp(REC.k_val[2], "HELD")) w = 1; }
        hold_down(); frames(2); turn(1, 1); frames(1);
        CHECK(!strcmp(REC.k_val[2], "HELD") && !strcmp(REC.k_label[0], "A"), "C shown HELD once caught");
        hold_up(); (void)w; }
    sw_groove = 0; ln_hold_all(0); hq_pend = 0; frames(2);
    {   /* the app: SPEED turned back to 0 on held LINE A asks for the jump; another SPEED doesn't */
        unsigned s0;
        knob[K_CHARACTER] = DC_RESAMPLE; ln_hold[0] = 1; knob[K_LINE] = 0; frames(2);
        knob[K_LTIME] = 5u; frames(2); s0 = E.delay.p.l[0].snap;
        CHECK(!strcmp(val(K_LTIME), "-5 ST") && E.delay.p.l[0].speed < 1.0f, "A held at -5 (%s)", val(K_LTIME));
        knob[K_LTIME] = 7u; frames(2); CHECK(E.delay.p.l[0].snap == s0, "-5 to +5: a glide as before");
        knob[K_LTIME] = SPEED_1; frames(2); CHECK(E.delay.p.l[0].snap == s0 + 1u && E.delay.p.l[0].speed == 1.0f, "+5 to 0: at once");
        knob[K_LTIME] = 5u; frames(2); knob[K_LTIME] = SPEED_1; frames(2); CHECK(E.delay.p.l[0].snap == s0 + 2u, "-5 to 0: at once");
        ln_hold[0] = 0; frames(2);
    }
    {   /* the app: HOLD/REV's HOLD+P and BURN+P */
        knob[K_CHARACTER] = DC_RESAMPLE; sw_page = PG_TIME; knob[K_LINE] = 0; frames(2);
        knob[K_LREV] = 6; frames(2);
        CHECK(ln_hold[0] && ln_pong[0] && !ln_burn[0] && E.delay.p.l[0].pong && !strcmp(val(K_LREV), "HOLD+P"), "KNOB 4 on HOLD+P: A held, ping-pong (%s)", val(K_LREV));
        knob[K_LREV] = 7; frames(2);
        CHECK(ln_pong[0] && ln_burn[0] && E.delay.p.l[0].burn && !strcmp(val(K_LREV), "BURN+P"), "BURN+P (%s)", val(K_LREV));
        CHECK(strstr(REC.b_line[0], "B+P") != 0 && (REC.pong & 1u), "TIME's list: A B+P; the record: P (%s)", REC.b_line[0]);
        knob[K_LREV] = 0; frames(2);
        CHECK(!ln_hold[0] && !ln_pong[0], "NORMAL: let go, no ping-pong");
        CHECK(K_MAX[K_LINE] == 3u, "LINE: A-D only (no ALL: A leads the linked lines)");
    }
    {   /* A leads (Theo 2026-12-22, a Samarkanda's link): held, A's SPEED on the TIME page moves A and every line on SYNC
         * LINE A together, each keeping its own; a line not on LINE A stays; the SPEED key moves one line's own */
        uint32_t j;
        knob[K_CHARACTER] = DC_RESAMPLE; sw_page = PG_TIME; frames(2);
        for (j = 1; j < 4u; j++) { knob[K_LINE] = (uint8_t)j; frames(2); knob[K_LSYNC] = j < 3u ? LS_A : LS_TEMPO; frames(2); }   /* (B, C on LINE A; D synced) */
        hold_down(); hold_up(); frames(2);                        /* (all four held) */
        knob[K_LINE] = 1; frames(2); knob[K_LTIME] = SPEED_1 + 2u; frames(2);   /* B's own: +7 */
        knob[K_LINE] = 0; frames(2);
        CHECK(ln_held() == 15u && !strcmp(K_NAME[K_LTIME], "TIME") && !strcmp(val(K_LTIME), "0 ST"), "all held; A's TIME knob is its SPEED, 0 (%s)", val(K_LTIME));
        knob[K_LTIME] = SPEED_1 + 3u; frames(2);                  /* A +12 */
        CHECK(fabsf(E.delay.p.l[0].speed - 2.0f) < 1e-4f && fabsf(E.delay.p.l[1].speed - exp2f(19.0f / 12.0f)) < 1e-4f && fabsf(E.delay.p.l[2].speed - 2.0f) < 1e-4f && E.delay.p.l[3].speed == 1.0f,
              "A +12: A +12, B (LINE A, own +7) +19, C (LINE A) +12, D (synced) stays (%.3f %.3f %.3f %.3f)", E.delay.p.l[0].speed, E.delay.p.l[1].speed, E.delay.p.l[2].speed, E.delay.p.l[3].speed);
        CHECK(!strcmp(val(K_LTIME), "+12 ST") && strstr(REC.b_line[1], "+19") != 0, "A shows +12, B's list line +19 (%s, %s)", val(K_LTIME), REC.b_line[1]);
        knob[K_LTIME] = SPEEDS - 1u; frames(2);                   /* A +24 */
        CHECK(fabsf(E.delay.p.l[1].speed - 4.0f) < 1e-4f, "+7 and +24: no more than +24 (%.4f)", E.delay.p.l[1].speed);
        knob[K_LINE] = 2; frames(2); knob[K_LTIME] = SPEED_1 - 1u; frames(2);   /* C's own: -5, on top */
        CHECK(fabsf(E.delay.p.l[2].speed - exp2f(19.0f / 12.0f)) < 1e-4f && fabsf(E.delay.p.l[0].speed - 4.0f) < 1e-4f, "C's own SPEED: C alone (+24 - 5)");
        key_down(MV_SPEED); turn(1, -1); key_up(MV_SPEED); frames(2);   /* the SPEED key, KNOB 1: A's own, a step down (-5) */
        CHECK(fabsf(E.delay.p.l[0].speed - exp2f(19.0f / 12.0f)) < 1e-4f && fabsf(E.delay.p.l[1].speed - 4.0f) < 1e-4f, "SPEED key + KNOB 1: A alone, B not moved (%.3f %.3f)", E.delay.p.l[0].speed, E.delay.p.l[1].speed);
        unsigned sn = E.delay.p.l[2].snap;
        knob[K_LINE] = 0; frames(2); knob[K_LTIME] = SPEED_1; frames(2);   /* the lead back to 0 */
        knob[K_LINE] = 2; frames(2); knob[K_LTIME] = SPEED_1; frames(2);   /* C's own back to 0 */
        CHECK(E.delay.p.l[2].speed == 1.0f && E.delay.p.l[2].snap > sn, "C back to 0: its own pitch at once (a snap)");
        hold_down(); hold_up(); frames(2);
        CHECK(!ln_held() && ln_lead == SPEED_1 && ln_speed[1] == SPEED_1, "HOLD tapped: all let go, A's lead and the lines' own back to 0");
        for (j = 1; j < 4u; j++) { knob[K_LINE] = (uint8_t)j; frames(2); knob[K_LSYNC] = LS_TEMPO; frames(2); }
        knob[K_LINE] = 0; frames(2);
    }
    {   /* kept down to look, nothing turned: nothing lost (Theo 2026-12-22); PURGE and the BRAKE let held lines go */
        sw_groove = 0; ln_hold_all(0); hq_pend = 0; knob[K_CHARACTER] = DC_TAPE; sw_page = PG_DUB; frames(2);
        hold_down(); hold_up(); key_down(MV_SPEED); turn(2, 2); key_up(MV_SPEED);
        CHECK(ln_held() == 15u && ln_st(1) == 7, "all held, B at +7 (%d)", ln_st(1));
        hold_down(); frames(40); hold_up(); CHECK(ln_held() == 15u, "HOLD kept down, let go: the lines stay held (%u)", ln_held());
        hold_down(); hold_up(); CHECK(!ln_held(), "a tap lets all go");
        hold_down(); turn(3, 1); hold_up(); CHECK(ln_held() == 4u, "from nothing, KNOB 3 right at once: C alone (%u)", ln_held());
        hold_down(); hold_up(); hold_down(); frames(40); turn(3, 1); CHECK(ln_held() == 11u, "from nothing, TIME open, KNOB 3 right: C let go (%u)", ln_held());
        turn(3, 1); turn(3, 2); frames(5); turn(3, 1); CHECK(ln_held() == 11u, "more clicks of the same turn: still once (%u)", ln_held());
        frames(25); turn(3, 1); CHECK(ln_held() == 15u, "rested, right again: C held (%u)", ln_held());
        turn(1, -3); CHECK(ln_held() == 14u, "KNOB 1 left: A let go (%u)", ln_held());
        frames(25); turn(1, -1); hold_up(); CHECK(ln_held() == 15u, "left again: A held (%u)", ln_held());
        hold_down(); turn(2, 1); hold_up(); CHECK(ln_held() == 13u, "all held already, KNOB 2 right at once: B let go (%u)", ln_held());
        hold_down(); turn(2, 1); hold_up(); CHECK(ln_held() == 15u, "HOLD pressed anew: a new turn, B held (%u)", ln_held());
        hold_down(); hold_up(); hold_down(); turn(3, 3); turn(3, 2); hold_up(); CHECK(ln_held() == 4u, "from nothing, a quick turn of many clicks: C alone (%u)", ln_held());
        hold_down(); hold_up(); hold_down(); hold_up();
        key_down(MV_SPEED); turn(2, 2); key_up(MV_SPEED);
        key_down(MV_SPEED); frames(40); key_up(MV_SPEED); CHECK(ln_st(1) == 7, "SPEED kept down, let go: the speeds stay (%d)", ln_st(1));
        key_down(MV_SPEED); key_up(MV_SPEED); CHECK(!ln_st(1), "SPEED tapped: back to 0 (%d)", ln_st(1));
        knob[K_CHARACTER] = DC_DIGITAL; frames(2); key_down(MV_SPEED); turn(1, 3); frames(3);
        CHECK(!ln_st(0) && !strcmp(REC.k_val[0], "--") && !strcmp(REC.k_tabs[1], "DIGITAL: NONE"), "DIGITAL: SPEED says there is none (%s, %s)", REC.k_val[0], REC.k_tabs[1]);
        key_up(MV_SPEED); knob[K_CHARACTER] = DC_TAPE; frames(2);
        key_down(MV_PURGE); key_up(MV_PURGE); frames(2); CHECK(!ln_held() && E.delay.purge == 3, "PURGE: held lines let go, the echoes dying away (%u, %d)", ln_held(), E.delay.purge);
        frames(150); CHECK(!E.delay.purge, "the fade over");
        hold_down(); hold_up(); sw_groove = 1; frames(3); sw_brake(); frames(100); CHECK(!ln_held() && !E.delay.p.l[0].hold, "a BRAKE to its end: held lines let go");
        sw_groove = 0; E.m.brake = 1.0f; frames(20);
    }
    {   /* SPEED held + SELECT (Theo 2026-12-22): every held line together, from any page; none held: all four caught first */
        sw_groove = 0; ln_hold_all(0); hq_pend = 0; knob[K_CHARACTER] = DC_TAPE; sw_page = PG_MIXER; frames(3);
        frames(200); key_down(MV_SPEED); frames(16); CHECK(REC.panel_on && !strcmp(REC.k_val[0], "LIVE"), "SPEED down, none held: LIVE (%s)", REC.k_val[0]);
        fm1_in.enc_steps[0] -= 2; frames(3);
        CHECK(ln_held() == 15u && sw_page == PG_MIXER, "SPEED + SELECT: all four caught, the page stays (%u, %u)", ln_held(), sw_page);
        for (int i = 0; i < 4; i++) CHECK(ln_st(i) == -7 && fabsf(E.delay.p.l[i].speed - fm_exp2f(-7.0f / 12.0f)) < 1e-4f, "line %d down a fifth (%d)", i, ln_st(i));
        CHECK(!strcmp(REC.k_val[3], "-7 ST") && !strcmp(REC.k_tabs[1], "SELECT: ALL"), "the corners show it (%s, %s)", REC.k_val[3], REC.k_tabs[1]);
        turn(2, 2); key_up(MV_SPEED); CHECK(ln_st(1) == 0 && ln_st(0) == -7 && ln_held() == 15u, "KNOB 2: B alone, 7 up (%d, %d)", ln_st(1), ln_st(0));
        key_down(MV_SPEED); fm1_in.enc_steps[0] += 3; frames(3); CHECK(ln_st(0) == 5 && ln_st(1) == 12, "SELECT up: the interval kept (%d, %d)", ln_st(0), ln_st(1));
        fm1_in.enc_steps[0] += 40; frames(3); fm1_in.enc_steps[0] -= 1; frames(3); CHECK(ln_st(0) == 19, "at the top, one back is heard at once (%d)", ln_st(0));
        key_up(MV_SPEED); key_down(MV_SPEED); key_up(MV_SPEED); CHECK(!ln_st(0) && !ln_st(1) && ln_held() == 15u, "a tap: all back to 0, still held");
        hold_down(); hold_up(); hold_down(); turn(3, 1); hold_up(); sw_page = PG_MIXER;
        key_down(MV_SPEED); fm1_in.enc_steps[0] += 1; frames(3); key_up(MV_SPEED); CHECK(ln_held() == 4u && ln_st(2) == 5 && E.delay.p.l[0].speed == 1.0f, "C alone held: only C moves (%u)", ln_held());
        hold_down(); hold_up(); CHECK(ln_all == SPEED_1, "let go: back to 0");
        knob[K_CHARACTER] = DC_DIGITAL; frames(2); key_down(MV_SPEED); fm1_in.enc_steps[0] += 1; frames(3); key_up(MV_SPEED); CHECK(!ln_held() && ln_all == SPEED_1 && sw_page == PG_MIXER, "DIGITAL: nothing");
        knob[K_CHARACTER] = DC_TAPE; knob[K_PATTERN] = PAT_SKANK; sw_groove = 1; sw_restart = 1; frames(4);
        { int n = 0; while ((sw_step & 3u) != 1u && n++ < 100) frames(1); }
        key_down(MV_SPEED); fm1_in.enc_steps[0] -= 3; frames(2); key_up(MV_SPEED); CHECK(!ln_held() && hq_pend && ln_st(0) == -12, "PLAY running: waits for the beat, the speed kept (%d)", ln_st(0));
        { int n = 0; while (hq_pend && n++ < 100) frames(1); } frames(2);
        CHECK(ln_held() == 15u && fabsf(E.delay.p.l[3].speed - 0.5f) < 1e-4f, "on the beat: all four, an octave down (%.3f)", E.delay.p.l[3].speed);
        sw_groove = 0; hold_down(); hold_up(); frames(3);
    }
    {   /* the black keys (Theo 2026-12-22): OP4 SPEED beside HOLD and REVERSE; PURGE on OP5 */
        knob[K_CHARACTER] = DC_RESAMPLE; sw_page = PG_TIME; knob[K_LINE] = 0; frames(2);
        CHECK(MV_SPEED == 3u && MV_PURGE == 4u && MV_COUNT == 5u && MACROS == 4u, "the keys: THROW HOLD REVERSE SPEED PURGE, then four macros");
        hold_down(); hold_up(); frames(2);                        /* (all four held) */
        sw_page = PG_MIXER; frames(2);                            /* SPEED held: KNOB 1-4 are A-D's SPEED from any page */
        key_down(MV_SPEED);
        turn(1, 3); turn(2, -2); frames(2);              /* (turn(1, ..): KNOB 1) */
        CHECK(fabsf(E.delay.p.l[0].speed - 2.0f) < 1e-4f && E.delay.p.l[1].speed < 1.0f && sw_page == PG_MIXER, "SPEED held, KNOB 1 +3 clicks, KNOB 2 -2: A +12, B down; still on MIXER (%.3f %.3f)", E.delay.p.l[0].speed, E.delay.p.l[1].speed);
        CHECK(!strcmp(REC.k_label[0], "A") && strstr(REC.k_val[0], "+12") != 0 && !strcmp(REC.k_tabs[0], "SPEED"), "the corners: A-D's SPEED (%s %s)", REC.k_label[0], REC.k_val[0]);
        key_up(MV_SPEED); frames(2);
        CHECK(fabsf(E.delay.p.l[0].speed - 2.0f) < 1e-4f, "let go after turning: the speeds kept");
        unsigned sn = E.delay.p.l[0].snap;
        key_down(MV_SPEED); key_up(MV_SPEED); frames(2);
        CHECK(E.delay.p.l[0].speed == 1.0f && E.delay.p.l[1].speed == 1.0f && E.delay.p.l[0].snap == sn + 1u, "a SPEED tap: every line at its own pitch at once");
        hold_down(); hold_up(); frames(2);
        sw_page = PG_TIME; frames(2);
    }
    printf("hold_test: %d checks, %d failed\n", n_checks, fails);
    return fails != 0;
}
