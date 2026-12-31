/* Lendas do Norte - casas, cemiterio e objetos da vila (gerados por tools/build_props.py) */
#ifndef PROPS_H
#define PROPS_H

/* a ordem e a de tools/build_casas.py, build_cemiterio.py e build_fogueira.py (modelos) */
enum { PM_HOUSE, PM_HOUSE2, PM_HOUSE3, PM_TAVERN, PM_SIGN_SHOP, PM_SIGN_SMITH, PM_FENCE, PM_CRATE, PM_WELL, PM_STALL, PM_FORGE,
       PM_TABLE, PM_BARREL, PM_POST, PM_BOARD, PM_LAMPPOST,
       PM_TOMB_RUNE, PM_TOMB_SLAB, PM_TOMB_BROKEN, PM_TOMB_CROSS, PM_TOMB_WOOD, PM_MOUND, PM_MOUND_OPEN, PM_BOSS_TOMB, PM_BOSS_LID,
       PM_CEM_WALL, PM_CEM_WALL2, PM_CEM_PILLAR, PM_CEM_GATE, PM_DEADTREE, PM_CANDLES,
       PM_FIRE_CABANA, PM_FIRE_ESTRELA, PM_FIRE_PANELA, PM_COUNT0,
       /* os do mapa novo, na ordem de tools/build_lugares.py (src/lugar_data.c) */
       PM_CABANA = PM_COUNT0, PM_CELEIRO, PM_CASA_BAIXA, PM_CERCA1, PM_CERCA2, PM_CERCA3, PM_CARRO, PM_POCO, PM_PONTE, PM_FARDO, PM_TINA, PM_TORA,
       PM_CABANA2, PM_CASA_PRAIA, PM_HORTA, PM_BARCO, PM_REDES, PM_LENHA, PM_PALHEIRO, PM_MOINHO, PM_PAS, PM_CAIS,               /* das vilas */
       PM_BAU_FERRO, PM_BAU_FERRO_T, PM_BAU_NORTE, PM_BAU_NORTE_T, PM_BAU_LATAO, PM_BAU_LATAO_T,      /* baus: base e tampa */
       PM_CAST_TORRE, PM_CAST_MURO, PM_CAST_PORTAO, PM_CAST_TORREAO, PM_CAST_PALACIO, PM_CAST_TORRINHA, PM_CAST_MURETA, PM_CASTELO, PM_COUNT };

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
#define PROP_ESC(m) ((m) >= PM_CAST_TORRE ? 1.0f / 1024.0f : PROP_SCALE)       /* as pecas do castelo passam de 16 m */
#define PROP_TEX(t) ((t) & 0x3f)
/* luz da noite no canto: positiva = recebida dos lampioes; negativa = a propria face acesa (vidro); abaixo de -1000 = brasa */
#define PROP_LUZ(t, l) ((t) & 0x80 ? (t) & 0x40 ? -1000.0f - (float)(l) : -(float)(l) : (float)(l))

/* [modelo * 2 + 0] = perto, [modelo * 2 + 1] = longe (sem faces: nao aparece de longe) */
extern const PropLod prop_lods[PM_COUNT0 * 2], lugar_lods[(PM_COUNT - PM_COUNT0) * 2];
extern const float prop_chimney[PM_COUNT0][3], lugar_chimney[PM_COUNT - PM_COUNT0][3];       /* topo da chamine (y < 0 = sem) */
extern const float prop_lamps[PM_COUNT0][4][3], lugar_lamps[PM_COUNT - PM_COUNT0][4][3];     /* lampioes (y < 0 = fim da lista) */
#define PROP_LOD(i)     ((i) < PM_COUNT0 * 2 ? &prop_lods[i] : &lugar_lods[(i) - PM_COUNT0 * 2])
#define PROP_CHAMINE(m) ((m) < PM_COUNT0 ? prop_chimney[m] : lugar_chimney[(m) - PM_COUNT0])
#define PROP_LAMP(m, k) ((m) < PM_COUNT0 ? prop_lamps[m][k] : lugar_lamps[(m) - PM_COUNT0][k])

#endif
