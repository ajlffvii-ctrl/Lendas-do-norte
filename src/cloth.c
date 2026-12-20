/* Lendas do Norte - tecido simulado: particulas Verlet presas aos ombros,
   com restricoes de distancia, colisao com o corpo e o chao, gravidade e vento. */
#include "cloth.h"
#include "render.h"
#include "world.h"

#define ITER 5

void cloth_setup(Cloth *c, float length, float flare, int ragged, Col color)
{
    c->length = length;
    c->flare = flare;
    c->ragged = ragged;
    c->color = color;
    c->init = 0;
}

void cloth_reset(Cloth *c) { c->init = 0; }

static void hang(Cloth *c, V3 a, V3 b, V3 back, float vlen)
{
    int r, k;
    for (r = 0; r < CLOTH_H; r++)
        for (k = 0; k < CLOTH_W; k++) {
            float t = (float)k / (CLOTH_W - 1), w = 1.0f + c->flare * (float)r / (CLOTH_H - 1);
            V3 mid = v3scale(v3add(a, b), 0.5f), top = v3add(a, v3scale(v3sub(b, a), t));
            V3 p = v3add(mid, v3scale(v3sub(top, mid), w));
            p = v3add(p, v3(0, -vlen * (float)r, 0));
            p = v3add(p, v3scale(back, 0.04f * (float)r));
            c->p[r][k] = c->old[r][k] = p;
        }
    c->init = 1;
}

static void satisfy(V3 *pa, V3 *pb, float rest, int pin_a)
{
    V3 d = v3sub(*pb, *pa);
    float l = v3len(d), diff;
    if (l < 1e-6f) return;
    diff = (l - rest) / l;
    if (pin_a) *pb = v3sub(*pb, v3scale(d, diff));
    else {
        *pa = v3add(*pa, v3scale(d, diff * 0.5f));
        *pb = v3sub(*pb, v3scale(d, diff * 0.5f));
    }
}

static void push_sphere(V3 *p, V3 c, float r)
{
    V3 d = v3sub(*p, c);
    float l = v3len(d);
    if (l < r && l > 1e-5f) *p = v3add(c, v3scale(d, r / l));
}

void cloth_update(Cloth *c, const V3 anc[ANC_COUNT], float yaw, float scale, float dt, float time)
{
    V3 a = anc[ANC_CAPE_L], b = anc[ANC_CAPE_R];
    V3 back = v3(-sinf(yaw), 0, -cosf(yaw));
    V3 fwd = v3(sinf(yaw), 0, cosf(yaw));
    V3 top_mid = v3scale(v3add(anc[ANC_CAPE_L], anc[ANC_CAPE_R]), 0.5f);
    float top_w = v3len(v3sub(b, a)), vlen = c->length * scale / (CLOTH_H - 1);
    float steps, h;
    V3 wind, grav;
    int r, k, it, s, ns;

    if (!c->init) { hang(c, a, b, back, vlen); return; }
    /* teleporte ou salto grande: recomeca pendurada */
    if (v3len(v3sub(c->p[0][0], a)) > 2.0f) { hang(c, a, b, back, vlen); return; }

    ns = dt > 1.0f / 50.0f ? 2 : 1;
    h = dt / (float)ns;
    steps = h * h;
    wind = v3(1.2f + 1.0f * sinf(time * 0.7f), 0.0f, 0.6f * cosf(time * 0.45f) + 0.4f * sinf(time * 2.3f));
    grav = v3(0, -9.8f, 0);

    for (s = 0; s < ns; s++) {
        /* integracao Verlet com amortecimento */
        for (r = 1; r < CLOTH_H; r++)
            for (k = 0; k < CLOTH_W; k++) {
                V3 p = c->p[r][k], v = v3scale(v3sub(p, c->old[r][k]), 0.985f);
                float flutter = 0.6f + 0.4f * sinf(time * 3.1f + (float)(r * 3 + k));
                c->old[r][k] = p;
                c->p[r][k] = v3add(v3add(p, v), v3scale(v3add(grav, v3scale(wind, flutter)), steps));
            }
        /* linha de cima presa aos ombros */
        for (k = 0; k < CLOTH_W; k++) {
            float t = (float)k / (CLOTH_W - 1);
            c->p[0][k] = c->old[0][k] = v3add(a, v3scale(v3sub(b, a), t));
        }
        for (it = 0; it < ITER; it++) {
            for (r = 0; r < CLOTH_H; r++) {
                float w = top_w * (1.0f + c->flare * (float)r / (CLOTH_H - 1)) / (CLOTH_W - 1);
                for (k = 0; k + 1 < CLOTH_W; k++) satisfy(&c->p[r][k], &c->p[r][k + 1], w, r == 0);
            }
            for (r = 0; r + 1 < CLOTH_H; r++)
                for (k = 0; k < CLOTH_W; k++) satisfy(&c->p[r][k], &c->p[r + 1][k], vlen, r == 0);
            /* diagonais leves para nao torcer */
            for (r = 1; r + 1 < CLOTH_H; r++)
                for (k = 0; k + 1 < CLOTH_W; k++) {
                    float w = top_w * (1.0f + c->flare * (float)r / (CLOTH_H - 1)) / (CLOTH_W - 1);
                    satisfy(&c->p[r][k], &c->p[r + 1][k + 1], sqrtf(w * w + vlen * vlen), 0);
                }
            /* colisao com o corpo e o chao */
            for (r = 1; r < CLOTH_H; r++)
                for (k = 0; k < CLOTH_W; k++) {
                    V3 *p = &c->p[r][k];
                    float gy;
                    push_sphere(p, anc[ANC_TORSO], 0.2f * scale);
                    push_sphere(p, anc[ANC_PELVIS], 0.19f * scale);
                    push_sphere(p, anc[ANC_THIGH_L], 0.11f * scale);
                    push_sphere(p, anc[ANC_THIGH_R], 0.11f * scale);
                    push_sphere(p, anc[ANC_CALF_L], 0.085f * scale);
                    push_sphere(p, anc[ANC_CALF_R], 0.085f * scale);
                    /* parede nas costas: o tecido nunca passa para a frente do corpo */
                    {
                        float d = v3dot(v3sub(*p, top_mid), fwd) + 0.03f * scale;
                        if (d > 0.0f) *p = v3sub(*p, v3scale(fwd, d));
                    }
                    gy = world_height(p->x, p->z) + 0.03f;
                    if (p->y < gy) p->y = gy;
                }
        }
    }
}

void cloth_draw(const Cloth *c, Col tint, float amt)
{
    static VV v[CLOTH_H][CLOTH_W];
    V3 sun = v3norm(v3(0.45f, 0.8f, -0.35f));
    Col base = amt > 0.0f ? colmix(c->color, tint, amt) : c->color;
    int r, k;
    if (!c->init) return;
    if (!r_sphere_visible(c->p[CLOTH_H / 2][CLOTH_W / 2], c->length + 0.5f)) return;
    for (r = 0; r < CLOTH_H; r++)
        for (k = 0; k < CLOTH_W; k++) {
            int k0 = k > 0 ? k - 1 : k, k1 = k < CLOTH_W - 1 ? k + 1 : k;
            int r0 = r > 0 ? r - 1 : r, r1 = r < CLOTH_H - 1 ? r + 1 : r;
            V3 n = v3norm(v3cross(v3sub(c->p[r][k1], c->p[r][k0]), v3sub(c->p[r1][k], c->p[r0][k])));
            float d = fabsf(v3dot(n, sun)), sh = 1.0f - 0.25f * (float)r / (CLOTH_H - 1);
            V3 q = r_to_view(c->p[r][k]);
            Col col_ = r_apply_fog(colscale(base, (0.55f + 0.55f * d) * sh), q.z);
            v[r][k].x = q.x; v[r][k].y = q.y; v[r][k].z = q.z;
            v[r][k].r = col_.r; v[r][k].g = col_.g; v[r][k].b = col_.b;
            r_vv_prep(&v[r][k]);
        }
    for (r = 0; r + 1 < CLOTH_H; r++)
        for (k = 0; k + 1 < CLOTH_W; k++) {
            /* barra rasgada: pula alguns pedacos da ultima fileira */
            if (c->ragged && r == CLOTH_H - 2 && (k == 1 || k == 3)) continue;
            if (c->ragged && r == CLOTH_H - 3 && k == 2) continue;
            /* os dois lados (r_tri_view descarta o que estiver de costas) */
            r_tri_view(&v[r][k], &v[r + 1][k + 1], &v[r][k + 1]);
            r_tri_view(&v[r][k], &v[r + 1][k], &v[r + 1][k + 1]);
            r_tri_view(&v[r][k], &v[r][k + 1], &v[r + 1][k + 1]);
            r_tri_view(&v[r][k], &v[r + 1][k + 1], &v[r + 1][k]);
        }
}

/* ---------- aba de pano da armadura (frente do cinto) ---------- */

#define FLAP_LEN 0.37f    /* comprimento (m) */
#define FLAP_NARROW 0.12f /* a barra e 12% mais estreita que o topo */

void flap_reset(Flap *f) { f->init = 0; }

static V3 flap_top(const V3 anc[ANC_COUNT], int k)
{
    float t = (float)k / (FLAP_W - 1);
    return v3add(anc[ANC_FLAP_L], v3scale(v3sub(anc[ANC_FLAP_R], anc[ANC_FLAP_L]), t));
}

void flap_update(Flap *f, const V3 anc[ANC_COUNT], float yaw, float dt)
{
    V3 fwd = v3(sinf(yaw), 0, cosf(yaw)), grav = v3(0, -9.8f, 0);
    V3 top_mid = v3scale(v3add(anc[ANC_FLAP_L], anc[ANC_FLAP_R]), 0.5f);
    float top_w = v3len(v3sub(anc[ANC_FLAP_R], anc[ANC_FLAP_L])), seg = FLAP_LEN / (FLAP_H - 1), h, h2;
    int r, k, it, s, ns;

    if (!f->init || v3len(v3sub(f->p[0][0], anc[ANC_FLAP_L])) > 1.0f) {
        /* pendurada reta, um pouco para a frente */
        for (r = 0; r < FLAP_H; r++)
            for (k = 0; k < FLAP_W; k++) {
                V3 t = flap_top(anc, k), c = top_mid;
                float w = 1.0f - FLAP_NARROW * (float)r / (FLAP_H - 1);
                V3 p = v3add(c, v3scale(v3sub(t, c), w));
                p = v3add(p, v3(0, -seg * (float)r, 0));
                p = v3add(p, v3scale(fwd, 0.01f * (float)r));
                f->p[r][k] = f->old[r][k] = p;
            }
        f->init = 1;
        return;
    }
    ns = dt > 1.0f / 50.0f ? 2 : 1;
    h = dt / (float)ns;
    h2 = h * h;
    for (s = 0; s < ns; s++) {
        for (r = 1; r < FLAP_H; r++)
            for (k = 0; k < FLAP_W; k++) {
                V3 p = f->p[r][k], v = v3scale(v3sub(p, f->old[r][k]), 0.965f);
                f->old[r][k] = p;
                f->p[r][k] = v3add(v3add(p, v), v3scale(grav, h2));
            }
        for (k = 0; k < FLAP_W; k++) f->p[0][k] = f->old[0][k] = flap_top(anc, k);
        for (it = 0; it < 4; it++) {
            for (r = 0; r < FLAP_H; r++) {
                float w = top_w * (1.0f - FLAP_NARROW * (float)r / (FLAP_H - 1)) / (FLAP_W - 1);
                for (k = 0; k + 1 < FLAP_W; k++) satisfy(&f->p[r][k], &f->p[r][k + 1], w, r == 0);
            }
            for (r = 0; r + 1 < FLAP_H; r++)
                for (k = 0; k < FLAP_W; k++) satisfy(&f->p[r][k], &f->p[r + 1][k], seg, r == 0);
            for (r = 0; r + 1 < FLAP_H; r++)
                for (k = 0; k + 1 < FLAP_W; k++) {
                    float w = top_w * (1.0f - FLAP_NARROW * (float)r / (FLAP_H - 1)) / (FLAP_W - 1);
                    float d = sqrtf(w * w + seg * seg);
                    satisfy(&f->p[r][k], &f->p[r + 1][k + 1], d, r == 0);
                    satisfy(&f->p[r][k + 1], &f->p[r + 1][k], d, r == 0);
                }
            /* coxas e joelhos empurram; nunca entra no corpo (fica na frente do cinto) */
            for (r = 1; r < FLAP_H; r++)
                for (k = 0; k < FLAP_W; k++) {
                    V3 *p = &f->p[r][k];
                    float d;
                    push_sphere(p, anc[ANC_THIGH_L], 0.125f);
                    push_sphere(p, anc[ANC_THIGH_R], 0.125f);
                    push_sphere(p, anc[ANC_KNEE_L], 0.105f);
                    push_sphere(p, anc[ANC_KNEE_R], 0.105f);
                    d = v3dot(v3sub(*p, top_mid), fwd) + 0.015f;
                    if (d < 0.0f) *p = v3sub(*p, v3scale(fwd, d));
                }
        }
    }
}

void flap_draw(const Flap *f, Col tint, float amt)
{
    static VV v[FLAP_H][FLAP_W];
    V3 sun = v3norm(v3(0.45f, 0.8f, -0.35f));
    Col red = col(122, 34, 30), gold = col(196, 162, 76);
    int r, k;
    if (!f->init) return;
    if (!r_sphere_visible(f->p[FLAP_H / 2][1], 0.4f)) return;
    for (r = 0; r < FLAP_H; r++)
        for (k = 0; k < FLAP_W; k++) {
            int k0 = k > 0 ? k - 1 : k, k1 = k < FLAP_W - 1 ? k + 1 : k;
            int r0 = r > 0 ? r - 1 : r, r1 = r < FLAP_H - 1 ? r + 1 : r;
            V3 n = v3norm(v3cross(v3sub(f->p[r][k1], f->p[r][k0]), v3sub(f->p[r1][k], f->p[r0][k])));
            float d = fabsf(v3dot(n, sun));
            Col base = r >= FLAP_H - 1 ? gold : red;
            V3 q = r_to_view(f->p[r][k]);
            Col c;
            if (amt > 0.0f) base = colmix(base, tint, amt);
            c = r_apply_fog(colscale(base, 0.6f + 0.5f * d), q.z);
            v[r][k].x = q.x; v[r][k].y = q.y; v[r][k].z = q.z;
            v[r][k].r = c.r; v[r][k].g = c.g; v[r][k].b = c.b;
            r_vv_prep(&v[r][k]);
        }
    for (r = 0; r + 1 < FLAP_H; r++)
        for (k = 0; k + 1 < FLAP_W; k++) {
            if (r == FLAP_H - 2) {
                /* barra dourada: a ultima fileira com a cor da beirada de baixo */
                VV a = v[r][k], b = v[r][k + 1];
                a.r = v[r + 1][k].r; a.g = v[r + 1][k].g; a.b = v[r + 1][k].b;
                b.r = v[r + 1][k + 1].r; b.g = v[r + 1][k + 1].g; b.b = v[r + 1][k + 1].b;
                r_vv_prep(&a); r_vv_prep(&b);
                r_tri_view(&a, &v[r + 1][k + 1], &b);
                r_tri_view(&a, &v[r + 1][k], &v[r + 1][k + 1]);
                r_tri_view(&a, &b, &v[r + 1][k + 1]);
                r_tri_view(&a, &v[r + 1][k + 1], &v[r + 1][k]);
                continue;
            }
            r_tri_view(&v[r][k], &v[r + 1][k + 1], &v[r][k + 1]);
            r_tri_view(&v[r][k], &v[r + 1][k], &v[r + 1][k + 1]);
            r_tri_view(&v[r][k], &v[r][k + 1], &v[r + 1][k + 1]);
            r_tri_view(&v[r][k], &v[r + 1][k + 1], &v[r + 1][k]);
        }
}
