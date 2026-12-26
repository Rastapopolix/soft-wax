/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: a line's longest echo is the same in every build, so a preset's halved at the same tempo on both sides (run
 * with WAX_B=1 and without). The FM-1's own memory is checked by build.yml ("The echo's memory"). */
#include <stdio.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL  %s\n", what); } }
static uint32_t fold_at(uint32_t bpm)                   /* line A on 1/2, at bpm: halved how many times */
{
    static int32_t out[2 * BLOCK];
    knob[K_TEMPO] = (uint8_t)(bpm - 40u);
    for (int i = 0; i < 90; i++) { app_frame(fm1_ms); for (int j = 0; j < 22; j++) app_audio_block(out, BLOCK, 0); }
    return ln_fold[0];
}
int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    uint32_t half = 0;
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0;
    ok(E.delay.pool_n == 91200, "the lines share POOL_FM1");
    for (uint32_t i = 0; i < DIVS; i++) if (DIV16[i] == 8.0f) half = i;
    (void)fold_at(110);                                 /* (settled: the power-on sets the tempo first) */
    ln_sync[0] = LS_TEMPO; ln_div[0] = (uint8_t)half; ln_mode = 99u;
    ok(fold_at(120) == 0, "a half note at 120 BPM: whole"); ok(fold_at(117) == 0, "at 117: whole"); ok(fold_at(114) == 1, "at 114: halved once");
    printf("echo_len_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
