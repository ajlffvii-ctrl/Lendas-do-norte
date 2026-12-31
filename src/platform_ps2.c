#include <unistd.h>
#include <string.h>
#include <malloc.h>
/* Lendas do Norte - camada PS2: video com gsKit, controle com libpad */
#include <stddef.h>
#include <math.h>
#include <stdlib.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <iopcontrol.h>
#include <libpad.h>
#include <gsKit.h>
#include <gsInline.h>
#include <dmaKit.h>
#include <debug.h>
#include "platform.h"
#include "vu1.h"
#include "tex.h"
#include "ui_data.h"
#include "chama_data.h"
#include "nuvem.h"

static GSGLOBAL *gs;
static char pad_buf[256] __attribute__((aligned(64)));
static int pad_ok;
static unsigned int last_count;
static float frame_dt = 1.0f / 60.0f;
static int prims;
static float work_ms;

static float wait_ms;
static unsigned int frame_start;

#ifndef LDN_SINGLEBUF
static int flipped_early;
#endif

static unsigned int read_count(void);
static void queue_exec(void);
static void dma_wait(void);
static void flip_screen(unsigned int done);

/* ---- vigia de travamento ---- */
volatile int plat_where;
const char *volatile plat_where_game = "";
static volatile unsigned int wd_frames;
static volatile int wd_hold;
void plat_watchdog_hold(int on) { wd_hold = on; }
static int wd_sema = -1, wd_main = -1;
static unsigned char wd_stack[16 * 1024] __attribute__((aligned(16)));
extern void game_debug(char *buf, int len);
extern void *_gp;

/* vsync: conta os quadros da TV (trava de 30 FPS), guarda onde o EE estava (PC) para a tela de
   travamento e acorda o vigia uma vez por segundo */
static volatile unsigned int vs_count, vs_time;
static volatile unsigned int wd_pc[4];
static int vs_ok;
int plat_gpu_resets;

static s32 wd_vsync(s32 cause)
{
    static int n;
    unsigned int epc, c;
    (void)cause;
    __asm__ volatile("mfc0 %0, $14" : "=r"(epc));
    __asm__ volatile("mfc0 %0, $9" : "=r"(c));
    vs_time = c;
    vs_count++;
    wd_pc[vs_count & 3] = epc;
    if (++n >= 60) { n = 0; if (wd_sema >= 0) iSignalSema(wd_sema); }
    ExitHandler();
    return 0;
}

static const char *where_name(int w)
{
    static const char *names[] = { "?", "ENTRADA", "LOGICA DO JOGO", "SOM", "DESENHO DO JOGO", "FILA DO GS",
                                   "ESPERA DMA DO GS", "ENVIO PARA A VU1", "ESPERA DA VU1", "EFEITOS/SOMBRAS",
                                   "TROCA DE TELA", "FILA DO GS (MEIO DO QUADRO)" };
    return w >= 0 && w < (int)(sizeof(names) / sizeof(names[0])) ? names[w] : "?";
}

static void wd_thread(void *arg)
{
    unsigned int last = wd_frames;
    int stall = 0, rs[5] = { 0, 0, 0, 0, 0 }, k = 0, storm;
    (void)arg;
    for (;;) {
        WaitSema(wd_sema);
        if (wd_hold) { stall = 0; last = wd_frames; continue; }    /* gravando no Memory Card */
        /* o video reiniciando sem parar (8 vezes em 5 s) tambem conta como travado */
        rs[k] = plat_gpu_resets;
        k = (k + 1) % 5;
        storm = plat_gpu_resets - rs[k] >= 8;
        if (wd_frames != last && !storm) { last = wd_frames; stall = 0; continue; }
        if (!storm && ++stall < 5) continue;
        if (wd_main >= 0) SuspendThread(wd_main);
        {
            char buf[256];
            init_scr();
            scr_printf("\n\n   LENDAS DO NORTE - O JOGO TRAVOU\n\n");
            scr_printf("   ETAPA DO QUADRO: %s\n", where_name(plat_where));
            scr_printf("   ETAPA DO JOGO:   %s\n\n", plat_where_game ? plat_where_game : "");
            scr_printf("   QUADRO %u   MEMORIA LIVRE %.1f MB\n", last, plat_free_mb());
            scr_printf("   VU1: %d MALHAS, %d SEM MEMORIA, %d TRAVAMENTOS   GS REINICIADO %d\n", vu1_mesh_count(),
                       vu1_fail_count, vu1_hang_count, plat_gpu_resets);
            scr_printf("   DMA %X/%X ST %X PCR %X VIF %X GIF %X CSR %X\n",
                       (unsigned)(*(volatile u32 *)0x10009000), (unsigned)(*(volatile u32 *)0x1000A000),
                       (unsigned)(*(volatile u32 *)0x1000E010 & 0x3FF), (unsigned)(*(volatile u32 *)0x1000E020 & 0x3FF),
                       (unsigned)(*(volatile u32 *)0x10003C00), (unsigned)(*(volatile u32 *)0x10003020),
                       (unsigned)(*(volatile u64 *)0x12001000 & 0xFFFF));
            scr_printf("   PC %08X %08X %08X %08X\n\n", wd_pc[0], wd_pc[1], wd_pc[2], wd_pc[3]);
            game_debug(buf, sizeof(buf));
            scr_printf("   %s\n\n", buf);
            scr_printf("   TIRE UMA FOTO DESTA TELA E MANDE NO CHAT\n");
        }
        for (;;) SleepThread();
    }
}

void plat_watchdog_start(void)
{
    ee_sema_t sm;
    ee_thread_t th;
    if (wd_sema >= 0) return;
    wd_main = GetThreadId();
    ChangeThreadPriority(wd_main, 64);          /* o vigia (16) passa na frente se o jogo travar num laco */
    sm.init_count = 0; sm.max_count = 1; sm.option = 0;
    wd_sema = CreateSema(&sm);
    if (wd_sema < 0) return;
    memset(&th, 0, sizeof(th));
    th.func = (void *)wd_thread;
    th.stack = wd_stack;
    th.stack_size = sizeof(wd_stack);
    th.gp_reg = &_gp;
    th.initial_priority = 16;
    {
        int t = CreateThread(&th);
        if (t >= 0) StartThread(t, NULL);
    }
}
static float queue_ms, queue_acc;
float plat_queue_ms(void) { return queue_ms; }

/* fila dos desenhos do EE. Em serie ela vai ao GS a cada 1200 desenhos (ate 250 KB), entao 384 KB por lado bastam: o gsKit separa
   1 MB por lado e mais 256 KB para uma fila permanente que nao usamos, e esses 1,5 MB faltavam para o chao de longe caber na VU1 */
#if defined(LDN_SERIAL) || defined(LDN_SINGLEBUF)
#define QUEUE_KB 384
#else
#define QUEUE_KB 1024
#endif

static void count_prim(void)
{
#if defined(LDN_SERIAL) || defined(LDN_SINGLEBUF)
    GSQUEUE *q = gs->CurQueue;
    if (++prims >= 1200 || (u32)q->pool_cur + 98304 >= (u32)q->pool_max[q->dbuf]) {
        unsigned int t0 = read_count();
        int w = plat_where;
        plat_where = 11;
        queue_exec();
        plat_where = w;
        queue_acc += (float)(read_count() - t0) / 294912.0f;
        prims = 0;
    }
#else
    /* fila quase cheia (muito desenho pelo EE): mostra o quadro anterior agora e ja manda
       o que este quadro tem; o resto vai no fim */
    GSQUEUE *q = gs->CurQueue;
    prims++;
    if ((u32)q->pool_cur + 262144 >= (u32)q->pool_max[q->dbuf]) {
        if (!flipped_early) {
            vu1_frame_wait();
            flip_screen(vs_count - 1);
            flipped_early = 1;
        }
        queue_exec();
        dma_wait();
        prims = 0;
    }
#endif
}

/* ---- esperas do GS/DMA com limite ----
   O gsKit espera sem limite (FINISH do GS e fim dos DMAs). Se a VU1, o GIF ou o GS travarem, o jogo
   congelava para sempre. Aqui cada espera tem 0,5 s; passou disso, o caminho grafico e reiniciado
   (perde-se um quadro) e o jogo segue. */
#define R32(a) (*(volatile u32 *)(a))
#define GS_CSR_REG (*(volatile u64 *)0x12001000)
#define HALF_SEC 147456000u

static int dma_idle(void)
{
    /* mesma condicao do bc0f do dmaKit: todo canal marcado no PCR terminou (CIS) */
    return (R32(0x1000E020) & 0x3FF & ~R32(0x1000E010)) == 0 && !(R32(0x1000A000) & 0x100);
}

static void sync_gs_packet(u64 *pk)
{
    unsigned int t0;
    SyncDCache(pk, pk + 4);
    GS_CSR_REG = 2;                                    /* limpa o FINISH antigo */
    R32(0x1000E010) = 1 << 2;                          /* CIS do GIF */
    R32(0x1000A020) = 2;                               /* D2_QWC */
    R32(0x1000A010) = (u32)pk & 0x0FFFFFFF;            /* D2_MADR */
    R32(0x1000A000) = 0x101;                           /* D2_CHCR: da memoria, normal, comeca */
    t0 = read_count();
    while ((R32(0x1000A000) & 0x100) || !(GS_CSR_REG & 2))
        if (read_count() - t0 > HALF_SEC / 25) break;  /* 20 ms */
}

/* roupa dos moradores: o que a vaga da memoria de video vai ter neste ponto do quadro (ver plat_outfit_npc) */
static const TexImage *npc_img;
static int npc_near;                 /* com o nivel de 256x256 (senao, so de 128x128 para baixo) */

void plat_gpu_reset(void)
{
    static u64 pk[4] __attribute__((aligned(64)));
    plat_gpu_resets++;
    npc_img = 0;                                       /* o envio de uma textura pode ter ficado pela metade */
    /* para os DMAs do VIF1 (cena da VU1) e do GIF (fila do EE) */
    R32(0x1000F590) = R32(0x1000F520) | 0x10000;       /* D_ENABLEW: suspende o DMAC */
    R32(0x10009000) &= ~0x100u;
    R32(0x1000A000) &= ~0x100u;
    R32(0x1000F590) = R32(0x1000F520) & ~0x10000u;
    R32(0x10003C10) = 1;                               /* VIF1_FBRST: reinicia o VIF1 */
    __asm__ volatile("ctc2 %0, $vi28" : : "r"(0x200)); /* FBRST: reinicia a VU1 */
    R32(0x10003000) = 1;                               /* GIF_CTRL: reinicia o GIF */
    GS_CSR_REG = 1;                                    /* GS parado num SIGNAL: libera */
    vu1_after_reset();                                 /* VIF1 de novo pronto (e o canal termina normal) */
    /* um FINISH pelo GIF: o canal 2 termina normal e o GS avisa que esta livre */
    pk[0] = GIF_TAG(1, 1, 0, 0, 0, 1);
    pk[1] = GIF_AD;
    pk[2] = 0;
    pk[3] = GS_FINISH;
    sync_gs_packet(pk);
    gs->FirstFrame = GS_SETTING_ON;
}

/* espera os DMAs terminarem (antes de mandar outro) */
static void dma_wait(void)
{
    unsigned int t0 = read_count();
    while (!dma_idle())
        if (read_count() - t0 > HALF_SEC) { plat_gpu_reset(); break; }
}

/* manda a fila do EE ao GS: antes espera a fila anterior chegar inteira ao GS (FINISH) */
static void queue_exec(void)
{
    unsigned int t0 = read_count();
    while ((!gs->FirstFrame && !(GS_CSR_REG & 2)) || !dma_idle())
        if (read_count() - t0 > HALF_SEC) { plat_gpu_reset(); break; }
    gs->FirstFrame = GS_SETTING_ON;    /* ja esperamos: o gsKit nao espera de novo (sem limite) */
    gsKit_queue_exec(gs);
}

#if defined(LDN_SERIAL) || defined(LDN_SINGLEBUF)
/* espera o GS desenhar tudo o que ja recebeu: a ultima fila termina com um FINISH */
static void queue_wait(void)
{
    unsigned int t0 = read_count();
    while (!(GS_CSR_REG & 2) || !dma_idle())
        if (read_count() - t0 > HALF_SEC) { plat_gpu_reset(); break; }
}
#endif

/* fecha um pacote A+D: se escrevemos menos do que o GIFtag diz, completa com NOP (0x7F);
   um registrador a menos fazia o GS ler lixo como registrador (podia travar o GS) */
static void ad_close(u64 *p0, u64 *p, int nq)
{
    u64 *end = p0 + 2 * (nq + 1);
    while (p < end) { *p++ = 0; *p++ = 0x7F; }
}

/* troca a tela travada em 30 quadros por segundo: a cada 2 vsyncs (se o quadro atrasar, no
   proximo vsync, como antes). Assim o FPS nao fica pulando entre 30 e 60.
   done: contagem de vsyncs quando o desenho terminou. A troca espera um vsync que comece DEPOIS disso: se ele comecou com o
   desenho pela metade e a tela trocava logo em seguida, o emulador mostrava por um instante o quadro sem o heroi, que e o ultimo
   a ser desenhado (piscava quando o quadro passava um pouco do tempo) */
#ifdef LDN_60FPS
#define FRAME_VS 1
#else
#define FRAME_VS 2
#endif
static unsigned int flip_vs, flip_n = FRAME_VS;

static void flip_screen(unsigned int done)
{
    if (!vs_ok || gs->FirstFrame) {
        gsKit_sync_flip(gs);
        flip_vs = vs_count;
    } else {
        unsigned int t0 = read_count(), target = flip_vs + FRAME_VS, v, tv;
        for (;;) {
            v = vs_count; tv = vs_time;
            /* dentro do apagamento vertical (1 ms) de um vsync que ja e o alvo */
            if ((int)(v - target) >= 0 && (int)(v - done) > 0 && read_count() - tv < 294912u) break;
            if (read_count() - t0 > HALF_SEC / 5) break;     /* 100 ms: seguranca */
        }
        flip_n = v - flip_vs;
        flip_vs = v;
        if (gs->DoubleBuffering == GS_SETTING_ON) {
            GS_SET_DISPFB2(gs->ScreenBuffer[gs->ActiveBuffer & 1] / 8192, gs->Width / 64, gs->PSM, 0, 0);
            gs->ActiveBuffer ^= 1;
        }
        dma_wait();
        gsKit_setactive(gs);
    }
}

/* a fila so vai ao GS no fim do quadro (enquanto isso a VU1 desenha o quadro anterior);
   se ela estiver quase cheia, o resto do quadro fica sem esses triangulos em vez de estourar */
static int queue_room(void)
{
    GSQUEUE *q = gs->CurQueue;
    return (u32)q->pool_cur + 65536 < (u32)q->pool_max[q->dbuf];
}

#define ZMAX 0xFFFFFF   /* Z buffer de 24 bits */

static unsigned int read_count(void)
{
    unsigned int c;
    __asm__ volatile("mfc0 %0, $9" : "=r"(c));
    return c;
}

static void wait_pad_ready(void)
{
    int tries = 0, st = padGetState(0, 0);
    while (st != PAD_STATE_STABLE && st != PAD_STATE_FINDCTP1 && tries < 400000) {
        st = padGetState(0, 0);
        tries++;
    }
}

static void init_pad(void)
{
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    if (padPortOpen(0, 0, pad_buf) == 0) { pad_ok = 0; return; }
    pad_ok = 1;
    wait_pad_ready();
    /* liga o modo analogico (DualShock) e trava */
    padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
    wait_pad_ready();
}

int plat_init(void)
{
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {}
    while (!SifIopSync()) {}
    SifInitRpc(0);

    gs = gsKit_init_global_custom(QUEUE_KB * 1024, 8 * 1024);
    gs->PSM = GS_PSM_CT24;
    gs->PSMZ = GS_PSMZ_24;
    gs->ZBuffering = GS_SETTING_ON;
    gs->DoubleBuffering = GS_SETTING_ON;
    gs->PrimAlphaEnable = GS_SETTING_OFF;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_test(gs, GS_ZTEST_ON);
    /* teste de alfa: descarta o pixel com alfa < 0x10 (recorte da folhagem); o resto tem alfa 0x80 */
    gs->Test->ATST = 5;     /* GEQUAL */
    gs->Test->AREF = 0x10;
    gs->Test->AFAIL = 0;    /* KEEP: nao grava cor nem profundidade */
    gsKit_set_test(gs, GS_ATEST_ON);

    init_pad();
    plat_save_init();            /* modulos do Memory Card (depois do SIO2MAN do controle) */
    plat_tex_init();
    vu1_init();
    if (AddIntcHandler(INTC_VBLANK_S, wd_vsync, 0) >= 0) {
        EnableIntc(INTC_VBLANK_S);
        vs_ok = 1;
    }
    last_count = frame_start = read_count();
    return 1;
}

int plat_width(void) { return gs->Width; }
int plat_height(void) { return gs->Height; }
int plat_running(void) { return 1; }
float plat_dt(void) { return frame_dt; }
float plat_work_ms(void) { return work_ms; }

static float axis(unsigned char v)
{
    float f = ((float)v - 128.0f) / 127.0f;
    if (f > -0.25f && f < 0.25f) return 0.0f;     /* zona morta */
    if (f > 1.0f) f = 1.0f;
    if (f < -1.0f) f = -1.0f;
    return f;
}

/* analogico esquerdo: zona morta redonda e curso cheio, para os niveis de corrida serem iguais em qualquer direcao */
static void alavanca(unsigned char h, unsigned char v, float *x, float *y)
{
    float a = ((float)h - 127.5f) / 127.5f, b = ((float)v - 127.5f) / 127.5f, r = sqrtf(a * a + b * b), k;
    if (r < 0.24f) { *x = *y = 0.0f; return; }
    k = (r - 0.24f) / 0.70f;
    if (k > 1.0f) k = 1.0f;
    *x = a * k / r; *y = b * k / r;
}

void plat_input(Input *in)
{
    struct padButtonStatus b;
    unsigned int d;
    in->lx = in->ly = in->rx = in->ry = 0.0f;
    in->buttons = 0;
    if (!pad_ok) return;
    if (padGetState(0, 0) != PAD_STATE_STABLE) return;
    if (padRead(0, 0, &b) == 0) return;

    d = 0xFFFF ^ b.btns;
    if (d & PAD_UP) in->buttons |= BTN_UP;
    if (d & PAD_DOWN) in->buttons |= BTN_DOWN;
    if (d & PAD_LEFT) in->buttons |= BTN_LEFT;
    if (d & PAD_RIGHT) in->buttons |= BTN_RIGHT;
    if (d & PAD_CROSS) in->buttons |= BTN_CROSS;
    if (d & PAD_SQUARE) in->buttons |= BTN_SQUARE;
    if (d & PAD_TRIANGLE) in->buttons |= BTN_TRIANGLE;
    if (d & PAD_CIRCLE) in->buttons |= BTN_CIRCLE;
    if (d & PAD_L1) in->buttons |= BTN_L1;
    if (d & PAD_R1) in->buttons |= BTN_R1;
    if (d & PAD_L2) in->buttons |= BTN_L2;
    if (d & PAD_R2) in->buttons |= BTN_R2;
    if (d & PAD_START) in->buttons |= BTN_START;
    if (d & PAD_SELECT) in->buttons |= BTN_SELECT;
    if (d & PAD_L3) in->buttons |= BTN_L3;
    if (d & PAD_R3) in->buttons |= BTN_R3;

    if (padInfoMode(0, 0, PAD_MODECURID, 0) == PAD_TYPE_DUALSHOCK) {
        alavanca(b.ljoy_h, b.ljoy_v, &in->lx, &in->ly);
        in->rx = axis(b.rjoy_h);
        in->ry = axis(b.rjoy_v);
    }
}

static void tex_frame_state(void);

void plat_begin(unsigned char r, unsigned char g, unsigned char b)
{
    gsKit_clear(gs, GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00));
    tex_frame_state();
}

static int zq(float q)
{
    if (q < 0.0f) q = 0.0f;
    if (q > 1.0f) q = 1.0f;
    return (int)(q * (float)ZMAX);
}

void plat_tri(const SV *a, const SV *b, const SV *c)
{
    if (!queue_room()) return;
    gsKit_prim_triangle_gouraud_3d(gs,
        a->x, a->y, zq(a->q),
        b->x, b->y, zq(b->q),
        c->x, c->y, zq(c->q),
        GS_SETREG_RGBAQ(a->r, a->g, a->b, 0x80, 0x00),
        GS_SETREG_RGBAQ(b->r, b->g, b->b, 0x80, 0x00),
        GS_SETREG_RGBAQ(c->r, c->g, c->b, 0x80, 0x00));
    count_prim();
}

/* ---------- texturas ---------- */

static u64 tex0v[TX_COUNT], tex1v[TX_COUNT], mipv[TX_COUNT];
static int cur_tex = -1;
static unsigned char fog_r = 160, fog_g = 170, fog_b = 180;

static int ilog2(int v)
{
    int n = 0;
    while ((1 << n) < v) n++;
    return n;
}

/* paginas de 8 KB de uma textura com mipmaps: nivel 0 (e o nivel 1 se tiver 128 ou mais de lado)
   em paginas proprias; os niveis de 64, 32, 16 e 8 e a paleta dividem uma pagina */
static int tex_pages(int w)
{
    int p = w * w / 8192;
    if (w / 2 >= 128) p += (w / 2) * (w / 2) / 8192;
    return p + 1;
}

/* blocos (256 bytes) dentro da pagina compartilhada, pela tabela de blocos do PSMT8/PSMCT32 */
#define PAL_BLOCK 24
static int small_block(int w)
{
    return w == 64 ? 0 : w == 32 ? 16 : w == 16 ? 20 : 21;
}

static int tex_ok;
int plat_tex_ok(void) { return tex_ok; }

/* ajuste do mipmap (campo K do TEX1): LOD = log2(z) + log2(texels por metro / distancia focal em pixels) */
static u64 lod_k(float density, float extra)
{
    float lod = logf(density / 457.0f) / logf(2.0f) + extra;
    int kk = (int)(lod * 16.0f + (lod < 0 ? -0.5f : 0.5f));
    return (u64)(kk & 0xfff);
}

/* ---------- roupas ----------
   Vaga do heroi (TX_OUTFIT): 256x256 em 8 bits, 8 paginas, trocada quando ele muda de roupa.
   Vaga dos moradores (TX_NPC): 256x256 com mipmaps, 11 paginas, trocada durante o quadro. Cada roupa ja esta na memoria
   como um pacote GIF pronto (TexImage.gs); vai pela VIF1 entre um desenho e outro, so quando a roupa muda.
   A paleta do heroi aproveita os blocos livres da ultima pagina da vaga dos moradores */
#define FIT_PAGES 19
#define HERO_PAL_BLOCK 28
static u32 fit_hero, fit_npc;             /* enderecos em bytes; 0 = nao coube (roupa so com cor por vertice) */
static u32 ui_vram;                       /* onde entram os atlas do HUD: a vaga dos moradores */
#define NUV_PAGES 6                       /* folha das nuvens: 256 x 192, sem mipmap */
static u32 nuv_vram, nuv_pal;             /* a paleta dela fica num canto livre da pagina de outra textura */
static const unsigned char *nuv_img;
static int npc_on;                        /* moradores com textura */

static u32 fit_l1(void) { return fit_npc + 8 * 8192; }
static u32 fit_shared(void) { return fit_npc + 10 * 8192; }

void plat_tex_set(int tex, const void *image)
{
    static u32 clut[256] __attribute__((aligned(64)));
    const TexImage *t = (const TexImage *)image;
    int k;
    if (tex != TX_OUTFIT || !fit_hero || !t || t->w != 256) return;
    vu1_frame_wait();                     /* nada desenhando com a imagem antiga */
    dma_wait();
    for (k = 0; k < 256; k++) clut[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] = t->pal[k];
    FlushCache(0);
    gsKit_texture_send((u32 *)t->idx, 256, 256, fit_hero, GS_PSM_T8, 4, GS_CLUT_TEXTURE);
    gsKit_texture_send(clut, 16, 16, fit_shared() + HERO_PAL_BLOCK * 256, GS_PSM_CT32, 1, GS_CLUT_PALLETE);
    cur_tex = -1;                         /* o proximo TEX0 recarrega a paleta */
}

/* tags antes de uma imagem do bloco: 4 registradores do envio e o GIFtag IMAGE (6 qwords no total). So a ultima tag do
   bloco (TEXFLUSH) tem EOP, entao cada bloco e um pacote GIF inteiro */
static void fit_tag(unsigned char *gs_, int qw, u32 addr, int tbw, int psm, int w, int h, int qwc)
{
    u64 *p = (u64 *)(gs_ + qw * 16);
    *p++ = 4ull | (1ull << 60);                         /* NLOOP 4, PACKED, 1 registrador por volta: A+D */
    *p++ = 0x0Eull;
    *p++ = GS_SETREG_BITBLTBUF(0, 0, 0, addr / 256, tbw, psm);
    *p++ = GS_BITBLTBUF;
    *p++ = GS_SETREG_TRXPOS(0, 0, 0, 0, 0);
    *p++ = GS_TRXPOS;
    *p++ = GS_SETREG_TRXREG(w, h);
    *p++ = GS_TRXREG;
    *p++ = GS_SETREG_TRXDIR(0);                         /* da memoria para o GS */
    *p++ = GS_TRXDIR;
    *p++ = (u64)qwc | (2ull << 58);                     /* IMAGE: qwc qwords de pontos */
    *p++ = 0;
}

static void fit_tags(unsigned char *g)
{
    u64 *p;
    fit_tag(g, FIT_GS_L0, fit_npc, 4, GS_PSM_T8, 256, 256, 4096);
    fit_tag(g, FIT_GS_L1, fit_l1(), 2, GS_PSM_T8, 128, 128, 1024);
    fit_tag(g, FIT_GS_L2, fit_shared() + (u32)small_block(64) * 256, 2, GS_PSM_T8, 64, 64, 256);
    fit_tag(g, FIT_GS_L3, fit_shared() + (u32)small_block(32) * 256, 2, GS_PSM_T8, 32, 32, 64);
    fit_tag(g, FIT_GS_PAL, fit_shared() + PAL_BLOCK * 256, 1, GS_PSM_CT32, 16, 16, 64);
    p = (u64 *)(g + FIT_GS_END * 16);
    p[0] = 1ull | (1ull << 15) | (1ull << 60);          /* fim do pacote (EOP) */
    p[1] = 0x0Eull;
    p[2] = 0;
    p[3] = GS_TEXFLUSH;
}

void plat_outfit_npc(const void *image, int far_)
{
    const TexImage *t = (const TexImage *)image;
    int off = far_ ? FIT_GS_L1 : FIT_GS_L0;
    if (!npc_on || !t || !t->gs || !vu1_active()) return;
    if (npc_img == t && (npc_near || far_)) return;      /* ja esta na vaga */
    if (!*(u64 *)t->gs) fit_tags(t->gs);                 /* primeira vez: escreve as tags */
    if (vu1_stream(t->gs + off * 16, FIT_GS_QW - off)) { npc_img = t; npc_near = !far_; }
}

/* mapa: imagem de 256x256 e paleta, sem mipmaps (o desenho e sempre ampliado) */
void plat_carta_tex(const void *image)
{
    const TexImage *t = (const TexImage *)image;
    if (!npc_on || !t || !t->gs || !vu1_active() || npc_img == t) return;
    if (!*(u64 *)t->gs) {
        u64 *p = (u64 *)(t->gs + (6 + 4096 + 6 + 64) * 16);
        fit_tag(t->gs, 0, fit_npc, 4, GS_PSM_T8, 256, 256, 4096);
        fit_tag(t->gs, 6 + 4096, fit_shared() + PAL_BLOCK * 256, 1, GS_PSM_CT32, 16, 16, 64);
        p[0] = 1ull | (1ull << 15) | (1ull << 60);      /* fim do pacote (EOP) */
        p[1] = 0x0Eull;
        p[2] = 0;
        p[3] = GS_TEXFLUSH;
    }
    if (vu1_stream(t->gs, 6 + 4096 + 6 + 64 + 2)) { npc_img = t; npc_near = 1; }
}

/* teste de alfa dos cabelos: do meio para cima grava imagem e profundidade; abaixo disso so a imagem (AFAIL = FB_ONLY). Depois volta ao
   teste do resto da cena */
void plat_hair_state(int on)
{
    static u64 pk[2][6] __attribute__((aligned(16)));
    u64 *p = pk[on != 0];
    if (!vu1_active()) return;
    if (!p[0]) {
        p[1] = 0x0Eull;
        p[2] = on ? GS_SETREG_TEST(1, 5, 0x50, 1, 0, 0, 1, 2)
                  : GS_SETREG_TEST(gs->Test->ATE, gs->Test->ATST, gs->Test->AREF, gs->Test->AFAIL, gs->Test->DATE, gs->Test->DATM, gs->Test->ZTE, gs->Test->ZTST);
        p[3] = GS_TEST_1;
        p[4] = GS_SETREG_ALPHA(0, 1, 0, 1, 0);                  /* (Cs - Cd) * As + Cd */
        p[5] = GS_ALPHA_1;
        p[0] = 2ull | (1ull << 15) | (1ull << 60);              /* 2 registradores A+D, fim do pacote */
    }
    vu1_stream(p, 3);
}

int plat_tex_queue(int tex) { return tex > 0 && tex < TX_NPC && tex0v[tex] != 0; }

int plat_tex_init(void)
{
    /* 8 bits por pixel (PSMT8) + paleta CT32 + 3 niveis de mipmap com a mesma paleta.
       O mipmap tira o chiado das texturas de longe e alivia o cache de textura do GS. */
    static u32 clut[256] __attribute__((aligned(64)));
    u32 need = 0, base, page, fits = FIT_PAGES * 8192, skew = (8192 - (gs->CurrentPointer & 8191)) & 8191;
    int i, k;
    for (i = 1; i < TX_COUNT; i++) if (tex_images[i].w) need += (u32)(i == TX_CLOUDS ? NUV_PAGES : tex_pages(tex_images[i].w)) * 8192;
    base = gsKit_vram_alloc(gs, need + fits + skew, GSKIT_ALLOC_USERBUFFER);
    if (base == GSKIT_ALLOC_ERROR) {      /* sem as vagas de roupa */
        fits = 0;
        base = gsKit_vram_alloc(gs, need + skew, GSKIT_ALLOC_USERBUFFER);
    }
    for (i = 0; i < TX_COUNT; i++) tex0v[i] = tex1v[i] = mipv[i] = 0;
    if (base == GSKIT_ALLOC_ERROR) {      /* sem espaco: tudo sem textura; so as letras precisam de um lugar */
        base = gsKit_vram_alloc(gs, 11 * 8192 + skew, GSKIT_ALLOC_USERBUFFER);
        ui_vram = base == GSKIT_ALLOC_ERROR ? 0 : (base + 8191) & ~8191u;
        tex_ok = 0;
        return 0;
    }
    tex_ok = 1;
    page = (base + 8191) & ~8191u;
    for (i = 1; i < TX_COUNT; i++) {
        const TexImage *t = &tex_images[i];
        u32 a0 = page, shared, lv[4], vclut;
        int w = t->w, tbw[4], lw;
        if (!w) continue;                 /* vaga sem uso */
        if (i == TX_CLOUDS) {
            nuv_vram = page; nuv_img = t->idx;
            FlushCache(0);
            gsKit_texture_send((u32 *)t->idx, 256, NUVEM_ALTURA, page, GS_PSM_T8, 4, GS_CLUT_TEXTURE);
            tex0v[i] = GS_SETREG_TEX0(page / 256, 4, GS_PSM_T8, 8, 8, 1, 0, nuv_pal / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
            tex1v[i] = GS_SETREG_TEX1(1, 0, 1, 1, 0, 0, 0);          /* bilinear, sem mipmap */
            page += NUV_PAGES * 8192;
            continue;
        }
        lv[0] = a0;
        tbw[0] = w / 64;
        if (w == 64) shared = a0;         /* 64x64: o nivel 0 ocupa os blocos 0 a 15 da propria pagina compartilhada */
        else { page += (u32)(w * w); shared = page; }
        if (w / 2 >= 128) { lv[1] = page; tbw[1] = (w / 2) / 64; page += (u32)((w / 2) * (w / 2)); shared = page; }
        page = shared + 8192;
        for (k = 1, lw = w / 2; k < 4; k++, lw /= 2) {
            if (lw >= 128) continue;
            lv[k] = shared + (u32)small_block(lw) * 256;
            tbw[k] = 2;     /* PSMT8 pede largura de buffer par */
        }
        vclut = shared + PAL_BLOCK * 256;
        if (!nuv_pal) nuv_pal = shared + HERO_PAL_BLOCK * 256;
        /* CSM1: as entradas 8-15 e 16-23 de cada grupo de 32 trocam de lugar */
        for (k = 0; k < 256; k++) clut[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] = t->pal[k];
        FlushCache(0);
        gsKit_texture_send((u32 *)t->idx, w, w, lv[0], GS_PSM_T8, tbw[0], GS_CLUT_TEXTURE);
#ifndef LDN_NOMIP
        for (k = 1, lw = w / 2; k < 4; k++, lw /= 2)
            gsKit_texture_send((u32 *)t->mip[k - 1], lw, lw, lv[k], GS_PSM_T8, tbw[k], GS_CLUT_TEXTURE);
#endif
        gsKit_texture_send(clut, 16, 16, vclut, GS_PSM_CT32, 1, GS_CLUT_PALLETE);
        /* TCC=0 (so RGB; folhagem: TCC=1, usa o alfa da paleta para o recorte), TFX=0 (modula a cor do vertice);
           CLD=1 carrega a paleta junto */
        tex0v[i] = GS_SETREG_TEX0(lv[0] / 256, tbw[0], GS_PSM_T8, ilog2(w), ilog2(w),
                                  ((i >= TX_LEAVES && i <= TX_TREEIMP) || i == TX_NORDICO || i == TX_ESTRADA || i == TX_LAPIDE || i == TX_TRIGO || i == TX_CONJ) ? 1 : 0, 0,
                                  vclut / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
        mipv[i] = GS_SETREG_MIPTBP1(lv[1] / 256, tbw[1], lv[2] / 256, tbw[2], lv[3] / 256, tbw[3]);
        /* +0,25 nivel no chao (visto de lado ele encolhe mais do que a distancia diz).
           MXL=3, MMAG=bilinear, MMIN=bilinear no mipmap mais proximo */
#if defined(LDN_NOMIP) || defined(LDN_OLDVU)
        tex1v[i] = GS_SETREG_TEX1(0, 0, 1, 1, 0, 0, 0);
#else
        tex1v[i] = GS_SETREG_TEX1(0, 3, 1, 4, 0, 0, lod_k(t->density, t->density < 60.0f ? 0.25f : 0.0f));
#endif
    }
    if (!fits) {                          /* sem as vagas de roupa: um lugar so para as letras */
        base = gsKit_vram_alloc(gs, 11 * 8192 + 8191, GSKIT_ALLOC_USERBUFFER);
        ui_vram = base == GSKIT_ALLOC_ERROR ? 0 : (base + 8191) & ~8191u;
    }
    if (fits) {
        u32 sh;
        fit_hero = page;
        fit_npc = page + 8 * 8192;
        ui_vram = fit_npc;
        sh = fit_shared();
        tex0v[TX_OUTFIT] = GS_SETREG_TEX0(fit_hero / 256, 4, GS_PSM_T8, 8, 8, 0, 0,
                                          (sh + HERO_PAL_BLOCK * 256) / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
        tex1v[TX_OUTFIT] = GS_SETREG_TEX1(1, 0, 1, 1, 0, 0, 0);     /* sempre perto da camera: sem mipmap */
#ifndef LDN_NPCCOR
        {
        u32 l1 = fit_l1(), pal = sh + PAL_BLOCK * 256;
        tex0v[TX_NPC] = GS_SETREG_TEX0(fit_npc / 256, 4, GS_PSM_T8, 8, 8, 0, 0,
                                       pal / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
        tex1v[TX_NPC] = GS_SETREG_TEX1(0, 3, 1, 4, 0, 0, lod_k(150.0f, 0.0f));
        mipv[TX_NPC] = GS_SETREG_MIPTBP1(l1 / 256, 2, sh / 256 + small_block(64), 2, sh / 256 + small_block(32), 2);
        /* longe: o nivel de 128x128 passa a ser o nivel 0 */
        tex0v[TX_NPCFAR] = GS_SETREG_TEX0(l1 / 256, 2, GS_PSM_T8, 7, 7, 0, 0,
                                          pal / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
        tex1v[TX_NPCFAR] = GS_SETREG_TEX1(0, 2, 1, 4, 0, 0, lod_k(75.0f, 0.0f));
        mipv[TX_NPCFAR] = GS_SETREG_MIPTBP1(sh / 256 + small_block(64), 2, sh / 256 + small_block(32), 2, sh / 256 + small_block(32), 2);
        /* cabecas: a mesma vaga e os mesmos lugares; so o ajuste do mipmap muda (560 pontos por metro no rosto) */
        tex0v[TX_HEAD] = tex0v[TX_NPC]; mipv[TX_HEAD] = mipv[TX_NPC];
        tex1v[TX_HEAD] = GS_SETREG_TEX1(0, 3, 1, 4, 0, 0, lod_k(560.0f, -0.2f));
        tex0v[TX_HEADFAR] = tex0v[TX_NPCFAR]; mipv[TX_HEADFAR] = mipv[TX_NPCFAR];
        tex1v[TX_HEADFAR] = GS_SETREG_TEX1(0, 2, 1, 4, 0, 0, lod_k(280.0f, -0.2f));
        /* fios: TCC = 1 (alfa da textura) */
        tex0v[TX_HAIR] = tex0v[TX_NPC] | ((u64)1 << 34); mipv[TX_HAIR] = mipv[TX_NPC];
        tex1v[TX_HAIR] = GS_SETREG_TEX1(0, 3, 1, 4, 0, 0, lod_k(520.0f, -0.35f));
        tex0v[TX_HAIRFAR] = tex0v[TX_NPCFAR] | ((u64)1 << 34); mipv[TX_HAIRFAR] = mipv[TX_NPCFAR];
        tex1v[TX_HAIRFAR] = GS_SETREG_TEX1(0, 2, 1, 4, 0, 0, lod_k(260.0f, -0.35f));
        /* mapa: so o nivel 0, bilinear */
        tex0v[TX_CARTA] = tex0v[TX_NPC]; mipv[TX_CARTA] = mipv[TX_NPC];
        tex1v[TX_CARTA] = GS_SETREG_TEX1(1, 0, 1, 1, 0, 0, 0);
        }
        npc_on = 1;            /* (LDN_NPCCOR: versao de teste com moradores so de cor, sem trocar textura no meio do quadro) */
#endif
    }
    return 1;
}

int plat_tex_regs(int tex, unsigned long long r[3])
{
    if (tex <= 0 || tex >= TX_COUNT || !tex0v[tex]) return 0;
    r[0] = tex0v[tex];
    r[1] = tex1v[tex];
    r[2] = mipv[tex];
    return 1;
}

unsigned long long plat_tex0(int tex)
{
    if (tex <= 0 || tex >= TX_COUNT) return 0;
    return tex0v[tex];
}

void plat_set_fog(unsigned char r, unsigned char g, unsigned char b)
{
    fog_r = r; fog_g = g; fog_b = b;
}

/* registradores fixos do quadro para triangulos com textura: filtro bilinear, repeticao, cor da neblina */
static void tex_frame_state(void)
{
    u64 *p = gsKit_heap_alloc(gs, 3, 3 * 16, GIF_AD);
    u64 *p0 = p;
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(3); *p++ = GIF_AD; }
    *p++ = GS_SETREG_TEX1(0, 0, 1, 1, 0, 0, 0);    /* sem mipmap ate a primeira textura trocar */
    *p++ = GS_TEX1_1;
    *p++ = GS_SETREG_CLAMP(GS_CMODE_REPEAT, GS_CMODE_REPEAT, 0, 0, 0, 0);
    *p++ = GS_CLAMP_1;
    *p++ = (u64)fog_r | ((u64)fog_g << 8) | ((u64)fog_b << 16);
    *p++ = GS_FOGCOL;
    ad_close(p0, p, 3);
    cur_tex = -1;
}

static u64 fbits(float f)
{
    union { float f; u32 u; } c;
    c.f = f;
    return c.u;
}

/* nuvens (r_clouds): uma tira ja na tela, com a folha TX_CLOUDS misturada ao fundo e a neblina do GS. Nao olha nem grava a profundidade: as serras
   do horizonte vem depois e ficam na frente */
void plat_ceu_tira(const CeuV *v, int n)
{
    u64 *p, *p0;
    int k, nq = 6 + n * 3 + 2;
    if (!tex0v[TX_CLOUDS] || n < 3 || !queue_room()) return;
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    *p++ = tex0v[TX_CLOUDS]; *p++ = GS_TEX0_1;
    *p++ = tex1v[TX_CLOUDS]; *p++ = GS_TEX1_1;
    *p++ = GS_SETREG_ALPHA(0, 1, 0, 1, 0); *p++ = GS_ALPHA_1;     /* (Cs - Cd) * As + Cd */
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 1); *p++ = GS_ZBUF_1;
    *p++ = GS_SETREG_TEST(0, 0, 0, 0, 0, 0, 1, 1); *p++ = GS_TEST_1;      /* sem recorte: a beirada some aos poucos */
    *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_TRISTRIP, 1, 1, 1, 1, 0, 0, 0, 0); *p++ = GS_PRIM;
    for (k = 0; k < n; k++) {
        float q = v[k].q > 1e-5f ? v[k].q : 1e-5f;
        *p++ = GS_SETREG_RGBAQ(0x80, 0x80, 0x80, v[k].a, 0) | (fbits(q) << 32);
        *p++ = GS_RGBAQ;
        *p++ = fbits(v[k].u * q) | (fbits(v[k].v * q) << 32);
        *p++ = GS_ST;
        *p++ = GS_SETREG_XYZF2((int)(v[k].x * 16.0f) + gs->OffsetX, (int)(v[k].y * 16.0f) + gs->OffsetY, 0, v[k].f);
        *p++ = GS_XYZF2;
    }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 0); *p++ = GS_ZBUF_1;
    *p++ = GS_SETREG_TEST(gs->Test->ATE, gs->Test->ATST, gs->Test->AREF, gs->Test->AFAIL, gs->Test->DATE, gs->Test->DATM, gs->Test->ZTE, gs->Test->ZTST);
    *p++ = GS_TEST_1;
    ad_close(p0, p, nq);
    cur_tex = -1;
    count_prim();
}

int plat_ceu_folha(const unsigned char *idx, int linhas)
{
    if (nuv_img == idx || !tex0v[TX_CLOUDS] || !queue_room()) return 0;
    nuv_img = idx;
    gsKit_texture_send_inline(gs, (u32 *)idx, 256, linhas, nuv_vram, GS_PSM_T8, 4, GS_CLUT_TEXTURE);
    tex0v[TX_CLOUDS] = GS_SETREG_TEX0(nuv_vram / 256, 4, GS_PSM_T8, 8, linhas > 128 ? 8 : 7, 1, 0, nuv_pal / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
    cur_tex = -1;
    return 1;
}

/* a paleta delas muda com a hora: 1 KB, na ordem da fila (vale para as tiras que vem depois) */
void plat_ceu_paleta(const unsigned int *pal)
{
    static u32 clut[2][256] __attribute__((aligned(64)));
    static int vez;
    u32 *c = clut[vez ^= 1];
    int k;
    if (!nuv_pal || !queue_room()) return;
    for (k = 0; k < 256; k++) c[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] = pal[k];
    FlushCache(0);
    gsKit_texture_send_inline(gs, c, 16, 16, nuv_pal, GS_PSM_CT32, 1, GS_CLUT_PALLETE);
    cur_tex = -1;
}

void plat_tri_tex(const SV *a, const SV *b, const SV *c, int tex)
{
    const SV *v[3];
    u64 *p, *p0;
    int k, nq;
    float ou, ov;
    if (tex <= 0 || tex >= TX_COUNT || !tex0v[tex]) { plat_tri(a, b, c); return; }
    v[0] = a; v[1] = b; v[2] = c;
    /* u e v perto de 0 (a textura repete): o GS perde precisao com coordenadas grandes */
    ou = a->u; ov = a->v;
    if (b->u < ou) ou = b->u;
    if (c->u < ou) ou = c->u;
    if (b->v < ov) ov = b->v;
    if (c->v < ov) ov = c->v;
    ou = floorf(ou); ov = floorf(ov);
    if (!queue_room()) return;
    nq = 1 + 9 + (tex != cur_tex ? 3 : 0);
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    if (tex != cur_tex) {
        *p++ = tex0v[tex]; *p++ = GS_TEX0_1;
        *p++ = tex1v[tex]; *p++ = GS_TEX1_1;
        *p++ = mipv[tex]; *p++ = GS_MIPTBP1_1;
        cur_tex = tex;
    }
    *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_TRIANGLE, 1, 1, 1, 0, 0, 0, 0, 0);
    *p++ = GS_PRIM;
    for (k = 0; k < 3; k++) {
        float q = v[k]->q > 1e-5f ? v[k]->q : 1e-5f;     /* q ~ 1/z: textura com perspectiva */
        *p++ = GS_SETREG_RGBAQ(v[k]->r, v[k]->g, v[k]->b, 0x80, 0) | (fbits(q) << 32);
        *p++ = GS_RGBAQ;
        *p++ = fbits((v[k]->u - ou) * q) | (fbits((v[k]->v - ov) * q) << 32);
        *p++ = GS_ST;
        *p++ = GS_SETREG_XYZF2((int)(v[k]->x * 16.0f) + gs->OffsetX, (int)(v[k]->y * 16.0f) + gs->OffsetY,
                               zq(v[k]->q), v[k]->f);
        *p++ = GS_XYZF2;
    }
    ad_close(p0, p, nq);
    count_prim();
}

/* ---------- particulas (desenhadas no fim do quadro, por cima da cena da VU1) ---------- */
#define MAX_SPR 480
typedef struct { float x, y, q, h; unsigned char cell, r, g, b, a, add; } Spr;
static Spr spr[MAX_SPR];
static int nspr;

void plat_sprite(float sx, float sy, float q, float half, int cell,
                 unsigned char r, unsigned char g, unsigned char b, unsigned char a, int additive)
{
    Spr *s;
    if (nspr >= MAX_SPR || half < 0.4f || a == 0) return;
    s = &spr[nspr++];
    s->x = sx; s->y = sy; s->q = q; s->h = half > 400.0f ? 400.0f : half;
    s->cell = (unsigned char)(cell & 3); s->r = r; s->g = g; s->b = b; s->a = a; s->add = (unsigned char)(additive != 0);
}

static int spr_cmp(const void *pa, const void *pb)
{
    const Spr *a = (const Spr *)pa, *b = (const Spr *)pb;
    if (a->add != b->add) return a->add - b->add;          /* misturadas primeiro, aditivas depois */
    return a->q < b->q ? -1 : a->q > b->q ? 1 : 0;         /* de tras para a frente */
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void fx_flush(void)
{
    u64 *p, *p0;
    int i, nq, pass = -1;
    if (nspr == 0) return;
    if (!tex0v[TX_FX] || !queue_room()) { nspr = 0; return; }
    qsort(spr, (size_t)nspr, sizeof(Spr), spr_cmp);
    nq = 5 + 6 * nspr;            /* 5 de preparo; cada particula: ALPHA ou PRIM + cor + 2 x (UV, XYZ2) */
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 1);       /* testa a profundidade, nao grava */
    *p++ = GS_ZBUF_1;
    *p++ = tex0v[TX_FX] | ((u64)1 << 34);                          /* TCC = 1: usa o alfa da textura */
    *p++ = GS_TEX0_1;
    *p++ = GS_SETREG_TEX1(0, 0, 1, 1, 0, 0, 0);                    /* bilinear, sem mipmap */
    *p++ = GS_TEX1_1;
    *p++ = GS_SETREG_CLAMP(GS_CMODE_CLAMP, GS_CMODE_CLAMP, 0, 0, 0, 0);
    *p++ = GS_CLAMP_1;
    *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0);
    *p++ = GS_PRIM;
    for (i = 0; i < nspr; i++) {
        const Spr *s = &spr[i];
        int u0 = (s->cell & 1) * 64, v0 = (s->cell >> 1) * 64, z = zq(s->q);
        int x0 = clampi((int)((s->x - s->h) * 16.0f), -8000, 18000), x1 = clampi((int)((s->x + s->h) * 16.0f), -8000, 18000);
        int y0 = clampi((int)((s->y - s->h) * 16.0f), -8000, 15000), y1 = clampi((int)((s->y + s->h) * 16.0f), -8000, 15000);
        if (s->add != pass) {
            /* aditiva: Cs * As + Cd; normal: (Cs - Cd) * As + Cd */
            *p++ = s->add ? GS_SETREG_ALPHA(0, 2, 0, 1, 0) : GS_SETREG_ALPHA(0, 1, 0, 1, 0);
            *p++ = GS_ALPHA_1;
            pass = s->add;
        } else {
            *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0);
            *p++ = GS_PRIM;
        }
        *p++ = GS_SETREG_RGBAQ(s->r, s->g, s->b, s->a, fbits(1.0f));
        *p++ = GS_RGBAQ;
        *p++ = GS_SETREG_UV((u0 + 1) * 16, (v0 + 1) * 16);
        *p++ = GS_UV;
        *p++ = GS_SETREG_XYZ2(x0 + gs->OffsetX, y0 + gs->OffsetY, z);
        *p++ = GS_XYZ2;
        *p++ = GS_SETREG_UV((u0 + 63) * 16, (v0 + 63) * 16);
        *p++ = GS_UV;
        *p++ = GS_SETREG_XYZ2(x1 + gs->OffsetX, y1 + gs->OffsetY, z);
        *p++ = GS_XYZ2;
    }
    ad_close(p0, p, nq);
    nspr = 0;
    cur_tex = -1;
}

/* chamas: os quadros da vez (4 de 64 x 128, lado a lado) vao, na propria fila, para a vaga das roupas dos moradores (como os atlas do
   HUD) e sao somados a cena */
#define MAX_FLM 24
typedef struct { short x0, y0, x1, y1; int z; unsigned char tile, flip, a; } Flm;
static Flm flm[MAX_FLM];
static int nflm;
static const unsigned char *flm_img[4];
void plat_flame_img(const unsigned char *const quadros[4]) { memcpy(flm_img, quadros, sizeof(flm_img)); }
void plat_flame(float sx, float sy, float hw, float hh, float q, int tile, int flip, int a)
{
    Flm *f;
    if (nflm >= MAX_FLM || hh < 1.0f || a <= 0 || sx + hw < 0.0f || sx - hw > (float)gs->Width || sy + hh < 0.0f || sy - hh > (float)gs->Height) return;
    f = &flm[nflm++];
    f->x0 = (short)clampi((int)((sx - hw) * 16.0f), -8000, 18000); f->x1 = (short)clampi((int)((sx + hw) * 16.0f), -8000, 18000);
    f->y0 = (short)clampi((int)((sy - hh) * 16.0f), -8000, 15000); f->y1 = (short)clampi((int)((sy + hh) * 16.0f), -8000, 15000);
    f->z = zq(q); f->tile = (unsigned char)(tile & 3); f->flip = (unsigned char)flip; f->a = (unsigned char)(a > 128 ? 128 : a);
}
static void flm_flush(void)
{
    static unsigned char folha[256 * CHAMA_H] __attribute__((aligned(64)));
    u32 pal = ui_vram + 10 * 8192;
    u64 *p, *p0;
    int i, k, nq;
    if (!nflm) return;
    if (!ui_vram || !flm_img[0] || !queue_room()) { nflm = 0; return; }
    for (i = 0; i < CHAMA_H; i++) for (k = 0; k < 4; k++) memcpy(folha + i * 256 + k * CHAMA_W, flm_img[k] + i * CHAMA_W, CHAMA_W);
    FlushCache(0);
    gsKit_texture_send_inline(gs, (u32 *)folha, 256, CHAMA_H, ui_vram, GS_PSM_T8, 4, GS_CLUT_TEXTURE);
    gsKit_texture_send_inline(gs, (u32 *)chama_pal, 16, 16, pal, GS_PSM_CT32, 1, GS_CLUT_PALLETE);
    npc_img = 0;                                   /* a roupa que estava na vaga saiu */
    nq = 6 + 5 * nflm;
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 1);       /* testa a profundidade, nao grava */
    *p++ = GS_ZBUF_1;
    *p++ = GS_SETREG_TEX0(ui_vram / 256, 4, GS_PSM_T8, 8, 7, 1, 0, pal / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
    *p++ = GS_TEX0_1;
    *p++ = GS_SETREG_TEX1(1, 0, 1, 1, 0, 0, 0);                    /* bilinear, sem mipmap */
    *p++ = GS_TEX1_1;
    *p++ = GS_SETREG_CLAMP(GS_CMODE_CLAMP, GS_CMODE_CLAMP, 0, 0, 0, 0);
    *p++ = GS_CLAMP_1;
    *p++ = GS_SETREG_ALPHA(0, 2, 0, 1, 0);                         /* Cs * As + Cd */
    *p++ = GS_ALPHA_1;
    *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0);
    *p++ = GS_PRIM;
    for (i = 0; i < nflm; i++) {
        const Flm *f = &flm[i];
        int u0 = f->tile * CHAMA_W * 16 + 8, u1 = u0 + (CHAMA_W - 1) * 16;
        *p++ = GS_SETREG_RGBAQ(0x80, 0x80, 0x80, f->a, 0) | (fbits(1.0f) << 32);
        *p++ = GS_RGBAQ;
        *p++ = GS_SETREG_UV(f->flip ? u1 : u0, 8);
        *p++ = GS_UV;
        *p++ = GS_SETREG_XYZ2(f->x0 + gs->OffsetX, f->y0 + gs->OffsetY, f->z);
        *p++ = GS_XYZ2;
        *p++ = GS_SETREG_UV(f->flip ? u0 : u1, CHAMA_H * 16 - 8);
        *p++ = GS_UV;
        *p++ = GS_SETREG_XYZ2(f->x1 + gs->OffsetX, f->y1 + gs->OffsetY, f->z);
        *p++ = GS_XYZ2;
    }
    ad_close(p0, p, nq);
    nflm = 0;
    cur_tex = -1;
}

/* arvores de longe: sprites do atlas de impostores, com recorte (teste de alfa), neblina e Z gravado.
   Ordenadas so pelo nivel de mipmap (o Z resolve o resto); vao antes das particulas */
#define MAX_TSPR 1100
typedef struct { short x0, y0, x1, y1; int z; unsigned char cell, shade, f, mip; } TSpr;      /* mip: bit 0 nivel, bit 1 folha dos conjuntos */
static TSpr tspr[MAX_TSPR];
static int ntspr;

void plat_tree_sprite(float sx, float sy, float hw, float hh, float q, int cell, int shade, float fog, int mip)
{
    TSpr *t;
    if (ntspr >= MAX_TSPR || hh < 0.5f || hw < 0.25f) return;
    if (sx + hw < -32.0f || sx - hw > (float)gs->Width + 32.0f || sy + hh < -32.0f || sy - hh > (float)gs->Height + 32.0f)
        return;
    t = &tspr[ntspr++];
    t->x0 = (short)clampi((int)((sx - hw) * 16.0f), -8000, 18000);
    t->x1 = (short)clampi((int)((sx + hw) * 16.0f), -8000, 18000);
    t->y0 = (short)clampi((int)((sy - hh) * 16.0f), -8000, 15000);
    t->y1 = (short)clampi((int)((sy + hh) * 16.0f), -8000, 15000);
    t->z = zq(q);
    t->cell = (unsigned char)cell;
    t->shade = (unsigned char)clampi(shade, 0, 255);
    t->f = (unsigned char)clampi((int)(255.0f * (1.0f - fog)), 0, 255);
    t->mip = (unsigned char)((mip > 0) | ((cell & 4) ? 2 : 0));
}

static void tspr_flush(void)
{
    u64 *p, *p0;
    int i, nq, band, nb = 0, cnt[4] = { 0, 0, 0, 0 };
    if (ntspr == 0) return;
    if (!tex0v[TX_TREEIMP] || !tex0v[TX_CONJ] || !queue_room()) { ntspr = 0; return; }
    for (i = 0; i < ntspr; i++) cnt[tspr[i].mip]++;
    for (i = 0; i < 4; i++) nb += cnt[i] > 0;
    nq = 2 + 4 * nb + 5 * ntspr;
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 0);       /* testa e grava a profundidade */
    *p++ = GS_ZBUF_1;
    *p++ = GS_SETREG_CLAMP(GS_CMODE_CLAMP, GS_CMODE_CLAMP, 0, 0, 0, 0);
    *p++ = GS_CLAMP_1;
    for (band = 0; band < 4; band++) {
        if (!cnt[band]) continue;
        *p++ = tex0v[band & 2 ? TX_CONJ : TX_TREEIMP];
        *p++ = GS_TEX0_1;
        *p++ = mipv[band & 2 ? TX_CONJ : TX_TREEIMP];
        *p++ = GS_MIPTBP1_1;
        /* LOD fixo: nivel 0 (perto) ou 1 (longe), filtro bilinear */
        *p++ = GS_SETREG_TEX1(1, 3, 1, 4, 0, 0, (band & 1) * 16);
        *p++ = GS_TEX1_1;
        *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_SPRITE, 0, 1, 1, 0, 0, 1, 0, 0);   /* textura, neblina, UV */
        *p++ = GS_PRIM;
        for (i = 0; i < ntspr; i++) {
            const TSpr *t = &tspr[i];
            int cj = t->cell & 4, u0 = cj ? 0 : (t->cell & 1) * 64, v0 = (cj ? t->cell & 1 : t->cell >> 1 & 1) * 64, u1 = u0 + (cj ? 127 : 63);
            if (t->mip != band) continue;
            u0++;
            if (t->cell & 8) { int w = u0; u0 = u1; u1 = w; }               /* espelhado */
            *p++ = GS_SETREG_RGBAQ(t->shade, t->shade, t->shade, 0x80, fbits(1.0f));
            *p++ = GS_RGBAQ;
            *p++ = GS_SETREG_UV(u0 * 16, (v0 + 1) * 16);
            *p++ = GS_UV;
            *p++ = GS_SETREG_XYZF2(t->x0 + gs->OffsetX, t->y0 + gs->OffsetY, t->z, t->f);
            *p++ = GS_XYZF2;
            *p++ = GS_SETREG_UV(u1 * 16, (v0 + 63) * 16);
            *p++ = GS_UV;
            *p++ = GS_SETREG_XYZF2(t->x1 + gs->OffsetX, t->y1 + gs->OffsetY, t->z, t->f);
            *p++ = GS_XYZF2;
        }
    }
    ad_close(p0, p, nq);
    ntspr = 0;
    cur_tex = -1;
}

/* sombras no chao: triangulos com o disco macio do atlas, escurecendo o que ja foi desenhado
   (Cd * (1 - As)); ficam para depois da VU1, como as particulas */
#define MAX_SHD 600
typedef struct { float x, y, q, u, v; unsigned char a; } ShdV;
static ShdV shd[MAX_SHD * 3];
static int nshd;

void plat_shadow_tri(const SV *a, const SV *b, const SV *c, unsigned char alpha)
{
    const SV *v[3];
    int k;
    if (nshd >= MAX_SHD) return;
    v[0] = a; v[1] = b; v[2] = c;
    for (k = 0; k < 3; k++) {
        ShdV *d = &shd[nshd * 3 + k];
        d->x = v[k]->x; d->y = v[k]->y; d->q = v[k]->q; d->u = v[k]->u; d->v = v[k]->v; d->a = alpha;
    }
    nshd++;
}

/* reflexo na agua (ceu e nuvens espelhados): misturado por cima da agua da VU1, depois dela */
#define MAX_RFL 700
typedef struct { float x, y, q, u, v; unsigned char r, g, b, a; } RflV;
static RflV rfl[MAX_RFL * 3];
static unsigned char rfl_tex[MAX_RFL];
static int nrfl;

void plat_refl_tri(const SV *a, const SV *b, const SV *c, int tex)
{
    const SV *v[3];
    int k;
    if (nrfl >= MAX_RFL) return;
    v[0] = a; v[1] = b; v[2] = c;
    for (k = 0; k < 3; k++) {
        RflV *d = &rfl[nrfl * 3 + k];
        d->x = v[k]->x; d->y = v[k]->y; d->q = v[k]->q; d->u = v[k]->u; d->v = v[k]->v;
        d->r = d->g = v[k]->g; d->b = v[k]->b;
        d->a = v[k]->r;
    }
    rfl_tex[nrfl++] = (unsigned char)tex;
}

static void rfl_flush(void)
{
    u64 *p, *p0;
    int i, k, nq;
    if (nrfl == 0) return;
    if (!tex0v[TX_CLOUDS] || !queue_room()) { nrfl = 0; return; }
    nq = 6 + nrfl * 10;          /* 6 de preparo (ZBUF, TEX0, TEX1, MIPTBP1, CLAMP, ALPHA); cada triangulo 10 */
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 1);       /* testa a profundidade, nao grava */
    *p++ = GS_ZBUF_1;
    *p++ = tex0v[TX_CLOUDS];
    *p++ = GS_TEX0_1;
    *p++ = tex1v[TX_CLOUDS];
    *p++ = GS_TEX1_1;
    *p++ = mipv[TX_CLOUDS];
    *p++ = GS_MIPTBP1_1;
    *p++ = GS_SETREG_CLAMP(GS_CMODE_REPEAT, GS_CMODE_REPEAT, 0, 0, 0, 0);
    *p++ = GS_CLAMP_1;
    *p++ = GS_SETREG_ALPHA(0, 1, 0, 1, 0);                         /* (Cs - Cd) * As + Cd */
    *p++ = GS_ALPHA_1;
    for (i = 0; i < nrfl; i++) {
        const RflV *t = &rfl[i * 3];
        int tx = rfl_tex[i] != 0;
        float ou = floorf(fminf(t[0].u, fminf(t[1].u, t[2].u))), ov = floorf(fminf(t[0].v, fminf(t[1].v, t[2].v)));
        *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_TRIANGLE, 1, tx, 0, 1, 0, 0, 0, 0);
        *p++ = GS_PRIM;
        for (k = 0; k < 3; k++) {
            const RflV *d = &t[k];
            float q = d->q > 1e-5f ? d->q : 1e-5f;
            *p++ = GS_SETREG_RGBAQ(d->r, d->g, d->b, d->a, 0) | (fbits(q) << 32);
            *p++ = GS_RGBAQ;
            *p++ = fbits((d->u - ou) * q) | (fbits((d->v - ov) * q) << 32);
            *p++ = GS_ST;
            *p++ = GS_SETREG_XYZ2((int)(d->x * 16.0f) + gs->OffsetX, (int)(d->y * 16.0f) + gs->OffsetY, zq(d->q));
            *p++ = GS_XYZ2;
        }
    }
    ad_close(p0, p, nq);
    nrfl = 0;
    cur_tex = -1;
}

static void shd_flush(void)
{
    u64 *p, *p0;
    int i, k, nq;
    if (nshd == 0) return;
    if (!tex0v[TX_FX] || !queue_room()) { nshd = 0; return; }
    nq = 5 + nshd * 10;
    p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 1);       /* testa a profundidade, nao grava */
    *p++ = GS_ZBUF_1;
    *p++ = tex0v[TX_FX] | ((u64)1 << 34);                          /* TCC = 1: alfa do disco */
    *p++ = GS_TEX0_1;
    *p++ = GS_SETREG_TEX1(0, 0, 1, 1, 0, 0, 0);
    *p++ = GS_TEX1_1;
    *p++ = GS_SETREG_CLAMP(GS_CMODE_CLAMP, GS_CMODE_CLAMP, 0, 0, 0, 0);
    *p++ = GS_CLAMP_1;
    *p++ = GS_SETREG_ALPHA(0, 1, 0, 1, 0);                         /* (Cs - Cd) * As + Cd, Cs = preto */
    *p++ = GS_ALPHA_1;
    for (i = 0; i < nshd; i++) {
        *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_TRIANGLE, 0, 1, 0, 1, 0, 0, 0, 0);
        *p++ = GS_PRIM;
        for (k = 0; k < 3; k++) {
            const ShdV *d = &shd[i * 3 + k];
            float q = d->q > 1e-5f ? d->q : 1e-5f;
            *p++ = GS_SETREG_RGBAQ(0, 0, 0, d->a, 0) | (fbits(q) << 32);
            *p++ = GS_RGBAQ;
            *p++ = fbits(d->u * q) | (fbits(d->v * q) << 32);
            *p++ = GS_ST;
            *p++ = GS_SETREG_XYZ2((int)(d->x * 16.0f) + gs->OffsetX, (int)(d->y * 16.0f) + gs->OffsetY, zq(d->q));
            *p++ = GS_XYZ2;
        }
    }
    ad_close(p0, p, nq);
    nshd = 0;
    cur_tex = -1;
}

static void fx_end(void)
{
    u64 *p = gsKit_heap_alloc(gs, 1, 16, GIF_AD), *p0 = p;
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(1); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 0);
    *p++ = GS_ZBUF_1;
    ad_close(p0, p, 1);
}

/* ---------- desenho 2D: HUD e menus ----------
   Fica guardado durante o quadro e entra na fila por ultimo, com a cena da VU1 ja pronta. Os dois atlas (ui_data.h) nao tem lugar fixo na
   memoria de video: cada um vai, na propria fila, para a vaga das roupas dos moradores na hora de ser usado, e so ate a ultima linha
   em uso (no quadro seguinte a primeira roupa volta para la). */
#define MAX_UI 1700
typedef struct { short x[4], y[4], u[4], v[4]; u32 c[4]; } UiQ;      /* 1/16 de pixel e de ponto do atlas */
static UiQ uiq[MAX_UI];
static unsigned char uicam[MAX_UI];      /* camada; bit 7: retangulo de uma cor (sprite) */
static int nui;

static short ui16(float f) { int i = (int)(f * 16.0f + 16384.5f) - 16384; return (short)clampi(i, -8000, 18000); }
static void ui_vert(UiQ *q, int k, const UiV *v)
{
    q->x[k] = ui16(v->x); q->y[k] = ui16(v->y); q->u[k] = (short)(v->u * 16.0f); q->v[k] = (short)(v->v * 16.0f);
    q->c[k] = (u32)v->r | (u32)v->g << 8 | (u32)v->b << 16 | (u32)v->a << 24;
}
void plat_ui_quad(int camada, const UiV *v)
{
    int k;
    if (nui >= MAX_UI) return;
    for (k = 0; k < 4; k++) ui_vert(&uiq[nui], k, v + k);
    uicam[nui++] = (unsigned char)camada;
}
void plat_ui_rect(int camada, const UiV *a, const UiV *b)
{
    if (nui >= MAX_UI) return;
    ui_vert(&uiq[nui], 0, a); ui_vert(&uiq[nui], 1, b);
    uicam[nui++] = (unsigned char)(camada | 0x80);
}

#if defined(LDN_SERIAL) || defined(LDN_SINGLEBUF)
#define UI_ZMSK 1
#else
#define UI_ZMSK 0        /* em paralelo a cena da VU1 vem depois: o Z maximo segura o lugar do HUD */
#endif

/* imagem (ate a linha usada) e paletas para a vaga; as paletas ficam no comeco da pagina compartilhada (os blocos 28 a 31 sao do heroi) */
static void ui_send(int letras, int linhas)
{
    u32 pal = ui_vram + 10 * 8192;
    if (letras) {
        gsKit_texture_send_inline(gs, (u32 *)ui_letras_img, UI_LW, linhas, ui_vram, GS_PSM_T4, UI_LW / 64, GS_CLUT_TEXTURE);
        gsKit_texture_send_inline(gs, (u32 *)ui_letras_pal, 8, 2, pal, GS_PSM_CT32, 1, GS_CLUT_TEXTURE);
        gsKit_texture_send_inline(gs, (u32 *)(ui_letras_pal + 16), 8, 2, pal + 256, GS_PSM_CT32, 1, GS_CLUT_PALLETE);
    } else {
        gsKit_texture_send_inline(gs, (u32 *)ui_icones_img, UI_IW, linhas, ui_vram, GS_PSM_T8, UI_IW / 64, GS_CLUT_TEXTURE);
        gsKit_texture_send_inline(gs, (u32 *)ui_icones_pal, 16, 16, pal, GS_PSM_CT32, 1, GS_CLUT_TEXTURE);
        gsKit_texture_send_inline(gs, (u32 *)(ui_icones_pal + 256), 16, 16, pal + 4 * 256, GS_PSM_CT32, 1, GS_CLUT_PALLETE);
    }
}
static u64 ui_tex0(int cam)
{
    u32 pal = ui_vram + 10 * 8192;
    if (cam >= UI_LETRA)
        return GS_SETREG_TEX0(ui_vram / 256, UI_LW / 64, GS_PSM_T4, 8, 10, 1, 0, (pal + (cam == UI_MASC ? 256 : 0)) / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
    return GS_SETREG_TEX0(ui_vram / 256, UI_IW / 64, GS_PSM_T8, 8, 8, 1, 0, (pal + (cam == UI_CINZA ? 4 * 256 : 0)) / 256, GS_PSM_CT32, 0, 0, GS_CLUT_STOREMODE_LOAD);
}

static void ui_flush(void)
{
    static const unsigned char grupo[6] = { 0, 1, 1, 2, 2, 3 };
    /* o ponto de amostra do GS fica no canto do pixel: meio pixel a menos poe ele no meio, e cada pixel junta certinho 2x2 pontos do atlas */
    int ox = gs->OffsetX - 8, oy = gs->OffsetY - 8, g, i, k, n[4] = { 0, 0, 0, 0 }, alto[4] = { 0, 0, 0, 0 };
    u64 *p, *p0, qf = fbits(1.0f) << 32;
    GSQUEUE *q = gs->CurQueue;
    if (!nui) return;
    if (!ui_vram) { nui = 0; return; }
    if ((u32)q->pool_cur + 98304 >= (u32)q->pool_max[q->dbuf]) { queue_exec(); q = gs->CurQueue; }
    p = p0 = gsKit_heap_alloc(gs, 5, 5 * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(5); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, UI_ZMSK); *p++ = GS_ZBUF_1;
    *p++ = GS_SETREG_TEST(0, 0, 0, 0, 0, 0, 1, 1); *p++ = GS_TEST_1;            /* sem teste de alfa; profundidade sempre passa */
    *p++ = GS_SETREG_ALPHA(0, 1, 0, 1, 0); *p++ = GS_ALPHA_1;                   /* (Cs - Cd) * As + Cd */
    *p++ = GS_SETREG_TEX1(1, 0, 1, 1, 0, 0, 0); *p++ = GS_TEX1_1;               /* bilinear, sem mipmap */
    *p++ = GS_SETREG_CLAMP(GS_CMODE_CLAMP, GS_CMODE_CLAMP, 0, 0, 0, 0); *p++ = GS_CLAMP_1;
    ad_close(p0, p, 5);
    for (i = 0; i < nui; i++) {
        const UiQ *a = &uiq[i];
        g = grupo[uicam[i] & 7];
        n[g]++;
        for (k = 0; k < ((uicam[i] & 0x80) ? 2 : 4); k++) if (a->v[k] > alto[g]) alto[g] = a->v[k];
    }
    for (g = 0; g < 4; g++) {
        int tex = g == 1 || g == 2, nq = 0, prim = -1, cam = -1;
        if (!n[g]) continue;
        if (tex) {
            int lin = ((alto[g] >> 4) + 32) & ~31, max_ = g == 2 ? UI_LH : UI_IH;
            ui_send(g == 2, lin > max_ ? max_ : lin);
            npc_img = 0;                                   /* a roupa que estava na vaga saiu */
        }
        for (i = 0; i < nui; i++) if (grupo[uicam[i] & 7] == g) nq += (uicam[i] & 0x80) ? (tex ? 7 : 4) : (tex ? 14 : 9);
        if ((u32)q->pool_cur + (u32)nq * 16 + 4096 >= (u32)q->pool_max[q->dbuf]) break;      /* nao cabe: melhor sem o resto do que estourar */
        p = p0 = gsKit_heap_alloc(gs, nq, nq * 16, GIF_AD);
        if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(nq); *p++ = GIF_AD; }
        for (i = 0; i < nui; i++) {
            const UiQ *a = &uiq[i];
            int c = uicam[i] & 7, ret = uicam[i] & 0x80;
            if (grupo[c] != g) continue;
            if (tex && c != cam) { *p++ = ui_tex0(c); *p++ = GS_TEX0_1; cam = c; }
            if (ret) {
                if (prim != 1) { *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_SPRITE, 0, tex, 0, 1, 0, 1, 0, 0); *p++ = GS_PRIM; prim = 1; }
                *p++ = (u64)a->c[0] | qf; *p++ = GS_RGBAQ;
            } else { *p++ = GS_SETREG_PRIM(GS_PRIM_PRIM_TRISTRIP, 1, tex, 0, 1, 0, 1, 0, 0); *p++ = GS_PRIM; prim = 0; }
            for (k = 0; k < (ret ? 2 : 4); k++) {
                if (!ret) { *p++ = (u64)a->c[k] | qf; *p++ = GS_RGBAQ; }
                if (tex) { *p++ = GS_SETREG_UV(a->u[k], a->v[k]); *p++ = GS_UV; }
                *p++ = GS_SETREG_XYZ2(a->x[k] + ox, a->y[k] + oy, ZMAX); *p++ = GS_XYZ2;
            }
        }
        ad_close(p0, p, nq);
    }
    nui = 0;
    p = p0 = gsKit_heap_alloc(gs, 2, 2 * 16, GIF_AD);
    if (p0 == gs->CurQueue->last_tag) { *p++ = GIF_TAG_AD(2); *p++ = GIF_AD; }
    *p++ = GS_SETREG_ZBUF(gs->ZBuffer / 8192, gs->PSMZ, 0); *p++ = GS_ZBUF_1;
    *p++ = GS_SETREG_TEST(gs->Test->ATE, gs->Test->ATST, gs->Test->AREF, gs->Test->AFAIL, gs->Test->DATE, gs->Test->DATM, gs->Test->ZTE, gs->Test->ZTST);
    *p++ = GS_TEST_1;
    ad_close(p0, p, 2);
    cur_tex = -1;
}

void plat_rect(float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b)
{
    if (!queue_room()) return;
    gsKit_prim_sprite(gs, x, y, x + w, y + h, ZMAX, GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00));
    count_prim();
}

/* ---------- trabalho de fundo ---------- */
void (*plat_fundo)(void);
#define FUNDO_RESTO 6.4f      /* ms antes do vsync da troca: os efeitos, o HUD, a fila do GS e a sobra para uma tarefa que demore mais que o costume */
float plat_sobra(void)
{
    float t = (float)(read_count() - frame_start) / 294912.0f, vs = gs->Mode == GS_MODE_PAL ? 20.0f : 16.683f, fim = 2.0f * vs - FUNDO_RESTO;
    while (t > fim + FUNDO_RESTO - 1.4f) fim += vs;                               /* este vsync ja era: a tela so troca no outro, e ate la ha tempo */
    t = fim - t;
    if (t < 1.5f && (*(volatile u32 *)0x10009000 & 0x100)) t = 1.5f;      /* a VU1 ainda desenha: esperar por ela ou trabalhar da no mesmo */
    return t;
}
float plat_custo(unsigned int t0, float nominal) { (void)nominal; return (float)(read_count() - t0) / 294912.0f; }

void plat_end(void)
{
#if defined(LDN_SERIAL) || defined(LDN_SINGLEBUF)
    /* modo antigo (teste): tudo em serie */
    unsigned int now, t0;
    plat_where = 5;
    queue_exec();
    prims = 0;
    plat_where = 6;
    dma_wait();
    now = read_count();
    work_ms = work_ms * 0.9f + 0.1f * ((float)(now - frame_start) / 294912.0f);
    t0 = now;
    plat_where = 7;
    vu1_frame_kick();
    if (plat_fundo) plat_fundo();
    plat_where = 8;
    vu1_frame_wait();
    plat_where = 9;
    /* reflexos, sombras, arvores de longe e particulas por cima da cena (a VU1 ja desenhou). Mesmo sem nenhum deles vai uma fila
       curta: o FINISH dela diz que o GS acabou o quadro inteiro, e so entao ele pode aparecer */
    rfl_flush();
    shd_flush();
    tspr_flush();
    flm_flush();
    fx_flush();
    fx_end();
    ui_flush();                    /* HUD e menus por cima de tudo */
    queue_exec();
    queue_wait();
    now = read_count();
    wait_ms = wait_ms * 0.9f + 0.1f * ((float)(now - t0) / 294912.0f);
    plat_where = 10;
    flip_screen(vs_count);
    wd_frames++;
#else

    /* Quadro em paralelo: o EE ja montou este quadro inteiro; a VU1/GS pode ainda estar
       desenhando o anterior. Espera ele acabar, mostra, e manda este para a VU1/GS
       desenhar enquanto o EE ja calcula o proximo. */
    unsigned int now = read_count(), t0;
    work_ms = work_ms * 0.9f + 0.1f * ((float)(now - frame_start) / 294912.0f);
    t0 = now;
    if (!flipped_early) {
        vu1_frame_wait();
        now = read_count();
        wait_ms = wait_ms * 0.9f + 0.1f * ((float)(now - t0) / 294912.0f);
        flip_screen(now - t0 > 29491u ? vs_count : vs_count - 1);      /* se nao esperou, ja estava pronto antes */
    }
    flipped_early = 0;
    if (nspr || nshd || nrfl || ntspr || nflm) { rfl_flush(); shd_flush(); tspr_flush(); flm_flush(); fx_flush(); fx_end(); }
    ui_flush();
    queue_exec();                  /* fundo, triangulos do EE e HUD deste quadro */
    prims = 0;
    dma_wait();
    vu1_frame_kick();              /* cena 3D deste quadro (o Z-buffer ordena) */
    if (plat_fundo) plat_fundo();
#endif
    queue_ms = queue_ms * 0.9f + 0.1f * queue_acc;
    queue_acc = 0.0f;
    now = read_count();
    if (vs_ok && !gs->FirstFrame)
        /* tempo do quadro pela contagem de vsyncs: passo do jogo sempre igual (movimento liso) */
        frame_dt = (float)flip_n / (gs->Mode == GS_MODE_PAL ? 50.0f : 60.0f);
    else
        frame_dt = (float)(now - last_count) / 294912000.0f;
    if (frame_dt < 1.0f / 120.0f) frame_dt = 1.0f / 120.0f;
    if (frame_dt > 1.0f / 15.0f) frame_dt = 1.0f / 15.0f;
    last_count = now;
    frame_start = now;
}

float plat_wait_ms(void) { return wait_ms; }
unsigned int plat_cycles(void) { return read_count(); }

/* maior bloco livre na memoria (MB), medido uma vez depois de carregar tudo */
float plat_free_mb(void)
{
    /* livre de verdade: buracos do malloc + o que falta entre o topo do heap e o fim da RAM (menos a pilha).
       (sondar com malloc grande enganava: mostrava sempre ~32 MB) */
    static float mb = -1.0f;
    static int calls;
    if (mb < 0.0f || ++calls % 60 == 0) {
        struct mallinfo mi = mallinfo();
        unsigned int top = (unsigned int)sbrk(0);
        unsigned int end_ = 0x02000000u - 0x40000u;
        mb = ((float)mi.fordblks + (top < end_ ? (float)(end_ - top) : 0.0f)) / 1048576.0f;
    }
    return mb;
}
