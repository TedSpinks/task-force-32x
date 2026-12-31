/* the boot logo, the attract loop, the high-score table and the name entry.
 * The original's screens are played from our own scripts (scenes.c scenes 6-12); the table's lines and the name are drawn over the
 * table's background by the SH-2 (screen list commands 12 and 13).
 *  - Boot: the FANFARE logo (scene 6), its still part shortened so the scene
 *    takes half as long (405 of 811 frames). START on either pad skips it (the
 *    original reads no input there). Then the attract loop ($02:4188): attract_1 (typed credits), attract_2 (story), title,
 *    attract_3 (credits), the table (hiscore), 48 black frames, again from attract_1. A, B, C or START starts a new game (HQ).
 *  - End of a game (mission failed, or the win's two pages): if the score beats an entry of the table ($7C2C: the first entry it
 *    strictly beats; the last one drops off), the name entry (scene 12, then the controls below), the table is saved, then
 *    the table; otherwise the table at once; then the attract loop.
 *  - Name entry (the port's controls): the prompt reads "ENTER YOUR NAME AND PRESS START." (the
 *    original names the RETURN key), drawn in the 8x8 font; 15 letters (the original 8); UP / DOWN cycle blank (shown as _), A-Z, 0-9, '.', '-' (the font
 *    has no '!'); RIGHT or A: cursor right (stops at the 15th); LEFT or B: cursor left; START: done; A on the 15th letter: done.
 *    UP / DOWN repeat while held (after 23 frames, then every 5: a port addition). The cursor's cell blinks.
 *  - The table lives at RAM $FF4000 (10 x 24 bytes: 16 name codes, 6 score digits, badges, spare) and in battery RAM (SRAM at
 *    $200000 through the 68000's bank window, odd bytes: "TF32", the 240 bytes, a 16-bit sum). Badges: cities cleared ($F506),
 *    6 after the win.
 *  - Main menu and OPTIONS (the port's): a button in the attract loop opens the main menu on the original's
 *    WELCOME TO TASK FORCE screen ($02:7FCE: CS.PIC, its title in the large font; the original's mission configuration text is
 *    left out): START MISSION / OPTIONS. OPTIONS, same background: GAMEPLAY RULES = SEGA 32X (default) / APPLE IIGS, BACK
 *    (and the two CONTROLS pages, FRIENDLY FIRE, the SOUND TEST and CLEAR HIGH SCORES; see below).
 *    SEGA 32X: the player may turn while the fire script runs, and lying / kneeling enemies are hit only by crouched shots;
 *    APPLE IIGS: the original's turn lock ($46EA) and hit heights. Kept in HITRULE ($FF00C8) and in battery RAM.
 *    Controls: UP / DOWN choose, A or START select, LEFT / RIGHT change a setting, B goes back. The selected line is white
 *    (its SCB uses palette 1, a copy of palette 0 with colour 15 white). */
#define HST    0xFF4000     /* the table */
#define AT_PAD 0xFF4100     /* buttons last frame */
#define AT_GO  0xFF4102     /* attract: 1 = play the loop after the table */
#define EN_R   0xFF4104     /* entry: line */
#define EN_K   0xFF4106     /* entry: cursor 0-14 */
#define EN_BL  0xFF4108     /* entry: frame counter (blink) */
#define EN_RP  0xFF410A     /* entry: frames UP / DOWN held */
#define EN_SH  0xFF410C     /* entry: what the screen shows (cursor, blink, char) to send only changes */
#define EN_VB  0xFF410E     /* entry: VBL last frame */
#define HSL    0xFF4110     /* the game's final score: 6 digits, then badges */
#define HSL2   0xFF41A0
#define AT_P   0xFF41AA     /* entry for: 0 the one-agent prompt, 1 player 1, 2 player 2 */
#define AT_VB  0xFF4118     /* VBL of the last frame handled: the pad is read once a frame */
#define hs_def ((const u8*)((const void *const *)V32(0xFF0F78))[13])
static const u8 GLY[39] = {0xFF, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25, 26,27,28,29,30,31,32,33,34,35, 37, 50};

/* ---- battery RAM ---- */
extern void sram_install(void);
#define SRB    0xFF7D00     /* 256 bytes: the transfer buffer */
static void sram_rwb(u16 off, u32 buf, u16 n, u16 wr);
static void sram_rw(u16 off, u16 n, u16 wr){ sram_rwb(off, SRB, n, wr); }
static void sram_rwb(u16 off, u32 buf, u16 n, u16 wr){   /* n bytes between buf and the save RAM's byte off (odd bytes from $200001) */
  u16 t = V16(0xFF0000); u32 k = 0;
  dl_flush();                                   /* a held play list is sent first */
  for (;;) {                                    /* both SH-2s idle in SDRAM: the slave's start-up reads done (rx_init), no list being
                                                   received (COMM14 0), the last list sent shown (COMM2 = N_ID); at most 90 frames */
    k++;
    if (k > 3000000UL) break;
    if ((u16)(V16(0xFF0000) - t) >= 90) break;
    if (rx_end(1) == 0) continue;
    if (crd(0xA15122) != V16(0xFF0D10)) continue;
    break;
  }
  sram_install();
  ((void (*)(u32, u32, u32, u32))0xFF7C00)((u32)off, buf, (u32)n, (u32)wr);
}
static void sram_io(u16 wr){                    /* 0 read into HST (defaults if no valid save), 1 write HST */
  u16 i, sum = 0;
  u8 ok = 1;
  if (wr) {
    V8(SRB + 0) = 'T'; V8(SRB + 1) = 'F'; V8(SRB + 2) = '3'; V8(SRB + 3) = '2';
    for (i = 0; i < 240; i++) { u8 v = V8(HST + i); V8(SRB + 4 + i) = v; sum += v; }
    V8(SRB + 244) = (u8)(sum >> 8); V8(SRB + 245) = (u8)sum;
    sram_rw(0, 246, 1);
  } else {
    sram_rw(0, 246, 0);
    if (V8(SRB + 0) != 'T') ok = 0;
    if (V8(SRB + 1) != 'F') ok = 0;
    if (V8(SRB + 2) != '3') ok = 0;
    if (V8(SRB + 3) != '2') ok = 0;
    for (i = 0; i < 240; i++) { u8 v = V8(SRB + 4 + i); V8(0xFF4200 + i) = v; sum += v; }
    if (V8(SRB + 244) != (u8)(sum >> 8)) ok = 0;
    if (V8(SRB + 245) != (u8)sum) ok = 0;
    if (ok) { u16 r, k;                               /* the values too: name codes 0-38, digits 0-9, badges 0-6 */
      for (r = 0; r < 10; r++) { u32 e = 0xFF4200 + r * 24;
        for (k = 0; k < 16; k++) if (V8(e + k) >= 39) ok = 0;
        for (k = 0; k < 6; k++) if (V8(e + 16 + k) > 9) ok = 0;
        if (V8(e + 22) > 6) ok = 0; } }
    { const u8 *src = hs_def;
      if (ok) src = (const u8*)0xFF4200;
      for (i = 0; i < 240; i++) V8(HST + i) = src[i]; }
  }
}

/* the GAMEPLAY RULES / FRIENDLY FIRE settings in battery RAM: save-RAM bytes $100-$102 ($200201 ...): 'O', the value, the value ^ $A5 */
static void opt_io(u16 wr){
  u16 v;
  if (wr) { v = V16(0xFF00C8) & 1; if (V16(0xFF414A)) v |= 2; if (V16(WCVOFF)) v |= 4; V8(SRB) = 'O'; V8(SRB + 1) = (u8)v; V8(SRB + 2) = (u8)(v ^ 0xA5); sram_rw(0x100, 3, 1); }   /* bit 1: FRIENDLY FIRE off, bit 2: WEAPON CHANGE VOICE off (191) */
  else {
    sram_rw(0x100, 3, 0);
    v = 0;
    if (V8(SRB) == 'O') { u16 a = V8(SRB + 1), b = V8(SRB + 2); if ((a ^ 0xA5) == b) v = a & 7; }
    V16(0xFF00C8) = v & 1;
    V16(0xFF414A) = 0; if (v & 2) V16(0xFF414A) = 1;
    V16(WCVOFF) = 0; if (v & 4) V16(WCVOFF) = 1;
  }
}

/* ---- the game's score at its end ---- */
static void at_keep(u16 badges){               /* the score digits plus the points still pending, capped at 999999 */
  u16 k, p = V16(SCORE), cy = 0;
  for (k = 0; k < 6; k++) V8(HSL + k) = V8(SCD + k);
  for (k = 6; k > 0; k--) {                    /* add p, decimal, from the last digit */
    u16 d = p, q = 0;                          /* d = p mod 10, q = p / 10 (no division) */
    while (d >= 10000) { d -= 10000; q += 1000; }
    while (d >= 1000) { d -= 1000; q += 100; }
    while (d >= 100) { d -= 100; q += 10; }
    while (d >= 10) { d -= 10; q += 1; }
    p = q;
    u16 s2 = V8(HSL + k - 1) + d + cy; cy = 0;
    if (s2 >= 10) { s2 -= 10; cy = 1; }
    V8(HSL + k - 1) = (u8)s2;
  }
  if (cy) { for (k = 0; k < 6; k++) V8(HSL + k) = 9; }
  if (badges > 6) badges = 6;
  V8(HSL + 6) = (u8)badges;
}

/* ---- the table's lines as screen list commands (12 text, 13 background rows) ---- */
static u16 at_text(u32 a, u16 x, u16 y, u16 n){      /* header of a text command; the glyph bytes follow at a + 8 */
  u16 k;
  V16(a) = 12; V16(a + 2) = x; V16(a + 4) = y; V16(a + 6) = n;
  for (k = 0; k < ((n + 1) >> 1); k++) V16(a + 8 + k + k) = 0xFFFF;
  return 4 + ((n + 1) >> 1);
}
static void at_put(u32 a, u16 k, u16 g){              /* glyph k of a text command at a */
  u32 p = a + 8 + (k & 0xFFFE);
  if (k & 1) V16(p) = (V16(p) & 0xFF00) | (g & 0xFF); else V16(p) = (V16(p) & 0x00FF) | (g << 8);
}
static u16 at_line(u32 a, u16 i, u16 entry){          /* line i of the table ($7B9B layout: x 32, y 58 + 8 i, 32 cells) */
  u16 n = at_text(a, 32, 58 + (i << 3), 32), k, lead = 1;
  u32 e = HST + ((u32)i << 4) + ((u32)i << 3);
  if (i == 9) { at_put(a, 0, 27); at_put(a, 1, 26); } else at_put(a, 0, 27 + i);   /* rank: glyphs of '1'.. ('0' is 26) */
  for (k = 0; k < 16; k++) {
    u16 c = V8(e + k), g;
    if (c >= 39) c = 0;
    g = GLY[c];
    if (entry) {
      if (k < 15) { if (c == 0) g = 36;                          /* blank shown as _ (15 letters) */
        if (k == V16(EN_K)) { if (V16(EN_BL) & 16) g = 0xFF; } }  /* the cursor cell blinks */
    }
    at_put(a, 3 + k, g);
  }
  for (k = 0; k < 6; k++) {                    /* score: leading zeros as spaces */
    u16 d = V8(e + 16 + k);
    if (d != 0) lead = 0;
    if (k == 5) lead = 0;
    if (lead == 0) at_put(a, 19 + k, 26 + d);
  }
  { u16 b = V8(e + 22); if (b > 6) b = 6;
    for (k = 0; k < b; k++) at_put(a, 31 - k, 49); }       /* hearts, right-aligned */
  return n;
}
static const u8 FT2[32] = {5,14,20,5,18,0,25,15,21,18,0,14,1,13,5,0,1,14,4,0,16,18,5,19,19,0,19,20,1,18,20,37};   /* ENTER YOUR NAME AND PRESS START. (in place of the original's RETURN key) */
static const u8 FT3[38] = {16,12,1,25,5,18,0,28,0,38,0,5,14,20,5,18,0,14,1,13,5,0,1,14,4,0,16,18,5,19,19,0,19,20,1,18,20,37};
static u16 at_cmds(u32 a, u16 entry){                 /* every table line and the footer; returns the words written */
  u16 n = 0, i, k;
  for (i = 0; i < 10; i++) {
    u16 isent = 0; if (entry) { if (i == V16(EN_R)) isent = 1; }
    n += at_line(a + n + n, i, isent);
  }
  V16(a + n + n) = 13; V16(a + n + n + 2) = 160; V16(a + n + n + 4) = 16; n += 3;   /* the footer / prompt area back to the picture */
  if (entry) {
    u32 t = a + n + n;
    if (V16(AT_P)) {                                  /* PLAYER 1 / 2 - ENTER NAME AND PRESS START. */
      n += at_text(t, 8, 164, 38);
      for (k = 0; k < 38; k++) { u16 c = FT3[k]; if (k == 7) c = 27 + V16(AT_P); if (c) at_put(t, k, GLY[c]); }
    } else {
      n += at_text(t, 32, 164, 32);
      for (k = 0; k < 32; k++) { u16 c = FT2[k]; if (c) at_put(t, k, GLY[c]); } }
  }                                                   /* the table alone: no footer */
  return n;
}
static void at_send(void){                            /* a screen list with the table only (no recorded frame) */
  u16 id = V16(N_ID) + 1, nw, nc, w0; if (id == 0) id = 1;
  V16(N_ID) = id;
  nc = at_cmds(CMD, 1);
  V16(0xFF6000) = id; V16(0xFF6002) = 0xFFFF; V16(0xFF6004) = nc; V16(0xFF6006) = V16(CURLOC); V16(0xFF6008) = 0;
  nw = 5 + nc; nw += snd_flush(0xFF6000 + nw + nw);
  while (nw & 3) { V16(0xFF6000 + nw + nw) = 0; nw++; }
  send_list(nw);
  w0 = V16(VBL);
  while (V16(COMM2_) != id) { if ((u16)(V16(VBL) - w0) > 20) break; }
}

/* ---- flow ---- */
static void at_scene(u16 sc, u16 mode){ fl_start(sc); V16(GMODE) = mode; V16(AT_PAD) = 0xFFFF; V16(0xFF41DC) = 0xFFFF; }
static void sv_io(u16 wr); static void sv_resume(void); static u16 sv_stat(u16 p); static u16 sv_who(void);   /* save.c */
static void ctl_io(u16 wr);
static u16 dm_attract(void); static void dm_rec_start(void); static void dm_scan(u16 sel); static void dm_pick(u16 d); static void dm_delete(void); static u16 dm_room(void); static void dm_play(u32 p, u16 att);
static u16 dm_city_count(u16 c); static u16 dm_city_first(u16 c);   /* demo.c */
static void dm_boot(void);
#ifdef MISSLOG
static void ml_boot(void);
#endif
static void at_boot(void){
#ifdef MISSLOG
  ml_boot();                                           /* the late-picture log (framelog.c) */
#endif
  dm_boot(); V16(SQN) = 0;   /* the location set-up's sounds (the player's start call) are not played */
  V32(0xFF0F78) = (u32)sc_tab; sram_io(0); opt_io(0); ctl_io(0); V16(AT_GO) = 1; at_scene(6, 4); }   /* FANFARE (sc_tab first: the defaults are in it) */
/* two agents ($7BC3): when player 2 has a score, player 1 and then player 2 each get an entry if his
   score makes the table, with a "PLAYER 1 / 2" prompt; HSL2 holds player 2's score and badges (agents.c p2_keep) */
static u16 at_try(void);
static void at_gameover(void){
  u16 k, s2 = 0;
  V16(AT_GO) = 1;
  for (k = 0; k < 6; k++) { if (V8(HSL2 + k)) s2 = 1; }
  V16(AT_P) = 0;
  if (s2) V16(AT_P) = 1;
  if (at_try()) return;
  if (s2) { V16(AT_P) = 2; for (k = 0; k < 7; k++) V8(HSL + k) = V8(HSL2 + k); if (at_try()) return; }
  at_scene(11, 4);                                    /* nobody in the table: the table at once */
}
static u16 at_try(void){                              /* the entry for HSL if the score gets in (1), else 0 */
  u16 r, k, i;
  for (r = 0; r < 10; r++) {                          /* $7C2C: the first line the score strictly beats */
    u32 e = HST + ((u32)r << 4) + ((u32)r << 3) + 16;
    u16 gt = 0, lt = 0;
    for (k = 0; k < 6; k++) {
      if (gt) break;
      if (lt) break;
      if (V8(HSL + k) > V8(e + k)) gt = 1;
      if (V8(HSL + k) < V8(e + k)) lt = 1;
    }
    if (gt) break;
  }
  if (r >= 10) return 0;                              /* not in the table */
  for (i = 9; i > r; i--) { u32 d = HST + ((u32)i << 4) + ((u32)i << 3); for (k = 0; k < 24; k++) V8(d + k) = V8(d - 24 + k); }
  { u32 d = HST + ((u32)r << 4) + ((u32)r << 3);
    for (k = 0; k < 16; k++) V8(d + k) = 0;
    for (k = 0; k < 6; k++) V8(d + 16 + k) = V8(HSL + k);
    V8(d + 22) = V8(HSL + 6); V8(d + 23) = 0; }
  V16(EN_R) = r; V16(EN_K) = 0; V16(EN_BL) = 0; V16(EN_RP) = 0; V16(EN_SH) = 0xFFFF;
  at_scene(12, 5);
  return 1;
}
/* ---- main menu and OPTIONS ---- */
#define MN_S   0xFF411A     /* 0 main menu, 1 OPTIONS */
#define MN_I   0xFF411C     /* line selected */
#define MN_FD  0xFF411E     /* fade step (8 black .. 0) */
#define MN_SH  0xFF4120     /* what the screen shows (send only changes) */
#define MN_GO  0xFF4122     /* fading out to: 1 a new game, 2 the attract loop, 3 the saved game, 4 a two-player game */
#define MN_T   0xFF4124     /* frames (the fade steps every second frame) */
#define MN_K   0xFF4126     /* 1 = send the background keyframe */
#define MN_CLR 0xFF4128     /* OPTIONS: 1 = the high scores were just cleared */
#define MODE2P 0xFF412A     /* 1 = a two-player game was asked for (DUAL AGENT MISSION) */
#define SV_OK  0xFF4138     /* a valid save is in battery RAM (save.c, read at the menu) */
static const u8 MS_WEL[] = "WELCOME TO TASK FORCE^";
static const u8 MS_GO1[] = "START SINGLE AGENT MISSION";
static const u8 MS_GO2[] = "START DUAL AGENT MISSION";
static const u8 MS_RES[] = "RESUME MISSION";
static const u8 MS_Q0[] = "EITHER AGENT PRESS START";
static const u8 MS_Q1[] = "AGENT 1 PRESS START";
static const u8 MS_Q2[] = "AGENT 2 PRESS START";
static const u8 MS_Q3[] = "AGENT 1 IS GAME OVER";
static const u8 MS_Q4[] = "AGENT 2 IS GAME OVER";
static const u8 MS_OPT[] = "OPTIONS";
static const u8 MS_OVR[] = "THIS REPLACES YOUR SAVED MISSION";
#ifdef MISSLOG
static const u8 MS_LOG[] = "TEST VERSION. LATE FRAME LOG ON.";
#endif
static const u8 MS_R32[] = "GAMEPLAY RULES: SEGA 32X";
static const u8 MS_RGS[] = "GAMEPLAY RULES: APPLE IIGS";
static const u8 MS_CLR[] = "CLEAR HIGH SCORES";
static const u8 MS_FF1[] = "FRIENDLY FIRE: ON";
static const u8 MS_FF0[] = "FRIENDLY FIRE: OFF";
static const u8 MS_WV1[] = "WEAPON CHANGE VOICE: ON";
static const u8 MS_WV0[] = "WEAPON CHANGE VOICE: OFF";
static const u8 MS_BACK[] = "BACK";
static const u8 MS_H1[] = "LEFT-RIGHT TO CHANGE. B TO GO BACK.";
/* the hint of GAMEPLAY RULES: one rule a line, in the tiny font (mn_tiny) */
static const u8 *const MS_RS[7] = {(const u8*)"YOU CAN TURN WHILE FIRING. EMERGENCY AMMO DROPS.", (const u8*)"LYING AND KNEELING ENEMIES ARE ONLY HIT BY CROUCHING SHOTS.",
  (const u8*)"ITEMS KEEP DROPPING AFTER THE EXIT ARROW APPEARS.", (const u8*)"NO ENEMIES COME FROM BEHIND THE EDGE OF AN AREA.",
  (const u8*)"STALE HUD MESSAGES ARE REMOVED.", (const u8*)"CYCLING WEAPONS SKIPS EMPTY WEAPONS.", 0};
static const u8 *const MS_RA[7] = {(const u8*)"YOU CANNOT TURN WHILE FIRING. NO EMERGENCY AMMO DROPS.", (const u8*)"LYING AND KNEELING ENEMIES ARE HIT BY EVERY SHOT.",
  (const u8*)"NO ITEMS DROP AFTER THE EXIT ARROW APPEARS.", (const u8*)"ENEMIES CAN COME FROM BEHIND THE EDGE OF AN AREA.",
  (const u8*)"HUD MESSAGES STAY UNTIL A NEW ONE APPEARS.", (const u8*)"CYCLING WEAPONS DOES NOT SKIP EMPTY WEAPONS.", 0};
static const u8 MS_C0[] = "HOLD A B AND C THEN PRESS START";
static const u8 MS_C1[] = "THE HIGH SCORES ARE CLEARED";
static u16 mn_big(u32 a, u16 y, const u8 *t, u16 sel){   /* a line in the large font, centred as $8232; its SCB rows: palette 1 if selected */
  u16 n = 0, len = 0, x, k;
  while (t[len]) len++;
  x = y * 160 + 80 - len - len;
  for (k = 0; k < 8; k += 2) {
    V16(a + n + n) = 7; V16(a + n + n + 2) = 32000 + y + k; V16(a + n + n + 4) = 0xF0F0; V16(a + n + n + 6) = 0; n += 4;
    if (sel) V16(a + n + n - 2) = 0x0101;
  }
  for (k = 0; k < len; k++) {
    u16 g = cn_gidx[(t[k] | 0x80) & 0xFF];
    if (g != 0xFF) { V16(a + n + n) = 10; V16(a + n + n + 2) = x; V16(a + n + n + 4) = g; V16(a + n + n + 6) = 0xFFFF; n += 4; x += 4; }
  }
  return n;
}
static u16 mn_small(u32 a, u16 y, const u8 *t){          /* a line in the 8x8 font (screen list command 12), centred */
  u16 len = 0, k, n;
  while (t[len]) len++;
  n = at_text(a, 160 - (len << 2), y, len);          /* exactly centred, odd lengths too */
  for (k = 0; k < len; k++) {
    u16 c = t[k], g = 0xFF;
    if (c >= 'A') { if (c <= 'Z') g = GLY[c - 'A' + 1]; }
    if (c >= '0') { if (c <= '9') g = GLY[c - '0' + 27]; }
    if (c == '.') g = GLY[37];
    if (c == '-') g = GLY[38];
    if (c == ',') g = 38;                               /* the 8x8 font's comma and colon (glyphs 38, 39) */
    if (c == ':') g = 39;
    at_put(a, k, g);
  }
  return n;
}
static u16 mn_tiny(u32 a, u16 y, const u8 *t){           /* a line in the tiny font of the HQ monitor (screen list command 14), centred */
  u16 k, n = 0, w = 0;
  while (t[n]) { if (t[n] == ' ') w += 3; else w += hq_gw[hq_gidx[t[n] | 0x80]]; n++; }
  V16(a) = 14; V16(a + 2) = 160 - (w >> 1); V16(a + 4) = y; V16(a + 6) = n; V16(a + 8 + ((n - 1) & 0xFFFE)) = 0xFFFF;
  for (k = 0; k < n; k++) { u16 g = 0xFF; if (t[k] != ' ') g = hq_gidx[t[k] | 0x80]; at_put(a, k, g); }
  return 4 + ((n + 1) >> 1);
}
/* ---- button mapping (OPTIONS > AGENT 1 / 2 CONTROLS) ----
 * Per agent and pad type, the button of each action: 3-button pad (fire, crouch, cycle weapon) from A, B, C; 6-button pad (fire,
 * crouch, cycle weapon forward, cycle weapon backward) from A, B, C, X, Y, Z. Button codes 0-5 = A B C X Y Z. Agent 1 uses pad 1,
 * agent 2 pad 2; the pad type is what the pad answered this frame (base.c, $FF41C0 / $FF41C2). Every action always has a button:
 * on a 3-button pad a button taken from another action swaps with it; on a 6-button pad the action that had it takes the next
 * unused button after it (A B C X Y Z, wrapping). Kept in battery RAM (save-RAM bytes $110-$11F: 'L', 14 bytes, a sum). */
#define CTLC   0xFF41C4     /* 14 bytes: agent 1: 3-button fire, crouch, cycle; 6-button fire, crouch, forward, backward; agent 2 the same */
#define MN_A   0xFF41D4     /* controls page: the agent (0 / 1) */
#define ST_N   0xFF41D6     /* sound test: number (1..ST_MAX) */
#define ST_LOC 0xFF41D8     /* the screen lists' location byte: picks the sound RAM image (sh2/main.c snd_list) */
#define MN_RP  0xFF41DA     /* LEFT / RIGHT held (frames) on the sound test */
#define ST_TX  0xFF7E00     /* the sound test's two text lines (48 bytes each) */
#define ST_MAX 76
#define ST_T   0xFF41E0     /* sound test: frames until a looping sound is stopped (about 4 s) */
#define CT_DN  0xFF41DE     /* controls page: START pressed on pad 1 (1) / pad 2 (2); the page closes when it is let go */
static void ctl_default(void){
  u16 a; for (a = 0; a < 2; a++) { u32 c = CTLC + a * 7; V8(c) = 0; V8(c + 1) = 1; V8(c + 2) = 2; V8(c + 3) = 0; V8(c + 4) = 1; V8(c + 5) = 2; V8(c + 6) = 5; }   /* 6-button: A B C Z */
}
static u16 ctl_map(u16 v){                               /* raw pad bits -> the game's: fire 0x40, crouch 0x10, cycle 0x20, back 0x1000 */
  u16 a = V16(0xFF4144), r = v & 0x18F, i, n = 3, six;
  u32 c = CTLC;
  six = V16(0xFF41C0); if (a) { six = V16(0xFF41C2); c += 7; }
  if (V16(0xFFE000)) { six = 1; c = 0xFFE030; if (a) c += 7; }   /* a demo: the default mapping, 6-button (demo.c) */
  if (six) { c += 3; n = 4; }
  if ((v & 0x0E70) == 0) return r;                       /* none of A B C X Y Z down: nothing to map (this ran 4 times a pass) */
  { static const u16 CB[6] = {0x40, 0x10, 0x20, 0x200, 0x400, 0x800}, CA[4] = {0x40, 0x10, 0x20, 0x1000};
    const u8 *t = (const u8*)c;                          /* the mapping is plain RAM, written only on the controls page */
    for (i = 0; i < n; i++) { u16 b = t[i]; if (b > 5) b = 5; if (v & CB[b]) r |= CA[i]; } }
  return r;
}
static u16 ctl_ok(void){                                 /* every action has its own button */
  u16 a, i, j;
  for (a = 0; a < 2; a++) {
    u32 c = CTLC + a * 7;
    for (i = 0; i < 7; i++) { u16 lim = 3; if (i >= 3) lim = 6; if (V8(c + i) >= lim) return 0; }
    for (i = 0; i < 3; i++) for (j = i + 1; j < 3; j++) { if (V8(c + i) == V8(c + j)) return 0; }
    for (i = 3; i < 7; i++) for (j = i + 1; j < 7; j++) { if (V8(c + i) == V8(c + j)) return 0; }
  }
  return 1;
}
static void ctl_io(u16 wr){
  u16 i, sum = 0;
  if (wr) { V8(SRB) = 'L'; for (i = 0; i < 14; i++) { V8(SRB + 1 + i) = V8(CTLC + i); sum += V8(CTLC + i); } V8(SRB + 15) = (u8)(sum ^ 0x5A); sram_rw(0x110, 16, 1); return; }
  sram_rw(0x110, 16, 0);
  for (i = 0; i < 14; i++) { V8(CTLC + i) = V8(SRB + 1 + i); sum += V8(SRB + 1 + i); }
  if (V8(SRB) != 'L') { ctl_default(); return; }   /* another mark: the defaults */
  if (V8(SRB + 15) != (u8)(sum ^ 0x5A)) { ctl_default(); return; }
  if (ctl_ok() == 0) ctl_default();
}
static void ctl_set(u16 line, u16 b){                    /* controls page line 0-6 gets button b */
  u32 c = CTLC;
  u16 i, j, old;
  if (V16(MN_A)) c += 7;
  if (line < 3) {                                        /* 3-button: swap */
    old = V8(c + line);
    for (j = 0; j < 3; j++) { if (j != line) { if (V8(c + j) == b) V8(c + j) = (u8)old; } }
    V8(c + line) = (u8)b;
    return;
  }
  c += 3; i = line - 3;
  V8(c + i) = (u8)b;
  for (j = 0; j < 4; j++) {                              /* 6-button: the one that had it takes the next unused button */
    if (j == i) continue;
    if (V8(c + j) != b) continue;
    { u16 t = b, k, used, m;
      for (k = 0; k < 6; k++) {
        t++; if (t >= 6) t = 0;
        used = 0;
        for (m = 0; m < 4; m++) { if (m != j) { if (V8(c + m) == t) used = 1; } }
        if (used == 0) break;
      }
      V8(c + j) = (u8)t; }
  }
}

/* ---- sound test (OPTIONS): every sound of the game with its own sound RAM image ----
 *   1-21 gameplay (shared set 4), 22 the title's helicopter (set 0; its explosions are the gameplay explosion), 23-24 HQ (set 1),
 *   25-31 COMM-NET (set 2), 32-39 airport (set 3: jet engine, sound 1 = sound 8, sound 2, the five cities' voices), 40-48 ALL
 *   CITIES (the helicopter's engine, enemy hit 1-4 and killed 1-4: the same sounds in every city, played from LA's set), 49-72
 *   each city's own enemy shout 1-4 (a city's set: 0 the engine, then n + 3 r with n 1 hit, 2 killed, 3 shout), 73-76 the boss
 *   room's set (location 19). Duplicates removed. Looping sounds stop after about 4 s (ST_T). A sound whose use is not known has only a number. */
static u32 st_cat(u32 d, const char *t){ while (*t) { V8(d) = (u8)*t; d++; t++; } V8(d) = 0; return d; }
static u32 st_num(u32 d, u16 v){ u16 t = 0; while (v >= 10) { v -= 10; t++; } if (t) { V8(d) = (u8)('0' + t); d++; } V8(d) = (u8)('0' + v); d++; V8(d) = 0; return d; }   /* 0-99, no division */
static const char *st_city(u16 c){
  if (c == 0) return "LOS ANGELES"; if (c == 1) return "SAN FRANCISCO"; if (c == 2) return "CHICAGO";
  if (c == 3) return "NEW YORK"; if (c == 4) return "WASHINGTON DC"; return "HECTORS YACHT";
}
static u16 st_cloc(u16 c){ if (c == 0) return 0; if (c == 1) return 3; if (c == 2) return 6; if (c == 3) return 9; if (c == 4) return 14; return 17; }
static const char *st_g4(u16 i){
  if (i == 0) return "PICKUP AND HUD MESSAGES"; if (i == 1) return "WEAPON CHANGE AND START"; if (i == 2) return "LOW AMMO";
  if (i == 3) return "AGENT HIT"; if (i == 4) return "PISTOL"; if (i == 5) return "MACHINE GUN"; if (i == 6) return "MISSILE LAUNCHER";
  if (i == 7) return "MISSILE IN FLIGHT"; if (i == 8) return "TAZER"; if (i == 9) return "FLAME THROWER"; if (i == 10) return "BAZOOKA";
  if (i == 11) return "EXPLOSION"; if (i == 12) return "GRENADE THROW"; if (i == 13) return "AGENT 2 PICKUP AND HUD MESSAGES";
  if (i == 14) return "AGENT 2 WEAPON CHANGE AND START"; if (i == 15) return "AGENT 2 LOW AMMO"; if (i == 16) return "AGENT 2 HIT";
  if (i == 17) return "ENEMY SHOT 1"; if (i == 18) return "ENEMY SHOT 2"; if (i == 19) return "ENEMY ROCKET"; return "ENEMY GRENADE";
}
static void st_text(void){                               /* the two lines for the current number: the group, the sound */
  u16 n = V16(ST_N), i;
  u32 g = ST_TX, t = ST_TX + 48;
  V8(g) = 0; V8(t) = 0;
  if (n <= 21) { const char *nm = st_g4(n - 1); st_cat(g, "GAMEPLAY"); st_cat(t, nm); return; }
  if (n == 22) { st_cat(g, "TITLE SCREEN"); st_cat(t, "HELICOPTER"); return; }   /* its explosions are the gameplay EXPLOSION */
  if (n <= 24) { st_cat(g, "HQ SCREEN"); if (n == 23) st_cat(t, "TEXT LINE"); else st_cat(t, "SKYLINE WIPE"); return; }
  if (n <= 31) { i = n - 25; st_cat(g, "COMM-NET");
    if (i == 0) st_cat(t, "DIALING"); else if (i == 1) st_cat(t, "CONNECTION");
    else if (i == 6) st_cat(t, "RECEIVING DATA");      /* $FB4F: each letter of an FBI message */
    else { u32 q = st_cat(t, "TYPING "); u16 e = i - 1; st_num(q, e); } return; }
  if (n <= 39) { i = n - 32; st_cat(g, "AIRPORT");
    if (i == 0) st_cat(t, "JET ENGINE"); else if (i == 1) st_cat(t, "JET LANDING"); else if (i == 2) st_cat(t, "WELCOME VOICE");   /* the set's sounds 1 and 8 are the same */
    else { const char *cn = st_city(i - 3); u32 q = st_cat(t, cn); st_cat(q, " VOICE"); } return; }
  if (n <= 48) { u32 q; st_cat(g, "ALL CITIES");                       /* the same sound in every city */
    if (n == 40) { st_cat(t, "HELICOPTER ENGINE"); return; }
    if (n <= 44) { q = st_cat(t, "ENEMY HIT "); st_num(q, n - 40); return; }
    q = st_cat(t, "ENEMY KILLED "); st_num(q, n - 44); return; }
  if (n <= 72) { u16 c = (n - 49) >> 2, r = ((n - 49) & 3) + 1; u32 q;   /* each city's own shout */
    { const char *cn = st_city(c); st_cat(g, cn); }
    q = st_cat(t, "ENEMY SHOUT "); st_num(q, r); return; }
  i = n - 73; st_cat(g, "BOSS ROOM");
  if (i == 0) st_cat(t, "ROOM SOUND"); else if (i == 1) st_cat(t, "BOSS HIT"); else if (i == 2) st_cat(t, "BOSS KILLED"); else st_cat(t, "BOSS SHOUT");
}
static void st_play(void){
  u16 n = V16(ST_N), i, v;
  snd_halt_all();
  V16(ST_T) = 0;
  if (n <= 21) { V16(ST_LOC) = 0; snd_desc(snd_shared + (u32)(n - 1) * 6);
    if (n == 8) V16(ST_T) = 240;                       /* the missile's flight loops */
    return; }
  if (n == 22) { V16(ST_LOC) = 0xEF; v = snd_play(0, 1);
    snd_vol(v, 200); snd_freq(v, 40); V16(ST_T) = 240;  /* the title's helicopter starts at volume 0 and loops; the title raises it ($83F4, $856A) */
    return; }
  if (n <= 24) { V16(ST_LOC) = 0xFE; snd_play(1, n - 23); return; }
  if (n <= 31) { V16(ST_LOC) = 0xFD; snd_play(2, n - 25); return; }
  if (n <= 39) { i = n - 32;
    if (i < 3) { V16(ST_LOC) = 0xF0; v = snd_play(3, i);
      if (i == 0) { snd_vol(v, 255); snd_freq(v, 0x50); V16(ST_T) = 240; } }   /* the jet starts at volume 0 and loops; the airport ramps it up from pitch $50 (scenes.c) */
    else { V16(ST_LOC) = 0xF0 + (i - 3); snd_play(3, i); }   /* the city's voice: sound city + 3 in that city's image */
    return; }
  { u16 loc = 19, k = n - 73;                          /* the boss room */
    if (n <= 48) { loc = 0; k = 0; if (n >= 41) { if (n <= 44) k = 1 + 3 * (n - 41); else k = 2 + 3 * (n - 45); } }   /* all cities: LA's */
    else if (n <= 72) { loc = st_cloc((n - 49) >> 2); k = 3 + 3 * ((n - 49) & 3); }
    V16(ST_LOC) = loc;
    v = snd_desc(snd_level + (u32)(snd_lvoff[loc] + k) * 6);
    if (n == 40) { snd_vol(v, 255); snd_freq(v, 33); }   /* the engine starts at volume 0; heli.c sets it by distance, pitch 33 */
    if (n == 40 || n == 73) V16(ST_T) = 240; }          /* the engine and the boss room's sound loop */
}

/* ---- the menu pages ---- */
static const u8 MS_A1[] = "AGENT 1 CONTROLS";
static const u8 MS_A2[] = "AGENT 2 CONTROLS";
static const u8 MS_P3[] = "3 BUTTON GAMEPAD";
static const u8 MS_P6[] = "6 BUTTON GAMEPAD";
static const u8 MS_K1[] = "PRESS A, B, OR C.";
static const u8 MS_K2[] = "PRESS A, B, C, X, Y OR Z.";
static const u8 MS_K3[] = "START TO GO BACK.";
/* the demo recorder page (MN_S 3; the recorder ROM's OPTIONS, -DRECORDER; demo.c) */
static const u8 MS_DRC[] = "DEMO RECORDER";
static const u8 MS_DRR[] = "RECORD DEMO";
static const u8 MS_DH1[] = "PAD 1 START OR 60 SECONDS ENDS IT.";
static const u8 MS_DH3[] = "PAD 2 START BRINGS IN AGENT 2.";
static const u8 MS_DH5[] = "NO RECORDING YET.";
static const u8 MS_DH6[] = "START STOPS THE REPLAY.";
static const u8 MS_DH7[] = "DEFAULT BUTTONS: A FIRE B CROUCH";
static const u8 MS_DH8[] = "C NEXT WEAPON Z PREVIOUS WEAPON.";
static const u8 MS_DH9[] = "NO ROOM LEFT. DELETE ONE FIRST.";
static const u8 MS_DHA[] = "LEFT AND RIGHT CHOOSE A RECORDING.";
static const u8 MS_DHB[] = "PRESS AGAIN TO DELETE IT.";
static const u8 MS_DHC[] = "NORMAL: MACHINE GUN, AGENT 2 PISTOL.";
static const u8 MS_DHD[] = "FULL: EVERY WEAPON BUT THE PISTOL.";
static const char *st_city(u16 c);
static u32 st_cat(u32 d, const char *t); static u32 st_num(u32 d, u16 v);
static u16 dr_line(u32 a, u16 y, const char *lab, const char *val, u16 num, u16 sel){   /* "CITY: LOS ANGELES" / "AREA: 2" */
  u32 t = st_cat(ST_TX + 96, lab);
  if (val) st_cat(t, val); else st_num(t, num);
  return mn_big(a, y, (const u8*)(ST_TX + 96), sel);
}
static u16 dr_pick(u32 a, u16 y, const char *lab, u16 sel){                     /* "PLAY: 2 OF 5" / "PLAY: NONE" */
  u32 t = st_cat(ST_TX + 96, lab);
  if (V16(0xFFE040)) { t = st_num(t, V16(0xFFE042) + 1); t = st_cat(t, " OF "); st_num(t, V16(0xFFE040)); } else st_cat(t, "NONE");
  return mn_big(a, y, (const u8*)(ST_TX + 96), sel);
}
static u16 mn_count(void){ if (V16(MN_S) == 1) return 8; if (V16(MN_S) == 2) return 8; if (V16(MN_S) == 3) return 8; if (V16(SV_OK)) return 4; return 3; }
static u16 mn_id(u16 i){                              /* main menu line i: 0 single, 1 dual, 2 resume, 3 options */
  if (i < 2) return i;
  if (V16(SV_OK)) { if (i == 2) return 2; }
  return 3;
}
static u16 mn_ctl(u32 a, u16 y, u16 act, u16 six, u16 b, u16 sel){   /* a controls line: "FIRE: A" */
  u32 t = ST_TX + 96;
  if (act == 0) t = st_cat(t, "FIRE: ");
  else if (act == 1) t = st_cat(t, "CROUCH: ");
  else if (act == 2) { if (six) t = st_cat(t, "CYCLE WEAPON FORWARD: "); else t = st_cat(t, "CYCLE WEAPON: "); }
  else t = st_cat(t, "CYCLE WEAPON BACKWARD: ");
  { const char *bn = "A"; if (b == 1) bn = "B"; if (b == 2) bn = "C"; if (b == 3) bn = "X"; if (b == 4) bn = "Y"; if (b == 5) bn = "Z"; st_cat(t, bn); }
  return mn_big(a, y, (const u8*)(ST_TX + 96), sel);
}
static void mn_send(void){
  u16 id = V16(N_ID) + 1, nw, n = 0, w0, i = V16(MN_I), k;
  u32 a = CMD;
  if (id == 0) id = 1;
  V16(N_ID) = id;
  if (V16(MN_K)) { V16(a) = 1; V16(a + 2) = sc_r(15)[0]; n = 2; V16(MN_K) = 0; }   /* the background again (its SCBs too: page changes) */
  V16(a + n + n) = 13; V16(a + n + n + 2) = 20; V16(a + n + n + 4) = 178; n += 3;   /* rows 20-197 back to the picture (the hints at row 187 reach row 194) */
  V16(a + n + n) = 11; V16(a + n + n + 2) = 32000 + 20; V16(a + n + n + 4) = 178; V16(a + n + n + 6) = 1; n += 4;   /* and to palette 0: no selected line of another page */
  if (V16(MN_S) == 0) {
    n += mn_big(a + n + n, 40, MS_WEL, 0);
    for (k = 0; k < mn_count(); k++) {
      u16 m = mn_id(k), sel = 0; const u8 *t = MS_OPT;
      if (k == i) sel = 1;
      if (m == 0) t = MS_GO1; else if (m == 1) t = MS_GO2; else if (m == 2) t = MS_RES;
#ifdef RECORDER
      if (m == 3) t = MS_DRC;                           /* the recorder ROM: DEMO RECORDER in place of OPTIONS */
#endif
      n += mn_big(a + n + n, 80 + (k << 4), t, sel);
    }
    if (i < 2) { if (V16(SV_OK)) n += mn_small(a + n + n, 156, MS_OVR); }   /* START ... with a save: a new game writes over it at its first area */
    if (mn_id(i) == 2) {                                /* RESUME MISSION: who presses */
      u16 w = V16(0xFF41FA), y = 156;
      if (w == 3) n += mn_small(a + n + n, 156, MS_Q0);
      else {
        if (w == 2) n += mn_small(a + n + n, y, MS_Q3); else if (sv_stat(1) == 3) n += mn_small(a + n + n, y, MS_Q4); else y = 144;
        if (w == 2) n += mn_small(a + n + n, y + 12, MS_Q2); else n += mn_small(a + n + n, y + 12, MS_Q1);
      }
    }
#ifdef MISSLOG
    n += mn_small(a + n + n, 186, MS_LOG);              /* shows that this ROM keeps the log */
#endif
  } else if (V16(MN_S) == 1) {                          /* OPTIONS */
    u16 s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0;   /* six digits */
    if (i == 0) s0 = 1; else if (i == 1) s1 = 1; else if (i == 2) s2 = 1; else if (i == 3) s3 = 1; else if (i == 4) s4 = 1; else if (i == 5) s5 = 1; else if (i == 6) s6 = 1; else s7 = 1;
    n += mn_big(a + n + n, 20, MS_OPT, 0);
    n += mn_big(a + n + n, 48, MS_A1, s0);
    n += mn_big(a + n + n, 60, MS_A2, s1);
    if (V16(0xFF414A)) n += mn_big(a + n + n, 72, MS_FF0, s2); else n += mn_big(a + n + n, 72, MS_FF1, s2);
    if (V16(WCVOFF)) n += mn_big(a + n + n, 84, MS_WV0, s3); else n += mn_big(a + n + n, 84, MS_WV1, s3);
    if (V16(0xFF00C8)) n += mn_big(a + n + n, 96, MS_RGS, s4); else n += mn_big(a + n + n, 96, MS_R32, s4);
    { u32 t = st_cat(ST_TX + 96, "SOUND TEST: "); u16 v = V16(ST_N);
      u16 h = 0, d = 0; while (v >= 100) { v -= 100; h++; } while (v >= 10) { v -= 10; d++; }
      V8(t) = (u8)('0' + h); V8(t + 1) = (u8)('0' + d); V8(t + 2) = (u8)('0' + v); V8(t + 3) = 0;
      n += mn_big(a + n + n, 108, (const u8*)(ST_TX + 96), s5); }
    n += mn_big(a + n + n, 120, MS_CLR, s6);
    n += mn_big(a + n + n, 132, MS_BACK, s7);
    if (i == 4) { const u8 *const *q = MS_RS; if (V16(0xFF00C8)) q = MS_RA;
      for (k = 0; q[k]; k++) n += mn_tiny(a + n + n, 149 + 8 * k, q[k]); }   /* below the picture's horizon (line 144) */
    if (i == 5) { st_text(); n += mn_small(a + n + n, 154, (const u8*)ST_TX); n += mn_small(a + n + n, 164, (const u8*)(ST_TX + 48)); }
    if (i == 6) { if (V16(MN_CLR)) n += mn_small(a + n + n, 154, MS_C1); else n += mn_small(a + n + n, 154, MS_C0); }
  } else if (V16(MN_S) == 2) {                          /* AGENT n CONTROLS */
    u32 c = CTLC;
    u16 s0 = 0;
    if (V16(MN_A)) c += 7;
    { const u8 *ti = MS_A1; if (V16(MN_A)) ti = MS_A2; n += mn_big(a + n + n, 22, ti, 0); }
    n += mn_big(a + n + n, 50, MS_P3, 0);
    for (k = 0; k < 3; k++) { s0 = 0; if (k == i) s0 = 1; n += mn_ctl(a + n + n, 62 + 12 * k, k, 0, V8(c + k), s0); }
    n += mn_big(a + n + n, 102, MS_P6, 0);
    for (k = 0; k < 4; k++) { s0 = 0; if (k + 3 == i) s0 = 1; n += mn_ctl(a + n + n, 114 + 12 * k, k, 1, V8(c + 3 + k), s0); }
    s0 = 0; if (i == 7) s0 = 1;
    n += mn_big(a + n + n, 164, MS_BACK, s0);
    if (i < 3) n += mn_small(a + n + n, 178, MS_K1);
    else if (i < 7) n += mn_small(a + n + n, 178, MS_K2);
    if (i < 7) n += mn_small(a + n + n, 187, MS_K3);
  } else {                                              /* DEMO RECORDER */
    u16 s[8], k;
    for (k = 0; k < 8; k++) s[k] = 0;
    s[i & 7] = 1;
    n += mn_big(a + n + n, 30, MS_DRC, 0);
    n += dr_line(a + n + n, 46, "CITY: ", st_city(V16(0xFFE01C)), 0, s[0]);
    n += dr_line(a + n + n, 58, "AREA: ", 0, V16(0xFFE01E), s[1]);
    n += dr_line(a + n + n, 70, "AGENTS: ", 0, V16(0xFFE020), s[2]);
    n += dr_line(a + n + n, 82, "WEAPONS: ", V16(0xFFE044) ? "FULL" : "NORMAL", 0, s[3]);
    n += mn_big(a + n + n, 98, MS_DRR, s[4]);
    n += dr_pick(a + n + n, 110, "PLAY: ", s[5]);
    n += dr_pick(a + n + n, 122, "DELETE: ", s[6]);
    n += mn_big(a + n + n, 134, MS_BACK, s[7]);
    if (i < 3) n += mn_small(a + n + n, 154, MS_H1);
    if (i == 3) { n += mn_small(a + n + n, 154, MS_DHC); n += mn_small(a + n + n, 163, MS_DHD); n += mn_small(a + n + n, 172, MS_H1); }
    if (i == 4) {
      if (dm_room()) { u32 t; u16 u = V16(0xFFE048) - 0x300, pc = 0;
        while (u >= 74) { u -= 74; pc++; }                  /* 7424 bytes: 74 are one part in a hundred */
        if (pc > 100) pc = 100;
        n += mn_small(a + n + n, 152, MS_DH1); n += mn_small(a + n + n, 161, MS_DH3); n += mn_small(a + n + n, 170, MS_DH7); n += mn_small(a + n + n, 179, MS_DH8);
        t = st_cat(ST_TX + 96, "SPACE USED: "); t = st_num(t, pc); st_cat(t, " PERCENT.");
        n += mn_small(a + n + n, 188, (const u8*)(ST_TX + 96)); }
      else n += mn_small(a + n + n, 154, MS_DH9); }
    if (i == 5 || i == 6) {
      if (V16(0xFFE024)) { u16 inf = V16(0xFFE026), sec = 0, k = V16(0xFFE028); u32 t;
        while (k >= 60) { k -= 60; sec++; }
        t = st_cat(ST_TX + 96, st_city(hc_city[inf & 0xFF])); t = st_cat(t, " AREA ");
        t = st_num(t, (inf & 0xFF) - dm_city_first(hc_city[inf & 0xFF]) + 1); st_cat(t, ",");
        n += mn_small(a + n + n, 154, (const u8*)(ST_TX + 96));
        t = st_num(ST_TX + 96, inf >> 8); t = st_cat(t, (inf >> 8) == 1 ? " AGENT, " : " AGENTS, ");
        if (V8(0xFFA00A) & 1) t = st_cat(t, "FULL WEAPONS, "); t = st_num(t, sec); st_cat(t, " SECONDS.");
        n += mn_small(a + n + n, 163, (const u8*)(ST_TX + 96));
        n += mn_small(a + n + n, 172, MS_DHA);
        if (i == 5) n += mn_small(a + n + n, 181, MS_DH6);
        else if (V16(0xFFE046)) n += mn_small(a + n + n, 181, MS_DHB); }
      else n += mn_small(a + n + n, 154, MS_DH5); }
  }
  V16(0xFF6000) = id; V16(0xFF6002) = 0xFFFF; V16(0xFF6004) = n; V16(0xFF6006) = (V16(ST_LOC) & 0xFF) | (V16(MN_FD) << 8); V16(0xFF6008) = 0;
  nw = 5 + n; nw += snd_flush(0xFF6000 + nw + nw);
  while (nw & 3) { V16(0xFF6000 + nw + nw) = 0; nw++; }
  send_list(nw);
  w0 = V16(VBL);
  while (V16(COMM2_) != id) { if ((u16)(V16(VBL) - w0) > 20) break; }
}
static void mn_enter(void){
  pts_off();                                                /* the points sprites hidden (agents.c) */
  V32(0xFF0F70) = (u32)hq_tab; V32(0xFF0F74) = (u32)cn_tab;   /* the tiny and the large font's index (hq.c, commnet.c) */
  vreg(1, 0x34);
  V16(GMODE) = 6; V16(MN_S) = 0; V16(MN_I) = 0; V16(MN_FD) = 8; V16(MN_GO) = 0; V16(MN_T) = 0; V16(MN_K) = 1; V16(MN_SH) = 0xFFFF;
  V16(MN_CLR) = 0;
  V16(ST_LOC) = V16(CURLOC); if (V16(ST_N) == 0) V16(ST_N) = 1;
  V16(AT_PAD) = 0xFFFF; V16(0xFF41DC) = 0xFFFF;       /* the button that opened it is no press here (either pad) */
  sv_io(0);                                           /* RESUME MISSION only with a valid save (save.c) */
  V16(0xFF41FA) = 0; if (V16(SV_OK)) V16(0xFF41FA) = sv_who();   /* RSM */
  snd_halt_all();
}
static void mn_page(u16 pg, u16 line){ if (pg == 2) { V16(AT_PAD) = 0xFFFF; V16(0xFF41DC) = 0xFFFF; V16(CT_DN) = 0; } V16(ST_T) = 0; V16(MN_S) = pg; V16(MN_I) = line; V16(MN_K) = 1; V16(MN_SH) = 0xFFFF; snd_halt_all(); }
static void mn_frame(void){                           /* GMODE 6 */
  u16 pad, ed, i, sh, ch = 0, nl, force = 0, e1, e2;
  if (V16(VBL) == V16(AT_VB)) return;                 /* once a frame */
  V16(AT_VB) = V16(VBL);
  pad = read_pad();
  ed = pad & ~V16(AT_PAD); V16(AT_PAD) = pad; e1 = ed;
  {                                                   /* either pad works the menu (player 2 alone can come here with EXIT TO MENU or B at HQ,
                                                        ); new presses taken per pad, so a button pad 2 reports as held cannot hide
                                                         the same button's presses on pad 1 */
    u16 p2 = rd_pad2();
    e2 = p2 & ~V16(0xFF41DC); ed |= e2; V16(0xFF41DC) = p2; pad |= p2;
  }
  V16(MN_T) = V16(MN_T) + 1;
  if (V16(MN_GO)) {                                   /* fading out */
    if (V16(MN_T) & 1) { if (V16(MN_FD) < 8) V16(MN_FD) = V16(MN_FD) + 1; else {
        u16 go = V16(MN_GO);
        if (go == 1) { V16(MODE2P) = 0; new_game(); return; }
        if (go == 4) { V16(MODE2P) = 1; new_game(); return; }
        if (go == 3) { V16(MODE2P) = 0; sv_resume(); return; }
        if (go == 5) { dm_rec_start(); return; }            /* DEMO RECORDER (demo.c) */
        if (go == 6) { dm_play(0xFFA000, 0); return; }
        V16(AT_GO) = 1; at_scene(7, 4); return; } }
    ed = 0;
  } else if (V16(MN_FD)) { if (V16(MN_T) & 1) V16(MN_FD) = V16(MN_FD) - 1; }
  i = V16(MN_I); nl = mn_count();
  if (ed & 0x01) { if (i == 0) i = nl - 1; else i--; }           /* UP / DOWN */
  if (ed & 0x02) { i++; if (i >= nl) i = 0; }
  V16(MN_I) = i;
  if (V16(MN_S) == 0) {
    if (ed & 0xC0) { u16 m = mn_id(i);                                                   /* A, START (C only maps buttons on the CONTROLS pages) */
      if (m == 0) { V16(MN_GO) = 1; V16(MN_T) = 0; }
      else if (m == 1) { V16(MN_GO) = 4; V16(MN_T) = 0; }
      else if (m == 2) {                                                                 /* RESUME MISSION: who presses plays, if the save lets him (RSM, RSW) */
        u16 w = V16(0xFF41FA), go = 0;
        if ((e1 & 0xC0) && (w & 1)) { V16(0xFF41FC) = 0; go = 1; }
        else if ((e2 & 0xC0) && (w & 2)) { V16(0xFF41FC) = 1; go = 1; }
        if (go) { V16(MN_GO) = 3; V16(MN_T) = 0; } }
#ifdef RECORDER
      else { mn_page(3, 0); if (V16(0xFFE01E) == 0) { V16(0xFFE01C) = 0; V16(0xFFE01E) = 2; V16(0xFFE020) = 1; } dm_scan(99); } }
#else
      else { mn_page(1, 0); V16(MN_CLR) = 0; } }
#endif
    else if (ed & 0x10) { V16(MN_GO) = 2; V16(MN_T) = 0; }                                 /* B: the attract loop */
  } else if (V16(MN_S) == 1) {
    if (i < 2) { if (ed & 0xC0) { V16(MN_A) = i; mn_page(2, 0); } }                       /* AGENT 1 / 2 CONTROLS */
    else if (i == 2) { if (ed & 0xCC) { V16(0xFF414A) = V16(0xFF414A) ^ 1; ch = 1; } }    /* FRIENDLY FIRE */
    else if (i == 3) { if (ed & 0xCC) { V16(WCVOFF) = V16(WCVOFF) ^ 1; ch = 1; } }        /* WEAPON CHANGE VOICE */
    else if (i == 4) { if (ed & 0xCC) { V16(0xFF00C8) = V16(0xFF00C8) ^ 1; ch = 1; } }    /* GAMEPLAY RULES */
    else if (i == 5) {                                                                  /* SOUND TEST: LEFT / RIGHT (repeat when held), A, START plays */
      u16 step = 0, rp = V16(MN_RP);
      if (pad & 0x0C) { rp++; if (rp == 1) step = 1; if (rp >= 24) { rp = 18; step = 1; } } else rp = 0;
      V16(MN_RP) = rp;
      if (step) { u16 v = V16(ST_N);
        if (pad & 0x04) { if (v <= 1) v = ST_MAX; else v--; } else { if (v >= ST_MAX) v = 1; else v++; }
        V16(ST_N) = v; snd_halt_all(); force = 1; }
      if (ed & 0xC0) { st_play(); force = 1; } }
    else if (i == 6) {                                                                  /* A + B + C held, START: clear the table */
      if (ed & 0x80) { if ((pad & 0x70) == 0x70) { u16 k; for (k = 0; k < 240; k++) V8(HST + k) = hs_def[k]; sram_io(1); V16(MN_CLR) = 1; } } }
    else if (ed & 0xC0) { mn_page(0, mn_count() - 1); }                                 /* BACK */
    if (V16(MN_S) == 1) { if (ed & 0x10) { if ((pad & 0x60) == 0) { if (i != 6) mn_page(0, 3 - (V16(SV_OK) ? 0 : 1)); } } }   /* B: back (not while A / C are held for the clear) */
    if (V16(MN_S) == 0) { V16(MN_I) = mn_count() - 1; }
    if (ch) opt_io(1);
  } else if (V16(MN_S) == 3) {                                                          /* DEMO RECORDER */
    u16 c = V16(0xFFE01C), ar = V16(0xFFE01E), na = dm_city_count(c);
    if (i == 0) { if (ed & 0x04) { if (c == 0) c = 5; else c--; } if (ed & 0x08) { c++; if (c > 5) c = 0; } if (ed & 0x0C) { na = dm_city_count(c); if (ar > na) ar = na; } }
    if (i == 1) { if (ed & 0x04) { if (ar <= 1) ar = na; else ar--; } if (ed & 0x08) { ar++; if (ar > na) ar = 1; } }
    if (i == 2) { if (ed & 0xCC) V16(0xFFE020) = 3 - V16(0xFFE020); }
    V16(0xFFE01C) = c; V16(0xFFE01E) = ar;
    if (i == 3) { if (ed & 0xCC) V16(0xFFE044) = 1 - V16(0xFFE044); }                    /* WEAPONS: NORMAL / FULL */
    if (ed) force = 1;
    if (i == 4) { if (ed & 0xC0) { if (dm_room()) { V16(MN_GO) = 5; V16(MN_T) = 0; } } }
    if (i == 5 || i == 6) { if (ed & 0x04) dm_pick(0); if (ed & 0x08) dm_pick(1); }
    if (i == 5) { if (ed & 0xC0) { if (V16(0xFFE024)) { V16(MN_GO) = 6; V16(MN_T) = 0; } } }
    if (i != 6 || (ed & 0x03)) V16(0xFFE046) = 0;                                       /* DELETE: pressed twice in a row */
    else if (ed & 0xC0) { if (V16(0xFFE024)) { if (V16(0xFFE046)) dm_delete(); else V16(0xFFE046) = 1; } }
    if (i == 7) { if (ed & 0xC0) mn_page(0, mn_count() - 1); }
    if (ed & 0x10) mn_page(0, 3 - (V16(SV_OK) ? 0 : 1));
    if (V16(MN_S) == 0) V16(MN_I) = mn_count() - 1;
  } else {                                                                              /* AGENT n CONTROLS */
    u16 b = 0xFFFF;
    if (i < 7) {
      if (ed & 0x40) b = 0; else if (ed & 0x10) b = 1; else if (ed & 0x20) b = 2;
      else if (i >= 3) { if (ed & 0x200) b = 3; else if (ed & 0x400) b = 4; else if (ed & 0x800) b = 5; }
      if (b != 0xFFFF) { ctl_set(i, b); ctl_io(1); force = 1; }
      if (ed & 0x80) { if (V16(AT_PAD) & 0x80) V16(CT_DN) = V16(CT_DN) | 1; if (V16(0xFF41DC) & 0x80) V16(CT_DN) = V16(CT_DN) | 2; }   /* START pressed on pad 1 / 2 */
    } else if (ed & 0x50) mn_page(1, V16(MN_A));                                        /* BACK: A, B */
    else if (ed & 0x80) { if (V16(AT_PAD) & 0x80) V16(CT_DN) = V16(CT_DN) | 1; if (V16(0xFF41DC) & 0x80) V16(CT_DN) = V16(CT_DN) | 2; }
    { u16 dn = V16(CT_DN);                              /* START on either pad: back to OPTIONS when it is let go */
      if (dn & 1) { if ((V16(AT_PAD) & 0x80) == 0) { mn_page(1, V16(MN_A)); dn = 0; } }
      if (dn & 2) { if ((V16(0xFF41DC) & 0x80) == 0) { mn_page(1, V16(MN_A)); dn = 0; } }
      V16(CT_DN) = dn; }
  }
  if (V16(ST_T)) { V16(ST_T) = V16(ST_T) - 1; if (V16(ST_T) == 0) { snd_halt_all(); force = 1; } }   /* a looping sound-test sound: about 4 s */
  sh = (V16(MN_S) << 12) | (V16(MN_I) << 8) | (V16(0xFF00C8) << 4) | V16(MN_FD) | (V16(MN_CLR) << 7) | (V16(0xFF414A) << 5) | (V16(WCVOFF) << 6);
  if (force) V16(MN_SH) = 0xFFFF;
  if (sh != V16(MN_SH)) { V16(MN_SH) = sh; mn_send(); }
}
static void at_frame(void){                           /* GMODE 4: the logo, the attract loop, the table */
  if (V16(VBL) == V16(AT_VB)) return;                 /* once a frame: a 6-button pad read again at once gives wrong buttons */
  V16(AT_VB) = V16(VBL);
  u16 pad = read_pad(), ed = pad & ~V16(AT_PAD), sc = V16(FL_SC);
  V16(AT_PAD) = pad;
  { u16 p2 = rd_pad2(); ed |= p2 & ~V16(0xFF41DC); V16(0xFF41DC) = p2; }   /* either pad */
  fl_frame();
  if (sc == 6) { if (ed & 0x80) { at_scene(7, 4); return; } }   /* START skips the logo */
  else if (ed & 0xF0) { mn_enter(); return; }                    /* $41B5: any button: the port's main menu */
  if (V16(FL_DONE) == 0) return;
  if (sc == 11) { if (dm_attract()) return; at_scene(7, 4); return; }   /* a recorded demo (demo.c), then the loop again (48 black frames are in the table's length) */
  if (sc < 11) at_scene(sc + 1, 4);
}
static void at_entry(void){                           /* GMODE 5: the entry screen, then the port's controls */
  if (V16(VBL) == V16(AT_VB)) return;                 /* once a frame (as at_frame) */
  V16(AT_VB) = V16(VBL);
  u16 pad, ed, k = V16(EN_K), done = 0;
  if (V16(AT_P) == 2) pad = rd_pad2(); else pad = read_pad();   /* player 2's entry on his own pad */
  ed = pad & ~V16(AT_PAD);
  u32 e = HST + ((u32)V16(EN_R) << 4) + ((u32)V16(EN_R) << 3);
  V16(AT_PAD) = pad;
  if (V16(FL_DONE) == 0) { fl_frame(); return; }       /* the screen and the table fade in first */
  { u16 rp = 0, step = 0;
    if (pad & 0x03) { u16 v = V16(VBL), e = v - V16(EN_VB); if (e > 4) e = 4; if (V16(EN_RP) == 0) e = 1;   /* frames, not passes */
      rp = V16(EN_RP) + e; if (V16(EN_RP) == 0) step = 1; if (rp >= 23) { rp = 18; step = 1; } }   /* then every 5 frames */
    V16(EN_VB) = V16(VBL);
    V16(EN_RP) = rp;
    if (step) { u16 c = V8(e + k);
      if (pad & 0x01) { c++; if (c >= 39) c = 0; }       /* UP: next character */
      else { if (c == 0) c = 38; else c--; }              /* DOWN: previous */
      V8(e + k) = (u8)c; V16(EN_BL) = 0; } }
  if (ed & 0x48) { if (k < 14) { k++; V16(EN_BL) = 0; } else { if (ed & 0x40) done = 1; } }   /* RIGHT or A; A on the 15th: done */
  if (ed & 0x14) { if (k > 0) { k--; V16(EN_BL) = 0; } }                                  /* LEFT or B */
  if (ed & 0x80) done = 1;                                                                 /* START */
  V16(EN_K) = k;
  V16(EN_BL) = V16(EN_BL) + 1;
  if (done) { sram_io(1);
    if (V16(AT_P) == 1) { V16(AT_P) = 2; for (k = 0; k < 7; k++) V8(HSL + k) = V8(HSL2 + k); if (at_try()) return; }   /* then player 2's */
    at_scene(11, 4); return; }
  { u16 sh = (k << 8) | (V8(e + k) << 1) | ((V16(EN_BL) >> 4) & 1);
    if (sh != V16(EN_SH)) { V16(EN_SH) = sh; at_send(); } }
}
