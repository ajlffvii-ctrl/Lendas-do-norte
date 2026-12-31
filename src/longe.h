/* Lendas do Norte - o terreno alem dos pedacos de 16 m: uma arvore de quadrados de 32 a 1024 m, cada um uma malha compacta de 8 x 8
   faces, ate as serras do fim do mundo */
#ifndef LONGE_H
#define LONGE_H

#include "mathx.h"

void longe_init(void);
/* escolhe o que desenhar deste quadro: marca os pedacos de 16 m que vao inteiros (longe_ped) e pede as malhas que faltam. ativo = 0: sem
   VU1 (so os pedacos) */
void longe_escolhe(V3 cam, int ativo);
void longe_desenha(void);                  /* os quadrados escolhidos, cada um com a neblina da sua distancia */
void longe_monta(void);                    /* todas as malhas pedidas, na hora (depois de um salto) */
int  longe_monta_uma(void);                /* a proxima malha pedida neste quadro; 0 = nao ha (ou nao coube) */
int  longe_falta(void);                     /* quantos pedidos ainda nao foram vistos */
int  longe_ped(int gi, int gj);            /* o pedaco (gi, gj) e desenhado neste quadro? 1 = sim, 2 = coberto por um quadrado de 32 m */
int  longe_agua(void);                     /* ha agua em algum quadrado a vista? */
/* conjuntos de arvores de longe: devolve quantos */
typedef struct { unsigned short x, z; short y; unsigned char s, t; } Conj;      /* 1/16 m; s = altura em 1/8 m; t: bit 0 pinheiros, 1 espelhado, 2.. largura */
int  longe_conjuntos(const Conj **lista, int *n, int max);
void longe_solta(void);                    /* solta todas as malhas */
void longe_numeros(int *nos, int *desenhados, int *faltam);

/* encosta ingreme: a textura e projetada de lado, em quatro direcoes (em pe para o norte, o leste e as duas diagonais), a que menos a
   estica. 0 = de cima */
static inline int encosta_eixo(float nx, float ny, float nz)
{
    float ax = fabsf(nx), az = fabsf(nz);
    if (fabsf(ny) >= 0.72f) return 0;
    if (ax > az * 2.414f) return 1;
    if (az > ax * 2.414f) return 2;
    return nx * nz > 0.0f ? 3 : 4;
}
static inline float encosta_u(int e, float x, float z)
{
    return e == 1 ? z : e == 2 ? x : (e == 3 ? x - z : x + z) * 0.7071f;
}

/* o que o world.c empresta */
float world_grid_h(int i, int j);
Col   world_look(float x, float z, float h, V3 n, int *tex);       /* cor com sol e textura (TX_*) */
int   world_ped_pronto(int gi, int gj);
int   world_tem_praca(float x0, float z0, float S);                /* o quadrado pega um pedaco do calcamento de alguma vila? */
float world_mata(float x, float z);
float world_pinho(float x, float z);

#endif
