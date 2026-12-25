/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the look kept at power-off, and read by the other side (one flash, both builds; build/look.nor).
 * look_test FILE PRESSES WANT: power on, the look WANT (0 NIGHT, 1 DAY, 2 .. the vinyls and MOSAIC); then SAVE + GLO PRESSES times. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
static uint8_t nor[0x100000];
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { memset(nor + o, 0xFF, 4096); return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { while (n--) nor[o++] &= *p++; return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = nor[o + i]; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static void frames(int n) { while (n--) { fm1_ms += 17; app_frame(fm1_ms); } }
int main(int argc, char **argv)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    FILE *f = fopen(argv[1], "rb"); int n = atoi(argv[2]), want = atoi(argv[3]), got;
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    memset(nor, 0xFF, sizeof nor); if (f) { fread(nor, 1, sizeof nor, f); fclose(f); }
    fm1_ms = 1000; app_boot_settings(); app_boot_storage(); app_boot_state(); frames(200);
    got = sw_day ? 1 : sw_vinyl ? 1 + sw_vinyl : 0;
    printf("%s: power-on: look %d%s; PRESET LOAD %d, PAGE TIME %d\n", argv[0], got, got == want ? "" : "  FAIL", knob[K_PR_MODE], sw_ptime);
    while (n--) { fm1_in.buttons |= 1u << SW_BTN_SAVE; fm1_in.pressed |= 1u << SW_BTN_SAVE; frames(2); fm1_in.buttons |= 1u << SW_BTN_LOOK; fm1_in.pressed |= 1u << SW_BTN_LOOK; frames(3); fm1_in.buttons = 0; fm1_in.released |= 1u << SW_BTN_SAVE | 1u << SW_BTN_LOOK; frames(3); }
    frames(200);
    if (argc > 4) { uint8_t *im = cv_work(); if (pr_read(PR_MAIN, im)) { pr_seal(im); pr_write(im); } }   /* (as a save does: the look into the header) */
    f = fopen(argv[1], "wb"); fwrite(nor, 1, sizeof nor, f); fclose(f);
    return got != want;
}
