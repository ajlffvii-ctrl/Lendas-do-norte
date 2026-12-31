/* Lendas do Norte - animacao por esqueleto (skinning) no EE */
#include "skin.h"
#include "tex.h"
#include "cabeca.h"
#include "saia.h"
#include "rosto.h"
#include "marcas.h"
#include <stdio.h>
#include <stdlib.h>
#include "render.h"
#include "vu1.h"
#include "vu1_comp.h"
#ifdef HOST_BUILD
#define vu1_ready  vu1_skin_ready
#define vu1_active vu1_skin_ready
#endif
#include "platform.h"
#include <string.h>

#define MAX_BONES 72
#define MAX_VERTS 4224
#define LOD_FAR   5.5f
/* luz ambiente dos personagens e a do metal (o reflexo ja da o volume): multiplos de 1/16, como cabem no vertice compacto (vu1_comp.h) */
#define AMB_PELE  0.5625f
#define AMB_METAL 0.8125f

#define POSE_CACHE 16
/* cache de poses: o mesmo personagem e usado pelo tecido e pelo desenho no mesmo quadro */
typedef struct {
    const SkinModel *m; const SkinAnim *a;
    int clip, prev; float t, prev_t, blend;
    const SkinAnim *legs; int lclip, lprev; float lt, lprev_t, lblend, lw, corpo[3], duas, gira, incl, tomba;
    int foto, lfoto;
    unsigned stamp;
    float mats[MAX_BONES][12];
} PoseSlot;
static PoseSlot pose_cache[POSE_CACHE];
static unsigned pose_clock;
static float (*bm)[12] = pose_cache[0].mats;
static float vlight[MAX_VERTS];
static float vnx[MAX_VERTS], vny[MAX_VERTS];   /* normal em espaco de camera (reflexo do metal) */
/* rascunho: os vertices em espaco de camera (desenho pelo EE) ou empacotados (montagem de uma malha); nunca os dois ao mesmo tempo */
static union { VV vv[MAX_VERTS]; PkV pk[MAX_VERTS * 2]; } rasc;
#define vview rasc.vv

void skin_init(SkinAnim *a, int clip)
{
    a->clip = a->prev = clip;
    a->t = a->prev_t = 0.0f;
    a->blend = 1.0f;
    a->speed = 1.0f;
    a->fade = 7.0f;
    a->legs = 0;
    a->legs_w = 0.0f;
    a->duas = a->gira = a->incl = a->tomba = 0.0f;
    a->foto = 0;
    a->foto_on = 0;
}

void skin_play(SkinAnim *a, int clip, int restart, float speed)
{
    a->speed = speed;
    if (clip == a->clip && !restart) return;
    if (a->foto && a->blend < 1.0f) {                            /* ainda misturando: parte da pose deste instante (skin_update tira a foto) */
        if (a->blend > 0.0f && (a->foto_on & 1) == 0) {
            a->f_clip = a->clip; a->f_t = a->t; a->f_prev = a->prev; a->f_prev_t = a->prev_t; a->f_blend = a->blend;
            a->foto_on |= 1;
            if (a->blend > 0.5f) { a->prev = a->clip; a->prev_t = a->t; }
        }
    } else {
        a->foto_on = 0;
        a->prev = a->clip;
        a->prev_t = a->t;
    }
    a->clip = clip;
    a->t = 0.0f;
    a->blend = 0.0f;
    a->fade = 7.0f;
}

void skin_fade(SkinAnim *a, float secs)
{
    if (a->blend < 1.0f) a->fade = secs > 0.01f ? 1.0f / secs : 100.0f;
}

static float clip_len(const SkinClip *c)
{
    if (c->ms) return (float)c->ms[c->nframes] * 0.001f;
    return c->loop ? (float)c->nframes / c->fps : (float)(c->nframes - 1) / c->fps;
}

float skin_clip_len(const SkinModel *m, int clip) { return clip_len(&m->clips[clip]); }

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

static void tira_foto(const SkinModel *m, SkinAnim *a);

void skin_update(SkinAnim *a, const SkinModel *m, float dt)
{
    const SkinClip *c = &m->clips[a->clip];
    float len = clip_len(c);
    if (a->foto_on & 1) tira_foto(m, a);
    a->t += dt * a->speed;
    if (!(a->t == a->t) || a->t > 1e6f || a->t < -1e6f) a->t = 0.0f;      /* tempo invalido: volta ao comeco */
    if (c->loop) { if (len > 1e-4f && a->t >= len) a->t = fmodf(a->t, len); }
    else if (a->t > len) a->t = len;
    if (a->blend < 1.0f) {
        /* o clipe que sai continua andando enquanto some: o corpo nao congela no meio da troca */
        const SkinClip *p = &m->clips[a->prev];
        float pl = clip_len(p);
        a->prev_t += dt * a->speed;
        if (!(a->prev_t == a->prev_t)) a->prev_t = 0.0f;
        if (p->loop) { if (pl > 1e-4f && a->prev_t >= pl) a->prev_t = fmodf(a->prev_t, pl); }
        else if (a->prev_t > pl) a->prev_t = pl;
        a->blend += dt * (a->fade > 0.0f ? a->fade : 7.0f);
        if (a->blend >= 1.0f) { a->blend = 1.0f; a->foto_on = 0; }
    }
}

float skin_len(const SkinModel *m, int clip) { return clip_len(&m->clips[clip]); }

int skin_finished(const SkinAnim *a, const SkinModel *m)
{
    const SkinClip *c = &m->clips[a->clip];
    return !c->loop && a->t >= clip_len(c) - 0.001f;
}


/* ossos do corpo guardados nos clipes de gente (o pai de cada um vem antes). O 0 (raiz) nunca sai do lugar; as pontas dos pes
   (59 e 64) seguem 58 e 63 */
static const unsigned char skin_core[SKIN_CORE] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 31, 32, 33, 34, 55, 56, 57, 58, 60, 61, 62, 63 };
static const signed char core_up[SKIN_CORE] = { -1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 3, 10, 11, 12, 0, 14, 15, 16, 0, 18, 19, 20 };
#define CORE_LEGS 14             /* do 14 em diante: pernas (e o 0, o quadril) */
/* dedos: osso e pai (na mesma lista; -1 = a propria mao). Os 15 primeiros na mao esquerda, os outros na direita */
static const unsigned char skin_fing[SKIN_FING] = { 11, 12, 13, 15, 16, 17, 19, 20, 21, 23, 24, 25, 27, 28, 29,
                                                    35, 36, 37, 39, 40, 41, 43, 44, 45, 47, 48, 49, 51, 52, 53 };
#define QR (1.0f / 32767.0f)
#define QT (1.0f / 8192.0f)

static void lerp_mat(const short *A, const short *B, float k, float *o)
{
    int i;
    for (i = 0; i < 12; i += 4) {
        float a0 = (float)A[i], a1 = (float)A[i + 1], a2 = (float)A[i + 2], a3 = (float)A[i + 3];
        o[i] = (a0 + ((float)B[i] - a0) * k) * QR;
        o[i + 1] = (a1 + ((float)B[i + 1] - a1) * k) * QR;
        o[i + 2] = (a2 + ((float)B[i + 2] - a2) * k) * QR;
        o[i + 3] = (a3 + ((float)B[i + 3] - a3) * k) * QT;
    }
}

/* quadros vizinhos do instante t: f0, f1 e o quanto ja passou de f0 */
static float frame_at(const SkinClip *c, float t, int *f0, int *f1)
{
    int n = c->nframes, a, b;
    float k;
    if (c->ms) {
        float f = t * 1000.0f;
        if (!(f > 0.0f)) f = 0.0f;
        a = 0; b = n;                                    /* ms[a] <= f < ms[b] */
        while (b - a > 1) { int h = (a + b) >> 1; if ((float)c->ms[h] <= f) a = h; else b = h; }
        k = c->ms[a + 1] > c->ms[a] ? (f - (float)c->ms[a]) / (float)(c->ms[a + 1] - c->ms[a]) : 0.0f;
    } else {
        float f = t * c->fps;
        a = (int)f;
        if (a < 0) a = 0;
        if (a >= n) a = n - 1;
        k = f - (float)a;
    }
    *f0 = a;
    *f1 = a + 1 < n ? a + 1 : c->loop ? 0 : n - 1;
    return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
}

/* mistura b em a (quaternios sem normalizar) */
static void quat_mix(float *a, const float *b, float w)
{
    float u = 1.0f - w;
    if (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0.0f) w = -w;
    a[0] = a[0] * u + b[0] * w; a[1] = a[1] * u + b[1] * w; a[2] = a[2] * u + b[2] * w; a[3] = a[3] * u + b[3] * w;
}

/* quaternio (qualquer tamanho) -> giro 3x3 nas colunas 0..2 de uma 3x4 */
static void quat_mat(const float *q, float *M)
{
    float w = q[0], x = q[1], y = q[2], z = q[3], s = 2.0f / (w * w + x * x + y * y + z * z + 1e-12f);
    float xs = x * s, ys = y * s, zs = z * s, wx = w * xs, wy = w * ys, wz = w * zs;
    float xx = x * xs, xy = x * ys, xz = x * zs, yy = y * ys, yz = y * zs, zz = z * zs;
    M[0] = 1.0f - (yy + zz); M[1] = xy - wz; M[2] = xz + wy;
    M[4] = xy + wz; M[5] = 1.0f - (xx + zz); M[6] = yz - wx;
    M[8] = xz - wy; M[9] = yz + wx; M[10] = 1.0f - (xx + yy);
}

typedef struct { float q[SKIN_CORE][4], p[3]; } QPose;

/* corpo do clipe no instante t: giros e posicao do quadril */
static void qsample(const SkinModel *m, const SkinClip *c, float t, QPose *o)
{
    int f0, f1, b;
    float k = frame_at(c, t, &f0, &f1), u = 1.0f - k;
    const short *A = c->quat + f0 * SKIN_QF, *B = c->quat + f1 * SKIN_QF;
    for (b = 0; b < SKIN_CORE; b++, A += 4, B += 4) {
        float a0 = (float)A[0], a1 = (float)A[1], a2 = (float)A[2], a3 = (float)A[3];
        float b0 = (float)B[0], b1 = (float)B[1], b2 = (float)B[2], b3 = (float)B[3];
        float w = a0 * b0 + a1 * b1 + a2 * b2 + a3 * b3 < 0.0f ? -k : k, *q = o->q[b];
        q[0] = (a0 * u + b0 * w) * QR; q[1] = (a1 * u + b1 * w) * QR;
        q[2] = (a2 * u + b2 * w) * QR; q[3] = (a3 * u + b3 * w) * QR;
    }
    for (b = 0; b < 3; b++) o->p[b] = ((float)A[b] * u + (float)B[b] * k) * QT;
    if (!c->own && m->leg) {
        o->p[0] *= m->leg[0]; o->p[2] *= m->leg[0];
        o->p[1] = m->leg[1] + (o->p[1] - m->leg[2]) * m->leg[0];
    }
}

/* mistura dois giros ja somados: iguala o tamanho antes (os da amostra vem quase com tamanho 1) */
static void qpose_mix(QPose *a, const QPose *b, float w)
{
    int i;
    for (i = 0; i < SKIN_CORE; i++) quat_mix(a->q[i], b->q[i], w);
    for (i = 0; i < 3; i++) a->p[i] += (b->p[i] - a->p[i]) * w;
}

static float ease01(float w) { return w * w * (3.0f - 2.0f * w); }

/* pose do clipe que esta saindo (a guardada, se um clipe entrou no meio da mistura de outros) */
static void qsai(const SkinModel *m, const SkinAnim *a, QPose *o)
{
    if (a->foto_on & 2) memcpy(o, a->foto, sizeof *o);
    else qsample(m, &m->clips[a->prev], a->prev_t, o);
}

static void tira_foto(const SkinModel *m, SkinAnim *a)
{
    static QPose A, B;
    if (a->foto_on & 2) memcpy(&A, a->foto, sizeof A);
    else qsample(m, &m->clips[a->f_prev], a->f_prev_t, &A);
    qsample(m, &m->clips[a->f_clip], a->f_t, &B);
    qpose_mix(&A, &B, ease01(a->f_blend));
    memcpy(a->foto, &A, sizeof A);
    a->foto_on = 2;
}

/* pescoco da mulher: mais inclinado para a frente que o do homem no mesmo clipe. A cabeca vai junto sem mudar para onde olha */
static void neck_lean(const SkinModel *m, QPose *Q)
{
    float *q = Q->q[4], c = m->leg[3], s = m->leg[4], w = q[0], x = q[1], y = q[2], z = q[3];
    q[0] = w * c - x * s; q[1] = w * s + x * c; q[2] = y * c + z * s; q[3] = z * c - y * s;
}

/* o tronco se joga para a frente (f) e para o lado (l), por cima do clipe: o quadril um pouco, o peito e os bracos por inteiro e a cabeca quase
   nada (continua olhando para onde vai). As pernas nao mudam: os pes ficam onde o clipe pos */
static void corpo_inclina(QPose *Q, float f, float l)
{
    static const float quanto[CORE_LEGS] = { 0.30f, 0.55f, 0.80f, 1.0f, 0.72f, 0.35f, 1, 1, 1, 1, 1, 1, 1, 1 };
    int i;
    for (i = 0; i < CORE_LEGS; i++) {
        float *q = Q->q[i], b = f * 0.5f * quanto[i], d = l * 0.5f * quanto[i], w = q[0], x = q[1], y = q[2], z = q[3];
        q[0] = w - b * x - d * z; q[1] = x + b * w - d * y; q[2] = y + d * x - b * z; q[3] = z + b * y + d * w;
    }
}

/* giro e posicao de um osso, preso no pai */
static void qbone(const SkinModel *m, const QPose *Q, int c, float (*o)[12])
{
    int b = skin_core[c], r;
    const float *J = m->jpos + b * 3;
    float *M = o[b], P[3];
    quat_mat(Q->q[c], M);
    if (c == 0) { P[0] = Q->p[0]; P[1] = Q->p[1]; P[2] = Q->p[2]; }
    else {
        const float *U = o[skin_core[core_up[c]]];       /* o pai ja esta pronto: a articulacao vai com ele */
        for (r = 0; r < 3; r++) P[r] = U[r * 4] * J[0] + U[r * 4 + 1] * J[1] + U[r * 4 + 2] * J[2] + U[r * 4 + 3];
    }
    for (r = 0; r < 3; r++) M[r * 4 + 3] = P[r] - (M[r * 4] * J[0] + M[r * 4 + 1] * J[1] + M[r * 4 + 2] * J[2]);
}

/* poses de mao ja transformadas em matrizes (dedo em relacao a mao): poucas, usadas o tempo todo */
#define HAND_CACHE 10
typedef struct { const float *jp; const short *h; unsigned stamp; float m[SKIN_FING][12]; } HandSlot;
static HandSlot hand_cache[HAND_CACHE];
static unsigned hand_clock;
static const float (*hand_pose(const SkinModel *m, const short *h))[12]
{
    int i, b, r, best = 0;
    HandSlot *s;
    hand_clock++;
    for (i = 0; i < HAND_CACHE; i++) {
        s = &hand_cache[i];
        if (s->h == h && s->jp == m->jpos) { s->stamp = hand_clock; return (const float (*)[12])s->m; }
        if (s->stamp < hand_cache[best].stamp) best = i;
    }
    s = &hand_cache[best];
    s->h = h; s->jp = m->jpos; s->stamp = hand_clock;
    for (b = 0; b < SKIN_FING; b++) {
        float q[4], *M = s->m[b], P[3];
        const float *J = m->jpos + skin_fing[b] * 3;
        for (i = 0; i < 4; i++) q[i] = (float)h[b * 4 + i] * QR;
        quat_mat(q, M);
        if (b % 3 == 0) { P[0] = J[0]; P[1] = J[1]; P[2] = J[2]; }       /* base do dedo: presa a mao */
        else {
            const float *U = s->m[b - 1];
            for (r = 0; r < 3; r++) P[r] = U[r * 4] * J[0] + U[r * 4 + 1] * J[1] + U[r * 4 + 2] * J[2] + U[r * 4 + 3];
        }
        for (r = 0; r < 3; r++) M[r * 4 + 3] = P[r] - (M[r * 4] * J[0] + M[r * 4 + 1] * J[1] + M[r * 4 + 2] * J[2]);
    }
    return (const float (*)[12])s->m;
}

/* dedos do clipe no instante t: direto da lista (parados) ou misturando duas poses em tmp */
static const float (*fingers_at(const SkinModel *m, const SkinClip *c, float t, float (*tmp)[12]))[12]
{
    const float (*A)[12], (*B)[12];
    int h = 0, b, i;
    float f = t * 1000.0f, k;
    if (c->nhands < 2) return hand_pose(m, c->hands);
    while (h + 2 < c->nhands && (float)c->hms[h + 1] <= f) h++;
    k = (f - (float)c->hms[h]) / (float)(c->hms[h + 1] - c->hms[h]);
    A = hand_pose(m, c->hands + h * SKIN_FING * 4);
    if (k <= 0.0f) return A;
    B = hand_pose(m, c->hands + (h + 1) * SKIN_FING * 4);
    if (k >= 1.0f || B == A) return B;
    for (b = 0; b < SKIN_FING; b++)
        for (i = 0; i < 12; i++) tmp[b][i] = A[b][i] + (B[b][i] - A[b][i]) * k;
    return (const float (*)[12])tmp;
}

static void hand_mul(float *o, const float *H, const float *R)
{
    int r;
    for (r = 0; r < 12; r += 4) {
        float h0 = H[r], h1 = H[r + 1], h2 = H[r + 2];
        o[r] = h0 * R[0] + h1 * R[4] + h2 * R[8];
        o[r + 1] = h0 * R[1] + h1 * R[5] + h2 * R[9];
        o[r + 2] = h0 * R[2] + h1 * R[6] + h2 * R[10];
        o[r + 3] = h0 * R[3] + h1 * R[7] + h2 * R[11] + H[r + 3];
    }
}

static void junta(const SkinModel *m, const float *M, int b, float p[3])      /* articulacao do osso b levada pela matriz M */
{
    const float *J = m->jpos + b * 3;
    int r;
    for (r = 0; r < 3; r++) p[r] = M[r * 4] * J[0] + M[r * 4 + 1] * J[1] + M[r * 4 + 2] * J[2] + M[r * 4 + 3];
}

/* gira o osso pelo giro minimo que leva a direcao a em b (qualquer tamanho) e poe a articulacao dele em p */
static void osso_vira(const SkinModel *m, float *M, int bone, const float a[3], const float b[3], const float p[3])
{
    float q[4], R[12], N[12];
    const float *J = m->jpos + bone * 3;
    int r, c;
    q[1] = a[1] * b[2] - a[2] * b[1]; q[2] = a[2] * b[0] - a[0] * b[2]; q[3] = a[0] * b[1] - a[1] * b[0];
    q[0] = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + sqrtf((a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) * (b[0] * b[0] + b[1] * b[1] + b[2] * b[2])) + 1e-9f;
    quat_mat(q, R);
    for (r = 0; r < 3; r++) for (c = 0; c < 3; c++) N[r * 4 + c] = R[r * 4] * M[c] + R[r * 4 + 1] * M[4 + c] + R[r * 4 + 2] * M[8 + c];
    for (r = 0; r < 3; r++) N[r * 4 + 3] = p[r] - (N[r * 4] * J[0] + N[r * 4 + 1] * J[1] + N[r * 4 + 2] * J[2]);
    memcpy(M, N, sizeof N);
}

/* arma nas duas maos: a esquerda fecha no cabo, logo atras da direita. Os clipes de tools/duas.py ja vem assim; aqui se acerta a mistura de
   dois clipes, o corpo da mulher e os clipes de uma mao so (pulo, tombos). Onde o braco nao alcanca, a mao solta aos poucos. -> quanto segurou */
const float skin_pega[2][3] = { { -0.8025f, 1.4300f, -0.0600f }, { -0.7069f, 1.3953f, -0.0500f } };      /* PEGA em tools/rig.py */
static float pose_duas(const SkinModel *m, float (*o)[12], float peso)
{
    static const float vao[2] = { 0.100f, 0.095f };
    const float *G = skin_pega[m->leg != 0], *J = m->jpos + 10 * 3;
    float *H = o[10], A[3], E[3], W[3], P[3], b[3], z[3], N[3], v[3], u[3], pv[3], L1, L2, d, full, k, h, c, R[12];
    int r;
    for (r = 0; r < 3; r++) { b[r] = o[34][r * 4 + 2]; P[r] = o[34][r * 4] * G[0] + o[34][r * 4 + 1] * G[1] + b[r] * (G[2] - vao[m->leg != 0]) + o[34][r * 4 + 3]; z[r] = H[r * 4 + 2]; }
    junta(m, o[8], 8, A); junta(m, o[9], 9, E); junta(m, H, 10, W);
    memcpy(R, H, sizeof R);
    c = b[0] * z[0] + b[1] * z[1] + b[2] * z[2];
    if (c < 0.965f) {                                             /* o cabo atravessa a palma no maximo uns 15 graus */
        float q = c < -0.98f ? 1.0f : 1.0f - 0.26f / acosf(c);    /* parte do giro que falta */
        for (r = 0; r < 3; r++) v[r] = z[r] + (b[r] - z[r]) * q;
        h = 1.0f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + 1e-6f);
        for (r = 0; r < 3; r++) v[r] = z[r] + (v[r] * h - z[r]) * peso;
        osso_vira(m, R, 10, z, v, W);
    }
    for (r = 0; r < 3; r++) N[r] = P[r] - (R[r * 4] * (-G[0] - J[0]) + R[r * 4 + 1] * (G[1] - J[1]) + R[r * 4 + 2] * (G[2] - J[2]));      /* pulso que poe o cabo no meio da mao */
    L1 = sqrtf((E[0] - A[0]) * (E[0] - A[0]) + (E[1] - A[1]) * (E[1] - A[1]) + (E[2] - A[2]) * (E[2] - A[2]));
    L2 = sqrtf((W[0] - E[0]) * (W[0] - E[0]) + (W[1] - E[1]) * (W[1] - E[1]) + (W[2] - E[2]) * (W[2] - E[2]));
    full = (L1 + L2) * 0.995f;
    d = sqrtf((N[0] - A[0]) * (N[0] - A[0]) + (N[1] - A[1]) * (N[1] - A[1]) + (N[2] - A[2]) * (N[2] - A[2]));
    if (d > full) { k = 1.0f - (d - full - 0.01f) / 0.07f; peso *= k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k; }
    if (peso < 0.001f) return 0.0f;
    for (r = 0; r < 3; r++) { N[r] = W[r] + (N[r] - W[r]) * peso; u[r] = N[r] - A[r]; }
    d = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2] + 1e-9f);
    for (r = 0; r < 3; r++) u[r] /= d;
    if (d > full) d = full;
    if (d < 0.08f) d = 0.08f;
    c = (E[0] - A[0]) * u[0] + (E[1] - A[1]) * u[1] + (E[2] - A[2]) * u[2];
    for (r = 0; r < 3; r++) pv[r] = E[r] - A[r] - u[r] * c;       /* o cotovelo continua para o lado em que estava */
    h = sqrtf(pv[0] * pv[0] + pv[1] * pv[1] + pv[2] * pv[2]);
    if (h < 0.01f) return 0.0f;
    k = (L1 * L1 - L2 * L2 + d * d) / (2.0f * d);
    c = L1 * L1 - k * k; c = c > 1e-6f ? sqrtf(c) / h : 0.0f;
    for (r = 0; r < 3; r++) { v[r] = u[r] * k + pv[r] * c; N[r] = A[r] + u[r] * d; }      /* cotovelo novo (em relacao ao ombro) e pulso */
    for (r = 0; r < 3; r++) pv[r] = E[r] - A[r];
    osso_vira(m, o[8], 8, pv, v, A);
    for (r = 0; r < 3; r++) { pv[r] = W[r] - E[r]; E[r] = A[r] + v[r]; v[r] = N[r] - E[r]; }
    osso_vira(m, o[9], 9, pv, v, E);
    memcpy(H, R, sizeof R);
    for (r = 0; r < 3; r++) H[r * 4 + 3] = N[r] - (R[r * 4] * J[0] + R[r * 4 + 1] * J[1] + R[r * 4 + 2] * J[2]);
    return peso;
}

/* corpo e dedos de uma instancia (com a troca de clipes e a camada das pernas) -> matrizes de pele */
static void qpose(const SkinModel *m, const SkinAnim *a, float (*o)[12], int lg)
{
    static const float ident[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };
    static QPose Q, T;
    static float ft[3][SKIN_FING][12];
    const SkinClip *c = &m->clips[a->clip], *p = &m->clips[a->prev];
    const float (*F)[12];
    float w = a->blend < 1.0f ? ease01(a->blend) : 1.0f;
    int b, i;
    F = fingers_at(m, c, a->t, ft[0]);
    if (w < 1.0f) {
        const float (*G)[12] = fingers_at(m, p, a->prev_t, ft[1]);
        qsai(m, a, &Q);
        qsample(m, c, a->t, &T);
        qpose_mix(&Q, &T, w);
        if (G != F) {
            for (b = 0; b < SKIN_FING; b++)
                for (i = 0; i < 12; i++) ft[2][b][i] = G[b][i] + (F[b][i] - G[b][i]) * w;
            F = (const float (*)[12])ft[2];
        }
    } else qsample(m, c, a->t, &Q);
    if (lg) {                    /* pernas de outro clipe: o quadril e tudo abaixo dele; o tronco vai junto, sem mudar o giro */
        static QPose L, L2;
        const SkinAnim *l = a->legs;
        float lw = a->legs_w;
        if (l->blend < 1.0f) {
            qsai(m, l, &L);
            qsample(m, &m->clips[l->clip], l->t, &L2);
            qpose_mix(&L, &L2, ease01(l->blend));
        } else qsample(m, &m->clips[l->clip], l->t, &L);
        quat_mix(Q.q[0], L.q[0], lw);
        for (b = CORE_LEGS; b < SKIN_CORE; b++) quat_mix(Q.q[b], L.q[b], lw);
        for (i = 0; i < 3; i++) Q.p[i] += (L.p[i] - Q.p[i]) * lw;
    }
    if (m->leg) neck_lean(m, &Q);
    if (a->incl != 0.0f || a->tomba != 0.0f) corpo_inclina(&Q, a->incl, a->tomba);
    for (b = 0; b < SKIN_CORE; b++) qbone(m, &Q, b, o);
    if (a->duas > 0.001f && (w = pose_duas(m, o, ease01(a->duas))) > 0.0f) {      /* e os dedos dela fecham no cabo */
        const float (*G)[12] = hand_pose(m, m->clips[CLIP_TW_IDLE].hands);
        if (G != F) {
            for (b = 0; b < SKIN_FING; b++) for (i = 0; i < 12; i++) ft[1][b][i] = b < 15 ? F[b][i] + (G[b][i] - F[b][i]) * w : F[b][i];
            F = (const float (*)[12])ft[1];
        }
    }
    for (b = 0; b < SKIN_FING; b++) hand_mul(o[skin_fing[b]], o[b < 15 ? 10 : 34], F[b]);
    memcpy(o[0], ident, sizeof ident);
    memcpy(o[59], o[58], sizeof ident);
    memcpy(o[BO_ESCUDO], o[4], sizeof ident);
    /* pontas dos dedos: as malhas nao usam (quatro delas viram ossos de junta em pose_joints) */
    for (b = 14; b <= 30; b += 4) memcpy(o[b], o[10], sizeof ident);
    for (b = 38; b <= 54; b += 4) memcpy(o[b], o[34], sizeof ident);
    if (a->gira != 0.0f) {                                        /* a arma roda em volta do proprio cabo */
        const float *g = skin_pega[m->leg != 0], *H = o[34];
        float *A = o[BO_ARMA], cs = cosf(a->gira), sn = sinf(a->gira);
        for (i = 0; i < 12; i += 4) {
            A[i] = H[i] * cs + H[i + 1] * sn; A[i + 1] = H[i + 1] * cs - H[i] * sn;
            A[i + 3] = H[i + 3] + (H[i] - A[i]) * g[0] + (H[i + 1] - A[i + 1]) * g[1];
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

/* bichos: o meio dos vertices que cada osso leva (pose de bind) */
static float (*bone_mid(const SkinModel *m))[3]
{
    static struct { const SkinModel *m; float p[MAX_BONES][3]; } c[8];
    static float peso[MAX_BONES];
    static int n;
    const SkinMesh *s = m->parts[0].lod[0];
    int i, j, k;
    for (i = 0; i < n; i++) if (c[i].m == m) return c[i].p;
    if (n < 8) n++;                            /* sem vaga: a ultima troca de dono */
    c[n - 1].m = m;
    memset(c[n - 1].p, 0, sizeof c[n - 1].p); memset(peso, 0, sizeof peso);
    for (i = 0; i < s->nverts; i++)
        for (k = 0; k < 2; k++) {
            int b = s->wb[i * 2 + k];
            float w = (float)(k ? 255 - s->ww[i] : s->ww[i]);
            for (j = 0; j < 3; j++) c[n - 1].p[b][j] += s->pos[i * 3 + j] * w;
            peso[b] += w;
        }
    for (i = 0; i < m->nbones; i++) for (j = 0; j < 3; j++) c[n - 1].p[i][j] /= peso[i] + 1e-6f;
    return c[n - 1].p;
}

/* mistura duas poses de um osso: o giro por quaternio e o lugar pelo meio dos vertices dele (pv), que anda em linha reta de um para o
   outro. Misturar o deslocamento da matriz, que e medido na origem do modelo, jogava a perna ate 13 cm fora do encaixe no meio de cada
   troca de animacao (e, elemento a elemento, a perna murchava) */
static void mix_rigid(float *o, const float *A, const float *B, float w, const float *pv)
{
    float a[4], b[4], p[3];
    int i;
    for (i = 0; i < 3; i++) {
        const float *x = A + i * 4, *y = B + i * 4;
        p[i] = (x[0] * pv[0] + x[1] * pv[1] + x[2] * pv[2] + x[3]) * (1.0f - w) + (y[0] * pv[0] + y[1] * pv[1] + y[2] * pv[2] + y[3]) * w;
    }
    mat_quat(A, a);
    mat_quat(B, b);
    quat_mix(a, b, w);
    quat_mat(a, o);
    for (i = 0; i < 3; i++) o[i * 4 + 3] = p[i] - (o[i * 4] * pv[0] + o[i * 4 + 1] * pv[1] + o[i * 4 + 2] * pv[2]);
}

/* bichos: o clipe no instante t, misturado em bm com peso w (w = 1 substitui) */
static void sample(const SkinModel *m, int clip, float t, float w)
{
    const SkinClip *c = &m->clips[clip];
    int f0, f1, b;
    float k = frame_at(c, t, &f0, &f1), MA[12], MB[12], M[12];
    const short *A = c->mats + f0 * m->nbones * 12, *B = c->mats + f1 * m->nbones * 12;
    float (*pv)[3] = bone_mid(m);
    for (b = 0; b < m->nbones; b++, A += 12, B += 12) {
        lerp_mat(A, A, 0.0f, MA);
        lerp_mat(B, B, 0.0f, MB);
        mix_rigid(M, MA, MB, k, pv[b]);
        if (w >= 1.0f) memcpy(bm[b], M, sizeof M);
        else mix_rigid(bm[b], bm[b], M, w, pv[b]);
    }
}

void skin_root(const SkinModel *m, int clip, float t0, float t1, float *dx, float *dz)
{
    const SkinClip *c = &m->clips[clip];
    float p[2][2], s = !c->own && m->leg ? m->leg[0] : 1.0f;
    int i, f0, f1;
    *dx = *dz = 0.0f;
    if (!c->root) return;
    for (i = 0; i < 2; i++) {
        float t = i ? t1 : t0, k = frame_at(c, t, &f0, &f1);
        const short *A = c->root + f0 * 2, *B = A + 2;   /* no fim vale o ultimo par */
        p[i][0] = ((float)A[0] + (float)(B[0] - A[0]) * k) * (s / 4096.0f);
        p[i][1] = ((float)A[1] + (float)(B[1] - A[1]) * k) * (s / 4096.0f);
    }
    *dx = p[1][0] - p[0][0];
    *dz = p[1][1] - p[0][1];
}

void skin_clip_bone(const SkinModel *m, int clip, float t, int bone, float out[12])
{
    static QPose Q;
    static float tmp[MAX_BONES][12];
    const SkinClip *k = &m->clips[clip];
    int path[SKIN_CORE], n = 0, c, f0, f1, b;
    float u = frame_at(k, t, &f0, &f1);
    const short *A = k->quat + f0 * SKIN_QF, *B = k->quat + f1 * SKIN_QF;
    for (c = 0; c < SKIN_CORE - 1 && skin_core[c] != bone; c++) ;
    for (; c >= 0; c = core_up[c]) path[n++] = c;       /* so os ossos do caminho ate o quadril */
    for (b = 0; b < 3; b++) Q.p[b] = ((float)A[SKIN_CORE * 4 + b] * (1.0f - u) + (float)B[SKIN_CORE * 4 + b] * u) * QT;
    if (!k->own && m->leg) {
        Q.p[0] *= m->leg[0]; Q.p[2] *= m->leg[0];
        Q.p[1] = m->leg[1] + (Q.p[1] - m->leg[2]) * m->leg[0];
    }
    while (n--) {
        const short *a = A + path[n] * 4, *d = B + path[n] * 4;
        float w = (float)a[0] * (float)d[0] + (float)a[1] * (float)d[1] + (float)a[2] * (float)d[2] + (float)a[3] * (float)d[3] < 0.0f ? -u : u;
        for (b = 0; b < 4; b++) Q.q[path[n]][b] = ((float)a[b] * (1.0f - u) + (float)d[b] * w) * QR;
        qbone(m, &Q, path[n], tmp);
    }
    memcpy(out, tmp[bone], 12 * sizeof(float));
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

/* fisico: cada osso engrossa em volta do proprio eixo (na pose de ligacao, antes do giro), entao o corpo e todas as roupas mudam juntos e as
   maos, os pes e as juntas ficam no lugar */
static void osso_grosso(float *M, const float *c, const float K[6])      /* K: xx, yy, zz, xy, xz, yz a somar na identidade */
{
    float t0 = -(K[0] * c[0] + K[3] * c[1] + K[4] * c[2]), t1 = -(K[3] * c[0] + K[1] * c[1] + K[5] * c[2]), t2 = -(K[4] * c[0] + K[5] * c[1] + K[2] * c[2]);
    int r;
    for (r = 0; r < 12; r += 4) {
        float a = M[r], b = M[r + 1], d = M[r + 2];
        M[r + 3] += a * t0 + b * t1 + d * t2;
        M[r] = a + a * K[0] + b * K[3] + d * K[4];
        M[r + 1] = b + a * K[3] + b * K[1] + d * K[5];
        M[r + 2] = d + a * K[4] + b * K[5] + d * K[2];
    }
}
static void pose_corpo(const SkinModel *m, const float corpo[3])
{
    static const unsigned char membro[14][3] = {      /* osso, e o eixo dele: de um osso a outro */
        { 7, 7, 8 }, { 8, 8, 9 }, { 9, 9, 10 }, { 31, 31, 32 }, { 32, 32, 33 }, { 33, 33, 34 },
        { 55, 55, 56 }, { 56, 56, 57 }, { 60, 60, 61 }, { 61, 61, 62 }, { 14, 8, 10 }, { 38, 32, 34 }, { 18, 55, 57 }, { 42, 60, 62 } };
    static const unsigned char tronco[5] = { 1, 2, 3, 4, 5 };
    int i, k;
    for (i = 0; i < 14; i++) {
        const float *a = m->jpos + membro[i][1] * 3, *b = m->jpos + membro[i][2] * 3, *c = m->jpos + membro[i][0] * 3;
        float x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2], l = 1.0f / sqrtf(x * x + y * y + z * z + 1e-9f), g = corpo[0] * (i == 0 || i == 3 ? 0.6f : 1.0f), K[6];
        if (i >= 10) {                                /* juntas do cotovelo e do joelho */
            if (!m->joints) break;
            for (k = 0; k < 4 && (int)m->joints[k * 6] != membro[i][0]; k++) {}
            if (k == 4) continue;
            c = m->joints + k * 6 + 3;
        }
        x *= l; y *= l; z *= l;
        K[0] = g * (1.0f - x * x); K[1] = g * (1.0f - y * y); K[2] = g * (1.0f - z * z); K[3] = -g * x * y; K[4] = -g * x * z; K[5] = -g * y * z;
        osso_grosso(bm[membro[i][0]], c, K);
    }
    for (i = 0; i < 5; i++) {
        static const float quanto[5][2] = { { 0.9f, 0.8f }, { 1.0f, 1.0f }, { 1.0f, 0.85f }, { 1.0f, 0.5f }, { 0.5f, 0.3f } };      /* a barriga cresce mais que o peito */
        float K[6] = { 0, 0, 0, 0, 0, 0 };
        K[0] = corpo[1] * quanto[i][0]; K[2] = corpo[2] * quanto[i][1];
        osso_grosso(bm[tronco[i]], m->jpos + tronco[i] * 3, K);
    }
}

static int legs_on(const SkinModel *m, const SkinAnim *a)
{
    return a->legs && a->legs_w > 0.001f && m->jpos;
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
            sl->prev_t == a->prev_t && sl->blend == a->blend && sl->corpo[0] == a->corpo[0] && sl->corpo[1] == a->corpo[1] && sl->corpo[2] == a->corpo[2] && sl->duas == a->duas && sl->gira == a->gira && sl->incl == a->incl && sl->tomba == a->tomba && sl->foto == a->foto_on &&
            (lg ? (sl->legs == L && sl->lclip == L->clip && sl->lprev == L->prev && sl->lt == L->t &&
                   sl->lprev_t == L->prev_t && sl->lblend == L->blend && sl->lw == a->legs_w && sl->lfoto == L->foto_on) : !sl->legs)) {
            sl->stamp = pose_clock;
            bm = sl->mats;
            return;
        }
        if (sl->stamp < pose_cache[best].stamp) best = i;
    }
    sl = &pose_cache[best];
    bm = sl->mats;
    if (m->jpos) qpose(m, a, bm, lg);
    else if (a->blend < 1.0f) {
        sample(m, a->prev, a->prev_t, 1.0f);
        sample(m, a->clip, a->t, ease01(a->blend));
    } else sample(m, a->clip, a->t, 1.0f);
    if (m->joints) pose_joints(m);
    if (m->jpos && (a->corpo[0] != 0.0f || a->corpo[1] != 0.0f || a->corpo[2] != 0.0f)) pose_corpo(m, a->corpo);
    memcpy(sl->corpo, a->corpo, sizeof sl->corpo); sl->duas = a->duas; sl->gira = a->gira; sl->incl = a->incl; sl->tomba = a->tomba; sl->foto = a->foto_on;
    sl->m = m; sl->a = a; sl->clip = a->clip; sl->prev = a->prev; sl->t = a->t;
    sl->prev_t = a->prev_t; sl->blend = a->blend; sl->stamp = pose_clock;
    sl->legs = lg ? L : 0;
    if (lg) { sl->lclip = L->clip; sl->lprev = L->prev; sl->lt = L->t; sl->lprev_t = L->prev_t;
              sl->lblend = L->blend; sl->lw = a->legs_w; sl->lfoto = L->foto_on; }
}

float (*skin_bones(const SkinModel *m, const SkinAnim *a))[12] { pose(m, a); return bm; }

void skin_mix_frame(float *o, const float *A, const float *B, float w)
{
    float a[4], b[4], t[3], l = 0.0f;
    int i;
    mat_quat(A, a);
    mat_quat(B, b);
    for (i = 0; i < 4; i++) l += a[i] * b[i];
    l = l < 0.0f ? -w : w;
    for (i = 0; i < 4; i++) a[i] = a[i] * (1.0f - w) + b[i] * l;
    for (i = 0; i < 3; i++) t[i] = A[i * 4 + 3] + (B[i * 4 + 3] - A[i * 4 + 3]) * w;
    quat_mat(a, o);
    for (i = 0; i < 3; i++) o[i * 4 + 3] = t[i];
}

static V3 xform(int b, const float *p)
{
    const float *M = bm[b];
    return v3(M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3],
              M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7],
              M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11]);
}

static float bv[MAX_BONES][12];      /* osso -> camera */
static float (*bvu)[12] = bv;        /* ossos da malha que esta sendo desenhada: os do corpo ou os do cabelo (pelo_ossos) */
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
    if (rg == REG_COLO) return col(look && look->semcolo ? -1.0f : 128.0f, 128.0f, 128.0f);
    if (!rg || !look || !look->armor) return col(128.0f, 128.0f, 128.0f);
    return look->armor[rg - 1];
}

/* textura das malhas de roupa que estao sendo montadas ou desenhadas: TX_OUTFIT (heroi), TX_NPC ou TX_NPCFAR */
static int fit_tex = TX_OUTFIT;
/* cabecas: TX_HEAD (imagem inteira) ou TX_HEADFAR; a mesma o quadro todo, porque as malhas podem ser de mais de uma pessoa */
static int head_tex = TX_HEADFAR;
void skin_heads_near(int on) { head_tex = on ? TX_HEAD : TX_HEADFAR; }
static const TexImage *head_img(const SkinModel *m) { return &cabeca_tex[m == &skin_hero_f]; }
/* imagem dos triangulos marcados com 128: a da cabeca ou, nas malhas com rig, a folha dos fios */
static int cab_tex(const SkinMesh *s) { return !s->rig ? head_tex : head_tex == TX_HEAD ? TX_HAIR : TX_HAIRFAR; }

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
    else if (fl & 8) {
        c = col(c.r * look->skin.r, c.g * look->skin.g, c.b * look->skin.b);
        if (s->pelo && s->pelo[v]) {        /* raiz do cabelo e da barba escurecendo a pele */
            float m = ((float)(s->pelo[v] >> 4) * look->couro + (float)(s->pelo[v] & 15) * look->barba) * (1.0f / 15.0f);
            float h = 0.50f, k = 0.22f;
            if (look->couro > 0.8f && (s->pelo[v] >> 4)) { h = 0.40f; k = 0.08f; m *= 1.12f; }      /* debaixo do cabelo cheio: escuro como a raiz, senao aparece pele entre as mechas */
            if (m > 0.0f) c = colmix(c, col(look->hair.r * h + c.r * k, look->hair.g * h + c.g * k, look->hair.b * h + c.b * k), m > 1.0f ? 1.0f : m);
        }
    } else if (fl & 128) {
        if (fl & 32) c = col(c.r * look->iris.r * (1.0f / 128.0f), c.g * look->iris.g * (1.0f / 128.0f), c.b * look->iris.b * (1.0f / 128.0f));
    } else if (s->uv) {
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

/* pontos e normais da malha com o rosto desta aparencia (rosto.h), ou NULL quando valem os do modelo */
static float dyn_p[MAX_VERTS][3], dyn_n[MAX_VERTS][3];

/* z da pele da frente em (x, y), so nos triangulos da lista; P = pontos da malha */
static float pele_z(const SkinMesh *s, const float (*P)[3], const unsigned short *lista, int n, float x, float y)
{
    float zm = -9.0f;
    int i;
    for (i = 0; i < n; i++) {
        const unsigned short *t = s->tris + lista[i] * 3;
        const float *a = P[t[0]], *b = P[t[1]], *c = P[t[2]];
        float d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]), u, v, z;
        if (d < 1e-9f) continue;                       /* de costas ou em pe */
        u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d;
        v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / d;
        if (u < -0.02f || v < -0.02f || u + v > 1.02f) continue;
        z = a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v;
        if (z > zm) zm = z;
    }
    return zm;
}
/* a sobrancelha tem mais pontos que a pele embaixo dela: depois do ajuste volta a ficar na mesma altura acima da pele. No carregamento, no
   rosto do modelo, mede a altura de cada ponto e guarda os triangulos da pele mais perto dele; depois so olha esses */
#define SOB_MAX 64
#define SOB_VIZ 20
static short sob_v[2][SOB_MAX], sob_n[2];
static float sob_alto[2][SOB_MAX];
static unsigned short sob_viz[2][SOB_MAX][SOB_VIZ];
static void mede_sobrancelha(const SkinMesh *s, int sexo)
{
    const float (*P)[3] = (const float (*)[3])s->pos;
    short *vs = sob_v[sexo];
    int i, j, k, n = 0, m;
    for (i = 0; i < s->ntris; i++) if (s->flags[i] & 16) for (k = 0; k < 3; k++) {
        int v = s->tris[i * 3 + k];
        for (j = 0; j < n && vs[j] != v; j++) {}
        if (j < n || n == SOB_MAX) continue;
        while (j > 0 && vs[j - 1] > v) { vs[j] = vs[j - 1]; j--; }
        vs[j] = (short)v; n++;
    }
    for (i = 0; i < n; i++) {
        const float *p = P[vs[i]];
        unsigned short *q = sob_viz[sexo][i];
        float d[SOB_VIZ], z;
        for (j = m = 0; j < s->ntris; j++) {
            const unsigned short *t = s->tris + j * 3;
            float x, y;
            if (!(s->flags[j] & 8) || s->nrm[t[0] * 3 + 2] < 0) continue;
            x = (P[t[0]][0] + P[t[1]][0] + P[t[2]][0]) * (1.0f / 3.0f) - p[0]; y = (P[t[0]][1] + P[t[1]][1] + P[t[2]][1]) * (1.0f / 3.0f) - p[1];
            x = x * x + y * y;
            if (m == SOB_VIZ && x >= d[m - 1]) continue;
            k = m < SOB_VIZ ? m++ : m - 1;
            while (k > 0 && d[k - 1] > x) { d[k] = d[k - 1]; q[k] = q[k - 1]; k--; }
            d[k] = x; q[k] = (unsigned short)j;
        }
        z = pele_z(s, P, q, m, p[0], p[1]);
        sob_alto[sexo][i] = z > -1.0f ? p[2] - z : 0.001f;
    }
    sob_n[sexo] = (short)n;
}
static void assenta_sobrancelha(const SkinMesh *s, int sexo, float grossa)
{
    const float (*P)[3] = (const float (*)[3])dyn_p;
    const short *vs = sob_v[sexo];
    int i, j, k, n;
    if (!sob_n[sexo]) mede_sobrancelha(s, sexo);
    n = sob_n[sexo];
    for (i = 0; i + 2 < n; i += 3) for (k = 0; k < 3; k += 2) {        /* cada coluna: ponto de cima, do meio e de baixo */
        float *a = dyn_p[vs[i + k]], *m = dyn_p[vs[i + 1]];
        a[0] = m[0] + (a[0] - m[0]) * grossa; a[1] = m[1] + (a[1] - m[1]) * grossa;
    }
    for (i = 0; i < n; i++) {
        float *p = dyn_p[vs[i]], z = pele_z(s, P, sob_viz[sexo][i], SOB_VIZ, p[0], p[1]);
        for (j = 0; j < 3 && z < -1.0f; j += 2) if (i % 3 != 1 && i / 3 * 3 + 1 < n)      /* fugiu dos seus: tenta os dos vizinhos da coluna */
            z = pele_z(s, P, sob_viz[sexo][i / 3 * 3 + (i % 3 ? 2 - j : j)], SOB_VIZ, p[0], p[1]);
        if (z > -1.0f) p[2] = z + sob_alto[sexo][i];
    }
}

/* o que esta em dyn_p agora: a cabeca e as marcas dela usam o mesmo rosto, que e calculado uma vez so */
static const SkinMesh *dyn_s;
static const Rosto *dyn_r;
static int dyn_ver;
static int muda_rosto(const SkinMesh *s, const SkinLook *look) { return s->rosto && look && look->rosto && look->rosto->muda && s->nverts <= MAX_VERTS; }
static int rosto_feito(const SkinMesh *s, const SkinLook *look) { return dyn_s == s && dyn_r == look->rosto && dyn_ver == look->rosto->ver[ROSTO_PELE]; }
/* corpo sem roupa: a malha com os musculos deste ajuste (dyn_ver guarda qual) */
static int com_musculo(const SkinMesh *s, const SkinLook *look)
{
    const signed char *m = s->mus, *n = s->nrm;
    const float *p = s->pos;
    float t, k;
    int i;
    if (!look || !look->musculo || s->nverts > MAX_VERTS) return 0;
    if (dyn_s == s && !dyn_r && dyn_ver == look->musculo) return 1;
    t = (float)look->musculo * (1.0f / 5.0f);
    if (t < 0.0f) t *= 0.7f;
    k = t * 0.000125f;
    for (i = 0; i < s->nverts; i++, p += 3, n += 3, m += 6) {
        float x = (float)n[0] + (float)m[3] * t, y = (float)n[1] + (float)m[4] * t, z = (float)n[2] + (float)m[5] * t, l = 127.0f / sqrtf(x * x + y * y + z * z + 1.0f);
        dyn_p[i][0] = p[0] + (float)m[0] * k; dyn_p[i][1] = p[1] + (float)m[1] * k; dyn_p[i][2] = p[2] + (float)m[2] * k;
        dyn_n[i][0] = x * l; dyn_n[i][1] = y * l; dyn_n[i][2] = z * l;
    }
    dyn_s = s; dyn_r = 0; dyn_ver = look->musculo;
    return 1;
}
/* 1 = dyn_p e dyn_n tem os pontos e as normais desta malha com os ajustes desta aparencia */
static int com_rosto(const SkinMesh *s, const SkinLook *look)
{
    if (s->mus) return com_musculo(s, look);
    if (!muda_rosto(s, look)) return 0;
    if (rosto_feito(s, look)) return 1;
    rosto_pontos(look->rosto, s->pos, s->nrm, s->nverts, dyn_p, dyn_n);
    if (s->rosto == ROSTO_PELE && s->pelo && s->uv) assenta_sobrancelha(s, look->rosto->sexo, look->rosto->grossa);
    dyn_s = s; dyn_r = look->rosto; dyn_ver = look->rosto->ver[ROSTO_PELE];
    return 1;
}

/* ---------- marcas do rosto (marcas.h) ----------
   Cada desenho pega os triangulos da pele debaixo dele, recorta no retangulo da folha e sobe um fio de cabelo. O que cai em pedaco vazio da
   folha nao entra. Uma malha so por pessoa, com todos os desenhos dela, do mais fundo (rugas) ao de cima (pintura) */
static const SkinMesh marca_chave[2] = { { .rosto = 1 }, { .rosto = 1 } };      /* no lugar da malha, que e montada na hora (homem, mulher) */
typedef struct { float p[3], n[3], w, s, t; int b0, b1; } MarcaV;

void skin_marcas_init(void)
{
    ((SkinPart *)skin_hero_m.parts)[HP_MARCAS].lod[0] = &marca_chave[0];
    ((SkinPart *)skin_hero_f.parts)[HP_MARCAS].lod[0] = &marca_chave[1];
    mede_sobrancelha(&cabeca_malha[0][0], 0); mede_sobrancelha(&cabeca_malha[1][0], 1);
}

int skin_tem_marca(const SkinLook *l) { return l->marca[LM_IDADE] | l->marca[LM_SARDAS] | l->marca[LM_MAQUIAGEM] | l->marca[LM_CICATRIZ] | l->marca[LM_PINTURA]; }

/* corta o poligono em k * coord >= k * lim (eixo 0: s, 1: t) */
static int marca_corta(MarcaV *v, int n, int eixo, float k, float lim)
{
    MarcaV o[10];
    int i, j, m = 0;
    for (i = 0; i < n; i++) {
        const MarcaV *a = &v[i], *b = &v[(i + 1) % n];
        float da = k * ((eixo ? a->t : a->s) - lim), db = k * ((eixo ? b->t : b->s) - lim);
        if (da >= 0.0f) o[m++] = *a;
        if ((da >= 0.0f) != (db >= 0.0f) && m < 9) {
            float f = da / (da - db);
            MarcaV *q = &o[m++];
            *q = *a;
            for (j = 0; j < 3; j++) { q->p[j] += (b->p[j] - a->p[j]) * f; q->n[j] += (b->n[j] - a->n[j]) * f; }
            q->s += (b->s - a->s) * f; q->t += (b->t - a->t) * f; q->w += (b->w - a->w) * f;
        }
        if (m >= 9) break;
    }
    memcpy(v, o, sizeof(MarcaV) * (size_t)m);
    return m;
}

typedef void (*MarcaFn)(const MarcaV *a, const MarcaV *b, const MarcaV *c, Col cor);
/* chama fn para cada triangulo; devolve quantos */
static int marcas_monta(int sexo, const SkinLook *look, MarcaFn fn)
{
    const SkinMesh *s = &cabeca_malha[sexo][0];
    int ro = com_rosto(s, look), i, j, k, d, lado, tot = 0, nd = 0;
    struct { unsigned char cel, vira, tinta; } ds[12];
    float *ps = vnx, *pt = vny, *a0t = vlight, *a1t = vfog, *b0t = anc_p[0], *b1t = anc_n[0];      /* rascunhos: a malha da cabeca cabe folgada */
#define DES(c, v, q) if (nd < 12) { ds[nd].cel = (unsigned char)(c); ds[nd].vira = (v); ds[nd].tinta = (q); nd++; }
    for (i = 0; i < look->marca[LM_IDADE] && i < 2; i++) DES(MC_IDADE, 0, 0)
    for (i = 0; i < look->marca[LM_SARDAS] && i < 2; i++) DES(MC_SARDAS, i, 0)
    if (look->marca[LM_MAQUIAGEM] & 1) DES(MC_OLHOS, 0, 0)
    if (look->marca[LM_MAQUIAGEM] & 2) DES(MC_BOCA, 0, 0)
    if ((k = look->marca[LM_CICATRIZ]) > 0 && k < N_CICATRIZ) for (i = 0; i < marca_n[k - 1]; i++) DES(marca_ini[k - 1] + i, 0, 0)
    if ((k = look->marca[LM_PINTURA] + N_CICATRIZ - 1) > N_CICATRIZ - 1 && k < N_CICATRIZ + N_PINTURA - 1) for (i = 0; i < marca_n[k - 1]; i++) DES(marca_ini[k - 1] + i, 0, 1)
#undef DES
    for (i = 0; i < s->nverts; i++) rosto_plano(sexo, s->pos + i * 3, &ps[i], &pt[i]);
    for (i = 0; i < s->ntris; i++) {                     /* a caixa de cada triangulo da pele, uma vez para todos os desenhos */
        const unsigned short *t = s->tris + i * 3;
        a0t[i] = 9.0f; a1t[i] = -9.0f; b0t[i] = 9.0f; b1t[i] = -9.0f;
        if (!(s->flags[i] & 8)) continue;
        for (j = 0; j < 3; j++) {
            float x = ps[t[j]], y = pt[t[j]];
            if (x < a0t[i]) a0t[i] = x;
            if (x > a1t[i]) a1t[i] = x;
            if (y < b0t[i]) b0t[i] = y;
            if (y > b1t[i]) b1t[i] = y;
        }
    }
    for (d = 0; d < nd; d++) {
        const MarcaCel *c = &marca_cel[ds[d].cel];
        Col cor = ds[d].tinta ? tinta_cor[look->marca[LM_TINTA] % N_TINTA] : col(170.0f * look->skin.r, 118.0f * look->skin.g, 82.0f * look->skin.b);
        for (lado = 1; lado >= (c->espelha ? -1 : 1); lado -= 2)
            for (i = 0; i < s->ntris; i++) {
                const unsigned short *t = s->tris + i * 3;
                MarcaV v[10];
                float a0 = lado > 0 ? a0t[i] : -a1t[i], a1 = lado > 0 ? a1t[i] : -a0t[i], b0 = b0t[i], b1 = b1t[i];
                int n = 3, cheio = 0, nb = 0, bo[6], pe[6];
                if (a1 < c->s0 || a0 > c->s1 || b1 < c->t0 || b0 > c->t1 || a1 - a0 > 0.10f || !(s->flags[i] & 8)) continue;
                for (j = 0; j < 6; j++) {                /* os dois ossos que mais mandam no triangulo (cabeca, mandibula ou pescoco) */
                    int q = t[j >> 1], b = s->wb[q * 2 + (j & 1)], w = j & 1 ? 255 - s->ww[q] : s->ww[q];
                    for (k = 0; k < nb && bo[k] != b; k++) {}
                    if (k == nb) { bo[nb] = b; pe[nb++] = 0; }
                    pe[k] += w;
                }
                for (k = 1; k < nb; k++) if (pe[k] > pe[0]) { j = pe[0]; pe[0] = pe[k]; pe[k] = j; j = bo[0]; bo[0] = bo[k]; bo[k] = j; }
                for (k = 2; k < nb; k++) if (pe[k] > pe[1]) { j = pe[1]; pe[1] = pe[k]; pe[k] = j; j = bo[1]; bo[1] = bo[k]; bo[k] = j; }
                if (nb == 1) bo[1] = bo[0];
                for (j = 0; j < 3; j++) {
                    int q = t[j], w0 = 0, w1 = 0;
                    const float *p = ro ? dyn_p[q] : s->pos + q * 3;
                    for (k = 0; k < 2; k++) {
                        int b = s->wb[q * 2 + k], w = k ? 255 - s->ww[q] : s->ww[q];
                        if (b == bo[0]) w0 += w; else if (b == bo[1]) w1 += w;
                    }
                    v[j].b0 = bo[0]; v[j].b1 = bo[1]; v[j].w = w0 + w1 ? (float)w0 / (float)(w0 + w1) : 1.0f;
                    for (k = 0; k < 3; k++) {
                        v[j].n[k] = ro ? dyn_n[q][k] : (float)s->nrm[q * 3 + k];
                        v[j].p[k] = p[k] + v[j].n[k] * (0.00025f / 127.0f);
                    }
                    v[j].s = ps[q] * (float)lado; v[j].t = pt[q];
                }
                if (a0 < c->s0) n = marca_corta(v, n, 0, 1.0f, c->s0);
                if (a1 > c->s1) n = marca_corta(v, n, 0, -1.0f, c->s1);
                if (b0 < c->t0) n = marca_corta(v, n, 1, 1.0f, c->t0);
                if (b1 > c->t1) n = marca_corta(v, n, 1, -1.0f, c->t1);
                if (n < 3) continue;
                a0 = b0 = 999.0f; a1 = b1 = -999.0f;
                for (j = 0; j < n; j++) {                /* s, t -> pontos da folha */
                    float x = (v[j].s - c->s0) / (c->s1 - c->s0), y = (c->t1 - v[j].t) / (c->t1 - c->t0);
                    if (ds[d].vira) x = 1.0f - x;
                    x = (float)c->x + x * (float)c->w; y = (float)c->y + y * (float)c->h;
                    if (c->espelha && x < (float)c->x + 0.5f) x = (float)c->x + 0.5f;
                    v[j].s = x * (1.0f / 256.0f); v[j].t = y * (1.0f / 256.0f);
                    if (x < a0) a0 = x;
                    if (x > a1) a1 = x;
                    if (y < b0) b0 = y;
                    if (y > b1) b1 = y;
                }
                for (k = (int)b0 >> 3; k <= (int)b1 >> 3 && k < 32; k++) for (j = (int)a0 >> 3; j <= (int)a1 >> 3 && j < 32; j++) cheio |= marca_ocup[k] >> j & 1;
                if (!cheio) continue;
                for (j = 1; j + 1 < n; j++) {
                    tot++;
                    fn(&v[0], &v[j], &v[j + 1], cor);
                }
            }
    }
    return tot;
}

/* guarda os triangulos no rascunho, ja empacotados */
static int marca_nt;
static void marca_guarda(const MarcaV *a, const MarcaV *b, const MarcaV *c, Col k)
{
    const MarcaV *v[3];
    int i, j;
    PkV *o = rasc.pk + marca_nt * 3;
    if (marca_nt * 3 + 3 > (int)(sizeof rasc.pk / sizeof rasc.pk[0])) return;
    marca_nt++;
    v[0] = a; v[1] = b; v[2] = c;
    for (i = 0; i < 3; i++, o++) {
        for (j = 0; j < 3; j++) { o->e.p[j] = (short)comp_i16(v[i]->p[j] * (32768.0f / CSK_ESC)); o->e.n[j] = (signed char)comp_s8(v[i]->n[j]); }
        o->e.p[3] = (short)comp_i16(v[i]->w * 32768.0f); o->e.n[3] = (signed char)(AMB_PELE * 16.0f);
        o->e.c[0] = (unsigned char)comp_u8(k.r); o->e.c[1] = (unsigned char)comp_u8(k.g); o->e.c[2] = (unsigned char)comp_u8(k.b); o->e.c[3] = 128;
        o->e.t[0] = (unsigned short)(v[i]->s * 32768.0f + 0.5f); o->e.t[1] = (unsigned short)(v[i]->t * 32768.0f + 0.5f);
        o->e.t[2] = (unsigned short)CSK_OSSO(v[i]->b0); o->e.t[3] = (unsigned short)CSK_OSSO(v[i]->b1);
    }
}
static int build_vu_marcas(int sexo, const SkinLook *look)
{
    int i, tex = head_tex == TX_HEAD ? TX_HAIR : TX_HAIRFAR;
    if (!look || !skin_tem_marca(look) || !plat_tex0(tex)) return -1;
    marca_nt = 0;
    marcas_monta(sexo, look, marca_guarda);
    if (!marca_nt || !vu1_mesh_begin2(marca_nt)) return -1;
    vu1_mesh_char();
    for (i = 0; i < marca_nt; i++) vu1_mesh_tri(vu1_tex_fit(tex));
    if (!vu1_mesh_layout()) return -1;
    for (i = 0; i < marca_nt; i++) {
        unsigned char *blk;
        int tipo, n, v = vu1_char_tri(&blk, &tipo, &n);
        const PkV *q = &rasc.pk[i * 3];
        if (v >= 0) csk_poe(blk, tipo, n, v, q, q + 1, q + 2);
    }
    return vu1_mesh_end();
}

#ifdef HOST_BUILD
/* no simulador as marcas vao direto, como o resto do personagem */
static float marca_ns;
static void marca_ee(const MarcaV *a, const MarcaV *b, const MarcaV *c, Col k)
{
    const MarcaV *v[3];
    VV o[3];
    V3 L = r_sun_view();
    int i;
    v[0] = a; v[1] = b; v[2] = c;
    for (i = 0; i < 3; i++) {
        const float *M = bvu[v[i]->b0], *N = bvu[v[i]->b1], *p = v[i]->p, *n = v[i]->n;
        float w0 = v[i]->w, w1 = 1.0f - w0, d, x = 0, y = 0, z = 0;
        x = (M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3]) * w0 + (N[0] * p[0] + N[1] * p[1] + N[2] * p[2] + N[3]) * w1;
        y = (M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7]) * w0 + (N[4] * p[0] + N[5] * p[1] + N[6] * p[2] + N[7]) * w1;
        z = (M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11]) * w0 + (N[8] * p[0] + N[9] * p[1] + N[10] * p[2] + N[11]) * w1;
        o[i].x = x; o[i].y = y; o[i].z = z;
        r_vv_prep(&o[i]);
        d = ((M[0] * n[0] + M[1] * n[1] + M[2] * n[2]) * L.x + (M[4] * n[0] + M[5] * n[1] + M[6] * n[2]) * L.y + (M[8] * n[0] + M[9] * n[1] + M[10] * n[2]) * L.z) / (127.0f * marca_ns);
        d = AMB_PELE + 0.62f * (d > 0.0f ? d : 0.0f);
        o[i].r = clampf(k.r, 0, 255) * d; o[i].g = clampf(k.g, 0, 255) * d; o[i].b = clampf(k.b, 0, 255) * d; o[i].u = v[i]->s; o[i].v = v[i]->t;
    }
    if (o[0].oc & o[1].oc & o[2].oc) return;
    r_tri_view_tex(&o[0], &o[1], &o[2], head_tex == TX_HEAD ? TX_HAIR : TX_HAIRFAR);
}
#endif

static void draw_mesh(const SkinMesh *s, float nscale, Col tint, float amt, const SkinLook *look)
{
    int i, ctex = cab_tex(s), ro = com_rosto(s, look);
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
            vlight[i] = AMB_PELE + 0.62f * (d > 0.0f ? d : 0.0f);
        }
    } else
    for (i = 0; i < s->nverts; i++) {
        const float *p = ro ? dyn_p[i] : s->pos + i * 3;
        int b0 = s->wb[i * 2], b1 = s->wb[i * 2 + 1];
        const float *M = bvu[b0];
        float x = M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3];
        float y = M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7];
        float z = M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11];
        float nx = (float)s->nrm[i * 3], ny = (float)s->nrm[i * 3 + 1], nz = (float)s->nrm[i * 3 + 2], d;
        VV *v = &vview[i];
        if (ro) { nx = dyn_n[i][0]; ny = dyn_n[i][1]; nz = dyn_n[i][2]; }
        if (b1 != b0 && s->ww[i] < 253) {
            const float *N = bvu[b1];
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
        vlight[i] = AMB_PELE + 0.62f * (d > 0.0f ? d : 0.0f);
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
                k0 = k1 = k2 = AMB_PELE + 0.62f * (dd > 0.0f ? dd : 0.0f);
            } else {
                k0 = vlight[i0]; k1 = vlight[i1]; k2 = vlight[i2];
            }
        }
        if (s->uv && fit_tint(s, i, look).r < 0.0f) continue;      /* peca que esta aparencia nao usa */
        if ((fl & 128) && s->uv && plat_tex_queue(ctex)) {
            /* cabeca: a cor (pele, cabelo, iris) por vertice vezes a imagem */
            const unsigned short *t0 = s->uv + i0 * 2, *t1 = s->uv + i1 * 2, *t2 = s->uv + i2 * 2;
            Col q0 = corner_color(s, i, i0, look), q1 = corner_color(s, i, i1, look), q2 = corner_color(s, i, i2, look);
            q0 = col(q0.r * k0, q0.g * k0, q0.b * k0); q1 = col(q1.r * k1, q1.g * k1, q1.b * k1); q2 = col(q2.r * k2, q2.g * k2, q2.b * k2);
            if (amt > 0.0f) { q0 = colmix(q0, tint, amt); q1 = colmix(q1, tint, amt); q2 = colmix(q2, tint, amt); }
            a0.r = q0.r; a0.g = q0.g; a0.b = q0.b; a0.u = t0[0] * (1.0f / 32768.0f); a0.v = t0[1] * (1.0f / 32768.0f);
            a1.r = q1.r; a1.g = q1.g; a1.b = q1.b; a1.u = t1[0] * (1.0f / 32768.0f); a1.v = t1[1] * (1.0f / 32768.0f);
            a2.r = q2.r; a2.g = q2.g; a2.b = q2.b; a2.u = t2[0] * (1.0f / 32768.0f); a2.v = t2[1] * (1.0f / 32768.0f);
            r_tri_view_tex(&a0, &a1, &a2, ctex);
            continue;
        }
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
        if ((fl & (32 | 128)) == 32 && !s->nanc) {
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
static Col look_pal[4][7];           /* a paleta da roupa deles: o ponteiro pode ser o mesmo com outras cores (roupa de baixo: tom de pele e linho) */
static void look_guarda(int slot, const SkinLook *look)
{
    look_last[slot] = *look;
    if (look->armor) memcpy(look_pal[slot], look->armor, sizeof look_pal[slot]);
}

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

static unsigned char pk_classe[MAX_VERTS], pk_pronto[MAX_VERTS];
/* cada vertice e usado por uns 3 a 5 triangulos: a conta e feita uma vez so, no primeiro, e os outros so copiam */
static void pk_vert(const SkinMesh *s, int i, int ro, PkV *o)
{
    const float *p = ro ? dyn_p[i] : s->pos + i * 3;
    o->e.p[0] = (short)comp_i16(p[0] * (32768.0f / CSK_ESC)); o->e.p[1] = (short)comp_i16(p[1] * (32768.0f / CSK_ESC)); o->e.p[2] = (short)comp_i16(p[2] * (32768.0f / CSK_ESC));
    o->e.p[3] = (short)((s->ww[i] * 32767 + 127) / 255);
    if (ro) { o->e.n[0] = (signed char)comp_s8(dyn_n[i][0]); o->e.n[1] = (signed char)comp_s8(dyn_n[i][1]); o->e.n[2] = (signed char)comp_s8(dyn_n[i][2]); }
    else { o->e.n[0] = s->nrm[i * 3]; o->e.n[1] = s->nrm[i * 3 + 1]; o->e.n[2] = s->nrm[i * 3 + 2]; }
    o->e.n[3] = (signed char)(AMB_PELE * 16.0f);
    if (s->uv) { o->e.t[0] = s->uv[i * 2]; o->e.t[1] = s->uv[i * 2 + 1]; }
    o->e.t[2] = (unsigned short)CSK_OSSO(s->wb[i * 2]); o->e.t[3] = (unsigned short)CSK_OSSO(s->wb[i * 2 + 1]);
}
static unsigned int pk_cor(Col c) { return (unsigned)comp_u8(c.r) | (unsigned)comp_u8(c.g) << 8 | (unsigned)comp_u8(c.b) << 16 | 0x80000000u; }
/* monta a malha da parte na VU1 em duas passadas (sem buffer do tamanho dela): a textura de cada triangulo, depois os vertices */
static int build_vu_mesh(const SkinMesh *s, const SkinLook *look)
{
    int i, k, ctex = cab_tex(s), tex_ok = s->uv && plat_tex0(fit_tex), cab_ok = s->uv && plat_tex0(ctex), ro;
    if (!vu1_mesh_begin2(s->ntris)) return -1;
    vu1_mesh_char();
    for (i = 0; i < s->ntris; i++) {
        int fl = s->flags[i], kind = 0;
        if (s->uv && fit_tint(s, i, look).r < 0.0f) continue;
        if (fl & 128) kind = cab_ok ? vu1_tex_fit(ctex) : 0;
        else if ((fl & 64) && tex_ok) kind = vu1_tex_fit(fit_tex);
#ifndef LDN_NOMETAL
        else if (fl & 32) kind = vu1_tex_metal(TX_METAL);
#endif
        vu1_mesh_tri(kind);
    }
    if (!vu1_mesh_layout()) return -1;
    ro = com_rosto(s, look);
    memset(pk_classe, 0, (size_t)s->nverts);
    memset(pk_pronto, 0, (size_t)s->nverts);
    for (i = 0; i < s->ntris; i++) {
        int fl = s->flags[i], tipo, nv, vi, amb = 0;
        int roupa = (fl & (64 | 128)) == 64 && tex_ok;      /* tecido com a imagem dele: so a tinta da regiao; o resto, cor por vertice */
        int classe = !s->vcol || roupa ? 0 : fl & 16 ? 1 : fl & 8 ? 2 : fl & 128 ? (fl & 32 ? 3 : 4) : !s->uv ? 5 : -1;      /* o que decide a cor do vertice (corner_color); -1: muda de triangulo para triangulo */
        Col c = s->uv ? fit_tint(s, i, look) : col(128.0f, 128.0f, 128.0f);
        unsigned char *blk;
        unsigned int cor = 0, plana = 0;
        if (s->uv && c.r < 0.0f) continue;      /* peca que esta aparencia nao usa */
        vi = vu1_char_tri(&blk, &tipo, &nv);
        if (vi < 0) break;
        if (!classe) {
            if (!s->uv && !s->vcol) c = tri_color(s, i, look);
            cor = pk_cor(c);
        }
        if (fl & 4) amb = 16;                                                 /* aceso: sem normal, luz cheia */
        else if ((fl & (32 | 128)) == 32) amb = (int)(AMB_METAL * 16.0f);     /* metal: sem breu nas costas */
        if ((fl & 5) == 1) {                                                  /* face plana */
            const float *p0 = s->pos + s->tris[i * 3] * 3, *p1 = s->pos + s->tris[i * 3 + 1] * 3;
            const float *p2 = s->pos + s->tris[i * 3 + 2] * 3;
            V3 fn = v3norm(v3cross(v3(p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]), v3(p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])));
            plana = ((unsigned)comp_s8(fn.x * 127.0f) & 255u) | ((unsigned)comp_s8(fn.y * 127.0f) & 255u) << 8 | ((unsigned)comp_s8(fn.z * 127.0f) & 255u) << 16;
        }
        for (k = 0; k < 3; k++) {
            int v = s->tris[i * 3 + k];
            PkV *o = &rasc.pk[v];
            if (!pk_pronto[v]) { pk_pronto[v] = 1; pk_vert(s, v, ro, o); }
            if (!classe) o->w[3] = cor;
            else if (pk_classe[v] != classe) { o->w[3] = pk_cor(vert_color(s, i, v, look)); pk_classe[v] = (unsigned char)(classe < 0 ? 0 : classe); }
        }
        csk_poe(blk, tipo, nv, vi, &rasc.pk[s->tris[i * 3]], &rasc.pk[s->tris[i * 3 + 1]], &rasc.pk[s->tris[i * 3 + 2]]);
        if (fl & 5 || amb) for (k = 0; k < 3; k++) {
            unsigned int w = rasc.pk[s->tris[i * 3 + k]].w[2];
            ((unsigned int *)(blk + CSK_N(tipo, nv)))[vi + k] = (fl & 5 ? plana : w & 0xffffffu) | (amb ? (unsigned)amb << 24 : w & 0xff000000u);
        }
        if (!classe && s->vcol) pk_classe[s->tris[i * 3]] = pk_classe[s->tris[i * 3 + 1]] = pk_classe[s->tris[i * 3 + 2]] = 0;      /* a cor guardada nestes foi trocada */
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
        float amb = (s->flags[i] & 4) ? 1.0f : AMB_PELE;
        for (k = 0; k < 3; k++) vu1_mesh_vertex(0, 0, 0, 1.0f, 0, 0, 0, amb, c.r, c.g, c.b, 0, 0);
    }
    id = vu1_mesh_end();
    if (id >= 1024) return -1;
    if (id >= 0) dyn_frame[id] = -1;
    return id;
}

static int build_any(const SkinMesh *s, const SkinLook *look)
{
    if (s == &marca_chave[0] || s == &marca_chave[1]) return build_vu_marcas(s == &marca_chave[1], look);
    return s->nanc ? build_vu_anchored(s, look) : build_vu_mesh(s, look);
}

static void update_anchored(const SkinMesh *s, int id, float nscale)
{
    int i;
    dyn_s = 0;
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
        if (slot < 4) { look_model[slot] = m; look_guarda(slot, look); }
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
        if (slot < 4) { look_model[slot] = m; look_guarda(slot, look); }
    }
}

int skin_vu_model_ready(const SkinModel *m)
{
    int k, l;
    if (!vu1_ready()) return 0;
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            if (l == 1 && s == m->parts[k].lod[0]) continue;
            if (vu_of(s) < 0) return 0;
        }
    return 1;
}

int skin_vu_model_build(const SkinModel *m)
{
    int k, l;
    if (!vu1_ready() || skin_vu_model_ready(m)) return 0;
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            if (l == 1 && s == m->parts[k].lod[0]) continue;
            vu_need(s, 0);   /* -2 monta agora; -1 (nao coube) tenta de novo no ritmo do vu_need */
        }
    return 1;
}

void skin_vu_model_free(const SkinModel *m) { skin_vu_release(m, 0); }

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

/* o que da aparencia muda esta malha: 1 pele, 2 cabelo, 4 roupa (armor e under), 8 raiz do cabelo e da barba, 16 iris; 32, 64 e 128: ajustes
   de rosto na pele, na barba e no cabelo; 256: marcas; 512: colo da cabeca; 1024: musculos */
static int mesh_uses(const SkinMesh *s)
{
    int i, u = 0;
    if (s->reg) u |= s->rosto ? 512 : s->uv ? 4 : 7;
    if (s->pelo) u |= 2 | 8;
    if (s->rosto) u |= 16 << s->rosto;
    if (s->mus) u |= 1024;
    if (s == &marca_chave[0] || s == &marca_chave[1]) return 1 | 32 | 256;
    for (i = 0; i < s->ntris; i++) {
        if (s->flags[i] & 16) u |= 2;
        else if (s->flags[i] & 8) u |= 1;
        else if ((s->flags[i] & (128 | 32)) == (128 | 32)) u |= 16;
    }
    return u;
}

static void vu_recolor(const SkinModel *m, const SkinLook *look)
{
    int k, l, i, slot, mudou = 0;
    const SkinLook *a;
    for (slot = 0; slot < 4; slot++) if (look_model[slot] == m) break;
    if (slot == 4) return;
    a = &look_last[slot];
    if (!a->armor != !look->armor || (look->armor && memcmp(look_pal[slot], look->armor, sizeof look_pal[slot]))) mudou |= 4;
    if (!mudou && !memcmp(a, look, sizeof(SkinLook))) return;
    if (memcmp(&a->skin, &look->skin, sizeof(Col))) mudou |= 1;
    if (memcmp(&a->hair, &look->hair, sizeof(Col))) mudou |= 2;
    if (memcmp(&a->under, &look->under, sizeof(Col))) mudou |= 4;
    if (a->couro != look->couro || a->barba != look->barba) mudou |= 8;
    if (memcmp(&a->iris, &look->iris, sizeof(Col))) mudou |= 16;
    for (i = 0; i < 3; i++) if (a->rosto != look->rosto || a->rv[i] != look->rv[i]) mudou |= 32 << i;
    if (memcmp(a->marca, look->marca, sizeof look->marca)) mudou |= 256;
    if (a->semcolo != look->semcolo) mudou |= 512;
    if (a->musculo != look->musculo) mudou |= 1024;
    look_guarda(slot, look);
    if (!mudou) return;
    if (mudou & (1 | 32 | 256))      /* as marcas sao refeitas quando forem desenhadas */
        for (i = 0; i < nvumap; i++) if (vumap[i].s == m->parts[HP_MARCAS].lod[0] && (vumap[i].s == &marca_chave[0] || vumap[i].s == &marca_chave[1])) {
            if (vumap[i].vu >= 0) vu1_mesh_free(vumap[i].vu);
            vumap[i].vu = -2;
        }
    for (k = 0; k < m->nparts; k++)
        for (l = 0; l < 2; l++) {
            const SkinMesh *s = m->parts[k].lod[l];
            int vu = vu_of(s);
            if (vu < 0 || !(mesh_uses(s) & mudou)) continue;
            if (s->uv || (mesh_uses(s) & mudou & 224)) {      /* outra forma, ou lotes de textura e de cor misturados: remonta (so quando muda a aparencia) */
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
    const SkinMesh *own[32][2];  /* partes com malhas proprias (roupa, cabelo, barba): perto, longe; 0 = as do modelo */
    int fit;                     /* a parte da roupa com textura, -1 = nenhuma */
    const void *fitt;            /* imagem dela */
    short vu[32][2];
    int built;                   /* bit 0: malhas de perto prontas; bit 1: as de longe */
    int feitas[2];               /* cada versao vem em mais de um quadro: por onde continuar + 1 (0 = nenhuma em andamento) */
    int adiantou;                /* o rosto ajustado ja foi calculado num quadro antes, falta a malha dele */
    int miss;                    /* faltou memoria para alguma: tenta de novo de tempos em tempos */
} Variant;
static Variant variants[MAX_VARIANTS];
static int nvariants;

static const SkinMesh *var_mesh(const Variant *v, int k, int l) { return v->own[k][l] ? v->own[k][l] : v->m->parts[k].lod[l]; }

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
    v->built = v->feitas[0] = v->feitas[1] = v->adiantou = 0;
    v->fit = -1;
    memset(v->own, 0, sizeof(v->own));
    for (k = 0; k < 32; k++) v->vu[k][0] = v->vu[k][1] = -1;
    (void)l;
    return nvariants++;
}

void skin_variant_wear(int vi, int part, const SkinMesh *near_, const SkinMesh *far_, const void *tex)
{
    Variant *v;
    if (vi < 0 || vi >= nvariants) return;
    v = &variants[vi];
    v->fit = part; v->fitt = tex;
    skin_variant_part(vi, part, near_, far_);
}

void skin_variant_part(int vi, int part, const SkinMesh *near_, const SkinMesh *far_)
{
    Variant *v;
    if (vi < 0 || vi >= nvariants) return;
    v = &variants[vi];
    v->own[part][0] = near_; v->own[part][1] = far_;
    v->parts |= 1u << part;
}

const void *skin_variant_tex(int vi) { return vi >= 0 && vi < nvariants && variants[vi].fit >= 0 ? variants[vi].fitt : 0; }

/* malha igual ja montada por outra aparencia (mesma malha e mesmas cores que contam nela): boca e cilios de todos,
   cabeca de quem tem o mesmo tom de pele, o guarda com a espada na mao ou na bainha... fica uma vez so na memoria */
static int tem_malhas(const Variant *v) { return v->built | v->feitas[0] | v->feitas[1]; }
static int variant_twin(const Variant *v, int k, int l)
{
    const SkinMesh *s = var_mesh(v, k, l);
    int i, u = -1;
    for (i = 0; i < nvariants; i++) {
        const Variant *o = &variants[i];
        if (o == v || !tem_malhas(o) || o->vu[k][l] < 0 || var_mesh(o, k, l) != s) continue;
        if (u < 0) u = mesh_uses(s);
        if ((u & 224) && !l && o->look.rosto != v->look.rosto) continue;      /* de longe o rosto e o do modelo, igual para todos */
        if ((u & 256) && memcmp(o->look.marca, v->look.marca, sizeof v->look.marca)) continue;
        if ((u & 8) && (o->look.couro != v->look.couro || o->look.barba != v->look.barba)) continue;
        if ((u & 16) && memcmp(&o->look.iris, &v->look.iris, sizeof(Col))) continue;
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
        if (o == v || !tem_malhas(o)) continue;
        for (k = 0; k < 32; k++) if (o->vu[k][0] == id || o->vu[k][1] == id) return 1;
    }
    return 0;
}

/* a parte k no nivel l se ja existe: a do outro nivel (peca pequena, um nivel so) ou a de outra aparencia igual; -1 = tem que montar */
static int variant_have(const Variant *v, int k, int l)
{
    if (v->vu[k][1 - l] >= 0 && var_mesh(v, k, 1) == var_mesh(v, k, 0)) return v->vu[k][1 - l];
    return variant_twin(v, k, l);
}
static int variant_build_part(Variant *v, int k, int l)
{
    int id;
    SkinLook lk;
    if (!(v->parts & (1u << k)) || !vu1_ready()) return -1;
    if (!var_mesh(v, k, l)->ntris) return -1;                /* nada neste nivel (a saia de longe vem na malha do corpo) */
    id = variant_have(v, k, l);
    if (id >= 0) return id;
    if ((var_mesh(v, k, l) == &marca_chave[0] || var_mesh(v, k, l) == &marca_chave[1]) && !skin_tem_marca(&v->look)) return -1;      /* sem desenho no rosto: nada a montar */
    lk = v->look;
    if (l) lk.rosto = 0;
    fit_tex = l ? TX_NPCFAR : TX_NPC;
    id = build_any(var_mesh(v, k, l), &lk);
    fit_tex = TX_OUTFIT;
    if (id < 0) v->miss = 1;
    return id;
}

/* o trabalho de montar a parte k, em milhares de instrucoes (medido) */
static int parte_custo(const Variant *v, int k, int l)
{
    const SkinMesh *s = var_mesh(v, k, l);
    if (s == &marca_chave[0] || s == &marca_chave[1]) return !l && skin_tem_marca(&v->look) ? 500 : 0;
    return s->ntris / 4 + s->nverts / 8 + (!l && muda_rosto(s, &v->look) && !rosto_feito(s, &v->look) ? s->nverts / 2 : 0);
}
/* a cabeca primeiro e logo depois as marcas, que aproveitam o rosto dela; o resto na ordem do modelo */
static int parte_ordem(int i)
{
    if (i < 2) return i ? HP_MARCAS : HP_HEAD;
    i -= 2;
    if (i >= HP_MARCAS) i++;
    if (i >= HP_HEAD) i++;
    return i;
}

/* malhas da aparencia: want = 0 solta tudo, 1 so a versao de longe, 2 a de longe e a de perto. Monta um pedaco por chamada (devolve 1 se
   montou algo agora) e solta o que passou do pedido */
#define MONTA_CUSTO 850        /* por chamada (parte_custo); uma parte maior que isso vai sozinha */
int skin_variant_stream(int vi, int want)
{
    Variant *v;
    int i, k, l, need = want >= 2 ? 3 : want ? 2 : 0;        /* bit 0: perto; bit 1: longe */
    if (vi < 0 || vi >= nvariants) return 0;
    v = &variants[vi];
    for (l = 0; l < 2; l++) {
        if ((need & (1 << l)) || !((v->built & (1 << l)) | v->feitas[l])) continue;
        for (k = 0; k < 32; k++) {
            int id = v->vu[k][l];
            v->vu[k][l] = -1;
            /* peca de um nivel so fica enquanto o outro nivel existir; a que outra aparencia usa tambem */
            if (id >= 0 && id != v->vu[k][1 - l] && !variant_shared(v, id)) vu1_mesh_free(id);
        }
        v->built &= ~(1 << l);
        v->feitas[l] = 0;
        if (!l) v->adiantou = 0;
    }
    for (l = 1; l >= 0; l--) {
        int gasto = 0;
        if (!(need & (1 << l)) || (v->built & (1 << l))) continue;
        for (i = v->feitas[l] ? v->feitas[l] - 1 : 0; i < 32; i++) {
            k = parte_ordem(i);
            if (k >= v->m->nparts || k >= 32 || !(v->parts & (1u << k))) continue;
            if (variant_have(v, k, l) < 0) {
                int c = parte_custo(v, k, l);
                if (gasto && gasto + c > MONTA_CUSTO) { v->feitas[l] = i + 1; return 1; }
                if (!l && c > MONTA_CUSTO && !v->adiantou && muda_rosto(var_mesh(v, k, l), &v->look) && !rosto_feito(var_mesh(v, k, l), &v->look)) {
                    com_rosto(var_mesh(v, k, l), &v->look);      /* rosto num quadro, malha no outro */
                    v->adiantou = 1; v->feitas[l] = i + 1;
                    return 1;
                }
                gasto += c;
            }
            v->vu[k][l] = (short)variant_build_part(v, k, l);
        }
        v->feitas[l] = 0;
        v->built |= 1 << l;
        if (!l) v->adiantou = 0;
        return 1;
    }
    if (v->miss && v->built && (vu1_frame_id() + vi * 5) % 128 == 0) {      /* faltou memoria: uma das que faltam, de vez em quando */
        v->miss = 0;
        for (l = i = 0; l < 2; l++)
            for (k = 0; k < v->m->nparts && k < 32; k++) {
                if (!(v->built & (1 << l)) || !(v->parts & (1u << k)) || v->vu[k][l] >= 0 || !var_mesh(v, k, l)->ntris) continue;
                if (i) { v->miss = 1; continue; }
                v->vu[k][l] = (short)variant_build_part(v, k, l);
                i = 1;
            }
        return i;
    }
    return 0;
}

int skin_variant_ready(int vi) { return vi >= 0 && vi < nvariants && variants[vi].built != 0; }
/* 0 nada montado, 1 so longe, 2 perto e longe */
int skin_variant_level(int vi) { return !skin_variant_ready(vi) ? 0 : (variants[vi].built & 1) ? 2 : 1; }

const SkinModel *skin_variant_model(int v) { return variants[v].m; }
static void draw_common(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
                        Col tint, float amt, unsigned parts, const SkinLook *look, const Variant *var);
void skin_draw_variant_hide_tint(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide,
                                 Col tint, float amt)
{
    const Variant *var = &variants[v];
    draw_common(var->m, a, pos, yaw, scale, tint, amt, var->parts & ~hide, &var->look, var);
}

void skin_draw_variant_hide(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide)
{
    skin_draw_variant_hide_tint(v, a, pos, yaw, scale, hide, col(0, 0, 0), 0.0f);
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

/* cabecas com textura: esperam o fim dos personagens (skin_heads_flush), porque a imagem delas ocupa a vaga das roupas dos moradores.
   Assim cada imagem (homem, mulher) vai uma vez so por quadro para a memoria de video */
static struct { const TexImage *img; const float *blk; int qw, n, id[8]; } cabs[24];
static int ncabs;

/* cabelos e barbas de perto: depois das cabecas, todos com a mesma imagem e misturados com o que ja esta na tela */
static struct { const float *blk; int qw, id; } fios[32];
static int nfios;

/* marcas do rosto: depois das cabecas, com a folha delas */
static struct { const float *blk; int qw, id; } marcs[24];
static int nmarcs;

void skin_heads_flush(void)
{
    int i, k, v;
    for (v = 0; v < 2; v++)
        for (i = 0; i < ncabs; i++) {
            if (cabs[i].img != &cabeca_tex[v]) continue;
            plat_outfit_npc(cabs[i].img, head_tex == TX_HEADFAR);
            vu1_skin_again(cabs[i].blk, cabs[i].qw);
            for (k = 0; k < cabs[i].n; k++) { vu1_mesh_head_tex(cabs[i].id[k], head_tex); vu1_draw_skinned(cabs[i].id[k]); }
        }
    ncabs = 0;
    if (nmarcs) {
        plat_outfit_npc(&marca_tex, head_tex == TX_HEADFAR);
        plat_hair_state(1);
        for (i = 0; i < nmarcs; i++) {
            vu1_skin_again(marcs[i].blk, marcs[i].qw);
            vu1_mesh_head_tex(marcs[i].id, head_tex == TX_HEADFAR ? TX_HAIRFAR : TX_HAIR);
            vu1_draw_skinned(marcs[i].id);
        }
        plat_hair_state(0);
        nmarcs = 0;
    }
    if (nfios) {
        plat_outfit_npc(&cabelo_tex, head_tex == TX_HEADFAR);
        plat_hair_state(1);
        for (i = 0; i < nfios; i++) {
            vu1_skin_again(fios[i].blk, fios[i].qw);
            vu1_mesh_head_tex(fios[i].id, head_tex == TX_HEADFAR ? TX_HAIRFAR : TX_HAIR);
            vu1_draw_skinned(fios[i].id);
        }
        plat_hair_state(0);
        nfios = 0;
    }
}

static void heads_add(const TexImage *img, const int *id, unsigned parts)
{
    int k;
    if (ncabs == (int)(sizeof cabs / sizeof cabs[0])) skin_heads_flush();
    cabs[ncabs].img = img;
    cabs[ncabs].blk = vu1_skin_block(&cabs[ncabs].qw);
    cabs[ncabs].n = 0;
    if (!cabs[ncabs].blk) return;
    for (k = 0; k < 32; k++)
        if ((parts & (1u << k)) && cabs[ncabs].n < 8) cabs[ncabs].id[cabs[ncabs].n++] = id[k];
    ncabs++;
}

/* ---------- cabelos que balancam (pelo.h) ---------- */

typedef struct { const SkinAnim *a; const PeloRig *r; int fid; V3 pos, vm; V3 x[PELO_MAXN], v[PELO_MAXN], t[PELO_MAXN]; } PeloEstado;
static PeloEstado pelos[16];         /* quem apareceu por ultimo; um personagem novo toma o lugar do que nao aparece ha mais tempo */
static float hv[PELO_OSSO + PELO_MAXT][12];
static float pelo_dt;
static V3 pelo_ar;
static int pelo_fid;

void skin_hair_air(float dt, V3 vento) { pelo_dt = dt > 0.05f ? 0.05f : dt; pelo_ar = vento; pelo_fid++; }

static V3 v3lerp(V3 a, V3 b, float f) { return v3(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f); }
static V3 m34pt(const float *M, const float *p)
{
    return v3(M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + M[3], M[4] * p[0] + M[5] * p[1] + M[6] * p[2] + M[7], M[8] * p[0] + M[9] * p[1] + M[10] * p[2] + M[11]);
}
static V3 m34dir(const float *M, const float *p)
{
    return v3(M[0] * p[0] + M[1] * p[1] + M[2] * p[2], M[4] * p[0] + M[5] * p[1] + M[6] * p[2], M[8] * p[0] + M[9] * p[1] + M[10] * p[2]);
}

/* leva os nos de um cabelo ate o quadro de agora. A: cabeca, mandibula e peito no mundo; alvo: o lugar de cada no no penteado.
   A conta e feita no afastamento u de cada no em relacao ao alvo: o cabelo acompanha a cabeca e so uma parte do movimento (PELO_INERCIA:
   virar, abaixar, parar de repente) vira balanco; o andar constante conta como vento de frente. Assim ele nao voa com o sobe e desce
   da corrida */
#define PELO_INERCIA 0.30f
static void pelo_anda(PeloEstado *e, const PeloRig *r, float (*A)[12], const V3 *alvo, V3 pos, float scale, float dt)
{
    static V3 u[PELO_MAXN], pn[PELO_MAXN], ac[PELO_MAXN];
    static float pd[PELO_MAXN], len[PELO_MAXN];
    float s2 = 1.0f / (scale * scale), is = 9.8f / scale, h = dt * 0.5f, chao = pos.y + 0.03f, f = dt * 6.0f;
    V3 anda, corpo;
    int c, i, s;
    e->vm = v3lerp(e->vm, v3scale(v3sub(pos, e->pos), 1.0f / dt), f > 1.0f ? 1.0f : f);      /* velocidade do corpo, sem os solavancos */
    corpo = v3sub(pos, e->pos);
    anda = v3scale(v3sub(corpo, v3scale(e->vm, dt)), 0.12f);      /* arrancar, parar e mudar de rumo: pesa menos do que girar a cabeca */
    for (c = 0; c < r->nc; c++) {
        const PeloCadeia *q = &r->c[c];
        const float *H = A[q->osso], *T = A[2];
        V3 ar = v3scale(v3sub(pelo_ar, e->vm), q->vento * 0.62f);
        e->x[q->ini] = alvo[q->ini];
        for (i = q->ini + 1; i < q->ini + q->nn; i++) {
            const PeloNo *k = &r->no[i];
            const float *M = A[r->pb[i]];
            float w = (float)r->pw[i] * (1.0f / 255.0f), v = 1.0f - w, l;
            V3 d = v3sub(v3sub(alvo[i], e->t[i]), corpo);
            l = v3dot(d, d);
            if (l > 0.0144f) d = v3scale(d, 0.12f / sqrtf(l));
            u[i] = v3sub(v3sub(v3sub(e->x[i], e->t[i]), v3scale(d, PELO_INERCIA)), anda);
            pn[i] = m34dir(M, k->n);                          /* plano e comprimento deste quadro */
            pd[i] = pn[i].x * M[3] + pn[i].y * M[7] + pn[i].z * M[11] + k->d * scale * scale;
            len[i] = v3len(v3sub(alvo[i], alvo[i - 1]));
            /* da gravidade so entra o que a inclinacao da cabeca mudou (parado e em pe, o penteado fica como foi feito) */
            ac[i] = v3(ar.x + (H[1] * v + T[1] * w) * is, ar.y + (H[5] * v + T[5] * w) * is - 9.8f, ar.z + (H[9] * v + T[9] * w) * is);
        }
    }
    for (s = 0; s < 2; s++)
        for (c = 0; c < r->nc; c++) {
            const PeloCadeia *q = &r->c[c];
            V3 pai = alvo[q->ini];
            float comp = 0.0f;
            for (i = q->ini + 1; i < q->ini + q->nn; i++) {
                const PeloNo *k = &r->no[i];
                float am = 1.0f / (1.0f + k->c * h), l, d;
                V3 v = e->v[i], x;
                comp += len[i];
                v.x = (v.x + (ac[i].x - u[i].x * k->k) * h) * am;
                v.y = (v.y + (ac[i].y - u[i].y * k->k) * h) * am;
                v.z = (v.z + (ac[i].z - u[i].z * k->k) * h) * am;
                l = v3dot(v, v);
                if (l > 6.25f) v = v3scale(v, 2.5f / sqrtf(l));
                u[i] = v3add(u[i], v3scale(v, h));
                l = v3dot(u[i], u[i]); d = comp * 0.75f;                 /* nunca se afasta demais do penteado */
                if (l > d * d) u[i] = v3scale(u[i], d / sqrtf(l));
                /* o comprimento e o corpo corrigem o lugar e tiram a velocidade que ia contra eles, sem dar impulso */
                x = v3sub(v3add(alvo[i], u[i]), pai);
                l = sqrtf(v3dot(x, x));
                x = v3scale(x, l > 1e-5f ? 1.0f / l : 0.0f);
                v = v3sub(v, v3scale(x, v3dot(v, x)));
                x = v3add(pai, v3scale(x, len[i]));
                d = pd[i] - v3dot(pn[i], x);
                if (d > 0.0f) {
                    x = v3add(x, v3scale(pn[i], d * s2));
                    d = v3dot(v, pn[i]);
                    if (d < 0.0f) v = v3sub(v, v3scale(pn[i], d * s2));
                }
                if (x.y < chao) x.y = chao;                   /* caido no chao */
                e->v[i] = v;
                u[i] = v3sub(x, alvo[i]);
                e->x[i] = pai = x;
            }
        }
}

/* ossos do cabelo para a camera em hv; devolve quantos. W: personagem -> mundo; V: mundo -> camera */
static int pelo_ossos(const PeloRig *r, const SkinModel *m, const SkinAnim *a, const float *V, const float *W, V3 pos, float scale)
{
    static V3 alvo[PELO_MAXN];
    float A[3][12];
    PeloEstado *e = 0;
    const V3 *x = alvo;
    int i, j, c, mand = m->jaw ? (int)m->jaw[3] : 6, velho = 0;
    memcpy(hv[0], bv[6], sizeof(hv[0])); memcpy(hv[1], bv[mand], sizeof(hv[0]));
    memcpy(hv[2], bv[4], sizeof(hv[0])); memcpy(hv[3], bv[5], sizeof(hv[0]));
    if (!r->nc || r->nn > PELO_MAXN || r->nt > PELO_MAXT) return PELO_OSSO;
    mul34(A[0], W, bm[6]); mul34(A[1], W, bm[mand]); mul34(A[2], W, bm[4]);
    /* lugar de cada no no penteado: a raiz presa a cabeca e, dali em diante, cada trecho com a direcao entre a da cabeca e a do peito.
       O comprimento nao muda: com o tronco inclinado o cabelo se deita nas costas em vez de se amontoar na nuca */
    for (c = 0; c < r->nc; c++) {
        const float *H = A[r->c[c].osso];
        int ini = r->c[c].ini;
        alvo[ini] = m34pt(H, r->no[ini].p);
        for (i = ini + 1; i < ini + r->c[c].nn; i++) {
            const float *p = r->no[i].p, *o = r->no[i - 1].p;
            float d[3];
            V3 v;
            d[0] = p[0] - o[0]; d[1] = p[1] - o[1]; d[2] = p[2] - o[2];
            v = m34dir(H, d);
            if (r->pw[i]) {
                v = v3lerp(v, m34dir(A[2], d), (float)r->pw[i] * (1.0f / 255.0f));
                v = v3scale(v, scale * sqrtf((d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / (v3dot(v, v) + 1e-9f)));
            }
            alvo[i] = v3add(alvo[i - 1], v);
        }
    }
    for (i = 0; i < (int)(sizeof pelos / sizeof pelos[0]); i++) {
        if (pelos[i].a == a && pelos[i].r == r) { e = &pelos[i]; break; }
        if (pelos[i].fid < pelos[velho].fid) velho = i;
    }
    if (e || pelos[velho].fid != pelo_fid) {      /* sem vaga: fica no lugar do penteado */
        int novo = !e;
        if (novo) { e = &pelos[velho]; e->a = a; e->r = r; }
        if (novo || pelo_fid - e->fid > 4 || v3len(v3sub(alvo[0], e->t[0])) > 0.9f) {
            for (i = 0; i < r->nn; i++) { e->x[i] = alvo[i]; e->v[i] = v3(0, 0, 0); }
            e->vm = v3(0, 0, 0);
        }
#ifdef HOST_BUILD
        else if (getenv("PELOFIXO")) for (i = 0; i < r->nn; i++) e->x[i] = alvo[i];      /* so o penteado, sem balanco */
#endif
        else if (pelo_fid != e->fid && pelo_dt > 0.001f) pelo_anda(e, r, A, alvo, pos, scale, pelo_dt);
        else if (pelo_fid != e->fid) for (i = 0; i < r->nn; i++) e->x[i] = v3add(e->x[i], v3sub(alvo[i], e->t[i]));      /* tempo parado: so acompanha */
#ifdef HOST_BUILD
        if (getenv("PELODBG") && r->nn == atoi(getenv("PELODBG"))) {      /* mede no simulador: cada no em relacao a raiz, no referencial do corpo */
            float cy = W[0], sy = W[2];
            printf("P %d vm %.2f", pelo_fid, v3len(e->vm));
            for (i = 0; i < r->nn; i++) { V3 g = v3sub(e->x[i], e->x[0]), b = v3sub(alvo[i], alvo[0]); printf(" | %.3f %.3f %.3f ; %.3f %.3f %.3f", g.x * cy - g.z * sy, g.y, g.x * sy + g.z * cy, b.x * cy - b.z * sy, b.y, b.x * sy + b.z * cy); }
            printf("\n");
        }
#endif
        for (i = 0; i < r->nn; i++) e->t[i] = alvo[i];
        e->pos = pos; e->fid = pelo_fid;
        x = e->x;
    }
    for (c = 0; c < r->nc; c++) {
        const PeloCadeia *q = &r->c[c];
        const float *H = A[q->osso];
        for (j = 0; j < q->nn - 1; j++) {
            int n = q->ini + j;
            const float *t = r->tr[q->trecho + j], *p = r->no[n].p;
            float w = (float)(r->pw[n] + r->pw[n + 1]) * (1.0f / 510.0f), *M = hv[PELO_OSSO + q->trecho + j], o[3];
            V3 d = v3norm(v3sub(x[n + 1], x[n])), s = m34dir(H, t + 3), f, dv, sv, fv;
            int l;
            if (w > 0.0f) s = v3lerp(s, m34dir(A[2], t + 3), w);
            s = v3sub(s, v3scale(d, v3dot(s, d)));
            if (v3dot(s, s) < 0.02f) { s = m34dir(H, t + 6); s = v3cross(d, s); s = v3scale(s, -1.0f); }
            s = v3scale(v3norm(s), scale); d = v3scale(d, scale);
            f = v3scale(v3cross(d, s), 1.0f / scale);
            o[0] = d.x; o[1] = d.y; o[2] = d.z; dv = m34dir(V, o);
            o[0] = s.x; o[1] = s.y; o[2] = s.z; sv = m34dir(V, o);
            o[0] = f.x; o[1] = f.y; o[2] = f.z; fv = m34dir(V, o);
            for (l = 0; l < 3; l++) {
                M[l] = dv.x * t[l] + sv.x * t[3 + l] + fv.x * t[6 + l];
                M[4 + l] = dv.y * t[l] + sv.y * t[3 + l] + fv.y * t[6 + l];
                M[8 + l] = dv.z * t[l] + sv.z * t[3 + l] + fv.z * t[6 + l];
            }
            o[0] = x[n].x; o[1] = x[n].y; o[2] = x[n].z; dv = m34pt(V, o);
            M[3] = dv.x - (M[0] * p[0] + M[1] * p[1] + M[2] * p[2]);
            M[7] = dv.y - (M[4] * p[0] + M[5] * p[1] + M[6] * p[2]);
            M[11] = dv.z - (M[8] * p[0] + M[9] * p[1] + M[10] * p[2]);
        }
    }
    return PELO_OSSO + r->nt;
}

/* ---------- saia dos vestidos (saia.h) ---------- */

typedef struct {
    const SkinAnim *a; const SaiaRig *r; int fid;
    V3 pos, vm, bal, vbal;                    /* onde estava, velocidade alisada, balanco (rad, no mundo) */
    float yaw, giro, vgiro, roda, vroda;      /* para onde a cintura olha; atraso no giro; quanto abre girando e caindo */
    float comp[SAIA_NC][SAIA_NS], rep[SAIA_NC][SAIA_NS], sr[SAIA_NC][SAIA_NS], cr[SAIA_NC][SAIA_NS];      /* cada trecho em repouso: comprimento, angulo, seno e cosseno */
    float an[SAIA_NC][SAIA_NS], va[SAIA_NC][SAIA_NS];         /* angulo com o prumo, para fora, e a velocidade dele */
    unsigned char quem[SAIA_NC][SAIA_NS];                     /* esfera que mais empurrou cada trecho */
} SaiaEstado;
static SaiaEstado saias[6];
static float sv[SAIA_OSSOS][12];

/* seno e cosseno (de -1,7 a 1,7 rad) e arco tangente (b > 0) por polinomio: a saia faz centenas dessas contas por quadro */
static inline float sen_r(float x) { float q = x * x; return x * (1.0f + q * (-0.16666667f + q * (0.0083333310f + q * (-0.00019840874f + q * 2.7525562e-6f)))); }
static inline float cos_r(float x) { float q = x * x; return 1.0f + q * (-0.5f + q * (0.041666642f + q * (-0.0013888397f + q * (2.4760495e-5f - q * 2.6051e-7f)))); }
static inline float atg_r(float a, float b)
{
    float m = fabsf(a), x = m <= b ? m / b : b / m, q = x * x, r;
    r = x * (0.99997726f + q * (-0.33262347f + q * (0.19354346f + q * (-0.11643287f + q * (0.05265332f - q * 0.01172120f)))));
    if (m > b) r = 1.5707963f - r;
    return a < 0.0f ? -r : r;
}

static float mola(float *x, float *v, float alvo, float w, float z, float dt)
{
    *v = (*v + w * w * (alvo - *x) * dt) / (1.0f + 2.0f * z * w * dt);
    return *x += *v * dt;
}

#ifdef HOST_BUILD
static V3 saia_no[SAIA_NC][SAIA_NS], saia_topo[SAIA_NC];
static const SkinMesh *saia_perna;
/* SAIAMEDE=1: quanto a perna passa para fora do poligono da saia, por quadro (so vertices acima da barra) */
static void saia_mede(const SkinMesh *s)
{
    int i, k, j, n = 0; float pior = 0.0f, pa = 0, py = 0; static int fid = -1; V3 pp = { 0, 0, 0 }; int po = 0;
    if (fid == pelo_fid) return;
    fid = pelo_fid;
    for (i = 0; i < s->nverts; i++) {
        int b0 = s->wb[i * 2], b1 = s->wb[i * 2 + 1], dentro = 0, tem = 0; float w = s->ww[i] / 255.0f, d2 = 1e9f; V3 p, q;
        if (b0 < 55 || b0 > 63) continue;
        p = m34pt(bm[b0], s->pos + i * 3); q = m34pt(bm[b1], s->pos + i * 3); p = v3lerp(q, p, w);
        for (k = 0; k < SAIA_NC; k++) {      /* corte da saia na altura do vertice */
            V3 e[2]; int c, ok = 1;
            for (c = 0; c < 2; c++) {
                int kk = (k + c) % SAIA_NC, a = 0; V3 u = saia_topo[kk], v;
                for (j = 0; j < SAIA_NS; j++) { v = saia_no[kk][j]; if ((u.y - p.y) * (v.y - p.y) <= 0.0f && u.y != v.y) { e[c] = v3lerp(u, v, (p.y - u.y) / (v.y - u.y)); a = 1; break; } u = v; }
                if (!a) ok = 0;
            }
            if (!ok) { tem = -1; break; }
            tem = 1;
            if ((e[0].z > p.z) != (e[1].z > p.z) && p.x < e[0].x + (p.z - e[0].z) / (e[1].z - e[0].z) * (e[1].x - e[0].x)) dentro = !dentro;
            { float ex = e[1].x - e[0].x, ez = e[1].z - e[0].z, t = ((p.x - e[0].x) * ex + (p.z - e[0].z) * ez) / (ex * ex + ez * ez + 1e-9f), dx, dz; t = clampf(t, 0.0f, 1.0f); dx = e[0].x + ex * t - p.x; dz = e[0].z + ez * t - p.z; if (dx * dx + dz * dz < d2) d2 = dx * dx + dz * dz; }
        }
        if (tem != 1 || dentro) continue;
        n++; d2 = sqrtf(d2); if (d2 > pior) { pior = d2; pa = atan2f(p.x, p.z); py = p.y; pp = p; po = b0; }
    }
    printf("M %d fora %.0f mm n %d az %.2f y %.2f osso %d em %.3f %.3f %.3f\n", pelo_fid, pior * 1000.0f, n, pa, py, po, pp.x, pp.y, pp.z);
}
#endif

/* ossos da saia para a camera em sv. C: personagem -> camera; W: personagem -> mundo. A conta e no espaco do personagem.
   Cada cadeia fica no plano do prumo com a direcao dela em volta da cintura e e so uma sequencia de angulos: molas levam cada trecho ao angulo
   em que a saia foi costurada, mais o balanco; as esferas das pernas dao o menor angulo que deixa o pano por fora delas (a reta da cintura ate o
   joelho, e dali para baixo). Deitado ou rolando o prumo da lugar ao eixo do corpo */
static void saia_ossos(const SaiaRig *r, const SkinModel *m, const SkinAnim *a, const float *C, const float *W, V3 pos, float scale)
{
    static const float peso[SAIA_NS] = { 0.10f, 0.36f, 0.70f, 1.0f };
    static float cs[SAIA_NC][2];
    static float dd[SAIA_NC][SAIA_NE], rq[SAIA_NC][SAIA_NE], lado[SAIA_NC][SAIA_NE], am[SAIA_NC], dc[SAIA_NE];
    static unsigned char toca[SAIA_NC][SAIA_NE + 1];          /* esferas que podem chegar ate a cadeia (a primeira casa: quantas) */
    static V3 O[SAIA_NC], S[SAIA_NC], x0[SAIA_NC], x[SAIA_NC];
    static float od[SAIA_NC], oo[SAIA_NC], resto[SAIA_NC], gO[SAIA_NC], fO[SAIA_NC], fS[SAIA_NC];
    SaiaEstado *e = 0;
    float M0[12], w, t, dt = pelo_dt, yaw, mn0, mc0;
    V3 g, pd, D, c[SAIA_NE], f, eixo;
    int i, j, k, velho = 0, novo;
    if (cs[0][1] == 0.0f) for (k = 0; k < SAIA_NC; k++) { cs[k][0] = sinf((float)k * (6.2831853f / SAIA_NC)); cs[k][1] = cosf((float)k * (6.2831853f / SAIA_NC)); }
    mul34(M0, bm[2], r->base);
    mul34(sv[0], C, M0);
    t = -1.0f / scale;
    g = v3(W[4] * t, W[5] * t, W[6] * t);
    pd = v3norm(m34dir(bm[1], r->pel));
    w = 1.0f - smooth(0.35f, 0.80f, v3dot(pd, g));
    D = v3norm(v3lerp(v3lerp(g, pd, 0.25f), pd, w));
    f = v3(M0[2], M0[6], M0[10]);                             /* para onde a cintura olha, no mundo */
    yaw = atan2f(W[0] * f.x + W[1] * f.y + W[2] * f.z, W[8] * f.x + W[9] * f.y + W[10] * f.z);

    for (i = 0; i < (int)(sizeof saias / sizeof saias[0]); i++) {
        if (saias[i].a == a && saias[i].r == r) { e = &saias[i]; break; }
        if (saias[i].fid < saias[velho].fid) velho = i;
    }
    novo = !e;
    if (novo) {
        e = &saias[velho]; e->a = a; e->r = r;
        for (k = 0; k < SAIA_NC; k++)
            for (j = 0; j < SAIA_NS; j++) {
                float h = r->y[j] - r->y[j + 1], q = r->r[k][j + 1] - r->r[k][j];
                e->comp[k][j] = sqrtf(h * h + q * q); e->rep[k][j] = atan2f(q, h); e->sr[k][j] = q / e->comp[k][j]; e->cr[k][j] = h / e->comp[k][j];
            }
    }
    if (novo || pelo_fid - e->fid > 4 || v3len(v3sub(pos, e->pos)) > 1.5f) {      /* apareceu agora ou foi para outro lugar: parada */
        e->pos = pos; e->yaw = yaw; e->vm = e->bal = e->vbal = v3(0, 0, 0); e->giro = e->vgiro = e->roda = e->vroda = 0.0f;
        memcpy(e->an, e->rep, sizeof e->an); memset(e->va, 0, sizeof e->va);
    } else if (pelo_fid != e->fid && dt > 0.001f) {
        V3 v = v3scale(v3sub(pos, e->pos), 1.0f / dt), va = e->vm, b;
        float dy = clampf(wrap_angle(yaw - e->yaw) / dt, -9.0f, 9.0f) * (1.0f - w), q = dt * 7.0f;
        e->vm = v3lerp(e->vm, v, q > 1.0f ? 1.0f : q);
        /* o ar e o arranque seguram o pano */
        b = v3sub(v3scale(v3sub(v3scale(pelo_ar, 0.6f), e->vm), 0.046f), v3scale(v3sub(e->vm, va), 0.030f / dt));
        b.y = 0.0f; q = v3len(b); if (q > 0.40f) b = v3scale(b, 0.40f / q);
        b = v3scale(b, 1.0f - w);
        mola(&e->bal.x, &e->vbal.x, b.x, 7.5f, 0.42f, dt); mola(&e->bal.z, &e->vbal.z, b.z, 7.5f, 0.42f, dt);
        mola(&e->giro, &e->vgiro, clampf(dy * 0.050f, -0.40f, 0.40f), 9.0f, 0.45f, dt);
        q = clampf(dy * dy * 0.0075f, 0.0f, 0.30f) + (e->vm.y < -1.0f ? clampf((-1.0f - e->vm.y) * 0.075f, 0.0f, 0.42f) : 0.0f);      /* roda girando e abre na queda */
        mola(&e->roda, &e->vroda, q, 8.0f, 0.60f, dt);
        e->pos = pos; e->yaw = yaw;
    } else { e->pos = pos; e->yaw = yaw; dt = 0.0f; }
    if (pelo_fid == e->fid) dt = 0.0f;                        /* desenhada de novo no mesmo quadro */
    e->fid = pelo_fid;

    t = 1.0f / (scale * scale);
    f = v3(e->bal.x * scale * t, 0.0f, e->bal.z * scale * t);      /* balanco no espaco do personagem */
    f = v3(W[0] * f.x + W[8] * f.z, W[1] * f.x + W[9] * f.z, W[2] * f.x + W[10] * f.z);
    { float p[3]; p[0] = 0.0f; p[1] = r->y[0]; p[2] = r->zc; eixo = m34pt(M0, p); }
    for (i = 0; i < SAIA_NE; i++) c[i] = v3sub(m34pt(bm[r->e[i].osso], r->e[i].p), eixo);
    for (k = 0; k < SAIA_NC; k++) {
        float p[3], o[3];
        V3 q;
        p[0] = cs[k][0] * r->r[k][0]; p[1] = r->y[0]; p[2] = r->zc + cs[k][1] * r->r[k][0];
        o[0] = cs[k][0]; o[1] = 0.0f; o[2] = cs[k][1];
        x0[k] = x[k] = m34pt(M0, p);
        q = m34dir(M0, o);
        O[k] = v3norm(v3sub(q, v3scale(D, v3dot(q, D))));
        S[k] = v3cross(D, O[k]);
        gO[k] = w * 1.1f * v3dot(g, O[k]); fO[k] = v3dot(f, O[k]); fS[k] = v3dot(f, S[k]);
        od[k] = oo[k] = 0.0f;
        for (resto[k] = 0.06f, j = 0; j < SAIA_NS; j++) resto[k] += e->comp[k][j];
    }
    /* entre duas cadeias o pano e reto: cada face do poligono tem que passar por fora das pernas (1.0196 = 1/cos, 0.1989 = tan de meia face) */
    for (k = 0; k < SAIA_NC; k++) {
        V3 n = v3norm(v3add(O[k], O[(k + 1) % SAIA_NC])), l = v3cross(D, n);
        for (i = 0; i < SAIA_NE; i++) {
            float pn = v3dot(c[i], n), s = fabsf(v3dot(c[i], l)) - (pn > 0.0f ? 0.1989f * pn : 0.0f);
            lado[k][i] = pn * 1.0196f - (s > 0.0f ? 1.10f * s : 0.0f);
        }
    }
    for (i = 0; i < SAIA_NE; i++) dc[i] = v3dot(c[i], D);
    mn0 = sen_r(-0.25f - w); mc0 = cos_r(-0.25f - w);         /* sem perna por perto */
    for (k = 0; k < SAIA_NC; k++) {
        const float *l0 = lado[(k + SAIA_NC - 1) % SAIA_NC], *l1 = lado[k];
        V3 q = v3sub(x0[k], eixo);
        float q0 = v3dot(q, O[k]), qd = v3dot(q, D), lim = -0.05f - r->folga[k][0];
        int n = 0;
        for (i = 0; i < SAIA_NE; i++) {
            float h = (l0[i] > l1[i] ? l0[i] : l1[i]) - q0 - r->solta[k][i];
            dd[k][i] = dc[i] - qd; rq[k][i] = h;
            if (h + r->e[i].raio > lim) toca[k][++n] = (unsigned char)i;
        }
        toca[k][0] = (unsigned char)n;
    }
    for (j = 0; j < SAIA_NS; j++) {
        for (k = 0; k < SAIA_NC; k++) {                       /* o menor angulo que passa por fora das pernas */
            float sb = mn0, cb = mc0, fo = r->folga[k][j] - 0.002f, R2 = resto[k] * resto[k];      /* seno e cosseno do maior angulo ate aqui */
            int n, g0 = e->quem[k][j];
            for (n = 0; n <= toca[k][0]; n++) {
                float h, d, l, ro, s, c0, qh, qd;
                i = n ? toca[k][n] : g0;                      /* primeiro a esfera que mandou no quadro passado: quase todas as outras saem na conta barata */
                if (n && i == g0) continue;
                ro = r->e[i].raio * 1.0196f + fo; h = rq[k][i] - oo[k]; d = dd[k][i] - od[k];
                if (d < -0.02f || h * cb - d * sb + ro <= 0.0f) continue;      /* ja passa por fora dela */
                l = d * d + h * h;
                if (l > R2) {                                 /* a barra acaba antes: vale a altura da perna onde ela acaba */
                    float ph, pd, pl;
                    if (i % (SAIA_NE / 2) == 0) continue;
                    ph = rq[k][i - 1] - oo[k]; pd = dd[k][i - 1] - od[k]; pl = pd * pd + ph * ph;
                    if (pl > R2) continue;
                    pl = sqrtf(pl); s = (resto[k] - pl) / (sqrtf(l) - pl);
                    h = ph + (h - ph) * s; d = pd + (d - pd) * s; l = R2;
                    if (d < -0.02f || h * cb - d * sb + ro <= 0.0f) continue;
                }
                l = 1.0f / sqrtf(l + 1e-9f); s = ro * l; if (s > 1.0f) s = 1.0f;
                c0 = sqrtf(1.0f - s * s);                     /* a reta que passa rente a esfera, por fora */
                qh = (h * c0 + d * s) * l; qd = (d * c0 - h * s) * l;
                if (qd < 0.02f) { qd = 0.02f; qh = 0.9998f; }
                if (qh * cb > sb * qd) { sb = qh; cb = qd; e->quem[k][j] = (unsigned char)i; }
            }
            am[k] = atg_r(sb, cb);
        }
        for (k = 0; k < SAIA_NC; k++) {
            const float *s0 = cs[k];
            float viz = 0.46f * (am[(k + 1) % SAIA_NC] + am[(k + SAIA_NC - 1) % SAIA_NC]), mn = am[k] > viz ? am[k] : viz, L = e->comp[k][j], an = e->an[k][j], alvo, ca, sa, r0, c0, be;
            float x0z, x0x, dx, dz, ox, oz, y0 = r->y[j], uo, ud, *m = sv[1 + k * SAIA_NS + j];
            V3 u, o, l, xn;
            alvo = e->rep[k][j] * (1.0f - w) + gO[k] + (fO[k] + e->roda) * peso[j];
            if (j) {
                float q = e->an[k][j - 1];
                if (q > e->rep[k][j - 1] && 0.42f * (1.0f - w) * q > mn) mn = 0.42f * (1.0f - w) * q;      /* o pano dobra aos poucos embaixo do joelho */
                if (q > 0.5f) alvo -= w * (q - 0.5f);         /* na rolagem ele fecha em volta das canelas */
            }
            if (dt > 0.0f) mola(&an, &e->va[k][j], alvo, 12.0f, 0.55f, dt);
            if (an < mn) {                                    /* a perna leva o pano, e ele segue um pouco no embalo */
                if (dt > 0.0f) e->va[k][j] = clampf((mn - e->an[k][j]) / dt * 0.35f, 0.0f, 3.5f);
                an = mn;
            }
            e->an[k][j] = an = clampf(an, -0.30f - 0.9f * w, 1.60f);
            be = (fS[k] + e->giro) * peso[j];
            c0 = sqrtf(1.0f + be * be); r0 = 1.0f / c0;       /* u: a direcao do trecho; l: o lado dele */
            ca = cos_r(an) * r0; sa = sen_r(an) * r0; be *= r0;
            u.x = D.x * ca + O[k].x * sa + S[k].x * be; u.y = D.y * ca + O[k].y * sa + S[k].y * be; u.z = D.z * ca + O[k].z * sa + S[k].z * be;
            l.x = (S[k].x - u.x * be) * c0; l.y = (S[k].y - u.y * be) * c0; l.z = (S[k].z - u.z * be) * c0;
            ud = ca; uo = sa;
            xn.x = x[k].x + u.x * L; xn.y = x[k].y + u.y * L; xn.z = x[k].z + u.z * L;
            if (xn.y < 0.012f) {                              /* chao: o que sobra do pano se espalha para fora, deitado */
                float h = clampf((x[k].y - 0.012f) / L, 0.0f, 1.0f), hx = O[k].x, hz = O[k].z, p, q = hx * hx + hz * hz;
                if (q < 0.04f) { hx = x[k].x - eixo.x; hz = x[k].z - eixo.z; q = hx * hx + hz * hz + 1e-6f; }
                q = 1.0f / sqrtf(q); hx *= q; hz *= q; p = u.x * hx + u.z * hz;
                q = p * p + 1.0f - h * h - u.x * u.x - u.z * u.z;
                q = (q > 0.0f ? sqrtf(q) : 0.0f) - p;
                u = v3norm(v3(u.x + q * hx, -h, u.z + q * hz));
                xn = v3add(x[k], v3scale(u, L));
                l = v3sub(S[k], v3scale(u, v3dot(S[k], u)));
                l = v3dot(l, l) > 1e-4f ? v3norm(l) : S[k];
                ud = v3dot(u, D); uo = v3dot(u, O[k]);
            }
            o = v3cross(l, u);
            /* o trecho em repouso (direcao, lado e frente) levado para o novo, ja na camera */
            r0 = e->sr[k][j]; c0 = e->cr[k][j]; dx = s0[0] * r0; dz = s0[1] * r0; ox = s0[0] * c0; oz = s0[1] * c0;
            x0x = s0[0] * r->r[k][j]; x0z = r->zc + s0[1] * r->r[k][j];
            for (i = 0; i < 12; i += 4) {
                float cu = C[i] * u.x + C[i + 1] * u.y + C[i + 2] * u.z, cl = C[i] * l.x + C[i + 1] * l.y + C[i + 2] * l.z, co = C[i] * o.x + C[i + 1] * o.y + C[i + 2] * o.z;
                float a0 = cu * dx - cl * s0[1] + co * ox, a1 = co * r0 - cu * c0, a2 = cu * dz + cl * s0[0] + co * oz;
                m[i] = a0; m[i + 1] = a1; m[i + 2] = a2;
                m[i + 3] = C[i] * x[k].x + C[i + 1] * x[k].y + C[i + 2] * x[k].z + C[i + 3] - a0 * x0x - a1 * y0 - a2 * x0z;
            }
            x[k] = xn; od[k] += ud * L; oo[k] += uo * L; resto[k] -= L;
#ifdef HOST_BUILD
            saia_no[k][j] = xn; if (!j) saia_topo[k] = x0[k];
#endif
        }
    }
#ifdef HOST_BUILD
    { static int mede = -1; if (mede < 0) mede = getenv("SAIAMEDE") != 0; if (mede && saia_perna) saia_mede(saia_perna); }
#endif
}

static float tilt_p, tilt_r;             /* inclinacao do proximo desenho */
void skin_tilt(float sobe, float tomba) { tilt_p = sobe; tilt_r = tomba; }

static void draw_common(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
                        Col tint, float amt, unsigned parts, const SkinLook *look, const Variant *var)
{
    float cy = cosf(yaw), sy = sinf(yaw), V[12], W[12], C[12];
    int lod = r_view_dist(pos) > LOD_FAR * scale ? 1 : 0, k, b;
    SkinLook lk;
    if (var && !(var->built & (1 << lod)) && var->built) lod = !lod;     /* a de perto ainda nao foi montada: usa a de longe */
    if (var && lod && look->rosto) { lk = *look; lk.rosto = 0; look = &lk; }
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
    if (tilt_p != 0.0f || tilt_r != 0.0f) {     /* deitado na encosta: antes do giro, sobe a frente (z) e o lado esquerdo (x) */
        float cp = cosf(tilt_p), sp = sinf(tilt_p), cr = cosf(tilt_r), sr = sinf(tilt_r), T[12], U[12];
        T[0] = cr;       T[1] = -sr;      T[2] = 0.0f; T[3] = 0.0f;
        T[4] = cp * sr;  T[5] = cp * cr;  T[6] = sp;   T[7] = 0.0f;
        T[8] = -sp * sr; T[9] = -sp * cr; T[10] = cp;  T[11] = 0.0f;
        mul34(U, W, T); memcpy(W, U, sizeof W);
        tilt_p = tilt_r = 0.0f;
    }
    mul34(C, V, W);
    for (b = 0; b < m->nbones; b++) mul34(bv[b], C, bm[b]);
    for (k = 0; k < m->nparts && k < 32; k++)
        if ((parts & (1u << k)) && PART(k)->saia) {      /* de vestido, coxa e canela vao 9 cm mais para o fundo sem mudar de lugar na tela: */
            float d = r_view_dist(pos), f = 1.0f + 0.09f * scale / (d > 0.6f ? d : 0.6f);      /* a perna que encosta no pano nao aparece por ele */
            for (b = 0; b < 12; b++) { bv[55][b] *= f; bv[56][b] *= f; bv[60][b] *= f; bv[61][b] *= f; }
#ifdef HOST_BUILD
            for (saia_perna = 0, b = 0; b < m->nparts; b++) if ((parts & (1u << b)) && b != k && PART(b)->nverts > 1500 && !PART(b)->rig) { saia_perna = PART(b); break; }
#endif
            break;
        }

    /* VU1, mesmo colado na camera: ela larga sozinha as faces que passam por tras dela (recortar o corpo inteiro no EE levava 6 ms
       quando um morador parava ao lado da camera). Cada parte sem malha pronta vai pelo EE */
    if (vu1_active()) {
        static const float ident[1][12] = { { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 } };
        int id[32], fid = vu1_frame_id(), nvu = 0, ndyn = 0;
        const SkinMesh *usa[32];
        if (look && !var) vu_recolor(m, look);
        for (k = 0; k < m->nparts && k < 32; k++) {
            const SkinMesh *s = usa[k] = PART(k);
            id[k] = -1;
            if (!(parts & (1u << k))) continue;
            id[k] = var ? var->vu[k][lod] : vu_need(s, look);
            /* a de perto nao coube na memoria: vai a de longe do morador, que ja esta la (uma roupa inteira pelo EE leva 8 ms) */
            if (var && id[k] < 0 && !lod && var->vu[k][1] >= 0) { id[k] = var->vu[k][1]; s = usa[k] = var_mesh(var, k, 1); }
            if (id[k] >= 0 && s->nanc) {
                if (dyn_frame[id[k]] == fid) id[k] = -1;   /* ja usada neste quadro por outro */
                else ndyn++;
            } else if (id[k] >= 0) nvu++;
        }
        if (var && !lod && var->fit >= 0 && (parts & (1u << HP_SAIA)) && usa[var->fit] == var_mesh(var, var->fit, 1)) {
            parts &= ~(1u << HP_SAIA); id[HP_SAIA] = -1;      /* o corpo foi o de longe, que ja traz a saia */
        }
        if (nvu) {
            unsigned cab = 0;
            int saia = -1;
            if (var && var->fit >= 0 && id[var->fit] >= 0) plat_outfit_npc(var->fitt, lod);
            vu1_begin_char((const float (*)[12])bv, m->nbones, 0.62f / scale, tint.r, tint.g, tint.b, amt);
            for (k = 0; k < m->nparts && k < 32; k++) {
                if (id[k] < 0 || usa[k]->nanc) continue;
                if (usa[k]->saia) saia = k;                                                  /* os ossos dela, depois das outras partes */
                else if (usa[k]->rig) {                                                           /* cabelo: os ossos dele, no fim de tudo */
                    int nb = pelo_ossos(usa[k]->rig, m, a, V, W, pos, scale);
                    if (nfios == (int)(sizeof fios / sizeof fios[0])) skin_heads_flush();
                    fios[nfios].blk = vu1_skin_prepare((const float (*)[12])hv, nb, 0.62f / scale, tint.r, tint.g, tint.b, amt, &fios[nfios].qw);
                    fios[nfios].id = id[k];
                    if (fios[nfios].blk) nfios++;
                } else if (k == HP_MARCAS) {
                    if (nmarcs == (int)(sizeof marcs / sizeof marcs[0])) skin_heads_flush();
                    marcs[nmarcs].blk = vu1_skin_block(&marcs[nmarcs].qw); marcs[nmarcs].id = id[k];
                    if (marcs[nmarcs].blk) nmarcs++;
                } else if (lod == 0 && ((HP_CABECA >> k) & 1u) && usa[k]->uv) cab |= 1u << k;      /* a cabeca vem depois da roupa, com a imagem dela */
                else vu1_draw_skinned(id[k]);
            }
            if (cab) heads_add(head_img(m), id, cab);
            if (saia >= 0) {
                int qw = 0;
                const float *blk;
                if (var && var->fit >= 0) plat_outfit_npc(var->fitt, lod);      /* se os cabelos desceram antes da hora, a vaga e de outra imagem */
                saia_ossos(usa[saia]->saia, m, a, C, W, pos, scale);
                blk = vu1_skin_prepare((const float (*)[12])sv, SAIA_OSSOS, 0.62f / scale, tint.r, tint.g, tint.b, amt, &qw);
                if (blk) { vu1_skin_again(blk, qw); vu1_draw_skinned(id[saia]); }
            }
        }
        if (ndyn) {
            vu1_begin_skinned(ident, 1, 0.62f, tint.r, tint.g, tint.b, amt);
            for (k = 0; k < m->nparts && k < 32; k++) {
                const SkinMesh *s = usa[k];
                if (id[k] < 0 || !s->nanc) continue;
                update_anchored(s, id[k], scale);
                dyn_frame[id[k]] = fid;
                vu1_draw_skinned(id[k]);
            }
        }
        for (k = 0; k < m->nparts; k++)
            if ((parts & (1u << k)) && (k >= 32 || id[k] < 0) && PART(k)->ntris) {
                st_ee++;
                st_part = k;
                /* cabelo sem lugar na VU1: o EE nao tem a folha dos fios, entao vai a versao de longe, que dispensa a imagem */
                if (PART(k)->saia) { saia_ossos(PART(k)->saia, m, a, C, W, pos, scale); bvu = sv; }
                draw_mesh(!PART(k)->rig ? PART(k) : var ? var_mesh(var, k, 1) : m->parts[k].lod[1], scale, tint, amt, look);
                bvu = bv;
            }
        fit_tex = TX_OUTFIT;
        return;
    }
    st_full++;
#ifdef HOST_BUILD
    if (var && var->fit >= 0) plat_outfit_npc(var->fitt, lod);      /* no PC tudo passa por aqui */
#endif
    for (k = 0; k < m->nparts; k++)
        if ((parts & ~HP_CABECA) & (1u << k)) {
            if (PART(k)->saia) { saia_ossos(PART(k)->saia, m, a, C, W, pos, scale); bvu = sv; }
            draw_mesh(PART(k), scale, tint, amt, look);
            bvu = bv;
        }
#ifdef HOST_BUILD
    if (lod == 0 && (parts & HP_CABECA)) plat_outfit_npc(head_img(m), head_tex == TX_HEADFAR);
#endif
    for (k = 0; k < m->nparts && k < 32; k++)
        if (((parts & HP_CABECA) & (1u << k)) && !PART(k)->rig) draw_mesh(PART(k), scale, tint, amt, look);
#ifdef HOST_BUILD
    if (lod == 0 && (parts & (1u << HP_MARCAS)) && look && skin_tem_marca(look)) {
        plat_outfit_npc(&marca_tex, head_tex == TX_HEADFAR);
        marca_ns = scale;
        marcas_monta(m == &skin_hero_f, look, marca_ee);
    }
#endif
    for (k = 0; k < m->nparts && k < 32; k++)
        if ((parts & (1u << k)) && PART(k)->rig) {
#ifdef HOST_BUILD
            plat_outfit_npc(&cabelo_tex, head_tex == TX_HEADFAR);
#endif
            pelo_ossos(PART(k)->rig, m, a, V, W, pos, scale);
            bvu = hv;
            draw_mesh(PART(k), scale, tint, amt, look);
            bvu = bv;
        }
    fit_tex = TX_OUTFIT;
#undef PART
}

void skin_draw(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
               Col tint, float amt, unsigned parts, const SkinLook *look)
{
    draw_common(m, a, pos, yaw, scale, tint, amt, parts, look, 0);
}

void skin_draw_variant_tint(int v, const SkinAnim *a, V3 pos, float yaw, float scale, Col tint, float amt)
{
    const Variant *var = &variants[v];
    draw_common(var->m, a, pos, yaw, scale, tint, amt, var->parts, &var->look, var);
}

void skin_draw_variant(int v, const SkinAnim *a, V3 pos, float yaw, float scale)
{
    skin_draw_variant_tint(v, a, pos, yaw, scale, col(0, 0, 0), 0.0f);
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
