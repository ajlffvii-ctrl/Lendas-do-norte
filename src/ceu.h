/* Nuvens e lua (parte de render.c). As nuvens ficam num plano la no alto, espalhadas num quadrado de 28 km que anda com o vento e da a volta:
   as de perto aparecem grandes, as de longe pequenas, baixas e desbotadas na neblina do horizonte. Cada uma e um cartao de pe, virado para a camera,
   com uma das nuvens da folha (tools/build_nuvens.py). Nada aqui grava a profundidade: as serras vem depois e ficam na frente */
#include "nuvem.h"

#define NV_CUMULOS 34
#define NV_FIAPOS  7
#define NV_N       (NV_CUMULOS + NV_FIAPOS)
#define NV_LADO    28.0f                 /* km */
#define NV_VENTO   0.013f                /* km/s */

/* na folha: x, y, largura e altura (texels); largura de verdade (km) */
static const struct { short x, y, w, h; float km; } nv_folha[6] = {
    { 0, 0, 256, 96, 3.5f }, { 0, 96, 128, 64, 1.75f }, { 128, 96, 128, 64, 1.9f }, { 0, 160, 96, 32, 1.05f }, { 96, 160, 128, 32, 11.0f }, { 224, 160, 32, 32, 0.0f }
};
typedef struct { float x, z, tam, alt, y, d, dx, dz, op; unsigned char f, vira; } Nuvem;
static Nuvem nv[NV_N];
static unsigned char nv_ordem[NV_N];
static struct { float x0, x1, y0, y1, u0, u1, v0, v1, op; } nv_tela[NV_N * 3];      /* o que esta na tela neste quadro (r_nuvem_em) */
static int nv_nt;

/* as nuvens da folha recebem o sol pela esquerda: a que esta do outro lado dele e desenhada espelhada */
static unsigned char nv_lado(float dx, float dz) { return (unsigned char)(dx * SOL_Z - dz * SOL_X > 0.0f); }

static float nv_dist2(const Nuvem *a, const Nuvem *b)      /* no quadrado que da a volta */
{
    float ax = fabsf(a->x - b->x), az = fabsf(a->z - b->z);
    if (ax > NV_LADO * 0.5f) ax = NV_LADO - ax;
    if (az > NV_LADO * 0.5f) az = NV_LADO - az;
    return ax * ax + az * az;
}

static void nv_monta(void)
{
    unsigned h = 90127u;
    int i, k;
#define NV_R() (h = h * 1103515245u + 12345u, (float)((h >> 8) & 0xFFFF) / 65536.0f)
    for (i = 0; i < NV_N; i++) {
        Nuvem *n = &nv[i];
        float r;
        for (k = 0; k < 12; k++) {       /* longe das outras: nenhuma pilha de nuvens iguais */
            int j;
            n->x = NV_R() * NV_LADO; n->z = NV_R() * NV_LADO;
            for (j = i < NV_CUMULOS ? 0 : NV_CUMULOS; j < i; j++) if (nv_dist2(&nv[j], n) < 3.1f * 3.1f) break;
            if (j == i) break;
        }
        r = NV_R();
        n->alt = 1.0f;
        if (i >= NV_CUMULOS) { n->f = 4; n->tam = 0.8f + 0.5f * r; n->y = 6.4f + 1.4f * NV_R(); }
        else {
            float melhor = -1.0f;
            for (k = 0; k < 4; k++) {    /* a nuvem da folha que esta mais longe de outra igual: nunca duas iguais lado a lado */
                float perto = 400.0f;
                int j;
                for (j = 0; j < i; j++) if (nv[j].f == k) perto = fminf(perto, nv_dist2(&nv[j], n));
                if (k == 3) perto *= 0.7f;
                if (perto > melhor) { melhor = perto; n->f = (unsigned char)k; }
            }
            n->tam = 0.78f + 0.46f * r; n->alt = 0.84f + 0.32f * NV_R(); n->y = 1.12f + 0.22f * NV_R();
        }
        n->vira = nv_lado(n->x - NV_LADO * 0.5f, n->z - NV_LADO * 0.5f);
        nv_ordem[i] = (unsigned char)i;
    }
#undef NV_R
}

/* paleta da folha com as cores da hora. So vai para a memoria de video quando muda */
static void nv_paleta(Col sol, Col baixo, Col ceu, float lua, int refaz)
{
    static short ant[10] = { -1 };
    short q[10];
    int i;
    q[0] = (short)sol.r; q[1] = (short)sol.g; q[2] = (short)sol.b; q[3] = (short)baixo.r; q[4] = (short)baixo.g; q[5] = (short)baixo.b;
    q[6] = (short)ceu.r; q[7] = (short)ceu.g; q[8] = (short)ceu.b; q[9] = (short)(lua * 32.0f);
    if (!refaz && !memcmp(q, ant, sizeof q)) return;
    memcpy(ant, q, sizeof q);
    for (i = 0; i < 256; i++) {
        const unsigned char *t = nuvem_tab[i];
        float a = (float)t[1] / 255.0f, b = (float)t[2] / 255.0f, c = (float)t[3] / 255.0f;
        if (i >= NUVEM_LUA) nuvem_pal[i] = (unsigned)cb(250.0f * a) | (unsigned)cb(248.0f * a) << 8 | (unsigned)cb(236.0f * a) << 16 | (unsigned)((float)t[0] * lua) << 24;
        else nuvem_pal[i] = (unsigned)cb(sol.r * a + baixo.r * b + ceu.r * c) | (unsigned)cb(sol.g * a + baixo.g * b + ceu.g * c) << 8 |
                            (unsigned)cb(sol.b * a + baixo.b * b + ceu.b * c) << 16 | (unsigned)t[0] << 24;
    }
    plat_ceu_paleta(nuvem_pal);
}

/* um cartao de pe: meio da base em (x, y, z) a partir da camera, largura e altura; em colunas, para o que passa do lado da camera sair inteiro.
   haze: quanto some na neblina; deita: o cartao se inclina para ficar de frente (a lua) */
static void nv_cartao(float x, float y, float z, float larg, float alto, int f, int vira, float op, float haze, int deita)
{
    float d = sqrtf(x * x + z * z), rx = -z / d, rz = x / d, u0 = ((float)nv_folha[f].x + 0.75f) / 256.0f, u1 = ((float)(nv_folha[f].x + nv_folha[f].w) - 0.75f) / 256.0f;
    float v0 = ((float)nv_folha[f].y + 0.75f) / 256.0f, v1 = ((float)(nv_folha[f].y + nv_folha[f].h) - 0.75f) / 256.0f;
    int nc = larg / d > 0.42f ? 3 : larg / d > 0.2f ? 2 : 1, i, j;
    CeuV v[8];
    float vz[4], el = deita ? atan2f(y + alto * 0.5f, d) : 0.0f, ax = -sinf(el) * x / d * alto, ay = cosf(el) * alto, az = -sinf(el) * z / d * alto;
    if (op < 0.02f) return;
    for (i = 0; i <= nc; i++) {
        float t = (float)i / (float)nc, s = (t - 0.5f) * larg;
        V3 b = v3(x + rx * s, y, z + rz * s);
        for (j = 0; j < 2; j++) {
            V3 p = j ? b : v3(b.x + ax, b.y + ay, b.z + az);
            float pz = v3dot(p, cam_f);
            CeuV *o = &v[i * 2 + j];
            if (!j) vz[i] = pz;
            else if (pz < vz[i]) vz[i] = pz;
            if (pz < 0.02f) pz = 0.02f;
            o->q = 0.02f / pz;
            o->x = CX + v3dot(p, cam_r) / pz * FX; o->y = CY - v3dot(p, cam_u) / pz * FY;
            o->u = vira ? u1 + (u0 - u1) * t : u0 + (u1 - u0) * t; o->v = j ? v1 : v0;
            o->a = (unsigned char)(128.0f * op); o->f = (unsigned char)(255.0f * (1.0f - haze));
        }
    }
    for (i = 0; i < nc; i++) {
        const CeuV *q = v + i * 2;
        float x0 = fminf(q[0].x, q[1].x), x1 = fmaxf(q[2].x, q[3].x), y0 = fminf(q[0].y, q[2].y), y1 = fmaxf(q[1].y, q[3].y);
        /* fora da tela, atras da camera ou passando da banda de guarda do GS */
        if (vz[i] < d * 0.12f || vz[i + 1] < d * 0.12f || x1 < 0.0f || x0 > (float)plat_width() || y1 < 0.0f || y0 > (float)plat_height()) continue;
        if (x0 < -1600.0f || x1 > 2200.0f || y0 < -1700.0f || y1 > 2200.0f) continue;
        plat_ceu_tira(q, 4);
        if (nv_nt < (int)(sizeof nv_tela / sizeof nv_tela[0])) {
            nv_tela[nv_nt].x0 = x0; nv_tela[nv_nt].x1 = x1; nv_tela[nv_nt].y0 = y0; nv_tela[nv_nt].y1 = y1; nv_tela[nv_nt].op = op;
            nv_tela[nv_nt].u0 = q[0].u; nv_tela[nv_nt].u1 = q[2].u; nv_tela[nv_nt].v0 = v0; nv_tela[nv_nt++].v1 = v1;
        }
    }
}

/* t: relogio; sol, baixo, ceu: as tres luzes das nuvens; fechado: 0 poucas nuvens, 1 muitas; lua: quanto ela aparece (0 a 1), ang: onde ela esta
   (0 nasce, 1 se poe) */
void r_clouds(float t, Col sol, Col baixo, Col ceu, float fechado, float lua, float ang)
{
    static int pronto;
    float ox = t * NV_VENTO - cam_pos.x * 0.001f, oz = t * NV_VENTO * 0.45f - cam_pos.z * 0.001f;
    int i, j;
    if (!pronto) { nv_monta(); pronto = 1; }
    nv_nt = 0;
    nv_paleta(sol, baixo, ceu, lua, plat_ceu_folha(nuvem_idx, NUVEM_ALTURA));
    if (lua > 0.02f) {                   /* a lua passa por tras das nuvens */
        float a = 3.1415927f * ang, e = 0.12f + 0.62f * sinf(a), h = -1.15f + 2.3f * ang, r = 40.0f * cosf(e), m = 40.0f * 0.092f;
        nv_cartao(sinf(h) * r, sinf(e) * 40.0f - m * 0.5f, -cosf(h) * r, m, m, 5, 0, 1.0f, 0.0f, 1);
    }
    for (i = 0; i < NV_N; i++) {
        Nuvem *n = &nv[i];
        float x = n->x + ox * (i < NV_CUMULOS ? 1.0f : 0.6f), z = n->z + oz * (i < NV_CUMULOS ? 1.0f : 0.6f);
        x -= floorf(x / NV_LADO) * NV_LADO; z -= floorf(z / NV_LADO) * NV_LADO;
        n->dx = x - NV_LADO * 0.5f; n->dz = z - NV_LADO * 0.5f; n->d = sqrtf(n->dx * n->dx + n->dz * n->dz);
        n->op = smooth(NV_LADO * 0.5f, NV_LADO * 0.40f, n->d);
        if (i < NV_CUMULOS) n->op *= smooth(1.5f, 2.3f, n->d) * smooth(-0.12f, 0.12f, 0.46f + 0.66f * fechado - (float)(i * 7 % NV_CUMULOS) / (float)NV_CUMULOS);
        else n->op *= 0.85f * smooth(3.0f, 6.0f, n->d);
    }
    for (i = 1; i < NV_N; i++) {         /* de longe para perto; a ordem quase nao muda de um quadro para o outro */
        unsigned char k = nv_ordem[i];
        for (j = i; j > 0 && nv[nv_ordem[j - 1]].d + (nv_ordem[j - 1] >= NV_CUMULOS ? 40.0f : 0.0f) < nv[k].d + (k >= NV_CUMULOS ? 40.0f : 0.0f); j--) nv_ordem[j] = nv_ordem[j - 1];
        nv_ordem[j] = k;
    }
    for (i = 0; i < NV_N; i++) {
        Nuvem *n = &nv[nv_ordem[i]];
        float w = nv_folha[n->f].km * n->tam, h = w * n->alt * (float)nv_folha[n->f].h / (float)nv_folha[n->f].w, y = n->y, hz;
        if (n->op < 0.02f || n->dx * cam_f.x + n->dz * cam_f.z < -w) { n->vira = nv_lado(n->dx, n->dz); continue; }      /* so vira quando ninguem ve */
        if (n->f == 4) hz = 0.10f + 0.25f * smooth(6.0f, 13.0f, n->d);
        else {
            y *= 1.0f - 0.55f * smooth(5.0f, 13.0f, n->d);              /* as de longe descem para o horizonte, como num ceu que vai ate la */
            hz = 0.62f * smooth(2.5f, 13.5f, n->d);
        }
        nv_cartao(n->dx, y, n->dz, w, h, n->f, n->vira, n->op, hz, 0);
    }
}

/* quanto de nuvem ha na frente de um ponto do ceu na tela (0 a 1): as estrelas somem atras delas */
float r_nuvem_em(float sx, float sy)
{
    float livre = 1.0f;
    int i;
    for (i = 0; i < nv_nt; i++) {
        float k, m;
        int u, v;
        if (sx < nv_tela[i].x0 || sx >= nv_tela[i].x1 || sy < nv_tela[i].y0 || sy >= nv_tela[i].y1) continue;
        k = (sx - nv_tela[i].x0) / (nv_tela[i].x1 - nv_tela[i].x0); m = (sy - nv_tela[i].y0) / (nv_tela[i].y1 - nv_tela[i].y0);
        u = (int)((nv_tela[i].u0 + (nv_tela[i].u1 - nv_tela[i].u0) * k) * 256.0f); v = (int)((nv_tela[i].v0 + (nv_tela[i].v1 - nv_tela[i].v0) * m) * 256.0f);
        if (u < 0 || u > 255 || v < 0 || v >= NUVEM_ALTURA) continue;
        livre *= 1.0f - (float)nuvem_tab[nuvem_idx[v * 256 + u]][0] / 128.0f * nv_tela[i].op;
    }
    return 1.0f - livre;
}

/* reflexo na agua: as duas nuvens do meio da folha, dez na volta, entre 7 e 28 graus acima do horizonte. Devolve a opacidade */
float r_ceu_uv(float az, float el, float t, float *u, float *v)
{
    *u = az * 0.7957747f + t * 0.0012f;
    *v = (159.0f - 62.0f * clampf((el - 0.12f) / 0.37f, 0.0f, 1.0f)) * (1.0f / 256.0f);
    return smooth(0.05f, 0.18f, el);
}
