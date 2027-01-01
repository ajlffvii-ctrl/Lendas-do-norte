/* Simulador do PC com a VU1 de verdade: em vez da imitacao de vu1_host.c, usa o src/vu1.c do PS2 (com os cabecalhos e o packet2 do PS2SDK), e a cadeia
   DMA que ele monta passa aqui por um DMAC, um VIF1, o microprograma (src/vu1_draw.vsm traduzido para C por tools/vu_c.py) e um GIF, que entrega os
   triangulos ao rasterizador do simulador. Confere o caminho inteiro do console sem o console. Montagem: host/monta_emu.sh PASTA_DO_PS2SDK.
   EMU_TARDE=1: cada coisa no momento mais tarde que o PS2 permite: o microprograma so roda quando alguem espera por ele, o GS so le a saida de um
                lote quando o seguinte manda a dele, e a cadeia so e lida quando perguntam se ela acabou. Se algo fosse escrito por cima antes da
                hora, a imagem mudaria.
   EMU_ACASO=n: a VIF1 e o GS demoram um tempo sorteado a cada envio (os pedacos do quadro cortam em lugares diferentes).
   EMU_SERIE=1: o quadro em serie (vu1_junto = 0).
   EMU_TEMPO=1: estima os tempos do PS2 e mostra a media do quadro; com NODRAW=1. O EE de cada etapa e o tempo dela neste simulador vezes K[], acertado
                pelo medidor do console na entrada da vila (versao 311); EMU_K multiplica tudo */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <math.h>
#include <time.h>
#include "../src/render.h"
static int vif_ocupada(void);
#define VIF1_OCUPADA (vif_ocupada())
#include "../src/vu1.c"

/* os ponteiros das cadeias DMA tem 31 bits e o PS2SDK ainda corta em 256 MB: o programa e montado sem PIE, o malloc fica so no comeco da memoria e
   os enderecos nao sao sorteados (ele se chama de novo com isso desligado) */
#include <sys/personality.h>
#include <unistd.h>
static void __attribute__((constructor(101))) memoria_baixa(int argc, char **argv, char **envp)
{
    int p = personality(0xffffffff);
    (void)argc;
    if (p != -1 && !(p & ADDR_NO_RANDOMIZE) && personality((unsigned)p | ADDR_NO_RANDOMIZE) != -1) execve("/proc/self/exe", argv, envp);
    mallopt(M_MMAP_MAX, 0); mallopt(M_TRIM_THRESHOLD, 1 << 30);
}

static int tarde, acaso, tempo, serie, lido;
static void le_env(void)
{
    if (lido) return;
    lido = 1;
    tarde = getenv("EMU_TARDE") != 0; acaso = getenv("EMU_ACASO") ? atoi(getenv("EMU_ACASO")) : 0; tempo = getenv("EMU_TEMPO") != 0; serie = getenv("EMU_SERIE") != 0;
    srand((unsigned)acaso);
    if (serie) vu1_junto = 0;
}
extern int host_frame;
extern const char *volatile plat_where_game;
#define ERRO(...) do { static int n_; if (n_++ < 10) { fprintf(stderr, "EMU ERRO q%d %s: ", host_frame, plat_where_game); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } emu_erros++; } while (0)
static long emu_erros, emu_envios, emu_lotes, emu_tris, emu_quadros;

/* ---------- relogio (EMU_TEMPO): em ms do PS2 ---------- */
static double fora;                        /* tempo do PC gasto neste arquivo, que o PS2 nao gasta */
static double cpu_ms(void) { struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec * 1e-6; }
enum { E_LOG, E_CEU, E_TER, E_CEN, E_MOR, E_OUT, E_JOG, E_HUD, E_N };
static const double K[E_N] = { 12, 38, 40, 37, 35, 67, 24, 30 };
static double m_et[E_N]; static int etapa;
static double agora(void)
{
    static double k, ant, t; double c = cpu_ms() - fora, d;
    if (k == 0.0) { k = getenv("EMU_K") ? atof(getenv("EMU_K")) : 1.0; ant = c; }
    d = (c - ant) * K[etapa] * k; ant = c; t += d; m_et[etapa] += d;
    return t;
}
void emu_marca(int i)
{   /* (as marcas de game.c dizem a etapa que acabou) */
    static const signed char prox[10] = { -1, E_CEN, E_MOR, 0, E_HUD, 0, E_CEU, E_HUD, E_OUT, E_JOG };
    if (tempo) agora();
    etapa = i ? prox[i] : etapa == E_CEU ? E_TER : E_LOG;
}
#define CIC (1.0 / 294912.0)               /* um ciclo do EE em ms */
static double t_vif, t_vu, t_gif, vif_ate, gs_ceu, q_ini, vu_ini, vu_trab;
static double m_ee, m_vu, m_tot, m_ini, m_trab, m_seg, m_pior; static int m_n, seg_q;

/* ---------- VU1 ---------- */
static unsigned M[1024][4] __attribute__((aligned(16)));
static int vu_top, vu_tops, vu_base, vu_ofst, vu_dbf, roda_pend, roda_top, kick_pend = -1;
static double kick_ciclo;
static int ftoi(float f) { return f >= 2147483648.0f ? 2147483647 : f < -2147483648.0f ? (int)0x80000000 : (int)f; }
static int gif_pacote(const unsigned (*p)[4], int max, int vu);
static int kick_qw(int a)
{   /* quantos qwords tem o pacote GIF em a */
    int n = 0;
    for (;;) {
        const unsigned *t = M[(a + n) & 1023]; int nl = (int)(t[0] & 0x7fff), flg = (int)(t[1] >> 26 & 3), nr = (int)(t[1] >> 28) ? (int)(t[1] >> 28) : 16;
        n += 1 + (flg == 0 ? nl * nr : flg == 1 ? (nl * nr + 1) / 2 : nl);
        if (t[0] & 0x8000 || n > 1024) return n;
    }
}
static void kick_le(void)
{   /* o GS le a saida do lote que esperava */
    static unsigned p[1024][4]; int i, n;
    if (kick_pend < 0) return;
    n = kick_qw(kick_pend);
    for (i = 0; i < n && i < 1024; i++) memcpy(p[i], M[(kick_pend + i) & 1023], 16);
    kick_pend = -1;
    gif_pacote((const unsigned (*)[4])p, n, 1);
}
static double tri_px;
static void vu_xgkick(int a, long cic)
{
    kick_le();                              /* o XGKICK espera o anterior sair */
    kick_ciclo = (double)cic;
    kick_pend = a & 1023;
    if (!tarde) kick_le();
}
#include "vu1_prog.h"
static void vu_agora(void)
{
    long c;
    double ini, px0 = tri_px;
    int qw;
    if (!roda_pend) return;
    roda_pend = 0;
    vu_top = roda_top;
    c = vu_roda();
    emu_lotes++;
    if (!tempo) return;
    ini = t_vu;                             /* (posto pelo MSCAL) */
    qw = 200;
    t_vu = ini + (double)c * CIC; vu_trab += (double)c * CIC;
    { double ped = ini + kick_ciclo * CIC; if (t_gif > ped) { t_vu += t_gif - ped; ped = t_gif; } t_gif = ped + (2.0 * qw > (tri_px - px0) * 0.25 ? 2.0 * qw : (tri_px - px0) * 0.25) * CIC; }
}

/* ---------- GIF e GS ---------- */
extern float host_dens;
void emu_imagem(int op, const void *p, int a);          /* platform_host.c: roupa na vaga dos moradores */
static int gs_tex, gs_prim, gs_kick; static float gs_lod;
static SV gs_v[3]; static int gs_n, gs_adc;
static float gs_s, gs_t, gs_q; static SV gs_cor;
static void gs_vert(int x, int y, float z, int f, int adc, int tex)
{
    SV *v;
    if (gs_n == 3) { gs_v[0] = gs_v[1]; gs_v[1] = gs_v[2]; gs_n = 2; }
    v = &gs_v[gs_n++];
    *v = gs_cor;
    v->x = (float)x / 16.0f - 2048.0f; v->y = (float)y / 16.0f - 2048.0f; v->q = z / 16777215.0f; v->f = (unsigned char)f;
    if (tex) { v->u = gs_s / gs_q; v->v = gs_t / gs_q; }
    if (gs_n < 3) return;
    if (!adc) {
        float ar = (gs_v[1].x - gs_v[0].x) * (gs_v[2].y - gs_v[0].y) - (gs_v[2].x - gs_v[0].x) * (gs_v[1].y - gs_v[0].y);
        emu_tris++; tri_px += fabsf(ar) * 0.5f < 286720.0f ? fabsf(ar) * 0.5f : 286720.0f;
        host_dens = gs_lod;
        if (ar != 0.0f) { if (tex) plat_tri_tex(&gs_v[0], &gs_v[1], &gs_v[2], gs_tex); else plat_tri(&gs_v[0], &gs_v[1], &gs_v[2]); }
        host_dens = 0.0f;
    }
    if ((gs_prim & 7) == 3) gs_n = 0;       /* triangulos soltos; na faixa (4) ficam os dois ultimos */
}
static int gif_pacote(const unsigned (*p)[4], int max, int vu)
{
    int i = 0;
    for (;;) {
        const unsigned *t = p[i++];
        int nl = (int)(t[0] & 0x7fff), eop = (int)(t[0] >> 15 & 1), pre = (int)(t[1] >> 14 & 1), flg = (int)(t[1] >> 26 & 3), nr = (int)(t[1] >> 28), l, r;
        unsigned long long regs = (unsigned long long)t[2] | (unsigned long long)t[3] << 32;
        if (!nr) nr = 16;
        if (flg == 2) { i += nl; if (i > max) ERRO("imagem passa do pacote"); if (eop) return i; continue; }
        if (flg != 0) { ERRO("GIF: formato %d", flg); return i; }
        if (pre && nl) { gs_prim = (int)(t[1] >> 15 & 0x7ff); gs_n = 0; if ((gs_prim & 7) != 3 && (gs_prim & 7) != 4) ERRO("PRIM %x", gs_prim); }
        for (l = 0; l < nl; l++)
            for (r = 0; r < nr; r++) {
                const unsigned *q = p[i++];
                if (i > max) { ERRO("pacote GIF sem fim (%d de %d)", i, max); return i; }
                switch (regs >> r * 4 & 15) {
                case 1: gs_cor.r = (unsigned char)q[0]; gs_cor.g = (unsigned char)q[1]; gs_cor.b = (unsigned char)q[2];
                    if ((q[0] | q[1] | q[2]) > 255u) ERRO("cor fora da faixa %d %d %d", q[0], q[1], q[2]);
                    if (vu && q[3] != 128) ERRO("alfa %u", q[3]);
                    break;
                case 2: memcpy(&gs_s, q, 4); memcpy(&gs_t, q + 1, 4); memcpy(&gs_q, q + 2, 4); break;
                case 4: gs_vert((int)(q[0] & 0xffff), (int)(q[1] & 0xffff), (float)(q[2] >> 4 & 0xffffff), (int)(q[3] >> 4 & 255), (int)(q[3] >> 15 & 1), gs_prim >> 4 & 1); break;       /* XYZF2 */
                case 5: gs_vert((int)(q[0] & 0xffff), (int)(q[1] & 0xffff), (float)(q[2] & 0xffffff), 255, (int)(q[3] >> 15 & 1), gs_prim >> 4 & 1); break;                            /* XYZ2 */
                case 14: switch (q[2] & 255) {
                    case 0x06: gs_tex = (int)(q[0] & 255); if (q[0] >> 8 != 0x45) ERRO("TEX0 estranho %08x", q[0]); break;
                    case 0x14: { int k = (int)(q[1] & 0xfff); k = k & 0x800 ? k - 4096 : k; gs_lod = k ? 457.0f * powf(2.0f, ((float)k - 4.0f) / 16.0f) : 0.0f; break; }
                    case 0x34: break;
                    case 0x7f: { void *im; memcpy(&im, q, sizeof im); emu_imagem((int)(q[3] >> 8 & 255), im, (int)(q[3] >> 16)); break; }
                    default: ERRO("registrador %02x pelo A+D", q[2] & 255);
                    } break;
                default: ERRO("registrador %d no GIFtag", (int)(regs >> r * 4 & 15));
                }
            }
        if (eop) return i;
        if (i >= max) { ERRO("pacote GIF sem EOP"); return i; }
    }
}

/* ---------- VIF1 ---------- */
typedef struct { unsigned w; int fase; } Pal;         /* palavra e o lugar dela no qword (0 a 3) */
static Pal *pal; static int npal, mpal;
static void poe(unsigned w, int fase) { if (npal == mpal) pal = (Pal *)realloc(pal, (size_t)(mpal = mpal ? mpal * 2 : 1 << 16) * sizeof *pal); pal[npal].w = w; pal[npal++].fase = fase; }
static void vif_roda(void)
{
    static int cl = 1, wl = 1, flush_ok;
    int i = 0;
    while (i < npal) {
        unsigned c = pal[i].w; int cmd = (int)(c >> 24 & 0x7f), num = (int)(c >> 16 & 255), imm = (int)(c & 0xffff), fase = pal[i++].fase;
        if ((cmd & 0x60) == 0x60) {
            int vn = cmd >> 2 & 3, vl = cmd & 3, nc = vn + 1, bits = vl == 0 ? 32 : vl == 1 ? 16 : 8, n = num ? num : 256, a = (imm & 0x3ff) + (imm & 0x8000 ? vu_tops : 0), tot = (n * nc * bits + 31) / 32, k, j;
            static unsigned char b[256 * 16 + 16];
            if (cmd & 0x10) ERRO("UNPACK com mascara");
            if (i + tot > npal) { ERRO("UNPACK sem dados"); return; }
            for (k = 0; k < tot; k++) memcpy(b + k * 4, &pal[i + k].w, 4);
            i += tot;
            if (!(imm & 0x8000) && roda_pend) ERRO("constantes trocadas com o microprograma rodando");
            for (k = 0; k < n; k++) {
                int d = (a + k / wl * cl + k % wl) & 1023;
                unsigned v[4] = { 0xdeadbeefu, 0xdeadbeefu, 0xdeadbeefu, 0xdeadbeefu };
                for (j = 0; j < nc; j++) {
                    int o = k * nc + j;
                    v[j] = vl == 0 ? ((unsigned *)b)[o] : vl == 1 ? (imm & 0x4000 ? ((unsigned short *)b)[o] : (unsigned)(int)((short *)b)[o]) : (imm & 0x4000 ? b[o] : (unsigned)(int)((signed char *)b)[o]);
                }
                memcpy(M[d], v, 16);
            }
            if (tempo) t_vif += 2.0 * (n > tot / 4 ? n : tot / 4) * CIC;
            continue;
        }
        switch (cmd) {
        case 0x00: break;
        case 0x01: cl = imm & 255; wl = imm >> 8; if (wl > cl) ERRO("STCYCL %x", imm); break;
        case 0x02: vu_ofst = imm & 0x3ff; vu_dbf = 0; vu_tops = vu_base; break;
        case 0x03: vu_base = imm & 0x3ff; break;
        case 0x10: vu_agora(); if (tempo && t_vu > t_vif) t_vif = t_vu; break;                                              /* FLUSHE */
        case 0x11: vu_agora(); kick_le(); if (tempo) { if (t_vu > t_vif) t_vif = t_vu; if (t_gif > t_vif) t_vif = t_gif; } flush_ok = 1; break;      /* FLUSH */
        case 0x14:                                                                                                          /* MSCAL */
            vu_agora();
            if (imm) ERRO("MSCAL %d", imm);
            roda_pend = 1; roda_top = vu_tops;
            vu_dbf ^= 1; vu_tops = vu_base + (vu_dbf ? vu_ofst : 0);
            if (tempo) { if (t_vu > t_vif) t_vif = t_vu; t_vu = t_vif; }
            if (!tarde) vu_agora();
            flush_ok = 0;
            break;
        case 0x50: {                                                                                                        /* DIRECT */
            static unsigned (*g)[4]; int n = imm ? imm : 65536, k;
            if (fase != 3) ERRO("DIRECT fora do lugar (%d)", fase);
            if (!flush_ok) ERRO("DIRECT sem FLUSH");
            if (i + n * 4 > npal) { ERRO("DIRECT sem dados"); return; }
            g = (unsigned (*)[4])realloc(g, (size_t)n * 16);
            for (k = 0; k < n * 4; k++) g[k / 4][k & 3] = pal[i + k].w;
            i += n * 4;
            if (gif_pacote((const unsigned (*)[4])g, n, 0) != n) ERRO("DIRECT de %d qwords nao acaba no fim", n);
            if (tempo) { t_vif += 2.0 * n * CIC; if (t_gif < t_vif) t_gif = t_vif; }
            break; }
        case 0x4a: i += (num ? num : 256) * 2; break;                                                                       /* MPG */
        default: ERRO("codigo VIF %02x", cmd); return;
        }
    }
    npal = 0;
}

/* ---------- DMAC ---------- */
static unsigned cadeia_em; static int espera, gs_espera;
static void cadeia(unsigned a)
{
    unsigned pilha[2]; int np = 0, n = 0, k;
    for (;;) {
        const unsigned *t = (const unsigned *)(size_t)a; unsigned ende = t[1] & 0x7fffffffu, d, prox; int qwc = (int)(t[0] & 0xffff), id = (int)(t[0] >> 28 & 7), fim = 0;
        if (a & 15 || ++n > 200000) { ERRO("cadeia DMA perdida em %08x", a); return; }
        poe(t[2], 2); poe(t[3], 3);
        d = a + 16; prox = a + 16 + (unsigned)qwc * 16;
        switch (id) {
        case 1: break;                                                  /* CNT */
        case 2: prox = ende; break;                                     /* NEXT */
        case 3: case 4: d = ende; prox = a + 16; break;                 /* REF */
        case 0: d = ende; fim = 1; break;                               /* REFE */
        case 5: if (np == 2) { ERRO("CALL demais"); return; } pilha[np++] = prox; prox = ende; break;
        case 6: if (!np) fim = 1; else prox = pilha[--np]; break;
        default: fim = 1;                                               /* END */
        }
        for (k = 0; k < qwc * 4; k++) poe(((const unsigned *)(size_t)d)[k], k & 3);
        if (tempo) t_vif += (16.0 + 2.0 * qwc * 0.5) * CIC;
        if (fim) break;
        a = prox;
    }
    vif_roda();
}
static void cadeia_agora(void)
{
    double c0;
    if (!cadeia_em) return;
    c0 = cpu_ms();
    { unsigned a = cadeia_em; cadeia_em = 0; cadeia(a); }
    if (tempo) { if (!tarde) {} vif_ate = t_vif; }
    fora += cpu_ms() - c0;
}
int dma_channel_send_chain(int canal, void *dados, int qw, int flags, int spr)
{
    (void)canal; (void)qw; (void)flags; (void)spr;
    le_env();
    if (cadeia_em || espera > 0) ERRO("DMA da VIF1 comecado com ela ocupada");
    emu_envios++; seg_q++;
    cadeia_em = (unsigned)(size_t)dados;
    if (tempo) { double t = agora(); if (seg_q == 1) vu_ini = t; if (t > t_vif) t_vif = t; }
    espera = acaso ? rand() % 12 : tarde ? 1 : 0;
    if (!tarde) cadeia_agora();
    return 0;
}
static int vif_ocupada(void)
{
    le_env();
    if (tempo) return agora() < vif_ate;
    if (espera > 0) { espera--; return 1; }
    cadeia_agora();                         /* (tarde) a cadeia so e lida agora: o que mudou depois do envio apareceria */
    return 0;
}
int plat_gs_livre(void)
{
    if (tempo) return agora() >= gs_ceu;
    if (gs_espera > 0) { gs_espera--; return 0; }
    return 1;
}
void dma_channel_send_packet2(packet2_t *p, int canal, u8 flush) { (void)flush; if (canal == DMA_CHANNEL_VIF1) { le_env(); cadeia_em = 0; cadeia((unsigned)(size_t)p->base); } }
int dma_channel_initialize(int c, void *h, int f) { (void)c; (void)h; (void)f; return 0; }
void dma_channel_fast_waits(int c) { (void)c; }
int dma_channel_wait(int c, int t) { (void)c; (void)t; return 0; }
void FlushCache(int a) { (void)a; }
void SyncDCache(void *a, void *b) { (void)a; (void)b; }
u32 VU1Lendas_CodeStart, VU1Lendas_CodeEnd;

/* ---------- o que o resto do simulador espera de vu1_host.c ---------- */
float host_mem_mb = 14.0f;
int vu1_skin_ready(void) { return ready; }
long vu1_host_bytes(void) { return 0; }

/* imagens que vao no meio da cena (a roupa da vez, o mapa, o estado dos cabelos): um pacote GIF de mentira que avisa o simulador na hora certa */
static void manda_imagem(int op, const void *p, int a)
{
    static unsigned anel[4096][4] __attribute__((aligned(16))); static int n;
    unsigned *g = anel[n & 4094]; n += 2;
    g[0] = 1u | 1u << 15; g[1] = 1u << 28; g[2] = 0x0e; g[3] = 0;
    memcpy(g + 4, &p, sizeof p); g[6] = 0x7f; g[7] = (unsigned)op << 8 | (unsigned)a << 16;
    if (!vu1_stream(g, 2)) ERRO("sem lugar para a imagem");
}
void plat_outfit_npc(const void *image, int longe) { if (image && vu1_active()) manda_imagem(1, image, longe != 0); }
void plat_carta_tex(const void *image) { if (image && vu1_active()) manda_imagem(2, image, 0); }
void plat_hair_state(int on) { manda_imagem(3, 0, on); }

/* ---------- o quadro (chamado por platform_host.c) ---------- */
void emu_comeca(void) { q_ini = agora(); seg_q = 0; vu_ini = 0; vu_trab = 0; }
void emu_cena(void) { le_env(); gs_espera = acaso ? rand() % 20 : 0; if (tempo) gs_ceu = agora() + 1.0; }
void emu_fim(void)
{
    double ee = agora(), fim;
    static int vira;
    vu1_frame_kick();
    if (plat_fundo) { double c0 = cpu_ms(); plat_fundo(); if (tempo) fora += cpu_ms() - c0; }
    vu1_frame_wait();
    cadeia_agora(); vu_agora(); kick_le();
    emu_quadros++;
    if (vu1_frame_busy()) ERRO("quadro acabou com a VU1 ocupada");
    if (!tempo) return;
    fim = t_vu > t_gif ? t_vu : t_gif;
    if (fim < ee) fim = ee;
    fim += 2.5;                              /* efeitos, arvores de longe e HUD no GS */
    vira = getenv("EMU_DE") ? atoi(getenv("EMU_DE")) : 200;
    if (host_frame < vira) memset(m_et, 0, sizeof m_et);
    if (host_frame >= vira && host_frame < vira + 200) { m_ee += ee - q_ini; m_vu += fim - 2.5 - q_ini; m_tot += fim - q_ini; m_ini += vu_ini - q_ini; m_trab += vu_trab; m_seg += seg_q; m_n++; if (fim - q_ini > m_pior) m_pior = fim - q_ini; }
    t_vif = t_vu = t_gif = vif_ate = 0.0;
}
static void emu_sai(void) __attribute__((destructor));
static void emu_sai(void)
{
    if (!emu_quadros) return;
    fprintf(stderr, "EMU %ld quadros, %.1f envios, %.0f lotes e %.0f triangulos por quadro, %ld erros, VU1 reiniciada %d\n", emu_quadros, (double)emu_envios / emu_quadros, (double)emu_lotes / emu_quadros,
            (double)emu_tris / emu_quadros, emu_erros, vu1_hang_count);
    if (m_n) fprintf(stderr, "EMU TEMPO (ms): EE acaba em %.1f, VU1 comeca em %.1f e acaba em %.1f (trabalha %.1f, %.1f envios), quadro %.1f (pior %.1f)\n", m_ee / m_n, m_ini / m_n, m_vu / m_n, m_trab / m_n, m_seg / m_n, m_tot / m_n, m_pior);
    if (m_n) fprintf(stderr, "EMU ETAPAS (ms): LOG %.1f CEU %.1f TER %.1f CEN %.1f MOR %.1f OUT %.1f JOG %.1f HUD %.1f\n", m_et[0] / m_n, m_et[1] / m_n, m_et[2] / m_n, m_et[3] / m_n, m_et[4] / m_n, m_et[5] / m_n, m_et[6] / m_n, m_et[7] / m_n);
}
