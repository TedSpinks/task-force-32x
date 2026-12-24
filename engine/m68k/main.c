/* The 68000 program is one translation unit: this file includes the others in order. engine/build.sh runs it through the preprocessor, then
   tools/nvpass.py, then GCC. "The original" in the comments is the Apple IIGS game; $xxxx after it are addresses in its bank $02. */

/* A table of the original's rules. The numbers are not in this repository: the builder page copies them from the player's own disk into the
   place where the table stands (tools/layout.py finds it). address: in the original's bank $02, one a row; DISKW: 16-bit values; ZERO: a row of 0. */
#define DISK(address, ...) {(address) % 127 + 1}      /* one number that is not 0 and depends on the address: GCC works a table of zeros into the code */
#define DISKW(address, ...) {(address) % 127 + 1}     /* and joins equal tables. tools/layout.py sets it back to 0. */
#define AITAB {1}

register unsigned long agb __asm__("a5");   /* the agent in place: $FF0000 agent 1, $FF8000 agent 2 */
#define P2A(o) ((o) < 8 ? 0xFF8040UL + ((o) - 0) : ((o) < 14 ? 0xFF8060UL + ((o) - 8) : ((o) < 18 ? 0xFF8068UL + ((o) - 14) : ((o) < 20 ? 0xFF806EUL + ((o) - 18) : ((o) < 26 ? 0xFF807AUL + ((o) - 20) : ((o) < 28 ? 0xFF84F2UL + ((o) - 26) : ((o) < 56 ? 0xFF8C00UL + ((o) - 28) : ((o) < 62 ? 0xFF8CD2UL + ((o) - 56) : ((o) < 64 ? 0xFF8CE0UL + ((o) - 62) : ((o) < 70 ? 0xFF8CF0UL + ((o) - 64) : ((o) < 74 ? 0xFF8D06UL + ((o) - 70) : ((o) < 78 ? 0xFF8D70UL + ((o) - 74) : ((o) < 102 ? 0xFF8EC0UL + ((o) - 78) : ((o) < 106 ? 0xFF8EDAUL + ((o) - 102) : ((o) < 108 ? 0xFF801CUL + ((o) - 106) : ((o) < 110 ? 0xFF8ED8UL + ((o) - 108) : ((o) < 120 ? 0xFF8CC0UL + ((o) - 110) : ((o) < 124 ? 0xFF8CCEUL + ((o) - 120) : 0))))))))))))))))))   /* agent 2: store offset o -> address */

#include "base.c"
#include "game.c"
#include "draw.c"
#include "heli.c"
#include "sound.c"
#include "city.c"
#include "hq.c"
#include "commnet.c"
#include "scenes.c"
#include "attract.c"
#include "save.c"
#include "agents.c"
#include "demodata.c"
#include "demo.c"
#include "framelog.c"
#include "tail.c"
