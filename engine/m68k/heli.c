
/* ---------------- the helicopter ($02:7333 set-up, $7446 per tick, $782F drawing) ----------------
 * Locations with a helicopter: $02:03D5[location] != 0
 * (LA 1-3 and locations 3, 6, 9, 14, 17). Location 17 (the rooftop) has its own path (heli17):
 * Hector's helicopter is on the helipad at once, spools up, lifts off and flies away to the right; it cannot be hit and never shoots.
 * Settings by difficulty ([$02:0000] >> 2): passes $7315, off-screen wait $731B, burst chance $7321 (<< 8), burst length $7327, shot
 * chance $732D (<< 8). Units: x in bytes (2 px), heights and depth in lines, one game tick = 7 frames (the port ticks it on phase 1).
 * A few additions of the original use the carry left by earlier instructions (entry x, middle depth, a hit window edge, the shot's depth):
 * the port takes the carry as 0 (1 unit at most). Sounds: the engine loop (location sound 0, $7381) with its volume by
 * distance ($7967) and pitch ($7998 / $79B6 / $7407 / $761E), stopped or silenced at the crash ($763F); explosions are shared sound 11. */
#define HB     0xFF0E80     /* 0 active, 0xFFFF inactive ($72BF) */
#define HDIR   0xFF0E82     /* 0xFFFF flying left, 0 right ($72C1) */
#define HX     0xFF0E84     /* x ($72C3) */
#define HH     0xFF0E86     /* height ($72C5) */
#define HY     0xFF0E88     /* depth: ground line ($72C7) */
#define HVX    0xFF0E8A     /* crash: x step ($72C9) */
#define HVZ    0xFF0E8C     /* crash: height step ($72CB) */
#define HWAND  0xFF0E8E     /* depth wander step ($72CD) */
#define HTGT   0xFF0E90     /* height wanted, bit 15 = pick a new one when in view ($72CF) */
#define HBURST 0xFF0E92     /* burst ticks left, negative = none ($72D1) */
#define HCRASH 0xFF0E94     /* 0xFFFF while crashing ($72D3) */
#define HWAIT  0xFF0E96     /* off-screen wait ($72D5) */
#define HROT   0xFF0E98     /* main rotor phase 0-3 ($72D7) */
#define HTAIL  0xFF0E9A     /* tail rotor phase 0-5 ($72D9) */
#define HTICK  0xFF0E9C     /* tick counter ($72DB) */
#define HFIRST 0xFF0E9E     /* ticks to the next arrival ($72DD) */
#define HPASS  0xFF0EA0     /* helicopters left ($72E3) */
#define HSWAIT 0xFF0EA2     /* settings ($72E5-$72EB) */
#define HSBCH  0xFF0EA4
#define HSBLEN 0xFF0EA6
#define HSSCH  0xFF0EA8
#define HX0    0xFF0EAA     /* x at the previous tick (drawing between ticks) */
#define HEC    0xFF0EAC     /* the location's street top $EC: the ground table's fill value ($02:3D6C), found as its majority value */
#define HV     0xFF0EAE     /* engine voice ($72DF) */
#define HPIT   0xFF0EB0     /* engine pitch ($72E1, 28-38) */
static u16 snd_lplay(u16 i); static void snd_stop(u16 v); static void snd_vol(u16 v, u16 y); static void snd_freq(u16 v, u16 y);
#define HLI    1800         /* SH-2 image ids: the 31 pictures of $09:80C4 */
static const u8 HLOC[20] = DISK(0x03D5);   /* $02:03D5 */
static const u8 HPASSES[6] = DISK(0x7315), HWAITS[6] = DISK(0x731B), HBCH[6] = DISK(0x7321),
                HBLEN[6] = DISK(0x7327), HSCH[6] = DISK(0x732D);
static const s8 H7305[8] = DISKW(0x7305);   /* height below the depth for a pass to the right */
static const u8 H72F5[8] = DISKW(0x72F5);      /* heights for a pass to the left */
static const s8 H72ED[4] = DISKW(0x72ED);                       /* depth wander */
static const s8 H780D[16] = DISKW(0x780D);
static const u8 HROTID[4] = DISK(0x7963);
#define HS(a) ((short)V16(a))
static void heli_first(void){                                /* $7392: (23 - [$02:0000]) * 8 + (random & 63) * 2 ticks */
  V16(HFIRST) = (u16)(((23 - (short)vlev()) << 3) + ((rnd() & 63) << 1));   /* v with the difficulty */
}
static void heli_setup(void){
  V16(HPASS) = 0; V16(HB) = 0xFFFF; V16(HV) = 0xFFFF;
  u16 loc = LW(9);
  if (loc >= 20) return;
  if (HLOC[loc] == 0) return;
  { u16 k, cand = 0, cnt = 0;                                  /* majority vote over the ground table */
    for (k = 0; k < 512; k++) { u16 g = gnd(k); if (cnt == 0) { cand = g; cnt = 1; } else if (g == cand) cnt++; else cnt--; }
    V16(HEC) = cand; }
  u16 d = vlev() >> 2; if (d > 5) d = 5;
  V16(HPASS) = HPASSES[d]; V16(HSWAIT) = HWAITS[d]; V16(HSBCH) = (u16)HBCH[d] << 8; V16(HSBLEN) = HBLEN[d]; V16(HSSCH) = (u16)HSCH[d] << 8;
  heli_first();
  if (loc == 17) V16(HFIRST) = 0;                             /* $7387: at once */
  V16(HV) = snd_lplay(0);                                     /* $7381: the engine loop (volume 0 until it flies) */
}
static void heli_pup(void){                                   /* $7998: pitch + 1 every 4th tick, at most 38 */
  if (V16(HTICK) & 3) return;
  u16 p = V16(HPIT) + 1; if (p >= 38) p = 38;
  V16(HPIT) = p; snd_freq(V16(HV), p);
}
static void heli_pdown(void){                                 /* $79B6: pitch - 1 every 4th tick, at least 28 */
  if (V16(HTICK) & 3) return;
  u16 p = V16(HPIT) - 1; if (p < 28) p = 28;
  V16(HPIT) = p; snd_freq(V16(HV), p);
}
static void heli_boom(u16 n, u16 kind){                       /* $77AF: n effects around the body, then the white flash */
  u16 i;
  for (i = 0; i < n; i++) {
    short v = H780D[(rnd() >> 1) & 15];
    short x = 3 * v + HS(HX) + 0x18;
    short z = H780D[(rnd() >> 1) & 15] + HS(HH) + 12;
    fx_spawn(kind, x, z, HS(HY));
  }
  snd_play(4, 11);                                            /* $7807 */
  flash_start();
}
static void heli_turn(void){                                  /* $76E4: off screen, wait, then turn and come back */
  short w = HS(HWAIT) - 1; V16(HWAIT) = (u16)w;
  if (w >= 0) return;
  hud_text(3);                                                /* HELICOPTER / APPROACHING... */
  V16(HBURST) = 0xFFFF; V16(HWAIT) = V16(HSWAIT);
  V16(HDIR) = V16(HDIR) ^ 0xFFFF;
  u16 t = (u16)(H7305[(rnd() >> 1) & 7] + HS(HY));
  if (V16(HDIR)) t |= 0x8000;
  V16(HTGT) = t;
}
static void heli_attack(void){                                /* $7747, every 4th tick */
  if (V16(HTICK) & 3) return;
  if (HS(HBURST) < 0) {
    if (rnd() >= V16(HSBCH)) return;
    V16(HBURST) = V16(HSBLEN);
  }
  if (rnd() >= V16(HSSCH)) return;
  short x = HS(HX), cb = (short)(S32(CAM) >> 16);
  if (x < 0) return;
  if (x < cb) return;
  short y = HS(HY) + 7; if (y >= (short)LVB) y = (short)LVB;
  ob_spawn(0x8107, x + 0x12, HS(HH) - 17, y);                 /* enemy shot type 7, falling ($5A0D) */
}
static void heli17(void){                                    /* $767B: location 17, every tick */
  short vz = HS(HVZ), vx = HS(HVX);
  V16(HX) = (u16)(HS(HX) + vx); V16(HH) = (u16)(HS(HH) + vz);
  heli_pup(); heli_pup();                                     /* +2 every 4th tick, at most 38 */
  if (V16(HPIT) >= 28) {
    if ((V16(HTICK) & 7) == 0) { vz++; V16(HVZ) = (u16)vz; }
    if ((V16(HTICK) & 3) == 0) { if (vz >= 3) { vx += 2; if (vx > 14) vx = 14; V16(HVX) = (u16)vx; } }
  }
  if (V16(HX) >= 0x610) { V16(HB) = 0x8000; snd_stop(V16(HV)); }   /* $76CB: gone, the engine stopped */
}
static void heli_tick(void){
  short cb = (short)(S32(CAM) >> 16);
  V16(HTICK) = V16(HTICK) + 1;
  V16(HX0) = V16(HX);
  if (HS(HB) < 0) {                                           /* $73B9: waiting for the next helicopter */
    if (V16(HPASS) == 0) return;
    short f = HS(HFIRST) - 1; V16(HFIRST) = (u16)f;
    if (f >= 0) return;
    V16(HPASS) = V16(HPASS) - 1; V16(HB) = 0;
    V16(HX) = (u16)((short)LW(1) + 0x80); V16(HX0) = V16(HX);
    V16(HDIR) = 0xFFFF;
    u16 mid = (u16)(((short)V16(HEC) + (short)LVB) >> 1);     /* ($EC + $EE) / 2: the location's street top and bottom */
    V16(HY) = mid; V16(HH) = mid; V16(HTGT) = mid;
    V16(HBURST) = 0xFFFF; V16(HCRASH) = 0; V16(HROT) = 0; V16(HTAIL) = 0; V16(HWAND) = 0;
    V16(HWAIT) = V16(HSWAIT);
    V16(HPIT) = 33; snd_freq(V16(HV), 33);                    /* $7407: (28 + 38) / 2 */
    if (LW(9) == 17) {                                        /* $7419: on the helipad, facing right, then a first tick at once */
      V16(HX) = 804; V16(HX0) = 804; V16(HH) = 52; V16(HY) = 137; V16(HDIR) = 0; V16(HVX) = 0; V16(HVZ) = 0; V16(HPASS) = 0;
      V16(HPIT) = 12; snd_freq(V16(HV), 12);
      V16(HTICK) = V16(HTICK) + 1;
      heli17();
    }
    return;
  }
  { u16 d = V16(HX) - 14 - (u16)cb;                           /* $7967: engine volume by distance, full while crashing */
    if ((short)d < 0) d = (u16)(-(short)d);
    short v = 255 - (short)((d >> 2) + (d >> 3)); if (v < 0) v = 0;
    if (HS(HCRASH) < 0) v = 255;
    snd_vol(V16(HV), (u16)v); }
  if (LW(9) == 17) { heli17(); return; }                     /* $7467 -> $767B */
  short d = HS(HX) - cb;
  u16 vis = 0; if (d >= -192) { if (d < 192) vis = 1; }       /* $7456: within $C0 bytes either side */
  if (HS(HDIR) >= 0) {                                        /* flying right, 14 a tick, no attack */
    short x = HS(HX) + 14; V16(HX) = (u16)x;
    if (vis == 0) { if (x >= 0) { if (x >= cb) heli_turn(); } }
  } else if (HS(HCRASH) < 0) {                                /* $75CE: crashing */
    V16(HX) = (u16)(HS(HX) - HS(HVX));
    if (V16(HTICK) & 1) { short v = HS(HVX) - 1; if (v < 5) v = 5; V16(HVX) = (u16)v; }
    short t = HS(HVZ); V16(HVZ) = (u16)(t - 1);
    short nh = t + HS(HH);
    if (nh <= 0x34) {                                         /* $7630: down: explosion, gone, 10 pickups */
      V16(HB) = 0xFFFF;
      heli_boom(12, 6);
      if (V16(HPASS)) snd_vol(V16(HV), 0); else snd_stop(V16(HV));   /* $763F */
      u16 drop = 0;                                           /* $7652: no drop once the quota is used up (APPLE IIGS rules; the SEGA 32X rules drop anyway) */
      if ((short)V16(QUOTA) >= 0) drop = 1;
      if (V16(HITRULE) == 0) drop = 1;
      if (drop) {
        u16 i;
        for (i = 0; i < 10; i++) {                            /* $5D59 kind from the drop table, $5D7D */
          u16 r = rnd(), k, thr = 0xFFFF, kind = 6, row = pk_row();
          for (k = 0; k < 9; k++) { u16 pc = PKPCT[row][k]; if (pc) thr -= (u16)(pc * 655); if (r >= thr) { kind = k; break; } }
          pk_spawn(kind, HS(HX) + 0x1E, HS(HH) - 16, HS(HY));
        }
      }
      return;
    }
    V16(HH) = (u16)nh;
    fx_spawn(5, HS(HX) + 0x1E, nh + 0x12, HS(HY) + 4);       /* smoke */
    V16(HPIT) = V16(HPIT) + 2; snd_freq(V16(HV), V16(HPIT));  /* $761E: the pitch rises while it falls */
    return;
  } else {                                                    /* flying left: attacks while in view */
    if (vis) {
      if ((short)V16(HTGT) < 0) V16(HTGT) = H72F5[(rnd() >> 1) & 7];   /* $772E */
      u16 r = rnd(); short wnd = HS(HWAND);
      if (r >= 0xE000) { wnd = H72ED[(r >> 1) & 3]; V16(HWAND) = (u16)wnd; }
      if (wnd) {
        short ny = wnd + HS(HY), lim = (short)LVB - 8, top = (short)V16(HEC);
        if (ny < top) ny = top;
        if (ny >= lim) ny = lim;
        V16(HY) = (u16)ny;
      }
      heli_attack();
    }
    V16(HBURST) = V16(HBURST) - 1;
    short x = HS(HX) - 10; V16(HX) = (u16)x;
    if (vis == 0) { if (x < 0) heli_turn(); else if (x < cb) heli_turn(); }
  }
  /* $7501: the height eases to the wanted one, never below the depth line */
  { short t = (short)(V16(HTGT) & 0x7FFF), h = HS(HH);
    if (t != h) {
      short diff = t - h, st = (short)(s8)(u8)(((u16)diff) >> 2);
      if (st == 0) st = 1;
      if (st < 0) heli_pdown(); else heli_pup();              /* $7533 */
      short nh = h + st;
      if (nh >= HS(HY)) { nh = HS(HY); V16(HTGT) = (u16)nh; }
      V16(HH) = (u16)nh;
    } }
  if (vis == 0) return;
  /* $7543: hit by the player's missiles (type 3) or bazooka shells (type 5) */
  { u16 k;
    for (k = 0; k < OBN; k++) {
      u16 kind = OW(k, 0);
      if (kind == 0) continue;
      if (kind & 0x8000) continue;
      u16 ty = kind & 7;
      if (ty != 3) { if (ty != 5) continue; }
      if (OW(k, 18)) continue;
      u16 dx = OW(k, 2) - V16(HX);
      if (dx < 16) continue;
      if (dx >= 60) continue;
      short dy = (short)OW(k, 6) - HS(HY);
      if (dy >= 8) continue;
      if (dy <= -8) continue;
      if ((short)OW(k, 4) + 44 < HS(HH)) continue;
      ob_impact(k);
      V16(SCORE) = V16(SCORE) + 10000;                       /* $E754 twice with 5000 */
      V16(HBURST) = 0xFFFF; V16(HCRASH) = 0xFFFF; V16(HVZ) = 8; V16(HVX) = 10;
      heli_boom(8, 1);
      return;
    } }
}
static void heli_draw(long cam){
  if (HS(HB) < 0) return;
  short cbx = (short)V16(FXCX), hy = HS(HY);
  short line = hy - HS(HH); if (line < 3) line = 3;
  line += 12;
  short x = HS(HX);
  { u16 ph = V16(PHASE), fp = ph + 7 - 1; if (fp >= 7) fp -= 7;   /* between ticks: x moves smoothly (ticks on phase 1) */
    static const u8 F7[7] = {37, 73, 110, 146, 183, 219, 0};
    if (fp < 6) x = HS(HX0) + (short)(((long)(x - HS(HX0)) * F7[fp]) >> 8); }
  short camb = (short)(cam >> 16);
  u16 id = 4, i;
  if (HS(HDIR) < 0) { id = 0; if (HS(HCRASH) < 0) id = 8; }
  for (i = 0; i < 4; i++) {                                   /* body: 4 pieces, 32 bytes apart */
    short px = x + (i << 5), d = px - camb;
    if (d >= -32) { if (d < 128) dl_img(HLI + id + i, (short)((px << 1) - cbx), line, hy); }
  }
  if (HS(HBURST) >= 0) { short px = x + 0x18, d = px - camb; if (d >= -32) { if (d < 128) dl_img(HLI + 12, (short)((px << 1) - cbx), line, hy); } }
  { short rx = x; if (HS(HDIR) >= 0) rx += 0x16;              /* main rotor, 3 lines up */
    u16 r = V16(HROT) + 1; if (r >= 4) r = 0; V16(HROT) = r;
    for (i = 0; i < 3; i++) { short px = rx + (i << 5), d = px - camb; if (d >= -32) { if (d < 128) dl_img(HLI + HROTID[r] + i, (short)((px << 1) - cbx), line - 3, hy); } } }
  { short tx = x + 0x55, ty = hy;                             /* tail rotor, 1 line down; flying right it is 4 lines further back */
    if (HS(HDIR) >= 0) { tx = x - 2; ty = hy - 4; }
    u16 t = V16(HTAIL) + 1; if (t >= 6) t = 0; V16(HTAIL) = t;
    short d = tx - camb; if (d >= -32) { if (d < 128) dl_img(HLI + 0x19 + t, (short)((tx << 1) - cbx), line + 1, ty); } }
  { short s = 24 - (short)(((u16)(HS(HH) - 0x34)) >> 3);      /* shadows: kinds 14, 15, 15 at c + s, c - s, c ($61D3) */
    short c = x + 0x36, d;
    d = c + s - camb; if (d >= -16) { if (d < 0x90) sh_push((short)((d - 16) << 1), hy, 0x10 + 14); }
    d = c - s - camb; if (d >= -16) { if (d < 0x90) sh_push((short)((d - 16) << 1), hy, 0x10 + 15); }
    d = c - camb;     if (d >= -16) { if (d < 0x90) sh_push((short)((d - 16) << 1), hy, 0x10 + 15); } }
}
