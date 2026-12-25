/* the port's own additions around play:
 *  - Player 2's HUD panel text: the original shows how to join in a one-player game. With the SEGA 32X rules it reads
 *    "PRESS / START"; "START / TO / RESUME" after a two-player save was resumed (or a player dropped out); "GAME / OVER" for a player
 *    who died. The texts are window-plane tiles (tables/hudagent2.c) in the original's large font, sent to VRAM tiles $500-$51F
 *    (the Genesis enemy buffers, unused on the 32X) by the V-int when the text changes.
 *  - Pause: START shows a box in the middle of the playfield, PAUSED with RESUME (default) and, with two players in the game, DROP OUT;
 *    UP / DOWN choose, START selects. Only the pausing player's pad is read. With one agent left: RESUME and EXIT TO MENU, with
 *    AREA PROGRESS / WILL RESET under it while EXIT is chosen (the save is from the area's start).
 *  - Saved progress (battery RAM, odd bytes from $200401: "SV1", 64 bytes, 16-bit sum): written as soon as the exit is reached (sv_areaend),
 *    again when each area starts (le_next, hq_leave, final_leave) and when a city ends (city_done: area byte $FE = HQ, $FD = the final mission screen): the area, the
 *    cities' states and count, the city shown, the HQ random index, the score digits, health, weapons and ammo, the current weapon, two
 *    players and each one's status. Cleared at the game's end (mission failed, win). RESUME MISSION loads it and starts the saved area
 *    (or HQ / the final mission screen) with the agent whose pad pressed it; the other one can join with START; one who was GAME OVER stays out and
 *    cannot press it, nor can player 2 on a save he never joined (sv_who).
 *  - Ammo box: when every player in the game has no ammo left in any weapon, one ammo box (pickup kind 6, as an enemy's ammo
 *    drop: 50 for the pistol or the machine gun) falls in near the area's exit, once per area; it is kept off screen until taken. */
extern const unsigned char *const hp2_tab[1];   /* pointers/gptr_hp2.c: the tiles of tables/hudagent2.c */
#define P2_SH  0xFF4130     /* player 2 panel text shown (0xFFFF none yet) */
#define P2_NOW 0xFF4132     /* text to show */
#define PSEL   0xFF4134     /* pause: 0 RESUME, 1 DROP OUT (one agent left: EXIT TO MENU) */
#define SV_2P  0xFF4136     /* the game was resumed from a two-player save: player 2 can rejoin */
#define SVB    0xFF4300     /* the save's 40 bytes */
#define SVN    64
#define SVB_HL 17           /* player 1's health in it (player 2's 16 further) */
#define AMB    0xFF413A     /* 1 = this area's ammo box was given (restart clears it) */
#define AMBK   0xFF413C     /* its pickup slot while it waits (0xFFFF none): kept when off screen */
#define HP2T   0x500        /* VRAM tile of the panel's 32 cells */

/* ---- player 2's panel ---- */
static void p2_panel(void); static void p2_to(u16 p);
static void hp2_frame(void){ p2_panel(); }           /* agents.c: player 2's panel */

/* ---- battery RAM: the save ---- */
static u16 sv_wpn(u32 a){                            /* 6 weapon slots (0-6 or $FF), 6 ammo counts (0-100), the current slot (0-5) */
  u16 k;
  for (k = 0; k < 6; k++) { u16 w = V8(a + k); if (w > 6) { if (w != 0xFF) return 0; } if (V8(a + 6 + k) > 100) return 0; }
  if (V8(a + 12) > 5) return 0;
  return 1;
}
static u16 sv_stat(u16 p){                           /* an agent's status when the save in SVB is resumed */
  u16 st = V8(SVB + (p ? 32 : 54)), a = SVB_HL;
  if (p == 0) { if (st == 0) st = 1; }
  if (p) a += 16;
  if (st == 1) { if (V8(SVB + 0) < 0xFD) { if (V8(0xFF4300UL + a) == 0) { if (V8(0xFF4301UL + a) == 0) st = 3; } } }   /* he was dying as the area
                                                        ended: out (a city's end gives him new health, as in play) */
  return st;
}
#define RSM    0xFF41FA     /* RESUME MISSION: who may press (bit 0 agent 1, bit 1 agent 2); set at the menu */
#define RSW    0xFF41FC     /* who pressed (0 / 1): he plays, the other one can join with START */
static u16 sv_who(void){                             /* the agents of the save in SVB who can play: playing or dropped out */
  u16 m = 0, s = sv_stat(0);
  if (s == 1 || s == 2) m = 1;
  s = sv_stat(1);
  if (s == 1 || s == 2) m |= 2;
  return m;
}
static u16 sv_valid(void){                           /* the values of a save whose sum is right: anything out of range = no save */
  u16 k, loc = V8(SVB + 0), h;
  if (loc != 0xFE) { if (loc != 0xFD) { if (loc >= ((const u16*)gptr[35])[0]) return 0; } }
  for (k = 0; k < 6; k++) if (V8(SVB + 1 + k) > 2) return 0;   /* the cities: 0 not yet, 1 crisis, 2 done */
  if (V8(SVB + 7) > 5) return 0;                     /* cities done */
  if (V8(SVB + 8) > 4) return 0;                     /* the city shown */
  if (((V8(SVB + 9) << 8) | V8(SVB + 10)) > 0x1FE) return 0;   /* HQ random index */
  for (k = 0; k < 6; k++) if (V8(SVB + 11 + k) > 9) return 0;  /* score digits */
  h = (V8(SVB + 17) << 8) | V8(SVB + 18);
  if (h > 5000) return 0;
  if (sv_wpn(SVB + 19) == 0) return 0;
  if (V8(SVB + 32) > 3) return 0;                    /* player 2: 0 none, 1 playing, 2 can rejoin, 3 game over */
  if (V8(SVB + 54) > 3) return 0;                    /* player 1: the same (0 = playing: a save from before) */
  for (k = 55; k < 58; k++) if (V8(SVB + k) > 5) return 0;   /* the badge counts */
  if (sv_stat(0) != 1) { if (sv_stat(1) != 1) return 0; }    /* nobody playing */
  if (V8(SVB + 32)) {
    h = (V8(SVB + 33) << 8) | V8(SVB + 34);
    if (h > 5000) return 0;
    if (sv_wpn(SVB + 35) == 0) return 0;
    for (k = 0; k < 6; k++) if (V8(SVB + 48 + k) > 9) return 0;
  }
  return 1;
}
static void sv_io(u16 wr){                           /* 1 write SVB (wr 2: clear the slot); 0 read into SVB, SV_OK = valid; save-RAM bytes $200-
                                                        ($200401 ...), through attract.c sram_rw */
  u16 i, sum = 0, ok = 1;
  if (wr == 2) { V8(SRB) = 0; V8(SRB + 1) = 0; V8(SRB + 2) = 0; sram_rw(0x200, 3, 1); }
  else if (wr) {
    V8(SRB) = 'S'; V8(SRB + 1) = 'V'; V8(SRB + 2) = '1';
    for (i = 0; i < SVN; i++) { u8 v = V8(SVB + i); V8(SRB + 3 + i) = v; sum += v; }
    V8(SRB + 3 + SVN) = (u8)(sum >> 8); V8(SRB + 4 + SVN) = (u8)sum;
    sram_rw(0x200, 5 + SVN, 1);
  } else {
    sram_rw(0x200, 5 + SVN, 0);
    if (V8(SRB) != 'S') ok = 0;
    if (V8(SRB + 1) != 'V') ok = 0;
    if (V8(SRB + 2) != '1') ok = 0;
    for (i = 0; i < SVN; i++) { u8 v = V8(SRB + 3 + i); V8(SVB + i) = v; sum += v; }
    if (V8(SRB + 3 + SVN) != (u8)(sum >> 8)) ok = 0;
    if (V8(SRB + 4 + SVN) != (u8)sum) ok = 0;
  }
  if (wr == 0) { if (ok) ok = sv_valid(); V16(SV_OK) = ok; }
}
static void sv_fill(void);
static void sv_write(void){ sv_fill(); sv_io(1); }   /* at the start of an area */
static void sv_hq(u16 m){                            /* a city was finished: m 0xFE = HQ (the conference room),
                                                        0xFD = the final mission screen; saved before HQ picks the next crises, which
                                                        come out the same on RESUME (they follow the saved HQ random index) */
  sv_fill(); V8(SVB + 0) = (u8)m; sv_io(1);
}
static void sv_areaend(void){                        /* the exit is reached (first frame of the fade): what RESUME needs is saved now, not
                                                        after COMM-NET: the next area's number, or the finished city and HQ / the final mission screen */
  u16 c = hc_city[V16(CURLOC)], k = V16(CURLOC) + 1, last = 0, p;
  if (V16(0xFFE000)) return;                          /* a demo */
  if (k >= ((const u16*)gptr[35])[0]) last = 1; else if (hc_city[k] != c) last = 1;
  if (last && c >= 5) return;                         /* the game is won: city_done clears the save */
  for (p = 0; p < 2; p++) { if (p && V16(0xFF4140) == 0) break; p2_to(p); sc_add(); }   /* points still pending go into the totals: the next area's start clears them */
  p2_to(0);
  sv_fill();
  V8(SVB + 0) = (u8)k;
  if (last) {                                         /* as city_done */
    k = V16(HQ_DONE) + 1;
    V8(SVB + 1 + c) = 2; V8(SVB + 7) = (u8)k;
    V8(SVB + 0) = 0xFE; if (k >= 5) V8(SVB + 0) = 0xFD;
  }
  sv_io(1);
}
static void sv_fill(void){
  u16 k;
  V8(SVB + 0) = (u8)V16(CURLOC);
  for (k = 0; k < 6; k++) V8(SVB + 1 + k) = V8(HQ_ST + k);
  V8(SVB + 7) = (u8)V16(HQ_DONE); V8(SVB + 8) = (u8)V16(HQ_CITY);
  V8(SVB + 9) = (u8)(V16(HQ_RA) >> 8); V8(SVB + 10) = (u8)V16(HQ_RA);
  for (k = 0; k < 6; k++) V8(SVB + 11 + k) = V8(SCD + k);
  V8(SVB + 17) = (u8)(V16(HEALTH) >> 8); V8(SVB + 18) = (u8)V16(HEALTH);
  for (k = 0; k < 6; k++) { V8(SVB + 19 + k) = (u8)V16(WSLOT + 2*k); V8(SVB + 25 + k) = (u8)V16(WAMMO + 2*k); }
  V8(SVB + 31) = (u8)V16(WCUR);
  V8(SVB + 32) = 0;
  for (k = 33; k < SVN; k++) V8(SVB + k) = 0;
  { u16 st = V16(0xFF4140);                           /* player 2 (agents.c): his status, health, weapons, score */
    V8(SVB + 32) = (u8)st;
    if (st) {
      V8(SVB + 33) = (u8)(V16(P2A(18)) >> 8); V8(SVB + 34) = (u8)V16(P2A(18));
      for (k = 0; k < 6; k++) { V8(SVB + 35 + k) = (u8)V16(P2A(28) + 2*k); V8(SVB + 41 + k) = (u8)V16(P2A(40) + 2*k); }
      V8(SVB + 47) = (u8)V16(P2A(52));
      for (k = 0; k < 6; k++) V8(SVB + 48 + k) = V8(P2A(56) + k);
    } }
  V8(SVB + 54) = (u8)V16(0xFF4142);                   /* player 1's status (P1ST), and the badge counts of agents.c: P1BD, P2BD, P2JD */
  V8(SVB + 55) = (u8)V16(0xFF41B0); V8(SVB + 56) = (u8)V16(0xFF41AE); V8(SVB + 57) = (u8)V16(0xFF41AC);
}
static void p2_newgame(u16 two);
static void sv_clear(void){ sv_io(2); V16(SV_OK) = 0; V16(SV_2P) = 0; }
static void sv_resume(void){                         /* RESUME MISSION: the saved area; who pressed plays (RSW) */
  u16 k, h, s1, s2;
  sv_io(0);
  if (V16(SV_OK) == 0) { new_game(); return; }
  V32(0xFF0F70) = (u32)hq_tab; V32(0xFF0F74) = (u32)cn_tab;   /* tab_init */
  for (k = 0; k < 6; k++) V8(HQ_ST + k) = V8(SVB + 1 + k);
  V16(HQ_DONE) = V8(SVB + 7); V16(HQ_CITY) = V8(SVB + 8);
  V16(HQ_RA) = (V8(SVB + 9) << 8) | V8(SVB + 10);
  for (k = 0; k < 6; k++) V8(SCD + k) = V8(SVB + 11 + k);
  V16(SCORE) = 0;
  for (k = 0; k < 6; k++) {
    u16 w = V8(SVB + 19 + k); if (w == 0xFF) w = 0xFFFF;
    V16(WSLOT + 2*k) = w; V16(WAMMO + 2*k) = V8(SVB + 25 + k);
  }
  V16(WCUR) = V8(SVB + 31); V16(WINIT) = 0x5446;      /* restart() keeps the inventory */
  V16(SV_2P) = 0;
  p2_newgame(0);
  s1 = sv_stat(0); s2 = sv_stat(1);                   /* the other one, if he can play, waits as dropped out (START TO RESUME); GAME OVER stays */
  if (V16(RSW)) { s2 = 1; if (s1 == 1) s1 = 2; } else { s1 = 1; if (s2 == 1) s2 = 2; }
  V16(0xFF4142) = s1;
  { u16 st = s2;
    V16(0xFF4140) = st;
    if (st) {
      h = (V8(SVB + 33) << 8) | V8(SVB + 34);
      V16(P2A(18)) = h; V16(P2A(26)) = h; V16(P2A(62)) = h; V16(P2A(70)) = h;   /* health; shown, last, carried */
      for (k = 0; k < 6; k++) { u16 w = V8(SVB + 35 + k); if (w == 0xFF) w = 0xFFFF; V16(P2A(28) + 2*k) = w; V16(P2A(40) + 2*k) = V8(SVB + 41 + k); }
      V16(P2A(52)) = V8(SVB + 47);
      for (k = 0; k < 6; k++) V8(P2A(56) + k) = V8(SVB + 48 + k);
    } }
  V16(0xFF41B0) = V8(SVB + 55); V16(0xFF41AE) = V8(SVB + 56); V16(0xFF41AC) = V8(SVB + 57);
  V16(0xFF4146) = 0xFFFF;                             /* P2PREV: held buttons are no presses */
  h = (V8(SVB + 17) << 8) | V8(SVB + 18);
  V16(P2_SH) = 0xFFFF; V16(PADPREV) = 0xFFFF;
  V16(SCP) = 0xFFFF; V16(SCP + 2) = 0xFFFF; V16(SCP + 4) = 0xFFFF;
  if (V8(SVB + 0) >= 0xFD) {                          /* saved at HQ: the conference room or the final mission screen */
    V16(HEALTH) = h; V16(LEHP) = h;
    loc_quiet();
    if (V8(SVB + 0) == 0xFE) hq_enter(); else fl_start(2);
    return;
  }
  V16(GMODE) = 0;
  loc_quiet(); V16(CURLOC) = V8(SVB + 0);
  V16(DFADE) = 0; V16(DFADES) = 0;
  loc_load();
  VDPC32 = 0xC0000000UL | (0x40UL << 16); call_copy_l((const void*)gptr[G_HUDPAL], 8);
  V16(HEALTH) = h; V16(HSHOW) = h; hud_set(h); V16(HLASTH) = h; V16(LEHP) = h;
  V16(SCP) = 0xFFFF; V16(SCP + 2) = 0xFFFF; V16(SCP + 4) = 0xFFFF; hud_score();
  hud_icon();
  V16(P2_SH) = 0xFFFF;
  V16(PADPREV) = 0xFFFF;
  vreg(1, 0x74);
}

/* ---- pause ---- */
static void mn_enter(void);
static u16 ps_players(void);                         /* agents.c: the agents playing and not down */
static u16 p_alive(u16 p);
static u16 ps_dying(void){                           /* an agent is going down (his fall runs on after the pause): no area skip */
  u16 p;
  for (p = 0; p < 2; p++) { if (V16(p ? 0xFF4140UL : 0xFF4142UL) == 1) { if (p_alive(p) == 0) return 1; } }
  return 0;
}
static u16 ps_input(u16 pad, u16 ed){                 /* 1 = paused this frame (no game step) */
  if (V16(PAUSE) == 0) {
    if ((ed & 0x80) == 0) return 0;
    V16(PAUSE) = 1; V16(PSEL) = 0;
    return 1;
  }
  if ((pad & 0x70) == 0x70) {                         /* the area skip: paused, A + B + C held, LEFT / RIGHT */
    if ((ed & 0x0C) && ps_dying() == 0) { loc_switch((ed & 0x04) ? -1 : 1); V16(PAUSE) = 1; V16(PSEL) = 0; }   /* the new area starts paused: held buttons do nothing, and one can go on */
    return 1;                                         /* with A + B + C held the box does not move */
  }
  if (ed & 0x03) V16(PSEL) = V16(PSEL) ^ 1;          /* UP / DOWN */
  if (ed & 0x80) {                                    /* START only */
    if (V16(PSEL) == 0) { V16(PAUSE) = 0; return 1; }
    V16(PAUSE) = 0;                                   /* DROP OUT (two agents playing): agents.c takes the agent out, PSEL stays 1 */
    if (ps_players() > 1) return 1;
    loc_quiet();                                      /* EXIT TO MENU (one agent left): the save of the area's start stays */
    mn_enter();
  }
  return 1;
}
#ifdef MISSLOG
static void ml_draw(void);                           /* framelog.c */
#endif
static void ps_draw(void){                           /* the box: x 80-175, lines 76-123 of the screen (one agent left: x 68-187, to line 149 with the note) */
  u16 s;
  if (V16(PAUSE) == 0) return;
  s = V16(PSEL);
#ifdef MISSLOG
  ml_draw();
#endif
  if (ps_players() < 2) {                             /* RESUME, EXIT TO MENU */
    dl_top(TXI + 1, 104, 82);
    if (s) { dl_top(TXI + 2, 104, 98); dl_top(TXI + 10, 80, 110); dl_top(TXI + 11, 76, 126); dl_top(TXI + 12, 88, 136); dl_top(TXI + 8, 68, 76); }
    else { dl_top(TXI + 3, 104, 98); dl_top(TXI + 9, 80, 110); dl_top(TXI + 7, 68, 76); }
    return;
  }
  dl_top(TXI + 1, 104, 82);
  if (s == 0) dl_top(TXI + 3, 104, 98); else dl_top(TXI + 2, 104, 98);
  if (s == 1) dl_top(TXI + 5, 96, 110); else dl_top(TXI + 4, 96, 110);
  dl_top(TXI + 0, 80, 76);
}

/* ---- the ammo box ---- */
static void am_check(void){
  u16 s, k;
  if (V16(AMBK) != 0xFFFF) {                          /* taken (flying off) or gone: no longer kept */
    k = V16(AMBK);
    if (PW(k, 0) == 0xFFFF) V16(AMBK) = 0xFFFF; else if (PW(k, 14) == 2) V16(AMBK) = 0xFFFF;
  }
  if (V16(AMB)) return;
  if (V16(DEAD)) return;
  if (V16(LEST) >= 3) return;
  for (s = 0; s < 6; s++) { if (V16(WSLOT + 2*s) != 0xFFFF) { if (V16(WAMMO + 2*s)) return; } }
  if (V16(0xFF4140) == 1) { for (s = 0; s < 6; s++) { if (V16(P2A(28) + 2*s) != 0xFFFF) { if (V16(P2A(40) + 2*s)) return; } } }   /* player 2 too */
  for (k = 0; k < PKN; k++) { if (PW(k, 0) == 0xFFFF) break; }
  if (k >= PKN) return;
  { short ex = (short)LW(19), x;
    if (ex < (short)(LW(1) >> 1)) x = ex + 40; else x = ex - 40;    /* inside the area from its exit */
    if (x < 8) x = 8;
    short y = (short)(((short)pk_top(x) + (short)LW(2)) >> 1);
    pk_spawn(6, x, 60, y); }
  if (PW(k, 0) != 0xFFFF) { V16(AMB) = 1; V16(AMBK) = k; }
}
