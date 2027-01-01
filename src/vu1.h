/* Lendas do Norte - caminho de desenho pela VU1 (microprograma vu1_draw.vsm)
   Malhas ficam prontas na memoria; por quadro o EE so envia matrizes e chamadas. */
#ifndef VU1_H
#define VU1_H

#define VU1_MAX_BONES 65
#define VU1_ARENA_QW ((9 + 4 * VU1_MAX_BONES) * 32)      /* matrizes de tudo o que tem matriz propria num quadro: 14 qwords por objeto, 269 por pessoa */

int  vu1_init(void);                 /* 1 se a VU1 esta disponivel */
int  vu1_ready(void);                /* microprograma carregado */
int  vu1_active(void);               /* disponivel e ligada pelo jogador */
#ifdef HOST_BUILD
int  vu1_skin_ready(void);           /* no PC os personagens vao pelo EE (a VU1 de mentira so desenha cenario) */
#else
#define vu1_skin_ready vu1_ready
#endif
void vu1_set_enabled(int on);
int  vu1_enabled(void);

/* ---- construcao de malhas (na carga do jogo) ----
   cada vertice e um canto de triangulo (3 vertices por triangulo, em ordem) */
int  vu1_mesh_begin(int max_verts);   /* montagem com copia: vertices e vu1_mesh_end */
/* montagem em duas passadas, sem copia: vu1_mesh_begin2, um vu1_mesh_tri por triangulo (0, vu1_tex_metal ou vu1_tex_fit),
   vu1_mesh_layout (0 = nao coube) e entao os vertices, na mesma ordem, e vu1_mesh_end */
int  vu1_mesh_begin2(int max_tris);
int  vu1_build_id(void);              /* numero da montagem em andamento: quem monta em varios quadros ve se outra malha tomou o lugar */
/* logo depois de um dos dois: os lotes com textura vao em vertices compactos (18 bytes em vez de 64). Posicoes em unidades de esc
   metros a partir de (x, y, z), ate 32767 para cada lado; u e v de cada face entre -8 e 8. So para cenario */
void vu1_mesh_compact(float x, float y, float z, float esc);
/* logo depois de vu1_mesh_begin2: malha de personagem, com o vertice em 24 bytes (vu1_comp.h). Desenhada so depois de vu1_begin_char,
   vu1_skin_prepare ou vu1_skin_again; posicoes ate 2 m da origem do modelo */
void vu1_mesh_char(void);
/* depois de vu1_mesh_layout, para escrever o proximo triangulo direto no lote: comeco do lote, tipo (CSK_*) e vertices dele; devolve o indice
   do primeiro vertice do triangulo no lote, ou -1 */
int  vu1_char_tri(unsigned char **blk, int *tipo, int *n);
void vu1_mesh_density(float chao, float rocha);      /* texels por metro da textura do chao e da pedra nesta malha compacta (mipmap) */
void vu1_mesh_tri(int kind);
void vu1_mesh_quad(int kind);         /* quadrilatero de cenario: 4 vertices em volta em vez de 6; kind = vu1_tex_static(tex), nao 0 */
int  vu1_tex_static(int tex);
int  vu1_mesh_layout(void);
int  vu1_tex_metal(int tex);
int  vu1_tex_fit(int tex);
void vu1_mesh_vertex(float x, float y, float z, float w0,
                     float nx, float ny, float nz, float amb,
                     float r, float g, float b, int bone0, int bone1);
/* vertice de geometria estatica com textura (ja iluminado; tex = TX_*) */
void vu1_mesh_vertex_metal(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                           float r, float g, float b, int bone0, int bone1, int tex);
/* vertice de skinning com textura propria (roupas, TX_IS_FIT): luz e ossos como o comum, u,v do modelo */
void vu1_mesh_vertex_skin_tex(float x, float y, float z, float w0, float nx, float ny, float nz, float amb,
                              float r, float g, float b, int bone0, int bone1, float u, float v, int tex);
void vu1_mesh_vertex_tex(float x, float y, float z, float r, float g, float b, float u, float v, int tex);
/* o mesmo com a luz fixa dos lampioes (0 a 255; negativo = vidro que acende) para vu1_mesh_lamps */
void vu1_mesh_vertex_lamp(float x, float y, float z, float r, float g, float b, float u, float v, int tex, float lamp);
int  vu1_mesh_end(void);
int  vu1_mesh_count(void);            /* malhas montadas (medidor) */
void vu1_mesh_free(int mesh);         /* libera a malha (a vaga e reaproveitada) */
extern int vu1_hang_count;            /* vezes que a VU1/GS travou e foi reiniciada (medidor) */
void vu1_after_reset(void);
void vu1_set_ambient_tint(float r, float g, float b, float amt);   /* noite (0 = dia) */          /* PS2: depois de reiniciar VIF1/VU1 (plat_gpu_reset) */
extern int vu1_fail_count;            /* malhas que nao couberam na memoria (medidor) */             /* devolve o indice da malha, ou -1 */
/* troca a cor de um vertice ja gravado (aparencia do heroi) */
void vu1_mesh_set_color(int mesh, int vertex, float r, float g, float b);
/* lotes com a textura da cabeca passam a usar tex (TX_HEAD ou TX_HEADFAR) */
void vu1_mesh_head_tex(int mesh, int tex);
/* luz fixa dos lampioes nos vertices com textura de uma malha estatica, com forca k (0 = nada) e glass nos vidros. Apaga a das fogueiras */
void vu1_mesh_lamps(int mesh, float k, float glass);
/* luz das fogueiras nos vertices de uma malha compacta do mundo (posicoes no mundo). vu1_luz_lista mede os n fogos L (x, y, z, raio: queda
   suave e meia-Lambert) e anota, para cada vertice alcancado, onde fica a luz dele, a que ja tinha e o peso do fogo; por quadro,
   vu1_luz_poe so escreve base + tab[fogo][peso]. tab = 0 devolve a luz que havia. Um vertice com dois fogos sao duas entradas seguidas */
typedef struct { void *p; unsigned char b[3], w, f; } LuzV;      /* f: o fogo; com 128, soma com a entrada de antes */
int  vu1_luz_lista(int mesh, const float (*L)[7], int n, LuzV *out, int max);
void vu1_luz_poe(const LuzV *v, int n, const unsigned char (*tab)[256][3]);
int  vu1_mesh_ger(int mesh);          /* numero da montagem desta malha: muda quando a vaga passa a ser de outra; 0 = vaga livre */
void vu1_static_dirty(void);   /* a proxima malha estatica reenvia as constantes (tinta mudou) */
/* reescreve posicao e normal (malha sem textura, ja no espaco do osso 0) */
void vu1_mesh_set_pos(int mesh, int vertex, float x, float y, float z, float nx, float ny, float nz);
void vu1_mesh_set_positions(int mesh, const unsigned short *idx, const unsigned char *tri_flags,
                            const float (*p)[3], const float (*n)[3]);
int  vu1_frame_id(void);
/* lotes de uma malha (para desenhar so os longe da camera pela VU1 e o resto pelo EE) */
int  vu1_mesh_batches(int mesh);
const float *vu1_batch_sphere(int mesh, int b);              /* x, y, z, raio (modelo) */
/* os vertices de um lote de cenario, para o EE desenhar o que encosta na camera: 16 floats cada (x y z 1, luz somada, -, cor,
   -, u v, -, -), 3 por triangulo ou, com quad, 4 por quadrilatero na ordem 1 0 2 3 */
const float *vu1_batch_verts(int mesh, int b, int *nverts, int *quad, int *tex);
/* o mesmo aos pedacos, para o lote que encosta na camera: a textura, so as posicoes ja na camera, um vertice inteiro */
int  vu1_batch_tex(int mesh, int b);
int  vu1_batch_view(int mesh, int b, const float *MV, float *out, int passo, int *quad, int *tex);
const float *vu1_batch_vert(int mesh, int b, int i);
int  vu1_room(int qw);
void vu1_draw_batch(int mesh, int b);             /* muda a cada vu1_frame_begin */

/* ---- por quadro ---- */
void vu1_frame_begin(void);
/* parametros de camera/neblina comuns a todas as chamadas do quadro */
void vu1_set_camera(const float view[12], float fx, float fy, float cx, float cy,
                    float near_, float fog_near, float fog_far, const float fog_rgb[3],
                    const float light_view[3]);
void vu1_set_cam_pos(float x, float y, float z);
/* neblina do que for desenhado a seguir: a + b * z, entre 0 (sem) e 1 */
void vu1_set_fog(float a, float b);
/* geometria estatica (terreno, cenario) ja iluminada: matriz = camera */
void vu1_draw_static(int mesh);
void vu1_begin_static(void);         /* depois dele, vu1_draw_batch desenha lotes de malhas compactas do mundo */
/* modo imediato: quadrilateros com textura montados neste quadro, 4 vertices em volta de cada um (como numa malha compacta) */
void vu1_imm_begin(int tex, float x, float y, float z, float esc);
void vu1_imm_vertex(float x, float y, float z, float r, float g, float b, float u, float v);
void vu1_imm_end(void);
/* matrizes do ultimo vu1_begin_skinned (valem ate o fim do quadro) e a volta a elas, para desenhar mais tarde outra parte do mesmo
   personagem sem refazer a pose (as cabecas, ver skin.c) */
const float *vu1_skin_prepare(const float (*bone_view)[12], int nbones, float kd, float tint_r, float tint_g, float tint_b, float tint_amt, int *qw);
const float *vu1_skin_block(int *qw);
void vu1_skin_again(const float *blk, int qw);
/* matrizes osso->camera (3x4 por linha): begin_skinned para cenario e modelos rigidos, begin_char para as malhas de vu1_mesh_char */
void vu1_begin_skinned(const float (*bone_view)[12], int nbones, float kd,
                       float tint_r, float tint_g, float tint_b, float tint_amt);
void vu1_begin_char(const float (*bone_view)[12], int nbones, float kd,
                    float tint_r, float tint_g, float tint_b, float tint_amt);
void vu1_draw_skinned(int mesh);
/* poe no pacote do quadro, neste ponto da ordem de desenho, um pacote GIF pronto (textura de roupa): a VU1 termina
   o que ja recebeu, o GS recebe a imagem e so depois vem o proximo desenho. gs alinhado a 16 bytes; 0 = nao coube */
int  vu1_stream(const void *gs_packet, int qw);
void vu1_frame_kick(void);           /* fecha o quadro e manda o que falta */
void vu1_frame_wait(void);
/* manda para a VU1 o que ja foi montado deste quadro, se ela estiver sem nada para receber e houver pelo menos min triangulos novos */
void vu1_frame_push(int min);
int  vu1_frame_busy(void);           /* a VU1 ainda recebe ou espera algum pedaco */
void vu1_frame_drena(void);          /* para a VU1 no meio do quadro: o GIF fica livre */
extern int vu1_junto;                /* 1 = a VU1 desenha enquanto o EE monta; 0 = em serie */
int  vu1_tri_count(void);

#endif
