
/* ---------------- sound, 68000 side ----------------
 * The original's sound calls ($02:9073 shared set, $908E the location's set, $90AC play a descriptor, $8F47 halt, $8F5C volume,
 * $8F6C frequency) as functions with the same contract: a play returns the voice (0-7) or 0xFFFF when all 8 are busy (the sound is
 * then dropped, as in the original), and the caller keeps the voice for halt / volume / frequency. The commands go to the slave SH-2 at
 * the end of the frame's draw list (sh2/main.c has the format); voice allocation stays here, first free voice as $90AC: a voice is busy
 * while the slave reports it running (COMM6) or while a play for it has not reached the slave yet (SRES: the id of the list that
 * carries it, compared with COMM8, the last list the slave took).
 * Descriptor tables (tables/sounds.c, through pointers/gptr_snd.c): shared set 4 (the gameplay set; the other shared sets are
 * the title / HQ / cutscene screens and are not loaded during play) and each location's own set ($37A7[$DA]). */
extern const void *const snd_tab[7];
#define snd_shared ((const u8*)snd_tab[0])
#define snd_level  ((const u8*)snd_tab[1])
#define snd_lvoff  ((const u16*)snd_tab[2])
#define snd_set1   ((const u8*)snd_tab[3])   /* the HQ screen's set */
#define snd_set2   ((const u8*)snd_tab[4])   /* COMM-NET's */
#define snd_set3   ((const u8*)snd_tab[5])   /* the arrival's */
#define snd_set0   ((const u8*)snd_tab[6])   /* the title scene's (T.SND) */
#define SQN   0xFF0D80      /* commands queued for the next list */
#define SQ    0xFF0D82      /* 13 x 4 words */
#define SQMAX 13
#define SRES  0xFF0E40      /* per voice: id of the list carrying its play command, 0 = none */
#define COMM6_ 0xA15126
#define COMM8_ 0xA15128
static void sq_put(u16 w0, u16 a, u16 b, u16 c){
  u16 n = V16(SQN);
  if (n >= SQMAX) return;
  u32 q = SQ + (n << 3);
  V16(q) = w0; V16(q + 2) = a; V16(q + 4) = b; V16(q + 6) = c;
  V16(SQN) = n + 1;
}
static u16 snd_desc(const u8 *d){                            /* $90AC */
  u16 v, m = crd(COMM6_);                                    /* the voices playing, read once */
  for (v = 0; v < 8; v++, m >>= 1) {
    u16 r;
    if (m & 1) continue;
    r = V16(SRES + 2*v);
    if (r) { if ((short)(crd(COMM8_) - r) < 0) continue; }   /* given out, not started yet (snd_free) */
    {
      u16 id = V16(N_ID) + 1; if (id == 0) id = 1;
      V16(SRES + 2*v) = id;
      sq_put(0x100 | v, ((u16)d[0] << 8) | d[5], d[2], ((u16)d[3] << 8) | d[4]);
      return v;
    }
  }
  return 0xFFFF;
}
static u16 snd_play(u16 set, u16 i){                         /* $9073: A = set, Y = sound */
  if (set == 1) { if (i >= 2) return 0xFFFF; return snd_desc(snd_set1 + (i << 2) + (i << 1)); }   /* the screens' own sound RAM */
  if (set == 2) { if (i >= 7) return 0xFFFF; return snd_desc(snd_set2 + (i << 2) + (i << 1)); }
  if (set == 0) { if (i >= 5) return 0xFFFF; return snd_desc(snd_set0 + (i << 2) + (i << 1)); }
  if (set == 3) { if (i >= 9) return 0xFFFF; return snd_desc(snd_set3 + (i << 2) + (i << 1)); }
  if (set != 4) return 0xFFFF;
  if (i < 4) { if (V16(0xFF4144)) i += 13; }               /* player 2's own entries 13-16 */
  if (i >= 21) return 0xFFFF;
  return snd_desc(snd_shared + (i << 2) + (i << 1));
}
static u16 snd_lplay(u16 i){                                 /* $908E: Y = sound of the location's set */
  u16 k = snd_lvoff[V16(CURLOC)] + i;
  return snd_desc(snd_level + (k << 2) + (k << 1));
}
static void snd_stop(u16 v){ if (v < 8) sq_put(0x200 | v, 0, 0, 0); }          /* $8F47 */
static void snd_vol(u16 v, u16 y){ if (v < 8) sq_put(0x300 | v, y & 0xFF, 0, 0); }   /* $8F5C */
static void snd_freq(u16 v, u16 y){ if (v < 8) sq_put(0x400 | v, y & 0xFF, 0, 0); }  /* $8F6C */
static void snd_halt_all(void){ V16(SQN) = 0; sq_put(0x500, 0, 0, 0); }   /* what still waits would be stopped with the rest; a full queue must not drop this */   /* $8F28: every voice */
static u16 snd_flush(u32 a){                                 /* into the draw list at a: count, commands; returns the words written */
  u16 n = V16(SQN), i;
  V16(a) = n;
  for (i = 0; i < (n << 2); i++) V16(a + 2 + 2*i) = V16(SQ + 2*i);
  V16(SQN) = 0;
  return 1 + (n << 2);
}

/* ---- the game's sound events ---- */
#define WCVOFF    0xFF41FE      /* 1 = WEAPON CHANGE VOICE off (OPTIONS) */
#define OBV   0xFF0E50      /* per object slot: the voice of its lasting sound ($28AC), 0xFFFF none */
static void snd_wfire(u16 wp){                               /* $4AB9: $0CEB[weapon] = 4, 5, 8, 6, 9, 10, none  */
  u16 s = 0xFFFF;
  if (wp == 0) s = 4; if (wp == 1) s = 5; if (wp == 2) s = 8; if (wp == 3) s = 6; if (wp == 4) s = 9; if (wp == 5) s = 10;
  if (s != 0xFFFF) snd_play(4, s);
}
static void snd_wstep(void){                                /* $49F6: a weapon change; silent in demos and with WEAPON CHANGE VOICE: OFF */
  if (V16(0xFFE000) == 2) return;                          /* DM_ON: a replay (demo.c) */
  if (V16(WCVOFF)) return;
  snd_play(4, 1);
}
static void snd_obspawn(u16 k, const u16 *t){               /* $5ABA / $5AC5: template word 0 = spawn sound, word 1 = lasting sound */
  if (t[0] != 0xFFFF) snd_play(4, t[0]);
  V16(OBV + 2*k) = 0xFFFF;
  if (t[1] != 0xFFFF) V16(OBV + 2*k) = snd_play(4, t[1]);
}
static void snd_obstop(u16 k){                               /* $5C41 / $5CE6: stop the object's lasting sound */
  u16 v = V16(OBV + 2*k);
  if (v < 8) snd_stop(v);
  V16(OBV + 2*k) = 0xFFFF;                                   /* port: forgotten once stopped, so a reused voice is never stopped */
}
static void snd_obboom(u16 k){ snd_obstop(k); snd_play(4, 11); }   /* $5CE1: the explosion */
static void snd_evoice(u16 n){                               /* $59D6: enemy voices, n + {0,3,6,9} at random (not in location 19) */
  if (LW(9) != 19) { u16 r = (srnd() & 6) >> 1; n = n + r + r + r; }
  snd_lplay(n);
}
static void snd_hud_tick(void){                              /* $CC12: low-ammo beep every 16th tick while the current ammo < $20 */
  if (V16(DEAD)) return;
  if ((V16(HBLK) & 15) != 0) return;
  if (V16(WAMMO + 2*V16(WCUR)) < 0x20) snd_play(4, 2);
}
