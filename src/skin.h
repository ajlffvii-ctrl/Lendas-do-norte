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
    const unsigned char *flags;  /* ntris: 1 plano, 2 dois lados, 4 emissivo, 8 pele, 16 cabelo, 32 metal, 64 textura da roupa */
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
} SkinMesh;

typedef struct {
    int nframes;
    float fps;
    int loop;
    const short *mats;           /* nframes*nbones*12 (3x4 por linha); rotacao /32767, deslocamento /8192 */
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
               CLIP_RISE, CLIP_SLAM } SkinClipId;

/* estado de animacao de uma instancia, com transicao suave entre clipes */
typedef struct SkinAnim_ {
    int clip, prev;
    float t, prev_t, blend, speed;
    /* camada das pernas (opcional): quadril e pernas vem de 'legs' com peso legs_w;
       o tronco continua neste clipe, levado junto com o quadril (atacar andando, andar de lado) */
    const struct SkinAnim_ *legs;
    float legs_w;
    float jaw;                   /* abertura da boca 0..1 (so modelos com mandibula) */
} SkinAnim;

/* aparencia escolhida pelo jogador: tom de pele (multiplicador 0..1) e cor do cabelo */
/* armor: 7 cores (botas, barra da calca, calca, cinto, tronco, manga, antebraco) ou NULL. Nas roupas com textura
   propria: 7 tintas por regiao (outfit.h), 128 = cor da textura, r < 0 = sem a peca */
/* sem armadura (armor NULL): pele a mostra e roupa de baixo na cor under */
typedef struct { Col skin; Col hair; const Col *armor; Col under; } SkinLook;

/* partes dos modelos do heroi: 0 corpo, 1..4 cabelos/barba, depois os equipamentos */
enum { HP_LASHES = 5, HP_ARM_IRON,   /* HP_LASHES: cilios do olho aberto (na piscada vem os de HP_LIDS) */
       HP_ARM_STEEL, HP_WPN_IRON, HP_WPN_STEEL, HP_WPN_AXE, HP_WPN_MACE,
       HP_SHD_WOOD, HP_SHD_IRON,
       HP_UNDER, HP_COVER,                                     /* COVER = pele/roupa sob a roupa de baixo */
       HP_SHE_IRON, HP_SHE_STEEL, HP_SHE_AXE, HP_SHE_MACE,     /* armas embainhadas no quadril */
       HP_SCAB_IRON, HP_SCAB_STEEL, HP_SHB_WOOD, HP_SHB_IRON,  /* bainhas e escudos nas costas */
       HP_HEAD, HP_OF_P1, HP_OF_P2, HP_OF_R,                   /* moradores: cabeca + roupa inteira */
       HP_BODY_IRON, HP_BODY_STEEL,                            /* corpo sem o que a armadura de ferro/aco esconde */
       HP_LIDS,                                                /* palpebras fechadas (so quando pisca) */
       HP_MOUTH };                                             /* boca aberta (so enquanto fala) */

/* contadores do quadro (medidor): partes desenhadas pelo EE, personagens inteiros pelo EE */
void skin_vu_release(const SkinModel *m, unsigned keep);
/* troca as malhas de uma parte (roupas que dividem a mesma parte); solta as da VU1 da malha antiga */
void skin_set_part(const SkinModel *m, int part, const SkinMesh *l0, const SkinMesh *l1);
void skin_stat_reset(void);
int skin_stat_ee(void);
int skin_stat_full(void);
int skin_stat_part(void);    /* indice da ultima parte desenhada pelo EE */

extern const SkinModel skin_hero_m, skin_hero_f, skin_draugr, skin_wolf, skin_bear;
#define SKIN_ALL_PARTS 0xFFFFFFFFu

void skin_init(SkinAnim *a, int clip);
/* troca de clipe (restart = recomeca mesmo se ja for o atual) */
void skin_play(SkinAnim *a, int clip, int restart, float speed);
void skin_play_sync(SkinAnim *a, const SkinModel *m, int clip, float speed);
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
int  skin_variant(const SkinModel *m, const SkinLook *look, unsigned parts);
/* roupa com textura propria desta aparencia: malhas de perto e de longe no lugar da parte part, e a imagem (TexImage).
   A malha do modelo naquela parte nao muda (o heroi usa a mesma vaga) */
void skin_variant_wear(int v, int part, const SkinMesh *near_, const SkinMesh *far_, const void *tex);
const void *skin_variant_tex(int v);         /* para desenhar em sequencia quem usa a mesma textura */
const SkinModel *skin_variant_model(int v);
int  skin_variant_stream(int v, int want);   /* malhas da aparencia: 0 solta, 1 so a de longe, 2 perto e longe (uma por chamada) */
int  skin_variant_level(int v);              /* o que esta montado: 0, 1 ou 2 */
int  skin_variant_ready(int v);
void skin_draw_variant(int v, const SkinAnim *a, V3 pos, float yaw, float scale);
/* como skin_draw_variant, sem as partes em hide (ex.: palpebras fora da piscada) */
void skin_draw_variant_hide(int v, const SkinAnim *a, V3 pos, float yaw, float scale, unsigned hide);
void skin_anchors(const SkinModel *m, const SkinAnim *a, V3 pos, float yaw, float scale, V3 out[ANC_COUNT]);
/* osso no mundo (ultimo pose desse modelo): um ponto p da pose de ligacao preso ao osso vai para
   o->t + o->c[0]*p.x + o->c[1]*p.y + o->c[2]*p.z (render.h: m_pt). Para armas desenhadas a parte (arco, adaga) */
void skin_bone_frame(const SkinModel *m, const SkinAnim *a, int bone, V3 pos, float yaw, float scale,
                     float out[12]);

#endif
