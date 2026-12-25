/* niveis.c: tira triangulos de uma malha de roupa juntando um vertice no vizinho (nenhum sai do lugar), na ordem que menos muda a aparencia.
   O erro e medido em pontos espalhados na malha inteira: quanto cada um saiu do lugar em varias poses do corpo e quanto a textura
   escorregou embaixo dele. Usado por tools/refaz_niveis.py */
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int v[3], g[3], cl, vivo, nw, cw; int *w; } Face;
typedef struct { int n, c; int *f; } Lista;
typedef struct { double c; int u, v, st; } No;

static int NV, NP, NW;
static const float *P, *UV, *WP, *WU, *Lam, *Ww;
static Face *F;
static Lista *inc;
static float *we;
static int *st, *marca, nmarca;
static No *hp;
static int hn, hc;
static const unsigned char *lock;

#define MAXF 96
#define NAO 1e30
#define DOT(x, y) ((x)[0] * (y)[0] + (x)[1] * (y)[1] + (x)[2] * (y)[2])

static void junta(Lista *l, int f) { if (l->n == l->c) { l->c = l->c ? l->c * 2 : 8; l->f = realloc(l->f, l->c * sizeof(int)); } l->f[l->n++] = f; }
static void tira(Lista *l, int f) { int i; for (i = 0; i < l->n; i++) if (l->f[i] == f) { l->f[i] = l->f[--l->n]; return; } }
static void fw(Face *f, int w) { if (f->nw == f->cw) { f->cw = f->cw ? f->cw * 2 : 8; f->w = realloc(f->w, f->cw * sizeof(int)); } f->w[f->nw++] = w; }
static int tem(const Face *f, int v) { return f->v[0] == v || f->v[1] == v || f->v[2] == v; }
static int canto(const Face *f, int v) { return f->v[0] == v ? 0 : f->v[1] == v ? 1 : 2; }

static void sobe(int i)
{
    while (i > 0) { int p = (i - 1) / 2; No t; if (hp[p].c <= hp[i].c) break; t = hp[p]; hp[p] = hp[i]; hp[i] = t; i = p; }
}
static void desce(int i)
{
    for (;;) {
        int a = 2 * i + 1, b = a + 1, m = i; No t;
        if (a < hn && hp[a].c < hp[m].c) m = a;
        if (b < hn && hp[b].c < hp[m].c) m = b;
        if (m == i) break;
        t = hp[m]; hp[m] = hp[i]; hp[i] = t; i = m;
    }
}
static void poe(double c, int u, int v)
{
    if (hn == hc) { hc = hc ? hc * 2 : 1024; hp = realloc(hp, hc * sizeof(No)); }
    hp[hn].c = c; hp[hn].u = u; hp[hn].v = v; hp[hn].st = st[u]; sobe(hn++);
}

/* ponto do triangulo abc mais perto de p: baricentricas; devolve a distancia ao quadrado */
static float perto(const float *p, const float *a, const float *b, const float *c, float w[3])
{
    float ab[3], ac[3], ap[3], bp[3], cp[3], d1, d2, d3, d4, d5, d6, va, vb, vc, v, u, k, q, d = 0;
    int i;
    for (i = 0; i < 3; i++) { ab[i] = b[i] - a[i]; ac[i] = c[i] - a[i]; ap[i] = p[i] - a[i]; bp[i] = p[i] - b[i]; cp[i] = p[i] - c[i]; }
    d1 = DOT(ab, ap); d2 = DOT(ac, ap); d3 = DOT(ab, bp); d4 = DOT(ac, bp); d5 = DOT(ab, cp); d6 = DOT(ac, cp);
    vc = d1 * d4 - d3 * d2; vb = d5 * d2 - d1 * d6; va = d3 * d6 - d5 * d4;
    if (d1 <= 0 && d2 <= 0) { w[0] = 1; w[1] = w[2] = 0; }
    else if (d3 >= 0 && d4 <= d3) { w[1] = 1; w[0] = w[2] = 0; }
    else if (d6 >= 0 && d5 <= d6) { w[2] = 1; w[0] = w[1] = 0; }
    else if (vc <= 0 && d1 >= 0 && d3 <= 0) { v = d1 / (d1 - d3); w[0] = 1 - v; w[1] = v; w[2] = 0; }
    else if (vb <= 0 && d2 >= 0 && d6 <= 0) { v = d2 / (d2 - d6); w[0] = 1 - v; w[1] = 0; w[2] = v; }
    else if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { v = (d4 - d3) / ((d4 - d3) + (d5 - d6)); w[0] = 0; w[1] = 1 - v; w[2] = v; }
    else { k = 1.0f / (va + vb + vc); v = vb * k; u = vc * k; w[1] = v; w[2] = u; w[0] = 1 - v - u; }
    for (i = 0; i < 3; i++) { q = p[i] - (w[0] * a[i] + w[1] * b[i] + w[2] * c[i]); d += q * q; }
    return d;
}
static void normal(int k, const int *v, float *n)
{
    const float *a = P + (k * NV + v[0]) * 3, *b = P + (k * NV + v[1]) * 3, *c = P + (k * NV + v[2]) * 3;
    float x[3], y[3];
    int i;
    for (i = 0; i < 3; i++) { x[i] = b[i] - a[i]; y[i] = c[i] - a[i]; }
    n[0] = x[1] * y[2] - x[2] * y[1]; n[1] = x[2] * y[0] - x[0] * y[2]; n[2] = x[0] * y[1] - x[1] * y[0];
}
static float lado2(const int *v)      /* maior lado ao quadrado (pose 0) */
{
    float m = 0;
    int i, j;
    for (i = 0; i < 3; i++) {
        const float *a = P + v[i] * 3, *b = P + v[(i + 1) % 3] * 3;
        float d = 0;
        for (j = 0; j < 3; j++) d += (a[j] - b[j]) * (a[j] - b[j]);
        if (d > m) m = d;
    }
    return m;
}
static float area_uv(const int *g)
{
    const float *a = UV + g[0] * 2, *b = UV + g[1] * 2, *c = UV + g[2] * 2;
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
}

/* ponto w na melhor das na faces novas: erro (0 peso) e qual delas; -1 = nenhuma da mesma peca */
static int avalia(int w, int cl, int na, const int *A, int (*nv)[3], int (*ng)[3], double *erro)
{
    int k, q, z, m = -1;
    double me = NAO;
    const float *p = WP + w * 3;
    for (k = 0; k < na; k++) {
        float b[3], t;
        double e;
        if (F[A[k]].cl != cl) continue;
        e = perto(p, P + nv[k][0] * 3, P + nv[k][1] * 3, P + nv[k][2] * 3, b);
        for (q = 1; q < NP; q++) {
            const float *a_ = P + (q * NV + nv[k][0]) * 3, *b_ = P + (q * NV + nv[k][1]) * 3, *c_ = P + (q * NV + nv[k][2]) * 3, *s = WP + ((size_t)q * NW + w) * 3;
            for (z = 0; z < 3; z++) { float x = s[z] - (b[0] * a_[z] + b[1] * b_[z] + b[2] * c_[z]); e += x * x; }
        }
        e /= NP;
        for (q = 0; q < 2; q++) {
            t = b[0] * UV[ng[k][0] * 2 + q] + b[1] * UV[ng[k][1] * 2 + q] + b[2] * UV[ng[k][2] * 2 + q] - WU[w * 2 + q];
            e += Lam[cl] * t * t;
        }
        if (e < me) { me = e; m = k; }
    }
    *erro = me * Ww[w];
    return m;
}

/* custo de juntar u em v; com faz, junta de verdade e devolve quantas faces sumiram */
static double custo(int u, int v, int faz)
{
    int A[MAXF], R[MAXF], na = 0, nr = 0, i, j, k, nb = 0, viz[MAXF * 2], cnt[MAXF * 2], nviz = 0, com = 0;
    int nv_[MAXF][3], ng_[MAXF][3], nt = 0, *tw = 0, *tf = 0;
    float *te = 0;
    double e0 = 0, e1 = 0;
    if ((lock && lock[u]) || inc[u].n > MAXF - 2) return NAO;
    for (i = 0; i < inc[u].n; i++) {
        Face *f = &F[inc[u].f[i]];
        if (tem(f, v)) R[nr++] = inc[u].f[i]; else A[na++] = inc[u].f[i];
        for (j = 0; j < 3; j++) {
            int x = f->v[j];
            if (x == u) continue;
            for (k = 0; k < nviz && viz[k] != x; k++) {}
            if (k == nviz) { viz[nviz] = x; cnt[nviz++] = 0; }
            cnt[k]++;
        }
    }
    if (nr < 1 || nr > 2 || na < 1) return NAO;
    for (k = 0; k < nviz; k++) { if (cnt[k] > 2) return NAO; if (cnt[k] == 1) nb++; }
    if (nb > 2 || (nb && nr != 1) || (!nb && nr != 2)) return NAO;   /* quem esta na beirada so anda por ela */
    nmarca++;                                                        /* vizinhos em comum: so os das faces que somem */
    for (i = 0; i < inc[v].n; i++) for (j = 0; j < 3; j++) marca[F[inc[v].f[i]].v[j]] = nmarca;
    for (k = 0; k < nviz; k++) if (viz[k] != v && marca[viz[k]] == nmarca) com++;
    if (com != nr) return NAO;
    for (i = 0; i < na; i++) {
        Face *f = &F[A[i]];
        int c = canto(f, u), ok = 0;
        float n0[3], n1[3], a, b, s0, s1;
        for (j = 0; j < nr; j++) if (F[R[j]].cl == f->cl && F[R[j]].g[canto(&F[R[j]], u)] == f->g[c]) { ok = 1; break; }
        if (!ok) return NAO;                                         /* rasgaria a costura */
        memcpy(nv_[i], f->v, sizeof f->v); memcpy(ng_[i], f->g, sizeof f->g);
        nv_[i][c] = v; ng_[i][c] = F[R[j]].g[canto(&F[R[j]], v)];
        for (k = 0; k < NP && k < 2; k++) {
            normal(k, f->v, n0); normal(k, nv_[i], n1);
            a = sqrtf(DOT(n0, n0)); b = sqrtf(DOT(n1, n1));
            if (b < 1e-9f || (a > 1e-10f && DOT(n0, n1) < (k ? 0.05f : 0.25f) * a * b)) return NAO;
            if (!k) { float l0 = lado2(f->v), l1 = lado2(nv_[i]); if (b / l1 < 0.05f && b / l1 < 0.7f * a / l0) return NAO; }      /* fino demais */
        }
        s0 = area_uv(f->g); s1 = area_uv(ng_[i]);
        if (s0 * s1 < 0) return NAO;
    }
    if (faz) {
        for (i = 0; i < inc[u].n; i++) nt += F[inc[u].f[i]].nw;
        tw = malloc(sizeof(int) * (nt + 1)); tf = malloc(sizeof(int) * (nt + 1)); te = malloc(sizeof(float) * (nt + 1)); nt = 0;
    }
    for (i = 0; i < na + nr; i++) {
        int fi = i < na ? A[i] : R[i - na];
        for (j = 0; j < F[fi].nw; j++) {
            int w = F[fi].w[j], m;
            double e;
            m = avalia(w, F[fi].cl, na, A, nv_, ng_, &e);
            if (m < 0) return NAO;                                   /* (nunca com faz: o custo ja foi visto antes) */
            e0 += we[w]; e1 += e;
            if (faz) { tw[nt] = w; tf[nt] = A[m]; te[nt++] = (float)e; }
        }
    }
    if (!faz) {
        float d = 0;
        for (i = 0; i < 3; i++) d += (P[u * 3 + i] - P[v * 3 + i]) * (P[u * 3 + i] - P[v * 3 + i]);
        return e1 - e0 + 1e-9 * d;
    }
    for (i = 0; i < na + nr; i++) F[i < na ? A[i] : R[i - na]].nw = 0;
    for (i = 0; i < nr; i++) { Face *f = &F[R[i]]; f->vivo = 0; for (j = 0; j < 3; j++) if (f->v[j] != u) tira(&inc[f->v[j]], R[i]); }
    for (i = 0; i < na; i++) { memcpy(F[A[i]].v, nv_[i], sizeof nv_[i]); memcpy(F[A[i]].g, ng_[i], sizeof ng_[i]); junta(&inc[v], A[i]); }
    inc[u].n = 0;
    for (i = 0; i < nt; i++) { fw(&F[tf[i]], tw[i]); we[tw[i]] = te[i]; }
    free(tw); free(tf); free(te);
    return nr;
}

static void melhor(int u)
{
    int i, j, k, viz[MAXF * 2], n = 0, bv = -1;
    double b = NAO;
    st[u]++;
    if (!inc[u].n || inc[u].n > MAXF - 2) return;
    for (i = 0; i < inc[u].n; i++) for (j = 0; j < 3; j++) {
        int x = F[inc[u].f[i]].v[j];
        if (x == u) continue;
        for (k = 0; k < n && viz[k] != x; k++) {}
        if (k == n) viz[n++] = x;
    }
    for (i = 0; i < n; i++) { double c = custo(u, viz[i], 0); if (c < b) { b = c; bv = viz[i]; } }
    if (bv >= 0) poe(b, u, bv);
}

/* P_: np poses de nv vertices soldados; fv, fg: vertice soldado e vertice do jogo em cada canto (saem mudados); cl: peca de cada face;
   uv em metros; pontos: wp (np poses), wu, face onde comecam, peso; lam: peso da textura por peca. vivo: 1 = a face ficou.
   Devolve quantos triangulos sobraram */
int niveis(int nv, int np, const float *P_, int nf, int *fv, int *fg, const int *cl, const float *uv, int nw, const float *wp, const float *wu,
           const int *wf, const float *ww, const float *lam, const unsigned char *lk, int alvo, unsigned char *vivo)
{
    int i, j, k, n = nf;
    NV = nv; NP = np; NW = nw; P = P_; UV = uv; WP = wp; WU = wu; Lam = lam; Ww = ww; lock = lk;
    F = calloc(nf, sizeof(Face)); inc = calloc(nv, sizeof(Lista)); we = calloc(nw, sizeof(float)); st = calloc(nv, sizeof(int)); marca = calloc(nv, sizeof(int));
    nmarca = 0; hp = 0; hn = hc = 0;
    for (i = 0; i < nf; i++) {
        memcpy(F[i].v, fv + i * 3, 12); memcpy(F[i].g, fg + i * 3, 12); F[i].cl = cl[i]; F[i].vivo = 1;
        for (j = 0; j < 3; j++) junta(&inc[fv[i * 3 + j]], i);
    }
    for (i = 0; i < nw; i++) fw(&F[wf[i]], i);
    for (i = 0; i < nv; i++) melhor(i);
    while (n > alvo && hn) {
        No t = hp[0];
        int viz[MAXF * 2], m = 0;
        double c;
        hp[0] = hp[--hn]; desce(0);
        if (t.st != st[t.u]) continue;
        c = custo(t.u, t.v, 0);
        if (c >= NAO) { melhor(t.u); continue; }
        if (c > t.c + 1e-4 * fabs(t.c) + 1e-12) { st[t.u]++; poe(c, t.u, t.v); continue; }
        n -= (int)custo(t.u, t.v, 1);
        st[t.u]++;
        for (i = 0; i < inc[t.v].n; i++) for (j = 0; j < 3; j++) {
            int x = F[inc[t.v].f[i]].v[j];
            for (k = 0; k < m && viz[k] != x; k++) {}
            if (k == m && m < MAXF * 2 - 1) viz[m++] = x;
        }
        for (i = 0; i < m; i++) melhor(viz[i]);
    }
    for (i = 0; i < nf; i++) { vivo[i] = (unsigned char)F[i].vivo; memcpy(fv + i * 3, F[i].v, 12); memcpy(fg + i * 3, F[i].g, 12); free(F[i].w); }
    for (i = 0; i < nv; i++) free(inc[i].f);
    free(F); free(inc); free(we); free(st); free(marca); free(hp);
    return n;
}
