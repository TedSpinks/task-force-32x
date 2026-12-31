/* The original's full-screen scenes as our own scripts (screen list command 1, SH-2 block 10, made by page/convert.js;
 * "record" below = a step of the script), each step at its time, with the original's hold at the hold record (a button ends it):
 *  scene 0, mission failed ($02:79D4): hold 100 passes of a 65536-loop (700 frames) or a button ($7A0B); then the
 *    high-score table or its name entry and the attract loop (attract.c at_gameover);
 *  scene 1, the arrival after a city is picked ($02:FD5B): the airport picture fades in, the jet lands, hold 316 frames
 *    or a button ($FE23), fade-out; then the city's first location. The picture is the same for every city (AP.PIC / AP.SPR);
 *    sounds ($02:FDB2-$FEF4): set 3 (AP.SND, with the city's own voice), one "pass" of the original's loop at a
 *    time from the pass times (ar_pass, tables/arrivaltimes.c): the jet's engine loop (sound 0) rising in volume by 3 a pass
 *    until pass $69, then falling, its pitch $50 dropping by 1 every second pass from pass $30 (not below $14); sounds 1 and 8 at the
 *    jet's steps 17 and 21 ($FEFF table, odd passes from $20); a voice (sound 2) at pass $8C; the city's voice (sound 3 + city) at
 *    pass $A5; all voices stopped at the end or when a button ends it ($8F28).
 *  scene 2, the final mission ($02:7EC1): after the fifth city, the yacht picture and its text fade in; the original
 *    leaves it up while the last city loads from disk, so the port holds it 900 frames or until a button, then
 *    cuts to black as the original and starts the last city.
 *  scene 3, the win ($02:7F1E): after the last city, the skyline and the closing text fade in; the original then waits
 *    for a button; then the second page (scene 5), then the high scores ($7BC3, attract.c).
 *  scene 5, the win's second page (the prize text): after a button on the first page; held until a button, fade-out.
 *  scenes 6-12 (attract.c): 6 the FANFARE logo, 7 attract_1, 8 attract_2, 9 title, 10 attract_3, 11 the table, 12 the
 *    name entry screen; 6-11 last as long as the original's (fl_len: the scripts' lengths, the last record held to the end).
 *  scene 9, the title: its sounds are the original's calls at their title frames (ts_ev = sc_tab[14],
 *    tables/titlesounds.c): sound 1 of set 0 (T.SND) at 639 with its volume rise and per-tick volume / pitch, explosions 1474-1647,
 *    all voices off at 1929; the list's location byte 0xEF selects the title's sound RAM.
 * Buttons: A, B, C or START. sc_tab[4] is the arrival's pass table, [13] the default high-score table. */
extern const void *const sc_tab[16];   /* [15] = the menu background (attract.c) */
/* gptr_sc.c; kept in RAM at 0xFF0F78 as hq_tab; [4] = ar_pass (arrival pass times) */
#define sc_r(k) ((const u16*)((const void *const *)V32(0xFF0F78))[k])
#define FL_SC  0xFF0F8A     /* scene number (see above) */
#define FL_HL  0xFF0F8C     /* hold length in frames */

#define FL_I   0xFF0F80     /* records shown */
#define FL_T   0xFF0F82     /* frames since the start (the hold not counted) */
#define FL_H   0xFF0F84     /* frames held */
#define FL_VB  0xFF0F86
#define FL_DONE 0xFF0F88
#define AR_J   0xFF0F8E     /* arrival: the engine's voice ($FEF7) */
#define AR_N   0xFF0F90     /* next pass ($FEF5) */
#define AR_V   0xFF0F92     /* engine volume ($FEF9) */
#define AR_P   0xFF0F94     /* engine pitch ($FEFB) */
#define AR_Y   0xFF0F96     /* step in the $FEFF table ($FEFD) */
#define TS_N   0xFF0F98     /* title: next event in ts_ev */
#define FL_SK  0xFF0F9C     /* arrival: frames since START skipped it (0 no): the picture fades out */
#define FL_PD  0xFF0F9E     /* arrival: pads last frame */
#define FL_FD  0xFF0F9A     /* fade step last sent (port: the logo's fade-in) */
static void snd_halt_all(void);
#ifndef AR_WVOL
#define AR_WVOL 500         /* the welcome voice's volume (the original's full volume is 255) */
#endif
#ifndef AR_CITY
#define AR_CITY 0xA8        /* the pass of the city's voice: the original's is $A5, right behind the welcome voice */
#endif
static const u16 AR_CVOL[5] = {424, 510, 439, 373, 510};   /* the cities' voices, evenly loud: the recordings differ by 3.5 dB, San Francisco's and
                                                              Washington's are the quietest and at full level */
static void ar_pass_body(u16 n){                           /* $FE96 (sounds only), $FE4D, $FE01-$FE20 */
  if (n >= 0x20) { if (n & 1) { u16 y = V16(AR_Y);
      if (y == 17) snd_play(3, 1);
      if (y == 21) snd_play(3, 8);
      y++; if (y >= 0x19) y--; V16(AR_Y) = y; } }
  { short v = (short)V16(AR_V);
    if (n < 0x69) { v += 3; if (v > 255) v = 255; } else { v -= 3; if (v < 0) v = 0; }
    V16(AR_V) = (u16)v; snd_vol(V16(AR_J), (u16)v); }
  if (n < 0x30) snd_freq(V16(AR_J), V16(AR_P));
  else if (n & 1) { u16 p = V16(AR_P) - 1; if (p < 0x14) p++; V16(AR_P) = p; snd_freq(V16(AR_J), p); }
  if (n == 0x8C) { u16 v = snd_play(3, 2);                  /* the voice before the city's */
    if (v < 8) sq_put(0x300 | v, AR_WVOL, 0, 0); }           /* port: as loud as the cities' voices on average */
  if (n == AR_CITY) { u16 v = snd_play(3, V16(0xFF0F0A) + 3);   /* $F4FB + 3: the city's voice */
    if (v < 8) { u16 cv = 510; if (V16(0xFF0F0A) < 5) cv = AR_CVOL[V16(0xFF0F0A)]; sq_put(0x300 | v, cv, 0, 0); } }   /* port: the original's full volume is 255 */
}
static void ar_sound(void){                                 /* the passes due by now (scene time with the hold counted) */
  const u16 *pt = sc_r(4);
  u16 now = V16(FL_T) + V16(FL_H), n = V16(AR_N);
  while (n < 231) {
    if (pt[n] > now) break;
    if (n == 0) { V16(AR_J) = snd_play(3, 0); V16(AR_V) = 0; V16(AR_P) = 0x50; V16(AR_Y) = 0; }   /* $FDB2 */
    ar_pass_body(n);
    n++;
    if (n == 231) snd_halt_all();                          /* $FE47 $8F28 */
  }
  V16(AR_N) = n;
}

static void ts_sound(void){                                 /* the title's sound calls due by now */
  const u16 *ev = sc_r(14);
  u16 n = V16(TS_N), now = V16(FL_T);
  for (;;) {
    const u16 *e = ev + (n << 1) + n;
    if (e[0] == 0xFFFF) break;
    if (e[0] > now) break;
    { u16 op = e[1] >> 8, v = e[1] & 7;
      if (op == 1) snd_play(0, e[2]);
      else if (op == 2) snd_stop(v);
      else if (op == 3) snd_vol(v, e[2]);
      else if (op == 4) snd_freq(v, e[2]);
      else if (op == 5) snd_halt_all(); }
    n++;
  }
  V16(TS_N) = n;
}
static u16 at_cmds(u32 a, u16 entry);
static u16 fl_len(u16 sc){                                  /* scenes without a hold: the scene's length in frames (0: ends with its last record) */
  if (sc == 6) return 811;
  if (sc == 7) return 866;
  if (sc == 8) return 122;
  if (sc == 9) return 1998;
  if (sc == 10) return 981;
  if (sc == 11) return 630;                                 /* 582 + the 48 black frames before the loop starts again */
  return 0;
}
static void fl_frame(void){
  const u16 *t = sc_r(V16(FL_SC));
  u16 n = t[1], h = t[2], i = V16(FL_I), want = 0xFFFF;
  u16 v = V16(VBL), e = v - V16(FL_VB);
  if (e == 0) return;                                      /* once a frame: the hold reads the pad, and a 6-button pad read again at once gives wrong buttons */
  V16(FL_VB) = v;
  if (e > 3) e = 3;
  if (V16(FL_SC) == 1 && i <= h && V16(FL_SK) == 0) {      /* the arrival before its hold: a new press of START skips it (the original only
                                                              reads buttons in the hold). Not before its first picture: the 32X still has HQ's */
    u16 pd = read_pad(), ne;
    if (V16(0xFF4140) == 1) pd |= rd_pad2();
    ne = pd & ~V16(FL_PD); V16(FL_PD) = pd;
    if (i) { if (ne & 0x80) { V16(FL_SK) = 1; V16(AR_N) = 231; snd_halt_all(); } }
  }
  if (V16(FL_SK)) { n = i; V16(FL_SK) = V16(FL_SK) + e; }  /* no more pictures: the fade below, then done */
  else if (i == h + 1 && V16(FL_H) < V16(FL_HL)) {             /* the hold */
    V16(FL_H) = V16(FL_H) + e;
    u16 pd = read_pad();
    if (V16(FL_SC) < 6) { if (V16(0xFF4140) == 1) pd |= rd_pad2(); }   /* the game's own screens (arrival, final mission, win): player 2's pad too while he plays */
    if (pd & 0xF0) { V16(FL_H) = V16(FL_HL); if (V16(FL_SC) == 1) { if (V16(AR_N) < 231) { V16(AR_N) = 231; snd_halt_all(); } } }   /* $FE23 -> $FE3C */
  } else V16(FL_T) = V16(FL_T) + e;
  if (V16(FL_SC) == 6) { if (V16(FL_T) >= 200) { if (V16(FL_T) < 606) V16(FL_T) = 606; } }   /* the logo at half length: 406 frames of its still picture skipped */
  while (i < n) {
    if (i == h + 1 && V16(FL_H) < V16(FL_HL)) break;
    if (t[3 + i] > V16(FL_T)) break;
    want = i; i++;
  }
  V16(FL_I) = i;
  if (V16(FL_SC) == 1) ar_sound();
  if (V16(FL_SC) == 9) ts_sound();
  u16 fd = 0;
  if (V16(FL_SC) == 6) {                                   /* port: the logo fades in over 42 frames, as long as its
                                                              fade-out (764-806); black while the picture unpacks (frames 0-118) */
    u16 tt = V16(FL_T);
    if (tt < 119) fd = 8;
    else if (tt < 161) fd = 8 - (((tt - 119) * 49) >> 8);
  }
  if (V16(FL_SK)) { fd = V16(FL_SK) >> 1; if (fd > 8) fd = 8; }
  if (want != 0xFFFF || V16(SQN) != 0 || fd != V16(FL_FD)) {
    V16(FL_FD) = fd;
    u16 id = V16(N_ID) + 1, nw, w0; if (id == 0) id = 1;
    V16(N_ID) = id;
    u16 lb = V16(CURLOC), nc = 0;
    if (V16(FL_SC) == 1) lb = 0xF0 + V16(0xFF0F0A);         /* the arrival's sound RAM for this city (slave: images after the screens') */
    if (V16(FL_SC) == 9) lb = 0xEF;                         /* the title's */
    if (want != 0xFFFF) { V16(CMD) = 1; V16(CMD + 2) = t[0] + want; nc = 2;
      if (V16(FL_SC) >= 11) nc += at_cmds(CMD + nc + nc, V16(FL_SC) - 11); }   /* the table's own lines over the picture (attract.c) */
    V16(0xFF6000) = id; V16(0xFF6002) = 0xFFFF; V16(0xFF6004) = nc; V16(0xFF6006) = lb | (fd << 8); V16(0xFF6008) = 0;
    nw = 5 + nc; nw += snd_flush(0xFF6000 + nw + nw);
    while (nw & 3) { V16(0xFF6000 + nw + nw) = 0; nw++; }
    send_list(nw);
    w0 = V16(VBL);
    while (V16(COMM2_) != id) { if ((u16)(V16(VBL) - w0) > 20) break; }
  }
  if (V16(FL_SK)) { if (V16(FL_SK) >= 18) V16(FL_DONE) = 1; }
  else if (i >= n) {                                            /* the last record shown and no hold left on it */
    if (i == h + 1) { if (V16(FL_H) >= V16(FL_HL)) V16(FL_DONE) = 1; }
    else if (V16(FL_T) >= fl_len(V16(FL_SC))) V16(FL_DONE) = 1;
  }
}

static void fl_start(u16 sc){
  V32(0xFF0F78) = (u32)sc_tab;
  V16(FL_SC) = sc; V16(FL_HL) = 700;
  if (sc == 0 || sc == 3) snd_halt_all();                   /* $4264 / $4273: death and win stop every voice */
  if (sc == 1) V16(FL_HL) = 316;
  if (sc == 2) V16(FL_HL) = 900;
  if (sc == 3) V16(FL_HL) = 0x7FFF;                        /* until a button */
  if (sc == 5) V16(FL_HL) = 0x7FFF;
  V16(GMODE) = 3;
  vreg(1, 0x34);
  V16(FL_I) = 0; V16(FL_T) = 0; V16(FL_H) = 0; V16(FL_VB) = V16(VBL); V16(FL_DONE) = 0; V16(AR_N) = 0; V16(TS_N) = 0; V16(FL_FD) = 0; V16(FL_SK) = 0; V16(FL_PD) = 0xFFFF;
}
static void fl_enter(void){ pts_off(); fl_start(0); }   /* pts_off: agents.c */
