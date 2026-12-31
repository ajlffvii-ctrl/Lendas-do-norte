/* Usado por tools/vu_check_pers.py: compila o src/vu1.c de verdade no PC (com cabecalhos do PS2SDK de mentira), monta malhas de personagem ao acaso e
   grava o que vai para a VU1 (o bloco com os ossos e os lotes, byte por byte), junto com os vertices originais */
#include <stdio.h>
#include <stdlib.h>
#include "vu1.c"

u32 VU1Lendas_CodeStart, VU1Lendas_CodeEnd;
FILE *saida;
static float bloco[272 * 4]; static int bloco_qw;

/* o que vu1.c usa do SDK e da plataforma */
packet2_t *packet2_create(u32 qw, int t, int m, int tte) { packet2_t *p = calloc(1, sizeof *p); (void)t; (void)m; (void)tte; p->max_qwords_count = qw; p->base = calloc(qw, 16); p->ch = calloc(qw * 4 + 8, sizeof(p->ch[0])); return p; }
void packet2_free(packet2_t *p) { free(p->base); free(p->ch); free(p); }
void packet2_reset(packet2_t *p, int c) { (void)c; p->n = 0; }
int packet2_get_qw_count(packet2_t *p) { return (int)p->n; }
void packet2_chain_ref(packet2_t *p, const void *d, u32 qw, int a, int b, int c) { (void)a; (void)b; (void)c; p->ch[p->n].p = d; p->ch[p->n++].qw = (int)qw; }
void packet2_chain_call(packet2_t *p, const void *d, int a, int b, int c) { (void)p; (void)d; (void)a; (void)b; (void)c; }
void packet2_utils_vu_add_unpack_data(packet2_t *p, u32 dest, void *d, u32 qw, int tops) { (void)p; if (!tops) { memcpy(bloco + dest * 4, d, qw * 16); if ((int)(dest + qw) > bloco_qw) bloco_qw = (int)(dest + qw); } else { fprintf(stderr, "lote no formato antigo\n"); exit(2); } }
unsigned long long plat_tex0(int tex) { return 0x1234500000ull + (unsigned long long)tex; }
int plat_tex_regs(int tex, unsigned long long r[3]) { r[0] = 0xaaaa0000ull + tex; r[1] = 0xbbbb0000ull + tex; r[2] = 0xcccc0000ull + tex; return 1; }
void plat_gpu_reset(void) {}
void SyncDCache(void *a, void *b) { (void)a; (void)b; }
int plat_gpu_resets;

static unsigned sd = 1;
static float rf(float a, float b) { sd = sd * 1103515245u + 12345u; return a + (b - a) * (float)((sd >> 8) & 0xffff) / 65535.0f; }
static void wi(int v) { fwrite(&v, 4, 1, saida); }

int main(int argc, char **argv)
{
    int teste, i, k;
    saida = fopen(argv[1], "wb");
    vu1_init();
    ready = 1;
    for (teste = 0; teste < 60; teste++) {
        int nt = teste < 3 ? 17 : 1 + (int)rf(0, 90), nb = 2 + (int)rf(0, 62), mesh, b, kinds[128];
        float view[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }, fog[3] = { 150, 160, 170 }, luz[3] = { 0.3f, 0.8f, -0.5f }, M[65][12], V[128 * 3][16], l;
        sd = 1000u + (unsigned)teste * 77u; rf(0, 1);
        l = sqrtf(luz[0] * luz[0] + luz[1] * luz[1] + luz[2] * luz[2]); for (k = 0; k < 3; k++) luz[k] /= l;
        vu1_frame_begin();
        vu1_set_camera(view, 300, 260, 320, 224, 0.25f, 40, 90, fog, luz);
        vu1_set_ambient_tint(20, 30, 70, teste % 4 ? 0.0f : 0.5f);
        float lx = rf(-4, 4), ly = rf(-2, 2), lz = rf(1.5f, 60);
        for (b = 0; b < nb; b++) {               /* giro qualquer; o corpo na frente da camera, com os ossos a menos de 1 m uns dos outros */
            float a = rf(-3, 3), c = rf(-3, 3), ca = cosf(a), sa = sinf(a), cc = cosf(c), sc = sinf(c), e = 1.0f;
            float R[12] = { ca * e, sa * sc * e, sa * cc * e, lx + rf(-0.5f, 0.5f), 0, cc * e, -sc * e, ly + rf(-0.5f, 0.5f), -sa * e, ca * sc * e, ca * cc * e, lz + rf(-0.5f, 0.5f) };
            memcpy(M[b], R, sizeof R);
        }
        for (i = 0; i < nt; i++) kinds[i] = teste % 5 == 4 ? (int)rf(0, 2.99f) : teste % 3;      /* 0 cor, 1 roupa, 2 reflexo */
        if (!vu1_mesh_begin2(nt)) return 3;
        vu1_mesh_char();
        for (i = 0; i < nt; i++) vu1_mesh_tri(kinds[i] == 0 ? 0 : kinds[i] == 1 ? vu1_tex_fit(TX_NPC) : vu1_tex_metal(TX_METAL));
        if (!vu1_mesh_layout()) return 4;
        for (i = 0; i < nt * 3; i++) {
            float *v = V[i], q = 0;
            for (k = 0; k < 3; k++) v[k] = rf(-1.9f, 1.9f);
            if (teste % 7 == 6 && rf(0, 1) < 0.3f) v[2] = -1.95f;
            v[3] = rf(0, 1) < 0.3f ? 1.0f : rf(0, 1);
            for (k = 4; k < 7; k++) { v[k] = rf(-1, 1); q += v[k] * v[k]; }
            q = 1.0f / sqrtf(q + 1e-6f); for (k = 4; k < 7; k++) v[k] *= q;
            v[7] = rf(0, 1) < 0.2f ? 1.0f : 0.5625f;
            for (k = 8; k < 11; k++) v[k] = floorf(rf(0, 255));
            v[11] = (float)(int)rf(0, (float)nb - 0.01f); v[12] = (float)(int)rf(0, (float)nb - 0.01f);
            v[13] = rf(0, 1); v[14] = rf(0, 1); v[15] = 0;
            if (teste & 1) {                     /* como em skin.c: o triangulo inteiro, ja empacotado, direto no lote */
                static PkV t[3];
                unsigned char mini[512];
                memset(mini, 0, sizeof mini);
                csk_put(mini, CSK_ROUPA, 1, 0, v, v[13], v[14], CSK_OSSO((int)v[11]), CSK_OSSO((int)v[12]));
                memcpy(&t[i % 3].w[0], mini + CSK_P(CSK_ROUPA), 8); memcpy(&t[i % 3].w[2], mini + CSK_N(CSK_ROUPA, 1), 4);
                memcpy(&t[i % 3].w[3], mini + CSK_C(CSK_ROUPA, 1), 4); memcpy(&t[i % 3].w[4], mini + CSK_T(CSK_ROUPA, 1), 8);
                if (i % 3 == 2) { unsigned char *blk; int tp, n, w = vu1_char_tri(&blk, &tp, &n); if (w < 0) return 6; csk_poe(blk, tp, n, w, &t[0], &t[1], &t[2]); }
            }
            else if (kinds[i / 3] == 0) vu1_mesh_vertex(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], (int)v[11], (int)v[12]);
            else if (kinds[i / 3] == 1) vu1_mesh_vertex_skin_tex(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], (int)v[11], (int)v[12], v[13], v[14], TX_NPC);
            else vu1_mesh_vertex_metal(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], (int)v[11], (int)v[12], TX_METAL);
        }
        mesh = vu1_mesh_end();
        if (mesh < 0) return 5;
        if (teste % 15 == 0) {                   /* troca de cor numa malha so com cores (vu_recolor) */
            for (i = 0; i < nt * 3; i++) { for (k = 8; k < 11; k++) V[i][k] = floorf(rf(0, 255)); vu1_mesh_set_color(mesh, i, V[i][8], V[i][9], V[i][10]); }
        }
        if (teste % 3 == 1) vu1_mesh_head_tex(mesh, TX_HEAD);      /* nao e malha de cabeca: nada pode mudar */
        bloco_qw = 0;
        vu1_begin_char((const float (*)[12])M, nb, 0.62f, 200, 40, 40, teste % 3 ? 0.0f : 0.3f);
        wi(nt); wi(nb); for (i = 0; i < nt; i++) wi(kinds[i]);
        fwrite(V, 64, (size_t)nt * 3, saida); fwrite(M, 48, (size_t)nb, saida);
        wi(bloco_qw); fwrite(bloco, 16, (size_t)bloco_qw, saida);
        { packet2_t *c = meshes[mesh].chain; wi((int)c->n); for (i = 0; i < (int)c->n; i++) { wi(c->ch[i].qw); fwrite(c->ch[i].p, 16, (size_t)c->ch[i].qw, saida); } }
        vu1_mesh_free(mesh);
    }
    wi(0);
    fclose(saida);
    (void)argc;
    return 0;
}
