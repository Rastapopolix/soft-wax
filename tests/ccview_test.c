/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: what a CC moves, shown (app_host.py; make test). A CC (a faderbank's, FADERS' links or the fixed map) that
 * moves a setting on another page: for a moment the corners show that setting's page, it marked, its whole name at the
 * foot, as CHORD and ENGINE always did; then the page again. A knob of the page turned after it: the page's own.
 * Not on FADERS (its IN shows the CC). Theo 2026-12-23 (a 16n). */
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
static int shows(const char *label, uint32_t mark) { return !strcmp(REC.k_label[mark - 1u], label) && REC.k_mark == mark; }

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms);
    frames(200);
    sw_page = PG_GROOVE; frames(4);
    sw_cc_knob[K_RESO] = 100u + 1u; frames(2);          /* (as the audio leaves a CC for the main loop) */
    ok(REC.knobs_on && shows(sw_knob_short(K_RESO), (uint32_t)(K_RESO - K_CUTOFF) + 1u), "a CC moved RESO (FILTER's): FILTER's four in the corners, RESO marked");
    ok(!strcmp(REC.k_tabs[1], sw_knob_name(K_RESO)), "its whole name at the foot");
    ok(sw_page == PG_GROOVE, "the page stays GROOVE");
    frames(200);
    ok(!REC.knobs_on, "a moment later: the page again");
    sw_cc_knob[K_REVERB] = 64u + 1u; frames(2); ok(shows(sw_knob_short(K_REVERB), 1u), "another CC: its page (SPACE)");
    fm1_in.enc_steps[2] = 1; frames(3); fm1_in.enc_steps[2] = 0; frames(2);
    ok(REC.k_mark == 1u && !strcmp(REC.k_label[0], sw_knob_short(K_TEMPO)), "a knob of the page turned: the page's own corners");
    sw_page = PG_FADERS; frames(200);
    sw_cc_knob[K_RESO] = 30u + 1u; frames(2);
    ok(!strcmp(REC.k_label[0], sw_knob_short(K_FD_SLOT)), "on FADERS: its own corners stay (IN shows the CC)");
    sw_page = PG_FILTER; frames(200);
    sw_cc_knob[K_RESO] = 40u + 1u; frames(2); ok(shows(sw_knob_short(K_RESO), 2u), "on the setting's own page: as a turn of it");
    printf("ccview_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
