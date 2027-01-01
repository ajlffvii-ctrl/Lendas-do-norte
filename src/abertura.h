/* Lendas do Norte - tela de abertura: a logo da D20 Games, o apoio ao projeto e o credito, antes da tela de carregamento */
#ifndef ABERTURA_H
#define ABERTURA_H

#define ABERTURA_CEU 4
typedef struct { float y; unsigned char c[3]; } AberturaCeu;      /* degrade por baixo da arte: altura (0..1) e cor */

/* abertura_data.c (tools/build_abertura.py): a arte, 1280 x 896 em 256 cores (RGBA, opaco = 128) comprimida */
extern const AberturaCeu abertura_ceu[ABERTURA_CEU];
extern const unsigned int abertura_pal[256];
extern const unsigned char abertura_lz[];

/* mostra a tela por uns 6 segundos (X, Bola ou Start passam na frente). Chamar logo depois de plat_init; a memoria que usa volta no fim */
void abertura(void);

#endif
