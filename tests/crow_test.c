/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: CROW and CROW 2 (1.1, sw_crow.c; app_host.py; make test). Nothing goes to crow while all eight are OFF.
 * One set: crow.reset(), each output's and input's set-up and the ii modes, then the events: a pulse on each KICK
 * (any drum, CLOCK ..), the stab's ROOT at 1 V an octave from C3, Just Friends' play_note for each of the stab's notes.
 * An input streams into its FADERS target: a setting, or THROW at 2.5 V. Pulled out and back: the set-up again. */
#include <stdio.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }

static char said[1 << 16];                              /* what went to crow, every line */
static uint32_t nsaid;
static void take(void)
{
    uint8_t b[64];
    uint32_t n;
    while ((n = crow_take(b, 64)) != 0) {
        if (nsaid + n < sizeof said) { memcpy(said + nsaid, b, n); nsaid += n; said[nsaid] = 0; }
    }
}
static uint32_t blocks;
static void frame(void) { fm1_ms += 17; app_frame(fm1_ms); }
static void block(void) { static int32_t o[2 * BLOCK]; app_audio_block(o, BLOCK, 0); take(); }
static void run(float sec) { int b = (int)(sec * 44100 / BLOCK); for (int i = 0; i < b; i++) { if (blocks++ % 23u == 0u) frame(); block(); } }
static const char *find(const char *p, const char *w)   /* (the app's libc has no strstr) */
{
    uint32_t n = (uint32_t)strlen(w);
    for (; *p; p++) if (!strncmp(p, w, n)) return p;
    return 0;
}
static uint32_t has(uint32_t from, const char *w) { uint32_t n = 0; const char *p = said + from; while ((p = find(p, w)) != 0) n++, p++; return n; }
static void hear(const char *l) { crow_in((const uint8_t *)l, (uint32_t)strlen(l)); }

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    uint32_t i, at;
    char v[16];
    for (i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms);
    for (i = 0; i < 200; i++) frame();

    ok(pb_at(7, PG_CROW) == 10u && pb_at(7, PG_CROW2) == 11u && pb_at(7, PG_CROW3) == 12u, "GLO: CROW, CROW 2, CROW 3 before ABOUT");
    for (i = 0; i < 8u; i++) ok(knob[K_CW_OUT1 + i] == 0, "power-on: OFF");
    sw_val_text(K_CW_OUT1, v); ok(!strcmp(v, "OFF"), "OUT: OFF");
    knob[K_CW_IN1] = K_FEEDBACK + 1u; frame(); sw_val_text(K_CW_IN1, v); ok(!strcmp(v, "FDBK"), "IN: a setting's letters");
    knob[K_CW_IN1] = FD_THROW + 1u; frame(); sw_val_text(K_CW_IN1, v); ok(!strcmp(v, "THROW"), "IN: a key action");
    knob[K_CW_IN1] = 0;

    uh_crow = 1; sw_groove = 1; sw_restart = 1; run(2);
    ok(nsaid == 0, "crow there, all OFF: nothing sent");

    knob[K_CW_OUT1] = CW_KICK; knob[K_CW_OUT2] = CW_ROOT; knob[K_CW_OUT3] = CW_CLOCK; knob[K_CW_JF] = CI_STAB;
    knob[K_DR_BANK] = 1; knob[K_DR_DENS] = 16; knob[K_PATTERN] = 1; knob[K_MO_CHORDS] = MO_OFF;
    at = nsaid; run(4); sw_stab(50, 0.8f); run(0.1f); sw_stab(55, 0.8f); run(0.1f);
    ok(has(at, "crow.reset()") == 1, "one set: crow.reset() first");
    ok(has(at, "output[1].action=pulse(0.01,5)") == 1 && has(at, "output[3].action=pulse(0.01,5)") == 1, "the pulse outputs set up");
    ok(has(at, "output[2].volts=0\n") == 1, "ROOT starts at 0 V");
    ok(has(at, "input[1].mode('none')") == 1 && has(at, "ii.jf.mode(1)") == 1, "inputs none, JF's synth mode");
    ok(!has(at, "ii.wsyn"), "W/ OFF: nothing to W/");
    ok(has(at, "output[1]()") > 2, "KICK: a pulse at each kick");
    ok(has(at, "output[3]()") > 20, "CLOCK: a pulse each 16th");
    ok(has(at, "output[2].volts=0.167") == 1 && has(at, "output[2].volts=0.583") == 1, "ROOT: the stab's root, 1 V an octave from C3 (D3, G3)");
    ok(has(at, "ii.jf.play_note(") > 2, "JF: the stab's notes");
    {   const char *p = find(said + at, "ii.jf.play_note(");
        float a = 0, l = 0;
        ok(p && sscanf(p, "ii.jf.play_note(%f,%f)", &a, &l) == 2 && a > -4.0f && a < 5.0f && l > 0.0f && l <= 5.0f, "JF: pitch in volts, level 0-5 V");
    }

    {   /* CROW 3: the octave, JF's and W/'s each their own, from the next note, with no reset */
        static const int32_t N[3] = {48, 36, 67};       /* C3, C2, G4 */
        static const char *const JF[3] = {"ii.jf.play_note(1,4)", "ii.jf.play_note(0,4)", "ii.jf.play_note(2.583,4)"};
        static const char *const WS[3] = {"ii.wsyn.play_note(-2,4)", "ii.wsyn.play_note(-3,4)", "ii.wsyn.play_note(-0.417,4)"};
        ok(knob[K_CW_JFOCT] == 2 && knob[K_CW_WSOCT] == 2, "power-on: as played");
        sw_val_text(K_CW_JFOCT, v); ok(!strcmp(v, "0"), "it reads 0");
        sw_groove = 0; knob[K_CW_JF] = CI_BASS; knob[K_CW_WS] = CI_BASS; run(0.4f);
        at = nsaid; cw_bass(48, 0.8f); run(0.1f);
        ok(has(at, "ii.jf.play_note(0,4)") == 1 && has(at, "ii.wsyn.play_note(0,4)") == 1, "0: C3 at 0 V on both");
        knob[K_CW_JFOCT] = 3; knob[K_CW_WSOCT] = 0; frame(); run(0.1f);
        sw_val_text(K_CW_JFOCT, v); ok(!strcmp(v, "+1"), "JF OCTAVE +1"); sw_val_text(K_CW_WSOCT, v); ok(!strcmp(v, "-2"), "W/ OCTAVE -2");
        for (i = 0; i < 3u; i++) {
            at = nsaid; cw_bass((int)N[i], 0.8f); run(0.1f);
            ok(has(at, JF[i]) == 1, "JF: an octave up"); ok(has(at, WS[i]) == 1, "W/: two octaves down");
            ok(!has(at, "crow.reset()"), "the octave turned: no reset");
        }
        knob[K_CW_OUT4] = CW_BASS; run(0.3f); at = nsaid; cw_bass(60, 0.8f); run(0.1f);
        ok(has(at, "output[4].volts=1\n") == 1, "crow's own outputs stay as played");
        knob[K_CW_OUT4] = 0; knob[K_CW_WS] = 0; knob[K_CW_JF] = CI_STAB; knob[K_CW_JFOCT] = knob[K_CW_WSOCT] = 2; sw_groove = 1; sw_restart = 1; run(0.3f);
    }

    {   /* PAD: the pad's chord held on JF and W/, a voice a note; let go on a mute, on OFF, before a set-up */
        uint32_t held, n, m;
        sw_groove = 0; knob[K_CW_OUT1] = knob[K_CW_OUT2] = knob[K_CW_OUT3] = 0; knob[K_PD_LEVEL] = 0; knob[K_PD_NOTES] = 3; knob[K_PD_EVOLVE] = 0;
        knob[K_CW_JF] = CI_PAD; knob[K_CW_WS] = 0; at = nsaid; run(0.1f); sw_stab(48, 0.8f); run(0.15f);
        ok(has(at, "ii.jf.mode(1)") == 1 && !has(at, "play_voice("), "JF just on, a chord played: nothing to it for 0.3 s");
        run(0.15f); ok(has(at, "ii.jf.play_voice(") >= 3u && !has(at, ",0)\n"), "then the chord, held");
        knob[K_CW_JF] = 0; run(0.1f); sw_release(); run(24); knob[K_CW_JF] = CI_PAD; at = nsaid; run(0.5f);
        sw_val_text(K_CW_JF, v); ok(!strcmp(v, "PAD"), "JF: PAD");
        ok(E.pad.track == 1, "PAD LEVEL OFF: the pad's chord followed");
        at = nsaid; sw_stab(48, 0.8f); run(0.1f); held = has(at, "ii.jf.play_voice(");
        ok(held >= 3u && held <= 4u && has(at, ",3.5)") == held && has(at, "ii.jf.play_voice(1,") <= 1u, "a stab: each of the pad's notes held on a voice");
        ok(!has(at, "ii.jf.play_note("), "PAD: no plucked notes");
        at = nsaid; sw_stab(48, 0.8f); run(0.1f); ok(nsaid == at, "the same chord: held on, nothing sent");
        sw_stab(53, 0.8f); run(0.1f); n = has(at, ",0)\n"); m = has(at, ",3.5)\n");
        ok(m > 0 && n <= m && m <= held, "another chord: only the notes that change");
        { uint32_t c = 0; for (i = 0; i < 6u; i++) c += cx.pc[0][i] != 0; ok(c == (uint32_t)(E.pad.nwant < 4 ? E.pad.nwant : 4), "as many voices held as the pad has notes"); }
        at = nsaid; knob[K_CW_JFOCT] = 3; run(0.1f); ok(has(at, ",0)\n") + has(at, ",3.5)\n") >= held && !has(at, "crow.reset()"), "JF OCTAVE: the held chord moves, no reset");
        knob[K_PD_NOTES] = 0; run(0.1f); { uint32_t c = 0; for (i = 0; i < 6u; i++) c += cx.pc[0][i] != 0; ok(c == 1u, "PAD NOTES 1: one held"); }
        knob[K_PD_NOTES] = 3; run(0.1f);
        at = nsaid; mu_want |= MU_PAD; mu_on |= MU_PAD; run(0.1f); ok(has(at, ",0)\n") >= 3u && !has(at, ",3.5)"), "PAD muted: let go");
        mu_want &= ~MU_PAD; mu_on &= ~MU_PAD; run(0.1f); ok(cx.pc[0][0] || cx.pc[0][1] || cx.pc[0][2], "back: held again");
        at = nsaid; knob[K_CW_JF] = 0; run(0.2f);       /* (all OFF: let go, then nothing) */
        ok(has(at, ",0)\n") >= 3u && !has(at, "crow.reset()"), "OFF: every note let go");
        for (n = i = 0; i < 6u; i++) n += cx.pc[0][i] | cx.pc[1][i]; ok(!n, "none left held");
        at = nsaid; knob[K_CW_WS] = CI_PAD; run(0.3f); sw_stab(55, 0.8f); run(0.1f);
        ok(has(at, "ii.wsyn.ar_mode(0)") == 1 && has(at, "ii.wsyn.play_voice(") >= 3u && !has(at, "play_voice(5"), "W/ on PAD: gated, its four voices");
        for (i = 0; i < 12u; i++) { sw_stab(48 + (int)(i * 5u % 13u), 0.8f); run(0.05f); }
        for (n = i = 0; i < 6u; i++) n += cx.pc[1][i] != 0; ok(n == (uint32_t)(E.pad.nwant < 4 ? E.pad.nwant : 4), "many chords: none lost, none stuck");
        at = nsaid; knob[K_CW_OUT1] = CW_KICK; run(0.02f);
        {   const char *r = find(said + at, "crow.reset()"), *o = find(said + at, ",0)\n"); run(0.3f); ok(r && o && o < r, "another output set: let go before the reset"); }
        at = nsaid; uh_crow = 0; run(0.2f); uh_crow = 1; run(0.3f); ok(has(at, ",0)\n") >= 3u, "pulled out and back: the old notes let go");
        at = nsaid; knob[K_CW_WS] = CI_BASS; run(0.3f); ok(has(at, "ii.wsyn.ar_mode(1)") == 1, "back to BASS: plucked");
        at = nsaid; knob[K_CW_WS] = CI_PAD; run(0.2f); sw_release(); run(24); for (n = i = 0; i < 6u; i++) n += cx.pc[1][i]; ok(!n, "long after the last stab: let go");
        knob[K_CW_WS] = 0; knob[K_CW_JFOCT] = 2; knob[K_CW_OUT1] = CW_KICK; knob[K_CW_OUT2] = CW_ROOT; knob[K_CW_OUT3] = CW_CLOCK; knob[K_CW_JF] = CI_STAB; sw_groove = 1; sw_restart = 1; run(0.3f);
    }

    for (i = 0; i < 2u; i++) {                          /* W/ OFF to STAB: its mode sent, whatever else is set */
        knob[K_CW_OUT4] = i; knob[K_CW_WS] = 0; run(0.2f); at = nsaid; knob[K_CW_WS] = CI_STAB; run(0.2f);
        ok(has(at, "ii.wsyn.ar_mode(1)") == 1, "W/ OFF to STAB: set up");
    }
    knob[K_CW_OUT4] = 0; knob[K_CW_WS] = 0; run(0.2f);

    knob[K_CW_IN1] = K_FEEDBACK + 1u; run(0.2f);
    at = nsaid; hear("^^stream(1,2.5)\n\r"); run(0.1f);
    ok(knob[K_FEEDBACK] > 0 && sw_cc_knob[K_FEEDBACK] == 0, "IN 1 on FEEDBACK: 2.5 V taken");
    {   uint32_t f = knob[K_FEEDBACK];
        hear("^^stream(1,5)\n\r"); run(0.1f);
        ok(knob[K_FEEDBACK] > f, "IN 1: 5 V, higher");
    }
    knob[K_CW_IN2] = FD_THROW + 1u; knob[K_DR_THROW] = TH_STAB; run(0.2f);
    E.throw_armed = 0; hear("^^stream(2,1)\n\r"); run(0.05f); ok(!E.throw_armed, "IN 2 on THROW: 1 V, nothing");
    hear("^^stream(2,3)\n\r"); run(0.05f); ok(E.throw_armed != 0, "IN 2: past 2.5 V, thrown");

    uh_crow = 0; run(0.2f); at = nsaid; uh_crow = 1; run(0.5f);
    ok(has(at, "crow.reset()") == 1, "pulled out and back: set up again");

    for (i = 0; i < 8u; i++) knob[K_CW_OUT1 + i] = 0;
    run(0.2f); at = nsaid; run(2);
    ok(nsaid == at, "all OFF again: nothing more");

    printf("crow_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
