/* Lendas do Norte - o terreno de longe (ver longe.h) */
#include <stdlib.h>
#include <string.h>
#ifdef HOST_BUILD
#include <stdio.h>
#endif
#include "world.h"
#include "longe.h"
#include "mapa.h"
#include "road.h"
#include "render.h"
#include "vu1.h"
#include "tex.h"
#include "platform.h"

#define NQ     8                    /* faces por lado */
#define NIV    6                    /* 32, 64, 128, 256, 512 e 1024 m */
#define RAIZ   4                    /* raizes por lado: o mundo tem 4096 m */
#define N_NOS  230
#define HB     1024
#define MAXT   36
#define T_UV   0.42f                /* como no chao de perto */
#define T_ROCHA 0.17f
#define T_ALTO  0.50f

enum { VAZIO, PRONTO, MAR };
typedef struct {
    int key;                        /* nivel << 16 | ix << 8 | iz */
    short vu, prox;                 /* malha; proximo da mesma gaveta */
    unsigned char estado, nt;
    float mn, mx;
    int visto;
    Conj t[MAXT];
} No;
static No nos[N_NOS];
static short gaveta[HB];
static int quadro, n_uso;

/* distancia (ate a beira) em que cada nivel se divide */
static const float divide[NIV] = { 26.0f, 60.0f, 128.0f, 265.0f, 550.0f, 1150.0f };

static unsigned char ped_on[256][256 / 4];          /* 2 bits por pedaco de 16 m do mundo: 1 inteiro, 2 coberto por um quadrado de 32 m */
static short ped_l[900][2];
static int n_ped;

#define MAX_DES 200
static struct { short no; float d; } des[MAX_DES];
static int n_des, tem_agua;
#define MAX_PED 12
static struct { int key; float p; } pedidos[MAX_PED];
static int n_pedidos, n_faltam;
static V3 cp;

/* estradas e rio em trechos de 8 m, para as faixas de longe */
#define MAX_FX 480
static struct { float x, z, dx, dz, w; unsigned char agua; } fx_[MAX_FX];
static int n_fx;

static int gav(int key) { return (int)((unsigned)key * 2654435761u >> 22) & (HB - 1); }
static No *acha(int key)
{
    int k;
    for (k = gaveta[gav(key)]; k >= 0; k = nos[k].prox) if (nos[k].key == key) return &nos[k];
    return 0;
}
static void tira(No *n)
{
    short *p = &gaveta[gav(n->key)];
    int k = (int)(n - nos);
    while (*p >= 0 && *p != k) p = &nos[*p].prox;
    if (*p == k) *p = n->prox;
    if (n->vu >= 0) vu1_mesh_free(n->vu);
    n->vu = -1; n->estado = VAZIO; n->key = -1; n->nt = 0;
    n_uso--;
}

void longe_solta(void)
{
    int k;
    for (k = 0; k < N_NOS; k++) if (nos[k].estado) tira(&nos[k]);
}

void longe_init(void)
{
    int r, k;
    for (k = 0; k < HB; k++) gaveta[k] = -1;
    for (k = 0; k < N_NOS; k++) { nos[k].vu = -1; nos[k].estado = VAZIO; nos[k].key = -1; }
    n_fx = 0;
    for (r = 0; r < N_ROADS; r++) {
        float s, l = road_len(r);
        for (s = 0.0f; s < l + 3.9f && n_fx < MAX_FX; s += 8.0f, n_fx++) {
            road_at(r, s < l ? s : l, &fx_[n_fx].x, &fx_[n_fx].z, &fx_[n_fx].dx, &fx_[n_fx].dz);
            fx_[n_fx].w = 1.9f * road_def[r].larg; fx_[n_fx].agua = s > 0.0f ? 0 : 2;       /* 2: comeco de uma faixa */
        }
    }
    for (k = 0; k < mapa_linhas[0].n && n_fx < MAX_FX; k++, n_fx++) {
        const float *p = mapa_pts[mapa_linhas[0].p0 + k], *q = p + (k + 1 < mapa_linhas[0].n ? 3 : -3);
        float dx = q[0] - p[0], dz = q[1] - p[1], l = sqrtf(dx * dx + dz * dz) * (k + 1 < mapa_linhas[0].n ? 1.0f : -1.0f);
        fx_[n_fx].x = p[0]; fx_[n_fx].z = p[1]; fx_[n_fx].dx = dx / l; fx_[n_fx].dz = dz / l; fx_[n_fx].w = p[2] * 0.92f;
        fx_[n_fx].agua = k ? 1 : 3;
    }
}

/* ---------- malha de um quadrado ---------- */
typedef struct { float x, y, z, r, g, b; int tex; } PV;
static PV pv[NQ + 1][NQ + 1];
static struct { float x, y, z, r, g, b, u, v; } fq[4];
static int conta;                                    /* 1: so conta as faces */
static int n_faces;
#define MAX_FACES 288                                /* 80 do terreno e as faixas: em volta do castelo passam cinco estradas e o rio */
static unsigned char f_tex[MAX_FACES];

static V3 normal3(const PV *a, const PV *b, const PV *c) { return v3norm(v3cross(v3(b->x - a->x, b->y - a->y, b->z - a->z), v3(c->x - a->x, c->y - a->y, c->z - a->z))); }

/* direcao de onde a textura e projetada: a que menos estica o pior dos dois triangulos (numa crista eles olham para lados diferentes) */
static int eixo_face(const PV *a, const PV *b, const PV *c, const PV *d)
{
    static const float dir[5][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0.7071f, 0.7071f }, { 0.7071f, -0.7071f } };
    V3 m = normal3(a, b, c), n = normal3(a, c, d);
    float s, melhor = fminf(fabsf(m.y), fabsf(n.y)) * (1.0f / 0.72f);
    int e, r = 0;
    if (melhor >= 1.0f) return 0;
    for (e = 1; e < 5; e++) {
        s = fminf(fabsf(m.x * dir[e][0] + m.z * dir[e][1]), fabsf(n.x * dir[e][0] + n.z * dir[e][1])) * (1.0f / 0.69f);
        if (s > melhor) { melhor = s; r = e; }
    }
    return r;
}

static void face(const PV *a, const PV *b, const PV *c, const PV *d, int tex, float esc, int saia)
{
    const PV *p[4];
    float mu = 1e9f, mv = 1e9f, xu = -1e9f, xv = -1e9f, k = esc;
    int i, lado = 0;
    if (conta) { if (n_faces < MAX_FACES) f_tex[n_faces++] = (unsigned char)tex; return; }
    p[0] = a; p[1] = b; p[2] = c; p[3] = d;
    if (tex == TX_ROCK || tex == TX_SNOW) k *= T_ROCHA / T_UV;
    lado = saia ? (fabsf(b->x - a->x) > fabsf(b->z - a->z) ? 2 : 1) : eixo_face(a, b, c, d);
    for (i = 0; i < 4; i++) {
        float y = p[i]->y;
        fq[i].x = p[i]->x; fq[i].y = y; fq[i].z = p[i]->z; fq[i].r = p[i]->r; fq[i].g = p[i]->g; fq[i].b = p[i]->b;
        fq[i].u = lado ? encosta_u(lado, p[i]->x, p[i]->z) : p[i]->x; fq[i].v = lado ? -y * T_ALTO : p[i]->z;
        mu = fminf(mu, fq[i].u); mv = fminf(mv, fq[i].v); xu = fmaxf(xu, fq[i].u); xv = fmaxf(xv, fq[i].v);
    }
    while ((xu - mu) * k > 6.9f || (xv - mv) * k > 6.9f) k *= 0.5f;
    mu = floorf(mu * k); mv = floorf(mv * k);
    for (i = 0; i < 4; i++) vu1_mesh_vertex_tex(fq[i].x, fq[i].y, fq[i].z, fq[i].r, fq[i].g, fq[i].b, fq[i].u * k - mu, fq[i].v * k - mv, tex);
}

/* altura da malha (as faces do proprio quadrado) num ponto */
static float na_malha(float x, float z, float x0, float z0, float q)
{
    float u = clampf((x - x0) / q, 0.0f, NQ - 0.001f), v = clampf((z - z0) / q, 0.0f, NQ - 0.001f), a, b;
    int i = (int)u, j = (int)v;
    a = u - (float)i; b = v - (float)j;
    if (a >= b) return pv[i][j].y + (pv[i + 1][j].y - pv[i][j].y) * a + (pv[i + 1][j + 1].y - pv[i + 1][j].y) * b;
    return pv[i][j].y + (pv[i][j + 1].y - pv[i][j].y) * b + (pv[i + 1][j + 1].y - pv[i][j + 1].y) * a;
}

static const float saia_[NIV] = { 2.6f, 4.5f, 8.0f, 15.0f, 30.0f, 60.0f };
static float fundo;                                  /* ate onde as saias descem */
static const PV *beira(int l, int k) { return l == 0 ? &pv[k][0] : l == 1 ? &pv[k][NQ] : l == 2 ? &pv[0][k] : &pv[NQ][k]; }
/* o pe da saia: num paredao que cruza a beira, o vizinho de outro nivel passa bem mais longe do que no plano */
static PV pe_saia(int l, int k, int lv)
{
    PV p = *beira(l, k);
    float d = 0.0f;
    if (k > 0) d = fabsf(p.y - beira(l, k - 2)->y);
    if (k < NQ) d = fmaxf(d, fabsf(p.y - beira(l, k + 2)->y));
    p.y = fmaxf(p.y - saia_[lv] - 0.85f * d, fundo);
    return p;
}

static void faces_do_no(float x0, float z0, float q, int lv, float S)
{
    float esc = T_UV / (float)(1 << (lv > 1 ? lv - 1 : 0));
    int i, j, k, l;
    for (i = 0; i < NQ; i++)
        for (j = 0; j < NQ; j++) {
            const PV *a = &pv[i][j], *b = &pv[i + 1][j], *c = &pv[i + 1][j + 1], *d = &pv[i][j + 1];
            static const unsigned char forca[6] = { 0, 1, 2, 5, 4, 3 };                  /* no empate manda a mais "forte": pedra, neve, areia */
            int t = a->tex;
            if (a->tex != b->tex || a->tex != c->tex || a->tex != d->tex) {
                int n[6] = { 0, 0, 0, 0, 0, 0 }, e;
                n[a->tex]++; n[b->tex]++; n[c->tex]++; n[d->tex]++;
                for (t = 1, e = 2; e < 6; e++) if (n[e] > n[t] || (n[e] == n[t] && forca[e] > forca[t])) t = e;
            }
            if (!conta && fmaxf(fmaxf(a->y, b->y), fmaxf(c->y, d->y)) < W_WATER - 1.2f) {}     /* fundo do mar: a agua tapa, mas a conta e a mesma nas duas passadas */
            face(a, b, c, d, t, esc, 0);
        }
    /* saia: 4 faces por lado, penduradas na beira (que so tem os vertices pares), para nao abrir fresta com o vizinho de outro nivel */
    for (l = 0; l < 4; l++)
        for (k = 0; k < NQ; k += 2) {
            int volta = l == 0 || l == 3 ? 2 : 0;
            const PV *a = beira(l, k + volta), *b = beira(l, k + 2 - volta);
            PV c = pe_saia(l, k + 2 - volta, lv), d = pe_saia(l, k + volta, lv);
            face(a, b, &c, &d, a->tex == b->tex ? a->tex : TX_ROCK == a->tex || TX_ROCK == b->tex ? TX_ROCK : TX_GRASS, esc, 1);
        }
    /* estradas e rio: faixas por cima das faces */
    if (lv <= 3) {
        float ergue = 0.10f + 0.05f * q;
        for (k = 0; k + 1 < n_fx; k++) {
            float mx = (fx_[k].x + fx_[k + 1].x) * 0.5f, mz = (fx_[k].z + fx_[k + 1].z) * 0.5f, lu, wq;
            int agua = fx_[k].agua & 1, e;
            PV w[4];
            if (fx_[k + 1].agua & 2 || mx < x0 || mx >= x0 + S || mz < z0 || mz >= z0 + S) continue;
            if (agua && lv == 0) continue;                                        /* o leito ja aparece no relevo */
            wq = lv > 1 ? 1.0f + 0.25f * (float)(lv - 1) : 1.0f;                   /* de longe a faixa mais larga continua a aparecer */
            lu = agua ? 1.0f : 0.94f;
            for (e = 0; e < 4; e++) {
                int o = k + (e == 1 || e == 2);
                float lado = (e == 0 || e == 1 ? 1.0f : -1.0f) * fx_[o].w * wq;
                w[e].x = fx_[o].x + fx_[o].dz * lado; w[e].z = fx_[o].z - fx_[o].dx * lado;
                w[e].y = na_malha(w[e].x, w[e].z, x0, z0, q) + ergue;
                if (agua) { w[e].r = 70.0f * lu; w[e].g = 112.0f * lu; w[e].b = 132.0f * lu; }
                else { w[e].r = 118.0f * lu; w[e].g = 96.0f * lu; w[e].b = 67.0f * lu; }
            }
            face(&w[0], &w[1], &w[2], &w[3], agua ? TX_WATER : TX_DIRT, T_UV, 0);
        }
    }
}

static float acaso(unsigned *h) { *h = *h * 1103515245u + 12345u; return (float)(*h >> 8 & 0xffff) / 65536.0f; }

static int monta(int key)
{
    static float hh[NQ + 3][NQ + 3];
    int lv = key >> 16, ix = key >> 8 & 255, iz = key & 255, i, j, k, passo = 2 << lv, livre = -1;        /* passo em vertices de 2 m */
    float S = (float)(32 << lv), q = S / NQ, x0 = WORLD_MIN + (float)ix * S, z0 = WORLD_MIN + (float)iz * S, mn = 1e9f, mx = -1e9f;
    int gi = (int)(x0 / W_CELL), gj = (int)(z0 / W_CELL);
    No *n;
    for (k = 0; k < N_NOS && livre < 0; k++) if (!nos[k].estado) livre = k;
    if (livre < 0 || (plat_free_mb() > 0.0f && plat_free_mb() < 0.75f)) {          /* sem vaga ou sem memoria: sai o que nao aparece ha mais tempo */
        int velho = -1;
        for (k = 0; k < N_NOS; k++) if (nos[k].estado && nos[k].visto < quadro - 1 && (velho < 0 || nos[k].visto < nos[velho].visto)) velho = k;
        if (velho < 0) return 0;
        tira(&nos[velho]);
        if (livre < 0) livre = velho;
    }
    n = &nos[livre];
    for (i = -1; i <= NQ + 1; i++)
        for (j = -1; j <= NQ + 1; j++) {
            float h = world_grid_h(gi + i * passo, gj + j * passo);
            if (lv <= 2) h += 0.62f * world_wheat(x0 + (float)i * q, z0 + (float)j * q);        /* o lencol de espigas */
            hh[i + 1][j + 1] = h;
            if (i >= 0 && j >= 0 && i <= NQ && j <= NQ) { mn = fminf(mn, h); mx = fmaxf(mx, h); }
        }
    n->key = key; n->mn = mn; n->mx = mx; n->nt = 0; n->visto = quadro; n->vu = -1;
    n->prox = gaveta[gav(key)]; gaveta[gav(key)] = (short)livre; n_uso++;
    if (mx < W_WATER - 0.7f) { n->estado = MAR; return 1; }
    for (i = 0; i <= NQ; i++)
        for (j = 0; j <= NQ; j++) {
            PV *p = &pv[i][j];
            V3 nn = v3norm(v3(hh[i][j + 1] - hh[i + 2][j + 1], 2.0f * q, hh[i + 1][j] - hh[i + 1][j + 2]));
            Col c;
            p->x = x0 + (float)i * q; p->z = z0 + (float)j * q; p->y = hh[i + 1][j + 1];
            nn.y -= 0.018f * (float)lv;                                                /* a face grande alisa a encosta: a pedra aparece igual */
            c = world_look(p->x, p->z, p->y, nn, &p->tex);
            if (lv >= 1) c = colscale(c, 1.0f - 0.24f * smooth(0.46f, 0.60f, world_mata(p->x, p->z)));     /* por baixo das arvores de longe */
            p->r = c.r; p->g = c.g; p->b = c.b;
        }
    for (k = 1; k < NQ; k += 2) {                 /* a beira so com os vertices pares */
        PV *b[4], *a0[4], *a1[4];
        b[0] = &pv[k][0]; a0[0] = &pv[k - 1][0]; a1[0] = &pv[k + 1][0];
        b[1] = &pv[k][NQ]; a0[1] = &pv[k - 1][NQ]; a1[1] = &pv[k + 1][NQ];
        b[2] = &pv[0][k]; a0[2] = &pv[0][k - 1]; a1[2] = &pv[0][k + 1];
        b[3] = &pv[NQ][k]; a0[3] = &pv[NQ][k - 1]; a1[3] = &pv[NQ][k + 1];
        for (i = 0; i < 4; i++) { b[i]->y = (a0[i]->y + a1[i]->y) * 0.5f; b[i]->r = (a0[i]->r + a1[i]->r) * 0.5f; b[i]->g = (a0[i]->g + a1[i]->g) * 0.5f; b[i]->b = (a0[i]->b + a1[i]->b) * 0.5f; }
    }
    conta = 1; n_faces = 0; fundo = mn - saia_[lv];
    faces_do_no(x0, z0, q, lv, S);
    if (vu1_mesh_begin2(n_faces * 2)) {
        float meio = floorf((mn + mx) * 0.5f);
        vu1_mesh_compact(x0 + S * 0.5f, meio, z0 + S * 0.5f, S <= 128.0f ? 1.0f / 256.0f : S / 32768.0f);
        vu1_mesh_density(128.0f * T_UV / (float)(1 << (lv > 1 ? lv - 1 : 0)), 128.0f * T_ROCHA / (float)(1 << (lv > 1 ? lv - 1 : 0)));
        for (k = 0; k < n_faces; k++) vu1_mesh_quad(vu1_tex_static(f_tex[k]));
        if (vu1_mesh_layout()) { conta = 0; faces_do_no(x0, z0, q, lv, S); n->vu = (short)vu1_mesh_end(); }
    }
    if (n->vu < 0) { n->estado = PRONTO; tira(n); return 0; }
    n->estado = PRONTO;
    if (lv >= 1 && lv <= 3) {                     /* conjuntos de arvores */
        int m = lv == 3 ? 6 : 5;
        float e = S / (float)m;
        unsigned h = (unsigned)key * 2654435761u;
        for (i = 0; i < m; i++)
            for (j = 0; j < m; j++) {
                float x, z, y, f;
                Conj *t;
                x = x0 + ((float)i + 0.15f + 0.7f * acaso(&h)) * e; z = z0 + ((float)j + 0.15f + 0.7f * acaso(&h)) * e;
                f = world_mata(x, z);
                if (acaso(&h) > smooth(0.47f, 0.58f, f) || n->nt >= MAXT) continue;
                if (road_dist(x, z) < 2.0f + e * 0.28f || world_village_dist(x, z) < 24.0f) continue;
                y = na_malha(x, z, x0, z0, q);
                if (y < W_WATER + 0.8f || y > 118.0f) continue;
                t = &n->t[n->nt++];
                t->x = (unsigned short)((x - WORLD_MIN) * 16.0f); t->z = (unsigned short)((z - WORLD_MIN) * 16.0f); t->y = (short)(y * 16.0f);
                t->s = (unsigned char)((9.5f + 3.5f * acaso(&h) + (float)lv * 0.8f) * 8.0f);
                k = acaso(&h) < smooth(0.3f, 0.7f, world_pinho(x, z));
                if (acaso(&h) < 0.5f) k |= 2;
                t->t = (unsigned char)(k | (int)(e * 1.24f) << 2);
            }
    }
    return 1;
}

/* ---------- escolha ---------- */
static void pede(int key, float p)
{
    int k;
    n_faltam++;
    for (k = 0; k < n_pedidos; k++) if (pedidos[k].key == key) return;
    if (n_pedidos == MAX_PED && p >= pedidos[MAX_PED - 1].p) return;
    k = n_pedidos < MAX_PED ? n_pedidos++ : MAX_PED - 1;
    for (; k > 0 && pedidos[k - 1].p > p; k--) pedidos[k] = pedidos[k - 1];
    pedidos[k].key = key; pedidos[k].p = p;
}
static void marca_ped(int gi, int gj, int v)
{
    if (n_ped >= 900) return;
    ped_on[gi][gj >> 2] = (unsigned char)((ped_on[gi][gj >> 2] & ~(3 << (gj & 3) * 2)) | v << (gj & 3) * 2);
    ped_l[n_ped][0] = (short)gi; ped_l[n_ped++][1] = (short)gj;
}
#define KEY(lv, ix, iz) ((lv) << 16 | (ix) << 8 | (iz))
static int filhos(int lv, int ix, int iz)         /* os quatro estao prontos? (nivel 0: os pedacos) */
{
    int k;
    for (k = 0; k < 4; k++) {
        int a = ix * 2 + (k & 1), b = iz * 2 + (k >> 1);
        if (lv == 0 ? !world_ped_pronto(a, b) : !acha(KEY(lv - 1, a, b))) return 0;
    }
    return 1;
}

static void anda(int lv, int ix, int iz)
{
    float S = (float)(32 << lv), x0 = WORLD_MIN + (float)ix * S, z0 = WORLD_MIN + (float)iz * S, dx, dz, d, r, lim = divide[lv];
    No *n = acha(KEY(lv, ix, iz));
    int k, vis, quer;
    V3 c;
    dx = cp.x < x0 ? x0 - cp.x : cp.x > x0 + S ? cp.x - x0 - S : 0.0f;
    dz = cp.z < z0 ? z0 - cp.z : cp.z > z0 + S ? cp.z - z0 - S : 0.0f;
    d = sqrtf(dx * dx + dz * dz);
    if (n) { c = v3(x0 + S * 0.5f, (n->mn + n->mx) * 0.5f, z0 + S * 0.5f); r = (n->mx - n->mn) * 0.5f + S * 0.7072f; n->visto = quadro; }
    else { c = v3(x0 + S * 0.5f, 30.0f, z0 + S * 0.5f); r = S * 0.7072f + 60.0f; }
    vis = r_sphere_in_view(c, r);
    if (n && lv >= 1) {
        /* plano: pode esperar mais para se dividir; serra: divide antes. Falesia e castelo aparecem de longe */
        float a = (n->mx - n->mn) / S;
        lim *= a < 0.06f ? 0.70f : a > 0.30f ? 1.15f : 1.0f;
        if (n->estado == MAR) lim = 0.0f;
        else if (lv >= 1 && lv <= 3 && mapa_falesia_perto(x0, z0, x0 + S, z0 + S)) lim *= 1.35f;
    }
    if (lv <= 1 && d >= lim && d < 78.0f && world_tem_praca(x0, z0, S)) lim = lv ? 78.0f : 62.0f;      /* a praca calcada so existe nos pedacos de perto: que nao apareca de repente */
    quer = d < lim;
    if (quer) {
        if (filhos(lv, ix, iz)) {
            for (k = 0; k < 4; k++) {
                int a = ix * 2 + (k & 1), b = iz * 2 + (k >> 1);
                if (lv) anda(lv - 1, a, b); else marca_ped(a, b, 1);
            }
            return;
        }
        if (lv) for (k = 0; k < 4; k++) {
            int a = ix * 2 + (k & 1), b = iz * 2 + (k >> 1);
            No *f = acha(KEY(lv - 1, a, b));
            if (f) f->visto = quadro;
            else pede(KEY(lv - 1, a, b), d + (vis ? 0.0f : 400.0f) + 8.0f * (float)lv);
        }
    }
    if (!n) {
        pede(KEY(lv, ix, iz), d * 0.7f + (vis ? 0.0f : 400.0f) - (lv ? 0.0f : 60.0f));
        if (filhos(lv, ix, iz)) {                 /* afastando: os filhos ficam ate o pai chegar */
            for (k = 0; k < 4; k++) {
                int a = ix * 2 + (k & 1), b = iz * 2 + (k >> 1);
                if (lv) anda(lv - 1, a, b); else marca_ped(a, b, 1);
            }
        }
        return;
    }
    if (lv == 0) for (k = 0; k < 4; k++) marca_ped(ix * 2 + (k & 1), iz * 2 + (k >> 1), 2);
    if (vis && n->mn < W_WATER) tem_agua = 1;
    if (vis && n->estado == PRONTO && n_des < MAX_DES) { des[n_des].no = (short)(n - nos); des[n_des++].d = d; }
}

static int n_feitos;                       /* pedidos ja atendidos desde o ultimo longe_escolhe */
void longe_escolhe(V3 cam, int ativo)
{
    int i, j, k;
    cp = cam; quadro++;
    n_feitos = 0;
    for (k = 0; k < n_ped; k++) ped_on[ped_l[k][0]][ped_l[k][1] >> 2] = 0;
    n_ped = n_des = n_pedidos = n_faltam = tem_agua = 0;
    if (!ativo) return;
    for (i = 0; i < RAIZ; i++) for (j = 0; j < RAIZ; j++) anda(NIV - 1, i, j);
    /* ordem de perto para longe: menos trocas de neblina e o que esta na frente esconde o resto no Z */
    for (i = 1; i < n_des; i++) {
        short no = des[i].no; float d = des[i].d;
        for (j = i; j > 0 && des[j - 1].d > d; j--) des[j] = des[j - 1];
        des[j].no = no; des[j].d = d;
    }
}
int longe_ped(int gi, int gj) { return gi < 0 || gj < 0 || gi > 255 || gj > 255 ? 0 : ped_on[gi][gj >> 2] >> (gj & 3) * 2 & 3; }
int longe_agua(void) { return tem_agua; }

void longe_desenha(void)
{
    int k;
#ifdef HOST_BUILD
    if (getenv("NOSTAT")) {        /* quadrados desenhados por nivel e as faces de cada textura */
        int q[NIV] = { 0 }, f[NIV] = { 0 };
        for (k = 0; k < n_des; k++) { int lv = nos[des[k].no].key >> 16; int b, nv, qd, tx, m = nos[des[k].no].vu; q[lv]++; for (b = 0; b < vu1_mesh_batches(m); b++) { vu1_batch_verts(m, b, &nv, &qd, &tx); f[lv] += nv; } }
        fprintf(stderr, "NOS %d:", n_des);
        for (k = 0; k < NIV; k++) fprintf(stderr, " %d m %d (%d v)", 32 << k, q[k], f[k]);
        { int g, m = 0; for (g = 0; g < n_ped; g++) m += (ped_on[ped_l[g][0]][ped_l[g][1] >> 2] >> (ped_l[g][1] & 3) * 2 & 3) == 1; fprintf(stderr, " | pedacos %d\n", m); }
    }
#endif
    for (k = 0; k < n_des; k++) {
        const No *n = &nos[des[k].no];
        float S = (float)(32 << (n->key >> 16));
        r_fog_at(des[k].d + S * 0.35f);
        vu1_draw_static(n->vu);
    }
    r_fog_at(0.0f);
}

int longe_falta(void) { return n_pedidos - n_feitos; }
int longe_monta_uma(void)
{
    while (n_feitos < n_pedidos) { int key = pedidos[n_feitos++].key; if (!acha(key)) return monta(key); }
    return 0;
}
void longe_monta(void)
{
    int k, volta;
    for (volta = 0; volta < 200 && n_pedidos; volta++) {
        for (k = 0; k < n_pedidos; k++) if (!acha(pedidos[k].key) && !monta(pedidos[k].key)) return;
        longe_escolhe(cp, 1);
    }
}

int longe_conjuntos(const Conj **lista, int *qt, int max)
{
    int k, m = 0;
    for (k = 0; k < n_des && m < max; k++) {
        const No *n = &nos[des[k].no];
        if (n->nt) { lista[m] = n->t; qt[m++] = n->nt; }
    }
    return m;
}

void longe_numeros(int *a, int *b, int *c) { *a = n_uso; *b = n_des; *c = n_faltam; }
