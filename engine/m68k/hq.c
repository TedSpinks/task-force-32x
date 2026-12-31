/* HQ city-select screen ($02:F50A) and the game's city order ($40B7, $414A) on the 32X.
 * The 68000 follows the original's routine tick by tick; the SH-2 keeps a copy of the IIGS screen and applies the drawing commands
 * of each screen list (sh2/main.c scene_cmds). A tick is one pass of the original's wait loop ($F5C4/$F5D5: 8192 x DEY/BNE plus $F664).
 * Time is counted in 1/20 frame: a tick 16 (0.8 frame), a skyline copy with its two $F664 calls 30, a glyph 3 more (measured on the
 * original: 84 characters of SF in 148 frames, 8 copies in 12 frames, 20 ticks in 16 frames). Every 16th $F664 call blinks the five
 * map markers and reads the stick and buttons; only those reads can end a wait.
 * Data: tables/hqtext.c. Sounds ($9073 1,0 / 1,1) from the HQ screen's own sound RAM (list location byte 0xFE).
 * There is no music: $F510 ($8B5B 3) loads files and $8EF2 halts the voices. */
extern const void *const hq_tab[8];   /* gptr_hq.c; its address is kept in RAM at 0xFF0F70 (tab_init) so that the screen code needs no
                                        PC-relative reference: the 68000 code has little room left within +-32 KB of the pointer tables */
#define hq_tab_r ((const void *const *)V32(0xFF0F70))
#define hq_str    ((const u8*)hq_tab_r[0])
#define hq_gidx   ((const u8*)hq_tab_r[1])
#define hq_gw     ((const u8*)hq_tab_r[2])
#define hq_rnd    ((const u8*)hq_tab_r[3])
#define hq_name   ((const u16*)hq_tab_r[4])
#define hq_crisis ((const u16*)hq_tab_r[5])
#define hq_status ((const u16*)hq_tab_r[6])
#define hq_mark   ((const u16*)hq_tab_r[7])
extern const void *const cn_tab[11];
static void send_list(u16 n);
static u16 snd_flush(u32 a);
static u16 read_pad(void); static u16 rd_pad2(void);
static void loc_load(void);
static void fl_start(u16 sc);

#define GMODE  0xFF0F00     /* 0 play, 1 HQ screen */
#define HQ_ST  0xFF0F02     /* $F4FF: state of the five cities, bytes (0 not yet, 1 crisis, 2 done) */
#define HQ_DONE 0xFF0F08    /* $F504: cities done */
#define HQ_CITY 0xFF0F0A    /* $F4FB: city shown */
#define HQ_RA  0xFF0F0C     /* $AA: random table index */
#define HQ_S   0xFF0F0E     /* step of the screen routine */
#define HQ_W   0xFF0F10     /* ticks left in the current wait */
#define HQ_AB  0xFF0F12     /* 1: the wait ends on input ($F5C4) */
#define HQ_ACC 0xFF0F14     /* time accumulator, 1/20 frame (signed) */
#define HQ_T74 0xFF0F16     /* $F974 tick counter */
#define HQ_T76 0xFF0F18     /* $F976 blink phase */
#define HQ_DIR 0xFF0F1A     /* $F97A: 4 left, 6 right, 0 */
#define HQ_BTN 0xFF0F1C     /* $F97C: bit 7 button */
#define HQ_IN  0xFF0F1E     /* carry of the last $F664 */
#define HQ_N   0xFF0F20     /* command words in this frame's list */
#define HQ_FADE 0xFF0F22    /* 0 full colour .. 8 black */
#define HQ_STR 0xFF0F24     /* wipe stride */
#define HQ_WC  0xFF0F26     /* wipe city */
#define HQ_NX  0xFF0F28     /* step after the wipe */
#define HQ_P   0xFF0F2A     /* text: offset in hq_str */
#define HQ_SEG 0xFF0F2C     /* text: segment (0 name, 1 status, 2 crisis details) */
#define HQ_B   0xFF0F2E     /* text: line byte offset ($1E - $2000) */
#define HQ_X   0xFF0F30     /* text: pixel x ($1C) */
#define HQ_C   0xFF0F32     /* text: colour word ($10) */
#define HQ_CUR 0xFF0F34     /* cursor word offset while on */
#define HQ_GO  0xFF0F36     /* 1: leave the screen this frame (city picked); 2: for the main menu (B) */
#define HQ_ID  0xFF0F38     /* id of the last screen list sent */
#define HQ_VB  0xFF0F3A     /* VBL count at the last screen frame */
#define HQ_PAD 0xFF0F3C     /* the pad this frame (read once a frame in hq_frame) */
#define HQ_NEW 0xFF0F3E     /* new presses not yet taken (port: no wait for the 16th tick) */
#define HQ_P1  0xFF41F4     /* pad 1 / pad 2 last frame, HQ_EX 1 = B: back to the main menu */
#define HQ_P2  0xFF41F6
#define HQ_EX  0xFF41F8
#define CMD    (0xFF6000 + 10)

/* frames still in flight are applied by the V-int with the current location's tables: change the location only when none is left */
static void loc_quiet(void){ dl_flush(); rdy_none(); }     /* a held list is sent first (draw.c) */
static void hq_cmd(u16 v){ u16 n = V16(HQ_N); if (n < 400) { V16(CMD + n + n) = v; V16(HQ_N) = n + 1; } }
static u16 hq_state(u16 c){ return V8(HQ_ST + c); }

/* $A60E random table walk ($40D4) */
static u16 hq_rand(void){
  short y = (short)V16(HQ_RA);
  short n = y - 1;
  if (n < 0) n = 0x1FE;
  V16(HQ_RA) = (u16)n;
  return hq_rnd[y];
}
/* $4127: one more city in crisis */
static void hq_pick(void){
  u16 r;
  for (;;) {
    r = hq_rand() & 7;
    if (r >= 5) continue;
    if (hq_state(r) != 0) continue;
    V8(HQ_ST + r) = 1;
    return;
  }
}
/* $40B7: before the HQ screen, new crises */
static void hq_crises(void){
  u16 c = 0, k, t;
  for (k = 0; k < 5; k++) if (hq_state(k) == 1) c++;
  if (c == 0 && V16(HQ_DONE) == 0) {
    short n = (short)(hq_rand() & 3) - 1;
    if (n < 1) n = 1;                                      /* port: at least 2 cities at the start (the original: 1-3) */
    do { hq_pick(); n--; } while (n >= 0);
    return;
  }
  t = c + V16(HQ_DONE);
  if (t >= 5) return;
  { short a = (short)(hq_rand() & 3);
    if (a == 0) { if (c == 0) a = 1; }
    for (;;) {
      a--;
      if (a < 0) return;
      hq_pick();
      t++;
      if (t >= 5) return;
    } }
}

/* $F664: one tick; every 16th the markers blink and the stick and buttons are read (carry = any input) */
static void hq_f664(void){
  u16 t = V16(HQ_T74) + 1, y, r;
  V16(HQ_T74) = t;
  V16(HQ_IN) = 0;
  if ((t & 15) != 15) return;
  for (y = 0; y < 5; y++) {
    u16 s = hq_state(y), a, x, v;
    if (s == 0) { a = 0xFF0F; x = 0; }
    else if (s == 1) { a = 0xCC0C; x = 0; }
    else { a = 0x7707; x = 0x7707; }
    if (y == V16(HQ_CITY)) x = 0x1101;
    v = x; if (V16(HQ_T76) & 1) v = a;
    for (r = 0; r < 3; r++) { hq_cmd(7); hq_cmd(hq_mark[y] + r * 0xA0); hq_cmd(0x00F0); hq_cmd(v); }
  }
  V16(HQ_T76) = V16(HQ_T76) + 1;
  { u16 p = V16(HQ_PAD), d = 0, b = 0;
    if (p & 0x04) d = 4;                                   /* left */
    if (p & 0x08) d = 6;                                   /* right */
    if (p & 0xC0) b = 0x80;                                /* A, START: the IIGS button (B leaves, C does nothing) */
    V16(HQ_DIR) = d; V16(HQ_BTN) = b;
    if (d) { V16(HQ_IN) = 1; V16(HQ_NEW) = 0; }            /* port: a press seen here is not taken again (hq_newpress) */
    if (b) { V16(HQ_IN) = 1; V16(HQ_NEW) = 0; } }
}
/* port: the original reads the stick only on every 16th tick (above), so a press waited up to 13 frames. A new
   press is taken at once whenever the routine is in a wait that input ends; one made while it is not (skyline wipe) waits for that. */
static void hq_newpress(void){
  u16 nw = V16(HQ_NEW), d = 0, b = 0;
  if (nw == 0) return;
  if (V16(HQ_AB) == 0) return;
  V16(HQ_NEW) = 0;
  if (nw & 0x04) d = 4;
  if (nw & 0x08) d = 6;
  if (nw & 0xC0) b = 0x80;
  if (d == 0) { if (b == 0) return; }
  V16(HQ_DIR) = d; V16(HQ_BTN) = b; V16(HQ_IN) = 1;
}

enum { S_TXT0, S_FADEIN, S_WIPE, S_W150, S_CITY, S_TXT, S_TXTN, S_CUROFF, S_WAIT20, S_INPUT, S_GO0, S_GO1, S_GO2, S_FADEOUT };
static void hq_wipe(u16 city, u16 next){
  hq_cmd(3);                                               /* $F63C: $F886, sound 1,1, then 8 copies at strides $3C-$4A */
  snd_play(1, 1);
  V16(HQ_WC) = city; V16(HQ_STR) = 0x3C; V16(HQ_NX) = next;
  hq_cmd(2); hq_cmd(city); hq_cmd(0x3C);
  V16(HQ_W) = 2; V16(HQ_AB) = 0; V16(HQ_S) = S_WIPE;
}
static void hq_wait(u16 n, u16 ab, u16 next){ V16(HQ_W) = n; V16(HQ_AB) = ab; V16(HQ_S) = next; }
static u16 hq_seg(u16 s){                                  /* $F5E4 text segments of the shown city */
  u16 c = V16(HQ_CITY), st = hq_state(c);
  if (s == 0) return hq_name[c];
  if (st == 1) { if (s == 1) return hq_status[1]; if (s == 2) return hq_crisis[c]; return 0xFFFF; }
  if (s == 1) { if (st == 2) return hq_status[2]; return hq_status[0]; }
  return 0xFFFF;
}

/* runs the routine from the current step until it waits */
static void hq_run(void){
  for (;;) {
    u16 s = V16(HQ_S);
    if (s == S_WIPE) {
      u16 st = V16(HQ_STR) + 2;
      V16(HQ_STR) = st;
      if (st < 0x4C) { hq_cmd(2); hq_cmd(V16(HQ_WC)); hq_cmd(st); V16(HQ_W) = 2; return; }
      V16(HQ_S) = V16(HQ_NX);
      continue;
    }
    if (s == S_W150) { snd_play(1, 0); hq_wait(150, 0, S_CITY); return; }  /* $F533 sound 1,0; $F53C */
    if (s == S_CITY) { hq_wipe(V16(HQ_CITY), S_WAIT20); return; }   /* $F542 */
    if (s == S_WAIT20) {                                   /* $F548 wait 20, then the text */
      V16(HQ_SEG) = 0; V16(HQ_P) = hq_seg(0); V16(HQ_B) = 0x1E25; V16(HQ_X) = 0; V16(HQ_C) = 0x7777;
      hq_wait(20, 0, S_TXT0); return;
    }
    if (s == S_TXT0) { V16(HQ_DIR) = 0; V16(HQ_S) = S_TXT; continue; }   /* $F54E STZ $F97A */
    if (s == S_TXT) {                                      /* $F8AA */
      u16 p = V16(HQ_P);
      u8 ch = hq_str[p];
      V16(HQ_P) = p + 1;
      if (ch == 0) {
        u16 g = V16(HQ_SEG) + 1, a = hq_seg(g);
        V16(HQ_SEG) = g;
        if (a == 0xFFFF) { hq_wait(20, 1, S_INPUT); return; }   /* $F554 */
        V16(HQ_P) = a; V16(HQ_C) = 0x7777;
        continue;
      }
      if (ch == 0x8D) { V16(HQ_B) = V16(HQ_B) + 0x320; V16(HQ_X) = 0; continue; }
      if (ch == 0xA0) { V16(HQ_X) = V16(HQ_X) + 3; continue; }
      if (ch == 0xE7) { V16(HQ_C) = 0x7777; continue; }
      if (ch == 0xF2) { V16(HQ_C) = 0xCCCC; continue; }
      { u16 x = V16(HQ_X), g = hq_gidx[ch], o, c = V16(HQ_C);
        if (x == 0) snd_play(1, 0);                        /* $F8DF: a line's first character */
        hq_cmd(4); hq_cmd(V16(HQ_B)); hq_cmd(x); hq_cmd(g); hq_cmd(c);
        x += hq_gw[g]; V16(HQ_X) = x;
        V16(HQ_ACC) = V16(HQ_ACC) - 3;                     /* the glyph's own time */
        o = V16(HQ_B) + (x >> 1) + 0x1E0; V16(HQ_CUR) = o;    /* $F933 cursor */
        hq_cmd(5); hq_cmd(o);
        if (x & 1) { hq_cmd(0x00F0); hq_cmd(0x7707 & c); } else { hq_cmd(0x0F00); hq_cmd(0x7077 & c); }
        hq_wait(2, 1, S_CUROFF); return; }
    }
    if (s == S_CUROFF) { hq_cmd(6); hq_cmd(V16(HQ_CUR)); V16(HQ_S) = S_TXT; continue; }
    if (s == S_INPUT) {                                    /* $F55A after a wait that ended */
      if (V16(HQ_BTN) & 0x80) {
        if (hq_state(V16(HQ_CITY)) == 1) { hq_cmd(3); hq_wait(20, 0, S_GO0); return; }   /* $F56D */
        V16(HQ_S) = S_CITY; continue;                      /* $F599 */
      }
      { u16 d = V16(HQ_DIR);
        if (d == 0) { hq_wait(20, 1, S_INPUT); return; }    /* $F59F -> $F554 */
        if (d == 6) { u16 c = V16(HQ_CITY) + 1; if (c >= 5) c = 0; V16(HQ_CITY) = c; }
        else { short c = (short)V16(HQ_CITY) - 1; if (c < 0) c = 4; V16(HQ_CITY) = (u16)c; }
        V16(HQ_S) = S_CITY; continue; }
    }
    if (s == S_GO0) { hq_wipe(5, S_GO1); return; }         /* $F576 */
    if (s == S_GO1) { snd_play(1, 0); hq_wait(150, 0, S_GO2); return; }    /* $F57C sound 1,0; $F585 */
    if (s == S_GO2) { V16(HQ_FADE) = 0; V16(HQ_S) = S_FADEOUT; V16(HQ_W) = 0; return; }
    return;
  }
}

/* one tick: $F664, then the wait; an input ends a $F5C4 wait at once (the text: cursor off first, $F8FC) */
static void hq_tick(void){
  u16 s = V16(HQ_S);
  if (V16(HQ_NEW)) {                                       /* port: a new press during a city's skyline wipe or the
                                                              20-tick pause after it acts at once, as if the text were already typing */
    u16 cut = 0;
    if (s == S_WIPE) { if (V16(HQ_NX) == S_WAIT20) cut = 1; }
    if (s == S_TXT0) cut = 1;
    if (cut) {
      V16(HQ_AB) = 1; V16(HQ_IN) = 0; hq_newpress();
      if (V16(HQ_IN)) { V16(HQ_W) = 0; V16(HQ_AB) = 0; V16(HQ_S) = S_INPUT; hq_run(); return; }
      V16(HQ_AB) = 0;
    }
  }
  if (s == S_FADEIN) {
    hq_f664();
    if (V16(HQ_FADE)) V16(HQ_FADE) = V16(HQ_FADE) - 1;
    else { hq_wipe(5, S_W150); }
    return;
  }
  if (s == S_WIPE) { hq_f664(); hq_f664(); hq_run(); return; }   /* $F653: two $F664 after each copy, no wait */
  if (s == S_FADEOUT) {
    hq_f664();
    if (V16(HQ_FADE) < 8) V16(HQ_FADE) = V16(HQ_FADE) + 1; else V16(HQ_GO) = 1 + V16(HQ_EX);
    return;
  }
  hq_f664();
  hq_newpress();
  if (V16(HQ_AB) && V16(HQ_IN)) {
    V16(HQ_W) = 0; V16(HQ_AB) = 0;
    if (s == S_CUROFF) { hq_cmd(6); hq_cmd(V16(HQ_CUR)); }
    V16(HQ_S) = S_INPUT;
    hq_run();
    return;
  }
  if (V16(HQ_W)) V16(HQ_W) = V16(HQ_W) - 1;
  if (V16(HQ_W) == 0) hq_run();
}

/* one Genesis frame of the HQ screen: its ticks, then the screen list */
static void hq_frame(void){
  u16 id, nw, t;
  V16(HQ_N) = 0;
  { u16 p = read_pad(), q = rd_pad2(), e;                  /* once a frame (6-button pads) */
    if (V16(0xFF4142) != 1) p = 0;                         /* the pads of the agents who are playing (P1ST, P2ST) */
    if (V16(0xFF4140) != 1) q = 0;
    e = (p & ~V16(HQ_P1)) | (q & ~V16(HQ_P2));             /* each pad's own new presses */
    V16(HQ_P1) = p; V16(HQ_P2) = q;
    V16(HQ_NEW) = V16(HQ_NEW) | (e & 0xCC); V16(HQ_PAD) = p | q;   /* LEFT, RIGHT, A, START; C does nothing */
    if (e & 0x10) { if (V16(HQ_EX) == 0) { u16 s = V16(HQ_S), go = 0;   /* B: fade out and back to the main menu, unless a city was picked */
      if (s >= S_GO0) go = 1;
      if (s == S_WIPE) { if (V16(HQ_NX) == S_GO1) go = 1; }
      if (go == 0) { V16(HQ_EX) = 1; V16(HQ_S) = S_FADEOUT; V16(HQ_W) = 0; V16(HQ_AB) = 0; V16(HQ_NEW) = 0; } } } }
  { u16 v = V16(VBL), e = v - V16(HQ_VB);              /* the time of every frame since the last one (a list can take two) */
    V16(HQ_VB) = v;
    if (e > 3) e = 3;
    while (e--) V16(HQ_ACC) = V16(HQ_ACC) + 20; }
  for (;;) {
    short a = (short)V16(HQ_ACC), cost = 16;
    if (V16(HQ_S) == S_WIPE) cost = 30;
    if (a < cost) break;
    V16(HQ_ACC) = (u16)(a - cost);
    hq_tick();
    if (V16(HQ_GO)) break;
  }
  id = V16(N_ID) + 1; if (id == 0) id = 1;
  V16(N_ID) = id;
  nw = V16(HQ_N);
  V16(0xFF6000) = id; V16(0xFF6002) = 0xFFFF; V16(0xFF6004) = nw; V16(0xFF6006) = (V16(HQ_FADE) << 8) | 0xFE;   /* 0xFE: the HQ sound RAM */ V16(0xFF6008) = 0;
  nw += 5;
  nw += snd_flush(0xFF6000 + nw + nw);
  while (nw & 3) { V16(0xFF6000 + nw + nw) = 0; nw++; }
  send_list(nw);
  V16(HQ_ID) = id;
  t = V16(VBL);
  while (V16(COMM2_) != id) { if ((u16)(V16(VBL) - t) > 20) break; }   /* shown before the next one: no command is lost */
}

static void hq_enter(void){
  pts_off();                                                /* the points sprites hidden (agents.c) */
  hq_crises();
  { u16 k, c = V16(HQ_CITY);                               /* port: start on a city in crisis, the first one from the
                                                              city shown on (the original keeps $F4FB, often a city just finished) */
    for (k = 0; k < 5; k++) { if (hq_state(c) == 1) break; c++; if (c >= 5) c = 0; }
    if (k < 5) V16(HQ_CITY) = c; }
  V16(GMODE) = 1;
  vreg(1, 0x34);                                           /* Genesis display off: the 32X picture alone */
  V16(HQ_FADE) = 8; V16(HQ_ACC) = 0; V16(HQ_VB) = V16(VBL); V16(HQ_GO) = 0; V16(HQ_T76) = 0;
  V16(HQ_PAD) = 0; V16(HQ_P1) = 0xFFFF; V16(HQ_P2) = 0xFFFF; V16(HQ_EX) = 0; V16(HQ_NEW) = 0;                    /* buttons held from the screen before are no presses */
  V16(HQ_N) = 0;
  hq_cmd(8); hq_cmd(0); hq_cmd(3);                                    /* the room ($ACD4), monitor empty while it fades in ($C235) */
  V16(HQ_S) = S_FADEIN; V16(HQ_W) = 0; V16(HQ_AB) = 0;
  { u16 id = V16(N_ID) + 1, nw; if (id == 0) id = 1; V16(N_ID) = id;
    nw = V16(HQ_N);
    V16(0xFF6000) = id; V16(0xFF6002) = 0xFFFF; V16(0xFF6004) = nw; V16(0xFF6006) = (8 << 8) | 0xFE; V16(0xFF6008) = 0;
    nw += 5; while (nw & 3) { V16(0xFF6000 + nw + nw) = 0; nw++; }
    send_list(nw);
    { u16 t = V16(VBL);                                     /* shown before the next list (as hq_frame): the 32X draws only the newest list, and
                                                              a skipped room command left COMM-NET's laptop under the monitor */
      while (V16(COMM2_) != id) { if ((u16)(V16(VBL) - t) > 20) break; } } }
}

/* the first ROM location of city c */
static u16 city_loc(u16 c){
  u16 k, n = ((const u16*)gptr[35])[0];
  for (k = 0; k < n; k++) if (hc_city[k] == c) return k;
  return 0;
}

/* $444E, a city's first location: health $5000, the first weapon slot current and, except in the last city ($F504 = 5),
   $D36B: every weapon whose $D3DF flag is set (pistol 0, 1, 3, 5) gets ammo 100, the others are dropped once empty, and the slots
   close up in order */
static void city_start(void){
  u16 s, y = 0;
  V16(HEALTH) = 5000; V16(HSHOW) = 5000; hud_set(5000); V16(HLASTH) = 5000;
  V16(WCUR) = 0;
  if (V16(HQ_DONE) >= 5) return;
  for (s = 0; s < 6; s++) {
    u16 w = V16(WSLOT + 2*s);
    if (w == 0xFFFF) continue;
    if (w == 0 || w == 1 || w == 3 || w == 5) V16(WAMMO + 2*s) = 100;
    else if (V16(WAMMO + 2*s) == 0) V16(WSLOT + 2*s) = 0xFFFF;
  }
  for (s = 0; s < 6; s++) {
    if (V16(WSLOT + 2*s) == 0xFFFF) continue;
    while (y < s) { if (V16(WSLOT + 2*y) == 0xFFFF) break; y++; }
    if (y < s) { V16(WSLOT + 2*y) = V16(WSLOT + 2*s); V16(WAMMO + 2*y) = V16(WAMMO + 2*s); V16(WSLOT + 2*s) = 0xFFFF; }
  }
}
static void sv_write(void); static void sv_clear(void); static void sv_hq(u16 m);   /* save.c */
static void p2_citystart(void); static void p2_newgame(u16 two);   /* agents.c */
static void hq_leave(void){                                /* $41D7: the picked city's first location */
  V16(GMODE) = 0;
  loc_quiet(); V16(CURLOC) = city_loc(V16(HQ_CITY));
  V16(DFADE) = 0; V16(DFADES) = 0;
  loc_load();
  VDPC32 = 0xC0000000UL | (0x40UL << 16); call_copy_l((const void*)gptr[G_HUDPAL], 8);
  city_start();                                             /* $444E: health and weapons for the city */
  p2_citystart();                                           /* player 2's too (agents.c) */
  hud_icon();
  sv_write();                                               /* the area's start is saved */
  V16(PADPREV) = 0xFFFF;                                   /* buttons still held from the screen are no new presses */
  vreg(1, 0x74);
}

static void at_keep(u16 badges); static void p2_keep(u16 d); static u16 p2_badges(u16 d);
static void new_game(void){                                /* $41B5 game start: no city done, none in crisis */
  u16 k;
  V32(0xFF0F70) = (u32)hq_tab; V32(0xFF0F74) = (u32)cn_tab;   /* tab_init */
  for (k = 0; k < 6; k++) V8(HQ_ST + k) = 0;
  V16(HQ_DONE) = 0; V16(HQ_CITY) = 0; V16(0xFF4136) = 0;   /* SV_2P (save.c) */
  V16(HQ_RA) = (V16(VBL) + V16(RNG)) & 0x1FE;
  V16(LEHP) = 4280;
  for (k = 0; k < 6; k++) V8(SCD + k) = 0;                 /* $4421 / $E72B: the score of a new game */
  V16(SCORE) = 0; hud_score();                              /* (an attract demo's score stayed on the panel until the first points) */
  p2_newgame(V16(0xFF412A));                                /* agents.c: DUAL AGENT MISSION = both playing (MODE2P, attract.c) */
  V16(WINIT) = 0;                                           /* the pistol only (game.c, at the first area): the weapons of a game left with EXIT TO MENU or DROP OUT, or of an attract demo, stayed */
  hq_enter();
}

/* a city's last location was left ($414A): the next crisis at HQ, the last city after five, a new game after the last city */
static void city_done(void){
  u16 c = hc_city[V16(CURLOC)];
  if (c >= 5) { sv_clear(); p2_keep(6); at_keep(p2_badges(6)); fl_start(3); return; }   /* the game is over: no save */        /* $4270: the win screen ($7F1E, scenes.c), then the high scores (attract.c) */
  V8(HQ_ST + c) = 2;
  V16(HQ_DONE) = V16(HQ_DONE) + 1;
  if (V16(HQ_DONE) >= 5) { sv_hq(0xFD); fl_start(2); return; }   /* $423E: the final mission screen ($7EC1, scenes.c), then the last city;
                                                                    port: RESUME comes back here */
  sv_hq(0xFE);                                              /* port: RESUME comes back to the conference room */
  hq_enter();
}
static void final_leave(void){                             /* $423E -> $41D1: the last city's first location */
  V16(GMODE) = 0;
  loc_quiet(); V16(CURLOC) = city_loc(5);
  V16(DFADE) = 0; V16(DFADES) = 0;
  loc_load();
  VDPC32 = 0xC0000000UL | (0x40UL << 16); call_copy_l((const void*)gptr[G_HUDPAL], 8);
  city_start();                                             /* $444E: health 5000 (no refill in the last city) */
  p2_citystart();
  hud_icon();
  sv_write();
  V16(PADPREV) = 0xFFFF;
  vreg(1, 0x74);
}
