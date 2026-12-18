/* Lendas do Norte - caminho de desenho pela VU1 (somente PS2) */
#include <kernel.h>
#include <malloc.h>
#include <string.h>
#include <tamtypes.h>
#include <dma.h>
#include <packet2.h>
#include <packet2_utils.h>
#include "vu1.h"

extern u32 VU1Lendas_CodeStart __attribute__((section(".vudata")));
extern u32 VU1Lendas_CodeEnd __attribute__((section(".vudata")));

#define VU_BUF_BASE   272
#define VU_BUF_SIZE   376
#define BATCH_VERTS   60          /* 3 + 6*60 = 363 <= 376 */
#define CONST_QW      9
#define MAX_MESHES    700
#define GUARD         1600.0f
#define ZMAX          16777215.0f

typedef struct {
    packet2_t *chain;      /* cadeia DMA estatica: unpack + mscal por lote, termina em RET */
    float *data;           /* lotes: cabecalho + GIFtag + vertices */
    int nverts;
} VuMesh;

static VuMesh meshes[MAX_MESHES];
static int nmeshes;
static int ready, enabled;

/* malha em construcao */
static float *build_buf;
static int build_n, build_max;

/* quadro */
static packet2_t *frame_pk;
static float arena[(CONST_QW + 4 * VU1_MAX_BONES) * 4 * 24] __attribute__((aligned(64)));
static int arena_qw;
static float consts[CONST_QW * 4] __attribute__((aligned(16)));
static int static_set, frame_tris, kicked, skin_ok;
static float static_view[12];

int vu1_ready(void) { return ready; }
int vu1_active(void) { return ready && enabled; }
void vu1_set_enabled(int on) { enabled = on; }
int vu1_enabled(void) { return enabled; }
int vu1_tri_count(void) { return frame_tris; }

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

    p = packet2_create(1, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    packet2_utils_vu_add_double_buffer(p, VU_BUF_BASE, VU_BUF_SIZE);
    packet2_utils_vu_add_end_tag(p);
    dma_channel_send_packet2(p, DMA_CHANNEL_VIF1, 1);
    dma_channel_wait(DMA_CHANNEL_VIF1, 0);
    packet2_free(p);

    frame_pk = packet2_create(16000, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    ready = frame_pk != NULL;
    return ready;
}

/* ---------- malhas ---------- */

int vu1_mesh_begin(int max_verts)
{
    build_max = max_verts;
    build_n = 0;
    build_buf = (float *)malloc((size_t)max_verts * 16 * sizeof(float));
    return build_buf != NULL;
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
    v[8] = r; v[9] = g; v[10] = b; v[11] = 0.0f;
    iv[12] = CONST_QW + 4 * bone0; iv[13] = CONST_QW + 4 * bone1; iv[14] = 0; iv[15] = 0;
    build_n++;
}

static void gif_tag(u64 *t, int nloop)
{
    /* NLOOP, EOP, PRE, PRIM = triangulo + gouraud, PACKED, 2 registros: RGBAQ, XYZ2 */
    t[0] = (u64)nloop | (1ull << 15) | (1ull << 46) | (0x0Bull << 47) | (2ull << 60);
    t[1] = 0x51ull;
}

int vu1_mesh_end(void)
{
    VuMesh *m;
    int nb, b, qw_total;
    if (!build_buf) return -1;
    build_n -= build_n % 3;
    if (build_n == 0 || nmeshes >= MAX_MESHES) { free(build_buf); build_buf = 0; return -1; }
    m = &meshes[nmeshes];
    nb = (build_n + BATCH_VERTS - 1) / BATCH_VERTS;
    qw_total = nb * (2 + 4 * BATCH_VERTS);
    m->data = (float *)memalign(128, (size_t)qw_total * 16);
    m->chain = packet2_create(nb * 2 + 4, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    if (!m->data || !m->chain) { free(build_buf); build_buf = 0; return -1; }
    m->nverts = build_n;
    for (b = 0; b < nb; b++) {
        int first = b * BATCH_VERTS, cnt = build_n - first;
        float *blk = m->data + b * (2 + 4 * BATCH_VERTS) * 4;
        int *hdr = (int *)blk;
        if (cnt > BATCH_VERTS) cnt = BATCH_VERTS;
        hdr[0] = cnt; hdr[1] = 0; hdr[2] = 0; hdr[3] = 0;
        gif_tag((u64 *)(blk + 4), cnt);
        memcpy(blk + 8, build_buf + first * 16, (size_t)cnt * 16 * sizeof(float));
        packet2_utils_vu_add_unpack_data(m->chain, 0, blk, 2 + 4 * cnt, 1);
        packet2_utils_vu_add_start_program(m->chain, 0);
    }
    packet2_chain_ret(m->chain, 0, 0);
    packet2_vif_nop(m->chain, 0);
    packet2_vif_nop(m->chain, 0);
    packet2_chain_close_tag(m->chain);
    free(build_buf);
    build_buf = 0;
    return nmeshes++;
}

void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b)
{
    VuMesh *m;
    float *v;
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (vertex < 0 || vertex >= m->nverts) return;
    v = m->data + ((vertex / BATCH_VERTS) * (2 + 4 * BATCH_VERTS) + 2 + (vertex % BATCH_VERTS) * 4) * 4;
    v[8] = r; v[9] = g; v[10] = b;
}

/* ---------- quadro ---------- */

void vu1_frame_begin(void)
{
    if (!ready) return;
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
    memcpy(static_view, view, sizeof(static_view));
}

static float *arena_alloc(int qw)
{
    float *p;
    if ((arena_qw + qw) * 4 > (int)(sizeof(arena) / sizeof(float))) return NULL;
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
    packet2_chain_call(frame_pk, m->chain->base, 0, 0, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_chain_close_tag(frame_pk);
    frame_tris += m->nverts / 3;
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
        blk[32] = blk[33] = blk[34] = blk[35] = 0.0f;   /* sem tinta */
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

void vu1_frame_kick(void)
{
    if (!ready || kicked) return;
    kicked = 1;
    if (frame_tris == 0) return;
    packet2_utils_vu_add_end_tag(frame_pk);
    dma_channel_send_packet2(frame_pk, DMA_CHANNEL_VIF1, 1);
}

void vu1_frame_wait(void)
{
    if (!ready || frame_tris == 0) return;
    dma_channel_wait(DMA_CHANNEL_VIF1, 0);
}
