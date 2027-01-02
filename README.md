# Soft Wax

<img src="docs/img/logo.svg" width="240" alt="Soft Wax: a worn record drawn in one brush stroke">

Dub chords and a four-line delay for the M-VAVE FM-1.

Part of **[the Tessera family](https://rastapopolix.github.io/)**, free instruments for the M-VAVE FM-1. Not sure which one? [Pick by what you want to do](https://rastapopolix.github.io/#pick).

The name is a nod to Hard Wax, the Berlin record shop at the heart of dub techno. The *soft* is for software. Soft Wax
has no connection to the shop, just respect.

Soft Wax is a single-purpose firmware: one chord voice, made for the offbeat stab, and a delay that is the instrument.
The delay has four lines, after the idea of Xaoc Devices' Samarkanda: four independent delays that can be routed into
one another. Around them sit a reverb, a chorus and a tape stage.

**Project page:** [rastapopolix.github.io/soft-wax](https://rastapopolix.github.io/soft-wax/), with the
[install page](https://rastapopolix.github.io/soft-wax/install/) for the release, and the
[simulator](https://rastapopolix.github.io/soft-wax/sim/): the whole firmware in the browser, to try it without an FM-1.
**Video:** [the Soft Wax 1.0 tour](https://www.youtube.com/watch?v=oNbP4YoLAOc), and [an ambient dub techno jam](https://www.youtube.com/watch?v=GrFn0kVJt7A): the chord stabs are the FM-1, and Soft Wax plays the rest on Elektron boxes over MIDI.

**Status:** Soft Wax 2.1 ([release notes](docs/releases/2.1.md); [2.0](docs/releases/2.0.md), [1.3](docs/releases/1.3.md), [1.2.1](docs/releases/1.2.1.md), [1.2](docs/releases/1.2.md), [1.1](docs/releases/1.1.md), [1.0](docs/releases/1.0.md) was the first release). It is built on [Tessera](https://github.com/Rastapopolix/tessera)'s
platform, as a separate firmware with its own identity. How to play it: the [manual](https://rastapopolix.github.io/soft-wax/manual/) (made from the [user guide](docs/GUIDE.md) by `tools/gen_manual.py`).

**The release:** [Soft Wax 2.1](https://github.com/Rastapopolix/soft-wax/releases/latest), installed from the
[install page](https://rastapopolix.github.io/soft-wax/install/) (or its `.fwsc` with Tessera's web installer, as a local file).
**The newest build** (from `main`, replaced at every merge): [softwax.fwsc](https://github.com/Rastapopolix/soft-wax/releases/download/dev/softwax.fwsc).
Builds are numbered: the FM-1 shows its own at power-on and on the PRESETS page (a release: `2.1 BUILD n`).

## The sound

| | |
| --- | --- |
| **Chord** | m7, m9, m11, sus2, sus4, quartal, maj7, add9; close, drop-2 or open voicing; inversions |
| **Engine** | VA: two detuned oscillators, saw, square (pulse width, PWM from the LFO) or triangle, with a sub octave and noise. FM: two operator pairs, the modulator's ratio, index, its own decaying envelope (the tine attack) and feedback. ORGAN: three drawbars (8', 4', 2 2/3'), percussion and key click. PHASE: phase distortion, six waves from saw to resonant, a bend that decays. RESON: struck strings, bars and bells (eight partials a note), which ring by themselves. WAVE: a wavetable, eight generated tables (vocal, glass, reed, hollow, metal, worn, chord, SID), each stab moving through its table |
| **Dirt** | EDIT: DIRT. DRIVE: asymmetric saturation before the filter, for weight. GRIT: an old sampler's lower rate and fewer bits |
| **Amp, filter** | ADSR; a 12 or 24 dB low-pass, band-pass, high-pass or comb (a metallic ring at the cutoff's pitch) with resonance, keytracking and its own ADSR |
| **LFO** | three, LFO, LFO 2 and LFO 3 (on ENV, after the envelopes), each sine, triangle or sample-and-hold, free or synced, each to one list: the stabs' cutoff, pitch, pan, level, pulse width, FM index, resonance, envelope times and amount, the echoes (send, feedback, cutoff, resonance) and the reverb's level, then the pad's tone, level and pan, the bass's tone and the hats' and snare's sends; on one destination they add |
| **Delay** | four lines, A to D, each with time, feedback, level and pan, its own HOLD and REVERSE. The HOLD key catches all four; held down with KNOB 1-4 turned, one line at a time. A held line on TAPE or RESAMPLE has a SPEED in octaves, fifths and fourths (-24 to +24 semitones), so held lines can play one loop at different pitches; turned back to 0 it is at the loop's own pitch at once, still in step with the beat. Held lines on SYNC LINE A follow A's SPEED, as their times follow A's: turning A's moves them all together. HOLD+P and BURN+P ping-pong a held loop, back and forth, turning short of its join. Held loops are heard through the feedback path (filter, drive, AGE). BURN: a held loop written back through that path each pass at FEEDBACK, so it wears like a tape loop, TAPE's wobble building up in it. COLOUR: CRUSH, FOLD and HALO in the feedback path |
| **Times** | each line SYNCED (1/32 to 1 bar, triplets and dotted; halved till it fits the line's memory) or FREE (20 ms up to just under a second on the FM-1); B, C and D can instead follow LINE A by a ratio (1:8 to 8:1, Samarkanda's fifteen). TAP (hold SAVE and press REC) sets the tempo when no MIDI clock is followed. LINES: each of A-D heard or muted (its loop runs on, as on a dub mixer) |
| **Routing** | MULTI: four parallel taps. DUAL: two ping-pong pairs. CASCADE: A into B into C into D. CROSS: every line feeds all four, a feedback network. PING (ping-pong): one stereo pair, A left and B right, each echo crossing over. ADRIFT: a ring, A into B into C into D and back into A, each echo wandering round the lines |
| **Character** | how a time change sounds. RESAMPLE: the read head glides and the echoes bend in pitch. TAPE: as RESAMPLE, with wow, flutter and more saturation. DIGITAL: the new time crossfades in |
| **Feedback path** | a low cut, a resonant filter (ECHO TYPE: LP, BP, HP, or COMB on the echoes as they come out: the metallic flange; ECHO CUTOFF) and ECHO DRIVE in the loop, so each repeat gets thinner and darker. ECHO RESO makes the echoes ring at the cutoff: sweep it while they repeat. More ECHO RESO rings more: the loop is turned down a little as RESO rises, never so much that the echoes fall away, and the safety net holds a singing loop near the groove's level. A soft limit lets feedback past 100 % swell without running away |
| **Drums** | LFO: DRUMS (DRUM BANK OFF/TECHNO/DUB/REGGAE, DRUM X, DRUM Y, DRUM DENSITY: Tessera's ATLAS maps, blended), VARY (EUCLID HATS and PERC, EUCLID TURN, DRUM FILL every fourth bar), KIT (KICK: THUMP, SOFT, DUB, PUNCH, DRIVEN or HARD; SNARE: BLOCK, WOOD, CLAVE, STICK, RIM or SNARE, all short; HATS: tight to deep; PERC: TICK, WOOD, LOW, TOM or SHAKER), KIT 2 (KICK TUNE: the kick on KEY's root, or up to 12 semitones either side, or OFF; SNARE TUNE and PERC TUNE, 12 semitones either way; HATS DECAY, their length alone), MIX (their levels), SENDS (SNARE, HATS and PERC into the echoes; THROW TO: the next stab, stab and snare, or the snare). Four light synth voices, dry at power-on (the kick always; never into the reverb), off at power-on. On the drum pages the bar's hits show as spokes on the record |
| **Sub-bass** | Its own button, ARP: BASS (MODE GEN/STEPS/CLEAR, PHRASE 1/2/4 BARS, FOLLOW ROOT/PEDAL/BAR, PEDAL), BASS 2, the made line (WANDER, DENSITY, GRID 1/16, 1/8, 1/4, LENGTH: GEN ONLY on STEPS), BASS 3, how it plays (ACCENT, SLIDE, OCTAVE, TONE), BASS 4, which bass (SOUND: SUB, PLUCK, ACID, with BITE and DECAY) and how the line is made (GEN: WANDER, EUCLID, DRIFT), then BSTEP: your own line, a 16th at a time, or a 32nd with FINE (shown 1:3+, half way to the next 16th, with SWING) (a white key places a note, the same key takes it off; NOTE, LENGTH, FEEL with ACCENT and SLIDE; REC on a BASS page records it; it follows the chord's root, a LOOP's from its first note after a load or PLAY; a preset keeps 32 notes); its LEVEL on MIXER. A Markov line from the chord's root, home on each bar's one, its phrase locked until WANDER, DENSITY or PHRASE is turned. Dry, off at power-on. On the BASS page the bar's notes show as arcs on the record |
| **Pad** | SEL after ANSWER: PAD (OCTAVE -2 to +2, 0 at power-on, PITCH a fifth, fourth or third along SCALE either way, or SEMI DN / SEMI UP: the whole pad slid a semitone, TONE, NOTES 1 to 4; its LEVEL on MIXER), PAD 2 (MOVE, MOVE RATE, SWELL, DUCK), PAD 3 (EVOLVE: the pad moving away from the chord played and back along SCALE, a PHRASE of 4, 8 or 16 bars at a time, voicings, then colour, then related chords over the same bass, its chord named; GLIDE: the semitone slide's time; SPREAD: mono to wide), PAD 4 (SOUND: SAW, STRINGS or GLASS; PLAY: HOLD, PULSE or an ARP up, down or random, with its RATE and GATE), PAD 5 (a second rate for part of the bar: RATE 2, WHEN: beat 4, the last half or the first half, EVERY 1, 2 or 4 bars, CHANCE). The played chord's root, fifth and lowest notes (1 to 4), held under the stabs: two voices a note, one low-pass, a slow swell; it follows each chord played (not ANSWER's repeats) and lets go two bars after the last. Dry with a little reverb, not into the echoes; off at power-on; an overload takes its notes first and gives them back after a second under 88 % |
| **Groove** | PLAY's part on the GROOVE page (SEQ): TEMPO 40-240 BPM, PATTERN (your own: HAND, the power-on one, where the keys play every stab, and LOOP; to start from: SKANK, SPARSE, ONE), SWING 50-74 %, GATE 1/16 to 1/4 (ONE: to a bar). TAP: hold SAVE and press REC; a MIDI clock overrides it |
| **Loop** | REC arms recording (its LED lit, REC inverted on the screen): PATTERN goes to LOOP, PLAY starts, and every root you play is heard and cut into the loop on the nearest QUANTISE place (1/16, 1/8, 1/4), as long as you hold it. The hits show as notches on the record's rim with the root's letter where it changes. LOOP page (SEQ again): BARS 1/2/4, QUANTISE (turned after recording it moves the loop onto its grid; 1/16 puts it back as played), TRANSPOSE, CLEAR (turn right twice; UNDO brings it back). A key played over a playing loop is heard at once and the loop plays its root for the rest of the bar (its last beat: the next bar too; held: till let go), then the recorded roots again; LOOP TRANSPOSE moves the whole loop. STEPS page (SEQ a third time): the record stops at STEP under the needle; KNOB 1 turns it a 16th a click, a key sets that place's root, and ROOT (turned left: none), LEN and VEL edit it |
| **Panel** | CHORD page: ENGINE, CHORD, SPREAD, INVERSION. HOME: DUB (FEEDBACK, ECHO CUTOFF, ECHO RESO, ECHO DRIVE: the riding page), MIXER (STAB, DRUM, BASS and PAD LEVEL: the one place for levels). FX: ECHO (ECHO SEND, ROUTE, ECHO TYPE, CHARACTER), TIME, LINES, TAPE (WOBBLE, FLUTTER, AGE, DROPOUT), COLOUR (CRUSH, FOLD, HALO), SPACE (REVERB, REVERB DECAY, CHORUS, SATURATE: the whole mix), SURFACE (CRACKLE, HISS, WARP, JITTER: the record player over everything, the device's). EDIT: VOICE, FILTER, DIRT (DRIVE, GRIT: the chord's own). SEL: CHORD, SCALE, KEYS (TRANSPOSE, KEYS MODE CHORDS/NOTES, GLIDE, CHOKE), ANSWER (a note delay: TIME, REPEATS, CHANGE, FADE), PAD (OCTAVE, PITCH, TONE, NOTES), PAD 2 (MOVE, MOVE RATE, SWELL, DUCK), PAD 3 (EVOLVE, PHRASE, NOW). ARP: DRUMS, KIT, MIX, SENDS, VARY: the drums. ENV: SHAPE, F.ENV (the filter's envelope: F ATTACK, F DECAY, F SUSTAIN, F RELEASE). LFO: LFO, LFO 2. SEQ: GROOVE, LOOP, STEPS, BASS, BASS 2, BASS 3, BSTEP: what plays in time. GLO: PERFORM, FADERS, USB IN (the computer's audio into the echoes), MIDI, PART, LANE (clock and parts out, to the computer or devices). A button pressed again: its next page. OCT- / OCT+: every note an octave down or up, the sounding chord too. KEYS MODE NOTES: the white keys are the scale's notes and the keys held together are the chord, kept for the groove until a new hand |
| **Help** | hold OCT+ and turn a knob: what that knob does, in large type over the whole record, its value left alone. Hold a page button: its pages, SELECT or any knob picks one. Hold SAVE: what it does with the other controls. A turned knob's full name shows at the foot |
| **About** | the last page under GLO: the build, the audio's load, the cores, the credits; KNOB 1 right: a QR code of the manual. Hold SAVE for the load as a number at any time; from 88 % up it is also a small bar at the screen's right edge, which blinks from 96 % (First Pressing: a number in the corner from 88 %) |
| **LFO sync** | LFO RATE and LFO 2 RATE run from 0.05 Hz to 12.8 Hz, then on into synced values: 1/16, 1/8T, 1/8, 1/4T, 1/4, 1/2, 1 BAR, 2, 4, 8 BARS, locked to the bar (it follows a MIDI clock too) |
| **Chord follows** | turning SCALE, KEY, CHORD, STACK, SPREAD, INVERSION or NOTES while a chord sounds (held or releasing) slides its voices to the new notes in about 30 ms; NOTES turned down releases the extra voices. The delay's echoes keep the old notes |
| **Fine** | hold OCT- and turn KNOB 1-4: a smooth setting (feedback, send, tones, filters, envelope, LFO, drive, space, organ bars) moves in eighths of a step. A plain turn moves whole steps as before and keeps the fine part. BASS PLACE (BSTEP): a 32nd in place of a 16th |
| **Faders** | FADERS (GLO, pressed again): 32 slots, each linking a CC (any channel) to a setting, or to a key: SPEED (every held line), THROW, HOLD, REVERSE. At power-on CCs 32-47 (a 16n's) are on sixteen settings. MIDI LEARN: hold SAVE and move a controller: its CC goes to the setting last turned. IN shows the last CC received |
| **MIDI out** | GLO: MIDI (CLOCK OUT: 24 a quarter, Start on the bar's top, Stop; none while following a clock; CHORDS OUT: OFF, ALL or a device; CHORD CH; LEVEL CC: MIXER's levels to parts that go out), PART (BASS OUT, BASS CH, PAD OUT, PAD CH) and LANE (DRUMS OUT; DRUM LANES: GM CH n, or a lane each on four channels). Each part Soft Wax's, MIDI's (Soft Wax's own silent) or both, to its own device: up to four on a hub, each kept as its DEV number. The FM-1's, not a preset's: kept at power-off, INIT leaves it. SAVE + SEQ: USB HOST (Tessera's host stack); never kept, every start a device |
| **crow** | GLO: CROW, CROW 2 and CROW 3 (USB HOST on; crow directly or on the hub). OUT 1-4: OFF, CLOCK, BEAT or BAR pulses, a pulse at each KICK, SNARE, HATS, PERC, STAB or bass note, or 1 V an octave: the stab's ROOT, the BASS. IN 1-2: a setting or a dub move, as a fader link (0-5 V). JF, W/: the STAB's chord or the BASS over crow's ii, plucked, or the PAD's chord, held, each -2 to +2 octaves. All OFF at power-on; kept on the FM-1 |
| **Record** | turns one bar a turn while PLAY (or a MIDI clock) runs; stopped, it slows to rest at the bar line, label upright, and PLAY starts the bar from there |
| **Presets** | tap SAVE: the PRESETS page (again: back). SLOT 1-7, LOAD (turn right; left: COMPARE with the saved sound), SAVE (turn right: SURE?, then right again within 1.5 s), POWER ON: LAST (the preset last loaded or saved comes up at power-on) or INIT. A preset is the whole sound: every page's settings, TEMPO, the macros and the LOOP. The FADERS links are saved along with any preset, once for all seven. A load doesn't cut the sound, and PRESET LOAD (GLO: LANE) sets how one comes in while PLAY runs: CUT, BAR (on the bar line), GLIDE (the dials sliding over a bar) or MIX (the stabs, bass and pad fading out before the bar line, the old drums playing on under the new for two bars); a save does cut it, for a moment: save between songs. Don't switch off during a save: a power cut in that moment can lose the presets |
| **Power-on** | a record drawn in one brush stroke, about two seconds. The sound and keys are live meanwhile: touch anything and the main screen comes at once |
| **Day, night and vinyl** | hold SAVE and press GLO: the next look. NIGHT (off-white on black), DAY (black on paper), then the night record pressed in a colour: OXBLOOD, BOTTLE, DUB BLUE (only the vinyl is coloured; label, needle and words stay paper), then MOSAIC, each delay line in its own colour (First Pressing: not MOSAIC). Kept at power-off; presets and INIT leave it alone |
| **Scale** | turning SCALE, KEY, NOTES or STACK sets CHORD to SCALE |
| **INIT** | hold SAVE and press PURGE: every setting goes back to power-on (INIT shows in the corner). FADERS links (and a LOOP) stay |
| **Undo** | hold SAVE and press OCT-: the last INIT or loop CLEAR taken back (INIT's: the sound as a load brings it, the loop as it is now; CLEAR's: the loop, the sound as it is). Again: redo. One step, not kept at power-off |
| **Safety net** | when a line stays loud for long (ECHO RESO high, FEEDBACK past about 90 %), its feedback eases off by itself: the tail can ring on, near the groove's level, without growing into a scream |
| **Moves** | The black keys from the left: THROW (the next stab into the delay at full send), HOLD, REVERSE, SPEED (held + SELECT: every held line's speed together, catching all four if none is held; + KNOB 1-4: one line's; from any page; a tap: all back to their own pitch), PURGE (the delay fades out and empties), then the macros SPIRAL, FILTER, SPACE, DARK, then the DRUMS mute and the BRAKE (the record slows to a stop, as SAVE + PLAY) |
| **MUTE KEYS** | ALGORITHM turns the black keys into eleven mutes: STAB, PAD, BASS, KICK, SNARE, HATS, PERC, LINE A-D. A tap mutes (the bass and drums on the bar line, the rest at once); held, KNOB 1 sets that sound's level from any page. ALGORITHM back: PERF KEYS, the keys as printed |
| **Space** | reverb (ROOM, PLATE, HALL), stereo chorus, tape wow, flutter, saturation, a limiter; SURFACE's vinyl crackle and tape hiss from recordings |

The delay runs at 22.05 kHz from one pool of 16-bit memory, as it would on the FM-1. The pool is 300 KiB: about
7 seconds shared by the four lines, each given what its longest time needs.

## Roadmap

Soft Wax stays one thing done well: the chord stab and the delay. Anything added has to serve the stab or give it
contrast.

**Now**
- Playing the newest on the FM-1: the DRUMS and BASS mute keys (#97), SENDS (drum throws into the echoes), MIDI OUT
  (clock and notes to the computer), UNDO (INIT and the loop's CLEAR taken back), HAND at power-on (no groove until
  you pick one) and the patterns pruned to five: HAND, LOOP, SKANK, SPARSE and ONE

**Done**
- A simulator in the browser: the whole firmware on the project page (#63)
- The simulator's SAVE and LOAD PRESETS: the install page's `.syx` file, so a sound shaped in the browser restores to
  the FM-1, and the other way round. The backup's own SysEx, no new protocol
- One naming pass: every setting in the delay starts with ECHO, each name means one thing
- USB audio from a computer into the delay (USB IN)
- Power-on animation: an ensō drawn in one stroke

**Done: fixes from playing it on the FM-1**
- ANSWER: no volume burst when FADE is turned mid-answer (#55)
- TAPE: WOBBLE, FLUTTER and AGE reach further at the top (#56); WOBBLE and FLUTTER sway every CHARACTER
- Echo RESO: more resonance never makes the echoes fall away (#57)
- SELECT: the pages in the buttons' order (#58)

**Next**

**Then: support for the stab**
- Drums (done): kick, snare, hats and a percussion sound on ATLAS patterns (TECHNO, DUB, REGGAE), a glorified
  metronome. Off at power-on, dry unless SENDS lets the snare, hats or percussion into the echoes
- Sub-bass (done): a Markov line on the chord's roots, its phrase locked until you ask for a new one
- NOTES keys mode (done): the white keys play the scale's notes, so you can hold your own voicings; the black keys keep
  the dub moves and macros. The LOOP records the voicings (three a loop)

**After 1.0**
- Tighten the sound engines. Every engine has to earn its place, and where two overlap they are merged or one goes,
  so the CHORD and EDIT pages stay short. The same test for every page and setting: does it deepen the stab and its
  echoes, or add a second thing to do?

**Beyond the FM-1**
- Soft Wax as an alternative firmware for Andamento, Tessera's own hardware on a Daisy Seed3, beside Tessera, with
  Cosmati as the place to develop and test it. Feasible: the sound (`dsp/`) is plain C with one sample rate
  (`SR`), so it moves to the Seed3's 48 kHz with little change, and its 480 MHz chip and 64 MB of SDRAM would end the
  CPU limits and allow longer echoes and real recordings for SURFACE. The work is in the app: about 25 FM-1 calls
  (screen, keys, knobs, flash, the second core) go behind a small platform layer, as Tessera's core already does,
  and the controls are mapped to Andamento's. The screen is the design work: the full Andamento is likely to have
  two norns-style OLEDs (128 x 64 each, 16 greys, the SSD1322 its driver is already for), not one square screen. So
  the record needs a new form for two wide strips: for example a small record turning on one, with the groove
  unrolled as a strip of echo marks on the other, or one long groove across both. The OLEDs are yellow, so the look
  there is yellow on black, as Tessera's is: NIGHT in amber, with no DAY or coloured vinyl. The greys suit the worn,
  dithered look.

**Ideas, not yet decided**
- Level, pan and feedback for each line; the LFOs on the delay; the reverb's type
- Screen reader words

## The two pressings
Two builds of the same source, with the same sound, keys, settings and presets, and the same identity, so either installs over the other:

| | Screen | Build |
| --- | --- | --- |
| **Soft Wax** | Tessera's look (`app/bside.c`, behind `WAX_B`) | `./build.sh` (`app.json`) |
| **Soft Wax, First Pressing** | the record drawn in full (`app/record.c`), as in 1.0 to 1.3 | `./build.sh first-pressing` (`first-pressing/app.json`) |

## Building the demos

```
make demos        # build/render, then out/*.wav: ten scenes at 110 BPM in C minor
```

| Scene | What it shows |
| --- | --- |
| 00_voice_engines | the voice alone, four bars each: VA saw, square with PWM, triangle; FM piano, FM stab; ORGAN |
| 01_multi_tape | MULTI, TAPE: taps at 3/16 left, 1/4 right, 1/2 and 3/8; the filter breathing slowly |
| 02_dual_pingpong | DUAL: a quick bright ping-pong and a slow dark one |
| 03_cascade | CASCADE: one stab a bar, each echo echoed again |
| 04_cross_wash | CROSS: the lines feed each other into a wash |
| 05_throws_swell_purge | a dry groove with throws; a RESAMPLE glide (bars 7-8); feedback past 100 % (bars 11-13); PURGE |
| 06_digital_vs_tape | the same time jumps in DIGITAL (bars 1-8), then TAPE (9-16) |
| 07_hold_reverse | HOLD (bars 5-8) keeps A's loop with the stabs stopped; REVERSE (9-12) plays B backwards |
| 08_reso_sweeps | the resonant filter in the loop: a low-pass sweep (bars 1-8), band-pass sweeps (9-12), a ringing loop (13-16) |
| 09_dark_basic | dark and gritty: a minor 7th, 24 dB at 420 Hz, DRIVE, GRIT, a dark resonant echo, hiss and crackle |

`build/render` prints each file's peak and RMS, NaN and clip counts, and the memory each part takes.

## Layout

| | |
| --- | --- |
| `dsp/chord.c` | the chord voice: notes, the six engines, drive, filter, envelopes, LFO, grit |
| `dsp/delay.c` | the four-line delay |
| `dsp/space.c` | reverb, chorus, tape stage, limiter |
| `dsp/drums.c`, `dsp/bass.c`, `dsp/pad.c` | the drums (and their sends into the echoes), the sub-bass, the pad |
| `dsp/engine.c` | the signal path, a block of 32 samples at a time |
| `host/render.c` | the demo scenes, rendered to WAV |
| `web/sim/` | the simulator: the firmware to WebAssembly (`web/sim/build.sh`, needs Emscripten), its page and worklet |

## License

By Theo Dainis. Coded by Claude; designed with love and an obsessive attention to detail.

GPL-3.0-only (`LICENSE`). Samarkanda is Xaoc Devices' module: Soft Wax borrows its idea of four routable delay lines,
not its design or code.

SURFACE's crackle and hiss are Theo Dainis's own recordings (three of vinyl crackle, one of tape hiss), kept in
`dsp/surface_samples.h` under the same GPL-3.0 as the rest.
