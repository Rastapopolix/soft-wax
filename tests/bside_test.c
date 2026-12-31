/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax's B side (WAX_B=1, app/bside.c): every page, card and setup page drawn, on Tessera's grid; STEPS turns the record
 * to its place. With a directory given, the screens as PPMs there. */
#include <stdio.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
static uint16_t fb[240 * 240];
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t j = 0; j < h; j++) memcpy(fb + (y + j) * 240 + x, p + j * w, w * 2); }
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)
__attribute__((noinline)) static void frame1(void) { app_frame(fm1_ms); }
__attribute__((noinline)) static void run(uint32_t ms)
{
    static int32_t out[2 * BLOCK]; static float owed;
    for (uint32_t end = fm1_ms + ms; (int32_t)(end - fm1_ms) > 0;) {
        fm1_ms += 16; sw_cpu_q8 = sw_cpu_peak_q8 = 100u; frame1();
        for (owed += 16.0f * 44.1f; owed >= (float)BLOCK; owed -= (float)BLOCK) app_audio_block(out, BLOCK, 0);
    }
}
__attribute__((noinline)) static void press(uint32_t b, uint32_t ms) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; run(ms); fm1_in.buttons &= ~(1u << b); fm1_in.released |= 1u << b; run(48); }
__attribute__((noinline)) static void turn(uint32_t i, int by) { fm1_in.enc_steps[i + 2u] += by; run(48); }
static const char *dir;
static int cells(void) { int n = 0; for (int y = 0; y < 240; y += 2) for (int x = 0; x < 240; x += 2) n += fb[y * 240 + x] != fb[y * 240 + x + 1] || fb[y * 240 + x] != fb[(y + 1) * 240 + x] || fb[y * 240 + x] != fb[(y + 1) * 240 + x + 1]; return n; }
static int inked(void) { int n = 0; const uint16_t bg = wb_c[WB_BG]; for (int i = 0; i < 240 * 240; i++) n += fb[i] != bg; return n; }
__attribute__((noinline)) static void shot(const char *n)
{
    char p[200]; FILE *f;
    if (!dir) return;
    sprintf(p, "%s/%s.ppm", dir, n); f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) { unsigned c = swap16(fb[i]); fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
int main(int argc, char **argv)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    static uint16_t was[240 * 240];
    dir = argc > 1 ? argv[1] : 0;
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0;
    for (int i = 0; i < 9; i++) { static const uint16_t AT[9] = {100, 350, 600, 900, 1240, 1500, 1580, 1900, 2200}; static uint32_t was_ms; char n[9]; run(AT[i] - was_ms); was_ms = AT[i]; sprintf(n, "boot%d", i); shot(n); CHECK(!cells() || i > 4, "the power-on at %u ms: every cell whole", AT[i]); }
    { int a = 0, b = 0; for (int i = 0; i < 256; i++) a += REC.groove[0][i] > 80u, b += REC.groove[3][i] > 30u; CHECK(a > 170 && b > 120, "it cut the lines (%d, %d)", a, b); }
    run(300); shot("after"); run(12000);
    shot("rest"); CHECK(!cells() && inked() > 3000, "at rest: drawn, every cell whole (%d broken)", cells());
    knob[K_PATTERN] = PAT_SKANK; press(SW_BTN_PLAY, 60); run(9000); shot("play");
    { int g = 0; for (int l = 0; l < 4; l++) for (int i = 0; i < 256; i++) g += REC.groove[l][i] >= 88u; CHECK(g > 20, "the echoes are cut into the grooves (%d)", g); }
    fm1_in.notes = 0; knob[K_LON_C] = 0; run(3000); shot("muted"); knob[K_LON_C] = 1; CHECK(!cells(), "playing: every cell whole");
    turn(0, 4); shot("dub"); CHECK(REC.k_mark == 1 && wb_page == PG_DUB && !wb_is_picture(&REC) && !cells(), "KNOB 1 turned on DUB: the record stays"); turn(1, -14); run(200); shot("dubdark"); CHECK(!cells(), "ECUT down");
    sw_page = PG_DELAY; turn(1, 2); run(300); shot("echo"); CHECK(wb_page == PG_DELAY && wb_is_picture(&REC) && !cells(), "ECHO's picture"); turn(1, -2); run(100); sw_page = PG_LINES; turn(2, -1); run(700); shot("lines"); CHECK(wb_page == PG_LINES && !wb_is_picture(&REC) && !cells(), "LINES keeps the record"); turn(2, 1); run(100);
    knob[K_BS_LEVEL] = 14; sw_page = PG_BASS; run(3000); turn(3, 1); turn(3, -1); run(900); shot("bass"); CHECK(wb_page == PG_BASS && REC.bass_on && !cells(), "BASS's picture"); knob[K_BS_LEVEL] = 0; run(100); shot("bassoff");
    sw_page = PG_MIXER; turn(1, 1); shot("turned"); CHECK(!cells(), "any other page's knob: on the label"); sw_page = PG_DUB; run(9000);
    for (int v = 1; v < 5; v++) { sw_vinyl = (uint8_t)v; run(100); char n[9]; sprintf(n, "look%d", v); shot(n); }
    { int a = 0; for (int i = 0; i < 240 * 240; i++) for (int l = 0; l < 4; l++) a |= (fb[i] == wb_c[WB_LINE + l]) << l; CHECK(a == 15, "MOSAIC: the four lines each in their ink (%d)", a); }
    sw_vinyl = 0; sw_day = 1; sw_theme(); run(100); shot("day"); sw_day = 0; sw_theme();
    /* STEPS: the record turns to the place */
    knob[K_PATTERN] = PAT_LOOP; knob[K_LP_BARS] = 0;
    { static const uint8_t L[6][3] = {{0, 48, 3}, {3, 48, 2}, {6, 48, 3}, {8, 53, 3}, {11, 53, 2}, {14, 55, 2}}; for (int i = 0; i < 16; i++) lp_root[i] = 0; for (int i = 0; i < 6; i++) { lp_root[L[i][0]] = L[i][1]; lp_len[L[i][0]] = L[i][2]; lp_vel[L[i][0]] = 24; } }
    press(SW_BTN_PLAY, 60); sw_page = PG_STEPS; knob[K_ST_STEP] = 0; run(1200); shot("steps0"); memcpy(was, fb, sizeof fb);
    CHECK(REC.view == 0 && !cells(), "STEPS at 1:1");
    turn(0, 3); run(300); shot("steps3"); CHECK(REC.view == 3 * 4096 && memcmp(was, fb, sizeof fb), "PLACE turned: the record with it");
    turn(1, 2); shot("stepsroot"); turn(0, 5); run(300); shot("steps8");
    /* SAVE + OCT+: the picture turns with the record, as printed at 1:1; and while it plays */
    { int bad[2] = {0, 0}, n = 0, k, x, y; static uint16_t two[2][240 * 240]; sw_mark = 1;
      for (k = 0; k < 2; k++) { knob[K_ST_STEP] = 4 * k; run(300); shot(k ? "mark4" : "mark0"); if (REC.view != k * 16384) bad[k] += 9999;
        for (y = 0; y < 82; y++) for (x = 0; x < 82; x++) { const int u = 2 * x - 81, w = 2 * y - 81, tx = k ? y : x, ty = k ? 81 - x : y; if (u * u + w * w > 70 * 70) continue;      /* (a quarter on: its top is at the right) */
            { const int ink = MARK_LABEL[ty * 11 + (tx >> 3)] >> (tx & 7) & 1; n += ink; bad[k] += fb[(79 + y) * 240 + 79 + x] != wb_c[ink ? WB_BG : WB_INK]; } } }
      CHECK(!bad[0] && n > 1000, "the oxherder at 1:1: as printed (%d dots, %d wrong)", n, bad[0]); CHECK(bad[1] < 40, "  four places on: a quarter turn (%d wrong)", bad[1]);
      sw_page = PG_MIXER; press(SW_BTN_PLAY, 60); run(2000); memcpy(two[0], fb, sizeof fb); shot("markplay"); run(130); shot("markplay2"); run(130); shot("markplay3"); run(300); memcpy(two[1], fb, sizeof fb); for (n = 0, y = 90; y < 150; y++) for (x = 90; x < 150; x++) n += two[0][y * 240 + x] != two[1][y * 240 + x]; CHECK(n > 200, "  and it goes round while it plays (%d)", n);
      sw_mark = 0; run(700); memcpy(two[0], fb, sizeof fb); run(300); for (n = 0, y = 98; y < 142; y++) for (x = 88; x < 152; x++) if ((x - 120) * (x - 120) + (y - 120) * (y - 120) < 800) n += two[0][y * 240 + x] != fb[y * 240 + x]; CHECK(!n, "  the chord and the tempo stand still (%d)", n); press(SW_BTN_PLAY, 60); run(6000); sw_page = PG_STEPS; }
    sw_page = PG_BSTEPS; knob[K_BT_STEP] = 0; bt_note[0] = 12; bt_len[0] = 4; run(800); shot("bstep");
    press(SW_BTN_PLAY, 60);
    /* every page, at rest and with a knob turned; the setup pages; a button's list; the cards */
    for (uint32_t p = 0; p <= K_COUNT / 4u; p++) {
        char n[16];
        sw_page = p; sw_turned = 0; sw_turned_ms = 0; run(200); CHECK(!cells(), "page %u: every cell whole", p);
        if (p != PG_ABOUT) turn(1, 1); sprintf(n, "p%02u", p); shot(n); CHECK(inked() > 1500, "page %u drawn", p);
    }
    sw_page = PG_DUB; run(200); fm1_in.buttons |= 1u << 2u; fm1_in.pressed |= 1u << 2u; run(500); shot("list"); CHECK(REC.b_inv && !cells(), "a page button held: its pages"); fm1_in.buttons = 0; run(100);
    sw_page = PG_DUB; run(100); fm1_in.buttons |= 1u << SW_BTN_OCTUP; fm1_in.enc_steps[2] += 1; run(200); shot("help"); CHECK(REC.help && !cells(), "OCT+ and a knob: its card"); fm1_in.buttons = 0; run(100);
    pb_help = 0; sw_page = PG_ABOUT; sw_turned = 0; sw_turned_ms = 0; run(300); shot("about"); ab_view = 1; run(100); shot("code"); ab_view = -1; run(100); shot("mark"); ab_view = 4; run(100); shot("ox"); ab_view = 0;
    uh.on = 1; ab_view = 0; ab_usb = 1; ab_top = 0; memcpy(uh_d[0].name, "EP-40 RIDDIM", 13); uh_d[0].addr = 1; uh_dg.root = UH_R_HUB; uh_dg.root_cls = 9; uh_dg.ports[0] = uh_dg.nbr[0] = 4; for (int i = 0; i < 4; i++) { uh_dg.res[0][i] = i ? UH_R_EMPTY : UH_R_MIDI; uh_dg.st[0][i] = 0x103; }
    run(300); shot("about-usb"); CHECK(!strcmp(REC.h_line[0], "1 EP-40 RIDDIM") && !cells(), "ABOUT, the host on: the device, the scan"); ab_top = 5; run(100); shot("about-usb2"); uh.on = 0; uh_d[0].addr = 0; memset(&uh_dg, 0, sizeof uh_dg); run(100); CHECK(!ab_usb && REC.help == 1u, "the host off: the words");
    { char v[16]; wb_fit(v, "AUTO 74", 5, 0); CHECK(!strcmp(v, "AUT74"), "a number is never cut (%s)", v); wb_fit(v, "1.4 KHZ", 5, 0); CHECK(!strcmp(v, "1.4K"), "1.4 KHZ: %s", v); wb_fit(v, "61.8%", 4, 0); CHECK(!strcmp(v, "62%"), "61.8%%: %s", v); wb_fit(v, "99.8%", 4, 0); CHECK(!strcmp(v, "100%"), "99.8%%: %s", v); wb_fit(v, "400 HZ", 4, 0); CHECK(!strcmp(v, "400"), "400 HZ: %s", v); wb_fit(v, "256 MS", 4, 0); CHECK(!strcmp(v, ".26S"), "256 MS: %s", v); wb_fit(v, "BASS DENSITY", 11, 1); CHECK(!strcmp(v, "BASS DENSTY"), "a name keeps its space (%s)", v); }
    printf("bside_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
