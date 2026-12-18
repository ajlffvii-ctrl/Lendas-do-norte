/* Lendas do Norte - animacao por esqueleto (skinning) no EE */
#include "skin.h"
#include "render.h"

#define MAX_BONES 72
#define MAX_VERTS 2400
#define LOD_FAR   10.0f

static float bm[MAX_BONES][12];
static V3 wpos[MAX_VERTS];
static float vlight[MAX_VERTS];
static VV vview[MAX_VERTS];

void skin_init(SkinAnim *a, int clip)
{
    a->clip = a->prev = clip;
    a->t = a->prev_t = 0.0f;
    a->blend = 1.0f;
    a->speed = 1.0f;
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

/* amostra o clipe no tempo t e mistura em bm com peso w (w=1 substitui) */
static void sample(const SkinModel *m, int clip, float t, float w)
{
    const SkinClip *c = &m->clips[clip];
    float f = t * c->fps, k;
    int f0 = (int)f, f1, b, i;
    const float *A, *B;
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
            float v = A[b * 12 + i] + (B[b * 12 + i] - A[b * 12 + i]) * k;
            bm[b][i] = w >= 1.0f ? v : bm[b][i] + (v - bm[b][i]) * w;
        }
}

static void pose(const SkinModel *m, const SkinAnim *a)
{
    if (a->blend < 1.0f) {
        sample(m, a->prev, a->prev_t, 1.0f);
        sample(m, a->clip, a->t, a->blend);
    } else sample(m, a->clip, a->t, 1.0f);
}

static V3 xform(int b, const float *p)
{
    const float *M = bm[b];
    return v3(M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3],
              M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7],
              M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11]);
}

static void draw_mesh(const SkinMesh *s, V3 pos, float cy, float sy, float scale,
                      Col tint, float amt, const SkinLook *look)
{
    int i;
    V3 sun = v3norm(v3(0.45f, 0.8f, -0.35f));
    if (s->nverts > MAX_VERTS) return;

    for (i = 0; i < s->nverts; i++) {
        const float *p = s->pos + i * 3;
        int b0 = s->wb[i * 2], b1 = s->wb[i * 2 + 1];
        float w0 = (float)s->ww[i] * (1.0f / 255.0f), d;
        const float *M = bm[b0];
        float nx = (float)s->nrm[i * 3], ny = (float)s->nrm[i * 3 + 1], nz = (float)s->nrm[i * 3 + 2];
        V3 q = xform(b0, p), w, n;
        if (b1 != b0 && w0 < 0.995f) {
            V3 q1 = xform(b1, p);
            q = v3add(v3scale(q, w0), v3scale(q1, 1.0f - w0));
        }
        q = v3scale(q, scale);
        w = v3(pos.x + q.x * cy + q.z * sy, pos.y + q.y, pos.z - q.x * sy + q.z * cy);
        wpos[i] = w;
        q = r_to_view(w);
        vview[i].x = q.x; vview[i].y = q.y; vview[i].z = q.z;
        /* normal girada pelo osso principal e pelo giro do personagem; luz por vertice */
        n = v3(M[0] * nx + M[1] * ny + M[2] * nz, M[4] * nx + M[5] * ny + M[6] * nz, M[8] * nx + M[9] * ny + M[10] * nz);
        n = v3(n.x * cy + n.z * sy, n.y, -n.x * sy + n.z * cy);
        d = v3dot(n, sun) / (v3len(n) + 1e-6f);
        if (d < 0) d = 0;
        vlight[i] = 0.55f + 0.62f * d;
    }

    for (i = 0; i < s->ntris; i++) {
        int i0 = s->tris[i * 3], i1 = s->tris[i * 3 + 1], i2 = s->tris[i * 3 + 2];
        int fl = s->flags[i];
        VV a0 = vview[i0], a1 = vview[i1], a2 = vview[i2], tmp;
        float k0, k1, k2;
        Col c = col(s->cols[i * 3], s->cols[i * 3 + 1], s->cols[i * 3 + 2]), f;
        {
            V3 e1 = v3(a1.x - a0.x, a1.y - a0.y, a1.z - a0.z), e2 = v3(a2.x - a0.x, a2.y - a0.y, a2.z - a0.z);
            V3 nn = v3cross(e1, e2);
            if (nn.x * a0.x + nn.y * a0.y + nn.z * a0.z <= 0.0f) {
                if (!(fl & 2)) continue;
                tmp = a1; a1 = a2; a2 = tmp;      /* face de dois lados: desenha o verso */
                { int t2 = i1; i1 = i2; i2 = t2; }
            }
        }
        if (look) {
            if (fl & 16) c = col(look->hair.r * c.r * (1.0f / 150.0f), look->hair.g * c.g * (1.0f / 150.0f),
                                 look->hair.b * c.b * (1.0f / 150.0f));
            else if (fl & 8) c = col(c.r * look->skin.r, c.g * look->skin.g, c.b * look->skin.b);
        }
        if (amt > 0.0f) c = colmix(c, tint, amt);
        if (fl & 4) {
            k0 = k1 = k2 = 1.0f;
        } else if (fl & 1) {
            V3 n = v3norm(v3cross(v3sub(wpos[i1], wpos[i0]), v3sub(wpos[i2], wpos[i0])));
            float d = v3dot(n, sun);
            if (d < 0) d = 0;
            k0 = k1 = k2 = 0.55f + 0.62f * d;
        } else {
            k0 = vlight[i0]; k1 = vlight[i1]; k2 = vlight[i2];
        }
        f = r_apply_fog(colscale(c, k0), a0.z); a0.r = f.r; a0.g = f.g; a0.b = f.b;
        f = r_apply_fog(colscale(c, k1), a1.z); a1.r = f.r; a1.g = f.g; a1.b = f.b;
        f = r_apply_fog(colscale(c, k2), a2.z); a2.r = f.r; a2.g = f.g; a2.b = f.b;
        r_tri_view(&a0, &a1, &a2);
    }
}

void skin_draw(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
               Col tint, float amt, unsigned parts, const SkinLook *look)
{
    float cy = cosf(yaw), sy = sinf(yaw);
    int lod = r_view_dist(pos) > LOD_FAR * scale ? 1 : 0, k;
    if (m->nbones > MAX_BONES) return;
    pose(m, a);
    for (k = 0; k < m->nparts; k++)
        if (parts & (1u << k))
            draw_mesh(m->parts[k].lod[lod], pos, cy, sy, scale, tint, amt, look);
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
