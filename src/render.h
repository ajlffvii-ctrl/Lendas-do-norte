#ifndef RENDER_H
#define RENDER_H

#include "mathx.h"

#define R_NEAR     0.25f
/* o sol da tarde, do sudoeste e baixo: acende as serras, o castelo, os paredoes e a falesia, que olham para o sul e o oeste */
#define SOL_X (-0.5206f)
#define SOL_Y 0.6608f
#define SOL_Z 0.5407f
#define R_DRAW_FAR 90.0f        /* pessoas, bichos e objetos pequenos; casas, arvores e o terreno vao mais longe */
/* neblina do ar: nada ate R_FOG_INI e depois 1 - exp(-(z - R_FOG_INI) / R_FOG_D) */
#define R_FOG_INI  45.0f
#define R_FOG_D    1500.0f

/* vertice em espaco de camera (x direita, y cima, z frente) com cor */
typedef struct {
    float x, y, z, r, g, b;
    int oc;                 /* bits dos planos de recorte que o vertice viola */
    float sx, sy, sq;       /* projecao pronta (valida quando oc == 0) */
    float u, v;             /* textura */
} VV;

/* calcula outcode e projecao de um vertice ja em espaco de camera */
void r_vv_prep(VV *v);
/* a VU1 aceita este vertice? (na frente do plano de perto e dentro da banda de guarda; ela larga a face que tem um fora) */
int  r_lote_fora(VV *v, int n, unsigned char *fora);
int  r_vu_inside(const VV *v);
/* matriz mundo -> camera (3x4 por linha), luz do sol em espaco de camera, neblina */
void r_view_matrix(float m[12]);
V3   r_sun_view(void);
void r_lente(float fx, float fy, float a, float b);     /* mapa: foco em pontos da tela e neblina a + b * z, ate o proximo r_begin */
float r_fog_factor(float z);
void  r_fog_at(float z);         /* a VU1 e o GS fazem a neblina em linha reta: escolhe o trecho da curva para o que esta a z metros */
int  r_sphere_in_view(V3 c, float radius);     /* como r_sphere_visible, sem limite de distancia */

/* captura de geometria estatica: desenha uma vez no inicio e guarda os triangulos ja iluminados */
void r_capture_begin(void);
void r_capture_end(int *vstart, int *vcount, int *tstart, int *tcount);
void r_draw_captured(int vstart, int vcount, int tstart, int tcount);
/* converte geometria capturada em malha da VU1 (-1 se nao houver VU1) */
int  r_captured_to_vu(int vstart, int vcount, int tstart, int tcount);
V3   r_cam_pos(void);
/* nuvens e lua (logo depois de r_sky; ver ceu.h) */
void r_clouds(float t, Col sol, Col baixo, Col ceu, float fechado, float lua, float ang);
float r_nuvem_em(float sx, float sy);    /* quanto de nuvem ha na frente de um ponto do ceu na tela (0 a 1) */
float r_ceu_uv(float az, float el, float t, float *u, float *v);      /* ponto da folha para uma direcao do ceu; devolve a opacidade (0 a 1) */
extern int r_blend;          /* 2: reflexo na agua (plat_refl_tri) */
extern int r_shadow_alpha;   /* > 0: r_tri_view_tex desenha sombra (alfa 0..128) */

typedef struct {
    V3 pos;
    float yaw, pitch;
} Camera;

enum { RF_LIT = 0, RF_EMISSIVE = 1 };

/* luz do proximo r_begin presa a camera, em vez do sol (menus com o heroi) */
void r_menu_sun(float dir, float cima, float frente);
void r_begin(const Camera *cam, Col sky_top, Col fog);
Col  r_fog_color(void);
V3   r_to_view(V3 p);
int  r_sphere_visible(V3 c, float radius);
int  r_view_sphere_visible(float x, float y, float z, float radius);   /* centro ja no espaco da camera */
int  r_sprite(V3 p, float size, float *sx, float *sy, float *q, float *half, float *fog);
/* noite (e entardecer): cores do mundo puxadas para tint na proporcao amt (0 = dia) */
void r_set_night(Col tint, float amt);
float r_night_amount(void);
void r_night_get(float q[4]);        /* so no simulador: a tinta de agora (a da pessoa, se estiver perto de uma luz) */
/* luzes (x, y, z, raio, r, g, b com a intensidade): primeiro as nfire fogueiras, que tremem e clareiam o chao a cada quadro; depois
   os lampioes, que aqui so contam para pessoas e objetos soltos (no chao e nas casas a luz deles e fixa, ver world.c) */
void r_set_lights(const float (*l)[7], int n, int nfire);
int  r_light_count(void);                  /* so as fogueiras */
const float *r_light(int i);
void r_light_point(V3 p, const V3 *n, float out[3]);
int  r_firelight_begin(V3 c, float rad);   /* personagem/objeto inteiro perto do fogo: ate r_firelight_end */
void r_firelight_end(void);
int  r_billboard(V3 p, float half_w, float half_h, float *sx, float *sy, float *hw, float *hh, float *q, float *fog);
float r_view_dist(V3 p);
/* projeta um ponto do mundo na tela; retorna 0 se estiver atras da camera */
int  r_project(V3 p, float *sx, float *sy);
Col  r_apply_fog(Col c, float z);

/* triangulo em espaco de camera ja com cores (fog ja aplicado) */
void r_tri_view(const VV *a, const VV *b, const VV *c);
void r_skyline(const float (*pt)[3], int n, float near_skip);
/* triangulo com textura: cores SEM neblina (o GS aplica a neblina pela distancia) */
void r_tri_view_tex(const VV *a, const VV *b, const VV *c, int tex);

/* textura da geometria capturada a seguir (0 = sem textura): repeticoes por metro e
   referencial do mapeamento (origem + giro do objeto, para alinhar veios e fileiras) */
void r_tex(int tex, float tiles_per_m);
void r_tex_frame(V3 origin, float yaw);
/* textura das faces secundarias (oitoes do telhado) */
void r_tex_alt(int tex, float tiles_per_m);

/* triangulo do mundo com iluminacao plana */
void r_tri(V3 a, V3 b, V3 c, Col color, int flags);
void r_quad(V3 a, V3 b, V3 c, V3 d, Col color, int flags);

/* caixa: centro da base (x,y,z), meia-largura hx, meia-profundidade hz, altura h, giro yaw */
void r_box(V3 base, float hx, float hz, float h, float yaw, Col color, int flags);
/* cone/piramide de n lados */
void r_cone(V3 base, float radius, float h, int sides, Col color, int flags);
/* telhado em prisma ao longo do eixo x local */
void r_roof(V3 base, float hx, float hz, float h, float yaw, Col color);

/* ceu em degrade 2D, atras de tudo */
void r_sky(void);

/* converte local (lx,ly,lz) da entidade para o mundo */
V3 r_local(V3 origin, float yaw, float lx, float ly, float lz);

/* ---------- matrizes locais (para modelos articulados) ---------- */
typedef struct { float c[3][3]; V3 t; } M34;   /* c[k] = coluna k (eixo local k no mundo) */
/* modelos articulados na VU1: montar uma vez (cada primitiva r_m* vira um osso), depois a cada quadro
   chamar o mesmo desenho entre r_art_pose_begin e r_art_pose_draw (so junta as matrizes) */
#define R_ART_MAXB 48
typedef struct { int vu, nb; M34 binv[R_ART_MAXB]; } RArt;
void r_art_build_begin(void);
int  r_art_build_end(RArt *a);
void r_art_pose_begin(void);
void r_art_pose_draw(const RArt *a, Col tint, float amt);
int  r_art_active(void);

void m_from(M34 *m, V3 pos, float yaw);         /* posicao + giro em y */
void m_tr(M34 *m, float x, float y, float z);   /* m = m * translacao */
void m_rx(M34 *m, float a);
void m_ry(M34 *m, float a);
void m_rz(M34 *m, float a);
void m_sc(M34 *m, float s);
V3   m_pt(const M34 *m, float x, float y, float z);

/* caixa afunilada ao longo de y local: base (bx,bz) em y0, topo (tx,tz) em y1, topo deslocado em z por toz */
void r_mtaper(const M34 *m, float y0, float y1, float bx, float bz, float tx, float tz, float toz,
              Col color, int flags);
void r_mbox(const M34 *m, float x0, float y0, float z0, float x1, float y1, float z1, Col color, int flags);
/* cilindro afunilado ao longo de y local, com sombreamento suave */
void r_mcyl(const M34 *m, float y0, float y1, float r0, float r1, int sides, Col color, int flags);
void r_mcone(const M34 *m, float y0, float h, float r, int sides, Col color, int flags);

extern int r_tri_count;

#endif
