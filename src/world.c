/* Lendas do Norte - terreno procedural, objetos do cenario e colisao */
#ifdef HOST_BUILD
#define _POSIX_C_SOURCE 199309L      /* clock_gettime, para medir no simulador */
#endif
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef HOST_BUILD
#include <time.h>
#endif
#include "world.h"
#include "render.h"
#include "vu1.h"
#include "tex.h"
#include "platform.h"
#include "trees.h"
#include "props.h"
#include "road.h"
#include "mapa.h"
#include "longe.h"

#define T_UV 0.42f     /* repeticoes da textura do solo por metro */
#define T_ROCHA 0.17f  /* a da pedra a pique, maior */
#define T_ALTO  0.50f  /* de lado, a textura estica para cima: a pedra racha em pe */

#define CHUNK 8

/* altura em 16 bits: passos de 1/64 m, de -16 a 1008 m */
#define HGT(e) ((float)(e) * (1.0f / 64.0f) - 16.0f)
static int camp_lit = 1;          /* fogueiras dos acampamentos acesas (so a noite; game.c decide) */
/* grade global de vertices de 2 m (i, j podem ser negativos): o valor mora na janela de
   streaming quando ela cobre o vertice; fora dela, e gerado proceduralmente com a mesma
   quantizacao, cor e sombra de antes -- nenhuma tabela do mapa inteiro fica residente */
#define VT_LISO 15     /* grama sem capim por cima (debaixo das estradas, do calcamento e dos caminhos) */
static float grid_h(int i, int j);
static Col grid_col(int i, int j);
static int grid_cell_tex(int i, int j);
static int tree_vu[TREE_NMODELS * 2];   /* malha da VU1 de cada modelo da natureza (perto, longe) */
static int prop_vu[PM_COUNT * 2];       /* malha da VU1 das casas e objetos: as de perto vem e vao (prop_stream) */
static unsigned char prop_lit[PM_COUNT * 2];   /* luz dos lampioes na malha: 0 nao tem, 1 falta escrever, 2 certa */
static unsigned short hgt_enc(float h)
{
    float v = (h + 16.0f) * 64.0f + 0.5f;
    return (unsigned short)(v < 0.0f ? 0.0f : v > 65535.0f ? 65535.0f : v);
}
/* alturas das faixas de terra das estradas e dos acampamentos por cima do terreno */
#define LIFT_BED  0.030f
#define LIFT_EDGE 0.036f
#define LIFT_RUT  0.042f

Obj w_objs[MAX_OBJS];
int w_nobjs;

/* ---------- vegetacao: arvores e arbustos em registros de 10 bytes, numa grade de 16 m ----------
   (um Obj tem 72 bytes; com milhares de arvores nao caberia na memoria) */
typedef struct {
    unsigned short x, z;           /* posicao em 1/64 m */
    short y;                       /* altura do chao em 1/64 m */
    unsigned char yaw, s;          /* giro (256 = volta inteira) e escala (1/128) */
    unsigned char model, flags;    /* TM_*; bit 0 = arvore (tronco colide), bit 1 = pedra (colide se for grande) */
} Plant;
#define PG_CELL 16.0f              /* grade de 16 m da vegetacao (a mesma dos pedacos) */
static int prop_mesh(int i);
static float qsite[3][2];          /* lugares das missoes das vilas (escolhidos na carga) */
#define N_CAMPS 3
static float camps[N_CAMPS][2];    /* acampamentos de bandidos */
static float camp_h[N_CAMPS];      /* altura do centro de cada clareira (raw_height) */
static int camps_flat;             /* acampamentos escolhidos: raw_height aplana em volta deles */
static float camp_dist(float x, float z)
{
    float best = 1e9f;
    int k;
    for (k = 0; k < N_CAMPS; k++) { float d = dist2d(x, z, camps[k][0], camps[k][1]); if (d < best) best = d; }
    return best;
}

/* ---------- ruido ---------- */

static float hash2(int x, int z)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFF) / 65535.0f;
}

static float vnoise(float x, float z)
{
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - (float)ix, fz = z - (float)iz;
    float a = hash2(ix, iz), b = hash2(ix + 1, iz);
    float c = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
    fx = fx * fx * (3.0f - 2.0f * fx);
    fz = fz * fz * (3.0f - 2.0f * fz);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fz);
}

static float fbm(float x, float z)
{
    return vnoise(x, z) * 0.55f + vnoise(x * 2.1f + 17.0f, z * 2.1f + 9.0f) * 0.3f +
           vnoise(x * 4.3f + 41.0f, z * 4.3f + 23.0f) * 0.15f;
}


static const float vilas[4][2] = { { VILLAGE_X, VILLAGE_Z }, { 200.0f, 200.0f }, { 800.0f, 300.0f }, { 300.0f, 800.0f } };

float world_village_dist(float x, float z)
{
    int i;
    float best = 1e9f;
    for (i = 0; i < 4; i++) {
        float d = dist2d(x, z, vilas[i][0], vilas[i][1]);
        if (d < best) best = d;
    }
    return best;
}
float mapa_vnoise(float x, float z) { return vnoise(x, z); }

/* cabana da serra, na beira da trilha de Freixal */
#define CAB_X 373.5f
#define CAB_Z 90.5f
static float faz_y, cab_y;                                                         /* chao da fazenda e da cabana */

/* o relevo antes das estradas */
static float base_height(float x, float z)
{
    float h = mapa_relevo(x, z), d;
    int i;
    d = dist2d(x, z, LAKE_X, LAKE_Z);
    if (d < 20.0f) h = lerpf(h, W_WATER - 1.7f, smooth(18.0f, 7.0f, d));
    for (i = 0; i < 4; i++) {
        d = dist2d(x, z, vilas[i][0], vilas[i][1]);
        if (d < 42.0f) h = lerpf(h, 5.0f, smooth(42.0f, 25.0f, d));
    }
    d = dist2d(x, z, TAVERN_X, TAVERN_Z);
    if (d < 15.0f) h = lerpf(h, 5.0f, smooth(15.0f, 8.0f, d));                 /* chao da taverna */
    d = dist2d(x, z, CEM_X, CEM_Z);
    if (d < 30.0f) h = lerpf(h, CEM_Y, smooth(30.0f, 18.0f, d));               /* chao do cemiterio */
    if (faz_y > 0.0f) {
        d = dist2d(x, z, FAZ_X, FAZ_Z - 3.0f);
        if (d < 32.0f) h = lerpf(h, faz_y, smooth(32.0f, 19.5f, d));
        d = dist2d(x, z, CAB_X, CAB_Z);
        if (d < 15.0f) h = lerpf(h, cab_y, smooth(15.0f, 6.0f, d));
    }
    return h;
}

/* ponte da estrada de Ventoalto: centro, altura do chao nas pontas e direcao (z local ao longo dela) */
#define PONTE_L 7.6f
#define PONTE_W 1.75f
static struct { float x, y, z, c, s, yaw; } ponte;
static int na_ponte(float x, float z, float *u, float *v)
{
    float dx = x - ponte.x, dz = z - ponte.z;
    if (fabsf(dx) > 20.0f || fabsf(dz) > 20.0f || ponte.y <= 0.0f) return 0;
    *u = dx * ponte.c - dz * ponte.s; *v = dx * ponte.s + dz * ponte.c;
    return 1;
}
static void ponte_init(void)
{
    float s, best = 1e9f, bs = 0.0f, x, z, dx, dz, w, y0 = 0.0f, y1 = 0.0f;
    for (s = 0.0f; s < road_len(1); s += 0.25f) {
        float d;
        road_at(1, s, &x, &z, &dx, &dz);
        d = mapa_rio(x, z, &w);
        if (d < best) { best = d; bs = s; }
    }
    road_at(1, bs - PONTE_L, &x, &z, &dx, &dz); road_bed(x, z, &y0);
    road_at(1, bs + PONTE_L, &ponte.x, &ponte.z, &dx, &dz); road_bed(ponte.x, ponte.z, &y1);
    dx = ponte.x - x; dz = ponte.z - z; w = sqrtf(dx * dx + dz * dz);
    ponte.x = (x + ponte.x) * 0.5f; ponte.z = (z + ponte.z) * 0.5f;
    ponte.s = dx / w; ponte.c = dz / w; ponte.yaw = atan2f(dx, dz);
    ponte.y = (y0 + y1) * 0.5f;
}

/* trapiche da praia de Brumafunda: comeca onde a areia tem a altura do piso e entra no mar (z cresce) */
#define CAIS_L 7.0f
#define CAIS_W 1.05f
static struct { float x, y, z; } cais;
static int no_cais(float x, float z) { return cais.y > 0.0f && fabsf(x - cais.x) < CAIS_W + 0.06f && fabsf(z - cais.z) < CAIS_L; }

/* pracas das vilas, cemiterio e patio do castelo: chao plano */
static int flat_ground(float x, float z)
{
    return world_village_dist(x, z) < 12.0f || dist2d(x, z, CEM_X, CEM_Z) < 18.0f || dist2d(x, z, TAVERN_X, TAVERN_Z) < 7.5f ||
           dist2d(x, z, CAST_X, CAST_Z) < CAST_R;
}

/* a estrada corre num leito plano de lado a lado, que se perde no relevo a uns 8 m */
static float raw_height(float x, float z)
{
    float h = base_height(x, z), y, w;
    if (camps_flat) {   /* clareira dos acampamentos: chao plano em volta do fogo */
        int k;
        for (k = 0; k < N_CAMPS; k++) {
            float d = dist2d(x, z, camps[k][0], camps[k][1]);
            if (d < 11.5f) h = lerpf(h, camp_h[k], smooth(11.5f, 5.7f, d));
        }
    }
    if (flat_ground(x, z)) return h;
    w = road_bed(x, z, &y);
    if (w > 0.0f) h = lerpf(h, y, w);
    y = mapa_rio_corta(x, z, h, W_WATER);                                       /* o rio passa por baixo da ponte */
    if (y < h) {                                                                /* aterro nas cabeceiras dela */
        float u, v;
        if (na_ponte(x, z, &u, &v)) y = lerpf(y, h, smooth(PONTE_L - 2.4f, PONTE_L - 0.4f, fabsf(v)) * smooth(4.6f, 2.6f, fabsf(u)));
    }
    return y;
}

/* montes das covas: quem passa por cima sobe um pouco */
#define MAX_MOUNDS 40
static struct { float x, z, c, s; int open; } mounds[MAX_MOUNDS];
static int nmounds;
static float mound_h(float x, float z)
{
    int i;
    for (i = 0; i < nmounds; i++) {
        float dx = x - mounds[i].x, dz = z - mounds[i].z, u, v;
        if (dx * dx + dz * dz > 1.4f) continue;
        u = fabsf(dx * mounds[i].c - dz * mounds[i].s) / 0.5f; v = (dx * mounds[i].s + dz * mounds[i].c) / 1.02f;
        if (u >= 1.0f || fabsf(v) >= 1.0f || mounds[i].open) continue;
        return 0.29f * (1.0f - u * u) * (1.0f - v * v * v * v);
    }
    return 0.0f;
}

static Col ground_look(float x, float z, float h, V3 n, int *tex);
static float sun_light(V3 n);
static float ground_height(float x, float z);
float world_height(float x, float z)
{
    float h = ground_height(x, z), u, v;
    if (nmounds && h < 12.0f) h += mound_h(x, z);
    if (no_cais(x, z)) h = fmaxf(h, cais.y);
    if (na_ponte(x, z, &u, &v) && fabsf(u) < PONTE_W && fabsf(v) < PONTE_L + 0.45f) h = fmaxf(h, ponte.y + 0.05f + 0.34f * (1.0f - v * v / (PONTE_L * PONTE_L)));
    return h;
}

static float ground_height(float x, float z)
{
    float gx = x / W_CELL, gz = z / W_CELL, fx, fz;
    int i = (int)floorf(gx), j = (int)floorf(gz);
    fx = gx - (float)i; fz = gz - (float)j;
    if (fx >= fz)
        return grid_h(i,j) + (grid_h(i + 1,j) - grid_h(i,j)) * fx + (grid_h(i + 1,j + 1) - grid_h(i + 1,j)) * fz;
    return grid_h(i,j) + (grid_h(i,j + 1) - grid_h(i,j)) * fz + (grid_h(i + 1,j + 1) - grid_h(i,j + 1)) * fx;
}
V3 world_normal(float x, float z)
{
    float e = 1.0f, u, v;
    if (no_cais(x, z) || (na_ponte(x, z, &u, &v) && fabsf(u) < PONTE_W && fabsf(v) < PONTE_L + 0.45f)) return v3(0.0f, 1.0f, 0.0f);
    float hl = world_height(x - e, z), hr = world_height(x + e, z);
    float hd = world_height(x, z - e), hu = world_height(x, z + e);
    return v3norm(v3(hl - hr, 2.0f * e, hd - hu));
}

/* ---------- objetos ---------- */

/* construcoes e objetos (PM_*): colisao (meia-largura e meia-profundidade; so a primeira = circulo), estorvo da camera (raio e
   topo) e distancia em que troca para a versao de longe */
typedef struct { float hx, hz, camr, camtop, lod; } PropInfo;
enum { PAREDE_PORTAO = PM_COUNT, PAREDE_PONTE, PAREDE_CAIS, N_PROPINFO };          /* paredes que nao aparecem (OB_PAREDE) */
static const PropInfo prop_info[N_PROPINFO] = {
    [PM_HOUSE]      = { 3.10f, 2.40f, 3.3f, 5.6f, 16.0f },  [PM_HOUSE2]   = { 3.05f, 2.40f, 3.3f, 5.8f, 16.0f },
    [PM_HOUSE3]     = { 3.00f, 2.40f, 3.3f, 5.8f, 16.0f },  [PM_TAVERN]   = { 4.95f, 3.15f, 5.0f, 7.0f, 17.0f },
    [PM_SIGN_SHOP]  = { 0.00f, 0.00f, 0.0f, 0.0f, 18.0f },  [PM_SIGN_SMITH] = { 0.00f, 0.00f, 0.0f, 0.0f, 18.0f },
    [PM_FENCE]      = { 2.00f, 0.12f, 0.0f, 0.0f, 12.0f },  [PM_CRATE]    = { 0.55f, 0.00f, 0.72f, 0.95f, 11.0f },
    [PM_WELL]       = { 1.10f, 0.00f, 1.35f, 2.5f, 14.0f }, [PM_STALL]    = { 1.00f, 0.00f, 1.7f, 2.5f, 14.0f },
    [PM_FORGE]      = { 1.60f, 0.00f, 1.9f, 2.7f, 14.0f },  [PM_TABLE]    = { 1.00f, 0.00f, 1.25f, 1.05f, 12.0f },
    [PM_BARREL]     = { 0.45f, 0.00f, 0.58f, 0.95f, 11.0f }, [PM_POST]    = { 0.18f, 0.00f, 0.0f, 0.0f, 12.0f },
    [PM_BOARD]      = { 0.00f, 0.00f, 0.0f, 0.0f, 12.0f },  [PM_LAMPPOST] = { 0.20f, 0.00f, 0.0f, 0.0f, 14.0f },
    [PM_TOMB_RUNE]  = { 0.58f, 0.24f, 0.6f, 2.0f, 16.0f },  [PM_TOMB_SLAB] = { 0.48f, 0.22f, 0.0f, 0.0f, 15.0f },
    [PM_TOMB_BROKEN] = { 0.48f, 0.24f, 0.0f, 0.0f, 15.0f }, [PM_TOMB_CROSS] = { 0.38f, 0.28f, 0.0f, 0.0f, 15.0f },
    [PM_TOMB_WOOD]  = { 0.16f, 0.00f, 0.0f, 0.0f, 15.0f },  [PM_MOUND]    = { 0.00f, 0.00f, 0.0f, 0.0f, 13.0f },
    [PM_MOUND_OPEN] = { 0.00f, 0.00f, 0.0f, 0.0f, 13.0f },  [PM_BOSS_TOMB] = { 1.22f, 1.86f, 0.0f, 0.0f, 20.0f },
    [PM_BOSS_LID]   = { 0.00f, 0.00f, 0.0f, 0.0f, 20.0f },  [PM_CEM_WALL] = { 1.52f, 0.28f, 0.0f, 0.0f, 14.0f },
    [PM_CEM_WALL2]  = { 1.52f, 0.28f, 0.0f, 0.0f, 14.0f },  [PM_CEM_PILLAR] = { 0.42f, 0.00f, 0.0f, 0.0f, 15.0f },
    [PM_CEM_GATE]   = { 0.00f, 0.00f, 0.0f, 0.0f, 18.0f },  [PM_DEADTREE] = { 0.32f, 0.00f, 0.0f, 0.0f, 14.0f },
    [PM_CANDLES]    = { 0.30f, 0.00f, 0.0f, 0.0f, 10.0f },
    [PM_FIRE_CABANA] = { 0.66f, 0.00f, 0.0f, 0.0f, 16.0f }, [PM_FIRE_ESTRELA] = { 0.74f, 0.00f, 0.0f, 0.0f, 16.0f },
    [PM_FIRE_PANELA] = { 0.92f, 0.00f, 0.0f, 0.0f, 17.0f },
    [PM_CABANA]     = { 2.70f, 3.05f, 3.4f, 5.4f, 20.0f },  [PM_CELEIRO]  = { 3.40f, 4.85f, 4.9f, 6.2f, 30.0f },
    [PM_CASA_BAIXA] = { 3.10f, 2.12f, 3.2f, 5.0f, 22.0f },  [PM_CERCA1]   = { 2.00f, 0.12f, 0.0f, 0.0f, 14.0f },
    [PM_CERCA2]     = { 2.00f, 0.12f, 0.0f, 0.0f, 14.0f },  [PM_CERCA3]   = { 2.00f, 0.12f, 0.0f, 0.0f, 14.0f },
    [PM_CARRO]      = { 0.95f, 1.60f, 0.0f, 0.0f, 13.0f },  [PM_POCO]     = { 1.52f, 0.00f, 1.3f, 1.5f, 14.0f },
    [PM_PONTE]      = { 0.00f, 0.00f, 0.0f, 0.0f, 26.0f },  [PM_FARDO]    = { 0.64f, 0.66f, 0.0f, 0.0f, 12.0f },
    [PM_TINA]       = { 0.94f, 0.00f, 0.0f, 0.0f, 12.0f },  [PM_TORA]     = { 2.00f, 0.22f, 0.0f, 0.0f, 13.0f },
    [PM_BAU_FERRO]  = { 0.54f, 0.37f, 0.0f, 0.0f, 9.0f },   [PM_BAU_FERRO_T] = { 0.00f, 0.00f, 0.0f, 0.0f, 9.0f },
    [PM_BAU_NORTE]  = { 0.60f, 0.50f, 0.0f, 0.0f, 9.0f },   [PM_BAU_NORTE_T] = { 0.00f, 0.00f, 0.0f, 0.0f, 9.0f },
    [PM_BAU_LATAO]  = { 0.54f, 0.37f, 0.0f, 0.0f, 9.0f },   [PM_BAU_LATAO_T] = { 0.00f, 0.00f, 0.0f, 0.0f, 9.0f },
    [PM_CAST_TORRE] = { 3.60f, 0.00f, 3.7f, 13.0f, 26.0f }, [PM_CAST_MURO] = { 4.00f, 0.98f, 4.0f, 7.8f, 22.0f },
    [PM_CAST_PORTAO] = { 0.00f, 0.00f, 0.0f, 0.0f, 26.0f }, [PM_CAST_TORREAO] = { 6.55f, 5.55f, 8.4f, 15.0f, 30.0f },
    [PM_CAST_PALACIO] = { 5.35f, 2.85f, 5.6f, 11.0f, 26.0f }, [PM_CAST_TORRINHA] = { 1.85f, 0.00f, 1.9f, 14.0f, 22.0f },
    [PM_CAST_MURETA] = { 2.06f, 0.30f, 0.0f, 0.0f, 16.0f },
    [PM_CASTELO]    = { 0.00f, 0.00f, 0.0f, 0.0f, 0.0f },
    [PM_CABANA2]    = { 2.10f, 2.62f, 3.0f, 4.6f, 18.0f },  [PM_CASA_PRAIA] = { 3.10f, 2.12f, 3.2f, 5.0f, 18.0f },
    [PM_HORTA]      = { 0.00f, 0.00f, 0.0f, 0.0f, 15.0f },  [PM_BARCO]    = { 0.72f, 2.05f, 0.0f, 0.0f, 15.0f },
    [PM_REDES]      = { 1.80f, 0.16f, 0.0f, 0.0f, 15.0f },  [PM_LENHA]    = { 1.36f, 0.52f, 0.0f, 0.0f, 14.0f },
    [PM_PALHEIRO]   = { 1.52f, 0.00f, 1.6f, 2.4f, 15.0f },  [PM_MOINHO]   = { 2.50f, 0.00f, 2.6f, 8.6f, 26.0f },
    [PM_PAS]        = { 0.00f, 0.00f, 0.0f, 0.0f, 26.0f },  [PM_CAIS]     = { 0.00f, 0.00f, 0.0f, 0.0f, 20.0f },
    [PAREDE_PORTAO] = { 1.12f, 2.70f, 3.0f, 9.4f, 0.0f },   [PAREDE_PONTE] = { 0.10f, 7.70f, 0.0f, 0.0f, 0.0f },
    [PAREDE_CAIS]   = { 0.10f, 6.60f, 0.0f, 0.0f, 0.0f },
};

#define SEM_MODELO(o) ((o)->type == OB_BLOCK || (o)->type == OB_PAREDE)
static int nature(int type) { return type == OB_PINE || type == OB_ROCK || type == OB_STUMP || type == OB_BUSH; }

static Obj *new_obj(int type, float x, float z, float yaw, float s, int model, float radius)
{
    static Obj sobra;
    Obj *o = w_nobjs < MAX_OBJS ? &w_objs[w_nobjs++] : &sobra;
    memset(o, 0, sizeof(*o));
    o->type = type; o->x = x; o->z = z; o->yaw = yaw; o->s = s; o->mir = 1.0f;
    o->y = world_height(x, z);
    o->model = model;
    o->radius = radius;
    return o;
}

/* construcao ou objeto de props.h; mir = -1: espelhado */
static Obj *add_prop(int model, float x, float z, float yaw, float s)
{
    const PropInfo *p = &prop_info[model];
    int type = model == PM_TAVERN ? OB_TAVERN : model == PM_HOUSE || model == PM_HOUSE2 || model == PM_HOUSE3 || model == PM_CABANA || model == PM_CELEIRO ||
               model == PM_CASA_BAIXA || model == PM_CABANA2 || model == PM_CASA_PRAIA || model == PM_MOINHO ? OB_HOUSE : OB_PROP;
    Obj *o = new_obj(type, x, z, yaw, s, model, fmaxf(p->hx, p->hz) * s);
    o->y -= type != OB_PROP || model == PM_SIGN_SHOP || model == PM_SIGN_SMITH ? 0.08f : 0.03f;      /* enterrado um pouco */
    return o;
}

/* so barra a passagem (peca de um modelo maior) */
static void add_block(float x, float z, float r) { new_obj(OB_BLOCK, x, z, 0.0f, 1.0f, 0, r); }

/* parede reta que nao aparece (PAREDE_*) */
static void add_parede(int k, float x, float y, float z, float yaw) { new_obj(OB_PAREDE, x, z, yaw, 1.0f, k, fmaxf(prop_info[k].hx, prop_info[k].hz))->y = y; }

/* pedra ou toco (natureza) */
static Obj *add_obj(int type, float x, float z, float yaw, float s)
{
    return new_obj(type, x, z, yaw, s, type == OB_STUMP ? TM_STUMP1 : type == OB_ROCK ? TM_ROCK1 : TM_BUSH1,
                   type == OB_ROCK ? 0.75f * s : type == OB_STUMP ? 0.45f : 0.0f);
}

/* fogueira de acampamento (PM_FIRE_*), acesa so a noite; model < 0: o fogo da forja, sempre aceso (as brasas sao do modelo dela) */
static Obj *add_fire(int model, float x, float z, float yaw)
{
    return new_obj(OB_FIRE, x, z, yaw, model < 0 ? 0.45f : 1.0f, model < 0 ? 0 : model, model < 0 ? 0.0f : prop_info[model].hx);
}
#define IS_CAMPFIRE(o) ((o)->type == OB_FIRE && (o)->s > 0.99f)

/* ponto local de um objeto (x lado, z frente) no mundo */
static V3 obj_point(const Obj *o, float lx, float ly, float lz)
{
    float c = cosf(o->yaw) * o->s, sn = sinf(o->yaw) * o->s;
    lx *= o->mir;
    return v3(o->x + lx * c + lz * sn, o->y + ly * o->s, o->z - lx * sn + lz * c);
}

/* ---------- vegetacao: geracao ---------- */
static unsigned int phash(int a, int b, int c)
{
    unsigned int h = (unsigned int)a * 73856093u ^ (unsigned int)b * 19349663u ^ (unsigned int)c * 83492791u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

static float prand(unsigned int *h)
{
    *h = *h * 1103515245u + 12345u;
    return (float)((*h >> 8) & 0xFFFF) / 65536.0f;
}

/* manchas de floresta do mapa pronto, com a borda recortada: 0..1 */
static float forest_density(float x, float z)
{
    float f = mapa_grade(mapa_mata, x, z);
    return f <= 0.02f ? 0.0f : clampf(f + (vnoise(x * 0.055f + 11.0f, z * 0.055f + 7.0f) - 0.5f) * 0.20f + (vnoise(x * 0.13f, z * 0.13f + 3.0f) - 0.5f) * 0.08f, 0.0f, 1.0f);
}

float world_forest_density(float x, float z) { return forest_density(x, z); }

/* trigais em volta da fazenda: centro, meias medidas e giro. Devolve 1 dentro (com a beira ondulada), caindo a 0 em 3 m */
#define CEL_X 636.5f       /* celeiro e casa da fazenda */
#define CEL_Z 379.0f
#define CBX_X 663.0f
#define CBX_Z 379.5f
static const float trigais[][5] = { { 626.0f, 409.0f, 18.0f, 24.0f, 0.10f }, { 672.0f, 391.0f, 13.0f, 15.0f, 0.25f }, { 690.0f, 440.0f, 34.0f, 25.0f, -0.30f }, { 640.4f, 455.3f, 27.0f, 19.5f, 0.607f },
    { 848.0f, 311.0f, 17.0f, 21.0f, 0.15f }, { 786.0f, 345.0f, 21.0f, 13.0f, 0.10f } };
#define N_TRIGAIS ((int)(sizeof(trigais) / sizeof(trigais[0])))
static int tg_sem;         /* o pedaco inteiro que esta sendo medido fica longe das estradas (1), do rio (2): nem mede ate eles */
static float trigo(float x, float z)
{
    static float giro[N_TRIGAIS][2];
    float m = 0.0f, w, vn = -1.0f;
    int i;
    if (!((x > 590.0f && x < 750.0f && z > 360.0f && z < 500.0f) || (x > 760.0f && x < 872.0f && z > 284.0f && z < 364.0f))) return 0.0f;
    if (giro[0][0] == 0.0f) for (i = 0; i < N_TRIGAIS; i++) { giro[i][0] = cosf(trigais[i][4]); giro[i][1] = sinf(trigais[i][4]); }
    for (i = 0; i < N_TRIGAIS; i++) {
        const float *t = trigais[i];
        float c = giro[i][0], s = giro[i][1], dx = x - t[0], dz = z - t[1], u, v;
        u = t[2] - fabsf(dx * c - dz * s); v = t[3] - fabsf(dx * s + dz * c);
        u = fminf(u, v);
        if (u <= -2.5f) continue;
        if (vn < 0.0f) vn = vnoise(x * 0.3f, z * 0.3f);
        m = fmaxf(m, smooth(-1.5f, 1.5f, u + (vn - 0.5f) * 2.0f));
    }
    if (m <= 0.0f) return 0.0f;
    if (x < 690.0f && z < 425.0f) {      /* para fora das cercas do patio da fazenda (ver lugares_monta) */
        float a = (637.0f - x) * 0.829f + (z - 401.6f) * 0.563f, b = (x - 671.2f) * 0.908f + (z - 386.0f) * 0.420f, c = (x - 665.2f) * 0.376f + (z - 399.0f) * 0.926f;
        m *= smooth(0.9f, 2.2f, fmaxf(a, fmaxf(b, c)));
        if (m <= 0.0f) return 0.0f;
    }
    if (!(tg_sem & 1)) m *= smooth(3.4f, 4.6f, road_dist(x, z));
    if (!(tg_sem & 2) && m > 0.0f && mapa_rio(x, z, &w) < w + 9.0f) return 0.0f;
    return m * smooth(14.0f, 16.0f, dist2d(x, z, FAZ_X, FAZ_Z)) * smooth(7.0f, 8.0f, dist2d(x, z, CEL_X, CEL_Z)) * smooth(5.5f, 6.5f, dist2d(x, z, CBX_X, CBX_Z));
}
float world_wheat(float x, float z) { return trigo(x, z); }
static int trigo_perto(float x, float z) { return (x > 580.0f && x < 760.0f && z > 350.0f && z < 510.0f) || (x > 755.0f && x < 890.0f && z > 275.0f && z < 380.0f); }

/* campo de flores da serra */
static float florido(float x, float z)
{
    float dx = (x - 446.0f) / 84.0f, dz = (z - 12.0f) / 78.0f, d = dx * dx + dz * dz;
    return d > 1.6f ? 0.0f : smooth(1.3f, 0.5f, d + (vnoise(x * 0.05f, z * 0.05f) - 0.5f) * 0.7f);
}

/* arvores postas a mao, entre as casas das vilas e em volta da fazenda e do castelo */
#define MAX_FIXAS 48
static struct { float x, y, z, s; short model; unsigned char yaw; } fixas[MAX_FIXAS];
static int n_fixas;

/* tipos de planta: arbusto, arvore e pedra solta; vagas por lado em cada celula de 16 m */
enum { PK_ARBUSTO, PK_ARVORE, PK_PEDRA, PK_N };
static const float pk_slot[PK_N] = { PG_CELL / 5.0f, PG_CELL / 3.0f, PG_CELL / 4.0f };

/* lugar livre para planta: longe das vilas, do cemiterio, das estradas, da agua, da neve, das encostas e das construcoes */
static int plant_spot(float x, float z, float h, int kind)
{
    int i, tree = kind == PK_ARVORE;
    float pad = tree ? 1.0f : 0.0f;
    if (tree && road_dist(x, z) < 5.6f) return 0;                              /* a copa nao fecha a estrada */
    if (kind != PK_PEDRA) {
        if (h < W_WATER + 0.6f + pad * 0.1f || h > 116.0f - pad * 4.0f || (z > 830.0f && z < 1000.0f && h < W_WATER + 4.2f)) return 0;      /* nem na areia da praia */
        if (world_normal(x, z).y < (h > 13.0f ? 0.70f : 0.78f)) return 0;
    }
    if (road_dist(x, z) < 2.8f + pad) return 0;
    if (x < 140.0f || z < 64.0f || x > 900.0f || z > 900.0f) return 1;                /* fora daqui nao ha nada construido */
    if (dist2d(x, z, VILLAGE_X, VILLAGE_Z + 6.0f) < 28.0f + pad * 4.0f) return 0;
    for (i = 1; i < 4; i++) if (dist2d(x, z, vilas[i][0], vilas[i][1]) < (i == 1 ? 23.0f : 26.0f) + pad * 4.0f) return 0;
    if (dist2d(x, z, CEM_X, CEM_Z) < 18.5f + pad * 3.0f) return 0;
    if (dist2d(x, z, CAST_X, CAST_Z) < CAST_R + 3.0f + pad) return 0;
    if (dist2d(x, z, FAZ_X, FAZ_Z) < 15.0f + pad * 5.0f || trigo(x, z) > 0.05f) return 0;
    if (kind != PK_PEDRA && dist2d(x, z, CAB_X - 3.0f, CAB_Z - 6.0f) < 10.0f + pad * 4.5f) return 0;      /* a clareira da cabana, aberta para a trilha */
    if (dist2d(x, z, qsite[0][0], qsite[0][1]) < 3.0f) return 0;   /* machado perdido (na mata, mas visivel) */
    if (dist2d(x, z, qsite[1][0], qsite[1][1]) < 9.0f + pad * 3.0f) return 0;    /* toca dos lobos */
    if (dist2d(x, z, qsite[2][0], qsite[2][1]) < 10.5f + pad * 3.0f) return 0;   /* cemiterio pequeno */
    for (i = 0; i < N_CAMPS; i++)
        if (dist2d(x, z, camps[i][0], camps[i][1]) < 9.0f + pad * 4.0f) return 0;      /* acampamentos */
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float m = (o->type == OB_HOUSE || o->type == OB_TAVERN) ? (tree ? 9.0f : 6.5f) : o->radius + 1.0f + pad;
        if (o->model == PM_HORTA && o->type == OB_PROP) m = 4.0f;
        if (fabsf(o->x - x) < m && fabsf(o->z - z) < m && dist2d(x, z, o->x, o->z) < m) return 0;
    }
    for (i = 0; i < n_fixas; i++) if (fabsf(fixas[i].x - x) < 6.0f && fabsf(fixas[i].z - z) < 6.0f && dist2d(x, z, fixas[i].x, fixas[i].z) < (tree ? 6.0f : 1.6f)) return 0;
    return 1;
}


static int floor_div(int a, int b) { int q = a / b; return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q; }

/* Uma planta deterministica do slot (a, b): a mesma conta que a vegetacao residente fazia
   no nucleo, agora valida para o mundo inteiro (slots negativos inclusive). Devolve 1 se a
   planta existe naquele slot. E a fonte unica: a janela gera as plantas com ela e a sombra
   assada do chao consulta as plantas vizinhas com ela, entao sombra e planta nunca divergem. */
static int plant_candidate_cached(int a, int b, int tree, float *ox, float *oz, float *os);
static int plant_candidate(int a, int b, int kind, float *ox, float *oz, float *oy, float *os, int *omodel, float *oyaw)
{
    static const float off_[PK_N] = { 0.10f, 0.15f, 0.08f }, span_[PK_N] = { 0.80f, 0.70f, 0.84f };
    float slot = pk_slot[kind];
    unsigned hh = phash(a, b, 2 - kind + (kind == PK_PEDRA) * 5);
    float x = ((float)a + off_[kind] + span_[kind] * prand(&hh)) * slot;
    float z = ((float)b + off_[kind] + span_[kind] * prand(&hh)) * slot;
    float f, pr, y, sc;
    int model;
    if (kind == PK_PEDRA) {
        /* pedras: nas margens do rio, no pe das falesias e das encostas, na praia e soltas nos campos do leste e da serra */
        float w, d = mapa_rio(x, z, &w), roll = prand(&hh), tam = prand(&hh);
        y = world_height(x, z);
        if (d < w + 3.4f && d > w - 2.2f && roll < 0.90f && z < 900.0f) {        /* margem: fileira de pedras roladas, deitada ao longo da beira da agua */
            float u, gx = mapa_rio(x + 0.6f, z, &u) - mapa_rio(x - 0.6f, z, &u), gz = mapa_rio(x, z + 0.6f, &u) - mapa_rio(x, z - 0.6f, &u), l = sqrtf(gx * gx + gz * gz) + 1e-4f, e = d - w - 0.45f * tam;
            gx /= l; gz /= l;
            /* sem sair da celula de 16 m: e por ela que a janela gera e guarda as plantas */
            x = clampf(x - gx * e, (float)floor_div(a, 4) * PG_CELL + 0.05f, (float)(floor_div(a, 4) + 1) * PG_CELL - 0.05f);
            z = clampf(z - gz * e, (float)floor_div(b, 4) * PG_CELL + 0.05f, (float)(floor_div(b, 4) + 1) * PG_CELL - 0.05f);
            y = world_height(x, z);
            if (y < W_WATER - 0.75f || !plant_spot(x, z, y, kind) || road_dist(x, z) < 5.4f) return 0;      /* nem na cabeceira da ponte */
            *ox = floorf(x * 64.0f + 0.5f) / 64.0f; *oz = floorf(z * 64.0f + 0.5f) / 64.0f; *oy = (float)(short)(fmaxf(y + 0.04f, W_WATER - 0.03f) * 64.0f) / 64.0f;
            *omodel = TM_SEIXO1 + (int)(prand(&hh) * 1.99f);
            *os = (float)(unsigned char)((0.95f + 0.50f * prand(&hh)) * 128.0f) / 128.0f;
            *oyaw = fmodf((atan2f(-gx, -gz) + (prand(&hh) < 0.5f ? PI_F : 0.0f)) * (256.0f / 6.2831853f) + 512.0f, 256.0f);
            return 1;
        }
        if (d < w + 6.0f) {
            float e = d - w;
            pr = e < -0.9f ? 0.15f : e < 2.6f ? 0.45f : 0.12f;
            sc = 0.36f + 0.95f * tam * tam + (tam > 0.90f ? 0.45f : 0.0f);
        } else {
            V3 n = world_normal(x, z);
            pr = 0.012f; sc = 0.35f + 0.8f * tam * tam;
            if (y > 13.0f) pr = 0.05f + 0.10f * smooth(0.90f, 0.75f, n.y);
            if (z > 830.0f && y < 4.5f && y > 0.7f) { pr = y < 2.7f ? 0.17f : 0.05f; sc = 0.45f + 1.1f * tam * tam; }      /* na praia e dentro da agua rasa */
            if (x > 830.0f && z < 760.0f && y < 40.0f) {                   /* blocos claros nos campos do leste, em grupos */
                float g = smooth(0.52f, 0.68f, vnoise(x * 0.043f + 3.0f, z * 0.043f));
                pr = 0.02f + 0.34f * g; sc = 0.5f + 1.7f * tam * tam * g;
            }
            if (mapa_falesia_perto(x - 14.0f, z - 14.0f, x + 14.0f, z + 14.0f) && n.y > 0.75f) { pr += 0.13f; sc += 0.4f * tam; }
            if (n.y < 0.62f) return 0;
        }
        if (roll > pr || (y < W_WATER - 0.9f)) return 0;
        model = TM_ROCK1 + (int)(prand(&hh) * 2.99f);
        {   /* de vez em quando, uma das formacoes grandes, conforme o lugar */
            static const unsigned char serra[4] = { TM_PEDRA1, TM_PEDRA3, TM_PEDRA4, TM_PEDRA6 }, campo[4] = { TM_PEDRA8, TM_PEDRA8, TM_PEDRA6, TM_PEDRA5 },
                                       mata_[4] = { TM_PEDRA7, TM_PEDRA7, TM_PEDRA1, TM_PEDRA4 }, mar[4] = { TM_PEDRA8, TM_PEDRA4, TM_PEDRA1, TM_PEDRA6 };
            const unsigned char *lista = x > 830.0f && z < 760.0f ? campo : z > 800.0f ? mar : y > 13.0f ? serra : mata_;
            float q = prand(&hh);
            if (q < (d < w + 6.0f ? 0.07f : x > 830.0f || y > 13.0f ? 0.42f : 0.30f)) { model = lista[(int)(prand(&hh) * 3.99f)]; sc = 0.62f + 0.75f * prand(&hh); }
        }
    } else {
        f = forest_density(x, z);
        if (kind == PK_ARVORE) {
            float w, d = f < 0.5f ? mapa_rio(x, z, &w) : 99.0f;
            pr = smooth(0.5f, 0.6f, f) * 0.92f + 0.012f;
            if (d < 26.0f && d > w + 4.0f) pr += 0.34f * smooth(0.50f, 0.66f, vnoise(x * 0.034f + 60.0f, z * 0.034f)) * smooth(24.0f, 14.0f, d);      /* arvores grandes na beira do rio, em grupos */
        }
        else {
            float edge = smooth(0.42f, 0.5f, f) * (1.0f - smooth(0.56f, 0.64f, f));
            pr = edge * 0.38f + smooth(0.55f, 0.62f, f) * 0.12f + 0.025f;
        }
        if (prand(&hh) > pr) return 0;
        if (kind == PK_ARBUSTO) {           /* arbusto nao nasce encostado numa arvore da mesma celula de 16 m */
            int ci = floor_div(a, 5), cj = floor_div(b, 5), ta, tb;
            for (ta = ci * 3; ta < ci * 3 + 3; ta++)
                for (tb = cj * 3; tb < cj * 3 + 3; tb++) {
                    float tx, tz, ts, dx, dz;
                    if (!plant_candidate_cached(ta, tb, 1, &tx, &tz, &ts)) continue;
                    dx = x - tx; dz = z - tz;
                    if (dx * dx + dz * dz < 1.4f * 1.4f) return 0;
                }
        }
        y = world_height(x, z);
        if (kind == PK_ARVORE) {
            int pinho = prand(&hh) < smooth(0.25f, 0.75f, mapa_grade(mapa_pinho, x, z));
            model = pinho ? TM_PINE1 + (int)(prand(&hh) * 1.99f) : TM_FRONDE1 + (int)(prand(&hh) * 1.99f);
            sc = 0.80f + 0.62f * prand(&hh) + (f < 0.45f ? 0.25f : 0.0f);         /* as que crescem sozinhas abrem mais a copa */
            if (pinho) sc = 0.72f + 0.62f * prand(&hh);
        } else { model = TM_BUSH1 + (int)(prand(&hh) * 2.99f); sc = 0.8f + 0.6f * prand(&hh); }
    }
    if (!plant_spot(x, z, y, kind)) return 0;
    if (kind == PK_PEDRA && road_dist(x, z) < 2.2f + TREE_LOD(model * 2)->radius * sc) return 0;        /* as grandes nao entram na estrada */
    *ox = floorf(x * 64.0f + 0.5f) / 64.0f;   /* a posicao guardada no registro de 10 bytes */
    *oz = floorf(z * 64.0f + 0.5f) / 64.0f;
    *oy = (float)(short)(y * 64.0f) / 64.0f;
    *omodel = model;
    *os = (float)(unsigned char)(clampf(sc, 0.05f, 1.99f) * 128.0f) / 128.0f;
    *oyaw = prand(&hh) * 255.0f;
    if (kind == PK_PEDRA) *oyaw = fmodf(*oyaw * 0.28f + 220.0f, 256.0f);          /* pedra: giro de 50 graus para cada lado, com a luz pintada nela do lado do sol */
    return 1;
}

/* Caches dos valores procedurais puros (planta do slot, altura e cor do vertice): a mesma
   conta sempre da o mesmo resultado, entao o cache pode viver o jogo inteiro. Sem eles, gerar
   uma faixa ou desenhar pelo EE um pedaco pendente reavaliava dezenas de slots/alturas por
   vertice (sombra assada + estrada + ruido), e era isso que explodia o TER. So valem depois
   que os objetos/locais existem (proc_cache_ready, no fim de world_init). */
static int proc_cache_ready;
#define SHADE_CACHE_N 4096
typedef struct { int key; float x, z, s; } ShadeCache;
static ShadeCache shade_cache[SHADE_CACHE_N];
static int plant_candidate_cached(int a, int b, int tree, float *ox, float *oz, float *os)
{
    float oy, oyaw;
    int model, ok;
    if (!proc_cache_ready) return plant_candidate(a, b, tree, ox, oz, &oy, os, &model, &oyaw);
    {   int key = ((a + 2048) << 13) | ((b + 2048) << 1) | tree;
        ShadeCache *e = &shade_cache[((unsigned)key * 2654435761u >> 20) & (SHADE_CACHE_N - 1)];
        if (e->key == key) {
            if (e->s <= 0.0f) return 0;
            *ox = e->x; *oz = e->z; *os = e->s;
            return 1;
        }
        ok = plant_candidate(a, b, tree, ox, oz, &oy, os, &model, &oyaw);
        e->key = key;
        e->x = ok ? *ox : 0.0f; e->z = ok ? *oz : 0.0f; e->s = ok ? *os : 0.0f;
        return ok;
    }
}

/* Sombra assada do chao num vertice, procedural: casas/taverna primeiro e depois as plantas
   em volta, na mesma ordem e com a mesma formula da antiga passada sobre o mapa inteiro.
   Assim a janela gera a cor do vertice ja com sombra, sem tabela residente e sem faixa
   clara na borda da janela. */
static float shade_at(float x, float z)
{
    float cur = 0.0f;
    int i, ci, cj;
    static const float vil[4][2] = { { VILLAGE_X, VILLAGE_Z }, { 200, 200 }, { 800, 300 }, { 300, 800 } };
    for (i = 0; i < 4; i++)
        if (fabsf(x - vil[i][0]) < 38.0f && fabsf(z - vil[i][1]) < 40.0f) {
            int k;
            for (k = 0; k < w_nobjs; k++) {
                float dx, dz, d, v;
                if (w_objs[k].type != OB_HOUSE && w_objs[k].type != OB_TAVERN) continue;
                dx = x - w_objs[k].x; dz = z - w_objs[k].z;
                if (fabsf(dx) > 6.5f || fabsf(dz) > 6.5f) continue;
                d = sqrtf(dx * dx + dz * dz);
                if (d >= 6.5f) continue;
                v = 0.22f * (1.0f - smooth(6.5f * 0.45f, 6.5f, d));
                if (v > cur) cur = floorf((cur + (v - cur) * 0.7f) * 255.0f + 0.5f) / 255.0f;
            }
            break;
        }
    for (i = 0; i < n_fixas; i++) {
        float r = 3.6f * fixas[i].s, dx = x - fixas[i].x, dz = z - fixas[i].z, v;
        if (fabsf(dx) > r || fabsf(dz) > r) continue;
        v = 0.36f * (1.0f - smooth(r * 0.45f, r, sqrtf(dx * dx + dz * dz)));
        if (v > cur) cur = floorf((cur + (v - cur) * 0.7f) * 255.0f + 0.5f) / 255.0f;
    }
    for (ci = (int)floorf((x - 4.3f) / PG_CELL); ci <= (int)floorf((x + 4.3f) / PG_CELL); ci++)
        for (cj = (int)floorf((z - 4.3f) / PG_CELL); cj <= (int)floorf((z + 4.3f) / PG_CELL); cj++) {
            int tree;
            for (tree = 1; tree >= 0; tree--) {
                float slot = tree ? PG_CELL / 3.0f : PG_CELL / 5.0f;
                float off = tree ? 0.15f : 0.10f, span = tree ? 0.70f : 0.80f;
                float rmax = tree ? 3.2f * 1.5f : 1.4f * 1.5f;
                int n = tree ? 3 : 5, a, b;
                for (a = ci * n; a < ci * n + n; a++) {
                    float x0 = ((float)a + off) * slot, x1 = ((float)a + off + span) * slot;
                    if (x < x0 - rmax || x > x1 + rmax) continue;
                    for (b = cj * n; b < cj * n + n; b++) {
                        float z0 = ((float)b + off) * slot, z1 = ((float)b + off + span) * slot;
                        float px, pz, ps, dx, dz, d, r, v;
                        if (z < z0 - rmax || z > z1 + rmax) continue;
                        if (!plant_candidate_cached(a, b, tree, &px, &pz, &ps)) continue;
                        r = tree ? 3.2f * ps : 1.4f * ps;
                        dx = x - px; dz = z - pz;
                        if (fabsf(dx) > r || fabsf(dz) > r) continue;
                        d = sqrtf(dx * dx + dz * dz);
                        if (d >= r) continue;
                        v = (tree ? 0.38f : 0.25f) * (1.0f - smooth(r * 0.45f, r, d));
                        if (v > cur) cur = floorf((cur + (v - cur) * 0.7f) * 255.0f + 0.5f) / 255.0f;
                    }
                }
            }
        }
    return cur;
}

/* ---------- lugares, missoes das vilas e placas ---------- */
static const char *place_names[N_PLACES] = { "PEDRAFRIA", "FREIXAL", "VENTOALTO", "BRUMAFUNDA", "CEMITÉRIO DE VALDRUN", "CASTELO DE VALDRUN", "FAZENDA DOS TRIGAIS" };
const char *world_place_name(int i) { return i >= 0 && i < N_PLACES ? place_names[i] : ""; }
void world_place_pos(int i, float *x, float *z)
{
    if (i >= 0 && i < 4) { *x = vilas[i][0]; *z = vilas[i][1]; }
    else if (i == 5) { *x = CAST_X; *z = CAST_Z; }
    else if (i == 6) { *x = FAZ_X; *z = FAZ_Z; }
    else { *x = CEM_X; *z = CEM_Z; }
}
int world_place_at(float x, float z)
{
    int i;
    for (i = 0; i < N_PLACES; i++) {
        float px, pz;
        world_place_pos(i, &px, &pz);
        if (dist2d(x, z, px, pz) < (i == 0 ? 34.0f : i == 4 ? 24.0f : 26.0f)) return i;
    }
    return -1;
}

void world_quest_site(int k, float *x, float *z) { *x = qsite[k][0]; *z = qsite[k][1]; }

/* lugares das missoes: na mata perto de Freixal (machado), entre as pedras do campo de Ventoalto (toca) e no campo de Brumafunda (tumulo) */
static const float sitios[3][2] = { { 186.0f, 118.0f }, { 846.0f, 352.0f }, { 354.7f, 758.0f } };
/* acampamentos: longe das trilhas, uns 45 m para dentro do campo entre as vilas */
static const float acamp[N_CAMPS][2] = { { 286.6f, 374.6f }, { 716.0f, 462.0f }, { 349.1f, 639.9f } };

int world_camps(float (*out)[2])
{
    int i;
    for (i = 0; i < N_CAMPS; i++) { out[i][0] = camps[i][0]; out[i][1] = camps[i][1]; }
    return N_CAMPS;
}
static void pick_camps(void)
{
    int k;
    for (k = 0; k < 3; k++) { qsite[k][0] = sitios[k][0]; qsite[k][1] = sitios[k][1]; }
    for (k = 0; k < N_CAMPS; k++) { camps[k][0] = acamp[k][0]; camps[k][1] = acamp[k][1]; camp_h[k] = base_height(camps[k][0], camps[k][1]); }
    camps_flat = 1;
}

/* matilhas extras: manchas de mata mais fechada, longe das vilas, acampamentos e do cemiterio */
int world_wolf_spots(float (*pts)[2], int max)
{
    int k, i, n = 0;
    for (k = 0; k < 6000 && n < max; k++) {
        unsigned int h = phash(k, 91, 13);
        float x = 95.0f + prand(&h) * 834.0f, z = 95.0f + prand(&h) * 834.0f, y;
        int ok = forest_density(x, z) > 0.62f;
        for (i = 0; i < 4 && ok; i++) if (dist2d(x, z, vilas[i][0], vilas[i][1]) < (i == 0 ? 175.0f : 100.0f)) ok = 0;
        for (i = 0; i < N_CAMPS && ok; i++) if (dist2d(x, z, camps[i][0], camps[i][1]) < 80.0f) ok = 0;
        for (i = 0; i < n && ok; i++) if (dist2d(x, z, pts[i][0], pts[i][1]) < 110.0f) ok = 0;
        if (!ok || dist2d(x, z, CEM_X, CEM_Z) < 100.0f || road_dist(x, z) < 10.0f) continue;
        for (i = 0; i < 3 && ok; i++) if (dist2d(x, z, qsite[i][0], qsite[i][1]) < 50.0f) ok = 0;
        if (!ok) continue;
        y = world_height(x, z);
        if (y < W_WATER + 1.0f || y > 45.0f || world_normal(x, z).y < 0.85f) continue;
        pts[n][0] = x; pts[n][1] = z; n++;
    }
    return n;
}

/* ---------- cemiterios ---------- */
static int cem_grave[CEM_GRAVES], cem_lid = -1;      /* w_objs das covas dos mortos e da tampa do tumulo */
static void add_mound(float x, float z, float yaw)
{
    if (nmounds < MAX_MOUNDS) {
        mounds[nmounds].x = x; mounds[nmounds].z = z; mounds[nmounds].c = cosf(yaw); mounds[nmounds].s = sinf(yaw);
        mounds[nmounds++].open = 0;
    }
}

V3 world_cem_point(float lx, float lz)
{
    float c = cosf(CEM_YAW), s = sinf(CEM_YAW);
    return v3(CEM_X + lx * c + lz * s, CEM_Y, CEM_Z - lx * s + lz * c);
}

int world_in_cemetery(float x, float z, float folga)
{
    float c = cosf(CEM_YAW), s = sinf(CEM_YAW), dx = x - CEM_X, dz = z - CEM_Z;
    return fabsf(dx * c - dz * s) < CEM_HX + folga && fabsf(dx * s + dz * c) < CEM_HZ + folga;
}

static Obj *cem_prop(int model, float lx, float lz, float yaw)
{
    V3 p = world_cem_point(lx, lz);
    return add_prop(model, p.x, p.z, CEM_YAW + yaw, 1.0f);
}

static void cemetery_build(void)
{
    /* x, z da pedra (a frente olha o portao), pedra, cova: 0 sem monte, 1 monte, 2 monte de onde sai um morto */
    static const struct { float x, z; unsigned char m, cova; } g[] = {
        { -3.3f, 8.6f, PM_TOMB_RUNE, 2 }, { 3.3f, 8.8f, PM_TOMB_SLAB, 2 }, { 6.1f, 8.4f, PM_TOMB_WOOD, 1 }, { -6.2f, 8.7f, PM_TOMB_CROSS, 0 },
        { -8.7f, 8.2f, PM_TOMB_SLAB, 1 }, { 8.6f, 8.8f, PM_TOMB_BROKEN, 0 },
        { -3.4f, 4.0f, PM_TOMB_SLAB, 1 }, { 3.4f, 3.9f, PM_TOMB_CROSS, 2 }, { 6.2f, 4.3f, PM_TOMB_RUNE, 0 }, { -6.1f, 3.8f, PM_TOMB_WOOD, 2 },
        { -8.6f, 4.2f, PM_TOMB_BROKEN, 1 }, { 8.7f, 3.7f, PM_TOMB_WOOD, 1 },
        { -3.3f, -0.7f, PM_TOMB_CROSS, 2 }, { 3.3f, -0.6f, PM_TOMB_SLAB, 1 }, { 6.0f, -0.9f, PM_TOMB_SLAB, 2 }, { -6.2f, -0.5f, PM_TOMB_RUNE, 1 },
        { -8.7f, -0.8f, PM_TOMB_WOOD, 0 }, { 8.6f, -0.4f, PM_TOMB_CROSS, 1 },
        { -5.2f, -5.4f, PM_TOMB_SLAB, 2 }, { 5.2f, -5.2f, PM_TOMB_BROKEN, 2 }, { 7.9f, -5.6f, PM_TOMB_RUNE, 1 }, { -8.0f, -5.5f, PM_TOMB_CROSS, 1 },
    };
    static const float arv[][3] = { { -9.0f, 11.6f, 1.0f }, { 9.0f, -11.9f, 1.15f }, { -8.9f, -11.4f, 0.9f }, { 9.3f, 1.8f, 0.85f },
                                    { -14.5f, 5.0f, 1.2f }, { 14.0f, -8.0f, 1.05f }, { -5.5f, 18.5f, 0.95f }, { 6.0f, 18.0f, 1.1f } };
    static const float vel[][2] = { { -1.75f, -6.5f }, { 1.75f, -6.5f }, { -2.5f, 8.9f }, { 4.15f, 4.15f }, { -5.4f, -0.2f } };
    int i, k, ng = 0;
    V3 p;
    Obj *o;
    for (k = -3; k <= 3; k++) {
        if (k) cem_prop(PM_CEM_WALL, 3.0f * (float)k, CEM_HZ, k & 1 ? 0.0f : PI_F);
        cem_prop(k == 2 ? PM_CEM_WALL2 : PM_CEM_WALL, 3.0f * (float)k, -CEM_HZ, k & 1 ? 0.0f : PI_F);
    }
    for (k = -4; k <= 4; k++) {
        cem_prop(k == -2 ? PM_CEM_WALL2 : PM_CEM_WALL, -CEM_HX, 3.0f * (float)k, PI_F * (k & 1 ? 0.5f : -0.5f));
        cem_prop(k == 1 ? PM_CEM_WALL2 : PM_CEM_WALL, CEM_HX, 3.0f * (float)k, PI_F * (k & 1 ? 0.5f : -0.5f));
    }
    for (k = 0; k < 4; k++) cem_prop(PM_CEM_PILLAR, k & 1 ? CEM_HX : -CEM_HX, k & 2 ? CEM_HZ : -CEM_HZ, 0.0f);
    cem_prop(PM_CEM_GATE, 0.0f, CEM_HZ, 0.0f);
    for (k = 0; k < 4; k++) {           /* esteios do portao e as folhas da grade */
        float sx = k & 1 ? 1.0f : -1.0f;
        p = world_cem_point(1.62f * sx, CEM_HZ + (k & 2 ? 0.52f : -0.52f)); add_block(p.x, p.z, 0.2f);
        p = world_cem_point((1.44f - 0.18f * (float)(k >> 1)) * sx, CEM_HZ - 0.9f - 0.65f * (float)(k >> 1)); add_block(p.x, p.z, 0.16f);
    }
    for (i = 0; i < (int)(sizeof(g) / sizeof(g[0])); i++) {
        float y = (hash2(i * 5 + 1, 77) - 0.5f) * 0.26f;
        cem_prop(g[i].m, g[i].x, g[i].z, y);
        if (!g[i].cova) continue;
        p = world_cem_point(g[i].x + sinf(y) * 1.45f, g[i].z + 1.45f);
        o = add_prop(PM_MOUND, p.x, p.z, CEM_YAW + y, 1.0f);
        add_mound(p.x, p.z, CEM_YAW + y);
        if (g[i].cova == 2 && ng < CEM_GRAVES) cem_grave[ng++] = (int)(o - w_objs);
    }
    cem_prop(PM_BOSS_TOMB, 0.0f, -8.6f, 0.0f);
    for (k = -1; k <= 1; k++) { p = world_cem_point(1.15f * (float)k, -11.15f); add_block(p.x, p.z, 0.55f); }
    o = cem_prop(PM_BOSS_LID, 0.0f, -8.6f, 0.0f);
    cem_lid = (int)(o - w_objs);
    world_boss_lid(0.0f);
    for (k = 0; k < 8; k++) { o = cem_prop(PM_DEADTREE, arv[k][0], arv[k][1], (float)k * 1.9f); o->s = arv[k][2]; o->radius *= arv[k][2]; }
    for (k = 0; k < 5; k++) cem_prop(PM_CANDLES, vel[k][0], vel[k][1], (float)k * 0.8f);
}

/* cemiterio pequeno perto de Brumafunda (missao): a pedra com runas no meio e covas em volta */
static void graveyard_build(float cx, float cz)
{
    static const unsigned char tm[6] = { PM_TOMB_SLAB, PM_TOMB_WOOD, PM_TOMB_CROSS, PM_TOMB_BROKEN, PM_TOMB_WOOD, PM_TOMB_SLAB };
    int k;
    add_prop(PM_TOMB_RUNE, cx, cz, 0.4f, 1.15f);
    add_prop(PM_CANDLES, cx + 0.9f, cz + 0.7f, 0.4f, 1.0f);
    for (k = 0; k < 6; k++) {
        float a = (float)k * 1.0472f + 0.3f, x = cx + sinf(a) * 5.4f, z = cz + cosf(a) * 5.4f;
        add_prop(tm[k], x, z, a, 1.0f);
        add_prop(PM_MOUND, x + sinf(a) * 1.45f, z + cosf(a) * 1.45f, a, 1.0f);
        add_mound(x + sinf(a) * 1.45f, z + cosf(a) * 1.45f, a);
    }
    add_prop(PM_CEM_WALL2, cx - 8.6f, cz + 1.0f, PI_F * 0.5f, 1.0f);
    add_prop(PM_CEM_WALL, cx - 8.4f, cz - 2.1f, PI_F * 0.5f + 0.12f, 1.0f);
    add_prop(PM_CEM_WALL2, cx + 3.0f, cz - 9.0f, 0.1f, 1.0f);
    add_prop(PM_DEADTREE, cx + 7.4f, cz - 5.2f, 0.7f, 1.05f);
    add_prop(PM_DEADTREE, cx - 6.6f, cz + 7.0f, 2.9f, 0.9f);
}

void world_grave(int i, V3 *pos, float *yaw)
{
    const Obj *o = &w_objs[cem_grave[i]];
    *pos = v3(o->x, CEM_Y, o->z);
    *yaw = o->yaw;
}

void world_mound_open(float x, float z, int aberta)
{
    int k;
    for (k = 0; k < w_nobjs; k++) {
        Obj *o = &w_objs[k];
        if ((o->model == PM_MOUND || o->model == PM_MOUND_OPEN) && o->type == OB_PROP && dist2d(o->x, o->z, x, z) < 0.7f)
            o->model = aberta ? PM_MOUND_OPEN : PM_MOUND;
    }
    for (k = 0; k < nmounds; k++) if (dist2d(mounds[k].x, mounds[k].z, x, z) < 0.7f) mounds[k].open = aberta;
}

void world_grave_open(int i, int aberta)
{
    const Obj *o = &w_objs[cem_grave[i]];
    world_mound_open(o->x, o->z, aberta);
}

void world_boss_tomb(V3 *pos, float *yaw) { *pos = world_cem_point(0.0f, -8.6f); *yaw = CEM_YAW; }

/* a tampa treme, sobe de um lado e escorrega para fora ate cair encostada nas pedras da fossa */
void world_boss_lid(float t)
{
    Obj *o = &w_objs[cem_lid];
    float a = smooth(0.0f, 0.3f, t), b = smooth(0.25f, 0.8f, t), c = smooth(0.7f, 1.0f, t), x = -2.18f * b;
    V3 p = world_cem_point(x, -8.6f);
    o->x = p.x; o->z = p.z;
    o->y = CEM_Y + 0.31f + 0.16f * a * (1.0f - b) + 0.10f * sinf(b * PI_F) - 0.20f * c;
    o->tilt = 0.12f * a * (1.0f - b) + 0.45f * b * (0.35f + 0.65f * c);
}

#define MAX_SIGNS 28
static struct { float x, y, z; const char *text; } signs[MAX_SIGNS];
static int nsigns;
int world_sign_count(void) { return nsigns; }
const char *world_sign_label(int i, V3 *p) { *p = v3(signs[i].x, signs[i].y, signs[i].z); return signs[i].text; }

/* poste com uma ou duas tabuas (para onde a estrada leva) */
static void sign_board(float x, float y, float z, float h, float yaw, const char *t)
{
    Obj *o = add_prop(PM_BOARD, x, z, yaw, 1.0f);
    o->y = y + h;
    if (nsigns >= MAX_SIGNS) return;
    signs[nsigns].x = x + sinf(yaw) * 0.55f; signs[nsigns].y = o->y; signs[nsigns].z = z + cosf(yaw) * 0.55f;
    signs[nsigns++].text = t;
}
static void add_sign(float x, float z, float yaw1, const char *t1, float yaw2, const char *t2)
{
    float y = world_height(x, z);
    add_prop(PM_POST, x, z, yaw1, 1.0f);
    sign_board(x, y, z, 1.86f, yaw1, t1);
    sign_board(x, y, z, 1.52f, yaw2, t2);
}

/* lugar a s metros do comeco da estrada r e off metros para a direita */
static void beside(int r, float s, float off, float *x, float *z, float *dx, float *dz)
{
    road_at(r, s, x, z, dx, dz);
    *x += *dz * off; *z -= *dx * off;
}

/* entrada de uma vila: lampiao (dos dois lados, com par) e dois lances de cerca de cada lado, saindo da vila */
static void entrance(int r, float s, float dir, int par)
{
    float x, z, dx, dz;
    int k, q;
    for (k = 0; k < 1 + par; k++) {
        float off = k ? -3.1f : 3.1f;
        beside(r, s, off, &x, &z, &dx, &dz);
        add_prop(PM_LAMPPOST, x, z, atan2f(-dz * off, dx * off), 1.0f);        /* o braco para o lado da estrada */
    }
    for (k = -1; k <= 1; k += 2)
        for (q = 0; q < 2; q++) {
            int o, e, livre = 1;
            for (e = -1; e <= 1; e++) {                  /* nao fecha outra estrada (olha o meio e as pontas da cerca) */
                beside(r, s + dir * (3.0f + 4.05f * (float)q) + 2.0f * (float)e, 3.5f * (float)k, &x, &z, &dx, &dz);
                for (o = 0; o < N_ROADS; o++) {
                    float d, t;
                    if (o != r && road_coords(o, x, z, &d, &t) && fabsf(d) < 3.05f && t > -2.0f) livre = 0;
                }
            }
            beside(r, s + dir * (3.0f + 4.05f * (float)q), 3.5f * (float)k, &x, &z, &dx, &dz);
            if (livre) add_prop(PM_CERCA1 + r, x, z, atan2f(-dz, dx) + (k > 0 ? PI_F : 0.0f), 1.0f);      /* as estacas para o lado da estrada */
        }
}

/* clareira do acampamento: o chao plano em volta do fogo e procedural (raw_height,
   com camps_flat) e o capim some na celula (grid_cell_tex); a terra pisada e o
   chunk_camp. Aqui so marca que os acampamentos ja foram escolhidos. */
#define CAMP_R  2.75f
static void camp_clearing(float cx, float cz) { (void)cx; (void)cz; }

/* vilas novas: locais das missoes (pequeno cemiterio, toca com pedras), acampamentos, placas e entradas das estradas */
static void villages_extra(void)
{
    int i, k;
    float x, z, dx, dz, yaw;
    nsigns = 0;
    pick_camps();
#ifdef HOST_BUILD
    if (getenv("SITES")) {
        int q;
        for (q = 0; q < N_CAMPS; q++) fprintf(stderr, "acampamento %.1f %.1f\n", camps[q][0], camps[q][1]);
        fprintf(stderr, "locais: machado %.1f %.1f  toca %.1f %.1f  tumulo %.1f %.1f\n",
                qsite[0][0], qsite[0][1], qsite[1][0], qsite[1][1], qsite[2][0], qsite[2][1]);
    }
#endif
    for (k = 0; k < N_CAMPS; k++) {
        float cx = camps[k][0], cz = camps[k][1], yw = (float)k * 1.7f;
        int fogo = PM_FIRE_CABANA + k % 3;
#ifdef HOST_BUILD
        if (getenv("FOGUEIRA")) fogo = PM_FIRE_CABANA + atoi(getenv("FOGUEIRA"));
#endif
        camp_clearing(cx, cz);
        add_fire(fogo, cx, cz, (float)k * 1.3f + 0.4f)->y += LIFT_BED;
        add_prop(PM_CRATE, cx + sinf(yw + 2.0f) * 4.0f, cz + cosf(yw + 2.0f) * 4.0f, yw, 1.0f);
        add_prop(PM_CRATE, cx + sinf(yw + 2.3f) * 4.6f, cz + cosf(yw + 2.3f) * 4.6f, yw + 0.6f, 0.8f);
        add_prop(PM_BARREL, cx + sinf(yw - 2.0f) * 4.2f, cz + cosf(yw - 2.0f) * 4.2f, 0.0f, 1.0f);
    }
    graveyard_build(qsite[2][0], qsite[2][1]);
    for (k = 0; k < 5; k++) {   /* toca: pedras grandes em meia-lua */
        float a = (float)k * 0.7f - 1.4f;
        add_obj(OB_ROCK, qsite[1][0] + sinf(a) * 4.0f, qsite[1][1] + cosf(a) * 4.0f, a * 2.0f, 1.3f + 0.2f * (float)(k & 1))->model = TM_ROCK1 + (k % 3);
    }
    for (i = 1; i < 4; i++) {
        float L = road_len(i - 1);
        /* saindo de Pedrafria e chegando na vila */
        beside(i - 1, 32.0f, 3.2f, &x, &z, &dx, &dz); yaw = atan2f(dx, dz);
        if (i != 2) add_sign(x, z, yaw, place_names[i], yaw + PI_F, "PEDRAFRIA");       /* a de Ventoalto fica na forquilha */
        beside(i - 1, L - 28.0f, 3.2f, &x, &z, &dx, &dz); yaw = atan2f(dx, dz);
        add_sign(x, z, yaw, place_names[i], yaw + PI_F, "PEDRAFRIA");
        entrance(i - 1, 16.5f, 1.0f, 1);
        entrance(i - 1, L - 14.5f, -1.0f, 0);
    }
    /* o desvio do cemiterio */
    {   /* a placa fica na forquilha, onde as duas estradas ja se separaram */
        float s = 5.0f, d, t;
        do { beside(3, s, -2.9f, &x, &z, &dx, &dz); s += 0.5f; } while (s < 26.0f && road_coords(1, x, z, &d, &t) && fabsf(d) < 3.0f);
        yaw = atan2f(dx, dz);
    }
    { float ax, az, ex, ez; road_at(1, 40.0f, &ax, &az, &ex, &ez); add_sign(x, z, yaw, place_names[4], atan2f(ex, ez), place_names[2]); }
}

/* ---------- o castelo, a fazenda, a cabana, a ponte e a praia ---------- */
static Obj *cast_prop(int model, float lx, float lz, float yaw, float s)
{
    Obj *o = add_prop(model, CAST_X + lx, CAST_Z + lz, yaw, s);
    o->y = CAST_Y;
    return o;
}

/* cerca de (x0, z0) a (x1, z1) em lances de uns 4 m; as estacas ficam do lado direito de quem anda */
static void cerca_linha(int model, float x0, float z0, float x1, float z1)
{
    float l = dist2d(x0, z0, x1, z1), dx = (x1 - x0) / l, dz = (z1 - z0) / l;
    int n = (int)(l / 4.0f + 0.5f), k;
    for (k = 0; k < n; k++) {
        float t = ((float)k + 0.5f) * l / (float)n;
        add_prop(model, x0 + dx * t, z0 + dz * t, atan2f(-dz, dx) + PI_F, 1.0f)->s = l / (4.0f * (float)n);
    }
}

/* arvore posta a mao, com o tronco barrando a passagem */
static void planta_fixa(float x, float z, int model, float esc)
{
    if (n_fixas >= MAX_FIXAS || road_dist(x, z) < 5.0f) return;                        /* nunca no meio da estrada */
    fixas[n_fixas].x = x; fixas[n_fixas].z = z; fixas[n_fixas].y = world_height(x, z); fixas[n_fixas].s = esc; fixas[n_fixas].model = (short)model;
    fixas[n_fixas].yaw = (unsigned char)(hash2((int)x, (int)z) * 255.0f); n_fixas++;
    add_block(x, z, 0.42f * esc);
}

/* o que cada vila tem alem das quatro casas da praca (posicoes a partir do meio dela): mais casas, hortas, lenha, feno, redes, cercas e arvores */
typedef struct { unsigned char m; signed char mir; float x, z, yaw; } Peca;
static const Peca vila_pecas[4][20] = {
    {   /* Pedrafria: a maior, com o pasto e o celeiro a oeste da taverna */
        { PM_HOUSE, 1, -18.0f, -14.0f, 0.91f }, { PM_HOUSE3, -1, 15.0f, -20.0f, -0.64f }, { PM_HOUSE2, 1, 21.5f, 12.0f, -2.08f }, { PM_CELEIRO, 1, -13.0f, 31.0f, -2.55f },
        { PM_HORTA, 1, -26.0f, -8.5f, 0.91f }, { PM_HORTA, 1, 24.5f, 20.0f, 1.06f }, { PM_LENHA, 1, 20.8f, -17.2f, -0.64f }, { PM_LENHA, 1, -23.4f, -17.6f, 0.91f }, { PM_CARRO, 1, -10.5f, -19.0f, 0.5f },
        { PM_PALHEIRO, 1, -3.5f, 31.5f, 0.0f }, { PM_FARDO, 1, -6.4f, 28.4f, 0.4f }, { PM_FARDO, 1, -5.6f, 26.9f, 1.3f }, { PM_TINA, 1, -14.2f, 6.4f, 0.0f }, { PM_BARREL, 1, 17.4f, 14.8f, 0.0f }, { PM_CRATE, 1, -14.6f, -10.6f, 0.4f } },
    {   /* Freixal: cabanas de toras no meio da mata */
        { PM_CABANA2, 1, -20.0f, -3.5f, 1.40f }, { PM_CABANA2, -1, -15.0f, 17.0f, 2.42f }, { PM_CABANA, 1, 17.5f, 18.0f, -2.37f }, { PM_LENHA, 1, -13.6f, 1.6f, 1.45f }, { PM_LENHA, 1, 13.4f, -10.8f, -0.25f }, { PM_LENHA, 1, 10.2f, 17.6f, -2.37f },
        { PM_HORTA, 1, -22.0f, 7.0f, 1.45f }, { PM_TORA, 1, -6.0f, 14.6f, 0.4f }, { PM_TORA, 1, -5.2f, 15.6f, 0.55f }, { PM_BARREL, 1, 13.9f, 4.6f, 0.0f }, { PM_TINA, 1, -12.4f, -13.8f, 0.0f }, { PM_CARRO, 1, 20.5f, 10.4f, 2.0f } },
    {   /* Ventoalto: lavoura, com o moinho de vento */
        { PM_CELEIRO, 1, 22.0f, 14.5f, -2.10f }, { PM_MOINHO, 1, -16.5f, -21.0f, -0.62f }, { PM_CASA_BAIXA, -1, -17.5f, 17.5f, 2.36f }, { PM_PALHEIRO, 1, 26.5f, 3.0f, 0.0f }, { PM_PALHEIRO, 1, 15.5f, 22.0f, 0.0f }, { PM_FARDO, 1, 14.4f, 13.0f, 0.5f },
        { PM_FARDO, 1, 13.2f, 14.6f, 1.6f }, { PM_FARDO, 1, 14.6f, 16.0f, 0.2f }, { PM_HORTA, 1, -19.0f, -6.5f, 1.35f }, { PM_HORTA, 1, -6.5f, 19.0f, 0.1f }, { PM_CARRO, 1, 15.6f, 7.8f, 0.7f }, { PM_LENHA, 1, 1.5f, -13.6f, 0.0f }, { PM_TINA, 1, 3.4f, 15.0f, 0.0f } },
    {   /* Brumafunda: casas de tabua, botes e redes */
        { PM_CASA_PRAIA, 1, 20.5f, -4.0f, -1.37f }, { PM_CASA_PRAIA, -1, -20.5f, -6.5f, 1.26f }, { PM_CASA_PRAIA, 1, 17.5f, 21.0f, -2.44f }, { PM_REDES, 1, 11.5f, 14.8f, 0.5f }, { PM_REDES, 1, -14.4f, 1.4f, 1.5f }, { PM_BARCO, 1, -9.0f, 20.5f, 0.7f },
        { PM_LENHA, 1, 14.4f, -11.4f, -0.3f }, { PM_LENHA, 1, 22.6f, 4.0f, -1.5f }, { PM_HORTA, 1, -20.0f, 5.5f, 1.45f }, { PM_BARREL, 1, 12.8f, 11.8f, 0.0f }, { PM_BARREL, 1, 13.7f, 12.4f, 0.0f }, { PM_CRATE, 1, -13.2f, 4.6f, 0.5f }, { PM_CARRO, 1, 9.5f, -17.5f, 0.4f } } };
static const float vila_cercas[][6] = {      /* vila, modelo, de, ate */
    { 0, PM_CERCA2, -15.0f, 14.6f, -29.5f, 12.8f }, { 0, PM_CERCA2, -29.5f, 12.8f, -33.6f, 23.0f }, { 0, PM_CERCA2, -33.6f, 23.0f, -32.0f, 34.6f }, { 0, PM_CERCA2, -32.0f, 34.6f, -21.0f, 38.0f },
    { 0, PM_CERCA1, -29.2f, -10.8f, -25.2f, -4.2f }, { 0, PM_CERCA1, 28.2f, 19.6f, 23.6f, 25.0f },
    { 1, PM_CERCA3, -24.8f, 3.4f, -25.2f, 10.6f }, { 1, PM_CERCA3, -25.2f, 10.6f, -18.6f, 11.0f }, { 1, PM_CERCA3, 12.4f, -17.6f, 23.4f, -18.0f }, { 1, PM_CERCA3, 23.4f, -18.0f, 24.0f, -6.4f },
    { 2, PM_CERCA2, 10.4f, -20.0f, 22.0f, -20.6f }, { 2, PM_CERCA2, 22.0f, -20.6f, 23.6f, -8.8f }, { 2, PM_CERCA2, -22.4f, -10.6f, -22.0f, -2.6f }, { 2, PM_CERCA2, -10.4f, 21.6f, -2.6f, 21.8f },
    { 3, PM_CERCA3, -23.4f, 1.6f, -23.6f, 9.6f }, { 3, PM_CERCA3, -23.6f, 9.6f, -16.0f, 9.8f } };
static const float vila_arvores[][5] = {     /* vila, x, z, modelo, escala */
    { 0, -13.5f, -13.2f, TM_FRONDE2, 0.95f }, { 0, 8.6f, -17.4f, TM_FRONDE2, 0.90f }, { 0, 23.4f, -11.2f, TM_FRONDE1, 1.0f }, { 0, 15.4f, 21.5f, TM_FRONDE1, 1.0f }, { 0, -21.5f, 8.6f, TM_FRONDE1, 1.1f }, { 0, -27.0f, -20.5f, TM_PINE1, 1.0f }, { 0, 28.0f, 5.4f, TM_FRONDE2, 1.0f },
    { 1, -12.6f, -9.4f, TM_PINE2, 1.1f }, { 1, 10.5f, -17.8f, TM_FRONDE2, 1.0f }, { 1, 27.0f, 14.5f, TM_PINE1, 1.05f }, { 1, -21.6f, -13.4f, TM_PINE1, 1.15f }, { 1, 2.0f, 17.6f, TM_FRONDE1, 1.0f }, { 1, -8.4f, 23.0f, TM_PINE1, 1.0f }, { 1, 9.6f, 25.6f, TM_PINE2, 1.2f }, { 1, -26.8f, 0.4f, TM_FRONDE1, 0.95f },
    { 2, -8.0f, -17.2f, TM_FRONDE1, 1.0f }, { 2, 8.0f, 22.6f, TM_FRONDE2, 1.05f }, { 2, -26.0f, 13.6f, TM_FRONDE1, 1.1f }, { 2, 4.8f, -20.4f, TM_FRONDE2, 1.0f },
    { 3, -9.6f, -17.0f, TM_FRONDE2, 0.95f }, { 3, 23.6f, 12.6f, TM_FRONDE1, 1.0f }, { 3, -17.4f, 15.6f, TM_PINE2, 1.0f }, { 3, 17.6f, -17.2f, TM_FRONDE2, 1.0f } };
static void vilas_monta(void)
{
    int v, i;
    for (v = 0; v < 4; v++)
        for (i = 0; i < 20 && vila_pecas[v][i].mir; i++) {
            const Peca *q = &vila_pecas[v][i];
            Obj *o = add_prop(q->m, vilas[v][0] + q->x, vilas[v][1] + q->z, q->yaw, 1.0f);
            o->mir = (float)q->mir;
            if (q->m == PM_HORTA) o->y -= 0.02f;
            if (q->m == PM_MOINHO) { V3 e = obj_point(o, 0.0f, 7.35f, 2.62f); add_prop(PM_PAS, e.x, e.z, q->yaw, 1.0f)->y = e.y; }
        }
    for (i = 0; i < (int)(sizeof(vila_cercas) / sizeof(vila_cercas[0])); i++) {
        const float *c = vila_cercas[i];
        v = (int)c[0];
        cerca_linha((int)c[1], vilas[v][0] + c[2], vilas[v][1] + c[3], vilas[v][0] + c[4], vilas[v][1] + c[5]);
    }
    for (i = 0; i < (int)(sizeof(vila_arvores) / sizeof(vila_arvores[0])); i++) {
        const float *a = vila_arvores[i];
        planta_fixa(vilas[(int)a[0]][0] + a[1], vilas[(int)a[0]][1] + a[2], (int)a[3], a[4]);
    }
}

static void lugares_monta(void)
{
    static const float bales[][3] = { { 641.8f, 375.8f, 0.35f }, { 642.4f, 377.6f, 0.45f }, { 643.6f, 376.2f, 1.7f }, { 633.0f, 392.5f, 0.9f }, { 631.2f, 386.6f, 2.3f } };
    static const float pes[][4] = { { 673.5f, 377.0f, TM_FRONDE1, 1.05f }, { 627.0f, 371.0f, TM_FRONDE2, 1.2f }, { 645.5f, 368.5f, TM_FRONDE2, 0.9f }, { 681.5f, 364.5f, TM_FRONDE2, 1.0f }, { 697.0f, 357.0f, TM_FRONDE1, 0.9f },
                                    { 609.0f, 356.0f, TM_FRONDE1, 1.1f }, { 598.5f, 341.0f, TM_FRONDE2, 1.0f }, { 617.0f, 364.0f, TM_PINE2, 1.0f }, { 592.0f, 318.0f, TM_PINE1, 0.95f }, { 598.0f, 303.0f, TM_PINE1, 1.1f }, { 603.5f, 290.0f, TM_PINE2, 1.2f },
                                    { 666.0f, 283.0f, TM_FRONDE1, 1.0f }, { 684.0f, 296.0f, TM_FRONDE2, 1.1f }, { 655.5f, 357.5f, TM_FRONDE2, 0.85f } };
    float x, z, dx, dz, ex, ez, a, b;
    int i, k;
    Obj *o;
    /* o castelo no morro, com o portao para o leste (a mesma planta de castelo_longe em tools/build_lugares.py) */
    for (i = 0; i < 4; i++) { static const float alt[4] = { 1.22f, 0.98f, 1.32f, 1.10f }; cast_prop(PM_CAST_TORRE, i & 1 ? 19.0f : -19.0f, i & 2 ? 15.1f : -15.1f, 0.0f, alt[i]); }
    for (i = -1; i < 2; i += 2) cast_prop(PM_CAST_TORRE, 0.0f, 15.7f * (float)i, 0.0f, 0.82f);
    for (i = 0; i < 4; i++) {
        cast_prop(PM_CAST_MURO, -11.775f + 7.85f * (float)i, 15.1f, 0.0f, 1.0f);
        cast_prop(PM_CAST_MURO, -11.775f + 7.85f * (float)i, -15.1f, PI_F, 1.0f);
    }
    for (i = -1; i < 2; i++) {
        cast_prop(PM_CAST_MURO, -19.0f, 7.85f * (float)i, PI_F * -0.5f, 1.0f);
        if (i) cast_prop(PM_CAST_MURO, 19.0f, 7.85f * (float)i, PI_F * 0.5f, 1.0f);
    }
    o = cast_prop(PM_CAST_PORTAO, 19.0f, 0.0f, PI_F * 0.5f, 1.0f);
    for (i = -1; i < 2; i += 2) { V3 p = obj_point(o, 2.90f * (float)i, 0.0f, 0.80f); add_parede(PAREDE_PORTAO, p.x, CAST_Y, p.z, o->yaw); }
    o = cast_prop(PM_CAST_TORREAO, -8.6f, 0.0f, 0.0f, 1.0f);
    { V3 p = obj_point(o, 7.35f, 0.0f, 0.0f); add_block(p.x, p.z, 1.65f); }                  /* a escada da porta */
    cast_prop(PM_CAST_PALACIO, 8.0f, 9.6f, PI_F, 1.0f);
    cast_prop(PM_CAST_TORRINHA, 1.6f, 10.9f, 0.0f, 1.0f); cast_prop(PM_CAST_TORRINHA, -15.4f, -6.6f, 0.0f, 1.28f);
    cast_prop(PM_CASTELO, 0.0f, 0.0f, 0.0f, 1.0f);
    cast_prop(PM_CRATE, -5.0f, 11.6f, 0.4f, 1.0f); cast_prop(PM_CRATE, -3.9f, 12.1f, 1.1f, 1.0f); cast_prop(PM_BARREL, -7.6f, 12.2f, 0.0f, 1.0f); cast_prop(PM_BARREL, -0.4f, 8.6f, 1.0f, 1.0f);
    cast_prop(PM_CARRO, 11.0f, -10.4f, 1.9f, 1.0f); cast_prop(PM_LENHA, -9.0f, -12.6f, 0.0f, 1.0f);
    /* a mureta desce a subida pelo lado de fora, cada lance inclinado com o morro */
    for (a = 12.0f; a < road_len(5) - 21.0f; a += 4.05f) {
        beside(5, a, 3.4f, &x, &z, &dx, &dz);
        if (world_normal(x, z).y < 0.70f) continue;
        o = add_prop(PM_CAST_MURETA, x, z, atan2f(dz, -dx), 1.0f);
        { float cy = cosf(o->yaw) * 2.0f, sy = sinf(o->yaw) * 2.0f, h0 = world_height(x - cy, z + sy), h1 = world_height(x + cy, z - sy); o->tilt = atan2f(h1 - h0, 4.0f); o->y = (h0 + h1) * 0.5f - 0.05f; }
    }
    /* casas de palha no pe do morro */
    add_prop(PM_CASA_BAIXA, 688.0f, 352.5f, 0.75f, 1.0f); add_prop(PM_CASA_BAIXA, 676.0f, 361.0f, -0.25f, 1.0f)->mir = -1.0f;

    /* a fazenda entre os trigais: celeiro, casa, carro de boi, feno e as cercas do patio */
    add_prop(PM_CELEIRO, CEL_X, CEL_Z, 0.35f, 1.0f);
    add_prop(PM_CASA_BAIXA, CBX_X, CBX_Z, -0.35f, 1.0f);
    add_prop(PM_CARRO, 645.6f, 385.6f, 2.5f, 1.0f);
    for (i = 0; i < (int)(sizeof(bales) / sizeof(bales[0])); i++) add_prop(PM_FARDO, bales[i][0], bales[i][1], bales[i][2], 1.0f);
    add_prop(PM_TINA, 652.4f, 392.6f, 0.3f, 1.0f);
    add_prop(PM_TABLE, 656.4f, 385.6f, -0.45f, 1.0f);
    add_prop(PM_BARREL, 658.9f, 379.9f, 0.0f, 1.0f);
    add_prop(PM_CRATE, 642.2f, 381.8f, 0.5f, 1.0f);
    add_prop(PM_PALHEIRO, 628.6f, 383.4f, 0.0f, 1.0f); add_prop(PM_LENHA, 667.9f, 384.8f, -0.35f, 1.0f); add_prop(PM_HORTA, 665.6f, 392.0f, 1.20f, 1.0f);
    cerca_linha(PM_CERCA2, 648.4f, 404.4f, 637.0f, 401.6f);
    cerca_linha(PM_CERCA2, 637.0f, 401.6f, 629.4f, 390.4f);
    cerca_linha(PM_CERCA3, 665.2f, 399.0f, 658.8f, 401.6f);
    cerca_linha(PM_CERCA3, 671.2f, 386.0f, 665.2f, 399.0f);

    /* arvores da fazenda e do pe do morro */
    for (i = 0; i < (int)(sizeof(pes) / sizeof(pes[0])); i++) planta_fixa(pes[i][0], pes[i][1], (int)pes[i][2], pes[i][3]);

    /* cabana da serra, com a varanda para a trilha */
    add_prop(PM_CABANA, CAB_X, CAB_Z, atan2f(367.7f - CAB_X, 79.8f - CAB_Z), 1.0f)->mir = -1.0f;
    {   /* os pinheiros em volta dela */
        static const float pinhos[6][3] = { { 376.8f, 100.2f, 1.02f }, { 367.4f, 99.6f, 0.92f }, { 387.0f, 95.4f, 1.08f }, { 362.6f, 93.6f, 0.86f }, { 382.6f, 105.0f, 0.95f }, { 371.6f, 106.4f, 1.10f } };
        for (i = 0; i < 6; i++) planta_fixa(pinhos[i][0], pinhos[i][1], i & 1 ? TM_PINE2 : TM_PINE1, pinhos[i][2]);
    }
    add_obj(OB_STUMP, CAB_X + 3.4f, CAB_Z - 7.2f, 0.8f, 1.0f);
    add_prop(PM_BARREL, CAB_X + 5.0f, CAB_Z - 3.2f, 0.3f, 1.0f);
    cerca_linha(PM_CERCA3, CAB_X + 9.5f, CAB_Z - 9.0f, CAB_X + 9.0f, CAB_Z + 3.0f);

    /* ponte: o tabuleiro e chao (world_height); os corrimoes seguram quem passa */
    if (ponte.y > 0.0f) {
        add_prop(PM_PONTE, ponte.x, ponte.z, ponte.yaw, 1.0f)->y = ponte.y;
        for (i = -1; i < 2; i += 2) add_parede(PAREDE_PONTE, ponte.x + ponte.c * 1.75f * (float)i, ponte.y, ponte.z - ponte.s * 1.75f * (float)i, ponte.yaw);
    }

    /* o trapiche no fim do caminho da praia: comeca onde a areia tem a altura do piso */
    cais.y = 0.0f; x = 301.0f;
    for (z = 862.0f; z < 900.0f && ground_height(x, z) > W_WATER + 0.72f; z += 0.25f) {}
    cais.x = x; cais.z = z + CAIS_L - 0.6f; cais.y = W_WATER + 0.74f;
    add_prop(PM_CAIS, cais.x, cais.z, 0.0f, 1.0f)->y = cais.y;
    for (i = -1; i < 2; i += 2) add_parede(PAREDE_CAIS, cais.x + CAIS_W * (float)i, cais.y, cais.z + 0.5f, 0.0f);
    add_parede(PAREDE_CAIS, cais.x, cais.y, cais.z + CAIS_L + 6.45f, 0.0f);
    add_prop(PM_BARCO, cais.x + 2.35f, cais.z + 2.6f, 0.12f, 1.0f)->y = W_WATER - 0.16f;
    add_prop(PM_BARCO, 289.0f, z - 4.5f, 2.5f, 1.0f); add_prop(PM_BARCO, 311.5f, z - 5.5f, -0.5f, 1.0f)->tilt = 0.16f;
    add_prop(PM_REDES, 316.5f, z - 9.5f, 0.3f, 1.0f); add_prop(PM_REDES, 283.5f, z - 8.0f, -0.35f, 1.0f);
    add_prop(PM_BARREL, 305.4f, z - 6.0f, 0.0f, 1.0f); add_prop(PM_CRATE, 306.3f, z - 7.0f, 0.5f, 1.0f);

    /* troncos que o mar devolveu, na linha da agua */
    for (k = 0; k < 6; k++) {
        x = 262.0f + 17.0f * (float)k + 6.0f * hash2(k, 5);
        for (z = 846.0f; z < 905.0f && world_height(x, z) > W_WATER + 0.30f + 0.5f * hash2(k, 8); z += 0.5f) {}
        if (z >= 905.0f || world_normal(x, z).y < 0.93f || fabsf(x - cais.x) < 6.0f) continue;
        o = add_prop(PM_TORA, x, z, 0.5f * (hash2(k, 9) - 0.5f) + (k & 1 ? PI_F : 0.0f), 0.75f + 0.45f * hash2(k, 3));
        o->y -= 0.04f;
    }

    /* placas nas forquilhas novas */
    for (k = 4; k < 6; k++) {
        beside(1, road_def[k].fs - 4.5f, -3.4f, &x, &z, &dx, &dz); a = atan2f(dx, dz);
        road_at(k, 13.0f, &b, &b, &ex, &ez);
        add_sign(x, z, atan2f(ex, ez), place_names[k == 4 ? 6 : 5], a, place_names[2]);
    }
    beside(6, 19.0f, 2.7f, &x, &z, &dx, &dz); a = atan2f(dx, dz); add_sign(x, z, a, "SERRA DO NORTE", a + PI_F, place_names[1]);
    beside(7, 18.5f, 2.7f, &x, &z, &dx, &dz); a = atan2f(dx, dz); add_sign(x, z, a, "PRAIA", a + PI_F, place_names[3]);
}

/* encosta ingreme: textura projetada de lado (no plano em pe mais de frente para a face), sem esticar */
static const int ter_tri[6][2] = { {0,0}, {1,1}, {1,0}, {0,0}, {0,1}, {1,1} };
static int steep_uv_pts(const V3 p[3], float uv[3][2])
{
    V3 n;
    int k, e;
    n = v3norm(v3cross(v3sub(p[1], p[0]), v3sub(p[2], p[0])));
    if (!(e = encosta_eixo(n.x, n.y, n.z))) return 0;
    for (k = 0; k < 3; k++) {
        uv[k][0] = encosta_u(e, p[k].x, p[k].z) * T_UV;
        uv[k][1] = -p[k].y * (T_UV * T_ALTO);
    }
    return 1;
}
static int steep_uv(int x0, int z0, int t, float uv[3][2])
{
    V3 p[3];
    int k;
    for (k = 0; k < 3; k++) {
        int xi = x0 + ter_tri[t * 3 + k][0], zi = z0 + ter_tri[t * 3 + k][1];
        p[k] = v3((float)xi * W_CELL, grid_h(xi, zi), (float)zi * W_CELL);
    }
    return steep_uv_pts(p, uv);
}

/* pedra com faixas e manchas: cinza na serra, clara e quente nas mesas do leste, areia na falesia do mar */
static Col rock_look(float x, float z, float h)
{
    float rv = fbm(x * 0.21f + 9.0f, z * 0.21f + h * 0.35f), rb = fbm(x * 0.07f + 3.0f, h * 0.5f + z * 0.05f);
    float vb = vnoise(x * 0.36f + 2.0f, z * 0.36f), vk = 0.72f + 0.56f * vb;                    /* colunas: o mesmo valor do pe ao topo */
    Col r = colmix(col(138, 136, 130), col(112, 105, 94), smooth(0.35f, 0.7f, rb));
    if (x > 820.0f && z > 60.0f && z < 760.0f) {
        float k = smooth(820.0f, 900.0f, x) * smooth(60.0f, 200.0f, z);
        Col m = colmix(col(196, 166, 128), col(168, 122, 84), smooth(0.36f, 0.64f, rb));                  /* platos: bege e ferrugem, com cortes escuros em pe */
        m = colmix(m, col(120, 92, 70), smooth(0.36f, 0.20f, vb) * 0.7f);
        r = colmix(r, m, k * 0.92f);
    }
    if (z > 780.0f) {
        float k = smooth(780.0f, 850.0f, z), v = vnoise((x + z * 0.6f) * 0.34f, h * 0.05f), w = 0.62f + 0.80f * rv;
        r = colmix(r, colmix(col(232, 200, 146), col(196, 156, 106), smooth(0.35f, 0.65f, rb)), k);
        return colscale(r, w + (0.62f + 0.46f * v - w) * k);
    }
    return colscale(r, (0.66f + 0.62f * rv) * vk);
}
/* chao por baixo da mata: folhas e sombra */
static Col grass_look(float x, float z, float h, float *mata)
{
    float nz = fbm(x * 0.15f + 100.0f, z * 0.15f), big = vnoise(x * 0.021f + 5.0f, z * 0.021f + 8.0f), t, f = forest_density(x, z);
    Col c = colmix(col(92, 128, 42), col(138, 158, 58), nz);
    t = clampf(mapa_grade(mapa_seco, x, z) * 1.15f + (big - 0.5f) * 0.55f, 0.0f, 1.0f);
    c = colmix(c, colmix(col(150, 146, 72), col(168, 150, 84), nz), t * 0.72f);                 /* capim seco */
    if (h > 16.0f) c = colmix(c, colmix(col(92, 122, 56), col(124, 142, 70), nz), smooth(16.0f, 60.0f, h) * 0.8f);
    *mata = smooth(0.46f, 0.62f, f);
    return colmix(c, colmix(col(62, 78, 36), col(92, 84, 48), nz), *mata * 0.62f);
}

/* cor do solo sem a luz e a textura dele */
static Col ground_look(float x, float z, float h, V3 n, int *tex)
{
    float rd, mata, t;
    int tx = TX_GRASS;
    Col c = grass_look(x, z, h, &mata);
    if ((t = trigo(x, z)) > 0.0f) c = colmix(c, colmix(col(196, 158, 70), col(168, 130, 56), vnoise(x * 0.5f, z * 0.5f)), t);
    if (n.y < 0.80f) {
        c = colmix(c, rock_look(x, z, h), smooth(0.80f, 0.70f, n.y));
        if (n.y < 0.76f) tx = z > 830.0f && z < 1000.0f ? TX_SAND : TX_ROCK;
    }
    if (h > 104.0f) {      /* neve so onde assenta (menos ingreme) e mais no alto; veios de pedra aparecem por baixo */
        float rv = vnoise(x * 0.09f + 9.0f, z * 0.09f), k = smooth(0.60f, 0.84f, n.y + (h - 150.0f) * 0.0035f - (rv - 0.5f) * 0.25f) * smooth(104.0f, 138.0f, h + rv * 26.0f);
        c = colmix(colmix(c, rock_look(x, z, h), smooth(104.0f, 126.0f, h)), col(238, 242, 248), k);
        tx = k > 0.5f ? TX_SNOW : h > 118.0f ? TX_ROCK : tx;
    }
    if (h < W_WATER + 1.9f || (h < W_WATER + 6.0f && z > 830.0f && z < 1000.0f)) {
        float w, d = mapa_rio(x, z, &w), praia = d > 60.0f ? 1.9f : 0.42f;                     /* a praia sobe mais que a margem do rio */
        if (praia > 1.0f && z > 830.0f && mapa_falesia_perto(x - 9.0f, z - 9.0f, x + 9.0f, z + 9.0f)) praia = 4.6f + 2.0f * vnoise(x * 0.12f, z * 0.12f);      /* ate o pe da falesia */
        if (h < W_WATER + praia && n.y > 0.72f) {
            Col sand = d > 60.0f ? col(196, 176, 128) : colmix(col(122, 112, 92), col(150, 136, 108), vnoise(x * 0.4f, z * 0.4f));
            c = colmix(c, sand, smooth(W_WATER + praia, W_WATER + praia * 0.62f, h));
            if (h < W_WATER + praia * 0.8f) tx = TX_SAND;
            c = colscale(c, 0.72f + 0.28f * smooth(W_WATER - 0.1f, W_WATER + 0.3f, h));        /* molhada na beira */
        }
    }
    /* grama pisada na beira das estradas, da praca e no cemiterio (onde ela e seca e escura) */
    rd = road_dist(x, z);
    if (rd < 5.0f) c = colmix(c, col(124, 112, 70), 0.5f * smooth(5.0f, 2.4f, rd));
    if (x < 140.0f || z < 140.0f || x > 900.0f || z > 900.0f) { *tex = tx; return c; }
    rd = world_village_dist(x, z);
    if (rd < 24.0f) c = colmix(c, col(124, 114, 70), 0.55f * smooth(14.0f, 9.0f, rd) + 0.22f * smooth(24.0f, 15.0f, rd) * vnoise(x * 0.2f, z * 0.2f));
    if ((rd = dist2d(x, z, FAZ_X, FAZ_Z)) < 15.0f) c = colmix(c, col(140, 124, 78), 0.30f * smooth(14.0f, 8.0f, rd));
    if ((rd = dist2d(x, z, CAST_X, CAST_Z)) < CAST_R + 1.0f) c = colmix(c, col(134, 124, 104), 0.8f * smooth(CAST_R + 1.0f, CAST_R - 4.0f, rd));
    { int k; for (k = 0; k < N_CAMPS; k++) if ((rd = dist2d(x, z, camps[k][0], camps[k][1])) < 8.0f) c = colmix(c, col(116, 102, 66), 0.6f * smooth(8.0f, 2.8f, rd)); }
    rd = dist2d(x, z, CEM_X, CEM_Z);
    if (rd < 24.0f) c = colmix(c, colmix(col(74, 78, 50), col(92, 84, 60), vnoise(x * 0.3f, z * 0.3f)), 0.8f * smooth(24.0f, 15.0f, rd));
    *tex = tx;
    return c;
}

static float sun_light(V3 n)
{
    float d = v3dot(n, v3(SOL_X, SOL_Y, SOL_Z));
    return 0.46f + 0.10f * n.y + 0.67f * (d > 0.0f ? d : 0.0f);         /* plano: 1 */
}

/* ---------- janela de terreno (streaming estilo GTA) ----------
   O terreno inteiro mora nesta janela de 512 x 512 m ao redor do jogador -- inclusive
   Pedrafria e as outras vilas. O mundo logico tem 4096 m de lado; as tabelas da janela
   tem tamanho fixo, qualquer que seja o mundo, e nenhuma tabela do mapa inteiro fica
   residente. Ao recentrar (passos de 128 m), a sobreposicao de tabelas, vegetacao e
   malhas da VU1 e reciclada e so as faixas novas entram na fila, geradas algumas linhas
   por quadro (a faixa nova nasce a ~98 m da camera, alem da neblina de 56 m, entao da
   tempo de sobra). A vegetacao usa os registros compactos de 10 bytes, com posicao
   relativa a origem (cabe no u16). Estradas, pracas e lampioes sao gerados por pedaco a
   partir das funcoes procedurais, como a cor e a sombra assada de cada vertice: fora da
   janela (ou numa faixa ainda gerando) os acessores da grade geram o mesmo valor na hora,
   entao nunca aparece buraco nem faixa clara na borda. */
#define WIN_CELLS 256                       /* 512 m / 2 m */
#define WIN_NV (WIN_CELLS + 1)
#define WIN_CHUNKS (WIN_CELLS / CHUNK)      /* pedacos de 16 m, como os do nucleo */
#define WIN_MAX_PLANTS 12288
static unsigned short win_hgt[WIN_NV][WIN_NV];
static unsigned short win_vcol[WIN_NV][WIN_NV];
static unsigned char win_vtex[WIN_NV][(WIN_NV + 1) / 2];
static Plant win_plants[WIN_MAX_PLANTS];
static int win_nplants, win_plants_sorted, win_ready, win_regens;
static unsigned short win_pg_start[WIN_CHUNKS * WIN_CHUNKS + 1];  /* plantas ordenadas por celula de 16 m */
static float win_ox, win_oz;                /* origem (canto) da janela, em metros */
static int win_vu[WIN_CHUNKS][WIN_CHUNKS];  /* malha da VU1 de cada pedaco da janela */
static float win_ch_minh[WIN_CHUNKS][WIN_CHUNKS], win_ch_maxh[WIN_CHUNKS][WIN_CHUNKS];
static unsigned char win_ch_hok[WIN_CHUNKS][WIN_CHUNKS];
static unsigned char win_ch_lamp[WIN_CHUNKS][WIN_CHUNKS];  /* pedaco com lampiao: 1 = luz fixa, 2 = reescrever */
static int win_mesh_init;
#define WIN_HGT(i,j) HGT(win_hgt[i][j])
static Col win_vcol_get(int i,int j){unsigned s=win_vcol[i][j];return col(((s>>11)&31)*255/31,((s>>5)&63)*255/63,(s&31)*255/31);}
static int win_vtex_get(int i,int j){return (win_vtex[i][j/2] >> ((j&1)*4)) & 15;}
static void win_vtex_set(int i,int j,int t){win_vtex[i][j/2] = (unsigned char)((win_vtex[i][j/2] & (j&1?15:240)) | (t << ((j&1)*4)));}

/* fila de geracao: retangulos de vertices [i0,i1) x [j0,j1) em tres fases
   (0 = terreno, 1 = arvores, 2 = arbustos, 3 = pedras); row = linha/slot onde parou */
typedef struct { short i0, i1, j0, j1, row, col; short px0, px1, pz0, pz1; unsigned char phase; } WinJob;
#define WIN_MAX_JOBS 32   /* recentrar com fila pendente nao pode descartar a faixa nova */
static WinJob win_jobs[WIN_MAX_JOBS];
static int win_njobs;
static float win_cam_x, win_cam_z;          /* camera, para gerar primeiro a faixa mais perto dela */
static int win_gen_max_verts;               /* maior numero de vertices gerados num quadro */
#ifdef HOST_BUILD
static long dbg_vert_color, dbg_qheight, dbg_shift_frame, dbg_reset_frame, dbg_frame_no;
static int dbg_gen_verts_frame, dbg_gen_checks_frame, dbg_finish_frame;
#endif
static long win_gen_total_verts;
static int win_gen_frames;
#ifdef HOST_BUILD
static double win_gen_max_ms, win_gen_total_ms;   /* custo de geracao por quadro (so no host) */
#endif

int world_window_bytes(void)
{
    return (int)(sizeof(win_hgt) + sizeof(win_vcol) + sizeof(win_vtex) + sizeof(win_plants) +
                 sizeof(win_pg_start) + sizeof(win_vu) +
                 sizeof(win_ch_minh) + sizeof(win_ch_maxh) + sizeof(win_ch_hok) +
                 sizeof(win_ch_lamp) + sizeof(win_jobs));
}
int world_window_regens(void) { return win_regens; }
void world_window_stats(int *pending, int *max_verts_frame, int *meshes)
{
    int i, j, n = 0;
    if (win_mesh_init)
        for (i = 0; i < WIN_CHUNKS; i++)
            for (j = 0; j < WIN_CHUNKS; j++) n += win_vu[i][j] >= 0;
    if (pending) *pending = win_njobs;
    if (max_verts_frame) *max_verts_frame = win_gen_max_verts;
    if (meshes) *meshes = n;
}

static void win_meshes_init(void)
{
    int i, j;
    if (win_mesh_init) return;
    win_mesh_init = 1;
    for (i = 0; i < WIN_CHUNKS; i++)
        for (j = 0; j < WIN_CHUNKS; j++) win_vu[i][j] = -1;
}
static void win_meshes_free_all(void)
{
    int i, j;
    win_meshes_init();
    for (i = 0; i < WIN_CHUNKS; i++)
        for (j = 0; j < WIN_CHUNKS; j++) {
            if (win_vu[i][j] >= 0) { vu1_mesh_free(win_vu[i][j]); win_vu[i][j] = -1; }
            win_ch_hok[i][j] = 0;
            win_ch_lamp[i][j] = 0;
        }
}

/* ---- acessores da grade global de vertices ----
   Dentro da janela e ja gerado: le a tabela. Fora dela ou numa faixa pendente: gera o
   mesmo valor proceduralmente (altura quantizada, cor com sol e sombra assada). */
#define HGT_CACHE_N 8192
static struct { int key; unsigned short enc; } hgt_cache[HGT_CACHE_N];
static unsigned short qheight_enc(int i, int j)
{
    int key = ((i + 8192) << 16) | (j + 8192);
    int slot = (int)(((unsigned)key * 2654435761u >> 19) & (HGT_CACHE_N - 1));
    if (proc_cache_ready && hgt_cache[slot].key == key + 1) return hgt_cache[slot].enc;
#ifdef HOST_BUILD
    dbg_qheight++;
#endif
    {   unsigned short enc = hgt_enc(raw_height((float)i * W_CELL, (float)j * W_CELL));
        if (proc_cache_ready) { hgt_cache[slot].key = key + 1; hgt_cache[slot].enc = enc; }
        return enc;
    }
}
static float qheight_grid(int i, int j)
{
    return HGT(qheight_enc(i, j));
}
static int win_vert_ready(int li, int lj)
{
    int k;
    for (k = 0; k < win_njobs; k++) {
        const WinJob *jb = &win_jobs[k];
        if (jb->phase != 0 || li < jb->i0 || li >= jb->i1 || lj < jb->j0 || lj >= jb->j1) continue;
        /* as linhas ja geradas do retangulo valem: so o que esta a frente da fila e pendente */
        if (jb->i1 - jb->i0 <= jb->j1 - jb->j0) { if (li >= jb->i0 + jb->row) return 0; }
        else if (lj >= jb->j0 + jb->row) return 0;
    }
    return 1;
}
static int win_local(int i, int j, int *li, int *lj)
{
    if (!win_ready) return 0;
    *li = i - (int)(win_ox / W_CELL);
    *lj = j - (int)(win_oz / W_CELL);
    return *li >= 0 && *li < WIN_NV && *lj >= 0 && *lj < WIN_NV && win_vert_ready(*li, *lj);
}
static float grid_h(int i, int j)
{
    int li, lj;
    if (win_local(i, j, &li, &lj)) return WIN_HGT(li, lj);
    return qheight_grid(i, j);
}
/* normal no vertice da grade: a mesma conta de world_normal (amostras a 1 m), que na grade
   de 2 m vira a media dos vizinhos -- so 5 alturas quantizadas */
static V3 grid_normal(int i, int j)
{
    return v3norm(v3(grid_h(i - 1, j) - grid_h(i + 1, j), 4.0f,
                     grid_h(i, j - 1) - grid_h(i, j + 1)));
}
static unsigned short rgb565(Col c)
{
    /* areia e pedra clara no sol passam de 255: sem o limite a cor dava a volta e virava verde-agua */
    return (unsigned short)(((int)clampf(c.r, 0.0f, 255.0f) * 31 / 255 << 11) | ((int)clampf(c.g, 0.0f, 255.0f) * 63 / 255 << 5) | ((int)clampf(c.b, 0.0f, 255.0f) * 31 / 255));
}
static Col un565(unsigned short v)
{
    return col(((v >> 11) & 31) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31);
}
/* cor e textura de um vertice da grade, geradas do zero: solo, sol e sombra assada, com a
   mesma quantizacao RGB565 de antes (inclusive a requantizacao depois da sombra) */
#define COL_CACHE_N 4096
static struct { int key; unsigned short bits; unsigned char tex; } col_cache[COL_CACHE_N];
static Col vert_color_h(int i, int j, float h, int *tex, unsigned short *bits)
{
    float x = (float)i * W_CELL, z = (float)j * W_CELL, sh;
    V3 n;
    unsigned short b;
    int key = ((i + 8192) << 16) | (j + 8192);
    int slot = (int)(((unsigned)key * 2654435761u >> 20) & (COL_CACHE_N - 1));
    if (proc_cache_ready && col_cache[slot].key == key + 1) {
        if (tex) *tex = col_cache[slot].tex;
        if (bits) *bits = col_cache[slot].bits;
        return un565(col_cache[slot].bits);
    }
#ifdef HOST_BUILD
    dbg_vert_color++;
#endif
    n = grid_normal(i, j);
    {   int tx_;
        b = rgb565(colscale(ground_look(x, z, h, n, &tx_), sun_light(n)));
        if (tex) *tex = tx_;
        if (proc_cache_ready) col_cache[slot].tex = (unsigned char)tx_;
    }
    sh = shade_at(x, z);
    if (sh > 0.0f) b = rgb565(colscale(un565(b), 1.0f - sh));
    if (proc_cache_ready) { col_cache[slot].key = key + 1; col_cache[slot].bits = b; }
    if (bits) *bits = b;
    return un565(b);
}
static Col vert_color(int i, int j, int *tex, unsigned short *bits)
{
    return vert_color_h(i, j, qheight_grid(i, j), tex, bits);
}
static Col grid_col(int i, int j)
{
    int li, lj, tx;
    if (win_local(i, j, &li, &lj)) return win_vcol_get(li, lj);
    return vert_color(i, j, &tx, NULL);
}
static int grid_vert_tex(int i, int j)
{
    int li, lj, tx;
    if (win_local(i, j, &li, &lj)) return win_vtex_get(li, lj);
    vert_color(i, j, &tx, NULL);
    return tx;
}
/* celulas sem capim em volta das covas e do tumulo do chefe (lista pequena, da carga) */
#define MAX_NOGRASS 512
static short nog_c[MAX_NOGRASS][2];
static int n_nog;
static int grid_cell_tex(int i, int j)
{
    /* a textura da celula era a do segundo triangulo dela, gravada por cima do vertice
       (i, j): maioria dos vertices (i,j), (i,j+1), (i+1,j+1); empate, a mais "forte" */
    int a0 = grid_vert_tex(i, j), a1 = grid_vert_tex(i, j + 1), a2 = grid_vert_tex(i + 1, j + 1), best, q;
    float x = ((float)i + 0.5f) * W_CELL, z = ((float)j + 0.5f) * W_CELL;
    if (a0 == a1 || a0 == a2) best = a0;
    else if (a1 == a2) best = a1;
    else {
        static const int pri[] = { TX_ROCK, TX_DIRT, TX_SAND, TX_SNOW, TX_GRASS };
        best = a0;
        for (q = 0; q < 5; q++)
            if (a0 == pri[q] || a1 == pri[q] || a2 == pri[q]) { best = pri[q]; break; }
    }
    if (best == TX_GRASS) {
        /* medir estrada/vila celula a celula pesava na montagem e no desenho pelo EE:
           uma medida no centro do pedaco diz se alguma celula dele pode ser lisa */
        static int liso_ci = 0x7fffffff, liso_cj, liso_ok;
        int ci = i >= 0 ? i / CHUNK : -((-i + CHUNK - 1) / CHUNK);
        int cj = j >= 0 ? j / CHUNK : -((-j + CHUNK - 1) / CHUNK);
        if (ci != liso_ci || cj != liso_cj) {
            float cx = ((float)(ci * CHUNK) + CHUNK * 0.5f) * W_CELL;
            float cz = ((float)(cj * CHUNK) + CHUNK * 0.5f) * W_CELL;
            liso_ci = ci; liso_cj = cj;
            liso_ok = road_dist(cx, cz) < 2.7f + 10.5f || world_village_dist(cx, cz) < 9.5f + 10.5f ||
                      (camps_flat && camp_dist(cx, cz) < CAMP_R + 0.35f + 10.5f) ||
                      (cx > CEM_X - 35.0f && cx < CEM_X + 35.0f && cz > CEM_Z - 35.0f && cz < CEM_Z + 35.0f) || dist2d(cx, cz, CAST_X, CAST_Z) < 40.0f;
        }
        if (!liso_ok) return best;
        if (road_dist(x, z) < 2.7f || world_village_dist(x, z) < 9.5f) return VT_LISO;
        if (camps_flat && camp_dist(x, z) < CAMP_R + 0.35f) return VT_LISO;
        if (fabsf(x - CAST_X) < 20.0f && fabsf(z - CAST_Z) < 16.5f && hash2(i + 3, j) > 0.16f) return VT_LISO;
        if (x > CEM_X - 24.0f && x < CEM_X + 24.0f && z > CEM_Z - 24.0f && z < CEM_Z + 24.0f)
            for (q = 0; q < n_nog; q++)
                if (nog_c[q][0] == i && nog_c[q][1] == j) return VT_LISO;
    }
    return best;
}

static void win_gen_vert(int i, int j)
{
    int gi = i + (int)(win_ox / W_CELL), gj = j + (int)(win_oz / W_CELL), tx;
    unsigned short bits;
    unsigned short enc = qheight_enc(gi, gj);
    vert_color_h(gi, gj, HGT(enc), &tx, &bits);
    win_hgt[i][j] = enc;
    win_vtex_set(i, j, tx);
    win_vcol[i][j] = bits;
}

/* uma linha de slots de vegetacao (a fixo, b variando) dentro do retangulo do trabalho;
   a planta em si vem de plant_candidate, a mesma conta do mundo inteiro */
static void win_gen_plant_row(const WinJob *jb, int a, int b_from, int b_to)
{
    int kind = jb->phase == 1 ? PK_ARVORE : jb->phase == 2 ? PK_ARBUSTO : PK_PEDRA;
    float slot = pk_slot[kind];
    float x0 = win_ox + (float)jb->px0, x1 = win_ox + (float)jb->px1;
    float z0 = win_oz + (float)jb->pz0, z1 = win_oz + (float)jb->pz1;
    int b, b0 = (int)floorf(z0 / slot) - 1 + b_from, b1 = (int)floorf(z0 / slot) - 1 + b_to;
    (void)z1;
    if ((float)(a + 1) * slot <= x0 || (float)a * slot >= x1) return;   /* slot fora da faixa: nem avalia */
    for (b = b0; b <= b1 && win_nplants < WIN_MAX_PLANTS; b++) {
        float x, z, y, sc, yaw;
        int model;
        Plant *p;
        if (!plant_candidate(a, b, kind, &x, &z, &y, &sc, &model, &yaw)) continue;
        if (x < x0 || x >= x1 || z < z0 || z >= z1) continue;
        if (x < win_ox || x >= win_ox + WIN_CELLS * W_CELL ||
            z < win_oz || z >= win_oz + WIN_CELLS * W_CELL) continue;
        p = &win_plants[win_nplants++];
        p->x = (unsigned short)((x - win_ox) * 64.0f + 0.5f);
        p->z = (unsigned short)((z - win_oz) * 64.0f + 0.5f);
        p->y = (short)(y * 64.0f);
        p->model = (unsigned char)model;
        p->s = (unsigned char)(sc * 128.0f + 0.5f);
        p->yaw = (unsigned char)yaw;
        p->flags = (unsigned char)(kind == PK_ARVORE ? 1 : kind == PK_PEDRA ? 2 : 0);
    }
}

/* avanca a fila ate gastar o orcamento do quadro (vertices de terreno / vagas de vegetacao) */
static void win_jobs_step(int vert_budget, int check_budget)
{
    int verts = 0, checks = 0;
#ifdef HOST_BUILD
    clock_t t0;
    if (!win_njobs) return;
    t0 = clock();
#else
    if (!win_njobs) return;
#endif
    win_gen_frames++;
    while (win_njobs > 0) {
        WinJob *jb = &win_jobs[0];
        int done = 0, ji, best_ji = 0;
        float best_d = 1e18f;
        for (ji = 0; ji < win_njobs; ji++) {   /* a faixa mais perto da camera primeiro */
            const WinJob *c = &win_jobs[ji];
            float rx0 = win_ox + (float)c->i0 * W_CELL, rx1 = win_ox + (float)c->i1 * W_CELL;
            float rz0 = win_oz + (float)c->j0 * W_CELL, rz1 = win_oz + (float)c->j1 * W_CELL;
            float dx = win_cam_x < rx0 ? rx0 - win_cam_x : win_cam_x > rx1 ? win_cam_x - rx1 : 0.0f;
            float dz = win_cam_z < rz0 ? rz0 - win_cam_z : win_cam_z > rz1 ? win_cam_z - rz1 : 0.0f;
            float d = dx * dx + dz * dz + (float)c->phase;   /* empate: terreno, arvores, arbustos */
            if (d < best_d) { best_d = d; best_ji = ji; }
        }
        jb = &win_jobs[best_ji];
        if (jb->phase == 0) {
            int w = jb->i1 - jb->i0, h = jb->j1 - jb->j0, left = vert_budget - verts, n;
            if (left <= 0) break;
            if (w <= h) {                    /* linhas de i fixo, aos pedacos */
                int i = jb->i0 + jb->row, j;
                if (i >= jb->i1) done = 1;
                else {
                    n = h - jb->col < left ? h - jb->col : left;
                    for (j = jb->j0 + jb->col; j < jb->j0 + jb->col + n; j++) win_gen_vert(i, j);
                    verts += n; jb->col = (short)(jb->col + n);
                    if (jb->col >= h) { jb->col = 0; jb->row++; }
                    if (jb->i0 + jb->row >= jb->i1) done = 1;
                }
            } else {                         /* linhas de j fixo, aos pedacos */
                int j = jb->j0 + jb->row, i;
                if (j >= jb->j1) done = 1;
                else {
                    n = w - jb->col < left ? w - jb->col : left;
                    for (i = jb->i0 + jb->col; i < jb->i0 + jb->col + n; i++) win_gen_vert(i, j);
                    verts += n; jb->col = (short)(jb->col + n);
                    if (jb->col >= w) { jb->col = 0; jb->row++; }
                    if (jb->j0 + jb->row >= jb->j1) done = 1;
                }
            }
        } else {
            float slot = pk_slot[jb->phase == 1 ? PK_ARVORE : jb->phase == 2 ? PK_ARBUSTO : PK_PEDRA];
            float x1 = win_ox + (float)jb->px1;
            int a1 = (int)floorf(x1 / slot) + 1;
            int row_checks = (int)((float)(jb->pz1 - jb->pz0) / slot) + 3;
            int left = check_budget - checks, n;
            if (left <= 0) break;
            if (jb->row > a1) done = 1;
            else {
                n = row_checks - jb->col < left ? row_checks - jb->col : left;
                win_gen_plant_row(jb, jb->row, jb->col, jb->col + n);
                checks += n; jb->col = (short)(jb->col + n);
                if (jb->col >= row_checks) { jb->col = 0; jb->row++; }
                if (jb->row > a1) done = 1;
            }
        }
        if (done) {
            win_njobs--;
            if (best_ji < win_njobs)
                memmove(&win_jobs[best_ji], &win_jobs[best_ji + 1],
                        sizeof(WinJob) * (size_t)(win_njobs - best_ji));
        }
    }
#ifdef HOST_BUILD
    dbg_gen_verts_frame = verts; dbg_gen_checks_frame = checks;
    if (vert_budget > 8192) dbg_finish_frame = 1;
#endif
    win_gen_total_verts += verts;
    if (vert_budget <= 8192 && verts > win_gen_max_verts) win_gen_max_verts = verts;
#ifdef HOST_BUILD
    if (vert_budget <= 8192) {   /* geracao sincrona de carga/teleporte nao entra na medida */
        double ms = (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
        win_gen_total_ms += ms;
        if (ms > win_gen_max_ms) win_gen_max_ms = ms;
    }
#endif
}
static void win_jobs_finish(void)
{
    while (win_njobs > 0) win_jobs_step(1 << 28, 1 << 28);
}


/* plantas ordenadas por celula de 16 m (colisao e camera nao varrem a janela inteira);
   plantas geradas depois da ordenacao ficam no fim, fora do indice, ate a proxima */
/* indice de celulas do prefixo ordenado [0, win_plants_sorted) */
static void win_pg_rebuild(void)
{
    static unsigned short pos[WIN_CHUNKS * WIN_CHUNKS];
    int k, c;
    memset(pos, 0, sizeof(pos));
    for (k = 0; k < win_plants_sorted; k++)
        pos[(win_plants[k].x / 1024) * WIN_CHUNKS + win_plants[k].z / 1024]++;
    for (c = k = 0; c < WIN_CHUNKS * WIN_CHUNKS; c++) {
        win_pg_start[c] = (unsigned short)k;
        k += pos[c];
    }
    win_pg_start[WIN_CHUNKS * WIN_CHUNKS] = (unsigned short)win_plants_sorted;
}
static void win_plants_sort(void)
{
    /* ordenacao por contagem de celula, estavel, com copia sequencial (a permuta por ciclos
       era acesso aleatorio e pesava no quadro em que a faixa terminava) */
    static unsigned short ord[WIN_MAX_PLANTS];
    static unsigned short pos[WIN_CHUNKS * WIN_CHUNKS];
    static Plant tmp[WIN_MAX_PLANTS];
    int k, c;
    memset(pos, 0, sizeof(pos));
    for (k = 0; k < win_nplants; k++)
        pos[(win_plants[k].x / 1024) * WIN_CHUNKS + win_plants[k].z / 1024]++;
    for (c = k = 0; c < WIN_CHUNKS * WIN_CHUNKS; c++) {
        win_pg_start[c] = (unsigned short)k;
        k += pos[c];
        pos[c] = win_pg_start[c];
    }
    win_pg_start[WIN_CHUNKS * WIN_CHUNKS] = (unsigned short)win_nplants;
    for (k = 0; k < win_nplants; k++)
        ord[pos[(win_plants[k].x / 1024) * WIN_CHUNKS + win_plants[k].z / 1024]++] = (unsigned short)k;
    for (k = 0; k < win_nplants; k++) tmp[k] = win_plants[ord[k]];
    memcpy(win_plants, tmp, sizeof(Plant) * (size_t)win_nplants);
    win_plants_sorted = win_nplants;
}


int world_plant_count(void) { return win_nplants; }

static float plant_radius(const Plant *p);
/* arvores e pedras que seguram a camera e as flechas perto de (x, z): x, y, z e a escala da arvore, ou o raio da pedra com sinal trocado */
int world_trees_near(float x, float z, float rad, float (*out)[4], int max)
{
    int n = 0, k, ci, cj;
    int ci0 = (int)floorf((x - rad - win_ox) / PG_CELL), ci1 = (int)floorf((x + rad - win_ox) / PG_CELL);
    int cj0 = (int)floorf((z - rad - win_oz) / PG_CELL), cj1 = (int)floorf((z + rad - win_oz) / PG_CELL);
    if (!win_ready) return 0;
    if (ci0 < 0) ci0 = 0;
    if (cj0 < 0) cj0 = 0;
    if (ci1 > WIN_CHUNKS - 1) ci1 = WIN_CHUNKS - 1;
    if (cj1 > WIN_CHUNKS - 1) cj1 = WIN_CHUNKS - 1;
    for (ci = ci0; ci <= ci1 + 1 && n < max; ci++)
        for (cj = cj0; cj <= cj1 && n < max; cj++) {
            int k0, k1;
            if (ci > ci1) { if (cj > cj0) break; k0 = win_plants_sorted; k1 = win_nplants; }        /* faixa ainda gerando */
            else { k0 = win_pg_start[ci * WIN_CHUNKS + cj]; k1 = win_pg_start[ci * WIN_CHUNKS + cj + 1]; }
            for (k = k0; k < k1 && n < max; k++) {
                const Plant *p = &win_plants[k];
                float px = win_ox + (float)p->x / 64.0f, pz = win_oz + (float)p->z / 64.0f, r = 0.0f;
                if (!(p->flags & 3) || fabsf(px - x) > rad || fabsf(pz - z) > rad) continue;
                if ((p->flags & 2) && (r = plant_radius(p)) < 0.45f) continue;
                out[n][0] = px; out[n][1] = (float)p->y / 64.0f; out[n][2] = pz; out[n][3] = p->flags & 2 ? -r : (float)p->s / 128.0f;
                n++;
            }
        }
    return n;
}

static void win_job_add(int i0, int i1, int j0, int j1, const int *prect, int phase)
{
    WinJob *jb;
    if (i1 <= i0 || j1 <= j0 || win_njobs >= WIN_MAX_JOBS) return;
    jb = &win_jobs[win_njobs++];
    jb->i0 = (short)i0; jb->i1 = (short)i1; jb->j0 = (short)j0; jb->j1 = (short)j1;
    jb->px0 = (short)prect[0]; jb->px1 = (short)prect[1];
    jb->pz0 = (short)prect[2]; jb->pz1 = (short)prect[3];
    jb->phase = (unsigned char)phase;
    jb->col = 0;
    if (phase == 0) jb->row = 0;
    else {
        float slot = pk_slot[phase == 1 ? PK_ARVORE : phase == 2 ? PK_ARBUSTO : PK_PEDRA];
        jb->row = (short)((int)floorf((win_ox + (float)prect[0]) / slot) - 1);
    }
}
/* enfileira terreno e depois vegetacao dos retangulos novos (terreno primeiro: e o que a
   camera alcanca antes) */
/* rects: vertices novos; prects: area de vegetacao nova, em metros relativos a janela.
   As duas particoes nao coincidem (vertice retido vai ate a borda antiga, planta e ponto
   continuo): sem separar, sobrava uma faixa de 2 m sem planta a cada recentramento. */
static void win_queue_rects(const int rects[][4], const int prects[][4], int n)
{
    int k, phase;
    for (phase = 0; phase < 4; phase++)
        for (k = 0; k < n; k++)
            win_job_add(rects[k][0], rects[k][1], rects[k][2], rects[k][3], prects[k], phase);
}

static void win_stat(const char *what)
{
#ifdef HOST_BUILD
    if (getenv("WINSTAT")) {
        int pending, maxv, meshes;
        world_window_stats(&pending, &maxv, &meshes);
        fprintf(stderr, "janela %s: origem (%.0f, %.0f), %d plantas, tabelas %d bytes, "
                        "pendentes %d, max %d verts/quadro, geracao max %.3f ms media %.3f ms, "
                        "%d malhas, geracao %d\n",
                what, win_ox, win_oz, win_nplants, world_window_bytes(),
                pending, maxv, win_gen_max_ms,
                win_gen_frames ? win_gen_total_ms / win_gen_frames : 0.0,
                meshes, win_regens);
    }
#else
    (void)what;
#endif
}

/* janela nova do zero (carga, salto/teleporte): sem sobreposicao para reciclar */
static void win_reset(float ox, float oz)
{
    static const int full[1][4] = { { 0, WIN_NV, 0, WIN_NV } };
    static const int pfull[1][4] = { { 0, WIN_CELLS * 2, 0, WIN_CELLS * 2 } };
    win_meshes_free_all();
    win_ox = ox; win_oz = oz;
    win_nplants = 0; win_plants_sorted = 0; win_njobs = 0;
    win_ready = 1;
    win_regens++;
#ifdef HOST_BUILD
    dbg_reset_frame = dbg_frame_no;
#endif
    win_queue_rects(full, pfull, 1);
    win_jobs_finish();          /* a janela e o terreno inteiro: sem ela nao ha chao */
    win_plants_sort();
    win_stat("nova (sincrona)");
}

/* recentra reciclando a sobreposicao: tabelas, plantas e malhas dos pedacos que continuam
   na janela sao deslocados; so as faixas que entraram sao geradas, por quadro */
static void win_shift(float nox, float noz)
{
    float dxm = nox - win_ox, dzm = noz - win_oz;
    int dx = (int)(dxm / W_CELL), dz = (int)(dzm / W_CELL);
    int i0 = dx > 0 ? 0 : -dx, i1 = dx > 0 ? WIN_NV - dx : WIN_NV;
    int j0 = dz > 0 ? 0 : -dz, j1 = dz > 0 ? WIN_NV - dz : WIN_NV;
    int i, j, k, rects[2][4], prects[2][4], nr = 0;
    /* fila pendente: os retangulos sao locais a janela, entao traduz e recorta para a nova.
       Sem isso, o trabalho pendente passava a apontar para outra area (gerando de novo o que
       ja estava pronto, marcando pedaco visivel como pendente e duplicando planta ao voltar).
       Terreno recomeca o retangulo (mesmos valores, com cache e barato); planta mantem o
       progresso (a linha e o slot global) e o recorte evita gerar fora da janela, que seria
       duplicado quando a faixa nova cobrisse a area de novo. */
    {   int w = 0;
        for (k = 0; k < win_njobs; k++) {
            WinJob jb = win_jobs[k];
            jb.i0 = (short)(jb.i0 - dx); jb.i1 = (short)(jb.i1 - dx);
            jb.j0 = (short)(jb.j0 - dz); jb.j1 = (short)(jb.j1 - dz);
            jb.px0 = (short)(jb.px0 - (int)dxm); jb.px1 = (short)(jb.px1 - (int)dxm);
            jb.pz0 = (short)(jb.pz0 - (int)dzm); jb.pz1 = (short)(jb.pz1 - (int)dzm);
            if (jb.phase == 0) {
                if (jb.i0 < 0) jb.i0 = 0;
                if (jb.j0 < 0) jb.j0 = 0;
                if (jb.i1 > WIN_NV) jb.i1 = WIN_NV;
                if (jb.j1 > WIN_NV) jb.j1 = WIN_NV;
                if (jb.i1 <= jb.i0 || jb.j1 <= jb.j0) continue;
                jb.row = 0; jb.col = 0;
            } else {
                if (jb.px0 < 0) jb.px0 = 0;
                if (jb.pz0 < 0) jb.pz0 = 0;
                if (jb.px1 > WIN_CELLS * 2) jb.px1 = WIN_CELLS * 2;
                if (jb.pz1 > WIN_CELLS * 2) jb.pz1 = WIN_CELLS * 2;
                if (jb.px1 <= jb.px0 || jb.pz1 <= jb.pz0) continue;
            }
            win_jobs[w++] = jb;
        }
        win_njobs = w;
    }
    /* tabelas: copia a sobreposicao (destino i,j vem da origem i+dx, j+dz) */
    for (k = 0; k < i1 - i0; k++) {
        int di = dx > 0 ? i0 + k : i1 - 1 - k, si = di + dx;
        memmove(&win_hgt[di][j0], &win_hgt[si][j0 + dz], sizeof(unsigned short) * (size_t)(j1 - j0));
        memmove(&win_vcol[di][j0], &win_vcol[si][j0 + dz], sizeof(unsigned short) * (size_t)(j1 - j0));
        memmove(&win_vtex[di][j0 / 2], &win_vtex[si][(j0 + dz) / 2], (size_t)((j1 - j0 + 1) / 2));
    }
    /* plantas que continuam na janela: ajusta a posicao relativa, descarta as que sairam */
    {   int w = 0, w_sorted = 0;
        for (k = 0; k < win_nplants; k++) {
            Plant p = win_plants[k];
            float x = win_ox + (float)p.x / 64.0f, z = win_oz + (float)p.z / 64.0f;
            if (x < nox || x >= nox + WIN_CELLS * W_CELL ||
                z < noz || z >= noz + WIN_CELLS * W_CELL) continue;
            p.x = (unsigned short)((x - nox) * 64.0f + 0.5f);
            p.z = (unsigned short)((z - noz) * 64.0f + 0.5f);
            if (k < win_plants_sorted) w_sorted++;
            win_plants[w++] = p;
        }
        win_nplants = w;
        win_plants_sorted = w_sorted;   /* a ordem por celula se mantem: os indices so traduzem */
    }
    /* malhas dos pedacos: as que saem sao liberadas, as que ficam sao deslocadas */
    {   int dcx = dx / CHUNK, dcz = dz / CHUNK;
        int ci0 = dcx > 0 ? 0 : -dcx, ci1 = dcx > 0 ? WIN_CHUNKS - dcx : WIN_CHUNKS;
        int cj0 = dcz > 0 ? 0 : -dcz, cj1 = dcz > 0 ? WIN_CHUNKS - dcz : WIN_CHUNKS;
        static int tvu[WIN_CHUNKS][WIN_CHUNKS];
        static float tmn[WIN_CHUNKS][WIN_CHUNKS], tmx[WIN_CHUNKS][WIN_CHUNKS];
        static unsigned char thok[WIN_CHUNKS][WIN_CHUNKS], tlamp[WIN_CHUNKS][WIN_CHUNKS];
        for (i = 0; i < WIN_CHUNKS; i++)
            for (j = 0; j < WIN_CHUNKS; j++) {
                int si = i + dcx, sj = j + dcz;
                if (i >= ci0 && i < ci1 && j >= cj0 && j < cj1) {
                    tvu[i][j] = win_vu[si][sj];
                    tmn[i][j] = win_ch_minh[si][sj]; tmx[i][j] = win_ch_maxh[si][sj];
                    thok[i][j] = win_ch_hok[si][sj]; tlamp[i][j] = win_ch_lamp[si][sj];
                } else { tvu[i][j] = -1; thok[i][j] = 0; tlamp[i][j] = 0; }
            }
        for (i = 0; i < WIN_CHUNKS; i++)
            for (j = 0; j < WIN_CHUNKS; j++) {
                int di = i - dcx, dj = j - dcz;
                if (di < 0 || di >= WIN_CHUNKS || dj < 0 || dj >= WIN_CHUNKS) {
                    if (win_vu[i][j] >= 0) vu1_mesh_free(win_vu[i][j]);
                }
            }
        memcpy(win_vu, tvu, sizeof(win_vu));
        memcpy(win_ch_minh, tmn, sizeof(win_ch_minh));
        memcpy(win_ch_maxh, tmx, sizeof(win_ch_maxh));
        memcpy(win_ch_hok, thok, sizeof(win_ch_hok));
        memcpy(win_ch_lamp, tlamp, sizeof(win_ch_lamp));
    }
    win_ox = nox; win_oz = noz;
#ifdef HOST_BUILD
    dbg_shift_frame = dbg_frame_no;
#endif
    win_pg_rebuild();           /* so o indice; as da faixa nova entram no fim, fora dele */
    win_regens++;
    /* faixas novas: a de x inteira e a de z so na parte que ja era valida */
    if (dx > 0) {
        rects[nr][0] = i1; rects[nr][1] = WIN_NV; rects[nr][2] = 0; rects[nr][3] = WIN_NV;
        prects[nr][0] = WIN_CELLS * 2 - (int)dxm; prects[nr][1] = WIN_CELLS * 2;
        prects[nr][2] = 0; prects[nr][3] = WIN_CELLS * 2; nr++;
    } else if (dx < 0) {
        rects[nr][0] = 0; rects[nr][1] = i0; rects[nr][2] = 0; rects[nr][3] = WIN_NV;
        prects[nr][0] = 0; prects[nr][1] = -(int)dxm;
        prects[nr][2] = 0; prects[nr][3] = WIN_CELLS * 2; nr++;
    }
    if (dz > 0) {
        rects[nr][0] = i0; rects[nr][1] = i1; rects[nr][2] = j1; rects[nr][3] = WIN_NV;
        prects[nr][0] = dx < 0 ? -(int)dxm : 0;
        prects[nr][1] = dx > 0 ? WIN_CELLS * 2 - (int)dxm : WIN_CELLS * 2;
        prects[nr][2] = WIN_CELLS * 2 - (int)dzm; prects[nr][3] = WIN_CELLS * 2; nr++;
    } else if (dz < 0) {
        rects[nr][0] = i0; rects[nr][1] = i1; rects[nr][2] = 0; rects[nr][3] = j0;
        prects[nr][0] = dx < 0 ? -(int)dxm : 0;
        prects[nr][1] = dx > 0 ? WIN_CELLS * 2 - (int)dxm : WIN_CELLS * 2;
        prects[nr][2] = 0; prects[nr][3] = -(int)dzm; nr++;
    }
    win_queue_rects((const int (*)[4])rects, (const int (*)[4])prects, nr);
    win_stat("recentrada");
}

/* o que falta gerar da janela vai em fatias pequenas, no trabalho de fundo (world_fundo). A faixa nova comeca a uns 190 m da camera e a vista de
   perto acaba em 100: no ritmo normal ela leva uns 4 segundos. Se a camera chega perto do que falta, vai mais por quadro, com ou sem tempo */
static float win_falta;                    /* distancia da camera ate o que falta gerar */
static void win_perto(float x, float z)
{
    int k;
    win_cam_x = x; win_cam_z = z;
    win_falta = 1e9f;
    for (k = 0; k < win_njobs; k++) {
        const WinJob *jb = &win_jobs[k];
        float rx0, rx1, rz0, rz1, dx, dz, d;
        rx0 = win_ox + (float)jb->i0 * W_CELL; rx1 = win_ox + (float)jb->i1 * W_CELL;
        rz0 = win_oz + (float)jb->j0 * W_CELL; rz1 = win_oz + (float)jb->j1 * W_CELL;
        dx = x < rx0 ? rx0 - x : x > rx1 ? x - rx1 : 0.0f;
        dz = z < rz0 ? rz0 - z : z > rz1 ? z - rz1 : 0.0f;
        d = sqrtf(dx * dx + dz * dz);
        if (d < win_falta) win_falta = d;
    }
}

/* garante a janela cobrindo (x, z) com folga; recentra em passos de 64 m */
#define WIN_PASSO 64.0f
static void win_ensure(float x, float z)
{
    float ox, oz;
#ifdef HOST_BUILD
    static int stat_frames;
    if (getenv("WINSTAT") && ++stat_frames % 1800 == 0) win_stat("periodica");
#endif
    win_meshes_init();
    ox = floorf((x - WIN_CELLS * W_CELL * 0.5f + WIN_PASSO * 0.5f) / WIN_PASSO) * WIN_PASSO;
    oz = floorf((z - WIN_CELLS * W_CELL * 0.5f + WIN_PASSO * 0.5f) / WIN_PASSO) * WIN_PASSO;
    ox = clampf(ox, WORLD_MIN, WORLD_MAX - WIN_CELLS * W_CELL);
    oz = clampf(oz, WORLD_MIN, WORLD_MAX - WIN_CELLS * W_CELL);
    if (!win_ready) { win_reset(ox, oz); return; }
    /* na divisa entre dois passos ela so muda quando a camera passa 12 m: andando de um lado para o outro nao refaz a mesma faixa */
    if (fabsf(x - WIN_CELLS * W_CELL * 0.5f - win_ox) < WIN_PASSO * 0.5f + 12.0f || win_ox == clampf(ox, WORLD_MIN, WORLD_MAX - WIN_CELLS * W_CELL)) ox = win_ox;
    if (fabsf(z - WIN_CELLS * W_CELL * 0.5f - win_oz) < WIN_PASSO * 0.5f + 12.0f || win_oz == clampf(oz, WORLD_MIN, WORLD_MAX - WIN_CELLS * W_CELL)) oz = win_oz;
    if (ox == win_ox && oz == win_oz) { win_perto(x, z); return; }
    if (fabsf(ox - win_ox) >= WIN_CELLS * W_CELL || fabsf(oz - win_oz) >= WIN_CELLS * W_CELL) {
        win_reset(ox, oz);                /* teleporte: sem sobreposicao para reciclar */
        return;
    }
    /* recentra na hora, mesmo com fila pendente (win_shift traduz o trabalho). Antes o
       recentramento esperava a fila acabar: andando, a margem so caia a 64 m com a faixa
       ainda gerando, e ai a fila inteira terminava sincrona num quadro + faixa dobrada perto
       da camera -- era o pico de TER de 91 ms. Nao ha buraco: o que esta pendente e gerado
       proceduralmente (com cache) ate a faixa ficar pronta. */
    {
        int salto = fabsf(ox - win_ox) > 130.0f || fabsf(oz - win_oz) > 130.0f;      /* andando ela muda 64 m por vez: isto e um jogo carregado */
        win_shift(ox, oz);
        if (salto) { win_jobs_finish(); win_plants_sort(); }                         /* arvores e pedras prontas ja no primeiro quadro */
    }
    win_perto(x, z);
}

/* pedaco da janela com o terreno ja gerado (nenhuma faixa pendente encosta nele) */
static int win_chunk_ready(int ci, int cj)
{
    int k;
    for (k = 0; k < win_njobs; k++) {
        const WinJob *jb = &win_jobs[k];
        if (jb->phase != 0) continue;
        if (jb->i0 <= ci * CHUNK + CHUNK && jb->i1 > ci * CHUNK &&
            jb->j0 <= cj * CHUNK + CHUNK && jb->j1 > cj * CHUNK) return 0;
    }
    return 1;
}
static void win_chunk_bounds(int ci, int cj, float *mn, float *mx)
{
    int a, b;
    if (!win_ch_hok[ci][cj] && win_chunk_ready(ci, cj)) {
        float lo = 1e9f, hi = -1e9f;
        for (a = 0; a <= CHUNK; a++)
            for (b = 0; b <= CHUNK; b++) {
                float h = WIN_HGT(ci * CHUNK + a, cj * CHUNK + b);
                if (h < lo) lo = h;
                if (h > hi) hi = h;
            }
        win_ch_minh[ci][cj] = lo; win_ch_maxh[ci][cj] = hi;
        win_ch_hok[ci][cj] = 1;
    }
    *mn = win_ch_hok[ci][cj] ? win_ch_minh[ci][cj] : -2.0f;
    *mx = win_ch_hok[ci][cj] ? win_ch_maxh[ci][cj] : 60.0f;
}
/* ---------- luz fixa dos lampioes ----------
   Cada vertice do chao (e das casas) guarda quanto recebe dos lampioes por perto; a noite essa luz e somada com a forca de
   w_window_light, em passos de 1/16 (as malhas so sao reescritas quando ela ou a escuridao mudam) */
float w_window_light;
#define MAX_LAMPS 72
static float lamps[MAX_LAMPS][3];
static int nlamps;
static int lamp_lv, lamp_key;
#define LAMP_K ((float)lamp_lv * (1.0f / 16.0f))
/* luz dos lampioes no que esta em volta: fraca enquanto ainda ha claridade do dia (os vidros acendem antes) */
float world_lamp_k(void) { float a = r_night_amount() / 0.55f; return LAMP_K * (0.2f + 0.8f * (a < 1.0f ? a : 1.0f)); }
#define LAMP_R 7.0f

static void list_lamps(void)
{
    int i, k;
    nlamps = 0;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        if (nature(o->type) || o->type == OB_FIRE || SEM_MODELO(o)) continue;
        for (k = 0; k < 4 && nlamps < MAX_LAMPS; k++) {
            const float *l = PROP_LAMP(o->model, k);
            V3 p;
            if (l[1] < 0.0f) break;
            p = obj_point(o, l[0], l[1], l[2]);
            lamps[nlamps][0] = p.x; lamps[nlamps][1] = p.y; lamps[nlamps++][2] = p.z;
        }
    }
}

/* lampioes a menos de range de (px, pz) */
int world_lamps(float px, float pz, float range, V3 *pos, int max)
{
    int i, n = 0;
    for (i = 0; i < nlamps && n < max; i++)
        if (fabsf(lamps[i][0] - px) < range && fabsf(lamps[i][2] - pz) < range && dist2d(lamps[i][0], lamps[i][2], px, pz) < range)
            pos[n++] = v3(lamps[i][0], lamps[i][1], lamps[i][2]);
    return n;
}

/* quanto o chao em p recebe dos n lampioes de L (0 a 255, na escala de vu1_mesh_lamps) */
static float lamp_ground(V3 p, const V3 *L, int n)
{
    float sum = 0.0f;
    int i;
    for (i = 0; i < n; i++) {
        float ex = L[i].x - p.x, ey = L[i].y - p.y, ez = L[i].z - p.z, d = sqrtf(ex * ex + ey * ey + ez * ez), w;
        if (d >= LAMP_R) continue;
        w = 1.0f - d / LAMP_R;
        sum += w * w * (0.5f + 0.5f * ey / (d > 0.01f ? d : 0.01f));
    }
    sum *= 165.0f;
    return sum > 255.0f ? 255.0f : sum;
}

/* ---------- faces do chao ----------
   Um pedaco do terreno sao as celulas dele e, por cima, as estradas e o calcamento das vilas. As faces saem uma a uma para quem
   monta a malha da VU1 ou desenha pelo EE. As estradas sao recortadas em cima dos proprios triangulos do terreno: acompanham
   o relevo sem atravessar nem flutuar, com a borda lisa em vez dos degraus de 2 m das celulas */
typedef struct { float x, y, z, r, g, b, nl, u, v; } GVert;
typedef void (*GEmit)(const GVert *q, int n, int tex);      /* 3 ou 4 vertices em volta, frente para cima */

typedef struct { float x, y, z, l, nl, d, s, m; } CV;       /* vertice do recorte: luz, lampioes, distancia ao eixo, metros, cascalho */
#define CV_D 5
#define CV_S 6
/* corta o poligono onde o campo f passa de lim (sg = 1 fica o maior, -1 o menor) */
static int cut(const CV *p, int n, int f, float lim, float sg, CV *o)
{
    int i, k, m = 0;
    for (i = 0; i < n; i++) {
        const float *a = (const float *)&p[i], *b = (const float *)&p[(i + 1) % n];
        float da = (a[f] - lim) * sg, db = (b[f] - lim) * sg;
        if (da >= 0.0f) o[m++] = p[i];
        if ((da >= 0.0f) != (db >= 0.0f)) {
            float t = da / (da - db), *q = (float *)&o[m++];
            for (k = 0; k < 8; k++) q[k] = a[k] + (b[k] - a[k]) * t;
        }
    }
    return m;
}

/* faixas do chao batido, em larguras a partir do eixo da estrada: leito ate BED_CUT, beira irregular (com capim) de EDGE_D0 a EDGE_D1, e
   os dois sulcos das rodas. As faixas sao pedacos da folha TX_ESTRADA (u); cada uma fica um pouco mais alta que a de baixo */
#define TXU(px) ((float)(px) / 128.0f)
#define BED_D    1.80f       /* a borda do leito: raio das pracas, medida das distancias */
#define BED_CUT  1.90f       /* ele entra um pouco debaixo da beira, que comeca recortada */
#define EDGE_D0  1.66f
#define EDGE_D1  2.80f
#define EDGE_U0  TXU(1.5f)
#define EDGE_KU  (TXU(53.0f) / (EDGE_D1 - EDGE_D0))
#define EDGE_REP 0.375f      /* repeticoes da folha por metro de beira */
#define RUT_REP  0.45f
static const struct { float d0, d1, u0, u1, voff; } ruts[2] = {
    { 0.44f, 1.12f, TXU(57.5f), TXU(90.5f), 0.21f },
    { -1.12f, -0.44f, TXU(90.5f), TXU(57.5f), 0.70f },
};
#define ROAD_BASE  col(128, 104, 72)
#define ROAD_GRAVEL col(126, 119, 108)
/* terra clara e arenosa: caminhos da fazenda e do castelo, trilha da serra e o da praia */
static float terra_clara(float x, float z)
{
    float k = smooth(96.0f, 60.0f, dist2d(x, z, 664.0f, 384.0f));
    k = fmaxf(k, smooth(196.0f, 176.0f, z) * smooth(480.0f, 450.0f, x) * 0.85f);
    return fmaxf(k, smooth(810.0f, 826.0f, z));
}
#define RAMAL(r) (road_def[r].pai >= 0)          /* sai de cima de outra estrada */
#define PONTA(r) (road_def[r].p1 < 0)            /* termina redonda, sem praca */

/* comeco e fim das faixas: debaixo do calcamento das pracas; o ramal nasce no meio da outra estrada */
static void road_span(int r, float *s0, float *s1)
{
    *s0 = RAMAL(r) ? 0.0f : 6.7f;
    *s1 = road_len(r) - (PONTA(r) ? 0.4f : 5.7f);
}

/* luz de cada vertice da grade: cor pronta sobre a cor sem luz (sol, sombra das arvores e das casas) */
static float vert_light(int xi, int zi)
{
    float x = (float)xi * W_CELL, z = (float)zi * W_CELL, k;
    int tx;
    Col a = grid_col(xi, zi), b = ground_look(x, z, grid_h(xi, zi), world_normal(x, z), &tx);
    k = (a.r + 2.0f * a.g) / (b.r + 2.0f * b.g + 0.01f);
    return clampf(k, 0.25f, 1.15f);
}

/* ordem das celulas de um pedaco: vizinhas ficam juntas, e cada lote da VU1 vira um retalho compacto (curva de Hilbert 8 x 8) */
static unsigned char cell_ord[CHUNK * CHUNK];
static void cell_order(void)
{
    int k;
    for (k = 0; k < CHUNK * CHUNK; k++) {
        int x = 0, y = 0, q = k, t, rx, ry;
        for (t = 1; t < CHUNK; t *= 2) {
            rx = 1 & (q / 2); ry = 1 & (q ^ rx);
            if (!ry) { int w; if (rx) { x = t - 1 - x; y = t - 1 - y; } w = x; x = y; y = w; }
            x += t * rx; y += t * ry; q /= 4;
        }
        cell_ord[k] = (unsigned char)(x * CHUNK + y);
    }
}

static void emit_count(const GVert *q, int n, int tex);      /* primeira passada da malha: so conta */
static void emit_poly(const CV *p, int n, const Col *c, float lift, int tex, float u0, float ku, float d0, float kv, float v0, GEmit emit)
{
    GVert q[12];
    int i;
    if (emit == emit_count) {                        /* so contando: tanto faz onde ficam */
        if (n == 4) { emit(q, 4, tex); return; }
        for (i = 1; i + 1 < n; i += 2) emit(q, i + 2 < n ? 4 : 3, tex);
        return;
    }
    for (i = 0; i < n; i++) {
        Col k = colmix(colmix(c[0], c[1], p[i].m), colmix(col(184, 150, 106), col(168, 142, 108), p[i].m), terra_clara(p[i].x, p[i].z) * 0.9f);          /* terra e cascalho: a folha da beira e relativa a mesma cor */
        q[i].x = p[i].x; q[i].y = p[i].y + lift; q[i].z = p[i].z;
        q[i].r = k.r * p[i].l; q[i].g = k.g * p[i].l; q[i].b = k.b * p[i].l;
        if (tex == TX_DIRT) { q[i].u = p[i].x * T_UV; q[i].v = p[i].z * T_UV; }
        else { q[i].u = u0 + (p[i].d - d0) * ku; q[i].v = p[i].s * kv + v0; }
        q[i].nl = p[i].nl;
    }
    if (n == 4) { emit(q, 4, tex); return; }
    for (i = 1; i + 1 < n; i += 2) {                 /* leque: de dois em dois triangulos */
        GVert f[4];
        f[0] = q[0]; f[1] = q[i]; f[2] = q[i + 1];
        if (i + 2 < n) { f[3] = q[i + 2]; emit(f, 4, tex); } else emit(f, 3, tex);
    }
}

/* lampioes que alcancam um pedaco */
static int chunk_lamps(int ci, int cj, V3 *L, int max)
{
    return world_lamps(((float)ci + 0.5f) * CHUNK * W_CELL, ((float)cj + 0.5f) * CHUNK * W_CELL, 12.0f + LAMP_R, L, max);
}

/* ---- o chao batido e um so: a uniao das estradas e das pracas ----
   Cada estrada e cada praca diz a que distancia o ponto esta da sua propria beira (em larguras, com BED_D na divisa). Vale a menor,
   com o canto arredondado onde duas se encontram, e o contorno da uniao recebe uma beira so: nenhuma atravessa o leito da outra */
#define N_PRIM (N_ROADS + 4)          /* 0 a 3: estradas; depois as pracas das quatro vilas */
#define UNI_K  1.5f                   /* quanto o canto e arredondado */
#define UNI_N  4                      /* celula do terreno em UNI_N x UNI_N pedacos nos encontros */

/* largura relativa da estrada r, ora mais larga, ora mais estreita; o desvio nasce com a largura da estrada de onde sai */
static float road_ws(int r, float s)
{
    float w = road_def[r].larg * (0.92f + 0.18f * vnoise(s * 0.11f, (float)r * 7.0f));
    if (RAMAL(r) && s < 13.0f) w = lerpf(road_ws(road_def[r].pai, s + road_def[r].fs), w, smooth(1.5f, 13.0f, s));
    return w;
}

static float praca_r(int v) { return v == 0 ? 9.7f : 8.7f; }
static float praca_d(int v, float x, float z, float *th)
{
    float ex = x - vilas[v][0], ez = z - vilas[v][1], a = atan2f(ex, ez), f = (float)v * 1.7f;
    *th = a;
    return BED_D + sqrtf(ex * ex + ez * ez) - praca_r(v)
         - 0.34f * sinf(2.0f * a + f) - 0.26f * sinf(3.0f * a + 2.1f * f + 1.0f) - 0.16f * sinf(5.0f * a + 3.3f * f);
}

/* lugar do ponto na estrada ou praca k: d em larguras (nas estradas com sinal, + a direita) e s ao longo dela (metros; na praca,
   o angulo). 0 = longe */
static int prim_eval(int k, float x, float z, float *d, float *s)
{
    if (k >= N_ROADS) {
        if (dist2d(x, z, vilas[k - N_ROADS][0], vilas[k - N_ROADS][1]) > 20.0f) return 0;
        *d = praca_d(k - N_ROADS, x, z, s);
        return 1;
    }
    if (!road_coords(k, x, z, d, s)) return 0;
    *d /= road_ws(k, *s);
    return 1;
}

/* distancia ate a beira; as estradas terminam redondas (debaixo do calcamento) */
static float prim_f(int k, float d, float s)
{
    float s0, s1, o;
    if (k >= N_ROADS) return d;
    road_span(k, &s0, &s1);
    o = s < s0 ? s0 - s : s > s1 ? s - s1 : 0.0f;
    if (o <= 0.0f) return fabsf(d);
    o /= road_ws(k, s);
    return sqrtf(d * d + o * o);
}

/* arredondado do canto entre a e b (a < b) neste ponto; entre a estrada e o desvio, so no bico de grama entre os dois */
static float uni_k(int a, float da, int b, float db)
{
    if (b >= N_ROADS) return a < N_ROADS && (road_def[a].p0 == b - N_ROADS || road_def[a].p1 == b - N_ROADS) ? UNI_K : 0.0f;
    return road_def[b].pai == a && da > 0.0f && db < 0.0f ? UNI_K : 0.0f;
}

/* textura ao longo da beira de cada estrada (0 direita, 1 esquerda) e praca: v = s * rep + c, crescendo sempre no mesmo sentido em
   volta do chao batido */
static struct { float rep, c; } beira[N_PRIM][2];
static float beira_v(int k, float d, float s) { int l = k < N_ROADS && d < 0.0f; return s * beira[k][l].rep + beira[k][l].c; }

/* cantos: a linha do meio da beira em volta de cada encontro, da beira de kx ate a de ky. A textura anda com o comprimento dela, para
   nao esticar na curva, e chega certa nas duas pontas. Dois por entrada de vila (direita e esquerda da estrada) e o bico do desvio */
#define N_CANTOS (N_ROADS * 4)          /* por estrada: praca do comeco (direita, esquerda) e do fim; o ramal usa o primeiro para o bico */
#define CANTO_P  28
#define BEIRA_M  (0.5f * (EDGE_D0 + EDGE_D1))
typedef struct { int kx, ky, n; float x[CANTO_P], z[CANTO_P], l[CANTO_P], v0, rep, volta; } Canto;
static Canto cantos[N_CANTOS];

/* ponto a w larguras da estrada (lado +1 direita, -1 esquerda) ou praca k, na altura s dela */
static void prim_point(int k, float lado, float s, float w, float *x, float *z)
{
    if (k >= N_ROADS) {
        float th, sn = sinf(s), cs = cosf(s), r;
        *x = vilas[k - N_ROADS][0]; *z = vilas[k - N_ROADS][1];
        r = w + 1.0f - praca_d(k - N_ROADS, *x + sn, *z + cs, &th);
        *x += sn * r; *z += cs * r;
    } else {
        float dx, dz;
        road_at(k, s, x, z, &dx, &dz);
        w *= lado * road_ws(k, s);
        *x += dz * w; *z -= dx * w;
    }
}
static float prim_fv(int k, float x, float z, float *v)
{
    float d, t;
    if (!prim_eval(k, x, z, &d, &t)) return 99.0f;
    if (v) *v = beira_v(k, d, t);
    return prim_f(k, d, t);
}

/* metade do canto: a partir do bico, pela beira de k (ds metros de cada vez), ate a outra (o) nao fazer mais efeito */
static int canto_lado(int k, float lado, float s, float ds, int o, float *px, float *pz)
{
    int n, i;
    for (n = 0; n < CANTO_P / 2 - 1; n++) {
        float a = BEIRA_M, b = BEIRA_M + UNI_K * 0.25f, x, z;
        s += ds;
        for (i = 0; i < 8; i++) {                /* larguras em que a uniao vale BEIRA_M */
            float m = 0.5f * (a + b), f, t;
            prim_point(k, lado, s, m, &x, &z);
            f = prim_fv(o, x, z, NULL);
            t = clampf(0.5f + 0.5f * (f - m) / UNI_K, 0.0f, 1.0f);
            if (f + (m - f) * t - UNI_K * t * (1.0f - t) < BEIRA_M) a = m; else b = m;
        }
        prim_point(k, lado, s, 0.5f * (a + b), &x, &z);
        px[n] = x; pz[n] = z;
        prim_point(k, lado, s, BEIRA_M, &x, &z);
        if (prim_fv(o, x, z, NULL) > BEIRA_M + UNI_K + 0.35f) { n++; break; }
    }
    return n;
}

/* c: r e a estrada (lado +1 ou -1) que sai de cima de k no metro s, andando ds por vez; primeiro: a beira vem dela para a de k */
static void canto_build(Canto *c, int r, float lado, float s, float ds, int k, int primeiro)
{
    float ax[CANTO_P / 2], az[CANTO_P / 2], bx[CANTO_P / 2], bz[CANTO_P / 2], x = 0.0f, z = 0.0f, d = 0.0f, t = 0.0f, w = BEIRA_M + UNI_K * 0.25f, h = ds;
    int i, na, nb, n = 0;
    for (i = 0; i < 160; i++, s += ds) {         /* o bico: onde as duas valem o mesmo */
        prim_point(r, lado, s, w, &x, &z);
        if (!prim_eval(k, x, z, &d, &t) || d >= w) break;
    }
    for (i = 0; i < 8; i++) {
        h *= 0.5f;
        prim_point(r, lado, s, w, &x, &z);
        s += prim_eval(k, x, z, &d, &t) && d < w ? h : -h;
    }
    prim_point(r, lado, s, w, &x, &z);
    prim_eval(k, x, z, &d, &t);
    na = canto_lado(r, lado, s, ds > 0.0f ? 0.36f : -0.36f, k, ax, az);
    {   /* para que lado a beira de k se afasta de r */
        float u = k >= N_ROADS ? 0.36f / praca_r(k - N_ROADS) : 0.36f, lk = d < 0.0f ? -1.0f : 1.0f, x1, z1, x2, z2;
        prim_point(k, lk, t + u, BEIRA_M, &x1, &z1); prim_point(k, lk, t - u, BEIRA_M, &x2, &z2);
        if (prim_fv(r, x1, z1, NULL) < prim_fv(r, x2, z2, NULL)) u = -u;
        nb = canto_lado(k, lk, t, u, r, bx, bz);
    }
    if (primeiro) {
        c->kx = r; c->ky = k;
        for (i = na - 1; i >= 0; i--, n++) { c->x[n] = ax[i]; c->z[n] = az[i]; }
        c->x[n] = x; c->z[n++] = z;
        for (i = 0; i < nb; i++, n++) { c->x[n] = bx[i]; c->z[n] = bz[i]; }
    } else {
        c->kx = k; c->ky = r;
        for (i = nb - 1; i >= 0; i--, n++) { c->x[n] = bx[i]; c->z[n] = bz[i]; }
        c->x[n] = x; c->z[n++] = z;
        for (i = 0; i < na; i++, n++) { c->x[n] = ax[i]; c->z[n] = az[i]; }
    }
    c->n = n;
    c->l[0] = 0.0f;
    for (i = 1; i < n; i++) c->l[i] = c->l[i - 1] + dist2d(c->x[i], c->z[i], c->x[i - 1], c->z[i - 1]);
}

/* textura do canto a partir das que chegam nas duas pontas. Devolve quanto somar na beira da estrada r (uma das duas) para ela ter ali
   a densidade certa, sem esticar; s: onde a linha encosta na beira dela */
static float canto_fit(Canto *c, int r, float *s)
{
    float va = 0.0f, vb = 0.0f, e, d;
    int n = c->n - 1;
    prim_fv(c->kx, c->x[0], c->z[0], &va); prim_fv(c->ky, c->x[n], c->z[n], &vb);
    e = EDGE_REP * c->l[n] - (vb - va);
    c->volta = floorf(e + 0.5f);                                              /* repeticoes inteiras de diferenca */
    c->v0 = va; c->rep = (vb + c->volta - va) / c->l[n];
    n = c->kx == r ? 0 : n;
    prim_eval(r, c->x[n], c->z[n], &d, s);
    return n ? e - c->volta : c->volta - e;
}

/* ponto da linha do canto mais perto de (x, z) */
static int canto_perto(const Canto *c, float x, float z)
{
    int i, m = 0;
    float b2 = 1e9f;
    for (i = 0; i < c->n; i++) {
        float ex = x - c->x[i], ez = z - c->z[i], d2 = ex * ex + ez * ez;
        if (d2 < b2) { b2 = d2; m = i; }
    }
    return m;
}

/* textura num ponto perto do canto e a distancia (metros, + para o lado da grama) ate a linha. m: o ponto dela mais perto da celula.
   va e vb: a textura das beiras de kx e ky ali (valem alem das pontas) */
static float canto_v(const Canto *c, int m, float x, float z, float va, float vb, float *dist)
{
    float b2 = 1e9f, v = va, side = 0.0f;
    int i, i1 = m + 7 < c->n - 1 ? m + 7 : c->n - 1;
    for (i = m > 7 ? m - 7 : 0; i < i1; i++) {
        float dx = c->x[i + 1] - c->x[i], dz = c->z[i + 1] - c->z[i], ex = x - c->x[i], ez = z - c->z[i], t, d2, sd = ex * dz - ez * dx;
        t = clampf((ex * dx + ez * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
        ex -= dx * t; ez -= dz * t;
        d2 = ex * ex + ez * ez;
        if (d2 >= b2) continue;
        b2 = d2; side = sd;
        if (i == 0 && t <= 0.0f) v = va;
        else if (i + 2 == c->n && t >= 1.0f) v = vb + c->volta;
        else v = c->v0 + c->rep * (c->l[i] + (c->l[i + 1] - c->l[i]) * t);
    }
    *dist = side > 0.0f ? -sqrtf(b2) : sqrtf(b2);          /* a textura cresce com a terra a direita */
    return v;
}

/* textura da beira na ponta do desvio, em frente ao tumulo: da direita da volta no fim da estrada e segue pela esquerda */
static float ponta_v(int k, float d, float s)
{
    float s0, s1, vr, vl, volta;
    road_span(k, &s0, &s1);
    vr = beira_v(k, 1.0f, s1); vl = beira_v(k, -1.0f, s1);
    volta = floorf(vl - vr + PI_F * BEIRA_M * road_ws(k, s1) * EDGE_REP + 0.5f);
    if (s <= s1) return d >= 0.0f ? beira_v(k, d, s) : beira_v(k, d, s) - volta;
    return vr + (vl - volta - vr) * atan2f((s - s1) / road_ws(k, s), d) / PI_F;
}

static void beiras_init(void)
{
    int r, v, l;
    float e, sa, sb;
    for (r = 0; r < N_ROADS; r++)
        for (l = 0; l < 2; l++) { beira[r][l].rep = l ? EDGE_REP : -EDGE_REP; beira[r][l].c = 0.0f; }
    for (v = 0; v < 4; v++)
        for (l = 0; l < 2; l++) {
            beira[N_ROADS + v][l].rep = floorf(praca_r(v) * 6.2831853f * EDGE_REP + 0.5f) / 6.2831853f;      /* voltas inteiras */
            beira[N_ROADS + v][l].c = 0.0f;
        }
    for (r = 0; r < N_ROADS; r++)
        for (l = 0; l < 2 && !RAMAL(r); l++) {
            float lado = l ? -1.0f : 1.0f;
            Canto *a = &cantos[r * 4 + l], *b = &cantos[r * 4 + 2 + l];
            canto_build(a, r, lado, 6.0f, 0.25f, N_ROADS + road_def[r].p0, l == 0);
            if (PONTA(r)) { beira[r][l].c += canto_fit(a, r, &sa); canto_fit(a, r, &sa); continue; }
            canto_build(b, r, lado, road_len(r) - 6.0f, -0.25f, N_ROADS + road_def[r].p1, l == 1);
            /* desloca a textura da estrada para casar com a primeira vila e estica um nada (menos de uma repeticao na estrada toda)
               para casar com a segunda */
            beira[r][l].c += canto_fit(a, r, &sa);
            e = canto_fit(b, r, &sb) / (sb - sa);
            beira[r][l].rep += e; beira[r][l].c -= sa * e;
            canto_fit(a, r, &sa); canto_fit(b, r, &sb);
        }
    for (r = 0; r < N_ROADS; r++) {
        if (RAMAL(r)) {                                      /* o ramal continua as beiras da estrada de onde sai */
            int pai = road_def[r].pai;
            for (l = 0; l < 2; l++) {
                beira[r][l].rep = beira[pai][l].rep;
                beira[r][l].c = beira[pai][l].c + road_def[r].fs * beira[pai][l].rep;
            }
            canto_build(&cantos[r * 4], r, -1.0f, 4.0f, 0.25f, pai, 0);
            beira[r][1].c += canto_fit(&cantos[r * 4], r, &sa);
        } else if (PONTA(r)) canto_fit(&cantos[r * 4 + 1], r, &sa);
        else continue;
        road_span(r, &e, &sb);                               /* e chega certa na volta da ponta */
        e = beira_v(r, -1.0f, sb) - beira_v(r, 1.0f, sb) + PI_F * BEIRA_M * road_ws(r, sb) * EDGE_REP;
        e = (floorf(e + 0.5f) - e) / (sb - sa);
        beira[r][1].rep += e; beira[r][1].c -= sa * e;
        canto_fit(&cantos[RAMAL(r) ? r * 4 : r * 4 + 1], r, &sa);
    }
}

/* o que o chao tem em cada vertice da grade: altura, luz, lampioes e cascalho */
typedef struct { int ci, cj, nl; V3 L[12]; unsigned char ok[CHUNK + 1][CHUNK + 1]; float l[CHUNK + 1][CHUNK + 1], nll[CHUNK + 1][CHUNK + 1], m[CHUNK + 1][CHUNK + 1]; } RoadBase;
static RoadBase rb;
static void rb_vert(int a, int b, CV *p)
{
    int xi = rb.ci * CHUNK + a, zi = rb.cj * CHUNK + b;
    p->x = (float)xi * W_CELL; p->z = (float)zi * W_CELL; p->y = grid_h(xi, zi);
    if (!rb.ok[a][b]) {
        rb.l[a][b] = vert_light(xi, zi) * (0.94f + 0.14f * hash2(xi, zi * 3 + 1));
        rb.m[a][b] = smooth(0.42f, 0.72f, fbm(p->x * 0.19f + 31.0f, p->z * 0.19f + 17.0f)) * 0.55f;
        rb.nll[a][b] = rb.nl ? lamp_ground(v3(p->x, p->y, p->z), rb.L, rb.nl) : 0.0f;
        rb.ok[a][b] = 1;
    }
    p->l = rb.l[a][b]; p->nl = rb.nll[a][b]; p->m = rb.m[a][b];
    p->d = p->s = 0.0f;
}

typedef struct { int k; float d[CHUNK + 1][CHUNK + 1], s[CHUNK + 1][CHUNK + 1], f[CHUNK + 1][CHUNK + 1]; } PrimGrid;
static const int cell_v[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };      /* em volta; triangulos (0 1 2) e (0 2 3) */
static Col road_c[2];

/* leito e beira de um poligono com a distancia (d) sempre positiva para fora; v = s * kv + v0 */
static void emit_dirt(const CV *p, int n, float kv, float v0, GEmit emit)
{
    CV u[12], w[12];
    float mn = 1e9f, mx = -1e9f;
    int i, m;
    for (i = 0; i < n; i++) { mn = fminf(mn, p[i].d); mx = fmaxf(mx, p[i].d); }
    if (mn < BED_CUT) {
        m = cut(p, n, CV_D, BED_CUT, -1.0f, u);
        if (m > 2) emit_poly(u, m, road_c, LIFT_BED, TX_DIRT, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, emit);
    }
    if (mx > EDGE_D0 && mn < EDGE_D1) {
        m = cut(p, n, CV_D, EDGE_D0, 1.0f, u);
        m = cut(u, m, CV_D, EDGE_D1, -1.0f, w);
        if (m > 2) emit_poly(w, m, road_c, LIFT_EDGE, TX_ESTRADA, EDGE_U0, EDGE_KU, EDGE_D0, kv, v0, emit);
    }
}

/* celula em que so uma estrada ou praca manda: a distancia e linear em cada triangulo. detail 0: so o leito, mais largo */
static void dirt_cell(const PrimGrid *g, int a, int b, int detail, GEmit emit)
{
    CV c[4];
    float s0 = -1e9f, s1 = 1e9f, mn = 1e9f, mx = -1e9f, smin = 1e9f, smax = -1e9f;
    int q, t, k = g->k, road = k < N_ROADS;
    for (q = 0; q < 4; q++) mn = fminf(mn, g->f[a + cell_v[q][0]][b + cell_v[q][1]]);
    if (mn > EDGE_D1) return;
    for (q = 0; q < 4; q++) {
        rb_vert(a + cell_v[q][0], b + cell_v[q][1], &c[q]);
        c[q].d = g->d[a + cell_v[q][0]][b + cell_v[q][1]]; c[q].s = g->s[a + cell_v[q][0]][b + cell_v[q][1]];
        smin = fminf(smin, c[q].s); smax = fmaxf(smax, c[q].s);
    }
    if (road) { road_span(k, &s0, &s1); if (!detail && PONTA(k)) s1 += 1.0f; }
    else if (smax - smin > PI_F) for (q = 0; q < 4; q++) if (c[q].s < 0.0f) c[q].s += 2.0f * PI_F;       /* a volta do angulo */
    if (road && smax - smin > 12.0f) return;
    for (q = 0; q < 4; q++) mx = fmaxf(mx, road ? fabsf(c[q].d) : c[q].d);
    if (mx <= EDGE_D0 && (!road || (smin >= s0 && smax <= s1))) { emit_poly(c, 4, road_c, LIFT_BED, TX_DIRT, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, emit); return; }
    for (t = 0; t < 2; t++) {
        CV p[12], u[12];
        int n = 3, l;
        p[0] = c[0]; p[1] = c[1 + t]; p[2] = c[2 + t];
        if (road && smin < s0) { n = cut(p, n, CV_S, s0, 1.0f, u); memcpy(p, u, sizeof(CV) * (size_t)n); }
        if (road && smax > s1 && n > 2) { n = cut(p, n, CV_S, s1, -1.0f, u); memcpy(p, u, sizeof(CV) * (size_t)n); }
        if (n < 3) continue;
        if (!detail) {
            n = cut(p, n, CV_D, 2.2f, -1.0f, u); if (n < 3) continue;
            if (road) { CV w[12]; n = cut(u, n, CV_D, -2.2f, 1.0f, w); memcpy(u, w, sizeof(CV) * (size_t)n); if (n < 3) continue; }
            emit_poly(u, n, road_c, LIFT_BED, TX_DIRT, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, emit);
            continue;
        }
        if (!road) { emit_dirt(p, n, beira[k][0].rep, beira[k][0].c, emit); continue; }
        {   /* leito inteiro e depois as duas beiras */
            CV w[12];
            int m = cut(p, n, CV_D, BED_CUT, -1.0f, u);
            if (m > 2) m = cut(u, m, CV_D, -BED_CUT, 1.0f, w);
            if (m > 2) emit_poly(w, m, road_c, LIFT_BED, TX_DIRT, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, emit);
        }
        for (l = 0; l < 2; l++) {
            CV w[12];
            float sg = l ? -1.0f : 1.0f;
            int m = cut(p, n, CV_D, sg * EDGE_D0, sg, u);
            if (m > 2) m = cut(u, m, CV_D, sg * EDGE_D1, -sg, w);
            if (m > 2) emit_poly(w, m, road_c, LIFT_EDGE, TX_ESTRADA, EDGE_U0, sg * EDGE_KU, sg * EDGE_D0, beira[k][l].rep, beira[k][l].c, emit);
        }
    }
}

/* a malha de um pedaco e montada em duas passadas seguidas (contar e guardar): a segunda aproveita as medidas da primeira */
#define UNI_MAX 24
static int road_again, n_uni, road_ci = -1, road_cj;      /* road_ci, road_cj: o pedaco medido por ultimo, completo */
static struct { float d[UNI_N + 1][UNI_N + 1], s[UNI_N + 1][UNI_N + 1]; } uni_mem[UNI_MAX];

/* celula em que duas se encontram: a uniao e medida em pedacos menores, com as distancias de cada uma interpoladas nos triangulos do
   terreno (como nas celulas vizinhas). gb = NULL: so a estrada ga, na ponta dela */
static void union_cell(const PrimGrid *ga, const PrimGrid *gb, int a, int b, GEmit emit)
{
    CV c[4], g[UNI_N + 1][UNI_N + 1];
    float mn = 1e9f, mx = -1e9f, da_[4], sa_[4], db_[4], sb_[4], th0 = 0.0f;
    int i, j, q, ka, kb, mem = n_uni++, pronto = road_again && mem < UNI_MAX, m = -1, mc = -1;
    if (gb && ga->k > gb->k) { const PrimGrid *t = ga; ga = gb; gb = t; }
    ka = ga->k; kb = gb ? gb->k : -1;
    for (q = 0; q < 4; q++) {
        int u = a + cell_v[q][0], v = b + cell_v[q][1];
        rb_vert(u, v, &c[q]);
        da_[q] = ga->d[u][v]; sa_[q] = ga->s[u][v];
        db_[q] = gb ? gb->d[u][v] : 99.0f; sb_[q] = gb ? gb->s[u][v] : 0.0f;
    }
    if (kb >= N_ROADS && !pronto) {              /* a volta do angulo, a partir do meio da celula */
        praca_d(kb - N_ROADS, 0.5f * (c[0].x + c[2].x), 0.5f * (c[0].z + c[2].z), &th0);
        for (q = 0; q < 4; q++) { if (sb_[q] - th0 > PI_F) sb_[q] -= 2.0f * PI_F; else if (th0 - sb_[q] > PI_F) sb_[q] += 2.0f * PI_F; }
    }
    for (i = 0; i <= UNI_N; i++)
        for (j = 0; j <= UNI_N; j++) {
            /* a borda passa 2,5 cm para cima da celula vizinha: sem frestas onde o lado dela nao tem vertices */
            float u = (float)i / UNI_N + (i == 0 ? -0.0125f : i == UNI_N ? 0.0125f : 0.0f), v = (float)j / UNI_N + (j == 0 ? -0.0125f : j == UNI_N ? 0.0125f : 0.0f);
            int q1 = i >= j ? 3 : 1;
            const float *p0 = (const float *)&c[0], *p1 = (const float *)&c[q1], *p2 = (const float *)&c[2];
            float w1 = i >= j ? u - v : v - u, w2 = i >= j ? v : u, w0 = 1.0f - w1 - w2, da, sa, db, sb, fa, fb = 99.0f, va, vb = 0.0f, k, t;
            float *o = (float *)&g[i][j];
            for (q = 0; q < 8; q++) o[q] = p0[q] * w0 + p1[q] * w1 + p2[q] * w2;
            if (pronto) {
                g[i][j].d = uni_mem[mem].d[i][j]; g[i][j].s = uni_mem[mem].s[i][j];
                mn = fminf(mn, g[i][j].d); mx = fmaxf(mx, g[i][j].d);
                continue;
            }
            da = da_[0] * w0 + da_[q1] * w1 + da_[2] * w2; sa = sa_[0] * w0 + sa_[q1] * w1 + sa_[2] * w2;
            db = db_[0] * w0 + db_[q1] * w1 + db_[2] * w2; sb = sb_[0] * w0 + sb_[q1] * w1 + sb_[2] * w2;
            fa = prim_f(ka, da, sa); va = kb < 0 ? ponta_v(ka, da, sa) : beira_v(ka, da, sa);
            if (kb >= 0) { fb = prim_f(kb, db, sb); vb = beira_v(kb, db, sb); }
            k = kb < 0 ? 0.0f : uni_k(ka, da, kb, db);
            t = k > 0.0f ? clampf(0.5f + 0.5f * (fb - fa) / k, 0.0f, 1.0f) : fa <= fb ? 1.0f : 0.0f;
            if (kb >= 0 && kb < N_ROADS && road_def[kb].pai == ka && da < 0.0f) t = 1.0f;    /* do outro lado da estrada o ramal nao conta: ele nasce em cima dela */
            g[i][j].d = fb + (fa - fb) * t - k * t * (1.0f - t);
            g[i][j].s = t >= 0.5f ? va : vb;
            if (k > 0.0f && g[i][j].d > EDGE_D0 - 0.8f && g[i][j].d < EDGE_D1 + 0.8f) {
                int ic = kb < N_ROADS ? kb * 4 : ka * 4 + (road_def[ka].p0 != kb - N_ROADS ? 2 : 0) + (da < 0.0f);
                const Canto *cn = &cantos[ic];
                float r, w = lerpf(kb < N_ROADS ? road_ws(kb, sb) : 1.0f, road_ws(ka, sa), t);
                if (ic != mc) { mc = ic; m = canto_perto(cn, 0.5f * (c[0].x + c[2].x), 0.5f * (c[0].z + c[2].z)); }
                g[i][j].s = cn->kx == ka ? canto_v(cn, m, g[i][j].x, g[i][j].z, va, vb, &r) : canto_v(cn, m, g[i][j].x, g[i][j].z, vb, va, &r);
                /* na curva a beira tem a mesma largura: mede a partir da linha do canto */
                g[i][j].d = lerpf(g[i][j].d, BEIRA_M + r / w, smooth(0.0f, 0.5f, 1.0f - fabsf(fa - fb) / k));
            }
            if (mem < UNI_MAX) { uni_mem[mem].d[i][j] = g[i][j].d; uni_mem[mem].s[i][j] = g[i][j].s; }
            mn = fminf(mn, g[i][j].d); mx = fmaxf(mx, g[i][j].d);
        }
    if (mn >= EDGE_D1) return;
    if (mx <= EDGE_D0) { emit_poly(c, 4, road_c, LIFT_BED, TX_DIRT, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, emit); return; }
    for (i = 0; i < UNI_N; i++)
        for (j = 0; j < UNI_N; j++) {
            CV p[4];
            p[0] = g[i][j]; p[1] = g[i][j + 1]; p[2] = g[i + 1][j + 1]; p[3] = g[i + 1][j];
            if (i != j) { emit_dirt(p, 4, 1.0f, 0.0f, emit); continue; }
            emit_dirt(p, 3, 1.0f, 0.0f, emit);             /* em cima da dobra do terreno */
            p[1] = p[2]; p[2] = p[3]; emit_dirt(p, 3, 1.0f, 0.0f, emit);
        }
}

/* estradas e o chao das pracas em cima do pedaco (ci, cj); detail 0: so o leito, mais largo (de longe, sem a malha da VU1).
   parte -1: tudo; 0 e 1: as medidas e metade das celulas cada; 2: os sulcos. Devolve quantas estradas e pracas passam ali */
static int chunk_roads(int ci, int cj, int detail, GEmit emit, int parte)
{
    static PrimGrid pg[6];
    static int np;
    float x0 = (float)(ci * CHUNK) * W_CELL, z0 = (float)(cj * CHUNK) * W_CELL, x1 = x0 + CHUNK * W_CELL, z1 = z0 + CHUNK * W_CELL;
    int i, j, k, a, b, q, t;
    int mede = !road_again && parte <= 0;
    if (parte <= 0) n_uni = 0;
    if (mede) { np = 0; road_ci = detail ? ci : -1; road_cj = cj; }
    for (k = 0; k < N_PRIM && np < 6 && mede; k++) {
        PrimGrid *g = &pg[np];
        if (k < N_ROADS) { if (!road_in_cell(k, x0, z0, x1, z1)) continue; }
        else {
            const float *v = vilas[k - N_ROADS];
            float r = praca_r(k - N_ROADS) + 5.0f;
            if (v[0] + r < x0 || v[0] - r > x1 || v[1] + r < z0 || v[1] - r > z1) continue;
        }
        g->k = k; np++;
        {
            int tr = -1, tr0 = -1, perto;                /* trecho da estrada: o do ponto anterior e o do comeco da fileira */
            for (a = 0; a <= CHUNK; a++)
                for (b = 0, tr = tr0; b <= CHUNK; b++) {
                    float x = x0 + (float)a * W_CELL, z = z0 + (float)b * W_CELL, *d = &g->d[a][b], *s = &g->s[a][b];
                    if (k >= N_ROADS) perto = prim_eval(k, x, z, d, s);
                    else if ((perto = road_coords_from(k, &tr, x, z, d, s)) != 0) *d /= road_ws(k, *s);
                    if (b == 0) tr0 = tr;
                    if (perto) g->f[a][b] = prim_f(k, *d, *s); else { *d = g->f[a][b] = 99.0f; *s = 0.0f; }
                }
        }
    }
    if (!np) return 0;
    if (mede) {
        rb.ci = ci; rb.cj = cj; memset(rb.ok, 0, sizeof(rb.ok));
        rb.nl = chunk_lamps(ci, cj, rb.L, 12);
    }
    road_c[0] = ROAD_BASE; road_c[1] = ROAD_GRAVEL;
    for (k = parte < 1 ? 0 : parte == 1 ? CHUNK * CHUNK / 2 : CHUNK * CHUNK; k < (parte ? CHUNK * CHUNK : CHUNK * CHUNK / 2); k++) {
        int near[6], nn = 0, manda = -1;
        float mn[6];
        a = cell_ord[k] / CHUNK; b = cell_ord[k] % CHUNK;
        for (i = 0; i < np; i++) {
            float m = 1e9f;
            for (q = 0; q < 4; q++) m = fminf(m, pg[i].f[a + cell_v[q][0]][b + cell_v[q][1]]);
            if (m > EDGE_D1 + UNI_K + 0.1f) continue;
            for (j = nn++; j > 0 && mn[j - 1] > m; j--) { mn[j] = mn[j - 1]; near[j] = near[j - 1]; }      /* a mais perto primeiro */
            mn[j] = m; near[j] = i;
        }
        if (!detail) { for (i = 0; i < nn; i++) dirt_cell(&pg[near[i]], a, b, 0, emit); continue; }
        for (i = 0; i < nn && manda < 0; i++) {              /* uma so vale na celula inteira? */
            const PrimGrid *g = &pg[near[i]];
            int ok = 1;
            if (g->k < N_ROADS && RAMAL(g->k) && nn > 1) for (q = 0; q < 4; q++) if (g->s[a + cell_v[q][0]][b + cell_v[q][1]] < 0.0f) ok = 0;     /* ainda nao comecou ali */
            for (j = 0; j < nn && ok; j++) {
                const PrimGrid *o = &pg[near[j]];
                if (j == i) continue;
                for (q = 0; q < 4; q++) {
                    int u = a + cell_v[q][0], w = b + cell_v[q][1];
                    float kk = g->k < o->k ? uni_k(g->k, g->d[u][w], o->k, o->d[u][w]) : uni_k(o->k, o->d[u][w], g->k, g->d[u][w]);
                    if (g->f[u][w] + kk - 0.02f > o->f[u][w]) ok = 0;
                }
            }
            if (ok) manda = near[i];
        }
        if (manda >= 0) {
            const PrimGrid *g = &pg[manda];
            int ponta = 0;
            if (g->k < N_ROADS && PONTA(g->k)) { float s0, s1; road_span(g->k, &s0, &s1); for (q = 0; q < 4; q++) if (g->s[a + cell_v[q][0]][b + cell_v[q][1]] > s1) ponta = 1; }
            if (ponta) union_cell(g, NULL, a, b, emit); else dirt_cell(g, a, b, 1, emit);
        }
        else if (nn > 1) union_cell(&pg[near[0]], &pg[near[1]], a, b, emit);
    }
    if (!detail || parte == 0 || parte == 1) return np;
    /* sulcos das rodas, cada estrada com os seus: os do desvio nascem em cima dos da estrada e vao se separando */
    for (i = 0; i < np; i++) {
        const PrimGrid *g = &pg[i];
        Col rut[2];
        float s0, s1, vo, lift;
        if (g->k >= N_ROADS) break;
        if (g->k == 6 || g->k == 7) continue;                /* trilhas de pe: sem sulcos de roda */
        vo = RAMAL(g->k) ? road_def[g->k].fs * RUT_REP : 0.0f; lift = LIFT_RUT + (RAMAL(g->k) ? 0.005f : 0.0f);
        rut[0] = colscale(road_c[0], 0.94f); rut[1] = colscale(road_c[1], 0.94f);
        road_span(g->k, &s0, &s1);
        if (g->k == 3) s1 += 0.95f;                          /* ate debaixo das pedras do tumulo */
        else if (PONTA(g->k)) s1 -= 2.0f;
        for (k = 0; k < CHUNK * CHUNK; k++) {
            a = cell_ord[k] / CHUNK; b = cell_ord[k] % CHUNK;
            for (t = 0; t < 2; t++) {
                CV p[3];
                float dmin = 1e9f, dmax = -1e9f, smin = 1e9f, smax = -1e9f;
                static const int tq[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
                for (q = 0; q < 3; q++) {
                    int u = a + cell_v[tq[t][q]][0], w = b + cell_v[tq[t][q]][1];
                    dmin = fminf(dmin, g->d[u][w]); dmax = fmaxf(dmax, g->d[u][w]);
                    smin = fminf(smin, g->s[u][w]); smax = fmaxf(smax, g->s[u][w]);
                }
                if (dmax > 50.0f || dmin > 1.12f || dmax < -1.12f || smax < s0 || smin > s1 || smax - smin > 12.0f) continue;
                for (q = 0; q < 3; q++) {
                    int u = a + cell_v[tq[t][q]][0], w = b + cell_v[tq[t][q]][1];
                    rb_vert(u, w, &p[q]);
                    p[q].d = g->d[u][w]; p[q].s = g->s[u][w];
                }
                for (j = 0; j < 2; j++) {
                    CV u[12], v[12];
                    int n;
                    if (dmin >= ruts[j].d1 || dmax <= ruts[j].d0) continue;
                    n = cut(p, 3, CV_D, ruts[j].d0, 1.0f, u);
                    n = cut(u, n, CV_D, ruts[j].d1, -1.0f, v);
                    if (smin < s0) { n = cut(v, n, CV_S, s0, 1.0f, u); memcpy(v, u, sizeof(CV) * (size_t)n); }
                    if (smax > s1) { n = cut(v, n, CV_S, s1, -1.0f, u); memcpy(v, u, sizeof(CV) * (size_t)n); }
                    if (n > 2) emit_poly(v, n, rut, lift, TX_ESTRADA, ruts[j].u0, (ruts[j].u1 - ruts[j].u0) / (ruts[j].d1 - ruts[j].d0), ruts[j].d0,
                                         RUT_REP, ruts[j].voff + vo, emit);
                }
            }
        }
    }
    return np;
}

/* calcamento da praca: fileiras de pedras em volta do poco (a terra debaixo dele vem de chunk_roads). O chao das vilas e plano.
   Vai em fatias, do poco para fora: cada lote da VU1 fica um pedaco compacto da praca, e so os que encostam na camera passam pelo EE */
#define PAV_MAX   40                     /* pedras na maior fileira */
#define PAV_FATIAS 8
static void chunk_plaza(int ci, int cj, int detail, GEmit emit)
{
    static GVert w[PAV_MAX + 1][2];      /* cada quina da fileira uma vez so: 0 dentro, 1 fora */
    float x0 = (float)(ci * CHUNK) * W_CELL, z0 = (float)(cj * CHUNK) * W_CELL, x1 = x0 + CHUNK * W_CELL, z1 = z0 + CHUNK * W_CELL;
    int v, k, o, nl = -1, fat, anel;
    V3 L[12];
    if (!detail) return;
    for (v = 0; v < 4; v++) {
        float vx = vilas[v][0], vz = vilas[v][1], rp = praca_r(v) - 2.5f;
        int nr = (int)((rp - 1.7f) / 0.5f);
        if (vx + rp < x0 || vx - rp > x1 || vz + rp < z0 || vz - rp > z1) continue;
        if (nl < 0 && emit != emit_count) nl = chunk_lamps(ci, cj, L, 12);
        for (fat = 0; fat < PAV_FATIAS; fat++) for (anel = 0; anel < nr; anel++) {
            int N = 14 + anel * 2, k1 = N * (fat + 1) / PAV_FATIAS, pronta = -1;
            float ra = 1.7f + 0.5f * (float)anel, rep = floorf((ra + 0.25f) * 6.2832f / 1.78f + 0.5f), v0 = hash2(anel + 4, v);
            if (rep < 1.0f) rep = 1.0f;
            for (k = N * fat / PAV_FATIAS; k < k1; k++) {
                GVert f[4];
                float am = ((float)k + 0.5f) * 6.2831853f / (float)N, cx = vx + sinf(am) * (ra + 0.25f), cz = vz + cosf(am) * (ra + 0.25f);
                int e;
                if (cx < x0 || cx >= x1 || cz < z0 || cz >= z1) continue;                 /* cada face fica num pedaco so */
                if (emit == emit_count) { emit(f, 4, TX_ESTRADA); continue; }             /* so contando: tanto faz onde fica */
                for (e = pronta == k ? k + 1 : k; e <= k + 1; e++) {
                    float an = (float)e * 6.2831853f / (float)N, sn = sinf(an), cs = cosf(an);
                    float tom = tex_road_gain * 1.02f * (0.90f + 0.22f * hash2(anel * 31 + v, e == N ? 0 : e));
                    for (o = 0; o < 2; o++) {
                        GVert *p = &w[e][o];
                        float r = ra + 0.5f * (float)o;
                        p->x = vx + sn * r; p->z = vz + cs * r; p->y = 5.052f;
                        p->r = p->g = p->b = tom * (0.90f + 0.18f * vnoise(p->x * 0.9f, p->z * 0.9f)) *
                                             clampf(grid_col((int)(p->x / W_CELL + 0.5f), (int)(p->z / W_CELL + 0.5f)).g / 104.0f, 0.62f, 1.0f);
                        p->u = o ? TXU(126.5f) : TXU(93.5f);
                        p->v = (float)e * rep / (float)N + v0;
                        p->nl = nl > 0 ? lamp_ground(v3(p->x, p->y, p->z), L, nl) : 0.0f;
                    }
                }
                pronta = k + 1;
                f[0] = w[k][0]; f[1] = w[k][1]; f[2] = w[k + 1][1]; f[3] = w[k + 1][0];
                emit(f, 4, TX_ESTRADA);
            }
        }
    }
}

/* terra pisada em volta das fogueiras dos acampamentos: escura de fuligem perto do fogo, com a beira de capim das estradas por fora */
#define CAMP_N 16
static void chunk_camp(int ci, int cj, int detail, GEmit emit)
{
    static const float raio[4] = { 0.30f, 0.92f, 1.62f, 2.75f }, tom[4] = { 0.40f, 0.62f, 1.0f, 1.0f };
    float x0 = (float)(ci * CHUNK) * W_CELL, z0 = (float)(cj * CHUNK) * W_CELL, x1 = x0 + CHUNK * W_CELL, z1 = z0 + CHUNK * W_CELL;
    int c, k, r, o;
    for (c = 0; c < N_CAMPS && detail; c++) {
        float cx = camps[c][0], cz = camps[c][1], y = ground_height(cx, cz), l;
        if (cx + 3.2f < x0 || cx - 3.2f > x1 || cz + 3.2f < z0 || cz - 3.2f > z1) continue;
        l = vert_light((int)(cx / W_CELL + 0.5f), (int)(cz / W_CELL + 0.5f));
        for (k = 0; k < CAMP_N; k++)
            for (r = 0; r < 3; r++) {
                static const unsigned char q[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };       /* anel de dentro ou de fora, angulo */
                float am = ((float)k + 0.5f) * 6.2831853f / CAMP_N, mx = cx + sinf(am) * raio[r], mz = cz + cosf(am) * raio[r];
                GVert f[4];
                if (mx < x0 || mx >= x1 || mz < z0 || mz >= z1) continue;                 /* cada face fica num pedaco so */
                for (o = 0; o < 4; o++) {
                    int e = r + q[o][0], a = (k + q[o][1]) % CAMP_N;
                    float an = (float)a * 6.2831853f / CAMP_N, n = hash2(a * 13 + c, 71 + e), rr = raio[e] * (0.90f + 0.20f * n) + (e != 2 ? 0.0f : r == 1 ? 0.22f : -0.10f);      /* o leito entra debaixo da beira, que comeca recortada */
                    float t = tom[e] * (0.88f + 0.2f * hash2(a * 7 + c, 5 + e)) * l;
                    f[o].x = cx + sinf(an) * rr; f[o].z = cz + cosf(an) * rr; f[o].y = y + (r == 2 ? LIFT_EDGE : LIFT_BED);
                    f[o].r = ROAD_BASE.r * t; f[o].g = ROAD_BASE.g * t; f[o].b = ROAD_BASE.b * t; f[o].nl = 0.0f;
                    if (r < 2) { f[o].u = f[o].x * T_UV * 1.6f; f[o].v = f[o].z * T_UV * 1.6f; }
                    else { f[o].u = q[o][0] ? EDGE_U0 + TXU(53.0f) : EDGE_U0; f[o].v = (float)(k + q[o][1]) * 5.0f / CAMP_N; }
                }
                emit(f, 4, r < 2 ? TX_DIRT : TX_ESTRADA);
            }
    }
}

static int trigo_cell(int i, int j) { return trigo(((float)i + 0.5f) * W_CELL, ((float)j + 0.5f) * W_CELL) > 0.4f; }

/* o que cada celula do pedaco tem: textura, de que lado ela e projetada em cada triangulo, trigo. Medido na passada que conta, vale na outra */
static struct { int ci, cj, vale; short tex[CHUNK * CHUNK]; signed char st[CHUNK * CHUNK][2], trigo[CHUNK * CHUNK]; } cel;
static void trigo_lugar(int ci, int cj)
{
    float cx = ((float)ci + 0.5f) * CHUNK * W_CELL, cz = ((float)cj + 0.5f) * CHUNK * W_CELL, w;
    tg_sem = 0;
    if (!trigo_perto(cx, cz)) return;
    if (road_dist(cx, cz) > 11.4f + 4.8f) tg_sem |= 1;
    if (mapa_rio(cx, cz, &w) >= 99.0f) tg_sem |= 2;      /* a mais de 40 m do meio dele, que tem 12 no maximo de meia largura */
}
static void cells_mede(int ci, int cj)
{
    float h[CHUNK + 1][CHUNK + 1];
    int a, b, k, t;
    for (a = 0; a <= CHUNK; a++) for (b = 0; b <= CHUNK; b++) h[a][b] = grid_h(ci * CHUNK + a, cj * CHUNK + b);
    trigo_lugar(ci, cj);
    for (k = 0; k < CHUNK * CHUNK; k++) {
        int ca = cell_ord[k] / CHUNK, cb = cell_ord[k] % CHUNK, x0 = ci * CHUNK + ca, z0 = cj * CHUNK + cb, tex = grid_cell_tex(x0, z0);
        V3 f[4];
        for (t = 0; t < 4; t++) {
            int u = ca + (t == 1 || t == 2), v = cb + (t >= 2);
            f[t] = v3((float)(ci * CHUNK + u) * W_CELL, h[u][v], (float)(cj * CHUNK + v) * W_CELL);
        }
        cel.tex[k] = (short)(tex == VT_LISO ? TX_GRASS : tex);
        for (t = 0; t < 2; t++) {          /* encosta: textura projetada de lado, no plano vertical mais de frente para o triangulo */
            V3 n = v3norm(v3cross(v3(f[1 + t].x - f[0].x, f[1 + t].y - f[0].y, f[1 + t].z - f[0].z), v3(f[2 + t].x - f[0].x, f[2 + t].y - f[0].y, f[2 + t].z - f[0].z)));
            cel.st[k][t] = (signed char)encosta_eixo(n.x, n.y, n.z);
        }
        cel.trigo[k] = (signed char)trigo_cell(x0, z0);
    }
    tg_sem = 0;
    cel.ci = ci; cel.cj = cj; cel.vale = 1;
}

/* as celulas do proprio terreno */
static void chunk_cells(int ci, int cj, GEmit emit)
{
    V3 L[12];
    static GVert gv[CHUNK + 1][CHUNK + 1];
    static float tv[CHUNK + 1][CHUNK + 1];
    int nl, k, t, q, a, b;
    if (emit == emit_count || !cel.vale || cel.ci != ci || cel.cj != cj) cells_mede(ci, cj);
    if (emit == emit_count) {
        for (k = 0; k < CHUNK * CHUNK; k++) {
            if (cel.st[k][0] == cel.st[k][1]) emit(gv[0], 4, cel.tex[k]); else { emit(gv[0], 3, cel.tex[k]); emit(gv[0], 3, cel.tex[k]); }
            if (cel.trigo[k]) emit(gv[0], 4, TX_GRASS);
        }
        return;
    }
    nl = chunk_lamps(ci, cj, L, 12);
    for (a = 0; a <= CHUNK; a++)            /* cada canto uma vez (antes eram 4 leituras por celula) */
        for (b = 0; b <= CHUNK; b++) {
            int xi = ci * CHUNK + a, zi = cj * CHUNK + b;
            Col c = grid_col(xi, zi);
            GVert *g = &gv[a][b];
            g->x = (float)xi * W_CELL; g->z = (float)zi * W_CELL; g->y = grid_h(xi, zi);
            g->r = c.r; g->g = c.g; g->b = c.b;
            g->u = g->x * T_UV; g->v = g->z * T_UV;
            g->nl = nl ? lamp_ground(v3(g->x, g->y, g->z), L, nl) : 0.0f;
            tv[a][b] = -1.0f;
        }
    trigo_lugar(ci, cj);
    for (k = 0; k < CHUNK * CHUNK; k++) {
        int ca = cell_ord[k] / CHUNK, cb = cell_ord[k] % CHUNK, tex = cel.tex[k];
        const signed char *st = cel.st[k];
        GVert f[4];
        float k_uv = tex == TX_ROCK || tex == TX_SNOW ? T_ROCHA : T_UV;
        f[0] = gv[ca][cb]; f[1] = gv[ca + 1][cb]; f[2] = gv[ca + 1][cb + 1]; f[3] = gv[ca][cb + 1];
        for (t = 0; t < 2; t++) {
            GVert w[4];
            int junto = st[0] == st[1], nv = junto ? 4 : 3;
            for (q = 0; q < nv; q++) {
                w[q] = f[junto ? q : q ? q + t : 0];
                w[q].u = (st[t] ? encosta_u(st[t], w[q].x, w[q].z) : w[q].x) * k_uv; w[q].v = (st[t] ? -w[q].y * T_ALTO : w[q].z) * k_uv;
            }
            emit(w, nv, tex);
            if (junto) break;
        }
        if (cel.trigo[k]) {          /* de cima e de longe o trigal e um lencol de espigas, que desce ate o chao nas beiras; os pes de trigo furam ele */
            for (q = 0; q < 4; q++) {
                float *tq = &tv[ca + (q == 1 || q == 2)][cb + (q >= 2)], w, k;
                if (*tq < 0.0f) *tq = trigo(f[q].x, f[q].z);
                w = smooth(0.35f, 0.65f, *tq); k = 0.86f + 0.26f * vnoise(f[q].x * 0.7f, f[q].z * 0.7f);
                f[q].y += 0.03f + 0.66f * w;
                w *= w;
                f[q].r = lerpf(118.0f, fminf(f[q].r * 1.16f * k, 255.0f), w); f[q].g = lerpf(76.0f, fminf(f[q].g * 1.16f * k, 255.0f), w); f[q].b = lerpf(30.0f, fminf(f[q].b * 1.12f * k, 255.0f), w);      /* a descida da beira tem a cor das hastes */
                f[q].u = f[q].x * 0.9f; f[q].v = f[q].z * 0.9f;
            }
            emit(f, 4, TX_GRASS);
        }
    }
    tg_sem = 0;
}

/* pedacos de terreno para a VU1 em streaming (~16 KB cada, mais as estradas): os que aparecem (a vista acaba em 50 m) ficam na
   memoria. Com ela apertada so ficam os de perto, e os de longe vao pelo EE, que levava uns 7 ms por quadro com eles */
#define CH_FAR_R   68.0f
#define CH_NEAR_R  30.0f
#define CH_KEEP    12.0f      /* folga para soltar (nao montar e soltar na divisa) */
#define PRE_MAX    6000
static unsigned char pre_face[PRE_MAX];                 /* as faces da primeira passada: textura (0x80 = quadrilatero) */
static int pre_n, pre_ci = -1, pre_cj;
static int ch_fail_pending;   /* um pedaco de terreno nao coube: encolhe o raio um pouco no proximo quadro */
#ifdef HOST_BUILD
/* medicao do TER no simulador (TERSTAT=1): separa varredura/desenho, montagem de malha e janela */
static long ter_frames, ter_vu, ter_near, ter_miss;
static float ter_perto = 999.0f, ter_borda = 999.0f;      /* o pedaco sem malha e o terreno por medir que chegaram mais perto da camera */
static double ter_build_ms, ter_ensure_ms, ter_build_max, ter_ensure_max;
static double ter_now(void) { struct timespec t_; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t_); return (double)t_.tv_sec * 1e3 + (double)t_.tv_nsec * 1e-6; }
#endif
static void emit_count(const GVert *q, int n, int tex)
{
    int kind = vu1_tex_static(tex);
    (void)q;
    if (n == 4 && kind) { if (pre_n < PRE_MAX) pre_face[pre_n++] = (unsigned char)(0x80 | kind); }
    else for (n -= 2; n > 0; n--) if (pre_n < PRE_MAX) pre_face[pre_n++] = (unsigned char)kind;
}
static float mesh_lamp;                /* a maior luz de lampiao na malha que esta sendo montada */
static void emit_mesh(const GVert *q, int n, int tex)
{
    static const unsigned char two[6] = { 0, 1, 2, 0, 2, 3 };
    int k, nv = n == 4 && !vu1_tex_static(tex) ? 6 : n;
    float mu = q[0].u, mv = q[0].v;
    for (k = 1; k < n; k++) { mu = fminf(mu, q[k].u); mv = fminf(mv, q[k].v); }
    mu = floorf(mu); mv = floorf(mv);                       /* a textura repete: numeros pequenos para o GS */
    for (k = 0; k < nv; k++) {
        const GVert *v = &q[nv == 6 ? two[k] : k];
        vu1_mesh_vertex_lamp(v->x, v->y, v->z, v->r, v->g, v->b, v->u - mu, v->v - mv, tex, v->nl);
        if (v->nl > mesh_lamp) mesh_lamp = v->nl;
    }
}
/* uma passada so conta as faces e a outra faz os vertices. Num pedaco com estradas, ou com muitas faces, vai um passo por tarefa: PC_CONTA o
   chao, PC_ESTR as estradas (em tres), PC_ABRE a malha e o chao, PC_MALHA as estradas de novo (em tres), PC_FIM o calcamento e o resto.
   Devolve a malha; -1 com pre_ci >= 0 = falta alguma parte; -1 sem isso = nao coube */
enum { PC_CONTA, PC_ESTR, PC_ABRE = PC_ESTR + 3, PC_MALHA, PC_FIM = PC_MALHA + 3 };
static int pre_passo, pre_id, pre_np, pre_tudo;
static int build_chunk(int i, int j)
{
    int m, k;
    if (!vu1_ready()) return -1;
    if (pre_ci != i || pre_cj != j) { pre_ci = i; pre_cj = j; pre_passo = PC_CONTA; pre_n = pre_tudo = 0; }
    /* no meio dos passos outra malha usou o montador, ou o chao de outro pedaco foi medido: volta e desta vez vai direto ate o fim */
    else if (pre_passo > PC_ESTR && pre_np && (road_ci != i || road_cj != j)) { pre_passo = PC_CONTA; pre_n = 0; pre_tudo = 1; }
    else if (pre_passo > PC_ABRE && vu1_build_id() != pre_id) { pre_passo = PC_ABRE; pre_tudo = 1; }
    for (;;) {
        int p = pre_passo++;
        if (p == PC_CONTA) {
            chunk_cells(i, j, emit_count);
            pre_np = 0;
        } else if (p < PC_ABRE) {
            k = chunk_roads(i, j, 1, emit_count, p - PC_ESTR);
            if (p == PC_ESTR) pre_np = k;
            if (!pre_np || p == PC_ABRE - 1) { chunk_plaza(i, j, 1, emit_count); chunk_camp(i, j, 1, emit_count); pre_passo = PC_ABRE; }
            if (!pre_np && pre_n <= 140) continue;
        } else if (p == PC_ABRE) {
            float mn = 1e9f, mx = -1e9f;                         /* passos de 1/256 m a partir do meio do pedaco: +-128 m de altura bastam */
            if (!vu1_mesh_begin2(pre_n * 2 + 2)) { pre_ci = -1; return -1; }
            for (k = 0; k <= CHUNK; k += 2) for (m = 0; m <= CHUNK; m += 2) { float h = grid_h(i * CHUNK + k, j * CHUNK + m); mn = fminf(mn, h); mx = fmaxf(mx, h); }
            vu1_mesh_compact(((float)i + 0.5f) * CHUNK * W_CELL, floorf((mn + mx) * 0.5f), ((float)j + 0.5f) * CHUNK * W_CELL, 1.0f / 256.0f);
            vu1_mesh_density(128.0f * T_UV, 128.0f * T_ROCHA);
            for (k = 0; k < pre_n; k++) if (pre_face[k] & 0x80) vu1_mesh_quad(pre_face[k] & 0x7f); else vu1_mesh_tri(pre_face[k]);
            if (!vu1_mesh_layout()) { pre_ci = -1; return -1; }
            pre_id = vu1_build_id();
            mesh_lamp = 0.0f;
            chunk_cells(i, j, emit_mesh);
            if (!pre_np) { pre_passo = PC_FIM; continue; }
        } else if (p < PC_FIM) {
            road_again = 1;                                      /* vale o que a primeira passada mediu */
            chunk_roads(i, j, 1, emit_mesh, p - PC_MALHA);
            road_again = 0;
        } else {
            chunk_plaza(i, j, 1, emit_mesh); chunk_camp(i, j, 1, emit_mesh);
            pre_ci = -1;
            return vu1_mesh_end();
        }
        if (!pre_tudo && (p != PC_CONTA || pre_n > 140)) return -1;
    }
}
/* ---------- agua ----------
   Perto (uns 40 m) sao quadrados de 4 m presos no mundo; dali ate o horizonte, setores de um circulo em volta da camera, que so aparecem
   onde o terreno fica por baixo. Tudo pela VU1 em modo imediato: a cor de cada vertice junta a do fundo (rasa ou funda) com a do ceu
   refletido, conforme a camera olha mais de lado. Por cima, so perto, as nuvens espelhadas */
static Col water_col(float fundo, float z)
{
    float mar = smooth(800.0f, 900.0f, z);               /* rio e lago: agua escura e transparente, com o fundo pardo aparecendo na beira */
    Col a = colmix(col(118, 104, 74), col(136, 142, 104), mar), b = colmix(col(58, 68, 50), col(74, 116, 106), mar), c = colmix(col(30, 50, 54), col(30, 78, 104), mar);
    if (fundo < 0.9f) return colmix(a, b, smooth(0.02f, 0.75f, fundo));
    return colmix(b, c, smooth(0.9f, 3.4f, fundo));
}
static int water_cell(int i, int j)   /* quadrado 2 x 2 celulas com agua */
{
    float m = grid_h(i, j);
    if (m >= W_WATER) m = fminf(fminf(grid_h(i + 2, j), grid_h(i, j + 2)), fminf(grid_h(i + 2, j + 2), grid_h(i + 1, j + 1)));
    return m < W_WATER;
}
static float agua_fres(float x, float z, V3 c)
{
    float dx = x - c.x, dz = z - c.z, hy = c.y - W_WATER, d = sqrtf(dx * dx + dz * dz + hy * hy), f = 1.0f - (hy > 0.0f ? hy : 0.0f) / (d > 0.01f ? d : 0.01f);
    return 0.04f + 0.96f * f * f * f * f * f;
}
/* no rio os fios da agua correm com ele (z); no mar, as ondas ficam ao longo da praia (x) */
#define NO_MAR(z) ((z) > 872.0f)
static void agua_vert(float x, float z, V3 c, float fundo, Col ceu, float vel, float u0, float v0, int mar)
{
    Col k = colmix(water_col(fundo, z), ceu, agua_fres(x, z, c) * 0.74f);
    if (mar) { float t = x; x = z; z = t; vu1_imm_vertex(t, W_WATER, x, k.r, k.g, k.b, x * 0.16f - u0 + vel, z * 0.16f - v0); return; }
    vu1_imm_vertex(x, W_WATER, z, k.r, k.g, k.b, x * 0.16f - u0, z * 0.16f - vel - v0);
}
/* o ceu espelhado num vertice da agua de perto (az0: a direcao do meio do quadrado, para a volta nao partir ao meio) */
static void refl_vertex(VV *o, float x, float z, V3 c, float t, float az0)
{
    V3 p = r_to_view(v3(x, W_WATER + 0.03f, z));
    float dx = x - c.x, dz = z - c.z, hy = c.y - W_WATER, d = sqrtf(dx * dx + dz * dz), az = atan2f(dx, dz) - az0, el, op;
    if (az > PI_F) az -= 2.0f * PI_F;
    if (az < -PI_F) az += 2.0f * PI_F;
    el = atan2f(hy > 0.1f ? hy : 0.1f, d);
    op = r_ceu_uv(az0 + az, el, t, &o->u, &o->v);
    o->x = p.x; o->y = p.y; o->z = p.z;
    o->r = 128.0f * op * (0.20f + 0.56f * agua_fres(x, z, c)) * smooth(27.0f, 17.0f, d);
    o->g = 108.0f; o->b = 114.0f;
    /* ondinhas: o reflexo treme um pouco */
    o->u += 0.006f * sinf(t * 1.7f + x * 0.31f + z * 0.14f);
    o->v += 0.008f * sinf(t * 1.3f + z * 0.27f - x * 0.10f) * smooth(0.12f, 0.20f, el) * smooth(0.49f, 0.40f, el);
    r_vv_prep(o);
}

static float w_tempo;                      /* relogio do jogo, para o que se mexe no cenario */
#define AG_PERTO 40.0f
#define AG_SET   48                       /* setores do circulo */
void world_draw_water_fx(float time)
{
    static const float anel[] = { 36.0f, 52.0f, 76.0f, 112.0f, 170.0f, 270.0f, 450.0f, 800.0f, 1500.0f, 2900.0f };
    static const unsigned char qo[4][2] = { { 0, 0 }, { 0, 2 }, { 2, 2 }, { 2, 0 } };
    static short cell[640][2];
    V3 c = r_cam_pos();
    Col ceu = colscale(r_fog_color(), 0.94f);
    float vel = fmodf(time * 0.055f, 1.0f);
    int i, j, k, q, n = 0, bi, bj;
    w_tempo = fmodf(time, 1142.397f);           /* 100 voltas das pas */
    if (!vu1_active() || c.y < W_WATER + 0.1f) return;
    if (!longe_agua() && c.y > 9.0f) return;
    r_fog_at(0.0f);
    for (bi = (int)floorf((c.x - AG_PERTO) / 16.0f); bi <= (int)floorf((c.x + AG_PERTO) / 16.0f); bi++)         /* blocos de 16 m, e dentro deles os quadrados de 4 m */
        for (bj = (int)floorf((c.z - AG_PERTO) / 16.0f); bj <= (int)floorf((c.z + AG_PERTO) / 16.0f); bj++) {
            float x0 = (float)bi * 16.0f, z0 = (float)bj * 16.0f;
            if (!r_sphere_in_view(v3(x0 + 8.0f, W_WATER, z0 + 8.0f), 11.4f) || !mapa_tem_agua(x0, z0, x0 + 16.0f, z0 + 16.0f)) continue;
            for (i = bi * 8; i < bi * 8 + 8; i += 2)
                for (j = bj * 8; j < bj * 8 + 8 && n < 640; j += 2) {
                    float x = (float)(i + 1) * W_CELL, z = (float)(j + 1) * W_CELL;
                    if (fabsf(x - c.x) > AG_PERTO || fabsf(z - c.z) > AG_PERTO || !r_sphere_in_view(v3(x, W_WATER, z), 2.9f) || !water_cell(i, j)) continue;
                    cell[n][0] = (short)i; cell[n++][1] = (short)j;
                }
        }
    if (n) {
        for (k = 0; k < n; k++) {              /* encostando na camera: pelo EE, que recorta (a VU1 largaria a face inteira) */
            float x = (float)(cell[k][0] + 1) * W_CELL, z = (float)(cell[k][1] + 1) * W_CELL;
            VV w[4];
            if (fabsf(x - c.x) > 9.0f || fabsf(z - c.z) > 9.0f) continue;
            for (q = 0; q < 4; q++) {
                int a = cell[k][0] + qo[q][0], b = cell[k][1] + qo[q][1];
                float px = (float)a * W_CELL, pz = (float)b * W_CELL;
                Col g = colmix(water_col(W_WATER - grid_h(a, b), pz), ceu, agua_fres(px, pz, c) * 0.74f);
                V3 p = r_to_view(v3(px, W_WATER, pz));
                w[q].x = p.x; w[q].y = p.y; w[q].z = p.z; w[q].r = g.r; w[q].g = g.g; w[q].b = g.b; w[q].u = NO_MAR(z) ? pz * 0.16f + vel : px * 0.16f; w[q].v = NO_MAR(z) ? px * 0.16f : pz * 0.16f - vel;
                r_vv_prep(&w[q]);
            }
            if (w[0].oc & w[1].oc & w[2].oc & w[3].oc) continue;
            r_tri_view_tex(&w[0], &w[1], &w[2], TX_WATER);
            r_tri_view_tex(&w[0], &w[2], &w[3], TX_WATER);
        }
        vu1_imm_begin(TX_WATER, floorf(c.x), W_WATER, floorf(c.z), 1.0f / 256.0f);
        for (k = 0; k < n; k++) {
            int mar = NO_MAR((float)(cell[k][1] + 1) * W_CELL);
            float u0 = floorf((float)cell[k][mar ? 1 : 0] * W_CELL * 0.16f), v0 = floorf((float)cell[k][mar ? 0 : 1] * W_CELL * 0.16f - vel);
            if (fabsf((float)(cell[k][0] + 1) * W_CELL - c.x) <= 9.0f && fabsf((float)(cell[k][1] + 1) * W_CELL - c.z) <= 9.0f) continue;
            for (q = 0; q < 4; q++) {
                int a = cell[k][0] + qo[q][0], b = cell[k][1] + qo[q][1];
                agua_vert((float)a * W_CELL, (float)b * W_CELL, c, W_WATER - grid_h(a, b), ceu, vel, u0, v0, mar);
            }
        }
        vu1_imm_end();
    }
    if (longe_agua()) {
        static float cs[AG_SET + 1], sn[AG_SET + 1];
        int nr = (int)(sizeof(anel) / sizeof(anel[0]));
        unsigned char vis[AG_SET];                       /* setores no angulo da camera */
        float V[12], fl;
        r_view_matrix(V);
        fl = sqrtf(V[8] * V[8] + V[10] * V[10]);
        if (cs[0] == 0.0f) for (k = 0; k <= AG_SET; k++) { cs[k] = cosf((float)k * 6.2831853f / AG_SET); sn[k] = sinf((float)k * 6.2831853f / AG_SET); }
        for (k = 0; k < AG_SET; k++) vis[k] = fl < 0.62f || (sn[k] + sn[k + 1]) * V[8] + (cs[k] + cs[k + 1]) * V[10] > 1.24f * fl;
        for (i = 0; i + 1 < nr; i++) {
            float r0 = anel[i], r1 = anel[i + 1], rm = (r0 + r1) * 0.5f, esc = i < 4 ? 0.16f : i < 6 ? 0.04f : 0.01f;
            r_fog_at(rm);
            vu1_imm_begin(TX_WATER, floorf(c.x), W_WATER, floorf(c.z), r1 < 120.0f ? 1.0f / 256.0f : r1 < 480.0f ? 1.0f / 64.0f : 1.0f / 8.0f);
            for (k = 0; k < AG_SET; k++) {
                float u0, v0;
                int mar = NO_MAR(c.z + (cs[k] + cs[k + 1]) * 0.5f * rm);
                if (!vis[k]) continue;
                {   float ax = c.x + sn[k] * r0, bx = c.x + sn[k + 1] * r0, dx = c.x + sn[k] * r1, ex = c.x + sn[k + 1] * r1;
                    float az = c.z + cs[k] * r0, bz = c.z + cs[k + 1] * r0, dz = c.z + cs[k] * r1, ez = c.z + cs[k + 1] * r1;
                    if (!mapa_tem_agua(fminf(fminf(ax, bx), fminf(dx, ex)), fminf(fminf(az, bz), fminf(dz, ez)), fmaxf(fmaxf(ax, bx), fmaxf(dx, ex)), fmaxf(fmaxf(az, bz), fmaxf(dz, ez)))) continue; }
                if (!r_sphere_in_view(v3(c.x + (sn[k] + sn[k + 1]) * 0.5f * rm, W_WATER, c.z + (cs[k] + cs[k + 1]) * 0.5f * rm), (r1 - r0) * 0.5f + r1 * 0.07f)) continue;
                u0 = floorf((c.x + sn[k] * r0) * esc); v0 = floorf((c.z + cs[k] * r0) * esc);
                if (mar) { float t = u0; u0 = v0; v0 = t; }
                for (q = 0; q < 4; q++) {
                    float r = q == 0 || q == 3 ? r0 : r1, x = c.x + sn[k + (q >= 2)] * r, z = c.z + cs[k + (q >= 2)] * r, f = r < 115.0f ? W_WATER - ground_height(x, z) : 4.0f;
                    Col w = colmix(water_col(f, z), ceu, agua_fres(x, z, c) * 0.74f);
                    if (mar) vu1_imm_vertex(x, W_WATER - 0.02f, z, w.r, w.g, w.b, clampf(z * esc + (i < 4 ? vel : 0.0f) - u0, -7.9f, 7.9f), clampf(x * esc - v0, -7.9f, 7.9f));
                    else vu1_imm_vertex(x, W_WATER - 0.02f, z, w.r, w.g, w.b, clampf(x * esc - u0, -7.9f, 7.9f), clampf(z * esc - (i < 4 ? vel : 0.0f) - v0, -7.9f, 7.9f));
                }
            }
            vu1_imm_end();
        }
        r_fog_at(0.0f);
    }
    r_blend = 2;
    for (k = 0; k < n; k++) {
        VV w[4];
        float x = (float)(cell[k][0] + 1) * W_CELL, z = (float)(cell[k][1] + 1) * W_CELL;
        if (dist2d(x, z, c.x, c.z) > 27.0f) continue;
        { float az0 = atan2f(x - c.x, z - c.z); for (q = 0; q < 4; q++) refl_vertex(&w[q], (float)(cell[k][0] + qo[q][0]) * W_CELL, (float)(cell[k][1] + qo[q][1]) * W_CELL, c, time, az0); }
        r_tri_view_tex(&w[0], &w[1], &w[2], TX_CLOUDS);
        r_tri_view_tex(&w[0], &w[2], &w[3], TX_CLOUDS);
    }
    r_blend = 0;
}

/* sem capim na celula do ponto (u, v) de um objeto em (x, z) */
static void no_grass(float x, float z, float c, float s, float u, float v)
{
    int i = (int)((x + u * c + v * s) / W_CELL), j = (int)((z - u * s + v * c) / W_CELL), k;
    for (k = 0; k < n_nog; k++) if (nog_c[k][0] == i && nog_c[k][1] == j) return;
    if (n_nog < MAX_NOGRASS) { nog_c[n_nog][0] = (short)i; nog_c[n_nog][1] = (short)j; n_nog++; }
}

/* as quatro casas em volta da praca; mir: bit k = casa k espelhada */
static void village_houses(float vx, float vz, int m0, int m1, int m2, int m3, int mir)
{
    int n = w_nobjs, k;
    add_prop(m0, vx - 7.0f, vz - 6.0f, 0.15f, 1.0f);
    add_prop(m1, vx + 7.5f, vz - 6.5f, -0.25f, 1.0f);
    add_prop(m2, vx - 7.5f, vz + 7.0f, PI_F - 0.2f, 1.0f);
    add_prop(m3, vx + 7.0f, vz + 7.5f, PI_F + 0.3f, 1.0f);
    for (k = 0; k < 4; k++) if (mir >> k & 1) w_objs[n + k].mir = -1.0f;
}

void world_init(void)
{
    int i, k;

    mapa_init();
    cell_order();
    road_init();
    { float a, b; faz_y = 0.0f; a = base_height(FAZ_X, FAZ_Z); b = base_height(CAB_X, CAB_Z); faz_y = a; cab_y = b; }
    road_set_height(base_height, flat_ground);
    ponte_init();
    beiras_init();
    n_nog = 0;

    /* arvores: uma malha por modelo, desenhada em cada lugar com a matriz da instancia */
    for (i = 0; i < TREE_NMODELS * 2; i++) {
        const TreeLod *t = TREE_LOD(i);
        tree_vu[i] = -1;
        if ((i >= TM_TRIGO1 * 2 || i == TM_SAMAMBAIA1 * 2 + 1 || i == TM_SAMAMBAIA2 * 2 + 1) && (i & 1)) { tree_vu[i] = tree_vu[i - 1]; continue; }      /* chao: a mesma malha perto e longe */
        if (!vu1_ready() || !vu1_mesh_begin(t->nverts)) continue;
        vu1_mesh_compact(0.0f, 0.0f, 0.0f, 1.0f / 2048.0f);
        for (k = 0; k < t->nverts; k++) {
            const float *v = t->v + k * 8;
            vu1_mesh_vertex_tex(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], t->tex[k / 3]);
        }
        tree_vu[i] = vu1_mesh_end();
    }
    for (i = 0; i < PM_COUNT * 2; i++) {        /* as versoes de longe ficam sempre na memoria */
        prop_vu[i] = i & 1 || i == PM_CASTELO * 2 ? prop_mesh(i) : -1;
        prop_lit[i] = 1;
    }

    w_nobjs = 0; n_fixas = 0;

    /* vila */
    village_houses(VILLAGE_X, VILLAGE_Z, PM_HOUSE, PM_HOUSE3, PM_HOUSE2, PM_HOUSE2, 8);
    {   /* placas da ferraria e do armazem na frente das casas (w_objs 0 a 3: as casas, na ordem das missoes) */
        Obj a = w_objs[1], b = w_objs[2];
        V3 p;
        add_prop(PM_SIGN_SMITH, a.x, a.z, a.yaw, 1.0f);
        add_prop(PM_SIGN_SHOP, b.x, b.z, b.yaw, 1.0f);
        p = obj_point(&b, 1.45f, 0.0f, 2.62f); add_block(p.x, p.z, 0.45f);          /* sacos */
        /* forja ao lado da ferraria, banca na frente do armazem */
        p = world_house_point(1, 5.3f, 0.6f);
        add_prop(PM_FORGE, p.x, p.z, a.yaw, 1.0f);
        p = world_house_point(1, 5.3f, 0.75f);
        add_fire(-1, p.x, p.z, 0.0f)->y += 0.78f;
        p = world_house_point(2, 1.9f, 4.4f);
        add_prop(PM_STALL, p.x, p.z, b.yaw, 1.0f);
    }
    add_prop(PM_POCO, VILLAGE_X, VILLAGE_Z, 0.3f, 0.86f);
    {   /* taverna: esteios do alpendre e chamine tambem barram a passagem; mesas e barris */
        Obj t = *add_prop(PM_TAVERN, TAVERN_X, TAVERN_Z, PI_F, 1.0f);
        V3 p = obj_point(&t, 1.72f, 0.0f, 4.46f); add_block(p.x, p.z, 0.17f);
        p = obj_point(&t, -1.72f, 0.0f, 4.46f); add_block(p.x, p.z, 0.17f);
        p = obj_point(&t, prop_chimney[PM_TAVERN][0], 0.0f, prop_chimney[PM_TAVERN][2]); add_block(p.x, p.z, 0.62f);
    }
    add_prop(PM_TABLE, TAVERN_X - 3.4f, TAVERN_Z - 5.6f, 0.08f, 1.0f);
    add_prop(PM_TABLE, TAVERN_X + 3.2f, TAVERN_Z - 5.9f, -0.12f, 1.0f);
    add_prop(PM_BARREL, TAVERN_X - 5.5f, TAVERN_Z - 3.6f, 0.0f, 1.0f);
    add_prop(PM_BARREL, TAVERN_X - 4.6f, TAVERN_Z - 3.7f, 1.0f, 1.0f);
    add_prop(PM_BARREL, TAVERN_X + 5.5f, TAVERN_Z - 2.9f, 0.4f, 1.0f);
    /* as outras vilas, cada uma com o seu jeito: cabanas de toras em Freixal, casas de palha em Ventoalto e de tabua em Brumafunda */
    {
        float x = vilas[1][0], z = vilas[1][1];
        add_prop(PM_CABANA, x - 8.0f, z - 8.0f, 0.35f, 1.0f); add_prop(PM_CABANA2, x + 8.0f, z - 7.8f, -0.45f, 1.0f)->mir = -1.0f;
        add_prop(PM_CABANA2, x - 8.4f, z + 8.0f, PI_F - 0.45f, 1.0f); add_prop(PM_CABANA, x + 8.2f, z + 8.6f, PI_F + 0.40f, 1.0f)->mir = -1.0f;
        village_houses(vilas[2][0], vilas[2][1], PM_CASA_BAIXA, PM_CASA_BAIXA, PM_CASA_BAIXA, PM_CASA_BAIXA, 6);
        village_houses(vilas[3][0], vilas[3][1], PM_CASA_PRAIA, PM_CASA_PRAIA, PM_CASA_PRAIA, PM_CASA_PRAIA, 9);
    }
    for (i = 1; i < 4; i++) {
        float vx = vilas[i][0], vz = vilas[i][1];
        add_prop(PM_POCO, vx, vz, 0.3f + 0.5f * (float)i, 0.86f);
        add_prop(PM_CRATE, vx - 3.4f, vz + 2.6f, 0.4f, 1.0f);
        add_prop(PM_BARREL, vx + 4.0f, vz - 2.0f, 0.0f, 1.0f);
    }
    nmounds = 0;
    cemetery_build();
    villages_extra();
    /* nem capim nascendo dentro das covas e do tumulo do chefe */
    for (k = 0; k < nmounds; k++) for (i = 0; i < 9; i++) no_grass(mounds[k].x, mounds[k].z, mounds[k].c, mounds[k].s, (i % 3 - 1) * 0.45f, (i / 3 - 1) * 0.95f);
    { V3 t; float a; world_boss_tomb(&t, &a); for (i = 0; i < 25; i++) no_grass(t.x, t.z, cosf(a), sinf(a), (i % 5 - 2) * 0.55f, (i / 5 - 2) * 0.85f); }
    add_prop(PM_CERCA1, VILLAGE_X - 12.0f, VILLAGE_Z - 5.4f, PI_F * -0.5f, 1.0f);
    add_prop(PM_CERCA1, VILLAGE_X - 12.0f, VILLAGE_Z + 5.4f, PI_F * -0.5f, 1.0f);
    add_prop(PM_CERCA1, VILLAGE_X - 12.0f, VILLAGE_Z + 9.4f, PI_F * -0.5f, 1.0f);
    add_obj(OB_STUMP, VILLAGE_X + 3.0f, VILLAGE_Z + 3.5f, 0.0f, 1.0f);
    add_prop(PM_CRATE, VILLAGE_X - 2.9f, VILLAGE_Z - 7.6f, 0.3f, 1.0f);
    add_prop(PM_CRATE, VILLAGE_X - 1.9f, VILLAGE_Z - 7.9f, 0.9f, 0.8f);
    add_prop(PM_CRATE, VILLAGE_X + 11.3f, VILLAGE_Z + 5.4f, -0.4f, 1.0f);

    vilas_monta();
    lugares_monta();
#ifdef HOST_BUILD
    if (getenv("OBJLISTA")) for (i = 0; i < w_nobjs; i++) {      /* para conferir se nada ficou um em cima do outro */
        const Obj *o = &w_objs[i];
        int casa = !nature(o->type) && !(o->type == OB_BLOCK) && !(o->type == OB_FIRE);
        fprintf(stderr, "obj %d tipo %d modelo %d x %.2f z %.2f giro %.3f esc %.2f raio %.2f hx %.2f hz %.2f alt %.2f chao %.2f estrada %.1f\n", i, o->type, o->model, o->x, o->z, o->yaw, o->s, o->radius, casa ? prop_info[o->model].hx * o->s : 0.0f,
                casa ? prop_info[o->model].hz * o->s : 0.0f, o->y, ground_height(o->x, o->z), road_dist(o->x, o->z));
    }
    if (getenv("OBJLISTA")) fprintf(stderr, "%d objetos, %d arvores postas a mao\n", w_nobjs, n_fixas);
#endif

    list_lamps();
#ifdef HOST_BUILD
    if (getenv("OBJLISTA")) fprintf(stderr, "%d lampioes de %d\n", nlamps, MAX_LAMPS);
#endif
    longe_init();
    proc_cache_ready = 1;   /* objetos e locais prontos: os valores procedurais nao mudam mais */
    win_ensure(VILLAGE_X, VILLAGE_Z);   /* a janela nasce em Pedrafria, ja com vegetacao e sombra */

}

/* capim perto da camera: cada celula e uma malha de 2 x 2 m, inclinada no plano do terreno */
#define CLUTTER_R 14.0f
#define TRIGO_R   21.0f
void world_draw_clutter(void)
{
    V3 cp = r_cam_pos();
    float V[12], raio = trigo_perto(cp.x, cp.z) ? TRIGO_R : CLUTTER_R;
    int i0 = (int)floorf((cp.x - raio) / W_CELL), i1 = (int)floorf((cp.x + raio) / W_CELL);
    int j0 = (int)floorf((cp.z - raio) / W_CELL), j1 = (int)floorf((cp.z + raio) / W_CELL), i, j;
    r_view_matrix(V);
    for (i = i0; i <= i1; i++)
        for (j = j0; j <= j1; j++) {
            int cl, idx, vu, rot, a, b;
            float alt, bx = ((float)i + 0.5f) * W_CELL, bz = ((float)j + 0.5f) * W_CELL, by, sx, sz, c, sn, dq = dist2d(bx, bz, cp.x, cp.z);
            float M[12], MV[12];
            const TreeLod *t;
            if (dq > raio) continue;
            if (V[8] * V[8] + V[10] * V[10] > 0.55f) {       /* antes de tudo, o que nem esta na frente da camera */
                float zc = (bx - cp.x) * V[8] + (bz - cp.z) * V[10], xc = (bx - cp.x) * V[0] + (bz - cp.z) * V[2];
                if (zc < -2.6f || fabsf(xc) > zc * 0.80f + 3.4f) continue;
            }
            if (raio > CLUTTER_R && trigo_cell(i, j)) cl = TM_TRIGO1 + ((i ^ j) & 1);
            else if (dq > CLUTTER_R || grid_cell_tex(i, j) != TX_GRASS) continue;
            else {
                float fl = florido(bx, bz), h1 = hash2(i * 7 + 1, j * 13 + 3);
                if (h1 < fl * 0.9f) cl = TM_FLOR1 + (h1 > fl * 0.5f);
                else if (h1 > 0.16f) {                        /* na mata, samambaias; no campo, capim com uma flor ou outra */
                    float h2 = hash2(i, j);
                    if (forest_density(bx, bz) > 0.55f) cl = h2 < 0.45f ? TM_SAMAMBAIA1 + (h2 < 0.2f) : TM_CAPIM1 + (h2 > 0.72f);
                    else cl = TM_CAPIM1 + (int)(h2 * 2.99f);
                } else continue;
            }
            alt = 1.0f;
            if (cl != TM_TRIGO1 && cl != TM_TRIGO2) {     /* capim alto na beira do rio e no campo de flores */
                float w, d = mapa_rio(bx, bz, &w);
                if (d < w + 9.0f) alt = 1.0f + 0.9f * smooth(w + 8.0f, w + 2.0f, d);
                else if (cl == TM_FLOR1 || cl == TM_FLOR2) alt = 1.35f;
            }
            rot = (i + j) & 3;
            by = (grid_h(i, j) + grid_h(i + 1, j) + grid_h(i, j + 1) + grid_h(i + 1, j + 1)) * 0.25f;
            if (!r_sphere_in_view(v3(bx, by + 0.3f, bz), 1.6f)) continue;
            idx = cl * 2;
            t = TREE_LOD(idx);
            vu = tree_vu[idx];
            sx = (grid_h(i + 1, j) + grid_h(i + 1, j + 1) - grid_h(i, j) - grid_h(i, j + 1)) / (2.0f * W_CELL);
            sz = (grid_h(i, j + 1) + grid_h(i + 1, j + 1) - grid_h(i, j) - grid_h(i + 1, j)) / (2.0f * W_CELL);
            c = rot == 0 ? 1.0f : rot == 2 ? -1.0f : 0.0f;
            sn = rot == 1 ? 1.0f : rot == 3 ? -1.0f : 0.0f;
            /* local -> giro em y -> deslocado; a altura segue a inclinacao (sx, sz) do terreno */
            M[0] = c;              M[1] = 0; M[2] = sn;             M[3] = bx;
            M[4] = sx * c - sz * sn; M[5] = alt; M[6] = sx * sn + sz * c; M[7] = by;
            M[8] = -sn;            M[9] = 0; M[10] = c;             M[11] = bz;
            if (vu1_active() && vu >= 0) {
                for (a = 0; a < 3; a++)
                    for (b = 0; b < 4; b++)
                        MV[a * 4 + b] = V[a * 4] * M[b] + V[a * 4 + 1] * M[4 + b] + V[a * 4 + 2] * M[8 + b] +
                                        (b == 3 ? V[a * 4 + 3] : 0.0f);
                Col gc = grid_col(i, j);                      /* a cor do chao ali, para o tufo nao parecer colado */
                float am = cl == TM_TRIGO1 || cl == TM_TRIGO2 ? 0.0f : (cl == TM_FLOR1 || cl == TM_FLOR2 ? 0.06f : 0.30f) + 0.42f * smooth(6.0f, 14.0f, dq);
                if (r_view_dist(v3(bx, by, bz)) > 3.2f) {
                    vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, gc.r, gc.g, gc.b, am);
                    vu1_draw_skinned(vu);
                    continue;
                }
                {   /* perto: por lote; o que encosta na camera some, o resto vai pela VU1 */
                    int nb = vu1_mesh_batches(vu), bb, begun = 0;
                    if (nb > 0 && vu1_room(nb * 3)) {
                        for (bb = 0; bb < nb; bb++) {
                            const float *sp = vu1_batch_sphere(vu, bb);
                            float vx, vy, vz, r = sp[3] * 1.2f;
                            float wx = M[0] * sp[0] + M[2] * sp[2] + M[3];
                            float wy = M[4] * sp[0] + alt * sp[1] + M[6] * sp[2] + M[7];
                            float wz = M[8] * sp[0] + M[10] * sp[2] + M[11];
                            vx = V[0] * wx + V[1] * wy + V[2] * wz + V[3];
                            vy = V[4] * wx + V[5] * wy + V[6] * wz + V[7];
                            vz = V[8] * wx + V[9] * wy + V[10] * wz + V[11];
                            if (vz - r <= R_NEAR * 1.6f) continue;
                            if (fabsf(vx) + r > 3.6f * (vz - r) || fabsf(vy) + r > 3.6f * (vz - r)) continue;
                            if (!begun) { vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, gc.r, gc.g, gc.b, am); begun = 1; }
                            vu1_draw_batch(vu, bb);
                        }
                        continue;
                    }
                }
            }
            /* colado na camera (ou sem VU1): EE, que recorta */
            for (a = 0; a + 2 < t->nverts; a += 3) {
                VV vv[3];
                int q;
                for (q = 0; q < 3; q++) {
                    const float *v = t->v + (a + q) * 8;
                    V3 p = r_to_view(v3(M[0] * v[0] + M[2] * v[2] + M[3], M[4] * v[0] + alt * v[1] + M[6] * v[2] + M[7],
                                        M[8] * v[0] + M[10] * v[2] + M[11]));
                    vv[q].x = p.x; vv[q].y = p.y; vv[q].z = p.z;
                    vv[q].r = v[3]; vv[q].g = v[4]; vv[q].b = v[5];
                    vv[q].u = v[6]; vv[q].v = v[7];
                    r_vv_prep(&vv[q]);
                }
                r_tri_view_tex(&vv[0], &vv[1], &vv[2], t->tex[a / 3]);
            }
        }
}

/* ---------- colisao ---------- */

static const float pedra_raio[8] = { 1.35f, 1.30f, 1.05f, 1.70f, 1.45f, 1.45f, 1.00f, 1.60f };     /* colisao das formacoes, escala 1 */
/* raio de colisao de uma planta (0 = nao segura) */
static float plant_radius(const Plant *p)
{
    float sc = (float)p->s / 128.0f;
    if (p->flags & 1) return 0.42f * sc;
    if (!(p->flags & 2)) return 0.0f;
    if (p->model >= TM_SEIXO1) return 0.0f;                                         /* baixas: da para passar por cima */
    if (p->model >= TM_PEDRA1) return pedra_raio[p->model - TM_PEDRA1] * sc;
    return sc > 0.5f ? 0.72f * sc : 0.0f;
}

static int push_circle(float *x, float *z, float r, float cx, float cz, float cr)
{
    float dx = *x - cx, dz = *z - cz, d = sqrtf(dx * dx + dz * dz), m = r + cr;
    if (d >= m) return 0;
    if (d < 1e-4f) { dx = 1; dz = 0; d = 1; }
    *x = cx + dx / d * m;
    *z = cz + dz / d * m;
    return 1;
}

static int push_obb(float *x, float *z, float r, const Obj *o, float hx, float hz)
{
    float c = cosf(o->yaw), s = sinf(o->yaw);
    float dx = *x - o->x, dz = *z - o->z;
    float lx = dx * c - dz * s, lz = dx * s + dz * c;   /* inversa de r_local */
    float px = clampf(lx, -hx, hx), pz = clampf(lz, -hz, hz);
    float ex = lx - px, ez = lz - pz, d = sqrtf(ex * ex + ez * ez);
    if (d >= r) return 0;
    if (d < 1e-4f) {
        float ox = hx - fabsf(lx), oz = hz - fabsf(lz);
        if (ox < oz) lx = (lx < 0 ? -1.0f : 1.0f) * (hx + r);
        else lz = (lz < 0 ? -1.0f : 1.0f) * (hz + r);
    } else {
        lx = px + ex / d * r;
        lz = pz + ez / d * r;
    }
    *x = o->x + lx * c + lz * s;
    *z = o->z - lx * s + lz * c;
    return 1;
}

V3 world_house_point(int n, float lx, float lz)
{
    const Obj *o = &w_objs[n];
    float c = cosf(o->yaw), s = sinf(o->yaw);
    float x = o->x + lx * c + lz * s, z = o->z - lx * s + lz * c;
    return v3(x, world_height(x, z), z);
}

float world_house_yaw(int n) { return w_objs[n].yaw; }

/* bau (0 cintas de ferro, 1 nordico com cabecas de dragao, 2 latao): base e tampa em w_objs. Devolve a tampa, para world_chest_open */
int world_chest(int est, float x, float z, float yaw)
{
    static const float hb[3] = { 0.46f, 0.52f, 0.44f };      /* altura da dobradica */
    Obj *o = add_prop(PM_BAU_FERRO + est * 2, x, z, yaw, 1.0f), *t;
    o->y += 0.02f;
    t = new_obj(OB_PROP, x - sinf(yaw) * 0.35f, z - cosf(yaw) * 0.35f, yaw - PI_F * 0.5f, 1.0f, PM_BAU_FERRO_T + est * 2, 0.0f);
    t->y = o->y + hb[est];
    return (int)(t - w_objs);
}
void world_chest_open(int i, float t) { if (i > 0 && i < w_nobjs) w_objs[i].tilt = 1.9f * t; }

/* o ponto esta dentro de uma parede, casa, cerca ou bau? (flechas) */
int world_solid(float x, float y, float z)
{
    int i;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        const PropInfo *p;
        float dx = x - o->x, dz = z - o->z, top;
        if (fabsf(dx) > 9.5f || fabsf(dz) > 9.5f || nature(o->type) || o->type == OB_BLOCK || o->type == OB_FIRE) continue;
        p = &prop_info[o->model];
        if (p->hx <= 0.0f) continue;
        top = (p->camtop > 0.0f ? p->camtop : 0.85f) * o->s;
        if (y > o->y + top || y < o->y - 1.0f) continue;
        if (p->hz > 0.0f) {
            float c = cosf(o->yaw), s = sinf(o->yaw);
            if (fabsf(dx * c - dz * s) < p->hx * o->s && fabsf(dx * s + dz * c) < p->hz * o->s) return 1;
        } else if (dx * dx + dz * dz < p->hx * p->hx * o->s * o->s) return 1;
    }
    return 0;
}

int world_collide(float *x, float *z, float r)
{
    int i, hit = 0;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        if (fabsf(*x - o->x) > 9.5f || fabsf(*z - o->z) > 9.5f) continue;
        if (!nature(o->type) && o->type != OB_BLOCK && o->type != OB_FIRE && prop_info[o->model].hz > 0.0f)
            hit |= push_obb(x, z, r, o, prop_info[o->model].hx * o->s, prop_info[o->model].hz * o->s);
        else if (o->radius > 0.0f) hit |= push_circle(x, z, r, o->x, o->z, o->radius);
    }
    if (win_ready) {   /* troncos das arvores e pedras (grade da vegetacao da janela) */
        int i0 = (int)floorf((*x - 3.4f - win_ox) / PG_CELL), i1 = (int)floorf((*x + 3.4f - win_ox) / PG_CELL);
        int j0 = (int)floorf((*z - 3.4f - win_oz) / PG_CELL), j1 = (int)floorf((*z + 3.4f - win_oz) / PG_CELL), j, k;
        if (i0 < 0) i0 = 0;
        if (j0 < 0) j0 = 0;
        if (i1 > WIN_CHUNKS - 1) i1 = WIN_CHUNKS - 1;
        if (j1 > WIN_CHUNKS - 1) j1 = WIN_CHUNKS - 1;
        for (i = i0; i <= i1 + 1; i++)
            for (j = j0; j <= j1; j++) {
                int k0, k1;
                if (i > i1) { if (j > j0) break; k0 = win_plants_sorted; k1 = win_nplants; }        /* por fim, a faixa ainda gerando */
                else { k0 = win_pg_start[i * WIN_CHUNKS + j]; k1 = win_pg_start[i * WIN_CHUNKS + j + 1]; }
                for (k = k0; k < k1; k++) {
                    const Plant *p = &win_plants[k];
                    float px, pz, pr;
                    if (!(p->flags & 3)) continue;
                    px = win_ox + (float)p->x / 64.0f; pz = win_oz + (float)p->z / 64.0f;
                    if (fabsf(px - *x) > 3.4f || fabsf(pz - *z) > 3.4f || (pr = plant_radius(p)) <= 0.0f) continue;
                    hit |= push_circle(x, z, r, px, pz, pr);
                }
            }
    }
    return hit;
}

/* ---------- desenho ---------- */

/* luz no chao: os pedacos da VU1 perto das fogueiras recebem a luz delas por vertice (somada na VU depois da tinta da noite), por cima da
   luz fixa dos lampioes. A distancia e a inclinacao de cada vertice so sao medidas quando alguma coisa muda: os fogos por perto, um pedaco que
   chegou ou saiu, a hora da noite. Nos outros quadros a chama so muda de brilho, e basta escrever peso x brilho nos vertices alcancados
   (medir tudo por quadro levava 5 ms no PS2) */
#define MAX_LUZV 6000
#define LUZ_MALHAS 32
static LuzV luzv[MAX_LUZV];
static struct { int mesh, ger, n0, n; } luzm[LUZ_MALHAS];
static int n_luzm;
static void terrain_lights(void)
{
    static float onde[8][4];
    static unsigned char tab[8][256][3];
    static int n_onde, chave = -1;
    const float (*L)[7] = (const float (*)[7])r_light(0);
    int n = vu1_active() ? r_light_count() : 0, i, k, c, ci, cj, m = 0, volta, muda, ids[LUZ_MALHAS];
    if (n > 8) n = 8;
    muda = n != n_onde || chave != lamp_key;
    for (i = 0; i < n; i++) for (k = 0; k < 4; k++) if (L[i][k] != onde[i][k]) muda = 1;
    for (volta = 0; volta < 2; volta++) {                    /* 0: as malhas que os fogos alcancam; 1 (se algo mudou): a luz dos lampioes em dia nelas */
        for (i = 0; i < n; i++) {
            int ci0 = (int)floorf((L[i][0] - L[i][3] - win_ox) / (CHUNK * W_CELL)), ci1 = (int)floorf((L[i][0] + L[i][3] - win_ox) / (CHUNK * W_CELL));
            int cj0 = (int)floorf((L[i][2] - L[i][3] - win_oz) / (CHUNK * W_CELL)), cj1 = (int)floorf((L[i][2] + L[i][3] - win_oz) / (CHUNK * W_CELL));
            for (ci = ci0 < 0 ? 0 : ci0; ci <= ci1 && ci < WIN_CHUNKS; ci++)
                for (cj = cj0 < 0 ? 0 : cj0; cj <= cj1 && cj < WIN_CHUNKS; cj++) {
                    int mesh = win_vu[ci][cj];
                    if (mesh < 0) continue;
                    if (win_ch_lamp[ci][cj] == 1) { muda = 1; if (volta) { vu1_mesh_lamps(mesh, world_lamp_k(), LAMP_K); win_ch_lamp[ci][cj] = 2; } }
                    for (k = 0; k < m && ids[k] != mesh; k++) {}
                    if (k == m && !volta && m < LUZ_MALHAS) ids[m++] = mesh;
                }
        }
        if (volta) break;
        if (m != n_luzm) muda = 1;
        for (k = 0; k < m && !muda; k++) if (luzm[k].mesh != ids[k] || luzm[k].ger != vu1_mesh_ger(ids[k])) muda = 1;
        if (!muda) break;
        for (k = 0; k < n_luzm; k++) if (vu1_mesh_ger(luzm[k].mesh) == luzm[k].ger) vu1_luz_poe(luzv + luzm[k].n0, luzm[k].n, 0);      /* sai a luz antiga */
    }
    if (muda) {
        for (k = c = 0; k < m; c += luzm[k++].n) {
            luzm[k].mesh = ids[k]; luzm[k].ger = vu1_mesh_ger(ids[k]); luzm[k].n0 = c;
            luzm[k].n = vu1_luz_lista(ids[k], L, n, luzv + c, MAX_LUZV - c);
        }
        n_luzm = m; n_onde = n; chave = lamp_key;
        for (i = 0; i < n; i++) for (k = 0; k < 4; k++) onde[i][k] = L[i][k];
#ifdef HOST_BUILD
        if (getenv("LUZSTAT")) fprintf(stderr, "LUZ %d fogos, %d malhas, %d vertices\n", n, m, c);
#endif
    }
    if (!n_luzm) return;
    for (i = 0; i < n; i++)
        for (c = 0; c < 3; c++) {
            unsigned x = 0x8000, passo = (unsigned)(L[i][4 + c] * (65536.0f / 255.0f));
            for (k = 0; k < 256; k++, x += passo) tab[i][k][c] = (unsigned char)(x > 0xffffffu ? 255 : x >> 16);
        }
    for (k = 0; k < n_luzm; k++) vu1_luz_poe(luzv + luzm[k].n0, luzm[k].n, (const unsigned char (*)[256][3])tab);
}

/* ---------- desenho pelo EE do que a VU1 nao pode levar ----------
   A VU1 larga o triangulo que passa por tras da camera: os lotes que encostam nela vao pelo EE, que recorta */
static float inv_night(void) { float a = r_night_amount(); return 1.0f / (1.0f - (a < 0.9f ? a : 0.9f)); }   /* a luz passa pela tinta */

static void view_pt(VV *o, const float *MV, float x, float y, float z)
{
    o->x = MV[0] * x + MV[1] * y + MV[2] * z + MV[3];
    o->y = MV[4] * x + MV[5] * y + MV[6] * z + MV[7];
    o->z = MV[8] * x + MV[9] * y + MV[10] * z + MV[11];
}

/* triangulo com a frente certa (mir: modelo espelhado) */
static void ee_tri(const VV *a, const VV *b, const VV *c, int tex, int mir)
{
    if (mir) r_tri_view_tex(a, c, b, tex); else r_tri_view_tex(a, b, c, tex);
}

/* o mesmo, nos dois sentidos, so para o lote que encosta na camera (near_batch): as
   celulas do terreno tem a ordem dos vertices contraria a das estradas, pracas e
   modelos (ter_tri contra emit_ee), e a VU1/GS nao descarta face traseira, mas o EE
   descarta. Com um sentido so, o triangulo de celula que a VU1 largava na banda de
   guarda era descartado de novo aqui e sobrava um buraco cinza no chao bem perto da
   camera. Nos dois sentidos exatamente um passa pelo descarte (o outro morre na conta
   da normal, antes de recortar), como na VU1, e o custo e so essa conta, nos poucos
   triangulos que encostam na camera. Nao vale para ee_batch/ee_prop: la o descarte e
   o que esconde a parede entre a camera e o jogador. */
static void ee_tri_both(const VV *a, const VV *b, const VV *c, int tex)
{
    r_tri_view_tex(a, b, c, tex);
    r_tri_view_tex(a, c, b, tex);
}

/* um lote inteiro pelo EE, que esconde as faces de tras: a camera esta dentro de uma casa e a parede nao pode tapar o jogador */
static void ee_batch(int mesh, int b, const float *MV, int mir)
{
    static VV vv[60];
    static const unsigned char tq[2][3] = { { 1, 0, 2 }, { 1, 2, 3 } };       /* quadrilatero guardado 1 0 2 3 */
    int n, quad, tex, i, t;
    const float *v = vu1_batch_verts(mesh, b, &n, &quad, &tex);
    float k = inv_night();
    for (i = 0; i < n; i++, v += 16) {
        VV *o = &vv[i];
        view_pt(o, MV, v[0], v[1], v[2]);
        o->r = v[8]; o->g = v[9]; o->b = v[10];
        if (tex) { o->r += v[4] * k; o->g += v[5] * k; o->b += v[6] * k; o->u = v[12]; o->v = v[13]; }
        else o->u = o->v = 0.0f;
        r_vv_prep(o);
    }
    for (i = 0; i < n; i += 3 + quad)
        for (t = 0; t <= quad; t++)
            if (quad) ee_tri(&vv[i + tq[t][0]], &vv[i + tq[t][1]], &vv[i + tq[t][2]], tex, mir);
            else ee_tri(&vv[i], &vv[i + 1], &vv[i + 2], tex, mir);
}

/* o lote esta quase todo de costas para a camera? (a VU1 nao esconde as faces de tras) */
static int batch_back(int mesh, int b, const float *MV, int mir)
{
    int n, quad, tex, i, back = 0, tot = 0;
    const float *v = vu1_batch_verts(mesh, b, &n, &quad, &tex);
    for (i = 0; i < n; i += 3 + quad, v += 16 * (3 + quad)) {
        VV p[3];
        V3 e1, e2, c;
        int q;
        for (q = 0; q < 3; q++) view_pt(&p[q], MV, v[q * 16], v[q * 16 + 1], v[q * 16 + 2]);
        e1 = v3(p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z);
        e2 = v3(p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z);
        c = v3cross(e1, e2);
        /* guardado 1 0 2 3: a ordem invertida troca o lado, e o espelho tambem */
        back += (c.x * p[0].x + c.y * p[0].y + c.z * p[0].z > 0.0f) == (quad != mir);
        tot++;
    }
    return back * 10 > tot * 6;
}

/* um lote de cenario que encosta na camera (MV = modelo -> camera): a VU1 desenha as faces que estao todas na frente e o EE so as que ela
   larga, recortadas. Primeiro so as posicoes: a cor e a textura sao abertas para as poucas faces que passam pelo EE */
static void near_batch(int mesh, int b, const float *MV, int *begun, int chao)
{
    static VV vv[60];
    static unsigned char fora[60];
    static const unsigned char tq[2][3] = { { 1, 0, 2 }, { 1, 2, 3 } };       /* quadrilatero guardado 1 0 2 3 */
    int quad, tex, i, t, q, n = vu1_batch_view(mesh, b, MV, &vv[0].x, (int)(sizeof(VV) / sizeof(float)), &quad, &tex), nf = r_lote_fora(vv, n, fora);
    float k = inv_night();
    if (nf < 0) return;                                    /* nada dele aparece */
    if (nf < n) {
        if (!*begun) { if (chao) vu1_begin_static(); else vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0); *begun = 1; }
        vu1_draw_batch(mesh, b);
    }
    if (!nf) return;
    for (i = 0; i < n; i += 3 + quad)
        for (t = 0; t <= quad; t++) {
            VV p[3];
            int e[3];
            for (q = 0; q < 3; q++) e[q] = i + (quad ? tq[t][q] : q);
            if (!(fora[e[0]] | fora[e[1]] | fora[e[2]]) || (vv[e[0]].oc & vv[e[1]].oc & vv[e[2]].oc)) continue;      /* esta a VU1 desenhou, ou nao aparece */
            for (q = 0; q < 3; q++) {
                const float *v = vu1_batch_vert(mesh, b, e[q]);
                VV *o = &p[q];
                *o = vv[e[q]];
                o->r = v[8]; o->g = v[9]; o->b = v[10]; o->u = o->v = 0.0f;
                if (tex) { o->r += v[4] * k; o->g += v[5] * k; o->b += v[6] * k; o->u = v[12]; o->v = v[13]; }
                r_vv_prep(o);
            }
            ee_tri_both(&p[0], &p[1], &p[2], tex);
        }
}

/* luz de lampiao (0 a 255; negativa = vidro) somada a uma cor pelo EE */
static void add_lamp(VV *o, float nl, float k)
{
    if (nl > 0.0f) { o->r += nl * 0.92f * k; o->g += nl * 0.57f * k; o->b += nl * 0.265f * k; }
    else if (nl < -999.0f) { nl += 1000.0f; o->r -= nl * k; o->g -= nl * 0.40f * k; o->b -= nl * 0.09f * k; }      /* brasa */
    else { o->r -= nl * k; o->g -= nl * 0.76f * k; o->b -= nl * 0.38f * k; }
}

/* face do chao direto na tela */
static float ee_V[12], ee_lampk, ee_linv;
static void emit_ee(const GVert *q, int n, int tex)
{
    VV vv[4];
    int i, oc = ~0;
    if (n < 3) return;
    for (i = 0; i < n; i++) {
        VV *o = &vv[i];
        view_pt(o, ee_V, q[i].x, q[i].y, q[i].z);
        o->r = q[i].r; o->g = q[i].g; o->b = q[i].b; o->u = q[i].u; o->v = q[i].v;
        r_vv_prep(o);
        oc &= o->oc;
    }
    if (oc) return;   /* face inteira fora da tela: nem luz de fogueira/lampiao nem triangulo */
    for (i = 0; i < n; i++) {
        VV *o = &vv[i];
        if (q[i].nl > 0.0f) add_lamp(o, q[i].nl, ee_lampk);
        if (r_light_count()) {            /* fogueiras, como no resto do chao */
            static const V3 up_n = { 0.0f, 1.0f, 0.0f };
            float lt[3];
            r_light_point(v3(q[i].x, q[i].y, q[i].z), &up_n, lt);
            o->r += lt[0] * ee_linv; o->g += lt[1] * ee_linv; o->b += lt[2] * ee_linv;
        }
    }
    r_tri_view_tex(&vv[0], &vv[1], &vv[2], tex);
    if (n == 4) r_tri_view_tex(&vv[0], &vv[2], &vv[3], tex);
}

/* o que o terreno de longe precisa daqui (longe.h) */
float world_grid_h(int i, int j) { return grid_h(i, j); }
Col world_look(float x, float z, float h, V3 n, int *tex) { return colscale(ground_look(x, z, h, n, tex), sun_light(n)); }
float world_mata(float x, float z) { return forest_density(x, z); }
float world_pinho(float x, float z) { return mapa_grade(mapa_pinho, x, z); }
#define PED0 ((int)(WORLD_MIN / (CHUNK * W_CELL)))      /* pedaco do canto do mundo */
int world_tem_praca(float x0, float z0, float S)
{
    int i;
    for (i = 0; i < 4; i++) {
        float x = vilas[i][0], z = vilas[i][1], dx = x < x0 ? x0 - x : x > x0 + S ? x - x0 - S : 0.0f, dz = z < z0 ? z0 - z : z > z0 + S ? z - z0 - S : 0.0f;
        if (dx * dx + dz * dz < 9.0f * 9.0f) return 1;
    }
    return 0;
}
int world_ped_pronto(int gi, int gj)
{
    int ci, cj;
    if (!win_ready || !vu1_active()) return 0;
    ci = gi + PED0 - (int)(win_ox / (CHUNK * W_CELL)); cj = gj + PED0 - (int)(win_oz / (CHUNK * W_CELL));
    return ci >= 0 && cj >= 0 && ci < WIN_CHUNKS && cj < WIN_CHUNKS && win_vu[ci][cj] >= 0;
}

/* um pedaco inteiro pelo EE: so sem a VU1 */
static void ped_ee(int gci, int gcj, const float *V, int nlights, float linv, float dc)
{
    static VV vv[CHUNK + 1][CHUNK + 1];
    static const V3 up_n = { 0.0f, 1.0f, 0.0f };
    int a, b;
    for (a = 0; a <= CHUNK; a++)
        for (b = 0; b <= CHUNK; b++) {
            int i = gci * CHUNK + a, j = gcj * CHUNK + b;
            VV *v = &vv[a][b];
            Col cc = grid_col(i, j);
            view_pt(v, V, (float)i * W_CELL, grid_h(i, j), (float)j * W_CELL);
            v->r = cc.r; v->g = cc.g; v->b = cc.b;
            if (nlights) {        /* fogueiras: luz somada depois da tinta da noite (por isso o linv) */
                float lt[3];
                r_light_point(v3((float)i * W_CELL, grid_h(i, j), (float)j * W_CELL), &up_n, lt);
                v->r += lt[0] * linv; v->g += lt[1] * linv; v->b += lt[2] * linv;
            }
            v->u = (float)i * W_CELL * T_UV; v->v = (float)j * W_CELL * T_UV;
            r_vv_prep(v);
        }
    for (a = 0; a < CHUNK; a++)
        for (b = 0; b < CHUNK; b++) {
            int i = gci * CHUNK + a, j = gcj * CHUNK + b, t, tex;
            if (vv[a][b].oc & vv[a + 1][b].oc & vv[a][b + 1].oc & vv[a + 1][b + 1].oc) continue;
            tex = grid_cell_tex(i, j);
            if (tex == VT_LISO) tex = TX_GRASS;
            for (t = 0; t < 2; t++) {
                VV q[3];
                float suv[3][2];
                int k;
                for (k = 0; k < 3; k++) q[k] = vv[a + ter_tri[t * 3 + k][0]][b + ter_tri[t * 3 + k][1]];
                if (steep_uv(i, j, t, suv)) for (k = 0; k < 3; k++) { q[k].u = suv[k][0]; q[k].v = suv[k][1]; r_vv_prep(&q[k]); }
                r_tri_view_tex(&q[0], &q[1], &q[2], tex);
            }
        }
    chunk_plaza(gci, gcj, dc < 34.0f, emit_ee);
    chunk_camp(gci, gcj, dc < 34.0f, emit_ee);
    chunk_roads(gci, gcj, dc < 34.0f, emit_ee, -1);
}

/* monta a malha do pedaco (ci, cj) da janela, ou a proxima parte de um pesado; 0 = falta alguma (pre_ci >= 0) ou nao coube */
static int ped_monta(int ci, int cj)
{
    win_vu[ci][cj] = build_chunk((int)(win_ox / (CHUNK * W_CELL)) + ci, (int)(win_oz / (CHUNK * W_CELL)) + cj);
    if (win_vu[ci][cj] >= 0) { if (mesh_lamp > 1.0f) win_ch_lamp[ci][cj] = 1; return 1; }
    if (pre_ci < 0) ch_fail_pending = 1;
    return 0;
}

static float ped_falta;                     /* a que distancia esta o primeiro deles (mais 26 m se esta fora da vista) */
static int ped_fila[2][2], n_ped_fila;       /* pedacos escolhidos em world_draw_terrain que ainda nao tem malha */

/* uma tarefa pequena do que o mundo tem para fazer: um pedaco do chao, um quadrado do terreno de longe ou uma fatia da janela nova. livre: ms que
   ainda cabem no quadro (cada tarefa so comeca se o que ela costuma levar couber, a nao ser que o que falta ja esteja perto demais ou espere
   faz tempo); n: tarefas ja feitas neste quadro. 0 = nada a fazer, ou nada que caiba */
#ifdef HOST_BUILD
static double fundo_h0;
static void fundo_mede(const char *qual)       /* FUNDOSTAT=1: quanto leva cada tarefa no PC */
{
    if (getenv("FUNDOSTAT")) fprintf(stderr, "TAREFA %s %.4f\n", qual, ter_now() - fundo_h0);
}
#define FUNDO_MEDE(q) fundo_mede(q)
#else
#define FUNDO_MEDE(q) (void)0
#endif
int world_fundo(float livre, int n)
{
    static float c_ped = 3.0f, c_longe = 3.0f, c_ger = 0.8f, c_ordem = 3.0f;       /* o que cada uma tem levado */
    static int fatias, pedacos, espera;      /* deste quadro; ha quantos quadros tem malha esperando a vez */
    unsigned int t0 = plat_cycles();
#define CUSTO(c, nominal) do { FUNDO_MEDE(#c); float t_ = plat_custo(t0, nominal); c = t_ > c ? t_ : c + (t_ - c) * 0.08f; } while (0)
#ifdef HOST_BUILD
    double h0 = fundo_h0 = ter_now(), dt_;
#endif
    if (!win_ready) return 0;
    if (!n) { fatias = pedacos = 0; espera = vu1_active() && (n_ped_fila || longe_falta() > 0) ? espera + 1 : 0; }
    if (win_njobs && (fatias < (win_falta < 60.0f ? 12 : win_falta < 110.0f ? 6 : 0) || (win_falta < 40.0f && fatias < 24))) {      /* perto demais: antes de tudo */
        if (livre < c_ger && fatias >= 3) goto malhas;
        win_jobs_step(16, 24); fatias++;
        CUSTO(c_ger, 0.5f);
        return 1;
    }
malhas:
    if (vu1_active() && n_ped_fila) {
        int ja = ped_falta < 32.0f ? 8 : ped_falta < 50.0f ? 2 : espera > 5;      /* quantas vao mesmo sem caber: sem o chao perto fica um buraco */
        if (livre >= c_ped || pedacos < ja) {
            if (ped_monta(ped_fila[0][0], ped_fila[0][1]) || pre_ci < 0) { n_ped_fila--; ped_fila[0][0] = ped_fila[1][0]; ped_fila[0][1] = ped_fila[1][1]; }      /* pre_ci >= 0: falta parte dele */
            pedacos++; espera = 0;
            CUSTO(c_ped, 1.5f);
#ifdef HOST_BUILD
            dt_ = ter_now() - h0; ter_build_ms += dt_; if (dt_ > ter_build_max) ter_build_max = dt_;
#endif
            return 1;
        }
    } else if (vu1_active() && (livre >= c_longe || espera > 5) && longe_monta_uma()) { espera = 0; CUSTO(c_longe, 2.5f); return 1; }
    if (win_njobs && livre >= c_ger && fatias < 5) {
        win_jobs_step(16, 24); fatias++;
        CUSTO(c_ger, 0.5f);
        return 1;
    }
    if (!win_njobs && win_plants_sorted < win_nplants && livre >= c_ordem) { win_plants_sort(); CUSTO(c_ordem, 3.0f); return 1; }
    return 0;
#undef CUSTO
}

void world_draw_terrain(void)
{
    float V[12], bd[2] = { 1e9f, 1e9f }, ch_r;
    int ci, cj, a, miss = 0, bi[2] = { -1, -1 }, bj[2] = { -1, -1 }, wci, wcj, salto = 0;
    V3 cp0 = r_cam_pos();
    int nlights = r_light_count(), vu = vu1_active();
    float linv = inv_night();
    static V3 antes;
    static int comecou;
#ifdef HOST_BUILD
    double dbg_t0 = ter_now(), dbg_ensure = 0, dbg_build = 0, dbg_esc = 0;
    long dbg_vc0 = dbg_vert_color, dbg_qh0 = dbg_qheight;
    dbg_frame_no++; dbg_gen_verts_frame = dbg_gen_checks_frame = dbg_finish_frame = 0;
#endif
    r_view_matrix(V);
    memcpy(ee_V, V, sizeof(V));
    ee_linv = linv;
    ee_lampk = world_lamp_k() * linv;
    {   /* ate onde o chao vai em pedacos de 16 m (com o capim, as estradas e as pracas de verdade): com a memoria apertada ele cede o
           lugar aos poucos, e os quadrados do terreno de longe (longe.c) tapam o que faltar. No host mb = 0 (sem medida): nao encolhe */
        static float raio = CH_FAR_R;
        static int hold;
        float mb = plat_free_mb();
        if (ch_fail_pending) { ch_fail_pending = 0; raio -= 4.0f; hold = 180; }
        else if (mb > 0.0f && mb < 1.05f) { raio -= 0.5f; hold = 300; }
        else if (hold > 0) hold--;
        else if (mb > 1.35f) raio += 0.10f;
        raio = clampf(raio, CH_NEAR_R, CH_FAR_R);
        ch_r = raio;
    }
    {   /* a luz dos lampioes ou a escuridao mudaram de passo: as malhas com lampiao por perto precisam da luz nova */
        int lv = (int)(w_window_light * 16.0f + 0.5f), key;
        key = lv | (int)(r_night_amount() * 16.0f + 0.5f) << 8;
        lamp_lv = lv;
        if (key != lamp_key) {
            lamp_key = key;
            for (ci = 0; ci < WIN_CHUNKS; ci++) for (cj = 0; cj < WIN_CHUNKS; cj++) if (win_ch_lamp[ci][cj] == 2) win_ch_lamp[ci][cj] = 1;
            for (a = 0; a < PM_COUNT * 2; a++) if (prop_lit[a] == 2) prop_lit[a] = 1;
        }
    }
#ifdef HOST_BUILD
    { double t0_ = ter_now(), dt_; win_ensure(cp0.x, cp0.z); dt_ = ter_now() - t0_; dbg_ensure = dt_; ter_ensure_ms += dt_; if (dt_ > ter_ensure_max) ter_ensure_max = dt_; }
#else
    win_ensure(cp0.x, cp0.z);   /* a janela com as alturas e as plantas em volta da camera */
#endif
    terrain_lights();
    wci = (int)floorf((cp0.x - win_ox) / (CHUNK * W_CELL)); wcj = (int)floorf((cp0.z - win_oz) / (CHUNK * W_CELL));
    {   /* salto da camera (corte de cena, acordar na vila, carregar): o chao em volta dela tem que estar pronto neste quadro. No salto grande,
           ou no comeco do jogo, tambem solta as malhas do lugar antigo e monta o terreno de longe */
        float d = comecou ? dist2d(cp0.x, cp0.z, antes.x, antes.z) : 1e9f;
        salto = d > 40.0f; comecou = 1;
        for (ci = 0; ci < WIN_CHUNKS && salto; ci++)
            for (cj = 0; cj < WIN_CHUNKS; cj++)
                if (win_vu[ci][cj] >= 0 && (ci < wci - 5 || ci > wci + 5 || cj < wcj - 5 || cj > wcj + 5)) { vu1_mesh_free(win_vu[ci][cj]); win_vu[ci][cj] = -1; }
        for (ci = wci - 2 < 0 ? 0 : wci - 2; d > 8.0f && vu && ci < WIN_CHUNKS && ci <= wci + 2; ci++)
            for (cj = wcj - 2 < 0 ? 0 : wcj - 2; cj < WIN_CHUNKS && cj <= wcj + 2; cj++)
                while (win_vu[ci][cj] < 0 && !ped_monta(ci, cj) && pre_ci >= 0) {}
    }
    antes = cp0;
    /* entrada e saida das malhas: solta as de longe; das que faltam, as duas mais perto sao montadas no fim do quadro */
    for (ci = wci - 6 < 0 ? 0 : wci - 6; vu && ci < WIN_CHUNKS && ci <= wci + 6; ci++)
        for (cj = wcj - 6 < 0 ? 0 : wcj - 6; cj < WIN_CHUNKS && cj <= wcj + 6; cj++) {
            float dx = win_ox + ((float)ci + 0.5f) * CHUNK * W_CELL - cp0.x, dz = win_oz + ((float)cj + 0.5f) * CHUNK * W_CELL - cp0.z, d2 = dx * dx + dz * dz, mn, mx, cr = ch_r;
            if (d2 > ch_r * ch_r && d2 < 104.0f * 104.0f && ch_r >= CH_FAR_R &&          /* as pracas ficam prontas de mais longe (ver anda em longe.c) */
                world_tem_praca(floorf((cp0.x + dx - WORLD_MIN) / 32.0f) * 32.0f + WORLD_MIN, floorf((cp0.z + dz - WORLD_MIN) / 32.0f) * 32.0f + WORLD_MIN, 32.0f)) cr = 92.0f;
            if (win_vu[ci][cj] >= 0) {
                if (d2 > (cr + CH_KEEP) * (cr + CH_KEEP)) { vu1_mesh_free(win_vu[ci][cj]); win_vu[ci][cj] = -1; }
                continue;
            }
            if (d2 >= cr * cr || !win_chunk_ready(ci, cj)) continue;
            miss++;
            win_chunk_bounds(ci, cj, &mn, &mx);
            d2 = sqrtf(d2);
            if (!r_sphere_in_view(v3(cp0.x + dx, (mn + mx) * 0.5f, cp0.z + dz), 11.8f + (mx - mn) * 0.5f)) d2 += 26.0f;       /* os que aparecem primeiro */
            if (d2 < bd[0]) { bd[1] = bd[0]; bi[1] = bi[0]; bj[1] = bj[0]; bd[0] = d2; bi[0] = ci; bj[0] = cj; }
            else if (d2 < bd[1]) { bd[1] = d2; bi[1] = ci; bj[1] = cj; }
        }
#ifdef HOST_BUILD
    { double t0_ = ter_now();
#endif
    longe_escolhe(cp0, vu);
    if (salto && vu) longe_monta();
#ifdef HOST_BUILD
    dbg_esc = ter_now() - t0_; }
#endif
    /* os pedacos escolhidos */
    for (ci = wci - 6 < 0 ? 0 : wci - 6; ci < WIN_CHUNKS && ci <= wci + 6; ci++)
        for (cj = wcj - 6 < 0 ? 0 : wcj - 6; cj < WIN_CHUNKS && cj <= wcj + 6; cj++) {
            int gci = (int)(win_ox / (CHUNK * W_CELL)) + ci, gcj = (int)(win_oz / (CHUNK * W_CELL)) + cj, mesh, nb;
            float mn, mx, rad, ex, ez;
            V3 c;
            if (vu && (win_vu[ci][cj] < 0 || longe_ped(gci - PED0, gcj - PED0) != 1)) continue;
            win_chunk_bounds(ci, cj, &mn, &mx);
            c = v3(((float)(gci * CHUNK) + CHUNK * 0.5f) * W_CELL, (mn + mx) * 0.5f, ((float)(gcj * CHUNK) + CHUNK * 0.5f) * W_CELL);
            rad = 11.8f + (mx - mn) * 0.5f;
            if (!r_sphere_in_view(c, rad)) continue;
            if (!vu) {
                float d = dist2d(cp0.x, cp0.z, c.x, c.z);
                if (d - rad <= 56.0f) ped_ee(gci, gcj, V, nlights, linv, d);
                continue;
            }
            mesh = win_vu[ci][cj]; nb = vu1_mesh_batches(mesh);
            if (win_ch_lamp[ci][cj] == 1) { vu1_mesh_lamps(mesh, world_lamp_k(), LAMP_K); win_ch_lamp[ci][cj] = 2; }
            /* distancia ate a beirada do pedaco (nao ate o centro): a VU1 larga o triangulo que passa por tras da camera, e perto da divisa
               sobrava um buraco no chao, no canto de baixo da tela */
            ex = fabsf(cp0.x - c.x) - 8.0f; ez = fabsf(cp0.z - c.z) - 8.0f;
            if (ex > 6.0f || ez > 6.0f || nb <= 0 || !vu1_room(nb * 3)) {
#ifdef HOST_BUILD
                ter_vu++;
#endif
                vu1_draw_static(mesh);
                continue;
            }
            /* perto da camera: cada lote que fica bem na frente do plano de perto vai pela VU1; so os que encostam na camera ou saem muito
               pelos lados vao pelo EE (que recorta) */
            {
                int bb, begun = 0;
#ifdef HOST_BUILD
                ter_near++;
#endif
                for (bb = 0; bb < nb; bb++) {
                    const float *sp = vu1_batch_sphere(mesh, bb);
                    float r = sp[3] * 1.05f;
                    float vx = V[0] * sp[0] + V[1] * sp[1] + V[2] * sp[2] + V[3];
                    float vy = V[4] * sp[0] + V[5] * sp[1] + V[6] * sp[2] + V[7];
                    float vz = V[8] * sp[0] + V[9] * sp[1] + V[10] * sp[2] + V[11];
                    if (!r_view_sphere_visible(vx, vy, vz, r)) continue;        /* fora da tela */
                    if (vz - r > 1.2f && fabsf(vx) + r < 3.0f * (vz - r) && fabsf(vy) + r < 3.0f * (vz - r)) {
                        if (!begun) { vu1_begin_static(); begun = 1; }
                        vu1_draw_batch(mesh, bb);
                    } else near_batch(mesh, bb, V, &begun, 1);
                }
            }
        }
    longe_desenha();
    if (!vu) return;
    /* os que faltam sao montados depois, no trabalho de fundo (world_fundo), do mais perto para o mais longe */
    n_ped_fila = 0; ped_falta = bd[0];
    for (a = 0; a < 2 && bi[a] >= 0; a++) { ped_fila[a][0] = bi[a]; ped_fila[a][1] = bj[a]; n_ped_fila++; }
#ifdef HOST_BUILD
    ter_miss += miss;
    if (bi[0] >= 0 && bd[0] < ter_perto) ter_perto = bd[0];
    if (win_njobs && win_falta < ter_borda) ter_borda = win_falta;
    if (getenv("TERSTAT") && ++ter_frames % 300 == 0) {
        int nn, nd, nf; longe_numeros(&nn, &nd, &nf);
        fprintf(stderr, "TERSTAT 300q: pedacos %.1f perto %.1f, faltando %.1f/q, montagem %.3f (pico %.3f) ms/q, janela %.3f (pico %.3f) ms/q, raio %.0f, longe %d nos, %d desenhados, faltam %d, mais perto: malha %.0f m, terreno %.0f m\n",
                ter_vu / 300.0, ter_near / 300.0, ter_miss / 300.0, ter_build_ms / 300.0, ter_build_max, ter_ensure_ms / 300.0, ter_ensure_max, ch_r, nn, nd, nf, ter_perto, ter_borda);
        ter_perto = ter_borda = 999.0f;
        ter_vu = ter_near = ter_miss = 0; ter_build_ms = ter_ensure_ms = ter_build_max = ter_ensure_max = 0;
    }
    if (getenv("TERWORST")) {
        double tot = ter_now() - dbg_t0, lim = atof(getenv("TERWORST"));
        static double worst;
        if (tot > worst) worst = tot;
        if (tot > lim)
            fprintf(stderr, "TERWORST q%ld tot %.3f ensure %.3f build %.3f escolha %.3f cam %.0f,%.0f win %.0f,%.0f miss %d jobs %d genv %d genc %d "
                            "vertcol %ld qheight %ld shift %ld reset %ld finish %d pior %.3f\n",
                    dbg_frame_no, tot, dbg_ensure, dbg_build, dbg_esc, cp0.x, cp0.z, win_ox, win_oz, miss, win_njobs,
                    dbg_gen_verts_frame, dbg_gen_checks_frame, dbg_vert_color - dbg_vc0, dbg_qheight - dbg_qh0,
                    dbg_frame_no - dbg_shift_frame, dbg_frame_no - dbg_reset_frame, dbg_finish_frame, worst);
    }
#endif
}

/* ---------- modelos importados ---------- */
/* posicao, giro em y (como r_local), inclinacao para o lado, escala e espelho -> matriz modelo -> mundo */
static void inst_matrix(float *M, float x, float y, float z, float yaw, float tilt, float s, float mir)
{
    float c = cosf(yaw) * s, sn = sinf(yaw) * s, ct = 1.0f, st = 0.0f;
    if (tilt != 0.0f) { ct = cosf(tilt); st = sinf(tilt); }
    M[0] = c * ct * mir;   M[1] = -c * st;  M[2] = sn;  M[3] = x;
    M[4] = s * st * mir;   M[5] = s * ct;   M[6] = 0;   M[7] = y;
    M[8] = -sn * ct * mir; M[9] = sn * st;  M[10] = c;  M[11] = z;
}

/* mundo -> camera por cima da matriz do modelo */
static void inst_view(float *MV, const float *M)
{
    float V[12];
    int i, j;
    r_view_matrix(V);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            MV[i * 4 + j] = V[i * 4] * M[j] + V[i * 4 + 1] * M[4 + j] + V[i * 4 + 2] * M[8 + j] + (j == 3 ? V[i * 4 + 3] : 0.0f);
}

/* malha da VU1 com a matriz da instancia: longe da camera, inteira; perto, cada lote que fica todo na frente dela (e dentro da banda
   de guarda) vai pela VU1 e so o que a cruza passa pelo EE. dentro: a camera entrou no modelo (casa). 0 = nao deu (sem malha ou
   sem espaco no pacote) */
static int vu_model(int vu, const float *MV, float s, float d, float radius, int mir, int dentro)
{
    int nb, b, begun = 0;
    if (!vu1_active() || vu < 0) return 0;
    if (d > radius * s + 3.5f) {
        vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0);
        vu1_draw_skinned(vu);
        return 1;
    }
    nb = vu1_mesh_batches(vu);
    if (nb <= 0 || !vu1_room(nb * 3)) return 0;
    for (b = 0; b < nb; b++) {
        const float *sp = vu1_batch_sphere(vu, b);
        float r = sp[3] * s, z0;
        float vx = MV[0] * sp[0] + MV[1] * sp[1] + MV[2] * sp[2] + MV[3];
        float vy = MV[4] * sp[0] + MV[5] * sp[1] + MV[6] * sp[2] + MV[7];
        float vz = MV[8] * sp[0] + MV[9] * sp[1] + MV[10] * sp[2] + MV[11];
        if (!r_view_sphere_visible(vx, vy, vz, r)) continue;     /* fora da tela: nem VU1 nem EE */
        z0 = vz - r;
        if (z0 > R_NEAR * 1.6f && fabsf(vx) + r < 3.6f * z0 && fabsf(vy) + r < 3.6f * z0) {
            if (dentro && batch_back(vu, b, MV, mir)) continue;                /* parede vista por dentro */
            if (!begun) { vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0); begun = 1; }
            vu1_draw_batch(vu, b);
        } else {
            int tex = vu1_batch_tex(vu, b);
            /* folhas encostando na camera somem (como entrar na moita); a copa por cima dela continua */
            if (tex >= TX_LEAVES && tex <= TX_BUSHLEAF && z0 <= R_NEAR * 1.6f && vx * vx + vy * vy + vz * vz < (r + 0.3f) * (r + 0.3f)) continue;
            if (dentro) ee_batch(vu, b, MV, mir); else near_batch(vu, b, MV, &begun, 0);
        }
    }
    return 1;
}

/* arvore, pedra, toco ou arbusto; lodd = distancia da troca perto/longe */
static void draw_nature(int type, int model, float ox, float oy, float oz, float yaw, float s, float d, float lodd)
{
    int idx = model * 2 + (d > lodd), k, q;
    const TreeLod *t = TREE_LOD(idx);
    float M[12], MV[12];
    inst_matrix(M, ox, oy + (type == OB_PINE ? -0.15f : type == OB_ROCK ? -0.25f * s : -0.03f), oz, yaw, 0.0f, s, 1.0f);
    inst_view(MV, M);
    if (vu_model(tree_vu[idx], MV, s, d, t->radius, 0, 0)) return;
    for (k = 0; k + 2 < t->nverts; k += 3) {
        VV vv[3];
        for (q = 0; q < 3; q++) {
            const float *v = t->v + (k + q) * 8;
            view_pt(&vv[q], MV, v[0], v[1], v[2]);
            vv[q].r = v[3]; vv[q].g = v[4]; vv[q].b = v[5]; vv[q].u = v[6]; vv[q].v = v[7];
            r_vv_prep(&vv[q]);
        }
        r_tri_view_tex(&vv[0], &vv[1], &vv[2], t->tex[k / 3]);
    }
}

/* casa ou objeto inteiro pelo EE (PC, ou a malha da VU1 que ainda nao veio) */
static void ee_prop(int idx, const float *MV, int mir)
{
    const PropLod *t = PROP_LOD(idx);
    float esc = PROP_ESC(idx >> 1);
    int f, k, i = 0, n = t->nq + t->nt;
    float lk = world_lamp_k() * inv_night(), lg = LAMP_K * inv_night();
    for (f = 0; f < n; f++) {
        VV vv[4];
        int nv = f < t->nq ? 4 : 3, tex = PROP_TEX(t->tex[f]);
        for (k = 0; k < nv; k++, i++) {
            const short *p = t->pos + i * 3, *u = t->uv + i * 2;
            const unsigned char *c = t->col + i * 4;
            view_pt(&vv[k], MV, (float)p[0] * esc, (float)p[1] * esc, (float)p[2] * esc);
            vv[k].r = c[0]; vv[k].g = c[1]; vv[k].b = c[2];
            if (c[3]) add_lamp(&vv[k], PROP_LUZ(t->tex[f], c[3]), t->tex[f] & 0x80 ? lg : lk);
            vv[k].u = (float)u[0] * PROP_SCALE; vv[k].v = (float)u[1] * PROP_SCALE;
            r_vv_prep(&vv[k]);
        }
        ee_tri(&vv[0], &vv[1], &vv[2], tex, mir);
        if (nv == 4) ee_tri(&vv[0], &vv[2], &vv[3], tex, mir);
    }
}

/* malha compacta -> VU1 */
static int prop_mesh(int idx)
{
    static const unsigned char two[6] = { 0, 1, 2, 0, 2, 3 };
    const PropLod *t = PROP_LOD(idx);
    float esc = PROP_ESC(idx >> 1);
    int f, k, base = 0, n = t->nq + t->nt;
    if (!n || !vu1_ready() || !vu1_mesh_begin2(t->nq * 2 + t->nt)) return -1;
    vu1_mesh_compact(0.0f, 0.0f, 0.0f, esc);
    for (f = 0; f < n; f++) {
        int kind = vu1_tex_static(PROP_TEX(t->tex[f]));
        if (f >= t->nq) vu1_mesh_tri(kind);
        else if (kind) vu1_mesh_quad(kind);
        else { vu1_mesh_tri(0); vu1_mesh_tri(0); }
    }
    if (!vu1_mesh_layout()) return -1;
    for (f = 0; f < n; f++) {
        int tex = PROP_TEX(t->tex[f]), nv = f < t->nq ? 4 : 3, m = nv == 4 && !vu1_tex_static(tex) ? 6 : nv;
        for (k = 0; k < m; k++) {
            int i = base + (m == 6 ? two[k] : k);
            const short *p = t->pos + i * 3, *u = t->uv + i * 2;
            const unsigned char *c = t->col + i * 4;
            vu1_mesh_vertex_lamp((float)p[0] * esc, (float)p[1] * esc, (float)p[2] * esc, c[0], c[1], c[2],
                                 (float)u[0] * PROP_SCALE, (float)u[1] * PROP_SCALE, tex, PROP_LUZ(t->tex[f], c[3]));
        }
        base += nv;
    }
    return vu1_mesh_end();
}

/* as versoes de perto (as casas passam de 200 KB) so ficam na memoria enquanto ha uma por perto; as de longe, sempre */
#define PROP_IN  10.0f       /* m antes da troca perto/longe */
#define PROP_OUT 26.0f
static void prop_stream(V3 cp)
{
    static V3 last;
    static int wait_;
    float best[PM_COUNT], jump = dist2d(cp.x, cp.z, last.x, last.z);
    int i, k, n = jump > 30.0f ? 6 : 1;            /* depois de um salto, varias de uma vez */
    last = cp;
    if (!vu1_ready()) return;
    for (k = 0; k < PM_COUNT; k++) best[k] = 1e9f;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float d;
        if (nature(o->type) || (o->type == OB_FIRE && !IS_CAMPFIRE(o)) || SEM_MODELO(o) || fabsf(o->x - cp.x) > 60.0f || fabsf(o->z - cp.z) > 60.0f) continue;
        d = dist2d(o->x, o->z, cp.x, cp.z) - prop_info[o->model].lod;
        if (d < best[o->model]) best[o->model] = d;
    }
    for (k = 0; k < PM_COUNT; k++)
        if (prop_vu[k * 2] >= 0 && best[k] > PROP_OUT && k != PM_CASTELO) { vu1_mesh_free(prop_vu[k * 2]); prop_vu[k * 2] = -1; }
    if (wait_ > 0) { wait_--; return; }
    for (; n > 0; n--) {
        int w = -1;
        for (k = 0; k < PM_COUNT; k++)
            if (prop_vu[k * 2] < 0 && PROP_LOD(k * 2)->nq + PROP_LOD(k * 2)->nt > 0 && best[k] < PROP_IN && (w < 0 || best[k] < best[w])) w = k;
        if (w < 0) return;
        prop_vu[w * 2] = prop_mesh(w * 2);
        prop_lit[w * 2] = 1;
        if (prop_vu[w * 2] < 0) { wait_ = 90; return; }       /* nao coube: tenta de novo daqui a 3 s */
        best[w] = 1e9f;
    }
}

/* a camera esta dentro (ou colada na parede) de uma construcao? */
static int cam_inside(const Obj *o)
{
    const PropInfo *p = &prop_info[o->model];
    V3 c = r_cam_pos();
    float cs, sn, dx = c.x - o->x, dz = c.z - o->z;
    if (dx * dx + dz * dz > 49.0f || c.y > o->y + p->camtop) return 0;
    if (p->hz < 1.0f) return p->hx > 0.9f && p->hz <= 0.0f && dx * dx + dz * dz < (p->hx + 0.5f) * (p->hx + 0.5f);     /* forja, poco, banca */
    cs = cosf(o->yaw); sn = sinf(o->yaw);
    return fabsf(dx * cs - dz * sn) < p->hx * o->s + 0.7f && fabsf(dx * sn + dz * cs) < p->hz * o->s + 0.7f;
}

#define CAST_BLOCOS 190.0f
static void draw_prop(const Obj *o, float d)
{
    int far_ = o->model == PM_CASTELO ? d < CAST_BLOCOS : d > prop_info[o->model].lod, idx, vu;      /* o castelo inteiro: "perto" e o de poucos blocos, para muito longe */
    float M[12], MV[12];
    if (!far_ && vu1_active() && prop_vu[o->model * 2] < 0) far_ = 1;           /* a de perto ainda nao veio */
    idx = o->model * 2 + far_;
    if (!PROP_LOD(idx)->nq && !PROP_LOD(idx)->nt) return;                      /* nao aparece de longe */
    inst_matrix(M, o->x, o->y, o->z, o->yaw, o->tilt, o->s, o->mir);
    inst_view(MV, M);
    vu = prop_vu[idx];
    if (vu >= 0 && prop_lit[idx] == 1) { vu1_mesh_lamps(vu, world_lamp_k(), LAMP_K); prop_lit[idx] = 2; }
    if (vu_model(vu, MV, o->s, d, PROP_LOD(idx)->radius, o->mir < 0.0f, cam_inside(o))) return;
    ee_prop(idx, MV, o->mir < 0.0f);
}

void world_set_campfires(int lit) { camp_lit = lit; }

/* fogos acesos (posicao da base; 0 = forja, 1 a 3 = fogueira: cabana, estrela, caldeirao) e chamines das casas perto de (px, pz) */
int world_fires(float px, float pz, float range, V3 *pos, int *kind, int max)
{
    int i, n = 0;
    for (i = 0; i < w_nobjs && n < max; i++) {
        const Obj *o = &w_objs[i];
        if (o->type != OB_FIRE || dist2d(o->x, o->z, px, pz) > range) continue;
        if (IS_CAMPFIRE(o) && !camp_lit) continue;
        pos[n] = v3(o->x, o->y, o->z);
        kind[n++] = IS_CAMPFIRE(o) ? 1 + o->model - PM_FIRE_CABANA : 0;
    }
    return n;
}

int world_chimneys(float px, float pz, float range, V3 *pos, int max)
{
    int i, n = 0;
    for (i = 0; i < w_nobjs && n < max; i++) {
        const Obj *o = &w_objs[i];
        const float *ch;
        if ((o->type != OB_HOUSE && o->type != OB_TAVERN) || dist2d(o->x, o->z, px, pz) > range) continue;
        ch = PROP_CHAMINE(o->model);
        if (ch[1] >= 0.0f) pos[n++] = obj_point(o, ch[0], ch[1], ch[2]);
    }
    return n;
}

#define LAMP_CAM_R 0.8f
int world_cam_block(int i, float *r, float *top)
{
    const Obj *o = &w_objs[i];
    const PropInfo *p;
    if (o->type == OB_ROCK) { *r = 0.95f * o->s; *top = 1.15f * o->s; return 1; }
    if (o->type == OB_STUMP) { *r = 0.6f; *top = 0.75f; return 1; }
    if (nature(o->type) || o->type == OB_FIRE || o->type == OB_BLOCK) return 0;
    p = &prop_info[o->model];
    *r = p->camr * o->s; *top = p->camtop * o->s;
    return p->camr <= 0.0f ? 0 : p->hz > 0.0f ? 2 : 1;
}

/* lampioes pendurados nas casas e nos postes: a camera para antes de encostar neles (colada num, ele tapava meia tela).
   p: de onde sai o braco da camera; dir: direcao dele; devolve o comprimento que pode ter */
float world_cam_lamps(int i, V3 p, V3 dir, float dist)
{
    const Obj *o = &w_objs[i];
    int k;
    if (nature(o->type) || o->type == OB_FIRE || SEM_MODELO(o)) return dist;
    for (k = 0; k < 4 && PROP_LAMP(o->model, k)[1] >= 0.0f; k++) {
        const float *l = PROP_LAMP(o->model, k);
        V3 e = v3sub(obj_point(o, l[0], l[1], l[2]), p);
        float t = v3dot(e, dir), d2 = v3dot(e, e) - t * t, r2 = LAMP_CAM_R * LAMP_CAM_R - d2, r;
        if (t < 0.0f || r2 <= 0.0f) continue;
        r = sqrtf(r2);
        if (dist > t + r && d2 > 0.09f) continue;              /* ela ja fica bem atras dele, e ele nao tapa o heroi */
        if (t - r < dist) dist = t - r > 0.7f ? t - r : 0.7f;
    }
    return dist;
}

/* distancia, de (x, z) na direcao (dx, dz), ate a parede do objeto retangular i (1e9 = nao cruza) */
float world_cam_wall(int i, float x, float z, float dx, float dz)
{
    const Obj *o = &w_objs[i];
    const PropInfo *p = &prop_info[o->model];
    float c = cosf(o->yaw), s = sinf(o->yaw), ex = x - o->x, ez = z - o->z, t0 = -1e9f, t1 = 1e9f;
    float a[2], d[2], h[2];
    int k;
    a[0] = ex * c - ez * s; a[1] = ex * s + ez * c;
    d[0] = dx * c - dz * s; d[1] = dx * s + dz * c;
    h[0] = p->hx * o->s + 0.2f; h[1] = p->hz * o->s + 0.2f;
    for (k = 0; k < 2; k++) {
        float u, v;
        if (fabsf(d[k]) < 1e-5f) { if (fabsf(a[k]) > h[k]) return 1e9f; continue; }
        u = (-h[k] - a[k]) / d[k]; v = (h[k] - a[k]) / d[k];
        if (u > v) { float w = u; u = v; v = w; }
        if (u > t0) t0 = u;
        if (v < t1) t1 = v;
    }
    return t0 > t1 || t1 < 0.0f ? 1e9f : t0 > 0.0f ? t0 : 0.0f;
}

/* a camera entrou debaixo do telhadinho do poco ou do toldo da barraca? Ele some enquanto isso: sobravam lascas dele na frente dela */
static int cam_under(const Obj *o, V3 cp)
{
    float hx, hz, top, c, s, ex = cp.x - o->x, ez = cp.z - o->z;
    if (o->model == PM_WELL) { hx = 1.50f; hz = 1.20f; top = 2.9f; }
    else if (o->model == PM_STALL) { hx = 1.55f; hz = 1.00f; top = 2.6f; }
    else return 0;
    if (nature(o->type) || fabsf(ex) > 2.5f || fabsf(ez) > 2.5f || cp.y > o->y + top) return 0;
    c = cosf(o->yaw); s = sinf(o->yaw);
    return fabsf(ex * c - ez * s) < hx * o->s && fabsf(ex * s + ez * c) < hz * o->s;
}

#define CAST_INTEIRO 105.0f
void world_draw_objects(void)
{
    int i, inteiro;
    float fx, fz;
    V3 cp = r_cam_pos();
    prop_stream(cp);
    inteiro = dist2d(cp.x, cp.z, CAST_X, CAST_Z) > CAST_INTEIRO;
    { float V[12]; r_view_matrix(V); fx = V[8]; fz = V[10]; }
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float bound, d;
        V3 c;
        int lit;
        if (SEM_MODELO(o) || (o->type == OB_FIRE && !IS_CAMPFIRE(o))) continue;
        if (o->type == OB_PROP && o->model >= PM_CAST_TORRE) { if ((o->model == PM_CASTELO) != inteiro) continue; }      /* o castelo: peca por peca ou, de longe, inteiro */
        else {
            float dx = o->x - cp.x, dz = o->z - cp.z, lim = o->type == OB_HOUSE || o->type == OB_TAVERN ? 500.0f : 190.0f;       /* nenhum objeto solto passa disso */
            if (fabsf(dx) > lim || fabsf(dz) > lim || dx * fx + dz * fz < -14.0f) continue;
        }
        if (nature(o->type)) {
            bound = 1.2f * (o->s > 1.0f ? o->s : 1.0f);
            c = v3(o->x, o->y + bound * 0.6f, o->z);
        } else {    /* esfera em volta do modelo */
            const PropLod *t = PROP_LOD(o->model * 2 + (o->model == PM_CASTELO));      /* o castelo inteiro so tem a versao de longe */
            float h = t->height * o->s * 0.5f, r = t->radius * o->s;
            bound = sqrtf(h * h + r * r);
            c = v3(o->x, o->y + h, o->z);
            if (o->model == PM_PAS) { w_objs[i].tilt = w_tempo * 0.55f; c = v3(o->x, o->y, o->z); bound = r; }      /* as pas giram em volta do eixo */
        }
        d = r_view_dist(c);
        if ((o->type != OB_PROP || o->model != PM_CASTELO) && d - bound > (o->type == OB_HOUSE || o->type == OB_TAVERN ? 420.0f : 34.0f + bound * 30.0f)) continue;      /* o que ficaria com poucos pixels */
        if (!r_sphere_in_view(c, bound) || cam_under(o, cp)) continue;
        r_fog_at(d);
        /* casas, taverna e lampioes ja tem a propria luz por vertice */
        lit = !nature(o->type) && PROP_LAMP(o->model, 0)[1] >= 0.0f ? 0 : r_firelight_begin(c, bound);
        if (nature(o->type)) draw_nature(o->type, o->model, o->x, o->y, o->z, o->yaw, o->s, d, 15.0f);
        else draw_prop(o, d);
        if (lit) r_firelight_end();
    }
    r_fog_at(0.0f);
}

/* arvores, arbustos e pedras: modelo 3D perto da camera, impostor (sprite do atlas) mais longe. A distancia do modelo se ajusta sozinha: no
   meio da mata fechada ela encolhe para o quadro nao pesar; no campo aberto ela cresce. Uma a uma so onde o chao vai em pedacos ou em
   quadrados de 32 m; dali em diante sao conjuntos de arvores guardados em cada quadrado do terreno de longe */
#define PL_LONGE 135.0f
#define MAX_LISTA 90
static float plant_model_d = 26.0f;
static int plants_models, plants_sprites;
static float pl_longe = PL_LONGE;
static void draw_one_plant(const Plant *p, V3 cp, int *models, int *sprites)
{
    float sc = (float)p->s / 128.0f, x = win_ox + (float)p->x / 64.0f, y = (float)p->y / 64.0f, z = win_oz + (float)p->z / 64.0f, S, d;
    int tree = p->flags & 1, cell, lit;
    V3 c;
    if (fabsf(x - cp.x) > pl_longe || fabsf(z - cp.z) > pl_longe) return;
    if (p->flags & 2) {                                  /* pedra: sempre o modelo */
        const TreeLod *t = TREE_LOD(p->model * 2);
        float r = fmaxf(t->radius, t->height) * sc;
        c = v3(x, y + t->height * sc * 0.4f, z);
        d = r_view_dist(c);
        if (d - r > (p->model >= TM_SEIXO1 ? 44.0f : 12.0f + r * 38.0f) || !r_sphere_in_view(c, r)) return;
        r_fog_at(d);
        lit = r_firelight_begin(c, r);
        draw_nature(OB_ROCK, p->model, x, y, z, (float)p->yaw * (6.2831853f / 256.0f), sc, d, p->model >= TM_SEIXO1 ? 12.0f : p->model >= TM_PEDRA1 ? 26.0f : 11.0f);
        if (lit) r_firelight_end();
        return;
    }
    cell = !tree ? 3 : p->model >= TM_FRONDE1 ? p->model - TM_FRONDE1 : 2;
    S = tex_imp_info[cell][0] * sc * (p->model == TM_PINE2 ? 0.80f : 1.0f);
    c = v3(x, y + S * 0.5f, z);
    d = r_view_dist(c);
    if (!tree && d > 46.0f) return;
    if (!r_sphere_in_view(c, S * 0.62f)) return;
    if (tree ? d < plant_model_d : d < 10.0f) {
        r_fog_at(d);
        lit = r_firelight_begin(c, S * 0.5f);
        draw_nature(tree ? OB_PINE : OB_BUSH, p->model, x, y, z, (float)p->yaw * (6.2831853f / 256.0f), sc, d, tree ? 12.0f : 7.0f);
        if (lit) r_firelight_end();
        *models += tree;
    } else {
        float sx, sy, hw, hh, q, fog, by = y + (tree ? -0.15f : -0.03f) + tex_imp_info[cell][1] * sc;
        if (!r_billboard(v3(x, by + S * 0.5f, z), S * 0.5f, S * 0.5f, &sx, &sy, &hw, &hh, &q, &fog)) return;
        plat_tree_sprite(sx, sy, hw, hh, q, cell | (p->yaw & 1 ? 8 : 0), (int)((float)tex_imp_shade * (1.0f - 0.8f * r_night_amount())), fog, hh < 20.0f);
        (*sprites)++;
    }
}
void world_draw_plants(void)
{
    V3 cp = r_cam_pos();
    int i0 = (int)floorf((cp.x - PL_LONGE - win_ox) / PG_CELL), i1 = (int)floorf((cp.x + PL_LONGE - win_ox) / PG_CELL);
    int j0 = (int)floorf((cp.z - PL_LONGE - win_oz) / PG_CELL), j1 = (int)floorf((cp.z + PL_LONGE - win_oz) / PG_CELL), i, j, k;
    int models = 0, sprites = 0, pi0 = (int)((win_ox - WORLD_MIN) / PG_CELL), pj0 = (int)((win_oz - WORLD_MIN) / PG_CELL), vu = vu1_active();
    if (!win_ready) return;
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i1 > WIN_CHUNKS - 1) i1 = WIN_CHUNKS - 1;
    if (j1 > WIN_CHUNKS - 1) j1 = WIN_CHUNKS - 1;
    for (i = i0; i <= i1; i++)
        for (j = j0; j <= j1; j++) {
            int c0 = win_pg_start[i * WIN_CHUNKS + j], c1 = win_pg_start[i * WIN_CHUNKS + j + 1];
            float mn, mx;
            if (c0 == c1 || (vu && !longe_ped(pi0 + i, pj0 + j))) continue;
            win_chunk_bounds(i, j, &mn, &mx);
            if (!r_sphere_in_view(v3(win_ox + ((float)i + 0.5f) * PG_CELL, (mn + mx) * 0.5f + 4.5f, win_oz + ((float)j + 0.5f) * PG_CELL), 11.4f + (mx - mn) * 0.5f + 7.0f)) continue;
            for (k = c0; k < c1; k++) draw_one_plant(&win_plants[k], cp, &models, &sprites);
        }
    for (k = win_plants_sorted; k < win_nplants; k++)   /* faixa ainda gerando */
        if (!vu || longe_ped(pi0 + win_plants[k].x / 1024, pj0 + win_plants[k].z / 1024)) draw_one_plant(&win_plants[k], cp, &models, &sprites);
    pl_longe = 280.0f;
    for (k = 0; k < n_fixas; k++) {
        Plant q;
        float dx = fixas[k].x - win_ox, dz = fixas[k].z - win_oz;
        if (dx < 0.0f || dz < 0.0f || dx > 1000.0f || dz > 1000.0f) continue;
        memset(&q, 0, sizeof(q));
        q.x = (unsigned short)(dx * 64.0f); q.z = (unsigned short)(dz * 64.0f); q.y = (short)(fixas[k].y * 64.0f);
        q.s = (unsigned char)(fixas[k].s * 128.0f); q.model = (unsigned char)fixas[k].model; q.yaw = fixas[k].yaw; q.flags = 1;
        draw_one_plant(&q, cp, &models, &sprites);
    }
    pl_longe = PL_LONGE;
    r_fog_at(0.0f);
    /* mata fechada: menos arvores em 3D; campo aberto: mais */
    if (models > 22 && plant_model_d > 14.0f) plant_model_d -= 0.15f;
    else if (models < 14 && plant_model_d < 24.0f) plant_model_d += 0.15f;
    if (vu) {                                           /* os conjuntos */
        static const Conj *lista[MAX_LISTA];
        static int qt[MAX_LISTA];
        int n = longe_conjuntos(lista, qt, MAX_LISTA), sombra = (int)((float)tex_imp_shade * (1.0f - 0.8f * r_night_amount()));
        for (i = 0; i < n; i++)
            for (k = 0; k < qt[i]; k++) {
                const Conj *t = &lista[i][k];
                float hh = (float)t->s * (0.5f / 8.0f), hw = (float)(t->t >> 2) * 0.5f, sx, sy, w, h, q, fog;
                V3 c = v3(WORLD_MIN + (float)t->x / 16.0f, (float)t->y / 16.0f + hh - 0.7f, WORLD_MIN + (float)t->z / 16.0f);
                if (!r_sphere_in_view(c, hw + hh * 0.3f) || !r_billboard(c, hw, hh, &sx, &sy, &w, &h, &q, &fog)) continue;
                plat_tree_sprite(sx, sy, w, h, q, 4 | (t->t & 1) | (t->t & 2 ? 8 : 0), sombra, fog, h < 24.0f);
                sprites++;
            }
    }
    plants_models = models;
    plants_sprites = sprites;
#ifdef HOST_BUILD
    if (getenv("PEDRAS")) {                               /* x0,z0,x1,z1: as pedras que nasceram ali */
        float r[4];
        static int ja;
        if (!ja && sscanf(getenv("PEDRAS"), "%f,%f,%f,%f", &r[0], &r[1], &r[2], &r[3]) == 4)
            for (k = 0; k < win_nplants; k++) {
                const Plant *p = &win_plants[k];
                float x = win_ox + (float)p->x / 64.0f, z = win_oz + (float)p->z / 64.0f;
                if (!(p->flags & 2) || x < r[0] || z < r[1] || x > r[2] || z > r[3]) continue;
                ja = 1; fprintf(stderr, "pedra %.1f %.1f y %.2f esc %.2f modelo %d\n", x, z, (float)p->y / 64.0f, (float)p->s / 128.0f, p->model);
            }
    }
    if (getenv("PLANTSTAT")) fprintf(stderr, "arvores: %d em 3D, %d impostores, 3D ate %.1f m; %d plantas na janela\n", models, sprites, plant_model_d, win_nplants);
#endif
}

void world_plants_stats(int *models, int *sprites, float *model_d)
{
    *models = plants_models; *sprites = plants_sprites; *model_d = plant_model_d;
}
