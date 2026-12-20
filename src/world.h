#ifndef WORLD_H
#define WORLD_H

#include "mathx.h"

#define W_CELLS   64
#define W_CELL    2.0f
#define W_SIZE    (W_CELLS * W_CELL)   /* 128 m */
#define W_WATER   2.0f

/* locais importantes */
#define VILLAGE_X 40.0f
#define VILLAGE_Z 70.0f
#define RUIN_X    90.0f
#define RUIN_Z    34.0f
#define TAVERN_X  40.0f
#define TAVERN_Z  84.5f
#define LAKE_X    86.0f
#define LAKE_Z    92.0f

enum {
    OB_PINE, OB_ROCK, OB_HOUSE, OB_WELL, OB_PILLAR, OB_PILLAR_BROKEN,
    OB_ARCH, OB_ALTAR, OB_FIRE, OB_FENCE, OB_STUMP, OB_BUSH, OB_CRATE,
    OB_TAVERN, OB_STALL, OB_FORGE, OB_TABLE, OB_BARREL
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

#define MAX_OBJS 400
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
/* reflexo do ceu e das nuvens no lago + brilho do sol na agua (depois do terreno e dos objetos) */
void  world_draw_water_fx(float time);
void  world_draw_objects(float time);
void  world_draw_clutter(void);      /* capim, flores e pedrinhas perto da camera */

int  world_fires(float px, float pz, float range, V3 *pos, float *size, int max);
int  world_chimneys(float px, float pz, float range, V3 *pos, int max);

#endif
