/* Camada de plataforma: PS2 (gsKit + libpad) ou PC de teste (host) */
#ifndef PLATFORM_H
#define PLATFORM_H

typedef struct {
    float lx, ly, rx, ry;   /* -1..1; ly < 0 = para cima */
    unsigned buttons;       /* botoes pressionados */
} Input;

enum {
    BTN_UP = 1 << 0, BTN_DOWN = 1 << 1, BTN_LEFT = 1 << 2, BTN_RIGHT = 1 << 3,
    BTN_CROSS = 1 << 4, BTN_SQUARE = 1 << 5, BTN_TRIANGLE = 1 << 6, BTN_CIRCLE = 1 << 7,
    BTN_L1 = 1 << 8, BTN_R1 = 1 << 9, BTN_L2 = 1 << 10, BTN_R2 = 1 << 11,
    BTN_START = 1 << 12, BTN_SELECT = 1 << 13, BTN_L3 = 1 << 14, BTN_R3 = 1 << 15
};

/* Vertice ja projetado na tela. q = 0..1 (1 = mais perto) */
typedef struct {
    float x, y, q;
    unsigned char r, g, b;
    unsigned char f;        /* neblina do GS (so triangulos com textura): 255 = sem neblina */
    float u, v;             /* coordenadas de textura (repete a cada 1.0) */
} SV;

int  plat_init(void);
int  plat_width(void);
int  plat_height(void);
int  plat_running(void);
void plat_input(Input *in);
void plat_begin(unsigned char r, unsigned char g, unsigned char b);
void plat_tri(const SV *a, const SV *b, const SV *c);
/* triangulo com textura (modula a cor do vertice) e neblina por vertice (SV.f) */
void plat_tri_tex(const SV *a, const SV *b, const SV *c, int tex);
/* envia as texturas (tex.h) para a memoria de video; 1 = ok */
int  plat_tex_init(void);
/* troca a imagem de uma vaga dinamica (so TX_OUTFIT, 256x256): espera o desenho em andamento acabar */
void plat_tex_set(int tex, const void *image);   /* image = const TexImage * */
/* roupa de morador: a imagem que os lotes TX_NPC (perto) ou TX_NPCFAR (longe) desenhados daqui em diante vao usar.
   No PS2 ela vai para a memoria de video no meio do quadro, na ordem do desenho (nada se ja estiver la) */
void plat_outfit_npc(const void *image, int far_);
/* o mesmo com um pedaco do mapa (carta_tex, carta_data.h), para as malhas TX_CARTA desenhadas daqui em diante */
void plat_carta_tex(const void *image);
/* antes (1) e depois (0) das malhas de cabelo e barba da VU1: com 1, o ponto quase transparente mistura com o que ja esta na tela e nao
   grava a profundidade, entao as pontas dos fios saem macias */
void plat_hair_state(int on);
/* a textura serve para triangulos montados pelo EE? (as de morador so valem dentro do pacote da VU1) */
int plat_tex_queue(int tex);
/* registrador TEX0 da textura para os lotes da VU1 (0 = textura indisponivel) */
unsigned long long plat_tex0(int tex);
/* TEX0, TEX1 (mipmap) e MIPTBP1 da textura; 0 se ela nao estiver na VRAM */
int plat_tex_regs(int tex, unsigned long long r[3]);
/* cor da neblina do GS (triangulos com textura) */
void plat_set_fog(unsigned char r, unsigned char g, unsigned char b);
/* retangulo 2D sempre por cima do 3D (HUD) */
void plat_rect(float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b);
/* particula: quadrado na tela com uma celula (0..3) do atlas de efeitos TX_FX; vai para o fim do
   quadro (depois de toda a cena 3D), com teste de profundidade e sem gravar nela.
   a = opacidade 0..128; additive = soma a luz (fogo, brilho) em vez de misturar (fumaca, sangue) */
#define FX_FIRE 0
#define FX_SMOKE 1
#define FX_GLOW 2
#define FX_BLOOD 3
/* nuvens: tiras de triangulos ja na tela com a folha TX_CLOUDS. a: opacidade (0 a 128), f: neblina (255 = sem). Nao gravam a profundidade */
typedef struct { float x, y, q, u, v; unsigned char a, f; } CeuV;
void plat_ceu_tira(const CeuV *v, int n);
void plat_ceu_paleta(const unsigned int *pal);     /* as 256 cores da folha (RGBA, A ate 0x80); vale para o que for desenhado depois */
/* troca a imagem de TX_CLOUDS: 256 x linhas (192: o ceu; 128: o tapete do mapa, que repete). So envia quando muda; depois dela, a paleta */
int plat_ceu_folha(const unsigned char *idx, int linhas);
/* reflexo na agua: misturado ao fundo (r = opacidade 0 a 128, cor = g,g,b; tex 0 = sem textura); fica para depois da VU1 (a agua e desenhada
   por ela) e testa a profundidade sem gravar */
void plat_refl_tri(const SV *a, const SV *b, const SV *c, int tex);
/* sombra no chao: triangulo ja projetado (u, v no atlas de particulas), escurece o fundo com alfa */
void plat_shadow_tri(const SV *a, const SV *b, const SV *c, unsigned char alpha);
void plat_sprite(float sx, float sy, float q, float half, int cell,
                 unsigned char r, unsigned char g, unsigned char b, unsigned char a, int additive);
/* chamas: retangulos de pe somados a cena, com os quadros de chama_data.h. plat_flame_img diz os quatro quadros (tile 0 a 3) que valem
   neste desenho; centro e meias medidas em pixels, flip = espelhada, a = 0..128. Testa a profundidade sem gravar; antes das particulas */
void plat_flame_img(const unsigned char *const quadros[4]);
void plat_flame(float sx, float sy, float hw, float hh, float q, int tile, int flip, int a);
/* arvore ou conjunto de arvores de longe: cell 0 a 3 = quadro de TX_TREEIMP, 4 ou 5 = metade de cima ou de baixo de TX_CONJ; + 8 = espelhado */
void plat_tree_sprite(float sx, float sy, float hw, float hh, float q, int cell, int shade, float fog, int mip);
/* ---------- desenho 2D: HUD e menus (usar as funcoes de ui.h) ----------
   Vai para o fim do quadro, por cima de tudo, com transparencia. A ordem e: formas de cor; icones; letras e mascaras; formas do topo. Dentro
   de cada grupo vale a ordem das chamadas. x, y em pixels da tela, u, v em pontos do atlas (ui_data.h), a = 0..128 */
enum { UI_FORMA, UI_ICONE, UI_CINZA, UI_LETRA, UI_MASC, UI_TOPO };
typedef struct { float x, y, u, v; unsigned char r, g, b, a; } UiV;
void plat_ui_quad(int camada, const UiV *v);                      /* 4 vertices em tira: a cor varia entre eles */
void plat_ui_rect(int camada, const UiV *a, const UiV *b);        /* cantos opostos; uma cor so (a do primeiro) */
/* o que o EE desenhou ate aqui (o fundo da tela: cor, ceu, nuvens) ja pode ir para o GS, e dali em diante a VU1 desenha enquanto o EE ainda monta o
   resto da cena. O que o EE desenhar depois fica para quando ela acabar */
void plat_cena(void);
int plat_gs_livre(void);             /* o fundo ja foi e o GS acabou: o GIF e da VU1 */
void plat_end(void);
/* tempo do ultimo quadro em segundos */
float plat_dt(void);
/* tempo de processamento do ultimo quadro, sem a espera do vsync (ms) */
float plat_work_ms(void);
float plat_wait_ms(void);
float plat_total_ms(void);           /* do comeco do quadro ate o GS acabar: tem que caber em 33 ms */
float plat_free_mb(void);
unsigned int plat_cycles(void);
/* diagnostico de travamento: etapa atual do quadro (plat_where) e do jogo (plat_where_game). Um vigia
   confere a cada segundo se os quadros andam; parado por 5 s, mostra uma tela com onde parou */
extern volatile int plat_where;
extern const char *volatile plat_where_game;
void plat_watchdog_start(void);
void plat_watchdog_hold(int on);    /* 1: operacao demorada (Memory Card), o vigia nao conta */
/* jogo salvo (PS2: Memory Card do slot 1; PC: arquivo). Gravar: 1 = ok, 0 = sem cartao/erro, -1 = cheio.
   Ler: bytes lidos (0 = nada salvo). plat_save_error: motivo do ultimo problema */
int  plat_save_init(void);
int  plat_save_write(const void *data, int size);
int  plat_save_read(void *data, int size);
const char *plat_save_error(void);
/* reinicia o caminho grafico (DMAs, VIF1, VU1, GIF, GS) quando uma espera passa de 0,5 s */
void plat_gpu_reset(void);
extern int plat_gpu_resets;
int plat_tex_ok(void);
float plat_queue_ms(void);          /* espera da fila do GS no meio do quadro (triangulos do EE) */              /* 0 = faltou memoria de video para as texturas */  /* contador de ciclos do EE (294,912 MHz) */

/* trabalho que pode esperar (malhas novas, terreno que vai entrar na janela): plat_end chama plat_fundo enquanto a VU1 desenha o quadro.
   Dentro dele, plat_sobra = ms que ainda cabem antes da hora de trocar a tela, e plat_custo = ms gastos desde t0 (plat_cycles). No PC o
   tempo e de mentira: cada tarefa gasta o seu custo nominal, para os testes darem sempre no mesmo */
extern void (*plat_fundo)(void);
float plat_sobra(void);
float plat_custo(unsigned int t0, float nominal);

#endif
