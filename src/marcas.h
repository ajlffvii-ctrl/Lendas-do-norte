/* Marcas do rosto: cicatrizes, pinturas de guerra, rugas, sardas e maquiagem (gerado por tools/build_marcas.py - nao editar).
   Uma folha so para todos; cada desenho e um pedaco dela posto em cima da pele (marcas_monta, em skin.c) */
#ifndef MARCAS_H
#define MARCAS_H

#include "skin.h"
#include "tex.h"

#define N_CICATRIZ 7
#define N_PINTURA 9
#define N_TINTA 8
enum { MC_IDADE = 15, MC_SARDAS, MC_OLHOS, MC_BOCA };       /* pedacos depois dos das cicatrizes e das pinturas */

/* lugar na folha (pontos) e no rosto desenrolado: s = volta em torno da cabeca (m, + = lado esquerdo dela), t = altura (0 boca, 1 olhos).
   espelha: o mesmo desenho dos dois lados */
typedef struct { unsigned char x, y, w, h; float s0, s1, t0, t1; int espelha; } MarcaCel;

extern const TexImage marca_tex;
extern const MarcaCel marca_cel[19];
extern const unsigned int marca_ocup[32];                    /* 1 bit para cada 8x8 pontos da folha: tem algo desenhado */
extern const unsigned char marca_ini[14], marca_n[14];       /* primeiro pedaco e quantos, das cicatrizes e depois das pinturas */
extern const char *const cicatriz_nome[N_CICATRIZ], *const pintura_nome[N_PINTURA], *const tinta_nome[N_TINTA];
extern const Col tinta_cor[N_TINTA];

#endif
