/* Lendas do Norte - animacao por esqueleto (skinning) no EE */
#include "skin.h"
#include "tex.h"
#include <stdio.h>
#include <stdlib.h>
#include "render.h"
#include "vu1.h"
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
    if (c->loop) { while (a->t >= len) a->t -= len; }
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


/* quat (x,y,z,w) da parte de rotacao da matriz 3x4 (linhas) */
static void mat_quat(const float *m, float *q)
{
    float tr = m[0] + m[5] + m[10], s;
    if (tr > 0.0f) {
        s = sqrtf(tr + 1.0f) * 2.0f;
        q[3] = 0.25f * s; q[0] = (m[9] - m[6]) / s;
        q[1] = (m[2] - m[8]) / s; q[2] = (m[4] - m[1]) / s;
    } else if (m[0] > m[5] && m[0] > m[10]) {
        s = sqrtf(1.0f + m[0] - m[5] - m[10]) * 2.0f;
        q[3] = (m[9] - m[6]) / s; q[0] = 0.25f * s;
        q[1] = (m[1] + m[4]) / s; q[2] = (m[2] + m[8]) / s;
    } else if (m[5] > m[10]) {
        s = sqrtf(1.0f + m[5] - m[0] - m[10]) * 2.0f;
        q[3] = (m[2] - m[8]) / s; q[0] = (m[1] + m[4]) / s;
        q[1] = 0.25f * s; q[2] = (m[6] + m[9]) / s;
    } else {
        s = sqrtf(1.0f + m[10] - m[0] - m[5]) * 2.0f;
        q[3] = (m[4] - m[1]) / s; q[0] = (m[2] + m[8]) / s;
        q[1] = (m[6] + m[9]) / s; q[2] = 0.25f * s;
    }
}

static void quat_mat(const float *q, float *m)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    m[0] = 1 - 2 * (y * y + z * z); m[1] = 2 * (x * y - z * w);     m[2] = 2 * (x * z + y * w);
    m[4] = 2 * (x * y + z * w);     m[5] = 1 - 2 * (x * x + z * z); m[6] = 2 * (y * z - x * w);
    m[8] = 2 * (x * z - y * w);     m[9] = 2 * (y * z + x * w);     m[10] = 1 - 2 * (x * x + y * y);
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
    /* rotacao por slerp entre quadros: interpolar a matriz direto esmaga
       o membro quando ele gira rapido (rastro perto das maos no golpe) */
    for (b = 0; b < m->nbones; b++) {
        float ma[12], mb[12], v[12], qa[4], qb[4], q[4], d, th, s0, s1;
        for (i = 0; i < 12; i++) {
            ma[i] = (float)A[b * 12 + i] * qs[i];
            mb[i] = (float)B[b * 12 + i] * qs[i];
        }
        mat_quat(ma, qa);
        mat_quat(mb, qb);
        d = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
        if (d < 0.0f) { d = -d; for (i = 0; i < 4; i++) qb[i] = -qb[i]; }
        if (d > 0.9995f) {
            for (i = 0; i < 4; i++) q[i] = qa[i] + (qb[i] - qa[i]) * k;
            d = 1.0f / (sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]) + 1e-9f);
            for (i = 0; i < 4; i++) q[i] *= d;
        } else {
            th = acosf(d);
            s0 = sinf((1.0f - k) * th) / sinf(th);
            s1 = sinf(k * th) / sinf(th);
            for (i = 0; i < 4; i++) q[i] = qa[i] * s0 + qb[i] * s1;
        }
        quat_mat(q, v);
        for (i = 0; i < 3; i++)
            v[i * 4 + 3] = ma[i * 4 + 3] + (mb[i * 4 + 3] - ma[i * 4 + 3]) * k;
        if (w >= 1.0f) {
            for (i = 0; i < 12; i++) bm[b][i] = v[i];
        } else {
            /* mistura entre clipes tambem por slerp: linear esmaga o
               membro (sacar/guardar a espada ficava deformado) */
            float qc[4], qd[4];
            mat_quat(bm[b], qc);
            mat_quat(v, qd);
            d = qc[0] * qd[0] + qc[1] * qd[1] + qc[2] * qd[2] + qc[3] * qd[3];
            if (d < 0.0f) { d = -d; for (i = 0; i < 4; i++) qd[i] = -qd[i]; }
            if (d > 0.9995f) {
                for (i = 0; i < 4; i++) q[i] = qc[i] + (qd[i] - qc[i]) * w;
                d = 1.0f / (sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]) + 1e-9f);
                for (i = 0; i < 4; i++) q[i] *= d;
            } else {
                th = acosf(d);
                s0 = sinf((1.0f - w) * th) / sinf(th);
                s1 = sinf(w * th) / sinf(th);
                for (i = 0; i < 4; i++) q[i] = qc[i] * s0 + qd[i] * s1;
            }
            {
                float tr[3];
                for (i = 0; i < 3; i++)
                    tr[i] = bm[b][i * 4 + 3] + (v[i * 4 + 3] - bm[b][i * 4 + 3]) * w;
                quat_mat(q, bm[b]);
                for (i = 0; i < 3; i++) bm[b][i * 4 + 3] = tr[i];
            }
        }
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
    Col c = col(s->cols[i * 3], s->cols[i * 3 + 1], s->cols[i * 3 + 2]);
    int fl = s->flags[i];
    if (!look) return c;
    if (s->reg && s->reg[i]) {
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
        Col c;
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
        c = mesh_color(s, i, look);
        if (amt > 0.0f) c = colmix(c, tint, amt);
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
            a1.r = c.r * k1; a1.g = c.g * k1; a1.b = c.b * k1; a1.u = 0.5f + 0.5f * nx1; a1.v = 0.5f - 0.5f * ny1;
            a2.r = c.r * k2; a2.g = c.g * k2; a2.b = c.b * k2; a2.u = 0.5f + 0.5f * nx2; a2.v = 0.5f - 0.5f * ny2;
            r_tri_view_tex(&a0, &a1, &a2, TX_METAL);
            continue;
        }
        f = vfog[i0];
        a0.r = c.r * k0 + (fog.r - c.r * k0) * f; a0.g = c.g * k0 + (fog.g - c.g * k0) * f; a0.b = c.b * k0 + (fog.b - c.b * k0) * f;
        f = vfog[i1];
        a1.r = c.r * k1 + (fog.r - c.r * k1) * f; a1.g = c.g * k1 + (fog.g - c.g * k1) * f; a1.b = c.b * k1 + (fog.b - c.b * k1) * f;
        f = vfog[i2];
        a2.r = c.r * k2 + (fog.r - c.r * k2) * f; a2.g = c.g * k2 + (fog.g - c.g * k2) * f; a2.b = c.b * k2 + (fog.b - c.b * k2) * f;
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

static int build_vu_mesh(const SkinMesh *s, const SkinLook *look)
{
    int i, k;
    if (!vu1_mesh_begin(s->ntris * 3)) return -1;
    for (i = 0; i < s->ntris; i++) {
        int fl = s->flags[i];
        V3 fn = v3(0, 0, 0);
        Col c = tri_color(s, i, look);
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
            if ((fl & 32) && !(fl & 4)) amb = 0.8f;   /* metal: o reflexo ja da o volume; sem breu nas costas */
            if (fl & 4) { n = v3(0, 0, 0); amb = 1.0f; }
            else if (!(fl & 1)) n = v3((float)s->nrm[v * 3] / 127.0f, (float)s->nrm[v * 3 + 1] / 127.0f,
                                       (float)s->nrm[v * 3 + 2] / 127.0f);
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

/* malha da VU1 da parte; as marcadas como pendentes (-2) sao montadas no primeiro uso */
static int vu_need(const SkinMesh *s, const SkinLook *look)
{
    int i;
    for (i = 0; i < nvumap; i++)
        if (vumap[i].s == s) {
            if (vumap[i].vu == -2) vumap[i].vu = build_any(s, look);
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
            for (i = 0; i < s->ntris; i++) {
                Col c = tri_color(s, i, look);
                vu1_mesh_set_color(vu, i * 3, c.r, c.g, c.b);
                vu1_mesh_set_color(vu, i * 3 + 1, c.r, c.g, c.b);
                vu1_mesh_set_color(vu, i * 3 + 2, c.r, c.g, c.b);
            }
        }
}

/* aparencias fixas (moradores): malhas proprias na VU1, cada uma ja com suas cores */
#define MAX_VARIANTS 8
typedef struct {
    const SkinModel *m;
    SkinLook look;
    Col pal[7];
    unsigned parts;
    short vu[32][2];
} Variant;
static Variant variants[MAX_VARIANTS];
static int nvariants;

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
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            v->vu[k][l] = (short)((parts & (1u << k)) && vu1_ready() ? build_any(s, &v->look) : -1);
        }
    return nvariants++;
}

const SkinModel *skin_variant_model(int v) { return variants[v].m; }
static void draw_common(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
                        Col tint, float amt, unsigned parts, const SkinLook *look, const Variant *var);
void skin_draw_variant_hide(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide)
{
    const Variant *var = &variants[v];
    draw_common(var->m, a, pos, yaw, scale, col(0, 0, 0), 0.0f, var->parts & ~hide, &var->look, var);
}

static void draw_common(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
                        Col tint, float amt, unsigned parts, const SkinLook *look, const Variant *var)
{
    float cy = cosf(yaw), sy = sinf(yaw), V[12], W[12], C[12];
    int lod = r_view_dist(pos) > LOD_FAR * scale ? 1 : 0, k, b;
    if (m->nbones > MAX_BONES) return;
    pose(m, a);
    /* camera * (posicao, giro, escala) * osso */
    r_view_matrix(V);
    W[0] = cy * scale;  W[1] = 0;     W[2] = sy * scale;  W[3] = pos.x;
    W[4] = 0;           W[5] = scale; W[6] = 0;           W[7] = pos.y;
    W[8] = -sy * scale; W[9] = 0;     W[10] = cy * scale; W[11] = pos.z;
    mul34(C, V, W);
    for (b = 0; b < m->nbones; b++) mul34(bv[b], C, bm[b]);

    /* VU1: longe o bastante da camera; cada parte sem malha pronta vai pelo EE */
    if (vu1_active() && r_view_dist(pos) > 0.5f * scale) {
        static const float ident[1][12] = { { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 } };
        int id[32], fid = vu1_frame_id(), nvu = 0, ndyn = 0;
        for (k = 0; k < m->nparts && k < 32; k++) {
            const SkinMesh *s = m->parts[k].lod[lod];
            id[k] = -1;
            if (!(parts & (1u << k))) continue;
            id[k] = var ? var->vu[k][lod] : vu_need(s, look);
            if (id[k] >= 0 && s->nanc) {
                if (dyn_frame[id[k]] == fid) id[k] = -1;   /* ja usada neste quadro por outro */
                else ndyn++;
            } else if (id[k] >= 0) nvu++;
        }
        if (look && !var && (nvu || ndyn)) vu_recolor(m, look);
        if (nvu) {
            vu1_begin_skinned((const float (*)[12])bv, m->nbones, 0.62f / scale, tint.r, tint.g, tint.b, amt);
            for (k = 0; k < m->nparts && k < 32; k++)
                if (id[k] >= 0 && !m->parts[k].lod[lod]->nanc) vu1_draw_skinned(id[k]);
        }
        if (ndyn) {
            vu1_begin_skinned(ident, 1, 0.62f, tint.r, tint.g, tint.b, amt);
            for (k = 0; k < m->nparts && k < 32; k++) {
                const SkinMesh *s = m->parts[k].lod[lod];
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
                draw_mesh(m->parts[k].lod[lod], scale, tint, amt, look);
            }
        return;
    }
    st_full++;
    for (k = 0; k < m->nparts; k++)
        if (parts & (1u << k))
            draw_mesh(m->parts[k].lod[lod], scale, tint, amt, look);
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
