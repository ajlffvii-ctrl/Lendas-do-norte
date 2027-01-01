#define _DEFAULT_SOURCE
#include <sys/mman.h>
/* Plataforma de teste no PC: rasterizador por software + entradas por roteiro.
   Gera capturas PPM dos quadros pedidos. Nao vai para o PS2. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../src/platform.h"
#include "../src/tex.h"
#include "../src/chama_data.h"
#include "../src/ui_data.h"

/* -DHOST_W=1280 -DHOST_H=896: o mesmo jogo no dobro do tamanho (para ver os menus de perto) */
#ifndef HOST_W
#define HOST_W 640
#define HOST_H 448
#endif
#define W HOST_W
#define H HOST_H

static unsigned char fb[H][W][3];
static float zb[H][W];
int host_frame;

typedef struct { int frames; unsigned buttons; float lx, ly, rx, ry; int tp; } Step;
extern void game_teleport(float x, float z, float yaw);
static Step steps[2048];
static int nsteps, cur_step, step_left;
static int snaps[256], nsnaps;
static const char *outdir = "out";
static int total_frames;

static unsigned parse_buttons(const char *s)
{
    unsigned b = 0;
    if (strstr(s, "UP")) b |= BTN_UP;
    if (strstr(s, "DOWN")) b |= BTN_DOWN;
    if (strstr(s, "LEFT")) b |= BTN_LEFT;
    if (strstr(s, "RIGHT")) b |= BTN_RIGHT;
    if (strstr(s, "CROSS")) b |= BTN_CROSS;
    if (strstr(s, "SQUARE")) b |= BTN_SQUARE;
    if (strstr(s, "TRIANGLE")) b |= BTN_TRIANGLE;
    if (strstr(s, "CIRCLE")) b |= BTN_CIRCLE;
    if (strstr(s, "L1")) b |= BTN_L1;
    if (strstr(s, "R1")) b |= BTN_R1;
    if (strstr(s, "L2")) b |= BTN_L2;
    if (strstr(s, "R2")) b |= BTN_R2;
    if (strstr(s, "START")) b |= BTN_START;
    if (strstr(s, "R3")) b |= BTN_R3;
    if (strstr(s, "L3")) b |= BTN_L3;
    if (strstr(s, "SELECT")) b |= BTN_SELECT;
    return b;
}

int plat_init(void)
{
    if (getenv("PREFALTA")) mlockall(MCL_CURRENT | MCL_FUTURE);      /* medir tempo sem a primeira leitura de cada pagina no meio */
    const char *script = getenv("SCRIPT"), *snap = getenv("SNAP"), *o = getenv("OUT");
    char line[256];
    FILE *f;
    if (o) outdir = o;
    if (script && (f = fopen(script, "r"))) {
        while (fgets(line, sizeof line, f) && nsteps < 2048) {
            Step s;
            char btn[128];
            memset(&s, 0, sizeof s);
            if (line[0] == '#' || line[0] == '\n') continue;
            if (!strncmp(line, "@tp", 3)) {
                s.tp = 1; s.frames = 1;
                sscanf(line + 3, "%f %f %f", &s.lx, &s.ly, &s.rx);
                steps[nsteps++] = s; total_frames += 1;
                continue;
            }
            if (sscanf(line, "%d %127s %f %f %f %f", &s.frames, btn, &s.lx, &s.ly, &s.rx, &s.ry) >= 2) {
                s.buttons = parse_buttons(btn);
                steps[nsteps++] = s;
                total_frames += s.frames;
            }
        }
        fclose(f);
    }
    if (snap) {
        char *dup = strdup(snap), *tok = strtok(dup, ",");
        while (tok && nsnaps < 256) { snaps[nsnaps++] = atoi(tok); tok = strtok(NULL, ","); }
        free(dup);
    }
    if (total_frames == 0) total_frames = 120;
    step_left = nsteps ? steps[0].frames : 0;
#ifdef VU1_EMU
    vu1_init();
#endif
    return 1;
}

int plat_width(void) { return W; }
int plat_height(void) { return H; }
int plat_running(void) { return host_frame < total_frames; }
float plat_dt(void) { return 1.0f / 60.0f; }
float plat_work_ms(void) { return 0.0f; }
float plat_wait_ms(void) { return 0.0f; }
float plat_total_ms(void) { return 0.0f; }
/* VU1_EMU: simulador com o src/vu1.c e o microprograma de verdade (host/vu1_emu.c): a VU1 desenha quando a cadeia DMA manda, e o que o EE poe por
   cima da cena (sombras, reflexos) espera por ela, como no PS2 */
#ifdef VU1_EMU
void emu_comeca(void); void emu_cena(void); void emu_fim(void);
void plat_cena(void) { emu_cena(); }
#else
void plat_cena(void) {}
int plat_gs_livre(void) { return 1; }
#endif
long vu1_host_bytes(void);
extern float host_mem_mb;
float plat_free_mb(void)      /* 0 = sem medida (sem VUPROF nem VUDRAW, nada ocupa a memoria das malhas) */
{
    static int lido;
    if (!lido) { const char *e = getenv("MEMMB"); if (e) host_mem_mb = (float)atof(e); lido = 1; }
    return vu1_host_bytes() ? fmaxf(host_mem_mb - (float)vu1_host_bytes() / 1048576.0f, 0.01f) : 0.0f;
}
unsigned int plat_cycles(void) { return (unsigned int)(clock() * (294912000.0 / CLOCKS_PER_SEC)); }
#ifdef VU1_EMU
int plat_tex_regs(int tex, unsigned long long r[3]) { r[0] = plat_tex0(tex); r[1] = r[2] = 0; return tex > 0 && tex < TX_COUNT; }
#else
int plat_tex_regs(int tex, unsigned long long r[3]) { r[0] = r[1] = r[2] = 0; return tex > 0 && tex < TX_COUNT; }
#endif

void plat_input(Input *in)
{
    memset(in, 0, sizeof *in);
    while (cur_step < nsteps && step_left <= 0) {
        cur_step++;
        if (cur_step < nsteps) step_left = steps[cur_step].frames;
    }
    if (cur_step < nsteps) {
        Step *s = &steps[cur_step];
        if (s->tp) { game_teleport(s->lx, s->ly, s->rx); step_left--; return; }
        in->buttons = s->buttons;
        in->lx = s->lx; in->ly = s->ly; in->rx = s->rx; in->ry = s->ry;
        step_left--;
    }
}

void plat_begin(unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            fb[y][x][0] = r; fb[y][x][1] = g; fb[y][x][2] = b;
            zb[y][x] = 0.0f;
        }
#ifdef VU1_EMU
    emu_comeca();
#endif
}

static float edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static int nodraw = -1;
long host_tris;
void plat_tri(const SV *a, const SV *b, const SV *c)
{
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    host_tris++;
    if (nodraw) return;
    float area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
    int minx, maxx, miny, maxy, x, y;
    if (area == 0.0f) return;
    minx = (int)(a->x < b->x ? (a->x < c->x ? a->x : c->x) : (b->x < c->x ? b->x : c->x));
    maxx = (int)(a->x > b->x ? (a->x > c->x ? a->x : c->x) : (b->x > c->x ? b->x : c->x)) + 1;
    miny = (int)(a->y < b->y ? (a->y < c->y ? a->y : c->y) : (b->y < c->y ? b->y : c->y));
    maxy = (int)(a->y > b->y ? (a->y > c->y ? a->y : c->y) : (b->y > c->y ? b->y : c->y)) + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > W) maxx = W;
    if (maxy > H) maxy = H;
    for (y = miny; y < maxy; y++)
        for (x = minx; x < maxx; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = edge(b->x, b->y, c->x, c->y, px, py) / area;
            float w1 = edge(c->x, c->y, a->x, a->y, px, py) / area;
            float w2 = 1.0f - w0 - w1;
            float q;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            q = w0 * a->q + w1 * b->q + w2 * c->q;
            if (q < zb[y][x]) continue;   /* teste GEQUAL como no GS */
            zb[y][x] = q;
            fb[y][x][0] = (unsigned char)(w0 * a->r + w1 * b->r + w2 * c->r);
            fb[y][x][1] = (unsigned char)(w0 * a->g + w1 * b->g + w2 * c->g);
            fb[y][x][2] = (unsigned char)(w0 * a->b + w1 * b->b + w2 * c->b);
        }
}

void plat_rect(float fx, float fy, float w, float h, unsigned char r, unsigned char g, unsigned char b)
{
    int x0 = (int)(fx + 0.5f), y0 = (int)(fy + 0.5f), x1 = (int)(fx + w + 0.5f), y1 = (int)(fy + h + 0.5f), x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            fb[y][x][0] = r; fb[y][x][1] = g; fb[y][x][2] = b;
            zb[y][x] = 1.0f;
        }
}

/* particulas: guardadas e desenhadas no fim do quadro (como no PS2) */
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
    if (a->add != b->add) return a->add - b->add;
    return a->q < b->q ? -1 : a->q > b->q ? 1 : 0;
}

/* chamas: como no PS2, somadas a cena com teste de profundidade */
typedef struct { float x, y, hw, hh, q; int tile, flip, a; } Flm;
static Flm flm[24];
static int nflm;
static const unsigned char *flm_img[4];
void plat_flame_img(const unsigned char *const quadros[4]) { memcpy(flm_img, quadros, sizeof(flm_img)); }
void plat_flame(float sx, float sy, float hw, float hh, float q, int tile, int flip, int a)
{
    Flm f;
    if (nflm >= 24 || hh < 1.0f || a <= 0) return;
    f.x = sx; f.y = sy; f.hw = hw; f.hh = hh; f.q = q; f.tile = tile & 3; f.flip = flip; f.a = a > 128 ? 128 : a;
    flm[nflm++] = f;
}
static void flm_flush(void)
{
    int i, x, y, k;
    float cor[256][3];
    for (i = 0; i < 256; i++) {
        unsigned int c = chama_pal[(i & ~0x18) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)];
        cor[i][0] = (float)(c & 255); cor[i][1] = (float)(c >> 8 & 255); cor[i][2] = (float)(c >> 16 & 255);
    }
    for (i = 0; i < nflm; i++) {
        const Flm *f = &flm[i];
        int x0 = (int)(f->x - f->hw), x1 = (int)(f->x + f->hw) + 1, y0 = (int)(f->y - f->hh), y1 = (int)(f->y + f->hh) + 1;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > W) x1 = W;
        if (y1 > H) y1 = H;
        for (y = y0; y < y1; y++)
            for (x = x0; x < x1; x++) {
                float fu = ((float)x + 0.5f - (f->x - f->hw)) / (2.0f * f->hw) * 63.0f, fv = ((float)y + 0.5f - (f->y - f->hh)) / (2.0f * f->hh) * 127.0f;
                int ua, va;
                float au, av;
                const unsigned char *p;
                if (f->q < zb[y][x]) continue;
                if (f->flip) fu = 63.0f - fu;
                if (fu < 0.0f) fu = 0.0f;
                if (fv < 0.0f) fv = 0.0f;
                ua = (int)fu; va = (int)fv;
                if (ua > 62) ua = 62;
                if (va > 126) va = 126;
                au = fu - (float)ua; av = fv - (float)va;
                p = flm_img[f->tile] + va * 64 + ua;
                for (k = 0; k < 3; k++) {
                    float c = (cor[p[0]][k] * (1.0f - au) + cor[p[1]][k] * au) * (1.0f - av) + (cor[p[64]][k] * (1.0f - au) + cor[p[65]][k] * au) * av;
                    c = (float)fb[y][x][k] + c * (float)f->a / 128.0f;
                    fb[y][x][k] = (unsigned char)(c > 255.0f ? 255.0f : c);
                }
            }
    }
    nflm = 0;
}

static void fx_flush(void)
{
    const TexImage *t = &tex_images[TX_FX];
    int i, x, y;
    if (nodraw > 0) { nspr = nflm = 0; return; }
    flm_flush();
    qsort(spr, (size_t)nspr, sizeof(Spr), spr_cmp);
    for (i = 0; i < nspr; i++) {
        const Spr *s = &spr[i];
        int x0 = (int)(s->x - s->h), x1 = (int)(s->x + s->h) + 1, y0 = (int)(s->y - s->h), y1 = (int)(s->y + s->h) + 1;
        float u0 = (float)((s->cell & 1) * 64 + 1), v0 = (float)((s->cell >> 1) * 64 + 1);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > W) x1 = W;
        if (y1 > H) y1 = H;
        for (y = y0; y < y1; y++)
            for (x = x0; x < x1; x++) {
                float fu = u0 + ((x + 0.5f) - (s->x - s->h)) / (2.0f * s->h) * 62.0f - 0.5f;
                float fv = v0 + ((y + 0.5f) - (s->y - s->h)) / (2.0f * s->h) * 62.0f - 0.5f;
                int xa = (int)floorf(fu), ya = (int)floorf(fv), k;
                float ax = fu - xa, ay = fv - ya, ta, al;
                if (s->q < zb[y][x]) continue;
                if (xa < 0) xa = 0;
                if (ya < 0) ya = 0;
                if (xa > 126) xa = 126;
                if (ya > 126) ya = 126;
                {
                    float a00 = (float)(t->pal[t->idx[ya * 128 + xa]] >> 24), a10 = (float)(t->pal[t->idx[ya * 128 + xa + 1]] >> 24);
                    float a01 = (float)(t->pal[t->idx[(ya + 1) * 128 + xa]] >> 24), a11 = (float)(t->pal[t->idx[(ya + 1) * 128 + xa + 1]] >> 24);
                    ta = (a00 + (a10 - a00) * ax) * (1 - ay) + (a01 + (a11 - a01) * ax) * ay;
                }
                al = ta * (float)s->a / (128.0f * 128.0f);
                for (k = 0; k < 3; k++) {
                    float c = (float)(k == 0 ? s->r : k == 1 ? s->g : s->b), d = (float)fb[y][x][k], o;
                    o = s->add ? d + c * al : d + (c - d) * al;
                    fb[y][x][k] = (unsigned char)(o > 255.0f ? 255.0f : o);
                }
            }
    }
    nspr = 0;
}

/* arvores de longe (impostores): como no PS2, com recorte, neblina e Z gravado */
static unsigned char hfog[3];
#define MAX_TSPR 1100
typedef struct { float sx, sy, hw, hh, q, f; int cell, shade, mip; } TSpr;
static TSpr tspr[MAX_TSPR];
static int ntspr;

void plat_tree_sprite(float sx, float sy, float hw, float hh, float q, int cell, int shade, float fog, int mip)
{
    TSpr *t;
    if (ntspr >= MAX_TSPR || hh < 0.5f || hw < 0.25f) return;
    t = &tspr[ntspr++];
    t->sx = sx; t->sy = sy; t->hw = hw; t->hh = hh; t->q = q; t->f = fog; t->cell = cell; t->shade = shade; t->mip = mip;
}

static float tex_sample(const TexImage *t, float u, float v, float out[3]);
static void tspr_flush(void)
{
    int i, x, y, k;
    if (nodraw > 0) { ntspr = 0; return; }
    for (i = 0; i < ntspr; i++) {
        const TSpr *s = &tspr[i];
        int cj = s->cell & 4;
        TexImage lv = tex_images[cj ? TX_CONJ : TX_TREEIMP];
        int x0 = (int)(s->sx - s->hw), x1 = (int)(s->sx + s->hw) + 1, y0 = (int)(s->sy - s->hh), y1 = (int)(s->sy + s->hh) + 1;
        float u0 = cj ? 1.0f : (float)((s->cell & 1) * 64 + 1), v0 = (float)((cj ? s->cell & 1 : s->cell >> 1 & 1) * 64 + 1), ul = cj ? 126.0f : 62.0f;
        if (s->mip) { lv.idx = lv.mip[0]; lv.w /= 2; lv.h /= 2; }
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > W) x1 = W;
        if (y1 > H) y1 = H;
        for (y = y0; y < y1; y++)
            for (x = x0; x < x1; x++) {
                float fu = ((x + 0.5f) - (s->sx - s->hw)) / (2.0f * s->hw);
                float tu = u0 + (s->cell & 8 ? 1.0f - fu : fu) * ul, tc[3];
                float tv = v0 + ((y + 0.5f) - (s->sy - s->hh)) / (2.0f * s->hh) * 62.0f;
                if (fu < 0.0f || fu > 1.0f || fabsf((float)y + 0.5f - s->sy) > s->hh) continue;      /* o GS so pinta o ponto que cai dentro */
                if (s->q < zb[y][x]) continue;
                if (tex_sample(&lv, tu / 128.0f, tv / 128.0f, tc) < 16.0f) continue;            /* bilinear e teste de alfa */
                zb[y][x] = s->q;
                for (k = 0; k < 3; k++) {
                    float v = tc[k] * (float)s->shade / 128.0f;
                    v = v + ((float)hfog[k] - v) * s->f;
                    fb[y][x][k] = (unsigned char)(v > 255.0f ? 255.0f : v < 0.0f ? 0.0f : v);
                }
            }
    }
    ntspr = 0;
}


/* desenho 2D (HUD e menus): como no PS2, no fim do quadro e em quatro grupos */
#define MAX_UI 1700
typedef struct { UiV v[4]; unsigned char cam, ret; } UiQ;
static UiQ uiq[MAX_UI];
static int nui;
int host_ui_max;

void plat_ui_quad(int camada, const UiV *v)
{
    if (nui >= MAX_UI) return;
    memcpy(uiq[nui].v, v, sizeof(uiq[0].v)); uiq[nui].cam = (unsigned char)camada; uiq[nui++].ret = 0;
}
void plat_ui_rect(int camada, const UiV *a, const UiV *b)
{
    UiV v[4];
    if (nui >= MAX_UI) return;
    v[0] = v[1] = v[2] = v[3] = *a;
    v[1].x = v[3].x = b->x; v[1].u = v[3].u = b->u; v[2].y = v[3].y = b->y; v[2].v = v[3].v = b->v;
    plat_ui_quad(camada, v);
}

/* ponto do atlas (com filtro bilinear) -> cor e opacidade, 128 = neutro */
static void ui_ponto(int cam, float u, float v, float o[4])
{
    float fu = u - 0.5f, fv = v - 0.5f, ax, ay;
    int x0 = (int)floorf(fu), y0 = (int)floorf(fv), i, k, let = cam >= UI_LETRA;
    int aw = let ? UI_LW : UI_IW, ah = let ? UI_LH : UI_IH;
    ax = fu - (float)x0; ay = fv - (float)y0;
    o[0] = o[1] = o[2] = o[3] = 0.0f;
    for (i = 0; i < 4; i++) {
        int x = x0 + (i & 1), y = y0 + (i >> 1), c;
        float w = ((i & 1) ? ax : 1.0f - ax) * ((i >> 1) ? ay : 1.0f - ay);
        unsigned p;
        x = x < 0 ? 0 : x >= aw ? aw - 1 : x; y = y < 0 ? 0 : y >= ah ? ah - 1 : y;
        if (let) { c = ui_letras_img[(y * aw + x) >> 1]; c = (x & 1) ? c >> 4 : c & 15; p = ui_letras_pal[(cam == UI_MASC ? 16 : 0) + c]; }
        else { c = ui_icones_img[y * aw + x]; c = (c & ~0x18) | ((c & 0x08) << 1) | ((c & 0x10) >> 1); p = ui_icones_pal[(cam == UI_CINZA ? 256 : 0) + c]; }
        for (k = 0; k < 4; k++) o[k] += w * (float)((p >> (8 * k)) & 255);
    }
}

static void ui_tri(int cam, const UiV *a, const UiV *b, const UiV *c)
{
    float area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
    int minx, maxx, miny, maxy, x, y, k;
    if (fabsf(area) < 1e-6f) return;
    if (area < 0.0f) { const UiV *t = b; b = c; c = t; area = -area; }
    minx = (int)floorf(fminf(a->x, fminf(b->x, c->x))); maxx = (int)fmaxf(a->x, fmaxf(b->x, c->x)) + 1;
    miny = (int)floorf(fminf(a->y, fminf(b->y, c->y))); maxy = (int)fmaxf(a->y, fmaxf(b->y, c->y)) + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > W) maxx = W;
    if (maxy > H) maxy = H;
    for (y = miny; y < maxy; y++)
        for (x = minx; x < maxx; x++) {
            /* cada ponto cai num triangulo so: a borda de cima e a da esquerda contam (como no GS) */
            const UiV *V[3];
            float px = (float)x + 0.5f, py = (float)y + 0.5f, w[3], col[4], t[4], al;
            int in = 1;
            V[0] = a; V[1] = b; V[2] = c;
            for (k = 0; k < 3 && in; k++) {
                const UiV *p = V[(k + 1) % 3], *q = V[(k + 2) % 3];
                float dx = q->x - p->x, dy = q->y - p->y;
                w[k] = edge(p->x, p->y, q->x, q->y, px, py);
                if (w[k] < 0.0f || (w[k] == 0.0f && !(dy < 0.0f || (dy == 0.0f && dx > 0.0f)))) in = 0;
            }
            if (!in) continue;
            for (k = 0; k < 3; k++) w[k] /= area;
            col[0] = w[0] * a->r + w[1] * b->r + w[2] * c->r; col[1] = w[0] * a->g + w[1] * b->g + w[2] * c->g;
            col[2] = w[0] * a->b + w[1] * b->b + w[2] * c->b; col[3] = w[0] * a->a + w[1] * b->a + w[2] * c->a;
            if (cam != UI_FORMA && cam != UI_TOPO) {
                ui_ponto(cam, w[0] * a->u + w[1] * b->u + w[2] * c->u, w[0] * a->v + w[1] * b->v + w[2] * c->v, t);
                for (k = 0; k < 4; k++) col[k] = col[k] * t[k] / 128.0f;
            }
            al = col[3] / 128.0f; if (al > 1.0f) al = 1.0f;
            for (k = 0; k < 3; k++) {
                float o = (float)fb[y][x][k];
                o += ((col[k] > 255.0f ? 255.0f : col[k]) - o) * al;
                fb[y][x][k] = (unsigned char)(o + 0.5f);
            }
        }
}

static void ui_flush(void)
{
    static const unsigned char grupo[6] = { 0, 1, 1, 2, 2, 3 };
    int g, i;
    if (nui > host_ui_max) { host_ui_max = nui; if (getenv("UISTAT")) fprintf(stderr, "UI %d de %d no quadro %d\n", nui, MAX_UI, host_frame); }
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    for (g = 0; g < 4 && !nodraw; g++)
        for (i = 0; i < nui; i++) {
            const UiQ *q = &uiq[i];
            if (grupo[q->cam] != g) continue;
            ui_tri(q->cam, &q->v[0], &q->v[1], &q->v[2]);
            ui_tri(q->cam, &q->v[1], &q->v[3], &q->v[2]);
        }
    nui = 0;
}

/* trabalho de fundo com um relogio de mentira: 8 ms por quadro (SOBRA=ms muda, para testar o jogo apertado) */
void (*plat_fundo)(void);
static float fundo_gasto;
float plat_sobra(void)
{
    static float folga = -99.0f;
    if (folga < -90.0f) folga = getenv("SOBRA") ? (float)atof(getenv("SOBRA")) : 8.0f;
    return folga - fundo_gasto;
}
float plat_custo(unsigned int t0, float nominal) { (void)t0; fundo_gasto += nominal; return nominal; }

#ifdef VU1_EMU
static void sobre_flush(void);
#endif
void plat_end(void)
{
    int i;
    fundo_gasto = 0.0f;
#ifdef VU1_EMU
    emu_fim();                       /* manda o fim da cena, faz o trabalho de fundo e espera a VU1 */
    sobre_flush();
#else
    if (plat_fundo) plat_fundo();
#endif
    tspr_flush();
    fx_flush();
    ui_flush();
    for (i = 0; i < nsnaps; i++)
        if (snaps[i] == host_frame) {
            char path[256];
            FILE *f;
            snprintf(path, sizeof path, "%s/frame_%05d.ppm", outdir, host_frame);
            f = fopen(path, "wb");
            if (f) {
                fprintf(f, "P6\n%d %d\n255\n", W, H);
                fwrite(fb, 1, sizeof fb, f);
                fclose(f);
            }
        }
    host_frame++;
    if (nsnaps && nodraw >= 0 && !getenv("NODRAW")) {        /* so desenha os quadros que vao ser gravados */
        nodraw = 1;
        for (i = 0; i < nsnaps; i++) if (snaps[i] == host_frame) nodraw = 0;
    }
}

/* ---------- texturas (igual ao GS: modula a cor do vertice e neblina por vertice) ---------- */
static unsigned char hfog[3] = { 160, 170, 180 };   /* (declarada antes, para as arvores de longe) */

int plat_tex_init(void) { return 1; }
static const TexImage *tex_outfit, *tex_npc;
static TexImage tex_ceu;             /* TX_CLOUDS: a imagem e a paleta trocam durante o jogo */
int plat_ceu_folha(const unsigned char *idx, int linhas)
{
    if (!tex_ceu.w) tex_ceu = tex_images[TX_CLOUDS];
    if (tex_ceu.idx == idx) return 0;
    tex_ceu.idx = idx; tex_ceu.h = linhas > 128 ? 256 : 128;
    return 1;
}
void plat_ceu_paleta(const unsigned int *pal) { if (!tex_ceu.w) tex_ceu = tex_images[TX_CLOUDS]; tex_ceu.pal = pal; }
static TexImage npc_lv[4];           /* niveis da roupa de morador (256, 128, 64, 32) */
void plat_tex_set(int tex, const void *image) { if (tex == TX_OUTFIT) tex_outfit = (const TexImage *)image; }
#ifdef VU1_EMU
#define plat_outfit_npc roupa_npc      /* chega pelo VIF1, no meio da cena (emu_imagem) */
#define plat_carta_tex carta_npc
#endif
void plat_outfit_npc(const void *image, int far_)
{
    const TexImage *t = (const TexImage *)image;
    int k;
    (void)far_;
    if (tex_npc == t) return;
    tex_npc = t;
    for (k = 0; k < 4; k++) {
        npc_lv[k] = *t;
        npc_lv[k].w = npc_lv[k].h = 256 >> k;
        if (k) npc_lv[k].idx = t->mip[k - 1];
    }
}
void plat_carta_tex(const void *image) { tex_npc = (const TexImage *)image; npc_lv[0] = *tex_npc; }
#ifdef VU1_EMU
#undef plat_outfit_npc
#undef plat_carta_tex
void emu_imagem(int op, const void *p, int a) { if (op == 1) roupa_npc(p, a); else if (op == 2) carta_npc(p); }
#endif
/* nivel do mipmap pela distancia, como o GS (LOD = log2(z) + log2(densidade / foco)), para as roupas de morador */
static const TexImage *npc_level(int tex, float q)
{
    int cab = tex >= TX_HEAD, far_ = tex == TX_NPCFAR || tex == TX_HEADFAR || tex == TX_HAIRFAR;
    int k = (int)floorf(log2f(0.25f / (q > 1e-6f ? q : 1e-6f) * (TX_IS_HAIR(tex) ? 408.0f : cab ? 487.0f : 150.0f) / 457.0f / ((float)W / 640.0f)) + 0.5f);
    if (k < far_) k = far_;
    return &npc_lv[k > 3 ? 3 : k];
}
static const TexImage *tex_get(int tex) { return tex == TX_OUTFIT ? tex_outfit : tex >= TX_NPC && tex <= TX_CARTA ? &npc_lv[0] : &tex_images[tex]; }
int plat_tex_ok(void) { return 1; }
unsigned long long plat_tex0(int tex) { return (tex > 0 && tex < TX_COUNT && (tex != TX_OUTFIT || tex_outfit)) ? (
#ifdef VU1_EMU
    0x4500ull + (unsigned)tex
#else
    1ull
#endif
    ) : 0ull; }
int plat_tex_queue(int tex) { return plat_tex0(tex) != 0; }
void plat_set_fog(unsigned char r, unsigned char g, unsigned char b) { hfog[0] = r; hfog[1] = g; hfog[2] = b; }

static float tex_sample(const TexImage *t, float u, float v, float out[3])
{
    /* bilinear com repeticao, como o filtro do GS */
    float fu = u * t->w - 0.5f, fv = v * t->h - 0.5f;
    int x0 = (int)floorf(fu), y0 = (int)floorf(fv), k;
    float ax = fu - x0, ay = fv - y0;
    int xa = x0 & (t->w - 1), xb = (x0 + 1) & (t->w - 1), ya = y0 & (t->h - 1), yb = (y0 + 1) & (t->h - 1);
    unsigned p00 = t->pal[t->idx[ya * t->w + xa]], p10 = t->pal[t->idx[ya * t->w + xb]];
    unsigned p01 = t->pal[t->idx[yb * t->w + xa]], p11 = t->pal[t->idx[yb * t->w + xb]];
    for (k = 0; k < 3; k++) {
        float c00 = (float)((p00 >> (8 * k)) & 255), c10 = (float)((p10 >> (8 * k)) & 255);
        float c01 = (float)((p01 >> (8 * k)) & 255), c11 = (float)((p11 >> (8 * k)) & 255);
        out[k] = (c00 + (c10 - c00) * ax) + ((c01 + (c11 - c01) * ax) - (c00 + (c10 - c00) * ax)) * ay;
    }
    {   /* alfa filtrado (so as texturas de folhagem tem alfa diferente de 0x80) */
        float a00 = (float)(p00 >> 24), a10 = (float)(p10 >> 24), a01 = (float)(p01 >> 24), a11 = (float)(p11 >> 24);
        return (a00 + (a10 - a00) * ax) + ((a01 + (a11 - a01) * ax) - (a00 + (a10 - a00) * ax)) * ay;
    }
}

/* mipmaps das texturas do cenario, como o GS: o nivel sai da distancia (q) e dos texels por metro da textura */
float host_dens;
static const TexImage *niveis_de(int tex, float lim[3])
{
    static TexImage lv[TX_COUNT][4];
    const TexImage *t = &tex_images[tex];
    float d = host_dens > 0.0f ? host_dens : t->density, extra = d < 60.0f ? 0.25f : 0.0f;
    int k;
    if (d <= 0.0f || !t->mip[0] || !t->w) return 0;
    if (!lv[tex][0].w) for (k = 0; k < 4; k++) { lv[tex][k] = *t; lv[tex][k].w = t->w >> k; lv[tex][k].h = t->h >> k; if (k) lv[tex][k].idx = t->mip[k - 1]; }
    for (k = 0; k < 3; k++) lim[k] = 0.25f * d / (457.0f * (float)W / 640.0f * powf(2.0f, (float)k + 0.5f - extra));       /* abaixo deste q, nivel k + 1 */
    return lv[tex];
}

void plat_tri_tex(const SV *a, const SV *b, const SV *c, int tex)
{
    const TexImage *t, *lv = 0;
    float lim[3];
    float area;
    int minx, maxx, miny, maxy, x, y, fios = TX_IS_HAIR(tex);
    if (tex <= 0 || tex >= TX_COUNT) { plat_tri(a, b, c); return; }
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    host_tris++;
    if (nodraw) return;
    t = tex_get(tex);
    if (tex >= TX_NPC && tex <= TX_HAIRFAR) t = npc_level(tex, (a->q + b->q + c->q) / 3.0f);
    if (!t || !t->w) { plat_tri(a, b, c); return; }
    if (tex < TX_OUTFIT) lv = niveis_de(tex, lim);
    area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
    if (area == 0.0f) return;
    minx = (int)fminf(a->x, fminf(b->x, c->x)); maxx = (int)fmaxf(a->x, fmaxf(b->x, c->x)) + 1;
    miny = (int)fminf(a->y, fminf(b->y, c->y)); maxy = (int)fmaxf(a->y, fmaxf(b->y, c->y)) + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > W) maxx = W;
    if (maxy > H) maxy = H;
    for (y = miny; y < maxy; y++)
        for (x = minx; x < maxx; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = edge(b->x, b->y, c->x, c->y, px, py) / area;
            float w1 = edge(c->x, c->y, a->x, a->y, px, py) / area;
            float w2 = 1.0f - w0 - w1;
            float q, iq, u, v, f, tc[3], col[3], al;
            int k;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            q = w0 * a->q + w1 * b->q + w2 * c->q;
            if (q < zb[y][x]) continue;
            iq = 1.0f / (q > 1e-6f ? q : 1e-6f);
            u = (w0 * a->u * a->q + w1 * b->u * b->q + w2 * c->u * c->q) * iq;
            v = (w0 * a->v * a->q + w1 * b->v * b->q + w2 * c->v * c->q) * iq;
            f = (w0 * a->f + w1 * b->f + w2 * c->f) / 255.0f;
            if (lv) t = &lv[q < lim[2] ? 3 : q < lim[1] ? 2 : q < lim[0]];
            al = tex_sample(t, u, v, tc);
            if (fios) { if (al < 1.0f) continue; if (al >= 80.0f) zb[y][x] = q; al = al > 128.0f ? 1.0f : al / 128.0f; }      /* cabelo: plat_hair_state */
            else { if (al < 16.0f) continue; zb[y][x] = q; al = 1.0f; }     /* teste de alfa do GS (recorte) */
            col[0] = (w0 * a->r + w1 * b->r + w2 * c->r) * tc[0] / 128.0f;
            col[1] = (w0 * a->g + w1 * b->g + w2 * c->g) * tc[1] / 128.0f;
            col[2] = (w0 * a->b + w1 * b->b + w2 * c->b) * tc[2] / 128.0f;
            for (k = 0; k < 3; k++) {
                float o = col[k] > 255.0f ? 255.0f : col[k];
                o = o * f + hfog[k] * (1.0f - f);
                if (al < 1.0f) o = (float)fb[y][x][k] + (o - (float)fb[y][x][k]) * al;
                fb[y][x][k] = (unsigned char)(o > 255.0f ? 255.0f : o);
            }
        }
}
#ifndef VU1_EMU
void plat_hair_state(int on) { (void)on; }
#endif

float plat_queue_ms(void) { return 0.0f; }

/* sombra: escurece o que ja esta desenhado (testa a profundidade, nao grava) */
#ifdef VU1_EMU
static void sombra_tri(const SV *a, const SV *b, const SV *c, unsigned char alpha);
static void reflexo_tri(const SV *a, const SV *b, const SV *c, int tex);
static struct { SV v[3]; int k, reflexo; } sobre[4000]; static int nsobre;
static void sobre_poe(const SV *a, const SV *b, const SV *c, int k, int reflexo)
{
    if (nsobre == 4000) return;
    sobre[nsobre].v[0] = *a; sobre[nsobre].v[1] = *b; sobre[nsobre].v[2] = *c; sobre[nsobre].k = k; sobre[nsobre++].reflexo = reflexo;
}
void plat_shadow_tri(const SV *a, const SV *b, const SV *c, unsigned char alpha) { sobre_poe(a, b, c, alpha, 0); }
void plat_refl_tri(const SV *a, const SV *b, const SV *c, int tex) { sobre_poe(a, b, c, tex, 1); }
static void sobre_flush(void)
{
    int i, r;
    for (r = 1; r >= 0; r--)
        for (i = 0; i < nsobre; i++) if (sobre[i].reflexo == r) {
            const SV *v = sobre[i].v;
            if (r) reflexo_tri(v, v + 1, v + 2, sobre[i].k); else sombra_tri(v, v + 1, v + 2, (unsigned char)sobre[i].k);
        }
    nsobre = 0;
}
#define plat_shadow_tri static sombra_tri
#define plat_refl_tri static reflexo_tri
#endif
void plat_shadow_tri(const SV *a, const SV *b, const SV *c, unsigned char alpha)
{
    const TexImage *t = &tex_images[TX_FX];
    float area;
    int minx, maxx, miny, maxy, x, y;
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    if (nodraw) return;
    area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
    if (area == 0.0f) return;
    minx = (int)fminf(a->x, fminf(b->x, c->x)); maxx = (int)fmaxf(a->x, fmaxf(b->x, c->x)) + 1;
    miny = (int)fminf(a->y, fminf(b->y, c->y)); maxy = (int)fmaxf(a->y, fmaxf(b->y, c->y)) + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > W) maxx = W;
    if (maxy > H) maxy = H;
    for (y = miny; y < maxy; y++)
        for (x = minx; x < maxx; x++) {
            float px = x + 0.5f, py = y + 0.5f, w0, w1, w2, q, iq, u, v, tc[3], al;
            int k;
            w0 = edge(b->x, b->y, c->x, c->y, px, py) / area;
            w1 = edge(c->x, c->y, a->x, a->y, px, py) / area;
            w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            q = w0 * a->q + w1 * b->q + w2 * c->q;
            if (q < zb[y][x]) continue;
            iq = 1.0f / (q > 1e-6f ? q : 1e-6f);
            u = (w0 * a->u * a->q + w1 * b->u * b->q + w2 * c->u * c->q) * iq;
            v = (w0 * a->v * a->q + w1 * b->v * b->q + w2 * c->v * c->q) * iq;
            if (u < 0.0f) u = 0.0f;
            if (u > 0.999f) u = 0.999f;
            if (v < 0.0f) v = 0.0f;
            if (v > 0.999f) v = 0.999f;
            al = tex_sample(t, u, v, tc) * (float)alpha / (128.0f * 128.0f);
            for (k = 0; k < 3; k++) fb[y][x][k] = (unsigned char)((float)fb[y][x][k] * (1.0f - al));
        }
}

/* reflexo na agua: mistura com o fundo (opacidade = alfa da textura * r / 128) */
static void tri_tex_blend(const SV *a, const SV *b, const SV *c, int tex)
{
    const TexImage *t;
    float area;
    int minx, maxx, miny, maxy, x, y;
    if (tex < 0 || tex >= TX_COUNT) return;
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    if (nodraw) return;
    t = tex == TX_CLOUDS ? &tex_ceu : tex ? &tex_images[tex] : 0;
    area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
    if (area == 0.0f) return;
    minx = (int)fminf(a->x, fminf(b->x, c->x)); maxx = (int)fmaxf(a->x, fmaxf(b->x, c->x)) + 1;
    miny = (int)fminf(a->y, fminf(b->y, c->y)); maxy = (int)fmaxf(a->y, fmaxf(b->y, c->y)) + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > W) maxx = W;
    if (maxy > H) maxy = H;
    for (y = miny; y < maxy; y++)
        for (x = minx; x < maxx; x++) {
            float px = x + 0.5f, py = y + 0.5f, w0, w1, w2, q, iq, u, v, tc[3], al, cr, cg, cb2;
            w0 = edge(b->x, b->y, c->x, c->y, px, py) / area;
            w1 = edge(c->x, c->y, a->x, a->y, px, py) / area;
            w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            q = w0 * a->q + w1 * b->q + w2 * c->q;
            if (q < zb[y][x]) continue;
            iq = 1.0f / (q > 1e-6f ? q : 1e-6f);
            u = (w0 * a->u * a->q + w1 * b->u * b->q + w2 * c->u * c->q) * iq;
            v = (w0 * a->v * a->q + w1 * b->v * b->q + w2 * c->v * c->q) * iq;
            al = (t ? tex_sample(t, u, v, tc) / 128.0f : 1.0f) * (w0 * a->r + w1 * b->r + w2 * c->r) / 128.0f;
            if (al > 1.0f) al = 1.0f;
            cr = (w0 * a->g + w1 * b->g + w2 * c->g); cg = cr;
            cb2 = (w0 * a->b + w1 * b->b + w2 * c->b);
            if (t) {
                float kr = cr / 128.0f, kb = cb2 / 128.0f;
                cr = fminf(tc[0] * kr, 255.0f); cg = fminf(tc[1] * kr, 255.0f); cb2 = fminf(tc[2] * kb, 255.0f);
            }
            fb[y][x][0] = (unsigned char)(fb[y][x][0] * (1 - al) + cr * al);
            fb[y][x][1] = (unsigned char)(fb[y][x][1] * (1 - al) + cg * al);
            fb[y][x][2] = (unsigned char)(fb[y][x][2] * (1 - al) + cb2 * al);
        }
}

/* no PC a ordem de desenho ja e a das chamadas (a "VU" desenha na hora) */
void plat_refl_tri(const SV *a, const SV *b, const SV *c, int tex) { tri_tex_blend(a, b, c, tex); }

/* nuvens: tiras com a folha TX_CLOUDS (a paleta e a de nuvem_pal, que o jogo refaz), misturadas ao fundo, com neblina, sem olhar a profundidade */
void plat_ceu_tira(const CeuV *v, int n)
{
    int i, x, y;
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    if (nodraw) return;
    for (i = 0; i + 2 < n; i++) {
        const CeuV *a = &v[i], *b = &v[i + 1], *c = &v[i + 2];
        float area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
        int minx = (int)fmaxf(fminf(a->x, fminf(b->x, c->x)), 0.0f), maxx = (int)fminf(fmaxf(a->x, fmaxf(b->x, c->x)) + 1.0f, (float)W);
        int miny = (int)fmaxf(fminf(a->y, fminf(b->y, c->y)), 0.0f), maxy = (int)fminf(fmaxf(a->y, fmaxf(b->y, c->y)) + 1.0f, (float)H);
        if (area == 0.0f) continue;
        for (y = miny; y < maxy; y++)
            for (x = minx; x < maxx; x++) {
                float px = x + 0.5f, py = y + 0.5f, w0 = edge(b->x, b->y, c->x, c->y, px, py) / area, w1 = edge(c->x, c->y, a->x, a->y, px, py) / area, w2 = 1.0f - w0 - w1, q, al, f, tc[3];
                int k;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                if ((i & 1) ? (w0 == 0 || w1 == 0 || w2 == 0) : 0) continue;
                q = w0 * a->q + w1 * b->q + w2 * c->q;
                al = tex_sample(&tex_ceu, (w0 * a->u * a->q + w1 * b->u * b->q + w2 * c->u * c->q) / q, (w0 * a->v * a->q + w1 * b->v * b->q + w2 * c->v * c->q) / q, tc);
                al *= (w0 * a->a + w1 * b->a + w2 * c->a) / (128.0f * 128.0f);
                f = (w0 * a->f + w1 * b->f + w2 * c->f) / 255.0f;
                for (k = 0; k < 3; k++) { float o = tc[k] * f + hfog[k] * (1.0f - f); fb[y][x][k] = (unsigned char)(fb[y][x][k] * (1.0f - al) + o * al); }
            }
    }
}

/* diagnostico de travamento (so no PS2) */
volatile int plat_where;
const char *volatile plat_where_game = "";
void plat_watchdog_start(void) {}
void plat_watchdog_hold(int on) { (void)on; }
/* jogo salvo no PC: um arquivo (SAVEFILE escolhe qual) */
static const char *save_path(void) { return getenv("SAVEFILE") ? getenv("SAVEFILE") : "lendas_save.bin"; }
int plat_save_init(void) { return 1; }
int plat_save_write(const void *data, int size)
{
    FILE *f = fopen(save_path(), "wb");
    int n;
    if (!f) return 0;
    n = (int)fwrite(data, 1, (size_t)size, f);
    fclose(f);
    return n == size;
}
int plat_save_read(void *data, int size)
{
    FILE *f = fopen(save_path(), "rb");
    int n;
    if (!f) return 0;
    n = (int)fread(data, 1, (size_t)size, f);
    fclose(f);
    return n;
}
const char *plat_save_error(void) { return "NENHUM JOGO SALVO"; }
int plat_gpu_resets;
void plat_gpu_reset(void) { plat_gpu_resets++; }
