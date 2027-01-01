/* Lendas do Norte - jogabilidade: jogador, inimigos, missao, HUD e menus */
#ifdef HOST_BUILD
#define _POSIX_C_SOURCE 199309L      /* clock_gettime, para medir no simulador */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "game.h"
#include "mathx.h"
#include "render.h"
#include "nuvem.h"
#include "tex.h"
#include "world.h"
#include "road.h"
#include "mapa.h"
#include "ui.h"
#include "models.h"
#include "skin.h"
#include "arco.h"
#include "cabeca.h"
#include "outfit.h"
#include "marcas.h"
#include "rosto.h"
#include "audio.h"
#include "cloth.h"
#include "vu1.h"
#include "combat_data.h"
#include "chama_data.h"
/* tempo de cada parte do quadro: 0 terreno, 1 cenario, 3 HUD, 5 logica, 6 heroi, 7 moradores, 8 inimigos, 9 trabalho de fundo */
static float prof_ms[10];                          /* a media, em ms */
#ifdef HOST_BUILD
#include <time.h>
double prof_acc[10], prof_q[10]; static double prof_t;         /* total e deste quadro (PERFILQ=1 mostra cada um), em segundos */
static double prof_now(void) { struct timespec t_; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t_); return (double)t_.tv_sec + (double)t_.tv_nsec * 1e-9; }
#define PROF_Q(i) ((float)(prof_q[i] * 1e3))
#ifdef VU1_EMU
void emu_marca(int i);                             /* host/vu1_emu.c: a etapa que comeca, para estimar o tempo dela no PS2 */
#else
#define emu_marca(i) ((void)0)
#endif
#define PROF_MARK(i) do { double t_ = prof_now(); emu_marca(i); if (i) { prof_acc[i - 1] += t_ - prof_t; prof_q[i - 1] += t_ - prof_t; prof_ms[i - 1] = prof_ms[i - 1] * 0.9f + 100.0f * (float)(t_ - prof_t); } prof_t = t_; } while (0)
#else
static float prof_q[10];                           /* a deste quadro */
static unsigned int prof_t;
#define PROF_Q(i) prof_q[i]
#define PROF_MARK(i) do { unsigned int t_ = plat_cycles(); \
    if (i) { float q_ = (float)(t_ - prof_t) / 294912.0f; prof_ms[(i) - 1] = prof_ms[(i) - 1] * 0.9f + 0.1f * q_; prof_q[(i) - 1] += q_; } prof_t = t_; } while (0)
#endif
/* o quadro mais demorado dos ultimos 5 a 10 segundos, parte por parte, e quantos passaram da hora: as medias escondem as quedas curtas */
static struct { float p[10], total; int lentos; } pior[2];           /* os 5 segundos de agora e os anteriores */
static void pior_mede(float dt)
{
    static int n;
    float t = 0.0f;
    int i;
    for (i = 0; i < 10; i++) t += PROF_Q(i);
    if (dt > 0.042f) pior[0].lentos++;
    if (t > pior[0].total) { pior[0].total = t; for (i = 0; i < 10; i++) pior[0].p[i] = PROF_Q(i); }
    memset(prof_q, 0, sizeof prof_q);
    if (++n >= 150) { n = 0; pior[1] = pior[0]; memset(&pior[0], 0, sizeof pior[0]); }
}

/* ------------------------------------------------------------------ */
/* tipos                                                               */
/* ------------------------------------------------------------------ */

enum { ST_TITLE, ST_PLAY, ST_DIALOG, ST_PAUSE, ST_DEAD, ST_END, ST_CREATE, ST_EQUIP, ST_SHOP, ST_CUT, ST_MAPA, ST_VIAGEM };
enum { EN_WOLF, EN_DRAUGR, EN_BANDIT,
       /* animais do pacote do lobo (Quaternius, CC0): pacificos, fogem e pastam;
          o touro so ataca se for provocado */
       EN_FOX, EN_DEER, EN_STAG, EN_HUSKY, EN_COW, EN_BULL,
       EN_COUNT };
/* o que muda de um tipo de inimigo para outro (o chefe e os niveis por regiao ajustam por cima) */
typedef struct {
    const char *name;
    float hp, spd, range, aggro, dmg, cd, atk_len, hit_at;   /* vida, corrida, alcance, visao, dano, recarga, golpe */
    float body, height, shadow, scale, wander;                 /* raio, altura do alvo, sombra, escala, passeio */
    int beast, xp, gold;                                       /* beast: quadrupede (clipes do lobo) */
} EnemyKind;
static const EnemyKind kinds[EN_COUNT] = {
    { "LOBO",     34.0f, 6.4f, 1.7f, 15.0f,  7.0f, 1.1f, 0.72f, 0.32f, 0.5f,  0.65f, 0.85f, 1.0f,  2.0f, 1, 20, 0 },
    { "DRAUGR",   62.0f, 3.4f, 2.0f, 12.0f, 11.0f, 1.4f, 0.9f,  0.45f, 0.45f, 1.25f, 0.55f, 1.0f,  1.4f, 0, 35, 0 },
    { "BANDIDO",  80.0f, 3.9f, 2.0f, 14.0f, 12.0f, 1.3f, 0.8f,  0.42f, 0.45f, 1.3f,  0.55f, 1.0f,  1.4f, 0, 45, 34 },
    /* animais: aggro = distancia em que fogem do jogador (touro: alcance da furia depois de provocado) */
    { "RAPOSA",   18.0f, 4.9f, 1.2f, 11.0f,  0.0f, 1.0f, 0.8f,  0.40f, 0.35f, 0.45f, 0.55f, 1.0f,  0.95f, 1,  8,  6 },
    { "CERVA",    26.0f, 6.2f, 1.4f, 13.0f,  0.0f, 1.0f, 0.8f,  0.40f, 0.45f, 0.90f, 0.80f, 1.0f,  1.0f, 1, 12, 10 },
    { "CERVO",    42.0f, 6.0f, 1.6f, 13.0f,  0.0f, 1.0f, 0.8f,  0.40f, 0.50f, 1.10f, 0.90f, 1.0f,  1.0f, 1, 18, 16 },
    { "HUSKY",    24.0f, 4.5f, 1.2f,  4.0f,  0.0f, 1.0f, 0.8f,  0.40f, 0.35f, 0.55f, 0.55f, 1.0f,  0.95f, 1,  6,  4 },
    { "VACA",     65.0f, 4.8f, 1.8f,  6.0f,  0.0f, 1.0f, 1.0f,  0.50f, 0.70f, 1.05f, 1.15f, 1.0f,  0.8f, 1, 14, 16 },
    { "TOURO",   110.0f, 5.6f, 2.2f, 18.0f, 14.0f, 1.5f, 1.00f, 0.50f, 0.75f, 1.10f, 1.20f, 1.0f,  0.8f, 1, 35, 24 },
};
/* bichos: quanto o clipe de andar e o de galope avancam por segundo na velocidade 1 (medido nos pes apoiados) e a meia distancia entre as
   patas da frente e de tras. O clipe toca no ritmo do quanto o bicho andou de verdade, entao as patas nao patinam */
static const float passada[EN_COUNT][3] = {
    { 1.09f, 3.30f, 0.42f }, { 0, 0, 0 }, { 0, 0, 0 },
    { 0.69f, 2.05f, 0.28f }, { 0.84f, 4.05f, 0.45f }, { 0.88f, 4.20f, 0.52f }, { 0.74f, 2.10f, 0.30f }, { 0.83f, 3.80f, 0.78f }, { 0.84f, 3.90f, 0.80f },
};
/* gente: m/s em que cada passo (andar, trotar, correr, disparar; tools/passos.py) toca no ritmo original. Nos dois primeiros e a velocidade em que
   os pes nao patinam; a corrida e a disparada da biblioteca pedem um pouco mais (6,1 e 9,2), mas o pe fica tao pouco no chao que nao se nota, e mais
   devagar elas pareceriam camera lenta. DISPARA: velocidade do heroi no fim do curso do analogico. passo_adaga: bandido correndo (CLIP_DG_RUN) */
static const float passo_nat[4] = { 1.25f, 3.2f, 5.6f, 8.4f }, passo_adaga = 4.1f;
#define DISPARA 7.8f
/* corpo acompanhando a corrida (corpo_balanca): velocidade que vem atras da de verdade, giro, e o embalo da inclinacao para a frente e do lado */
typedef struct { float segue, yaw, gira, vi, vt; } Balanco;
static int is_animal(int type) { return type >= EN_FOX; }
static int is_passive(int type) { return type >= EN_FOX && type != EN_BULL; }

/* lugar do golpe: 0..2 = sequencia leve; forte; correndo; estocada depois da esquiva; empurrao (escudo ou chute) */
enum { ATK_POWER = 3, ATK_DASH, ATK_THRUST, ATK_SHOVE };
#define POWER_COST 25.0f     /* vigor do golpe forte (os leves nao gastam) */
#define DASH_COST  14.0f
#define SHOVE_COST 12.0f
#define DODGE_COST 18.0f
#define HOLD_POWER 0.30f     /* segurar R1 por isso vira golpe forte */
#define PARRY_WIN  0.24f     /* L1 apertado ate isso antes da pancada: apara */

typedef struct {
    float x, y, z, yaw, vy;
    int onground;
    float hp, maxhp, mp, maxmp, sp, maxsp;
    int level, xp, gold, potions, mpots, spots;   /* pocoes de cura, magia e vigor */
    float atk_t, cast_t, hurt, anim, move;   /* atk_t: quanto falta do golpe (0 = nao esta golpeando) */
    /* passo: conforme o quanto o analogico foi empurrado, 0 anda, 1 trota, 2 corre, 3 dispara (sprinting: disparando agora). vel: velocidade que
       vai chegando na do passo; dirx, dirz: para onde anda (ao soltar o analogico ele ainda da o ultimo passo) */
    int marcha, sprinting, empurra;      /* empurra: analogico fora do meio */
    float vel, dirx, dirz;
    /* golpe: qual (AT_*), lugar na sequencia (0..2, ATK_*), proximo pedido (0 nada, 1 leve, 2 forte), instante do clipe e ritmo */
    int atk_id, combo, combo_queued;
    float atk_el, atk_spd;
    int atk_hold;                 /* R1 ainda apertado: o corpo espera armado; passou de HOLD_POWER vira golpe forte */
    float hold_t, r1_t;           /* ha quanto tempo R1 esta apertado (neste golpe; ao todo) */
    int atk_tgt, swung;           /* inimigo para quem o golpe vai (-1 nenhum); sons ja tocados */
    unsigned atk_mask[5];         /* inimigos que este golpe ja acertou */
    float atk_k, walk_k;          /* quanto vale o avanco do clipe (para chegar no alvo); 0..1 = anda pelo analogico em vez dele */
    float stop_t;                 /* a arma prende no alvo por um instante */
    /* esquiva: clipe, golpe pedido no meio dela, ja foi perfeita; quanto falta, instante, direcao; bonus do proximo golpe */
    int dodge_clip, dodge_q, dodge_perf;
    float dodge_t, dodge_el, dodge_x, dodge_z, bonus_t;
    float buf_t;                  /* esquiva pedida no meio de um golpe: sai assim que der */
    /* defesa: ha quanto tempo L1 esta apertado (aparar = logo no comeco), descanso dela, pancada no escudo, aparando */
    float guard_t, guard_rest, ghit_t, parry_t;
    int guard_ok;                 /* este aperto de L1 pode aparar (apertar sem parar nao vale) */
    int stun_clip;                /* sem controle: cambaleando ou no chao */
    float stun_t, flinch_t, vx, vz;   /* sobressalto leve (nao tira o controle); empurrao */
    int jumped;                   /* saiu do chao por pulo */
    float air_t, land_t;
    float spd, mfwd, mright;      /* velocidade no chao (m/s) e direcao do movimento relativa ao corpo */
    int blocking;                 /* L1: escudo, arma atravessada ou antebracos */
    int drawn;                    /* arma na mao (1) ou na bainha (0) */
    float draw_t, draw_len, draw_swap, shield_swap;   /* sacar/guardar: tempo restante, duracao, trocas */
    int draw_to, draw_q, draw_atk;   /* draw_q, draw_atk: Quadrado ou R1 apertado durante o movimento (fica guardado) */
    /* arco: e a arma escolhida (bow_mode), esta na mao (bow_in) ou nas costas; corda sendo puxada (R2 segurado), mao recuando depois do
       tiro, flechas na aljava. bow_t: tempo que falta de sacar ou guardar (bow_to); bow_q: Quadrado apertado durante o movimento;
       ligeiro: troca pedida por R2, R1 ou L1 (uma arma da lugar a outra mais depressa) */
    int bow_mode, bow_in, bow_to, bow_q, arrows, ligeiro;
    float aim_t, shot_t, bow_t, bow_el, bow_v;      /* bow_el: instante do clipe de sacar ou guardar; bow_v: ritmo dele */
    int rearma;                   /* trocou de arma armado: guardada uma, saca a outra */
    float bow_mira, bow_some;     /* 0..1: arco de pe para a mira; nas costas enquanto a mao faz magia */
    Balanco bal;
} Player;

typedef struct {
    int type, alive, boss, aggro;
    float x, y, z, yaw;
    float hp, maxhp, atk_cd, atk_anim, hurt, anim, move, dead_t;
    int pending;
    SkinAnim sa;
    Cloth cloth;
    float homex, homez, wander_t, wx, wz;
    int foe;                      /* 1 = esta brigando com o guarda */
    int qtag;                     /* missao de vila (1 + SQ_*): conta para ela e nao renasce */
    int lvl, look;                /* nivel da regiao (1..3); aparencia do bandido */
    float home_t;                 /* bandido/animal morto: tempo ate voltar para casa */
    int fl;                       /* EF_*: nasce de novo em casa; draugr da noite */
    float aim_t, shot_t;          /* arqueiro: puxando a corda; acabou de soltar */
    float bow_t, bow_k, bow_mira; /* sacando o arco; 0 = nas costas, 1 = na mao; de pe para a mira */
    float alert;                  /* atingido de longe: persegue mesmo fora do alcance de visao */
    float rise, rise_k;           /* morto-vivo saindo da terra: tempo que falta e ritmo do clipe */
    int cem, grave;               /* mortos do cemiterio: CEM_* e a cova de cada um */
    /* chefe: salto (tempo que falta, de onde e para onde), golpe pesado (tempo que falta), ha quanto tempo o jogador esta longe,
       golpes dados e quantas vezes ja cambaleou */
    float leap, lx0, ly0, lz0, lx1, lz1, slam, far_t;
    int golpes, stag, rage;
    float stuck, side_t, side;    /* preso numa pedra ou cerca: contorna por um lado durante um instante */
    /* golpe com clipe de gente: 1 + AT_* (0 = nenhum), o que emenda depois (idem), janelas de acerto ja usadas */
    int atk, atk_next, atk_done;
    float atk_el, atk_spd, atk_k, hold;   /* instante, ritmo, quanto vale o avanco, espera armado */
    int stun_clip;                /* sem acao: levou, aparado, no chao */
    float stun_t, stop_t, open_t; /* stop_t: a arma do heroi prendeu nele; open_t: guarda aberta, dano maior */
    float poise, vx, vz;          /* equilibrio perdido; empurrao */
    float hop_t, orbit, orbit_t;  /* bandido saltando para tras; rodeia o jogador (sinal = lado) e por quanto tempo */
    float flinch_cd, flinch_tm;   /* cansou de recuar: aguenta e responde */
    int flinch_n;
    float glint;                  /* brilho na arma um instante antes do golpe */
    float graze_t;                /* animal pacifico: tempo pastando/comendo (clipe TALK) */
    float flee_t, watch_t;        /* fugindo por mais este tempo; parado de cabeca erguida, olhando o heroi */
    float vgo, vel, ox, oz;       /* bichos: velocidade pedida (acelera aos poucos), a medida de verdade e o lugar no quadro anterior */
    float desvio, desvio_t, preso;   /* contornando um obstaculo */
    float tilt, roll;             /* corpo deitado na encosta */
    int galope;
    Balanco bal;                  /* bandido correndo */
} Enemy;
/* EF_HOME: nasce de novo em casa; EF_NIGHT: draugr da noite; EF_CEM: morto do cemiterio; EF_SLEEP: enterrado ate o jogador chegar perto;
   EF_AMBIENT: animal silvestre ambiente (vaga reutilizavel perto do heroi, ver ambient_animals) */
enum { EF_HOME = 1, EF_NIGHT = 2, EF_CEM = 4, EF_SLEEP = 8, EF_AMBIENT = 16 };
enum { CEM_BURIED, CEM_UP, CEM_KILLED };
#define RISE_T   2.9f         /* duracao dos clipes de tools/build_rise.py e o instante do impacto */
#define SLAM_T   1.6f
#define SLAM_HIT 0.86f
#define BOSS_HP  780.0f       /* o Senhor Draugr: bem mais vida e dano que os outros (62 e 11); cresce com o nivel do heroi */
#define BOSS_DMG 45.0f

typedef struct { float x, y, z, yaw; int opened, quest, tampa; float ab; } Chest;       /* tampa: objeto dela em w_objs; ab: quanto ja abriu */
typedef struct { V3 p, v; float life; int active; } Fireball;
/* flecha: voando (com gravidade) ou fincada no chao/arvore; foe = disparada por inimigo */
typedef struct { V3 p, v; float life, dmg; int active, foe, stuck; } Arrow;
/* particula com textura (atlas de efeitos): fogo, fumaca, brilho, sangue */
typedef struct {
    V3 p, v;
    float life, max, size, grow, grav, drag;
    Col c, c2;                    /* cor no comeco e no fim da vida */
    unsigned char cell, add, a, kind;
} Particle;

#define MAX_EN 144
#define CORPSE_T 12.0f          /* corpo morto deitado no chao antes de sumir (sem afundar); so depois renasce */
#define NIGHT_DRAUGR 6      /* no maximo, quantos draugr da noite andam ao mesmo tempo */
#define MAX_FB 6
#define MAX_AR 24
#define ARROW_G 6.0f        /* gravidade das flechas (menor que a real: voo mais reto) */
#define MAX_PT 320
#define MAX_MSG 4

static Player pl;
static SkinAnim pl_sa, npc_sa;
static SkinAnim en_legs[MAX_EN];   /* pernas dos bandidos rodeando o jogador */
static SkinAnim pl_legs;      /* pernas do heroi: atacar andando e andar de lado com o alvo fixado */
static Cloth pl_cloth, npc_cloth;
static Flap pl_flap;       /* aba de pano da armadura de ferro (tecido simulado) */
static int cam_mode;   /* 0 = colada no ombro, 1 = afastada */
static int show_perf;
static float fps_avg = 60.0f;
static float dlg_blend;   /* 0 = camera de jogo, 1 = close no rosto do NPC */
static int dlg_cam = -1;  /* de quem e esse rosto (como dlg_who): fica o mesmo enquanto a camera volta, depois que a conversa acabou */
static float shop_blend;  /* 0 = close do dialogo, 1 = enquadramento da loja (vendedor a esquerda, caixa a direita) */
static V3 dlg_eye;
static int dlg_eye_ok;
static Enemy en[MAX_EN];
/* guarda da vila (Torvald): luta com os lobos que chegam perto */
static int guard_on;              /* lutando */
static float guard_x, guard_z, guard_bite;
static int dmg_by_guard;          /* o golpe que esta sendo aplicado veio do guarda */
static int n_en;
#ifdef HOST_BUILD
static int amb_spawned, amb_despawned, amb_killed;   /* contadores do teste AMBIENTSTAT */
#endif
#define NCHEST 2
static Chest chests[NCHEST];
#define NCAMP_CHEST 4       /* um bau em cada acampamento de bandidos e o do castelo */
static Chest camp_chests[NCAMP_CHEST];
static Fireball fb[MAX_FB];
static Arrow ar[MAX_AR];
static V3 aim_cam_p, aim_cam_f;
static float g_dt = 1.0f / 30.0f;   /* duracao do ultimo quadro (para o desenho) */   /* camera do ultimo quadro: a flecha vai para onde o centro da tela aponta */
static Particle pt[MAX_PT];

static int state;
static float gtime;
static unsigned anim_frame;   /* paridade para animacao distante a meia taxa (15 Hz, dt dobrado) */
static float cam_yaw, cam_pitch, cam_dist, cam_dist_now = 3.4f;
static float cut_t;   /* cutscene de chegada: segundos desde o comeco */
static float shake_t;   /* tremida leve da tela quando o jogador apanha */
static float dead_el;          /* ha quanto tempo o heroi caiu: a tela de morte espera o corpo chegar ao chao */
static float cam_lx, cam_lz, cam_cai;   /* atraso da camera nos golpes e esquivas: o corpo avanca na tela e ela alcanca depois */

/* trava de mira */
static int lock_t = -1;
static float lock_flick;

/* aparencia do heroi (tela de criacao) */
static int hero_sex, hero_hair, hero_hcol, hero_skin, hero_beard = 1, hero_iris;
static int create_row;
static int filtro = 0;
static float preview_yaw = PI_F, prev_lx, prev_ly;
/* cabelos e barbas: malhas e nomes em cabeca.h. A ordem de tudo aqui vale para os jogos salvos (coisa nova so no fim); as tabelas
   _ordem dizem como as cores aparecem no criador */
enum { CB_LONGO, CB_CURTO = 4, CB_PARATRAS, CB_RABO, CB_COQUE, CB_MOICANO, CB_TRANCA, CB_LONGO_TR, CB_SOLTO };                  /* homem (1 a 3: repartido, raspado, careca) */
enum { CF_LONGO, CF_COQUES, CF_RABO = 4, CF_TRANCA_LADO, CF_DUAS_TR, CF_CHANEL, CF_SOLTO, CF_COROA, CF_GUERREIRA, CF_CURTINHO };  /* mulher (2 e 3: raspado, repartido) */
enum { BA_NADA, BA_CHEIA, BA_FAZER, BA_CURTA, BA_CAVANHAQUE, BA_BIGODE, BA_LONGA, BA_TRANCADA, BA_COSTELETAS, BA_BIFURCADA };
#define CARECA 3
#define N_HCOL 8
#define N_SKIN 6
#define N_IRIS 6
static const Col hcol_vals[N_HCOL] = {   /* castanho, loiro, ruivo, preto, grisalho, branco, castanho claro, ruivo escuro */
    { 108, 72, 46 }, { 206, 168, 106 }, { 160, 78, 44 }, { 46, 40, 37 }, { 150, 147, 142 }, { 228, 225, 218 }, { 154, 112, 72 }, { 120, 54, 34 }
};
static const unsigned char hcol_ordem[N_HCOL] = { 3, 0, 6, 1, 2, 7, 4, 5 };
#define PELE(r, g, b) { (r) / 170.0f, (g) / 118.0f, (b) / 82.0f }        /* a cor de base da pele nas malhas e (170, 118, 82) */
static const Col skin_vals[N_SKIN] = {   /* clara, bronzeada, morena, negra, palida, castanha */
    PELE(212.0f, 164.0f, 136.0f), PELE(192.0f, 140.0f, 104.0f), PELE(158.0f, 110.0f, 78.0f), PELE(92.0f, 62.0f, 46.0f), PELE(226.0f, 184.0f, 162.0f), PELE(126.0f, 84.0f, 58.0f)
};
static const unsigned char skin_ordem[N_SKIN] = { 4, 0, 1, 2, 5, 3 };
static const Col iris_vals[N_IRIS] = {   /* azul, verde, castanho, cinza, mel, azul gelo */
    { 88, 124, 164 }, { 88, 130, 84 }, { 112, 72, 40 }, { 122, 130, 138 }, { 168, 116, 44 }, { 150, 186, 208 }
};

/* ---------- equipamentos ---------- */
enum { EQ_ARMOR, EQ_CAPE, EQ_WEAPON, EQ_SHIELD, EQ_BOW, EQ_HOOD, EQ_NCAT };
/* capas desligadas por enquanto (itens, loja, menu e tecidos dos inimigos); -DLDN_CAPES liga de novo */
#ifdef LDN_CAPES
#define CAPES 1
#else
#define CAPES 0
#endif

/* tintas das roupas de tecido, por regiao (outfit.h): botas, gorro, calca, couro (cinto, bolsa, bracadeiras), camisa,
   camisa de baixo, metal. Multiplicam a textura: 128 = cor dela; r = -1 tira a peca */
#define TINT0 {128, 128, 128}
static const Col pal_natural[7] = { TINT0, TINT0, TINT0, TINT0, TINT0, TINT0, TINT0 };
static const Col pal_nocap[7] = { TINT0, {-1, 0, 0}, TINT0, TINT0, TINT0, TINT0, TINT0 };
static const Col pal_travel[7] = { {118, 114, 110}, {-1, 0, 0}, {84, 80, 82}, TINT0, {122, 146, 152}, {150, 148, 140}, TINT0 };   /* sem gorro */

typedef struct {
    const char *name;
    int cat;
    int part;            /* parte do modelo do heroi (0 = nenhuma) */
    const Col *pal;      /* roupas: tintas por regiao */
    Col cape;            /* capas: cor do tecido */
    float dmg, speed;    /* armas */
    int def;             /* roupas, capas e escudos */
    const char *desc;
} Item;

enum { IT_TRAVEL, IT_LEATHER, IT_IRON, IT_STEEL,
       IT_CAPE_BROWN, IT_CAPE_RED, IT_CAPE_BLUE, IT_CAPE_FUR,
       IT_SWORD_IRON, IT_SWORD_STEEL, IT_AXE, IT_MACE,
       IT_SHIELD_WOOD, IT_SHIELD_IRON, IT_BOW_HUNT, IT_BOW_LONG,
       IT_HUNTER, IT_LINEN, IT_WOOL, IT_HOOD,
       IT_VESTIDO_AZUL, IT_VESTIDO_CAMPO,                    /* so da heroina (item_dela) */
       N_ITEMS };      /* (a ordem vale para os jogos salvos: item novo so no fim; SaveData.owned2 ficou cheio) */

static const Item items[N_ITEMS] = {
    { "ROUPAS DE VIAJANTE", EQ_ARMOR, HP_OF_P2, pal_travel, {0, 0, 0}, 0, 0, 12, "Túnica simples de estrada, cinto e botas" },
    { "ARMADURA DE COURO", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 32, "Couro grosso, ombreira em três camadas e saiote de tiras" },
    { "COTA DE MALHA", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 42, "Anéis de ferro, ombreiras de couro e cinto largo" },
    { "ARMADURA DE AÇO", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 54, "Ombreiras e braçais de aço sobre cota de malha" },
    { "CAPA DE LÃ MARROM", EQ_CAPE, 0, 0, {128, 108, 82}, 0, 0, 1, "Simples e quente" },
    { "CAPA VERMELHA", EQ_CAPE, 0, 0, {136, 30, 28}, 0, 0, 2, "Tomada do Senhor Draugr" },
    { "CAPA AZUL", EQ_CAPE, 0, 0, {42, 62, 124}, 0, 0, 2, "Tingida com anil do sul" },
    { "MANTO DE PELE", EQ_CAPE, 0, 0, {184, 178, 166}, 0, 0, 5, "Pele de lobo branco" },
    { "ESPADA DE FERRO", EQ_WEAPON, HP_WPN_IRON, 0, {0, 0, 0}, 1.0f, 1.0f, 0, "Equilibrada" },
    { "ESPADA LONGA DE AÇO", EQ_WEAPON, HP_WPN_STEEL, 0, {0, 0, 0}, 1.3f, 1.0f, 0, "Lâmina longa e afiada" },
    { "MACHADO DE GUERRA", EQ_WEAPON, HP_WPN_AXE, 0, {0, 0, 0}, 1.45f, 0.9f, 0, "Mais dano, um pouco mais lento" },
    { "MAÇA DE FERRO", EQ_WEAPON, HP_WPN_MACE, 0, {0, 0, 0}, 1.6f, 0.85f, 0, "Pesada e lenta" },
    { "ESCUDO DE MADEIRA", EQ_SHIELD, HP_SHD_WOOD, 0, {0, 0, 0}, 0, 0, 10, "Tábuas de carvalho com aro" },
    { "ESCUDO DE FERRO", EQ_SHIELD, HP_SHD_IRON, 0, {0, 0, 0}, 0, 0, 20, "Com o brasão de Pedrafria" },
    { "ARCO DE CAÇA", EQ_BOW, 0, 0, {0, 0, 0}, 1.0f, 1.0f, 0, "Teixo leve, puxada rápida" },
    { "ARCO LONGO", EQ_BOW, 0, 0, {0, 0, 0}, 1.45f, 0.8f, 0, "Mais dano e alcance, puxada lenta" },
    { "CAMISA DE CAÇADOR", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 22, "Linho verde, cinto, bolsa a tiracolo e botas altas" },
    { "CAMISA DE LINHO", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 16, "Linho cru, braçadeiras de couro e cinto longo" },
    { "TÚNICA DE LÃ", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 28, "Lã grossa, gorro, bolsa no cinto e calça remendada" },
    { "CAPUZ DE COURO", EQ_HOOD, 0, 0, {0, 0, 0}, 0, 0, 4, "Manto curto e duas fivelas. Serve com qualquer traje" },
    { "VESTIDO AZUL", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 14, "Corpete de cadarço sobre camisa de linho e saia franzida até o pé" },
    { "VESTIDO DE CAMPONESA", EQ_ARMOR, HP_OF_P2, pal_natural, {0, 0, 0}, 0, 0, 18, "Corpete roxo, avental de bolso, duas saias e botas de couro" },
};
static int item_dela(int it) { return it == IT_VESTIDO_AZUL || it == IT_VESTIDO_CAMPO; }
/* roupa (outfit.h) de cada item de vestir; OUTFIT_COUNT = de baixo; dai em diante os vestidos */
static int item_outfit(int it)
{
    if (item_dela(it)) return hero_sex ? OUTFIT_COUNT + 1 + (it - IT_VESTIDO_AZUL) : OUTFIT_LINEN;
    if (it >= IT_LEATHER && it <= IT_STEEL) return OUTFIT_LEATHER + (it - IT_LEATHER);
    return it >= IT_HUNTER && it <= IT_WOOL ? OUTFIT_HUNTER + (it - IT_HUNTER) : OUTFIT_WOOL;
}

static const OutfitDef *roupa_def(int sexo, int k)
{
    if (k > OUTFIT_COUNT) return sexo ? &vestido_def[k - OUTFIT_COUNT - 1] : &outfit_def[0][OUTFIT_LINEN];
    return k == OUTFIT_COUNT ? &outfit_base[sexo] : &outfit_def[sexo][k];
}

static unsigned char owned[N_ITEMS];
static int equipped[EQ_NCAT];            /* item equipado em cada categoria, ou -1 */
static void msg_push(const char *s);
/* atalhos do direcional (telas.h) */
static int atalho[4];
static void atalho_padrao(void);
static void atalho_usa(int k, int livre);
static void atalho_arco(int novo);

/* ---- som ---- */
/* sorteio proprio do som (nao mexe na sequencia aleatoria do jogo) */
static float srnd(void)
{
    static unsigned seed = 12345u;
    seed = seed * 1664525u + 1013904223u;
    return (float)(seed >> 8) / 16777216.0f;
}
/* efeito com posicao: mais baixo com a distancia, para o lado em que esta na tela */
static void sfx_at(int id, float x, float y, float z, int vol)
{
    V3 v = r_to_view(v3(x, y, z));
    float d = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z), a = 1.0f - d / 32.0f, pan;
    if (a <= 0.0f) return;
    pan = d > 0.5f ? v.x / d * 80.0f : 0.0f;
    audio_sfx(id, (int)((float)vol * a * a), (int)pan);
}
static int sfx_pick(int first, int n) { return first + (int)(srnd() * (float)n) % n; }
static void hero_voice_attack(int power)
{
    if (power) audio_sfx(hero_sex ? SFX_M_FORTE : SFX_H_FORTE, 85, 0);
    else if (srnd() < 0.55f) audio_sfx(sfx_pick(hero_sex ? SFX_M_ATAQUE1 : SFX_H_ATAQUE1, 3), 70, 0);
}

static int unarmed(void) { return equipped[EQ_WEAPON] < 0; }

/* sem escudo a arma vai nas duas maos: bate mais forte e desequilibra mais, mas defende menos */
#define DUAS_DANO 1.30f
static int duas_maos(void) { return equipped[EQ_WEAPON] >= 0 && equipped[EQ_SHIELD] < 0; }

static int armor_def(void)
{
    int c, d = 0;
    for (c = 0; c < EQ_NCAT; c++) if (equipped[c] >= 0) d += items[equipped[c]].def;
    return duas_maos() ? d * 3 / 4 : d;
}

static float weapon_dmg(void) { return equipped[EQ_WEAPON] >= 0 ? items[equipped[EQ_WEAPON]].dmg * (duas_maos() ? DUAS_DANO : 1.0f) : 0.45f; }
static float weapon_speed(void) { return equipped[EQ_WEAPON] >= 0 ? items[equipped[EQ_WEAPON]].speed : 1.0f; }

static void equip_item(int it)
{
    const Item *t = &items[it];
    if (t->cat == EQ_CAPE && !CAPES) return;
    equipped[t->cat] = it;
    if (t->cat == EQ_ARMOR) flap_reset(&pl_flap);
    if (t->cat == EQ_CAPE) { pl_cloth.color = t->cape; cloth_reset(&pl_cloth); }
}

/* os vestidos ja estao no bau da heroina */
static void vestidos_dela(void)
{
    owned[IT_VESTIDO_AZUL] = owned[IT_VESTIDO_CAMPO] = (unsigned char)hero_sex;
    if (!hero_sex && item_dela(equipped[EQ_ARMOR])) equip_item(IT_TRAVEL);
}

static void give_item(int it)
{
    char buf[64];
    if (owned[it] || (items[it].cat == EQ_CAPE && !CAPES)) return;
    owned[it] = 1;
    sprintf(buf, "Novo equipamento: %s", items[it].name);
    msg_push(buf);
}

/* recompensa: o item, ou ouro se o jogador ja tiver comprado */
static void reward_item(int it, int gold)
{
    char buf[64];
    if (!owned[it]) { give_item(it); return; }
    pl.gold += gold;
    sprintf(buf, "+%d ouro (você já tem: %s)", gold, items[it].name);
    msg_push(buf);
}

/* rosto do heroi: os ajustes escolhidos, a versao pronta para as malhas e as marcas (SkinLook.marca) */
static RostoV hero_rosto;
static Rosto hero_ro;
static unsigned char hero_marca[LM_N];
/* roupa de baixo: cor do linho (multiplica a textura) */
#define N_LINHO 7
static const Col linho_vals[N_LINHO] = { { 128, 128, 128 }, { 158, 163, 172 }, { 92, 84, 76 }, { 70, 92, 124 }, { 88, 108, 74 }, { 138, 66, 60 }, { 56, 56, 60 } };      /* cru, branco, castanho, azul, verde, vinho, preto */
static int hero_linho;
static int cria_veste = 1;               /* no criador: 0 = de roupa de baixo */
/* traje que aparece (-1 = roupa de baixo) */
static int hero_traje(void) { return state == ST_CREATE && !cria_veste ? -1 : equipped[EQ_ARMOR]; }
/* corpo: musculos, peso e altura, de -5 a 5 */
enum { CO_MUSCULO, CO_PESO, CO_ALTURA, N_CORPO };
static signed char hero_corpo[N_CORPO];
static float corpo_escala(const signed char *c) { return 1.0f + 0.011f * (float)c[CO_ALTURA]; }
static void corpo_poe(SkinAnim *a, const signed char *c)
{
    float m = (float)c[CO_MUSCULO], p = (float)c[CO_PESO];
    a->corpo[0] = 0.024f * m + 0.016f * p; a->corpo[1] = 0.012f * m + 0.019f * p; a->corpo[2] = 0.006f * m + (p > 0.0f ? 0.041f : 0.022f) * p;
}

static void equip_defaults(void)
{
    int i;
    for (i = 0; i < N_ITEMS; i++) owned[i] = 0;
    for (i = 0; i < EQ_NCAT; i++) equipped[i] = -1;
    owned[IT_TRAVEL] = owned[IT_SWORD_IRON] = owned[IT_SHIELD_WOOD] = owned[IT_BOW_HUNT] = 1;
    owned[IT_CAPE_BROWN] = CAPES;
    equip_item(IT_TRAVEL);
    equip_item(IT_CAPE_BROWN);
    equip_item(IT_SWORD_IRON);
    equip_item(IT_SHIELD_WOOD);
    equip_item(IT_BOW_HUNT);
    vestidos_dela();
#ifdef HOST_BUILD
    if (getenv("ALLITEMS")) for (i = 0; i < N_ITEMS; i++) owned[i] = CAPES || items[i].cat != EQ_CAPE;   /* teste no simulador */
    if (getenv("HEROSEX")) { hero_sex = atoi(getenv("HEROSEX")); vestidos_dela(); }
    if (getenv("HEROHAIR")) hero_hair = atoi(getenv("HEROHAIR"));
    if (getenv("HEROSKIN")) hero_skin = atoi(getenv("HEROSKIN"));
    if (getenv("HEROBEARD")) hero_beard = atoi(getenv("HEROBEARD"));
    if (getenv("HEROHCOL")) hero_hcol = atoi(getenv("HEROHCOL"));
    if (getenv("HEROIRIS")) hero_iris = atoi(getenv("HEROIRIS"));
    { const char *q = getenv("HEROCORPO"); for (i = 0; q && *q && i < N_CORPO; i++) { hero_corpo[i] = (signed char)atoi(q); q = strchr(q, ':'); if (q) q++; } }      /* teste: musculos:peso:altura */
    { const char *q = getenv("HEROMARCA"); for (i = 0; q && *q && i < LM_N; i++) { hero_marca[i] = (unsigned char)atoi(q); q = strchr(q, ':'); if (q) q++; } }      /* teste: idade:sardas:maquiagem:cicatriz:pintura:tinta */
    if (getenv("HEROARMOR")) { equip_item(atoi(getenv("HEROARMOR"))); equipped[EQ_CAPE] = -1; }
    if (getenv("HEROHOOD")) { owned[IT_HOOD] = 1; equip_item(IT_HOOD); }
    if (getenv("HEROITENS")) { const char *q = getenv("HEROITENS"); while (q && *q) { i = atoi(q); if (i < 0) equipped[items[-i].cat] = -1; else { owned[i] = 1; equip_item(i); } q = strchr(q, ','); if (q) q++; } }   /* teste: veste estes (-n: tira) */
    if (getenv("HERONOGEAR")) equipped[EQ_WEAPON] = equipped[EQ_SHIELD] = equipped[EQ_BOW] = -1;   /* previa da roupa */
#endif
}

static const SkinModel *hero_model(void) { return hero_sex ? &skin_hero_f : &skin_hero_m; }

/* arma (shield=0) ou escudo (shield=1) na mao? durante sacar/guardar cada um troca num momento do movimento */
static int in_hand(int shield)
{
    if (state == ST_EQUIP) return !pl.bow_mode;
    if (pl.draw_t > 0.0f)
        return (pl.draw_len - pl.draw_t >= (shield ? pl.shield_swap : pl.draw_swap)) ? pl.draw_to : !pl.draw_to;
    return pl.drawn;
}

static int bow_hand(void) { return pl.bow_mode && pl.bow_in; }      /* arco na mao */
static int nas_duas(void) { return pl.drawn && !pl.bow_mode && duas_maos(); }      /* arma na mao, segura pelas duas */
/* o mesmo movimento com a arma nas duas maos */
static int com_duas(int clip)
{
    static const unsigned char par[7][2] = { { CLIP_HOP_B, CLIP_TW_HOP }, { CLIP_HIT, CLIP_TW_HIT }, { CLIP_HIT_R, CLIP_TW_HIT_R }, { CLIP_STAGGER, CLIP_TW_STAGGER },
                                             { CLIP_JUMP, CLIP_TW_JUMP }, { CLIP_FALL, CLIP_TW_FALL }, { CLIP_LAND, CLIP_TW_LAND } };
    int i;
    for (i = 0; nas_duas() && i < 7; i++) if (par[i][0] == clip) return par[i][1];
    return clip;
}
static int armed(void) { return pl.drawn || bow_hand(); }

/* de capuz? ele faz parte da malha de cada traje (sem traje nao ha onde prender) */
static int hero_hood(void) { return equipped[EQ_HOOD] == IT_HOOD && hero_traje() >= 0 && state != ST_CREATE; }

/* cabelo que aparece (-1 = nenhum: raspado, careca ou escondido). Debaixo do gorro da tunica de la so sobra o que passa dele: os
   compridos aparecem soltos */
static int cabelo_visto(int sexo, int estilo, int gorro)
{
    static const unsigned char comprido[2][N_CABELO] = { { 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 1 }, { 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 1, 0 } };
    if (gorro) return comprido[sexo][estilo] ? N_CABELO + 1 : -1;
    return estilo >= 0 && cabelo_malha[sexo][estilo][0].ntris ? estilo : -1;
}
static int hero_gorro(void) { return hero_traje() == IT_WOOL && !hero_hood() && state != ST_CREATE; }
static int hero_cabelo(void)
{
    if (hero_hood()) return cabelo_couro[hero_sex][hero_hair] > 0.8f ? N_CABELO : -1;      /* rente, para nao furar o capuz */
    return cabelo_visto(hero_sex, hero_hair, hero_gorro());
}

/* cores e raizes da cabeca: o couro cabeludo escurece debaixo do cabelo (tapado = capuz ou gorro) */
static void look_cabeca(SkinLook *l, int sexo, int cabelo, int cor, int barba, int iris, int tapado)
{
    l->hair = hcol_vals[cor];
    l->iris = iris_vals[iris];
    l->couro = cabelo_couro[sexo][cabelo];
    if (tapado && l->couro > 0.0f && l->couro < 0.85f) l->couro = 0.85f;
    l->barba = sexo ? 0.0f : barba_tinta[barba];
    l->rosto = 0;                       /* o do modelo; rosto_look troca */
    memset(l->rv, 0, sizeof l->rv);
    memset(l->marca, 0, sizeof l->marca);
    l->semcolo = l->musculo = 0;
}

static unsigned hero_parts(void)
{
    unsigned m = 1u;
    int c, hand = in_hand(0), shand = in_hand(1);
    for (c = 0; c < EQ_NCAT; c++) {
        int p;
        if (equipped[c] < 0 || !(p = items[equipped[c]].part)) continue;
        if (state == ST_CREATE && (c == EQ_WEAPON || c == EQ_SHIELD)) continue;      /* no criador nada tapa o cabelo */
        if (c == EQ_WEAPON) {
            m |= 1u << (hand ? p : HP_SHE_IRON + (p - HP_WPN_IRON));
            if (p == HP_WPN_IRON) m |= 1u << HP_SCAB_IRON;
            if (p == HP_WPN_STEEL) m |= 1u << HP_SCAB_STEEL;
        } else if (c == EQ_SHIELD) m |= 1u << (shand ? p : HP_SHB_WOOD + (p - HP_SHD_WOOD));
        else m |= 1u << p;
    }
    m |= 1u << HP_HEAD;
    m = (m & ~1u) | (1u << HP_OF_P2);                     /* roupa inteira, ja com as maos; sem nada, a de baixo (hero_outfit_sync) */
    if (hero_sex && item_dela(hero_traje())) m |= 1u << HP_SAIA;
#ifdef HOST_BUILD
    if (getenv("HIDEBODY")) m &= ~1u;
#endif
    if (hero_cabelo() >= 0) m |= 1u << HP_HAIR;
    if (!hero_sex && barba_malha[hero_beard][0].ntris) m |= 1u << HP_BEARD;
    if (hero_marca[LM_IDADE] | hero_marca[LM_SARDAS] | hero_marca[LM_MAQUIAGEM] | hero_marca[LM_CICATRIZ] | hero_marca[LM_PINTURA]) m |= 1u << HP_MARCAS;
    if (equipped[EQ_BOW] >= 0 && state != ST_CREATE) m |= (1u << HP_BOW) | (1u << HP_QUIVER) | (pl.aim_t > 0.15f ? 1u << HP_ARROW : 0u);
    return m;
}

/* armadura com aba de pano na frente (tecido simulado) */
static int hero_flap(void)
{
    return 0;      /* so a armadura de ferro antiga tinha */
}

static void rosto_look(SkinLook *l, const Rosto *r)
{
    l->rosto = r;
    if (r) { l->rv[0] = r->ver[1]; l->rv[1] = r->ver[2]; l->rv[2] = r->ver[3]; }
}
static void hero_rosto_muda(void)
{
#ifdef HOST_BUILD
    const char *q = getenv("ROSTO");           /* teste: "ajuste=valor,..." */
    while (q && *q) { int a = 0, b = 0; if (sscanf(q, "%d=%d", &a, &b) == 2 && a >= 0 && a < N_ROSTO) hero_rosto.v[a] = (signed char)b; q = strchr(q, ','); if (q) q++; }
#endif
    rosto_prepara(&hero_ro, hero_sex, &hero_rosto);
}

static SkinLook hero_look(void)
{
    SkinLook l;
    int traje = hero_traje();
    if (hero_ro.sexo != hero_sex || !hero_ro.ver[0]) { hero_rosto_muda(); hero_ro.ver[0] = 1; }
    l.skin = skin_vals[hero_skin];
    look_cabeca(&l, hero_sex, hero_hair, hero_hcol, hero_beard, hero_iris, hero_hood() || hero_gorro());
    rosto_look(&l, &hero_ro);
    memcpy(l.marca, hero_marca, sizeof l.marca);
    if (traje >= 0) l.armor = state == ST_CREATE && traje == IT_WOOL ? pal_nocap : items[traje].pal;      /* no criador nada tapa o cabelo */
    else {                                      /* roupa de baixo: a pele tem o tom escolhido */
        static Col pal[7];
        Col t = PELE_TOM;
        int i;
        for (i = 0; i < 7; i++) pal[i] = linho_vals[hero_linho];
        pal[FIT_BOOTS - 1] = col(t.r * l.skin.r, t.g * l.skin.g, t.b * l.skin.b);
        l.armor = pal;
        l.musculo = hero_corpo[CO_MUSCULO];
        l.semcolo = 1;
    }
    if (hero_hood() && (equipped[EQ_ARMOR] == IT_WOOL || equipped[EQ_ARMOR] == IT_HUNTER)) l.armor = pal_nocap;   /* o gorro e a gola virada dao lugar ao capuz */
    l.under = col(196, 186, 162);
    return l;
}

static const char *heroi(void) { return hero_sex ? "heroína" : "herói"; }

/* ---------- dia e noite (um dia inteiro em ~10,5 minutos) ----------
   gtime * 0,01 e o angulo do sol: 0 = nascer (6h), pi/2 = meio-dia, pi = por do sol (18h) */
static float sun_sin(void) { return sinf(gtime * 0.01f); }
static float daylight(void) { float x = (sun_sin() + 0.22f) / 0.54f; x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3.0f - 2.0f * x); }
static float dusk(void) { float k = sun_sin() / 0.24f; return expf(-k * k); }      /* nascer e por do sol */
static float night_k(void) { return 1.0f - daylight(); }
static void clock_hm(int *h, int *m)
{
    float ph = fmodf(gtime * 0.01f, 6.2831853f), hr = 6.0f + ph / 6.2831853f * 24.0f;
    if (hr >= 24.0f) hr -= 24.0f;
    *h = (int)hr; *m = (int)((hr - (float)*h) * 60.0f);
}
static unsigned prev_buttons;

static char msgs[MAX_MSG][64];
static float msg_t[MAX_MSG];
static char notice[64];
static float notice_t;

static int quest;          /* 0..5 */
static int wolves_killed, has_amulet, boss_dead;

/* missoes das vilas novas (uma por vila): 0 = nao pegou, 1 = em andamento, 2 = pronta para entregar,
   3 = concluida */
enum { SQ_MACHADO, SQ_LOBOS, SQ_TUMULO, N_SQ };
static int sq_state[N_SQ], sq_count[N_SQ];
static const char *const sq_title[N_SQ] = { "O MACHADO DE ERIK", "LOBOS DE VENTOALTO", "O TÚMULO INQUIETO" };
static const char *const sq_place[N_SQ] = { "FREIXAL", "VENTOALTO", "BRUMAFUNDA" };
/* mapa (carta.h): lugares que aparecem nele e os ja visitados (bit = indice em lugares[]); marca do jogador, tambem na bussola */
#define LUGARES_INICIO 0xfu               /* as quatro vilas todo mundo conhece */
static unsigned lugar_visto = LUGARES_INICIO, lugar_ido = 1u;
static int destino_on;
static float destino_x, destino_z;
static const int sq_need[N_SQ] = { 1, 4, 3 };
static const int sq_giver[N_SQ] = { 6, 8, 11 };     /* ERIK, LEIF e YRSA (ordem de villagers_init) */
static int cur_place = -1;                           /* lugar com nome onde o jogador esta */
static void save_probe(void);

/* NPC */
static float npc_x, npc_z, npc_yaw;

/* dialogo */
static const char *dlg_lines[6];
static int dlg_n, dlg_i, dlg_after;
static void villagers_init(void);
static int villagers_stream(int pode);
static void npc_init(void);
static void bandits_init(void);
static void deads_init(void);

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

/* ------------------------------------------------------------------ */
/* efeitos (particulas com as texturas do Kenney Particle Pack, CC0)    */
/* ------------------------------------------------------------------ */
/* sorteio proprio dos efeitos: nao mexe na sequencia do jogo (inimigos, ouro) */
static unsigned fx_seed = 7u;
static float fxr(void)
{
    fx_seed = fx_seed * 1664525u + 1013904223u;
    return (float)((fx_seed >> 8) & 0xFFFF) / 65535.0f;
}

static int pt_next;

static Particle *pt_new(void)
{
    int k;
    for (k = 0; k < MAX_PT; k++) {
        Particle *p = &pt[(pt_next + k) % MAX_PT];
        if (p->life <= 0.0f) { pt_next = (pt_next + k + 1) % MAX_PT; return p; }
    }
    pt_next = (pt_next + 1) % MAX_PT;    /* cheio: troca a mais antiga */
    return &pt[pt_next];
}

static Particle *fx(V3 p, V3 v, float life, float size, float grow, float grav, Col c, Col c2, int cell, int add, int a)
{
    Particle *q = pt_new();
    q->p = p; q->v = v;
    q->life = q->max = life;
    q->size = size; q->grow = grow; q->grav = grav; q->drag = 0.0f;
    q->c = c; q->c2 = c2;
    q->cell = (unsigned char)cell; q->add = (unsigned char)add; q->a = (unsigned char)a; q->kind = 0;
    return q;
}

static float rsym(float a) { return (fxr() - 0.5f) * 2.0f * a; }

/* sangue: respingos que saem na direcao do golpe e caem */
static void fx_blood(V3 p, float dx, float dz, int n, Col c)
{
    int k;
    for (k = 0; k < n; k++) {
        V3 v = v3(dx * (1.0f + fxr() * 2.0f) + rsym(1.4f), 0.8f + fxr() * 2.2f, dz * (1.0f + fxr() * 2.0f) + rsym(1.4f));
        Particle *q = fx(p, v, 0.5f + fxr() * 0.35f, 0.1f + fxr() * 0.14f, 0.3f, 11.0f, c,
                         col(c.r * 0.6f, c.g * 0.5f, c.b * 0.5f), FX_BLOOD, 0, 120);
        q->drag = 1.5f;
    }
    for (k = 0; k < n / 2; k++)   /* gotas pequenas e rapidas */
        fx(p, v3(dx * 2.5f + rsym(2.0f), 1.0f + fxr() * 2.5f, dz * 2.5f + rsym(2.0f)), 0.35f + fxr() * 0.2f,
           0.035f, 0.0f, 13.0f, c, c, FX_BLOOD, 0, 128);
}

/* faiscas: pontos quentes que espirram e somem */
static void fx_sparks(V3 p, int n, Col c)
{
    int k;
    for (k = 0; k < n; k++) {
        V3 v = v3(rsym(4.5f), 1.0f + fxr() * 3.5f, rsym(4.5f));
        Particle *q = fx(p, v, 0.25f + fxr() * 0.3f, 0.05f + fxr() * 0.03f, -0.08f, 9.0f, c, col(255, 90, 20), FX_GLOW, 1, 128);
        q->drag = 2.0f;
    }
}

/* brilho que sobe (pocoes, bau) */
static void fx_sparkle(V3 p, int n, Col c)
{
    int k;
    for (k = 0; k < n; k++)
        fx(v3(p.x + rsym(0.35f), p.y + rsym(0.5f), p.z + rsym(0.35f)), v3(rsym(0.3f), 0.6f + fxr() * 0.8f, rsym(0.3f)),
           0.6f + fxr() * 0.6f, 0.08f + fxr() * 0.06f, -0.05f, -0.4f, c, c, FX_GLOW, 1, 110);
}

/* chamas: sobem, encolhem e passam de amarelo para vermelho */
static void fx_flame(V3 p, float s)
{
    Particle *q = fx(v3(p.x + rsym(0.12f * s), p.y + fxr() * 0.08f * s, p.z + rsym(0.12f * s)),
                     v3(rsym(0.15f), (0.7f + fxr() * 0.6f) * s, rsym(0.15f)), 0.45f + fxr() * 0.35f,
                     (0.32f + fxr() * 0.18f) * s, -0.35f * s, -0.6f, col(255, 214, 120), col(210, 50, 16), FX_FIRE, 1, 110);
    q->kind = 1;   /* acende e apaga devagar */
}

static void fx_smoke(V3 p, float s, int a)
{
    Particle *q = fx(v3(p.x + rsym(0.1f), p.y, p.z + rsym(0.1f)), v3(rsym(0.15f) + 0.25f, (0.5f + fxr() * 0.3f) * s, rsym(0.15f)),
                     2.4f + fxr() * 1.4f, 0.3f * s, 0.45f * s, -0.05f, col(70, 68, 66), col(128, 128, 130), FX_SMOKE, 0, a);
    q->kind = 1;
}

/* explosao de fogo (bola de fogo acertando) */
static void fx_burst(V3 p)
{
    int k;
    for (k = 0; k < 12; k++) {
        Particle *q = fx(p, v3(rsym(3.0f), rsym(2.0f) + 1.0f, rsym(3.0f)), 0.35f + fxr() * 0.3f, 0.35f + fxr() * 0.25f, 0.6f,
                         -1.0f, col(255, 220, 130), col(200, 50, 15), FX_FIRE, 1, 128);
        q->drag = 3.0f;
    }
    fx_sparks(p, 10, col(255, 210, 120));
    for (k = 0; k < 3; k++) fx_smoke(p, 1.4f, 70);
}

static void sprite_at(V3 p, float size, int cell, Col c, int a, int add);

/* compatibilidade: chamadas antigas viram brilho */
static void spawn_particles(V3 p, int n, Col c, float speed)
{
    (void)speed;
    fx_sparkle(p, n, c);
}

static int escala, barrou;             /* o heroi pode escalar (ver preso_confere); uma encosta segurou o passo dele */
static int terrain_ok(float ox, float oz, float nx, float nz)
{
    float hn = world_height(nx, nz);
    if (nx < WORLD_MIN + 4.0f || nz < WORLD_MIN + 4.0f || nx > WORLD_MAX - 4.0f || nz > WORLD_MAX - 4.0f) return 0;   /* fim do mundo (4096 m) */
    if (hn < W_WATER - 0.9f) return 0;
    if (hn > world_height(ox, oz) && world_normal(nx, nz).y < (hn > 70.0f ? 0.56f : 0.64f)) { barrou = 1; return escala; }      /* na serra alta da para subir mais */
    return 1;
}

/* move (x,z) por (dx,dz) respeitando terreno e objetos */
static void move_body(float *x, float *z, float dx, float dz, float radius)
{
    float nx, nz;
    nx = *x + dx; nz = *z + dz;
    if (terrain_ok(*x, *z, nx, nz)) { *x = nx; *z = nz; }
    else if (terrain_ok(*x, *z, nx, *z)) *x = nx;
    else if (terrain_ok(*x, *z, *x, nz)) *z = nz;
    nx = *x; nz = *z;
    world_collide(&nx, &nz, radius);
    if (terrain_ok(*x, *z, nx, nz)) { *x = nx; *z = nz; }
    *x = clampf(*x, WORLD_MIN + 4.0f, WORLD_MAX - 4.0f); *z = clampf(*z, WORLD_MIN + 4.0f, WORLD_MAX - 4.0f);   /* a cordilheira fecha o mapa */
}

/* Fenda de paredao, vao entre uma pedra e a encosta: descer sempre pode, subir nem sempre, e ali o heroi ficaria preso. Quando uma encosta
   segura o passo dele por um tempo, o jogo percorre os arredores com calma (passos de meio metro, poucos por quadro, com as mesmas regras
   de andar) e, se nao houver mesmo saida, deixa escalar ate ele sair dali */
#define PR_N 96
#define PR_MAX 700
static struct { float x, z, cx, cz, t; int fase, q0, q1; short q[PR_MAX]; unsigned char v[PR_N][PR_N / 8]; } preso;
static int preso_marca(int i, int j) { int b = preso.v[i][j >> 3] >> (j & 7) & 1; preso.v[i][j >> 3] |= (unsigned char)(1 << (j & 7)); return b; }
static void preso_confere(float ox, float oz, float anda, float dt)
{
    static const signed char dir[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int k, d;
    if (preso.fase == 2) {             /* escalando: ate pisar em chao bom fora do buraco */
        int i = (int)floorf((pl.x - preso.cx) * 2.0f + 0.5f) + PR_N / 2, j = (int)floorf((pl.z - preso.cz) * 2.0f + 0.5f) + PR_N / 2;
        if (i < 0 || j < 0 || i >= PR_N || j >= PR_N || (!(preso.v[i][j >> 3] >> (j & 7) & 1) && world_normal(pl.x, pl.z).y > 0.70f)) { preso.fase = 0; preso.t = 0.0f; }
        return;
    }
    if (preso.fase == 0) {
        if (dist2d(pl.x, pl.z, preso.x, preso.z) > 12.0f) { preso.x = pl.x; preso.z = pl.z; preso.t = fminf(preso.t, 0.0f); }
        if (preso.t < 0.0f) preso.t = fminf(preso.t + dt, 0.0f);
        else if (barrou && anda > 0.3f && dist2d(pl.x, pl.z, ox, oz) < 1.2f * dt) preso.t += dt;
        else preso.t = fmaxf(preso.t - 0.2f * dt, 0.0f);
        if (preso.t < 2.5f) return;
        memset(preso.v, 0, sizeof(preso.v));
        preso.fase = 1; preso.cx = pl.x; preso.cz = pl.z; preso.q0 = 0; preso.q1 = 1; preso.q[0] = PR_N / 2 * PR_N + PR_N / 2;
        preso_marca(PR_N / 2, PR_N / 2);
        return;
    }
    for (k = 0; k < 5 && preso.q0 < preso.q1; k++) {
        int c = preso.q[preso.q0++], i = c / PR_N, j = c % PR_N;
        float x = preso.cx + (float)(i - PR_N / 2) * 0.5f, z = preso.cz + (float)(j - PR_N / 2) * 0.5f;
        for (d = 0; d < 4; d++) {
            int a = i + dir[d][0], b = j + dir[d][1];
            float px = x + 0.5f * (float)dir[d][0], pz = z + 0.5f * (float)dir[d][1], nx = px, nz = pz;
            if (a < 0 || b < 0 || a >= PR_N || b >= PR_N || preso.q1 >= PR_MAX) { preso.fase = 0; preso.t = -8.0f; return; }        /* ha caminho: so nao da para subir ali */
            if ((preso.v[a][b >> 3] >> (b & 7) & 1) || !terrain_ok(x, z, px, pz)) continue;
            world_collide(&nx, &nz, 0.40f);
            if (fabsf(nx - px) + fabsf(nz - pz) > 0.06f) continue;
            preso_marca(a, b); preso.q[preso.q1++] = (short)(a * PR_N + b);
        }
    }
    if (preso.q0 >= preso.q1) { preso.fase = 2; msg_push("Você acha apoio nas pedras e consegue subir"); }
}

static float turn_to(float cur, float target, float maxstep);
static int marcha_do_clipe(int clip);
static float ernd(void);
static void fx_earth(V3 p, int n, float force, float spread);

/* inimigo andando para o alvo (dx, dz a distancia d). Quando uma pedra, lapide ou cerca segura o passo, contorna por um lado */
static void chase_step(Enemy *e, float dx, float dz, float d, float step, float dt)
{
    float ux = dx / d, uz = dz / d, ox = e->x, oz = e->z, mx, mz;
    if (e->side_t > 0.0f) {
        float vx = ux * 0.2f + uz * 0.98f * e->side, vz = uz * 0.2f - ux * 0.98f * e->side;
        ux = vx; uz = vz;
        e->side_t -= dt;
        e->yaw = turn_to(e->yaw, atan2f(ux, uz), 9.0f * dt);
    }
    move_body(&e->x, &e->z, ux * step, uz * step, kinds[e->type].body);
    mx = e->x - ox; mz = e->z - oz;
    if (mx * mx + mz * mz < step * step * 0.2f) {
        e->stuck += dt;
        if (e->stuck > 0.12f) {
            float c = mx * uz - mz * ux;             /* para que lado o obstaculo ja empurrava */
            e->stuck = 0.0f;
            if (e->side_t > 0.0f) e->side = -e->side;
            else e->side = fabsf(c) > step * 0.05f ? (c > 0.0f ? 1.0f : -1.0f) : ernd() < 0.5f ? 1.0f : -1.0f;
            e->side_t = 0.45f + ernd() * 0.5f;
        }
    } else if (e->stuck > 0.0f) e->stuck -= dt * 0.5f;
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

/* nivel da regiao: perto de Pedrafria 1, no meio do mapa 2, nos cantos 3 */
static int region_level(float x, float z)
{
    float d = dist2d(x, z, VILLAGE_X, VILLAGE_Z);
    return d < 170.0f ? 1 : d < 340.0f ? 2 : 3;
}

/* RNG so dos bandidos e animais (o do jogo continua com a mesma sequencia de antes) */
static unsigned erng = 9137u;
static float ernd(void) { erng = erng * 1103515245u + 12345u; return (float)((erng >> 8) & 0xFFFF) / 65536.0f; }

static int add_quiet;   /* inimigos novos (matilhas da mata, draugr da noite): sorteio proprio, como bandidos e animais */
static void rise_start(Enemy *e, float k);
static void cemetery_reset(void);
static void add_enemy(int type, float x, float z, int boss)
{
    Enemy *e;
    if (n_en >= MAX_EN) return;
#ifdef HOST_BUILD
    if (getenv("SEMINIM")) return;      /* fotos no simulador, sem inimigos */
#endif
    e = &en[n_en++];
    if (type >= EN_BANDIT || add_quiet) {    /* sem mexer na sequencia do RNG do jogo */
        memset(e, 0, sizeof(*e));
        e->type = type; e->alive = 1;
        e->x = e->homex = e->wx = x;
        e->z = e->homez = e->wz = z;
        e->y = world_height(x, z);
        e->yaw = ernd() * 6.28f;
        e->lvl = region_level(x, z);
        e->maxhp = e->hp = kinds[type].hp * (1.0f + 0.4f * (float)(e->lvl - 1));
        e->wander_t = ernd() * 3.0f;
        skin_init(&e->sa, CLIP_IDLE);
        e->sa.t = ernd() * 2.0f;
        cloth_setup(&e->cloth, 0.8f, 0.3f, 1, col(64, 58, 50));
        return;
    }
    memset(e, 0, sizeof(*e));
    e->type = type;
    e->alive = 1;
    e->boss = boss;
    e->x = e->homex = e->wx = x;
    e->z = e->homez = e->wz = z;
    e->y = world_height(x, z);
    e->yaw = rnd() * 6.28f;
    e->lvl = boss ? 1 : region_level(x, z);
    if (type == EN_WOLF) e->maxhp = 34.0f;
    else e->maxhp = boss ? BOSS_HP : 62.0f;
    e->maxhp *= 1.0f + 0.4f * (float)(e->lvl - 1);
    e->hp = e->maxhp;
    e->wander_t = rnd() * 3.0f;
    skin_init(&e->sa, CLIP_IDLE);
    e->sa.t = rnd() * 2.0f;
    if (boss) cloth_setup(&e->cloth, 1.0f, 0.45f, 1, col(112, 28, 30));
    else cloth_setup(&e->cloth, 0.8f, 0.3f, 1, col(64, 58, 50));
}

/* larga tudo o que estava fazendo: golpe, esquiva, arco, queda, mira */
static void heroi_para(void)
{
    pl.drawn = 0; pl.draw_t = 0.0f; pl.draw_q = 0;
    pl.bow_in = pl.bow_q = pl.rearma = 0; pl.bow_t = pl.bow_mira = pl.bow_some = 0.0f;
    pl.vy = 0.0f;
    pl.atk_t = pl.cast_t = pl.hurt = 0.0f;
    pl.combo = pl.combo_queued = pl.jumped = pl.atk_hold = 0;
    pl.hold_t = pl.walk_k = pl.stop_t = 0.0f;
    pl.dodge_t = pl.bonus_t = pl.buf_t = pl.guard_t = pl.ghit_t = pl.parry_t = pl.stun_t = pl.flinch_t = pl.vx = pl.vz = 0.0f;
    pl.air_t = pl.land_t = 0.0f;
    pl.aim_t = pl.shot_t = 0.0f;
    lock_t = -1;
    static float foto[2][SKIN_QF];
    skin_init(&pl_sa, CLIP_IDLE); pl_sa.foto = foto[0];
    skin_init(&pl_legs, CLIP_WALK); pl_legs.foto = foto[1];
    pl_sa.legs = &pl_legs;
    cloth_reset(&pl_cloth);
    flap_reset(&pl_flap);
}

static void reset_player(void)
{
    heroi_para();
    pl.x = START_X; pl.z = START_Z;
    pl.y = world_height(pl.x, pl.z);
    pl.yaw = 0.0f;
    pl.hp = pl.maxhp; pl.mp = pl.maxmp; pl.sp = pl.maxsp;
    cam_yaw = 0.0f;
    cam_pitch = 0.08f;
}

static void jogo_fundo(void);
void game_init(void)
{
    world_init();
    {
        SkinLook l0;
        l0.skin = skin_vals[0];
        look_cabeca(&l0, 0, CARECA, 0, 0, 0, 0);
        l0.armor = 0;                     /* antes ficava com lixo da pilha (ponteiro invalido) */
        l0.under = col(196, 186, 162);
        skin_marcas_init();
        skin_vu_prepare_lazy(&skin_hero_m, &l0);
        skin_vu_prepare_lazy(&skin_hero_f, &l0);
        skin_vu_prepare_lazy(&skin_wolf, 0);   /* bichos entram e saem da VU1 por distancia (beasts_stream) */
        skin_vu_prepare_lazy(&skin_fox, 0);
        skin_vu_prepare_lazy(&skin_deer, 0);
        skin_vu_prepare_lazy(&skin_stag, 0);
        skin_vu_prepare_lazy(&skin_husky, 0);
        skin_vu_prepare_lazy(&skin_cow, 0);
        skin_vu_prepare_lazy(&skin_bull, 0);
    }

    memset(&pl, 0, sizeof(pl));
    pl.maxhp = 100; pl.maxmp = 60; pl.maxsp = 100;
    pl.level = 1; pl.potions = 3; pl.mpots = 1; pl.spots = 1; pl.arrows = 20; pl.bow_mode = 0;
    reset_player();
    cam_dist = 3.4f;

    npc_x = VILLAGE_X - 1.0f;
    npc_z = VILLAGE_Z + 3.5f;
    npc_yaw = PI_F;
    skin_init(&npc_sa, CLIP_IDLE);
    cloth_setup(&npc_cloth, 1.15f, 0.3f, 0, col(70, 84, 60));
    cloth_setup(&pl_cloth, 0.95f, 0.35f, 0, col(128, 108, 82));
    equip_defaults();
    npc_init();
    villagers_init();
    bandits_init();
    deads_init();
    { int k; for (k = 0; k < 400 && villagers_stream(1); k++) {} }   /* moradores perto do inicio ja prontos */
    plat_fundo = jogo_fundo;

    n_en = 0;
    add_enemy(EN_WOLF, 514.0f, 510.0f, 0);
    add_enemy(EN_WOLF, 521.0f, 523.0f, 0);
    add_enemy(EN_WOLF, 527.0f, 506.0f, 0);
    add_enemy(EN_WOLF, 512.0f, 534.0f, 0);
    add_enemy(EN_WOLF, 533.0f, 518.0f, 0);
    {   /* cemiterio: todos enterrados, um em cada cova marcada, e o chefe no tumulo do fundo (cemetery_update) */
        V3 p;
        float a;
        int g;
        for (g = 0; g < CEM_GRAVES; g++) {
            world_grave(g, &p, &a);
            add_enemy(EN_DRAUGR, p.x, p.z, 0);
            en[n_en - 1].fl = EF_CEM; en[n_en - 1].grave = g;
        }
        world_boss_tomb(&p, &a);
        add_enemy(EN_DRAUGR, p.x, p.z, 1);
        en[n_en - 1].fl = EF_CEM;
        cemetery_reset();
    }
    { int i, p; static const float pk[4][3] = { {150,650,4},{700,700,3},{735,852,5},{120,350,4} };
      for (p = 0; p < 4; p++) for (i = 0; i < (int)pk[p][2]; i++)
        add_enemy(EN_WOLF, pk[p][0] + (i % 3 - 1) * 3.0f, pk[p][1] + (i / 3) * 3.0f, 0);
      for (i = p = 0; i < 14 && p < 400; p++) {
        float x = 85.0f + rnd() * 854.0f, z = 85.0f + rnd() * 760.0f, h;   /* longe da cordilheira e do mar */
        if (world_village_dist(x, z) < 45.0f || dist2d(x, z, CEM_X, CEM_Z) < 40.0f || dist2d(x, z, CAST_X, CAST_Z) < 55.0f || dist2d(x, z, FAZ_X, FAZ_Z) < 45.0f) continue;
        h = world_height(x, z);
        if (h < W_WATER + 0.8f || h > 40.0f || world_normal(x, z).y < 0.85f || road_dist(x, z) < 6.0f) continue;
        add_enemy(EN_DRAUGR, x, z, 0); i++;
      } }

    {   /* bandidos nos acampamentos, 3 em volta de cada fogueira */
        float pts[8][2];
        int i, k, n = world_camps(pts);
        for (i = 0; i < n && i < NCAMP_CHEST - 1; i++) {   /* bau do acampamento, ao lado da fogueira */
            float a = (float)i * 1.7f - 0.9f;
            camp_chests[i].x = pts[i][0] + sinf(a) * 2.6f;
            camp_chests[i].z = pts[i][1] + cosf(a) * 2.6f;
            camp_chests[i].y = world_height(camp_chests[i].x, camp_chests[i].z);
            camp_chests[i].yaw = a;   /* frente virada para fora da fogueira */
            camp_chests[i].opened = 0;
        }
        for (i = 0; i < n; i++)
            for (k = 0; k < 3; k++) {
                float a = (float)k * 2.094f + (float)i;
                add_enemy(EN_BANDIT, pts[i][0] + sinf(a) * 3.2f, pts[i][1] + cosf(a) * 3.2f, 0);
                en[n_en - 1].look = k;
            }
        {   /* o castelo abandonado de Valdrun: um bando maior no patio, e o bau deles no pe da muralha do norte */
            static const float bp[5][2] = { { 13.5f, 4.0f }, { 11.0f, -5.5f }, { 4.5f, 4.0f }, { 2.5f, -8.0f }, { -3.5f, 9.8f } };
            Chest *c = &camp_chests[NCAMP_CHEST - 1];
            c->x = CAST_X + 4.6f; c->z = CAST_Z - 13.3f; c->yaw = 0.0f; c->opened = 0;
            for (k = 0; k < 5; k++) { add_enemy(EN_BANDIT, CAST_X + bp[k][0], CAST_Z + bp[k][1], 0); en[n_en - 1].look = k % 3; }
        }
        /* mais lobos: matilhas de 3 ou 4 nas manchas de mata fechada (voltam para la depois de mortos) */
        add_quiet = 1;
        n = world_wolf_spots(pts, 7);
        for (i = 0; i < n; i++)
            for (k = 0; k < 3 + (i & 1); k++) {
                float a = (float)k * 1.9f + (float)i;
                add_enemy(EN_WOLF, pts[i][0] + sinf(a) * 2.6f, pts[i][1] + cosf(a) * 2.6f, 0);
                en[n_en - 1].fl = EF_HOME;
            }
        /* draugr da noite: guardados mortos; saem da terra perto do jogador quando escurece */
        for (i = 0; i < NIGHT_DRAUGR; i++) {
            add_enemy(EN_DRAUGR, 100.0f, 100.0f, 0);
            en[n_en - 1].fl = EF_NIGHT; en[n_en - 1].alive = 0; en[n_en - 1].dead_t = 999.0f;
        }
        add_quiet = 0;
    }
    {   /* animais do norte: perto das vilas so o cachorro (husky) e os bois
           (vacas e o touro), fixos e voltando para casa. Os silvestres
           (raposa, cerva, cervo) nao tem mais ponto fixo: sao vagas
           ambientes (ambient_animals) geradas nas matas ao redor do heroi
           no mundo inteiro, com reposicao continua. Pacificos: fogem,
           pastam e caem com recompensa pequena. */
        static const struct { int type; float x, z; } an[] = {
            { EN_HUSKY, 490, 524 }, { EN_HUSKY, 204, 204 }, { EN_HUSKY, 804, 304 }, { EN_HUSKY, 304, 804 },
            { EN_COW, 468, 536 }, { EN_COW, 286, 814 }, { EN_COW, 214, 186 }, { EN_COW, 814, 286 },
            { EN_BULL, 462, 545 },
        };
        int i;
        for (i = 0; i < (int)(sizeof(an) / sizeof(an[0])); i++) {
            add_enemy(an[i].type, an[i].x, an[i].z, 0);
            en[n_en - 1].fl = EF_HOME;
            en[n_en - 1].lvl = 1;
            en[n_en - 1].maxhp = en[n_en - 1].hp = kinds[an[i].type].hp;
        }
        /* vagas ambientes: 12 para no maximo 10 vivos (2 de reserva para a
           reposicao nao esperar o corpo do cacado sumir). Nascem mortas e
           longe; o gerenciador acorda cada uma alem da neblina. */
        add_quiet = 1;
        for (i = 0; i < 12; i++) {
            add_enemy(EN_DEER, WORLD_MIN + 40.0f, WORLD_MIN + 40.0f, 0);
            en[n_en - 1].fl = EF_AMBIENT;
            en[n_en - 1].alive = 0;
            en[n_en - 1].dead_t = 999.0f;
            en[n_en - 1].lvl = 1;
        }
        add_quiet = 0;
    }


    {   /* o bau do amuleto fica ao lado do tumulo do chefe */
        V3 p = world_cem_point(3.5f, -9.6f);
        chests[0].x = p.x; chests[0].z = p.z; chests[0].yaw = CEM_YAW - 0.5f;
    }
    chests[0].quest = 1;
    chests[1].x = 520.0f; chests[1].z = 548.0f; chests[1].yaw = 1.0f;
    {   /* cada bau e um objeto do cenario: nordico no cemiterio, de latao o escondido e o do castelo, de ferro os dos bandidos */
        int ci;
        for (ci = 0; ci < NCHEST + NCAMP_CHEST; ci++) {
            Chest *c = ci < NCHEST ? &chests[ci] : &camp_chests[ci - NCHEST];
            c->y = world_height(c->x, c->z);
            c->tampa = world_chest(ci == 0 ? 1 : ci == 1 || ci == NCHEST + NCAMP_CHEST - 1 ? 2 : 0, c->x, c->z, c->yaw);
        }
    }

    quest = 0;
    state = ST_TITLE;
    gtime = 0.0f;
    save_probe();      /* ha jogo salvo? (a tela de titulo oferece continuar) */
#ifdef HOST_BUILD
    if (getenv("ALTURAS")) {      /* "x,z x,z ...": altura, inclinacao e estorvo em cada ponto */
        const char *q = getenv("ALTURAS");
        float x, z, cx, cz;
        int n;
        while (sscanf(q, "%f,%f%n", &x, &z, &n) == 2) {
            cx = x; cz = z;
            fprintf(stderr, "ponto %.1f %.1f: altura %.2f normal %.2f livre %d mata %.2f\n", x, z, world_height(x, z), world_normal(x, z).y, !world_collide(&cx, &cz, 0.5f), world_forest_density(x, z));
            for (q += n; *q == ' '; q++) {}
        }
    }
    if (getenv("INIMIGOS")) { int i; for (i = 0; i < n_en; i++) fprintf(stderr, "inimigo %d tipo %d fl %d: %.1f %.1f altura %.2f normal %.2f\n", i, en[i].type, en[i].fl, en[i].x, en[i].z, world_height(en[i].x, en[i].z), world_normal(en[i].x, en[i].z).y); }
    if (getenv("HORA")) gtime = fmodf(((float)atof(getenv("HORA")) - 6.0f) / 24.0f * 6.2831853f + 6.2831853f, 6.2831853f) / 0.01f;
#endif
}

/* ------------------------------------------------------------------ */
/* missao e dialogos                                                   */
/* ------------------------------------------------------------------ */

static int dlg_who;
static float vil_px(int i);
static void talk_begin(const char *line);
static float vil_pz(int i);

static void dialog_start(int after)
{
    float tx = dlg_who >= 0 ? vil_px(dlg_who) : npc_x, tz = dlg_who >= 0 ? vil_pz(dlg_who) : npc_z;
    dlg_i = 0;
    dlg_after = after;
    state = ST_DIALOG;
    talk_begin(dlg_lines[0]);
    pl.yaw = atan2f(tx - pl.x, tz - pl.z);
    pl.move = 0.0f;
}

static void talk_npc(void)
{
    static char line[96];
    dlg_who = -1;
    switch (quest) {
    case 0:
        dlg_lines[0] = "Viajante! Que bom ver um rosto novo em Pedrafria.";
        dlg_lines[1] = "Lobos famintos descem da floresta e atacam nossos rebanhos.";
        dlg_lines[2] = "Cace três deles e eu lhe pago bem. Eles rondam a mata a leste da vila.";
        dlg_n = 3; dialog_start(1);
        break;
    case 1:
        sprintf(line, "Ainda ouço os uivos... Faltam %d lobos. Procure na mata a leste.", 3 - wolves_killed);
        dlg_lines[0] = line;
        dlg_n = 1; dialog_start(0);
        break;
    case 2:
        dlg_lines[0] = "Você conseguiu! Tome estas moedas e duas poções.";
        dlg_lines[1] = "Mas há algo pior. No cemitério de Valdrun, a nordeste, os mortos despertaram.";
        dlg_lines[2] = "O Senhor Draugr dorme no túmulo do fundo e só se levanta se os outros caírem.";
        dlg_lines[3] = "Ele é muito mais forte que os outros e guarda o Amuleto de Valdrun. Traga-o a mim.";
        dlg_n = 4; dialog_start(3);
        break;
    case 3:
        dlg_lines[0] = "O cemitério fica a nordeste. Saia pelo portão leste e siga a placa da estrada.";
        dlg_lines[1] = "Se o Senhor Draugr erguer os braços, afaste-se: aquele golpe derruba qualquer um.";
        dlg_n = 2; dialog_start(0);
        break;
    case 4:
        dlg_lines[0] = "O Amuleto de Valdrun! Agora os mortos voltarão a dormir.";
        sprintf(line, "Pedrafria lhe deve a vida, %s. Aceite esta recompensa.", heroi());
        dlg_lines[1] = line;
        dlg_n = 2; dialog_start(5);
        break;
    default:
        sprintf(line, "Volte sempre, %s. As portas de Pedrafria estão abertas.", heroi());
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

static void open_shop(int kind);

/* inimigo de missao: os lobos rondam a toca; os mortos esperam enterrados nas covas em volta da pedra com runas */
static void add_quest_enemy(int q, float sx, float sz, float a)
{
    if (q == SQ_LOBOS) add_enemy(EN_WOLF, sx + sinf(a) * 2.5f, sz + cosf(a) * 2.5f, 0);
    else {
        a = floorf(a / 1.0472f + 0.5f) * 1.0472f + 0.3f;       /* a cova mais perto dessa direcao (graveyard_build em world.c) */
        add_enemy(EN_DRAUGR, sx + sinf(a) * 6.85f, sz + cosf(a) * 6.85f, 0);
        en[n_en - 1].fl = EF_SLEEP; en[n_en - 1].alive = 0; en[n_en - 1].dead_t = 999.0f;
    }
    en[n_en - 1].qtag = q + 1;
}

static void dialog_finished(void)
{
    state = ST_PLAY;
    if (dlg_after > 20 && dlg_after < 30) { open_shop(dlg_after - 20); return; }
    if (dlg_after >= 40 && dlg_after < 40 + N_SQ) {   /* pegou a missao da vila */
        int q = dlg_after - 40, n;
        char nb[64];
        float sx, sz;
        sq_state[q] = 1; sq_count[q] = 0;
        world_quest_site(q, &sx, &sz);
        for (n = 0; q != SQ_MACHADO && n < sq_need[q]; n++) {
            float a = (float)n * (6.2831853f / (float)sq_need[q]);
            add_quest_enemy(q, sx, sz, a);
        }
        sprintf(nb, "NOVA MISSÃO: %s", sq_title[q]);
        notice_show(nb);
        dlg_who = -1;
        return;
    }
    if (dlg_after >= 50 && dlg_after < 50 + N_SQ) {   /* entregou */
        int q = dlg_after - 50;
        char nb[64];
        sq_state[q] = 3;
        if (q == SQ_MACHADO) { pl.gold += 80; pl.potions += 2; msg_push("+80 ouro, +2 poções de cura"); gain_xp(60); }
        else if (q == SQ_LOBOS) { pl.gold += 100; pl.spots += 2; pl.potions += 1; msg_push("+100 ouro, +1 poção de cura, +2 de vigor"); gain_xp(80); }
        else { pl.gold += 120; pl.mpots += 3; pl.potions += 1; msg_push("+120 ouro, +1 poção de cura, +3 de magia"); gain_xp(100); }
        sprintf(nb, "MISSÃO CONCLUÍDA: %s", sq_title[q]);
        notice_show(nb);
        dlg_who = -1;
        return;
    }
    dlg_who = -1;
    switch (dlg_after) {
    case 1:
        quest = 1;
        notice_show("NOVA MISSÃO: LOBOS DA MATA");
        if (wolves_killed >= 3) quest = 2;
        break;
    case 3:
        pl.gold += 50; pl.potions += 2; pl.mpots += 1;
        msg_push("+50 ouro, +2 poções de cura, +1 de magia");
        reward_item(IT_LEATHER, 120);
        give_item(IT_HOOD);
        quest = 3;
        notice_show("NOVA MISSÃO: O AMULETO DE VALDRUN");
        break;
    case 5:
        pl.gold += 150;
        msg_push("+150 ouro");
        reward_item(IT_STEEL, 350);
        give_item(IT_MACE);
        give_item(IT_CAPE_FUR);
        gain_xp(100);
        quest = 5;
        state = ST_END;
        break;
    default: break;
    }
}

/* cemiterio: calmo, ondas de mortos, pausa antes de o tumulo abrir, tampa abrindo, chefe de pe, acabou */
enum { CS_CALM, CS_WAVES, CS_PAUSE, CS_TREMOR, CS_BOSS, CS_DONE };
static int cem_st, cem_kills;
static float cem_t, cem_lid_t, cem_away;

static const char *objective(void)
{
    static char buf[64];
    switch (quest) {
    case 0: return "Fale com Bjorn na vila";
    case 1: sprintf(buf, "Cace os lobos (%d/3)", wolves_killed); return buf;
    case 2: return "Volte e fale com Bjorn";
    case 3:
        if (boss_dead) return "Pegue o amuleto no baú";
        if (cem_st >= CS_TREMOR || cem_kills >= CEM_GRAVES) return "Derrote o Senhor Draugr";
        if (cem_kills > 0 || cem_st > CS_CALM) { sprintf(buf, "Derrote os mortos (%d/%d)", cem_kills, CEM_GRAVES); return buf; }
        return "Vá ao cemitério de Valdrun";
    case 4: return "Leve o amuleto a Bjorn";
    default: return "Missão concluída";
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

/* ---------- jogo salvo (Memory Card) ---------- */
/* versao 2 = versao 1 + arco (itens novos, flechas, modo); versao 3 = versao 2 + atalhos do direcional; versao 4 = versao 3 + rosto, corpo,
   marcas, lugares do mapa e baus dos acampamentos. As antigas continuam abrindo */
#define SAVE_VERSION 4
#define V1_ITEMS 14
#define V1_CATS 4
typedef struct {
    char magic[4];
    int version, size;
    unsigned int sum;
    float x, z, yaw, gtime;
    float hp, maxhp, mp, maxmp, sp, maxsp;
    int level, xp, gold, potions, mpots, spots;
    int sex, hair, hcol, skin, beard;
    int quest, wolves_killed, has_amulet, boss_dead;
    int chest_opened[NCHEST];
    int sq_state[N_SQ], sq_count[N_SQ];
    unsigned char owned[V1_ITEMS];
    signed char equipped[V1_CATS];
    int filtro, cam_mode;
    /* versao 2 */
    unsigned char owned2[8];          /* itens a partir de V1_ITEMS */
    signed char bow_eq, bow_mode;
    signed char hood_eq;              /* item do capuz + 1; 0 = sem (jogos salvos antes dele) */
    signed char pad;
    int arrows;
    /* versao 3 */
    signed char atalho[4];
    int iris, livre[2];
    /* versao 4 */
    signed char rosto[32];            /* os N_ROSTO primeiros valem */
    signed char corpo[4];
    unsigned char marca[8];
    int linho;
    unsigned int lugar_visto, lugar_ido, camp_bau;      /* bits: lugares no mapa e visitados; baus dos acampamentos ja abertos */
    int destino_on;
    float destino_x, destino_z;
    int livre4[8];
} SaveData;
typedef char save_cabe[N_ROSTO <= 32 && N_CORPO <= 4 && LM_N <= 8 && NCAMP_CHEST <= 32 ? 1 : -1];
static int save_size(int v)
{
    return v == 1 ? (int)offsetof(SaveData, owned2) : v == 2 ? (int)offsetof(SaveData, atalho) : v == 3 ? (int)offsetof(SaveData, rosto) : (int)sizeof(SaveData);
}
static int save_exists;

static unsigned int save_sum(const SaveData *d, int size)
{
    const unsigned char *p = (const unsigned char *)d;
    unsigned int h = 2166136261u;
    int i;
    for (i = 16; i < size; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

static int save_valid(const SaveData *d, int n)
{
    int sz;
    if (n < 16 || memcmp(d->magic, "LDN1", 4) || d->version < 1 || d->version > SAVE_VERSION) return 0;
    sz = save_size(d->version);
    return n == sz && d->size == sz && d->sum == save_sum(d, sz);
}

/* devolve o motivo do problema, ou 0 se gravou */
static const char *game_save(void)
{
    SaveData d;
    int i, r;
    memset(&d, 0, sizeof(d));
    memcpy(d.magic, "LDN1", 4);
    d.version = SAVE_VERSION; d.size = (int)sizeof(d);
    d.x = pl.x; d.z = pl.z; d.yaw = pl.yaw; d.gtime = gtime;
    d.hp = pl.hp; d.maxhp = pl.maxhp; d.mp = pl.mp; d.maxmp = pl.maxmp; d.sp = pl.sp; d.maxsp = pl.maxsp;
    d.level = pl.level; d.xp = pl.xp; d.gold = pl.gold; d.potions = pl.potions; d.mpots = pl.mpots; d.spots = pl.spots;
    d.sex = hero_sex; d.hair = hero_hair; d.hcol = hero_hcol; d.skin = hero_skin; d.beard = hero_beard;
    d.quest = quest; d.wolves_killed = wolves_killed; d.has_amulet = has_amulet; d.boss_dead = boss_dead;
    for (i = 0; i < NCHEST; i++) d.chest_opened[i] = chests[i].opened;
    for (i = 0; i < N_SQ; i++) { d.sq_state[i] = sq_state[i]; d.sq_count[i] = sq_count[i]; }
    for (i = 0; i < N_ITEMS; i++) { if (i < V1_ITEMS) d.owned[i] = owned[i]; else d.owned2[i - V1_ITEMS] = owned[i]; }
    for (i = 0; i < V1_CATS; i++) d.equipped[i] = (signed char)equipped[i];
    d.hood_eq = (signed char)(equipped[EQ_HOOD] + 1);
    d.bow_eq = (signed char)equipped[EQ_BOW]; d.bow_mode = (signed char)pl.bow_mode; d.arrows = pl.arrows;
    d.filtro = filtro; d.cam_mode = cam_mode;
    for (i = 0; i < 4; i++) d.atalho[i] = (signed char)atalho[i];
    d.iris = hero_iris;
    memcpy(d.rosto, hero_rosto.v, N_ROSTO); memcpy(d.corpo, hero_corpo, N_CORPO); memcpy(d.marca, hero_marca, LM_N); d.linho = hero_linho;
    d.lugar_visto = lugar_visto; d.lugar_ido = lugar_ido;
    for (i = 0; i < NCAMP_CHEST; i++) if (camp_chests[i].opened) d.camp_bau |= 1u << i;
    d.destino_on = destino_on; d.destino_x = destino_x; d.destino_z = destino_z;
    d.sum = save_sum(&d, (int)sizeof(d));
    r = plat_save_write(&d, (int)sizeof(d));
    if (r > 0) { save_exists = 1; return 0; }
    return plat_save_error();
}

static void save_probe(void)
{
    SaveData d;
    save_exists = save_valid(&d, plat_save_read(&d, (int)sizeof(d)));
}

/* o lugar mais perto onde da para ficar de pe */
static void chao_perto(float *x, float *z)
{
    float r, bx = *x, bz = *z;
    int a;
    world_collide(&bx, &bz, 0.45f);
    for (r = 0.0f; r < 90.0f; r += 1.5f)
        for (a = 0; a < (r > 0.0f ? 24 : 1); a++) {
            float px = bx + sinf((float)a * PI_F / 12.0f) * r, pz = bz + cosf((float)a * PI_F / 12.0f) * r, nx = px, nz = pz;
            if (world_height(px, pz) < W_WATER - 0.6f || world_normal(px, pz).y < 0.70f) continue;
            world_collide(&nx, &nz, 0.45f);
            if (fabsf(nx - px) + fabsf(nz - pz) > 0.05f) continue;
            *x = px; *z = pz;
            return;
        }
    *x = VILLAGE_X; *z = VILLAGE_Z - 11.0f;
}

/* marcas guardadas -> do heroi, cada uma dentro do que existe */
static void hero_marca_poe(const unsigned char *m)
{
    static const unsigned char n[LM_N] = { 3, 3, 4, N_CICATRIZ, N_PINTURA, N_TINTA };       /* a ordem dos LM_ */
    int i;
    for (i = 0; i < LM_N; i++) hero_marca[i] = m[i] < n[i] ? m[i] : 0;
}

static void reset_player(void);
static int game_load(void)
{
    SaveData d;
    int i, n = plat_save_read(&d, (int)sizeof(d));
    if (!save_valid(&d, n)) { msg_push(n ? "Jogo salvo danificado" : plat_save_error()); return 0; }
    hero_sex = d.sex & 1; hero_hair = d.hair; hero_hcol = d.hcol; hero_skin = d.skin; hero_beard = d.beard;
    if (hero_hair < 0 || hero_hair >= N_CABELO) hero_hair = 0;
    if (hero_hcol < 0 || hero_hcol >= N_HCOL) hero_hcol = 0;
    if (hero_skin < 0 || hero_skin >= N_SKIN) hero_skin = 0;
    if (hero_beard < 0 || hero_beard >= N_BARBA) hero_beard = 0;
    hero_iris = d.version >= 3 && d.iris > 0 && d.iris < N_IRIS ? d.iris : 0;
    if (d.version < 4) {                       /* de antes do editor de rosto e do mapa */
        memset(d.rosto, 0, (size_t)(sizeof d - offsetof(SaveData, rosto)));
        d.lugar_visto = LUGARES_INICIO; d.lugar_ido = 1u;
    }
    for (i = 0; i < N_ROSTO; i++) hero_rosto.v[i] = (signed char)(d.rosto[i] < -ROSTO_MAX ? -ROSTO_MAX : d.rosto[i] > ROSTO_MAX ? ROSTO_MAX : d.rosto[i]);
    for (i = 0; i < N_CORPO; i++) hero_corpo[i] = (signed char)(d.corpo[i] < -5 ? -5 : d.corpo[i] > 5 ? 5 : d.corpo[i]);
    hero_marca_poe(d.marca);
    hero_linho = d.linho >= 0 && d.linho < N_LINHO ? d.linho : 0;
    hero_rosto_muda();
    lugar_visto = d.lugar_visto | LUGARES_INICIO; lugar_ido = d.lugar_ido;
    destino_on = d.destino_on != 0; destino_x = d.destino_x; destino_z = d.destino_z;
    for (i = 0; i < NCAMP_CHEST; i++) camp_chests[i].opened = d.camp_bau >> i & 1;
    pl.maxhp = d.maxhp; pl.maxmp = d.maxmp; pl.maxsp = d.maxsp;
    reset_player();
    pl.x = d.x; pl.z = d.z; pl.yaw = d.yaw;
    chao_perto(&pl.x, &pl.z);                  /* jogo salvo antes de o mapa mudar: tira o heroi de dentro das casas, da agua e dos paredoes */
    pl.y = world_height(pl.x, pl.z);
    pl.hp = d.hp; pl.mp = d.mp; pl.sp = d.sp;
    pl.level = d.level; pl.xp = d.xp; pl.gold = d.gold; pl.potions = d.potions; pl.mpots = d.mpots; pl.spots = d.spots;
    gtime = d.gtime;
    quest = d.quest; wolves_killed = d.wolves_killed; has_amulet = d.has_amulet; boss_dead = d.boss_dead;
    for (i = 0; i < NCHEST; i++) chests[i].opened = d.chest_opened[i];
    if (d.version == 1) {        /* jogo de antes do arco: ganha o arco de caca e 20 flechas */
        memset(d.owned2, 0, sizeof(d.owned2));
        d.owned2[IT_BOW_HUNT - V1_ITEMS] = 1; d.bow_eq = IT_BOW_HUNT; d.bow_mode = 0; d.arrows = 20; d.hood_eq = 0;
    }
    for (i = 0; i < N_ITEMS; i++) owned[i] = i < V1_ITEMS ? d.owned[i] : d.owned2[i - V1_ITEMS];
    for (i = 0; i < EQ_NCAT; i++) {
        int it = i < V1_CATS ? d.equipped[i] : i == EQ_BOW ? d.bow_eq : i == EQ_HOOD ? d.hood_eq - 1 : -1;
        equipped[i] = -1;
        if (it >= 0 && it < N_ITEMS && owned[it] && items[it].cat == i) equip_item(it);
    }
    owned[IT_TRAVEL] = 1;
    vestidos_dela();
    pl.arrows = d.arrows; pl.bow_mode = d.bow_mode && equipped[EQ_BOW] >= 0;
    atalho_padrao();
    if (d.version >= 3) for (i = 0; i < 4; i++) atalho[i] = d.atalho[i];
    cemetery_reset();
    for (i = 0; i < N_SQ; i++) {
        int k;
        sq_state[i] = d.sq_state[i]; sq_count[i] = d.sq_count[i];
        if (sq_state[i] == 1 && i != SQ_MACHADO) {   /* inimigos que faltavam na missao da vila */
            float sx, sz;
            world_quest_site(i, &sx, &sz);
            for (k = sq_count[i]; k < sq_need[i]; k++) {
                float a = (float)k * (6.2831853f / (float)sq_need[i]);
                add_quest_enemy(i, sx, sz, a);
            }
        }
    }
    filtro = d.filtro & 3; cam_mode = d.cam_mode & 1;
    cam_yaw = pl.yaw; cam_pitch = 0.2f;
    state = ST_PLAY;
    cur_place = world_place_at(pl.x, pl.z);
    notice_show(cur_place >= 0 ? world_place_name(cur_place) : "JOGO CARREGADO");
    return 1;
}

/* machado perdido de Erik, no chao da mata */
static int near_axe(void)
{
    float sx, sz;
    if (sq_state[SQ_MACHADO] != 1) return 0;
    world_quest_site(SQ_MACHADO, &sx, &sz);
    return dist2d(pl.x, pl.z, sx, sz) < 2.2f;
}

/* ------------------------------------------------------------------ */
/* combate                                                             */
/* ------------------------------------------------------------------ */

/* o que cada golpe faz; os tempos vem de combat_data.h (tools/build_combat.py) */
enum { AF_BLADE = 1, AF_HEAVY = 2, AF_DOWN = 4, AF_QUAKE = 8, AF_SHOVE = 16 };
typedef struct { float dmg, reach, cone, poise, push; int fl; } AtkPlay;
static const AtkPlay atk_play[AT_COUNT] = {
    /* dano x, alcance alem do corpo do alvo (m), abertura para cada lado (rad), desequilibrio, empurrao (m/s) */
    [AT_SW1] = { 1.0f,  1.95f, 1.15f, 14.0f, 2.0f, AF_BLADE },
    [AT_SW2] = { 1.1f,  1.95f, 1.15f, 14.0f, 2.0f, AF_BLADE },
    [AT_SW3] = { 1.3f,  1.95f, 0.75f, 22.0f, 3.2f, AF_BLADE },
    [AT_SWP] = { 2.4f,  2.15f, 1.75f, 60.0f, 5.0f, AF_BLADE | AF_HEAVY },
    [AT_SWD] = { 1.8f,  2.00f, 0.90f, 45.0f, 4.5f, AF_BLADE | AF_HEAVY },
    [AT_SWT] = { 1.25f, 2.30f, 0.50f, 18.0f, 2.5f, AF_BLADE },
    [AT_AX1] = { 1.05f, 1.75f, 1.00f, 20.0f, 2.4f, AF_BLADE },
    [AT_AX2] = { 1.1f,  1.75f, 1.15f, 20.0f, 2.6f, AF_BLADE },
    [AT_AX3] = { 1.35f, 1.75f, 0.70f, 32.0f, 3.4f, AF_BLADE },
    [AT_AXP] = { 2.6f,  1.90f, 0.90f, 80.0f, 4.0f, AF_BLADE | AF_HEAVY | AF_DOWN | AF_QUAKE },
    [AT_MC1] = { 1.05f, 1.80f, 1.15f, 26.0f, 3.0f, AF_BLADE },
    [AT_MC2] = { 1.1f,  1.80f, 1.00f, 26.0f, 3.0f, AF_BLADE },
    [AT_MC3] = { 1.35f, 1.80f, 0.70f, 40.0f, 3.6f, AF_BLADE },
    [AT_MCP] = { 2.7f,  2.00f, 0.90f, 90.0f, 4.0f, AF_BLADE | AF_HEAVY | AF_DOWN | AF_QUAKE },
    /* nas duas maos: espada; machado e maca */
    [AT_TW1] = { 1.0f,  2.05f, 1.15f, 18.0f, 2.6f, AF_BLADE },
    [AT_TW2] = { 1.1f,  2.05f, 1.15f, 18.0f, 2.6f, AF_BLADE },
    [AT_TW3] = { 1.35f, 2.05f, 0.75f, 30.0f, 4.0f, AF_BLADE },
    [AT_TWP] = { 2.5f,  2.30f, 1.80f, 75.0f, 6.0f, AF_BLADE | AF_HEAVY },
    [AT_TWD] = { 1.9f,  2.10f, 0.90f, 56.0f, 5.2f, AF_BLADE | AF_HEAVY },
    [AT_TWT] = { 1.3f,  2.35f, 0.50f, 24.0f, 3.2f, AF_BLADE },
    [AT_TH1] = { 1.05f, 1.90f, 1.05f, 27.0f, 3.2f, AF_BLADE },
    [AT_TH2] = { 1.15f, 1.90f, 1.15f, 27.0f, 3.4f, AF_BLADE },
    [AT_TH3] = { 1.4f,  1.90f, 0.70f, 42.0f, 4.4f, AF_BLADE },
    [AT_THP] = { 2.8f,  2.05f, 0.95f, 98.0f, 5.0f, AF_BLADE | AF_HEAVY | AF_DOWN | AF_QUAKE },
    [AT_FT1] = { 1.0f,  1.15f, 0.60f,  7.0f, 1.2f, 0 },
    [AT_FT2] = { 1.15f, 1.20f, 0.60f, 10.0f, 1.6f, 0 },
    [AT_FT3] = { 1.35f, 1.10f, 0.80f, 14.0f, 2.0f, 0 },
    [AT_FTP] = { 2.6f,  1.15f, 0.70f, 40.0f, 3.2f, AF_HEAVY },
    [AT_KICK] = { 0.35f, 1.35f, 0.60f, 45.0f, 6.0f, AF_SHOVE },
    [AT_BASH] = { 0.40f, 1.25f, 0.80f, 50.0f, 5.0f, AF_SHOVE },
    [AT_TWK] = { 0.35f, 1.35f, 0.60f, 45.0f, 6.0f, AF_SHOVE },
    /* inimigos: alcance alem do corpo do jogador */
    [AT_DG1] = { 1.0f,  1.30f, 0.80f, 0.0f, 0.0f, AF_BLADE },
    [AT_DG2] = { 0.75f, 1.30f, 0.80f, 0.0f, 0.0f, AF_BLADE },
    [AT_DG3] = { 1.35f, 1.60f, 0.45f, 0.0f, 0.0f, AF_BLADE },
    [AT_CL1] = { 1.0f,  1.40f, 0.90f, 0.0f, 0.0f, 0 },
    [AT_CL2] = { 1.0f,  1.40f, 0.90f, 0.0f, 0.0f, 0 },
    [AT_CL3] = { 1.5f,  1.50f, 0.70f, 0.0f, 0.0f, AF_HEAVY },
};
static float slow_t, slow_k = 1.0f;       /* camera lenta curta: aparar e esquiva perfeita */
static float stk_x, stk_z, stk_len;       /* analogico esquerdo no mundo */
/* golpe que esta sendo aplicado agora (enemy_damage tambem serve flecha, magia e o guarda, que usam estes valores) */
static float hit_poise = 12.0f;
static int hit_fl, hit_side = 1;

/* larga o golpe que estava dando */
static void enemy_drop(Enemy *e)
{
    e->atk = e->atk_next = 0; e->atk_anim = 0.0f; e->pending = 0; e->aim_t = 0.0f; e->hop_t = 0.0f; e->glint = 0.0f;
}

/* renasceu ou saiu da terra: nada do que fazia quando morreu pode voltar com ele */
static void enemy_fresh(Enemy *e)
{
    enemy_drop(e);
    e->alive = 1; e->hp = e->maxhp; e->aggro = 0; e->foe = 0; e->dead_t = e->alert = e->hurt = e->shot_t = e->move = e->bow_t = e->bow_k = e->bow_mira = 0.0f;
    e->leap = e->slam = e->far_t = 0.0f; e->golpes = e->stag = e->rage = e->flinch_n = 0;
    e->stun_t = e->stop_t = e->open_t = e->poise = e->vx = e->vz = e->orbit = e->orbit_t = e->flinch_cd = e->flinch_tm =
        e->stuck = e->side_t = 0.0f;
    e->graze_t = e->flee_t = e->watch_t = e->vgo = e->vel = e->desvio_t = e->preso = e->tilt = e->roll = 0.0f; e->galope = 0;
    e->ox = e->x; e->oz = e->z;
    e->atk_cd = 0.8f;
}

/* esta no meio de um golpe contra o jogador? So conta quem esta na luta: um lobo que morreu no meio do bote e renasceu do
   outro lado do mapa ja segurou para sempre a vez dos outros, e ninguem mais atacava */
static int enemy_striking(const Enemy *e)
{
    return e->alive && e->aggro && !e->foe && !e->boss && (e->atk || (kinds[e->type].beast && e->atk_anim > 0.0f)) &&
           dist2d(pl.x, pl.z, e->x, e->z) < 14.0f;
}

/* inimigo sem acao por um tempo; de frente para quem bateu (os clipes andam para tras) */
static void enemy_stun(Enemy *e, int clip, float secs, float spd)
{
    float a = wrap_angle(atan2f(pl.x - e->x, pl.z - e->z) - e->yaw);
    enemy_drop(e);
    e->stun_clip = clip; e->stun_t = secs;
    if (!dmg_by_guard) e->yaw = wrap_angle(e->yaw + clampf(a, -1.4f, 1.4f));
    skin_play(&e->sa, clip, 1, spd);
    skin_fade(&e->sa, 0.06f);
    if (e->atk_cd < 0.45f) e->atk_cd = 0.45f;
}

/* como o inimigo reage a uma pancada: sobressalto, cambaleio (perdeu o equilibrio) ou queda */
static void enemy_react(Enemy *e, float poise, int fl, int side)
{
    static const float maxp[EN_COUNT] = { 10.0f, 36.0f, 32.0f, 8.0f, 14.0f, 22.0f, 10.0f, 38.0f, 60.0f };
    int beast = kinds[e->type].beast;
    if (!e->alive || e->hp <= 0.0f || e->rise > 0.0f || e->leap > 0.0f) return;
    if (e->boss) {                              /* o chefe so perde o equilibrio depois de muita pancada seguida */
        e->poise += poise;
        if (e->poise < 230.0f || e->slam > 0.0f || e->stun_t > 0.0f) return;
        e->poise = 0.0f;
        enemy_stun(e, CLIP_STAGGER, 1.0f, 1.1f);
        return;
    }
    if (e->stun_t > 0.0f && (e->stun_clip == CLIP_DOWN || (e->stun_clip != CLIP_HIT && e->stun_clip != CLIP_HIT_R && !(fl & AF_DOWN)))) return;
    e->poise += poise;
    if (beast) {
        if (e->poise >= maxp[e->type] || ((fl & (AF_HEAVY | AF_SHOVE)) && e->type == EN_WOLF)) {
            e->poise = 0.0f;
            enemy_stun(e, CLIP_HIT, e->type == EN_WOLF ? ((fl & (AF_HEAVY | AF_SHOVE)) ? 0.75f : 0.42f) : 0.75f, e->type == EN_WOLF ? 1.2f : 0.9f);
        }
        return;
    }
    if (fl & AF_DOWN) { e->poise = 0.0f; enemy_stun(e, CLIP_DOWN, 1.82f, 1.12f); return; }
    if ((fl & (AF_HEAVY | AF_SHOVE)) || e->poise >= maxp[e->type]) { e->poise = 0.0f; enemy_stun(e, CLIP_STAGGER, 0.92f, 1.0f); return; }
    /* pancada leve: interrompe quem ainda esta armando o golpe; a terceira seguida ele aguenta e responde */
    if (e->atk && e->atk_el > atk_data[e->atk - 1].hit0 - 0.03f) return;
    if (e->flinch_cd > 0.0f) return;
    if (e->flinch_tm <= 0.0f) e->flinch_n = 0;
    e->flinch_tm = 2.0f;
    if (++e->flinch_n > 3) { e->flinch_n = 0; e->flinch_cd = 2.4f; e->atk_cd = 0.0f; return; }
    enemy_stun(e, side > 0 ? CLIP_HIT : CLIP_HIT_R, 0.34f, 1.15f);     /* golpe do heroi da direita para a esquerda: vem da esquerda dele */
}

static void enemy_damage(Enemy *e, float dmg, float kx, float kz)
{
    char buf[48];
    if (!e->alive) return;
    if (e->open_t > 0.0f && !dmg_by_guard) dmg *= 1.6f;        /* guarda aberta (aparado) */
    if ((e->rise > 0.0f || e->leap > 0.0f) && dmg > e->hp - 1.0f) dmg = e->hp - 1.0f;     /* saindo da terra ou no salto nao morre */
    e->hp -= dmg;
    e->hurt = 0.25f;
    if (e->boss) {        /* so cambaleia tres vezes (3/4, metade e 1/4 da vida); na metade se enfurece */
        kx *= 0.2f; kz *= 0.2f;
        if (e->hp > 0.0f && e->rise <= 0.0f && e->leap <= 0.0f && e->hp < e->maxhp * (0.75f - 0.25f * (float)e->stag)) {
            e->stag++;
            e->slam = 0.0f; e->atk_cd = 0.9f; e->poise = 0.0f;
            enemy_stun(e, CLIP_STAGGER, 1.05f, 1.0f);
            if (e->stag == 2) {
                e->rage = 1;
                notice_show("O SENHOR DRAUGR SE ENFURECE");
                sfx_at(SFX_RUGIDO, e->x, e->y + 1.8f, e->z, 100);
            }
        }
    }
    enemy_react(e, hit_poise, hit_fl, hit_side);
    if (!e->aggro || srnd() < 0.5f || e->hp <= 0.0f)
        sfx_at(kinds[e->type].beast ? SFX_LOBO_DOR : e->type == EN_BANDIT ? sfx_pick(e->look == 2 ? SFX_M_DOR1 : SFX_H_DOR1, 3)
               : SFX_ZUMBI_DOR, e->x, e->y + 0.8f, e->z, 80);
    if (is_passive(e->type)) { e->alert = 5.0f; e->graze_t = 0.0f; }   /* foge, nao briga */
    else e->aggro = 1;
    e->foe = dmg_by_guard;
    if (e->rise <= 0.0f) { e->vx += kx * 8.0f; e->vz += kz * 8.0f; }        /* empurrao: some com o atrito (body_slide) */
    {
        float kl = sqrtf(kx * kx + kz * kz) + 1e-4f;
        if (e->type == EN_WOLF) fx_blood(v3(e->x, e->y + 0.55f, e->z), kx / kl, kz / kl, 9, col(140, 14, 16));
        else if (e->type == EN_BANDIT) fx_blood(v3(e->x, e->y + 1.2f, e->z), kx / kl, kz / kl, 8, col(140, 14, 16));
        else if (is_animal(e->type)) fx_blood(v3(e->x, e->y + kinds[e->type].height * 0.7f, e->z), kx / kl, kz / kl, 8, col(140, 14, 16));
        else {   /* draugr: po de osso e um sangue escuro e velho */
            fx_blood(v3(e->x, e->y + 1.2f, e->z), kx / kl, kz / kl, 5, col(58, 40, 30));
            fx_smoke(v3(e->x, e->y + 1.1f, e->z), 0.6f, 60);
        }
    }
    if (e->hp > 0.0f) return;

    e->alive = 0;
#ifdef HOST_BUILD
    if (e->fl & EF_AMBIENT) amb_killed++;
#endif
    e->slam = 0.0f;
    enemy_drop(e);
    e->stun_t = e->open_t = e->stop_t = 0.0f; e->poise = 0.0f;   /* sem hitstop no corpo: o caminho de morto nao decrementa stop_t e a queda ficava a 6% */
    /* clipe de gente dura 2,4 s (caia em camera lenta); o de bicho, ~1,0 s. Acelera so a queda:
       corpo no chao em ~0,6-0,9 s, assentado ate ~1 s; os 12 s de corpo nao mudam */
    skin_play(&e->sa, CLIP_DEATH, 1, kinds[e->type].beast ? 1.6f : e->boss ? 2.4f : 2.6f);
    skin_fade(&e->sa, 0.08f);
    e->dead_t = 0.0f;
    if (e->fl & EF_CEM) {
        e->cem = CEM_KILLED;
        if (!e->boss) {
            cem_kills++;
            sprintf(buf, "MORTOS DO CEMITÉRIO: %d/%d", cem_kills, CEM_GRAVES);
            msg_push(buf);
            if (fxr() < 0.35f) { pl.potions++; msg_push("+1 poção de cura"); }
        }
    }
    e->home_t = 150.0f;           /* matilha da mata, bandido e animais voltam para casa depois de um tempo */
    e->aim_t = e->shot_t = e->bow_t = 0.0f;
    if (e->qtag) {
        int q = e->qtag - 1;
        if (sq_state[q] == 1 && sq_count[q] + 1 < sq_need[q]) {
            char qb[48];
            sprintf(qb, "%s: %d/%d", q == SQ_LOBOS ? "Matilha" : "Túmulo", sq_count[q] + 1, sq_need[q]);
            msg_push(qb);
        }
        if (sq_state[q] == 1 && ++sq_count[q] >= sq_need[q]) {
            sq_state[q] = 2;
            notice_show(q == SQ_LOBOS ? "A MATILHA CAIU! VOLTE A LEIF" : "O TÚMULO SILENCIOU! VOLTE A YRSA");
        }
    }
    if (e->type == EN_WOLF) {
        int g = 5 + (int)(rnd() * 8.0f);
        if (dmg_by_guard) { msg_push("Torvald abateu um lobo"); g = 0; }
        else {
            pl.gold += g;
            sprintf(buf, "LOBO ABATIDO  +%d OURO", g);
            msg_push(buf);
            /* a missao so conta lobo morto pelo jogador, nao pelo guarda */
            if (quest == 1) {
                wolves_killed++;
                if (wolves_killed >= 3) { quest = 2; notice_show("LOBOS ABATIDOS! VOLTE A BJORN"); }
            } else if (quest == 0) {
                wolves_killed++;
                if (wolves_killed > 3) wolves_killed = 3;
            }
            gain_xp(20);
        }
    } else if (is_animal(e->type)) {
        int g = kinds[e->type].gold / 2 + (int)(ernd() * (float)kinds[e->type].gold);
        pl.gold += g;
        sprintf(buf, "%s ABATIDO  +%d OURO", kinds[e->type].name, g);
        msg_push(buf);
        if (ernd() < 0.35f) { pl.potions++; msg_push("+1 poção de cura"); }
        gain_xp(kinds[e->type].xp);
    } else if (e->type == EN_BANDIT) {
        int g = kinds[e->type].gold / 2 + (int)(ernd() * (float)kinds[e->type].gold);
        g = g * (1 + e->lvl) / 2;
        pl.gold += g;
        sprintf(buf, "%s DERROTADO  +%d OURO", kinds[e->type].name, g);
        msg_push(buf);
        if (e->type == EN_BANDIT && ernd() < 0.3f) { pl.potions++; msg_push("+1 poção de cura"); }
        if (e->type == EN_BANDIT && e->look == 1 && equipped[EQ_BOW] >= 0) {   /* aljava do arqueiro */
            int n = 3 + (int)(ernd() * 4.0f);
            pl.arrows += n;
            sprintf(buf, "+%d flechas", n);
            msg_push(buf);
        }
        if (e->type == EN_BANDIT) sfx_at(e->look == 2 ? SFX_M_MORTE : SFX_H_MORTE, e->x, e->y + 1.4f, e->z, 85);
        gain_xp(kinds[e->type].xp * (1 + e->lvl) / 2);
    } else if (e->boss) {
        boss_dead = 1;
        notice_show("SENHOR DRAUGR DERROTADO!");
        sfx_at(SFX_RUGIDO, e->x, e->y + 1.8f, e->z, 95);
        give_item(IT_CAPE_RED);
        pl.gold += 150; pl.potions += 3;
        msg_push("+150 ouro  +3 poções de cura");
        gain_xp(180);
    } else {
        if (!(e->fl & EF_CEM)) msg_push("Draugr destruído");
        gain_xp(35);
    }
}

/* empurrao que some com o atrito */
static void body_slide(float *x, float *z, float *vx, float *vz, float r, float dt)
{
    float k = 1.0f - clampf(8.0f * dt, 0.0f, 1.0f);
    if (*vx * *vx + *vz * *vz < 0.01f) { *vx = *vz = 0.0f; return; }
    move_body(x, z, *vx * dt, *vz * dt, r);
    *vx *= k; *vz *= k;
}

static void slow_mo(float secs, float k) { slow_t = secs; slow_k = k; }

/* corpo anda (rx para a esquerda dele, rz para a frente) */
static void root_move(float *x, float *z, float yaw, float rx, float rz, float r)
{
    float s = sinf(yaw), c = cosf(yaw);
    if (rx * rx + rz * rz < 1e-8f) return;
    move_body(x, z, s * rz + c * rx, c * rz - s * rx, r);
}

/* poeira dos pes: saltos, rolamento, freada */
static void fx_dust(float x, float z, int n, float w)
{
    float y = world_height(x, z);
    if (y < W_WATER + 0.05f) return;
    while (n--) {
        Particle *q = fx(v3(x + rsym(w), y + 0.08f, z + rsym(w)), v3(rsym(0.8f), 0.35f, rsym(0.8f)), 0.45f + fxr() * 0.3f, 0.16f, 0.7f, 0.0f,
                         col(140, 126, 104), col(150, 142, 128), FX_SMOKE, 0, 44);
        q->drag = 3.0f; q->kind = 1;
    }
}

/* tira o jogador da acao em que estava */
static void player_drop(void)
{
    pl.atk_t = pl.cast_t = pl.dodge_t = pl.parry_t = pl.ghit_t = pl.aim_t = pl.shot_t = pl.buf_t = 0.0f;
    pl.combo = pl.combo_queued = pl.atk_hold = pl.dodge_q = 0;
    pl.blocking = 0; pl.walk_k = 0.0f;
    if (pl.draw_t > 0.0f) { pl.draw_t = 0.0f; pl.drawn = pl.draw_to; }
    if (pl.bow_t > 0.0f) { pl.bow_t = 0.0f; pl.bow_in = pl.bow_to; }
    pl.bow_q = 0;
}

static void player_stun(int clip, float secs, float spd)
{
    player_drop();
    pl.stun_clip = clip; pl.stun_t = secs;
    skin_play(&pl_sa, clip, 1, spd);
    skin_fade(&pl_sa, 0.06f);
}

/* durante a esquiva o corpo passa pelos golpes */
static int dodge_safe(void)
{
    return pl.dodge_t > 0.0f && pl.dodge_el > 0.015f && pl.dodge_el < (pl.dodge_clip == CLIP_ROLL ? 0.46f : 0.33f);
}

static int guard_clip(int hit)
{
    if (equipped[EQ_SHIELD] >= 0) return hit ? CLIP_BLOCK_HIT : CLIP_BLOCK;
    if (!unarmed()) return hit ? CLIP_TW_GUARD_HIT : CLIP_TW_GUARD;
    return hit ? CLIP_FGUARD_HIT : CLIP_FGUARD;
}

/* aparar: L1 apertado bem na hora. A arma do inimigo volta e a guarda dele abre */
static void do_parry(Enemy *e)
{
    V3 p = v3(pl.x + sinf(pl.yaw) * 0.7f, pl.y + 1.3f, pl.z + cosf(pl.yaw) * 0.7f);
    int sh = equipped[EQ_SHIELD] >= 0;
    pl.parry_t = 0.44f; pl.ghit_t = 0.0f;
    skin_play(&pl_sa, sh ? CLIP_PARRY : unarmed() ? CLIP_FGUARD_HIT : CLIP_TW_PARRY, 1, 1.0f);
    skin_fade(&pl_sa, 0.04f);
    pl_sa.t = 0.04f;
    fx_sparks(p, 22, col(255, 236, 170));
    audio_sfx(SFX_BLOQUEIO1 + 1, 100, 0);
    audio_sfx(sfx_pick(SFX_ACERTO1, 2), 55, 0);
    slow_mo(0.20f, 0.28f);
    shake_t = 0.12f;
    pl.sp = clampf(pl.sp + 10.0f, 0.0f, pl.maxsp);
    msg_push("Aparou! Contra-ataque com R1");
    e->poise = 0.0f;
    if (e->boss) { e->open_t = 0.9f; e->slam = 0.0f; enemy_stun(e, CLIP_STAGGER, 0.80f, 1.25f); }
    else if (kinds[e->type].beast) { e->open_t = 1.1f; enemy_stun(e, CLIP_HIT, 0.95f, 0.8f); e->vx -= sinf(e->yaw) * 5.0f; e->vz -= cosf(e->yaw) * 5.0f; }
    else { e->open_t = 1.3f; enemy_stun(e, CLIP_PARRIED, 1.05f, 1.0f); }
}

/* golpe chegando no jogador (fl: AF_HEAVY cambaleia, AF_DOWN derruba). 1 = o golpe foi gasto (acertou ou foi defendido);
   0 = passou no vazio (esquiva) */
static int player_hit(float dmg, float sx, float sz, int fl, Enemy *src)
{
    float dx = pl.x - sx, dz = pl.z - sz, dl = sqrtf(dx * dx + dz * dz) + 1e-4f, a;
    if (state != ST_PLAY) return 0;
    if (dodge_safe()) {
        if (!pl.dodge_perf && src && pl.dodge_el < 0.22f) {            /* na hora exata: o mundo desacelera e o proximo golpe pega em cheio */
            pl.dodge_perf = 1;
            pl.bonus_t = 1.8f;
            pl.sp = clampf(pl.sp + 15.0f, 0.0f, pl.maxsp);
            slow_mo(0.34f, 0.32f);
            audio_sfx(SFX_GOLPE3, 60, 0);
            msg_push("Esquiva perfeita! Próximo golpe x1,5");
        }
        return 0;
    }
    if (pl.hurt > 0.0f || pl.parry_t > 0.12f || (pl.stun_t > 0.0f && pl.stun_clip == CLIP_DOWN)) return 1;
    a = wrap_angle(atan2f(sx - pl.x, sz - pl.z) - pl.yaw);
    dmg *= 100.0f / (100.0f + 2.0f * (float)armor_def());     /* armadura, capa e escudo reduzem o dano */
    if (pl.blocking && fabsf(a) < 1.35f) {
        /* defesa: segura golpes que vem pela frente, gastando vigor. O escudo segura tudo; a arma e os bracos deixam passar um pouco */
        int sh = equipped[EQ_SHIELD] >= 0, u = unarmed();
        float cost = dmg * (sh ? 1.7f : u ? 2.8f : 2.6f), chip = sh ? 0.0f : u ? 0.45f : 0.28f;
        if (pl.guard_t < PARRY_WIN && pl.guard_ok && src && !(fl & AF_DOWN)) { do_parry(src); pl.hurt = 0.12f; return 1; }
        {
            V3 p = v3(pl.x + sinf(pl.yaw) * 0.5f, pl.y + 1.2f, pl.z + cosf(pl.yaw) * 0.5f);
            if (!u || sh) { fx_sparks(p, 12, col(255, 226, 150)); audio_sfx(sfx_pick(SFX_BLOQUEIO1, 2), 90, 0); }
            else audio_sfx(sfx_pick(SFX_ACERTO1, 2), 60, 0);
        }
        pl.hurt = 0.22f;
        if (pl.sp >= cost) {
            pl.sp -= cost;
            pl.ghit_t = 0.32f;
            skin_play(&pl_sa, guard_clip(1), 1, 1.0f);
            skin_fade(&pl_sa, 0.05f);
            if (fl & (AF_HEAVY | AF_DOWN)) { pl.vx += dx / dl * 5.0f; pl.vz += dz / dl * 5.0f; shake_t = 0.2f; }
            if (chip > 0.0f) { pl.hp -= dmg * chip; if (pl.hp < 1.0f) pl.hp = 1.0f; }
            return 1;
        }
        dmg *= 1.0f - 0.7f * pl.sp / cost;                    /* vigor acabou: a defesa cede e o corpo cambaleia */
        pl.sp = 0.0f;
        fl |= AF_HEAVY;
        msg_push("Defesa quebrada");
    }
    pl.hp -= dmg;
    pl.hurt = 0.35f;
    shake_t = fl & (AF_HEAVY | AF_DOWN) ? 0.4f : 0.24f;
    if (pl.hp > 0.0f) audio_sfx(sfx_pick(hero_sex ? SFX_M_DOR1 : SFX_H_DOR1, 3), 85, 0);
    else audio_sfx(hero_sex ? SFX_M_MORTE : SFX_H_MORTE, 95, 0);
    fx_blood(v3(pl.x, pl.y + 1.1f, pl.z), dx / dl, dz / dl, 7, col(140, 14, 16));
    if (pl.hp <= 0.0f) {
        pl.hp = 0.0f;
        player_drop(); pl.stun_t = 0.0f;
        state = ST_DEAD; dead_el = 0.0f;
        skin_play(&pl_sa, CLIP_DEATH, 1, 1.0f);
        return 1;
    }
    if (fl & AF_DOWN) { pl.yaw = atan2f(-dx, -dz); player_stun(CLIP_DOWN, 1.86f, 1.10f); }
    else if ((fl & AF_HEAVY) && pl.stun_t <= 0.0f && !(pl.atk_t > 0.0f && pl.combo == ATK_POWER)) {
        if (fabsf(a) < 1.6f) pl.yaw = atan2f(-dx, -dz);
        player_stun(com_duas(CLIP_STAGGER), 0.70f, 1.25f);
    } else if (pl.stun_t <= 0.0f) {                          /* pancada leve: sobressalto, sem perder o controle */
        pl.vx += dx / dl * 2.2f; pl.vz += dz / dl * 2.2f;
        if (pl.atk_t <= 0.0f && pl.cast_t <= 0.0f && pl.dodge_t <= 0.0f && pl.draw_t <= 0.0f && pl.bow_t <= 0.0f && pl.aim_t <= 0.0f && pl.shot_t <= 0.0f && pl.onground) {
            pl.flinch_t = 0.36f;
            skin_play(&pl_sa, com_duas(a > 0.0f ? CLIP_HIT : CLIP_HIT_R), 1, 1.15f);
            skin_fade(&pl_sa, 0.05f);
        }
    }
    return 1;
}

static void player_damage(float dmg, float sx, float sz) { player_hit(dmg, sx, sz, 0, 0); }

/* Quadrado: saca ou guarda a arma (com animacao quando ha arma; os punhos so sobem/descem) */
#define DRAW_SPD 1.2f        /* sacar e guardar um pouco mais rapido que o clipe */
static void start_draw(int to)
{
    int sh = equipped[EQ_SHIELD] >= 0;
    float v = pl.ligeiro ? 1.75f : DRAW_SPD, t0 = 0.0f, len, tr, es;
    if (pl.draw_t > 0.0f || pl.drawn == to) return;
    if (unarmed() && !sh) { pl.drawn = to; return; }          /* so os punhos */
    pl.draw_to = to;
    /* duracao do clipe, a troca da arma e a do escudo (com ele, a mao esquerda o busca ou guarda nas costas) */
    if (sh) { len = to ? 0.84f : 0.88f; tr = to ? 0.30f : 0.58f; es = to ? 0.28f : 0.45f; }
    else { len = to ? 0.82f : 0.86f; tr = es = to ? 0.27f : 0.56f; }
    if (pl.ligeiro && !to) { t0 = 0.18f; len = tr + 0.06f; }  /* dando lugar ao arco: vai direto para a bainha, e a volta do braco ja e a do arco */
    pl.draw_len = pl.draw_t = (len - t0) / v;
    pl.draw_swap = (tr - t0) / v;
    pl.shield_swap = (es - t0) / v;
    skin_play(&pl_sa, sh ? (to ? CLIP_DRAW_S : CLIP_SHEATHE_S) : (to ? CLIP_DRAW : CLIP_SHEATHE), 1, v);
    pl_sa.t = t0;
    pl.draw_atk = 0;
}

/* o mesmo com o arco: a mao esquerda vai as costas e o traz para a frente (e o caminho de volta) */
#define BOW_SPD 1.18f
static void start_bow(int to)
{
    if (pl.bow_t > 0.0f || pl.draw_t > 0.0f || pl.bow_in == to) return;
    pl.bow_to = to;
    pl.bow_v = pl.ligeiro ? 1.75f : BOW_SPD;
    pl.bow_t = (!pl.ligeiro ? (to ? bw_saca[0] : bw_guarda[0]) : to ? bw_saca[0] - 0.18f : bw_guarda[1] + 0.08f) / pl.bow_v;      /* com pressa o resto do movimento some na mistura */
    pl.bow_el = 0.0f;
    skin_play(&pl_sa, to ? CLIP_BW_DRAW : CLIP_BW_STOW, 1, pl.bow_v);
    skin_fade(&pl_sa, 0.10f);
}

/* ---------- golpes do heroi ---------- */
static float enemy_body(const Enemy *e) { return kinds[e->type].body * (e->boss ? 1.3f : 1.0f); }

static int atk_for(int slot)
{
    static const signed char t[6][4] = { { AT_SW1, AT_SW2, AT_SW3, AT_SWP }, { AT_AX1, AT_AX2, AT_AX3, AT_AXP },
                                         { AT_MC1, AT_MC2, AT_MC3, AT_MCP }, { AT_FT1, AT_FT2, AT_FT3, AT_FTP },
                                         { AT_TW1, AT_TW2, AT_TW3, AT_TWP }, { AT_TH1, AT_TH2, AT_TH3, AT_THP } };
    int w = equipped[EQ_WEAPON], k = w < 0 ? 3 : w == IT_AXE ? 1 : w == IT_MACE ? 2 : 0;
    if (duas_maos()) k = k ? 5 : 4;
    if (slot == ATK_DASH) return k == 3 ? AT_KICK : k > 3 ? AT_TWD : AT_SWD;
    if (slot == ATK_THRUST) return k == 3 ? AT_FT2 : k > 3 ? AT_TWT : AT_SWT;
    if (slot == ATK_SHOVE) return equipped[EQ_SHIELD] >= 0 ? AT_BASH : k > 3 ? AT_TWK : AT_KICK;
    return t[k][slot & 3];
}

/* inimigo para quem o golpe vai: o travado, ou o melhor dos que estao perto na direcao do analogico (ou do corpo) */
static int assist_target(float maxd)
{
    int i, best = -1;
    float bs = 1e9f, ux = sinf(pl.yaw), uz = cosf(pl.yaw);
    if (lock_t >= 0 && en[lock_t].alive && dist2d(pl.x, pl.z, en[lock_t].x, en[lock_t].z) < maxd + 1.5f) return lock_t;
    if (stk_len > 0.3f) { ux = stk_x / stk_len; uz = stk_z / stk_len; }
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        float dx = e->x - pl.x, dz = e->z - pl.z, d, c, sc;
        if (!e->alive || fabsf(dx) > 6.0f || fabsf(dz) > 6.0f) continue;
        d = sqrtf(dx * dx + dz * dz) + 1e-3f;
        if (d - enemy_body(e) > maxd) continue;
        c = (dx * ux + dz * uz) / d;
        if (c < (d < 1.9f ? -0.1f : 0.42f)) continue;
        sc = d + (1.0f - c) * 2.2f;
        if (sc < bs) { bs = sc; best = i; }
    }
    return best;
}

static void begin_attack(int slot, int held)
{
    int id = atk_for(slot);
    const AtkData *a = &atk_data[id];
    const AtkPlay *g = &atk_play[id];
    float rx, rz;
    pl.atk_id = id; pl.combo = slot; pl.combo_queued = 0;
    pl.atk_el = 0.0f;
    pl.atk_spd = slot == ATK_SHOVE ? 1.0f : weapon_speed();
    pl.atk_t = a->len / pl.atk_spd;
    pl.swung = 0;
    pl.atk_hold = held && slot < ATK_POWER;
    pl.hold_t = held ? pl.r1_t : 0.0f;
    memset(pl.atk_mask, 0, sizeof pl.atk_mask);
    pl.dodge_t = 0.0f; pl.dodge_q = 0; pl.parry_t = pl.ghit_t = pl.flinch_t = 0.0f; pl.blocking = 0;
    skin_play(&pl_sa, a->clip, 1, pl.atk_spd);
    skin_fade(&pl_sa, slot >= ATK_POWER ? 0.11f : 0.08f);
    pl.atk_tgt = assist_target(g->reach + (slot == ATK_DASH ? 3.2f : 1.6f));
    /* o passo cresce ou encolhe para a arma chegar no alvo sem atravessar */
    skin_root(hero_model(), a->clip, 0.0f, (a->hit0 + a->hit1) * 0.5f, &rx, &rz);
    pl.atk_k = 1.0f;
    if (pl.atk_tgt >= 0 && rz > 0.05f) {
        const Enemy *e = &en[pl.atk_tgt];
        float d = dist2d(pl.x, pl.z, e->x, e->z) - enemy_body(e) - g->reach * 0.62f;
        pl.atk_k = clampf(d / rz, slot == ATK_DASH ? 0.5f : 0.15f, slot == ATK_DASH ? 1.4f : 2.1f);
    }
}

/* toque = golpe leve, segurar = golpe forte; no meio de um golpe o pedido fica guardado e emenda na hora certa */
static void attack_request(int held)
{
    if (pl.cast_t > 0.0f || pl.stun_t > 0.0f) return;
    if (pl.dodge_t > 0.0f) { pl.dodge_q = 1; return; }
    if (pl.atk_t > 0.0f) {
        const AtkData *a = &atk_data[pl.atk_id];
        if (pl.atk_el > a->hit0 * 0.6f) pl.combo_queued = 1;
        return;
    }
    if (pl.sprinting && pl.onground && pl.spd > 6.0f && pl.sp >= DASH_COST) { pl.sp -= DASH_COST; begin_attack(ATK_DASH, 0); return; }
    begin_attack(pl.parry_t > 0.0f ? ATK_THRUST : 0, held);
}

/* aplica um golpe do heroi num inimigo */
static void hero_strike(int i, const AtkPlay *g, float mul)
{
    Enemy *e = &en[i];
    float dx = e->x - pl.x, dz = e->z - pl.z, d = sqrtf(dx * dx + dz * dz) + 1e-4f, s = sinf(pl.yaw), c = cosf(pl.yaw), dmg, ux, uz, ul;
    int heavy = (g->fl & (AF_HEAVY | AF_SHOVE)) != 0, u = unarmed();
    static const signed char lado[AT_COUNT] = { [AT_SW1] = 1, [AT_SW2] = -1, [AT_SWP] = 1, [AT_AX1] = 1, [AT_AX2] = -1, [AT_MC1] = 1, [AT_MC2] = -1, [AT_FT3] = -1,
                                              [AT_TW1] = 1, [AT_TW2] = -1, [AT_TWP] = 1, [AT_TH1] = 1, [AT_TH2] = -1 };
    dmg = (14.0f + (float)pl.level * 3.0f) * g->dmg * (g->fl & AF_SHOVE ? 1.0f : weapon_dmg()) * mul;
    if (pl.bonus_t > 0.0f) dmg *= 1.5f;
    ux = dx / d * 0.6f + s * 0.4f; uz = dz / d * 0.6f + c * 0.4f;
    ul = sqrtf(ux * ux + uz * uz) + 1e-4f;
    if (e->open_t > 0.0f || pl.bonus_t > 0.0f) fx_sparks(v3(e->x, e->y + 1.1f, e->z), 10, col(255, 244, 200));
    hit_poise = g->poise * mul * (pl.atk_id >= AT_TH1 && pl.atk_id <= AT_THP && equipped[EQ_WEAPON] == IT_MACE ? 1.2f : 1.0f); hit_fl = g->fl; hit_side = lado[pl.atk_id] ? lado[pl.atk_id] : (i & 1 ? 1 : -1);
    enemy_damage(e, dmg, ux / ul * g->push / 8.0f, uz / ul * g->push / 8.0f);
    hit_poise = 12.0f; hit_fl = 0; hit_side = 1;
    if (e->alive) e->stop_t = heavy ? 0.10f : 0.05f;   /* golpe que mata nao congela a queda */
    sfx_at(sfx_pick(SFX_ACERTO1, 2), e->x, e->y + 1.0f, e->z, heavy ? 100 : 88);
    if (heavy) sfx_at(SFX_IMPACTO, e->x, e->y + 1.0f, e->z, 45);
    if ((e->type == EN_DRAUGR || e->type == EN_BANDIT) && !u) fx_sparks(v3(e->x, e->y + 1.2f, e->z), heavy ? 14 : 7, col(255, 230, 170));
}

#define CABO_X skin_pega[hero_sex != 0][0]      /* por onde a arma passa na mao direita */
#define CABO_Y skin_pega[hero_sex != 0][1]
/* angulo da ponta da arma em volta do heroi no instante t do golpe (+ = esquerda) */
static float blade_angle(float t)
{
    float M[12];
    skin_clip_bone(hero_model(), atk_data[pl.atk_id].clip, t, 34, M);
    return atan2f(M[0] * CABO_X + M[1] * CABO_Y + M[2] * 0.62f + M[3], M[8] * CABO_X + M[9] * CABO_Y + M[10] * 0.62f + M[11]);
}

/* a lamina passa: acerta cada inimigo uma vez, quando chega nele; no fim da passada, todos os que estao no alcance */
static void attack_sweep(float el0, float el1)
{
    const AtkData *a = &atk_data[pl.atk_id];
    const AtkPlay *g = &atk_play[pl.atk_id];
    float lo = 0.0f, hi = 0.0f;
    int i, n = 0, last = el0 < a->hit1 && el1 >= a->hit1;
    if (el1 < a->hit0 || el0 >= a->hit1) return;
    if ((g->fl & AF_BLADE) && !last) {
        float a0 = blade_angle(el0), a1 = blade_angle(el1);
        lo = (a0 < a1 ? a0 : a1) - 0.28f; hi = (a0 > a1 ? a0 : a1) + 0.28f;
    }
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float dx = e->x - pl.x, dz = e->z - pl.z, d, ang, r;
        if (!e->alive || (pl.atk_mask[i >> 5] >> (i & 31) & 1) || fabsf(dx) > 5.0f || fabsf(dz) > 5.0f) continue;
        d = sqrtf(dx * dx + dz * dz);
        r = enemy_body(e);
        if (d > g->reach + r || fabsf(e->y - pl.y) > 2.2f) continue;
        ang = wrap_angle(atan2f(dx, dz) - pl.yaw);
        if (fabsf(ang) > g->cone && d > r + 0.35f) continue;
        if ((g->fl & AF_BLADE) && !last && (ang < lo || ang > hi)) continue;
        pl.atk_mask[i >> 5] |= 1u << (i & 31);
        hero_strike(i, g, 1.0f);
        n++;
    }
    if (last && (g->fl & AF_QUAKE)) {            /* bate no chao: poeira, tremor e quem estiver em volta perde o equilibrio */
        float s = sinf(pl.yaw), c = cosf(pl.yaw), qx = pl.x + s * 1.25f, qz = pl.z + c * 1.25f, y = world_height(qx, qz);
        for (i = 0; i < 10; i++) {
            float an = (float)i * 0.6283f;
            Particle *q = fx(v3(qx + sinf(an) * 0.4f, y + 0.12f, qz + cosf(an) * 0.4f), v3(sinf(an) * 3.4f, 0.3f, cosf(an) * 3.4f), 0.55f, 0.34f, 1.1f, 0.0f,
                             col(118, 104, 84), col(134, 126, 112), FX_SMOKE, 0, 70);
            q->drag = 3.0f;
            if (y > W_WATER) fx_earth(v3(qx + sinf(an) * 0.5f, y, qz + cosf(an) * 0.5f), 1, 0.7f, 0.15f);
        }
        sfx_at(SFX_IMPACTO, qx, y, qz, 85);
        shake_t = 0.26f;
        for (i = 0; i < n_en; i++) {
            Enemy *e = &en[i];
            if (!e->alive || (pl.atk_mask[i >> 5] >> (i & 31) & 1) || dist2d(e->x, e->z, qx, qz) > 2.6f + enemy_body(e)) continue;
            pl.atk_mask[i >> 5] |= 1u << (i & 31);
            { AtkPlay q = *g; q.fl = AF_HEAVY; hero_strike(i, &q, 0.4f); }
            n++;
        }
    }
    if (n) {
        pl.stop_t = g->fl & (AF_HEAVY | AF_SHOVE) ? 0.10f : 0.05f;
        if (g->fl & AF_HEAVY && shake_t < 0.12f) shake_t = 0.12f;
        pl.bonus_t = pl.bonus_t > 0.0f ? 0.001f : 0.0f;
    }
}

/* um quadro do golpe: espera armado, avanco do corpo, som, acerto e emenda */
static void attack_step(const Input *in, float dt)
{
    const AtkData *a = &atk_data[pl.atk_id];
    float el0 = pl.atk_el, adt = dt * pl.atk_spd, rx, rz, w, rec;
    if (pl.stop_t > 0.0f) { pl.stop_t -= dt; adt *= 0.06f; }
    if (pl.atk_hold) {
        if (!(in->buttons & BTN_R1)) pl.atk_hold = 0;
        else {
            pl.hold_t += dt;
            if (pl.hold_t >= HOLD_POWER) {
                pl.atk_hold = 0;
                if (pl.sp >= POWER_COST) {
                    pl.sp -= POWER_COST;
                    begin_attack(ATK_POWER, 0);
                    pl.atk_el = pl_sa.t = 0.10f;             /* o corpo ja esta armado: pula o comeco */
                    return;
                }
                msg_push("Sem vigor para golpe forte");
            } else if (a->wind > 0.0f && el0 + adt > a->wind) adt = clampf(a->wind - el0, adt * 0.08f, adt);
        }
    }
    pl.atk_el += adt;
    pl.atk_t = (a->len - pl.atk_el) / pl.atk_spd;
    if (!(pl.swung & 1) && pl.atk_el >= a->swing) {
        pl.swung |= 1;
        audio_sfx(pl.combo >= ATK_POWER ? SFX_GOLPE3 : unarmed() ? SFX_GOLPE1 : sfx_pick(SFX_GOLPE1, 2), unarmed() ? 45 : pl.combo >= ATK_POWER ? 90 : 72, 0);
        hero_voice_attack(pl.combo == ATK_POWER || pl.combo == ATK_DASH);
    }
    /* mira: enquanto arma o golpe o corpo vira para o alvo (ou para o analogico) */
    if (pl.atk_el < a->hit0) {
        if (pl.atk_tgt >= 0 && en[pl.atk_tgt].alive)
            pl.yaw = turn_to(pl.yaw, atan2f(en[pl.atk_tgt].x - pl.x, en[pl.atk_tgt].z - pl.z), 13.0f * dt);
        else if (stk_len > 0.3f && lock_t < 0 && pl.combo != ATK_DASH && pl.atk_el < a->hit0 * 0.7f)
            pl.yaw = turn_to(pl.yaw, atan2f(stk_x, stk_z), 10.0f * dt);
    }
    /* passo do golpe; com o analogico para o lado ou para tras (ou ja na volta do golpe), anda pelo analogico com as pernas soltas */
    rec = a->chain < 5.0f ? a->chain + 0.08f : a->hit1 + (a->len - a->hit1) * 0.45f;
    w = 0.0f;
    if (stk_len > 0.3f && pl.onground) {
        float f = (stk_x * sinf(pl.yaw) + stk_z * cosf(pl.yaw)) / stk_len;
        if (pl.atk_el > a->hit1 + 0.04f || (pl.combo < ATK_POWER && f < 0.25f)) w = 1.0f;
    }
    pl.walk_k += (w - pl.walk_k) * clampf(11.0f * dt, 0.0f, 1.0f);
    skin_root(hero_model(), a->clip, el0, pl.atk_el, &rx, &rz);
    if (!pl.onground) rx = rz = 0.0f;
    root_move(&pl.x, &pl.z, pl.yaw, rx * (1.0f - pl.walk_k), rz * pl.atk_k * (1.0f - pl.walk_k), 0.45f);
    pl.spd = 2.4f * stk_len * pl.walk_k;
    if (pl.walk_k > 0.02f) move_body(&pl.x, &pl.z, stk_x * 2.4f * pl.walk_k * dt, stk_z * 2.4f * pl.walk_k * dt, 0.45f);
    attack_sweep(el0, pl.atk_el);
    if (pl.atk_t <= 0.0f) return;
    if (pl.combo_queued && pl.atk_el >= (pl.combo < ATK_POWER ? a->chain : rec)) {
        int seg = (in->buttons & BTN_R1) != 0;
        if (seg && pl.r1_t >= HOLD_POWER && pl.sp >= POWER_COST) { pl.sp -= POWER_COST; begin_attack(ATK_POWER, 0); }   /* ja vinha segurando */
        else begin_attack(pl.combo < ATK_POWER ? (pl.combo + 1) % 3 : 0, seg);
        return;
    }
    if (stk_len > 0.4f && pl.atk_el >= rec && !pl.combo_queued && !pl.atk_hold) pl.atk_t = 0.0f;       /* saiu andando: larga a volta do golpe */
}

/* ---------- esquiva ---------- */
/* da para esquivar agora? (corta o comeco e a volta dos golpes, nunca o meio) */
static int dodge_can(void)
{
    if (!pl.onground || pl.stun_t > 0.0f || pl.draw_t > 0.0f || pl.bow_t > 0.0f) return 0;
    if (pl.dodge_t > 0.0f) return pl.dodge_el > (pl.dodge_clip == CLIP_ROLL ? 0.54f : 0.40f);
    if (pl.atk_t > 0.0f) {
        const AtkData *a = &atk_data[pl.atk_id];
        return pl.atk_el < a->hit0 - 0.05f || pl.atk_el > a->hit1 + 0.02f;
    }
    return 1;
}

/* sem empurrar o analogico: um pulinho para tras; empurrando, rola para aquele lado (com ou sem alvo travado) */
static void dodge_start(void)
{
    float dx, dz;
    int lk = lock_t >= 0 && en[lock_t].alive;
    if (pl.sp < DODGE_COST * 0.5f) { msg_push("Sem vigor para esquivar"); return; }
    player_drop();
    pl.sp = clampf(pl.sp - DODGE_COST, 0.0f, pl.maxsp);
    if (stk_len > 0.12f) { dx = stk_x / stk_len; dz = stk_z / stk_len; pl.dodge_clip = CLIP_ROLL; pl.yaw = atan2f(dx, dz); }
    else {
        if (lk) pl.yaw = atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z);
        dx = -sinf(pl.yaw); dz = -cosf(pl.yaw); pl.dodge_clip = com_duas(CLIP_HOP_B);
    }
    pl.vel = 0.0f;
    pl.dodge_x = dx; pl.dodge_z = dz;
    pl.dodge_el = 0.0f; pl.dodge_perf = 0; pl.dodge_q = 0;
    pl.dodge_t = skin_len(hero_model(), pl.dodge_clip);
    pl.flinch_t = 0.0f;
    skin_play(&pl_sa, pl.dodge_clip, 1, 1.0f);
    skin_fade(&pl_sa, 0.06f);
    audio_sfx(SFX_GOLPE1, 40, 0);
    audio_sfx(SFX_PASSO1 + 2, 60, 0);
    fx_dust(pl.x, pl.z, 3, 0.2f);
}

static void dodge_step(float dt)
{
    float el0 = pl.dodge_el, rx, rz, d, livre = pl.dodge_clip == CLIP_ROLL ? 0.55f : 0.40f, pousa = pl.dodge_clip == CLIP_ROLL ? 0.47f : 0.29f;
    pl.dodge_el += dt;
    pl.dodge_t = skin_len(hero_model(), pl.dodge_clip) - pl.dodge_el;
    skin_root(hero_model(), pl.dodge_clip, el0, pl.dodge_el, &rx, &rz);
    d = sqrtf(rx * rx + rz * rz);
    move_body(&pl.x, &pl.z, pl.dodge_x * d, pl.dodge_z * d, 0.45f);
    if (el0 < pousa && pl.dodge_el >= pousa) { fx_dust(pl.x, pl.z, 4, 0.3f); audio_sfx(SFX_PASSO1 + 1, 70, 0); }
    if (pl.dodge_el >= livre) {
        if (pl.dodge_q && pl.drawn) { begin_attack(ATK_THRUST, 0); return; }
        if (stk_len > 0.12f && pl.dodge_t > 0.0f) {               /* levanta ja andando */
            pl.dodge_t = 0.0f;
            if (pl.dodge_clip == CLIP_ROLL) pl.vel = 1.2f + 3.2f * stk_len;
        }
    }
}

static void cast_fireball(void)
{
    int i, k, best = -1;
    float dx = sinf(pl.yaw), dz = cosf(pl.yaw), bd = 1e9f, dy = 0.0f;
    V3 start = v3(pl.x + dx * 0.6f, pl.y + 1.3f, pl.z + dz * 0.6f);
    for (i = 0; i < MAX_FB; i++) if (!fb[i].active) break;
    if (i == MAX_FB) return;
    start = skin_anchor(hero_model(), &pl_sa, ANC_HAND_L, v3(pl.x, pl.y, pl.z), pl.yaw, corpo_escala(hero_corpo));
    start = v3add(start, v3(dx * 0.15f, 0.03f, dz * 0.15f));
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

/* ---------- arco e flechas ---------- */
static float target_height(const Enemy *e);
static void enemy_damage(Enemy *e, float dmg, float kx, float kz);
static void player_damage(float dmg, float sx, float sz);

/* alvo do corpo de um inimigo para as flechas: raio e faixa de altura */
static void enemy_hitbox(const Enemy *e, float *r, float *y0, float *y1)
{
    float sc = e->boss ? 1.3f : 1.0f;
    *r = (kinds[e->type].body + 0.15f) * sc;
    *y0 = e->y + 0.1f;
    *y1 = e->y + (kinds[e->type].beast ? kinds[e->type].height * 1.7f : 1.95f * sc);
}

/* a flecha sai de 'from' e passa por 'to' (sobe um pouco para compensar a queda) */
static void spawn_arrow(V3 from, V3 to, float speed, float dmg, int foe)
{
    int i;
    V3 d = v3sub(to, from);
    float l = sqrtf(v3dot(d, d)) + 1e-4f, t = l / speed;
    for (i = 0; i < MAX_AR; i++) if (!ar[i].active) break;
    if (i == MAX_AR) {                        /* sem vaga: reaproveita a fincada mais velha */
        float lo = 1e9f; int k;
        for (k = 0; k < MAX_AR; k++) if (ar[k].stuck && ar[k].life < lo) { lo = ar[k].life; i = k; }
        if (i == MAX_AR) return;
    }
    ar[i].active = 1; ar[i].stuck = 0; ar[i].foe = foe; ar[i].dmg = dmg;
    ar[i].p = from;
    ar[i].v = v3scale(d, 1.0f / t);
    ar[i].v.y += 0.5f * ARROW_G * t;
    ar[i].life = 3.0f;
}

/* para onde o centro da tela aponta: primeiro inimigo ou chao no raio da camera (ate 70 m) */
static V3 aim_point(void)
{
    V3 p = aim_cam_p, f = aim_cam_f;
    float t, best = 1e9f;
    int k, hit = -1;
    for (k = 0; k < n_en; k++) {          /* inimigo no raio (com uma folga: mira assistida leve) */
        const Enemy *e = &en[k];
        float r, y0, y1, tt, px, pz, dd, yy;
        if (!e->alive || e->rise > 0.0f) continue;
        enemy_hitbox(e, &r, &y0, &y1);
        tt = (e->x - p.x) * f.x + (e->z - p.z) * f.z;
        tt /= (f.x * f.x + f.z * f.z) + 1e-6f;
        if (tt < 2.0f || tt > 60.0f) continue;
        px = p.x + f.x * tt - e->x; pz = p.z + f.z * tt - e->z;
        dd = sqrtf(px * px + pz * pz);
        yy = p.y + f.y * tt;
        if (dd < r + 0.02f * tt && yy > y0 - 0.3f && yy < y1 + 0.3f && tt < best) { best = tt; hit = k; }
    }
    for (t = 2.0f; t < 70.0f; t += 1.0f) {
        V3 q = v3add(p, v3scale(f, t));
        if (hit >= 0 && t >= best) {
            const Enemy *e = &en[hit];
            float r, y0, y1;
            enemy_hitbox(e, &r, &y0, &y1);
            return v3(e->x, clampf(q.y, y0 + 0.2f, y1 - 0.15f), e->z);
        }
        if (q.y < world_height(q.x, q.z)) return q;
    }
    return v3add(p, v3scale(f, 70.0f));
}

static void shoot_arrow(void)
{
    const Item *b = &items[equipped[EQ_BOW]];
    float k = clampf((pl.aim_t - 0.2f) / 0.7f, 0.25f, 1.0f);
    V3 from = skin_anchor(hero_model(), &pl_sa, ANC_HAND_L, v3(pl.x, pl.y, pl.z), pl.yaw, corpo_escala(hero_corpo)), to;
    from = v3add(from, v3(sinf(pl.yaw) * 0.15f, 0.03f, cosf(pl.yaw) * 0.15f));
    if (lock_t >= 0 && en[lock_t].alive) {
        const Enemy *e = &en[lock_t];
        to = v3(e->x, e->y + target_height(e), e->z);
    } else to = aim_point();
    spawn_arrow(from, to, 28.0f + 26.0f * k * (b->dmg > 1.2f ? 1.15f : 1.0f),
                (14.0f + (float)pl.level * 3.0f) * b->dmg * (0.35f + 0.65f * k), 0);
    pl.arrows--;
    pl.shot_t = 0.75f;
    skin_play(&pl_sa, CLIP_BOW_SHOT, 1, 1.0f);
    audio_sfx(SFX_GOLPE1 + (int)(srnd() * 3.0f) % 3, 55, 0);
    if (pl.arrows == 0) msg_push("Acabaram as flechas");
}

/* arco do arqueiro: na mao a distancia, nas costas de perto (adaga) ou quando ele desiste */
static void archer_bow(Enemy *e, float d, float dt)
{
    int quer = e->alive && e->aggro && !e->foe && (d > 4.5f || e->aim_t > 0.0f || e->shot_t > 0.0f);
    if (!quer || e->stun_t > 0.0f) e->bow_t = 0.0f;
    if (e->bow_t > 0.0f) e->bow_k = clampf((bw_saca[0] - e->bow_t * BOW_SPD - bw_saca[1]) / 0.14f, 0.001f, 1.0f);
    else if (quer) e->bow_k = e->bow_k > 0.0f ? clampf(e->bow_k + 5.0f * dt, 0.0f, 1.0f) : 0.0f;
    else e->bow_k = clampf(e->bow_k - 4.0f * dt, 0.0f, 1.0f);
    e->bow_mira = clampf(e->bow_mira + (e->aim_t > 0.0f || e->shot_t > 0.35f ? 5.0f : -4.0f) * dt, 0.0f, 1.0f);
}

/* bandido arqueiro solta a flecha no peito do jogador (com um erro que cresce com a distancia) */
static void enemy_shoot(Enemy *e)
{
    const SkinModel *m = e->look == 2 ? &skin_hero_f : &skin_hero_m;
    V3 from = skin_anchor(m, &e->sa, ANC_HAND_L, v3(e->x, e->y, e->z), e->yaw, 1.0f);
    float d = dist2d(pl.x, pl.z, e->x, e->z), err = 0.035f * d;
    V3 to = v3(pl.x + (ernd() - 0.5f) * err, pl.y + 1.15f + (ernd() - 0.5f) * err * 0.6f, pl.z + (ernd() - 0.5f) * err);
    from = v3add(from, v3(sinf(e->yaw) * 0.15f, 0.03f, cosf(e->yaw) * 0.15f));
    spawn_arrow(from, to, 30.0f, 9.0f * (1.0f + 0.3f * (float)(e->lvl - 1)), 1);
    sfx_at(SFX_GOLPE1 + (int)(srnd() * 3.0f) % 3, e->x, e->y + 1.4f, e->z, 60);
}

static void update_arrows(float dt)
{
    int i, k;
    for (i = 0; i < MAX_AR; i++) {
        Arrow *a = &ar[i];
        V3 p0;
        float gy;
        if (!a->active) continue;
        a->life -= dt;
        if (a->life <= 0.0f) { a->active = 0; continue; }
        if (a->stuck) {
            /* flecha do jogador fincada: passar por cima pega de volta */
            if (!a->foe && dist2d(pl.x, pl.z, a->p.x, a->p.z) < 1.1f && fabsf(pl.y - a->p.y) < 1.6f) {
                a->active = 0; pl.arrows++;
                msg_push("+1 flecha");
            }
            continue;
        }
        p0 = a->p;
        a->v.y -= ARROW_G * dt;
        a->p = v3add(a->p, v3scale(a->v, dt));
        if (!a->foe) {
            for (k = 0; k < n_en; k++) {
                Enemy *e = &en[k];
                float r, y0, y1, sx, sz, t, cx, cz, cy;
                if (!e->alive || e->rise > 0.0f) continue;
                if (fabsf(e->x - a->p.x) > 4.0f || fabsf(e->z - a->p.z) > 4.0f) continue;
                enemy_hitbox(e, &r, &y0, &y1);
                sx = a->p.x - p0.x; sz = a->p.z - p0.z;
                t = clampf(((e->x - p0.x) * sx + (e->z - p0.z) * sz) / (sx * sx + sz * sz + 1e-6f), 0.0f, 1.0f);
                cx = p0.x + sx * t - e->x; cz = p0.z + sz * t - e->z; cy = p0.y + (a->p.y - p0.y) * t;
                if (cx * cx + cz * cz < r * r && cy > y0 && cy < y1) {
                    float dmg = a->dmg, vl = sqrtf(a->v.x * a->v.x + a->v.z * a->v.z) + 1e-4f;
                    if (!e->aggro && e->hp > 0.0f) { dmg *= 2.0f; msg_push("Ataque furtivo! Dano x2"); }
                    enemy_damage(e, dmg, a->v.x / vl * 0.25f, a->v.z / vl * 0.25f);
                    e->alert = 8.0f;
                    a->active = 0;
                    break;
                }
            }
            if (!a->active) continue;
        } else if (state == ST_PLAY) {
            float sx = a->p.x - p0.x, sz = a->p.z - p0.z, t, cx, cz, cy;
            t = clampf(((pl.x - p0.x) * sx + (pl.z - p0.z) * sz) / (sx * sx + sz * sz + 1e-6f), 0.0f, 1.0f);
            cx = p0.x + sx * t - pl.x; cz = p0.z + sz * t - pl.z; cy = p0.y + (a->p.y - p0.y) * t;
            if (cx * cx + cz * cz < 0.42f * 0.42f && cy > pl.y + 0.2f && cy < pl.y + 1.9f) {
                player_damage(a->dmg, p0.x - sx * 20.0f, p0.z - sz * 20.0f);
                a->active = 0;
                continue;
            }
        }
        gy = world_height(a->p.x, a->p.z);
        if (a->p.y < gy + 0.03f) {                      /* chao: finca (e o jogador pode pegar de volta) */
            a->p = v3add(p0, v3scale(v3sub(a->p, p0), clampf((p0.y - gy) / (p0.y - a->p.y + 1e-4f), 0.0f, 1.0f)));
            a->p.y = gy + 0.02f;
            a->stuck = 1; a->life = a->foe ? 5.0f : 30.0f;
            continue;
        }
        if (world_solid(a->p.x, a->p.y, a->p.z)) {      /* parede, cerca, casa */
            a->p = v3add(p0, v3scale(v3sub(a->p, p0), 0.35f));
            a->stuck = 1; a->life = a->foe ? 5.0f : 12.0f;
            continue;
        }
        {   /* troncos das arvores */
            float tn[4][4];
            int n = world_trees_near(a->p.x, a->p.z, 2.4f, tn, 4);
            for (k = 0; k < n; k++)
                if (tn[k][3] < 0.0f ? dist2d(a->p.x, a->p.z, tn[k][0], tn[k][2]) < -0.85f * tn[k][3] && a->p.y < tn[k][1] - 1.5f * tn[k][3]
                                    : dist2d(a->p.x, a->p.z, tn[k][0], tn[k][2]) < 0.36f * tn[k][3] + 0.05f && a->p.y < tn[k][1] + 4.5f * tn[k][3]) {
                    a->stuck = 1; a->life = a->foe ? 5.0f : 12.0f;
                    break;
                }
        }
    }
}

/* ------------------------------------------------------------------ */
/* atualizacao                                                         */
/* ------------------------------------------------------------------ */

static float target_height(const Enemy *e)
{
    if (e->boss) return e->type == EN_WOLF ? 0.9f : 1.65f;
    return kinds[e->type].height;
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
    if (pressed & BTN_R3) {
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
    {
        const Enemy *e = &en[lock_t];
        float d = dist2d(pl.x, pl.z, e->x, e->z);
        float want = atan2f(e->x - pl.x, e->z - pl.z);
        cam_yaw = turn_to(cam_yaw, want, 5.0f * dt);
        cam_pitch = lerpf(cam_pitch, clampf(0.16f + atan2f(pl.y + 1.4f - (e->y + target_height(e)), d + 3.0f), 0.0f, 0.6f),
                          clampf(4.0f * dt, 0.0f, 1.0f));
    }
}

/* direcao da mira do arco: o alvo travado ou o centro da tela */
static float bow_yaw(void)
{
    if (lock_t >= 0 && en[lock_t].alive) return atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z);
    return cam_yaw;
}

static int near_chest(void);
static int near_camp_chest(void);
static int near_villager(void);
static int near_npc(void);
#define CAST_LEN 0.62f       /* conjurando (o clipe continua ate voltar para a guarda) */

/* X esta ocupado com conversa, bau ou objeto? Em plena luta (inimigo a menos de 7 m e arma na mao) ele e sempre esquiva */
static int cross_dodge;
static int enemy_near(float r)
{
    int i;
    for (i = 0; i < n_en; i++)
        if (en[i].alive && en[i].aggro && !en[i].foe && dist2d(pl.x, pl.z, en[i].x, en[i].z) < r) return 1;
    return 0;
}
/* em luta: arma na mao e inimigo por perto, alvo travado, ou golpeando, defendendo, esquivando */
static int fighting(void)
{
    if (pl.atk_t > 0.0f || pl.dodge_t > 0.0f || pl.stun_t > 0.0f || (lock_t >= 0 && armed())) return 1;
    return armed() && enemy_near(11.0f);
}
static int cross_busy(void)
{
    cross_dodge = 1;
    if ((armed() || pl.dodge_t > 0.0f) && enemy_near(7.0f)) return 0;
    if (near_npc() || near_villager() >= 0 || near_chest() >= 0 || near_camp_chest() >= 0 || near_axe()) cross_dodge = 0;
    return !cross_dodge;
}

static void update_player(const Input *in, unsigned pressed, float dt)
{
    float mx = in->lx, mz = -in->ly, len, speed;
    float fx = sinf(cam_yaw), fz = cosf(cam_yaw);
    float rx = -cosf(cam_yaw), rz = sinf(cam_yaw);
    float wx, wz, gh, ox = pl.x, oz = pl.z;

    /* camera */
    if (pressed & BTN_L3) cam_mode ^= 1;
    update_lock(in, pressed, dt);
    if (lock_t < 0) {
        cam_yaw = wrap_angle(cam_yaw + in->rx * 2.6f * dt);
        cam_pitch = clampf(cam_pitch + in->ry * 1.6f * dt, -0.3f, 0.9f);
    }
    fx = sinf(cam_yaw); fz = cosf(cam_yaw);
    rx = -cosf(cam_yaw); rz = sinf(cam_yaw);

    wx = fx * mz + rx * mx;
    wz = fz * mz + rz * mx;
    len = sqrtf(wx * wx + wz * wz);
    if (len > 1.0f) { wx /= len; wz /= len; len = 1.0f; }
    stk_x = wx; stk_z = wz; stk_len = len;

    {   /* primeira luta: lembra os botoes de defesa */
        static int dica;
        if (!dica && pl.drawn && !pl.bow_mode && enemy_near(9.0f)) {
            dica = 1;
            msg_push("L1: defender. Na hora da pancada, apara");
            msg_push("X: esquiva para trás; com o analógico, rola");
        }
    }
    /* tempos do combate */
    if (pl.bonus_t > 0.0f) pl.bonus_t -= dt;
    if (pl.flinch_t > 0.0f) pl.flinch_t -= dt;
    if (pl.ghit_t > 0.0f) pl.ghit_t -= dt;
    if (pl.parry_t > 0.0f) pl.parry_t -= dt;
    if (pl.buf_t > 0.0f) pl.buf_t -= dt;
    body_slide(&pl.x, &pl.z, &pl.vx, &pl.vz, 0.45f, dt);
    if (pl.stun_t > 0.0f) {                   /* cambaleando ou no chao: o corpo anda com o clipe */
        float t0 = pl_sa.t, rx, rz;
        pl.stun_t -= dt;
        skin_root(hero_model(), pl.stun_clip, t0, t0 + dt * pl_sa.speed, &rx, &rz);
        root_move(&pl.x, &pl.z, pl.yaw, rx, rz, 0.45f);
        if (pl.stun_t < 0.25f && pl.stun_clip != CLIP_DOWN && (pressed & BTN_CROSS)) pl.stun_t = 0.0f;   /* sai rolando */
    }
    /* X: esquiva (se nao houver com quem falar ou o que abrir por perto); pedida no meio de um golpe, sai assim que der */
    if ((pressed & BTN_CROSS) && state == ST_PLAY && !cross_busy()) pl.buf_t = 0.40f;
    if (pl.buf_t > 0.0f && dodge_can()) { pl.buf_t = 0.0f; dodge_start(); }
    if (pl.dodge_t > 0.0f) dodge_step(dt);

    /* sacar e guardar */
    if (pl.draw_t > 0.0f) {
        pl.draw_t -= dt;
        if (pl.draw_t <= 0.0f) {
            pl.draw_t = 0.0f; pl.drawn = pl.draw_to;
            if (pl.draw_q) { pl.draw_q = 0; start_draw(!pl.drawn); }
            else if (pl.draw_atk && pl.drawn && pl.onground) { pl.draw_atk = 0; begin_attack(0, (in->buttons & BTN_R1) != 0); }
        }
    }
    if (pl.bow_t > 0.0f) {
        pl.bow_t -= dt; pl.bow_el += dt * pl.bow_v;
        if (pl.bow_t <= 0.0f) {
            pl.bow_t = 0.0f; pl.bow_in = pl.bow_to;
            if (pl.bow_q) { pl.bow_q = 0; if (pl.bow_mode) start_bow(!pl.bow_in); }
        }
    }
    if ((pressed & BTN_SQUARE) && pl.draw_t > 0.0f) pl.draw_q = 1;
    if ((pressed & BTN_SQUARE) && pl.bow_t > 0.0f) pl.bow_q = 1;
    if ((pressed & BTN_R1) && pl.draw_t > 0.0f && pl.draw_to) pl.draw_atk = 1;
    {
        int free_ = pl.atk_t <= 0.0f && pl.cast_t <= 0.0f && pl.draw_t <= 0.0f && pl.bow_t <= 0.0f && pl.onground && state == ST_PLAY &&
                    pl.aim_t <= 0.0f && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f;
        /* direcional: os quatro atalhos (pocoes, armas, arco...), escolhidos no menu de equipamentos */
        if (state == ST_PLAY) {
            static const unsigned dir[4] = { BTN_UP, BTN_RIGHT, BTN_DOWN, BTN_LEFT };
            int k;
            for (k = 0; k < 4; k++) if (pressed & dir[k]) atalho_usa(k, free_);
        }
        if (equipped[EQ_BOW] < 0) pl.bow_mode = pl.bow_in = 0;
        /* R2 e o arco (se houver um); R1 e L1, a arma de perto. O que nao esta na mao e sacado, e o outro da lugar a ele */
        if (state == ST_PLAY && equipped[EQ_BOW] < 0 && (pressed & BTN_R2)) msg_push("Nenhum arco equipado");
        if (free_ && equipped[EQ_BOW] >= 0 && (in->buttons & BTN_R2) && !bow_hand()) {
            pl.bow_mode = 1; pl.ligeiro = 1;
            if (!pl.drawn) { pl.rearma = 0; start_bow(1); }
        } else if (free_ && pl.bow_mode && !(in->buttons & BTN_R2) && (pressed & (BTN_R1 | BTN_L1))) {      /* so troca: o golpe e no proximo R1 */
            pl.bow_mode = 0; pl.ligeiro = 1;
            if (pl.bow_in) { pl.rearma = 1; start_bow(0); }
            else { pl.rearma = 0; start_draw(1); }
        }
        if (!free_ || pl.draw_t > 0.0f || pl.bow_t > 0.0f) {}
        /* trocou entre a espada e o arco com a arma na mao: guarda uma e saca a outra */
        else if (pl.bow_mode ? pl.drawn : pl.bow_in) {
            pl.rearma = pl.ligeiro = 1;
            if (pl.bow_mode) start_draw(0); else start_bow(0);
        } else if (pl.rearma) {
            pl.rearma = 0;
            if (pl.bow_mode) start_bow(1); else start_draw(1);
            pl.ligeiro = 0;
        } else {
            pl.ligeiro = 0;
            if (pressed & BTN_SQUARE) { if (pl.bow_mode) start_bow(!pl.bow_in); else start_draw(!pl.drawn); }      /* Quadrado: saca ou guarda a arma da vez */
            else if (!pl.bow_mode && !pl.drawn && (pressed & (BTN_R1 | BTN_L1))) start_draw(1);      /* atacar ou defender com a arma guardada: saca primeiro */
        }
    }
    /* arco: R2 segurado puxa a corda; soltar atira (mais forca quanto mais tempo puxou) */
    if (pl.bow_mode && state == ST_PLAY) {
        int can = pl.bow_in && pl.bow_t <= 0.0f && pl.draw_t <= 0.0f && pl.atk_t <= 0.0f && pl.cast_t <= 0.0f && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f;
        if ((in->buttons & BTN_R2) && can) {
            if (pl.arrows <= 0) { if (pressed & BTN_R2) msg_push("Sem flechas: a Ingrid vende no armazém"); }
            else pl.aim_t += dt * items[equipped[EQ_BOW]].speed;
        } else if (pl.aim_t > 0.0f) {
            if (pl.aim_t >= 0.4f && can) shoot_arrow();      /* antes disso a flecha nem esta na corda */
            pl.aim_t = 0.0f;
        }
    } else pl.aim_t = 0.0f;
    if (pl.shot_t > 0.0f) pl.shot_t -= dt;
    pl.bow_mira = clampf(pl.bow_mira + (pl.aim_t > 0.0f || pl.shot_t > 0.32f ? 5.0f : -4.0f) * dt, 0.0f, 1.0f);
    pl.bow_some = clampf(pl.bow_some + (pl.cast_t > 0.0f ? 8.0f : -5.0f) * dt, 0.0f, 1.0f);      /* a mao esquerda faz a magia: o arco espera nas costas */
    /* L1: defende (com o escudo, a arma atravessada ou os antebracos). Apertado bem na hora da pancada, apara */
    {
        int antes = pl.blocking;
        pl.blocking = (in->buttons & BTN_L1) && pl.atk_t <= 0.0f && pl.cast_t <= 0.0f && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f &&
                      pl.onground && state == ST_PLAY && pl.drawn && pl.draw_t <= 0.0f;
        if (pl.blocking && !antes) { pl.guard_t = 0.0f; pl.guard_ok = pl.guard_rest <= 0.0f; }
        else if (pl.blocking) pl.guard_t += dt;
        if (pl.blocking) pl.guard_rest = 0.25f;
        else if (!(in->buttons & BTN_L1) && pl.guard_rest > 0.0f) pl.guard_rest -= dt;
        if (pl.blocking && (pressed & BTN_R1)) {                 /* L1 + R1: empurra com o escudo (ou com o pe) */
            if (pl.sp >= SHOVE_COST) { pl.sp -= SHOVE_COST; begin_attack(ATK_SHOVE, 0); }
            else msg_push("Sem vigor para empurrar");
        }
    }
    /* quanto mais empurra o analogico, mais depressa: anda, trota, corre e, no fim do curso, dispara. Cada passo segura um pouco antes de
       voltar ao de baixo, para o dedo tremendo na divisa nao ficar trocando */
    pl.empurra = len > 0.05f;
    if (len > 0.05f) {
        static const float sobe[3] = { 0.36f, 0.64f, 0.87f };
        while (pl.marcha < 3 && len > sobe[pl.marcha]) pl.marcha++;
        while (pl.marcha > 0 && len < sobe[pl.marcha - 1] - 0.07f) pl.marcha--;
    } else if (pl.vel < 0.3f) pl.marcha = 0;
    pl.sprinting = pl.marcha == 3 && len > 0.05f && lock_t < 0 && !pl.blocking && pl.aim_t <= 0.0f && pl.shot_t <= 0.0f && pl.cast_t <= 0.0f &&
                   pl.draw_t <= 0.0f && pl.bow_t <= 0.0f && pl.atk_t <= 0.0f && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f;
    {   /* direcao do passo em relacao ao corpo (para a velocidade e para escolher as pernas) */
        float s_ = sinf(pl.yaw), c_ = cosf(pl.yaw);
        if (len > 0.05f) { pl.mfwd = (wx * s_ + wz * c_) / len; pl.mright = -(wx * c_ - wz * s_) / len; }
    }
    speed = pl.marcha == 3 ? DISPARA : pl.marcha == 2 ? 4.4f + 1.2f * len : pl.marcha == 1 ? 2.2f + 1.9f * len : 0.9f + 2.6f * len;
    if (lock_t >= 0)                                                  /* alvo fixado: anda em guarda, sem dar as costas */
        speed = (0.9f + 2.1f * len) * (pl.mfwd < -0.5f ? 0.80f : pl.mfwd < 0.6f ? 0.92f : 1.0f);
    if (pl.cast_t > 0.0f || pl.draw_t > 0.0f || pl.bow_t > 0.0f) {      /* conjurando ou sacando andando */
        float lim = pl.ligeiro ? 3.4f : 2.4f;
        if (speed > lim) speed = lim;
    }
    if (pl.blocking) speed = pl.ghit_t > 0.0f ? 0.6f : 0.6f + 1.4f * len;
    if (pl.parry_t > 0.0f) speed = 0.8f;
    if (pl.aim_t > 0.0f || pl.shot_t > 0.0f) speed = 0.5f + 1.5f * len;      /* mirando: passos curtos */
    if (pl.y < W_WATER - 0.2f) speed *= 0.6f;

    if (pl.atk_t > 0.0f) {                                            /* golpe: o corpo anda com ele (attack_step) */
        if (state == ST_PLAY) attack_step(in, dt);
        if (pl.atk_t <= 0.0f) { pl.combo = 0; pl.combo_queued = 0; pl.atk_hold = 0; pl.walk_k = 0.0f; pl.atk_t = 0.0f; }
        else len *= pl.walk_k;
    } else if (pl.dodge_t > 0.0f || pl.stun_t > 0.0f) {
        len = 0.0f; pl.spd = 0.0f;
    } else {
        if (len > 0.05f) {
            pl.dirx = wx / len; pl.dirz = wz / len;
            if (pl.aim_t > 0.0f || pl.shot_t > 0.0f) pl.yaw = turn_to(pl.yaw, bow_yaw(), 14.0f * dt);
            else if (lock_t >= 0) pl.yaw = turn_to(pl.yaw, atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z), 12.0f * dt);
            else pl.yaw = turn_to(pl.yaw, atan2f(wx, wz), 10.0f * dt);
        } else speed = 0.0f;
        /* pega e perde velocidade aos poucos: 0,2 s ate correr, 0,15 s para parar */
        pl.vel += clampf(speed - pl.vel, -(pl.vel > 6.0f ? 48.0f : 36.0f) * dt, 27.0f * dt);
        if (pl.vel > 0.02f) move_body(&pl.x, &pl.z, pl.dirx * pl.vel * dt, pl.dirz * pl.vel * dt, 0.45f);
        else pl.vel = 0.0f;
        pl.spd = pl.vel;
    }
    if (pl.atk_t > 0.0f) pl.vel = pl.spd;
    pl.move = lerpf(pl.move, len, clampf(10.0f * dt, 0.0f, 1.0f));
    {   /* passos de lado, de costas, mirando ou defendendo: um a cada passada. Andando e correndo para a frente, ver som_dos_passos */
        static float step_d;
        static int step_n;
        if (marcha_do_clipe(pl_sa.clip) >= 0 && pl_sa.legs_w <= 0.5f) step_d = 0.0f;
        else if (pl.onground && pl.spd > 0.3f && pl.y > W_WATER - 0.2f) {
            step_d += pl.spd * dt;
            if (step_d > 0.45f + 0.17f * pl.spd) {          /* passada: ~0,85 m andando, ~1,3 m trotando, ~2 m correndo */
                step_d = 0.0f;
                audio_sfx(SFX_PASSO1 + (step_n++ & 3), pl.sprinting ? 55 : 38, 0);
            }
        } else step_d = 0.7f;    /* o primeiro passo sai logo */
    }

    /* pulo e gravidade */
    gh = world_height(pl.x, pl.z);
    if ((pressed & BTN_TRIANGLE) && pl.onground && !pl.blocking && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f && pl.atk_t <= 0.0f && pl.bow_t <= 0.0f) {
        pl.vy = 7.0f; pl.onground = 0; pl.jumped = 1; pl.air_t = 0.0f; pl.land_t = 0.0f;
        if (pl.cast_t <= 0.0f) skin_play(&pl_sa, com_duas(CLIP_JUMP), 1, 1.0f);
    }
    pl.vy -= 20.0f * dt;
    pl.y += pl.vy * dt;
    /* descendo ladeira correndo: continua colado no chao (sem virar "queda" a cada degrau do terreno) */
    if (pl.onground && !pl.jumped && pl.y > gh && pl.y - gh < 0.45f) pl.y = gh;
    if (pl.y <= gh) {
        if (!pl.onground && (pl.jumped || pl.air_t > 0.35f)) {   /* aterrissou */
            pl.land_t = 0.32f;
            audio_sfx(SFX_PASSO1, 60, 0);
            audio_sfx(SFX_PASSO2, 50, 0);
        }
        pl.y = gh; pl.vy = 0.0f; pl.onground = 1; pl.jumped = 0; pl.air_t = 0.0f;
    } else if (pl.y > gh + 0.05f) pl.onground = 0;
    if (!pl.onground) pl.air_t += dt;
    if (pl.land_t > 0.0f) pl.land_t -= dt;

    /* vigor */
    if (pl.dodge_t <= 0.0f) pl.sp += (pl.atk_t > 0.0f || pl.blocking ? 7.0f : pl.sprinting ? 9.0f : 18.0f) * dt;      /* disparando ele volta mais devagar */
    pl.mp += 4.0f * dt;
    pl.hp += 0.8f * dt;
    pl.sp = clampf(pl.sp, 0.0f, pl.maxsp);
    pl.mp = clampf(pl.mp, 0.0f, pl.maxmp);
    pl.hp = clampf(pl.hp, 0.0f, pl.maxhp);

    pl.r1_t = in->buttons & BTN_R1 ? pl.r1_t + dt : 0.0f;
    /* R1: o golpe leve comeca na hora; segurando, o corpo espera armado e vira golpe forte (attack_step) */
    if ((pressed & BTN_R1) && pl.drawn && pl.draw_t <= 0.0f && !pl.blocking && state == ST_PLAY) attack_request((in->buttons & BTN_R1) != 0);

    /* magia */
    if ((pressed & BTN_L2) && pl.cast_t <= 0.0f && pl.atk_t <= 0.0f && pl.aim_t <= 0.0f && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f && pl.draw_t <= 0.0f && pl.bow_t <= 0.0f) {
        if (pl.mp >= 20.0f) {
            pl.mp -= 20.0f;
            pl.cast_t = CAST_LEN;
            pl.flinch_t = pl.ghit_t = pl.parry_t = 0.0f;
            skin_play(&pl_sa, CLIP_CAST, 1, 1.0f);
            skin_fade(&pl_sa, 0.08f);
            {   /* de frente para o alvo (ou para onde a camera olha) */
                int t = assist_target(24.0f);
                if (t >= 0) pl.yaw = atan2f(en[t].x - pl.x, en[t].z - pl.z);
            }
        } else msg_push("Magia insuficiente");
    }
    if (pl.cast_t > 0.0f) {
        float t0 = CAST_LEN - pl.cast_t, rx, rz;
        pl.cast_t -= dt;
        skin_root(hero_model(), CLIP_CAST, t0, t0 + dt, &rx, &rz);
        if (len < 0.05f) root_move(&pl.x, &pl.z, pl.yaw, rx, rz, 0.45f);
        if (t0 < CAST_AT && t0 + dt >= CAST_AT) { cast_fireball(); audio_sfx(SFX_GOLPE3, 50, 0); }
    }

    if (pl.hurt > 0.0f) pl.hurt -= dt;
    if (shake_t > 0.0f) shake_t -= dt;
    /* mirando com o arco: de frente para a mira */
    if ((pl.aim_t > 0.0f || pl.shot_t > 0.0f) && len <= 0.05f) pl.yaw = turn_to(pl.yaw, bow_yaw(), 14.0f * dt);
    /* golpe, esquiva, tombo: a camera alcanca o corpo um instante depois */
    {
        float k = 1.0f - clampf(6.5f * dt, 0.0f, 1.0f), l;
        cam_lx *= k; cam_lz *= k;
        if (pl.atk_t > 0.0f || pl.dodge_t > 0.0f || pl.stun_t > 0.0f) { cam_lx += pl.x - ox; cam_lz += pl.z - oz; }
        l = sqrtf(cam_lx * cam_lx + cam_lz * cam_lz);
        if (l > 0.75f) { cam_lx *= 0.75f / l; cam_lz *= 0.75f / l; }
    }
    /* parado com alvo travado: continua de frente para ele */
    if (pl.aim_t > 0.0f || pl.shot_t > 0.0f) {}
    else if (lock_t >= 0 && len <= 0.05f && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f && pl.atk_t <= 0.0f)
        pl.yaw = turn_to(pl.yaw, atan2f(en[lock_t].x - pl.x, en[lock_t].z - pl.z), 10.0f * dt);
}

/* ------------------------------------------------------------------ */
/* mortos que saem da terra, o cemiterio de Valdrun e o Senhor Draugr   */
/* ------------------------------------------------------------------ */

/* terra jogada para cima: torroes que caem e poeira */
static void fx_earth(V3 p, int n, float force, float spread)
{
    int k;
    for (k = 0; k < n; k++) {
        float c = 0.7f + fxr() * 0.6f;
        V3 v = v3(rsym(1.3f) * force, (1.4f + fxr() * 2.2f) * force, rsym(1.3f) * force);
        Particle *q = fx(v3(p.x + rsym(spread), p.y + 0.05f, p.z + rsym(spread)), v, 0.7f + fxr() * 0.5f, 0.05f + fxr() * 0.13f, 0.0f, 9.0f,
                         col(78 * c, 58 * c, 40 * c), col(62 * c, 46 * c, 32 * c), FX_BLOOD, 0, 128);
        q->drag = 0.6f;
    }
    for (k = 0; k <= n / 7; k++) {
        Particle *q = fx(v3(p.x + rsym(spread), p.y + 0.1f, p.z + rsym(spread)), v3(rsym(0.6f) * force, 0.5f * force, rsym(0.6f) * force),
                         0.8f + fxr() * 0.6f, 0.3f + 0.3f * spread, 0.6f, 0.35f, col(98, 84, 68), col(120, 112, 100), FX_SMOKE, 0, 46);
        q->kind = 1; q->drag = 2.0f;                 /* a poeira assenta logo: nao tapa quem esta saindo */
    }
}

static void leap_start(Enemy *e, float x, float z);
/* comeca a sair da terra; k = ritmo (1 = 2,9 s) */
static void rise_start(Enemy *e, float k)
{
    if (e->boss) e->maxhp = BOSS_HP * (1.0f + 0.1f * (float)(pl.level - 1));
    enemy_fresh(e);
    e->rise = RISE_T / k; e->rise_k = k;
    e->yaw = atan2f(pl.x - e->x, pl.z - e->z);
    e->y = world_height(e->x, e->z);
    skin_play(&e->sa, CLIP_RISE, 1, k);
    e->sa.blend = 1.0f;                    /* sem mistura com a pose de antes: apareceria de pe por um instante */
}

static void rise_step(Enemy *e, float dt)
{
    float a = RISE_T - e->rise * e->rise_k, b, sc = e->boss ? 1.3f : 1.0f, s = sinf(e->yaw), c = cosf(e->yaw), y;
    e->rise -= dt;
    b = RISE_T - e->rise * e->rise_k;
    y = world_height(e->x, e->z);
#define PASSOU(t) (a < (t) && b >= (t))
    if (PASSOU(0.05f)) {                   /* a mao direita rasga a terra */
        fx_earth(v3(e->x - c * 0.18f * sc, y, e->z + s * 0.18f * sc), 14, 0.9f * sc, 0.12f);
        sfx_at(SFX_TERRA, e->x, y, e->z, 85);
    }
    if (PASSOU(0.40f)) {                   /* a cova se abre: cabeca e mao esquerda */
        world_mound_open(e->x, e->z, 1);
        fx_earth(v3(e->x, y, e->z), 26, 1.15f * sc, 0.45f);
        sfx_at(SFX_TERRA, e->x, y, e->z, 95);
    }
    if (PASSOU(0.95f)) fx_earth(v3(e->x + c * 0.34f * sc + s * 0.33f * sc, y, e->z - s * 0.34f * sc + c * 0.33f * sc), 7, 0.5f, 0.12f);
    if (b > 0.6f && b < 2.4f && fxr() < dt * 14.0f)              /* a terra escorre do corpo */
        fx_earth(v3(e->x + rsym(0.25f), y + clampf((b - 0.6f) * 0.7f, 0.0f, 1.2f), e->z + rsym(0.25f)), 2, 0.25f, 0.2f);
    if (PASSOU(1.5f)) sfx_at(SFX_ZUMBI_GEME, e->x, y + 1.0f, e->z, e->boss ? 100 : 85);
#undef PASSOU
    if (state == ST_PLAY && b > 0.3f) {    /* quem estiver em cima da cova e empurrado para fora */
        float px = pl.x - e->x, pz = pl.z - e->z, d = sqrtf(px * px + pz * pz);
        if (d < 0.05f) { px = s; pz = c; d = 1.0f; }
        if (d < 1.2f * sc) move_body(&pl.x, &pl.z, px / d * 3.0f * dt, pz / d * 3.0f * dt, 0.45f);
    }
    e->y = y;
    if (e->rise > 0.0f) return;
    e->rise = 0.0f;
    e->aggro = 1;
    if (e->fl & EF_CEM) e->cem = CEM_UP;
    if (e->boss) {                         /* salta para fora da fossa e desce com os punhos no chao */
        V3 p = world_cem_point(0.0f, -4.6f);
        sfx_at(SFX_RUGIDO, e->x, y + 1.8f, e->z, 100);
        leap_start(e, p.x, p.z);
    }
}

static float boss_dmg(const Enemy *e) { return BOSS_DMG * (1.0f + 0.05f * (float)(pl.level - 1)) * (e->rage ? 1.15f : 1.0f); }

/* os punhos do chefe batem no chao: poeira em volta, tremor e dano em quem estiver perto (no ar, a onda passa por baixo) */
static void slam_land(Enemy *e)
{
    float s = sinf(e->yaw), c = cosf(e->yaw), px = e->x + s * 1.3f, pz = e->z + c * 1.3f, y = world_height(px, pz);
    int k;
    for (k = 0; k < 14; k++) {
        float a = (float)k * 0.4488f;
        fx_earth(v3(px + sinf(a) * 1.5f, y, pz + cosf(a) * 1.5f), 3, 1.0f, 0.3f);
        {
            Particle *q = fx(v3(px + sinf(a) * 0.8f, y + 0.15f, pz + cosf(a) * 0.8f), v3(sinf(a) * 4.2f, 0.3f, cosf(a) * 4.2f), 0.7f, 0.5f, 1.4f, 0.0f,
                             col(112, 98, 80), col(130, 122, 110), FX_SMOKE, 0, 80);
            q->drag = 2.4f;
        }
    }
    sfx_at(SFX_IMPACTO, px, y, pz, 100);
    k = (int)dist2d(pl.x, pl.z, px, pz);
    if (k < 14) shake_t = 0.5f - 0.03f * (float)k;
    if (state == ST_PLAY && dist2d(pl.x, pl.z, px, pz) < 3.3f && pl.y < world_height(pl.x, pl.z) + 0.7f) {
        player_hit(boss_dmg(e) * 1.55f, e->x, e->z, AF_DOWN, e);       /* derruba quem estiver no lugar errado */
    }
}

static void leap_start(Enemy *e, float x, float z)
{
    e->leap = SLAM_HIT;
    e->lx0 = e->x; e->ly0 = e->y; e->lz0 = e->z; e->lx1 = x; e->lz1 = z;
    e->yaw = atan2f(x - e->x, z - e->z);
    e->far_t = 0.0f; e->slam = 0.0f; e->atk_anim = 0.0f; e->pending = 0; e->atk = e->atk_next = 0;
    skin_play(&e->sa, CLIP_SLAM, 1, 1.0f);
}

static void leap_step(Enemy *e, float dt)
{
    float k;
    e->leap -= dt;
    k = clampf(1.0f - e->leap / SLAM_HIT, 0.0f, 1.0f);
    k = smooth(0.18f, 1.0f, k);                       /* junta forca antes de sair do chao */
    e->x = lerpf(e->lx0, e->lx1, k); e->z = lerpf(e->lz0, e->lz1, k);
    e->y = lerpf(e->ly0, world_height(e->x, e->z), k) + 5.2f * k * (1.0f - k);
    if (e->leap > 0.0f) return;
    e->leap = 0.0f;
    world_collide(&e->x, &e->z, 0.55f);
    e->y = world_height(e->x, e->z);
    e->slam = SLAM_T - SLAM_HIT;                      /* so a recuperacao do golpe */
    e->atk_cd = 1.0f;
    slam_land(e);
}

/* golpes especiais do chefe; 1 = esta ocupado com um */
static int boss_special(Enemy *e, float d, float dx, float dz, float range, float dt)
{
    if (e->slam > 0.0f) {
        float a = SLAM_T - e->slam;
        e->slam -= dt;
        if (a < 0.55f) e->yaw = turn_to(e->yaw, atan2f(dx, dz), 3.5f * dt);      /* mira enquanto ergue os bracos */
        if (a < SLAM_HIT && SLAM_T - e->slam >= SLAM_HIT) slam_land(e);
        if (e->slam < 0.0f) e->slam = 0.0f;
        return 1;
    }
    if (!e->aggro) { e->far_t = 0.0f; return 0; }
    e->far_t = d > 5.0f ? e->far_t + dt : 0.0f;
    if (e->atk_cd > 0.0f || e->atk || e->stun_t > 0.0f) return 0;
    if (d > 5.0f && d < 15.0f && e->far_t > (e->rage ? 1.3f : 2.4f)) {           /* o jogador foge ou atira de longe: salta nele */
        float x = pl.x - dx / d * 0.9f, z = pl.z - dz / d * 0.9f;
        if (world_height(x, z) > W_WATER) { leap_start(e, x, z); return 1; }
    }
    if (d <= range * 0.85f && ++e->golpes % 3 == 0) {                             /* a cada tres golpes, um pesado */
        e->slam = SLAM_T; e->atk_cd = 1.2f;
        skin_play(&e->sa, CLIP_SLAM, 1, 1.0f);
        sfx_at(SFX_RUGIDO, e->x, e->y + 1.8f, e->z, 70);
        return 1;
    }
    return 0;
}

/* tudo de volta para debaixo da terra (jogo novo, jogo carregado, ou o jogador ficou muito tempo longe) */
static void cemetery_reset(void)
{
    int i;
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        if (!(e->fl & EF_CEM)) continue;
        e->alive = 0; e->dead_t = 999.0f; e->aggro = 0; e->rise = e->leap = e->slam = 0.0f; e->cem = CEM_BURIED;
        e->x = e->homex; e->z = e->homez;
        if (!e->boss) world_grave_open(e->grave, 0);
        else if (boss_dead) e->cem = CEM_KILLED;
    }
    cem_st = CS_CALM; cem_kills = 0; cem_t = 0.0f; cem_away = 0.0f;
    cem_lid_t = boss_dead ? 1.0f : 0.0f;
    world_boss_lid(cem_lid_t);
}

/* As covas marcadas acordam quando o jogador se aproxima; dai em diante os outros vao saindo aos poucos. So depois que todos
   caem a tampa do tumulo se arrasta e o Senhor Draugr sobe. Quem foge do cemiterio deixa os que sobraram voltarem para a terra */
static void cemetery_update(float dt)
{
    int i, up = 0, perto = 0, outros = 0, best = -1, boss = -1, noite = night_k() > 0.55f, max_up = noite ? 4 : 3;
    float bd = 1e9f, dc = dist2d(pl.x, pl.z, CEM_X, CEM_Z);
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float d;
        if (!(e->fl & EF_CEM)) {           /* morto que veio de fora e esta no cemiterio tambem conta: o chefe espera */
            if (e->alive && e->type == EN_DRAUGR && dist2d(e->x, e->z, CEM_X, CEM_Z) < 20.0f) outros++;
            continue;
        }
        if (e->alive && dist2d(pl.x, pl.z, e->x, e->z) < 30.0f) perto++;
        if (e->boss) { boss = i; continue; }
        if (e->alive) up++;
        if (e->cem != CEM_BURIED || e->alive) continue;
        d = dist2d(pl.x, pl.z, e->homex, e->homez);
        if (d < bd) { bd = d; best = i; }
    }
#ifdef HOST_BUILD
    if (getenv("CEMCHEFE") && cem_st == CS_CALM && !cem_kills) {       /* teste: os oito ja cairam */
        for (i = 0; i < n_en; i++) if ((en[i].fl & EF_CEM) && !en[i].boss) { en[i].cem = CEM_KILLED; world_grave_open(en[i].grave, 1); }
        cem_kills = CEM_GRAVES; cem_st = CS_PAUSE; best = -1;
    }
#endif
    if (dc > 52.0f && !perto && cem_st > CS_CALM && cem_st < CS_DONE) {        /* fugiu (ou caiu e acordou na vila) */
        for (i = 0; i < n_en; i++) {
            Enemy *e = &en[i];
            if (!(e->fl & EF_CEM) || !e->alive) continue;
            e->alive = 0; e->dead_t = 999.0f; e->aggro = 0; e->rise = e->leap = e->slam = 0.0f; e->cem = CEM_BURIED;
            e->x = e->homex; e->z = e->homez;
            if (!e->boss) world_grave_open(e->grave, 0);
            if (lock_t == i) lock_t = -1;
        }
        cem_st = cem_kills >= CEM_GRAVES ? CS_PAUSE : CS_CALM;
        cem_t = 1.5f; cem_lid_t = 0.0f;
        world_boss_lid(0.0f);
    }
    if (dc > 90.0f && (cem_kills > 0 || cem_st == CS_DONE)) {         /* longe por 4 minutos: as covas se enchem de novo */
        cem_away += dt;
        if (cem_away > 240.0f) cemetery_reset();
    } else cem_away = 0.0f;
    if (dc < 40.0f && fxr() < dt * 2.6f) {                            /* nevoa rasteira */
        V3 p = world_cem_point(rsym(CEM_HX), rsym(CEM_HZ));
        float nk = night_k();
        if (dist2d(p.x, p.z, pl.x, pl.z) > 4.5f) {
            Particle *q = fx(v3(p.x, p.y + 0.35f, p.z), v3(rsym(0.25f), 0.02f, rsym(0.25f)), 7.0f, 1.3f, 0.22f, 0.0f,
                             colmix(col(150, 158, 162), col(120, 138, 160), nk), colmix(col(160, 166, 168), col(110, 126, 150), nk), FX_SMOKE, 0, 22 + (int)(12.0f * nk));
            q->kind = 1;
        }
    }
    if (state != ST_PLAY) return;
    if (cem_t > 0.0f) cem_t -= dt;
    switch (cem_st) {
    case CS_CALM: case CS_WAVES:
        if (best >= 0 && up < max_up && cem_t <= 0.0f && world_in_cemetery(pl.x, pl.z, 1.5f) && (cem_st == CS_WAVES || bd < 9.0f)) {
            if (cem_st == CS_CALM) { cem_st = CS_WAVES; notice_show("OS MORTOS SAEM DAS COVAS"); }
            rise_start(&en[best], 1.15f + ernd() * 0.25f);
            cem_t = up ? 1.6f + ernd() * 1.4f : 0.7f;
        }
        if (cem_st == CS_WAVES && best < 0 && up == 0 && !outros) { cem_st = CS_PAUSE; cem_t = 2.0f; }
        break;
    case CS_PAUSE:
        if (boss_dead) { cem_st = CS_DONE; break; }
        if (cem_t <= 0.0f && dc < 24.0f) {
            V3 p;
            float a;
            cem_st = CS_TREMOR; cem_lid_t = 0.0f;
            world_boss_tomb(&p, &a);
            notice_show("O TÚMULO DO SENHOR DRAUGR SE ABRE");
            sfx_at(SFX_PEDRA, p.x, p.y, p.z, 100);
        }
        break;
    case CS_TREMOR: {
        float a = cem_lid_t;
        cem_lid_t += dt / 2.3f;
        world_boss_lid(cem_lid_t < 1.0f ? cem_lid_t : 1.0f);
        if (cem_lid_t < 0.85f) {
            if (shake_t < 0.07f) shake_t = 0.07f;
            if (fxr() < dt * 26.0f) { V3 p = world_cem_point(rsym(1.2f) - 1.6f * a, -8.6f + rsym(1.8f)); fx_earth(v3(p.x, p.y + 0.25f, p.z), 2, 0.5f, 0.3f); }
        }
        if (a < 0.8f && cem_lid_t >= 0.8f) { V3 p = world_cem_point(-2.3f, -8.6f); fx_earth(p, 24, 0.9f, 1.0f); if (dc < 20.0f) shake_t = 0.3f; }
        if (cem_lid_t >= 1.0f && boss >= 0) {
            Enemy *e = &en[boss];
            e->x = e->homex; e->z = e->homez;
            rise_start(e, 0.9f);
            e->yaw = CEM_YAW;
            cem_st = CS_BOSS;
        }
        break;
    }
    case CS_BOSS: if (boss_dead) cem_st = CS_DONE; break;
    default: break;
    }
}

static const SkinModel *enemy_model(const Enemy *e)
{
    static const SkinModel *const animal_model[6] = {
        &skin_fox, &skin_deer, &skin_stag, &skin_husky, &skin_cow, &skin_bull
    };
    if (is_animal(e->type)) return animal_model[e->type - EN_FOX];
    return e->type == EN_WOLF ? &skin_wolf :
           e->type == EN_BANDIT ? (e->look == 2 ? &skin_hero_f : &skin_hero_m) : &skin_draugr;
}

/* comeca um golpe de bandido, morto-vivo ou do chefe: o avanco do clipe estica ou encolhe para chegar no jogador */
static void enemy_attack_start(Enemy *e, int id, float d)
{
    const AtkData *a = &atk_data[id];
    float rx, rz, sc = e->boss ? 1.3f : 1.0f;
    e->atk = id + 1; e->atk_el = 0.0f; e->atk_done = 0;
    if (e->boss) { e->atk_spd = e->rage ? 0.98f : 0.84f; e->hold = 0.20f + ernd() * 0.18f; }
    else if (e->type == EN_DRAUGR) { e->atk_spd = 0.94f + 0.12f * night_k(); e->hold = 0.17f + ernd() * 0.15f; }
    else { e->atk_spd = 0.94f; e->hold = 0.13f + ernd() * 0.13f; }
    skin_play(&e->sa, a->clip, 1, e->atk_spd);
    skin_fade(&e->sa, 0.12f);
    skin_root(enemy_model(e), a->clip, 0.0f, (a->hit0 + a->hit1) * 0.5f, &rx, &rz);
    rz *= sc;
    e->atk_k = rz > 0.05f ? clampf((d - atk_play[id].reach * sc * 0.6f - 0.35f) / rz, 0.2f, e->boss ? 2.6f : 2.1f) : 1.0f;
    if (e->type == EN_BANDIT && srnd() < 0.5f) sfx_at(sfx_pick(e->look == 2 ? SFX_M_ATAQUE1 : SFX_H_ATAQUE1, 3), e->x, e->y + 1.5f, e->z, 70);
    else if (e->type == EN_DRAUGR && srnd() < 0.4f) sfx_at(SFX_ZUMBI_GEME, e->x, e->y + 1.5f, e->z, e->boss ? 90 : 65);
}

static void enemy_attack_step(Enemy *e, float dx, float dz, float d, float dmg, float cd, float edt, float dt)
{
    static const float armado[AT_COUNT] = { [AT_DG1] = 0.17f, [AT_DG2] = 0.12f, [AT_DG3] = 0.24f, [AT_CL1] = 0.31f, [AT_CL2] = 0.20f, [AT_CL3] = 0.41f };
    int id = e->atk - 1, w;
    const AtkData *a = &atk_data[id];
    const AtkPlay *g = &atk_play[id];
    float el0 = e->atk_el, el1, adt = edt * e->atk_spd, rx, rz, sc = e->boss ? 1.3f : 1.0f, ang;
    if (e->hold > 0.0f && el0 + adt >= armado[id]) {          /* braco armado: um instante de aviso antes de bater */
        if (el0 < armado[id] - adt * 0.5f) e->glint = 0.18f;
        e->hold -= dt;
        adt *= 0.12f;
    }
    e->atk_el = el1 = el0 + adt;
    if (el1 < a->hit0 - 0.05f) e->yaw = turn_to(e->yaw, atan2f(dx, dz), (e->type == EN_BANDIT ? 7.0f : 4.5f) * dt);
    skin_root(enemy_model(e), a->clip, el0, el1, &rx, &rz);
    root_move(&e->x, &e->z, e->yaw, rx * sc, rz * sc * e->atk_k, kinds[e->type].body);
    if ((el0 < a->swing && el1 >= a->swing) || (el0 < a->swing2 && el1 >= a->swing2))
        sfx_at(e->boss ? SFX_GOLPE3 : sfx_pick(SFX_GOLPE1, 3), e->x, e->y + 1.2f, e->z, e->type == EN_BANDIT ? 78 : 62);
    ang = fabsf(wrap_angle(atan2f(dx, dz) - e->yaw));
    for (w = 0; w < 2; w++) {
        float h0 = w ? a->hit2 : a->hit0, h1 = w ? a->hit3 : a->hit1;
        if (el1 < h0 || el0 >= h1 || (e->atk_done >> w & 1)) continue;
        if (d > g->reach * sc + 0.45f || (ang > g->cone && d > 0.9f) || state != ST_PLAY || fabsf(pl.y - e->y) > 1.8f) continue;
        if (player_hit(dmg * g->dmg, e->x, e->z, g->fl, e)) e->atk_done |= 1 << w;
        if (!e->atk) return;                                 /* foi aparado */
    }
    if (e->atk_next && el1 >= a->chain) {
        w = e->atk_next - 1; e->atk_next = 0;
        if (d < 3.4f * sc) { enemy_attack_start(e, w, d); e->hold *= 0.35f; return; }
    }
    if (el1 >= a->len) {
        e->atk = 0;
        e->atk_cd = cd * (0.65f + ernd() * 0.7f);
        if (e->type == EN_BANDIT && d < 2.4f && ernd() < 0.45f) {      /* bate e salta para longe */
            e->hop_t = 0.42f;
            skin_play(&e->sa, CLIP_HOP_B, 1, 1.0f);
            skin_fade(&e->sa, 0.08f);
        }
    }
}

/* corpo a corpo de bandidos, mortos-vivos e do chefe. So dois atacam por vez (livre); os outros esperam em volta */
static void enemy_fight(Enemy *e, int i, float d, float dx, float dz, float dmg, float cd, float spd, int livre, float edt, float dt)
{
    int hum = e->type == EN_BANDIT;
    float perto = hum ? 2.5f : e->boss ? 3.3f : 2.6f, anel;
    if (e->atk) { enemy_attack_step(e, dx, dz, d, dmg, cd, edt, dt); return; }
    e->yaw = turn_to(e->yaw, atan2f(dx, dz), 7.0f * dt);
    if (e->hop_t > 0.0f) {
        float rx, rz;
        skin_root(enemy_model(e), CLIP_HOP_B, e->sa.t, e->sa.t + edt, &rx, &rz);
        root_move(&e->x, &e->z, e->yaw, rx, rz, kinds[e->type].body);
        e->hop_t -= edt;
        return;
    }
    if (e->atk_cd <= 0.0f && livre) {
        float r = ernd();
        e->atk_next = 0;
        if (hum && d > 2.5f && d < 3.9f && e->look != 1) { if (r < dt * 2.5f) { enemy_attack_start(e, AT_DG3, d); return; } }
        else if (d < perto) {
            if (hum) {
                int um = e->look != 0;                       /* uma adaga so */
                if (um) { enemy_attack_start(e, r < 0.75f || e->look == 1 ? AT_DG1 : AT_DG3, d); }
                else { enemy_attack_start(e, r < 0.45f ? AT_DG1 : AT_DG2, d); if (r < 0.2f) e->atk_next = AT_DG2 + 1; }
            } else if (r < (e->boss ? 0.68f : 0.80f)) {
                enemy_attack_start(e, AT_CL1, d);
                if (r < (e->boss ? 0.45f : 0.36f)) e->atk_next = AT_CL2 + 1;
            } else enemy_attack_start(e, AT_CL3, d);
            return;
        }
    }
    anel = livre || e->boss ? perto * 0.88f : 3.0f + (float)(i % 3) * 0.45f;
    if (d > anel + (livre ? 0.0f : 0.5f)) {
        chase_step(e, dx, dz, d, spd * dt, dt);
        e->move = 1.0f;
    } else if (hum) {                                        /* rodeia de lado, medindo a distancia */
        float ux = dx / d, uz = dz / d, rad = d < anel - 0.5f ? -1.1f : 0.0f, v = 1.25f;
        e->orbit_t -= dt;
        if (e->orbit_t <= 0.0f || e->orbit == 0.0f) { e->orbit_t = 1.0f + ernd() * 1.8f; e->orbit = ernd() < 0.5f ? 1.0f : -1.0f; }
        move_body(&e->x, &e->z, (uz * e->orbit * v + ux * rad) * dt, (-ux * e->orbit * v + uz * rad) * dt, kinds[e->type].body);
        e->move = 0.3f;
    }
}

/* anda na direcao ang a v m/s: acelera e freia aos poucos, vira andando e contorna o que estiver na frente */
static void beast_go(Enemy *e, float ang, float v, float turn, float dt)
{
    float s, c, ox = e->x, oz = e->z, quer;
    e->vgo += clampf(v - e->vgo, -10.0f * dt, 8.0f * dt);
    if (e->desvio_t > 0.0f) { e->desvio_t -= dt; ang += e->desvio; }
    e->yaw = turn_to(e->yaw, ang, turn * dt);
    s = sinf(e->yaw); c = cosf(e->yaw); quer = e->vgo * dt;
    move_body(&e->x, &e->z, s * quer, c * quer, kinds[e->type].body);
    if (quer > 1e-4f) {
        float dx = e->x - ox, dz = e->z - oz, r = (dx * dx + dz * dz) / (quer * quer);
        if (r < 0.30f) e->preso += dt; else if (e->preso > 0.0f) e->preso -= dt;
        if (e->preso > 0.12f) {               /* bateu numa casa, arvore, pedra ou na agua: segue pelo lado para onde ja escorregava */
            float cr = dx * c - dz * s;
            e->preso = 0.0f;
            if (e->desvio_t > 0.0f) e->desvio = fabsf(e->desvio) > 2.3f ? (e->desvio > 0.0f ? -1.2f : 1.2f) : e->desvio * 1.45f;
            else e->desvio = (fabsf(cr) > quer * 0.04f ? cr : ernd() - 0.5f) > 0.0f ? 1.2f : -1.2f;
            e->desvio_t = 1.0f + ernd() * 0.5f;
            e->yaw = turn_to(e->yaw, ang + e->desvio, 0.5f);
        }
    }
    if (e->move < 0.4f) e->move = 0.4f;
}

/* bicho pacifico (e o touro calmo). Silvestre: percebe o heroi, ergue a cabeca e olha; se ele chega perto ou vem correndo, foge por
   alguns segundos, ate ficar longe de verdade (antes a fuga ligava e desligava a cada poucos quadros na mesma distancia, e as patas
   tremiam entre correr e andar). Gado e cachorro so dao passagem andando; galopam se apanharem */
static void animal_calm(Enemy *e, int i, float d, float spd, float aggro_r, float dt)
{
    int manso = e->type == EN_COW || e->type == EN_BULL || e->type == EN_HUSKY, perto;
    float raio = manso ? 1.0f + passada[e->type][2] : aggro_r, passeio = kinds[e->type].wander;
    float home_r = e->type == EN_HUSKY ? 7.0f : manso ? 10.0f : 16.0f;
    if (e->graze_t > 0.0f) e->graze_t -= dt;
    perto = state == ST_PLAY && d < raio;
    if (e->alert > 0.0f) { if (e->flee_t < 3.0f) e->flee_t = 3.0f; }
    else if (perto && manso) { if (e->flee_t < 0.9f) e->flee_t = 0.9f; }
    else if (perto && e->flee_t <= 0.0f) {
        e->watch_t += dt;
        if (d < raio * 0.62f || pl.spd > 3.6f || e->watch_t > 1.8f) e->flee_t = 2.8f + ernd() * 1.8f;
        else {
            e->graze_t = 0.0f; e->wander_t = 0.6f; e->wx = e->x; e->wz = e->z;
            e->vgo -= fminf(e->vgo, 6.0f * dt);
            e->yaw = turn_to(e->yaw, atan2f(pl.x - e->x, pl.z - e->z), 1.6f * dt);
            return;
        }
    } else if (!perto && e->watch_t > 0.0f) e->watch_t -= dt * 0.4f;
    if (e->flee_t > 0.0f) {
        float ang = atan2f(e->x - pl.x, e->z - pl.z), v = !manso || e->alert > 0.0f ? spd : pl.spd > 3.0f && d < raio * 0.9f ? passeio * 2.6f : passeio * 1.35f;
        float hx = e->homex - e->x, hz = e->homez - e->z;
        e->graze_t = 0.0f;
        e->flee_t -= dt;
        if (!manso && d < raio * 1.7f && e->flee_t < 1.0f) e->flee_t = 1.0f;
        if (!manso) ang += 0.30f * sinf(gtime * 1.6f + (float)i * 2.1f);         /* nao foge em linha reta */
        if (hx * hx + hz * hz > (manso ? 30.0f * 30.0f : 60.0f * 60.0f)) ang = atan2f(hx, hz);   /* longe demais: volta para casa */
        if (v > 2.0f && e->flee_t < 0.6f) v = passeio * 1.3f;                    /* passou o susto: diminui antes de parar */
        beast_go(e, ang, v, v > 2.0f ? 5.0f : 3.0f, dt);
        if (v > 2.0f) e->move = 1.0f;
        e->wander_t = 0.8f + ernd(); e->wx = e->x; e->wz = e->z;
        if (e->flee_t <= 0.0f && (e->fl & EF_AMBIENT)) { e->homex = e->x; e->homez = e->z; }     /* a casa dele passa a ser aqui */
        return;
    }
    e->wander_t -= dt;
    if (e->wander_t <= 0.0f) {
        e->wander_t = 3.0f + ernd() * 5.0f;
        if (ernd() < 0.55f) { e->graze_t = e->wander_t; e->wx = e->x; e->wz = e->z; }
        else {
            e->wx = e->homex + (ernd() - 0.5f) * 2.0f * home_r;
            e->wz = e->homez + (ernd() - 0.5f) * 2.0f * home_r;
        }
    }
    {
        float dx = e->wx - e->x, dz = e->wz - e->z, r = dx * dx + dz * dz;
        if (r > 0.6f * 0.6f && e->graze_t <= 0.0f) beast_go(e, atan2f(dx, dz), r < 1.4f * 1.4f ? passeio * 0.7f : passeio, 2.4f, dt);
        else { e->vgo -= fminf(e->vgo, 6.0f * dt); if (r <= 0.6f * 0.6f) { e->wx = e->x; e->wz = e->z; } }
    }
}

/* depois de tudo: a velocidade que o bicho teve mesmo (com empurroes e obstaculos) manda no clipe, e o corpo se deita na encosta, com as
   patas da frente e de tras no chao */
static void beast_motion(Enemy *e, float d, float dt)
{
    float dx = e->x - e->ox, dz = e->z - e->oz, v = dt > 1e-4f ? sqrtf(dx * dx + dz * dz) / dt : 0.0f, k = clampf(10.0f * dt, 0.0f, 1.0f);
    e->ox = e->x; e->oz = e->z;
    if (v > 16.0f) v = 0.0f;                   /* mudou de lugar (nasceu de novo) */
    e->vel += (v - e->vel) * k;
    if (d < 52.0f) {
        float L = passada[e->type][2], W = L * 0.5f, s = sinf(e->yaw), c = cosf(e->yaw), hf, hb, hl, hr, m = world_height(e->x, e->z);
        hf = world_height(e->x + s * L, e->z + c * L); hb = world_height(e->x - s * L, e->z - c * L);
        hl = world_height(e->x + c * W, e->z - s * W); hr = world_height(e->x - c * W, e->z + s * W);
        e->tilt += (atan2f(clampf(hf - hb, -1.4f * L, 1.4f * L), 2.0f * L) - e->tilt) * k;
        e->roll += (atan2f(clampf(hl - hr, -0.8f * W, 0.8f * W), 2.0f * W) - e->roll) * k;
        e->y = 0.5f * m + 0.25f * (hf + hb);
    }
}

/* lobos e touro: bote de longe, morde e se afasta rodeando antes de voltar */
static void beast_fight(Enemy *e, float d, float dx, float dz, float cd, float spd, float range, int livre, float dt)
{
    float len = kinds[e->type].atk_len, bote = e->type == EN_WOLF ? 3.3f : 3.1f, s = sinf(e->yaw), c = cosf(e->yaw);
    if (e->foe) bote = range * 0.85f;
    if (e->atk_anim > 0.0f) {
        float el = len - e->atk_anim;
        if (el < len * 0.32f) e->yaw = turn_to(e->yaw, atan2f(dx, dz), 9.0f * dt);
        else if (el < len * 0.62f && !e->foe) {              /* o salto */
            float ux = d > 0.9f + kinds[e->type].body * 0.6f ? e->atk_k : 0.0f;
            move_body(&e->x, &e->z, s * ux * dt, c * ux * dt, kinds[e->type].body);
        }
        if (e->atk_anim < dt * 1.5f && !e->foe) { e->orbit_t = e->type == EN_WOLF ? 0.9f + ernd() * 1.0f : 0.5f + ernd() * 0.5f; e->orbit = ernd() < 0.5f ? 1.0f : -1.0f; }
        return;
    }
    if (e->orbit_t > 0.0f && !e->foe && d < 7.0f) {          /* se afasta em curva */
        float R = e->type == EN_WOLF ? 4.2f : 3.6f, k = clampf((d - R) * 0.7f, -1.0f, 1.0f), ux = dx / d, uz = dz / d, vx, vz, vl, v = spd * (e->type == EN_WOLF ? 0.72f : 0.4f);
        vx = uz * e->orbit + ux * k; vz = -ux * e->orbit + uz * k;
        vl = sqrtf(vx * vx + vz * vz) + 1e-4f;
        e->orbit_t -= dt;
        e->yaw = turn_to(e->yaw, atan2f(vx, vz), 8.0f * dt);
        move_body(&e->x, &e->z, vx / vl * v * dt, vz / vl * v * dt, kinds[e->type].body);
        e->move = e->type == EN_WOLF ? 1.0f : 0.4f;
        return;
    }
    e->yaw = turn_to(e->yaw, atan2f(dx, dz), 7.0f * dt);
    if (d > bote) { chase_step(e, dx, dz, d, spd * dt, dt); e->move = 1.0f; }
    else if (e->atk_cd <= 0.0f && (livre || e->foe)) {
        e->atk_cd = cd + len;
        e->atk_anim = len;
        e->pending = 1;
        e->atk_k = clampf((d - 0.9f - kinds[e->type].body * 0.6f) / (len * 0.30f), 0.0f, 11.0f);
        sfx_at(SFX_LOBO_ATAQUE, e->x, e->y + 0.6f, e->z, 80);
    } else if (!e->foe) { e->orbit_t = 0.5f + ernd() * 0.6f; e->orbit = ernd() < 0.5f ? 1.0f : -1.0f; }
}

/* fade do corpo morto: nos ultimos 2 s ele escurece virando cinza (tinta que a VU1 e o EE ja aplicam;
   nao ha alfa por personagem no motor) e dissolve, para nao sumir de uma vez aos CORPSE_T */
#define CORPSE_FADE 2.0f
static float corpse_fade(const Enemy *e)
{
    float t;
    if (e->alive || e->dead_t <= CORPSE_T - CORPSE_FADE) return 0.0f;
    t = clampf((e->dead_t - (CORPSE_T - CORPSE_FADE)) / CORPSE_FADE, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);   /* suave nas pontas */
}

static void update_enemies(float dt)
{
    int i, j, atacando = 0;
#ifdef HOST_BUILD
    {
        extern int host_frame;
        if (getenv("WOLFAT") && host_frame == atoi(getenv("WOLFAT"))) {
            en[0].x = en[0].homex = guard_x + 5.0f; en[0].z = en[0].homez = guard_z + 3.0f;
            en[1].x = en[1].homex = guard_x + 7.0f; en[1].z = en[1].homez = guard_z + 2.0f;
        }
        if (getenv("WOLFAT") && host_frame % 30 == 0 && host_frame > atoi(getenv("WOLFAT")))
            printf("WOLF f%d 0:%d hp%.0f (%.1f,%.1f) foe%d  1:%d hp%.0f  guard_on %d g(%.1f,%.1f)\n", host_frame,
                   en[0].alive, en[0].hp, en[0].x, en[0].z, en[0].foe, en[1].alive, en[1].hp, guard_on, guard_x, guard_z);
    }
#endif
    for (i = 0; i < n_en; i++)                 /* quantos estao batendo no jogador agora */
        if (enemy_striking(&en[i])) atacando++;
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float dx, dz, d, spd, range, aggro_r, dmg, cd, edt = dt;
        int wolf = e->type == EN_WOLF, livre;

        if (!e->alive && e->dead_t < 0.6f && (e->vx != 0.0f || e->vz != 0.0f)) {      /* o corpo ainda escorrega com a pancada */
            body_slide(&e->x, &e->z, &e->vx, &e->vz, 0.4f, dt);
            e->y = world_height(e->x, e->z);
        }
        if (!e->alive && (e->fl & EF_AMBIENT)) { e->dead_t += dt; continue; }   /* volta pelo ambient_animals(), em outro lugar */
        if (!e->alive && (e->fl & EF_NIGHT)) { e->dead_t += dt; continue; }   /* volta pelo night_draugr() */
        if (!e->alive && (e->fl & EF_CEM)) { e->dead_t += dt; continue; }     /* cemetery_update() */
        if (!e->alive && (e->fl & EF_SLEEP)) {                                 /* cova da missao: levanta quando o jogador chega */
            if (dist2d(pl.x, pl.z, e->x, e->z) < 10.0f && state == ST_PLAY) { e->fl &= ~EF_SLEEP; rise_start(e, 1.2f); }
            continue;
        }
        if (!e->alive && (e->type == EN_BANDIT || (e->fl & EF_HOME))) {
            e->dead_t += dt;
            e->home_t -= dt;
            if (e->home_t <= 0.0f && !e->qtag && dist2d(pl.x, pl.z, e->homex, e->homez) > (is_animal(e->type) ? 45.0f : 80.0f)) {
                e->x = e->homex; e->z = e->homez; e->y = world_height(e->x, e->z);
                enemy_fresh(e);
                skin_play(&e->sa, CLIP_IDLE, 1, 1.0f);
            }
            continue;
        }
        if (e->rise > 0.0f) {      /* draugr saindo da terra: sem IA ate ficar de pe */
            rise_step(e, dt);
            continue;
        }
        if (e->leap > 0.0f) { leap_step(e, dt); continue; }
        if (!e->alive) {
            e->dead_t += dt;
            { float noite = night_k();
            if (!e->boss && !e->qtag && e->dead_t > CORPSE_T + (e->type == EN_DRAUGR ? 4.0f - 3.0f * noite : 4.0f)) {
                float x = 85.0f + rnd() * 854.0f, z = 85.0f + rnd() * 854.0f;   /* longe da cordilheira */
                if (dist2d(x, z, VILLAGE_X, VILLAGE_Z) > 35.0f && dist2d(x, z, pl.x, pl.z) > 60.0f && dist2d(x, z, CEM_X, CEM_Z) > 40.0f) {
                    e->x = x; e->z = z;
                    enemy_fresh(e);
                    skin_play(&e->sa, CLIP_IDLE, 1, 1.0f);
                }
            } }
            continue;
        }
        if (!e->aggro && dist2d(pl.x, pl.z, e->x, e->z) > 70.0f) continue;   /* longe: nem IA nem animacao */
        if (e->stop_t > 0.0f) { e->stop_t -= dt; edt = dt * 0.06f; }
        if (e->hurt > 0.0f) e->hurt -= dt;
        if (e->atk_cd > 0.0f) e->atk_cd -= edt;
        if (e->atk_anim > 0.0f) e->atk_anim -= edt;
        if (e->open_t > 0.0f) e->open_t -= dt;
        if (e->flinch_cd > 0.0f) e->flinch_cd -= dt;
        if (e->flinch_tm > 0.0f) e->flinch_tm -= dt;
        if (e->glint > 0.0f) e->glint -= dt;
        e->poise = e->poise > 12.0f * dt ? e->poise - 12.0f * dt : 0.0f;
        body_slide(&e->x, &e->z, &e->vx, &e->vz, kinds[e->type].body, dt);

        if (e->foe && !(wolf && guard_on)) e->foe = 0;
        if (wolf && guard_on && !e->foe && dist2d(guard_x, guard_z, e->x, e->z) < 6.0f &&
            dist2d(guard_x, guard_z, e->x, e->z) < dist2d(pl.x, pl.z, e->x, e->z)) e->foe = 1;
        if (e->foe) { dx = guard_x - e->x; dz = guard_z - e->z; }   /* briga com o guarda */
        else { dx = pl.x - e->x; dz = pl.z - e->z; }
        d = sqrtf(dx * dx + dz * dz);
        {
            const EnemyKind *k = &kinds[e->type];
            spd = k->spd; range = k->range; aggro_r = k->aggro; dmg = k->dmg; cd = k->cd;
            if (e->boss) {
                spd = e->rage ? 4.5f : 3.4f; range = 2.7f; aggro_r = 24.0f; dmg = boss_dmg(e); cd = e->rage ? 1.0f : 1.45f;
            }
            if (e->type == EN_BANDIT) {
                if (e->look == 1) { dmg *= 0.7f; aggro_r = 22.0f; }           /* arqueiro (de perto: adaga) */
                else { spd *= 1.15f; cd = 0.85f; dmg *= 0.75f; range = 1.8f; }  /* adagas: rapido e leve */
            }
            if (e->type == EN_DRAUGR && !e->boss) {   /* a noite os mortos ficam mais fortes, rapidos e atentos */
                float nk = night_k();
                dmg *= 1.0f + 0.5f * nk; spd *= 1.0f + 0.35f * nk; aggro_r *= 1.0f + 0.6f * nk;
            }
            dmg *= 1.0f + 0.3f * (float)(e->lvl - 1);
        }

        {   /* som: rosnado/gemido ao ver o jogador, e o morto-vivo geme de vez em quando */
            static float moan_t[MAX_EN];
            static int was_aggro[MAX_EN];
            int now = !is_passive(e->type) && ((state == ST_PLAY && d < aggro_r && !is_animal(e->type)) || e->aggro);
            if (now && !was_aggro[i])
                sfx_at(kinds[e->type].beast ? SFX_LOBO_ROSNA : e->type == EN_BANDIT ? (e->look == 2 ? SFX_M_FORTE : SFX_H_FORTE)
                       : SFX_ZUMBI_GEME, e->x, e->y + 0.6f, e->z, 85);
            was_aggro[i] = now;
            if (e->type == EN_DRAUGR) {
                moan_t[i] -= dt;
                if (moan_t[i] <= 0.0f) {
                    moan_t[i] = 5.0f + srnd() * 7.0f;
                    if (d < 22.0f) sfx_at(SFX_ZUMBI_GEME, e->x, e->y + 1.5f, e->z, now ? 70 : 45);
                }
            }
        }
        if (e->alert > 0.0f) e->alert -= dt;
        if (state == ST_PLAY && d < aggro_r && !is_animal(e->type)) e->aggro = 1;
        if (e->foe) e->aggro = 1;
        if (state != ST_PLAY && state != ST_DIALOG) e->aggro = 0;
        /* longe de casa ou do jogador desiste (atingido por flecha: persegue mais longe) */
        if (dist2d(e->x, e->z, e->homex, e->homez) > (e->alert > 0.0f ? 70.0f : 34.0f)) e->aggro = 0;
        if (d > (e->alert > 0.0f ? 60.0f : aggro_r * 2.2f)) e->aggro = 0;
        if (!e->aggro) { e->foe = 0; e->aim_t = 0.0f; }
        if (e->type == EN_BANDIT && e->look == 1) archer_bow(e, d, dt);
        if (e->shot_t > 0.0f) e->shot_t -= dt;

        e->move = 0.0f;
        livre = e->boss || atacando < 2;
        if (!e->aggro || state != ST_PLAY) e->atk = e->atk_next = 0;
        if (e->stun_t > 0.0f) {            /* levou: o corpo anda com o clipe */
            float rx, rz, sc = e->boss ? 1.3f : 1.0f;
            skin_root(enemy_model(e), e->stun_clip, e->sa.t, e->sa.t + edt * e->sa.speed, &rx, &rz);
            root_move(&e->x, &e->z, e->yaw, rx * sc, rz * sc, kinds[e->type].body);
            e->stun_t -= edt;
        } else if (e->boss && state == ST_PLAY && boss_special(e, d, dx, dz, range, dt)) {
            /* golpe pesado ou salto em andamento */
        } else if (e->aggro && state == ST_PLAY && e->type == EN_BANDIT && e->look == 1 && !e->foe && d > 4.5f && !e->atk && e->hop_t <= 0.0f) {
            /* arqueiro: guarda distancia (9 a 20 m), para e atira; perto demais saca a adaga (abaixo) */
            e->yaw = turn_to(e->yaw, atan2f(dx, dz), 7.0f * dt);
            if (e->bow_k <= 0.0f && e->bow_t <= 0.0f) {       /* viu o jogador: tira o arco das costas */
                e->bow_t = bw_saca[0] / BOW_SPD;
                skin_play(&e->sa, CLIP_BW_DRAW, 1, BOW_SPD);
            }
            if (e->bow_t > 0.0f) {
                e->bow_t -= dt;
                if (e->atk_cd < 0.4f) e->atk_cd = 0.4f;
            } else if (e->aim_t > 0.0f) {
                e->aim_t -= dt;
                if (e->aim_t <= 0.0f) {
                    e->aim_t = 0.0f; e->shot_t = 0.8f; e->atk_cd = 1.8f + ernd() * 1.4f;
                    enemy_shoot(e);
                    skin_play(&e->sa, CLIP_BOW_SHOT, 1, 1.0f);
                }
            } else if (e->shot_t <= 0.0f) {
                if (d > 20.0f) {
                    chase_step(e, dx, dz, d, spd * dt, dt);
                    e->move = 1.0f;
                } else if (d < 9.0f) {
                    move_body(&e->x, &e->z, -dx / d * 2.4f * dt, -dz / d * 2.4f * dt, kinds[e->type].body);
                    e->move = 0.4f;
                } else if (e->atk_cd <= 0.0f) e->aim_t = 0.95f;
            }
        } else if (e->aggro && state == ST_PLAY) {
            e->aim_t = 0.0f;
            if (d < 0.01f) d = 0.01f;
            j = e->atk != 0 || e->atk_anim > 0.0f;
            if (kinds[e->type].beast) beast_fight(e, d, dx, dz, cd, spd, range, livre, dt);
            else enemy_fight(e, i, d, dx, dz, dmg, cd, spd, livre, edt, dt);
            if (!j && enemy_striking(e)) atacando++;
        } else if (is_animal(e->type)) {
            animal_calm(e, i, d, spd, aggro_r, dt);
        } else {
            /* vagar perto de casa */
            e->wander_t -= dt;
            if (e->wander_t <= 0.0f) {
                int novo = e->type >= EN_BANDIT;
                e->wander_t = 2.0f + (novo ? ernd() : rnd()) * 4.0f;
                e->wx = e->homex + ((novo ? ernd() : rnd()) - 0.5f) * 10.0f;
                e->wz = e->homez + ((novo ? ernd() : rnd()) - 0.5f) * 10.0f;
                if (e->type == EN_DRAUGR) { e->wx = e->homex; e->wz = e->homez; }
                if (e->boss) { V3 p = world_cem_point(0.0f, -4.6f); e->wx = p.x; e->wz = p.z; }      /* na frente do tumulo */
            }
            dx = e->wx - e->x; dz = e->wz - e->z;
            d = sqrtf(dx * dx + dz * dz);
            if (d > 0.6f) {
                float s = kinds[e->type].wander;
                e->yaw = turn_to(e->yaw, atan2f(dx, dz), 3.0f * dt);
                move_body(&e->x, &e->z, sinf(e->yaw) * s * dt, cosf(e->yaw) * s * dt, 0.5f);
                e->move = 0.4f;
            }
        }
        e->anim += e->move * dt * (kinds[e->type].beast ? 12.0f : 6.0f);

        /* mordida (bichos): acerta no meio da animacao, se o jogador ainda estiver na frente e perto */
        if (e->pending && e->atk_anim < kinds[e->type].hit_at) {
            e->pending = 0;
            if (e->foe) { if (dist2d(guard_x, guard_z, e->x, e->z) < range * 1.35f) guard_bite = 0.4f; }
            else if (e->stun_t <= 0.0f && dist2d(pl.x, pl.z, e->x, e->z) < range * 1.2f && state == ST_PLAY &&
                     fabsf(wrap_angle(atan2f(pl.x - e->x, pl.z - e->z) - e->yaw)) < 0.95f)
                player_hit(dmg, e->x, e->z, 0, e);
        }

        /* separacao entre inimigos e do jogador */
        for (j = 0; j < n_en; j++) {
            float sx, sz, sd;
            if (j == i || !en[j].alive) continue;
            sx = e->x - en[j].x; sz = e->z - en[j].z;
            if (sx > 1.0f || sx < -1.0f || sz > 1.0f || sz < -1.0f) continue;   /* longe: sem raiz */
            sd = sqrtf(sx * sx + sz * sz);
            if (sd < 1.0f && sd > 0.001f) { e->x += sx / sd * (1.0f - sd) * 0.5f; e->z += sz / sd * (1.0f - sd) * 0.5f; }
        }
        {
            float sx = e->x - pl.x, sz = e->z - pl.z, sd = sqrtf(sx * sx + sz * sz);
            float minr = e->boss ? 1.3f : 0.95f;
            if (e->type == EN_COW || e->type == EN_BULL) {      /* boi e pesado: quem sai do lugar e o heroi, em volta do corpo comprido */
                float bs = sinf(e->yaw), bc = cosf(e->yaw), k = clampf(-(sx * bs + sz * bc), -0.75f, 0.75f), qx = -sx - bs * k, qz = -sz - bc * k, q = sqrtf(qx * qx + qz * qz);
                if (q < 0.78f && q > 0.001f && state == ST_PLAY) move_body(&pl.x, &pl.z, qx / q * (0.78f - q), qz / q * (0.78f - q), 0.35f);
            } else
            /* rolando, o heroi passa por entre eles; quem esta no chao nao empurra ninguem */
            if (sd < minr && sd > 0.001f && pl.dodge_t <= 0.0f && !(pl.stun_t > 0.0f && pl.stun_clip == CLIP_DOWN)) {
                e->x += sx / sd * (minr - sd); e->z += sz / sd * (minr - sd);
            }
        }
        if (kinds[e->type].beast) beast_motion(e, d, dt);
        else e->y = world_height(e->x, e->z);
    }
}

/* a noite os mortos se levantam: draugr extras saem da terra perto do jogador (fora das vilas);
   ao amanhecer os que sobraram queimam e voltam para a terra */
static void night_draugr(float dt)
{
    static float spawn_t = 1.5f;
    static int was_night;
    float nk = night_k();
    int i, alive = 0, want = nk > 0.55f ? (int)(nk * (float)NIGHT_DRAUGR + 0.5f) : 0;
    world_set_campfires(nk > 0.25f);
    if (nk > 0.6f && !was_night) { notice_show("OS MORTOS SE LEVANTAM"); was_night = 1; }
    if (nk < 0.3f) was_night = 0;
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        if (!(e->fl & EF_NIGHT) || !e->alive) continue;
        if (nk < 0.12f || dist2d(pl.x, pl.z, e->x, e->z) > 110.0f) {   /* dia (ou muito longe): volta para a terra */
            if (dist2d(pl.x, pl.z, e->x, e->z) < 45.0f) {
                fx_burst(v3(e->x, e->y + 1.0f, e->z));
                fx_smoke(v3(e->x, e->y + 1.2f, e->z), 1.2f, 90);
            }
            e->alive = 0; e->dead_t = 999.0f; e->aggro = 0; e->rise = 0.0f;   /* amanheceu: some na fumaca, nao e corpo morto */
            skin_play(&e->sa, CLIP_DEATH, 1, 1.4f);
            if (lock_t == i) lock_t = -1;
            continue;
        }
        alive++;
    }
    if (state != ST_PLAY) return;
    spawn_t -= dt;
    if (alive >= want || spawn_t > 0.0f) return;
    if (dist2d(pl.x, pl.z, CEM_X, CEM_Z) < 32.0f) return;      /* no cemiterio so saem os de la */
    spawn_t = 0.25f;                    /* lugar ruim: tenta de novo logo */
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float a, r, x, z, h;
        int v, ok = 1;
        if (!(e->fl & EF_NIGHT) || e->alive || e->dead_t < CORPSE_T) continue;
        /* mais da metade das vezes na frente da camera, para o jogador ver o morto saindo da terra */
        a = ernd() < 0.6f ? cam_yaw + (ernd() - 0.5f) * 2.4f : ernd() * 6.2831853f;
        r = 22.0f + ernd() * 14.0f;
        x = pl.x + sinf(a) * r; z = pl.z + cosf(a) * r;
        if (x < 85.0f || z < 85.0f || x > W_SIZE - 85.0f || z > W_SIZE - 85.0f) ok = 0;
        if (dist2d(x, z, CEM_X, CEM_Z) < 34.0f) ok = 0;                 /* o cemiterio tem os seus */
        { float cx = x, cz = z; if (ok && world_collide(&cx, &cz, 0.6f)) ok = 0; }
        for (v = 0; v < 4 && ok; v++) {
            float vx, vz;
            world_place_pos(v, &vx, &vz);
            if (dist2d(x, z, vx, vz) < (v == 0 ? 70.0f : 50.0f)) ok = 0;
        }
        h = world_height(x, z);
        if (!ok || h < W_WATER + 0.5f || h > 60.0f || world_normal(x, z).y < 0.8f || dist2d(x, z, CAST_X, CAST_Z) < 34.0f) return;   /* tenta de novo logo */
        e->x = e->homex = e->wx = x; e->z = e->homez = e->wz = z;
        e->lvl = region_level(x, z);
        e->maxhp = e->hp = kinds[EN_DRAUGR].hp * (1.0f + 0.4f * (float)(e->lvl - 1));
        rise_start(e, 1.25f);
        sfx_at(SFX_ZUMBI_GEME, x, h + 0.5f, z, 80);
        spawn_t = 6.0f + ernd() * 5.0f;
        return;
    }
}

/* Animais ambientes: a mata do mundo inteiro tem bicho, mas so perto do heroi.
   12 vagas reutilizaveis, no maximo 10 vivos num anel de 60 a 130 m (na frente
   da camera, so de 94 m em diante, onde os bichos ja nao sao desenhados): nascem
   conforme ele anda, somem a mais de 150 m e a reposicao e continua.
   Especie pelo ambiente: cerva/cervo na mata fechada, raposa na borda.
   Nenhum a menos de 90 m de vila (perto de vila so husky e bois fixos) e a
   densidade cai perto das vilas. Nada do mapa inteiro e simulado: longe de
   70 m nem IA nem animacao rodam (update_enemies/animate), e as malhas das
   especies entram e saem da VU1 pelo beasts_stream de sempre. */
#define AMB_MAX_ALIVE 10
static float amb_t;
static int amb_target;
#ifdef HOST_BUILD
static double amb_cost_ms, amb_worst_ms;
static int amb_calls;
#endif

static int amb_try_spawn(void)
{
    Enemy *slot = 0;
    int i, k, nfox = 0, ndeer = 0, nstag = 0;
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        if (!(e->fl & EF_AMBIENT)) continue;
        if (e->alive) {
            if (e->type == EN_FOX) nfox++;
            else if (e->type == EN_DEER) ndeer++;
            else if (e->type == EN_STAG) nstag++;
        } else if (e->dead_t > CORPSE_T && !slot) slot = e;   /* corpo cacado ainda no chao nao e reutilizado */
    }
    if (!slot) return 0;
    for (k = 0; k < 28; k++) {
        float a = ernd() < 0.65f ? cam_yaw + (ernd() - 0.5f) * 2.6f : ernd() * 6.2831853f;
        float r = fabsf(wrap_angle(a - cam_yaw)) < 0.95f ? 94.0f + 36.0f * ernd() : 60.0f + 68.0f * sqrtf(ernd());       /* na frente da camera, so alem de onde os bichos aparecem */
        float x = pl.x + sinf(a) * r, z = pl.z + cosf(a) * r;
        float f, h, roll;
        int type, ok = 1;
        if (x < WORLD_MIN + 80.0f || z < WORLD_MIN + 80.0f || x > WORLD_MAX - 80.0f || z > WORLD_MAX - 80.0f) continue;
        if (world_village_dist(x, z) < 90.0f) continue;
        if (dist2d(x, z, CEM_X, CEM_Z) < 45.0f) continue;
        f = world_forest_density(x, z);
        if (f < 0.34f) continue;                       /* campo aberto nao tem bicho */
        h = world_height(x, z);
        if (h < W_WATER + 0.6f || h > 60.0f || world_normal(x, z).y < 0.78f) continue;
        if (dist2d(x, z, CAST_X, CAST_Z) < 45.0f) continue;
        if (road_dist(x, z) < 4.0f) continue;
        { float cx = x, cz = z; if (world_collide(&cx, &cz, 0.6f)) continue; }
        for (i = 0; i < n_en && ok; i++) {
            float dx = x - en[i].x, dz = z - en[i].z, d2 = dx * dx + dz * dz;
            if (en[i].alive && d2 < ((en[i].fl & EF_AMBIENT) ? 49.0f : 16.0f)) ok = 0;
            else if (!en[i].alive && en[i].dead_t <= CORPSE_T && d2 < 16.0f) ok = 0;
        }
        if (!ok) continue;
        roll = ernd();
        if (f >= 0.58f) type = roll < 0.62f ? EN_DEER : EN_STAG;          /* mata fechada */
        else if (f >= 0.48f) type = roll < 0.50f ? EN_DEER : roll < 0.75f ? EN_STAG : EN_FOX;
        else type = roll < 0.85f ? EN_FOX : EN_DEER;                      /* borda da mata */
        if (type == EN_FOX && nfox >= 3) { if (f < 0.48f) continue; type = EN_DEER; }
        if (type == EN_STAG && nstag >= 3) type = EN_DEER;
        slot->type = type;
        slot->boss = 0; slot->qtag = 0; slot->look = 0; slot->cem = 0; slot->grave = 0;
        slot->x = slot->homex = slot->wx = x;
        slot->z = slot->homez = slot->wz = z;
        slot->y = h;
        slot->yaw = ernd() * 6.2831853f;
        slot->lvl = 1;
        slot->maxhp = kinds[type].hp;
        slot->wander_t = ernd() * 3.0f;
        slot->graze_t = ernd() < 0.5f ? 2.0f + ernd() * 3.0f : 0.0f;
        enemy_fresh(slot);
        skin_init(&slot->sa, CLIP_IDLE);
        slot->sa.t = ernd() * 2.0f;
#ifdef HOST_BUILD
        amb_spawned++;
#endif
        return 1;
    }
    return 0;
}

static void ambient_animals(float dt)
{
    int i, alive = 0;
#ifdef HOST_BUILD
    double t0 = (double)clock() / CLOCKS_PER_SEC;
    {   /* teste de reposicao: AMBIENTKILL=<quadro> abate todos os ambientes vivos de uma vez */
        extern int host_frame;
        if (getenv("AMBIENTKILL") && host_frame == atoi(getenv("AMBIENTKILL")))
            for (i = 0; i < n_en; i++)
                if ((en[i].fl & EF_AMBIENT) && en[i].alive) enemy_damage(&en[i], 9999.0f, 0.0f, 0.0f);
    }
#endif
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float d;
        if (!(e->fl & EF_AMBIENT) || !e->alive) continue;
        d = dist2d(pl.x, pl.z, e->x, e->z);
        if (d > 150.0f || (d > 55.0f && world_village_dist(e->x, e->z) < 55.0f)) {
            /* ficou para tras (alem da neblina) ou fugiu para perto de vila: a vaga volta para o anel */
            e->alive = 0; e->dead_t = 999.0f; e->aggro = 0; e->alert = 0.0f; e->move = 0.0f;
            if (lock_t == i) lock_t = -1;
#ifdef HOST_BUILD
            amb_despawned++;
#endif
            continue;
        }
        alive++;
        /* calmo e longe: a "casa" acompanha o bicho, para ele nao tentar voltar
           ao ponto de nascimento atravessando o caminho do heroi */
        if (e->alert <= 0.0f && d > 35.0f && world_village_dist(e->x, e->z) >= 75.0f) {
            e->homex = e->x; e->homez = e->z;
        }
    }
    amb_t -= dt;
    if (amb_t <= 0.0f) {
        float avg = world_forest_density(pl.x, pl.z), vf;
        int k, spawned = 0;
        amb_t = 0.35f;
        for (k = 0; k < 8; k++) {
            float a = (float)k * 0.7853982f;
            avg += world_forest_density(pl.x + sinf(a) * 80.0f, pl.z + cosf(a) * 80.0f);
        }
        avg /= 9.0f;
        vf = smooth(55.0f, 130.0f, world_village_dist(pl.x, pl.z));
        amb_target = (int)((6.0f + 4.0f * smooth(0.38f, 0.66f, avg)) * vf + 0.5f);   /* 6 na borda/campo com mata no anel, 10 na mata fechada */
        if (amb_target > AMB_MAX_ALIVE) amb_target = AMB_MAX_ALIVE;
        while (alive < amb_target && spawned < 2 && amb_try_spawn()) { alive++; spawned++; }
    }
#ifdef HOST_BUILD
    {
        double ms = ((double)clock() / CLOCKS_PER_SEC - t0) * 1000.0;
        static float stat_t;
        amb_cost_ms += ms; amb_calls++;
        if (ms > amb_worst_ms) amb_worst_ms = ms;
        stat_t -= dt;
        if (getenv("AMBIENTSTAT") && stat_t <= 0.0f) {
            int nf = 0, nd = 0, ns = 0;
            float mind = 1e9f, maxd = 0.0f, minvil = 1e9f;
            stat_t = 5.0f;
            for (i = 0; i < n_en; i++) {
                Enemy *e = &en[i];
                float d, dv;
                if (!(e->fl & EF_AMBIENT) || !e->alive) continue;
                if (e->type == EN_FOX) nf++; else if (e->type == EN_DEER) nd++; else if (e->type == EN_STAG) ns++;
                d = dist2d(pl.x, pl.z, e->x, e->z); dv = world_village_dist(e->x, e->z);
                if (d < mind) mind = d;
                if (d > maxd) maxd = d;
                if (dv < minvil) minvil = dv;
            }
            printf("AMBIENT pos=(%.0f,%.0f) vivos=%d (raposa %d cerva %d cervo %d) alvo=%d nascidos=%d sumidos=%d cacados=%d "
                   "dist %.0f..%.0f vila_min %.0f custo %.4f ms/q pior %.3f ms\n",
                   pl.x, pl.z, alive, nf, nd, ns, amb_target, amb_spawned, amb_despawned, amb_killed,
                   alive ? mind : 0.0f, maxd, alive ? minvil : 0.0f,
                   amb_calls ? amb_cost_ms / amb_calls : 0.0, amb_worst_ms);
        }
    }
#endif
}

static void update_projectiles(float dt)
{
    int i, k;
    update_arrows(dt);
    for (i = 0; i < MAX_FB; i++) {
        Fireball *f = &fb[i];
        if (!f->active) continue;
        f->p = v3add(f->p, v3scale(f->v, dt));
        f->life -= dt;
        fx_flame(f->p, 0.7f);
        if (fxr() < 0.3f) fx_sparks(f->p, 1, col(255, 200, 110));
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
            fx_burst(f->p);
        }
    }
    {
        /* fogueiras e chamines perto do jogador soltam faiscas e fumaca (as chamas: draw_flames) */
        static float acc_f[8], acc_s[8], acc_c[16];
        V3 fp[8], cp[16];
        int fk[8], nf = world_fires(pl.x, pl.z, 55.0f, fp, fk, 8), nc = world_chimneys(pl.x, pl.z, 70.0f, cp, 16);
        for (k = 0; k < nf; k++) {
            float s = fk[k] ? 1.0f : 0.5f;
            acc_f[k] += dt * (fk[k] ? 5.5f : 1.5f);
            acc_s[k] += dt * (fk[k] ? 2.0f : 1.2f);
            while (acc_f[k] >= 1.0f) {                    /* fagulhas: sobem dancando e apagam */
                Particle *q;
                acc_f[k] -= 1.0f;
                q = fx(v3(fp[k].x + rsym(0.16f * s), fp[k].y + (0.15f + fxr() * 0.45f) * s, fp[k].z + rsym(0.16f * s)), v3(rsym(0.35f), 0.7f + fxr() * 0.9f, rsym(0.35f)),
                       0.9f + fxr() * 1.1f, 0.013f + fxr() * 0.014f, -0.006f, -0.35f, col(255, 190, 90), col(255, 70, 16), FX_GLOW, 1, 128);
                q->kind = 2;
            }
            while (acc_s[k] >= 1.0f) { acc_s[k] -= 1.0f; fx_smoke(v3(fp[k].x, fp[k].y + 0.95f * s, fp[k].z), s, fk[k] ? 46 : 60); }
        }
        for (k = 0; k < nc; k++) {
            acc_c[k] += dt * 1.1f;
            while (acc_c[k] >= 1.0f) { acc_c[k] -= 1.0f; fx_smoke(cp[k], 1.3f, 58); }
        }
    }
    for (i = 0; i < MAX_PT; i++) {
        Particle *p = &pt[i];
        if (p->life <= 0.0f) continue;
        p->life -= dt;
        p->v.y -= p->grav * dt;
        if (p->drag > 0.0f) p->v = v3scale(p->v, 1.0f / (1.0f + p->drag * dt));
        if (p->kind == 2) { p->v.x += rsym(5.0f) * dt; p->v.z += rsym(5.0f) * dt; }
        p->p = v3add(p->p, v3scale(p->v, dt));
        p->size += p->grow * dt;
        if (p->size < 0.01f) p->life = 0.0f;
        if (p->cell == FX_BLOOD && p->p.y < world_height(p->p.x, p->p.z) + 0.02f) {
            /* sangue que chega ao chao para e some aos poucos */
            p->p.y = world_height(p->p.x, p->p.z) + 0.02f;
            p->v = v3(0, 0, 0); p->grav = 0.0f; p->grow = 0.0f;
            if (p->life > 0.6f) p->life = 0.6f;
        }
    }
}

/* cabelo e barba proprios de uma aparencia */
static void variant_cabeca(int var, int sexo, int estilo, int barba, int gorro)
{
    int c = cabelo_visto(sexo, estilo, gorro);
    if (c >= 0) skin_variant_part(var, HP_HAIR, &cabelo_malha[sexo][c][0], &cabelo_malha[sexo][c][1]);
    if (!sexo && barba_malha[barba][0].ntris) skin_variant_part(var, HP_BEARD, &barba_malha[barba][0], &barba_malha[barba][1]);
}

/* rosto, marcas e fisico de cada pessoa do jogo: mistura de dois rostos prontos (rosto.h) */
typedef struct {
    unsigned char a, b, t;                     /* indices em rosto_pronto e quanto do segundo (0 a 10) */
    unsigned char marca[6];                    /* idade, sardas, maquiagem, cicatriz, pintura, tinta (LM_*) */
    signed char corpo[N_CORPO];                /* musculos, peso, altura: -5 a 5 */
} NpcCara;
#define N_NPC_RO 16                            /* Bjorn, 12 moradores e 3 bandidos */
static Rosto npc_ro[N_NPC_RO];
static int n_npc_ro;
/* poe na aparencia; devolve a parte das marcas quando houver alguma */
static unsigned npc_cara(SkinLook *l, int sexo, const NpcCara *c)
{
    const signed char *a = rosto_pronto[sexo][c->a].v, *b = rosto_pronto[sexo][c->b].v;
    RostoV v;
    int i;
    if (n_npc_ro >= N_NPC_RO) return 0;
    for (i = 0; i < N_ROSTO; i++) v.v[i] = (signed char)floorf(lerpf((float)a[i], (float)b[i], (float)c->t * 0.1f) + 0.5f);
    rosto_prepara(&npc_ro[n_npc_ro], sexo, &v);
    rosto_look(l, &npc_ro[n_npc_ro++]);
    for (i = 0; i < 6; i++) l->marca[i] = c->marca[i];
    return skin_tem_marca(l) ? 1u << HP_MARCAS : 0u;
}

/* Bjorn, o anciao: corpo do heroi, cabelo e barba brancos (aparencia propria, como os moradores) */
static const NpcCara cara_bjorn = { 7, 4, 3, { 2, 0, 0, 0, 0, 0 }, { -2, 1, 1 } };
static int npc_var = -1;
static const Col pal_bjorn[7];
static void variant_wear(int var, int female, int fit);
static void npc_init(void)
{
    SkinLook l;
    l.skin = skin_vals[4];
    look_cabeca(&l, 0, CB_LONGO, 5, BA_LONGA, 5, 0);
    l.armor = pal_bjorn;
    l.under = col(196, 186, 162);
    n_npc_ro = 0;
    npc_var = skin_variant(&skin_hero_m, &l, npc_cara(&l, 0, &cara_bjorn) | (1u << HP_HEAD) | (1u << HP_LIDS) | (1u << HP_LASHES) | (1u << HP_MOUTH));
    corpo_poe(&npc_sa, cara_bjorn.corpo);
    variant_cabeca(npc_var, 0, CB_LONGO, BA_LONGA, 0);
    variant_wear(npc_var, 0, OUTFIT_LINEN);
}

static int near_npc(void) { return dist2d(pl.x, pl.z, npc_x, npc_z) < 2.8f; }

static int near_chest(void)
{
    int i;
    for (i = 0; i < NCHEST; i++)
        if (!chests[i].opened && dist2d(pl.x, pl.z, chests[i].x, chests[i].z) < 2.4f) return i;
    return -1;
}

static void open_chest(int i)
{
    Chest *c = &chests[i];
    if (c->quest) {
        if (!boss_dead) { msg_push("Um poder sombrio sela este baú"); return; }
        c->opened = 1;
        has_amulet = 1;
        pl.gold += 100; pl.potions += 2; pl.mpots += 2; pl.spots += 1;
        msg_push("+100 ouro e poções (2 cura, 2 magia, 1 vigor)");
        give_item(IT_SWORD_STEEL);
        give_item(IT_SHIELD_IRON);
        notice_show("AMULETO DE VALDRUN OBTIDO");
        if (quest == 3) quest = 4;
    } else if (i == 1) {
        c->opened = 1;
        pl.gold += 60; pl.potions += 3; pl.spots += 2;
        msg_push("Baú escondido: +60 ouro, +3 de cura, +2 de vigor");
        give_item(IT_AXE);
        give_item(IT_CAPE_BLUE);
    }
    spawn_particles(v3(c->x, c->y + 0.8f, c->z), 10, col(255, 220, 90), 3.0f);
    pl.yaw = atan2f(c->x - pl.x, c->z - pl.z);
}

static int near_camp_chest(void)
{
    int i;
    for (i = 0; i < NCAMP_CHEST; i++)
        if (!camp_chests[i].opened && dist2d(pl.x, pl.z, camp_chests[i].x, camp_chests[i].z) < 2.4f) return i;
    return -1;
}

static void open_camp_chest(int i)
{
    Chest *c = &camp_chests[i];
    c->opened = 1;
    if (i == NCAMP_CHEST - 1) {
        pl.gold += 180; pl.potions += 3; pl.mpots += 2; pl.spots += 2; pl.arrows += 15;
        msg_push("Baú do castelo: +180 ouro, +15 flechas");
        msg_push("+3 de cura, +2 de magia, +2 de vigor");
        gain_xp(50);
    } else { pl.gold += 50 + 20 * i; pl.potions += 2; pl.spots += 1; }
    if (i < NCAMP_CHEST - 1) msg_push(i == 0 ? "Baú dos bandidos: +50 ouro, +2 de cura, +1 de vigor"
           : i == 1 ? "Baú dos bandidos: +70 ouro, +2 de cura, +1 de vigor"
                    : "Baú dos bandidos: +90 ouro, +2 de cura, +1 de vigor");
    gain_xp(30);
    spawn_particles(v3(c->x, c->y + 0.8f, c->z), 10, col(255, 220, 90), 3.0f);
    pl.yaw = atan2f(c->x - pl.x, c->z - pl.z);
}

/* ------------------------------------------------------------------ */
/* moradores da vila: rotinas, falas e lojas                           */
/* ------------------------------------------------------------------ */

enum { SHOP_NONE, SHOP_STORE, SHOP_SMITH, SHOP_TAVERN };
#define FACE_KEEP 99.0f
#define MAX_STOPS 8
#define MAX_VIL 12

typedef struct {
    float x, z, wait;    /* wait = 0: so passa pelo ponto */
    int clip;            /* animacao parado ali */
    float face;          /* direcao ao chegar (FACE_KEEP = a do caminho) */
    int meet;            /* espera o outro morador (indice) chegar no ponto de conversa dele */
} Stop;

typedef struct {
    const char *name, *role;
    int female, shop, hair, hcol, beard, iris;
    Col skin;
    const Col *pal;
    unsigned extra;
    int outfit;                  /* OUTFIT_* (outfit.h) */
    int nstops;
    Stop stops[MAX_STOPS];
    float x, z, yaw, wait_t, stuck_t, best_d, meet_t, busy_t;
    float greet_t, greet_cd;     /* aceno em andamento; espera ate acenar de novo */
    int cur, arrived, variant, talks, was_near, met;
    int guard, armed, variant_armed, target, atk_i, hit_pending;   /* guarda: lutando com um lobo */
    float hit_at;                 /* quanto falta de atk_t quando a espada dele acerta */
    float fight_t, atk_t, swap_t, calm_t, spark_t;
    float blink_t;               /* tempo ate a proxima piscada (negativo: piscando) */
    float talk_t, mouth_t, mouth_tg;   /* falando ainda por talk_t s; proxima silaba; abertura alvo */
    SkinAnim sa;
} Villager;

static Villager vil[MAX_VIL];
static int n_vil;
/* na ordem de villagers_init */
static const NpcCara vil_cara[MAX_VIL] = {
    { 6, 3, 4, { 1, 0, 0, 6, 0, 0 }, {  5,  2,  2 } },      /* Ulf, ferreiro: bruto, com uma queimadura */
    { 5, 4, 5, { 1, 0, 2, 0, 0, 0 }, { -1,  2,  0 } },      /* Ingrid, do armazem */
    { 4, 1, 2, { 0, 2, 2, 0, 0, 0 }, {  0,  4, -1 } },      /* Helga, taverneira: rosto redondo e sardas */
    { 5, 0, 3, { 1, 0, 0, 0, 0, 0 }, { -3, -3,  3 } },      /* Sven, pastor: alto e magro */
    { 3, 1, 4, { 0, 0, 3, 0, 0, 0 }, { -3, -2, -2 } },      /* Astrid */
    { 1, 4, 3, { 0, 0, 0, 1, 0, 0 }, {  4,  0,  3 } },      /* Torvald, guarda: cicatriz no olho */
    { 3, 1, 5, { 0, 1, 0, 0, 0, 0 }, {  4,  3,  1 } },      /* Erik, lenhador */
    { 2, 1, 2, { 0, 2, 0, 0, 2, 4 }, {  2, -2,  2 } },      /* Freya, cacadora: listras verdes */
    { 2, 0, 1, { 0, 2, 0, 0, 0, 0 }, { -2, -1, -2 } },      /* Leif, pastor novo */
    { 7, 5, 4, { 2, 0, 0, 0, 0, 0 }, { -2,  2, -3 } },      /* Sigrid, tecela velha */
    { 7, 6, 4, { 2, 0, 0, 5, 0, 0 }, {  0, -2,  2 } },      /* Ragnar, coveiro */
    { 8, 2, 4, { 0, 0, 1, 0, 5, 3 }, { -1, -1,  1 } },      /* Yrsa, curandeira: runas brancas */
};
static float vil_escala(const Villager *v) { return corpo_escala(v ? vil_cara[v - vil].corpo : cara_bjorn.corpo); }

/* alvo de uma missao de vila na bussola (lugar, inimigo mais perto ou quem deu a missao) */
static int sq_target(int q, float *x, float *z)
{
    int i, best = -1;
    float bd = 1e9f;
    if (sq_state[q] == 2) { *x = vil[sq_giver[q]].x; *z = vil[sq_giver[q]].z; return 1; }
    if (sq_state[q] != 1) return 0;
    world_quest_site(q, x, z);
    for (i = 0; i < n_en; i++)
        if (en[i].alive && en[i].qtag == q + 1) {
            float d = dist2d(pl.x, pl.z, en[i].x, en[i].z);
            if (d < bd) { bd = d; best = i; }
        }
    if (best >= 0 && bd < 40.0f) { *x = en[best].x; *z = en[best].z; }
    return 1;
}

static const char *sq_objective(int q)
{
    static char buf[64];
    if (sq_state[q] == 2) {
        sprintf(buf, "Volte a %s (%s)", vil[sq_giver[q]].name, sq_place[q]);
        return buf;
    }
    if (q == SQ_MACHADO) return "Procure o machado na mata";
    sprintf(buf, q == SQ_LOBOS ? "Cace a matilha (%d/%d)" : "Destrua os Draugr do túmulo (%d/%d)", sq_count[q], sq_need[q]);
    return buf;
}


/* boca: enquanto fala, a mandibula vai para uma abertura nova a cada silaba (umas mais abertas, outras
   quase fechadas, pausas entre palavras) e chega nela suavemente; calado, fecha */
static float npc_talk_t, npc_mouth_t, npc_mouth_tg;
static void mouth_step(float *talk_t, float *mouth_t, float *tg, float *jaw, int chatting, float dt)
{
    float k;
    if (*talk_t > 0.0f) *talk_t -= dt;
    if (*talk_t <= 0.0f && !chatting) *tg = 0.0f;
    else {
        *mouth_t -= dt;
        if (*mouth_t <= 0.0f) {
            if (*tg > 0.25f) {                       /* fecha entre as silabas */
                *tg = fxr() * 0.12f;
                *mouth_t = 0.045f + fxr() * 0.05f;
                if (fxr() < 0.14f) { *tg = 0.0f; *mouth_t += 0.16f + fxr() * 0.12f; }   /* fim de palavra */
            } else {
                *tg = 0.35f + fxr() * 0.65f;
                *mouth_t = 0.07f + fxr() * 0.09f;
            }
        }
    }
    k = dt * 24.0f;
    if (k > 1.0f) k = 1.0f;
    *jaw += (*tg - *jaw) * k;
}

static int npc_blinking(void)
{
#ifdef HOST_BUILD
    if (getenv("BLINK")) return 1;
#endif
    return fmodf(gtime + 1.1f, 3.9f) < 0.13f;
}

/* fala de dialogo: o tempo de boca mexendo vem do tamanho do texto */
static void talk_begin(const char *line)
{
    float t = line ? (float)strlen(line) * 0.05f : 1.0f;
    if (t < 1.0f) t = 1.0f;
    if (t > 5.0f) t = 5.0f;
    if (dlg_who >= 0) vil[dlg_who].talk_t = t;
    else npc_talk_t = t;
}
/* dlg_who: quem fala (-1 = Bjorn, senao o morador) */
static float vil_px(int i) { return vil[i].x; }
static float vil_pz(int i) { return vil[i].z; }

/* roupas dos moradores: as tres roupas de tecido e os dois vestidos, tingidos (botas, gorro, calca, couro, camisa, camisa de baixo, metal;
   128 = cor da textura, -1 = sem a peca) */
static const Col pal_bjorn[7] = { {104, 100, 98}, TINT0, {110, 118, 124}, {92, 88, 84}, {74, 36, 38}, TINT0, TINT0 };       /* vinho */
static const Col pal_ulf[7] = { {92, 94, 98}, TINT0, {104, 118, 140}, {92, 98, 102}, {98, 92, 86}, TINT0, {118, 118, 118} };   /* fuligem */
static const Col pal_ingrid[7] = { TINT0, TINT0, {150, 172, 186}, TINT0, {84, 108, 206}, TINT0, TINT0 };                     /* anil */
static const Col pal_sven[7] = { TINT0, {96, 92, 84}, TINT0, TINT0, {142, 158, 170}, TINT0, TINT0 };                         /* la crua */
static const Col pal_torvald[7] = { {104, 104, 108}, TINT0, {96, 116, 144}, {106, 102, 102}, TINT0, {90, 104, 172}, TINT0 };   /* cota de malha, mangas azul-aco */
static const Col pal_erik[7] = { TINT0, TINT0, TINT0, TINT0, {162, 94, 82}, TINT0, TINT0 };                                  /* ferrugem */
static const Col pal_leif[7] = { TINT0, {72, 92, 76}, {112, 112, 112}, TINT0, {172, 190, 196}, TINT0, TINT0 };               /* creme */
static const Col pal_ragnar[7] = { {96, 96, 100}, {62, 66, 78}, {90, 94, 104}, {100, 100, 104}, {74, 84, 104}, {100, 104, 112}, TINT0 };   /* carvao */
/* vestidos (botas, avental, saia, cinto, camisa, corpete, metal). Helga e Astrid usam o de camponesa e o azul nas cores deles */
static const Col pal_sigrid[7] = { TINT0, {116, 118, 124}, {108, 134, 208}, TINT0, {146, 136, 142}, {166, 146, 92}, TINT0 };                /* camponesa: saia azul-cinza, corpete pardo */
static const Col pal_yrsa[7] = { TINT0, TINT0, {120, 140, 84}, {92, 104, 100}, TINT0, {120, 140, 84}, TINT0 };                              /* azul tingido de salvia */
enum { ROUPA_AZUL = OUTFIT_COUNT + 1, ROUPA_CAMPONESA };

/* veste a aparencia com uma roupa de tecido (malhas leves: perto e longe) */
static void variant_wear(int var, int female, int fit)
{
    static const SkinMesh nada;
    const OutfitDef *o = roupa_def(female, fit);
#ifdef HOST_BUILD
    if (getenv("NPCMALHA")) { int n = atoi(getenv("NPCMALHA")); skin_variant_wear(var, HP_OF_P2, &o->mesh[n], &o->mesh[n], o->tex); return; }   /* comparar niveis */
#endif
    skin_variant_wear(var, HP_OF_P2, &o->mesh[FITM_NEAR], &o->mesh[FITM_FAR], o->tex);
    if (o->saia_vila) skin_variant_part(var, HP_SAIA, o->saia_vila, &nada);      /* de longe a saia vem na malha do corpo */
}

static Stop mk_stop(V3 p, float wait, int clip, float face)
{
    Stop s;
    s.x = p.x; s.z = p.z; s.wait = wait; s.clip = clip; s.face = face; s.meet = -1;
    return s;
}

static V3 wp(float x, float z) { return v3(x, 0, z); }

static Villager *add_vil(const char *name, const char *role, int female, int shop)
{
    Villager *v = &vil[n_vil++];
    memset(v, 0, sizeof(*v));
    v->name = name; v->role = role; v->female = female; v->shop = shop;
    v->skin = skin_vals[0];
    return v;
}

static void villagers_init(void)
{
    float ys = world_house_yaw(1), yh = world_house_yaw(2), y3 = world_house_yaw(3);
    Villager *v;
    int i;
    n_vil = 0;

    /* Ulf, o ferreiro: martela na bigorna, cuida da forja e arruma as armas */
    v = add_vil("ULF", "FERREIRO", 0, SHOP_SMITH);
    v->hair = CARECA; v->hcol = 3; v->beard = BA_TRANCADA; v->iris = 2; v->skin = skin_vals[1]; v->pal = pal_ulf;
    v->outfit = OUTFIT_LINEN;
    v->stops[0] = mk_stop(world_house_point(1, 6.8f, 2.15f), 9.0f, CLIP_FOLD, ys + PI_F);
    v->stops[1] = mk_stop(world_house_point(1, 5.3f, 2.05f), 4.0f, CLIP_RIDLE, ys + PI_F);
    v->stops[2] = mk_stop(world_house_point(1, 3.7f, 2.05f), 3.5f, CLIP_RIDLE, ys + PI_F);
    v->stops[3] = mk_stop(world_house_point(1, 6.8f, 2.15f), 7.0f, CLIP_FOLD, ys + PI_F);
    v->nstops = 1;

    /* Ingrid, a comerciante: atras da banca, confere as caixas e passa em casa */
    v = add_vil("INGRID", "ARMAZÉM", 1, SHOP_STORE);
    v->hair = CF_COROA; v->hcol = 1; v->pal = pal_ingrid; v->outfit = OUTFIT_HUNTER;
    v->stops[0] = mk_stop(world_house_point(2, 1.9f, 3.6f), 10.0f, CLIP_FOLD, yh);
    v->stops[1] = mk_stop(world_house_point(2, -0.6f, 3.6f), 3.5f, CLIP_RIDLE, yh + 2.2f);
    v->stops[2] = mk_stop(world_house_point(2, 1.9f, 3.6f), 8.0f, CLIP_FOLD, yh);
    v->nstops = 1;

    /* Helga, a taverneira: porta, mesas e barris */
    v = add_vil("HELGA", "TAVERNA", 1, SHOP_TAVERN);
    v->hair = CF_DUAS_TR; v->hcol = 2; v->iris = 1; v->skin = skin_vals[0]; v->pal = pal_natural; v->outfit = ROUPA_CAMPONESA;
    v->stops[0] = mk_stop(wp(TAVERN_X, TAVERN_Z - 4.2f), 7.0f, CLIP_RIDLE, PI_F);
    v->stops[1] = mk_stop(wp(TAVERN_X - 3.4f, TAVERN_Z - 4.0f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->stops[2] = mk_stop(wp(TAVERN_X - 5.2f, TAVERN_Z - 5.6f), 4.0f, CLIP_TALK, PI_F * 0.5f);
    v->stops[3] = mk_stop(wp(TAVERN_X - 4.4f, TAVERN_Z - 2.6f), 3.0f, CLIP_RIDLE, -PI_F * 0.5f);
    v->stops[4] = mk_stop(wp(TAVERN_X, TAVERN_Z - 4.2f), 5.0f, CLIP_RIDLE, PI_F);
    v->stops[5] = mk_stop(wp(TAVERN_X + 3.2f, TAVERN_Z - 4.2f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->stops[0].clip = CLIP_FOLD;
    v->nstops = 1;

    /* Sven, o pastor: cerca, conversa com Astrid no poco, caixotes */
    v = add_vil("SVEN", "PASTOR", 0, SHOP_NONE);
    v->hair = CB_LONGO; v->hcol = 0; v->beard = BA_CURTA; v->iris = 2; v->pal = pal_sven; v->outfit = OUTFIT_WOOL;
    v->stops[0] = mk_stop(wp(VILLAGE_X - 10.8f, VILLAGE_Z + 2.0f), 6.0f, CLIP_FOLD, -PI_F * 0.5f);
    v->stops[1] = mk_stop(wp(VILLAGE_X - 6.0f, VILLAGE_Z - 1.6f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->stops[2] = mk_stop(wp(VILLAGE_X + 1.9f, VILLAGE_Z - 3.4f), 8.0f, CLIP_TALK, -PI_F * 0.5f);
    v->stops[2].meet = 4;
    v->stops[3] = mk_stop(wp(VILLAGE_X - 2.4f, VILLAGE_Z - 9.0f), 4.0f, CLIP_FOLD, 1.2f);
    v->stops[4] = mk_stop(wp(VILLAGE_X - 0.7f, VILLAGE_Z - 6.8f), 0.0f, CLIP_RIDLE, FACE_KEEP);      /* contorna os caixotes */
    v->stops[5] = mk_stop(wp(VILLAGE_X - 6.0f, VILLAGE_Z - 1.6f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->nstops = 6;

    /* Astrid: vai a banca da Ingrid, conversa com Sven e volta para casa */
    v = add_vil("ASTRID", "MORADORA", 1, SHOP_NONE);
    v->hair = CF_LONGO; v->hcol = 5; v->iris = 3; v->skin = skin_vals[4]; v->pal = pal_natural; v->outfit = ROUPA_AZUL;
    v->stops[0] = mk_stop(world_house_point(3, 0.0f, 3.2f), 5.0f, CLIP_FOLD, y3);
    v->stops[1] = mk_stop(wp(VILLAGE_X + 0.5f, VILLAGE_Z - 3.4f), 8.0f, CLIP_TALK, PI_F * 0.5f);
    v->stops[1].meet = 3;
    v->stops[2] = mk_stop(world_house_point(2, 1.9f, 5.55f), 6.0f, CLIP_TALK, yh + PI_F);
    v->stops[3] = mk_stop(wp(VILLAGE_X + 4.0f, VILLAGE_Z + 3.4f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->nstops = 4;

    /* Torvald, o guarda: ronda a vila com a espada na bainha e o escudo nas costas */
    v = add_vil("TORVALD", "GUARDA", 0, SHOP_NONE);
    v->hair = CB_COQUE; v->hcol = 1; v->beard = BA_BIFURCADA; v->pal = pal_torvald;
    v->extra = (1u << HP_SHE_IRON) | (1u << HP_SCAB_IRON) | (1u << HP_SHB_WOOD);
    v->outfit = OUTFIT_MAIL;
    v->guard = 1;
    v->stops[0] = mk_stop(wp(VILLAGE_X, VILLAGE_Z - 13.5f), 5.0f, CLIP_FOLD, PI_F);
    v->stops[1] = mk_stop(wp(VILLAGE_X + 12.5f, VILLAGE_Z - 9.0f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->stops[2] = mk_stop(wp(VILLAGE_X + 15.0f, VILLAGE_Z + 2.0f), 4.0f, CLIP_FOLD, PI_F * 0.5f);
    v->stops[3] = mk_stop(wp(VILLAGE_X + 10.0f, VILLAGE_Z + 12.0f), 4.0f, CLIP_FOLD, 0.0f);
    v->stops[4] = mk_stop(wp(VILLAGE_X + 15.0f, VILLAGE_Z + 2.0f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->stops[5] = mk_stop(wp(VILLAGE_X + 12.5f, VILLAGE_Z - 9.0f), 0.0f, CLIP_RIDLE, FACE_KEEP);
    v->nstops = 6;

    {   /* vilas novas: dois moradores em cada, com rotina pela praca (poco, lenha, casas) */
        static const struct {
            const char *name, *role; int vila, female, hair, hcol, beard, skin, outfit;
            float st[3][4];      /* x, z (em relacao ao centro), espera (s), animacao (0 parado, 1 bracos cruzados, 2 conversa) */
            float look[3][2];    /* para onde olha ao chegar (em relacao ao centro) */
        } nv[6] = {
            { "ERIK", "LENHADOR", 1, 0, CB_PARATRAS, 0, BA_CHEIA, 1, OUTFIT_HUNTER,
              { { -2.0f, 3.6f, 8.0f, 1 }, { 1.8f, 4.6f, 6.0f, 0 }, { -3.6f, -1.2f, 0.0f, 0 } },
              { { -3.0f, 2.0f }, { 0, 0 }, { 0, 0 } } },
            { "FREYA", "CAÇADORA", 1, 1, CF_GUERREIRA, 2, 0, 0, OUTFIT_HUNTER,
              { { 2.6f, -2.4f, 7.0f, 1 }, { -1.8f, -2.8f, 5.0f, 2 }, { 3.6f, 1.0f, 0.0f, 0 } },
              { { 4.0f, -2.0f }, { 0, 0 }, { 0, 0 } } },
            { "LEIF", "PASTOR", 2, 0, CB_LONGO, 1, BA_BIGODE, 0, OUTFIT_WOOL,
              { { 3.4f, 0.8f, 7.0f, 1 }, { -2.4f, 3.0f, 5.0f, 0 }, { -3.2f, -2.6f, 0.0f, 0 } },
              { { 6.0f, 0.8f }, { 0, 0 }, { 0, 0 } } },
            { "SIGRID", "TECELÃ", 2, 1, CF_TRANCA_LADO, 4, 0, 1, ROUPA_CAMPONESA,
              { { -2.2f, -3.0f, 8.0f, 2 }, { 1.8f, 4.4f, 6.0f, 0 }, { 3.2f, -3.4f, 0.0f, 0 } },
              { { 0, 0 }, { 0, 0 }, { 0, 0 } } },
            { "RAGNAR", "COVEIRO", 3, 0, CARECA, 4, BA_LONGA, 2, OUTFIT_WOOL,
              { { -3.0f, -2.4f, 6.0f, 1 }, { 2.2f, -3.2f, 0.0f, 0 }, { 1.6f, 4.6f, 7.0f, 0 } },
              { { -6.0f, -4.0f }, { 0, 0 }, { 0, 0 } } },
            { "YRSA", "CURANDEIRA", 3, 1, CF_SOLTO, 3, 0, 3, ROUPA_AZUL,
              { { -1.6f, 3.4f, 8.0f, 0 }, { 3.6f, 0.6f, 5.0f, 1 }, { -3.4f, 0.2f, 0.0f, 0 } },
              { { 0, 0 }, { 4.0f, -2.0f }, { 0, 0 } } },
        };
        static const Col *pals[6];
        int k;
        pals[0] = pal_erik; pals[1] = pal_natural; pals[2] = pal_leif; pals[3] = pal_sigrid; pals[4] = pal_ragnar; pals[5] = pal_yrsa;
        for (i = 0; i < 6; i++) {
            float vx, vz;
            world_place_pos(nv[i].vila, &vx, &vz);
            v = add_vil(nv[i].name, nv[i].role, nv[i].female, SHOP_NONE);
            v->hair = nv[i].hair; v->hcol = nv[i].hcol; v->beard = nv[i].beard; v->skin = skin_vals[nv[i].skin];
            v->iris = nv[i].skin >= 2 ? 2 : i % 4;
            v->pal = pals[i]; v->outfit = nv[i].outfit;
            for (k = 0; k < 3; k++) {
                float sx = vx + nv[i].st[k][0], sz = vz + nv[i].st[k][1];
                float lx = nv[i].look[k][0], lz = nv[i].look[k][1];
                float face = nv[i].st[k][2] <= 0.0f ? FACE_KEEP
                           : atan2f(vx + lx - sx, vz + lz - sz);
                int clip = nv[i].st[k][3] == 1 ? CLIP_FOLD : nv[i].st[k][3] == 2 ? CLIP_TALK : CLIP_RIDLE;
                v->stops[k] = mk_stop(wp(sx, sz), nv[i].st[k][2], clip, face);
            }
            v->nstops = 3;
        }
    }

    for (i = 0; i < n_vil; i++) {
        SkinLook l;
        unsigned parts = (1u << HP_HEAD) | vil[i].extra;
        Col pc[7];
        int gorro;
        v = &vil[i];
        gorro = v->outfit == OUTFIT_WOOL && v->pal[FIT_CAP - 1].r >= 0.0f;
        l.skin = v->skin;
        look_cabeca(&l, v->female, v->hair, v->hcol, v->beard, v->iris, gorro);
        l.armor = v->pal;
        if (v->outfit == OUTFIT_HUNTER) { memcpy(pc, v->pal, sizeof(pc)); pc[FIT_CAP - 1] = pc[FIT_SHIRT - 1]; l.armor = pc; }   /* gola virada: a cor da camisa */
        l.under = col(196, 186, 162);
        parts |= (1u << HP_LIDS) | (1u << HP_LASHES) | (1u << HP_MOUTH);   /* palpebras e cilios: trocam na piscada */
        parts |= npc_cara(&l, v->female, &vil_cara[i]);
        v->variant = skin_variant(v->female ? &skin_hero_f : &skin_hero_m, &l, parts);
        variant_wear(v->variant, v->female, v->outfit);
        variant_cabeca(v->variant, v->female, v->hair, v->beard, gorro);
        v->blink_t = 1.0f + (float)i * 0.73f;
        if (v->guard) {
            /* espada na mao e escudo no braco (luta) */
            unsigned ap = (parts & ~((1u << HP_SHE_IRON) | (1u << HP_SHB_WOOD))) | (1u << HP_WPN_IRON) | (1u << HP_SHD_WOOD);
            v->variant_armed = skin_variant(&skin_hero_m, &l, ap);
            variant_wear(v->variant_armed, 0, v->outfit);
            variant_cabeca(v->variant_armed, 0, v->hair, v->beard, gorro);
        }
        v->target = -1;
        v->x = v->stops[0].x; v->z = v->stops[0].z;
        v->yaw = v->stops[0].face;
        v->cur = 0; v->arrived = 1;
        v->wait_t = v->stops[0].wait * (0.3f + 0.15f * (float)i);
        skin_init(&v->sa, v->stops[0].clip);
        corpo_poe(&v->sa, vil_cara[i].corpo);
        v->sa.t = (float)i * 0.37f;
    }
}

static const SkinModel *vil_model(const Villager *v) { return v->female ? &skin_hero_f : &skin_hero_m; }

static int vil_at_meet(int who, int partner)
{
    const Villager *p = &vil[partner];
    const Stop *s = &p->stops[p->cur];
    (void)who;
    return p->arrived && s->meet >= 0;
}

#define GUARD_R 15.0f     /* so ataca lobo que entrou na vila (terra batida tem ~13m de raio) */

/* Torvald: ve um lobo perto da vila, saca a espada, corre ate ele e ataca; depois guarda e volta */
static int guard_update(Villager *v, const SkinModel *m, float dt)
{
    int i, best = -1;
    float bd = 1e9f;
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        float dv = dist2d(e->x, e->z, VILLAGE_X, VILLAGE_Z), dg = dist2d(e->x, e->z, v->x, v->z);
        if (!e->alive || e->type != EN_WOLF || dv > GUARD_R) continue;
        if (dg > 24.0f && !(v->target == i)) continue;
        if (dg < bd) { bd = dg; best = i; }
    }
    if (v->target >= 0 && (!en[v->target].alive ||
                           dist2d(en[v->target].x, en[v->target].z, VILLAGE_X, VILLAGE_Z) > GUARD_R + 4.0f))
        v->target = -1;
    if (best >= 0 && (v->target < 0 || !v->hit_pending)) v->target = best;
    guard_x = v->x; guard_z = v->z;

    if (v->target < 0 && !v->armed && v->swap_t <= 0.0f) { guard_on = 0; return 0; }
    guard_on = 1;
    if (guard_bite > 0.0f) {
        guard_bite -= dt;
        if (guard_bite <= 0.0f && v->atk_t <= 0.0f) skin_play(&v->sa, CLIP_HIT, 1, 1.2f);
    }
    if (v->swap_t > 0.0f) {
        /* sacando ou guardando a espada: troca o modelo no meio do movimento */
        v->swap_t -= dt;
        if (v->swap_t <= 0.25f && v->armed != (v->target >= 0)) v->armed = v->target >= 0;
        return 1;
    }
    if (v->target >= 0 && !v->armed) {
        skin_play(&v->sa, CLIP_DRAW_S, 1, 1.4f);
        v->swap_t = 0.55f;
        v->greet_t = 0.0f;
        if (v->calm_t <= 0.0f) msg_push("Torvald: lobos na vila!");
        v->calm_t = 3.0f;
        return 1;
    }
    if (v->target < 0) {
        /* sem lobos: espera um pouco em guarda e embainha */
        v->calm_t -= dt;
        skin_play(&v->sa, CLIP_IDLE, 0, 1.0f);
        if (v->calm_t <= 0.0f) {
            skin_play(&v->sa, CLIP_SHEATHE_S, 1, 1.4f);
            v->swap_t = 0.55f;
            v->arrived = 0;      /* volta para a ronda */
            v->best_d = 1e9f;
            v->stuck_t = 0.0f;
        }
        return 1;
    }
    {
        Enemy *e = &en[v->target];
        float dx = e->x - v->x, dz = e->z - v->z, d = sqrtf(dx * dx + dz * dz) + 1e-4f;
        v->calm_t = 2.0f;
        v->yaw = turn_to(v->yaw, atan2f(dx, dz), 8.0f * dt);
        if (v->atk_t > 0.0f) {
            v->atk_t -= dt;
            if (v->sa.clip == atk_data[AT_SW1 + (v->atk_i + 2) % 3].clip) {      /* o corpo anda com o golpe (sem passar por cima do lobo) */
                float rx, rz;
                skin_root(m, v->sa.clip, v->sa.t, v->sa.t + dt * v->sa.speed, &rx, &rz);
                if (d > 1.25f) root_move(&v->x, &v->z, v->yaw, rx, rz, 0.3f);
            }
            if (v->hit_pending && v->atk_t < v->hit_at) {
                v->hit_pending = 0;
                if (d < 2.4f) {
                    dmg_by_guard = 1;
                    enemy_damage(e, 13.0f, dx / d * 0.7f, dz / d * 0.7f);
                    dmg_by_guard = 0;
                }
            }
        } else if (d > 1.6f) {
            move_body(&v->x, &v->z, dx / d * 4.6f * dt, dz / d * 4.6f * dt, 0.3f);
            skin_play_sync(&v->sa, m, CLIP_SH_RUN, 0.92f);
        } else {
            const AtkData *a = &atk_data[AT_SW1 + v->atk_i++ % 3];
            skin_play(&v->sa, a->clip, 1, 1.0f);
            skin_fade(&v->sa, 0.09f);
            v->atk_t = a->chain + 0.14f;
            v->hit_at = v->atk_t - (a->hit0 + a->hit1) * 0.5f;
            v->hit_pending = 1;
        }
    }
    return 1;
}

#define GREET_TIME 2.3f
static void vil_greet(Villager *v)
{
    v->greet_t = GREET_TIME;
    v->greet_cd = 40.0f;
    skin_play(&v->sa, CLIP_GREET, 1, 1.0f);
}

/* bandidos: tunicas de la, tres aparencias (duas adagas; arqueiro; mulher com uma adaga).
   As adagas sao desenhadas a parte (presas aos ossos das maos); o arco e a aljava sao partes do modelo (arco_pose) */
static int bandit_var[3] = { -1, -1, -1 };
static const Col pal_bandit_a[7] = { {92, 88, 86}, {54, 53, 54}, {84, 83, 84}, {84, 82, 84}, {80, 77, 76}, {92, 88, 84}, {112, 112, 112} };     /* pardo escuro */
static const Col pal_bandit_b[7] = { {96, 96, 92}, {84, 92, 84}, {94, 98, 92}, {92, 90, 88}, {94, 118, 116}, {104, 104, 98}, {112, 112, 112} };   /* oliva */
static const Col pal_bandit_c[7] = { {88, 84, 84}, {68, 52, 50}, {74, 75, 80}, {84, 80, 80}, {112, 76, 72}, {104, 96, 92}, {112, 112, 112} };     /* ferrugem escura */
static const NpcCara cara_bandido[3] = {
    { 6, 1, 3, { 0, 0, 0, 5, 3, 2 }, {  4,  1,  2 } },      /* bruto: garras na cara e meio rosto pintado de preto */
    { 5, 7, 2, { 1, 0, 0, 3, 0, 0 }, { -2, -3,  2 } },      /* arqueiro magro, com o nariz cortado */
    { 6, 2, 5, { 0, 0, 1, 2, 1, 1 }, {  3,  0,  2 } },      /* mulher forte: faixa vermelha nos olhos */
};
static void bandits_init(void)
{
    SkinLook l;
    l.under = col(150, 136, 110);
    l.skin = skin_vals[1]; l.armor = pal_bandit_a;
    look_cabeca(&l, 0, CB_CURTO, 3, BA_BIFURCADA, 2, 1);
    bandit_var[0] = skin_variant(&skin_hero_m, &l, npc_cara(&l, 0, &cara_bandido[0]) | (1u << HP_HEAD) | (1u << HP_LASHES));
    variant_wear(bandit_var[0], 0, OUTFIT_WOOL);
    variant_cabeca(bandit_var[0], 0, CB_CURTO, BA_BIFURCADA, 1);
    l.skin = skin_vals[0]; l.armor = pal_bandit_b;
    look_cabeca(&l, 0, CB_LONGO, 7, BA_CHEIA, 1, 1);
    bandit_var[1] = skin_variant(&skin_hero_m, &l, npc_cara(&l, 0, &cara_bandido[1]) | (1u << HP_HEAD) | (1u << HP_LASHES));
    variant_wear(bandit_var[1], 0, OUTFIT_WOOL);
    variant_cabeca(bandit_var[1], 0, CB_LONGO, BA_CHEIA, 1);
    skin_variant_part(bandit_var[1], HP_BOW, &arco_malha[2], &arco_malha[2]);         /* arqueiro: as malhas leves bastam */
    skin_variant_part(bandit_var[1], HP_QUIVER, &aljava_leve, &aljava_leve);
    skin_variant_part(bandit_var[1], HP_ARROW, &flecha_malha[1], &flecha_malha[1]);
    l.skin = skin_vals[2]; l.armor = pal_bandit_c;
    look_cabeca(&l, 1, CF_LONGO, 3, 0, 2, 1);
    bandit_var[2] = skin_variant(&skin_hero_f, &l, npc_cara(&l, 1, &cara_bandido[2]) | (1u << HP_HEAD) | (1u << HP_LASHES));
    variant_wear(bandit_var[2], 1, OUTFIT_WOOL);
    variant_cabeca(bandit_var[2], 1, CF_LONGO, 0, 1);
}

/* malhas de uma aparencia pela distancia de quem a usa. A versao de perto (uns 0,4 MB com rosto, cabelo e roupa) so aparece a menos de 5,5 m da
   camera (LOD_FAR em skin.c): ela e montada a 8,5 m e fica enquanto a memoria sobra; apertou, sai a partir de 12 m, e com ela no fim nem e
   montada: a de longe serve de perto (draw_common). dc: distancia ate a camera, ao quadrado; devolve 1 se montou algo agora */
static float cam_d2(float x, float z) { V3 c = r_cam_pos(); return (x - c.x) * (x - c.x) + (z - c.z) * (z - c.z); }
static int vil_falta;               /* malhas de personagem esperando a vez: 1 so versoes de perto (a de longe ja aparece), 2 alguem que ainda nem aparece, 4 o rosto de quem esta falando */
static float vil_perto = 999.0f;    /* a que distancia esta o mais perto dos que ainda nem aparecem */
static int var_stream(int var, float d, float dc, float in, float out, int can_build)
{
    int have = skin_variant_level(var);
    float mb = plat_free_mb(), sai = mb > 5.0f ? 40.0f : 12.0f;
    int want = (dc < 8.5f * 8.5f && (have == 2 || mb <= 0.0f || mb > 1.6f)) || (have == 2 && dc < sai * sai) ? 2 : d < in || (have && d < out) ? 1 : 0;
    if (want > have && !can_build) { vil_falta |= (have ? 1 : 2) | (dc <= 0.0f ? 4 : 0); if (!have && d < vil_perto) vil_perto = d; return 0; }
    return skin_variant_stream(var, want);
}

/* aparencias dos bandidos: montadas com um deles perto, soltas com todos longe */
static int bandits_stream(int can_build)
{
    int k, i, built = 0;
    for (k = 0; k < 3; k++) {
        float best = 1e9f, bc = 1e18f;
        for (i = 0; i < n_en; i++)
            if (en[i].type == EN_BANDIT && en[i].look == k && (en[i].alive || en[i].dead_t < CORPSE_T)) {
                float d = dist2d(pl.x, pl.z, en[i].x, en[i].z), c = cam_d2(en[i].x, en[i].z);
                if (d < best) best = d;
                if (c < bc) bc = c;
            }
        if (var_stream(bandit_var[k], best, bc, 66.0f, 88.0f, can_build)) { can_build = 0; built = 1; }
    }
    return built;
}

/* mortos-vivos (tools/build_clothes.py, "zumbi"): lavradores que sairam da terra, em tres tintas; o Senhor Draugr veste a
   armadura de aco escurecida, no corpo do heroi com os movimentos dos mortos */
static int dead_var[4] = { -1, -1, -1, -1 };
static SkinModel skin_boss;
static const Col pal_dead_a[7] = { TINT0, TINT0, TINT0, TINT0, TINT0, TINT0, TINT0 };
static const Col pal_dead_b[7] = { {108, 118, 112}, {176, 172, 168}, {106, 114, 128}, {112, 112, 112}, {104, 116, 130}, TINT0, TINT0 };      /* cinza */
static const Col pal_dead_c[7] = { {134, 130, 124}, {138, 114, 94}, {134, 124, 110}, {124, 116, 108}, {112, 100, 88}, TINT0, TINT0 };        /* barro */
static const Col pal_boss[7] = { {82, 78, 78}, {236, 41, 24}, {74, 72, 74}, {76, 68, 64}, {70, 62, 58}, TINT0, {100, 88, 76} };
static void deads_init(void)
{
    static const Col *const pals[3] = { pal_dead_a, pal_dead_b, pal_dead_c };
    SkinLook l;
    int k;
    look_cabeca(&l, 0, CARECA, 4, 0, 5, 0);
    l.under = col(150, 136, 110);
    l.skin = col(1.0f, 1.0f, 1.0f);
    for (k = 0; k < 3; k++) {
        l.hair = col(150, 150, 150); l.armor = pals[k];
        dead_var[k] = skin_variant(&skin_draugr, &l, 1u);
        skin_variant_wear(dead_var[k], 0, &outfit_zombie.mesh[FITM_NEAR], &outfit_zombie.mesh[FITM_FAR], outfit_zombie.tex);
    }
    skin_boss = skin_hero_m;
    skin_boss.clips = skin_draugr.clips; skin_boss.anchors = skin_draugr.anchors; skin_boss.lower = skin_draugr.lower;
    look_cabeca(&l, 0, CB_LONGO, 4, BA_LONGA, 5, 0);
    l.skin = col(0.64f, 0.82f, 0.87f); l.hair = col(196, 202, 198); l.armor = pal_boss;
    dead_var[3] = skin_variant(&skin_boss, &l, (1u << HP_HEAD) | (1u << HP_LASHES));
    variant_wear(dead_var[3], 0, OUTFIT_STEEL);
    variant_cabeca(dead_var[3], 0, CB_LONGO, BA_LONGA, 0);
}
/* aparencia do inimigo i (morto-vivo) */
static int dead_look(int i) { return en[i].boss ? 3 : i % 3; }

static int deads_stream(int can_build)
{
    int k, i, built = 0;
    for (k = 0; k < 4; k++) {
        float best = 1e9f, bc = 1e18f;
        for (i = 0; i < n_en; i++)
            if (en[i].type == EN_DRAUGR && dead_look(i) == k && (en[i].alive || en[i].dead_t < CORPSE_T || (en[i].fl & EF_SLEEP) ||
                                                                 ((en[i].fl & EF_CEM) && en[i].cem == CEM_BURIED && !(en[i].boss && boss_dead)))) {
                float d = dist2d(pl.x, pl.z, en[i].x, en[i].z), c = cam_d2(en[i].x, en[i].z);
                if (en[i].boss) c *= 0.6f;                    /* maior: a troca perto/longe e mais longe */
                if (d < best) best = d;
                if (c < bc) bc = c;
            }
        if (var_stream(dead_var[k], best, bc, 74.0f, 96.0f, can_build)) { can_build = 0; built = 1; }
    }
    return built;
}

/* malhas dos bichos (lobo e animais do pacote) na VU1, por especie: cada uma cheia leva
   ~350-700 KB de heap (192 B/triangulo), entao deixar todas montadas para sempre comia a memoria
   do terreno, que caia para o EE e derrubava o EE da praca. Monta a especie mais perto que falta
   (uma por quadro, a partir de 58 m: antes de entrar na vista, que acaba em 52 m) e solta a que
   ficou a mais de 70 m. A malha e a mesma, inteira; so muda onde ela mora. */
static int beasts_stream(int can_build)
{
    static const struct { int type; const SkinModel *m; } beasts[] = {
        { EN_WOLF, &skin_wolf },
        { EN_FOX, &skin_fox }, { EN_DEER, &skin_deer }, { EN_STAG, &skin_stag },
        { EN_HUSKY, &skin_husky }, { EN_COW, &skin_cow }, { EN_BULL, &skin_bull }
    };
    float best2[7];
    int i, k, bk = -1;
    float bd2 = 58.0f * 58.0f;
    for (k = 0; k < 7; k++) best2[k] = 1e18f;
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        float dx, dz, d2;
        if (!e->alive && e->dead_t > CORPSE_T) continue;
        for (k = 0; k < 7; k++) if (beasts[k].type == e->type) break;
        if (k == 7) continue;
        dx = e->x - pl.x; dz = e->z - pl.z; d2 = dx * dx + dz * dz;
        if (d2 < best2[k]) best2[k] = d2;
    }
    for (k = 0; k < 7; k++) {
        if (best2[k] > 70.0f * 70.0f) { skin_vu_model_free(beasts[k].m); continue; }
        if (best2[k] < bd2 && !skin_vu_model_ready(beasts[k].m)) { bd2 = best2[k]; bk = k; }
    }
    if (bk >= 0 && !can_build) vil_falta |= 2;
    if (bk < 0 || !can_build) return 0;
    skin_vu_model_build(beasts[bk].m);
    /* nao coube: nao trava o streaming dos moradores esperando; tenta de novo no ritmo do vu_need */
    return skin_vu_model_ready(beasts[bk].m) || (vu1_frame_id() & 127) == 0;
}

/* malhas das aparencias dos moradores: montadas perto do jogador (um nivel por quadro), soltas longe.
   Assim cabem os moradores de todas as vilas sem gastar memoria com quem esta longe */
static int villagers_stream(int pode)       /* pode = 0: so solta o que passou. Devolve 1 se montou algo */
{
    int i, built = !pode;
    built |= beasts_stream(!built);
    built |= bandits_stream(!built);
    built |= deads_stream(!built);
    float nd = dist2d(pl.x, pl.z, npc_x, npc_z);
    built |= var_stream(npc_var, nd, state == ST_DIALOG && dlg_who < 0 ? 0.0f : cam_d2(npc_x, npc_z), 64.0f, 85.0f, !built);
    for (i = 0; i < n_vil; i++) {
        Villager *v = &vil[i];
        float d = dist2d(pl.x, pl.z, v->x, v->z), dc = cam_d2(v->x, v->z);
        int talking = (state == ST_DIALOG || state == ST_SHOP) && dlg_who == i;
        if (talking) d = dc = 0.0f;
        built |= var_stream(v->variant, d, dc, 64.0f, 85.0f, !built);
        if (v->guard) built |= var_stream(v->variant_armed, d, v->armed || v->target >= 0 || v->swap_t > 0.0f ? dc : 1e9f, 64.0f, 85.0f, !built);
    }
    return pode && built;
}

static void villagers_update(float dt)
{
    int i;
    for (i = 0; i < n_vil; i++) {
        Villager *v = &vil[i];
        const SkinModel *m = vil_model(v);
        const Stop *s = &v->stops[v->cur];
        float dp = dist2d(pl.x, pl.z, v->x, v->z);
        int talking = (state == ST_DIALOG || state == ST_SHOP) && dlg_who == i;
        if (dp > 70.0f && !talking) continue;
        if (v->busy_t > 0.0f) v->busy_t -= dt;
        if (v->greet_cd > 0.0f) v->greet_cd -= dt;
        if (v->guard && guard_update(v, m, dt)) {
            /* lutando: nada de ronda nem acenos */
        } else {
        {
            /* o jogador chegou perto (parado no lugar): acena */
            int near_now = dp < 4.5f && state == ST_PLAY;
            if (near_now && !v->was_near && v->arrived && v->greet_cd <= 0.0f && v->greet_t <= 0.0f) vil_greet(v);
            v->was_near = near_now;
        }
        if (v->greet_t > 0.0f) {
            /* acenando: vira para quem cumprimenta (jogador ou o vizinho do encontro) */
            const Stop *gs = &v->stops[v->cur];
            float tx = pl.x, tz = pl.z;
            if (!talking && gs->meet >= 0 && dp > 4.5f) { tx = vil[gs->meet].x; tz = vil[gs->meet].z; }
            v->greet_t -= dt;
            v->yaw = turn_to(v->yaw, atan2f(tx - v->x, tz - v->z), 4.0f * dt);
        } else if (talking) {
            v->yaw = turn_to(v->yaw, atan2f(pl.x - v->x, pl.z - v->z), 4.0f * dt);
            skin_play(&v->sa, state == ST_SHOP ? CLIP_RIDLE : CLIP_CHAT, 0, 1.0f);
        } else if (!v->arrived) {
            /* andando ate o proximo ponto */
            float dx = s->x - v->x, dz = s->z - v->z, d = sqrtf(dx * dx + dz * dz);
            int blocked = dp < 1.1f && ((pl.x - v->x) * dx + (pl.z - v->z) * dz) > 0.0f;
            if (d < 0.25f) {
                v->arrived = 1;
                v->wait_t = s->wait;
                v->meet_t = 0.0f;
            } else if (blocked) {
                skin_play(&v->sa, CLIP_RIDLE, 0, 1.0f);   /* o jogador esta no caminho: espera */
            } else {
                float sp = 1.25f, ox = v->x, oz = v->z;
                v->yaw = turn_to(v->yaw, atan2f(dx, dz), 5.0f * dt);
                move_body(&v->x, &v->z, sinf(v->yaw) * sp * dt, cosf(v->yaw) * sp * dt, 0.3f);
                skin_play_sync(&v->sa, m, CLIP_WALK, sp / passo_nat[0]);
                /* preso num canto: desiste deste ponto */
                if (d < v->best_d - 0.05f) { v->best_d = d; v->stuck_t = 0.0f; }
                else v->stuck_t += dt;
                if (v->stuck_t > 3.0f || (fabsf(v->x - ox) + fabsf(v->z - oz)) < 1e-5f) v->stuck_t += dt;
                if (v->stuck_t > 4.0f) { v->arrived = 1; v->wait_t = 0.5f; }
            }
        } else {
            /* parado no ponto: animacao do lugar, de frente para onde deve */
            int near_pl = dp < 4.0f && state == ST_PLAY;
            float face = s->face == FACE_KEEP ? v->yaw : s->face;
            int waiting_partner = s->meet >= 0 && !vil_at_meet(i, s->meet) && v->meet_t < 15.0f;
            if (near_pl) face = atan2f(pl.x - v->x, pl.z - v->z);
            v->yaw = turn_to(v->yaw, face, 3.0f * dt);
            if (s->clip == CLIP_FOLD) skin_play(&v->sa, CLIP_FOLD, 0, 1.0f);
            else if (s->clip == CLIP_TALK && (waiting_partner || near_pl)) skin_play(&v->sa, CLIP_RIDLE, 0, 1.0f);
            else if (s->clip == CLIP_TALK) {
                /* encontro: os dois se cumprimentam e depois conversam com gestos */
                if (s->meet >= 0 && !v->met) { v->met = 1; vil_greet(v); v->greet_cd = 0.0f; }
                else skin_play(&v->sa, CLIP_CHAT, 0, 1.0f);
            } else skin_play(&v->sa, s->clip == CLIP_FOLD ? CLIP_RIDLE : s->clip, 0, 1.0f);
            if (waiting_partner) v->meet_t += dt;
            else if (!near_pl || s->wait == 0.0f) v->wait_t -= dt;
            if (v->wait_t <= 0.0f) {
                v->cur = (v->cur + 1) % v->nstops;
                v->arrived = 0;
                v->met = 0;
                v->best_d = 1e9f;
                v->stuck_t = 0.0f;
            }
        }
        }
        /* parado e alem do desenho (>50 m): animacao a meia taxa com dt dobrado.
           Antes o limiar era 26 m, mas o morador e desenhado ate 50 m: entre
           26-50 m ele animava a 15 Hz visivel na neblina (mesmo defeito dos
           animais). skin_update so avanca o tempo; a pose sai no desenho */
        if (dp < 70.0f) {
            int longe = dp > 50.0f && v->arrived && !talking && v->greet_t <= 0.0f && !v->guard;
            if (!longe) skin_update(&v->sa, m, dt);
            else if (((anim_frame + (unsigned)i) & 1u) == 0) skin_update(&v->sa, m, dt * 2.0f);
        }
        v->blink_t -= dt;                 /* piscar: 0,13 s a cada 2,5 a 6 s */
        if (v->blink_t < -0.13f) v->blink_t = 2.5f + fxr() * 3.5f;
        /* conversa com gestos com outro morador: fala em trechos, um de cada vez */
        mouth_step(&v->talk_t, &v->mouth_t, &v->mouth_tg, &v->sa.jaw,
                   v->sa.clip == CLIP_CHAT && !(state == ST_DIALOG && dlg_who == i) &&
                   fmodf(gtime * 0.37f + (float)i * 0.5f, 1.0f) < 0.5f, dt);
#ifdef HOST_BUILD
        extern int host_frame;
        if (getenv("GREETAT") && host_frame == atoi(getenv("GREETAT"))) vil_greet(v);
        if (getenv("CHATAT") && host_frame >= atoi(getenv("CHATAT"))) { v->greet_t = 0.0f; skin_play(&v->sa, CLIP_CHAT, 0, 1.0f); }
        if (getenv("VILPOS") && host_frame == atoi(getenv("VILPOS")))
            printf("VIL %s %.2f %.2f %.2f yaw %.2f clip %d\n", v->name, v->x, world_height(v->x, v->z), v->z, v->yaw, v->sa.clip);
#endif
        /* o jogador nao atravessa os moradores */
        {
            float dx = pl.x - v->x, dz = pl.z - v->z, d = sqrtf(dx * dx + dz * dz);
            if (d < 0.7f && d > 1e-3f && state == ST_PLAY) { pl.x = v->x + dx / d * 0.7f; pl.z = v->z + dz / d * 0.7f; }
        }
    }
}

/* sombra macia no chao, uma grade 2 x 2 que segue o terreno (desenhada depois da cena, escurecendo). Fica por cima das estradas e do
   calcamento das pracas (5,2 cm acima do terreno): mais baixa, sumia ali */
#define SHADOW_LIFT 0.064f
static void draw_shadow(float x, float z, float rad, int alpha)
{
    alpha = (int)((float)alpha * (1.0f - 0.7f * night_k()));
    enum { N = 2 };               /* 2 x 2: o disco e pequeno perto da celula do terreno (2 m) */
    VV g[N + 1][N + 1];
    int i, j;
    V3 cp = r_cam_pos();
    if (dist2d(x, z, cp.x, cp.z) > 22.0f) return;
    if (!r_sphere_visible(v3(x, world_height(x, z), z), rad)) return;
    for (i = 0; i <= N; i++)
        for (j = 0; j <= N; j++) {
            float dx = ((float)i / N - 0.5f) * 2.0f * rad, dz = ((float)j / N - 0.5f) * 2.0f * rad;
            V3 p = r_to_view(v3(x + dx, world_height(x + dx, z + dz) + SHADOW_LIFT, z + dz));
            g[i][j].x = p.x; g[i][j].y = p.y; g[i][j].z = p.z;
            g[i][j].r = g[i][j].g = g[i][j].b = 0;
            g[i][j].u = 0.5f * ((float)i / N);                /* celula do disco no atlas (canto de baixo, esquerda) */
            g[i][j].v = 0.5f + 0.5f * ((float)j / N);
            r_vv_prep(&g[i][j]);
        }
    r_shadow_alpha = alpha;
    for (i = 0; i < N; i++)
        for (j = 0; j < N; j++) {
            r_tri_view_tex(&g[i][j], &g[i + 1][j + 1], &g[i + 1][j], TX_FX);
            r_tri_view_tex(&g[i][j], &g[i][j + 1], &g[i + 1][j + 1], TX_FX);
        }
    r_shadow_alpha = 0;
}

static void draw_shadows(void)
{
    int i;
    if (state != ST_TITLE) draw_shadow(pl.x, pl.z, 0.55f, 110);
    for (i = 0; i < n_vil; i++)
        if (vil[i].variant >= 0) draw_shadow(vil[i].x, vil[i].z, 0.5f, 100);
    draw_shadow(npc_x, npc_z, 0.5f, 100);
    for (i = 0; i < MAX_EN; i++)
        if (en[i].alive) {
            float k = en[i].rise > 0.0f ? clampf(1.3f - en[i].rise * en[i].rise_k * 0.6f, 0.0f, 1.0f) : 1.0f;      /* saindo da terra */
            if (k > 0.05f) draw_shadow(en[i].x, en[i].z, kinds[en[i].type].shadow * k * (en[i].boss ? 1.35f : 1.0f), (int)(100.0f * k));
        }
}

/* escudo nas costas: longe do corpo enquanto o arco esta guardado entre os dois; w = 1 encosta ele na roupa */
static void escudo_pose(const SkinModel *m, const SkinAnim *a, int sexo, int roupa, float w)
{
    float (*B)[12] = skin_bones(m, a);
    const float *q = escudo_perto[sexo], *C = B[4];
    float *M = B[BO_ESCUDO], c = cosf(q[0] * w), s = sinf(q[0] * w), d = q[7 + roupa];
    float ty = q[1] - c * q[1] + s * q[2] + (q[3] + q[5] * d) * w, tz = q[2] - s * q[1] - c * q[2] + (q[4] + q[6] * d) * w;
    int r;
    for (r = 0; r < 12; r += 4) {
        M[r] = C[r];
        M[r + 1] = C[r + 1] * c + C[r + 2] * s;
        M[r + 2] = C[r + 2] * c - C[r + 1] * s;
        M[r + 3] = C[r + 1] * ty + C[r + 2] * tz + C[r + 3];
    }
}

/* um morador (i = -1: Bjorn) */
static void draw_villager(int i)
{
    Villager *v = i >= 0 ? &vil[i] : 0;
    const SkinAnim *sa = v ? &v->sa : &npc_sa;
    float x = v ? v->x : npc_x, z = v ? v->z : npc_z;
    V3 o = v3(x, world_height(x, z), z);
    int var = !v ? npc_var : v->armed && skin_variant_ready(v->variant_armed) ? v->variant_armed : v->variant, lit;
    int blink = v ? v->blink_t < 0.0f : npc_blinking(), talk = sa->jaw > 0.03f;
#ifdef HOST_BUILD
    blink |= getenv("BLINK") != 0;
    if (getenv("MOUTH")) { ((SkinAnim *)sa)->jaw = (float)atof(getenv("MOUTH")); talk = 1; }
#endif
    if (v && (v->extra & (1u << HP_SHB_WOOD))) escudo_pose(vil_model(v), sa, v->female, v->outfit, 1.0f);
    lit = r_firelight_begin(v3(o.x, o.y + 1.0f, o.z), 0.5f);
    skin_draw_variant_hide(var, sa, o, v ? v->yaw : npc_yaw, vil_escala(v),
                           (blink ? 1u << HP_LASHES : 1u << HP_LIDS) | (talk ? 0u : 1u << HP_MOUTH));
    if (!v && CAPES) cloth_draw(&npc_cloth, col(0, 0, 0), 0.0f);
    if (lit) r_firelight_end();
}

/* a camera entrou no corpo de alguem que passou por ela? Ele some enquanto isso, em vez de tapar a tela por dentro */
static int cam_in_body(V3 o, float s)
{
    V3 c = r_cam_pos();
    return dist2d(c.x, c.z, o.x, o.z) < 0.45f * s && c.y > o.y - 0.2f && c.y < o.y + 2.0f * s;
}

/* Bjorn e os moradores a vista, em grupos pela textura da roupa (cada uma vai uma vez so por quadro para a memoria de
   video); dentro do grupo, quem esta perto primeiro (a imagem grande tambem serve para quem esta longe) */
static void draw_villagers(void)
{
    struct { int i; const void *tex; float d; } ls[MAX_VIL + 1], t;
    int i, k, n = 0;
    for (i = -1; i < n_vil; i++) {
        float x = i < 0 ? npc_x : vil[i].x, z = i < 0 ? npc_z : vil[i].z;
        int var = i < 0 ? npc_var : vil[i].variant;
        V3 o = v3(x, world_height(x, z), z);
        if (!skin_variant_ready(var) || dist2d(pl.x, pl.z, x, z) > 50.0f) continue;   /* alem da neblina nao se ve */
        if (!r_sphere_visible(v3(o.x, o.y + 1.0f, o.z), 1.2f) || cam_in_body(o, 1.0f)) continue;
        t.i = i; t.tex = skin_variant_tex(var); t.d = r_view_dist(o);
        for (k = n++; k > 0 && (ls[k - 1].tex > t.tex || (ls[k - 1].tex == t.tex && ls[k - 1].d > t.d)); k--) ls[k] = ls[k - 1];
        ls[k] = t;
    }
    for (k = 0; k < n; k++) draw_villager(ls[k].i);
}

/* morador mais perto para conversar (Bjorn tem prioridade) */
static int near_villager(void)
{
    int i, best = -1;
    float bd = 2.6f;
    for (i = 0; i < n_vil; i++) {
        float d = dist2d(pl.x, pl.z, vil[i].x, vil[i].z);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ---------- lojas ---------- */
enum { W_POT, W_MPOT, W_SPOT, W_ITEM, W_MEAD, W_STEW, W_ROOM, W_ARROWS };
typedef struct { const char *name; int price, kind, arg; const char *desc; } Ware;

static const Ware wares_store[] = {
    { "POÇÃO DE CURA", 25, W_POT, 0, "Restaura 50 de vida" },
    { "POÇÃO DE MAGIA", 30, W_MPOT, 0, "Restaura 50 de magia" },
    { "POÇÃO DE VIGOR", 20, W_SPOT, 0, "Restaura 80 de vigor" },
    { "FEIXE DE 10 FLECHAS", 15, W_ARROWS, 10, "Pontas de ferro e penas de ganso" },
    { "CAMISA DE LINHO", 70, W_ITEM, IT_LINEN, "Linho cru e braçadeiras de couro. Defesa +16" },
    { "CAMISA DE CAÇADOR", 150, W_ITEM, IT_HUNTER, "Linho verde, bolsa a tiracolo e botas altas. Defesa +22" },
    { "TÚNICA DE LÃ", 260, W_ITEM, IT_WOOL, "Lã grossa, gorro e calça remendada. Defesa +28" },
    { "CAPUZ DE COURO", 45, W_ITEM, IT_HOOD, "Manto curto com fivelas, para qualquer traje. Defesa +4" },
#if CAPES
    { "CAPA AZUL", 90, W_ITEM, IT_CAPE_BLUE, "Tingida com anil do sul. Defesa +2" },
#endif
};
static const Ware wares_smith[] = {
    { "ESPADA LONGA DE AÇO", 240, W_ITEM, IT_SWORD_STEEL, "Lâmina longa e afiada. Dano x1,3" },
    { "MACHADO DE GUERRA", 170, W_ITEM, IT_AXE, "Mais dano, um pouco mais lento. Dano x1,45" },
    { "MAÇA DE FERRO", 160, W_ITEM, IT_MACE, "Pesada e lenta. Dano x1,6" },
    { "ESCUDO DE FERRO", 140, W_ITEM, IT_SHIELD_IRON, "Com o brasão de Pedrafria. Defesa +20" },
    { "ARCO LONGO", 150, W_ITEM, IT_BOW_LONG, "Teixo do norte. Dano x1,45, puxada mais lenta" },
    { "ARMADURA DE COURO", 220, W_ITEM, IT_LEATHER, "Ombreira em três camadas e saiote de tiras. Defesa +32" },
    { "COTA DE MALHA", 380, W_ITEM, IT_IRON, "Anéis de ferro e ombreiras de couro. Defesa +42" },
    { "ARMADURA DE AÇO", 640, W_ITEM, IT_STEEL, "Ombreiras e braçais de aço e cota de malha. Defesa +54" },
};
static const Ware wares_tavern[] = {
    { "CANECA DE HIDROMEL", 6, W_MEAD, 0, "Doce e forte. Vigor cheio" },
    { "ENSOPADO DE CERVO", 12, W_STEW, 0, "Quente e saboroso. +50 de vida" },
    { "QUARTO PARA DESCANSAR", 25, W_ROOM, 0, "Uma noite de sono: vida, magia e vigor cheios" },
};

static int shop_kind, shop_row;
static char shop_msg[64];
static float shop_msg_t;

static const Ware *shop_wares(int *n)
{
    switch (shop_kind) {
    case SHOP_STORE: *n = (int)(sizeof(wares_store) / sizeof(wares_store[0])); return wares_store;
    case SHOP_SMITH: *n = (int)(sizeof(wares_smith) / sizeof(wares_smith[0])); return wares_smith;
    default: *n = (int)(sizeof(wares_tavern) / sizeof(wares_tavern[0])); return wares_tavern;
    }
}

static const char *shop_title(void)
{
    return shop_kind == SHOP_STORE ? "ARMAZÉM DA INGRID" : shop_kind == SHOP_SMITH ? "FERRARIA DO ULF" :
           "TAVERNA DO JAVALI DOURADO";
}

static void shop_say(const char *s)
{
    strncpy(shop_msg, s, 63);
    shop_msg[63] = 0;
    shop_msg_t = 2.5f;
}

static void open_shop(int kind)
{
    shop_kind = kind;
    shop_row = 0;
    shop_msg_t = 0.0f;
    state = ST_SHOP;
}

static void shop_buy(const Ware *w)
{
    if (w->kind == W_ITEM && owned[w->arg]) { shop_say("Você já tem este item"); return; }
    if (pl.gold < w->price) { shop_say("Ouro insuficiente"); return; }
    pl.gold -= w->price;
    switch (w->kind) {
    case W_POT: pl.potions++; shop_say("+1 poção de cura"); break;
    case W_MPOT: pl.mpots++; shop_say("+1 poção de magia"); break;
    case W_SPOT: pl.spots++; shop_say("+1 poção de vigor"); break;
    case W_ARROWS: pl.arrows += w->arg; shop_say("+10 flechas"); break;
    case W_ITEM:
        owned[w->arg] = 1;
        shop_say("Comprado! Equipe no menu de equipamentos");
        break;
    case W_MEAD: pl.sp = pl.maxsp; shop_say("Saúde! Vigor cheio"); break;
    case W_STEW: pl.hp = pl.hp + 50.0f > pl.maxhp ? pl.maxhp : pl.hp + 50.0f; shop_say("+50 de vida"); break;
    default:
        pl.hp = pl.maxhp; pl.mp = pl.maxmp; pl.sp = pl.maxsp;
        shop_say("Você descansa. Vida, magia e vigor cheios");
        break;
    }
}

static void update_shop(const Input *in, unsigned pressed, float dt)
{
    int n, up = (pressed & BTN_UP) || (in->ly < -0.6f && prev_ly >= -0.6f);
    int down = (pressed & BTN_DOWN) || (in->ly > 0.6f && prev_ly <= 0.6f);
    const Ware *w = shop_wares(&n);
    prev_ly = in->ly;
    if (shop_msg_t > 0.0f) shop_msg_t -= dt;
    if (down) shop_row = (shop_row + 1) % n;
    if (up) shop_row = (shop_row + n - 1) % n;
    if (pressed & BTN_CROSS) shop_buy(&w[shop_row]);
    if (pressed & (BTN_CIRCLE | BTN_START | BTN_TRIANGLE)) { state = ST_PLAY; dlg_who = -1; }
}

/* direcao de (ax, az) ate (bx, bz) por extenso ("ao norte", "a sudoeste"...); o norte e -z */
static const char *dir_words(float ax, float az, float bx, float bz)
{
    static const char *w[8] = { "ao sul", "a sudeste", "a leste", "a nordeste", "ao norte", "a noroeste", "a oeste", "a sudoeste" };
    float a = atan2f(bx - ax, bz - az);            /* 0 = +z (sul), pi/2 = +x (leste) */
    int k = (int)floorf(a / (PI_F * 0.25f) + 0.5f);
    return w[(k % 8 + 8) % 8];
}

/* fala de quem da missao: oferta, lembrete, entrega e depois */
static void talk_quest(int q, Villager *v, int k)
{
    static char l0[96], l1[96];
    float sx, sz;
    world_quest_site(q, &sx, &sz);
    switch (q * 4 + sq_state[q]) {
    case SQ_MACHADO * 4 + 0:
        dlg_lines[0] = "Sou Erik, lenhador de Freixal. Ontem os lobos me cercaram na mata.";
        sprintf(l1, "Na fuga deixei cair o machado do meu avô. Ficou na mata, %s daqui.", dir_words(v->x, v->z, sx, sz));
        dlg_lines[1] = l1;
        dlg_lines[2] = "Traga-o de volta e eu pago bem. Ele vale mais que qualquer ouro.";
        dlg_n = 3; dialog_start(40 + q); return;
    case SQ_MACHADO * 4 + 1:
        sprintf(l0, "O machado do meu avô... Procure na mata, %s da vila.", dir_words(v->x, v->z, sx, sz));
        dlg_lines[0] = l0; dlg_n = 1; break;
    case SQ_MACHADO * 4 + 2:
        dlg_lines[0] = "É ele! O machado do meu avô! Obrigado, de verdade.";
        dlg_lines[1] = "Tome estas moedas e duas poções. A mata não perdoa quem anda sem.";
        dlg_n = 2; dialog_start(50 + q); return;
    case SQ_MACHADO * 4 + 3:
        dlg_lines[0] = k % 2 ? "Com o machado do avô a lenha rende o dobro. Freixal agradece."
                             : "Se passar pela mata, cuidado com os lobos. Eles andam em bando."; dlg_n = 1; break;
    case SQ_LOBOS * 4 + 0:
        dlg_lines[0] = "Sou Leif, pastor de Ventoalto. Uma matilha fez toca perto do pasto.";
        dlg_lines[1] = "Já perdi cinco ovelhas, e sozinho não enfrento quatro lobos.";
        sprintf(l1, "A toca fica entre as pedras, %s da vila. Acabe com eles, por favor.", dir_words(v->x, v->z, sx, sz));
        dlg_lines[2] = l1;
        dlg_n = 3; dialog_start(40 + q); return;
    case SQ_LOBOS * 4 + 1:
        sprintf(l0, "Ainda ouço a matilha à noite. Faltam %d lobos, %s da vila.", sq_need[q] - sq_count[q],
                dir_words(v->x, v->z, sx, sz));
        dlg_lines[0] = l0; dlg_n = 1; break;
    case SQ_LOBOS * 4 + 2:
        dlg_lines[0] = "A matilha se foi! Minhas ovelhas vão dormir em paz.";
        dlg_lines[1] = "Pegue isto. Ventoalto não esquece quem nos ajuda.";
        dlg_n = 2; dialog_start(50 + q); return;
    case SQ_LOBOS * 4 + 3:
        dlg_lines[0] = k % 2 ? "O vento aqui em cima é frio, mas o pasto é o melhor do norte."
                             : "Desde que você limpou a toca, não sumiu mais nenhuma ovelha."; dlg_n = 1; break;
    case SQ_TUMULO * 4 + 0:
        dlg_lines[0] = "Sou Yrsa, a curandeira. Algo acordou no túmulo antigo da vila.";
        dlg_lines[1] = "Três mortos saem das covas quando alguém chega perto. Ervas não servem contra eles.";
        sprintf(l1, "O túmulo fica %s daqui. Destrua os mortos e eu lhe dou meus remédios.", dir_words(v->x, v->z, sx, sz));
        dlg_lines[2] = l1;
        dlg_n = 3; dialog_start(40 + q); return;
    case SQ_TUMULO * 4 + 1:
        sprintf(l0, "Ainda há mortos nas covas do túmulo. Faltam %d. Vá %s.", sq_need[q] - sq_count[q], dir_words(v->x, v->z, sx, sz));
        dlg_lines[0] = l0; dlg_n = 1; break;
    case SQ_TUMULO * 4 + 2:
        dlg_lines[0] = "Sinto que os mortos descansam de novo. Obrigada, viajante.";
        dlg_lines[1] = "Leve estas poções, feitas com as ervas que só nascem na névoa.";
        dlg_n = 2; dialog_start(50 + q); return;
    default:
        dlg_lines[0] = k % 2 ? "Se precisar de cura, já sabe onde me encontrar."
                             : "A névoa de Brumafunda guarda muitos segredos. Os mortos, também."; dlg_n = 1; break;
    }
    dialog_start(0);
}

/* falas dos moradores (mudam com a missao e a cada conversa) */
static void talk_villager(int i)
{
    Villager *v = &vil[i];
    int k = v->talks++;
    dlg_who = i;
    if (v->greet_t <= 0.0f && (k == 0 || v->greet_cd <= 0.0f)) vil_greet(v);
    for (k = 0; k < N_SQ; k++) if (sq_giver[k] == i) { talk_quest(k, v, v->talks); return; }
    k = v->talks - 1;
    switch (i) {
    case 7:   /* Freya */
        if (sq_state[SQ_MACHADO] == 1) dlg_lines[0] = "Erik ainda procura o machado? Ele correu tanto que nem viu onde caiu.";
        else dlg_lines[0] = k % 2 ? "Freixal fica na beira da maior mata do norte. Não ande nela à noite."
                                  : "Bjorn de Pedrafria mandava caçadores para cá. Hoje só vêm os lobos.";
        dlg_n = 1;
        break;
    case 9:   /* Sigrid */
        if (sq_state[SQ_LOBOS] == 1) dlg_lines[0] = "Leif não dorme desde que a matilha apareceu. Ajude-o, viajante.";
        else dlg_lines[0] = k % 2 ? "Teço a lã de Ventoalto para as vilas do vale. Pedrafria compra quase tudo."
                                  : "Dizem que em Brumafunda a névoa nunca sobe. Eu não moraria lá.";
        dlg_n = 1;
        break;
    case 10:  /* Ragnar */
        if (sq_state[SQ_TUMULO] == 3) dlg_lines[0] = "Os mortos voltaram a dormir. Até a névoa parece mais leve hoje.";
        else dlg_lines[0] = k % 2 ? "Sou o coveiro de Brumafunda. Há séculos enterramos os mortos no túmulo."
                                  : "Ultimamente a terra do túmulo anda remexida... não gosto nada disso.";
        dlg_n = 1;
        break;
    case 0:   /* Ulf */
        if (quest >= 4) dlg_lines[0] = "Dizem que você derrubou o Senhor Draugr! Minha forja é sua.";
        else if (quest == 3) dlg_lines[0] = "Vai ao cemitério? O Senhor Draugr derruba um homem com dois golpes. Vá de escudo e com o cinto cheio de poções.";
        else dlg_lines[0] = k % 2 ? "Ferro de Pedrafria, temperado na neve. Não há lâmina melhor no norte."
                                  : "O aço não mente, viajante. Veja o que tenho na forja.";
        dlg_n = 1;
        break;
    case 1:   /* Ingrid */
        dlg_lines[0] = k % 2 ? "Uma poção na hora certa salva vidas. Leve algumas antes de sair da vila."
                             : (CAPES ? "Bem-vindo ao armazém de Pedrafria! Poções, capas e o que mais precisar."
                                      : "Bem-vindo ao armazém de Pedrafria! Poções, roupas e o que mais precisar.");
        dlg_n = 1;
        break;
    case 2:   /* Helga */
        dlg_lines[0] = "Bem-vindo à Taverna do Javali Dourado! Hidromel, ensopado e cama quente.";
        if (k % 3 == 1 && !chests[1].opened)
            dlg_lines[1] = "Ouvi de um caçador que há um baú escondido perto do lago, a sudeste.";
        else if (k % 3 == 2) dlg_lines[1] = "Bjorn bebe aqui toda noite. Diz que já viu um draugr de perto... duvido!";
        else dlg_lines[1] = quest >= 5 ? "Hoje a bebida é por conta da casa para quem salvou a vila! Quase..."
                                       : "Dizem que os mortos andam em Valdrun. Tome um hidromel antes de ir.";
        dlg_n = 2;
        break;
    case 3:   /* Sven */
        if (quest < 2) dlg_lines[0] = "Os lobos levaram duas ovelhas minhas. Se Bjorn pediu ajuda, é sério.";
        else dlg_lines[0] = k % 2 ? "Esta terra é dura, mas é nossa. A cevada foi boa este ano."
                                  : "Desde que você caçou aqueles lobos, minhas ovelhas dormem em paz.";
        dlg_n = 1;
        break;
    case 4:   /* Astrid */
        if (quest >= 3 && quest < 5)
            dlg_lines[0] = "Minha avó dizia que o amuleto de Valdrun mantinha os mortos dormindo.";
        else dlg_lines[0] = k % 2 ? "Já provou o ensopado da Helga? É o melhor de todo o norte."
                                  : "Bjorn é o mais velho da vila. Ele lembra até dos tempos de Valdrun.";
        dlg_n = 1;
        break;
    default:  /* Torvald */
        if (quest >= 5) dlg_lines[0] = "Os mortos voltaram a dormir. Pedrafria lhe deve muito.";
        else dlg_lines[0] = k % 2 ? "Se ouvir uivos à noite, tranque a porta. Os lobos estão mais ousados."
                                  : "Fique atento, viajante. Eu vigio a estrada e a mata.";
        dlg_n = 1;
        break;
    }
    dialog_start(v->shop ? 20 + v->shop : 0);
}

static void update_cloth(float dt)
{
    V3 anc[ANC_COUNT];
    int i;
    if (state != ST_TITLE) {
        skin_anchors(hero_model(), &pl_sa, v3(pl.x, pl.y, pl.z), pl.yaw, corpo_escala(hero_corpo), anc);
        if (equipped[EQ_CAPE] >= 0) cloth_update(&pl_cloth, anc, pl.yaw, 1.0f, dt, gtime);
        if (hero_flap()) flap_update(&pl_flap, anc, pl.yaw, dt);
    }
    if (!CAPES) return;
    if (dist2d(pl.x, pl.z, npc_x, npc_z) < 40.0f || state == ST_TITLE) {
        skin_anchors(&skin_hero_m, &npc_sa, v3(npc_x, world_height(npc_x, npc_z), npc_z), npc_yaw, 1.0f, anc);
        cloth_update(&npc_cloth, anc, npc_yaw, 1.0f, dt, gtime + 3.0f);
    } else cloth_reset(&npc_cloth);
    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float sc = e->boss ? 1.3f : 1.0f;
        if (e->type != EN_DRAUGR) continue;
        if ((!e->alive && e->dead_t > CORPSE_T) || dist2d(pl.x, pl.z, e->x, e->z) > 40.0f) { cloth_reset(&e->cloth); continue; }
        skin_anchors(&skin_draugr, &e->sa, v3(e->x, e->y, e->z), e->yaw, sc, anc);
        cloth_update(&e->cloth, anc, e->yaw, sc, dt, gtime + (float)i);
    }
}

/* andar, trotar, correr, disparar: de maos livres ou com escudo, com o arco (mesmas pernas, a mao esquerda o leva) e com a arma nas duas maos */
static const unsigned char passadas[4][4] = { { CLIP_WALK, CLIP_JOG, CLIP_RUN, CLIP_SPRINT }, { CLIP_BW_WALK, CLIP_BW_JOG, CLIP_BW_RUN, CLIP_BW_SPRINT },
                                           { CLIP_TW_WALK, CLIP_TW_JOG, CLIP_TW_RUN, CLIP_TW_SPRINT }, { CLIP_SH_WALK, CLIP_SH_JOG, CLIP_SH_RUN, CLIP_SH_SPRINT } };
static int marcha_do_clipe(int clip)                /* 0..3, ou -1 se nao for um deles */
{
    int k;
    for (k = 0; k < 16; k++) if (passadas[k >> 2][k & 3] == clip) return k & 3;
    return -1;
}

/* o barulho do passo sai quando o pe do clipe encosta no chao */
static void som_dos_passos(float dt)
{
    static const float pisa[4] = { 0.0f, 0.23f, 0.25f, 0.24f };      /* fase do ciclo em que o pe esquerdo pisa; o direito, meia volta depois */
    static float antes, desde;
    static int n, tinha;
    int g = marcha_do_clipe(pl_sa.clip), veio = tinha;
    float f, a, b;
    desde += dt; tinha = g >= 0;
    if (g < 0) return;
    f = pl_sa.t / skin_clip_len(hero_model(), pl_sa.clip);
    a = antes - pisa[g]; a -= floorf(a); b = f - pisa[g]; b -= floorf(b);
    antes = f;
    if (!veio || state != ST_PLAY || !pl.onground || pl.y <= W_WATER - 0.2f || pl_sa.legs_w > 0.5f || desde < 0.17f) return;
    if (a - b > 0.5f || (a < 0.5f && b >= 0.5f && b < 0.8f)) { desde = 0.0f; audio_sfx(SFX_PASSO1 + (n++ & 3), pl.sprinting ? 55 : 38, 0); }
}

/* o corpo acompanha a corrida: joga-se para a frente ao arrancar, segura para tras ao parar e cai para dentro nas curvas. E uma mola, entao
   passa um pouco do ponto e volta. vale: 0 quando outro movimento manda no corpo */
static void corpo_balanca(SkinAnim *a, Balanco *b, float vel, float yaw, int vale, float dt)
{
    float frente = 0.0f, lado = 0.0f;
    if (dt < 1e-4f) return;
    b->segue += (vel - b->segue) * clampf(dt / 0.32f, 0.0f, 1.0f);
    b->gira += (clampf(wrap_angle(yaw - b->yaw) / dt, -5.0f, 5.0f) - b->gira) * clampf(8.0f * dt, 0.0f, 1.0f);
    b->yaw = yaw;
    if (vale) {
        frente = clampf((vel - b->segue) * 0.028f, -0.10f, 0.12f);      /* (pouco: a corrida e a disparada ja vem inclinadas) */
        lado = clampf(-vel * b->gira * 0.0065f, -0.14f, 0.14f);      /* + = para a direita */
    }
    b->vi += ((frente - a->incl) * 150.0f - b->vi * 18.0f) * dt; a->incl += b->vi * dt;
    b->vt += ((lado - a->tomba) * 110.0f - b->vt * 17.0f) * dt; a->tomba += b->vt * dt;
    if (frente == 0.0f && fabsf(a->incl) < 0.002f && fabsf(b->vi) < 0.02f) a->incl = b->vi = 0.0f;
    if (fabsf(lado) < 0.002f && fabsf(a->tomba) < 0.002f && fabsf(b->vt) < 0.02f) a->tomba = b->vt = 0.0f;
}

static void animate(float dt)
{
    static float calmo;                              /* segundos sem perigo (inimigo atento por perto, tiro, sacar o arco, pancada) */
    static float freia;                              /* com o arco, acabou de parar de correr: firma os pes em guarda antes de descansar */
    static float parado;                             /* segundos de pe, sem perigo */
    int i;
    /* heroi */
    if (fighting() || pl.aim_t > 0.0f || pl.shot_t > 0.0f || pl.bow_t > 0.0f || pl.flinch_t > 0.0f || enemy_near(26.0f)) calmo = 0.0f;
    else calmo += dt;
    if (freia > 0.0f) freia -= dt;
    parado = pl.empurra || calmo < 2.2f ? 0.0f : parado + dt;
    if (state == ST_DEAD) {
        if (pl_sa.clip != CLIP_DEATH) skin_play(&pl_sa, CLIP_DEATH, 1, 1.0f);
    } else if (state == ST_CREATE) {
        int c = CLIP_RIDLE;
#ifdef HOST_BUILD
        if (getenv("CRIACLIP")) c = atoi(getenv("CRIACLIP"));      /* teste */
#endif
        skin_play(&pl_sa, c, 0, 1.0f);
    } else if (state == ST_EQUIP) {                  /* no menu, com a arma da vez na mao */
        skin_play(&pl_sa, pl.bow_mode ? CLIP_BW_RELAX : duas_maos() ? CLIP_TW_RELAX : CLIP_IDLE, 0, 1.0f);
    } else if (pl.atk_t > 0.0f || pl.cast_t > 0.0f || pl.draw_t > 0.0f || pl.bow_t > 0.0f || pl.dodge_t > 0.0f || pl.stun_t > 0.0f || pl.parry_t > 0.0f) {
        /* clipe ja iniciado no golpe / ao sacar ou guardar / na esquiva / ao levar uma pancada forte */
    } else if (pl.aim_t > 0.0f) {
        /* puxa a corda (vindo do tiro: pega outra flecha) e segura mirando */
        if (pl_sa.clip != CLIP_BOW_LOAD && pl_sa.clip != CLIP_BOW_AIM) skin_play(&pl_sa, CLIP_BOW_LOAD, 1, 1.0f);
        else if (pl_sa.clip == CLIP_BOW_LOAD && skin_finished(&pl_sa, hero_model())) skin_play(&pl_sa, CLIP_BOW_AIM, 0, 1.0f);
    } else if (pl.shot_t > 0.0f) {
        /* soltando a flecha (clipe iniciado no tiro) */
    } else if (pl.blocking) {
        if (pl.ghit_t <= 0.0f && pl_sa.clip != guard_clip(0)) { skin_play(&pl_sa, guard_clip(0), 0, 1.0f); skin_fade(&pl_sa, 0.10f); }
    } else if (pl.flinch_t > 0.0f) {
    } else if (!pl.onground && (pl.jumped || pl.air_t > 0.35f)) {
        /* no ar: impulso e depois queda */
        if (pl_sa.clip == com_duas(CLIP_JUMP) && !skin_finished(&pl_sa, hero_model())) {}
        else skin_play(&pl_sa, com_duas(CLIP_FALL), 0, 1.0f);
    } else if (pl.land_t > 0.0f && pl.move < 0.3f) {
        if (pl_sa.clip != com_duas(CLIP_LAND)) skin_play(&pl_sa, com_duas(CLIP_LAND), 1, nas_duas() ? 1.0f : 2.2f);
    } else if (state == ST_CUT && pl.move > 0.15f) skin_play_sync(&pl_sa, hero_model(), CLIP_WALK, clampf(pl.spd / passo_nat[0], 0.7f, 1.45f));      /* a passos largos: 2,3 m/s */
    else if (state == ST_PLAY && pl.spd > (pl.empurra ? 0.35f : 4.0f) && !(lock_t >= 0 && en[lock_t].alive)) {
        /* o ritmo do clipe acompanha a velocidade, para os pes nao patinarem */
        int era = pl_sa.clip, g = pl.marcha;
        if (pl.empurra && g > 1) g = pl.vel < 2.8f ? 1 : pl.vel < 6.2f ? 2 : g;      /* arrancando, a passada cresce junto com a velocidade */
        skin_play_sync(&pl_sa, hero_model(), passadas[bow_hand() ? 1 : nas_duas() ? 2 : pl.drawn && !unarmed() ? 3 : 0][g], clampf(pl.spd / passo_nat[g], 0.70f, 1.50f));
        if (pl_sa.clip != era) skin_fade(&pl_sa, era == CLIP_TW_RELAX ? 0.34f : 0.18f);      /* do ombro para a frente do corpo leva mais tempo */
        freia = pl.spd > 3.0f ? 0.45f : 0.0f;
        if (marcha_do_clipe(era) < 0) pl_sa.t = 0.30f * skin_clip_len(hero_model(), pl_sa.clip);      /* o primeiro passo: a perna de tras ja vem subindo */
    } else if (bow_hand()) {                         /* parado com o arco: em guarda no perigo; passado ele, descansa com a mao na cintura */
        int c = calmo > 1.0f && freia <= 0.0f ? CLIP_BW_RELAX : CLIP_BW_IDLE, d = pl_sa.clip == CLIP_BW_RELAX || pl_sa.clip == CLIP_BW_IDLE;
        if (c != pl_sa.clip) { skin_play(&pl_sa, c, 0, 1.0f); skin_fade(&pl_sa, d ? 0.45f : c == CLIP_BW_RELAX ? 0.36f : 0.22f); }
        else skin_play(&pl_sa, c, 0, 1.0f);
    } else {
        /* de pe: em guarda no perigo; passado ele, com a arma baixa ao lado da perna e, sem escudo, depois de um tempo parado, apoiada no ombro */
        int era = pl_sa.clip, em_paz = calmo > 2.2f, c;
        c = !pl.drawn ? CLIP_RIDLE : unarmed() ? CLIP_UIDLE : !duas_maos() ? em_paz ? CLIP_SH_STAND : CLIP_IDLE :
            !em_paz ? CLIP_TW_IDLE : parado > 7.0f ? CLIP_TW_RELAX : CLIP_TW_STAND;
        skin_play(&pl_sa, c, 0, 1.0f);
        if (c != era) skin_fade(&pl_sa, c == CLIP_TW_RELAX ? 0.60f : c == CLIP_TW_STAND || c == CLIP_SH_STAND || era == CLIP_TW_RELAX ? 0.30f : 0.18f);
    }
    /* com o alvo fixado o heroi fica de frente para o inimigo: tronco em guarda e pernas no sentido do passo */
    {
        int walking = state == ST_PLAY && pl.onground && pl.spd > 0.25f && !pl.sprinting && pl.land_t <= 0.0f;
        int busy = pl.atk_t > 0.0f || pl.cast_t > 0.0f || pl.blocking || pl.draw_t > 0.0f || pl.bow_t > 0.0f || pl.aim_t > 0.0f ||
                   pl.shot_t > 0.0f || pl.flinch_t > 0.0f || pl.parry_t > 0.0f;
        int locked = lock_t >= 0 && en[lock_t].alive;
        float want = 0.0f;
        if (walking && state != ST_DEAD && (busy || locked) && pl.dodge_t <= 0.0f && pl.stun_t <= 0.0f) {
            int lc = CLIP_SFWD;
            float nat = 1.4f;                        /* velocidade natural do clipe (m/s) */
            float f = pl.mfwd, rr = pl.mright;
            if (f < -0.5f) { lc = CLIP_SBACK; nat = 1.25f; }
            else if (f < 0.6f) { lc = rr > 0.0f ? CLIP_SRIGHT : CLIP_SLEFT; nat = 2.0f; }
            skin_play_sync(&pl_legs, hero_model(), lc, pl.spd / nat);
            want = 1.0f;
        }
        if (state == ST_CREATE) { skin_play(&pl_legs, CLIP_BW_RELAX, 0, 1.0f); want = pl_sa.legs_w = 1.0f; }      /* no criador, de pe com calma: pernas do descanso com o arco */
        if (pl.dodge_t > 0.0f || pl.stun_t > 0.0f) pl_sa.legs_w *= 0.4f;
        pl_sa.legs_w += (want - pl_sa.legs_w) * clampf(9.0f * dt, 0.0f, 1.0f);
        if (pl_sa.legs_w < 0.01f && want == 0.0f) pl_sa.legs_w = 0.0f;
        skin_update(&pl_legs, hero_model(), dt);
    }
    {   /* a mao esquerda no cabo da arma; solta andando e correndo, de pe com calma, no rolamento, na magia, sacando, no chao */
        int c = pl_sa.clip, solta = c == CLIP_ROLL || c == CLIP_CAST || c == CLIP_DOWN || c == CLIP_DEATH || pl.draw_t > 0.0f || pl.bow_t > 0.0f ||
                                     c == CLIP_TW_STAND || marcha_do_clipe(c) >= 0;
        pl_sa.duas = clampf(pl_sa.duas + ((state == ST_EQUIP ? c == CLIP_TW_RELAX : nas_duas() && !solta) ? 8.0f : -10.0f) * dt, 0.0f, 1.0f);
    }
    {   /* machado nas duas maos: na volta da esquerda para a direita o cabo roda nas maos e o fio vai na frente */
        float g = 0.0f, d;
        if (pl.atk_t > 0.0f && pl.atk_id == AT_TH2 && equipped[EQ_WEAPON] == IT_AXE) {
            float u = pl.atk_el / GIRA_DT;
            int k = (int)u;
            if (k >= 0 && k < GIRA_N - 1) g = ((float)gira_th2[k] + (float)(gira_th2[k + 1] - gira_th2[k]) * (u - (float)k)) * (PI_F / 180.0f);
        }
        d = g - pl_sa.gira;
        pl_sa.gira = pl_sa.gira + clampf(d, -24.0f * dt, 24.0f * dt);
        if (g == 0.0f && fabsf(pl_sa.gira) < 0.01f) pl_sa.gira = 0.0f;
    }
    skin_update(&pl_sa, hero_model(), pl.stop_t > 0.0f ? dt * 0.06f : dt);
    som_dos_passos(dt);
    corpo_balanca(&pl_sa, &pl.bal, pl.vel, pl.yaw, state == ST_PLAY && pl.onground && lock_t < 0 && !pl.blocking && pl.atk_t <= 0.0f && pl.dodge_t <= 0.0f &&
                  pl.stun_t <= 0.0f && pl.aim_t <= 0.0f && pl.shot_t <= 0.0f && pl.cast_t <= 0.0f && pl.flinch_t <= 0.0f, dt);
    if (state == ST_PLAY) {                      /* golpe e esquiva mandam no instante do clipe */
        if (pl.atk_t > 0.0f) pl_sa.t = pl.atk_el;
        else if (pl.dodge_t > 0.0f) pl_sa.t = pl.dodge_el;
    }

    {
        /* Bjorn: acena quando o jogador chega e conversa com gestos */
        static float npc_greet_t, npc_greet_cd;
        static int npc_near;
        int near_now = dist2d(pl.x, pl.z, npc_x, npc_z) < 5.0f && state == ST_PLAY;
        if (npc_greet_cd > 0.0f) npc_greet_cd -= dt;
        if (near_now && !npc_near && npc_greet_cd <= 0.0f) {
            npc_greet_t = GREET_TIME; npc_greet_cd = 40.0f;
            skin_play(&npc_sa, CLIP_GREET, 1, 1.0f);
        }
        npc_near = near_now;
        if (npc_greet_t > 0.0f) npc_greet_t -= dt;
        else skin_play(&npc_sa, state == ST_DIALOG && dlg_who < 0 ? CLIP_CHAT : CLIP_FOLD, 0, 1.0f);
    }
    skin_update(&npc_sa, &skin_hero_m, dt);
    mouth_step(&npc_talk_t, &npc_mouth_t, &npc_mouth_tg, &npc_sa.jaw, 0, dt);

    for (i = 0; i < n_en; i++) {
        Enemy *e = &en[i];
        float edx = e->x - pl.x, edz = e->z - pl.z, ed2 = edx * edx + edz * edz;
        if (ed2 > 70.0f * 70.0f) continue;
        const SkinModel *em = enemy_model(e);
        int legs = 0;
        if (e->alive) {
            if (e->stun_t > 0.0f || e->atk || e->hop_t > 0.0f) {          /* clipe ja iniciado */
            } else if (e->type == EN_BANDIT) {
                float dp = dist2d(pl.x, pl.z, e->x, e->z), vx = e->x - e->ox, vz = e->z - e->oz, v = dt > 1e-4f ? sqrtf(vx * vx + vz * vz) / dt : e->vel, ritmo;
                int trota;
                e->ox = e->x; e->oz = e->z;
                if (v < 9.0f) e->vel += (v - e->vel) * clampf(8.0f * dt, 0.0f, 1.0f);
                trota = e->vel < 4.5f; ritmo = clampf(e->vel / passo_nat[trota ? 1 : 2], 0.70f, 1.45f);      /* o passo acompanha a velocidade de verdade */
                if (e->aim_t > 0.0f) {
                    if (e->sa.clip != CLIP_BOW_LOAD && e->sa.clip != CLIP_BOW_AIM) skin_play(&e->sa, CLIP_BOW_LOAD, 1, 1.0f);
                    else if (e->sa.clip == CLIP_BOW_LOAD && skin_finished(&e->sa, em)) skin_play(&e->sa, CLIP_BOW_AIM, 0, 1.0f);
                }
                else if (e->shot_t > 0.0f) { /* soltando a flecha */ }
                else if (e->bow_t > 0.0f) { /* tirando o arco das costas */ }
                else if (e->look == 1 && e->bow_k > 0.5f) {                        /* arco na mao */
                    if (e->move > 0.5f) skin_play_sync(&e->sa, em, trota ? CLIP_BW_JOG : CLIP_BW_RUN, ritmo);
                    else skin_play(&e->sa, CLIP_BW_IDLE, 0, 1.0f);
                    if (e->move > 0.05f && e->move <= 0.5f) { legs = 1; skin_play_sync(&en_legs[i], em, CLIP_SBACK, 1.0f); }      /* recuando */
                } else if (e->move > 0.5f) skin_play_sync(&e->sa, em, CLIP_DG_RUN, clampf(e->vel / passo_adaga, 0.70f, 1.45f));
                else if (e->aggro && dp < 7.0f && !(e->look == 1 && dp > 4.5f)) {      /* em guarda; rodeando, as pernas andam de lado */
                    skin_play(&e->sa, CLIP_DG_IDLE, 0, 1.0f);
                    if (e->move > 0.05f) { legs = 1; skin_play_sync(&en_legs[i], em, e->orbit > 0.0f ? CLIP_SRIGHT : CLIP_SLEFT, 0.65f); }
                } else if (e->move > 0.05f) skin_play_sync(&e->sa, em, CLIP_WALK, clampf(e->vel / passo_nat[0], 0.70f, 1.45f));
                else skin_play(&e->sa, CLIP_IDLE, 0, 1.0f);
            } else if (kinds[e->type].beast) {
                const float *pn = passada[e->type];
                int era = e->sa.clip;
                if (e->atk_anim > 0.0f) {
                    if (e->sa.clip != CLIP_ATTACK) skin_play(&e->sa, CLIP_ATTACK, 1, skin_clip_len(em, CLIP_ATTACK) / kinds[e->type].atk_len);
                } else {
                    if (e->galope ? e->vel < pn[0] * 1.6f : e->vel > pn[0] * 2.1f) e->galope = !e->galope;
                    if (e->galope) skin_play_sync(&e->sa, em, CLIP_RUN, clampf(e->vel / pn[1], 0.75f, 2.3f));
                    else if (e->vel > (era == CLIP_WALK ? 0.12f : 0.30f)) skin_play_sync(&e->sa, em, CLIP_WALK, clampf(e->vel / pn[0], 0.6f, 2.2f));
                    else if (is_animal(e->type) && e->graze_t > 0.0f) skin_play(&e->sa, CLIP_TALK, 0, 0.85f);   /* pastando/comendo */
                    else skin_play(&e->sa, CLIP_IDLE, 0, 1.0f);
                    if (e->sa.clip != era) skin_fade(&e->sa, 0.24f);
                }
            } else if (e->rise > 0.0f || e->leap > 0.0f || e->slam > 0.0f) {      /* clipe ja iniciado */
            } else if (e->move > 0.5f) skin_play(&e->sa, CLIP_WALK, 0, e->boss ? (e->rage ? 1.75f : 1.4f) : 1.55f);
            else if (e->move > 0.05f) skin_play(&e->sa, CLIP_WALK, 0, 0.9f);
            else skin_play(&e->sa, CLIP_IDLE, 0, 1.0f);
        }
        if (e->type == EN_BANDIT) {
            corpo_balanca(&e->sa, &e->bal, e->vel, e->yaw, e->alive && e->move > 0.5f && !e->atk && e->stun_t <= 0.0f && e->aim_t <= 0.0f && e->shot_t <= 0.0f, dt);
            e->sa.legs = &en_legs[i];
            e->sa.legs_w += ((float)legs - e->sa.legs_w) * clampf(9.0f * dt, 0.0f, 1.0f);
            if (e->sa.legs_w < 0.01f) e->sa.legs_w = 0.0f;
            else skin_update(&en_legs[i], em, dt);
        }
        {   /* calmo e alem do alcance de desenho (>52 m): meia taxa com dt dobrado;
               quem esta na tela anima todo quadro (a 28-52 m a pose repetida a
               15 Hz se via na neblina -- animal "meio travado") */
            int longe = e->alive && ed2 > 52.0f * 52.0f && !e->aggro && !e->atk && e->move <= 0.5f &&
                        e->hurt <= 0.0f && e->stun_t <= 0.0f && e->stop_t <= 0.0f && e->atk_anim <= 0.0f;
            if (!longe) skin_update(&e->sa, em, e->alive && e->stop_t > 0.0f ? dt * 0.06f : dt);
            else if (((anim_frame + (unsigned)i) & 1u) == 0) skin_update(&e->sa, em, dt * 2.0f);
        }
        if (e->alive && e->atk) e->sa.t = e->atk_el;
    }
#ifdef HOST_BUILD
    {   /* BICHO=tipo,clipe,distancia,velocidade[,clipe de antes,mistura]: um bicho parado na frente do heroi repetindo o clipe (fotos das
           animacoes; CAMEN poe a camera) */
        const char *cs = getenv("BICHO");
        static int posto;
        float v[6] = { 0, 0, 4.0f, 1.0f, -1.0f, 1.0f };
        extern int host_frame;
        if (cs && state == ST_PLAY && host_frame > 30) {
            Enemy *e = &en[0];
            sscanf(cs, "%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]);
            if (!posto) {
                for (i = 0; i < n_en; i++) if (en[i].type == (int)v[0]) en[i].alive = 0;
                e->type = (int)v[0]; e->fl = 0; e->boss = 0; e->maxhp = 100.0f; enemy_fresh(e);
                skin_init(&e->sa, v[1] >= 0.0f ? (int)v[1] : 0); posto = 1;
            }
            if (posto == 1 || v[1] >= 0.0f) { e->x = e->homex = e->wx = pl.x + sinf(pl.yaw) * v[2]; e->z = e->homez = e->wz = pl.z + cosf(pl.yaw) * v[2]; e->y = world_height(e->x, e->z); }
            posto = 2;
            if (v[1] >= 0.0f) {                                    /* clipe < 0: solto, com o comportamento do jogo */
            e->yaw = 0.0f; e->aggro = 0; e->alive = 1; e->hp = 100.0f; e->move = 0.0f; e->atk_anim = 0.0f; e->stun_t = 0.0f;
            {
                static float tt;
                const SkinModel *em = enemy_model(e);
                float len = (float)em->clips[(int)v[1]].nframes / em->clips[(int)v[1]].fps;
                tt += dt * v[3];
                if (v[4] >= 0.0f) { e->sa.prev = (int)v[4]; e->sa.prev_t = 0.0f; }
                e->sa.clip = (int)v[1]; e->sa.blend = v[4] >= 0.0f ? v[5] : 1.0f; e->sa.speed = 1.0f; e->sa.t = em->clips[(int)v[1]].loop ? fmodf(tt, len) : fminf(tt, len);
            }
            }
        }
    }
#endif
}

/* cutscene de chegada (sem dialogos nem vozes): heroi vem pela estrada do sul, entra em Pedrafria e o jogo comeca.
   No fim natural nao ha corte: a camera desliza ate o ombro (a mesma posicao do
   gameplay, ver o plano final em game_render) e o jogador assume daquela vista,
   parado onde a cena o deixou. Pulando, o jogo comeca do ponto inicial normal. */
#define CUT_LEN 18.0f
static void cutscene_end(int natural)
{
    if (!natural) {
        pl.x = START_X; pl.z = START_Z; pl.y = world_height(pl.x, pl.z);
        pl.yaw = 0.0f;
        cam_yaw = 0.0f; cam_dist_now = 3.4f;
    } else {
        /* mesma camera do primeiro quadro de jogo: sem salto de posicao, angulo
           nem distancia (cam_dist_now ja no valor que o gameplay vai pedir) */
        cam_yaw = pl.yaw;
        cam_dist_now = cam_mode ? cam_dist : 1.85f;
        cam_lx = cam_lz = cam_cai = 0.0f;
    }
    pl.move = 0.0f; pl.spd = 0.0f;
    cam_pitch = 0.2f;
    notice_show("PEDRAFRIA");
    cur_place = 0;
    state = ST_PLAY;
}
static void cutscene_start(void)
{
    float dx, dz;
#ifdef HOST_BUILD
    if (getenv("SEMCUT")) { cutscene_end(0); return; }     /* testes: direto para o jogo */
#endif
    cut_t = 0.0f;
    road_at(0, 45.0f, &pl.x, &pl.z, &dx, &dz);
    pl.y = world_height(pl.x, pl.z);
    pl.yaw = atan2f(-dx, -dz);          /* a estrada 0 sai da vila: ele vem no sentido contrario */
    pl.spd = 34.0f / 15.0f; pl.move = pl.spd / 5.2f;   /* ja entra andando, como na versao aprovada */
    state = ST_CUT;
}
static void cutscene_update(unsigned pressed, float dt)
{
    float s, dx, dz;
    if (pressed & (BTN_START | BTN_CROSS)) { cutscene_end(0); return; }
    cut_t += dt;
    if (cut_t >= CUT_LEN) { cutscene_end(1); return; }
    {   /* anda 34 m em 15 s em velocidade constante e fica 3 s olhando a vila,
           como na versao aprovada. A posicao e a direcao sao suavizadas ao longo
           da estrada: o eixo dela e feito de trechos retos de ~2,5 m e a direcao
           de cada trecho muda de repente, o que girava o corpo e a camera de uma
           vez a cada ~1 s no plano distante dos primeiros segundos (os "cortes"
           que o Antonio viu). Amostrar a estrada um pouco antes e depois e tirar
           a media mantem a caminhada continua, sem saltos. */
        const float V = 34.0f / 15.0f;
        float x0, z0, x1, z1, xa, za, xb, zb;
        s = 45.0f - (cut_t < 15.0f ? cut_t : 15.0f) * V;
        road_at(0, s - 1.2f, &x0, &z0, &dx, &dz);
        road_at(0, s, &pl.x, &pl.z, &dx, &dz);
        road_at(0, s + 1.2f, &x1, &z1, &dx, &dz);
        pl.x = 0.25f * x0 + 0.5f * pl.x + 0.25f * x1;
        pl.z = 0.25f * z0 + 0.5f * pl.z + 0.25f * z1;
        road_at(0, s - 3.0f, &xa, &za, &dx, &dz);   /* para onde ele vai */
        road_at(0, s + 3.0f, &xb, &zb, &dx, &dz);   /* de onde ele vem */
        pl.yaw = atan2f(xa - xb, za - zb);
        pl.y = world_height(pl.x, pl.z);
        pl.spd = cut_t < 15.0f ? V : 0.0f;
        pl.move = pl.spd / 5.2f;        /* mesma relacao velocidade/animacao do jogo */
    }
    villagers_update(dt);
    update_projectiles(dt);
}

#include "telas.h"      /* HUD, menus e telas */

/* trabalho de fundo (ver plat_fundo): malhas dos personagens que estao chegando perto e o terreno que falta. Cada tarefa so comeca se couber no
   que sobra do quadro; depois de uns quadros esperando sem caber, uma vai assim mesmo */
static void jogo_fundo(void)
{
    static float c_vil = 4.0f, antes_x, antes_z;
    static int espera;                    /* ha quantos quadros tem personagem esperando */
    int i, n = 0;
#ifdef HOST_BUILD
    double h0 = prof_now();
#else
    unsigned int h0 = plat_cycles();
#endif
    if (dist2d(pl.x, pl.z, antes_x, antes_z) > 40.0f) for (i = 0; i < 400 && villagers_stream(1); i++) {}      /* salto (viagem, acordar, carregar): todos de uma vez, como o chao */
    antes_x = pl.x; antes_z = pl.z;
    if (state != ST_MAPA) {
        unsigned int t0 = plat_cycles();
        int ja = vil_perto < 34.0f || (vil_falta & 4) || espera > (vil_falta & 2 ? 8 : 45);      /* mesmo sem caber */
        vil_falta = 0; vil_perto = 999.0f;
        n = villagers_stream(plat_sobra() >= c_vil || ja);
        espera = n || !vil_falta ? 0 : espera + 1;
        if (n) {
            float t = plat_custo(t0, 3.0f);
#ifdef HOST_BUILD
            if (getenv("FUNDOSTAT")) fprintf(stderr, "TAREFA c_vil %.4f\n", (prof_now() - h0) * 1e3);
#endif
            c_vil = t > c_vil ? t : c_vil + (t - c_vil) * 0.08f;
        }
    }
    for (i = 0; i < 48 && world_fundo(plat_sobra(), i); i++) {}
#ifdef HOST_BUILD
    prof_q[9] = prof_now() - h0;
    prof_ms[9] = prof_ms[9] * 0.9f + 100.0f * (float)prof_q[9];
#else
    prof_q[9] = plat_custo(h0, 0.0f);
    prof_ms[9] = prof_ms[9] * 0.9f + 0.1f * prof_q[9];
#endif
}

void game_update(const Input *in, float dt)
{
    g_dt = dt;
    if (state != ST_PAUSE && state != ST_MAPA) anim_frame++;
#ifdef HOST_BUILD
    if (!getenv("PERFILQ"))
#endif
    pior_mede(dt);
    PROF_MARK(0);
    unsigned pressed = in->buttons & ~prev_buttons;
    int i;
    prev_buttons = in->buttons;
    tela_dt = dt;
    if (state != ST_PAUSE && state != ST_EQUIP && state != ST_MAPA) gtime += dt;      /* na pausa o dia tambem para */
    if (dt > 0.0f) fps_avg = fps_avg * 0.93f + 0.07f * (1.0f / dt);
    if (slow_t > 0.0f) {                              /* camera lenta curta (aparar, esquiva perfeita) */
        slow_t -= dt;
        if (state == ST_PLAY) { dt *= slow_k; g_dt = dt; }
    }
    if (state == ST_DIALOG || state == ST_SHOP) dlg_blend = clampf(dlg_blend + dt / 0.8f, 0.0f, 1.0f);
    else dlg_blend = clampf(dlg_blend - dt / 0.6f, 0.0f, 1.0f);
    shop_blend = clampf(shop_blend + (state == ST_SHOP ? dt : -dt) / 0.9f, 0.0f, 1.0f);
    if (state == ST_DIALOG || state == ST_SHOP) dlg_cam = dlg_who;
    if (dlg_blend > 0.0f) {
        /* ponto entre os olhos do NPC, suavizado para acompanhar a cabeca sem tremer */
        const SkinModel *sm = dlg_cam >= 0 ? vil_model(&vil[dlg_cam]) : &skin_hero_m;
        const SkinAnim *sa = dlg_cam >= 0 ? &vil[dlg_cam].sa : &npc_sa;
        float sx = dlg_cam >= 0 ? vil[dlg_cam].x : npc_x, sz = dlg_cam >= 0 ? vil[dlg_cam].z : npc_z;
        float syaw = dlg_cam >= 0 ? vil[dlg_cam].yaw : npc_yaw;
        V3 o = v3(sx, world_height(sx, sz), sz);
        float se = vil_escala(dlg_cam >= 0 ? &vil[dlg_cam] : 0);
        V3 a = skin_anchor(sm, sa, ANC_EYE_R, o, syaw, se);
        V3 b = skin_anchor(sm, sa, ANC_EYE_L, o, syaw, se);
        V3 e = v3scale(v3add(a, b), 0.5f);
        if (!dlg_eye_ok) { dlg_eye = e; dlg_eye_ok = 1; }
        else dlg_eye = v3add(dlg_eye, v3scale(v3sub(e, dlg_eye), clampf(5.0f * dt, 0.0f, 1.0f)));
    } else dlg_eye_ok = 0;
#ifdef HOST_BUILD
    {   /* teste: leva o jogador para perto de um inimigo vivo de tempos em tempos */
        extern int host_frame;
        static unsigned fz = 7u;
        if (getenv("FUZZFIGHT") && state == ST_PLAY && host_frame % 300 == 0 && n_en > 0) {
            int k, tries;
            for (tries = 0; tries < 20; tries++) {
                fz = fz * 1103515245u + 12345u;
                k = (int)((fz >> 8) % (unsigned)n_en);
                if (en[k].alive) { pl.x = en[k].x + 5.0f; pl.z = en[k].z + 3.0f; pl.y = world_height(pl.x, pl.z); break; }
            }
        }
    }
#endif
    plat_where_game = "ANIMACAO";
    if (state != ST_PAUSE && state != ST_MAPA) { animate(dt); update_cloth(dt); }     /* pausa: a cena fica parada atras do menu */
    {   /* musica: chefe > combate (fica 5 s depois da luta) > vila > exploracao */
        static float combat_hold;
        int boss = 0, fight = 0, m;
        for (i = 0; i < n_en; i++) {
            const Enemy *e = &en[i];
            if (!e->alive || !e->aggro || e->foe) continue;
            if (dist2d(e->x, e->z, pl.x, pl.z) > 26.0f) continue;
            fight = 1;
            if (e->boss) boss = 1;
        }
        if (fight && state == ST_PLAY) combat_hold = 5.0f;
        else if (combat_hold > 0.0f) combat_hold -= dt;
        if (state == ST_TITLE || state == ST_CREATE || state == ST_CUT) m = MUS_VILA;
        else if ((boss || cem_st == CS_TREMOR) && state == ST_PLAY) m = MUS_CHEFE;
        else if (combat_hold > 0.0f) m = MUS_COMBATE;
        else m = world_village_dist(pl.x, pl.z) < 90.0f ? MUS_VILA : MUS_EXPLORA;
        audio_music(m);
    }

    if (state != ST_END)   /* a tela de fim cobre os avisos: eles esperam o jogador voltar */
        for (i = 0; i < MAX_MSG; i++) if (msg_t[i] > 0.0f) msg_t[i] -= dt;
    if (notice_t > 0.0f) notice_t -= dt;

    switch (state) {
    case ST_TITLE:
        cam_yaw = wrap_angle(cam_yaw + 0.12f * dt);
        if (save_exists) { if (seta(in, pressed, 0)) titulo_row ^= 1; }
        else titulo_row = 1;
        if ((pressed & BTN_CROSS) && titulo_row == 0) {
            if (game_load()) return;
        } else if (pressed & (BTN_START | BTN_CROSS)) {
            cria_abre(0);
        }
        update_projectiles(dt);
        return;
    case ST_CREATE:
        update_create(in, pressed, dt);
        return;
    case ST_CUT:
        cutscene_update(pressed, dt);
        return;
    case ST_EQUIP:
        update_equip(in, pressed, dt);
        return;
    case ST_PAUSE:
        update_pause(in, pressed, dt);
        return;
    case ST_MAPA:
        update_carta(in, pressed, dt);
        return;
    case ST_VIAGEM:
        update_viagem(dt);
        return;
    case ST_DIALOG:
        if (pressed & (BTN_CROSS | BTN_CIRCLE)) {
            dlg_i++;
            if (dlg_i >= dlg_n) dialog_finished();
            else talk_begin(dlg_lines[dlg_i]);
        }
        if (dlg_who < 0) npc_yaw = turn_to(npc_yaw, atan2f(pl.x - npc_x, pl.z - npc_z), 4.0f * dt);
        villagers_update(dt);
        update_projectiles(dt);
        return;
    case ST_SHOP:
        update_shop(in, pressed, dt);
        villagers_update(dt);
        update_projectiles(dt);
        return;
    case ST_DEAD:
        update_projectiles(dt);
        plat_where_game = "INIMIGOS";
        update_enemies(dt);
        plat_where_game = "JOGO";
        dead_el += dt;
        if (dead_el > 1.6f && (pressed & (BTN_CROSS | BTN_START))) {   /* antes disso o X ainda e a esquiva que nao deu tempo */
            reset_player();
            for (i = 0; i < n_en; i++) {
                en[i].aggro = 0;
                if (en[i].alive) en[i].hp = en[i].maxhp;
            }
            state = ST_PLAY;
            msg_push("Você desperta na vila");
        }
        return;
    case ST_END:
        if (pressed & (BTN_CROSS | BTN_START)) { state = ST_PLAY; }
        return;
    default: break;
    }

    if (pressed & BTN_START) { open_pause(); return; }
    if (pressed & BTN_SELECT) { carta_abre(); return; }

#ifdef HOST_BUILD
    extern int host_frame;
    if (getenv("ROBO") && (atoi(getenv("ROBO")) < 2 || host_frame < atoi(getenv("ROBO")))) {
        /* teste (host/roteiro_missao.txt): nao morre e golpeia sempre o inimigo mais perto; ROBO=n para no quadro n */
        float d, bd = 5.0f;
        pl.hp = pl.maxhp;
        for (i = 0; i < n_en; i++)
            if (en[i].alive && (d = dist2d(pl.x, pl.z, en[i].x, en[i].z)) < bd) { bd = d; pl.yaw = atan2f(en[i].x - pl.x, en[i].z - pl.z); }
    }
#endif
    plat_where_game = "JOGADOR";
    { float ox = pl.x, oz = pl.z; escala = preso.fase == 2; barrou = 0; update_player(in, pressed, dt); escala = 0; preso_confere(ox, oz, stk_len, dt); }
#ifdef HOST_BUILD
    if (getenv("PLPOS") && host_frame % atoi(getenv("PLPOS")) == 0) fprintf(stderr, "heroi %d: %.2f %.2f altura %.2f normal %.2f preso %d %.1f\n", host_frame, pl.x, pl.z, pl.y, world_normal(pl.x, pl.z).y, preso.fase, preso.t);
#endif
    if (state != ST_PLAY) return;

    {   /* entrou numa vila (ou no cemiterio): mostra o nome */
        int pp = world_place_at(pl.x, pl.z);
        if (pp != cur_place) { if (pp >= 0) notice_show(world_place_name(pp)); cur_place = pp; }
        lugares_descobre();
    }
    villagers_update(dt);
    if ((pressed & BTN_CROSS) && !cross_dodge) {
        int c = near_chest(), v = near_villager();
        if (near_camp_chest() >= 0) { open_camp_chest(near_camp_chest()); return; }
        if (near_npc()) { talk_npc(); return; }
        if (v >= 0) { talk_villager(v); return; }
        if (c >= 0) open_chest(c);
        else if (near_axe()) {
            float sx, sz;
            world_quest_site(SQ_MACHADO, &sx, &sz);
            sq_state[SQ_MACHADO] = 2; sq_count[SQ_MACHADO] = 1;
            notice_show("MACHADO ENCONTRADO! LEVE A ERIK");
            spawn_particles(v3(sx, world_height(sx, sz) + 0.3f, sz), 8, col(255, 220, 140), 2.0f);
        }
    }
    if (pressed & BTN_CIRCLE) { open_equip(); return; }     /* inventario */

    /* NPC olha para o jogador quando perto */
    if (dist2d(pl.x, pl.z, npc_x, npc_z) < 7.0f)
        npc_yaw = turn_to(npc_yaw, atan2f(pl.x - npc_x, pl.z - npc_z), 3.0f * dt);

    plat_where_game = "INIMIGOS";
    ambient_animals(dt);
    update_enemies(dt);
    night_draugr(dt);
    cemetery_update(dt);
    plat_where_game = "JOGO";
    update_projectiles(dt);
}

/* ------------------------------------------------------------------ */
/* desenho de personagens                                              */
/* ------------------------------------------------------------------ */

/* partes do heroi que devem ficar na VU1: as que aparecem agora e as outras posicoes da arma e do escudo
   equipados (na mao / na bainha / nas costas), para sacar e guardar sem montar de novo */
static unsigned hero_keep(void)
{
    unsigned m = hero_parts() | (1u << HP_LIDS) | (1u << HP_LASHES) | (1u << HP_MOUTH);
    int w = equipped[EQ_WEAPON], sh = equipped[EQ_SHIELD];
    if (equipped[EQ_BOW] >= 0) m |= 1u << HP_ARROW;
    if (w >= 0 && items[w].part) {
        int p = items[w].part;
        m |= (1u << p) | (1u << (HP_SHE_IRON + (p - HP_WPN_IRON)));
        if (p == HP_WPN_IRON) m |= 1u << HP_SCAB_IRON;
        if (p == HP_WPN_STEEL) m |= 1u << HP_SCAB_STEEL;
    }
    if (sh >= 0 && items[sh].part) m |= (1u << items[sh].part) | (1u << (HP_SHB_WOOD + (items[sh].part - HP_SHD_WOOD)));
    return m;
}

/* memoria: o que o heroi nao usa mais sai da VU1 (armaduras trocadas, o outro modelo da criacao) */
static void hero_vu_trim(void)
{
    static unsigned last;
    static const SkinModel *last_m;
    unsigned k = hero_keep();
    const SkinModel *m = hero_model();
    if (state == ST_CREATE || state == ST_TITLE) return;
    if (m == last_m && k == last) return;
    if (last_m && last_m != m) skin_vu_release(last_m, 0);
    skin_vu_release(&skin_hero_m == m ? &skin_hero_f : &skin_hero_m, 0);
    skin_vu_release(m, k);
    last = k; last_m = m;
}

/* ---------- arco, flechas, aljava e adagas ---------- */
static void seg_box(V3 a, V3 b, V3 side, float w, float d, Col c)
{
    M34 m;
    V3 y = v3sub(b, a), x, z;
    float l = sqrtf(v3dot(y, y)), xl;
    if (l < 1e-5f) return;
    y = v3scale(y, 1.0f / l);
    x = v3sub(side, v3scale(y, v3dot(side, y)));
    xl = sqrtf(v3dot(x, x));
    if (xl < 1e-4f) { x = fabsf(y.y) < 0.9f ? v3cross(v3(0, 1, 0), y) : v3cross(v3(1, 0, 0), y); xl = sqrtf(v3dot(x, x)); }
    x = v3scale(x, 1.0f / xl);
    z = v3cross(x, y);
    m.c[0][0] = x.x; m.c[0][1] = x.y; m.c[0][2] = x.z;
    m.c[1][0] = y.x; m.c[1][1] = y.y; m.c[1][2] = y.z;
    m.c[2][0] = z.x; m.c[2][1] = z.y; m.c[2][2] = z.z;
    m.t = a;
    r_mbox(&m, -w, 0.0f, -d, w, l, d, c, 0);
}

/* ponto da pose de ligacao preso ao osso F (skin_bone_frame) */
static V3 fpt(const float *F, float x, float y, float z)
{
    return v3(F[0] * x + F[1] * y + F[2] * z + F[3], F[4] * x + F[5] * y + F[6] * z + F[7],
              F[8] * x + F[9] * y + F[10] * z + F[11]);
}
static V3 fcol(const float *F, int c) { return v3norm(v3(F[c], F[4 + c], F[8 + c])); }

static void draw_arrow_at(V3 tail, V3 dir, int foe)
{
    V3 side = fabsf(dir.y) < 0.9f ? v3norm(v3cross(v3(0, 1, 0), dir)) : v3(1, 0, 0), up2 = v3cross(dir, side);
    V3 tip = v3add(tail, v3scale(dir, 0.74f)), f0 = v3add(tail, v3scale(dir, 0.02f)), f1 = v3add(tail, v3scale(dir, 0.14f));
    Col fe = foe ? col(46, 40, 36) : col(222, 214, 196), fg = foe ? col(92, 34, 26) : col(166, 58, 42);
    seg_box(tail, tip, side, 0.007f, 0.007f, col(156, 116, 72));
    seg_box(tip, v3add(tip, v3scale(dir, 0.065f)), side, 0.017f, 0.004f, col(74, 76, 82));
    seg_box(f0, f1, side, 0.024f, 0.002f, fe);
    seg_box(f0, f1, up2, 0.024f, 0.002f, fg);
}

static void draw_arrows(void)
{
    int i;
    for (i = 0; i < MAX_AR; i++) {
        const Arrow *a = &ar[i];
        V3 d, tail;
        if (!a->active) continue;
        if (r_view_dist(a->p) > 32.0f || !r_sphere_visible(a->p, 0.6f)) continue;
        d = v3norm(a->v);
        tail = v3sub(a->p, v3scale(d, a->stuck ? 0.55f : 0.8f));   /* fincada: a ponta fica enterrada */
        draw_arrow_at(tail, d, a->foe);
    }
}

/* arco, corda, flecha e aljava sao partes do modelo (arco.h), desenhadas junto com o corpo. Os ossos delas nao tem animacao: a cada
   quadro, depois da pose, o jogo escreve aqui onde cada um esta (no espaco do personagem) */
typedef struct {
    int sexo, longo;                 /* corpo da mulher; arco longo */
    float mao, mira;                 /* 0 = nas costas, 1 = na mao esquerda; 0 = como a mao segura, 1 = de pe, virado para a mira */
    float puxa, treme;               /* 1 = corda nos dedos da mao direita; corda vibrando depois do tiro (m) */
    float flecha;                    /* < 0 sem flecha; 0 = saindo da aljava, 1 = na corda */
    float abre;                      /* aljava: graus a mais para fora (roupa de saia larga) */
} ArcoPose;

/* eixos y = up e z = fwd (ajeitado para ficar em esquadro) e a origem */
static void quadro(float *M, V3 g, V3 up, V3 fwd)
{
    V3 x;
    up = v3norm(up);
    fwd = v3norm(v3sub(fwd, v3scale(up, v3dot(fwd, up))));
    x = v3cross(up, fwd);
    M[0] = x.x; M[1] = up.x; M[2] = fwd.x; M[3] = g.x;
    M[4] = x.y; M[5] = up.y; M[6] = fwd.y; M[7] = g.y;
    M[8] = x.z; M[9] = up.z; M[10] = fwd.z; M[11] = g.z;
}
/* o = A * (giro em volta do eixo x do espaco de A, com o ponto (0, y, 0) parado) */
static void gira_x(float *o, const float *A, float y, float a)
{
    float c = cosf(a), s = sinf(a);
    int r;
    for (r = 0; r < 12; r += 4) {
        float b = A[r + 1], d = A[r + 2];
        o[r] = A[r]; o[r + 1] = b * c + d * s; o[r + 2] = d * c - b * s;
        o[r + 3] = A[r + 3] + (b - o[r + 1]) * y;
    }
}

static void arco_pose(const SkinModel *m, const SkinAnim *a, const ArcoPose *p)
{
    float (*B)[12] = skin_bones(m, a);
    const ArcoMed *g = &arco_med[p->longo];
    const float *pu = arco_punho[p->sexo], *ga = arco_gancho[p->sexo], *c = m->anchors[ANC_CAPE_R].p, *J = m->jpos;
    float *A = B[BO_ARCO], *S = B[BO_CORDA], cz = g->cz + p->treme, nz = cz, th = 0.0f, C[12], H[12];
    V3 dir = fpt(B[34], J[102] + ga[0], J[103] + ga[1], J[104] + ga[2]), grip = fpt(B[10], J[30] + pu[0], J[31] + pu[1], J[32] + pu[2]), n;
    /* nas costas: do quadril esquerdo ao ombro direito, a corda rente ao corpo */
    if (p->mao < 1.0f) {
        V3 t = fpt(B[4], c[0] - 0.062f, J[16] + 0.080f, c[2] - 0.016f), b = fpt(B[1], -c[0] + 0.014f, J[4] - 0.050f, c[2] - 0.016f);
        V3 up = v3norm(v3sub(t, b)), f = v3scale(v3add(fcol(B[4], 2), fcol(B[1], 2)), -1.0f);
        f = v3norm(v3sub(f, v3scale(up, v3dot(f, up))));
        quadro(C, v3add(v3scale(v3add(t, b), 0.5f), v3scale(f, -g->cz)), up, f);
    }
    if (p->mao > 0.0f) {             /* na mao: o braco de cima segue o polegar; a frente, os nos dos dedos, virada 50 graus para dentro: */
        quadro(H, grip, fcol(B[10], 2), v3sub(v3scale(fcol(B[10], 0), 0.643f), v3scale(fcol(B[10], 1), 0.766f)));      /* assim a corda */
        /* passa por fora do braco e as pontas ficam longe da saia */
        if (p->mira > 0.0f) {        /* de pe: perpendicular a flecha, no plano vertical (o giro do punho nao entra) */
            V3 f = v3sub(grip, dir);
            float M[12], k = p->mira * p->mira * (3.0f - 2.0f * p->mira);
            if (p->puxa < 1.0f) f = v3add(v3scale(v3norm(f), p->puxa), v3(0.0f, 0.0f, 1.0f - p->puxa));
            f = v3norm(f);
            quadro(M, grip, v3sub(v3(0.0f, 1.0f, 0.0f), v3scale(f, f.y)), f);
            skin_mix_frame(H, H, M, k);
        }
    }
    if (p->mao >= 1.0f) memcpy(A, H, sizeof H);
    else if (p->mao <= 0.0f) memcpy(A, C, sizeof C);
    else skin_mix_frame(A, C, H, p->mao);
    /* corda: parada no meio das pontas, ou na mao direita; os bracos vergam ate ela caber (o comprimento dela nao muda) */
    n = fpt(A, 0.0f, 0.0f, nz);
    if (p->puxa > 0.0f) {
        V3 d = v3sub(dir, v3(A[3], A[7], A[11]));
        float L2 = g->py * g->py + (g->pz - g->cz) * (g->pz - g->cz), lo = 0.0f, hi = 0.80f, y = g->py - g->raiz;
        int k;
        n = v3add(n, v3scale(v3sub(dir, n), p->puxa));
        nz += (v3dot(d, fcol(A, 2)) - nz) * p->puxa;
        for (k = 0; k < 9; k++) {
            float ty, tz;
            th = (lo + hi) * 0.5f;
            ty = g->raiz + y * cosf(th) + g->pz * sinf(th); tz = g->pz * cosf(th) - y * sinf(th) - nz;
            if (ty * ty + tz * tz > L2) lo = th; else hi = th;
        }
    }
    gira_x(B[BO_CIMA], A, g->raiz, -th);
    gira_x(B[BO_BAIXO], A, -g->raiz, th);
    memcpy(S, A, 12 * sizeof(float));
    S[3] = n.x - A[2] * g->cz; S[7] = n.y - A[6] * g->cz; S[11] = n.z - A[10] * g->cz;
    if (p->flecha >= 0.0f) {         /* encaixada na mao direita, passando rente ao punho do arco, em cima da mao esquerda */
        V3 d = v3norm(v3sub(fpt(A, 0.022f, 0.042f, 0.0f), dir)), x;
        float *F = B[BO_FLECHA], k = p->flecha;
        if (k < 1.0f) d = v3norm(v3add(v3scale(v3(0.0f, -1.0f, 0.0f), 1.0f - k), v3scale(d, k + 0.02f)));
        x = v3cross(v3(0.0f, 1.0f, 0.0f), d);
        if (v3dot(x, x) < 0.01f) x = v3(1.0f, 0.0f, 0.0f);
        quadro(F, dir, v3cross(d, x), d);
    }
    {   /* aljava presa no cinto: abre com a coxa e balanca um pouco com ela */
        const float *P = B[1], *T = B[60], *bc = aljava_boca[p->sexo];
        float *Q = B[BO_ALJAVA], M[12];
        float x = P[0] * T[1] + P[4] * T[5] + P[8] * T[9], y = P[1] * T[1] + P[5] * T[5] + P[9] * T[9], z = P[2] * T[1] + P[6] * T[5] + P[10] * T[9];
        float ab = atan2f(x, y), al = atan2f(z, y), cs, sn;
        V3 b = fpt(P, bc[0], bc[1], bc[2]);
        int r;
        ab = -(p->abre * 0.0174533f + (ab > 0.0f ? ab * 0.86f : 0.0f) + (al > 0.0f ? al * 0.05f : 0.0f)); al *= 0.18f;
        cs = cosf(ab); sn = sinf(ab);
        for (r = 0; r < 12; r += 4) { M[r] = P[r] * cs + P[r + 1] * sn; M[r + 1] = P[r + 1] * cs - P[r] * sn; M[r + 2] = P[r + 2]; }
        cs = cosf(al); sn = sinf(al);
        for (r = 0; r < 12; r += 4) { Q[r] = M[r]; Q[r + 1] = M[r + 1] * cs + M[r + 2] * sn; Q[r + 2] = M[r + 2] * cs - M[r + 1] * sn; }
        Q[3] = b.x - (Q[0] * bc[0] + Q[1] * bc[1] + Q[2] * bc[2]);
        Q[7] = b.y - (Q[4] * bc[0] + Q[5] * bc[1] + Q[6] * bc[2]);
        Q[11] = b.z - (Q[8] * bc[0] + Q[9] * bc[1] + Q[10] * bc[2]);
    }
}
static float sobe01(float t) { t = clampf(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

/* arco e aljava do heroi: as malhas certas entram nas partes, e os ossos vao para o lugar */
static int aljava_nivel(int n) { return n <= 0 ? 0 : n <= 3 ? 1 : n <= 7 ? 2 : 3; }
static void hero_arco(void)
{
    static int cur = -1;
    const SkinModel *m = hero_model();
    int longo = equipped[EQ_BOW] == IT_BOW_LONG, k = (hero_sex * 2 + longo) * 4 + aljava_nivel(pl.arrows);
    int roupa = equipped[EQ_ARMOR] < 0 ? OUTFIT_HUNTER : item_dela(equipped[EQ_ARMOR]) ? OUTFIT_LINEN : item_outfit(equipped[EQ_ARMOR]);      /* (escudo_perto) */
    float some = 1.0f - sobe01(pl.bow_some), e = pl.bow_el;
    ArcoPose p;
    if (state == ST_CREATE) return;
    if (equipped[EQ_BOW] < 0) { escudo_pose(m, &pl_sa, hero_sex, roupa, 1.0f); return; }
    if (k != cur) {
        const SkinMesh *q = &aljava_malha[hero_sex][aljava_nivel(pl.arrows)];
        cur = k;
        skin_set_part(m, HP_BOW, &arco_malha[longo], &arco_malha[longo]);
        skin_set_part(m, HP_QUIVER, q, q);
        skin_set_part(m, HP_ARROW, &flecha_malha[0], &flecha_malha[0]);
    }
    p.sexo = hero_sex; p.longo = longo;
    p.mao = state == ST_EQUIP ? (float)pl.bow_mode : pl.bow_t <= 0.0f ? (float)bow_hand() :
            pl.bow_to ? sobe01((e - bw_saca[1]) / 0.14f) : 1.0f - sobe01((e - bw_guarda[1]) / 0.14f);
    /* o escudo encosta nas costas depois que o arco sai de tras dele, e abre espaco antes de o arco voltar */
    escudo_pose(m, &pl_sa, hero_sex, roupa, some * (pl.bow_t <= 0.0f || state == ST_EQUIP ? p.mao :
                pl.bow_to ? sobe01((e - bw_saca[1] - 0.10f) / 0.35f) : 1.0f - sobe01((e - 0.10f) / (bw_guarda[1] - 0.12f))));
    p.mao *= some;
    p.mira = state == ST_EQUIP ? 0.0f : pl.bow_mira;
    p.puxa = clampf((pl.aim_t - 0.27f) / 0.06f, 0.0f, 1.0f);
    p.treme = pl.shot_t > 0.2f ? 0.030f * expf(-9.0f * (0.75f - pl.shot_t)) * sinf(95.0f * (0.75f - pl.shot_t)) : 0.0f;
    p.flecha = pl.aim_t > 0.15f ? clampf((pl.aim_t - 0.17f) / 0.10f, 0.0f, 1.0f) : -1.0f;
    p.abre = !hero_sex && equipped[EQ_ARMOR] == IT_WOOL ? 6.0f : 1.0f;
    arco_pose(m, &pl_sa, &p);
}

/* adaga na mao (lamina ao longo de +z da mao na pose de ligacao, como as espadas do heroi) */
static void draw_dagger(const SkinModel *m, const SkinAnim *a, V3 o, float yaw, int left, float esc)
{
    float F[12];
    const SkinAnchor *an = &m->anchors[left ? ANC_HAND_L : ANC_HAND_R];
    const float *pg = skin_pega[m->leg != 0];
    float gx = left ? -pg[0] : pg[0], gy = pg[1], gz = pg[2] - 0.005f;
    V3 side;
    skin_bone_frame(m, a, an->bone, o, yaw, esc, F);
    side = fcol(F, 0);                    /* o fio na direcao dos nos dos dedos */
    seg_box(fpt(F, gx, gy, gz - 0.06f), fpt(F, gx, gy, gz + 0.06f), side, 0.015f, 0.016f, col(58, 40, 28));
    seg_box(fpt(F, gx, gy, gz + 0.06f), fpt(F, gx, gy, gz + 0.075f), side, 0.05f, 0.013f, col(120, 112, 100));
    seg_box(fpt(F, gx, gy, gz + 0.075f), fpt(F, gx, gy, gz + 0.29f), side, 0.017f, 0.004f, col(196, 200, 208));
    seg_box(fpt(F, gx, gy, gz + 0.29f), fpt(F, gx, gy, gz + 0.33f), side, 0.008f, 0.003f, col(196, 200, 208));
}

/* pele da roupa de baixo: mistura a textura lisa com a dos musculos marcados, conforme o ajuste MUSCULOS */
static const TexImage *pele_musculos(int sexo, int m)
{
    static unsigned char img[65536] __attribute__((aligned(64)));
    static TexImage t;
    const TexImage *a = outfit_base[sexo].tex;
    const unsigned char *pa = a->idx, *pb = outfit_base_forte[sexo], *lut = outfit_base_lut[sexo];
    const unsigned int *pal = a->pal;
    float meio = sexo ? 0.44f : 0.54f;                     /* no ajuste 0 */
    unsigned f = (unsigned)(256.0f * (m >= 0 ? meio + (1.0f - meio) * (float)m * 0.2f : meio * (1.0f + (float)m * 0.2f)) + 0.5f), g = 256 - f;
    int i;
    for (i = 0; i < 65536; i++) {
        unsigned x, y, rb, v, d;
        if (pa[i] == pb[i]) { img[i] = pa[i]; continue; }
        x = pal[pa[i]]; y = pal[pb[i]]; d = ((i ^ (i >> 8)) & 1) * 0x030003u;      /* xadrez leve, para nao marcar degraus */
        rb = ((((x & 0xff00ffu) * g + (y & 0xff00ffu) * f) >> 8) & 0xff00ffu) + d;
        v = ((((x & 0xff00u) * g + (y & 0xff00u) * f) >> 8) & 0xff00u) + (d << 8 & 0xff00u);
        x = rb & 0x1ffu; y = v >> 8; rb >>= 16;
        img[i] = lut[(rb > 255u ? 31u : rb >> 3) << 10 | (y > 255u ? 31u : y >> 3) << 5 | (x > 255u ? 31u : x >> 3)];
    }
    t = *a;
    t.idx = img;
    return &t;
}

/* roupas de tecido (tools/build_clothes.py): todas dividem a parte HP_OF_P2; aqui a malha certa entra nela */
static void hero_outfit_sync(void)
{
    static int cur = -1, cur_tex = -1;
    int k, s, m;
    k = hero_traje() < 0 ? OUTFIT_COUNT : item_outfit(hero_traje());      /* OUTFIT_COUNT: roupa de baixo */
    m = hero_hood() ? FITM_HOOD : FITM_HERO;
    if (k * 4 + m != cur) {      /* a roupa de viajante e a tunica de la usam a mesma malha, com tintas diferentes */
        cur = k * 4 + m;
        for (s = 0; s < 2; s++) {
            const OutfitDef *o = roupa_def(s, k);
            skin_set_part(s ? &skin_hero_f : &skin_hero_m, HP_OF_P2, &o->mesh[m], &o->mesh[m]);
            if (o->saia) skin_set_part(&skin_hero_f, HP_SAIA, o->saia, o->saia);
        }
    }
    m = hero_sex * (OUTFIT_COUNT + 1 + N_VESTIDOS) + k + (k == OUTFIT_COUNT ? (hero_corpo[CO_MUSCULO] + 6) * 100 : 0);
    if (m != cur_tex) {      /* a textura da roupa vai para a memoria de video na troca */
        cur_tex = m;
        plat_tex_set(TX_OUTFIT, k == OUTFIT_COUNT ? pele_musculos(hero_sex ? 1 : 0, hero_corpo[CO_MUSCULO]) : roupa_def(hero_sex ? 1 : 0, k)->tex);
    }
}

/* cabelo e barba escolhidos entram nas partes do modelo */
static void hero_cabeca_sync(void)
{
    static int cur = -1;
    int c = hero_cabelo(), b = hero_sex ? 0 : hero_beard, k = (hero_sex * 100 + c + 1) * 100 + b;
    if (k == cur) return;
    cur = k;
    if (c >= 0) skin_set_part(hero_model(), HP_HAIR, &cabelo_malha[hero_sex][c][0], &cabelo_malha[hero_sex][c][1]);
    if (b && barba_malha[b][0].ntris) skin_set_part(hero_model(), HP_BEARD, &barba_malha[b][0], &barba_malha[b][1]);
}

static void draw_player(void)
{
    V3 o = v3(pl.x, pl.y, pl.z);
    SkinLook look;
    int lit;
    corpo_poe(&pl_sa, hero_corpo);
    hero_outfit_sync();
    hero_cabeca_sync();
    hero_vu_trim();
    hero_arco();
    look = hero_look();
    lit = r_firelight_begin(v3(o.x, o.y + 1.0f, o.z), 0.5f);       /* perto do fogo: luz quente */
    skin_draw(hero_model(), &pl_sa, o, pl.yaw, corpo_escala(hero_corpo), col(0, 0, 0), 0.0f,
              hero_parts() | (fmodf(gtime, 4.3f) < 0.13f ? 1u << HP_LIDS : 1u << HP_LASHES), &look);   /* pisca */
    if (equipped[EQ_CAPE] >= 0) cloth_draw(&pl_cloth, col(0, 0, 0), 0.0f);
    if (hero_flap()) flap_draw(&pl_flap, col(0, 0, 0), 0.0f);
    if (lit) r_firelight_end();
    if (pl.cast_t > CAST_LEN - CAST_AT) {
        V3 h = skin_anchor(hero_model(), &pl_sa, 2, o, pl.yaw, corpo_escala(hero_corpo));
        /* bola de fogo se formando na mao */
        sprite_at(h, 0.55f, FX_GLOW, col(255, 140, 50), 80, 1);
        sprite_at(h, 0.24f, FX_GLOW, col(255, 235, 170), 128, 1);
        if (fxr() < 0.6f) fx_flame(v3(h.x, h.y - 0.05f, h.z), 0.35f);
    }
}

/* um inimigo (perto de fogueira: luz quente, ver draw_enemies) */
static void draw_enemy(int i)
{
    const Enemy *e = &en[i];
    V3 o = v3(e->x, e->y, e->z);
    float sc = e->boss ? 1.3f : 1.0f;
    float fade = corpse_fade(e);            /* 0 = corpo inteiro; 1 = cinza, dissolvendo */
    Col ash = col(30, 26, 22);              /* cinza escura: o corpo escurece antes de sumir */
    o.y -= 0.12f * fade * fade;             /* assenta so 12 cm virando cinza (nao e o afundamento antigo) */
    if (!e->alive) {
        if (e->dead_t > CORPSE_T) return;   /* corpo fica deitado ate sumir, sem afundar */
    }
    if (dist2d(pl.x, pl.z, e->x, e->z) > 52.0f) return;   /* alem da neblina nao se ve */
    if (!r_sphere_visible(v3(o.x, o.y + 1.0f, o.z), e->boss ? 2.2f : is_animal(e->type) ? 2.0f : 1.5f) || cam_in_body(o, sc)) return;
    if (e->type == EN_BANDIT) {
        if (skin_variant_ready(bandit_var[e->look])) {
            const SkinModel *bm_ = e->look == 2 ? &skin_hero_f : &skin_hero_m;
            int adaga = 1, q = (int)(e - en) * 7 % 5 - 2;      /* o mesmo rosto em corpos diferentes */
            signed char co[N_CORPO];
            float be;
            unsigned hide = (1u << HP_LIDS) | (1u << HP_MOUTH);
            memcpy(co, cara_bandido[e->look].corpo, sizeof co);
            co[CO_MUSCULO] = (signed char)(co[CO_MUSCULO] - (q < 0 ? -q : 0)); co[CO_PESO] = (signed char)(co[CO_PESO] + q); co[CO_ALTURA] = (signed char)(co[CO_ALTURA] - q);
            corpo_poe((SkinAnim *)&e->sa, co);
            be = corpo_escala(co);
            if (e->look == 1) {        /* arqueiro: arco na mao a distancia, adaga de perto */
                ArcoPose p;
                float el = 0.95f - e->aim_t, sh = 0.8f - e->shot_t;
                memset(&p, 0, sizeof p);
                p.mao = sobe01(e->bow_k); p.mira = e->bow_mira; p.abre = 6.0f; p.flecha = -1.0f;
                if (e->aim_t > 0.0f) {
                    p.puxa = clampf((el - 0.27f) / 0.06f, 0.0f, 1.0f);
                    if (el > 0.15f) p.flecha = clampf((el - 0.17f) / 0.10f, 0.0f, 1.0f);
                } else if (e->shot_t > 0.2f) p.treme = 0.030f * expf(-9.0f * sh) * sinf(95.0f * sh);
                if (p.flecha < 0.0f) hide |= 1u << HP_ARROW;
                arco_pose(bm_, &e->sa, &p);
                adaga = e->alive && e->aggro && e->bow_k < 0.3f;
            }
            skin_draw_variant_hide_tint(bandit_var[e->look], &e->sa, o, e->yaw, be, hide, ash, fade);
            if (fade < 0.6f && r_view_dist(o) < 28.0f) {
                if (e->look == 1) {
                    if (adaga) draw_dagger(bm_, &e->sa, o, e->yaw, 0, be);
                } else {
                    draw_dagger(bm_, &e->sa, o, e->yaw, 0, be);
                    if (e->look == 0) draw_dagger(bm_, &e->sa, o, e->yaw, 1, be);   /* duas adagas */
                }
            }
        }
        return;
    }
    if (kinds[e->type].beast) skin_tilt(e->tilt, e->roll);        /* de pe na encosta, nao na horizontal */
    if (is_animal(e->type)) {
        const SkinModel *am = enemy_model(e);
        if (fade > 0.0f) skin_draw(am, &e->sa, o, e->yaw, 1.0f, ash, fade, SKIN_ALL_PARTS, 0);
        else if (e->type == EN_BULL && e->aggro && e->alive) skin_draw(am, &e->sa, o, e->yaw, 1.0f, col(80, 40, 30), 0.22f, SKIN_ALL_PARTS, 0);
        else skin_draw(am, &e->sa, o, e->yaw, 1.0f, col(0, 0, 0), 0.0f, SKIN_ALL_PARTS, 0);
        return;
    }
    if (e->type == EN_WOLF) {
        if (fade > 0.0f) skin_draw(&skin_wolf, &e->sa, o, e->yaw, 1.0f, ash, fade, SKIN_ALL_PARTS, 0);
        else if (e->aggro && e->alive) skin_draw(&skin_wolf, &e->sa, o, e->yaw, 1.0f, col(58, 54, 50), 0.25f, SKIN_ALL_PARTS, 0);
        else skin_draw(&skin_wolf, &e->sa, o, e->yaw, 1.0f, col(0, 0, 0), 0.0f, SKIN_ALL_PARTS, 0);
        return;
    }
    if (!skin_variant_ready(dead_var[dead_look(i)])) return;
    skin_draw_variant_tint(dead_var[dead_look(i)], &e->sa, o, e->yaw, sc, ash, fade);
    {   /* a noite os olhos brilham (azul gelado); os do Senhor Draugr, sempre */
        float nk = e->boss && night_k() < 0.7f ? 0.7f : night_k();
        if (nk > 0.3f && e->alive && r_view_dist(o) < 34.0f) {
            int k2;
            for (k2 = ANC_EYE_R; k2 <= ANC_EYE_L; k2++) {
                V3 ey = skin_anchor(&skin_draugr, &e->sa, k2, o, e->yaw, sc);
                ey = v3add(ey, v3(sinf(e->yaw) * 0.02f, 0.0f, cosf(e->yaw) * 0.02f));
                sprite_at(ey, e->boss ? 0.16f : 0.11f, FX_GLOW, e->rage ? col(255, 70, 40) : col(140, 210, 255), (int)(nk * 120.0f), 1);
                sprite_at(ey, e->boss ? 0.06f : 0.045f, FX_GLOW, e->rage ? col(255, 210, 170) : col(230, 245, 255), (int)(nk * 128.0f), 1);
            }
        }
    }
    if (CAPES) cloth_draw(&e->cloth, ash, fade);
}

static void draw_enemies(void)
{
    int i;
    for (i = 0; i < n_en; i++) {
        int lit = 0;
        if (en[i].alive || en[i].dead_t <= CORPSE_T) lit = r_firelight_begin(v3(en[i].x, en[i].y + 0.9f, en[i].z), 0.6f);
        draw_enemy(i);
        if (lit) r_firelight_end();
    }
}

/* rastro da lamina: a passagem dela nos ultimos instantes do clipe, sumindo atras; e o brilho na arma de quem vai bater */
#define TRAIL_N 9
static void draw_combat_fx(void)
{
    int i, k;
    const AtkData *a = &atk_data[pl.atk_id];
    if (pl.atk_t > 0.0f && (atk_play[pl.atk_id].fl & AF_BLADE) && !unarmed() && pl.atk_el > a->hit0 - 0.05f && pl.atk_el < a->hit1 + 0.09f) {
        static const float comp[4] = { 0.82f, 0.94f, 0.58f, 0.67f };       /* ferro, aco, machado, maca */
        int w = equipped[EQ_WEAPON] - IT_SWORD_IRON;
        float tip = comp[w < 0 || w > 3 ? 0 : w], s = sinf(pl.yaw), c = cosf(pl.yaw), kr = 1.0f - pl.walk_k, fade, bright;
        float ax = CABO_X, ay = CABO_Y;
        SV v[2][2];
        int ok[2];
        fade = pl.atk_el > a->hit1 ? 1.0f - (pl.atk_el - a->hit1) / 0.09f : 1.0f;
        fade *= pl.combo >= ATK_POWER || pl.bonus_t > 0.0f ? 96.0f : 68.0f;
        bright = 236.0f;
        for (k = 0; k < TRAIL_N; k++) {
            float t = pl.atk_el - (float)k * 0.0125f, M[12], rx, rz, dx, dz, al;
            int j, e = k & 1;
            if (t < a->hit0 - 0.06f) break;
            skin_clip_bone(hero_model(), a->clip, t, 34, M);
            skin_root(hero_model(), a->clip, t, pl.atk_el, &rx, &rz);      /* onde o corpo estava naquele instante */
            rx *= kr; rz *= kr * pl.atk_k;
            al = fade * (1.0f - (float)k / (float)(TRAIL_N - 1));
            for (j = 0; j < 2; j++) {
                float z = j ? tip : tip * 0.42f, sx, sy, q, h, f;
                float px = M[0] * ax + M[1] * ay + M[2] * z + M[3] - rx, py = M[4] * ax + M[5] * ay + M[6] * z + M[7], pz = M[8] * ax + M[9] * ay + M[10] * z + M[11] - rz;
                dx = s * pz + c * px; dz = c * pz - s * px;
                ok[e] = r_sprite(v3(pl.x + dx, pl.y + py, pl.z + dz), 0.02f, &sx, &sy, &q, &h, &f);
                if (!ok[e]) break;
                v[e][j].x = sx; v[e][j].y = sy; v[e][j].q = q; v[e][j].u = v[e][j].v = 0.0f; v[e][j].f = 255;
                v[e][j].r = (unsigned char)(al * (j ? 1.0f : 0.12f));
                v[e][j].g = (unsigned char)bright; v[e][j].b = pl.bonus_t > 0.0f ? 150 : 255;
            }
            if (k > 0 && ok[0] && ok[1]) {
                plat_refl_tri(&v[0][0], &v[0][1], &v[1][1], 0);
                plat_refl_tri(&v[0][0], &v[1][1], &v[1][0], 0);
            }
        }
    }
    for (i = 0; i < n_en; i++) {
        const Enemy *e = &en[i];
        float k2;
        if (e->glint <= 0.0f || !e->alive || !e->atk) continue;
        k2 = e->glint > 0.09f ? (0.18f - e->glint) / 0.09f : e->glint / 0.09f;
        {
            int esq = e->atk - 1 == AT_CL2 || e->atk - 1 == AT_DG2;
            V3 h = skin_anchor(enemy_model(e), &e->sa, esq ? ANC_HAND_L : ANC_HAND_R, v3(e->x, e->y, e->z), e->yaw, e->boss ? 1.3f : 1.0f);
            sprite_at(h, 0.10f + 0.10f * k2, FX_GLOW, col(255, 246, 220), (int)(110.0f * k2), 1);
            sprite_at(h, 0.05f, FX_GLOW, col(255, 255, 255), (int)(128.0f * k2), 1);
        }
    }
}

/* a tampa sobe aos poucos (as malhas sao objetos do cenario: world_chest) */
static void chests_lids(void)
{
    int i;
    for (i = 0; i < NCHEST + NCAMP_CHEST; i++) {
        Chest *c = i < NCHEST ? &chests[i] : &camp_chests[i - NCHEST];
        c->ab += clampf((float)c->opened - c->ab, -4.0f * g_dt, 1.6f * g_dt);
        world_chest_open(c->tampa, c->ab * c->ab * (3.0f - 2.0f * c->ab));
    }
}

static void sprite_at(V3 p, float size, int cell, Col c, int a, int add)
{
    float sx, sy, q, h, f;
    if (!r_sprite(p, size, &sx, &sy, &q, &h, &f)) return;
    a = (int)((float)a * (1.0f - f));
    if (a <= 0) return;
    plat_sprite(sx, sy, q, h, cell, (unsigned char)clampf(c.r, 0, 255), (unsigned char)clampf(c.g, 0, 255),
                (unsigned char)clampf(c.b, 0, 255), (unsigned char)(a > 128 ? 128 : a), add);
}

/* chamas das fogueiras e da forja: duas camadas da mesma animacao (chama_data.h), em tempos diferentes e uma espelhada. Cada camada
   mistura o quadro da vez com o seguinte, para o movimento sair liso a 30 FPS */
static void draw_flames(void)
{
    /* cada linha: camada, espelhada, deslocamento (lado, altura da base, para a camera), meia largura e meia altura em metros, forca */
    static const float jeito[4][4][8] = {
        { { 0, 0, -0.13f, 0.02f, 0.02f, 0.20f, 0.31f, 0.95f }, { 1, 1, 0.13f, 0.02f, 0.04f, 0.19f, 0.28f, 0.9f }, { 0, 1, 0.01f, 0.01f, 0.10f, 0.17f, 0.21f, 0.7f }, { 0 } },   /* forja */
        { { 0, 0, 0.0f, 0.07f, 0.05f, 0.40f, 0.76f, 1.0f }, { 1, 1, 0.05f, 0.14f, 0.20f, 0.33f, 0.62f, 0.95f }, { 1, 0, -0.14f, 0.05f, 0.26f, 0.22f, 0.36f, 0.75f }, { 0, 1, 0.15f, 0.05f, 0.24f, 0.20f, 0.33f, 0.7f } },
        { { 0, 0, 0.0f, 0.06f, 0.0f, 0.44f, 0.70f, 1.0f }, { 1, 1, 0.07f, 0.06f, 0.10f, 0.36f, 0.56f, 0.95f }, { 1, 0, -0.18f, 0.05f, 0.18f, 0.24f, 0.35f, 0.8f }, { 0, 1, 0.19f, 0.05f, 0.16f, 0.23f, 0.32f, 0.75f } },
        { { 0, 0, -0.05f, 0.07f, 0.05f, 0.36f, 0.42f, 1.0f }, { 1, 1, 0.09f, 0.10f, 0.14f, 0.32f, 0.38f, 0.95f }, { 1, 0, -0.19f, 0.06f, 0.22f, 0.21f, 0.44f, 0.85f }, { 0, 1, 0.20f, 0.06f, 0.20f, 0.20f, 0.41f, 0.85f } },
    };
    static const float vel[2] = { 21.0f, 16.5f };              /* quadros por segundo de cada camada */
    const unsigned char *img[4];
    float mix[2];
    V3 fp[8], cp = r_cam_pos();
    int fk[8], n = world_fires(cp.x, cp.z, 55.0f, fp, fk, 8), i, k, m;
    if (!n) return;
    for (k = 0; k < 2; k++) {
        float t = fmodf(gtime * vel[k] + 7.0f * (float)k, (float)CHAMA_N);
        int a = (int)t % CHAMA_N;
        mix[k] = t - floorf(t);
        img[k * 2] = chama_img[a]; img[k * 2 + 1] = chama_img[(a + 1) % CHAMA_N];
    }
    plat_flame_img(img);
    for (i = 0; i < n; i++) {
        float dx = cp.x - fp[i].x, dz = cp.z - fp[i].z, d = sqrtf(dx * dx + dz * dz) + 1e-3f, pulso = 1.0f + 0.05f * sinf(gtime * 5.3f + fp[i].x) + 0.03f * sinf(gtime * 8.9f);
        dx /= d; dz /= d;
        for (m = 0; m < 4; m++) {
            const float *j = jeito[fk[i]][m];
            float sx, sy, hw, hh, q, f, hm = j[6] * pulso;
            int c = (int)j[0], e = ((int)j[1]) ^ (i & 1);
            if (j[7] <= 0.0f) continue;
            /* o lado e o da tela: a chama fica sempre de frente */
            if (!r_billboard(v3(fp[i].x + dz * j[2] + dx * j[4], fp[i].y + j[3] + hm, fp[i].z - dx * j[2] + dz * j[4]), j[5], hm, &sx, &sy, &hw, &hh, &q, &f)) continue;
            f = 100.0f * j[7] * (1.0f - f);
            plat_flame(sx, sy, hw, hh, q, c * 2, e, (int)(f * (1.0f - mix[c])));
            plat_flame(sx, sy, hw, hh, q, c * 2 + 1, e, (int)(f * mix[c]));
        }
    }
}

static void draw_effects(void)
{
    int i;
    float nk = night_k();
    /* (sem disco de brilho em volta das fogueiras: a luz em volta vem das luzes de verdade, fire_lights) */
    if (nk > 0.08f) {   /* estrelas: pontos fixos no ceu (atras de tudo) */
        static float sd[160][3];
        static int ready;
        V3 cp = r_cam_pos();
        int k;
        if (!ready) {
            unsigned h = 4242u;
            for (k = 0; k < 160; k++) {
                float a, e, r;
                h = h * 1103515245u + 12345u; a = (float)((h >> 8) & 0xFFFF) / 65536.0f * 6.2831853f;
                h = h * 1103515245u + 12345u; r = (float)((h >> 8) & 0xFFFF) / 65536.0f;
                e = 0.07f + r * r * 1.3f;        /* mais estrelas perto do horizonte (onde a camera ve) */
                sd[k][0] = cosf(e) * sinf(a); sd[k][1] = sinf(e); sd[k][2] = cosf(e) * cosf(a);
            }
            ready = 1;
        }
        for (k = 0; k < 160; k++) {
            float sx, sy;
            if (!r_project(v3(cp.x + sd[k][0] * 400.0f, cp.y + sd[k][1] * 400.0f, cp.z + sd[k][2] * 400.0f), &sx, &sy)) continue;
            if (sx < -4.0f || sy < -4.0f || sx > (float)plat_width() + 4.0f || sy > (float)plat_height() + 4.0f) continue;
            plat_sprite(sx, sy, 0.00002f, 1.8f + (float)(k % 3) * 0.6f, FX_GLOW, 230, 236, 255,
                        (unsigned char)(nk * (1.0f - r_nuvem_em(sx, sy)) * (96.0f + 32.0f * sinf(gtime * 2.0f + (float)k))), 1);
        }
    }
    for (i = 0; i < MAX_FB; i++) {
        if (!fb[i].active) continue;
        sprite_at(fb[i].p, 0.9f, FX_GLOW, col(255, 150, 60), 90, 1);
        sprite_at(fb[i].p, 0.42f, FX_GLOW, col(255, 240, 190), 128, 1);
    }
    for (i = 0; i < MAX_PT; i++) {
        const Particle *p = &pt[i];
        float t, a;
        Col c;
        if (p->life <= 0.0f) continue;
        t = 1.0f - p->life / p->max;                  /* 0 = nasceu, 1 = vai sumir */
        c = col(p->c.r + (p->c2.r - p->c.r) * t, p->c.g + (p->c2.g - p->c.g) * t, p->c.b + (p->c2.b - p->c.b) * t);
        a = (float)p->a;
        if (p->kind == 1) a *= clampf(t * 5.0f, 0.0f, 1.0f) * clampf((1.0f - t) * 2.0f, 0.0f, 1.0f);   /* acende e apaga */
        else a *= clampf((1.0f - t) * 3.0f, 0.0f, 1.0f);
        sprite_at(p->p, p->size, p->cell, c, (int)a, p->add);
    }
}

/* fogueiras acesas perto: luzes quentes que tremem com a chama (mais fortes quanto mais escuro) */
static void fire_lights(void)
{
    V3 fp[8];
    float L[14][7], k = clampf(night_k() * 1.25f + dusk() * 0.25f, 0.0f, 1.0f);
    int fk[8], n = world_fires(pl.x, pl.z, 50.0f, fp, fk, 8), i, m = 0;
    if (k > 0.02f)
        for (i = 0; i < n; i++) {
            int big = fk[i] > 0;
            float fl = 0.86f + 0.14f * sinf(gtime * 11.0f + (float)i) * sinf(gtime * 7.3f + (float)i * 1.7f);
            float I = k * fl * (big ? 1.0f : 0.85f);
            L[m][0] = fp[i].x; L[m][1] = fp[i].y + (big ? 0.7f : 0.45f); L[m][2] = fp[i].z;
            L[m][3] = big ? 10.0f : 7.0f;
            L[m][4] = 245.0f * I; L[m][5] = 132.0f * I; L[m][6] = 48.0f * I;
            m++;
        }
    n = m;
    if (w_window_light > 0.02f) {        /* lampioes: so para as pessoas (no chao e nas casas a luz deles e fixa) */
        V3 lp[6];
        int nl = world_lamps(pl.x, pl.z, 34.0f, lp, 6);
        for (i = 0; i < nl; i++, m++) {
            float I = world_lamp_k() * 0.62f;
            L[m][0] = lp[i].x; L[m][1] = lp[i].y; L[m][2] = lp[i].z; L[m][3] = 7.0f;
            L[m][4] = 245.0f * I; L[m][5] = 150.0f * I; L[m][6] = 66.0f * I;
        }
    }
    r_set_lights((const float (*)[7])L, m, n);
}

void game_render(void)
{
    Camera cam;
    float dia = daylight(), ent = dusk();
    float clima = 0.5f + 0.5f * sinf(gtime * 0.003f + 2.0f);
    Col fog = colmix(colmix(col(22, 28, 48), col(178, 200, 220), dia), col(126, 138, 150), clima * 0.5f * dia);
    Col sky = colmix(col(6, 10, 30), col(58, 112, 190), dia);
    fog = colmix(fog, col(214, 150, 110), ent * 0.3f);      /* entardecer */
    sky = colmix(sky, col(150, 110, 130), ent * 0.28f);
    {   /* de frente para o sol da tarde o ar fica dourado */
        float k = sinf(cam_yaw) * SOL_X + cosf(cam_yaw) * SOL_Z;
        k = k > 0.0f ? k * k * 1.8f * dia : 0.0f;
        fog = colmix(fog, col(232, 214, 176), k * 0.55f);
        sky = colmix(sky, col(122, 152, 196), k * 0.45f);
    }
    V3 target;
    int mapa = state == ST_MAPA;                               /* so o desenho do mapa */
    int previa = state == ST_CREATE || state == ST_EQUIP || mapa;      /* so o heroi, na frente do fundo do menu */
    static int st_ant = -1;

    if (state != st_ant) { st_ant = state; tela_t = 0.0f; }    /* tela nova: aparece suave */
    tela_t += tela_dt;
    if (state == ST_PAUSE || mapa) g_dt = 0.0f;                        /* camera e efeitos parados */
    skin_heads_near(previa || state == ST_DIALOG || state == ST_SHOP || dlg_blend > 0.0f);      /* rosto de perto: a imagem inteira */
    {   /* brisa que mexe os cabelos: rajadas lentas, mudando de lado; nos menus, so um ventinho */
        static float t;
        float q, r, dt = previa ? tela_dt : g_dt;
        t += dt;
        q = (previa ? 0.25f : 0.9f) * (1.0f + 0.6f * sinf(t * 0.83f) + 0.4f * sinf(t * 2.1f + 1.0f)), r = 0.9f * sinf(t * 0.21f) + 0.7f;
        skin_hair_air(dt, v3(q * sinf(r), 0.12f * q * sinf(t * 1.7f), q * cosf(r)));
    }
    if (mapa) plat_begin((unsigned char)carta_nevoa.r, (unsigned char)carta_nevoa.g, (unsigned char)carta_nevoa.b);
    else if (previa) plat_begin(12, 16, 24);
    else plat_begin((unsigned char)fog.r, (unsigned char)fog.g, (unsigned char)fog.b);
#ifdef LDN_TITLE_EE
    {   /* teste: tela de titulo sem a VU1; liga ao sair dela */
        static int was_title = 1;
        if (state == ST_TITLE) vu1_set_enabled(0);
        else if (was_title) vu1_set_enabled(vu1_ready());
        was_title = state == ST_TITLE;
    }
#endif

    if (state == ST_TITLE) {
        target = v3(VILLAGE_X, 7.0f, VILLAGE_Z);
        cam.pitch = 0.28f;
        cam.yaw = cam_yaw;
        cam.pos = v3(target.x - sinf(cam.yaw) * cosf(cam.pitch) * 22.0f, target.y + sinf(cam.pitch) * 22.0f,
                     target.z - cosf(cam.yaw) * cosf(cam.pitch) * 22.0f);
    } else if (state == ST_CUT) {
        /* planos com cortes de camera, como na versao aprovada pelo Antonio:
           0-6 s estrada de longe, 6-10 s close no rosto, 10-15 s atras dele com
           Pedrafria a frente. Nos 15-18 s ele para na entrada e a camera desliza
           do enquadramento final ate o ombro dele, terminando exatamente na
           camera do gameplay: o jogo comeca daquela vista, sem corte. */
        static const float kp[4][3] = {         /* posicao da camera: direita, altura, frente */
            { 11.0f, 4.0f, -7.0f }, { 0.38f, 1.56f, 1.15f },
            { 1.5f, 2.3f, -5.5f }, { 0.8f, 1.9f, -3.8f }          /* 1,5 m e nao 2,5: o lampiao da entrada passava colado na camera e tapava a tela */
        };
        static const float kl[4][3] = {         /* ponto olhado, tambem em relacao ao heroi */
            { 0.0f, 1.2f, 5.0f }, { 0.0f, 1.50f, 0.0f },
            { 0.0f, 1.4f, 8.0f }, { 0.0f, 2.0f, 11.0f }
        };
        float fx = sinf(pl.yaw), fz = cosf(pl.yaw), rx = cosf(pl.yaw), rz = -sinf(pl.yaw);
        int i = cut_t < 6.0f ? 0 : cut_t < 10.0f ? 1 : cut_t < 15.0f ? 2 : 3;
        cam.pos = v3(pl.x + rx * kp[i][0] + fx * kp[i][2], pl.y + kp[i][1], pl.z + rz * kp[i][0] + fz * kp[i][2]);
        { V3 look = v3(pl.x + rx * kl[i][0] + fx * kl[i][2], pl.y + kl[i][1], pl.z + rz * kl[i][0] + fz * kl[i][2]);
          V3 d = v3sub(look, cam.pos);
          cam.yaw = atan2f(d.x, d.z);
          cam.pitch = -asinf(clampf(d.y / (v3len(d) + 1e-6f), -1.0f, 1.0f)); }
        if (cut_t >= 15.0f) {
            /* destino: a formula da camera de jogo (ombro, altura e distancia
               do modo atual, pitch 0.2), com o heroi parado onde a cena o deixou */
            float k = suave((cut_t - 15.0f) / (CUT_LEN - 15.0f));
            float sh = cam_mode ? 0.55f : 0.62f, ht = cam_mode ? 1.55f : 1.64f;
            float dist = cam_mode ? cam_dist : 1.85f, pitch = 0.2f;
            V3 alvo = v3(pl.x - rx * sh, pl.y + ht, pl.z - rz * sh);
            V3 fim = v3(alvo.x - fx * cosf(pitch) * dist,
                        alvo.y + sinf(pitch) * dist,
                        alvo.z - fz * cosf(pitch) * dist);
            cam.pos = v3add(cam.pos, v3scale(v3sub(fim, cam.pos), k));
            cam.yaw = wrap_angle(cam.yaw + wrap_angle(pl.yaw - cam.yaw) * k);
            cam.pitch = lerpf(cam.pitch, pitch, k);
        }
    } else if (previa) {
        /* heroi a direita da tela; no equipamento a camera segue a direcao em que se jogava. Na criacao ela chega perto do rosto quando se
           escolhe cabelo, pele ou barba */
        float y = state == ST_EQUIP ? cam_yaw : 0.0f, k = state == ST_CREATE ? suave(cria_k) : 0.0f, q = state == ST_CREATE ? suave(cria_k - 1.0f) : 0.0f;
        float fx = sinf(y), fz = cosf(y), rx = cosf(y), rz = -sinf(y), d = lerpf(lerpf(2.50f, 0.82f, k), 0.55f, q), lado = d * lerpf(lerpf(0.232f, 0.258f, k), 0.315f, q), e = corpo_escala(hero_corpo);
        cam.yaw = y;
        cam.pitch = lerpf(lerpf(0.045f, 0.02f, k), 0.0f, q);
        cam.pos = v3(pl.x + rx * lado - fx * d, pl.y + lerpf(0.90f, (hero_sex ? 1.535f : 1.590f) * e, k), pl.z + rz * lado - fz * d);
#ifdef HOST_BUILD
        if (getenv("EQZOOM") && state == ST_EQUIP) {   /* teste: close no tronco (EQALT: altura) */
            float zd = (float)atof(getenv("EQZOOM"));
            cam.pos = v3(pl.x - fx * zd, pl.y + (getenv("EQALT") ? (float)atof(getenv("EQALT")) : 1.05f), pl.z - fz * zd);
        }
        if (getenv("CARAZOOM") && state == ST_CREATE && k > 0.0f) {      /* teste: "distancia,altura" do rosto */
            float zd = 0.5f, za = 0.0f;
            sscanf(getenv("CARAZOOM"), "%f,%f", &zd, &za);
            cam.pos = v3(pl.x + rx * zd * 0.262f - fx * zd, pl.y + (hero_sex ? 1.535f : 1.590f) + za, pl.z + rz * zd * 0.262f - fz * zd); cam.pitch = 0.0f;
        }
#endif
    } else {
        float gh, hd, dist = cam_dist;
        int i;
        cam.yaw = cam_yaw;
        cam.pitch = cam_pitch;
        if (shake_t > 0.0f) {   /* tremida leve: some conforme shake_t acaba */
            float k = shake_t / 0.28f;
            cam.yaw += sinf(gtime * 71.0f) * 0.014f * k;
            cam.pitch += cosf(gtime * 83.0f) * 0.011f * k;
        }
        /* sobre o ombro direito (mirando com o arco: mais perto do ombro) */
        {
            static float aimk, luta, luta_t, rola, trava, tapa;
            float sh = cam_mode ? 0.55f : 0.62f, ht = cam_mode ? 1.55f : 1.64f, lk;
            aimk += ((pl.aim_t > 0.0f ? 1.0f : 0.0f) - aimk) * clampf(6.0f * g_dt, 0.0f, 1.0f);
            dist = cam_mode ? cam_dist : 1.85f;
            /* em luta a camera do ombro recua para o corpo inteiro aparecer; no rolamento, desce um pouco junto */
            if (state == ST_PLAY && fighting()) luta_t = 2.2f;
            else if (luta_t > 0.0f) luta_t -= g_dt;
            luta = clampf(luta + (luta_t > 0.0f ? 1.6f : -0.7f) * g_dt, 0.0f, 1.0f);
            rola += ((pl.dodge_t > 0.0f && pl.dodge_el < 0.55f ? 1.0f : 0.0f) - rola) * clampf(9.0f * g_dt, 0.0f, 1.0f);
            lk = luta * luta * (3.0f - 2.0f * luta);
            trava += ((state == ST_PLAY && lock_t >= 0 && armed() ? 1.0f : 0.0f) - trava) * clampf(5.0f * g_dt, 0.0f, 1.0f);
            cam.yaw += 0.15f * trava * (1.0f - aimk);         /* alvo travado: um pouco de lado, para um nao tapar o outro */
            sh = lerpf(sh, 0.78f, lk);
            if (!cam_mode) { dist = lerpf(dist, 2.75f, lk); ht = lerpf(ht, 1.56f, lk); }
            dist += 0.35f * rola; ht -= 0.24f * rola;
            /* derrubado ou morto: recua e desce para mostrar o corpo no chao */
            cam_cai += ((state == ST_DEAD || (state == ST_PLAY && pl.stun_t > 0.45f && pl.stun_clip == CLIP_DOWN) ? 1.0f : 0.0f) - cam_cai)
                       * clampf(6.0f * g_dt, 0.0f, 1.0f);
            dist += 1.15f * cam_cai; ht -= 0.62f * cam_cai; cam.pitch += 0.10f * cam_cai;
            sh = lerpf(sh, 0.5f, aimk); ht = lerpf(ht, 1.66f, aimk); dist = lerpf(dist, 1.3f, aimk);
            {   /* esquiva para a esquerda: ele ja esta desse lado da tela, entao a camera se atrasa menos (mirando, quase nada) */
                float rx = -cosf(cam.yaw), rz = sinf(cam.yaw), k = 1.0f - 0.8f * aimk, lx = cam_lx * k, lz = cam_lz * k;
                float lr = lx * rx + lz * rz + clampf(0.2f * cam_dist_now - 0.22f, 0.0f, 0.33f);
                if (lr < 0.0f) { lx -= rx * lr; lz -= rz * lr; }
                target = v3(pl.x - lx + rx * sh, pl.y + ht, pl.z - lz + rz * sh);
            }
            /* inimigo de pe entre a camera e o heroi: ela sobe um pouco e olha por cima dele, em vez de ficar nas costas dele */
            {
                float q = 0.0f, sy = sinf(cam.yaw), cy = cosf(cam.yaw);
                if (state == ST_PLAY && luta_t > 0.0f) for (i = 0; i < n_en; i++) {
                    const Enemy *e = &en[i];
                    float ex = e->x - target.x, ez = e->z - target.z, t, l;
                    if (!e->alive || e->type == EN_WOLF || fabsf(ex) > 4.0f || fabsf(ez) > 4.0f) continue;
                    t = -(ex * sy + ez * cy);
                    if (t < 0.35f || t > dist + 0.5f) continue;
                    l = fabsf(ex * cy - ez * sy) - (e->boss ? 0.2f : 0.0f);
                    if (l < 0.95f) q = fmaxf(q, clampf((0.95f - l) * 4.0f, 0.0f, 1.0f));
                }
                tapa += (q - tapa) * clampf((q > tapa ? 7.0f : 2.5f) * g_dt, 0.0f, 1.0f);
                cam.pitch += 0.38f * tapa * (1.0f - aimk) * clampf((0.95f - cam.pitch) * 2.0f, 0.0f, 1.0f);
            }
        }
        /* aproxima a camera se houver algo solido entre ela e o jogador:
           arvores e casas, mas tambem poco, barraca, forja, altar, pedras
           grandes e os baus. Objeto baixo so conta se o braco da camera
           passar na altura dele (senao barril e caixa puxariam a camera
           a toa quando ela esta por cima deles). */
        {
        static float tn[24][4];
        int ntn = world_trees_near(target.x, target.z, 10.0f, tn, 24);
        V3 braco = v3(-sinf(cam.yaw) * cosf(cam.pitch), sinf(cam.pitch), -cosf(cam.yaw) * cosf(cam.pitch));
        for (i = 0; i < w_nobjs + 2 + ntn; i++) {
            float dx = -sinf(cam.yaw), dz = -cosf(cam.yaw), ox, oz, t, px, pz;
            float r, top, bx, by, bz;
            int kind = 1;
            if (i >= w_nobjs + 2) {      /* arvores da vegetacao */
                const float *tr = tn[i - w_nobjs - 2];
                bx = tr[0]; by = tr[1]; bz = tr[2];
                if (tr[3] < 0.0f) { r = -1.05f * tr[3]; top = -1.7f * tr[3]; }          /* pedra */
                else { r = 1.5f * tr[3]; top = 7.0f * tr[3]; }
            } else if (i < w_nobjs) {
                const Obj *o = &w_objs[i];
                bx = o->x; by = o->y; bz = o->z;
                if (fabsf(bx - target.x) < 9.0f && fabsf(bz - target.z) < 9.0f) dist = world_cam_lamps(i, target, braco, dist);
                kind = world_cam_block(i, &r, &top);
                if (!kind) continue;   /* cerca, placa e fogueira nao seguram a camera */
            } else {
                const Chest *c = &chests[i - w_nobjs];
                bx = c->x; by = c->y; bz = c->z;
                r = 0.78f; top = c->opened ? 1.35f : 0.88f;
            }
            ox = bx - target.x; oz = bz - target.z;
            if (fabsf(ox) > 10.0f || fabsf(oz) > 10.0f) continue;
            if (kind == 2) {                             /* casa: para na parede */
                float nd;
                t = world_cam_wall(i, target.x, target.z, dx, dz);
                if (t > dist * cosf(cam.pitch) + 0.3f || target.y + tanf(cam.pitch) * t > by + top) continue;
                nd = (t - 0.25f) / cosf(cam.pitch);
                if (nd < 0.7f) nd = 0.7f;
                if (nd < dist) dist = nd;
                continue;
            }
            t = ox * dx + oz * dz;                       /* distancia ao longo do braco da camera */
            if (t < 0.5f || t > dist * cosf(cam.pitch) + 1.5f) continue;
            if (target.y + tanf(cam.pitch) * t > by + top + 0.25f) continue;
            px = ox - dx * t; pz = oz - dz * t;
            {   /* so encurta se a ponta do braco esta dentro do cilindro, e ate a
                   saida exata dele: o alvo anda continuo conforme a arvore passa
                   ao lado (antes saltava de 1,85 para 0,9 num quadro so) */
                float p2 = px * px + pz * pz, a = dist * cosf(cam.pitch);
                if (p2 < r * r && (a - t) * (a - t) + p2 < r * r) {
                    float nd = (t - sqrtf(r * r - p2)) / cosf(cam.pitch);
                    if (nd < 0.9f) nd = 0.9f;
                    if (nd < dist) dist = nd;
                }
            }
        }
        }
        /* suavizacao por tempo (nao por quadro): entra rapido, sai devagar, igual a 30 ou 60 fps;
           encolher tem teto de velocidade, para o tronco colado no braco nao dar salto de zoom */
        {   float nd = lerpf(cam_dist_now, dist,
                             1.0f - expf(-(dist < cam_dist_now ? 12.0f : 2.5f + 9.0f * cam_cai) * g_dt));
            if (nd < cam_dist_now - 3.0f * g_dt) nd = cam_dist_now - 3.0f * g_dt;
            cam_dist_now = nd;
        }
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
        aim_cam_p = cam.pos;
        aim_cam_f = v3(sinf(cam.yaw) * cosf(cam.pitch), -sinf(cam.pitch), cosf(cam.yaw) * cosf(cam.pitch));
    }

    if (dlg_blend > 0.0f && state != ST_TITLE && !previa) {
        /* close no rosto, levemente de lado, como em Oblivion/Fallout */
        float k = dlg_blend * dlg_blend * (3.0f - 2.0f * dlg_blend);
        float syaw = dlg_cam >= 0 ? vil[dlg_cam].yaw : npc_yaw;
        float fx = sinf(syaw), fz = cosf(syaw);
        V3 look = v3(dlg_eye.x, dlg_eye.y - 0.07f, dlg_eye.z);
        V3 cp = v3(dlg_eye.x + fx * 0.74f - fz * 0.14f, dlg_eye.y + 0.01f, dlg_eye.z + fz * 0.74f + fx * 0.14f);
        V3 d;
        if (shop_blend > 0.0f) {
            /* loja: a camera recua e olha para o lado; o vendedor fica a esquerda e a caixa a direita */
            float sk = shop_blend * shop_blend * (3.0f - 2.0f * shop_blend);
            float rx = fz, rz = -fx;      /* direita de quem olha para o vendedor */
            V3 lk = v3(dlg_eye.x + rx * 0.62f, dlg_eye.y - 0.24f, dlg_eye.z + rz * 0.62f);
            V3 sp = v3(dlg_eye.x + fx * 1.75f + rx * 0.36f, dlg_eye.y - 0.02f, dlg_eye.z + fz * 1.75f + rz * 0.36f);
            look = v3add(look, v3scale(v3sub(lk, look), sk));
            cp = v3add(cp, v3scale(v3sub(sp, cp), sk));
        }
        d = v3sub(look, cp);
        float cyaw = atan2f(d.x, d.z), cpitch = -asinf(clampf(d.y / (v3len(d) + 1e-6f), -1.0f, 1.0f));
        cam.pos = v3add(cam.pos, v3scale(v3sub(cp, cam.pos), k));
        cam.yaw = wrap_angle(cam.yaw + wrap_angle(cyaw - cam.yaw) * k);
        cam.pitch = cam.pitch + (cpitch - cam.pitch) * k;
    }

#ifdef HOST_BUILD
    {   /* camera fixa para comparar cenario no simulador: CAM="x,y,z,yaw,pitch" */
        const char *cs = getenv("CAM");
        if (cs) {
            float v[5] = { 0 };
            sscanf(cs, "%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4]);
            cam.pos = v3(v[0], v[1], v[2]); cam.yaw = v[3]; cam.pitch = v[4];
        }
        if ((cs = getenv("CAMREL")) != 0) {        /* o mesmo com a altura contada do chao: CAMREL="x,altura,z,yaw,pitch" */
            float v[5] = { 0 };
            sscanf(cs, "%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4]);
            cam.pos = v3(v[0], fmaxf(world_height(v[0], v[2]), W_WATER) + v[1], v[2]); cam.yaw = v[3]; cam.pitch = v[4];
        }
        if (getenv("VILPOS")) {    /* mostra onde estao os moradores no quadro pedido */
            static int nq;
            int k;
            if (++nq == atoi(getenv("VILPOS")))
            {
                for (k = 0; k < n_vil; k++) printf("%s %.2f %.2f giro %.2f\n", vil[k].name, vil[k].x, vil[k].z, vil[k].yaw);
                for (k = 0; k < n_en; k++) if (en[k].type == EN_BANDIT || en[k].boss) printf("inimigo %d tipo %d cara %d %.2f %.2f\n", k, en[k].type, en[k].look, en[k].x, en[k].z);
            }
        }
        cs = getenv("CAMEN");
        if (cs) {
            float v[5] = { 0, 4.0f, 1.2f, 0.7f, 0.12f };
            int tp, k;
            sscanf(cs, "%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4]);
            tp = (int)v[0];
            for (k = 0; k < n_en; k++)
                if (en[k].type == tp && en[k].alive) {
                    cam.pos = v3(en[k].x + sinf(en[k].yaw + v[3]) * v[1], en[k].y + v[2],
                                 en[k].z + cosf(en[k].yaw + v[3]) * v[1]);
                    cam.yaw = en[k].yaw + v[3] + PI_F; cam.pitch = v[4];
                    break;
                }
        }
        if (getenv("ANIMALPOS")) {
            static int nq2;
            int k;
            if (++nq2 == atoi(getenv("ANIMALPOS")))
                for (k = 0; k < n_en; k++)
                    if (is_animal(en[k].type) || en[k].type == EN_WOLF)
                        printf("animal tipo %d %s vivo %d %.1f %.1f y %.2f agua %.2f\n", en[k].type,
                               kinds[en[k].type].name, en[k].alive, en[k].x, en[k].z, en[k].y, W_WATER);
        }
        cs = getenv("CAMFOGO");    /* k,distancia,altura,giro,altura da mira: fogueira k (na ordem de w_objs), de qualquer lado */
        if (cs) {
            float v[5] = { 0, 3.0f, 1.4f, 0.0f, 0.3f };
            int k, w;
            sscanf(cs, "%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4]);
            for (k = 0, w = (int)v[0]; k < w_nobjs; k++) if (w_objs[k].type == OB_FIRE && w_objs[k].s >= 0.99f && w-- == 0) break;
            if (k < w_nobjs) {
                const Obj *o = &w_objs[k];
                cam.pos = v3(o->x - sinf(v[3]) * v[1], o->y + v[2], o->z - cosf(v[3]) * v[1]);
                cam.yaw = v[3]; cam.pitch = atan2f(v[2] - v[4], v[1]);
            }
        }
        cs = getenv("CAMVIL");     /* i,distancia,altura,giro,inclinacao: de frente para o morador i (-1 = Bjorn, -2 = heroi, 100 + k = bandido k, 200 + k = draugr k) */
        if (cs) {
            float v[5] = { 0, 2.6f, 1.1f, 0.0f, 0.05f }, x = npc_x, y, z = npc_z, a = npc_yaw;
            int w, k;
            sscanf(cs, "%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4]);
            w = (int)v[0];
            if (w >= 0 && w < n_vil) { x = vil[w].x; z = vil[w].z; a = vil[w].yaw; }
            if (w == -2) { x = pl.x; z = pl.z; a = pl.yaw; }
            y = world_height(x, z);
            if (w >= 100) {
                int tp = w >= 200 ? EN_DRAUGR : EN_BANDIT;
                for (k = 0, w %= 100; k < n_en; k++)
                    if (en[k].type == tp && w-- == 0) { x = en[k].x; y = en[k].y; z = en[k].z; a = en[k].yaw; break; }
            }
            cam.pos = v3(x + sinf(a + v[3]) * v[1], y + v[2], z + cosf(a + v[3]) * v[1]);
            cam.yaw = a + v[3] + PI_F; cam.pitch = v[4];
        }
        if (getenv("CAMSTAT") && state == ST_PLAY) {
            extern int host_frame;
            printf("CAM %d pl %.3f %.4f %.3f cam %.3f %.4f %.3f pitch %.4f dist %.3f spd %.2f\n",
                   host_frame, pl.x, pl.y, pl.z, cam.pos.x, cam.pos.y, cam.pos.z, cam.pitch, cam_dist_now, pl.spd);
        }
        if (getenv("HEROSTAT") && state == ST_PLAY) {
            extern int host_frame;
            printf("HEROI %d x %.3f y %.3f z %.3f yaw %.3f vel %.2f passo %d disp %d clip %d t %.3f mist %.2f de %d ritmo %.2f duas %.2f arma %d saca %.2f arco %d %d %.2f mira %.2f golpe %d %.2f esq %d %.2f vigor %.0f vida %.0f\n",
                   host_frame, pl.x, pl.y, pl.z, pl.yaw, pl.spd, pl.marcha, pl.sprinting, pl_sa.clip, pl_sa.t, pl_sa.blend, pl_sa.prev, pl_sa.speed, pl_sa.duas, pl.drawn, pl.draw_t,
                   pl.bow_mode, pl.bow_in, pl.bow_t, pl.aim_t, pl.atk_t > 0.0f ? pl.atk_id : -1, pl.atk_t, pl.dodge_t > 0.0f ? pl.dodge_clip : -1, pl.dodge_t, pl.sp, pl.hp);
        }
        if (getenv("ANIMSTAT") && state == ST_PLAY) {
            extern int host_frame;
            int k;
            for (k = 0; k < n_en; k++) if (((en[k].fl & EF_AMBIENT) || (!k && getenv("BICHO"))) && en[k].alive)
                printf("ANIM %d %d tipo %d clip %d t %.4f move %.2f d %.1f x %.3f y %.3f z %.3f yaw %.3f vel %.2f\n", host_frame, k, en[k].type,
                       en[k].sa.clip, en[k].sa.t, en[k].move, dist2d(pl.x, pl.z, en[k].x, en[k].z), en[k].x, en[k].y, en[k].z, en[k].yaw, en[k].sa.speed);
        }
    }
#endif
    PROF_MARK(6);                       /* logica (game_update ate aqui) */
    if (previa && !mapa) { sky = col(0,0,0); fog = col(0,0,0); fundo_menu(0.666f, 0.845f, state == ST_EQUIP ? 0.17f : 0.17f * (1.0f - suave(cria_k * 1.4f))); }
    if (previa) r_menu_sun(-0.50f, 0.62f, 0.66f);      /* luz de retrato: da frente, um pouco de lado */
    if (mapa) { Camera cm = carta_camera(); r_begin(&cm, sky, carta_nevoa); }
    else r_begin(&cam, sky, fog);
    if (previa) { r_set_night(col(0, 0, 0), 0.0f); r_set_lights(0, 0, 0); }
    else {   /* noite: tudo puxado para um azul escuro; no entardecer, um pouco de laranja */
        float nk = night_k() * 0.64f, dk = ent * 0.16f;
        if (nk >= dk) r_set_night(colmix(col(10, 14, 34), col(110, 70, 50), ent), nk);
        else r_set_night(col(170, 120, 80), dk);
        w_window_light = clampf(night_k() * 1.6f + ent * 0.5f - 0.1f, 0.0f, 1.0f);      /* janelas e lampioes acendem */
        fire_lights();
    }
    if (mapa) carta_relevo();
    if (!previa) r_sky();
    if (!previa) {   /* nuvens: brancas de dia, acesas de lado no nascer e no por do sol, azuladas de lua a noite */
        float cinza = clima * 0.45f * dia, ph = fmodf(gtime * 0.01f, 6.2831853f);
        Col sol = colmix(col(30, 36, 52), col(186, 180, 166), dia), ceu_ = colmix(col(15, 19, 32), col(120, 136, 160), dia), baixo = colscale(col(240, 128, 66), ent * clampf(1.0f + 2.5f * sun_sin(), 0.3f, 1.0f));      /* depois que o sol some elas vao apagando */
        sol = colmix(sol, col(24, 18, 22), ent * 0.85f); ceu_ = colmix(ceu_, col(84, 74, 106), ent * 0.80f);
        sol = colmix(sol, col(120, 120, 118), cinza); ceu_ = colmix(ceu_, col(112, 122, 136), cinza);
        r_clouds(gtime, sol, baixo, ceu_, clima, clampf(night_k() * 1.5f - 0.2f, 0.0f, 1.0f), clampf((ph - 2.98f) / 3.46f, 0.0f, 1.0f));
    }
    plat_cena();                        /* o fundo vai para o GS: dali em diante a VU1 desenha enquanto o EE monta o resto */
    PROF_MARK(0);
    plat_where_game = "DESENHO DO TERRENO";
    if (!previa) world_draw_terrain();
    vu1_frame_push(100);
    PROF_MARK(1);
    plat_where_game = "DESENHO DOS OBJETOS";
    if (!previa) world_draw_objects();
    plat_where_game = "DESENHO DAS ARVORES";
    if (!previa) world_draw_plants();
    plat_where_game = "DESENHO DA AGUA";
    if (!previa) world_draw_water_fx(gtime);
    vu1_frame_push(200);
    plat_where_game = "DESENHO DOS TUFOS E PEDRAS";
    if (!previa) world_draw_clutter();
    vu1_frame_push(200);
    plat_where_game = "DESENHO DOS BAUS";
    chests_lids();
    if (!previa && sq_state[SQ_MACHADO] == 1) {
        float sx, sz, yy;
        world_quest_site(SQ_MACHADO, &sx, &sz);
        if (dist2d(pl.x, pl.z, sx, sz) < 45.0f) {
            V3 b;
            yy = world_height(sx, sz);
            b = v3(sx, yy + 0.01f, sz);
            r_box(b, 0.035f, 0.5f, 0.06f, 0.7f, col(120, 84, 50), 0);                                   /* cabo deitado */
            r_box(r_local(b, 0.7f, 0.1f, 0.0f, 0.42f), 0.15f, 0.05f, 0.07f, 0.7f, col(150, 150, 158), 0); /* lamina */
            sprite_at(v3(sx, yy + 0.25f, sz), 0.45f, FX_GLOW, col(255, 228, 160), 50 + (int)(40.0f * sinf(gtime * 4.0f)), 1);
        }
    }
    PROF_MARK(2);
    skin_stat_reset();
    plat_where_game = "DESENHO DOS MORADORES";
    if (!previa) draw_villagers();
    vu1_frame_push(200);
    PROF_MARK(8);                       /* moradores */
    plat_where_game = "DESENHO DOS INIMIGOS";
    if (!previa) { draw_enemies(); draw_arrows(); }
    PROF_MARK(9);                       /* NPC e inimigos */
    plat_where_game = "DESENHO DO HEROI";
    if (state != ST_TITLE && !mapa && dlg_blend < 0.6f) draw_player();
    skin_heads_flush();
    vu1_frame_push(0);
    if (state == ST_PLAY) draw_combat_fx();
    if (!previa) draw_shadows();
    vu1_frame_push(0);
    PROF_MARK(7);                       /* heroi (e telas de criacao/equipamento) */
    plat_where_game = "DESENHO DOS EFEITOS";
    if (!previa) { draw_flames(); draw_effects(); }
    vu1_frame_push(0);

#ifdef HOST_BUILD
    if (!getenv("NOHUD"))
#endif
    switch (state) {
    case ST_TITLE: draw_title(); break;
    case ST_PLAY: draw_hud(1.0f); break;
    case ST_CREATE: draw_create(); break;
    case ST_MAPA: draw_carta(); break;
    case ST_VIAGEM: draw_viagem(); break;
    case ST_EQUIP: draw_equip(); break;
    case ST_PAUSE: draw_pause(); break;
    case ST_DIALOG: draw_dialog(); break;
    case ST_CUT: draw_cut(); break;
    case ST_SHOP: draw_shop(); break;
    case ST_DEAD: draw_dead(); break;
    case ST_END: draw_end(); break;
    default: break;
    }

    PROF_MARK(4);
    if (show_perf) {     /* embaixo da barra do chefe, a direita */
        char pb[112];
        const Cor am = cor(255, 246, 150, 255);
        /* EE = calculo do quadro; GS = quanto a VU1 e o GS ainda levam depois dele; QUADRO = tudo, do comeco ao fim (ate 33 ms sao 30 FPS) */
        sprintf(pb, "%d FPS   EE %d ms   GS %d ms   QUADRO %d ms%s   %d+%d tri%s   %.1f MB", (int)(fps_avg + 0.5f),
                (int)(plat_work_ms() + 0.5f), (int)(plat_wait_ms() + 0.5f), (int)(plat_total_ms() + 0.5f), vu1_junto ? "" : " EM SERIE", r_tri_count,
                vu1_tri_count(), vu1_active() ? "" : " sem VU1", plat_free_mb());
        ui_texto(1240, 196, 20, pb, am, 2, 0.0f);
#ifdef HOST_BUILD
        if (getenv("PERFHUD"))             /* os tempos do PC mudam a cada vez: so aparecem a pedido */
#endif
        {   /* onde vai o tempo do EE: logica, terreno, cenario, personagens, efeitos+HUD; arvores: em 3D + de longe (impostores) e ate onde vai o 3D */
            int am_, as_, w = pior[0].total > pior[1].total ? 0 : 1;
            float ad_;
            const float *q = pior[w].p;
            world_plants_stats(&am_, &as_, &ad_);
            sprintf(pb, "LOG %.1f  TER %.1f  CEN %.1f  PER %.1f  HUD %.1f  ARV %d+%d %dm%s", prof_ms[5], prof_ms[0],
                    prof_ms[1], prof_ms[6] + prof_ms[7] + prof_ms[8], prof_ms[3], am_, as_, (int)ad_,
                    plat_tex_ok() ? "" : "  SEM VRAM");
            ui_texto(1240, 220, 20, pb, am, 2, 0.0f);
            /* personagens: moradores, NPC+inimigos, heroi; trabalho de fundo; partes desenhadas pelo EE e malhas da VU1 */
            sprintf(pb, "MOR %.1f  OUT %.1f  JOG %.1f  FUN %.1f  EE %d/%d P%d  VU %d F%d", prof_ms[7], prof_ms[8], prof_ms[6],
                    prof_ms[9], skin_stat_ee(), skin_stat_full(), skin_stat_part(), vu1_mesh_count(), vu1_fail_count);
            ui_texto(1240, 244, 20, pb, am, 2, 0.0f);
            sprintf(pb, "PIOR %.0f ms:  LOG %.0f  TER %.0f  CEN %.0f  PER %.0f  HUD %.0f  FUN %.0f   LENTOS %d", pior[w].total, q[5], q[0], q[1],
                    q[6] + q[7] + q[8], q[3], q[9], pior[0].lentos + pior[1].lentos);
            ui_texto(1240, 292, 20, pb, am, 2, 0.0f);
        }
        audio_debug(pb, sizeof(pb));      /* musica tocando, memoria dela e vezes que faltou dado do disco */
        { int n_ = (int)strlen(pb); snprintf(pb + n_, sizeof(pb) - n_, "  VU REINICIOU %d GS %d", vu1_hang_count, plat_gpu_resets); }
        ui_texto(1240, 268, 20, pb, am, 2, 0.0f);
    }
    if (filtro == 1 || filtro == 2) {     /* linhas da TV: escurecem uma linha a cada 3 ou 4 */
        float yy, passo_ = filtro == 1 ? 6.0f : 8.0f;
        for (yy = 0; yy < 896.0f; yy += passo_) ui_topo(0, yy, 1280, 2, cor(0, 0, 0, filtro == 1 ? 150 : 84));
    } else if (filtro == 3) ui_topo(0, 0, 1280, 896, cor(255, 150, 60, 22));
#ifdef HOST_BUILD
    if (getenv("PERFILQ")) {
        extern int host_frame;
        fprintf(stderr, "PQ %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", host_frame, prof_q[5] * 1e3, prof_q[0] * 1e3, prof_q[1] * 1e3, prof_q[7] * 1e3, prof_q[8] * 1e3, prof_q[6] * 1e3, prof_q[3] * 1e3, prof_q[9] * 1e3);
        memset(prof_q, 0, sizeof prof_q);
    }
#endif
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
