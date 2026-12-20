/* Lendas do Norte - arvores, pedras, toco e arbustos importados (tools/build_trees.py, pacote CC0 de flo-bit) */
#ifndef TREES_H
#define TREES_H

enum { TM_OAK1,   /* (os pinheiros sairam do jogo) */
        TM_OAK2, TM_OAK3,
       TM_ROCK1, TM_ROCK2, TM_ROCK3, TM_STUMP1, TM_BUSH1, TM_BUSH2, TM_BUSH3,
       TM_GRASS1, TM_GRASS2, TM_GRASS3, TM_GRASS4, TM_GRASS5, TM_GRASS6,  /* capim/flores/pedrinhas/samambaias */
       TREE_NMODELS };

typedef struct {
    int nverts;                 /* 3 por triangulo */
    const float *v;             /* x y z r g b u v (cor ja iluminada) */
    const unsigned char *tex;   /* textura por triangulo (TX_*) */
    float height, radius;
} TreeLod;

/* [modelo * 2 + 0] = perto, [modelo * 2 + 1] = longe */
extern const TreeLod tree_lods[TREE_NMODELS * 2];

#endif
