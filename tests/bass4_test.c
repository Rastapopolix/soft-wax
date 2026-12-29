/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: BASS 4 (app_host.py; make test; issue #272). SUB is the bass as it was, to the sample; PLUCK and ACID are heard,
 * in tune, about as loud, and don't click or run away; GEN's EUCLID spaces its notes evenly, DRIFT moves a scale step at a
 * time and walks home; WANDER's line is the one from before; a preset keeps all four. */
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
#define N 44096
static float L[N], R[N];
/* a line of eight notes on one sound: its level, its peak; into L */
static void play(int sound, float bite, float decay, float tone, float lvl, float *rms, float *pk)
{
    static const int NT[8] = {33, 33, 45, 28, 40, 33, 52, 45};
    static Bass b;
    int i, k = 0; double e = 0;
    bass_init(&b); b.sound = sound; b.level = lvl; b.tone = tone; b.bite = bite; b.decay = decay;
    memset(L, 0, sizeof L); memset(R, 0, sizeof R); *pk = 0;
    for (i = 0; i < N; i += BLOCK) { if (i % 5504 == 0) { bass_note(&b, NT[k & 7], k & 7 ? 0.8f : 1.0f, 3600); k++; } bass_block(&b, L + i, R + i, BLOCK); }
    for (i = 0; i < N; i++) { e += L[i] * L[i]; if (fabsf(L[i]) > *pk) *pk = fabsf(L[i]); if (!(L[i] == L[i])) *pk = 1e9f; }
    *rms = sqrtf(e / N);
}
static uint32_t line(void) { uint32_t i, h = 2166136261u; bs_made = bs_want(); bs_make(); for (i = 0; i < bs_steps(); i++) h = (h ^ (bs_hit[i] | bs_len[i] << 1 | (bs_hit[i] ? bs_deg[i] : 0) << 8)) * 16777619u; return h; }
int main(void)
{
    static const uint32_t IO[][2]={{0x10000u,0x60000u},{0x1C00000u,0x80000u},{0x1EE0000u,0x10000u}};
    uint32_t i, j; float r0, p0, r, p;
    for (i=0;i<3;i++)mmap((void*)(uintptr_t)IO[i][0],IO[i][1],3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; frames(2);
    ok(knob[K_BS_SOUND] == BS_SUB && knob[K_BS_GEN] == BG_WANDER && PG_BASS4 * 4u == K_BS_SOUND && pb_at(4, PG_BASS4) == 4u, "power-on: SUB and WANDER; BASS 4 on ARP");
    play(BS_SUB, 0.5f, 0.2f, 0.4f, 1, &r0, &p0);
    for (int s = BS_PLUCK; s < BS_SOUNDS; s++) for (int q = 0; q < 27; q++) {
        play(s, 0.5f * (q % 3), (float[]){0.04f, 0.2f, 1.28f}[q / 3 % 3], 0.5f * (q / 9), 1, &r, &p);
        if (!(r > 0.4f * r0 && r < 1.35f * r0 && p < 1.25f * p0)) { printf("  sound %d, setting %d: %.2f, peak %.2f (SUB %.2f, %.2f)\n", s, q, r, p, r0, p0); ok(0, "about as loud as SUB, never past it"); } else checks++;
    }
    {   /* in tune: the note's own pitch the strongest (a held A1, 55 Hz) */
        static Bass b; double best = 0, at = 0, f;
        for (int s = 0; s < BS_SOUNDS; s++) {
            bass_init(&b); b.sound = s; b.level = 1; b.tone = 0.4f; memset(L, 0, sizeof L); bass_note(&b, 33, 1, 0); for (i = 0; i < N; i += BLOCK) bass_block(&b, L + i, R + i, BLOCK);
            for (best = 0, f = 40; f < 300; f += 1) { double c = 0, d = 0; for (i = 0; i < N; i++) { c += L[i] * cos(2 * M_PI * f * i / 44100); d += L[i] * sin(2 * M_PI * f * i / 44100); } if (c * c + d * d > best) { best = c * c + d * d; at = f; } }
            ok(fabs(at - 55) < 1.5, "in tune");
            bass_off(&b); memset(L, 0, sizeof L); for (i = 0; i < N; i += BLOCK) bass_block(&b, L + i, R + i, BLOCK);
            for (j = 0, i = N / 2; i < N; i++) j += L[i] != 0; ok(!j && b.env == 0.0f, "let go: silent, and idle");
        }
    }
    {   /* EUCLID: every bar alike, one on the one, the gaps within a place of each other */
        int bad = 0, n, was = 0;
        knob[K_BS_GEN] = BG_EUCLID; knob[K_BS_PHRASE] = 2; 
        for (int g = 0; g < 3; g++) for (int d = 0; d <= 20; d++) {
            int lo = 99, hi = 0, last = 0; knob[K_BS_GRID] = g; knob[K_BS_DENS] = d; frames(1); line();
            for (n = i = 0; i < 16; i++) n += bs_hit[i];
            for (i = 1; i <= 16; i++) if (bs_hit[i]) { int gap = ((int)i - last) >> g; if (gap < lo) lo = gap; if (gap > hi) hi = gap; last = i; }
            for (i = 0; i < 64; i++) bad += bs_hit[i] != bs_hit[i & 15];
            bad += !bs_hit[0] || bs_deg[0] || hi - lo > 1 || (d && n < was) || (d == 20 && n != 16 >> g) || (!d && n != 1); was = n;
        }
        ok(!bad, "EUCLID: evenly spaced, from one a bar to every place");
    }
    {   /* DRIFT: a step at a time, home at the start, within a step of home at the end; WANDER how far */
        int bad = 0, top = 0;
        knob[K_BS_GEN] = BG_DRIFT; knob[K_BS_GRID] = 0;
        for (int ro = 0; ro < 40; ro++) for (int w = 0; w <= 20; w += 5) for (int ph = 0; ph < 3; ph++) {
            int at = -1, far = (w * 7 + 19) / 20, d = 0; bs_roll = ro; knob[K_BS_MOVE] = w; knob[K_BS_PHRASE] = ph; knob[K_BS_DENS] = 4 + ro % 17; frames(1); line();
            for (i = 0; i < bs_steps(); i++) if (bs_hit[i]) { d = bs_deg[i]; bad += at < 0 ? d != 0 : d - at > 1 || at - d > 1; bad += d > far; if (d > top) top = d; at = d; }
            bad += at > 1;
        }
        ok(!bad && top == 7, "DRIFT: a scale step at a time, up to the octave, and home");
    }
    {   /* WANDER: the lines Soft Wax made before BASS 4 */
        static const uint32_t WAS[4] = {0xDA087E2Fu, 0xC0B6A9BDu, 0xA358698Fu, 0x8E869A30u};
        knob[K_BS_GEN] = BG_WANDER; knob[K_BS_DENS] = 12; knob[K_BS_GRID] = 0; knob[K_BS_PHRASE] = 2;
        for (i = 0; i < 4; i++) { bs_roll = (uint8_t)(i * 37); knob[K_BS_MOVE] = (uint8_t)(6 * i); frames(1); uint32_t h = line(); if (h != WAS[i]) printf("  0x%08Xu,\n", h); ok(h == WAS[i], "WANDER: the line it always made"); }
    }
    {   /* words, presets */
        static uint8_t sl[PR_SLOT_LEN]; uint16_t kk[K_FD_SLOT]; char v[16]; pr_keys(kk);
        knob[K_BS_SOUND] = BS_SUB; frames(1); sw_val_text(K_BS_BITE, v); ok(streq(v, "NOT SUB"), "BITE on SUB says so");
        knob[K_BS_SOUND] = BS_ACID; knob[K_BS_BITE] = 17; knob_f[K_BS_BITE] = 3; knob[K_BS_DECAY] = 4; knob[K_BS_GEN] = BG_DRIFT; frames(2);
        ok(E.bass.sound == BS_ACID && E.bass.bite > 0.85f && E.bass.decay > 0.07f && E.bass.decay < 0.09f, "the knobs reach the sound");
        sw_val_text(K_BS_DECAY, v); ok(streq(v, "80 MS"), "DECAY in ms");
        pr_pack(sl); sw_init(); frames(1); ok(!knob[K_BS_SOUND] && !knob[K_BS_GEN], "INIT: SUB, WANDER"); pr_unpack(sl, kk);
        ok(knob[K_BS_SOUND] == BS_ACID && knob[K_BS_BITE] == 17 && knob_f[K_BS_BITE] == 3 && knob[K_BS_DECAY] == 4 && knob[K_BS_GEN] == BG_DRIFT, "a preset keeps all four");
        sl[PS5_GEN] = 200; pr_unpack(sl, kk); ok(knob[K_BS_GEN] == BG_WANDER, "a wrong byte: WANDER");
        knob[K_BS_MODE] = BM_STEPS; frames(1); sw_val_text(K_BS_GEN, v); ok(streq(v, "GEN ONLY"), "GEN on STEPS says so");
    }
    printf("bass4_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
