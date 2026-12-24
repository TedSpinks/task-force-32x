/* COMM-NET screen between locations ($02:F99E) on the 32X. Same split as the HQ screen (hq.c): the 68000 follows
 * the original's sequence and its text routine $E351, the SH-2 draws (screen list commands 7-11).
 * Sounds from COMM-NET's own sound RAM (set 2): 2,0 before the BIOS line, 2,1 after it, the key click 2,6 for every
 * character of a text printed with the $FB4F callback (all but the red answers), and 2,2-2,5 from $FB0E in the red answers' waits.
 * Time is counted in 1/20 frame (measured on the original): a $E403 wait 49 (24 of them: 59 frames, the BIOS line's
 * cursor blinks), a $FC59 wait 33 ($4000 against $6000 loops), a $FB0E delay ($FD47 loops) $FD47 / 512 + $FD47 / 4096, a fade step 16. ESC ends the screen in the original ($FAE5); START does here. The text is in tables/commnettext.c. */
extern const void *const cn_tab[11];   /* gptr_cn.c; its address is kept in RAM at 0xFF0F74 (tab_init) so that the screen code needs no
                                        PC-relative reference: the 68000 code has little room left within +-32 KB of the pointer tables */
#define cn_tab_r ((const void *const *)V32(0xFF0F74))
#define cn_str   ((const u8*)cn_tab_r[0])
#define cn_fixed ((const u16*)cn_tab_r[1])
#define cn_green ((const u16*)cn_tab_r[2])
#define cn_red   ((const u16*)cn_tab_r[3])
#define cn_nloc  ((const u16*)cn_tab_r[4])
#define cn_finr  ((const u16*)cn_tab_r[5])
#define cn_fing  ((const u16*)cn_tab_r[6])
#define cn_gidx  ((const u8*)cn_tab_r[7])
#define cn_fd49  ((const u16*)cn_tab_r[8])
#define cn_panel ((const u16*)cn_tab_r[9])
#define cn_leds  ((const u16*)cn_tab_r[10])

#define CN_PH   0xFF0F40    /* phase: 0 fade in, 1 sequence, 2 text, 3 fade out, 4 done */
#define CN_STEP 0xFF0F42    /* sequence step */
#define CN_W    0xFF0F44    /* waits left */
#define CN_WK   0xFF0F46    /* wait kind: 0 $FC59, 1 $E403 */
#define CN_CB   0xFF0F48    /* $E403 callback: 0 none, 1 $FAF6 LEDs, 2 $FB0E LEDs and delays */
#define CN_TS   0xFF0F4A    /* text sub-step */
#define CN_P    0xFF0F4C    /* text: offset in cn_str */
#define CN_X    0xFF0F4E    /* text: position (byte offset) */
#define CN_LINE 0xFF0F50    /* text: line start ($1C) */
#define CN_COL  0xFF0F52    /* text: colour word */
#define CN_PRE  0xFF0F54    /* cursor blinks before */
#define CN_POST 0xFF0F56    /* cursor blinks after */
#define CN_I    0xFF0F58    /* final messages: index */
#define CN_FADE 0xFF0F5A
#define CN_ACC  0xFF0F5C    /* time, 1/20 frame (signed) */
#define CN_VB   0xFF0F5E
#define CN_C    0xFF0F60    /* city ($F4FB) */
#define CN_L    0xFF0F62    /* location in the city ($F4FD) */
#define CN_NX   0xFF0F64    /* step after the text */
#define CN_N    0xFF0F66    /* command words in this frame's list */
#define CN_ABORT 0xFF0F68
#define CN_FF   0xFF0F6A    /* port: 1 = the current text is printed at once (A / B / C pressed) */
#define CN_PAD  0xFF0F6C    /* the pad this frame (read once a frame) */
#define CN_PP   0xFF0F6E    /* the pad last frame */
#define CN_T0   0xFF4340    /* reading time: VBL when the message started */
#define CN_RD   0xFF4342    /* frames the message is shown from its start: CN_CPF a character */
#define CN_T1   0xFF4344    /* VBL when its last character was printed */
#define CN_MIN  0xFF4346    /* frames it stays after its last character, at least */
#define CN_CPF  5           /* 12 characters a second */
#define CN_PP2  0xFF41E6    /* pad 2 last frame (player 2 playing) */

static void cn_cmd(u16 v){ u16 n = V16(CN_N); if (n < 400) { V16(CMD + n + n) = v; V16(CN_N) = n + 1; } }
static void cn_panelc(u16 n){ cn_cmd(9); cn_cmd(0x50C3); cn_cmd(cn_panel[n]); cn_cmd(34); cn_cmd(5); cn_cmd(0x44); }   /* $FC80 */
static void cn_ledc(u16 n){ cn_cmd(9); cn_cmd(0x4FC9); cn_cmd(cn_leds[n]); cn_cmd(11); cn_cmd(8); cn_cmd(0x16); }      /* $FCBC */
static void cn_clear(void){ cn_cmd(11); cn_cmd(0x1E1D); cn_cmd(98); cn_cmd(48); }                                    /* $FD0D */
static void cn_cursor(u16 on){                                                                                     /* $E440 */
  u16 x = V16(CN_X) + 0x3C0, c = 0;
  if (on) c = V16(CN_COL);
  cn_cmd(7); cn_cmd(x); cn_cmd(0); cn_cmd(c);
  cn_cmd(7); cn_cmd(x + 2); cn_cmd(0); cn_cmd(c & 0xFF);
}
static void cn_wait(u16 n, u16 kind){ V16(CN_W) = n; V16(CN_WK) = kind; }
/* $E351 with its parameters ($00, $04, $08 as set by the caller) */
static void cn_text(u16 str, u16 x, u16 col, u16 cb, u16 pre, u16 post, u16 next){
  V16(CN_P) = str; V16(CN_X) = x; V16(CN_LINE) = x; V16(CN_COL) = col; V16(CN_CB) = cb;
  V16(CN_PRE) = pre; V16(CN_POST) = post; V16(CN_NX) = next; V16(CN_TS) = 0; V16(CN_PH) = 2;
  { u16 n = 0, p = str; u8 ch;                            /* port: its reading time, spaces and line breaks counted */
    while ((ch = cn_str[p]) != 0) { p++; if (ch >= 0xA0 || ch == 0x8D) n++; }
    V16(CN_T0) = V16(VBL); V16(CN_RD) = n * CN_CPF; V16(CN_MIN) = 90; if (next == 3 || next == 4 || next == 6) V16(CN_MIN) = 0; }   /* those lines stay on the screen under the next one */
}
static void cn_green_msg(u16 str, u16 next){                /* $FB62 */
  cn_panelc(5); cn_clear();
  (void)hq_rand();                                        /* the original: 16 + (rand & 7) cursor blinks after it; port: the reading time */
  cn_text(str, 0x1E1D, 0xFFFF, 1, 0, 0, next);
}
static void cn_red_msg(u16 str, u16 next){                  /* $FB98 */
  cn_panelc(4); cn_clear();
  cn_text(str, 0x1E1D, 0x7777, 2, 0, 0, next);
}
static u16 cn_led_rand(void){ cn_ledc((hq_rand() & 3) + 3); return 1; }   /* $FAF6 */

/* one wait loop pass with its callback: its time */
static u16 cn_wait_one(void){
  u16 t;
  V16(CN_W) = V16(CN_W) - 1;
  if (V16(CN_PAD) & 0x80) { V16(CN_ABORT) = 1; V16(CN_W) = 0; }   /* START = ESC ($FC64, $E413) */
  if (V16(CN_WK) == 0) return 33;                         /* $FC59 */
  t = 49;                                                 /* $E403 */
  if (V16(CN_CB) == 1) t += cn_led_rand();
  else if (V16(CN_CB) == 2) {                             /* $FB0E: (rand & $E) + 1 delays of $FD47, LEDs on the even ones */
    u16 f = V16(HQ_DONE), d;
    if (f > 4) f = 4;
    d = (cn_fd49[f] >> 9) + (cn_fd49[f] >> 12);
    short x = (short)(hq_rand() & 0xE);
    snd_play(2, (hq_rand() & 3) + 2);                     /* $FB0E: a beep each wait */
    for (; x >= 0; x--) { t += d; if (!(x & 1)) t += cn_led_rand(); }
  }
  return t;
}

/* the sequence ($F9E7-$FAF3, $FBB5): runs until a wait or a text starts */
static void cn_seq(void){
  for (;;) {
    u16 s = V16(CN_STEP), k = (V16(CN_C) << 3) + V16(CN_L);
    V16(CN_STEP) = s + 1;
    if (s == 0) { cn_ledc(0); cn_wait(35, 0); return; }                 /* $F9F0, $FA01 */
    if (s == 1) { cn_panelc(0); cn_ledc(1); cn_wait(10, 0); return; }    /* $FA18 */
    if (s == 2) { cn_panelc(1); cn_ledc(2); cn_clear(); snd_play(2, 0); cn_text(cn_fixed[0], 0x1E1D, 0xFFFF, 0, 4, 2, 3); return; }   /* the first line */
    if (s == 3) { snd_play(2, 1); cn_text(cn_fixed[1], 0x281D, 0xFFFF, 0, 0, 4, 4); return; }   /* the second line */
    if (s == 4) { cn_panelc(2); cn_ledc(3); cn_text(cn_fixed[2], 0x321D, 0x7777, 0, 0, 4, 5); return; }   /* connected */
    if (s == 5) { cn_panelc(3); cn_clear(); cn_text(cn_fixed[3], 0x1E1D, 0xFFFF, 1, 0, 2, 6); return; }   /* the sender */
    if (s == 6) { cn_panelc(5); cn_text(cn_fixed[4], 0x321D, 0xFFFF, 1, 0, 2, 7); return; }   /* the message comes in */
    if (s == 7) {                                                       /* $FBB5 */
      if (V16(CN_L) + 1 < cn_nloc[V16(CN_C)]) { cn_green_msg(cn_green[k], 8); return; }   /* the location's message */
      V16(CN_I) = 0;
      if (V16(HQ_DONE) == 4) cn_green_msg(cn_fixed[6], 10);           /* the city's last location ($FBFD): the fifth city */
      else cn_green_msg(cn_green[k], 10);
      return;
    }
    if (s == 8) { cn_red_msg(cn_red[k], 20); return; }                  /* the agent's answer ($FBDC) */
    if (s == 10) {                                                      /* $FC0E: answer, wait 20, next message */
      u16 r = cn_finr[(V16(HQ_DONE) << 3) + V16(CN_I)];
      if (r != 0xFFFF) { cn_red_msg(r, 11); return; }
      V16(CN_STEP) = 12; continue;
    }
    if (s == 11) continue;                                              /* the original waits 20 ($FC59) here; port: the answer's reading time */
    if (s == 12) {
      u16 g = cn_fing[(V16(HQ_DONE) << 3) + V16(CN_I)];
      if (g == 0xFFFF) { V16(CN_STEP) = 20; continue; }
      V16(CN_I) = V16(CN_I) + 1;
      cn_green_msg(g, 10); return;
    }
    if (s == 20) continue;                                              /* $FAB9: the same */
    if (s == 21) { cn_panelc(1); cn_ledc(2); cn_clear(); cn_text(cn_fixed[5], 0x321D, 0xFFFF, 0, 0, 8, 22); return; }   /* the end of the connection */
    V16(CN_PH) = 3; V16(CN_FADE) = 0; return;                           /* $FAE5 */
  }
}

/* port: may the next message start? CN_RD frames from this one's start, typing included, and CN_MIN from its last character */
static u16 cn_read(void){
  u16 v = V16(VBL);
  if ((u16)(v - V16(CN_T0)) < V16(CN_RD)) return 0;
  if ((u16)(v - V16(CN_T1)) < V16(CN_MIN)) return 0;
  return 1;
}
static void cn_typed(void){ V16(CN_TS) = 4; V16(CN_T1) = V16(VBL); if (V16(CN_CB) == 2) V16(CN_CB) = 0; }   /* the last character is out (no answer beeps while it is read) */
/* $E351 one step: its time */
static u16 cn_txt(void){
  u16 ts = V16(CN_TS);
  if (V16(CN_FF)) {                                       /* fast: no cursor blinks, waits or key clicks (the sounds stay with the text) */
    if (ts == 0 || ts == 1) { V16(CN_PRE) = 0; V16(CN_TS) = 2; return 0; }
    if (ts == 3) { V16(CN_TS) = 2; return 0; }
    if (ts >= 4) { V16(CN_FF) = 0; V16(CN_ACC) = 0; return 0; }   /* the text is complete: the rest of its reading time stays (cn_read) */
    { u16 p = V16(CN_P); u8 ch = cn_str[p];
      V16(CN_P) = p + 1;
      if (ch == 0) { cn_typed(); return 0; }
      if (ch == 0x8D) { u16 l = V16(CN_LINE) + 0x500; V16(CN_LINE) = l; V16(CN_X) = l; return 0; }
      if (ch < 0xA0) return 0;
      { u8 g = cn_gidx[ch];
        if (g != 0xFF) { cn_cmd(10); cn_cmd(V16(CN_X)); cn_cmd(g); cn_cmd(V16(CN_COL)); V16(CN_X) = V16(CN_X) + 4; } }
      return 0; }
  }
  if (ts == 0) { if (V16(CN_PRE)) { cn_cursor(1); cn_wait(3, 1); V16(CN_TS) = 1; } else V16(CN_TS) = 2; return 0; }
  if (ts == 1) { cn_cursor(0); cn_wait(3, 1); V16(CN_PRE) = V16(CN_PRE) - 1; V16(CN_TS) = 0; return 0; }
  if (ts == 2) {
    u16 p = V16(CN_P); u8 ch = cn_str[p];
    V16(CN_P) = p + 1;
    if (ch == 0) { cn_typed(); return 0; }
    if (ch == 0x8D) { u16 l = V16(CN_LINE) + 0x500; V16(CN_LINE) = l; V16(CN_X) = l; return 0; }
    if (ch < 0xA0) return 0;
    { u8 g = cn_gidx[ch];
      if (g != 0xFF) { cn_cmd(10); cn_cmd(V16(CN_X)); cn_cmd(g); cn_cmd(V16(CN_COL)); V16(CN_X) = V16(CN_X) + 4; } }
    if (V16(CN_CB) != 2) snd_play(2, 6);                  /* $FB4F key click (the red answers have no character callback) */
    cn_cursor(1); cn_wait(1, 1); V16(CN_TS) = 3;
    return 2;
  }
  if (ts == 3) { cn_cursor(0); V16(CN_TS) = 2; return 0; }
  if (ts == 4) { u16 more = V16(CN_POST); if (cn_read() == 0) more = 1;
    if (more) { cn_cursor(1); cn_wait(3, 1); V16(CN_TS) = 5; } else { V16(CN_PH) = 1; V16(CN_STEP) = V16(CN_NX); } return 0; }
  cn_cursor(0); cn_wait(3, 1); if (V16(CN_POST)) V16(CN_POST) = V16(CN_POST) - 1; V16(CN_TS) = 4; return 0;
}

static void cn_list(u16 fade){
  u16 id = V16(N_ID) + 1, nw, t; if (id == 0) id = 1;
  V16(N_ID) = id;
  nw = V16(CN_N);
  V16(0xFF6000) = id; V16(0xFF6002) = 0xFFFF; V16(0xFF6004) = nw; V16(0xFF6006) = (fade << 8) | 0xFD;   /* 0xFD: the COMM-NET sound RAM */ V16(0xFF6008) = 0;
  nw += 5;
  nw += snd_flush(0xFF6000 + nw + nw);
  while (nw & 3) { V16(0xFF6000 + nw + nw) = 0; nw++; }
  send_list(nw);
  t = V16(VBL);
  while (V16(COMM2_) != id) { if ((u16)(V16(VBL) - t) > 20) break; }
}

static void cn_frame(void){
  V16(CN_N) = 0;
  { u16 pad = read_pad(), e = pad & ~V16(CN_PP);           /* once a frame (6-button pads) */
    V16(CN_PP) = pad;
    if (V16(0xFF4140) == 1) { u16 p2 = rd_pad2(); e |= p2 & ~V16(CN_PP2); V16(CN_PP2) = p2; pad |= p2; }   /* player 2's pad too, its own presses */
    V16(CN_PAD) = pad;
    if (e & 0x70) {                                        /* port: A, B or C */
      if (V16(CN_PH) == 2) {
        if (V16(CN_TS) >= 4) { V16(CN_POST) = 0; V16(CN_RD) = 0; V16(CN_MIN) = 0; V16(CN_W) = 0; cn_cursor(0); V16(CN_TS) = 4; }   /* text complete: a press starts the next message */
        else { V16(CN_FF) = 1; V16(CN_W) = 0; cn_cursor(0); } }   /* the rest of this text at once */
      else if (V16(CN_PH) == 1) { if (V16(CN_W)) V16(CN_W) = 0; }             /* the wait after it ends */
    } }
  { u16 v = V16(VBL), e = v - V16(CN_VB); V16(CN_VB) = v; if (e > 3) e = 3; while (e--) V16(CN_ACC) = V16(CN_ACC) + 20; }
  for (;;) {                                               /* one text step after the other */
    short a = (short)V16(CN_ACC);
    u16 t = 0, ph = V16(CN_PH);
    if (V16(CN_FF) == 0) { if (a <= 0) break; }
    if (ph == 4) break;
    if (V16(CN_ABORT) && ph < 3) { V16(CN_PH) = 3; V16(CN_FADE) = 0; V16(CN_W) = 0; continue; }
    if (V16(CN_W)) { if (V16(CN_FF)) { V16(CN_W) = 0; continue; } t = cn_wait_one(); }
    else if (ph == 0) { t = 16; if (V16(CN_FADE)) V16(CN_FADE) = V16(CN_FADE) - 1; else V16(CN_PH) = 1; }
    else if (ph == 1) cn_seq();
    else if (ph == 2) t = cn_txt();
    else if (ph == 3) { t = 16; if (V16(CN_FADE) < 8) V16(CN_FADE) = V16(CN_FADE) + 1; else V16(CN_PH) = 4; }
    V16(CN_ACC) = V16(CN_ACC) - t;
    if (V16(CN_N) > 300) break;
  }
  cn_list(V16(CN_FADE));
}

/* $F99E: is there a COMM-NET screen after this location? */
static u16 cn_has(void){
  u16 c = hc_city[V16(CURLOC)], l;
  if (c >= 5) return 0;
  l = V16(CURLOC) - city_loc(c);
  if (l >= 8) return 0;
  if (cn_green[(c << 3) + l] == 0xFFFF) return 0;
  return 1;
}
static void cn_enter(void){
  u16 c = hc_city[V16(CURLOC)];
  V16(CN_C) = c; V16(CN_L) = V16(CURLOC) - city_loc(c);
  V16(GMODE) = 2;
  vreg(1, 0x34);
  V16(CN_PH) = 0; V16(CN_STEP) = 0; V16(CN_W) = 0; V16(CN_FADE) = 8; V16(CN_ACC) = 0; V16(CN_VB) = V16(VBL); V16(CN_ABORT) = 0;
  V16(CN_FF) = 0; V16(CN_PP) = 0xFFFF; V16(CN_PP2) = 0xFFFF; V16(CN_PAD) = 0;   /* buttons held from play are no presses */
  V16(CN_N) = 0;
  cn_cmd(8); cn_cmd(1);
  cn_list(8);
}
