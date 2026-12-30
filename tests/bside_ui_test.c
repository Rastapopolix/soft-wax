/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax's B side, its words (WAX_B=1): every knob of every page at every value it can have, at rest and turning, as the
 * screen draws it. Nothing off the screen, over another word or run into it; a box clear of the next and of its own word; a
 * number never cut to another number; the name at the foot the turned knob's, whole. -v: each word that was shortened. */
#include <stdio.h>
extern double fabs(double);
#include <sys/mman.h>
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t o) { return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {}
typedef struct { int x, y, w, h; char s[24]; } word_t;
static word_t W[120]; static int nw, on_;
static char C[600][2][24]; static int nc, verbose, pics;
static char F[4000][90]; static int nf; static int kinds[8];
static const char *KIND[8] = {"off the screen", "over another word", "run together", "boxes touch", "a word against its box", "a number cut to another", "the wrong or a cut name", "past the label's edge"};
static char where[40];
static void say(int x, int y, int w, int h, const char *s) { if (on_ && nw < 120 && w > 0) { word_t *t = &W[nw++]; t->x = x; t->y = y; t->w = w; t->h = h; t->s[0] = 0; if (s) { snprintf(t->s, 24, "%s", s); } else t->s[0] = 1, t->s[1] = 0; } }
static void bad(int k, const char *a, const char *b)
{
    char t[90]; snprintf(t, 90, "%s: %s: %s | %s", KIND[k], where, a, b);
    for (int i = 0; i < nf; i++) if (!strcmp(F[i], t)) return;
    if (nf < 4000) strcpy(F[nf++], t);
    kinds[k]++;
}
static int number(const char *s) { return (*s >= '0' && *s <= '9') || ((*s == '+' || *s == '-' || *s == '.') && s[1] >= '0' && s[1] <= '9'); }
static double val(const char *s) { double v = 0, f = 0; int n = *s == '-'; if (*s == '-' || *s == '+') s++; for (; (*s >= '0' && *s <= '9') || *s == '.'; s++) { if (*s == '.') f = 1; else { v = v * 10 + (*s - '0'); if (f) f *= 10; } } if (f > 1) v /= f; return n ? -v : v; }
/* a time in bars: 1/2D/2, 1/4D, 1 BAR/4, BAR/4 (a halved one may be shown as the time it is) */
static double bars(const char *s)
{
    double v = 1; int n;
    if (!strncmp(s, "1 BAR", 5)) s += 5; else if (!strncmp(s, "BAR", 3)) s += 3;
    else if (!strncmp(s, "1/", 2) && sscanf(s + 2, "%d", &n) == 1) { v /= n; for (s += 2; *s >= '0' && *s <= '9'; s++) {} } else return -1;
    if (*s == 'D') { v *= 1.5; s++; } else if (*s == 'T') { v /= 1.5; s++; }
    if (*s == '/' && sscanf(s + 1, "%d", &n) == 1) { v /= n; for (s++; *s >= '0' && *s <= '9'; s++) {} }
    return *s ? -1 : v;
}
static void cut(const char *a, const char *b)
{
    if (!on_) return;
    if (bars(a) > 0 && fabs(bars(a) - bars(b)) < 1e-9) return;
#if WB_STRIPS
    if (strlen(a) == 5 && !strcmp(a + 2, "/16") && !strncmp(a, b, 2) && !b[2]) return;   /* (the strips' row: 10/16 hits as 10) */
#endif
    if (number(a) && strcmp(a, "1 BAR/2")) {   /* (half a bar: BAR/2) */
        double u = val(a), v = val(b); const char *p = a, *q = b;
        if (strstr(a, "MS") && strchr(b, 'S') && !strstr(b, "MS")) v *= 1000;
        while ((*p >= '0' && *p <= '9') || strchr("+-.", *p) && *p) p++; while ((*q >= '0' && *q <= '9') || strchr("+-.", *q) && *q) q++;
        if (u - v > 5.01 || v - u > 5.01 || (strchr(a, '/') && strcmp(a, b)) || (strchr(a, '%') && !strchr(b, '%') && b[0])) bad(5, a, b);
    }
    if (number(a) && !strchr(a, '/')) return;
    { const char *p = a, *q = b; while (*p == *q && *p) p++, q++; if (*p != *q) { for (int i = 0; i < nc; i++) if (!strcmp(C[i][0], a) && !strcmp(C[i][1], b)) return; if (nc < 600) { snprintf(C[nc][0], 24, "%s", a); snprintf(C[nc++][1], 24, "%s", b); } } }
}
static void look(const char *name)                      /* the picture just drawn */
{
    int foot = 0;
    pics++;
    for (int i = 0; i < nw; i++) {
        word_t *a = &W[i]; const int box = a->s[0] == 1;
        if (a->x < 0 || a->y < 0 || a->x + a->w > 120 || a->y + a->h > 120) bad(0, box ? "a box" : a->s, "");
        if (name && a->y >= 112 && !strcmp(a->s, name)) foot = 1;
        if (!box && a->y > 45 && a->y + a->h < 75 && a->x + a->w / 2 > 56 && a->x + a->w / 2 < 64 && a->w <= (REC.k_mark ? 29 : 35) && !REC.big && !REC.help && !wb_is_picture(&REC)) {   /* on the label: in its disc */
            const int X = a->w / 2 + 1, y0 = a->y - 60, y1 = a->y + 6 - 60, Y = (y0 < 0 ? -y0 : y0) > (y1 < 0 ? -y1 : y1) ? y0 : y1;
            if (X * X + Y * Y > 20 * 20 + 6) bad(7, a->s, "");
        }
        if (!box && !a->s[1]) continue;                 /* (a letter on the record) */
        for (int j = i + 1; j < nw; j++) {
            word_t *b = &W[j]; const int bb = b->s[0] == 1, gap = a->x < b->x ? b->x - a->x - a->w : a->x - b->x - b->w;
            if (!bb && !b->s[1]) continue;
            if (a->y >= b->y + b->h || b->y >= a->y + a->h) continue;
            if (box && bb) { if (gap < 2) { char q[24]; snprintf(q, 24, "%d+%d, %d+%d", a->x, a->w, b->x, b->w); bad(3, q, ""); } continue; }
            if (box != bb) {                            /* a box and a word: in it with two cells clear each side, or clear of it */
                word_t *B = box ? a : b, *t = box ? b : a; const int in = t->x >= B->x && t->x + t->w <= B->x + B->w;
                if (in ? t->x - B->x < 2 || B->x + B->w - t->x - t->w < 2 : gap < 1) bad(4, t->s, "");
                continue;
            }
            if (gap < 0) { if (strcmp(a->s, b->s)) bad(1, a->s, b->s); }
            else if (gap < (a->y >= 112 ? wb_is_picture(&REC) ? 5 : 8 : 3)) bad(2, a->s, b->s);
        }
    }
    if (name && !foot) bad(6, name, "");
}
static void frames(uint32_t n) { static int32_t out[2 * BLOCK]; while (n--) { fm1_ms += 17; app_frame(fm1_ms); for (int i = 0; i < 24; i++) app_audio_block(out, BLOCK, 0); } }
static void draw(const char *name, uint32_t turned) { on_ = 0; frames(2); nw = 0; sw_frame_ms = 0; if (turned) { sw_turned = turned; sw_turned_ms = fm1_ms; } else { sw_turned = 0; sw_turned_ms = 0; } on_ = 1; sw_draw(); on_ = 0; look(name); }
int main(int argc, char **argv)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    static uint8_t def[K_COUNT];
    verbose = argc > 1;
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_state(); flash_ok = 0; wb_say = say; wb_cut = cut;
    frames(200);
    for (uint32_t i = 0; i < K_COUNT; i++) def[i] = knob[i];
    for (uint32_t p = 0; p < K_COUNT / 4u; p++) for (uint32_t j = 0; j < 4u; j++) {
        const uint32_t k = p * 4u + j;
        if (sw_spare(k)) continue;
        for (uint32_t v = 0; v <= K_MAX[k]; v++) {
            if (k == K_PR_LOAD || k == K_PR_SAVE || k == K_LP_CLEAR || k == K_BS_MODE) v = K_MAX[k];
            sw_page = p; if (k != K_PR_LOAD && k != K_PR_SAVE && k != K_LP_CLEAR) knob[k] = (uint8_t)v;
            snprintf(where, 40, "%s", PAGE_NAME[p]);
            draw(0, 0); sw_page = p; draw(sw_is_setup(p) || p == PG_STEPS || p == PG_BSTEPS ? 0 : sw_knob_name(k), k + 1u);
        }
        knob[k] = def[k];
    }
    /* values side by side: each page with every knob at its longest */
    for (uint32_t p = 0; p < K_COUNT / 4u; p++) {
        for (uint32_t j = 0; j < 4u; j++) { const uint32_t k = p * 4u + j; uint32_t best = 0, at = def[k]; char v[24];
            if (sw_spare(k) || k == K_PR_LOAD || k == K_PR_SAVE || k == K_LP_CLEAR || k == K_BS_MODE) continue;
            for (uint32_t x = 0; x <= K_MAX[k]; x++) { sw_kv[k] = knob[k] = (uint8_t)x; sw_val_text(k, v); if (str_len(v) > best) best = str_len(v), at = x; } knob[k] = (uint8_t)at; }
        sw_page = p; snprintf(where, 40, "%s, long", PAGE_NAME[p]); frames(4); draw(0, 0);
        for (uint32_t j = 0; j < 4u; j++) if (!sw_spare(p * 4u + j)) { sw_page = p; draw(0, p * 4u + j + 1u); }
        for (uint32_t j = 0; j < 4u; j++) knob[p * 4u + j] = def[p * 4u + j];
    }
    /* the chord on the label: every kind on every root; and on STEPS, where it turns */
    snprintf(where, 40, "the chord");
    for (uint32_t c = 0; c < CH_TYPES; c++) for (uint32_t sc = 0; sc < (c == CH_SCALE ? SC_TYPES : 1u); sc++) for (uint32_t r = 48; r < 60; r++) { knob[K_CHORD] = (uint8_t)c; knob[K_SCALE] = (uint8_t)sc; sw_root = r; sw_page = PG_VOICE; draw(0, 0); }
    knob[K_CHORD] = def[K_CHORD]; knob[K_SCALE] = def[K_SCALE];
    /* a knob really turned: it alone moves, it is the one marked, on its page, its name at the foot */
    for (uint32_t p = 0; p < PG_PRESETS; p++) for (uint32_t j = 0; j < 4u; j++) {
        const uint32_t k = p * 4u + j; uint8_t was[K_COUNT]; int moved = 0, up;
        if (sw_spare(k) || k == K_LP_CLEAR || k == K_BS_MODE || k == K_FD_IN || p == PG_TIME || p == PG_FADERS || p == PG_STEPS || p == PG_BSTEPS) continue;
        sw_page = p; sw_turned = 0; sw_turned_ms = 0; frames(3); memcpy(was, knob, sizeof was); up = knob[k] < K_MAX[k];
        fm1_in.enc_steps[2u + j] += up ? 1 : -1; frames(3);
        for (uint32_t i = 0; i < K_COUNT; i++) moved += knob[i] != was[i];
        snprintf(where, 40, "%s KNOB %u", PAGE_NAME[p], j + 1u);
        if (moved > 1 && verbose) { printf("  %s moves too:", sw_knob_name(k)); for (uint32_t i = 0; i < K_COUNT; i++) if (i != k && knob[i] != was[i]) printf(" %s %u>%u", sw_knob_name(i), was[i], knob[i]); printf("\n"); }
        if (moved > 1 && (p == PG_CHORD || p == PG_SCALE)) moved = 1;   /* (SCALE's knobs turn CHORD to SCALE; ENGINE brings the sound's own four) */
        if (moved != 1 || knob[k] == was[k] || REC.k_mark != j + 1u || wb_page != p || strcmp(REC.k_tabs[REC.k_tab_on], sw_knob_name(k)) || strcmp(REC.k_label[j], sw_knob_short(k))) bad(6, sw_knob_name(k), REC.k_tabs[REC.k_tab_on]);
        memcpy(knob, was, sizeof was);
    }
    /* at rest, whatever was up before (another page's dials, a macro's): this page's own four in the corners, its name at the foot */
    for (uint32_t p = 0; p <= PG_PRESETS; p++) for (uint32_t m = 0; m < 2u; m++) {
        if (p == PG_STEPS || p == PG_BSTEPS) continue;  /* (their dials never go: below) */
        sw_page = m ? p : (p + 7u) % PG_PRESETS; sw_turned = sw_page * 4u + 1u; sw_turned_ms = fm1_ms; frames(3);
        if (m) { fm1_in.notes = 1u << 17; frames(20); fm1_in.notes = 0; frames(4); }
        sw_page = p; snprintf(where, 40, "%s at rest", PAGE_NAME[p]); draw(PAGE_NAME[p], 0);
        if (REC.knobs_on || REC.big) { bad(6, "not at rest", ""); continue; }
        for (uint32_t j = 0; j < 4u; j++) if (strcmp(REC.k_label[j], sw_knob_short(p * 4u + j))) bad(6, sw_knob_short(p * 4u + j), REC.k_label[j]);
        { uint32_t n = 0, at = 0, b; for (b = 0; b < PB_COUNT && !at; b++) if ((at = pb_at(b, p)) != 0u) while (n < PB_MAX && PB_LIST[b][n] != 0xFF) n++;
#if WB_STRIPS                                           /* (Andamento's strips: the row of four's words, on the dial screen) */
          if (REC.corner2[0] == 0) for (uint32_t j = 0; j < 4u; j++) { int seen = !REC.k_label[j][0]; for (int i = 0; i < nw; i++) seen |= W[i].y < 48 && !strcmp(W[i].s, wb_four(&REC, (int)j)); if (!seen) bad(6, wb_four(&REC, (int)j), "a knob's word not drawn"); }
#else
          if (REC.corner2[0] == 0) for (uint32_t j = 0; j < 4u; j++) { int seen = !REC.k_label[j][0]; for (int i = 0; i < nw; i++) seen |= !strcmp(W[i].s, wb_says(&REC, (int)j)); if (!seen) bad(6, wb_says(&REC, (int)j), "a corner's word not drawn"); }
#endif
#if !WB_STRIPS
          if (b <= PB_COUNT && at && pb_at(3, p)) for (uint32_t j = 0; j < 4u; j++) if (strcmp(wb_says(&REC, (int)j), wb_whole(&REC, (int)j))) bad(6, wb_whole(&REC, (int)j), "SEL's pages: whole words");
#endif
          if (at && (wb_marks != n || wb_mark != at)) bad(6, PAGE_NAME[p], "the marks for its button's pages"); }
    }
    /* arriving by SELECT: every page's name on the same row, in the middle or as near as its low corners let it, whatever kind of page
     * (Theo 2026-12-26: from ECHO to TIME to TAPE the name was in three places); a knob turned: its name, then the page's again */
    for (uint32_t b = 0; b < PB_COUNT; b++) for (uint32_t q = 0; q < PB_MAX && PB_LIST[b][q] != 0xFF; q++) {
        const uint32_t p = PB_LIST[b][q]; const char *n = PAGE_NAME[p]; int at = 0, tip = 0;
        if (p == PG_ABOUT || p == PG_STEPS || p == PG_BSTEPS) continue;
        for (uint32_t m = 0; m < 2u; m++) {
            sw_page = p; sw_turned = 0; sw_turned_ms = fm1_ms; frames(4);
            if (m) { if (p >= PG_PRESETS || sw_spare(p * 4u)) continue; sw_turned = p * 4u + 1u; sw_turned_ms = fm1_ms; frames(95); }
            snprintf(where, 40, "%s, %s", n, m ? "a knob let go" : "just opened"); nw = 0; sw_frame_ms = 0; on_ = 1; sw_draw(); on_ = 0; look(0);
            for (at = 0, tip = 0; tip < nw; tip++) if (W[tip].y == 113 && !strcmp(W[tip].s, n)) at = W[tip].x + W[tip].w / 2;
            if (at < 38 || at > 86 || ((REC.big || wb_is_picture(&REC)) && (at < 59 || at > 61))) bad(6, n, "not at the foot");
        }
    }
    /* the load (Theo 2026-12-27): no word on the record; a small bar at the right edge while it is high, blinking when there is no room; its number on SAVE HELD */
    { static uint16_t px[240 * 120]; uint32_t p, t; for (p = PG_CHORD; p <= PG_PAD3; p++) for (uint32_t hot = 0; hot < 3u; hot++) { int seen = 0, word = 0, name = 0;
        sw_page = p; snprintf(where, 40, "%s, the load %s", PAGE_NAME[p], hot ? hot > 1u ? "at the top" : "high" : "low"); draw(PAGE_NAME[p], 0);
        str_cpy(REC.corner2, hot ? "LOAD" : "", 10); sw_cpu_peak_q8 = hot ? hot > 1u ? 256u : 230u : 150u;
        for (t = 0; t < 8u; t++) { for (int i = 0; i < 240 * 120; i++) px[i] = wb_c[WB_BG]; fm1_ms += 200u; nw = 0; on_ = 1; wb_strip(&REC, px, 0); on_ = 0; seen += px[118 * 240 + 234] == wb_c[hot > 1u ? WB_INK : WB_DIM] && px[118 * 240 + 234] != wb_c[WB_BG];
            for (int i = 0; i < nw; i++) { word |= !strncmp(W[i].s, "LOAD", 4); name |= W[i].y >= 112 && !strcmp(W[i].s, PAGE_NAME[p]); } }
        look(PAGE_NAME[p]); if (word || !name || seen != (hot ? hot > 1u ? 4 : 8 : 0)) { char q[24]; snprintf(q, 24, "seen %d of 8", seen); bad(6, "the load's bar", q); } } REC.corner2[0] = 0; }
    { int load = 0; sw_page = PG_DUB; frames(4); fm1_in.buttons = 1u << SW_BTN_SAVE; fm1_in.pressed |= 1u << SW_BTN_SAVE; frames(60); snprintf(where, 40, "SAVE held"); nw = 0; sw_frame_ms = 0; sw_cpu_peak_q8 = 256u; on_ = 1; sw_draw(); on_ = 0; look(0);
      for (int i = 0; i < nw; i++) load |= !strcmp(W[i].s, "LOAD 100%"); if (!load) bad(6, "LOAD", "not on SAVE HELD"); fm1_in.buttons = 0; fm1_in.released |= 1u << SW_BTN_SAVE; frames(20); }
    /* a macro held: HOLD: KEEP on the label; HOLD pressed: KEPT */
    { static const char *const SAYS[2][2] = {{"HOLD:", "KEEP"}, {"KEPT", "KEPT"}}; sw_page = PG_DUB; sw_turned = 0; sw_turned_ms = 0; frames(20); fm1_in.notes = 1u << 13; fm1_in.notes_pressed |= 1u << 13; frames(20);
      for (int k = 0; k < 2; k++) { int a = 0, b = 0; snprintf(where, 40, "a macro held%s", k ? ", kept" : ""); if (k) { fm1_in.notes |= 1u << 3; fm1_in.notes_pressed |= 1u << 3; frames(6); fm1_in.notes &= ~(1u << 3); frames(3); }
        nw = 0; sw_frame_ms = 0; on_ = 1; sw_draw(); on_ = 0; look(0); for (int i = 0; i < nw; i++) { a |= !strcmp(W[i].s, SAYS[k][0]) || (WB_STRIPS && !strncmp(W[i].s, SAYS[k][0], strlen(SAYS[k][0]))); b |= !strcmp(W[i].s, SAYS[k][1]) || (WB_STRIPS && strstr(W[i].s, SAYS[k][1]) != 0); } if (!a || !b) bad(6, SAYS[k][0], "not on the label"); }
      fm1_in.notes = 0; frames(30); }
    /* STEPS, BSTEP: PLACE turned, its name; a moment later the page's, with all four labels */
    for (uint32_t q = 0; q < 2u; q++) {
        const uint32_t p = q ? PG_BSTEPS : PG_STEPS; int low = 0;
        sw_page = p; sw_turned = 0; sw_turned_ms = 0; frames(20); snprintf(where, 40, "%s", PAGE_NAME[p]);
        fm1_in.enc_steps[2] += 1; frames(6); nw = 0; sw_frame_ms = 0; on_ = 1; sw_draw(); on_ = 0; look(sw_knob_name(p * 4u));
        frames(120); nw = 0; sw_frame_ms = 0; on_ = 1; sw_draw(); on_ = 0; look(PAGE_NAME[p]);
        for (int i = 0; i < nw; i++) low += WB_STRIPS ? !strcmp(W[i].s, wb_four(&REC, 2)) || !strcmp(W[i].s, wb_four(&REC, 3)) : !strcmp(W[i].s, wb_says(&REC, 2)) || !strcmp(W[i].s, wb_says(&REC, 3));
        if (low != 2) bad(6, "its lower labels", "gone");
    }
    /* a page button held: its list, each page lit; and the pages opened by it, one press each */
    for (uint32_t b = 0; b < PB_COUNT; b++) {
        fm1_in.buttons |= 1u << PB_ID[b]; fm1_in.pressed |= 1u << PB_ID[b]; frames(30); fm1_in.enc_steps[0] -= 14; frames(4);
        for (uint32_t q = 0; q < PB_MAX && PB_LIST[b][q] != 0xFF; q++) {
            if (q) { fm1_in.enc_steps[0] += 1; frames(4); }
            snprintf(where, 40, "held, %s", PAGE_NAME[PB_LIST[b][q]]); nw = 0; sw_frame_ms = 0; on_ = 1; sw_draw(); on_ = 0; look(0);
            { int lit = 0; for (int i = 0; i < nw; i++) lit |= !strcmp(W[i].s, PAGE_NAME[PB_LIST[b][q]]); if (!lit || sw_page != PB_LIST[b][q] || strcmp(REC.b_line[REC.b_sel], PAGE_NAME[PB_LIST[b][q]])) bad(6, PAGE_NAME[PB_LIST[b][q]], "its list"); }
            {   /* the list: as many as there are, eight at the most, Tessera's 11 cells apart (Theo 2026-12-30) */
                int ys[8], rows = 0, n = 0; while (n < (int)PB_MAX && PB_LIST[b][n] != 0xFF) n++;
                for (int i = 0; i < nw; i++) if (W[i].s[0] != 1 && W[i].x == 10 && W[i].y > 10 && W[i].y < 108) { if (rows < 8) ys[rows] = W[i].y; rows++; }
                if (rows != (n < 8 ? n : 8)) bad(6, PAGE_NAME[PB_LIST[b][q]], "how many rows");
                for (int i = 1; i < rows && i < 8; i++) if (ys[i] - ys[i - 1] != 11) bad(6, PAGE_NAME[PB_LIST[b][q]], "its rows' spacing");
            }
        }
        fm1_in.buttons = 0; fm1_in.released |= 1u << PB_ID[b]; frames(4);
    }
    /* the black keys held: HOLD, SPEED, the macros; from a record page, from TIME, from a picture */
    { static const uint8_t BK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25}; static const uint8_t PGS[4] = {PG_VOICE, PG_TIME, PG_DUB, PG_STEPS};
      for (uint32_t q = 0; q < 4u; q++) for (uint32_t b = 0; b < 11u; b++) {
        if (b == 4u) continue;
        sw_page = PGS[q]; sw_turned = 0; frames(3); fm1_in.notes = 1u << BK[b]; frames(50); if (b == 1u || b == 3u || b > 4u) fm1_in.enc_steps[3] += 2;
        for (int i = 0; i < 6; i++) { frames(6); snprintf(where, 40, "%s, black key %u held", PAGE_NAME[PGS[q]], b + 1u); nw = 0; sw_frame_ms = 0; on_ = 1; sw_draw(); on_ = 0; look(0); }
        fm1_in.notes = 0; frames(20);
      } }
    /* the help cards: every knob's, every black key's; SAVE's; ABOUT */
    for (uint32_t k = 0; k < K_COUNT + 11u; k++) {
        if (k < K_COUNT && sw_spare(k)) continue;
        hp_card = 0; REC.h_foot[0] = 0;
        if (k < K_COUNT ? !help_knob(k) : !help_key(k - K_COUNT)) { snprintf(where, 40, "a card"); bad(6, REC.h_title, "does not fit"); }
        for (uint32_t c = 0; c < hp_cards; c++) { hp_card = c; if (k < K_COUNT) help_knob(k); else help_key(k - K_COUNT); static uint16_t px[240 * 240]; REC.help = 1; snprintf(where, 40, "%s, its card", REC.h_title); nw = 0; on_ = 1; wb_strip(&REC, px, 0); on_ = 0; look(0); REC.help = 0; }
    }
    /* the looks: SAVE + GLO round all six; the vinyls the A side's; MOSAIC kept in a byte the A side reads as NIGHT */
    { static const char *const L[6] = {"NIGHT", "DAY", "OXBLOOD", "BOTTLE", "DUB BLUE", "MOSAIC"}; static uint8_t im[PR_LEN];
      sw_day = sw_vinyl = 0; snprintf(where, 40, "the looks");
      for (int i = 1; i < 7; i++) {
        fm1_in.buttons |= 1u << SW_BTN_SAVE; fm1_in.pressed |= 1u << SW_BTN_SAVE; frames(2); fm1_in.buttons |= 1u << SW_BTN_LOOK; fm1_in.pressed |= 1u << SW_BTN_LOOK; frames(3); fm1_in.buttons = 0; fm1_in.released |= 1u << SW_BTN_SAVE | 1u << SW_BTN_LOOK; frames(2);
        const char *n = sw_day ? "DAY" : sw_vinyl ? VINYL_NAME[sw_vinyl] : "NIGHT"; if (strcmp(n, L[i % 6])) bad(6, L[i % 6], n);
        pr_seal(im); if ((im[14] & 7u) != (i == 5 ? 7u : i == 6 ? 0u : i == 1 ? 1u : (unsigned)(i - 1) << 1)) bad(6, n, "not kept right"); if (sw_vinyl == 4u && ((knob[K_PR_MODE] & 3u) != ((im[14] >> 3) & 3u))) bad(6, n, "spills into PRESET LOAD");
      } }
    if (verbose) { for (int i = 0; i < nc; i++) printf("  cut: %-12s > %s\n", C[i][0], C[i][1]); for (int i = 0; i < nf; i++) printf("  %s\n", F[i]); }
    for (int i = 0; i < 8; i++) if (kinds[i]) printf("  %4d x %s\n", kinds[i], KIND[i]);
    printf("bside_ui_test: %d pictures, %d words shortened, %d wrong\n", pics, nc, nf);
    return nf != 0;
}
