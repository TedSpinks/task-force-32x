
/* ---------------- one ROM for all cities ----------------
 * The HUD's top (skyline and city name, window rows 0-8) follows the location's city: LA's HUD is loaded at start; tables/hudcities.c
 * has the tiles LA's set does not have (VRAM tiles 106 on) and rows 0-8 of each city; they are sent at a location load when the city
 * changes (the screen is black then). */
extern const void *const hc_tab[4];   /* gptr_hc.c */
#define hc_tiles ((const u32*)hc_tab[0])
#define hc_n     ((const u16*)hc_tab[1])
#define hc_nt    ((const u16*)hc_tab[2])
#define hc_city  ((const u8*)hc_tab[3])
#define HCITY 0xFF0E60      /* city whose HUD top is shown, + 1 (0 = LA's from the start) */
static void hud_city(void){
  u16 c = hc_city[V16(CURLOC)], cur = V16(HCITY), r;
  if (cur == 0) cur = 1;
  if (c + 1 == cur) return;
  V16(HCITY) = c + 1;
  VDPC32 = vcmd_w(106 << 5); call_copy_l(hc_tiles + (u32)c * 240, 240);
  for (r = 0; r < 9; r++) { VDPC32 = vcmd_w(0xD040 + (r << 7)); call_copy_l(hc_nt + c * 72 + (r << 3), 4); }
}
