/* geolib - geometria pesada das roupas (tools/build_clothes.py), chamada pelo Python com ctypes:
     - BVH de triangulos: ponto mais proximo, raios, oclusao ambiente;
     - rasterizador com z-buffer (previas e "bake" no espaco da textura);
     - simulacao de tecido (XPBD, passos pequenos) com colisao com o corpo em movimento e do pano com ele mesmo;
     - reducao de malha (QEM) que respeita costuras de textura.
   gcc -O3 -march=native -ffast-math -fopenmp -shared -fPIC -o geolib.so geolib.c -lm */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define MINF(a, b) ((a) < (b) ? (a) : (b))
#define MAXF(a, b) ((a) > (b) ? (a) : (b))

/* ------------------------------------------------------------------ BVH */

typedef struct { float lo[3], hi[3]; int left, right, first, count; } Node;
typedef struct {
    int nv, nt, nn;
    float *P;
    int *T, *order;
    Node *nodes;
    float *cen;
} BVH;

static void tri_box(const BVH *b, int t, float *lo, float *hi)
{
    int k, j;
    for (k = 0; k < 3; k++) { lo[k] = 1e30f; hi[k] = -1e30f; }
    for (j = 0; j < 3; j++) {
        const float *p = b->P + 3 * b->T[3 * t + j];
        for (k = 0; k < 3; k++) { lo[k] = MINF(lo[k], p[k]); hi[k] = MAXF(hi[k], p[k]); }
    }
}

static int build_rec(BVH *b, int first, int count)
{
    int id = b->nn++, i, k, ax, mid;
    Node *n = &b->nodes[id];
    float clo[3], chi[3];
    for (k = 0; k < 3; k++) { n->lo[k] = 1e30f; n->hi[k] = -1e30f; clo[k] = 1e30f; chi[k] = -1e30f; }
    for (i = first; i < first + count; i++) {
        float lo[3], hi[3];
        tri_box(b, b->order[i], lo, hi);
        for (k = 0; k < 3; k++) {
            float c = b->cen[3 * b->order[i] + k];
            n->lo[k] = MINF(n->lo[k], lo[k]); n->hi[k] = MAXF(n->hi[k], hi[k]);
            clo[k] = MINF(clo[k], c); chi[k] = MAXF(chi[k], c);
        }
    }
    n->first = first; n->count = count; n->left = n->right = -1;
    if (count <= 4) return id;
    ax = 0;
    if (chi[1] - clo[1] > chi[ax] - clo[ax]) ax = 1;
    if (chi[2] - clo[2] > chi[ax] - clo[ax]) ax = 2;
    /* mediana por particao em volta do meio */
    {
        float m = 0.5f * (clo[ax] + chi[ax]);
        int a = first, z = first + count - 1;
        while (a <= z) {
            if (b->cen[3 * b->order[a] + ax] < m) a++;
            else { int t = b->order[a]; b->order[a] = b->order[z]; b->order[z] = t; z--; }
        }
        mid = a;
        if (mid == first || mid == first + count) mid = first + count / 2;
    }
    {
        int l = build_rec(b, first, mid - first);
        int r = build_rec(b, mid, first + count - mid);
        b->nodes[id].left = l; b->nodes[id].right = r;
    }
    return id;
}

void *bvh_build(const float *P, int nv, const int *T, int nt)
{
    BVH *b = calloc(1, sizeof *b);
    int i, k;
    b->nv = nv; b->nt = nt;
    b->P = malloc(sizeof(float) * 3 * nv); memcpy(b->P, P, sizeof(float) * 3 * nv);
    b->T = malloc(sizeof(int) * 3 * nt); memcpy(b->T, T, sizeof(int) * 3 * nt);
    b->order = malloc(sizeof(int) * nt);
    b->cen = malloc(sizeof(float) * 3 * nt);
    b->nodes = malloc(sizeof(Node) * (2 * nt + 1));
    for (i = 0; i < nt; i++) {
        b->order[i] = i;
        for (k = 0; k < 3; k++)
            b->cen[3 * i + k] = (P[3 * T[3 * i] + k] + P[3 * T[3 * i + 1] + k] + P[3 * T[3 * i + 2] + k]) / 3.0f;
    }
    if (nt) build_rec(b, 0, nt);
    return b;
}

/* mesma topologia, posicoes novas: so refaz as caixas (nos criados em pre-ordem: filhos tem indice maior) */
void bvh_refit(void *h, const float *P)
{
    BVH *b = h;
    int i, j, k;
    memcpy(b->P, P, sizeof(float) * 3 * b->nv);
    for (i = b->nn - 1; i >= 0; i--) {
        Node *n = &b->nodes[i];
        for (k = 0; k < 3; k++) { n->lo[k] = 1e30f; n->hi[k] = -1e30f; }
        if (n->left < 0) {
            for (j = n->first; j < n->first + n->count; j++) {
                float lo[3], hi[3];
                tri_box(b, b->order[j], lo, hi);
                for (k = 0; k < 3; k++) { n->lo[k] = MINF(n->lo[k], lo[k]); n->hi[k] = MAXF(n->hi[k], hi[k]); }
            }
        } else {
            const Node *l = &b->nodes[n->left], *r = &b->nodes[n->right];
            for (k = 0; k < 3; k++) { n->lo[k] = MINF(l->lo[k], r->lo[k]); n->hi[k] = MAXF(l->hi[k], r->hi[k]); }
        }
    }
}

void bvh_free(void *h)
{
    BVH *b = h;
    if (!b) return;
    free(b->P); free(b->T); free(b->order); free(b->cen); free(b->nodes); free(b);
}

/* ponto do triangulo mais perto de p (Ericson); devolve baricentricas */
static float tri_closest(const float *p, const float *a, const float *b, const float *c, float *bc)
{
    float ab[3], ac[3], ap[3], d1 = 0, d2 = 0, d3 = 0, d4 = 0, d5 = 0, d6 = 0, va, vb, vc, v, w, den, d = 0;
    int k;
    for (k = 0; k < 3; k++) { ab[k] = b[k] - a[k]; ac[k] = c[k] - a[k]; ap[k] = p[k] - a[k]; }
    for (k = 0; k < 3; k++) { d1 += ab[k] * ap[k]; d2 += ac[k] * ap[k]; }
    if (d1 <= 0 && d2 <= 0) { v = 0; w = 0; goto done; }
    for (k = 0; k < 3; k++) { float bp = p[k] - b[k]; d3 += ab[k] * bp; d4 += ac[k] * bp; }
    if (d3 >= 0 && d4 <= d3) { v = 1; w = 0; goto done; }
    vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) { v = d1 / (d1 - d3 + 1e-30f); w = 0; goto done; }
    for (k = 0; k < 3; k++) { float cp = p[k] - c[k]; d5 += ab[k] * cp; d6 += ac[k] * cp; }
    if (d6 >= 0 && d5 <= d6) { v = 0; w = 1; goto done; }
    vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) { v = 0; w = d2 / (d2 - d6 + 1e-30f); goto done; }
    va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        w = (d4 - d3) / ((d4 - d3) + (d5 - d6) + 1e-30f); v = 1 - w; goto done;
    }
    den = 1.0f / (va + vb + vc + 1e-30f);
    v = vb * den; w = vc * den;
done:
    bc[0] = 1 - v - w; bc[1] = v; bc[2] = w;
    for (k = 0; k < 3; k++) { float q = a[k] + ab[k] * v + ac[k] * w - p[k]; d += q * q; }
    return d;
}

static float box_d2(const Node *n, const float *p)
{
    float d = 0;
    int k;
    for (k = 0; k < 3; k++) {
        float e = p[k] < n->lo[k] ? n->lo[k] - p[k] : p[k] > n->hi[k] ? p[k] - n->hi[k] : 0;
        d += e * e;
    }
    return d;
}

static int closest1(const BVH *b, const float *p, float maxd2, float *bc, float *d2out)
{
    int stack[64], sp = 0, best = -1;
    float bd = maxd2;
    stack[sp++] = 0;
    while (sp) {
        const Node *n = &b->nodes[stack[--sp]];
        if (box_d2(n, p) >= bd) continue;
        if (n->left < 0) {
            int i;
            for (i = n->first; i < n->first + n->count; i++) {
                int t = b->order[i];
                float q[3], d = tri_closest(p, b->P + 3 * b->T[3 * t], b->P + 3 * b->T[3 * t + 1], b->P + 3 * b->T[3 * t + 2], q);
                if (d < bd) { bd = d; best = t; bc[0] = q[0]; bc[1] = q[1]; bc[2] = q[2]; }
            }
        } else {
            float dl = box_d2(&b->nodes[n->left], p), dr = box_d2(&b->nodes[n->right], p);
            if (dl < dr) { stack[sp++] = n->right; stack[sp++] = n->left; }
            else { stack[sp++] = n->left; stack[sp++] = n->right; }
        }
    }
    *d2out = bd;
    return best;
}

void bvh_closest(void *h, const float *Q, int nq, float maxd, int *tri, float *bary, float *dist)
{
    const BVH *b = h;
    int i;
#pragma omp parallel for schedule(dynamic, 256)
    for (i = 0; i < nq; i++) {
        float d2, bc[3] = { 0, 0, 0 };
        tri[i] = closest1(b, Q + 3 * i, maxd * maxd, bc, &d2);
        bary[3 * i] = bc[0]; bary[3 * i + 1] = bc[1]; bary[3 * i + 2] = bc[2];
        dist[i] = sqrtf(d2);
    }
}

static int ray_box(const Node *n, const float *o, const float *inv, float tmax)
{
    float t0 = 0, t1 = tmax;
    int k;
    for (k = 0; k < 3; k++) {
        float a = (n->lo[k] - o[k]) * inv[k], b = (n->hi[k] - o[k]) * inv[k];
        if (a > b) { float t = a; a = b; b = t; }
        if (a > t0) t0 = a;
        if (b < t1) t1 = b;
    }
    return t0 <= t1;
}

static int ray1(const BVH *b, const float *o, const float *d, float tmin, float tmax, int any, float *tout, float *uout, float *vout, int skip)
{
    int stack[64], sp = 0, best = -1, k;
    float inv[3], bt = tmax;
    for (k = 0; k < 3; k++) inv[k] = fabsf(d[k]) > 1e-12f ? 1.0f / d[k] : (d[k] < 0 ? -1e12f : 1e12f);
    stack[sp++] = 0;
    while (sp) {
        const Node *n = &b->nodes[stack[--sp]];
        if (!ray_box(n, o, inv, bt)) continue;
        if (n->left < 0) {
            int i;
            for (i = n->first; i < n->first + n->count; i++) {
                int t = b->order[i];
                const float *A = b->P + 3 * b->T[3 * t], *B = b->P + 3 * b->T[3 * t + 1], *C = b->P + 3 * b->T[3 * t + 2];
                float e1[3], e2[3], pv[3], tv[3], qv[3], det, u, v, tt;
                if (t == skip) continue;
                for (k = 0; k < 3; k++) { e1[k] = B[k] - A[k]; e2[k] = C[k] - A[k]; tv[k] = o[k] - A[k]; }
                pv[0] = d[1] * e2[2] - d[2] * e2[1]; pv[1] = d[2] * e2[0] - d[0] * e2[2]; pv[2] = d[0] * e2[1] - d[1] * e2[0];
                det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
                if (fabsf(det) < 1e-14f) continue;
                det = 1.0f / det;
                u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * det;
                if (u < 0 || u > 1) continue;
                qv[0] = tv[1] * e1[2] - tv[2] * e1[1]; qv[1] = tv[2] * e1[0] - tv[0] * e1[2]; qv[2] = tv[0] * e1[1] - tv[1] * e1[0];
                v = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) * det;
                if (v < 0 || u + v > 1) continue;
                tt = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * det;
                if (tt > tmin && tt < bt) {
                    bt = tt; best = t;
                    if (uout) { *uout = u; *vout = v; }
                    if (any) { *tout = tt; return t; }
                }
            }
        } else { stack[sp++] = n->left; stack[sp++] = n->right; }
    }
    *tout = bt;
    return best;
}

/* primeiro choque de cada raio */
void bvh_rays(void *h, const float *O, const float *D, int n, float tmin, float tmax, int *tri, float *t, float *uv)
{
    const BVH *b = h;
    int i;
#pragma omp parallel for schedule(dynamic, 256)
    for (i = 0; i < n; i++) {
        float u = 0, v = 0, tt = tmax;
        tri[i] = ray1(b, O + 3 * i, D + 3 * i, tmin, tmax, 0, &tt, &u, &v, -1);
        t[i] = tt; uv[2 * i] = u; uv[2 * i + 1] = v;
    }
}

/* oclusao: raios com peso de cosseno em volta da normal; queda com a distancia. ao 1 = aberto.
   up: fracao do ceu (raios para cima que escapam), para a luz difusa de cima */
void bvh_ao(void *h, const float *P, const float *N, int n, int nr, float maxd, float bias, float *ao, float *sky)
{
    const BVH *b = h;
    float *dirs = malloc(sizeof(float) * 3 * nr);
    int i, k;
    for (k = 0; k < nr; k++) {
        float u = (k + 0.5f) / nr, r = sqrtf(u), a = k * 2.399963f;
        dirs[3 * k] = r * cosf(a); dirs[3 * k + 1] = r * sinf(a); dirs[3 * k + 2] = sqrtf(1.0f - u);
    }
#pragma omp parallel for schedule(dynamic, 64)
    for (i = 0; i < n; i++) {
        const float *o = P + 3 * i, *nn = N + 3 * i;
        float t[3], bt[3], l, org[3], occ = 0, sk = 0, skw = 0, ca, sa, rot = (float)((i * 2654435761u) >> 8) * 3.7e-7f;
        int kk, j;
        if (fabsf(nn[0]) < 0.9f) { t[0] = 0; t[1] = -nn[2]; t[2] = nn[1]; } else { t[0] = nn[2]; t[1] = 0; t[2] = -nn[0]; }
        l = sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]) + 1e-12f;
        for (j = 0; j < 3; j++) t[j] /= l;
        bt[0] = nn[1] * t[2] - nn[2] * t[1]; bt[1] = nn[2] * t[0] - nn[0] * t[2]; bt[2] = nn[0] * t[1] - nn[1] * t[0];
        ca = cosf(rot); sa = sinf(rot);
        for (j = 0; j < 3; j++) org[j] = o[j] + nn[j] * bias;
        for (kk = 0; kk < nr; kk++) {
            float x = dirs[3 * kk] * ca - dirs[3 * kk + 1] * sa, y = dirs[3 * kk] * sa + dirs[3 * kk + 1] * ca, z = dirs[3 * kk + 2];
            float d[3], tt = maxd;
            int hit;
            for (j = 0; j < 3; j++) d[j] = t[j] * x + bt[j] * y + nn[j] * z;
            hit = ray1(b, org, d, 1e-4f, maxd, 0, &tt, NULL, NULL, -1);
            {
                float up = 0.35f + 0.65f * (0.5f + 0.5f * d[1]);
                float w = hit >= 0 ? 1.0f - tt / maxd : 0.0f;
                w = sqrtf(w);
                occ += w;
                skw += up; sk += up * (1.0f - w);
            }
        }
        ao[i] = 1.0f - occ / nr;
        if (sky) sky[i] = sk / skw;
    }
    free(dirs);
}

/* ------------------------------------------------------------------ rasterizador */

/* V: x, y (pixels) e z (maior = mais perto). id/bary do triangulo visivel em cada pixel.
   cull: 0 desenha os dois lados, 1 so area positiva, -1 so negativa. two: por triangulo, 1 = dois lados (pode ser NULL) */
void raster(const float *V, const int *T, int nt, int W, int H, float *zb, int *id, float *b1, float *b2, int cull, const unsigned char *two)
{
    int t;
    for (t = 0; t < nt; t++) {
        const float *a = V + 3 * T[3 * t], *b = V + 3 * T[3 * t + 1], *c = V + 3 * T[3 * t + 2];
        float area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]), ia;
        int x0, x1, y0, y1, x, y;
        if (fabsf(area) < 1e-9f) continue;
        if (cull && !(two && two[t]) && (cull > 0 ? area < 0 : area > 0)) continue;
        ia = 1.0f / area;
        x0 = (int)floorf(MINF(a[0], MINF(b[0], c[0])) - 0.5f); x1 = (int)ceilf(MAXF(a[0], MAXF(b[0], c[0])) - 0.5f);
        y0 = (int)floorf(MINF(a[1], MINF(b[1], c[1])) - 0.5f); y1 = (int)ceilf(MAXF(a[1], MAXF(b[1], c[1])) - 0.5f);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > W - 1) x1 = W - 1;
        if (y1 > H - 1) y1 = H - 1;
        for (y = y0; y <= y1; y++)
            for (x = x0; x <= x1; x++) {
                float px = x + 0.5f, py = y + 0.5f, u, v, z;
                u = ((px - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (py - a[1])) * ia;
                v = ((b[0] - a[0]) * (py - a[1]) - (px - a[0]) * (b[1] - a[1])) * ia;
                if (u < -1e-5f || v < -1e-5f || u + v > 1.00001f) continue;
                z = a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v;
                if (z <= zb[y * W + x]) continue;
                zb[y * W + x] = z; id[y * W + x] = t; b1[y * W + x] = u; b2[y * W + x] = v;
            }
    }
}

/* ------------------------------------------------------------------ tecido (XPBD) */

typedef struct {
    int n;                      /* particulas */
    float *x, *v, *p, *w;       /* posicao, velocidade, prevista, 1/massa */
    int ne; int *e; float *l0; float *ce;       /* arestas: esticar (compliance por aresta) */
    int nb; int *b; float *b0; float *cb;       /* pares de dobra (distancia entre vertices opostos) */
    int ns; int *s; float *cs; float *sl;       /* costuras: pares com comprimento alvo sl */
    /* contato com o corpo: plano por particula, refeito a cada quadro */
    float *cp, *cn, *cvel; unsigned char *has;
    float *thick;               /* distancia minima da pele, por particula */
    float *fric;
    /* alvo (cinto etc.): puxa para um ponto com rigidez k */
    float *tgt, *tk;
    /* colisao do pano com ele mesmo */
    float selfd;
    int *hstart, *hnext; int hsize;
    float *rest;                /* posicao de descanso 2D/3D p/ ignorar vizinhos */
} Cloth;

static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* meia peca (a outra metade e o espelho): por particula, 1 = nao passa do plano x = lado_e, 2 = fica no plano x = 0 */
static const unsigned char *lado_m = NULL;
static float lado_e = 0;
void cloth_lado(const unsigned char *m, float e) { lado_m = m; lado_e = e; }

/* Roda "frames" quadros de dt com "sub" subpassos.
   corpo: bodyP tem frames+1 poses (nv x 3) seguidas; a BVH e montada da primeira.
   Tudo por ponteiros para o Python guardar o estado. */
void cloth_run(int n, float *x, float *v, const float *w,
               int ne, const int *e, const float *l0, const float *ce,
               int nb, const int *b, const float *b0, const float *cb,
               int ns, const int *s, const float *sl0, const float *sl1, float cs,
               int bnv, const float *bodyP, int bnt, const int *bodyT, const float *bodyThick,
               int bnt2, const int *bodyT2, const unsigned char *psel,   /* particulas com psel = 1 colidem so com bodyT2 */
               const float *thick, const float *fric,
               const float *tgt0, const float *tgt1, const float *tk,
               const float *restp, float selfd, int self_every,
               int frames, int sub, float dt, float gravity, float damp, float maxv, int *stats)
{
    float *p = malloc(sizeof(float) * 3 * n), *cp = malloc(sizeof(float) * 3 * n), *cn = malloc(sizeof(float) * 3 * n);
    float *cv = calloc(3 * n, sizeof(float)), *cth = malloc(sizeof(float) * n);
    unsigned char *has = calloc(n, 1);
    void *bvh = NULL, *bvh2 = NULL;
    float h = dt / sub;
    int f, st, i, k;
    int hs = 1, *head = NULL, *next = NULL;
    int nself = 0;
    if (selfd > 0) { while (hs < 2 * n) hs *= 2; head = malloc(sizeof(int) * hs); next = malloc(sizeof(int) * n); }
    if (bnt) bvh = bvh_build(bodyP, bnv, bodyT, bnt);
    if (bnt2 && psel) bvh2 = bvh_build(bodyP, bnv, bodyT2, bnt2);
    for (f = 0; f < frames; f++) {
        const float *B0 = bodyP + (size_t)f * bnv * 3, *B1 = bodyP + (size_t)(f + 1) * bnv * 3;
        /* contatos: triangulo mais perto na pose do comeco do quadro; o plano anda com o triangulo ate a pose do fim */
        if (bvh) {
            BVH *bb = bvh;
            BVH *bb2 = bvh2;
            if (f) { bvh_refit(bvh, B0); if (bvh2) bvh_refit(bvh2, B0); }
#pragma omp parallel for schedule(dynamic, 512)
            for (i = 0; i < n; i++) {
                float bc[3], d2, c0[3], c1[3], a[3], bb1[3], nn[3], l, sd, dd[3];
                int t, j;
                int alt = bb2 && psel[i];
                has[i] = 0;
                t = closest1(alt ? bb2 : bb, x + 3 * i, 0.08f * 0.08f, bc, &d2);
                if (t < 0) continue;
                {
                    const int *tr = (alt ? bodyT2 : bodyT) + 3 * t;
                    for (j = 0; j < 3; j++) {
                        c0[j] = B0[3 * tr[0] + j] * bc[0] + B0[3 * tr[1] + j] * bc[1] + B0[3 * tr[2] + j] * bc[2];
                        c1[j] = B1[3 * tr[0] + j] * bc[0] + B1[3 * tr[1] + j] * bc[1] + B1[3 * tr[2] + j] * bc[2];
                        a[j] = B0[3 * tr[1] + j] - B0[3 * tr[0] + j];
                        bb1[j] = B0[3 * tr[2] + j] - B0[3 * tr[0] + j];
                    }
                    cth[i] = bodyThick ? bodyThick[tr[0]] * bc[0] + bodyThick[tr[1]] * bc[1] + bodyThick[tr[2]] * bc[2] : 0.0f;
                }
                nn[0] = a[1] * bb1[2] - a[2] * bb1[1]; nn[1] = a[2] * bb1[0] - a[0] * bb1[2]; nn[2] = a[0] * bb1[1] - a[1] * bb1[0];
                l = sqrtf(dot3(nn, nn)) + 1e-20f;
                for (j = 0; j < 3; j++) { nn[j] /= l; dd[j] = x[3 * i + j] - c0[j]; }
                sd = dot3(dd, nn);
                /* fora do corpo e perto de uma aresta: normal = direcao ate o ponto (contato mais suave) */
                if (sd > 0 && d2 > 1e-10f) {
                    float dl = sqrtf(d2);
                    if (sd / dl > 0.2f) for (j = 0; j < 3; j++) nn[j] = dd[j] / dl;
                }
                for (j = 0; j < 3; j++) { cp[3 * i + j] = c0[j]; cn[3 * i + j] = nn[j]; cv[3 * i + j] = (c1[j] - c0[j]) / dt; }
                has[i] = 1;
            }
        }
        for (st = 0; st < sub; st++) {
            float tf = (st + 1.0f) / sub, gt = ((float)f + tf) / frames;
            for (i = 0; i < n; i++) {
                float *vi = v + 3 * i;
                if (w[i] <= 0) { p[3 * i] = x[3 * i]; p[3 * i + 1] = x[3 * i + 1]; p[3 * i + 2] = x[3 * i + 2]; continue; }
                vi[1] -= gravity * h;
                {
                    float s2 = dot3(vi, vi);
                    if (s2 > maxv * maxv) { float q = maxv / sqrtf(s2); vi[0] *= q; vi[1] *= q; vi[2] *= q; }
                }
                for (k = 0; k < 3; k++) p[3 * i + k] = x[3 * i + k] + vi[k] * h;
            }
            /* esticar */
            for (i = 0; i < ne; i++) {
                float *a = p + 3 * e[2 * i], *c = p + 3 * e[2 * i + 1], wa = w[e[2 * i]], wc = w[e[2 * i + 1]];
                float d[3] = { a[0] - c[0], a[1] - c[1], a[2] - c[2] }, l = sqrtf(dot3(d, d)), C, al, q, ws = wa + wc;
                if (l < 1e-9f || ws <= 0) continue;
                C = l - l0[i];
                al = ce[i] / (h * h);
                if (C < 0) al *= 6.0f;          /* comprimir e mais mole do que esticar */
                q = -C / (ws + al) / l;
                for (k = 0; k < 3; k++) { a[k] += wa * q * d[k]; c[k] -= wc * q * d[k]; }
            }
            /* dobra */
            for (i = 0; i < nb; i++) {
                float *a = p + 3 * b[2 * i], *c = p + 3 * b[2 * i + 1], wa = w[b[2 * i]], wc = w[b[2 * i + 1]];
                float d[3] = { a[0] - c[0], a[1] - c[1], a[2] - c[2] }, l = sqrtf(dot3(d, d)), C, al, q, ws = wa + wc;
                if (l < 1e-9f || ws <= 0) continue;
                C = l - b0[i];
                if (C > 0) continue;            /* so resiste a dobrar (encurtar) */
                al = cb[i] / (h * h);
                q = -C / (ws + al) / l;
                for (k = 0; k < 3; k++) { a[k] += wa * q * d[k]; c[k] -= wc * q * d[k]; }
            }
            /* costuras (fecham aos poucos: sl0 -> sl1) */
            for (i = 0; i < ns; i++) {
                float *a = p + 3 * s[2 * i], *c = p + 3 * s[2 * i + 1], wa = w[s[2 * i]], wc = w[s[2 * i + 1]];
                float d[3] = { a[0] - c[0], a[1] - c[1], a[2] - c[2] }, l = sqrtf(dot3(d, d)), L = sl0[i] + (sl1[i] - sl0[i]) * gt, C, q, ws = wa + wc;
                if (l < 1e-9f || ws <= 0 || l <= L) continue;
                C = l - L;
                q = -C / (ws + cs / (h * h)) / l;
                for (k = 0; k < 3; k++) { a[k] += wa * q * d[k]; c[k] -= wc * q * d[k]; }
            }
            /* alvos */
            if (tk) for (i = 0; i < n; i++) if (tk[i] > 0 && w[i] > 0)
                for (k = 0; k < 3; k++) p[3 * i + k] += (tgt0[3 * i + k] + (tgt1[3 * i + k] - tgt0[3 * i + k]) * gt - p[3 * i + k]) * tk[i];
            /* pano com pano (esferas): barato, a cada self_every subpassos */
            if (selfd > 0 && (st % self_every) == 0) {
                float inv = 1.0f / selfd;
                memset(head, 255, sizeof(int) * hs);
                for (i = 0; i < n; i++) {
                    unsigned a = (unsigned)((int)floorf(p[3 * i] * inv) * 73856093) ^ (unsigned)((int)floorf(p[3 * i + 1] * inv) * 19349663) ^
                                 (unsigned)((int)floorf(p[3 * i + 2] * inv) * 83492791);
                    a &= (unsigned)(hs - 1);
                    next[i] = head[a]; head[a] = i;
                }
                for (i = 0; i < n; i++) {
                    int cx = (int)floorf(p[3 * i] * inv), cy = (int)floorf(p[3 * i + 1] * inv), cz = (int)floorf(p[3 * i + 2] * inv), dx, dy, dz;
                    for (dx = -1; dx <= 1; dx++) for (dy = -1; dy <= 1; dy++) for (dz = -1; dz <= 1; dz++) {
                        unsigned a = ((unsigned)((cx + dx) * 73856093) ^ (unsigned)((cy + dy) * 19349663) ^ (unsigned)((cz + dz) * 83492791)) & (unsigned)(hs - 1);
                        int j;
                        for (j = head[a]; j >= 0; j = next[j]) {
                            float d[3], d2, r[3], r2, l, q, ws;
                            if (j <= i) continue;
                            for (k = 0; k < 3; k++) d[k] = p[3 * i + k] - p[3 * j + k];
                            d2 = dot3(d, d);
                            if (d2 >= selfd * selfd || d2 < 1e-14f) continue;
                            for (k = 0; k < 3; k++) r[k] = restp[3 * i + k] - restp[3 * j + k];
                            r2 = dot3(r, r);
                            if (r2 < 2.6f * selfd * selfd) continue;       /* vizinhos no proprio pano */
                            ws = w[i] + w[j];
                            if (ws <= 0) continue;
                            l = sqrtf(d2);
                            q = 0.5f * (selfd - l) / l / ws;
                            for (k = 0; k < 3; k++) { p[3 * i + k] += w[i] * q * d[k]; p[3 * j + k] -= w[j] * q * d[k]; }
                            nself++;
                        }
                    }
                }
            }
            /* corpo */
            if (bvh) for (i = 0; i < n; i++) if (has[i] && w[i] > 0) {
                float c[3], d[3], sd, t = tf * dt, th = thick[i] + cth[i];
                for (k = 0; k < 3; k++) { c[k] = cp[3 * i + k] + cv[3 * i + k] * t; d[k] = p[3 * i + k] - c[k]; }
                sd = dot3(d, cn + 3 * i);
                if (sd < th) {
                    float push = th - sd, rel[3], rn, rt[3], tl;
                    if (push > 0.02f) push = 0.02f;
                    for (k = 0; k < 3; k++) p[3 * i + k] += cn[3 * i + k] * push;
                    /* atrito: desfaz parte do deslize em relacao a pele */
                    for (k = 0; k < 3; k++) rel[k] = p[3 * i + k] - x[3 * i + k] - cv[3 * i + k] * h;
                    rn = dot3(rel, cn + 3 * i);
                    for (k = 0; k < 3; k++) rt[k] = rel[k] - cn[3 * i + k] * rn;
                    tl = sqrtf(dot3(rt, rt));
                    if (tl > 1e-9f) {
                        float lim = fric[i] * push, q = tl <= lim ? 1.0f : lim / tl;
                        for (k = 0; k < 3; k++) p[3 * i + k] -= rt[k] * q;
                    }
                }
            }
            if (lado_m) for (i = 0; i < n; i++) {
                if (lado_m[i] == 2) p[3 * i] = 0;
                else if (lado_m[i] == 1 && p[3 * i] < lado_e) p[3 * i] = lado_e;
            }
            {
                float dk = 1.0f - damp * h;
                if (dk < 0) dk = 0;
                for (i = 0; i < n; i++) {
                    if (w[i] <= 0) continue;
                    for (k = 0; k < 3; k++) {
                        v[3 * i + k] = (p[3 * i + k] - x[3 * i + k]) / h * dk;
                        x[3 * i + k] = p[3 * i + k];
                    }
                }
            }
        }
    }
    if (stats) stats[0] = nself;
    if (bvh) bvh_free(bvh);
    if (bvh2) bvh_free(bvh2);
    free(p); free(cp); free(cn); free(cv); free(cth); free(has); free(head); free(next);
}

/* ------------------------------------------------------------------ reducao (QEM com costuras) */

/* Cada canto de triangulo aponta para um vertice de posicao (T) e para um "atributo" (A: uv etc., varios por posicao
   nas costuras). Colapso de meia-aresta u -> v: vertice de costura/borda so anda ao longo da costura. O atributo novo de
   cada canto de u sai do atributo de v no mesmo lado da costura. grp: rotulo por triangulo (peca de cor/ossos): a divisa
   entre rotulos tambem e tratada como costura. weight: peso do erro por vertice (>1 preserva mais). */

typedef struct { double c; int u, v, vu, vv; } HeapE;
typedef struct { HeapE *a; int n, cap; } Heap;

static void hpush(Heap *h, HeapE e)
{
    int i;
    if (h->n == h->cap) { h->cap = h->cap ? h->cap * 2 : 4096; h->a = realloc(h->a, sizeof(HeapE) * h->cap); }
    i = h->n++;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h->a[p].c <= e.c) break;
        h->a[i] = h->a[p]; i = p;
    }
    h->a[i] = e;
}

static HeapE hpop(Heap *h)
{
    HeapE r = h->a[0], e = h->a[--h->n];
    int i = 0;
    for (;;) {
        int c = 2 * i + 1;
        if (c >= h->n) break;
        if (c + 1 < h->n && h->a[c + 1].c < h->a[c].c) c++;
        if (h->a[c].c >= e.c) break;
        h->a[i] = h->a[c]; i = c;
    }
    if (h->n) h->a[i] = e;
    return r;
}

typedef struct { int *a; int n, cap; } IVec;
static void ipush(IVec *v, int x)
{
    if (v->n == v->cap) { v->cap = v->cap ? v->cap * 2 : 8; v->a = realloc(v->a, sizeof(int) * v->cap); }
    v->a[v->n++] = x;
}
static void idel(IVec *v, int x)
{
    int i;
    for (i = 0; i < v->n; i++) if (v->a[i] == x) { v->a[i] = v->a[--v->n]; return; }
}

typedef struct {
    int nv, nt;
    const float *P;
    int *T, *A;
    const int *grp;
    const float *bone;      /* nv x K: pesos dos ossos (para nao juntar articulacoes) */
    int K;
    float bone_w;
    unsigned char *alive, *dead, *seam, *lock;
    IVec *vf;
    double (*Q)[10];
    const float *wgt;
} Dec;

static void qadd_plane(double *q, double a, double b, double c, double d, double w)
{
    q[0] += w * a * a; q[1] += w * a * b; q[2] += w * a * c; q[3] += w * a * d;
    q[4] += w * b * b; q[5] += w * b * c; q[6] += w * b * d;
    q[7] += w * c * c; q[8] += w * c * d; q[9] += w * d * d;
}
static double qeval(const double *q, const float *p)
{
    double x = p[0], y = p[1], z = p[2];
    return q[0] * x * x + 2 * q[1] * x * y + 2 * q[2] * x * z + 2 * q[3] * x + q[4] * y * y + 2 * q[5] * y * z + 2 * q[6] * y +
           q[7] * z * z + 2 * q[8] * z + q[9];
}

static void tnormal(const float *a, const float *b, const float *c, double *n)
{
    double x1 = b[0] - a[0], y1 = b[1] - a[1], z1 = b[2] - a[2], x2 = c[0] - a[0], y2 = c[1] - a[1], z2 = c[2] - a[2];
    n[0] = y1 * z2 - z1 * y2; n[1] = z1 * x2 - x1 * z2; n[2] = x1 * y2 - y1 * x2;
}

/* aresta u-v: quantos triangulos vivos a tem, e se e costura (atributo ou rotulo diferente dos dois lados, ou borda) */
static int edge_info(Dec *d, int u, int v, int *seam)
{
    int i, cnt = 0, au[2] = { -1, -1 }, av[2] = { -1, -1 }, g[2] = { -1, -1 };
    for (i = 0; i < d->vf[u].n; i++) {
        int t = d->vf[u].a[i], k, ku = -1, kv = -1;
        for (k = 0; k < 3; k++) { if (d->T[3 * t + k] == u) ku = k; if (d->T[3 * t + k] == v) kv = k; }
        if (kv < 0) continue;
        if (cnt < 2) { au[cnt] = d->A[3 * t + ku]; av[cnt] = d->A[3 * t + kv]; g[cnt] = d->grp ? d->grp[t] : 0; }
        cnt++;
    }
    *seam = cnt != 2 || au[0] != au[1] || av[0] != av[1] || g[0] != g[1];
    return cnt;
}

static double ecost(Dec *d, int u, int v)
{
    double q[10], c;
    int k;
    for (k = 0; k < 10; k++) q[k] = d->Q[u][k] + d->Q[v][k];
    c = qeval(q, d->P + 3 * v);
    if (c < 0) c = 0;
    if (d->wgt) c *= d->wgt[u];
    if (d->bone && d->bone_w > 0) {
        double s = 0, L = 0;
        for (k = 0; k < d->K; k++) s += fabs(d->bone[d->K * u + k] - d->bone[d->K * v + k]);
        for (k = 0; k < 3; k++) { double e = d->P[3 * u + k] - d->P[3 * v + k]; L += e * e; }
        c += d->bone_w * s * L;
    }
    {   /* empate em areas planas: prefere arestas curtas */
        double L = 0;
        for (k = 0; k < 3; k++) { double e = d->P[3 * u + k] - d->P[3 * v + k]; L += e * e; }
        c += 1e-7 * L;
    }
    return c;
}

static int can_collapse(Dec *d, int u, int v, double minq)
{
    int i, k, sm, cnt = edge_info(d, u, v, &sm);
    int nb = 0;
    if (cnt == 0 || d->lock[u]) return 0;
    if (d->seam[u] && !sm) return 0;            /* sai da costura: nao */
    if (d->seam[u] >= 3 ) return 0;             /* cruzamento de costuras */
    /* condicao de ligacao: vizinhos comuns = triangulos da aresta */
    for (i = 0; i < d->vf[u].n; i++) {
        int t = d->vf[u].a[i];
        for (k = 0; k < 3; k++) {
            int w = d->T[3 * t + k], j, m, seen = 0;
            if (w == u || w == v) continue;
            for (j = 0; j < i && !seen; j++) for (m = 0; m < 3; m++) if (d->T[3 * d->vf[u].a[j] + m] == w) { seen = 1; break; }
            if (seen) continue;
            for (j = 0; j < d->vf[v].n; j++) {
                int tt = d->vf[v].a[j];
                if (d->T[3 * tt] == w || d->T[3 * tt + 1] == w || d->T[3 * tt + 2] == w) { nb++; break; }
            }
        }
    }
    if (nb != cnt) return 0;
    for (i = 0; i < d->vf[u].n; i++) {
        int t = d->vf[u].a[i], a[3], has = 0;
        double n0[3], n1[3], l0, l1, dt;
        for (k = 0; k < 3; k++) { a[k] = d->T[3 * t + k]; if (a[k] == v) has = 1; }
        if (has) continue;
        tnormal(d->P + 3 * a[0], d->P + 3 * a[1], d->P + 3 * a[2], n0);
        for (k = 0; k < 3; k++) if (a[k] == u) a[k] = v;
        tnormal(d->P + 3 * a[0], d->P + 3 * a[1], d->P + 3 * a[2], n1);
        l0 = sqrt(n0[0] * n0[0] + n0[1] * n0[1] + n0[2] * n0[2]); l1 = sqrt(n1[0] * n1[0] + n1[1] * n1[1] + n1[2] * n1[2]);
        if (l1 < 1e-12) return 0;
        dt = n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2];
        if (dt < 0.25 * l0 * l1) return 0;
        {   /* triangulo fino demais */
            double e = 0;
            for (k = 0; k < 3; k++) {
                const float *p = d->P + 3 * a[k], *q = d->P + 3 * a[(k + 1) % 3];
                double L = (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]);
                if (L > e) e = L;
            }
            if (l1 / (e + 1e-20) < minq) return 0;
        }
    }
    return 1;
}

int decimate(int nv, const float *P, int nt, int *T, int *A, const int *grp, const float *bone, int K, float bone_w,
             const float *wgt, const unsigned char *lock, float seam_w, int target, unsigned char *alive_out)
{
    Dec d;
    int i, k, live = nt, *ver;
    Heap h = { 0, 0, 0 };
    double scale = 0;
    memset(&d, 0, sizeof d);
    d.nv = nv; d.nt = nt; d.P = P; d.T = T; d.A = A; d.grp = grp; d.bone = bone; d.K = K; d.wgt = wgt;
    d.alive = malloc(nt); memset(d.alive, 1, nt);
    d.dead = calloc(nv, 1); d.seam = calloc(nv, 1); d.lock = calloc(nv, 1);
    if (lock) memcpy(d.lock, lock, nv);
    d.vf = calloc(nv, sizeof(IVec));
    d.Q = calloc(nv, sizeof(double) * 10);
    ver = calloc(nv, sizeof(int));
    for (i = 0; i < nt; i++) for (k = 0; k < 3; k++) ipush(&d.vf[T[3 * i + k]], i);
    for (i = 0; i < nt; i++) {
        double n[3], l;
        tnormal(P + 3 * T[3 * i], P + 3 * T[3 * i + 1], P + 3 * T[3 * i + 2], n);
        l = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        scale += l * 0.5;
        if (l < 1e-16) continue;
        for (k = 0; k < 3; k++) n[k] /= l;
        {
            const float *p = P + 3 * T[3 * i];
            double dd = -(n[0] * p[0] + n[1] * p[1] + n[2] * p[2]);
            for (k = 0; k < 3; k++) qadd_plane(d.Q[T[3 * i + k]], n[0], n[1], n[2], dd, l * 0.5);
        }
    }
    scale /= nt;
    d.bone_w = bone_w * (float)scale;
    /* costuras: planos perpendiculares e contagem de arestas de costura por vertice */
    for (i = 0; i < nt; i++) for (k = 0; k < 3; k++) {
        int u = T[3 * i + k], v = T[3 * i + (k + 1) % 3], sm, c = edge_info(&d, u, v, &sm);
        double n[3], ex[3], m[3], l;
        int j;
        if (!sm) continue;
        if (c == 1 || u < v) { if (d.seam[u] < 250) d.seam[u]++; if (d.seam[v] < 250) d.seam[v]++; }
        tnormal(P + 3 * T[3 * i], P + 3 * T[3 * i + 1], P + 3 * T[3 * i + 2], n);
        for (j = 0; j < 3; j++) ex[j] = P[3 * v + j] - P[3 * u + j];
        m[0] = ex[1] * n[2] - ex[2] * n[1]; m[1] = ex[2] * n[0] - ex[0] * n[2]; m[2] = ex[0] * n[1] - ex[1] * n[0];
        l = sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
        if (l < 1e-16) continue;
        for (j = 0; j < 3; j++) m[j] /= l;
        {
            double dd = -(m[0] * P[3 * u] + m[1] * P[3 * u + 1] + m[2] * P[3 * u + 2]);
            qadd_plane(d.Q[u], m[0], m[1], m[2], dd, seam_w * scale);
            qadd_plane(d.Q[v], m[0], m[1], m[2], dd, seam_w * scale);
        }
    }
    for (i = 0; i < nt; i++) for (k = 0; k < 3; k++) {
        int u = T[3 * i + k], v = T[3 * i + (k + 1) % 3];
        HeapE a = { ecost(&d, u, v), u, v, 0, 0 }, b = { ecost(&d, v, u), v, u, 0, 0 };
        hpush(&h, a); hpush(&h, b);
    }
    while (live > target && h.n) {
        HeapE e = hpop(&h);
        int u = e.u, v = e.v, j;
        IVec fu;
        int mapn = 0, mapa[8], mapb[8], mapg[8];
        if (d.dead[u] || d.dead[v] || ver[u] != e.vu || ver[v] != e.vv) continue;
        if (!can_collapse(&d, u, v, 0.03)) continue;
        /* atributo de u -> atributo de v, por lado */
        for (i = 0; i < d.vf[u].n; i++) {
            int t = d.vf[u].a[i], ku = -1, kv = -1;
            for (k = 0; k < 3; k++) { if (T[3 * t + k] == u) ku = k; if (T[3 * t + k] == v) kv = k; }
            if (kv >= 0 && mapn < 8) { mapa[mapn] = A[3 * t + ku]; mapb[mapn] = A[3 * t + kv]; mapg[mapn] = grp ? grp[t] : 0; mapn++; }
        }
        {   /* todo atributo de u tem que ter par */
            int ok = 1;
            for (i = 0; i < d.vf[u].n && ok; i++) {
                int t = d.vf[u].a[i], au = -1, m, f = 0;
                for (k = 0; k < 3; k++) if (T[3 * t + k] == u) au = A[3 * t + k];
                for (m = 0; m < mapn; m++) if (mapa[m] == au) f = 1;
                if (!f) ok = 0;
            }
            if (!ok) continue;
        }
        (void)mapg;
        fu = d.vf[u];
        d.vf[u].a = NULL; d.vf[u].n = d.vf[u].cap = 0;
        for (i = 0; i < fu.n; i++) {
            int t = fu.a[i], ku = -1, has = 0, m;
            for (k = 0; k < 3; k++) { if (T[3 * t + k] == u) ku = k; if (T[3 * t + k] == v) has = 1; }
            if (has) {
                d.alive[t] = 0; live--;
                for (k = 0; k < 3; k++) if (T[3 * t + k] != u) idel(&d.vf[T[3 * t + k]], t);
            } else {
                int au = A[3 * t + ku];
                T[3 * t + ku] = v;
                for (m = 0; m < mapn; m++) if (mapa[m] == au) { A[3 * t + ku] = mapb[m]; break; }
                ipush(&d.vf[v], t);
            }
        }
        free(fu.a);
        d.dead[u] = 1;
        for (k = 0; k < 10; k++) d.Q[v][k] += d.Q[u][k];
        ver[v]++;
        for (i = 0; i < d.vf[v].n; i++) {
            int t = d.vf[v].a[i];
            for (j = 0; j < 3; j++) {
                int w = T[3 * t + j];
                if (w == v) continue;
                { HeapE a = { ecost(&d, v, w), v, w, ver[v], ver[w] }; hpush(&h, a); }
                { HeapE a = { ecost(&d, w, v), w, v, ver[w], ver[v] }; hpush(&h, a); }
            }
        }
        /* arestas entre vizinhos continuam validas (custo quase igual); reconsidera as que falharam antes */
        for (i = 0; i < d.vf[v].n; i++) {
            int t = d.vf[v].a[i];
            for (j = 0; j < 3; j++) {
                int a1 = T[3 * t + j], b1 = T[3 * t + (j + 1) % 3];
                if (a1 == v || b1 == v) continue;
                { HeapE a = { ecost(&d, a1, b1), a1, b1, ver[a1], ver[b1] }; hpush(&h, a); }
                { HeapE a = { ecost(&d, b1, a1), b1, a1, ver[b1], ver[a1] }; hpush(&h, a); }
            }
        }
    }
    memcpy(alive_out, d.alive, nt);
    for (i = 0; i < nv; i++) free(d.vf[i].a);
    free(d.vf); free(d.Q); free(d.alive); free(d.dead); free(d.seam); free(d.lock); free(ver); free(h.a);
    return live;
}
