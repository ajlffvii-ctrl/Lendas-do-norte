/* Lendas do Norte - pipeline 3D por software no EE (transformacao, recorte, luz, neblina) */
#include <string.h>
#include "render.h"
#include "tex.h"
#include "platform.h"
#include "vu1.h"

static V3 cam_pos, cam_r, cam_u, cam_f;
static float CX, CY, FX, FY, GX, GY;
static float tanx, tany;
static Col fog_col, sky_top_col;
/* noite: as cores do mundo vao para night_col na proporcao night_amt (a VU1 faz o mesmo com a "tinta") */
static float night_r, night_g, night_b, night_amt;
static int emis_draw;    /* desenhando algo que brilha (brasa, fogo): a noite nao escurece */
void r_set_night(Col tint, float amt)
{
    night_r = tint.r; night_g = tint.g; night_b = tint.b; night_amt = amt;
    vu1_set_ambient_tint(tint.r, tint.g, tint.b, amt);
}
float r_night_amount(void) { return night_amt; }
#ifdef HOST_BUILD
void r_night_get(float q[4]) { q[0] = night_r; q[1] = night_g; q[2] = night_b; q[3] = night_amt; }
#endif

/* ---------- luz das fogueiras ----------
   Cada luz: x, y, z, raio, r, g, b (cor ja multiplicada pela intensidade, em 0..255). O chao recebe a luz por
   vertice (world.c); personagens e objetos inteiros recebem uma luz so, no meio deles (r_firelight_begin) */
#define R_MAXL 14
static float lights[R_MAXL][7];
static int nlights, nfires, fl_on;
static float fl_save[4];

void r_set_lights(const float (*l)[7], int n, int nfire)
{
    int i, k;
    nlights = n > R_MAXL ? R_MAXL : n;
    nfires = nfire < nlights ? nfire : nlights;
    for (i = 0; i < nlights; i++) for (k = 0; k < 7; k++) lights[i][k] = l[i][k];
}
int r_light_count(void) { return nfires; }
const float *r_light(int i) { return lights[i]; }

/* soma das luzes num ponto; com normal, meia-Lambert (o lado de tras fica escuro) */
void r_light_point(V3 p, const V3 *n, float out[3])
{
    int i;
    out[0] = out[1] = out[2] = 0.0f;
    for (i = 0; i < nfires; i++) {
        const float *L = lights[i];
        float ex = L[0] - p.x, ey = L[1] - p.y, ez = L[2] - p.z, d2 = ex * ex + ey * ey + ez * ez, d, w;
        if (d2 >= L[3] * L[3]) continue;
        d = sqrtf(d2);
        w = 1.0f - d / L[3];
        w *= w;
        if (n && d > 1e-4f) w *= 0.5f + 0.5f * (n->x * ex + n->y * ey + n->z * ez) / d;
        out[0] += w * L[4]; out[1] += w * L[5]; out[2] += w * L[6];
    }
}

/* personagem ou objeto em c (raio rad) perto de fogo: menos noite e um tom quente ate r_firelight_end */
int r_firelight_begin(V3 c, float rad)
{
    int i;
    float f = 0.0f, k;
    if (fl_on || night_amt <= 0.0f || !nlights) return 0;
    for (i = 0; i < nlights; i++) {
        const float *L = lights[i];
        float d = sqrtf((L[0] - c.x) * (L[0] - c.x) + (L[1] - c.y) * (L[1] - c.y) + (L[2] - c.z) * (L[2] - c.z));
        d -= rad * 0.35f;
        if (d < 0.0f) d = 0.0f;
        if (d >= L[3]) continue;
        k = 1.0f - d / L[3];
        f += k * k * L[4] / 280.0f;
    }
    if (f < 0.02f) return 0;
    if (f > 1.0f) f = 1.0f;
    fl_save[0] = night_r; fl_save[1] = night_g; fl_save[2] = night_b; fl_save[3] = night_amt;
    night_r += (230.0f - night_r) * f;
    night_g += (140.0f - night_g) * f;
    night_b += (64.0f - night_b) * f;
    night_amt *= 1.0f - 0.62f * f;
    vu1_set_ambient_tint(night_r, night_g, night_b, night_amt);
    vu1_static_dirty();
    fl_on = 1;
    return 1;
}

void r_firelight_end(void)
{
    if (!fl_on) return;
    night_r = fl_save[0]; night_g = fl_save[1]; night_b = fl_save[2]; night_amt = fl_save[3];
    vu1_set_ambient_tint(night_r, night_g, night_b, night_amt);
    vu1_static_dirty();
    fl_on = 0;
}
static float cam_pitch;
static V3 sun_dir;

/* ---------- captura ---------- */
/* o que os objetos assados usam de verdade: ~1000 vertices e ~1100 triangulos (eram 24000/30000: 1,7 MB parados) */
#define CAP_V 6000
#define CAP_T 6000
static int capturing;
static float cap_pos[CAP_V][3];
static int cap_tri[CAP_T][3];
static unsigned char cap_col[CAP_T][9];
static unsigned char cap_tex[CAP_T];
static float cap_uv[CAP_T][6];
static int cur_tex;
static float cur_tscale = 1.0f, tf_yaw;
static V3 tf_org;
static int cap_nv, cap_nt, cap_v0, cap_t0;
static VV cap_vv[4096];
/* modelos articulados (lobo) na VU1: 1 = montando (cada primitiva vira um osso), 2 = so as matrizes */
static int art_mode, art_n, art_cur;
static M34 art_m[R_ART_MAXB];
static unsigned char cap_bone[CAP_T];

static int art_hook(const M34 *m)
{
    if (!art_mode) return 0;
    if (art_n >= R_ART_MAXB) return art_mode == 2;
    art_m[art_n] = *m;
    art_cur = art_n++;
    return art_mode == 2;
}
int r_art_active(void) { return art_mode != 0; }

int r_tri_count;

/* luz do proximo r_begin presa a camera (menus com o heroi): para a direita, para cima e para a frente da tela */
static V3 sun_tela;
static int sun_da_tela;
void r_menu_sun(float dir, float cima, float frente)
{
    sun_tela = v3(dir, cima, frente);
    sun_da_tela = 1;
}

static int fog_zona;             /* trecho da curva da neblina que esta na VU1 */
static int fog_reta;             /* neblina do mapa (r_lente) */

void r_begin(const Camera *cam, Col sky_top, Col fog)
{
    float W = (float)plat_width(), H = (float)plat_height();
    float cy = cosf(cam->yaw), sy = sinf(cam->yaw);
    float cp = cosf(cam->pitch), sp = sinf(cam->pitch);

    cam_pos = cam->pos;
    cam_pitch = cam->pitch;
    cam_f = v3(sy * cp, -sp, cy * cp);
    cam_r = v3(-cy, 0.0f, sy);
    cam_u = v3(sy * sp, cp, cy * sp);

    CX = W * 0.5f;
    CY = H * 0.5f;
    FX = CX / 0.7002f;                       /* FOV horizontal ~70 graus */
    FY = FX * (4.0f * H) / (3.0f * W);       /* tela 4:3 */
    GX = 900.0f / FX;                        /* banda de guarda */
    GY = 800.0f / FY;
    tanx = CX / FX * 1.08f;
    tany = CY / FY * 1.08f;

    fog_col = fog;
    sky_top_col = sky_top;
    plat_set_fog((unsigned char)clampf(fog.r, 0, 255), (unsigned char)clampf(fog.g, 0, 255),
                 (unsigned char)clampf(fog.b, 0, 255));
    sun_dir = v3(SOL_X, SOL_Y, SOL_Z);
    if (sun_da_tela) sun_dir = v3norm(v3sub(v3add(v3scale(cam_r, sun_tela.x), v3scale(cam_u, sun_tela.y)), v3scale(cam_f, sun_tela.z)));
    sun_da_tela = 0;
    fog_reta = 0;
    r_tri_count = 0;

    if (vu1_active()) {
        float V[12], fog3[3], lv[3];
        V3 l = r_sun_view();
        r_view_matrix(V);
        fog3[0] = fog.r; fog3[1] = fog.g; fog3[2] = fog.b;
        lv[0] = l.x; lv[1] = l.y; lv[2] = l.z;
        vu1_frame_begin();
        vu1_set_camera(V, FX, FY, CX, CY, R_NEAR, R_FOG_INI, R_FOG_INI + R_FOG_D, fog3, lv);
        vu1_set_cam_pos(cam_pos.x, cam_pos.y, cam_pos.z);
        fog_zona = -1;
        r_fog_at(0.0f);
    }
}

V3 r_cam_pos(void) { return cam_pos; }

Col r_fog_color(void) { return fog_col; }

V3 r_to_view(V3 p)
{
    if (capturing) return p;
    V3 d = v3sub(p, cam_pos);
    return v3(v3dot(d, cam_r), v3dot(d, cam_u), v3dot(d, cam_f));
}

float r_view_dist(V3 p) { return r_to_view(p).z; }

int r_project(V3 p, float *sx, float *sy)
{
    V3 v = r_to_view(p);
    if (v.z < R_NEAR) return 0;
    *sx = CX + FX * v.x / v.z;
    *sy = CY - FY * v.y / v.z;
    return 1;
}

/* particula: centro na tela, q da profundidade, meio lado em pixels e neblina (0 perto .. 1 longe) */
int r_sprite(V3 p, float size, float *sx, float *sy, float *q, float *half, float *fog)
{
    V3 v = r_to_view(p);
    float iz;
    if (v.z < R_NEAR + size * 0.5f) return 0;
    iz = 1.0f / v.z;
    *sx = CX + FX * v.x * iz;
    *sy = CY - FY * v.y * iz;
    *q = R_NEAR * iz;
    *half = FX * size * iz;
    *fog = r_fog_factor(v.z);
    return *sx + *half > -64.0f && *sx - *half < CX * 2.0f + 64.0f && *sy + *half > -64.0f && *sy - *half < CY * 2.0f + 64.0f;
}

/* retangulo de pe virado para a camera (impostor): centro na tela, meias medidas em pixels pelo
   tamanho em metros, q da profundidade e neblina */
int r_billboard(V3 p, float half_w, float half_h, float *sx, float *sy, float *hw, float *hh, float *q, float *fog)
{
    V3 v = r_to_view(p);
    float iz;
    if (v.z < R_NEAR + 1.0f) return 0;
    iz = 1.0f / v.z;
    *sx = CX + FX * v.x * iz;
    *sy = CY - FY * v.y * iz;
    *hw = FX * half_w * iz;
    *hh = FY * half_h * iz;
    *q = R_NEAR * iz;
    *fog = r_fog_factor(v.z);
    return 1;
}

/* esfera ja no espaco da camera */
int r_view_sphere_visible(float x, float y, float z, float radius)
{
    if (z + radius < R_NEAR) return 0;
    if (z - radius > R_DRAW_FAR) return 0;
    if (fabsf(x) - radius * 1.5f > z * tanx) return 0;
    if (fabsf(y) - radius * 1.5f > z * tany) return 0;
    return 1;
}

int r_sphere_visible(V3 c, float radius)
{
    V3 v = r_to_view(c);
    return r_view_sphere_visible(v.x, v.y, v.z, radius);
}

/* mapa (carta.h): depois de r_begin, outro foco (em pontos da tela) e a neblina numa reta so, a + b * z. Valem ate o proximo r_begin */
static float fog_ra, fog_rb;
void r_lente(float fx, float fy, float a, float b)
{
    FX = fx; FY = fy;
    GX = 900.0f / FX; GY = 800.0f / FY;
    tanx = CX / FX * 1.08f; tany = CY / FY * 1.08f;
    fog_reta = 1; fog_ra = a; fog_rb = b;
    if (vu1_active()) {
        static const float lv[3] = { 0.0f, 1.0f, 0.0f };
        float V[12], fog3[3];
        r_view_matrix(V);
        fog3[0] = fog_col.r; fog3[1] = fog_col.g; fog3[2] = fog_col.b;
        vu1_set_camera(V, FX, FY, CX, CY, R_NEAR, R_FOG_INI, R_FOG_INI + R_FOG_D, fog3, lv);
        vu1_set_fog(a, b);
    }
}

float r_fog_factor(float z)
{
    if (fog_reta) { z = fog_ra + fog_rb * z; return z < 0.0f ? 0.0f : z > 1.0f ? 1.0f : z; }
    float x = (z - R_FOG_INI) * (1.0f / R_FOG_D);
    if (x <= 0.0f) return 0.0f;
    return 1.0f - 1.0f / (1.0f + x * (1.0f + x * (0.48f + x * 0.235f)));          /* quase 1 - exp(-x), sem a conta cara */
}

void r_fog_at(float z)
{
    static const float lim[] = { 0.0f, 90.0f, 170.0f, 330.0f, 640.0f, 1200.0f, 2200.0f, 4200.0f };
    int k = 0;
    if (fog_reta) return;
    while (k < 6 && z > lim[k + 1]) k++;
    if (k == fog_zona) return;
    fog_zona = k;
    {   float f0 = r_fog_factor(lim[k]), b = (r_fog_factor(lim[k + 1]) - f0) / (lim[k + 1] - lim[k]);
        vu1_set_fog(f0 - b * lim[k], b); }
}

int r_sphere_in_view(V3 c, float radius)
{
    V3 v = r_to_view(c);
    if (v.z + radius < R_NEAR) return 0;
    if (fabsf(v.x) > (v.z > 0.0f ? v.z : 0.0f) * tanx + radius * 1.25f) return 0;
    return fabsf(v.y) <= (v.z > 0.0f ? v.z : 0.0f) * tany + radius * 1.25f;
}

V3 r_sun_view(void) { return v3(v3dot(sun_dir, cam_r), v3dot(sun_dir, cam_u), v3dot(sun_dir, cam_f)); }

void r_view_matrix(float m[12])
{
    m[0] = cam_r.x; m[1] = cam_r.y; m[2] = cam_r.z;  m[3] = -v3dot(cam_pos, cam_r);
    m[4] = cam_u.x; m[5] = cam_u.y; m[6] = cam_u.z;  m[7] = -v3dot(cam_pos, cam_u);
    m[8] = cam_f.x; m[9] = cam_f.y; m[10] = cam_f.z; m[11] = -v3dot(cam_pos, cam_f);
}

Col r_apply_fog(Col c, float z)
{
    if (capturing) return c;
    float f = r_fog_factor(z);
    return colmix(c, fog_col, f);
}

V3 r_local(V3 o, float yaw, float lx, float ly, float lz)
{
    float c = cosf(yaw), s = sinf(yaw);
    return v3(o.x + lx * c + lz * s, o.y + ly, o.z - lx * s + lz * c);
}

/* ---------- recorte (Sutherland-Hodgman) ---------- */

static float plane_d(const VV *v, int p)
{
    switch (p) {
    case 0: return v->z - R_NEAR;
    case 1: return v->x + GX * v->z;
    case 2: return GX * v->z - v->x;
    case 3: return v->y + GY * v->z;
    default: return GY * v->z - v->y;
    }
}

int r_vu_inside(const VV *v)
{
    /* os mesmos limites do microprograma (GUARD em vu1.c), com uma folga: a face na divisa e desenhada pelos dois */
    float g = 1580.0f * v->z;
    return v->z > R_NEAR * 1.04f && fabsf(v->x) * FX < g && fabsf(v->y) * FY < g;
}

/* n vertices com so x, y, z (espaco da camera): oc recebe os planos da tela que cada um viola, e fora[i] = 1 se a VU1 nao pode desenhar
   (r_vu_inside). Devolve quantos estao fora, ou -1 se todos ficam do lado de la de um mesmo plano (nada aparece) */
int r_lote_fora(VV *v, int n, unsigned char *fora)
{
    float gx = 1580.0f / FX, gy = 1580.0f / FY;
    int i, nf = 0, todos = ~0;
    for (i = 0; i < n; i++) {
        float x = v[i].x, y = v[i].y, z = v[i].z, ax = fabsf(x), ay = fabsf(y), tx = tanx * z, ty = tany * z;
        int oc = z < R_NEAR;
        if (ax > tx) { if (x > tx) oc |= 2; if (-x > tx) oc |= 4; }
        if (ay > ty) { if (y > ty) oc |= 8; if (-y > ty) oc |= 16; }
        v[i].oc = oc; todos &= oc;
        fora[i] = !(z > R_NEAR * 1.04f && ax < gx * z && ay < gy * z);
        nf += fora[i];
    }
    return todos ? -1 : nf;
}

void r_vv_prep(VV *v)
{
    int oc = 0;
    if (v->z < R_NEAR) oc |= 1;
    if (v->x + GX * v->z < 0.0f) oc |= 2;
    if (GX * v->z - v->x < 0.0f) oc |= 4;
    if (v->y + GY * v->z < 0.0f) oc |= 8;
    if (GY * v->z - v->y < 0.0f) oc |= 16;
    v->oc = oc;
    if (!oc) {
        float iz = 1.0f / v->z;
        v->sx = CX + FX * v->x * iz;
        v->sy = CY - FY * v->y * iz;
        v->sq = R_NEAR * iz;
        if (v->sq > 1.0f) v->sq = 1.0f;
    }
}

static int cap_vertex(const VV *v)
{
    int i;
    for (i = cap_v0; i < cap_nv; i++)
        if (fabsf(cap_pos[i][0] - v->x) < 1e-4f && fabsf(cap_pos[i][1] - v->y) < 1e-4f &&
            fabsf(cap_pos[i][2] - v->z) < 1e-4f) return i;
    if (cap_nv >= CAP_V) return -1;
    cap_pos[cap_nv][0] = v->x; cap_pos[cap_nv][1] = v->y; cap_pos[cap_nv][2] = v->z;
    return cap_nv++;
}

void r_tex(int tex, float tiles_per_m) { cur_tex = tex; cur_tscale = tiles_per_m; }
static int alt_tex;
static float alt_tscale = 1.0f;
void r_tex_alt(int tex, float tiles_per_m) { alt_tex = tex; alt_tscale = tiles_per_m; }
void r_tex_frame(V3 origin, float yaw) { tf_org = origin; tf_yaw = yaw; }

/* coordenadas de textura por projecao no plano dominante da face (no referencial do objeto) */
static void tri_uv(const VV *a, const VV *b, const VV *c, float uv[6])
{
    const VV *v[3];
    float cy = cosf(tf_yaw), sy = sinf(tf_yaw), lx[3], ly[3], lz[3];
    V3 n = v3cross(v3(b->x - a->x, b->y - a->y, b->z - a->z), v3(c->x - a->x, c->y - a->y, c->z - a->z));
    float nx = n.x * cy - n.z * sy, nz = n.x * sy + n.z * cy, ny = n.y;   /* inverso de r_local */
    int k;
    v[0] = a; v[1] = b; v[2] = c;
    for (k = 0; k < 3; k++) {
        float dx = v[k]->x - tf_org.x, dz = v[k]->z - tf_org.z;
        lx[k] = dx * cy - dz * sy;
        lz[k] = dx * sy + dz * cy;
        ly[k] = v[k]->y - tf_org.y;
    }
    nx = fabsf(nx); ny = fabsf(ny); nz = fabsf(nz);
    for (k = 0; k < 3; k++) {
        float u, w;
        if (ny >= nx && ny >= nz) { u = lx[k]; w = lz[k]; }
        else if (nx >= nz) { u = lz[k]; w = -ly[k]; }
        else { u = lx[k]; w = -ly[k]; }
        uv[k * 2] = u * cur_tscale;
        uv[k * 2 + 1] = w * cur_tscale;
    }
}

static VV vv_lerp(const VV *a, const VV *b, float t)
{
    VV o;
    o.u = a->u + (b->u - a->u) * t;
    o.v = a->v + (b->v - a->v) * t;
    o.x = a->x + (b->x - a->x) * t;
    o.y = a->y + (b->y - a->y) * t;
    o.z = a->z + (b->z - a->z) * t;
    o.r = a->r + (b->r - a->r) * t;
    o.g = a->g + (b->g - a->g) * t;
    o.b = a->b + (b->b - a->b) * t;
    return o;
}

static unsigned char cb(float v)
{
    if (v < 0.0f) return 0;
    if (v > 255.0f) return 255;
    return (unsigned char)v;
}

static unsigned char fogf(float z)
{
    return (unsigned char)(255.0f * (1.0f - r_fog_factor(z)));
}

int r_shadow_alpha;   /* > 0: os triangulos viram sombra no chao (plat_shadow_tri) */
int r_blend;          /* 1: triangulos com textura misturados ao fundo (nuvens) */

/* cor do vertice com a noite por cima (menos nas nuvens, sombras e no que brilha) */
static void sv_color(const VV *v, SV *s)
{
    float r = v->r, g = v->g, b = v->b;
    if (night_amt > 0.0f && !emis_draw && !r_blend && !r_shadow_alpha) {
        r += (night_r - r) * night_amt;
        g += (night_g - g) * night_amt;
        b += (night_b - b) * night_amt;
    }
    s->r = cb(r); s->g = cb(g); s->b = cb(b);
}

static void project(const VV *v, SV *s)
{
    float iz = 1.0f / v->z;
    s->x = CX + FX * v->x * iz;
    s->y = CY - FY * v->y * iz;
    s->q = clampf(R_NEAR * iz, 0.0f, 1.0f);
    sv_color(v, s);
    s->u = v->u;
    s->v = v->v;
    s->f = fogf(v->z);
}

static void quick_sv(const VV *v, SV *s)
{
    s->x = v->sx; s->y = v->sy; s->q = v->sq;
    sv_color(v, s);
    s->u = v->u; s->v = v->v; s->f = fogf(v->z);
}

static int draw_tex;   /* textura do triangulo sendo desenhado (0 = sem) */

static void emit(const SV *a, const SV *b, const SV *c)
{
    if (r_blend == 2) { plat_refl_tri(a, b, c, draw_tex); return; }
    if (r_blend) { plat_tri_tex_blend(a, b, c, draw_tex); return; }
    if (r_shadow_alpha) { plat_shadow_tri(a, b, c, (unsigned char)r_shadow_alpha); return; }
    if (draw_tex) plat_tri_tex(a, b, c, draw_tex);
    else plat_tri(a, b, c);
}

void r_tri_view_tex(const VV *a, const VV *b, const VV *c, int tex)
{
    draw_tex = tex;
    r_tri_view(a, b, c);
    draw_tex = 0;
}

void r_tri_view(const VV *a, const VV *b, const VV *c)
{
    VV bufA[10], bufB[10];
    VV *in = bufA, *out = bufB, *tmp;
    int n = 3, p, i, need = 0;
    SV s0, s1, s2;
    V3 e1, e2, nrm;

    if (capturing) {
        int ia = cap_vertex(a), ib = cap_vertex(b), ic = cap_vertex(c);
        if (ia < 0 || ib < 0 || ic < 0 || cap_nt >= CAP_T) return;
        cap_tri[cap_nt][0] = ia; cap_tri[cap_nt][1] = ib; cap_tri[cap_nt][2] = ic;
        cap_col[cap_nt][0] = cb(a->r); cap_col[cap_nt][1] = cb(a->g); cap_col[cap_nt][2] = cb(a->b);
        cap_col[cap_nt][3] = cb(b->r); cap_col[cap_nt][4] = cb(b->g); cap_col[cap_nt][5] = cb(b->b);
        cap_col[cap_nt][6] = cb(c->r); cap_col[cap_nt][7] = cb(c->g); cap_col[cap_nt][8] = cb(c->b);
        cap_tex[cap_nt] = (unsigned char)cur_tex;
        cap_bone[cap_nt] = (unsigned char)art_cur;
        if (cur_tex) tri_uv(a, b, c, cap_uv[cap_nt]);
        cap_nt++;
        return;
    }

    /* fora do mesmo plano: descarta sem mais contas */
    if (a->oc & b->oc & c->oc) return;

    /* descarte de face traseira */
    e1 = v3(b->x - a->x, b->y - a->y, b->z - a->z);
    e2 = v3(c->x - a->x, c->y - a->y, c->z - a->z);
    nrm = v3cross(e1, e2);
    if (nrm.x * a->x + nrm.y * a->y + nrm.z * a->z <= 0.0f) return;

    /* tudo atras ou muito longe */
    if (a->z < R_NEAR && b->z < R_NEAR && c->z < R_NEAR) return;

    /* totalmente dentro: usa a projecao pronta */
    if (!(a->oc | b->oc | c->oc)) {
        quick_sv(a, &s0);
        quick_sv(b, &s1);
        quick_sv(c, &s2);
        emit(&s0, &s1, &s2);
        r_tri_count++;
        return;
    }

    in[0] = *a; in[1] = *b; in[2] = *c;

    for (p = 0; p < 5; p++) {
        int outside = 0;
        for (i = 0; i < 3; i++) if (plane_d(&in[i], p) < 0.0f) outside++;
        if (outside == 3) return;
        if (outside) need = 1;
    }

    if (need) {
        for (p = 0; p < 5 && n >= 3; p++) {
            int m = 0;
            for (i = 0; i < n; i++) {
                VV *cur = &in[i], *nxt = &in[(i + 1) % n];
                float dc = plane_d(cur, p), dn = plane_d(nxt, p);
                if (dc >= 0.0f) out[m++] = *cur;
                if ((dc >= 0.0f) != (dn >= 0.0f))
                    out[m++] = vv_lerp(cur, nxt, dc / (dc - dn));
            }
            n = m;
            tmp = in; in = out; out = tmp;
        }
        if (n < 3) return;
    }

    project(&in[0], &s0);
    for (i = 1; i + 1 < n; i++) {
        project(&in[i], &s1);
        project(&in[i + 1], &s2);
        emit(&s0, &s1, &s2);
        r_tri_count++;
    }
}

/* ---------- primitivas do mundo ---------- */

static Col light(Col base, V3 n, int flags)
{
    float d, k;
    if (flags & RF_EMISSIVE) return base;
    d = v3dot(n, sun_dir);
    if (d < 0.0f) d = 0.0f;
    k = 0.5f + 0.6f * d + (n.y > 0.0f ? n.y * 0.08f : 0.0f);
    return colscale(base, k);
}

static void r_tri_body(V3 a, V3 b, V3 c, Col color, int flags);
void r_tri(V3 a, V3 b, V3 c, Col color, int flags)
{
    emis_draw = flags & RF_EMISSIVE;
    r_tri_body(a, b, c, color, flags);
    emis_draw = 0;
}

static void r_tri_body(V3 a, V3 b, V3 c, Col color, int flags)
{
    VV va, vb, vc;
    V3 n = v3norm(v3cross(v3sub(b, a), v3sub(c, a)));
    Col lc = light(color, n, flags), f;
    V3 p;

    if (!capturing && cur_tex && plat_tex0(cur_tex)) {
        /* geometria dinamica com textura (agua): sem neblina na cor, o GS faz */
        float uv[6];
        va.x = a.x; va.y = a.y; va.z = a.z; vb.x = b.x; vb.y = b.y; vb.z = b.z; vc.x = c.x; vc.y = c.y; vc.z = c.z;
        tri_uv(&va, &vb, &vc, uv);
        p = r_to_view(a); va.x = p.x; va.y = p.y; va.z = p.z;
        p = r_to_view(b); vb.x = p.x; vb.y = p.y; vb.z = p.z;
        p = r_to_view(c); vc.x = p.x; vc.y = p.y; vc.z = p.z;
        va.r = vb.r = vc.r = lc.r; va.g = vb.g = vc.g = lc.g; va.b = vb.b = vc.b = lc.b;
        va.u = uv[0]; va.v = uv[1]; vb.u = uv[2]; vb.v = uv[3]; vc.u = uv[4]; vc.v = uv[5];
        r_vv_prep(&va); r_vv_prep(&vb); r_vv_prep(&vc);
        r_tri_view_tex(&va, &vb, &vc, cur_tex);
        return;
    }

    p = r_to_view(a); va.x = p.x; va.y = p.y; va.z = p.z;
    p = r_to_view(b); vb.x = p.x; vb.y = p.y; vb.z = p.z;
    p = r_to_view(c); vc.x = p.x; vc.y = p.y; vc.z = p.z;

    f = r_apply_fog(lc, va.z); va.r = f.r; va.g = f.g; va.b = f.b;
    f = r_apply_fog(lc, vb.z); vb.r = f.r; vb.g = f.g; vb.b = f.b;
    f = r_apply_fog(lc, vc.z); vc.r = f.r; vc.g = f.g; vc.b = f.b;
    if (!capturing) { r_vv_prep(&va); r_vv_prep(&vb); r_vv_prep(&vc); }
    r_tri_view(&va, &vb, &vc);
}

void r_quad(V3 a, V3 b, V3 c, V3 d, Col color, int flags)
{
    r_tri(a, b, c, color, flags);
    r_tri(a, c, d, color, flags);
}

void r_box(V3 base, float hx, float hz, float h, float yaw, Col color, int flags)
{
    V3 p[8];
    float c = cosf(yaw), s = sinf(yaw);
    static const float sx[4] = { -1, 1, 1, -1 }, sz[4] = { -1, -1, 1, 1 };
    int i;
    for (i = 0; i < 4; i++) {
        float lx = sx[i] * hx, lz = sz[i] * hz;
        float wx = base.x + lx * c + lz * s, wz = base.z - lx * s + lz * c;
        p[i] = v3(wx, base.y, wz);
        p[i + 4] = v3(wx, base.y + h, wz);
    }
    r_quad(p[4], p[7], p[6], p[5], color, flags);   /* topo */
    r_quad(p[3], p[2], p[6], p[7], color, flags);   /* +z */
    r_quad(p[1], p[0], p[4], p[5], color, flags);   /* -z */
    r_quad(p[2], p[1], p[5], p[6], color, flags);   /* +x */
    r_quad(p[0], p[3], p[7], p[4], color, flags);   /* -x */
    if (flags & 2) r_quad(p[0], p[1], p[2], p[3], color, flags); /* fundo opcional */
}

void r_cone(V3 base, float radius, float h, int sides, Col color, int flags)
{
    V3 ring[12], apex = v3(base.x, base.y + h, base.z);
    int i;
    if (sides > 12) sides = 12;
    for (i = 0; i < sides; i++) {
        float a = (float)i * 2.0f * PI_F / (float)sides;
        ring[i] = v3(base.x + radius * cosf(a), base.y, base.z + radius * sinf(a));
    }
    for (i = 0; i < sides; i++)
        r_tri(ring[(i + 1) % sides], ring[i], apex, color, flags);
}

void r_roof(V3 base, float hx, float hz, float h, float yaw, Col color)
{
    V3 A = r_local(base, yaw, -hx, 0, hz), B = r_local(base, yaw, hx, 0, hz);
    V3 C = r_local(base, yaw, hx, h, 0), D = r_local(base, yaw, -hx, h, 0);
    V3 A2 = r_local(base, yaw, hx, 0, -hz), B2 = r_local(base, yaw, -hx, 0, -hz);
    V3 Q = r_local(base, yaw, hx, 0, hz), P = r_local(base, yaw, hx, 0, -hz);
    V3 R = r_local(base, yaw, hx, h, 0);
    V3 P2 = r_local(base, yaw, -hx, 0, -hz), Q2 = r_local(base, yaw, -hx, 0, hz);
    V3 R2 = r_local(base, yaw, -hx, h, 0);
    Col gable = colscale(color, 1.25f);

    int t0 = cur_tex;
    float s0 = cur_tscale;
    r_quad(A, B, C, D, color, 0);
    r_quad(A2, B2, D, C, color, 0);
    if (alt_tex) r_tex(alt_tex, alt_tscale);
    r_tri(Q, P, R, gable, 0);
    r_tri(P2, Q2, R2, gable, 0);
    r_tex(t0, s0);
    /* lado de baixo do beiral (visto de baixo) */
    r_quad(D, C, B, A, colscale(color, 0.6f), RF_EMISSIVE);
    r_quad(C, D, B2, A2, colscale(color, 0.6f), RF_EMISSIVE);
}

void r_sky(void)
{
    float W = (float)plat_width(), H = (float)plat_height();
    float hy = CY - FY * tanf(cam_pitch);
    SV a, b, c, d;
    unsigned char tr = cb(sky_top_col.r), tg = cb(sky_top_col.g), tb = cb(sky_top_col.b);
    unsigned char fr = cb(fog_col.r), fg = cb(fog_col.g), fb = cb(fog_col.b);

    a.q = b.q = c.q = d.q = 0.0f;
    if (hy > 0.0f) {
        float top = hy - H * 0.9f;   /* topo do degrade acima da tela se olhar para baixo */
        a.x = 0; a.y = top; a.r = tr; a.g = tg; a.b = tb;
        b.x = W; b.y = top; b.r = tr; b.g = tg; b.b = tb;
        c.x = W; c.y = hy;  c.r = fr; c.g = fg; c.b = fb;
        d.x = 0; d.y = hy;  d.r = fr; d.g = fg; d.b = fb;
        plat_tri(&a, &b, &c);
        plat_tri(&a, &c, &d);
    }
    /* abaixo do horizonte nao desenha: a limpeza da tela ja e a cor da neblina (plat_begin),
       e esse quad de tela cheia era so overdraw por baixo do terreno e das casas */
}

/* paredes de horizonte (anel fechado de n pontos no chao com a altura do topo): cor da neblina, sem tinta
   da noite, sem limite de distancia. Os trechos todos perto da camera ficam de fora: ali o terreno de verdade
   ja aparece */
void r_skyline(const float (*pt)[3], int n, float near_skip)
{
    static VV top[512], bot[512];
    int i;
    if (n > 512) n = 512;
    for (i = 0; i < n; i++) {
        V3 a = r_to_view(v3(pt[i][0], pt[i][1], pt[i][2]));
        V3 b = r_to_view(v3(pt[i][0], -4.0f, pt[i][2]));
        top[i].x = a.x; top[i].y = a.y; top[i].z = a.z;
        bot[i].x = b.x; bot[i].y = b.y; bot[i].z = b.z;
        {   /* perto: cor exata da neblina (casa com o terreno cortado); a meia distancia,
               base azulada e topo claro (a silhueta das montanhas da borda); muito longe
               volta para a cor da neblina: com o perimetro a mais de 1 km, o contraste
               maximo virava uma faixa cinzenta fina no horizonte */
            float d = dist2d(cam_pos.x, cam_pos.z, pt[i][0], pt[i][2]);
            float k = clampf((d - 70.0f) / 180.0f, 0.0f, 1.0f) *
                      (1.0f - smooth(450.0f, 950.0f, d));
            float fr = fog_col.r, fg = fog_col.g, fb = fog_col.b;
            top[i].r = fr + (fminf(255.0f, fr * 1.15f + 14.0f) - fr) * k;
            top[i].g = fg + (fminf(255.0f, fg * 1.15f + 14.0f) - fg) * k;
            top[i].b = fb + (fminf(255.0f, fb * 1.15f + 18.0f) - fb) * k;
            bot[i].r = fr + (sky_top_col.r - fr) * 0.3f * k;
            bot[i].g = fg + (sky_top_col.g - fg) * 0.3f * k;
            bot[i].b = fb + (sky_top_col.b - fb) * 0.3f * k;
        }
        top[i].u = top[i].v = bot[i].u = bot[i].v = 0.0f;
        r_vv_prep(&top[i]);
        r_vv_prep(&bot[i]);
    }
    emis_draw = 1;
    for (i = 0; i < n; i++) {
        int j = i + 1 < n ? i + 1 : 0;
        float d0 = dist2d(cam_pos.x, cam_pos.z, pt[i][0], pt[i][2]);
        float d1 = dist2d(cam_pos.x, cam_pos.z, pt[j][0], pt[j][2]);
        if (d0 < near_skip && d1 < near_skip) continue;
        if (d0 > 900.0f && d1 > 900.0f) continue;   /* perimetro longe demais: so virava faixa no horizonte */
        r_tri_view(&bot[i], &top[j], &top[i]);
        r_tri_view(&bot[i], &bot[j], &top[j]);
    }
    emis_draw = 0;
}

/* ---------- matrizes ---------- */

void m_from(M34 *m, V3 pos, float yaw)
{
    float c = cosf(yaw), s = sinf(yaw);
    m->c[0][0] = c;  m->c[0][1] = 0; m->c[0][2] = -s;
    m->c[1][0] = 0;  m->c[1][1] = 1; m->c[1][2] = 0;
    m->c[2][0] = s;  m->c[2][1] = 0; m->c[2][2] = c;
    m->t = pos;
}

void m_tr(M34 *m, float x, float y, float z)
{
    m->t.x += m->c[0][0] * x + m->c[1][0] * y + m->c[2][0] * z;
    m->t.y += m->c[0][1] * x + m->c[1][1] * y + m->c[2][1] * z;
    m->t.z += m->c[0][2] * x + m->c[1][2] * y + m->c[2][2] * z;
}

static void rot_cols(M34 *m, int a, int b, float ang)
{
    /* nova a = c*a + s*b ; nova b = -s*a + c*b */
    float c = cosf(ang), s = sinf(ang);
    int k;
    for (k = 0; k < 3; k++) {
        float va = m->c[a][k], vb = m->c[b][k];
        m->c[a][k] = c * va + s * vb;
        m->c[b][k] = -s * va + c * vb;
    }
}

void m_rx(M34 *m, float a) { rot_cols(m, 1, 2, a); }
void m_ry(M34 *m, float a) { rot_cols(m, 2, 0, a); }
void m_rz(M34 *m, float a) { rot_cols(m, 0, 1, a); }

void m_sc(M34 *m, float s)
{
    int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) m->c[i][k] *= s;
}

V3 m_pt(const M34 *m, float x, float y, float z)
{
    return v3(m->t.x + m->c[0][0] * x + m->c[1][0] * y + m->c[2][0] * z,
              m->t.y + m->c[0][1] * x + m->c[1][1] * y + m->c[2][1] * z,
              m->t.z + m->c[0][2] * x + m->c[1][2] * y + m->c[2][2] * z);
}

static V3 m_dir(const M34 *m, float x, float y, float z)
{
    return v3norm(v3(m->c[0][0] * x + m->c[1][0] * y + m->c[2][0] * z,
                     m->c[0][1] * x + m->c[1][1] * y + m->c[2][1] * z,
                     m->c[0][2] * x + m->c[1][2] * y + m->c[2][2] * z));
}

/* ---------- primitivas articuladas ---------- */

void r_mtaper(const M34 *m, float y0, float y1, float bx, float bz, float tx, float tz, float toz,
              Col color, int flags)
{
    V3 p[8];
    static const float sx[4] = { -1, 1, 1, -1 }, sz[4] = { -1, -1, 1, 1 };
    int i;
    if (art_hook(m)) return;
    for (i = 0; i < 4; i++) {
        p[i] = m_pt(m, sx[i] * bx, y0, sz[i] * bz);
        p[i + 4] = m_pt(m, sx[i] * tx, y1, sz[i] * tz + toz);
    }
    if (y1 < y0) {   /* geometria invertida: troca base e topo para manter a orientacao */
        V3 t;
        for (i = 0; i < 4; i++) { t = p[i]; p[i] = p[i + 4]; p[i + 4] = t; }
    }
    r_quad(p[4], p[7], p[6], p[5], color, flags);
    r_quad(p[3], p[2], p[6], p[7], color, flags);
    r_quad(p[1], p[0], p[4], p[5], color, flags);
    r_quad(p[2], p[1], p[5], p[6], color, flags);
    r_quad(p[0], p[3], p[7], p[4], color, flags);
    if (flags & 2) r_quad(p[0], p[1], p[2], p[3], color, flags);
}

void r_mbox(const M34 *m, float x0, float y0, float z0, float x1, float y1, float z1, Col color, int flags)
{
    M34 t = *m;
    m_tr(&t, (x0 + x1) * 0.5f, 0, (z0 + z1) * 0.5f);
    r_mtaper(&t, y0, y1, (x1 - x0) * 0.5f, (z1 - z0) * 0.5f, (x1 - x0) * 0.5f, (z1 - z0) * 0.5f, 0, color, flags);
}

static void make_vv(VV *v, V3 p, V3 n, Col base, int flags)
{
    V3 q = r_to_view(p);
    Col c = r_apply_fog(light(base, n, flags), q.z);
    v->x = q.x; v->y = q.y; v->z = q.z;
    v->r = c.r; v->g = c.g; v->b = c.b;
    if (!capturing) r_vv_prep(v);
}

static void r_mcyl_body(const M34 *m, float y0, float y1, float r0, float r1, int sides, Col color, int flags);
void r_mcyl(const M34 *m, float y0, float y1, float r0, float r1, int sides, Col color, int flags)
{
    emis_draw = flags & RF_EMISSIVE;
    r_mcyl_body(m, y0, y1, r0, r1, sides, color, flags);
    emis_draw = 0;
}

static void r_mcyl_body(const M34 *m, float y0, float y1, float r0, float r1, int sides, Col color, int flags)
{
    VV bv[12], tv[12], cv;
    V3 bp[12], tp[12];
    float k = (r0 - r1) / (y1 - y0);
    int i;
    if (art_hook(m)) return;
    if (sides > 12) sides = 12;
    for (i = 0; i < sides; i++) {
        float a = (float)i * 2.0f * PI_F / (float)sides, ca = cosf(a), sa = sinf(a);
        V3 n = m_dir(m, ca, k, sa);
        bp[i] = m_pt(m, r0 * ca, y0, r0 * sa);
        tp[i] = m_pt(m, r1 * ca, y1, r1 * sa);
        make_vv(&bv[i], bp[i], n, color, flags);
        make_vv(&tv[i], tp[i], n, color, flags);
    }
    for (i = 0; i < sides; i++) {
        int j = (i + 1) % sides;
        r_tri_view(&bv[j], &bv[i], &tv[i]);
        r_tri_view(&bv[j], &tv[i], &tv[j]);
    }
    if (r1 > 0.004f) {
        make_vv(&cv, m_pt(m, 0, y1, 0), m_dir(m, 0, 1, 0), color, flags);
        for (i = 0; i < sides; i++) {
            make_vv(&tv[i], tp[i], m_dir(m, 0, 1, 0), color, flags);
        }
        for (i = 0; i < sides; i++) r_tri_view(&cv, &tv[(i + 1) % sides], &tv[i]);
    }
    if (flags & 2) {
        make_vv(&cv, m_pt(m, 0, y0, 0), m_dir(m, 0, -1, 0), color, flags);
        for (i = 0; i < sides; i++) make_vv(&bv[i], bp[i], m_dir(m, 0, -1, 0), color, flags);
        for (i = 0; i < sides; i++) r_tri_view(&cv, &bv[i], &bv[(i + 1) % sides]);
    }
}

static void r_mcone_body(const M34 *m, float y0, float h, float r, int sides, Col color, int flags);
void r_mcone(const M34 *m, float y0, float h, float r, int sides, Col color, int flags)
{
    emis_draw = flags & RF_EMISSIVE;
    r_mcone_body(m, y0, h, r, sides, color, flags);
    emis_draw = 0;
}

static void r_mcone_body(const M34 *m, float y0, float h, float r, int sides, Col color, int flags)
{
    V3 ring[12], apex;
    int i;
    if (art_hook(m)) return;
    apex = m_pt(m, 0, y0 + h, 0);
    if (sides > 12) sides = 12;
    for (i = 0; i < sides; i++) {
        float a = (float)i * 2.0f * PI_F / (float)sides;
        ring[i] = m_pt(m, r * cosf(a), y0, r * sinf(a));
    }
    for (i = 0; i < sides; i++) r_tri(ring[(i + 1) % sides], ring[i], apex, color, flags);
}

/* ---------- geometria capturada ---------- */

void r_capture_begin(void)
{
    sun_dir = v3(SOL_X, SOL_Y, SOL_Z);
    capturing = 1;
    cap_v0 = cap_nv;
    cap_t0 = cap_nt;
}

void r_capture_end(int *vstart, int *vcount, int *tstart, int *tcount)
{
    capturing = 0;
    *vstart = cap_v0; *vcount = cap_nv - cap_v0;
    *tstart = cap_t0; *tcount = cap_nt - cap_t0;
}

void r_draw_captured(int vstart, int vcount, int tstart, int tcount)
{
    float fogk[4096];
    int i;
    if (vcount > 4096) return;
    for (i = 0; i < vcount; i++) {
        const float *p = cap_pos[vstart + i];
        VV *v = &cap_vv[i];
        float dx = p[0] - cam_pos.x, dy = p[1] - cam_pos.y, dz = p[2] - cam_pos.z;
        v->x = dx * cam_r.x + dy * cam_r.y + dz * cam_r.z;
        v->y = dx * cam_u.x + dy * cam_u.y + dz * cam_u.z;
        v->z = dx * cam_f.x + dy * cam_f.y + dz * cam_f.z;
        r_vv_prep(v);
        fogk[i] = r_fog_factor(v->z);
    }
    for (i = 0; i < tcount; i++) {
        const int *t = cap_tri[tstart + i];
        const unsigned char *c = cap_col[tstart + i];
        VV a = cap_vv[t[0] - vstart], b = cap_vv[t[1] - vstart], d = cap_vv[t[2] - vstart];
        float f;
        int tx = cap_tex[tstart + i];
        if (a.oc & b.oc & d.oc) continue;
        if (tx && plat_tex0(tx)) {   /* com textura: a neblina vem do GS */
            const float *uv = cap_uv[tstart + i];
            a.r = c[0]; a.g = c[1]; a.b = c[2]; a.u = uv[0]; a.v = uv[1];
            b.r = c[3]; b.g = c[4]; b.b = c[5]; b.u = uv[2]; b.v = uv[3];
            d.r = c[6]; d.g = c[7]; d.b = c[8]; d.u = uv[4]; d.v = uv[5];
            r_tri_view_tex(&a, &b, &d, tx);
            continue;
        }
        f = fogk[t[0] - vstart];
        a.r = c[0] + (fog_col.r - c[0]) * f; a.g = c[1] + (fog_col.g - c[1]) * f; a.b = c[2] + (fog_col.b - c[2]) * f;
        f = fogk[t[1] - vstart];
        b.r = c[3] + (fog_col.r - c[3]) * f; b.g = c[4] + (fog_col.g - c[4]) * f; b.b = c[5] + (fog_col.b - c[5]) * f;
        f = fogk[t[2] - vstart];
        d.r = c[6] + (fog_col.r - c[6]) * f; d.g = c[7] + (fog_col.g - c[7]) * f; d.b = c[8] + (fog_col.b - c[8]) * f;
        r_tri_view(&a, &b, &d);
    }
}

int r_captured_to_vu(int vstart, int vcount, int tstart, int tcount)
{
    int i, k;
    (void)vstart; (void)vcount;
    if (!vu1_skin_ready() || tcount <= 0) return -1;
    if (!vu1_mesh_begin(tcount * 3)) return -1;
    for (i = 0; i < tcount; i++)
        for (k = 0; k < 3; k++) {
            const float *p = cap_pos[cap_tri[tstart + i][k]];
            const unsigned char *c = cap_col[tstart + i] + k * 3;
            int tx = cap_tex[tstart + i];
            if (tx && plat_tex0(tx))
                vu1_mesh_vertex_tex(p[0], p[1], p[2], c[0], c[1], c[2],
                                    cap_uv[tstart + i][k * 2], cap_uv[tstart + i][k * 2 + 1], tx);
            else
                vu1_mesh_vertex(p[0], p[1], p[2], 1.0f, 0, 0, 0, 1.0f, c[0], c[1], c[2], 0, 0);
        }
    return vu1_mesh_end();
}

/* nuvens: um anel em volta da camera, visto de lado. A folha TX_CLOUDS cobre CEU_VOLTA de volta (repete na volta toda) por CEU_ALTO de altura,
   com o horizonte embaixo, e gira devagar com o vento; perto do horizonte some na neblina */
float r_ceu_uv(float az, float el, float t, float *u, float *v)
{
    *u = az * (1.0f / CEU_VOLTA) + t * 0.00050f;
    *v = 1.0f - el * (1.0f / CEU_ALTO);
    return smooth(-0.02f, 0.20f, el) * smooth(CEU_ALTO, CEU_ALTO * 0.80f, el);       /* opacidade */
}
void r_clouds(float t, Col cor)
{
    enum { NA = 24, NE = 5 };
    static const float el[NE + 1] = { 0.0f, 0.07f, 0.17f, 0.32f, 0.56f, CEU_ALTO };
    static VV g[NA + 1][NE + 1];
    float fx = cam_f.x, fz = cam_f.z, l = sqrtf(fx * fx + fz * fz), da = 6.2831853f / NA, a0 = 0.0f;
    int i, j, n = NA;
    if (l > 0.55f) { n = 10; a0 = floorf(atan2f(fx, fz) / da + 0.5f - 5.0f) * da; }       /* olhando para baixo ou para o alto, a volta toda */
    for (i = 0; i <= n; i++) {
        float a = a0 + (float)i * da, sa = sinf(a), ca = cosf(a);
        for (j = 0; j <= NE; j++) {
            VV *q = &g[i][j];
            float c = cosf(el[j]) * 60.0f;
            V3 p = v3(sa * c, sinf(el[j]) * 60.0f, ca * c);
            q->x = v3dot(p, cam_r); q->y = v3dot(p, cam_u); q->z = v3dot(p, cam_f);
            q->r = 128.0f * r_ceu_uv(a, el[j], t, &q->u, &q->v); q->g = q->b = 128.0f;
            r_vv_prep(q);
        }
    }
    plat_ceu_cor(cb(cor.r), cb(cor.g), cb(cor.b));
    r_blend = 1;
    for (i = 0; i < n; i++)
        for (j = 0; j < NE; j++) {
            r_tri_view_tex(&g[i][j], &g[i + 1][j + 1], &g[i + 1][j], TX_CLOUDS);
            r_tri_view_tex(&g[i][j], &g[i][j + 1], &g[i + 1][j + 1], TX_CLOUDS);
        }
    r_blend = 0;
}

/* ---------- modelo articulado na VU1 ---------- */

static void m_inv(const M34 *m, M34 *o)
{
    /* inversa geral 3x3 (pode ter escala) + translacao */
    float a00 = m->c[0][0], a01 = m->c[1][0], a02 = m->c[2][0];
    float a10 = m->c[0][1], a11 = m->c[1][1], a12 = m->c[2][1];
    float a20 = m->c[0][2], a21 = m->c[1][2], a22 = m->c[2][2];
    float det = a00 * (a11 * a22 - a12 * a21) - a01 * (a10 * a22 - a12 * a20) + a02 * (a10 * a21 - a11 * a20);
    float id = fabsf(det) > 1e-12f ? 1.0f / det : 0.0f;
    float b00 = (a11 * a22 - a12 * a21) * id, b01 = (a02 * a21 - a01 * a22) * id, b02 = (a01 * a12 - a02 * a11) * id;
    float b10 = (a12 * a20 - a10 * a22) * id, b11 = (a00 * a22 - a02 * a20) * id, b12 = (a02 * a10 - a00 * a12) * id;
    float b20 = (a10 * a21 - a11 * a20) * id, b21 = (a01 * a20 - a00 * a21) * id, b22 = (a00 * a11 - a01 * a10) * id;
    o->c[0][0] = b00; o->c[1][0] = b01; o->c[2][0] = b02;
    o->c[0][1] = b10; o->c[1][1] = b11; o->c[2][1] = b12;
    o->c[0][2] = b20; o->c[1][2] = b21; o->c[2][2] = b22;
    o->t.x = -(b00 * m->t.x + b01 * m->t.y + b02 * m->t.z);
    o->t.y = -(b10 * m->t.x + b11 * m->t.y + b12 * m->t.z);
    o->t.z = -(b20 * m->t.x + b21 * m->t.y + b22 * m->t.z);
}

static void m_mul(const M34 *a, const M34 *b, M34 *o)   /* o = a * b */
{
    M34 r;
    int i, k;
    for (i = 0; i < 3; i++)
        for (k = 0; k < 3; k++)
            r.c[i][k] = a->c[0][k] * b->c[i][0] + a->c[1][k] * b->c[i][1] + a->c[2][k] * b->c[i][2];
    r.t = m_pt(a, b->t.x, b->t.y, b->t.z);
    *o = r;
}

void r_art_build_begin(void)
{
    r_capture_begin();
    art_mode = 1;
    art_n = 0;
    art_cur = 0;
}

int r_art_build_end(RArt *a)
{
    int vs, vc, ts, tc, i, k;
    r_capture_end(&vs, &vc, &ts, &tc);
    art_mode = 0;
    a->vu = -1;
    a->nb = art_n;
    for (i = 0; i < art_n; i++) m_inv(&art_m[i], &a->binv[i]);
    if (vu1_skin_ready() && tc > 0 && vu1_mesh_begin(tc * 3)) {
        for (i = 0; i < tc; i++)
            for (k = 0; k < 3; k++) {
                const float *p = cap_pos[cap_tri[ts + i][k]];
                const unsigned char *c = cap_col[ts + i] + k * 3;
                int b = cap_bone[ts + i];
                vu1_mesh_vertex(p[0], p[1], p[2], 1.0f, 0, 0, 0, 1.0f, c[0], c[1], c[2], b, b);
            }
        a->vu = vu1_mesh_end();
    }
    /* a captura e so para montar: devolve o espaco */
    cap_nv = vs;
    cap_nt = ts;
    (void)vc;
    return a->vu;
}

void r_art_pose_begin(void)
{
    art_mode = 2;
    art_n = 0;
}

void r_art_pose_draw(const RArt *a, Col tint, float amt)
{
    static float mv[R_ART_MAXB][12];
    float V[12];
    int i, r;
    art_mode = 0;
    if (a->vu < 0 || art_n != a->nb) return;
    r_view_matrix(V);
    for (i = 0; i < art_n; i++) {
        M34 s;
        m_mul(&art_m[i], &a->binv[i], &s);
        for (r = 0; r < 3; r++) {
            mv[i][r * 4]     = s.c[0][0] * V[r * 4] + s.c[0][1] * V[r * 4 + 1] + s.c[0][2] * V[r * 4 + 2];
            mv[i][r * 4 + 1] = s.c[1][0] * V[r * 4] + s.c[1][1] * V[r * 4 + 1] + s.c[1][2] * V[r * 4 + 2];
            mv[i][r * 4 + 2] = s.c[2][0] * V[r * 4] + s.c[2][1] * V[r * 4 + 1] + s.c[2][2] * V[r * 4 + 2];
            mv[i][r * 4 + 3] = s.t.x * V[r * 4] + s.t.y * V[r * 4 + 1] + s.t.z * V[r * 4 + 2] + V[r * 4 + 3];
        }
    }
    vu1_begin_skinned((const float (*)[12])mv, art_n, 0.0f, tint.r, tint.g, tint.b, amt);
    vu1_draw_skinned(a->vu);
}

#ifdef HOST_BUILD
/* teste: as matrizes de pele (M * inversa da montagem) levam os vertices montados ate onde o EE os desenharia */
float r_art_selftest(void (*draw)(float t), int nbmax)
{
    static float bind[CAP_T][3][3], tgt[CAP_T][3][3];
    static unsigned char bone[CAP_T];
    static M34 binv[R_ART_MAXB];
    int vs, vc, ts, tc, i, k, n0, nb;
    float err = 0.0f;
    (void)nbmax;
    r_capture_begin(); art_mode = 1; art_n = 0; art_cur = 0;
    draw(0.0f);
    r_capture_end(&vs, &vc, &ts, &tc); art_mode = 0;
    nb = art_n;
    for (i = 0; i < nb; i++) m_inv(&art_m[i], &binv[i]);
    for (i = 0; i < tc; i++) {
        bone[i] = cap_bone[ts + i];
        for (k = 0; k < 3; k++) memcpy(bind[i][k], cap_pos[cap_tri[ts + i][k]], 12);
    }
    cap_nv = vs; cap_nt = ts;
    n0 = tc;
    r_capture_begin(); art_mode = 1; art_n = 0; art_cur = 0;
    draw(1.0f);
    r_capture_end(&vs, &vc, &ts, &tc); art_mode = 0;
    if (tc != n0 || art_n != nb) return -1.0f;
    for (i = 0; i < tc; i++) {
        M34 s;
        m_mul(&art_m[bone[i]], &binv[bone[i]], &s);
        for (k = 0; k < 3; k++) {
            V3 q = m_pt(&s, bind[i][k][0], bind[i][k][1], bind[i][k][2]);
            const float *p = cap_pos[cap_tri[ts + i][k]];
            float e = fabsf(q.x - p[0]) + fabsf(q.y - p[1]) + fabsf(q.z - p[2]);
            if (e > err) err = e;
        }
    }
    cap_nv = vs; cap_nt = ts;
    (void)tgt;
    return err;
}
#endif
