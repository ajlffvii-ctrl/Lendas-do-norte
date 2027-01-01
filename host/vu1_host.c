/* A VU1 no PC: guarda as malhas e desenha os lotes como a do PS2 (triangulo com um vertice fora da banda de guarda ou atras do plano de
   perto e largado inteiro; vertices compactos com o mesmo arredondamento), para reproduzir aqui o que so aparece no console. Personagens
   inclusive: passam pelo mesmo caminho de skin.c que no PS2 (malhas guardadas, troca de cor, cabecas no fim).
   EEPERS=1: personagens pelo EE, como quando a malha deles nao cabe na memoria.
   VUPROF=1: finge uma VU1 que aceita tudo e nao desenha (mede o custo do EE e a memoria das malhas).
   VUOFF=1: sem VU1 (tudo pelo EE; sem o terreno de longe). */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/vu1.h"
#include "../src/render.h"
#include "../src/vu1_comp.h"
#include "../src/tex.h"

static int vp = -1, vp_fid;
static long vp_verts;
static int vdraw(void) { static int d = -1; if (d < 0) d = !getenv("VUPROF") && !getenv("VUOFF"); return d; }
static int vprof(void) { if (vp < 0) vp = getenv("VUPROF") != 0 || vdraw(); return vp; }
int vu1_skin_ready(void) { static int e = -1; if (e < 0) e = getenv("EEPERS") != 0; return vprof() && !e; }

/* memoria das malhas como no PS2: os mesmos lotes que mesh_layout (vu1.c) monta, com as tags, os elos e a cadeia DMA, nas mesmas 700 vagas.
   plat_free_mb() do simulador desconta dela, entao o jogo aperta a memoria no PC como no console. MEMMAX=1 mostra o pico no fim */
#define VM_MAX 700
#define KIND_QUAD 0x40
int vu1_fail_count;
static int vm_b[VM_MAX], vm_n;
static long vm_total, vm_peak, vm_tipo[3];
static unsigned char vm_t[VM_MAX];
float host_mem_mb = 14.0f;                 /* o que sobra no PS2 para as malhas: acertado pelo medidor do console */
long vu1_host_bytes(void) { return vm_total; }
static int build_comp;                      /* malha compacta: 18 bytes por vertice e as tags do lote */
static int build_pers;                      /* personagem: 24 bytes por vertice */
static float build_org[3], build_esc;
static unsigned char vm_k[65536];           /* textura de cada triangulo da malha em montagem */
static int vm_kn, vm_kv, vm_dois;
static int kind_per(int kind) { return !kind ? 17 : (kind & (KIND_QUAD | 0x80)) == KIND_QUAD ? 26 : 17; }      /* triangulos por lote */
static int csk_tipo(int kind) { return !kind ? CSK_COR : kind & 0x80 ? CSK_METAL : CSK_ROUPA; }
static long vm_bytes(void)
{
    int cnt[256], t;
    long tot = 0, lotes = 0;
    memset(cnt, 0, sizeof cnt);
    for (t = 0; t < vm_kn; t++) cnt[vm_k[t]]++;
    for (t = 0; t < 256; t++) {
        int left = cnt[t], per = kind_per(t), quad = per == 26;
        for (; left > 0; left -= per) {
            int n = left < per ? left : per, nv = quad ? n * 2 : n * 3;
            long qw = build_pers ? CSK_QW(csk_tipo(t), nv) : build_comp && t && !(t & 0x80) && !TX_IS_FIT(t & 0x3f) ? COMP_QW(nv) : (!t ? 2 : t & 0x80 ? 7 : 6) + 4 * nv;
            lotes += qw * 16;
            tot += 16 + 32 + (build_pers ? 0 : 16);                      /* bdata, cadeia e esfera */
        }
    }
    return tot + lotes + (lotes / 32768 + 1) * 64 + 64 + 48 + 5 * 8;      /* blocos de 32 KB alinhados, pacote e cabecalhos do malloc */
}
static int vm_put(int id)
{
    long b = vm_bytes();
    if ((float)(vm_total + b) / 1048576.0f > host_mem_mb) { vu1_fail_count++; return 0; }
    vm_b[id] = (int)b; vm_total += b; vm_n++;
    vm_t[id] = (unsigned char)(build_pers ? 0 : build_comp ? 1 : 2); vm_tipo[vm_t[id]] += b;
    if (vm_total > vm_peak) vm_peak = vm_total;
    return 1;
}
static void vm_drop(int id) { if (id >= 0 && id < VM_MAX && vm_b[id]) { vm_total -= vm_b[id]; vm_tipo[vm_t[id]] -= vm_b[id]; vm_b[id] = 0; vm_n--; } }
static void vm_fim(void) __attribute__((destructor));
static int bloco_max;
static void vm_fim(void)
{
    int i;
    if (getenv("MEMMAX")) fprintf(stderr, "MATRIZES pico %d de %d qwords\n", bloco_max, VU1_ARENA_QW);
    if (getenv("MEMMAX")) fprintf(stderr, "MALHAS %d  %.2f MB  pico %.2f MB  falhas %d  (personagens %.2f, cenario %.2f, outras %.2f)\n", vm_n, vm_total / 1048576.0,
                                  vm_peak / 1048576.0, vu1_fail_count, vm_tipo[0] / 1048576.0, vm_tipo[1] / 1048576.0, vm_tipo[2] / 1048576.0);
    if (getenv("MEMLISTA")) for (i = 0; i < VM_MAX; i++) if (vm_b[i]) fprintf(stderr, "M %d %d %d\n", i, vm_t[i], vm_b[i]);
}

/* ---------- malhas guardadas (VUDRAW) ---------- */
typedef struct { int start, nverts, quad, tex, metal; float sph[4]; unsigned char *blk; } HBatch;      /* blk: o lote de personagem como no PS2, durante a montagem */
typedef struct {
    float *verts;          /* 16 floats por vertice, na ordem dos lotes (quad: 1 0 2 3) */
    HBatch *batches;
    int nb, nverts, textured, used, pers, ger;
    float dens[2];         /* texels por metro do chao e da pedra (vu1_mesh_density); 0 = os de cada textura */
} HMesh;
static float build_dens[2];
extern float host_dens;    /* platform_host.c: densidade do lote em desenho, para o mipmap */
static HMesh *meshes;
static int nmeshes, meshes_cap;

/* malha em construcao */
static int build_copy, build_max, build_n, build_ntri, build_t, build_k, build_slot = -1;
static unsigned char *build_kind;   /* textura de cada triangulo (quad: dois com KIND_QUAD) */
static int *build_dst;              /* vertice onde cada triangulo comeca na malha pronta */
static float *build_buf;            /* montagem com copia: vertices na ordem de chegada */
static const unsigned char strip4[4] = { 1, 0, 2, 3 };

static float cam_view[12], cam_fx = 457.0f, cam_fy = 427.0f, cam_near = 0.25f;
static float begin_mat[12], begin_t[4];
static int begin_ok;

static void mesh_clear(HMesh *m)
{
    if (m->batches && m->pers) free(m->batches[0].blk);
    free(m->verts); free(m->batches);
    memset(m, 0, sizeof(*m));
}
static void build_drop(void)
{
    free(build_kind); free(build_dst); free(build_buf);
    build_kind = 0; build_dst = 0; build_buf = 0;
    if (build_slot >= 0 && build_slot < nmeshes) mesh_clear(&meshes[build_slot]);
    build_slot = -1; build_n = build_ntri = build_t = build_k = 0;
    build_comp = build_pers = 0;
}
void vu1_mesh_char(void) { build_pers = 1; }
void vu1_mesh_compact(float x, float y, float z, float esc)
{
    build_comp = 1; build_org[0] = x; build_org[1] = y; build_org[2] = z; build_esc = esc;
}
static int build_id;
int vu1_build_id(void) { return build_id; }
static int build_start(int max_verts, int copy)
{
    build_drop();
    build_id++;
    build_dens[0] = build_dens[1] = 0.0f;
    build_copy = copy;
    build_max = max_verts;
    vm_kn = vm_kv = 0; vm_dois = !copy;
    if (!vdraw()) return vprof();
    build_kind = (unsigned char *)calloc((size_t)(max_verts / 3 + 2), 1);
    if (copy) build_buf = (float *)malloc((size_t)(max_verts > 0 ? max_verts : 1) * 16 * sizeof(float));
    if (!build_kind || (copy && !build_buf)) { build_drop(); return 0; }
    return 1;
}
int vu1_init(void) { return 0; }
int vu1_ready(void) { return vprof(); }
int vu1_active(void) { return vprof(); }
void vu1_set_enabled(int on) { (void)on; }
int vu1_enabled(void) { return 0; }
int vu1_mesh_begin(int max_verts) { return build_start(max_verts, 1); }
int vu1_mesh_begin2(int max_tris) { return build_start(max_tris * 3, 0); }
void vu1_mesh_tri(int kind)
{
    if (vm_dois && vm_kn < (int)sizeof vm_k) vm_k[vm_kn++] = (unsigned char)kind;
    if (vdraw() && build_kind && !build_copy && build_ntri * 3 < build_max)
        build_kind[build_ntri++] = (unsigned char)kind;
}
void vu1_mesh_quad(int kind) { vu1_mesh_tri(kind | KIND_QUAD); vu1_mesh_tri(kind | KIND_QUAD); }
int vu1_tex_static(int tex) { return tex; }
int vu1_tex_metal(int tex) { return 0x80 | tex; }
int vu1_tex_fit(int tex) { return TX_IS_FIT(tex) ? tex : 0; }

static int lote_tipo(const HBatch *b) { return !b->tex ? CSK_COR : b->metal ? CSK_METAL : CSK_ROUPA; }
static int build_direto;                   /* os vertices vieram por vu1_char_tri */
/* agrupa por textura e reserva a malha: build_dst diz onde cada triangulo vai */
static int mesh_layout(int ntri)
{
    HMesh *m;
    int cnt[256], t, i, b, nb = 0, slot, voff = 0;
    if (ntri <= 0) return 0;
    memset(cnt, 0, sizeof(cnt));
    for (i = 0; i < ntri; i++) cnt[build_kind[i]]++;
    for (t = 0; t < 256; t++) nb += (cnt[t] + kind_per(t) - 1) / kind_per(t);
    for (slot = 0; slot < nmeshes && meshes[slot].used; slot++) {}
    if (slot == nmeshes) {
        if (nmeshes == meshes_cap) {
            meshes_cap = meshes_cap ? meshes_cap * 2 : 256;
            meshes = (HMesh *)realloc(meshes, (size_t)meshes_cap * sizeof(HMesh));
            if (!meshes) return 0;
        }
        memset(&meshes[nmeshes], 0, sizeof(HMesh));
        nmeshes++;
    }
    m = &meshes[slot];
    mesh_clear(m);
    m->batches = (HBatch *)calloc((size_t)nb, sizeof(HBatch));
    build_dst = (int *)malloc((size_t)ntri * sizeof(int));
    if (!m->batches || !build_dst) { mesh_clear(m); return 0; }
    m->pers = build_pers;
    m->nb = nb; m->dens[0] = build_dens[0]; m->dens[1] = build_dens[1];
    for (t = b = 0; t < 256; t++) {
        int per = kind_per(t), left = cnt[t], seen = 0;
        if (t && cnt[t]) m->textured = 1;
        while (left > 0) {
            int n = left < per ? left : per, q;
            HBatch *hb = &m->batches[b++];
            hb->start = voff;
            hb->quad = kind_per(t) == 26;
            hb->tex = t & 0x3f; hb->metal = (t & 0x80) != 0;
            hb->nverts = hb->quad ? n * 2 : n * 3;
            voff += hb->nverts;
            for (i = 0, q = 0; i < ntri && q < seen + n; i++) {
                if (build_kind[i] != t) continue;
                if (q >= seen) build_dst[i] = hb->start + (hb->quad ? (q - seen) / 2 * 4 : (q - seen) * 3);
                q++;
            }
            seen += n;
            left -= n;
        }
    }
    m->nverts = voff;
    if (build_pers) {
        size_t tam = 0;
        unsigned char *q;
        for (b = 0; b < nb; b++) tam += (size_t)CSK_QW(lote_tipo(&m->batches[b]), m->batches[b].nverts) * 16;
        q = (unsigned char *)calloc(tam, 1);
        for (b = 0; b < nb && q; b++) { m->batches[b].blk = q; q += (size_t)CSK_QW(lote_tipo(&m->batches[b]), m->batches[b].nverts) * 16; }
        build_direto = 0;
    }
    m->verts = (float *)calloc((size_t)(voff > 0 ? voff : 1), 16 * sizeof(float));
    if (!m->verts) { mesh_clear(m); return 0; }
    m->used = 1;
    build_slot = slot;
    return 1;
}
int vu1_mesh_layout(void)
{
    if (!vdraw()) return vprof();
    return build_kind && !build_copy ? mesh_layout(build_ntri) : 0;
}

int vu1_char_tri(unsigned char **blk, int *tipo, int *n)
{
    static unsigned char lixo[CSK_QW(CSK_ROUPA, 60) * 16];
    if (!vdraw()) {
        if (!vprof() || build_t >= vm_kn) return -1;
        *blk = lixo; *tipo = csk_tipo(vm_k[build_t]); *n = 51;
        return build_t++ % (*n / 3) * 3;
    }
    if (!build_dst || build_slot < 0 || build_t >= build_ntri) return -1;
    {
        HMesh *m = &meshes[build_slot];
        int v = build_dst[build_t++], b = 0;
        while (b + 1 < m->nb && m->batches[b + 1].start <= v) b++;
        *blk = m->batches[b].blk; *tipo = lote_tipo(&m->batches[b]); *n = m->batches[b].nverts;
        build_direto = 1; build_n += 3;
        return v - m->batches[b].start;
    }
}

/* onde vai o proximo vertice */
static float *build_next(int kind)
{
    if (!vm_dois && vm_kv++ % 3 == 0 && vm_kn < (int)sizeof vm_k) vm_k[vm_kn++] = (unsigned char)kind;
    if (!vdraw()) { vp_verts++; return 0; }
    if (build_copy) {
        float *v;
        if (!build_buf || build_n >= build_max) return 0;
        if (build_n % 3 == 0) build_kind[build_n / 3] = (unsigned char)kind;
        v = build_buf + build_n * 16;
        build_n++;
        return v;
    }
    if (build_dst && build_slot >= 0 && build_t < build_ntri) {
        int quad = kind_per(build_kind[build_t]) == 26;
        float *v = meshes[build_slot].verts + (build_dst[build_t] + (quad ? strip4[build_k] : build_k)) * 16;
        if (++build_k == 3 + quad) { build_k = 0; build_t += 1 + quad; }
        build_n++;
        return v;
    }
    return 0;
}
static float *build_vertex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int kind)
{
    float *v = build_next(kind);
    if (!v) return 0;
    v[0] = x; v[1] = y; v[2] = z; v[3] = w0;
    v[4] = nx; v[5] = ny; v[6] = nz; v[7] = amb;
    v[8] = r; v[9] = g; v[10] = b; v[11] = 128.0f;
    v[12] = (float)bone0; v[13] = (float)bone1; v[14] = 0; v[15] = 0;
    return v;
}
void vu1_mesh_vertex(float x, float y, float z, float w0,
                     float nx, float ny, float nz, float amb,
                     float r, float g, float b, int bone0, int bone1)
{
    build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, 0);
}
void vu1_mesh_vertex_metal(float x, float y, float z, float w0,
                           float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int tex)
{
    build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, 0x80 | tex);
}
void vu1_mesh_vertex_skin_tex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                              float r, float g, float b, int bone0, int bone1, float u, float v, int tex)
{
    float *d = build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, vu1_tex_fit(tex));
    if (d) { d[14] = u; d[15] = v; }
}
void vu1_mesh_vertex_lamp(float x, float y, float z, float r, float g, float b, float u, float v, int tex, float lamp)
{
    float *d = build_vertex(x, y, z, 1.0f, 0, 0, 0, lamp, r, g, b, 0, 0, tex);
    if (d) { d[12] = u; d[13] = v; d[14] = 1.0f; d[15] = 0.0f; }
}
void vu1_mesh_vertex_tex(float x, float y, float z, float r, float g, float b, float u, float v, int tex)
{
    vu1_mesh_vertex_lamp(x, y, z, r, g, b, u, v, tex, 0.0f);
}
int vu1_mesh_end(void)
{
    HMesh *m;
    int slot, b, i;
    if (!vdraw()) {
        if (!vprof()) return -1;
        for (slot = 0; slot < VM_MAX && vm_b[slot]; slot++) {}
        return slot < VM_MAX && vm_put(slot) ? slot : -1;
    }
    if (build_copy) {
        int ntri = build_n / 3;
        if (!build_kind || !mesh_layout(ntri)) { build_drop(); return -1; }
        m = &meshes[build_slot];
        for (i = 0; i < ntri; i++)
            memcpy(m->verts + build_dst[i] * 16, build_buf + i * 48, 48 * sizeof(float));
    }
    if (build_slot < 0) { build_drop(); return -1; }
    slot = build_slot;
    m = &meshes[slot];
    if (build_comp)                        /* o arredondamento dos vertices compactos */
        for (b = 0; b < m->nb; b++) {
            unsigned char blk[COMP_QW(1) * 16];
            if (!m->batches[b].tex) continue;
            for (i = 0; i < m->batches[b].nverts; i++) {
                float *v = m->verts + (m->batches[b].start + i) * 16;
                if (fabsf(v[12]) > 8.01f || fabsf(v[13]) > 8.01f || fabsf(v[0] - build_org[0]) > 32768.0f * build_esc || fabsf(v[1] - build_org[1]) > 32768.0f * build_esc || fabsf(v[2] - build_org[2]) > 32768.0f * build_esc) {
                    static int avisos;
                    if (avisos++ < 8) fprintf(stderr, "COMPACTO fora da faixa: pos %.2f %.2f %.2f uv %.2f %.2f tex %d\n", v[0], v[1], v[2], v[12], v[13], m->batches[b].tex);
                }
                comp_put(blk, 1, 0, v, build_org, 1.0f / build_esc);
                comp_get(blk, 1, 0, v, build_org, build_esc);
            }
        }
    if (build_pers) {                      /* empacota (quando os vertices vieram soltos) e abre de volta: aqui se desenha o que o PS2 desenharia */
        for (b = 0; b < m->nb; b++) {
            HBatch *hb = &m->batches[b];
            int tipo = lote_tipo(hb), n = hb->nverts, b0, b1;
            for (i = 0; i < n; i++) {
                float *v = m->verts + (hb->start + i) * 16;
                if (!build_direto) {
                    if (fabsf(v[0]) >= CSK_ESC || fabsf(v[1]) >= CSK_ESC || fabsf(v[2]) >= CSK_ESC || v[14] < 0.0f || v[14] > 1.9999f || v[15] < 0.0f || v[15] > 1.9999f)
                        fprintf(stderr, "COMPACTO personagem fora da faixa: pos %.2f %.2f %.2f uv %.3f %.3f\n", v[0], v[1], v[2], v[14], v[15]);
                    csk_put(hb->blk, tipo, n, i, v, v[14], v[15], CSK_OSSO((int)v[12]), CSK_OSSO((int)v[13]));
                }
                csk_get(hb->blk, tipo, n, i, v, &v[14], &v[15], &b0, &b1);
                v[12] = (float)((b0 - CSK_OSSO(0)) / 4); v[13] = (float)((b1 - CSK_OSSO(0)) / 4);
            }
        }
        if (m->nb) { free(m->batches[0].blk); m->batches[0].blk = 0; }
    }
    for (b = 0; b < m->nb; b++) {          /* esfera do lote: centro da caixa e o vertice mais longe */
        HBatch *hb = &m->batches[b];
        const float *v = m->verts + hb->start * 16;
        float lo[3], hi[3], r2 = 0.0f;
        int q, j;
        for (j = 0; j < 3; j++) lo[j] = hi[j] = v[j];
        for (q = 0; q < hb->nverts; q++)
            for (j = 0; j < 3; j++) {
                float x = v[q * 16 + j];
                if (x < lo[j]) lo[j] = x;
                if (x > hi[j]) hi[j] = x;
            }
        for (j = 0; j < 3; j++) hb->sph[j] = (lo[j] + hi[j]) * 0.5f;
        for (q = 0; q < hb->nverts; q++) {
            float dx = v[q * 16] - hb->sph[0], dy = v[q * 16 + 1] - hb->sph[1], dz = v[q * 16 + 2] - hb->sph[2];
            float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > r2) r2 = d2;
        }
        hb->sph[3] = sqrtf(r2);
    }
    { static int geradas; m->ger = ++geradas; }
    if (slot >= VM_MAX || !vm_put(slot)) { build_drop(); return -1; }
    build_slot = -1;                       /* a malha fica; so o estado de construcao sai */
    build_drop();
    return slot;
}
void vu1_mesh_free(int mesh)
{
    vm_drop(mesh);
    if (!vdraw()) return;
    if (mesh >= 0 && mesh < nmeshes) mesh_clear(&meshes[mesh]);
}
int vu1_mesh_count(void)
{
    return vm_n;
}
int vu1_mesh_batches(int mesh)
{
    if (!vdraw()) return vprof() ? 8 : 0;  /* VUPROF: lotes como no PS2, senao a medida nao era a do console */
    return mesh >= 0 && mesh < nmeshes && meshes[mesh].used ? meshes[mesh].nb : 0;
}
const float *vu1_batch_sphere(int mesh, int b)
{
    static const float sp[4] = { 0, 0, 0, 1 };
    if (!vdraw() || mesh < 0 || mesh >= nmeshes || !meshes[mesh].used ||
        b < 0 || b >= meshes[mesh].nb) return sp;
    return meshes[mesh].batches[b].sph;
}
const float *vu1_batch_verts(int mesh, int b, int *n, int *quad, int *tex)
{
    const HBatch *hb;
    if (!vdraw() || mesh < 0 || mesh >= nmeshes || !meshes[mesh].used ||
        b < 0 || b >= meshes[mesh].nb) { *n = *quad = *tex = 0; return 0; }
    hb = &meshes[mesh].batches[b];
    *n = hb->nverts; *quad = hb->quad; *tex = hb->tex;
    return meshes[mesh].verts + hb->start * 16;
}
int vu1_batch_tex(int mesh, int b)
{
    int n, q, t;
    vu1_batch_verts(mesh, b, &n, &q, &t);
    return t;
}
int vu1_batch_view(int mesh, int b, const float *MV, float *out, int passo, int *quad, int *tex)
{
    int n, i;
    const float *v = vu1_batch_verts(mesh, b, &n, quad, tex);
    for (i = 0; i < n; i++, v += 16, out += passo) {
        out[0] = MV[0] * v[0] + MV[1] * v[1] + MV[2] * v[2] + MV[3];
        out[1] = MV[4] * v[0] + MV[5] * v[1] + MV[6] * v[2] + MV[7];
        out[2] = MV[8] * v[0] + MV[9] * v[1] + MV[10] * v[2] + MV[11];
    }
    return n;
}
const float *vu1_batch_vert(int mesh, int b, int i)
{
    int n, q, t;
    const float *v = vu1_batch_verts(mesh, b, &n, &q, &t);
    return v ? v + i * 16 : 0;
}
int vu1_room(int qw) { (void)qw; return vprof(); }

/* ---------- desenho (VUDRAW): recorte da VU1, sem descarte de face traseira ---------- */
static int vu_inside(float x, float y, float z)
{
    float g = 1600.0f * z;                 /* GUARD do microprograma */
    return z > cam_near && fabsf(x) * cam_fx < g && fabsf(y) * cam_fy < g;
}
static void draw_batch(const HMesh *m, int b, const float *M)
{
    const float *tt = M == begin_mat ? begin_t : 0;
    const HBatch *hb = &m->batches[b];
    const float *v0 = m->verts + hb->start * 16;
    int i, t;
    float na = r_night_amount(), nk = 1.0f / (1.0f - (na < 0.9f ? na : 0.9f));      /* a luz somada passa pela tinta da noite */
    host_dens = hb->tex == TX_ROCK || hb->tex == TX_SNOW ? m->dens[1] : hb->tex <= TX_SAND ? m->dens[0] : 0.0f;
    for (i = 0; i < hb->nverts; i += 3 + hb->quad)
        for (t = 0; t <= hb->quad; t++) {
            static const unsigned char tq[2][3] = { { 0, 1, 2 }, { 2, 1, 3 } };  /* faixa 1 0 2 3 */
            VV vv[3];
            int q, fora = 0;
            for (q = 0; q < 3; q++) {
                const float *v = v0 + (i + (hb->quad ? tq[t][q] : q)) * 16;
                VV *o = &vv[q];
                o->x = M[0] * v[0] + M[1] * v[1] + M[2] * v[2] + M[3];
                o->y = M[4] * v[0] + M[5] * v[1] + M[6] * v[2] + M[7];
                o->z = M[8] * v[0] + M[9] * v[1] + M[10] * v[2] + M[11];
                o->r = v[8]; o->g = v[9]; o->b = v[10];
                if (tt && tt[3] > 0.0f) { o->r += (tt[0] - o->r) * tt[3]; o->g += (tt[1] - o->g) * tt[3]; o->b += (tt[2] - o->b) * tt[3]; }
                if (hb->tex) { o->r += v[4] * nk; o->g += v[5] * nk; o->b += v[6] * nk; o->u = v[12]; o->v = v[13]; }
                else o->u = o->v = 0.0f;
                r_vv_prep(o);
                if (!vu_inside(o->x, o->y, o->z)) fora = 1;
            }
            if (fora) continue;            /* a VU1 larga o triangulo inteiro */
            /* o GS nao descarta face traseira; o EE sim, entao vai nos dois sentidos
               e so o da frente desenha */
            if (hb->tex) {
                r_tri_view_tex(&vv[0], &vv[1], &vv[2], hb->tex);
                r_tri_view_tex(&vv[0], &vv[2], &vv[1], hb->tex);
            } else {
                r_tri_view(&vv[0], &vv[1], &vv[2]);
                r_tri_view(&vv[0], &vv[2], &vv[1]);
            }
        }
    host_dens = 0.0f;
}
static const HMesh *mesh_of(int mesh)
{
    return vdraw() && mesh >= 0 && mesh < nmeshes && meshes[mesh].used ? &meshes[mesh] : 0;
}
/* VUCONFERE=1: no PS2 a VU1 desenha enquanto o EE monta o resto do quadro, entao uma malha (ou as matrizes de alguem) nao pode mudar depois de entrar
   na fila. Aqui cada uma leva um resumo na hora do desenho, conferido no comeco do quadro seguinte (depois do trabalho de fundo) */
static struct { int mesh, ger; unsigned h; const char *onde; } conf[8192];
static int n_conf = -1, conf_ruins, conf_soltas; static long conf_vistas;
static unsigned resumo(const void *p, size_t n)
{
    const unsigned *w = (const unsigned *)p;
    unsigned h = 2166136261u;
    for (n /= 4; n; n--) { h ^= *w++; h *= 16777619u; h ^= h >> 13; }
    return h;
}
extern const char *volatile plat_where_game;
static unsigned conf_malha(const HMesh *m)
{
    unsigned h = resumo(m->verts, (size_t)m->nverts * 64);
    int b;
    for (b = 0; b < m->nb; b++) h = h * 31u + (unsigned)m->batches[b].tex;
    return h;
}
static void confere_poe(int mesh)
{
    const HMesh *m = mesh_of(mesh);
    int i;
    if (n_conf < 0) n_conf = getenv("VUCONFERE") ? 0 : 1 << 20;
    if (!m || n_conf >= 8192) return;
    for (i = 0; i < n_conf; i++) if (conf[i].mesh == mesh) return;
    conf[n_conf].mesh = mesh; conf[n_conf].ger = m->ger; conf[n_conf].onde = plat_where_game; conf[n_conf++].h = conf_malha(m);
}
static void confere(void)
{
    int i;
    if (n_conf < 0 || n_conf > 8192) return;
    for (i = 0; i < n_conf; i++) {
        const HMesh *m = mesh_of(conf[i].mesh);
        conf_vistas++;
        if (!m || m->ger != conf[i].ger) { conf_soltas++; continue; }
        if (conf_malha(m) != conf[i].h && conf_ruins++ < 20) fprintf(stderr, "VUCONFERE: a malha %d mudou depois de desenhada (%s)\n", conf[i].mesh, conf[i].onde);
    }
    n_conf = 0;
}
static void confere_fim(void) __attribute__((destructor));
static void confere_fim(void) { if (getenv("VUCONFERE")) fprintf(stderr, "VUCONFERE: %ld conferidas, %d mudancas, %d malhas soltas no quadro em que foram desenhadas\n", conf_vistas, conf_ruins, conf_soltas); }
long vu1_host_batches, vu1_host_tris;
void vu1_draw_static(int mesh)
{
    const HMesh *m = mesh_of(mesh);
    int b;
    confere_poe(mesh);
    if (m) for (b = 0; b < m->nb; b++) draw_batch(m, b, cam_view);
}
void vu1_mesh_density(float chao, float rocha) { build_dens[0] = chao; build_dens[1] = rocha; }
void vu1_begin_static(void) { memcpy(begin_mat, cam_view, sizeof(begin_mat)); begin_t[3] = 0.0f; begin_ok = 1; }
static HMesh imm_m; static HBatch imm_b; static float imm_v[4][16], imm_o[3], imm_e; static int imm_n;
void vu1_imm_begin(int tex, float x, float y, float z, float esc)
{
    imm_m.batches = &imm_b; imm_m.verts = &imm_v[0][0]; imm_b.start = 0; imm_b.nverts = 4; imm_b.quad = 1; imm_b.tex = tex; imm_n = 0;
    imm_o[0] = x; imm_o[1] = y; imm_o[2] = z; imm_e = esc;
}
void vu1_imm_vertex(float x, float y, float z, float r, float g, float b, float u, float v)
{
    float *d = imm_v[strip4[imm_n]];
    unsigned char blk[COMP_QW(1) * 16];
    memset(d, 0, 16 * sizeof(float));
    d[0] = x; d[1] = y; d[2] = z; d[8] = r; d[9] = g; d[10] = b; d[12] = u; d[13] = v;
    comp_put(blk, 1, 0, d, imm_o, 1.0f / imm_e); comp_get(blk, 1, 0, d, imm_o, imm_e);
    if (++imm_n == 4) { imm_n = 0; if (vdraw()) draw_batch(&imm_m, 0, cam_view); }
}
void vu1_imm_end(void) {}
void vu1_set_cam_pos(float x, float y, float z) { (void)x; (void)y; (void)z; }
void vu1_set_fog(float a, float b) { (void)a; (void)b; }
void vu1_draw_batch(int mesh, int b)
{
    const HMesh *m = mesh_of(mesh);
    confere_poe(mesh);
    if (m && begin_ok && b >= 0 && b < m->nb) draw_batch(m, b, begin_mat);
}
/* bloco com a luz, a tinta e os ossos de um personagem (vale ate o fim do quadro) */
typedef struct { int n; float kd, t[4], noite[4]; float m[VU1_MAX_BONES][12]; } HBloco;      /* noite: a tinta na hora em que o bloco foi feito, com a luz dos lampioes na pessoa */
static HBloco blocos[VU1_ARENA_QW / 14 + 1];
static int n_blocos, bloco_qw;               /* a mesma memoria por quadro do console (arena_alloc em vu1.c) */
static const HBloco *bloco;
static float cam_luz[3];
static const HBloco *bloco_novo(const float (*bone_view)[12], int nbones, float kd, float tr, float tg, float tb, float ta)
{
    HBloco *k;
    int qw;
    if (nbones > VU1_MAX_BONES) nbones = VU1_MAX_BONES;
    qw = 9 + 4 * nbones + (nbones == 1);
    if (!bone_view || bloco_qw + qw > VU1_ARENA_QW) return 0;
    bloco_qw += qw;
    if (bloco_qw > bloco_max) bloco_max = bloco_qw;
    k = &blocos[n_blocos++];
    k->n = nbones; k->kd = kd;
    k->t[0] = tr; k->t[1] = tg; k->t[2] = tb; k->t[3] = ta;
    r_night_get(k->noite);
    memcpy(k->m, bone_view, (size_t)k->n * sizeof(k->m[0]));
    return k;
}
/* os lacos de skinning do microprograma (a noite entra em render.c, como no resto do simulador, mas com a tinta do bloco) */
static void draw_pers(const HMesh *m, int b, const HBloco *k)
{
    const HBatch *hb = &m->batches[b];
    const float *v0 = m->verts + hb->start * 16;
    Col fog = r_fog_color();
    float agora[4];
    int i, q, c;
    r_night_get(agora);
    r_set_night(col(k->noite[0], k->noite[1], k->noite[2]), k->noite[3]);
    for (i = 0; i + 3 <= hb->nverts; i += 3) {
        VV vv[3];
        int fora = 0;
        for (q = 0; q < 3; q++) {
            const float *v = v0 + (i + q) * 16, *A = k->m[(int)v[12] < k->n ? (int)v[12] : 0], *B = k->m[(int)v[13] < k->n ? (int)v[13] : 0];
            float P[3], N[3], C[3], d, L;
            VV *o = &vv[q];
            for (c = 0; c < 3; c++) {
                float a = A[c * 4] * v[0] + A[c * 4 + 1] * v[1] + A[c * 4 + 2] * v[2] + A[c * 4 + 3], z = B[c * 4] * v[0] + B[c * 4 + 1] * v[1] + B[c * 4 + 2] * v[2] + B[c * 4 + 3];
                P[c] = z + (a - z) * v[3];
                N[c] = A[c * 4] * v[4] + A[c * 4 + 1] * v[5] + A[c * 4 + 2] * v[6];
            }
            d = N[0] * cam_luz[0] + N[1] * cam_luz[1] + N[2] * cam_luz[2];
            L = v[7] + k->kd * (d > 0.0f ? d : 0.0f);
            for (c = 0; c < 3; c++) {
                float f;
                C[c] = v[8 + c] * L;
                C[c] += (k->t[c] - C[c]) * k->t[3];
                if (!hb->tex) { f = r_fog_factor(P[2]); C[c] += ((c == 0 ? fog.r : c == 1 ? fog.g : fog.b) - C[c]) * f; }
                C[c] = C[c] < 0.0f ? 0.0f : C[c] > 255.0f ? 255.0f : C[c];
            }
            o->x = P[0]; o->y = P[1]; o->z = P[2]; o->r = C[0]; o->g = C[1]; o->b = C[2];
            o->u = hb->metal ? 0.5f + 0.5f * N[0] : v[14]; o->v = hb->metal ? 0.5f - 0.5f * N[1] : v[15];
            r_vv_prep(o);
            if (!vu_inside(P[0], P[1], P[2])) fora = 1;
        }
        if (fora) continue;
        if (hb->tex) { r_tri_view_tex(&vv[0], &vv[1], &vv[2], hb->tex); r_tri_view_tex(&vv[0], &vv[2], &vv[1], hb->tex); }
        else { r_tri_view(&vv[0], &vv[1], &vv[2]); r_tri_view(&vv[0], &vv[2], &vv[1]); }
    }
    r_set_night(col(agora[0], agora[1], agora[2]), agora[3]);
}
void vu1_draw_skinned(int mesh)
{
    const HMesh *m = mesh_of(mesh);
    int b;
    if (!m || !begin_ok) return;
    confere_poe(mesh);
    if (m->pers || !m->textured) { if (bloco) for (b = 0; b < m->nb; b++) draw_pers(m, b, bloco); }      /* personagem, ou modelo so com cores */
    else for (b = 0; b < m->nb; b++) draw_batch(m, b, begin_mat);        /* cenario com textura e uma matriz so (arvore, casa, capim) */
}
void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd, float tr, float tg, float tb, float ta)
{
    begin_t[0] = tr; begin_t[1] = tg; begin_t[2] = tb; begin_t[3] = ta;
    if (bone_view) { memcpy(begin_mat, bone_view[0], sizeof(begin_mat)); begin_ok = 1; }
    bloco = bloco_novo(bone_view, nbones, kd, tr, tg, tb, ta);
}
void vu1_begin_char(const float (*bone_view)[12], int nbones, float kd, float tr, float tg, float tb, float ta) { vu1_begin_skinned(bone_view, nbones, kd, tr, tg, tb, ta); }
void vu1_frame_begin(void) { confere(); vp_fid++; begin_ok = 0; n_blocos = bloco_qw = 0; bloco = 0; }
void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy, float near_,
                    float fog_near, float fog_far, const float fog_rgb[3], const float light_view[3])
{
    (void)cx; (void)cy; (void)fog_near; (void)fog_far; (void)fog_rgb;
    memcpy(cam_luz, light_view, sizeof cam_luz);
    memcpy(cam_view, view, sizeof(cam_view));
    cam_fx = fx; cam_fy = fy; cam_near = near_;
}
void vu1_set_ambient_tint(float r, float g, float b, float amt) { (void)r; (void)g; (void)b; (void)amt; }
void vu1_mesh_lamps(int mesh, float k, float glass)
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    int b, i;
    if (!m) return;
    for (b = 0; b < m->nb; b++) {
        HBatch *hb = &m->batches[b];
        float *v = m->verts + hb->start * 16;
        if (!hb->tex) continue;
        for (i = 0; i < hb->nverts; i++, v += 16) {
            float w = v[7] * (v[7] < 0.0f ? glass : k);
            if (w == 0.0f) { v[4] = v[5] = v[6] = 0.0f; continue; }
            if (w < 0.0f) { v[4] = -w; v[5] = -w * 0.76f; v[6] = -w * 0.38f; }
            else { v[4] = w * 0.92f; v[5] = w * 0.57f; v[6] = w * 0.265f; }
        }
    }
}
int vu1_mesh_ger(int mesh)
{
    const HMesh *m = mesh_of(mesh);
    return m ? m->ger : 0;
}
int vu1_luz_lista(int mesh, const float (*L)[7], int n, LuzV *out, int max)
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    int b, k, j, i, m0 = 0;
    if (!m || !m->textured) return 0;
    for (b = 0; b < m->nb; b++) {
        HBatch *hb = &m->batches[b];
        float *v = m->verts + hb->start * 16;
        int nv = 3 + hb->quad;
        if (!hb->tex) continue;
        for (k = 0; k + nv <= hb->nverts; k += nv, v += nv * 16) {
            float w[8][4];
            int al[8];
            for (i = 0; i < n && i < 8; i++) al[i] = luz_face(v, nv, L[i], w[i]);
            for (j = 0; j < nv; j++) {
                int seg = 0;
                for (i = 0; i < n && i < 8; i++) {
                    int p = al[i] ? (int)(w[i][j] * 255.0f + 0.5f) : 0, c;
                    LuzV *o;
                    if (p <= 0) continue;
                    if (m0 >= max) return m0;
                    o = &out[m0++];
                    o->p = v + j * 16 + 4; o->w = (unsigned char)(p > 255 ? 255 : p); o->f = (unsigned char)(i | seg); seg = 128;
                    for (c = 0; c < 3; c++) o->b[c] = (unsigned char)(v[j * 16 + 4 + c] + 0.5f);
                }
            }
        }
    }
    return m0;
}
void vu1_luz_poe(const LuzV *v, int n, const unsigned char (*tab)[256][3])
{
    int i, c, s[3] = { 0, 0, 0 };
    for (i = 0; i < n; i++, v++)
        for (c = 0; c < 3; c++) {
            if (!(v->f & 128)) s[c] = v->b[c];
            if (tab) s[c] += tab[v->f & 127][v->w][c];
            ((float *)v->p)[c] = (float)(s[c] < 255 ? s[c] : 255);
        }
}
void vu1_static_dirty(void) {}
void vu1_frame_kick(void) {}
void vu1_frame_wait(void) {}
int vu1_junto = 1;
void vu1_frame_push(int min) { (void)min; }
int vu1_frame_busy(void) { return 0; }
void vu1_frame_drena(void) {}
int vu1_tri_count(void) { return 0; }
void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b)
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    float *v;
    if (!m || m->textured || vertex < 0 || vertex >= m->nverts) return;
    v = m->verts + vertex * 16;
    v[8] = r; v[9] = g; v[10] = b;
}
int vu1_frame_id(void) { return vp_fid; }
void vu1_mesh_set_pos(int mesh, int vertex, float x, float y, float z, float nx, float ny, float nz)
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    float *v;
    if (!m || vertex < 0 || vertex >= m->nverts) return;
    v = m->verts + vertex * 16;
    v[0] = x; v[1] = y; v[2] = z; v[4] = nx; v[5] = ny; v[6] = nz;
}
void vu1_mesh_set_positions(int mesh, const unsigned short *idx, const unsigned char *tri_flags,
                            const float (*p)[3], const float (*n)[3])
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    int i, k;
    if (m) for (i = 0; i < m->nverts; i++) for (k = 0; k < 3; k++) { m->verts[i * 16 + k] = p[idx[i]][k]; m->verts[i * 16 + 4 + k] = tri_flags[i / 3] & 4 ? 0.0f : n[idx[i]][k]; }
}
int vu1_stream(const void *gs_packet, int qw) { (void)gs_packet; (void)qw; return 1; }
int vu1_hang_count;
void vu1_mesh_head_tex(int mesh, int tex)
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    int b;
    if (m) for (b = 0; b < m->nb; b++) { int t = m->batches[b].tex; if (TX_IS_HAIR(tex) ? TX_IS_HAIR(t) : t == TX_HEAD || t == TX_HEADFAR) m->batches[b].tex = tex; }
}
const float *vu1_skin_block(int *qw) { *qw = 1; return (const float *)bloco; }
void vu1_skin_again(const float *blk, int qw) { (void)qw; bloco = (const HBloco *)blk; begin_ok = blk != 0; }
const float *vu1_skin_prepare(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int *qw)
{
    *qw = 1;
    return (const float *)bloco_novo(bone_view, nbones, kd, tint_r, tint_g, tint_b, tint_amt);
}
