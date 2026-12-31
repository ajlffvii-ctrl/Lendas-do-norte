/* Lendas do Norte - roupas de tecido (geradas por tools/build_clothes.py; os vestidos, por tools/vestidos.py): heroi, moradores e bandidos */
#ifndef OUTFIT_H
#define OUTFIT_H

#include "skin.h"
#include "tex.h"

enum { OUTFIT_HUNTER, OUTFIT_LINEN, OUTFIT_WOOL, OUTFIT_LEATHER, OUTFIT_MAIL, OUTFIT_STEEL, OUTFIT_COUNT };

/* malhas de cada roupa: os mesmos vertices, listas de triangulos diferentes. ntris = 0: esta roupa nao tem o nivel
   (a de couro so o heroi veste; as armaduras de mulher tambem) */
enum { FITM_HERO, FITM_NEAR, FITM_FAR, FITM_HOOD };      /* heroi, morador perto, morador longe, heroi de capuz */

typedef struct {
    const SkinMesh *mesh;    /* [FITM_*] */
    const TexImage *tex;     /* 256x256: vaga TX_OUTFIT (heroi) ou TX_NPC / TX_NPCFAR (moradores) */
    const SkinMesh *saia;    /* vestidos: a saia, com ossos proprios (saia.h); usa a mesma textura */
    const SkinMesh *saia_vila;    /* a mesma, mais leve, das moradoras de perto. De longe a saia ja vem na malha do corpo, presa na bacia e nas coxas */
} OutfitDef;

extern const OutfitDef outfit_def[2][OUTFIT_COUNT];    /* [0 homem, 1 mulher][roupa] */
enum { N_VESTIDOS = 2 };
extern const OutfitDef vestido_def[N_VESTIDOS];        /* da heroina e das moradoras: o azul e o de camponesa; roupa OUTFIT_COUNT + 1 + n */
extern const OutfitDef outfit_base[2];                 /* [0 homem, 1 mulher] roupa de baixo com o corpo a mostra (so FITM_HERO; tools/build_base.py) */
/* a textura dela tem duas versoes com a mesma paleta: a de outfit_base e a pele lisa e esta a dos musculos bem marcados. lut: cor de 5 bits por
   canal (azul nos bits altos) -> cor da paleta, para misturar as duas */
extern const unsigned char *const outfit_base_forte[2], *const outfit_base_lut[2];
extern const OutfitDef outfit_zombie;                  /* morto-vivo inteiro: pele, cabelo e roupa (so perto e longe) */
extern const float outfit_joints_m[24], outfit_joints_f[24];    /* SkinModel.joints dos herois */

/* regioes das malhas (SkinMesh.reg): SkinLook.armor[regiao - 1] multiplica a cor (128 = sem mudar);
   r negativo tira a peca (ex.: tunica sem gorro) */
enum { FIT_BOOTS = 1, FIT_CAP, FIT_PANTS, FIT_LEATHER, FIT_SHIRT, FIT_UNDER, FIT_METAL };
/* nas armaduras: FIT_CAP = faixa da cintura, FIT_SHIRT = cota ou gibao, FIT_METAL = cota de aneis e chapas.
   nos mortos-vivos: FIT_BOOTS = pele, FIT_CAP = cabelo, FIT_UNDER = cruz.
   nos vestidos das moradoras: FIT_CAP = avental, FIT_PANTS = saia, FIT_UNDER = corpete.
   na roupa de baixo: FIT_BOOTS = pele (tom de pele vezes PELE_TOM), FIT_SHIRT = linho, FIT_UNDER = cordoes */
#define PELE_TOM col(170.0f, 118.0f, 82.0f)             /* cor de vertice da pele nas cabecas */

#endif
