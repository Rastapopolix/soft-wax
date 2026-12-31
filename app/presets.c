/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the presets. Seven slots, each the whole sound (every knob, each engine's VOICE knobs and drive, the
 * delay lines' times, the macros' targets and depths, the LOOP); with them, once for all slots, the FADERS' links and
 * POWER ON.
 *
 * One flash sector, PR_MAIN (app.c): the one sector free in Tessera and Tessera MIDI too, so the presets outlive a
 * change of firmware. There is no second copy: the only other room was the app area's end, and the FM-1's bootloader
 * checks app.bin's CRC-16 over the whole app area (a backup at 0x8F000 made it refuse the app at the next power-on,
 * "app incomplete"). A save is verified; a power cut during its erase (0.05 - 0.3 s) can lose the presets.
 *
 * The image (PR_LEN bytes; the sector's last 256 stay erased: the update loader reads them as an update record):
 *      0  "SWP1", a count of saves, the CRC-32 of 0 .. PR_LOG - 1 (its own field as 0), POWER ON, the last slot,
 *         the theme (1: DAY; bits 1, 2 VINYL; 3, 4 PRESET LOAD; 5, 6 PAGE TIME + 1, 0: not picked yet, 8 S), LIGHTS + 1
 *     16  FADERS: 32 CCs, 32 setting keys (u16; 0x2000 up: a key's action, PR_ACT)
 *    128  seven slots of 512 B (PS_*)
 *   3712  the load log: a byte a load (0x0s: slot s) or a turn of POWER ON (0x1m) or
 *         of the theme (0x2t) or PAGE TIME (0x34 + t) or LIGHTS (0x38 + t) or SCREEN OFF (0x18 + t), programmed without an erase, so a
 *         load doesn't cut the sound. The last one counts. A save clears it, a power-on finding it half full too
 *
 * A setting is kept by its KEY, a hash of its name: moving or adding settings doesn't disturb the presets (renaming
 * one does: it then loads as its power-on value). A list's values are kept by number: add new ones at the end. */
#define PR_LEN 3840u
#define PR_LOG 3712u
#define PR_LOG_N (PR_LEN - PR_LOG)
#define PR_SLOT0 128u
#define PR_SLOT_LEN 512u
#define PR_MAGIC 0x31505753u                            /* "SWP1" */
/* a v1 slot: its tag, its knobs' count, its engines' count (0: three, the first version's), then the arrays, then a knob each (u16 key | eighths << 13, u8 value). Read, no longer written: see v2 below */
#define PS_TAG 0x5Au
#define PS_V 4u                                         /* VOICE: four knobs an engine (room for four engines) */
#define PS_ED 20u                                       /* DRIVE: an engine each */
#define PS_LN 24u                                       /* ln_div, ln_ms, ln_sync, ln_rev */
#define PS_MCT 40u                                      /* the macros' targets (keys) */
#define PS_MCD 96u                                      /* .. depths */
#define PS_LP 124u                                      /* LOOP: 64 places of 18 bits (root 7, length - 1 4, velocity 7) */
#define PS_KNOB 268u
_Static_assert(PR_SLOT0 + PR_SLOTS * PR_SLOT_LEN == PR_LOG, "the slots end at the log");
#define PS_MORE 492u                                    /* engines five to eight: VOICE's four and DRIVE each */
_Static_assert(ENG_TYPES <= 8 && MC_SLOTS * 4u * 2u == PS_MCD - PS_MCT && LP_MAX * 18u / 8u == PS_KNOB - PS_LP, "a slot's arrays");
/* a v2 slot (tag 0x5B): the same header, VOICE, DRIVE and lines, then the macros' targets as IDs (K_ID) and their
 * depths, the LOOP, then the knobs: (ID, value) each, then their FINE eighths, 3 bits each in the same order */
#define PS2_TAG 0x5Bu
/* a v3 slot (tag 0x5C, 2026-12-18): as v2, but a LOOP place's 18 bits are root 7, length - 1 4, velocity 5 (STEPS'
 * 0 .. 20), its NOTES voicing 2 (0 none, 1 .. 3); the loop's three voicings (16 bits each) at the slot's end */
#define PS3_TAG 0x5Cu
#define PS3_VOX 506u
#define PS3_EXTRA 502u                                  /* four settings past the knob list, a byte each (PR_EXTRA) */
#define PS3_EXTRA_N 4u
_Static_assert(PS_MORE + 5u * (ENG_TYPES - 4u) <= PS3_EXTRA && PS3_EXTRA + PS3_EXTRA_N <= PS3_VOX, "a v3 slot's extra settings");
_Static_assert(PS3_VOX >= PS_MORE + 5u * 2u && PS3_VOX + 6u <= PR_SLOT_LEN && ENG_TYPES <= 6, "a v3 slot's voicings (room for six engines)");
#define PS2_MCT 40u
#define PS2_MCD 68u
#define PS2_LP 96u
#define PS2_KNOB 240u
#define PS2_N 106u                                      /* the knobs a slot has room for: 2 B and 3 bits each */
_Static_assert(PS2_MCD - PS2_MCT == MC_SLOTS * 4u && PS2_LP - PS2_MCD == MC_SLOTS * 4u && PS2_KNOB - PS2_LP == LP_MAX * 18u / 8u, "a v2 slot's arrays");
_Static_assert(PS2_KNOB + 2u * PS2_N + (3u * PS2_N + 7u) / 8u <= PS_MORE, "a v2 slot's knobs");
/* a v4 slot (tag 0x5D, 2026-12-18): as v3, but only the settings with FINE eighths keep their 3 bits (PR_FINE_ID: FIXED),
 * so the knob list has room for PS4_N. A setting made FINE later and not in that list: its eighths aren't kept */
#define PS4_TAG 0x5Du
#define PS4_N 114u
#define PS4_FINE 64u                                    /* the most FINE settings a v4 slot keeps the eighths of */
_Static_assert(PS2_KNOB + 2u * PS4_N + (3u * PS4_FINE + 7u) / 8u <= PS_MORE, "a v4 slot's knobs");
static const uint8_t PR_FINE_ID[] = {                   /* FIXED, as K_ID: the IDs whose eighths a v4 slot keeps */
    1, 2, 3, 4, 13, 96, 103, 105, 109, 110, 34, 35, 36, 37, 38, 39, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 52, 53, 54,
    57, 58, 59, 60, 61, 62, 63, 64, 74, 75, 76, 118, 98, 99, 100, 127, 130, 33, 131, 132};   /* (127, 130: PAD's LEVEL and TONE; 131, 132: MIXER's STABS, DRUMS; 33:
                                                         * VOICE 1, FINE on ORGAN and RESON, added after the first v4 builds) */
_Static_assert(sizeof PR_FINE_ID <= PS4_FINE, "the FINE settings fit a v4 slot");
static uint32_t pr_fine_id(uint32_t id) { uint32_t i; for (i = 0; i < sizeof PR_FINE_ID; i++) if (PR_FINE_ID[i] == id) return 1; return 0; }
/* a v5 slot (tag 0x5E, 2026-12-19): as v4 up to PS2_KNOB, then no IDs: a byte a setting, in PR5_ORDER's order (s[1]:
 * how many), then the eighths of PR5_FINE's settings, 3 bits each in its order (s[PS5_FINE_N]: how many), then
 * PS5_ARR for small arrays; engines five and six and the loop's voicings where v3 has them. PR_EXTRA's four are in the
 * list now: PS3_EXTRA's bytes are free (502: the FINE count; 503: the bass roll; 504: OCT- / OCT+; 505: BASS GEN; none spare) */
#define PS5_TAG 0x5Eu
#define PS5_KNOB PS2_KNOB
#define PS5_N 200u                                      /* the settings a v5 slot has room for */
#define PS5_FINE_AT (PS5_KNOB + PS5_N)
#define PS5_FINE 96u                                    /* the most FINE settings it keeps the eighths of */
#define PS5_ARR (PS5_FINE_AT + (3u * PS5_FINE + 7u) / 8u)   /* small arrays (a byte each, 0: the slot hasn't it) */
#define PS5_ARR_N 16u
#define PS5_FINE_N PS3_EXTRA
#define PS5_ROLL 503u                                   /* the bass line's roll (SAVE + WANDER; 2026-12-21): 0, the first line, in slots from before */
#define PS5_OCT 504u                                    /* OCT- / OCT+ (2026-12-23): sw_octv + 3, 1 .. 4; 0 in slots from before: no octave */
#define PS5_GEN 505u                                    /* BASS GEN (2026-12-29), as it is: 0, the walk, in slots from before. (The last spare byte: PR5_ORDER had room for three) */
_Static_assert(PS5_ARR + PS5_ARR_N <= PS_MORE, "a v5 slot's settings, eighths and arrays");
/* each setting's place in a v5 slot: its ID. FIXED: only ever append (a new setting's ID, at the end), never reorder or
 * remove. A setting retired keeps its place (written as 0, read as nothing, or through pr_knob_id's old IDs) */
static const uint8_t PR5_ORDER[] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 27, 28, 33, 34, 35, 36,
    37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65,
    67, 68, 69, 70, 71, 72, 74, 75, 76, 77, 78, 79, 80, 83, 85, 86, 87, 88, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102,
    103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125,
    126, 127, 128, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155,
    156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166};
_Static_assert(sizeof PR5_ORDER <= PS5_N, "the settings fit a v5 slot");
/* FIXED as PR5_ORDER: the IDs whose eighths a v5 slot keeps (a new FINE setting: append its ID) */
static const uint8_t PR5_FINE[] = {
    1, 2, 3, 4, 13, 96, 103, 105, 109, 110, 34, 35, 36, 37, 38, 39, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 52, 53, 54,
    57, 58, 59, 60, 61, 62, 63, 64, 74, 75, 76, 118, 98, 99, 100, 127, 130, 33, 131, 132, 138, 140, 141, 142, 146, 147, 148, 149, 154, 155};
_Static_assert(sizeof PR5_FINE <= PS5_FINE, "the FINE settings fit a v5 slot");
static uint32_t pr5_fine_at(uint32_t id) { uint32_t i; for (i = 0; i < sizeof PR5_FINE; i++) if (PR5_FINE[i] == id) return i; return PS5_FINE; }
/* a v6 slot (tag 0x5F, 2026-12-19): as v5, with room for PS6_N settings and PS6_FINE eighths (v5 kept room for 200 and
 * 96: 119 and 49 used), and in the bytes that frees, BASS STEPS: up to BT_NOTES places, 18 bits each in the places'
 * order (the place 6, its note 6 (0: none, the list's end), length - 1 4, FEEL 2). A v5 slot loads with no steps */
#define PS6_TAG 0x5Fu
#define PS6_N 140u
#define PS6_FINE_AT (PS5_KNOB + PS6_N)
#define PS6_FINE 64u
#define PS6_BASS (PS6_FINE_AT + (3u * PS6_FINE + 7u) / 8u)
#define PS6_BASS_LEN (BT_NOTES * 18u / 8u)
/* BASS STEPS' 32nds (2026-12-21): the list holds the 16ths' places first, in order, then the 32nds' (each written as
 * the 16th before it); PS6_HALF's 32 bits mark which entries are 32nds. A slot from before has 0 there (slots are
 * cleared): all 16ths. An older build reads the list up to the first 32nd that isn't later than the last 16th (out of
 * order: the list's end), so it keeps the 16ths, and plays any 32nd after the last 16th on the 16th before it */
#define PS6_HALF (PS6_BASS + PS6_BASS_LEN)
/* more settings (2026-12-29): PR5_ORDER past PS6_N goes on here, in the bytes left before the engines' (PS_MORE). They are 0
 * in every slot from before, whose count (s[1]) stops short of them; an older build reads the count down to its own list's
 * length, so it still loads a slot with more, without them (a new tag would have looked to it like an empty slot) */
#define PS6_MORE (PS6_HALF + 4u)
#define PS6_MORE_N 12u
static uint32_t ps6_at(uint32_t i) { return i < PS6_N ? PS5_KNOB + i : PS6_MORE + i - PS6_N; }   /* PR5_ORDER's i, in a v6 slot */
_Static_assert(PS6_MORE + PS6_MORE_N <= PS_MORE && sizeof PR5_ORDER <= PS6_N + PS6_MORE_N && sizeof PR5_FINE <= PS6_FINE && BT_MAX <= 128u && BT_NOTES <= 32u, "a v6 slot's settings, eighths and bass steps");
static int pr_tag_ok(uint32_t t) { return t == PS_TAG || t == PS2_TAG || t == PS3_TAG || t == PS4_TAG || t == PS5_TAG || t == PS6_TAG; }
_Static_assert(16u + 3u * FD_SLOTS <= PR_SLOT0, "the FADERS' links fit");
/* MIDI OUT (the device's, as the look): its four in the header after the links, each the value + 1 (0: an image from
 * before them, power-on). Builds before PARTS (2026-12-19) kept NOTES (OFF CHORDS +BASS +DRUMS +PAD) and BASS CH there,
 * and logged a change as 0x40 | CLOCK, 0x44 | NOTES (0x48: +PAD), 0x50 | CH, 0x60 | BASS CH: read, and turned into
 * CHORDS OUT, PARTS and LANES (pr_migrate), while the header has no PARTS yet */
#define PR_MO 112u
_Static_assert(PR_MO >= 16u + 3u * FD_SLOTS && PR_MO + 4u <= PR_SLOT0, "MIDI OUT's settings fit the header");
/* SURFACE (the device's too): its four after MIDI OUT's, each the value + 1; a change rested 1.5 s goes into the log:
 * 0x80 | CRACKLE, 0xA0 | HISS, 0xC0 | WARP, 0xE0 | JITTER (0 .. 20 each) */
#define PR_SF 116u
_Static_assert(PR_SF >= PR_MO + 4u && PR_SF + 4u <= PR_SLOT0 && K_SF_CRACKLE == K_MO_SPARE + 1u, "SURFACE's settings fit the header");
/* PARTS and LANES (the device's too), packed after SURFACE's: 120 = 1 + BASS OUT * MP_N + PAD OUT (0: an image from
 * before them), 121 = BASS CH | PAD CH << 4, 122 = DRUMS OUT + 1, 123 = DRUM LANES + 1; 124 .. 127: DEV 1 .. 4's
 * devices, a hash of each VID:PID (1 .. 255; 0: none), so a device comes back to its number (sw_devs). A change rested
 * 1.5 s goes into the log as three bytes, 0x22 + which (PR_MK's ten, then the four devices), then the value's two
 * nibbles as 0x70 | n: bytes an older build reads past */
#define PR_MP 120u
_Static_assert(PR_MP >= PR_SF + 4u && PR_MP + 8u <= PR_SLOT0 && MP_N * MP_N < 255u, "PARTS and LANES fit the header");
/* (the fourth: MIDI OUT's LEVEL CC until 2026-12-23, BASS LEVEL CC since, the same byte: the bass keeps the CC it had) */
static const uint8_t PR_MK[10] = {K_MO_CLOCK, K_MO_CHORDS, K_MO_CH, K_LV_BASS, K_MP_BASS, K_MP_BCH, K_MP_PAD, K_MP_PCH, K_MD_DRUMS, K_MD_LANES};
static uint8_t pr_mk[10], pr_dh[4];                     /* MIDI OUT, PARTS, LANES and the devices as kept */
static uint32_t pr_mo_ms;
static uint8_t pr_sf[4] = {0, 0, 8, 6};                 /* SURFACE as kept; power-on: knob's */
static uint32_t pr_sf_ms;

static int st_read(uint32_t off, void *dst, uint32_t n);    /* storage_hw.c */
static uint8_t flash_ok;
static int pr_erase(uint32_t off);                      /* app.c, after the flash driver */
static int pr_prog(uint32_t off, const void *src, uint32_t n);
static void sw_init(void);

static uint32_t pr_at;                                  /* PR_MAIN once something is saved; 0: nothing yet */
static uint32_t pr_log_n;                               /* the log's bytes used */

static uint32_t pr_r16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static void pr_w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static uint32_t pr_r32(const uint8_t *p) { return pr_r16(p) | pr_r16(p + 2) << 16; }
static void pr_w32(uint8_t *p, uint32_t v) { pr_w16(p, v); pr_w16(p + 2, v >> 16); }
static uint32_t pr_crc(const uint8_t *p, uint32_t n)    /* zlib's CRC-32; bytes 8 .. 11 (its field) as 0 */
{
    uint32_t c = 0xFFFFFFFFu, i, j;
    for (i = 0; i < n; i++) {
        c ^= i >= 8u && i < 12u ? 0u : p[i];
        for (j = 0; j < 8u; j++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return ~c;
}
static void pr_keys(uint16_t *key)                      /* each setting's: 13 bits of FNV-1a over its (frozen) name and, for a */
{                                                       /* name used again (VOICE's are empty), which one it is */
    uint32_t i, j, n;
    for (i = 0; i < K_FD_SLOT; i++) {
        uint32_t h = 2166136261u;
        for (n = 0; PR_KEY_NAME[i][n]; n++) h = (h ^ (uint8_t)PR_KEY_NAME[i][n]) * 16777619u;
        for (n = 0, j = 0; j < i; j++) {
            const char *a = PR_KEY_NAME[j], *b = PR_KEY_NAME[i];
            while (*a && *a == *b) { a++; b++; }
            n += *a == *b;
        }
        h = (h ^ n) * 16777619u;
        key[i] = (uint16_t)((h ^ h >> 13 ^ h >> 26) & 0x1FFFu);
    }
}
static uint32_t pr_key_of(const char *name)            /* a (frozen) name's key, as pr_keys makes it for a name used once */
{
    uint32_t h = 2166136261u, n;
    for (n = 0; name[n]; n++) h = (h ^ (uint8_t)name[n]) * 16777619u;
    h = h * 16777619u;                                  /* (^ 0: no earlier twin) */
    return (h ^ h >> 13 ^ h >> 26) & 0x1FFFu;
}
static uint32_t pr_knob_of(const uint16_t *key, uint32_t k)     /* K_COUNT: no such setting (any more) */
{
    uint32_t i;
    for (i = 0; i < K_FD_SLOT; i++) if (key[i] == k) return i;
    if (k == pr_key_of("MIX BASS")) return K_BS_LEVEL;  /* (MIXER's BASS and PAD were mirrors until 2026-12-19: a FADERS */
    if (k == pr_key_of("MIX PAD")) return K_PD_LEVEL;   /* link to one goes to the LEVEL itself) */
    return K_COUNT;
}

/* ---- a slot from the settings, and back ---- */

/* each setting's ID in a v2 slot. FIXED: an ID is never changed or used again. A new setting takes the next unused
 * ID (and a line here); 0: not kept (CLEAR, the STEPS place's ROOT, LENGTH and VELOCITY, FADERS, PRESETS). Next free: 167; PR5_ORDER has room for 152 (PS6_N + PS6_MORE_N), 151 used (163-166: PAD 5; 160-162: KIT 2's SNARE TUNE, HATS DECAY, PERC TUNE; 156-159: PAD 4; 153-155: BASS 4; 152: KICK TUNE; 148-151: LFO 3; 145: PAD PITCH with its semitones, 137's seven before it; 146, 147: PAD 3's GLIDE and SPREAD; 143, 144: PAD 3's EVOLVE and EVOLVE PHRASE; 142: SPRING; 137: PAD PITCH along the scale, 133's intervals before it; 138-141: PAD 2; 136: PAD NOTES; 135: BASS MODE; 134: LFO SHAPE; 129: PAD PITCH's semitones, now 133's intervals; 89-92: left unused; retired: 29-32 the old ANSWER's (119-122 the note delay's), 66 PATTERN's eleven, now 117's five (PAT_OLD), 73 SHIMMER (118: SATURATE), 81 KICK's and 84 PERC's old TIGHT .. DEEP, 82 SNARE's, 26 KEYS' OCTAVE, now OCT- / OCT+ only) */
#define MC_ROW(m) ((m) == 3u ? 4u : (m) == 4u ? 3u : (m))   /* a preset's macro m: its row in mc_dest (DARK 4th, DIRT 5th there) */
static const uint8_t K_ID[K_COUNT] = {
    [K_FEEDBACK] = 1, [K_ECHO_TONE] = 2, [K_FB_RESO] = 3, [K_FB_DRIVE] = 4,
    [K_MX_STAB] = 131, [K_MX_DRUM] = 132,               /* (MIXER's BASS and PAD: BASS LEVEL's and PAD LEVEL's own) */
    [K_LINE] = 5, [K_LTIME] = 6, [K_LSYNC] = 7, [K_LREV] = 8,
    [K_LON_A] = 9, [K_LON_B] = 10, [K_LON_C] = 11, [K_LON_D] = 12,
    [K_SEND] = 13, [K_ROUTE] = 14, [K_FB_FILTER] = 15, [K_CHARACTER] = 16,
    [K_ENGINE] = 17, [K_CHORD] = 18, [K_SPREAD] = 19, [K_INVERSION] = 20,
    [K_SCALE] = 21, [K_KEY] = 22, [K_NOTES] = 23, [K_STACK] = 24,
    [K_TRANSPOSE] = 25, [K_KMODE] = 106, [K_GLIDE] = 27, [K_CHOKE] = 28,
    [K_AN_MODE] = 119, [K_AN_SPACE] = 120, [K_AN_VARY] = 121, [K_AN_FADE] = 122,   /* (29-32: the old ANSWER's, retired) */
    [K_V1] = 33, [K_V2] = 34, [K_V3] = 35, [K_V4] = 36,
    [K_CUTOFF] = 37, [K_RESO] = 38, [K_ENV_AMT] = 39, [K_FTYPE] = 40,
    [K_FATTACK] = 41, [K_FDECAY] = 42, [K_FSUSTAIN] = 43, [K_FRELEASE] = 44,
    [K_ATTACK] = 45, [K_DECAY] = 46, [K_SUSTAIN] = 47, [K_RELEASE] = 48,
    [K_LFO_RATE] = 49, [K_LFO_DEPTH] = 50, [K_LFO_DEST] = 51, [K_DRIVE] = 52,
    [K_L2_RATE] = 53, [K_L2_DEPTH] = 54, [K_L2_DEST] = 55, [K_L2_SHAPE] = 56,
    [K_L3_RATE] = 148, [K_L3_DEPTH] = 149, [K_L3_DEST] = 150, [K_L3_SHAPE] = 151,
    [K_REVERB] = 57, [K_REV_DECAY] = 58, [K_CHORUS] = 59, [K_GRIT] = 60,
    [K_WOBBLE] = 61, [K_FLUTTER] = 62, [K_AGE] = 63, [K_DROPOUT] = 64,
    [K_CRUSH] = 74, [K_FOLD] = 75, [K_HALO] = 76, [K_SPRING] = 142, [K_SATURATE] = 118,
    [K_TEMPO] = 65, [K_PATTERN] = 117, [K_SWING] = 67, [K_GATE] = 68,
    [K_LP_BARS] = 69, [K_LP_QUANT] = 70, [K_LP_SHIFT] = 71,
    [K_ST_STEP] = 72,
    [K_DR_BANK] = 77, [K_DR_X] = 78, [K_DR_Y] = 79, [K_DR_DENS] = 80,
    [K_KICK] = 111, [K_SNARE] = 97, [K_HATS] = 83, [K_PERC] = 112, [K_KK_TUNE] = 152, [K_SN_TUNE] = 160, [K_HAT_DEC] = 161, [K_PC_TUNE] = 162,
    [K_KICK_LVL] = 85, [K_SN_LVL] = 86, [K_HAT_LVL] = 87, [K_PC_LVL] = 88,
    [K_IN_SEND] = 98, [K_IN_REV] = 99, [K_IN_DRY] = 100, [K_IN_CUT] = 101,
    [K_BS_MOVE] = 93, [K_BS_DENS] = 94, [K_BS_PHRASE] = 95, [K_BS_LEVEL] = 96,
    [K_BS_GRID] = 102, [K_BS_LEN] = 103, [K_BS_OCT] = 104, [K_BS_TONE] = 105,
    [K_BS_FOLLOW] = 107, [K_BS_PEDAL] = 108, [K_BS_SLIDE] = 109, [K_BS_ACCENT] = 110, [K_BS_MODE] = 135, [K_PD_NOTES] = 136,   /* (2026-12-19: BASS MODE) */
    [K_DR_THROW] = 113, [K_SN_SEND] = 114, [K_HAT_SEND] = 115, [K_PC_SEND] = 116,   /* (kept in PS3_EXTRA: see below) */
    [K_EU_HATS] = 123, [K_EU_PERC] = 124, [K_EU_TURN] = 125, [K_DR_FILL] = 126,
    [K_PD_LEVEL] = 127, [K_PD_OCT] = 128, [K_PD_PITCH] = 145, [K_PD_MOVE] = 138, [K_PD_RATE] = 139, [K_PD_SWELL] = 140, [K_PD_DUCK] = 141, [K_PD_TONE] = 130,
    [K_PD_EVOLVE] = 143, [K_PD_EPHRASE] = 144, [K_PD_GLIDE] = 146, [K_PD_SPREAD] = 147,   /* (PAD 3) */
    [K_BS_SOUND] = 153, [K_BS_BITE] = 154, [K_BS_DECAY] = 155,   /* (BASS 4, 2026-12-29; its GEN has no ID: PS5_GEN) */
    [K_PD_SOUND] = 156, [K_PD_PLAY] = 157, [K_PD_PRATE] = 158, [K_PD_GATE] = 159,   /* (PAD 4, 2026-12-29) */
    [K_PD_RATE2] = 163, [K_PD_WHEN] = 164, [K_PD_EVERY] = 165, [K_PD_ODDS] = 166,   /* (PAD 5, 2027-01-01) */
    [K_LFO_SHAPE] = 134,                                /* (2026-12-19: LFO's own SHAPE) */   /* (129: PITCH's semitones, retired: PD_FROM_ST) */
};
/* the knob list (PS2_N) is full: these four are kept at PS3_EXTRA instead, a byte each, the value + 1 (0: the slot
 * hasn't it, as a slot from before them: power-on). Their IDs above are for the macros' targets */
static const uint8_t PR_EXTRA[PS3_EXTRA_N] = {K_DR_THROW, K_SN_SEND, K_HAT_SEND, K_PC_SEND};
static uint32_t pr_extra(uint32_t k) { uint32_t i; for (i = 0; i < PS3_EXTRA_N; i++) if (PR_EXTRA[i] == k) return 1; return 0; }
static uint32_t pr_knob_id(uint32_t id)                 /* the setting with this ID; K_COUNT: none (any more) */
{
    uint32_t i;
    for (i = 0; id && i < K_COUNT; i++) if (K_ID[i] == id) return i;
    return id == 66u ? K_PATTERN : id == 129u || id == 133u || id == 137u ? K_PD_PITCH : K_COUNT;   /* (old IDs: their settings still) */             /* (PATTERN's old ID: a macro's target stays PATTERN) */
}

static uint32_t ps_v(uint32_t e) { return e < 4u ? PS_V + 4u * e : PS_MORE + 5u * (e - 4u); }       /* engine e's VOICE */
static uint32_t ps_ed(uint32_t e) { return e < 4u ? PS_ED + e : PS_MORE + 5u * (e - 4u) + 4u; }     /* and DRIVE */
static void pr_pack_base(uint8_t *s)                    /* all but the knobs: as v3 .. v5 have them */
{
    uint32_t i, j, acc = 0, bits = 0;
    uint8_t *q = s + PS2_LP;
    memset(s, 0, PR_SLOT_LEN);
    s[0] = PS5_TAG; s[2] = ENG_TYPES;
    s[3] = sw_trim ? (uint8_t)(128 + sw_trim) : 0u;     /* the synth's level (DICE's): 0 none, else 128 + half dB (a v3 slot's spare byte) */
    s[PS5_ROLL] = bs_roll;                              /* (an older build: a spare byte, not read) */
    s[PS5_OCT] = (uint8_t)(sw_octv + 3);                /* (likewise) */
    s[PS5_GEN] = knob[K_BS_GEN];                        /* (likewise) */
    for (i = 0; i < 3u; i++) pr_w16(s + PS3_VOX + 2u * i, lp_vmask[i]);
    for (i = 0; i < ENG_TYPES; i++) {
        for (j = 0; j < 4u; j++) s[ps_v(i) + j] = vknob[i][j];
        s[ps_ed(i)] = edrive[i];
    }
    for (i = 0; i < 4u; i++) {
        s[PS_LN + i] = ln_div[i]; s[PS_LN + 4u + i] = ln_ms[i];
        s[PS_LN + 8u + i] = ln_sync[i] == LS_A ? (uint8_t)(LS_A | (ln_ratio[i] + 1u) << 4) : ln_sync[i]; s[PS_LN + 12u + i] = ln_rev[i];
    }
    for (i = 0; i < MC_SLOTS * 4u; i++) {
        s[PS2_MCT + i] = K_ID[mc_dest[MC_ROW(i / 4u)][i & 3u]];
        s[PS2_MCD + i] = (uint8_t)mc_depth[MC_ROW(i / 4u)][i & 3u];
    }
    for (i = 0; i < LP_MAX; i++) {
        uint32_t len = lp_len[i] ? lp_len[i] - 1u : 0u, vel = (lp_vel[i] * 20u + 63u) / 127u;
        acc |= ((lp_root[i] & 127u) | (len & 15u) << 7 | (vel & 31u) << 11 | (lp_vox[i] & 3u) << 16) << bits;
        for (bits += 18u; bits >= 8u; bits -= 8u) { *q++ = (uint8_t)acc; acc >>= 8; }
    }
}
__attribute__((unused)) static void pr_pack5(uint8_t *s)   /* a v5 slot (no longer written: the tests make old slots with it) */
{
    uint32_t i, k;
    pr_pack_base(s);
    for (i = 0; i < sizeof PR5_ORDER; i++) {
        k = pr_knob_id(PR5_ORDER[i]);
        if (k >= K_COUNT || K_ID[k] != PR5_ORDER[i]) continue;   /* (retired: 0) */
        s[PS5_KNOB + i] = knob[k];
        if (pr5_fine_at(K_ID[k]) < PS5_FINE) {
            uint32_t b = 3u * pr5_fine_at(K_ID[k]), w = pr_r16(s + PS5_FINE_AT + b / 8u) | (uint32_t)(knob_f[k] & 7u) << (b & 7u);
            pr_w16(s + PS5_FINE_AT + b / 8u, w);
        }
    }
    s[1] = (uint8_t)sizeof PR5_ORDER;
    s[PS5_FINE_N] = (uint8_t)sizeof PR5_FINE;
}
static void pr_pack(uint8_t *s)                         /* a v6 slot */
{
    uint32_t i, k, n = 0, acc = 0, bits = 0, half = 0;
    uint8_t *q = s + PS6_BASS;
    pr_pack_base(s);
    s[0] = PS6_TAG;
    for (i = 0; i < sizeof PR5_ORDER; i++) {
        k = pr_knob_id(PR5_ORDER[i]);
        if (k >= K_COUNT || K_ID[k] != PR5_ORDER[i]) continue;   /* (retired: 0) */
        s[ps6_at(i)] = knob[k];
        if (pr5_fine_at(K_ID[k]) < PS6_FINE) {
            uint32_t b = 3u * pr5_fine_at(K_ID[k]), w = pr_r16(s + PS6_FINE_AT + b / 8u) | (uint32_t)(knob_f[k] & 7u) << (b & 7u);
            pr_w16(s + PS6_FINE_AT + b / 8u, w);
        }
    }
    s[1] = (uint8_t)sizeof PR5_ORDER;
    s[PS5_FINE_N] = (uint8_t)sizeof PR5_FINE;
    for (k = 0; k < 2u; k++)                            /* BASS STEPS: the places with a note, the 16ths', then the 32nds' */
        for (i = k; i < BT_MAX && n < BT_NOTES; i += 2u) {
            uint32_t nt = bt_note[i] > 37u ? 37u : bt_note[i], len = bt_len[i] ? bt_len[i] - 1u : 0u;
            if (!nt) continue;
            acc |= (i / 2u | nt << 6 | (len & 15u) << 12 | (bt_feel[i] & 3u) << 16) << bits;
            for (bits += 18u; bits >= 8u; bits -= 8u) { *q++ = (uint8_t)acc; acc >>= 8; }
            if (k) half |= 1u << n;
            n++;
        }
    if (bits) *q = (uint8_t)acc;
    pr_w16(s + PS6_HALF, half & 0xFFFFu); pr_w16(s + PS6_HALF + 2u, half >> 16);
}
__attribute__((unused)) static void pr_pack4(uint8_t *s)   /* a v4 slot (no longer written: the tests make old slots with it) */
{
    uint32_t i, j, n, acc = 0, bits = 0;
    uint8_t *q;
    pr_pack_base(s);
    s[0] = PS4_TAG;
    for (i = n = 0; i < K_COUNT && n < PS4_N; i++) if (K_ID[i] && !pr_extra(i)) { s[PS2_KNOB + 2u * n] = K_ID[i]; s[PS2_KNOB + 2u * n + 1u] = knob[i]; n++; }
    s[1] = (uint8_t)n;
    for (i = 0; i < PS3_EXTRA_N; i++) s[PS3_EXTRA + i] = (uint8_t)(knob[PR_EXTRA[i]] + 1u);
    for (i = j = 0, acc = 0, bits = 0, q = s + PS2_KNOB + 2u * PS4_N; i < K_COUNT && j < n; i++)     /* FINE: 3 bits each, in order, the FINE ones' */
        if (K_ID[i] && !pr_extra(i)) {
            j++;
            if (!pr_fine_id(K_ID[i])) continue;
            acc |= (uint32_t)(knob_f[i] & 7u) << bits;
            for (bits += 3u; bits >= 8u; bits -= 8u) { *q++ = (uint8_t)acc; acc >>= 8; }
        }
    if (bits) *q = (uint8_t)acc;
}
/* a v1 slot (the first presets): its knobs and macros' targets by key, a hash of the setting's name */
__attribute__((unused)) static void pr_pack1(uint8_t *s, const uint16_t *key)    /* (the tests make old slots with it) */
{
    uint32_t i, j;
    pr_pack(s);
    memset(s + PS_MCT, 0, PS_MORE - PS_MCT);
    s[0] = PS_TAG;
    for (i = 0; i < MC_SLOTS * 4u; i++) {
        pr_w16(s + PS_MCT + 2u * i, key[mc_dest[MC_ROW(i / 4u)][i & 3u]]);
        s[PS_MCD + i] = (uint8_t)mc_depth[MC_ROW(i / 4u)][i & 3u];
    }
    {
        uint32_t acc = 0, bits = 0; uint8_t *q = s + PS_LP;
        for (i = 0; i < LP_MAX; i++) {
            uint32_t len = lp_len[i] ? lp_len[i] - 1u : 0u;
            acc |= ((lp_root[i] & 127u) | (len & 15u) << 7 | (lp_vel[i] & 127u) << 11) << bits;
            for (bits += 18u; bits >= 8u; bits -= 8u) { *q++ = (uint8_t)acc; acc >>= 8; }
        }
    }
    for (i = j = 0; i < K_FD_SLOT && j < (PS_MORE - PS_KNOB) / 3u; i++) {
        static const uint8_t TO_OLD[PATTERNS] = {7, 6, 0, 5, 10};   /* (PATTERN as a v1 slot kept it: the eleven) */
        if (!K_ID[i] || (K_ID[i] > 72u && i != K_PATTERN)) continue;   /* (a v1 slot had IDs 1 .. 72's settings) */
        pr_w16(s + PS_KNOB + 3u * j, key[i] | (uint32_t)(knob_f[i] & 7u) << 13);
        s[PS_KNOB + 3u * j + 2u] = i == K_PATTERN ? TO_OLD[knob[i] % PATTERNS] : knob[i];
        j++;
    }
    s[1] = (uint8_t)j;
}
static void pr_knob_in(uint32_t k, uint32_t v, uint32_t f)
{
    if (k >= K_COUNT || k == K_LP_CLEAR) return;
    if (k == K_NOTES) v = v > 8u ? 8u : v;              /* (its top is the engine's: sw_apply) */
    else if (v > K_MAX[k]) v = K_MAX[k];                /* (VOICE's, DRIVE and TIME's show the arrays below) */
    knob[k] = (uint8_t)v; knob_f[k] = (uint8_t)(f & 7u);
}
static uint32_t pr_old_v(uint32_t id, uint32_t v)      /* an old ID's value, as its setting has it now */
{
    if (id == 66u) return PAT_OLD[v < 11u ? v : 0u];    /* (the eleven patterns before: the nearest kept) */
    if (id == 129u) {                                   /* PAD PITCH's semitones before (7: none): the nearest of 133's, then as 133 */
        int st = (int)v - 7, best = 2, j;
        for (j = 0; j < (int)PD_OLD_N; j++) { int a = PD_OLD_ST[j] - st, b = PD_OLD_ST[best] - st; if ((a < 0 ? -a : a) < (b < 0 ? -b : b)) best = j; }
        return PD_OLD_TO[best];
    }
    if (id == 133u) return PD_OLD_TO[v < PD_OLD_N ? v : 2u];   /* (its five: the same intervals, now along the scale) */
    if (id == 137u) return PD_137_TO[v < 7u ? v : 3u];  /* (its seven: the same, the semitones between them now) */
    return v;
}
static void pr_unpack(const uint8_t *s, const uint16_t *key)    /* over the power-on values: what a slot lacks stays so */
{
    uint32_t i, j, n, acc = 0, bits = 0, v6 = s[0] == PS6_TAG, v5 = s[0] == PS5_TAG || v6, v4 = s[0] == PS4_TAG, v3 = s[0] == PS3_TAG || v4 || v5, v2 = s[0] == PS2_TAG || v3;
    const uint8_t *q;
    sw_init();
    knob[K_KK_TUNE] = 0;                                /* (a slot from before KICK TUNE: its kick as it was made, not power-on's KEY) */
    if (v3 && s[3]) { int32_t t = (int32_t)s[3] - 128; sw_trim = (int8_t)(t < -24 ? -24 : t > 24 ? 24 : t); }   /* (older slots: 0, no trim) */
    if (v5) bs_roll = s[PS5_ROLL];                      /* (a v5 or v6 slot from before: 0, the first line) */
    if (v5) knob[K_BS_GEN] = s[PS5_GEN] < BG_N ? s[PS5_GEN] : BG_WANDER;   /* (a slot from before: 0, the line it had) */
    if (v5 && s[PS5_OCT] >= 1u && s[PS5_OCT] <= 4u) sw_octv = (int8_t)((int)s[PS5_OCT] - 3);   /* (sw_init: 0) */
    if (v5) {
        uint32_t nf = s[PS5_FINE_N] > sizeof PR5_FINE ? sizeof PR5_FINE : s[PS5_FINE_N], fat = v6 ? PS6_FINE_AT : PS5_FINE_AT;
        n = s[1] > sizeof PR5_ORDER ? sizeof PR5_ORDER : s[1];   /* (a slot from a build with fewer: the rest power-on) */
        for (i = 0; i < n; i++) {
            uint32_t id = PR5_ORDER[i], fa = pr5_fine_at(id), f = 0;
            if (fa < nf) f = pr_r16(s + fat + 3u * fa / 8u) >> (3u * fa & 7u) & 7u;
            pr_knob_in(pr_knob_id(id), pr_old_v(id, s[v6 ? ps6_at(i) : PS5_KNOB + i]), f);
        }
    } else if (v2) {
        uint32_t top = v4 ? PS4_N : PS2_N;
        n = s[1] > top ? top : s[1];
        for (i = 0, q = s + PS2_KNOB + 2u * top; i < n; i++) {
            uint32_t id = s[PS2_KNOB + 2u * i], v = s[PS2_KNOB + 2u * i + 1u], f = !v4 || pr_fine_id(id);   /* (v4: the FINE ones' eighths only) */
            if (f) for (; bits < 3u; bits += 8u) acc |= (uint32_t)*q++ << bits;
            pr_knob_in(pr_knob_id(id), pr_old_v(id, v), f ? acc & 7u : 0u);
            if (f) { acc >>= 3; bits -= 3u; }
        }
    } else {
        n = s[1] > (PS_MORE - PS_KNOB) / 3u ? (PS_MORE - PS_KNOB) / 3u : s[1];
        for (i = 0; i < n; i++) {
            uint32_t w = pr_r16(s + PS_KNOB + 3u * i), k = pr_knob_of(key, w & 0x1FFFu), v = s[PS_KNOB + 3u * i + 2u];
            if (k == K_PATTERN) v = PAT_OLD[v < 11u ? v : 0u];   /* (a v1 slot: the eleven patterns) */
            pr_knob_in(k, v, w >> 13);
        }
    }
    for (i = 0; i < ENG_TYPES && i < (s[2] ? s[2] : 3u); i++) {     /* (an engine newer than the preset: as at power-on) */
        for (j = 0; j < 4u; j++) { uint8_t v = s[ps_v(i) + j]; vknob[i][j] = v > V_MAX[i][j] ? V_MAX[i][j] : v; }
        edrive[i] = s[ps_ed(i)] > K_MAX[K_DRIVE] ? K_MAX[K_DRIVE] : s[ps_ed(i)];
    }
    for (i = 0; i < 4u; i++) {
        uint8_t top = ln_ms_max(i), d = s[PS_LN + i], m = s[PS_LN + 4u + i];
        ln_div[i] = d < DIVS ? d : (uint8_t)(DIVS - 1); ln_ms[i] = m > top ? top : m;
        {
            uint32_t y = s[PS_LN + 8u + i], q = y >> 4;     /* (LINE A: the ratio + 1 in the upper four bits) */
            ln_sync[i] = (y & 15u) == LS_A && i && q ? LS_A : y != 0;
            ln_ratio[i] = (uint8_t)(q && q <= RATIOS ? q - 1u : RATIO_1);
        }
        ln_rev[i] = s[PS_LN + 12u + i] != 0;
    }
    if (!sw_sync) sw_f16 = WX_BPM_F16 / (knob[K_TEMPO] + 40u);   /* (a clock followed keeps its tempo) */
    route_shown = knob[K_ROUTE];                        /* (a ROUTE turned to would set the lines' times to its own) */
    for (i = 0; i < MC_SLOTS * 4u; i++) {
        uint32_t k = v2 ? pr_knob_id(s[PS2_MCT + i]) : pr_knob_of(key, pr_r16(s + PS_MCT + 2u * i));
        int32_t d = (int8_t)s[(v2 ? PS2_MCD : PS_MCD) + i];
        if (k >= K_COUNT || sw_no_macro(k)) continue;
        mc_dest[MC_ROW(i / 4u)][i & 3u] = (uint8_t)k;
        mc_depth[MC_ROW(i / 4u)][i & 3u] = (int8_t)(d < -100 ? -100 : d > 100 ? 100 : d);
    }
    acc = 0; bits = 0; q = s + (v2 ? PS2_LP : PS_LP);
    for (i = 0; i < LP_MAX; i++) {
        uint32_t r;
        for (; bits < 18u; bits += 8u) acc |= (uint32_t)*q++ << bits;
        r = acc & 127u;
        lp_len[i] = (uint8_t)((acc >> 7 & 15u) + 1u);
        if (v3) { uint32_t v = acc >> 11 & 31u; lp_vel[i] = (uint8_t)((v > 20u ? 20u : v) * 127u / 20u); lp_vox[i] = (uint8_t)(acc >> 16 & 3u); }
        else { lp_vel[i] = (uint8_t)(acc >> 11 & 127u); lp_vox[i] = 0; }
        lp_root[i] = (uint8_t)(r >= 24u && r <= 96u ? r : 0u);
        acc >>= 18; bits -= 18u;
    }
    for (i = 0; i < 3u; i++) lp_vmask[i] = v3 ? pr_r16(s + PS3_VOX + 2u * i) : 0u;
    for (i = 0; v3 && !v5 && i < PS3_EXTRA_N; i++) if (s[PS3_EXTRA + i]) pr_knob_in(PR_EXTRA[i], s[PS3_EXTRA + i] - 1u, 0);
    lp_arm = 0; lp_live = 0; lp_over = 0; lp_skip = 0xFFu; rec_key_at = LP_MAX;
    lp_root_due = 1;                                    /* (playing: the bass in the loaded loop's key at the next 16th) */
    for (i = 0; i < BT_MAX; i++) { bt_note[i] = 0; bt_len[i] = 1u; bt_feel[i] = 0; }   /* BASS STEPS: a v6 slot's (older: none) */
    if (v6) {
        uint32_t last = 0, half = pr_r16(s + PS6_HALF) | (uint32_t)pr_r16(s + PS6_HALF + 2u) << 16, was = 0;
        acc = 0; bits = 0; q = s + PS6_BASS;
        for (i = 0; i < BT_NOTES; i++) {
            uint32_t at, nt, h = half >> i & 1u;
            for (; bits < 18u; bits += 8u) acc |= (uint32_t)*q++ << bits;
            at = 2u * (acc & 63u) + h; nt = acc >> 6 & 63u;
            if (!nt || (i && h == was && at <= last)) break;   /* (the list's end; each run in order, or it's not a list) */
            if (nt <= 37u) { bt_note[at] = (uint8_t)nt; bt_len[at] = (uint8_t)((acc >> 12 & 15u) + 1u); bt_feel[at] = (uint8_t)(acc >> 16 & 3u); }
            last = at; was = h; acc >>= 18; bits -= 18u;
        }
    }
    bt_arm = 0; bt_key = 0; bt_key_at = BT_MAX; bt_shown = 999u; bt_skip = 0xFFu; bt_mode_seen = knob[K_BS_MODE];
    sw_init_ms = 0;                                     /* (not "INIT" in the corner) */
}

/* ---- the copies ---- */

static int pr_read(uint32_t off, uint8_t *im)           /* 1: a whole image there, now in im */
{
    return !st_read(off, im, PR_LEN) && pr_r32(im) == PR_MAGIC && pr_r32(im + 8) == pr_crc(im, PR_LOG);
}
static int pr_put(uint32_t off, const uint8_t *im)      /* im into a sector, read back; 1: right */
{
    uint8_t b[128];
    uint32_t tries, i, j;
    for (tries = 0; tries < 2u; tries++) {
        fm1_wdt_feed();
        if (pr_erase(off) || pr_prog(off, im, PR_LEN)) continue;
        for (i = 0; i < PR_LEN; i += sizeof b) {
            if (st_read(off + i, b, sizeof b)) break;
            for (j = 0; j < sizeof b && b[j] == im[i + j]; j++) {}
            if (j < sizeof b) break;
        }
        if (i >= PR_LEN) return 1;
    }
    return 0;
}
static int pr_write(uint8_t *im)                        /* the sector, verified; 1: it is right */
{
    int ok;
    uint32_t n = 0;
    while (n < PR_LOG_N && im[PR_LOG + n] != 0xFFu) n++;   /* (what pr_seal, or a restored image, has in the log) */
    ok = pr_put(PR_MAIN, im);
    pr_log_n = n;
    pr_at = ok ? PR_MAIN : 0u;
    return ok;
}
static void pr_seal(uint8_t *im)                        /* the header and the log, for a write */
{
    pr_w32(im, PR_MAGIC); pr_w32(im + 4, pr_r32(im + 4) + 1u);
    im[12] = pr_start; im[13] = pr_last; im[14] = (uint8_t)((sw_vinyl > 3u && !sw_day ? 7u : sw_day | (sw_vinyl & 3u) << 1) | (knob[K_PR_MODE] & 3u) << 3 | (sw_ptime + 1u) << 5);   /* (older builds: 1 = DAY; PRESET LOAD in bits 3, 4; PAGE TIME 5, 6: not read by 1.0) */
    im[15] = (uint8_t)(sw_lights + 1u);                 /* LIGHTS + 1 (0, 0xFF: from before it) */
    { uint32_t i; for (i = 0; i < 4u; i++) im[PR_MO + i] = (uint8_t)(knob[PR_MK[i]] + 1u); for (i = 0; i < 10u; i++) pr_mk[i] = knob[PR_MK[i]]; }
    im[PR_MP] = (uint8_t)(1u + knob[K_MP_BASS] * MP_N + knob[K_MP_PAD]);
    im[PR_MP + 1u] = (uint8_t)(knob[K_MP_BCH] | knob[K_MP_PCH] << 4);
    im[PR_MP + 2u] = (uint8_t)(knob[K_MD_DRUMS] + 1u); im[PR_MP + 3u] = (uint8_t)(knob[K_MD_LANES] + 1u);
    memcpy(im + PR_MP + 4u, sw_dev_hash, 4); memcpy(pr_dh, sw_dev_hash, 4);
    { uint32_t i; for (i = 0; i < 4u; i++) im[PR_SF + i] = (uint8_t)(knob[K_SF_CRACKLE + i] + 1u); memcpy(pr_sf, knob + K_SF_CRACKLE, 4); }
    memset(im + PR_LOG, 0xFF, PR_LOG_N);
    {   uint32_t n = PR_LOG;                            /* the header is full, so these are the log's first records: */
        if (sw_dark) im[n++] = (uint8_t)(0x18u + sw_dark);   /* SCREEN OFF */
        if (sw_mark) im[n] = 0x1Fu;                     /* the oxherder on the label */
    }
    pr_w32(im + 8, pr_crc(im, PR_LOG));
}
/* a link to a key's action (FD_SPEED ..): past every setting's 13-bit key, so firmware without them (1.0) finds no such
 * setting and has the link OFF. FIXED: 0x2000 SPEED, 0x2001 THROW, 0x2002 HOLD, 0x2003 REVERSE */
#define PR_ACT 0x2000u
static void pr_links(uint8_t *im, const uint16_t *key)  /* the FADERS' links into the image */
{
    uint32_t i;
    for (i = 0; i < FD_SLOTS; i++) { im[16u + i] = fd_cc[i]; pr_w16(im + 48u + 2u * i, fd_tgt[i] < K_FD_SLOT ? key[fd_tgt[i]] : PR_ACT + fd_tgt[i] - K_FD_SLOT); }
}
static void pr_note(uint32_t v)                         /* a byte into the log (full: no more till it is cleared) */
{
    uint8_t b = (uint8_t)v;
    if (!pr_at && flash_ok) {                           /* nothing saved yet: an image without presets, to keep it in */
        uint8_t *im = cv_work();
        uint16_t key[K_FD_SLOT];
        memset(im, 0, PR_LEN);
        pr_keys(key);
        pr_links(im, key);
        pr_seal(im);
        (void)pr_write(im);
        return;
    }
    if (!pr_at || pr_log_n >= PR_LOG_N) return;
    (void)pr_prog(pr_at + PR_LOG + pr_log_n, &b, 1u);
    pr_log_n++;
}

/* an image from before PARTS: its MIDI OUT as it was (NOTES: OFF CHORDS +BASS +DRUMS +PAD, each with those before it;
 * BASS CH; the pad on CHORD CH + 1) as CHORDS OUT, PARTS and LANES: what went out goes out to all, Soft Wax's own sound
 * with it (BOTH), as before; the drums on GM CH 10 */
static void pr_migrate(const uint8_t *im)
{
    uint32_t notes = im[PR_MO + 1u] ? im[PR_MO + 1u] - 1u : 0u, bch = im[PR_MO + 3u] ? (im[PR_MO + 3u] - 1u) & 15u : 1u;
    if (im[PR_MO]) knob[K_MO_CLOCK] = (uint8_t)((im[PR_MO] - 1u) & 1u);
    if (im[PR_MO + 2u]) knob[K_MO_CH] = (uint8_t)((im[PR_MO + 2u] - 1u) & 15u);
    knob[K_MO_CHORDS] = (uint8_t)(notes >= 1u ? MO_ALL : MO_OFF);
    knob[K_LV_BASS] = knob[K_LV_PAD] = knob[K_LV_DRUM] = knob[K_LV_CHORD] = 7;   /* (an image from before PARTS: its LEVEL CC 7, as it was) */
    knob[K_MP_BASS] = (uint8_t)(notes >= 2u ? MP_BOTH : MP_SW); knob[K_MP_BCH] = (uint8_t)bch;
    knob[K_MD_DRUMS] = (uint8_t)(notes >= 3u ? MP_BOTH : MP_SW); knob[K_MD_LANES] = ML_GM + 9u;
    knob[K_MP_PAD] = (uint8_t)(notes >= 4u ? MP_BOTH : MP_SW); knob[K_MP_PCH] = (uint8_t)((knob[K_MO_CH] + 1u) & 15u);
}
static void pr_rec(uint32_t which, uint32_t v)          /* a PARTS record into the log (no room: kept at the next save) */
{
    if (!pr_at) { pr_note(0x22u + which); return; }      /* (nothing saved yet: pr_note writes the whole image, this in it) */
    if (pr_log_n + 3u > PR_LOG_N) return;
    pr_note(0x22u + which); pr_note(0x70u | (v >> 4 & 15u)); pr_note(0x70u | (v & 15u));
}

/* power-on, before the audio: what the sector holds. Only read: nothing is written at power-on but a log half full */
static void pr_boot(void)
{
    uint8_t *im = cv_work();                            /* (the screen's canvas, free between two drawings) */
    uint16_t key[K_FD_SLOT];
    uint32_t i;
    for (i = 0; i < 10u; i++) pr_mk[i] = knob[PR_MK[i]];   /* (as kept: power-on's, till the sector says otherwise) */
    memcpy(pr_dh, sw_dev_hash, 4);
    if (!flash_ok) return;
    if (!pr_read(PR_MAIN, im)) return;                  /* nothing saved yet (or torn) */
    pr_at = PR_MAIN;
    {   uint32_t b = im[14] == 0xFFu ? 0u : im[14];     /* (the look; PRESET LOAD: bits 3, 4, 0 in an image from before it) */
        sw_day = (b & 7u) == 1u; sw_vinyl = !(b & 1u) ? (uint8_t)(((b >> 1) & 3u) % VINYLS) : (b & 7u) == 7u && VINYLS > 4u ? 4u : 0u;   /* (7: the B side's MOSAIC) */
        knob[K_PR_MODE] = (uint8_t)((b >> 3) & 3u);
        if ((b >> 5) & 3u) sw_ptime = (uint8_t)(((b >> 5) & 3u) - 1u);   /* (0: an image from before it) */
    }
    if (im[15] && im[15] <= LIGHTS_N) sw_lights = (uint8_t)(im[15] - 1u);
    pr_start = im[12] > 2u ? 1u : im[12]; pr_last = im[13] < PR_SLOTS ? im[13] : 0u;   /* (2: RESUME; an older build reads it as LAST) */
    int16_t rec[14];                                    /* PARTS' log records: the last value of each (-1: none) */
    uint32_t old = !im[PR_MP] || im[PR_MP] == 0xFFu;    /* (an image from before PARTS: NOTES and BASS CH, pr_migrate) */
    for (i = 0; i < 14u; i++) rec[i] = -1;
    for (i = 0; i < PR_LOG_N && im[PR_LOG + i] != 0xFFu; i++) {
        uint32_t v = im[PR_LOG + i];
        if (v >= 0x22u && v < 0x30u) {                  /* a PARTS record: which, then two nibbles */
            if (i + 2u < PR_LOG_N && (im[PR_LOG + i + 1u] & 0xF0u) == 0x70u && (im[PR_LOG + i + 2u] & 0xF0u) == 0x70u)
                rec[v - 0x22u] = (int16_t)((im[PR_LOG + i + 1u] & 15u) << 4 | (im[PR_LOG + i + 2u] & 15u));
            i += 2u;
            continue;
        }
        if (v >= 0x40u && v < 0x70u && !old) continue; /* (an older build's MIDI OUT, over a header that has PARTS) */
        if (v < PR_SLOTS) pr_last = (uint8_t)v;
        else if ((v & 0xFEu) == 0x10u) pr_start = (uint8_t)(v & 1u);
        else if (v == 0x12u) pr_start = 2u;             /* POWER ON RESUME (older builds: not read) */
        else if ((v & 0xFEu) == 0x20u) sw_day = (uint8_t)(v & 1u);
        else if ((v & 0xFCu) == 0x30u) sw_vinyl = (uint8_t)(v & 3u);
        else if (v == 0x37u && VINYLS > 4u) sw_vinyl = 4u;   /* (the B side's MOSAIC; the A side: not read) */
        else if (v >= 0x34u && v < 0x34u + PTIMES) sw_ptime = (uint8_t)(v - 0x34u);   /* PAGE TIME (1.0: not read) */
        else if (v >= 0x38u && v < 0x38u + LIGHTS_N) sw_lights = (uint8_t)(v - 0x38u);   /* LIGHTS (older builds: not read) */
        else if (v >= 0x18u && v < 0x18u + DARK_N) sw_dark = (uint8_t)(v - 0x18u);   /* SCREEN OFF (older builds: not read) */
        else if ((v & 0xFEu) == 0x1Eu) sw_mark = (uint8_t)(v & 1u);   /* the oxherder on the label (older builds: not read) */
        else if ((v & 0xFCu) == 0x14u) knob[K_PR_MODE] = (uint8_t)(v & 3u);   /* PRESET LOAD (older builds: not read) */
        else if ((v & 0xFEu) == 0x40u) im[PR_MO] = (uint8_t)((v & 1u) + 1u);    /* MIDI OUT: over the header's */
        else if ((v & 0xFCu) == 0x44u) im[PR_MO + 1u] = (uint8_t)((v & 3u) + 1u);
        else if (v == 0x48u) im[PR_MO + 1u] = (uint8_t)(4u + 1u);   /* (+PAD) */
        else if ((v & 0xF0u) == 0x50u) im[PR_MO + 2u] = (uint8_t)((v & 15u) + 1u);
        else if ((v & 0xF0u) == 0x60u) im[PR_MO + 3u] = (uint8_t)((v & 15u) + 1u);
        else if (v >= 0x80u) im[PR_SF + ((v - 0x80u) >> 5)] = (uint8_t)((v & 31u) + 1u);   /* SURFACE */
    }
    pr_log_n = i > PR_LOG_N ? PR_LOG_N : i;
    if (old) pr_migrate(im);
    else {
        for (i = 0; i < 4u; i++)
            if (im[PR_MO + i]) knob[PR_MK[i]] = (uint8_t)(im[PR_MO + i] - 1u > K_MAX[PR_MK[i]] ? K_MAX[PR_MK[i]] : im[PR_MO + i] - 1u);
        knob[K_MP_BASS] = (uint8_t)(((im[PR_MP] - 1u) / MP_N) % MP_N); knob[K_MP_PAD] = (uint8_t)((im[PR_MP] - 1u) % MP_N);
        knob[K_MP_BCH] = (uint8_t)(im[PR_MP + 1u] & 15u); knob[K_MP_PCH] = (uint8_t)(im[PR_MP + 1u] >> 4);
        if (im[PR_MP + 2u]) knob[K_MD_DRUMS] = (uint8_t)((im[PR_MP + 2u] - 1u) % MP_N);
        if (im[PR_MP + 3u]) knob[K_MD_LANES] = (uint8_t)((im[PR_MP + 3u] - 1u) % ML_N);
        memcpy(sw_dev_hash, im + PR_MP + 4u, 4);
    }
    for (i = 0; i < 10u; i++) if (rec[i] >= 0) knob[PR_MK[i]] = (uint8_t)(rec[i] > K_MAX[PR_MK[i]] ? K_MAX[PR_MK[i]] : rec[i]);
    for (i = 0; i < 4u; i++) if (rec[10u + i] >= 0) sw_dev_hash[i] = (uint8_t)rec[10u + i];
    for (i = 0; i < 10u; i++) pr_mk[i] = knob[PR_MK[i]];
    memcpy(pr_dh, sw_dev_hash, 4);
    for (i = 0; i < 4u; i++)
        if (im[PR_SF + i]) knob[K_SF_CRACKLE + i] = (uint8_t)(im[PR_SF + i] - 1u > K_MAX[K_SF_CRACKLE + i] ? K_MAX[K_SF_CRACKLE + i] : im[PR_SF + i] - 1u);
    memcpy(pr_sf, knob + K_SF_CRACKLE, 4);
    sw_theme();
    for (i = 0; i < PR_SLOTS; i++) if (pr_tag_ok(im[PR_SLOT0 + i * PR_SLOT_LEN])) pr_used |= 1u << i;
    pr_keys(key);
    for (i = 0; i < FD_SLOTS; i++) {
        uint32_t w = pr_r16(im + 48u + 2u * i), k = w >= PR_ACT && w < PR_ACT + FD_ACTS ? K_FD_SLOT + w - PR_ACT : pr_knob_of(key, w);
        fd_cc[i] = k < K_COUNT && im[16u + i] < 128u ? im[16u + i] : 0xFFu;
        fd_tgt[i] = (uint8_t)(k < K_COUNT ? k : 0u);
    }
    knob[K_PR_SLOT] = pr_last; knob[K_PR_START] = pr_start;
    pr_wait = pr_start && (pr_used >> pr_last & 1u);    /* loaded at the first frame (the engine is not up yet; RESUME: then its copy) */
    if (pr_log_n >= PR_LOG_N / 2u) {                    /* the log half full: both copies again, it cleared */
        pr_seal(im);
        (void)pr_write(im);
    }
}
static uint8_t pr_pend_s[PR_SLOT_LEN] SW_LOW;          /* a save made while playing (pr_save, below) */
static int32_t pr_pend = -1;                            /* the slot waiting, or -1 */
static uint8_t pr_last_due, pr_mode_due;               /* POWER ON LAST's slot, PRESET LOAD: to the log once PLAY rests */
static uint32_t pr_playing(void);
static const uint8_t *pr_slot_at(uint32_t slot)         /* a slot's bytes (the image read into the canvas), or 0 */
{
    uint8_t *im = cv_work();
    const uint8_t *s = im + PR_SLOT0 + slot * PR_SLOT_LEN;
    if (slot < PR_SLOTS && pr_pend == (int32_t)slot) return pr_pend_s;   /* (saved while playing, not yet written) */
    if (slot >= PR_SLOTS || !pr_at || !pr_read(pr_at, im) || !pr_tag_ok(s[0])) return 0;
    return s;
}
static void pr_take_slot(uint32_t slot, const uint8_t *s)
{
    uint16_t key[K_FD_SLOT];
    pr_keys(key);
    pr_unpack(s, key);
    if (slot != pr_last) {                              /* (playing: logged once PLAY rests; a flash write stalls the sound) */
        pr_last = (uint8_t)slot;
        if (pr_playing()) pr_last_due = 1; else pr_note(slot);
    }
}
static int pr_load(uint32_t slot)
{
    const uint8_t *s = pr_slot_at(slot);
    if (!s) return 0;
    pr_take_slot(slot, s);
    return 1;
}
/* SAVE while the music plays: the erase stops the sound for 0.05 - 0.3 s (the flash can't be read meanwhile), so the
 * slot is packed now, as it sounds now, and written once PLAY has been stopped 1.5 s (Theo: a glitch on each save).
 * One waits at a time: a second slot saved meanwhile writes the first at once. A load of it reads the waiting copy */
static uint32_t pr_quiet_ms;                            /* PLAY stopped at (0: playing) */
static uint32_t pr_playing(void) { return sw_groove || sw_sync; }
static int pr_put_slot(uint32_t slot, const uint8_t *packed)   /* the sector with this slot, written now */
{
    uint8_t *im = cv_work();
    uint16_t key[K_FD_SLOT];
    if (pr_at) { if (!pr_read(pr_at, im)) return 0; }   /* (never over slots that can't be read now) */
    else memset(im, 0, PR_LEN);
    pr_keys(key);
    pr_links(im, key);
    if (packed) memcpy(im + PR_SLOT0 + slot * PR_SLOT_LEN, packed, PR_SLOT_LEN);
    else pr_pack(im + PR_SLOT0 + slot * PR_SLOT_LEN);
    pr_seal(im);
    return pr_write(im);
}
static uint8_t cmp_a[PR_SLOT_LEN] SW_POOL, cmp_b[PR_SLOT_LEN] SW_POOL;   /* COMPARE: as loaded or saved; yours meanwhile */
static uint8_t cmp_have, cmp_on, px_wait, px_have, px_cur = 0xFF;   /* (px_cur: the slot or sound last loaded or saved; 0xFF none) */
static uint8_t px_s[PR_SLOT_LEN] SW_POOL;               /* (BAR, GLIDE, MIX: the slot read when LOAD was turned, not on the line) */
static int pr_save(uint32_t slot)
{
    if (slot >= PR_SLOTS || !flash_ok) return 0;
    if (pr_pend >= 0 && (uint32_t)pr_pend != slot) {    /* another waits: it goes first (the sound stops for it) */
        uint32_t was = (uint32_t)pr_pend;
        pr_pend = -1;
        if (!pr_put_slot(was, pr_pend_s)) return 0;
    }
    pr_last = (uint8_t)slot;
    if (pr_playing()) {                                 /* kept as it sounds now, written on stop */
        pr_pack(pr_pend_s);
        pr_pend = (int32_t)slot;
        pr_used |= 1u << slot;
        memcpy(cmp_a, pr_pend_s, PR_SLOT_LEN); cmp_have = 1; cmp_on = 0; px_cur = (uint8_t)slot;   /* (COMPARE: the saved sound now) */
        return 2;
    }
    pr_pend = -1;
    if (!pr_put_slot(slot, 0)) return 0;
    pr_pack(cmp_a); cmp_have = 1; cmp_on = 0; px_cur = (uint8_t)slot;   /* (COMPARE: this is the saved sound now) */
    pr_used |= 1u << slot;
    return 1;
}
/* ---- the second sector (2026-12-23): LANE 2, LANE 3 and PAD and DRUM LEVEL CC, the device's, with no room left in
 * PR_MAIN's header; and POWER ON RESUME's copy of the sound you were working on. PR_MORE (0xF8000, free in Tessera Synth
 * and in Soft Wax; Reel's presets there too):
 *      0  64 records of 16 B, one after another, programmed without an erase; the last whole one of each kind counts.
 *         0x5D: PR2_K's ten values, then (1.1) CHORD CC and 1 to say it is there: 1.0's records hold 0 there, and
 *         1.0 reads the ten alone. 0x5C (1.1): CROW's and CROW 2's eight, then 1, then
 *         (1.2) CROW 3's two octaves, each + 1: 1.1's records hold 0 there (as played), and 1.1 reads the eight alone; 1.0 passes it over. 0x5E: RESUME's copy w is whole, its CRC-32 (pr_crc). A check byte last
 *   1024  RESUME's copies, five of 512 B (a slot, pr_pack), one after another
 *   3584  erased (the last 256 as PR_MAIN's)
 * Either part full: erased and begun again with what is now (the lanes, and the sound if RESUME). Written only while
 * stopped and rested (an erase, or even a write, stalls the sound). No 0x5D yet: the PAD and DRUM CCs take the BASS CC
 * the header kept (MIDI OUT's one LEVEL CC before) */
_Static_assert(K_CW_JFOCT == K_CW_OUT1 + 8u, "CROW 3 follows CROW 2 (the records go through the ten)");
#define PR2_TAG 0x5Du
#define PR2_WTAG 0x5Eu
#define PR2_CTAG 0x5Cu                                  /* (CROW's eight: K_CW_OUT1 ..) */
#define PR2_N 64u                                       /* (the records' 1024 B) */
#define PR2_W0 1024u
#define PR2_WN 5u                                       /* (RESUME's copies: 1024 + 5 x 512 = 3584) */
static const uint8_t PR2_K[10] = {K_LN_KCH, K_LN_SCH, K_LN_HCH, K_LN_PCH, K_LN_KNT, K_LN_SNT, K_LN_HNT, K_LN_PNT, K_LV_PAD, K_LV_DRUM};
static uint8_t pr2_kept[21];                            /* (PR2_K's, then CHORD CC, then CROW's eight, CROW 3's two) */
static uint32_t pr2_next = PR2_N, pr2_ms;              /* the next free record (PR2_N: full, or not read); when they last changed */
static uint32_t pr2_wnext = PR2_WN, pr2_wcrc, pr2_wseen, pr2_wms, pr2_wpack_ms;   /* RESUME: the next copy, the kept one's CRC; a change seen, since */
static uint8_t pr2_wok, pr2_wait;                       /* a whole copy kept (pr2_ws); to take at the first frame */
static uint8_t pr2_ws[PR_SLOT_LEN] SW_POOL;             /* RESUME's copy: read at power-on, packed to compare and write */
static const char *pr2_whose;                           /* another firmware's data in the sector: whose (0: ours, or empty). Nothing is written there until the player says so (pr_frame) */
static uint8_t pr2_go;                                  /* they did: begun afresh at the next quiet frame */
static uint8_t pr2_check(const uint8_t *r) { uint32_t i, c = 0x5Au; for (i = 0; i < 15u; i++) c = (c * 31u + r[i]) & 255u; return (uint8_t)c; }
static const char *pr2_look(void)                       /* Reel keeps its presets 1-4 there, Tessera MIDI a project's copy */
{
    uint8_t r[16];
    uint32_t i, j, any = 0;
    for (i = 0; i < PR2_N; i++) {
        if (st_read(PR_MORE + 16u * i, r, 16)) return 0;
        if (!i && pr_r32(r) == 0x31504C52u) return "REEL";   /* "RLP1" */
        if (r[0] >= PR2_CTAG && r[0] <= PR2_WTAG && r[15] == pr2_check(r)) return 0;
        for (j = 0; j < 16u; j++) any |= r[j] ^ 0xFFu;
        if (!i && !any) return 0;
    }
    return "ANOTHER";
}
static void pr2_boot(void)
{
    uint8_t r[16];
    uint32_t i, j, w = PR2_WN, wcrc = 0;
    pr2_whose = flash_ok ? pr2_look() : 0; pr2_go = 0;
    knob[K_LV_PAD] = knob[K_LV_DRUM] = knob[K_LV_CHORD] = knob[K_LV_BASS];   /* (none yet: the one CC they all had) */
    pr2_next = PR2_N; pr2_wnext = PR2_WN; pr2_wok = 0;
    if (flash_ok && !pr2_whose)
        for (i = 0; i < PR2_N; i++) {
            if (st_read(PR_MORE + 16u * i, r, 16)) break;
            if (r[0] == 0xFFu) { pr2_next = i; break; }     /* (erased: the end) */
            if (r[15] != pr2_check(r)) continue;            /* (torn: the one before counts) */
            if (r[0] == PR2_TAG) {
                for (j = 0; j < 10u; j++) knob[PR2_K[j]] = (uint8_t)(r[1 + j] > K_MAX[PR2_K[j]] ? K_MAX[PR2_K[j]] : r[1 + j]);
                knob[K_LV_CHORD] = r[12] == 1u ? (uint8_t)(r[11] > K_MAX[K_LV_CHORD] ? K_MAX[K_LV_CHORD] : r[11]) : knob[K_LV_BASS];   /* (1.0's: as the bass's) */
            }
            else if (r[0] == PR2_CTAG && r[9] == 1u) {
                for (j = 0; j < 8u; j++) knob[K_CW_OUT1 + j] = (uint8_t)(r[1 + j] > K_MAX[K_CW_OUT1 + j] ? 0u : r[1 + j]);   /* (one it doesn't know: OFF) */
                for (j = 0; j < 2u; j++) knob[K_CW_JFOCT + j] = (uint8_t)(r[10 + j] - 1u > 4u ? 2u : r[10 + j] - 1u);   /* (1.1's 0: as played) */
            }
            else if (r[0] == PR2_WTAG && r[1] < PR2_WN) { w = r[1]; wcrc = pr_r32(r + 2); }
        }
    if (pr2_next < PR2_N) pr2_wnext = w < PR2_WN ? w + 1u : 0u;   /* (a whole sector read: the copies go on after the last) */
    if (w < PR2_WN && !st_read(PR_MORE + PR2_W0 + PR_SLOT_LEN * w, pr2_ws, PR_SLOT_LEN) && pr_crc(pr2_ws, PR_SLOT_LEN) == wcrc && pr_tag_ok(pr2_ws[0])) {
        pr2_wok = 1; pr2_wcrc = pr2_wseen = wcrc;
    }
    pr2_wait = pr2_wok && pr_start == 2u;               /* (RESUME: the copy at the first frame, as LAST's load) */
    for (j = 0; j < 10u; j++) pr2_kept[j] = knob[PR2_K[j]];
    pr2_kept[10] = knob[K_LV_CHORD];
    for (j = 0; j < 10u; j++) pr2_kept[11 + j] = knob[K_CW_OUT1 + j];
}
static int pr2_rec(const uint8_t *r15)                  /* a record (its first 15 bytes) into the next place */
{
    uint8_t r[16];
    memcpy(r, r15, 15); r[15] = pr2_check(r);
    if (pr2_next >= PR2_N || pr_prog(PR_MORE + 16u * pr2_next, r, 16)) { pr2_next = PR2_N; return -1; }
    pr2_next++;
    return 0;
}
static void pr2_lanes_rec(uint32_t all)                /* the lanes' record if changed (all: anyway), CROW's if changed */
{
    uint8_t r[15];
    uint32_t j;
    uint32_t lanes = all, crow = 0;
    for (j = 0; j < 10u; j++) lanes |= pr2_kept[j] != knob[PR2_K[j]];
    lanes |= pr2_kept[10] != knob[K_LV_CHORD];
    for (j = 0; j < 10u; j++) crow |= all ? knob[K_CW_OUT1 + j] != (j < 8u ? 0u : 2u) : pr2_kept[11 + j] != knob[K_CW_OUT1 + j];
    memset(r, 0, sizeof r); r[0] = PR2_TAG;
    for (j = 0; j < 10u; j++) r[1 + j] = pr2_kept[j] = knob[PR2_K[j]];
    r[11] = pr2_kept[10] = knob[K_LV_CHORD]; r[12] = 1;
    if (lanes && pr2_rec(r)) return;
    if (!crow) return;                                  /* (CROW as kept, or all OFF in a fresh sector: no record of it) */
    memset(r, 0, sizeof r); r[0] = PR2_CTAG;
    for (j = 0; j < 8u; j++) r[1 + j] = pr2_kept[11 + j] = knob[K_CW_OUT1 + j];
    r[9] = 1;
    for (j = 0; j < 2u; j++) r[10 + j] = (uint8_t)((pr2_kept[19 + j] = knob[K_CW_JFOCT + j]) + 1u);
    (void)pr2_rec(r);
}
static int pr2_work_rec(void)                           /* pr2_ws (packed now) as the next copy, and its record */
{
    uint8_t r[15];
    uint32_t crc = pr_crc(pr2_ws, PR_SLOT_LEN);
    if (pr2_wnext >= PR2_WN || pr2_next >= PR2_N) return -1;
    if (pr_prog(PR_MORE + PR2_W0 + PR_SLOT_LEN * pr2_wnext, pr2_ws, PR_SLOT_LEN)) { pr2_wnext = PR2_WN; return -1; }
    memset(r, 0, sizeof r); r[0] = PR2_WTAG; r[1] = (uint8_t)pr2_wnext; pr_w32(r + 2, crc);
    if (pr2_rec(r)) return -1;
    pr2_wnext++; pr2_wok = 1; pr2_wcrc = pr2_wseen = crc;
    return 0;
}
static void pr2_fresh(void)                             /* erased: what is now, the lanes and (RESUME) the sound */
{
    if (pr_erase(PR_MORE)) { pr2_next = PR2_N; return; }
    pr2_next = 0; pr2_wnext = 0; pr2_wok = 0;
    pr2_lanes_rec(1);
    if (pr_start == 2u) { pr_pack(pr2_ws); (void)pr2_work_rec(); }
}
static int pr2_wants(void)                              /* something to keep there: a lane, a CC or CROW set, or RESUME */
{
    uint32_t j, diff = pr2_kept[10] != knob[K_LV_CHORD];
    for (j = 0; j < 10u; j++) diff |= pr2_kept[j] != knob[PR2_K[j]] || pr2_kept[11 + j] != knob[K_CW_OUT1 + j];
    return diff || pr_start == 2u;
}
static void pr2_frame(int quiet)                        /* each frame: a change rested 1.5 s (the sound: 10 s), stopped, goes in */
{
    uint32_t j, diff = 0;
    if (pr2_whose) {                                    /* not ours to write in: said once a change has rested, and nothing done */
        static uint32_t seen, ms;
        uint32_t sum = pr_start;
        for (j = 0; j < 10u; j++) sum = (sum * 31u + knob[PR2_K[j]]) * 31u + knob[K_CW_OUT1 + j];
        sum = sum * 31u + knob[K_LV_CHORD];
        if (!ms || sum != seen) { if (!ms) ms = 1u; else ms = fm1_ms | 2u; seen = sum; }
        else if (ms > 1u && fm1_ms - ms >= 1500u) { ms = 1u; if (pr2_wants()) { pr_msg = PM_UNKEPT; pr_msg_ms = fm1_ms; } }
        return;
    }
    if (pr2_go) { if (quiet && flash_ok) { pr2_go = 0; pr2_fresh(); } return; }
    for (j = 0; j < 10u; j++) diff |= pr2_kept[j] != knob[PR2_K[j]];
    diff |= pr2_kept[10] != knob[K_LV_CHORD];
    for (j = 0; j < 10u; j++) diff |= pr2_kept[11 + j] != knob[K_CW_OUT1 + j];
    if (!diff) pr2_ms = 0;
    else if (!pr2_ms) pr2_ms = fm1_ms ? fm1_ms : 1u;
    if (!quiet || !flash_ok) return;
    if (diff && fm1_ms - pr2_ms >= 1500u) {
        pr2_ms = 0;
        if (pr2_next >= PR2_N) pr2_fresh(); else pr2_lanes_rec(0);
        return;
    }
    if (pr_start != 2u || fm1_ms - pr2_wpack_ms < 1000u) return;   /* RESUME: the sound packed once a second, kept 10 s after it last changed */
    pr2_wpack_ms = fm1_ms;
    pr_pack(pr2_ws);
    {   uint32_t crc = pr_crc(pr2_ws, PR_SLOT_LEN);
        if (pr2_wok && crc == pr2_wcrc) { pr2_wms = 0; return; }   /* (as kept) */
        if (crc != pr2_wseen || !pr2_wms) { pr2_wseen = crc; pr2_wms = fm1_ms ? fm1_ms : 1u; return; }
        if (fm1_ms - pr2_wms < 10000u) return;
        pr2_wms = 0;
        if (pr2_wnext >= PR2_WN || pr2_next >= PR2_N) pr2_fresh(); else (void)pr2_work_rec();
    }
}
static void pr_pend_frame(void)                         /* each frame: a save waiting goes in 1.5 s after a stop */
{
    if (pr_playing()) { pr_quiet_ms = 0; return; }
    if (!pr_quiet_ms) pr_quiet_ms = fm1_ms ? fm1_ms : 1u;
    if (pr_pend >= 0 && fm1_ms - pr_quiet_ms >= 1500u) {
        uint32_t slot = (uint32_t)pr_pend;
        pr_pend = -1;
        pr_msg = pr_put_slot(slot, pr_pend_s) ? PM_SAVED : PM_FAILED;   /* (it waited: now it says so, wherever you are) */
        pr_msg_slot = (uint8_t)slot; pr_msg_ms = fm1_ms;
    }
    pr2_frame(fm1_ms - pr_quiet_ms >= 1500u);
    if (fm1_ms - pr_quiet_ms >= 1500u) {               /* (the log's waiting bytes, Theo 2026-12-22: a glitch each while playing) */
        if (pr_last_due) { pr_last_due = 0; pr_note(pr_last); }
        if (pr_mode_due) { pr_mode_due = 0; pr_note(0x14u | (knob[K_PR_MODE] & 3u)); }
    }
}

/* ---- the backup (the install page; any SysEx tool): F0 7D 'S' 'W' cmd .. F7, 7 bits a byte ----
 * The page asks, the FM-1 answers, one message at a time:
 *   01                 the whole sector, please   -> 10 n (n chunks follow; 0: nothing saved yet), then 11 i data each
 *   02 i data          chunk i of an image to restore  -> 12 i
 *   03                 written as one, if it is whole and sound -> 13 r (0 written; 1 not whole or not sound, nothing
 *                      written; 2 the flash refused it, 3 no flash)
 * A chunk: 56 bytes of the image, packed 7 bits a byte, the lowest first (pack7 in the page's fm1ota.js): 64 bytes. A
 * backup file is the restore's own messages (02 .. 02, 03), so any SysEx tool can send it back. Written whole or not at
 * all: the image's CRC checked first; the sector then as a save writes it, verified */
#define PR_BK 56u
#define PR_BK_N ((PR_LEN + PR_BK - 1u) / PR_BK)
static uint8_t pr_bk[PR_BK_N * PR_BK] REC_POOL;        /* the image on its way out or in */
static uint8_t pr_bk_got[(PR_BK_N + 7u) / 8u];          /* restore: the chunks in */
static uint32_t pr_bk_out = PR_BK_N;                     /* backup: the next chunk to send (PR_BK_N: none) */
static uint32_t pr_restored;                             /* (the tests) */
static void pr_sx_send(uint32_t cmd, const uint8_t *d, uint32_t n)   /* F0 7D 'S' 'W' cmd d.. F7 */
{
    uint8_t m[80];
    uint32_t i, k = 5;
    m[0] = 0xF0; m[1] = 0x7D; m[2] = 'S'; m[3] = 'W'; m[4] = (uint8_t)cmd;
    for (i = 0; i < n && k < sizeof m - 1u; i++) m[k++] = d[i] & 0x7Fu;
    m[k++] = 0xF7;
    (void)ota_wire_send(m, k);
}
static void pr_chunk_out(uint32_t c)
{
    uint8_t d[1u + 64u];
    uint32_t i, acc = 0, nb = 0, k = 1;
    d[0] = (uint8_t)c;
    for (i = 0; i < PR_BK; i++) {
        acc |= (uint32_t)pr_bk[c * PR_BK + i] << nb; nb += 8u;
        while (nb >= 7u) { d[k++] = (uint8_t)(acc & 0x7Fu); acc >>= 7; nb -= 7u; }
    }
    if (nb) d[k++] = (uint8_t)(acc & 0x7Fu);
    pr_sx_send(0x11u, d, k);
}
static void pr_sysex(void)                               /* main loop (pr_frame): a message waiting, the backup going out */
{
    uint32_t n = sw_sx_n, i;
    if (n) {
        const uint8_t *m = sw_sx + 3;                    /* (after 7D 'S' 'W') */
        uint32_t cmd = n > 3u ? m[0] : 0u;
        if (cmd == 0x01u) {
            uint8_t r = 0;
            pr_bk_out = PR_BK_N;
            if (flash_ok && pr_at && pr_read(pr_at, pr_bk)) { memset(pr_bk + PR_LEN, 0, sizeof pr_bk - PR_LEN); r = PR_BK_N; pr_bk_out = 0; }
            pr_sx_send(0x10u, &r, 1);
        } else if (cmd == 0x02u && n == 3u + 2u + 64u && m[1] < PR_BK_N) {
            uint32_t c = m[1], acc = 0, nb = 0, k = 0;
            if (!c) memset(pr_bk_got, 0, sizeof pr_bk_got);
            pr_bk_out = PR_BK_N;                         /* (a backup going out stops) */
            for (i = 0; i < 64u && k < PR_BK; i++) {
                acc |= (uint32_t)(m[2 + i] & 0x7Fu) << nb; nb += 7u;
                if (nb >= 8u) { pr_bk[c * PR_BK + k++] = (uint8_t)acc; acc >>= 8; nb -= 8u; }
            }
            pr_bk_got[c >> 3] |= (uint8_t)(1u << (c & 7u));
            { uint8_t a = (uint8_t)c; pr_sx_send(0x12u, &a, 1); }
        } else if (cmd == 0x03u) {
            uint8_t r = flash_ok ? 0u : 3u;
            for (i = 0; !r && i < PR_BK_N; i++) if (!(pr_bk_got[i >> 3] >> (i & 7u) & 1u)) r = 1;
            if (!r && (pr_r32(pr_bk) != PR_MAGIC || pr_r32(pr_bk + 8) != pr_crc(pr_bk, PR_LOG))) r = 1;
            if (!r) {
                if (!pr_write(pr_bk)) r = 2;
                else { pr_used = 0; pr_boot(); pr_wait = 0; pr_restored++; }   /* (the sound playing stays) */
            }
            memset(pr_bk_got, 0, sizeof pr_bk_got);
            pr_sx_send(0x13u, &r, 1);
        }
        RING_PUBLISH();
        sw_sx_n = 0;
    }
    while (pr_bk_out < PR_BK_N && so_w - so_r + 24u <= SXQ) pr_chunk_out(pr_bk_out++);   /* (24 packets a chunk: as there is room, never waiting) */
}

/* PRESET LOAD (LANES, the device's; Theo 2026-12-22): how a preset comes in while PLAY runs. CUT at once, as ever. BAR
 * on the next bar line. GLIDE on the bar line too, the dials sliding from where they were over that bar (lists jump).
 * MIX on the bar line, the stabs, bass and pad faded out over the bar's last beat (px_xg) and cut there (EV_XCUT), the
 * old kit playing on under the new drums and fading over two bars (d2). Stopped: at once (GLIDE over 2 s). The swap is
 * made by the main loop up to ~23 ms before the line (its frames are 16 ms), or at once if a frame came late */
static uint32_t px_slot, px_bar;
static void px_take(uint32_t slot)                      /* the load itself (a built-in sound; an empty slot: INIT) */
{
    un_load_keep();                                     /* (UNDO: the sound before it; an empty slot's INIT keeps its own) */
    if (slot >= PR_SLOTS) { snd_load(slot - PR_SLOTS); pr_msg = PM_LOADED; }
    else if (pr_used >> slot & 1u) {
        if (px_have) { pr_take_slot(slot, px_s); pr_msg = PM_LOADED; }   /* (read already: no flash on the bar line) */
        else pr_msg = pr_load(slot) ? PM_LOADED : PM_NOLOAD;
    } else { un_init(); pr_msg = PM_INIT; }
    px_have = 0;
    px_cur = pr_msg == PM_NOLOAD ? px_cur : pr_msg == PM_INIT ? 0xFF : (uint8_t)slot;
    sw_apply();                                         /* (settled first: VOICE's four come from the new engine's own) */
    pr_pack(cmp_a); cmp_have = 1; cmp_on = 0;
    pr_msg_slot = (uint8_t)slot; pr_msg_ms = fm1_ms;
}
static const char *pr_slot_state(uint32_t k)            /* PRESET's value: the one last loaded or saved, as it was, or changed since */
{
    if (k != px_cur || !cmp_have || px_wait) return "";
    pr_pack(px_s);                                      /* (px_s: free while no load waits) */
    return memcmp(px_s, cmp_a, PR_SLOT_LEN) ? " EDITED" : " LOADED";
}
static void px_glide(uint32_t ms) { memcpy(gl_from, sw_kf, sizeof gl_from); gl_ms = fm1_ms; gl_len = ms ? ms : 1u; gl_on = 1; }
static uint32_t px_left(void)                           /* samples to the next bar line */
{
    uint32_t f = sw_f16, q = sw_q8 < f ? sw_q8 : f;
    return ((15u - (sw_step & 15u)) * f + (f - q)) >> 8;
}
static void px_frame(void)
{
    uint32_t mode, left, beat;
    if (!px_wait) return;
    if (pr_msg == PM_ATBAR) pr_msg_ms = fm1_ms;         /* (AT BAR stays until the bar: a slow one is longer than 1.5 s) */
    mode = knob[K_PR_MODE] < PX_MODES ? knob[K_PR_MODE] : PX_CUT;
    left = px_left(); beat = (4u * sw_f16) >> 8;
    if (!sw_groove || (int32_t)(sw_bars - px_bar) >= 0 || (sw_bars + 1u == px_bar && left < 1000u)) {
        if (mode == PX_GLIDE) px_glide((uint32_t)((float)(16u * sw_f16) * (1000.0f / (256.0f * WX_SRF))));
        if (mode == PX_MIX) {                           /* the old kit as it is, its hits from its settings now */
            dr_now(&d2_set); memcpy(&d2, &E.drums, sizeof d2);
            d2.thrown = 0; d2_lvl = E.drums.level; d2_bar = px_bar; d2_pend = 0;
            ev_put(EV_XCUT, d2_set.bank && sw_groove && !(mu_on & MU_DRUMS) ? 1u : 0u);
        }
        px_wait = 0; px_xg = 1.0f;
        px_take(px_slot);
    } else if (mode == PX_MIX && sw_bars + 1u == px_bar)   /* the bar before: its last beat fades them out */
        px_xg = left >= beat ? 1.0f : left < 1500u ? 0.0f : (float)(left - 1500u) / (float)(beat - 1500u);
}

/* the PRESETS page (main loop, before the knobs are read): LOAD and SAVE turned right, POWER ON turned */
static void pr_frame(void)
{
    static uint8_t mode_kept = 0xFF;
    static uint32_t turn_ms;                            /* (one turn's detents, up to 0.25 s apart, count once) */
    uint32_t now = fm1_ms, slot = knob[K_PR_SLOT], own = slot < PR_SLOTS;   /* (else a built-in sound: sounds.c) */
    if (pr_wait) {                                      /* POWER ON: LAST (COMPARE and PRESET's LOADED have it) */
        pr_wait = 0;
        if (pr_load(slot)) { sw_apply(); pr_pack(cmp_a); cmp_have = 1; px_cur = (uint8_t)slot; }
    }
    if (pr2_wait) {                                     /* POWER ON: RESUME, the sound as it was (after the slot: COMPARE has it) */
        uint16_t key[K_FD_SLOT];
        pr2_wait = 0;
        pr_keys(key); pr_unpack(pr2_ws, key); sw_apply();   /* (PRESET: EDITED, against the slot) */
    }
    pr_pend_frame();
    pr_sysex();
    if (slot != pr_shown) { pr_shown = slot; pr_msg = 0; }
    if (mode_kept == 0xFF) mode_kept = knob[K_PR_MODE];
    else if (knob[K_PR_MODE] != mode_kept) { mode_kept = knob[K_PR_MODE]; pr_mode_due = 1; }   /* (logged once PLAY rests 1.5 s) */
    if (knob[K_PR_LOAD] != 1u) {                       /* right: LOAD; left: COMPARE */
        uint32_t again = now - turn_ms < 250u, right = knob[K_PR_LOAD] > 1u;
        knob[K_PR_LOAD] = 1; turn_ms = now;
        if (again) {}
        else if (right) {                               /* (an empty slot: INIT, Theo 2026-12-22; UNDO takes it back) */
            uint32_t mode = knob[K_PR_MODE] < PX_MODES ? knob[K_PR_MODE] : PX_CUT;
            if (mode == PX_CUT || !sw_groove) {
                if (mode == PX_GLIDE) px_glide(2000u);
                px_take(slot);
            } else {                                    /* (read now, while turning: the line only unpacks it) */
                const uint8_t *ps = slot < PR_SLOTS && (pr_used >> slot & 1u) ? pr_slot_at(slot) : 0;
                px_have = 0;
                if (ps) { memcpy(px_s, ps, PR_SLOT_LEN); px_have = 1; }
                px_wait = 1; px_slot = slot; px_bar = sw_bars + 1u; pr_msg = PM_ATBAR;
            }
            pr_msg_ms = fm1_ms;
            sw_turned = K_PR_LOAD + 1u; sw_turned_ms = fm1_ms;
        } else if (cmp_have && !px_wait) {              /* COMPARE: the sound as loaded or saved, then yours again */
            uint16_t key[K_FD_SLOT];
            pr_keys(key);
            if (!cmp_on) { pr_pack(cmp_b); pr_unpack(cmp_a, key); cmp_on = 1; pr_msg = PM_SAVEDV; }
            else { pr_unpack(cmp_b, key); cmp_on = 0; pr_msg = PM_EDITED; }
            sw_apply();                                 /* (VOICE's four from the engine's own, at once) */
            pr_msg_ms = fm1_ms;
            sw_turned = K_PR_LOAD + 1u; sw_turned_ms = fm1_ms;
        } else if (!px_wait) { pr_msg = PM_NOCMP; pr_msg_ms = fm1_ms; }   /* (nothing loaded or saved yet) */
    }
    px_frame();
    if (pr2_whose && pr_msg == PM_SAVED && sw_page == PG_PRESETS && now - pr_msg_ms >= 1500u && now - pr_msg_ms < 3000u && pr2_wants()) { pr_msg = PM_ALIEN; pr_msg_ms = now; }   /* the preset is in; the rest would go over another firmware's data: SAVE again says yes */
    if (knob[K_PR_SAVE]) {                              /* "SURE?"; again within 1.5 s: saved */
        uint32_t again = now - turn_ms < 250u;
        knob[K_PR_SAVE] = 0; turn_ms = now;
        if (!again && own) {
            if (pr_msg == PM_ALIEN && now - pr_msg_ms < pr_msg_len()) { pr2_whose = 0; pr2_go = 1; pr_msg = PM_OURS; }
            else if (pr_msg == PM_SURE && now - pr_msg_ms < 1500u) { int r = pr_save(slot); pr_msg = r == 2 ? PM_LATER : r ? PM_SAVED : PM_FAILED; }
            else pr_msg = PM_SURE;
            pr_msg_slot = (uint8_t)slot; pr_msg_ms = fm1_ms;
            sw_turned = K_PR_SAVE + 1u; sw_turned_ms = fm1_ms;
            turn_ms = fm1_ms;
        } else if (!again) { pr_msg = PM_LOCKED; pr_msg_ms = fm1_ms; }   /* (a built-in sound) */
    }
    if (knob[K_PR_START] != pr_start) { pr_start = knob[K_PR_START]; pr_note(0x10u | pr_start); }
    {   /* MIDI OUT, PARTS, LANES: kept once a change has rested 1.5 s (a channel turned through: one record, not sixteen);
         * the devices' numbers at once */
        static uint8_t seen[10] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        uint8_t cur[10];
        uint32_t i;
        for (i = 0; i < 10u; i++) cur[i] = knob[PR_MK[i]];
        if (memcmp(seen, cur, 10)) { memcpy(seen, cur, 10); pr_mo_ms = fm1_ms; }
        else if (memcmp(pr_mk, seen, 10) && fm1_ms - pr_mo_ms >= 1500u)
            for (i = 0; i < 10u; i++) if (pr_mk[i] != seen[i]) { pr_mk[i] = seen[i]; pr_rec(i, seen[i]); }
        for (i = 0; i < 4u; i++) if (pr_dh[i] != sw_dev_hash[i]) { pr_dh[i] = sw_dev_hash[i]; pr_rec(10u + i, sw_dev_hash[i]); }
    }
    {   /* SURFACE: the same, 0x80 + 32 a knob | its value */
        static uint8_t seen[4] = {0xFF, 0xFF, 0xFF, 0xFF};
        uint32_t i;
        if (memcmp(seen, knob + K_SF_CRACKLE, 4)) { memcpy(seen, knob + K_SF_CRACKLE, 4); pr_sf_ms = fm1_ms; }
        else if (memcmp(pr_sf, seen, 4) && fm1_ms - pr_sf_ms >= 1500u)
            for (i = 0; i < 4u; i++) if (pr_sf[i] != seen[i]) { pr_sf[i] = seen[i]; pr_note(0x80u + 32u * i + seen[i]); }
    }
}
