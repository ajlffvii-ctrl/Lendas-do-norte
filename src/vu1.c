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
#include "vu1_comp.h"

extern u32 VU1Lendas_CodeStart __attribute__((section(".vudata")));
extern u32 VU1Lendas_CodeEnd __attribute__((section(".vudata")));

#define VU_BUF_BASE   272
#define VU_BUF_SIZE   376
/* a entrada de um lote ocupa ate 215 qwords do buffer e a saida comeca sempre em 215 (SAIDA em tools/vu_gen.py): o lote seguinte pode ser escrito
   enquanto o GS ainda le a saida do anterior */
#define BATCH_VERTS   51          /* so com a cor: 2 + 4*51 de entrada, 1 + 2*51 de saida */
#define BATCH_TEX     51          /* com textura: ate 7 + 4*51 de entrada, 5 + 3*51 de saida */
#define BATCH_QUAD    52          /* quadrilateros com textura: ate 7 + 4*52 = 215 de entrada, 5 + 3*52 = 161 de saida: 376 */
#define KIND_QUAD     0x40        /* dois triangulos seguidos que formam um quadrilatero: 4 vertices em vez de 6 */
#define IS_QUAD(kind) (((kind) & (KIND_QUAD | 0x80)) == KIND_QUAD)
#define CONST_QW      9
#define MAX_MESHES    700
#define GUARD         1600.0f      /* meia banda de guarda, em pixels */
#define ZMAX          16777215.0f

typedef struct {
    packet2_t *chain;      /* cadeia DMA estatica: unpack + mscal por lote, termina em RET */
    float *data;           /* primeiro bloco dos lotes: cabecalho + GIFtag + vertices (ver mesh_layout) */
    int nverts;
    int textured;          /* tem lotes com textura (vertices reordenados por textura) */
    int nb;                /* lotes */
    float *sph;            /* por lote: centro (x, y, z) e raio, no espaco do modelo */
    int *bdata;            /* por lote: inicio (qwords contados de data), qwords, textura, triangulos */
    int comp;              /* lotes com textura em vertices compactos (vu1_comp.h) */
    int pers;              /* personagem: todos os lotes no vertice de 24 bytes (CSK, vu1_comp.h) */
    float org[3], esc;     /* deles: origem e tamanho da unidade das posicoes */
    int ger;               /* numero da montagem */
    int quadro;            /* ultimo quadro em que entrou na fila de desenho */
    int morta;             /* solta no quadro em que foi desenhada: a memoria sai no comeco do proximo (ver vu1_mesh_free) */
} VuMesh;

static VuMesh meshes[MAX_MESHES];
static int nmeshes;
static int ready, enabled;

/* malha em construcao */
static int lodk_chao = -1, lodk_rocha = -1;      /* K do mipmap do chao e da pedra na malha em montagem (vu1_mesh_density); -1 = o de cada textura */
static int imm_qw;                 /* quanto do buffer do modo imediato ja foi usado neste quadro */
static const float *skin_blk;      /* matrizes do personagem atual, na memoria do quadro */
static int skin_qw;
static float *build_buf;           /* vertices na ordem em que chegam (so na montagem com copia) */
static unsigned char *build_tex;   /* textura de cada triangulo */
typedef struct { float *p; unsigned short n, i; } BDst;     /* compacto: comeco do lote, vertices dele e o primeiro do triangulo; comum: o vertice (n = 0) */
static BDst *build_dst;            /* lugar de cada triangulo na malha pronta */
static int *build_ord;             /* triangulos na ordem dos lotes */
static int build_n, build_max;     /* vertices recebidos e maximo */
static int build_ntri;             /* duas passadas: triangulos anunciados na primeira */
static int build_t, build_k;       /* duas passadas: triangulo e vertice (dentro da face) que chega agora */
static int build_slot = -1;
static int build_comp;             /* malha compacta: origem, escala e o inverso dela */
static int build_pers;             /* malha de personagem (vu1_mesh_char) */
static float build_org[3], build_esc, build_inv;

/* quadro */
static packet2_t *frame_pk;
#define ARENA_FLOATS (VU1_ARENA_QW * 4)
static float arena[ARENA_FLOATS] __attribute__((aligned(64)));
static int in_flight, frame_id;
/* ---- a VU1 desenha enquanto o EE monta o resto do quadro ----
   A cadeia DMA do quadro vai em pedacos, cada um fechado com END: quando a VIF1 fica sem nada para receber (e o GS ja acabou o fundo da tela, que vai
   pelo GIF), segue o que o EE tiver montado ate ali. Para a VIF1 e a VU1 da no mesmo que um envio so. Em serie (vu1_junto = 0) vai tudo no fim,
   e o quadro leva a soma dos dois tempos em vez do maior */
int vu1_junto = 1;
#define PEDACO 500                 /* triangulos: menos do que isso nao paga o envio (gravar o cache de dados do EE) */
#ifndef VIF1_OCUPADA               /* (o simulador da VU1 no PC poe a dele: host/vu1_emu.c) */
#define VIF1_OCUPADA (*(volatile u32 *)0x10009000 & 0x100)
#endif
#define EMPURRA() do { if (frame_tris - seg_tris >= PEDACO) vu1_frame_push(PEDACO); } while (0)
static qword_t *seg;               /* comeco do que ainda nao foi mandado */
static int seg_tris, seg_pend;     /* triangulos ate ele; o ultimo pedaco ja esta fechado e espera a vez */
static int arena_qw;
static float consts[CONST_QW * 4] __attribute__((aligned(16)));
static int static_set, frame_tris, kicked, skin_ok;       /* static_set: 1 = matriz do mundo, 2 = a das malhas compactas */
static float static_view[12], static_cam[3];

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

#define SEG_QW   2048      /* tamanho de um bloco de lotes (32 KB) */
#define SEG_HEAD 4         /* floats no comeco do bloco: o elo para o seguinte */

static void mesh_drop(VuMesh *m)
{
    float *p = m->data ? m->data - SEG_HEAD : 0;
    while (p) { float *nx = *(float **)p; free(p); p = nx; }
    m->data = 0;
    if (m->chain) packet2_free(m->chain);
    m->chain = 0;
    free(m->sph); free(m->bdata);
    m->sph = 0; m->bdata = 0;
    m->nb = 0; m->nverts = 0;
}

/* libera uma malha (equipamento que saiu, pedaco do chao que ficou longe); a vaga e reaproveitada. A VU1 so le o que entrou na fila neste quadro:
   uma malha de fora dele sai na hora, sem esperar por ela; uma que ja foi desenhada nele sai quando o proximo comecar */
static short lixo[96];
static int n_lixo;
static void lixo_sai(void)
{
    while (n_lixo) { VuMesh *m = &meshes[lixo[--n_lixo]]; mesh_drop(m); m->morta = 0; }
}
void vu1_mesh_free(int mesh)
{
    VuMesh *m;
    if (mesh < 0 || mesh >= nmeshes || !meshes[mesh].data || meshes[mesh].morta) return;
    m = &meshes[mesh];
    if (m->quadro == frame_id && frame_id) {
        if (n_lixo < (int)(sizeof lixo / sizeof lixo[0])) { m->morta = 1; lixo[n_lixo++] = (short)mesh; return; }
        vu1_frame_drena();
    }
    mesh_drop(m);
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

    frame_pk = packet2_create(16000, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    ready = frame_pk != 0;
#ifdef LDN_VUOFF
    enabled = 0;
#else
    enabled = ready;           /* desenho pela VU1 ligado por padrao */
#endif
    return ready;
}

/* ---------- malhas ---------- */

/* Dois jeitos de montar:
   - com copia (vu1_mesh_begin): os vertices chegam junto com a textura, ficam num buffer e vao para os lotes no fim. Chao,
     casas, arvores;
   - em duas passadas (vu1_mesh_begin2): primeiro so a textura de cada triangulo (vu1_mesh_tri), que ja diz quantos lotes sao e
     onde cada um fica (vu1_mesh_layout); depois os vertices, escritos direto no lugar, sem buffer. Personagens e casas.
   Quadrilateros com textura levam 4 vertices em vez de 6 (menos memoria e menos conta na VU1): na montagem com copia eles sao
   achados sozinhos (dois triangulos seguidos com um lado igual); na outra quem monta avisa (vu1_mesh_quad) */

static void build_drop(void)
{
    free(build_buf); free(build_tex); free(build_dst); free(build_ord);
    build_buf = 0; build_tex = 0; build_dst = 0; build_ord = 0;
    build_slot = -1;
    build_comp = build_pers = 0;
    lodk_chao = lodk_rocha = -1;
}

static int build_id;
int vu1_build_id(void) { return build_id; }
static int build_start(int max_verts, int copy)
{
    build_drop();
    build_id++;
    build_max = max_verts;
    build_n = 0;
    build_ntri = 0;
    build_t = build_k = 0;
    if (copy) build_buf = (float *)malloc((size_t)max_verts * 16 * sizeof(float));
    build_tex = (unsigned char *)malloc((size_t)max_verts / 3 + 1);
    if ((copy && !build_buf) || !build_tex) { build_drop(); vu1_fail_count++; return 0; }
    return 1;
}

int vu1_mesh_begin(int max_verts) { return build_start(max_verts, 1); }
int vu1_mesh_begin2(int max_tris) { return build_start(max_tris * 3, 0); }

/* logo depois de vu1_mesh_begin ou begin2: os lotes com textura desta malha vao compactos. Posicoes em unidades de esc metros a partir
   de (x, y, z): +-32767 unidades; u e v de cada face entre -8 e 8 */
void vu1_mesh_compact(float x, float y, float z, float esc)
{
    build_comp = 1;
    build_org[0] = x; build_org[1] = y; build_org[2] = z; build_esc = esc; build_inv = 1.0f / esc;
}
/* logo depois de vu1_mesh_begin2: malha de personagem, com os vertices no formato CSK (vu1_comp.h). So serve para vu1_begin_char */
void vu1_mesh_char(void)
{
    build_pers = 1;
}
static int csk_tipo(int kind) { return !kind ? CSK_COR : kind & 0x80 ? CSK_METAL : CSK_ROUPA; }
/* texels por metro da textura do chao e da pedra nesta malha (o terreno estica a textura conforme a distancia): escolhe o mipmap certo.
   0 = o de cada textura */
static int dens_k(float d) { return d > 0.0f ? (int)floorf(logf(d / 457.0f) * (16.0f / 0.6931472f) + 4.5f) & 0xfff : -1; }
void vu1_mesh_density(float chao, float rocha) { lodk_chao = dens_k(chao); lodk_rocha = dens_k(rocha); }
#define KIND_COMP(kind) (build_comp && (kind) && !((kind) & 0x80) && !TX_IS_FIT((kind) & 0x3f))

int vu1_tex_metal(int tex) { return plat_tex0(tex) ? 0x80 | tex : 0; }
int vu1_tex_fit(int tex) { return TX_IS_FIT(tex) && plat_tex0(tex) ? tex : 0; }

/* primeira passada: mais um triangulo, com a textura dada por vu1_tex_metal ou vu1_tex_fit (0 = sem) */
void vu1_mesh_tri(int kind)
{
    if (build_tex && !build_buf && build_ntri * 3 < build_max) build_tex[build_ntri++] = (unsigned char)kind;
}

/* um quadrilatero: 4 vertices em volta (triangulos 0 1 2 e 0 2 3), com textura de cenario (kind = vu1_tex_static) */
void vu1_mesh_quad(int kind)
{
    vu1_mesh_tri(kind | KIND_QUAD);
    vu1_mesh_tri(kind | KIND_QUAD);
}

int vu1_tex_static(int tex) { return plat_tex0(tex) ? tex : 0; }

/* o quadrilatero 0 1 2 3 vai como a faixa 1 0 2 3 */
static const unsigned char strip4[4] = { 1, 0, 2, 3 };

/* vertice que ainda espera u e v para ser guardado compacto (build_flush, no fim de vu1_mesh_vertex_lamp) */
static float build_v[16] __attribute__((aligned(16)));
static const BDst *build_vd;
static int build_vi, build_vk;

/* onde vai o proximo vertice */
static float *build_next(void)
{
    if (build_buf) return build_n < build_max ? build_buf + build_n * 16 : 0;
    if (build_dst && build_t < build_ntri) {
        const BDst *d = &build_dst[build_t];
        int quad = IS_QUAD(build_tex[build_t]), k = quad ? strip4[build_k] : build_k;
        build_vk = build_tex[build_t];
        if (++build_k == 3 + quad) { build_k = 0; build_t += 1 + quad; }
        if (!d->n) return d->p + k * 16;
        build_vd = d; build_vi = d->i + k;
        return build_v;
    }
    return 0;
}
int vu1_char_tri(unsigned char **blk, int *tipo, int *n)
{
    const BDst *d;
    if (!build_dst || !build_pers || build_t >= build_ntri) return -1;
    d = &build_dst[build_t];
    *blk = (unsigned char *)d->p; *tipo = csk_tipo(build_tex[build_t]); *n = d->n;
    build_t++;
    return d->i;
}
static void build_flush(void)
{
    if (build_vd && build_pers) {
        const int *b = (const int *)build_v + (build_vk && !(build_vk & 0x80) ? 14 : 12);      /* com textura propria: u v antes dos ossos */
        csk_put((unsigned char *)build_vd->p, csk_tipo(build_vk), build_vd->n, build_vi, build_v, build_v[12], build_v[13], b[0], b[1]);
    } else if (build_vd) comp_put((unsigned char *)build_vd->p, build_vd->n, build_vi, build_v, build_org, build_inv);
    build_vd = 0;
}

static float *build_vertex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int kind)
{
    float *v = build_next();
    int *iv = (int *)v;
    if (!v) return 0;
    v[0] = x; v[1] = y; v[2] = z; v[3] = w0;
    v[4] = nx; v[5] = ny; v[6] = nz; v[7] = amb;
    v[8] = r; v[9] = g; v[10] = b; v[11] = 128.0f;     /* alfa do GS (a VU converte junto) */
    iv[12] = CONST_QW + 4 * bone0; iv[13] = CONST_QW + 4 * bone1; iv[14] = 0; iv[15] = 0;
    if (build_buf && build_n % 3 == 0) build_tex[build_n / 3] = (unsigned char)kind;
    build_n++;
    return v;
}

void vu1_mesh_vertex(float x, float y, float z, float w0,
                     float nx, float ny, float nz, float amb,
                     float r, float g, float b, int bone0, int bone1)
{
    build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, 0);
    build_flush();
}

/* vertice de skinning com reflexo (metal): igual ao comum, desenhado com a textura de reflexo tex */
void vu1_mesh_vertex_metal(float x, float y, float z, float w0,
                           float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int tex)
{
    build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, vu1_tex_metal(tex));
    build_flush();
}

/* vertice de skinning com textura propria: 4o qword = (u, v, osso0, osso1); lote do tipo 3.
   So as vagas de roupa (TX_IS_FIT) usam este laco */
void vu1_mesh_vertex_skin_tex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                              float r, float g, float b, int bone0, int bone1, float u, float v, int tex)
{
    int kind = vu1_tex_fit(tex);
    float *d = build_vertex(x, y, z, w0, nx, ny, nz, amb, r, g, b, bone0, bone1, kind);
    int *id = (int *)d;
    if (!d) return;
    if (kind) { id[14] = id[12]; id[15] = id[13]; d[12] = u; d[13] = v; }      /* sem a textura: fica no laco comum */
    build_flush();
}

void vu1_mesh_vertex_tex(float x, float y, float z, float r, float g, float b, float u, float v, int tex)
{
    vu1_mesh_vertex_lamp(x, y, z, r, g, b, u, v, tex, 0.0f);
}

void vu1_mesh_vertex_lamp(float x, float y, float z, float r, float g, float b, float u, float v, int tex, float lamp)
{
    int kind = plat_tex0(tex) ? tex : 0;
    float *d = build_vertex(x, y, z, 1.0f, 0, 0, 0, kind ? lamp : 1.0f, r, g, b, 0, 0, kind);
    if (!d) return;
    /* (u, v, 1): a VU faz (u, v, 1) * q = STQ; sem textura na VRAM o vertice fica no laco
       comum, que le os ossos daqui, entao so troca quando tiver textura */
    if (kind) { d[12] = u; d[13] = v; d[14] = 1.0f; d[15] = 0.0f; }
    build_flush();
}

static void gif_tag(u64 *t, int nloop)
{
    /* NLOOP, EOP, PRE, PRIM = triangulo + gouraud, PACKED, 2 registros: RGBAQ, XYZ2 */
    t[0] = (u64)nloop | (1ull << 15) | (1ull << 46) | (0x0Bull << 47) | (2ull << 60);
    t[1] = 0x51ull;
}

#define TEX_HQ 6
static void tex_tags(u64 *t, int nloop, int tex, int quad)
{
    /* A+D com TEX0, TEX1 (mipmap) e MIPTBP1 da textura, depois triangulos (ou faixa) com textura (STQ)
       e neblina: ST, RGBAQ, XYZF2 */
    unsigned long long r[3] = { 0, 0, 0 };
    plat_tex_regs(tex, r);
    t[0] = 3ull | (1ull << 60);
    t[1] = 0x0Eull;
    t[2] = r[0]; t[3] = 0x06ull;              /* TEX0_1 */
    t[4] = r[1]; t[5] = 0x14ull;              /* TEX1_1 */
    t[6] = r[2]; t[7] = 0x34ull;              /* MIPTBP1_1 */
    t[8] = (u64)nloop | (1ull << 15) | (1ull << 46) | ((quad ? 0x3Cull : TX_IS_HAIR(tex) ? 0x7Bull : 0x3Bull) << 47) | (3ull << 60);    /* 0x40: mistura (fios) */
    t[9] = 0x412ull;
}

/* triangulos por lote */
static int kind_per(int kind) { return !kind ? BATCH_VERTS / 3 : IS_QUAD(kind) ? BATCH_QUAD / 2 : BATCH_TEX / 3; }

/* qwords antes dos vertices num lote com esta textura */
static int kind_head(int kind) { return !kind ? 2 : (kind & 0x80) ? TEX_HQ + 1 : TEX_HQ; }

/* 3x o centro do triangulo t num eixo (montagem com copia) */
#define TRI_C(t, ax) (build_buf[(t) * 48 + (ax)] + build_buf[(t) * 48 + 16 + (ax)] + build_buf[(t) * 48 + 32 + (ax)])

/* poe juntos na lista os triangulos vizinhos no espaco, para cada lote (per triangulos) ser um pedaco compacto da malha: perto
   da camera so os lotes que a cruzam passam pelo EE, e um lote com triangulos espalhados pela casa toda cruzava sempre.
   Divide no eixo mais comprido, com um numero inteiro de lotes de cada lado */
static void cluster(int *ord, int n, int per)
{
    while (n > per) {
        float lo[3], hi[3];
        int i, a, ax = 0, m = (n + per - 1) / per / 2 * per, l = 0, r = n - 1;
        for (a = 0; a < 3; a++) {
            lo[a] = hi[a] = TRI_C(ord[0], a);
            for (i = 1; i < n; i++) {
                float c = TRI_C(ord[i], a);
                if (c < lo[a]) lo[a] = c;
                if (c > hi[a]) hi[a] = c;
            }
            if (hi[a] - lo[a] > hi[ax] - lo[ax]) ax = a;
        }
        while (l < r) {                      /* separa os m menores nesse eixo (selecao rapida) */
            float p = TRI_C(ord[(l + r) / 2], ax);
            int x = l, y = r;
            while (x <= y) {
                while (TRI_C(ord[x], ax) < p) x++;
                while (TRI_C(ord[y], ax) > p) y--;
                if (x <= y) { int t = ord[x]; ord[x] = ord[y]; ord[y] = t; x++; y--; }
            }
            if (m - 1 <= y) r = y;
            else if (m - 1 >= x) l = x;
            else break;
        }
        cluster(ord, m, per);
        ord += m;
        n -= m;
    }
}

/* o fluxo VIF de um lote compacto de n vertices, sem os vertices (ver vu1_comp.h e vu_gen.py) */
#define VIF(cmd, num, imm) ((u32)(cmd) << 24 | (u32)(num) << 16 | (u32)(imm))
static void comp_batch(float *blk, int n, int tex, int quad, const float *org, float esc)
{
    unsigned char *b = (unsigned char *)blk;
    u32 *w = (u32 *)b;
    int *hdr = (int *)(b + 8);
    float *o = (float *)(b + 8 + 16 * (COMP_HQ - 1));
    int k;
    memset(b, 0, (size_t)COMP_QW(n) * 16);
    w[0] = VIF(0x01, 0, 0x0101);                                         /* STCYCL 1/1 */
    w[1] = VIF(0x6c, COMP_HQ, 0x8000);                                   /* UNPACK V4-32 no buffer da vez (0x8000: soma o TOPS) */
    hdr[0] = n; hdr[1] = quad ? 6 : 5;
    tex_tags((u64 *)(b + 8 + 16), n, tex, quad);
    k = tex == TX_ROCK || tex == TX_SNOW ? lodk_rocha : tex <= TX_SAND ? lodk_chao : -1;
    if (k >= 0) { u64 *t1 = (u64 *)(b + 8 + 16 + 32); *t1 = (*t1 & ~(0xfffull << 32)) | (u64)k << 32; }        /* TEX1: o K do nivel */
    o[0] = org[0]; o[1] = org[1]; o[2] = org[2]; o[3] = esc;
    w = (u32 *)(b + COMP_P(n));
    w[-2] = VIF(0x01, 0, 0x0104);                                        /* STCYCL: escreve 1 qword de cada 4 */
    w[-1] = VIF(0x69, n, 0x8000 | COMP_HQ);                              /* V3-16 com sinal: posicao */
    ((u32 *)(b + COMP_L(n)))[-1] = VIF(0x6e, n, 0xc000 | (COMP_HQ + 1)); /* V4-8 sem sinal: luz e lampiao */
    ((u32 *)(b + COMP_C(n)))[-1] = VIF(0x6e, n, 0xc000 | (COMP_HQ + 2)); /* cor */
    ((u32 *)(b + COMP_T(n)))[-1] = VIF(0x65, n, 0x8000 | (COMP_HQ + 3)); /* V2-16 com sinal: u v */
    w = (u32 *)(b + COMP_F(n));
    w[0] = 0;                                                            /* NOP (o MSCAL ja espera o lote anterior acabar) */
    w[1] = VIF(0x14, 0, 0);                                              /* MSCAL 0 */
}
/* o mesmo para um lote de personagem de n vertices (CSK) */
static void csk_batch(float *blk, int n, int kind)
{
    unsigned char *b = (unsigned char *)blk;
    u32 *w = (u32 *)b;
    int *hdr = (int *)(b + 8), t = csk_tipo(kind);
    memset(b, 0, (size_t)CSK_QW(t, n) * 16);
    w[0] = VIF(0x01, 0, 0x0101);                                         /* STCYCL 1/1 */
    w[1] = VIF(0x6c, CSK_HQ(t), 0x8000);                                 /* UNPACK V4-32 no buffer da vez */
    hdr[0] = n; hdr[1] = t; ((float *)hdr)[3] = CSK_LUZ;
    if (t == CSK_COR) gif_tag((u64 *)(b + 8 + 16), n);
    else tex_tags((u64 *)(b + 8 + 16), n, kind & 0x3f, 0);
    w = (u32 *)(b + CSK_P(t));
    w[-2] = VIF(0x01, 0, 0x0104);                                        /* STCYCL: escreve 1 qword de cada 4 */
    w[-1] = VIF(0x6d, n, 0x8000 | CSK_HQ(t));                            /* V4-16 com sinal: posicao e peso */
    ((u32 *)(b + CSK_N(t, n)))[-1] = VIF(0x6e, n, 0x8000 | (CSK_HQ(t) + 1));      /* V4-8 com sinal: normal e luz ambiente */
    ((u32 *)(b + CSK_C(t, n)))[-1] = VIF(0x6e, n, 0xc000 | (CSK_HQ(t) + 2));      /* V4-8 sem sinal: cor */
    ((u32 *)(b + CSK_T(t, n)))[-1] = VIF(t == CSK_ROUPA ? 0x6d : 0x65, n, 0xc000 | (CSK_HQ(t) + 3));      /* V4-16 ou V2-16 sem sinal: u v e ossos */
    w = (u32 *)(b + CSK_F(t, n));
    w[0] = 0;                                                            /* NOP */
    w[1] = VIF(0x14, 0, 0);                                              /* MSCAL 0 */
}
/* lote comum, sem o fluxo VIF pronto: so a chamada do microprograma */
static void roda_lote(packet2_t *p)
{
    packet2_chain_open_cnt(p, 0, 0, 0);
    packet2_vif_nop(p, 0);
    packet2_vif_mscal(p, 0, 0);
    packet2_chain_close_tag(p);
}
static void comp_ref(packet2_t *p, float *blk, int qw)
{
    packet2_chain_ref(p, blk, (u32)qw, 0, 0, 0);
    packet2_vif_nop(p, 0);
    packet2_vif_nop(p, 0);
}

/* agrupa os triangulos por textura (os sem textura na ordem em que vieram), divide cada grupo em lotes e reserva o lugar deles.
   Os lotes ficam em blocos de ate SEG_QW qwords, e nao num pedaco so: a roupa do heroi passa de 1 MB e, depois de um tempo de
   jogo, com a memoria livre toda picada, nao achava lugar inteiro (o EE desenhava o heroi sozinho e o jogo caia para 20 FPS).
   bdata guarda o inicio de cada lote contado de data, o comeco do primeiro bloco, e a conta vale para qualquer bloco; o elo no
   comeco de cada bloco leva ao seguinte. No fim build_dst diz onde vai cada triangulo */
static int mesh_layout(int ntri)
{
    static int cnt[256], first[256];
    VuMesh *m;
    float **link, *blk;
    int t, i, b, e, k, nb = 0, slot;
    /* vaga de uma malha liberada, ou uma nova */
    for (slot = 0; slot < nmeshes && meshes[slot].data; slot++) {}
    if (ntri <= 0 || slot >= MAX_MESHES) goto fail;
    m = &meshes[slot];
    memset(m, 0, sizeof(*m));
    memset(cnt, 0, sizeof(cnt));
    for (i = 0; i < ntri; i++) cnt[build_tex[i]]++;
    for (t = k = 0; t < 256; t++) {
        int per = kind_per(t);
        if (cnt[t] && !build_pers && ((t & 0x80) || TX_IS_FIT(t & 0x3f))) goto fail;       /* reflexo e roupa: so em malha de personagem */
        first[t] = k; k += cnt[t];
        nb += (cnt[t] + per - 1) / per;
        if (t && cnt[t]) m->textured = 1;
    }
    build_ord = (int *)malloc((size_t)ntri * sizeof(int));
    if (!build_pers) m->sph = (float *)malloc((size_t)nb * 4 * sizeof(float));      /* personagem: o corpo inteiro ja foi testado contra a tela */
    m->bdata = (int *)malloc((size_t)nb * 4 * sizeof(int));
    m->chain = packet2_create(nb * 2 + 4, P2_TYPE_NORMAL, P2_MODE_CHAIN, 1);
    build_dst = (BDst *)malloc((size_t)ntri * sizeof(BDst));
    if (!build_ord || (!m->sph && !build_pers) || !m->bdata || !m->chain || !build_dst) { mesh_drop(m); goto fail; }
    for (i = 0; i < ntri; i++) build_ord[first[build_tex[i]]++] = i;
    if (build_buf)
        for (t = 1; t < 256; t++) {
            int per = kind_per(t), *o = build_ord + first[t] - cnt[t];
            if (cnt[t] <= per) continue;
            if (IS_QUAD(t)) {                    /* os pares andam juntos: agrupa so o primeiro de cada um */
                int nq = cnt[t] / 2;
                for (i = 0; i < nq; i++) o[i] = o[i * 2];
                cluster(o, nq, per / 2);
                for (i = nq - 1; i >= 0; i--) { o[i * 2 + 1] = o[i] + 1; o[i * 2] = o[i]; }
            } else cluster(o, cnt[t], per);
        }
    for (t = b = k = 0; t < 256; t++) {
        int per = kind_per(t), left = cnt[t];
        for (; left > 0; left -= per, b++) {
            int n = left < per ? left : per;
            m->bdata[b * 4] = t;                 /* por enquanto a textura; vira o inicio do lote logo abaixo */
            m->bdata[b * 4 + 1] = build_pers ? CSK_QW(csk_tipo(t), n * 3) : KIND_COMP(t) ? COMP_QW(IS_QUAD(t) ? n * 2 : n * 3) : kind_head(t) + (IS_QUAD(t) ? 8 : 12) * n;
            m->bdata[b * 4 + 2] = k; m->bdata[b * 4 + 3] = n;
            k += n;
        }
    }
    link = &m->data;
    for (b = 0; b < nb;) {
        int qw = 0;
        for (e = b; e < nb && (e == b || qw + m->bdata[e * 4 + 1] <= SEG_QW); e++) qw += m->bdata[e * 4 + 1];
        blk = (float *)memalign(64, (size_t)(qw * 4 + SEG_HEAD) * sizeof(float));
        if (!blk) { mesh_drop(m); goto fail; }
        *(float **)blk = 0;
        if (link == &m->data) m->data = blk + SEG_HEAD; else *link = blk;
        link = (float **)blk;
        blk += SEG_HEAD;
        for (; b < e; b++) {
            int kind = m->bdata[b * 4], n = m->bdata[b * 4 + 3], hq = kind_head(kind), quad = IS_QUAD(kind);
            int *hdr = (int *)blk;
            if (build_pers || KIND_COMP(kind)) {
                BDst d;
                if (build_pers) csk_batch(blk, n * 3, kind);
                else comp_batch(blk, quad ? n * 2 : n * 3, kind & 0x3f, quad, build_org, build_esc);
                d.p = blk; d.n = (unsigned short)(quad ? n * 2 : n * 3);
                for (i = 0; i < n; i++) { d.i = (unsigned short)(quad ? i / 2 * 4 : i * 3); build_dst[build_ord[m->bdata[b * 4 + 2] + i]] = d; }
                comp_ref(m->chain, blk, m->bdata[b * 4 + 1]);
                m->bdata[b * 4] = (int)((blk - m->data) / 4);
                m->bdata[b * 4 + 2] = kind & 0x3f;
                blk += m->bdata[b * 4 + 1] * 4;
                continue;
            }
            hdr[0] = quad ? n * 2 : n * 3; hdr[2] = 0; hdr[3] = 0;
            hdr[1] = !kind ? 0 : quad ? 4 : 1;
            if (kind) tex_tags((u64 *)(blk + 4), hdr[0], kind & 0x3f, quad);
            else gif_tag((u64 *)(blk + 4), n * 3);
            /* os dois triangulos de um quadrilatero apontam para o mesmo lugar */
            for (i = 0; i < n; i++) {
                BDst *d = &build_dst[build_ord[m->bdata[b * 4 + 2] + i]];
                d->p = blk + (hq + (quad ? i / 2 * 16 : 12 * i)) * 4; d->n = d->i = 0;
            }
            packet2_utils_vu_add_unpack_data(m->chain, 0, blk, (u32)m->bdata[b * 4 + 1], 1);
            roda_lote(m->chain);
            m->bdata[b * 4] = (int)((blk - m->data) / 4);
            m->bdata[b * 4 + 2] = kind & 0x3f;
            blk += m->bdata[b * 4 + 1] * 4;
        }
    }
    packet2_chain_ret(m->chain, 0, 0);
    packet2_vif_nop(m->chain, 0);
    packet2_vif_nop(m->chain, 0);
    packet2_chain_close_tag(m->chain);
    m->nb = nb;
    m->comp = build_comp; m->pers = build_pers;
    memcpy(m->org, build_org, sizeof(m->org)); m->esc = build_esc;
    m->nverts = ntri * 3;
    if (slot == nmeshes) nmeshes++;
    build_slot = slot;
    return 1;
fail:
    build_drop();
    vu1_fail_count++;
    return 0;
}

int vu1_mesh_layout(void) { return build_tex && !build_buf ? mesh_layout(build_ntri) : 0; }

static int same_vert(const float *a, const float *b)
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[12] == b[12] && a[13] == b[13] &&
           a[8] == b[8] && a[9] == b[9] && a[10] == b[10];
}

/* montagem com copia: triangulos seguidos com um lado igual viram um quadrilatero (os 4 vertices ficam no lugar do primeiro) */
static void find_quads(int ntri)
{
    int t, i, j;
    for (t = 0; t + 1 < ntri; t++) {
        float *a = build_buf + t * 48, *b = a + 48, q[64];
        if (!build_tex[t] || build_tex[t] != build_tex[t + 1] || (build_tex[t] & 0xc0) || TX_IS_FIT(build_tex[t])) continue;
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++)
                if (same_vert(a + i * 16, b + (j + 1) % 3 * 16) && same_vert(a + (i + 1) % 3 * 16, b + j * 16)) break;
            if (j < 3) break;
        }
        if (i == 3) continue;
        memcpy(q, a + (i + 1) % 3 * 16, 16 * sizeof(float));             /* a diagonal 0-2 e o lado comum */
        memcpy(q + 16, a + (i + 2) % 3 * 16, 16 * sizeof(float));
        memcpy(q + 32, a + i * 16, 16 * sizeof(float));
        memcpy(q + 48, b + (j + 2) % 3 * 16, 16 * sizeof(float));
        memcpy(a, q, sizeof(q));
        build_tex[t] |= KIND_QUAD; build_tex[t + 1] |= KIND_QUAD;
        t++;
    }
}

int vu1_mesh_end(void)
{
    VuMesh *m;
    int b, i, k, slot;
    if (!build_tex) return -1;
    if (build_buf) {
        int ntri = build_n / 3;
        find_quads(ntri);
        /* coordenadas de textura pequenas: o GS so enderecou ate ~16 mil texels (14.4 bits);
           u e v grandes (solo longe da origem) viram faixas esticadas no PS2 de verdade.
           A textura repete, entao cada triangulo e levado para perto de 0 */
        for (i = 0; i < ntri; i++) {
            float *v0 = build_buf + i * 48, mu, mv;
            int nv = 3 + IS_QUAD(build_tex[i]);
            if (!build_tex[i] || (build_tex[i] & 0x80) || TX_IS_FIT(build_tex[i])) continue;   /* sem textura ou de skinning */
            mu = v0[12]; mv = v0[13];
            for (k = 1; k < nv; k++) {
                if (v0[k * 16 + 12] < mu) mu = v0[k * 16 + 12];
                if (v0[k * 16 + 13] < mv) mv = v0[k * 16 + 13];
            }
            mu = floorf(mu); mv = floorf(mv);
            for (k = 0; k < nv; k++) { v0[k * 16 + 12] -= mu; v0[k * 16 + 13] -= mv; }
            if (nv == 4) i++;
        }
        if (!mesh_layout(ntri)) return -1;
        for (i = 0; i < ntri; i++) {
            const BDst *d = &build_dst[i];
            int quad = IS_QUAD(build_tex[i]);
            for (k = 0; k < 3 + quad; k++) {
                const float *v = build_buf + i * 48 + k * 16;
                int e = quad ? strip4[k] : k;
                if (d->n) comp_put((unsigned char *)d->p, d->n, d->i + e, v, build_org, build_inv);
                else memcpy(d->p + e * 16, v, 16 * sizeof(float));
            }
            i += quad;
        }
    }
    if (build_slot < 0) { build_drop(); return -1; }
    slot = build_slot;
    m = &meshes[slot];
    /* esfera de cada lote: centro da caixa e o vertice mais longe dele */
    for (b = 0; m->sph && b < m->nb; b++) {
        int n, q, j, qd, tx;
        const float *v = vu1_batch_verts(slot, b, &n, &qd, &tx);
        float lo[3], hi[3], r2 = 0.0f, *sp = m->sph + b * 4;
        for (j = 0; j < 3; j++) lo[j] = hi[j] = v[j];
        for (q = 0; q < n; q++)
            for (j = 0; j < 3; j++) {
                float x = v[q * 16 + j];
                if (x < lo[j]) lo[j] = x;
                if (x > hi[j]) hi[j] = x;
            }
        for (j = 0; j < 3; j++) sp[j] = (lo[j] + hi[j]) * 0.5f;
        for (q = 0; q < n; q++) {
            float dx = v[q * 16] - sp[0], dy = v[q * 16 + 1] - sp[1], dz = v[q * 16 + 2] - sp[2], d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > r2) r2 = d2;
        }
        sp[3] = sqrtf(r2);
    }
    { static int geradas; m->ger = ++geradas; }
    build_drop();
    return slot;
}

/* vertice de uma malha sem textura nenhuma (nela a ordem dos triangulos e a original) */
static float *plain_vertex(const VuMesh *m, int vertex)
{
    return m->data + (m->bdata[vertex / BATCH_VERTS * 4] + 2 + vertex % BATCH_VERTS * 4) * 4;
}

void vu1_mesh_head_tex(int mesh, int tex)
{
    VuMesh *m;
    int b;
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    for (b = 0; b < m->nb; b++) {
        int t = m->bdata[b * 4 + 2];
        float *blk;
        if (t == tex || (TX_IS_HAIR(tex) ? !TX_IS_HAIR(t) : t != TX_HEAD && t != TX_HEADFAR)) continue;
        blk = m->data + m->bdata[b * 4] * 4;
        tex_tags((u64 *)(blk + (m->pers ? 6 : 4)), m->bdata[b * 4 + 3] * 3, tex, 0);
        m->bdata[b * 4 + 2] = tex;
    }
}

void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b)
{
    VuMesh *m;
    float *v;
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (m->textured || vertex < 0 || vertex >= m->nverts) return;
    if (m->pers) {
        const int *d = m->bdata + vertex / BATCH_VERTS * 4;
        unsigned char *c = (unsigned char *)(m->data + d[0] * 4) + CSK_C(CSK_COR, d[3] * 3) + vertex % BATCH_VERTS * 4;
        c[0] = (unsigned char)comp_u8(r); c[1] = (unsigned char)comp_u8(g); c[2] = (unsigned char)comp_u8(b);
        return;
    }
    v = plain_vertex(m, vertex);
    v[8] = r; v[9] = g; v[10] = b;
}

static float amb_tint[4];

/* luz fixa dos lampioes (4o float do 2o qword de cada vertice: 0 a 255; negativo = vidro de janela ou lampiao, que acende na
   cor do vidro): escreve lamp * k na luz somada, no lugar do que houver la. k = 0 apaga tudo (e tira a das fogueiras) */
void vu1_mesh_lamps(int mesh, float k, float glass)
{
    /* recebida do lampiao, vidro aceso, brasa (PROP_LUZ de props.h) */
    static const float cor[3][3] = { { 0.92f, 0.57f, 0.265f }, { 1.0f, 0.76f, 0.38f }, { 1.0f, 0.40f, 0.09f } };
    VuMesh *m;
    int b;
    if (mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (!m->data || !m->textured || !m->bdata) return;
    for (b = 0; b < m->nb; b++) {
        float *blk = m->data + m->bdata[b * 4] * 4, *v;
        const int *hdr = (const int *)blk;
        int i, c;
        if (m->comp && m->bdata[b * 4 + 2]) {
            unsigned char *cb = (unsigned char *)blk;
            int n = *(const int *)(cb + 8);
            unsigned char *l = cb + COMP_L(n);
            for (i = 0; i < n; i++, l += 4) {
                float a = l[3] ? comp_unlamp(l[3]) : 0.0f, w;
                int brasa = l[3] >= 192;
                const float *f;
                if (!l[3]) { l[0] = l[1] = l[2] = 0; continue; }
                w = (brasa ? a + 1000.0f : a) * (a < 0.0f ? glass : k);
                f = cor[brasa ? 2 : w < 0.0f];
                if (w < 0.0f) w = -w;
                for (c = 0; c < 3; c++) l[c] = (unsigned char)comp_u8(w * f[c]);      /* (a soma com a cor para em 255 na VU) */
            }
            continue;
        }
        if (hdr[1] != 1 && hdr[1] != 4) continue;   /* so lotes de cenario (o 2o qword dos outros e a normal) */
        v = blk + TEX_HQ * 4;
        for (i = 0; i < hdr[0]; i++, v += 16) {
            int brasa = v[7] < -999.0f;
            float w = (brasa ? v[7] + 1000.0f : v[7]) * (v[7] < 0.0f ? glass : k);
            const float *f = cor[brasa ? 2 : w < 0.0f];
            if (w == 0.0f) { v[4] = v[5] = v[6] = 0.0f; continue; }
            if (w < 0.0f) w = -w;
            for (c = 0; c < 3; c++) v[4 + c] = w * f[c];
        }
    }
}

int vu1_mesh_ger(int mesh) { return mesh >= 0 && mesh < nmeshes && meshes[mesh].data ? meshes[mesh].ger : 0; }

int vu1_luz_lista(int mesh, const float (*L)[7], int n, LuzV *out, int max)
{
    const VuMesh *m;
    int b, i, j, k, c, m0 = 0;
    if (!vu1_mesh_ger(mesh)) return 0;
    m = &meshes[mesh];
    if (!m->comp || !m->sph) return 0;
    if (n > 8) n = 8;
    for (b = 0; b < m->nb; b++) {
        unsigned char *cb = (unsigned char *)(m->data + m->bdata[b * 4] * 4), *lb;
        const float *sp = m->sph + b * 4, *v = 0;
        int tot = 0, qd = 0, tx, nv = 3, perto = 0;
        if (!m->bdata[b * 4 + 2]) continue;
        for (i = 0; i < n; i++) {
            float dx = sp[0] - L[i][0], dy = sp[1] - L[i][1], dz = sp[2] - L[i][2], rr = L[i][3] + sp[3];
            if (dx * dx + dy * dy + dz * dz < rr * rr) perto |= 1 << i;
        }
        if (!perto) continue;
        v = vu1_batch_verts(mesh, b, &tot, &qd, &tx);              /* abre o lote num rascunho */
        nv = 3 + qd; lb = cb + COMP_L(tot);
        for (k = 0; k + nv <= tot; k += nv) {
            float w[8][4];
            int al[8];
            for (i = 0; i < n; i++) al[i] = (perto >> i & 1) && luz_face(v + k * 16, nv, L[i], w[i]);
            for (j = 0; j < nv; j++) {
                const float *q = v + (k + j) * 16;
                int seg = 0;
                for (i = 0; i < n; i++) {
                    int p = al[i] ? (int)(w[i][j] * 255.0f + 0.5f) : 0;
                    LuzV *o;
                    if (p <= 0) continue;
                    if (m0 >= max) return m0;
                    o = &out[m0++];
                    o->p = lb + (k + j) * 4; o->w = (unsigned char)(p > 255 ? 255 : p); o->f = (unsigned char)(i | seg); seg = 128;
                    for (c = 0; c < 3; c++) o->b[c] = (unsigned char)q[4 + c];
                }
            }
        }
    }
    return m0;
}

void vu1_luz_poe(const LuzV *v, int n, const unsigned char (*tab)[256][3])
{
    const LuzV *fim = v + n;
    int r = 0, g = 0, b = 0;
    if (!tab) {
        for (; v < fim; v++) { unsigned char *l = (unsigned char *)v->p; l[0] = v->b[0]; l[1] = v->b[1]; l[2] = v->b[2]; }
        return;
    }
    for (; v < fim; v++) {
        const unsigned char *t = tab[v->f & 127][v->w];
        unsigned char *l = (unsigned char *)v->p;
        if (!(v->f & 128)) { r = v->b[0]; g = v->b[1]; b = v->b[2]; }
        r += t[0]; g += t[1]; b += t[2];
        l[0] = (unsigned char)(r < 255 ? r : 255); l[1] = (unsigned char)(g < 255 ? g : 255); l[2] = (unsigned char)(b < 255 ? b : 255);
    }
}

void vu1_static_dirty(void) { static_set = 0; }

void vu1_mesh_set_pos(int mesh, int vertex, float x, float y, float z, float nx, float ny, float nz)
{
    VuMesh *m = &meshes[mesh];
    float *v;
    if (vertex >= m->nverts) return;
    v = plain_vertex(m, vertex);
    v[0] = x; v[1] = y; v[2] = z;
    v[4] = nx; v[5] = ny; v[6] = nz;
}

/* a malha inteira de uma vez: vertice i = p[idx[i]]; triangulos com flag 4 ficam sem normal */
void vu1_mesh_set_positions(int mesh, const unsigned short *idx, const unsigned char *tri_flags,
                            const float (*p)[3], const float (*n)[3])
{
    VuMesh *m = &meshes[mesh];
    float *v = 0;
    int i, inb = 0;
    for (i = 0; i < m->nverts; i++) {
        const float *a = p[idx[i]], *b = n[idx[i]];
        if (!inb) v = plain_vertex(m, i);                    /* comeca outro lote */
        v[0] = a[0]; v[1] = a[1]; v[2] = a[2];
        if (tri_flags[i / 3] & 4) { v[4] = 0; v[5] = 0; v[6] = 0; }
        else { v[4] = b[0]; v[5] = b[1]; v[6] = b[2]; }
        v += 16;
        if (++inb == BATCH_VERTS) inb = 0;
    }
}

int vu1_mesh_batches(int mesh) { return mesh >= 0 && mesh < nmeshes ? meshes[mesh].nb : 0; }

const float *vu1_batch_sphere(int mesh, int b) { return meshes[mesh].sph + b * 4; }

const float *vu1_batch_verts(int mesh, int b, int *nverts, int *quad, int *tex)
{
    const VuMesh *m = &meshes[mesh];
    const float *blk = m->data + m->bdata[b * 4] * 4;
    const int *hdr = (const int *)blk;
    if (m->comp && m->bdata[b * 4 + 2]) {              /* compacto: abre num rascunho, que vale ate a proxima chamada */
        static float aberto[BATCH_VERTS * 16];
        int i;
        hdr += 2;
        *nverts = hdr[0]; *quad = hdr[1] == 6; *tex = m->bdata[b * 4 + 2];
        for (i = 0; i < hdr[0]; i++) comp_get((const unsigned char *)blk, hdr[0], i, aberto + i * 16, m->org, m->esc);
        return aberto;
    }
    *nverts = hdr[0]; *quad = hdr[1] == 4; *tex = m->bdata[b * 4 + 2];
    return blk + kind_head(*tex) * 4;
}

int vu1_batch_tex(int mesh, int b) { return meshes[mesh].bdata[b * 4 + 2]; }
/* so as posicoes de um lote, levadas para a camera por MV (3 x 4), uma a cada passo floats em out; devolve quantas */
int vu1_batch_view(int mesh, int b, const float *MV, float *out, int passo, int *quad, int *tex)
{
    const VuMesh *m = &meshes[mesh];
    const float *blk = m->data + m->bdata[b * 4] * 4;
    const int *hdr = (const int *)blk;
    int i, n;
    *tex = m->bdata[b * 4 + 2];
    if (m->comp && *tex) {
        float K[12];
        const short *p;
        n = hdr[2]; *quad = hdr[3] == 6;
        for (i = 0; i < 3; i++) {
            const float *r = MV + i * 4;
            K[i * 4] = r[0] * m->esc; K[i * 4 + 1] = r[1] * m->esc; K[i * 4 + 2] = r[2] * m->esc;
            K[i * 4 + 3] = r[0] * m->org[0] + r[1] * m->org[1] + r[2] * m->org[2] + r[3];
        }
        p = (const short *)((const unsigned char *)blk + COMP_P(n));
        for (i = 0; i < n; i++, p += 3, out += passo) {
            float x = (float)p[0], y = (float)p[1], z = (float)p[2];
            out[0] = K[0] * x + K[1] * y + K[2] * z + K[3];
            out[1] = K[4] * x + K[5] * y + K[6] * z + K[7];
            out[2] = K[8] * x + K[9] * y + K[10] * z + K[11];
        }
        return n;
    }
    n = hdr[0]; *quad = hdr[1] == 4;
    blk += kind_head(*tex) * 4;
    for (i = 0; i < n; i++, blk += 16, out += passo) {
        out[0] = MV[0] * blk[0] + MV[1] * blk[1] + MV[2] * blk[2] + MV[3];
        out[1] = MV[4] * blk[0] + MV[5] * blk[1] + MV[6] * blk[2] + MV[7];
        out[2] = MV[8] * blk[0] + MV[9] * blk[1] + MV[10] * blk[2] + MV[11];
    }
    return n;
}
/* o vertice i do lote inteiro, no formato de vu1_batch_verts; vale ate a proxima chamada */
const float *vu1_batch_vert(int mesh, int b, int i)
{
    const VuMesh *m = &meshes[mesh];
    const float *blk = m->data + m->bdata[b * 4] * 4;
    if (m->comp && m->bdata[b * 4 + 2]) {
        static float v[16];
        comp_get((const unsigned char *)blk, ((const int *)blk)[2], i, v, m->org, m->esc);
        return v;
    }
    return blk + (kind_head(m->bdata[b * 4 + 2]) + i * 4) * 4;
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
    VuMesh *m;
    if (!ready || !skin_ok || mesh < 0 || mesh >= nmeshes) return;
    m = &meshes[mesh];
    if (b < 0 || b >= m->nb) return;
    m->quadro = frame_id;
    if (m->comp && m->bdata[b * 4 + 2]) comp_ref(frame_pk, m->data + m->bdata[b * 4] * 4, m->bdata[b * 4 + 1]);
    else {
        packet2_utils_vu_add_unpack_data(frame_pk, 0, m->data + m->bdata[b * 4] * 4, (u32)m->bdata[b * 4 + 1], 1);
        roda_lote(frame_pk);
    }
    frame_tris += m->bdata[b * 4 + 3];
    EMPURRA();
}

int vu1_frame_id(void) { return frame_id; }

/* ---------- quadro ---------- */

void vu1_frame_begin(void)
{
    if (!ready) return;
    vu1_frame_wait();                                    /* o quadro anterior ja acabou em plat_end */
    frame_id++;
    lixo_sai();
    packet2_reset(frame_pk, 0);
    seg = frame_pk->base;
    seg_tris = seg_pend = 0;
    arena_qw = 0;
    imm_qw = 0;
    static_set = 0;
    frame_tris = 0;
    kicked = 0;
    skin_ok = 0;
}

/* O microprograma recebe as matrizes ja com a projecao embutida: elas levam ao espaco de recorte (x * sx, y * sy, 2 * perto - z, z), em que o recorte
   e comparar com o ultimo numero. A luz, a tinta da noite e a neblina de uma pessoa tambem vao multiplicadas daqui (ver tools/vu_gen.py) */
static float cam_sx, cam_sy, cam_perto2, cam_luz[3], fog_cor[3], fog_a, fog_b;      /* neblina: f(z) = fog_a + fog_b * z, de 0 (sem) a 1 */
void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy,
                    float near_, float fog_near, float fog_far, const float fog_rgb[3],
                    const float light_view[3])
{
    float *c = consts;
    int i;
    memset(consts, 0, sizeof(consts));
    cam_sx = fx / GUARD; cam_sy = fy / GUARD; cam_perto2 = 2.0f * near_;
    for (i = 0; i < 3; i++) { cam_luz[i] = light_view[i]; fog_cor[i] = fog_rgb[i]; }
    c[11] = 255.0f;
    c[12] = GUARD; c[13] = -GUARD;
    c[20] = 2048.0f + cx; c[21] = 2048.0f + cy;
    c[26] = ZMAX * near_;
    memcpy(static_view, view, sizeof(static_view));
    vu1_set_fog(-fog_near / (fog_far - fog_near), 1.0f / (fog_far - fog_near));
}

/* a camera no mundo: as malhas compactas fazem a conta a partir dela (mais certa longe da origem) */
void vu1_set_cam_pos(float x, float y, float z) { static_cam[0] = x; static_cam[1] = y; static_cam[2] = z; }

/* neblina do que vem a seguir no quadro: f(z) = a + b * z, de 0 (sem) a 1. No cenario ela e por vertice (a do GS: F = 255 * (1 - f)) */
void vu1_set_fog(float a, float b)
{
    if (b < 1e-9f) b = 1e-9f;
    fog_a = a; fog_b = b;
    consts[15] = -255.0f * b; consts[23] = 255.0f * (1.0f - a);
    static_set = 0;
}

static float *arena_alloc(int qw)
{
    float *p;
    if ((arena_qw + qw) * 4 > ARENA_FLOATS) return NULL;
    p = arena + arena_qw * 4;
    arena_qw += qw;
    return p;
}

/* matriz 3x4 por linha, do modelo para a camera -> 4 colunas (qwords) do modelo para o recorte; k: escala do giro */
static void poe_colunas(float *d, const float *m, float k)
{
    float kx = cam_sx * k, ky = cam_sy * k;
    d[0] = m[0] * kx;  d[1] = m[4] * ky;  d[3] = m[8] * k;   d[2] = -d[3];
    d[4] = m[1] * kx;  d[5] = m[5] * ky;  d[7] = m[9] * k;   d[6] = -d[7];
    d[8] = m[2] * kx;  d[9] = m[6] * ky;  d[11] = m[10] * k; d[10] = -d[11];
    d[12] = m[3] * cam_sx; d[13] = m[7] * cam_sy; d[15] = m[11]; d[14] = cam_perto2 - m[11];
}

static void upload(const float *block, int qw)
{
    /* espera a VU terminar antes de trocar constantes e ossos (FLUSHE: so o microprograma; o GS pode seguir lendo a saida do ultimo lote) */
    packet2_chain_open_cnt(frame_pk, 0, 0, 0);
    packet2_vif_flushe(frame_pk, 0);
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
    m->quadro = frame_id;
    packet2_chain_call(frame_pk, m->chain->base, 0, 0, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_vif_nop(frame_pk, 0);
    packet2_chain_close_tag(frame_pk);
    frame_tris += m->nverts / 3;
    EMPURRA();
}

/* noite: a "tinta" de tudo que nao tem tinta propria (amb_tint fica la em cima, junto da luz das fogueiras) */
void vu1_set_ambient_tint(float r, float g, float b, float amt)
{
    amb_tint[0] = r; amb_tint[1] = g; amb_tint[2] = b; amb_tint[3] = amt;
}

static int static_consts(int quer)
{
    if (static_set != quer) {
        float *blk = arena_alloc(CONST_QW + 5);
        if (!blk) return 0;
        skin_ok = 0;
        memcpy(blk, consts, sizeof(consts));                                       /* ja iluminado: as da luz ficam em 0 */
        blk[16] = amb_tint[0] * amb_tint[3]; blk[17] = amb_tint[1] * amb_tint[3]; blk[18] = amb_tint[2] * amb_tint[3]; blk[19] = 1.0f - amb_tint[3];   /* noite */
        blk[3] = blk[7] = blk[19]; blk[8] = blk[16]; blk[9] = blk[17]; blk[10] = blk[18];                 /* lote sem textura (a imagem nao coube): a cor dele, sem neblina */
        poe_colunas(blk + CONST_QW * 4, static_view, 1.0f);
        if (quer == 2) {                                 /* compactas: so o giro; o deslocamento sai de (origem - camera) */
            float *c = blk + (CONST_QW + 3) * 4;
            c[0] = c[1] = c[3] = 0.0f; c[2] = cam_perto2;
            c[4] = static_cam[0]; c[5] = static_cam[1]; c[6] = static_cam[2]; c[7] = 0.0f;
        }
        upload(blk, CONST_QW + 3 + quer);
        static_set = quer;
    }
    return 1;
}

void vu1_draw_static(int mesh)
{
    if (!ready || mesh < 0 || mesh >= nmeshes || !static_consts(1 + (meshes[mesh].comp != 0))) return;
    call_mesh(mesh);
}

/* para desenhar lotes soltos (vu1_draw_batch) de malhas compactas do mundo */
void vu1_begin_static(void) { skin_ok = 0; if (ready && static_consts(2)) skin_ok = 1; skin_blk = 0; }

/* ---------- modo imediato: quadrilateros montados neste quadro (agua) ---------- */
#define IMM_QW 5200
static float imm_buf[IMM_QW * 4] __attribute__((aligned(64)));
static int imm_n, imm_tex;
static float imm_v[BATCH_QUAD][16], imm_org[3], imm_inv;
void vu1_imm_begin(int tex, float x, float y, float z, float esc)
{
    imm_tex = ready && vu1_tex_static(tex) && static_consts(2) ? tex : 0;
    imm_n = 0;
    imm_org[0] = x; imm_org[1] = y; imm_org[2] = z; imm_inv = 1.0f / esc;
}
static void imm_flush(void)
{
    int n = imm_n & ~3, i, qw = COMP_QW(n);
    float *blk = imm_buf + imm_qw * 4;
    imm_n = 0;
    if (!n || imm_qw + qw > IMM_QW || !vu1_room(8)) return;
    comp_batch(blk, n, imm_tex, 1, imm_org, 1.0f / imm_inv);
    for (i = 0; i < n; i++) comp_put((unsigned char *)blk, n, (i & ~3) + strip4[i & 3], imm_v[i], imm_org, imm_inv);
    comp_ref(frame_pk, blk, qw);
    imm_qw += qw;
    frame_tris += n / 2;
}
/* 4 por quadrilatero, em volta */
void vu1_imm_vertex(float x, float y, float z, float r, float g, float b, float u, float v)
{
    float *d;
    if (!imm_tex) return;
    d = imm_v[imm_n++];
    d[0] = x; d[1] = y; d[2] = z; d[4] = d[5] = d[6] = d[7] = 0.0f; d[8] = r; d[9] = g; d[10] = b; d[12] = u; d[13] = v;
    if (imm_n == BATCH_QUAD) imm_flush();
}
void vu1_imm_end(void) { if (imm_tex) imm_flush(); }

/* bloco com as constantes e as matrizes dos ossos; pers: com o giro na escala das malhas de vu1_mesh_char. NULL se nao coube */
static const float *skin_block(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int pers, int *qw)
{
    float *blk;
    int b, i;
    if (!ready) return 0;
    if (nbones > VU1_MAX_BONES) nbones = VU1_MAX_BONES;
    blk = arena_alloc(CONST_QW + 4 * nbones + (nbones == 1));
    if (!blk) return 0;
    if (nbones == 1) blk[(CONST_QW + 4) * 4] = blk[(CONST_QW + 4) * 4 + 1] = blk[(CONST_QW + 4) * 4 + 2] = blk[(CONST_QW + 4) * 4 + 3] = 0.0f;     /* compactas: a matriz ja e a do modelo */
    memcpy(blk, consts, sizeof(consts));
    {   /* a neblina e uma so para a pessoa (ou o objeto) inteira, medida no meio dela; nos lotes sem textura ela entra na cor */
        const float *m = bone_view[0];
        float f = fog_a + fog_b * (m[11] + (pers ? 0.9f * m[9] : 0.0f)), n, noite = amb_tint[3], s = (1.0f - tint_amt) * (1.0f - noite), k = kd * (pers ? CSK_LUZ : 1.0f);
        f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
        n = 1.0f - f;
        blk[0] = cam_luz[0] / cam_sx * k * s; blk[1] = cam_luz[1] / cam_sy * k * s; blk[2] = -cam_luz[2] * k * s; blk[3] = s;
        for (i = 0; i < 4; i++) blk[4 + i] = blk[i] * n;
        tint_amt *= 1.0f - noite;      /* primeiro a tinta dele (inimigo irritado, capim da cor do chao), depois a da noite por cima */
        blk[16] = tint_r * tint_amt + amb_tint[0] * noite; blk[17] = tint_g * tint_amt + amb_tint[1] * noite; blk[18] = tint_b * tint_amt + amb_tint[2] * noite; blk[19] = s;
        for (i = 0; i < 3; i++) blk[8 + i] = blk[16 + i] * n + fog_cor[i] * f;
        blk[27] = 255.0f * n - 1.0f;
        blk[28] = 0.5f * CSK_LUZ / cam_sx; blk[29] = -0.5f * CSK_LUZ / cam_sy; blk[30] = 0.5f;         /* reflexo: s, t pela normal girada (na escala compacta) */
    }
    for (b = 0; b < nbones; b++) poe_colunas(blk + (CONST_QW + 4 * b) * 4, bone_view[b], pers ? CSK_ESC : 1.0f);
    *qw = CONST_QW + 4 * nbones + (nbones == 1);
    return blk;
}

/* o de um personagem, pronto para vu1_skin_again */
const float *vu1_skin_prepare(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int *qw)
{
    return skin_block(bone_view, nbones, kd, tint_r, tint_g, tint_b, tint_amt, 1, qw);
}

static void begin_block(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int pers)
{
    int qw = 0;
    const float *blk;
    if (!ready) return;
    skin_ok = 0;
    static_set = 0;
    blk = skin_block(bone_view, nbones, kd, tint_r, tint_g, tint_b, tint_amt, pers, &qw);
    if (!blk) return;
    upload(blk, qw);
    skin_ok = 1;
    skin_blk = blk; skin_qw = qw;
}
void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt)
{
    begin_block(bone_view, nbones, kd, tint_r, tint_g, tint_b, tint_amt, 0);
}
void vu1_begin_char(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt)
{
    begin_block(bone_view, nbones, kd, tint_r, tint_g, tint_b, tint_amt, 1);
}

const float *vu1_skin_block(int *qw)
{
    *qw = skin_qw;
    return skin_ok ? skin_blk : 0;
}

void vu1_skin_again(const float *blk, int qw)
{
    if (!ready || !blk) return;
    static_set = 0;
    skin_ok = 1; skin_blk = blk; skin_qw = qw;
    upload(blk, qw);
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

static void seg_manda(void)
{
    FlushCache(0);
    dma_channel_send_chain(DMA_CHANNEL_VIF1, (void *)((u32)seg & 0x0FFFFFFF), 0, DMA_FLAG_TRANSFERTAG, 0);      /* sem esperar: roda junto com o EE */
    in_flight = 1;
    seg = frame_pk->next;
    seg_tris = frame_tris;
    seg_pend = 0;
}

void vu1_frame_push(int min)
{
    if (!ready || VIF1_OCUPADA) return;
    if (!seg_pend && (!vu1_junto || kicked || frame_tris - seg_tris < min || frame_pk->next == seg)) return;
    if (!plat_gs_livre()) return;                        /* o fundo da tela ainda esta indo para o GS pelo GIF */
    if (!seg_pend) packet2_utils_vu_add_end_tag(frame_pk);
    seg_manda();
}

/* fecha o pedaco de um jeito que o fim do DMA so chega quando o desenho acabou de verdade: o FLUSH espera a VU1 e o GIF (PATH1) terminarem, e
   os NOPs depois enchem a FIFO do VIF */
static void seg_fecha(void)
{
    int k;
    packet2_chain_open_cnt(frame_pk, 0, 0, 0);
    packet2_vif_flush(frame_pk, 0);
    /* 2 codigos no tag + 68 = 17 qwords certinhos (contagem quebrada desalinha a cadeia DMA) */
    for (k = 0; k < 69; k++) packet2_vif_nop(frame_pk, 0);
    packet2_chain_close_tag(frame_pk);
    packet2_utils_vu_add_end_tag(frame_pk);
    seg_pend = 1;
}

void vu1_frame_kick(void)
{
    if (!ready || kicked) return;
    kicked = 1;
    if (frame_tris == 0) return;
    seg_fecha();
    vu1_frame_push(0);
}

int vu1_frame_busy(void) { return ready && (seg_pend || VIF1_OCUPADA); }

/* espera a VU1/GS acabar o quadro (e manda o ultimo pedaco, se ele ainda esperava a vez). Se passar de 0,5 s (VU1 ou GIF travados), reinicia o
   caminho (DMA do VIF1, VIF1, VU1 e GIF) em vez de travar o jogo, e conta no medidor */
void vu1_frame_wait(void)
{
    unsigned int t0;
    if (!ready || (!in_flight && !seg_pend)) return;
    t0 = cycles();
    while (vu1_frame_busy()) {
        if (seg_pend) vu1_frame_push(0);
        if (cycles() - t0 > 147456000u) {
            vu1_hang_count++;
            seg_pend = 0;
            plat_gpu_reset();          /* DMAs, VIF1, VU1, GIF e GS (e deixa os canais prontos de novo) */
            break;
        }
    }
    in_flight = 0;
}

/* alguem precisa do GIF no meio da cena (a fila do EE encheu, a roupa do heroi mudou): a VU1 desenha tudo o que ja recebeu e para */
void vu1_frame_drena(void)
{
    if (!ready) return;
    if (!kicked && (in_flight || seg != frame_pk->base)) seg_fecha();      /* nada foi mandado ainda neste quadro: ela esta parada */
    vu1_frame_wait();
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
