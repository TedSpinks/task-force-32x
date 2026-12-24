/* recorded attract demos.
 * A demo is the pad input of a real play-through, replayed into the same game: the game logic is deterministic once the start state
 * is fixed (dm_begin: the location, 1 or 2 agents, cities done = the location's city, the weapons (flags below) with 100,
 * health 5000, score 0, the random seed $ACE1) and the button mapping is the default one with a 6-button pad. Input is stored per game
 * pass (one frame_logic call), not per V-int, so a slow frame does not shift it.
 *  - Recording (the recorder ROM, -DRECORDER: OPTIONS is replaced by DEMO RECORDER): the pads are read once a pass; pad 1's START
 *    ends the recording (it never pauses), pad 2's START joins agent 2 as in play (and never pauses him). It also
 *    ends after 3600 passes (60 s), when the stream is full, when every agent is down or the area is left. The stream goes to the
 *    battery RAM from byte $300 ("DMO1", written last, so a cut-off recording is never valid): up to 12 recordings, one straight after
 *    the other to $1FFF (7424 bytes in all), the first place without a valid header ends the list. DELETE moves the
 *    later ones down.
 *  - Stream: 12-byte header ("DMO1", location, agents, passes hi / lo, events hi / lo, flags, spare; flags bit 0 = FULL weapons: every
 *    agent starts with weapon types 1-6, 100 each; bit 1 = agent 1's NORMAL start is the
 *    machine gun in the pistol's place, as in play (0: pistol and machine gun); agent 2's NORMAL start is the pistol in both; bit 2 = no enemies from
 *    beyond the area's start / end), then 5 bytes an event: passes
 *    since the previous event (0-255), pad 1 hi / lo, pad 2 hi / lo (raw pad bits as read_padx gives them). An event is written when
 *    either pad changes, at pass 0, and at least every 255 passes.
 *  - Replay: from the battery RAM (PLAY RECORDING) or from the ROM (tools/demo_gen.py: our recordings, cropped, in
 *    demodata.c; the attract loop plays one after the high-score table, in turn). A, B, C or START on either pad ends an attract demo
 *    and opens the main menu; START ends a recorder replay.
 *  - The game's own ends (death -> mission failed, the area's end -> COMM-NET) are caught first (death_restart / le_next): a demo
 *    never clears or writes the mission save or the high scores. */
#define DM_ON   0xFFE000    /* 0 off, 1 recording, 2 replay */
#define DM_ATT  0xFFE002    /* 1: the replay is the attract loop's */
#define DM_P1   0xFFE004    /* pad 1 / pad 2 of this pass (read_pad / rd_pad2 return them while a demo runs) */
#define DM_P2   0xFFE006
#define DM_K    0xFFE008    /* passes so far */
#define DM_LK   0xFFE00A    /* recording: pass of the last event */
#define DM_NT   0xFFE00C    /* replay: pass of the next event */
#define DM_LEN  0xFFE00E    /* replay: passes to play */
#define DM_PTR  0xFFE010    /* next event (32 bits) */
#define DM_END  0xFFE014    /* end of the stream (32 bits) */
#define DM_NEV  0xFFE018    /* events written */
#define DM_PV   0xFFE01A    /* pad 1 as read last pass (START / abort edges) */
#define DM_CITY 0xFFE01C    /* recorder page: city, area (1-based), agents */
#define DM_AREA 0xFFE01E
#define DM_NPL  0xFFE020
#define DM_IDX  0xFFE022    /* attract: the next ROM demo */
#define DM_RV   0xFFE024    /* recorder: a valid recording is in the battery RAM */
#define DM_INFO 0xFFE026    /* recorder: that recording's location and agents (lo / hi byte), passes */
#define DM_INFK 0xFFE028
#define DM_PV2  0xFFE02C    /* attract: pad 2 as read last pass */
#define DM_CTL  0xFFE030    /* 14 bytes: the default mapping, used while a demo runs (attract.c ctl_map) */
#define DMB     0xFFA000    /* the stream in RAM: header + events */
#define DM_CNT  0xFFE040    /* recorder: recordings in the battery RAM, the one chosen (0-based) */
#define DM_SEL  0xFFE042
#define DM_FUL  0xFFE044    /* recorder page: WEAPONS 0 NORMAL, 1 FULL */
#define DM_ARM  0xFFE046    /* recorder page: DELETE was pressed once */
#define DM_FREE 0xFFE048    /* battery RAM byte after the last recording */
#define DM_FW   0xFFE04A    /* the running demo has full weapons (agents.c p2_fresh reads it too) */
#define DM_OSP  0xFFE04C    /* 1: a demo without flags bit 2 is running (game.c en_spawn) */
#define DM_TAB  0xFFE050    /* the recordings' battery RAM bytes (12 words) */
#define DM_MAXR 12
#define DM_S0   0x300       /* the recordings' part of the battery RAM */
#define DM_S1   0x2000
#define DM_MAXB 7412        /* event bytes that fit there (less one header) */
#define DM_MAXK 3600        /* 60 s of passes */
/* demo_data / demo_off / demo_n: demodata.c, made by tools/demo_gen.py from demos/ (none: the attract loop goes on without) */
static void sram_rwb(u16 off, u32 buf, u16 n, u16 wr);   /* attract.c */
static void city_start(void); static void p2_citystart(void); static void hud_score(void);
static u16 dm_city_first(u16 c){ u16 k, n = ((const u16*)gptr[35])[0]; for (k = 0; k < n; k++) if (hc_city[k] == c) return k; return 0; }
static u16 dm_city_count(u16 c){ u16 k, n = ((const u16*)gptr[35])[0], m = 0; for (k = 0; k < n; k++) if (hc_city[k] == c) m++; return m; }

/* the game's variables at power-on (at_boot) are kept at DMI and put back at every demo start: restart and loc_load reset only the
   in-use words of the object tables and leave much else, and those old values differ with what was played before (enemy slots,
   bullet heights, the helicopter's and the knock-down's fields), so a replay after other play would go its own way. Not kept: the
   frame queue ($FF0000-$FF003F, $FF0D10-$FF0D6F), the sprite and draw buffers, the HUD's typed text and the sound queue */
#define DMI     0xFFC000
#define DM_RUL  0xFFE02A    /* the player's GAMEPLAY RULES / FRIENDLY FIRE, put back when the demo ends */
static const u32 dmi_a[] = {0xFF0040UL, 0xFF0780UL, 0xFF0A00UL, 0xFF0D00UL, 0xFF0D70UL, 0xFF0E80UL, 0xFF0EC0UL};   /* agent 1's fields */
static const u16 dmi_n[] = {0x4C0, 0x70, 0x300, 0x10, 0x10, 0x40, 0x40};   /* $FF0A00-$FF0CFF: the objects, weapons and the HUD's counters (the pending score goes in every 8th pass) */
static void dm_image(u16 save){
  u32 d = DMI; u16 i, j;
  for (i = 0; i < 7; i++) for (j = 0; j < dmi_n[i]; j += 2) { if (save) V16(d) = V16(dmi_a[i] + j); else V16(dmi_a[i] + j) = V16(d); d += 2; }
}
static void dm_boot(void){ dm_image(1); V16(DM_ON) = 0; V16(DM_ATT) = 0; V16(DM_IDX) = 0; V16(DM_AREA) = 0; V16(DM_FW) = 0; V16(DM_OSP) = 0; V16(DM_FUL) = 0; V16(DM_CNT) = 0; V16(DM_SEL) = 0; V16(DM_ARM) = 0; }
/* the fixed start of every demo, for recording and replay alike */
static void dm_begin(u16 loc, u16 two, u16 fl){      /* fl: the header's flags */
  u16 k, c = hc_city[loc], full = fl & 1;
  V16(DM_OSP) = 0; if ((fl & 4) == 0) V16(DM_OSP) = 1;
  V16(DM_FW) = full;                                        /* before p2_newgame: agent 2 gets the same weapons, also when he joins later */
  p2_to(0);
  if (V16(DM_ON) == 0) V16(DM_RUL) = V16(HITRULE) | (V16(0xFF414A) << 1);   /* the player's options, put back at the end */
  dm_image(0);                                              /* the game's variables as at power-on (what was played before stays out) */
  V16(HITRULE) = 0; V16(TOGT) = 0; V16(0xFF414A) = 0;      /* the default rules (SEGA 32X, friendly fire on) */
  V32(0xFF0F70) = (u32)hq_tab; V32(0xFF0F74) = (u32)cn_tab;   /* tab_init */
  for (k = 0; k < 6; k++) V8(HQ_ST + k) = 0;
  V16(HQ_DONE) = c; V16(HQ_CITY) = 0; if (c < 5) V16(HQ_CITY) = c;   /* difficulty: the city's place in a game played in order */
  V16(HQ_RA) = 0x100; V16(LEHP) = 5000;
  for (k = 0; k < 6; k++) V8(SCD + k) = 0;
  V16(SCORE) = 0;
  V16(0xFF412A) = two; p2_newgame(two);                     /* MODE2P */
  for (k = 0; k < 6; k++) { V16(WSLOT + 2*k) = 0xFFFF; V16(WAMMO + 2*k) = 0; }
  V16(WSLOT) = 0; V16(WAMMO) = 100; V16(WSLOT + 2) = 1; V16(WAMMO + 2) = 100; V16(WCUR) = 0;   /* pistol and machine gun (flags bit 1 = 0) */
  if (fl & 2) { V16(WSLOT) = 1; V16(WSLOT + 2) = 0xFFFF; V16(WAMMO + 2) = 0; }   /* the machine gun replaces the pistol ($CA94) */
  if (full) for (k = 0; k < 6; k++) { V16(WSLOT + 2*k) = k + 1; V16(WAMMO + 2*k) = 100; }   /* FULL: every weapon but the pistol (six slots) */
  V16(WINIT) = 0x5446;                                      /* restart() keeps that inventory */
  for (k = 0; k < 2; k++) { u32 a = DM_CTL + 7 * k; V8(a) = 0; V8(a + 1) = 1; V8(a + 2) = 2; V8(a + 3) = 0; V8(a + 4) = 1; V8(a + 5) = 2; V8(a + 6) = 5; }
  V16(RNG) = 0xACE1;
  V16(GMODE) = 0; V16(PAUSE) = 0;
  loc_quiet(); V16(CURLOC) = loc;
  V16(DFADE) = 0; V16(DFADES) = 0;
  loc_load();
  VDPC32 = 0xC0000000UL | (0x40UL << 16); call_copy_l((const void*)gptr[G_HUDPAL], 8);
  city_start(); p2_citystart(); hud_icon();
  V16(SCP) = 0xFFFF; V16(SCP + 2) = 0xFFFF; V16(SCP + 4) = 0xFFFF; hud_score();
  V16(0xFF4130) = 0xFFFF;                                   /* P2_SH: player 2's panel redrawn */
  V16(PADPREV) = 0xFFFF; V16(0xFF4146) = 0xFFFF;            /* PADPREV, P2PREV: nothing held counts as a press */
  V16(DM_K) = 0; V16(DM_LK) = 0; V16(DM_NEV) = 0; V16(DM_P1) = 0; V16(DM_P2) = 0; V16(DM_PV) = 0xFFFF; V16(DM_PV2) = 0xFFFF;
  vreg(1, 0x74);
}

/* recording: header without its magic; the stream is written while recording */
static void dm_rec_start(void){
  u16 loc = dm_city_first(V16(DM_CITY)) + V16(DM_AREA) - 1, two = V16(DM_NPL) - 1;
  V8(DMB) = 0; V8(DMB + 1) = 0; V8(DMB + 2) = 0; V8(DMB + 3) = 0;
  sram_rwb(V16(DM_FREE), DMB, 4, 1);                        /* no recording there until it is complete */
  V16(DM_RV) = 0;
  V8(DMB + 4) = (u8)loc; V8(DMB + 5) = (u8)(two + 1); V8(DMB + 10) = (u8)(V16(DM_FUL) | 6); V8(DMB + 11) = 0;
  V32(DM_PTR) = DMB + 12; V32(DM_END) = DMB + (u32)(DM_S1 - V16(DM_FREE));
  dm_begin(loc, two, V16(DM_FUL) | 6);
  V16(DM_ATT) = 0; V16(DM_ON) = 1;
}
/* room for one more: at least about 100 events (a few seconds of busy play) */
static u16 dm_room(void){ if (V16(DM_CNT) >= DM_MAXR) return 0; if (V16(DM_FREE) > DM_S1 - 512) return 0; return 1; }
static void dm_term(u16 off){ V32(SRB) = 0; if (off <= DM_S1 - 4) sram_rwb(off, SRB, 4, 1); }   /* the end of the list */
static void dm_save(void){
  u16 k = V16(DM_K), n = V16(DM_NEV), off = V16(DM_FREE);
  V8(DMB + 6) = (u8)(k >> 8); V8(DMB + 7) = (u8)k; V8(DMB + 8) = (u8)(n >> 8); V8(DMB + 9) = (u8)n;
  sram_rwb(off + 4, DMB + 4, 8 + n * 5, 1);
  dm_term(off + 12 + n * 5);
  V8(DMB) = 'D'; V8(DMB + 1) = 'M'; V8(DMB + 2) = 'O'; V8(DMB + 3) = '1';
  sram_rwb(off, DMB, 4, 1);                                 /* the magic last */
}
/* the 12-byte header at battery RAM byte off, read into DMB: the recording's length in bytes, 0 = none valid */
static u16 dm_head(u16 off){
  u16 n, k, loc, pl;
  if (off > DM_S1 - 17) return 0;
  sram_rwb(off, DMB, 12, 0);
  if (V8(DMB) != 'D') return 0; if (V8(DMB + 1) != 'M') return 0; if (V8(DMB + 2) != 'O') return 0; if (V8(DMB + 3) != '1') return 0;
  loc = V8(DMB + 4); pl = V8(DMB + 5); k = (V8(DMB + 6) << 8) | V8(DMB + 7); n = (V8(DMB + 8) << 8) | V8(DMB + 9);
  if (loc >= ((const u16*)gptr[35])[0]) return 0;
  if (pl < 1) return 0; if (pl > 2) return 0;
  if (k == 0) return 0; if (k > DM_MAXK) return 0;
  if (n == 0) return 0; if (n > DM_MAXB / 5) return 0;
  n = 12 + n * 5;
  if (n > DM_S1 - off) return 0;
  return n;
}
/* the chosen recording into DMB (DM_RV 1) and its description for the page */
static void dm_load(void){
  u16 n;
  V16(DM_RV) = 0; V16(DM_ARM) = 0;
  if (V16(DM_SEL) >= V16(DM_CNT)) return;
  n = dm_head(V16(DM_TAB + 2 * V16(DM_SEL)));
  if (n == 0) return;
  sram_rwb(V16(DM_TAB + 2 * V16(DM_SEL)) + 12, DMB + 12, n - 12, 0);
  V16(DM_RV) = 1; V16(DM_INFO) = V8(DMB + 4) | (V8(DMB + 5) << 8); V16(DM_INFK) = (V8(DMB + 6) << 8) | V8(DMB + 7);
}
/* the list of recordings; sel: the one to choose (past the end: the last) */
static void dm_scan(u16 sel){
  u16 off = DM_S0, c = 0, n;
  while (c < DM_MAXR) { n = dm_head(off); if (n == 0) break; V16(DM_TAB + 2*c) = off; c++; off += n; }
  V16(DM_CNT) = c; V16(DM_FREE) = off;
  if (sel >= c) { sel = 0; if (c) sel = c - 1; }
  V16(DM_SEL) = sel;
  dm_load();
}
static void dm_pick(u16 d){                                 /* the next / previous recording */
  u16 c = V16(DM_CNT), s = V16(DM_SEL);
  if (c == 0) return;
  if (d) { s++; if (s >= c) s = 0; } else { if (s == 0) s = c; s--; }
  V16(DM_SEL) = s; dm_load();
}
static void dm_delete(void){                                /* the chosen recording out, the later ones moved down */
  u16 s = V16(DM_SEL), a, b, n;
  if (V16(DM_RV) == 0) return;
  a = V16(DM_TAB + 2*s); b = V16(DM_FREE);
  if (s + 1 < V16(DM_CNT)) b = V16(DM_TAB + 2*s + 2);
  n = V16(DM_FREE) - b;
  if (n) { sram_rwb(b, DMB, n, 0); sram_rwb(a, DMB, n, 1); }
  dm_term(a + n);
  dm_scan(s);
}
/* replay the stream at p (header first) */
static void dm_play(u32 p, u16 att){
  u16 loc = V8(p + 4), two = V8(p + 5) - 1, n = (V8(p + 8) << 8) | V8(p + 9);
  V16(DM_LEN) = (V8(p + 6) << 8) | V8(p + 7);
  V32(DM_PTR) = p + 12; V32(DM_END) = p + 12 + (u32)n * 5;
  dm_begin(loc, two, V8(p + 10) & 7);
  V16(DM_NT) = V8(p + 12);                                  /* the first event's pass (0) */
  V16(DM_ATT) = att; V16(DM_ON) = 2;
}
static void mn_enter(void); static void mn_page(u16 pg, u16 line); static void at_scene(u16 sc, u16 mode);
/* a demo ends: back to the recorder page, or on with the attract loop (pressed: the main menu) */
static void dm_end(u16 pressed){
  u16 mode = V16(DM_ON), att = V16(DM_ATT);
  V16(DM_ON) = 0; V16(DM_ATT) = 0; V16(DM_FW) = 0; V16(DM_OSP) = 0;
  loc_quiet(); snd_halt_all(); pts_off(); vreg(1, 0x34);
  V16(DEAD) = 0; V16(DFADE) = 0; V16(DFADES) = 0; V16(PAUSE) = 0;
  V16(HITRULE) = V16(DM_RUL) & 1; V16(0xFF414A) = V16(DM_RUL) >> 1;
  if (mode == 1) dm_save();
  if (att) { if (pressed) mn_enter(); else { V16(0xFF4102) = 1; at_scene(7, 4); } return; }   /* AT_GO: the loop again */
  mn_enter(); mn_page(3, 5); if (mode == 1) dm_scan(DM_MAXR); else dm_scan(V16(DM_SEL));   /* the PLAY line, the new recording chosen */
}
/* the attract loop: the next ROM demo (0 = none built in) */
static u16 dm_attract(void){
  u16 n = demo_n, i;
  if (n == 0) return 0;
  i = V16(DM_IDX); if (i >= n) i = 0;
  V16(DM_IDX) = i + 1;
  dm_play((u32)(demo_data + demo_off[i]), 1);
  return 1;
}
/* once a game pass while a demo runs, before frame_logic: the pads of this pass. 1 = the demo ended (skip the pass) */
static u16 dm_tick(void){
  u16 k = V16(DM_K), p1, p2, pv = V16(DM_PV);
  *(volatile u8*)0xA1000B = 0x40;
  p1 = read_padx((volatile u8*)0xA10003);
  V16(DM_PV) = p1;
  if (V16(DM_ON) == 1) {                                    /* recording */
    if (p1 & ~pv & 0x80) { dm_end(0); return 1; }           /* pad 1 START: done */
    p2 = read_padx((volatile u8*)0xA10005);
    p1 &= ~0x0180;                                          /* no pause */
    if (V16(0xFF4140) == 1) p2 &= ~0x0180; else p2 &= ~0x0100;   /* P2ST: START joins agent 2, never pauses him */
    if (k == 0 || p1 != V16(DM_P1) || p2 != V16(DM_P2) || (u16)(k - V16(DM_LK)) >= 255) {
      u32 q = V32(DM_PTR);
      if (q + 5 > V32(DM_END)) { dm_end(0); return 1; }     /* the stream is full */
      V8(q) = (u8)(k - V16(DM_LK)); V8(q + 1) = (u8)(p1 >> 8); V8(q + 2) = (u8)p1; V8(q + 3) = (u8)(p2 >> 8); V8(q + 4) = (u8)p2;
      V32(DM_PTR) = q + 5; V16(DM_NEV) = V16(DM_NEV) + 1; V16(DM_LK) = k;
    }
    V16(DM_P1) = p1; V16(DM_P2) = p2;
    if (k >= DM_MAXK) { dm_end(0); return 1; }
  } else {                                                  /* replay */
    if (V16(DM_ATT)) { p2 = read_padx((volatile u8*)0xA10005); pv = (p1 & ~pv) | (p2 & ~V16(DM_PV2)); V16(DM_PV2) = p2; if (pv & 0xF0) { dm_end(1); return 1; } }   /* attract: A, B, C or START -> the menu */
    else { if (p1 & ~pv & 0x80) { dm_end(0); return 1; } }               /* recorder: START stops */
    if (k >= V16(DM_LEN)) { dm_end(0); return 1; }
    for (;;) {
      u32 q = V32(DM_PTR);
      if (q >= V32(DM_END)) break;
      if (k != V16(DM_NT)) break;
      V16(DM_P1) = (V8(q + 1) << 8) | V8(q + 2); V16(DM_P2) = (V8(q + 3) << 8) | V8(q + 4);
      q += 5; V32(DM_PTR) = q;
      if (q < V32(DM_END)) V16(DM_NT) = k + V8(q);
    }
  }
  V16(DM_K) = k + 1;
  return 0;
}
