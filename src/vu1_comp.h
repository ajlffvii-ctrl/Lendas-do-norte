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
    int i = (int)floorf(v + 0.5f);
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

#endif
