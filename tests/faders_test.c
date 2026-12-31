/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: FADERS' key actions (app_host.py; make test). A link can point at SPEED (every held line's, their intervals
 * kept), THROW, HOLD or REVERSE: on as the CC comes to 64, off as it falls below, once each way, however many values a
 * fader sends; the fixed CCs 20-22 as they were. SETS goes round to them, MIDI LEARN takes them, and they are kept past
 * every setting's key, so firmware 1.0 has such a link OFF. */
#include <stdio.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }
static void frames(int n) { while (n--) { fm1_ms += 17; app_frame(fm1_ms); } }
static void link(uint32_t slot, uint32_t cc, uint32_t tgt) { fd_cc[slot] = (uint8_t)cc; fd_tgt[slot] = (uint8_t)tgt; fd_shown = 99u; frames(1); }
static void cc(uint32_t c, uint32_t v) { mf_cc(c, v); frames(1); }
static void sets(int by) { fm1_in.enc_steps[4] = by; frames(1); fm1_in.enc_steps[4] = 0; frames(1); }
static int thrown(void) { return E.throw_armed != 0; }

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    uint32_t i;
    for (i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms);
    frames(200);
    sw_groove = 0; knob[K_DR_THROW] = TH_STAB; frames(2);

    link(20, 50, FD_HOLD);
    cc(50, 10); ok(!ln_held(), "HOLD: a fader low, nothing held");
    ln_hold_to(1u); cc(50, 20); ok(ln_held() == 1u, "HOLD: moved below the middle, a line held by its key stays");
    ln_hold_to(0);
    cc(50, 63); ok(!ln_held(), "HOLD: 63 is off");
    cc(50, 64); ok(ln_held() == 15u, "HOLD: at 64, all four");
    ln_hold_to(5u); cc(50, 90); ok(ln_held() == 5u, "HOLD: further up, nothing more (the keys' own lines stay)");
    cc(50, 63); ok(!ln_held(), "HOLD: below 64, let go");

    link(21, 51, FD_REVERSE);
    cc(51, 100); ok(sw_rev, "REVERSE: on"); cc(51, 127); ok(sw_rev, "REVERSE: stays on"); cc(51, 5); ok(!sw_rev, "REVERSE: off");

    link(22, 52, FD_THROW);
    E.throw_armed = 0; cc(52, 30); ok(!thrown(), "THROW: below the middle, none");
    cc(52, 70); ok(thrown(), "THROW: as it passes the middle");
    E.throw_armed = 0; cc(52, 80); cc(52, 127); ok(!thrown(), "THROW: the rest of the way up, no second one");
    cc(52, 10); ok(!thrown(), "THROW: none on the way down"); cc(52, 64); ok(thrown(), "THROW: up again, the next");
    E.throw_armed = 0; cc(20, 70); ok(thrown(), "the fixed CC 20 throws");
    E.throw_armed = 0; cc(20, 71); ok(thrown(), "and at every value of 64 and up, as in 1.0");
    E.throw_armed = 0;
    cc(21, 64); ok(ln_held() == 15u, "the fixed CC 21 holds"); cc(21, 0); ok(!ln_held(), "and lets go");
    cc(22, 64); ok(sw_rev, "the fixed CC 22 reverses"); cc(22, 0); ok(!sw_rev, "and back");

    link(23, 53, FD_SPEED); knob[K_CHARACTER] = DC_TAPE; frames(2);
    cc(53, 127); frames(2); ok(ln_all == SPEED_1 && !ln_held(), "SPEED, nothing held: nothing, and nothing caught");
    ln_hold_to(3u); frames(2); ln_speed[1] = SPEED_1 + 1u; frames(1);
    ok(ln_st(0) == 0 && ln_st(1) == 5, "A at its pitch, B a fourth up");
    cc(53, 64); ok(ln_st(0) == 0 && ln_st(1) == 5, "SPEED's middle: their own pitch");
    cc(53, 74); ok(ln_st(0) == 5 && ln_st(1) == 10, "SPEED up a step: both, the interval kept");
    cc(53, 0); ok(ln_st(0) == -24 && ln_st(1) == -19, "SPEED's bottom: two octaves down, the interval kept");
    cc(53, 127); ok(ln_st(0) == 24 && ln_st(1) == 24, "SPEED's top: +24, no line past it");
    cc(53, 64); ok(ln_st(0) == 0 && ln_st(1) == 5, "and back: the interval still there");
    knob[K_CHARACTER] = DC_DIGITAL; frames(2); cc(53, 0); ok(ln_all == SPEED_1, "DIGITAL: no speed");
    knob[K_CHARACTER] = DC_TAPE; ln_hold_to(0); frames(2); ok(ln_all == SPEED_1, "let go: back to 0");

    sw_page = PG_FADERS; knob[K_FD_SLOT] = 25; link(25, 0xFF, K_FEEDBACK); frames(2);
    {   /* SETS goes round: left of FEEDBACK the four, then the last setting; no empty place either way */
        char v[16]; uint32_t n = 0, bad = 0;
        static const char *const W[4] = {"REV", "HOLD", "THROW", "SPEED"};
        for (i = 0; i < 4u; i++) { sets(-1); sw_val_text(K_FD_TGT, v); ok(!strcmp(v, W[i]) && fd_tgt[25] == FD_REVERSE - i, W[i]); }
        sets(-1); ok(fd_tgt[25] < K_FD_SLOT && !sw_spare(fd_tgt[25]), "then the last setting");
        sets(1); ok(fd_tgt[25] == FD_SPEED, "right again: SPEED");
        do { sets(1); n++; bad += fd_tgt[25] < K_FD_SLOT && sw_spare(fd_tgt[25]); } while (fd_tgt[25] != FD_SPEED && n < 300u);
        ok(!bad && n > 100u && n < 300u, "right all the way round: every target, no empty place");
    }
    link(25, 60, FD_REVERSE); frames(3);
    ok(REC.b_sel < 4u && !strcmp(REC.b_line[REC.b_sel], "60 REV"), "the label's list names it");
    /* MIDI LEARN with SETS just turned: the CC to what SETS says */
    knob[K_FD_SLOT] = 26; link(26, 0xFF, FD_HOLD); sw_turned = K_FD_TGT + 1u;
    fm1_in.buttons |= 1u << SW_BTN_SAVE; cc(40, 1); fm1_in.buttons &= ~(1u << SW_BTN_SAVE);
    ok(fd_cc[8] == 40u && fd_tgt[8] == FD_HOLD, "MIDI LEARN: CC 40's own slot, now HOLD");

    {   /* ABOUT has no settings: a fader moved there draws no dials (it showed four past the end of the list) */
        sw_page = PG_ABOUT; link(27, 61, K_FEEDBACK); frames(3); cc(61, 90); frames(2);
        ok(knob[K_FEEDBACK] && sw_turned == K_FEEDBACK + 1u, "ABOUT: the fader still sets its setting"); ok(!REC.knobs_on, "ABOUT: and no dials are drawn over it");
    }
    {   /* kept: past every setting's key */
        static uint8_t im[PR_LEN]; uint16_t key[K_FD_SLOT];
        pr_keys(key); pr_links(im, key);
        for (i = 0; i < K_FD_SLOT; i++) if (key[i] >= PR_ACT) break;
        ok(i == K_FD_SLOT, "every setting's key is below the actions'");
        for (i = 0; i < FD_ACTS; i++) ok(pr_knob_of(key, PR_ACT + i) == K_COUNT, "a key lookup (all 1.0 has) finds no setting: OFF there");
        ok(im[16 + 20] == 50u && pr_r16(im + 48 + 40) == 0x2002u && pr_r16(im + 48 + 42) == 0x2003u && pr_r16(im + 48 + 44) == 0x2001u && pr_r16(im + 48 + 46) == 0x2000u, "HOLD, REVERSE, THROW, SPEED as written: fixed numbers");
    }
    printf("faders_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
