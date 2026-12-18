/* Lendas do Norte - terreno procedural, objetos do cenario e colisao */
#include "world.h"
#include "render.h"
#include "vu1.h"

#define NV (W_CELLS + 1)
#define CHUNK 8
#define NCH (W_CELLS / CHUNK)

static float hgt[NV][NV];
static Col   vcol[NV][NV];
static float ch_minh[NCH][NCH], ch_maxh[NCH][NCH];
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
            n = world_normal(x, z);
            if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) < 13.0f) c = colmix(c, col(118, 98, 68), 0.45f);
            if (path_dist(x, z) < 2.2f) c = col(128, 104, 72);
            if (n.y < 0.80f) c = colmix(c, col(112, 108, 104), smooth(0.80f, 0.70f, n.y));
            if (h < W_WATER + 0.5f) c = col(168, 152, 108);
            if (h > 14.5f + nz * 3.0f) c = colmix(col(118, 114, 110), col(236, 240, 246), smooth(0.6f, 0.85f, n.y));
            if (dist2d(x, z, RUIN_X, RUIN_Z) < 11.0f) c = colmix(c, col(110, 106, 96), 0.55f);
            d = v3dot(n, sun);
            if (d < 0) d = 0;
            vcol[i][j] = colscale(c, 0.5f + 0.6f * d);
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
                        vu1_mesh_vertex((float)xi * W_CELL, hgt[xi][zi], (float)zi * W_CELL, 1.0f,
                                        0, 0, 0, 1.0f, c.r, c.g, c.b, 0, 0);
                    }
                }
            ch_vu[i][j] = vu1_mesh_end();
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
                    Col f = r_apply_fog(vcol[i][j], p.z);
                    VV *v = &vv[a][b];
                    v->x = p.x; v->y = p.y; v->z = p.z;
                    v->r = f.r; v->g = f.g; v->b = f.b;
                    r_vv_prep(v);
                }
            for (a = 0; a < CHUNK; a++)
                for (b = 0; b < CHUNK; b++) {
                    r_tri_view(&vv[a][b], &vv[a + 1][b + 1], &vv[a + 1][b]);
                    r_tri_view(&vv[a][b], &vv[a][b + 1], &vv[a + 1][b + 1]);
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
                        r_quad(v3(x0, W_WATER, z0), v3(x0, W_WATER, z1), v3(x1, W_WATER, z1),
                               v3(x1, W_WATER, z0), col(48, 92, 128), 0);
                    }
            }
        }
}

static void draw_pine(const Obj *o, float dist, int idx)
{
    V3 b = v3(o->x, o->y - 0.2f, o->z);
    float s = o->s;
    Col g = (idx & 1) ? col(38, 72, 46) : col(46, 80, 44);
    int snow = o->y > 10.5f;
    M34 m;
    if (dist > 18.0f) {
        r_cone(v3(b.x, b.y + 0.8f * s, b.z), 1.5f * s, 4.6f * s, 5, g, 0);
        return;
    }
    m_from(&m, b, o->yaw);
    m_sc(&m, s);
    r_mcyl(&m, 0.0f, 1.4f, 0.2f, 0.14f, 5, col(92, 66, 42), 0);
    m_rz(&m, 0.04f);
    r_mcone(&m, 0.9f, 1.9f, 1.75f, 7, colscale(g, 0.92f), 0);
    m_ry(&m, 0.5f);
    r_mcone(&m, 1.9f, 1.8f, 1.38f, 7, g, 0);
    m_ry(&m, 0.5f);
    m_rx(&m, 0.04f);
    r_mcone(&m, 2.9f, 1.6f, 1.0f, 6, colscale(g, 1.1f), 0);
    r_mcone(&m, 3.8f, 1.3f, 0.6f, 5, snow ? col(232, 236, 242) : colscale(g, 1.2f), 0);
}

static void draw_house(const Obj *o)
{
    V3 b = v3(o->x, o->y - 0.3f, o->z);
    float y = o->yaw;
    Col stone = col(112, 110, 102);
    Col logA = col(132, 97, 64), logB = col(114, 83, 55), beam = col(78, 54, 34);
    M34 m, c;
    int k;
    m_from(&m, b, y);
    r_box(b, 3.2f, 2.45f, 0.7f, y, stone, 0);
    /* paredes de toras em faixas alternadas */
    for (k = 0; k < 4; k++)
        r_mbox(&m, -3.0f, 0.7f + (float)k * 0.6f, -2.25f, 3.0f, 1.3f + (float)k * 0.6f, 2.25f,
               (k & 1) ? logB : logA, 0);
    /* colunas nos cantos */
    for (k = 0; k < 4; k++) {
        float sx = (k & 1) ? 3.0f : -3.0f, sz = (k & 2) ? 2.25f : -2.25f;
        r_mbox(&m, sx - 0.18f, 0.6f, sz - 0.18f, sx + 0.18f, 3.15f, sz + 0.18f, beam, 0);
    }
    r_roof(v3(b.x, b.y + 3.1f, b.z), 3.5f, 2.85f, 1.9f, y, col(88, 62, 42));
    /* cumeeira e ornamentos cruzados nas pontas */
    r_mbox(&m, -3.6f, 4.95f, -0.12f, 3.6f, 5.12f, 0.12f, beam, 2);
    for (k = -1; k <= 1; k += 2) {
        c = m;
        m_tr(&c, (float)k * 3.55f, 4.85f, 0);
        m_rx(&c, 0.75f);
        r_mtaper(&c, 0.0f, 1.0f, 0.07f, 0.09f, 0.05f, 0.06f, 0, beam, 0);
        c = m;
        m_tr(&c, (float)k * 3.55f, 4.85f, 0);
        m_rx(&c, -0.75f);
        r_mtaper(&c, 0.0f, 1.0f, 0.07f, 0.09f, 0.05f, 0.06f, 0, beam, 0);
    }
    /* porta com moldura e degrau */
    r_mbox(&m, -0.72f, 0.7f, 2.2f, 0.72f, 2.65f, 2.36f, beam, 0);
    r_mbox(&m, -0.55f, 0.7f, 2.25f, 0.55f, 2.45f, 2.4f, col(62, 42, 26), 0);
    r_mbox(&m, -0.9f, 0.3f, 2.3f, 0.9f, 0.7f, 2.95f, stone, 0);
    /* janelas iluminadas com moldura */
    for (k = -1; k <= 1; k += 2) {
        r_mbox(&m, (float)k * 1.9f - 0.45f, 1.45f, 2.22f, (float)k * 1.9f + 0.45f, 2.15f, 2.3f, beam, 0);
        r_mbox(&m, (float)k * 1.9f - 0.33f, 1.55f, 2.24f, (float)k * 1.9f + 0.33f, 2.05f, 2.33f,
               col(232, 176, 84), RF_EMISSIVE);
    }
    /* chamine */
    c = m;
    m_tr(&c, 2.0f, 0, -1.0f);
    r_mtaper(&c, 2.6f, 5.4f, 0.36f, 0.36f, 0.3f, 0.3f, 0, stone, 0);
}

static void draw_rock(const Obj *o, int idx)
{
    static const float ry[4] = { -0.35f, 0.35f, 0.85f, 1.1f };
    static const float rr[4] = { 1.05f, 0.95f, 0.6f, 0.2f };
    V3 ring[4][7];
    M34 m;
    int k, i;
    Col base = colmix(col(116, 114, 110), col(128, 122, 108), hash2(idx, 3));
    float sq = 0.75f + 0.25f * hash2(idx, 11);   /* achatada num eixo */
    m_from(&m, v3(o->x, o->y, o->z), o->yaw);
    m_sc(&m, o->s);
    for (k = 0; k < 4; k++)
        for (i = 0; i < 7; i++) {
            float a = (float)i * 2.0f * PI_F / 7.0f;
            float r = rr[k] * (0.75f + 0.5f * hash2(idx * 7 + i, k));
            ring[k][i] = m_pt(&m, r * cosf(a), ry[k] * (0.8f + 0.4f * hash2(idx, k + 20)), r * sinf(a) * sq);
        }
    for (k = 0; k < 3; k++)
        for (i = 0; i < 7; i++) {
            int j = (i + 1) % 7;
            Col c = colscale(base, 0.94f + 0.12f * hash2(idx + i, k + 40));
            r_tri(ring[k][j], ring[k][i], ring[k + 1][i], c, 0);
            r_tri(ring[k][j], ring[k + 1][i], ring[k + 1][j], c, 0);
        }
    for (i = 0; i < 7; i++)
        r_tri(m_pt(&m, 0, ry[3] * 1.15f, 0), ring[3][(i + 1) % 7], ring[3][i], base, 0);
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
    case OB_WELL:
        r_box(v3(b.x, b.y - 0.2f, b.z), 0.95f, 0.95f, 1.0f, y, stone, 0);
        r_box(v3(b.x, b.y + 0.79f, b.z), 0.7f, 0.7f, 0.02f, y, col(30, 50, 70), RF_EMISSIVE);
        r_box(r_local(b, y, -0.85f, 0.8f, 0), 0.08f, 0.08f, 1.6f, y, col(90, 66, 42), 0);
        r_box(r_local(b, y, 0.85f, 0.8f, 0), 0.08f, 0.08f, 1.6f, y, col(90, 66, 42), 0);
        r_roof(v3(b.x, b.y + 2.4f, b.z), 1.2f, 1.1f, 0.8f, y, col(88, 62, 42));
        break;
    case OB_PILLAR:
        r_box(v3(b.x, b.y - 0.3f, b.z), 0.5f, 0.5f, 4.3f, y, stone, 0);
        r_box(v3(b.x, b.y + 1.4f, b.z), 0.54f, 0.54f, 0.25f, y, colscale(stone, 0.85f), 0);
        r_box(v3(b.x, b.y + 4.0f, b.z), 0.65f, 0.65f, 0.35f, y, colscale(stone, 0.92f), 0);
        break;
    case OB_PILLAR_BROKEN:
        r_box(v3(b.x, b.y - 0.3f, b.z), 0.5f, 0.5f, 1.8f, y + 0.2f, stone, 0);
        r_box(r_local(b, y, 1.3f, -0.1f, 0.6f), 0.45f, 0.9f, 0.5f, y + 0.9f, colscale(stone, 0.9f), 0);
        break;
    case OB_ARCH:
        r_box(r_local(b, y, -1.7f, -0.3f, 0), 0.5f, 0.5f, 4.4f, y, stone, 0);
        r_box(r_local(b, y, 1.7f, -0.3f, 0), 0.5f, 0.5f, 4.4f, y, stone, 0);
        r_box(r_local(b, y, 0, 4.1f, 0), 2.4f, 0.55f, 0.6f, y, colscale(stone, 0.95f), 2);
        break;
    case OB_ALTAR:
        r_box(v3(b.x, b.y - 0.2f, b.z), 1.3f, 0.8f, 1.1f, y, col(96, 96, 94), 0);
        r_box(v3(b.x, b.y + 0.9f, b.z), 1.55f, 1.0f, 0.22f, y, col(104, 104, 100), 0);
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
    case OB_FENCE:
        r_box(r_local(b, y, -2.0f, -0.2f, 0), 0.08f, 0.08f, 1.3f, y, col(100, 74, 48), 0);
        r_box(r_local(b, y, 2.0f, -0.2f, 0), 0.08f, 0.08f, 1.3f, y, col(100, 74, 48), 0);
        r_box(r_local(b, y, 0, 0.45f, 0), 2.0f, 0.05f, 0.1f, y, col(116, 86, 56), 2);
        r_box(r_local(b, y, 0, 0.85f, 0), 2.0f, 0.05f, 0.1f, y, col(116, 86, 56), 2);
        break;
    case OB_STUMP:
        r_box(v3(b.x, b.y - 0.2f, b.z), 0.35f, 0.35f, 0.6f, y, col(96, 70, 46), 0);
        break;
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
        if (o->type == OB_FIRE) continue;          /* fogo e animado */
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
            else r_cone(v3(o->x, o->y - 0.3f, o->z), 1.05f * o->s, 1.3f * o->s, 5, col(118, 116, 110), 0);
            r_capture_end(&o->lv, &o->lnv, &o->lt, &o->lnt);
            o->vu_far = r_captured_to_vu(o->lv, o->lnv, o->lt, o->lnt);
        }
    }
}

static float obj_bound(int type)
{
    switch (type) {
    case OB_HOUSE: return 5.5f;
    case OB_PINE: return 3.0f;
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
