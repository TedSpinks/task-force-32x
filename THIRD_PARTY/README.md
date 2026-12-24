# Third-party parts

Our own code is under the MIT license (`../LICENSE`). These parts keep their own:

- **marsdev** (Andrew DeRosier, <https://github.com/andwn/marsdev>, commit 3318d3f), MIT, text in `marsdev_license.txt`. `engine/sh2/start.s` and `engine/sh2/mars.ld` are its 32X skeleton's SH-2 start-up code, by Chilly Willy, with our title in the ROM header.
- **Sega's 32X start-up block**, 1 KB at the top of `engine/m68k/start.s`. Every 32X cartridge has to begin with it, or a real console refuses to start the game. It is Sega's code, not ours, and the MIT license does not cover it. We took it unchanged from marsdev's skeleton.

Used to build, not included: GCC, GNU binutils, Python and Node.js.
