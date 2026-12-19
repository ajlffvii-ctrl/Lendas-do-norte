/* Lendas do Norte - arvores importadas (tools/build_trees.py, pacote CC0 de flo-bit) */
#ifndef TREES_H
#define TREES_H

enum { TM_PINE1, TM_PINE2, TM_PINE3, TM_PINE1S, TM_PINE2S, TM_OAK1, TM_OAK2, TM_OAK3, TREE_NMODELS };

typedef struct {
    int nverts;                 /* 3 por triangulo */
    const float *v;             /* x y z r g b u v (cor ja iluminada) */
    const unsigned char *tex;   /* textura por triangulo (TX_*) */
    float height, radius;
} TreeLod;

/* [modelo * 2 + 0] = perto, [modelo * 2 + 1] = longe */
extern const TreeLod tree_lods[TREE_NMODELS * 2];

#endif
