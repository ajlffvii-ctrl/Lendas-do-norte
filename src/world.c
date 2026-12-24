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
static int vtex_get(int i,int j){return (vtex[i][j/2] >> ((j&1)*4)) & 15;}
static void vtex_set(int i,int j,int t){vtex[i][j/2] = (unsigned char)((vtex[i][j/2] & (j&1?15:240)) | (t << ((j&1)*4)));}
static float ch_minh[NCH][NCH], ch_maxh[NCH][NCH];
static int tree_vu[TREE_NMODELS * 2];   /* malha da VU1 de cada modelo da natureza (perto, longe) */
static int prop_vu[PM_COUNT * 2];       /* malha da VU1 das casas e objetos da vila */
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

static void bake_objects(void);
static int inst_type(int type);

static unsigned rng_state = 12345u;
static float frand(void)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (float)((rng_state >> 8) & 0xFFFF) / 65535.0f;
}

/* distancia do ponto ao caminho vila -> ruinas */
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
static float seg_dist(float x, float z, float ax, float az, float bx, float bz)
{
    float dx = bx - ax, dz = bz - az;
    float t = clampf(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
    return dist2d(x, z, ax + dx * t + sinf(t * 6.0f) * 3.0f, az + dz * t);
}
static float path_dist(float x, float z)
{
    float d = seg_dist(x, z, VILLAGE_X + 6.0f, VILLAGE_Z - 6.0f, RUIN_X - 6.0f, RUIN_Z + 6.0f);
    int i;
    for (i = 1; i < 4; i++) {
        float e = seg_dist(x, z, VILLAGE_X, VILLAGE_Z, vilas[i][0], vilas[i][1]);
        if (e < d) d = e;
    }
    return d;
}

static float raw_height(float x, float z)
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
    dr = dist2d(x, z, RUIN_X, RUIN_Z);
    h = lerpf(h, 7.5f, smooth(17.0f, 11.0f, dr));
    return h;
}

float world_height(float x, float z)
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

static float obj_radius(int type, float s)
{
    switch (type) {
    case OB_SIGN: return s >= 0.99f ? 0.2f : 0.0f;
    case OB_PINE: return 0.45f * s;
    case OB_ROCK: return 0.75f * s;
    case OB_CRATE: return 0.55f * s;
    case OB_WELL: return 1.1f;
    case OB_PILLAR: case OB_PILLAR_BROKEN: return 0.65f;
    case OB_ALTAR: return 1.5f;
    case OB_FIRE: return 0.7f;
    case OB_STUMP: return 0.45f;
    case OB_STALL: return 1.0f;
    case OB_FORGE: return 1.6f;
    case OB_TABLE: return 1.0f;
    case OB_BARREL: return 0.45f;
    default: return 0.0f;
    }
}

static void add_obj(int type, float x, float z, float yaw, float s)
{
    Obj *o;
    if (w_nobjs >= MAX_OBJS) return;
    o = &w_objs[w_nobjs++];
    o->type = type; o->x = x; o->z = z; o->yaw = yaw; o->s = s;
    o->y = world_height(x, z);
    o->radius = obj_radius(type, s);
    o->model = type == OB_HOUSE ? PM_HOUSE : type == OB_FENCE ? PM_FENCE : type == OB_CRATE ? PM_CRATE :
               type == OB_WELL ? PM_WELL : type == OB_TAVERN ? PM_TAVERN : type == OB_STALL ? PM_STALL :
               type == OB_FORGE ? PM_FORGE : type == OB_TABLE ? PM_TABLE : type == OB_BARREL ? PM_BARREL :
               type == OB_STUMP ? TM_STUMP1 : type == OB_ROCK ? TM_ROCK1 : type == OB_BUSH ? TM_BUSH1 : 0;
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

/* lugar livre para planta: longe das vilas, ruinas, trilhas, agua, neve, encostas e construcoes */
static int plant_spot(float x, float z, float h, int tree)
{
    int i;
    float pad = tree ? 1.0f : 0.0f;
    if (dist2d(x, z, VILLAGE_X, VILLAGE_Z + 6.0f) < 28.0f + pad * 4.0f) return 0;
    for (i = 1; i < 4; i++) if (dist2d(x, z, vilas[i][0], vilas[i][1]) < 17.0f + pad * 4.0f) return 0;
    if (dist2d(x, z, RUIN_X, RUIN_Z) < 18.0f + pad * 3.0f) return 0;
    if (dist2d(x, z, 264.0f, 292.0f) < 4.0f) return 0;            /* bau escondido */
    if (dist2d(x, z, qsite[0][0], qsite[0][1]) < 3.0f) return 0;   /* machado perdido (na mata, mas visivel) */
    if (dist2d(x, z, qsite[1][0], qsite[1][1]) < 9.0f + pad * 3.0f) return 0;    /* toca dos lobos */
    if (dist2d(x, z, qsite[2][0], qsite[2][1]) < 10.0f + pad * 3.0f) return 0;   /* tumulo */
    for (i = 0; i < N_CAMPS; i++)
        if (dist2d(x, z, camps[i][0], camps[i][1]) < 9.0f + pad * 4.0f) return 0;      /* acampamentos */
    if (h < W_WATER + 0.6f + pad * 0.1f || h > 13.0f - pad) return 0;
    if (path_dist(x, z) < 2.8f + pad) return 0;
    if (world_normal(x, z).y < 0.78f) return 0;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float m = (o->type == OB_HOUSE || o->type == OB_TAVERN) ? (tree ? 9.0f : 6.5f) : o->radius + 1.0f + pad;
        if (fabsf(o->x - x) < m && fabsf(o->z - z) < m && dist2d(x, z, o->x, o->z) < m) return 0;
    }
    return 1;
}

/* ---------- lugares, missoes das vilas e placas ---------- */
static const char *place_names[N_PLACES] = { "PEDRAFRIA", "FREIXAL", "VENTOALTO", "BRUMAFUNDA", "RUÍNAS DE VALDRUN" };
const char *world_place_name(int i) { return i >= 0 && i < N_PLACES ? place_names[i] : ""; }
void world_place_pos(int i, float *x, float *z)
{
    if (i >= 0 && i < 4) { *x = vilas[i][0]; *z = vilas[i][1]; }
    else { *x = RUIN_X; *z = RUIN_Z; }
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
            if (h < W_WATER + 1.0f || h > 11.0f || world_normal(x, z).y < 0.88f || path_dist(x, z) < 10.0f) continue;
            for (i = 0; i < 4; i++) if (i != vila && dist2d(x, z, vilas[i][0], vilas[i][1]) < 60.0f) ok = 0;
            if (dist2d(x, z, RUIN_X, RUIN_Z) < 40.0f || !ok) continue;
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
   tocas: mata fechada, longe das vilas e das ruinas */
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
            if (h < W_WATER + 1.0f || h > 11.0f || world_normal(x, z).y < 0.9f || path_dist(x, z) < 14.0f) continue;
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
        if (!ok || dist2d(x, z, RUIN_X, RUIN_Z) < 70.0f || path_dist(x, z) < 12.0f) continue;
        y = world_height(x, z);
        if (y < W_WATER + 1.0f || y > 11.0f || world_normal(x, z).y < 0.85f) continue;
        dens[n][0] = x; dens[n][1] = z; n++;
    }
    for (; n < N_DENS; n++) { dens[n][0] = dens[0][0]; dens[n][1] = dens[0][1]; }
}

/* matilhas extras: manchas de mata mais fechada, longe das vilas, tocas, acampamentos e ruinas */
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
        if (!ok || dist2d(x, z, RUIN_X, RUIN_Z) < 100.0f || path_dist(x, z) < 10.0f) continue;
        for (i = 0; i < 3 && ok; i++) if (dist2d(x, z, qsite[i][0], qsite[i][1]) < 50.0f) ok = 0;
        if (!ok) continue;
        y = world_height(x, z);
        if (y < W_WATER + 1.0f || y > 11.0f || world_normal(x, z).y < 0.85f) continue;
        pts[n][0] = x; pts[n][1] = z; n++;
    }
    return n;
}

#define MAX_SIGNS 16
static struct { float x, y, z; const char *text; } signs[MAX_SIGNS];
static int nsigns;
int world_sign_count(void) { return nsigns; }
const char *world_sign_label(int i, V3 *p) { *p = v3(signs[i].x, signs[i].y, signs[i].z); return signs[i].text; }

/* poste com uma ou duas tabuas (para onde a estrada leva) */
static void add_sign(float x, float z, float yaw1, const char *t1, float yaw2, const char *t2)
{
    float y = world_height(x, z);
    add_obj(OB_SIGN, x, z, yaw1, 1.0f);
    if (nsigns < MAX_SIGNS) {
        signs[nsigns].x = x + sinf(yaw1) * 0.55f; signs[nsigns].y = y + 1.74f; signs[nsigns].z = z + cosf(yaw1) * 0.55f;
        signs[nsigns++].text = t1;
    }
    if (t2) {
        add_obj(OB_SIGN, x, z, yaw2, 0.5f);
        if (nsigns < MAX_SIGNS) {
            signs[nsigns].x = x + sinf(yaw2) * 0.55f; signs[nsigns].y = y + 1.46f; signs[nsigns].z = z + cosf(yaw2) * 0.55f;
            signs[nsigns++].text = t2;
        }
    }
}

/* vilas novas: locais das missoes (tumulo com pedras de pe, toca com pedras) e placas nas estradas */
static void villages_extra(void)
{
    int i, k;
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
        for (q = 0; q < w_nobjs; q++)
            if (w_objs[q].type == OB_FIRE) fprintf(stderr, "fogo %.1f %.2f %.1f s=%.2f\n", w_objs[q].x, w_objs[q].y, w_objs[q].z, w_objs[q].s);
    }
#endif
    for (k = 0; k < N_CAMPS; k++) {
        float cx = camps[k][0], cz = camps[k][1], yw = (float)k * 1.7f;
        add_obj(OB_FIRE, cx, cz, 0.0f, 1.0f);
        add_obj(OB_CRATE, cx + sinf(yw + 2.0f) * 4.0f, cz + cosf(yw + 2.0f) * 4.0f, yw, 1.0f);
        add_obj(OB_CRATE, cx + sinf(yw + 2.3f) * 4.6f, cz + cosf(yw + 2.3f) * 4.6f, yw + 0.6f, 0.8f);
        add_obj(OB_BARREL, cx + sinf(yw - 2.0f) * 4.2f, cz + cosf(yw - 2.0f) * 4.2f, 0.0f, 1.0f);
    }
#ifdef HOST_BUILD
    if (getenv("SITES")) fprintf(stderr, "locais: machado %.1f %.1f  toca %.1f %.1f  tumulo %.1f %.1f\n",
                                 qsite[0][0], qsite[0][1], qsite[1][0], qsite[1][1], qsite[2][0], qsite[2][1]);
#endif
    for (k = 0; k < 6; k++) {   /* tumulo: anel de pedras de pe quebradas e um altar */
        float a = (float)k * 1.0472f + 0.3f;
        add_obj(OB_PILLAR_BROKEN, qsite[2][0] + sinf(a) * 5.5f, qsite[2][1] + cosf(a) * 5.5f, a, 1.0f);
    }
    add_obj(OB_ALTAR, qsite[2][0], qsite[2][1], 0.4f, 1.0f);
    for (k = 0; k < 5; k++) {   /* toca: pedras grandes em meia-lua */
        float a = (float)k * 0.7f - 1.4f;
        add_obj(OB_ROCK, qsite[1][0] + sinf(a) * 4.0f, qsite[1][1] + cosf(a) * 4.0f, a * 2.0f, 1.3f + 0.2f * (float)(k & 1));
        w_objs[w_nobjs - 1].model = TM_ROCK1 + (k % 3);
    }
    for (i = 1; i < 4; i++) {
        float dx = vilas[i][0] - VILLAGE_X, dz = vilas[i][1] - VILLAGE_Z, l = sqrtf(dx * dx + dz * dz);
        float ux = dx / l, uz = dz / l, nx = uz, nz = -ux, yaw = atan2f(ux, uz);
        /* saindo de Pedrafria e chegando na vila */
        add_sign(VILLAGE_X + ux * 27.0f + nx * 2.3f, VILLAGE_Z + uz * 27.0f + nz * 2.3f, yaw, place_names[i], yaw + PI_F, "PEDRAFRIA");
        add_sign(vilas[i][0] - ux * 18.0f + nx * 2.3f, vilas[i][1] - uz * 18.0f + nz * 2.3f, yaw, place_names[i], yaw + PI_F, "PEDRAFRIA");
    }
    {   /* trilha das ruinas */
        float ax = VILLAGE_X + 6.0f, az = VILLAGE_Z - 6.0f, dx = RUIN_X - 6.0f - ax, dz = RUIN_Z + 6.0f - az;
        float l = sqrtf(dx * dx + dz * dz), ux = dx / l, uz = dz / l, yaw = atan2f(ux, uz);
        add_sign(ax + ux * 22.0f + uz * 2.2f, az + uz * 22.0f - ux * 2.2f, yaw, place_names[4], yaw + PI_F, "PEDRAFRIA");
    }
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

/* pedacos de terreno para a VU1 em streaming (~27 KB cada): os que aparecem (a vista acaba em 50 m) ficam na memoria. Com ela
   apertada so ficam os de perto, e os de longe vao pelo EE, que levava uns 7 ms por quadro com eles */
#define CH_FAR_R   68.0f
#define CH_NEAR_R  30.0f
#define CH_KEEP    12.0f      /* folga para soltar (nao montar e soltar na divisa) */
static int build_chunk(int i, int j)
{
    int a, b, t;
    if (!vu1_ready() || !vu1_mesh_begin(CHUNK * CHUNK * 6)) return -1;
    for (a = 0; a < CHUNK; a++)
        for (b = 0; b < CHUNK; b++) {
            int x0 = i * CHUNK + a, z0 = j * CHUNK + b, st = 0;
            float suv[3][2];
            for (t = 0; t < 6; t++) {
                int xi = x0 + ter_tri[t][0], zi = z0 + ter_tri[t][1];
                Col c = vcol_get(xi, zi);
                float wx = (float)xi * W_CELL, wz = (float)zi * W_CELL, u = wx * T_UV, v = wz * T_UV;
                if (t % 3 == 0) st = steep_uv(x0, z0, t / 3, suv);
                if (st) { u = suv[t % 3][0]; v = suv[t % 3][1]; }
                vu1_mesh_vertex_tex(wx, HGT(xi,zi), wz, c.r, c.g, c.b, u, v, vtex_get(x0, z0));
            }
        }
    return vu1_mesh_end();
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

void world_init(void)
{
    int i, j, k;
    V3 n;

    hgt_lut_init();
    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++)
            hgt[i][j] = hgt_enc(raw_height((float)i * W_CELL, (float)j * W_CELL));

    /* cores por vertice com luz pre-calculada */
    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++) {
            float x = (float)i * W_CELL, z = (float)j * W_CELL, h = HGT(i,j);
            float nz = fbm(x * 0.15f + 100.0f, z * 0.15f), d;
            V3 sun = v3norm(v3(0.45f, 0.8f, -0.35f));
            Col c = colmix(col(72, 104, 48), col(112, 118, 60), nz);   /* grama de tundra */
            int tx = TX_GRASS;
            n = world_normal(x, z);
            {   /* bordas da terra batida irregulares (manchas), com cascalho cinza no meio do caminho */
                float rn = fbm(x * 0.33f + 7.0f, z * 0.33f + 3.0f) - 0.5f;
                float gv = fbm(x * 0.6f + 31.0f, z * 0.6f + 17.0f);
                if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 13.0f) {
                    c = colmix(c, col(118, 98, 68), 0.45f);
                    if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 9.0f + rn * 5.0f) tx = TX_DIRT;
                }
                if (path_dist(x, z) < 2.2f + rn * 1.8f) {
                    c = colmix(col(128, 104, 72), col(124, 120, 112), smooth(0.5f, 0.72f, gv));
                    tx = TX_DIRT;
                } else if (path_dist(x, z) < 3.4f + rn * 1.8f)
                    c = colmix(c, col(120, 106, 70), 0.35f);      /* grama pisada na beira */
            }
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
            if (dist2d(x, z, RUIN_X, RUIN_Z) < 11.0f) { c = colmix(c, col(110, 106, 96), 0.55f); tx = TX_DIRT; }
            vtex_set(i, j, tx);
            /* nas encostas a textura anda junto com a altura (sem esticar a pedra nos paredoes) */
            d = v3dot(n, sun);
            if (d < 0) d = 0;
            vcol_set(i, j, colscale(c, 0.5f + 0.6f * d));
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
    for (i = 0; i < PM_COUNT * 2; i++) {
        const TreeLod *t = &prop_lods[i];
        prop_vu[i] = -1;
        if (!vu1_ready() || !vu1_mesh_begin(t->nverts)) continue;
        for (k = 0; k < t->nverts; k++) {
            const float *v = t->v + k * 8;
            vu1_mesh_vertex_tex(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], t->tex[k / 3]);
        }
        prop_vu[i] = vu1_mesh_end();
    }

    w_nobjs = 0;

    /* vila */
    add_obj(OB_HOUSE, VILLAGE_X - 7.0f, VILLAGE_Z - 6.0f, 0.15f, 1.0f);
    add_obj(OB_HOUSE, VILLAGE_X + 7.5f, VILLAGE_Z - 6.5f, -0.25f, 1.0f);
    add_obj(OB_HOUSE, VILLAGE_X - 7.5f, VILLAGE_Z + 7.0f, PI_F - 0.2f, 1.0f);
    add_obj(OB_HOUSE, VILLAGE_X + 7.0f, VILLAGE_Z + 7.5f, PI_F + 0.3f, 1.0f);
    w_objs[1].model = PM_SMITH;     /* ferraria */
    w_objs[2].model = PM_SHOP;      /* armazem */
    add_obj(OB_WELL, VILLAGE_X, VILLAGE_Z, 0.3f, 1.0f);
    add_obj(OB_TAVERN, TAVERN_X, TAVERN_Z, PI_F, 1.0f);
    {   /* forja ao lado da ferraria, banca na frente do armazem, mesas e barris da taverna */
        V3 p = world_house_point(1, 5.3f, 0.6f);
        add_obj(OB_FORGE, p.x, p.z, w_objs[1].yaw, 1.0f);
        p = world_house_point(1, 5.3f, 0.75f);
        add_obj(OB_FIRE, p.x, p.z, 0.0f, 0.45f);
        w_objs[w_nobjs - 1].y += 0.78f;
        w_objs[w_nobjs - 1].radius = 0.0f;
        p = world_house_point(2, 1.9f, 4.4f);
        add_obj(OB_STALL, p.x, p.z, w_objs[2].yaw, 1.0f);
    }
    add_obj(OB_TABLE, TAVERN_X - 3.4f, TAVERN_Z - 5.6f, 0.08f, 1.0f);
    add_obj(OB_TABLE, TAVERN_X + 3.2f, TAVERN_Z - 5.9f, -0.12f, 1.0f);
    add_obj(OB_BARREL, TAVERN_X - 5.5f, TAVERN_Z - 3.0f, 0.0f, 1.0f);
    add_obj(OB_BARREL, TAVERN_X - 5.6f, TAVERN_Z - 2.1f, 1.0f, 1.0f);
    add_obj(OB_BARREL, TAVERN_X + 5.5f, TAVERN_Z - 2.9f, 0.4f, 1.0f);
    { int i; for (i = 1; i < 4; i++) {
        float vx = vilas[i][0], vz = vilas[i][1];
        add_obj(OB_HOUSE, vx - 7.0f, vz - 6.0f, 0.15f, 1.0f);
        add_obj(OB_HOUSE, vx + 7.5f, vz - 6.5f, -0.25f, 1.0f);
        add_obj(OB_HOUSE, vx - 7.5f, vz + 7.0f, PI_F - 0.2f, 1.0f);
        add_obj(OB_HOUSE, vx + 7.0f, vz + 7.5f, PI_F + 0.3f, 1.0f);
        add_obj(OB_WELL, vx, vz, 0.3f, 1.0f);
        add_obj(OB_FIRE, vx + 3.0f, vz + 3.0f, 0.0f, 0.45f);
        add_obj(OB_CRATE, vx - 3.0f, vz + 2.0f, 0.4f, 1.0f);
        add_obj(OB_BARREL, vx + 4.0f, vz - 2.0f, 0.0f, 1.0f);
    } }
    villages_extra();
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z, PI_F * 0.5f, 1.0f);
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z + 4.0f, PI_F * 0.5f, 1.0f);
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z - 4.0f, PI_F * 0.5f, 1.0f);
    add_obj(OB_STUMP, VILLAGE_X + 3.0f, VILLAGE_Z + 3.5f, 0.0f, 1.0f);
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z + 8.0f, PI_F * 0.5f, 1.0f);
    add_obj(OB_CRATE, VILLAGE_X - 2.9f, VILLAGE_Z - 7.6f, 0.3f, 1.0f);
    add_obj(OB_CRATE, VILLAGE_X - 1.9f, VILLAGE_Z - 7.9f, 0.9f, 0.8f);
    add_obj(OB_CRATE, VILLAGE_X + 11.3f, VILLAGE_Z + 5.4f, -0.4f, 1.0f);

    /* ruinas: anel de pilares com dois arcos */
    for (k = 0; k < 8; k++) {
        float a = (float)k * PI_F * 0.25f;
        float x = RUIN_X + 9.0f * cosf(a), z = RUIN_Z + 9.0f * sinf(a);
        float yaw = atan2f(-cosf(a), -sinf(a));
        if (k == 3 || k == 7) add_obj(OB_ARCH, x, z, yaw, 1.0f);
        else if (k == 1 || k == 5) add_obj(OB_PILLAR_BROKEN, x, z, yaw, 1.0f);
        else add_obj(OB_PILLAR, x, z, yaw, 1.0f);
    }
    add_obj(OB_ALTAR, RUIN_X + 1.5f, RUIN_Z - 1.5f, 0.785f, 1.0f);
    add_obj(OB_PILLAR_BROKEN, RUIN_X - 14.0f, RUIN_Z + 4.0f, 0.4f, 1.0f);
    add_obj(OB_PILLAR, RUIN_X - 15.0f, RUIN_Z + 8.0f, 0.4f, 1.0f);

    /* pedras */
    rng_state = 777u;
    for (k = 0; k < 3200 && w_nobjs < 200; k++) {
        float x = 8.0f + frand() * 1000.0f, z = 8.0f + frand() * 1000.0f, s = 0.6f + frand() * 1.0f;
        float h = world_height(x, z);
        if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 16.0f) continue;
        if (dist2d(x, z, RUIN_X, RUIN_Z) < 13.0f) continue;
        if (path_dist(x, z) < 3.0f || h < W_WATER + 0.3f) continue;
        if (!spot_free(x, z, s)) continue;
        add_obj(OB_ROCK, x, z, frand() * 6.28f, s);
        w_objs[w_nobjs - 1].model = TM_ROCK1 + (k % 3);
    }

    /* arvores e arbustos: florestas densas em registros compactos (ver "vegetacao") */
    plants_build();
    bake_objects();
    bake_ground_shade();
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
        if (o->type == OB_HOUSE) hit |= push_obb(x, z, r, o, 3.1f, 2.4f);
        else if (o->type == OB_TAVERN) hit |= push_obb(x, z, r, o, 5.05f, 3.25f);
        else if (o->type == OB_ARCH) {
            V3 b = v3(o->x, 0, o->z);
            V3 p1 = r_local(b, o->yaw, -1.7f, 0, 0), p2 = r_local(b, o->yaw, 1.7f, 0, 0);
            hit |= push_circle(x, z, r, p1.x, p1.z, 0.6f);
            hit |= push_circle(x, z, r, p2.x, p2.z, 0.6f);
        } else if (o->radius > 0.0f) hit |= push_circle(x, z, r, o->x, o->z, o->radius);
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

/* luz das fogueiras no chao: os pedacos da VU1 perto de cada luz recebem a luz por vertice (somada na VU depois
   da tinta da noite); os do quadro anterior sao zerados antes */
static struct { int ci, cj, mesh; } lit_ch[64];
static int nlit_ch;
static void terrain_lights(void)
{
    int k, i, ci, cj, n = r_light_count();
    for (k = 0; k < nlit_ch; k++)
        if (ch_vu[lit_ch[k].ci][lit_ch[k].cj] == lit_ch[k].mesh) vu1_mesh_light_clear(lit_ch[k].mesh);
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
                for (k = 0; k < nlit_ch; k++) if (lit_ch[k].mesh == mesh) seen = 1;
                if (!seen) {
                    if (nlit_ch >= 64) continue;
                    lit_ch[nlit_ch].ci = ci; lit_ch[nlit_ch].cj = cj; lit_ch[nlit_ch].mesh = mesh; nlit_ch++;
                }
                vu1_mesh_light_add(mesh, L);
            }
    }
}

void world_draw_terrain(void)
{
    static VV vv[CHUNK + 1][CHUNK + 1];
    static unsigned char ee_tri[CHUNK * CHUNK * 2];   /* triangulos do pedaco que vao pelo EE */
    float V[12];
    static int far_ok;
    int ci, cj, a, b, vset = 0, ee_all, ee_any = 0, miss = 0, bi[2] = { -1, -1 }, bj[2] = { -1, -1 };
    float bd[2] = { 1e9f, 1e9f }, ch_r;
    V3 cp0 = r_cam_pos();
    int nlights = r_light_count();
    float linv = 1.0f / (1.0f - (r_night_amount() < 0.9f ? r_night_amount() : 0.9f));   /* a luz passa pela tinta */
    static const V3 up_n = { 0.0f, 1.0f, 0.0f };
    {   /* memoria apertada (ou uma malha que nao coube): o chao de longe e o primeiro a ceder o lugar */
        static int fails, hold;
        float mb = plat_free_mb();
        if (vu1_fail_count != fails || (far_ok && mb < 1.8f)) { fails = vu1_fail_count; hold = 600; }
        if (hold > 0) { hold--; far_ok = 0; }
        else if (mb > 3.4f) far_ok = 1;              /* o chao de longe leva ate ~1,5 MB */
        ch_r = far_ok ? CH_FAR_R : CH_NEAR_R;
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
            float mn = ch_minh[ci][cj], mx = ch_maxh[ci][cj];
            V3 c = v3(((float)(ci * CHUNK) + CHUNK * 0.5f) * W_CELL, (mn + mx) * 0.5f,
                      ((float)(cj * CHUNK) + CHUNK * 0.5f) * W_CELL);
            float rad = 11.4f + (mx - mn) * 0.5f;
            {   /* streaming: solta os de longe; dos que faltam, os dois mais perto sao montados no fim do quadro */
                float dc = dist2d(cp0.x, cp0.z, c.x, c.z);
                if (ch_vu[ci][cj] < 0) {
                    if (dc < ch_r) {
                        miss++;
                        if (dc < bd[0]) { bd[1] = bd[0]; bi[1] = bi[0]; bj[1] = bj[0]; bd[0] = dc; bi[0] = ci; bj[0] = cj; }
                        else if (dc < bd[1]) { bd[1] = dc; bi[1] = ci; bj[1] = cj; }
                    }
                } else if (dc > ch_r + CH_KEEP) { vu1_mesh_free(ch_vu[ci][cj]); ch_vu[ci][cj] = -1; }
            }
            if (!r_sphere_visible(c, rad)) continue;

            ee_all = 1;
            if (vu1_active() && ch_vu[ci][cj] >= 0) {
                int mesh = ch_vu[ci][cj], nb = vu1_mesh_batches(mesh);
                /* distancia ate a beirada do pedaco (nao ate o centro): a VU1 larga o triangulo que passa por tras da camera, e
                   perto da divisa sobrava um buraco no chao, no canto de baixo da tela */
                float ex = fabsf(cp0.x - c.x) - 8.0f, ez = fabsf(cp0.z - c.z) - 8.0f;
                if (ex > 6.0f || ez > 6.0f) {
                    vu1_draw_static(mesh);
                    if (wvu[ci][cj] >= 0) vu1_draw_static(wvu[ci][cj]);
                    continue;
                }
                /* perto da camera: cada lote (~17 triangulos) que fica bem na frente do plano de perto vai pela
                   VU1; so os que encostam na camera ou saem muito pelos lados vao pelo EE (que recorta).
                   Antes o pedaco inteiro (128 triangulos) ia pelo EE: o terreno pesava ~8 ms no PS2 */
                if (nb > 0 && vu1_room(nb * 3)) {
                    int bb, begun = 0;
                    if (!vset) { r_view_matrix(V); vset = 1; }
                    memset(ee_tri, 0, sizeof(ee_tri));
                    ee_all = 0;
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
                        } else {
                            int cnt, k;
                            const int *tl = vu1_batch_tris(mesh, bb, &cnt);
                            for (k = 0; k < cnt; k++)
                                if (tl[k] >= 0 && tl[k] < CHUNK * CHUNK * 2) ee_tri[tl[k]] = 1;
                            ee_any = 1;
                        }
                    }
                    if (!ee_any) goto water_ee;
                }
            }

            for (a = 0; a <= CHUNK; a++)
                for (b = 0; b <= CHUNK; b++) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b;
                    V3 p = r_to_view(v3((float)i * W_CELL, HGT(i,j), (float)j * W_CELL));
                    VV *v = &vv[a][b];
                    v->x = p.x; v->y = p.y; v->z = p.z;
                    /* com textura a neblina e do GS: cor sem neblina */
                    { Col cc = vcol_get(i, j); v->r = cc.r; v->g = cc.g; v->b = cc.b; }
                    if (nlights) {        /* fogueiras: luz somada depois da tinta da noite (por isso o linv) */
                        float lt[3];
                        r_light_point(v3((float)i * W_CELL, HGT(i,j), (float)j * W_CELL), &up_n, lt);
                        v->r += lt[0] * linv; v->g += lt[1] * linv; v->b += lt[2] * linv;
                    }
                    v->u = (float)i * W_CELL * T_UV; v->v = (float)j * W_CELL * T_UV;
                    r_vv_prep(v);
                }
            for (a = 0; a < CHUNK; a++)
                for (b = 0; b < CHUNK; b++) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b, t;
                    for (t = 0; t < 2; t++) {
                        VV q[3];
                        float suv[3][2];
                        int k;
                        if (!ee_all && !ee_tri[(a * CHUNK + b) * 2 + t]) continue;   /* este foi pela VU1 */
                        for (k = 0; k < 3; k++) q[k] = vv[a + ter_tri[t * 3 + k][0]][b + ter_tri[t * 3 + k][1]];
                        if (steep_uv(i, j, t, suv))
                            for (k = 0; k < 3; k++) { q[k].u = suv[k][0]; q[k].v = suv[k][1]; r_vv_prep(&q[k]); }
                        r_tri_view_tex(&q[0], &q[1], &q[2], vtex_get(i, j));
                    }
                }

            /* agua perto da camera: pelo EE (recorta), com a mesma cor por profundidade */
          water_ee:
            ee_any = 0;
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
                            Col c = water_col(xi, zi);
                            q[t].x = p.x; q[t].y = p.y; q[t].z = p.z;
                            q[t].r = c.r; q[t].g = c.g; q[t].b = c.b;
                            q[t].u = x * 0.18f; q[t].v = z * 0.18f;
                            r_vv_prep(&q[t]);
                        }
                        r_tri_view_tex(&q[0], &q[1], &q[2], TX_WATER);
                        r_tri_view_tex(&q[3], &q[4], &q[5], TX_WATER);
                    }
        } }
    /* um pedaco por quadro; dois depois de um salto (carregar o jogo, acordar na vila), quando faltam muitos */
    if (vu1_ready())
        for (a = 0; a < (miss > 12 ? 2 : 1); a++) if (bi[a] >= 0) ch_vu[bi[a]][bj[a]] = build_chunk(bi[a], bj[a]);
}

static void ruin_block(V3 base, float hx, float hz, float h, float yaw, Col c)
{
    M34 m;
    m_from(&m, base, yaw);
    r_mtaper(&m, 0.0f, h - 0.08f, hx, hz, hx, hz, 0, c, 0);
    r_mtaper(&m, h - 0.08f, h, hx, hz, hx - 0.07f, hz - 0.07f, 0, colscale(c, 1.05f), 0);
}

/* ---- hera e musgo nas ruinas (cartoes com a textura de folhas, cortados pelo teste de alfa) ---- */
static unsigned ivy_seed;
static float ivy_rnd(void) { ivy_seed = ivy_seed * 1103515245u + 12345u; return (float)((ivy_seed >> 9) & 0xFFFF) / 65535.0f; }

/* quadrilatero com a face voltada para "out" (a iluminacao usa a normal da ordem dos vertices) */
static void ivy_quad(V3 a, V3 b, V3 c, V3 d, V3 out, Col col_)
{
    V3 n = v3cross(v3sub(b, a), v3sub(c, a));
    if (v3dot(n, out) < 0.0f) r_quad(a, d, c, b, col_, 0);
    else r_quad(a, b, c, d, col_, 0);
}

/* uma faixa de hera subindo pela face de normal local (nx,nz) de um pilar quadrado.
   prof(y) = distancia da face ao eixo naquela altura (base larga, cinta, fuste) */
static float pil_prof(float y, int kind)   /* kind: 0 pilar inteiro, 1 quebrado, 2 perna do arco */
{
    if (kind == 2) return 0.515f;
    if (y < 0.399f) return 0.635f;
    if (kind == 0 && y > 1.401f && y < 1.649f) return 0.555f;
    return 0.515f;
}

static void ivy_strip(V3 b, float yaw, float nx, float nz, float ytop, int kind)
{
    float lv[16], c = (ivy_rnd() - 0.5f) * 0.5f, w0 = 0.3f + ivy_rnd() * 0.18f;
    float tx = -nz, tz = nx, cprev = c, wprev = w0;
    int n = 0, k;
    V3 out = r_local(v3(0, 0, 0), yaw, nx, 0, nz);
    Col g = col(104, 108, 96);
    /* niveis: quebras onde a face muda de profundidade, e passos de ~0.45 m */
    lv[n++] = 0.0f; lv[n++] = 0.4f;
    for (k = 0; k < 12 && n < 15; k++) {
        float y = lv[n - 1] + 0.45f;
        if (kind == 0 && lv[n - 1] < 1.4f && y > 1.4f) y = 1.4f;
        else if (kind == 0 && lv[n - 1] >= 1.4f && lv[n - 1] < 1.65f) y = 1.65f;
        if (y >= ytop) { lv[n++] = ytop; break; }
        lv[n++] = y;
    }
    out = v3sub(out, r_local(v3(0, 0, 0), yaw, 0, 0, 0));
    for (k = 0; k + 1 < n; k++) {
        float y0 = lv[k], y1 = lv[k + 1], ym = (y0 + y1) * 0.5f;
        float d = pil_prof(ym, kind) + 0.012f;
        float t1 = 1.0f - (y1 / ytop) * 0.55f;
        float c1 = cprev + (ivy_rnd() - 0.5f) * 0.22f, w1 = (0.24f + ivy_rnd() * 0.2f) * t1;
        Col gc = colscale(g, 0.85f + ivy_rnd() * 0.3f);
        if (c1 > 0.28f) c1 = 0.28f;
        if (c1 < -0.28f) c1 = -0.28f;
        if (k + 2 == n) w1 *= 0.35f;   /* ponta afinando */
        ivy_quad(r_local(b, yaw, nx * d + tx * (cprev - wprev), y0, nz * d + tz * (cprev - wprev)),
                 r_local(b, yaw, nx * d + tx * (cprev + wprev), y0, nz * d + tz * (cprev + wprev)),
                 r_local(b, yaw, nx * d + tx * (c1 + w1), y1, nz * d + tz * (c1 + w1)),
                 r_local(b, yaw, nx * d + tx * (c1 - w1), y1, nz * d + tz * (c1 - w1)), out, gc);
        /* degrau da base: a hera passa por cima da borda */
        if (kind != 2 && y1 > 0.399f && y1 < 0.401f) {
            V3 up = v3(0, 1, 0);
            float da = 0.527f, db = 0.647f;
            ivy_quad(r_local(b, yaw, nx * da + tx * (c1 - w1), 0.412f, nz * da + tz * (c1 - w1)),
                     r_local(b, yaw, nx * da + tx * (c1 + w1), 0.412f, nz * da + tz * (c1 + w1)),
                     r_local(b, yaw, nx * db + tx * (c1 + w1), 0.412f, nz * db + tz * (c1 + w1)),
                     r_local(b, yaw, nx * db + tx * (c1 - w1), 0.412f, nz * db + tz * (c1 - w1)), up, gc);
        }
        cprev = c1; wprev = w1;
    }
}

/* tapete de musgo irregular em cima de um bloco (topo em y, meia-largura h) */
static void moss_top(V3 b, float yaw, float y, float hx, float hz)
{
    int k;
    V3 up = v3(0, 1, 0), ctr = r_local(b, yaw, (ivy_rnd() - 0.5f) * hx * 0.5f, y + 0.012f, (ivy_rnd() - 0.5f) * hz * 0.5f);
    Col g = col(104, 74, 46);
    V3 p[7];
    for (k = 0; k < 7; k++) {
        float a = (float)k * 6.2832f / 7.0f, r = 0.55f + ivy_rnd() * 0.45f;
        float lx = cosf(a) * hx * r, lz = sinf(a) * hz * r;
        p[k] = r_local(b, yaw, lx, y + 0.012f, lz);
    }
    for (k = 0; k < 7; k++) {
        V3 a = p[k], c = p[(k + 1) % 7];
        V3 n = v3cross(v3sub(a, ctr), v3sub(c, ctr));
        if (n.y > 0) r_tri(ctr, a, c, g, 0); else r_tri(ctr, c, a, g, 0);
    }
    (void)up;
}

static void ruin_greenery(const Obj *o, int idx)
{
    V3 b = v3(o->x, o->y, o->z);
    float y = o->yaw;
    int f, nf, q0;
    static const float fn[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    ivy_seed = 2654435761u * (unsigned)(idx + 7);
    ivy_rnd(); ivy_rnd();
    r_tex(TX_IVY, 2.2f);
    switch (o->type) {
    case OB_PILLAR:
        nf = 2 + (ivy_rnd() < 0.5f);
        q0 = (int)(ivy_rnd() * 4.0f) & 3;
        for (f = 0; f < nf; f++) {
            int q = (q0 + f * 3) & 3;
            ivy_strip(b, y, fn[q][0], fn[q][1], 1.3f + ivy_rnd() * 2.4f, 0);
        }
        r_tex(TX_IVY, 4.0f);
        moss_top(b, y, 4.35f, 0.55f, 0.55f);
        if (ivy_rnd() < 0.7f) moss_top(b, y, 0.4f, 0.6f, 0.6f);
        break;
    case OB_PILLAR_BROKEN:
        nf = 1 + (ivy_rnd() < 0.7f);
        q0 = (int)(ivy_rnd() * 4.0f) & 3;
        for (f = 0; f < nf; f++) {
            int q = (q0 + f * 3) & 3;
            ivy_strip(b, y + 0.2f, fn[q][0], fn[q][1], 0.9f + ivy_rnd() * 0.6f, 1);
        }
        r_tex(TX_IVY, 4.0f);
        moss_top(b, y + 0.2f, 1.5f, 0.45f, 0.45f);
        moss_top(r_local(b, y, 1.3f, 0, 0.6f), y + 0.9f, 0.4f, 0.38f, 0.8f);
        break;
    case OB_ARCH: {
        V3 l = r_local(b, y, -1.7f, 0, 0), r = r_local(b, y, 1.7f, 0, 0);
        ivy_strip(l, y, -1, 0, 2.0f + ivy_rnd() * 1.8f, 2);
        ivy_strip(r, y, 0, (ivy_rnd() < 0.5f) ? 1.0f : -1.0f, 1.2f + ivy_rnd() * 1.5f, 2);
        r_tex(TX_IVY, 4.0f);
        moss_top(b, y, 4.65f, 2.1f, 0.5f);
        break;
    }
    case OB_ALTAR:
        r_tex(TX_IVY, 4.0f);
        moss_top(r_local(b, y, -0.6f, 0, 0.2f), y, 1.12f, 0.7f, 0.5f);
        break;
    default: break;
    }
    r_tex(TX_NONE, 1.0f);
}

static void draw_obj(const Obj *o, float time, int idx)
{
    V3 b = v3(o->x, o->y, o->z);
    float y = o->yaw;
    Col stone = col(138, 136, 128);
    switch (o->type) {
    case OB_PILLAR:
        r_tex(TX_RUIN, 0.45f);
        ruin_block(v3(b.x, b.y - 0.3f, b.z), 0.5f, 0.5f, 4.3f, y, stone);
        ruin_block(v3(b.x, b.y - 0.35f, b.z), 0.62f, 0.62f, 0.75f, y, colscale(stone, 0.9f));
        ruin_block(v3(b.x, b.y + 1.4f, b.z), 0.54f, 0.54f, 0.25f, y, colscale(stone, 0.85f));
        ruin_block(v3(b.x, b.y + 4.0f, b.z), 0.65f, 0.65f, 0.35f, y, colscale(stone, 0.92f));
        r_tex(TX_NONE, 1.0f);
        break;
    case OB_PILLAR_BROKEN:
        r_tex(TX_RUIN, 0.45f);
        ruin_block(v3(b.x, b.y - 0.3f, b.z), 0.5f, 0.5f, 1.8f, y + 0.2f, stone);
        ruin_block(v3(b.x, b.y - 0.35f, b.z), 0.62f, 0.62f, 0.75f, y + 0.2f, colscale(stone, 0.9f));
        ruin_block(r_local(b, y, 1.3f, -0.1f, 0.6f), 0.45f, 0.9f, 0.5f, y + 0.9f, colscale(stone, 0.9f));
        r_tex(TX_NONE, 1.0f);
        break;
    case OB_ARCH:
        r_tex(TX_RUIN, 0.45f);
        ruin_block(r_local(b, y, -1.7f, -0.3f, 0), 0.5f, 0.5f, 4.4f, y, stone);
        ruin_block(r_local(b, y, 1.7f, -0.3f, 0), 0.5f, 0.5f, 4.4f, y, stone);
        r_box(r_local(b, y, 0, 4.1f, 0), 2.4f, 0.55f, 0.6f, y, colscale(stone, 0.95f), 2);
        r_tex(TX_NONE, 1.0f);
        break;
    case OB_ALTAR:
        r_tex(TX_RUIN, 0.6f);
        ruin_block(v3(b.x, b.y - 0.2f, b.z), 1.3f, 0.8f, 1.1f, y, col(100, 100, 96));
        ruin_block(v3(b.x, b.y + 0.9f, b.z), 1.55f, 1.0f, 0.22f, y, col(108, 108, 104));
        r_tex(TX_NONE, 1.0f);
        if (time >= 0.0f)
            r_box(r_local(b, y, 0, 1.12f, 0), 0.25f, 0.25f, 0.25f, y + time, col(110, 190, 255), RF_EMISSIVE);
        break;
    case OB_SIGN: {
        Col wd = col(118, 86, 56), wd2 = col(150, 112, 74);
        float hb = o->s >= 0.99f ? 1.62f : 1.34f;
        r_tex(TX_WOOD, 1.3f);
        if (o->s >= 0.99f) {
            r_box(v3(b.x, b.y - 0.2f, b.z), 0.07f, 0.07f, 2.25f, y, wd, 0);
            r_box(v3(b.x, b.y + 2.02f, b.z), 0.1f, 0.1f, 0.05f, y, colscale(wd, 0.8f), 0);
        }
        r_box(r_local(b, y, 0.0f, hb, 0.55f), 0.035f, 0.5f, 0.24f, y, wd2, 2);      /* tabua */
        r_box(r_local(b, y, 0.0f, hb + 0.05f, 1.1f), 0.035f, 0.08f, 0.14f, y, wd2, 2); /* ponta */
        r_tex(TX_NONE, 1.0f);
        break;
    }
    case OB_FIRE:
        /* as chamas e a fumaca sao particulas (game.c, world_fires); aqui so a lenha e as brasas.
           As fogueiras dos acampamentos (s = 1) so ficam acesas a noite: de dia, lenha e cinza fria */
        if (o->s >= 0.99f) {
            r_box(b, 0.7f, 0.12f, 0.2f, 0.4f, col(80, 56, 36), 0);
            r_box(b, 0.7f, 0.12f, 0.2f, 2.0f, col(80, 56, 36), 0);
            if (camp_lit) r_cone(v3(b.x, b.y + 0.04f, b.z), 0.42f, 0.16f, 6, col(230, 80, 24), RF_EMISSIVE);
            else {
                r_cone(v3(b.x, b.y + 0.02f, b.z), 0.46f, 0.12f, 6, col(78, 74, 70), 0);
                r_box(v3(b.x, b.y + 0.08f, b.z), 0.5f, 0.07f, 0.09f, 1.2f, col(34, 28, 24), 0);
            }
        } else r_cone(v3(b.x, b.y, b.z), 0.3f, 0.1f, 6, col(230, 80, 24), RF_EMISSIVE);
        break;
    default: break;
    }
}

/* objetos desenhados como instancias de um modelo importado (arvores, pedras, casas...) */
static int inst_type(int type)
{
    return type == OB_PINE || type == OB_ROCK || type == OB_STUMP || type == OB_BUSH || type == OB_HOUSE ||
           type == OB_FENCE || type == OB_CRATE || type == OB_WELL || type == OB_TAVERN || type == OB_STALL ||
           type == OB_FORGE || type == OB_TABLE || type == OB_BARREL;
}

static void bake_objects(void)
{
    int i;
    for (i = 0; i < w_nobjs; i++) {
        Obj *o = &w_objs[i];
        o->bnt = o->lnt = 0;
        o->vu_near = o->vu_far = -1;
        if (o->type == OB_FIRE || inst_type(o->type)) continue;   /* fogo e animado */
        r_tex_frame(v3(o->x, o->y, o->z), o->yaw);
        r_capture_begin();
        draw_obj(o, -1.0f, i);
        ruin_greenery(o, i);
        r_capture_end(&o->bv, &o->bnv, &o->bt, &o->bnt);
        o->vu_near = r_captured_to_vu(o->bv, o->bnv, o->bt, o->bnt);
    }
}

/* modelo importado: VU1 com a matriz da instancia (longe da camera) ou EE com recorte (perto) */
static void inst_tri(const TreeLod *t, int k, float bx, float by, float bz, float c, float sn, float s)
{
    VV vv[3];
    int q;
    for (q = 0; q < 3; q++) {
        const float *v = t->v + (k + q) * 8;
        V3 p = r_to_view(v3(bx + v[0] * c + v[2] * sn, by + v[1] * s, bz - v[0] * sn + v[2] * c));
        vv[q].x = p.x; vv[q].y = p.y; vv[q].z = p.z;
        vv[q].r = v[3]; vv[q].g = v[4]; vv[q].b = v[5];
        vv[q].u = v[6]; vv[q].v = v[7];
        r_vv_prep(&vv[q]);
    }
    r_tri_view_tex(&vv[0], &vv[1], &vv[2], t->tex[k / 3]);
}

/* modelo importado numa posicao (objeto ou planta); lodd = distancia da troca perto/longe */
static void draw_model(int type, int model, float ox, float oy, float oz, float yaw, float sc, float d, float lodd)
{
    int prop = !(type == OB_PINE || type == OB_ROCK || type == OB_STUMP || type == OB_BUSH);
    int idx = model * 2 + (d > lodd), k;
    const TreeLod *t = prop ? &prop_lods[idx] : &tree_lods[idx];
    int vu = prop ? prop_vu[idx] : tree_vu[idx];
    float c = cosf(yaw) * sc, sn = sinf(yaw) * sc, s = sc;
    float bx = ox, bz = oz;
    float by = oy + (type == OB_PINE ? -0.15f : type == OB_ROCK ? -0.25f * s :
                     type == OB_HOUSE || type == OB_TAVERN ? -0.08f : -0.03f);
    if (vu1_active() && vu >= 0) {
        /* modelo -> mundo: giro em y (como r_local), escala, posicao; depois mundo -> camera */
        float V[12], M[12], MV[12];
        int i, j, nb;
        M[0] = c;   M[1] = 0; M[2] = sn;  M[3] = bx;
        M[4] = 0;   M[5] = s; M[6] = 0;   M[7] = by;
        M[8] = -sn; M[9] = 0; M[10] = c;  M[11] = bz;
        r_view_matrix(V);
        for (i = 0; i < 3; i++)
            for (j = 0; j < 4; j++)
                MV[i * 4 + j] = V[i * 4] * M[j] + V[i * 4 + 1] * M[4 + j] + V[i * 4 + 2] * M[8 + j] +
                                (j == 3 ? V[i * 4 + 3] : 0.0f);
        if (d > t->radius * s + 3.5f) {
            vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0);
            vu1_draw_skinned(vu);
            return;
        }
        nb = vu1_mesh_batches(vu);
        if (nb > 0 && vu1_room(nb * 3)) {
            /* perto da camera: cada lote que fica todo na frente dela (e dentro da banda de
               guarda) vai pela VU1; so os que cruzam a camera passam pelo EE, que recorta */
            int begun = 0, b;
            for (b = 0; b < nb; b++) {
                const float *sp = vu1_batch_sphere(vu, b);
                float r = sp[3] * s, z0;
                float vx = MV[0] * sp[0] + MV[1] * sp[1] + MV[2] * sp[2] + MV[3];
                float vy = MV[4] * sp[0] + MV[5] * sp[1] + MV[6] * sp[2] + MV[7];
                float vz = MV[8] * sp[0] + MV[9] * sp[1] + MV[10] * sp[2] + MV[11];
                if (!r_view_sphere_visible(vx, vy, vz, r)) continue;     /* fora da tela: nem VU1 nem EE */
                z0 = vz - r;
                if (z0 > R_NEAR * 1.6f && fabsf(vx) + r < 3.6f * z0 && fabsf(vy) + r < 3.6f * z0) {
                    if (!begun) { vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0); begun = 1; }
                    vu1_draw_batch(vu, b);
                } else {
                    int n, q;
                    const int *tri = vu1_batch_tris(vu, b, &n);
                    /* folhas encostando na camera somem (como entrar na moita): nada de recortar no EE */
                    if (n && t->tex[tri[0]] >= TX_LEAVES && t->tex[tri[0]] <= TX_BUSHLEAF && z0 <= R_NEAR * 1.6f) continue;
                    for (q = 0; q < n; q++) inst_tri(t, tri[q] * 3, bx, by, bz, c, sn, s);
                }
            }
            return;
        }
    }
    for (k = 0; k + 2 < t->nverts; k += 3) inst_tri(t, k, bx, by, bz, c, sn, s);
}

static void draw_inst(const Obj *o, float d)
{
    int prop = !(o->type == OB_PINE || o->type == OB_ROCK || o->type == OB_STUMP || o->type == OB_BUSH);
    float lodd = prop ? (o->type == OB_HOUSE || o->type == OB_TAVERN ? 24.0f : 16.0f) : (o->type == OB_PINE ? 20.0f : 15.0f);
    draw_model(o->type, o->model, o->x, o->y, o->z, o->yaw, o->s, d, lodd);
}

static float obj_bound(int type)
{
    switch (type) {
    case OB_HOUSE: return 5.5f;
    case OB_PINE: return 3.8f;
    case OB_ROCK: case OB_STUMP: case OB_BUSH: case OB_CRATE: return 1.2f;
    case OB_FENCE: return 2.4f;
    case OB_TAVERN: return 7.0f;
    case OB_WELL: case OB_STALL: case OB_FORGE: case OB_TABLE: return 2.6f;
    case OB_BARREL: return 0.8f;
    case OB_PILLAR: case OB_ARCH: return 3.0f;
    default: return 2.0f;
    }
}

void world_set_campfires(int lit) { camp_lit = lit; }

/* fogueiras acesas (posicao da base e tamanho) e chamines das casas perto de (px, pz) */
int world_fires(float px, float pz, float range, V3 *pos, float *size, int max)
{
    int i, n = 0;
    for (i = 0; i < w_nobjs && n < max; i++) {
        const Obj *o = &w_objs[i];
        if (o->type != OB_FIRE || dist2d(o->x, o->z, px, pz) > range) continue;
        if (o->s >= 0.99f && !camp_lit) continue;
        pos[n] = v3(o->x, o->y, o->z);
        size[n++] = o->s;
    }
    return n;
}

int world_chimneys(float px, float pz, float range, V3 *pos, int max)
{
    int i, n = 0;
    for (i = 0; i < w_nobjs && n < max; i++) {
        const Obj *o = &w_objs[i];
        const float *ch;
        float c, sn, by;
        if ((o->type != OB_HOUSE && o->type != OB_TAVERN) || dist2d(o->x, o->z, px, pz) > range) continue;
        ch = prop_chimney[o->model];
        if (ch[1] < 0.0f) continue;
        c = cosf(o->yaw) * o->s; sn = sinf(o->yaw) * o->s;
        by = o->y - 0.08f;
        pos[n++] = v3(o->x + ch[0] * c + ch[2] * sn, by + ch[1] * o->s, o->z - ch[0] * sn + ch[2] * c);
    }
    return n;
}

void world_draw_objects(float time)
{
    int i;
    V3 cp = r_cam_pos();
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        if (fabsf(o->x - cp.x) > 70.0f || fabsf(o->z - cp.z) > 70.0f) continue;
        float bound = obj_bound(o->type) * (o->s > 1.0f ? o->s : 1.0f);
        V3 c = v3(o->x, o->y + bound * 0.6f, o->z);
        if (!r_sphere_visible(c, bound)) continue;
        if (inst_type(o->type)) {
            int lit = r_firelight_begin(c, bound);
            draw_inst(o, r_view_dist(c));
            if (lit) r_firelight_end();
            continue;
        }
        if (o->bnt == 0) { draw_obj(o, time, i); continue; }
        {
            int lit = r_firelight_begin(c, bound);
            float d = r_view_dist(c);
            int far_ = o->lnt && d > (o->type == OB_PINE ? 18.0f : 22.0f);
            /* longe da camera: VU1; colado na camera: EE (que sabe recortar) */
            if (vu1_active() && d > bound + 3.0f && (far_ ? o->vu_far : o->vu_near) >= 0)
                vu1_draw_static(far_ ? o->vu_far : o->vu_near);
            else if (far_) r_draw_captured(o->lv, o->lnv, o->lt, o->lnt);
            else r_draw_captured(o->bv, o->bnv, o->bt, o->bnt);
            if (lit) r_firelight_end();
        }
        if (o->type == OB_ALTAR) {
            V3 b = v3(o->x, o->y, o->z);
            r_box(r_local(b, o->yaw, 0, 1.12f, 0), 0.25f, 0.25f, 0.25f, o->yaw + time, col(110, 190, 255), RF_EMISSIVE);
        }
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
                    draw_model(tree ? OB_PINE : OB_BUSH, p->model, x, y, z, (float)p->yaw * (6.2831853f / 256.0f), s, d,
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
