# Soft Wax: host builds (the sound prototype). The FM-1 build is ./build.sh (Tessera's platform, the tessera/ submodule).
# The DSP's maths is Tessera's fastmath.h, so the submodule is needed here too (git submodule update --init).
# -ffp-contract=off: the FM-1 has no fused multiply-add, so the PC computes the same samples.
CFLAGS ?= -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -std=c11 -ffp-contract=off
CFLAGS += -Itessera/firmware/src/x0x
SRC = dsp/chord.c dsp/delay.c dsp/space.c dsp/drums.c dsp/bass.c dsp/pad.c dsp/engine.c

build/render: host/render.c $(SRC) dsp/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ host/render.c $(SRC) -lm

build/record_preview: tools/record_preview.c app/record.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ tools/record_preview.c -lm

demos: build/render
	@mkdir -p out
	./build/render out

boot-picture: tools/boot_image.c
	@mkdir -p build
	$(CC) -O2 -ffp-contract=off -Itessera/firmware/src -o build/boot_image tools/boot_image.c -lm
	./build/boot_image 2000 0 header > app/boot_picture.h

# the whole firmware on the PC, on a simulated flash chip (needs clang, Pillow)
test: tests/app_host.py tests/presets_test.c app/*.c
	python3 tests/app_host.py tests/presets_test.c build/presets_test
	./build/presets_test
	python3 tests/app_host.py tests/sound_test.c build/sound_test
	./build/sound_test
	python3 tests/app_host.py tests/hold_test.c build/hold_test
	./build/hold_test
	python3 tests/app_host.py tests/answer_test.c build/answer_test
	./build/answer_test
	python3 tests/app_host.py tests/loopq_test.c build/loopq_test
	./build/loopq_test
	WAX_B=1 python3 tests/app_host.py tests/bside_test.c build/bside_test
	./build/bside_test
	WAX_B=1 python3 tests/app_host.py tests/bside_ui_test.c build/bside_ui_test
	./build/bside_ui_test
	WAX_B=1 WB_STRIPS=1 python3 tests/app_host.py tests/bside_ui_test.c build/strips_ui_test
	./build/strips_ui_test
	WAX_B=1 python3 tests/app_host.py tests/bside_presets_test.c build/bside_presets_test
	./build/bside_presets_test
	python3 tests/app_host.py tests/echo_len_test.c build/echo_len_a
	./build/echo_len_a
	WAX_B=1 python3 tests/app_host.py tests/echo_len_test.c build/echo_len_b
	./build/echo_len_b
	python3 tests/app_host.py tests/look_test.c build/look_a
	WAX_B=1 python3 tests/app_host.py tests/look_test.c build/look_b
	sh tests/look_test.sh
	python3 tests/app_host.py tests/grown_test.c build/grown_test
	./build/grown_test
	python3 tests/app_host.py tests/surface_test.c build/surface_test
	./build/surface_test
	python3 tests/app_host.py tests/pages_test.c build/pages_test
	./build/pages_test
	python3 tests/app_host.py tests/drums_test.c build/drums_test
	./build/drums_test
	python3 tests/app_host.py tests/bass_test.c build/bass_test
	./build/bass_test
	python3 tests/app_host.py tests/bsteps_test.c build/bsteps_test
	./build/bsteps_test
	python3 tests/app_host.py tests/pad_test.c build/pad_test
	./build/pad_test
	python3 tests/app_host.py tests/tabs_test.c build/tabs_test
	./build/tabs_test
	python3 tests/app_host.py tests/menus_test.c build/menus_test
	./build/menus_test
	python3 tests/app_host.py tests/mute_test.c build/mute_test
	./build/mute_test
	python3 tests/app_host.py tests/sim_test.c build/sim_test
	./build/sim_test
	python3 tests/app_host.py tests/brake_test.c build/brake_test
	./build/brake_test
	python3 tests/app_host.py tests/vinyl_test.c build/vinyl_test
	./build/vinyl_test
	python3 tests/app_host.py tests/throw_test.c build/throw_test
	./build/throw_test
	python3 tests/app_host.py tests/spring_test.c build/spring_test
	./build/spring_test
	python3 tests/app_host.py tests/midiout_test.c build/midiout_test
	./build/midiout_test
	python3 tests/app_host.py tests/undo_test.c build/undo_test
	./build/undo_test
	python3 tests/app_host.py tests/dice_test.c build/dice_test
	./build/dice_test
	python3 tests/app_host.py tests/bass4_test.c build/bass4_test
	./build/bass4_test
	python3 tests/app_host.py tests/pad4_test.c build/pad4_test
	./build/pad4_test
	python3 tests/app_host.py tests/pad5_test.c build/pad5_test
	./build/pad5_test
	python3 tests/app_host.py tests/bassroll_test.c build/bassroll_test
	./build/bassroll_test
	python3 tests/app_host.py tests/grooves_test.c build/grooves_test
	./build/grooves_test
	python3 tests/app_host.py tests/loopover_test.c build/loopover_test
	./build/loopover_test
	python3 tests/app_host.py tests/mark_test.c build/mark_test
	./build/mark_test
	python3 tests/app_host.py tests/record_test.c build/record_test
	./build/record_test
	python3 tests/app_host.py tests/usbin_test.c build/usbin_test
	./build/usbin_test
	python3 tests/app_host.py tests/keys_test.c build/keys_test
	./build/keys_test
	python3 tests/app_host.py tests/help_test.c build/help_test
	./build/help_test
	python3 tests/app_host.py tests/keyhelp_test.c build/keyhelp_test
	./build/keyhelp_test
	python3 tests/app_host.py tests/backup_test.c build/backup_test
	./build/backup_test
	python3 tests/app_host.py tests/sim_file_test.c build/sim_file_test
	./build/sim_file_test
	python3 tests/app_host.py tests/usbname_test.c build/usbname_test
	./build/usbname_test
	python3 tests/app_host.py tests/load_test.c build/load_test
	./build/load_test
	python3 tests/app_host.py tests/cores_test.c build/cores_test
	./build/cores_test
	python3 tests/app_host.py tests/sounds_test.c build/sounds_test
	./build/sounds_test
	python3 tests/app_host.py tests/lfo_test.c build/lfo_test
	./build/lfo_test
	python3 tests/app_host.py tests/comb_test.c build/comb_test
	./build/comb_test
	python3 tests/app_host.py tests/xfade_test.c build/xfade_test
	./build/xfade_test
	python3 tests/app_host.py tests/usbhost_test.c build/usbhost_test
	./build/usbhost_test
	python3 tests/app_host.py tests/lights_test.c build/lights_test
	./build/lights_test
	python3 tests/app_host.py tests/dark_test.c build/dark_test
	./build/dark_test
	python3 tests/app_host.py tests/mixer_test.c build/mixer_test
	./build/mixer_test
	python3 tests/app_host.py tests/ccview_test.c build/ccview_test
	./build/ccview_test
	python3 tests/app_host.py tests/faders_test.c build/faders_test
	./build/faders_test
	python3 tests/app_host.py tests/crow_test.c build/crow_test
	./build/crow_test
	python3 tools/gen_manual.py --check
	python3 tools/gen_cheatsheet.py --check
	python3 tools/gen_mark.py --check
	python3 tools/gen_dust.py --check
	python3 tests/site_test.py

# the guide's screens, from Soft Wax as it plays (needs clang, Pillow). First Pressing's (docs/img/fp-*.png) are 1.3's
screens: tests/app_host.py tests/screens.c app/*.c
	WAX_B=1 python3 tests/app_host.py tests/screens.c build/screens
	@mkdir -p build/shots
	./build/screens build/shots
	python3 -c "import glob, os; from PIL import Image; [Image.open(f).quantize(16, dither=Image.Dither.NONE).save('docs/img/' + os.path.basename(f)[:-3] + 'png', optimize=True) for f in glob.glob('build/shots/*.ppm')]"

clean:
	rm -rf build out
.PHONY: boot-picture demos test screens clean pdf

pdf:                                                    # the manual's and the cheat sheet's PDFs (Playwright, Chromium): CI makes them for the site; not committed
	python3 tools/gen_manual.py
	python3 tools/gen_cheatsheet.py
	python3 tools/gen_pdf.py
