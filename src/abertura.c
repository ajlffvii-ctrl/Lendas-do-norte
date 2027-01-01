/* Lendas do Norte - tela de abertura (ver abertura.h) */
#include <stdlib.h>
#include <string.h>
#include "abertura.h"
#include "platform.h"
#include "ui.h"

#define AL 1280                 /* a arte: o dobro da tela do PS2, como as letras do HUD */
#define AA 896
#define FL 256                  /* cada folha mandada para a memoria de video (a vaga das nuvens, que ainda nao tem uso) */
#define FA 192
#define BORDA 2                 /* pontos repetidos da folha vizinha em volta, para a emenda nao aparecer */
#define MAX_FOLHAS 30
#define SURGE 0.6f              /* segundos: aparecendo, na tela e sumindo */
#define FICA 5.0f
#define SOME 0.5f

/* o ponto de amostra do GS fica no canto do pixel: meio pixel a menos poe ele no meio, e cada pixel junta certinho 2 x 2 pontos (ver ui_flush) */
#ifdef HOST_BUILD
#define MEIO 0.0f
#else
#define MEIO 0.5f
#endif

typedef struct { unsigned char *p; int x, y, w, h, linhas; } Folha;

/* desfaz comprime() de tools/build_abertura.py */
static void abre(const unsigned char *z, unsigned char *o, unsigned char *fim)
{
    while (o < fim) {
        int c = *z++, novos = c >> 5, copia = (c & 31) + 2, v;
        const unsigned char *de;
        if (novos == 7) do { v = *z++; novos += v; } while (v == 255);
        if (copia == 33) do { v = *z++; copia += v; } while (v == 255);
        if (novos > fim - o) novos = (int)(fim - o);
        memcpy(o, z, (size_t)novos);
        o += novos; z += novos;
        if (o >= fim) break;
        v = *z++;
        de = o - (v == 0 ? 1 : v < 192 ? AL - 96 + v : ((v & 63) << 8 | *z++));
        if (copia > fim - o) copia = (int)(fim - o);
        while (copia-- > 0) *o++ = *de++;
    }
}

/* corta a arte em folhas, pulando os pedacos vazios -> quantas */
static int corta(const unsigned char *arte, unsigned char *mem, Folha *f)
{
    int n = 0, x, y, i, k, ul = FL - 2 * BORDA, ua = FA - 2 * BORDA;
    for (y = 0; y < AA; y += ua)
        for (x = 0; x < AL && n < MAX_FOLHAS; x += ul) {
            int w = AL - x < ul ? AL - x : ul, h = AA - y < ua ? AA - y : ua, tem = 0;
            for (i = 0; i < h && !tem; i++) for (k = 0; k < w; k++) if (abertura_pal[arte[(y + i) * AL + x + k]] >> 24) { tem = 1; break; }
            if (!tem) continue;
            f[n].p = mem + n * FL * FA; f[n].x = x; f[n].y = y; f[n].w = w; f[n].h = h; f[n].linhas = h + 2 * BORDA;
            for (i = 0; i < f[n].linhas; i++) {
                int ly = y + i - BORDA;
                const unsigned char *l = arte + (ly < 0 ? 0 : ly >= AA ? AA - 1 : ly) * AL;
                for (k = 0; k < FL; k++) { int lx = x + k - BORDA; f[n].p[i * FL + k] = l[lx < 0 ? 0 : lx >= AL ? AL - 1 : lx]; }
            }
            n++;
        }
    return n;
}

static void quadro(const Folha *f, int n, float luz)
{
    float ex = (float)plat_width() / (float)AL, ey = (float)plat_height() / (float)AA, lt = (float)plat_width(), at = (float)plat_height();
    int i, k;
    plat_begin(abertura_ceu[ABERTURA_CEU - 1].c[0], abertura_ceu[ABERTURA_CEU - 1].c[1], abertura_ceu[ABERTURA_CEU - 1].c[2]);
    for (i = 0; i + 1 < ABERTURA_CEU; i++) {                 /* o ceu */
        const AberturaCeu *a = &abertura_ceu[i], *b = a + 1;
        SV v[4];
        memset(v, 0, sizeof v);
        for (k = 0; k < 4; k++) {
            const AberturaCeu *c = k & 2 ? b : a;
            v[k].x = (k & 1) ? lt : 0.0f; v[k].y = c->y * at; v[k].r = c->c[0]; v[k].g = c->c[1]; v[k].b = c->c[2]; v[k].f = 255;
        }
        plat_tri(&v[0], &v[1], &v[2]); plat_tri(&v[1], &v[3], &v[2]);
    }
    for (i = 0; i < n; i++) {                                /* a arte por cima, folha por folha */
        CeuV v[4];
        float alto = f[i].linhas > 128 ? 256.0f : 128.0f;
        plat_ceu_folha(f[i].p, f[i].linhas);
        plat_ceu_paleta(abertura_pal);                       /* depois de cada folha: e ela que manda o GS esquecer os pontos da anterior (TEXFLUSH) */
        for (k = 0; k < 4; k++) {
            int dx = (k & 1) ? f[i].w : 0, dy = (k & 2) ? f[i].h : 0;
            v[k].x = (float)(f[i].x + dx) * ex - MEIO; v[k].y = (float)(f[i].y + dy) * ey - MEIO; v[k].q = 1.0f;
            v[k].u = (float)(BORDA + dx) / (float)FL; v[k].v = (float)(BORDA + dy) / alto; v[k].a = 128; v[k].f = 255;
        }
        plat_ceu_tira(v, 4);
    }
    if (luz < 1.0f) ui_topo(0.0f, 0.0f, 1280.0f, 1100.0f, cor(0, 0, 0, (int)(255.0f * (1.0f - luz) + 0.5f)));
    plat_end();
}

static float suave(float k) { k = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k; return k * k * (3.0f - 2.0f * k); }

void abertura(void)
{
    unsigned char *mem, *base, *arte;
    Folha f[MAX_FOLHAS];
    float t = 0.0f, fim = SURGE + FICA;
    int n;
#ifdef HOST_BUILD
    if (!getenv("ABERTURA")) return;                         /* os testes comecam direto no jogo */
#endif
    if (!plat_tex_ok()) return;
    mem = malloc((size_t)(MAX_FOLHAS * FL * FA + AL * AA + 64));
    if (!mem) return;
    base = mem + (64 - ((size_t)mem & 63)); arte = base + MAX_FOLHAS * FL * FA;      /* as folhas alinhadas, para o DMA */
    abre(abertura_lz, arte, arte + AL * AA);
    n = corta(arte, base, f);
    while (t < fim + SOME) {
        Input in;
        quadro(f, n, suave(t / SURGE) * suave((fim + SOME - t) / SOME));
        t += plat_dt();
        plat_input(&in);
        if (t > SURGE && t < fim && (in.buttons & (BTN_CROSS | BTN_CIRCLE | BTN_START))) fim = t;
    }
    plat_begin(0, 0, 0); plat_end();                         /* preto nas duas telas antes de devolver a memoria */
    plat_begin(0, 0, 0); plat_end();
    free(mem);
}
