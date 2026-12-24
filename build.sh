#!/bin/sh
# Builds everything that does not need the game: sh build.sh [OUTDIR]     (default: out)
#   OUTDIR/engine.bin, layout.json, tool-versions.txt     our game code, with the game's data left out (engine/build.sh)
#   OUTDIR/Task Force 32X builder.html                    the page a player opens (page/mkpage.js)
# It stops if the engine is not the one the recorded checksums belong to (engine/engine.sha256). ANY=1: go on (see docs/RELEASING.md).
set -e
cd "$(dirname "$0")"; OUT=${1:-out}
sh engine/build.sh "$OUT"
want=$(cut -d' ' -f1 engine/engine.sha256); got=$(sha256sum "$OUT/engine.bin" | cut -d' ' -f1)
if [ "$want" = "$got" ]; then echo "The engine is the recorded one."
else echo "The engine differs from engine/engine.sha256 (it is $got)."; [ -n "$ANY" ] || exit 1; fi
node page/mkpage.js "$OUT" "$OUT/Task Force 32X builder.html"
