/* the late-picture log (-DMISSLOG, the test ROM). In a 3-frame build (the default) every picture shows
 * the buttons 3 frames later unless it is not finished before its blank: then the old one stays up a frame longer (that picture is
 * 4 frames behind the buttons, 5 if two blanks are missed) and the game pass after it waits. So a pass that starts more than one
 * V-int after the last one = a late picture, and what the machine was doing in the pass before says why.
 *  - The log lies in the battery RAM from byte $300 (free in play ROMs; the recorder keeps its recordings there): 16-byte header "MLG1",
 *    next record (hi, lo), records used (hi, lo), power-ons (hi, lo), spare; then a ring of ML_N 16-byte records.
 *    'A' area: 'A', location, agents that played (bits), power-on number, passes, late pictures, frames lost, most lost at once, not
 *        logged (over ML_Q between two writes), longest 68000 pass (lines), longest drawing (ticks, 94 a frame)
 *    'E' late: 'E', location, pass (2), frames lost, agents playing now (bits), 68000 pass (lines, 2), drawing (ticks, 2), objects,
 *        effects, weapon of agent 1, weapon of agent 2 ($FF = not playing), camera x (2)
 *  - Written while the game stands still only: at PAUSE, at an area's end or restart, at mission failed and on the way to any other
 *    screen; at PAUSE it is read back and the pause screen says LOG SAVED or LOG NOT SAVED. The first 30 passes of an area and the pause itself are not counted; demos are not logged. */
#ifdef MISSLOG
#define ML_ST   0xFFA000    /* next record, records used, power-ons (header words 2-4) */
#define ML_NX   0xFFA004
#define ML_US   0xFFA006
#define ML_PW   0xFFA008
#define ML_K    0xFFA010    /* passes counted + 30 in this area */
#define ML_L    0xFFA012    /* late pictures, frames lost, most at once, not logged */
#define ML_F    0xFFA014
#define ML_MX   0xFFA016
#define ML_DR   0xFFA018
#define ML_MP   0xFFA01A    /* longest 68000 pass, longest drawing */
#define ML_MD   0xFFA01C
#define ML_AG   0xFFA01E    /* agents that played */
#define ML_AR   0xFFA020    /* the area's record (0xFFFF: none yet) */
#define ML_LO   0xFFA022    /* the area */
#define ML_LV   0xFFA024    /* V-int count at the last pass's start */
#define ML_OK   0xFFA026    /* 1: the last pass was play too */
#define ML_T6   0xFFA028    /* lines the last pass took */
#define ML_DT   0xFFA02A    /* something to write */
#define ML_QN   0xFFA02C    /* records waiting */
#define ML_SV   0xFFA02E    /* the pause message: 0 none, 1 LOG SAVED (read back from the battery RAM), 2 LOG NOT SAVED */
#define ML_AB   0xFFA030    /* the area record being made */
#define ML_QB   0xFFA040    /* waiting records */
#define ML_Q    96
#define ML_N    463         /* $310-$1FFF */
static u16 ml_agents(void){ u16 b = 0; if (V16(0xFF4142) == 1) b = 1; if (V16(0xFF4140) == 1) b |= 2; return b; }
static u16 ml_slot(void){ u16 n = V16(ML_NX), m = n + 1; if (m >= ML_N) m = 0; V16(ML_NX) = m; if (V16(ML_US) < ML_N) V16(ML_US) = V16(ML_US) + 1; return n; }
static void ml_put(u16 slot, u32 a){ sram_rwb(0x310 + (slot << 4), a, 16, 1); }
static void ml_zero(void){ u16 k; for (k = 0x10; k < 0x30; k += 2) V16(ML_ST + k) = 0; V16(ML_AR) = 0xFFFF; }
static void ml_flush(void){
  u16 i, n = V16(ML_QN); u32 a = ML_AB;
  if (V16(ML_DT) == 0) return;
  if (V16(ML_K) <= 30) return;
  if (V16(ML_AR) == 0xFFFF) V16(ML_AR) = ml_slot();
  V8(a) = 'A'; V8(a + 1) = (u8)V16(ML_LO); V8(a + 2) = (u8)V16(ML_AG); V8(a + 3) = (u8)V16(ML_PW);
  V16(a + 4) = V16(ML_K) - 30; V16(a + 6) = V16(ML_L); V16(a + 8) = V16(ML_F); V8(a + 10) = (u8)V16(ML_MX); V8(a + 11) = (u8)V16(ML_DR);
  V16(a + 12) = V16(ML_MP); V16(a + 14) = V16(ML_MD);
  ml_put(V16(ML_AR), a);
  for (i = 0; i < n; i++) ml_put(ml_slot(), ML_QB + ((u32)i << 4));
  sram_rwb(0x300, ML_ST, 16, 1);
  V16(ML_SV) = 1;                                           /* read back: the header and the area's record */
  sram_rwb(0x300, ML_QB, 16, 0); sram_rwb(0x310 + (V16(ML_AR) << 4), ML_QB + 16, 16, 0);
  for (i = 0; i < 16; i++) { if (V8(ML_QB + i) != V8(ML_ST + i)) V16(ML_SV) = 2; if (V8(ML_QB + 16 + i) != V8(a + i)) V16(ML_SV) = 2; }
  V16(ML_QN) = 0; V16(ML_DT) = 0; V16(ML_OK) = 0;
}
static void ml_boot(void){
  ml_zero();
  sram_rwb(0x300, ML_ST, 16, 0);
  if (V32(ML_ST) != 0x4D4C4731UL || V16(ML_NX) >= ML_N || V16(ML_US) > ML_N) { u16 k; for (k = 4; k < 16; k += 2) V16(ML_ST + k) = 0; V32(ML_ST) = 0x4D4C4731UL; }
  V16(ML_PW) = V16(ML_PW) + 1;
  sram_rwb(0x300, ML_ST, 16, 1);
}
static void ml_area(void){                                  /* an area is (re)started: p2_locstart */
  if (V32(ML_ST) != 0x4D4C4731UL) return;                   /* power-on: before ml_boot */
  ml_flush(); ml_zero(); V16(ML_LO) = V16(CURLOC);
}
#define LGI     1904        /* the message's box, texts and digits */
static void ml_draw(void){                                  /* above the pause box (save.c ps_draw): saved or not, late pictures in this area */
  u16 n = V16(ML_L), h = 0, t = 0;
  if (V16(ML_SV) == 0) return;
  if (n > 999) n = 999;
  while (n >= 100) { n -= 100; h++; } while (n >= 10) { n -= 10; t++; }
  if (V16(ML_SV) == 1) dl_top(LGI + 1, 92, 45); else dl_top(LGI + 2, 76, 45);
  dl_top(LGI + 3, 68, 57);
  if (h) dl_top(LGI + 4 + h, 164, 57);
  if (h | t) dl_top(LGI + 4 + t, 172, 57);
  dl_top(LGI + 4 + n, 180, 57);
  dl_top(LGI + 0, 60, 40);
}
static void ml_pre(void){                                   /* right before a game pass; passvbl = VBL now */
  u16 v = V16(VBL), d;
  if (V16(0xFFE000)) return;                                /* a demo */
  if (V16(PAUSE)) { ml_flush(); V16(ML_OK) = 0; return; }
  if (V16(ML_OK)) {
    u16 k = V16(ML_K), t = V16(0xA1512A);
    if (k < 65535) V16(ML_K) = k + 1;
    if (k >= 30) {
      V16(ML_DT) = 1;
      V16(ML_AG) = V16(ML_AG) | ml_agents();
      if (V16(ML_T6) > V16(ML_MP)) V16(ML_MP) = V16(ML_T6);
      if (t > V16(ML_MD)) V16(ML_MD) = t;
      d = (u16)(v - V16(ML_LV));
      if (d > 1) { u16 q = V16(ML_QN);
        d--;
        V16(ML_L) = V16(ML_L) + 1; V16(ML_F) = V16(ML_F) + d; if (d > 255) d = 255; if (d > V16(ML_MX)) V16(ML_MX) = d;
        if (q >= ML_Q) { if (V16(ML_DR) < 255) V16(ML_DR) = V16(ML_DR) + 1; }
        else { u32 a = ML_QB + ((u32)q << 4); u16 b = ml_agents();
          V8(a) = 'E'; V8(a + 1) = (u8)V16(ML_LO); V16(a + 2) = k - 30; V8(a + 4) = (u8)d; V8(a + 5) = (u8)b;
          V16(a + 6) = V16(ML_T6); V16(a + 8) = t; V8(a + 10) = (u8)V16(OBC); V8(a + 11) = (u8)V16(FXC);
          V8(a + 12) = 0xFF; V8(a + 13) = 0xFF;
          if (b & 1) V8(a + 12) = (u8)V16(0xFF0C00UL + 2 * V16(0xFF0C18UL));
          if (b & 2) V8(a + 13) = (u8)V16(0xFF8C00UL + 2 * V16(0xFF8C18UL));
          V16(a + 14) = V16(0xFF0048);
          V16(ML_QN) = q + 1; } }
    }
  }
  V16(ML_LV) = v; V16(ML_OK) = 1;
}
static void ml_post(u16 pv){                                /* right after it: the lines it took from the V-int it started on */
  u16 v = V16(0xC00008) >> 8, n = (u16)(V16(VBL) - pv), t;
  if (v >= 0xE0) t = v - 0xE0; else t = v + 38;
  while (n) { t += 262; n--; if (t > 5000) break; }
  V16(ML_T6) = t;
}
#endif
