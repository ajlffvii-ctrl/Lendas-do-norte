/* Usado por tools/vu_check_pers.py e tools/vu_check_cena.py: compila o src/vu1.c de verdade no PC (com cabecalhos do PS2SDK de mentira), monta malhas
   ao acaso (de personagem, ou com "cena" de cenario) e grava o que vai para a VU1 (o bloco com as constantes e as matrizes e os lotes, byte por byte),
   junto com os vertices originais e os numeros da camera */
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
void packet2_utils_vu_add_unpack_data(packet2_t *p, u32 dest, void *d, u32 qw, int tops) { (void)p; if (!tops) { memcpy(bloco + dest * 4, d, qw * 16); if ((int)(dest + qw) > bloco_qw) bloco_qw = (int)(dest + qw); } else { p->ch[p->n].p = d; p->ch[p->n++].qw = -(int)qw; } }      /* negativo: qwords soltos, no buffer da vez */
unsigned long long plat_tex0(int tex) { return 0x1234500000ull + (unsigned long long)tex; }
int plat_tex_regs(int tex, unsigned long long r[3]) { r[0] = 0xaaaa0000ull + tex; r[1] = 0xbbbb0000ull + tex; r[2] = 0xcccc0000ull + tex; return 1; }
void plat_gpu_reset(void) {}
void SyncDCache(void *a, void *b) { (void)a; (void)b; }
void FlushCache(int a) { (void)a; }
int dma_channel_send_chain(int c, void *d, int q, int f, int s) { (void)c; (void)d; (void)q; (void)f; (void)s; return 0; }
int plat_gs_livre(void) { return 0; }
int plat_gpu_resets;

static unsigned sd = 1;
static float rf(float a, float b) { sd = sd * 1103515245u + 12345u; return a + (b - a) * (float)((sd >> 8) & 0xffff) / 65535.0f; }
static void wi(int v) { fwrite(&v, 4, 1, saida); }
static void wf(float v) { fwrite(&v, 4, 1, saida); }
static void poe_lotes(int mesh)
{
    packet2_t *c = meshes[mesh].chain;
    int i;
    wi(bloco_qw); fwrite(bloco, 16, (size_t)bloco_qw, saida);
    wi((int)c->n);
    for (i = 0; i < (int)c->n; i++) { int q = c->ch[i].qw; wi(q); fwrite(c->ch[i].p, 16, (size_t)(q < 0 ? -q : q), saida); }
}

/* cenario: malhas paradas no mundo ou de um modelo, compactas ou nao, com triangulos e quadrilateros, a noite e com lampioes */
static int cena(void)
{
    int teste, i, k, q;
    for (teste = 0; teste < 48; teste++) {
        int comp = teste % 3 != 2, modelo = teste >> 1 & 1, nf = teste < 6 ? 26 : 1 + (int)rf(0, 60), mesh, quad[128], tex[128], nt = 0;
        float a, b, view[12], cam[3], fog[3] = { 150, 160, 170 }, luz[3] = { 0.3f, 0.8f, -0.5f }, V[512][9], ox = modelo ? 0.0f : 1700.0f + rf(-50, 50), oz = modelo ? 0.0f : 300.0f + rf(-50, 50), fa, fb, am = teste % 4 == 3 ? rf(0.1f, 0.8f) : 0.0f;
        sd = 5000u + (unsigned)teste * 91u; rf(0, 1);
        a = rf(-3, 3); b = rf(-0.6f, 0.6f);
        cam[0] = ox + rf(-20, 20); cam[1] = rf(2, 12); cam[2] = oz + rf(-20, 20);
        {   /* camera: giro em y e inclinacao; linhas direita, cima, frente */
            float R[9] = { cosf(a), 0, -sinf(a), -sinf(a) * sinf(b), cosf(b), -cosf(a) * sinf(b), sinf(a) * cosf(b), sinf(b), cosf(a) * cosf(b) };
            for (i = 0; i < 3; i++) { for (k = 0; k < 3; k++) view[i * 4 + k] = R[i * 3 + k]; view[i * 4 + 3] = -(R[i * 3] * cam[0] + R[i * 3 + 1] * cam[1] + R[i * 3 + 2] * cam[2]); }
        }
        vu1_frame_begin();
        vu1_set_camera(view, 457, 427, 320, 224, 0.25f, 40, 90, fog, luz);
        vu1_set_cam_pos(cam[0], cam[1], cam[2]);
        fa = rf(-0.5f, 0.1f); fb = rf(0.0005f, 0.02f);
        vu1_set_fog(fa, fb);
        vu1_set_ambient_tint(20, 30, 70, am);
        for (i = 0; i < nf; i++) { quad[i] = teste % 2 ? 1 : rf(0, 1) < 0.5f; tex[i] = teste % 5 == 4 && !comp ? 0 : rf(0, 1) < 0.5f ? 3 : 5; if (!tex[i]) quad[i] = 0; nt += 1 + quad[i]; }
        if (!vu1_mesh_begin2(nt)) return 3;
        if (comp) vu1_mesh_compact(ox, 0.0f, oz, modelo ? 1.0f / 2048.0f : 1.0f / 256.0f);
        for (i = 0; i < nf; i++) if (quad[i]) vu1_mesh_quad(vu1_tex_static(tex[i])); else vu1_mesh_tri(vu1_tex_static(tex[i]));
        if (!vu1_mesh_layout()) return 4;
        for (i = q = 0; i < nf; i++) {
            float cx = ox + rf(-12, 12), cz = oz + rf(-12, 12), cy = rf(-3, 3);
            for (k = 0; k < 3 + quad[i]; k++, q++) {
                float *v = V[q];
                v[0] = cx + rf(-3, 3); v[1] = cy + rf(-3, 3); v[2] = cz + rf(-3, 3);
                v[3] = floorf(rf(0, 255)); v[4] = floorf(rf(0, 255)); v[5] = floorf(rf(0, 255)); v[6] = rf(-4, 4); v[7] = rf(-4, 4); v[8] = tex[i] && rf(0, 1) < 0.4f ? rf(1, 200) : 0.0f;
                vu1_mesh_vertex_lamp(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], tex[i], v[8]);
            }
        }
        mesh = vu1_mesh_end();
        if (mesh < 0) return 5;
        vu1_mesh_lamps(mesh, 0.9f, 1.0f);
        bloco_qw = 0;
        if (modelo) { float MV[12]; memcpy(MV, view, sizeof MV); vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 120, 60, 20, teste % 8 == 3 ? 0.25f : 0.0f); } else vu1_draw_static(mesh);
        wi(nf); wi(comp); wi(modelo); for (i = 0; i < nf; i++) { wi(quad[i]); wi(tex[i]); }
        fwrite(V, sizeof V[0], (size_t)q, saida); fwrite(view, 4, 12, saida);
        wf(fa); wf(fb); wf(am); wf(modelo && teste % 8 == 3 ? 0.25f : 0.0f); wf(modelo ? 1.0f / 2048.0f : 1.0f / 256.0f);
        poe_lotes(mesh);
        vu1_mesh_free(mesh);
    }
    wi(0);
    return 0;
}

int main(int argc, char **argv)
{
    int teste, i, k;
    saida = fopen(argv[1], "wb");
    vu1_init();
    ready = 1;
    if (argc > 2) { i = cena(); fclose(saida); return i; }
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
        wf(teste % 4 ? 0.0f : 0.5f); wf(teste % 3 ? 0.0f : 0.3f);      /* quanto de noite (20 30 70) e da tinta dele (200 40 40) */
        poe_lotes(mesh);
        vu1_mesh_free(mesh);
    }
    wi(0);
    fclose(saida);
    return 0;
}
