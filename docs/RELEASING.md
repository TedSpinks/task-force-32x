# Changing the game and making a release

Players do not need any of this.

## Build it yourself

On Ubuntu 24.04:

``` sh
sudo apt-get install --no-install-recommends gcc-m68k-linux-gnu gcc-sh-elf python3 nodejs
sh build.sh
```

On any system with Docker:

``` sh
docker build --platform linux/amd64 -t task-force-32x .
docker run --rm --platform linux/amd64 -v "${PWD}/out:/out" task-force-32x
```

Both leave the builder page in `out/`. No disk image is needed for this. To make the ROM on the command line instead of in the page:

``` sh
node page/build_rom.js out "disk 1.2mg" "disk 2.2mg" "Task Force 32X.32x"
```

## After changing something

A change to the game code changes the engine, so the recorded checksums no longer fit and `build.sh` stops. Then:

1. `ANY=1 sh build.sh`
2. `node page/build_rom.js --record out "disk 1.2mg" "disk 2.2mg" "Task Force 32X.32x"` builds the ROM and records its checksums (`page/expected.json`, `engine/engine.sha256`).
3. **Test the ROM.** The page tells players that a ROM with these checksums is the tested one.
4. Put the new MD5 in `README.md` (under "Check the result") and raise the number in `VERSION` and in `engine/m68k/draw.c` (`GAME_VERSION`, shown on the error screen; do this one before step 1).
5. `sh build.sh` now runs through. Commit everything.

The build must come out the same with the packages of Ubuntu 24.04. If a package update ever changes the engine, the workflow stops at step "Build in the container"; do the steps above with the new packages.

## Release

1. Push to `main`. The Build workflow builds the page and makes a **draft** release with it.
2. Open the Releases page, download the ZIP from the draft, build a ROM with it, compare the MD5.
3. Publish the draft. The Website workflow then puts the same page on GitHub Pages.

Once, before the first release: in the repository's settings, under Pages, set the source to "GitHub Actions".

## Other builds

- **Demo recorder:** `sh engine/build.sh out-rec -DRECORDER`, then `node page/build_rom.js out-rec DISK1 DISK2 "Demo Recorder.32x"` (it says "not the tested ROM", which is right). In that ROM, OPTIONS is a recorder for the attract mode's demos. Then `python3 engine/tools/demo_gen.py --strip YOURS.srm demos/NAME.srm` takes the recordings out of the emulator's save file (`.srm` in RetroArch, `.ram` in ares; it also holds your high scores, options and saved game), add `NAME.srm` to `demos/list.txt` and build again.
- **Late-frame log:** `-DMISSLOG` instead of `-DRECORDER` logs every picture that comes a frame late in the battery RAM, and the pause screen shows the count.
