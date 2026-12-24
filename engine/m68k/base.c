/* The base: RAM map, VDP access, level columns. The level on plane A (streamed columns, IIGS colour 13
 * transparent), the per-line gradient as fixed stripe tiles on plane B (no H-int), full-screen scroll, HUD in the window plane. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;
#define V16(a) (*(volatile u16*)(a))
#define V8(a)  (*(volatile u8*)(a))
#define V32(a) (*(volatile u32*)(a))
#define VDPD16 (*(volatile u16*)0xC00000)
#define VDPD32 (*(volatile u32*)0xC00000)
#define VDPC16 (*(volatile u16*)0xC00004)
#define VDPC32 (*(volatile u32*)0xC00004)
/* fixed RAM map */
#define VBL     0xFF0000   /* vints seen */
#define APPLIED 0xFF0002   /* frames applied */
#define MISSED  0xFF0004   /* vints without a ready frame */
#define READY   0xFF0006
#define N_SCRL  0xFF0008
#define N_MODE  0xFF000A
#define N_QN    0xFF000C
#define N_QCOL  0xFF000E   /* 2 words */
#define N_CAMX  0xFF0012
#define SH_CAMX 0xFF0014   /* camera applied at the last vint */
#define LOCOL   0xFF0016
#define HICOL   0xFF0018
#define MODE    0xFF001A
#define PADPREV (agb + 0x001C)
#define SH_MODE 0xFF001E
#define HSCR    0xBC00     /* hscroll table (full-screen mode: plane A word, plane B word) */
#define GT0     0xA0       /* 22 stripe tiles for plane B (below the level pool, to make room for 52-tile enemy buffers) */
#define POOL    0x100      /* first tile of the background pool */
#define NSLOT   34
#define CURLOC  0xFF01C0   /* current location (index into loc_tab) */
#define LT(i)   (((const u32*)gptr[34])[V16(CURLOC) * 20 + (i)])          /* location pointers: 0 tiles 1 colmap 2 pal0 3 spal 4 gpal 5 gtiles 6 road 7 doors 8 door tiles 9 ground */
#define LW(w)   (((const u16*)&((const u32*)gptr[34])[V16(CURLOC) * 20 + 10])[w])   /* 0 ncols 1 C0 2 EE 3 BE 4 px 5 py 6 cam 7 quota 8 level 9 location 10-12 type slots 13-15 thresholds 16-17 navy4 18 exit door */
#define NCOLS   (LW(0))
#include "hudcfg.h"
extern const u32 *gptr_addr(void);
#define gptr ((const u32*)V32(0xFF41F0))
extern const u8 *const hot_tab[1];
#define hot_code (hot_tab[0])
extern void start(void); extern void vint(void); extern void dflt(void);
#define G_TILES 0
#define G_COLMAP 1
#define G_GTILES 2
#define G_GPAL 3
#define G_PAL0 4
#define G_HUDPAL 6
#define G_HUDTILES 7
#define G_HUDNT 8
#define G_STRIPNT 9
#define H_COPYL 1
#define H_COLTILES 2
#define H_COLNT 3
#define H_FILLW 4
#define H_FILLL 5
typedef void (*fn2)(const void*, u32);
typedef void (*fn3)(const void*, const void*, u32);
static void call_copy_l(const void*s,u32 n){ ((fn2)(hot_code+4*H_COPYL))(s,n); }
static void call_fill_w(u32 v,u32 n){ ((fn2)(hot_code+4*H_FILLW))((const void*)v,n); }
static void call_fill_l(u32 v,u32 n){ ((fn2)(hot_code+4*H_FILLL))((const void*)v,n); }
static void call_col_tiles(const void*ids,const void*tab,u32 n){ ((fn3)(hot_code+4*H_COLTILES))(ids,tab,n); }
static void call_col_nt(const void*ids,u32 n,u32 first){ ((fn3)(hot_code+4*H_COLNT))(ids,(const void*)n,first); }

__attribute__((section(".vectors"),used)) const u32 vectors[64] = {
0xFFFFFE00,(u32)start,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,
(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)vint,(u32)dflt,
(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,
(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt,(u32)dflt};
__attribute__((section(".header"),used)) const char header[256] =
 "SEGA MEGA DRIVE (C)TF   2026.DEC"
 "TASK FORCE 32X                                  "
 "TASK FORCE 32X                                  "
 "GM 00000000-00"
 "\x00\x00" "J               "
 "\x00\x00\x00\x00\x00\x07\xFF\xFF\xFF\xFF\xFF\x00\xFF\xFF\xFF\xFF";
void vint_c(void);
#define STUBALL(n,c) __asm__(".text\n.globl " #n "\n" #n ":\n.short 0x48E7,0xFFFE,0x4EB9\n.long " #c "\n.short 0x4CDF,0x7FFF,0x4E73\n")
STUBALL(vint,vint_c);
__asm__(".text\n.globl dflt\ndflt:\n.short 0x4E73\n");

static u32 vcmd_w(u16 a){ return 0x40000000UL | ((u32)(a & 0x3FFF) << 16) | (u32)((a >> 14) & 3); }
static void vreg(int r,int v){ VDPC16 = 0x8000 | (r << 8) | v; }

static void load_col(u16 c){
  u16 slot = c; while(slot >= NSLOT) slot -= NSLOT;
  u16 c22 = (c << 4) + (c << 2) + (c << 1);
  const u16 *ids = (const u16*)LT(1) + c22;
  u16 first = POOL + (slot << 4) + (slot << 2) + (slot << 1);
  VDPC32 = vcmd_w((u16)(first << 5));
  call_col_tiles(ids, (const void*)LT(0), 22);
  vreg(15, 128);
  VDPC32 = vcmd_w(0xC000 + ((c & 63) << 1));      /* plane A */
  call_col_nt(ids, 22, 0x2000 | first);              /* palette line 1 (shared with the sprites) */
  vreg(15, 2);
}

static u16 read_padx(volatile u8 *d){    /* the 6-button protocol (pad 1 at $A10003, pad 2 at $A10005). TH high/low pairs; the third low read shows 0000 in the
                                 direction bits on a 6-button pad, and the read after it gives MODE / X / Y / Z (low = pressed). */
  u8 a, b, e, x;
  *d = 0x40; __asm__ volatile("nop\n nop\n nop\n nop");
  a = *d;                                        /* TH 1: C B R L D U */
  *d = 0x00; __asm__ volatile("nop\n nop\n nop\n nop");
  b = *d;                                        /* TH 0: Start A 0 0 D U */
  *d = 0x40; __asm__ volatile("nop\n nop\n nop\n nop");
  *d = 0x00; __asm__ volatile("nop\n nop\n nop\n nop");
  *d = 0x40; __asm__ volatile("nop\n nop\n nop\n nop");
  *d = 0x00; __asm__ volatile("nop\n nop\n nop\n nop");
  e = *d;                                        /* TH 0, third time: low nibble 0000 on a 6-button pad */
  *d = 0x40; __asm__ volatile("nop\n nop\n nop\n nop");
  x = *d;                                        /* TH 1, fourth time: C B MODE X Y Z */
  *d = 0x00; __asm__ volatile("nop\n nop\n nop\n nop");
  *d = 0x40;
  u16 r = (u16)((a & 0x3F) | ((b & 0x30) << 2));
  r = (u16)(~r) & 0xFF;     /* bit0 U 1 D 2 L 3 R 4 B 5 C 6 A 7 START */
  if ((e & 0x0F) == 0) {
    u8 k = (u8)~x;
    if (k & 0x08) r |= 0x100;                    /* MODE */
    if (k & 0x04) r |= 0x200;                    /* X */
    if (k & 0x02) r |= 0x400;                    /* Y */
    if (k & 0x01) r |= 0x800;                    /* Z */
  }
  { u16 six = 0; if ((e & 0x0F) == 0) six = 1;            /* per port, this frame: 6-button or not (the controls mapping, attract.c ctl_map) */
    if (d == (volatile u8*)0xA10005) *(volatile u16*)0xFF41C2 = six; else *(volatile u16*)0xFF41C0 = six; }
  return r;
}

static u16 read_pad(void){ if (*(volatile u16*)0xFFE000) return *(volatile u16*)0xFFE004;   /* a demo: this pass's recorded pad 1 (demo.c) */
  return read_padx((volatile u8*)0xA10003); }
static void setup_vdp(void){
  vreg(0,0x04); vreg(1,0x34); vreg(2,0x30); vreg(3,0x34); vreg(4,0x07); vreg(5,0x5C);
  vreg(7,0x00); vreg(10,0x00); vreg(11,0x00); vreg(12,0x81); vreg(13,0x2F); vreg(15,2); vreg(16,0x01);
  vreg(17,0x90); vreg(18,0x00);
}

static void clear_vram(void){
  VDPC32 = vcmd_w(0); call_fill_l(0, 16384);
}
