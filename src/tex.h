/* Lendas do Norte - texturas do cenario (geradas por tools/build_textures.py)
   As texturas modulam a cor do vertice (media ~128 = cor do vertice sem mudanca). */
#ifndef TEX_H
#define TEX_H

enum {
    TX_NONE, TX_GRASS, TX_DIRT, TX_ROCK, TX_SNOW, TX_SAND, TX_BARK, TX_NEEDLES, TX_WOOD,
    TX_PLANK, TX_SHINGLE, TX_MASONRY, TX_RUIN, TX_WATER,
    TX_KWOOD, TX_KWEAR, TX_KROCK, TX_KPLASTER,   /* texturas com cor propria (modelos do kit de Quaternius) */
    TX_METAL,    /* reflexo de metal (matcap): s,t pela normal na camera */
    TX_LEAVES, TX_PINEBR,   /* folhagem com recorte (alfa 0 = descarta no teste de alfa do GS) */
    TX_TUFT, TX_FLOWERS,    /* capim e flores do chao, com recorte */
    TX_BUSHLEAF,            /* folhas dos arbustos, com recorte */
    TX_IVY,                 /* hera que repete (paredes das ruinas, musgo), com recorte */
    TX_CLOUDS,              /* nuvens: indice = opacidade (desenhadas com mistura, logo depois do ceu) */
    TX_TREEIMP,             /* arvores e arbusto de longe vistos de lado (2x2 quadros), com recorte */
    TX_FX,       /* atlas de particulas 2x2 (fogo, fumaca, brilho, sangue), com alfa */
    TX_COUNT
};

typedef struct {
    int w, h;
    const unsigned char *idx;  /* 8 bits por pixel (indice na paleta) */
    const unsigned int *pal;   /* 256 cores RGBA 32 bits (R no byte baixo), A = 0x80, ordem natural */
    const unsigned char *mip[3];   /* mipmaps 1/2, 1/4, 1/8 (mesma paleta) */
    float density;             /* texels por metro no jogo (escolhe o mipmap pela distancia) */
} TexImage;

extern const TexImage tex_images[TX_COUNT];
/* impostores (TX_TREEIMP): por quadro, lado em metros e y da base do modelo; cor do vertice neutra */
extern const float tex_imp_info[4][2];
extern const int tex_imp_shade;

#endif
