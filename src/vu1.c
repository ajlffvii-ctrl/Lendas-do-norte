/* Lendas do Norte - caminho de desenho pela VU1 (somente PS2) */
#include <kernel.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include <tamtypes.h>
#include <dma.h>
#include <packet2.h>
#include <packet2_utils.h>
#include "vu1.h"
#include "platform.h"
#include "tex.h"

extern u32 VU1Lendas_CodeStart __attribute__((section(".vudata")));
extern u32 VU1Lendas_CodeEnd __attribute__((section(".vudata")));

#define VU_BUF_BASE   272
#define VU_BUF_SIZE   376
#define BATCH_VERTS   60          /* 3 + 6*60 = 363 <= 376 */
#define BATCH_TEX     51          /* com textura: 6 + 4*51 entrada, 5 + 3*51 saida = 368 <= 376 */
#define CONST_QW      9
#define MAX_MESHES    700
#define GUARD         1600.0f
#define ZMAX          16777215.0f

typedef struct {
    packet2_t *chain;      /* cadeia DMA estatica: unpack + mscal por lote, termina em RET */
    float *data;           /* lotes: cabecalho + GIFtag + vertices */
    int nverts;
    int textured;          /* tem lotes com textura (vertices reordenados por textura) */
    int nb;                /* lotes */
    float *sph;            /* por lote: centro (x, y, z) e raio, no espaco do modelo */
    int *bdata;            /* por lote: inicio (qwords em data), qwords, 1o triangulo, triangulos */
    int *order;            /* triangulo na ordem dos lotes -> triangulo original */
} VuMesh;

static VuMesh meshes[MAX_MESHES];
static int nmeshes;
static int ready, enabled;

/* malha em construcao */
static float *build_buf;
static unsigned char *build_tex;
static int build_n, build_max;

/* quadro */
static packet2_t *frame_pks[2], *frame_pk;
#define ARENA_FLOATS ((CONST_QW + 4 * VU1_MAX_BONES) * 4 * 32)
static float arenas[2][ARENA_FLOATS] __attribute__((aligned(64)));
static float *arena = arenas[0];
static int cur_buf, in_flight;
static int arena_qw;
static float consts[CONST_QW * 4] __attribute__((aligned(16)));
static int static_set, frame_tris, kicked, skin_ok;
static float static_view[12];

int vu1_ready(void) { return ready; }
int vu1_active(void) { return ready && enabled; }
void vu1_set_enabled(int on) { enabled = on; }
int vu1_enabled(void) { return enabled; }
int vu1_tri_count(void) { return frame_tris; }
int vu1_mesh_count(void)
{
    int i, n = 0;
    for (i = 0; i < nmeshes; i++) if (meshes[i].data) n++;
    return n;
}
int vu1_fail_count;

/* libera uma malha (equipamento que saiu); a vaga e reaproveitada. Espera a VU1 terminar o que estiver usando. */
void vu1_mesh_free(int mesh)
{
    VuMesh *m;
    if (mesh < 0 || mesh >= nmeshes || !meshes[mesh].data) return;
    vu1_frame_wait();
    m = &meshes[mesh];
    free(m->data); m->data = 0;
    if (m->chain) packet2_free(m->chain);
    m->chain = 0;
    free(m->sph); free(m->bdata); free(m->order);
    m->sph = 0; m->bdata = 0; m->order = 0;
    m->nb = 0; m->nverts = 0;
}

int vu1_init(void)
{
    packet2_t *p;
    u32 size;
    dma_channel_initialize(DMA_CHANNEL_VIF1, NULL, 0);
    dma_channel_fast_waits(DMA_CHANNEL_VIF1);

    size = packet2_utils_get_packet_size_for_program(&VU1Lendas_CodeStart, &VU1Lendas_CodeEnd) + 1;
    p = packet2_create(size, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    packet2_vif_add_micro_program(p, 0, &VU1Lendas_CodeStart, &VU1Lendas_CodeEnd);
    packet2_utils_vu_add_end_tag(p);
    dma_channel_send_packet2(p, DMA_CHANNEL_VIF1, 1);
    dma_channel_wait(DMA_CHANNEL_VIF1, 0);
    packet2_free(p);

    p = packet2_create(4, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);      /* sao 2 qwords; com 1 (como no exemplo do SDK) passava do bloco */
    packet2_utils_vu_add_double_buffer(p, VU_BUF_BASE, VU_BUF_SIZE);
    packet2_utils_vu_add_end_tag(p);
    dma_channel_send_packet2(p, DMA_CHANNEL_VIF1, 1);
    dma_channel_wait(DMA_CHANNEL_VIF1, 0);
    packet2_free(p);

    frame_pks[0] = packet2_create(16000, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    frame_pks[1] = packet2_create(16000, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    frame_pk = frame_pks[0];
    ready = frame_pks[0] != NULL && frame_pks[1] != NULL;
#ifdef LDN_VUOFF
    enabled = 0;
#else
    enabled = ready;           /* desenho pela VU1 ligado por padrao */
#endif
    return ready;
}

/* ---------- malhas ---------- */

int vu1_mesh_begin(int max_verts)
{
    build_max = max_verts;
    build_n = 0;
    build_buf = (float *)malloc((size_t)max_verts * 16 * sizeof(float));
    build_tex = (unsigned char *)malloc((size_t)max_verts);
    if (!build_buf || !build_tex) {
        free(build_buf); free(build_tex); build_buf = 0; build_tex = 0;
        return 0;
    }
    return 1;
}

void vu1_mesh_vertex(float x, float y, float z, float w0,
                     float nx, float ny, float nz, float amb,
                     float r, float g, float b, int bone0, int bone1)
{
    float *v;
    int *iv;
    if (!build_buf || build_n >= build_max) return;
    v = build_buf + build_n * 16;
    iv = (int *)v;
    v[0] = x; v[1] = y; v[2] = z; v[3] = w0;
    v[4] = nx; v[5] = ny; v[6] = nz; v[7] = amb;
    v[8] = r; v[9] = g; v[10] = b; v[11] = 128.0f;     /* alfa do GS (a VU converte junto) */
    iv[12] = CONST_QW + 4 * bone0; iv[13] = CONST_QW + 4 * bone1; iv[14] = 0; iv[15] = 0;
    build_tex[build_n] = 0;
    build_n++;
}

/* vertice de skinning com reflexo (metal): igual ao comum, desenhado com a textura de reflexo tex */
void vu1_mesh_vertex_metal(float x, float y, float z, float w0,
                           float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int tex)
{
    vu1_mesh_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1);
    if (build_buf && build_n > 0 && plat_tex0(tex)) build_tex[build_n - 1] = (unsigned char)(0x80 | tex);
}

/* vertice de skinning com textura propria: 4o qword = (u, v, osso0, osso1); lote do tipo 3.
   So as vagas de roupa (TX_IS_FIT) usam este laco */
void vu1_mesh_vertex_skin_tex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                              float r, float g, float b, int bone0, int bone1, float u, float v, int tex)
{
    float *d;
    int *id;
    if (!build_buf || build_n >= build_max) return;
    vu1_mesh_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1);
    if (!TX_IS_FIT(tex) || !plat_tex0(tex)) return;       /* sem a textura: fica no laco comum */
    d = build_buf + (build_n - 1) * 16;
    id = (int *)d;
    id[14] = id[12]; id[15] = id[13];
    d[12] = u; d[13] = v;
    build_tex[build_n - 1] = (unsigned char)tex;
}

void vu1_mesh_vertex_tex(float x, float y, float z, float r, float g, float b, float u, float v, int tex)
{
    float *d;
    if (!build_buf || build_n >= build_max) return;
    vu1_mesh_vertex(x, y, z, 1.0f, 0, 0, 0, 1.0f, r, g, b, 0, 0);
    d = build_buf + (build_n - 1) * 16;
    build_tex[build_n - 1] = (unsigned char)(plat_tex0(tex) ? tex : 0);
    /* (u, v, 1): a VU faz (u, v, 1) * q = STQ; sem textura na VRAM o vertice fica no laco
       comum, que le os ossos daqui, entao so troca quando tiver textura */
#ifdef LDN_OLDVU
    d[14] = u; d[15] = v;
#else
    if (build_tex[build_n - 1]) { d[12] = u; d[13] = v; d[14] = 1.0f; d[15] = 0.0f; }
#endif
}

static void gif_tag(u64 *t, int nloop)
{
    /* NLOOP, EOP, PRE, PRIM = triangulo + gouraud, PACKED, 2 registros: RGBAQ, XYZ2 */
    t[0] = (u64)nloop | (1ull << 15) | (1ull << 46) | (0x0Bull << 47) | (2ull << 60);
    t[1] = 0x51ull;
}

#ifdef LDN_OLDVU
#define TEX_HQ 4
static void tex_tags(u64 *t, int nloop, int tex)
{
    t[0] = 1ull | (1ull << 60);
    t[1] = 0x0Eull;
    t[2] = plat_tex0(tex);
    t[3] = 0x06ull;
    t[4] = (u64)nloop | (1ull << 15) | (1ull << 46) | (0x3Bull << 47) | (3ull << 60);
    t[5] = 0x412ull;
}
#else
#define TEX_HQ 6
static void tex_tags(u64 *t, int nloop, int tex)
{
    /* A+D com TEX0, TEX1 (mipmap) e MIPTBP1 da textura, depois triangulos com textura (STQ)
       e neblina: ST, RGBAQ, XYZF2 */
    unsigned long long r[3] = { 0, 0, 0 };
    plat_tex_regs(tex, r);
    t[0] = 3ull | (1ull << 60);
    t[1] = 0x0Eull;
    t[2] = r[0]; t[3] = 0x06ull;              /* TEX0_1 */
    t[4] = r[1]; t[5] = 0x14ull;              /* TEX1_1 */
    t[6] = r[2]; t[7] = 0x34ull;              /* MIPTBP1_1 */
    t[8] = (u64)nloop | (1ull << 15) | (1ull << 46) | (0x3Bull << 47) | (3ull << 60);
    t[9] = 0x412ull;
}
#endif

int vu1_mesh_end(void)
{
    VuMesh *m;
    int nb = 0, b, qw_total = 0, ntri, t, k, i, off, slot;
    int *order;
    if (!build_buf) return -1;
    build_n -= build_n % 3;
    /* vaga de uma malha liberada, ou uma nova */
    for (slot = 0; slot < nmeshes && meshes[slot].data; slot++) {}
    if (build_n == 0 || slot >= MAX_MESHES) {
        free(build_buf); free(build_tex); build_buf = 0; build_tex = 0;
        vu1_fail_count++;
        return -1;
    }
    m = &meshes[slot];
    ntri = build_n / 3;
    /* coordenadas de textura pequenas: o GS so enderecou ate ~16 mil texels (14.4 bits);
       u e v grandes (solo longe da origem) viram faixas esticadas no PS2 de verdade.
       A textura repete, entao cada triangulo e levado para perto de 0 */
#ifndef LDN_OLDVU
    for (i = 0; i < ntri; i++) {
        float *v0 = build_buf + i * 48, mu, mv;
        if (!build_tex[i * 3] || (build_tex[i * 3] & 0x80) || TX_IS_FIT(build_tex[i * 3])) continue;   /* sem textura ou de skinning */
        mu = v0[12]; mv = v0[13];
        for (k = 1; k < 3; k++) {
            if (v0[k * 16 + 12] < mu) mu = v0[k * 16 + 12];
            if (v0[k * 16 + 13] < mv) mv = v0[k * 16 + 13];
        }
        mu = floorf(mu); mv = floorf(mv);
        for (k = 0; k < 3; k++) { v0[k * 16 + 12] -= mu; v0[k * 16 + 13] -= mv; }
    }
#endif
    /* triangulos agrupados por textura (estavel), cada grupo em lotes proprios */
    order = (int *)malloc((size_t)ntri * sizeof(int));
    if (!order) { free(build_buf); free(build_tex); build_buf = 0; build_tex = 0; vu1_fail_count++; return -1; }
    k = 0;
    m->textured = 0;
    for (t = 0; t < 256; t++) {
        int cnt = 0;
        for (i = 0; i < ntri; i++)
            if (build_tex[i * 3] == t) { order[k++] = i; cnt++; }
        if (cnt) {
            int per = t ? BATCH_TEX : BATCH_VERTS;
            int nv = cnt * 3, nbg = (nv + per - 1) / per;
            nb += nbg;
            qw_total += nbg * (t ? (t & 0x80 ? TEX_HQ + 1 : TEX_HQ) : 2) + 4 * nv;
            if (t) m->textured = 1;
        }
        if (k == ntri) break;
    }
    /* (sem copia ordenada: le direto de build_buf pela ordem; economiza 64 bytes por vertice no pico) */
#define SV(v) (build_buf + order[(v) / 3] * 48 + ((v) % 3) * 16)
    m->data = (float *)memalign(128, (size_t)qw_total * 16);
    m->chain = packet2_create(nb * 2 + 4, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    if (!m->data || !m->chain) {
        free(m->data); m->data = 0;
        if (m->chain) packet2_free(m->chain);
        m->chain = 0;
        free(order); free(build_buf); free(build_tex); build_buf = 0; build_tex = 0;
        vu1_fail_count++;
        return -1;
    }
    m->nverts = build_n;
    m->nb = nb;
    m->sph = (float *)malloc((size_t)nb * 4 * sizeof(float));
    m->bdata = (int *)malloc((size_t)nb * 4 * sizeof(int));
    off = 0;
    b = 0;
    i = 0;   /* vertice atual (na ordem agrupada) */
    while (i < build_n) {
        int tex = build_tex[order[i / 3] * 3];
        int per = tex ? BATCH_TEX : BATCH_VERTS, cnt = 0, hq = tex ? (tex & 0x80 ? TEX_HQ + 1 : TEX_HQ) : 2;
        float *blk = m->data + off * 4;
        int *hdr = (int *)blk;
        while (i + cnt < build_n && cnt < per && build_tex[order[(i + cnt) / 3] * 3] == tex) cnt += 3;
        hdr[0] = cnt; hdr[1] = tex ? (tex & 0x80 ? 2 : TX_IS_FIT(tex) ? 3 : 1) : 0; hdr[2] = 0; hdr[3] = 0;
        if (tex) tex_tags((u64 *)(blk + 4), cnt, tex & 0x7f);
        else gif_tag((u64 *)(blk + 4), cnt);
        if (tex & 0x80) {   /* lote de skinning com reflexo: constante (0.5, -0.5, 0.5) do s,t */
            float *k = blk + TEX_HQ * 4;
            k[0] = 0.5f; k[1] = -0.5f; k[2] = 0.5f; k[3] = 0.0f;
        }
        for (k = 0; k < cnt; k += 3) memcpy(blk + (hq + 4 * k) * 4, SV(i + k), 48 * sizeof(float));
        packet2_utils_vu_add_unpack_data(m->chain, 0, blk, hq + 4 * cnt, 1);
        packet2_utils_vu_add_start_program(m->chain, 0);
        if (m->sph && m->bdata) {
            /* esfera do lote: centro da caixa e o vertice mais longe dele */
            float lo[3], hi[3], r2 = 0.0f, *sp = m->sph + b * 4;
            int q, j;
            for (j = 0; j < 3; j++) lo[j] = hi[j] = SV(i)[j];
            for (q = 0; q < cnt; q++)
                for (j = 0; j < 3; j++) {
                    float x = SV(i + q)[j];
                    if (x < lo[j]) lo[j] = x;
                    if (x > hi[j]) hi[j] = x;
                }
            for (j = 0; j < 3; j++) sp[j] = (lo[j] + hi[j]) * 0.5f;
            for (q = 0; q < cnt; q++) {
                float dx = SV(i + q)[0] - sp[0], dy = SV(i + q)[1] - sp[1];
                float dz = SV(i + q)[2] - sp[2], d2 = dx * dx + dy * dy + dz * dz;
                if (d2 > r2) r2 = d2;
            }
            sp[3] = sqrtf(r2);
            m->bdata[b * 4] = off; m->bdata[b * 4 + 1] = hq + 4 * cnt;
            m->bdata[b * 4 + 2] = i / 3; m->bdata[b * 4 + 3] = cnt / 3;
        }
        off += hq + 4 * cnt;
        i += cnt;
        b++;
    }
    packet2_chain_ret(m->chain, 0, 0);
    packet2_vif_nop(m->chain, 0);
    packet2_vif_nop(m->chain, 0);
    packet2_chain_close_tag(m->chain);
#undef SV
    m->order = order;      /* fica: o EE desenha lotes avulsos pela ordem original */
    if (!m->sph || !m->bdata) m->nb = 0;
    free(build_buf);
    free(build_tex);
    build_buf = 0;
    build_tex = 0;
    if (slot == nmeshes) nmeshes++;
    return slot;
}

void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b)
{
    VuMesh *m;
    float *v;
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (m->textured || vertex < 0 || vertex >= m->nverts) return;
    v = m->data + ((vertex / BATCH_VERTS) * (2 + 4 * BATCH_VERTS) + 2 + (vertex % BATCH_VERTS) * 4) * 4;
    v[8] = r; v[9] = g; v[10] = b;
}

static float amb_tint[4];

void vu1_mesh_light_clear(int mesh)
{
    VuMesh *m;
    int b;
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (!m->data || !m->textured || !m->bdata) return;
    for (b = 0; b < m->nb; b++) {
        float *blk = m->data + m->bdata[b * 4] * 4, *v;
        const int *hdr = (const int *)blk;
        int k;
        if (hdr[1] != 1) continue;               /* so lotes com textura (o 2o qword dos outros e a normal) */
        v = blk + TEX_HQ * 4;
        for (k = 0; k < hdr[0]; k++, v += 16) v[4] = v[5] = v[6] = 0.0f;
    }
}

void vu1_mesh_light_add(int mesh, const float L[7])
{
    VuMesh *m;
    int b;
    float ia = 1.0f - amb_tint[3], lim[3];
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (!m->data || !m->textured || !m->bdata || !m->sph) return;
    for (b = 0; b < m->nb; b++) {
        float *blk = m->data + m->bdata[b * 4] * 4, *v;
        const int *hdr = (const int *)blk;
        const float *sp = m->sph + b * 4;
        float dx = sp[0] - L[0], dy = sp[1] - L[1], dz = sp[2] - L[2], rr = L[3] + sp[3];
        int k, j, c;
        if (hdr[1] != 1 || dx * dx + dy * dy + dz * dz > rr * rr) continue;
        v = blk + TEX_HQ * 4;
        for (k = 0; k + 2 < hdr[0]; k += 3, v += 48) {
            /* normal do triangulo (para fora: como o chao, que da +y) */
            float ax = v[16] - v[0], ay = v[17] - v[1], az = v[18] - v[2];
            float bx = v[32] - v[0], by = v[33] - v[1], bz = v[34] - v[2];
            float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
            float nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl < 1e-8f) continue;
            nx /= nl; ny /= nl; nz /= nl;
            for (j = 0; j < 3; j++) {
                float *q = v + j * 16;
                float ex = L[0] - q[0], ey = L[1] - q[1], ez = L[2] - q[2];
                float d = sqrtf(ex * ex + ey * ey + ez * ez), w, lam;
                if (d >= L[3]) continue;
                w = 1.0f - d / L[3];
                w *= w;
                lam = d > 1e-4f ? 0.5f + 0.5f * (nx * ex + ny * ey + nz * ez) / d : 1.0f;
                w *= lam;
                for (c = 0; c < 3; c++) {
                    /* cor depois da tinta: C(1-a) + T a; a luz nao deixa passar de 255 */
                    lim[c] = 255.0f - (q[8 + c] * ia + amb_tint[c] * amb_tint[3]);
                    q[4 + c] += w * L[4 + c];
                    if (q[4 + c] > lim[c]) q[4 + c] = lim[c] > 0.0f ? lim[c] : 0.0f;
                }
            }
        }
    }
}

void vu1_static_dirty(void) { static_set = 0; }

void vu1_mesh_set_pos(int mesh, int vertex, float x, float y, float z, float nx, float ny, float nz)
{
    VuMesh *m = &meshes[mesh];
    float *v;
    if (vertex >= m->nverts) return;
    v = m->data + ((vertex / BATCH_VERTS) * (2 + 4 * BATCH_VERTS) + 2 + (vertex % BATCH_VERTS) * 4) * 4;
    v[0] = x; v[1] = y; v[2] = z;
    v[4] = nx; v[5] = ny; v[6] = nz;
}

/* a malha inteira de uma vez: vertice i = p[idx[i]]; triangulos com flag 4 ficam sem normal */
void vu1_mesh_set_positions(int mesh, const unsigned short *idx, const unsigned char *tri_flags,
                            const float (*p)[3], const float (*n)[3])
{
    VuMesh *m = &meshes[mesh];
    float *v = m->data + 2 * 4;
    int i, inb = 0;
    for (i = 0; i < m->nverts; i++) {
        const float *a = p[idx[i]], *b = n[idx[i]];
        v[0] = a[0]; v[1] = a[1]; v[2] = a[2];
        if (tri_flags[i / 3] & 4) { v[4] = 0; v[5] = 0; v[6] = 0; }
        else { v[4] = b[0]; v[5] = b[1]; v[6] = b[2]; }
        v += 16;
        if (++inb == BATCH_VERTS) { inb = 0; v += 2 * 4; }   /* pula o cabecalho do proximo lote */
    }
}

int vu1_mesh_batches(int mesh) { return mesh >= 0 && mesh < nmeshes ? meshes[mesh].nb : 0; }

const float *vu1_batch_sphere(int mesh, int b) { return meshes[mesh].sph + b * 4; }

const int *vu1_batch_tris(int mesh, int b, int *count)
{
    const VuMesh *m = &meshes[mesh];
    *count = m->bdata[b * 4 + 3];
    return m->order + m->bdata[b * 4 + 2];
}

/* espaco no pacote do quadro para mais n qwords (com folga para o fim do quadro) */
int vu1_room(int qw)
{
    if (!ready) return 0;
    return (int)frame_pk->max_qwords_count - (int)packet2_get_qw_count(frame_pk) > qw + 256;
}

/* um lote so (depois de vu1_begin_skinned): o resto da malha fica para o EE */
void vu1_draw_batch(int mesh, int b)
{
    const VuMesh *m;
    if (!ready || !skin_ok || mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (b < 0 || b >= m->nb) return;
    packet2_utils_vu_add_unpack_data(frame_pk, 0, m->data + m->bdata[b * 4] * 4, (u32)m->bdata[b * 4 + 1], 1);
    packet2_utils_vu_add_start_program(frame_pk, 0);
    frame_tris += m->bdata[b * 4 + 3];
}

static int frame_id;
int vu1_frame_id(void) { return frame_id; }

/* ---------- quadro ---------- */

void vu1_frame_begin(void)
{
    if (!ready) return;
    /* troca de buffer: o outro ainda pode estar sendo desenhado (quadro anterior) */
#ifndef LDN_SINGLEBUF
    cur_buf ^= 1;
#endif
    frame_id++;
    frame_pk = frame_pks[cur_buf];
    arena = arenas[cur_buf];
    packet2_reset(frame_pk, 0);
    arena_qw = 0;
    static_set = 0;
    frame_tris = 0;
    kicked = 0;
    skin_ok = 0;
}

void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy,
                    float near_, float fog_near, float fog_far, const float fog_rgb[3],
                    const float light_view[3])
{
    float *c = consts;
    memset(consts, 0, sizeof(consts));
    c[0] = light_view[0]; c[1] = light_view[1]; c[2] = light_view[2]; c[3] = 0.62f;
    c[4] = fog_rgb[0]; c[5] = fog_rgb[1]; c[6] = fog_rgb[2];
    c[8] = fog_near; c[9] = 1.0f / (fog_far - fog_near); c[10] = 255.0f;
    c[12] = fx / GUARD; c[13] = fy / GUARD; c[14] = -1.0f;
    c[18] = 2.0f * near_;
    c[20] = fx; c[21] = -fy;
    c[26] = ZMAX * near_;
    c[28] = 2048.0f + cx; c[29] = 2048.0f + cy;
    /* neblina do GS (lotes com textura): F = clamp(a * z + b), 255 = sem neblina */
    c[23] = -255.0f / (fog_far - fog_near);
    c[31] = 255.0f * (1.0f + fog_near / (fog_far - fog_near));
    memcpy(static_view, view, sizeof(static_view));
}

static float *arena_alloc(int qw)
{
    float *p;
    if ((arena_qw + qw) * 4 > ARENA_FLOATS) return NULL;
    p = arena + arena_qw * 4;
    arena_qw += qw;
    return p;
}

/* matriz 3x4 por linha -> 4 colunas (qwords) */
static void put_columns(float *dst, const float *m)
{
    dst[0] = m[0];  dst[1] = m[4];  dst[2] = m[8];   dst[3] = 0.0f;
    dst[4] = m[1];  dst[5] = m[5];  dst[6] = m[9];   dst[7] = 0.0f;
    dst[8] = m[2];  dst[9] = m[6];  dst[10] = m[10]; dst[11] = 0.0f;
    dst[12] = m[3]; dst[13] = m[7]; dst[14] = m[11]; dst[15] = 1.0f;
}

static void upload(const float *block, int qw)
{
    /* espera a VU terminar antes de trocar constantes e ossos */
    packet2_chain_open_cnt(frame_pk, 0, 0, 0);
    packet2_vif_flush(frame_pk, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_chain_close_tag(frame_pk);
    /* um UNPACK leva no maximo 256 qwords: 9 constantes + 65 ossos = 269, entao divide */
    {
        int off = 0;
        while (off < qw) {
            int n = qw - off;
            if (n > 240) n = 240;
            packet2_utils_vu_add_unpack_data(frame_pk, (u32)off, (void *)(block + off * 4), (u32)n, 0);
            off += n;
        }
    }
}

static void call_mesh(int mesh)
{
    VuMesh *m = &meshes[mesh];
    if (!m->data) return;
    packet2_chain_call(frame_pk, m->chain->base, 0, 0, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_chain_close_tag(frame_pk);
    frame_tris += m->nverts / 3;
}

/* noite: a "tinta" de tudo que nao tem tinta propria (amb_tint fica la em cima, junto da luz das fogueiras) */
void vu1_set_ambient_tint(float r, float g, float b, float amt)
{
    amb_tint[0] = r; amb_tint[1] = g; amb_tint[2] = b; amb_tint[3] = amt;
}

void vu1_draw_static(int mesh)
{
    if (!ready || mesh < 0 || mesh >= nmeshes) return;
    if (!static_set) {
        float *blk = arena_alloc(CONST_QW + 4);
        if (!blk) return;
        skin_ok = 0;
        memcpy(blk, consts, sizeof(consts));
        blk[3] = 0.0f;                                   /* sem luz difusa: ja iluminado */
        blk[32] = amb_tint[0]; blk[33] = amb_tint[1]; blk[34] = amb_tint[2]; blk[35] = amb_tint[3];   /* noite */
        put_columns(blk + CONST_QW * 4, static_view);
        upload(blk, CONST_QW + 4);
        static_set = 1;
    }
    call_mesh(mesh);
}

void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd,
                       float tint_r, float tint_g, float tint_b, float tint_amt)
{
    float *blk;
    int b;
    if (!ready) return;
    if (nbones > VU1_MAX_BONES) nbones = VU1_MAX_BONES;
    skin_ok = 0;
    static_set = 0;
    blk = arena_alloc(CONST_QW + 4 * nbones);
    if (!blk) return;
    memcpy(blk, consts, sizeof(consts));
    blk[3] = kd;
    if (amb_tint[3] > 0.0f) {   /* noite junto com a tinta do personagem (ex.: inimigo irritado) */
        float a1 = tint_amt, a2 = amb_tint[3], sum = a1 + a2;
        tint_r = (tint_r * a1 + amb_tint[0] * a2) / sum;
        tint_g = (tint_g * a1 + amb_tint[1] * a2) / sum;
        tint_b = (tint_b * a1 + amb_tint[2] * a2) / sum;
        tint_amt = 1.0f - (1.0f - a1) * (1.0f - a2);
    }
    blk[32] = tint_r; blk[33] = tint_g; blk[34] = tint_b; blk[35] = tint_amt;
    for (b = 0; b < nbones; b++) put_columns(blk + (CONST_QW + 4 * b) * 4, bone_view[b]);
    upload(blk, CONST_QW + 4 * nbones);
    skin_ok = 1;
}

void vu1_draw_skinned(int mesh)
{
    if (!ready || !skin_ok || mesh < 0 || mesh >= nmeshes) return;
    call_mesh(mesh);
}

int vu1_stream(const void *gs_packet, int qw)
{
    if (!ready || !vu1_room(4) || qw <= 0 || qw > 0xffff) return 0;
    /* um tag REF so: os dois codigos VIF vao no proprio tag (FLUSH espera a VU1 e o PATH1 acabarem; DIRECT manda os
       qw seguintes ao GS pelo PATH2) e os dados saem direto de onde estao */
    packet2_chain_ref(frame_pk, gs_packet, (u32)qw, 0, 0, 0);
    packet2_vif_flush(frame_pk, 0);
    packet2_vif_open_direct(frame_pk, 0);
    packet2_vif_close_direct_manual(frame_pk, (u32)qw);
    return 1;
}

void vu1_frame_kick(void)
{
    if (!ready || kicked) return;
    kicked = 1;
    if (frame_tris == 0) return;
    /* FLUSH espera a VU1 e o GIF (PATH1) terminarem; os NOPs depois enchem a FIFO do VIF,
       entao o fim do DMA so chega depois que o desenho acabou de verdade */
#ifndef LDN_SINGLEBUF
    packet2_chain_open_cnt(frame_pk, 0, 0, 0);
    packet2_vif_flush(frame_pk, 0);
    {
        /* 2 codigos no tag + 68 = 17 qwords certinhos (contagem quebrada desalinha a cadeia DMA) */
        int k;
        for (k = 0; k < 69; k++) packet2_vif_nop(frame_pk, 0);
    }
    packet2_chain_close_tag(frame_pk);
#endif
    packet2_utils_vu_add_end_tag(frame_pk);
    dma_channel_send_packet2(frame_pk, DMA_CHANNEL_VIF1, 1);   /* sem esperar: roda junto com o EE */
    in_flight = 1;
}

int vu1_hang_count;

static unsigned int cycles(void)
{
#ifdef HOST_BUILD
    return 0;
#else
    unsigned int c;
    __asm__ volatile("mfc0 %0, $9" : "=r"(c));
    return c;
#endif
}

/* espera a VU1/GS acabar o quadro. Se passar de 0,5 s (VU1 ou GIF travados), reinicia o caminho
   (DMA do VIF1, VIF1, VU1 e GIF) em vez de travar o jogo, e conta no medidor */
void vu1_frame_wait(void)
{
    unsigned int t0;
    if (!ready || !in_flight) return;
    t0 = cycles();
    while (*(volatile u32 *)0x10009000 & 0x100) {
        if (cycles() - t0 > 147456000u) {
            vu1_hang_count++;
            plat_gpu_reset();          /* DMAs, VIF1, VU1, GIF e GS (e deixa os canais prontos de novo) */
            break;
        }
    }
    in_flight = 0;
}

/* depois de reiniciar o VIF1/VU1: refaz o buffer duplo (BASE/OFFSET) com um DMA normal de 1 qword.
   Ele termina normalmente, entao o bit de fim do canal (CIS) volta a 1 e as esperas do dmaKit nao
   ficam presas (parar o DMA a forca deixava esse bit em 0 para sempre) */
void vu1_after_reset(void)
{
    static u32 q[4] __attribute__((aligned(64)));
    unsigned int t0;
    if (!ready) return;
    q[0] = (0x03u << 24) | VU_BUF_BASE;     /* BASE */
    q[1] = (0x02u << 24) | VU_BUF_SIZE;     /* OFFSET */
    q[2] = 0;                               /* NOP */
    q[3] = 0;
    SyncDCache(q, q + 4);
    *(volatile u32 *)0x1000E010 = 1 << 1;   /* D_STAT: limpa o CIS do VIF1 */
    *(volatile u32 *)0x10009020 = 1;        /* D1_QWC */
    *(volatile u32 *)0x10009010 = (u32)q & 0x0FFFFFFF;
    *(volatile u32 *)0x10009000 = 0x101;    /* da memoria, modo normal, comeca */
    t0 = cycles();
    while ((*(volatile u32 *)0x10009000 & 0x100) && cycles() - t0 < 5898240u) {}   /* 20 ms */
    in_flight = 0;     /* o pacote do quadro e completo em si: o que ainda nao foi mandado segue valido */
}
