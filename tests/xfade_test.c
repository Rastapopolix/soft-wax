/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: PRESET LOAD (LANES) and COMPARE (Theo 2026-12-22), through the firmware's main loop and audio on a
 * simulated chip (app_host.py; make test). CUT at once; BAR on the bar line; GLIDE the dials sliding over the bar;
 * MIX the stabs, bass and pad faded over the last beat and cut, the old kit on under the new, fading over two bars.
 * Stopped: at once. The setting kept at power-off. LOAD turned left: the sound as saved, then yours again */
#include <stdio.h>
#include <math.h>
#include <sys/mman.h>
extern void *memcpy(void *, const void *, unsigned);
static uint8_t nor[0x100000];
static uint32_t progs, erases;                          /* (flash writes: none while PLAY runs, Theo 2026-12-22) */
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t off) { erases++; for (uint32_t i = 0; i < 4096u; i++) nor[off + i] = 0xFF; return 0; }
int sim_prog(uint32_t off, const uint8_t *p, uint32_t n) { progs++; while (n--) nor[off++] &= *p++; return 0; }
int sim_read(uint32_t off, uint8_t *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }
static uint32_t blocks;
static void block(void)
{
    static int32_t o[2 * BLOCK];
    if (blocks++ % 23u == 0u) app_frame(fm1_ms);       /* (the host's frame moves fm1_ms 16 ms: app_host.py) */
    app_audio_block(o, BLOCK, 0);
}
static void run(float sec) { for (int i = 0; i < (int)(sec * 44100 / BLOCK); i++) block(); }
static void to_bar_start(void) { uint32_t b = sw_bars; while (sw_bars == b) block(); }   /* (just past a bar line) */
static void to_mid_bar(void) { to_bar_start(); while (sw_step < 8u) block(); }
static void load(uint32_t slot) { knob[K_PR_SLOT] = (uint8_t)slot; knob[K_PR_LOAD] = 2; fm1_ms += 300; app_frame(fm1_ms); }
static uint32_t old_on(void) { uint32_t n = 0; for (int k = 0; k < DR_N; k++) n += d2.v[k].on; return n; }

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    char v[16];
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    memset(nor, 0xFF, sizeof nor);
    fm1_ms = 1000; app_boot_settings(); app_boot_storage(); app_boot_state(); app_frame(fm1_ms); sw_master = 1024;

    ok(K_PR_MODE == PG_LANES * 4u + 2u && !strcmp(K_NAME[K_PR_MODE], "PRESET LOAD") && K_MAX[K_PR_MODE] == PX_MODES - 1u, "PRESET LOAD: LANES's third knob, four ways");
    ok(knob[K_PR_MODE] == PX_CUT && knob[K_PR_LOAD] == 1u, "power-on: CUT; LOAD at rest");
    for (uint32_t m = 0; m < PX_MODES; m++) { static const char *const N[] = {"CUT", "BAR", "GLIDE", "MIX"}; knob[K_PR_MODE] = (uint8_t)m; app_frame(fm1_ms += 17); sw_val_text(K_PR_MODE, v); ok(!strcmp(v, N[m]), "PRESET LOAD: its names"); }
    knob[K_PR_MODE] = PX_CUT;

    /* two presets: A with the drums and the bass, cutoff low; B no drums, cutoff high, another engine */
    knob[K_PATTERN] = PAT_SKANK; knob[K_DR_BANK] = 1; knob[K_DR_DENS] = 14; knob[K_BS_LEVEL] = 14; knob[K_PD_LEVEL] = 12; knob[K_CUTOFF] = 20; knob[K_ENGINE] = ENG_VA;
    app_frame(fm1_ms += 17); ok(pr_save(0) == 1, "(A saved in 1)");
    knob[K_DR_BANK] = 0; knob[K_CUTOFF] = 40; knob[K_ENGINE] = ENG_FM; knob[K_BS_LEVEL] = 0;
    app_frame(fm1_ms += 17); ok(pr_save(1) == 1, "(B saved in 2)");
    load(0); ok(knob[K_DR_BANK] == 1u && knob[K_CUTOFF] == 20u, "(A loaded, stopped: at once)");

    /* CUT, playing: at once */
    sw_groove = 1; sw_restart = 1; run(1.0f); to_mid_bar();
    load(1); ok(knob[K_ENGINE] == ENG_FM && pr_msg == PM_LOADED, "CUT: at once while PLAY runs");
    load(0); run(0.5f);

    /* BAR: waits for the bar line */
    knob[K_PR_MODE] = PX_BAR; to_mid_bar();
    {   uint32_t at = sw_bars, w0;
        load(1); sw_val_text(K_PR_LOAD, v); w0 = progs + erases;
        ok(knob[K_ENGINE] == ENG_VA && !strcmp(v, "AT BAR"), "BAR: not yet, AT BAR");
        while (knob[K_ENGINE] != ENG_FM && sw_bars < at + 3u) block();
        ok(sw_bars == at && sw_step == 15u && px_left() < 1000u, "BAR: in on the bar line (the frame before it)");
        sw_val_text(K_PR_LOAD, v); ok(!strcmp(v, "LOADED"), "then LOADED");
        ok(progs + erases == w0, "the bar line: no flash written (POWER ON LAST's slot waits for a stop)");
        ok(pr_last_due && pr_last == 1u, "(its slot noted, to be logged)");
    }
    knob[K_PR_MODE] = PX_CUT; load(0); run(0.3f);

    /* GLIDE: CUTOFF slides from 20 to 40 over the bar; the engine jumps */
    knob[K_PR_MODE] = PX_GLIDE; to_mid_bar();
    {   float mid;
        load(1);
        while (knob[K_ENGINE] != ENG_FM) block();
        ok(gl_on && sw_kf[K_CUTOFF] < 25.0f, "GLIDE: the engine in on the bar line, CUTOFF still where it was");
        while (sw_step != 7u) block();
        mid = sw_kf[K_CUTOFF];
        ok(mid > 26.0f && mid < 34.0f, "half a bar on: CUTOFF half way");
        run(1.5f); ok(!gl_on && sw_kf[K_CUTOFF] == 40.0f, "a bar on: there");
    }
    knob[K_PR_MODE] = PX_CUT; load(0); run(0.3f);

    /* MIX: the last beat fades the stabs, bass and pad; on the line they're cut, the old kit plays on and fades */
    knob[K_PR_MODE] = PX_MIX; to_mid_bar();
    {   float lv0 = E.chord.p.level, xg_min = 1.0f; uint32_t at = sw_bars, heard = 0, faded = 1; float last = 2.0f;
        ok(E.drums.level > 0.0f && E.bass.level > 0.0f, "(A playing: drums, bass)");
        load(1);
        while (sw_bars == at && knob[K_ENGINE] != ENG_FM) { block(); if (sw_step >= 12u && px_xg < xg_min) xg_min = px_xg; }
        ok(xg_min < 0.05f, "MIX: the last beat fades the stabs, bass and pad");
        block(); block();
        ok(E.old == &d2 && px_xg == 1.0f && knob[K_DR_BANK] == 0u, "on the line: B in, the old kit on");
        { int stab = 0; for (int k = 0; k < (int)(sizeof E.chord.v / sizeof E.chord.v[0]); k++) if (E.chord.v[k].on && !E.chord.v[k].choke) stab = 1; ok(!stab, "the old stabs cut (choked)"); }
        { int pad = 0; for (int k = 0; k < PAD_V; k++) if (E.pad.v[k].env > 0.0f) pad = 1; ok(!pad, "the old pad cut"); }
        ok(E.bass.gate == 0.0f, "the old bass let go");
        while (E.old && sw_bars < at + 4u) { block(); heard |= old_on() != 0; if (E.old) { if (d2.level > last + 1e-6f) faded = 0; last = d2.level; } }
        ok(heard, "the old kit plays on under the new (B has none)");
        ok(faded && !E.old && sw_bars == at + 3u, "fading out over two bars, then gone");
        ok(px_xg == 1.0f, "(the new sound at its own level)"); (void)lv0;
    }

    /* stopped: BAR, MIX: at once */
    sw_groove = 0; run(0.2f); knob[K_PR_MODE] = PX_MIX; load(0); ok(knob[K_DR_BANK] == 1u && !px_wait, "stopped: MIX loads at once");

    /* COMPARE: LOAD turned left: as saved, then yours again */
    knob[K_CUTOFF] = 44; app_frame(fm1_ms += 17);
    knob[K_PR_LOAD] = 0; fm1_ms += 300; app_frame(fm1_ms);
    sw_val_text(K_PR_LOAD, v); ok(knob[K_CUTOFF] == 20u && !strcmp(v, "SAVED") && knob[K_PR_LOAD] == 1u, "COMPARE: the sound as saved");
    knob[K_PR_LOAD] = 0; fm1_ms += 300; app_frame(fm1_ms);
    sw_val_text(K_PR_LOAD, v); ok(knob[K_CUTOFF] == 44u && !strcmp(v, "EDITED"), "again: yours");
    {   /* COMPARE across engines (audit 2026-12-23): VOICE's four as the preset has them, not the last engine's */
        uint8_t was[4]; int same = 1;
        knob[K_PR_MODE] = PX_CUT; load(1); app_frame(fm1_ms); memcpy(was, knob + K_V1, 4);
        knob[K_V1 + 2] = (uint8_t)(was[2] ? was[2] - 1u : 1u); app_frame(fm1_ms);
        knob[K_PR_LOAD] = 0; fm1_ms += 300; app_frame(fm1_ms); app_frame(fm1_ms);
        for (int j = 0; j < 4; j++) same &= knob[K_V1 + j] == was[j];
        ok(same && knob[K_ENGINE] == ENG_FM, "COMPARE after a load to another engine: its VOICE as saved");
        knob[K_PR_LOAD] = 0; fm1_ms += 300; app_frame(fm1_ms);
        load(0); app_frame(fm1_ms);
    }

    /* UNDO takes a load back (audit 2026-12-23: a load over unsaved work was for good), REDO brings it again; PRESET
     * shows the one loaded, LOADED or EDITED since */
    sw_groove = 0; run(0.2f); knob[K_PR_MODE] = PX_CUT;
    knob[K_CUTOFF] = 33; app_frame(fm1_ms);
    load(1); ok(knob[K_CUTOFF] == 40u, "(2 loaded over an edit)");
    knob[K_PR_SLOT] = 1; app_frame(fm1_ms); sw_val_text(K_PR_SLOT, v); ok(!strcmp(v, "2 LOADED"), "PRESET: 2 LOADED");
    knob[K_PR_SLOT] = 0; app_frame(fm1_ms); sw_val_text(K_PR_SLOT, v); ok(!strcmp(v, "1"), "another slot: its number alone");
    knob[K_PR_SLOT] = 1; knob[K_ECHO_TONE] = 30; app_frame(fm1_ms); sw_val_text(K_PR_SLOT, v); ok(!strcmp(v, "2 EDITED"), "turned since: 2 EDITED");
    knob[K_ECHO_TONE] = 22; un_swap(); app_frame(fm1_ms);
    ok(knob[K_CUTOFF] == 33u, "UNDO: the sound before the load, its edit with it");
    un_swap(); app_frame(fm1_ms); ok(knob[K_CUTOFF] == 40u, "REDO: the load again");
    sw_groove = 1; sw_restart = 1; run(0.3f);
    knob[K_CUTOFF] = 25; app_frame(fm1_ms); ok(pr_save(1) == 2, "(saved while playing: written on stop)");
    knob[K_CUTOFF] = 12; app_frame(fm1_ms);
    knob[K_PR_LOAD] = 0; fm1_ms += 300; app_frame(fm1_ms); ok(knob[K_CUTOFF] == 25u, "COMPARE after a save while playing: that save");
    knob[K_PR_LOAD] = 0; fm1_ms += 300; app_frame(fm1_ms);
    sw_groove = 0; run(2.0f);

    /* PRESET LOAD kept at power-off: the log (once PLAY has rested 1.5 s: no flash write while it runs), then a
     * save's header */
    sw_groove = 1; sw_restart = 1; run(0.5f);
    {   uint32_t w0 = progs + erases;
        for (uint32_t m = 0; m < 8u; m++) { knob[K_PR_MODE] = (uint8_t)(m & 3u); run(0.1f); }
        knob[K_PR_MODE] = PX_GLIDE; run(2.0f);
        ok(progs + erases == w0 && pr_mode_due, "turned while playing: nothing written yet");
        sw_groove = 0; run(1.0f); ok(progs + erases == w0, "stopped 1 s: still waiting");
        run(1.0f); ok(progs + erases > w0 && !pr_mode_due && !pr_last_due, "stopped 1.5 s: written");
    }
    knob[K_PR_MODE] = PX_CUT; app_boot_storage(); ok(knob[K_PR_MODE] == PX_GLIDE, "kept (the log)");
    knob[K_PR_MODE] = PX_BAR; app_frame(fm1_ms += 17); ok(pr_save(2) == 1, "(saved)");
    knob[K_PR_MODE] = PX_CUT; app_boot_storage(); ok(knob[K_PR_MODE] == PX_BAR, "kept (the header)");
    ok(!sw_day, "(the look as it was)");

    printf("xfade_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
