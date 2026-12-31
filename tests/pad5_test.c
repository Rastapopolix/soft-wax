/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: PAD 5 (app_host.py; make test; Theo 2027-01-01). A second rate for part of the bar: WHEN's part opens on RATE 2, the rest on RATE, each part
 * from its own start and shut by its end; EVERY and CHANCE choose the bars, the same ones each time from PLAY; an ARP goes on to its next note over
 * the change; OFF is the pad as it was; a preset keeps all four, one from before has it off. */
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

/* from PLAY's start: each opening (its 16th, its note), and how much of each 16th the pad was open */
static int at[4096], nt[4096], ons, open_[64 * 16]; static int bars_[64];
static void play(int bars)
{
    static int32_t o[2 * BLOCK]; int was = 0, i = 0; float a = 0, l = -1; uint32_t last = 0xFFFFFFFFu;
    ons = 0; for (int k = 0; k < 64 * 16; k++) open_[k] = 0;
    sw_groove = 1; sw_restart = 1; app_audio_block(o, BLOCK, 0); a = E.pad.at;
    while (sw_bars == 0xFFFFFFFFu || sw_bars < (uint32_t)bars) {
        const uint32_t now = sw_bars * 16u + sw_step; int n = 0;
        if (i++ % 23 == 0) app_frame(fm1_ms += 17);
        n = E.pad.left > 0; if (now < 64u * 16u && n) open_[now]++;
        /* (a step's opening: its time left jumps up) */
        if (n && (!was || (float)E.pad.left > l) && now != last && ons < 4096) { at[ons] = (int)now; nt[ons++] = (int)E.pad.at; last = now; }
        was = n; l = (float)E.pad.left; (void)a;
        app_audio_block(o, BLOCK, 0);
    }
}
static int want(int step, int r, int r2, int w, int on) /* does this 16th open? worked out apart from the firmware's */
{
    static const int A[4] = {16, 12, 8, 0}, B[4] = {16, 16, 16, 8};
    if (!on || !w) return step % PP_16[r] == 0;
    if (step >= A[w] && step < B[w]) return (step - A[w]) % PP_16[r2] == 0;
    return (step - (step >= B[w] ? B[w] : 0)) % PP_16[r] == 0;
}
static int turned(int every, int odds) { knob[K_PD_PLAY] = PP_PULSE; knob[K_PD_PRATE] = 1; knob[K_PD_RATE2] = 0; knob[K_PD_WHEN] = PW_LAST2; knob[K_PD_EVERY] = (uint8_t)every; knob[K_PD_ODDS] = (uint8_t)odds; frames(2); play(33); int n = 0, i; for (i = 0; i < 64; i++) bars_[i] = 0; for (i = 0; i < ons; i++) if (at[i] < 32 * 16 && at[i] % 2) bars_[at[i] / 16] = 1; for (i = 0; i < 32; i++) n += bars_[i]; return n; }
int main(void)
{
    static const uint32_t IO[][2]={{0x10000u,0x60000u},{0x1C00000u,0x80000u},{0x1EE0000u,0x10000u}};
    int i, k, bad, r, w, r2; char v[24];
    for (i=0;i<3;i++)mmap((void*)(uintptr_t)IO[i][0],IO[i][1],3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; frames(2);
    ok(PG_PAD5 * 4u == K_PD_RATE2 && streq(PAGE_NAME[PG_PAD5], "PAD 5") && pb_at(3, PG_PAD5) == pb_at(3, PG_PAD4) + 1u, "PAD 5 on SEL, after PAD 4");
    ok(knob[K_PD_WHEN] == PW_OFF && knob[K_PD_RATE2] == 0 && knob[K_PD_EVERY] == 0 && knob[K_PD_ODDS] == 20, "power-on: OFF; 1/16, 1 BAR, 100%");
    sw_val_text(K_PD_WHEN, v); ok(streq(v, "NOT HOLD"), "on HOLD it says it does nothing");
    knob[K_PD_PLAY] = PP_PULSE; frames(2); { static const char *const S[4] = {"OFF", "BEAT 4", "BT 3-4", "BT 1-2"}; for (i = 0; i < 4; i++) { knob[K_PD_WHEN] = (uint8_t)i; frames(2); sw_val_text(K_PD_WHEN, v); ok(streq(v, S[i]), "WHEN by name"); } sw_val_text(K_PD_ODDS, v); ok(streq(v, "100%"), "CHANCE in %"); }
    knob[K_PD_LEVEL] = 14; knob[K_PD_SWELL] = 0; knob[K_SWING] = 0; knob[K_PATTERN] = PAT_SKANK; knob[K_TEMPO] = 160; frames(2);
    /* every pair of rates, every WHEN: the 16ths it opens on. (The first bar: the pad is not there till the first stab) */
    for (w = 0; w < PW_N; w++) for (r = 0; r < (int)PP_RATES; r++) for (r2 = 0; r2 < (int)PP_RATES; r2++) {
        static int got[64 * 16]; if (!w && r2) continue;
        knob[K_PD_PRATE] = (uint8_t)r; knob[K_PD_RATE2] = (uint8_t)r2; knob[K_PD_WHEN] = (uint8_t)w; frames(2); play(4);
        for (i = 0; i < 64 * 16; i++) got[i] = 0;
        for (i = 0; i < ons; i++) got[at[i]] = 1;
        for (bad = 0, i = 16; i < 4 * 16; i++) bad += got[i] != want(i % 16, r, r2, w, 1);
        ok(!bad, "it opens on each part's own rate"); if (bad) printf("  RATE %s, RATE 2 %s, WHEN %d: %d wrong\n", PP_RATE_NAME[r], PP_RATE_NAME[r2], w, bad);
    }
    /* GATE full, a bar long, then sixteenths: shut before they begin */
    knob[K_PD_PRATE] = 5; knob[K_PD_RATE2] = 3; knob[K_PD_WHEN] = PW_LAST2; knob[K_PD_GATE] = 20; frames(2); play(4); ok(open_[2 * 16 + 7] > 20 && open_[2 * 16 + 7] < 0.98f * open_[2 * 16 + 5], "a long one shuts by its part's end"); knob[K_PD_GATE] = 10;
    /* which bars */
    ok(turned(0, 20) == 32, "EVERY 1 BAR, always");
    k = turned(1, 20); for (bad = 0, i = 1; i < 32; i++) bad += bars_[i] != (i % 2 == 1); ok(!bad, "2 BARS: each second one"); k = turned(2, 20); for (bad = 0, i = 1; i < 32; i++) bad += bars_[i] != (i % 4 == 3); ok(!bad && k == 8, "4 BARS: each fourth");
    ok(turned(0, 0) == 0, "CHANCE 0: never"); { int b[64], n = turned(0, 10); for (i = 0; i < 64; i++) b[i] = bars_[i]; ok(n >= 9 && n <= 23, "50%: about half"); printf("  CHANCE 50%%: %d of 32 bars\n", n); ok(turned(0, 10) == n, "  as many again"); for (bad = 0, i = 0; i < 32; i++) bad += b[i] != bars_[i]; ok(!bad, "  and the same bars from PLAY"); ok(turned(0, 15) > n, "75%: more"); }
    /* an ARP: to its next note, over the change too */
    { static const int M[2] = {PP_UP, PP_DOWN}; int m; for (m = 0; m < 2; m++) { int s[16], ns = 0, j; knob[K_PD_PLAY] = (uint8_t)M[m]; knob[K_PD_WHEN] = PW_LAST4; knob[K_PD_EVERY] = 1; knob[K_PD_ODDS] = 20; frames(2); play(8); for (i = 0; i < ons; i++) { for (j = 0; j < ns && s[j] != nt[i]; j++) {} if (j == ns && at[i] > 32 && ns < 16) s[ns++] = nt[i]; }
        for (i = 0; i < ns; i++) for (j = i + 1; j < ns; j++) if (s[j] < s[i]) { int q = s[i]; s[i] = s[j]; s[j] = q; }
        for (bad = 0, i = 1; i < ons; i++) if (at[i - 1] > 32) { int a = 0, b = 0; for (j = 0; j < ns; j++) { if (s[j] == nt[i - 1]) a = j; if (s[j] == nt[i]) b = j; } bad += b != (a + (m ? ns - 1 : 1)) % ns; }
        ok(ns > 2 && ons > 60 && !bad, "ARP: each note the next, over the change too"); if (bad || ns < 3 || ons <= 60) printf("  %d notes, %d openings, %d out of order\n", ns, ons, bad); } }
    /* SWING: still an opening for each 16th of the roll */
    knob[K_PD_PLAY] = PP_PULSE; knob[K_SWING] = K_MAX[K_SWING]; k = turned(0, 20); ok(k == 32, "SWING up: the roll is there"); knob[K_SWING] = 0;
    {   static uint8_t sl[PR_SLOT_LEN]; uint16_t kk[K_FD_SLOT]; pr_keys(kk);
        for (i = 0; i < (int)K_FD_SLOT; i++) for (k = i + 1; k < (int)K_FD_SLOT; k++) if (kk[i] == kk[k] && i / 4 != k / 4 && (i / 4 == PG_PAD5 || k / 4 == PG_PAD5)) ok(0, "a key of its own");
        knob[K_PD_RATE2] = 3; knob[K_PD_WHEN] = PW_FIRST2; knob[K_PD_EVERY] = 2; knob[K_PD_ODDS] = 7; pr_pack(sl); sw_init(); ok(knob[K_PD_WHEN] == PW_OFF, "INIT: OFF"); pr_unpack(sl, kk);
        ok(knob[K_PD_RATE2] == 3 && knob[K_PD_WHEN] == PW_FIRST2 && knob[K_PD_EVERY] == 2 && knob[K_PD_ODDS] == 7, "a preset keeps PAD 5");
        sl[1] = (uint8_t)(sizeof PR5_ORDER - 4u); pr_unpack(sl, kk); ok(knob[K_PD_WHEN] == PW_OFF && knob[K_PD_ODDS] == 20 && knob[K_PD_RATE2] == 0, "one from before PAD 5: off"); }
    printf("pad5_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
