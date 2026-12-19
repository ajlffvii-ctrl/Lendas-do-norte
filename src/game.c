/* Lendas do Norte - jogabilidade: jogador, inimigos, missao, HUD e menus */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "mathx.h"
#include "render.h"
#include "world.h"
#include "font.h"
#include "models.h"
#include "skin.h"
#include "cloth.h"
#include "vu1.h"
#ifdef HOST_BUILD
#include <time.h>
double prof_acc[6]; static double prof_t;
#define PROF_MARK(i) do { double t_ = (double)clock() / CLOCKS_PER_SEC; if (i) prof_acc[i - 1] += t_ - prof_t; prof_t = t_; } while (0)
#else
#define PROF_MARK(i)
#endif

/* ------------------------------------------------------------------ */
/* tipos                                                               */
/* ------------------------------------------------------------------ */

enum { ST_TITLE, ST_PLAY, ST_DIALOG, ST_PAUSE, ST_DEAD, ST_END, ST_CREATE };
enum { EN_WOLF, EN_DRAUGR };

#define ATK_POWER 3          /* indice do golpe forte */
#define POWER_COST 25.0f     /* vigor do golpe forte (os leves nao gastam) */
#define HOLD_POWER 0.32f     /* segurar Quadrado por isso vira golpe forte */

typedef struct {
    float x, y, z, yaw, vy;
    int onground;
    float hp, maxhp, mp, maxmp, sp, maxsp;
    int level, xp, gold, potions;
    float atk_t, cast_t, hurt, anim, move;
    int hit_done, sprinting;
    int combo, combo_queued;      /* golpe atual (0..2 leves, 3 forte) e proximo pedido (0 nada, 1 leve, 2 forte) */
    int atk_pending;              /* Quadrado apertado: ainda decidindo se e toque (leve) ou segurar (forte) */
    float hold_t;
    float atk_len, atk_hit, atk_chain;
    int jumped;                   /* saiu do chao por pulo */
    float air_t, land_t;
} Player;

typedef struct {
    int type, alive, boss, aggro;
    float x, y, z, yaw;
    float hp, maxhp, atk_cd, atk_anim, hurt, anim, move, dead_t;
    int pending;
    SkinAnim sa;
    Cloth cloth;
    float homex, homez, wander_t, wx, wz;
} Enemy;

typedef struct { float x, y, z, yaw; int opened, quest; } Chest;
typedef struct { V3 p, v; float life; int active; } Fireball;
typedef struct { V3 p, v; float life; Col c; } Particle;

#define MAX_EN 10
#define MAX_FB 6
#define MAX_PT 48
#define MAX_MSG 4

static Player pl;
static SkinAnim pl_sa, npc_sa;
static Cloth pl_cloth, npc_cloth;
static int cam_mode;   /* 0 = colada no ombro, 1 = afastada */
static int show_perf;
static float fps_avg = 60.0f;
static float dlg_blend;   /* 0 = camera de jogo, 1 = close no rosto do NPC */
static V3 dlg_eye;
static int dlg_eye_ok;
static Enemy en[MAX_EN];
static int n_en;
static Chest chests[2];
static Fireball fb[MAX_FB];
static Particle pt[MAX_PT];

static int state;
static float gtime;
static float cam_yaw, cam_pitch, cam_dist, cam_dist_now = 3.4f;

/* trava de mira */
static int lock_t = -1;
static float lock_flick;

/* aparencia do heroi (tela de criacao) */
static int hero_sex, hero_hair, hero_hcol, hero_skin, hero_beard = 1;
static int create_row;
static float preview_yaw = PI_F, prev_lx, prev_ly;
static const char *hair_names[2][4] = {
    { "LONGO", "REPARTIDO", "RASPADO", "CARECA" },
    { "LONGO", "COQUE", "RASPADO", "REPARTIDO" }
};
static const char *hcol_names[6] = { "CASTANHO", "LOIRO", "RUIVO", "PRETO", "GRISALHO", "BRANCO" };
static const Col hcol_vals[6] = {
    { 112, 72, 40 }, { 206, 166, 92 }, { 168, 72, 32 }, { 42, 36, 32 }, { 150, 146, 140 }, { 236, 234, 228 }
};
static const char *skin_names[4] = { "CLARA", "BRONZEADA", "MORENA", "NEGRA" };
static const Col skin_vals[4] = {
    { 1.0f, 1.0f, 1.0f }, { 0.9f, 0.8f, 0.7f }, { 0.74f, 0.6f, 0.48f }, { 0.52f, 0.4f, 0.32f }
};

static const SkinModel *hero_model(void) { return hero_sex ? &skin_hero_f : &skin_hero_m; }

static unsigned hero_parts(void)
{
    unsigned m = 1u;
    if (hero_sex) m |= 1u << (1 + hero_hair);
    else {
        if (hero_hair < 3) m |= 1u << (1 + hero_hair);
        if (hero_beard) m |= 1u << 4;
    }
    return m;
}

static SkinLook hero_look(void)
{
    SkinLook l;
    l.skin = skin_vals[hero_skin];
    l.hair = hcol_vals[hero_hcol];
    return l;
}

static const char *heroi(void) { return hero_sex ? "heroína" : "herói"; }
static unsigned prev_buttons;

static char msgs[MAX_MSG][64];
static float msg_t[MAX_MSG];
static char notice[64];
static float notice_t;

static int quest;          /* 0..5 */
static int wolves_killed, has_amulet, boss_dead;

/* NPC */
static float npc_x, npc_z, npc_yaw;

/* dialogo */
static const char *dlg_lines[6];
static int dlg_n, dlg_i, dlg_after;

#define START_X (VILLAGE_X)
#define START_Z (VILLAGE_Z - 11.0f)

/* ------------------------------------------------------------------ */
/* utilitarios                                                         */
/* ------------------------------------------------------------------ */

static void msg_push(const char *s)
{
    int i;
    for (i = MAX_MSG - 1; i > 0; i--) {
        strcpy(msgs[i], msgs[i - 1]);
        msg_t[i] = msg_t[i - 1];
    }
    strncpy(msgs[0], s, 63);
    msgs[0][63] = 0;
    msg_t[0] = 4.0f;
}

static void notice_show(const char *s)
{
    strncpy(notice, s, 63);
    notice[63] = 0;
    notice_t = 3.0f;
}

static unsigned rs = 99u;
static float rnd(void)
{
    rs = rs * 1103515245u + 12345u;
    return (float)((rs >> 8) & 0xFFFF) / 65535.0f;
}

static void spawn_particles(V3 p, int n, Col c, float speed)
{
    int i, k;
    for (k = 0; k < n; k++) {
        for (i = 0; i < MAX_PT; i++) if (pt[i].life <= 0.0f) break;
        if (i == MAX_PT) return;
        pt[i].p = p;
        pt[i].v = v3((rnd() - 0.5f) * speed, rnd() * speed, (rnd() - 0.5f) * speed);
        pt[i].life = 0.4f + rnd() * 0.4f;
        pt[i].c = c;
    }
}

static int terrain_ok(float ox, float oz, float nx, float nz)
{
    float hn = world_height(nx, nz);
    if (nx < 5.0f || nz < 5.0f || nx > W_SIZE - 5.0f || nz > W_SIZE - 5.0f) return 0;
    if (hn < W_WATER - 0.9f) return 0;
    if (hn > world_height(ox, oz) && world_normal(nx, nz).y < 0.64f) return 0;
    return 1;
}

/* move (x,z) por (dx,dz) respeitando terreno e objetos */
static void move_body(float *x, float *z, float dx, float dz, float radius)
{
    float nx = *x + dx, nz = *z + dz;
    if (terrain_ok(*x, *z, nx, nz)) { *x = nx; *z = nz; }
    else if (terrain_ok(*x, *z, nx, *z)) *x = nx;
    else if (terrain_ok(*x, *z, *x, nz)) *z = nz;
    nx = *x; nz = *z;
    world_collide(&nx, &nz, radius);
    if (terrain_ok(*x, *z, nx, nz)) { *x = nx; *z = nz; }
}

static float turn_to(float cur, float target, float maxstep)
{
    float d = wrap_angle(target - cur);
    if (d > maxstep) d = maxstep;
    if (d < -maxstep) d = -maxstep;
    return wrap_angle(cur + d);
}

/* ------------------------------------------------------------------ */
/* iniciacao                                                           */
/* ------------------------------------------------------------------ */

static void add_enemy(int type, float x, float z, int boss)
{
    Enemy *e = &en[n_en++];
    memset(e, 0, sizeof(*e));
    e->type = type;
    e->alive = 1;
    e->boss = boss;
    e->x = e->homex = e->wx = x;
    e->z = e->homez = e->wz = z;
    e->y = world_height(x, z);
    e->yaw = rnd() * 6.28f;
    if (type == EN_WOLF) e->maxhp = 34.0f;
    else e->maxhp = boss ? 160.0f : 62.0f;
    e->hp = e->maxhp;
    e->wander_t = rnd() * 3.0f;
    skin_init(&e->sa, CLIP_IDLE);
    e->sa.t = rnd() * 2.0f;
    if (boss) cloth_setup(&e->cloth, 1.0f, 0.45f, 1, col(112, 28, 30));
    else cloth_setup(&e->cloth, 0.8f, 0.3f, 1, col(64, 58, 50));
}

static void reset_player(void)
{
    pl.x = START_X; pl.z = START_Z;
    pl.y = world_height(pl.x, pl.z);
    pl.yaw = 0.0f; pl.vy = 0.0f;
    pl.hp = pl.maxhp; pl.mp = pl.maxmp; pl.sp = pl.maxsp;
    pl.atk_t = pl.cast_t = pl.hurt = 0.0f;
    pl.combo = pl.combo_queued = pl.jumped = pl.atk_pending = 0;
    pl.hold_t = 0.0f;
    pl.air_t = pl.land_t = 0.0f;
    cam_yaw = 0.0f;
    cam_pitch = 0.08f;
    lock_t = -1;
    skin_init(&pl_sa, CLIP_IDLE);
    cloth_reset(&pl_cloth);
}

void game_init(void)
{
    world_init();
    {
        SkinLook l0;
        l0.skin = skin_vals[0];
        l0.hair = hcol_vals[0];
        skin_vu_prepare(&skin_hero_m, &l0);
        skin_vu_prepare(&skin_hero_f, &l0);
        skin_vu_prepare(&skin_elder, 0);
        skin_vu_prepare(&skin_draugr, 0);
    }

    memset(&pl, 0, sizeof(pl));
    pl.maxhp = 100; pl.maxmp = 60; pl.maxsp = 100;
    pl.level = 1; pl.potions = 3;
    reset_player();
    cam_dist = 3.4f;

    npc_x = VILLAGE_X - 1.0f;
    npc_z = VILLAGE_Z + 3.5f;
    npc_yaw = PI_F;
    skin_init(&npc_sa, CLIP_IDLE);
    cloth_setup(&npc_cloth, 1.15f, 0.3f, 0, col(70, 84, 60));
    cloth_setup(&pl_cloth, 0.95f, 0.35f, 0, col(128, 108, 82));

    n_en = 0;
    add_enemy(EN_WOLF, 66.0f, 62.0f, 0);
    add_enemy(EN_WOLF, 73.0f, 75.0f, 0);
    add_enemy(EN_WOLF, 79.0f, 58.0f, 0);
    add_enemy(EN_WOLF, 64.0f, 86.0f, 0);
    add_enemy(EN_WOLF, 85.0f, 70.0f, 0);
    add_enemy(EN_DRAUGR, RUIN_X - 6.0f, RUIN_Z + 7.0f, 0);
    add_enemy(EN_DRAUGR, RUIN_X + 6.0f, RUIN_Z - 6.0f, 0);
    add_enemy(EN_DRAUGR, RUIN_X + 4.0f, RUIN_Z + 7.0f, 0);
    add_enemy(EN_DRAUGR, RUIN_X - 1.0f, RUIN_Z + 1.0f, 1);

    chests[0].x = RUIN_X - 2.5f; chests[0].z = RUIN_Z + 2.5f; chests[0].yaw = 2.36f;
    chests[0].quest = 1;
    chests[1].x = 72.0f; chests[1].z = 100.0f; chests[1].yaw = 1.0f;
    chests[0].y = world_height(chests[0].x, chests[0].z);
    chests[1].y = world_height(chests[1].x, chests[1].z);

    quest = 0;
    state = ST_TITLE;
    gtime = 0.0f;
}

/* ------------------------------------------------------------------ */
/* missao e dialogos                                                   */
/* ------------------------------------------------------------------ */

static void dialog_start(int after)
{
    dlg_i = 0;
    dlg_after = after;
    state = ST_DIALOG;
    pl.yaw = atan2f(npc_x - pl.x, npc_z - pl.z);
    pl.move = 0.0f;
}

static void talk_npc(void)
{
    static char line[96];
    switch (quest) {
    case 0:
        dlg_lines[0] = "Viajante! Que bom ver um rosto novo\nem Pedrafria.";
        dlg_lines[1] = "Lobos famintos descem da floresta e\natacam nossos rebanhos.";
        dlg_lines[2] = "Cace três deles e eu lhe pago bem.\nEles rondam a mata a leste da vila.";
        dlg_n = 3; dialog_start(1);
        break;
    case 1:
        sprintf(line, "Ainda ouço os uivos... Faltam %d lobos.\nProcure na mata a leste.", 3 - wolves_killed);
        dlg_lines[0] = line;
        dlg_n = 1; dialog_start(0);
        break;
    case 2:
        dlg_lines[0] = "Você conseguiu! Tome estas moedas\ne duas poções.";
        dlg_lines[1] = "Mas há algo pior. Nas ruínas de\nValdrun, a nordeste, os mortos despertaram.";
        dlg_lines[2] = "Um Senhor Draugr guarda o Amuleto\nde Valdrun. Traga-o até mim.";
        dlg_n = 3; dialog_start(3);
        break;
    case 3:
        dlg_lines[0] = "As ruínas ficam a nordeste.\nSiga a trilha de terra, e cuidado.";
        dlg_n = 1; dialog_start(0);
        break;
    case 4:
        dlg_lines[0] = "O Amuleto de Valdrun! Agora os mortos\nvoltarão a dormir.";
        sprintf(line, "Pedrafria lhe deve a vida, %s.\nAceite esta recompensa.", heroi());
        dlg_lines[1] = line;
        dlg_n = 2; dialog_start(5);
        break;
    default:
        sprintf(line, "Volte sempre, %s.\nAs portas de Pedrafria estão abertas.", heroi());
        dlg_lines[0] = line;
        dlg_n = 1; dialog_start(0);
        break;
    }
}

static void gain_xp(int amount)
{
    char buf[48];
    pl.xp += amount;
    sprintf(buf, "+%d XP", amount);
    msg_push(buf);
    while (pl.xp >= pl.level * 60) {
        pl.xp -= pl.level * 60;
        pl.level++;
        pl.maxhp += 15; pl.maxmp += 10; pl.maxsp += 10;
        pl.hp = pl.maxhp; pl.mp = pl.maxmp; pl.sp = pl.maxsp;
        sprintf(buf, "SUBIU PARA O NÍVEL %d!", pl.level);
        notice_show(buf);
    }
}

static void dialog_finished(void)
{
    state = ST_PLAY;
    switch (dlg_after) {
    case 1:
        quest = 1;
        notice_show("NOVA MISSÃO: LOBOS DA MATA");
        if (wolves_killed >= 3) quest = 2;
        break;
    case 3:
        pl.gold += 50; pl.potions += 2;
        msg_push("+50 OURO, +2 POÇÕES");
        quest = 3;
        notice_show("NOVA MISSÃO: O AMULETO DE VALDRUN");
        break;
    case 5:
        pl.gold += 150;
        msg_push("+150 OURO");
        gain_xp(100);
        quest = 5;
        state = ST_END;
        break;
    default: break;
    }
}

static const char *objective(void)
{
    static char buf[64];
    switch (quest) {
    case 0: return "FALE COM BJORN NA VILA";
    case 1: sprintf(buf, "CACE OS LOBOS (%d/3)", wolves_killed); return buf;
    case 2: return "VOLTE E FALE COM BJORN";
    case 3: return boss_dead ? "PEGUE O AMULETO NO BAÚ" : "DERROTE O SENHOR DRAUGR";
    case 4: return "LEVE O AMULETO A BJORN";
    default: return "MISSÃO CONCLUÍDA";
    }
}

static int objective_pos(float *x, float *z)
{
    int i, best = -1;
    float bd = 1e9f;
    switch (quest) {
    case 0: case 2: case 4: *x = npc_x; *z = npc_z; return 1;
    case 1:
        for (i = 0; i < n_en; i++)
            if (en[i].alive && en[i].type == EN_WOLF) {
                float d = dist2d(pl.x, pl.z, en[i].x, en[i].z);
                if (d < bd) { bd = d; best = i; }
            }
        if (best < 0) return 0;
        *x = en[best].x; *z = en[best].z; return 1;
    case 3: *x = chests[0].x; *z = chests[0].z; return 1;
    default: return 0;
    }
}

/* ------------------------------------------------------------------ */
/* combate                                                             */
/* ------------------------------------------------------------------ */

static void enemy_damage(Enemy *e, float dmg, float kx, float kz)
{
    char buf[48];
    if (!e->alive) return;
    e->hp -= dmg;
    e->hurt = 0.25f;
    if (e->type == EN_DRAUGR && e->hp - 0.0f > 0.0f && e->atk_anim <= 0.0f) skin_play(&e->sa, CLIP_HIT, 1, 1.3f);
    e->aggro = 1;
    move_body(&e->x, &e->z, kx, kz, 0.5f);
    spawn_particles(v3(e->x, e->y + 0.9f, e->z), 6, col(170, 30, 30), 4.0f);
    if (e->hp > 0.0f) return;

    e->alive = 0;
    if (e->type == EN_DRAUGR) skin_play(&e->sa, CLIP_DEATH, 1, 1.0f);
    e->dead_t = 0.0f;
    if (e->type == EN_WOLF) {
        int g = 5 + (int)(rnd() * 8.0f);
        pl.gold += g;
        sprintf(buf, "LOBO ABATIDO  +%d OURO", g);
        msg_push(buf);
        if (quest == 1) {
            wolves_killed++;
            if (wolves_killed >= 3) { quest = 2; notice_show("LOBOS ABATIDOS! VOLTE A BJORN"); }
        } else if (quest == 0) {
            wolves_killed++;
            if (wolves_killed > 3) wolves_killed = 3;
        }
        gain_xp(20);
    } else if (e->boss) {
        boss_dead = 1;
        notice_show("SENHOR DRAUGR DERROTADO!");
        gain_xp(90);
    } else {
        msg_push("DRAUGR DESTRUÍDO");
        gain_xp(35);
    }
}

static void player_damage(float dmg)
{
    if (pl.hurt > 0.0f || state != ST_PLAY) return;
    pl.hp -= dmg;
    pl.hurt = 0.35f;
    if (pl.move < 0.2f && pl.atk_t <= 0.0f && pl.cast_t <= 0.0f) skin_play(&pl_sa, CLIP_HIT, 1, 1.2f);
    spawn_particles(v3(pl.x, pl.y + 1.0f, pl.z), 5, col(170, 30, 30), 3.5f);
    if (pl.hp <= 0.0f) {
        pl.hp = 0.0f;
        state = ST_DEAD;
        skin_play(&pl_sa, CLIP_DEATH, 1, 1.0f);
    }
}

static void sword_hit(void)
{
    int i;
    float fx = sinf(pl.yaw), fz = cosf(pl.yaw);
    static const float mult[4] = { 1.0f, 1.1f, 1.25f, 2.4f };
    float dmg = (14.0f + (float)pl.level * 3.0f) * mult[pl.combo & 3];
    float push = pl.combo == ATK_POWER ? 1.6f : pl.combo == 2 ? 0.9f : 0.6f;
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float dx = e->x - pl.x, dz = e->z - pl.z, d = sqrtf(dx * dx + dz * dz);
        float reach = e->boss ? 3.0f : 2.5f;
        if (!e->alive || d > reach) continue;
        if (d > 0.3f && (dx * fx + dz * fz) / d < 0.35f) continue;
        enemy_damage(e, dmg, fx * push, fz * push);
        spawn_particles(v3(e->x, e->y + 1.0f, e->z), 4, col(255, 230, 160), 5.0f);
    }
}

/* sequencia de 3 golpes: direita->esquerda, revés esquerda->direita e corte pesado na diagonal */
/* golpes: 0..2 = sequencia leve (direita->esquerda, reves, diagonal), 3 = golpe forte.
   Os leves nao gastam vigor; o forte gasta. */
static void start_attack(int k)
{
    static const int clip[4] = { CLIP_ATTACK, CLIP_ATTACK2, CLIP_ATTACK3, CLIP_POWER };
    static const float len[4] = { 0.80f, 0.78f, 0.90f, 1.25f };   /* duracao do golpe em segundos */
    static const float src[4] = { 0.86f, 0.84f, 0.96f, 1.40f };   /* duracao do clipe */
    static const float hit[4] = { 0.25f, 0.23f, 0.27f, 0.47f };   /* quando a lamina passa na frente */
    static const float chain[4] = { 0.43f, 0.42f, 0.49f, 9.0f };  /* quando emenda o proximo (pose casada) */
    pl.combo_queued = 0;
    if (k == ATK_POWER) {
        if (pl.sp < POWER_COST) { msg_push("SEM VIGOR PARA GOLPE FORTE"); k = 0; }
        else pl.sp -= POWER_COST;
    }
    pl.combo = k;
    pl.atk_len = pl.atk_t = len[k];
    pl.atk_hit = hit[k];
    pl.atk_chain = chain[k];
    pl.hit_done = 0;
    skin_play(&pl_sa, clip[k], 1, src[k] / len[k]);
    if (lock_t >= 0 && en[lock_t].alive)
        pl.yaw = atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z);
}

/* toque = golpe leve, segurar = golpe forte; durante um golpe o pedido fica guardado para emendar */
static void attack_request(int power)
{
    float el = pl.atk_len - pl.atk_t;
    if (pl.cast_t > 0.0f) return;
    if (pl.atk_t <= 0.0f) { start_attack(power ? ATK_POWER : 0); return; }
    if (pl.combo != ATK_POWER && el < pl.atk_chain + 0.28f) {
        pl.combo_queued = power ? 2 : 1;
        if (el >= pl.atk_chain) start_attack(power ? ATK_POWER : (pl.combo + 1) % 3);
    } else if (el > pl.atk_len * 0.7f) start_attack(power ? ATK_POWER : 0);
}

static void cast_fireball(void)
{
    int i, k, best = -1;
    float dx = sinf(pl.yaw), dz = cosf(pl.yaw), bd = 1e9f, dy = 0.0f;
    V3 start = v3(pl.x + dx * 0.6f, pl.y + 1.3f, pl.z + dz * 0.6f);
    for (i = 0; i < MAX_FB; i++) if (!fb[i].active) break;
    if (i == MAX_FB) return;
    /* mira assistida: inimigo mais proximo dentro de um cone a frente */
    for (k = 0; k < n_en; k++) {
        float ex = en[k].x - pl.x, ez = en[k].z - pl.z, d = sqrtf(ex * ex + ez * ez);
        if (!en[k].alive || d > 26.0f || d < 0.5f) continue;
        if ((ex * dx + ez * dz) / d < 0.85f) continue;
        if (d < bd) { bd = d; best = k; }
    }
    if (lock_t >= 0 && en[lock_t].alive) best = lock_t;
    if (best >= 0) {
        V3 t = v3(en[best].x, en[best].y + 0.7f, en[best].z);
        V3 dir = v3norm(v3sub(t, start));
        dx = dir.x; dy = dir.y; dz = dir.z;
    }
    fb[i].active = 1;
    fb[i].p = start;
    fb[i].v = v3(dx * 19.0f, dy * 19.0f, dz * 19.0f);
    fb[i].life = 1.6f;
}

/* ------------------------------------------------------------------ */
/* atualizacao                                                         */
/* ------------------------------------------------------------------ */

static float target_height(const Enemy *e)
{
    return e->type == EN_WOLF ? 0.65f : (e->boss ? 1.65f : 1.25f);
}

/* escolhe alvo: dir 0 = melhor a frente; +1/-1 = proximo a direita/esquerda do atual */
static int pick_target(int cur, int dir)
{
    int i, best = -1;
    float bs = 1e9f, ca = 0.0f;
    if (cur >= 0) ca = wrap_angle(atan2f(en[cur].x - pl.x, en[cur].z - pl.z) - cam_yaw);
    for (i = 0; i < n_en; i++) {
        float dx = en[i].x - pl.x, dz = en[i].z - pl.z, d = sqrtf(dx * dx + dz * dz);
        float a = wrap_angle(atan2f(dx, dz) - cam_yaw), sc;
        if (!en[i].alive || i == cur || d > 22.0f) continue;
        if (dir == 0) {
            if (fabsf(a) > 1.2f) continue;
            sc = fabsf(a) * 8.0f + d;
        } else {
            float rel = wrap_angle(a - ca);       /* angulo negativo = a direita na tela */
            if (dir > 0 && rel >= -0.01f) continue;
            if (dir < 0 && rel <= 0.01f) continue;
            sc = fabsf(rel) * 8.0f + d * 0.2f;
        }
        if (sc < bs) { bs = sc; best = i; }
    }
    return best;
}

static void update_lock(const Input *in, unsigned pressed, float dt)
{
    if (pressed & (BTN_R3 | BTN_SELECT)) {
        if (lock_t >= 0) lock_t = -1;
        else {
            lock_t = pick_target(-1, 0);
            if (lock_t < 0) { cam_yaw = pl.yaw; cam_pitch = 0.2f; }   /* sem alvo: centraliza a camera */
        }
    }
    if (lock_t < 0) return;
    if (!en[lock_t].alive) { lock_t = pick_target(-1, 0); if (lock_t < 0) return; }
    if (dist2d(pl.x, pl.z, en[lock_t].x, en[lock_t].z) > 28.0f) { lock_t = -1; return; }

    /* trocar de alvo com o analogico direito (movimento rapido) ou L2/R2 */
    if (lock_flick > 0.0f) lock_flick -= dt;
    if (fabsf(in->rx) < 0.3f) lock_flick = 0.0f;
    if (fabsf(in->rx) > 0.75f && lock_flick <= 0.0f) {
        int nt = pick_target(lock_t, in->rx > 0 ? 1 : -1);
        if (nt >= 0) lock_t = nt;
        lock_flick = 10.0f;
    }
    if (pressed & (BTN_L2 | BTN_R2)) {
        int nt = pick_target(lock_t, (pressed & BTN_R2) ? 1 : -1);
        if (nt >= 0) lock_t = nt;
    }
    {
        const Enemy *e = &en[lock_t];
        float d = dist2d(pl.x, pl.z, e->x, e->z);
        float want = atan2f(e->x - pl.x, e->z - pl.z);
        cam_yaw = turn_to(cam_yaw, want, 5.0f * dt);
        cam_pitch = lerpf(cam_pitch, clampf(0.16f + atan2f(pl.y + 1.4f - (e->y + target_height(e)), d + 3.0f), 0.0f, 0.6f),
                          clampf(4.0f * dt, 0.0f, 1.0f));
    }
}

static void update_player(const Input *in, unsigned pressed, float dt)
{
    float mx = in->lx, mz = -in->ly, len, speed;
    float fx = sinf(cam_yaw), fz = cosf(cam_yaw);
    float rx = -cosf(cam_yaw), rz = sinf(cam_yaw);
    float wx, wz, gh;

    if (in->buttons & BTN_UP) mz = 1.0f;
    if (in->buttons & BTN_DOWN) mz = -1.0f;
    if (in->buttons & BTN_LEFT) mx = -1.0f;
    if (in->buttons & BTN_RIGHT) mx = 1.0f;

    /* camera */
    if (pressed & BTN_L3) cam_mode ^= 1;
    update_lock(in, pressed, dt);
    if (lock_t < 0) {
        cam_yaw = wrap_angle(cam_yaw + in->rx * 2.6f * dt);
        if (in->buttons & BTN_L2) cam_yaw = wrap_angle(cam_yaw - 2.2f * dt);
        if (in->buttons & BTN_R2) cam_yaw = wrap_angle(cam_yaw + 2.2f * dt);
        cam_pitch = clampf(cam_pitch + in->ry * 1.6f * dt, -0.3f, 0.9f);
    }
    fx = sinf(cam_yaw); fz = cosf(cam_yaw);
    rx = -cosf(cam_yaw); rz = sinf(cam_yaw);

    wx = fx * mz + rx * mx;
    wz = fz * mz + rz * mx;
    len = sqrtf(wx * wx + wz * wz);
    if (len > 1.0f) { wx /= len; wz /= len; len = 1.0f; }

    pl.sprinting = (in->buttons & BTN_R1) && len > 0.2f && pl.sp > 1.0f;
    speed = pl.sprinting ? 9.0f : 5.2f;
    if (pl.atk_t > 0.0f || pl.cast_t > 0.0f) speed *= 0.45f;
    if (pl.y < W_WATER - 0.2f) speed *= 0.6f;

    if (len > 0.05f) {
        if (lock_t >= 0 && !pl.sprinting)
            pl.yaw = turn_to(pl.yaw, atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z), 12.0f * dt);
        else pl.yaw = turn_to(pl.yaw, atan2f(wx, wz), 10.0f * dt);
        move_body(&pl.x, &pl.z, wx * speed * dt, wz * speed * dt, 0.45f);
        pl.anim += speed * dt * 1.6f;
    }
    pl.move = lerpf(pl.move, len, clampf(10.0f * dt, 0.0f, 1.0f));

    /* pulo e gravidade */
    gh = world_height(pl.x, pl.z);
    if ((pressed & BTN_CROSS) && pl.onground) {
        pl.vy = 7.0f; pl.onground = 0; pl.jumped = 1; pl.air_t = 0.0f; pl.land_t = 0.0f;
        if (pl.atk_t <= 0.0f && pl.cast_t <= 0.0f) skin_play(&pl_sa, CLIP_JUMP, 1, 1.0f);
    }
    pl.vy -= 20.0f * dt;
    pl.y += pl.vy * dt;
    if (pl.y <= gh) {
        if (!pl.onground && (pl.jumped || pl.air_t > 0.35f)) pl.land_t = 0.32f;   /* aterrissou */
        pl.y = gh; pl.vy = 0.0f; pl.onground = 1; pl.jumped = 0; pl.air_t = 0.0f;
    } else if (pl.y > gh + 0.05f) pl.onground = 0;
    if (!pl.onground) pl.air_t += dt;
    if (pl.land_t > 0.0f) pl.land_t -= dt;

    /* vigor */
    if (pl.sprinting) pl.sp -= 24.0f * dt;
    else pl.sp += (pl.atk_t <= 0.0f ? 18.0f : 7.0f) * dt;
    pl.mp += 4.0f * dt;
    pl.hp += 0.8f * dt;
    pl.sp = clampf(pl.sp, 0.0f, pl.maxsp);
    pl.mp = clampf(pl.mp, 0.0f, pl.maxmp);
    pl.hp = clampf(pl.hp, 0.0f, pl.maxhp);

    /* espada */
    if (pressed & BTN_SQUARE) { pl.atk_pending = 1; pl.hold_t = 0.0f; }
    if (pl.atk_pending) {
        if (in->buttons & BTN_SQUARE) {
            pl.hold_t += dt;
            if (pl.hold_t >= HOLD_POWER) { pl.atk_pending = 0; attack_request(1); }
        } else { pl.atk_pending = 0; attack_request(0); }
    }
    if (pl.atk_t > 0.0f) {
        float el;
        pl.atk_t -= dt;
        el = pl.atk_len - pl.atk_t;
        if (!pl.hit_done && el >= pl.atk_hit) { pl.hit_done = 1; sword_hit(); }
        if (pl.combo_queued && el >= pl.atk_chain)
            start_attack(pl.combo_queued == 2 ? ATK_POWER : (pl.combo + 1) % 3);
        if (pl.atk_t <= 0.0f) { pl.combo = 0; pl.combo_queued = 0; }
    }

    /* magia */
    if ((pressed & BTN_TRIANGLE) && pl.cast_t <= 0.0f && pl.atk_t <= 0.0f) {
        if (pl.mp >= 20.0f) {
            pl.mp -= 20.0f;
            pl.cast_t = 0.5f;
            skin_play(&pl_sa, CLIP_CAST, 1, 1.0f);
            cast_fireball();
        } else msg_push("MAGIA INSUFICIENTE");
    }
    if (pl.cast_t > 0.0f) pl.cast_t -= dt;

    /* pocao */
    if (pressed & BTN_L1) {
        if (pl.potions > 0 && pl.hp < pl.maxhp) {
            pl.potions--;
            pl.hp = clampf(pl.hp + 50.0f, 0.0f, pl.maxhp);
            msg_push("POÇÃO DE CURA: +50 VIDA");
            spawn_particles(v3(pl.x, pl.y + 1.2f, pl.z), 8, col(240, 80, 90), 2.5f);
        } else if (pl.potions == 0) msg_push("SEM POÇÕES");
    }

    if (pl.hurt > 0.0f) pl.hurt -= dt;
    /* parado com alvo travado: continua de frente para ele */
    if (lock_t >= 0 && len <= 0.05f)
        pl.yaw = turn_to(pl.yaw, atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z), 10.0f * dt);
}

static void update_enemies(float dt)
{
    int i, j;
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float dx, dz, d, spd, range, aggro_r, dmg, cd;
        int wolf = e->type == EN_WOLF;

        if (!e->alive) { e->dead_t += dt; continue; }
        if (e->hurt > 0.0f) e->hurt -= dt;
        if (e->atk_cd > 0.0f) e->atk_cd -= dt;
        if (e->atk_anim > 0.0f) e->atk_anim -= dt;

        dx = pl.x - e->x; dz = pl.z - e->z;
        d = sqrtf(dx * dx + dz * dz);
        spd = wolf ? 6.4f : (e->boss ? 3.1f : 3.4f);
        range = wolf ? 1.7f : (e->boss ? 2.4f : 2.0f);
        aggro_r = wolf ? 15.0f : 12.0f;
        dmg = wolf ? 7.0f : (e->boss ? 18.0f : 11.0f);
        cd = wolf ? 1.1f : (e->boss ? 1.7f : 1.4f);

        if (state == ST_PLAY && d < aggro_r) e->aggro = 1;
        if (state != ST_PLAY && state != ST_DIALOG) e->aggro = 0;
        if (dist2d(e->x, e->z, e->homex, e->homez) > 34.0f) e->aggro = 0;
        if (d > aggro_r * 2.2f) e->aggro = 0;

        e->move = 0.0f;
        if (e->aggro && state == ST_PLAY) {
            e->yaw = turn_to(e->yaw, atan2f(dx, dz), 7.0f * dt);
            if (d > range * 0.85f) {
                move_body(&e->x, &e->z, dx / d * spd * dt, dz / d * spd * dt, wolf ? 0.5f : 0.45f);
                e->move = 1.0f;
            } else if (e->atk_cd <= 0.0f) {
                e->atk_cd = cd;
                e->atk_anim = wolf ? 0.35f : 0.9f;
                e->pending = 1;
            }
        } else {
            /* vagar perto de casa */
            e->wander_t -= dt;
            if (e->wander_t <= 0.0f) {
                e->wander_t = 2.0f + rnd() * 4.0f;
                e->wx = e->homex + (rnd() - 0.5f) * 10.0f;
                e->wz = e->homez + (rnd() - 0.5f) * 10.0f;
                if (!wolf) { e->wx = e->homex; e->wz = e->homez; }
            }
            dx = e->wx - e->x; dz = e->wz - e->z;
            d = sqrtf(dx * dx + dz * dz);
            if (d > 0.6f) {
                float s = wolf ? 2.0f : 1.4f;
                e->yaw = turn_to(e->yaw, atan2f(dx, dz), 3.0f * dt);
                move_body(&e->x, &e->z, dx / d * s * dt, dz / d * s * dt, 0.5f);
                e->move = 0.4f;
            }
        }
        e->anim += e->move * dt * (wolf ? 12.0f : 6.0f);

        /* o golpe acerta no meio da animacao, se o jogador ainda estiver perto */
        if (e->pending && e->atk_anim < (wolf ? 0.18f : 0.45f)) {
            e->pending = 0;
            if (dist2d(pl.x, pl.z, e->x, e->z) < range * 1.35f && state == ST_PLAY) player_damage(dmg);
        }

        /* separacao entre inimigos e do jogador */
        for (j = 0; j < n_en; j++) {
            float sx, sz, sd;
            if (j == i || !en[j].alive) continue;
            sx = e->x - en[j].x; sz = e->z - en[j].z;
            sd = sqrtf(sx * sx + sz * sz);
            if (sd < 1.0f && sd > 0.001f) { e->x += sx / sd * (1.0f - sd) * 0.5f; e->z += sz / sd * (1.0f - sd) * 0.5f; }
        }
        {
            float sx = e->x - pl.x, sz = e->z - pl.z, sd = sqrtf(sx * sx + sz * sz);
            float minr = e->boss ? 1.3f : 0.95f;
            if (sd < minr && sd > 0.001f) { e->x += sx / sd * (minr - sd); e->z += sz / sd * (minr - sd); }
        }
        e->y = world_height(e->x, e->z);
    }
}

static void update_projectiles(float dt)
{
    int i, k;
    for (i = 0; i < MAX_FB; i++) {
        Fireball *f = &fb[i];
        if (!f->active) continue;
        f->p = v3add(f->p, v3scale(f->v, dt));
        f->life -= dt;
        if (rnd() < 0.5f) spawn_particles(f->p, 1, col(255, 150, 40), 1.0f);
        for (k = 0; k < n_en; k++) {
            Enemy *e = &en[k];
            float r = e->boss ? 1.4f : 1.0f;
            if (!e->alive) continue;
            if (dist2d(f->p.x, f->p.z, e->x, e->z) < r && f->p.y > e->y - 0.2f && f->p.y < e->y + 2.4f) {
                enemy_damage(e, 28.0f + (float)pl.level * 4.0f, f->v.x * 0.03f, f->v.z * 0.03f);
                f->life = 0.0f;
                break;
            }
        }
        if (f->p.y < world_height(f->p.x, f->p.z)) f->life = 0.0f;
        if (f->life <= 0.0f) {
            f->active = 0;
            spawn_particles(f->p, 10, col(255, 170, 50), 6.0f);
        }
    }
    for (i = 0; i < MAX_PT; i++) {
        Particle *p = &pt[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->v.y -= 9.0f * dt;
        p->p = v3add(p->p, v3scale(p->v, dt));
    }
}

static int near_npc(void) { return dist2d(pl.x, pl.z, npc_x, npc_z) < 2.8f; }

static int near_chest(void)
{
    int i;
    for (i = 0; i < 2; i++)
        if (!chests[i].opened && dist2d(pl.x, pl.z, chests[i].x, chests[i].z) < 2.4f) return i;
    return -1;
}

static void open_chest(int i)
{
    Chest *c = &chests[i];
    if (c->quest) {
        if (!boss_dead) { msg_push("UM PODER SOMBRIO SELA ESTE BAÚ"); return; }
        c->opened = 1;
        has_amulet = 1;
        pl.gold += 100; pl.potions += 2;
        msg_push("+100 OURO, +2 POÇÕES");
        notice_show("AMULETO DE VALDRUN OBTIDO");
        if (quest == 3) quest = 4;
    } else {
        c->opened = 1;
        pl.gold += 60; pl.potions += 3;
        msg_push("BAÚ ESCONDIDO: +60 OURO, +3 POÇÕES");
    }
    spawn_particles(v3(c->x, c->y + 0.8f, c->z), 10, col(255, 220, 90), 3.0f);
}

static void update_cloth(float dt)
{
    V3 anc[ANC_COUNT];
    int i;
    if (state != ST_TITLE) {
        skin_anchors(hero_model(), &pl_sa, v3(pl.x, pl.y, pl.z), pl.yaw, 1.0f, anc);
        cloth_update(&pl_cloth, anc, pl.yaw, 1.0f, dt, gtime);
    }
    if (dist2d(pl.x, pl.z, npc_x, npc_z) < 40.0f || state == ST_TITLE) {
        skin_anchors(&skin_elder, &npc_sa, v3(npc_x, world_height(npc_x, npc_z), npc_z), npc_yaw, 1.0f, anc);
        cloth_update(&npc_cloth, anc, npc_yaw, 1.0f, dt, gtime + 3.0f);
    } else cloth_reset(&npc_cloth);
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float sc = e->boss ? 1.3f : 1.0f;
        if (e->type != EN_DRAUGR) continue;
        if ((!e->alive && e->dead_t > 3.5f) || dist2d(pl.x, pl.z, e->x, e->z) > 40.0f) { cloth_reset(&e->cloth); continue; }
        skin_anchors(&skin_draugr, &e->sa, v3(e->x, e->y, e->z), e->yaw, sc, anc);
        cloth_update(&e->cloth, anc, e->yaw, sc, dt, gtime + (float)i);
    }
}

static void animate(float dt)
{
    int i;
    /* heroi */
    if (state == ST_DEAD) {
        if (pl_sa.clip != CLIP_DEATH) skin_play(&pl_sa, CLIP_DEATH, 1, 1.0f);
    } else if (pl.atk_t > 0.0f || pl.cast_t > 0.0f) {
        /* clipe ja iniciado no golpe */
    } else if (pl_sa.clip == CLIP_HIT && !skin_finished(&pl_sa, hero_model()) && pl.move < 0.2f) {
    } else if (!pl.onground && (pl.jumped || pl.air_t > 0.35f)) {
        /* no ar: impulso e depois queda */
        if (pl_sa.clip == CLIP_JUMP && !skin_finished(&pl_sa, hero_model())) {}
        else skin_play(&pl_sa, CLIP_FALL, 0, 1.0f);
    } else if (pl.land_t > 0.0f && pl.move < 0.3f) {
        if (pl_sa.clip != CLIP_LAND) skin_play(&pl_sa, CLIP_LAND, 1, 2.2f);
    } else if (pl.move > 0.15f && state == ST_PLAY) {
        if (pl.sprinting) skin_play(&pl_sa, CLIP_SPRINT, 0, 1.0f);
        else if (pl.move > 0.6f) skin_play(&pl_sa, CLIP_RUN, 0, 1.0f);
        else skin_play(&pl_sa, CLIP_WALK, 0, 0.7f + pl.move);
    } else skin_play(&pl_sa, CLIP_IDLE, 0, 1.0f);
    skin_update(&pl_sa, hero_model(), dt);

    skin_play(&npc_sa, state == ST_DIALOG ? CLIP_TALK : CLIP_IDLE, 0, 1.0f);
    skin_update(&npc_sa, &skin_elder, dt);

    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        if (e->type != EN_DRAUGR) continue;
        if (e->alive) {
            if (e->atk_anim > 0.0f) {
                if (e->sa.clip != CLIP_ATTACK && e->sa.clip != CLIP_ATTACK2)
                {
                    int alt = (i & 1) ^ ((int)(e->x * 2.0f) & 1);
                    skin_play(&e->sa, alt ? CLIP_ATTACK2 : CLIP_ATTACK, 1, (alt ? 0.78f : 1.53f) / 0.9f);
                }
            } else if (e->sa.clip == CLIP_HIT && !skin_finished(&e->sa, &skin_draugr)) {
            } else if (e->move > 0.5f) skin_play(&e->sa, CLIP_WALK, 0, e->boss ? 0.95f : 1.05f);
            else if (e->move > 0.05f) skin_play(&e->sa, CLIP_WALK, 0, 0.7f);
            else skin_play(&e->sa, CLIP_IDLE, 0, 1.0f);
        }
        skin_update(&e->sa, &skin_draugr, dt);
    }
}

/* ---------- tela de criacao de personagem ---------- */
static void update_create(const Input *in, unsigned pressed, float dt)
{
    int up = (pressed & BTN_UP) || (in->ly < -0.6f && prev_ly >= -0.6f);
    int down = (pressed & BTN_DOWN) || (in->ly > 0.6f && prev_ly <= 0.6f);
    int left = (pressed & BTN_LEFT) || (in->lx < -0.6f && prev_lx >= -0.6f);
    int right = (pressed & BTN_RIGHT) || (in->lx > 0.6f && prev_lx <= 0.6f);
    int d = right ? 1 : (left ? -1 : 0);
    prev_lx = in->lx; prev_ly = in->ly;

    if (down) { create_row = (create_row + 1) % 6; if (create_row == 4 && hero_sex) create_row = 5; }
    if (up) { create_row = (create_row + 5) % 6; if (create_row == 4 && hero_sex) create_row = 3; }
    if (d) {
        switch (create_row) {
        case 0: hero_sex ^= 1; break;
        case 1: hero_hair = (hero_hair + 4 + d) % 4; break;
        case 2: hero_hcol = (hero_hcol + 6 + d) % 6; break;
        case 3: hero_skin = (hero_skin + 4 + d) % 4; break;
        case 4: hero_beard ^= 1; break;
        default: break;
        }
    }
    /* girar a previa: analogico direito ou L2/R2; sozinho gira devagar */
    if (fabsf(in->rx) > 0.1f || (in->buttons & (BTN_L2 | BTN_R2))) {
        preview_yaw += in->rx * 2.5f * dt;
        if (in->buttons & BTN_L2) preview_yaw -= 2.0f * dt;
        if (in->buttons & BTN_R2) preview_yaw += 2.0f * dt;
    } else preview_yaw += 0.35f * dt;
    pl.yaw = preview_yaw;

    if ((pressed & BTN_START) || ((pressed & BTN_CROSS) && create_row == 5)) {
        state = ST_PLAY;
        pl.yaw = 0.0f;
        cam_yaw = 0.0f;
        cam_pitch = 0.2f;
        notice_show("PEDRAFRIA");
    }
}

void game_update(const Input *in, float dt)
{
    unsigned pressed = in->buttons & ~prev_buttons;
    int i;
    prev_buttons = in->buttons;
    gtime += dt;
    if (dt > 0.0f) fps_avg = fps_avg * 0.93f + 0.07f * (1.0f / dt);
    if (state == ST_DIALOG) dlg_blend = clampf(dlg_blend + dt / 0.8f, 0.0f, 1.0f);
    else dlg_blend = clampf(dlg_blend - dt / 0.6f, 0.0f, 1.0f);
    if (dlg_blend > 0.0f) {
        /* ponto entre os olhos do NPC, suavizado para acompanhar a cabeca sem tremer */
        V3 o = v3(npc_x, world_height(npc_x, npc_z), npc_z);
        V3 a = skin_anchor(&skin_elder, &npc_sa, ANC_EYE_R, o, npc_yaw, 1.0f);
        V3 b = skin_anchor(&skin_elder, &npc_sa, ANC_EYE_L, o, npc_yaw, 1.0f);
        V3 e = v3scale(v3add(a, b), 0.5f);
        if (!dlg_eye_ok) { dlg_eye = e; dlg_eye_ok = 1; }
        else dlg_eye = v3add(dlg_eye, v3scale(v3sub(e, dlg_eye), clampf(5.0f * dt, 0.0f, 1.0f)));
    } else dlg_eye_ok = 0;
    animate(dt);
    update_cloth(dt);

    for (i = 0; i < MAX_MSG; i++) if (msg_t[i] > 0.0f) msg_t[i] -= dt;
    if (notice_t > 0.0f) notice_t -= dt;

    switch (state) {
    case ST_TITLE:
        cam_yaw = wrap_angle(cam_yaw + 0.12f * dt);
        if (pressed & (BTN_START | BTN_CROSS)) {
            state = ST_CREATE;
            create_row = 0;
        }
        update_projectiles(dt);
        return;
    case ST_CREATE:
        update_create(in, pressed, dt);
        return;
    case ST_PAUSE:
        if (pressed & (BTN_START | BTN_CIRCLE)) state = ST_PLAY;
        if (pressed & BTN_TRIANGLE) show_perf ^= 1;
        if ((pressed & BTN_SQUARE) && vu1_ready()) vu1_set_enabled(!vu1_enabled());
        return;
    case ST_DIALOG:
        if (pressed & (BTN_CROSS | BTN_CIRCLE)) {
            dlg_i++;
            if (dlg_i >= dlg_n) dialog_finished();
        }
        npc_yaw = turn_to(npc_yaw, atan2f(pl.x - npc_x, pl.z - npc_z), 4.0f * dt);
        update_projectiles(dt);
        return;
    case ST_DEAD:
        update_projectiles(dt);
        update_enemies(dt);
        if (pressed & (BTN_CROSS | BTN_START)) {
            reset_player();
            for (i = 0; i < n_en; i++) {
                en[i].aggro = 0;
                if (en[i].alive) en[i].hp = en[i].maxhp;
            }
            state = ST_PLAY;
            msg_push("VOCÊ DESPERTA NA VILA");
        }
        return;
    case ST_END:
        if (pressed & (BTN_CROSS | BTN_START)) { state = ST_PLAY; }
        return;
    default: break;
    }

    if (pressed & BTN_START) { state = ST_PAUSE; return; }

    update_player(in, pressed, dt);
    if (state != ST_PLAY) return;

    if (pressed & BTN_CIRCLE) {
        int c = near_chest();
        if (near_npc()) { talk_npc(); return; }
        if (c >= 0) open_chest(c);
    }

    /* NPC olha para o jogador quando perto */
    if (dist2d(pl.x, pl.z, npc_x, npc_z) < 7.0f)
        npc_yaw = turn_to(npc_yaw, atan2f(pl.x - npc_x, pl.z - npc_z), 3.0f * dt);

    update_enemies(dt);
    update_projectiles(dt);
}

/* ------------------------------------------------------------------ */
/* desenho de personagens                                              */
/* ------------------------------------------------------------------ */

static void draw_player(void)
{
    V3 o = v3(pl.x, pl.y, pl.z);
    SkinLook look = hero_look();
    skin_draw(hero_model(), &pl_sa, o, pl.yaw, 1.0f, col(255, 60, 50), pl.hurt > 0.0f ? 0.5f : 0.0f,
              hero_parts(), &look);
    cloth_draw(&pl_cloth, col(255, 60, 50), pl.hurt > 0.0f ? 0.5f : 0.0f);
    if (pl.cast_t > 0.0f) {
        V3 h = skin_anchor(hero_model(), &pl_sa, 2, o, pl.yaw, 1.0f);
        r_box(v3(h.x, h.y - 0.13f, h.z), 0.13f, 0.13f, 0.26f, gtime * 9.0f, col(255, 150, 40), RF_EMISSIVE);
        r_box(v3(h.x, h.y - 0.08f, h.z), 0.08f, 0.08f, 0.16f, -gtime * 11.0f, col(255, 235, 140), RF_EMISSIVE);
    }
}

static void draw_npc(void)
{
    V3 o = v3(npc_x, world_height(npc_x, npc_z), npc_z);
    if (!r_sphere_visible(v3(o.x, o.y + 1.0f, o.z), 1.5f)) return;
    skin_draw(&skin_elder, &npc_sa, o, npc_yaw, 1.0f, col(0, 0, 0), 0.0f, SKIN_ALL_PARTS, 0);
    cloth_draw(&npc_cloth, col(0, 0, 0), 0.0f);
}

static void draw_enemies(void)
{
    int i, k;
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        V3 o = v3(e->x, e->y, e->z);
        float sc = e->boss ? 1.3f : 1.0f;
        if (!e->alive) {
            if (e->dead_t > 3.5f) continue;
            if (e->dead_t > 2.0f) o.y -= (e->dead_t - 2.0f) * 0.8f;
        }
        if (!r_sphere_visible(v3(o.x, o.y + 1.0f, o.z), e->boss ? 2.2f : 1.5f)) continue;
        if (e->type == EN_WOLF) {
            Pose p;
            p.walk = e->anim; p.move = e->move; p.hurt = e->hurt; p.time = gtime + (float)i;
            p.cast = 0;
            p.atk = e->atk_anim > 0.0f ? 1.0f - e->atk_anim / 0.35f : -1.0f;
            if (!e->alive) { o.y -= e->dead_t * 0.5f; if (e->dead_t > 2.5f) continue; }
            mdl_wolf(o, e->yaw, &p, e->aggro, p.atk >= 0.0f ? sinf(p.atk * PI_F) : 0.0f);
            continue;
        }
        if (e->hurt > 0.0f) skin_draw(&skin_draugr, &e->sa, o, e->yaw, sc, col(255, 60, 50), 0.5f, SKIN_ALL_PARTS, 0);
        else if (e->boss) skin_draw(&skin_draugr, &e->sa, o, e->yaw, sc, col(70, 40, 60), 0.35f, SKIN_ALL_PARTS, 0);
        else skin_draw(&skin_draugr, &e->sa, o, e->yaw, sc, col(0, 0, 0), 0.0f, SKIN_ALL_PARTS, 0);
        cloth_draw(&e->cloth, col(255, 60, 50), e->hurt > 0.0f ? 0.5f : 0.0f);
        if (e->alive && e->boss && r_view_dist(o) < 30.0f) {
            /* coroa do Senhor Draugr */
            V3 top = skin_anchor(&skin_draugr, &e->sa, 4, o, e->yaw, sc);
            for (k = 0; k < 5; k++) {
                float a = (float)k * 2.0f * PI_F / 5.0f;
                r_cone(v3(top.x + cosf(a) * 0.1f * sc, top.y - 0.12f * sc, top.z + sinf(a) * 0.1f * sc),
                       0.04f * sc, 0.24f * sc, 4, col(196, 156, 64), 0);
            }
        }
    }
}

static void draw_chests(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        const Chest *c = &chests[i];
        V3 o = v3(c->x, c->y, c->z);
        if (!r_sphere_visible(v3(o.x, o.y + 0.4f, o.z), 1.0f)) continue;
        mdl_chest(o, c->yaw, c->opened);
    }
}

static void draw_effects(void)
{
    int i;
    for (i = 0; i < MAX_FB; i++) {
        if (!fb[i].active) continue;
        r_box(v3(fb[i].p.x, fb[i].p.y - 0.2f, fb[i].p.z), 0.2f, 0.2f, 0.4f, gtime * 12.0f,
              col(255, 130, 30), RF_EMISSIVE);
        r_box(v3(fb[i].p.x, fb[i].p.y - 0.13f, fb[i].p.z), 0.12f, 0.12f, 0.26f, -gtime * 15.0f,
              col(255, 235, 140), RF_EMISSIVE);
    }
    for (i = 0; i < MAX_PT; i++) {
        float s;
        if (pt[i].life <= 0.0f) continue;
        s = 0.05f + pt[i].life * 0.08f;
        r_box(v3(pt[i].p.x, pt[i].p.y - s, pt[i].p.z), s, s, s * 2.0f, 0.7f, pt[i].c, RF_EMISSIVE);
    }
}

/* ------------------------------------------------------------------ */
/* HUD                                                                 */
/* ------------------------------------------------------------------ */

static void panel(float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b)
{
    plat_rect(x - 2, y - 2, w + 4, h + 4, 120, 104, 72);
    plat_rect(x, y, w, h, r, g, b);
}

static void bar(float x, float y, float w, float v, float maxv, unsigned char r, unsigned char g, unsigned char b)
{
    float f = maxv > 0 ? clampf(v / maxv, 0.0f, 1.0f) : 0.0f;
    plat_rect(x - 2, y - 2, w + 4, 14, 20, 18, 16);
    plat_rect(x, y, w, 10, 50, 46, 42);
    if (f > 0.0f) {
        plat_rect(x + w * (1.0f - f) * 0.5f, y, w * f, 10, r, g, b);
        plat_rect(x + w * (1.0f - f) * 0.5f, y, w * f, 3, (unsigned char)(r / 2 + 127), (unsigned char)(g / 2 + 127), (unsigned char)(b / 2 + 127));
    }
}

static float compass_x(float wx, float wz, float cx, float half)
{
    float a = atan2f(wx - pl.x, wz - pl.z);
    float d = wrap_angle(a - cam_yaw);
    if (fabsf(d) > 1.45f) return -1.0f;
    return cx - d / 1.5f * half;
}

static void draw_compass(float W)
{
    float cx = W * 0.5f, half = 160.0f, y = 16.0f, ox, oz;
    static const char *names[4] = { "N", "L", "S", "O" };
    static const float ang[4] = { PI_F, PI_F * 0.5f, 0.0f, -PI_F * 0.5f };
    int i;
    plat_rect(cx - half - 2, y - 2, half * 2 + 4, 26, 110, 98, 70);
    plat_rect(cx - half, y, half * 2, 22, 18, 17, 16);
    for (i = 0; i < 8; i++) {
        float a = (float)i * PI_F * 0.25f;
        float d = wrap_angle(a - cam_yaw);
        float x = cx - d / 1.5f * half;
        if (fabsf(d) > 1.45f) continue;
        if (i % 2 == 0) {
            int k, idx = 0;
            for (k = 0; k < 4; k++) if (fabsf(wrap_angle(ang[k] - a)) < 0.01f) idx = k;
            if (idx == 0) font_draw(x - 5, y - 4, 2, names[idx], 255, 120, 90);
            else font_draw(x - 5, y - 4, 2, names[idx], 230, 230, 220);
        } else plat_rect(x - 1, y + 7, 2, 8, 140, 130, 110);
    }
    /* inimigos em alerta */
    for (i = 0; i < n_en; i++) {
        float x;
        if (!en[i].alive || !en[i].aggro) continue;
        if (dist2d(pl.x, pl.z, en[i].x, en[i].z) > 30.0f) continue;
        x = compass_x(en[i].x, en[i].z, cx, half);
        if (x >= 0) plat_rect(x - 3, y + 8, 6, 6, 220, 40, 40);
    }
    /* objetivo */
    if (objective_pos(&ox, &oz)) {
        float x = compass_x(ox, oz, cx, half);
        if (x >= 0) {
            plat_rect(x - 4, y + 2, 8, 18, 40, 30, 10);
            plat_rect(x - 3, y + 3, 6, 16, 240, 200, 70);
        }
    }
}

static void draw_create(void)
{
    float W = (float)plat_width(), H = (float)plat_height();
    static const char *labels[6] = { "SEXO", "CABELO", "COR DO CABELO", "PELE", "BARBA", "COMEÇAR" };
    char val[48];
    float x = 24, y = 96;
    int r;
    font_draw_centered(W * 0.5f, 18, 3, "CRIE SEU PERSONAGEM", 245, 214, 120, 1);
    panel(x, y - 16, 372, 252, 22, 20, 18);
    for (r = 0; r < 6; r++) {
        int sel = r == create_row, dim = (r == 4 && hero_sex);
        unsigned char c1 = dim ? 90 : (sel ? 250 : 206), c2 = dim ? 86 : (sel ? 214 : 200), c3 = dim ? 80 : (sel ? 120 : 190);
        float ry = y + (float)r * 38;
        val[0] = 0;
        switch (r) {
        case 0: sprintf(val, "%s", hero_sex ? "FEMININO" : "MASCULINO"); break;
        case 1: sprintf(val, "%s", hair_names[hero_sex][hero_hair]); break;
        case 2: sprintf(val, "%s", hcol_names[hero_hcol]); break;
        case 3: sprintf(val, "%s", skin_names[hero_skin]); break;
        case 4: sprintf(val, "%s", hero_sex ? "-" : (hero_beard ? "SIM" : "NÃO")); break;
        default: break;
        }
        if (sel) plat_rect(x + 6, ry - 6, 360, 32, 58, 48, 30);
        font_draw(x + 16, ry, 2, labels[r], c1, c2, c3);
        if (val[0]) {
            char buf[64];
            sprintf(buf, sel && !dim ? "< %s >" : "  %s", val);
            font_draw(x + 186, ry, 2, buf, c1, c2, c3);
        }
    }
    font_draw_centered(W * 0.5f, H - 46, 2, "DIRECIONAL: ESCOLHER E MUDAR   X: COMEÇAR", 220, 216, 206, 1);
    font_draw_centered(W * 0.5f, H - 24, 1, "ANALÓGICO DIREITO OU L2/R2: GIRAR", 200, 196, 186, 1);
}

static void draw_lock_hud(void)
{
    float W = (float)plat_width(), H = (float)plat_height(), sx, sy;
    int i;
    /* barra do chefe, como nos jogos da From */
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        if (!e->boss || !e->alive || !e->aggro) continue;
        if (dist2d(pl.x, pl.z, e->x, e->z) > 30.0f) continue;
        font_draw(W * 0.5f - 200, H - 104, 2, "SENHOR DRAUGR", 236, 226, 196);
        plat_rect(W * 0.5f - 202, H - 84, 404, 12, 20, 18, 16);
        plat_rect(W * 0.5f - 200, H - 82, 400.0f * clampf(e->hp / e->maxhp, 0, 1), 8, 170, 30, 26);
    }
    if (lock_t < 0) {
        if (cam_mode == 0) {
            plat_rect(W * 0.5f - 6, H * 0.5f - 1, 4, 2, 230, 230, 225);
            plat_rect(W * 0.5f + 2, H * 0.5f - 1, 4, 2, 230, 230, 225);
            plat_rect(W * 0.5f - 1, H * 0.5f - 6, 2, 4, 230, 230, 225);
            plat_rect(W * 0.5f - 1, H * 0.5f + 2, 2, 4, 230, 230, 225);
        }
        return;
    }
    {
        const Enemy *e = &en[lock_t];
        V3 p = v3(e->x, e->y + target_height(e), e->z);
        if (r_project(p, &sx, &sy)) {
            plat_rect(sx - 6, sy - 6, 12, 12, 20, 20, 20);
            plat_rect(sx - 4, sy - 4, 8, 8, 250, 250, 245);
            plat_rect(sx - 2, sy - 2, 4, 4, 210, 40, 36);
        }
        if (!e->boss) {
            const char *nm = e->type == EN_WOLF ? "LOBO" : "DRAUGR";
            font_draw_centered(W * 0.5f, 70, 1, nm, 236, 226, 196, 1);
            plat_rect(W * 0.5f - 61, 82, 122, 8, 20, 18, 16);
            plat_rect(W * 0.5f - 60, 83, 120.0f * clampf(e->hp / e->maxhp, 0, 1), 6, 180, 34, 30);
        }
    }
}

static void draw_hud(void)
{
    float W = (float)plat_width(), H = (float)plat_height();
    char buf[64];
    int i, c;
    float y;

    draw_compass(W);
    font_draw_centered(W * 0.5f, 46, 2, objective(), 236, 226, 196, 1);

    bar(40, H - 36, 150, pl.mp, pl.maxmp, 60, 110, 235);
    bar(W * 0.5f - 85, H - 36, 170, pl.hp, pl.maxhp, 205, 40, 40);
    bar(W - 190, H - 36, 150, pl.sp, pl.maxsp, 70, 185, 80);

    sprintf(buf, "POÇÕES %d", pl.potions);
    font_draw_shadow(40, H - 66, 2, buf, 240, 140, 140);
    sprintf(buf, "NÍVEL %d", pl.level);
    font_draw_shadow(W - 190, H - 66, 2, buf, 230, 220, 190);

    y = 82;
    for (i = 0; i < MAX_MSG; i++) {
        if (msg_t[i] <= 0.0f) continue;
        font_draw_shadow(24, y, 2, msgs[i], 235, 235, 225);
        y += 26;
    }

    if (notice_t > 0.0f)
        font_draw_centered(W * 0.5f, H * 0.32f, 3, notice, 245, 215, 120, 1);

    c = near_chest();
    if (near_npc()) font_draw_centered(W * 0.5f, H * 0.62f, 2, "[BOLA] FALAR COM BJORN", 255, 255, 255, 1);
    else if (c >= 0) font_draw_centered(W * 0.5f, H * 0.62f, 2, "[BOLA] ABRIR BAÚ", 255, 255, 255, 1);

    if (pl.hurt > 0.15f) {
        plat_rect(0, 0, W, 6, 200, 20, 20);
        plat_rect(0, H - 6, W, 6, 200, 20, 20);
        plat_rect(0, 0, 6, H, 200, 20, 20);
        plat_rect(W - 6, 0, 6, H, 200, 20, 20);
    }
}

static void draw_dialog(void)
{
    float W = (float)plat_width(), H = (float)plat_height();
    panel(30, H - 150, W - 60, 122, 22, 20, 18);
    font_draw(48, H - 140, 2, "BJORN", 240, 200, 90);
    font_draw(48, H - 110, 2, dlg_lines[dlg_i], 238, 236, 228);
    font_draw(W - 210, H - 52, 2, "[X] CONTINUAR", 150, 146, 136);
}

static void draw_pause(void)
{
    float W = (float)plat_width(), H = (float)plat_height();
    char buf[80];
    float x = 60, y = 44;
    plat_rect(0, 0, W, H, 16, 15, 14);
    font_draw_centered(W * 0.5f, 18, 3, "PAUSA", 240, 205, 110, 0);
    sprintf(buf, "NÍVEL %d   XP %d/%d   OURO %d", pl.level, pl.xp, pl.level * 60, pl.gold);
    font_draw(x, y + 30, 2, buf, 230, 226, 214);
    sprintf(buf, "VIDA %d/%d  MAGIA %d/%d  VIGOR %d/%d",
            (int)pl.hp, (int)pl.maxhp, (int)pl.mp, (int)pl.maxmp, (int)pl.sp, (int)pl.maxsp);
    font_draw(x, y + 56, 2, buf, 230, 226, 214);
    sprintf(buf, "POÇÕES: %d%s", pl.potions, has_amulet ? "   AMULETO DE VALDRUN" : "");
    font_draw(x, y + 82, 2, buf, 230, 226, 214);
    font_draw(x, y + 118, 2, "OBJETIVO:", 240, 200, 90);
    font_draw(x + 120, y + 118, 2, objective(), 230, 226, 214);
    font_draw(x, y + 160, 2, "CONTROLES", 240, 200, 90);
    font_draw(x, y + 186, 2,
              "ANALÓGICO ESQ.: ANDAR\n"
              "ANALÓGICO DIR., L2, R2: CÂMERA\n"
              "X: PULAR      QUADRADO: ESPADA\n"
              "TRIÂNGULO: BOLA DE FOGO\n"
              "BOLA: FALAR / ABRIR   R1: CORRER\n"
              "L1: BEBER POÇÃO   R3: TRAVAR MIRA\n"
              "L3: CÂMERA PERTO / LONGE\n"
              "START: VOLTAR", 200, 196, 186);
    {
        const char *t = show_perf ? "TRIÂNGULO: ESCONDER FPS" : "TRIÂNGULO: MOSTRAR FPS";
        font_draw(W - (float)font_width(t, 1) - 12, 22, 1, t, 240, 200, 90);
        if (vu1_ready()) {
            t = vu1_enabled() ? "QUADRADO: DESENHO PELA VU1 (LIGADO)" : "QUADRADO: DESENHO PELA VU1 (DESLIGADO)";
            font_draw(W - (float)font_width(t, 1) - 12, 36, 1, t, 240, 200, 90);
        }
    }
}

void game_render(void)
{
    Camera cam;
    Col fog = col(172, 186, 200), sky = col(84, 122, 178);
    float W = (float)plat_width(), H = (float)plat_height();
    V3 target;

    plat_begin((unsigned char)fog.r, (unsigned char)fog.g, (unsigned char)fog.b);

    if (state == ST_PAUSE) {
        draw_pause();
        plat_end();
        return;
    }

    if (state == ST_TITLE) {
        target = v3(VILLAGE_X, 7.0f, VILLAGE_Z);
        cam.pitch = 0.28f;
        cam.yaw = cam_yaw;
        cam.pos = v3(target.x - sinf(cam.yaw) * cosf(cam.pitch) * 22.0f, target.y + sinf(cam.pitch) * 22.0f,
                     target.z - cosf(cam.yaw) * cosf(cam.pitch) * 22.0f);
    } else if (state == ST_CREATE) {
        /* previa: heroi a direita da tela, vila ao fundo */
        cam.yaw = 0.0f;
        cam.pitch = 0.06f;
        cam.pos = v3(pl.x + 1.0f, pl.y + 1.2f, pl.z - 2.9f);
    } else {
        float gh, hd, dist = cam_dist;
        int i;
        cam.yaw = cam_yaw;
        cam.pitch = cam_pitch;
        /* sobre o ombro direito */
        {
            float sh = cam_mode ? 0.55f : 0.62f, ht = cam_mode ? 1.55f : 1.64f;
            dist = cam_mode ? cam_dist : 1.85f;
            target = v3(pl.x - cosf(cam.yaw) * sh, pl.y + ht, pl.z + sinf(cam.yaw) * sh);
        }
        /* aproxima a camera se houver arvore ou casa entre ela e o jogador */
        for (i = 0; i < w_nobjs; i++) {
            const Obj *o = &w_objs[i];
            float dx = -sinf(cam.yaw), dz = -cosf(cam.yaw), ox, oz, t, px, pz, r;
            if (o->type != OB_PINE && o->type != OB_HOUSE && o->type != OB_PILLAR && o->type != OB_ARCH) continue;
            ox = o->x - target.x; oz = o->z - target.z;
            if (fabsf(ox) > 10.0f || fabsf(oz) > 10.0f) continue;
            t = ox * dx + oz * dz;                       /* distancia ao longo do braco da camera */
            if (t < 0.5f || t > dist * cosf(cam.pitch) + 1.5f) continue;
            px = ox - dx * t; pz = oz - dz * t;
            r = o->type == OB_PINE ? 1.5f * o->s : (o->type == OB_HOUSE ? 3.2f : 0.9f);
            if (px * px + pz * pz < r * r) {
                float nd = (t - r * 0.8f) / cosf(cam.pitch);
                if (nd < 0.9f) nd = 0.9f;
                if (nd < dist) dist = nd;
            }
        }
        cam_dist_now = lerpf(cam_dist_now, dist, dist < cam_dist_now ? 0.5f : 0.08f);
        dist = cam_dist_now;
        cam.pos = v3(target.x - sinf(cam.yaw) * cosf(cam.pitch) * dist,
                     target.y + sinf(cam.pitch) * dist,
                     target.z - cosf(cam.yaw) * cosf(cam.pitch) * dist);
        gh = world_height(cam.pos.x, cam.pos.z) + 0.5f;
        if (cam.pos.y < gh) {
            cam.pos.y = gh;
            hd = cosf(cam.pitch) * dist;
            cam.pitch = atan2f(cam.pos.y - target.y, hd);
        }
    }

    if (dlg_blend > 0.0f && state != ST_TITLE && state != ST_CREATE) {
        /* close no rosto, levemente de lado, como em Oblivion/Fallout */
        float k = dlg_blend * dlg_blend * (3.0f - 2.0f * dlg_blend);
        float fx = sinf(npc_yaw), fz = cosf(npc_yaw);
        V3 look = v3(dlg_eye.x, dlg_eye.y - 0.07f, dlg_eye.z);
        V3 cp = v3(dlg_eye.x + fx * 0.74f - fz * 0.14f, dlg_eye.y + 0.01f, dlg_eye.z + fz * 0.74f + fx * 0.14f);
        V3 d = v3sub(look, cp);
        float cyaw = atan2f(d.x, d.z), cpitch = -asinf(clampf(d.y / (v3len(d) + 1e-6f), -1.0f, 1.0f));
        cam.pos = v3add(cam.pos, v3scale(v3sub(cp, cam.pos), k));
        cam.yaw = wrap_angle(cam.yaw + wrap_angle(cyaw - cam.yaw) * k);
        cam.pitch = cam.pitch + (cpitch - cam.pitch) * k;
    }

    r_begin(&cam, sky, fog);
    r_sky();
    PROF_MARK(0);
    world_draw_terrain();
    PROF_MARK(1);
    world_draw_objects(gtime);
    draw_chests();
    PROF_MARK(2);
    draw_npc();
    draw_enemies();
    if (state != ST_TITLE && dlg_blend < 0.6f) draw_player();
    if (state == ST_CREATE) draw_create();
    PROF_MARK(3);
    draw_effects();

    switch (state) {
    case ST_TITLE:
        font_draw_centered(W * 0.5f + 3, H * 0.2f + 3, 5, "LENDAS DO NORTE", 30, 24, 16, 0);
        font_draw_centered(W * 0.5f, H * 0.2f, 5, "LENDAS DO NORTE", 245, 214, 120, 0);
        font_draw_centered(W * 0.5f, H * 0.2f + 70, 2, "UMA AVENTURA PARA PLAYSTATION 2", 235, 235, 230, 1);
        if (((int)(gtime * 2.0f)) % 2 == 0)
            font_draw_centered(W * 0.5f, H * 0.72f, 2, "PRESSIONE START", 255, 255, 255, 1);
        break;
    case ST_PLAY: draw_hud(); draw_lock_hud(); break;
    case ST_DIALOG: draw_dialog(); break;
    case ST_DEAD:
        plat_rect(0, H * 0.35f, W, 110, 20, 8, 8);
        font_draw_centered(W * 0.5f, H * 0.35f + 18, 4, "VOCÊ MORREU", 220, 50, 40, 0);
        font_draw_centered(W * 0.5f, H * 0.35f + 74, 2, "[X] DESPERTAR NA VILA", 230, 220, 210, 0);
        break;
    case ST_END:
        panel(60, H * 0.25f, W - 120, 200, 22, 20, 18);
        font_draw_centered(W * 0.5f, H * 0.25f + 20, 3, "MISSÃO CONCLUÍDA", 245, 210, 110, 0);
        font_draw_centered(W * 0.5f, H * 0.25f + 70, 2,
                           "PEDRAFRIA ESTÁ A SALVO.\nOBRIGADO POR JOGAR ESTA DEMO!", 235, 232, 222, 0);
        font_draw_centered(W * 0.5f, H * 0.25f + 160, 2, "[X] CONTINUAR EXPLORANDO", 160, 156, 146, 0);
        break;
    default: break;
    }

    if (show_perf) {
        char pb[48];
        sprintf(pb, "%d FPS  EE %d MS  %d+%d TRI%s", (int)(fps_avg + 0.5f), (int)(plat_work_ms() + 0.5f), r_tri_count,
                vu1_tri_count(), vu1_active() ? " VU1" : "");
        font_draw(W - (float)font_width(pb, 1) - 10, 46, 1, pb, 255, 255, 120);
    }
    plat_end();
}

void game_teleport(float x, float z, float yaw)
{
    pl.x = x; pl.z = z; pl.y = world_height(x, z); pl.yaw = yaw; cam_yaw = yaw;
}

void game_debug(char *buf, int len)
{
    int alive = 0, i;
    for (i = 0; i < n_en; i++) alive += en[i].alive;
    snprintf(buf, (size_t)len,
             "st=%d q=%d pos=(%.1f,%.1f,%.1f) hp=%.0f mp=%.0f sp=%.0f lvl=%d xp=%d gold=%d pot=%d wolves=%d boss=%d amu=%d alive=%d tris=%d",
             state, quest, pl.x, pl.y, pl.z, pl.hp, pl.mp, pl.sp, pl.level, pl.xp, pl.gold, pl.potions,
             wolves_killed, boss_dead, has_amulet, alive, r_tri_count);
}
