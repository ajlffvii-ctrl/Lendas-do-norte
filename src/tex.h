/* Lendas do Norte - texturas do cenario (geradas por tools/build_textures.py)
   As texturas modulam a cor do vertice (media ~128 = cor do vertice sem mudanca). */
#ifndef TEX_H
#define TEX_H

enum {
    TX_NONE, TX_GRASS, TX_DIRT, TX_ROCK, TX_SNOW, TX_SAND, TX_BARK,
    TX_TRIGO,    /* trigo em pe, com recorte (tools/build_natureza.py) */
    TX_ESTRADA,  /* estradas: beira, sulcos e pedras do calcamento, com recorte (faixas em world.c, tools/make_textures.py) */
    TX_CONJ,     /* conjuntos de arvores vistos de longe: em cima a mata de copas largas, embaixo pinheiros; com recorte */
    TX_SHINGLE, TX_MASONRY,
    TX_LAPIDE,   /* cemiterio: runas, lapides, grade de ferro, com recorte; o canto cinza serve as pecas de cor chapada */
    TX_WATER,
    TX_KWOOD, TX_NORDICO, TX_KROCK, TX_KPLASTER,   /* cor propria: madeira do kit de Quaternius, taubilhas e entalhes, pedra */
    TX_METAL,    /* reflexo de metal (matcap): s,t pela normal na camera */
    TX_LEAVES, TX_PINEBR,   /* folhagem com recorte (alfa 0 = descarta no teste de alfa do GS) */
    TX_TUFT, TX_FLOWERS,    /* capim e flores do chao, com recorte */
    TX_BUSHLEAF,            /* folhas dos arbustos, com recorte */
    TX_IVY,                 /* hera que repete (taverna, cemiterio), com recorte */
    TX_CLOUDS,              /* nuvens: indice = opacidade (desenhadas com mistura, logo depois do ceu) */
    TX_TREEIMP,             /* arvores e arbusto de longe vistos de lado (2x2 quadros), com recorte */
    TX_FX,       /* atlas de particulas 2x2 (fogo, fumaca, brilho, sangue), com alfa */
    TX_OUTFIT,   /* roupa que o heroi esta usando: 256x256 trocada na hora (plat_tex_set), sem mipmap */
    TX_NPC,      /* roupa do morador ou bandido sendo desenhado: 256x256 com mipmaps (plat_outfit_npc) */
    TX_NPCFAR,   /* a mesma vaga vista a partir do nivel de 128x128 (quem esta longe) */
    TX_HEAD,     /* a mesma vaga com a imagem de uma cabeca (cabeca.h): rosto, olhos e cabelo; so muda o ajuste do mipmap */
    TX_HEADFAR,  /* cabeca a partir do nivel de 128x128: o normal durante o jogo (so 22 KB por envio) */
    TX_HAIR,     /* a mesma vaga com a folha dos fios (cabelos e barbas): usa o alfa, com as pontas misturadas ao fundo (plat_hair_state) */
    TX_HAIRFAR,  /* a folha dos fios a partir do nivel de 128x128 */
    TX_CARTA,    /* a mesma vaga com um pedaco do mapa (plat_carta_tex), sem mipmap; malha de cenario */
    TX_COUNT
};
/* vagas de roupa: usam o laco de skinning com textura da VU1 */
#define TX_IS_FIT(t) ((t) >= TX_OUTFIT && (t) <= TX_HAIRFAR)
#define TX_IS_HAIR(t) ((t) == TX_HAIR || (t) == TX_HAIRFAR)

typedef struct {
    int w, h;
    const unsigned char *idx;  /* 8 bits por pixel (indice na paleta) */
    const unsigned int *pal;   /* 256 cores RGBA 32 bits (R no byte baixo), A = 0x80, ordem natural */
    const unsigned char *mip[3];   /* mipmaps 1/2, 1/4, 1/8 (mesma paleta) */
    float density;             /* texels por metro no jogo (escolhe o mipmap pela distancia) */
    unsigned char *gs;         /* roupas: bloco com a imagem, os mipmaps e a paleta pronto para o GS (as tags sao escritas
                                  pela plataforma); NULL nas outras */
} TexImage;

/* bloco das roupas (tools/build_clothes.py, bloco_gs), em qwords: 6 de tags antes de cada imagem */
#define FIT_GS_L0   0                      /* 256x256 */
#define FIT_GS_L1   (6 + 4096)             /* 128x128: daqui em diante basta para quem esta longe */
#define FIT_GS_L2   (FIT_GS_L1 + 6 + 1024) /* 64x64 */
#define FIT_GS_L3   (FIT_GS_L2 + 6 + 256)  /* 32x32 */
#define FIT_GS_PAL  (FIT_GS_L3 + 6 + 64)   /* paleta 16x16 de 32 bits, ja na ordem do GS */
#define FIT_GS_END  (FIT_GS_PAL + 6 + 64)  /* TEXFLUSH */
#define FIT_GS_QW   (FIT_GS_END + 2)

extern const TexImage tex_images[TX_COUNT];   /* w = 0: vaga sem uso (nao ocupa memoria de video) */
/* impostores (TX_TREEIMP): por quadro, lado em metros e y da base do modelo; cor do vertice neutra */
extern const float tex_imp_info[4][2];
extern const int tex_imp_shade;
extern const float tex_road_gain;

#endif
