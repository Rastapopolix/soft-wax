/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the two cores' shares of the voices (app_host.py; make test). sw_share is the best there is, whatever a voice and the
 * rest cost; and with a thread as CPU1, every share sounds as one core alone does (the voices added up in another order
 * round differently, and the echoes keep it: -55 dB of the loudest at most, the same as half each gave). */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define BLOCKS 8000
static void *cpu1(void *x) { audio_worker_loop(); return 0; }
static uint32_t most(uint32_t n, uint32_t k, uint32_t v, uint32_t s) { const uint32_t a = (n - k) * v, b = k * v + s; return a > b ? a : b; }
static void render(int32_t *out, int two, uint32_t *seen)  /* six engines, stabs over their tails, the pad */
{
    static const uint32_t SIDE[6] = {0, 700, 2100, 3900, 6100, 20000};
    pthread_t t;
    if (two) pthread_create(&t, 0, cpu1, 0);
    audio_worker_online = two;
    for (uint32_t b = 0; b < BLOCKS; b++) {
        if (b % 1300u == 0u) E.chord.p.engine = (int)(b / 1300u % 6u);
        if (b % 260u == 0u) sw_stab(48 + (int)(b / 260u % 5u), 0.85f);
        sw_voice_t = b < 200u ? 0u : 1000u; sw_side_t = SIDE[b / 37u % 6u];
        app_audio_block(out + 2 * BLOCK * b, BLOCK, 0);
        if (two) { seen[0] += sw_cores == 2u; for (uint32_t i = 0; i < 10u; i++) if (sw_which1 >> i & 1u) seen[1 + i]++; }
    }
}
int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    const uint32_t len = 2u * BLOCKS * 2u * BLOCK * 4u + 64u;
    int32_t *o = mmap(0, len, 3, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    uint32_t *seen = (uint32_t *)(o + 2u * BLOCKS * 2u * BLOCK), i;
    int worst = 0, loud = 0, st;
    for (i = 0; i < 3u; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    for (uint32_t n = 0; n <= 10u; n++) for (uint32_t v = 90; v < 3000u; v += 97u) for (uint32_t s = 0; s < 30000u; s += 331u) {
        uint32_t k = sw_share(n, v, s), best = 0xFFFFFFFFu;
        for (i = 0; i <= n; i++) if (most(n, i, v, s) < best) best = most(n, i, v, s);
        if (k > n || most(n, k, v, s) != best) { CHECK(0, "share: %u voices of %u, side %u: %u there", n, v, s, k); n = 99; v = 9999; break; }
    }
    CHECK(sw_share(6, 0, 0) == 3u, "not timed yet: half each");
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); app_frame(fm1_ms);
    E.chord.p.type = CH_M11; E.chord.p.choke = 0; E.chord.p.r = 1.0f; E.chord.p.s = 0.8f; E.pad.level = 0.6f;
    for (int two = 0; two < 2; two++) {
        const int pid = fork();
        if (!pid) { render(o + (uint32_t)two * BLOCKS * 2u * BLOCK, two, seen); _exit(0); }
        waitpid(pid, &st, 0); CHECK(st == 0, "%d cores: ended", two + 1);
    }
    for (i = 0; i < BLOCKS * 2u * BLOCK; i++) {
        const int a = o[i], d = a - o[i + BLOCKS * 2u * BLOCK];
        if ((a < 0 ? -a : a) > loud) loud = a < 0 ? -a : a;
        if ((d < 0 ? -d : d) > worst) worst = d < 0 ? -d : d;
    }
    { uint32_t n = 0; for (i = 1; i <= 10u; i++) n += seen[i] != 0; CHECK(n >= 5u, "only %u voices ever on the other core", n); }
    CHECK(seen[0] == BLOCKS, "two cores in %u of %u blocks", seen[0], BLOCKS);
    CHECK(loud > 2000 && worst <= 64, "one core and two: %d apart (loudest %d)", worst, loud);
    printf("cores: %d checks, %d failed (one core and two: %d apart of %d)\n", checks, fails, worst, loud);
    return fails != 0;
}
