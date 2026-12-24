
/* ---------------- the 32X draw list ----------------
 * build_frame() works out the figures' positions and sends one item per figure to the SH-2s:
 * (image id, x, y); the image's own offset (its sprite pieces' top left) is in the SH-2 table. The order is the original's
 * sprite queue (below).
 * Image ids: player pose pid at PLI + pid, enemy frame fid (type index * 40 + frame) at ENI + fid, effect /
 * object / pickup / arrow frame f at FXI + f, bullets at BULI: + 0 player shot moving right, + 1 moving left, + 2 / + 3 the same
 * for enemy shots. Shadows: reference x, ground y, $10 + kind or < $10 for a bullet (sh_push). The list is sent at the start of the
 * next pass or at the end of the frame's logic (dl_flush); the V-int applies the frame's level scroll, columns, HUD and doors in the blank in which the 32X shows the frame (COMM2 = its id). */
#define PLI   0
#define PTI   1840         /* the player thrown, frames 28-33 */
#define TXI   1846         /* the pause box and its texts (save.c) */
static void ps_draw(void);
#define ENI   100
#define FXI   1600
#define BULI  1700
#define DL    0xFF6000      /* the lists' buffer: a screen's list starts here, a play list inside it (DLS) */
#define DLMAX 120           /* images at most */
#define N_ID  0xFF0D10      /* id of the frame waiting to be shown */
#define LATE32 0xFF0D12     /* V-ints with a ready frame the 32X had not shown yet */
#define COMM2_ 0xA15122
#define COMM14_ 0xA1512E
#define DREQLEN 0xA15110
#define DREQCTL 0xA15107
extern void fifo_words(const u16 *p, u32 n);
/* The list is built in its final place, nothing is copied or sorted on the 68000: 4 words an item, the images upward
   from DLB (image id, x, y, ground line) in the order they are added, the shadows downward from it (x, ground line, kind + $10 or a
   bullet's < $10, unused), the 5 header words just before the last shadow. Only the agents, the helicopter, the
   arrow and the pause box are items made here; everything else goes as a raw block among the images, at its place in the adding
   order, and the master SH-2 makes its items and puts all images in depth order (sh2/main.c list_build). */
#define DLB   (DL + 10 + 40 * 8)          /* at most 40 shadows below, 120 images (+ 6 in front of all) above */
#define DLIE  (DLB + 0x900)             /* the images' area also holds the raw block */
#define DLSE  (DL + 10)
#define DIP   0xFF6B80      /* 32 bits: the next image */
#define DSP   0xFF6B84      /* 32 bits: the last shadow */
#define DLS   0xFF6B88      /* 32 bits: where the held list starts */
#define FLASHF 0xFF0D74
#define FLASHV 0xFF0D76
#define FLASHS 0xFF0D78
#define FPAL   0xFF5E00
#define DLA   0xFF0D16      /* images in front of all so far (the exit arrow, the pause box) */
/* Frames in flight (the 68000 builds frame N + 1 while the SH-2s draw frame N): READY counts them (0-2); each has a slot with what the
   V-int must apply when the 32X shows it: id, level scroll, columns to load (count, 2 columns), camera. */
#define PQ    0xFF0D20      /* 2 slots x 8 words */
#define PQH   0xFF0D1C      /* oldest slot */
#define PQS(i, w) V16(PQ + ((i) << 4) + 2*(w))

/* Depth order as the original's sprite queue ($02:6F55 add, $6F92 draw): every figure goes into one of 20 buckets by its ground line
   y, bucket = (y - 96) / 4 (unsigned, so lines above 96 land in the last bucket), at most 19; buckets are drawn from 0 (far) to 19
   (near), and inside a bucket in the order the figures were added: the player ($4686), the enemies (slots 7..0, $4F8B), the objects
   ($5ACD, slots from the top), the effects ($5FEB) and the pickups ($5E9D), each from the highest slot down. The master SH-2 sorts
   (sh2/main.c list_build): bucket 19 first, inside a bucket the newest first, which is front-first. What is drawn in front of all has
   31 - its number in bits 11-15 of the image id: buckets above every ground line's, the first one added nearest. */
static void dl_img(u16 im, short x, short y, short gy){
  u16 *p = (u16*)V32(DIP);
  if ((u32)p >= DLIE) return;
  p[0] = im; p[1] = (u16)x; p[2] = (u16)y; p[3] = (u16)gy;
  V32(DIP) = (u32)(p + 4);
}
static void dl_top(u16 im, short x, short y){                /* in front of every figure; the first one in front of the next */
  u16 o = V16(DLA), *p = (u16*)V32(DIP);
  p[0] = im | ((31 - o) << 11); p[1] = (u16)x; p[2] = (u16)y; p[3] = 0;
  V32(DIP) = (u32)(p + 4); V16(DLA) = o + 1;
}
static void sh_push(short cx, short gy, u16 var){            /* a shadow (as the Genesis list: reference x, ground line, $10 + kind; < $10 a bullet's) */
  u16 *p = (u16*)V32(DSP);
  if ((u32)p <= DLSE) return;
  p -= 4; p[0] = (u16)cx; p[1] = (u16)gy; p[2] = var;
  V32(DSP) = (u32)p;
}





static void dl_arrow(long cam){                             /* as le_arrow: $3FF8, 2 calls of every 4, top line 60 */
  if (V16(LEST) != 2) return;
  if ((V16(LEARR) & 2) == 0) return;
  short ex = (short)LW(19), cb = (short)(cam >> 16), sx = ex - cb, x, f;
  if ((short)LW(18) >= 0) { if (sx >= -32) { if (sx < 128) { x = 2*sx + 6; f = 75; goto draw; } } }
  if (cb + 64 < ex) { x = 232; f = 73; } else { x = 2; f = 74; }
draw:
  dl_top(FXI + f, x, 72);                                    /* drawn after the queue ($3F76 after $6F92): in front of all */
}



static u16 cur_arm(void);
extern u16 *dlf_raw(u16 *p, long cam);
static u16 snd_flush(u32 a);                                /* sound.c */
static u16 snd_play(u16 set, u16 i);
extern const void *const arm_tab[4];
#define arm_fo   ((const s16*)arm_tab[0])
#define PBI   1720
#define ARI   1750

/* When a built list goes to the SH-2s: at once, 3 frames from button to picture (build.sh sets
   -DSHORTPATH -DLATN=0), and a blank later when the drawing is not done before the next blank. A screen's own
   list (send_list) replaces a held play list: both use the same buffer. */
#define RDYTO 0xFF41EE      /* how often that wait ran out */
#define DLP   0xFF41EC      /* words of a built list still to send (0 none) */
static void send_at(u32 a, u16 n){
  while (V16(COMM14_) != 0) { }                             /* slave idle */
  V16(COMM14_) = n;
  while (V16(COMM14_) != 0xFFFF) { }                        /* slave's DMA armed */
  V16(DREQLEN) = n;
  V8(DREQCTL) = 4;                                          /* 68S (RV stays 0) */
  fifo_words((const u16*)a, (u32)n);
}
/* the 68000's waits for the 32X have an end: if a frame is not shown within a second, go on; the next list wakes the 32X */
static void rdy_below(u16 n){ u16 t = V16(VBL); while (V16(READY) >= n) { if ((u16)(V16(VBL) - t) > 60) { V16(READY) = n - 1; V16(RDYTO) = V16(RDYTO) + 1; break; } } }
static void rdy_none(void){ rdy_below(1); }
static void dl_flush(void){ u16 n = V16(DLP); if (n) { V16(DLP) = 0; send_at(V32(DLS), n); } }
static void send_list(u16 n){ V16(DLP) = 0; send_at(DL, n); }   /* a screen's list (built at DL) */

#define PBI2  1870          /* player 2's bodies */
#define PTI2  1898          /* player 2 thrown frames 28-33 */
static void p2_draw(long cam);                              /* agents.c */
static void dl_player(long cam, u16 p2){                   /* the agent whose fields are in place: shadow, then body / arm (p2: Dvorak's images) */
  u16 k = V16(CURK), fire = V16(FIRET), fs = 0;
  if (fire > 0) { if (fire > 7) fs = 1; else fs = 2; }
  u16 pid = (k << 1) + k + fs;
  if (V16(DEAD)) pid = 84 + DF[V16(DTK)];
  if (p2 == 0) V16(N_POSE) = pid;
  long x = S32(XP), y = S32(YP);
  { static const u8 PSK[28] = DISK(0x0B2D);   /* row of the player's shadow by pose */
    short sx = (short)((x - cam) >> 15);
    if (V16(KMODE) == 2 || V16(KMODE) == 3) {               /* thrown / lying: kinds 10 / 13 / 15 at x + 14 (frames 28-30) or x + 16 (31-33) ($0B2D, $0B4F) */
      u16 f = V16(KTP) - 28, kd = 10, o = 28;
      if (f >= 3) { f -= 3; o = 32; }
      if (f == 1) kd = 13;
      if (f == 2) kd = 15;
      sh_push(sx + (short)o - 32, (short)(y >> 16), 0x10 + kd); }
    else if (V16(DEAD)) { if (V16(DTK) >= 11) sh_push(sx + 32 - 32, (short)(y >> 16), 0x10 + 15); else sh_push(sx + 28 - 32, (short)(y >> 16), 0x10 + 13); }
    else sh_push(sx + 14 - 32, (short)(y >> 16), 0x10 + PSK[k]); }
  if (V16(DEAD)) {
    if (p2) {                                               /* Dvorak: his own death frames, routines $527C-$5284 + 4 x 34 = his thrown frames 31-33,
                                                               at byte x - 7, line y - height as player 1's */
      short dh = DH[V16(DTK)];
      if (V16(DTK) < 12) dh += (short)(((long)((short)DH[V16(DTK) + 1] - dh) * (short)V16(DSUB) * 73) >> 9);
      dl_img(PTI2 + 3 + DF[V16(DTK)], (short)((x - cam) >> 15) - 14, 12 + (short)(y >> 16) - dh, (short)(y >> 16)); return; }
    const u16 *h = m2_phdr + (pid << 3);                    /* the player first ($4686), then the enemies from slot 7 down ($4F8B) */
    short ax = (short)((x - cam) >> 15) + (short)h[1];
    short dh = DH[V16(DTK)];
    if (V16(DTK) < 12) dh += (short)(((long)((short)DH[V16(DTK) + 1] - dh) * (short)V16(DSUB) * 73) >> 9);   /* smoothed to the next tick's */
    short ay = 12 + (short)(y >> 16) + (short)h[0] + (short)h[2] - dh;
    dl_img(PLI + pid, ax, ay, (short)(y >> 16)); }
  else if (V16(KMODE) == 2 || V16(KMODE) == 3) {           /* thrown / lying (game.c): frame KTP at byte x - 7, top line y - KH */
    short ax = (short)((x - cam) >> 15) - 14;
    short kh = (short)V16(KH), k0 = (short)V16((agb + 0x0ED8)), ks = (short)V16(KSUB);   /* from the height before the tick to this one over its 7 frames */
    if (ks == 0) ks = 7;
    kh = k0 + (short)(((long)(kh - k0) * ks * 73) >> 9);
    short ay = 12 + (short)(y >> 16) - kh;
    dl_img((p2 ? PTI2 : PTI) + V16(KTP) - 28, ax, ay, (short)(y >> 16)); }
  else {                                                    /* body and arm */
    short py = (short)(y >> 16), px0 = (short)((x - cam) >> 15);
    short py0 = 12 + py + (short)m2_phdr[((k << 1) + k) << 3];
    const s16 *fo = arm_fo + (k << 1);
    u16 a = cur_arm(), face = V16(FACE), arm = 0;
    if (fo[0] != 0x7FFF) arm = 1;
    if (arm) { if (face == 0) dl_img(ARI + a, px0 + fo[1], py0 + fo[0], py); }
    dl_img((p2 ? PBI2 : PBI) + k, px0, py0, py);
    if (arm) { if (face) dl_img(ARI + a, px0 + fo[1], py0 + fo[0], py); } }
}
static void build_frame(void){
  long cam = S32(CAM);
  u16 b;
  dl_flush();                                               /* a held list first: this one is built in its buffer */
  V32(DIP) = DLB; V32(DSP) = DLB; V16(DLA) = 0;
  fx_begin(cam);
  p2_draw(cam);                                             /* the agents (agents.c), then the enemies from slot 7 down ($4F8B) */
  /* then, in the original's order, the enemies from slot 7 down ($4F8B), the objects, the shots, the effects and the pickups: their
     fields go to the SH-2 as they are (the raw block, drawlist.c dlf_raw) and it makes their images and shadows. */
  u16 npre;
  npre = (u16)(V32(DIP) - DLB) >> 3;
  V32(DIP) = (u32)dlf_raw((u16*)V32(DIP), cam);
  u32 rawe = V32(DIP);                                      /* the end of the raw block: the images after it start here */
  heli_draw(cam);                                           /* (heli.c) */
  dl_arrow(cam);
  ps_draw();                                                /* the pause box, in front (save.c) */
  u32 lst = V32(DSP) - 10;                                  /* the list's start: its header before the last shadow */
  u16 n = npre + ((u16)(V32(DIP) - rawe) >> 3), q = (u16)(DLB - V32(DSP)) >> 3;   /* the 68000's own images and shadows */
  /* level columns and scroll */
  long cp = cam >> 15;
  if (cp < 0) cp = 0;
  if (cp > (NCOLS*8 - 256)) cp = NCOLS*8 - 256;
  u16 camx = (u16)cp;
  u16 cl = camx >> 3, hit = cl + 32;
  if (hit > NCOLS - 1) hit = NCOLS - 1;
  u16 lo = V16(LOCOL), hi = V16(HICOL), qn = 0;
  if (lo < cl) lo = cl;
  if (hi > hit) hi = hit;
  while (hi < hit) { if (qn < 2) { hi++; V16(N_QCOL + 2*qn) = hi; qn++; } else break; }
  while (lo > cl) { if (qn < 2) { lo--; V16(N_QCOL + 2*qn) = lo; qn++; } else break; }
  V16(LOCOL) = lo; V16(HICOL) = hi;
  u16 id = V16(N_ID) + 1; if (id == 0) id = 1;
  V16(N_ID) = id;
  V16(lst) = id; V16(lst + 2) = n | (npre << 8); V16(lst + 4) = q; V16(lst + 6) = V16(CURLOC) | ((V16(FLASHF) ? 15 : V16(DFADE)) << 8); V16(lst + 8) = camx;
  u16 nw = 5 + (q << 2) + ((u16)(V32(DIP) - DLB) >> 1);     /* header, shadows, images with the raw block */
  nw += snd_flush(lst + 2*nw);                              /* the frame's sound commands after the shadows */
  while (nw & 3) { V16(lst + 2*nw) = 0; nw++; }
  __asm__ volatile(".short 0x46FC,0x2700":::"cc","memory");   /* the V-int also changes READY and PQH ("memory": GCC must not move the RAM accesses out) */
  { u16 sl = (V16(PQH) + V16(READY)) & 1;                   /* before sending: the 32X may show it in the very next blank */
    PQS(sl, 0) = id; PQS(sl, 1) = (u16)(0x400 - camx) & 0x3FF; PQS(sl, 2) = qn; PQS(sl, 3) = V16(N_QCOL); PQS(sl, 4) = V16(N_QCOL + 2);
    PQS(sl, 5) = camx; PQS(sl, 6) = V16(FLASHF) ? 1 : 0;
    V16(READY) = V16(READY) + 1; }
  __asm__ volatile(".short 0x46FC,0x2300":::"cc","memory");
  V32(DLS) = lst;
  V16(DLP) = nw; dl_flush();
}

void vint_c(void){
  V16(VBL) = V16(VBL) + 1;
  if (V16(READY) == 0) { V16(MISSED) = V16(MISSED) + 1; return; }
  u16 c2 = V16(COMM2_), h = V16(PQH), n = 0, i;
  if ((short)(PQS(h, 0) - c2) > 0) { V16(LATE32) = V16(LATE32) + 1; return; }   /* the 32X has not shown the oldest frame yet */
  while (V16(READY)) {                                      /* every frame up to the one shown (the SH-2s may skip one) */
    if ((short)(PQS(h, 0) - c2) > 0) break;
    V16(N_SCRL) = PQS(h, 1); V16(N_CAMX) = PQS(h, 5); V16(FLASHS) = PQS(h, 6);
    for (i = 0; i < PQS(h, 2); i++) { u16 cc = PQS(h, 3 + i); load_col(cc); door_colreset(cc); n++; }
    h ^= 1; V16(PQH) = h; V16(READY) = V16(READY) - 1;
    V16(APPLIED) = V16(APPLIED) + 1;
  }
  VDPC32 = vcmd_w(HSCR); VDPD16 = V16(N_SCRL);
  if (V16(FLASHS) != V16(FLASHV)) { V16(FLASHV) = V16(FLASHS); dma_cram(V16(FLASHV) ? FPAL : FPAL + 128, 64); }
  hud_vint();
  u16 k;
  if (V16(HUDF)) {
    if (V16(0xFF4142) < 2) for (k = 0; k < 4; k++) {        /* not over START TO RESUME / GAME OVER while player 1 is out (P1ST) */
      VDPC32 = vcmd_w(0xD000 + 16*128 + ((34 + k) << 1)); VDPD16 = 0xC000 | V16(HUDT + 2*k);
      VDPC32 = vcmd_w(0xD000 + 17*128 + ((34 + k) << 1)); VDPD16 = 0xC000 | V16(HUDT + 8 + 2*k);
    }
    V16(HUDF) = 0;
  }
  vreg(15, 2);
  { u16 vc = (*(volatile u16*)0xC00008) >> 8;              /* doors only with V-blank time left (V counter 224..255) */
    if (vc >= 0xE0) { short bud = DOORBUD - 22 * (short)n; door_upload(bud < 0 ? 0 : (u16)bud); } }
  V16(SH_CAMX) = V16(N_CAMX);
  V16(SH_MODE) = V16(N_MODE);
}

/* ---------------- HUD additions from the original ----------------
 * 1. Mini icons of the other owned weapons ($02:D242): composed in RAM (H3T, the 16 window tiles
 *    of panel lines 84-99 at VRAM $410) from the base tiles and patches of tables/hudpatches.c, and sent when a slot, the current slot or a
 *    gauge step changes. thr = 0 at ammo 0, else (ammo + 16 + (slot > current)) >> 4; rows with (5 - row) >= thr are red.
 * 2. Health below 1000 blinks: digits off on odd HUD ticks, on on even ones ($02:CBE0-$CBFA).
 * The low-ammo beep every 16 ticks ($CC12) is in sound.c (snd_hud_tick). */
extern const u32 *const hud3_tab[2];   /* gptr_hud3.c: pointers (kept next to gptr, so main.c reaches them PC-relative) */
#define hud3_base (hud3_tab[0])
#define hud3_patch (hud3_tab[1])
static u32 h3t_of(void){ if (V16(0xFF4144)) return 0xFF5600UL; return 0xFF5C00UL; }   /* 16 tiles; player 2's own */
static u32 h3s_of(void){ if (V16(0xFF4144)) return 0xFF4190UL; return 0xFF0D60UL; }   /* 6 words: what each slot's mini icon shows (weapon << 8 | thr, 0xFFFF none, 0xFFFE current) */
#define H3T h3t
#define H3S h3s
#define HBLNK 0xFF0D6C      /* 1 while the health digits are blanked */
#define H3V   0x410         /* VRAM tile of the mini-icon area (the Genesis enemy buffers, unused on the 32X) */
#define HBLT  154           /* VRAM tile: all black (HUD palette index 1), for the blinking health */
static const u8 H3C0[3] = {0, 3, 5};
/* Only the slots whose picture changed are redrawn. A slot's patch has the same mask whatever the weapon and gauge, the masks of two slots share no
   pixel, and a patch's pixels lie inside its mask (checked over all patches), so a new patch replaces the
   old one whole, and an emptied slot gets the base picture back under its mask. All six, on the base picture, after a reset
   (state 0xFFFD). The buffer is plain RAM here; the V-int sends it only after the request below. */
static void hud_minis(void){
  u32 h3t = h3t_of(), h3s = h3s_of();                       /* once a call (the per-agent address in the loops cost frames) */
  u16 cur = V16(WCUR), s, chm = 0, full = 0;
  for (s = 0; s < 6; s++) {
    u16 w = V16(WSLOT + 2*s), am = V16(WAMMO + 2*s), code, old = V16(H3S + 2*s);
    if (w > 6) code = 0xFFFF;
    else if (s == cur) code = 0xFFFE;
    else {
      u16 thr = 0;
      if (am) { thr = am + 16; if (s > cur) thr++; thr >>= 4; }
      code = (w << 8) | thr;
    }
    if (code != old) { V16(H3S + 2*s) = code; chm |= (u16)(1 << s); if (old == 0xFFFD) full = 1; }
  }
  if (chm == 0) return;
  if (full) { ((fn3x)(hot_code + 4*18))((u32)H3T, (u32)hud3_base, 128); chm = 0x3F; }
  { const u32 *patch = hud3_patch, *base = hud3_base; u32 *buf = (u32*)h3t;
    for (s = 0; s < 6; s++) {
      if ((chm & (1 << s)) == 0) continue;
      u16 code = V16(H3S + 2*s), g = 0, p = s, r0 = 93 - 84, k;
      if (s >= 3) { g = 1; p = s - 3; r0 = 85 - 84; }
      u16 tr = r0 >> 3, rr = r0 & 7;                        /* rows r0 .. r0 + 5 stay inside one tile row (1-6 of 8) */
      u32 *a = buf + (((tr << 3) + H3C0[p]) << 3) + rr;
      if (code >= 0xFFFE) {                                 /* no weapon, or the current one: the base picture under the slot's mask */
        if (full) continue;
        const u32 *pt = patch + (u32)((g * 7) * 3 + p) * 72, *bs = base + (((tr << 3) + H3C0[p]) << 3) + rr;
        for (k = 0; k < 6; k++, pt += 6, a++, bs++) {
          a[0] = (a[0] & ~pt[0]) | (bs[0] & pt[0]); a[8] = (a[8] & ~pt[2]) | (bs[8] & pt[2]); a[16] = (a[16] & ~pt[4]) | (bs[16] & pt[4]); }
        continue;
      }
      { u16 w = code >> 8, thr = code & 0xFF;
        const u32 *p0 = patch + (u32)((g * 7 + w) * 3 + p) * 72;   /* [gauge row red 0 / 1][row k]: 3 x (mask, pixels) */
        for (k = 0; k < 6; k++, a++) {
          const u32 *pt = p0 + k * 6; if (5 - k >= thr) pt += 36;
          a[0] = (a[0] & ~pt[0]) | pt[1]; a[8] = (a[8] & ~pt[2]) | pt[3]; a[16] = (a[16] & ~pt[4]) | pt[5]; } }
    } }
  __asm__ volatile("" ::: "memory");                        /* the buffer is complete before the request */
  if (V16(0xFF4144)) {                                      /* player 2: the tiles of the slots redrawn, for his panel (agents.c p2_panel) */
    static const u16 SM[6] = {0x0700, 0x3800, 0xE000, 0x0007, 0x0038, 0x00E0};   /* 3 tiles from column H3C0; slots 0-2 the lower tile row */
    u16 md = 0;
    if (full) md = 0xFFFF; else { for (s = 0; s < 6; s++) if (chm & (1 << s)) md |= SM[s]; }
    V16(0xFF419C) = V16(0xFF419C) | md;
  } else V16(HUDREQ) = V16(HUDREQ) | 32;
}
static void hud32_blank(void){
  u16 k;
  for (k = 0; k < 4; k++) { V16(HUDT + 2*k) = HBLT; V16(HUDT + 8 + 2*k) = HD0 + 10 + 2*k; }
  V16(HUDF) = 1; V16(HBLNK) = 1;
}
static void hud32_setfix(void){                             /* after hud_set: keep an odd tick blank */
  V16(HBLNK) = 0;
  if (V16(TOGT)) return;
  if (V16(HSHOW) < 1000) { if (V16(HBLK) & 1) hud32_blank(); }
}
static void hud32_tick(void){
  if (V16(TOGT)) return;
  if (V16(HSHOW) < 1000) { if (V16(HBLK) & 1) hud32_blank(); else hud_set(V16(HSHOW)); }
  else if (V16(HBLNK)) hud_set(V16(HSHOW));
}
static void hud32_init(void){
  u16 r, c;
  for (r = 0; r < 2; r++) { VDPC32 = vcmd_w(0xD040 + ((12 + r) << 7)); for (c = 0; c < 8; c++) VDPD16 = 0xC000 | (H3V + (r << 3) + c); }
  VDPC32 = vcmd_w(HBLT << 5); for (c = 0; c < 8; c++) VDPD32 = 0x11111111UL;
  for (r = 0; r < 6; r++) V16(0xFF0D60 + 2*r) = 0xFFFD;
  V16(HBLNK) = 0;
}

/* ---------------- the player's arm per weapon and the fire animation ----------------
 * $02:48BB-$49DE: body ($05:5200 + 4 k, with the legs $5200 + 4 * $0B0B[k]) and arm are separate pictures at the same depth;
 * the arm is drawn at the body's draw point + $0B71[k] + $0AF5[arm] (none when $0B71[k] = 0), facing left before the body (behind),
 * facing right after it. Idle arm $0C11 / $0C69 [weapon]; a shot starts the weapon's fire script ($0C1F / $0C77), one word a tick:
 * the arm index, bit 15 = the shot leaves this tick ($4B71), $FFFF = done; firing again needs the script to be done ($49F9).
 * The port starts the script on the press (as its pistol always did) and steps it every 7 frames; ammo and texts are taken at the
 * press (w_fire), the shot at the marked step (w_spawn). Tables: tables/arms.c, through pointers/gptr_arm.c. */
extern const void *const arm_tab[4];
#define arm_fo   ((const s16*)arm_tab[0])     /* per body frame: arm offset (lines, px), 0x7FFF = no arm */
#define arm_idle ((const u16*)arm_tab[1])     /* [facing right * 7 + weapon] */
#define arm_sp   ((const u16*)arm_tab[2])     /* script start in arm_scr, same index */
#define arm_scr  ((const u16*)arm_tab[3])
#define PBI   1720          /* SH-2 image ids: bodies 0-27, arms 0-45 */
#define ARI   1750
#define PSI   (agb + 0x0D70)      /* fire script position + 1 (0 = none) */
#define PST   (agb + 0x0D72)      /* frames to the next script word */
static u16 w_spawn(u16 k);
static void arm_tick(u16 ed, u16 k){
  u16 p = V16(PSI);
  if (p) {
    u16 t = V16(PST) - 1; V16(PST) = t;
    if (t == 0) {
      u16 v = arm_scr[p];                                   /* the next word (p is the position + 1) */
      if (v == 0xFFFF) V16(PSI) = 0;
      else { V16(PSI) = p + 1; V16(PST) = 7; if (v & 0x8000) w_spawn(k); }
    }
  }
  if (ed & 0x40) {
    if (V16(PSI) == 0) {
      if (mv_firewall()) return;                            /* no shot into a wall in front ($4A0E, game.c) */
      if (w_fire(k)) {
        u16 wp = V16(WSLOT + 2*V16(WCUR)), i;
        if (wp > 6) wp = 0;
        i = arm_sp[wp + (V16(FACE) ? 7 : 0)];
        V16(PSI) = i + 1; V16(PST) = 7;
        if (arm_scr[i] & 0x8000) w_spawn(k);
      }
    }
  }
}
/* hold-to-fire: the original fires only on a new press ($4C7B-$4C95 keep the button's last state, the
   shot check $49FD takes presses only); here A held also counts as a press whenever the fire script is idle, so a held button fires as
   fast as perfect tapping. Not while the current weapon has no ammo (no repeated dry clicks or texts). */
static u16 fire_hold(u16 pad){
  if ((pad & 0x40) == 0) return 0;
  if (V16(WAMMO + 2*V16(WCUR)) == 0) return 0;
  return 0x40;
}
static u16 cur_arm(void){
  u16 p = V16(PSI);
  if (p) return arm_scr[p - 1] & 0xFF;
  u16 wp = V16(WSLOT + 2*V16(WCUR));
  if (wp > 6) wp = 0;
  return arm_idle[wp + (V16(FACE) ? 7 : 0)];
}

/* ---------------- the explosion flash ($02:DAA2) ----------------
 * An explosion whose list has word 3 >= 0 (bazooka, grenades, the enemies' grenades and rockets) calls $DAA2: at the next vertical
 * blank every palette entry but entry 0 becomes white ($0FFF), for 6 frames (six vertical-blank waits, $D632), then the palettes come
 * back; the game does nothing else meanwhile. Port: FLASHF frames of white with the game logic held; the 32X gets fade code 15 (white,
 * IIGS colour 0 stays black), the Genesis CRAM a white copy (entry 0, the level's black 13 and the HUD's black 1 stay), both switched
 * with the frame that shows it (PQ slot word 6). */
#define FLASHF 0xFF0D74     /* frames of flash left */
#define FLASHV 0xFF0D76     /* flash state the screen shows */
#define FLASHS 0xFF0D78     /* flash state of the frame being applied */
#define FPAL   0xFF5E00     /* 64 CRAM words: white copy, then 64 normal */
static void flash_start(void){
  u16 k;
  if (V16(DFADE)) return;
  if (V16(FLASHF) == 0) {
    /* by long words (word by word it took 11 lines of the explosion's pass); the V-int reads FPAL only when the flash
       state changes, and the last flash is over here */
    const u32 *pl[4]; u32 *w = (u32*)FPAL, *n = (u32*)(FPAL + 128); u16 j;
    pl[0] = (const u32*)LT(2); pl[1] = (const u32*)LT(3); pl[2] = (const u32*)gptr[G_HUDPAL]; pl[3] = (const u32*)LT(4);
    for (j = 0; j < 4; j++) {
      const u32 *s = pl[j];
      for (k = 0; k < 8; k++) { *n++ = *s++; *w++ = 0x0EEE0EEEUL; }
    }
    { u16 *f = (u16*)FPAL; const u16 *p1 = (const u16*)pl[1], *p2 = (const u16*)pl[2];
      f[0] = *(const u16*)pl[0]; f[16] = p1[0]; f[29] = p1[13]; f[32] = p2[0]; f[33] = p2[1]; f[48] = *(const u16*)pl[3]; }
    __asm__ volatile("" ::: "memory");
  }
  V16(FLASHF) = 6;
}
static u16 flash_frame(void){                               /* from frame_logic: while the flash lasts the game holds */
  u16 f = V16(FLASHF);
  if (f == 0) return 0;
  V16(FLASHF) = f - 1;
  build_frame();
  return 1;
}
