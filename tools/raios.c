/* raios.c: oclusao ambiente por raios (usado por tools/build_cabecas.py). Arvore de caixas simples sobre os triangulos.
   gcc -O3 -march=native -ffast-math -fopenmp -shared -fPIC -o raios.so raios.c -lm */
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float lo[3], hi[3]; int a, b; } No;      /* folha: a = primeiro triangulo, b = -quantidade; no: filhos a e b */
static const float *V; static const int *T; static int *ord; static No *no; static int nno;

static void caixa(int i, int n, No *q)
{
    int k, j, c;
    for (c = 0; c < 3; c++) { q->lo[c] = 1e9f; q->hi[c] = -1e9f; }
    for (k = i; k < i + n; k++) for (j = 0; j < 3; j++) for (c = 0; c < 3; c++) {
        float x = V[T[ord[k] * 3 + j] * 3 + c];
        if (x < q->lo[c]) q->lo[c] = x;
        if (x > q->hi[c]) q->hi[c] = x;
    }
}
static int eixo;
static float cen(int t) { return V[T[t * 3] * 3 + eixo] + V[T[t * 3 + 1] * 3 + eixo] + V[T[t * 3 + 2] * 3 + eixo]; }
static int cmp(const void *p, const void *q) { float a = cen(*(const int *)p), b = cen(*(const int *)q); return a < b ? -1 : a > b; }
static int monta(int i, int n)
{
    int k = nno++, c; No *q = &no[k];
    caixa(i, n, q);
    if (n <= 4) { q->a = i; q->b = -n; return k; }
    eixo = 0; for (c = 1; c < 3; c++) if (q->hi[c] - q->lo[c] > q->hi[eixo] - q->lo[eixo]) eixo = c;
    qsort(ord + i, (size_t)n, sizeof(int), cmp);
    { int a = monta(i, n / 2), b = monta(i + n / 2, n - n / 2); no[k].a = a; no[k].b = b; }
    return k;
}
static int bate(const float *o, const float *d, float tmax)
{
    int pilha[64], np = 0;
    float iv[3]; int c;
    for (c = 0; c < 3; c++) iv[c] = 1.0f / (fabsf(d[c]) > 1e-9f ? d[c] : 1e-9f);
    pilha[np++] = 0;
    while (np) {
        const No *q = &no[pilha[--np]];
        float t0 = 0, t1 = tmax; int k;
        for (c = 0; c < 3; c++) {
            float a = (q->lo[c] - o[c]) * iv[c], b = (q->hi[c] - o[c]) * iv[c];
            if (a > b) { float t = a; a = b; b = t; }
            if (a > t0) t0 = a;
            if (b < t1) t1 = b;
        }
        if (t0 > t1) continue;
        if (q->b >= 0) { pilha[np++] = q->a; pilha[np++] = q->b; continue; }
        for (k = q->a; k < q->a - q->b; k++) {
            const float *A = V + T[ord[k] * 3] * 3, *B = V + T[ord[k] * 3 + 1] * 3, *C = V + T[ord[k] * 3 + 2] * 3;
            float e1[3], e2[3], h[3], s[3], g[3], det, u, v, t, f;
            for (c = 0; c < 3; c++) { e1[c] = B[c] - A[c]; e2[c] = C[c] - A[c]; s[c] = o[c] - A[c]; }
            h[0] = d[1] * e2[2] - d[2] * e2[1]; h[1] = d[2] * e2[0] - d[0] * e2[2]; h[2] = d[0] * e2[1] - d[1] * e2[0];
            det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
            if (fabsf(det) < 1e-14f) continue;
            f = 1.0f / det; u = f * (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]);
            if (u < 0 || u > 1) continue;
            g[0] = s[1] * e1[2] - s[2] * e1[1]; g[1] = s[2] * e1[0] - s[0] * e1[2]; g[2] = s[0] * e1[1] - s[1] * e1[0];
            v = f * (d[0] * g[0] + d[1] * g[1] + d[2] * g[2]);
            if (v < 0 || u + v > 1) continue;
            t = f * (e2[0] * g[0] + e2[1] * g[1] + e2[2] * g[2]);
            if (t > 1e-5f && t < tmax) return 1;
        }
    }
    return 0;
}
/* fracao do ceu visivel (peso do cosseno) de cada ponto; alto > 0: a luz de cima vale mais */
void ao(const float *verts, int nv, const int *tris, int nt, const float *p, const float *n, int np, int nr, float dist, float alto, float *out)
{
    int i;
    (void)nv; V = verts; T = tris; ord = malloc(sizeof(int) * (size_t)nt); no = malloc(sizeof(No) * (size_t)(2 * nt + 2)); nno = 0;
    for (i = 0; i < nt; i++) ord[i] = i;
    monta(0, nt);
#pragma omp parallel for schedule(dynamic, 256)
    for (i = 0; i < np; i++) {
        const float *N = n + i * 3; float t[3], b[3], o[3], l, s = 0, w = 0; int k;
        float ax = fabsf(N[0]) < 0.8f ? 1.0f : 0.0f;
        t[0] = 0 * N[2] - (1 - ax) * N[1] ; t[1] = (1 - ax) * N[0] - ax * N[2]; t[2] = ax * N[1];      /* eixo x (ou y) */
        t[0] = ax > 0 ? 0.0f : N[2]; t[1] = ax > 0 ? -N[2] : 0.0f; t[2] = ax > 0 ? N[1] : -N[0];
        l = 1.0f / sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2] + 1e-12f); t[0] *= l; t[1] *= l; t[2] *= l;
        b[0] = N[1] * t[2] - N[2] * t[1]; b[1] = N[2] * t[0] - N[0] * t[2]; b[2] = N[0] * t[1] - N[1] * t[0];
        for (k = 0; k < 3; k++) o[k] = p[i * 3 + k] + N[k] * 4e-4f;
        for (k = 0; k < nr; k++) {
            float u = ((float)k + 0.5f) / (float)nr, a = (float)k * 2.399963f + (float)(i % 97) * 0.37f, r = sqrtf(u), z = sqrtf(1 - u), x = r * cosf(a), y = r * sinf(a), d[3], q;
            int c; for (c = 0; c < 3; c++) d[c] = t[c] * x + b[c] * y + N[c] * z;
            q = 1.0f + alto * d[1]; if (q < 0.05f) q = 0.05f;
            w += q; if (!bate(o, d, dist)) s += q;
        }
        out[i] = s / w;
    }
    free(ord); free(no);
}
