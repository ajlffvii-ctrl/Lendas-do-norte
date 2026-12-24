/* Lendas do Norte - roupas de tecido (geradas por tools/build_clothes.py): heroi, moradores e bandidos */
#ifndef OUTFIT_H
#define OUTFIT_H

#include "skin.h"
#include "tex.h"

enum { OUTFIT_HUNTER, OUTFIT_LINEN, OUTFIT_WOOL, OUTFIT_COUNT };

typedef struct {
    const SkinMesh *mesh;    /* [0] heroi, [1] morador perto, [2] morador longe: mesmos vertices, menos triangulos */
    const TexImage *tex;     /* 256x256: vaga TX_OUTFIT (heroi) ou TX_NPC / TX_NPCFAR (moradores) */
} OutfitDef;

extern const OutfitDef outfit_def[2][OUTFIT_COUNT];    /* [0 homem, 1 mulher][roupa] */
extern const float outfit_joints_m[24], outfit_joints_f[24];    /* SkinModel.joints dos herois */

/* regioes das malhas (SkinMesh.reg): SkinLook.armor[regiao - 1] multiplica a cor (128 = sem mudar);
   r negativo tira a peca (ex.: tunica sem gorro) */
enum { FIT_BOOTS = 1, FIT_CAP, FIT_PANTS, FIT_LEATHER, FIT_SHIRT, FIT_UNDER, FIT_METAL };

#endif
