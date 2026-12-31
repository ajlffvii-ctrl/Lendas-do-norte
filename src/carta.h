/* Lendas do Norte - mapa em tela cheia (SELECT, ou pelo menu de pausa). Parte de telas.h.
   O mundo aparece em relevo: quatro malhas da VU1 com a altura e a imagem de carta_data.c (tools/build_carta.py), montadas ao abrir e
   soltas ao fechar. Por cima ficam as nuvens, os lugares, as missoes, o heroi e a marca do jogador. X num lugar ja visitado viaja para la */
#include "carta_data.h"

/* pedaco do mundo que esta no desenho */
#define CARTA_X0 64.0f
#define CARTA_Z0 (-64.0f)
#define CARTA_L  1024.0f

enum { LG_VILA, LG_CASTELO, LG_FAZENDA, LG_CEMITERIO, LG_CABANA, LG_ACAMPAMENTO, LG_VISTA, LG_CAIS, LG_LAGO };
typedef struct {
    const char *nome, *sobre;
    float x, z;
    unsigned char tipo, longe, cima;     /* longe: o nome aparece com o mapa todo afastado; cima: o nome fica em cima do desenho */
    float raio, cx, cz;                  /* de que distancia ele e descoberto; onde a viagem rapida chega */
} Lugar;
/* a ordem vale para os jogos salvos (lugar_visto, lugar_ido): lugar novo entra no fim */
static const Lugar lugares[] = {
    { "PEDRAFRIA", "Vila com taverna, forja e o quadro de avisos", 488, 518, LG_VILA, 1, 0, 32, 487.9f, 500.5f },
    { "FREIXAL", "Vila de lenhadores no pé da serra", 200, 200, LG_VILA, 1, 0, 32, 218.2f, 201.1f },
    { "VENTOALTO", "Vila do moinho, no alto dos campos", 800, 300, LG_VILA, 1, 0, 32, 780.5f, 303 },
    { "BRUMAFUNDA", "Vila de pescadores, perto do mar", 300, 800, LG_VILA, 1, 0, 32, 301.9f, 779.5f },
    { "CEMITÉRIO DE VALDRUN", "Os mortos se levantam quando a noite cai", 538, 482, LG_CEMITERIO, 0, 0, 30, 521.2f, 493 },
    { "CASTELO DE VALDRUN", "Muralhas antigas em cima do morro", 632, 318, LG_CASTELO, 1, 1, 62, 677, 323.2f },
    { "FAZENDA DOS TRIGAIS", "Celeiros e trigo no caminho de Ventoalto", 651, 389, LG_FAZENDA, 0, 0, 34, 653.9f, 411.7f },
    { "CABANA DA SERRA", "Um abrigo na trilha de pedra", 373.5f, 90.5f, LG_CABANA, 0, 0, 24, 362.6f, 82.8f },
    { "CAMPO DE FLORES", "O fim da trilha, de frente para as montanhas", 446, 20, LG_VISTA, 0, 0, 46, 430.8f, 45.1f },
    { "TRAPICHE", "Barcos e redes na praia de Brumafunda", 301, 872, LG_CAIS, 0, 0, 24, 305.1f, 854.3f },
    { "PLATÔS DO LESTE", "Mesas de pedra por cima da mata", 958, 366, LG_VISTA, 0, 0, 92, 896, 312 },
};
#define N_LUGARES ((int)(sizeof lugares / sizeof lugares[0]))

static float carta_cx, carta_cz, carta_zoom = 1.6f, carta_zoom_v = 1.6f;      /* meio da tela no mundo; pontos de tela por metro */
static int carta_sel = -1, carta_volta;                  /* lugar debaixo da mira; para onde volta */
static int carta_fase;                                   /* 0 olhando, 1 "viajar para la?", 2 escurecendo para partir */
static float carta_ft, carta_aviso_t;                    /* tempo da fase; aviso no painel */
static const char *carta_aviso;
static int carta_vu[4] = { -1, -1, -1, -1 };             /* o relevo */
static int carta_sem_vu;                                 /* a VU1 estava desligada nas opcoes: volta a ficar ao fechar */

/* ---------- relevo ---------- */
#define CARTA_F 1100.0f
#define CARTA_SEN 0.8290376f                             /* camera do relevo: 56 graus para baixo */
#define CARTA_COS 0.5591929f
#define CARTA_ALTO 1.5f                                  /* o relevo e um pouco mais alto do que o mundo */
#define CARTA_NIVEL 6.0f                                 /* altura do chao de Pedrafria: o zero do desenho */
static const Col carta_nevoa = { 168, 182, 196 };

static float carta_h(int i, int j) { return ((float)carta_alt[j * (CARTA_G + 1) + i] * (1.0f / 64.0f) - CARTA_NIVEL) * CARTA_ALTO; }

/* altura do desenho neste ponto do mundo */
static float carta_altura(float x, float z)
{
    float u = clampf((x - CARTA_X0) * ((float)CARTA_G / CARTA_L), 0.0f, (float)CARTA_G - 0.001f), v = clampf((z - CARTA_Z0) * ((float)CARTA_G / CARTA_L), 0.0f, (float)CARTA_G - 0.001f);
    int i = (int)u, j = (int)v;
    u -= (float)i; v -= (float)j;
    return lerpf(lerpf(carta_h(i, j), carta_h(i + 1, j), u), lerpf(carta_h(i, j + 1), carta_h(i + 1, j + 1), u), v);
}

/* ponto no espaco do desenho -> tela de 1280 x 896 e distancia. Devolve 0 se ficou atras da camera */
static int carta_projeta(float x, float y, float z, float *sx, float *sy, float *prof)
{
    float d = CARTA_F / carta_zoom_v, dx = x - carta_cx, dy = y - d * CARTA_SEN, dz = z - carta_cz - d * CARTA_COS;
    float zc = -dy * CARTA_SEN - dz * CARTA_COS, yc = dy * CARTA_COS - dz * CARTA_SEN;
    if (zc < 30.0f) return 0;
    *sx = 640.0f + dx * CARTA_F / zc; *sy = 448.0f - yc * CARTA_F / zc;
    if (prof) *prof = zc;
    return 1;
}
static int carta_ponto(float x, float z, float *sx, float *sy) { return carta_projeta(x, carta_altura(x, z), z, sx, sy, 0); }
static int carta_marca(float x, float z, float *sx, float *sy) { return carta_ponto(x, z, sx, sy) && *sy > 150.0f && *sy < 806.0f; }      /* fora do titulo e dos botoes */

/* onde a camera olha para este ponto ficar no meio da tela: o que esta no alto aparece mais acima */
static float carta_alvo_z(float x, float z) { return z - carta_altura(x, z) * CARTA_COS / CARTA_SEN; }

/* monta as malhas que faltam: 4 x 1024 quadrados, uns 80 KB cada uma. O pedaco n usa a imagem carta_tex[n] */
static void carta_monta(void)
{
    const int M = CARTA_G / 2;
    const float p = CARTA_L / (float)CARTA_G, t0 = 0.5f / 256.0f, dt = 255.0f / 256.0f / (float)(CARTA_G / 2);
    int n, i, j, k, tipo = vu1_tex_static(TX_CARTA);
    if (!tipo) return;
    for (n = 0; n < 4; n++) {
        int i0 = (n & 1) * M, j0 = (n >> 1) * M;
        if (carta_vu[n] >= 0 || !vu1_mesh_begin2(M * M * 2)) continue;
        vu1_mesh_compact(CARTA_X0 + ((float)i0 + (float)M * 0.5f) * p, 60.0f, CARTA_Z0 + ((float)j0 + (float)M * 0.5f) * p, 0.01f);
        for (i = 0; i < M * M; i++) vu1_mesh_quad(tipo);
        if (!vu1_mesh_layout()) continue;
        for (j = 0; j < M; j++)
            for (i = 0; i < M; i++)
                for (k = 0; k < 4; k++) {
                    int a = i + (k >> 1), b = j + (k == 1 || k == 2);      /* em volta, de face para cima */
                    vu1_mesh_vertex_tex(CARTA_X0 + (float)(i0 + a) * p, carta_h(i0 + a, j0 + b), CARTA_Z0 + (float)(j0 + b) * p, 128.0f, 128.0f, 128.0f,
                                        t0 + (float)a * dt, t0 + (float)b * dt, TX_CARTA);
                }
        carta_vu[n] = vu1_mesh_end();
    }
}

/* a camera do mapa: olha para (carta_cx, carta_cz) de cima, um pouco inclinada, com o norte no alto */
static Camera carta_camera(void)
{
    Camera c;
    float d = CARTA_F / carta_zoom_v;
    memset(&c, 0, sizeof c);
    c.pos = v3(carta_cx, d * CARTA_SEN, carta_cz + d * CARTA_COS);
    c.yaw = PI_F; c.pitch = 0.97738438f;
    return c;
}

/* nuvens em volta do mapa e uns farrapos por cima dele, andando devagar. A folha cobre a tela inteira em qualquer zoom: o pedaco que passa
   por tras da camera, ou longe demais do lado, e cortado na divisa em vez de sumir inteiro */
typedef struct { float x, y, z, u, v, a; } Nuvem;        /* no espaco da camera do mapa */
static float nuvem_plano(const Nuvem *n, int p)
{
    switch (p) { case 0: return n->z - 40.0f; case 1: return 3.0f * n->z - n->x; case 2: return 3.0f * n->z + n->x; case 3: return 3.0f * n->z - n->y; default: return 3.0f * n->z + n->y; }
}
static void nuvem_sv(const Nuvem *n, SV *s, float W, float H)
{
    float iz = 1.0f / n->z;
    s->x = (640.0f + n->x * CARTA_F * iz) * W / 1280.0f; s->y = (448.0f - n->y * CARTA_F * iz) * H / 896.0f; s->q = R_NEAR * iz;
    s->u = n->u; s->v = n->v; s->f = 255; s->r = (unsigned char)n->a; s->g = 150; s->b = 152;
}
static void carta_nuvens(float W, float H)
{
    enum { NX = 16, NZ = 11 };
    static Nuvem g[NZ + 1][NX + 1];
    static SV s[NZ + 1][NX + 1];
    static unsigned char fora[NZ + 1][NX + 1];
    const float passo = 112.0f, y = 96.0f, d = CARTA_F / carta_zoom_v;
    float an = tela_t * 0.0035f, bx = (floorf(carta_cx / passo) - 7.5f) * passo, bz = (floorf(carta_cz / passo) - 6.0f) * passo;
    float ralo = clampf(1.3f - 0.2f * carta_zoom_v, 0.4f, 1.0f);      /* de perto elas ficam mais finas */
    int i, j, k, p;
    for (j = 0; j <= NZ; j++)
        for (i = 0; i <= NX; i++) {
            float x = bx + passo * (float)i, z = bz + passo * (float)j, b, dy = y - d * CARTA_SEN, dz = z - carta_cz - d * CARTA_COS;
            Nuvem *n = &g[j][i];
            b = fminf(fminf(x - CARTA_X0, CARTA_X0 + CARTA_L - x), fminf(z - CARTA_Z0, CARTA_Z0 + CARTA_L - z));      /* para dentro da beirada */
            b = clampf(1.0f - (b + 40.0f) / 190.0f, 0.0f, 1.0f);
            n->x = x - carta_cx; n->y = dy * CARTA_COS - dz * CARTA_SEN; n->z = -dy * CARTA_SEN - dz * CARTA_COS;
            n->u = x / 600.0f + an; n->v = z / 300.0f + an * 0.8f; n->a = (10.0f + 104.0f * b) * ralo;
            for (p = k = 0; p < 5; p++) if (nuvem_plano(n, p) < 0.0f) k |= 1 << p;
            fora[j][i] = (unsigned char)k;
            if (!k) nuvem_sv(n, &s[j][i], W, H);
        }
    if (plat_ceu_folha(nuvem_mar_idx, 128)) plat_ceu_paleta(nuvem_mar_pal);
    for (j = 0; j < NZ; j++)
        for (i = 0; i < NX; i++) {
            int f0 = fora[j][i], f1 = fora[j][i + 1], f2 = fora[j + 1][i + 1], f3 = fora[j + 1][i];
            if (f0 & f1 & f2 & f3) continue;
            if (!(f0 | f1 | f2 | f3)) {
                const SV *q[4];
                float lo, hi, te, ba;
                q[0] = &s[j][i]; q[1] = &s[j][i + 1]; q[2] = &s[j + 1][i + 1]; q[3] = &s[j + 1][i];
                lo = hi = q[0]->x; te = ba = q[0]->y;
                for (k = 1; k < 4; k++) { lo = fminf(lo, q[k]->x); hi = fmaxf(hi, q[k]->x); te = fminf(te, q[k]->y); ba = fmaxf(ba, q[k]->y); }
                if (hi < 0.0f || lo > W || ba < 0.0f || te > H) continue;
                plat_refl_tri(q[0], q[1], q[2], TX_CLOUDS); plat_refl_tri(q[0], q[2], q[3], TX_CLOUDS);
            } else {
                Nuvem A[12], B[12], *de = A, *pa = B, *t;
                SV c[12];
                int n = 4;
                A[0] = g[j][i]; A[1] = g[j][i + 1]; A[2] = g[j + 1][i + 1]; A[3] = g[j + 1][i];
                for (p = 0; p < 5 && n >= 3; p++) {
                    int m = 0;
                    if (!((f0 | f1 | f2 | f3) >> p & 1)) continue;
                    for (k = 0; k < n; k++) {
                        const Nuvem *a = &de[k], *b = &de[(k + 1) % n];
                        float da = nuvem_plano(a, p), db = nuvem_plano(b, p);
                        if (da >= 0.0f) pa[m++] = *a;
                        if ((da >= 0.0f) != (db >= 0.0f)) {
                            float w = da / (da - db);
                            Nuvem *o = &pa[m++];
                            o->x = lerpf(a->x, b->x, w); o->y = lerpf(a->y, b->y, w); o->z = lerpf(a->z, b->z, w);
                            o->u = lerpf(a->u, b->u, w); o->v = lerpf(a->v, b->v, w); o->a = lerpf(a->a, b->a, w);
                        }
                    }
                    n = m; t = de; de = pa; pa = t;
                }
                if (n < 3) continue;
                for (k = 0; k < n; k++) nuvem_sv(&de[k], &c[k], W, H);
                for (k = 1; k + 1 < n; k++) plat_refl_tri(&c[0], &c[k], &c[k + 1], TX_CLOUDS);
            }
        }
}

/* depois de r_begin com essa camera: os quatro pedacos e as nuvens */
static void carta_relevo(void)
{
    float W = (float)plat_width(), H = (float)plat_height(), d = CARTA_F / carta_zoom_v;
    int n;
    r_lente(CARTA_F * W / 1280.0f, CARTA_F * H / 896.0f, -0.444f, 0.423f / d);       /* o fundo do mapa some um pouco na nevoa */
    for (n = 0; n < 4; n++)
        if (carta_vu[n] >= 0) { plat_carta_tex(&carta_tex[n]); vu1_draw_static(carta_vu[n]); }
    carta_nuvens(W, H);
}

/* ---------- abrir, fechar e viajar ---------- */
static void carta_abre(void)
{
    int i;
    carta_volta = state;
    state = ST_MAPA; tela_t = 0.0f;
    carta_cx = clampf(pl.x, CARTA_X0, CARTA_X0 + CARTA_L); carta_cz = carta_alvo_z(carta_cx, clampf(pl.z, CARTA_Z0, CARTA_Z0 + CARTA_L));
    carta_zoom_v = carta_zoom * 0.82f;                   /* chega um pouco mais perto ao abrir */
    carta_sel = -1; carta_fase = 0; carta_aviso_t = 0.0f;
    if (!vu1_active() && vu1_ready()) { vu1_set_enabled(1); carta_sem_vu = 1; }
    if (plat_free_mb() > 0.0f && plat_free_mb() < 1.4f) {      /* memoria curta: as malhas de perto dos moradores saem (voltam sozinhas depois) */
        if (skin_variant_level(npc_var) == 2) skin_variant_stream(npc_var, 1);
        for (i = 0; i < n_vil; i++) {
            if (skin_variant_level(vil[i].variant) == 2) skin_variant_stream(vil[i].variant, 1);
            if (vil[i].guard && skin_variant_level(vil[i].variant_armed) == 2) skin_variant_stream(vil[i].variant_armed, 1);
        }
        for (i = 0; i < 3; i++) if (skin_variant_level(bandit_var[i]) == 2) skin_variant_stream(bandit_var[i], 1);
    }
    carta_monta();
}

static void carta_fecha(int destino)
{
    int n;
    for (n = 0; n < 4; n++) { if (carta_vu[n] >= 0) vu1_mesh_free(carta_vu[n]); carta_vu[n] = -1; }
    if (carta_sem_vu) { vu1_set_enabled(0); carta_sem_vu = 0; }
    state = destino; tela_t = 0.0f;
}

static int lugar_aparece(int i) { return (lugar_visto >> i) & 1; }

/* chegou perto de um lugar: ele entra no mapa e a viagem rapida para la fica valendo. Na marca do jogador, ela sai */
static void lugares_descobre(void)
{
    int i;
    if (destino_on && dist2d(pl.x, pl.z, destino_x, destino_z) < 6.0f) { destino_on = 0; msg_push("Você chegou ao ponto marcado"); }
    for (i = 0; i < N_LUGARES; i++) {
        const Lugar *l = &lugares[i];
        unsigned b = 1u << i;
        if ((lugar_ido & b) || dist2d(pl.x, pl.z, l->x, l->z) > l->raio) continue;
        if (!(lugar_visto & b)) { notice_show(l->nome); msg_push("Novo lugar no mapa"); }
        lugar_visto |= b; lugar_ido |= b;
    }
}

/* o que impede a viagem agora, ou 0 */
static const char *viagem_nao(void)
{
    int i;
    for (i = 0; i < n_en; i++)
        if (en[i].alive && en[i].aggro && !en[i].foe && dist2d(pl.x, pl.z, en[i].x, en[i].z) < 45.0f) return "Não dá para viajar com inimigos por perto";
    return 0;
}
static float viagem_horas(int i) { return dist2d(pl.x, pl.z, lugares[i].cx, lugares[i].cz) / 5.0f * 0.01f / 6.2831853f * 24.0f; }

static float viagem_t;
static int viagem_l;
static void viaja(int i)
{
    const Lugar *l = &lugares[i];
    float x = l->cx, z = l->cz;
    int k;
    gtime += dist2d(pl.x, pl.z, x, z) / 5.0f;            /* o tempo de ir a pe */
    chao_perto(&x, &z);
    heroi_para();
    pl.x = x; pl.z = z; pl.y = world_height(x, z);
    pl.yaw = cam_yaw = atan2f(l->x - x, l->z - z); cam_pitch = 0.16f;
    for (k = 0; k < n_en; k++) { en[k].aggro = 0; if (en[k].alive && !en[k].boss) en[k].hp = en[k].maxhp; }
    cur_place = world_place_at(x, z);
    viagem_l = i; viagem_t = 0.0f;
    carta_fecha(ST_VIAGEM);
}

/* a tela escura da chegada: o lugar novo e montado atras dela */
#define VIAGEM_ESCURO 1.1f
static void update_viagem(float dt)
{
    viagem_t += dt;
    villagers_update(dt);
    if (viagem_t < VIAGEM_ESCURO + 0.55f) return;
    state = ST_PLAY;
    notice_show(lugares[viagem_l].nome);
}
static void draw_viagem(void)
{
    float k = 1.0f - suave((viagem_t - VIAGEM_ESCURO) / 0.5f), t = suave(viagem_t / 0.2f) * k;
    Cor e = cor(9, 12, 18, (int)(255.0f * k));
    int h, m;
    char b[32];
    ui_grad(0, 0, 1280, 896, e, e, e, e);
    clock_hm(&h, &m); sprintf(b, "%02d:%02d", h, m);
    emblema(640, 372, 50, cor_a(UC_TINTA, t));
    ui_texto(640, 474, 40, lugares[viagem_l].nome, cor_a(UC_OURO, t), 1, 0.16f);
    ui_fio(440, 510, 400, cor_a(UC_TINTA, 0.6f * t), 0.4f, 0.6f);
    ui_texto(640, 546, 28, b, cor_a(UC_TINTA, t), 1, 0.1f);
}

static void update_carta(const Input *in, unsigned pressed, float dt)
{
    float mx = in->lx, mz = in->ly, v, bd = 52.0f, sx, sy;
    int i;
    if (carta_aviso_t > 0.0f) carta_aviso_t -= dt;
    if (carta_fase == 2) { carta_ft += dt; if (carta_ft > 0.38f) viaja(carta_sel); return; }
    if (carta_fase == 1) {
        if (pressed & BTN_CROSS) {
            const char *nao = viagem_nao();
            carta_fase = nao ? 0 : 2; carta_ft = 0.0f;
            if (nao) { carta_aviso = nao; carta_aviso_t = 3.0f; }
        } else if (pressed & (BTN_CIRCLE | BTN_SELECT | BTN_START)) carta_fase = 0;
        return;
    }
    if (in->buttons & BTN_LEFT) mx = -1.0f;
    if (in->buttons & BTN_RIGHT) mx = 1.0f;
    if (in->buttons & BTN_UP) mz = -1.0f;
    if (in->buttons & BTN_DOWN) mz = 1.0f;
    if (fabsf(mx) < 0.2f) mx = 0.0f;
    if (fabsf(mz) < 0.2f) mz = 0.0f;
    v = 620.0f / carta_zoom_v * dt;
    if (carta_sel >= 0) v *= 0.62f;                      /* mais devagar em cima de um lugar: facil de parar nele */
    carta_cx += mx * v; carta_cz += mz * v;
    if (in->buttons & (BTN_R2 | BTN_R1)) carta_zoom *= 1.0f + 1.3f * dt;
    if (in->buttons & (BTN_L2 | BTN_L1)) carta_zoom /= 1.0f + 1.3f * dt;
    if (fabsf(in->ry) > 0.2f) carta_zoom *= 1.0f - in->ry * 1.3f * dt;
    carta_zoom = clampf(carta_zoom, 1.25f, 4.5f);
    carta_zoom_v += (carta_zoom - carta_zoom_v) * clampf(9.0f * dt, 0.0f, 1.0f);
    carta_cx = clampf(carta_cx, CARTA_X0 + 80.0f, CARTA_X0 + CARTA_L - 80.0f);
    carta_cz = clampf(carta_cz, CARTA_Z0 + 40.0f, CARTA_Z0 + CARTA_L - 70.0f);
    carta_sel = -1;
    for (i = 0; i < N_LUGARES; i++) {
        float d;
        if (!lugar_aparece(i) || !carta_ponto(lugares[i].x, lugares[i].z, &sx, &sy)) continue;
        d = sqrtf((sx - 640.0f) * (sx - 640.0f) + (sy - 448.0f) * (sy - 448.0f));
        if (d < bd) { bd = d; carta_sel = i; }
    }
    if (carta_sel >= 0 && mx == 0.0f && mz == 0.0f) {    /* solto perto de um lugar: a mira encaixa nele */
        carta_cx += (lugares[carta_sel].x - carta_cx) * clampf(7.0f * dt, 0.0f, 1.0f);
        carta_cz += (carta_alvo_z(lugares[carta_sel].x, lugares[carta_sel].z) - carta_cz) * clampf(7.0f * dt, 0.0f, 1.0f);
    }
#ifdef HOST_BUILD
    if (getenv("LUGARES")) lugar_visto = lugar_ido = ~0u;
    if (getenv("CARTAVER")) { sscanf(getenv("CARTAVER"), "%f,%f,%f", &carta_cx, &carta_cz, &carta_zoom); carta_zoom_v = carta_zoom; }      /* previa: meio e aproximacao */
#endif
    if (pressed & BTN_SQUARE) { carta_cx = pl.x; carta_cz = carta_alvo_z(pl.x, pl.z); }
    if ((pressed & BTN_CROSS) && carta_sel >= 0 && (lugar_ido >> carta_sel & 1) && dist2d(pl.x, pl.z, lugares[carta_sel].cx, lugares[carta_sel].cz) > 40.0f) { carta_fase = 1; carta_aviso_t = 0.0f; return; }
    if (pressed & (BTN_CROSS | BTN_TRIANGLE)) {          /* marca (ou tira) o destino; no meio da mira o chao pode estar mais alto do que o zero */
        float x = carta_cx, z = carta_cz;
        if (carta_sel >= 0) { x = lugares[carta_sel].x; z = lugares[carta_sel].z; }
        else for (i = 0; i < 6; i++) z = carta_cz + carta_altura(x, z) * CARTA_COS / CARTA_SEN;
        if (destino_on && dist2d(x, z, destino_x, destino_z) < 14.0f) destino_on = 0;
        else { destino_on = 1; destino_x = x; destino_z = z; }
    }
    if (pressed & (BTN_SELECT | BTN_CIRCLE | BTN_START)) carta_fecha((pressed & BTN_CIRCLE) ? carta_volta : ST_PLAY);
}

/* ---------- desenho ---------- */
static void poli4(float x, float y, const float (*p)[2], int n, float e, Cor c)
{
    float q[8][2];
    int i;
    for (i = 0; i < n; i++) { q[i][0] = x + p[i][0] * e; q[i][1] = y + p[i][1] * e; }
    ui_poli((const float (*)[2])q, n, c);
}

static void circulo(float x, float y, float r, Cor c)
{
    float p[12][2];
    int i;
    for (i = 0; i < 12; i++) { p[i][0] = x + sinf((float)i * 0.5235988f) * r; p[i][1] = y - cosf((float)i * 0.5235988f) * r; }
    ui_poli((const float (*)[2])p, 12, c);
}

/* desenho de cada tipo de lugar, em volta de (x, y); e = tamanho (1 = 40 pontos) */
static void lugar_icone(int tipo, float x, float y, float e, Cor c)
{
    static const float tel1[3][2] = { { -15, -1 }, { -5, -12 }, { 5, -1 } }, par1[4][2] = { { -12, 1 }, { 2, 1 }, { 2, 12 }, { -12, 12 } };
    static const float tel2[3][2] = { { 0, 2 }, { 8, -7 }, { 16, 2 } }, par2[4][2] = { { 4, 4 }, { 13, 4 }, { 13, 12 }, { 4, 12 } };
    static const float tor[4][2] = { { -10, -8 }, { -3, -8 }, { -3, 12 }, { -10, 12 } }, toR[4][2] = { { 3, -8 }, { 10, -8 }, { 10, 12 }, { 3, 12 } };
    static const float mur[4][2] = { { -3, 0 }, { 3, 0 }, { 3, 12 }, { -3, 12 } };
    static const float cel[5][2] = { { -12, 0 }, { -8, -9 }, { 0, -13 }, { 8, -9 }, { 12, 0 } }, ce2[4][2] = { { -11, 2 }, { 11, 2 }, { 11, 12 }, { -11, 12 } };
    static const float cab[3][2] = { { -14, 1 }, { 0, -12 }, { 14, 1 } }, ca2[4][2] = { { -9, 3 }, { 9, 3 }, { 9, 12 }, { -9, 12 } };
    static const float mon[3][2] = { { -15, 11 }, { -4, -11 }, { 7, 11 } }, mo2[3][2] = { { 3, 11 }, { 9, -1 }, { 16, 11 } };
    static const float cas[4][2] = { { -14, 4 }, { 14, 4 }, { 9, 11 }, { -9, 11 } }, vel[3][2] = { { 1, -12 }, { 1, 2 }, { 11, 2 } }, ve2[3][2] = { { -2, -8 }, { -2, 2 }, { -9, 2 } };
    int i;
    switch (tipo) {
    case LG_VILA: poli4(x, y, tel1, 3, e, c); poli4(x, y, par1, 4, e, c); poli4(x, y, tel2, 3, e, c); poli4(x, y, par2, 4, e, c); break;
    case LG_CASTELO:
        poli4(x, y, tor, 4, e, c); poli4(x, y, toR, 4, e, c); poli4(x, y, mur, 4, e, c);
        for (i = 0; i < 4; i++) ui_ret(x + (i < 2 ? -10.5f + 4.6f * (float)i : 2.2f + 4.6f * (float)(i - 2)) * e, y - 13.0f * e, 3.2f * e, 5.5f * e, c);
        break;
    case LG_FAZENDA: poli4(x, y, cel, 5, e, c); poli4(x, y, ce2, 4, e, c); break;
    case LG_CEMITERIO: ui_ret(x - 2.4f * e, y - 13.0f * e, 4.8f * e, 25.0f * e, c); ui_ret(x - 9.0f * e, y - 7.0f * e, 18.0f * e, 4.8f * e, c); break;
    case LG_CABANA: poli4(x, y, cab, 3, e, c); poli4(x, y, ca2, 4, e, c); break;
    case LG_VISTA: poli4(x, y, mon, 3, e, c); poli4(x, y, mo2, 3, e, c); break;
    case LG_CAIS: poli4(x, y, cas, 4, e, c); poli4(x, y, vel, 3, e, c); poli4(x, y, ve2, 3, e, c); break;
    default: ui_losango(x, y, 9.0f * e, c); break;
    }
}

static void carta_heroi(void)
{
    float sx, sy, ax, ay, dx, dy, l, x = clampf(pl.x, CARTA_X0, CARTA_X0 + CARTA_L), z = clampf(pl.z, CARTA_Z0, CARTA_Z0 + CARTA_L), p[4][2], q[4][2];
    int i, k;
    static const float F[4][2] = { { 0, 20 }, { -13, -14 }, { 0, -7 }, { 13, -14 } };      /* seta: (lado, frente) */
    if (!carta_ponto(x, z, &sx, &sy) || sy < 100 || sy > 800 || !carta_ponto(x + sinf(pl.yaw) * 6.0f, z + cosf(pl.yaw) * 6.0f, &ax, &ay)) return;
    dx = ax - sx; dy = ay - sy; l = sqrtf(dx * dx + dy * dy) + 1e-4f; dx /= l; dy /= l;
    for (k = 0; k < 2; k++) {
        float e = k ? 1.0f : 1.34f;
        for (i = 0; i < 4; i++) { float s = F[i][0] * e, f = (F[i][1] - 1.0f) * e; p[i][0] = sx + dx * f - dy * s; p[i][1] = sy + dy * f + dx * s; }
        /* a seta e concava: duas metades */
        for (i = 0; i < 2; i++) {
            const int *t; static const int T[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } }; int j;
            t = T[i];
            for (j = 0; j < 3; j++) { q[j][0] = p[t[j]][0]; q[j][1] = p[t[j]][1]; }
            ui_poli((const float (*)[2])q, 3, k ? (i ? cor(255, 226, 150, 255) : UC_OURO2) : cor(26, 18, 8, 235));
        }
    }
}

static void draw_carta(void)
{
    static const char *const pv[] = { "L3", "MOVER", "L2 R2", "ZOOM", "X", "VIAJAR", "T", "MARCAR", "Q", "ONDE ESTOU", "SELECT", "FECHAR", 0 };
    static const char *const pm[] = { "L3", "MOVER", "L2 R2", "ZOOM", "X", "MARCAR", "Q", "ONDE ESTOU", "SELECT", "FECHAR", 0 };
    static const char *const ps[] = { "X", "VIAJAR", "O", "CANCELAR", 0 };
    const Cor tinta = UC_TINTA, halo = cor(8, 11, 16, 214), borda = cor_a(UC_TINTA, 0.85f);
    float k = suave(tela_t / 0.3f), sx, sy, ox, oz;
    int i, n, h, m, ido = carta_sel >= 0 && (lugar_ido >> carta_sel & 1);
    char b[80];
    if (k < 1.0f) { Cor e = cor(9, 12, 18, (int)(255.0f * (1.0f - k))); ui_modo(1, 0, 0); ui_grad(0, 0, 1280, 896, e, e, e, e); }      /* aparece aos poucos */
    ui_modo(k, 0, 0);
    ui_grad(0, 0, 1280, 190, cor(6, 9, 14, 200), cor(6, 9, 14, 200), cor(6, 9, 14, 0), cor(6, 9, 14, 0));
    ui_grad(0, 700, 1280, 196, cor(6, 9, 14, 0), cor(6, 9, 14, 0), cor(6, 9, 14, 230), cor(6, 9, 14, 230));
    for (n = 0; n <= N_LUGARES; n++) {                   /* o que esta debaixo da mira fica por cima dos outros */
        const Lugar *l;
        int sel = n == N_LUGARES, vila;
        float e, c;
        i = sel ? carta_sel : n;
        if (i < 0 || (!sel && i == carta_sel)) continue;
        l = &lugares[i]; vila = l->tipo == LG_VILA;
        e = (vila || l->tipo == LG_CASTELO ? 1.0f : 0.82f) * (sel ? 1.18f : 1.0f);
        if (!lugar_aparece(i) || !carta_ponto(l->x, l->z, &sx, &sy) || sx < -80 || sx > 1360 || sy < 134 || sy > 790) continue;
        circulo(sx, sy, 24.5f * e, sel ? UC_OURO2 : borda);
        circulo(sx, sy, 22.0f * e, halo);
        lugar_icone(l->tipo, sx, sy + 0.5f, e * 0.98f, sel ? UC_OURO : cor_a(tinta, (lugar_ido >> i & 1) ? 1.0f : 0.62f));
        if (!l->longe && carta_zoom_v < 2.0f) continue;      /* de longe so o desenho: o nome do escolhido esta no painel */
        c = vila ? 25.0f : 20.0f;
        {
            float w = ui_largura(c, l->nome, 0.09f);
            float w2 = w + 52, yn = l->cima ? sy - 41.0f * e : sy + 41.0f * e;
            if (yn > (carta_sel >= 0 ? 706.0f : 776.0f)) continue;      /* embaixo fica o painel */
            ui_faixa(sx - w2 * 0.5f, yn - c * 0.62f, w2, c * 1.24f, halo, 0.16f, 0.84f);
            ui_texto(sx, yn, c, l->nome, sel ? UC_OURO : tinta, 1, 0.09f);
        }
    }
    for (i = 0; i < N_SQ; i++) if (sq_target(i, &ox, &oz) && carta_marca(ox, oz, &sx, &sy)) { ui_losango(sx, sy - 34, 12, cor(8, 14, 24, 240)); ui_losango(sx, sy - 34, 9, cor(143, 190, 242, 255)); }
    if (objective_pos(&ox, &oz) && carta_marca(ox, oz, &sx, &sy)) {
        float p = 1.0f + 0.12f * sinf(tela_t * 4.0f);
        ui_losango(sx, sy - 40, 16.0f * p, cor(26, 18, 6, 240)); ui_losango(sx, sy - 40, 12.5f * p, UC_OURO2); ui_losango(sx, sy - 40, 5.0f * p, cor(26, 18, 6, 255));
    }
    if (destino_on && carta_marca(destino_x, destino_z, &sx, &sy)) {
        static const float bd[3][2] = { { 0, -36 }, { 24, -28 }, { 0, -19 } };
        ui_traco(sx, sy, sx, sy - 34, 4.4f, cor(20, 12, 8, 240)); ui_traco(sx, sy, sx, sy - 34, 2.4f, cor(245, 236, 214, 255));
        poli4(sx, sy, bd, 3, 1.12f, cor(20, 12, 8, 240)); poli4(sx, sy, bd, 3, 1.0f, cor(206, 62, 46, 255));
    }
    carta_heroi();
    if (carta_sel < 0) {                                 /* mira */
        Cor c = cor_a(UC_BRANCO, 0.9f);
        ui_traco(640 - 24, 448, 640 - 9, 448, 2.4f, c); ui_traco(640 + 9, 448, 640 + 24, 448, 2.4f, c); ui_traco(640, 448 - 24, 640, 448 - 9, 2.4f, c); ui_traco(640, 448 + 9, 640, 448 + 24, 2.4f, c);
        ui_losango(640, 448, 3.5f, c);
    }
    /* titulo e hora */
    emblema(96, 74, 32, UC_TINTA);
    ui_texto(144, 62, 34, "MAPA", UC_TINTA, 0, 0.16f);
    ui_texto(144, 94, 20, "TERRAS DE PEDRAFRIA", C_FRACA, 0, 0.14f);
    clock_hm(&h, &m); sprintf(b, "%02d:%02d", h, m);
    ui_texto(1208, 62, 32, b, UC_TINTA, 2, 0.04f);
    ui_texto(1208, 94, 21, objective(), UC_OURO, 2, 0.03f);
    /* o lugar debaixo da mira */
    if (carta_sel >= 0) {
        const Lugar *l = &lugares[carta_sel];
        float d = dist2d(pl.x, pl.z, l->x, l->z);
        ui_texto(640, 752, 32, l->nome, UC_OURO, 1, 0.12f);
        if (carta_fase) {
            float hr = viagem_horas(carta_sel);
            if (hr < 0.75f) strcpy(b, "Viajar para lá? Menos de uma hora de caminhada");
            else { int hh = (int)(hr + 0.5f); sprintf(b, hh > 1 ? "Viajar para lá? %d horas de caminhada" : "Viajar para lá? Uma hora de caminhada", hh); }
            ui_texto(640, 785, 24, b, UC_BRANCO, 1, 0.02f);
        } else {
            ui_texto(640, 785, 23, carta_aviso_t > 0.0f ? carta_aviso : l->sobre, carta_aviso_t > 0.0f ? cor(240, 150, 120, 255) : UC_TINTA, 1, 0.02f);
            sprintf(b, d < l->raio ? "Você está aqui" : "A %d metros", (int)(d / 10.0f) * 10);
            ui_texto(1208, 785, 22, b, C_FRACA, 2, 0.03f);
            if (!ido) ui_texto(72, 785, 22, "Ainda não visitado", C_FRACA, 0, 0.03f);
        }
    }
    ui_linha(64, 816, 1150, cor_a(UC_TINTA, 0.5f), cor_a(UC_TINTA, 0.1f));
    ui_ajuda(72, 850, 0, carta_fase ? ps : ido && dist2d(pl.x, pl.z, lugares[carta_sel].cx, lugares[carta_sel].cz) > 40.0f ? pv : pm);
    ui_modo(1, 0, 0);
    if (carta_fase == 2) { Cor e = cor(9, 12, 18, (int)(255.0f * suave(carta_ft / 0.35f))); ui_topo(0, 0, 1280, 896, e); }
}
