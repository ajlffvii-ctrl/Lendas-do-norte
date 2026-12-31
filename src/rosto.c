/* Lendas do Norte - editor de rosto (ver rosto.h) */
#include <string.h>
#include <math.h>
#include "rosto.h"

/* pontos de referencia de cada modelo (m, pose de ligacao): olho, raio dele, boca (y e meia largura), nariz (ponta y z, raiz y), queixo */
typedef struct { float ex, ey, ez, er, by, bl, bz, ny, nz, ry, qy, qz; } Marcos;
static const Marcos marcos[2] = {
    { 0.0338f, 1.6986f, 0.0659f, 0.0149f, 1.6252f, 0.0210f, 0.092f, 1.6550f, 0.1130f, 1.6970f, 1.5940f, 0.080f },
    { 0.0345f, 1.6560f, 0.0591f, 0.0164f, 1.5876f, 0.0190f, 0.094f, 1.6175f, 0.1100f, 1.6540f, 1.5570f, 0.078f },
};

/* de onde se conta o y do centro */
enum { Y_OLHO, Y_BOCA, Y_NARIZ, Y_QUEIXO };
/* uma parte do rosto por linha. Medidas em mm no homem (na mulher, as mesmas); d, s e g sao os do ajuste no maximo; menos: quanto disso vale
   para o lado negativo (0 = tudo) */
typedef struct { unsigned char aj, y, olho, malhas; float c[3], r[3], q0, d[3], s[3], g, menos; } Parte;
#define P1 2      /* mexe na malha da pele (sempre) */
#define P2 4      /* e na barba */
#define P3 8      /* e no cabelo */
static const Parte partes[] = {
    /* contorno */
    { RO_LARGURA,     Y_BOCA,   0, P2 | P3, { 0, 26, -66 },  { 118, 84, 92 }, 0.20f, { 0, 0, 0 }, { 0.095f, 0, 0 }, 0 },
    { RO_LARGURA,     Y_OLHO,   1, 0,       { 0, 0, 0 },     { 0, 0, 0 },     0,     { 1.6f, 0, 0 }, { 0, 0, 0 }, 0 },
    { RO_MACAS,       Y_OLHO,   0, P2 | P3, { 56, -29, -20 }, { 31, 25, 40 },  0.04f, { 6.6f, 1.6f, 5.0f }, { 0, 0, 0 }, 0, 0.65f },
    { RO_BOCHECHA,    Y_BOCA,   0, P2,      { 48, 13, -38 }, { 40, 40, 50 },  0.03f, { 6.8f, 0, 4.8f }, { 0, 0, 0 }, 0, 0.75f },
    { RO_MANDIBULA,   Y_BOCA,   0, P2,      { 56, -8, -68 }, { 36, 38, 48 },  0.08f, { 8.4f, -1.6f, 0 }, { 0, 0, 0 }, 0, 0.8f },
    { RO_QUEIXO_ALT,  Y_QUEIXO, 0, P2,      { 0, -6, -8 },   { 52, 38, 56 },  0.10f, { 0, -10.0f, 1.0f }, { 0, 0, 0 }, 0 },
    { RO_QUEIXO_PROJ, Y_QUEIXO, 0, P2,      { 0, 2, 2 },     { 40, 30, 44 },  0.08f, { 0, 0, 9.5f }, { 0, 0, 0 }, 0 },
    { RO_QUEIXO_LARG, Y_QUEIXO, 0, P2,      { 0, -2, -4 },   { 56, 34, 52 },  0.10f, { 0, 0, 0 }, { 0.34f, 0, 0 }, 0 },
    { RO_TESTA,       Y_OLHO,   0, 0,       { 0, 24, 22 },   { 60, 26, 36 },  0.06f, { 0, 0, 5.0f }, { 0, 0, 0 }, 0, 0.6f },
    /* olhos: centro e raio sao os do olho */
    { RO_OLHO_TAM,    Y_OLHO,   1, 0,       { 0, 0, 0 },     { 0, 0, 0 },     0,     { 0, 0, 0 }, { 0.20f, 0.20f, 0.20f }, 0 },
    { RO_OLHO_DIST,   Y_OLHO,   1, 0,       { 0, 0, 0 },     { 0, 0, 0 },     0,     { 4.2f, 0, 0 }, { 0, 0, 0 }, 0 },
    { RO_OLHO_ALT,    Y_OLHO,   1, 0,       { 0, 0, 0 },     { 0, 0, 0 },     0,     { 0, 4.6f, 0 }, { 0, 0, 0 }, 0 },
    { RO_OLHO_INC,    Y_OLHO,   1, 0,       { 0, 0, 0 },     { 0, 0, 0 },     0,     { 0, 0, 0 }, { 0, 0, 0 }, 0.17f },
    /* sobrancelhas */
    { RO_SOB_ALT,     Y_OLHO,   0, 0,       { 35, 22, 22 },  { 36, 17, 34 },  0.10f, { 0, 4.4f, 0 }, { 0, 0, 0 }, 0 },
    { RO_SOB_INC,     Y_OLHO,   0, 0,       { 35, 22, 22 },  { 38, 18, 34 },  0.20f, { 0, 0, 0 }, { 0, 0, 0 }, 0.17f },
    /* nariz */
    { RO_NARIZ_LARG,  Y_NARIZ,  0, 0,       { 0, -4, -12 },  { 32, 21, 32 },  0.12f, { 0, 0, 0 }, { 0.44f, 0, 0 }, 0 },
    { RO_NARIZ_LARG,  Y_NARIZ,  0, 0,       { 0, 20, -14 },  { 24, 22, 26 },  0.10f, { 0, 0, 0 }, { 0.22f, 0, 0 }, 0 },
    { RO_NARIZ_COMP,  Y_NARIZ,  0, 0,       { 0, -5, -10 },  { 27, 29, 34 },  0.08f, { 0, -7.5f, 0 }, { 0, 0, 0 }, 0 },
    { RO_NARIZ_PROJ,  Y_NARIZ,  0, 0,       { 0, 2, -4 },    { 25, 34, 34 },  0.05f, { 0, 0, 9.0f }, { 0, 0, 0 }, 0 },
    { RO_NARIZ_PERFIL, Y_NARIZ, 0, 0,       { 0, 21, -12 },  { 18, 21, 28 },  0.03f, { 0, 0, 5.4f }, { 0, 0, 0 }, 0 },
    { RO_NARIZ_PONTA, Y_NARIZ,  0, 0,       { 0, 0, 0 },     { 21, 16, 24 },  0.05f, { 0, 5.6f, 0.8f }, { 0, 0, 0 }, 0 },
    /* boca */
    { RO_BOCA_LARG,   Y_BOCA,   0, P2,      { 0, 0, 0 },     { 58, 24, 44 },  0.20f, { 0, 0, 0 }, { 0.27f, 0, 0 }, 0 },
    { RO_BOCA_LABIO,  Y_BOCA,   0, 0,       { 0, 0, 0 },     { 33, 15, 30 },  0.15f, { 0, 0, 2.6f }, { 0, 0.62f, 0 }, 0 },
    { RO_BOCA_ALT,    Y_BOCA,   0, P2,      { 0, 0, -4 },    { 46, 25, 42 },  0.12f, { 0, 5.0f, 0 }, { 0, 0, 0 }, 0 },
    { RO_BOCA_CANTO,  Y_BOCA,   0, P2,      { 22, 0, -8 },   { 17, 14, 28 },  0.05f, { 0.6f, 4.2f, 0 }, { 0, 0, 0 }, 0 },
    /* orelhas */
    { RO_ORELHA_TAM,  Y_OLHO,   0, P3,      { 76, -4, -74 }, { 40, 56, 50 },  0.20f, { 0, 0, 0 }, { 0.26f, 0.24f, 0.24f }, 0 },
    { RO_ORELHA_PONTA, Y_OLHO,  0, P3,      { 92, 19, -88 }, { 18, 17, 27 },  0.04f, { 6.0f, 25.0f, -11.0f }, { 0, 0, 0 }, 0, 0.001f },
};

void rosto_prepara(Rosto *r, int sexo, const RostoV *v)
{
    static int conta;
    const Marcos *m = &marcos[sexo != 0];
    unsigned k;
    int i, n = 0;
    Rosto a;
    memcpy(&a, r, sizeof a);
    memset(r, 0, sizeof *r);
    r->sexo = sexo;
    r->oc[0] = m->ex; r->oc[1] = m->ey; r->oc[2] = m->ez + 0.004f;
    r->oir[0] = 1.0f / 0.0215f; r->oir[1] = 1.0f / 0.0150f; r->oir[2] = 1.0f / 0.030f;
    r->grossa = 1.0f + 0.55f * (float)v->v[RO_SOB_ESP] * (1.0f / (float)ROSTO_MAX);
    for (k = 0; k < sizeof partes / sizeof partes[0] && n < ROSTO_NB; k++) {
        const Parte *p = &partes[k];
        float f = (float)v->v[p->aj] * (1.0f / (float)ROSTO_MAX), y = p->y == Y_OLHO ? m->ey : p->y == Y_BOCA ? m->by : p->y == Y_NARIZ ? m->ny : m->qy;
        float z = p->y == Y_OLHO ? m->ez : p->y == Y_BOCA ? m->bz : p->y == Y_NARIZ ? m->nz : m->qz;
        RostoB *b = &r->b[n];
        if (!v->v[p->aj]) continue;
        if (f < 0.0f && p->menos > 0.0f) f *= p->menos;
        n++;
        b->olho = p->olho;
        if (p->olho) { memcpy(b->c, r->oc, sizeof b->c); b->ir[0] = 1.0f / 0.034f; b->ir[1] = 1.0f / 0.034f; b->ir[2] = 1.0f / 0.056f; b->ifora = 1.0f / 0.052f; b->idesce = 1.0f / 0.046f; b->q0 = 0.21f; }
        else {
            b->c[0] = p->c[0] * 0.001f; b->c[1] = y + p->c[1] * 0.001f; b->c[2] = z + p->c[2] * 0.001f;
            for (i = 0; i < 3; i++) b->ir[i] = 1000.0f / p->r[i];
            b->ifora = b->ir[0]; b->idesce = b->ir[1]; b->q0 = p->q0;
        }
        for (i = 0; i < 3; i++) { b->d[i] = p->d[i] * 0.001f * f; b->s[i] = p->s[i] * f; }
        b->g = p->g * f;
    }
    r->n = n; r->muda = n > 0 || r->grossa != 1.0f;
    /* o que mudou em relacao a antes, para cada tipo de malha */
    memcpy(r->ver, a.ver, sizeof r->ver);
    conta++;
    if (a.sexo != sexo || a.n != n || a.grossa != r->grossa || memcmp(a.b, r->b, sizeof r->b)) r->ver[ROSTO_PELE] = conta;
    r->ver[ROSTO_BARBA] = r->ver[ROSTO_CABELO] = r->ver[ROSTO_PELE];
}

/* w: 1 no miolo, 0 fora; e o quanto ele muda por unidade de q */
static float peso(float q, float q0, float *dw)
{
    float s;
    if (q >= 1.0f) { *dw = 0.0f; return 0.0f; }
    if (q <= q0) { *dw = 0.0f; return 1.0f; }
    s = (1.0f - q) / (1.0f - q0);
    *dw = -6.0f * s * (1.0f - s) / (1.0f - q0);
    return s * s * (3.0f - 2.0f * s);
}

/* a cabeca cortada em fatias de altura: em cada uma, so as partes do rosto que passam por ela (a maioria fica de fora) */
#define FATIAS 32
#define FATIA_H 0.0125f
static unsigned char fatia_b[FATIAS][ROSTO_NB], fatia_n[FATIAS];
static float fatia_base;

static void ponto(const Rosto *r, const float *p, const float *n, float *op, float *on, const unsigned char *quais, int nq);
void rosto_ponto(const Rosto *r, const float *p, const float *n, float *op, float *on) { ponto(r, p, n, op, on, 0, r->n); }

void rosto_pontos(const Rosto *r, const float *p, const signed char *n, int q, float (*op)[3], float (*on)[3])
{
    int i, k;
    fatia_base = r->oc[1] - 0.20f;                             /* 20 cm para baixo e para cima dos olhos */
    for (i = 0; i < FATIAS; i++) {
        float y0 = i ? fatia_base + (float)i * FATIA_H : -9.0f, y1 = i < FATIAS - 1 ? fatia_base + (float)(i + 1) * FATIA_H : 9.0f;
        fatia_n[i] = 0;
        for (k = 0; k < r->n; k++) {
            if (r->b[k].c[1] + 1.0f / r->b[k].ir[1] > y0 && r->b[k].c[1] - 1.0f / r->b[k].idesce < y1) fatia_b[i][fatia_n[i]++] = (unsigned char)k;
        }
    }
    for (i = 0; i < q; i++, p += 3, n += 3) {
        float m[3];
        k = (int)((p[1] - fatia_base) * (1.0f / FATIA_H));
        k = k < 0 ? 0 : k > FATIAS - 1 ? FATIAS - 1 : k;
        m[0] = (float)n[0]; m[1] = (float)n[1]; m[2] = (float)n[2];
        ponto(r, p, m, op[i], on[i], fatia_b[k], fatia_n[k]);
    }
}

static void ponto(const Rosto *r, const float *p, const float *n, float *op, float *on, const unsigned char *quais, int nq)
{
    float sx = p[0] < 0.0f ? -1.0f : 1.0f, x = p[0] * sx, y = p[1], z = p[2], nx = n[0] * sx, ny = n[1], nz = n[2];
    float ux = 0, uy = 0, uz = 0, om = 1.0f, l, a[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };      /* deslocamento; 1 = longe dos olhos; quanto o lugar novo muda com o velho */
    float ox, oy, oz, oq, ogx = 0, ogy = 0, ogz = 0;
    int i;
    ox = (x - r->oc[0]) * r->oir[0]; oy = (y - r->oc[1]) * r->oir[1]; oz = (z - r->oc[2]) * r->oir[2];
    oq = ox * ox + oy * oy + oz * oz;
    if (oq < 1.0f) {
        float dw;
        om = 1.0f - peso(oq, 0.40f, &dw);
        ogx = -dw * 2.0f * ox * r->oir[0]; ogy = -dw * 2.0f * oy * r->oir[1]; ogz = -dw * 2.0f * oz * r->oir[2];
    }
    for (i = 0; i < nq; i++) {
        const RostoB *b = &r->b[quais ? quais[i] : i];
        float dx, dy = y - b->c[1], dz, ix, iy = dy < 0.0f ? b->idesce : b->ir[1], ax, ay = dy * iy, az, q, w, dw, vx, vy, vz, gx, gy, gz;
        if (ay >= 1.0f || ay <= -1.0f) continue;                 /* a maioria sai aqui: a parte fica em outra altura do rosto */
        dx = x - b->c[0]; dz = z - b->c[2]; ix = dx > 0.0f ? b->ifora : b->ir[0]; ax = dx * ix; az = dz * b->ir[2];
        q = ax * ax + ay * ay + az * az;
        if (q >= 1.0f || (!b->olho && om <= 0.0f)) continue;
        w = peso(q, b->q0, &dw);
        gx = dw * 2.0f * ax * ix; gy = dw * 2.0f * ay * iy; gz = dw * 2.0f * az * b->ir[2];
        if (!b->olho) { gx = gx * om + ogx * w; gy = gy * om + ogy * w; gz = gz * om + ogz * w; w *= om; }
        vx = b->d[0] + b->s[0] * dx - b->g * dy; vy = b->d[1] + b->s[1] * dy + b->g * dx; vz = b->d[2] + b->s[2] * dz;
        ux += vx * w; uy += vy * w; uz += vz * w;
        a[0] += vx * gx + w * b->s[0]; a[1] += vx * gy - w * b->g;    a[2] += vx * gz;
        a[3] += vy * gx + w * b->g;    a[4] += vy * gy + w * b->s[1]; a[5] += vy * gz;
        a[6] += vz * gx;               a[7] += vz * gy;               a[8] += vz * gz + w * b->s[2];
    }
    op[0] = p[0] + ux * sx; op[1] = y + uy; op[2] = z + uz;
    ox = (a[4] * a[8] - a[5] * a[7]) * nx + (a[5] * a[6] - a[3] * a[8]) * ny + (a[3] * a[7] - a[4] * a[6]) * nz;      /* a normal vai com os cofatores */
    oy = (a[7] * a[2] - a[8] * a[1]) * nx + (a[8] * a[0] - a[6] * a[2]) * ny + (a[6] * a[1] - a[7] * a[0]) * nz;
    oz = (a[1] * a[5] - a[2] * a[4]) * nx + (a[2] * a[3] - a[0] * a[5]) * ny + (a[0] * a[4] - a[1] * a[3]) * nz;
    l = ox * ox + oy * oy + oz * oz;
    l = l > 1e-8f ? sqrtf((nx * nx + ny * ny + nz * nz) / l) : 1.0f;
    on[0] = ox * sx * l; on[1] = oy * l; on[2] = oz * l;
}

void rosto_plano(int sexo, const float *p, float *s, float *t)
{
    const Marcos *m = &marcos[sexo != 0];
    *s = atan2f(p[0], p[2] + 0.005f) * 0.085f;                    /* as mesmas contas de tools/build_marcas.py */
    *t = (p[1] - m->by) / (m->ey - m->by);
}

/* na ordem de RO_*: rosto (8), olhos (4), sobrancelhas (3), nariz (5), boca (4), orelhas (2) */
const RostoPronto rosto_pronto[2][N_PRONTO] = { {
    { "NATURAL",   { 0 }, 0 },
    { "GUERREIRO", {  1, 1,-2, 3, 1, 1, 3, 3,  -2, 0, 0, 0,  -2, 2, 1,   2, 1, 1, 4,-2,   2,-2, 0,-1,   1, 0 }, 0 },
    { "JOVEM",     { -2, 0, 1,-2,-2, 0,-2,-2,   2, 0, 0, 1,   1,-2,-1,  -1,-2,-1,-2, 2,  -1, 2, 0, 2,   0, 0 }, 0 },
    { "ROBUSTO",   {  4, 1, 4, 2,-1,-1, 3, 0,  -2, 1, 0, 0,   1, 1,-1,   4,-1, 1,-1, 1,   1, 1, 1, 2,   1, 0 }, 0 },
    { "NOBRE",     { -1, 2,-2, 1, 2, 2, 0, 0,   0,-1, 1, 2,   2,-1, 2,  -2, 2, 2, 2, 0,   0,-1, 0, 0,  -1, 0 }, 0 },
    { "ANDARILHO", { -3, 3,-3, 0, 1, 1,-1, 1,  -1, 0, 0,-1,  -1, 1, 0,  -1, 2, 2, 1, 0,   0,-1, 0,-1,   1, 0 }, 1 },
    { "BRUTO",     {  3, 2, 0, 4, 3, 3, 4, 5,  -3,-1,-1,-1,  -4, 4, 3,   4, 1,-1,-2,-1,   3, 0,-1,-3,   2, 0 }, 0 },
    { "ANCIÃO",    { -2, 3,-4,-1, 2, 2,-1, 2,  -1,-1,-1,-2,  -1, 3,-2,   1, 3, 2, 3,-3,   1,-3,-1,-2,   3, 0 }, 2 },
    { "ELFO",      { -3, 3,-2,-2, 2, 0,-4,-2,   2, 1, 1, 4,   2,-3, 3,  -3, 1, 0, 0, 1,  -1, 0, 0, 1,   1, 5 }, 0 },
}, {
    { "NATURAL",   { 0 }, 0 },
    { "SERENA",    { -1, 1, 0,-2,-1, 0,-2,-1,   1, 0, 0, 1,   1,-1, 0,  -2,-2,-2,-1, 1,  -1, 1, 0, 0,  -1, 0 }, 0 },
    { "GUERREIRA", {  1, 2,-2, 2, 0, 1, 1, 1,   0, 0, 0, 1,  -1, 1, 2,   0,-1, 0, 2,-1,   1, 0, 0,-2,   0, 0 }, 0 },
    { "DELICADA",  { -2, 0, 1,-3,-3, 0,-3,-2,   3, 1, 0, 0,   2,-2,-1,  -2,-3,-2,-3, 2,  -3, 1, 0, 1,  -2, 0 }, 0 },
    { "REDONDA",   {  3, 0, 3, 1,-2, 0, 2,-1,   0, 1, 0, 0,   1, 0,-1,   2,-2,-1,-1, 1,  -1, 1, 0, 1,   0, 0 }, 0 },
    { "NOBRE",     { -2, 3,-2,-1, 1, 1,-2, 0,   0, 0, 1, 3,   3,-2, 2,  -2, 1, 1, 2, 0,  -1, 0, 0,-1,  -1, 0 }, 0 },
    { "FORTE",     {  2, 2,-1, 3, 1, 2, 3, 2,  -1, 1, 0, 0,  -1, 2, 0,   2, 0, 1,-1, 0,   2, 0, 0,-2,   1, 0 }, 0 },
    { "ANCIÃ",     {  0, 2,-3,-1, 2, 2,-2, 1,  -2,-1,-1,-2,   0,-1,-2,   1, 3, 2, 3,-3,   0,-4,-1,-4,   3, 0 }, 2 },
    { "ELFA",      { -3, 3,-2,-3, 0, 0,-4,-2,   2, 1, 1, 4,   3,-3, 3,  -3,-1,-1, 0, 1,  -2, 0, 0, 0,   0, 5 }, 0 },
} };
