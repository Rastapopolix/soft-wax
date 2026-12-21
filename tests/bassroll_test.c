/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: a new bass line (app_host.py; make test). Hold SAVE and turn WANDER (BASS 2, KNOB 1): a new roll a click,
 * turned back the one before; WANDER's value kept; NEW LINE in the corner; UNDO the line from before the clicks. A plain
 * turn of WANDER (or DENSITY ..) reshapes the same roll, so turning back brings the line back. Presets keep the roll
 * (slot byte 503; a slot from before: the first line), INIT clears it; power-on throws a roll when the bass first plays; with STEPS, SAVE + WANDER does nothing. */
#include <stdio.h>
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }

static void frame(void) { static int32_t o[2 * BLOCK]; fm1_ms += 17; app_frame(fm1_ms); for (int i = 0; i < 23; i++) app_audio_block(o, BLOCK, 0); }
static void frames(int n) { while (n--) frame(); }
static void press(uint32_t b) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; frame(); }
static void let(uint32_t b) { fm1_in.buttons &= ~(1u << b); fm1_in.released |= 1u << b; frame(); }
static void turn(uint32_t kn, int by) { fm1_in.enc_steps[kn + 1u] += by; frames(2); }
static void save_turn(int by) { press(SW_BTN_SAVE); turn(1, by); let(SW_BTN_SAVE); frames(1); }
static void undo(void) { press(SW_BTN_SAVE); press(SW_BTN_OCTDN); let(SW_BTN_OCTDN); let(SW_BTN_SAVE); frames(2); }
static uint32_t line(void)                              /* the line as it plays now: a 16th or two into the groove */
{
    uint32_t h = 2166136261u;
    frames(10);
    for (uint32_t i = 0; i < bs_steps(); i++) { h = (h ^ bs_hit[i]) * 16777619u; h = (h ^ (bs_hit[i] ? bs_deg[i] : 0u)) * 16777619u; h = (h ^ bs_len[i]) * 16777619u; }
    return h;
}

int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; app_frame(fm1_ms); sw_master = 1024;
    knob[K_BS_LEVEL] = 14; knob[K_BS_MOVE] = 12; knob[K_BS_DENS] = 12; knob[K_BS_PHRASE] = 2;
    /* power-on (Theo 2026-12-22): the first line's roll thrown when the bass first plays, from the time it starts */
    ok(bs_dice == 1 && bs_roll == 0, "power-on: a roll to throw");
    {   uint32_t seen = 0, r0;
        sw_page = PG_BASS2; sw_groove = 1; sw_restart = 1; frames(2);
        ok(!bs_dice && bs_made != 0xFFFFFFFFu, "the bass plays: the roll thrown, a line made");
        r0 = bs_roll;
        for (uint32_t t = 0; t < 8u; t++) { bs_dice = 1; fm1_ms += 7u + 13u * t; frames(12); seen |= 1u << (bs_roll & 31u); }
        ok(__builtin_popcount(seen) >= 5, "another moment: another roll (another line each power-on)");
        (void)r0;
    }
    sw_init(); frames(1);
    ok(!bs_dice && bs_roll == 0, "INIT: no throw, roll 0 (the first line)");
    knob[K_BS_LEVEL] = 14; knob[K_BS_MOVE] = 12; knob[K_BS_DENS] = 12; knob[K_BS_PHRASE] = 2;
    sw_page = PG_BASS2; sw_groove = 1; sw_restart = 1; frames(2);

    uint32_t a = line();
    ok(bs_roll == 0 && bs_made != 0xFFFFFFFFu, "after INIT: roll 0, a line made");
    turn(1, 1); uint32_t a1 = line(); turn(1, -1);
    ok(line() == a, "a plain WANDER turn and back: the same line back");
    ok(a1 != a && bs_roll == 0, "(a plain turn reshapes it, the roll unchanged)");

    uint8_t wander = knob[K_BS_MOVE];
    save_turn(1);
    uint32_t b = line();
    ok(bs_roll == 1 && knob[K_BS_MOVE] == wander, "SAVE + WANDER: the next roll, WANDER's value kept");
    ok(b != a, "a new line");
    ok(!strcmp(REC.corner[3], "NEW LINE"), "the corner: NEW LINE");
    save_turn(1); save_turn(1); uint32_t d = line();
    ok(bs_roll == 3 && d != b, "each click another");
    save_turn(-2);
    ok(bs_roll == 1 && line() == b, "turned back: the one before comes back");
    save_turn(2);
    ok(line() == d, "and forward again, the same");
    {   int differ = 0; uint32_t seen[8];
        for (int r = 0; r < 8; r++) { save_turn(1); seen[r] = line(); }
        for (int r = 0; r < 8; r++) for (int q = 0; q < r; q++) differ += seen[r] != seen[q];
        ok(differ >= 26, "rolls make different lines (of 28 pairs)");
        printf("  eight rolls: %d of 28 pairs differ\n", differ);
    }

    /* UNDO: before the run of clicks */
    bs_roll = 3; frames(1); uint32_t before = line();
    un_kind = UN_NONE;
    save_turn(1); save_turn(1); uint32_t after = line();
    undo();
    ok(bs_roll == 3 && line() == before, "UNDO: the line from before the clicks");
    undo();
    ok(bs_roll == 5 && line() == after, "REDO: the new line again");

    /* presets keep the roll */
    {   static uint8_t s[PR_SLOT_LEN]; uint16_t key[K_FD_SLOT];
        bs_roll = 7; frames(1); uint32_t seven = line();
        pr_keys(key); pr_pack(s);
        ok(s[PS5_ROLL] == 7, "a slot keeps the roll (byte 503)");
        bs_roll = 2; frames(1); line();
        pr_unpack(s, key); frames(1);
        ok(bs_roll == 7 && line() == seven, "loaded: the slot's line");
        s[PS5_ROLL] = 0; pr_unpack(s, key);
        ok(bs_roll == 0, "a slot from before: the first line");
        bs_roll = 9; sw_init();
        ok(bs_roll == 0, "INIT: the first line");
    }

    /* STEPS: SAVE + WANDER does nothing */
    knob[K_BS_MODE] = BM_STEPS; frames(2);
    bs_roll = 4; save_turn(1);
    ok(bs_roll == 4, "with STEPS: no roll");
    knob[K_BS_MODE] = 0; frames(2);

    /* SAVE + another knob: as before */
    {   uint8_t dn = knob[K_BS_DENS]; bs_roll = 4;
        press(SW_BTN_SAVE); turn(2, 1); let(SW_BTN_SAVE);
        ok(knob[K_BS_DENS] == dn + 1 && bs_roll == 4, "SAVE + DENSITY: DENSITY turns, no roll");
    }
    printf("bassroll_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
