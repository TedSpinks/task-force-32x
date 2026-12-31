# Task Force for the Sega 32X

> ***Unofficial fan project.** This project is not affiliated with, endorsed by, or sponsored by Visual Concepts, Britannica Software or SEGA. This repository contains no game data: no disk image, graphics, levels, music or sound. You must supply your own copy of the Apple IIGS game disks and build the ROM on your own computer. Please do not share the ROM you build.*

## About the project

*Task Force* is a shameless knockoff of the arcade game *NARC*. But unlike other NARC-offs, which tone down the carnage, *Task Force* cranks it up *even further!* The screen is packed with big, colorful characters, ridiculous amounts of firepower, and explosions everywhere. Instead of NARC's digitized graphics, *Task Force* has a beautiful hand-drawn 16-bit art style that perfectly suits its cartoonish gangs and violence.

Instead of drug dealers dropping piles of cash and narcotics, you're fighting organized crime gangs who drop an absolutely ridiculous arsenal of weapons. Machine guns, rocket launchers, tasers, flamethrowers, bazookas... you name it, they drop it. A lot. And the sound effects are working overtime to keep up, with up to eight playing simultaneously. In co-op mode, it's pretty much nonstop gunfire and explosions. It's awesome.

Originally released exclusively for the Apple IIGS in 1990, *Task Force* is a hidden gem that almost nobody has played. Despite being a capable gaming machine, the IIGS had a relatively small audience among gamers. To make matters worse, it's a major pain to emulate. My goal in porting *Task Force* to a console is to bring this overlooked gem to a whole new audience of retro gamers, where it can finally get the attention it deserves.

You'll blast your way through five cities, each with its own ridiculously exaggerated gang to take down:

- **Chicago:** The Mafia
- **Los Angeles:** The "Crypts" and the Bloods
- **New York:** The Vigilante Movement (punk rockers)
- **San Francisco:** The Aryan Army (neo-Nazis)
- **Washington, D.C.:** Corrupt politicians (white-haired guys in suits!)

## Why the Sega 32X?

To handle all that chaos, the original game ran at just 9 FPS. And I was fine with that back in the day. But *these* days, we're all pretty spoiled, and anything less than 60 FPS looks choppy. So my biggest technical goal for this port was to bring the game up to a modern 60 FPS.

Since the Apple IIGS and SNES both use 65C816-family CPUs, I originally tried porting the game to the SNES. My thinking was that I could reuse much of the original game logic on the SNES CPU, while rewriting the graphics code to take advantage of its hardware sprite capabilities. I got a prototype working, but I could never quite get this combination of original 9-FPS code and custom 60-FPS code running smoothly.

So I decided to analyze the original game code and rewrite it from scratch, targeting 60 FPS while preserving the original gameplay timing. And since I was no longer trying to reuse CPU-specific code, I took a step back and reconsidered my choice of platform. I'd already started running into the SNES sprite limits in my prototype, both the per-scanline limit and the total sprite limit. The Genesis can draw 17.6% more sprite pixels per scanline, and it can freely mix sprite sizes up to 32x32, so the game's big characters needed far fewer sprites than in my SNES prototype.

But the Genesis still came with some compromises. Its color palette would need to be toned down, its audio hardware couldn't handle the IIGS game's eight simultaneous voices, and I was still running into sprite limitations. That's when I moved up to the 32X. It gave me everything I needed: a rich color palette, support for all eight simultaneous voices, and two additional processors that let me draw all those characters without relying on the Genesis sprite hardware.

The result is a rock solid 60 FPS, with all the chaos of the original intact.

## Build your ROM

There's nothing to install. Open the [online builder](https://tedspinks.github.io/task-force-32x/) in your browser, or download the latest ZIP from this repository's Releases page and open the included `Task Force 32X builder.html` file. Both versions work the same way: select your two disk images, and the page builds the ROM right in your browser. All processing happens locally on your computer, so the online version doesn't upload your disk images anywhere. The offline version doesn't need an internet connection.

1. You need both *Task Force* disk images in `.2mg`, `.po` or `.woz` format. If they're in a `.zip` file, unpack it first.
2. Open the [online builder](https://tedspinks.github.io/task-force-32x/), or open `Task Force 32X builder.html` from the ZIP.
3. Choose both disk images, either together or one at a time.
4. Press **Save Task Force 32X.32x**.
5. Load the ROM in an emulator with 32X support, such as ares or RetroArch with the PicoDrive core.

Your disk images don't have to match any particular release. Only the game files on them matter. The builder has been tested with three different sets of disk images, including a `.woz` dump of the original disks, and all three produced exactly the same ROM. It checks all 107 game files individually, and the **File check** lists each one as good, repaired, different or missing.

### Check the result

The builder tells you whether your ROM matches the tested version exactly. You can also verify it yourself: the ROM should be **4,194,304 bytes**, with this MD5:

```
d4f10aa0edd24eb2e03fe75567915157
```

### Testing

Task Force 32X has been tested in three emulators: PicoDrive (RetroArch), ares and jgenesis. The port was developed with real hardware in mind and follows the documented rules for things like saving to the cartridge. [Rodrigo Retro](https://www.youtube.com/@RodRetro) has also run it on a real console, a Mega Drive 3 with a 32X and a flash cartridge. His testing helped me get the game working on real hardware. Thank you, Rodrigo!

## How the build works

The build process has two parts. The **engine** contains the game's code, compiled with placeholders for its data. The **builder page** reads that data from your disk images, converts it to the formats used by the Genesis and 32X, and fills in those placeholders.

This repository's Build workflow compiles the engine and creates the builder page. It never sees a disk image. [`docs/TECHNICAL.md`](docs/TECHNICAL.md) explains how the game works on the 32X, while [`docs/RELEASING.md`](docs/RELEASING.md) explains how to build everything yourself.

| Folder | What it holds |
|---|---|
| `engine/` | The game code: `m68k/` for the Genesis' 68000, `sh2/` for the two 32X processors |
| `page/` | The builder page: disk reader (`tf.js`), converter (`convert.js`) and the page itself |
| `demos/` | Recorded button presses from demo gameplay |

## License

The code in this repository is licensed under the [MIT License](LICENSE). The 32X processor start-up code comes from the marsdev project, which is also MIT licensed. The ROM begins with SEGA's 32X start-up block, which every 32X cartridge needs. This is SEGA's code and is not covered by the license. Details are in [`THIRD_PARTY/`](THIRD_PARTY/README.md).

The game itself, including its graphics, levels, text and sounds, is not included and remains the property of its respective owners.

## Credits

**Original Apple IIGS game**
- Designed and developed by Visual Concepts, Ltd.
- Programming by Scott L. Patterson
- Graphic design by Matthew Crysdale
- Executive producer: Gregory A. Thomas

**32X start-up code**
- marsdev by Andrew DeRosier; SH-2 start-up by Chilly Willy

**AI assistance**

I built this port with Claude, Anthropic's AI assistant. The direction, play-testing and porting decisions are mine. Claude wrote and debugged the code, build tools and test scripts, and I reviewed and tested the results.
