/* Lendas do Norte - animacao por esqueleto (skinning) no EE */
#include "skin.h"
#include "tex.h"
#include <stdio.h>
#include <stdlib.h>
#include "render.h"
#include "vu1.h"
#include "platform.h"
#include <string.h>

#define MAX_BONES 72
#define MAX_VERTS 4096
#define LOD_FAR   7.5f

#define POSE_CACHE 16
/* cache de poses: o mesmo personagem e usado pelo tecido e pelo desenho no mesmo quadro */
typedef struct {
    const SkinModel *m; const SkinAnim *a;
    int clip, prev; float t, prev_t, blend;
    const SkinAnim *legs; int lclip, lprev; float lt, lprev_t, lblend, lw;
    unsigned stamp;
    float mats[MAX_BONES][12];
} PoseSlot;
static PoseSlot pose_cache[POSE_CACHE];
static unsigned pose_clock;
static float (*bm)[12] = pose_cache[0].mats;
static float vlight[MAX_VERTS];
static float vnx[MAX_VERTS], vny[MAX_VERTS];   /* normal em espaco de camera (reflexo do metal) */
static VV vview[MAX_VERTS];

void skin_init(SkinAnim *a, int clip)
{
    a->clip = a->prev = clip;
    a->t = a->prev_t = 0.0f;
    a->blend = 1.0f;
    a->speed = 1.0f;
    a->legs = 0;
    a->legs_w = 0.0f;
}

void skin_play(SkinAnim *a, int clip, int restart, float speed)
{
    a->speed = speed;
    if (clip == a->clip && !restart) return;
    a->prev = a->clip;
    a->prev_t = a->t;
    a->clip = clip;
    a->t = 0.0f;
    a->blend = 0.0f;
}

static float clip_len(const SkinClip *c)
{
    return c->loop ? (float)c->nframes / c->fps : (float)(c->nframes - 1) / c->fps;
}

/* como skin_play, mas ao trocar entre dois ciclos (andar/correr/disparar) continua na mesma fase do passo,
   para os pes nao "travarem" voltando ao comeco do ciclo */
void skin_play_sync(SkinAnim *a, const SkinModel *m, int clip, float speed)
{
    const SkinClip *o = &m->clips[a->clip], *n = &m->clips[clip];
    float ph;
    if (clip == a->clip || !o->loop || !n->loop) { skin_play(a, clip, 0, speed); return; }
    ph = a->t / clip_len(o);
    skin_play(a, clip, 0, speed);
    a->t = ph * clip_len(n);
}

void skin_update(SkinAnim *a, const SkinModel *m, float dt)
{
    const SkinClip *c = &m->clips[a->clip];
    float len = clip_len(c);
    a->t += dt * a->speed;
    if (!(a->t == a->t) || a->t > 1e6f || a->t < -1e6f) a->t = 0.0f;      /* tempo invalido: volta ao comeco */
    if (c->loop) { if (len > 1e-4f && a->t >= len) a->t = fmodf(a->t, len); }
    else if (a->t > len) a->t = len;
    if (a->blend < 1.0f) {
        a->blend += dt * 7.0f;
        if (a->blend > 1.0f) a->blend = 1.0f;
    }
}

int skin_finished(const SkinAnim *a, const SkinModel *m)
{
    const SkinClip *c = &m->clips[a->clip];
    return !c->loop && a->t >= clip_len(c) - 0.001f;
}


/* amostra o clipe no tempo t e mistura em bm com peso w (w=1 substitui) */
static void sample(const SkinModel *m, int clip, float t, float w)
{
    const SkinClip *c = &m->clips[clip];
    float f = t * c->fps, k;
    int f0 = (int)f, f1, b, i;
    const short *A, *B;
    static const float qs[12] = { 1 / 32767.0f, 1 / 32767.0f, 1 / 32767.0f, 1 / 8192.0f,
                                  1 / 32767.0f, 1 / 32767.0f, 1 / 32767.0f, 1 / 8192.0f,
                                  1 / 32767.0f, 1 / 32767.0f, 1 / 32767.0f, 1 / 8192.0f };
    if (f0 < 0) f0 = 0;
    if (f0 >= c->nframes) f0 = c->nframes - 1;
    f1 = f0 + 1;
    if (f1 >= c->nframes) f1 = c->loop ? 0 : c->nframes - 1;
    k = f - (float)f0;
    if (k < 0) k = 0;
    if (k > 1) k = 1;
    A = c->mats + f0 * m->nbones * 12;
    B = c->mats + f1 * m->nbones * 12;
    for (b = 0; b < m->nbones; b++)
        for (i = 0; i < 12; i++) {
            float a = (float)A[b * 12 + i], v = (a + ((float)B[b * 12 + i] - a) * k) * qs[i];
            bm[b][i] = w >= 1.0f ? v : bm[b][i] + (v - bm[b][i]) * w;
        }
}

static float legs_m[MAX_BONES][12];

/* poe as pernas do clipe 'legs' sob o tronco ja amostrado em bm */
static void apply_legs(const SkinModel *m, const SkinAnim *a)
{
    const SkinAnim *L = a->legs;
    float (*keep)[12] = bm, w = a->legs_w, d[3];
    const float *pp = m->anchors[ANC_PELVIS].p;
    int pb = m->anchors[ANC_PELVIS].bone, b, i;
    bm = legs_m;
    if (L->blend < 1.0f) {
        sample(m, L->prev, L->prev_t, 1.0f);
        sample(m, L->clip, L->t, L->blend);
    } else sample(m, L->clip, L->t, 1.0f);
    bm = keep;
    /* quanto o quadril das pernas esta deslocado do quadril do tronco */
    for (i = 0; i < 3; i++) {
        const float *A = bm[pb] + i * 4, *B = legs_m[pb] + i * 4;
        d[i] = (B[0] - A[0]) * pp[0] + (B[1] - A[1]) * pp[1] + (B[2] - A[2]) * pp[2] + (B[3] - A[3]);
    }
    for (b = 0; b < m->nbones; b++) {
        if (m->lower[b]) {
            for (i = 0; i < 12; i++) bm[b][i] += (legs_m[b][i] - bm[b][i]) * w;
        } else {
            bm[b][3] += d[0] * w; bm[b][7] += d[1] * w; bm[b][11] += d[2] * w;
        }
    }
}

static void mat_quat(const float *M, float q[4])
{
    float t = M[0] + M[5] + M[10], s;
    if (t > 0.0f) {
        s = sqrtf(t + 1.0f) * 2.0f;
        q[0] = 0.25f * s; q[1] = (M[9] - M[6]) / s; q[2] = (M[2] - M[8]) / s; q[3] = (M[4] - M[1]) / s;
    } else if (M[0] > M[5] && M[0] > M[10]) {
        s = sqrtf(1.0f + M[0] - M[5] - M[10] + 1e-6f) * 2.0f;
        q[0] = (M[9] - M[6]) / s; q[1] = 0.25f * s; q[2] = (M[1] + M[4]) / s; q[3] = (M[2] + M[8]) / s;
    } else if (M[5] > M[10]) {
        s = sqrtf(1.0f + M[5] - M[0] - M[10] + 1e-6f) * 2.0f;
        q[0] = (M[2] - M[8]) / s; q[1] = (M[1] + M[4]) / s; q[2] = 0.25f * s; q[3] = (M[6] + M[9]) / s;
    } else {
        s = sqrtf(1.0f + M[10] - M[0] - M[5] + 1e-6f) * 2.0f;
        q[0] = (M[4] - M[1]) / s; q[1] = (M[2] + M[8]) / s; q[2] = (M[6] + M[9]) / s; q[3] = 0.25f * s;
    }
}

/* ossos de junta: metade do giro entre os dois ossos da dobra, presos no centro dela. O pano do cotovelo e do joelho
   segue estes ossos e nao murcha quando o braco cruza */
static void pose_joints(const SkinModel *m)
{
    int k, i;
    for (k = 0; k < 4; k++) {
        const float *j = m->joints + k * 6, *A = bm[(int)j[1]], *B = bm[(int)j[2]];
        float *M = bm[(int)j[0]], a[4], b[4], w, x, y, z, l;
        mat_quat(A, a);
        mat_quat(B, b);
        l = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0.0f ? -1.0f : 1.0f;
        w = a[0] + b[0] * l; x = a[1] + b[1] * l; y = a[2] + b[2] * l; z = a[3] + b[3] * l;
        l = 1.0f / sqrtf(w * w + x * x + y * y + z * z + 1e-9f);
        w *= l; x *= l; y *= l; z *= l;
        M[0] = 1.0f - 2.0f * (y * y + z * z); M[1] = 2.0f * (x * y - w * z); M[2] = 2.0f * (x * z + w * y);
        M[4] = 2.0f * (x * y + w * z); M[5] = 1.0f - 2.0f * (x * x + z * z); M[6] = 2.0f * (y * z - w * x);
        M[8] = 2.0f * (x * z - w * y); M[9] = 2.0f * (y * z + w * x); M[10] = 1.0f - 2.0f * (x * x + y * y);
        for (i = 0; i < 12; i += 4)
            M[i + 3] = (A[i] - M[i]) * j[3] + (A[i + 1] - M[i + 1]) * j[4] + (A[i + 2] - M[i + 2]) * j[5] + A[i + 3];
    }
}

static int legs_on(const SkinModel *m, const SkinAnim *a)
{
    return a->legs && a->legs_w > 0.001f && m->lower;
}

static void pose(const SkinModel *m, const SkinAnim *a)
{
    int i, best = 0, lg = legs_on(m, a);
    const SkinAnim *L = a->legs;
    PoseSlot *sl;
    pose_clock++;
    for (i = 0; i < POSE_CACHE; i++) {
        sl = &pose_cache[i];
        if (sl->m == m && sl->a == a && sl->clip == a->clip && sl->prev == a->prev && sl->t == a->t &&
            sl->prev_t == a->prev_t && sl->blend == a->blend &&
            (lg ? (sl->legs == L && sl->lclip == L->clip && sl->lprev == L->prev && sl->lt == L->t &&
                   sl->lprev_t == L->prev_t && sl->lblend == L->blend && sl->lw == a->legs_w) : !sl->legs)) {
            sl->stamp = pose_clock;
            bm = sl->mats;
            return;
        }
        if (sl->stamp < pose_cache[best].stamp) best = i;
    }
    sl = &pose_cache[best];
    bm = sl->mats;
    if (a->blend < 1.0f) {
        sample(m, a->prev, a->prev_t, 1.0f);
        sample(m, a->clip, a->t, a->blend);
    } else sample(m, a->clip, a->t, 1.0f);
    if (lg) apply_legs(m, a);
    if (m->joints) pose_joints(m);
    sl->m = m; sl->a = a; sl->clip = a->clip; sl->prev = a->prev; sl->t = a->t;
    sl->prev_t = a->prev_t; sl->blend = a->blend; sl->stamp = pose_clock;
    sl->legs = lg ? L : 0;
    if (lg) { sl->lclip = L->clip; sl->lprev = L->prev; sl->lt = L->t; sl->lprev_t = L->prev_t;
              sl->lblend = L->blend; sl->lw = a->legs_w; }
}

static V3 xform(int b, const float *p)
{
    const float *M = bm[b];
    return v3(M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3],
              M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7],
              M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11]);
}

static float bv[MAX_BONES][12];      /* osso -> camera */
static float vfog[MAX_VERTS];
#define MAX_ANC 2048
static float anc_p[MAX_ANC][3], anc_n[MAX_ANC][3];

static void mul34(float *o, const float *A, const float *B)
{
    int r;
    for (r = 0; r < 3; r++) {
        const float *a = A + r * 4;
        o[r * 4 + 0] = a[0] * B[0] + a[1] * B[4] + a[2] * B[8];
        o[r * 4 + 1] = a[0] * B[1] + a[1] * B[5] + a[2] * B[9];
        o[r * 4 + 2] = a[0] * B[2] + a[1] * B[6] + a[2] * B[10];
        o[r * 4 + 3] = a[0] * B[3] + a[1] * B[7] + a[2] * B[11] + a[3];
    }
}

/* cor do triangulo com a aparencia do jogador: cabelo, pele e roupa da armadura */
static Col mesh_color(const SkinMesh *s, int i, const SkinLook *look)
{
    Col c = s->cols ? col(s->cols[i * 3], s->cols[i * 3 + 1], s->cols[i * 3 + 2]) : col(150, 150, 150);
    int fl = s->flags[i];
    if (!look) return c;
    if (s->reg && s->mod && s->reg[i]) {
        int rg = s->reg[i];
        float m = (float)s->mod[i] * 0.01f;
        Col a;
        if (look->armor) {
            if (!(rg & 15)) return col(c.r * look->skin.r, c.g * look->skin.g, c.b * look->skin.b);
            a = look->armor[(rg & 15) - 1];
        }
        else if (rg & 16) { a = look->under; m = 0.9f + 0.1f * m; }           /* roupa de baixo: tecido liso */
        else return col(c.r * look->skin.r, c.g * look->skin.g, c.b * look->skin.b);   /* pele */
        return col(clampf(a.r * m, 0, 255), clampf(a.g * m, 0, 255), clampf(a.b * m, 0, 255));
    }
    if (fl & 16) c = col(look->hair.r * c.r * (1.0f / 150.0f), look->hair.g * c.g * (1.0f / 150.0f),
                         look->hair.b * c.b * (1.0f / 150.0f));
    else if (fl & 8) c = col(c.r * look->skin.r, c.g * look->skin.g, c.b * look->skin.b);
    return c;
}

/* roupas com textura propria: tinta da regiao do triangulo (128 = sem mudar; r < 0 = a peca nao aparece) */
static Col fit_tint(const SkinMesh *s, int i, const SkinLook *look)
{
    int rg = s->reg ? s->reg[i] : 0;
    if (!rg || !look || !look->armor) return col(128.0f, 128.0f, 128.0f);
    return look->armor[rg - 1];
}

/* textura das malhas de roupa que estao sendo montadas ou desenhadas: TX_OUTFIT (heroi), TX_NPC ou TX_NPCFAR */
static int fit_tex = TX_OUTFIT;

/* cor de um canto do triangulo i (vertice v): por vertice (roupas com a sombra ja pintada) ou a do triangulo */
static Col corner_color(const SkinMesh *s, int i, int v, const SkinLook *look)
{
    Col c;
    int fl;
    if (!s->vcol) return mesh_color(s, i, look);
    c = col(s->vcol[v * 3], s->vcol[v * 3 + 1], s->vcol[v * 3 + 2]);
    if (!look) return c;
    fl = s->flags[i];
    if (fl & 16) c = col(look->hair.r * c.r * (1.0f / 150.0f), look->hair.g * c.g * (1.0f / 150.0f),
                         look->hair.b * c.b * (1.0f / 150.0f));
    else if (fl & 8) c = col(c.r * look->skin.r, c.g * look->skin.g, c.b * look->skin.b);
    else if (s->uv) {
        Col t = fit_tint(s, i, look);
        c = col(c.r * t.r * (1.0f / 128.0f), c.g * t.g * (1.0f / 128.0f), c.b * t.b * (1.0f / 128.0f));
    }
    return c;
}

/* roupa presa a pele: transforma as ancoras como o corpo (espaco da camera) */
static void pose_anchors(const SkinMesh *s)
{
    int i;
    for (i = 0; i < s->nanc; i++) {
        const float *p = s->apos + i * 3;
        int b0 = s->awb[i * 2], b1 = s->awb[i * 2 + 1];
        const float *M = bv[b0];
        float nx = (float)s->anrm[i * 3], ny = (float)s->anrm[i * 3 + 1], nz = (float)s->anrm[i * 3 + 2];
        float x = M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3];
        float y = M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7];
        float z = M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11];
        float qx = M[0] * nx + M[1] * ny + M[2] * nz, qy = M[4] * nx + M[5] * ny + M[6] * nz;
        float qz = M[8] * nx + M[9] * ny + M[10] * nz;
        if (b1 != b0 && s->aww[i] < 253) {
            const float *N = bv[b1];
            float w0 = (float)s->aww[i] * (1.0f / 255.0f), w1 = 1.0f - w0;
            x = x * w0 + (N[0] * p[0] + N[1] * p[1] + N[2] * p[2] + N[3]) * w1;
            y = y * w0 + (N[4] * p[0] + N[5] * p[1] + N[6] * p[2] + N[7]) * w1;
            z = z * w0 + (N[8] * p[0] + N[9] * p[1] + N[10] * p[2] + N[11]) * w1;
            qx = qx * w0 + (N[0] * nx + N[1] * ny + N[2] * nz) * w1;
            qy = qy * w0 + (N[4] * nx + N[5] * ny + N[6] * nz) * w1;
            qz = qz * w0 + (N[8] * nx + N[9] * ny + N[10] * nz) * w1;
        }
        anc_p[i][0] = x; anc_p[i][1] = y; anc_p[i][2] = z;
        anc_n[i][0] = qx; anc_n[i][1] = qy; anc_n[i][2] = qz;
    }
}

static void draw_mesh(const SkinMesh *s, float nscale, Col tint, float amt, const SkinLook *look)
{
    int i;
    V3 L = r_sun_view();
    Col fog = r_fog_color();
    float inv_n = 1.0f / (127.0f * nscale);
    if (s->nverts > MAX_VERTS) return;

    if (s->nanc && s->nanc <= MAX_ANC) {
        /* roupa presa a pele: transforma as ancoras como o corpo e interpola */
        pose_anchors(s);
        for (i = 0; i < s->nverts; i++) {
            const unsigned short *a = s->att + i * 3;
            float w0 = (float)s->attw[i * 2] * (1.0f / 255.0f), w1 = (float)s->attw[i * 2 + 1] * (1.0f / 255.0f);
            float w2 = 1.0f - w0 - w1, x, y, z, nx, ny, nz, l, off, d;
            VV *v = &vview[i];
            nx = anc_n[a[0]][0] * w0 + anc_n[a[1]][0] * w1 + anc_n[a[2]][0] * w2;
            ny = anc_n[a[0]][1] * w0 + anc_n[a[1]][1] * w1 + anc_n[a[2]][1] * w2;
            nz = anc_n[a[0]][2] * w0 + anc_n[a[1]][2] * w1 + anc_n[a[2]][2] * w2;
            l = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-6f;
            nx /= l; ny /= l; nz /= l;
            off = (float)s->aoff[i] * (1.0f / 20000.0f) * nscale;
            x = anc_p[a[0]][0] * w0 + anc_p[a[1]][0] * w1 + anc_p[a[2]][0] * w2 + nx * off;
            y = anc_p[a[0]][1] * w0 + anc_p[a[1]][1] * w1 + anc_p[a[2]][1] * w2 + ny * off;
            z = anc_p[a[0]][2] * w0 + anc_p[a[1]][2] * w1 + anc_p[a[2]][2] * w2 + nz * off;
            v->x = x; v->y = y; v->z = z;
            r_vv_prep(v);
            vfog[i] = r_fog_factor(z);
            d = nx * L.x + ny * L.y + nz * L.z;
            vlight[i] = 0.55f + 0.62f * (d > 0.0f ? d : 0.0f);
        }
    } else
    for (i = 0; i < s->nverts; i++) {
        const float *p = s->pos + i * 3;
        int b0 = s->wb[i * 2], b1 = s->wb[i * 2 + 1];
        const float *M = bv[b0];
        float x = M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3];
        float y = M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7];
        float z = M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11];
        float nx = (float)s->nrm[i * 3], ny = (float)s->nrm[i * 3 + 1], nz = (float)s->nrm[i * 3 + 2], d;
        VV *v = &vview[i];
        if (b1 != b0 && s->ww[i] < 253) {
            const float *N = bv[b1];
            float w0 = (float)s->ww[i] * (1.0f / 255.0f), w1 = 1.0f - w0;
            x = x * w0 + (N[0] * p[0] + N[1] * p[1] + N[2] * p[2] + N[3]) * w1;
            y = y * w0 + (N[4] * p[0] + N[5] * p[1] + N[6] * p[2] + N[7]) * w1;
            z = z * w0 + (N[8] * p[0] + N[9] * p[1] + N[10] * p[2] + N[11]) * w1;
        }
        v->x = x; v->y = y; v->z = z;
        r_vv_prep(v);
        vfog[i] = r_fog_factor(z);
        /* luz por vertice: normal girada pelo osso direto para o espaco da camera */
        vnx[i] = (M[0] * nx + M[1] * ny + M[2] * nz) * inv_n;
        vny[i] = (M[4] * nx + M[5] * ny + M[6] * nz) * inv_n;
        d = ((M[0] * nx + M[1] * ny + M[2] * nz) * L.x + (M[4] * nx + M[5] * ny + M[6] * nz) * L.y +
             (M[8] * nx + M[9] * ny + M[10] * nz) * L.z) * inv_n;
        vlight[i] = 0.55f + 0.62f * (d > 0.0f ? d : 0.0f);
    }

#ifdef HOST_BUILD
    {
        static int dumped;
        const char *dn = getenv("DUMPMESH");
        if (dn && !dumped && s->ntris == atoi(dn)) {
            FILE *fo = fopen("/tmp/zz/dump.txt", "w");
            int k;
            dumped = 1;
            for (k = 0; k < s->nverts; k++) fprintf(fo, "v %f %f %f\n", vview[k].x, vview[k].y, vview[k].z);
            for (k = 0; k < s->ntris; k++) fprintf(fo, "t %d %d %d\n", s->tris[k * 3], s->tris[k * 3 + 1], s->tris[k * 3 + 2]);
            fclose(fo);
        }
    }
#endif
    for (i = 0; i < s->ntris; i++) {
        int i0 = s->tris[i * 3], i1 = s->tris[i * 3 + 1], i2 = s->tris[i * 3 + 2];
        int fl = s->flags[i];
        VV a0, a1, a2;
        float k0, k1, k2, f;
        Col c, c1, c2;
        if (vview[i0].oc & vview[i1].oc & vview[i2].oc) continue;
        a0 = vview[i0]; a1 = vview[i1]; a2 = vview[i2];
        {
            float e1x = a1.x - a0.x, e1y = a1.y - a0.y, e1z = a1.z - a0.z;
            float e2x = a2.x - a0.x, e2y = a2.y - a0.y, e2z = a2.z - a0.z;
            float cx = e1y * e2z - e1z * e2y, cy = e1z * e2x - e1x * e2z, cz = e1x * e2y - e1y * e2x;
            if (cx * a0.x + cy * a0.y + cz * a0.z <= 0.0f) {
                VV tmp;
                int t2;
                if (!(fl & 2)) continue;
                tmp = a1; a1 = a2; a2 = tmp;      /* face de dois lados: desenha o verso */
                t2 = i1; i1 = i2; i2 = t2;
                cx = -cx; cy = -cy; cz = -cz;
            }
            if (fl & 4) {
                k0 = k1 = k2 = 1.0f;
            } else if (fl & 1) {
                /* face plana: normal em espaco de camera (o produto vetorial sai invertido) */
                float l = sqrtf(cx * cx + cy * cy + cz * cz) + 1e-9f;
                float dd = -(cx * L.x + cy * L.y + cz * L.z) / l;
                k0 = k1 = k2 = 0.55f + 0.62f * (dd > 0.0f ? dd : 0.0f);
            } else {
                k0 = vlight[i0]; k1 = vlight[i1]; k2 = vlight[i2];
            }
        }
        if (s->uv && fit_tint(s, i, look).r < 0.0f) continue;      /* peca que esta aparencia nao usa */
        if ((fl & 64) && s->uv && plat_tex_queue(fit_tex)) {
            /* tecido e couro com textura propria: a luz (e a tinta) modulam a textura, como na VU1 */
            const unsigned short *t0 = s->uv + i0 * 2, *t1 = s->uv + i1 * 2, *t2 = s->uv + i2 * 2;
            Col t = fit_tint(s, i, look);
            Col q0 = col(t.r * k0, t.g * k0, t.b * k0), q1 = col(t.r * k1, t.g * k1, t.b * k1), q2 = col(t.r * k2, t.g * k2, t.b * k2);
            if (amt > 0.0f) { q0 = colmix(q0, tint, amt); q1 = colmix(q1, tint, amt); q2 = colmix(q2, tint, amt); }
            a0.r = q0.r; a0.g = q0.g; a0.b = q0.b; a0.u = t0[0] * (1.0f / 32768.0f); a0.v = t0[1] * (1.0f / 32768.0f);
            a1.r = q1.r; a1.g = q1.g; a1.b = q1.b; a1.u = t1[0] * (1.0f / 32768.0f); a1.v = t1[1] * (1.0f / 32768.0f);
            a2.r = q2.r; a2.g = q2.g; a2.b = q2.b; a2.u = t2[0] * (1.0f / 32768.0f); a2.v = t2[1] * (1.0f / 32768.0f);
            r_tri_view_tex(&a0, &a1, &a2, fit_tex);
            continue;
        }
        c = corner_color(s, i, i0, look);
        if (amt > 0.0f) c = colmix(c, tint, amt);
        if (s->vcol) {
            c1 = corner_color(s, i, i1, look);
            c2 = corner_color(s, i, i2, look);
            if (amt > 0.0f) { c1 = colmix(c1, tint, amt); c2 = colmix(c2, tint, amt); }
        } else c1 = c2 = c;
#ifdef LDN_NOMETAL
        if (0) {
#else
        if ((fl & 32) && !s->nanc) {
#endif
            /* metal: textura de reflexo pela normal (como a VU1); a neblina fica com o GS */
            float ny0 = vny[i0], ny1 = vny[i1], ny2 = vny[i2], nx0 = vnx[i0], nx1 = vnx[i1], nx2 = vnx[i2];
            if (fl & 1) {   /* face plana: a mesma normal nos tres */
                nx1 = nx2 = nx0 = (nx0 + nx1 + nx2) * (1.0f / 3.0f);
                ny1 = ny2 = ny0 = (ny0 + ny1 + ny2) * (1.0f / 3.0f);
            }
            a0.r = c.r * k0; a0.g = c.g * k0; a0.b = c.b * k0; a0.u = 0.5f + 0.5f * nx0; a0.v = 0.5f - 0.5f * ny0;
            a1.r = c1.r * k1; a1.g = c1.g * k1; a1.b = c1.b * k1; a1.u = 0.5f + 0.5f * nx1; a1.v = 0.5f - 0.5f * ny1;
            a2.r = c2.r * k2; a2.g = c2.g * k2; a2.b = c2.b * k2; a2.u = 0.5f + 0.5f * nx2; a2.v = 0.5f - 0.5f * ny2;
            r_tri_view_tex(&a0, &a1, &a2, TX_METAL);
            continue;
        }
        f = vfog[i0];
        a0.r = c.r * k0 + (fog.r - c.r * k0) * f; a0.g = c.g * k0 + (fog.g - c.g * k0) * f; a0.b = c.b * k0 + (fog.b - c.b * k0) * f;
        f = vfog[i1];
        a1.r = c1.r * k1 + (fog.r - c1.r * k1) * f; a1.g = c1.g * k1 + (fog.g - c1.g * k1) * f; a1.b = c1.b * k1 + (fog.b - c1.b * k1) * f;
        f = vfog[i2];
        a2.r = c2.r * k2 + (fog.r - c2.r * k2) * f; a2.g = c2.g * k2 + (fog.g - c2.g * k2) * f; a2.b = c2.b * k2 + (fog.b - c2.b * k2) * f;
        r_tri_view(&a0, &a1, &a2);
    }
}

/* ---------- VU1 ---------- */

typedef struct { const SkinMesh *s; int vu; } VuMap;
static VuMap vumap[192];
static int st_ee, st_full, st_part = -1;
int skin_stat_part(void) { return st_part; }
void skin_stat_reset(void) { st_ee = st_full = 0; }
int skin_stat_ee(void) { return st_ee; }
int skin_stat_full(void) { return st_full; }
static int nvumap;
static const SkinModel *look_model[4];
static SkinLook look_last[4];

static int vu_of(const SkinMesh *s)
{
    int i;
    for (i = 0; i < nvumap; i++) if (vumap[i].s == s) return vumap[i].vu;
    return -1;
}

static Col tri_color(const SkinMesh *s, int i, const SkinLook *look)
{
    Col c = mesh_color(s, i, look);
    return col(clampf(c.r, 0, 255), clampf(c.g, 0, 255), clampf(c.b, 0, 255));
}

static Col vert_color(const SkinMesh *s, int i, int v, const SkinLook *look)
{
    Col c = corner_color(s, i, v, look);
    return col(clampf(c.r, 0, 255), clampf(c.g, 0, 255), clampf(c.b, 0, 255));
}

/* monta a malha da parte na VU1 em duas passadas (sem buffer do tamanho dela): a textura de cada triangulo, depois os vertices */
static int build_vu_mesh(const SkinMesh *s, const SkinLook *look)
{
    int i, k, tex_ok = s->uv && plat_tex0(fit_tex);
    if (!vu1_mesh_begin2(s->ntris)) return -1;
    for (i = 0; i < s->ntris; i++) {
        int fl = s->flags[i], kind = 0;
        if (s->uv && fit_tint(s, i, look).r < 0.0f) continue;
        if ((fl & 64) && tex_ok) kind = vu1_tex_fit(fit_tex);
#ifndef LDN_NOMETAL
        else if (fl & 32) kind = vu1_tex_metal(TX_METAL);
#endif
        vu1_mesh_tri(kind);
    }
    if (!vu1_mesh_layout()) return -1;
    for (i = 0; i < s->ntris; i++) {
        int fl = s->flags[i];
        V3 fn = v3(0, 0, 0);
        Col ft = s->uv ? fit_tint(s, i, look) : col(128.0f, 128.0f, 128.0f), c = s->uv ? ft : tri_color(s, i, look);      /* com u,v a cor e por vertice */
        if (s->uv && ft.r < 0.0f) continue;      /* peca que esta aparencia nao usa */
        if (fl & 1) {
            const float *p0 = s->pos + s->tris[i * 3] * 3, *p1 = s->pos + s->tris[i * 3 + 1] * 3;
            const float *p2 = s->pos + s->tris[i * 3 + 2] * 3;
            fn = v3norm(v3cross(v3(p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]),
                                v3(p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])));
        }
        for (k = 0; k < 3; k++) {
            int v = s->tris[i * 3 + k];
            const float *p = s->pos + v * 3;
            V3 n = fn;
            float amb = 0.55f;
            if (s->vcol) c = vert_color(s, i, v, look);
            if ((fl & 32) && !(fl & 4)) amb = 0.8f;   /* metal: o reflexo ja da o volume; sem breu nas costas */
            if (fl & 4) { n = v3(0, 0, 0); amb = 1.0f; }
            else if (!(fl & 1)) n = v3((float)s->nrm[v * 3] / 127.0f, (float)s->nrm[v * 3 + 1] / 127.0f,
                                       (float)s->nrm[v * 3 + 2] / 127.0f);
            if ((fl & 64) && tex_ok) {   /* roupa com textura propria */
                vu1_mesh_vertex_skin_tex(p[0], p[1], p[2], (float)s->ww[v] / 255.0f, n.x, n.y, n.z, amb,
                                         ft.r, ft.g, ft.b, s->wb[v * 2], s->wb[v * 2 + 1],
                                         s->uv[v * 2] * (1.0f / 32768.0f), s->uv[v * 2 + 1] * (1.0f / 32768.0f), fit_tex);
                continue;
            }
#ifdef LDN_NOMETAL
            if (0)
#else
            if (fl & 32)   /* metal: desenhado com a textura de reflexo */
#endif
                vu1_mesh_vertex_metal(p[0], p[1], p[2], (float)s->ww[v] / 255.0f, n.x, n.y, n.z, amb,
                                      c.r, c.g, c.b, s->wb[v * 2], s->wb[v * 2 + 1], TX_METAL);
            else
                vu1_mesh_vertex(p[0], p[1], p[2], (float)s->ww[v] / 255.0f, n.x, n.y, n.z, amb,
                                c.r, c.g, c.b, s->wb[v * 2], s->wb[v * 2 + 1]);
        }
    }
    return vu1_mesh_end();
}

/* roupa presa a pele na VU1: a malha fica com um osso so (identidade) e o EE so move as
   ancoras e reescreve as posicoes ja no espaco da camera a cada quadro; a VU1 faz o resto */
static int dyn_frame[1024];

static int build_vu_anchored(const SkinMesh *s, const SkinLook *look)
{
    int i, k, id;
    if (s->nverts > MAX_VERTS || s->nanc > MAX_ANC) return -1;
    if (!vu1_mesh_begin(s->ntris * 3)) return -1;
    for (i = 0; i < s->ntris; i++) {
        Col c = tri_color(s, i, look);
        float amb = (s->flags[i] & 4) ? 1.0f : 0.55f;
        for (k = 0; k < 3; k++) vu1_mesh_vertex(0, 0, 0, 1.0f, 0, 0, 0, amb, c.r, c.g, c.b, 0, 0);
    }
    id = vu1_mesh_end();
    if (id >= 1024) return -1;
    if (id >= 0) dyn_frame[id] = -1;
    return id;
}

static int build_any(const SkinMesh *s, const SkinLook *look)
{
    return s->nanc ? build_vu_anchored(s, look) : build_vu_mesh(s, look);
}

static float dyn_p[MAX_VERTS][3], dyn_n[MAX_VERTS][3];

static void update_anchored(const SkinMesh *s, int id, float nscale)
{
    int i;
    pose_anchors(s);
    for (i = 0; i < s->nverts; i++) {
        const unsigned short *a = s->att + i * 3;
        float w0 = (float)s->attw[i * 2] * (1.0f / 255.0f), w1 = (float)s->attw[i * 2 + 1] * (1.0f / 255.0f);
        float w2 = 1.0f - w0 - w1, nx, ny, nz, l, off;
        nx = anc_n[a[0]][0] * w0 + anc_n[a[1]][0] * w1 + anc_n[a[2]][0] * w2;
        ny = anc_n[a[0]][1] * w0 + anc_n[a[1]][1] * w1 + anc_n[a[2]][1] * w2;
        nz = anc_n[a[0]][2] * w0 + anc_n[a[1]][2] * w1 + anc_n[a[2]][2] * w2;
        l = 1.0f / (sqrtf(nx * nx + ny * ny + nz * nz) + 1e-6f);
        nx *= l; ny *= l; nz *= l;
        off = (float)s->aoff[i] * (1.0f / 20000.0f) * nscale;
        dyn_p[i][0] = anc_p[a[0]][0] * w0 + anc_p[a[1]][0] * w1 + anc_p[a[2]][0] * w2 + nx * off;
        dyn_p[i][1] = anc_p[a[0]][1] * w0 + anc_p[a[1]][1] * w1 + anc_p[a[2]][1] * w2 + ny * off;
        dyn_p[i][2] = anc_p[a[0]][2] * w0 + anc_p[a[1]][2] * w1 + anc_p[a[2]][2] * w2 + nz * off;
        dyn_n[i][0] = nx; dyn_n[i][1] = ny; dyn_n[i][2] = nz;
    }
    vu1_mesh_set_positions(id, s->tris, s->flags, (const float (*)[3])dyn_p, (const float (*)[3])dyn_n);
}

/* malha da VU1 da parte; as marcadas como pendentes (-2) sao montadas no primeiro uso. Uma que nao coube tenta de novo de
   tempos em tempos (~4 s): sem ela o EE desenha a parte sozinho, bem mais devagar */
static int vu_need(const SkinMesh *s, const SkinLook *look)
{
    int i;
    for (i = 0; i < nvumap; i++)
        if (vumap[i].s == s) {
            if (vumap[i].vu == -2 || (vumap[i].vu == -1 && (vu1_frame_id() & 127) == 0)) vumap[i].vu = build_any(s, look);
            return vumap[i].vu;
        }
    return -1;
}

/* registra as partes sem montar: so ocupam memoria as que aparecerem (o genero escolhido,
   o equipamento usado) */
void skin_vu_prepare_lazy(const SkinModel *m, const SkinLook *look)
{
    int k, l, slot;
    if (!vu1_ready()) return;
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            if (vu_of(s) != -1 || nvumap >= 192) continue;
            vumap[nvumap].s = s;
            vumap[nvumap].vu = -2;
            nvumap++;
        }
    if (look) {
        for (slot = 0; slot < 4 && look_model[slot] && look_model[slot] != m; slot++) {}
        if (slot < 4) { look_model[slot] = m; look_last[slot] = *look; }
    }
}

void skin_vu_prepare(const SkinModel *m, const SkinLook *look)
{
    int k, l, slot;
    if (!vu1_ready()) return;
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            if (vu_of(s) >= 0 || nvumap >= 192) continue;
            vumap[nvumap].s = s;
            vumap[nvumap].vu = build_any(s, look);
            nvumap++;
        }
    if (look) {
        for (slot = 0; slot < 4 && look_model[slot] && look_model[slot] != m; slot++) {}
        if (slot < 4) { look_model[slot] = m; look_last[slot] = *look; }
    }
}

/* libera as malhas da VU1 das partes fora de keep (equipamento que saiu); voltam a ser montadas no uso.
   Partes que nao couberam antes tentam de novo, agora com a memoria liberada. */
void skin_vu_release(const SkinModel *m, unsigned keep)
{
    int k, l, i;
    for (k = 0; k < m->nparts && k < 32; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            for (i = 0; i < nvumap; i++) {
                if (vumap[i].s != s) continue;
                if (!(keep & (1u << k)) && vumap[i].vu >= 0) {
                    vu1_mesh_free(vumap[i].vu);
                    vumap[i].vu = -2;
                } else if (vumap[i].vu == -1) vumap[i].vu = -2;
                break;
            }
        }
}

void skin_set_part(const SkinModel *m, int part, const SkinMesh *l0, const SkinMesh *l1)
{
    SkinPart *pt = (SkinPart *)&m->parts[part];   /* as tabelas de partes dos herois nao sao const */
    const SkinMesh *nw[2];
    int l, i;
    nw[0] = l0; nw[1] = l1;
    for (l = 0; l < 2; l++) {
        const SkinMesh *old = pt->lod[l];
        if (old == nw[l]) continue;
        pt->lod[l] = nw[l];
        if (l == 1 && nw[1] == nw[0]) continue;
        if (vu_of(nw[l]) != -1) continue;             /* a nova ja esta registrada */
        for (i = 0; i < nvumap; i++)
            if (vumap[i].s == old) {
                if (vumap[i].vu >= 0) vu1_mesh_free(vumap[i].vu);
                vumap[i].s = nw[l];
                vumap[i].vu = -2;
                break;
            }
        if (i == nvumap && nvumap < 192) {
            vumap[nvumap].s = nw[l];
            vumap[nvumap].vu = -2;
            nvumap++;
        }
    }
}

static void vu_recolor(const SkinModel *m, const SkinLook *look)
{
    int k, l, i, slot;
    for (slot = 0; slot < 4; slot++) if (look_model[slot] == m) break;
    if (slot == 4 || !memcmp(&look_last[slot], look, sizeof(SkinLook))) return;
    look_last[slot] = *look;
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            int vu = vu_of(s);
            if (vu < 0) continue;
            if (s->uv) {      /* lotes de textura e de cor misturados: remonta (so quando muda o tom de pele) */
                if (l == 1 && s == m->parts[k].lod[0]) continue;
                vu1_mesh_free(vu);
                for (i = 0; i < nvumap; i++) if (vumap[i].s == s) vumap[i].vu = build_any(s, look);
                continue;
            }
            for (i = 0; i < s->ntris; i++) {
                if (s->vcol) {
                    int kk;
                    if (!(s->flags[i] & (8 | 16))) continue;     /* cor pintada: nao depende da aparencia */
                    for (kk = 0; kk < 3; kk++) {
                        Col c = vert_color(s, i, s->tris[i * 3 + kk], look);
                        vu1_mesh_set_color(vu, i * 3 + kk, c.r, c.g, c.b);
                    }
                } else {
                    Col c = tri_color(s, i, look);
                    vu1_mesh_set_color(vu, i * 3, c.r, c.g, c.b);
                    vu1_mesh_set_color(vu, i * 3 + 1, c.r, c.g, c.b);
                    vu1_mesh_set_color(vu, i * 3 + 2, c.r, c.g, c.b);
                }
            }
        }
}

/* aparencias fixas (moradores): malhas proprias na VU1, cada uma ja com suas cores.
   As malhas so existem perto do jogador (skin_variant_stream): cada vila monta as dos seus moradores
   quando ele chega e solta quando ele vai embora, entao cabem moradores em todas as vilas */
#define MAX_VARIANTS 26
typedef struct {
    const SkinModel *m;
    SkinLook look;
    Col pal[7];
    unsigned parts;
    int fit;                     /* parte com malhas proprias (roupa com textura), -1 = nenhuma */
    const SkinMesh *fitm[2];     /* perto, longe */
    const void *fitt;            /* imagem dela */
    short vu[32][2];
    int built;                   /* bit 0: malhas de perto prontas; bit 1: as de longe */
    int miss;                    /* faltou memoria para alguma: tenta de novo de tempos em tempos */
} Variant;
static Variant variants[MAX_VARIANTS];
static int nvariants;

static const SkinMesh *var_mesh(const Variant *v, int k, int l) { return k == v->fit ? v->fitm[l] : v->m->parts[k].lod[l]; }

int skin_variant(const SkinModel *m, const SkinLook *look, unsigned parts)
{
    Variant *v;
    int k, l;
    if (nvariants >= MAX_VARIANTS || m->nparts > 32) return -1;
    v = &variants[nvariants];
    v->m = m;
    v->look = *look;
    if (look->armor) { memcpy(v->pal, look->armor, sizeof(v->pal)); v->look.armor = v->pal; }
    v->parts = parts;
    v->built = 0;
    v->fit = -1;
    for (k = 0; k < 32; k++) v->vu[k][0] = v->vu[k][1] = -1;
    (void)l;
    return nvariants++;
}

void skin_variant_wear(int vi, int part, const SkinMesh *near_, const SkinMesh *far_, const void *tex)
{
    Variant *v;
    if (vi < 0 || vi >= nvariants) return;
    v = &variants[vi];
    v->fit = part; v->fitm[0] = near_; v->fitm[1] = far_; v->fitt = tex;
    v->parts |= 1u << part;
}

const void *skin_variant_tex(int vi) { return vi >= 0 && vi < nvariants && variants[vi].fit >= 0 ? variants[vi].fitt : 0; }

/* o que da aparencia muda as cores desta malha: 1 pele, 2 cabelo, 4 roupa (armor e under) */
static int mesh_uses(const SkinMesh *s)
{
    int i, u = 0;
    if (s->reg) u |= s->uv ? 4 : 7;
    for (i = 0; i < s->ntris; i++) {
        if (s->flags[i] & 16) u |= 2;
        else if (s->flags[i] & 8) u |= 1;
    }
    return u;
}

/* malha igual ja montada por outra aparencia (mesma malha e mesmas cores que contam nela): boca e cilios de todos,
   cabeca de quem tem o mesmo tom de pele, o guarda com a espada na mao ou na bainha... fica uma vez so na memoria */
static int variant_twin(const Variant *v, int k, int l)
{
    const SkinMesh *s = var_mesh(v, k, l);
    int i, u = -1;
    for (i = 0; i < nvariants; i++) {
        const Variant *o = &variants[i];
        if (o == v || !o->built || o->vu[k][l] < 0 || var_mesh(o, k, l) != s) continue;
        if (u < 0) u = mesh_uses(s);
        if ((u & 1) && memcmp(&o->look.skin, &v->look.skin, sizeof(Col))) continue;
        if ((u & 2) && memcmp(&o->look.hair, &v->look.hair, sizeof(Col))) continue;
        if ((u & 4) && (!o->look.armor != !v->look.armor || (v->look.armor && memcmp(o->pal, v->pal, sizeof(v->pal))) ||
                        memcmp(&o->look.under, &v->look.under, sizeof(Col)))) continue;
        return o->vu[k][l];
    }
    return -1;
}

/* alguma outra aparencia montada ainda usa a malha id? */
static int variant_shared(const Variant *v, int id)
{
    int i, k;
    for (i = 0; i < nvariants; i++) {
        const Variant *o = &variants[i];
        if (o == v || !o->built) continue;
        for (k = 0; k < 32; k++) if (o->vu[k][0] == id || o->vu[k][1] == id) return 1;
    }
    return 0;
}

/* malhas da aparencia: want = 0 solta tudo, 1 so a versao de longe, 2 a de longe e a de perto. Monta um nivel por chamada
   (devolve 1 se montou agora) e solta o que passou do pedido */
static int variant_build_part(Variant *v, int k, int l)
{
    int id;
    if (!(v->parts & (1u << k)) || !vu1_ready()) return -1;
    if (v->vu[k][1 - l] >= 0 && var_mesh(v, k, 1) == var_mesh(v, k, 0)) return v->vu[k][1 - l];   /* peca pequena: um nivel so */
    id = variant_twin(v, k, l);
    if (id < 0) {
        fit_tex = l ? TX_NPCFAR : TX_NPC;
        id = build_any(var_mesh(v, k, l), &v->look);
        fit_tex = TX_OUTFIT;
        if (id < 0) v->miss = 1;
    }
    return id;
}

int skin_variant_stream(int vi, int want)
{
    Variant *v;
    int k, l, need = want >= 2 ? 3 : want ? 2 : 0;        /* bit 0: perto; bit 1: longe */
    if (vi < 0 || vi >= nvariants) return 0;
    v = &variants[vi];
    for (l = 0; l < 2; l++) {
        if (!(v->built & ~need & (1 << l))) continue;
        for (k = 0; k < 32; k++) {
            int id = v->vu[k][l];
            v->vu[k][l] = -1;
            /* peca de um nivel so fica enquanto o outro nivel existir; a que outra aparencia usa tambem */
            if (id >= 0 && id != v->vu[k][1 - l] && !variant_shared(v, id)) vu1_mesh_free(id);
        }
        v->built &= ~(1 << l);
    }
    for (l = 1; l >= 0; l--) {
        if (!(need & (1 << l)) || (v->built & (1 << l))) continue;
        for (k = 0; k < v->m->nparts && k < 32; k++) v->vu[k][l] = (short)variant_build_part(v, k, l);
        v->built |= 1 << l;
        return 1;
    }
    if (v->miss && v->built && (vu1_frame_id() + vi * 5) % 128 == 0) {
        v->miss = 0;
        for (l = 0; l < 2; l++)
            for (k = 0; k < v->m->nparts && k < 32; k++)
                if ((v->built & (1 << l)) && v->vu[k][l] < 0) v->vu[k][l] = (short)variant_build_part(v, k, l);
        return 1;
    }
    return 0;
}

int skin_variant_ready(int vi) { return vi >= 0 && vi < nvariants && variants[vi].built != 0; }
/* 0 nada montado, 1 so longe, 2 perto e longe */
int skin_variant_level(int vi) { return !skin_variant_ready(vi) ? 0 : (variants[vi].built & 1) ? 2 : 1; }

const SkinModel *skin_variant_model(int v) { return variants[v].m; }
static void draw_common(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
                        Col tint, float amt, unsigned parts, const SkinLook *look, const Variant *var);
void skin_draw_variant_hide(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide)
{
    const Variant *var = &variants[v];
    draw_common(var->m, a, pos, yaw, scale, col(0, 0, 0), 0.0f, var->parts & ~hide, &var->look, var);
}

/* mandibula: osso dela = cabeca * giro em torno do eixo x na articulacao (abre o queixo para baixo) */
static void apply_jaw(const SkinModel *m, float open)
{
    const float *H = bm[6], *p = m->jaw;
    float *J = bm[(int)m->jaw[3]];
    float th = open * 0.16f, c = cosf(th), s = sinf(th);
    float ty = p[1] - (c * p[1] - s * p[2]), tz = p[2] - (s * p[1] + c * p[2]);   /* t = p - R p */
    int r;
    for (r = 0; r < 3; r++) {
        const float *h = H + r * 4;
        J[r * 4 + 0] = h[0];
        J[r * 4 + 1] = h[1] * c + h[2] * s;
        J[r * 4 + 2] = -h[1] * s + h[2] * c;
        J[r * 4 + 3] = h[1] * ty + h[2] * tz + h[3];
    }
}

static void draw_common(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
                        Col tint, float amt, unsigned parts, const SkinLook *look, const Variant *var)
{
    float cy = cosf(yaw), sy = sinf(yaw), V[12], W[12], C[12];
    int lod = r_view_dist(pos) > LOD_FAR * scale ? 1 : 0, k, b;
    if (var && !(var->built & (1 << lod)) && var->built) lod = !lod;     /* a de perto ainda nao foi montada: usa a de longe */
#define PART(k) (var ? var_mesh(var, k, lod) : m->parts[k].lod[lod])
    if (m->nbones > MAX_BONES) return;
    fit_tex = !var ? TX_OUTFIT : lod ? TX_NPCFAR : TX_NPC;
    pose(m, a);
    if (m->jaw) apply_jaw(m, a->jaw);
    /* camera * (posicao, giro, escala) * osso */
    r_view_matrix(V);
    W[0] = cy * scale;  W[1] = 0;     W[2] = sy * scale;  W[3] = pos.x;
    W[4] = 0;           W[5] = scale; W[6] = 0;           W[7] = pos.y;
    W[8] = -sy * scale; W[9] = 0;     W[10] = cy * scale; W[11] = pos.z;
    mul34(C, V, W);
    for (b = 0; b < m->nbones; b++) mul34(bv[b], C, bm[b]);

    /* VU1, mesmo colado na camera: ela larga sozinha as faces que passam por tras dela (recortar o corpo inteiro no EE levava 6 ms
       quando um morador parava ao lado da camera). Cada parte sem malha pronta vai pelo EE */
    if (vu1_active()) {
        static const float ident[1][12] = { { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 } };
        int id[32], fid = vu1_frame_id(), nvu = 0, ndyn = 0;
        if (look && !var) vu_recolor(m, look);
        for (k = 0; k < m->nparts && k < 32; k++) {
            const SkinMesh *s = PART(k);
            id[k] = -1;
            if (!(parts & (1u << k))) continue;
            id[k] = var ? var->vu[k][lod] : vu_need(s, look);
            if (id[k] >= 0 && s->nanc) {
                if (dyn_frame[id[k]] == fid) id[k] = -1;   /* ja usada neste quadro por outro */
                else ndyn++;
            } else if (id[k] >= 0) nvu++;
        }
        if (nvu) {
            if (var && var->fit >= 0 && id[var->fit] >= 0) plat_outfit_npc(var->fitt, lod);
            vu1_begin_skinned((const float (*)[12])bv, m->nbones, 0.62f / scale, tint.r, tint.g, tint.b, amt);
            for (k = 0; k < m->nparts && k < 32; k++)
                if (id[k] >= 0 && !PART(k)->nanc) vu1_draw_skinned(id[k]);
        }
        if (ndyn) {
            vu1_begin_skinned(ident, 1, 0.62f, tint.r, tint.g, tint.b, amt);
            for (k = 0; k < m->nparts && k < 32; k++) {
                const SkinMesh *s = PART(k);
                if (id[k] < 0 || !s->nanc) continue;
                update_anchored(s, id[k], scale);
                dyn_frame[id[k]] = fid;
                vu1_draw_skinned(id[k]);
            }
        }
        for (k = 0; k < m->nparts; k++)
            if ((parts & (1u << k)) && (k >= 32 || id[k] < 0)) {
                st_ee++;
                st_part = k;
                draw_mesh(PART(k), scale, tint, amt, look);
            }
        fit_tex = TX_OUTFIT;
        return;
    }
    st_full++;
#ifdef HOST_BUILD
    if (var && var->fit >= 0) plat_outfit_npc(var->fitt, lod);      /* no PC tudo passa por aqui */
#endif
    for (k = 0; k < m->nparts; k++)
        if (parts & (1u << k))
            draw_mesh(PART(k), scale, tint, amt, look);
    fit_tex = TX_OUTFIT;
#undef PART
}

void skin_draw(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
               Col tint, float amt, unsigned parts, const SkinLook *look)
{
    draw_common(m, a, pos, yaw, scale, tint, amt, parts, look, 0);
}

void skin_draw_variant(int v, const SkinAnim *a, V3 pos, float yaw, float scale)
{
    const Variant *var = &variants[v];
    draw_common(var->m, a, pos, yaw, scale, col(0, 0, 0), 0.0f, var->parts, &var->look, var);
}


V3 skin_anchor(const SkinModel *m, const SkinAnim *a, int idx, V3 pos, float yaw, float scale)
{
    const SkinAnchor *an = &m->anchors[idx];
    float cy = cosf(yaw), sy = sinf(yaw);
    V3 q;
    pose(m, a);
    q = v3scale(xform(an->bone, an->p), scale);
    return v3(pos.x + q.x * cy + q.z * sy, pos.y + q.y, pos.z - q.x * sy + q.z * cy);
}

void skin_bone_frame(const SkinModel *m, const SkinAnim *a, int bone, V3 pos, float yaw, float scale, float out[12])
{
    /* out: 3x4 por linha (como os ossos), ja com o giro, a escala e a posicao do personagem */
    float cy = cosf(yaw), sy = sinf(yaw);
    const float *M;
    int c;
    pose(m, a);
    M = bm[bone];
    for (c = 0; c < 4; c++) {
        float x = M[c] * scale, y = M[4 + c] * scale, z = M[8 + c] * scale;
        out[c] = x * cy + z * sy;
        out[4 + c] = y;
        out[8 + c] = -x * sy + z * cy;
    }
    out[3] += pos.x; out[7] += pos.y; out[11] += pos.z;
}

void skin_anchors(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale, V3 out[ANC_COUNT])
{
    float cy = cosf(yaw), sy = sinf(yaw);
    int i;
    pose(m, a);
    for (i = 0; i < ANC_COUNT; i++) {
        const SkinAnchor *an = &m->anchors[i];
        V3 q = v3scale(xform(an->bone, an->p), scale);
        out[i] = v3(pos.x + q.x * cy + q.z * sy, pos.y + q.y, pos.z - q.x * sy + q.z * cy);
    }
}
