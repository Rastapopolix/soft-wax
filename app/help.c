/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: help. OCT+ held and a knob turned: what that knob does, on the label grown over the whole record,
 * its value left alone (as Tessera's help card was, ARP held). Wrapped to the disc, large type: about 100 letters fit
 * (tests/help_test.c checks every one). In K_ order; "" where VOICE's or no knob is. */
static const char *const HELP[K_COUNT] = {
    /* DUB */ "How much of each echo goes round again. More: the echoes last longer.", "Darkens each repeat. The filter inside the echoes, not the chord's.", "Makes the echoes ring at ECHO CUTOFF. Sweep the two together.", "Dirt in the echoes. Each repeat gets rougher.",
    /* MIXER */ "The chord stabs' level, their echoes and reverb with them. 16: as at power-on.", "The drums' level, their sends with them. 16: as at power-on.", "The bass, off to loud.", "The pad: the chord held under the stabs, off to loud.",
    /* TIME */ "Which echo line, A to D, the other three knobs set.", "This line's echo time. On a held line: how fast its loop plays. A's moves every line on LINE A with it.", "The line's time follows the tempo, runs free in ms, or follows line A.", "Play this line backwards, hold it as a loop, BURN the loop so it wears, or ping-pong it (+P): back and forth.",
    /* LINES */ "Line A heard or muted. Muted, it runs on in silence.", "Line B heard or muted. Muted, it runs on in silence.", "Line C heard or muted. Muted, it runs on in silence.", "Line D heard or muted. Muted, it runs on in silence.",
    /* ECHO */ "How much of the chord goes into the echoes.", "How the four lines feed each other. It also sets their times.", "The echo filter: low pass, band pass, high pass or COMB, a metallic ring at ECHO CUTOFF's pitch.", "How time changes sound. RESAMP and TAPE bend the pitch, DIGITAL fades.",
    /* CHORD */ "The sound that plays the chord.", "The chord a white key plays. SCALE builds it on the SCALE page.", "How far apart the chord's notes are.", "Moves the lowest notes up an octave, one per step.",
    /* SCALE */ "The scale that SCALE chords, NOTES keys and ANSWER use.", "The note the scale starts on.", "How many notes are in a SCALE chord.", "Build the chord in thirds, fourths or fifths along the scale.",
    /* KEYS */ "Moves every note up or down, in semitones.", "CHORDS: a key plays a chord. NOTES: the keys you hold are the chord.", "How slowly a sounding chord slides to new notes.", "ON: a new chord cuts the last one off. OFF: they ring together.",
    /* ANSWER */ "A delay for the notes: each stab comes back this far apart, in time. OFF: none.", "How many times each stab comes back.", "Each repeat: the same, up a fifth or a fourth and back, an octave, or drifting.", "How much softer each repeat. At 0 they don't fade.",
    /* PAD */ "The pad down or up, in octaves.", "The pad moved a third, fourth or fifth down or up along SCALE, so it stays in key. SEMI: the whole pad slides a semitone down or up over PAD GLIDE. 0: as played.", "The pad from dark to open.", "How many notes: 1 the root, 2 root and fifth, up to 4. Fewer: lighter, and kept with drums and bass.",
    /* PAD 2 */ "TONE swept open and back, once each MOVE RATE. 0: still.", "How long one sweep takes: 1 to 8 bars, from the bar line while it plays.", "How slowly the pad fades in and out.", "The pad dips each time the kick hits, and swells back.",
    /* PAD 3 */ "The pad moves away from the chord you play and back, on bar lines, along SCALE: new voicings, then added notes, then related chords, never a semitone from the stabs. 0: off. Shows the pad's chord (HOME: the chord you play).", "How many bars each move away and back takes: 4, 8 or 16. Each phrase starts on the chord you play.", "How long PITCH's SEMI slide takes (OCTAVE's too, longer): FAST, then 0.1 s to 6 s.", "How wide the pad is: MONO, then its notes spread across the sides, more detuned. 8: as at power-on.",
    /* PAD 4 */ "SAW: two soft saws a note. STRINGS: brighter, each with its own vibrato. GLASS: clear tones with bells over them.", "HOLD: the chord held. PULSE: it opens and shuts in time. ARP: one note at a time, up, down or random. EVOLVE goes on underneath.", "How often PULSE and ARP open.", "How long each stays open, short to nearly joined.",
    /* PAD 5 */ "The rate PULSE and ARP change to for a part of the bar. RATE, on PAD 4, is the rest's.", "Where RATE 2 takes over: on the bar's last beat (BEAT 4), its last two or its first two. OFF: nowhere.", "In every bar, or only the last of each 2 or 4.", "How often it happens where it could. 100%: always.",
    /* BASS */ "GEN: the line made for you. STEPS: your own, on BSTEP.", "How many bars before the bass line repeats.", "ROOT: each chord's. PEDAL: one note. BAR: the bar's first chord, kept.", "The note PEDAL stays on. KEY uses the scale's.",
    /* BASS 2 */ "How far the bass wanders from its home note. At 0 it stays there. Hold SAVE and turn for a new line.", "How many notes the bass plays.", "Where bass notes may fall. Coarser is steadier.", "How long each bass note lasts.",
    /* BASS 3 */ "How much louder the first note of the bar is.", "How slowly one bass note slides to the next.", "The whole bass line down or up an octave.", "The bass from dark to bright.",
    /* BASS 4 */ "SUB: the round sine. PLUCK: a knock, then a round low end. ACID: a filter that opens on each note.", "How far each note opens PLUCK's or ACID's filter. ACID rings more with it.", "How long that filter takes to shut.", "How GEN makes the line. WANDER: leaps from home and back. EUCLID: evenly spaced notes. DRIFT: a step at a time along the scale.",
    /* BSTEP */ "Turns the record a 16th a click; FINE (OCT- held): a 32nd, shown as 1:3+. Stopped, the note plays where it rests. A key puts a bass note here; the same key again takes it off.", "The note, from the chord's root. A new one starts at the last you placed. Fully left: none.", "How long the note lasts, in 16ths.", "ACCENT: louder. SLIDE: glides in from the note before.",
    /* VOICE */ "", "", "", "",
    /* FILTER */ "How bright the chord is. The echoes have their own, ECHO CUTOFF.", "Makes the chord ring at CUTOFF.", "How far each stab opens the filter.", "Low pass (two slopes), band pass, high pass or COMB: a metallic ring at CUTOFF's pitch, RESO how long.",
    /* DIRT */ "Dirt on the chord itself, before its filter.", "An old sampler's rough, low quality sound.", "", "",
    /* F.ENV */ "How slowly the filter opens.", "How slowly the filter falls back.", "Where the filter stays while the chord is held.", "How slowly the filter closes after the chord.",
    /* SHAPE */ "How slowly the chord fades in.", "How slowly it falls to SUSTAIN.", "How loud it stays while held.", "How long it rings after you let go.",
    /* LFO */ "How fast the LFO moves. Far right, it locks to the bar.", "How much the LFO moves its DEST.", "What the LFO moves. E: something in the echoes; P: the pad, B: the bass, H and S: the hats' and snare's sends.", "Smooth, straight or random steps.",
    /* LFO 2 */ "How fast the second LFO moves. Far right, it locks to the bar.", "How much the second LFO moves its DEST.", "What the second LFO moves, from the same list as LFO's.", "Smooth, straight or random steps.",
    /* LFO 3 */ "How fast the third LFO moves. Far right, it locks to the bar.", "How much the third LFO moves its DEST. 0: off.", "What the third LFO moves, from the same list: P TONE (power-on), the pad breathing open.", "Smooth, straight or random steps.",
    /* SPACE */ "How much reverb.", "How long the reverb lasts.", "Widens the sound with a slow shimmer.", "The whole mix through tape: more pushes it warmer and thicker.",
    /* TAPE */ "Slow pitch drift in the echoes.", "Fast pitch shake in the echoes.", "Each repeat loses a little top and a little level.", "Short dips, as on worn tape.",
    /* COLOUR */ "Each repeat gets coarser, like an old sampler.", "Folds the echoes over: hollow and metallic.", "Smears the echoes into a wash.", "How big the spring splash is when THROW TO (SENDS) is SPRING: THROW, and the next snare hit goes into the spring.",
    /* GROOVE */ "The speed, in beats a minute. A MIDI clock overrides it.", "When PLAY stabs the chord. LOOP plays what you recorded.", "Delays every other 16th for a looser feel.", "How long each stab lasts.",
    /* LOOP */ "How many bars the loop has.", "The loop's grid: where a key you record lands, and the loop played on it. 1/16 puts it back as played.", "Moves the loop up or down, in semitones.", "Turn right twice to empty the loop.",
    /* STEPS */ "Turns the record to a place in the loop. Stopped, the place's stab plays where it rests.", "The note at this place. A new one starts at the last you placed. Far left: none. Stopped: heard when you stop turning.", "How long this place's stab lasts.", "How hard this place's stab plays.",
    /* DRUMS */ "The family of drum patterns, or OFF.", "Moves across the map of patterns.", "Moves up and down the map of patterns.", "How many drum hits play.",
    /* KIT */ "The kick's sound, soft to hard.", "The snare's sound, wood block to snare.", "The hats, from short and high to long and deep.", "The percussion's sound.",
    /* KIT 2 */ "The kick's pitch: KEY's root, and semitones from there. OFF: as each KICK was made.", "The snare's pitch, in semitones. 0 is as made.", "How long the hats ring: left short, right open. Their tone stays as HATS has it.", "The percussion's pitch, in semitones. 0 is as made.",
    /* MIX */ "How loud the kick is.", "How loud the snare is.", "How loud the hats are.", "How loud the percussion is.",
    /* SENDS */ "What THROW catches: the next stab, the next stab and snare, or the snare.", "How much of the snare goes into the echoes. The kick stays dry.", "How much of the hats go into the echoes.", "How much of the percussion goes into the echoes.",
    /* VARY */ "The hats spread evenly: how many hits a bar. MAP: the map's.", "The percussion spread evenly: how many hits a bar. MAP: the map's.", "Turns the even hits along the bar.", "Every fourth bar, a change at its end: more, the bigger.",
    /* USB IN */ "How much of the computer's sound goes into the echoes.", "How much of the computer's sound goes into the reverb.", "How much of the computer's sound you hear as it is.", "Keeps the computer's low end out of the echoes and reverb.",
    /* FADERS */ "Which of the 32 links the next two knobs set.", "The MIDI CC this link listens to.", "The setting this link moves, or a key it works: SPEED (all held lines), THROW, HOLD, REVERSE.", "Shows the last MIDI CC that came in.",
    /* MIDI OUT */ "Sends MIDI clock, start and stop, so other gear follows the tempo.", "Where the stabs go as notes: OFF, every device, or one. Soft Wax plays them too.", "The MIDI channel the stabs' notes go out on.", "",
    /* SURFACE */ "Vinyl crackle: dust and pops, while the record turns.", "Tape hiss under everything, softly.", "A slow pitch sway, once a turn of the record.", "A fast pitch shake, as a worn deck.",
    /* PARTS */ "The bass: Soft Wax's sound, MIDI to a device instead, or both (+).", "The MIDI channel the bass notes go out on.", "The pad: Soft Wax's sound, MIDI to a device instead, or both (+).", "The MIDI channel the pad's notes go out on.",
    /* LANES */ "The drums: Soft Wax's sound, MIDI to a device instead, or both (+).", "GM n: one channel, General MIDI's notes. n-n+3: kick, snare, hats, perc on four channels in a row. OWN: LANE2's channels. Notes: LANE3.", "How a preset comes in while PLAY runs. CUT: at once. BAR: on the bar line. GLIDE: the dials slide over a bar. MIX: the old drums play on under the new.", "",
    /* LANE 2 */ "The kick's channel, with DRUM LANES on OWN.", "The snare's channel, with DRUM LANES on OWN.", "The hats' channel, with DRUM LANES on OWN.", "The percussion's channel, with DRUM LANES on OWN. Two lanes can share one.",
    /* LANE 3 */ "The kick's note, for n-n+3 and OWN. AUTO: by the drum machine plugged into USB, 36 or 60; 60 for any other.", "The snare's note, for n-n+3 and OWN.", "The hats' note, for n-n+3 and OWN.", "The percussion's note, for n-n+3 and OWN.",
    /* LEVEL */ "BASS LEVEL sent as this CC on BASS CH. AUTO: 95 for a groovebox it knows on USB, else 7.", "PAD LEVEL sent as this CC on PAD CH.", "The drums' level (MIXER) sent as this CC on each lane's channel.", "STAB LEVEL (MIXER) sent as this CC on CHORD CH.",
    /* CROW */ "What crow's output 1 sends: a CLOCK, BEAT or BAR pulse, a drum's hit, the stab's gate or root, the bass's note or gate.",
    "What crow's output 2 sends.", "What crow's output 3 sends.", "What crow's output 4 sends.",
    /* CROW 2 */ "What crow's input 1 moves: OFF, or a setting or key action, as a FADERS link. 0 to 5 V is the whole range.",
    "What crow's input 2 moves.", "What Just Friends plays over crow's ii: the stab's chord, the bass or the pad.",
    "What W/ synth plays over crow's ii: the stab's chord, the bass or the pad.",
    /* CROW 3 */ "Moves what Just Friends plays up or down, in octaves, from the next note.", "Moves what W/ plays up or down, in octaves, from the next note.", "", "",
    /* PRESETS */ "Which preset LOAD and SAVE use: your seven (1-7), or a built-in sound (A-J). The one loaded: LOADED, or EDITED since.", "Right: load it (UNDO takes it back; PRESET LOAD on GLO: LANE: when). An empty one: INIT. Left: COMPARE, the sound as saved, then yours.", "Turn right twice to save over this preset.", "What comes up at power-on: the last preset, the built-in sound, or RESUME: the sound as you left it, unsaved changes too."};
static const char *const HELP_V[ENG_TYPES][4] = {
    {"The wave: saw, square or triangle.", "How far apart the two oscillators are tuned.", "A note an octave below.",
     "How thin the SQUARE wave is."},
    {"The pitch of the modulator: how bell-like it is.", "How bright the chord is.", "How fast the bright attack falls away.",
     "Feedback: adds an edge, then noise."},
    {"The organ's main bar.", "The bar an octave up.", "The bar an octave and a fifth up.", "The click and ping at the start."},
    {"The shape the sine is bent into.", "How bright each stab starts.", "How fast the brightness falls back.",
     "Thickens it with a second, detuned line."},
    {"What is struck: string, wire, bar or bell.", "How hard and bright the blow is.", "How long it rings.",
     "Where it is struck: the end or the middle."},
    {"The table: vocal, glass, reed, hollow, metal, worn, chord or SID.", "Where in the table each stab starts.",
     "How far each stab moves through the table, with the filter envelope.", "Thickens it with a second, detuned line."}};
static const char *const HELP_P[4] = {"Which macro key to set up.", "Which of that key's four knobs to set.",
    "The setting that knob moves.", "How far it moves it, and which way."};
static const char *const HELP_P_NAME[4] = {"KEY", "KNOB", "SETS", "DEPTH"};
static const char HELP_ALGO[] = "THE KEYS' MODE. PERF KEYS: THE BLACK KEYS AS PRINTED. MUTE KEYS: MUTES, STAB PAD BASS KICK SNARE HATS PERC LINE A-D. HOLD ONE, KNOB 1: ITS LEVEL";
static const char HELP_SAVE[] = "REC: TAP TEMPO\nPURGE: INIT\nGLO: THE LOOK\nEDIT: SCREEN OFF\nSEL: PAGE TIME\nLFO: LIGHTS\nOCT-: UNDO\n"
                                "OCT+: OXHERDER\nMIDI CC: LEARN\nTHROW: DICE TIMES\nREVERSE: DICE\nHOLD: INSTANT\nSEQ: USB HOST\nPLAY: BRAKE";   /* (two cards: SELECT turns to the second) */

/* a text over the disc's lines, a card of HELP_LINES at a time: card hp_card shown (past the last: the last). Returns
 * how many cards it takes, 0 if a word is wider than its line. Turning on (the same knob, or SELECT on SAVE's card)
 * moves through the cards; the foot says where: 1/2 > */
static uint32_t hp_card, hp_cards;
static uint32_t help_wrap(const char *s)
{
#if WAX_B
    static const uint8_t W[HELP_LINES] = {17, 17, 17, 17, 17, 17, 17};   /* (its card is square, not the disc) */
#else
    static const uint8_t W[HELP_LINES] = {15, 16, 17, 17, 16, 15, 13};
#endif
    uint32_t l = 0, n = 0, w, j, c, want;
    for (c = 0; ; c++) {                                /* (twice at most: count the cards, then lay out the one shown) */
        const char *t = s;
        l = 0; n = 0;
        want = c ? (hp_card < hp_cards ? hp_card : hp_cards - 1u) : 0xFFFFFFFFu;
        for (j = 0; j < HELP_LINES; j++) REC.h_line[j][0] = 0;
        while (*t) {
            uint32_t row;
            for (w = 0; t[w] && t[w] != ' ' && t[w] != '\n'; w++) {}
            while (n && n + 1u + w > W[l % HELP_LINES]) { l++; n = 0; }
            row = l % HELP_LINES;
            if (w > W[row]) return 0;
            if (l / HELP_LINES == want) {
                if (n) REC.h_line[row][n] = ' ';
                for (j = 0; j < w; j++) REC.h_line[row][n + (n ? 1u : 0u) + j] = t[j];
                REC.h_line[row][n + (n ? 1u : 0u) + w] = 0;
            }
            n += (n ? 1u : 0u) + w;
            t += w;
            if (*t == '\n') { l++; n = 0; }
            if (*t) t++;
        }
        if (c) break;
        hp_cards = (n ? l : l ? l - 1u : 0u) / HELP_LINES + 1u;
    }
    if (hp_cards > 1u) {                                /* the foot: which card, and that there is more */
        uint32_t at = (hp_card < hp_cards ? hp_card : hp_cards - 1u) + 1u;
        REC.h_foot[0] = (char)(at > 9u ? '9' : '0' + at); REC.h_foot[1] = '/'; REC.h_foot[2] = (char)(hp_cards > 9u ? '9' : '0' + hp_cards);
        REC.h_foot[3] = at < hp_cards ? ' ' : 0; REC.h_foot[4] = '>'; REC.h_foot[5] = 0;
    }
    return hp_cards;
}
/* OCT+ held and a black key pressed: what that key does, under the label printed on the FM-1 (Theo: find a key
 * without the manual). In the keys' order: THROW HOLD REVERSE SPEED PURGE, the four macros, DRUMS, BASS */
static const char *const KEY_TITLE[11] = {"OP1: THROW", "OP2: HOLD", "OP3: REVERSE", "OP4: SPEED", "OP5: PURGE",
    "OP6: SPIRAL", "PIT: FILTER", "GLO: SPACE", "MONO: DARK", "POLY: DRUMS", "LAST: BRAKE"};
static const char *const KEY_HELP[11] = {
    "The next stab goes into the echoes at full send. With SAVE held: DICE, new line times.",
    "Tap: all four lines loop what they have. Tap again: let go. Held, KNOB 1-4: a turn holds a line or lets it go.",
    "All four lines play backwards. Again: forwards. With SAVE held: DICE, a new synth sound.",
    "Held, SELECT: every held line's SPEED (none held: catches all four). KNOB 1-4: one line's. A tap: all back to 0.",
    "The echoes die away in a second or two; held lines let go. With SAVE held: INIT, the power-on sound.",
    "", "", "", "",                                     /* (the macros: written from their settings, help_key) */
    "Mutes the drums, or brings them back.",
    "The BRAKE: the record slows to a stop over a beat, PLAY off (as SAVE + PLAY). The bass mute: MUTE KEYS, on ALGORITHM."};
static int help_key(uint32_t j)                         /* black key j (0 .. 10) on the disc */
{
    if (km == KM_MIXER) {                               /* MUTE KEYS: the key's sound */
        static char t[96];
        str_cpy(REC.h_title, "MUTE: ", 7); str_cpy(REC.h_title + 6, MX_NAME[j % 11u], 8);
        str_cpy(t, j >= 7u ? "MUTES THE LINE, ITS LOOP RUNNING ON. AGAIN: BACK." : MX_BIT[j % 7u] & MU_NOW ? "MUTES IT AT ONCE. AGAIN: BACK. HELD, KNOB 1: ITS LEVEL." : "MUTES IT ON THE NEXT BAR. AGAIN: BACK. HELD, KNOB 1: ITS LEVEL.", sizeof t);
        help_wrap(t);
        return 1;
    }
    static char t[160];                                 /* a macro's: its four settings, as PERFORM has them now */
    j %= 11u;
    str_cpy(REC.h_title, KEY_TITLE[j], sizeof REC.h_title);
    if (j >= MV_COUNT && j < MV_COUNT + MACROS) {
        uint32_t n = 0, q;
        const char *w = "Held, KNOB 1-4 move ";
        while (*w) t[n++] = *w++;
        for (q = 0; q < 4u; q++) {
            w = sw_knob_name(mc_dest[j - MV_COUNT][q]);
            while (*w && n < sizeof t - 60u) t[n++] = *w++;
            t[n++] = q < 3u ? ',' : '.'; t[n++] = ' ';
        }
        w = "Let go: back. HOLD as well: kept. PERFORM sets them.";
        while (*w) t[n++] = *w++;
        t[n] = 0;
        return help_wrap(t) != 0;
    }
    return help_wrap(KEY_HELP[j]) != 0;
}
static int help_knob(uint32_t k)                        /* knob k (page x 4 + 0 .. 3) on the disc */
{
    const char *t = k / 4u == PG_PERFORM ? HELP_P[k & 3u] : k >= K_V1 && k <= K_V4 ? HELP_V[knob[K_ENGINE]][k - K_V1] : HELP[k];
    str_cpy(REC.h_title, k / 4u == PG_PERFORM ? HELP_P_NAME[k & 3u] : sw_knob_name(k), sizeof REC.h_title);
    return help_wrap(t) && t[0];
}
