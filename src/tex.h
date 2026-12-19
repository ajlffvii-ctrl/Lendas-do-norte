/* Lendas do Norte - texturas do cenario (geradas por tools/make_textures.py)
   As texturas modulam a cor do vertice (media ~128 = cor do vertice sem mudanca). */
#ifndef TEX_H
#define TEX_H

enum {
    TX_NONE, TX_GRASS, TX_DIRT, TX_ROCK, TX_SNOW, TX_SAND, TX_BARK, TX_NEEDLES, TX_WOOD,
    TX_PLANK, TX_SHINGLE, TX_MASONRY, TX_RUIN, TX_WATER, TX_COUNT
};

typedef struct {
    int w, h;
    const unsigned int *px;    /* RGBA 32 bits (R no byte baixo), A = 0x80 */
} TexImage;

extern const TexImage tex_images[TX_COUNT];

#endif
