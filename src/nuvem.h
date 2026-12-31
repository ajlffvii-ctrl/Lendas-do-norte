/* Nuvens do ceu (dados de tools/build_nuvens.py; desenhadas por r_clouds em render.c) */
#ifndef NUVEM_H
#define NUVEM_H
#define NUVEM_ALTURA 192                 /* linhas da folha de 256 que existem */
#define NUVEM_LUA    241
extern const unsigned char nuvem_idx[256 * NUVEM_ALTURA];
extern const unsigned char nuvem_tab[256][4];
extern unsigned int nuvem_pal[256];      /* RGBA (A ate 0x80), refeita quando a luz muda */
extern const unsigned char nuvem_mar_idx[256 * 128];     /* o tapete de nuvens do mapa */
extern const unsigned int nuvem_mar_pal[256];
#endif
