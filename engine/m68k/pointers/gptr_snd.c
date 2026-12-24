typedef unsigned char u8; typedef unsigned short u16;
extern const u8 snd_shared[], snd_level[], snd_set1[], snd_set2[], snd_set3[], snd_set0[]; extern const u16 snd_lvoff[];
const void *const snd_tab[7] = {snd_shared, snd_level, snd_lvoff, snd_set1, snd_set2, snd_set3, snd_set0};
