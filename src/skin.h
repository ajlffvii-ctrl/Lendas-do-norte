/* Modelos com esqueleto (convertidos de FBX por tools/bake.py) */
#ifndef SKIN_H
#define SKIN_H

#include "mathx.h"

typedef struct {
    int nverts, ntris;
    const float *pos;            /* nverts*3, pose de bind */
    const signed char *nrm;      /* nverts*3 normais (x127) */
    const unsigned char *wb;     /* nverts*2 ossos */
    const unsigned char *ww;     /* nverts peso do 1o osso (0..255) */
    const unsigned short *tris;  /* ntris*3 */
    const unsigned char *cols;   /* ntris*3 */
    const unsigned char *flags;  /* ntris: 1 plano, 2 dois lados, 4 emissivo, 8 pele, 16 cabelo, 32 metal, 64 textura da roupa,
                                    128 textura da cabeca (cabeca.h; com 32 junto: iris) */
    const unsigned char *reg;    /* ntris: regiao de roupa 1..7 (0 = fixa) ou NULL */
    const unsigned char *mod;    /* ntris: sombreado da textura x100 para a regiao */
    /* roupa presa a pele (opcional): cada vertice = ate 3 "ancoras" (vertices do corpo) + afastamento */
    int nanc;
    const float *apos;           /* nanc*3 */
    const signed char *anrm;     /* nanc*3 */
    const unsigned char *awb;    /* nanc*2 */
    const unsigned char *aww;    /* nanc */
    const unsigned short *att;   /* nverts*3 indices de ancora */
    const unsigned char *attw;   /* nverts*2 pesos (o 3o = 255 - os dois) */
    const unsigned char *aoff;   /* nverts afastamento em 1/20 mm */
    const unsigned char *vcol;   /* nverts*3 cor por vertice (opcional; se houver, cols pode ser NULL) */
    const unsigned short *uv;    /* nverts*2 u,v / 32768 na textura da roupa (triangulos com flag 64). Nestas malhas reg
                                    e a regiao que SkinLook.armor tinge (ver outfit.h) e mod nao existe */
    const unsigned char *pelo;   /* nverts: quanto a cor do cabelo tinge a pele aqui: 4 bits de cima = couro cabeludo, de baixo = barba */
    const struct PeloRig_ *rig;  /* cabelo ou barba de perto: ossos proprios, que balancam (pelo.h), e a folha dos fios como imagem */
    int rosto;                   /* acompanha os ajustes de rosto (rosto.h): 0 nao, 1 pele e olhos, 2 barba, 3 cabelo */
    const signed char *mus;      /* nverts*6 (corpo sem roupa): quanto o vertice anda (1/8 mm) e a normal muda (x127) com os musculos no maximo */
    const struct SaiaRig_ *saia; /* saia de vestido: ossos proprios, que balancam (saia.h) */
} SkinMesh;

/* Clipe de animacao. Dois formatos:
   de gente (quat, em src/clip_data.c, feito por tools/build_combat.py): so os giros dos 22 ossos do corpo (skin_core em skin.c) e a
   posicao do quadril; o resto sai da cadeia de ossos do modelo. Um quadro em cada instante de ms (juntos nos golpes rapidos, longe
   nas pausas). Os 30 ossos dos dedos vem presos a mao, de umas poucas poses de mao;
   de bicho (mats): um quadro a cada 1/fps, com a matriz inteira de todos os ossos */
#define SKIN_CORE 22
#define SKIN_FING 30
#define SKIN_QF (SKIN_CORE * 4 + 3)
typedef struct {
    int nframes;
    float fps;
    int loop;
    const short *mats;           /* nframes*nbones*12 (3x4 por linha); rotacao /32767, deslocamento /8192 */
    const short *quat;           /* nframes*SKIN_QF: quaternios (w, x, y, z / 32767) e a posicao do quadril (/8192 m) */
    const unsigned short *ms;    /* nframes+1: instante de cada quadro (ms); o ultimo e a duracao */
    const short *root;           /* (nframes+1)*2: quanto o corpo ja andou (x, z em 1/4096 m); 0 = fica no lugar */
    const short *hands;          /* nhands*SKIN_FING*4: giro de cada dedo em relacao a mao */
    const unsigned short *hms;   /* nhands: instante de cada pose de mao (0 quando ha uma so) */
    int nhands;
    int own;                     /* 1 = feito para este corpo; 0 = feito no corpo do homem (a mulher ajusta a altura do quadril) */
} SkinClip;

typedef struct { int bone; float p[3]; } SkinAnchor;

typedef struct { const SkinMesh *lod[2]; } SkinPart;   /* 0 = perto, 1 = longe */

typedef struct {
    int nbones;
    int nparts;                  /* parte 0 = corpo; demais = cabelos/barba */
    const SkinPart *parts;
    const SkinClip *clips;       /* na ordem de SkinClipId */
    const SkinAnchor *anchors;   /* ver SkinAnchorId */
    const unsigned char *lower;  /* nbones: 1 = osso das pernas (quadril, coxas, canelas, pes) */
    const float *jaw;            /* mandibula: eixo (x, y, z na pose de bind) e o osso dela; NULL = sem */
    const float *joints;         /* 4 ossos de junta (cotovelos e joelhos), 6 numeros cada: osso, osso de cima, osso de baixo,
                                    centro da dobra (x, y, z na pose de bind); NULL = sem. Giram metade da dobra */
    const float *jpos;           /* nbones*3: articulacoes na pose de bind (modelos com clipes de quaternios) */
    const float *leg;            /* em relacao ao homem: proporcao das pernas, tornozelo deste corpo, tornozelo do homem, inclinacao do
                                    pescoco (cosseno e seno de meio angulo); NULL = homem */
} SkinModel;

typedef enum {
    ANC_EYE_R, ANC_EYE_L, ANC_HAND_L, ANC_HAND_R, ANC_HEAD_TOP,
    ANC_CAPE_L, ANC_CAPE_R, ANC_TORSO, ANC_PELVIS, ANC_THIGH_L, ANC_THIGH_R, ANC_CALF_L, ANC_CALF_R,
    ANC_FLAP_L, ANC_FLAP_R,      /* frente do cinto (topo da aba de pano da armadura) */
    ANC_KNEE_L, ANC_KNEE_R,      /* frente dos joelhos */
    ANC_COUNT
} SkinAnchorId;

typedef enum { CLIP_IDLE, CLIP_WALK, CLIP_RUN, CLIP_ATTACK, CLIP_DEATH, CLIP_HIT, CLIP_CAST,
               CLIP_SPRINT, CLIP_TALK, CLIP_ATTACK2, CLIP_ATTACK3, CLIP_JUMP, CLIP_FALL,
               CLIP_LAND, CLIP_POWER, CLIP_UIDLE, CLIP_UATK1, CLIP_UATK2, CLIP_UATK3, CLIP_UPOWER,
               CLIP_SBACK, CLIP_SLEFT, CLIP_SRIGHT, CLIP_SFWD, CLIP_BLOCK, CLIP_RIDLE, CLIP_DRAW,
               CLIP_SHEATHE, CLIP_DRAW_S, CLIP_SHEATHE_S,
               CLIP_GREET, CLIP_CHAT,   /* aceno; conversa com gestos */
               /* Universal Animation Library 2 (tools/build_ual2.py) */
               CLIP_BASH, CLIP_CHEST, CLIP_CONSUME, CLIP_FARM, CLIP_CHOP,
               CLIP_FOLD, CLIP_CARRY, CLIP_YES, CLIP_WATER,
               /* arco (tools/build_bow.py): mirando com a corda puxada; soltando a flecha */
               CLIP_BOW_AIM, CLIP_BOW_SHOT,
               CLIP_BOW_LOAD,   /* puxando a corda (depois segue em CLIP_BOW_AIM) */
               /* mortos-vivos (tools/build_rise.py): saindo da terra; golpe pesado do chefe */
               CLIP_RISE, CLIP_SLAM,
               /* combate (tools/build_combat.py). Espada: ATTACK, ATTACK2, ATTACK3 e POWER acima; correndo e a estocada depois da esquiva */
               CLIP_SWDASH, CLIP_SWTHRUST, CLIP_AX1, CLIP_AX2, CLIP_AX3, CLIP_AXPOWER, CLIP_MC1, CLIP_MC2, CLIP_MC3, CLIP_MCPOWER,
               CLIP_KICK, CLIP_SHBASH,
               /* defesa: pancada no escudo, aparar; arma atravessada (sem escudo) e antebracos (sem arma) */
               CLIP_BLOCK_HIT, CLIP_PARRY, CLIP_WGUARD, CLIP_WGUARD_HIT, CLIP_WPARRY, CLIP_FGUARD, CLIP_FGUARD_HIT,
               CLIP_ROLL, CLIP_HOP_L, CLIP_HOP_R, CLIP_HOP_B,
               /* levando golpes (HIT = vindo da esquerda) */
               CLIP_HIT_R, CLIP_STAGGER, CLIP_PARRIED, CLIP_DOWN,
               /* bandidos com adagas */
               CLIP_DG_IDLE, CLIP_DG1, CLIP_DG2, CLIP_DG3,
               /* arco na mao: parado em guarda, andando, trotando, correndo; sacar e guardar; parado descansando (sem inimigo por perto) */
               CLIP_BW_IDLE, CLIP_BW_WALK, CLIP_BW_RUN, CLIP_BW_SPRINT, CLIP_BW_DRAW, CLIP_BW_STOW, CLIP_BW_RELAX,
               /* trote (entre andar e correr), sem e com o arco na mao */
               CLIP_JOG, CLIP_BW_JOG,
               /* arma nas duas maos (tools/duas.py): em guarda, andando, defendendo; espada; machado e maca */
               CLIP_TW_IDLE, CLIP_TW_WALK, CLIP_TW_JOG, CLIP_TW_RUN, CLIP_TW_SPRINT, CLIP_TW_GUARD, CLIP_TW_GUARD_HIT, CLIP_TW_PARRY,
               CLIP_TW_HOP, CLIP_TW_HIT, CLIP_TW_HIT_R, CLIP_TW_STAGGER, CLIP_TW_KICK, CLIP_TW_JUMP, CLIP_TW_FALL, CLIP_TW_LAND, CLIP_TW_RELAX,
               CLIP_TW1, CLIP_TW2, CLIP_TW3, CLIP_TWPOWER, CLIP_TWDASH, CLIP_TWTHRUST, CLIP_TH1, CLIP_TH2, CLIP_TH3, CLIP_THPOWER,
               /* arma numa mao e escudo no braco: andando, trotando, correndo, disparando; de pe com calma, com e sem escudo */
               CLIP_SH_WALK, CLIP_SH_JOG, CLIP_SH_RUN, CLIP_SH_SPRINT, CLIP_SH_STAND, CLIP_TW_STAND,
               CLIP_DG_RUN,     /* bandido correndo com as adagas */
               CLIP_COUNT } SkinClipId;

/* estado de animacao de uma instancia, com transicao suave entre clipes */
typedef struct SkinAnim_ {
    int clip, prev;
    float t, prev_t, blend, speed;
    float fade;                  /* mistura por segundo: 7 = 0,14 s (skin_fade muda) */
    /* camada das pernas (opcional): quadril e pernas vem de 'legs' com peso legs_w;
       o tronco continua neste clipe, levado junto com o quadril (atacar andando, andar de lado) */
    const struct SkinAnim_ *legs;
    float legs_w;
    float jaw;                   /* abertura da boca 0..1 (so modelos com mandibula) */
    float corpo[3];              /* fisico: quanto engrossam bracos e pernas, a largura e a fundura do tronco (0 = o do modelo). skin_init nao mexe */
    float duas;                  /* 0..1: a mao esquerda presa no cabo da arma, logo atras da direita (heroi sem escudo) */
    float gira;                  /* quanto o cabo da arma rodou dentro da mao direita (rad) */
    float incl, tomba;           /* o tronco inclinado para a frente e para o lado direito (rad), por cima do clipe */
    /* opcional: SKIN_QF floats de quem usa. Quando um clipe entra no meio da mistura de outros dois, a pose daquele instante fica guardada
       aqui e o novo parte dela (sem isto o corpo pulava). foto_on: 0 nao, 1 tirar, 2 em uso, 3 tirar com a que estava em uso no meio */
    float *foto;
    int foto_on, f_clip, f_prev;
    float f_t, f_prev_t, f_blend;
} SkinAnim;

/* aparencia escolhida pelo jogador: tom de pele (multiplicador 0..1) e cor do cabelo */
/* armor: 7 cores (botas, barra da calca, calca, cinto, tronco, manga, antebraco) ou NULL. Nas roupas com textura
   propria: 7 tintas por regiao (outfit.h), 128 = cor da textura, r < 0 = sem a peca */
/* sem armadura (armor NULL): pele a mostra e roupa de baixo na cor under */
/* iris: cor dos olhos (128 = neutro). couro e barba: 0..1, quanto a raiz do cabelo e da barba escurece a pele (cabeca raspada, barba por
   fazer, e por baixo do cabelo para nao aparecer pele entre as mechas) */
/* rosto: ajustes ja preparados (rosto.h) ou NULL; rv: o ver[1..3] deles, para saber quando refazer as malhas */
/* marca: desenhos na pele do rosto (marcas.h): idade 0 a 2, sardas 0 a 2, maquiagem (1 olhos, 2 boca, 3 os dois), cicatriz, pintura, tinta dela */
enum { LM_IDADE, LM_SARDAS, LM_MAQUIAGEM, LM_CICATRIZ, LM_PINTURA, LM_TINTA, LM_N = 8 };
/* semcolo: 1 = o corpo ja traz o peito e os ombros (roupa de baixo): os triangulos do colo da cabeca (regiao REG_COLO) nao aparecem */
#define REG_COLO 15
typedef struct { Col skin; Col hair; const Col *armor; Col under; Col iris; float couro, barba; const struct Rosto_ *rosto; int rv[3]; unsigned char marca[LM_N]; int semcolo; int musculo; } SkinLook;      /* musculo: -5 a 5, nas malhas com SkinMesh.mus */

/* partes dos modelos do heroi: 0 corpo (sem a cabeca), cabelo e barba (cabeca.h troca as malhas), depois os equipamentos */
enum { HP_HAIR = 1, HP_BEARD, HP_MARCAS,                      /* HP_MARCAS: desenhos na pele do rosto (SkinLook.marca), so de perto */
       HP_LASHES = 5,                    /* HP_LASHES: cilios do olho aberto (na piscada vem os de HP_LIDS) */
       HP_BOW, HP_QUIVER,                                      /* arco e aljava (arco.h) */
       HP_WPN_IRON, HP_WPN_STEEL, HP_WPN_AXE, HP_WPN_MACE,
       HP_SHD_WOOD, HP_SHD_IRON,
       HP_UNDER, HP_ARROW,                                     /* ARROW = flecha na mao ou na corda */
       HP_SHE_IRON, HP_SHE_STEEL, HP_SHE_AXE, HP_SHE_MACE,     /* armas embainhadas no quadril */
       HP_SCAB_IRON, HP_SCAB_STEEL, HP_SHB_WOOD, HP_SHB_IRON,  /* bainhas e escudos nas costas */
       HP_HEAD, HP_SAIA, HP_OF_P2, HP_OF_R,                    /* cabeca, saia do vestido (saia.h) e a roupa inteira */
       HP_BODY_IRON, HP_BODY_STEEL,                            /* corpo sem o que a armadura de ferro/aco esconde */
       HP_LIDS,                                                /* palpebras fechadas (so quando pisca) */
       HP_MOUTH };                                             /* boca aberta (so enquanto fala) */

/* ossos que nenhuma malha do corpo usa (pontas de dedo): servem ao arco (empunhadura, braco de cima, braco de baixo, corda), a flecha e a
   aljava. Quem desenha escreve a posicao deles em skin_bones() depois de animar */
enum { BO_ARCO = 22, BO_CIMA = 26, BO_BAIXO = 30, BO_CORDA = 46, BO_FLECHA = 50, BO_ALJAVA = 54, BO_ESCUDO = 64, BO_ARMA = BO_FLECHA };
/* BO_ARMA: espada, machado e maca na mao direita (a flecha so aparece com elas guardadas); SkinAnim.gira roda a arma dentro da mao.
   BO_ESCUDO (ponta do pe direito, tambem livre): escudo nas costas. Sem ninguem escrever nele, acompanha a coluna, com espaco para o arco */
extern const float skin_pega[2][3];                    /* meio do cabo de uma arma na mao direita fechada, na pose de ligacao [homem, mulher]; na esquerda, x com o sinal trocado */
extern const float escudo_perto[2][13];                 /* armas_data.c: como encostar o escudo em cada roupa */

/* partes que usam a textura da cabeca */
#define HP_CABECA ((1u << HP_HEAD) | (1u << HP_HAIR) | (1u << HP_BEARD) | (1u << HP_LASHES) | (1u << HP_LIDS) | (1u << HP_MOUTH))

/* matrizes dos ossos (pose de bind -> personagem) deste instante; valem ate a proxima pose, e os BO_* podem ser escritos */
float (*skin_bones(const SkinModel *m, const SkinAnim *a))[12];
/* mistura de duas posicoes rigidas (giro e lugar): o = A (w = 0) .. B (w = 1) */
void skin_mix_frame(float *o, const float *A, const float *B, float w);

/* contadores do quadro (medidor): partes desenhadas pelo EE, personagens inteiros pelo EE */
void skin_vu_release(const SkinModel *m, unsigned keep);
/* troca as malhas de uma parte (roupas que dividem a mesma parte); solta as da VU1 da malha antiga */
void skin_set_part(const SkinModel *m, int part, const SkinMesh *l0, const SkinMesh *l1);
void skin_stat_reset(void);
int skin_stat_ee(void);
int skin_stat_full(void);
int skin_stat_part(void);    /* indice da ultima parte desenhada pelo EE */

int skin_tem_marca(const SkinLook *l);
void skin_marcas_init(void);                 /* antes de skin_vu_prepare_lazy: poe HP_MARCAS nos herois */

extern const SkinModel skin_hero_m, skin_hero_f, skin_draugr, skin_wolf;
extern const SkinModel skin_fox, skin_deer, skin_stag, skin_husky, skin_cow, skin_bull;   /* animais (tools/build_animais.py) */
#define SKIN_ALL_PARTS 0xFFFFFFFFu

void skin_init(SkinAnim *a, int clip);
/* troca de clipe (restart = recomeca mesmo se ja for o atual) */
void skin_play(SkinAnim *a, int clip, int restart, float speed);
void skin_play_sync(SkinAnim *a, const SkinModel *m, int clip, float speed);
float skin_clip_len(const SkinModel *m, int clip);      /* duracao em segundos */
/* o proximo skin_draw sai inclinado: subir/descer (positivo = frente para cima) e tombar para o lado (positivo = esquerda para cima) */
void skin_tilt(float sobe, float tomba);
void skin_fade(SkinAnim *a, float secs);     /* duracao da mistura da troca que acabou de ser feita */
float skin_len(const SkinModel *m, int clip);                    /* duracao do clipe em segundos */
/* quanto o corpo anda entre dois instantes do clipe (x para a esquerda dele, z para a frente) */
void skin_root(const SkinModel *m, int clip, float t0, float t1, float *dx, float *dz);
/* um osso no instante t de um clipe, sem mistura (rastro da lamina): 3x4 no espaco do personagem */
void skin_clip_bone(const SkinModel *m, int clip, float t, int bone, float out[12]);
void skin_update(SkinAnim *a, const SkinModel *m, float dt);
int  skin_finished(const SkinAnim *a, const SkinModel *m);

/* desenha; tint mistura uma cor (ex.: vermelho de dano) com quantidade amt */
void skin_draw(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale,
               Col tint, float amt, unsigned parts, const SkinLook *look);
/* posicao no mundo de uma ancora (olhos, maos) no ultimo skin_draw desse modelo */
V3 skin_anchor(const SkinModel *m, const SkinAnim *a, int idx, V3 pos, float yaw, float scale);
/* todas as ancoras de uma vez (calcula a pose so uma vez) */
/* prepara as malhas deste modelo para a VU1 (na carga do jogo) */
void skin_vu_prepare(const SkinModel *m, const SkinLook *look);

/* aparencia fixa de um morador (modelo + cores + partes), com malhas proprias na VU1; -1 se nao couber */
void skin_vu_prepare_lazy(const SkinModel *m, const SkinLook *look);
/* streaming de um modelo inteiro (bichos): pronta?, monta as partes que faltam, solta todas */
int  skin_vu_model_ready(const SkinModel *m);
int  skin_vu_model_build(const SkinModel *m);
void skin_vu_model_free(const SkinModel *m);
int  skin_variant(const SkinModel *m, const SkinLook *look, unsigned parts);
/* roupa com textura propria desta aparencia: malhas de perto e de longe no lugar da parte part, e a imagem (TexImage).
   A malha do modelo naquela parte nao muda (o heroi usa a mesma vaga) */
void skin_variant_wear(int v, int part, const SkinMesh *near_, const SkinMesh *far_, const void *tex);
/* troca uma parte desta aparencia (cabelo, barba); malhas de perto e de longe */
void skin_variant_part(int v, int part, const SkinMesh *near_, const SkinMesh *far_);
/* cabecas: 1 = alguem com o rosto perto da camera (conversa, loja, menus com o heroi): imagem inteira. Vale para o quadro todo */
void skin_heads_near(int on);
/* ar do quadro para os cabelos compridos: tempo passado (0 = parado) e vento (m/s). Chamar uma vez por quadro, antes de desenhar */
void skin_hair_air(float dt, V3 vento);
/* desenha as cabecas com textura e os cabelos que ficaram esperando: chamar depois de todos os personagens do quadro */
void skin_heads_flush(void);
const void *skin_variant_tex(int v);         /* para desenhar em sequencia quem usa a mesma textura */
const SkinModel *skin_variant_model(int v);
int  skin_variant_stream(int v, int want);   /* malhas da aparencia: 0 solta, 1 so a de longe, 2 perto e longe (uma por chamada) */
int  skin_variant_level(int v);              /* o que esta montado: 0, 1 ou 2 */
int  skin_variant_ready(int v);
void skin_draw_variant(int v, const SkinAnim *a, V3 pos, float yaw, float scale);
/* como skin_draw_variant, sem as partes em hide (ex.: palpebras fora da piscada) */
void skin_draw_variant_hide(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide);
/* como skin_draw_variant, misturando tint com quantidade amt (ex.: corpo morto dissolvendo na neblina) */
void skin_draw_variant_tint(int v, const SkinAnim *a, V3 pos, float yaw, float scale, Col tint, float amt);
void skin_draw_variant_hide_tint(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide,
                                 Col tint, float amt);
void skin_anchors(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale, V3 out[ANC_COUNT]);
/* osso no mundo (ultimo pose desse modelo): um ponto p da pose de ligacao preso ao osso vai para
   o->t + o->c[0]*p.x + o->c[1]*p.y + o->c[2]*p.z (render.h: m_pt). Para armas desenhadas a parte (arco, adaga) */
void skin_bone_frame(const SkinModel *m, const SkinAnim *a, int bone, V3 pos, float yaw, float scale,
                     float out[12]);

#endif
