/* Lendas do Norte - vertice compacto do cenario (18 bytes em vez de 64)
   Cada lote e um fluxo VIF pronto: cabecalho e tags em qwords, depois as posicoes (3 x 16 bits), a luz somada (3 x 8 bits, e no quarto
   byte quanto recebe dos lampioes), a cor (4 x 8) e u v (2 x 16, em 1/4096). O VIF espalha cada lista nos 4 qwords do vertice
   (STCYCL 1/4) e o microprograma converte. O mesmo codigo serve ao simulador do PC, que assim ve o mesmo arredondamento */
#ifndef VU1_COMP_H
#define VU1_COMP_H

#include <math.h>

#define COMP_HQ   7                                    /* qwords antes dos vertices: cabecalho, 5 de tags, origem e escala */
#define COMP_P(n) (8 + 16 * COMP_HQ + 8)               /* onde comeca cada lista num lote de n vertices (bytes) */
#define COMP_L(n) (COMP_P(n) + ((6 * (n) + 3) & ~3) + 4)
#define COMP_C(n) (COMP_L(n) + 4 * (n) + 4)
#define COMP_T(n) (COMP_C(n) + 4 * (n) + 4)
#define COMP_F(n) (COMP_T(n) + 4 * (n))                /* FLUSH e MSCAL */
#define COMP_QW(n) ((COMP_F(n) + 8 + 15) / 16)

static inline int comp_i16(float v)
{
    int i = (int)(v + 65536.5f) - 65536;                 /* arredonda sem chamar floorf */
    return i < -32768 ? -32768 : i > 32767 ? 32767 : i;
}
static inline int comp_u8(float v) { int i = (int)(v + 0.5f); return i < 0 ? 0 : i > 255 ? 255 : i; }

/* luz de lampiao em 1 byte: 0 nada, 1 a 127 recebida (0 a 255), 128 a 191 vidro (0 a -255), 192 a 255 brasa (-1000 - x) */
static inline unsigned char comp_lamp(float l)
{
    if (l > 0.0f) { int i = (int)(l * (127.0f / 255.0f) + 0.5f); return (unsigned char)(i > 127 ? 127 : i); }
    if (l < -999.0f) { int i = (int)(-(l + 1000.0f) * (63.0f / 255.0f) + 0.5f); return (unsigned char)(192 + (i > 63 ? 63 : i)); }
    if (l < 0.0f) { int i = (int)(-l * (63.0f / 255.0f) + 0.5f); return (unsigned char)(128 + (i > 63 ? 63 : i)); }
    return 0;
}
static inline float comp_unlamp(unsigned char b)
{
    return b < 128 ? (float)b * (255.0f / 127.0f) : b < 192 ? -(float)(b - 128) * (255.0f / 63.0f) : -1000.0f - (float)(b - 192) * (255.0f / 63.0f);
}

/* v: 16 floats como no lote comum (posicao, luz somada + lampiao, cor + alfa, u v); org e inv: origem e 1/escala da malha */
static inline void comp_put(unsigned char *blk, int n, int i, const float *v, const float *org, float inv)
{
    short *p = (short *)(blk + COMP_P(n)) + i * 3, *t = (short *)(blk + COMP_T(n)) + i * 2;
    unsigned char *l = blk + COMP_L(n) + i * 4, *c = blk + COMP_C(n) + i * 4;
    int k;
    for (k = 0; k < 3; k++) {
        p[k] = (short)comp_i16((v[k] - org[k]) * inv);
        l[k] = (unsigned char)comp_u8(v[4 + k]);
        c[k] = (unsigned char)comp_u8(v[8 + k]);
    }
    l[3] = comp_lamp(v[7]);
    c[3] = 128;
    t[0] = (short)comp_i16(v[12] * 4096.0f); t[1] = (short)comp_i16(v[13] * 4096.0f);
}
static inline void comp_get(const unsigned char *blk, int n, int i, float *v, const float *org, float esc)
{
    const short *p = (const short *)(blk + COMP_P(n)) + i * 3, *t = (const short *)(blk + COMP_T(n)) + i * 2;
    const unsigned char *l = blk + COMP_L(n) + i * 4, *c = blk + COMP_C(n) + i * 4;
    int k;
    for (k = 0; k < 3; k++) {
        v[k] = org[k] + (float)p[k] * esc;
        v[4 + k] = (float)l[k];
        v[8 + k] = (float)c[k];
    }
    v[3] = 1.0f; v[7] = comp_unlamp(l[3]); v[11] = 128.0f;
    v[12] = (float)t[0] * (1.0f / 4096.0f); v[13] = (float)t[1] * (1.0f / 4096.0f); v[14] = 1.0f; v[15] = 0.0f;
}

/* peso (0 a 1) do fogo L (x, y, z, raio) nos nv vertices de uma face de 16 floats por vertice (quadrilatero guardado 1 0 2 3): queda suave e
   meia-Lambert com a normal da face, que no chao da para cima. 0 = nao chega em nenhum */
static inline int luz_face(const float *v, int nv, const float *L, float *w)
{
    const float *a0 = nv == 4 ? v + 16 : v, *a1 = nv == 4 ? v + 32 : v + 16, *b0 = v, *b1 = nv == 4 ? v + 48 : v + 32;
    float nx = 0.0f, ny = 0.0f, nz = 0.0f, r2 = L[3] * L[3];
    int j, algum = 0;
    for (j = 0; j < nv; j++) {
        const float *q = v + j * 16;
        float ex = L[0] - q[0], ey = L[1] - q[1], ez = L[2] - q[2], d2 = ex * ex + ey * ey + ez * ez, d;
        w[j] = 0.0f;
        if (d2 >= r2) continue;
        if (!algum) {
            float ax = a1[0] - a0[0], ay = a1[1] - a0[1], az = a1[2] - a0[2], bx = b1[0] - b0[0], by = b1[1] - b0[1], bz = b1[2] - b0[2], nl;
            nx = ay * bz - az * by; ny = az * bx - ax * bz; nz = ax * by - ay * bx;
            nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl < 1e-8f) return 0;
            nl = 1.0f / nl; nx *= nl; ny *= nl; nz *= nl;
            algum = 1;
        }
        d = sqrtf(d2);
        w[j] = 1.0f - d / L[3]; w[j] *= w[j] * (d > 1e-4f ? 0.5f + 0.5f * (nx * ex + ny * ey + nz * ez) / d : 1.0f);
    }
    return algum;
}

/* ---------- vertice de personagem: 24 bytes (20 sem u v) em vez de 64 ----------
   Posicao (3 x 16 bits, ate CSK_ESC metros da origem do modelo) e peso do osso 0 (16 bits); normal (3 x 8) e luz ambiente (8 bits, em 1/16);
   cor (4 x 8); u v (2 x 16, em 1/32768) e os dois ossos (2 x 16, o endereco da matriz na VU1). As matrizes dos ossos vao com o giro
   multiplicado por CSK_ESC (vu1_begin_char), entao o microprograma so converte inteiro em float; o cabecalho do lote leva CSK_LUZ, que
   desfaz a escala da normal na conta da luz */
#define CSK_ESC 2.0f
#define CSK_OSSO(b) (9 + 4 * (b))                      /* endereco da matriz do osso b na VU1 (CONST_QW em vu1.c) */
#define CSK_LUZ (16.0f / 127.0f / CSK_ESC)
enum { CSK_ROUPA = 7, CSK_COR = 8, CSK_METAL = 9 };    /* tipo do lote: com a textura dela, so a cor, com o reflexo */
#define CSK_HQ(t) ((t) == CSK_ROUPA ? 6 : (t) == CSK_COR ? 2 : 7)      /* qwords antes dos vertices */
#define CSK_P(t)    (8 + 16 * CSK_HQ(t) + 8)
#define CSK_N(t, n) (CSK_P(t) + 8 * (n) + 4)
#define CSK_C(t, n) (CSK_N(t, n) + 4 * (n) + 4)
#define CSK_T(t, n) (CSK_C(t, n) + 4 * (n) + 4)
#define CSK_F(t, n) (CSK_T(t, n) + ((t) == CSK_ROUPA ? 8 : 4) * (n))   /* FLUSH e MSCAL */
#define CSK_QW(t, n) ((CSK_F(t, n) + 8 + 15) / 16)

static inline int comp_s8(float v) { int i = (int)(v + 256.5f) - 256; return i < -127 ? -127 : i > 127 ? 127 : i; }

/* v: posicao, peso, normal, ambiente e cor (11 floats, em metros e 0..255); b0, b1: enderecos das matrizes */
static inline void csk_put(unsigned char *blk, int tipo, int n, int i, const float *v, float tu, float tv, int b0, int b1)
{
    short *p = (short *)(blk + CSK_P(tipo)) + i * 4;
    signed char *m = (signed char *)blk + CSK_N(tipo, n) + i * 4;
    unsigned char *c = blk + CSK_C(tipo, n) + i * 4;
    unsigned short *t = (unsigned short *)(blk + CSK_T(tipo, n)) + i * (tipo == CSK_ROUPA ? 4 : 2);
    int k;
    for (k = 0; k < 3; k++) {
        p[k] = (short)comp_i16(v[k] * (32768.0f / CSK_ESC));
        m[k] = (signed char)comp_s8(v[4 + k] * 127.0f);
        c[k] = (unsigned char)comp_u8(v[8 + k]);
    }
    p[3] = (short)comp_i16(v[3] * 32768.0f);
    m[3] = (signed char)comp_s8(v[7] * 16.0f);
    c[3] = 128;
    if (tipo == CSK_ROUPA) {
        int a = (int)(tu * 32768.0f + 0.5f), b = (int)(tv * 32768.0f + 0.5f);
        t[0] = (unsigned short)(a < 0 ? 0 : a > 65535 ? 65535 : a); t[1] = (unsigned short)(b < 0 ? 0 : b > 65535 ? 65535 : b);
        t += 2;
    }
    t[0] = (unsigned short)b0; t[1] = (unsigned short)b1;
}
/* vertice de personagem ja no formato da VU1: posicao e peso, normal e luz ambiente, cor, u v, ossos */
typedef union { struct { short p[4]; signed char n[4]; unsigned char c[4]; unsigned short t[4]; } e; unsigned int w[6]; } PkV;
/* poe os vertices empacotados a, b, c a partir do lugar i de um lote de n */
static inline void csk_poe(unsigned char *blk, int tipo, int n, int i, const PkV *a, const PkV *b, const PkV *c)
{
    unsigned int *P = (unsigned int *)(blk + CSK_P(tipo)) + i * 2, *N = (unsigned int *)(blk + CSK_N(tipo, n)) + i;
    unsigned int *C = (unsigned int *)(blk + CSK_C(tipo, n)) + i, *T = (unsigned int *)(blk + CSK_T(tipo, n));
    P[0] = a->w[0]; P[1] = a->w[1]; P[2] = b->w[0]; P[3] = b->w[1]; P[4] = c->w[0]; P[5] = c->w[1];
    N[0] = a->w[2]; N[1] = b->w[2]; N[2] = c->w[2];
    C[0] = a->w[3]; C[1] = b->w[3]; C[2] = c->w[3];
    if (tipo == CSK_ROUPA) { T += i * 2; T[0] = a->w[4]; T[1] = a->w[5]; T[2] = b->w[4]; T[3] = b->w[5]; T[4] = c->w[4]; T[5] = c->w[5]; }
    else { T += i; T[0] = a->w[5]; T[1] = b->w[5]; T[2] = c->w[5]; }
}
static inline void csk_get(const unsigned char *blk, int tipo, int n, int i, float *v, float *tu, float *tv, int *b0, int *b1)
{
    const short *p = (const short *)(blk + CSK_P(tipo)) + i * 4;
    const signed char *m = (const signed char *)blk + CSK_N(tipo, n) + i * 4;
    const unsigned char *c = blk + CSK_C(tipo, n) + i * 4;
    const unsigned short *t = (const unsigned short *)(blk + CSK_T(tipo, n)) + i * (tipo == CSK_ROUPA ? 4 : 2);
    int k;
    for (k = 0; k < 3; k++) {
        v[k] = (float)p[k] * (CSK_ESC / 32768.0f);
        v[4 + k] = (float)m[k] * (1.0f / 127.0f);
        v[8 + k] = (float)c[k];
    }
    v[3] = (float)p[3] * (1.0f / 32768.0f); v[7] = (float)m[3] * (1.0f / 16.0f); v[11] = 128.0f;
    *tu = *tv = 0.0f;
    if (tipo == CSK_ROUPA) { *tu = (float)t[0] * (1.0f / 32768.0f); *tv = (float)t[1] * (1.0f / 32768.0f); t += 2; }
    *b0 = t[0]; *b1 = t[1];
}

#endif
