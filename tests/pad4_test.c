/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: PAD 4 (app_host.py; make test; issue #272). STRINGS and GLASS are in tune, about as loud as SAW, and end; PLAY
 * opens and shuts the held chord on its RATE, ARP a note at a time in its order, the same each bar; its MIDI notes open and
 * shut with it, the pad itself silent too; the chord held, and EVOLVE, go on underneath; a preset keeps all four. */
#include <stdio.h>
#include <math.h>
#include <sys/mman.h>
uint32_t sim_room=0x40000u;
int sim_erase(uint32_t o){return 0;} int sim_prog(uint32_t o,const uint8_t*p,uint32_t n){return 0;}
int sim_read(uint32_t o,uint8_t*p,uint32_t n){for(uint32_t i=0;i<n;i++)p[i]=0xFF;return 0;}
void sim_blit(uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint16_t*p){}
static int fails, checks;
static void ok(int c, const char *what){checks++; if(!c){fails++; printf("FAIL %s\n", what);}}
static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void frames(int n) { while (n--) app_frame(fm1_ms += 17); }
#define N (3 * 44096)
static float L[N], R[N], V[N];
static const float CH[4] = {48, 55, 58, 63};
static float rend(Pad *p, int from, int to, float *pk)  /* its level over a stretch */
{
    double e = 0; int i; *pk = 0;
    for (i = from; i < to; i++) L[i] = R[i] = V[i] = 0;
    for (i = from; i < to; i += BLOCK) pad_block(p, L + i, R + i, V + i, BLOCK);
    for (i = from; i < to; i++) { e += L[i] * L[i] + R[i] * R[i]; if (fabsf(L[i]) > *pk) *pk = fabsf(L[i]); if (!(L[i] == L[i])) *pk = 1e9f; }
    return sqrtf(e / (2 * (to - from)));
}
/* the app run a while, each opening of the pad noted: when (16ths), how many notes, the lowest open */
static int on_at[256], on_n[256], on_nt[256], ons, midi;
static void run(int blocks)
{
    static int32_t o[2 * BLOCK]; int was = 0; float at = 0;
    ons = 0; midi = 0;
    for (int i = 0; i < blocks; i++) {
        if (i % 23 == 0) app_frame(fm1_ms += 17);
        app_audio_block(o, BLOCK, 0);
        int n = 0, lo = 0;
        for (int k = 0; k < PAD_V; k++) if (E.pad.v[k].gate > 0 && pad_open(&E.pad, E.pad.v[k].note)) { n++; if (!lo || E.pad.v[k].note < lo) lo = (int)E.pad.v[k].note; }
        if (n && (!was || (E.pad.play > PP_PULSE && E.pad.at != at)) && ons < 256) { on_at[ons] = (int)(sw_bars * 16u + sw_step); on_n[ons] = n; on_nt[ons++] = lo; }
        was = n; at = E.pad.at;
        if (mo_pn_n > midi) midi = mo_pn_n;
    }
}
int main(void)
{
    static const uint32_t IO[][2]={{0x10000u,0x60000u},{0x1C00000u,0x80000u},{0x1EE0000u,0x10000u}};
    uint32_t i; float r0 = 0, r, pk, p0 = 0; char v[24];
    for (i=0;i<3;i++)mmap((void*)(uintptr_t)IO[i][0],IO[i][1],3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; frames(2);
    ok(knob[K_PD_SOUND] == PS_SAW && knob[K_PD_PLAY] == PP_HOLD && PG_PAD4 * 4u == K_PD_SOUND, "power-on: SAW, HOLD: the pad as it was");
    sw_val_text(K_PD_PRATE, v); ok(streq(v, "NOT HOLD"), "RATE says it does nothing on HOLD");
    for (int s = 0; s < PS_SOUNDS; s++) for (int t = 0; t < 3; t++) {
        static Pad p; static float s0[3], q0[3];
        pad_init(&p); p.level = 1; p.sound = s; p.tone = 0.5f * t; p.swell = 0.05f; pad_chord(&p, CH, 4);
        r = rend(&p, 0, 44096, &pk); if (!s) { s0[t] = r; q0[t] = pk; }
        printf("  sound %d, TONE %d: level %.3f, peak %.3f\n", s, 10 * t, r, pk);
        ok(r > 0.5f * s0[t] && r < 1.6f * s0[t] && pk < 1.5f * q0[t], "about as loud as SAW");
        pad_off(&p); (void)rend(&p, 0, N, &pk); r = rend(&p, 0, 4096, &pk); ok(pk == 0, "let go: it ends, and is idle");
        {   /* in tune */
            float one = 57; double best = 0, at = 0;
            pad_init(&p); p.level = 1; p.sound = s; p.tone = 0.5f * t; p.swell = 0.02f; p.max = 1; pad_chord(&p, &one, 1); (void)rend(&p, 0, 44096, &pk);
            for (double f = 100; f < 900; f += 1) { double c = 0, d = 0; for (i = 8192; i < 44096; i++) { c += L[i] * cos(2 * M_PI * f * i / 44100); d += L[i] * sin(2 * M_PI * f * i / 44100); } if (c * c + d * d > best) { best = c * c + d * d; at = f; } }
            if (fabs(at - 220) > 2.5) printf("  %.0f Hz\n", at);
            ok(fabs(at - 220) <= 2.5, "in tune");
        }
    }
    {   /* no click: an opening's steepest jump against the held chord's */
        for (int s = 0; s < PS_SOUNDS; s++) {
            static Pad p; float j0 = 0, j1 = 0;
            for (int m = 0; m < 2; m++) {
                pad_init(&p); p.level = 1; p.sound = s; p.swell = 0.02f; p.play = m ? PP_PULSE : PP_HOLD; pad_chord(&p, CH, 4); (void)rend(&p, 0, 8192, &pk);
                for (i = 0; i < 40; i++) { if (i % 4 == 0) pad_step(&p, i, 2000); (void)rend(&p, 8192 + (int)i * 1024, 8192 + (int)i * 1024 + 1024, &pk); }
                for (i = 8193; i < 8192 + 40960; i++) { float d = fabsf(L[i] - L[i - 1]); if (m) { if (d > j1) j1 = d; } else if (d > j0) j0 = d; }
            }
            ok(j1 < 1.6f * j0, "opening and shutting doesn't click");
        }
    }
    knob[K_PD_LEVEL] = 14; knob[K_PD_SWELL] = 0; knob[K_SWING] = 0; frames(2);
    knob[K_PD_PLAY] = PP_PULSE; frames(2); knob[K_PATTERN] = PAT_SKANK; sw_groove = 1; sw_restart = 1; run(4000);
    for (int q = 0; q < (int)PP_RATES; q++) {
        int bad = 0; knob[K_PD_PRATE] = (uint8_t)q; run(1500); run(8 * 16 * 180);
        for (int k = 1; k < ons; k++) { bad += on_at[k] % 16 % PP_16[q] != 0 || on_n[k] < 2; }
        ok(ons > 2 && !bad, "PULSE: the whole chord, on RATE's 16ths"); if (bad || ons <= 2) printf("  rate %d: %d openings, %d off\n", q, ons, bad);
    }
    knob[K_PD_PRATE] = 0;
    for (int m = PP_UP; m <= PP_RND; m++) {
        int bad = 0, turns = 0; knob[K_PD_PLAY] = (uint8_t)m; run(1500); run(4 * 16 * 180);
        for (int k = 1; k < ons; k++) { bad += on_n[k] != 1 || on_nt[k] == on_nt[k - 1]; turns += m == PP_UP ? on_nt[k] < on_nt[k - 1] : m == PP_DOWN ? on_nt[k] > on_nt[k - 1] : 0; }
        ok(ons > 30 && !bad, "ARP: one note at a time, never the same twice running");
        if (m != PP_RND) ok(turns > 0 && turns < ons / 2, "  in its order");
        if (bad || ons <= 30) printf("  mode %d: %d openings, %d bad, %d turns\n", m, ons, bad, turns);
    }
    knob[K_PD_PLAY] = PP_PULSE; knob[K_SWING] = K_MAX[K_SWING]; knob[K_PD_GATE] = 20; run(1500); run(4 * 16 * 180);
    ok(ons > 50, "SWING up, GATE full: still an opening each 16th"); if (ons <= 50) printf("  %d\n", ons);
    knob[K_SWING] = 0; knob[K_PD_GATE] = 10;
    {   /* out by MIDI, the pad itself silent */
        int z = 0, sh = 0; static int32_t o[2 * BLOCK];
        knob[K_MP_PAD] = MP_MIDI; knob[K_PD_LEVEL] = 0; run(6000); ok(midi >= 2, "PAD OUT MIDI: its notes out");
        for (i = 0; i < 3000; i++) { if (i % 23 == 0) app_frame(fm1_ms += 17); app_audio_block(o, BLOCK, 0); if (mo_pn_n) z++; else sh++; }
        ok(z > 500 && sh > 500, "  opening and shutting with it"); if (!(z > 500 && sh > 500)) printf("  open %d, shut %d\n", z, sh);
        knob[K_MP_PAD] = MP_SW; knob[K_PD_LEVEL] = 14;
    }
    {
        static uint8_t sl[PR_SLOT_LEN]; uint16_t kk[K_FD_SLOT]; pr_keys(kk);
        knob[K_PD_SOUND] = PS_GLASS; knob[K_PD_PLAY] = PP_DOWN; knob[K_PD_PRATE] = 2; knob[K_PD_GATE] = 17; pr_pack(sl);
        ok(sl[0] == 0x5Fu && sl[1] == sizeof PR5_ORDER && sl[ps6_at(140u)] == PS_GLASS, "past the old list's end, in the bytes left; the same tag");
        sw_init(); ok(knob[K_PD_SOUND] == PS_SAW, "INIT: SAW"); pr_unpack(sl, kk);
        ok(knob[K_PD_SOUND] == PS_GLASS && knob[K_PD_PLAY] == PP_DOWN && knob[K_PD_PRATE] == 2 && knob[K_PD_GATE] == 17, "a preset keeps PAD 4");
        sl[1] = 140u; pr_unpack(sl, kk); ok(knob[K_PD_SOUND] == PS_SAW && knob[K_PD_PLAY] == PP_HOLD && knob[K_PD_PRATE] == 1 && knob[K_PD_GATE] == 10, "a slot from before PAD 4: the pad it had");
    }
    (void)r0; (void)p0;
    printf("pad4_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
