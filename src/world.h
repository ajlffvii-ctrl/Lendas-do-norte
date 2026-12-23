#ifndef WORLD_H
#define WORLD_H

#include "mathx.h"

#define W_CELLS   512
#define W_CELL    2.0f
#define W_SIZE    (W_CELLS * W_CELL)   /* 1024 m */
#define W_WATER   2.0f

/* locais importantes */
#define VILLAGE_X 488.0f
#define VILLAGE_Z 518.0f
/* distancia ate a vila mais perto (musica da vila) */
float world_village_dist(float x, float z);
/* lugares com nome: 0 Pedrafria, 1 Freixal, 2 Ventoalto, 3 Brumafunda, 4 ruinas de Valdrun */
#define N_PLACES 5
const char *world_place_name(int i);
void  world_place_pos(int i, float *x, float *z);
int   world_place_at(float x, float z);          /* lugar onde o jogador esta (-1 = estrada/mata) */
/* lugares das missoes das vilas: 0 machado perdido (mata de Freixal), 1 toca dos lobos (Ventoalto),
   2 tumulo antigo (Brumafunda) */
void  world_quest_site(int k, float *x, float *z);
/* placas: texto de cada tabua e o ponto dela no mundo */
int   world_sign_count(void);
int   world_camps(float (*out)[2]);   /* acampamentos de bandidos (3) */
int   world_dens(float (*out)[2]);    /* tocas dos ursos (8, na mata fechada) */
const char *world_sign_label(int i, V3 *p);
#define RUIN_X    538.0f
#define RUIN_Z    482.0f
#define TAVERN_X  488.0f
#define TAVERN_Z  532.5f
#define LAKE_X    534.0f
#define LAKE_Z    540.0f

enum {
    OB_PINE, OB_ROCK, OB_HOUSE, OB_WELL, OB_PILLAR, OB_PILLAR_BROKEN,
    OB_ARCH, OB_ALTAR, OB_FIRE, OB_FENCE, OB_STUMP, OB_BUSH, OB_CRATE,
    OB_TAVERN, OB_STALL, OB_FORGE, OB_TABLE, OB_BARREL,
    OB_SIGN           /* placa de estrada: s >= 1 poste + tabua; s < 1 so outra tabua no mesmo poste (mais baixa) */
};

typedef struct {
    int type;
    float x, y, z, yaw, s;
    float radius;      /* raio de colisao (0 = sem colisao) */
    int bv, bnv, bt, bnt;   /* geometria pre-iluminada (perto) */
    int lv, lnv, lt, lnt;   /* versao simplificada (longe), so pinheiros */
    int vu_near, vu_far;    /* malhas da VU1 (-1 = nenhuma) */
    int model;              /* modelo importado: TM_* (trees.h) ou PM_* (props.h) */
} Obj;

#define MAX_OBJS 600     /* construcoes, pedras e ruinas (arvores e arbustos ficam na vegetacao) */
extern Obj  w_objs[MAX_OBJS];
extern int  w_nobjs;

void  world_init(void);
float world_height(float x, float z);
V3    world_normal(float x, float z);
/* empurra um circulo (x,z,r) para fora dos objetos solidos; retorna 1 se colidiu */
int   world_collide(float *x, float *z, float r);
/* indice da casa n (0..3, na ordem em que foram postas) e ponto no seu sistema local (x lado, z frente) */
V3    world_house_point(int n, float lx, float lz);
float world_house_yaw(int n);
void  world_draw_terrain(void);
void  world_draw_skyline(void);
/* reflexo do ceu e das nuvens no lago (depois do terreno e dos objetos) */
void  world_draw_water_fx(float time);
void  world_draw_objects(float time);
void  world_draw_clutter(void);      /* capim, flores e pedrinhas perto da camera */
void  world_draw_plants(void);       /* arvores e arbustos (modelo perto, impostor longe) */
int   world_plant_count(void);
void  world_plants_stats(int *models, int *sprites, float *model_d);
int   world_trees_near(float x, float z, float rad, float (*out)[4], int max);

int  world_fires(float px, float pz, float range, V3 *pos, float *size, int max);
void world_set_campfires(int lit);   /* fogueiras dos acampamentos: acesas so a noite */
int  world_wolf_spots(float (*pts)[2], int max);   /* matilhas extras na mata fechada */
int  world_chimneys(float px, float pz, float range, V3 *pos, int max);

#endif
