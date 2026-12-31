/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax's B side (WAX_B=1): what PRESETS says when a preset is loaded, saved, waits or is refused: the box flashes, the
 * foot says it whole, on the screen's words. On a chip in memory. With a directory given, the screens as PPMs there. */
#include <stdio.h>
#include <sys/mman.h>
static uint8_t nor[0x100000];
static int dead;                                        /* the chip refuses a write */
static uint16_t fb[240 * 240];
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { if (!dead) memset(nor + o, 0xFF, 4096); return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n && !dead; i++) nor[o + i] &= p[i]; return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { memcpy(p, nor + o, n); return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t j = 0; j < h; j++) memcpy(fb + (y + j) * 240 + x, p + j * w, w * 2); }
typedef struct { int x, y, w; char s[24]; } word_t;
static word_t W[200]; static int nw, fresh, fails, checks;
static void say(int x, int y, int w, int h, const char *s) { if (fresh) fresh = nw = 0; if (s && nw < 200 && w > 0) { W[nw].x = x; W[nw].y = y; W[nw].w = w; str_cpy(W[nw++].s, s, 24); } }
static const char *dir;
static void ok(int c, const char *what)
{
    checks++;
    if (c) return;
    fails++; printf("FAIL  %s; the screen:", what);
    for (int i = 0; i < nw; i++) printf(" [%s]", W[i].s);
    printf("\n");
}
static void frames(uint32_t n) { static int32_t out[2 * BLOCK]; while (n--) { fresh = 1; app_frame(fm1_ms); for (int i = 0; i < 22; i++) app_audio_block(out, BLOCK, 0); } }
static void turn(uint32_t kn, int by) { fm1_in.enc_steps[kn + 1u] += by; frames(4); }
static void play(void) { fm1_in.buttons |= 1u << SW_BTN_PLAY; fm1_in.pressed |= 1u << SW_BTN_PLAY; frames(3); fm1_in.buttons &= ~(1u << SW_BTN_PLAY); fm1_in.released |= 1u << SW_BTN_PLAY; frames(3); }
static int has(const char *s) { for (int i = 0; i < nw; i++) if (!strcmp(W[i].s, s)) return 1; return 0; }
static int whole(void) { for (int i = 0; i < nw; i++) if (W[i].x < 0 || W[i].x + W[i].w > 120) return 0; return 1; }
static int lit(int box) { return fb[(2 * 23) * 240 + 2 * (15 + 30 * box)] == wb_c[WB_INK]; }   /* (its box's inside, over the word) */
static int blinks(int box) { int n = 0, was = lit(box); for (int i = 0; i < 70; i++) { frames(1); n += lit(box) != was; was = lit(box); } return n; }
static void slot(int s) { sw_page = PG_PRESETS; turn(1, -30); turn(1, s); frames(100); }
static void shot(const char *n)
{
    char p[200]; FILE *f;
    if (!dir) return;
    sprintf(p, "%s/pr-%s.ppm", dir, n); f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) { unsigned c = swap16(fb[i]); fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
int main(int argc, char **argv)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    dir = argc > 1 ? argv[1] : 0;
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    memset(nor, 0xFF, sizeof nor); wb_say = say;
    fm1_ms = 1000; app_boot_settings(); app_boot_storage(); app_boot_state(); frames(1000);
    slot(2); shot("rest"); ok(whole(), "at rest");
    turn(2, -1); ok(has("NOTHING TO COMPARE") && whole(), "COMPARE with nothing loaded"); shot("nocmp"); frames(100);
    /* saved */
    turn(3, 1); ok(has("AGAIN: SAVE IN 3") && whole(), "SAVE once: how to go on"); shot("sure"); ok(lit(2) && blinks(2) == 0, "asking: steady"); frames(60); ok(!has("AGAIN: SAVE IN 3"), "1.5 s: gone");
    turn(3, 1); frames(20); turn(3, 1); ok(has("SAVED IN 3") && whole(), "saved: the foot"); shot("saved"); ok(blinks(2) >= 5, "saved: its box flashes"); frames(60); ok(!has("SAVED IN 3") && has("3 USED") && has("LOADED"), "then the list again, 3 marked as the one loaded");
    turn(3, 1); ok(has("AGAIN: REPLACE 3") && whole(), "one there: replaced"); frames(100);
    /* loaded, compared, an empty one, a built-in one */
    turn(2, 1); ok(has("LOADED 3") && whole(), "loaded: the foot"); shot("loaded"); frames(8); shot("loaded-off"); ok(blinks(1) >= 4, "loaded: its box flashes"); frames(100);
    knob[K_FEEDBACK] = 30; frames(5); turn(2, -1); ok(has("AS SAVED"), "COMPARE: as saved"); frames(20); turn(2, -1); ok(has("YOUR EDITS"), "and yours"); frames(100);
    slot(5); turn(2, 1); ok(has("EMPTY: INIT") && whole(), "an empty slot"); frames(100);
    for (uint32_t k = 0; k < sizeof SOUNDS / sizeof *SOUNDS; k++) {
        char s[24] = "LOADED A "; s[7] = (char)('A' + k); str_cpy(s + 9, SOUNDS[k].name, 10);
        slot(PR_SLOTS + (int)k); turn(2, 1); ok(has(s) && whole(), s);
    }
    shot("sound"); frames(100); turn(3, 1); ok(has("LOCKED: SAVE IN 1-7") && whole(), "SAVE on a built-in sound"); shot("locked"); frames(100);
    /* playing: the save waits, and says so until it is in; then says that, on another page too */
    knob[K_PATTERN] = PAT_SKANK; play(); frames(100); ok(sw_groove, "playing");
    slot(1); turn(3, 1); frames(20); turn(3, 1); ok(has("SAVES ON STOP") && whole(), "saved while playing: it waits"); shot("later"); frames(120); ok(has("2 SAVES ON STOP") && whole(), "and keeps saying so"); shot("waiting");
    play(); frames(110); ok(has("SAVED IN 2") && whole(), "stopped: in"); frames(100); ok(!has("2 SAVES ON STOP"), "nothing waits");
    play(); frames(50); turn(3, 1); frames(20); turn(3, 1); frames(10); sw_page = PG_CHORD; play(); frames(110); ok(has("SAVED 2") && whole(), "the same with CHORD on the screen"); shot("away"); frames(100); ok(!has("SAVED 2"), "1.5 s, gone");
    /* on the bar line, a slow one */
    knob[K_PR_MODE] = PX_BAR; play(); frames(30); slot(2);
    { int i; for (i = 0; i < 400 && px_left() < 30000u; i++) frames(1); turn(2, 1); ok(px_wait && has("LOADS ON THE BAR") && whole(), "LOAD, playing: on the bar"); shot("atbar");
      for (i = 0; i < 600 && px_wait; i++) { frames(1); if (px_wait && !has("LOADS ON THE BAR")) break; } ok(!px_wait && has("LOADED 3"), "said until the bar, then loaded"); }
    /* the others that ask or tell: CLEAR on LOOP and BASS, UNDO, INIT, DICE */
    knob[K_PR_MODE] = PX_CUT; for (int i = 0; i < 4; i++) lp_root[4 * i] = 48;
    sw_page = PG_LOOP; frames(100); { const int n = (int)(K_LP_CLEAR - PG_LOOP * 4u) + 1; turn((uint32_t)n, 1); ok(has("SURE?") && whole(), "LOOP's CLEAR asks"); shot("clear1"); frames(20); turn((uint32_t)n, 1); ok(!lp_count() && has("EMPTY") && whole(), "and says it is done"); shot("clear2"); }
    frames(100); un_swap(); un_shown = fm1_ms; frames(4); ok(lp_count() && has("UNDO") && whole(), "UNDO"); shot("undo"); frames(100);
    sw_page = PG_BASS; bt_note[0] = 12; frames(100); knob[K_BS_MODE] = BM_STEPS + 1u; frames(4); shot("bclear1"); frames(20); knob[K_BS_MODE] = BM_STEPS + 1u; frames(4); shot("bclear2"); frames(100);
    un_init(); frames(4); ok(has("INIT"), "INIT"); shot("init"); frames(100);
    /* the chip refuses (last: it leaves the sector blank) */
    play(); frames(100);
    /* another firmware's data where the lanes, CROW and RESUME are kept: asked for once the preset is in */
    pr2_whose = "REEL"; knob[K_CW_OUT1] = CW_KICK; frames(130); slot(3); turn(3, 1); frames(20); turn(3, 1); ok(has("SAVED IN 4") && whole(), "the preset is in"); { int i; for (i = 0; i < 150 && !has("REPLACE REEL'S 1-4?"); i++) frames(1); } ok(has("REPLACE REEL'S 1-4?") && whole(), "then: Reel's?"); shot("alien");
    pr2_whose = "ANOTHER"; pr_msg = PM_NONE; frames(4); pr_msg = PM_ALIEN; pr_msg_ms = fm1_ms; frames(4); ok(has("REPLACE ANOTHER'S?") && whole(), "  or another's"); turn(3, 1); ok(has("ALL KEPT NOW") && whole() && !pr2_whose, "SAVE again: yes"); shot("ours"); frames(130);
    pr2_whose = "REEL"; sw_page = PG_CROW; frames(4); knob[K_CW_OUT1] = CW_BAR; { int i; for (i = 0; i < 150 && !has("SETTINGS NOT KEPT") && !has("NOT KEPT"); i++) frames(1); } ok(has("NOT KEPT") && whole(), "on CROW: not kept"); shot("unkept"); pr2_whose = 0; knob[K_CW_OUT1] = 0; frames(130);
    slot(3); dead = 1; turn(3, 1); frames(20); turn(3, 1); ok(has("NOT SAVED: FAILED") && whole(), "a save the chip refused"); shot("failed"); dead = 0; frames(100);
    printf("B side presets: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
