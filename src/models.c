/* Lendas do Norte - modelos articulados (personagens, lobo, bau)
   Tudo e montado por codigo com primitivas afuniladas/cilindricas. */
#include "models.h"
#include "render.h"
#include "chest_data.h"   /* bau escuro CC0 (Poly Pizza), base e tampa articulada */

#define LOD_DIST 13.0f

static int hi;            /* 1 = perto: desenha detalhes */
static float g_hurt;

static Col T(Col c)
{
    return g_hurt > 0.0f ? colmix(c, col(255, 70, 60), 0.55f) : c;
}

static int sides(int n) { return hi ? n : (n > 5 ? 5 : n); }

/* ------------------------------------------------------------------ */
/* esqueleto humanoide                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
    Col skin, tunic, pants, boots, belt, sleeve;
    float width;      /* escala lateral do tronco */
    float lean;       /* inclinacao do tronco para frente */
    float belly;      /* barriga */
} Body;

typedef struct {
    M34 torso;        /* referencia no quadril, ja inclinada */
    M34 head;         /* base do pescoco */
    M34 hand[2];      /* punho: 0 = direita (x-), 1 = esquerda (x+) */
    M34 fore[2];      /* antebraco (cotovelo) */
} Rig;

/* perna: side = +1 esquerda, -1 direita */
static void leg(const M34 *root, float side, float swing, float knee, const Body *b)
{
    M34 m = *root;
    m_tr(&m, side * 0.12f, 0.97f, 0);
    m_rx(&m, -swing);
    r_mtaper(&m, -0.46f, 0.0f, 0.072f, 0.078f, 0.098f, 0.104f, 0, T(b->pants), 0);
    m_tr(&m, 0, -0.46f, 0);
    m_rx(&m, knee);
    r_mtaper(&m, -0.41f, 0.0f, 0.062f, 0.066f, 0.076f, 0.08f, 0, T(b->boots), 0);
    m_tr(&m, 0, -0.41f, 0);
    m_rx(&m, -knee * 0.6f + swing * 0.3f);
    r_mbox(&m, -0.075f, -0.1f, -0.085f, 0.075f, 0.03f, 0.16f, T(colscale(b->boots, 0.85f)), 0);
}

/* braco: retorna matrizes do antebraco e do punho */
static void arm(const M34 *torso, float side, float yaw, float raise, float elbow,
                const Body *b, M34 *fore, M34 *hand)
{
    M34 m = *torso;
    m_tr(&m, side * 0.3f * b->width, 0.5f, 0);
    m_ry(&m, yaw);
    m_rx(&m, -raise);
    m_rz(&m, side * 0.1f);
    r_mtaper(&m, -0.3f, 0.02f, 0.055f, 0.06f, 0.072f, 0.076f, 0, T(b->sleeve), 0);
    m_tr(&m, 0, -0.3f, 0);
    m_rx(&m, -elbow);
    *fore = m;
    r_mtaper(&m, -0.27f, 0.0f, 0.047f, 0.05f, 0.058f, 0.062f, 0, T(b->sleeve), 0);
    m_tr(&m, 0, -0.27f, 0);
    r_mbox(&m, -0.042f, -0.1f, -0.05f, 0.042f, 0.0f, 0.055f, T(b->skin), 0);
    *hand = m;
}

/* corpo completo: pernas, quadril, tronco, bracos, pescoco e cabeca */
static void humanoid(const M34 *root, const Pose *p, const Body *b,
                     float r_yaw, float r_raise, float r_elbow,
                     float l_yaw, float l_raise, float l_elbow, Rig *rig)
{
    float s = sinf(p->walk), c = cosf(p->walk);
    float mv = p->move;
    float bob = fabsf(s) * 0.035f * mv;
    float knee_l = 0.12f + 0.75f * (c > 0 ? c : 0) * mv;
    float knee_r = 0.12f + 0.75f * (-c > 0 ? -c : 0) * mv;
    M34 r = *root, t;

    m_tr(&r, 0, bob, 0);
    leg(&r, 1.0f, s * 0.55f * mv, knee_l, b);
    leg(&r, -1.0f, -s * 0.55f * mv, knee_r, b);

    /* quadril */
    t = r;
    m_tr(&t, 0, 0.92f, 0);
    r_mtaper(&t, 0.0f, 0.16f, 0.18f * b->width, 0.115f, 0.195f * b->width, 0.125f, 0, T(b->pants), 0);
    m_rx(&t, -b->lean);
    m_ry(&t, s * 0.08f * mv);
    rig->torso = t;

    /* tronco e cinto */
    r_mtaper(&t, 0.1f, 0.52f, (0.18f + b->belly * 0.05f) * b->width, 0.12f + b->belly * 0.05f,
             0.255f * b->width, 0.145f, 0, T(b->tunic), 0);
    r_mtaper(&t, 0.52f, 0.6f, 0.255f * b->width, 0.145f, 0.17f * b->width, 0.11f, 0, T(b->tunic), 0);
    r_mtaper(&t, 0.08f, 0.17f, (0.195f + b->belly * 0.05f) * b->width, 0.13f + b->belly * 0.05f,
             (0.195f + b->belly * 0.05f) * b->width, 0.13f + b->belly * 0.05f, 0, T(b->belt), 0);

    /* bracos */
    arm(&t, -1.0f, r_yaw, r_raise, r_elbow, b, &rig->fore[0], &rig->hand[0]);
    arm(&t, 1.0f, l_yaw, l_raise, l_elbow, b, &rig->fore[1], &rig->hand[1]);

    /* pescoco e cabeca */
    rig->head = t;
    m_rx(&rig->head, b->lean * 0.7f);
    r_mcyl(&rig->head, 0.56f, 0.68f, 0.06f, 0.055f, sides(6), T(b->skin), 0);
    r_mtaper(&rig->head, 0.64f, 0.9f, 0.095f, 0.105f, 0.118f, 0.122f, 0.005f, T(b->skin), 0);
}

/* olhos, sobrancelhas e nariz na frente da cabeca */
static void face(const M34 *head, Col eye, int eye_flags, Col brow)
{
    if (!hi) {
        r_mbox(head, -0.075f, 0.78f, 0.105f, 0.075f, 0.81f, 0.13f, eye, eye_flags);
        return;
    }
    r_mbox(head, -0.075f, 0.775f, 0.112f, -0.03f, 0.805f, 0.128f, eye, eye_flags);
    r_mbox(head, 0.03f, 0.775f, 0.112f, 0.075f, 0.805f, 0.128f, eye, eye_flags);
    r_mbox(head, -0.085f, 0.815f, 0.11f, -0.025f, 0.835f, 0.135f, T(brow), 0);
    r_mbox(head, 0.025f, 0.815f, 0.11f, 0.085f, 0.835f, 0.135f, T(brow), 0);
    {
        M34 n = *head;
        m_tr(&n, 0, 0.0f, 0.118f);
        r_mtaper(&n, 0.72f, 0.8f, 0.022f, 0.03f, 0.016f, 0.012f, 0, T(colscale(eye_flags ? col(96, 106, 110) : col(200, 150, 120), 1.0f)), 0);
    }
}

/* chifre curvo do elmo */
static void horn(const M34 *head, float side, Col bone)
{
    M34 m = *head;
    float r[4] = { 0.05f, 0.038f, 0.026f, 0.006f };
    int k, n = hi ? 3 : 1;
    m_tr(&m, side * 0.13f, 0.93f, 0);
    m_rz(&m, -side * 1.15f);
    for (k = 0; k < n; k++) {
        float len = hi ? 0.11f : 0.26f;
        r_mcyl(&m, 0, len, r[k], hi ? r[k + 1] : 0.006f, 5, T(bone), 0);
        m_tr(&m, 0, len, 0);
        m_rz(&m, side * 0.6f);
    }
}

/* ------------------------------------------------------------------ */
/* heroi                                                               */
/* ------------------------------------------------------------------ */

static void sword(const M34 *hand, float tilt)
{
    M34 m = *hand;
    Col steel = col(200, 204, 214), gold = col(196, 160, 70), grip = col(70, 48, 30);
    m_tr(&m, 0, -0.05f, 0.0f);
    m_rx(&m, -tilt);
    r_mbox(&m, -0.02f, -0.05f, -0.02f, 0.02f, 0.08f, 0.02f, grip, 0);
    r_mbox(&m, -0.03f, 0.08f, -0.03f, 0.03f, 0.12f, 0.03f, gold, 0);
    r_mbox(&m, -0.12f, -0.08f, -0.025f, 0.12f, -0.05f, 0.025f, gold, 0);
    r_mtaper(&m, -0.95f, -0.08f, 0.008f, 0.01f, 0.034f, 0.012f, 0, steel, 0);
}

void mdl_player(V3 pos, float yaw, const Pose *p)
{
    static const Body b = {
        {214, 170, 136}, {98, 76, 54}, {72, 58, 46}, {64, 46, 32}, {52, 36, 24}, {86, 68, 50},
        1.0f, 0.05f, 0.0f
    };
    Col metal = col(150, 154, 164), fur = col(156, 132, 98), bone = col(228, 218, 190), wood = col(118, 84, 50);
    float swing = -sinf(p->walk) * 0.45f * p->move;
    float r_yaw = 0, r_raise = 0.25f - swing, r_elbow = 0.35f, tilt = 0.55f;
    float l_yaw = 0, l_raise = 0.3f + swing, l_elbow = 0.6f;
    M34 root, m;
    Rig rig;

    hi = r_view_dist(pos) < LOD_DIST;
    g_hurt = p->hurt;
    m_from(&root, pos, yaw);

    if (p->atk >= 0.0f) {
        float a = p->atk;
        if (a < 0.25f) {            /* preparo */
            float k = a / 0.25f;
            r_raise = lerpf(0.3f, 1.55f, k); r_yaw = lerpf(0.0f, 1.25f, k); r_elbow = lerpf(0.35f, 0.9f, k);
        } else if (a < 0.7f) {      /* golpe */
            float k = (a - 0.25f) / 0.45f;
            k = k * k * (3.0f - 2.0f * k);
            r_raise = 1.5f; r_yaw = lerpf(1.25f, -1.35f, k); r_elbow = lerpf(0.9f, 0.05f, k);
        } else {                    /* recuperacao */
            float k = (a - 0.7f) / 0.3f;
            r_raise = lerpf(1.5f, 0.3f, k); r_yaw = lerpf(-1.35f, 0.0f, k); r_elbow = lerpf(0.05f, 0.35f, k);
        }
        tilt = 0.0f;
        l_raise = 0.9f; l_elbow = 1.2f; l_yaw = -0.4f;   /* escudo a frente */
    }
    if (p->cast > 0.0f) { l_raise = 1.45f; l_elbow = 0.15f; l_yaw = 0.2f; }

    humanoid(&root, p, &b, r_yaw, r_raise, r_elbow, l_yaw, l_raise, l_elbow, &rig);

    /* peitoral, cinto e fivela */
    r_mbox(&rig.torso, -0.2f, 0.22f, 0.1f, 0.2f, 0.5f, 0.16f, T(metal), 0);
    if (hi) r_mbox(&rig.torso, -0.04f, 0.1f, 0.12f, 0.04f, 0.16f, 0.145f, col(210, 176, 80), 0);

    /* gola de pele e ombreiras */
    r_mcyl(&rig.torso, 0.5f, 0.64f, 0.27f, 0.17f, sides(8), T(fur), 0);
    if (hi) {
        int sd;
        for (sd = -1; sd <= 1; sd += 2) {
            m = rig.torso;
            m_tr(&m, (float)sd * 0.3f, 0.52f, 0);
            m_rz(&m, -(float)sd * 0.45f);
            r_mtaper(&m, -0.02f, 0.09f, 0.11f, 0.12f, 0.07f, 0.09f, 0, T(metal), 0);
        }
    }

    /* manto */
    m = rig.torso;
    m_tr(&m, 0, 0.58f, -0.15f);
    m_rx(&m, 0.12f + 0.3f * p->move);
    r_mtaper(&m, -0.78f, 0.0f, 0.27f, 0.02f, 0.22f, 0.02f, 0, T(colscale(fur, 0.8f)), 0);

    /* rosto, barba curta e elmo com chifres */
    face(&rig.head, col(40, 30, 26), 0, col(120, 80, 50));
    r_mtaper(&rig.head, 0.64f, 0.73f, 0.08f, 0.1f, 0.112f, 0.12f, 0.01f, T(col(120, 80, 50)), 0);
    r_mcyl(&rig.head, 0.83f, 0.93f, 0.142f, 0.138f, sides(8), T(metal), 0);
    r_mcyl(&rig.head, 0.93f, 1.03f, 0.138f, 0.05f, sides(8), T(metal), 0);
    r_mbox(&rig.head, -0.018f, 0.72f, 0.115f, 0.018f, 0.88f, 0.15f, T(metal), 0);
    horn(&rig.head, 1.0f, bone);
    horn(&rig.head, -1.0f, bone);

    /* escudo redondo no antebraco esquerdo */
    m = rig.fore[1];
    m_tr(&m, 0.07f, -0.15f, 0.0f);
    m_rz(&m, -PI_F * 0.5f);
    r_mcyl(&m, 0.0f, 0.045f, 0.3f, 0.3f, sides(9), T(wood), 2);
    r_mcyl(&m, 0.045f, 0.09f, 0.075f, 0.035f, 6, T(metal), 0);

    /* espada */
    sword(&rig.hand[0], tilt);

    /* bola de fogo se formando */
    if (p->cast > 0.0f) {
        V3 h = m_pt(&rig.hand[1], 0, -0.12f, 0.05f);
        r_box(v3(h.x, h.y - 0.12f, h.z), 0.12f, 0.12f, 0.24f, p->time * 9.0f, col(255, 150, 40), RF_EMISSIVE);
        r_box(v3(h.x, h.y - 0.07f, h.z), 0.07f, 0.07f, 0.14f, -p->time * 11.0f, col(255, 235, 140), RF_EMISSIVE);
    }
}

/* ------------------------------------------------------------------ */
/* Bjorn (NPC)                                                         */
/* ------------------------------------------------------------------ */

void mdl_npc(V3 pos, float yaw, const Pose *p)
{
    static const Body b = {
        {218, 176, 140}, {136, 52, 40}, {82, 62, 42}, {60, 42, 28}, {64, 44, 28}, {124, 48, 38},
        1.08f, 0.0f, 1.0f
    };
    Col beard = col(228, 228, 222), fur = col(150, 128, 96);
    float breath = sinf(p->time * 1.6f) * 0.03f;
    M34 root, m;
    Rig rig;

    hi = r_view_dist(pos) < LOD_DIST;
    g_hurt = 0;
    m_from(&root, pos, yaw);
    humanoid(&root, p, &b, 0.0f, 0.15f + breath, 0.3f, 0.0f, 0.15f - breath, 0.3f, &rig);

    r_mcyl(&rig.torso, 0.48f, 0.62f, 0.28f, 0.18f, sides(8), fur, 0);
    face(&rig.head, col(40, 30, 26), 0, beard);
    /* barba longa */
    m = rig.head;
    m_tr(&m, 0, 0, 0.09f);
    r_mtaper(&m, 0.42f, 0.76f, 0.05f, 0.04f, 0.12f, 0.06f, 0.0f, beard, 0);
    /* cabelo nas laterais, topo calvo */
    r_mbox(&rig.head, -0.128f, 0.74f, -0.13f, 0.128f, 0.88f, 0.03f, col(200, 200, 196), 0);
    r_mtaper(&rig.head, 0.88f, 0.93f, 0.118f, 0.122f, 0.08f, 0.09f, 0, b.skin, 0);
}

/* ------------------------------------------------------------------ */
/* Draugr                                                              */
/* ------------------------------------------------------------------ */

void mdl_draugr(V3 pos, float yaw, const Pose *p, int boss)
{
    static const Body b = {
        {118, 128, 130}, {88, 82, 72}, {72, 66, 58}, {54, 48, 42}, {50, 44, 38}, {104, 112, 114},
        0.92f, 0.28f, 0.0f
    };
    Col eye = col(130, 215, 255), iron = col(96, 96, 100), rag = col(70, 62, 52), gold = col(170, 140, 70);
    float swing = -sinf(p->walk) * 0.35f * p->move;
    float raise = 0.5f - swing, elbow = 0.6f;
    float s = boss ? 1.3f : 1.0f;
    M34 root, m;
    Rig rig;

    hi = r_view_dist(pos) < LOD_DIST;
    g_hurt = p->hurt;
    m_from(&root, pos, yaw);
    m_sc(&root, s);

    if (p->atk >= 0.0f) {
        float a = p->atk;
        if (a < 0.4f) { raise = lerpf(0.5f, 2.8f, a / 0.4f); elbow = lerpf(0.6f, 1.1f, a / 0.4f); }
        else { raise = lerpf(2.8f, 0.8f, (a - 0.4f) / 0.6f); elbow = lerpf(1.1f, 0.2f, (a - 0.4f) / 0.6f); }
    }

    humanoid(&root, p, &b, 0.0f, raise, elbow, 0.1f, 0.35f + swing, 0.5f, &rig);

    /* armadura antiga rasgada */
    r_mbox(&rig.torso, -0.2f, 0.25f, 0.09f, 0.2f, 0.5f, 0.15f, T(iron), 0);
    r_mtaper(&rig.torso, -0.25f, 0.12f, 0.21f, 0.13f, 0.2f, 0.13f, 0, T(rag), 0);
    if (hi) {
        m = rig.torso;
        m_tr(&m, 0, 0.56f, -0.14f);
        m_rx(&m, 0.15f + 0.2f * p->move);
        r_mtaper(&m, -0.7f, 0.0f, 0.2f, 0.015f, 0.2f, 0.015f, 0, T(rag), 0);
    }

    /* rosto murcho com olhos brilhando, barba rala */
    face(&rig.head, eye, RF_EMISSIVE, col(70, 76, 78));
    m = rig.head;
    m_tr(&m, 0, 0, 0.09f);
    r_mtaper(&m, 0.5f, 0.74f, 0.02f, 0.02f, 0.08f, 0.04f, 0, T(col(150, 150, 140)), 0);
    /* elmo */
    r_mcyl(&rig.head, 0.84f, 0.95f, 0.138f, 0.12f, sides(7), T(iron), 0);
    if (boss) {
        int k;
        for (k = 0; k < 5; k++) {
            M34 c = rig.head;
            m_ry(&c, (float)k * 2.0f * PI_F / 5.0f);
            m_tr(&c, 0, 0.93f, 0.11f);
            r_mcone(&c, 0, 0.24f, 0.04f, 4, T(gold), 0);
        }
    } else r_mcyl(&rig.head, 0.95f, 1.0f, 0.12f, 0.06f, sides(7), T(iron), 0);

    /* machado de duas maos */
    m = rig.hand[0];
    m_tr(&m, 0, -0.05f, 0);
    m_rx(&m, 1.3f);
    r_mbox(&m, -0.022f, -0.25f, -0.022f, 0.022f, 0.8f, 0.022f, col(78, 58, 38), 0);
    m_tr(&m, 0, 0, 0.07f);
    r_mtaper(&m, 0.5f, 0.78f, 0.012f, 0.16f, 0.018f, 0.1f, 0.05f, T(col(124, 124, 130)), 0);
}

/* ------------------------------------------------------------------ */
/* Lobo                                                                */
/* ------------------------------------------------------------------ */

static void wolf_leg(const M34 *root, float x, float z, float swing, float bend, int back, Col fur, Col dark)
{
    M34 m = *root;
    m_tr(&m, x, 0.6f, z);
    m_rx(&m, -swing);
    r_mtaper(&m, -0.3f, 0.02f, 0.045f, 0.05f, 0.066f, 0.08f, 0, fur, 0);
    m_tr(&m, 0, -0.3f, 0);
    m_rx(&m, back ? -bend : bend);
    r_mtaper(&m, -0.25f, 0.0f, 0.032f, 0.036f, 0.042f, 0.048f, 0, dark, 0);
    m_tr(&m, 0, -0.25f, 0);
    m_rx(&m, (back ? bend : -bend) + swing);
    r_mbox(&m, -0.042f, -0.06f, -0.04f, 0.042f, 0.0f, 0.08f, dark, 0);
}

void mdl_wolf(V3 pos, float yaw, const Pose *p, int aggro, float lunge)
{
    Col fur = T(col(122, 118, 110)), light = T(col(170, 164, 152)), dark = T(col(84, 80, 76));
    float ph = p->walk, mv = p->move;
    float sw = 0.45f * mv, bd = 0.25f + 0.35f * mv;
    float s1 = sinf(ph), s2 = sinf(ph + PI_F);
    M34 root, m, h;
    int k;

    /* na VU1 (r_art_*) o lobo tem sempre o mesmo numero de pecas: todos os detalhes */
    hi = r_art_active() ? 1 : r_view_dist(pos) < LOD_DIST;
    g_hurt = p->hurt;
    m_from(&root, pos, yaw);
    m_tr(&root, 0, fabsf(s1) * 0.03f * mv, lunge * 0.45f);

    /* patas: diagonal alternada */
    wolf_leg(&root, 0.12f, 0.3f, s1 * sw, bd * (cosf(ph) > 0 ? 1 : 0.4f), 0, fur, dark);
    wolf_leg(&root, -0.12f, 0.3f, s2 * sw, bd * (cosf(ph) < 0 ? 1 : 0.4f), 0, fur, dark);
    wolf_leg(&root, 0.12f, -0.38f, s2 * sw, bd, 1, fur, dark);
    wolf_leg(&root, -0.12f, -0.38f, s1 * sw, bd, 1, fur, dark);

    /* corpo: cilindro deitado, peito mais largo que o quadril */
    m = root;
    m_tr(&m, 0, 0.64f, 0);
    m_rx(&m, PI_F * 0.5f - lunge * 0.15f);
    r_mcyl(&m, -0.5f, 0.38f, 0.16f, 0.21f, sides(8), fur, 2);
    if (hi) r_mcyl(&m, 0.12f, 0.46f, 0.23f, 0.17f, 7, light, 0);   /* juba do peito */

    /* pescoco e cabeca */
    h = root;
    m_tr(&h, 0, 0.74f, 0.4f);
    m_rx(&h, -0.95f - lunge * 0.3f);
    r_mcyl(&h, 0.0f, 0.26f, 0.135f, 0.11f, sides(7), fur, 0);
    m_tr(&h, 0, 0.26f, 0);
    m_rx(&h, 0.95f + lunge * 0.3f);
    r_mtaper(&h, -0.1f, 0.1f, 0.1f, 0.11f, 0.11f, 0.095f, 0.0f, fur, 0);
    /* focinho */
    m = h;
    m_tr(&m, 0, -0.04f, 0.08f);
    m_rx(&m, PI_F * 0.5f);
    r_mtaper(&m, 0.0f, 0.22f, 0.065f, 0.05f, 0.042f, 0.032f, -0.01f, light, 0);
    m_tr(&m, 0, 0.22f, 0);
    r_mbox(&m, -0.03f, -0.005f, -0.04f, 0.03f, 0.03f, 0.01f, col(30, 26, 24), 0);
    /* boca aberta ao atacar */
    if (lunge > 0.2f || r_art_active()) {
        m = h;
        m_tr(&m, 0, -0.08f, 0.08f);
        m_rx(&m, PI_F * 0.5f + 0.5f * lunge);
        if (lunge <= 0.2f) m_sc(&m, 0.0f);        /* boca fechada: a peca some */
        r_mtaper(&m, 0.0f, 0.18f, 0.05f, 0.015f, 0.035f, 0.012f, 0, col(120, 40, 40), 0);
    }
    /* orelhas */
    for (k = -1; k <= 1; k += 2) {
        m = h;
        m_tr(&m, (float)k * 0.065f, 0.09f, -0.03f);
        m_rz(&m, -(float)k * 0.25f);
        r_mcone(&m, 0, 0.13f, 0.045f, 4, dark, 0);
    }
    /* olhos */
    if (hi) {
        Col e = aggro ? col(255, 210, 60) : col(40, 36, 30);
        int fl = aggro ? RF_EMISSIVE : 0;
        r_mbox(&h, 0.04f, 0.015f, 0.095f, 0.08f, 0.04f, 0.115f, e, fl);
        r_mbox(&h, -0.08f, 0.015f, 0.095f, -0.04f, 0.04f, 0.115f, e, fl);
    }

    /* cauda peluda que balanca */
    m = root;
    m_tr(&m, 0, 0.7f, -0.5f);
    m_ry(&m, sinf(p->time * (aggro ? 3.0f : 7.0f)) * (aggro ? 0.15f : 0.35f));
    m_rx(&m, -(PI_F * 0.5f + (aggro ? 0.35f : 0.85f)));
    for (k = 0; k < (hi ? 3 : 1); k++) {
        float r0 = 0.05f + (float)k * 0.02f, len = hi ? 0.14f : 0.4f;
        r_mcyl(&m, 0, len, r0, hi ? r0 + 0.015f : 0.04f, 5, k == 2 ? light : fur, 0);
        m_tr(&m, 0, len, 0);
        m_rx(&m, 0.25f);
    }
}

/* ------------------------------------------------------------------ */
/* Bau                                                                 */
/* ------------------------------------------------------------------ */

/* malha assada do bau melhorado: triangulos soltos com cor por vertice */
static void chest_mesh(const M34 *m, const float *pos, const unsigned char *cols, int ntri)
{
    int i;
    for (i = 0; i < ntri; i++) {
        const float *p = pos + i * 9;
        const unsigned char *c = cols + i * 9;
        r_tri(m_pt(m, p[0], p[1], p[2]), m_pt(m, p[3], p[4], p[5]), m_pt(m, p[6], p[7], p[8]),
              col(c[0], c[1], c[2]), 0);
    }
}

void mdl_chest(V3 pos, float yaw, int opened)
{
    M34 m, lid;
    hi = r_view_dist(pos) < LOD_DIST;
    m_from(&m, pos, yaw);
    if (!hi) {   /* longe: caixa simples escura no lugar da malha de 1676 triangulos */
        Col wood = col(74, 48, 32), band = col(48, 50, 64);
        r_mtaper(&m, -0.05f, 0.45f, 0.5f, 0.33f, 0.52f, 0.35f, 0, wood, 0);
        lid = m;
        m_tr(&lid, 0, 0.45f, -0.35f);
        if (opened) m_rx(&lid, -1.9f);
        m_tr(&lid, 0, 0, 0.35f);
        m_rz(&lid, -PI_F * 0.5f);
        m_tr(&lid, 0, -0.52f, 0);
        r_mcyl(&lid, 0.0f, 1.04f, 0.35f, 0.35f, 5, colscale(wood, 1.1f), 2);
        r_mbox(&m, -0.07f, 0.3f, 0.34f, 0.07f, 0.46f, 0.38f, band, 0);
        return;
    }
    chest_mesh(&m, chest_base_pos, chest_base_col, 796);
    lid = m;                        /* dobradica atras: o dado da tampa ja vem deslocado dela */
    m_tr(&lid, 0, 0.45f, -0.35f);
    if (opened) m_rx(&lid, -1.9f);
    chest_mesh(&lid, chest_lid_pos, chest_lid_col, 880);
    if (opened)
        r_mbox(&m, -0.44f, 0.3f, -0.28f, 0.44f, 0.42f, 0.28f, col(230, 190, 70), RF_EMISSIVE);  /* ouro */
}
