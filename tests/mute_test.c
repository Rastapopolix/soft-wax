/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the DRUMS and BASS mute keys, the last two black keys (app_host.py; make test). While PLAY runs a tap waits
 * for the bar line (the other part plays on), a second tap before it changes nothing; SAVE held or stopped: at once;
 * DRUM BANK and BASS LEVEL untouched; CC 28 / 29 at once; INIT clears them; the five macro keys still play. */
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

/* the hits heard: each new drum hit and bass note, with the bar and 16th it came on */
static uint32_t dr_n, bs_n, dr_bar, dr_st, bs_bar, bs_st;
static float dr_amp[4]; static uint32_t bs_was, dr_kn[4];
static void block(void)
{
    static int32_t o[2 * BLOCK];
    app_audio_block(o, BLOCK, 0);
    for (int k = 0; k < 4; k++) {
        if (E.drums.v[k].on && E.drums.v[k].amp > dr_amp[k] + 0.01f) { dr_n++; dr_kn[k]++; dr_bar = sw_bars; dr_st = sw_step; }
        dr_amp[k] = E.drums.v[k].on ? E.drums.v[k].amp : 0.0f;
    }
    if (bs_left > bs_was) { bs_n++; bs_bar = sw_bars; bs_st = sw_step; }
    bs_was = bs_left;
}
static uint32_t blocks;
static void frame(void) { fm1_ms += 17; app_frame(fm1_ms); }
static void run(float sec) { int b = (int)(sec * 44100 / BLOCK); for (int i = 0; i < b; i++) { if (blocks++ % 23u == 0u) frame(); block(); } }
static void to_step(uint32_t st) { int guard = 400000; while (sw_step != st && guard--) { if (blocks++ % 23u == 0u) frame(); block(); } }
static uint32_t black(uint32_t n) { uint32_t k, p = 0; for (k = 0; k < 27u; k++) if (sw_key_black(k) && p++ == n) return 1u << k; return 0; }
static void tap(uint32_t n)
{
    fm1_in.notes |= black(n); fm1_in.notes_pressed |= black(n); frame();
    fm1_in.notes &= ~black(n); frame();
}
static const uint32_t DRUMS_KEY = MV_COUNT + MACROS, BRAKE_KEY = MV_COUNT + MACROS + 1u;
static void bass_tap(void) { mu_to(mu_wants() ^ MU_BASS); frame(); }   /* (the bass mute: MIXER's BASS key, as it does it) */

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms); sw_master = 1024; knob[K_PATTERN] = PAT_SKANK;   /* SKANK: the groove's stabs (power-on: HAND) */

    ok(MV_COUNT == 5u && MACROS == 4u && black(BRAKE_KEY) && !black(BRAKE_KEY + 1u), "eleven black keys: five moves, four macros, DRUMS, BRAKE");
    knob[K_DR_BANK] = 1; knob[K_DR_DENS] = 20; knob[K_BS_LEVEL] = 12; knob[K_BS_DENS] = 20;
    sw_groove = 1; sw_restart = 1; run(3);
    ok(dr_n > 8 && bs_n > 2, "the groove: drums and bass play");

    /* DRUMS tapped mid-bar: they play to the bar line, then stop; the bass plays on */
    to_step(6); uint32_t bar = sw_bars; tap(DRUMS_KEY);
    ok(mu_pend && !(mu_on & MU_DRUMS), "tapped mid-bar: waits for the bar line");
    dr_n = 0; to_step(15); run(0.02f); ok(dr_n > 0 && dr_bar == bar && dr_st >= 12u, "the drums play to the end of the bar");
    to_step(0); dr_n = bs_n = 0; run(2);
    ok(mu_on & MU_DRUMS && !mu_pend, "muted on the bar line");
    ok(dr_n == 0, "muted: no drum hits");
    ok(bs_n > 0, "the bass plays on");
    ok(knob[K_DR_BANK] == 1 && knob[K_BS_LEVEL] == 12, "DRUM BANK and BASS LEVEL untouched");

    /* back on the next bar line, not before */
    to_step(9); bar = sw_bars; tap(DRUMS_KEY); dr_n = 0;
    to_step(15); ok(dr_n == 0, "brought back: silent until the bar line");
    run(2); ok(dr_n > 0 && !(mu_on & MU_DRUMS), "back on the next bar");
    ok(mu_on == 0, "nothing muted");

    /* BASS the same; two taps before the bar line: nothing changes */
    to_step(4); bass_tap(); to_step(0); bs_n = dr_n = 0; run(2);
    ok((mu_on & MU_BASS) && bs_n == 0 && dr_n > 0, "BASS muted on the bar line, the drums play on");
    to_step(3); bass_tap(); bass_tap(); ok(!mu_pend, "tapped twice: no change waiting");
    to_step(0); run(1); ok(mu_on & MU_BASS, "still muted");
    bass_tap(); to_step(0); bs_n = 0; run(2); ok(bs_n > 0 && !mu_on, "BASS back");

    /* SAVE held: at once */
    to_step(5); fm1_in.buttons |= 1u << SW_BTN_SAVE; tap(DRUMS_KEY); fm1_in.buttons &= ~(1u << SW_BTN_SAVE);
    ok((mu_on & MU_DRUMS) && !mu_pend, "SAVE held: muted at once");
    fm1_in.buttons |= 1u << SW_BTN_SAVE; tap(DRUMS_KEY); fm1_in.buttons &= ~(1u << SW_BTN_SAVE);
    ok(!mu_on && !mu_pend, "SAVE held: back at once");

    /* MIDI: CC 28 and 29 at once, each on its own */
    mf_cc(29, 127); frame(); ok(mu_on == MU_BASS, "CC 29 127: the bass muted at once");
    mf_cc(28, 100); mf_cc(29, 0); frame(); ok(mu_on == MU_DRUMS, "CC 28 and 29 in one frame: both taken");
    mf_cc(28, 0); frame(); ok(!mu_on && !mu_pend, "CC 28 0: back");

    /* stopped: at once; a wait left when PLAY stops is done then */
    to_step(7); bass_tap(); ok(mu_pend, "waiting");
    sw_groove = 0; frame(); ok(mu_on == MU_BASS && !mu_pend, "PLAY stopped: the wait done at once");
    bass_tap(); ok(!mu_on, "stopped: a tap acts at once");

    /* INIT clears them */
    tap(DRUMS_KEY); ok(mu_on == MU_DRUMS, "muted"); sw_init(); ok(!mu_on && !mu_pend, "INIT: nothing muted");

    /* the four macro keys still play (DARK back on MONO); the old DIRT, SWAY and SWELL keys move no knobs */
    fm1_in.notes |= black(MV_COUNT + 3u); fm1_in.notes_pressed |= black(MV_COUNT + 3u); frame();
    ok(mc_held == 1u << 3 && !strcmp(MACRO_NAME[3], "DARK") && mc_dest[3][0] == K_CUTOFF && mc_depth[3][0] == -60, "DARK, the fourth macro key, held, its moves as before");
    fm1_in.notes &= ~black(MV_COUNT + 3u); frame(); ok(!mc_held, "DARK let go");
    {   /* a preset keeps DARK where it always had it (its fifth macro place; DIRT's, the fourth, unused) */
        static uint8_t sl[PR_SLOT_LEN]; uint16_t kk[K_FD_SLOT]; pr_keys(kk);
        mc_dest[3][0] = K_RESO; mc_depth[3][0] = -35; mc_dest[4][0] = K_GRIT;
        pr_pack(sl);
        ok(sl[PS2_MCT + 16u] == K_ID[K_RESO] && (int8_t)sl[PS2_MCD + 16u] == -35 && sl[PS2_MCT + 12u] == K_ID[K_GRIT],
           "saved: DARK's settings in the fifth place, DIRT's row in the fourth");
        mc_dest[3][0] = K_CUTOFF; mc_depth[3][0] = -60; pr_unpack(sl, kk); frame();
        ok(mc_dest[3][0] == K_RESO && mc_depth[3][0] == -35, "loaded: back on DARK");
        mc_dest[3][0] = K_CUTOFF; mc_depth[3][0] = -60; mc_dest[4][0] = K_DRIVE;
    }
    fm1_in.notes |= black(DRUMS_KEY); fm1_in.notes_pressed |= black(DRUMS_KEY); frame();
    ok(!mc_held, "the DRUMS key is no macro"); fm1_in.notes &= ~black(DRUMS_KEY); frame();

    {   /* ALGORITHM: the keys' mode. MIXER (Theo 2026-12-22): STAB PAD BASS KICK SNARE HATS PERC LINE A-D; a tap mutes (drums
         * and bass on the bar line, STAB, PAD and the lines at once); held, KNOB 1: its level */
        char c[24];
        mu_to(0); knob[K_DR_BANK] = 1; knob[K_DR_DENS] = 20; knob[K_PD_LEVEL] = 10; sw_groove = 1; sw_restart = 1; run(1);
        fm1_in.enc_steps[1] += 1; frame();
        ok(km == KM_MIXER, "ALGORITHM right: MIXER");
        str_cpy(c, REC.corner[3], sizeof c); ok(strstr(c, "MUTE KEYS") != 0, "the corner: MUTE KEYS");
        help_key(3); ok(!strcmp(REC.h_title, "MUTE: KICK"), "OCT+ and the fourth key: MUTE: KICK's card");
        to_step(6); tap(3);                                  /* KICK */
        ok(mu_pend && !(mu_on & MU_KICK), "KICK tapped mid-bar: waits for the bar line");
        to_step(0); run(0.05f); for (int k = 0; k < 4; k++) dr_kn[k] = 0; run(2);
        ok(mu_on & MU_KICK && dr_kn[DR_KICK] == 0 && dr_kn[DR_HATS] + dr_kn[DR_SNARE] > 0, "on the bar: no kick, the other drums play on");
        tap(0);                                              /* STAB: at once */
        ok(mu_on & MU_STAB && !mu_pend, "STAB: muted at once");
        { int id = E.chord.chord_id; run(2); ok(E.chord.chord_id == id, "no stab sounds while muted"); }
        tap(1); frame();                                     /* PAD: at once */
        ok(mu_on & MU_PAD && E.pad.level == 0.0f, "PAD: muted at once");
        tap(7); frame(); ok(!knob[K_LON_A] && E.delay.p.l[0].level == 0.0f, "LINE A: muted at once (LINES' LINE A OFF)");
        {   uint8_t lv = knob[K_SN_LVL];                     /* SNARE held, KNOB 1: its level, no mute */
            fm1_in.notes |= black(4); fm1_in.notes_pressed |= black(4); frame();
            fm1_in.enc_steps[2] += 3; frame();
            fm1_in.notes &= ~black(4); frame();
            ok(knob[K_SN_LVL] == lv + 3u && !(mu_wants() & MU_SNARE), "SNARE held, KNOB 1 +3: its level up, not muted");
        }
        tap(0); tap(1); tap(7); tap(3); frame();
        ok(!(mu_on & MU_STAB) && !(mu_on & MU_PAD) && knob[K_LON_A] && E.pad.level > 0.0f, "tapped again: STAB, PAD, LINE A back at once");
        to_step(0); run(0.05f); ok(!(mu_on & MU_KICK), "KICK back on the bar");
        fm1_in.enc_steps[1] -= 1; frame();
        ok(km == KM_PLAY, "ALGORITHM left: PLAY");
        to_step(6); tap(DRUMS_KEY); ok(mu_pend && (mu_want & MU_DRUMS), "PLAY: the DRUMS key mutes as ever");
        tap(DRUMS_KEY); sw_groove = 0; run(0.1f); mu_to(0); frame();
    }
    {   /* the last black key in PLAY (Theo 2026-12-22): the BRAKE, as SAVE + PLAY; the bass mute is MIXER's */
        sw_groove = 1; sw_restart = 1; run(0.5f); mu_to(0); frame();
        tap(BRAKE_KEY);
        ok(br_on && !sw_groove && !mu_on && !mu_pend, "the last key: the BRAKE (PLAY off, slowing), nothing muted");
        run(1.5f); ok(!br_on, "stopped");
        tap(BRAKE_KEY); ok(!br_on && !sw_groove, "stopped already: nothing");
    }
    printf("mute_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
