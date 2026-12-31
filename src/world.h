#ifndef WORLD_H
#define WORLD_H

#include "mathx.h"

#define W_CELLS   512
#define W_CELL    2.0f
#define W_SIZE    (W_CELLS * W_CELL)   /* regiao das vilas/missoes: 1024 m (o terreno mora na janela de streaming) */
/* Streaming por janela (estilo GTA): mundo logico de 4096 x 4096 m centrado na regiao
   das vilas/missoes (coordenadas de sempre). O terreno inteiro mora numa janela de
   tabelas de 512 x 512 m ao redor do jogador: ao recentrar, a sobreposicao e reciclada
   e so as faixas novas sao geradas, algumas linhas por quadro; os pedacos de 16 m
   montam na VU1 em streaming. Nenhuma tabela do mapa inteiro fica residente. */
#define WORLD_MIN (-1536.0f)
#define WORLD_MAX 2560.0f
#define WORLD_SIZE (WORLD_MAX - WORLD_MIN)   /* 4096 m */
#define W_WATER   2.0f

/* locais importantes */
#define VILLAGE_X 488.0f
#define VILLAGE_Z 518.0f
/* distancia ate a vila mais perto (musica da vila) */
float world_village_dist(float x, float z);
float world_wheat(float x, float z);            /* dentro de um trigal: 1 */
float world_forest_density(float x, float z);   /* manchas de floresta 0..1 (animais ambientes) */
/* lugares com nome: 0 Pedrafria, 1 Freixal, 2 Ventoalto, 3 Brumafunda, 4 cemiterio de Valdrun, 5 o castelo, 6 a fazenda */
#define N_PLACES 7
const char *world_place_name(int i);
void  world_place_pos(int i, float *x, float *z);
int   world_place_at(float x, float z);          /* lugar onde o jogador esta (-1 = estrada/mata) */
/* lugares das missoes das vilas: 0 machado perdido (mata de Freixal), 1 toca dos lobos (Ventoalto),
   2 tumulo antigo (Brumafunda) */
void  world_quest_site(int k, float *x, float *z);
/* placas: texto de cada tabua e o ponto dela no mundo */
int   world_sign_count(void);
int   world_camps(float (*out)[2]);   /* acampamentos de bandidos (3) */
const char *world_sign_label(int i, V3 *p);
#define CEM_X     538.0f       /* cemiterio de Valdrun: centro, altura do chao, giro (o portao fica no lado +z local) e meias-medidas */
#define CEM_Z     482.0f
#define CEM_Y     7.5f
#define CEM_YAW   (-1.0069f)
#define CEM_HX    10.5f
#define CEM_HZ    13.5f
#define TAVERN_X  488.0f
#define TAVERN_Z  532.5f
#define FAZ_X     651.0f       /* patio da fazenda, entre os trigais, no pe do morro do castelo */
#define FAZ_Z     389.0f
#define LAKE_X    534.0f
#define LAKE_Z    540.0f

enum {
    OB_PINE, OB_ROCK, OB_STUMP, OB_BUSH,      /* natureza (trees.h) */
    OB_HOUSE, OB_TAVERN, OB_PROP,             /* construcoes e objetos (props.h) */
    OB_FIRE,
    OB_BLOCK,                                 /* nao aparece: so barra a passagem (circulo) */
    OB_PAREDE                                 /* o mesmo, retangular (prop_info em world.c) */
};

typedef struct {
    int type;
    float x, y, z, yaw, s;
    float mir;         /* -1 = espelhado */
    float tilt;        /* tombado para o lado (so a tampa do tumulo) */
    float radius;      /* raio de colisao (0 = sem colisao); as pecas retangulares usam prop_info em world.c */
    int model;         /* modelo importado: TM_* (trees.h) ou PM_* (props.h) */
} Obj;

#define MAX_OBJS 700     /* construcoes, tumulos e pedras (arvores e arbustos ficam na vegetacao) */
extern Obj  w_objs[MAX_OBJS];
extern int  w_nobjs;

void  world_init(void);
float world_height(float x, float z);
V3    world_normal(float x, float z);
/* empurra um circulo (x,z,r) para fora dos objetos solidos; retorna 1 se colidiu */
int   world_collide(float *x, float *z, float r);
/* indice da casa n (0..3, na ordem em que foram postas) e ponto no seu sistema local (x lado, z frente) */
V3    world_house_point(int n, float lx, float lz);
/* objeto que estorva a camera: 1 = redondo (raio), 2 = retangular (ver world_cam_wall); altura acima de w_objs[i].y */
int   world_cam_block(int i, float *r, float *top);
float world_cam_lamps(int i, V3 p, V3 dir, float dist);
float world_cam_wall(int i, float x, float z, float dx, float dz);
float world_house_yaw(int n);
int   world_chest(int est, float x, float z, float yaw);    /* bau: 0 ferro, 1 nordico, 2 latao; devolve o indice da tampa */
void  world_chest_open(int i, float t);                     /* 0 fechado ... 1 aberto */
int   world_solid(float x, float y, float z);               /* o ponto esta dentro de uma parede, casa ou cerca? */
void  world_draw_terrain(void);
int  world_fundo(float livre, int n);     /* uma tarefa do trabalho de fundo (plat_fundo): malhas do chao e terreno que vai entrar na janela */
/* reflexo do ceu e das nuvens no lago (depois do terreno e dos objetos) */
void  world_draw_water_fx(float time);
void  world_draw_objects(void);
void  world_draw_clutter(void);      /* capim, flores e pedrinhas perto da camera */
void  world_draw_plants(void);       /* arvores e arbustos (modelo perto, impostor longe) */
int   world_plant_count(void);
int   world_window_bytes(void);   /* bytes das tabelas da janela (terreno + vegetacao) */
int   world_window_regens(void);  /* quantas vezes a janela foi gerada/recentrada */
void  world_window_stats(int *pending, int *max_verts_frame, int *meshes);
void  world_plants_stats(int *models, int *sprites, float *model_d);
int   world_trees_near(float x, float z, float rad, float (*out)[4], int max);

int  world_fires(float px, float pz, float range, V3 *pos, int *kind, int max);   /* kind: 0 forja; fogueira 1 cabana, 2 estrela, 3 caldeirao */
void world_set_campfires(int lit);   /* fogueiras dos acampamentos: acesas so a noite */
int  world_wolf_spots(float (*pts)[2], int max);   /* matilhas extras na mata fechada */
int  world_chimneys(float px, float pz, float range, V3 *pos, int max);
/* cemiterio de Valdrun: covas de onde saem os mortos e o tumulo do chefe */
#define CEM_GRAVES 8
void world_grave(int i, V3 *pos, float *yaw);        /* meio da cova i e a frente dela (para o portao) */
void world_grave_open(int i, int aberta);            /* monte fechado ou buraco com a terra revirada */
void world_mound_open(float x, float z, int aberta); /* o mesmo para o monte que estiver ali (se houver) */
void world_boss_tomb(V3 *pos, float *yaw);
void world_boss_lid(float t);                        /* tampa do tumulo: 0 no lugar ... 1 caida ao lado */
int  world_in_cemetery(float x, float z, float folga);
V3   world_cem_point(float lx, float lz);            /* ponto local (x lado, z para o portao) no mundo */
/* janelas e lampioes: 0 = dia (apagados) ... 1 = noite */
extern float w_window_light;
float world_lamp_k(void);                          /* forca da luz dos lampioes nas coisas em volta (0 a 1) */
int  world_lamps(float px, float pz, float range, V3 *pos, int max);     /* lampioes perto de um ponto */

#endif
