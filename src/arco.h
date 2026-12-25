/* Arcos, flecha e aljava. Gerado por tools/build_arco.py - nao editar */
#ifndef ARCO_H
#define ARCO_H
#include "skin.h"

#define N_ALJAVA 4
extern const SkinMesh arco_malha[3];                 /* de caca, longo; o leve (de caca) dos bandidos */
extern const SkinMesh flecha_malha[2];               /* do heroi, leve */
extern const SkinMesh aljava_malha[2][N_ALJAVA];     /* [homem, mulher][quantas flechas] */
extern const SkinMesh aljava_leve;                   /* dos bandidos */
static const signed char aljava_flechas[N_ALJAVA] = { 0, 3, 6, 9 };
/* medidas no espaco do arco: meia altura, raiz do braco (onde ele verga), ponta (y, z) onde a corda prende, z da corda parada */
typedef struct { float hl, raiz, py, pz, cz; } ArcoMed;
extern const ArcoMed arco_med[2];
extern const float aljava_boca[2][3];                /* centro da boca na pose de bind */
extern const float arco_punho[2][3];                 /* [homem, mulher] meio do punho em relacao ao pulso esquerdo, na pose de bind */
extern const float arco_gancho[2][3];                /* onde os dedos da mao direita prendem a corda, em relacao ao pulso */
#define FLECHA_LEN 0.80f

#endif
