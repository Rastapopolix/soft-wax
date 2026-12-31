/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the drums (app_host.py; make test). Off at power-on; with a BANK they play on PLAY's groove, every voice
 * of TECHNO's middle at a high DENSITY; KIT's shape moves a
 * voice's pitch and decay; the drum pages carry the bar's hits for the spokes, the other pages none. */
#include <stdio.h>
#include <math.h>
#include <sys/mman.h>
uint32_t sim_room=0x40000u;
int sim_erase(uint32_t o){return 0;} int sim_prog(uint32_t o,const uint8_t*p,uint32_t n){return 0;}
int sim_read(uint32_t o,uint8_t*p,uint32_t n){for(uint32_t i=0;i<n;i++)p[i]=0xFF;return 0;}
void sim_blit(uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint16_t*p){}
static int fails, checks;
static void ok_(int c, const char *what){checks++; if(!c){fails++; printf("FAIL %s\n", what);}}
#define ok(c, ...) do { char ok_m[160]; snprintf(ok_m, sizeof ok_m, __VA_ARGS__); ok_((c), ok_m); } while (0)
static uint32_t heard;                                   /* the voices that sounded (bits) */
static void run(float sec){static int32_t o[2*BLOCK];int b=sec*44100/BLOCK;for(int i=0;i<b;i++){if(i%23==0){fm1_ms+=17;app_frame(fm1_ms);}app_audio_block(o,BLOCK,0);
 for(int k=0;k<4;k++)if(E.drums.v[k].on)heard|=1u<<k;}}
static const DrSet *ds_of(uint32_t bank) { static DrSet s; dr_now(&s); s.bank = (uint8_t)bank; return &s; }   /* (the kit's settings now, on BANK) */
int main(void){static const uint32_t IO[][2]={{0x10000u,0x60000u},{0x1C00000u,0x80000u},{0x1EE0000u,0x10000u}};
 for(int i=0;i<3;i++)mmap((void*)(uintptr_t)IO[i][0],IO[i][1],3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms); sw_master = 1024; knob[K_PATTERN] = PAT_SKANK;   /* SKANK: the groove's stabs (power-on: HAND) */
 ok(knob[K_DR_BANK] == 0, "BANK OFF at power-on");
 { static const uint8_t WANT[5] = {3, 1, 2, 2, 2}; sw_page = PG_DRUMS; app_frame(fm1_ms += 17);   /* KNOB 1: OFF, TECHNO, DUB, REGGAE */
   for (int s = 0; s < 5; s++) { fm1_in.enc_steps[2] += 1; for (int f = 0; f < 3; f++) app_frame(fm1_ms += 17); ok(knob[K_DR_BANK] == WANT[s], "BANK steps TECHNO first"); }
   for (int s = 0; s < 5; s++) { fm1_in.enc_steps[2] -= 1; for (int f = 0; f < 3; f++) app_frame(fm1_ms += 17); }
   ok(knob[K_DR_BANK] == 0, "and back to OFF"); }
 sw_groove = 1; sw_restart = 1; run(4);
 ok(!heard, "no drums at power-on");
 knob[K_DR_BANK] = 3; knob[K_DR_DENS] = 20; heard = 0; run(4);
 ok((heard & 7u) == 7u, "TECHNO at full DENSITY: kick, snare and hats");
 knob[K_DR_DENS] = 0; heard = 0; run(2);
 ok(!(heard & ~1u), "DENSITY 0: at most the strongest hits");
 knob[K_DR_DENS] = 14; knob[K_HATS] = 0; run(0.2f); float t0 = E.drums.p[DR_HATS].tune, d0 = E.drums.p[DR_HATS].decay;
 knob[K_HATS] = 20; run(0.2f); float t1 = E.drums.p[DR_HATS].tune, d1 = E.drums.p[DR_HATS].decay; knob[K_HATS] = 10;
 ok(t0 > 0.0f && t1 < 0.0f && d1 > 3.0f * d0, "KIT: HATS from tight (higher, shorter) to deep (lower, longer)");
 {  /* KICK: THUMP (low-passed) .. HARD (driven); DUB the first kick (Theo: dub techno's harder kicks, the old one kept) */
    float hi[KK_TYPES], pk[KK_TYPES], cr[KK_TYPES];
    ok(knob[K_KICK] == KK_DUB, "KICK: DUB at power-on");
    for (int t = 0; t < KK_TYPES; t++) {
        knob[K_KICK] = (uint8_t)t; app_frame(fm1_ms += 17); ok(E.drums.kk == t, "KICK: the knob picks the sound");
        static Drums S; drums_init(&S); S.kk = t; S.p[DR_KICK].decay = 0.42f; drums_hit(&S, DR_KICK, 1.0f);
        double e = 0, h = 0, prev = 0, hp2 = 0, e3 = 0; float m = 0; int n = 0;
        while (S.v[DR_KICK].on && n < 2 * 44100) { float l[BLOCK] = {0}, r[BLOCK] = {0}; drums_block(&S, l, r, 0, 0, BLOCK);
            for (int i = 0; i < BLOCK; i++) { double x = l[i] + r[i]; prev += 0.0211 * (x - prev); double y = x - prev; hp2 += 0.0211 * (y - hp2); if (n + i < 13230) e3 += x * x; { e += x * x; h += (y - hp2) * (y - hp2); } m = fmaxf(m, fabsf((float)x)); } n += BLOCK; }   /* (its share above ~150 Hz, 12 dB/oct) */
        hi[t] = (float)(h / (e + 1e-12)); pk[t] = m; cr[t] = m / (float)sqrt(e3 / 13230.0 + 1e-12);
        printf("KICK %-7s brightness %.3f peak %.2f crest %.2f, %.2f s\n", KK_NAME[t], hi[t], pk[t], cr[t], n / 44100.0f);
    }
    ok(hi[KK_THUMP] < 0.6f * hi[KK_DUB] && hi[KK_SOFT] < 0.9f * hi[KK_DUB], "KICK: THUMP and SOFT darker than DUB");
    ok(cr[KK_DRIVEN] < 0.85f * cr[KK_DUB] && cr[KK_HARD] < cr[KK_DRIVEN], "KICK: DRIVEN and HARD denser (driven: a lower crest), HARD most");
    for (int t = 0; t < KK_TYPES; t++) ok(pk[t] > 0.25f * pk[KK_DUB] && pk[t] < 2.0f * pk[KK_DUB], "KICK: every sound about as loud");
    knob[K_KICK] = KK_DUB;
 }
 {  /* KIT 2: KICK TUNE, the kick on KEY's root (Theo 2026-12-24); OFF: each KICK as made */
    static const uint8_t MIDI[12] = {36, 37, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35};   /* C2 C#2, then D1 .. B1 */
    char v[16];
    ok(knob[K_KK_TUNE] == KT_KEY, "KICK TUNE: KEY at power-on");
    for (int key = 0; key < 12; key++) {
        knob[K_KEY] = (uint8_t)key; app_frame(fm1_ms += 17); app_frame(fm1_ms += 17);
        float want = 440.0f * powf(2.0f, ((float)MIDI[key] - 69.0f) / 12.0f);
        ok(fabsf(E.drums.kick_hz / want - 1.0f) < 0.002f, "KICK TUNE KEY, key %d: %.2f Hz, wanted %.2f", key, E.drums.kick_hz, want);
        for (int t = 0; t < KK_TYPES; t++) { static Drums S; drums_init(&S); S.kk = t; S.kick_hz = E.drums.kick_hz; drums_hit(&S, DR_KICK, 1.0f);
            ok(fabsf(S.v[DR_KICK].dp * SR / want - 1.0f) < 0.002f, "every KICK on it (%s)", KK_NAME[t]); }
    }
    knob[K_KEY] = 9; knob[K_KK_TUNE] = KT_KEY + 12; app_frame(fm1_ms += 17); app_frame(fm1_ms += 17);
    ok(fabsf(E.drums.kick_hz - 110.0f) < 0.3f, "KEY+12 in A: 110 Hz"); sw_val_text(K_KK_TUNE, v); ok(!strcmp(v, "KEY+12"), "shown KEY+12 (%s)", v);
    knob[K_KK_TUNE] = KT_KEY - 3; app_frame(fm1_ms += 17); app_frame(fm1_ms += 17); sw_val_text(K_KK_TUNE, v); ok(!strcmp(v, "KEY-3"), "shown KEY-3 (%s)", v);
    knob[K_KK_TUNE] = KT_KEY; app_frame(fm1_ms += 17); sw_val_text(K_KK_TUNE, v); ok(!strcmp(v, "KEY"), "shown KEY (%s)", v);
    knob[K_KK_TUNE] = 0; app_frame(fm1_ms += 17); app_frame(fm1_ms += 17); sw_val_text(K_KK_TUNE, v); ok(E.drums.kick_hz == 0.0f && !strcmp(v, "OFF"), "OFF: no pitch of its own");
    { static Drums S; drums_init(&S); S.kk = KK_DUB; drums_hit(&S, DR_KICK, 1.0f); ok(fabsf(S.v[DR_KICK].dp * SR - 48.0f) < 0.01f, "OFF: DUB at its 48 Hz"); }
    knob[K_KK_TUNE] = KT_KEY; snd_load(0); ok(!knob[K_KK_TUNE], "a built-in sound: OFF, the kick as it was made");
    sw_init(); knob[K_PATTERN] = PAT_SKANK; knob[K_DR_BANK] = 3; knob[K_DR_DENS] = 14; app_frame(fm1_ms += 17); app_frame(fm1_ms += 17);
 }
 {  /* KIT 2's other three (Theo 2026-12-31): SNARE TUNE and PERC TUNE in semitones, HATS DECAY their length and not their tone; at 0 all as made */
    char v[16];
    ok(knob[K_SN_TUNE] == 12 && knob[K_HAT_DEC] == 10 && knob[K_PC_TUNE] == 12, "KIT 2: 0 at power-on"); sw_val_text(K_SN_TUNE, v); ok(!strcmp(v, "0"), "shown 0 (%s)", v);
    app_frame(fm1_ms += 17); app_frame(fm1_ms += 17);
    ok(E.drums.p[DR_SNARE].tune == 0.0f && E.drums.p[DR_PERC].tune == 0.0f && E.drums.p[DR_SNARE].decay == 0.18f && E.drums.p[DR_PERC].decay == 0.12f && E.drums.p[DR_HATS].decay == 0.053f && E.drums.p[DR_KICK].decay == 0.42f, "  each drum as it was made, exactly");
    for (int t = 0; t < SN_TYPES; t++) { static Drums S; float dp[3]; for (int j = 0; j < 3; j++) { knob[K_SN_TUNE] = (uint8_t)(12 * j); app_frame(fm1_ms += 17); app_frame(fm1_ms += 17); drums_init(&S); S.sn = t; S.p[DR_SNARE] = E.drums.p[DR_SNARE]; drums_hit(&S, DR_SNARE, 1.0f); dp[j] = S.v[DR_SNARE].dp; } ok(fabsf(dp[0] / dp[1] - 0.5f) < 0.001f && fabsf(dp[2] / dp[1] - 2.0f) < 0.002f, "SNARE TUNE: an octave each way (%s)", SN_NAME[t]); }
    knob[K_SN_TUNE] = 12;
    for (int t = 0; t < PC_TYPES; t++) { static Drums S; float dp[3]; for (int j = 0; j < 3; j++) { knob[K_PC_TUNE] = (uint8_t)(12 * j); app_frame(fm1_ms += 17); app_frame(fm1_ms += 17); drums_init(&S); S.pc = t; S.p[DR_PERC] = E.drums.p[DR_PERC]; drums_hit(&S, DR_PERC, 1.0f); dp[j] = t == PC_SHAKER ? S.v[DR_PERC].kl : S.v[DR_PERC].dp; }
        ok(t == PC_SHAKER ? dp[0] < dp[1] && dp[1] < dp[2] && dp[2] < 1.0f : fabsf(dp[0] / dp[1] - 0.5f) < 0.001f && fabsf(dp[2] / dp[1] - 2.0f) < 0.002f, "PERC TUNE: an octave each way (%s)", PC_NAME[t]); }
    knob[K_PC_TUNE] = 12;
    { static Drums S; float len[3], hp[3]; for (int j = 0; j < 3; j++) { knob[K_HAT_DEC] = (uint8_t)(10 * j); app_frame(fm1_ms += 17); app_frame(fm1_ms += 17); drums_init(&S); S.p[DR_HATS] = E.drums.p[DR_HATS]; drums_hit(&S, DR_HATS, 1.0f); hp[j] = S.v[DR_HATS].dp; int n = 0; while (S.v[DR_HATS].on && n < 88200) { float l[BLOCK] = {0}, r[BLOCK] = {0}; drums_block(&S, l, r, 0, 0, BLOCK); n += BLOCK; } len[j] = n / 44100.0f; }
      printf("HATS DECAY -10, 0, +10: %.3f %.3f %.3f s\n", len[0], len[1], len[2]); ok(len[0] < 0.3f * len[1] && len[2] > 3.8f * len[1] && len[2] < 4.2f * len[1], "HATS DECAY: a quarter to four times as long"); ok(hp[0] == hp[1] && hp[1] == hp[2], "  their tone the same"); }
    sw_val_text(K_HAT_DEC, v); ok(!strcmp(v, "+10"), "shown +10 (%s)", v);
    snd_load(0); ok(knob[K_SN_TUNE] == 12 && knob[K_HAT_DEC] == 10 && knob[K_PC_TUNE] == 12, "a built-in sound: each as made");
    sw_init(); knob[K_PATTERN] = PAT_SKANK; knob[K_DR_BANK] = 3; knob[K_DR_DENS] = 14; app_frame(fm1_ms += 17); app_frame(fm1_ms += 17);
 }
 {  /* PERC: TICK .. TOM, and a SHAKER (noise, short, a soft onset) */
    ok(knob[K_PERC] == PC_WOOD, "PERC: WOOD at power-on");
    static Drums S; drums_init(&S); S.pc = PC_SHAKER; S.p[DR_PERC].decay = 0.12f; drums_hit(&S, DR_PERC, 1.0f);
    float first = 0, later = 0; int n = 0;
    while (S.v[DR_PERC].on && n < 44100) { float l[BLOCK] = {0}, r[BLOCK] = {0}; drums_block(&S, l, r, 0, 0, BLOCK);
        for (int i = 0; i < BLOCK; i++) { float x = fabsf(l[i] + r[i]); if (n + i < 88) first = fmaxf(first, x); else if (n + i < 1300) later = fmaxf(later, x); } n += BLOCK; }
    ok(n < 0.2f * 44100 && later > 2.0f * first, "SHAKER: short, its onset soft");
    float hz[PC_TYPES];
    for (int t = 0; t < PC_TYPES; t++) { drums_init(&S); S.pc = t; drums_hit(&S, DR_PERC, 1.0f); hz[t] = S.v[DR_PERC].dp; }
    ok(hz[PC_TICK] > hz[PC_WOOD] && hz[PC_WOOD] > hz[PC_LOW] && hz[PC_LOW] > hz[PC_TOM], "PERC: TICK high to TOM low");
    knob[K_PERC] = PC_SHAKER; app_frame(fm1_ms += 17); ok(E.drums.pc == PC_SHAKER, "PERC: the knob picks the sound");
    char v[16]; sw_val_text(K_PERC, v); ok(!strcmp(v, "SHAKER"), "PERC: SHAKER by name"); knob[K_PERC] = PC_WOOD;
 }
 {  /* SNARE: a choice of sounds, all short (Theo: snappy, clicky; wood block to rim, one snare) */
    int all = 1; float hz[SN_TYPES];
    for (int t = 0; t < SN_TYPES; t++) {
        knob[K_SNARE] = (uint8_t)t; app_frame(fm1_ms += 17); ok(E.drums.sn == t, "SNARE: the knob picks the sound");
        static Drums S; drums_init(&S); S.sn = t; drums_hit(&S, DR_SNARE, 1.0f); int n = 0;
        while (S.v[DR_SNARE].on && n < 44100) { float l[BLOCK] = {0}, r[BLOCK] = {0}; drums_block(&S, l, r, 0, 0, BLOCK); n += BLOCK; }
        all &= n < (t == SN_SNARE ? 0.16f : 0.11f) * 44100; hz[t] = S.v[DR_SNARE].dp;
    }
    ok(all, "SNARE: every sound short (the snare under 0.16 s, the rest under 0.11 s)");
    ok(hz[SN_BLOCK] != hz[SN_WOOD] && hz[SN_RIM] != hz[SN_SNARE], "SNARE: different sounds");
 }
 sw_page = PG_DRUMS; run(0.1f); uint32_t any = 0; for (int s = 0; s < 16; s++) any |= REC.dhit[s];
 ok(REC.drums_on && (any & 1u), "the DRUMS page: the bar's hits for the spokes");
 sw_page = PG_CHORD; run(0.1f); ok(!REC.drums_on, "the other pages: no spokes");
 {  /* VARY: Euclidean hats and percussion, turned; FILL on every fourth bar's last beat */
    uint32_t m = 0, p = 0, base[16], s, b, kinds = 0, outside = 0, bank = 3;
    knob[K_DR_BANK] = 3; knob[K_EU_HATS] = 4; knob[K_EU_PERC] = 3; knob[K_EU_TURN] = 0; app_frame(fm1_ms += 17);
    for (s = 0; s < 16u; s++) { uint32_t h = dr_hits(ds_of(bank), s); m |= ((h >> DR_HATS) & 1u) << s; p |= ((h >> DR_PERC) & 1u) << s; }
    ok(m == 0x4444u, "HATS 4/16: the offbeats (%04x)", m);
    ok(p == ((1u << 0) | (1u << 6) | (1u << 11)), "PERC 3/16: 0, 6, 11 (%04x)", p);
    knob[K_EU_TURN] = 1; app_frame(fm1_ms += 17); for (s = 0, p = 0; s < 16u; s++) p |= ((dr_hits(ds_of(bank), s) >> DR_PERC) & 1u) << s;
    ok(p == ((1u << 1) | (1u << 7) | (1u << 12)), "TURN 1: each a 16th later");
    knob[K_EU_HATS] = knob[K_EU_PERC] = knob[K_EU_TURN] = 0; app_frame(fm1_ms += 17);
    for (s = 0; s < 16u; s++) base[s] = dr_hits(ds_of(bank), s);
    ok(dr_fill(ds_of(bank), base[15], 3, 15) == base[15], "FILL OFF: nothing changes");
    knob[K_DR_FILL] = 10; app_frame(fm1_ms += 17);
    for (b = 0; b < 64u; b++) for (s = 0; s < 16u; s++) {
        uint32_t h = dr_fill(ds_of(bank), base[s], b, s);
        if (h != base[s]) { if ((b & 3u) != 3u || s < 12u) outside++; else kinds |= 1u << (b >> 2 & 31u); }
    }
    ok(!outside, "FILL: only the last beat of every fourth bar");
    { uint32_t n = 0; for (b = 0; b < 16u; b++) n += kinds >> b & 1u; ok(n >= 12u, "FILL 10: a change on most fourth bars (%u of 16)", n); }
    { uint32_t seen[16][4], n = 0, i, j;
      for (b = 3; b < 64u; b += 4u) {
          uint32_t x[4]; for (s = 12; s < 16u; s++) x[s - 12u] = dr_fill(ds_of(bank), base[s], b, s);
          for (i = 0; i < n; i++) { for (j = 0; j < 4u && seen[i][j] == x[j]; j++) ; if (j == 4u) break; }
          if (i == n) { for (j = 0; j < 4u; j++) seen[n][j] = x[j]; n++; }
      }
      ok(n >= 5u, "FILL: not the same change every time (%u kinds in 16)", n); }
    { char v[16]; knob[K_EU_HATS] = 5; app_frame(fm1_ms += 17); sw_val_text(K_EU_HATS, v); ok(!strcmp(v, "5/16"), "HATS shows 5/16"); knob[K_EU_HATS] = 0; app_frame(fm1_ms += 17); sw_val_text(K_EU_HATS, v); ok(!strcmp(v, "MAP"), "0: MAP"); }
    knob[K_DR_FILL] = 0; knob[K_DR_BANK] = 0; app_frame(fm1_ms += 17);
    ok(PB_ID[4] == 10u && PB_ID[6] == 5u && pb_at(6, PG_DVARY) == 6u && pb_at(4, PG_BASS) == 1u && pb_at(4, PG_BSTEPS) == 5u && pb_at(5, PG_MOVE2) == 4u && pb_at(8, PG_STEPS) == 3u && !pb_at(8, PG_BASS), "VARY: LFO's sixth page; the bass on ARP (BASS .. BSTEP), the LFOs on ENV, SEQ the groove and loop");
 }
 printf("drums_test: %d checks, %d failed\n", checks, fails);
 return fails != 0;
}
