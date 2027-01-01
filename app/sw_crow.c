/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (Soft Wax) */
/* CROW (1.1): a monome crow on the USB host (the platform's usb_host.c, its CDC slot: UH_CDC), and through crow's ii
 * Just Friends and W/. crow takes short Lua lines over its USB serial port, each ending in a newline, a USB packet of
 * whole lines run as one chunk; it says ^^stream(n,v) and ^^change(n,s) back (monome/crow, GPL-3.0: lib/caw.c,
 * lua/output.lua, lua/input.lua; Tessera MIDI's crow.c the model). No crow code or tables are used here.
 *
 * Contexts: the lines are made in the audio block (cw_tick and the events it is told of), one writer; TIMER5
 * (usb_host.c) takes them (crow_take) and hands crow's text in (crow_in), one reader. */
#define CW_Q 256u                                       /* the text queue, bytes (a power of two) */
static char cw_q[CW_Q] SW_POOL;
static struct {
    volatile uint32_t qw, qr;                           /* the queue's writer and reader */
    char ln[48];                                        /* crow's line being read (TIMER5) */
    uint8_t lnn;
    volatile int16_t in_mv[2];                          /* each input's last STREAM value, mV */
    volatile uint8_t in_hi[2], in_seq[2];               /* a change's level; the values heard (a count) */
} cw SW_POOL;                                           /* (the pool: .bss is full; cw_boot clears it) */
static void cw_boot(void) { memset(&cw, 0, sizeof cw); }
#if !(MELODEE_USB_HOST && UH_CDC)
static uint8_t uh_crow;                                 /* (no USB host here: the tests set it) */
#endif

static int crow_wants(void) { return cw.qw != cw.qr; }
static uint32_t cw_room(void) { return CW_Q - (cw.qw - cw.qr); }
static int cw_line(char *b, char *e)                    /* b..e and a newline into the queue: 0 no room (later) */
{
    uint32_t n, i;
    *e++ = '\n';
    n = (uint32_t)(e - b);
    if (cw_room() < n) return 0;
    for (i = 0; i < n; i++) cw_q[(cw.qw + i) & (CW_Q - 1u)] = b[i];
    RING_PUBLISH();                                     /* (the bytes before the count: TIMER5 reads them) */
    cw.qw += n; mon_line(mon_out, b, n - 1u);
    return 1;
}
static uint32_t crow_take(uint8_t *b, uint32_t max)     /* TIMER5: whole lines, as many as fit max */
{
    uint32_t r = cw.qr, w = cw.qw, n = 0, end = 0;
    while (r + n != w && n < max) {
        char c = cw_q[(r + n) & (CW_Q - 1u)];
        b[n++] = (uint8_t)c;
        if (c == '\n') end = n;
    }
    if (!end && n == max) end = n;                      /* (a line longer than a packet: crow joins the pieces) */
    cw.qr = r + end;
    return end;
}
static char *cw_s(char *d, const char *s) { while (*s) *d++ = *s++; return d; }
static char *cw_u(char *d, uint32_t v)                  /* v in decimal */
{
    char t[10];
    uint32_t n = 0;
    do t[n++] = (char)('0' + v % 10u); while (v /= 10u);
    while (n) *d++ = t[--n];
    return d;
}
static char *cw_volts(char *d, int32_t mv)              /* mV as volts: "-1.25", "5", "0.083" */
{
    uint32_t a = (uint32_t)(mv < 0 ? -mv : mv), f = a % 1000u;
    if (mv < 0) *d++ = '-';
    d = cw_u(d, a / 1000u);
    if (f) {
        *d++ = '.';
        *d++ = (char)('0' + f / 100u);
        if (f % 100u) { *d++ = (char)('0' + f / 10u % 10u); if (f % 10u) *d++ = (char)('0' + f % 10u); }
    }
    return d;
}
static int32_t cw_num(const char *p)                    /* "-0.12345678", "3", "1e-05" as mV (rounded down) */
{
    int32_t s = 1, v = 0, f = 0, k = 1000;
    if (*p == '-') s = -1, p++;
    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++) if (k > 1) k /= 10, f += (*p - '0') * k;
    if (*p == 'e' && p[1] == '-') return 0;             /* (tiny) */
    return s * (v * 1000 + f);
}
static void cw_parse(const char *l)                     /* "^^stream(1,2.5)", "^^change(2,1)" */
{
    static const char *const W[2] = {"^^change(", "^^stream("};
    uint32_t i, ch, st;
    if (l[0] != '^' || l[1] != '^') return;
    st = l[2] == 's';
    for (i = 0; W[st][i]; i++) if (l[i] != W[st][i]) return;
    ch = (uint32_t)(l[i] - '1');
    if (ch > 1u || l[i + 1] != ',') return;
    if (st) { int32_t v = cw_num(l + i + 2); cw.in_mv[ch] = (int16_t)(v < -10000 ? -10000 : v > 10000 ? 10000 : v); cw.in_seq[ch]++; return; }
    cw.in_hi[ch] = (uint8_t)(l[i + 2] == '1');
    cw.in_seq[ch]++;
}
static void crow_in(const uint8_t *b, uint32_t n)       /* TIMER5: crow's text as it came (its lines end "\n\r") */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        char c = (char)b[i];
        if (c == '\n' || c == '\r') {
            if (cw.lnn && cw.lnn < sizeof cw.ln) cw.ln[cw.lnn] = 0, mon_line(mon_in, cw.ln, cw.lnn), cw_parse(cw.ln);
            cw.lnn = 0;
        } else if (cw.lnn < sizeof cw.ln) cw.ln[cw.lnn++] = c;
        else cw.lnn = sizeof cw.ln;                     /* (too long: not one of ours) */
    }
}

/* ------------------------------------------------------------------ what Soft Wax sends to crow --- */
/* OUT 1-4 (CROW): OFF; a 10 ms pulse of 5 V at each CLOCK 16th, BEAT, BAR line (PLAY running), each KICK, SNARE, HATS
 * or PERC hit (MIDI's or Soft Wax's drums alike), each STAB, each bass note (B TRIG); or 1 V an octave, 0 V at C3:
 * the stab's ROOT, the BASS's note. IN 1-2 (CROW 2): OFF, or a FADERS link's target (a setting, SPEED, THROW, HOLD,
 * REV): crow streams the input 50 times a second, 0 .. 5 V as the link's 0 .. 127 (a key action at 2.5 V, as 64).
 * JF and W/ (CROW 2): the stab's chord (each note) or the bass played on Just Friends (synth mode) or W/ synth (its AR
 * mode), plucked: play_note(pitch, level), 1 V an octave from C3, the velocity as 0 .. 5 V; no note-offs.
 * PAD: the pad's chord held there instead (cw_pads), each note a voice of its own, let go at level 0 (JF's SUSTAIN; W/ gated).
 * JF OCTAVE and W/ OCTAVE (CROW 3) move those notes by -2 .. +2 octaves, from the next note on; no set-up again.
 * Nothing goes to crow while all eight (CROW, CROW 2) are OFF. A change of any, or crow plugged in, sends crow.reset() (crow's own
 * script stops) and then each output's and input's set-up and the ii modes, a line a block; events wait meanwhile. */
#define CW_II 8u                                        /* ii notes waiting at most (a chord's six, a bass) */
static struct {
    volatile uint8_t trig[4];                           /* a pulse owed on the output (the events set it) */
    volatile int16_t root, bass;                        /* ROOT, BASS: the note + 1 (0: none yet) */
    int16_t sent[4];                                    /* ROOT, BASS: the mV sent (CW_NONE: none) */
    uint32_t key, cfg;                                  /* the settings set up; the set-up's next line (0: done) */
    uint8_t ii_m[CW_II], ii_n[CW_II], ii_v[CW_II];      /* the ii notes waiting: module (0 JF, 1 W/), note, level */
    volatile uint8_t ii_w;                              /* (written by the events) */
    uint8_t ii_r;
    uint8_t pt[2][6], pc[2][6], pn[2];                  /* PAD on JF, W/: each voice's note wanted and sent (+ CW_PB; 0: none), the next voice */
    uint16_t rest;                                      /* blocks until JF takes calls (CW_REST) */
    uint8_t in_v[2], in_seq[2], in_high;                /* each input's last value applied (+ 1: 0 none), the count heard, a key's state */
} cx SW_POOL;
#define CW_NONE (-32768)
#define CW_REST 414u                                    /* 0.3 s: JF rings its voices as it goes into mode(1), and crow gives a call up after two tries */
static void cx_boot(void) { uint32_t o; memset(&cx, 0, sizeof cx); for (o = 0; o < 4u; o++) cx.sent[o] = CW_NONE; }
static int cw_pulsed(uint32_t m) { return m >= CW_CLOCK && m <= CW_BTRIG; }
static int32_t cw_mv(int32_t note) { int32_t s = note - 48; return (s * 1000 + (s < 0 ? -6 : 6)) / 12; }
static void cw_mark(uint32_t m)                         /* an event: the outputs on it owe a pulse */
{
    uint32_t o;
    for (o = 0; o < 4u; o++) if (sw_kv[K_CW_OUT1 + o] == m) cx.trig[o] = 1;
}
static void cw_ii(uint32_t to, uint32_t note, float vel)   /* a note for JF and W/ on to */
{
    uint32_t m;
    for (m = 0; m < 2u; m++)
        if (sw_kv[K_CW_JF + m] == to && (uint8_t)(cx.ii_w - cx.ii_r) < CW_II) {
            uint32_t i = cx.ii_w % CW_II, l = (uint32_t)(vel * 50.0f + 0.5f);
            cx.ii_m[i] = (uint8_t)m; cx.ii_n[i] = (uint8_t)note; cx.ii_v[i] = (uint8_t)(l > 50u ? 50u : l);
            cx.ii_w++;
        }
}
static void cw_stab(int root, const float *f, int n, float vel)   /* sw_stab_x: a stab played */
{
    int i;
    cw_mark(CW_STAB);
    cx.root = (int16_t)(root + 1);
    for (i = 0; i < n; i++) cw_ii(CI_STAB, (uint32_t)(f[i] + 0.5f), vel);
}
static void cw_bass(int note, float vel) { cw_mark(CW_BTRIG); cx.bass = (int16_t)(note + 1); cw_ii(CI_BASS, (uint32_t)note, vel); }
static void cw_drum(uint32_t k) { cw_mark(CW_KICK + k); }   /* (DR_KICK, DR_SNARE, DR_HATS, DR_PERC: in this order) */
static void cw_step(uint32_t step)                      /* sw_step_on, PLAY running: the 16th's pulses */
{
    cw_mark(CW_CLOCK);
    if (!(step & 3u)) cw_mark(CW_BEAT);
    if (!step) cw_mark(CW_BAR);
}
static uint32_t cw_key(void)                            /* the settings as one number (0: all OFF) */
{
    uint32_t k = 0, i;
    for (i = 0; i < 8u; i++) k = k * 31u + sw_kv[K_CW_OUT1 + i];
    for (i = 0; i < 8u && !sw_kv[K_CW_OUT1 + i]; i++) {}
    return i < 8u ? (k ? k : 1u) : 0u;                  /* (k | 1 in 1.1: W/ from OFF to STAB could pass for no change) */
}
static int cw_setup(uint32_t step)                      /* the set-up's line step (1 ..): 0 no room yet */
{
    char b[48], *d = b;
    uint32_t o, m;
    if (step == 1u) return cw_line(b, cw_s(b, "crow.reset()"));
    if (step <= 5u) {                                   /* (2-5: the outputs) */
        o = step - 2u; m = sw_kv[K_CW_OUT1 + o];
        if (!m) return 1;
        d = cw_s(d, "output["); *d++ = (char)('1' + o);
        return cw_line(b, cw_s(d, cw_pulsed(m) ? "].action=pulse(0.01,5)" : "].volts=0"));
    }
    if (step <= 7u) {                                   /* (6, 7: the inputs) */
        o = step - 6u;
        d = cw_s(d, "input["); *d++ = (char)('1' + o);
        return cw_line(b, cw_s(d, sw_kv[K_CW_IN1 + o] ? "].mode('stream',0.02)" : "].mode('none')"));
    }
    if (step == 8u) {
        if (!sw_kv[K_CW_JF]) return 1;
        if (!cw_line(b, cw_s(b, "ii.pullup(true) ii.jf.mode(1)"))) return 0;
        cx.rest = CW_REST;
        return 1;
    }
    return sw_kv[K_CW_WS] ? cw_line(b, cw_s(b, sw_kv[K_CW_WS] == CI_PAD ? "ii.pullup(true) ii.wsyn.ar_mode(0)" : "ii.pullup(true) ii.wsyn.ar_mode(1)")) : 1;
}
static void cw_input(uint32_t i, uint32_t v)            /* an input's value as a FADERS link's CC value */
{
    const uint32_t t = sw_kv[K_CW_IN1 + i] - 1u, on = v >= 64u, was = (cx.in_high >> i) & 1u;
    cx.in_high = (uint8_t)((cx.in_high & ~(1u << i)) | on << i);
    if (t < K_FD_SLOT) sw_cc_knob[t] = (uint8_t)(v + 1u);
    else if (t == FD_SPEED) sw_cc_speed = (uint8_t)(v + 1u);
    else if (on != was) (void)mf_key(MC_THROW + t - FD_THROW, on);
}
/* PAD on JF or W/: the pad's chord held on the module's voices (JF six, W/ four), as PAD OUT holds it over MIDI: a note
 * the next chord keeps goes on, one it leaves is let go (its voice at level 0), a new one takes a voice at rest, the one
 * let go longest ago. PAD NOTES, OCTAVE, PITCH and EVOLVE on, and CROW 3's octave; at 3.5 V (PAD OUT's velocity 90)
 * whatever PAD LEVEL is; MIXER's PAD mute lets go. What crow has no room for goes next block. */
#define CW_PB 40                                        /* (a note + this in a byte: -24 .. 151 with the octave) */
static int cw_pad_on(void) { return uh_crow && (sw_kv[K_CW_JF] == CI_PAD || sw_kv[K_CW_WS] == CI_PAD); }
static void cw_pad_want(uint32_t m)                     /* module m's voices to the pad's notes now */
{
    const uint32_t nv = m ? 4u : 6u;
    uint8_t w[PAD_NOTES];
    uint32_t n = 0, i, j, v, k;
    if (sw_kv[K_CW_JF + m] == CI_PAD && E.pad.keep > 0 && !(mu_on & MU_PAD))
        for (i = 0; i < (uint32_t)E.pad.nwant && i < (uint32_t)E.pad.max && i < PAD_NOTES; i++) {
            if (!pad_open(&E.pad, E.pad.want[i])) continue;   /* (PAD PLAY) */
            const float x = E.pad.want[i] + E.pad.shift + 0.5f;
            if (x < 0.0f || x >= 128.0f) continue;
            k = (uint32_t)((int32_t)x + 12 * ((int32_t)sw_kv[K_CW_JFOCT + m] - 2) + CW_PB);
            for (j = 0; j < n && w[j] != k; j++) {}
            if (j == n) w[n++] = (uint8_t)k;
        }
    for (v = 0; v < nv; v++) {                          /* gone: let go */
        for (j = 0; j < n && w[j] != cx.pt[m][v]; j++) {}
        if (j == n) cx.pt[m][v] = 0;
    }
    for (j = 0; j < n; j++) {                           /* new: a voice at rest, else one let go just now */
        uint32_t at = nv;
        for (v = 0; v < nv && cx.pt[m][v] != w[j]; v++) {}
        if (v < nv) continue;
        for (i = 0; i < 2u * nv && at == nv; i++) {
            v = (cx.pn[m] + i) % nv;
            if (!cx.pt[m][v] && (i >= nv || !cx.pc[m][v])) at = v;
        }
        if (at < nv) cx.pt[m][at] = w[j], cx.pn[m] = (uint8_t)((at + 1u) % nv);
    }
}
static int cw_pad_send(void)                            /* the voices' changes, "ii.jf.play_voice(1,0.25,3.5)": 1 all sent */
{
    char b[48], *d;
    uint32_t m, v, t, c;
    for (m = 0; m < 2u; m++)
        for (v = 0; v < 6u; v++) {
            t = cx.pt[m][v]; c = cx.pc[m][v];
            if (t == c || (!m && cx.rest)) continue;    /* (JF resting: when it is done) */
            d = cw_s(b, m ? "ii.wsyn.play_voice(" : "ii.jf.play_voice(");
            *d++ = (char)('1' + v); *d++ = ',';
            d = cw_volts(d, cw_mv((int32_t)(t ? t : c) - CW_PB));   /* (let go: at the pitch it had) */
            if (!cw_line(b, cw_s(d, t ? ",3.5)" : ",0)"))) return 0;
            cx.pc[m][v] = (uint8_t)t;
        }
    return 1;
}
static void cw_tick(void)                               /* each audio block (mo_block) */
{
    char b[48], *d;
    uint32_t key = cw_key(), o, i;
    if (cx.rest) cx.rest--;
    if (uh_crow && key != cx.key) {                     /* (PAD's held notes let go before a set-up, or all OFF; kept in mind while no crow is there) */
        memset(cx.pt, 0, sizeof cx.pt);
        if (!cw_pad_send()) return;
    }
    if (!uh_crow || !key) {                             /* (none, or nothing to send: the set-up again when it comes) */
        cx.key = 0; cx.cfg = 0;
        for (o = 0; o < 4u; o++) cx.trig[o] = 0, cx.sent[o] = CW_NONE;
        cx.ii_r = cx.ii_w; cx.in_v[0] = cx.in_v[1] = 0; cx.in_seq[0] = cw.in_seq[0]; cx.in_seq[1] = cw.in_seq[1];
        return;
    }
    if (key != cx.key) { cx.key = key; cx.cfg = 1; for (o = 0; o < 4u; o++) cx.sent[o] = CW_NONE; }
    if (cx.cfg) {                                       /* (the set-up first; what came meanwhile is let go) */
        if (cw_setup(cx.cfg) && ++cx.cfg > 9u) cx.cfg = 0;
        for (o = 0; o < 4u; o++) cx.trig[o] = 0;
        cx.ii_r = cx.ii_w;
        return;
    }
    for (o = 0; o < 4u; o++) {
        const uint32_t m = sw_kv[K_CW_OUT1 + o];
        d = cw_s(b, "output["); *d++ = (char)('1' + o);
        if (cw_pulsed(m)) {
            if (cx.trig[o] && cw_line(b, cw_s(d, "]()"))) cx.trig[o] = 0;
        } else if (m == CW_ROOT || m == CW_BASS) {
            const int32_t n = m == CW_ROOT ? cx.root : cx.bass, mv = n ? cw_mv(n - 1) : 0;
            if (n && mv != cx.sent[o] && cw_line(b, cw_volts(cw_s(d, "].volts="), mv))) cx.sent[o] = (int16_t)mv;
        }
    }
    while (cx.ii_r != cx.ii_w) {                        /* ii: "ii.jf.play_note(0.25,4)" */
        i = cx.ii_r % CW_II;
        if (!cx.ii_m[i] && cx.rest) { cx.ii_r++; continue; }   /* (a stab or a bass note too early for JF: let go) */
        d = cw_s(b, cx.ii_m[i] ? "ii.wsyn.play_note(" : "ii.jf.play_note(");
        d = cw_volts(d, cw_mv(cx.ii_n[i]) + 1000 * ((int32_t)sw_kv[K_CW_JFOCT + cx.ii_m[i]] - 2)); *d++ = ',';
        d = cw_volts(d, (int32_t)cx.ii_v[i] * 100);
        if (!cw_line(b, cw_s(d, ")"))) break;
        cx.ii_r++;
    }
    cw_pad_want(0); cw_pad_want(1);
    (void)cw_pad_send();
    for (i = 0; i < 2u; i++)                            /* the inputs: a new value on to its target */
        if (sw_kv[K_CW_IN1 + i] && cw.in_seq[i] != cx.in_seq[i]) {   /* (only a value crow sent: not 0 V before it) */
            int32_t mv = cw.in_mv[i], v = mv <= 0 ? 0 : mv >= 5000 ? 127 : (mv * 127 + 2500) / 5000;
            cx.in_seq[i] = cw.in_seq[i];
            if ((uint32_t)v + 1u != cx.in_v[i]) { cx.in_v[i] = (uint8_t)(v + 1); cw_input(i, (uint32_t)v); }
        }
}
