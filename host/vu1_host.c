/* A VU1 no PC: guarda as malhas de cenario e desenha os lotes como a do PS2 (triangulo com um vertice fora da banda de guarda ou atras do
   plano de perto e largado inteiro; vertices compactos com o mesmo arredondamento), para reproduzir aqui o que so aparece no console. Os
   personagens vao pelo caminho do EE (vu1_skin_ready).
   VUPROF=1: finge uma VU1 que aceita tudo e nao desenha (mede o custo do EE e a memoria das malhas, personagens inclusive).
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
int vu1_skin_ready(void) { return vprof() && !vdraw(); }

/* memoria das malhas como no PS2 (64 bytes por vertice, mais as tags e a esfera de cada lote; as mesmas 700 vagas): plat_free_mb()
   do simulador desconta dela, entao o jogo aperta a memoria no PC como no console. MEMMAX=1 mostra o pico no fim */
#define VM_MAX 700
int vu1_fail_count;
static int vm_b[VM_MAX], vm_n;
static long vm_total, vm_peak, vm_v0;
float host_mem_mb = 18.0f;                 /* o que sobra no PS2 para as malhas: acertado pelo medidor do console */
long vu1_host_bytes(void) { return vm_total; }
static int build_comp;                      /* malha compacta: 18 bytes por vertice e as tags do lote */
static float build_org[3], build_esc;
static int vm_put(int id, long verts)
{
    long b = verts * (build_comp ? 23 : 67) + 64;
    if ((float)(vm_total + b) / 1048576.0f > host_mem_mb) { vu1_fail_count++; return 0; }
    vm_b[id] = (int)b; vm_total += b; vm_n++;
    if (vm_total > vm_peak) vm_peak = vm_total;
    return 1;
}
static void vm_drop(int id) { if (id >= 0 && id < VM_MAX && vm_b[id]) { vm_total -= vm_b[id]; vm_b[id] = 0; vm_n--; } }
static void vm_fim(void) __attribute__((destructor));
static void vm_fim(void) { if (getenv("MEMMAX")) fprintf(stderr, "MALHAS %d  %.2f MB  pico %.2f MB  falhas %d\n", vm_n, vm_total / 1048576.0, vm_peak / 1048576.0, vu1_fail_count);
    if (getenv("MEMLISTA")) { int i; for (i = 0; i < VM_MAX; i++) if (vm_b[i]) fprintf(stderr, "M %d %d\n", i, (vm_b[i] - 64) / 67 / 3); } }

/* ---------- malhas guardadas (VUDRAW) ---------- */
#define KIND_QUAD 0x40
typedef struct { int start, nverts, quad, tex; float sph[4]; } HBatch;
typedef struct {
    float *verts;          /* 16 floats por vertice, na ordem dos lotes (quad: 1 0 2 3) */
    HBatch *batches;
    int nb, nverts, textured, used;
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
    free(m->verts); free(m->batches);
    memset(m, 0, sizeof(*m));
}
static void build_drop(void)
{
    free(build_kind); free(build_dst); free(build_buf);
    build_kind = 0; build_dst = 0; build_buf = 0;
    if (build_slot >= 0 && build_slot < nmeshes) mesh_clear(&meshes[build_slot]);
    build_slot = -1; build_n = build_ntri = build_t = build_k = 0;
    build_comp = 0;
}
void vu1_mesh_compact(float x, float y, float z, float esc)
{
    build_comp = 1; build_org[0] = x; build_org[1] = y; build_org[2] = z; build_esc = esc;
}
static int build_start(int max_verts, int copy)
{
    build_drop();
    build_dens[0] = build_dens[1] = 0.0f;
    build_copy = copy;
    build_max = max_verts;
    vm_v0 = vp_verts;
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
    if (vdraw() && build_kind && !build_copy && build_ntri * 3 < build_max)
        build_kind[build_ntri++] = (unsigned char)kind;
}
void vu1_mesh_quad(int kind) { vu1_mesh_tri(kind | KIND_QUAD); vu1_mesh_tri(kind | KIND_QUAD); }
int vu1_tex_static(int tex) { return tex; }
int vu1_tex_metal(int tex) { (void)tex; return 0; }
int vu1_tex_fit(int tex) { (void)tex; return 0; }

/* triangulos por lote, como no PS2 (vu1.c: BATCH_VERTS/TEX/QUAD) */
static int kind_per(int kind) { return !kind ? 20 : (kind & KIND_QUAD) ? 26 : 17; }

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
    m->nb = nb; m->dens[0] = build_dens[0]; m->dens[1] = build_dens[1];
    for (t = b = 0; t < 256; t++) {
        int per = kind_per(t), left = cnt[t], seen = 0;
        if (t && cnt[t]) m->textured = 1;
        while (left > 0) {
            int n = left < per ? left : per, q;
            HBatch *hb = &m->batches[b++];
            hb->start = voff;
            hb->quad = (t & KIND_QUAD) != 0;
            hb->tex = t & 0x3f;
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

/* onde vai o proximo vertice */
static float *build_next(int kind)
{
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
        int quad = (build_kind[build_t] & KIND_QUAD) != 0;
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
    (void)tex;
    build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, 0);
}
void vu1_mesh_vertex_skin_tex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                              float r, float g, float b, int bone0, int bone1, float u, float v, int tex)
{
    float *d;
    (void)tex;
    d = build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, 0);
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
        return slot < VM_MAX && vm_put(slot, vp_verts - vm_v0) ? slot : -1;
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
    if (slot >= VM_MAX || !vm_put(slot, m->nverts)) { build_drop(); return -1; }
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
long vu1_host_batches, vu1_host_tris;
void vu1_draw_static(int mesh)
{
    const HMesh *m = mesh_of(mesh);
    int b;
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
    if (m && begin_ok && b >= 0 && b < m->nb) draw_batch(m, b, begin_mat);
}
void vu1_draw_skinned(int mesh)
{
    const HMesh *m = mesh_of(mesh);
    int b;
    /* cenario com textura e uma matriz so (arvore, casa, capim): desenha.
       Personagem (skinning de verdade) fica de fora da simulacao. */
    if (m && begin_ok && m->textured)
        for (b = 0; b < m->nb; b++) draw_batch(m, b, begin_mat);
}
void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd, float tr, float tg, float tb, float ta)
{
    (void)nbones; (void)kd;
    begin_t[0] = tr; begin_t[1] = tg; begin_t[2] = tb; begin_t[3] = ta;
    if (bone_view) { memcpy(begin_mat, bone_view[0], sizeof(begin_mat)); begin_ok = 1; }
}
void vu1_frame_begin(void) { vp_fid++; begin_ok = 0; }
void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy, float near_,
                    float fog_near, float fog_far, const float fog_rgb[3], const float light_view[3])
{
    (void)cx; (void)cy; (void)fog_near; (void)fog_far; (void)fog_rgb; (void)light_view;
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
void vu1_mesh_light_add(int mesh, const float L[7])
{
    HMesh *m = (HMesh *)mesh_of(mesh);
    int b, k, j, c;
    if (!m || !m->textured) return;
    for (b = 0; b < m->nb; b++) {
        HBatch *hb = &m->batches[b];
        const float *sp = hb->sph;
        float dx = sp[0] - L[0], dy = sp[1] - L[1], dz = sp[2] - L[2], rr = L[3] + sp[3], *v = m->verts + hb->start * 16;
        int nv = 3 + hb->quad;
        if (!hb->tex || dx * dx + dy * dy + dz * dz > rr * rr) continue;
        for (k = 0; k + nv <= hb->nverts; k += nv, v += nv * 16) {
            const float *a0 = nv == 4 ? v + 16 : v, *a1 = nv == 4 ? v + 32 : v + 16, *b0 = v, *b1 = nv == 4 ? v + 48 : v + 32;
            float ax = a1[0] - a0[0], ay = a1[1] - a0[1], az = a1[2] - a0[2], bx = b1[0] - b0[0], by = b1[1] - b0[1], bz = b1[2] - b0[2];
            float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx, nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl < 1e-8f) continue;
            nx /= nl; ny /= nl; nz /= nl;
            for (j = 0; j < nv; j++) {
                float *q = v + j * 16, ex = L[0] - q[0], ey = L[1] - q[1], ez = L[2] - q[2], d = sqrtf(ex * ex + ey * ey + ez * ez), w;
                if (d >= L[3]) continue;
                w = 1.0f - d / L[3]; w *= w * (d > 1e-4f ? 0.5f + 0.5f * (nx * ex + ny * ey + nz * ez) / d : 1.0f);
                for (c = 0; c < 3; c++) q[4 + c] = fminf(q[4 + c] + w * L[4 + c], 255.0f);
            }
        }
    }
}
void vu1_static_dirty(void) {}
void vu1_frame_kick(void) {}
void vu1_frame_wait(void) {}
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
{ (void)mesh; (void)idx; (void)tri_flags; (void)p; (void)n; }
int vu1_stream(const void *gs_packet, int qw) { (void)gs_packet; (void)qw; return 1; }
int vu1_hang_count;
void vu1_mesh_head_tex(int mesh, int tex) { (void)mesh; (void)tex; }
const float *vu1_skin_block(int *qw) { *qw = 0; return 0; }
void vu1_skin_again(const float *blk, int qw) { (void)blk; (void)qw; }
const float *vu1_skin_prepare(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int *qw)
{ (void)bone_view; (void)nbones; (void)kd; (void)tint_r; (void)tint_g; (void)tint_b; (void)tint_amt; *qw = 0; return 0; }
