/* Lendas do Norte - quadros das chamas (gerados por tools/build_chama.py) */
#ifndef CHAMA_DATA_H
#define CHAMA_DATA_H

#define CHAMA_N 16
#define CHAMA_W 64
#define CHAMA_H 128

extern const unsigned int chama_pal[256];                         /* RGBA na ordem do GS (CSM1) */
extern const unsigned char chama_img[CHAMA_N][CHAMA_W * CHAMA_H];

#endif
