/* Task Force 32X, the two SH-2s (GCC 13.2 sh-elf -m2 -mb).
 * Slave: receives the 68000's draw list through the DREQ FIFO (DMA channel 0) into SDRAM, mixes the sound, and draws the lower part of
 * each frame (the master erases, picks the split line by image area, draws the upper part and swaps).
 * Master: keeps the framebuffers. Every line starts as one gradient colour (the original's IIGS colour 13 for that line, a palette
 * entry without the priority bit, so the Genesis level art covers it); shadows, then characters / bullets / objects / effects are
 * drawn with priority-bit colours (in front of the level art). Only what moved is redrawn: each buffer remembers the rectangles drawn
 * into it, refilled with their lines' gradient colours (VDP fill) before the next frame is drawn into that buffer.
 * Draw list (words): id, the 68000's images | those before the raw block << 8, the 68000's shadows, location | fade << 8, camera
 *   (tests), then 4 words per item: the shadows (x: the shape's column reference, ground line, $10 + kind 0-15 of the
 *   original's shapes or < $10 for a bullet's line, unused), then the images as the 68000 added them (image id, x, y, ground line;
 *   bits 11-15 of the id: a bucket in front of all; x, y = screen px / line of the image's reference point, the table adds the
 *   image's own offset), with the raw block (list_build) between two of them. list_build makes the raw block's items
 *   and puts all images in the original's depth order (first = in front: drawn last) as 3 words each into cur, then the shadows
 *   (all drawn before any image).
 * Swap protocol: outside the blank, COMM2 = id, then FS; the 68000's V-int applies that frame's level
 * scroll when it sees the id.
 * SH-2 data blob at ROM offset SDBASE (build.sh: the first 64 KB boundary after the banked 68000 data; cached address
 * 0x02000000 + SDBASE), made by page/convert.js. */
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int16_t s16; typedef int32_t s32; typedef int8_t s8;
#define R8(a)  (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define INTMSK  0x20004000
#define COMM2   0x20004022
#define COMM14  0x2000402E
#define COMM0   0x20004020
#define VDPMODE 0x20004100
#define FILLEN  0x20004104
#define FILADR  0x20004106
#define FILDAT  0x20004108
#define FBCTL   0x2000410A
#define CRAM    ((volatile u16*)0x20004200)
#define FB      ((volatile u16*)0x24000000)
#define FB8     ((volatile u8*)0x24000000)
#define OVW     ((volatile u16*)0x24020000)      /* overwrite image: byte 0 written there leaves the pixel as it was */
#ifndef SDBASE
#define SDBASE 0x100000                          /* ROM offset of the SH-2 data (build.sh sets it after the banked 68000 data) */
#endif
#define SD      ((const u8*)(0x02000000 + SDBASE))
#define SDW(i)  (((const u32*)SD)[i])
#define CT(a)   ((u32)(a) | 0x20000000)          /* cache-through alias of an SDRAM address */
#define WTCSR   0xFFFFFE80
#define WTCNT   0xFFFFFE81
#define SAR0    0xFFFFFF80
#define DAR0    0xFFFFFF84
#define TCR0    0xFFFFFF88
#define CHCR0   0xFFFFFF8C
#define DMAOR   0xFFFFFFB0
#define DRCR0   0xFFFFFE71
#define CCR     0xFFFFFE92                       /* the CPU's cache */
#ifndef HOT
#define HOT     __attribute__((section(".data.hot,\"awx\",@progbits !"), noinline))   /* code that runs from SDRAM, not from the cartridge */
#endif
#define ST      ((volatile u32*)0x2603E000)
#define COMM6   0x20004026
#define COMM8   0x20004028
#define PWMCTL  0x20004030
#define PWMCYC  0x20004032
#define PWMMONO 0x20004038
/* 0 frames drawn, 1 last draw ticks (WDT, 4096 clocks: 94 a frame, 2.8 lines each; before the timer ran at 8192, 47 a frame), 2 max, 3 sum, 4 lists received, 5 lists skipped, 6 items last frame,
   7 pixels written last frame, 8 last wait-for-swap ticks, 9 slave: lists, 10 slave: last wait ticks, 11 palette loads,
   12 frames over 60 ticks, 18 slave's last draw ticks, 19 the master's last wait for the slave, 20 split line, 21 / 22 erase sum / max,
   23 / 24 / 25 sums: master's own drawing, its waits, the slave's drawing, 26 the split share of 256 */
#define LINE(y) (0x100 + ((y) << 8))
#define Y0 12
#define Y1 188                                   /* playfield: IIGS lines 0-175 */
#define XMAX 256                                 /* the HUD is to the right (Genesis window plane, columns 32-39) */
#define MAXW 1024
#define MAXR 120
#define HDR 5
#define Y_OFF 12                                 /* IIGS line 0 is screen line 12 */

static u16 lists[2][MAXW] __attribute__((aligned(16)));
static volatile u32 latest = 0;
static HOT void spin(void);
static u16 cur[MAXW];
typedef struct { s16 x0, x1, y0, y1; } rect;
static rect rects[2][MAXR];
static u16 nrects[2];
static u8 grad[224];
static u16 pal[256];
static const u8 c5[16] = {0, 2, 4, 6, 8, 10, 12, 14, 17, 19, 21, 23, 25, 27, 29, 31};   /* IIGS 4-bit channel -> round(v * 31 / 15) */

static inline u8 wdt(void){ return R8(WTCNT); }

static void fill_line(u16 y, u16 w0, u16 w1){
  u16 g = grad[y];
  if (w1 <= w0) return;
  while (R16(FBCTL) & 2) ;
  R16(FILLEN) = w1 - w0 - 1;
  R16(FILADR) = LINE(y) + w0;
  R16(FILDAT) = (g << 8) | g;
}

/* the boxes drawn into buffer b are refilled with their lines' gradient: one fill a line from the leftmost to the rightmost box
   on it */
static s16 elo[224], ehi[224];
/* the fill loops run from the cartridge: the fill unit wants its SH-2 code there (32XDK's list of hardware quirks) */
static void erase(u16 b){
  u16 i; s16 y, ya = 224, yb = 0;
  for (i = 0; i < nrects[b]; i++) {
    rect *r = &rects[b][i]; s16 a = r->x0 >> 1, e = (r->x1 + 1) >> 1;
    if (r->y0 < ya) { for (y = r->y0; y < ya; y++) { elo[y] = 32767; ehi[y] = 0; } ya = r->y0; }
    if (r->y1 > yb) { for (y = yb > ya ? yb : ya; y < r->y1; y++) { elo[y] = 32767; ehi[y] = 0; } yb = r->y1; }
    for (y = r->y0; y < r->y1; y++) { if (a < elo[y]) elo[y] = a; if (e > ehi[y]) ehi[y] = e; }
  }
  for (y = ya; y < yb; y++) fill_line(y, elo[y], ehi[y]);
  nrects[b] = 0;
  while (R16(FBCTL) & 2) ;
}

static HOT void dirty(u16 b, s16 x0, s16 x1, s16 y0, s16 y1){
  rect *r;
  if (x0 < 0) x0 = 0;
  if (x1 > XMAX) x1 = XMAX;
  if (y0 < Y0) y0 = Y0;
  if (y1 > Y1) y1 = Y1;
  if (x1 <= x0 || y1 <= y0) return;
  if (nrects[b] >= MAXR) {
    r = &rects[b][MAXR - 1];
    if (x0 < r->x0) r->x0 = x0;
    if (x1 > r->x1) r->x1 = x1;
    if (y0 < r->y0) r->y0 = y0;
    if (y1 > r->y1) r->y1 = y1;
    return;
  }
  r = &rects[b][nrects[b]++];
  r->x0 = x0; r->x1 = x1; r->y0 = y0; r->y1 = y1;
}

static u32 pixc[2];                              /* pixels written, per SH-2 (0 master, 1 slave) */
/* split drawing: both SH-2s draw a frame into the same buffer, the master the lines above ysplit, the slave the lines
   from ysplit down; each keeps the list's back-to-front order inside its lines. Only the master
   records the boxes to erase (dirty, whole boxes) and erases (the VDP fill unit is one for both). */

/* image table entry (16 bytes): u16 w, h; s16 ox, oy (top left relative to the reference point); u32 data, unused (offsets in the
   blob). Data: rows of (w+1)&~1 bytes, 0 = transparent, one copy for every x. */
/* One image row into the overwrite image: source columns [c0, c1) of the row at src to the bytes from dst + c0.
   The middle goes as long words read at 4-aligned source addresses and written at 4-aligned framebuffer addresses: the output longs
   are the source shifted by the 0-3 bytes the two alignments differ; the bytes that come in empty at either end are 0, which the
   overwrite image does not write. Up to 3 single bytes before and after. The destination is volatile so that no store is dropped
   or merged (a 0 byte stored here leaves the pixel as it was). */
static inline __attribute__((always_inline)) void row_copy(const u8 *src, volatile u8 *dst, s32 c0, s32 c1){
  const u8 *s = src + c0, *e = src + c1; volatile u8 *d = dst + c0; u32 n;
  while (((u32)s & 3) && s < e) *d++ = *s++;
  n = (u32)(e - s) >> 2;
  if (n) {
    const u32 *sl = (const u32*)s; u32 sh = (u32)d & 3; volatile u16 *d2 = (volatile u16*)d;
    s += n << 2;
    volatile u32 *dl = (volatile u32*)(d - sh); u32 pv = 0;
    d += n << 2;                                 /* assembly: GCC's SH code does not use post-increment loads here (8-15 instructions a long word) */
    if (sh == 0) __asm__ volatile("1: mov.l @%0+,r0\n\tmov.l r0,@%1\n\tdt %2\n\tbf.s 1b\n\tadd #4,%1" : "+r"(sl), "+r"(dl), "+r"(n) : : "r0", "t", "memory");
    else if (sh == 2) __asm__ volatile("1: mov.l @%0+,r0\n\tmov.w r0,@(2,%1)\n\tswap.w r0,r0\n\tmov.w r0,@%1\n\tdt %2\n\tbf.s 1b\n\tadd #4,%1" : "+r"(sl), "+r"(d2), "+r"(n) : : "r0", "t", "memory");
    else if (sh == 1) __asm__ volatile("1: mov.l @%0+,r0\n\tmov r0,r1\n\tshlr8 r1\n\tor %3,r1\n\tmov.l r1,@%1\n\tmov r0,%3\n\tshll16 %3\n\tshll8 %3\n\tdt %2\n\tbf.s 1b\n\tadd #4,%1\n\tmov.l %3,@%1" : "+r"(sl), "+r"(dl), "+r"(n), "+r"(pv) : : "r0", "r1", "t", "memory");
    else __asm__ volatile("1: mov.l @%0+,r0\n\tmov r0,r1\n\tshlr16 r1\n\tshlr8 r1\n\tor %3,r1\n\tmov.l r1,@%1\n\tmov r0,%3\n\tshll8 %3\n\tdt %2\n\tbf.s 1b\n\tadd #4,%1\n\tmov.l %3,@%1" : "+r"(sl), "+r"(dl), "+r"(n), "+r"(pv) : : "r0", "r1", "t", "memory");
  }
  while (s < e) *d++ = *s++;
}
/* ---- the picture store ----
   On a real 32X reading the cartridge is the slowest part of drawing (with both SH-2s at it, a copy from the cartridge takes
   2.4 times as long as one from SDRAM). So the pictures of a list are copied into the free part of the SDRAM before they are drawn, by the
   master alone (pic_need, before the slave gets its job), and stay there until their place is needed: a ring of blocks, the oldest go first,
   but none used in the last KEEP frames while there is another place, and never one of this frame. A picture without a place is drawn from
   the cartridge. A block: its bytes, id (0xFFFF free) and last frame used, w, h, x, y, then the picture as tools/l32_data.py encodes it.
   The slave's cache may hold what was in a place before: it empties its cache when a picture was loaded (job_poll). */
typedef struct { u32 size; u16 id, used, w, h; s16 ox, oy; } pic_t;
extern u8 end[];
#define PICS  (((u32)end + 15) & ~15u)
#define PICE  0x0603DF00u                        /* above: the test values (ST) and the slave's stack */
#define KEEP  40
static u16 pidx[2048];                           /* place of picture id, in 16 bytes from PICS, + 1 (0: not there); read through the cache by the master only */
static u32 phead; static u16 pnow, pload;
static HOT pic_t *pic_place(u32 sz){
  u16 pass;
  if (sz > (PICE - PICS) / 4) return 0;
  for (pass = 0; pass < 2; pass++) {
    u32 a = phead, q = phead; u16 wraps = 0;
    for (;;) {
      pic_t *k;
      if (q >= PICE) { if (wraps++) break; a = q = PICS; }
      k = (pic_t*)q; q += k->size;
      if (k->id != 0xFFFF && (u16)(pnow - k->used) < (pass ? 1 : KEEP)) { a = q; continue; }
      if (q - a >= sz) {                         /* [a, q) goes */
        u32 e;
        for (e = a; e < q; e += ((pic_t*)e)->size) if (((pic_t*)e)->id != 0xFFFF) pidx[((pic_t*)e)->id] = 0;
        phead = a + sz;
        if (q > phead) { k = (pic_t*)phead; k->size = q - phead; k->id = 0xFFFF; }
        k = (pic_t*)a; k->size = sz;
        return k;
      }
    }
  }
  return 0;
}
static HOT void pic_need(const u16 *it, u16 n){  /* all pictures of the list into the store */
  if (phead == 0) { pic_t *k = (pic_t*)PICS; phead = PICS; k->size = PICE - PICS; k->id = 0xFFFF; }
  pnow++; pload = 0;
  for (; n; n--, it += 3) {
    u16 im = it[0] & 0x7FF; const u32 *t, *s; u32 *d; pic_t *k; u32 c;
    if (pidx[im]) { ((pic_t*)(PICS + ((u32)(pidx[im] - 1) << 4)))->used = pnow; continue; }
    t = (const u32*)(SD + SDW(1) + ((u32)im << 4));
    if (t[0] >> 16 == 0) continue;
    c = t[3];
    k = pic_place((sizeof(pic_t) + c + 15) & ~15u);
    if (k == 0) continue;
    k->id = im; k->used = pnow; d = (u32*)&k->w; d[0] = t[0]; d[1] = t[1]; d += 2;
    s = (const u32*)((u32)(SD + t[2]) | 0x20000000); c >>= 2;   /* past the cache: the picture is read once */
    __asm__ volatile("1: mov.l @%0+,r0\n\tmov.l r0,@%1\n\tdt %2\n\tbf.s 1b\n\tadd #4,%1" : "+r"(s), "+r"(d), "+r"(c) : : "r0", "t", "memory");
    pidx[im] = (u16)(((u32)k - PICS) >> 4) + 1; pload = 1;
  }
}
static inline const u32 *pic_at(u16 im, const u16 **hd){   /* its data; *hd: w, h, x, y */
  u16 p = R16(CT(&pidx[im & 0x7FF])); const u32 *t;
  if (p) { const pic_t *k = (const pic_t*)(PICS + ((u32)(p - 1) << 4)); *hd = &k->w; return (const u32*)(k + 1); }
  t = (const u32*)(SD + SDW(1) + ((u32)(im & 0x7FF) << 4)); *hd = (const u16*)t; return (const u32*)(SD + t[2]);
}
/* n rows of a picture that needs no clipping, sh = the destination's place in its long word (0 bytes are not drawn, so the ends may be written whole) */
static inline __attribute__((always_inline)) u32 rows_copy(const u32 *q, const u32 *s, volatile u8 *d, u16 rows, u32 sh){
  u32 v = *q++, o0 = v >> 16; s += o0; d -= sh;
  do {
    u32 nx = *q++, n = (nx >> 16) - (v >> 16); volatile u8 *dl = d + (v & 0xFFFF);
    v = nx; d += 512;
    if (n) {
      u32 pv = 0;
      if (sh == 0) __asm__ volatile("1: mov.l @%0+,r0\n\tdt %2\n\tmov.l r0,@%1\n\tbf.s 1b\n\tadd #4,%1" : "+r"(s), "+r"(dl), "+r"(n) : : "r0", "t", "memory");
      else if (sh == 2) __asm__ volatile("1: mov.l @%0+,r0\n\tdt %2\n\tmov r0,r1\n\txtrct %3,r1\n\tmov.l r1,@%1\n\tmov r0,%3\n\tbf.s 1b\n\tadd #4,%1\n\tshll16 %3\n\tmov.l %3,@%1" : "+r"(s), "+r"(dl), "+r"(n), "+r"(pv) : : "r0", "r1", "t", "memory");
      else if (sh == 1) __asm__ volatile("1: mov.l @%0+,r0\n\tdt %2\n\tmov r0,r1\n\tshlr8 r1\n\tor %3,r1\n\tmov.l r1,@%1\n\tmov r0,%3\n\tshll16 %3\n\tshll8 %3\n\tbf.s 1b\n\tadd #4,%1\n\tmov.l %3,@%1" : "+r"(s), "+r"(dl), "+r"(n), "+r"(pv) : : "r0", "r1", "t", "memory");
      else __asm__ volatile("1: mov.l @%0+,r0\n\tdt %2\n\tmov r0,r1\n\tshlr16 r1\n\tshlr8 r1\n\tor %3,r1\n\tmov.l r1,@%1\n\tmov r0,%3\n\tshll8 %3\n\tbf.s 1b\n\tadd #4,%1\n\tmov.l %3,@%1" : "+r"(s), "+r"(dl), "+r"(n), "+r"(pv) : : "r0", "r1", "t", "memory");
    }
  } while (--rows);
  return ((v >> 16) - o0) << 2;
}
static HOT void draw_image(u16 b, u16 im, s16 x, s16 y, s16 cy0, s16 cy1, u16 cpu){
  const u16 *t; const u32 *p = pic_at(im, &t), *q;
  s16 w = t[0], h = t[1];
  s16 ys, ye, r; s32 c0, c1;
  const u8 *src; volatile u8 *d;
  if (w == 0) return;
  x += (s16)t[2]; y += (s16)t[3];
  if (cpu == 0) dirty(b, x, x + w, y, y + h);   /* the whole box (the slave draws part of it) */
  ys = y; ye = y + h;
  if (ys < cy0) ys = cy0;
  if (ye > cy1) ye = cy1;
  if (ye <= ys) return;
  c0 = x < 0 ? -x : 0;                           /* clipped to x 0 .. XMAX - 1 */
  c1 = XMAX - x;
  if (c1 <= c0) return;
  src = (const u8*)(p + h + 1); q = p + (ys - y);
  d = (volatile u8*)OVW + (LINE(ys) << 1) + x;
  if (x >= 0 && c1 >= w + 3) {
    const u32 *s = (const u32*)src; u16 k = ye - ys; u32 sh = (u32)x & 3, m;
    if (sh == 0) m = rows_copy(q, s, d, k, 0); else if (sh == 1) m = rows_copy(q, s, d, k, 1); else if (sh == 2) m = rows_copy(q, s, d, k, 2); else m = rows_copy(q, s, d, k, 3);
    pixc[cpu] += m;
    return;
  }
  for (r = ys; r < ye; r++, d += 512) {
    u32 v = *q++; s32 a = v & 0xFFFF, e, o = v >> 16, a0 = a;
    e = a + (((s32)(*q >> 16) - o) << 2);
    if (a < c0) a = c0;
    if (e > c1) e = c1;
    if (e <= a) continue;
    row_copy(src + (o << 2) - a0, d, a, e);
    pixc[cpu] += (u32)(e - a);
  }
}

/* shadow shape k (0-16): table at SDW(2): 4 rows x (s8 dy, s8 x offset, u8 width, 0), width 0 = no row; colour index SDW(5) */
static HOT void draw_shadow(u16 b, u16 k, s16 x, s16 y, s16 cy0, s16 cy1, u16 cpu){
  const u8 *t = SD + SDW(2) + ((u32)k << 4);
  u8 c = (u8)SDW(5); u32 c4 = c * 0x01010101u;
  s16 bx0 = 32767, bx1 = -32768, by0 = 32767, by1 = -32768;
  u16 i;
  if (k > 16) return;
  for (i = 0; i < 4; i++) {
    s16 yy = y + (s8)t[i * 4], xs = x + (s8)t[i * 4 + 1], xe = xs + t[i * 4 + 2];
    volatile u8 *d, *e; u32 n;
    if (!t[i * 4 + 2]) continue;
    if (xs < bx0) bx0 = xs;
    if (xe > bx1) bx1 = xe;
    if (yy < by0) by0 = yy;
    if (yy + 1 > by1) by1 = yy + 1;
    if (yy < cy0 || yy >= cy1) continue;
    if (xs < 0) xs = 0;
    if (xe > XMAX) xe = XMAX;
    if (xe <= xs) continue;
    d = FB8 + (LINE(yy) << 1) + xs; e = d + (xe - xs);
    while (((u32)d & 3) && d < e) *d++ = c;      /* single bytes to a 4-aligned address, long words, the rest */
    n = (u32)(e - d) >> 2;
    if (n) { volatile u32 *dl = (volatile u32*)d; d += n << 2; do { *dl++ = c4; } while (--n); }
    while (d < e) *d++ = c;
    pixc[cpu] += xe - xs;
  }
  if (cpu == 0) { if (bx1 > bx0) dirty(b, bx0, bx1, by0, by1); }
}

/* A received play list into cur, in drawing order. The 68000 sends its own items (the agents, the helicopter,
   the arrow, the pause box) and, between those added before and after, a raw block: the fields of every live enemy, object, shot,
   effect and pickup as they are in its RAM. list_build works out their images and shadows here, then sorts all images: 32 buckets by the
   ground line, (y - 96) / 4 unsigned, at most 19 ($6F55), or the one in the id's top bits (in front of all); nearest bucket first,
   inside a bucket the newest first.
   Raw block (words): length (with this word; 1 = empty), camera (2), phase, FXCX, FXCB, then six groups, each a count and its records
   (bit 15 of a record's first word: its smoothing record follows: the flag 1-7, then the record's first 7 words for an enemy, 6 else):
     enemies   type << 8 | frame, x (2), y, z            objects   list index, x before, x, z, y
     enemy shots  x (2), z, direction, y                 agents' shots  x (2), z, direction, y, draw offset
     effects   frame, x, z << 8 | y                      pickups  kind, x, z, y
   The tables m3_fh (frame headers), m5_ec (shadow centres) and ob_lists are read from the 68000's part of the cartridge through its
   pointer table gptr (entries 17, 27, 41), whose address build.sh passes as GPTR68. */
#define ENI   100
#define FXI   1600
#define BULI  1700
static u8 bhead[32], bnext[256];
static u16 wim[132][4], wsh[40][3], rawb[512];
static u16 nwi, nws;
static const u8 M15[16] = {219, 183, 146, 110, 73, 37, 0, 219, 183, 146, 110, 73, 37, 0, 0, 0}, F7T[7] = {37, 73, 110, 146, 183, 219, 0};
static inline s32 sx15(s32 d){ return (s16)(((u32)d << 1) >> 16); }
#define WIMG(im, x, y, gy) { if (nwi < 120) { u16 *q_ = wim[nwi++]; q_[0] = (u16)(im); q_[1] = (u16)(x); q_[2] = (u16)(y); q_[3] = (u16)(gy); } }
#define WSH(cx, gy, var) { if (nws < 40) { u16 *q_ = wsh[nws++], v_ = (u16)(var); q_[0] = v_ >= 0x10 ? v_ - 0x10 : 16; q_[1] = (u16)(cx); q_[2] = (u16)((gy) + Y_OFF); } }
static inline const void *rom68(u32 a){ return (const void*)(0x02000000 + (a - 0x880000)); }
/* the share of a record's move still to come (drawlist.c dlt_m): d = its words after the flag */
static inline s32 dlt_m(const u16 *d, u32 fl, s32 x, s32 y, s32 z, u32 ph){
  if (d[3] != (u16)x) return 0;
  if (d[4] != (u16)y) return 0;
  if (d[5] != (u16)z) return 0;
  return M15[(ph + 8 - fl) & 15];
}
#define DOX(d, m) (((s32)(s16)(d)[0] * (m)) >> 7)
#define DO(d, w, m) (((s32)(s16)(d)[w] * (m)) >> 8)
#ifndef GPTR68
#define GPTR68 0
#endif
static HOT void raw_build(const u16 *r, u16 nraw){
  const u16 *p = r + 6, *e = r + nraw; u16 k;
  s32 cam = (s32)(((u32)r[1] << 16) | r[2]), cx = (s16)r[4], cb = (s16)r[5]; u32 ph = r[3];
  const u16 *g = rom68(GPTR68); u32 a0, a1, a2;      /* gptr: long words at an even address (read as words: it need not be 4-aligned) */
  const u16 *m3fh, *obl; const u8 *m5ec;
  if (nraw < 12 || GPTR68 < 0x880000 || GPTR68 >= 0x900000) return;
  a0 = ((u32)g[34] << 16) | g[35]; a1 = ((u32)g[54] << 16) | g[55]; a2 = ((u32)g[82] << 16) | g[83];   /* entries 17, 27, 41 */
  if (a0 < 0x880000 || a0 >= 0x900000 || a1 < 0x880000 || a1 >= 0x900000 || a2 < 0x880000 || a2 >= 0x900000) return;
  m3fh = rom68(a0); m5ec = rom68(a1); obl = rom68(a2);
  for (k = *p++; k && p < e; k--) {                    /* enemies */
    u32 w0 = p[0], ti = (w0 >> 8) & 0x7F, fr = w0 & 0xFF, fid = ti * 40 + fr;
    const u16 *h = m3fh + (fid << 3);
    s32 x = (s32)(((u32)p[1] << 16) | p[2]), gy = (s16)p[3], z = (s16)p[4], ox = 0, ex, m;
    p += 5;
    if (w0 & 0x8000) {
      m = dlt_m(p + 1, p[0], (s16)(x >> 16), gy, z, ph);
      if (m) { if (p[7] == fr) { ox = DOX(p + 1, m); gy -= DO(p + 1, 1, m); z -= DO(p + 1, 2, m); } }
      p += 8;
    }
    ex = sx15(x - cam) + (s16)h[6] - ox;
    if (ex < -90) continue;
    if (ex > 256) continue;
    WSH((s16)(s8)m5ec[fid] + ex, gy, h[7] >> 8);
    WIMG(ENI + fid, ex, gy + 12 - (s16)h[0] - z + (s16)h[5], gy);
  }
  { u32 fp = ph + 7 - 4; if (fp >= 7) fp -= 7;
    for (k = *p++; k && p < e; k--, p += 5) {          /* objects */
      u32 f = obl[p[0]]; s32 x0 = (s16)p[1], x1 = (s16)p[2], z = (s16)p[3], y = (s16)p[4], xi = x1;
      if (fp < 6) xi = x0 + (s16)(((s32)(s16)(x1 - x0) * F7T[fp]) >> 8);
      WIMG(FXI + 36 + f, (xi << 1) - cx, 12 + y - z, y);
    } }
  for (k = *p++; k && p < e; k--, p += 5) {            /* enemy shots */
    s32 sx = sx15((s32)(((u32)p[0] << 16) | p[1]) - cam), gy = (s16)p[4]; u32 im = BULI + 3;
    if (sx < -48) continue;
    if (sx > 304) continue;
    WSH(sx + 8, gy, 0);
    if ((s16)p[3] > 0) im = BULI + 2;
    WIMG(im, sx, gy - (s16)p[2] + 12, gy);
  }
  for (k = *p++; k && p < e; k--, p += 6) {            /* the agents' shots */
    s32 sx = sx15((s32)(((u32)p[0] << 16) | p[1]) - cam), gy = (s16)p[4], x; u32 im = BULI + 1;
    if (sx < -48) continue;
    if (sx > 304) continue;
    WSH(sx + 8, gy, 0);
    x = sx + (s16)p[5];
    if ((s16)p[3] > 0) { x -= 16; im = BULI; }
    WIMG(im, x, (s16)p[2] + 12, gy);
  }
  for (k = *p++; k && p < e; k--) {                    /* effects */
    u32 w0 = p[0]; s32 x = (s16)p[1], z = p[2] >> 8, y = p[2] & 0xFF, ox = 0, m;
    p += 3;
    if (w0 & 0x8000) { m = dlt_m(p + 1, p[0], x, y, z, ph); if (m) { ox = DOX(p + 1, m); y -= DO(p + 1, 1, m); z -= DO(p + 1, 2, m); } p += 7; }
    WIMG(FXI + (w0 & 0x7FFF), x + x - cx - ox, 12 + y - z, y);
  }
  for (k = *p++; k && p < e; k--) {                    /* pickups */
    u32 w0 = p[0]; s32 x = (s16)p[1], z = (s16)p[2], y = (s16)p[3], ox = 0, m, sx; const u16 *d = p + 4;
    p += 4; if (w0 & 0x8000) p += 7;
    if (y - z < 0) continue;
    sx = x - cb;
    if (sx < -20) continue;
    if (sx >= 128) continue;
    if (w0 & 0x8000) { m = dlt_m(d + 1, d[0], x, y, z, ph); if (m) { ox = DOX(d + 1, m); y -= DO(d + 1, 1, m); z -= DO(d + 1, 2, m); } }
    WIMG(FXI + 64 + (w0 & 0x7FFF), x + x - cx - ox, 12 + y - z, y);
  }
}
/* returns the images and shadows to draw in *pn, *pns; cur: 3 words an image (id, x, y), front first, then 3 a shadow (kind, x, y) */
static HOT void list_build(const volatile u16 *s, u16 *pn, u16 *pns){
  u16 n68 = s[1] & 0xFF, npre = s[1] >> 8, ns68 = s[2], nraw, i; s16 k;
  const volatile u16 *p = s + HDR, *e; u16 *d = cur + HDR;
  *pn = 0; *pns = 0;
  if (npre > n68 || n68 > 120 || ns68 > 40) return;
  nwi = 0; nws = 0;
  for (i = 0; i < ns68; i++, p += 4) WSH(p[0], p[1], p[2]);
  for (i = 0; i < npre; i++, p += 4) { u16 *q = wim[nwi++]; q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; q[3] = p[3]; }
  nraw = p[0];
  if (nraw == 0 || nraw > 512 || HDR + 4 * (ns68 + n68) + nraw > MAXW) return;
  for (i = 0; i < nraw; i++) rawb[i] = p[i];
  p += nraw;
  raw_build(rawb, nraw);
  for (i = npre; i < n68; i++, p += 4) { if (nwi < 132) { u16 *q = wim[nwi++]; q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; q[3] = p[3]; } }
  for (k = 0; k < 32; k++) bhead[k] = 0xFF;
  for (i = 0; i < nwi; i++) {
    u16 b = wim[i][0] >> 11;
    if (b == 0) { b = (u16)(wim[i][3] - 96) >> 2; if (b > 19) b = 19; }
    bnext[i] = bhead[b]; bhead[b] = (u8)i;
  }
  for (k = 31; k >= 0; k--) for (i = bhead[k]; i != 0xFF; i = bnext[i]) { *d++ = wim[i][0] & 0x7FF; *d++ = wim[i][1]; *d++ = wim[i][2]; }
  for (i = 0; i < nws; i++) { *d++ = wsh[i][0]; *d++ = wsh[i][1]; *d++ = wsh[i][2]; }
  *pn = nwi; *pns = nws;
  (void)e;
}
static void wait_fs(u16 fs){ while ((R16(FBCTL) & 1) != fs) ; }

/* the job the master gives the slave (read and written through the cache-through alias; the SH-2 cache writes through, so the
   master's copy of the list in cur is in SDRAM when the job is posted) */
typedef struct { u16 seq, b, n, ns, ysplit, load; } job_t;   /* load: pictures were loaded, the slave's cache is out of date */
static job_t job;
static u16 jdone;
static HOT void snd_service(void); static HOT void snd_draw(void); static HOT void rx_poll(void);
static HOT void draw_items(const u16 *list, u16 b, u16 n, u16 ns, s16 cy0, s16 cy1, u16 cpu){
  const u16 *it = list + HDR + 3 * n;            /* shadows first */
  u16 i;
  for (i = 0; i < ns; i++, it += 3) draw_shadow(b, it[0] & 0x1F, (s16)it[1], (s16)it[2], cy0, cy1, cpu);
  if (cpu) snd_draw();
  it = list + HDR + 3 * n;                       /* then the images, back to front (the list's first image is in front) */
  for (i = 0; i < n; i++) {
    it -= 3; draw_image(b, it[0] & 0xFFF, (s16)it[1], (s16)it[2], cy0, cy1, cpu);
    if (cpu) { snd_draw(); rx_poll(); }   /* the slave keeps the sound and the 68000's next list going */
  }
}
/* The split line: the drawing cost per band of 8 lines, and the line where the master's share is reached. An
   image row costs its visible width plus about 16 pixels (what a row takes besides its pixels). The share (of 256) follows the two
   CPUs' own times in the last frames: the slave also mixes the sound and receives the lists, and how much that slows it changes with
   the voices playing, so with a fixed half the master waited for it for up to half of the drawing time. */
static u32 band[(Y1 - Y0) / 8];
static u16 share = 128, shreal;                  /* the master's part wanted, and what the last split really gave it */
static HOT s16 split_line(const u16 *list, u16 n){
  u16 i, k, nb = (Y1 - Y0) / 8; u32 tot = 0, acc = 0, want;
  const u16 *it = list + HDR;
  for (k = 0; k < nb; k++) band[k] = 0;
  for (i = 0; i < n; i++, it += 3) {
    const u16 *t; const u32 *pp = pic_at(it[0], &t);
    s16 w = t[0], x = (s16)it[1] + (s16)t[2], y0 = (s16)it[2] + (s16)t[3], y1 = y0 + (s16)t[1], y; u32 cw;
    (void)pp;
    if (w <= 0) continue;
    if (x < 0) { w += x; x = 0; }
    if (x + w > XMAX) w = XMAX - x;
    if (w <= 0) continue;
    cw = (u32)w + 16;
    if (y0 < Y0) y0 = Y0;
    if (y1 > Y1) y1 = Y1;
    for (y = y0; y < y1; ) {
      s16 bk = (y - Y0) >> 3, e = Y0 + ((bk + 1) << 3); u32 v; if (e > y1) e = y1;
      v = (u32)(e - y) * cw; band[bk] += v; tot += v; y = e;
    }
  }
  shreal = 0;
  if (tot == 0) return Y0 + ((Y1 - Y0) >> 1);
  want = (tot * share) >> 8;
  for (k = 0; k < nb; k++) {
    if (acc + band[k] >= want) {                 /* inside this band: the line in proportion */
      u32 r = band[k] ? ((want - acc) * 8 + (band[k] >> 1)) / band[k] : 0;
      shreal = (u16)(((acc + ((band[k] * r) >> 3)) << 8) / tot);
      return Y0 + (k << 3) + (s16)r;
    }
    acc += band[k];
  }
  shreal = 256;
  return Y1;
}
/* after a frame: tm, ts = the master's and the slave's own drawing ticks; the share that would have made them equal, a quarter of the way */
static void split_learn(u16 tm, u16 ts){
  u32 a, c; s16 w;
  if (tm + ts < 12 || tm == 0 || ts == 0 || shreal < 16 || shreal > 240) return;   /* too little to measure */
  a = (u32)shreal * ts; c = (u32)(256 - shreal) * tm;
  w = (s16)((a << 8) / (a + c));
  share = (u16)((s16)share + ((w - (s16)share) / 4));
  if (share < 96) share = 96;
  if (share > 200) share = 200;
}

/* ---------------- picture mode for the original's screens ----------------
 * A draw list with 0xFFFF as its image count is a screen list: word 2 = the number of command words that follow the 5 header words,
 * word 3 = fade << 8 | location (for the sound image), then the commands (scene_cmds below), then the sound commands as usual. The
 * master's state is a copy of the IIGS Super Hi-Res memory (32000 pixel bytes, 200 SCB bytes, 16 palettes x 16 words $0RGB
 * little-endian = 32712 bytes in SDRAM); recorded frame records change it (record ops below), in order: the master applies every record
 * from its last one up to the one asked for. A scene's first record (keyframe) is applied to an empty state. The state is drawn as the 32X 256-colour picture: pixel = palette (SCB & 15) * 16
 * + colour, CRAM entry 16 p + c = the IIGS colour with the priority bit (the 68000 turns the Genesis display off meanwhile).
 * SDW(10): u32 step count n, u32 offset of each step, u16 first step of each step's scene. A step is a
 * list of ops (below) that ends with 0; an op names a picture, a sprite or a text of block 14 (the disk data) or changes colours. */
#define ST_LEN 32712
static u8 sstate[ST_LEN] __attribute__((aligned(4)));
static u16 spos = 0xFFFF;
static u8 spal;                                  /* the IIGS palettes in sstate changed: reload the CRAM */
/* block 14: u32 offsets: 0-4 the pictures CS, AP, E, L, T as on the disk (32000 pixel bytes, 200 SCB, palettes at
   32256), 5 the texts (counted from TFMD.bin's start), 6-7 the sprite sets (AP.SPR, T.SPR), 8 the colour gradients, 9 character -> glyph */
#define PCW(i) (((const u32*)(SD + SDW(14)))[i])
#define PICP(i) (SD + SDW(14) + PCW(i))
static u8 sdirty[200];                           /* rows changed since drawn: bit b = buffer b still to draw */
static void sdirt(u16 o, u16 nrow){ u16 y = o / 160; while (nrow-- && y < 200) sdirty[y++] = 3; }
static void sdirt_all(void){ u16 y; for (y = 0; y < 200; y++) sdirty[y] = 3; }
static u16 stgt[256], smask;                     /* the palettes a fade goes to ($01:9E00), the colours that fade ($D6FA) */
static u16 pw(u16 i){ return sstate[32200 + 2 * i] | (sstate[32201 + 2 * i] << 8); }
static void pww(u16 i, u16 v){ sstate[32200 + 2 * i] = (u8)v; sstate[32201 + 2 * i] = (u8)(v >> 8); }
static u16 fstep(u16 v, u16 t){                  /* one step of each part of a colour towards t ($DBCC) */
  u16 m, r = v;
  for (m = 0xF; m < 0x1000; m <<= 4) { u16 a = v & m, b = t & m, one = m & 0x111; if (a < b) r += one; else if (a > b) r -= one; }
  return r;
}
static void glyph8(u16 g, u16 x, u16 y, u16 opq){ /* the 8x8 font (block 13); 254 = the typed pages' cursor; opq: the cell's rest black */
  const u8 *fn = SD + SDW(13) + ((const u32*)(SD + SDW(13)))[1] + ((u32)g << 5);
  u16 r, b;
  for (r = 0; r < 8; r++) {
    u8 *d = sstate + (y + r) * 160 + (x >> 1);
    for (b = 0; b < 4; b++) {
      u8 f = g < 51 ? fn[(r << 2) + b] : (g == 254 && r == 6 && b < 3) ? 0xFF : 0, v = opq ? 0 : d[b];
      if (f & 0xF0) v = (v & 0x0F) | (f & 0xF0);
      if (f & 0x0F) v = (v & 0xF0) | (f & 0x0F);
      d[b] = v;
    }
  }
  sdirt(y * 160, 8);
}
static u16 tinyg(u16 g, u16 x, u16 y);
static u8 slm[256], slv[256]; static u16 slk = 0xFFFF;   /* sprite bytes: what stays of the picture, what is drawn; for which opaque-black colour */
static void spr4(u16 set, u16 f, s16 x, s16 y, u16 c0, u16 c1){   /* x even; lines c0 to c1 only */
  const u8 *e = PICP(6 + set) + 12 * (u32)f;
  u16 w = *(const u16*)e, h = *(const u16*)(e + 2), key = *(const u16*)(e + 4), r;
  const u8 *p = SD + SDW(14) + *(const u32*)(e + 8);
  s16 xb = x >> 1, k0 = xb < 0 ? -xb : 0, k1 = xb + (s16)w > 160 ? 160 - xb : (s16)w, k;
  if (key != slk) { slk = key;
    for (r = 0; r < 256; r++) { u8 a = r & 0xF0, b = r & 15; slm[r] = (a ? 0 : 0xF0) | (b ? 0 : 0x0F); slv[r] = ((a >> 4) == key ? 0 : a) | (b == key ? 0 : b); } }
  for (r = 0; r < h; r++) {
    s16 yy = y + (s16)r;
    if (yy < (s16)c0 || yy >= (s16)c1) continue;
    { const u8 *q = p + (u32)r * w + k0; u8 *d = sstate + yy * 160 + xb + k0;
      for (k = k0; k < k1; k++, d++) { u8 v = *q++; if (v) *d = (*d & slm[v]) | slv[v]; } }
    sdirty[yy] = 3;
  }
}
static void scene_apply(u16 fr){                 /* one step of a script */
  const u8 *p = SD + ((const u32*)(SD + SDW(10)))[1 + fr];
  u16 c0 = 0, c1 = 200, i;
#define B8 (*p++)
#define B16(v) { v = (p[0] << 8) | p[1]; p += 2; }
  for (;;) {
    u8 op = B8;
    if (op == 0) break;
    if (op == 1) {                               /* a picture: pixels and SCB */
      const u32 *q = (const u32*)PICP(B8); u32 *d = (u32*)sstate;
      for (i = 0; i < 8050; i++) *d++ = *q++;
      sdirt_all();
    } else if (op == 2) {                        /* its palettes to fade to */
      const u8 *q = PICP(B8) + 32256;
      for (i = 0; i < 256; i++) stgt[i] = (q[2 * i] | (q[2 * i + 1] << 8)) & 0xFFF;
    } else if (op == 3) { for (i = 0; i < 256; i++) stgt[i] = 0; }
    else if (op == 4) { u16 c = B8, v; B16(v); for (i = c; i < 256; i += 16) stgt[i] = v; }
    else if (op == 5) { u16 c = B8, e = B8; for (i = 0; i < 256; i += 16) stgt[i + c] = stgt[i + e]; }
    else if (op == 6) { B16(smask); }
    else if (op >= 7 && op <= 12) {
      u16 c = 0, v = 0;
      if (op >= 11) c = B8;
      if (op == 11) B16(v);
      for (i = 0; i < 256; i++) {
        u16 on = (smask >> (i & 15)) & 1, o;
        if (op == 7) { if (on) { o = pw(i); { u16 m, r = o; for (m = 0xF; m < 0x1000; m <<= 4) if ((o ^ stgt[i]) & m) r += m & 0x111; pww(i, r); } } }   /* $D926 */
        else if (op == 8) { if (on) pww(i, fstep(pw(i), 0)); }                /* $D981 */
        else if (op == 9) pww(i, fstep(pw(i), stgt[i]));                      /* $DBCC, $D648 */
        else if (op == 10) pww(i, stgt[i]);
        else if ((i & 15) == c) pww(i, op == 11 ? v : stgt[i]);               /* $D9CD, $DA19 */
      }
      spal = 1;
    } else if (op == 13) {                       /* a picture's lines back */
      const u8 *q = PICP(B8); u16 y = B8, n = B8; const u32 *s = (const u32*)(q + y * 160); u32 *d = (u32*)(sstate + y * 160);
      for (i = n * 40; i; i--) *d++ = *s++;
      sdirt(y * 160, n);
    } else if (op == 14 || op == 15) {           /* a text of the disk's list: 8x8 ($8232) or tiny font ($81BB) */
      u16 o, x, y; const u8 *s, *gn = PICP(9);
      B16(o); B16(x); y = B8;
      s = SD + SDW(14) + (PCW(5) + o);
      for (;;) { u16 ch = *s++; if (ch == 0 || ch == 0x8D) break;
        if (op == 14) { glyph8(gn[ch & 127], x, y, 0); x += 8; } else x = tinyg(gn[128 + (ch & 127)], x, y); }
    } else if (op == 16) { u16 s = B8, f = B8, x, y; B16(x); B16(y); spr4(s, f, (s16)x, (s16)y, c0, c1); }
    else if (op == 17) { u16 g = B8, x, y; B16(x); y = B8; glyph8(g, x, y, 1); }
    else if (op == 18) { u32 *d = (u32*)sstate; for (i = 0; i < ST_LEN / 4; i++) *d++ = 0; spal = 1; sdirt_all(); }
    else if (op == 19) { for (i = 0; i < 16; i++) pww(16 + i, i == 15 ? 0xFFF : pw(i)); }   /* the menus' selected line: colour 15 white */
    else if (op == 20) {                         /* $DCEF: palette 0 everywhere, one colour different in each band of lines */
      const u16 *q = (const u16*)(PICP(8) + 68 * (u32)B8); u16 c = q[0], y = q[1], k, n;
      for (i = 16; i < 256; i++) stgt[i] = stgt[i & 15];
      for (i = 0; i < 200; i++) sstate[32000 + i] = 0;
      for (k = 0; k < 16 && q[2 + 2 * k]; k++) { stgt[16 * k + c] = q[3 + 2 * k]; for (n = q[2 + 2 * k]; n && y < 200; n--) sstate[32000 + y++] = (u8)k; }
      sdirt_all();
    } else if (op == 21) { c0 = B8; c1 = B8; }   /* sprites on these lines only */
    else break;
  }
}
/* HQ screen data, SDW(11): u32 offsets of the room state, the glyph masks (16 bytes each, screen byte order) and
   the skyline bytes (IIGS bank 3 from offset [3]), then the six skyline start offsets ($02:F992) */
#define HQW(i) (((const u32*)(SD + SDW(11)))[i])
/* COMM-NET data, SDW(12): u32 offsets of the base screen state, the glyph masks (32 bytes each), bank 3 bytes 0-$CC7 */
#define CNW(i) (((const u32*)(SD + SDW(12)))[i])
/* table data, SDW(13): [1] = u32 offset of the 51 8x8 glyphs (32 bytes); the background is CS.PIC, block 14 */
#define HSW(i) (((const u32*)(SD + SDW(13)))[i])
static u16 ssave;
static u16 st_w(u16 o){ return sstate[o] | (sstate[o + 1] << 8); }
static void st_ww(u16 o, u16 v){ sstate[o] = (u8)v; sstate[o + 1] = (u8)(v >> 8); }
static u16 tinyg(u16 g, u16 x, u16 y){             /* a glyph of the tiny font, colour 15; returns the next x (39 and up = space, 3 px) */
  const u8 *gm = SD + SDW(11) + HQW(1) + ((u32)g << 4); u16 wd = 1, r, q;
  if (g >= 39) return x + 3;
  for (r = 0; r < 4; r++) for (q = 0; q < 8; q++) {
    u16 px = x + q; u8 *d = sstate + (y + r) * 160 + (px >> 1);
    if (!((gm[(r << 2) + (q >> 1)] >> ((q & 1) ? 0 : 4)) & 15)) continue;
    if (q + 2 > wd) wd = q + 2;                  /* the glyph's width: its last column and one more ($02:A80E has the same numbers) */
    if (px >= 320 || y + r >= 200) continue;
    if (px & 1) *d |= 0x0F; else *d |= 0xF0;
  }
  sdirt(y * 160, 4);
  return x + wd;
}
static void scene_cmds(const u16 *c, u16 n){
  u16 i = 0;
  while (i < n) {
    u16 op = c[i++];
    if (op == 1) {                               /* a scene's step (SDW(10)): run every step up to it */
      u16 want = c[i++];
      const u32 *ft = (const u32*)(SD + SDW(10));
      u16 nf = (u16)ft[0];
      const u16 *key = (const u16*)(ft + 1 + nf);
      if (want < nf) {
        if (spos == 0xFFFF || want < spos || key[want] != key[spos]) {   /* a scene starts from an empty state */
          u16 k; for (k = 0; k < ST_LEN; k++) sstate[k] = 0;
          spal = 1;                              /* the new scene's palettes, even all black (a scene skipped with START left its palette) */
          sdirt_all(); smask = 0xFFFF;
          spos = key[want]; scene_apply(spos);
        }
        while (spos < want) { spos++; scene_apply(spos); }
      }
    } else if (op == 2) {                        /* $F75E skyline at a source stride */
      u16 city = c[i++], stride = c[i++], x, j;
      const u8 *sk = SD + SDW(11) + HQW(2);
      u32 src = HQW(4 + city) - HQW(3);
      for (x = 0; x < 0x4240; x += 0xA0) {
        u8 *d = sstate + 0x1A62 + x;
        for (j = 0; j < 37; j++) { d[2 * j] = sk[src + 0x48 - 2 * j]; d[2 * j + 1] = sk[src + 0x49 - 2 * j]; }
        src += stride;
      }
      sdirt(0x1A62, 106);
    } else if (op == 3) {                        /* $F886 monitor clear */
      u16 x, j;
      for (x = 0; x < 0x4240; x += 0xA0) for (j = 0; j < 74; j++) sstate[0x1A62 + x + j] = 0;
      sdirt(0x1A62, 106);
    } else if (op == 4) {                        /* $E233 glyph: byte offset of the line, pixel x, glyph, colour word */
      u16 base = c[i++], px = c[i++], g = c[i++], col = c[i++], r, k;
      const u8 *m = SD + SDW(11) + HQW(1) + ((u32)g << 4);
      u8 cb[4]; cb[0] = (u8)col; cb[1] = (u8)(col >> 8); cb[2] = cb[0]; cb[3] = cb[1];
      for (r = 0; r < 4; r++) {
        u32 v = ((u32)m[4*r] << 24) | ((u32)m[4*r+1] << 16) | ((u32)m[4*r+2] << 8) | m[4*r+3];
        u8 *d = sstate + base + (px >> 1) + r * 0xA0;
        if (px & 1) v >>= 4;
        for (k = 0; k < 4; k++) { u8 mk = (u8)(v >> (24 - 8 * k)); d[k] = (d[k] & ~mk) | (cb[k] & mk); }
      }
      sdirt(base + (px >> 1), 4);
    } else if (op == 5) {                        /* $F933 cursor on: keep the word, then and/or */
      u16 o = c[i++], an = c[i++], orr = c[i++];
      ssave = st_w(o); st_ww(o, (ssave & an) | orr); sdirt(o, 1);
    } else if (op == 6) {                        /* $F963 cursor off */
      { u16 o = c[i++]; st_ww(o, ssave); sdirt(o, 1); }
    } else if (op == 7) {                        /* word and/or ($F664 map markers) */
      u16 o = c[i++], an = c[i++], orr = c[i++];
      st_ww(o, (st_w(o) & an) | orr); sdirt(o, 1);
    } else if (op == 8) {                        /* a room's screen: 0 HQ, 1 COMM-NET */
      u16 room = c[i++], k;
      const u8 *r = room ? SD + SDW(12) + CNW(0) : SD + SDW(11) + HQW(0);
      for (k = 0; k < ST_LEN; k++) sstate[k] = r[k];
      spos = 0xFFFF; sdirt_all(); spal = 1;
    } else if (op == 9) {                        /* COMM-NET bank 3 blit, words reversed ($FC80, $FCBC) */
      u16 dst = c[i++], src = c[i++], words = c[i++], rows = c[i++], ss = c[i++], r, j;
      const u8 *b3 = SD + SDW(12) + CNW(2);
      for (r = 0; r < rows; r++) for (j = 0; j < words; j++) {
        u16 a = dst + r * 0xA0 + 2 * (words - 1 - j), b = src + r * ss + 2 * j;
        sstate[a] = b3[b]; sstate[a + 1] = b3[b + 1];
      }
      sdirt(dst, rows);
    } else if (op == 10) {                       /* COMM-NET glyph ($DEFA): 8 rows x 4 bytes at a byte offset */
      u16 x = c[i++], g = c[i++], col = c[i++], r, k;
      const u8 *m = SD + SDW(12) + CNW(1) + ((u32)g << 5);
      u8 cb[4]; cb[0] = (u8)col; cb[1] = (u8)(col >> 8); cb[2] = cb[0]; cb[3] = cb[1];
      for (r = 0; r < 8; r++) { u8 *d = sstate + x + r * 0xA0; for (k = 0; k < 4; k++) { u8 mk = m[4 * r + k]; d[k] = (d[k] & ~mk) | (cb[k] & mk); } }
      sdirt(x, 8);
    } else if (op == 11) {                       /* clear an area ($FD0D): offset, bytes, rows */
      u16 x = c[i++], n = c[i++], rows = c[i++], r, k;
      for (r = 0; r < rows; r++) for (k = 0; k < n; k++) sstate[x + r * 0xA0 + k] = 0;
      sdirt(x, rows);
    } else if (op == 12) {                       /* 8x8 text over the table background: x px (even), line, n, then
                                                    n glyph bytes, 2 a word, high byte first; 0xFF = background only */
      u16 x = c[i++], y = c[i++], n = c[i++], k, r, b;
      const u8 *bg = PICP(0), *fn = SD + SDW(13) + HSW(1);
      for (k = 0; k < n; k++) {
        u16 w = c[i + (k >> 1)], g = (k & 1) ? (w & 0xFF) : (w >> 8);
        u16 o0 = y * 160 + (x >> 1) + (k << 2);
        if (o0 + 7 * 160 + 3 >= 32000) continue;
        for (r = 0; r < 8; r++) {
          u16 o = o0 + r * 160;
          for (b = 0; b < 4; b++) {
            u8 v = bg[o + b];
            if (g < 51) { u8 f = fn[(g << 5) + (r << 2) + b];
              if (f & 0xF0) v = (v & 0x0F) | (f & 0xF0);
              if (f & 0x0F) v = (v & 0xF0) | (f & 0x0F); }
            sstate[o + b] = v;
          }
        }
      }
      i += (n + 1) >> 1;
      sdirt(y * 160, 8);
    } else if (op == 13) {                       /* table background rows back: first line, lines */
      u16 y = c[i++], n = c[i++], k;
      const u8 *bg = PICP(0);
      if (y + n > 200) n = 200 - y;
      for (k = 0; k < n * 160; k++) sstate[y * 160 + k] = bg[y * 160 + k];
      sdirt(y * 160, n);
    } else if (op == 14) {                       /* a line in the tiny font (the HQ monitor's and the copyright line's, 4 lines high), colour 15:
                                                    x px, line, n, then n glyph numbers, 2 a word, high byte first; 0xFF = space, 3 px */
      u16 x = c[i++], y = c[i++], n = c[i++], k;
      for (k = 0; k < n; k++) { u16 w = c[i + (k >> 1)]; x = tinyg((k & 1) ? (w & 0xFF) : (w >> 8), x, y); }
      i += (n + 1) >> 1;
    } else break;
  }
}
static u8 sfull = 3; static u16 sfade = 0xFFFF;                                 /* buffers still to draw whole (border lines too) after entering picture mode */
static void scene_draw(u16 b){
  u16 y, k; u8 bit = (u8)(1 << b);
  const u8 *px = sstate, *scb = sstate + 32000;
  for (y = 0; y < 224; y++) {
    volatile u16 *d = FB + LINE(y);
    if (y < 12 || y >= 212) { if (sfull & bit) for (k = 0; k < 160; k++) d[k] = 0; continue; }
    if (!(sfull & bit) && !(sdirty[y - 12] & bit)) continue;
    sdirty[y - 12] &= ~bit;
    { u16 hi = (u16)((scb[y - 12] & 15) << 4); hi = (hi << 8) | hi;
      const u8 *s = px + (y - 12) * 160;
      for (k = 0; k < 160; k++) { u8 v = s[k]; d[k] = hi | ((u16)(v >> 4) << 8) | (v & 15); } }
  }
  sfull &= ~bit;
  nrects[b] = 1; rects[b][0].x0 = 0; rects[b][0].x1 = 320; rects[b][0].y0 = 0; rects[b][0].y1 = 224;
}
static void scene_pal(u16 fade){
  const u8 *pl = sstate + 32200; u16 i;
  const u8 *f = SD + SDW(4) + ((u32)(fade > 8 ? 8 : fade) << 5);
  for (i = 0; i < 256; i++) {
    u16 w = pl[2 * i] | (pl[2 * i + 1] << 8);
    u16 r = c5[(w >> 8) & 15], g = c5[(w >> 4) & 15], bl = c5[w & 15];
    pal[i] = 0x8000 | ((u16)f[bl] << 10) | ((u16)f[g] << 5) | f[r];
  }
}

/* location table SDW(3): per location 256 palette words (32X colours, IIGS 4-bit channels scaled) then 224 gradient indices;
   fade table SDW(4): 9 steps x 32 bytes (5-bit channel -> faded channel), step 0 = no fade */
#define LOCSZ (512 + 224)
static void make_pal(u16 loc, u16 fade){
  const u16 *p = (const u16*)(SD + SDW(3) + (u32)loc * LOCSZ);
  const u8 *f = SD + SDW(4) + ((u32)fade << 5);
  u16 i;
  if (fade == 15) {                              /* explosion flash ($02:DAA2): white, IIGS colour 0 (entry 0x1D) and 0/1 stay */
    for (i = 0; i < 256; i++) pal[i] = (i < 2 || i == 0x1D) ? p[i] : ((p[i] & 0x8000) | 0x7FFF);
    return;
  }
  for (i = 0; i < 256; i++) {
    u16 c = p[i];
    pal[i] = (c & 0x8000) | ((u16)f[(c >> 10) & 31] << 10) | ((u16)f[(c >> 5) & 31] << 5) | f[c & 31];
  }
}
static void load_cram(void){                     /* in the vertical blank */
  u16 i;
  while (!(R16(FBCTL) & 0x8000)) ;
  for (i = 0; i < 256; i++) CRAM[i] = pal[i];
  ST[11]++;
}

/* the waits run from SDRAM: nothing touches the cartridge while the 68000 has it for the battery RAM */
static HOT u32 wait_list(u16 lastid){ u32 lt; for (;;) { lt = R32(CT(&latest)); if (lt && (u16)(lt >> 16) != lastid) return lt; spin(); } }
int m_main(void){
  u16 fs; u16 i; u16 y; u16 lastid = 0;
  u16 curloc = 0xFFFF, curfade = 0xFFFF;
  while (!(R16(INTMSK) & 0x8000)) ;              /* FM: the 68000 handed the 32X VDP to the SH-2s */
  R16(VDPMODE) = 0;
  for (i = 0; i < 256; i++) { pal[i] = 0; CRAM[i] = 0; }
  for (i = 0; i < 224; i++) grad[i] = 1;
  R16(WTCSR) = 0xA500 | 0x20 | 6;
  for (i = 0; i < 16; i++) ST[i] = 0;
  for (i = 18; i < 27; i++) ST[i] = 0;
  fs = R16(FBCTL) & 1;
  for (i = 0; i < 2; i++) {
    for (y = 0; y < 256; y++) FB[y] = LINE(y < 224 ? y : 223);
    for (y = 0; y < 224; y++) fill_line(y, 0, 160);
    while (R16(FBCTL) & 2) ;
    nrects[fs ^ 1] = 0;
    R16(FBCTL) = fs ^ 1; fs ^= 1;
    wait_fs(fs);
  }
  R16(VDPMODE) = 1;                              /* 256 colours, 224 lines, PRI = 0 */
  for (;;) {
    u32 lt; u16 b, n, ns, id, lf, m_len; u8 t0, t1, np;
    /* in play, the hidden buffer is erased as soon as the last swap has happened, before the next list is there */
    if (curloc != 0xFFFF && nrects[fs ^ 1]) { u8 e0; wait_fs(fs); e0 = wdt(); erase(fs ^ 1); e0 = (u8)(wdt() - e0); ST[21] += e0; if (e0 > ST[22]) ST[22] = e0; }
    lt = wait_list(lastid); id = lt >> 16;       /* spin (in wait_list): PicoDrive puts an SH-2 to sleep that
                                                    reads one SDRAM word again and again within 20 cycles, and once missed the write that should
                                                    wake it: the game stood still */
    if (id != (u16)(lastid + 1) && lastid) ST[5]++;
    lastid = id;
    {
      const volatile u16 *s = (const volatile u16*)CT(lists[(lt & 0xFFFF) - 1]);
      u16 m;
      n = s[1]; ns = s[2];
      if (n == 0xFFFF) { m = HDR + ns; if (m > MAXW) m = HDR; for (i = 0; i < m; i++) cur[i] = s[i]; }
      else {
        for (i = 0; i < HDR; i++) cur[i] = s[i];
        list_build(s, &n, &ns);
        cur[1] = n; cur[2] = ns;                 /* what is drawn */
        pic_need(cur + HDR, n);
        m = HDR + 3 * (n + ns);
      }
      m_len = m;
    }
    ST[4]++;
    lf = cur[3];
    if (n == 0xFFFF) {                           /* a screen list (picture mode) */
      if (curloc != 0xFFFF) { sfull = 3; sfade = 0xFFFF; }   /* entering picture mode: both buffers whole, the palette */
      scene_cmds(cur + HDR, (u16)(m_len - HDR));
      wait_fs(fs);
      b = fs ^ 1;
      { u8 np = 0;
        if ((lf >> 8) != sfade || (sfull & (1 << b)) || spal) { sfade = lf >> 8; spal = 0; scene_pal(sfade); np = 1; }
        scene_draw(b);
        curloc = 0xFFFF;                         /* back in play: both buffers repainted, palette reloaded */
        FB[251] = id;
        while (R16(FBCTL) & 0x8000) ;
        R16(COMM2) = id;
        R16(FBCTL) = b;
        if (np) load_cram();                     /* in the blank of the swap: the new colours with the new picture */
      }
      fs = b;
      continue;
    }
    if ((lf & 0xFF) != curloc) {                 /* new location: its gradient; both buffers repainted whole */
      const u8 *g = SD + SDW(3) + (u32)(lf & 0xFF) * LOCSZ + 512;
      curloc = lf & 0xFF;
      if (curloc >= (u16)SDW(7)) curloc = 0;
      g = SD + SDW(3) + (u32)curloc * LOCSZ + 512;
      for (i = 0; i < 224; i++) grad[i] = g[i];
      for (i = 0; i < 2; i++) { nrects[i] = 1; rects[i][0].x0 = 0; rects[i][0].x1 = 320; rects[i][0].y0 = 0; rects[i][0].y1 = 224; }
      curfade = 0xFFFF;
    }
    t0 = wdt();
    wait_fs(fs);
    t1 = wdt(); ST[8] = (u8)(t1 - t0);
    b = fs ^ 1;
    t0 = wdt(); pixc[0] = 0;
    np = 0;
    if ((lf >> 8) != curfade) { curfade = lf >> 8; if (curfade > 8 && curfade != 15) curfade = 8; make_pal(curloc, curfade); np = 1; }   /* loaded in the swap's blank */
    if (nrects[b]) erase(b);                     /* a new location, or back from a screen: the whole buffer */
    { volatile job_t *j = (volatile job_t*)CT(&job); s16 ys = split_line(cur, n); u16 sq = j->seq + 1; u8 w0;
      if (sq == 0) sq = 1;
      j->b = b; j->n = n; j->ns = ns; j->ysplit = (u16)ys; j->load = pload; j->seq = sq;   /* seq last: the slave starts on it */
      u8 d0 = wdt(); draw_items(cur, b, n, ns, Y0, ys, 0);
      w0 = wdt(); d0 = (u8)(w0 - d0); ST[23] += d0;
      while (R16(CT(&jdone)) != sq) spin();      /* the slave's lines */
      ST[19] = (u8)(wdt() - w0); ST[24] += ST[19]; ST[20] = (u16)ys;
      split_learn(d0, (u16)ST[18]); ST[26] = share; }
    FB[250] = cur[4]; FB[251] = id;              /* camera and id of the frame in this buffer (unused line table words) */
    t1 = wdt();
    { u32 dt = (u8)(t1 - t0); ST[1] = dt; if (dt > ST[2]) ST[2] = dt; ST[3] += dt; ST[0]++; ST[6] = n + ns; ST[7] = pixc[0]; if (dt > 60) ST[12]++;
      R16(0x2000402A) = (u16)dt; }               /* COMM10: the draw time, for the 68000's latency rule */
    while (R16(FBCTL) & 0x8000) ;                /* outside the blank */
    R16(COMM2) = id;
    R16(FBCTL) = b;
    if (np) load_cram();
    fs = b;
  }
  return 0;
}

/* ---------------- sound: the original's Ensoniq DOC, 8 voices, on the 32X PWM, mixed by the slave ----------------
 * The game plays a sound by writing a 6-byte descriptor to the first halted voice ($02:90AC): page ($80+v), frequency ($00+v,
 * high byte $20+v = 0), table ($C0+v), volume ($40+v), control ($A0+v: first 3 = halt, then the descriptor's value, which restarts the
 * voice at accumulator 0). $8F47 halts a voice, $8F5C sets its volume, $8F6C its frequency. The DOC steps every
 * voice 81353 times a second (894886 Hz / (9 voices + 2)): acc += freq; byte = RAM[(page << 8 & wave mask) + (acc >> shift & size
 * mask)], shift = 9 + resolution - size; a 0 byte halts the voice; at the end of the table a one-shot voice (control mode 1) halts and a
 * free-running one (mode 0) wraps. Output = sum of (byte - 128) * volume. Here the same at the PWM rate (22000 Hz): acc carries 6 more
 * fraction bits and steps by freq * 81353 * 64 / 22000 per output sample (nearest sample, as the DOC itself). The game's tables all
 * have shift 9 (table registers $12/$1B/$24/$2D), so acc stays far below 2^32.
 * Data: SDW(9) = the distinct 64 KB sound RAM images as a page pool (the slave
 * builds the current one in SDRAM, doc_build), SDW(8) = image number per location.
 * Commands come at the end of each draw list (after the shadows): count, then 4 words each: op << 8 | voice, a, b, c.
 *   op 1 play: a = page << 8 | control, b = frequency, c = table << 8 | volume;  op 2 halt;  op 3 volume a;  op 4 frequency a;
 *   op 5 halt all. The slave answers in COMM6 (voices running, bit per voice) and COMM8 (id of the last list whose commands it took). */
#define PWM_CYCLE 1047                           /* 23.01136 MHz / 1046 = 22000 Hz */
#define KSTEP 237                                /* 81353.3 * 64 / 22000, rounded: 9 oscillators on ($8EF2 A = 8: gameplay, title) */
#define KSTEP3 521                               /* 894886 / 5 * 64 / 22000: 3 oscillators ($8EF2 A = 2: HQ, COMM-NET, arrival) */
static u16 kstep = KSTEP;
#define HALF 128                                 /* samples per DMA half buffer (5.8 ms) */
#define SAR1    0xFFFFFF90
#define DAR1    0xFFFFFF94
#define TCR1    0xFFFFFF98
#define CHCR1   0xFFFFFF9C
#define DRCR1   0xFFFFFE72
typedef struct { u32 acc, inc, end; const u8 *base; u16 mask, vol; u8 on, oneshot; s16 k; } voice;
static voice vc[8];
static const u8 *docimg;
static HOT void snd_service(void);
static u8 docbuf[65536] __attribute__((aligned(16)));   /* the current sound RAM image, built from the page pool */
static void doc_build(u16 img){                  /* SDW(9): u32 images, u32 pool offset, 256 u16 page numbers per image, the pool */
  const u8 *blk = SD + SDW(9);
  const u16 *tab = (const u16*)(blk + 8) + ((u32)img << 8);
  const u8 *pool = blk + ((const u32*)blk)[1];
  u16 p, k;
  if (img >= (u16)((const u32*)blk)[0]) img = 0;
  for (p = 0; p < 256; p++) {
    u32 *d = (u32*)(docbuf + ((u32)p << 8)); u16 id = tab[p];
    if (id == 0xFFFF) { for (k = 0; k < 64; k++) d[k] = 0x80808080; }
    else { const u32 *sp = (const u32*)(pool + ((u32)id << 8)); for (k = 0; k < 64; k++) d[k] = sp[k]; }
    if ((p & 15) == 15) snd_service();           /* keep the PWM half buffers going */
  }
  docimg = docbuf;
}
static u16 snd_loc = 0xFFFF;
/* The sound is mixed ahead: a ring of NH buffers, filled while the slave has nothing to draw (the 68000's part of the frame). While it
   draws it only starts the next buffer in time, and mixes only if that one is not full yet. A new sound is heard up
   to three buffers (17 ms) after its command. */
#define NH 4
static u16 abuf[NH][HALF] __attribute__((aligned(16)));
static u16 afill[NH];                            /* samples mixed into each buffer */
static u16 amix;                                 /* the buffer being mixed (never the playing one) */
static u16 aplay;                                /* the buffer the DMA is playing */
#define BLK 16
static s32 mixbuf[BLK];
static HOT void mix_block(u16 *dst){                 /* BLK output samples; voice by voice, state in registers */
  u16 i, v;
  for (i = 0; i < BLK; i++) mixbuf[i] = 0;
  for (v = 0; v < 8; v++) {
    voice *o = &vc[v];
    u32 acc, inc, end; const u8 *base; u16 mask; s32 vol; u8 one;
    if (!o->on) continue;
    acc = o->acc; inc = o->inc; end = o->end; base = o->base; mask = o->mask; vol = o->vol; one = o->oneshot;
    for (i = 0; i < BLK; i++) {
      u32 a = acc >> 16; u8 b;
      acc += inc;
      b = base[a & mask];
      if (b == 0) { o->on = 0; break; }
      mixbuf[i] += ((s32)b - 128) * vol;
      if (a >= end) {                            /* end of the table */
        if (one) { o->on = 0; break; }
        acc -= (end + 1) << 16;
      }
    }
    o->acc = acc;
  }
  for (i = 0; i < BLK; i++) {
    s32 m = (s16)((u32)(mixbuf[i] << 9) >> 16) + PWM_CYCLE / 2;   /* / 128; no variable shifts here: the compiler's helpers for them are in the cartridge */
    if (m < 1) m = 1;
    if (m > PWM_CYCLE - 2) m = PWM_CYCLE - 2;
    dst[i] = (u16)m;
  }
  { u16 m = 0, q = 1; for (v = 0; v < 8; v++, q += q) if (vc[v].on) m |= q; R16(COMM6) = m; }
}

/* PWM output by DMA: with RTP set in the PWM control register, every sample period raises DREQ1 and DMA channel 1
   moves one word from the playing half buffer to the PWM mono register; the slave mixes the others. When one ends (TE), the
   slave starts the next, which it keeps mixed ahead; the PWM FIFO (3 samples) covers the switch. */
static HOT void dma_half(u16 h){
  R32(CHCR1) = 0;
  R32(SAR1) = CT(abuf[h]);
  R32(DAR1) = PWMMONO;
  R32(TCR1) = HALF;
  R8(DRCR1) = 0;
  R32(CHCR1) = 0x14E1;                           /* dest fixed, source +, word, DREQ edge high, cycle steal, dual address, on */
  aplay = h;
}
/* a short counted delay for every wait loop: some emulators stop an SH-2 that reads the same register again and again. */
static HOT void spin(void){ u16 j; for (j = 0; j < 12; j++) __asm__ volatile ("nop"); }
static HOT void snd_next(void){
  if (R32(CHCR1) & 2) {                          /* the playing buffer is done */
    u16 o = (aplay + 1) & (NH - 1);
    if (afill[o] == HALF) { afill[aplay] = 0; dma_half(o); ST[15] += HALF; }
    else ST[17]++;                               /* the next one is not ready: late */
  }
}
static HOT void snd_mix(void){                   /* one block into the ring, if there is room */
  if (afill[amix] == HALF) { u16 h = (amix + 1) & (NH - 1); if (h == aplay) return; amix = h; }
  mix_block(abuf[amix] + afill[amix]); afill[amix] += BLK;
}
static HOT void snd_service(void){ snd_next(); snd_mix(); }   /* called from every wait loop of the slave */
static HOT void snd_draw(void){                  /* between the images it draws */
  snd_next();
  if (afill[(aplay + 1) & (NH - 1)] < HALF) snd_mix();
}

static void voice_freq(voice *o, u16 freq){     /* the table index is the upper word of acc: the step moved there by the voice's shift */
  u32 q = (u32)freq * kstep; o->inc = o->k >= 0 ? q << o->k : q >> -o->k;
}
static void voice_start(u16 v, u16 page, u16 ctl, u16 freq, u16 tbl, u16 vol){
  voice *o = &vc[v];
  u16 size = (tbl >> 3) & 7, res = tbl & 7;
  static const u32 wmask[8] = {0x1FF00, 0x1FE00, 0x1FC00, 0x1F800, 0x1F000, 0x1E000, 0x1C000, 0x18000};
  o->on = 0;
  if (ctl & 1) return;                           /* halted */
  o->base = docimg + (((u32)page << 8) & wmask[size] & 0xFFFF);
  o->mask = (u16)((256u << size) - 1); o->end = (256u << size) - 1;
  o->k = 16 - (6 + 9 + res - size); voice_freq(o, freq);
  o->vol = vol; o->oneshot = ((ctl >> 1) & 3) == 1; o->acc = 0;
  o->on = 1; ST[14]++;
}

static void snd_list(const volatile u16 *s, u16 nwords){   /* the sound commands of a received list */
  u16 n = s[1], ns = s[2], lf = s[3] & 0xFF, p, cnt, i;
  if (lf != snd_loc) {                           /* new location: its sound RAM image; all voices stop */
    u16 img;
    snd_loc = lf;
    if (lf == 0xFE) lf = (u16)SDW(7);            /* the HQ screen's sound RAM (map entry after the locations') */
    else if (lf == 0xFD) lf = (u16)SDW(7) + 1;   /* COMM-NET's */
    else if (lf >= 0xF0 && lf <= 0xF4) lf = (u16)SDW(7) + 2 + (lf - 0xF0);   /* the arrival's, per city */
    else if (lf == 0xEF) lf = (u16)SDW(7) + 7;   /* the title scene's */
    else if (lf >= (u16)SDW(7)) lf = 0;
    img = SD[SDW(8) + lf];
    kstep = KSTEP;                               /* the DOC's rate: HQ, COMM-NET and the arrival run 3 oscillators ($F51C, $F9EA, $FDAF) */
    if (snd_loc == 0xFE || snd_loc == 0xFD) kstep = KSTEP3;
    if (snd_loc >= 0xF0) { if (snd_loc <= 0xF4) kstep = KSTEP3; }
    for (i = 0; i < 8; i++) vc[i].on = 0;
    doc_build(img);
  }
  if (n == 0xFFFF) p = HDR + ns;                 /* a screen list: its commands, then the sound */
  else {                                         /* a play list: the 68000's items and its raw block (list_build), then the sound */
    u16 o = HDR + 4 * (ns + (n >> 8));
    if (o >= nwords) return;
    p = HDR + 4 * ((n & 0xFF) + ns) + s[o];
  }
  if (p >= nwords) return;
  cnt = s[p++];
  if (cnt > 16 || p + 4 * cnt > nwords) return;
  for (i = 0; i < cnt; i++, p += 4) {
    u16 op = s[p] >> 8, v = s[p] & 7, a = s[p + 1], b = s[p + 2], c = s[p + 3];
    ST[13]++;
    if (op == 1) voice_start(v, a >> 8, a & 0xFF, b, c >> 8, c & 0xFF);
    else if (op == 2) vc[v].on = 0;
    else if (op == 3) vc[v].vol = a & 0x1FF;       /* up to 511: the port's louder arrival voice */
    else if (op == 4) voice_freq(&vc[v], a);
    else if (op == 5) { u16 j; for (j = 0; j < 8; j++) vc[j].on = 0; }
    else ST[16]++;                               /* unknown command */
  }
}

/* slave: the receiver (the 68000's side and the register use: draw.c) and the sound mixer */
static u16 rxk, rxn, rxs, rxw;                   /* buffer, words, state (0 idle, 1 DMA running, 2 done, 3 given up, 4 failed), polls */
static u16 crd(u32 a){ u16 v, w = R16(a); do { v = w; w = R16(a); } while (v != w); return v; }   /* a read during the other side's write gives anything */
static void rx_off(void){ R16(0x2000402C) = R32(TCR0); (void)R32(CHCR0); R32(CHCR0) = 0x44E0; }   /* COMM12: words left; read, then write: clears the end flag */
static void rx_done(void){                       /* a whole list is in the buffer */
  R32(CT(&latest)) = ((u32)R16(CT(&lists[rxk][0])) << 16) | (rxk + 1);
  ST[9]++;
  snd_list((const volatile u16*)CT(lists[rxk]), rxn);
  R16(COMM8) = R16(CT(&lists[rxk][0]));
  rxk ^= 1;
  rxs = 2;
}
static HOT void rx_poll(void){                       /* the receiver as a poll step (called while the slave draws too) */
  u16 c = crd(COMM0);
  if (rxs == 0) {
    if (c == 0xF000) { rxs = 3; R16(COMM14) = 0xFFFC; return; }
    if (c < 0x1000 || c >= 0x2000) return;
    rxn = c & 0xFFF; if (rxn > MAXW) rxn = MAXW;
    rxw = 0;
    rx_off();
    R32(SAR0) = 0x20004012;
    R32(DAR0) = CT(lists[rxk]);
    R32(TCR0) = rxn;
    R8(DRCR0) = 0;
    R32(CHCR0) = 0x44E1;
    R16(COMM14) = 0xFFFF;
    rxs = 1;
    return;
  }
  if (c == 0xF000 && rxs != 3) { rx_off(); rxs = 3; R16(COMM14) = 0xFFFC; return; }
  if (rxs == 1) {
    if (!(R32(CHCR0) & 2)) {                     /* everything is written, but the DMA has not taken it all: it stopped near the end */
      if (c == 0 && ++rxw > 500) { rx_off(); rxs = 4; R16(COMM14) = 0xFFFE; }
      return; }
    rx_off();
    rx_done();
    c = crd(COMM0);
  }
  if ((rxs == 2 || rxs == 3) && c == 0) { rxs = 0; R16(COMM14) = 0; }
}
static u16 jlast;
static HOT void job_poll(void){
  volatile job_t *j = (volatile job_t*)CT(&job);
  u16 sq = j->seq; u8 t0;
  if (sq == jlast) return;
  jlast = sq;
  t0 = wdt(); pixc[1] = 0;
  if (j->load) { R8(CCR) = 0; R8(CCR) = 0x11; }   /* off, then on and emptied */
  draw_items((const u16*)CT(cur), j->b, j->n, j->ns, (s16)j->ysplit, Y1, 1);
  ST[18] = (u8)(wdt() - t0); ST[25] += ST[18];
  R16(CT(&jdone)) = sq;
}

static HOT void s_loop(void){ for (;;) { snd_service(); spin(); rx_poll(); job_poll(); } }
void s_main(void){
  u16 i;
  R16(COMM14) = 0;
  R32(DMAOR) = 1;
  for (i = 0; i < 8; i++) vc[i].on = 0;
  ST[16] = 0; ST[17] = 0;
  { u16 h; for (h = 0; h < NH; h++) { for (i = 0; i < HALF; i++) abuf[h][i] = PWM_CYCLE / 2; afill[h] = HALF; } amix = NH - 1; }
  R16(PWMCYC) = PWM_CYCLE;
  R16(PWMCTL) = 0x0185;                          /* L and R on, DREQ1 every sample (TM 1, RTP) */
  dma_half(0);
  doc_build(SD[SDW(8)]);
  R16(COMM6) = 0; R16(COMM8) = 0;
  R16(0x2000402C) = 0x5244;                     /* COMM12 'RD': start-up cartridge reads done (the 68000's save waits for it) */
  R16(WTCSR) = 0xA500 | 0x20 | 6;                /* the slave's own watchdog as a timer (draw time stats) */
  rxk = 0; rxs = 0; jlast = R16(CT(&job.seq));
  s_loop();
}
