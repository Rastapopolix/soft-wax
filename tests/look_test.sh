#!/bin/sh
# the look over power-offs, one side installed over the other: MOSAIC is the B side's; the A side starts in NIGHT and leaves the rest alone
set -e
f=build/look.nor; rm -f $f
./build/look_b $f 5 0       # B: to MOSAIC (in the log)
./build/look_b $f 0 5 save  # MOSAIC; into the header
./build/look_b $f 0 5       # MOSAIC
./build/look_a $f 0 0       # A: NIGHT
./build/look_a $f 4 0 save  # .. to DUB BLUE
./build/look_b $f 0 4       # B: DUB BLUE
./build/look_a $f 0 4       # A: DUB BLUE
