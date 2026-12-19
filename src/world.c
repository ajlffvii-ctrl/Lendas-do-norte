/* Lendas do Norte - terreno procedural, objetos do cenario e colisao */
#include "world.h"
#include "render.h"
#include "vu1.h"
#include "tex.h"
#include "platform.h"
#include "trees.h"

#define T_UV 0.42f     /* repeticoes da textura do solo por metro */

#define NV (W_CELLS + 1)
#define CHUNK 8
#define NCH (W_CELLS / CHUNK)

static float hgt[NV][NV];
static Col   vcol[NV][NV];
static unsigned char vtex[NV][NV];          /* tipo de solo de cada vertice */
static unsigned char ttex[W_CELLS][W_CELLS][2];   /* textura de cada triangulo do solo */
static float ch_minh[NCH][NCH], ch_maxh[NCH][NCH];
static int tree_vu[TREE_NMODELS * 2];   /* malha da VU1 de cada modelo de arvore (perto, longe) */
static int ch_vu[NCH][NCH];   /* malha da VU1 de cada pedaco de terreno */

Obj w_objs[MAX_OBJS];
int w_nobjs;

/* ---------- ruido ---------- */

static float hash2(int x, int z)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFF) / 65535.0f;
}

static float vnoise(float x, float z)
{
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - (float)ix, fz = z - (float)iz;
    float a = hash2(ix, iz), b = hash2(ix + 1, iz);
    float c = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
    fx = fx * fx * (3.0f - 2.0f * fx);
    fz = fz * fz * (3.0f - 2.0f * fz);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fz);
}

static float fbm(float x, float z)
{
    return vnoise(x, z) * 0.55f + vnoise(x * 2.1f + 17.0f, z * 2.1f + 9.0f) * 0.3f +
           vnoise(x * 4.3f + 41.0f, z * 4.3f + 23.0f) * 0.15f;
}

static void bake_objects(void);

static unsigned rng_state = 12345u;
static float frand(void)
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (float)((rng_state >> 8) & 0xFFFF) / 65535.0f;
}

/* distancia do ponto ao caminho vila -> ruinas */
static float path_dist(float x, float z)
{
    float ax = VILLAGE_X + 6.0f, az = VILLAGE_Z - 6.0f;
    float bx = RUIN_X - 6.0f, bz = RUIN_Z + 6.0f;
    float dx = bx - ax, dz = bz - az;
    float t = clampf(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
    float px = ax + dx * t + sinf(t * 6.0f) * 3.0f, pz = az + dz * t;
    return dist2d(x, z, px, pz);
}

static float raw_height(float x, float z)
{
    float h = 3.2f + fbm(x * 0.035f, z * 0.035f) * 6.5f;
    float d = dist2d(x, z, 64.0f, 64.0f), dl, dv, dr;
    h += smooth(44.0f, 64.0f, d) * (16.0f + fbm(x * 0.09f, z * 0.09f) * 16.0f);
    dl = dist2d(x, z, LAKE_X, LAKE_Z);
    h -= smooth(17.0f, 5.0f, dl) * 7.5f;
    dv = dist2d(x, z, VILLAGE_X, VILLAGE_Z);
    h = lerpf(h, 5.0f, smooth(21.0f, 12.0f, dv));
    dr = dist2d(x, z, RUIN_X, RUIN_Z);
    h = lerpf(h, 7.5f, smooth(17.0f, 11.0f, dr));
    return h;
}

float world_height(float x, float z)
{
    float gx = x / W_CELL, gz = z / W_CELL, fx, fz;
    int i, j;
    if (gx < 0) gx = 0;
    if (gz < 0) gz = 0;
    if (gx > W_CELLS - 0.001f) gx = W_CELLS - 0.001f;
    if (gz > W_CELLS - 0.001f) gz = W_CELLS - 0.001f;
    i = (int)gx; j = (int)gz;
    fx = gx - (float)i; fz = gz - (float)j;
    if (fx >= fz)
        return hgt[i][j] + (hgt[i + 1][j] - hgt[i][j]) * fx + (hgt[i + 1][j + 1] - hgt[i + 1][j]) * fz;
    return hgt[i][j] + (hgt[i][j + 1] - hgt[i][j]) * fz + (hgt[i + 1][j + 1] - hgt[i][j + 1]) * fx;
}

V3 world_normal(float x, float z)
{
    float e = 1.0f;
    float hl = world_height(x - e, z), hr = world_height(x + e, z);
    float hd = world_height(x, z - e), hu = world_height(x, z + e);
    return v3norm(v3(hl - hr, 2.0f * e, hd - hu));
}

/* ---------- objetos ---------- */

static float obj_radius(int type, float s)
{
    switch (type) {
    case OB_PINE: return 0.45f * s;
    case OB_ROCK: return 0.9f * s;
    case OB_WELL: return 1.1f;
    case OB_PILLAR: case OB_PILLAR_BROKEN: return 0.65f;
    case OB_ALTAR: return 1.5f;
    case OB_FIRE: return 0.7f;
    case OB_STUMP: return 0.4f;
    default: return 0.0f;
    }
}

static void add_obj(int type, float x, float z, float yaw, float s)
{
    Obj *o;
    if (w_nobjs >= MAX_OBJS) return;
    o = &w_objs[w_nobjs++];
    o->type = type; o->x = x; o->z = z; o->yaw = yaw; o->s = s;
    o->y = world_height(x, z);
    o->radius = obj_radius(type, s);
}

static int spot_free(float x, float z, float r)
{
    int i;
    for (i = 0; i < w_nobjs; i++)
        if (dist2d(x, z, w_objs[i].x, w_objs[i].z) < r + w_objs[i].radius + 0.5f) return 0;
    return 1;
}

void world_init(void)
{
    int i, j, k;
    V3 n;

    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++)
            hgt[i][j] = raw_height((float)i * W_CELL, (float)j * W_CELL);

    /* cores por vertice com luz pre-calculada */
    for (i = 0; i < NV; i++)
        for (j = 0; j < NV; j++) {
            float x = (float)i * W_CELL, z = (float)j * W_CELL, h = hgt[i][j];
            float nz = fbm(x * 0.15f + 100.0f, z * 0.15f), d;
            V3 sun = v3norm(v3(0.45f, 0.8f, -0.35f));
            Col c = colmix(col(72, 104, 48), col(112, 118, 60), nz);   /* grama de tundra */
            int tx = TX_GRASS;
            n = world_normal(x, z);
            if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 13.0f) {
                c = colmix(c, col(118, 98, 68), 0.45f);
                if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 9.0f) tx = TX_DIRT;
            }
            if (path_dist(x, z) < 2.2f) { c = col(128, 104, 72); tx = TX_DIRT; }
            if (n.y < 0.80f) {
                c = colmix(c, col(112, 108, 104), smooth(0.80f, 0.70f, n.y));
                if (n.y < 0.76f) tx = TX_ROCK;
            }
            if (h < W_WATER + 0.5f) { c = col(168, 152, 108); tx = TX_SAND; }
            if (h > 14.5f + nz * 3.0f) {
                c = colmix(col(118, 114, 110), col(236, 240, 246), smooth(0.6f, 0.85f, n.y));
                tx = n.y > 0.72f ? TX_SNOW : TX_ROCK;
            }
            if (dist2d(x, z, RUIN_X, RUIN_Z) < 11.0f) { c = colmix(c, col(110, 106, 96), 0.55f); tx = TX_DIRT; }
            vtex[i][j] = (unsigned char)tx;
            d = v3dot(n, sun);
            if (d < 0) d = 0;
            vcol[i][j] = colscale(c, 0.5f + 0.6f * d);
        }

    /* textura de cada triangulo: a da maioria dos vertices (empate: a mais "forte") */
    for (i = 0; i < W_CELLS; i++)
        for (j = 0; j < W_CELLS; j++) {
            static const int tri[2][3][2] = { { {0,0}, {1,1}, {1,0} }, { {0,0}, {0,1}, {1,1} } };
            int t;
            for (t = 0; t < 2; t++) {
                int a0 = vtex[i + tri[t][0][0]][j + tri[t][0][1]], a1 = vtex[i + tri[t][1][0]][j + tri[t][1][1]];
                int a2 = vtex[i + tri[t][2][0]][j + tri[t][2][1]], best;
                if (a0 == a1 || a0 == a2) best = a0;
                else if (a1 == a2) best = a1;
                else {
                    static const int pri[] = { TX_ROCK, TX_DIRT, TX_SAND, TX_SNOW, TX_GRASS };
                    int q;
                    best = a0;
                    for (q = 0; q < 5; q++)
                        if (a0 == pri[q] || a1 == pri[q] || a2 == pri[q]) { best = pri[q]; break; }
                }
                ttex[i][j][t] = (unsigned char)best;
            }
        }

    for (i = 0; i < NCH; i++)
        for (j = 0; j < NCH; j++) {
            float mn = 1e9f, mx = -1e9f;
            int a, b;
            for (a = 0; a <= CHUNK; a++)
                for (b = 0; b <= CHUNK; b++) {
                    float h = hgt[i * CHUNK + a][j * CHUNK + b];
                    if (h < mn) mn = h;
                    if (h > mx) mx = h;
                }
            ch_minh[i][j] = mn;
            ch_maxh[i][j] = mx;
        }

    /* pedacos de terreno prontos para a VU1 */
    for (i = 0; i < NCH; i++)
        for (j = 0; j < NCH; j++) {
            int a, b, t;
            ch_vu[i][j] = -1;
            if (!vu1_ready() || !vu1_mesh_begin(CHUNK * CHUNK * 6)) continue;
            for (a = 0; a < CHUNK; a++)
                for (b = 0; b < CHUNK; b++) {
                    int x0 = i * CHUNK + a, z0 = j * CHUNK + b;
                    static const int tri[6][2] = { {0,0}, {1,1}, {1,0}, {0,0}, {0,1}, {1,1} };
                    for (t = 0; t < 6; t++) {
                        int xi = x0 + tri[t][0], zi = z0 + tri[t][1];
                        Col c = vcol[xi][zi];
                        float wx = (float)xi * W_CELL, wz = (float)zi * W_CELL;
                        vu1_mesh_vertex_tex(wx, hgt[xi][zi], wz, c.r, c.g, c.b, wx * T_UV, wz * T_UV,
                                            ttex[x0][z0][t / 3]);
                    }
                }
            ch_vu[i][j] = vu1_mesh_end();
        }

    /* arvores: uma malha por modelo, desenhada em cada lugar com a matriz da instancia */
    for (i = 0; i < TREE_NMODELS * 2; i++) {
        const TreeLod *t = &tree_lods[i];
        tree_vu[i] = -1;
        if (!vu1_ready() || !vu1_mesh_begin(t->nverts)) continue;
        for (k = 0; k < t->nverts; k++) {
            const float *v = t->v + k * 8;
            vu1_mesh_vertex_tex(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], t->tex[k / 3]);
        }
        tree_vu[i] = vu1_mesh_end();
    }

    w_nobjs = 0;

    /* vila */
    add_obj(OB_HOUSE, VILLAGE_X - 7.0f, VILLAGE_Z - 6.0f, 0.15f, 1.0f);
    add_obj(OB_HOUSE, VILLAGE_X + 7.5f, VILLAGE_Z - 6.5f, -0.25f, 1.0f);
    add_obj(OB_HOUSE, VILLAGE_X - 7.5f, VILLAGE_Z + 7.0f, PI_F - 0.2f, 1.0f);
    add_obj(OB_HOUSE, VILLAGE_X + 7.0f, VILLAGE_Z + 7.5f, PI_F + 0.3f, 1.0f);
    add_obj(OB_WELL, VILLAGE_X, VILLAGE_Z, 0.3f, 1.0f);
    add_obj(OB_FIRE, VILLAGE_X - 3.5f, VILLAGE_Z + 2.5f, 0.0f, 1.0f);
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z, PI_F * 0.5f, 1.0f);
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z + 4.0f, PI_F * 0.5f, 1.0f);
    add_obj(OB_FENCE, VILLAGE_X - 12.0f, VILLAGE_Z - 4.0f, PI_F * 0.5f, 1.0f);
    add_obj(OB_STUMP, VILLAGE_X + 3.0f, VILLAGE_Z + 3.5f, 0.0f, 1.0f);

    /* ruinas: anel de pilares com dois arcos */
    for (k = 0; k < 8; k++) {
        float a = (float)k * PI_F * 0.25f;
        float x = RUIN_X + 9.0f * cosf(a), z = RUIN_Z + 9.0f * sinf(a);
        float yaw = atan2f(-cosf(a), -sinf(a));
        if (k == 3 || k == 7) add_obj(OB_ARCH, x, z, yaw, 1.0f);
        else if (k == 1 || k == 5) add_obj(OB_PILLAR_BROKEN, x, z, yaw, 1.0f);
        else add_obj(OB_PILLAR, x, z, yaw, 1.0f);
    }
    add_obj(OB_ALTAR, RUIN_X + 1.5f, RUIN_Z - 1.5f, 0.785f, 1.0f);
    add_obj(OB_PILLAR_BROKEN, RUIN_X - 14.0f, RUIN_Z + 4.0f, 0.4f, 1.0f);
    add_obj(OB_PILLAR, RUIN_X - 15.0f, RUIN_Z + 8.0f, 0.4f, 1.0f);

    /* pedras */
    rng_state = 777u;
    for (k = 0; k < 400 && w_nobjs < 70; k++) {
        float x = 8.0f + frand() * 112.0f, z = 8.0f + frand() * 112.0f, s = 0.6f + frand() * 1.0f;
        float h = world_height(x, z);
        if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 16.0f) continue;
        if (dist2d(x, z, RUIN_X, RUIN_Z) < 13.0f) continue;
        if (path_dist(x, z) < 3.0f || h < W_WATER + 0.3f) continue;
        if (!spot_free(x, z, s)) continue;
        add_obj(OB_ROCK, x, z, frand() * 6.28f, s);
    }

    /* pinheiros, em manchas de floresta */
    for (k = 0; k < 3000 && w_nobjs < MAX_OBJS - 20; k++) {
        float x = 6.0f + frand() * 116.0f, z = 6.0f + frand() * 116.0f, s = 0.8f + frand() * 0.5f;
        float h = world_height(x, z), forest = fbm(x * 0.05f + 50.0f, z * 0.05f + 30.0f);
        if (forest < 0.48f && frand() > 0.08f) continue;
        if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 16.0f) continue;
        if (dist2d(x, z, RUIN_X, RUIN_Z) < 13.0f) continue;
        if (dist2d(x, z, 72.0f, 100.0f) < 4.0f) continue;   /* bau escondido */
        if (path_dist(x, z) < 3.2f || h < W_WATER + 0.7f || h > 16.0f) continue;
        if (world_normal(x, z).y < 0.75f) continue;
        if (!spot_free(x, z, 1.2f)) continue;
        add_obj(OB_PINE, x, z, frand() * 6.28f, s);
        {   /* modelo: pinheiros (com neve no alto); arvores de copa nas partes baixas e perto do lago */
            Obj *o = &w_objs[w_nobjs - 1];
            float r = frand();
            if (h > 10.5f) o->model = r < 0.5f ? TM_PINE1S : TM_PINE2S;
            else if (h < 7.5f && (r < 0.3f || (dist2d(x, z, LAKE_X, LAKE_Z) < 22.0f && r < 0.6f)))
                o->model = TM_OAK1 + (int)(frand() * 2.99f);
            else o->model = TM_PINE1 + (int)(frand() * 2.99f);
            if (o->model >= TM_OAK1) o->radius = 0.4f * s;
        }
    }
    bake_objects();
}

/* ---------- colisao ---------- */

static int push_circle(float *x, float *z, float r, float cx, float cz, float cr)
{
    float dx = *x - cx, dz = *z - cz, d = sqrtf(dx * dx + dz * dz), m = r + cr;
    if (d >= m) return 0;
    if (d < 1e-4f) { dx = 1; dz = 0; d = 1; }
    *x = cx + dx / d * m;
    *z = cz + dz / d * m;
    return 1;
}

static int push_obb(float *x, float *z, float r, const Obj *o, float hx, float hz)
{
    float c = cosf(o->yaw), s = sinf(o->yaw);
    float dx = *x - o->x, dz = *z - o->z;
    float lx = dx * c - dz * s, lz = dx * s + dz * c;   /* inversa de r_local */
    float px = clampf(lx, -hx, hx), pz = clampf(lz, -hz, hz);
    float ex = lx - px, ez = lz - pz, d = sqrtf(ex * ex + ez * ez);
    if (d >= r) return 0;
    if (d < 1e-4f) {
        float ox = hx - fabsf(lx), oz = hz - fabsf(lz);
        if (ox < oz) lx = (lx < 0 ? -1.0f : 1.0f) * (hx + r);
        else lz = (lz < 0 ? -1.0f : 1.0f) * (hz + r);
    } else {
        lx = px + ex / d * r;
        lz = pz + ez / d * r;
    }
    *x = o->x + lx * c + lz * s;
    *z = o->z - lx * s + lz * c;
    return 1;
}

int world_collide(float *x, float *z, float r)
{
    int i, hit = 0;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        if (fabsf(*x - o->x) > 6.0f || fabsf(*z - o->z) > 6.0f) continue;
        if (o->type == OB_HOUSE) hit |= push_obb(x, z, r, o, 3.1f, 2.4f);
        else if (o->type == OB_ARCH) {
            V3 b = v3(o->x, 0, o->z);
            V3 p1 = r_local(b, o->yaw, -1.7f, 0, 0), p2 = r_local(b, o->yaw, 1.7f, 0, 0);
            hit |= push_circle(x, z, r, p1.x, p1.z, 0.6f);
            hit |= push_circle(x, z, r, p2.x, p2.z, 0.6f);
        } else if (o->radius > 0.0f) hit |= push_circle(x, z, r, o->x, o->z, o->radius);
    }
    return hit;
}

/* ---------- desenho ---------- */

void world_draw_terrain(void)
{
    static VV vv[CHUNK + 1][CHUNK + 1];
    int ci, cj, a, b;
    for (ci = 0; ci < NCH; ci++)
        for (cj = 0; cj < NCH; cj++) {
            float mn = ch_minh[ci][cj], mx = ch_maxh[ci][cj];
            V3 c = v3(((float)(ci * CHUNK) + CHUNK * 0.5f) * W_CELL, (mn + mx) * 0.5f,
                      ((float)(cj * CHUNK) + CHUNK * 0.5f) * W_CELL);
            float rad = 11.4f + (mx - mn) * 0.5f;
            if (!r_sphere_visible(c, rad)) continue;

            if (vu1_active() && ch_vu[ci][cj] >= 0) {
                V3 cp = r_cam_pos();
                if (dist2d(cp.x, cp.z, c.x, c.z) > 15.0f + (mx - mn) * 0.5f) {
                    vu1_draw_static(ch_vu[ci][cj]);
                    goto water;
                }
            }

            for (a = 0; a <= CHUNK; a++)
                for (b = 0; b <= CHUNK; b++) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b;
                    V3 p = r_to_view(v3((float)i * W_CELL, hgt[i][j], (float)j * W_CELL));
                    VV *v = &vv[a][b];
                    v->x = p.x; v->y = p.y; v->z = p.z;
                    /* com textura a neblina e do GS: cor sem neblina */
                    v->r = vcol[i][j].r; v->g = vcol[i][j].g; v->b = vcol[i][j].b;
                    v->u = (float)i * W_CELL * T_UV; v->v = (float)j * W_CELL * T_UV;
                    r_vv_prep(v);
                }
            for (a = 0; a < CHUNK; a++)
                for (b = 0; b < CHUNK; b++) {
                    int i = ci * CHUNK + a, j = cj * CHUNK + b;
                    r_tri_view_tex(&vv[a][b], &vv[a + 1][b + 1], &vv[a + 1][b], ttex[i][j][0]);
                    r_tri_view_tex(&vv[a][b], &vv[a][b + 1], &vv[a + 1][b + 1], ttex[i][j][1]);
                }

        water:
            /* agua */
            if (mn < W_WATER) {
                for (a = 0; a < CHUNK; a += 2)
                    for (b = 0; b < CHUNK; b += 2) {
                        float x0 = (float)(ci * CHUNK + a) * W_CELL, z0 = (float)(cj * CHUNK + b) * W_CELL;
                        float x1 = x0 + 2.0f * W_CELL, z1 = z0 + 2.0f * W_CELL;
                        float m = hgt[ci * CHUNK + a][cj * CHUNK + b];
                        if (hgt[ci * CHUNK + a + 2][cj * CHUNK + b] < m) m = hgt[ci * CHUNK + a + 2][cj * CHUNK + b];
                        if (hgt[ci * CHUNK + a][cj * CHUNK + b + 2] < m) m = hgt[ci * CHUNK + a][cj * CHUNK + b + 2];
                        if (hgt[ci * CHUNK + a + 2][cj * CHUNK + b + 2] < m) m = hgt[ci * CHUNK + a + 2][cj * CHUNK + b + 2];
                        if (world_height(x0 + W_CELL, z0 + W_CELL) < m) m = world_height(x0 + W_CELL, z0 + W_CELL);
                        if (m >= W_WATER) continue;
                        r_tex(TX_WATER, 0.18f);
                        r_tex_frame(v3(0, 0, 0), 0.0f);
                        r_quad(v3(x0, W_WATER, z0), v3(x0, W_WATER, z1), v3(x1, W_WATER, z1),
                               v3(x1, W_WATER, z0), col(48, 92, 128), 0);
                        r_tex(TX_NONE, 1.0f);
                    }
            }
        }
}

/* camada de galhos: cone em estrela (pontas dos galhos para fora e caidas, reentrancias no meio) */
static void branch_layer(const M34 *m, float y0, float h, float r, int n, Col c, int idx)
{
    V3 ring[24], apex = m_pt(m, 0, y0 + h, 0);
    int i;
    if (n > 12) n = 12;
    for (i = 0; i < 2 * n; i++) {
        float a = (float)i * PI_F / (float)n + (hash2(idx + i, 71) - 0.5f) * 0.12f;
        int tip = !(i & 1);
        float rr = tip ? r * (0.92f + 0.16f * hash2(idx * 3 + i, 72)) : r * 0.62f;
        float yy = tip ? y0 - h * 0.12f : y0 + h * 0.08f;
        ring[i] = m_pt(m, rr * cosf(a), yy, rr * sinf(a));
    }
    for (i = 0; i < 2 * n; i++) {
        int j = (i + 1) % (2 * n);
        r_tri(ring[j], ring[i], apex, colscale(c, (i & 1) ? 0.9f : 1.0f), 0);
    }
    /* por baixo (visto de perto, debaixo da arvore) */
    {
        V3 cb_ = m_pt(m, 0, y0 + h * 0.15f, 0);
        for (i = 0; i < 2 * n; i++) r_tri(ring[i], ring[(i + 1) % (2 * n)], cb_, colscale(c, 0.55f), 0);
    }
}

static void draw_pine(const Obj *o, float dist, int idx)
{
    V3 b = v3(o->x, o->y - 0.2f, o->z);
    float s = o->s, h1 = hash2(idx, 5), h2 = hash2(idx, 9);
    Col g = colmix(col(38, 72, 46), col(50, 84, 46), h1);
    int snow = o->y > 10.5f, k;
    M34 m;
    if (dist > 18.0f) {
        r_tex(TX_NEEDLES, 0.7f);
        r_cone(v3(b.x, b.y + 0.8f * s, b.z), 1.6f * s, 4.8f * s, 6, g, 0);
        r_tex(TX_NONE, 1.0f);
        return;
    }
    m_from(&m, b, o->yaw);
    m_sc(&m, s);
    /* tronco com casca */
    r_tex(TX_BARK, 1.6f);
    r_mcyl(&m, 0.0f, 1.6f, 0.22f, 0.15f, 7, col(96, 68, 44), 0);
    r_mcyl(&m, 1.6f, 4.6f, 0.15f, 0.04f, 6, col(90, 64, 42), 0);
    /* galhos em camadas, cada uma girada e um pouco caida, com o verde clareando para cima */
    r_tex(TX_NEEDLES, 1.1f);
    m_rz(&m, 0.03f + 0.03f * h2);
    for (k = 0; k < 5; k++) {
        static const float y0[5] = { 0.85f, 1.55f, 2.25f, 2.95f, 3.6f };
        static const float hh[5] = { 1.35f, 1.3f, 1.2f, 1.05f, 1.15f };
        static const float rr[5] = { 1.85f, 1.55f, 1.25f, 0.92f, 0.55f };
        Col c = colscale(g, 0.86f + 0.07f * (float)k);
        if (snow && k == 4) c = col(226, 230, 238);
        m_ry(&m, 0.45f + 0.2f * h1);
        branch_layer(&m, y0[k], hh[k], rr[k] * (0.92f + 0.16f * hash2(idx, k + 30)), k < 3 ? 8 : 6, c,
                     idx * 11 + k);
    }
    r_tex(TX_NONE, 1.0f);
}

/* tora deitada ao longo do x local, de x0 a x1, centro em (y, z) */
static void log_x(const M34 *m, float x0, float x1, float y, float z, float r, Col c)
{
    M34 t = *m;
    m_tr(&t, x0, y, z);
    m_rz(&t, -PI_F * 0.5f);          /* y local passa a apontar para +x */
    r_mcyl(&t, 0.0f, x1 - x0, r, r, 6, c, 2);
}

/* tora deitada ao longo do z local */
static void log_z(const M34 *m, float z0, float z1, float y, float x, float r, Col c)
{
    M34 t = *m;
    m_tr(&t, x, y, z0);
    m_rx(&t, PI_F * 0.5f);           /* y local passa a apontar para +z */
    r_mcyl(&t, 0.0f, z1 - z0, r, r, 6, c, 2);
}

static void draw_house(const Obj *o)
{
    V3 b = v3(o->x, o->y - 0.3f, o->z);
    float y = o->yaw;
    Col stone = col(116, 112, 104);
    Col logA = col(140, 104, 70), logB = col(124, 90, 60), beam = col(82, 58, 36);
    M34 m, c;
    int k;
    m_from(&m, b, y);
    /* alicerce de pedra */
    r_tex(TX_MASONRY, 0.62f);
    r_box(b, 3.25f, 2.5f, 0.72f, y, stone, 0);
    /* parede de toras: miolo + toras redondas que se cruzam nos cantos */
    r_tex(TX_WOOD, 0.7f);
    r_mbox(&m, -2.95f, 0.7f, -2.2f, 2.95f, 3.1f, 2.2f, logB, 0);
    for (k = 0; k < 7; k++) {
        float ly = 0.88f + (float)k * 0.34f, r = 0.18f;
        Col lc = (k & 1) ? logA : logB;
        log_x(&m, -3.35f, 3.35f, ly + ((k & 1) ? 0.0f : 0.0f), 2.2f, r, lc);
        log_x(&m, -3.35f, 3.35f, ly, -2.2f, r, lc);
        log_z(&m, -2.6f, 2.6f, ly + 0.17f, 3.0f, r * 0.97f, colscale(lc, 0.96f));
        log_z(&m, -2.6f, 2.6f, ly + 0.17f, -3.0f, r * 0.97f, colscale(lc, 0.96f));
    }
    /* telhado de telhas de madeira, oitoes de tabuas */
    r_tex(TX_SHINGLE, 0.8f);
    r_tex_alt(TX_PLANK, 0.6f);
    r_roof(v3(b.x, b.y + 3.06f, b.z), 3.6f, 2.95f, 1.95f, y, col(104, 74, 50));
    r_tex_alt(TX_NONE, 1.0f);
    /* cumeeira (tora) e ornamentos cruzados nas pontas */
    r_tex(TX_WOOD, 0.9f);
    log_x(&m, -3.75f, 3.75f, 5.0f, 0.0f, 0.14f, beam);
    for (k = -1; k <= 1; k += 2) {
        c = m;
        m_tr(&c, (float)k * 3.62f, 4.85f, 0);
        m_rx(&c, 0.75f);
        r_mtaper(&c, 0.0f, 1.0f, 0.07f, 0.09f, 0.05f, 0.06f, 0, beam, 0);
        c = m;
        m_tr(&c, (float)k * 3.62f, 4.85f, 0);
        m_rx(&c, -0.75f);
        r_mtaper(&c, 0.0f, 1.0f, 0.07f, 0.09f, 0.05f, 0.06f, 0, beam, 0);
    }
    /* porta de tabuas com moldura e degrau de pedra */
    r_mbox(&m, -0.74f, 0.7f, 2.3f, 0.74f, 2.7f, 2.46f, beam, 0);
    r_tex(TX_PLANK, 0.7f);
    r_mbox(&m, -0.56f, 0.7f, 2.36f, 0.56f, 2.48f, 2.5f, col(92, 64, 40), 0);
    r_tex(TX_MASONRY, 0.62f);
    r_mbox(&m, -0.95f, 0.3f, 2.4f, 0.95f, 0.72f, 3.05f, stone, 0);
    /* janelas iluminadas com moldura */
    r_tex(TX_WOOD, 0.9f);
    for (k = -1; k <= 1; k += 2) {
        r_mbox(&m, (float)k * 1.9f - 0.46f, 1.42f, 2.3f, (float)k * 1.9f + 0.46f, 2.18f, 2.42f, beam, 0);
        r_tex(TX_NONE, 1.0f);
        r_mbox(&m, (float)k * 1.9f - 0.33f, 1.55f, 2.33f, (float)k * 1.9f + 0.33f, 2.05f, 2.45f,
               col(232, 176, 84), RF_EMISSIVE);
        r_tex(TX_WOOD, 0.9f);
    }
    /* chamine de pedra */
    r_tex(TX_MASONRY, 0.8f);
    c = m;
    m_tr(&c, 2.0f, 0, -1.0f);
    r_mtaper(&c, 2.6f, 5.6f, 0.38f, 0.38f, 0.32f, 0.32f, 0, stone, 0);
    r_tex(TX_NONE, 1.0f);
}

static void draw_rock(const Obj *o, int idx)
{
    /* rocha irregular: aneis de pontos com ruido, base enterrada */
    enum { RS = 9, RK = 5 };
    static const float ry[RK] = { -0.4f, 0.15f, 0.6f, 0.95f, 1.12f };
    static const float rr[RK] = { 1.05f, 1.0f, 0.82f, 0.5f, 0.18f };
    V3 ring[RK][RS];
    M34 m;
    int k, i;
    Col base = colmix(col(118, 116, 112), col(132, 124, 110), hash2(idx, 3));
    float sq = 0.72f + 0.25f * hash2(idx, 11), tilt = (hash2(idx, 17) - 0.5f) * 0.3f;
    m_from(&m, v3(o->x, o->y, o->z), o->yaw);
    m_rz(&m, tilt);
    m_sc(&m, o->s);
    r_tex(TX_ROCK, 0.9f);
    for (k = 0; k < RK; k++)
        for (i = 0; i < RS; i++) {
            float a = (float)i * 2.0f * PI_F / (float)RS + (hash2(idx + i, k + 60) - 0.5f) * 0.4f;
            float r = rr[k] * (0.78f + 0.44f * hash2(idx * 7 + i, k));
            float yy = ry[k] * (0.8f + 0.4f * hash2(idx, k + 20)) + (hash2(idx + i * 3, k + 80) - 0.5f) * 0.12f;
            ring[k][i] = m_pt(&m, r * cosf(a), yy, r * sinf(a) * sq);
        }
    for (k = 0; k < RK - 1; k++)
        for (i = 0; i < RS; i++) {
            int j = (i + 1) % RS;
            Col c = colscale(base, 0.93f + 0.14f * hash2(idx + i, k + 40));
            r_tri(ring[k][j], ring[k][i], ring[k + 1][i], c, 0);
            r_tri(ring[k][j], ring[k + 1][i], ring[k + 1][j], c, 0);
        }
    for (i = 0; i < RS; i++)
        r_tri(m_pt(&m, 0, ry[RK - 1] * 1.08f, 0), ring[RK - 1][(i + 1) % RS], ring[RK - 1][i], base, 0);
    r_tex(TX_NONE, 1.0f);
}

/* bloco de pedra das ruinas com chanfro no topo (menos quadrado) */
static void ruin_block(V3 base, float hx, float hz, float h, float yaw, Col c)
{
    M34 m;
    m_from(&m, base, yaw);
    r_mtaper(&m, 0.0f, h - 0.08f, hx, hz, hx, hz, 0, c, 0);
    r_mtaper(&m, h - 0.08f, h, hx, hz, hx - 0.07f, hz - 0.07f, 0, colscale(c, 1.05f), 0);
}

static void draw_obj(const Obj *o, float time, int idx)
{
    V3 b = v3(o->x, o->y, o->z);
    float y = o->yaw;
    Col stone = col(138, 136, 128);
    switch (o->type) {
    case OB_ROCK:
        if (r_view_dist(b) > 22.0f) r_cone(v3(b.x, b.y - 0.3f, b.z), 1.05f * o->s, 1.3f * o->s, 5, col(118, 116, 110), 0);
        else draw_rock(o, idx);
        break;
    case OB_HOUSE: draw_house(o); break;
    case OB_WELL: {
        M34 m;
        m_from(&m, v3(b.x, b.y - 0.2f, b.z), y);
        r_tex(TX_MASONRY, 0.9f);
        r_mcyl(&m, 0.0f, 1.0f, 0.98f, 0.95f, 10, stone, 0);
        r_tex(TX_NONE, 1.0f);
        r_mcyl(&m, 0.99f, 1.0f, 0.8f, 0.8f, 10, col(30, 50, 70), RF_EMISSIVE);
        r_tex(TX_WOOD, 1.0f);
        r_box(r_local(b, y, -0.88f, 0.8f, 0), 0.08f, 0.08f, 1.6f, y, col(98, 72, 46), 0);
        r_box(r_local(b, y, 0.88f, 0.8f, 0), 0.08f, 0.08f, 1.6f, y, col(98, 72, 46), 0);
        r_tex(TX_SHINGLE, 1.1f);
        r_tex_alt(TX_PLANK, 1.0f);
        r_roof(v3(b.x, b.y + 2.4f, b.z), 1.25f, 1.15f, 0.8f, y, col(100, 72, 48));
        r_tex_alt(TX_NONE, 1.0f);
        r_tex(TX_NONE, 1.0f);
        break;
    }
    case OB_PILLAR:
        r_tex(TX_RUIN, 0.45f);
        ruin_block(v3(b.x, b.y - 0.3f, b.z), 0.5f, 0.5f, 4.3f, y, stone);
        ruin_block(v3(b.x, b.y - 0.35f, b.z), 0.62f, 0.62f, 0.75f, y, colscale(stone, 0.9f));
        ruin_block(v3(b.x, b.y + 1.4f, b.z), 0.54f, 0.54f, 0.25f, y, colscale(stone, 0.85f));
        ruin_block(v3(b.x, b.y + 4.0f, b.z), 0.65f, 0.65f, 0.35f, y, colscale(stone, 0.92f));
        r_tex(TX_NONE, 1.0f);
        break;
    case OB_PILLAR_BROKEN:
        r_tex(TX_RUIN, 0.45f);
        ruin_block(v3(b.x, b.y - 0.3f, b.z), 0.5f, 0.5f, 1.8f, y + 0.2f, stone);
        ruin_block(v3(b.x, b.y - 0.35f, b.z), 0.62f, 0.62f, 0.75f, y + 0.2f, colscale(stone, 0.9f));
        ruin_block(r_local(b, y, 1.3f, -0.1f, 0.6f), 0.45f, 0.9f, 0.5f, y + 0.9f, colscale(stone, 0.9f));
        r_tex(TX_NONE, 1.0f);
        break;
    case OB_ARCH:
        r_tex(TX_RUIN, 0.45f);
        ruin_block(r_local(b, y, -1.7f, -0.3f, 0), 0.5f, 0.5f, 4.4f, y, stone);
        ruin_block(r_local(b, y, 1.7f, -0.3f, 0), 0.5f, 0.5f, 4.4f, y, stone);
        r_box(r_local(b, y, 0, 4.1f, 0), 2.4f, 0.55f, 0.6f, y, colscale(stone, 0.95f), 2);
        r_tex(TX_NONE, 1.0f);
        break;
    case OB_ALTAR:
        r_tex(TX_RUIN, 0.6f);
        ruin_block(v3(b.x, b.y - 0.2f, b.z), 1.3f, 0.8f, 1.1f, y, col(100, 100, 96));
        ruin_block(v3(b.x, b.y + 0.9f, b.z), 1.55f, 1.0f, 0.22f, y, col(108, 108, 104));
        r_tex(TX_NONE, 1.0f);
        if (time >= 0.0f)
            r_box(r_local(b, y, 0, 1.12f, 0), 0.25f, 0.25f, 0.25f, y + time, col(110, 190, 255), RF_EMISSIVE);
        break;
    case OB_FIRE: {
        float f = 0.8f + 0.2f * sinf(time * 13.0f + (float)idx) + 0.1f * sinf(time * 29.0f);
        r_box(b, 0.7f, 0.12f, 0.2f, 0.4f, col(80, 56, 36), 0);
        r_box(b, 0.7f, 0.12f, 0.2f, 2.0f, col(80, 56, 36), 0);
        r_cone(v3(b.x, b.y + 0.1f, b.z), 0.5f, 1.1f * f, 5, col(255, 140, 40), RF_EMISSIVE);
        r_cone(v3(b.x, b.y + 0.15f, b.z), 0.28f, 0.8f * f, 4, col(255, 225, 110), RF_EMISSIVE);
        break;
    }
    case OB_FENCE: {
        M34 m;
        r_tex(TX_WOOD, 1.2f);
        m_from(&m, r_local(b, y, -2.0f, -0.2f, 0), y);
        r_mcyl(&m, 0.0f, 1.3f, 0.09f, 0.08f, 6, col(100, 74, 48), 0);
        m_from(&m, r_local(b, y, 2.0f, -0.2f, 0), y);
        r_mcyl(&m, 0.0f, 1.3f, 0.09f, 0.08f, 6, col(100, 74, 48), 0);
        m_from(&m, b, y);
        log_x(&m, -2.1f, 2.1f, 0.5f, 0.0f, 0.06f, col(116, 86, 56));
        log_x(&m, -2.1f, 2.1f, 0.9f, 0.0f, 0.06f, col(116, 86, 56));
        r_tex(TX_NONE, 1.0f);
        break;
    }
    case OB_STUMP: {
        M34 m;
        m_from(&m, v3(b.x, b.y - 0.2f, b.z), y);
        r_tex(TX_BARK, 1.6f);
        r_mcyl(&m, 0.0f, 0.6f, 0.4f, 0.34f, 8, col(96, 70, 46), 0);
        r_tex(TX_NONE, 1.0f);
        break;
    }
    default: break;
    }
}

static void bake_objects(void)
{
    int i;
    for (i = 0; i < w_nobjs; i++) {
        Obj *o = &w_objs[i];
        o->bnt = o->lnt = 0;
        o->vu_near = o->vu_far = -1;
        if (o->type == OB_FIRE || o->type == OB_PINE) continue;   /* fogo e animado; arvores sao instancias */
        r_tex_frame(v3(o->x, o->y, o->z), o->yaw);
        r_capture_begin();
        if (o->type == OB_PINE) draw_pine(o, 0.0f, i);
        else if (o->type == OB_ROCK) draw_rock(o, i);
        else draw_obj(o, -1.0f, i);
        r_capture_end(&o->bv, &o->bnv, &o->bt, &o->bnt);
        o->vu_near = r_captured_to_vu(o->bv, o->bnv, o->bt, o->bnt);
        o->vu_far = -1;
        if (o->type == OB_PINE || o->type == OB_ROCK) {
            r_capture_begin();
            if (o->type == OB_PINE) draw_pine(o, 100.0f, i);
            else {
                r_tex(TX_ROCK, 0.9f);
                r_cone(v3(o->x, o->y - 0.3f, o->z), 1.05f * o->s, 1.3f * o->s, 6, col(118, 116, 110), 0);
                r_tex(TX_NONE, 1.0f);
            }
            r_capture_end(&o->lv, &o->lnv, &o->lt, &o->lnt);
            o->vu_far = r_captured_to_vu(o->lv, o->lnv, o->lt, o->lnt);
        }
    }
}

/* arvore importada: VU1 com a matriz da instancia (longe da camera) ou EE com recorte (perto) */
static void draw_tree(const Obj *o, float d)
{
    int lod = d > 20.0f, k;
    const TreeLod *t = &tree_lods[o->model * 2 + lod];
    float c = cosf(o->yaw) * o->s, sn = sinf(o->yaw) * o->s, s = o->s;
    float bx = o->x, by = o->y - 0.15f, bz = o->z;
    if (vu1_active() && tree_vu[o->model * 2 + lod] >= 0 && d > t->radius * s + 3.5f) {
        /* modelo -> mundo: giro em y (como r_local), escala, posicao; depois mundo -> camera */
        float V[12], M[12], MV[12];
        int i, j;
        M[0] = c;   M[1] = 0; M[2] = sn;  M[3] = bx;
        M[4] = 0;   M[5] = s; M[6] = 0;   M[7] = by;
        M[8] = -sn; M[9] = 0; M[10] = c;  M[11] = bz;
        r_view_matrix(V);
        for (i = 0; i < 3; i++)
            for (j = 0; j < 4; j++)
                MV[i * 4 + j] = V[i * 4] * M[j] + V[i * 4 + 1] * M[4 + j] + V[i * 4 + 2] * M[8 + j] +
                                (j == 3 ? V[i * 4 + 3] : 0.0f);
        vu1_begin_skinned((const float (*)[12])MV, 1, 0.0f, 0, 0, 0, 0);
        vu1_draw_skinned(tree_vu[o->model * 2 + lod]);
        return;
    }
    for (k = 0; k + 2 < t->nverts; k += 3) {
        VV vv[3];
        int q;
        for (q = 0; q < 3; q++) {
            const float *v = t->v + (k + q) * 8;
            V3 p = r_to_view(v3(bx + v[0] * c + v[2] * sn, by + v[1] * s, bz - v[0] * sn + v[2] * c));
            vv[q].x = p.x; vv[q].y = p.y; vv[q].z = p.z;
            vv[q].r = v[3]; vv[q].g = v[4]; vv[q].b = v[5];
            vv[q].u = v[6]; vv[q].v = v[7];
            r_vv_prep(&vv[q]);
        }
        r_tri_view_tex(&vv[0], &vv[1], &vv[2], t->tex[k / 3]);
    }
}

static float obj_bound(int type)
{
    switch (type) {
    case OB_HOUSE: return 5.5f;
    case OB_PINE: return 3.8f;
    case OB_PILLAR: case OB_ARCH: return 3.0f;
    default: return 2.0f;
    }
}

void world_draw_objects(float time)
{
    int i;
    for (i = 0; i < w_nobjs; i++) {
        const Obj *o = &w_objs[i];
        float bound = obj_bound(o->type) * (o->s > 1.0f ? o->s : 1.0f);
        V3 c = v3(o->x, o->y + bound * 0.6f, o->z);
        if (!r_sphere_visible(c, bound)) continue;
        if (o->type == OB_PINE) { draw_tree(o, r_view_dist(c)); continue; }
        if (o->bnt == 0) { draw_obj(o, time, i); continue; }
        {
            float d = r_view_dist(c);
            int far_ = o->lnt && d > (o->type == OB_PINE ? 18.0f : 22.0f);
            /* longe da camera: VU1; colado na camera: EE (que sabe recortar) */
            if (vu1_active() && d > bound + 3.0f && (far_ ? o->vu_far : o->vu_near) >= 0)
                vu1_draw_static(far_ ? o->vu_far : o->vu_near);
            else if (far_) r_draw_captured(o->lv, o->lnv, o->lt, o->lnt);
            else r_draw_captured(o->bv, o->bnv, o->bt, o->bnt);
        }
        if (o->type == OB_ALTAR) {
            V3 b = v3(o->x, o->y, o->z);
            r_box(r_local(b, o->yaw, 0, 1.12f, 0), 0.25f, 0.25f, 0.25f, o->yaw + time, col(110, 190, 255), RF_EMISSIVE);
        }
    }
}
