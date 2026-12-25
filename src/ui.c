/* Lendas do Norte - desenho 2D do HUD e dos menus (ver ui.h) */
#include <math.h>
#include <string.h>
#include "ui.h"
#include "platform.h"

const Cor UC_TINTA = { 236, 233, 225, 255 }, UC_OURO = { 235, 203, 133, 255 }, UC_OURO2 = { 235, 192, 101, 255 }, UC_BREU = { 9, 12, 16, 148 };
const Cor UC_BRANCO = { 255, 255, 255, 255 }, UC_VERDE = { 169, 212, 138, 255 }, UC_FALTA = { 224, 140, 124, 255 };
const Cor UC_VIDA = { 181, 57, 46, 255 }, UC_VIGOR = { 95, 148, 64, 255 }, UC_MAGIA = { 69, 116, 188, 255 }, UC_CHEFE = { 174, 48, 39, 255 };

float ui_alfa = 1.0f;
static float odx, ody;

void ui_modo(float alfa, float dx, float dy) { ui_alfa = alfa < 0.0f ? 0.0f : alfa > 1.0f ? 1.0f : alfa; odx = dx; ody = dy; }

Cor cor(int r, int g, int b, int a) { Cor c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a; return c; }
Cor cor_a(Cor c, float k) { float a = (float)c.a * k; c.a = (unsigned char)(a < 0.0f ? 0.0f : a > 255.0f ? 255.0f : a); return c; }
Cor cor_mix(Cor a, Cor b, float k)
{
    a.r = (unsigned char)((float)a.r + ((float)b.r - (float)a.r) * k); a.g = (unsigned char)((float)a.g + ((float)b.g - (float)a.g) * k);
    a.b = (unsigned char)((float)a.b + ((float)b.b - (float)a.b) * k); a.a = (unsigned char)((float)a.a + ((float)b.a - (float)a.a) * k);
    return a;
}

/* pontos de 1280x896 -> pixels da tela; opacidade 0..255 -> 0..128 do GS */
static float esc(void) { return (float)plat_width() * (1.0f / 1280.0f); }
static UiV vert(float x, float y, float u, float v, Cor c)
{
    UiV q;
    float e = esc();
    q.x = (x + odx) * e; q.y = (y + ody) * e; q.u = u; q.v = v;
    q.r = c.r; q.g = c.g; q.b = c.b; q.a = (unsigned char)((float)c.a * ui_alfa * (128.0f / 255.0f) + 0.5f);
    return q;
}

static void quad(int cam, UiV a, UiV b, UiV c, UiV d)
{
    UiV v[4];
    if (!(a.a | b.a | c.a | d.a)) return;
    v[0] = a; v[1] = b; v[2] = c; v[3] = d;
    plat_ui_quad(cam, v);
}

static void rect(int cam, float x, float y, float w, float h, float u0, float v0, float u1, float v1, Cor c)
{
    UiV a = vert(x, y, u0, v0, c), b = vert(x + w, y + h, u1, v1, c);
    if (a.a && w > 0.0f && h > 0.0f) plat_ui_rect(cam, &a, &b);
}

/* ---------- formas ---------- */
void ui_ret(float x, float y, float w, float h, Cor c) { rect(UI_FORMA, x, y, w, h, 0, 0, 0, 0, c); }
void ui_topo(float x, float y, float w, float h, Cor c) { rect(UI_TOPO, x, y, w, h, 0, 0, 0, 0, c); }
void ui_grad(float x, float y, float w, float h, Cor se, Cor sd, Cor ie, Cor id)
{
    quad(UI_FORMA, vert(x, y, 0, 0, se), vert(x + w, y, 0, 0, sd), vert(x, y + h, 0, 0, ie), vert(x + w, y + h, 0, 0, id));
}
void ui_faixa(float x, float y, float w, float h, Cor c, float ini, float fim)
{
    Cor z = cor_a(c, 0.0f);
    if (ini > 0.0f) ui_grad(x, y, w * ini, h, z, c, z, c);
    if (fim > ini) ui_ret(x + w * ini, y, w * (fim - ini), h, c);
    if (fim < 1.0f) ui_grad(x + w * fim, y, w * (1.0f - fim), h, c, z, c, z);
}

/* poligono convexo: o miolo encolhido meio ponto e uma borda de um ponto e meio que some */
void ui_poli(const float (*p)[2], int n, Cor c)
{
    float in[12][2], out[12][2], area = 0.0f;
    int i;
    Cor z = cor_a(c, 0.0f);
    if (n < 3 || n > 12) return;
    for (i = 0; i < n; i++) { const float *a = p[i], *b = p[(i + 1) % n]; area += a[0] * b[1] - b[0] * a[1]; }
    for (i = 0; i < n; i++) {
        const float *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n];
        float s = area > 0.0f ? 1.0f : -1.0f, x0 = b[0] - a[0], y0 = b[1] - a[1], x1 = d[0] - b[0], y1 = d[1] - b[1], nx, ny, k, l;
        l = 1.0f / (sqrtf(x0 * x0 + y0 * y0) + 1e-6f); x0 *= l; y0 *= l;
        l = 1.0f / (sqrtf(x1 * x1 + y1 * y1) + 1e-6f); x1 *= l; y1 *= l;
        nx = (y0 + y1) * s; ny = -(x0 + x1) * s;                 /* para fora */
        k = nx * nx + ny * ny; k = k > 0.35f ? 2.0f / k : 2.0f / 0.35f;      /* comprimento da bissetriz */
        in[i][0] = b[0] - nx * k * 0.5f; in[i][1] = b[1] - ny * k * 0.5f;
        out[i][0] = b[0] + nx * k * 0.8f; out[i][1] = b[1] + ny * k * 0.8f;
    }
    for (i = 1; i + 1 < n; i += 2) {
        int j = i + 2 < n ? i + 2 : i + 1;
        quad(UI_FORMA, vert(in[0][0], in[0][1], 0, 0, c), vert(in[i][0], in[i][1], 0, 0, c), vert(in[j][0], in[j][1], 0, 0, c), vert(in[i + 1][0], in[i + 1][1], 0, 0, c));
    }
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        quad(UI_FORMA, vert(in[i][0], in[i][1], 0, 0, c), vert(in[j][0], in[j][1], 0, 0, c), vert(out[i][0], out[i][1], 0, 0, z), vert(out[j][0], out[j][1], 0, 0, z));
    }
}

/* ---------- mascaras ---------- */
static const UiMasc *mm(int id) { return &ui_masc[id]; }

void ui_masc_q(int id, float x, float y, float w, float h, Cor c, int espelho)
{
    const UiMasc *m = mm(id);
    float u0 = (float)m->u, v0 = (float)m->v, u1 = u0 + (float)m->w, v1 = v0 + (float)m->h, t;
    if (espelho & 1) { t = u0; u0 = u1; u1 = t; }
    if (espelho & 2) { t = v0; v0 = v1; v1 = t; }
    if (!espelho) { rect(UI_MASC, x, y, w, h, u0, v0, u1, v1, c); return; }
    quad(UI_MASC, vert(x, y, u0, v0, c), vert(x + w, y, u1, v0, c), vert(x, y + h, u0, v1, c), vert(x + w, y + h, u1, v1, c));
}

/* o traco tem 2 pontos de espessura no meio de 6 linhas do atlas */
void ui_traco(float x0, float y0, float x1, float y1, float esp, Cor c)
{
    const UiMasc *m = mm(UM_LINHA);
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy), k = esp * 1.5f, u = (float)m->u + 2.0f, v0 = (float)m->v, v1 = v0 + 6.0f, nx, ny;
    if (l < 0.01f) return;
    nx = -dy / l * k; ny = dx / l * k;
    quad(UI_MASC, vert(x0 - nx, y0 - ny, u, v0, c), vert(x1 - nx, y1 - ny, u + 4.0f, v0, c), vert(x0 + nx, y0 + ny, u, v1, c), vert(x1 + nx, y1 + ny, u + 4.0f, v1, c));
}
static void fio(float x, float y, float w, float h, Cor a, Cor b)
{
    const UiMasc *m = mm(UM_LINHA);
    float u = (float)m->u + 2.0f, v0 = (float)m->v, v1 = v0 + 6.0f;
    if (h <= 0.0f) quad(UI_MASC, vert(x, y - 3.0f, u, v0, a), vert(x + w, y - 3.0f, u + 4.0f, v0, b), vert(x, y + 3.0f, u, v1, a), vert(x + w, y + 3.0f, u + 4.0f, v1, b));
    else quad(UI_MASC, vert(x - 3.0f, y, u, v0, a), vert(x + 3.0f, y, u, v1, a), vert(x - 3.0f, y + h, u + 4.0f, v0, b), vert(x + 3.0f, y + h, u + 4.0f, v1, b));
}
/* fios: o meio cai entre duas linhas da tela do PS2 (y par), senao o entrelacado da TV faz piscar */
void ui_linha(float x, float y, float w, Cor a, Cor b) { fio(x, floorf(y * 0.5f + 0.5f) * 2.0f, w, 0.0f, a, b); }
void ui_linha_v(float x, float y, float h, Cor a, Cor b) { fio(x, y, 0.0f, h, a, b); }

void ui_losango(float x, float y, float r, Cor c)
{
    float k = r * (14.0f / 12.0f);
    ui_masc_q(UM_LOSANGO, x - k, y - k, 2.0f * k, 2.0f * k, c, 0);
}

/* figura guardada so num quarto (o de baixo a direita), com o centro no ponto (2, 2) do atlas ((1, 1) na sombra). r = meia largura desenhada */
void ui_quatro(int id, float x, float y, float r, Cor c)
{
    const UiMasc *m = mm(id);
    float o = id == UM_SOMBRA ? 1.0f : 2.0f, u0 = (float)m->u + o, v0 = (float)m->v + o, u1 = (float)(m->u + m->w), v1 = (float)(m->v + m->h);
    int i;
    for (i = 0; i < 4; i++) {
        float sx = (i & 1) ? -r : r, sy = (i & 2) ? -r : r;
        quad(UI_MASC, vert(x, y, u0, v0, c), vert(x + sx, y, u1, v0, c), vert(x, y + sy, u0, v1, c), vert(x + sx, y + sy, u1, v1, c));
    }
}

/* anel de raio r cheio ate k, do alto para a direita: cada quarto inteiro ou cortado no angulo */
void ui_arco(float x, float y, float r, float k, Cor c)
{
    const UiMasc *m = mm(UM_ANEL_G);
    float R = r * (58.0f / 52.0f), u0 = (float)m->u + 2.0f, v0 = (float)m->v + 2.0f, L = 58.0f;
    int i;
    k = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
    for (i = 0; i < 4; i++) {
        /* no quarto i o angulo t (0..1) vai de um eixo ao outro; (a, b) = direcoes na tela do comeco e do fim dele */
        static const signed char D[4][4] = { { 0, -1, 1, 0 }, { 1, 0, 0, 1 }, { 0, 1, -1, 0 }, { -1, 0, 0, -1 } };
        float t = k * 4.0f - (float)i, p[4][2], ca, sa;
        int j;
        UiV v[4];
        if (t <= 0.0f) break;
        if (t > 1.0f) t = 1.0f;
        ca = cosf(t * 1.5707963f); sa = sinf(t * 1.5707963f);
        /* centro, comeco, canto (se passou de 45 graus) e fim, em coordenadas (comeco, fim) do quarto */
        p[0][0] = 0; p[0][1] = 0; p[1][0] = 1; p[1][1] = 0;
        if (t <= 0.5f) { p[2][0] = p[3][0] = 1; p[2][1] = p[3][1] = sa / ca; }
        else { p[3][0] = 1; p[3][1] = 1; p[2][0] = ca / sa; p[2][1] = 1; }
        for (j = 0; j < 4; j++) {
            float a = p[j][0], b = p[j][1];
            v[j] = vert(x + (D[i][0] * a + D[i][2] * b) * R, y + (D[i][1] * a + D[i][3] * b) * R, u0 + a * L, v0 + b * L, c);
        }
        quad(UI_MASC, v[0], v[1], v[2], v[3]);
    }
}

/* barra: moldura clara de 2 pontos, fundo escuro e o enchimento com brilho em cima e sombra embaixo */
static void hexa(float x, float y, float w, float h, float p, Cor c)
{
    float q[6][2];
    q[0][0] = x; q[0][1] = y; q[1][0] = x + p; q[1][1] = y - h * 0.5f; q[2][0] = x + w - p; q[2][1] = y - h * 0.5f;
    q[3][0] = x + w; q[3][1] = y; q[4][0] = x + w - p; q[4][1] = y + h * 0.5f; q[5][0] = x + p; q[5][1] = y + h * 0.5f;
    ui_poli((const float (*)[2])q, 6, c);
}
static void enche(float x0, float y, float f, float h, Cor lt, Cor mi, Cor dk)
{
    float p = h * 0.5f + 0.5f, m, y0 = y - h * 0.5f, y1 = y + h * 0.5f, ym = y - h * 0.02f;
    if (f < 1.0f) return;
    if (p > f * 0.5f) p = f * 0.5f;
    m = f - 2.0f * p;
    ui_grad(x0 + p, y0, m, ym - y0, lt, lt, mi, mi); ui_grad(x0 + p, ym, m, y1 - ym, mi, mi, dk, dk);
    /* pontas */
    quad(UI_FORMA, vert(x0 + p, y0, 0, 0, lt), vert(x0, y, 0, 0, mi), vert(x0 + p, ym, 0, 0, mi), vert(x0 + p, ym, 0, 0, mi));
    quad(UI_FORMA, vert(x0 + p, ym, 0, 0, mi), vert(x0, y, 0, 0, mi), vert(x0 + p, y1, 0, 0, dk), vert(x0 + p, y1, 0, 0, dk));
    quad(UI_FORMA, vert(x0 + p + m, y0, 0, 0, lt), vert(x0 + f, y, 0, 0, mi), vert(x0 + p + m, ym, 0, 0, mi), vert(x0 + p + m, ym, 0, 0, mi));
    quad(UI_FORMA, vert(x0 + p + m, ym, 0, 0, mi), vert(x0 + f, y, 0, 0, mi), vert(x0 + p + m, y1, 0, 0, dk), vert(x0 + p + m, y1, 0, 0, dk));
}
void ui_barra(float x, float y, float w, float h, float v, float fant, Cor c)
{
    float H = h + 8.0f;
    v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    hexa(x, y, w, H, H * 0.5f, cor(236, 233, 225, 168));
    hexa(x + 2.0f, y, w - 4.0f, H - 4.0f, H * 0.5f - 1.0f, cor(11, 14, 18, 255));
    if (fant > v) { Cor g = cor_mix(c, cor(236, 226, 205, 255), 0.62f); g.a = c.a; enche(x + 5.0f, y, (w - 10.0f) * (fant > 1.0f ? 1.0f : fant), h, g, g, g); }
    {
        Cor lt = cor_mix(c, UC_BRANCO, 0.42f), mi = cor_mix(c, UC_BRANCO, 0.03f), dk = cor_mix(c, cor(0, 0, 0, 255), 0.34f);
        lt.a = mi.a = dk.a = c.a;
        enche(x + 5.0f, y, (w - 10.0f) * v, h, lt, mi, dk);
    }
}

void ui_leque(float x, float y, float rx, float ry, float a0, float a1, Cor c)
{
    Cor z = cor_a(c, 0.0f), m = cor_a(c, 0.42f);
    int i, n = 6;
    for (i = 0; i < n; i++) {
        float t0 = (a0 + (a1 - a0) * (float)i / (float)n) * 0.0174533f, t1 = (a0 + (a1 - a0) * (float)(i + 1) / (float)n) * 0.0174533f;
        float c0 = cosf(t0) * rx, s0 = sinf(t0) * ry, c1 = cosf(t1) * rx, s1 = sinf(t1) * ry;
        quad(UI_FORMA, vert(x, y, 0, 0, c), vert(x + c0 * 0.5f, y + s0 * 0.5f, 0, 0, m), vert(x + c1 * 0.5f, y + s1 * 0.5f, 0, 0, m), vert(x + c1 * 0.5f, y + s1 * 0.5f, 0, 0, m));
        quad(UI_FORMA, vert(x + c0 * 0.5f, y + s0 * 0.5f, 0, 0, m), vert(x + c0, y + s0, 0, 0, z), vert(x + c1 * 0.5f, y + s1 * 0.5f, 0, 0, m), vert(x + c1, y + s1, 0, 0, z));
    }
}

void ui_fio(float x, float y, float w, Cor c, float ini, float fim)
{
    Cor z = cor_a(c, 0.0f);
    if (ini > 0.0f) ui_linha(x, y, w * ini, z, c);
    if (fim > ini) ui_linha(x + w * ini, y, w * (fim - ini), c, c);
    if (fim < 1.0f) ui_linha(x + w * fim, y, w * (1.0f - fim), c, z);
}

void ui_icone_q(int id, float x, float y, float lado, float alfa, int cinza)
{
    const UiMasc *m = &ui_icone[id];
    float h = lado * 0.5f;
    rect(cinza ? UI_CINZA : UI_ICONE, x - h, y - h, lado, lado, (float)m->u, (float)m->v, (float)(m->u + m->w), (float)(m->v + m->h), cor(128, 128, 128, (int)(alfa * 255.0f)));
}

/* ---------- textos ---------- */
/* proximo caractere UTF-8 -> codigo da fonte (Latin-1; 128 a 132 para os sinais fora dele) */
static const char *prox(const char *s, int *cod)
{
    unsigned c = (unsigned char)*s++, cp;
    int n = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : 3;
    cp = n == 0 ? c : n == 1 ? c & 0x1F : n == 2 ? c & 0x0F : c & 7;
    while (n-- > 0 && (*s & 0xC0) == 0x80) cp = (cp << 6) | ((unsigned char)*s++ & 0x3F);
    switch (cp) {
    case 0x2039: cp = 128; break;
    case 0x203A: cp = 129; break;
    case 0x2013: cp = 130; break;
    case 0x2014: cp = 131; break;
    case 0x2022: cp = 132; break;
    default: if (cp > 255) cp = '?'; break;
    }
    *cod = (int)cp;
    return s;
}

static const UiFonte *fonte(float corpo) { return &ui_fonte[corpo < 25.6f ? UF_P : corpo < 32.5f ? UF_M : UF_G]; }
static const UiLetra *letra(const UiFonte **f, int cod)
{
    int i = (*f)->ind[cod];
    if (!i && cod != ' ' && *f == &ui_fonte[UF_G]) { *f = &ui_fonte[UF_M]; i = (*f)->ind[cod]; }      /* a fonte grande so tem maiusculas e numeros */
    return &(*f)->l[i];
}
static float par(const UiFonte *f, int a, int b)
{
    int k = a << 8 | b, lo = 0, hi = f->npar - 1;
    while (lo <= hi) {
        int m = (lo + hi) >> 1, v = f->par[m].par;
        if (v == k) return (float)f->par[m].v * (1.0f / 16.0f);
        if (v < k) lo = m + 1; else hi = m - 1;
    }
    return 0.0f;
}

float ui_largura(float corpo, const char *s, float esp)
{
    const UiFonte *f0 = fonte(corpo);
    float w = 0.0f;
    int ant = 0, cod;
    while (*s && *s != '\n') {
        const UiFonte *f = f0;
        const UiLetra *l;
        s = prox(s, &cod);
        l = letra(&f, cod);
        if (ant) w += par(f, ant, cod) * corpo / f->corpo;
        w += (float)l->adv * (1.0f / 16.0f) * corpo / f->corpo + esp * corpo;
        ant = cod;
    }
    return w > 0.0f ? w - esp * corpo : 0.0f;
}

float ui_texto(float x, float y, float corpo, const char *s, Cor c, int alinh, float esp)
{
    const UiFonte *f0 = fonte(corpo);
    float w = alinh ? ui_largura(corpo, s, esp) : 0.0f, px, base = floorf(y + 0.3475f * corpo + 0.5f);
    int ant = 0, cod;
    px = x - (alinh == 1 ? w * 0.5f : alinh == 2 ? w : 0.0f);
    x = px;
    while (*s && *s != '\n') {
        const UiFonte *f = f0;
        const UiLetra *l;
        float k, gx;
        s = prox(s, &cod);
        l = letra(&f, cod);
        k = corpo / f->corpo;
        if (ant) px += par(f, ant, cod) * k;
        gx = floorf(px + 0.5f);
        if (l->w) rect(UI_LETRA, gx + (float)l->ox * k, base + (float)l->oy * k, (float)l->w * k, (float)l->h * k,
                       (float)l->u, (float)l->v, (float)(l->u + l->w), (float)(l->v + l->h), c);
        px += (float)l->adv * (1.0f / 16.0f) * k + esp * corpo;
        ant = cod;
    }
    return px - x - esp * corpo;
}

int ui_paragrafo(float x, float y, float larg, float corpo, float linha, const char *s, Cor c, float esp, int ate)
{
    char buf[128];
    int n = 0;
    while (*s) {
        int len = 0, corte = -1, i;
        /* junta palavras ate passar da largura (ou ate um \n) */
        for (i = 0; ; i++) {
            if (s[i] == ' ' || s[i] == '\n' || s[i] == 0 || i >= 126) {
                memcpy(buf, s, (size_t)i); buf[i] = 0;
                if (corte > 0 && ui_largura(corpo, buf, esp) > larg) break;
                corte = i;
                if (s[i] != ' ') break;
            }
        }
        len = corte;
        memcpy(buf, s, (size_t)len); buf[len] = 0;
        if (ate >= 0) {
            int k = ate < len ? ate : len;
            while (k > 0 && k < len && (buf[k] & 0xC0) == 0x80) k--;
            buf[k] = 0;
            ate = ate > len ? ate - len : 0;
        }
        if (c.a) ui_texto(x, y + (float)n * linha, corpo, buf, c, 0, esp);
        n++;
        s += len;
        if (*s == ' ' || *s == '\n') s++;
    }
    return n;
}

/* ---------- botoes ---------- */
static void pilula(float x, float y, float w, Cor c, Cor t)
{
    int j;
    for (j = 0; j < 2; j++) {
        const UiMasc *m = mm(j ? UM_PILULA_T : UM_PILULA);
        Cor k = j ? t : c;
        float u = (float)m->u, v = (float)m->v, h = 30.0f;
        y = floorf(y);
        rect(UI_MASC, x - 2.0f, y - 15.0f, 12.0f, h, u, v, u + 12.0f, v + 30.0f, k);
        rect(UI_MASC, x + 10.0f, y - 15.0f, w - 20.0f, h, u + 13.0f, v, u + 17.0f, v + 30.0f, k);
        rect(UI_MASC, x + w - 10.0f, y - 15.0f, 12.0f, h, u + 18.0f, v, u + 30.0f, v + 30.0f, k);
    }
}

float ui_botao(const char *nome, float x, float y)
{
    static const Cor cores[4] = { { 134, 174, 230, 255 }, { 224, 114, 108, 255 }, { 108, 196, 156, 255 }, { 214, 146, 192, 255 } };
    static const char *const ids = "XOTQ";
    static const unsigned char ms[4] = { UM_B_X, UM_B_O, UM_B_T, UM_B_Q };
    const char *p = nome[1] ? 0 : strchr(ids, nome[0]);
    Cor fundo = cor(23, 25, 29, 255);
    y = floorf(y + 0.5f);
    if (p && *p) {
        int k = (int)(p - ids);
        ui_masc_q(UM_DISCO, x - 1.0f, y - 16.0f, 32.0f, 32.0f, fundo, 0);
        ui_masc_q(UM_ANEL, x - 1.0f, y - 16.0f, 32.0f, 32.0f, cor(255, 255, 255, 66), 0);
        ui_masc_q(ms[k], x + 4.0f, y - 11.0f + (k == 2 ? 1.0f : 0.0f), 22.0f, 22.0f, cores[k], 0);
        return 30.0f;
    }
    if (nome[0] == 'D' && !nome[1]) {
        ui_masc_q(UM_CRUZ, x - 1.0f, y - 16.0f, 32.0f, 32.0f, fundo, 0);
        ui_masc_q(UM_CRUZ_T, x - 1.0f, y - 16.0f, 32.0f, 32.0f, cor(207, 210, 214, 200), 0);
        return 30.0f;
    }
    {
        float w = ui_largura(18.0f, nome, 0.02f) + 20.0f;
        pilula(x, y, w, fundo, cor(255, 255, 255, 150));
        ui_texto(x + w * 0.5f, y, 18.0f, nome, cor(242, 242, 238, 255), 1, 0.02f);
        return w;
    }
}

#define AJ_CORPO 22.0f
#define AJ_ESP   0.05f
static float ajuda1(float x, float y, const char *bt, const char *txt, int desenha)
{
    float x0 = x;
    char um[12];
    while (*bt) {
        int n = 0;
        while (*bt && *bt != ' ' && n < 11) um[n++] = *bt++;
        um[n] = 0;
        while (*bt == ' ') bt++;
        if (um[0] == '+') { if (desenha) ui_texto(x + 1.0f, y, AJ_CORPO, "+", cor_a(UC_TINTA, 0.7f), 0, 0.0f); x += ui_largura(AJ_CORPO, "+", 0.0f) + 8.0f; }
        else x += (desenha ? ui_botao(um, x, y) : um[1] ? ui_largura(18.0f, um, 0.02f) + 20.0f : 30.0f) + 7.0f;
    }
    x += 2.0f;
    if (desenha) ui_texto(x, y, AJ_CORPO, txt, UC_TINTA, 0, AJ_ESP);
    return x + ui_largura(AJ_CORPO, txt, AJ_ESP) - x0;
}
float ui_ajuda(float x, float y, int dir, const char *const *pares)
{
    float x0, w = 0.0f;
    int i;
    for (i = 0; pares[i]; i += 2) w += ajuda1(0.0f, 0.0f, pares[i], pares[i + 1], 0) + (pares[i + 2] ? 30.0f : 0.0f);
    if (dir) x -= w;
    x0 = x;
    for (i = 0; pares[i]; i += 2) x += ajuda1(x, y, pares[i], pares[i + 1], 1) + 30.0f;
    (void)x0;
    return w;
}
