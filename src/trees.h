/* Lendas do Norte - arvores, pedras, toco e arbustos importados (tools/build_trees.py, pacote CC0 de flo-bit) */
#ifndef TREES_H
#define TREES_H

enum { TM_ROCK1, TM_ROCK2, TM_ROCK3, TM_STUMP1, TM_BUSH1, TM_BUSH2, TM_BUSH3,
       TM_SAMAMBAIA1, TM_SAMAMBAIA2,                                       /* quadrados de 2 x 2 m do chao da mata */
       TREE_NBASE,                                                         /* ate aqui em tree_data.c; daqui em diante em natureza_data.c */
       TM_PINE1 = TREE_NBASE, TM_PINE2, TM_FRONDE1, TM_FRONDE2,            /* arvores do jogo (tools/build_natureza.py) */
       TM_PEDRA1, TM_PEDRA2, TM_PEDRA3, TM_PEDRA4, TM_PEDRA5, TM_PEDRA6, TM_PEDRA7, TM_PEDRA8,      /* formacoes grandes */
       TM_SEIXO1, TM_SEIXO2,                                               /* fileira de pedras roladas da margem do rio */
       TM_TRIGO1, TM_TRIGO2, TM_FLOR1, TM_FLOR2, TM_CAPIM1, TM_CAPIM2, TM_CAPIM3,                            /* quadrados de 2 x 2 m do chao */
       TREE_NMODELS };

typedef struct {
    int nverts;                 /* 3 por triangulo */
    const float *v;             /* x y z r g b u v (cor ja iluminada) */
    const unsigned char *tex;   /* textura por triangulo (TX_*) */
    float height, radius;
} TreeLod;

/* [modelo * 2 + 0] = perto, [modelo * 2 + 1] = longe */
extern const TreeLod tree_lods[];
extern const TreeLod natureza_lods[];
#define TREE_LOD(i) ((i) < TREE_NBASE * 2 ? &tree_lods[i] : &natureza_lods[(i) - TREE_NBASE * 2])

#endif
