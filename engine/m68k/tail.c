static void p2_locstart(void);
/* everything that depends on the location is (re)loaded by loc_load(), at start and when the location changes. */
static void hud_city(void);
extern const u8 loc_bank[];                                /* ROM bank of each location's data (tools/m68klink32.py) */
static void loc_load(void){
  u16 j;
  dl_flush();                                             /* a held list is sent first */
  rdy_none();                                             /* frames of the old location still on their way to the screen */
  *(volatile u16*)0xA15104 = loc_bank[V16(CURLOC)];          /* its bank in the $900000 window */
  hud_city();                                                 /* the city's HUD top (city.c) */
  for (j = 0; j < 640; j++) V16(0xFF1000 + 2*j) = 0;      /* shadow compositor: mask, flags, upload count */
  for (j = 0; j < 128; j++) V16(0xFF1480 + 2*j) = 0x6000 | (GT0 + 18 + (j >> 5));   /* plane B rows 18-21: stripes */
  for (j = 0; j < 1920; j++) V16(0xFF2800 + 2*j) = 0;      /* last uploaded masks, cell lists, last count */
  for (j = 0; j < 128; j++) V16(0xFF3100 + 2*j) = 0x6000 | (GT0 + 18 + (j >> 5));   /* copy of plane B rows 18-21 in VRAM */
  VDPC32 = 0xC0000000UL;                                  /* line 0: the location's palette */
  call_copy_l((const void*)LT(2), 8);
  VDPC32 = 0xC0000000UL | (0x60UL << 16);               /* line 3: gradient stripe colours */
  call_copy_l((const void*)LT(4), 8);
  VDPC32 = 0xC0000000UL | (0x20UL << 16);               /* line 1: level tiles and sprites (IIGS 0 -> 13, 13 -> transparent) */
  call_copy_l((const void*)LT(3), 8);
  /* plane B: stripe tiles in rows 0-21 (all 64 columns; it never scrolls) */
  /* plane B rows 0-21 show an empty tile: the 32X gradient (and the SH-2 drawn figures) show through */
  VDPC32 = vcmd_w(GT0 << 5); call_fill_l(0, 8);
  for (j = 0; j < 22; j++) { VDPC32 = vcmd_w(0xE000 + (j << 7)); call_fill_w(GT0, 64); }
  /* player and camera at the location's start */
  short px = (short)LW(4); if (px < 0) px = 0;
  S32(XP) = (long)px << 16; S32(YP) = (long)LW(5) << 16; S32(CAM) = (long)LW(6) << 16; S32(TGT) = (long)LW(6) << 16;
  V16(FACE) = 1; if (px > (short)(LW(1) >> 1)) V16(FACE) = 0;   /* a location that starts at its right end faces left */
  V16(KMODE) = 0; S32(KPX) = 0; S32(KPY) = 0;                /* game.c */
  V16(CROUCH) = 0; V16(TURN) = 0; V16(PHASE) = 0; V16(STEPI) = 0; V16(FIRET) = 0; V16(PAUSE) = 0;
  restart();
  u16 c;
  u16 camx = (u16)(S32(CAM) >> 15);
  V16(N_CAMX) = camx; V16(N_SCRL) = (u16)(0x400 - camx) & 0x3FF;
  VDPC32 = vcmd_w(HSCR); VDPD16 = V16(N_SCRL);
  u16 cl0 = camx >> 3;
  V16(LOCOL) = cl0; V16(HICOL) = cl0 + 32;
  for (c = cl0; c <= cl0 + 32; c++) load_col(c);
  V16(SH_POSE) = 0xFFFF; V16(N_POSE) = 0;
  for (j = 0; j < 8; j++) EW(j, E_UP) = 0xFFFF;
  p2_locstart();                                       /* two agents (agents.c) */
}

/* after the death fade: mission failed, the high scores, the attract loop */
static void death_restart(void){
  u16 k;
  if (V16(0xFFE000)) { dm_end(0); return; }           /* a demo ends here: no save, no scores (demo.c) */
  sv_clear();                                          /* the game is over: no save */
  p2_keep(V16(HQ_DONE)); at_keep(p2_badges(V16(HQ_DONE)));   /* the scores for the high-score table (attract.c, agents.c: both agents) */
  V16(DEAD) = 0; V16(WINIT) = 0;                      /* the fade stays at black: the list of this frame still goes out (hq_leave clears it) */
  vreg(1, 0x34);                                       /* the next game loads its city */
  fl_enter(); return;                                  /* mission failed (scenes.c), then the high scores and the attract loop (attract.c) */
  V16(DEAD) = 0; V16(DFADE) = 0; V16(DFADES) = 0; V16(WINIT) = 0; loc_quiet(); V16(CURLOC) = 0;
  loc_load();
  VDPC32 = 0xC0000000UL | (0x40UL << 16); call_copy_l((const void*)gptr[G_HUDPAL], 8);
  for (k = 0; k < 6; k++) V8(SCD + k) = 0;
  hud_text_now(0); hud_icon(); hud_score();
}

/* the next location of the ROM after leaving (health, weapons and score go with the player) */
static void le_next(void){
  if (V16(0xFFE000)) { dm_end(0); return; }           /* a demo ends at the area's end (demo.c) */
  if (V16(GMODE) != 2 && cn_has()) { cn_enter(); return; }   /* the COMM-NET screen first ($F99E) */
  u16 hp = V16(LEHP);
  u16 k = V16(CURLOC) + 1;
  if (k >= ((const u16*)gptr[35])[0] || hc_city[k] != hc_city[V16(CURLOC)]) { city_done(); return; }   /* the city's last location ($414A) */
  if (k >= ((const u16*)gptr[35])[0]) k = 0;                 /* the ROM's last location: back to its first */
  loc_quiet(); V16(CURLOC) = k;
  V16(DFADE) = 0; V16(DFADES) = 0;
  loc_load();
  VDPC32 = 0xC0000000UL | (0x40UL << 16); call_copy_l((const void*)gptr[G_HUDPAL], 8);
  V16(HEALTH) = hp; V16(HSHOW) = hp; hud_set(hp); V16(HLASTH) = hp;
  sv_write();                                          /* the area start is saved (save.c) */
}

/* the area skip (save.c): to the previous / next location */
static void loc_switch(short d){
  short k = (short)V16(CURLOC) + d;
  if (k < 0) k = (short)((const u16*)gptr[35])[0] - 1;
  if (k >= (short)((const u16*)gptr[35])[0]) k = 0;
  { u16 hp = V16(HEALTH);
  loc_quiet(); V16(CURLOC) = (u16)k;
  loc_load();
  V16(HEALTH) = hp; V16(HSHOW) = hp; hud_set(hp); V16(HLASTH) = hp; }   /* l32 */
}

void start(void){
  agb = 0xFF0000UL;                               /* agent 1 in place */
  *(volatile u32*)0xA14000 = 0x53454741;      /* TMSS */
  *(volatile u8*)0xA10009 = 0x40; *(volatile u8*)0xA10003 = 0x40;   /* pad port 1: TH output */
  u16 j;
  for (j = 0; j < 16; j++) V16(0xFF0000 + 2*j) = 0;
  for (j = 0; j < 2032; j++) V16(0xFF0020 + 2*j) = 0;     /* $FF0020-$FF0FFF */
  V32(0xFF41F0) = (u32)gptr_addr();
  rx_init();                                       /* the slave SH-2 is ready for lists (draw.c) */
  setup_vdp();
  clear_vram();
  VDPC32 = 0xC0000000UL | (0x40UL << 16);
  call_copy_l((const void*)gptr[G_HUDPAL], 8);
  VDPC32 = vcmd_w(0);
  call_copy_l((const void*)gptr[G_HUDTILES], HUD_NTILES * 8);
  for (j = 0; j < 28; j++) {
    VDPC32 = vcmd_w(0xD040 + (j << 7));
    call_copy_l((const u16*)gptr[G_HUDNT] + (j << 3), 4);
  }
  for (j = 0; j < 3; j++) {
    VDPC32 = vcmd_w(0xE000 + ((22 + j) << 7));
    call_copy_l((const u16*)gptr[G_STRIPNT] + (j << 5), 16);
  }
  VDPC32 = vcmd_w(HD0 << 5); call_copy_l(m4_hudtiles, 18 * 8);
  VDPC32 = vcmd_w(BULT << 5); call_copy_l(m2_bul, 16);
  VDPC32 = vcmd_w(EBULT << 5); call_copy_l(m3_ebul, 16);
  VDPC32 = vcmd_w(SHT0 << 5); call_copy_l(m5_sht, 17 * 8);
  VDPC32 = vcmd_w(HSCR); VDPD16 = 0; VDPD16 = 0;
  VDPC32 = 0x40000010UL; VDPD16 = 244; VDPD16 = 244;   /* VSRAM: content row 0 at screen line 12 on both planes */
  V16(RNG) = 0xACE1;
  loc_quiet(); V16(CURLOC) = 0;
  loc_load();
  hud_init();
  at_boot();                                           /* the FANFARE logo, then the attract loop (attract.c) */
  V16(MODE) = 1; V16(N_MODE) = 1; V16(SH_MODE) = 1;
  vreg(0,0x04);                                        /* H-int off: the gradient is plane B */
  __asm__ volatile(".short 0x46FC,0x2300":::"cc","memory");
  u16 lastvbl = V16(VBL);
  for (;;) {
    while (V16(VBL) == lastvbl) { }
    lastvbl = V16(VBL);
    dl_flush();                                         /* the list built in the last pass goes out now, right after the V-int (draw.c) */
    rdy_below(2);                                       /* one frame may be on its way to the screen while the next is made */
#ifdef MISSLOG
    if (V16(GMODE)) { ml_flush(); V16(0xFFA026) = 0; }     /* the late-picture log is written off play (framelog.c) */
#endif
    if (V16(GMODE) == 1) { hq_frame(); if (V16(HQ_GO) == 2) mn_enter(); else if (V16(HQ_GO)) fl_start(1); continue; }   /* the HQ screen (hq.c), then the arrival; B: the main menu */
    if (V16(GMODE) == 2) {                              /* COMM-NET between locations (commnet.c) */
      cn_frame();
      if (V16(CN_PH) == 4) { le_next(); V16(PADPREV) = 0xFFFF; V16(0xFF4146) = 0xFFFF; V16(P2A(106)) = 0xFFFF;   /* both agents' held buttons are no presses (P2PREV, his PADPREV) */
        if (V16(GMODE) == 2) { V16(GMODE) = 0; vreg(1, 0x74); } }
      continue;
    }
    if (V16(GMODE) == 3) { fl_frame(); if (V16(FL_DONE)) { u16 sc = V16(FL_SC); if (sc == 1) hq_leave(); else if (sc == 2) final_leave(); else if (sc == 3) fl_start(5); else at_gameover(); }   /* scenes 0 failed, 5 the win's last page: the high scores (attract.c) */ continue; }   /* recorded screens (scenes.c) */
    if (V16(GMODE) == 4) { at_frame(); continue; }         /* the logo, the attract loop, the table (attract.c) */
    if (V16(GMODE) == 5) { at_entry(); continue; }         /* the name entry (attract.c) */
    if (V16(GMODE) == 6) { mn_frame(); continue; }         /* the main menu and OPTIONS (attract.c) */
    /* input latency (-DLATN=0, set by build.sh). A frame whose list and drawing are done before the next blank is shown in that blank. Once
       one misses its blank (a location's first frames, a heavy stretch), every later list reaches the master SH-2 while it still
       waits for the last swap, so everything stays one frame late until the 68000 lets the queue empty. So, with a frame still on its way at the start of a pass (READY != 0) and LATN light passes in a
       row behind us (0xFF41E8: the pass ended by line 100 and the SH-2s drew in 32 ticks or less, COMM10), the queue is let
       empty once (one pass skipped; 0xFF41EA counts them). The pass still starts in the blank. */
#ifndef LATN
#define LATN 30
#endif
    if (V16(READY)) { if (V16(0xFF41E8) >= LATN) { rdy_none(); lastvbl = V16(VBL); V16(0xFF41E8) = 0; V16(0xFF41EA) = V16(0xFF41EA) + 1; } }
    u16 passvbl = V16(VBL);
    if (V16(0xFFE000)) { if (dm_tick()) continue; }    /* a recorded demo: this pass's pads (demo.c) */
#ifdef MISSLOG
    ml_pre();
#endif
    frame_logic();
#ifdef MISSLOG
    ml_post(passvbl);
#endif
    { u16 v = V16(0xC00008) >> 8, ok = 0;               /* a light pass: done by line 100 of the picture after its blank, drawn quickly */
      if (V16(VBL) == passvbl) { if (v <= 100 || v >= 0xE0) { if (V16(0xA1512A) <= 32) ok = 1; } }
      if (ok) { if (V16(0xFF41E8) < 1000) V16(0xFF41E8) = V16(0xFF41E8) + 1; } else V16(0xFF41E8) = 0; }

  }
}
