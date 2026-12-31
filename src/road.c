/* Lendas do Norte - tracado das estradas: curvas por pontos de controle, com uma grade para achar depressa o trecho mais perto */
#include <stdlib.h>
#include <string.h>
#include "mathx.h"
#include "road.h"

#define STEP   2.5f          /* m entre os pontos do eixo */
#define MAXP   1000
#define GN     64            /* grade de 1024 m / 16 m */

/* pontos de controle (metros); a curva passa por todos. As estradas saem do meio de uma vila e entram na outra pelos vaos entre as
   casas (norte, leste, oeste) */
static const float cp0[][2] = { { 488, 518 }, { 488, 505 }, { 486, 494 }, { 473, 474 }, { 447, 455 }, { 425, 426 }, { 405, 392 }, { 371, 370 },
    { 346, 340 }, { 331, 306 }, { 300, 283 }, { 277, 250 }, { 251, 227 }, { 229, 206 }, { 213, 200 }, { 200, 200 } };
static const float cp1[][2] = { { 488, 518 }, { 501, 518 }, { 513, 516 }, { 527, 512 }, { 547, 506 }, { 567, 494 }, { 590, 474 }, { 611, 448 },
    { 639, 428 }, { 667, 405 }, { 688, 379 }, { 717, 362 }, { 739, 334 }, { 763, 312 }, { 786, 301 }, { 800, 300 } };
static const float cp2[][2] = { { 488, 518 }, { 475, 518 }, { 462, 520 }, { 449, 531 }, { 438, 553 }, { 420, 578 }, { 411, 607 }, { 391, 636 },
    { 371, 662 }, { 357, 695 }, { 334, 718 }, { 322, 747 }, { 306, 770 }, { 300, 787 }, { 300, 800 } };
/* o desvio sai por cima da estrada 1 (os dois primeiros pontos sao dela, postos em road_init) e vai se afastando em curva, entra pelo
   portao do cemiterio (527, 489) e vai reto ate o tumulo do fundo */
static float cp3[][2] = { { 0, 0 }, { 0, 0 }, { 513.4f, 515.17f }, { 515.98f, 512.44f }, { 517.27f, 508.97f }, { 517.84f, 505.02f }, { 518.29f, 500.88f },
    { 519.31f, 496.53f }, { 521.6f, 492.6f }, { 527.0f, 489.0f }, { 535.5f, 483.6f }, { 543.5f, 478.5f } };
/* a fazenda, entre os trigais, e a subida do castelo: os dois primeiros pontos tambem sao da estrada 1 */
static float cp4[][2] = { { 0, 0 }, { 0, 0 }, { 653.5f, 414.0f }, { 653.6f, 406.0f }, { 656.0f, 397.5f }, { 660.0f, 390.5f }, { 662.0f, 384.9f } };
static float cp5[][2] = { { 0, 0 }, { 0, 0 }, { 706.5f, 362.0f }, { 708.5f, 352.0f }, { 705.0f, 341.0f }, { 696.5f, 331.5f }, { 684.0f, 325.5f }, { 671.0f, 321.5f }, { 661.0f, 319.0f }, { 651.0f, 318.0f }, { 639.5f, 318.0f } };
/* e o caminho do celeiro, que sai do da casa */
static float cp8[][2] = { { 0, 0 }, { 0, 0 }, { 650.4f, 398.6f }, { 646.2f, 392.4f }, { 639.8f, 387.2f } };
static const float cp6[][2] = { { 200, 200 }, { 200, 187 }, { 205, 174 }, { 220, 162 }, { 243, 150 }, { 266, 139 }, { 291, 129 }, { 317, 113 }, { 340, 97 }, { 364, 82 },
    { 391, 67 }, { 415, 55 }, { 434, 43 } };
static const float cp7[][2] = { { 300, 800 }, { 300, 813 }, { 303, 826 }, { 308, 840 }, { 306, 852 }, { 301, 862 } };
#define NCP(a) ((int)(sizeof(a) / sizeof(a[0])))
static const struct { const float (*p)[2]; int n; } ctrl[N_ROADS] = { { cp0, NCP(cp0) }, { cp1, NCP(cp1) }, { cp2, NCP(cp2) },
    { (const float (*)[2])cp3, NCP(cp3) }, { (const float (*)[2])cp4, NCP(cp4) }, { (const float (*)[2])cp5, NCP(cp5) }, { cp6, NCP(cp6) }, { cp7, NCP(cp7) }, { (const float (*)[2])cp8, NCP(cp8) } };
RoadDef road_def[N_ROADS] = { { -1, 0, 1, 0.0f, 1.0f }, { -1, 0, 2, 0.0f, 1.0f }, { -1, 0, 3, 0.0f, 1.0f }, { 1, -1, -1, 18.0f, 0.74f },
    { 1, -1, -1, 0.0f, 0.86f }, { 1, -1, -1, 0.0f, 0.95f }, { -1, 1, -1, 0.0f, 0.62f }, { -1, 3, -1, 0.0f, 0.62f }, { 4, -1, -1, 0.0f, 0.86f } };
/* de onde cada ramal se separa da estrada dele (0 = ja marcado em road_def) */
static const float ramal_pt[N_ROADS][2] = { [4] = { 645.0f, 423.0f }, [5] = { 697.0f, 372.5f }, [8] = { 653.6f, 407.5f } };

typedef struct { float x, z, s, y; } RoadPt;
static RoadPt rp[MAXP];
static int r0[N_ROADS + 1];              /* primeiro ponto de cada estrada */
static unsigned short *cell_seg;         /* trechos (ponto i ate i + 1) perto de cada celula */
static unsigned short cell0[GN * GN + 1];

static void spline(const float (*p)[2], int n, int i, float t, float *x, float *z)
{
    const float *a = p[i > 0 ? i - 1 : 0], *b = p[i], *c = p[i + 1], *d = p[i + 2 < n ? i + 2 : n - 1];
    float t2 = t * t, t3 = t2 * t;
    float wa = -0.5f * t3 + t2 - 0.5f * t, wb = 1.5f * t3 - 2.5f * t2 + 1.0f, wc = -1.5f * t3 + 2.0f * t2 + 0.5f * t, wd = 0.5f * t3 - 0.5f * t2;
    *x = a[0] * wa + b[0] * wb + c[0] * wc + d[0] * wd;
    *z = a[1] * wa + b[1] * wb + c[1] * wc + d[1] * wd;
}

static int seg_near(int k, int cx, int cz)     /* o trecho k passa a menos de ROAD_FAR da celula? (pela caixa) */
{
    const RoadPt *a = &rp[k], *b = &rp[k + 1];
    float x0 = fminf(a->x, b->x) - ROAD_FAR, x1 = fmaxf(a->x, b->x) + ROAD_FAR;
    float z0 = fminf(a->z, b->z) - ROAD_FAR, z1 = fmaxf(a->z, b->z) + ROAD_FAR;
    return x1 >= (float)cx * ROAD_CELL && x0 <= (float)(cx + 1) * ROAD_CELL && z1 >= (float)cz * ROAD_CELL && z0 <= (float)(cz + 1) * ROAD_CELL;
}

void road_init(void)
{
    int r, i, k, n = 0, pass, cx, cz;
    if (cell_seg) return;
    for (r = 0; r < N_ROADS; r++) {
        float lx, lz, acc = 0.0f, s = 0.0f, ex, ez, step = road_def[r].pai >= 0 ? STEP * 0.5f : STEP;       /* os ramais tem curvas mais fechadas */
        r0[r] = n;
        if (road_def[r].pai >= 0) {
            float (*cp)[2] = r == 3 ? cp3 : r == 4 ? cp4 : r == 5 ? cp5 : cp8;
            int pai = road_def[r].pai;
            if (ramal_pt[r][0] > 0.0f) {                        /* o ponto da estrada mais perto do lugar marcado */
                float b2 = 1e9f;
                for (k = r0[pai]; k < r0[pai + 1]; k++) {
                    float d = dist2d(rp[k].x, rp[k].z, ramal_pt[r][0], ramal_pt[r][1]);
                    if (d < b2) { b2 = d; road_def[r].fs = rp[k].s; }
                }
            }
            for (k = 0; k < 2; k++) road_at(road_def[r].pai, road_def[r].fs + 3.0f * (float)k, &cp[k][0], &cp[k][1], &ex, &ez);
        }
        lx = ctrl[r].p[0][0]; lz = ctrl[r].p[0][1];
        rp[n].x = lx; rp[n].z = lz; rp[n].s = 0.0f; n++;
        for (i = 0; i + 1 < ctrl[r].n; i++)
            for (k = 1; k <= 64; k++) {
                float x, z, d;
                spline(ctrl[r].p, ctrl[r].n, i, (float)k / 64.0f, &x, &z);
                d = dist2d(x, z, lx, lz);
                acc += d; s += d; lx = x; lz = z;
                if (acc >= step && n < MAXP - 1) { rp[n].x = x; rp[n].z = z; rp[n].s = s; n++; acc = 0.0f; }
            }
        ex = ctrl[r].p[ctrl[r].n - 1][0]; ez = ctrl[r].p[ctrl[r].n - 1][1];
        if (acc > 0.5f && n < MAXP - 1) { rp[n].x = ex; rp[n].z = ez; rp[n].s = s; n++; }
        else { rp[n - 1].x = ex; rp[n - 1].z = ez; }
    }
    r0[N_ROADS] = n;
    for (pass = 0; pass < 2; pass++) {            /* conta e depois guarda */
        int m = 0;
        for (cx = 0; cx < GN; cx++)
            for (cz = 0; cz < GN; cz++) {
                cell0[cx * GN + cz] = (unsigned short)m;
                for (r = 0; r < N_ROADS; r++)
                    for (k = r0[r]; k + 1 < r0[r + 1]; k++)
                        if (seg_near(k, cx, cz)) { if (cell_seg) cell_seg[m] = (unsigned short)k; m++; }
            }
        cell0[GN * GN] = (unsigned short)m;
        if (!cell_seg) { cell_seg = (unsigned short *)malloc(sizeof(*cell_seg) * (size_t)(m ? m : 1)); if (!cell_seg) { memset(cell0, 0, sizeof(cell0)); return; } }
    }
}

/* o trecho mais perto entre os pontos a..b */
static int nearest(float x, float z, int a, int b, float *bd, float *t)
{
    int cx = (int)(x / ROAD_CELL), cz = (int)(z / ROAD_CELL), i, best = -1;
    float b2 = ROAD_FAR * ROAD_FAR;
    if (cx < 0) cx = 0; else if (cx > GN - 1) cx = GN - 1;
    if (cz < 0) cz = 0; else if (cz > GN - 1) cz = GN - 1;
    for (i = cell0[cx * GN + cz]; i < cell0[cx * GN + cz + 1]; i++) {
        int k = cell_seg[i];
        const RoadPt *p = &rp[k];
        float dx, dz, ex, ez, u, d2;
        if (k < a || k >= b) continue;
        dx = p[1].x - p[0].x; dz = p[1].z - p[0].z;
        ex = x - p[0].x; ez = z - p[0].z;
        u = clampf((ex * dx + ez * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
        ex -= dx * u; ez -= dz * u;
        d2 = ex * ex + ez * ez;
        if (d2 < b2) { b2 = d2; best = k; *t = u; }
    }
    *bd = sqrtf(b2);
    return best;
}

float road_dist(float x, float z)
{
    float d, t;
    nearest(x, z, 0, MAXP, &d, &t);
    return d;
}

static void side(int k, float t, float x, float z, float *d, float *s)
{
    const RoadPt *p = &rp[k];
    float dx = p[1].x - p[0].x, dz = p[1].z - p[0].z, c = (x - p[0].x) * dz - (z - p[0].z) * dx, l2 = dx * dx + dz * dz;
    if (t <= 0.0f || t >= 1.0f) {                  /* alem das pontas a estrada continua reta (s passa do comeco e do fim) */
        int r;
        for (r = 0; r < N_ROADS; r++)
            if ((k == r0[r] && t <= 0.0f) || (k == r0[r + 1] - 2 && t >= 1.0f)) {
                t = ((x - p[0].x) * dx + (z - p[0].z) * dz) / l2;
                *d = fabsf(c) / sqrtf(l2);
            }
    }
    if (c < 0.0f) *d = -*d;
    *s = p[0].s + (p[1].s - p[0].s) * t;
}

/* leito das estradas perto de um ponto: altura (media das que passam ali, para o encontro de duas nao ter degrau) e, no
   retorno, quanto o relevo cede a ela (0 = longe) */
float road_bed(float x, float z, float *y)
{
    float b2[N_ROADS], by[N_ROADS], sum = 0.0f, sw = 0.0f, w = 0.0f;
    int cx = (int)(x / ROAD_CELL), cz = (int)(z / ROAD_CELL), i, r;
    if (cx < 0 || cz < 0 || cx >= GN || cz >= GN) return 0.0f;
    if (cell0[cx * GN + cz] == cell0[cx * GN + cz + 1]) return 0.0f;
    for (r = 0; r < N_ROADS; r++) { b2[r] = 1e9f; by[r] = 0.0f; }
    for (i = cell0[cx * GN + cz]; i < cell0[cx * GN + cz + 1]; i++) {
        int k = cell_seg[i];
        const RoadPt *p = &rp[k];
        float dx = p[1].x - p[0].x, dz = p[1].z - p[0].z, ex = x - p[0].x, ez = z - p[0].z, u, d2;
        u = clampf((ex * dx + ez * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
        ex -= dx * u; ez -= dz * u;
        d2 = ex * ex + ez * ez;
        for (r = 0; k >= r0[r + 1]; r++) {}
        if (d2 < b2[r]) { b2[r] = d2; by[r] = p[0].y + (p[1].y - p[0].y) * u; }
    }
    for (r = 0; r < N_ROADS; r++) {
        float q;
        if (b2[r] > 8.5f * 8.5f) continue;
        q = smooth(8.5f, 3.2f, sqrtf(b2[r]));
        if (q > w) w = q;
        sum += q * q * by[r]; sw += q * q;
    }
    if (sw <= 0.0f) return 0.0f;
    *y = sum / sw;
    return w;
}

int road_coords(int r, float x, float z, float *d, float *s)
{
    float t;
    int k = nearest(x, z, r0[r], r0[r + 1] - 1, d, &t);
    if (k < 0) return 0;
    side(k, t, x, z, d, s);
    return 1;
}

static float seg_d2(int k, float x, float z, float *t)
{
    const RoadPt *p = &rp[k];
    float dx = p[1].x - p[0].x, dz = p[1].z - p[0].z, ex = x - p[0].x, ez = z - p[0].z;
    *t = clampf((ex * dx + ez * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
    ex -= dx * *t; ez -= dz * *t;
    return ex * ex + ez * ez;
}

int road_coords_from(int r, int *k, float x, float z, float *d, float *s)
{
    int a = r0[r], b = r0[r + 1] - 2, i = *k, dir;
    float t = 0.0f, u, best, d2;
    if (i < a || i > b) {
        i = nearest(x, z, a, b + 1, d, &t);
        if (i < 0) { *k = -1; return 0; }
    } else {
        best = seg_d2(i, x, z, &t);
        for (dir = -1; dir <= 1; dir += 2)             /* anda pela estrada enquanto chega mais perto */
            for (; i + dir >= a && i + dir <= b && (d2 = seg_d2(i + dir, x, z, &u)) <= best; i += dir) { best = d2; t = u; }
        if (best > ROAD_FAR * ROAD_FAR) { *k = -1; return 0; }
        *d = sqrtf(best);
    }
    *k = i;
    side(i, t, x, z, d, s);
    return 1;
}

int road_in_cell(int r, float x0, float z0, float x1, float z1)
{
    int cx = (int)((x0 + x1) * 0.5f / ROAD_CELL), cz = (int)((z0 + z1) * 0.5f / ROAD_CELL), i;
    if (cx < 0 || cz < 0 || cx >= GN || cz >= GN) return 0;
    for (i = cell0[cx * GN + cz]; i < cell0[cx * GN + cz + 1]; i++) {
        int k = cell_seg[i];
        if (k < r0[r] || k + 1 >= r0[r + 1]) continue;
        if (fmaxf(rp[k].x, rp[k + 1].x) > x0 - 5.0f && fminf(rp[k].x, rp[k + 1].x) < x1 + 5.0f &&
            fmaxf(rp[k].z, rp[k + 1].z) > z0 - 5.0f && fminf(rp[k].z, rp[k + 1].z) < z1 + 5.0f) return 1;
    }
    return 0;
}

float road_len(int r) { return rp[r0[r + 1] - 1].s; }

void road_at(int r, float s, float *x, float *z, float *dx, float *dz)
{
    int a = r0[r], b = r0[r + 1] - 2, k;
    float t, l;
    while (a < b) {                              /* ultimo ponto com s menor */
        k = (a + b + 1) / 2;
        if (rp[k].s <= s) a = k; else b = k - 1;
    }
    t = clampf((s - rp[a].s) / (rp[a + 1].s - rp[a].s), 0.0f, 1.0f);
    *x = rp[a].x + (rp[a + 1].x - rp[a].x) * t;
    *z = rp[a].z + (rp[a + 1].z - rp[a].z) * t;
    *dx = rp[a + 1].x - rp[a].x; *dz = rp[a + 1].z - rp[a].z;
    l = sqrtf(*dx * *dx + *dz * *dz);
    *dx /= l; *dz /= l;
}

void road_set_height(float (*base)(float x, float z), int (*flat)(float x, float z))
{
    int r, i, k;
    for (i = 0; i < r0[N_ROADS]; i++) rp[i].y = base(rp[i].x, rp[i].z);
    for (r = 0; r < N_ROADS; r++) {
        int i0 = r0[r];
        if (road_def[r].pai >= 0)                /* enquanto esta em cima da outra estrada o ramal tem a altura dela */
            for (i = i0; i + 1 < r0[r + 1]; i++) {
                float d, t;
                k = nearest(rp[i].x, rp[i].z, r0[road_def[r].pai], r0[road_def[r].pai + 1] - 1, &d, &t);
                if (k < 0 || d > 2.5f) break;
                rp[i].y = rp[k].y + (rp[k + 1].y - rp[k].y) * t;
                i0 = i;
            }
        for (k = 0; k < (r == 5 ? 400 : 60); k++) {   /* alisa ao longo de uns 15 m: a estrada nao sobe e desce cada calombo (a do castelo sobe por igual) */
            float prev = rp[i0].y;
            for (i = i0 + 1; i + 1 < r0[r + 1]; i++) {
                float y = rp[i].y;
                if (!flat(rp[i].x, rp[i].z)) rp[i].y = 0.25f * prev + 0.5f * y + 0.25f * rp[i + 1].y;
                prev = y;
            }
        }
    }
}
