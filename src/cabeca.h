/* Cabecas, cabelos e barbas (gerado por tools/build_cabecas.py - nao editar).
   A imagem de cada cabeca (256x256) tem o rosto, os olhos e os fios de cabelo; pele, cabelo e iris saem neutros e o jogo tinge por
   vertice com SkinLook (skin.c). As malhas de longe nao usam a imagem. ntris 0 = estilo sem malha (careca, raspado, por fazer) */
#ifndef CABECA_H
#define CABECA_H

#include "skin.h"
#include "tex.h"

#define N_CABELO 12
#define N_BARBA 10

extern const TexImage cabeca_tex[2];                          /* homem, mulher */
extern const SkinMesh cabeca_malha[2][2];                     /* [homem, mulher][perto, longe] */
extern const SkinMesh cabeca_cilios[2], cabeca_palpebras[2], cabeca_boca[2];
extern const SkinMesh cabelo_malha[2][N_CABELO + 1][2], barba_malha[N_BARBA][2];      /* cabelo_malha[][N_CABELO]: rente, debaixo do capuz */
extern const float cabelo_couro[2][N_CABELO], barba_tinta[N_BARBA];      /* SkinLook.couro e .barba de cada estilo */
extern const char *const cabelo_nome[2][N_CABELO], *const barba_nome[N_BARBA];

#endif
