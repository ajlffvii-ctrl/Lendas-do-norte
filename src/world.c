/* Lendas do Norte - terreno procedural, objetos do cenario e colisao */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "world.h"
#include "render.h"
#include "vu1.h"
#include "tex.h"
#include "platform.h"
#include "trees.h"
#include "props.h"
#include "road.h"

#define T_UV 0.42f     /* repeticoes da textura do solo por metro */

#define NV (W_CELLS + 1)
#define CHUNK 8
#define NCH (W_CELLS / CHUNK)

/* altura em 1 byte: ate 10 m em passos de 1/16 m (todo o terreno de jogo, igual a antes); de 10 m a 60 m
   (a cordilheira da borda) em passos que crescem ate ~1,2 m */
static int camp_lit = 1;          /* fogueiras dos acampamentos acesas (so a noite; game.c decide) */
static unsigned char hgt[NV][NV];
static float hgt_lut[256];
#define HGT(i,j) (hgt_lut[hgt[i][j]])
static void hgt_lut_init(void)
{
    int v;
    for (v = 0; v < 256; v++)
        hgt_lut[v] = v < 192 ? (float)v * 0.0625f - 2.0f : 10.0f + 50.0f * powf((float)(v - 192) / 63.0f, 1.5f);
}
static unsigned char hgt_enc(float h)
{
    float hh;
    if (h < 10.0f) { hh = (h + 2.0f) * 16.0f; return (unsigned char)(hh < 0 ? 0 : hh > 191 ? 191 : hh); }
    hh = 192.0f + powf((h - 10.0f) / 50.0f, 1.0f / 1.5f) * 63.0f + 0.5f;
    return (unsigned char)(hh > 255 ? 255 : hh);
}
static unsigned short vcol[NV][NV]; /* RGB565 */
static Col vcol_get(int i,int j){unsigned s=vcol[i][j];return col(((s>>11)&31)*255/31,((s>>5)&63)*255/63,(s&31)*255/31);}
static void vcol_set(int i,int j,Col c){vcol[i][j]=(unsigned short)(((int)c.r*31/255<<11)|((int)c.g*63/255<<5)|((int)c.b*31/255));}
static unsigned char vtex[NV][(NV + 1) / 2]; /* tipo de solo, 2 por byte */
#define VT_LISO 15     /* grama sem capim por cima (debaixo das estradas, do calcamento e dos caminhos) */
static int vtex_get(int i,int j){return (vtex[i][j/2] >> ((j&1)*4)) & 15;}
static int ground_tex(int i,int j){int t=vtex_get(i,j);return t==VT_LISO?TX_GRASS:t;}
static void vtex_set(int i,int j,int t){vtex[i][j/2] = (unsigned char)((vtex[i][j/2] & (j&1?15:240)) | (t << ((j&1)*4)));}
/* alturas das faixas de terra das estradas e dos acampamentos por cima do terreno */
#define LIFT_BED  0.030f
#define LIFT_EDGE 0.036f
#define LIFT_RUT  0.042f
static float ch_minh[NCH][NCH], ch_maxh[NCH][NCH];
static unsigned char ch_lamp[NCH][NCH];   /* 0 = longe dos lampioes; senao 1 (a malha ainda nao tem a luz certa) ou 2 (tem) */
static int tree_vu[TREE_NMODELS * 2];   /* malha da VU1 de cada modelo da natureza (perto, longe) */
static int prop_vu[PM_COUNT * 2];       /* malha da VU1 das casas e objetos: as de perto vem e vao (prop_stream) */
static unsigned char prop_lit[PM_COUNT * 2];   /* luz dos lampioes na malha: 0 nao tem, 1 falta escrever, 2 certa */
static int ch_vu[NCH][NCH];   /* malha da VU1 de cada pedaco de terreno */

Obj w_objs[MAX_OBJS];
int w_nobjs;

/* ---------- vegetacao: arvores e arbustos em registros de 10 bytes, numa grade de 16 m ----------
   (um Obj tem 72 bytes; com milhares de arvores nao caberia na memoria) */
typedef struct {
    unsigned short x, z;           /* posicao em 1/64 m */
    short y;                       /* altura do chao em 1/64 m */
    unsigned char yaw, s;          /* giro (256 = volta inteira) e escala (1/128) */
    unsigned char model, flags;    /* TM_*; bit 0 = arvore (tronco colide) */
} Plant;
#define PG_N 64                    /* 1024 m / 16 m: a mesma grade dos pedacos de terreno */
#define PG_CELL 16.0f
static Plant *plants;
static int n_plants;
static int pg_start[PG_N * PG_N + 1];
static void plants_build(void);
static int prop_mesh(const PropLod *t);
static float qsite[3][2];          /* lugares das missoes das vilas (escolhidos na carga) */
#define N_CAMPS 3
#define N_DENS 8
static float camps[N_CAMPS][2];    /* acampamentos de bandidos */
static float dens[N_DENS][2];      /* tocas dos ursos (na mata fechada) */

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


static unsigned rng_state = 12345u;
static float frand(void)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (float)((rng_state >> 8) & 0xFFFF) / 65535.0f;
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
/* o relevo antes das estradas */
static float base_height(float x, float z)
{
    float h = 3.2f + fbm(x * 0.035f, z * 0.035f) * 6.5f;
    float e = fminf(fminf(x, z), fminf(W_SIZE - x, W_SIZE - z)), dl, dv, dr;
    if (e < 75.0f) {
        /* borda do mapa: cordilheira nevada que fecha o mundo. Os ultimos ~45 m sao ingremes demais para
           subir (o jogador para na encosta) e a crista fica na propria borda, entao nao se ve o fim do terreno */
        float t = smooth(75.0f, 6.0f, e);
        float ridge = 32.0f + fbm(x * 0.018f + 7.0f, z * 0.018f + 3.0f) * 26.0f;
        h += t * t * ridge + t * fbm(x * 0.09f + 1.0f, z * 0.09f + 2.0f) * 5.0f;
    }
    dl = dist2d(x, z, LAKE_X, LAKE_Z);
    h -= smooth(17.0f, 5.0f, dl) * 7.5f;
    dv = dist2d(x, z, VILLAGE_X, VILLAGE_Z);
    h = lerpf(h, 5.0f, smooth(21.0f, 12.0f, dv));
    h = lerpf(h, 5.0f, smooth(13.0f, 7.5f, dist2d(x, z, TAVERN_X, TAVERN_Z)));     /* chao da taverna */
    { int i; for (i = 1; i < 4; i++) h = lerpf(h, 5.0f, smooth(21.0f, 12.0f, dist2d(x, z, vilas[i][0], vilas[i][1]))); }
    dr = dist2d(x, z, CEM_X, CEM_Z);
    h = lerpf(h, CEM_Y, smooth(28.0f, 18.0f, dr));            /* chao do cemiterio */
    return h;
}

/* pracas das vilas e cemiterio: chao plano */
static int flat_ground(float x, float z)
{
    return world_village_dist(x, z) < 12.0f || dist2d(x, z, CEM_X, CEM_Z) < 18.0f || dist2d(x, z, TAVERN_X, TAVERN_Z) < 7.5f;
}

/* a estrada corre num leito plano de lado a lado, que se perde no relevo a uns 8 m */
static float raw_height(float x, float z)
{
    float h = base_height(x, z), y, w;
    if (flat_ground(x, z)) return h;
    w = road_bed(x, z, &y);
    return w > 0.0f ? lerpf(h, y, w) : h;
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
    float h = ground_height(x, z);
    return nmounds && h < 12.0f ? h + mound_h(x, z) : h;
}

static float ground_height(float x, float z)
{
    float gx = x / W_CELL, gz = z / W_CELL, fx, fz;
    int i, j;
    if (gx < 0) gx = 0;
    if (gz < 0) gz = 0;
    if (gx > W_CELLS - 0.001f) gx = W_CELLS - 0.001f;
    if (gz > W_CELLS - 0.001f) gz = W_CELLS - 0.001f;
    i = (int)gx; j = (int)gz;
    fx = gx - (float)i; fz = gz - (float)j;
    if (fx >= fz)
        return HGT(i,j) + (HGT(i + 1,j) - HGT(i,j)) * fx + (HGT(i + 1,j + 1) - HGT(i + 1,j)) * fz;
    return HGT(i,j) + (HGT(i,j + 1) - HGT(i,j)) * fz + (HGT(i + 1,j + 1) - HGT(i,j + 1)) * fx;
}

V3 world_normal(float x, float z)
{
    float e = 1.0f;
    float hl = world_height(x - e, z), hr = world_height(x + e, z);
    float hd = world_height(x, z - e), hu = world_height(x, z + e);
    return v3norm(v3(hl - hr, 2.0f * e, hd - hu));
}

/* ---------- objetos ---------- */

/* construcoes e objetos (PM_*): colisao (meia-largura e meia-profundidade; so a primeira = circulo), estorvo da camera (raio e
   topo) e distancia em que troca para a versao de longe */
typedef struct { float hx, hz, camr, camtop, lod; } PropInfo;
static const PropInfo prop_info[PM_COUNT] = {
    [PM_HOUSE]      = { 3.10f, 2.40f, 3.3f, 5.6f, 24.0f },  [PM_HOUSE2]   = { 3.05f, 2.40f, 3.3f, 5.8f, 24.0f },
    [PM_HOUSE3]     = { 3.00f, 2.40f, 3.3f, 5.8f, 24.0f },  [PM_TAVERN]   = { 4.95f, 3.15f, 5.0f, 7.0f, 26.0f },
    [PM_SIGN_SHOP]  = { 0.00f, 0.00f, 0.0f, 0.0f, 24.0f },  [PM_SIGN_SMITH] = { 0.00f, 0.00f, 0.0f, 0.0f, 24.0f },
    [PM_FENCE]      = { 2.00f, 0.12f, 0.0f, 0.0f, 16.0f },  [PM_CRATE]    = { 0.55f, 0.00f, 0.72f, 0.95f, 14.0f },
    [PM_WELL]       = { 1.10f, 0.00f, 1.35f, 2.5f, 18.0f }, [PM_STALL]    = { 1.00f, 0.00f, 1.7f, 2.5f, 18.0f },
    [PM_FORGE]      = { 1.60f, 0.00f, 1.9f, 2.7f, 18.0f },  [PM_TABLE]    = { 1.00f, 0.00f, 1.25f, 1.05f, 16.0f },
    [PM_BARREL]     = { 0.45f, 0.00f, 0.58f, 0.95f, 14.0f }, [PM_POST]    = { 0.18f, 0.00f, 0.0f, 0.0f, 16.0f },
    [PM_BOARD]      = { 0.00f, 0.00f, 0.0f, 0.0f, 16.0f },  [PM_LAMPPOST] = { 0.20f, 0.00f, 0.0f, 0.0f, 18.0f },
    [PM_TOMB_RUNE]  = { 0.58f, 0.24f, 0.6f, 2.0f, 16.0f },  [PM_TOMB_SLAB] = { 0.48f, 0.22f, 0.0f, 0.0f, 15.0f },
    [PM_TOMB_BROKEN] = { 0.48f, 0.24f, 0.0f, 0.0f, 15.0f }, [PM_TOMB_CROSS] = { 0.38f, 0.28f, 0.0f, 0.0f, 15.0f },
    [PM_TOMB_WOOD]  = { 0.16f, 0.00f, 0.0f, 0.0f, 15.0f },  [PM_MOUND]    = { 0.00f, 0.00f, 0.0f, 0.0f, 13.0f },
    [PM_MOUND_OPEN] = { 0.00f, 0.00f, 0.0f, 0.0f, 13.0f },  [PM_BOSS_TOMB] = { 1.22f, 1.86f, 0.0f, 0.0f, 20.0f },
    [PM_BOSS_LID]   = { 0.00f, 0.00f, 0.0f, 0.0f, 20.0f },  [PM_CEM_WALL] = { 1.52f, 0.28f, 0.0f, 0.0f, 14.0f },
    [PM_CEM_WALL2]  = { 1.52f, 0.28f, 0.0f, 0.0f, 14.0f },  [PM_CEM_PILLAR] = { 0.42f, 0.00f, 0.0f, 0.0f, 15.0f },
    [PM_CEM_GATE]   = { 0.00f, 0.00f, 0.0f, 0.0f, 22.0f },  [PM_DEADTREE] = { 0.32f, 0.00f, 0.0f, 0.0f, 18.0f },
    [PM_CANDLES]    = { 0.30f, 0.00f, 0.0f, 0.0f, 12.0f },
    [PM_FIRE_CABANA] = { 0.66f, 0.00f, 0.0f, 0.0f, 16.0f }, [PM_FIRE_ESTRELA] = { 0.74f, 0.00f, 0.0f, 0.0f, 16.0f },
    [PM_FIRE_PANELA] = { 0.92f, 0.00f, 0.0f, 0.0f, 17.0f },
};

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
    int type = model == PM_TAVERN ? OB_TAVERN : model == PM_HOUSE || model == PM_HOUSE2 || model == PM_HOUSE3 ? OB_HOUSE : OB_PROP;
    Obj *o = new_obj(type, x, z, yaw, s, model, fmaxf(p->hx, p->hz) * s);
    o->y -= type != OB_PROP || model == PM_SIGN_SHOP || model == PM_SIGN_SMITH ? 0.08f : 0.03f;      /* enterrado um pouco */
    return o;
}

/* so barra a passagem (peca de um modelo maior) */
static void add_block(float x, float z, float r) { new_obj(OB_BLOCK, x, z, 0.0f, 1.0f, 0, r); }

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

static int spot_free(float x, float z, float r)
{
    int i;
    for (i = 0; i < w_nobjs; i++)
        if (dist2d(x, z, w_objs[i].x, w_objs[i].z) < r + w_objs[i].radius + 0.5f) return 0;
    return 1;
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

/* manchas grandes de floresta (~100 m) com a borda recortada: 0..1 */
static float forest_density(float x, float z)
{
    return fbm(x * 0.011f + 50.0f, z * 0.011f + 30.0f) * 0.8f + fbm(x * 0.06f + 11.0f, z * 0.06f + 7.0f) * 0.2f;
}

/* lugar livre para planta: longe das vilas, do cemiterio, das estradas, da agua, da neve, das encostas e das construcoes */
static int plant_spot(float x, float z, float h, int tree)
{
    int i;
    float pad = tree ? 1.0f : 0.0f;
    if (dist2d(x, z, VILLAGE_X, VILLAGE_Z + 6.0f) < 28.0f + pad * 4.0f) return 0;
    for (i = 1; i < 4; i++) if (dist2d(x, z, vilas[i][0], vilas[i][1]) < 17.0f + pad * 4.0f) return 0;
    if (dist2d(x, z, CEM_X, CEM_Z) < 18.5f + pad * 3.0f) return 0;
    if (dist2d(x, z, 264.0f, 292.0f) < 4.0f) return 0;            /* bau escondido */
    if (dist2d(x, z, qsite[0][0], qsite[0][1]) < 3.0f) return 0;   /* machado perdido (na mata, mas visivel) */
    if (dist2d(x, z, qsite[1][0], qsite[1][1]) < 9.0f + pad * 3.0f) return 0;    /* toca dos lobos */
    if (dist2d(x, z, qsite[2][0], qsite[2][1]) < 10.5f + pad * 3.0f) return 0;   /* cemiterio pequeno */
    for (i = 0; i < N_CAMPS; i++)
        if (dist2d(x, z, camps[i][0], camps[i][1]) < 9.0f + pad * 4.0f) return 0;      /* acampamentos */
    if (h < W_WATER + 0.6f + pad * 0.1f || h > 13.0f - pad) return 0;
    if (road_dist(x, z) < 2.8f + pad) return 0;
    if (world_normal(x, z).y < 0.78f) return 0;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float m = (o->type == OB_HOUSE || o->type == OB_TAVERN) ? (tree ? 9.0f : 6.5f) : o->radius + 1.0f + pad;
        if (fabsf(o->x - x) < m && fabsf(o->z - z) < m && dist2d(x, z, o->x, o->z) < m) return 0;
    }
    return 1;
}

/* ---------- lugares, missoes das vilas e placas ---------- */
static const char *place_names[N_PLACES] = { "PEDRAFRIA", "FREIXAL", "VENTOALTO", "BRUMAFUNDA", "CEMITÉRIO DE VALDRUN" };
const char *world_place_name(int i) { return i >= 0 && i < N_PLACES ? place_names[i] : ""; }
void world_place_pos(int i, float *x, float *z)
{
    if (i >= 0 && i < 4) { *x = vilas[i][0]; *z = vilas[i][1]; }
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

/* procura em volta da vila um lugar firme, longe das trilhas: na mata (machado) ou em campo aberto */
static void pick_site(int k, int vila, int in_forest)
{
    float best = -1e9f, bx = vilas[vila][0] + 55.0f, bz = vilas[vila][1];
    int a, r;
    for (r = 0; r < 4; r++)
        for (a = 0; a < 48; a++) {
            float ang = (float)a * (6.2831853f / 48.0f), rad = 48.0f + (float)r * 7.0f;
            float x = vilas[vila][0] + sinf(ang) * rad, z = vilas[vila][1] + cosf(ang) * rad, h, f, sc;
            int i, ok = 1;
            if (x < 24.0f || z < 24.0f || x > 1000.0f || z > 1000.0f) continue;
            h = world_height(x, z);
            if (h < W_WATER + 1.0f || h > 11.0f || world_normal(x, z).y < 0.88f || road_dist(x, z) < 10.0f) continue;
            for (i = 0; i < 4; i++) if (i != vila && dist2d(x, z, vilas[i][0], vilas[i][1]) < 60.0f) ok = 0;
            if (dist2d(x, z, CEM_X, CEM_Z) < 40.0f || !ok) continue;
            f = forest_density(x, z);
            sc = in_forest ? f : -f;
            sc -= fabsf(rad - 55.0f) * 0.002f;
            if (sc > best) { best = sc; bx = x; bz = z; }
        }
    qsite[k][0] = bx; qsite[k][1] = bz;
}

int world_camps(float (*out)[2])
{
    int i;
    for (i = 0; i < N_CAMPS; i++) { out[i][0] = camps[i][0]; out[i][1] = camps[i][1]; }
    return N_CAMPS;
}
int world_dens(float (*out)[2])
{
    int i;
    for (i = 0; i < N_DENS; i++) { out[i][0] = dens[i][0]; out[i][1] = dens[i][1]; }
    return N_DENS;
}

/* acampamentos: longe das trilhas (a uns 45 m do meio de cada estrada entre as vilas), em campo aberto;
   tocas: mata fechada, longe das vilas e do cemiterio */
static void pick_camps_dens(void)
{
    int k, i, n = 0;
    for (k = 0; k < N_CAMPS; k++) {
        float ax = VILLAGE_X, az = VILLAGE_Z, bx = vilas[k + 1][0], bz = vilas[k + 1][1];
        float mx = (ax + bx) * 0.5f, mz = (az + bz) * 0.5f, dx = bx - ax, dz = bz - az, l = sqrtf(dx * dx + dz * dz);
        float nx = dz / l, nz = -dx / l, best = -1e9f, cx = mx + nx * 45.0f, cz = mz + nz * 45.0f;
        int a;
        for (a = 0; a < 40; a++) {
            float side = (a & 1) ? 1.0f : -1.0f, off = 38.0f + (float)(a / 2 % 5) * 5.0f, along = ((float)(a / 10) - 1.5f) * 18.0f;
            float x = mx + nx * off * side + dx / l * along, z = mz + nz * off * side + dz / l * along, h, sc;
            if (x < 30.0f || z < 30.0f || x > 994.0f || z > 994.0f) continue;
            h = world_height(x, z);
            if (h < W_WATER + 1.0f || h > 11.0f || world_normal(x, z).y < 0.9f || road_dist(x, z) < 14.0f) continue;
            sc = -forest_density(x, z) - (h > 9.0f ? 1.0f : 0.0f);
            if (sc > best) { best = sc; cx = x; cz = z; }
        }
        camps[k][0] = cx; camps[k][1] = cz;
    }
    for (k = 0; k < 4000 && n < N_DENS; k++) {
        unsigned int h = phash(k, 77, 5);
        float x = 40.0f + prand(&h) * 944.0f, z = 40.0f + prand(&h) * 944.0f, y;
        int ok = forest_density(x, z) > 0.62f;
        for (i = 0; i < 4 && ok; i++) if (dist2d(x, z, vilas[i][0], vilas[i][1]) < (i == 0 ? 150.0f : 90.0f)) ok = 0;
        for (i = 0; i < n && ok; i++) if (dist2d(x, z, dens[i][0], dens[i][1]) < 120.0f) ok = 0;
        if (!ok || dist2d(x, z, CEM_X, CEM_Z) < 70.0f || road_dist(x, z) < 12.0f) continue;
        y = world_height(x, z);
        if (y < W_WATER + 1.0f || y > 11.0f || world_normal(x, z).y < 0.85f) continue;
        dens[n][0] = x; dens[n][1] = z; n++;
    }
    for (; n < N_DENS; n++) { dens[n][0] = dens[0][0]; dens[n][1] = dens[0][1]; }
}

/* matilhas extras: manchas de mata mais fechada, longe das vilas, tocas, acampamentos e do cemiterio */
int world_wolf_spots(float (*pts)[2], int max)
{
    int k, i, n = 0;
    for (k = 0; k < 6000 && n < max; k++) {
        unsigned int h = phash(k, 91, 13);
        float x = 95.0f + prand(&h) * 834.0f, z = 95.0f + prand(&h) * 834.0f, y;
        int ok = forest_density(x, z) > 0.64f;
        for (i = 0; i < 4 && ok; i++) if (dist2d(x, z, vilas[i][0], vilas[i][1]) < (i == 0 ? 175.0f : 100.0f)) ok = 0;
        for (i = 0; i < N_DENS && ok; i++) if (dist2d(x, z, dens[i][0], dens[i][1]) < 70.0f) ok = 0;
        for (i = 0; i < N_CAMPS && ok; i++) if (dist2d(x, z, camps[i][0], camps[i][1]) < 80.0f) ok = 0;
        for (i = 0; i < n && ok; i++) if (dist2d(x, z, pts[i][0], pts[i][1]) < 110.0f) ok = 0;
        if (!ok || dist2d(x, z, CEM_X, CEM_Z) < 100.0f || road_dist(x, z) < 10.0f) continue;
        for (i = 0; i < 3 && ok; i++) if (dist2d(x, z, qsite[i][0], qsite[i][1]) < 50.0f) ok = 0;
        if (!ok) continue;
        y = world_height(x, z);
        if (y < W_WATER + 1.0f || y > 11.0f || world_normal(x, z).y < 0.85f) continue;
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

#define MAX_SIGNS 16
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
            if (livre) add_prop(PM_FENCE, x, z, atan2f(-dz, dx), 1.0f);
        }
}

/* sem capim na celula do ponto (u, v) de um objeto em (x, z) */
static void no_grass(float x, float z, float c, float s, float u, float v)
{
    int i = (int)((x + u * c + v * s) / W_CELL), j = (int)((z - u * s + v * c) / W_CELL);
    if (vtex_get(i, j) == TX_GRASS) vtex_set(i, j, VT_LISO);
}

/* clareira do acampamento: chao plano em volta do fogo, terra pisada (ground_look, chunk_camp) e nenhum capim em cima dela */
#define CAMP_R  2.75f
static void camp_clearing(float cx, float cz)
{
    int i0 = (int)((cx - 14.0f) / W_CELL), j0 = (int)((cz - 14.0f) / W_CELL), i, j, tx;
    float h0 = ground_height(cx, cz);
    for (i = i0; i <= i0 + 15; i++)
        for (j = j0; j <= j0 + 15; j++)
            hgt[i][j] = hgt_enc(lerpf(HGT(i,j), h0, smooth(11.5f, 5.7f, dist2d((float)i * W_CELL, (float)j * W_CELL, cx, cz))));
    for (i = i0; i <= i0 + 15; i++)
        for (j = j0; j <= j0 + 15; j++) {
            float x = (float)i * W_CELL, z = (float)j * W_CELL, h = HGT(i,j);
            V3 n = world_normal(x, z);
            int ci = i / CHUNK, cj = j / CHUNK;
            vcol_set(i, j, colscale(ground_look(x, z, h, n, &tx), sun_light(n)));
            if (h < ch_minh[ci][cj]) ch_minh[ci][cj] = h;
            if (h > ch_maxh[ci][cj]) ch_maxh[ci][cj] = h;
            if (vtex_get(i, j) == TX_GRASS && dist2d(x + 0.5f * W_CELL, z + 0.5f * W_CELL, cx, cz) < CAMP_R + 0.35f) vtex_set(i, j, VT_LISO);
        }
}

/* vilas novas: locais das missoes (pequeno cemiterio, toca com pedras), acampamentos, placas e entradas das estradas */
static void villages_extra(void)
{
    int i, k;
    float x, z, dx, dz, yaw;
    nsigns = 0;
    pick_site(0, 1, 1);    /* machado: na mata perto de Freixal */
    pick_site(1, 2, 0);    /* toca dos lobos: campo perto de Ventoalto */
    pick_site(2, 3, 0);    /* tumulo: campo perto de Brumafunda */
    pick_camps_dens();
#ifdef HOST_BUILD
    if (getenv("SITES")) {
        int q;
        for (q = 0; q < N_CAMPS; q++) fprintf(stderr, "acampamento %.1f %.1f\n", camps[q][0], camps[q][1]);
        for (q = 0; q < N_DENS; q++) fprintf(stderr, "toca %.1f %.1f\n", dens[q][0], dens[q][1]);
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

#define MAX_PLANTS 40000
static void plants_build(void)
{
    int ci, cj, a, b;
    Plant *buf = (Plant *)malloc(sizeof(Plant) * MAX_PLANTS);
    n_plants = 0;
    memset(pg_start, 0, sizeof(pg_start));
    if (!buf) return;                                             /* sem memoria: sem vegetacao */
    for (ci = 0; ci < PG_N; ci++)
        for (cj = 0; cj < PG_N; cj++) {
            int first = n_plants;
            pg_start[ci * PG_N + cj] = n_plants;
            /* arvores: 3 x 3 vagas de 5,3 m; a densidade da floresta decide quais tem arvore */
            for (a = 0; a < 3; a++)
                for (b = 0; b < 3; b++) {
                    unsigned int h = phash(ci * 3 + a, cj * 3 + b, 1);
                    float x = ((float)(ci * 3 + a) + 0.15f + 0.7f * prand(&h)) * (PG_CELL / 3.0f);
                    float z = ((float)(cj * 3 + b) + 0.15f + 0.7f * prand(&h)) * (PG_CELL / 3.0f);
                    float f = forest_density(x, z), pr = smooth(0.5f, 0.6f, f) * 0.92f + 0.015f, y;
                    Plant *p;
                    if (prand(&h) > pr || n_plants >= MAX_PLANTS) continue;
                    y = world_height(x, z);
                    if (!plant_spot(x, z, y, 1)) continue;
                    p = &buf[n_plants++];
                    p->x = (unsigned short)(x * 64.0f + 0.5f); p->z = (unsigned short)(z * 64.0f + 0.5f);
                    p->y = (short)(y * 64.0f);
                    p->model = (unsigned char)(TM_OAK1 + (int)(prand(&h) * 2.99f));
                    p->s = (unsigned char)(128.0f * (0.75f + 0.55f * prand(&h)));
                    p->yaw = (unsigned char)(prand(&h) * 255.0f);
                    p->flags = 1;
                }
            /* arbustos: 5 x 5 vagas de 3,2 m: muitos na beira da floresta, alguns dentro, poucos no campo */
            for (a = 0; a < 5; a++)
                for (b = 0; b < 5; b++) {
                    unsigned int h = phash(ci * 5 + a, cj * 5 + b, 2);
                    float x = ((float)(ci * 5 + a) + 0.1f + 0.8f * prand(&h)) * (PG_CELL / 5.0f);
                    float z = ((float)(cj * 5 + b) + 0.1f + 0.8f * prand(&h)) * (PG_CELL / 5.0f);
                    float f = forest_density(x, z), y;
                    float edge = smooth(0.42f, 0.5f, f) * (1.0f - smooth(0.56f, 0.64f, f));
                    float pr = edge * 0.38f + smooth(0.55f, 0.62f, f) * 0.12f + 0.025f;
                    int q, hit = 0;
                    Plant *p;
                    if (prand(&h) > pr || n_plants >= MAX_PLANTS) continue;
                    for (q = first; q < n_plants && !hit; q++)
                        hit = (buf[q].flags & 1) && dist2d(x, z, buf[q].x / 64.0f, buf[q].z / 64.0f) < 1.4f;
                    if (hit) continue;
                    y = world_height(x, z);
                    if (!plant_spot(x, z, y, 0)) continue;
                    p = &buf[n_plants++];
                    p->x = (unsigned short)(x * 64.0f + 0.5f); p->z = (unsigned short)(z * 64.0f + 0.5f);
                    p->y = (short)(y * 64.0f);
                    p->model = (unsigned char)(TM_BUSH1 + (int)(prand(&h) * 2.99f));
                    p->s = (unsigned char)(128.0f * (0.8f + 0.6f * prand(&h)));
                    p->yaw = (unsigned char)(prand(&h) * 255.0f);
                    p->flags = 0;
                }
        }
    pg_start[PG_N * PG_N] = n_plants;
    {   /* devolve a sobra do espaco reservado */
        Plant *np = (Plant *)realloc(buf, sizeof(Plant) * (size_t)(n_plants ? n_plants : 1));
        if (np) buf = np;
    }
    plants = buf;
#ifdef HOST_BUILD
    if (getenv("PLANTMAP")) {   /* mapa de cima (1 pixel = 1 m): chao, agua, arvores e arbustos */
        static unsigned char img[1024][1024][3];
        FILE *f;
        int x, z, k, nt = 0;
        for (x = 0; x < 1024; x++)
            for (z = 0; z < 1024; z++) {
                float h = world_height((float)x, (float)z);
                unsigned char g = (unsigned char)clampf(90.0f + h * 6.0f, 0, 255);
                if (h < W_WATER) { img[z][x][0] = 40; img[z][x][1] = 70; img[z][x][2] = 140; }
                else { img[z][x][0] = g; img[z][x][1] = (unsigned char)clampf(g * 1.1f, 0, 255); img[z][x][2] = (unsigned char)(g * 0.8f); }
            }
        for (k = 0; k < n_plants; k++) {
            const Plant *p = &plants[k];
            int px = p->x / 64, pz = p->z / 64, r = (p->flags & 1) ? 2 : 0, dx, dz;
            nt += p->flags & 1;
            for (dx = -r; dx <= r; dx++)
                for (dz = -r; dz <= r; dz++)
                    if (px + dx >= 0 && px + dx < 1024 && pz + dz >= 0 && pz + dz < 1024 && dx * dx + dz * dz <= r * r) {
                        unsigned char *c = img[pz + dz][px + dx];
                        if (p->flags & 1) { c[0] = 20; c[1] = 70; c[2] = 25; }
                        else { c[0] = 120; c[1] = 160; c[2] = 60; }
                    }
        }
        f = fopen(getenv("PLANTMAP"), "wb");
        if (f) { fprintf(f, "P6\n1024 1024\n255\n"); fwrite(img, 1, sizeof img, f); fclose(f); }
        fprintf(stderr, "vegetacao: %d plantas (%d arvores, %d arbustos), %d KB\n", n_plants, nt, n_plants - nt,
                (int)(n_plants * sizeof(Plant) / 1024));
    }
#endif
}

int world_plant_count(void) { return n_plants; }

/* arvores perto de (x, z): x, y, z e escala de cada uma (camera que nao atravessa a copa) */
int world_trees_near(float x, float z, float rad, float (*out)[4], int max)
{
    int i0 = (int)((x - rad) / PG_CELL), i1 = (int)((x + rad) / PG_CELL);
    int j0 = (int)((z - rad) / PG_CELL), j1 = (int)((z + rad) / PG_CELL), i, j, k, n = 0;
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i1 > PG_N - 1) i1 = PG_N - 1;
    if (j1 > PG_N - 1) j1 = PG_N - 1;
    for (i = i0; i <= i1; i++)
        for (j = j0; j <= j1; j++)
            for (k = pg_start[i * PG_N + j]; k < pg_start[i * PG_N + j + 1] && n < max; k++) {
                const Plant *p = &plants[k];
                float px = (float)p->x / 64.0f, pz = (float)p->z / 64.0f;
                if (!(p->flags & 1) || fabsf(px - x) > rad || fabsf(pz - z) > rad) continue;
                out[n][0] = px; out[n][1] = (float)p->y / 64.0f; out[n][2] = pz; out[n][3] = (float)p->s / 128.0f;
                n++;
            }
    return n;
}

/* encosta ingreme: textura projetada de lado (no plano vertical mais de frente para a face), sem esticar */
static const int ter_tri[6][2] = { {0,0}, {1,1}, {1,0}, {0,0}, {0,1}, {1,1} };
static int steep_uv(int x0, int z0, int t, float uv[3][2])
{
    V3 p[3], n;
    int k;
    for (k = 0; k < 3; k++) {
        int xi = x0 + ter_tri[t * 3 + k][0], zi = z0 + ter_tri[t * 3 + k][1];
        p[k] = v3((float)xi * W_CELL, HGT(xi,zi), (float)zi * W_CELL);
    }
    n = v3norm(v3cross(v3sub(p[1], p[0]), v3sub(p[2], p[0])));
    if (fabsf(n.y) >= 0.72f) return 0;
    for (k = 0; k < 3; k++) {
        uv[k][0] = (fabsf(n.x) > fabsf(n.z) ? p[k].z : p[k].x) * T_UV;
        uv[k][1] = -p[k].y * T_UV;
    }
    return 1;
}

/* cor do solo sem a luz e a textura dele */
static Col ground_look(float x, float z, float h, V3 n, int *tex)
{
    float nz = fbm(x * 0.15f + 100.0f, z * 0.15f), rd;
    Col c = colmix(col(72, 104, 48), col(112, 118, 60), nz);   /* grama de tundra */
    int tx = TX_GRASS;
    if (n.y < 0.80f) {
        /* pedra com faixas e manchas (mais escura nas fendas, castanha em veios, musgo embaixo) */
        float rv = fbm(x * 0.21f + 9.0f, z * 0.21f + h * 0.35f), rb = fbm(x * 0.07f + 3.0f, h * 0.5f + z * 0.05f);
        Col rock = colmix(col(118, 114, 108), col(96, 86, 74), smooth(0.35f, 0.7f, rb));
        rock = colscale(rock, 0.6f + 0.85f * rv);
        if (h < 9.0f) rock = colmix(rock, col(86, 98, 62), 0.35f * smooth(9.0f, 5.0f, h) * smooth(0.4f, 0.7f, rv));
        c = colmix(c, rock, smooth(0.80f, 0.70f, n.y));
        if (n.y < 0.76f) tx = TX_ROCK;
    }
    if (h < W_WATER + 0.5f) { c = col(168, 152, 108); tx = TX_SAND; }
    if (h > 14.5f + nz * 3.0f) {
        float rv = fbm(x * 0.21f + 9.0f, z * 0.21f + h * 0.35f), rb = fbm(x * 0.07f + 3.0f, h * 0.5f + z * 0.05f);
        Col rock = colscale(colmix(col(124, 120, 114), col(98, 82, 64), smooth(0.38f, 0.62f, rb)), 0.55f + 0.95f * rv);
        /* neve so onde assenta (menos ingreme) e mais no alto; veios de pedra aparecem por baixo */
        c = colmix(rock, col(236, 240, 246), smooth(0.62f, 0.86f, n.y + (h - 18.0f) * 0.02f - (rv - 0.5f) * 0.25f));
        tx = n.y > 0.72f ? TX_SNOW : TX_ROCK;
    }
    /* grama pisada na beira das estradas, da praca e no cemiterio (onde ela e seca e escura) */
    rd = road_dist(x, z);
    if (rd < 5.0f) c = colmix(c, col(120, 108, 70), 0.5f * smooth(5.0f, 2.4f, rd));
    rd = world_village_dist(x, z);
    if (rd < 14.0f) c = colmix(c, col(120, 106, 70), 0.55f * smooth(14.0f, 9.0f, rd));
    { int k; for (k = 0; k < N_CAMPS; k++) if ((rd = dist2d(x, z, camps[k][0], camps[k][1])) < 8.0f) c = colmix(c, col(116, 102, 66), 0.6f * smooth(8.0f, 2.8f, rd)); }
    rd = dist2d(x, z, CEM_X, CEM_Z);
    if (rd < 24.0f) c = colmix(c, colmix(col(74, 78, 50), col(92, 84, 60), nz), 0.8f * smooth(24.0f, 15.0f, rd));
    *tex = tx;
    return c;
}

static float sun_light(V3 n)
{
    float d = v3dot(n, v3norm(v3(0.45f, 0.8f, -0.35f)));
    return 0.5f + 0.6f * (d > 0.0f ? d : 0.0f);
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
        if (nature(o->type) || o->type == OB_FIRE || o->type == OB_BLOCK) continue;
        for (k = 0; k < 4 && nlamps < MAX_LAMPS; k++) {
            const float *l = prop_lamps[o->model][k];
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
static const float road_w[N_ROADS] = { 1.0f, 1.0f, 1.0f, 0.74f };

/* comeco e fim das faixas: debaixo do calcamento das pracas; o desvio nasce no meio da outra estrada */
static void road_span(int r, float *s0, float *s1)
{
    *s0 = r == 3 ? 0.0f : 6.7f;
    *s1 = road_len(r) - (r == 3 ? 0.4f : 5.7f);
}

/* luz de cada vertice da grade: cor pronta sobre a cor sem luz (sol, sombra das arvores e das casas) */
static float vert_light(int xi, int zi)
{
    float x = (float)xi * W_CELL, z = (float)zi * W_CELL, k;
    int tx;
    Col a = vcol_get(xi, zi), b = ground_look(x, z, HGT(xi,zi), world_normal(x, z), &tx);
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

static void emit_poly(const CV *p, int n, const Col *c, float lift, int tex, float u0, float ku, float d0, float kv, float v0, GEmit emit)
{
    GVert q[12];
    int i;
    for (i = 0; i < n; i++) {
        Col k = colmix(c[0], c[1], p[i].m);          /* terra e cascalho: a folha da beira e relativa a mesma cor */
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
    float w = road_w[r] * (0.92f + 0.18f * vnoise(s * 0.11f, (float)r * 7.0f));
    if (r == 3 && s < 13.0f) w = lerpf(road_ws(1, s + ROAD_FORK), w, smooth(1.5f, 13.0f, s));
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
    if (b >= N_ROADS) return a < 3 ? UNI_K : 0.0f;             /* o desvio nao chega em nenhuma praca */
    return a == 1 && b == 3 && da > 0.0f && db < 0.0f ? UNI_K : 0.0f;
}

/* textura ao longo da beira de cada estrada (0 direita, 1 esquerda) e praca: v = s * rep + c, crescendo sempre no mesmo sentido em
   volta do chao batido */
static struct { float rep, c; } beira[N_PRIM][2];
static float beira_v(int k, float d, float s) { int l = k < N_ROADS && d < 0.0f; return s * beira[k][l].rep + beira[k][l].c; }

/* cantos: a linha do meio da beira em volta de cada encontro, da beira de kx ate a de ky. A textura anda com o comprimento dela, para
   nao esticar na curva, e chega certa nas duas pontas. Dois por entrada de vila (direita e esquerda da estrada) e o bico do desvio */
#define N_CANTOS 13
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
    for (r = 0; r < 3; r++)
        for (l = 0; l < 2; l++) {
            float lado = l ? -1.0f : 1.0f;
            Canto *a = &cantos[r * 4 + l], *b = &cantos[r * 4 + 2 + l];
            canto_build(a, r, lado, 6.0f, 0.25f, N_ROADS, l == 0);
            canto_build(b, r, lado, road_len(r) - 6.0f, -0.25f, N_ROADS + 1 + r, l == 1);
            /* desloca a textura da estrada para casar com a primeira vila e estica um nada (menos de uma repeticao na estrada toda)
               para casar com a segunda */
            beira[r][l].c += canto_fit(a, r, &sa);
            e = canto_fit(b, r, &sb) / (sb - sa);
            beira[r][l].rep += e; beira[r][l].c -= sa * e;
            canto_fit(a, r, &sa); canto_fit(b, r, &sb);
        }
    for (l = 0; l < 2; l++) {                                /* o desvio continua as beiras da estrada de onde sai */
        beira[3][l].rep = beira[1][l].rep;
        beira[3][l].c = beira[1][l].c + ROAD_FORK * beira[1][l].rep;
    }
    canto_build(&cantos[12], 3, -1.0f, 4.0f, 0.25f, 1, 0);
    beira[3][1].c += canto_fit(&cantos[12], 3, &sa);
    road_span(3, &e, &sb);                                   /* e chega certa na volta em frente ao tumulo */
    e = beira_v(3, -1.0f, sb) - beira_v(3, 1.0f, sb) + PI_F * BEIRA_M * road_ws(3, sb) * EDGE_REP;
    e = (floorf(e + 0.5f) - e) / (sb - sa);
    beira[3][1].rep += e; beira[3][1].c -= sa * e;
    canto_fit(&cantos[12], 3, &sa);
}

/* o que o chao tem em cada vertice da grade: altura, luz, lampioes e cascalho */
typedef struct { int ci, cj, nl; V3 L[12]; unsigned char ok[CHUNK + 1][CHUNK + 1]; float l[CHUNK + 1][CHUNK + 1], nll[CHUNK + 1][CHUNK + 1], m[CHUNK + 1][CHUNK + 1]; } RoadBase;
static RoadBase rb;
static void rb_vert(int a, int b, CV *p)
{
    int xi = rb.ci * CHUNK + a, zi = rb.cj * CHUNK + b;
    p->x = (float)xi * W_CELL; p->z = (float)zi * W_CELL; p->y = HGT(xi,zi);
    if (!rb.ok[a][b]) {
        rb.l[a][b] = vert_light(xi, zi) * (0.94f + 0.14f * hash2(xi, zi * 3 + 1));
        rb.m[a][b] = smooth(0.42f, 0.72f, fbm(p->x * 0.19f + 31.0f, p->z * 0.19f + 17.0f)) * 0.55f;
        rb.nll[a][b] = rb.nl ? lamp_ground(v3(p->x, p->y, p->z), rb.L, rb.nl) : 0.0f;
        rb.ok[a][b] = 1;
    }
    p->l = rb.l[a][b]; p->nl = rb.nll[a][b]; p->m = rb.m[a][b];
    p->d = p->s = 0.0f;
}

static void emit_count(const GVert *q, int n, int tex);      /* primeira passada da malha: so conta */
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
    if (road) { road_span(k, &s0, &s1); if (!detail && k == 3) s1 += 1.0f; }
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
            if (kb == 3 && da < 0.0f) t = 1.0f;    /* do outro lado da estrada o desvio nao conta: ele nasce em cima dela */
            g[i][j].d = fb + (fa - fb) * t - k * t * (1.0f - t);
            g[i][j].s = t >= 0.5f ? va : vb;
            if (k > 0.0f && g[i][j].d > EDGE_D0 - 0.8f && g[i][j].d < EDGE_D1 + 0.8f) {
                int ic = kb < N_ROADS ? 12 : ka * 4 + (kb > N_ROADS ? 2 : 0) + (da < 0.0f);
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

/* estradas e o chao das pracas em cima do pedaco (ci, cj); detail 0: so o leito, mais largo (de longe, sem a malha da VU1) */
static void chunk_roads(int ci, int cj, int detail, GEmit emit)
{
    static PrimGrid pg[6];
    static int np;
    float x0 = (float)(ci * CHUNK) * W_CELL, z0 = (float)(cj * CHUNK) * W_CELL, x1 = x0 + CHUNK * W_CELL, z1 = z0 + CHUNK * W_CELL;
    int i, j, k, a, b, q, t;
    n_uni = 0;
    if (!road_again) { np = 0; road_ci = detail ? ci : -1; road_cj = cj; }
    for (k = 0; k < N_PRIM && np < 6 && !road_again; k++) {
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
    if (!np) return;
    if (!road_again) {
        rb.ci = ci; rb.cj = cj; memset(rb.ok, 0, sizeof(rb.ok));
        rb.nl = chunk_lamps(ci, cj, rb.L, 12);
    }
    road_c[0] = ROAD_BASE; road_c[1] = ROAD_GRAVEL;
    for (k = 0; k < CHUNK * CHUNK; k++) {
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
            if (g->k == 3 && nn > 1) for (q = 0; q < 4; q++) if (g->s[a + cell_v[q][0]][b + cell_v[q][1]] < 0.0f) ok = 0;     /* ainda nao comecou ali */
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
            if (g->k == 3) { float s0, s1; road_span(3, &s0, &s1); for (q = 0; q < 4; q++) if (g->s[a + cell_v[q][0]][b + cell_v[q][1]] > s1) ponta = 1; }
            if (ponta) union_cell(g, NULL, a, b, emit); else dirt_cell(g, a, b, 1, emit);
        }
        else if (nn > 1) union_cell(&pg[near[0]], &pg[near[1]], a, b, emit);
    }
    if (!detail) return;
    /* sulcos das rodas, cada estrada com os seus: os do desvio nascem em cima dos da estrada e vao se separando */
    for (i = 0; i < np; i++) {
        const PrimGrid *g = &pg[i];
        Col rut[2];
        float s0, s1, vo = g->k == 3 ? ROAD_FORK * RUT_REP : 0.0f, lift = LIFT_RUT + (g->k == 3 ? 0.005f : 0.0f);
        if (g->k >= N_ROADS) break;
        rut[0] = colscale(road_c[0], 0.94f); rut[1] = colscale(road_c[1], 0.94f);
        road_span(g->k, &s0, &s1);
        if (g->k == 3) s1 += 0.95f;                          /* ate debaixo das pedras do tumulo */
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
                                             clampf(vcol_get((int)(p->x / W_CELL + 0.5f), (int)(p->z / W_CELL + 0.5f)).g / 104.0f, 0.62f, 1.0f);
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

/* as celulas do proprio terreno */
static void chunk_cells(int ci, int cj, GEmit emit)
{
    V3 L[12];
    int nl = chunk_lamps(ci, cj, L, 12), k, t, q;
    for (k = 0; k < CHUNK * CHUNK; k++) {
        int x0 = ci * CHUNK + cell_ord[k] / CHUNK, z0 = cj * CHUNK + cell_ord[k] % CHUNK, tex = ground_tex(x0, z0), st[2];
        float suv[2][3][2];
        GVert f[4];
        for (q = 0; q < 4; q++) {                 /* em volta: triangulos (0 1 2) e (0 2 3), a mesma diagonal de world_height */
            int xi = x0 + (q == 2 || q == 3), zi = z0 + (q == 1 || q == 2);
            Col c = vcol_get(xi, zi);
            f[q].x = (float)xi * W_CELL; f[q].z = (float)zi * W_CELL; f[q].y = HGT(xi,zi);
            f[q].r = c.r; f[q].g = c.g; f[q].b = c.b;
            f[q].u = f[q].x * T_UV; f[q].v = f[q].z * T_UV;
            f[q].nl = nl ? lamp_ground(v3(f[q].x, f[q].y, f[q].z), L, nl) : 0.0f;
        }
        st[0] = steep_uv(x0, z0, 1, suv[0]); st[1] = steep_uv(x0, z0, 0, suv[1]);     /* (0 1 2) e o triangulo 1 de ter_tri */
        if (st[0] && st[1] && !memcmp(suv[0][0], suv[1][0], sizeof(suv[0][0])) && !memcmp(suv[0][2], suv[1][1], sizeof(suv[0][0]))) {
            for (q = 0; q < 4; q++) { const float *w = q < 3 ? suv[0][q] : suv[1][2]; f[q].u = w[0]; f[q].v = w[1]; }
            st[0] = st[1] = 0;
        }
        if (!st[0] && !st[1]) { emit(f, 4, tex); continue; }
        for (t = 0; t < 2; t++) {
            GVert w[3];
            w[0] = f[0]; w[1] = f[1 + t]; w[2] = f[2 + t];
            if (st[t]) for (q = 0; q < 3; q++) { w[q].u = suv[t][q][0]; w[q].v = suv[t][q][1]; }
            emit(w, 3, tex);
        }
    }
}

/* pedacos de terreno para a VU1 em streaming (~16 KB cada, mais as estradas): os que aparecem (a vista acaba em 50 m) ficam na
   memoria. Com ela apertada so ficam os de perto, e os de longe vao pelo EE, que levava uns 7 ms por quadro com eles */
#define CH_FAR_R   68.0f
#define CH_NEAR_R  30.0f
#define CH_KEEP    12.0f      /* folga para soltar (nao montar e soltar na divisa) */
#define PRE_MAX    6000
static unsigned char pre_face[PRE_MAX];                 /* as faces da primeira passada: textura (0x80 = quadrilatero) */
static int pre_n, pre_ci = -1, pre_cj;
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
/* uma passada so conta as faces e a outra faz os vertices; nos pedacos pesados (praca, bifurcacao) cada uma vai num quadro, para nao
   pesar tudo em um so: -1 com pre_ci >= 0 = falta a segunda */
static int build_chunk(int i, int j)
{
    int m, k;
    if (!vu1_ready()) return -1;
    if (pre_ci != i || pre_cj != j) {
        pre_n = 0;
        chunk_cells(i, j, emit_count); chunk_roads(i, j, 1, emit_count); chunk_plaza(i, j, 1, emit_count); chunk_camp(i, j, 1, emit_count);
        pre_ci = i; pre_cj = j;
        if (pre_n > 250) return -1;
    }
    pre_ci = -1;
    if (!vu1_mesh_begin2(pre_n * 2 + 2)) return -1;
    for (k = 0; k < pre_n; k++) if (pre_face[k] & 0x80) vu1_mesh_quad(pre_face[k] & 0x7f); else vu1_mesh_tri(pre_face[k]);
    if (!vu1_mesh_layout()) return -1;
    mesh_lamp = 0.0f;
    road_again = road_ci == i && road_cj == j;   /* o mesmo pedaco: vale o que a primeira passada mediu */
    chunk_cells(i, j, emit_mesh); chunk_roads(i, j, 1, emit_mesh); chunk_plaza(i, j, 1, emit_mesh); chunk_camp(i, j, 1, emit_mesh);
    road_again = 0;
    m = vu1_mesh_end();
    ch_lamp[i][j] = m >= 0 && mesh_lamp > 1.0f ? 1 : 0;
    return m;
}
static void build_chunks(void)
{
    int i, j;
    for (i = 0; i < NCH; i++)
        for (j = 0; j < NCH; j++) ch_vu[i][j] = -1;
}

/* sombra assada no chao: debaixo das copas, dos arbustos e rente as paredes das casas.
   Cada objeto carimba so os vertices em volta dele (com milhares de arvores, passar todos os
   objetos em cada vertice levava muito tempo na carga) */
static void shade_stamp(unsigned char *sh, float x, float z, float r, float a)
{
    int i0 = (int)((x - r) / W_CELL), i1 = (int)((x + r) / W_CELL) + 1;
    int j0 = (int)((z - r) / W_CELL), j1 = (int)((z + r) / W_CELL) + 1, i, j;
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i1 > NV - 1) i1 = NV - 1;
    if (j1 > NV - 1) j1 = NV - 1;
    for (i = i0; i <= i1; i++)
        for (j = j0; j <= j1; j++) {
            float d = dist2d((float)i * W_CELL, (float)j * W_CELL, x, z), v, cur;
            if (d >= r) continue;
            v = a * (1.0f - smooth(0.45f * r, r, d));
            cur = (float)sh[i * NV + j] / 255.0f;
            if (v > cur) cur = cur + (v - cur) * 0.7f;
            sh[i * NV + j] = (unsigned char)(cur * 255.0f + 0.5f);
        }
}

static void bake_ground_shade(void)
{
    unsigned char *sh = (unsigned char *)calloc((size_t)NV * NV, 1);
    int i, j, k;
    if (!sh) return;
    for (k = 0; k < w_nobjs; k++) {
        const Obj *o = &w_objs[k];
        if (o->type == OB_HOUSE || o->type == OB_TAVERN) shade_stamp(sh, o->x, o->z, 6.5f, 0.22f);
    }
    for (k = 0; k < n_plants; k++) {
        const Plant *p = &plants[k];
        float s = (float)p->s / 128.0f;
        if (p->flags & 1) shade_stamp(sh, (float)p->x / 64.0f, (float)p->z / 64.0f, 3.2f * s, 0.38f);   /* copa */
        else shade_stamp(sh, (float)p->x / 64.0f, (float)p->z / 64.0f, 1.4f * s, 0.25f);               /* arbusto */
    }
    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++)
            if (sh[i * NV + j]) vcol_set(i, j, colscale(vcol_get(i, j), 1.0f - (float)sh[i * NV + j] / 255.0f));
    free(sh);
}

/* agua do lago: cor pela profundidade (raso esverdeado, fundo azul escuro); na VU1 uma malha por pedaco */
static int wvu[NCH][NCH];
static Col water_col(int xi, int zi)
{
    return colmix(col(104, 150, 140), col(34, 66, 100), smooth(0.1f, 1.8f, W_WATER - HGT(xi,zi)));
}
static int water_cell(int i, int j)   /* quadrado 2 x 2 celulas com agua */
{
    float m = HGT(i,j);
    if (HGT(i + 2,j) < m) m = HGT(i + 2,j);
    if (HGT(i,j + 2) < m) m = HGT(i,j + 2);
    if (HGT(i + 2,j + 2) < m) m = HGT(i + 2,j + 2);
    if (HGT(i + 1,j + 1) < m) m = HGT(i + 1,j + 1);
    return m < W_WATER;
}
static const int wq[6][2] = { {0,0}, {0,2}, {2,2}, {0,0}, {2,2}, {2,0} };
static void build_water(void)
{
    int ci, cj, a, b, t, n;
    for (ci = 0; ci < NCH; ci++)
        for (cj = 0; cj < NCH; cj++) {
            wvu[ci][cj] = -1;
            for (n = 0, a = 0; a < CHUNK; a += 2)
                for (b = 0; b < CHUNK; b += 2) n += water_cell(ci * CHUNK + a, cj * CHUNK + b);
            if (!n || !vu1_ready() || !vu1_mesh_begin(n * 6)) continue;
            for (a = 0; a < CHUNK; a += 2)
                for (b = 0; b < CHUNK; b += 2) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b;
                    if (!water_cell(i, j)) continue;
                    for (t = 0; t < 6; t++) {
                        int xi = i + wq[t][0], zi = j + wq[t][1];
                        float x = (float)xi * W_CELL, z = (float)zi * W_CELL;
                        Col c = water_col(xi, zi);
                        vu1_mesh_vertex_tex(x, W_WATER, z, c.r, c.g, c.b, x * 0.18f, z * 0.18f, TX_WATER);
                    }
                }
            wvu[ci][cj] = vu1_mesh_end();
        }
}

/* ---- reflexo no lago ---- */
static short wcell[256][2];
static int nwcell;

static void list_water_cells(void)
{
    int i, j;
    nwcell = 0;
    for (i = 0; i + 2 < NV; i += 2)
        for (j = 0; j + 2 < NV; j += 2)
            if (water_cell(i, j) && nwcell < 256) { wcell[nwcell][0] = (short)i; wcell[nwcell][1] = (short)j; nwcell++; }
}

/* vertice do reflexo: ceu (layer 0, sem textura) ou nuvens espelhadas (layer 1) */
static void refl_vertex(VV *o, float x, float z, V3 cp, float t, int layer, Col sky)
{
    V3 p = r_to_view(v3(x, W_WATER + 0.03f, z));
    float dx = x - cp.x, dz = z - cp.z, hy = cp.y - W_WATER, d = sqrtf(dx * dx + dz * dz + hy * hy);
    float cs = hy / (d > 0.01f ? d : 0.01f), f1 = 1.0f - cs, fres, fog = r_fog_factor(p.z), al;
    fres = 0.04f + 0.96f * f1 * f1 * f1 * f1 * f1;
    o->x = p.x; o->y = p.y; o->z = p.z;
    if (layer == 0) {
        al = 128.0f * fres * 0.8f * (1.0f - fog);
        o->r = al; o->g = (float)(sky.r + sky.g) * 0.5f; o->b = (float)sky.b;
        o->u = o->v = 0.0f;
    } else {
        /* ponto da camada de nuvens (48 m acima da camera) que o raio refletido alcanca */
        float k = (48.0f + hy) / (hy > 0.2f ? hy : 0.2f), cx = x + dx * k, cz = z + dz * k;
        float ex = cx - cp.x, ez = cz - cp.z, c2 = (ex * ex + ez * ez) / (320.0f * 320.0f), ca = 1.0f - c2 * 1.6f;
        if (ca < 0.0f) ca = 0.0f;
        al = 128.0f * ca * (0.25f + 0.75f * fres) * 0.85f * (1.0f - fog);
        o->r = al; o->g = 214.0f; o->b = 224.0f;
        /* ondinhas: o reflexo treme um pouco */
        o->u = (cx + t * 1.6f) / 150.0f + 0.004f * sinf(t * 1.7f + x * 0.9f + z * 0.4f);
        o->v = (cz + t * 0.7f) / 150.0f + 0.004f * sinf(t * 1.3f + z * 0.8f - x * 0.3f);
    }
    r_vv_prep(o);
}

void world_draw_water_fx(float time)
{
    V3 cp = r_cam_pos();
    Col sky = r_fog_color();
    int n, layer, cnt = 0;
    static int vis[256];
    if (cp.y < W_WATER + 0.15f || nwcell == 0) return;
#ifdef HOST_BUILD
    if (getenv("NOREFL")) return;
#endif
    for (n = 0; n < nwcell; n++) {
        float x = (float)(wcell[n][0] + 1) * W_CELL, z = (float)(wcell[n][1] + 1) * W_CELL;
        vis[n] = r_sphere_visible(v3(x, W_WATER, z), 2.9f) && r_view_dist(v3(x, W_WATER, z)) < R_FOG_FAR;
        cnt += vis[n];
    }
    if (!cnt) return;
    r_blend = 2;
    for (layer = 0; layer < 2; layer++)
        for (n = 0; n < nwcell; n++) {
            VV q[4];
            int i = wcell[n][0], j = wcell[n][1];
            if (!vis[n]) continue;
            refl_vertex(&q[0], (float)i * W_CELL, (float)j * W_CELL, cp, time, layer, sky);
            refl_vertex(&q[1], (float)i * W_CELL, (float)(j + 2) * W_CELL, cp, time, layer, sky);
            refl_vertex(&q[2], (float)(i + 2) * W_CELL, (float)(j + 2) * W_CELL, cp, time, layer, sky);
            refl_vertex(&q[3], (float)(i + 2) * W_CELL, (float)j * W_CELL, cp, time, layer, sky);
            r_tri_view_tex(&q[0], &q[1], &q[2], layer ? TX_CLOUDS : TX_NONE);
            r_tri_view_tex(&q[0], &q[2], &q[3], layer ? TX_CLOUDS : TX_NONE);
        }
    r_blend = 0;
}

/* cordilheira ao longe: um anel de paredes na crista das montanhas da borda, na cor da neblina e sem limite
   de distancia. O terreno de verdade so e desenhado ate ~50 m; sem isto, os pedacos de montanha cortados
   apareciam como blocos retos contra o ceu */
#define SKY_STEP 16.0f
#define SKY_PER  64
static float sky_pt[SKY_PER * 4][3];
static void skyline_build(void)
{
    int s, k, n = 0;
    for (s = 0; s < 4; s++)
        for (k = 0; k < SKY_PER; k++) {
            float t = 3.0f + (float)k * ((W_SIZE - 6.0f) / SKY_PER), x, z, nx, nz, e, top = -2.0f;
            switch (s) {               /* volta no sentido anti-horario visto de cima */
            case 0:  x = t;            z = 3.0f;          nx = 0;  nz = 1;  break;
            case 1:  x = W_SIZE - 3.0f; z = t;            nx = -1; nz = 0;  break;
            case 2:  x = W_SIZE - t;   z = W_SIZE - 3.0f; nx = 0;  nz = -1; break;
            default: x = 3.0f;         z = W_SIZE - t;    nx = 1;  nz = 0;  break;
            }
            for (e = 0.0f; e <= 14.0f; e += 2.0f) {     /* a crista: o mais alto logo para dentro da borda */
                float h = world_height(x + nx * e, z + nz * e);
                if (h > top) top = h;
            }
            sky_pt[n][0] = x - nx * 4.0f;               /* um pouco para fora: nao briga com o terreno de perto */
            sky_pt[n][1] = top - 1.0f;
            sky_pt[n][2] = z - nz * 4.0f;
            n++;
        }
}

void world_draw_skyline(void)
{
    r_skyline((const float (*)[3])sky_pt, SKY_PER * 4, 40.0f);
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
    int i, j, k;
    V3 n;

    hgt_lut_init();
    cell_order();
    road_init();
    road_set_height(base_height, flat_ground);
    beiras_init();
    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++)
            hgt[i][j] = hgt_enc(raw_height((float)i * W_CELL, (float)j * W_CELL));

    /* cores por vertice com luz pre-calculada */
    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++) {
            float x = (float)i * W_CELL, z = (float)j * W_CELL;
            int tx;
            Col c;
            n = world_normal(x, z);
            c = ground_look(x, z, HGT(i,j), n, &tx);
            vtex_set(i, j, tx);
            vcol_set(i, j, colscale(c, sun_light(n)));
        }

    /* textura de cada triangulo: a da maioria dos vertices (empate: a mais "forte") */
    for (i = 0; i < W_CELLS; i++)
        for (j = 0; j < W_CELLS; j++) {
            static const int tri[2][3][2] = { { {0,0}, {1,1}, {1,0} }, { {0,0}, {0,1}, {1,1} } };
            int t;
            for (t = 0; t < 2; t++) {
                int a0 = vtex_get(i + tri[t][0][0], j + tri[t][0][1]), a1 = vtex_get(i + tri[t][1][0], j + tri[t][1][1]);
                int a2 = vtex_get(i + tri[t][2][0], j + tri[t][2][1]), best;
                if (a0 == a1 || a0 == a2) best = a0;
                else if (a1 == a2) best = a1;
                else {
                    static const int pri[] = { TX_ROCK, TX_DIRT, TX_SAND, TX_SNOW, TX_GRASS };
                    int q;
                    best = a0;
                    for (q = 0; q < 5; q++)
                        if (a0 == pri[q] || a1 == pri[q] || a2 == pri[q]) { best = pri[q]; break; }
                }
                vtex_set(i, j, best);
            }
        }

    /* sem capim por cima do calcamento e das estradas */
    for (i = 0; i < W_CELLS; i++)
        for (j = 0; j < W_CELLS; j++) {
            float x = ((float)i + 0.5f) * W_CELL, z = ((float)j + 0.5f) * W_CELL;
            if (vtex_get(i, j) == TX_GRASS && (road_dist(x, z) < 2.7f || world_village_dist(x, z) < 9.5f)) vtex_set(i, j, VT_LISO);
        }

    for (i = 0; i < NCH; i++)
        for (j = 0; j < NCH; j++) {
            float mn = 1e9f, mx = -1e9f;
            int a, b;
            for (a = 0; a <= CHUNK; a++)
                for (b = 0; b <= CHUNK; b++) {
                    float h = HGT(i * CHUNK + a,j * CHUNK + b);
                    if (h < mn) mn = h;
                    if (h > mx) mx = h;
                }
            ch_minh[i][j] = mn;
            ch_maxh[i][j] = mx;
        }

    /* arvores: uma malha por modelo, desenhada em cada lugar com a matriz da instancia */
    for (i = 0; i < TREE_NMODELS * 2; i++) {
        const TreeLod *t = &tree_lods[i];
        tree_vu[i] = -1;
        if (!vu1_ready() || !vu1_mesh_begin(t->nverts)) continue;
        for (k = 0; k < t->nverts; k++) {
            const float *v = t->v + k * 8;
            vu1_mesh_vertex_tex(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], t->tex[k / 3]);
        }
        tree_vu[i] = vu1_mesh_end();
    }
    for (i = 0; i < PM_COUNT * 2; i++) {        /* as versoes de longe ficam sempre na memoria */
        prop_vu[i] = i & 1 ? prop_mesh(&prop_lods[i]) : -1;
        prop_lit[i] = 1;
    }

    w_nobjs = 0;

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
    add_prop(PM_WELL, VILLAGE_X, VILLAGE_Z, 0.3f, 1.0f);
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
    {   /* as outras vilas: as mesmas casas em outra ordem e espelhadas */
        static const unsigned char ordem[3][5] = {
            { PM_HOUSE, PM_HOUSE, PM_HOUSE2, PM_HOUSE3, 2 }, { PM_HOUSE3, PM_HOUSE3, PM_HOUSE, PM_HOUSE2, 2 }, { PM_HOUSE2, PM_HOUSE2, PM_HOUSE, PM_HOUSE3, 10 } };
        for (i = 1; i < 4; i++) {
            const unsigned char *h = ordem[i - 1];
            float vx = vilas[i][0], vz = vilas[i][1];
            village_houses(vx, vz, h[0], h[1], h[2], h[3], h[4]);
            add_prop(PM_WELL, vx, vz, 0.3f, 1.0f);
            add_prop(PM_CRATE, vx - 3.4f, vz + 2.6f, 0.4f, 1.0f);
            add_prop(PM_BARREL, vx + 4.0f, vz - 2.0f, 0.0f, 1.0f);
        }
    }
    nmounds = 0;
    cemetery_build();
    villages_extra();
    /* nem capim nascendo dentro das covas e do tumulo do chefe */
    for (k = 0; k < nmounds; k++) for (i = 0; i < 9; i++) no_grass(mounds[k].x, mounds[k].z, mounds[k].c, mounds[k].s, (i % 3 - 1) * 0.45f, (i / 3 - 1) * 0.95f);
    { V3 t; float a; world_boss_tomb(&t, &a); for (i = 0; i < 25; i++) no_grass(t.x, t.z, cosf(a), sinf(a), (i % 5 - 2) * 0.55f, (i / 5 - 2) * 0.85f); }
    add_prop(PM_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z - 5.4f, PI_F * 0.5f, 1.0f);
    add_prop(PM_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z + 5.4f, PI_F * 0.5f, 1.0f);
    add_prop(PM_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z + 9.4f, PI_F * 0.5f, 1.0f);
    add_obj(OB_STUMP, VILLAGE_X + 3.0f, VILLAGE_Z + 3.5f, 0.0f, 1.0f);
    add_prop(PM_CRATE, VILLAGE_X - 2.9f, VILLAGE_Z - 7.6f, 0.3f, 1.0f);
    add_prop(PM_CRATE, VILLAGE_X - 1.9f, VILLAGE_Z - 7.9f, 0.9f, 0.8f);
    add_prop(PM_CRATE, VILLAGE_X + 11.3f, VILLAGE_Z + 5.4f, -0.4f, 1.0f);

    /* pedras */
    rng_state = 777u;
    for (k = 0; k < 3200 && w_nobjs < 200; k++) {
        float x = 8.0f + frand() * 1000.0f, z = 8.0f + frand() * 1000.0f, s = 0.6f + frand() * 1.0f;
        float h = world_height(x, z);
        if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 16.0f) continue;
        if (dist2d(x, z, CEM_X, CEM_Z) < 19.0f) continue;
        if (road_dist(x, z) < 3.0f || h < W_WATER + 0.3f) continue;
        if (!spot_free(x, z, s)) continue;
        add_obj(OB_ROCK, x, z, frand() * 6.28f, s);
        w_objs[w_nobjs - 1].model = TM_ROCK1 + (k % 3);
    }

    /* arvores e arbustos: florestas densas em registros compactos (ver "vegetacao") */
    plants_build();
    bake_ground_shade();
    list_lamps();
    skyline_build();
    build_chunks();
    build_water();
    list_water_cells();

}

/* capim perto da camera: cada celula e uma malha de 2 x 2 m, inclinada no plano do terreno */
#define CLUTTER_R 16.0f
void world_draw_clutter(void)
{
    V3 cp = r_cam_pos();
    int i0 = (int)((cp.x - CLUTTER_R) / W_CELL), i1 = (int)((cp.x + CLUTTER_R) / W_CELL);
    int j0 = (int)((cp.z - CLUTTER_R) / W_CELL), j1 = (int)((cp.z + CLUTTER_R) / W_CELL), i, j;
    float V[12];
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i1 > W_CELLS - 1) i1 = W_CELLS - 1;
    if (j1 > W_CELLS - 1) j1 = W_CELLS - 1;
    r_view_matrix(V);
    for (i = i0; i <= i1; i++)
        for (j = j0; j <= j1; j++) {
            int cl = (hash2(i * 7 + 1, j * 13 + 3) > 0.45f && vtex_get(i, j) == TX_GRASS) ? 1 + (int)(hash2(i, j) * 4.0f) + ((i + j) & 3) * 16 : 0, idx, vu, rot, a, b;
            float bx = ((float)i + 0.5f) * W_CELL, bz = ((float)j + 0.5f) * W_CELL, by, sx, sz, c, sn;
            float M[12], MV[12];
            const TreeLod *t;
            if (!cl || dist2d(bx, bz, cp.x, cp.z) > CLUTTER_R) continue;
            by = (HGT(i,j) + HGT(i + 1,j) + HGT(i,j + 1) + HGT(i + 1,j + 1)) * 0.25f;
            if (!r_sphere_visible(v3(bx, by + 0.3f, bz), 1.6f)) continue;
            idx = (TM_GRASS1 + (cl & 15) - 1) * 2;
            t = &tree_lods[idx];
            vu = tree_vu[idx];
            sx = (HGT(i + 1,j) + HGT(i + 1,j + 1) - HGT(i,j) - HGT(i,j + 1)) / (2.0f * W_CELL);
            sz = (HGT(i,j + 1) + HGT(i + 1,j + 1) - HGT(i,j) - HGT(i + 1,j)) / (2.0f * W_CELL);
            rot = cl >> 4;
            c = rot == 0 ? 1.0f : rot == 2 ? -1.0f : 0.0f;
            sn = rot == 1 ? 1.0f : rot == 3 ? -1.0f : 0.0f;
            /* local -> giro em y -> deslocado; a altura segue a inclinacao (sx, sz) do terreno */
            M[0] = c;              M[1] = 0; M[2] = sn;             M[3] = bx;
            M[4] = sx * c - sz * sn; M[5] = 1; M[6] = sx * sn + sz * c; M[7] = by;
            M[8] = -sn;            M[9] = 0; M[10] = c;             M[11] = bz;
            if (vu1_active() && vu >= 0) {
                for (a = 0; a < 3; a++)
                    for (b = 0; b < 4; b++)
                        MV[a * 4 + b] = V[a * 4] * M[b] + V[a * 4 + 1] * M[4 + b] + V[a * 4 + 2] * M[8 + b] +
                                        (b == 3 ? V[a * 4 + 3] : 0.0f);
                if (r_view_dist(v3(bx, by, bz)) > 3.2f) {
                    vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0);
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
                            float wy = M[4] * sp[0] + sp[1] + M[6] * sp[2] + M[7];
                            float wz = M[8] * sp[0] + M[10] * sp[2] + M[11];
                            vx = V[0] * wx + V[1] * wy + V[2] * wz + V[3];
                            vy = V[4] * wx + V[5] * wy + V[6] * wz + V[7];
                            vz = V[8] * wx + V[9] * wy + V[10] * wz + V[11];
                            if (vz - r <= R_NEAR * 1.6f) continue;
                            if (fabsf(vx) + r > 3.6f * (vz - r) || fabsf(vy) + r > 3.6f * (vz - r)) continue;
                            if (!begun) { vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0); begun = 1; }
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
                    V3 p = r_to_view(v3(M[0] * v[0] + M[2] * v[2] + M[3], M[4] * v[0] + v[1] + M[6] * v[2] + M[7],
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

int world_collide(float *x, float *z, float r)
{
    int i, hit = 0;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        if (fabsf(*x - o->x) > 7.0f || fabsf(*z - o->z) > 7.0f) continue;
        if (!nature(o->type) && o->type != OB_BLOCK && o->type != OB_FIRE && prop_info[o->model].hz > 0.0f)
            hit |= push_obb(x, z, r, o, prop_info[o->model].hx * o->s, prop_info[o->model].hz * o->s);
        else if (o->radius > 0.0f) hit |= push_circle(x, z, r, o->x, o->z, o->radius);
    }
    {   /* troncos das arvores (grade da vegetacao) */
        int i0 = (int)((*x - 2.0f) / PG_CELL), i1 = (int)((*x + 2.0f) / PG_CELL);
        int j0 = (int)((*z - 2.0f) / PG_CELL), j1 = (int)((*z + 2.0f) / PG_CELL), j, k;
        if (i0 < 0) i0 = 0;
        if (j0 < 0) j0 = 0;
        if (i1 > PG_N - 1) i1 = PG_N - 1;
        if (j1 > PG_N - 1) j1 = PG_N - 1;
        for (i = i0; i <= i1; i++)
            for (j = j0; j <= j1; j++)
                for (k = pg_start[i * PG_N + j]; k < pg_start[i * PG_N + j + 1]; k++) {
                    const Plant *p = &plants[k];
                    float px = (float)p->x / 64.0f, pz = (float)p->z / 64.0f;
                    if (!(p->flags & 1) || fabsf(px - *x) > 2.0f || fabsf(pz - *z) > 2.0f) continue;
                    hit |= push_circle(x, z, r, px, pz, 0.4f * (float)p->s / 128.0f);
                }
    }
    return hit;
}

/* ---------- desenho ---------- */

/* luz no chao: os pedacos da VU1 perto das fogueiras recebem a luz delas por vertice (somada na VU depois da tinta da noite); os do
   quadro anterior voltam antes a ter so a luz fixa dos lampioes */
static struct { int ci, cj, mesh; } lit_ch[64];
static int nlit_ch;
static void terrain_lights(void)
{
    int k, i, ci, cj, n = r_light_count();
    for (k = 0; k < nlit_ch; k++)
        if (ch_vu[lit_ch[k].ci][lit_ch[k].cj] == lit_ch[k].mesh) vu1_mesh_lamps(lit_ch[k].mesh, world_lamp_k(), LAMP_K);
    nlit_ch = 0;
    if (!vu1_active()) return;
    for (i = 0; i < n; i++) {
        const float *L = r_light(i);
        int ci0 = (int)((L[0] - L[3]) / (CHUNK * W_CELL)), ci1 = (int)((L[0] + L[3]) / (CHUNK * W_CELL));
        int cj0 = (int)((L[2] - L[3]) / (CHUNK * W_CELL)), cj1 = (int)((L[2] + L[3]) / (CHUNK * W_CELL));
        for (ci = ci0 < 0 ? 0 : ci0; ci <= ci1 && ci < NCH; ci++)
            for (cj = cj0 < 0 ? 0 : cj0; cj <= cj1 && cj < NCH; cj++) {
                int mesh = ch_vu[ci][cj], seen = 0;
                if (mesh < 0) continue;
                if (ch_lamp[ci][cj] == 1) { vu1_mesh_lamps(mesh, world_lamp_k(), LAMP_K); ch_lamp[ci][cj] = 2; }
                for (k = 0; k < nlit_ch; k++) if (lit_ch[k].mesh == mesh) seen = 1;
                if (!seen) {
                    if (nlit_ch >= 64) continue;
                    lit_ch[nlit_ch].ci = ci; lit_ch[nlit_ch].cj = cj; lit_ch[nlit_ch].mesh = mesh; nlit_ch++;
                }
                vu1_mesh_light_add(mesh, L);
            }
    }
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

/* um lote de cenario que encosta na camera (MV = modelo -> camera): a VU1 desenha as faces que estao todas na frente e o EE so as
   que ela larga, recortadas */
static void near_batch(int mesh, int b, const float *MV, int mir, int *begun)
{
    static VV vv[60];
    static unsigned char fora[60];
    static const unsigned char tq[2][3] = { { 1, 0, 2 }, { 1, 2, 3 } };       /* quadrilatero guardado 1 0 2 3 */
    int n, quad, tex, i, t, q, nf = 0;
    const float *v0 = vu1_batch_verts(mesh, b, &n, &quad, &tex), *v = v0;
    float k = inv_night();
    for (i = 0; i < n; i++, v += 16) {
        view_pt(&vv[i], MV, v[0], v[1], v[2]);
        fora[i] = (unsigned char)!r_vu_inside(&vv[i]);
        nf += fora[i];
    }
    if (nf < n) {
        if (!*begun) { vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0); *begun = 1; }
        vu1_draw_batch(mesh, b);
    }
    if (!nf) return;
    for (i = 0; i < n; i++) if (fora[i]) fora[i] = 2;                          /* 2: fora; 1: ja pronto para o EE */
    for (i = 0; i < n; i += 3 + quad)
        for (t = 0; t <= quad; t++) {
            int e[3];
            for (q = 0; q < 3; q++) e[q] = i + (quad ? tq[t][q] : q);
            if (!((fora[e[0]] | fora[e[1]] | fora[e[2]]) & 2)) continue;       /* esta a VU1 desenhou */
            for (q = 0; q < 3; q++) {
                VV *o = &vv[e[q]];
                if (fora[e[q]] & 1) continue;
                v = v0 + e[q] * 16;
                o->r = v[8]; o->g = v[9]; o->b = v[10];
                if (tex) { o->r += v[4] * k; o->g += v[5] * k; o->b += v[6] * k; o->u = v[12]; o->v = v[13]; }
                else o->u = o->v = 0.0f;
                r_vv_prep(o);
                fora[e[q]] |= 1;
            }
            ee_tri(&vv[e[0]], &vv[e[1]], &vv[e[2]], tex, mir);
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
    int i;
    if (n < 3) return;
    for (i = 0; i < n; i++) {
        VV *o = &vv[i];
        view_pt(o, ee_V, q[i].x, q[i].y, q[i].z);
        o->r = q[i].r; o->g = q[i].g; o->b = q[i].b; o->u = q[i].u; o->v = q[i].v;
        if (q[i].nl > 0.0f) add_lamp(o, q[i].nl, ee_lampk);
        if (r_light_count()) {            /* fogueiras, como no resto do chao */
            static const V3 up_n = { 0.0f, 1.0f, 0.0f };
            float lt[3];
            r_light_point(v3(q[i].x, q[i].y, q[i].z), &up_n, lt);
            o->r += lt[0] * ee_linv; o->g += lt[1] * ee_linv; o->b += lt[2] * ee_linv;
        }
        r_vv_prep(o);
    }
    r_tri_view_tex(&vv[0], &vv[1], &vv[2], tex);
    if (n == 4) r_tri_view_tex(&vv[0], &vv[2], &vv[3], tex);
}

void world_draw_terrain(void)
{
    static VV vv[CHUNK + 1][CHUNK + 1];
    float V[12];
    int ci, cj, a, b, miss = 0, bi[2] = { -1, -1 }, bj[2] = { -1, -1 };
    float bd[2] = { 1e9f, 1e9f }, ch_r;
    V3 cp0 = r_cam_pos();
    int nlights = r_light_count();
    float linv = inv_night();
    static const V3 up_n = { 0.0f, 1.0f, 0.0f };
    r_view_matrix(V);
    memcpy(ee_V, V, sizeof(V));
    ee_linv = linv;
    ee_lampk = world_lamp_k() * linv;
    {   /* ate onde o chao vai pela VU1: com folga, tudo o que aparece (leva ~1,2 MB); com a memoria apertada (ou uma malha que nao
           coube) o chao de longe e o primeiro a ceder o lugar, aos poucos. O que fica de fora o EE desenha, bem mais devagar */
        static float raio = CH_FAR_R;
        static int fails, hold;
        float mb = plat_free_mb();
        if (vu1_fail_count != fails) { fails = vu1_fail_count; raio -= 8.0f; hold = 300; }
        else if (mb < 1.3f) { raio -= 0.5f; hold = 300; }
        else if (hold > 0) hold--;
        else if (mb > 1.9f) raio += 0.25f;
        raio = clampf(raio, CH_NEAR_R, CH_FAR_R);
        ch_r = raio;
    }
    {   /* a luz dos lampioes ou a escuridao mudaram de passo: as malhas com lampiao por perto precisam da luz nova */
        int lv = (int)(w_window_light * 16.0f + 0.5f), key;
        key = lv | (int)(r_night_amount() * 16.0f + 0.5f) << 8;
        lamp_lv = lv;
        if (key != lamp_key) {
            lamp_key = key;
            for (ci = 0; ci < NCH; ci++) for (cj = 0; cj < NCH; cj++) if (ch_lamp[ci][cj] == 2) ch_lamp[ci][cj] = 1;
            for (a = 0; a < PM_COUNT * 2; a++) if (prop_lit[a] == 2) prop_lit[a] = 1;
        }
    }
    terrain_lights();
    { int cci = (int)(cp0.x / (CHUNK * W_CELL)), ccj = (int)(cp0.z / (CHUNK * W_CELL));
    {   /* salto (acordar na vila, carregar o jogo salvo): solta o terreno do lugar antigo, que a janela
           em volta da camera nao alcanca mais (antes ficava na memoria para sempre) */
        static int pci = -99, pcj = -99;
        if (cci - pci > 1 || pci - cci > 1 || ccj - pcj > 1 || pcj - ccj > 1)
            for (ci = 0; ci < NCH; ci++)
                for (cj = 0; cj < NCH; cj++)
                    if (ch_vu[ci][cj] >= 0 && (ci < cci - 6 || ci > cci + 6 || cj < ccj - 6 || cj > ccj + 6)) {
                        vu1_mesh_free(ch_vu[ci][cj]);
                        ch_vu[ci][cj] = -1;
                    }
        pci = cci; pcj = ccj;
    }
    for (ci = cci - 6 < 0 ? 0 : cci - 6; ci < NCH && ci <= cci + 6; ci++)
        for (cj = ccj - 6 < 0 ? 0 : ccj - 6; cj < NCH && cj <= ccj + 6; cj++) {
            float mn = ch_minh[ci][cj], mx = ch_maxh[ci][cj], dc;
            V3 c = v3(((float)(ci * CHUNK) + CHUNK * 0.5f) * W_CELL, (mn + mx) * 0.5f,
                      ((float)(cj * CHUNK) + CHUNK * 0.5f) * W_CELL);
            float rad = 11.8f + (mx - mn) * 0.5f;
            dc = dist2d(cp0.x, cp0.z, c.x, c.z);
            /* streaming: solta os de longe; dos que faltam, os dois mais perto sao montados no fim do quadro */
            if (ch_vu[ci][cj] < 0) {
                if (dc < ch_r) {
                    miss++;
                    if (dc < bd[0]) { bd[1] = bd[0]; bi[1] = bi[0]; bj[1] = bj[0]; bd[0] = dc; bi[0] = ci; bj[0] = cj; }
                    else if (dc < bd[1]) { bd[1] = dc; bi[1] = ci; bj[1] = cj; }
                }
            } else if (dc > ch_r + CH_KEEP) { vu1_mesh_free(ch_vu[ci][cj]); ch_vu[ci][cj] = -1; }
            if (!r_sphere_visible(c, rad)) continue;

            if (vu1_active() && ch_vu[ci][cj] >= 0) {
                int mesh = ch_vu[ci][cj], nb = vu1_mesh_batches(mesh);
                /* distancia ate a beirada do pedaco (nao ate o centro): a VU1 larga o triangulo que passa por tras da camera, e
                   perto da divisa sobrava um buraco no chao, no canto de baixo da tela */
                float ex = fabsf(cp0.x - c.x) - 8.0f, ez = fabsf(cp0.z - c.z) - 8.0f;
                if (ch_lamp[ci][cj] == 1) { vu1_mesh_lamps(mesh, world_lamp_k(), LAMP_K); ch_lamp[ci][cj] = 2; }
                if (ex > 6.0f || ez > 6.0f) {
                    vu1_draw_static(mesh);
                    if (wvu[ci][cj] >= 0) vu1_draw_static(wvu[ci][cj]);
                    continue;
                }
                /* perto da camera: cada lote que fica bem na frente do plano de perto vai pela VU1; so os que encostam na
                   camera ou saem muito pelos lados vao pelo EE (que recorta) */
                if (nb > 0 && vu1_room(nb * 3)) {
                    int bb, begun = 0;
                    for (bb = 0; bb < nb; bb++) {
                        const float *sp = vu1_batch_sphere(mesh, bb);
                        float r = sp[3] * 1.05f;
                        float vx = V[0] * sp[0] + V[1] * sp[1] + V[2] * sp[2] + V[3];
                        float vy = V[4] * sp[0] + V[5] * sp[1] + V[6] * sp[2] + V[7];
                        float vz = V[8] * sp[0] + V[9] * sp[1] + V[10] * sp[2] + V[11];
                        if (!r_view_sphere_visible(vx, vy, vz, r)) continue;        /* fora da tela */
                        if (vz - r > 1.2f && fabsf(vx) + r < 3.0f * (vz - r) && fabsf(vy) + r < 3.0f * (vz - r)) {
                            if (!begun) { vu1_begin_skinned((const float (*)[12])V, 1, 0.0f, 0, 0, 0, 0); begun = 1; }
                            vu1_draw_batch(mesh, bb);
                        } else near_batch(mesh, bb, V, 0, &begun);
                    }
                    goto water_ee;
                }
            }

            for (a = 0; a <= CHUNK; a++)
                for (b = 0; b <= CHUNK; b++) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b;
                    VV *v = &vv[a][b];
                    view_pt(v, V, (float)i * W_CELL, HGT(i,j), (float)j * W_CELL);
                    /* com textura a neblina e do GS: cor sem neblina */
                    { Col cc = vcol_get(i, j); v->r = cc.r; v->g = cc.g; v->b = cc.b; }
                    if (nlights) {        /* fogueiras: luz somada depois da tinta da noite (por isso o linv) */
                        float lt[3];
                        r_light_point(v3((float)i * W_CELL, HGT(i,j), (float)j * W_CELL), &up_n, lt);
                        v->r += lt[0] * linv; v->g += lt[1] * linv; v->b += lt[2] * linv;
                    }
                    v->u = (float)i * W_CELL * T_UV; v->v = (float)j * W_CELL * T_UV;
                }
            if (lamp_lv) {
                V3 L[12];
                int nl = chunk_lamps(ci, cj, L, 12);
                if (nl)
                    for (a = 0; a <= CHUNK; a++)
                        for (b = 0; b <= CHUNK; b++) {
                            int i = ci * CHUNK + a, j = cj * CHUNK + b;
                            add_lamp(&vv[a][b], lamp_ground(v3((float)i * W_CELL, HGT(i,j), (float)j * W_CELL), L, nl), ee_lampk);
                        }
            }
            for (a = 0; a <= CHUNK; a++) for (b = 0; b <= CHUNK; b++) r_vv_prep(&vv[a][b]);
            for (a = 0; a < CHUNK; a++)
                for (b = 0; b < CHUNK; b++) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b, t;
                    for (t = 0; t < 2; t++) {
                        VV q[3];
                        float suv[3][2];
                        int k;
                        for (k = 0; k < 3; k++) q[k] = vv[a + ter_tri[t * 3 + k][0]][b + ter_tri[t * 3 + k][1]];
                        if (steep_uv(i, j, t, suv))
                            for (k = 0; k < 3; k++) { q[k].u = suv[k][0]; q[k].v = suv[k][1]; r_vv_prep(&q[k]); }
                        r_tri_view_tex(&q[0], &q[1], &q[2], ground_tex(i, j));
                    }
                }
            /* estradas e pracas: completas so perto (no PC sempre passam por aqui). Medir a estrada custa caro: num pedaco de longe
               que ja vai ganhar a malha da VU1 (um por quadro), ela espera a malha */
            if (!vu1_active() || dc < 40.0f || dc >= ch_r) {
                chunk_plaza(ci, cj, dc < 34.0f, emit_ee);
                chunk_camp(ci, cj, dc < 34.0f, emit_ee);
                chunk_roads(ci, cj, dc < 34.0f, emit_ee);
            }

            /* agua perto da camera: pelo EE (recorta), com a mesma cor por profundidade */
          water_ee:
            if (mn < W_WATER)
                for (a = 0; a < CHUNK; a += 2)
                    for (b = 0; b < CHUNK; b += 2) {
                        int i = ci * CHUNK + a, j = cj * CHUNK + b, t;
                        VV q[6];
                        if (!water_cell(i, j)) continue;
                        for (t = 0; t < 6; t++) {
                            int xi = i + wq[t][0], zi = j + wq[t][1];
                            float x = (float)xi * W_CELL, z = (float)zi * W_CELL;
                            V3 p = r_to_view(v3(x, W_WATER, z));
                            Col cw = water_col(xi, zi);
                            q[t].x = p.x; q[t].y = p.y; q[t].z = p.z;
                            q[t].r = cw.r; q[t].g = cw.g; q[t].b = cw.b;
                            q[t].u = x * 0.18f; q[t].v = z * 0.18f;
                            r_vv_prep(&q[t]);
                        }
                        r_tri_view_tex(&q[0], &q[1], &q[2], TX_WATER);
                        r_tri_view_tex(&q[3], &q[4], &q[5], TX_WATER);
                    }
        } }
    /* um pedaco por quadro; dois depois de um salto (carregar o jogo, acordar na vila), quando faltam muitos */
    if (vu1_ready())
        for (a = 0; a < (miss > 12 && pre_ci < 0 ? 2 : 1); a++) if (bi[a] >= 0) ch_vu[bi[a]][bj[a]] = build_chunk(bi[a], bj[a]);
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
            int n, quad, tex;
            vu1_batch_verts(vu, b, &n, &quad, &tex);
            /* folhas encostando na camera somem (como entrar na moita): nada de recortar no EE */
            if (tex >= TX_LEAVES && tex <= TX_BUSHLEAF && z0 <= R_NEAR * 1.6f) continue;
            if (dentro) ee_batch(vu, b, MV, mir); else near_batch(vu, b, MV, mir, &begun);
        }
    }
    return 1;
}

/* arvore, pedra, toco ou arbusto; lodd = distancia da troca perto/longe */
static void draw_nature(int type, int model, float ox, float oy, float oz, float yaw, float s, float d, float lodd)
{
    int idx = model * 2 + (d > lodd), k, q;
    const TreeLod *t = &tree_lods[idx];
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
static void ee_prop(const PropLod *t, const float *MV, int mir)
{
    int f, k, i = 0, n = t->nq + t->nt;
    float lk = world_lamp_k() * inv_night(), lg = LAMP_K * inv_night();
    for (f = 0; f < n; f++) {
        VV vv[4];
        int nv = f < t->nq ? 4 : 3, tex = PROP_TEX(t->tex[f]);
        for (k = 0; k < nv; k++, i++) {
            const short *p = t->pos + i * 3, *u = t->uv + i * 2;
            const unsigned char *c = t->col + i * 4;
            view_pt(&vv[k], MV, (float)p[0] * PROP_SCALE, (float)p[1] * PROP_SCALE, (float)p[2] * PROP_SCALE);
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
static int prop_mesh(const PropLod *t)
{
    static const unsigned char two[6] = { 0, 1, 2, 0, 2, 3 };
    int f, k, base = 0, n = t->nq + t->nt;
    if (!n || !vu1_ready() || !vu1_mesh_begin2(t->nq * 2 + t->nt)) return -1;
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
            vu1_mesh_vertex_lamp((float)p[0] * PROP_SCALE, (float)p[1] * PROP_SCALE, (float)p[2] * PROP_SCALE, c[0], c[1], c[2],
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
        if (nature(o->type) || (o->type == OB_FIRE && !IS_CAMPFIRE(o)) || o->type == OB_BLOCK || fabsf(o->x - cp.x) > 60.0f || fabsf(o->z - cp.z) > 60.0f) continue;
        d = dist2d(o->x, o->z, cp.x, cp.z) - prop_info[o->model].lod;
        if (d < best[o->model]) best[o->model] = d;
    }
    for (k = 0; k < PM_COUNT; k++)
        if (prop_vu[k * 2] >= 0 && best[k] > PROP_OUT) { vu1_mesh_free(prop_vu[k * 2]); prop_vu[k * 2] = -1; }
    if (wait_ > 0) { wait_--; return; }
    for (; n > 0; n--) {
        int w = -1;
        for (k = 0; k < PM_COUNT; k++)
            if (prop_vu[k * 2] < 0 && prop_lods[k * 2].nq + prop_lods[k * 2].nt > 0 && best[k] < PROP_IN && (w < 0 || best[k] < best[w])) w = k;
        if (w < 0) return;
        prop_vu[w * 2] = prop_mesh(&prop_lods[w * 2]);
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

static void draw_prop(const Obj *o, float d)
{
    int far_ = d > prop_info[o->model].lod, idx, vu;
    float M[12], MV[12];
    if (!far_ && vu1_active() && prop_vu[o->model * 2] < 0) far_ = 1;           /* a de perto ainda nao veio */
    idx = o->model * 2 + far_;
    if (!prop_lods[idx].nq && !prop_lods[idx].nt) return;                      /* nao aparece de longe */
    inst_matrix(M, o->x, o->y, o->z, o->yaw, o->tilt, o->s, o->mir);
    inst_view(MV, M);
    vu = prop_vu[idx];
    if (vu >= 0 && prop_lit[idx] == 1) { vu1_mesh_lamps(vu, world_lamp_k(), LAMP_K); prop_lit[idx] = 2; }
    if (vu_model(vu, MV, o->s, d, prop_lods[idx].radius, o->mir < 0.0f, cam_inside(o))) return;
    ee_prop(&prop_lods[idx], MV, o->mir < 0.0f);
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
        ch = prop_chimney[o->model];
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
    if (nature(o->type) || o->type == OB_FIRE || o->type == OB_BLOCK) return dist;
    for (k = 0; k < 4 && prop_lamps[o->model][k][1] >= 0.0f; k++) {
        const float *l = prop_lamps[o->model][k];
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

void world_draw_objects(void)
{
    int i;
    V3 cp = r_cam_pos();
    prop_stream(cp);
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float bound, d;
        V3 c;
        int lit;
        if (o->type == OB_BLOCK || (o->type == OB_FIRE && !IS_CAMPFIRE(o)) || fabsf(o->x - cp.x) > 70.0f || fabsf(o->z - cp.z) > 70.0f) continue;
        if (nature(o->type)) {
            bound = 1.2f * (o->s > 1.0f ? o->s : 1.0f);
            c = v3(o->x, o->y + bound * 0.6f, o->z);
        } else {    /* esfera em volta do modelo */
            const PropLod *t = &prop_lods[o->model * 2];
            float h = t->height * o->s * 0.5f, r = t->radius * o->s;
            bound = sqrtf(h * h + r * r);
            c = v3(o->x, o->y + h, o->z);
        }
        if (!r_sphere_visible(c, bound) || cam_under(o, cp)) continue;
        d = r_view_dist(c);
        /* casas, taverna e lampioes ja tem a propria luz por vertice */
        lit = !nature(o->type) && prop_lamps[o->model][0][1] >= 0.0f ? 0 : r_firelight_begin(c, bound);
        if (nature(o->type)) draw_nature(o->type, o->model, o->x, o->y, o->z, o->yaw, o->s, d, 15.0f);
        else draw_prop(o, d);
        if (lit) r_firelight_end();
    }
}

/* arvores e arbustos: modelo 3D perto da camera, impostor (sprite do atlas) mais longe.
   A distancia do modelo se ajusta sozinha: no meio da mata fechada ela encolhe para o quadro
   nao pesar; no campo aberto ela cresce */
static float plant_model_d = 26.0f;
static int plants_models, plants_sprites;
void world_draw_plants(void)
{
    V3 cp = r_cam_pos();
    float reach = R_DRAW_FAR + 6.0f;
    int i0 = (int)((cp.x - reach) / PG_CELL), i1 = (int)((cp.x + reach) / PG_CELL);
    int j0 = (int)((cp.z - reach) / PG_CELL), j1 = (int)((cp.z + reach) / PG_CELL), i, j, k;
    int models = 0, sprites = 0;
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i1 > PG_N - 1) i1 = PG_N - 1;
    if (j1 > PG_N - 1) j1 = PG_N - 1;
    for (i = i0; i <= i1; i++)
        for (j = j0; j <= j1; j++) {
            int c0 = pg_start[i * PG_N + j], c1 = pg_start[i * PG_N + j + 1];
            float mn = ch_minh[i][j], mx = ch_maxh[i][j];
            if (c0 == c1) continue;
            if (!r_sphere_visible(v3(((float)i + 0.5f) * PG_CELL, (mn + mx) * 0.5f + 3.5f, ((float)j + 0.5f) * PG_CELL),
                                  11.4f + (mx - mn) * 0.5f + 5.0f))
                continue;
            for (k = c0; k < c1; k++) {
                const Plant *p = &plants[k];
                float s = (float)p->s / 128.0f, x = (float)p->x / 64.0f, y = (float)p->y / 64.0f, z = (float)p->z / 64.0f;
                int tree = p->flags & 1, cell = tree ? p->model - TM_OAK1 : 3;
                float S = tex_imp_info[cell][0] * s, d;
                V3 c = v3(x, y + S * 0.5f, z);
                if (!r_sphere_visible(c, S * 0.62f)) continue;
                d = r_view_dist(c);
                if (tree ? d < plant_model_d : d < 15.0f) {
                    int lit = r_firelight_begin(c, S * 0.5f);
                    draw_nature(tree ? OB_PINE : OB_BUSH, p->model, x, y, z, (float)p->yaw * (6.2831853f / 256.0f), s, d,
                                tree ? 10.0f : 7.0f);
                    if (lit) r_firelight_end();
                    models += tree;
                } else if (tree || d < 40.0f) {
                    float sx, sy, hw, hh, q, fog;
                    float by = y + (tree ? -0.15f : -0.03f) + tex_imp_info[cell][1] * s;
                    if (!r_billboard(v3(x, by + S * 0.5f, z), S * 0.5f, S * 0.5f, &sx, &sy, &hw, &hh, &q, &fog)) continue;
                    plat_tree_sprite(sx, sy, hw, hh, q, cell, (int)((float)tex_imp_shade * (1.0f - 0.8f * r_night_amount())),
                                     fog, hh < 20.0f);
                    sprites++;
                }
            }
        }
    /* mata fechada: menos arvores em 3D; campo aberto: mais */
    if (models > 22 && plant_model_d > 14.0f) plant_model_d -= 0.15f;
    else if (models < 14 && plant_model_d < 30.0f) plant_model_d += 0.15f;
    plants_models = models;
    plants_sprites = sprites;
#ifdef HOST_BUILD
    if (getenv("PLANTSTAT")) fprintf(stderr, "arvores: %d em 3D, %d impostores, 3D ate %.1f m\n", models, sprites, plant_model_d);
#endif
}

void world_plants_stats(int *models, int *sprites, float *model_d)
{
    *models = plants_models; *sprites = plants_sprites; *model_d = plant_model_d;
}
