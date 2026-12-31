static u16 ctl_map(u16 v); static void w_stepb(void);
static u16 p2_nearend(void);
static u16 w_has(u16 s);
static u16 hud_stale(u16 id);
static u16 w_find(u16 wp);
#define hud_tdirty() { if (V16(0xFF4144) == 0) V16(0xFF0CCA) = V16(0xFF0CCA) | 1; }   /* player 1: HUDREQ; player 2: his tiles are marked where they are drawn (agents.c p2_tmark) */
static void hud_ttext(void); static void hud_tick2(void); static void hud_frame(void); static void p2_tmark(u16 x, u16 w, u16 y0, u16 y1); static void p2_tclear(void);
static void pk_tickd(long cam, u16 ph); static void fx_stepd(void);
static void pts_off(void); static void pts_note(u16 v); static void pts_tick(void); static void pts_vint(void); static void sc_add(void);
static void player_step(u16 pad, u16 ed); static void world_step(void);
static u16 p2_multi(void); static u16 p2_both(void); static u16 p2_alldead(void); static u16 p2_atexit(void); static void p2_entick(u16 i);
static void p2_obhit(u16 k, u16 kind); static void p2_bulkill(u16 e, u16 b); static void p2_worldtail(u16 ph, long cam); static void p2_vint(void);
static void game_step(u16 pad, u16 ed); static u16 p2_frame(u16 pad1, u16 ed1); static void p2_joincheck(u16 pad2); static u16 rd_pad2(void);   /* agents.c */
static u16 sc_ok(u16 ti); static u16 boss_landed(u16 i); static u16 boss_lying(u16 i); static void boss_closein(void); static void boss_start(void);   /* game.c */
/* difficulty */
static u16 diffd(void){ u16 d = V16(0xFF0F08); if (d > 5) d = 5; return d; }
static u16 vlev(void){ return (u16)((diffd() << 2) + LW(8)); }
static const u8 AIP[57] = AITAB;   /* $128F: P(op 1/2) %, P(op 3/4) %, max shots; [d][AI class], then location 19 */
static u16 aip(u16 ac, u16 k){ u16 i = (u16)(diffd() * 9 + ac * 3 + k); if (ac > 2) i = (u16)(diffd() * 9 + k); if (LW(9) == 19) i = (u16)(54 + k); return AIP[i]; }
static const u8 QB[6] = DISK(0x1259);                                   /* $1259 quota base */
static u16 ps_input(u16 pad, u16 ed); static void hp2_frame(void); static void hp2_vint(void); static void am_check(void); static void am_clear(void);   /* save.c */
static void kd_stagger(void); static void kd_throw(u16 idx, short d); static u16 kd_safe(void);   /* game.c */
static void sv_areaend(void);
/* ---- player, enemies with the game's scripts, AI ops, spawning, shots, hits and deaths,
 *      plus the live health number on the HUD (seven-segment digit tiles, window plane tiles 136..153). ----
 * Units: x in IIGS units (2 px), y in lines, fixed point 16.16. A game tick = 7 frames; each enemy ticks on its own frame phase (slot mod 7),
 * moves a seventh of its per-tick step every frame, and its tile buffer in VRAM is refilled by DMA when its frame changes. */
typedef signed char s8; typedef short s16;
typedef u32 (*fn2x)(u32,u32);
typedef u32 (*fn5x)(u32,u32,u32,u32,u32);
typedef u32 (*fn1x)(u32);
typedef u32 (*fn3x)(u32,u32,u32);
typedef u32 (*fn5y)(u32,u32,u32,u32,u32);
#define HITRULE 0xFF00C8   /* 0 = Genesis rules (default), 1 = original IIGS rules */
#define TOGT    0xFF00CA   /* ticks left of the rule-set readout in the health digits */
#define BZ      0xFF00C0   /* z of each player bullet (37 standing, 20 crouched) */
#define QUOTA   0xFF00BC   /* kill quota $3F44 (signed) */
#ifndef DOORBUD
#define DOORBUD 30
#endif
#define DCOL    0xFF01A0   /* door upload in progress: door + 1 (0 none), next column, block, frame */
#define DSTEP   0xFF0100   /* doors: step (-1 idle), direction, frame wanted, frame shown (20 words each) */
#define DDIR    0xFF0128
#define DWANT   0xFF0150
#define DSHOWN  0xFF0178
#define door_tab ((const u16*)LT(7))
#define door_tiles ((const u8*)LT(8))
#define FXS     0xFF0780   /* effects: 8 slots x 10 bytes: kind+1 (0 free), list position, frames to the next step, frame, x */
#define FXN     8
#define OB      0xFF0A00   /* objects (grenades, rockets, missiles, tazer, flame, explosions): 8 x 32 bytes, see ob_* */
#define OBN     8
#define PK      0xFF0B00   /* pickups: 16 x 16 bytes: kind (0xFFFF free), x, z, y, vx, vz, vy, state */
#define PKN     16
#define WSLOT   (agb + 0x0C00)   /* weapon slots $C2EE (6 words, 0xFFFF empty) */
#define WAMMO   (agb + 0x0C0C)   /* ammo per slot $C306 */
#define WCUR    (agb + 0x0C18)   /* current slot ($4C) */
#define WINIT   (agb + 0x0C1A)   /* 0x5446 once the inventory is set up */
#define ob_tmpl ((const u16*)gptr[40])
#define ob_lists ((const u16*)gptr[41])
#define ob_rnd ((const u16*)gptr[42])
#define ob_kb ((const u16*)gptr[43])
#define FXC     0xFF0CB0   /* live effects (the loops stop after this many) */
#define OBC     0xFF0CB2   /* live objects */
#define PKC     0xFF0CB4   /* live pickups */
#define FXZY    0xFF07D0   /* 8 words: z << 8 | y of each effect */
#define FXB     0xFF0C40   /* 12 words: what each sprite-frame buffer holds (frame*2 + part + 1, 0 none): 0-7 the enemy buffers, 8-11 small fixed ones */
#define FXBASE  0xFF0C60   /* 12 words: first VRAM tile of each buffer */
#define FXNB    12
#define FXQ     0xFF01E0   /* sprite-frame uploads this frame: count, then (buffer, frame*2+part) pairs, at most 3 */
#define fx_tiles ((const u8*)gptr[36])
#define fx_fh ((const u16*)gptr[37])
#define fx_spr ((const u16*)gptr[38])
#define fx_list ((const u16*)gptr[39])
#define BDX     0xFF00D0   /* 4 words: drawn x - logic x of each player bullet, in pixels */
#define LVR     ((short)LW(1))   /* level right limit $C0 */
#define LVB     ((short)LW(2))   /* bottom line $EE */
typedef u32 (*fn7)(u32,u32,u32,u32,u32,u32,u32);
#define call_emit(o,s,ns,n,ey,ex,tb) (((fn7)(hot_code + 4*6))((u32)(o),(u32)(s),(u32)(ns),(u32)(n),(u32)(u16)(ey),(u32)(u16)(ex),(u32)(tb)))
#define S32(a) (*(volatile long*)(a))
#define XP    (agb + 0x0040)
#define YP    (agb + 0x0044)
#define CAM   0xFF0048
#define TGT   0xFF004C
#define RNG   0xFF0050
#define FACE  (agb + 0x0060)
#define CROUCH (agb + 0x0062)
#define TURN  (agb + 0x0064)
#define PHASE 0xFF0066
#define STEPI (agb + 0x0068)
#define FIRET (agb + 0x006A)
#define PAUSE 0xFF006C
#define HEALTH (agb + 0x006E)
#define SPTIME 0xFF0070
#define KILLS 0xFF0072
#define N_POSE 0xFF0074
#define SH_POSE 0xFF0076
#define SPRN  0xFF0078
#define CURK  (agb + 0x007A)
#define DEAD  (agb + 0x007C)
#define SCORE (agb + 0x007E)
#define BUL   0xFF0080      /* 4 player bullets x 12 bytes: x(long) line(u16) dir(s16) act(u16) gy(u16) */
#define UPN   0xFF00B0      /* pending DMA uploads (0..2) */
#define UPS   0xFF00B2      /* 2 x (slot, frame id) words */
#define UPT   0xFF00BA      /* tiles queued for upload this frame (limit 56, see h_enemy) */
#define ENB   0xFF0200      /* 8 enemies x 64 bytes */
#define EBUL  0xFF0400      /* 8 enemy bullets x 16 bytes: x(long) line(u16) dir(s16) act(u16) gy(u16) type(u16) life(u16) */
#define SPRBUF 0xFF0500
#define HUDT  0xFF04E0      /* 8 words: tops 0..3, bottoms 0..3; HUDF = dirty flag */
#define HUDF  0xFF04F0
#define HSHOW (agb + 0x04F2)      /* health number shown (eases to HEALTH) */
#define HD0   136           /* VRAM tile of the first generated HUD digit tile */
#define m4_hudtiles ((const u32*)gptr[25])
#define ORD   0xFF00E0      /* 9 words: draw order */
#define ORDV  0xFF00F2
#define MAXEN 8            /* live enemies at most; the original allows 8 (0 missed frames with 8) */
#define PT0   0x3EC
#define BULT  0x40C
#define EBULT 0x40E
#define EB0   0x410
#define SPN2  0xFF07F0   /* second spawn pending */
#define SHL   0xFF0800   /* shadow list: (centre x, ground y, variant) words, built while the sprites are built */
#define SHN   0xFF07F8
#define SHT0  0xB6         /* shadow tiles (17): variant tiles 0..1 (16 px), 2..5 (32), 6..10 (38), 11..16 (42) */
#define m5_sht ((const u32*)gptr[26])
#define m5_ec ((const u8*)gptr[27])
#define m5_pc ((const u8*)gptr[28])
#define sh_road ((const u32*)gptr[29])
#define sh_expand ((const u32*)gptr[30])
#define sh_navy ((const u32*)gptr[31])
#define STEP3 28086L        /* 3 units per 7 frames */
#define STEP2 18724L
#define UNIT7 9362L         /* 1 unit per 7 frames */
#define BSTEP 93622L        /* 10 units per 7 frames */
#define m2_spal ((const u16*)gptr[10])
#define m2_phdr ((const u16*)gptr[11])
#define m2_pspr ((const u16*)gptr[12])
#define m2_pto ((const u16*)gptr[13])
#define m2_ptiles ((const u8*)gptr[14])
#define m2_bul ((const void*)gptr[15])
#define m3_fh ((const u16*)gptr[17])
#define m3_spr ((const u16*)gptr[18])
#define m3_tiles ((const u8*)gptr[19])
#define m3_scr ((const u8*)gptr[20])
#define m3_sptr ((const u16*)gptr[21])
#define m3_tp ((const u16*)gptr[22])
#define m3_ftile ((const u32*)gptr[23])
#define m3_ebul ((const void*)gptr[24])
/* enemy fields (word offsets in bytes) */
#define E_ACT 0
#define E_TI 2
#define E_ST 4
#define E_SP 6
#define E_X 8        /* long */
#define E_Y 12       /* long */
#define E_VX 16      /* long, per frame */
#define E_VY 20
#define E_FR 24
#define E_HP 26
#define E_OP 28
#define E_OPC 30
#define E_AIR 32
#define E_Z 34
#define E_VZ 36
#define E_VXA 38
#define E_VYD 40
#define E_DEAD 42
#define E_UP 44      /* frame id uploaded to the VRAM buffer (0xFFFF none) */
#define E_BNC 46
#define E_WD 48      /* walk-down count after a door spawn ($1089, -1 = none) */
#define E_DLY 50     /* hidden ticks after a door spawn ($1079, -1 = none) */
#define EW(i,o) V16(ENB + ((i) << 6) + (o))
#define EL(i,o) S32(ENB + ((i) << 6) + (o))

static const u8 WL[6] = {5,0,1,2,3,4};
static const u8 WR[6] = {9,8,7,6,11,10};
static const u8 UL[3] = {12,13,14};
static const u8 DL[3] = {14,13,12};
static const u8 UR[3] = {15,16,17};
static const u8 DRr[3] = {17,16,15};
static const u8 CL[4] = {19,20,21,20};
static const u8 CRr[4] = {22,23,24,23};

static const u8 ph7[8] = {0,1,2,3,4,5,6,0};

static void dma_vram(u32 src, u16 vaddr, u16 words){
  if (src < 0xFF0000UL) {                       /* no DMA from the cartridge (it needs RV = 1, which locks the SH-2s out of the ROM) */
    VDPC32 = vcmd_w(vaddr);
    ((void(*)(const void*, u32))(hot_code + 4*1))((const void*)src, (u32)(words >> 1));
    return;
  }
  u32 sw = src >> 1;
  u32 room = 0x10000 - (sw & 0xFFFF);          /* words until the next 128 KB boundary */
  u16 n1 = words;
  if ((u32)words > room) n1 = (u16)room;
  vreg(19, n1 & 0xFF); vreg(20, n1 >> 8);
  vreg(21, sw & 0xFF); vreg(22, (sw >> 8) & 0xFF); vreg(23, (sw >> 16) & 0x7F);
  VDPC32 = vcmd_w(vaddr) | 0x80;
  if (n1 < words) {
    u16 n2 = words - n1; u32 s2 = sw + n1; u16 v2 = vaddr + (n1 << 1);
    vreg(19, n2 & 0xFF); vreg(20, n2 >> 8);
    vreg(21, s2 & 0xFF); vreg(22, (s2 >> 8) & 0xFF); vreg(23, (s2 >> 16) & 0x7F);
    VDPC32 = vcmd_w(v2) | 0x80;
  }
}

static void door_colreset(u16 cc){        /* a reloaded column shows its doors closed again */
  u16 d, nd = door_tab[0];
  if (V16(DCOL)) { const u16 *t = door_tab + 1 + 7*(V16(DCOL) - 1); if (cc >= t[3] && cc < t[3] + (t[5] >> 8)) V16(DCOL + 2) = 0; }   /* restart that upload */
  for (d = 0; d < nd; d++) { const u16 *t = door_tab + 1 + 7*d; if (cc >= t[3] && cc < t[3] + (t[5] >> 8)) V16(DSHOWN + 2*d) = 0xFFFF; }
}
/* doors ($02:6141): the wanted picture goes into the plane A tiles of the door's 4 columns, a column at a time, within a tile
   budget so the V-blank is not overrun (enemy frames and level columns go first) */
static void door_upload(u16 budget){
  u16 d, nd = door_tab[0];
  if (V16(DCOL) == 0) {
    for (d = 0; d < nd; d++) {
      u16 w = V16(DWANT + 2*d);
      if (w == V16(DSHOWN + 2*d)) continue;
      const u16 *t = door_tab + 1 + 7*d;
      if (t[3] < V16(LOCOL) || t[3] + (t[5] >> 8) - 1 > V16(HICOL)) { V16(DSHOWN + 2*d) = 0xFFFF; continue; }
      u16 blk = 0; if (w == 0) blk = 1; else if (w != 0xFFFF) blk = 2;
      V16(DCOL) = d + 1; V16(DCOL + 2) = 0; V16(DCOL + 4) = blk; V16(DCOL + 6) = w;
      break;
    }
    if (V16(DCOL) == 0) return;
  }
  d = V16(DCOL) - 1;
  const u16 *t = door_tab + 1 + 7*d;
  u16 c0 = t[3], r0 = t[4], nr = t[5] & 0xFF, nc = t[5] >> 8, ft = t[6], blk = V16(DCOL + 4);
  u16 c = V16(DCOL + 2);
  for (;;) {                       /* plain counter and breaks */
    if (c >= nc) break;
    if (budget < nr) break;
    u16 slot = c0 + c; while (slot >= NSLOT) slot -= NSLOT;
    u16 first = POOL + (slot << 4) + (slot << 2) + (slot << 1);
    dma_vram((u32)door_tiles + ((u32)(ft + (blk * nc + c) * nr) << 5), (u16)((first + r0) << 5), nr << 4);
    c++; budget -= nr;
  }
  V16(DCOL + 2) = c;
  if (c >= nc) { V16(DSHOWN + 2*d) = V16(DCOL + 6); V16(DCOL) = 0; }
}


#define LEST  0xFF0D00      /* 0 play, 1 waiting 15 ticks, 2 exit open (arrow), 3 leaving (fade), 4 black */
#define LET   0xFF0D02      /* ticks / frames in the state */
#define LEARR 0xFF0D04      /* arrow blink counter ($3F3C) */
#define LEHP  (agb + 0x0D06)      /* health carried to the next location */
#define PTOP  (agb + 0x0D08)      /* the player's street top this frame (his y limit, dp $64) */
#define DTIME (agb + 0x0CF0)
#define DSUB  (agb + 0x0CF2)
#define DTK   (agb + 0x0CF4)
#define DFADE 0xFF0CF6
#define DPAL  0xFF5A00
#define DPALF 0xFF5A80
static const u8 DH[13] = {59,65,69,71,71,69,65,59,51,41,43,43,41};   /* $2C each tick after health 0 */
static const u8 DF[13] = {0,0,0,0,1,1,1,1,1,1,1,2,2};                 /* routine $527C / $5280 / $5284 */
static void dma_cram(u32 src, u16 words){
  u32 sw = src >> 1;
  vreg(19, words & 0xFF); vreg(20, words >> 8);
  vreg(21, sw & 0xFF); vreg(22, (sw >> 8) & 0xFF); vreg(23, (sw >> 16) & 0x7F);
  VDPC32 = 0xC0000080UL;
}
static void hud_vint(void);
static void hud_minis(void); static void hud32_tick(void); static void hud32_init(void); static void hud32_setfix(void); static void arm_tick(u16 ed, u16 k); static u16 fire_hold(u16 pad); static void flash_start(void); static u16 flash_frame(void);
static void heli_setup(void); static void heli_tick(void); static void heli_draw(long cam);
static u16 snd_play(u16 set, u16 i); static u16 snd_lplay(u16 i); static void snd_wfire(u16 wp); static void snd_wstep(void); static void snd_obspawn(u16 k, const u16 *t);
static void snd_obstop(u16 k); static void snd_obboom(u16 k); static void snd_evoice(u16 n); static void snd_hud_tick(void);
#define srnd() rnd()
void vint_c(void);   /* in draw.c */

static void hud_set(u16 v){
  if (V16(0xFF4144)) return;                                 /* not for player 2 (agents.c draws his panel) */
  u16 k, d;
  for (k = 0; k < 4; k++) {
    d = 0;
    if (k == 0) { while (v >= 1000) { v -= 1000; d++; } }
    if (k == 1) { while (v >= 100) { v -= 100; d++; } }
    if (k == 2) { while (v >= 10) { v -= 10; d++; } }
    if (k == 3) d = v;
    V16(HUDT + 2*k) = HD0 + d;
    u16 bar = 1; if (d == 1) bar = 0; if (d == 4) bar = 0; if (d == 7) bar = 0;
    V16(HUDT + 8 + 2*k) = HD0 + 10 + 2*k + bar;
  }
  V16(HUDF) = 1;
  hud32_setfix();
}

static u16 rnd(void){
  u16 x = V16(RNG);
  x ^= x << 7; x ^= x >> 9; x ^= x << 8;
  V16(RNG) = x;
  return x;
}

static u16 pick_frame(short dx, short dy, u16 cr){
  u16 face = V16(FACE), turn = V16(TURN), i = V16(STEPI);
  if (turn > 7) { if (face) return 27; return 26; }
  if (turn > 0) { if (face) return 25; return 18; }
  if (dx != 0 || dy != 0) {
    if (cr) { while (i >= 4) i -= 4; if (face) return CRr[i]; return CL[i]; }
    if (dx != 0) { while (i >= 6) i -= 6; if (dx > 0) return WR[i]; return WL[i]; }
    while (i >= 3) i -= 3;
    if (face) { if (dy < 0) return UR[i]; return DRr[i]; }
    if (dy < 0) return UL[i];
    return DL[i];
  }
  if (cr) { if (face) return 23; return 20; }
  if (face) return 16;
  return 13;
}

static void spawn_bullet(u16 k){
  u16 b;
  for (b = 0; b < 4; b++) { if (V16(BUL + 12*b + 8) == 0) break; }
  if (b == 4) return;
  u16 face = V16(FACE);
  if (k == 18 || k == 25 || k == 26 || k == 27) { if (V16(CROUCH)) { k = 20; if (face) k = 23; } else { k = 13; if (face) k = 16; } }   /* mid-turn pose */
  const u16 *h = m2_phdr + (((k << 1) + k + 1) << 3);
  short dr = (short)h[0], tipx = (short)h[6], tipy = (short)h[7];
  long x = S32(XP), y = S32(YP);
  u32 a = BUL + 12*b;
  S32(a) = (x & 0xFFFF0000L) + ((long)(face ? 3 : 2) << 16);   /* $0CF9: pistol +2 left, +3 right */
  V16(BDX + 2*b) = (u16)((short)(((x & 0xFFFF0000L) + ((long)tipx << 15) - S32(a)) >> 15));   /* keep the drawn position */
  V16(a + 4) = (u16)((y >> 16) + dr + tipy);
  V16(a + 6) = face ? 1 : (u16)-1;
  V16(a + 10) = (u16)(y >> 16);
  V16(BZ + 2*b) = V16(CROUCH) ? 20 : 37;
  V16(a + 8) = 1;
  V8(0xFF4150 + b) = (u8)V16(0xFF4144);                      /* the owner (agents.c) */
}


/* ---------------- enemies ---------------- */
static void en_setvel(u16 i, short dx, short dy){
  long vx = 0, vy = 0; short a;
  if (dx > 0) { for (a = 0; a < dx; a++) vx += UNIT7; }
  if (dx < 0) { for (a = 0; a > dx; a--) vx -= UNIT7; }
  if (dy > 0) { for (a = 0; a < dy; a++) vy += UNIT7; }
  if (dy < 0) { for (a = 0; a > dy; a--) vy -= UNIT7; }
  EL(i, E_VX) = vx; EL(i, E_VY) = vy;
}

/* ---------------- effects ($02:5FC0 spawn, $5FEB every tick) ---------------- */
#define FX(k,o) V16(FXS + 10*(k) + (o))
static void fx_spawn(u16 kind, short x, short z, short y){
  u16 k;
  if (V16(FXC) >= FXN) return;                              /* all slots taken */
  for (k = 0; k < FXN; k++) { if (FX(k, 0) == 0) break; }
  if (k >= FXN) return;                                     /* no free slot: no effect (as $5FCD) */
  u16 f = fx_list[kind << 4];
  if (f == 0xFFFF) return;
  V16(FXC) = V16(FXC) + 1;
  FX(k, 0) = kind + 1; FX(k, 2) = 1; FX(k, 4) = 7; FX(k, 6) = f; FX(k, 8) = (u16)x;
  V16(FXZY + 2*k) = (u16)(((u16)(u8)z << 8) | (u8)y);      /* z (high byte) and y (low byte) */
}
static void fx_step(void){                                  /* once per tick, all effects together ($5FEB): next word of each list */
  u16 k, left = V16(FXC);
  for (k = 0; k < FXN; k++) {
    if (left == 0) break;
    if (FX(k, 0) == 0) continue;
    left--;
    u16 p = FX(k, 2);
    u16 f = fx_list[((FX(k, 0) - 1) << 4) + p];
    if (f == 0xFFFF) { FX(k, 0) = 0; V16(FXC) = V16(FXC) - 1; continue; }
    FX(k, 6) = f; FX(k, 2) = p + 1;
  }
}

/* effects borrow the tile buffers of enemies that are not on screen (VRAM is full) */
/* Effects, objects and pickups borrow the tile buffers of enemy slots that are empty or off screen (VRAM is full).
   A buffer keeps its frame (FXB) until an enemy frame is uploaded into it (the V-int upload clears FXB), so a cached frame needs no
   test; the on-screen test of the enemies runs only when a frame has to be uploaded. Per-frame state: FXU used flags, FXF free flags,
   FXH free flags known, FXT tiles queued. */
#define FXU 0xFF0C80
#define FXF 0xFF0C90
#define FXH 0xFF0CA0
#define FXT 0xFF0CA2
#define FXCX 0xFF0CA4   /* camera in pixels, rounded up: screen x = 2 * byte x - FXCX (same as ((x << 16) - cam) >> 15) */
#ifndef FXTMAX
#define FXTMAX 64       /* sprite-frame tiles uploaded per frame at most */
#endif
#define FXNOBIG 0xFF0CA8  /* this frame: no buffer left for a big / small frame */
#define FXNOSM 0xFF0CAA
#define FXBIGT 0xFF0CAC  /* no big / small search before this frame (VBL) */
#define FXSMT  0xFF0CAE
#ifndef SHLATE
#define SHLATE 120      /* a frame later than this line before the shadow compositor keeps last frame's shadows */
#endif
#define FXCB 0xFF0CA6   /* camera in bytes (high word) */
static const u16 FXB0[4] = {0x5B0, 0x5D4, 0x5E1, 0x5ED};   /* small buffers (12 tiles): gaps after the enemy buffers, after the sprite table, and the unused hscroll area */
static void fx_begin(long cam){
  u16 i;
  V16(FXQ) = 0; V16(FXH) = 0; V16(FXT) = 0; V16(FXNOBIG) = 0; V16(FXNOSM) = 0;
  V16(FXCX) = (u16)((cam + 0x7FFFL) >> 15); V16(FXCB) = (u16)(cam >> 16);
  V32(FXU) = 0; V32(FXU + 4) = 0; V32(FXU + 8) = 0;     /* FXNB = 12 */
  (void)i;
}
typedef u32 (*fn6x)(u32,u32,u32,u32,u32,u32);
/* draws frame f (0-35 effects, 36-63 objects, 64-72 pickups) with its box's top left at line y - z, byte x (asm h_fxput; the slow
   path here puts a missing part into a free buffer) */
typedef u32 (*fn5z)(u32,u32,u32,u32,u32);

static void ob_spawn(u16 kind, short x, short z, short y);
static void en_fire0(u16 i, u16 t);
static void en_fire(u16 i, u16 t){            /* $5229 after the shot: 1 in 64 a voice */
  en_fire0(i, t);
  if (srnd() >= 0xFC00) snd_evoice(3);
}
static void en_fire0(u16 i, u16 t){
  u16 b;
  u16 st = EW(i, E_ST), ti = EW(i, E_TI);
  if (t >= 2) {                                   /* grenades, rockets: objects */
    u16 mi_ = st & 3;
    const u16 *tp_ = m3_tp + (ti << 4);
    short mx_ = (short)tp_[2 + 2*mi_], mz_ = (short)tp_[3 + 2*mi_], fx_ = 0, fz_ = 0, fy_ = 0;
    if (st & 1) { if (t < 4) fx_ = -10; } else { if (t == 2) fx_ = -6; }
    if (t == 3) { fz_ = -3; fy_ = -4; }
    ob_spawn(0x8000 | ((st & 1) ? 0x200 : 0x100) | t, (short)(EL(i, E_X) >> 16) + mx_ + fx_, mz_ + fz_, (short)(EL(i, E_Y) >> 16) + fy_);
    return;
  }
  for (b = 0; b < 8; b++) { if (V16(EBUL + 16*b + 8) == 0) break; }
  if (b == 8) return;
  { u16 es = 17; if (t) es = 18; snd_play(4, es); }          /* enemy shot types 0 / 1, template word 0 ($5ABA) */
  u16 mi = st & 3;
  const u16 *tp = m3_tp + (ti << 4);
  short mx = (short)tp[2 + 2*mi], mz = (short)tp[3 + 2*mi];
  u32 a = EBUL + 16*b;
  short fx = 0, fz = 0, fy = 0;               /* $1171 / $11B1 / $11D1 by shot type and facing */
  if (st & 1) { if (t < 2) fx = -8; else if (t < 4) fx = -10; } else { if (t == 2) fx = -6; }
  if (t == 3) { fz = -3; fy = -4; }
  if (t < 2) fx_spawn((st & 1) ? 8 : 7, (short)(EL(i, E_X) >> 16) + mx + ((st & 1) ? 0 : -5), mz + 4, (short)(EL(i, E_Y) >> 16) + fy);   /* $11F1 muzzle flash */
  S32(a) = (EL(i, E_X) & 0xFFFF0000L) + ((long)(mx + fx) << 16);
  V16(a + 4) = (u16)(mz + fz);              /* height above ground */
  if (st & 1) V16(a + 6) = 1; else V16(a + 6) = (u16)-1;
  V16(a + 10) = (u16)((EL(i, E_Y) >> 16) + fy);
  V16(a + 12) = t;
  V16(a + 14) = 0;    /* unused: shots live until 96 bytes left or 192 bytes right of the camera ($5B79) */
  V16(a + 8) = 1;
}

/* State changes follow the original ($02:4F6C): a request only works if the type has a script for that state. */
static u16 en_req(u16 i, u16 s){            /* 0 = done, 1 = no script for that state */
  u16 p = m3_sptr[EW(i, E_TI)*24 + s];
  if (p == 0xFFFF) return 1;
  EW(i, E_ST) = s; EW(i, E_SP) = p;
  return 0;
}
/* the usual fallback when the wanted state has no script: stand, facing as before ($02:4FD6) */
static void en_setstate(u16 i, u16 s){
  if (en_req(i, s)) en_req(i, s & 1);
}
/* $02:5554, used when a walk or shoot request fails: dive or get-up state (s&3)|8, else the other posture, else stand */
static void en_shootfb(u16 i){
  u16 s = EW(i, E_ST) & 3;
  if (!en_req(i, s | 8)) return;
  if (!en_req(i, s ^ 2)) return;
  en_req(i, s & 1);
}
/* random shot while walking ($02:5539): types with the idle-after-shot flag never do it */
static void en_chance_shot(u16 i){
  if (m3_tp[(EW(i, E_TI) << 4) + 13] != 0) return;
  if (rnd() >= 0xE800) en_shootfb(i);
}
static void en_rvert(u16 i){                /* $02:5591: vertical direction 0,0,0,0,+1,+1,-1,-1 */
  u16 r = rnd() & 7; short vd = 0;
  if (r >= 4) { vd = 1; if (r >= 6) vd = -1; }
  EW(i, E_VYD) = (u16)vd;
}
static u16 en_walkreq(u16 i, u16 s){       /* walk state request, with the original's failure path; returns 0 if it worked */
  if (en_req(i, s)) { en_shootfb(i); return 1; }
  return 0;
}
static void en_idleset(u16 i){              /* $02:550B: go idle for a random number of scripts */
  u16 r = rnd() & 15;
  if (r >= ((23 - vlev()) >> 1) + 1) r = 4;  /* ((23 - [$02:0000]) >> 1) + 1 (v with the difficulty) */
  EW(i, E_OP) = 7; EW(i, E_OPC) = (u16)(1 + r);
}

/* behaviour op at the end of a stand/walk script ($02:5288-$54FD) */
static void en_ai(u16 i){
  u16 ti = EW(i, E_TI);
  long ex = EL(i, E_X) >> 16, ey = EL(i, E_Y) >> 16;
  long px = S32(XP) >> 16, py = S32(YP) >> 16, cam = S32(CAM) >> 16;
  u16 st = EW(i, E_ST), f = st & 1, pos = st & 2;
  short opc = (short)EW(i, E_OPC);
  u16 op = EW(i, E_OP);
  u16 r;
  if (op == 0) {
    r = rnd();
    { u16 ac = m3_tp[(ti << 4) + 12];                                    /* AI row d * 3 + class, location 19 row 24 */
      u16 t1 = (u16)(65535 - aip(ac, 0) * 655), t3 = (u16)(t1 - aip(ac, 1) * 655);
      if (r >= t1) op = 1; else { if (r >= t3) op = 3; else op = 5; } }
    r = rnd();
    if (r >= 0xC000) op++;
    EW(i, E_OP) = op; EW(i, E_OPC) = (u16)-1; opc = -1;
  }
  long exc = ex < 0 ? 0 : ex;                   /* $5331: x clamped at 0 */
  long dx = px - exc, dy = py - ey, adx = dx, ady = dy;
  if (adx < 0) adx = -adx;
  if (ady < 0) ady = -ady;
  u16 face = 0; if (px >= exc) face = 1;        /* carry of px - x ($5344 / $55F0). */
  if (op == 1) {                            /* close in ($52E7) */
    boss_closein();                          /* $52F4 */
    short vd = 0;
    if (ady >= 4) { if (ey >= py) vd = -1; else vd = 1; }
    EW(i, E_VYD) = (u16)vd;
    if ((short)EW(i, E_WD) >= 0) {          /* after a door spawn: walk down, 4 scripts */
      EW(i, E_WD) = EW(i, E_WD) - 1; EW(i, E_VYD) = 1;
      en_walkreq(i, pos | 4 | face);
      return;
    }
    if (adx < 56 || (vd == 0 && adx < 90)) { EW(i, E_OP) = 5; EW(i, E_OPC) = (u16)-1; return; }
    en_walkreq(i, pos | 4 | face);
    return;
  }
  if (op == 2) {                            /* come on screen */
    long sx = ex - cam; if (sx < 0) sx = 0;
    if (sx >= 0x60) { if (en_walkreq(i, pos | 4) == 0) { en_rvert(i); en_chance_shot(i); } return; }
    if (sx < 0x20)  { if (en_walkreq(i, pos | 5) == 0) { en_rvert(i); en_chance_shot(i); } return; }
    if (rnd() >= 0xC000) en_idleset(i); else { EW(i, E_OP) = 1; EW(i, E_OPC) = (u16)-1; }
    return;
  }
  if (op == 3) {                            /* wander */
    if (opc < 0) {
      long d = ex - cam - 64; if (d < 0) d = -d;
      if (d >= 128) { EW(i, E_OP) = 1; EW(i, E_OPC) = (u16)-1; return; }
      if (en_walkreq(i, pos | 4 | (rnd() & 1)) == 0) { u16 c = 1; if (LW(9) != 19) c = (rnd() & 3) + 1; EW(i, E_OPC) = c; }   /* $5423 location 19: one script */
      return;
    }
    en_req(i, st); en_rvert(i);             /* same walk state again, new vertical direction */
    opc--;
    if (opc == 0) { EW(i, E_OP) = 0; EW(i, E_OPC) = (u16)-1; } else EW(i, E_OPC) = (u16)opc;
    return;
  }
  if (op == 4) {                            /* retreat to the screen */
    long sx = ex - cam;
    if ((u16)sx >= 0x70 && (u16)sx < 0xFFF0) { EW(i, E_OP) = 2; EW(i, E_OPC) = (u16)-1; return; }   /* $5446: unsigned, so far left also -> op 2 */
    if (sx < 0) sx = 0;
    { u16 rf = 0; if (sx >= 0x40) rf = 1;
      if (en_walkreq(i, pos | 4 | rf) == 0) { en_rvert(i); en_chance_shot(i); } }
    return;
  }
  if (op == 5 || op == 6) {                 /* shoot */
    if (opc < 0) {
      r = rnd() & 7;
      u16 maxs = aip(m3_tp[(ti << 4) + 12], 2);                       /* max shots of the AI row */
      if (r >= maxs) r = 0;
      opc = (short)(1 + r);
      EW(i, E_OPC) = (u16)opc;
    }
    if (V16(CROUCH) && pos == 0) {           /* target crouched ($55F0 carry, $5574): dive or go low first */
      if (en_req(i, 8 | f) == 0) return;
      if (en_req(i, 2 | f) == 0) return;
    }
    if (en_req(i, pos | 12 | face)) { en_shootfb(i); return; }
    EW(i, E_VYD) = 0;
    opc--;
    if (opc == 0) {
      if (m3_tp[(ti << 4) + 13] != 0) en_idleset(i);
      else { EW(i, E_OP) = 0; EW(i, E_OPC) = (u16)-1; }
    } else EW(i, E_OPC) = (u16)opc;
    return;
  }
  /* op 7: idle in the same posture */
  if (en_req(i, st & 3)) en_req(i, st & 1);
  EW(i, E_VYD) = 0;
  opc--;
  if (opc < 0) { EW(i, E_OP) = 0; EW(i, E_OPC) = (u16)-1; }
  else EW(i, E_OPC) = (u16)opc;
}

static const s8 NEXTST[24] = DISK(0x125F);   /* $02:125F */
static void en_next_state(u16 i){
  u16 st = EW(i, E_ST);
  if (st < 8) en_ai(i);
  else if (en_req(i, (u16)NEXTST[st])) en_req(i, st & 1);           /* fallback $1277 = state & 1 */
  if (en_req(i, EW(i, E_ST))) en_req(i, EW(i, E_ST) & 1);            /* the current state's script restarts ($4FCE) */
}

static u16 gnd(u16 k){ return ((const u8*)LT(9))[k & 511]; }    /* ground table $03:C000, built from the location record ($02:3D5C) */

/* $02:5074: move by (dx, dy) with the level limits and the ground table; returns the deltas actually made.
   air: blocked moves reverse the airborne velocities instead of stopping them. */
static void en_move(u16 i, short dx, short dy, u16 air, short *mx, short *my){
  short x = (short)(EL(i, E_X) >> 16), y = (short)(EL(i, E_Y) >> 16);
  short nx = x + dx;
  if (nx < 0) { if (nx < -50) nx = -50; }
  else if (nx >= LVR) nx = LVR - 1;
  u16 k = ((u16)nx >> 3) & 511;
  u16 top = gnd(k), g;
  g = gnd((k + 1) & 511); if (g > top) top = g;
  g = gnd((k + 2) & 511); if (g > top) top = g;
  g = gnd((k + 3) & 511); if (g > top) top = g;
  u16 lead = dx < 0 ? gnd(k) : gnd((k + 4) & 511);
  if ((short)(lead - 1) < y) x = nx;
  else if (air) EW(i, E_VXA) = (u16)(-(short)EW(i, E_VXA));
  if (dy != 0) {
    short ny = y + dy;
    if (dy < 0 && ny < (short)top) { ny = (short)top; if (air) EW(i, E_VYD) = (u16)(-(short)EW(i, E_VYD)); else EW(i, E_VYD) = 0; }
    if (ny >= LVB) ny = LVB;
    *my = ny - y;
  } else *my = 0;
  *mx = x - (short)(EL(i, E_X) >> 16);
}

static short en_hl(u16 i, u16 f){ u16 ti = EW(i, E_TI); return (short)m3_fh[(((ti << 5) + (ti << 3) + f) << 3)]; }
static short en_h88(u16 i){ return en_hl(i, EW(i, E_FR)) + (short)EW(i, E_Z); }        /* $88 */
static void en_set88(u16 i, short h){ EW(i, E_Z) = (u16)(h - en_hl(i, EW(i, E_FR))); }

/* air step $02:5619. Returns 1 when it landed and the script goes on this tick, 0 when the tick is done. */
static u16 en_air(u16 i){
  short mx, my;
  u16 sp = EW(i, E_SP), st = EW(i, E_ST);
  u8 b = m3_scr[sp];
  short h = en_h88(i);
  if (b < 0x40) EW(i, E_FR) = b;                 /* the frame drawn in the air is the byte at the pointer */
  short v = (short)EW(i, E_VZ);
  EW(i, E_VZ) = (u16)(v - 2);
  if ((u16)v < 2 && b < 0x80 && m3_scr[sp + 1] < 0x80) EW(i, E_SP) = sp + 1;
  short A = h + v;
  short hb = en_hl(i, EW(i, E_FR));
  u16 land = 0;
  if (A < 0 || A < hb) {
    h = hb;
    if (st >= 20) {
      short nv = (short)EW(i, E_VZ);
      if (nv < 0) {
        if (nv >= -8) land = 1;
        else {                                   /* bounce */
          EW(i, E_VZ) = (u16)(((u16)~nv) >> 2);
          EW(i, E_VXA) = (u16)(short)(s8)(u8)(((u16)EW(i, E_VXA)) >> 1);
          EW(i, E_VYD) = (u16)(short)(s8)(u8)(((u16)EW(i, E_VYD)) >> 1);
        }
      }
    } else land = 1;
  } else {
    h = A; if (h > (short)(EL(i, E_Y) >> 16)) h = (short)(EL(i, E_Y) >> 16);
  }
  en_set88(i, h);
  if (!land) {
    en_move(i, (short)EW(i, E_VXA), (short)EW(i, E_VYD), 1, &mx, &my);
    EL(i, E_X) = EL(i, E_X) + ((long)mx << 16); EL(i, E_Y) = EL(i, E_Y) + ((long)my << 16);
    return 0;
  }
  /* landing ($56BB): the script skips to its last byte before the end */
  sp = EW(i, E_SP);
  while (m3_scr[sp] < 0x80 && m3_scr[sp + 1] < 0x80) sp++;
  EW(i, E_SP) = sp;
  EW(i, E_AIR) = 0;
  if (st >= 20) {
    if (boss_landed(i)) return 0;                            /* location 19, the boss down for good ($56C6) */
    if (EW(i, E_HP) != 0) { EW(i, E_AIR) = (u16)-15; return 0; }   /* lies on the ground 16 ticks (-16, +1 this tick) */
    if (en_req(i, st + 2)) en_req(i, st & 1);
  }
  return 1;                                        /* SEC: the script goes on in the same tick */
}

/* one game tick of enemy i ($02:4F99) */
static void en_tick(u16 i){
  if ((short)EW(i, E_DLY) >= 0) { EW(i, E_DLY) = EW(i, E_DLY) - 1; return; }     /* hidden after a door spawn */
  u16 ti = EW(i, E_TI);
  EL(i, E_X) = (EL(i, E_X) + 0x8000L) & 0xFFFF0000L;
  EL(i, E_Y) = (EL(i, E_Y) + 0x8000L) & 0xFFFF0000L;
  EL(i, E_VX) = 0; EL(i, E_VY) = 0;
  short mx, my;
  short air = (short)EW(i, E_AIR);
  if (air < 0) {                                   /* knocked down and alive: lying ($56E2) */
    air++; EW(i, E_AIR) = (u16)air;
    if (air >= 0) { if (boss_lying(i) == 0) { EW(i, E_AIR) = 0; EW(i, E_DEAD) = 0; } }   /* the boss: the win ($594C) */   /* hit tests on again; the script end gets it up next tick */
    return;
  }
  if (air > 0) { if (en_air(i) == 0) return; }
  u16 n;
  for (n = 0; n < 12; n++) {
    u16 sp = EW(i, E_SP);
    u8 b = m3_scr[sp];
    u16 st = EW(i, E_ST);
    if (b >= 0x80) {
      if (st >= 22) { EW(i, E_ACT) = 0; return; }
      en_next_state(i);
      continue;
    }
    if (b == 0x40) {
      short dx = (signed char)m3_scr[sp + 1], vz = (signed char)m3_scr[sp + 2];
      EW(i, E_SP) = sp + 3;
      short h0 = en_hl(i, m3_scr[sp + 3] < 0x40 ? m3_scr[sp + 3] : EW(i, E_FR));    /* $58DD: height of the next frame */
      EW(i, E_AIR) = 1; EW(i, E_VXA) = (u16)dx; EW(i, E_VZ) = (u16)vz; EW(i, E_VYD) = 0;
      en_set88(i, h0);
      if (en_air(i) == 0) return;                  /* $4F99 again: the air step runs in the same tick */
      continue;
    }
    if (b > 0x40) { en_fire(i, b & 7); EW(i, E_SP) = sp + 1; continue; }
    /* a frame: consumes the tick */
    EW(i, E_FR) = b; EW(i, E_SP) = sp + 1; EW(i, E_Z) = 0;
    short dx = 0, dy = 0;
    if (st >= 4 && st < 8) {
      dx = (short)m3_tp[ti << 4];
      if ((st & 1) == 0) dx = -dx;
      short vd = (short)EW(i, E_VYD);
      if (vd > 0) dy = (short)m3_tp[(ti << 4) + 1];
      if (vd < 0) dy = -(short)m3_tp[(ti << 4) + 1];
    } else if (st >= 16 && st < 20) {              /* recoil: pushed away from the facing, 3, 2, 1, 0 */
      dx = (short)EW(i, E_VXA); EW(i, E_VXA) = (u16)(dx - 1);
      if (st & 1) dx = -dx;
    }
    en_move(i, dx, dy, 0, &mx, &my);
    en_setvel(i, mx, my);
    return;
  }
}

static const u8 HPT[24] = DISK(0x1241);           /* $02:1241 */
static const u16 SCT[9] = {50,100,150,200,250,300,350,400,450};   /* index class + d */                                     /* $02:1211, difficulty 0 + class (decimal) */
static const u16 SCT10[9] = {5,10,15,20,25,30,35,40,45};
#define TPHP(ti) (m3_tp[((ti) << 4) + 14])       /* HP class (m3_data word 14) */
#define TPSC(ti) (m3_tp[((ti) << 4) + 15])       /* score class (m3_data word 15) */

/* a player shot hit enemy i ($02:5773-$580F); damage 1 (pistol) */
static void pk_drop(u16 i);
static void en_hit(u16 i, u16 dmg){
  short hp = (short)EW(i, E_HP) - (short)dmg; if (hp < 0) hp = 0;
  EW(i, E_HP) = (u16)hp;
  u16 st = EW(i, E_ST), f = st & 1;
  u16 sc = 0; if (sc_ok(EW(i, E_TI))) sc = SCT[TPSC(EW(i, E_TI)) + diffd()];   /* score class -1 (E19) scores nothing */
  if (hp > 0) {
    snd_evoice(1);                                           /* $57AE */
    EW(i, E_VXA) = 3;
    if (sc_ok(EW(i, E_TI))) V16(SCORE) = V16(SCORE) + SCT10[TPSC(EW(i, E_TI)) + diffd()];   /* kill score >> 4 in BCD = /10 */
    if (en_req(i, 16 + (st & 3))) en_req(i, f);
    return;
  }
  short hold = en_h88(i);
  { u16 r = srnd(), n = 1; if (r >= 0xC000) n = 2; snd_evoice(n); }          /* $57E2 */
  EW(i, E_DEAD) = 1;
  EW(i, E_AIR) = 1; EW(i, E_VZ) = 6; EW(i, E_VYD) = 0;
  EW(i, E_VXA) = f ? (u16)-2 : 2;
  V16(SCORE) = V16(SCORE) + sc;
  V16(KILLS) = V16(KILLS) + 1;
  pk_drop(i);
  V16(QUOTA) = V16(QUOTA) - 1;
  if (en_req(i, 20 | f)) en_req(i, f);
  { u8 b = m3_scr[EW(i, E_SP)]; (void)hold; if (b < 0x40) en_set88(i, en_hl(i, b)); }   /* $58DD: $88 = height of the script's first frame; the old frame stays drawn this tick */
  EL(i, E_VX) = 0; EL(i, E_VY) = 0;
}
#define en_kill(i) en_hit((i), 1)

static const s16 DSEQ[64] = DISKW(0x3615);         /* closing, types >= 11 */
static void door_open(u16 d){            /* $02:6082 */
  short st = (short)V16(DSTEP + 2*d);
  if (st < 0) st = 0;
  else if (V16(DDIR + 2*d) != 0) st = 0x18 - st;
  V16(DSTEP + 2*d) = (u16)st; V16(DDIR + 2*d) = 0;
}
static void door_tick(void){             /* $02:6141, once per tick */
  u16 d, nd = door_tab[0];
  long cam = S32(CAM) >> 16;
  for (d = 0; d < nd; d++) {
    const u16 *t = door_tab + 1 + 7*d;
    short st = (short)V16(DSTEP + 2*d);
    u16 want = 0xFFFF;
    while (st >= 0) {
      u16 dir = V16(DDIR + 2*d);
      u16 k = (u16)st >> 1;
      if (t[0] >= 11) k += 16;
      if (dir & 0x7FFF) k += 32;
      s16 a = k < 64 ? DSEQ[k] : 0;
      if (a < 0) {
        if (dir & 0x8000) { want = (u16)a & 0xFF; break; }       /* held open: the end word's frame */
        if (dir != 0) { st = -1; break; }                       /* closed again: idle */
        V16(DDIR + 2*d) = 1; st = 0; continue;                  /* fully open: start closing in the same tick */
      }
      st += 2; want = (u16)a & 0xFF; break;
    }
    V16(DSTEP + 2*d) = (u16)st;
    long sx = (long)t[1] - cam;
    if (sx < -32 || sx >= 128) want = 0xFFFF;                    /* off screen: not drawn */
    V16(DWANT + 2*d) = want;
  }
}
/* $02:60E6: the last door on screen (not the exit door) opens; returns x0 or -1 */
static short door_pick(u16 *dly, short *y){
  short d;
  long cam = S32(CAM) >> 16;
  for (d = (short)door_tab[0] - 1; d >= 0; d--) {
    const u16 *t = door_tab + 1 + 7*d;
    long sx = (long)t[1] - cam;
    if (sx < -32 || sx >= 128) continue;
    door_open((u16)d);
    if (t[0] >= 11) { *y = (short)t[2] + 66; *dly = 8; return (short)t[1] + 13; }
    *y = (short)t[2] + 68; *dly = 4; return (short)t[1] + 9;
  }
  return -1;
}
/* one enemy of a spawn round ($02:4E8E-$4F68) */
static void en_spawn(void){
  short i;
  for (i = 7; i >= 0; i--) { if (EW(i, E_ACT) == 0) break; }   /* highest free slot */
  if (i < 0) return;
  long cam = S32(CAM) >> 16;
  short x, y = LVB; u16 dly = 0xFFFF, wd = 0xFFFF;
  short dx0 = -1;
  if (rnd() < 0x5000) dx0 = door_pick(&dly, &y);
  if (dx0 >= 0) {
    u16 w = m3_tp[(EW(i, E_TI) << 4) + 10];       /* width of the type that last used this slot */
    x = (short)(((u16)(2*dx0) - w) >> 1); wd = 3;
  } else {
    u16 r = rnd(), k = r & 31;
    { u16 ne = 0; if (V16(HITRULE) == 0) { if (V16(0xFFE04C) == 0) ne = p2_nearend(); }   /* 1 near the start, 2 near the end */
      if (ne == 1) r |= 0x8000; if (ne == 2) r &= 0x7FFF; }
    if (r & 0x8000) x = (short)(cam + 161 + k);
    else { x = (short)(cam - 64 - k); if (cam >= (long)k) x++; }
    y = LVB; dly = 0xFFFF;
  }
  u16 ti;
  for (;;) {                                   /* $0F6B thresholds of the location's type slots; empty slot -> draw again */
    u16 r = rnd(), s;
    for (s = 0; s < 3; s++) if (r >= LW(13 + s)) break;
    if (s < 3 && LW(10 + s) != 0xFFFF) { ti = LW(10 + s); break; }
  }
  EW(i, E_ACT) = 1; EW(i, E_TI) = ti;
  EL(i, E_X) = (long)x << 16; EL(i, E_Y) = (long)y << 16;
  EL(i, E_VX) = 0; EL(i, E_VY) = 0;
  EW(i, E_HP) = HPT[(diffd() << 2) + TPHP(ti)]; EW(i, E_OP) = 1; EW(i, E_OPC) = (u16)-1;
  EW(i, E_AIR) = 0; EW(i, E_Z) = 0; EW(i, E_DEAD) = 0; EW(i, E_VYD) = 0; EW(i, E_UP) = 0xFFFF; EW(i, E_BNC) = 0;
  EW(i, E_DLY) = dly; EW(i, E_WD) = wd;
  en_setstate(i, (rnd() & 1));
  EW(i, E_FR) = 0;
}


/* ---------------- objects ($02:5A0D spawn, $5ACD update, $5709 / $4D1C hit tests, $5C5D explosions) ----------------
   The pistol / machine gun shots and the enemies' type 0/1 shots stay in hot.s (BUL / EBUL); everything else is an object here.
   Fields: 0 kind (0 free; bit 15 enemy; bit 8 right; low byte type), 2 x, 4 z, 6 y, 8 vx, 10 vz, 12 template, 14 motion index,
   16 anim index, 18 explosion countdown ($29AC), 20 hw, 22 hd, 24 drawn frame, 26 x last tick, 28 impact (0 none, 0xFFFF pass), 30 dmg idx */
#define OW(k,o) V16(OB + 32*(k) + (o))
static const u16 PDMG[7] = {25, 80, 200, 300, 400, 500, 750};    /* $0AEF (BCD there): damage to the player by damage index */
static const u16 EDMG[6] = DISKW(0x10F9);                 /* $10F9: damage to an enemy */
static const u16 EKB[6] = DISKW(0x1105);                  /* $1105: knock-back table half (byte offset) */
static void ob_spawn(u16 kind, short x, short z, short y){
  u16 k;
  for (k = 0; k < OBN; k++) { if (OW(k, 0) == 0) break; }
  if (k >= OBN) return;                                     /* none free: no shot ($5A1A) */
  u16 ti = ((kind & 7) << 1);                               /* bits 8-9 = 1 + facing right (0x100 left, 0x200 right) */
  if (kind & 0x8000) ti += 16;
  if (kind & 0x200) ti += 1;
  const u16 *t = ob_tmpl + (ti << 4);
  if (t[0] == 0xFFFF && t[1] == 0) return;                  /* no template */
  V16(OBC) = V16(OBC) + 1;
  OW(k, 0) = kind; OW(k, 2) = (u16)x; OW(k, 4) = (u16)z; OW(k, 6) = (u16)y; OW(k, 26) = (u16)x;
  OW(k, 12) = ti; OW(k, 18) = 0; OW(k, 20) = t[8]; OW(k, 22) = t[9]; OW(k, 30) = t[7];
  OW(k, 16) = t[11]; OW(k, 28) = t[12]; OW(k, 14) = t[13];
  if (t[13] == 0) { OW(k, 8) = t[14]; OW(k, 10) = t[15]; }  /* ballistic */
  OW(k, 24) = 0xFFFF;
  V8(0xFF4154 + k) = (u8)V16(0xFF4144);                      /* the owner (agents.c) */
  snd_obspawn(k, t);                                         /* $5ABA / $5AC5 */
}
/* $5C5D: the object becomes an explosion: countdown, hurt box, its effects */
static void ob_explode(u16 k){
  const u16 *l = ob_lists + OW(k, 28);
  OW(k, 18) = l[0]; OW(k, 20) = l[1]; OW(k, 22) = l[2];
  short x = (short)OW(k, 2) + (short)ob_tmpl[(OW(k, 12) << 4) + 10], z = (short)OW(k, 4), y = (short)OW(k, 6);
  l += 4;
  const u16 *rt = ob_rnd;
  while (l[0] != 0xFFFF) {
    short dx = (short)l[1], dz = (short)l[2], rx = 0, rz = 0;
    if (l[0] & 0x8000) { rx = (short)rt[(rnd() >> 1) & 15]; rz = (short)rt[(rnd() >> 1) & 15]; }
    fx_spawn(l[0] & 0xFF, x + dx + rx, z + dz + rz, y);
    l += 3;
  }
  snd_obboom(k);                                             /* $5CE1 */
  if ((short)ob_lists[OW(k, 28) + 3] >= 0) flash_start();   /* $DAA2 white flash */
}
/* $5C4F: impact. Returns 1 when it exploded (SEC), 0 otherwise; frees the object unless it passes through (impact -1) */
static u16 ob_impact(u16 k){
  u16 im = OW(k, 28);
  if (im == 0) { OW(k, 0) = 0; V16(OBC) = V16(OBC) - 1; return 0; }
  if (im == 0xFFFF) return 0;
  ob_explode(k);
  return 1;
}
/* explosion or exploding hit on an enemy ($5812): damage, knock-back, knocked down even with HP left */
static void en_blast(u16 i, u16 idx){
  short hp = (short)EW(i, E_HP) - (short)EDMG[idx]; if (hp < 0) hp = 0;
  EW(i, E_HP) = (u16)hp;
  u16 off = EKB[idx] >> 1, r = (rnd() >> 1) & 7, r2 = (rnd() >> 1) & 7;
  u16 st = EW(i, E_ST), f = st & 1;
  EW(i, E_VXA) = ob_kb[off + r]; EW(i, E_VYD) = ob_kb[32 + off + r]; EW(i, E_VZ) = ob_kb[16 + off + r2];
  EW(i, E_DEAD) = 1; EW(i, E_AIR) = 1;
  snd_evoice(2);                                             /* $5868 */
  if (hp == 0) {
    if (sc_ok(EW(i, E_TI))) V16(SCORE) = V16(SCORE) + SCT[TPSC(EW(i, E_TI)) + diffd()];
    V16(KILLS) = V16(KILLS) + 1;
    pk_drop(i);
    V16(QUOTA) = V16(QUOTA) - 1;
  }
  if (en_req(i, 20 | f)) en_req(i, f);
  EL(i, E_VX) = 0; EL(i, E_VY) = 0;
}
/* player-owned objects against the enemies ($5709, run here once per object tick for every enemy) */
static void ob_hit_enemies(u16 k){
  u16 i, ex = OW(k, 18);
  short ox = (short)OW(k, 2) + (short)ob_tmpl[(OW(k, 12) << 4) + 10], oz = (short)OW(k, 4), oy = (short)OW(k, 6);
  short hw = (short)OW(k, 20), hd = (short)OW(k, 22);
  const u16 *en = (const u16*)(ENB - 64), *tp = m3_tp + 10;
  for (i = 0; i < 8; i++) {
    en += 32;                                               /* slot i by pointer */
    if (en[E_ACT >> 1] == 0) continue;
    if (en[E_DEAD >> 1]) continue;
    if ((short)en[E_DLY >> 1] >= 0) continue;
    u16 ti = en[E_TI >> 1], w = tp[(u16)(ti << 4)];
    short d = ox - ((short)en[E_X >> 1] + (short)(w >> 1));
    if (d < -(hw + 5)) continue;
    if (d > hw + 3) continue;
    short e = oy - (short)en[E_Y >> 1];
    short ae = e; if (ae < 0) ae = -ae;
    if (ae > hd) continue;
    if (ex == 0) {
      short h = en_h88(i);
      if (V16(HITRULE) == 0) { if (m3_fh[(((ti << 5) + (ti << 3) + EW(i, E_FR)) << 3) + 7] & 1) h = 40; }   /* every crouched shot hits (tazer z 23, bazooka 29), every standing one misses (machine gun 35) */
      short zz = oz + 4; if (ae == hd) zz++;
      if (zz >= h - 4 + (short)(w & 1)) continue;
      if (hw == 0) continue;
      if (ob_impact(k)) { en_blast(i, OW(k, 30)); }
      else en_hit(i, EDMG[OW(k, 30)]);
      if (OW(k, 0) == 0) return;
    } else en_blast(i, OW(k, 30));
  }
}
/* enemy-owned objects against the player ($4D1C) */
static void ob_hit_player1(u16 k){                          /* the agent in place (agents.c p2_obhit) */
  if (V16(DEAD)) return;
  if (kd_safe()) return;                                     /* thrown or lying: no hits ($4CFD) */
  short px = (short)(S32(XP) >> 16), py = (short)(S32(YP) >> 16);
  short d = (short)OW(k, 2) + (short)ob_tmpl[(OW(k, 12) << 4) + 10] - (px + 7);
  short hw = (short)OW(k, 20), hd = (short)OW(k, 22);
  if (d < -hw) return;
  if (d >= hw) return;
  short e = (short)OW(k, 6) - py;
  if (e < 1 - hd) return;
  if (e > hd) return;
  if (OW(k, 18) == 0) {
    short h = 55; if (V16(CROUCH)) h = 38;
    if ((short)OW(k, 4) >= h - 8) return;
    if (ob_impact(k)) return;                             /* exploded: it hurts from the next tick on as an explosion */
  }
  short hp = (short)V16(HEALTH) - (short)PDMG[OW(k, 30)];
  if (hp < 0) hp = 0;
  V16(HEALTH) = (u16)hp;
  snd_play(4, 3);                                            /* $4B4E hit */
  if (hp > 0) { if (OW(k, 18)) kd_throw(OW(k, 30), d); else kd_stagger(); }   /* $4AE3 throw / $4ABD stagger (game.c; a kill: the port's death) */
  if (OW(k, 18)) OW(k, 20) = 0;                             /* the port lets one explosion hurt the player once */
}
static void ob_tick(long cam){
  u16 k, left = V16(OBC);
  for (k = 0; k < OBN; k++) {
    if (left == 0) break;
    u16 kind = OW(k, 0);
    if (kind == 0) continue;
    left--;
    OW(k, 26) = OW(k, 2);
    if (OW(k, 18)) {                                        /* explosion: countdown, then freed; hurts while it lasts */
      u16 c = OW(k, 18) - 1; OW(k, 18) = c;
      if (c == 0) { OW(k, 0) = 0; V16(OBC) = V16(OBC) - 1; continue; }
      p2_obhit(k, kind);                                     /* every agent, friendly fire (agents.c) */
      continue;
    }
    /* hits first, where the object is now: in the original the player ($4686, test $4D1C) and the enemies ($4F8B, test $5709)
       run before the objects move ($5ACD), so a new shot is tested at its spawn position. */
    p2_obhit(k, kind);                                       /* every agent, friendly fire (agents.c) */
    if (OW(k, 0) == 0) continue;                           /* used up by the hit */
    if (OW(k, 18)) continue;                               /* exploded on the hit: the explosion runs from the next tick */
    const u16 *t = ob_tmpl + (OW(k, 12) << 4);
    { u16 a = OW(k, 16);                                    /* animation: next word each tick, -1 restarts the list ($5B98) */
      if (a != 0xFFFF) { OW(k, 24) = a; a++; if (ob_lists[a] & 0x8000) a = t[11]; OW(k, 16) = a; } }
    if (t[2] != 0xFFFF) fx_spawn(t[2], (short)OW(k, 2) + (short)t[3], (short)OW(k, 4) + (short)t[4], (short)OW(k, 6));   /* trail $5BE7 */
    u16 mi = OW(k, 14);
    short x = (short)OW(k, 2);
    if (mi) {                                               /* motion list: x += word, the index stays on the last word */
      x += (short)ob_lists[mi];
      if (ob_lists[mi + 1] != 0) OW(k, 14) = mi + 1;
      OW(k, 2) = (u16)x;
    } else {                                                /* ballistic ($5C02) */
      x += (short)OW(k, 8); OW(k, 2) = (u16)x;
      short vz = (short)OW(k, 10); OW(k, 10) = (u16)(vz - 2);
      short z = (short)OW(k, 4) + vz;
      if (z < 12) { OW(k, 4) = 12; ob_impact(k); continue; }
      if (z >= (short)OW(k, 6)) z = (short)OW(k, 6) - 1;
      OW(k, 4) = (u16)z;
    }
    /* wall test ($5B12): street top over two ground entries, minus the clearance */
    { u16 g = ((u16)x >> 3) & 511; u8 a = gnd(g), b2 = gnd(g + 1); if (b2 > a) a = b2;
      short top = (short)a - (short)t[6];
      if (top > (short)OW(k, 6)) {
        if (mi) { if (OW(k, 28) == 0xFFFF) OW(k, 28) = 0; ob_impact(k); continue; }
        short v = -(short)OW(k, 8);                         /* ballistic: bounces back at half speed */
        OW(k, 8) = (u16)(short)(signed char)(u8)((u16)v >> 1); OW(k, 2) = (u16)(x + (v << 1)); }
    }
    short sx = (short)((((long)(short)OW(k, 2) << 16) - cam) >> 16);
    if (mi) { if (sx < -96) { snd_obstop(k); OW(k, 0) = 0; V16(OBC) = V16(OBC) - 1; continue; } if (sx >= 192) { snd_obstop(k); OW(k, 0) = 0; V16(OBC) = V16(OBC) - 1; continue; } }
  }
}

/* ---------------- HUD: panel texts typed in, weapon icon with the ammo gauge, 6-digit score ----------------
   VRAM: text tiles $C8-$D7 (window rows 14-15, columns 32-39), icon $D8-$E3 (rows 10-11, columns 33-38), score $E4-$FE (plane B rows
   22-24, columns 2-10: three digit pairs of 9 tiles). The text is composed in RAM (HTB) and sent by DMA; icon variants and digit pairs
   come straight from ROM. */
#define hud_img ((const u8*)gptr[44])
#define hud_lay ((const u8*)gptr[45])
#define hud_layo ((const u16*)gptr[46])
#define hud_txb ((const u32*)gptr[47])
#define hud_ico ((const u8*)gptr[48])
#define hud_sc ((const u8*)gptr[49])
#define HTB   htb_of()   /* the agent in place: player 2 has his own */
static u32 htb_of(void){ if (V16(0xFF4144)) return 0xFF5400UL; return 0xFF5800UL; }
#define HTID  (agb + 0x0CC0)      /* text shown (0xFFFF none) */
#define HTPOS (agb + 0x0CC2)      /* next character (index into its layout) */
#define HTPH  (agb + 0x0CC4)      /* 0 cursor blinking before typing, 1 typing, 2 done */
#define HTT   (agb + 0x0CC6)      /* ticks in this phase */
#define HTPEND (agb + 0x0CC8)     /* text waiting while one is typed (0xFFFF none) */
#define HUDREQ 0xFF0CCA     /* V-int uploads: bit 0 text, bit 1 icon, bits 2-4 score pairs */
#define HICW  0xFF0CCC      /* icon shown: weapon*14 + variant (0xFFFF = none yet) */
#define HCX   (agb + 0x0CCE)      /* cursor x (panel column) and line, 0xFFFF = none */
#define HCL   (agb + 0x0CD0)
#define SCD   (agb + 0x0CD2)      /* score: 6 decimal digits, most significant first (bytes) */
#define SCP   0xFF0CD8      /* digit pairs shown (3 words, 0xFFFF = none yet) */
#define SCTK  0xFF0CDE      /* tick counter for adding the pending score ($E793: every 8th call) */
#define HLASTH (agb + 0x0CE0)     /* health last frame (for the low-health text) */
#define HBLK  0xFF0CE2      /* tick counter for the icon blink */
#define DFADES 0xFF0CF8     /* fade step last sent to CRAM */
#define HTX   0xC8
#define HICT  0xD8
#define HSCT  0xE4
typedef u32 (*fn7y)(u32,u32,u32,u32,u32,u32,u32);
static const u8 HONES[8] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}, HZERO[8] = {0,0,0,0,0,0,0,0};
static void hud_cursor(u16 on){                               /* the typing cursor: 3 pixels on the bottom row of the glyph line */
  u16 x = V16(HCX), l = V16(HCL), w = 3;
  if (x == 0xFFFF) return;
  if (x + 3 > 62) w = 62 - x;
  if (V16(0xFF4144)) p2_tmark(x, w, 5 + 5*l, 5 + 5*l);
  ((fn7y)(hot_code + 4*19))((u32)HTB, (u32)(on ? HONES : HZERO), 0, (u32)w, (u32)x, (u32)(105 + 5*l), 1);
}
static void hud_char(u16 id, u16 pos){                        /* reveal one character's columns from the text's final picture */
  const u8 *e = hud_lay + (hud_layo[id] + pos) * 3;
  u16 l = e[0], x0 = e[1], w = e[2], r, x;
  const u8 *im = hud_img + id * 98;
  (void)r; (void)x;
  if (V16(0xFF4144)) p2_tmark(6 + x0, w, 2 + 5*l, 5 + 5*l);
  ((fn7y)(hot_code + 4*19))((u32)HTB, (u32)(im + (5*l) * 7), (u32)x0, (u32)w, (u32)(6 + x0), (u32)(102 + 5*l), 4);
}
static void hud_curpos(u16 id, u16 pos){                      /* cursor after character pos - 1 (or at the start) */
  const u8 *e = hud_lay + (hud_layo[id] + pos) * 3;
  if (pos == 0) { V16(HCX) = 6 + e[1]; V16(HCL) = e[0]; return; }
  const u8 *p = e - 3;
  if (e[0] != 255 && e[0] != p[0]) { V16(HCX) = 6 + e[1]; V16(HCL) = e[0]; return; }   /* next char starts a new line */
  V16(HCX) = 6 + p[1] + p[2] + 1; V16(HCL) = p[0];
}
static void hud_clear(void){
  if (V16(0xFF4144)) p2_tclear();
  ((fn3x)(hot_code + 4*18))((u32)HTB, (u32)hud_txb, 128);
}
static void hud_text(u16 id){                                 /* HUD message $01nn ($CD2F); waits while another text is being typed */
  if (id == V16(HTID)) return;                                /* the same text: dropped ($CA0B) */
  if (V16(HTID) == 100) return;                               /* the ammo drop's countdown stays (save.c) */
  if (V16(HTPH) < 2) { if (V16(HTID) != 0xFFFF) { V16(HTPEND) = id; return; } }
  hud_clear();
  V16(HTID) = id; V16(HTPOS) = 0; V16(HTPH) = 0; V16(HTT) = 0;
  hud_curpos(id, 0);
  hud_tdirty();
}
static void hud_text_now(u16 id){                             /* drawn complete (location start) */
  u16 p = 0;
  hud_clear();
  while (hud_lay[(hud_layo[id] + p) * 3] != 255) { hud_char(id, p); p++; }
  V16(HTID) = id; V16(HTPOS) = p; V16(HTPH) = 2; V16(HTT) = 0; V16(HCX) = 0xFFFF; V16(HTPEND) = 0xFFFF;
  hud_tdirty();
}
static void hud_icon(void);
static void hud_score(void);
static void hud_tick(void){                                   /* once per tick */
  V16(HBLK) = V16(HBLK) + 1;
  hud_ttext();
  hud_tick2();
}
static void hud_ttext(void){                                  /* the typing of the agent in place (agents.c runs it for player 2) */
  u16 id = V16(HTID), t = V16(HTT) + 1;
  V16(HTT) = t;
  if (id != 0xFFFF) {
    u16 ph = V16(HTPH);
    if (ph == 0) {                                            /* the cursor blinks about 8 ticks before the first letter */
      hud_cursor((t & 1) == 0);
      if (t >= 8) { hud_cursor(0); V16(HTPH) = 1; V16(HTT) = 0; }
      hud_tdirty();
    } else if (ph == 1) {                                     /* one character a tick, cursor after it */
      u16 p = V16(HTPOS);
      hud_cursor(0);
      hud_char(id, p); p++;
      snd_play(4, 0);                                       /* $CF10: the original blips at the cursor blinks before the text, not at the letters; one a letter here by choice */
      V16(HTPOS) = p;
      hud_curpos(id, p);
      if (hud_lay[(hud_layo[id] + p) * 3] == 255) { V16(HTPH) = 2; V16(HTT) = 0; }
      hud_cursor(1);
      hud_tdirty();
    } else {
      if (V16(HCX) != 0xFFFF) { if (t >= 24) { hud_cursor(0); V16(HCX) = 0xFFFF; } else hud_cursor((t & 1) == 0); hud_tdirty(); }   /* blinks for 23 ticks ($CF7D), then gone */
      if (V16(HTPEND) != 0xFFFF) { u16 n = V16(HTPEND); V16(HTPEND) = 0xFFFF; hud_text(n); }
      else if (V16(HITRULE) == 0 && t >= 13 && hud_stale(id)) { hud_clear(); V16(HTID) = 0xFFFF; V16(HCX) = 0xFFFF; hud_tdirty(); }   /* SEGA 32X rules */
    }
  }
}
static void hud_tick2(void){
  /* score: the pending points ($E787) go into the total every 8th tick ($E793) */
  u16 c = V16(SCTK) + 1; if (c >= 8) c = 0;
  V16(SCTK) = c;
  if (c == 0) sc_add();
  hud32_tick();
  snd_hud_tick();
  hud_icon();
}
static void sc_add(void){                                   /* the agent in place (agents.c runs it for player 2) */
  {
    u16 v = V16(SCORE);
    if (v) {
      pts_note(v);                                           /* the points right of the score ($E5CB, agents.c) */
      u16 k, cy = 0;
#define dg ((volatile u8*)0xFF0D40)   /* six digits */
      for (k = 0; k < 6; k++) dg[k] = 0;
      while (v >= 10000) { v -= 10000; dg[1]++; }
      while (v >= 1000) { v -= 1000; dg[2]++; }
      while (v >= 100) { v -= 100; dg[3]++; }
      while (v >= 10) { v -= 10; dg[4]++; }
      dg[5] = (u8)v;
      for (k = 6; k > 0; k--) {
        u16 s2 = V8(SCD + k - 1) + dg[k - 1] + cy; cy = 0;
        if (s2 >= 10) { s2 -= 10; cy = 1; }
        V8(SCD + k - 1) = (u8)s2;
      }
      if (cy) { for (k = 0; k < 6; k++) V8(SCD + k) = 9; }  /* cap 999999 */
#undef dg
      V16(SCORE) = 0;
      hud_score();
    }
  }
}
static u16 sc_dig(u16 i){                                   /* digit i of the total, 10 (blank) past the last one */
  if (i >= 6) return 10;
  return V8(SCD + i);
}
static void hud_icon(void){                                   /* icon variant from the weapon and its ammo */
  if (V16(0xFF4144)) return;                                 /* not for player 2 (agents.c draws his panel) */
  u16 s = V16(WCUR), wp = V16(WSLOT + 2*s), am = V16(WAMMO + 2*s), v;
  if (wp > 6) wp = 0;
  if (am == 0) v = 0; else { v = (am >> 3) + 1; if (v > 12) v = 12; }   /* green rows = ammo / 8 + 1, all red at 0 */
  if (am < 32) { if (V16(HBLK) & 1) v = 13; }               /* below 32 the icon blinks, a tick on and a tick off */
  v = wp * 14 + v;
  if (v != V16(HICW)) { V16(HICW) = v; V16(HUDREQ) = V16(HUDREQ) | 2; }
  hud_minis();
}
static void hud_score(void){                                  /* score: left-aligned digits, blank after the last one */
  if (V16(0xFF4144)) return;                                 /* not for player 2 (agents.c draws his panel) */
  u16 k, first = 5;
  for (k = 0; k < 5; k++) { if (V8(SCD + k) != 0) { first = k; break; } }
  for (k = 0; k < 3; k++) {
    u16 pa = sc_dig(first + (k << 1)), pb = sc_dig(first + (k << 1) + 1);
    u16 pr = pa * 11 + pb;
    if (pr != V16(SCP + 2*k)) { V16(SCP + 2*k) = pr; V16(HUDREQ) = V16(HUDREQ) | (4 << k); }
  }
}
static void hud_frame(void){                                  /* every frame: only the health check */
  /* $4DCD: damage that leaves the health under 1000 shows WARNING / HEALTH LOW */
  u16 h = V16(HEALTH);
  if (h < V16(HLASTH)) { if (h < 1000) hud_text(2); }
  V16(HLASTH) = h;
}
static void hud_vint(void){                                   /* V-int: the requested uploads */
  u16 r = V16(HUDREQ), k;
  if (V16(DFADE) != V16(DFADES)) { V16(DFADES) = V16(DFADE); if (V16(DFADE)) dma_cram(DPALF, 64); }   /* death fade */
  p2_vint();                                                 /* player 2 panel, score; player 1 out (agents.c) */
  pts_vint();                                                /* points right of the scores (agents.c) */
  r = V16(HUDREQ);
  if (r == 0) return;
  if (r & 1) dma_vram(0xFF5800, HTX << 5, 256);           /* player 1's text buffer */
  if (r & 2) dma_vram((u32)hud_ico + (u32)V16(HICW) * 384, HICT << 5, 192);
  if (r & 32) dma_vram(0xFF5C00, 0x410 << 5, 256);
  for (k = 0; k < 3; k++) { if (r & (4 << k)) dma_vram((u32)hud_sc + (u32)V16(SCP + 2*k) * 288, (u16)((HSCT + 9*k) << 5), 144); }
  V16(HUDREQ) = 0;
}
static void hud_init(void){                                   /* name tables of the three areas, then the start text */
  u16 r, c;
  for (r = 0; r < 2; r++) { VDPC32 = vcmd_w(0xD040 + ((14 + r) << 7)); for (c = 0; c < 8; c++) VDPD16 = 0xC000 | (HTX + (r << 3) + c); }
  for (r = 0; r < 2; r++) { VDPC32 = vcmd_w(0xD040 + ((10 + r) << 7) + 2); for (c = 0; c < 6; c++) VDPD16 = 0xC000 | (HICT + r*6 + c); }
  for (r = 0; r < 3; r++) {
    VDPC32 = vcmd_w(0xE000 + ((22 + r) << 7) + 4);
    u16 p; for (p = 0; p < 3; p++) { for (c = 0; c < 3; c++) VDPD16 = 0x4000 | (HSCT + p * 9 + r*3 + c); }
  }
  for (c = 0; c < 6; c++) V8(SCD + c) = 0;
  V16(HTID) = 0xFFFF; V16(HTPEND) = 0xFFFF; V16(HICW) = 0xFFFF; V16(HCX) = 0xFFFF;
  V16(SCP) = 0xFFFF; V16(SCP + 2) = 0xFFFF; V16(SCP + 4) = 0xFFFF; V16(SCTK) = 0; V16(HLASTH) = 4280;
  hud_text_now(0);
  hud32_init();
  hud_icon(); hud_score();
}

/* ---------------- pickups ($588A drop, $5D7D spawn, $5E9D update, $4CC8 / $5E09 collect) ---------------- */
#define PW(k,o) V16(PK + 16*(k) + (o))
static const u8 PKPCT[8][9] = DISK(0x319C, 0x31A5, 0x31C0, 0x31E4, 0x3208, 0x322C, 0x3250, ZERO);   /* all 8 lists */
static u16 pk_row(void){ u16 v = vlev();                   /* $316E[v]: lists for v 0, 1-3, 4-7, 8-11, 12-15, 16-19, 20-21, 22 */
  if (v >= 22) return 7; if (v >= 20) return 6; if (v >= 16) return 5; if (v >= 12) return 4; if (v >= 8) return 3; if (v >= 4) return 2; if (v >= 1) return 1; return 0; }   /* $319C.. by [$02:0000] */
static const s8 PKVX[8] = DISKW(0x30F4), PKVY[8] = DISKW(0x3104);                         /* $30F4 / $3104 */
static const u16 PKMSG[9][3] = DISKW(0x3114, 0x311C, 0x3124, 0x312C, 0x3134, 0x313C, 0x3144, 0x314C, 0x3154);                                 /* $3114 */
static u8 pk_top(short x){                                  /* highest street top over three ground entries */
  u16 g = ((u16)x >> 3) & 511; u8 a = gnd(g), b = gnd(g + 1), c = gnd(g + 2);
  if (b > a) a = b;
  if (c > a) a = c;
  return a;
}
static void pk_spawn(u16 kind, short x, short z, short y){
  u16 k;
  for (k = 0; k < PKN; k++) { if (PW(k, 0) == 0xFFFF) break; }
  if (k >= PKN) return;
  u16 r = (rnd() >> 1) & 7;
  V16(PKC) = V16(PKC) + 1;
  PW(k, 0) = kind; PW(k, 8) = (u16)(short)PKVX[r]; PW(k, 12) = (u16)(short)PKVY[r];
  PW(k, 10) = rnd() & 7; PW(k, 14) = 1;
  PW(k, 4) = (u16)z; PW(k, 6) = (u16)y; PW(k, 2) = (u16)x;
  short top = (short)pk_top(x) - 1;
  if (top >= y) { PW(k, 6) = (u16)(top + 2); PW(k, 12) = 1; }
}
static void pk_drop(u16 i){
  if ((short)V16(QUOTA) < 0) { if (V16(HITRULE)) return; }   /* $588A: none once the quota is used up (APPLE IIGS rules only) */
  if (rnd() < 0xC000) return;                               /* 25 % */
  u16 row = pk_row();                                       /* [$02:0000] = 4 x difficulty + level */
  u16 r = rnd(), k, thr = 0xFFFF, kind = 0xFFFF;
  for (k = 0; k < 9; k++) {
    u16 pc = PKPCT[row][k];
    if (pc) { thr -= (u16)(pc * 655); }
    if (r >= thr) { kind = k; break; }
  }
  if (kind == 0xFFFF) return;                               /* the original returns the random number here (a bug); no item */
  u16 ti = EW(i, E_TI), w = m3_tp[(ti << 4) + 10];
  pk_spawn(kind, (short)(EL(i, E_X) >> 16) + (short)(w >> 1) - 10, en_h88(i) - 14, (short)(EL(i, E_Y) >> 16));
}
static void hud_text(u16 id);
static void w_add(u16 s, u8 d){                             /* $CB21: 8-bit add, >= 206 (negative) -> 0, over 100 -> 100; FULL text at 100 */
  u16 a = (u8)(V16(WAMMO + 2*s) + d);
  if (a >= 206) a = 0; else if (a > 100) a = 100;
  V16(WAMMO + 2*s) = a;
  if (a == 100) hud_text(4 + V16(WSLOT + 2*s));
}
static u16 w_find(u16 wp){                                  /* slot holding weapon wp, 6 = none */
  u16 s;
  for (s = 0; s < 6; s++) { if (V16(WSLOT + 2*s) == wp) return s; }
  return 6;
}
static const u8 WMIN[7] = DISKW(0x0CCF);                              /* $0CCF: under this the OUT text shows */
static const u8 WLOW[7] = DISKW(0x0CC1);                           /* $0CC1: under this the LOW text shows */
static u16 hud_stale(u16 id){                               /* the text of the agent in place is out of date */
  u16 k, s, a;
  if (id == 3) return (V16(0xFF0E80) & 0x8000) || V16(0xFF0E94) || V16(0xFF0E96) != V16(0xFF0EA2);   /* HB, HCRASH; HWAIT below HSWAIT: past and off screen, until it turns (heli.c) */
  if (id < 4 || id > 24) return 0;
  k = id - 4; a = 0;
  while (k >= 7) { k -= 7; a++; }                           /* a: 0 FULL, 1 LOW, 2 OUT; k: the weapon */
  s = w_find(k);
  if (s >= 6) return 1;
  s = V16(WAMMO + 2*s);
  if (a == 0) return s < 100;
  if (a == 1) return s >= WLOW[k];
  return s >= WMIN[k];
}
static void w_msg(u16 m){                                   /* HUD messages $04ww (new weapon, $CA94) and $wNnn (add nn to weapon w, $CAED) */
  u16 s;
  if ((m >> 8) == 4) {
    u16 wp = m & 0xFF;
    if (wp == 1) s = 0;                                       /* the machine gun goes into slot 0 (the pistol's) */
    else { s = w_find(0xFFFF); if (s >= 6) return; }          /* no free slot: the message waits; the port drops it */
    V16(WSLOT + 2*s) = wp; V16(WAMMO + 2*s) = 100;
    return;
  }
  s = w_find((m >> 12) & 7);
  if (s >= 6) return;
  w_add(s, (u8)(m & 0xFF));
}
/* Each pickup ticks on its own frame of the seven (slot mod 7), like the enemies, so a frame handles at most three. */
static void pk_collect(long cam, u16 ph){                    /* the agent in place */
  u16 k;
  short px = (short)(S32(XP) >> 16), py = (short)(S32(YP) >> 16), cb = (short)(cam >> 16);
  if (V16(0xFF4144) == 0) { if (V16(0xFF4142) != 1) return; }
  /* collecting ($4CC8): resting items with px - x in [-4, 8) and py - y in [-4, 4) */
  if (V16(DEAD)) return;
  for (k = ph; k < PKN; k += 7) {
    if (PW(k, 0) == 0xFFFF) continue;
    if (PW(k, 14) != 0) continue;
    short d = px - (short)PW(k, 2), e = py - (short)PW(k, 6);
    if (d < -4) continue;
    if (d >= 8) continue;
    if (e < -4) continue;
    if (e >= 4) continue;
    const u16 *m = PKMSG[PW(k, 0)];
    u16 msg = 0;
    if (m[0]) { if (w_find(m[0] & 0xFF) >= 6) msg = m[0]; }
    if (msg == 0) {
      if (w_find((m[1] >> 12) & 7) < 6) msg = m[1];
      else if (m[2]) { if (w_find((m[2] >> 12) & 7) < 6) msg = m[2]; }
    }
    if (msg == 0) continue;                                 /* e.g. missiles without the launcher: stays */
    w_msg(msg);
    PW(k, 14) = 2;
    snd_play(4, 0);                                          /* $5E6C pickup */
    { short sx = (short)PW(k, 2) - cb;
      if (sx < 0) PW(k, 8) = (u16)-6; else if (sx < 0x36) PW(k, 8) = (u16)-6; else PW(k, 8) = 6; }
  }
}
static void pk_tick(long cam, u16 ph){
  u16 k;
  short px = (short)(S32(XP) >> 16), py = (short)(S32(YP) >> 16), cb = (short)(cam >> 16);
  if (V16(PKC) == 0) return;
  for (k = ph; k < PKN; k += 7) {
    if (PW(k, 0) == 0xFFFF) continue;
    u16 st = PW(k, 14);
    if (st) {
      short x;
      for (;;) {                                            /* x step; walls reverse it */
        x = (short)PW(k, 2) + (short)PW(k, 8); PW(k, 2) = (u16)x;
        if (st == 2) break;
        short top = (short)pk_top(x);
        if (top - 1 < (short)PW(k, 6)) break;
        if (PW(k, 8) == 0) break;
        PW(k, 8) = (u16)(-(short)PW(k, 8));
      }
      if (st != 2) {
        short vy = (short)PW(k, 12);
        if (vy) {
          short top = (short)pk_top(x);
          u16 ny = PW(k, 6) + (u16)vy;
          short y2 = (short)ny;
          if (y2 < top) { PW(k, 12) = (u16)(-vy); }
          else { if (y2 > (short)LW(2)) y2 = (short)LW(2); PW(k, 6) = (u16)y2; }
        }
      }
      short vz = (short)PW(k, 10), nv;
      if (st == 1) nv = vz - 1; else nv = vz + 2;
      PW(k, 10) = (u16)nv;
      short z = (short)PW(k, 4) + vz;
      if (z < 20) {                                         /* on the ground: z = 19; rests when slow, else bounces */
        z = 19;
        if (nv < 0) {
          if (nv >= -5) { PW(k, 14) = 0; PW(k, 10) = 0; PW(k, 12) = 0; }
          else PW(k, 10) = (u16)((u16)(~nv) >> 2);
        }
      }
      PW(k, 4) = (u16)z;
    }
    short sx = (short)PW(k, 2) - cb;
    if (sx >= -20) { if (sx < 128) continue; }
    if (PW(k, 14) != 2) { if (sx >= -84) { if (sx < 192) continue; } }
    PW(k, 0) = 0xFFFF; V16(PKC) = V16(PKC) - 1;
  }
  pk_collect(cam, ph);                                       /* player 1 (player 2: agents.c) */
}

/* ---------------- player weapons ($49DF fire, $4B71 spawn, $D329 C-button step) ---------------- */
static const s8 WDX[14] = DISKW(0x0CF9);       /* $0CF9 (left, then right) */
static const s8 WDZ[14] = DISKW(0x0D15);   /* $0D15 */
static const s8 WDY[14] = DISKW(0x0D31);               /* $0D31 (added to z and to y) */
static const u8 WCOST[7] = {2,2,6,10,12,20,25};                             /* $0CDD */
static void w_init(void){
  u16 s;
  if (V16(WINIT) == 0x5446) return;
  for (s = 0; s < 6; s++) { V16(WSLOT + 2*s) = 0xFFFF; V16(WAMMO + 2*s) = 0; }
  V16(WSLOT) = 0; V16(WAMMO) = 100; V16(WCUR) = 0; V16(WINIT) = 0x5446;
}
static u16 w_has(u16 s){                                    /* slot s can be stepped to */
  if (V16(WSLOT + 2*s) == 0xFFFF) return 0;
  if (V16(HITRULE) == 0 && V16(0xFFE04C) == 0) { if (V16(WAMMO + 2*s) == 0) return 0; }
  return 1;
}
static void w_step(void){                                   /* $D329: next slot that holds a weapon, wrapping */
  u16 s = V16(WCUR), n;
  for (n = 0; n < 6; n++) { s++; if (s >= 6) s = 0; if (w_has(s)) break; }
  V16(WCUR) = s;
  snd_wstep();                                               /* $49F6 weapon step blip */
}
static void w_stepb(void){                                  /* the previous slot that holds a weapon, wrapping (the port's; the original steps forward only) */
  u16 s = V16(WCUR), n;
  for (n = 0; n < 6; n++) { if (s == 0) s = 5; else s--; if (w_has(s)) break; }
  V16(WCUR) = s;
  snd_wstep();
}
/* returns 1 when the shot went out (ammo taken) */
static u16 w_fire(u16 k){
  u16 s = V16(WCUR), wp = V16(WSLOT + 2*s);
  if (wp > 6) return 0;
  u16 am = V16(WAMMO + 2*s);
  if (am < WMIN[wp]) { hud_text(18 + wp); if (am == 0) { snd_play(4, 0); return 0; } }   /* $4A6A dry click */   /* $4A39: OUT text; with some ammo left the shot still goes */
  else if (am < WLOW[wp]) hud_text(11 + wp);                 /* $4A6D: LOW text */
  w_add(s, (u8)(0x100 - WCOST[wp]));                         /* $4A88: message $05xx, -cost */
  snd_wfire(wp);                                             /* $4AB9 fire sound */
  return 1;                                                  /* the shot leaves at the fire script's marked step */
}
static u16 w_spawn(u16 k){                                   /* the shot itself ($4B71) */
  u16 s = V16(WCUR), wp = V16(WSLOT + 2*s);
  if (wp > 6) return 0;
  if (wp < 2) { spawn_bullet(k); return 1; }
  u16 face = V16(FACE), j = wp + (face ? 7 : 0);
  short h = V16(CROUCH) ? 38 : 55;                          /* $2C: 55 standing, 38 crouched ($4B51 / $4B5B) */
  short x = (short)(S32(XP) >> 16) + WDX[j];
  short z = h + WDZ[j] + WDY[j];
  short y = (short)(S32(YP) >> 16) + WDY[j];
  ob_spawn((face ? 0x200 : 0x100) | wp, x, z, y);
  return 1;
}

static void le_tick(void);
/* the player's stagger, throw, lying and get-up (the original's $70 state machine).
 * The original runs one tick per 7 frames here: a tick's events happen on the frame where KSUB is 0, and a tick's move is spread
 * over its 7 frames, as the port's walking is.
 * KMODE: 0 normal; 1 stagger (KCNT ticks left, pushed backwards 3, 2, 1 bytes); 2 thrown flight; 3 lying (KCNT ticks left);
 *        4 the get-up tick (pose 19 / 22); 5 the transition tick (pose 18 / 25, control back). Modes 1-4: no input.
 *        Modes 2-4 cannot be hit ($4CFD skips while $70 < 0). */
#define KMODE (agb + 0x0EC0)
#define KCNT  (agb + 0x0EC2)
#define KSUB  (agb + 0x0EC4)
#define KVX   (agb + 0x0EC6)      /* bytes a tick (signed) */
#define KVY   (agb + 0x0EC8)      /* lines a tick (signed) */
#define KVZ   (agb + 0x0ECA)      /* height step a tick (signed) */
#define KH    (agb + 0x0ECC)      /* draw height: the sprite's top is on line y - KH */
#define KTP   (agb + 0x0ECE)      /* thrown frame 28-33 */
#define KPX   (agb + 0x0ED0)      /* this tick's x step a frame (16.16) */
#define KPY   (agb + 0x0ED4)      /* this tick's y step a frame (16.16) */

static const u8 KVXT[13] = DISKW(0x0AA1);                 /* $0AA1 */
static const u8 KVZT[13] = DISKW(0x0ABB);    /* $0ABB */
static const u8 KVYT[13] = {3,3,3,4,2,4,2,5,1,5,1,6,0};                 /* $0AD5 + 3 */
static const u8 KTL[7]   = DISKW(0x0AFD);                             /* $0AFD throw level by damage index */

static long kd_per_frame(short v){             /* v units a tick -> 16.16 a frame (v / 7) */
  long r = 0; short n = v;
  if (n < 0) n = -n;
  while (n > 0) { r += UNIT7; n--; }
  if (v < 0) r = -r;
  return r;
}

static void kd_stagger(void){                  /* $4ABD: a hit that does not kill and does not throw */
  V16(KMODE) = 1; V16(KCNT) = 3; V16(KSUB) = 0;
}

static void kd_throw(u16 idx, short d){        /* $4AE3: an explosion; d = explosion x + hx - (player x + 7) */
  u16 i = (u16)(KTL[idx] << 2);
  i = (u16)(i + ((rnd() & 6) >> 1) + 1);
  short vx = (short)KVXT[i];
  V16(KVZ) = KVZT[i];
  V16(KVY) = (u16)((short)KVYT[i] - 3);
  if (d <= 0) { V16(KTP) = 28; V16(FACE) = 0; }           /* thrown right, facing left */
  else { vx = -vx; V16(KTP) = 31; V16(FACE) = 1; }       /* thrown left, facing right */
  V16(KVX) = (u16)vx;
  V16(CROUCH) = 0; V16(TURN) = 0;
  V16(KH) = 41; V16((agb + 0x0ED8)) = 41; V16(KMODE) = 2; V16(KSUB) = 0;
  S32(KPX) = 0; S32(KPY) = 0;
}

static void kd_flight_tick(void){              /* $4BB7 with lie = 0 */
  short old = (short)V16(KVZ), vz = old - 2, vx = (short)V16(KVX), vy = (short)V16(KVY);
  short nh = (short)V16(KH) + old;
  if ((u16)old < 2) V16(KTP) = V16(KTP) + 1;              /* the apex */
  if (nh >= 42) { V16(KH) = (u16)nh; }
  else if (vz >= -10) {                                   /* second landing: lie down */
    V16(KH) = 41; V16(KMODE) = 3; V16(KCNT) = 24; vx = 0; vy = 0;
  } else {                                                /* first landing: bounce */
    vz = (short)((u16)~(u16)vz >> 2);
    vx = vx >> 1; vy = vy >> 1;                           /* arithmetic: -7 -> -4, 7 -> 3 */
    V16(KVX) = (u16)vx; V16(KVY) = (u16)vy; V16(KH) = 41;
  }
  V16(KVZ) = (u16)vz;
  S32(KPX) = kd_per_frame(vx); S32(KPY) = kd_per_frame(vy);
}

static void kd_frame(void){                    /* at the start of game_step: this frame's tick events and push */
  u16 m = V16(KMODE);
  if (m == 0) return;
  if (V16(KSUB) == 0) {
    V16((agb + 0x0ED8)) = V16(KH);                              /* the height before this tick, for the drawing */
    if (m == 1) {
      u16 c = V16(KCNT);
      if (c == 0) { V16(KMODE) = 5; S32(KPX) = 0; }
      else {                                              /* pushed backwards: facing left -> right */
        long p = kd_per_frame((short)c);
        if (V16(FACE)) p = -p;
        S32(KPX) = p; V16(KCNT) = c - 1;
      }
      S32(KPY) = 0;
    } else if (m == 2) kd_flight_tick();
    else if (m == 3) { u16 c = V16(KCNT) - 1; V16(KCNT) = c; if (c == 0) V16(KMODE) = 4; }
    else if (m == 4) V16(KMODE) = 5;
    else V16(KMODE) = 0;
  }
  { u16 s = V16(KSUB) + 1; if (s >= 7) s = 0; V16(KSUB) = s; }
}

static u16 kd_locked(void){                    /* 1: no input this frame */
  u16 m = V16(KMODE);
  if (m == 0) return 0;
  if (m == 5) return 0;
  return 1;
}

static u16 kd_safe(void){                      /* 1: cannot be hit (thrown, lying, getting up) */
  u16 m = V16(KMODE);
  if (m == 2) return 1;
  if (m == 3) return 1;
  if (m == 4) return 1;
  return 0;
}

static u16 kd_pose(u16 k){                     /* the body pose for the normal draw (modes 2 and 3 draw a thrown frame instead) */
  u16 m = V16(KMODE), f = V16(FACE);
  if (m == 1) { if (f) return 27; return 26; }
  if (m == 4) { if (f) return 22; return 19; }
  if (m == 5) { if (f) return 25; return 18; }
  return k;
}
/* the player's own move rules ($02:474A-$484C and $4A0E).
 * Ground table g[k] = gnd(k), k = (x in bytes >> 3) & 511.
 *  - Street top this tick: the highest of g[k-1], g[k], g[k+1], g[k+2] at the x before the move.
 *  - Walls: a move in x is refused when the ground entry at the new x's edge (g[k2-1] moving left, g[k2+2] moving right) minus 1 is at
 *    or below the player's line (unsigned: an entry of 0 blocks too); then the whole move of that tick is undone (x and y) and the
 *    player stands. A thrown player bounces off: its x speed is reversed.
 *  - Moving up past the street top stops at the top, moving down past the bottom $EE stops at the bottom; with no x move this blocks
 *    (the player stands), with an x move he slides along. A thrown player moving up past the top bounces: its depth speed is reversed.
 *  - No turning while the fire script runs ($46EA): input in the other direction keeps the current move.
 *  - No shot when a wall is close in front ($4A0E): g[k-2] facing left or g[k+3] facing right, minus 1, at or below the line.
 * The port moves 1/7 of a tick's step every frame, so the tests run every frame on that frame's step. */
#define MVDX (agb + 0x0EDA)       /* last frame's x / y input (kept while firing blocks a turn) */
#define MVDY (agb + 0x0EDC)
static u16 mv_top(long x){                     /* $474A: street top from the x before the move */
  u16 k = (u16)(x >> 19) & 511, t = gnd((k - 1) & 511), g;
  g = gnd(k); if (g > t) t = g;
  g = gnd((k + 1) & 511); if (g > t) t = g;
  g = gnd((k + 2) & 511); if (g > t) t = g;
  return t;
}
static u16 mv_wall(long nx, short s, long y){  /* $4770: 1 = a wall at the new x */
  u16 k2 = (u16)(nx >> 19) & 511, e;
  if (s < 0) e = gnd((k2 - 1) & 511); else e = gnd((k2 + 2) & 511);
  if ((u16)(e - 1) >= (u16)(y >> 16)) return 1;
  return 0;
}
static u16 mv_firewall(void){                  /* $4A0E: 1 = no shot, a wall in front */
  u16 k = (u16)(S32(XP) >> 19) & 511, e;
  if (V16(FACE)) e = gnd((k + 3) & 511); else e = gnd((k - 2) & 511);
  if ((u16)(e - 1) >= (u16)(S32(YP) >> 16)) return 1;
  return 0;
}
/* the last city's own rules, called from the location start, the spawn timer, the AI, the enemy air step and the scores.
 * Location 19 ($4DF0, $4E21, $52F4, $5423, $56C6-$5707, $594C): one enemy, the boss (type E19, the location's type slot 0) in
 * slot 0 at x 160, y 130 with 50 HP whatever the difficulty; no random or door spawns; the first "close in" plays location sound 3;
 * "wander" walks one script; E19 scores nothing (score class -1). Killed, it is knocked down for good; 47 ticks after it lands the
 * win: +50000 points and the fade, then the ending (the port: the location end of location 19 -> city_done -> the win screen).
 * Location 17 ($3E5B): the player starts 19 lines lower. Its escape helicopter is in heli.c. */
#define BOSSV 0xFF0EDE      /* location 19: the first "close in" voice has played */
static void boss_start(void){                  /* $4DF0, from the location start */
  if (LW(9) != 19) return;
  EW(0, E_ACT) = 1; EW(0, E_TI) = LW(10);
  EL(0, E_X) = (long)160 << 16; EL(0, E_Y) = (long)130 << 16;
  EL(0, E_VX) = 0; EL(0, E_VY) = 0;
  EW(0, E_HP) = 50; EW(0, E_OP) = 0; EW(0, E_OPC) = (u16)-1;
  EW(0, E_AIR) = 0; EW(0, E_Z) = 0; EW(0, E_DEAD) = 0; EW(0, E_VYD) = 0; EW(0, E_UP) = 0xFFFF; EW(0, E_BNC) = 0;
  EW(0, E_DLY) = 0xFFFF; EW(0, E_WD) = 0xFFFF;
  en_setstate(0, (rnd() & 1));
  EW(0, E_FR) = 0;
  V16(BOSSV) = 0;
}
static void boss_closein(void){                /* $52F4: the first "close in" in location 19 */
  if (LW(9) != 19) return;
  if (V16(BOSSV)) return;
  V16(BOSSV) = 1;
  snd_evoice(3);
}
static u16 boss_landed(u16 i){                 /* $56C6: the boss landed with 0 HP: lies; 1 = handled */
  if (LW(9) != 19) return 0;
  if (EW(i, E_HP) != 0) return 0;
  EW(i, E_AIR) = (u16)-47;                     /* -48, and +1 in the same pass */
  return 1;
}
static u16 boss_lying(u16 i){                  /* from the lying count: 1 = the boss (the count restarts, hit tests stay off) */
  if (LW(9) != 19) return 0;
  if (EW(i, E_HP) != 0) return 0;
  EW(i, E_AIR) = (u16)-48;
  if (V16(LEST) < 3) {                         /* $594C: the win; the port ends location 19 like a location end */
    u16 s = V16(SCORE), a = 50000;
    if ((u16)(s + a) < s) s = 0xFFFF; else s = s + a;
    V16(SCORE) = s;
    V16(LEST) = 3; V16(LET) = 0; V16(LEHP) = V16(HEALTH);
  }
  return 1;
}
static u16 sc_ok(u16 ti){                      /* 0: no score for this type (score class -1, E19) */
  if (TPSC(ti) >= 5) return 0;
  return 1;
}
static void player_step(u16 pad, u16 ed){
  short dx = 0, dy = 0;
  pad = ctl_map(pad); ed = ctl_map(ed);                     /* the agent's button mapping (attract.c) */
  kd_frame(); if (kd_locked()) { pad = 0; ed = 0; }          /* stagger, thrown, lying: no input */
  if (pad & 0x04) dx = -1;
  if (pad & 0x08) dx = 1;
  if (pad & 0x01) dy = -1;
  if (pad & 0x02) dy = 1;
  if (V16(HITRULE)) { if (V16((agb + 0x0D70))) { if (dx != 0) { u16 nf = 0; if (dx > 0) nf = 1;   /* no turning while the fire script runs ($46EA); APPLE IIGS rules only */
      if (nf != V16(FACE)) { dx = (short)V16(MVDX); dy = (short)V16(MVDY); } } } }
  V16(MVDX) = (u16)dx; V16(MVDY) = (u16)dy;
  if (ed & 0x10) V16(CROUCH) = V16(CROUCH) ^ 1;
  u16 cr = V16(CROUCH);
  if (dx != 0) {
    u16 nf = 0; if (dx > 0) nf = 1;
    if (nf != V16(FACE)) { V16(FACE) = nf; if (cr == 0) V16(TURN) = 14; }
  }
  long stp = cr ? STEP2 : STEP3;
  long x = S32(XP), y = S32(YP), tg = S32(TGT), cam = S32(CAM);
  { long ox = x, oy = y, nx = x, ny = y; u16 top = mv_top(x), blk = 0, wall = 0;   /* $474A-$484C (game.c) */
    if (dx < 0) nx -= stp;
    if (dx > 0) nx += stp;
    if (V16(KMODE)) nx += S32(KPX);                          /* pushed or thrown */
    if (nx != x) { short s = 1; if (nx < x) s = -1;
      if (mv_wall(nx, s, y)) { wall = 1; if (V16(KMODE) == 2) { V16(KVX) = (u16)(-(short)V16(KVX)); S32(KPX) = -S32(KPX); } }
      else x = nx; }
    if (dy < 0) ny -= stp;
    if (dy > 0) ny += stp;
    if (V16(KMODE)) ny += S32(KPY);
    if (ny != y) {
      if (ny < y) { if (ny < ((long)top << 16)) { ny = (long)top << 16; if (nx == ox) blk = 1;
          if (V16(KMODE) == 2) { V16(KVY) = (u16)(-(short)V16(KVY)); S32(KPY) = -S32(KPY); } } }
      if (ny > ((long)LVB << 16)) { ny = (long)LVB << 16; if (nx == ox) blk = 1; }
      y = ny; }
    if (wall) { x = ox; y = oy; blk = 1; }
    if (blk) { if (V16(KMODE) == 0) { dx = 0; dy = 0; } }    /* blocked: the stand animation ($0DD9) */
    V16(PTOP) = top; }
  if (x < tg - ((long)4 << 16)) x = tg - ((long)4 << 16);
  if (x > tg + ((long)0x74 << 16)) x = tg + ((long)0x74 << 16);
  if (x > ((long)(LVR - 1) << 16)) x = (long)(LVR - 1) << 16;
  if (x < 0) x = 0;
  if (p2_multi() == 0) {                                     /* two agents: p2_camera after both (agents.c) */
  long d = x - tg;
  if (dx > 0 && d >= ((long)62 << 16)) tg += stp;
  else if (d >= ((long)57 << 16)) tg += UNIT7;
  else if (dx < 0 && d < ((long)48 << 16)) tg -= stp;
  else if (d < ((long)55 << 16)) tg -= UNIT7;
  if (tg < 0) tg = 0;
  if (tg > ((long)LW(3) << 16)) tg = (long)LW(3) << 16;
  long df = tg - cam;
  if (df > 0) { long st = (df >> 5) + (df >> 8) + UNIT7; if (st > df) st = df; cam += st; }
  if (df < 0) { df = -df; long st = (df >> 5) + (df >> 8) + UNIT7; if (st > df) st = df; cam -= st; }
  }
  S32(XP) = x; S32(YP) = y; S32(TGT) = tg; S32(CAM) = cam;
  u16 ph = V16(PHASE);
  if (p2_multi() == 0) { ph++; if (ph >= 7) ph = 0; V16(PHASE) = ph; }   /* two agents: once a frame in p2_frame */
  if (ph == 0) { if (dx != 0 || dy != 0) V16(STEPI) = V16(STEPI) + 1; else V16(STEPI) = 0; }
  if (V16(TURN) > 0) V16(TURN) = V16(TURN) - 1;
  u16 k = kd_pose(pick_frame(dx, dy, cr));
  V16(CURK) = k;
  arm_tick(ed | fire_hold(pad), k);                          /* fire script (draw.c); holding A fires again */
  if (ed & 0x20) { if ((pad & 0x80) == 0) w_step(); }
  if (ed & 0x1000) { if ((pad & 0x80) == 0) w_stepb(); }   /* cycle backward (6-button pads) */   /* C: next weapon ($49DF -> $D329) */
}
static void world_step(void){                              /* everything but the agents' own step (two agents: agents.c) */
  u16 ph = V16(PHASE), cr = V16(CROUCH); long cam = S32(CAM), x = S32(XP), y = S32(YP);
  /* enemies: per frame movement, per tick script */
  u16 i;
  ((void(*)(void))(hot_code + 4*13))();     /* positions += velocities (asm) */
  {
    volatile u16 *e = (volatile u16*)ENB;
    for (i = 0; i < 8; i++, e += 32) {
      if (e[0] == 0) continue;
      if (ph == ph7[i]) p2_entick(i);                        /* with its target agent in place (agents.c) */
      /* no contact damage: in the original only shots and explosions hurt the player ($02:4CFD is the only damage path) */
    }
  }
  if (ph == 6) fx_stepd();                                   /* with its moves recorded (agents.c) */
  if (ph == 1) heli_tick();                                  /* $7446 */
  if (ph == 4) ob_tick(cam);
  pk_tickd(cam, ph);                                         /* with its moves recorded (agents.c) */
  if (ph == 0) le_tick();
  if (ph == 2) hud_tick();
  hud_frame();
  if (ph == 5) {                 /* HUD number update, spread away from the spawn frames */
    u16 hs = V16(HSHOW), hr = V16(HEALTH);
    if (V16(TOGT)) {                /* rule-set readout: 1990 = the original's rules, 2026 = the port's */
      u16 t = V16(TOGT) - 1; V16(TOGT) = t;
      if (t) hud_set(V16(HITRULE) ? 1990 : 2026); else hud_set(hs);
    } else if (hs != hr) {
      u16 df;
      if (hs > hr) { df = (hs - hr) >> 4; if (df == 0) df = 1; hs -= df; }
      else { df = (hr - hs) >> 4; if (df == 0) df = 1; hs += df; }
      V16(HSHOW) = hs; hud_set(hs);
    }
  }
  /* spawning (once per tick) */
  if (ph == 0) {
    door_tick();
    short t = (short)V16(SPTIME) - 1;
    if (LW(9) == 19) t = 1;                   /* $4E21 location 19: no spawns */
    if (t < 0) {                               /* $02:4E2E: a spawn round */
      u16 r = rnd() & 31, lim = 23 - vlev(); if (r > lim) r = lim;   /* min(r & 31, 23 - [$02:0000]) (with the difficulty) */
      t = (short)r;
      if (p2_both()) t = t >> 1;                             /* halved while two agents play (agents.c) */
      if (srnd() >= 0xE000) snd_evoice(3);                      /* $4E72 spawn round voice */
      if ((short)V16(QUOTA) < 0) { t = t << 1; if (t < 8) t = 8; en_spawn(); }   /* quota used up: one enemy, slower */
      else { en_spawn(); V16(SPN2) = 1; }
    }
    V16(SPTIME) = (u16)t;
  }
  if (ph == 3) { if (V16(SPN2)) { V16(SPN2) = 0; en_spawn(); } }   /* second spawn of a pair, 3 frames later (keeps any one frame short) */
  /* player bullets: 10 units per tick, hit test against the enemies (asm; it returns at each hit so the C side can kill the enemy) */
  u16 b = 0;
  while (b < 4) {
    u32 hr = ((fn5y)(hot_code + 4*12))((u32)b, (u32)cam, (u32)m3_tp, (u32)m3_fh, (u32)V16(HITRULE));
    if (hr == 0) break;
    p2_bulkill((u16)((hr & 255) - 1), (u16)(hr >> 8));      /* the score to the bullet's owner (agents.c) */
    b = (u16)((hr >> 8) + 1);
  }
  /* enemy bullets (integer parts are the high words of the longs) */
  short ph_ = 55; if (cr) ph_ = 38;
  if (kd_safe()) ph_ = 0;                                   /* thrown or lying: no bullet hits ($4CFD) */
  if (V16(0xFF4142) != 1) ph_ = 0;                          /* player 1 not playing (agents.c) */
  if (V16(DEAD)) ph_ = 0;
  { u16 h0 = V16(HEALTH);                                    /* $4B4E hit by an enemy bullet (asm) */
  ((fn5x)(hot_code + 4*11))((u32)ph, (u32)cam, (u32)x, (u32)y, (u32)(u16)ph_);
  if (V16(HEALTH) != h0) { snd_play(4, 3); if (V16(HEALTH)) kd_stagger(); } }   /* $4ABD stagger (game.c) */
  p2_worldtail(ph, cam);                                     /* player 2, friendly fire (agents.c) */
}

typedef u32 (*fn7x)(u32,u32,u32,u32,u32,u32,u32);
#define add_enemy_sprites(n, i, cam) ((u16)(((fn7x)(hot_code + 4*10))((u32)(ENB + ((u32)(i) << 6)), (u32)(cam), (u32)(n), (u32)m3_fh, (u32)m3_spr, (u32)m5_ec, (u32)(i))))

static void build_frame(void);   /* in draw.c */

static void death_restart(void);
/* ---------------- death ----------------
   At health 0 the player is thrown back and lies on the road (poses 84-86, heights below, one entry a tick), the game
   goes on around him, and about 320 frames later the screen fades to black.
   Then the "mission failed" screen (scenes.c). */
/* fade to black: 8 steps of 9 frames from the palettes at rel 0; returns 1 when black (rel >= 72) */
static u16 fade_step(u16 rel){
  if (rel == 0) {
    u16 k;
    const u16 *p0 = (const u16*)LT(2), *p1 = (const u16*)LT(3), *p2 = (const u16*)gptr[G_HUDPAL], *p3 = (const u16*)LT(4);
    for (k = 0; k < 16; k++) { V16(DPAL + 2*k) = p0[k]; V16(DPAL + 32 + 2*k) = p1[k]; V16(DPAL + 64 + 2*k) = p2[k]; V16(DPAL + 96 + 2*k) = p3[k]; }
    V16(DFADE) = 0;
    return 0;
  }
  if (rel >= 72) return 1;
  u16 r = rel - 1, step = 0, ph = r;
  while (ph >= 9) { ph -= 9; step++; }
  if (ph < 8) {                                             /* a step's 64 colours are worked out 8 a frame */
    u16 k;
    for (k = ph << 3; k < (ph << 3) + 8; k++) {
      u16 c = V16(DPAL + 2*k), o = 0, sh;
      for (sh = 1; sh < 12; sh += 4) {
        u16 v = (c >> sh) & 7;
        if (v > step + 1) v -= step + 1; else v = 0;
        o |= v << sh;
      }
      V16(DPALF + 2*k) = o;
    }
  } else V16(DFADE) = step + 1;                             /* the V-int sends it */
  return 0;
}

/* ---------------- quota and location end ($3F76) ---------------- */
static void le_tick(void){                                  /* once per tick, from the game step */
  u16 st = V16(LEST);
  if (st >= 3) return;
  if (p2_alldead()) return;                                 /* the DEAD fields (agents.c) */
  if ((short)V16(QUOTA) >= 0) return;
  if (st == 0) { V16(LEST) = 1; V16(LET) = 15;                /* $3F8A: 15 ticks, then the arrow */
    if ((short)LW(18) >= 0) { V16(DSTEP + 2*LW(18)) = 0; V16(DDIR + 2*LW(18)) = 0x8000; }   /* exit door held open ($60B4) */
    return; }
  if (st == 1) { u16 t = V16(LET); if (t) { V16(LET) = t - 1; return; } V16(LEST) = 2; return; }
  V16(LEARR) = V16(LEARR) + 1;
  u16 go = p2_atexit();                                      /* any living agent (agents.c); any line (the original needs the street top) */
  if (go) { V16(LEST) = 3; V16(LET) = 0; V16(LEHP) = V16(HEALTH); }
}

static void death_frame(void){
  u16 t = V16(DTIME) + 1;
  V16(DTIME) = t;
  u16 sb = V16(DSUB) + 1;
  if (sb >= 7) { sb = 0; if (V16(DTK) < 12) V16(DTK) = V16(DTK) + 1; }
  V16(DSUB) = sb;
  if (t < 392) game_step(0, 0);                              /* the street goes on until the screen is black */
  if (t >= 320) fade_step(t - 320);                         /* the fade starts about 320 frames after health 0 */
  if (t >= 450) death_restart();
}

static void restart(void){
  u16 j;
  am_clear();                                                /* the ammo drop (save.c) */
  for (j = 0; j < 8; j++) { EW(j, E_ACT) = 0; V16(EBUL + 16*j + 8) = 0; }
  for (j = 0; j < 4; j++) V16(BUL + 12*j + 8) = 0;
  V16(ORDV) = 0; V16(HEALTH) = 4280; V16(HSHOW) = 4280; hud_set(4280); V16(KILLS) = 0; V16(SCORE) = 0; V16(DEAD) = 0; V16(SPTIME) = 4; V16(SPN2) = 0; V16(QUOTA) = LW(7) - 35 + QB[diffd()];   /* $1259[d] */
  for (j = 0; j < 20; j++) { V16(DSTEP + 2*j) = 0xFFFF; V16(DDIR + 2*j) = 0; V16(DWANT + 2*j) = 0xFFFF; V16(DSHOWN + 2*j) = 0xFFFF; }
  V16(0xFF01A0) = 0;
  for (j = 0; j < FXN; j++) FX(j, 0) = 0;
  V16(LEST) = 0; V16(LET) = 0; V16(LEARR) = 0;
  V16(FXC) = 0; V16(OBC) = 0; V16(PKC) = 0;
  for (j = 0; j < OBN; j++) OW(j, 0) = 0;
  for (j = 0; j < PKN; j++) PW(j, 0) = 0xFFFF;
  w_init();
  for (j = 0; j < FXNB; j++) V16(FXB + 2*j) = 0;
  for (j = 0; j < 8; j++) V16(FXBASE + 2*j) = EB0 + 52*j;
  for (j = 8; j < FXNB; j++) V16(FXBASE + 2*j) = FXB0[j - 8];
  V16(FXQ) = 0;
  heli_setup();                                              /* $7333 */
  snd_play(4, 1);                                            /* $450C player start */
  if (LW(9) == 19) snd_lplay(0);                             /* $40B3 location 19 */
  boss_start();                                              /* $4DF0 (game.c) */
}

static void loc_switch(short d);
static void le_next(void);
static void le_leave(void){                                /* $3FE5: fade ($C226), then COMM-NET (commnet.c) or HQ (hq.c) */
  u16 t = V16(LET);
  V16(LET) = t + 1;
  if (t == 0) sv_areaend();                            /* saved as soon as the exit is reached (save.c) */
  fade_step(t);
  if (t >= 140) le_next();
}
static void frame_logic(void){
  if (flash_frame()) return;                                  /* the game holds during the flash */
  u16 pad = read_pad();
  u16 prev = V16(PADPREV);
  V16(PADPREV) = pad;
  u16 ed = pad & (u16)~prev;
  if (p2_multi()) { if (p2_frame(pad, ed)) return; }       /* two agents, or player 2 alone (agents.c) */
  else if (V16(LEST) >= 3) {
    le_leave();
  } else if (V16(DEAD)) {
    death_frame();
  } else {
    if (ps_input(pad, ed)) { if (V16(0xFF0F00)) return; }   /* the pause box (save.c); DROP OUT leaves for the menu */

    if (V16(PAUSE) == 0) game_step(pad, ed);
    if (V16(PAUSE) == 0) p2_joincheck(rd_pad2());           /* pad 2 START joins (agents.c) */
    if (V16(HEALTH) == 0) { V16(KMODE) = 0; V16(DEAD) = 1; V16(DTIME) = 0; V16(DSUB) = 0; V16(DTK) = 0; V16(PAUSE) = 0; }   /* knocked down; the game goes on */
  }
  am_check();                                                /* the ammo drop (save.c) */
  hp2_frame();                                               /* player 2 panel text (save.c) */
  build_frame();
}
