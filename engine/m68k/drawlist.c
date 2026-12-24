/* the 68000's fast part of the draw list. Built on its own at -O2 with no .rodata (tables come in
 * as arguments; anything PC-relative to far data would break the link) and -fno-jump-tables.
 * It packs a raw block here (dlf_raw): the fields of every live enemy, object, shot, effect
 * and pickup, as they are in RAM. The master SH-2 makes their images and shadows (sh2/main.c list_build): that
 * saves the 68000 more than half of the time. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32; typedef signed char s8;
#define V16(a) (*(volatile u16*)(a))
#define V32(a) (*(volatile u32*)(a))
#define V8(a)  (*(volatile u8*)(a))
#define S32(a) (*(volatile long*)(a))
#define ENB   0xFF0200
#define EW(i,o) V16(ENB + ((i) << 6) + (o))
#define EL(i,o) S32(ENB + ((i) << 6) + (o))
#define E_ACT 0
#define E_TI 2
#define E_X 8
#define E_Y 12
#define E_FR 24
#define E_Z 34
#define E_DLY 50
#define FXS   0xFF0780
#define FX(k,o) V16(FXS + ((k) << 3) + ((k) << 1) + (o))
#define FXN   8
#define FXC   0xFF0CB0
#define FXZY  0xFF07D0
#define FXCX  0xFF0CA4
#define FXCB  0xFF0CA6
#define PK    0xFF0B00
#define PW(k,o) V16(PK + 16*(k) + (o))
#define PKN   16
#define PKC   0xFF0CB4
#define OB    0xFF0A00
#define OW(k,o) V16(OB + 32*(k) + (o))
#define OBN   8
#define OBC   0xFF0CB2
#define PHASE 0xFF0066
#define EBUL  0xFF0400
#define BUL   0xFF0080
#define BDX   0xFF00D0
#define DLB   (0xFF6000 + 10 + 40 * 8)   /* the draw list's middle, its limits and pointers: draw.c */
#define DLIE  (DLB + 0x900)
#define DLSE  (0xFF6000 + 10)
#define DIP   0xFF6B80
#define DSP   0xFF6B84
#define ENI   100
#define FXI   1600
#define BULI  1700

/* This file reads the game's RAM as plain memory (W / SW / SL below), not through the volatile macros: nothing
   here is shared with an interrupt (the V-int writes none of the tables read here, and the list being built is the 68000's alone until
   it is sent), so GCC may keep values in registers. */
#define W(a)  (*(u16*)(a))
#define SW(a) (*(short*)(a))
#define SL(a) (*(long*)(a))
/* one item into the list (draw.c dl_img / sh_push); the pointers are kept in registers through a loop: LP_IN, LP_OUT */
#define LP_IN  u16 *ip = (u16*)SL(DIP), *sp = (u16*)SL(DSP)
#define LP_OUT { SL(DIP) = (long)ip; SL(DSP) = (long)sp; }
#define img(im, x, y, gy) { if ((u32)ip < DLIE) { ip[0] = (u16)(im); ip[1] = (u16)(x); ip[2] = (u16)(y); ip[3] = (u16)(gy); ip += 4; } }
#define shp(cx, gy, var) { if ((u32)sp > DLSE) { sp -= 4; sp[0] = (u16)(cx); sp[1] = (u16)(gy); sp[2] = (u16)(var); } }
/* smoothing: what moves once a tick (thrown and knocked-back enemies, items, effects) is drawn partway between its
   last two tick positions. agents.c records per slot the move of its last tick (dx, dy, dz at d, d + 2, d + 4) and where it left the slot
   (d + 6, 8, 10); the move is applied only while the slot is still there (a walking enemy or a new item is drawn as it is). */
/* (v - cam) >> 15 kept to 16 bits, as (short)(... >> 15) gives: one add and a swap instead of a 15-place shift */
static inline long sx15(long d){ return (short)(((unsigned long)d << 1) >> 16); }
#define EDLT 0xFF5200
#define PDLT 0xFF5280
#define FDLT 0xFF5380
/* the share of the last tick's move still to come, 1/256: m15[phase + 8 - (tick phase + 1)] (frames since the tick 0..6 -> 6/7 .. 0);
   0 unless the record is live (d[7] = tick phase + 1 = 1..7; the item and effect recorders use it as scratch during their tick) and
   the slot is where its tick left it (d[3], d[4], d[5] against x, y, z) */
static inline __attribute__((always_inline)) long dlt_m(const u16 *d, long x, long y, long z, const u8 *m15, u32 ph){
  u32 fl = d[7];
  if ((u32)(fl - 1) > 6) return 0;
  if (d[3] != (u16)x) return 0;
  if (d[4] != (u16)y) return 0;
  if (d[5] != (u16)z) return 0;
  return m15[(ph + 8 - fl) & 15];
}
#define DOX(d, m) (((long)(short)(d)[0] * (short)(m)) >> 7)        /* x in pixels (2 a byte); 16 x 16 multiplies */
#define DO(d, w, m) (((long)(short)(d)[w] * (short)(m)) >> 8)

/* The raw block: the fields the SH-2 needs to make the images and shadows of every live enemy, object, shot, effect
   and pickup (sh/main.c list_build has the format and does the arithmetic the builders below did). Written at p; returns its end.
   The skips that need no arithmetic stay here (empty slots, the counts of live slots, objects without a picture); a smoothing record
   goes along only when its flag says it is live (1-7). */
#define L2(p, e) (*(u32*)(p) = *(const u32*)(e))               /* two words at once (both addresses are even) */
u16 *dlf_raw(u16 *p, long cam){
  u16 *r = p, *cnt; long i; u32 k, left;
  const u16 *e, *d;
  *(long*)(p + 1) = cam; p[3] = W(PHASE); L2(p + 4, FXCX);   /* FXCX, FXCB */
  p += 6;
  cnt = p++; k = 0; e = (const u16*)(ENB + (7 << 6)); d = (const u16*)(EDLT + (7 << 4));
  for (i = 7; i >= 0; i--, e -= 32, d -= 8) {               /* enemies, slots 7..0: type << 8 | frame (bit 15: a record follows), x (2), y, z */
    if (e[E_ACT >> 1] == 0) continue;
    if ((short)e[E_DLY >> 1] >= 0) continue;
    u16 fl = d[7];
    ((u8*)p)[0] = ((const u8*)e)[E_TI + 1]; ((u8*)p)[1] = ((const u8*)e)[E_FR + 1];
    L2(p + 1, e + (E_X >> 1)); p[3] = e[E_Y >> 1]; p[4] = e[E_Z >> 1];
    k++;
    if ((u16)(fl - 1) <= 6) { ((u8*)p)[0] |= 0x80; p[5] = fl; L2(p + 6, d); L2(p + 8, d + 2); L2(p + 10, d + 4); p[12] = d[6]; p += 13; }
    else p += 5;
  }
  *cnt = (u16)k;
  cnt = p++; k = 0; left = W(OBC); e = (const u16*)(OB + 32 * (OBN - 1));
  for (i = OBN - 1; i >= 0; i--, e -= 16) {                 /* objects: list index, x before, x, z, y */
    if (left == 0) break;
    if (e[0] == 0) continue;
    left--;
    if (e[9]) continue;
    if (e[12] == 0xFFFF) continue;
    L2(p, e + 12); L2(p + 2, e + 1); p[4] = e[3]; p += 5; k++;
  }
  *cnt = (u16)k;
  cnt = p++; k = 0; e = (const u16*)(EBUL + (7 << 4));
  for (i = 7; i >= 0; i--, e -= 8) {                        /* enemy shots: x (2), z, direction, y */
    if (e[4] == 0) continue;
    L2(p, e); L2(p + 2, e + 2); p[4] = e[5]; p += 5; k++;
  }
  *cnt = (u16)k;
  cnt = p++; k = 0; e = (const u16*)(BUL + 12 * 3); d = (const u16*)(BDX + 2 * 3);
  for (i = 3; i >= 0; i--, e -= 6, d--) {                   /* the agents' shots: x (2), z, direction, y, draw offset */
    if (e[4] == 0) continue;
    L2(p, e); L2(p + 2, e + 2); p[4] = e[5]; p[5] = d[0]; p += 6; k++;
  }
  *cnt = (u16)k;
  cnt = p++; k = 0; left = W(FXC); e = (const u16*)(FXS + 10 * (FXN - 1)); d = (const u16*)(FDLT + ((FXN - 1) << 4));
  { const u16 *zy = (const u16*)(FXZY + 2 * (FXN - 1));
    for (i = FXN - 1; i >= 0; i--, e -= 5, d -= 8, zy--) {  /* effects: frame (bit 15: a record follows), x, z << 8 | y */
      if (left == 0) break;
      if (e[0] == 0) continue;
      left--;
      u16 fl = d[7];
      p[0] = e[3]; p[1] = e[4]; p[2] = zy[0]; k++;
      if ((u16)(fl - 1) <= 6) { p[0] |= 0x8000; p[3] = fl; L2(p + 4, d); L2(p + 6, d + 2); L2(p + 8, d + 4); p += 10; }
      else p += 3;
    } }
  *cnt = (u16)k;
  long cb = SW(FXCB);
  cnt = p++; k = 0; left = W(PKC); e = (const u16*)(PK + 16 * (PKN - 1)); d = (const u16*)(PDLT + ((PKN - 1) << 4));
  for (i = PKN - 1; i >= 0; i--, e -= 8, d -= 8) {          /* pickups: kind (bit 15: a record follows), x, z, y */
    if (left == 0) break;
    if (e[0] == 0xFFFF) continue;
    left--;
    { long sx = (long)(short)e[1] - cb;                      /* off screen: not sent (the SH-2 tests it too) */
      if (sx < -20) continue;
      if (sx >= 128) continue; }
    u16 fl = d[7];
    L2(p, e); L2(p + 2, e + 2); k++;
    if ((u16)(fl - 1) <= 6) { p[0] |= 0x8000; p[4] = fl; L2(p + 5, d); L2(p + 7, d + 2); L2(p + 9, d + 4); p += 11; }
    else p += 4;
  }
  *cnt = (u16)k;
  r[0] = (u16)(p - r);
  return p;
}


/* two agents (agents.c): exchange the player fields of the game with player 2's copy at 'store' (108 bytes) */
static void xch(u32 a, u32 b, u32 nw){             /* long words while 2+ words are left (every field run starts even; the 68000
                                                      takes long words at even addresses): half the passes */
  volatile u32 *p = (volatile u32*)a, *q = (volatile u32*)b;
  while (nw >= 2) { u32 t = *p; *p = *q; *q = t; p++; q++; nw -= 2; }
  if (nw) { volatile u16 *p2 = (volatile u16*)p, *q2 = (volatile u16*)q; u16 t = *p2; *p2 = *q2; *q2 = t; }
}
void p2_swap(u32 store){
  xch(0xFF0040, store + 0, 4);      /* XP, YP */
  xch(0xFF0060, store + 8, 3);      /* FACE, CROUCH, TURN */
  xch(0xFF0068, store + 14, 2);     /* STEPI, FIRET */
  xch(0xFF006E, store + 18, 1);     /* HEALTH */
  xch(0xFF007A, store + 20, 3);     /* CURK, DEAD, SCORE (pending) */
  xch(0xFF04F2, store + 26, 1);     /* HSHOW */
  xch(0xFF0C00, store + 28, 14);    /* WSLOT, WAMMO, WCUR, WINIT */
  xch(0xFF0CD2, store + 56, 3);     /* SCD */
  xch(0xFF0CE0, store + 62, 1);     /* HLASTH */
  xch(0xFF0CF0, store + 64, 3);     /* DTIME, DSUB, DTK */
  xch(0xFF0D06, store + 70, 2);     /* LEHP, PTOP */
  xch(0xFF0D70, store + 74, 2);     /* PSI, PST (fire script) */
  xch(0xFF0EC0, store + 78, 12);    /* KMODE .. KPY (knock-down) */
  xch(0xFF0EDA, store + 102, 2);    /* MVDX, MVDY */
  xch(0xFF001C, store + 106, 1);    /* PADPREV */
  xch(0xFF0ED8, store + 108, 1);    /* KH0: thrown height before the tick */
  xch(0xFF0CC0, store + 110, 5);    /* HUD text: HTID, HTPOS, HTPH, HTT, HTPEND */
  xch(0xFF0CCE, store + 120, 2);    /* HCX, HCL (the typing cursor) */
}
