/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax, the screen: the record in Tessera's look (WAX_B 1: softwax.c; once "the B side"). It takes rec_strip's place and
 * reads the same Record; the sound, the settings and the presets are the A side's.
 *
 * Everything sits on Tessera's 120 x 120 grid, a cell 2 x 2 px, one 5 x 7 face, flat inks. The A side's grain becomes fills: a
 * loud echo solid, a fading one striped, then dotted, then a thin line, then the bare groove. The page's four knobs are in the
 * corners, Tessera's (an amount a dial, a choice its word in a box); the one turning shows its value on the label. STEPS and
 * BSTEP keep the A side's way: the whole record, its label with it, turns to bring the place under the needle.
 * ECHO, LINES and BASS have a picture (DUB, the page to ride, keeps the record: Theo, 2026-12-26): turning one of their knobs opens the page, the row of four over it, and then the record is
 * back. The setup pages are Tessera's too: the row of four, a list. Drawn a half at a time (y0 0, 120), as rec_strip is. */
enum { WB_BG, WB_INK, WB_DIM, WB_FAINT, WB_LINE, WB_LINED = WB_LINE + 4, WB_N = WB_LINED + 4 };
static uint16_t *wb_p; static int wb_y0;               /* the half being drawn: its pixels, its first row, cells */
static uint16_t wb_c[WB_N];                             /* the inks, as the panel takes them; a line's own (A .. D) and its dim */
static uint16_t wb_pol[1653] REC_LOW;                   /* a cell of an eighth of the disc: its angle (1024 a turn), its distance (quarter cells) << 8 */
static uint8_t wb_have;
#if WB_STRIPS
static uint16_t wb_shade[4][8];                         /* the strips: a line's ink at 1/8 .. 8/8 over the ground (Andamento's greys) */
#endif
static const uint8_t WB_R[4] = {49, 42, 35, 28};        /* A .. D, five cells wide */
#define WB_C 60

static uint16_t wb_mix(uint32_t a, uint32_t b, uint32_t k)   /* k / 8 of a over b (RGB565), byte-swapped for the panel */
{
    uint32_t r = ((a >> 11) * k + (b >> 11) * (8u - k)) >> 3, g = ((a >> 5 & 63u) * k + (b >> 5 & 63u) * (8u - k)) >> 3, l = ((a & 31u) * k + (b & 31u) * (8u - k)) >> 3;
    return swap16((uint16_t)(r << 11 | g << 5 | l));
}
static void wb_inks(void)
{
    static const uint16_t MOS[4] = {RGB(0xFF, 0xD0, 0x20), RGB(0x88, 0xC0, 0xFF), RGB(0xFF, 0x58, 0xB0), RGB(0x60, 0xFF, 0x80)};   /* (Tessera's) */
    const uint32_t v = sw_day ? 0u : sw_vinyl % VINYLS, ink = T_THEME, bg = T_BG;
    uint32_t i;
    wb_c[WB_BG] = swap16((uint16_t)bg); wb_c[WB_INK] = swap16((uint16_t)ink); wb_c[WB_DIM] = wb_mix(ink, bg, 5); wb_c[WB_FAINT] = wb_mix(ink, bg, 3);
    for (i = 0; i < 4u; i++) {
        const uint32_t c = v == WB_MOSAIC ? MOS[i] : v ? VINYL_INK[v] : ink;
        wb_c[WB_LINE + i] = swap16((uint16_t)c); wb_c[WB_LINED + i] = wb_mix(c, bg, 5);
#if WB_STRIPS
        { uint32_t k; for (k = 1; k <= 8u; k++) wb_shade[i][k - 1u] = wb_mix(c, bg, k); }
#endif
    }
}
static void wb_px(int x, int y, uint32_t c)
{
    uint16_t *p;
    y -= wb_y0;
    if ((unsigned)x >= 120u || (unsigned)y >= 60u) return;
    p = wb_p + y * 480 + x * 2;
    p[0] = p[1] = p[240] = p[241] = wb_c[c];
}
static void wb_box(int x, int y, int w, int h, uint32_t c) { int i, j; for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) wb_px(i, j, c); }
static void wb_frame(int x, int y, int w, int h, uint32_t c) { wb_box(x, y, w, 1, c); wb_box(x, y + h - 1, w, 1, c); wb_box(x, y, 1, h, c); wb_box(x + w - 1, y, 1, h, c); }
static int wb_tw(const char *s) { const int n = (int)str_len(s); return n ? 6 * n - 1 : 0; }
static int wb_font(const char *s, int x, int y)         /* the text's cell at x, y from its top left */
{
    uint32_t ch;
    if (x < 0 || y < 0 || y > 6 || x % 6 == 5 || x / 6 >= (int)str_len(s)) return 0;
    ch = (uint8_t)s[x / 6];
    return MO_FONT[(ch < 32u || ch > 122u ? '?' : ch) - 32u][y] >> (4 - x % 6) & 1;
}
#ifdef WB_CHECK                                         /* the PC's tests alone: every word and box as it is asked for, what a word was before it was cut */
static void (*wb_say)(int x, int y, int w, int h, const char *s);
static void (*wb_cut)(const char *from, const char *to);
static uint32_t wb_marks, wb_mark;                      /* the pages the foot last showed, and which */
#define WB_SAY(x, y, w, h, s) do { if (wb_say && !wb_y0) wb_say(x, y, w, h, s); } while (0)
#define WB_CUT_(from, to) do { if (wb_cut && !wb_y0) wb_cut(from, to); } while (0)
#else
#define WB_SAY(x, y, w, h, s) ((void)0)
#define WB_CUT_(from, to) ((void)0)
#endif
static void wb_text(int x, int y, const char *s, uint32_t c)
{
    int r, b;
    WB_SAY(x, y, wb_tw(s), 7, s);
    if (y + 7 <= wb_y0 || y >= wb_y0 + 60) return;
    for (; *s; s++, x += 6) {
        uint32_t ch = (uint8_t)*s;
        if (ch < 32u || ch > 122u) ch = '?';
        for (r = 0; r < 7; r++) for (b = 0; b < 5; b++) if (MO_FONT[ch - 32u][r] & (16u >> b)) wb_px(x + b, y + r, c);
    }
}
static void wb_tag(int x, int y, const char *s, uint32_t c) { wb_box(x - 1, y - 1, wb_tw(s) + 2, 9, c); wb_text(x, y, s, WB_BG); }
static int strcmp_(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a != *b; }
/* words too long for their place, and what they are there (a vowel or two gone reads worse: NRML). On the label they are whole */
static const char *const WB_SHORT[][2] = {
    {"SYNCED", "SYNC"}, {"NORMAL", "NORM"}, {"REVERSE", "REV"}, {"HOLD+R", "H+R"}, {"BURN+R", "B+R"}, {"HOLD+P", "H+P"}, {"BURN+P", "B+P"},
    {"CASCADE", "CASC"}, {"ADRIFT", "DRIFT"}, {"DIGITAL", "DIGI"}, {"QUARTAL", "QUART"}, {"MIXOLYD", "MIXO"}, {"HARMMIN", "H MIN"}, {"PENTMIN", "P MIN"}, {"PENTMAJ", "P MAJ"},
    {"SEMI UP", "SEMI+"}, {"SEMI DN", "SEMI-"}, {"LEGATO", "LEG"}, {"RELEASE", "REL"}, {"ENV AMT", "ENV"}, {"P LEVEL", "P LEV"}, {"CLEAR?", "CLR?"}, {"TURN >", "TURN"}, {"RESUME", "RSUM"}, {"ON STOP", "STOP"}, {"AT BAR", "BAR"}, {"EDITED", "EDIT"}, {"LOADED", "DONE"}, {"LOCKED", "LOCK"},
    {"FAILED", "FAIL"}, {"SAVED", "SAVE"}, {"GEN ONLY", "GEN"}, {"STEPS", "STEP"}, {"PEDAL", "PEDL"}, {"1 BAR/2", "BAR/2"}, {"1 BAR/4", "BAR/4"}, {"1 BAR/8", "BAR/8"}, {"SURE?", "SURE"}, {"EMPTY", "NONE"}, {"NOT SUB", "-"}, {"NOT HOLD", "-"}};
static void wb_fit_(char *d, const char *s, uint32_t m, int gap)   /* s in m letters (gap: its spaces kept): a unit loses its end, a word its vowels, the last first, never its number */
{
    uint32_t n = 0, i, j;
    if (str_len(s) <= m) { str_cpy(d, s, 16); return; }  /* (it fits: as it is, its spaces too) */
    for (i = 0; i < sizeof WB_SHORT / sizeof *WB_SHORT; i++) if (!strcmp_(s, WB_SHORT[i][0]) && str_len(WB_SHORT[i][1]) <= m) { str_cpy(d, WB_SHORT[i][1], 16); return; }
    if (s[0] == '1' && s[1] == '/') {                    /* a time halved to fit the echo (1/2D/2): the time it is, 1/4D */
        uint32_t v = 0, f = 0, e;
        char c = 0;
        for (i = 2; s[i] >= '0' && s[i] <= '9'; i++) v = v * 10u + (uint32_t)(s[i] - '0');
        if (s[i] == 'D' || s[i] == 'T') c = s[i++];
        if (s[i] == '/') for (i++; s[i] >= '0' && s[i] <= '9'; i++) f = f * 10u + (uint32_t)(s[i] - '0');
        if (f && !s[i]) { str_cpy(d, "1/", 3); fmt_int(d + 2, (int32_t)(v * f)); e = str_len(d); d[e] = c; d[e + 1u] = 0; return; }
    }
    n = str_len(s);
    if (n == m + 1u && s[0] >= '0' && s[0] <= '9' && s[n - 1u] == 'S' && s[n - 2u] != 'M' && s[n - 2u] != ' ') { str_cpy(d, s, 16); d[m] = 0; return; }   /* 16 BARS: 16 BAR */
    n = 0;
    for (; *s && n < 15u; s++) if (gap || *s != ' ') d[n++] = *s;
    d[n] = 0;
    if (n <= m) return;
    for (i = n; i && d[i - 1u] >= '0' && d[i - 1u] <= '9'; i--) {}
    if (i && i < n && d[0] >= 'A' && n - i < m) {                   /* AUTO 74: AUT74 */
        for (j = m - (n - i); d[i]; ) d[j++] = d[i++];
        d[j] = 0;
        return;
    }
    if ((d[0] >= '0' && d[0] <= '9') || d[0] == '+' || d[0] == '-' || d[0] == '.') {
        for (i = 0; d[i]; i++) if (d[i] == 'K' && d[i + 1u] == 'H') { d[i + 1u] = 0; n = i + 1u; break; }   /* 1.1 KHZ: 1.1K */
        if (n > m && d[n - 1u] == 'Z' && d[n - 2u] == 'H') d[n -= 2u] = 0;                                 /* 400 HZ: 400 */
#if WB_STRIPS
        if (n > m && n == 5u && d[1] == '.' && d[3] == 'M' && d[4] == 'S') {                               /* 1.2 MS: 1MS (the row of four's four letters: not .08S) */
            const uint32_t c = (uint32_t)(d[0] - '0') + (d[2] >= '5');
            d[0] = (char)('0' + c % 10u); d[1] = 0;
            if (c == 10u) str_cpy(d, "10", 3);
            str_cpy(d + str_len(d), "MS", 3); return;
        }
#endif
        if (n > m && n == 5u && d[4] == 'S' && d[3] == 'M' && d[0] <= '9') {                               /* 256 MS: .26S */
            uint32_t c = ((uint32_t)(d[0] - '0') * 100u + (uint32_t)(d[1] - '0') * 10u + (uint32_t)(d[2] - '0') + 5u) / 10u;
            if (c > 99u) c = 99u;
            d[0] = '.'; d[1] = (char)('0' + c / 10u); d[2] = (char)('0' + c % 10u); d[3] = 'S'; d[4] = 0; return;
        }
        if (n > m && n == 5u && d[2] == '.' && d[4] == '%') {                                              /* 61.8%: 62% */
            const uint32_t c = (uint32_t)(d[0] - '0') * 10u + (uint32_t)(d[1] - '0') + (d[3] >= '5');
            d[0] = (char)('0' + c / 10u % 10u); d[1] = (char)('0' + c % 10u); d[2] = '%'; d[3] = 0;
            if (c == 100u) str_cpy(d, "100%", 5);
            return;
        }
        if (n > m && n > 3u && d[n - 1u] == 'T' && d[n - 2u] == 'C' && d[n - 3u] == 'O') d[n -= 3u] = 0;        /* 1.6 OCT: 1.6 */
        if (n > m && n > 3u && d[n - 1u] == 'M' && d[n - 2u] == 'P' && d[n - 3u] == 'B') d[n -= 3u] = 0;        /* 110 BPM: 110 */
        if (n > m && d[n - 1u] == 'S' && d[n - 2u] != 'M') d[--n] = 0;                                     /* 16 BARS: 16BAR */
    } else for (i = n; n > m && i-- > 1u;)
        if (d[i] == 'A' || d[i] == 'E' || d[i] == 'I' || d[i] == 'O' || d[i] == 'U') { for (j = i; j < n; j++) d[j] = d[j + 1u]; n--; }
    if (n > m) d[m] = 0;
}
static void wb_fit(char *d, const char *s, uint32_t m, int gap) { wb_fit_(d, s, m, gap); WB_CUT_(s, d); }
static void wb_disc(int cx, int cy, int r, uint32_t c) { int x, y; for (y = -r; y <= r; y++) for (x = -r; x <= r; x++) if (x * x + y * y <= r * r + r * 3 / 5) wb_px(cx + x, cy + y, c); }
static int wb_at(float r, float s) { return WB_C + (int)(r * s + 100.5f) - 100; }   /* (rounded, either side of 0) */
static void wb_dial(int cx, int cy, uint32_t f, uint32_t c)   /* Tessera's: f 0 .. 250, 270 degrees from the lower left; the pointer meets the ring */
{
    const float t = ((float)f * (1.0f / 250.0f) - 0.5f) * 4.712389f, s = fm_sinf(t), k = fm_cosf(t);
    int x, y;
    for (y = -7; y <= 7; y++) for (x = -7; x <= 7; x++) { const int q = 4 * (x * x + y * y); if (q <= 169) wb_px(cx + x, cy + y, WB_BG); else if (q < 225) wb_px(cx + x, cy + y, c); }
    for (y = 0; y <= 7; y++) { const float r = y == 7 ? 6.6f : (float)y; wb_px((int)((float)cx + 0.5f + r * s), (int)((float)cy + 0.5f - r * k), c); }
}

static void wb_init(void)
{
    int lo, hi;
    for (hi = 0; hi <= 56; hi++) for (lo = 0; lo <= hi; lo++) {
        const float d = fm_sqrtf((float)(hi * hi + lo * lo));
        const uint32_t a = hi ? (uint32_t)(rec_atan((float)lo / (float)hi) * (1024.0f / 6.2831853f) + 0.5f) : 0u, q = (uint32_t)(4.0f * d + 0.5f);
        wb_pol[hi * (hi + 1) / 2 + lo] = (uint16_t)((a > 128u ? 128u : a) | (q > 255u ? 255u : q) << 8);
    }
}

/* ---- the record ---- */
static void wb_grooves(const Record *r, uint32_t pos)
{
    const uint32_t rot = pos >> 8, rot4 = pos >> 6;
    const int band = r->drums_on || r->bass_on;          /* (the drums' and the bass's marks take the inner grooves' place) */
    int x, y;
    for (y = wb_y0; y < wb_y0 + 60; y++) {
        const int dy = y - WB_C, ay = dy < 0 ? -dy : dy;
        if (ay > 54) continue;
        for (x = WB_C - 54; x <= WB_C + 54; x++) {
            const int dx = x - WB_C, ax = dx < 0 ? -dx : dx, hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax;
            const uint32_t w = wb_pol[hi * (hi + 1) / 2 + lo];
            const int d = (int)(w >> 8);
            int a = (int)(w & 255u), l, t;
            uint32_t v;
            if (d < 24 * 4 || d > 53 * 4) continue;
            l = (53 * 4 - d) / 28; if (l > 3 || (band && l)) continue;
            t = d - 4 * WB_R[l]; if (t < 0) t = -t;
            if (ax > ay) a = 256 - a;                   /* clockwise from the needle, 1024 a turn */
            if (dy > 0) a = 512 - a;
            if (dx < 0) a = (1024 - a) & 1023;
            if (t > 10) {                               /* held: two rails round the groove */
                if ((r->hold >> l & 1) && t < 15 && ((uint32_t)a >> 2) % 3u) wb_px(x, y, WB_LINED + (uint32_t)l);
                continue;
            }
            v = r->groove[l][(rot - ((uint32_t)a >> 2)) & 255u];
            if (r->muted >> l & 1) v >>= 2;
            if (v >= 150u) wb_px(x, y, WB_LINE + (uint32_t)l);
            else if (v >= 88u) { if (!(y & 1)) wb_px(x, y, WB_LINE + (uint32_t)l); }
            else if (v >= 44u) { if (t < 9 && !(y & 1) && !(x + y & 1)) wb_px(x, y, WB_LINE + (uint32_t)l); }
            else if (t < 3) { if (v >= 14u) wb_px(x, y, WB_LINED + (uint32_t)l); else if (!((rot4 - (uint32_t)a) >> 4 & 1u)) wb_px(x, y, WB_FAINT); }
        }
    }
}
static void wb_rim(const Record *r, float ang)
{
    int s, k;
    for (s = 0; s < 16; s++) {
        const float a = ang - (float)s * (6.2831853f / 16.0f), sa = fm_sinf(a), ca = -fm_cosf(a);
        const int x = wb_at(55.0f, sa), y = wb_at(55.0f, ca);
        if (r->hit[s]) for (k = 50; k < 54; k++) wb_box(wb_at((float)k, sa), wb_at((float)k, ca), 2, 2, WB_INK);   /* LOOP: a notch a stab */
        if (r->hit[s] || r->steps[s] > 76u) wb_box(x - 1, y - 1, 3, 3, WB_INK); else wb_px(x, y, s & 3 ? WB_FAINT : WB_DIM);
    }
    if (r->drums_on) for (s = 0; s < 16; s++) {          /* the drums: a spoke a hit, an accent solid */
        static const uint8_t R0[4] = {26, 33, 37, 22}, R1[4] = {32, 36, 40, 25};
        const float a = ang - (float)s * (6.2831853f / 16.0f), sa = fm_sinf(a), ca = -fm_cosf(a);
        int q;
        for (q = 0; q < 4; q++) if (r->dhit[s] >> q & 1) for (k = R0[q]; k <= R1[q]; k++)
            if ((r->dhit[s] >> (4 + q) & 1) || !(k & 1)) wb_box(wb_at((float)k, sa), wb_at((float)k, ca), q ? 1 : 2, q ? 1 : 2, WB_INK);
    }
    if (r->bass_on) for (s = 0; s < 32; s++) {           /* the bass: an arc a note, a higher one further out */
        const float R = 23.0f + 2.0f * (float)(r->bdeg[s] > 8 ? 8 : r->bdeg[s]), a0 = ang - (float)s * (6.2831853f / 32.0f);
        float a;
        if (!r->blen[s]) continue;
        for (a = a0; a > a0 - ((float)r->blen[s] - 0.2f) * (6.2831853f / 16.0f); a -= 0.7f / R) {
            const float sa = fm_sinf(a), ca = -fm_cosf(a);
            wb_px(wb_at(R, sa), wb_at(R, ca), WB_INK); wb_px(wb_at(R + 1.0f, sa), wb_at(R + 1.0f, ca), WB_INK);
        }
    }
    for (s = 0; s < 16; s++) if (r->hit[s] && r->hroot[s][0] && !(r->view >= 0 && s == (int)(r->view >> 12 & 15))) {   /* a root's letter where it changes */
        const float a = ang - (float)s * (6.2831853f / 16.0f);
        const int w = wb_tw(r->hroot[s]), x = wb_at(43.0f, fm_sinf(a)) - w / 2, y = wb_at(43.0f, -fm_cosf(a)) - 3;
        wb_box(x - 1, y - 1, w + 2, 9, WB_BG); wb_text(x, y, r->hroot[s], WB_INK);
    }
    if (r->bar_mark) {                                   /* STEPS, BSTEP: where the bar starts, a bar across the edge */
        const float sa = fm_sinf(ang), ca = -fm_cosf(ang);
        int o, p;
        for (p = 0; p < 2; p++) for (k = p ? 48 : 47; k <= 59; k++) for (o = p ? -1 : -2; o <= (p ? 1 : 2); o++)
            wb_px(wb_at(1.0f, (float)k * sa - (float)o * ca), wb_at(1.0f, (float)k * ca + (float)o * sa), p ? WB_INK : WB_BG);
    }
    if (r->view >= 0) for (k = 0; k < 10 * (int)r->cur_len; k++) {   /* the place's length, along the edge */
        const float a = -((float)k + 0.5f) * (6.2831853f / 160.0f);
        wb_px(wb_at(57.5f, fm_sinf(a)), wb_at(57.5f, -fm_cosf(a)), WB_INK); wb_px(wb_at(58.5f, fm_sinf(a)), wb_at(58.5f, -fm_cosf(a)), WB_INK);
    }
}
static void wb_value(const char *s)                     /* on the label, whole: five letters on a line; more on two, or a long word on a wider plate */
{
    char a[16];
    int n = (int)str_len(s), i, w;
    if (n > 5) {
        for (i = 1; i < n && s[i] != ' '; i++) {}
        if (i < n && i <= 5 && n - i - 1 <= 5) {
            str_cpy(a, s, 16); a[i] = 0;
            wb_text(WB_C - wb_tw(a) / 2, 50, a, WB_BG); wb_text(WB_C - wb_tw(s + i + 1) / 2, 64, s + i + 1, WB_BG);
            return;
        }
        w = wb_tw(s) + 6;
        wb_box(WB_C - w / 2 - 1, 52, w + 2, 17, WB_BG); wb_box(WB_C - w / 2, 53, w, 15, WB_INK);
    }
    wb_text(WB_C - wb_tw(s) / 2, 57, s, WB_BG);
}
static int wb_is_picture(const Record *r);
static void wb_label(const Record *r, uint32_t pos, float ang)
{
    char a[16], b[16];
    int x, y, on = r->knobs_on && r->k_mark && !r->bar_mark && r->k_val[r->k_mark - 1][0];
    wb_disc(WB_C, WB_C, 20, WB_BG); wb_disc(WB_C, WB_C, 19, WB_INK);
    if (on && !(r->corner[3][0] && sw_word(fm1_ms))) { wb_value(r->k_val[r->k_mark - 1]); return; }   /* the knob turning: its value */
    if (mc_held && r->knobs_on && !r->k_mark && r->k_tab_n == 2u) {   /* a macro held: that HOLD keeps its moves, then that it has (Theo: say it where it is used) */
        if (r->k_tabs[1][0] == 'K') wb_text(WB_C - wb_tw("KEPT") / 2, 57, "KEPT", WB_BG);
        else { wb_text(WB_C - wb_tw("HOLD:") / 2, 51, "HOLD:", WB_BG); wb_text(WB_C - wb_tw("KEEP") / 2, 62, "KEEP", WB_BG); }
        return;
    }
    if (r->mark) {                                       /* SAVE + OCT+: the herdboy, as printed. He turns with the record, upright at 1:1; words, which are read, stay still (Theo, 2027-01-01) */
        const int32_t c = (int32_t)(fm_cosf(ang) * 16384.f), s = (int32_t)(fm_sinf(ang) * 16384.f), mid = MARK_LABEL_N / 2;
        for (y = 0; y < MARK_LABEL_N; y++) {
            const int py = 120 - mid + y - 2 * wb_y0, w = 2 * y + 1 - MARK_LABEL_N;
            if (py < 0 || py >= 120) continue;
            for (x = 0; x < MARK_LABEL_N; x++) {         /* (half pixels from the middle, turned back to the print) */
                const int u = 2 * x + 1 - MARK_LABEL_N;
                int tx, ty;
                if (u * u + w * w > 76 * 76) continue;
                tx = ((u * c + w * s) >> 15) + mid; ty = ((w * c - u * s) >> 15) + mid;
                if (MARK_LABEL[ty * ((MARK_LABEL_N + 7) / 8) + (tx >> 3)] >> (tx & 7) & 1) wb_p[py * 240 + 120 - mid + x] = wb_c[WB_BG];
            }
        }
        return;
    }
    if (r->corner[3][0] && sw_word(fm1_ms)) return;      /* (wb_word's to come: no half letters round it) */
    str_cpy(a, r->label, 16);                            /* the chord: six letters at most (C#7sus4: C#7sus) */
    x = (int)str_len(a); if (x > 5 && a[x - 1] == '4' && a[x - 2] == 's') a[x - 1] = 0;
    str_cpy(b, r->corner_inv ? "REC" : r->tempo, 6);
    if (r->bar_mark) {                                   /* turned with the record: upright at 1:1 (nine points a cell, the most of them) */
        const float s = fm_sinf(ang), c = fm_cosf(ang);
        const int ox = wb_tw(a) / 2, tx = wb_tw(b) / 2, up = str_len(a) > 5u ? 9 : 11;
        (void)pos;
        for (y = -15; y <= 15; y++) for (x = -18; x <= 18; x++) {
            int n = 0, i;
            if (x * x + y * y > 340 || WB_C + y < wb_y0 || WB_C + y >= wb_y0 + 60) continue;
            for (i = 0; i < 9; i++) {
                const float X = (float)x + (float)(i % 3 - 1) * 0.33f, Y = (float)y + (float)(i / 3 - 1) * 0.33f;
                const int u = (int)(X * c + Y * s + 100.5f) - 100, v = (int)(-X * s + Y * c + 100.5f) - 100;
                n += v < 0 ? wb_font(a, u + ox, v + up) : wb_font(b, u + tx, v - 5);
            }
            if (n > 4) wb_px(WB_C + x, WB_C + y, WB_BG);
        }
    } else {
        wb_text(WB_C - wb_tw(a) / 2, str_len(a) > 5u ? 52 : 50, a, WB_BG);   /* (six: lower, where the label is wide enough) */
        x = WB_C - wb_tw(b) / 2;
        if (sw_sync || r->corner_inv) { wb_box(x - 1, 63, wb_tw(b) + 2, 9, WB_BG); wb_text(x, 64, b, WB_INK); }   /* (a MIDI clock followed; REC) */
        else wb_text(x, 64, b, WB_BG);
        for (x = 16; x <= 20; x++) wb_px(wb_at((float)x, fm_sinf(ang)), wb_at((float)x, -fm_cosf(ang)), WB_BG);   /* (its nick, turning) */
    }
    wb_box(59, 59, 3, 3, WB_BG);
}
static void wb_letters(const Record *r)                 /* A .. D on their grooves; held: inverted; under it R, B, P: reversed, BURN, PING-PONG */
{
    int l;
    for (l = 0; l < ((r->drums_on || r->bass_on) ? 1 : 4); l++) {
        const int x = WB_C - 2 - WB_R[l], held = r->hold >> l & 1;
        char t[2] = {(char)('A' + l), 0}, m[2] = {(char)(r->burn >> l & 1 ? 'B' : r->pong >> l & 1 ? 'P' : r->rev >> l & 1 ? 'R' : 0), 0};
        wb_box(x - 1, 55, 7, 11, WB_BG);
        if (held) { wb_box(x - 1, 56, 7, 9, WB_LINE + (uint32_t)l); wb_text(x, 57, t, WB_BG); }
        else wb_text(x, 57, t, r->muted >> l & 1 ? WB_FAINT : WB_LINE + (uint32_t)l);
        if (m[0]) { wb_box(x - 1, 66, 7, 9, WB_BG); wb_text(x, 67, m, WB_LINED + (uint32_t)l); }
    }
}
/* a knob turning. STEPS and BSTEP keep their dials up, PLACE marked: there, only for a moment after it moved */
static uint32_t wb_moved_ms;
static void wb_watch(const Record *r)
{
    static char v[10]; static uint8_t m; static uint32_t pg;
    if (r->k_mark && r->knobs_on && (m != r->k_mark || pg != wb_page || strcmp_(v, r->k_val[r->k_mark - 1]))) {
        if (pg == wb_page) wb_moved_ms = fm1_ms ? fm1_ms : 1u;
        str_cpy(v, r->k_val[r->k_mark - 1], 10);
    }
    m = r->k_mark; pg = wb_page;
}
#define WB_NAMED_MS 1500u                               /* a knob's name stays at the foot this long after its last click: then the page's again */
static int wb_named(const Record *r)
{
    if (!r->knobs_on || !r->k_mark || !r->k_tab_n || (r->big && (r->b_inv || (sw_page != PG_TIME && sw_page != PG_FADERS)))) return 0;
    return r->bar_mark ? wb_moved_ms && fm1_ms - wb_moved_ms < WB_NAMED_MS : fm1_ms - sw_turned_ms < WB_NAMED_MS;
}
/* what a corner says: the setting's whole name where there is room (Theo 2026-12-26: PSWL, PMOV said nothing), without the page's own
 * word (on PAD: OCTAVE, not PAD OCTAVE); else its four letters. Above, half the width each; below, what the page's name leaves */
static const char *wb_page_name(const Record *r)        /* the page at the foot; "": none */
{
    if (r->knobs_on && r->k_mark && wb_page < PAGES) return PAGE_NAME[wb_page];
    if ((r->knobs_on || r->tabs_on) && r->k_tab_n) return r->k_tabs[r->k_tab_on];
    return sw_page < PAGES ? PAGE_NAME[sw_page] : sw_page == PG_PERFORM ? "PERFORM" : "";
}
static const char *wb_whole(const Record *r, int i)
{
    static const char *const WHOLE[][2] = {             /* (its page says the rest) */
        {"INVERSION", "INVERT"}, {"ECHO CUTOFF", "CUTOFF"}, {"ECHO RESO", "RESO"}, {"ECHO DRIVE", "DRIVE"}, {"STAB LEVEL", "STABS"}, {"DRUM LEVEL", "DRUMS"}, {"BASS LEVEL", "BASS"}, {"PAD LEVEL", "PAD"},
        {"ENV AMOUNT", "ENV AMT"}, {"F ATTACK", "ATTACK"}, {"F DECAY", "DECAY"}, {"F SUSTAIN", "SUS"}, {"F RELEASE", "RELEASE"}, {"SUSTAIN", "SUS"}, {"REVERB DECAY", "DECAY"}, {"SATURATE", "SATUR"},
        {"DRUM BANK", "BANK"}, {"DRUM X", "X"}, {"DRUM Y", "Y"}, {"DRUM DENSITY", "DENSITY"}, {"KICK LEVEL", "KICK"}, {"SNARE LEVEL", "SNARE"}, {"HATS LEVEL", "HATS"}, {"PERC LEVEL", "PERC"},
        {"SNARE TUNE", "SNR TUNE"}, {"HATS DECAY", "H DEC"}, {"PERC TUNE", "P TUNE"},
        {"SNARE SEND", "SNARE"}, {"HATS SEND", "HATS"}, {"PERC SEND", "PERC"}, {"EUCLID HATS", "EUC HATS"}, {"EUCLID PERC", "EUC PERC"}, {"EUCLID TURN", "TURN"}, {"DRUM FILL", "FILL"}, {"CHORDS OUT", "CHORDS"},
        {"BASS PLACE", "PLACE"}, {"BASS NOTE", "NOTE"}, {"NOTE LENGTH", "LENGTH"}, {"DRUM LANES", "LANES"}, {"HATS CH", "HAT CH"}, {"PERC CH", "PRC CH"}, {"SNARE NOTE", "SNR NOTE"},
        {"HATS NOTE", "HAT NT"}, {"PERC NOTE", "PRC NT"}, {"DRUM CC", "DRM CC"}, {"CHORD CC", "CHD CC"}};
    const uint32_t pg = r->knobs_on ? wb_page : sw_page, k = pg * 4u + (uint32_t)i;
    const char *n, *w;
    uint32_t j;
    if (pg == PG_PERFORM && !strcmp_(r->k_label[i], "DPTH")) return "DEPTH";
    if (pg >= PG_PRESETS || !r->k_label[i][0] || strcmp_(r->k_label[i], sw_knob_short(k))) return r->k_label[i];   /* (a macro's, a line's: as they come) */
    n = sw_knob_name(k); w = PAGE_NAME[pg];
    for (j = 0; j < sizeof WHOLE / sizeof *WHOLE; j++) if (!strcmp_(n, WHOLE[j][0])) return WHOLE[j][1];
    for (j = 0; w[j] && n[j] == w[j]; j++) {}            /* (LFO 2 RATE on LFO 2: RATE) */
    if (j && !w[j] && n[j] == ' ') return n + j + 1u;
    for (j = 0; w[j] && w[j] != ' ' && n[j] == w[j]; j++) {}
    if (j && (!w[j] || w[j] == ' ') && n[j] == ' ') n += j + 1u;
    return n;
}
static const char *wb_four(const Record *r, int i)      /* the same where four stand in a row (the pictures, TIME): whole in four letters, or four of it, without the page's word */
{
    static const char *const FOUR[][2] = {{"ROUTE", "ROUT"}, {"DENSITY", "DENS"}, {"LENGTH", "LEN"}, {"OCTAVE", "OCT"}};
    const char *n = wb_whole(r, i);
    uint32_t j;
    if (str_len(n) <= 4u) return n;
    for (j = 0; j < sizeof FOUR / sizeof *FOUR; j++) if (!strcmp_(n, FOUR[j][0])) return FOUR[j][1];
    return r->k_label[i];
}
static const char *wb_says(const Record *r, int i)
{
    const char *a = wb_whole(r, i & 2), *b = wb_whole(r, (i & 2) + 1), *me = i & 1 ? b : a, *sa = r->k_label[i & 2], *sb = r->k_label[(i & 2) + 1];
    int room;
    if (i < 2) return wb_tw(me) <= 53 ? me : r->k_label[i];
    room = 104 - wb_tw(wb_page_name(r));                 /* (its arrows and the gaps with it) */
    if (wb_tw(a) + wb_tw(b) <= room) return me;
    if (wb_tw(a) >= wb_tw(b) ? wb_tw(sa) + wb_tw(b) <= room : 0) return i & 1 ? b : sa;   /* (the longer one short) */
    if (wb_tw(a) + wb_tw(sb) <= room) return i & 1 ? sb : a;
    if (wb_tw(sa) + wb_tw(b) <= room) return i & 1 ? b : sa;
    return r->k_label[i];
}
static void wb_corners(const Record *r)                 /* the page's four, as Reel's deck and Rinse's rings have them */
{
    char v[16];
    int i;
    for (i = 0; i < 4; i++) {
        const int right = i & 1, low = i > 1, on = r->knobs_on && r->k_mark == i + 1, cx = right ? 112 : 7, cy = low ? 104 : 16;
        int w;
        if (!r->k_label[i][0]) continue;
        if (!low || !wb_named(r)) {                      /* (a knob turning: its whole name has the foot to itself, as on the pictures) */
            const char *n = wb_says(r, i);
            w = wb_tw(n);
            wb_box(right ? 119 - w : 0, low ? 112 : 0, w + 1, 8, WB_BG);
            wb_text(right ? 120 - w : 0, low ? 113 : 0, n, WB_INK);
        }
        wb_fit(v, r->k_val[i], r->k_list[i] ? 6 : 5, 0); w = wb_tw(v);
        if (r->k_list[i]) {
            const int bw = w + 4 < 27 ? 27 : w + 4, x = right ? 120 - bw : 0, y = low ? 100 : 9;
            wb_box(x - 1, y - 1, bw + 2, 13, WB_BG); WB_SAY(x, y, bw, 11, 0);
            if (on) wb_box(x, y, bw, 11, WB_INK); else wb_frame(x, y, bw, 11, WB_INK);
            wb_text(x + (bw - w) / 2, y + 2, v, on ? WB_BG : WB_INK);
            continue;
        }
        wb_dial(cx, cy, r->k_f[i], WB_INK);
        if (r->knobs_on && (!r->k_mark || (on && r->bar_mark))) {   /* a macro held, a page's four just shown: the values; STEPS: the one turning (the label turns) */
            const int x = right ? cx - 10 - w : cx + 11;
            wb_box(x - 2, cy - 5, w + 4, 11, WB_BG);
            if (on) wb_tag(x, cy - 3, v, WB_INK); else wb_text(x, cy - 3, v, WB_INK);
        }
    }
}
/* the page's button: how many pages it has, a mark each over the foot, this one long; in the same place on every page */
static void wb_pips(const Record *r)
{
    const uint32_t pg = r->knobs_on && !r->big && !r->map_on ? wb_page : sw_page;
    uint32_t b, i, n = 0, at = 0;
    int x, step;
    for (b = 0; b < PB_COUNT && !at; b++) if ((at = pb_at(b, pg)) != 0u) for (n = 0; n < PB_MAX && PB_LIST[b][n] != 0xFF; n++) {}
#ifdef WB_CHECK
    wb_marks = n; wb_mark = at;
#endif
    if (!at || n < 2u) return;
    step = n > 9u ? 3 : 4;                               /* (GLO's thirteen: closer, clear of the low corners' boxes) */
    x = WB_C - ((int)n * step + 1) / 2;
    wb_box(x - 1, 109, (int)n * step + 2 + (n <= 9u), 2, WB_BG);   /* (a clear row under the low corners' values, a clear cell beside their boxes) */
    for (i = 1; i <= n; i++) { wb_box(x, 109, i == at ? step + 1 : 2, 2, i == at ? WB_INK : WB_DIM); x += i == at ? step + (n > 9u ? 2 : 3) : step; }
}
static void wb_foot(const Record *r)                    /* every page's, the same: the knob turning, its whole name; else the page in the middle, an arrow where SELECT has more */
{
    char t[24];
#if WB_STRIPS
    const int plain = 1;                                 /* (the strips: no low corners) */
#else
    const int plain = r->big || wb_is_picture(r);        /* (no low corners) */
#endif
    const uint32_t pg = r->knobs_on && !r->big ? wb_page : sw_page;
    const char *s = "";
    uint32_t q, at = 0, n = 0;
    int a, b, w, x, i;
    if (wb_named(r)) {
        s = r->k_tabs[r->k_tab_on]; w = wb_tw(s);
        wb_box(WB_C - w / 2 - 4, 111, w + 8, 9, WB_BG); wb_text(WB_C - w / 2, 113, s, WB_INK);
        return;
    }
    s = plain ? pg < PAGES ? PAGE_NAME[pg] : pg == PG_PERFORM ? "PERFORM" : "" : wb_page_name(r);
    if (!s[0]) return;
    for (q = 0; q < PB_COUNT && !at; q++) if ((at = pb_at(q, pg)) != 0u) while (n < PB_MAX && PB_LIST[q][n] != 0xFF) n++;
    a = !plain && r->k_label[2][0] ? wb_tw(wb_says(r, 2)) + 3 : 0; b = !plain && r->k_label[3][0] ? 117 - wb_tw(wb_says(r, 3)) : 120;
    str_cpy(t, s, 16);
    if (wb_tw(s) > b - a - 12) wb_fit(t, s, (uint32_t)(b - a - 11) / 6u, 1);
    w = wb_tw(t);
    x = WB_C - w / 2;                                    /* in the middle; a long low corner moves it over */
    if (x + w + 6 > b) x = b - w - 6;
    if (x - 6 < a) x = a + 6;
    wb_box(x - 6, 111, w + 12, 9, WB_BG);
    wb_text(x, 113, t, WB_INK);
    if (!at) return;
    if (at > 1u) for (i = 0; i < 3; i++) wb_box(x - 5 + i, 116 - i, 1, 1 + 2 * i, WB_DIM);
    if (at < n) for (i = 0; i < 3; i++) wb_box(x + w + 4 - i, 116 - i, 1, 1 + 2 * i, WB_DIM);
}
/* the load (Theo 2026-12-27: always on the record, since a dense dub sits over the line all the time): only a small bar at the right edge
 * while it is high, dim; it blinks, bright, once there is hardly any room left. The number: on SAVE HELD, and on ABOUT */
#define WB_HOT 96u
static void wb_load(const Record *r)
{
    static uint32_t hot;
    const uint32_t cpu = sw_cpu_peak_q8 * 100u >> 8;
    if (!wb_y0) hot = cpu >= (hot ? WB_HOT - 4u : WB_HOT);   /* (once a frame) */
    if (!r->corner2[0] || (hot && (fm1_ms / 400u & 1u))) return;
    wb_box(117, 56, 2, 7, hot ? WB_INK : WB_DIM);           /* (upright: the squares round the rim are places) */
}
static void wb_word(const Record *r)                    /* what just happened (UNDO, DICE, a look), over the label */
{
    const char *s = r->corner[3];
    const int w = wb_tw(s), v = wb_tw(r->corner_br2);
    if (!s[0] || !sw_word(fm1_ms)) return;
#if WB_STRIPS
    if (r->big || wb_is_picture(r) || !r->help) { wb_box(118 - w, 0, w + 2, 9, WB_BG); wb_tag(119 - w, 1, s, WB_INK); return; }   /* (a list, the strips: in the header) */
#else
    if (r->big || wb_is_picture(r)) { wb_box(118 - w, 0, w + 2, 9, WB_BG); wb_tag(119 - w, 1, s, WB_INK); return; }   /* (a list: in its header) */
#endif
    wb_box(WB_C - w / 2 - 3, 53, w + 6, 13, WB_BG); wb_tag(WB_C - w / 2, 56, s, WB_INK);
    if (r->corner_br2[0]) { wb_box(WB_C - v / 2 - 2, 66, v + 4, 10, WB_BG); wb_text(WB_C - v / 2, 67, r->corner_br2, WB_INK); }
}

/* ---- the setup pages: Tessera's own layout ---- */
/* PRESETS: what LOAD or SAVE just did. Its box flashes three times when it is done (or refused), and the foot says it whole:
 * a box holds four letters, and LOAD there is a label, not a load */
static int wb_pr_on(void) { return sw_page == PG_PRESETS && pr_msg && fm1_ms - pr_msg_ms < pr_msg_len(); }
static int wb_pr_box(void) { return pr_msg == PM_SURE || pr_msg == PM_ALIEN || pr_msg == PM_OURS || pr_msg == PM_SAVED || pr_msg == PM_FAILED || pr_msg == PM_LATER || pr_msg == PM_LOCKED ? 2 : 1; }
static int wb_pr_lit(void)                              /* the flash: 160 ms on, 160 ms off; then lit. Asking or waiting: steady */
{
    const uint32_t t = fm1_ms - pr_msg_ms;
    return pr_msg == PM_SURE || pr_msg == PM_ALIEN || pr_msg == PM_ATBAR || pr_msg == PM_LATER || t >= 960u || !(t / 160u & 1u);
}
static void wb_pr_say(char *d)                          /* twenty letters at most */
{
    static const char *const S[] = {"", "LOADED ", "NOT LOADED: FAILED", "", "SAVED IN ", "NOT SAVED: FAILED", "SAVES ON STOP", "EMPTY: INIT", "LOADS ON THE BAR", "AS SAVED", "YOUR EDITS",
                                    "LOCKED: SAVE IN 1-7", "NOTHING TO COMPARE", "", "ALL KEPT NOW", "SETTINGS NOT KEPT"};
    const uint32_t k = pr_msg_slot;
    uint32_t n;
    if (pr_msg == PM_ALIEN) { str_cpy(d, pr2_whose && pr2_whose[0] == 'R' ? "REPLACE REEL'S 1-4?" : "REPLACE ANOTHER'S?", 21); return; }
    str_cpy(d, pr_msg == PM_SURE ? pr_used >> k & 1u ? "AGAIN: REPLACE " : "AGAIN: SAVE IN " : S[pr_msg], 21);
    if (pr_msg != PM_LOADED && pr_msg != PM_SAVED && pr_msg != PM_SURE) return;
    n = str_len(d);
    d[n] = (char)(k < PR_SLOTS ? '1' + k : 'A' + k - PR_SLOTS); d[n + 1u] = 0;
    if (k >= PR_SLOTS) { d[n + 1u] = ' '; str_cpy(d + n + 2u, SOUNDS[(k - PR_SLOTS) % SOUNDS_N].name, 10); }
}
static void wb_knobs(const Record *r)                   /* the row of four: rows 12 .. 46 */
{
    char v[4][16];
    int x[4] = {0}, w[4] = {0}, tw[4], i, p, n;
    for (i = 0; i < 4; i++) { v[i][0] = 0; if (r->k_label[i][0]) wb_fit(v[i], r->k_val[i], 5, 0); }
    for (i = 0; i < 4; i++) {                            /* room for one of five letters, the rest four: a word gives way before a time (1/16D) */
        for (n = 0, p = 0; p < 4; p++) n += (int)(str_len(v[p]) > 4u) * (p == i ? 1 : r->k_list[i] && r->k_list[p] ? 1 : p == i - 1 || p == i + 1);
        for (p = 0; r->k_val[i][p] && r->k_val[i][p] != '/'; p++) {}
        if (str_len(v[i]) > 4u && n > 1 && !r->k_val[i][p]) wb_fit(v[i], r->k_val[i], 4, 0);
#if WB_STRIPS
        if (str_len(v[i]) > 4u && n > 1 && p == 2 && !strcmp_(r->k_val[i] + 2, "/16")) { v[i][2] = 0; WB_CUT_(r->k_val[i], v[i]); }   /* (VARY's 10/16: hits in a bar, its number; the strips' row has all four) */
#endif
    }
    for (i = 0; i < 4; i++) {
        tw[i] = wb_tw(v[i]); w[i] = r->k_list[i] ? (tw[i] + 4 < 27 ? 27 : tw[i] + 4) : tw[i];
        x[i] = 15 + 30 * i - w[i] / 2; if (x[i] < 0) x[i] = 0; if (x[i] + w[i] > 120) x[i] = 120 - w[i];
    }
    /* two clear cells between any two: with no room for that a box narrows to its word first, then each moves over as little as it can */
    for (n = 6, i = 0; i < 4; i++) n += w[i];
    for (i = 0; i < 4; i++) if (r->k_list[i] && w[i] > tw[i] + 4 && n > 120) { x[i] += (w[i] - tw[i] - 4) / 2; n -= w[i] - tw[i] - 4; w[i] = tw[i] + 4; }
    for (i = 1; i < 4; i++) if (r->k_label[i][0] && r->k_label[i - 1][0] && x[i] < x[i - 1] + w[i - 1] + 2) x[i] = x[i - 1] + w[i - 1] + 2;
    if (x[3] + w[3] > 120) x[3] = 120 - w[3];
    for (i = 2; i >= 0; i--) if (r->k_label[i][0] && r->k_label[i + 1][0] && x[i] + w[i] + 2 > x[i + 1]) x[i] = x[i + 1] - 2 - w[i];
    for (i = 0; i < 4; i++) {
        const int on = wb_pr_on() && wb_pr_box() == i ? wb_pr_lit() : r->k_mark == i + 1;
        if (!r->k_label[i][0]) continue;
        wb_text(15 + 30 * i - wb_tw(wb_four(r, i)) / 2, 12, wb_four(r, i), on ? WB_INK : WB_DIM);
        if (r->k_list[i]) {
            WB_SAY(x[i], 21, w[i], 15, 0);
            if (on) wb_box(x[i], 21, w[i], 15, WB_INK); else wb_frame(x[i], 21, w[i], 15, WB_INK);
            wb_text(x[i] + (w[i] - tw[i]) / 2, 25, v[i], on ? WB_BG : WB_INK);
            continue;
        }
        wb_dial(15 + 30 * i, 28, r->k_f[i], WB_INK);
        if (on) wb_tag(x[i], 39, v[i], WB_INK); else wb_text(x[i], 39, v[i], WB_INK);
    }
}
static const char *wb_button(uint32_t pg)               /* the button a page is under, as the panel has it */
{
    static const char *const B[PB_COUNT] = {"FX", "EDIT", "HOME", "SEL", "ARP", "ENV", "LFO", "GLO", "SEQ"};
    uint32_t b;
    for (b = 0; b < PB_COUNT; b++) if (pb_at(b, pg)) return B[b];
    return "";
}
static void wb_head(const char *t, const char *tempo)
{
    int i;
    const int w = wb_tw(tempo);
    wb_text(1, 1, t, WB_INK); wb_text(120 - w, 1, tempo, WB_DIM);
    if (sw_groove) for (i = 0; i < 4; i++) wb_box(120 - w - 7 + i, 1 + i, 1, 7 - 2 * i, WB_INK);
    wb_box(0, 9, 120, 1, WB_INK);
}
static void wb_row(const Record *r, int i, char *t)     /* a list's row; what a fader or a macro's knob sets by its whole name */
{
    uint32_t j, k, to = K_COUNT, at = knob[K_FD_SLOT];
    char u[32];
    str_cpy(t, r->b_line[i], 20);
    if (sw_page == PG_PERFORM) to = i < 4 ? mc_dest[mc_edit_key][i] : K_COUNT;
    else if (sw_page == PG_FADERS) { k = (at < 1u ? 0u : at + 3u > FD_SLOTS ? FD_SLOTS - 4u : at - 1u) + (uint32_t)i; if (k < FD_SLOTS && fd_cc[k] <= 127u) to = fd_tgt[k]; }
    if (to >= K_FD_SLOT || !sw_knob_name(to)[0]) return;
    for (j = 0; t[j] && t[j] != ' '; j++) {}
    if (sw_page == PG_PERFORM) { str_cpy(u, sw_knob_name(to), 20); str_cpy(u + str_len(u), t + j, 8); }   /* (FDBK 60: FEEDBACK 60) */
    else { str_cpy(u, t, j + 2u); str_cpy(u + str_len(u), sw_knob_name(to), 20); }                        /* (33 ESND: 33 ECHO SEND) */
    if (str_len(u) <= 16u) str_cpy(t, u, 20);
}
/* a page button held: its pages, the rows as Tessera's menu has them (ui_menu.c: 11 cells apart, the lit one 10 high; Theo
 * 2026-12-30: 17 was too wide). Eight at once, so only GLO's scroll; the label's five lines (wax_ui.c) are First Pressing's */
enum { WB_ROWS = 8, WB_ROW = 11 };
static void wb_menu(void)
{
    const uint8_t *l = PB_LIST[pb_down ? pb_down - 1u : 0u];
    int i, n = 0, at = pb_down ? (int)pb_at(pb_down - 1u, sw_page) - 1 : 0, top;
    while (n < (int)PB_MAX && l[n] != 0xFF) n++;
    if (at < 0) at = 0;
    top = n <= WB_ROWS || at < WB_ROWS / 2 ? 0 : at + WB_ROWS / 2 > n ? n - WB_ROWS : at - WB_ROWS / 2;
    for (i = 0; i < WB_ROWS && top + i < n; i++) {
        const int y = 16 + WB_ROW * i, on = top + i == at;
        if (on) wb_box(6, y - 2, 108, 10, WB_INK);
        wb_text(10, y, PAGE_NAME[l[top + i]], on ? WB_BG : WB_INK);
    }
}
static void wb_list(const Record *r)                    /* PERFORM, FADERS, PRESETS, TIME; a page button held: its pages */
{
    const int k = r->knobs_on && !r->b_inv, top = k ? 54 : 20, step = k ? 13 : WB_ROW;
    int i;
    wb_head(r->b_inv ? "PAGES" : sw_page == PG_PRESETS || sw_page == PG_PERFORM ? r->b_title : wb_button(sw_page), r->tempo);
    if (k) { wb_knobs(r); for (i = 0; i < 120; i += 2) wb_px(i, 50, WB_DIM); }
    if (r->b_inv) wb_menu();
    else for (i = 0; i < 4; i++) {
        const int y = top + step * i;
        if (!r->b_line[i][0]) continue;
        char t[20];
        wb_row(r, i, t);
        if (i == r->b_sel) { wb_box(6, y - 2, 108, 11, WB_INK); wb_text(10, y, t, WB_BG); } else wb_text(10, y, t, WB_INK);
        if (sw_page == PG_PRESETS) {                     /* the one last loaded or saved: LOADED, or EDITED since */
            const char *s = pr_slot_state(r->b_line[i][0] >= 'A' ? (uint32_t)(r->b_line[i][0] - 'A') + PR_SLOTS : (uint32_t)(r->b_line[i][0] - '1'));
            if (s[0]) wb_text(112 - wb_tw(s + 1), y, s + 1, i == r->b_sel ? WB_BG : WB_INK);
        }
    }
    wb_box(0, 109, 120, 1, WB_INK);
    if (!r->b_inv && wb_pr_on()) {
        char s[24];
        wb_pr_say(s);
        if (wb_pr_lit()) wb_box(0, 109, 120, 11, WB_INK);
        wb_text(WB_C - wb_tw(s) / 2, 111, s, wb_pr_lit() ? WB_BG : WB_INK);
    } else if (!r->b_inv && sw_page == PG_PRESETS && pr_pend >= 0) {   /* a save waiting: until it is in */
        char s[20] = "1 SAVES ON STOP";
        s[0] = (char)('1' + pr_pend);
        wb_text(2, 112, s, WB_INK);
    } else if (r->b_inv || sw_page == PG_PRESETS) wb_text(2, 112, r->b_foot, WB_DIM);
    else {                                             /* (what holding a key does: where the lists have no value under them) */
        for (i = 0; i < 3 && (r->k_list[i] || !r->k_label[i][0]); i++) {}
        if (k && i == 3 && (r->k_list[3] || !r->k_label[3][0] || wb_tw(r->b_foot) + 2 + wb_tw(r->k_val[3]) <= 120)) wb_text(0, 39, r->b_foot, WB_DIM);
        wb_foot(r);
    }
}
static void wb_card(const Record *r)                    /* the help cards, ABOUT, its code, its pictures */
{
    int i, x, y;
    const uint16_t dark = r->h_day ? wb_c[WB_INK] : wb_c[WB_BG], light = r->h_day ? wb_c[WB_BG] : wb_c[WB_INK];
    if (r->help == 2u) {                                 /* the manual's code: four pixels a module, dark on light in every look */
        const int o = 120 - 2 * ABOUT_QR_N;
        for (y = o - 12; y < 240 - o + 12; y++) for (x = o - 12; x < 240 - o + 12; x++) {
            const int qx = (x - o) >> 2, qy = (y - o) >> 2, on = qx >= 0 && qy >= 0 && qx < ABOUT_QR_N && qy < ABOUT_QR_N && (ABOUT_QR[qy] >> (ABOUT_QR_N - 1 - qx) & 1u), ry = y - 2 * wb_y0;
            if (ry >= 0 && ry < 120) wb_p[ry * 240 + x] = on ? dark : light;
        }
        wb_tag(3, 3, r->h_title, WB_INK); wb_text(WB_C - wb_tw(r->h_foot) / 2, 111, r->h_foot, WB_DIM);
        return;
    }
    if (r->help == 3u) {                                 /* the mark, and the ten pictures: as printed, on their own light ground */
        const uint8_t *m = r->h_pic ? r->h_pic : MARK_ABOUT;
        const int o = 120 - MARK_ABOUT_N / 2, up = 8, rr = MARK_ABOUT_N / 2 + 3;
        for (y = -rr; y < rr; y++) for (x = -rr; x < rr; x++) {
            const int ry = y + 120 - up - 2 * wb_y0, mx = x + 120 - o, my = y + 120 - o;
            if (ry < 0 || ry >= 120 || (2 * x + 1) * (2 * x + 1) + (2 * y + 1) * (2 * y + 1) > 4 * rr * rr) continue;
            wb_p[ry * 240 + x + 120] = mx >= 0 && my >= 0 && mx < MARK_ABOUT_N && my < MARK_ABOUT_N && (m[my * ((MARK_ABOUT_N + 7) / 8) + (mx >> 3)] >> (mx & 7) & 1) ? dark : light;
        }
        if (str_len(r->h_foot) <= 20u) wb_text(WB_C - wb_tw(r->h_foot) / 2, 111, r->h_foot, WB_DIM);
        else rec_strip_text(wb_p, 2 * wb_y0, 120, 120 - rec_text_w(r->h_foot, 1) / 2, 225, r->h_foot, wb_c[WB_INK]);
        return;
    }
    wb_tag(2, 2, r->h_title, WB_INK);
    if (sv_card) {                                       /* (SAVE HELD: the load beside it) */
        char t[12];
        str_cpy(t, "LOAD ", 8); fmt_int(t + 5, (int32_t)(sw_cpu_peak_q8 * 100u >> 8)); str_cpy(t + str_len(t), "%", 2);
        wb_text(118 - wb_tw(t), 2, t, WB_DIM);
    }
    wb_box(0, 11, 120, 1, WB_INK);
    for (i = 0; i < HELP_LINES; i++) wb_text(2, 18 + 12 * i, r->h_line[i], WB_INK);
    wb_box(0, 109, 120, 1, WB_INK);
    wb_text(2, 112, r->h_foot, WB_DIM);
}

/* ---- the picture pages ---- */
#define WB_TOP 52                                       /* the picture: rows 52 .. 107 */
static void wb_fill(int x, int y, int w, int h, uint32_t f, uint32_t c)   /* f 0 solid, 1 striped, 2 dotted */
{
    int i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) if (!f || (f == 1u ? !(j & 1) : !(j & 1) && !(i & 1))) wb_px(i, j, c);
}
static uint32_t wb_stab_ms;                             /* the last stab heard, seen by its mark on the rim */
static uint8_t wb_seen[16];
static void wb_listen(const Record *r)
{
    int s;
    for (s = 0; s < 16; s++) { const uint8_t v = r->steps[s]; if (v > wb_seen[s] + 8) wb_stab_ms = fm1_ms ? fm1_ms : 1u; wb_seen[s] = v; }
}
/* ECHO: a stab, and what the four lines make of it over two bars, wired as ROUTE has them (dsp/delay.c's routing, a column
 * a cell): ESND how high the echoes start, FDBK how fast they shrink, ECUT how they thin, or with HP how they lose their foot,
 * ERES the spike on each, EDRV how wide. The head runs from the last stab played */
#define WB_COLS 112
static int16_t wb_in[4][WB_COLS] REC_POOL;             /* what goes into each line, 4096: the stab */
static uint8_t wb_pass[4][WB_COLS] REC_POOL;           /* how many times it has been round */
static void wb_echo(const Record *r)
{
    static const int8_t H[4][4] = {{1, 1, 1, 1}, {1, -1, 1, -1}, {1, 1, -1, -1}, {1, -1, -1, 1}};   /* (CROSS: delay.c's) */
    const float span = 32.0f * sw_step_s, cut = 0.5f + 0.5f * sw_kf[K_ECHO_TONE] / (float)K_MAX[K_ECHO_TONE],
                res = sw_kf[K_FB_RESO] / (float)K_MAX[K_FB_RESO], drv = sw_kf[K_FB_DRIVE] / (float)K_MAX[K_FB_DRIVE];
    const uint32_t mode = E.delay.p.mode, type = knob[K_FB_FILTER];
    const int wide = 2 + (drv > 0.3f) + (drv > 0.65f), hx = wb_stab_ms ? 4 + (int)(112.0f * 0.001f * (float)(fm1_ms - wb_stab_ms) / span) : 999,
              dry = (int)(4096.0f * fm_minf(1.0f, 0.02f * sw_kf[K_SEND]) + 0.5f);
    int l, j, n, x, D[4];
    wb_box(4, WB_TOP + 4, 4, 49, WB_INK);
    for (l = 0; l < 4; l++) { D[l] = (int)(112.0f * E.delay.p.l[l].time / span + 0.5f); if (D[l] < 1) D[l] = 1; }
    for (x = 0; x < WB_COLS; x++) {
        int y[4], q[4];
        for (l = 0; l < 4; l++) { y[l] = x >= D[l] ? wb_in[l][x - D[l]] : 0; q[l] = x >= D[l] ? wb_pass[l][x - D[l]] : 0; }
        for (l = 0; l < 4; l++) {
            const LineParams *p = &E.delay.p.l[l];
            const int from = mode == DM_DUAL ? l ^ 1 : mode == DM_ADRIFT ? (l + 3) & 3 : l;
            float fb = p->fb > 1.0f ? 1.0f : p->fb, v = (float)y[from] * fb;
            int in = x ? 0 : mode == DM_DUAL ? (l & 1 ? 0 : dry) : mode == DM_CASCADE || mode == DM_ADRIFT ? (l ? 0 : dry) : dry, round = q[from];
            if (mode == DM_CROSS) { for (v = 0.0f, round = 0, j = 0; j < 4; j++) { v += (float)(H[l][j] * y[j]); if (y[j] && q[j] > round) round = q[j]; } v *= 0.5f * fb; }
            if (mode == DM_CASCADE && l) { in = y[l - 1]; if (q[l - 1] > round) round = q[l - 1]; }
            if (r->hold >> l & 1) { v = (float)y[l]; if (x) in = 0; else in = dry; }
            n = in + (int)v;
            wb_in[l][x] = (int16_t)(n > 4096 ? 4096 : n < -4096 ? -4096 : n);
            wb_pass[l][x] = (uint8_t)(n ? (round < 40 ? round + 1 : 40) : 0);
            {   /* heard: at the line's level */
                const float h0 = (float)(y[l] < 0 ? -y[l] : y[l]) * (1.0f / 4096.0f) * fm_minf(1.0f, p->level * (1.0f / 0.6f));
                const int h = (int)(48.0f * h0 + 0.5f), X = 4 + x, spike = (int)(7.0f * res * h0 + 0.5f);
                float b = 1.0f;
                int lift;
                if (h < 2 || X > 115 || (r->muted >> l & 1)) continue;
                for (j = 0; j < q[l] && j < 12; j++) b *= cut;
                lift = type == DF_HP || type == DF_BP ? (int)((1.0f - b) * 0.6f * (float)h) : 0;
                wb_fill(X, 105 - h, wide, h - lift, hx >= X && hx < X + 6 ? 0u : type == DF_COMB ? 1u : type == DF_HP || b > 0.6f ? 0u : b > 0.3f ? 1u : 2u, WB_LINE + (uint32_t)l);
                wb_box(X + wide / 2, 105 - h - spike, 1, spike, WB_LINED + (uint32_t)l);
            }
        }
    }
    wb_box(0, 105, 120, 1, WB_DIM);
    for (n = 0; n <= 8; n++) wb_px(4 + 14 * n, 107, n & 3 ? WB_FAINT : WB_INK);   /* (the beats) */
    if (hx < 118) { for (n = WB_TOP + 2; n < 105; n += 2) wb_px(hx, n, WB_INK); wb_box(hx - 1, WB_TOP, 3, 2, WB_INK); }
}
static int wb_is_picture(const Record *r) { return r->knobs_on && !r->big && wb_page == PG_DELAY; }
static void wb_picture(const Record *r)
{
    int i;
    wb_head(wb_button(wb_page), r->tempo);
    wb_knobs(r);
    for (i = 0; i < 120; i += 2) wb_px(i, 50, WB_DIM);
    wb_echo(r);
    wb_box(0, 109, 120, 1, WB_INK);
    wb_foot(r);
}

/* ---- the power-on: the needle comes down, the record turns once under it, and the four lines are cut in one stroke whose ends
 * fray, as the logo's; SOFT WAX on the label, then the herdboy. It cuts the real grooves, so the first screen after it has the same
 * marks, which wear away as any echo does. (boot.c's times: BOOT_MARK, BOOT_END) */
#define WB_DOWN 220u                                    /* the needle down */
#define WB_CUT 1000u                                    /* the turn */
static void wb_boot(Record *r, uint16_t *px, int y0, uint32_t ms)
{
    static const uint8_t FROM[4] = {6, 0, 10, 3}, TO[4] = {250, 232, 243, 218}, LOUD[4] = {235, 128, 200, 78};
    static uint32_t cut;                                /* bins cut so far */
    const float u = ms < WB_DOWN ? 0.0f : ms >= WB_DOWN + WB_CUT ? 1.0f : (float)(ms - WB_DOWN) * (1.0f / (float)WB_CUT), e = 1.0f - (1.0f - u) * (1.0f - u);
    const uint32_t pos = (uint32_t)(65536.0f * e), to = pos >> 8, down = ms < WB_DOWN ? ms * 37u / WB_DOWN : 37u;
    const float ang = (float)(pos & 0xFFFFu) * (6.2831853f / 65536.0f);
    int l, x, y;
    if (!wb_have) { wb_have = 1; wb_init(); }
    wb_p = px; wb_y0 = y0 / 2;
    if (!y0) {
        wb_inks();
        for (; cut < to; cut++) for (l = 0; l < 4; l++) {
            const uint32_t h = rec_hash(cut, (uint32_t)l) >> 24, left = TO[l] > cut ? TO[l] - cut : 0u;
            if (cut < FROM[l] || !left || (left < 60u && h > left * 4u)) continue;   /* (the brush drying) */
            r->groove[l][cut & 255u] = (uint8_t)(LOUD[l] - (left < 90u ? (90u - left) / 2u : 0u) + (h >> 4));
        }
    }
    wb_grooves(r, pos & 0xFFFFu);
    for (l = 0; l < 16; l++) { const float a = ang - (float)l * (6.2831853f / 16.0f); wb_px(wb_at(55.0f, fm_sinf(a)), wb_at(55.0f, -fm_cosf(a)), l & 3 ? WB_FAINT : WB_DIM); }
    wb_disc(WB_C, WB_C, 20, WB_BG); wb_disc(WB_C, WB_C, 19, WB_INK);
    if (ms >= 520u && ms < BOOT_MARK + 200u) { wb_text(49, 50, "SOFT", WB_BG); wb_text(52, 64, "WAX", WB_BG); wb_box(59, 59, 3, 3, WB_BG); }
    if (ms >= BOOT_MARK) {                              /* the words turn into the mark, a grain at a time (as the A side's) */
        const uint32_t k = ms >= BOOT_MARK + 200u ? 256u : (ms - BOOT_MARK) * 256u / 200u;
        for (y = 0; y < MARK_LABEL_N; y++) for (x = 0; x < MARK_LABEL_N; x++) {
            const int X = 120 - MARK_LABEL_N / 2 + x, Y = 120 - MARK_LABEL_N / 2 + y - 2 * wb_y0, p = 2 * x + 1 - MARK_LABEL_N, q = 2 * y + 1 - MARK_LABEL_N;
            if (Y < 0 || Y >= 120 || p * p + q * q > 76 * 76 || rec_hash((uint32_t)x, (uint32_t)y) >> 24 >= k) continue;
            wb_p[Y * 240 + X] = wb_c[MARK_LABEL[y * ((MARK_LABEL_N + 7) / 8) + (x >> 3)] >> (x & 7) & 1 ? WB_BG : WB_INK];
        }
    }
    wb_box(WB_C, 3, 1, (int)down, WB_INK); wb_box(59, 0, 3, 3, WB_INK);
    wb_text(WB_C - wb_tw(SW_BUILD) / 2, 113, SW_BUILD, WB_DIM);
}

#if WB_STRIPS
/* ---- the strips (WB_STRIPS: Andamento's two 128 x 64 screens; Theo's design A, 2026-12-29): the record's pages with the bar laid
 * flat. Rows 0 .. 47 and the foot (108 .. 119) are the dial screen: the page, the chord and the tempo, the row of four, the button's
 * pages. Rows 48 .. 107 are the page screen: the 16 places across (7 cells each, x 8 .. 119), a groove a line A .. D, louder echoes
 * taller and brighter, and the needle sweeping the bar. On the drum pages the kit's hits (KICK, SNARE, HATS, PERC) and on the bass's
 * its notes (higher up the higher they are) take the place of B .. D, as they take the inner grooves' on the record. STEPS and
 * BSTEP: the place boxed under the needle, its length along the foot ---- */
#define WF_X 8                                          /* the bar's first cell; 16 places of WF_P */
#define WF_P 7
static void wb_pxs(int x, int y, uint32_t l, uint32_t k)   /* line l's ink at k / 8 */
{
    uint16_t *p;
    y -= wb_y0;
    if (!k || (unsigned)x >= 120u || (unsigned)y >= 60u) return;
    p = wb_p + y * 480 + x * 2;
    p[0] = p[1] = p[240] = p[241] = wb_shade[l][k - 1u];
}
static void wb_flat_line(const Record *r, int l, int y)
{
    const int held = r->hold >> l & 1;
    char t[2] = {(char)('A' + l), 0}, m[2] = {(char)(r->burn >> l & 1 ? 'B' : r->pong >> l & 1 ? 'P' : r->rev >> l & 1 ? 'R' : 0), 0};
    int x, j;
    for (x = WF_X; x < WF_X + 16 * WF_P; x++) {
        uint32_t v = r->groove[l][(uint32_t)((x - WF_X) * 256 / (16 * WF_P)) & 255u];
        int h;
        uint32_t k;
        if (r->muted >> l & 1) v >>= 2;
        h = v < 14u ? 0 : v < 44u ? 1 : v < 88u ? 2 : v < 150u ? 3 : 4;
        k = v < 14u ? 0u : v < 44u ? 2u : v < 88u ? 4u : v < 150u ? 6u : 8u;
        if (h) for (j = -h; j <= h; j++) wb_pxs(x, y + j, (uint32_t)l, k);
        else if (!(x & 1)) wb_pxs(x, y, (uint32_t)l, 1u);
        if (held && x % 3) { wb_px(x, y - 5, WB_LINED + (uint32_t)l); wb_px(x, y + 5, WB_LINED + (uint32_t)l); }   /* held: two rails */
    }
    if (held) { wb_box(0, y - 4, 7, 9, WB_LINE + (uint32_t)l); wb_text(1, y - 3, t, WB_BG); }
    else wb_text(1, y - 3, t, r->muted >> l & 1 ? WB_FAINT : WB_LINE + (uint32_t)l);
    if (m[0]) { wb_box(112, y - 4, 7, 9, WB_BG); wb_text(113, y - 3, m, WB_LINED + (uint32_t)l); }   /* R, B, P: reversed, BURN, PING-PONG */
}
static int wb_flat(const Record *r, uint32_t pos)
{
    static const char KIT[4] = {'K', 'S', 'H', 'P'};
    char a[16], b[8];
    const int band = r->drums_on || r->bass_on, at = r->view >= 0 ? (int)(r->view >> 12 & 15) : -1;
    int i, s, q, x, w;
    /* the dial screen: the page, the chord, the tempo (inverted: a MIDI clock followed; REC), the row of four */
    wb_text(1, 1, wb_page_name(r), WB_INK);
    str_cpy(a, r->label, 16); x = (int)str_len(a); if (x > 5 && a[x - 1] == '4' && a[x - 2] == 's') a[x - 1] = 0;
    if (mc_held && r->knobs_on && !r->k_mark && r->k_tab_n == 2u) str_cpy(a, r->k_tabs[1][0] == 'K' ? "KEPT" : "HOLD:KEEP", 16);   /* (a macro held: in the chord's place) */
    x = WB_C - wb_tw(a) / 2 + 4; if (x < wb_tw(wb_page_name(r)) + 7) x = wb_tw(wb_page_name(r)) + 7;   /* (clear of a long page name: SPIRAL) */
    wb_text(x, 1, a, WB_INK);
    str_cpy(b, r->corner_inv ? "REC" : r->tempo, 6); w = wb_tw(b);
    if (sw_sync || r->corner_inv) wb_tag(120 - w, 1, b, WB_INK); else wb_text(120 - w, 1, b, WB_DIM);
    if (sw_groove) for (i = 0; i < 4; i++) wb_box(120 - w - 7 + i - (sw_sync || r->corner_inv), 1 + i, 1, 7 - 2 * i, WB_INK);
    wb_box(0, 9, 120, 1, WB_INK);
    wb_knobs(r);
    /* the page screen: the places along the top, a stab heard a block, a LOOP's root where it changes */
    for (s = 0; s < 16; s++) {
        x = WF_X + WF_P * s;
        if (r->hit[s] || r->steps[s] > 76u) wb_box(x + 2, 49, 3, 3, WB_INK); else wb_px(x + 3, 50, s & 3 ? WB_FAINT : WB_DIM);
        wb_px(x, 107, s & 3 ? WB_FAINT : WB_DIM);
    }
    wb_px(WF_X + 16 * WF_P - 1, 107, WB_DIM);
    for (s = 0; s < 16; s++) if (r->hit[s] && r->hroot[s][0] && s != at) {
        x = WF_X + WF_P * s;
        wb_box(x + 1, 48, wb_tw(r->hroot[s]) + 2, 8, WB_BG); wb_text(x + 2, 48, r->hroot[s], WB_INK);
    }
    if (!band) for (i = 0; i < 4; i++) wb_flat_line(r, i, 61 + 12 * i);
    else wb_flat_line(r, 0, 61);
    if (r->drums_on) for (q = 0; q < 4; q++) {          /* the kit, a row each; an accent solid */
        const int y = 72 + 9 * q;
        char t[2] = {KIT[q], 0};
        wb_text(1, y - 3, t, WB_DIM);
        for (s = 0; s < 16; s++) {
            x = WF_X + WF_P * s;
            if (r->dhit[s] >> q & 1) { if (r->dhit[s] >> (4 + q) & 1) wb_box(x + 1, y - 3, 5, 7, WB_INK); else wb_box(x + 2, y - 2, 3, 5, WB_DIM); }
            else wb_px(x + 3, y, WB_FAINT);
        }
    }
    if (r->bass_on) {                                   /* the bass: a bar a note, as long as it is, a higher one higher */
        wb_text(1, 82, "B", WB_DIM);
        for (s = 0; s < 32; s++) if (r->blen[s]) {
            const int y = 103 - 4 * (r->bdeg[s] > 8 ? 8 : r->bdeg[s]), x0 = WF_X + WF_P * s / 2, x1 = x0 + WF_P * r->blen[s] - 1;
            wb_box(x0, y - 1, (x1 > WF_X + 16 * WF_P ? WF_X + 16 * WF_P : x1) - x0, 3, WB_INK);
        }
    }
    if (at >= 0) {                                      /* STEPS, BSTEP: the place boxed, solid on top if it stabs; its length along the foot */
        x = WF_X + WF_P * at;
        wb_frame(x, 52, WF_P, 54, WB_INK);
        if (r->cur_len) wb_box(x + 1, 53, WF_P - 2, 2, WB_INK);
        for (i = 0; i < WF_P * (int)r->cur_len - 1 && x + i < 120; i++) wb_px(x + i, 106, WB_INK);
    } else {                                            /* the needle */
        x = WF_X + (int)((pos >> 8) * (uint32_t)(16 * WF_P) / 256u);
        for (i = 52; i < 106; i++) wb_px(x, i, WB_INK);
    }
    wb_foot(r);
    wb_load(r);
    if ((sw_page == PG_BASS || sw_page == PG_BASS2 || sw_page == PG_BASS3 || sw_page == PG_BASS4) && !sw_kv[K_BS_LEVEL]) {   /* (nothing to hear: where its level is) */
        w = wb_tw("OFF: MIXER");
        wb_box(WB_C - w / 2 - 2, 86, w + 4, 9, WB_BG); wb_text(WB_C - w / 2, 87, "OFF: MIXER", WB_DIM);
    }
    return 1;
}
#endif

/* rows y0 .. y0 + 119 (y0: 0 or 120) into px, which comes filled with the ground */
static void wb_strip(const Record *r, uint16_t *px, int y0)
{
    const uint32_t pos = r->view >= 0 ? (uint32_t)r->view & 0xFFFFu : r->pos_drawn;
    const float ang = (float)pos * (6.2831853f / 65536.0f);
    if (!wb_have) { wb_have = 1; wb_init(); }
    wb_p = px; wb_y0 = y0 / 2;
    if (!y0) { wb_inks(); wb_listen(r); wb_watch(r); }
    if (r->help) { wb_card(r); return; }
    if (r->big) { wb_list(r); wb_pips(r); wb_word(r); return; }
    if (wb_is_picture(r)) { wb_picture(r); wb_pips(r); wb_word(r); return; }
#if WB_STRIPS
    if (wb_flat(r, pos)) { wb_pips(r); wb_word(r); return; }
#endif
    wb_grooves(r, pos);
    wb_rim(r, ang);
    wb_label(r, pos, ang);
    wb_box(WB_C, r->view >= 0 ? 11 : 3, 1, r->view >= 0 ? 29 : 37, WB_INK);   /* the needle */
    if (r->view >= 0) { wb_box(54, 0, 13, 12, WB_BG); wb_frame(54, 0, 13, 12, WB_INK); if (r->cur_len) wb_box(58, 3, 5, 6, WB_INK); }   /* STEPS: the place boxed, solid if it stabs */
    else wb_box(59, 0, 3, 3, WB_INK);
    if (!r->bar_mark) wb_letters(r);
    wb_corners(r);
    wb_foot(r);
    wb_load(r);
    if ((sw_page == PG_BASS || sw_page == PG_BASS2 || sw_page == PG_BASS3 || sw_page == PG_BASS4) && !sw_kv[K_BS_LEVEL]) {   /* (nothing to hear: where its level is) */
        const int w = wb_tw("OFF: MIXER");
        wb_box(WB_C - w / 2 - 2, 86, w + 4, 9, WB_BG); wb_text(WB_C - w / 2, 87, "OFF: MIXER", WB_DIM);
    }
    wb_pips(r);
    wb_word(r);
}
