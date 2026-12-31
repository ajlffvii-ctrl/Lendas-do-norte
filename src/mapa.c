/* Lendas do Norte - o desenho do mundo (ver mapa.h) */
#include "mathx.h"
#include "mapa.h"

#define ORG   (-1536.0f)
#define N16   257
#define N8    161
#define ORG8  (-128.0f)
#define NM    129

/* caixa de cada grupo de trechos de uma linha, para pular depressa os que estao longe */
#define GRUPO 8
#define MAX_GRUPOS 110
#define MAX_LINHAS 16
static struct { float x0, z0, x1, z1; } gcx[MAX_GRUPOS];
static short lin_g0[MAX_LINHAS + 1];
static struct { float x0, z0, x1, z1; } lcx[MAX_LINHAS];

void mapa_init(void)
{
    int l, i, k, g = 0;
    for (l = 0; l < mapa_nlinhas && l < MAX_LINHAS; l++) {
        const MapaLinha *m = &mapa_linhas[l];
        lin_g0[l] = (short)g;
        lcx[l].x0 = lcx[l].z0 = 1e9f; lcx[l].x1 = lcx[l].z1 = -1e9f;
        for (i = 0; i + 1 < m->n && g < MAX_GRUPOS; i += GRUPO, g++) {
            gcx[g].x0 = gcx[g].z0 = 1e9f; gcx[g].x1 = gcx[g].z1 = -1e9f;
            for (k = i; k <= i + GRUPO && k < m->n; k++) {
                const float *p = mapa_pts[m->p0 + k];
                gcx[g].x0 = fminf(gcx[g].x0, p[0]); gcx[g].x1 = fmaxf(gcx[g].x1, p[0]);
                gcx[g].z0 = fminf(gcx[g].z0, p[1]); gcx[g].z1 = fmaxf(gcx[g].z1, p[1]);
            }
            lcx[l].x0 = fminf(lcx[l].x0, gcx[g].x0); lcx[l].x1 = fmaxf(lcx[l].x1, gcx[g].x1);
            lcx[l].z0 = fminf(lcx[l].z0, gcx[g].z0); lcx[l].z1 = fmaxf(lcx[l].z1, gcx[g].z1);
        }
    }
    lin_g0[l] = (short)g;
}

/* distancia ao quadrado do ponto a uma caixa */
static float cx_d2(float x, float z, float x0, float z0, float x1, float z1)
{
    float dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0.0f, dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0.0f;
    return dx * dx + dz * dz;
}

/* trecho da linha l mais perto do ponto, a menos de lim: distancia com sinal (+ a esquerda de quem anda) e o 3o valor da linha ali */
static int linha_perto(int l, float x, float z, float lim, float *sd, float *val)
{
    const MapaLinha *m = &mapa_linhas[l];
    float b2 = lim * lim, lado = 0.0f, v = 0.0f;
    int g, i, achou = 0;
    if (cx_d2(x, z, lcx[l].x0, lcx[l].z0, lcx[l].x1, lcx[l].z1) >= b2) return 0;
    for (g = lin_g0[l]; g < lin_g0[l + 1]; g++) {
        int i0 = (g - lin_g0[l]) * GRUPO, i1 = i0 + GRUPO < m->n - 1 ? i0 + GRUPO : m->n - 1;
        if (cx_d2(x, z, gcx[g].x0, gcx[g].z0, gcx[g].x1, gcx[g].z1) >= b2) continue;
        for (i = i0; i < i1; i++) {
            const float *p = mapa_pts[m->p0 + i], *q = p + 3;
            float dx = q[0] - p[0], dz = q[1] - p[1], ex = x - p[0], ez = z - p[1], t, d2, c = ex * dz - ez * dx;
            t = clampf((ex * dx + ez * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
            ex -= dx * t; ez -= dz * t;
            d2 = ex * ex + ez * ez;
            if (d2 < b2) { b2 = d2; lado = c; v = p[2] + (q[2] - p[2]) * t; achou = 1; }
        }
    }
    if (!achou) return 0;
    *sd = lado >= 0.0f ? sqrtf(b2) : -sqrtf(b2);
    *val = v;
    return 1;
}

/* a grade pronta, em curva suave (Catmull-Rom) */
static float grade(const unsigned short *g, int n, float u, float v)
{
    float a[4], b[4], s = 0.0f, t;
    int i, j, k, q;
    u = clampf(u, 1.0f, (float)n - 2.001f); v = clampf(v, 1.0f, (float)n - 2.001f);
    i = (int)u; j = (int)v;
    t = u - (float)i;
    a[0] = t * (t * (2.0f - t) - 1.0f) * 0.5f; a[1] = (t * t * (3.0f * t - 5.0f) + 2.0f) * 0.5f; a[2] = t * (t * (4.0f - 3.0f * t) + 1.0f) * 0.5f; a[3] = t * t * (t - 1.0f) * 0.5f;
    t = v - (float)j;
    b[0] = t * (t * (2.0f - t) - 1.0f) * 0.5f; b[1] = (t * t * (3.0f * t - 5.0f) + 2.0f) * 0.5f; b[2] = t * (t * (4.0f - 3.0f * t) + 1.0f) * 0.5f; b[3] = t * t * (t - 1.0f) * 0.5f;
    g += (i - 1) * n + j - 1;
    for (k = 0; k < 4; k++, g += n) {
        float r = 0.0f;
        for (q = 0; q < 4; q++) r += b[q] * (float)g[q];
        s += a[k] * r;
    }
    return s * (1.0f / 64.0f) - 16.0f;
}

float mapa_grade(const unsigned char *g, float x, float z)
{
    float u = clampf((x - ORG) * (1.0f / 32.0f), 0.0f, (float)NM - 1.001f), v = clampf((z - ORG) * (1.0f / 32.0f), 0.0f, (float)NM - 1.001f);
    int i = (int)u, j = (int)v;
    float a = u - (float)i, b = v - (float)j;
    g += i * NM + j;
    return (((float)g[0] * (1.0f - b) + (float)g[1] * b) * (1.0f - a) + ((float)g[NM] * (1.0f - b) + (float)g[NM + 1] * b) * a) * (1.0f / 255.0f);
}

/* corte da falesia: pe de pedras soltas, parede e a terra alta */
static float perfil(float sd, float H, float alcance)
{
    float w = 1.3f + 0.10f * H, t;
    if (sd <= -0.8f * H) return 0.0f;
    if (sd < 0.0f) { t = 1.0f + sd / (0.8f * H); return 0.20f * H * t * t; }
    if (sd < w) return H * (0.20f + 0.76f * sd / w);
    t = H * (0.96f + 0.04f * fminf((sd - w) * 0.2f, 1.0f));
    if (alcance > 0.0f) t *= 1.0f - smooth(w + 8.0f, alcance, sd);
    return t;
}

float mapa_relevo(float x, float z)
{
    float h = grade(mapa_h16, N16, (x - ORG) * (1.0f / 16.0f), (z - ORG) * (1.0f / 16.0f)), e, m, dx, dz, r2;
    int l, torto = 0;
    float xw = x, zw = z;
    e = fminf(fminf(x - ORG8, z - ORG8), fminf(ORG8 + 8.0f * (N8 - 1) - x, ORG8 + 8.0f * (N8 - 1) - z));
    if (e > 8.0f) {
        float k = smooth(8.0f, 72.0f, e), h8 = grade(mapa_h8, N8, (x - ORG8) * 0.125f, (z - ORG8) * 0.125f);
        h += (h8 - h) * k;
    }
    /* o miudo que a grade nao tem: calombos no campo, cristas e blocos na serra */
    m = smooth(13.0f, 42.0f, h);
    if (h > 1.0f) {
        h += (mapa_vnoise(x * 0.083f + 3.0f, z * 0.083f) - 0.5f) * 0.55f + (mapa_vnoise(x * 0.27f, z * 0.27f + 7.0f) - 0.5f) * 0.15f;
        if (m > 0.0f) {
            float a = fabsf(mapa_vnoise(x * 0.052f + 9.0f, z * 0.052f + 4.0f) - 0.5f) * 2.0f, b = fabsf(mapa_vnoise(x * 0.13f, z * 0.13f + 31.0f) - 0.5f) * 2.0f;
            h += m * ((0.45f - a) * 5.0f + (0.45f - b) * 2.2f);
        }
    }
    for (l = 1; l < mapa_nlinhas; l++) {
        const MapaLinha *q = &mapa_linhas[l];
        float lim = q->fechada ? 40.0f : q->alcance + 8.0f, sd, H;
        if (cx_d2(x, z, lcx[l].x0, lcx[l].z0, lcx[l].x1, lcx[l].z1) >= lim * lim) continue;
        if (!torto) {          /* beiras recortadas, e sulcos e colunas em pe a cada poucos metros */
            xw += (mapa_vnoise(x * 0.062f, z * 0.062f + 50.0f) - 0.5f) * 9.0f + (mapa_vnoise(x * 0.19f + 5.0f, z * 0.19f) - 0.5f) * 6.5f;
            zw += (mapa_vnoise(x * 0.062f + 80.0f, z * 0.062f) - 0.5f) * 9.0f + (mapa_vnoise(x * 0.19f, z * 0.19f + 9.0f) - 0.5f) * 6.5f;
            torto = 1;
        }
        if (q->fechada) {
            /* dentro da mesa e longe da beira: o topo; a caixa ja diz que esta perto dela */
            if (linha_perto(l, xw, zw, 200.0f, &sd, &H)) h += perfil(sd, H, 0.0f);
        } else if (linha_perto(l, xw, zw, lim, &sd, &H) && H > 0.2f) h += perfil(sd, H, q->alcance);
    }
    /* o morro do castelo: patio plano, um paredao de pedra logo abaixo das muralhas, a encosta verde e, pelo leste, a subida mansa */
    dx = x - CAST_X; dz = z - CAST_Z; r2 = dx * dx + dz * dz;
    if (r2 < 104.0f * 104.0f) {
        float r = sqrtf(r2), le = smooth(0.25f, 0.9f, dx / (r + 1e-4f)), t, k, a, q, n1 = mapa_vnoise(x * 0.075f, z * 0.075f + 13.0f), n2 = mapa_vnoise(x * 0.19f + 4.0f, z * 0.19f);
        t = clampf((r - (CAST_R + 2.0f)) / 72.0f, 0.0f, 1.0f);
        k = powf(1.0f - t, 1.4f);
        q = r - (CAST_R + 2.5f) + ((n1 - 0.5f) * 7.0f + (n2 - 0.5f) * 4.0f) * smooth(CAST_R, CAST_R + 6.0f, r);      /* a beira do paredao vai e volta */
        a = q <= 0.0f ? CAST_Y : CAST_Y - (9.0f + 5.0f * n1) * smooth(0.0f, 4.6f, q);
        if (q > 0.0f) a = lerpf(a, h, smooth(4.0f, 33.0f, q)) + (n2 - 0.5f) * 1.6f * smooth(3.0f, 7.0f, q) * smooth(30.0f, 20.0f, q);
        h = r >= 100.0f ? h : lerpf(a, h + (CAST_Y - h) * k, le);
    }
    return h;
}

float mapa_rio(float x, float z, float *w)
{
    float sd;
    if (!linha_perto(0, x, z, 40.0f, &sd, w)) { *w = 0.0f; return 99.0f; }
    *w *= 0.80f + 0.40f * mapa_vnoise(x * 0.09f, z * 0.09f + 21.0f);             /* ora mais larga, ora mais estreita */
    return fabsf(sd);
}

float mapa_rio_corta(float x, float z, float h, float agua)
{
    float w, d = mapa_rio(x, z, &w), b, t;
    if (d > w + 9.0f) return h;
    if (d < w) {
        b = agua - 0.12f - 0.80f * (1.0f - d * d / (w * w)) + (mapa_vnoise(x * 0.31f, z * 0.31f) - 0.5f) * 0.34f;
        return h < b ? h : b;
    }
    t = (d - w) / (2.0f + 3.4f * mapa_vnoise(x * 0.045f + 7.0f, z * 0.045f));     /* barranco ou margem mansa */
    if (t >= 1.0f) return h;
    b = agua - 0.12f;
    b += (h - b) * smooth(0.0f, 1.0f, t);
    return h < b ? h : b;
}

int mapa_tem_agua(float x0, float z0, float x1, float z1)
{
    int g;
    if (z1 > 846.0f) return 1;                                                       /* o mar */
    if (x0 < 556.0f && x1 > 512.0f && z0 < 562.0f && z1 > 518.0f) return 1;           /* o lago */
    if (lcx[0].x0 - 9.0f > x1 || lcx[0].x1 + 9.0f < x0 || lcx[0].z0 - 9.0f > z1 || lcx[0].z1 + 9.0f < z0) return 0;
    for (g = lin_g0[0]; g < lin_g0[1]; g++)
        if (gcx[g].x0 - 9.0f <= x1 && gcx[g].x1 + 9.0f >= x0 && gcx[g].z0 - 9.0f <= z1 && gcx[g].z1 + 9.0f >= z0) return 1;
    return 0;
}

int mapa_falesia_perto(float x0, float z0, float x1, float z1)
{
    int l, g;
    for (l = 0; l < mapa_nlinhas; l++) {
        if (lcx[l].x0 > x1 || lcx[l].x1 < x0 || lcx[l].z0 > z1 || lcx[l].z1 < z0) continue;
        for (g = lin_g0[l]; g < lin_g0[l + 1]; g++)
            if (gcx[g].x0 <= x1 && gcx[g].x1 >= x0 && gcx[g].z0 <= z1 && gcx[g].z1 >= z0) return 1;
    }
    return x0 < CAST_X + 60.0f && x1 > CAST_X - 50.0f && z0 < CAST_Z + 50.0f && z1 > CAST_Z - 50.0f;
}
