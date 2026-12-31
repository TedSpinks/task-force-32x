# How Task Force runs on the 32X

Notes for programmers. Addresses like `$02:4F6C` in the code's comments are places in the original game, given so that a rule can be checked there.

## Who does what

| Processor | Work |
|---|---|
| 68000 (Genesis) | The game: agents, enemies, weapons, items, scoring, menus, saving. The level art, the HUD and scrolling through the Genesis video chip |
| Master SH-2 (32X) | Works out what goes where on the screen, sorts it by depth, draws the upper part of the picture |
| Slave SH-2 (32X) | Receives the 68000's list, draws the lower part, mixes the sound |

The Genesis draws the level and the HUD. Everything that moves, the shadows and the sky and street gradient are on the 32X picture. In the 32X's 256-color mode every color has a priority bit, which decides whether it is in front of the Genesis picture or shows through behind it. So the gradient lies behind the level art and the characters in front of it.

Full-screen scenes (title, conference room, COMM-NET and so on) are drawn by the 32X alone, in a copy of the IIGS screen with its 200 lines and up to 16 palettes.

## One frame

1. In the vertical blank the 68000 reads the controllers and runs one step of the game.
2. It sends the SH-2s a list through the 32X's FIFO: raw positions and picture numbers. The order of the set-up steps matters on a real console, and a communication register has to be read until two reads agree, because it can read wrong while the other side writes it. A transfer that fails is sent again; after three resends in a row the game stops with an error screen that shows what a bug report needs. It does no drawing arithmetic; moving that to the SH-2 was the largest single speed gain.
3. The master sorts the figures into 20 depth bands, the way the original does, and picks a line that splits the drawing evenly. The split follows the time both processors really took in the last frames.
4. Both SH-2s draw. Only what moved is erased and drawn again. Reading the cartridge is the slowest part of drawing on a real console, so pictures are first copied into the 32X's free memory (about 120 KB) and drawn from there. They stay until the room is needed; in play, about 99 of 100 are already there. The drawing code runs from that memory too.
5. The new picture and the matching Genesis scroll position appear in the same blank: the 68000 waits for the picture's number before it scrolls.

From button to picture this takes 3 frames as counted in RetroArch. A picture that is not done in time is shown one frame later.

## Pace

The original runs its logic about 8.6 times a second (every 7 frames of 60). The port runs the same rules at the same pace: enemies decide, animate and fire on the original's ticks. Walking moves a seventh of a step every frame, and falls, throws and drops are drawn at their place between two ticks. Hit tests use the true positions.

The enemies take turns: each of the eight has its own frame of the seven, so the work is spread evenly.

## Two agents

The code for an agent exists once. Every field of an agent is reached through a base address in register `a5`; the second agent's fields lie 32 KB higher, so switching agents is one instruction. (`engine/m68k/agents.c`)

## Sound

The IIGS has a sound chip that plays samples from its own 64 KB of memory. The slave SH-2 does the same in software: 8 voices with the original's volumes, pitches and table lengths, mixed at 22 kHz to the 32X's PWM output, which fetches the samples by DMA. It mixes up to 17 ms ahead while there is nothing to draw, so the sound takes little time from the drawing. The chip's speed depends on how many of its voices are switched on, so the briefing screens play at another rate than the game, as on the IIGS.

## ROM layout

| Offset | Content |
|---|---|
| `$000000` | Header, SEGA's start-up block, 68000 code and common tables, SH-2 code |
| `$060000` | The areas' level data for the 68000, in 1 MB banks (an area never crosses two) |
| `$200000` | Left empty: the battery RAM appears here while the game saves |
| `$210000` | The SH-2s' data: pictures, palettes, scenes, sounds |

Saving follows the documented way for the 32X: both SH-2s wait in their own memory while a small routine in the Genesis RAM writes the battery RAM. Saved blocks have checksums, and every value is checked before it is used.

## Engine and data

`engine/build.sh` compiles the code with empty arrays. `engine/tools/layout.py` lists where each array ended up:

- arrays with `{0}` in `engine/m68k/tables/*.c`,
- short rule tables, written `DISK(address)` or `DISKW(address)` in the code. The address says where the numbers stand on disk 1, in the original's main program file. The code holds a stand-in value, so that the compiler cannot work the table into the program,
- everything from `$210000` on.

`page/convert.js` makes the contents: it reads the ProDOS disk, unpacks the game's files, and turns levels into tiles, sprites into 256-color pictures and sound files into pages. The finished ROM is compared with a recorded checksum, so a mistake anywhere shows.

Two things are cleaned up on the way, and only where exactly the expected bytes are found:

- **Damaged pictures in Chicago.** Some images of disk 2 have four damaged bytes in two level files. They garble the paintings and furniture in the mansion and a post of its front steps. The page repairs them and lists those files as "repaired". The result is the same as from an undamaged disk.
- **Stray pixels.** The original's level art has a few loose dots in the sky of Venice Beach and Chicago. They are removed.

## The compilers

- 68000: GCC 13.3 at -O2. Two of its optimizations are off because they read words at odd addresses, which a real 68000 answers with a crash. (`engine/build.sh`)
- `engine/tools/nvpass.py`: the game's variables are reached through volatile macros, since the interrupt shares some of them. This step removes `volatile` inside the gameplay functions for all variables the interrupt never touches.
- `engine/tools/m68klink32.py`: a small linker. The 68000 sees only 512 KB of the cartridge directly, and compact references reach only 32 KB; it orders the functions so that everything fits, and packs the areas into banks.
- SH-2: GCC 13.2. The innermost drawing loops are in assembly.

The 68000's fast routines are in `engine/m68k/hot.s`. Some of them (shadow tiles, sprite lists) come from an earlier version for the Genesis alone and are no longer called.
