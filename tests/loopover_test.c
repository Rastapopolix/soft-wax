/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: keys over a playing LOOP, REC off (app_host.py; make test). Theo 2026-12-21: a key used to move the whole
 * loop for good. Now it's heard at once and the loop's stabs take its root (NOTES: its hand) till the bar ends; in the
 * bar's last beat, the next bar too; held, till let go and that bar ends. Then the recorded roots, and the bass on
 * them, again. */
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

static uint32_t blocks;
static void block(void) { static int32_t o[2 * BLOCK]; app_audio_block(o, BLOCK, 0); }
static void frame(void) { fm1_ms += 17; app_frame(fm1_ms); }
static void run(float sec) { int b = (int)(sec * 44100 / BLOCK); for (int i = 0; i < b; i++) { if (blocks++ % 23u == 0u) frame(); block(); } }
static void to_step(uint32_t st) { int guard = 400000; while (sw_step != st && guard--) { if (blocks++ % 23u == 0u) frame(); block(); } }
static void to_bar_step(uint32_t bars, uint32_t st) { int guard = 2000000; while ((sw_bars != bars || sw_step != st) && guard--) { if (blocks++ % 23u == 0u) frame(); block(); } }
static uint32_t white(uint32_t n) { uint32_t k, w = 0; for (k = 0; k < 27u; k++) if (!sw_key_black(k) && w++ == n) return 1u << k; return 0; }
static void down(uint32_t n) { fm1_in.notes |= white(n); fm1_in.notes_pressed |= white(n); frame(); }
static void up(uint32_t n) { fm1_in.notes &= ~white(n); frame(); }
static int sounding(void) { for (int i = 0; i < (int)(sizeof E.chord.v / sizeof E.chord.v[0]); i++) if (E.chord.v[i].on && E.chord.v[i].chord == E.chord.chord_id && E.chord.v[i].amp.stage && E.chord.v[i].amp.stage < 3) return 1; return 0; }
static void loop_c(void)                                 /* a one-bar loop: C on 1:1 and 1:9 */
{
    for (int i = 0; i < LP_MAX; i++) { lp_root[i] = 0; lp_vox[i] = 0; }
    lp_root[0] = 48; lp_len[0] = 2; lp_vel[0] = 100;
    lp_root[8] = 48; lp_len[8] = 2; lp_vel[8] = 100;
    knob[K_LP_BARS] = 0; knob[K_LP_QUANT] = 0; knob[K_LP_SHIFT] = 12; knob[K_PATTERN] = PAT_LOOP; knob[K_SWING] = 0;
}

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms); sw_master = 1024;
    run(0.1f);
    ok(41u + 12u == 53u && white(7) == 1u << 12, "white key 7 is F2 (53)");

    /* CHORDS: a key in bar 2 at 1:3, tapped */
    loop_c(); sw_groove = 1; sw_restart = 1; run(0.05f);
    to_bar_step(1, 2); run(0.01f);
    int id = E.chord.chord_id;
    down(7); run(0.02f);
    ok(E.chord.chord_id != id && E.chord.root == 53, "a key over the loop: heard at once, on its root");
    up(7); run(0.05f);
    ok(!sounding(), "let go before the loop's next stab: its stab let go too");
    to_step(8); run(0.02f);
    ok(E.chord.root == 53 && sw_root == 53u, "the loop's next stab in that bar: on the key's root");
    ok(lp_live == 0, "the loop itself not moved (no transposition kept)");
    to_bar_step(2, 0); run(0.02f);
    ok(E.chord.root == 48 && sw_root == 48u, "the next bar: the recorded root again");
    to_step(8); run(0.02f);
    ok(E.chord.root == 48, "and on through the bar");

    /* a key in the bar's last beat: the next bar too */
    to_bar_step(3, 13); run(0.01f);
    down(7); run(0.02f); up(7);
    to_bar_step(4, 0); run(0.02f);
    ok(E.chord.root == 53, "a key in the last beat: the next bar's one on it");
    to_step(8); run(0.02f);
    ok(E.chord.root == 53, "the whole next bar");
    to_bar_step(5, 0); run(0.02f);
    ok(E.chord.root == 48, "then the recorded root");

    /* held over the bar lines: on till let go, then to that bar's end */
    to_bar_step(6, 4); run(0.01f);
    down(7);
    to_bar_step(7, 0); run(0.02f); ok(E.chord.root == 53, "held: the next bar on it");
    to_bar_step(8, 0); run(0.02f); ok(E.chord.root == 53, "still held: the bar after too");
    to_step(5); up(7);
    to_step(8); run(0.02f); ok(E.chord.root == 53, "let go mid-bar: that bar stays on it");
    to_bar_step(9, 0); run(0.02f); ok(E.chord.root == 48, "the bar after: the recorded root");

    /* the bass follows: the key's root while it lasts, the loop's after */
    knob[K_BS_LEVEL] = 12; knob[K_BS_MODE] = 0; knob[K_BS_FOLLOW] = BS_ROOT; run(0.05f);
    to_bar_step(10, 2); run(0.01f); down(7); run(0.02f); up(7);
    ok(sw_root == 53u, "the bass's root: the key's");
    to_bar_step(11, 0); run(0.01f);
    ok(sw_root == 48u, "the next bar's one: the loop's again");
    knob[K_BS_LEVEL] = 0;

    /* PLAY stopped mid-override: over; REC armed: the key is recorded, not an override */
    to_bar_step(12, 2); down(7); run(0.02f); up(7);
    sw_groove = 0; run(0.1f); ok(!lp_over, "PLAY stopped: the override over");
    sw_groove = 1; sw_restart = 1; run(0.05f);
    to_bar_step(0, 3); lp_arm = 1; down(7); run(0.02f); up(7); run(0.02f);
    ok(!lp_over && lp_root[3] == 53, "REC armed: the key cut into the loop as before");
    lp_arm = 0; lp_root[3] = 0;

    /* NOTES: the hand over the loop for the bar, then the hand before it */
    {
        uint32_t a = 1u << 0 | 1u << 2, b = 1u << 7 | 1u << 9;   /* (white keys' bits in sw_own: hand A, hand B) */
        knob[K_KMODE] = 1; sw_own = a; run(0.05f);
        to_bar_step(2, 2); run(0.01f);
        down(7); down(9); run(0.02f); up(7); up(9);
        ok(sw_own == b && E.chord.p.own == b, "NOTES: the hand played over the loop");
        to_step(8); run(0.02f);
        ok(E.chord.p.own == b, "the loop's next stab with it");
        to_bar_step(3, 0); run(0.02f);
        ok(sw_own == a && E.chord.p.own == a, "the next bar: the hand before it again");
        knob[K_KMODE] = 0; sw_own = 0; run(0.05f);
    }
    sw_groove = 0; run(0.1f);
    printf("loopover_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
