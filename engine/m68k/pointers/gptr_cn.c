typedef unsigned char u8; typedef unsigned short u16;
extern const u8 cn_str[], cn_gidx[]; extern const u16 cn_fixed[], cn_green[], cn_red[], cn_nloc[], cn_finr[], cn_fing[], cn_fd49[], cn_panel[], cn_leds[];
const void *const cn_tab[11] = {cn_str, cn_fixed, cn_green, cn_red, cn_nloc, cn_finr, cn_fing, cn_gidx, cn_fd49, cn_panel, cn_leds};
