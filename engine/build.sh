#!/bin/sh
# Builds the engine: our game code as a 32X ROM image with every piece of the game's data left out (0), and the list of places to fill in.
#   sh engine/build.sh [OUTDIR] [-DRECORDER | -DMISSLOG]      (default OUTDIR: out)
#   -> OUTDIR/engine.bin, OUTDIR/layout.json, OUTDIR/tool-versions.txt
# -DRECORDER: the demo recorder. -DMISSLOG: keeps a log of late pictures in the battery RAM.
# Needs Ubuntu 24.04's packages (the Dockerfile has them): gcc-m68k-linux-gnu gcc-sh-elf python3. Other compiler versions give other code:
# the engine then differs from engine.sha256, and the ROM is not the tested one.
set -e
S=$(cd "$(dirname "$0")" && pwd)
OUT=out; EXTRA=
for a in "$@"; do case "$a" in -D*) EXTRA="$EXTRA $a";; *) OUT=$a;; esac; done
case "$EXTRA" in *MISSLOG*RECORDER*|*RECORDER*MISSLOG*) echo "error: MISSLOG and RECORDER use the same part of the battery RAM"; exit 1;; esac
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
W=${KEEP:-$(mktemp -d)}; mkdir -p "$W"; [ -n "$KEEP" ] || trap 'rm -rf "$W"' EXIT      # KEEP=DIR: keep the working files there
BANK0=0x60000                    # ROM offset of the locations' data, in 1 MB banks
SDBASE=0x210000                  # ROM offset of the SH-2 data: past $203FFF, because the battery RAM covers ROM $200000-$203FFF while it is written

# ---- 68000
# GCC flags: byte-load and store merging would make word accesses at odd addresses (an address error on a real 68000), so both are off;
# the RAM is read through cast addresses, hence -fno-strict-aliasing. There is no libgcc: mul.c has the 32-bit multiply.
# SHORTPATH, LATN=0: 3 frames from a button to its picture.
CC="m68k-linux-gnu-gcc -m68000 -mstrict-align -fdisable-tree-bswap -fno-store-merging -fno-strict-aliasing -O2 -ffreestanding -fno-builtin -nostdlib -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-tree-loop-distribute-patterns -fomit-frame-pointer -w $EXTRA -DSHORTPATH -DLATN=0"
AS="m68k-linux-gnu-as -m68000 --register-prefix-optional"
python3 -I "$S/tools/demo_gen.py" "$W/demodata.c" "$S/../demos/list.txt"
cd "$S/m68k"
$CC -I"$W" -I. -E -P main.c -o "$W/main.i"
python3 -I "$S/tools/nvpass.py" "$W/main.i" "$W/main_nv.c"
$CC -ffunction-sections -c "$W/main_nv.c" -o "$W/main.o"
$AS -o "$W/start.o" start.s
$AS -o "$W/hot.o" hot.s
for n in mul drawlist; do $CC -c $n.c -o "$W/$n.o"; done
# -fdata-sections: a section per array, so that every array starts at an even address and tools/m68klink32.py can sort the locations into banks
for n in player enemies hudtext shadows level locations effects hudimages hud; do $CC -fdata-sections -c tables/$n.c -o "$W/$n.o"; done
for n in hudpatches arms sounds hudcities hqtext commnettext scenetimes arrivaltimes titlesounds hiscores hudagent2; do $CC -c tables/$n.c -o "$W/$n.o"; done
for f in pointers/*.c; do $CC -c $f -o "$W/$(basename $f .c).o"; done
cd "$W"
python3 -I "$S/tools/m68klink32.py" -o md.bin -m md.map main.o start.o gptr.o hot.o level.o locations.o effects.o hudimages.o hud.o player.o enemies.o hudtext.o shadows.o mul.o \
  hudpatches.o gptr_hud3.o arms.o gptr_arm.o sounds.o gptr_snd.o gptr_hot.o gptr_ga.o gptr_locbank.o hudcities.o gptr_hc.o drawlist.o hqtext.o gptr_hq.o commnettext.o gptr_cn.o \
  scenetimes.o gptr_sc.o arrivaltimes.o titlesounds.o hiscores.o hudagent2.o gptr_hp2.o --bank0 $BANK0 --banked locations.o --banks-out banks.bin

# ---- SH-2 (its start.s takes md.bin in)
GPTR68=$(awk '$2 == "gptr" { print "0x" $1 }' md.map)
SHCC="sh-elf-gcc -m2 -mb -O2 -fomit-frame-pointer -ffreestanding -nostdlib -Wall $EXTRA -DSDBASE=$SDBASE -DGPTR68=$GPTR68"
sh-elf-as --small -I"$W" -o start_sh.o "$S/sh2/start.s"
$SHCC -c "$S/sh2/main.c" -o main_sh.o
$SHCC -T "$S/sh2/mars.ld" -o sh.elf start_sh.o main_sh.o -lgcc
sh-elf-objcopy -O binary sh.elf sh.bin

python3 -I -B "$S/tools/layout.py" "$W" "$OUT" $BANK0 $SDBASE
{ m68k-linux-gnu-gcc --version | head -1; m68k-linux-gnu-as --version | head -1; sh-elf-gcc --version | head -1; sh-elf-as --version | head -1; python3 --version; } > "$OUT/tool-versions.txt"
