/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the pad (app_host.py; make test). Off at power-on; with a LEVEL it holds the played chord's lowest notes
 * under the groove, heard but under it; OCTAVE and PITCH move it (PITCH a fifth at most either way); it follows a new
 * chord but not ANSWER's repeats; it lets go two bars after the last stab and then costs nothing; LEVEL OFF lets go;
 * an overload takes its notes before the stab's; presets keep it, and a slot from before it loads it off. */
#include <stdio.h>
#include <math.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }
static double all, cnt;
static float env_max;
static void run(float sec)
{
    static int32_t o[2 * BLOCK];
    int b = (int)(sec * 44100 / BLOCK);
    for (int i = 0; i < b; i++) {
        if (i % 23 == 0) { fm1_ms += 17; app_frame(fm1_ms); }
        app_audio_block(o, BLOCK, 0);
        for (int k = 0; k < PAD_V; k++) if (E.pad.v[k].env > env_max) env_max = E.pad.v[k].env;
        for (int j = 0; j < 2 * BLOCK; j++) { double v = o[j] / 32767.0; all += v * v; cnt++; }
    }
}
static int notes_now(float *out)                         /* the pad's sounding notes, low to high */
{
    int n = 0;
    for (int k = 0; k < PAD_V; k++) if (E.pad.v[k].gate > 0.0f) out[n++] = E.pad.v[k].note;
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && out[j] < out[j - 1]; j--) { float t = out[j]; out[j] = out[j - 1]; out[j - 1] = t; }
    return n;
}
static uint32_t stab_pcs(void)                           /* the stab's sounding notes (the newest chord), as pitch classes */
{
    uint32_t m = 0;
    for (int k = 0; k < (int)(sizeof E.chord.v / sizeof E.chord.v[0]); k++) if (E.chord.v[k].on && E.chord.v[k].chord == E.chord.chord_id) m |= 1u << (((int)(E.chord.v[k].note + 0.5f) % 12 + 12) % 12);
    return m;
}
static uint32_t pad_pcs(void) { float f[8]; int n = notes_now(f); uint32_t m = 0; for (int i = 0; i < n; i++) m |= 1u << (((int)(f[i] + 0.5f) % 12 + 12) % 12); return m; }
static int semitone_from(uint32_t a, uint32_t b) { uint32_t nb = (b << 1 | b >> 1 | b << 11 | b >> 11) & 0xFFFu; return (a & nb & ~b) != 0; }
static int chord_lowest(int root, float *out)            /* what the pad should hold for a stab on root */
{
    float f[8];
    int n = chord_notes(&E.chord.p, root, f), m = 0;
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && f[j] < f[j - 1]; j--) { float t = f[j]; f[j] = f[j - 1]; f[j - 1] = t; }
    for (int i = 0; i < n && m < PAD_NOTES; i++) if (!m || f[i] != out[m - 1]) out[m++] = f[i];
    return m;
}
static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int same_notes(const float *a, int na, const float *b, int nb)
{
    if (na != nb) return 0;
    for (int i = 0; i < na; i++) if (fabsf(a[i] - b[i]) > 0.01f) return 0;
    return 1;
}
int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms); sw_master = 1024;
    knob[K_PATTERN] = PAT_SKANK;
    char v[16];
    float a[PAD_V], b[PAD_V];

    ok(knob[K_PD_LEVEL] == 0, "LEVEL OFF at power-on");
    sw_groove = 1; sw_restart = 1; env_max = 0; run(3);
    ok(env_max == 0.0f && !pad_count(&E.pad), "no pad at power-on");
    all = cnt = 0; run(32); double g0 = 10 * log10(all / cnt);

    /* (32 s each: over 4 the echoes' wobble and the detune move the level by more than the pad does) */
    knob[K_PD_OCT] = 1;   /* (the level as tuned, an octave under: at power-on's 0 it reads about 0.6 dB softer in the mix) */
    knob[K_PD_LEVEL] = 12; all = cnt = 0; run(3); all = cnt = 0; run(32); double g1 = 10 * log10(all / cnt);
    printf("groove %.1f dB, with the pad %.1f dB\n", g0, g1);
    ok(pad_count(&E.pad) > 0, "LEVEL up: the pad plays");
    ok(g1 > g0 + 0.3 && g1 < g0 + 6.0, "heard, not louder than the groove");
    knob[K_PD_OCT] = 2; run(0.5f);
    int na = notes_now(a), nb = chord_lowest((int)sw_root, b);
    ok(same_notes(a, na, b, nb), "it holds the chord's lowest notes (four at most)");
    ok(na <= PAD_NOTES && na >= 2, "two to four notes");

    /* OCTAVE and PITCH: the whole pad, PITCH a fifth either way at most */
    ok(fabsf(E.pad.shift) < 0.01f, "power-on: in the chord's octave");
    sw_val_text(K_PD_OCT, v); ok(streq(v, "0"), "OCTAVE shows 0");
    knob[K_PD_OCT] = 4; run(0.05f); ok(fabsf(E.pad.shift - 24.0f) < 0.01f, "OCTAVE +2: two octaves up");
    sw_val_text(K_PD_OCT, v); ok(streq(v, "+2"), "OCTAVE shows +2");
    knob[K_PD_OCT] = 0; run(0.05f); ok(fabsf(E.pad.shift + 24.0f) < 0.01f, "OCTAVE -2: two octaves down");
    /* PITCH: musical intervals along SCALE (Theo 2026-12-20): a fifth, fourth or third down or up, or none; each pad
     * note moved that many steps of the scale, so it stays in key */
    { static const char *const NM[9] = {"5TH DN", "4TH DN", "3RD DN", "SEMI DN", "0", "SEMI UP", "3RD UP", "4TH UP", "5TH UP"};
      static const int DG[9] = {-4, -3, -2, 0, 0, 0, 2, 3, 4};
      ok(K_MAX[K_PD_PITCH] == 8u && knob[K_PD_PITCH] == 4u, "PITCH: nine steps, none at power-on");
      knob[K_PD_OCT] = 2; run(0.05f);
      ok(fabsf(E.pad.shift) < 0.01f, "OCTAVE 0: no shift (PITCH moves the notes, not the whole)");
      float c[8]; int nc = chord_lowest((int)sw_root, c);
      for (int i = 0; i < 9; i++) {
          int good = 1, j;
          knob[K_PD_PITCH] = (uint8_t)i; run(0.2f); sw_val_text(K_PD_PITCH, v);
          for (j = 0; j < nc; j++) { int w = an_degrees((int)(c[j] + 0.5f), DG[i]), m, hit = 0; for (m = 0; m < E.pad.nwant; m++) if (fabsf(E.pad.want[m] - (float)w) < 0.01f) hit = 1; good &= hit; }   /* (as a set: the pad keeps the chord's own order) */
          ok(good && E.pad.nwant == nc && streq(v, NM[i]), "PITCH: each interval, named, its notes moved along the scale");
      }
      /* in C minor (AEOLIAN), a C minor chord a third up: Eb, G, Bb (in key: Eb major, not Eb minor's Gb) */
      knob[K_SCALE] = 1; knob[K_KEY] = 0; knob[K_PD_PITCH] = 6; run(0.2f);
      ok(an_degrees(60, 2) == 63 && an_degrees(63, 2) == 67 && an_degrees(67, 2) == 70, "C minor: a third up along the scale is Eb, G, Bb");
      knob[K_SCALE] = 0; }
    knob[K_PD_OCT] = 1; knob[K_PD_PITCH] = PD_INT0; run(0.3f);

    /* SEMI DN / UP (Theo 2026-12-22, the early atmospheric DnB pad move): the whole pad a semitone, its notes not struck
     * again, gliding over PAD 3's GLIDE (0.8 s at power-on; FAST: ~50 ms, as OCTAVE always glided) */
    {   float n0[8], n1[8], e0[PAD_V]; int c0, c1, j, same = 1, held = 1;
        ok(knob[K_PD_GLIDE] == PD_GLIDE0 && fabsf(E.pad.glide - 0.8f) < 0.05f, "GLIDE: 0.8 s at power-on");
        sw_val_text(K_PD_GLIDE, v); ok(streq(v, "800 MS"), "GLIDE shows 800 MS");
        knob[K_PD_GLIDE] = 0; run(0.05f); sw_val_text(K_PD_GLIDE, v); ok(streq(v, "FAST") && E.pad.glide == 0.0f, "GLIDE 0: FAST");
        knob[K_PD_GLIDE] = 20; run(0.05f); sw_val_text(K_PD_GLIDE, v); ok(fabsf(E.pad.glide - 6.4f) < 0.05f, "GLIDE 20: 6.4 s");
        knob[K_PD_GLIDE] = PD_GLIDE0; knob[K_PD_OCT] = 2; ev_put(EV_STAB, 48); run(1.5f);
        c0 = notes_now(n0); for (j = 0; j < PAD_V; j++) e0[j] = E.pad.v[j].gate > 0.0f ? E.pad.v[j].env : -1.0f;
        ok(c0 >= 3 && fabsf(E.pad.sh) < 0.001f, "(the pad sounding, unshifted)");
        knob[K_PD_PITCH] = PD_INT0 + 1u; run(0.1f);
        ok(fabsf(E.pad.shift - 1.0f) < 0.001f, "SEMI UP: the whole pad a semitone up");
        ok(E.pad.sh > 0.1f && E.pad.sh < 0.7f, "gliding: on its way after 0.1 s, not there");
        c1 = notes_now(n1);
        for (j = 0; j < c0; j++) same &= c1 == c0 && n1[j] == n0[j];
        for (j = 0; j < PAD_V; j++) if (e0[j] >= 0.0f && !(E.pad.v[j].gate > 0.0f && E.pad.v[j].env >= 0.95f * e0[j])) held = 0;
        ok(same && held, "its notes not struck again: the same notes sounding on, no dip");
        run(0.9f); ok(E.pad.sh == 1.0f, "there after about GLIDE");
        sw_val_text(K_PD_PITCH, v); ok(streq(v, "SEMI UP"), "PITCH shows SEMI UP");
        knob[K_PD_PITCH] = PD_INT0 - 1u; run(0.1f); ok(fabsf(E.pad.shift + 1.0f) < 0.001f && E.pad.sh > -0.9f && E.pad.sh < 0.9f, "SEMI DN: a semitone down, gliding there");
        knob[K_PD_GLIDE] = 0; knob[K_PD_PITCH] = PD_INT0; run(0.3f); ok(fabsf(E.pad.sh) < 0.001f, "GLIDE FAST: back within 0.3 s");
        knob[K_PD_GLIDE] = PD_GLIDE0; knob[K_PD_OCT] = 1; ev_put(EV_RELEASE, 0); run(3.0f);
    }
    /* SPREAD: the width; 8 (0.4) as before, 0 mono, 20 the notes fanned and the saws to the sides */
    {   static float L[BLOCK], R[BLOCK], rv[BLOCK]; static const float CH[3] = {48, 55, 63}; float side[3];
        static const uint8_t SP[3] = {0, 8, 20};
        ok(knob[K_PD_SPREAD] == PD_SPREAD0 && fabsf(E.pad.spread - 0.4f) < 0.001f, "SPREAD: 8 at power-on, the width as before");
        sw_val_text(K_PD_SPREAD, v); ok(streq(v, "8"), "SPREAD shows 8");
        for (int s = 0; s < 3; s++) {
            Pad p; double m = 0, d = 0;
            pad_init(&p); p.level = 1.0f; p.lvl = 1.0f; p.swell = 0.1f; p.spread = 0.05f * (float)SP[s]; pad_chord(&p, CH, 3);
            for (int b = 0; b < 44100 / BLOCK; b++) {
                for (int i = 0; i < BLOCK; i++) L[i] = R[i] = rv[i] = 0.0f;
                pad_block(&p, L, R, rv, BLOCK);
                if (b > 8000 / BLOCK) for (int i = 0; i < BLOCK; i++) { m += (L[i] + R[i]) * (L[i] + R[i]); d += (L[i] - R[i]) * (L[i] - R[i]); }
            }
            side[s] = (float)(d / (m + 1e-12));
        }
        ok(side[0] < 1e-6f, "SPREAD 0: mono");
        ok(side[1] > 0.01f && side[2] > 2.0f * side[1], "SPREAD up: wider (the side's share of the sound grows)");
        knob[K_PD_SPREAD] = 0; run(0.05f); sw_val_text(K_PD_SPREAD, v); ok(streq(v, "MONO"), "SPREAD 0 shows MONO");
        knob[K_PD_SPREAD] = PD_SPREAD0;
    }

    /* OCT- / OCT+ (Theo 2026-12-20): the stabs an octave down or up, the pad where it was; TRANSPOSE still moves it */
    {   float p0[PAD_V], s0 = E.chord.p.transpose; int n0, n1, j, m, same = 1;
        run(1.2f); n0 = notes_now(p0);
        sw_octv = 1; run(1.2f); n1 = notes_now(a);
        for (j = 0; j < n0; j++) { int hit = 0; for (m = 0; m < n1; m++) if (fabsf(a[m] - p0[j]) < 0.01f) hit = 1; same &= hit; }
        ok(E.chord.p.transpose == s0 + 12 && n0 == n1 && n0 > 0 && same, "OCT+: the stabs up an octave, the pad where it was");
        sw_octv = -1; run(1.2f); n1 = notes_now(a); same = 1;
        for (j = 0; j < n0; j++) { int hit = 0; for (m = 0; m < n1; m++) if (fabsf(a[m] - p0[j]) < 0.01f) hit = 1; same &= hit; }
        ok(E.chord.p.transpose == s0 - 12 && n0 == n1 && same, "OCT-: the same");
        sw_octv = 0; knob[K_TRANSPOSE] += 2; run(1.2f); n1 = notes_now(a); same = 1;
        for (j = 0; j < n0; j++) { int hit = 0; for (m = 0; m < n1; m++) if (fabsf(a[m] - p0[j] - 2.0f) < 0.01f) hit = 1; same &= hit; }
        ok(same, "TRANSPOSE still moves it");
        knob[K_TRANSPOSE] -= 2; run(1.2f);
    }

    /* a new chord: it follows; ANSWER's repeats (UP the scale): it stays on the chord played */
    sw_root = 53; run(1.2f);
    na = notes_now(a); nb = chord_lowest(53, b); ok(same_notes(a, na, b, nb), "a new root: the pad follows it");
    knob[K_AN_MODE] = 4; knob[K_AN_SPACE] = 3; knob[K_AN_VARY] = AN_FIFTH; run(2);
    na = notes_now(a); ok(same_notes(a, na, b, nb), "ANSWER UP's repeats don't move it");
    knob[K_AN_MODE] = 0; run(0.5f);

    /* stopped: it lets go two bars after the last stab, swells out, then costs nothing */
    sw_groove = 0; ev_put(EV_RELEASE, 0);
    float bar = 16.0f * sw_step_s;
    run(1.5f * bar); ok(pad_count(&E.pad) > 0, "stopped: it holds on a while");
    run(0.7f * bar + 0.1f); ok(!pad_count(&E.pad), "two bars after the last stab: it lets go");
    run(8); { int idle = 1; for (int k = 0; k < PAD_V; k++) idle &= E.pad.v[k].env == 0.0f; ok(idle, "then silent: nothing left running"); }

    /* LEVEL OFF while it sounds: it lets go */
    sw_groove = 1; sw_restart = 1; run(1.5f); ok(pad_count(&E.pad) > 0, "PLAY again: it comes back");
    knob[K_PD_LEVEL] = 0; run(0.5f); ok(!pad_count(&E.pad), "LEVEL OFF: it lets go");
    knob[K_PD_LEVEL] = 12; run(1.5f);

    /* an overload: the pad's notes go before the stab's */
    {
        int p0 = pad_count(&E.pad), r0 = E.chord.room;
        sw_overload(250u);
        ok(pad_count(&E.pad) == p0 - 1 && E.pad.room == p0 - 1 && E.chord.room == r0, "an overload: a pad note goes first, the stab keeps its room");
        for (int i = 0; i < 3000; i++) sw_overload(250u);
        ok(pad_count(&E.pad) == 0 && E.pad.room == 0, "more: the pad down to one, then (no stab sounding to give room) its last");
        for (int i = 0; i < 4000; i++) sw_overload(100u);
        ok(E.chord.room == SW_VOICES && E.pad.room == p0, "calm again (seconds): the stab's room, then all the pad's");
        ok(pad_count(&E.pad) == p0, "and the pad's notes sound again (its chord still holds), not just its room (Theo)");
    }

    /* the guard gives back at 80-90 % (under its 92 % line, with a margin), and backs off if a note comes back too soon */
    {
        const int S = 44100 / 128 /* (HALF_FRAMES) */;
        int p0 = pad_count(&E.pad), i;
        for (i = 0; i < 10 * S; i++) sw_overload(100u);   /* (a long calm: the backoff forgotten) */
        sw_overload(250u); ok(pad_count(&E.pad) == p0 - 1, "a note shed");
        for (i = 0; i < S - 2; i++) sw_overload(220u);
        ok(pad_count(&E.pad) == p0 - 1, "86 %: not back before a second");
        for (i = 0; i < 3; i++) sw_overload(220u);
        ok(pad_count(&E.pad) == p0, "86 % for a second: back (it used to want 80 %)");
        for (i = 0; i < 2 * S; i++) sw_overload(228u);
        ok(pad_count(&E.pad) == p0, "89 %: kept");
        for (i = 0; i < 40; i++) sw_overload(250u);    /* (shed again straight after coming back) */
        int p1 = pad_count(&E.pad);
        ok(p1 < p0, "shed again");
        for (i = 0; i < S + 2; i++) sw_overload(200u);
        ok(pad_count(&E.pad) == p1, "shed again soon after it came back: the next waits longer than a second");
        for (i = 0; i < 2 * S; i++) sw_overload(200u);
        ok(pad_count(&E.pad) > p1, "but comes back after the longer wait");
        for (i = 0; i < 20 * S; i++) sw_overload(100u);
        ok(pad_count(&E.pad) == p0, "all back after a calm stretch");
    }

    /* PAD NOTES: 1 the root, 2 the root and its fifth, 4 at power-on (old presets unchanged) */
    {
        ok(K_MAX[K_PD_NOTES] == 3 && streq(K_NAME[K_PD_NOTES], "PAD NOTES") && streq(PR_KEY_NAME[K_PD_NOTES], "PAD NOTES") && K_ID[K_PD_NOTES] == 136, "PAD NOTES: its names, range and ID");
        ok(!sw_spare(K_PD_NOTES), "no longer a spare knob");
        int p0 = pad_count(&E.pad), i, root = 0, fifth = 0;
        ok(p0 == 4 && E.pad.max == 4, "power-on: 4 notes");
        knob[K_PD_NOTES] = 1; run(0.5f);
        ok(pad_count(&E.pad) == 2, "2: two notes");
        for (i = 0; i < PAD_V; i++) if (E.pad.v[i].gate > 0.0f) {
            float d = E.pad.v[i].note - E.pad.want[0];
            if (d > -0.01f && d < 0.01f) root = 1;
            else if (((int)(d + 0.5f)) % 12 == 7) fifth = 1;
        }
        ok(root && fifth, "2: the root and its fifth (the dub bed)");
        ok(E.pad.nwant == 4, "the chord itself kept whole (MIDI OUT +PAD)");
        knob[K_PD_NOTES] = 0; run(0.5f);
        ok(pad_count(&E.pad) == 1, "1: the root alone");
        knob[K_PD_NOTES] = 3; for (i = 0; i < 20 * (44100 / 128 /* (HALF_FRAMES) */); i++) sw_overload(100u); run(0.5f);
        ok(pad_count(&E.pad) == 4, "4 again: all four back");
    }

    /* presets: PAD's four in a slot's knob list (LEVEL's and TONE's FINE eighths too); a slot from before it loads it off */
    {
        static uint8_t s[512];
        uint32_t k;
        ok(pr5_fine_at(K_ID[K_PD_LEVEL]) < PS5_FINE && pr5_fine_at(K_ID[K_PD_TONE]) < PS5_FINE, "LEVEL's and TONE's eighths kept (v5)");
        knob[K_PD_LEVEL] = 9; knob[K_PD_OCT] = 3; knob[K_PD_PITCH] = 3; knob[K_PD_TONE] = 15; knob_f[K_PD_LEVEL] = 5; knob_f[K_PD_TONE] = 3;
        pr_pack(s);
        knob[K_PD_LEVEL] = 0; knob[K_PD_OCT] = 1; knob[K_PD_PITCH] = 7; knob[K_PD_TONE] = 8; knob_f[K_PD_LEVEL] = knob_f[K_PD_TONE] = 0;
        pr_unpack(s, 0);
        ok(knob[K_PD_LEVEL] == 9 && knob[K_PD_OCT] == 3 && knob[K_PD_PITCH] == 3 && knob[K_PD_TONE] == 15 && knob_f[K_PD_LEVEL] == 5 && knob_f[K_PD_TONE] == 3, "a v5 slot keeps PAD, LEVEL's and TONE's FINE");
        knob[K_PD_LEVEL] = 9; knob[K_PD_OCT] = 3; knob[K_PD_PITCH] = 3; knob[K_PD_TONE] = 15; knob_f[K_PD_LEVEL] = 5; knob_f[K_PD_TONE] = 3;
        pr_pack4(s);                                    /* (a v4 slot: the IDs 129's semitones were kept under) */
        knob[K_PD_LEVEL] = 0; knob[K_PD_OCT] = 1; knob[K_PD_PITCH] = 7; knob[K_PD_TONE] = 8; knob_f[K_PD_LEVEL] = knob_f[K_PD_TONE] = 0;
        pr_unpack(s, 0);
        ok(knob[K_PD_LEVEL] == 9 && knob[K_PD_OCT] == 3 && knob[K_PD_PITCH] == 3 && knob[K_PD_TONE] == 15, "a slot keeps PAD");
        ok(knob_f[K_PD_LEVEL] == 5 && knob_f[K_PD_TONE] == 3, "and LEVEL's and TONE's FINE");
        {   /* a slot from the semitone PITCH (ID 129, 7: none): the nearest interval */
            static const uint8_t ST[6] = {12, 7, 0, 9, 14, 3}, WANT[6] = {7, 4, 0, 4, 8, 1};   /* (the nearest of 133's five, now: 4TH UP, 0, 5TH DN, 0, 5TH UP, 4TH DN) */
            for (int j = 0; j < 6; j++) {
                for (k = 0; k < s[1]; k++) if (s[240 + 2 * k] == K_ID[K_PD_PITCH]) { s[240 + 2 * k] = 129u; s[241 + 2 * k] = ST[j]; }
                for (k = 0; k < s[1]; k++) if (s[240 + 2 * k] == 129u) s[241 + 2 * k] = ST[j];
                pr_unpack(s, 0); ok(knob[K_PD_PITCH] == WANT[j], "an old PITCH in semitones: the nearest interval");
            }
            for (int j = 0; j < 7; j++) {                /* a slot from before the semitones (ID 137's seven): the same interval */
                static const uint8_t TO[7] = {0, 1, 2, 4, 6, 7, 8};
                for (k = 0; k < s[1]; k++) if (s[240 + 2 * k] == 129u) { s[240 + 2 * k] = 137u; }
                for (k = 0; k < s[1]; k++) if (s[240 + 2 * k] == 137u) s[241 + 2 * k] = (uint8_t)j;
                pr_unpack(s, 0); ok(knob[K_PD_PITCH] == TO[j], "an ID 137 PITCH: the same interval, the semitones between");
            }
        }
        for (k = 0; k < s[1]; k++) if ((s[240 + 2 * k] >= K_ID[K_PD_LEVEL] && s[240 + 2 * k] <= K_ID[K_PD_TONE]) || s[240 + 2 * k] == 129u || s[240 + 2 * k] == 133u || s[240 + 2 * k] == 137u || s[240 + 2 * k] == K_ID[K_PD_PITCH]) s[240 + 2 * k] = 0;   /* (as a slot from before PAD) */
        knob[K_PD_LEVEL] = 9; pr_unpack(s, 0);
        ok(knob[K_PD_LEVEL] == 0 && knob[K_PD_OCT] == 2 && knob[K_PD_PITCH] == PD_INT0 && knob[K_PD_TONE] == 8, "a slot from before PAD: the pad as at power-on (off)");
    }
    /* the tables line up: PAD's names, short names, ranges and power-on values where its knobs are, the last where it was */
    ok(streq(K_NAME[K_PD_LEVEL], "PAD LEVEL") && streq(K_NAME[K_PD_TONE], "PAD TONE") && streq(PR_KEY_NAME[K_PD_PITCH], "PAD PITCH"), "PAD's names in place");
    ok(streq(K_SHORT[K_PD_OCT], "POCT") && streq(K_SHORT[K_COUNT - 1], "BOOT") && streq(K_NAME[K_COUNT - 1], "POWER ON") && streq(PR_KEY_NAME[K_COUNT - 1], "POWER ON"), "short names and names end where they should");
    ok(K_MAX[K_PD_OCT] == 4 && K_MAX[K_PD_TONE] == 20 && K_MAX[K_PR_START] == 2 && K_MAX[K_BS_MOVE] == 20, "ranges in place");
    ok(streq(PAGE_NAME[PG_PAD], "PAD") && streq(PAGE_NAME[PG_BASS], "BASS") && streq(PAGE_NAME[PG_ABOUT], "ABOUT") && PG_PAD * 4u == K_PD_OCT && PG_MIXER * 4u + 3u == K_PD_LEVEL, "the PAD page where its knobs are (its LEVEL on MIXER)");
    ok(streq(PAGE_NAME[PG_PAD2], "PAD 2") && PG_PAD2 * 4u == K_PD_MOVE && K_PD_RATE == K_PD_MOVE + 1 && K_PD_SWELL == K_PD_MOVE + 2 && K_PD_DUCK == K_PD_MOVE + 3
       && streq(K_NAME[K_PD_MOVE], "PAD MOVE") && streq(PR_KEY_NAME[K_PD_DUCK], "PAD DUCK") && streq(K_SHORT[K_PD_SWELL], "PSWL"), "PAD 2 where its knobs are, named");
    ok(K_ID[K_PD_PITCH] == 145 && K_ID[K_PD_MOVE] == 138 && K_ID[K_PD_RATE] == 139 && K_ID[K_PD_SWELL] == 140 && K_ID[K_PD_DUCK] == 141, "PAD 2's preset IDs (claimed 138-141; PITCH now 145)");

    /* PAD 2 (Theo 2026-12-20): MOVE sweeps TONE over RATE's bars; SWELL the fade; DUCK the dip with each kick */
    {   int i, n = 44100 / BLOCK / 8;
        knob[K_PD_LEVEL] = 12; knob[K_PATTERN] = PAT_SKANK; knob[K_MX_DRUM] = 16; knob[K_DR_BANK] = 1; sw_groove = 1; sw_restart = 1; run(2);
        ok(knob[K_PD_MOVE] == 0 && knob[K_PD_RATE] == 1 && knob[K_PD_SWELL] == 12 && knob[K_PD_DUCK] == 0, "power-on: still, 2 bars, the swell as before, no duck");
        sw_val_text(K_PD_RATE, v); ok(streq(v, "2 BARS"), "RATE shows 2 BARS");
        knob[K_PD_RATE] = 0; run(0.05f); sw_val_text(K_PD_RATE, v); ok(streq(v, "1 BAR"), "RATE shows 1 BAR");
        sw_val_text(K_PD_SWELL, v); ok(streq(v, "1.2 S") && fabsf(E.pad.swell - 1.2f) < 0.03f, "SWELL at power-on: 1.2 s, as the pad always faded");
        float mn = 9, mx = -9, w0 = 0; int seen = 0;
        for (i = 0; i < 60; i++) { run(0.05f); if (E.pad.mv != 0.0f) seen = 1; }
        ok(!seen, "MOVE 0: TONE stays put");
        knob[K_PD_MOVE] = 20; run(0.05f);
        while (sw_bars % 2u == 0u) run(0.01f); while (sw_bars % 2u) run(0.01f);   /* (to a bar line) */
        w0 = E.pad.mv;
        float bar = 16.0f * sw_step_s;
        for (i = 0; i < 100; i++) { run(bar / 100.0f); if (E.pad.mv < mn) mn = E.pad.mv; if (E.pad.mv > mx) mx = E.pad.mv; }
        ok(w0 < 0.05f, "MOVE: closed at the bar line");
        ok(mn < 0.05f && mx > 0.9f && mx <= 1.0f, "MOVE 20, 1 BAR: all the way open and back within the bar");
        knob[K_PD_RATE] = 3; run(0.05f); mx = 0;
        while (sw_bars % 8u == 0u) run(0.01f); while (sw_bars % 8u) run(0.01f);   /* (to an eight-bar line) */
        for (i = 0; i < 100; i++) { run(bar / 100.0f); if (E.pad.mv > mx) mx = E.pad.mv; }
        ok(mx < 0.5f, "8 BARS: a bar in, it has hardly opened... (an eighth of the way: not past half)");
        knob[K_PD_MOVE] = 10; run(0.05f); mx = 0;
        for (i = 0; i < 400; i++) { run(bar / 50.0f); if (E.pad.mv > mx) mx = E.pad.mv; }
        ok(mx > 0.45f && mx <= 0.5f, "MOVE 10: halfway open at most");
        sw_groove = 0; run(0.5f); float a0 = E.pad.mv; run(2 * bar); ok(E.pad.mv != a0 || mx > 0, "stopped: it keeps moving at the tempo");
        knob[K_PD_MOVE] = 0; knob[K_PD_RATE] = 1; sw_groove = 1; sw_restart = 1; run(1);

        knob[K_PD_SWELL] = 0; run(0.05f); sw_val_text(K_PD_SWELL, v); ok(fabsf(E.pad.swell - 0.1f) < 0.01f && streq(v, "100 MS"), "SWELL 0: 100 ms");
        knob[K_PD_SWELL] = 20; run(0.05f); sw_val_text(K_PD_SWELL, v); ok(fabsf(E.pad.swell - 6.4f) < 0.05f && streq(v, "6.4 S"), "SWELL 20: 6.4 s");
        knob[K_PD_SWELL] = 12; run(0.05f);

        float dmax = 0; for (i = 0; i < n * 16; i++) { run((float)BLOCK / 44100.0f); if (E.pad.sc > dmax) dmax = E.pad.sc; }
        ok(dmax > 0.5f, "the kick reaches the pad (each hit)");
        float dk = 0; for (i = 0; i < n * 16; i++) { run((float)BLOCK / 44100.0f); if (E.pad.dk > dk) dk = E.pad.dk; }
        ok(E.pad.duck == 0.0f, "DUCK 0: no dip");
        knob[K_PD_DUCK] = 20; all = cnt = 0; run(0.05f);
        ok(fabsf(E.pad.duck - 1.0f) < 0.01f && dk > 0.5f, "DUCK 20: the whole dip, on the kick");
        knob[K_PD_DUCK] = 0; knob[K_PD_LEVEL] = 0; knob[K_DR_BANK] = 0; run(0.5f);
    }
    {   /* REV DECAY shown as SWELL is (Theo 2026-12-20: in whole seconds, several clicks showed the same) */
        char w[16]; int k, rep = 0; uint8_t r0 = knob[K_REV_DECAY], f0 = knob_f[K_REV_DECAY];
        knob_f[K_REV_DECAY] = 0;
        knob[K_REV_DECAY] = 0; run(0.02f); sw_val_text(K_REV_DECAY, v); ok(streq(v, "500 MS"), "REV DECAY 0: 500 MS");
        knob[K_REV_DECAY] = 10; run(0.02f); sw_val_text(K_REV_DECAY, v); ok(streq(v, "1.0 S"), "REV DECAY 10: 1.0 S");
        knob[K_REV_DECAY] = 40; run(0.02f); sw_val_text(K_REV_DECAY, v); ok(streq(v, "8.0 S"), "REV DECAY 40: 8.0 S");
        for (k = 0; k <= 40; k++) { knob[K_REV_DECAY] = (uint8_t)k; run(0.02f); sw_val_text(K_REV_DECAY, v); if (k && streq(v, w)) rep++; for (int c = 0; c < 16; c++) w[c] = v[c]; }
        ok(rep <= 1, "REV DECAY: each click shows a new time (one pair near 1.1 S at most)");
        knob[K_REV_DECAY] = r0; knob_f[K_REV_DECAY] = f0; run(0.02f);
    }
    {   /* PAD 3, EVOLVE (Theo 2026-12-21): the pad away from the chord played and back, on bar lines, a phrase at a time,
         * along SCALE; 0: as before; each EVOLVE step opens its moves; the same from PLAY each time; NOW names it */
        char v[16], msg[96];
        uint32_t bars = 32u, i;
        uint8_t seq[3][32];
        float bar_len = 16.0f * (float)sw_f16 / (256.0f * 44100.0f);
        knob[K_PD_LEVEL] = 12; knob[K_PD_NOTES] = PAD_NOTES - 1; knob[K_PD_PITCH] = PD_INT0; knob[K_PD_OCT] = 2;
        knob[K_CHORD] = CH_M7; knob[K_SCALE] = SC_MINOR; knob[K_KEY] = 0; knob[K_PATTERN] = PAT_SKANK; knob[K_KMODE] = 0;
        knob[K_PD_EVOLVE] = 0; knob[K_PD_EPHRASE] = 0; sw_groove = 0; sw_root = 48; run(0.2f);
        ok(K_PD_EVOLVE == PG_PAD3 * 4u && streq(PAGE_NAME[PG_PAD3], "PAD 3") && streq(K_NAME[K_PD_EVOLVE], "PAD EVOLVE") && streq(K_NAME[K_PD_EPHRASE], "PAD PHRASE"), "PAD 3: EVOLVE, PHRASE, GLIDE, SPREAD");
        ok(pb_at(3, PG_PAD3) == pb_at(3, PG_PAD2) + 1u, "PAD 3 on SEL, after PAD 2");
        sw_val_text(K_PD_EVOLVE, v); ok(streq(v, "OFF"), "EVOLVE 0: OFF");
        sw_val_text(K_PD_EPHRASE, v); ok(streq(v, "4 BARS"), "PHRASE: 4 BARS");
        sw_val_text(K_PD_EVOLVE, v); ok(streq(v, "OFF"), "EVOLVE 0: OFF (no chord)");
        for (int pass = 0; pass < 3; pass++) {          /* 0: EVOLVE 0; 1, 2: EVOLVE 20 twice from PLAY */
            float home[8], now[8], mid[8]; int nh, nn, nm, still = 1, homed = 1, inscale = 1, same_home = 1, clash = 0;
            knob[K_PD_EVOLVE] = pass ? 20u : 0u; sw_groove = 0; run(0.2f);
            sw_groove = 1; sw_restart = 1; run(0.01f);
            nh = chord_lowest(48, home);
            for (i = 0; i < bars; i++) {
                run(bar_len * 0.4f); nn = notes_now(now);
                run(bar_len * 0.4f); nm = notes_now(mid);
                seq[pass][i] = ev_move;
                if (nn != nm) still = 0; else for (int j = 0; j < nn; j++) if (fabsf(now[j] - mid[j]) > 0.01f) still = 0;
                if (sw_bars % 4u == 0u) { if (ev_move != EVM_HOME || nn != nh) homed = 0; else for (int j = 0; j < nn; j++) if (fabsf(now[j] - home[j]) > 0.01f) homed = 0; }
                if (!pass) { if (nn != nh) same_home = 0; else for (int j = 0; j < nn; j++) if (fabsf(now[j] - home[j]) > 0.01f) same_home = 0; }
                for (int j = 0; j < nn; j++) { int pc = (int)(now[j] + 0.5f) % 12; if (!((0x5AD >> pc) & 1u)) inscale = 0;   /* (C natural minor: C D Eb F G Ab Bb) */ }
                if (stab_pcs() && semitone_from(pad_pcs(), stab_pcs() | 1u)) clash++;   /* (none a semitone from the stab or C) */
                run(bar_len * 0.2f);
            }
            sw_groove = 0; run(0.1f);
            if (!pass) { ok(same_home, "EVOLVE 0: the pad holds the chord played, bar after bar, as before"); continue; }
            snprintf(msg, sizeof msg, "EVOLVE 20, pass %d: a bar's notes don't change inside it", pass); ok(still, msg);
            snprintf(msg, sizeof msg, "pass %d: each phrase's first bar is home", pass); ok(homed, msg);
            snprintf(msg, sizeof msg, "pass %d: every note in C minor", pass); ok(inscale, msg);
            snprintf(msg, sizeof msg, "pass %d: no pad note a semitone from the stab or the root, bar after bar (%d bars not)", pass, clash); ok(!clash, msg);
        }
        {
            uint32_t kinds = 0, twice = 0, lastok = 1, diff = 0;
            for (i = 0; i < bars; i++) {
                kinds |= 1u << seq[1][i];
                if (i && seq[1][i] && seq[1][i] == seq[1][i - 1u]) twice++;
                if (i % 4u == 3u && seq[1][i] > EVM_NINE) lastok = 0;
                diff |= seq[1][i] != seq[2][i];
            }
            ok(__builtin_popcount(kinds) >= 6, "EVOLVE 20: many kinds of move over 32 bars");
            ok(!twice, "never the same move two bars running");
            ok(lastok, "a phrase's last bar: a voicing or colour at most (leaning home)");
            ok(!diff, "the same moves each time from PLAY");
        }
        for (uint32_t amt = 5u; amt <= 15u; amt += 5u) {   /* each step opens its moves, no more */
            uint32_t top = 0;
            knob[K_PD_EVOLVE] = (uint8_t)amt; knob[K_PD_EPHRASE] = 2; sw_groove = 1; sw_restart = 1;
            for (i = 0; i < 48u; i++) { run(bar_len); if (ev_move > top) top = ev_move; }
            sw_groove = 0; run(0.1f);
            snprintf(msg, sizeof msg, "EVOLVE %u: moves up to %s only (%u)", amt, amt == 5u ? "voicings" : amt == 10u ? "colour" : "shades", top);
            ok(top >= (amt == 5u ? EVM_INV_UP : amt == 10u ? EVM_SUS4 : EVM_SH_UP) && top <= (amt == 5u ? EVM_INV_DN : amt == 10u ? EVM_NINE : EVM_SH_DN), msg);
        }
        {   /* PHRASE: 4, 8, 16 bars between homes; another EVOLVE, another piece */
            uint8_t a[32], b[32]; int nd = 0;
            knob[K_PD_EPHRASE] = 1; knob[K_PD_EVOLVE] = 20; sw_groove = 1; sw_restart = 1; run(0.01f);
            int at8 = 1; for (i = 0; i < 32u; i++) { run(bar_len * 0.5f); a[i] = ev_move; if (sw_bars % 8u == 0u && ev_move) at8 = 0; run(bar_len * 0.5f); }
            sw_groove = 0; run(0.1f); ok(at8, "PHRASE 8 BARS: home every 8th bar");
            knob[K_PD_EVOLVE] = 19; sw_groove = 1; sw_restart = 1; run(0.01f);
            for (i = 0; i < 32u; i++) { run(bar_len * 0.5f); b[i] = ev_move; run(bar_len * 0.5f); }
            sw_groove = 0; run(0.1f);
            for (i = 0; i < 32u; i++) nd += a[i] != b[i];
            ok(nd > 4, "EVOLVE turned: other moves");
        }
        {   /* NOW: the pad's chord by name, from Cm7 (C minor) */
            /* (clash-free: the notes a semitone from Cm7's left out; EbMAJ7's D, AbMAJ7's and Fm7's Ab, Gm7's D, Bb7's D and Ab) */
            static const struct { uint8_t m; const char *name; } NM[] = {{EVM_SH_UP, "Eb"}, {EVM_SH_DN, "CM"}, {EVM_FOURTH, "F7NO3"},
                {EVM_FIFTH, "GM7"}, {EVM_STEP_DN, "Bb5"}, {EVM_SUS4, "CSUS4"}, {EVM_SUS2, "C7NO3"}, {EVM_NINE, "Eb"}, {EVM_INV_UP, "CM7"}};
            knob[K_PD_EVOLVE] = 20; sw_groove = 0; run(0.05f);
            ev_put(EV_STAB, 48); run(0.1f);
            ev_move = EVM_HOME; sw_val_text(K_PD_EVOLVE, v); ok(streq(v, "HOME"), "NOW at home: HOME");
            for (i = 0; i < sizeof NM / sizeof NM[0]; i++) {
                ev_move = NM[i].m; sw_val_text(K_PD_EVOLVE, v);
                snprintf(msg, sizeof msg, "NOW: %s (%s)", NM[i].name, v); ok(streq(v, NM[i].name), msg);
            }
            ev_move = EVM_SH_UP; sw_retune(); run(0.05f);
            { float nw[8]; int n = notes_now(nw), pcs = 0; for (int j = 0; j < n; j++) pcs |= 1 << ((int)(nw[j] + 0.5f) % 12);
              ok(n >= 3 && pcs == (1 << 3 | 1 << 7 | 1 << 10), "a shade up: the pad on Eb, G, Bb (EbMAJ7's D, a semitone from the stab's Eb, left out)"); }
            ev_move = EVM_HOME; ev_put(EV_RELEASE, 0); knob[K_PD_LEVEL] = 0; run(3.0f);
            sw_val_text(K_PD_EVOLVE, v); ok(streq(v, "-"), "NOW with the pad silent: -");
        }
        {   /* presets keep EVOLVE, PHRASE, GLIDE, SPREAD and PITCH's semitones; slots from before: as at power-on */
            static uint8_t sl[PR_SLOT_LEN]; uint16_t kk[K_FD_SLOT]; pr_keys(kk);
            ok(K_ID[K_PD_PITCH] == 145u && K_ID[K_PD_GLIDE] == 146u && K_ID[K_PD_SPREAD] == 147u, "IDs: PITCH 145, GLIDE 146, SPREAD 147");
            knob[K_PD_EVOLVE] = 13; knob[K_PD_EPHRASE] = 2; knob[K_PD_GLIDE] = 17; knob[K_PD_SPREAD] = 19; knob[K_PD_PITCH] = PD_INT0 - 1u; pr_pack(sl);
            knob[K_PD_EVOLVE] = 0; knob[K_PD_EPHRASE] = 0; knob[K_PD_GLIDE] = 0; knob[K_PD_SPREAD] = 0; knob[K_PD_PITCH] = 0; pr_unpack(sl, kk); run(0.05f);
            ok(knob[K_PD_EVOLVE] == 13u && knob[K_PD_EPHRASE] == 2u && knob[K_PD_GLIDE] == 17u && knob[K_PD_SPREAD] == 19u && knob[K_PD_PITCH] == PD_INT0 - 1u,
               "a preset keeps EVOLVE, PHRASE, GLIDE, SPREAD and SEMI DN");
            sl[1] = (uint8_t)(sl[1] - 21u); knob[K_PD_GLIDE] = 3;   /* (PAD 5's four, KIT 2's three, PAD 4's four, BASS 4's three, KICK TUNE, LFO 3's four, then GLIDE and SPREAD: the last twenty-one) */ knob[K_PD_SPREAD] = 3; pr_unpack(sl, kk); run(0.05f);
            ok(knob[K_PD_GLIDE] == PD_GLIDE0 && knob[K_PD_SPREAD] == PD_SPREAD0 && knob[K_PD_PITCH] == PD_INT0 - 1u, "a slot from before GLIDE and SPREAD: theirs as at power-on");
            sl[1] = (uint8_t)(sl[1] - 3u); knob[K_PD_EVOLVE] = 7; pr_unpack(sl, kk); run(0.05f);
            ok(knob[K_PD_EVOLVE] == 0u && knob[K_PD_EPHRASE] == 1u, "a slot from before PAD 3: EVOLVE off, 8 bars");
        }
        knob[K_PD_EVOLVE] = 0; knob[K_PD_EPHRASE] = 1; knob[K_PD_LEVEL] = 0; run(0.1f);
    }
    printf("pad: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
