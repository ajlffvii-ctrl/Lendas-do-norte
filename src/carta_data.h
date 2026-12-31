/* Gerado por tools/build_carta.py - nao editar. Mapa em relevo da tela do SELECT */
#ifndef CARTA_DATA_H
#define CARTA_DATA_H
#include "tex.h"
#define CARTA_G 64                                  /* quadrados do relevo de cada lado (altura nos cantos, 1/64 m) */
extern const unsigned short carta_alt[(CARTA_G + 1) * (CARTA_G + 1)];
/* quatro pedacos de 256x256 (noroeste, nordeste, sudoeste, sudeste) sem mipmap; a ultima linha de um e a primeira do outro.
   gs: 6 qwords de tags, imagem, 6 de tags, paleta e TEXFLUSH, prontos para plat_carta_tex */
extern const TexImage carta_tex[4];
#endif
