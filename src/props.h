/* Lendas do Norte - casas, cemiterio e objetos da vila (gerados por tools/build_props.py) */
#ifndef PROPS_H
#define PROPS_H

/* a ordem e a de tools/build_casas.py, build_cemiterio.py e build_fogueira.py (modelos) */
enum { PM_HOUSE, PM_HOUSE2, PM_HOUSE3, PM_TAVERN, PM_SIGN_SHOP, PM_SIGN_SMITH, PM_FENCE, PM_CRATE, PM_WELL, PM_STALL, PM_FORGE,
       PM_TABLE, PM_BARREL, PM_POST, PM_BOARD, PM_LAMPPOST,
       PM_TOMB_RUNE, PM_TOMB_SLAB, PM_TOMB_BROKEN, PM_TOMB_CROSS, PM_TOMB_WOOD, PM_MOUND, PM_MOUND_OPEN, PM_BOSS_TOMB, PM_BOSS_LID,
       PM_CEM_WALL, PM_CEM_WALL2, PM_CEM_PILLAR, PM_CEM_GATE, PM_DEADTREE, PM_CANDLES,
       PM_FIRE_CABANA, PM_FIRE_ESTRELA, PM_FIRE_PANELA, PM_COUNT };

/* malha compacta: nq quadrilateros (4 vertices cada, triangulos 0 1 2 e 0 2 3) e depois nt triangulos */
typedef struct {
    short nq, nt;
    const short *pos;              /* x y z por vertice, em 1/2048 m */
    const short *uv;               /* u v, em 1/2048 da textura */
    const unsigned char *col;      /* r g b ja iluminados e a luz dos lampioes (so a noite) */
    const unsigned char *tex;      /* textura por face (TX_*); + 128: vidro, a luz de lampiao dele e a propria janela acesa;
                                      + 192: brasa, o mesmo em laranja */
    float height, radius;
} PropLod;
#define PROP_SCALE (1.0f / 2048.0f)
#define PROP_TEX(t) ((t) & 0x3f)
/* luz da noite no canto: positiva = recebida dos lampioes; negativa = a propria face acesa (vidro); abaixo de -1000 = brasa */
#define PROP_LUZ(t, l) ((t) & 0x80 ? (t) & 0x40 ? -1000.0f - (float)(l) : -(float)(l) : (float)(l))

/* [modelo * 2 + 0] = perto, [modelo * 2 + 1] = longe (sem faces: nao aparece de longe) */
extern const PropLod prop_lods[PM_COUNT * 2];
extern const float prop_chimney[PM_COUNT][3];   /* topo da chamine (y < 0 = sem) */
extern const float prop_lamps[PM_COUNT][4][3];  /* lampioes (y < 0 = fim da lista) */

#endif
