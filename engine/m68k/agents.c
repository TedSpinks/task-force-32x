/* two agents (DUAL AGENT MISSION).
 * The game code keeps one player in its RAM fields (XP, HEALTH, the inventory, the fire script, ...). Player 2's copy of those fields
 * lives 32 KB higher ($FF8000 + the same offsets); the game reaches every such field through the agent base in register a5 (agb, set
 * by p2_to), so the player code runs for either agent. Between frames agent 1 is in place (CURP = 0). What is per player: position, facing, crouch, turn, step, fire, health, pose, death,
 * pending score, shown health, the inventory, score digits, last health, death timers, health carried, street top, fire script,
 * knock-down / throw, last input, last pad.
 * Rules (the original's unless marked "port"):
 *  - Status per agent (P1ST / P2ST): 0 not joined yet (player 2 only), 1 playing, 2 dropped out (port), 3 game over.
 *  - Pad 2's START joins player 2 whenever he is not playing (port; the original: once, by the '2' key, not in the last city), except
 *    after his GAME OVER. A first join: camera + 56, street bottom - 8, facing as player 1, 5000 health, the pistol with 100 rounds.
 *    A rejoin after DROP OUT keeps his health, weapons and score (port). Player 1 rejoins with pad 1's START the same way.
 *  - Location start: both playing: player 1 at the start x - 16, player 2 at the start x, 4 lines lower; quota x 1.5 (rounded up), as set
 *    here for the agents then playing; a join, drop-out or death during the area leaves it (the original);
 *    the random spawn interval is halved while both play.
 *  - Camera: aims at the mean of the agents' x + 8; every agent is kept in [camera - 4, camera + 117].
 *  - Enemies each pick a living agent as their target (re-pick 1 in 64 a tick, at once when the target is out).
 *  - Enemy shots and explosions test every playing agent; with FRIENDLY FIRE on (the original), an agent's shots and explosions hurt
 *    the other agent too (pistol / machine gun: 25). Kills score to the shooter; pickups go to who touches them.
 *  - Either living agent at the exit ends the location.
 *  - One agent dies while the other plays: his death animation, then he is out (GAME OVER on his panel, score kept). The last one:
 *    the normal mission failed.
 *  - Pause: the pad that pressed START is read alone; RESUME, and DROP OUT while two play, EXIT TO MENU for the last one (save.c).
 * Player 2's HUD: the panel states of tables/hudagent2.c (window rows 18-26 at VRAM tiles $500-$547): the texts, or ACTIVE with his weapon
 * icon and health digits pasted 69 lines lower than player 1's (his panel sits 69 lines below); his score digit pairs in red in the
 * bottom strip, columns 18-26 (VRAM $548-$562). Player 1's panel shows START TO RESUME / GAME OVER (rows 9-17, VRAM $563-$5AA) when
 * he is out. */
#define pt_s(i)
#define pt_e(i)
#define P2ST   0xFF4140
#define P1ST   0xFF4142
#define CURP   0xFF4144
#define P2PREV 0xFF4146
#define PPAD   0xFF4148     /* the pad that paused (0 / 1) */
#define FFOFF  0xFF414A     /* 1 = FRIENDLY FIRE off (OPTIONS) */
#define BOWN   0xFF4150     /* owner of each player bullet (bytes) */
#define OOWN   0xFF4154     /* owner of each object (bytes) */
#define ETGT   0xFF415C     /* target agent of each enemy (bytes) */
#define ADEAD  0xFF4164     /* frames since every agent was down (mission failed fade) */
#define P2PS   0xFF4166     /* player 2 panel key shown */
#define P2SCS  0xFF416A     /* his score pairs shown (3 words) */
#define P1PS   0xFF4170     /* player 1 panel: 0 his own, 1 START TO RESUME, 2 GAME OVER */
#define P1PW   0xFF4172
#define P2REQ  0xFF4174     /* V-int: 1 panel, 2 score */
#define P2HSH  0xFF4176     /* health shown on his panel */
#define P2RM   0xFF41E4     /* V-int: the panel's tile rows to send (bits 0-8), bit 9 its nametable */
#define P2W(o) V16(P2A(o))  /* player 2's field at offset o (P2A), whichever agent is in place */
#define P2L(o) S32(P2A(o))
#define A1W(a) V16(a)       /* agent 1's field (an absolute address, written with UL) */
#define PO_XP 0
#define PO_YP 4
#define PO_FACE 8
#define PO_CROUCH 10
#define PO_HEALTH 18
#define PO_DEAD 22
#define PO_SCORE 24
#define PO_WSLOT 28
#define PO_WAMMO 40
#define PO_WCUR 52
#define PO_WINIT 54
#define PO_SCD 56
#define PO_KMODE 78
#define P2BUF  0xFF4800     /* his panel, 72 tiles */
#define P2T    0x500
#define P2SCT  0x548
#define P1T    0x563
extern const unsigned char *const hp2_tab[1];
extern const void *const hp2_tab2[2];
#define hp2_sc ((const u32*)hp2_tab2[0])
static void p2_to(u16 p){ if (V16(CURP) != p) { if (p) agb = 0xFF8000UL; else agb = 0xFF0000UL; V16(CURP) = p;   /* one register */
} }

static u16 p_alive(u16 p){                            /* playing and not down */
  if (p == 0) { if (V16(P1ST) != 1) return 0; if (A1W(0xFF007CUL)) return 0; return 1; }   /* DEAD of each agent, wherever the base is */
  if (V16(P2ST) != 1) return 0;
  if (P2W(PO_DEAD)) return 0;
  return 1;
}
static u16 p2_multi(void){ if (V16(P2ST) == 1) return 1; if (V16(P1ST) != 1) return 1; return 0; }   /* not the plain one-agent game */
static u16 p2_both(void){ if (V16(P1ST) == 1) { if (V16(P2ST) == 1) return 1; } return 0; }
static u16 ps_players(void){ return p_alive(0) + p_alive(1); }   /* an agent who is down is as good as out: the other gets EXIT TO MENU */
static u16 p2_alldead(void){ if (p_alive(0)) return 0; if (p_alive(1)) return 0; return 1; }

/* ---- the start of a game, a location, a city ---- */
#define P2TD   0xFF417A     /* player 2's text: its 16 tiles (2 rows of 8) that changed since the panel took them, a bit each */
#define P2MD   0xFF419C     /* his mini icons: the same */
#define P2TU   0xFF419E     /* his text: tiles drawn on since the last clear */
static const u8 LOM[8] = {0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80}, HIM[8] = {0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF};
static void p2_tmark(u16 x, u16 w, u16 y0, u16 y1){  /* text drawn at x..x+w-1, lines y0..y1 of the 16 (game.c hud_char, hud_cursor) */
  u16 e = x + w - 1, m;
  if (w == 0) return;
  if (e > 63) e = 63;
  m = LOM[x >> 3] & HIM[e >> 3];
  if (y1 >= 8) { if (y0 >= 8) m <<= 8; else m |= m << 8; }
  V16(P2TD) = V16(P2TD) | m; V16(P2TU) = V16(P2TU) | m;
}
static void p2_tclear(void){ V16(P2TD) = V16(P2TD) | V16(P2TU); V16(P2TU) = 0; }
#define P2JD   0xFF41AC     /* cities done when player 2 first joined ($0A83) */
#define P2BD   0xFF41AE     /* player 2's badges when he went out */
#define P1BD   0xFF41B0     /* player 1's badges when he went out */
static void at_keep(u16 badges);
static u16 p2_badges(u16 d){ if (V16(P1ST) == 3) return V16(P1BD); return d; }   /* player 1's badges at the game's end (d: cities done, 6 on a win) */
static void p2_keep(u16 d){                          /* player 2's score and badges into HSL2 (attract.c), as at_keep does for player 1 */
  u16 k, b = d, h[7];
  for (k = 0; k < 7; k++) V8(0xFF41A0 + k) = 0;
  if (V16(P2ST) == 0) return;
  if (V16(P2ST) == 3) b = V16(P2BD);
  else if (d < 6) { if (d >= V16(P2JD)) b = d - V16(P2JD); }   /* ($4C3E) the last to die gets d; the port counts from his join */
  (void)h;
  for (k = 0; k < 7; k++) V8(0xFF41B8 + k) = V8(0xFF4110 + k);   /* player 1's (HSL) kept aside */
  p2_to(1); at_keep(b); p2_to(0);
  for (k = 0; k < 7; k++) { V8(0xFF41A0 + k) = V8(0xFF4110 + k); V8(0xFF4110 + k) = V8(0xFF41B8 + k); }
}

static void p2_hudinit(void){ u16 k; for (k = 0; k < 6; k++) V16(0xFF4190 + 2*k) = 0xFFFD; V16(P2TD) = 0xFFFF; V16(P2MD) = 0xFFFF; V16(P2TU) = 0xFFFF; }   /* his mini icons and text: all redrawn */
static void hud_minis(void); static void hud_text(u16 id); static void hud_text_now(u16 id); static void snd_hud_tick(void);
static void p2_fresh(void){                           /* player 2's fields for a first join (5000, the pistol) */
  u16 k;
  for (k = 0; k < 124; k += 2) P2W(k) = 0;
  P2W(110) = 0xFFFF; P2W(114) = 2; P2W(118) = 0xFFFF; P2W(120) = 0xFFFF;   /* no text yet, no cursor */
  p2_hudinit();
  for (k = 0; k < 6; k++) { P2W(PO_WSLOT + 2*k) = 0xFFFF; P2W(PO_WAMMO + 2*k) = 0; }
  P2W(PO_WSLOT) = 0; P2W(PO_WAMMO) = 100; P2W(PO_WINIT) = 0x5446;
  if (V16(0xFFE04A)) for (k = 0; k < 6; k++) { P2W(PO_WSLOT + 2*k) = k + 1; P2W(PO_WAMMO + 2*k) = 100; }   /* a demo with FULL weapons (demo.c DM_FW) */
  P2W(PO_HEALTH) = 5000; P2W(26) = 5000; P2W(62) = 5000; P2W(70) = 5000;   /* HSHOW, HLASTH, LEHP */
  V16(P2JD) = V16(0xFF0F08);
  P2W(PO_FACE) = V16(FACE);
  P2W(106) = 0xFFFF;                                   /* PADPREV: held buttons are no presses */
}
static void p2_newgame(u16 two){                      /* from new_game */
  p2_to(0);
  V16(P1ST) = 1; V16(P2ST) = 0; V16(ADEAD) = 0;
  p2_fresh();
  if (two) V16(P2ST) = 1;
  V16(P2PS) = 0xFFFF; V16(P1PS) = 0; V16(P1PW) = 0;
}
static void p2_place(u16 p, short x, short y){       /* an agent's position and per-location state */
  p2_to(p);
  if (x < 0) x = 0;
  S32(XP) = (long)x << 16; S32(YP) = (long)y << 16;
  V16(KMODE) = 0; V16(PSI) = 0; V16(TURN) = 0; V16(CROUCH) = 0; V16(FIRET) = 0; V16(SCORE) = 0;
  if (V16(DEAD)) { V16(DEAD) = 0; }
  p2_to(0);
}
#ifdef MISSLOG
static void ml_area(void);
#endif
static void am_refill(void);
static void p2_locstart(void){                        /* end of loc_load: positions, quota */
  short sx = (short)LW(4), sy = (short)LW(5);
  u16 j;
#ifdef MISSLOG
  ml_area();                                          /* framelog.c */
#endif
  for (j = 0; j < 8; j++) V8(ETGT + j) = 0;
  pts_off();
  am_refill();                                        /* save.c */
  V16(ADEAD) = 0;
  if (p2_multi() == 0) return;
  if (p2_both()) {
    p2_place(0, sx - 16, sy); p2_place(1, sx, sy + 4);
    { short q = (short)V16(QUOTA); V16(QUOTA) = (u16)(q + (q >> 1) + (q & 1)); }   /* x 1.5 rounded up ($3F5B) */
  } else if (V16(P2ST) == 1) p2_place(1, sx - 8, sy);
  else p2_place(0, sx - 8, sy);
  if (V16(P2ST) == 1) { p2_hudinit(); p2_to(1); hud_text_now(1); snd_play(4, 1); hud_minis(); p2_to(0); }   /* his name text, his start sound 14 */
}
static void city_start(void);
static void p2_citystart(void){                       /* after hq_leave / final_leave's city_start: player 2's too */
  if (V16(P2ST) == 0) return;
  if (V16(P2ST) == 3) return;
  p2_to(1); city_start(); p2_to(0);
}

/* ---- joining, dropping out ---- */
static void p2_join(u16 p){
  short cb = (short)(S32(CAM) >> 16), y = (short)LW(2) - 8;
  if (p == 1) { if (V16(P2ST) == 0) p2_fresh(); V16(P2ST) = 1; }
  else V16(P1ST) = 1;
  p2_place(p, cb + 56, y);
  p2_to(p); V16(FACE) = 1; V16(PADPREV) = 0xFFFF; if (V16(HEALTH) == 0) V16(HEALTH) = 5000;
  snd_play(4, 1);                                     /* $450C player start (player 2: entry 14) */
  if (p == 1) { p2_hudinit(); hud_text(1); hud_minis(); }   /* his name typed on his panel */
  p2_to(0);
}
static u16 rd_pad2(void){ if (V16(0xFFE000)) return V16(0xFFE006);   /* a demo: this pass's recorded pad 2 (demo.c) */
  *(volatile u8*)0xA1000B = 0x40; return read_padx((volatile u8*)0xA10005); }
static void p2_joincheck(u16 pad2){                   /* pad 2's START, one-agent game */
  u16 ed2 = pad2 & ~V16(P2PREV);
  V16(P2PREV) = pad2;
  if ((ed2 & 0x80) == 0) return;
  if (V16(P2ST) == 3) return;
  if (V16(P2ST) == 1) return;
  if (V16(LEST) >= 3) return;
  if (V16(DEAD)) return;
  p2_join(1);
}
static void p2_drop(u16 p){                           /* DROP OUT: stats kept */
  p2_to(p); V16(KMODE) = 0; V16(PSI) = 0; p2_to(0);
  if (p == 1) V16(P2ST) = 2; else V16(P1ST) = 2;
}

/* ---- one frame of the game with two agents (or player 2 alone) ---- */
static void player_step(u16 pad, u16 ed);
static void world_step(void);
static void game_step(u16 pad, u16 ed){ pt_s(4); player_step(pad, ed); pt_e(4); pt_s(5); world_step(); pt_e(5); }
static void p2_camera(void){                          /* the mean of the agents' x + 8 (one agent: his x) */
  long xs = 0, tg = S32(TGT), cam = S32(CAM); u16 n = 0;
  if (p_alive(0)) { xs += S32(XP); n++; }
  if (p_alive(1)) { xs += P2L(PO_XP); n++; }
  if (n == 0) return;
  if (n == 2) xs = (xs >> 1) + ((long)8 << 16);
  long d = xs - tg;
  if (d >= ((long)62 << 16)) tg += STEP3;
  else if (d >= ((long)57 << 16)) tg += UNIT7;
  else if (d < ((long)48 << 16)) tg -= STEP3;
  else if (d < ((long)55 << 16)) tg -= UNIT7;
  if (tg < 0) tg = 0;
  if (tg > ((long)LW(3) << 16)) tg = (long)LW(3) << 16;
  long df = tg - cam;
  if (df > 0) { long st = (df >> 5) + (df >> 8) + UNIT7; if (st > df) st = df; cam += st; }
  if (df < 0) { df = -df; long st = (df >> 5) + (df >> 8) + UNIT7; if (st > df) st = df; cam -= st; }
  S32(TGT) = tg; S32(CAM) = cam;
}
static void p2_deathanim(u16 p){                      /* an agent who is down: the death frames, then out (GAME OVER) */
  p2_to(p);
  u16 t = V16(DTIME) + 1, sb = V16(DSUB) + 1;
  V16(DTIME) = t;
  if (sb >= 7) { sb = 0; if (V16(DTK) < 12) V16(DTK) = V16(DTK) + 1; }
  V16(DSUB) = sb;
  p2_to(0);
  if (t >= 200) { if (p2_alldead() == 0) { if (p == 1) { V16(P2ST) = 3; V16(P2BD) = V16(0xFF0F08) - V16(P2JD); } else { V16(P1ST) = 3; V16(P1BD) = V16(0xFF0F08); } } }   /* badges: cities done while he played ($F506 / $F508) */   /* out, the other one plays on */
}
static void mn_enter(void);
static u16 p2_frame(u16 pad1, u16 ed1){                /* 1 = left the game (menu) */
  u16 pad2 = rd_pad2(), ed2 = pad2 & ~V16(P2PREV), p;
  V16(P2PREV) = pad2;
  if (V16(LEST) >= 3) { le_leave(); return 0; }
  if (p2_alldead()) {                                  /* every agent down: the mission-failed fade, as one agent's death */
    u16 t = V16(ADEAD) + 1; V16(ADEAD) = t;
    for (p = 0; p < 2; p++) { if (V16(p ? P2ST : P1ST) == 1) p2_deathanim(p); }
    if (t < 392) world_step();
    if (t >= 320) fade_step(t - 320);
    if (t >= 450) { p2_to(0); V16(DEAD) = 1; death_restart(); return 1; }
    return 0;
  }
  /* pause: the pad that pressed START */
  if (V16(PAUSE)) {
    u16 pd = V16(PPAD) ? pad2 : pad1, e = V16(PPAD) ? ed2 : ed1;
    if (ed1 & 0x80) { if (V16(PPAD) == 1) e = 0; }
    ps_input(pd, e);
    if (V16(0xFF0F00)) return 1;                      /* EXIT TO MENU: left for the main menu */
    if (V16(PAUSE) == 0) { if (V16(PSEL)) { p2_drop(V16(PPAD)); V16(PSEL) = 0; } }
    return 0;
  }
  if (ed1 & 0x80) {
    if (V16(P1ST) == 1) { if (p_alive(0)) { V16(PPAD) = 0; ps_input(pad1, ed1); return 0; } }
    else if (V16(P1ST) == 2) p2_join(0);
  }
  if (ed2 & 0x80) {
    if (V16(P2ST) == 1) { if (p_alive(1)) { V16(PPAD) = 1; ps_input(pad2, ed2); return 0; } }
    else if (V16(P2ST) != 3) p2_join(1);
  }
  /* the agents */
  pt_s(1);
  u16 ph = V16(PHASE) + 1; if (ph >= 7) ph = 0; V16(PHASE) = ph;
  for (p = 0; p < 2; p++) {
    if (V16(p ? P2ST : P1ST) != 1) continue;
    u16 pd = p ? pad2 : pad1, e = p ? ed2 : ed1;
    p2_to(p);
    if (V16(DEAD)) { p2_to(0); p2_deathanim(p); continue; }
    player_step(pd, e);
    if (V16(HEALTH) == 0) { V16(KMODE) = 0; V16(DEAD) = 1; V16(DTIME) = 0; V16(DSUB) = 0; V16(DTK) = 0; }
    p2_to(0);
  }
  pt_e(1);
  p2_camera();
  pt_s(2); world_step(); pt_e(2);
  for (p = 0; p < 2; p++) {                            /* hits taken in the world step */
    if (V16(p ? P2ST : P1ST) != 1) continue;
    p2_to(p);
    if (V16(DEAD) == 0) { if (V16(HEALTH) == 0) { V16(KMODE) = 0; V16(DEAD) = 1; V16(DTIME) = 0; V16(DSUB) = 0; V16(DTK) = 0; } }
    p2_to(0);
  }
  return 0;
}

/* ---- the world step's per-agent parts ---- */
/* ---- smoothing: what moves once a tick is drawn partway between its last two tick positions (drawlist.c). Each
 * recorder keeps, per slot, the move of its last tick (dx, dy, dz) and where that left it (x, y, z); the drawing applies the
 * move only while the slot is still where its tick left it (a slot moved since, e.g. walking or a new item, is drawn as it is). */
#define EDLT 0xFF5200       /* enemies: 8 x 16 bytes */
#define PDLT 0xFF5280       /* pickups: 16 x 16 bytes */
#define FDLT 0xFF5380       /* effects: 8 x 16 bytes */
static void dlt_put(u32 d, short x0, short y0, short z0, short x1, short y1, short z1){
  short dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
  if (dx > 48 || dx < -48) { dx = 0; dy = 0; dz = 0; }  /* a jump, not a move */
  if (dy > 48 || dy < -48) { dx = 0; dy = 0; dz = 0; }
  if (dz > 48 || dz < -48) { dx = 0; dy = 0; dz = 0; }
  V16(d) = (u16)dx; V16(d + 2) = (u16)dy; V16(d + 4) = (u16)dz;
  V16(d + 6) = (u16)x1; V16(d + 8) = (u16)y1; V16(d + 10) = (u16)z1;
}
static short en_h88(u16 i);
static void en_tickd(u16 i){
  u32 d = EDLT + ((u32)i << 4);
  u16 a0 = EW(i, E_AIR), a1;
  short x0 = 0, y0 = 0, h0 = 0;
  if (a0 != 0) { if (a0 < 0x8000) { x0 = (short)EW(i, E_X); y0 = (short)EW(i, E_Y); h0 = en_h88(i); } }   /* only an enemy in the air is recorded (speed) */
  en_tick(i);
  a1 = EW(i, E_AIR);
  if (a0 == 0 || a0 >= 0x8000) {
    if (a1 == 0 || a1 >= 0x8000) { V16(d + 14) = 0; return; }   /* on the ground before and after: nothing to smooth */
    x0 = (short)EW(i, E_X); y0 = (short)EW(i, E_Y); h0 = en_h88(i);   /* just thrown: from here (a part of this tick's move is lost) */
  }
  if (EW(i, E_ACT) == 0) { V16(d + 14) = 0; return; }
  dlt_put(d, x0, y0, h0, (short)EW(i, E_X), (short)EW(i, E_Y), en_h88(i));
  V16(d + 10) = EW(i, E_Z); V16(d + 12) = EW(i, E_FR); V16(d + 14) = V16(PHASE) + 1;   /* the state it was left in, and the phase it ticked on + 1
                                                          (the slot / phase pairing is not fixed: deaths stepped back) */
}
static void pk_tick(long cam, u16 ph);
static void pk_tickd(long cam, u16 ph){                /* pk_tick: slots ph, ph + 7, ph + 14 move this frame */
  u16 k;
  if (V16(PKC) == 0) { pk_tick(cam, ph); return; }   /* no items: nothing to record (speed) */
  for (k = ph; k < PKN; k += 7) { u32 d = PDLT + ((u32)k << 4); V16(d + 12) = PW(k, 2); V16(d + 14) = PW(k, 6); V16(d + 4) = PW(k, 4); }
  pk_tick(cam, ph);
  for (k = ph; k < PKN; k += 7) {
    u32 d = PDLT + ((u32)k << 4);
    if (PW(k, 0) == 0xFFFF) { V16(d + 6) = 0x8000; V16(d + 14) = 0; continue; }
    dlt_put(d, (short)V16(d + 12), (short)V16(d + 14), (short)V16(d + 4), (short)PW(k, 2), (short)PW(k, 6), (short)PW(k, 4));
    V16(d + 14) = ph + 1;                              /* its tick phase + 1 (drawlist.c dlt_m) */
  }
}
static void fx_step(void);
static void fx_stepd(void){                            /* fx_step (every effect, phase 6) */
  u16 k;
  if (V16(0xFF0CB0) == 0) { fx_step(); return; }       /* no effects (FXC): nothing to record (speed) */
  for (k = 0; k < FXN; k++) { u32 d = FDLT + ((u32)k << 4); u16 zy = V16(FXZY + 2*k); V16(d + 12) = FX(k, 8); V16(d + 14) = zy & 0xFF; V16(d + 4) = zy >> 8; }
  fx_step();
  for (k = 0; k < FXN; k++) {
    u32 d = FDLT + ((u32)k << 4); u16 zy = V16(FXZY + 2*k);
    if (FX(k, 0) == 0) { V16(d + 6) = 0x8000; V16(d + 14) = 0; continue; }
    dlt_put(d, (short)V16(d + 12), (short)V16(d + 14), (short)V16(d + 4), (short)FX(k, 8), (short)(zy & 0xFF), (short)(zy >> 8));
    V16(d + 14) = 7;                                   /* fx_step runs on phase 6: + 1 */
  }
}
static void p2_entick0(u16 i);
static void p2_entick(u16 i){ pt_s(7); p2_entick0(i); pt_e(7); }
static void p2_entick0(u16 i){                          /* an enemy's tick with its target agent in place */
  u16 t = V8(ETGT + i);
  if (p_alive(t) == 0) { t = t ^ 1; V8(ETGT + i) = (u8)t; }
  else if ((rnd() & 63) == 0) { u16 o = t ^ 1; if (p_alive(o)) { t = o; V8(ETGT + i) = (u8)t; } }
  if (p_alive(t) == 0) { en_tickd(i); return; }
  p2_to(t); en_tickd(i); p2_to(0);
}
static void ob_hit_player1(u16 k);
static void ob_hit_enemies(u16 k);
static void p2_obhit0(u16 k, u16 kind);
static void p2_obhit(u16 k, u16 kind){ p2_obhit0(k, kind); }
static void p2_obhit0(u16 k, u16 kind){                 /* an object against the agents or the enemies */
  u16 p, own = V8(OOWN + k);
  if (kind & 0x8000) {
    for (p = 0; p < 2; p++) { if (p_alive(p)) { p2_to(p); ob_hit_player1(k); p2_to(0); if (OW(k, 0) == 0) return; } }
    return;
  }
  p2_to(own); ob_hit_enemies(k); p2_to(0);              /* kills score to the shooter */
  if (OW(k, 0) == 0) return;
  if (V16(FFOFF)) return;
  p = own ^ 1;                                         /* friendly fire: the other agent */
  if (p_alive(p)) { p2_to(p); ob_hit_player1(k); p2_to(0); }
}
static void p2_bulkill(u16 e, u16 b){                  /* a player bullet killed enemy e: the score to its owner */
  p2_to(V8(BOWN + b)); en_kill(e); p2_to(0);
}
static void pk_collect(long cam, u16 ph);
static void p2_ebul(u16 ph, long cam){                 /* enemy bullets against the agent in place (no move: h_ebul moved them) */
  short px = (short)(S32(XP) >> 16) + 3, py = (short)(S32(YP) >> 16), h = V16(CROUCH) ? 38 : 55;
  u16 b, h0 = V16(HEALTH);
  if (kd_safe()) return;
  if (V16(DEAD)) return;
  for (b = 0; b < 8; b++) {
    u32 a = EBUL + 16*b;
    if (V16(a + 8) == 0) continue;
    short hw = 4; if (V16(a + 12) == 0) hw = 4; else hw = 5;
    short d = (short)V16(a) - px + hw;
    if ((u16)d >= (u16)(hw + hw)) continue;
    short e = (short)V16(a + 10) - py + 3;
    if ((u16)e > 7) continue;
    if ((short)V16(a + 4) + 4 >= h - 4) continue;
    V16(a + 8) = 0;
    { short hp = (short)V16(HEALTH) - 80; if (hp < 0) hp = 0; V16(HEALTH) = (u16)hp; }
  }
  if (V16(HEALTH) != h0) { snd_play(4, 3); if (V16(HEALTH)) kd_stagger(); }
}
static void p2_ffbul(void){                            /* friendly fire: player bullets against the other agent */
  u16 b, p;
  if (V16(FFOFF)) return;
  for (b = 0; b < 4; b++) {
    u32 a = BUL + 12*b;
    if (V16(a + 8) == 0) continue;
    p = V8(BOWN + b) ^ 1;
    if (p_alive(p) == 0) continue;
    if (p == 1) {                                      /* player 2 in his store: a quick test first, so he is swapped in only for a near shot */
      short px = (short)(P2L(PO_XP) >> 16) + 3, py = (short)(P2L(PO_YP) >> 16);
      short d = (short)(S32(a) >> 16) - px + 4, e = (short)V16(a + 10) - py + 3;
      if ((u16)d >= 8) continue;
      if ((u16)e > 7) continue;
    }
    p2_to(p);
    if (kd_safe() == 0) {
      short px = (short)(S32(XP) >> 16) + 3, py = (short)(S32(YP) >> 16), h = V16(CROUCH) ? 38 : 55;
      short d = (short)(S32(a) >> 16) - px + 4;
      short e = (short)V16(a + 10) - py + 3;
      if ((u16)d < 8) { if ((u16)e <= 7) { if ((short)V16(BZ + 2*b) + 4 < h - 4) {
        V16(a + 8) = 0;
        short hp = (short)V16(HEALTH) - 25; if (hp < 0) hp = 0; V16(HEALTH) = (u16)hp;
        snd_play(4, 3); if (hp) kd_stagger(); } } }
    }
    p2_to(0);
  }
}
static void p2_worldtail0(u16 ph, long cam);
static void p2_worldtail(u16 ph, long cam){ pt_s(6); p2_worldtail0(ph, cam); pt_e(6); }
static void p2_worldtail0(u16 ph, long cam){            /* end of world_step: player 2's enemy-bullet test, friendly fire, pickups */

  if (V16(P2ST) == 1) { if (P2W(PO_DEAD) == 0) {      /* his WARNING HEALTH LOW (hud_frame), read in his store: no swap unless it shows */
    u16 h = P2W(PO_HEALTH);
    if (h < P2W(62)) { if (h < 1000) { p2_to(1); hud_frame(); p2_to(0); } }
    P2W(62) = h; } }                                  /* HLASTH */

  if (ph == 2) {                                       /* hud_tick's tick: player 2's points into his score, the points fade */
    if (V16(P2ST) == 1) { p2_to(1); hud_ttext(); snd_hud_tick(); hud_minis(); p2_to(0); }   /* his typing, low-ammo beep, mini icons */
    if (V16(SCTK) == 0) { if (V16(P2ST) == 1) { p2_to(1); sc_add(); p2_to(0); } }
    pts_tick();
  }

  if (p_alive(1)) {                                    /* his enemy-bullet test and pickups: swapped in only when there is something to test */
    u16 b, any = 0;
    for (b = 0; b < 8; b++) { if (V16(EBUL + 16*b + 8)) any = 1; }
    if (V16(PKC)) any = 1;
    if (any) { p2_to(1); p2_ebul(ph, cam); pk_collect(cam, ph); p2_to(0); } }

  p2_ffbul();
}
static u16 p2_nearend(void){                           /* bit 0: a living agent within half a screen (64) of the area's start, bit 1: of its end */
  u16 p, n = 0;
  for (p = 0; p < 2; p++) {
    if (p_alive(p) == 0) continue;
    short px = p ? (short)(P2L(PO_XP) >> 16) : (short)(S32(0xFF0040UL) >> 16);
    if (px < 64) n |= 1;
    if (px > (short)LW(3) + 64) n |= 2;                 /* LW(3): the camera's last place */
  }
  return n;
}
static u16 p2_atexit(void){                            /* any living agent at the exit ($3FB4, the port's any-line rule) */
  u16 p, go = 0;
  short ex = (short)LW(19);
  for (p = 0; p < 2; p++) {
    if (p_alive(p) == 0) continue;
    short px = p ? (short)(P2L(PO_XP) >> 16) : (short)(S32(0xFF0040UL) >> 16);
    if ((short)LW(18) >= 0) { short d = px - ex; if (d < 0) d = -d; if (d < 16) go = 1; }
    else { short q = px; if (q < 0) q = 0; u16 d = (u16)(q - ex); if (d < 10) go = 1; }
  }
  return go;
}

/* ---- drawing: from build_frame (draw.c dl_player) ---- */
static void dl_player(long cam, u16 p2);
static void p2_draw(long cam){
  if (V16(P1ST) == 1) dl_player(cam, 0);
  if (V16(P2ST) == 1) { p2_to(1); dl_player(cam, 1); p2_to(0); }
}

/* ---- player 2's panel and score, player 1's panel when he is out ---- */
/* tiles into the panel's buffer. The panel is player 1's 69 lines lower, so every piece starts 5 lines into a tile row (buffer lines 5,
   21, 37, 53, 61): a tile's first 3 rows end its tile row, the other 5 start the row below (8 tiles of 8 long words further, at its row
   0). Written out for that one case, for speed. */
static inline __attribute__((always_inline)) void p2_tile(u32 *d, const u32 *s){
  d[5] = s[0]; d[6] = s[1]; d[7] = s[2]; d[64] = s[3]; d[65] = s[4]; d[66] = s[5]; d[67] = s[6]; d[68] = s[7];
}
#define PBT(row, col) ((u32*)(P2BUF + ((u32)(row) << 8) + ((col) << 5)))   /* buffer tile */
static void p2_marked(const u32 *s, u16 row, u16 m){   /* the tiles of a 2 x 8 tile piece whose bit is set in m, its top at buffer row 'row' line 5 */
  u32 *d = PBT(row, 0);
  for (; m; m >>= 1, d += 8, s += 8) { if (m & 1) p2_tile(d, s); }
}
static void p2_panel0(void);
static void p2_panel(void){ pt_s(3); p2_panel0(); pt_e(3); }
static void p2_panel0(void){                            /* each frame: build his panel when what it shows changes */
  u16 st = V16(P2ST), key, v = 0, k, wi = 0;
  if (st == 0) { v = 1; if (V16(HITRULE)) v = 0; if (V16(SV_2P)) v = 2; }
  if (st == 2) v = 2;
  if (st == 3) v = 3;
  key = v;
  if (st == 1) {
    u16 s = P2W(PO_WCUR), wp = P2W(PO_WSLOT + 2*s), am = P2W(PO_WAMMO + 2*s), hs = P2W(PO_HEALTH), sh = V16(P2HSH);
    if (wp > 6) wp = 0;
    if (am == 0) wi = 0; else { wi = (am >> 3) + 1; if (wi > 12) wi = 12; }
    if (am < 32) { if (V16(HBLK) & 1) wi = 13; }
    wi = wp * 14 + wi;
    if ((V16(P2PS) & 0x8000) == 0 || V16(P2PS) == 0xFFFF) { sh = hs; V16(P2HSH) = hs; }   /* just (re)joined or a new game: his health at once */
    if (sh != hs) { if (V16(PHASE) == 5) {             /* the shown health eases to his health once a tick, as player 1's (phase 5: it
                                                         eased every frame, a repaint each frame) */
      u16 df; if (sh > hs) { df = (sh - hs) >> 4; if (df == 0) df = 1; sh -= df; } else { df = (hs - sh) >> 4; if (df == 0) df = 1; sh += df; }
      V16(P2HSH) = sh; } }
    key = 0x8000 | wi;
  }
  /* only what changed is painted again and sent: the whole panel (2304 bytes from ROM, every part pasted, 1152 words
     in the V-int) takes about 250 lines. Parts: 1 icon (tile rows 0-2), 2 health digits (rows 6-8), and of the mini
     icons and the text only the tiles marked as changed (never both whole). */
  { u16 full = 0, parts = 0, rows = 0, ps = V16(P2PS), md = 0, td = 0;
    if (key != ps) { if (st == 1) { if ((ps & 0x8000) && ps != 0xFFFF) parts |= 1; else full = 1; } else full = 1; }
    if (st == 1) { if (V16(P2HSH) != V16(0xFF4178)) parts |= 2; md = V16(P2MD); td = V16(P2TD); if (md | td) parts |= 4; }
    if (full == 0) { if (parts == 0) goto score; }
    if (V16(P2REQ) & 1) goto score;                      /* the last one not sent yet: next frame */
    V16(P2PS) = key; V16(0xFF4178) = V16(P2HSH); if (st == 1) { V16(P2TD) = 0; V16(P2MD) = 0; }   /* what this build shows */
    if (full) {
      const u32 *b = (const u32*)(hp2_tab[0] + (u32)(st == 1 ? 4 : v) * 2304);
      for (k = 0; k < 576; k++) V32(P2BUF + ((u32)k << 2)) = b[k];
      if (st == 1) { parts = 7; md = 0xFFFF; td = 0xFFFF; }
      rows = 0x3FF;                                       /* every row, and the nametable */
    }
    if (parts & 1) {                                     /* icon: player 1's rows 10-11, 69 lines lower: 2 rows of 6 tiles */
      const u32 *s = (const u32*)hud_ico + (u32)wi * 96; u32 *d = PBT(0, 1);
      for (k = 0; k < 6; k++, d += 8, s += 8) { p2_tile(d, s); p2_tile(d + 64, s + 48); }
      rows |= 0x007; }
    if (parts & 2) {                                     /* health digits: rows 16-17 columns 34-37 */
      u16 h = V16(P2HSH), d, q;
      for (q = 0; q < 4; q++) {
        d = 0;
        if (q == 0) { while (h >= 1000) { h -= 1000; d++; } }
        if (q == 1) { while (h >= 100) { h -= 100; d++; } }
        if (q == 2) { while (h >= 10) { h -= 10; d++; } }
        if (q == 3) d = h;
        u16 bar = 1; if (d == 1) bar = 0; if (d == 4) bar = 0; if (d == 7) bar = 0;
        p2_tile(PBT(6, 2 + q), m4_hudtiles + ((u32)d << 3));
        p2_tile(PBT(7, 2 + q), m4_hudtiles + ((u32)(10 + (q << 1) + bar) << 3));
      }
      rows |= 0x1C0; }
    if (md) { p2_marked((const u32*)0xFF5600, 2, md);    /* his mini icons: player 1's rows 12-13, 69 lines lower */
      if (md & 0x00FF) rows |= 0x00C; if (md & 0xFF00) rows |= 0x018; }
    if (td) { p2_marked((const u32*)0xFF5400, 4, td);    /* his text lines: rows 14-15 */
      if (td & 0x00FF) rows |= 0x030; if (td & 0xFF00) rows |= 0x060; }
    __asm__ volatile("" ::: "memory");                   /* the buffer is complete before the request */
    V16(P2RM) = rows;
  }
  V16(P2REQ) = V16(P2REQ) | 1;
score:
  { u16 sk, first = 5, show = 0;
    if (st != 0) show = 1;
    else { for (k = 0; k < 3; k++) if (V16(P2SCS + 2*k) != 120) { V16(P2SCS + 2*k) = 120; V16(P2REQ) = V16(P2REQ) | (2 << k); } }   /* not in this game: blank (an attract demo's score stayed) */
    if (show) {
      for (k = 0; k < 5; k++) { if (V8(P2A(PO_SCD) + k) != 0) { first = k; break; } }
      for (k = 0; k < 3; k++) {
        u16 a = first + (k << 1), pa = 10, pb = 10;
        if (a < 6) pa = V8(P2A(PO_SCD) + a);
        if (a + 1 < 6) pb = V8(P2A(PO_SCD) + a + 1);
        sk = pa * 11 + pb;
        if (sk != V16(P2SCS + 2*k)) { V16(P2SCS + 2*k) = sk; V16(P2REQ) = V16(P2REQ) | (2 << k); }
      }
    }
  }
  { u16 w = 0; if (V16(P1ST) == 2) w = 1; if (V16(P1ST) == 3) w = 2;
    if (w != V16(P1PS)) { V16(P1PW) = w; V16(P2REQ) = V16(P2REQ) | 16; } }
}
static void p2_vint(void){                             /* from hud_vint */
  u16 r = V16(P2REQ), k, c, row;
  if (r == 0) return;
  if (r & 1) {
    u16 rm = V16(P2RM);
    if (rm == 0x3FF) dma_vram(P2BUF, P2T << 5, 1152);
    else { for (row = 0; row < 9; row++) { if (rm & (1 << row)) dma_vram(P2BUF + ((u32)row << 8), (u16)((P2T + (row << 3)) << 5), 128); } }   /* only the tile rows painted */
    if (rm & 0x200) { for (row = 0; row < 9; row++) { VDPC32 = vcmd_w(0xD040 + ((18 + row) << 7)); for (c = 0; c < 8; c++) VDPD16 = 0xC000 | (P2T + (row << 3) + c); } }
  }
  for (k = 0; k < 3; k++) {
    if (r & (2 << k)) {
      dma_vram((u32)(hp2_sc + (u32)V16(P2SCS + 2*k) * 72), (u16)((P2SCT + 9*k) << 5), 144);
      for (row = 0; row < 3; row++) { VDPC32 = vcmd_w(0xE000 + ((22 + row) << 7) + ((18 + 3*k) << 1)); for (c = 0; c < 3; c++) VDPD16 = 0x4000 | (P2SCT + 9*k + row*3 + c); }
    }
  }
  if (r & 16) {
    u16 w = V16(P1PW);
    V16(P1PS) = w;
    if (w) {
      dma_vram((u32)(hp2_tab[0] + (u32)(4 + w) * 2304), P1T << 5, 1152);
      for (row = 0; row < 9; row++) { VDPC32 = vcmd_w(0xD040 + ((9 + row) << 7)); for (c = 0; c < 8; c++) VDPD16 = 0xC000 | (P1T + (row << 3) + c); }
    } else {
      for (row = 9; row < 18; row++) { VDPC32 = vcmd_w(0xD040 + (row << 7)); call_copy_l((const u16*)gptr[G_HUDNT] + (row << 3), 4); }
      V16(HUDREQ) = V16(HUDREQ) | 0x3F;                 /* his text, icon, score, minis again */
      for (row = 0; row < 2; row++) { VDPC32 = vcmd_w(0xD040 + ((14 + row) << 7)); for (c = 0; c < 8; c++) VDPD16 = 0xC000 | (HTX + (row << 3) + c); }
      for (row = 0; row < 2; row++) { VDPC32 = vcmd_w(0xD040 + ((10 + row) << 7) + 2); for (c = 0; c < 6; c++) VDPD16 = 0xC000 | (HICT + row*6 + c); }
      V16(HUDF) = 1;
    }
  }
  V16(P2REQ) = 0;
}

/* ---- points just added to a score, right of it ----
 * $02:E796/$E7E8 add an agent's pending points to his score every 8th tick and $E5CB then draws those points as 4-pixel
 * digits (leading zeros skipped, left-aligned) at x 96 (player 1) / x 224 (player 2), IIGS lines 185-191, in palette colour 10 / 11.
 * $E83A steps that colour once a tick through $9E90 / $9EC6: black, 15 ticks green / red, 9 steps darker, black ($AF8D
 * has a setting for it). Here: two Genesis sprites
 * (32 x 8, tiles $7F0-$7F7, palette line 3 entries 14 / 15, which nothing else uses), screen line 197. */
#define PTI   0xFF4180      /* fade step per agent, 0xFFFF = none */
#define PTQ   0xFF4184      /* V-int: 1 / 2 tiles of agent 1 / 2, 4 sprites and colours */
#define PTB   0xFF5100      /* 2 x 128 bytes: the sprites' tiles */
#define PTT   0x7F0
#define hp2_pt ((const u16*)hp2_tab2[1])
static void pts_note(u16 v){                           /* from the score add: v points just added for the agent in place */
  u16 p = V16(CURP), k, d, n = 0, on = 0, r;
  u32 b = PTB; if (p) b += 128;
  static const u16 PX[16] = {0, 0x000F, 0x00F0, 0x00FF, 0x0F00, 0x0F0F, 0x0FF0, 0x0FFF, 0xF000, 0xF00F, 0xF0F0, 0xF0FF, 0xFF00, 0xFF0F, 0xFFF0, 0xFFFF};
  u16 col = 0xEEEE; if (p) col = 0xFFFF;               /* a digit is 4 pixels wide: one word a row, half a tile (pixel by pixel it took up to 50 lines) */
  { u32 *z = (u32*)b; for (k = 0; k < 32; k++) *z++ = 0; }
  for (k = 0; k < 5; k++) {
    d = 0;
    if (k == 0) { while (v >= 10000) { v -= 10000; d++; } }
    if (k == 1) { while (v >= 1000) { v -= 1000; d++; } }
    if (k == 2) { while (v >= 100) { v -= 100; d++; } }
    if (k == 3) { while (v >= 10) { v -= 10; d++; } }
    if (k == 4) d = v;
    if (d) on = 1;
    if (on == 0) continue;
    { const u16 *g = hp2_pt + ((d << 3) - d); u16 *t = (u16*)(b + ((u32)(n >> 1) << 5) + ((n & 1) << 1));
      for (r = 0; r < 7; r++, t += 2) *t = PX[g[r] & 15] & col; }
    n++;
  }
  __asm__ volatile("" ::: "memory");                   /* the tiles are complete before the request */
  V16(PTI + 2*p) = 0;
  V16(PTQ) = V16(PTQ) | (p ? 2 : 1) | 4;
}
static void pts_tick(void){                            /* once a tick: the colours fade */
  u16 p;
  for (p = 0; p < 2; p++) {
    u16 i = V16(PTI + 2*p);
    if (i == 0xFFFF) continue;
    i++; if (i >= 26) i = 0xFFFF;
    V16(PTI + 2*p) = i;
    V16(PTQ) = V16(PTQ) | 4;
  }
}
static void pts_sat(u16 y0, u16 y1){                   /* the two sprites (y 0 = hidden) */
  VDPC32 = vcmd_w(0xB800);
  VDPD16 = y0; VDPD16 = 0x0C01; VDPD16 = 0xE000 | PTT; VDPD16 = 96 + 128;
  VDPD16 = y1; VDPD16 = 0x0C00; VDPD16 = 0xE000 | (PTT + 4); VDPD16 = 224 + 128;
}
static void pts_vint(void){                            /* from hud_vint */
  u16 q = V16(PTQ), y0 = 0, y1 = 0, i0 = V16(PTI), i1 = V16(PTI + 2);
  if (V16(0xFF0F00)) { if (q & 8) { pts_sat(0, 0); V16(PTQ) = 0; } return; }   /* not in play: hidden */
  if (q & 1) dma_vram(PTB, PTT << 5, 64);
  if (q & 2) dma_vram(PTB + 128, (PTT + 4) << 5, 64);
  if (i0 != 0xFFFF) y0 = 197 + 128;
  if (i1 != 0xFFFF) y1 = 197 + 128;
  if (q & 4) { pts_sat(y0, y1); q |= 8; }
  if (i0 != 0xFFFF || i1 != 0xFFFF) {                  /* every frame: the death fade and the flash reload the whole CRAM */
    u16 c0 = 0, c1 = 0;
    if (i0 != 0xFFFF) c0 = hp2_pt[70 + i0];
    if (i1 != 0xFFFF) c1 = hp2_pt[96 + i1];
    VDPC32 = 0xC07C0000; VDPD16 = c0; VDPD16 = c1;
  }
  V16(PTQ) = q & 8;
}
static void pts_off(void){                             /* leaving play (main loop): hidden at once */
  u16 sr;
  V16(PTI) = 0xFFFF; V16(PTI + 2) = 0xFFFF;
  __asm__ volatile("move.w %%sr,%0\n\tmove.w #0x2700,%%sr" : "=d"(sr) :: "memory");
  pts_sat(0, 0);
  __asm__ volatile("move.w %0,%%sr" :: "d"(sr) : "memory");
  V16(PTQ) = 0;
}
