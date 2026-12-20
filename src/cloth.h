/* Tecido simulado (Verlet) para capas e mantos */
#ifndef CLOTH_H_INCLUDED
#define CLOTH_H_INCLUDED

#include "mathx.h"
#include "skin.h"

#define CLOTH_W 5
#define CLOTH_H 8

typedef struct {
    V3 p[CLOTH_H][CLOTH_W], old[CLOTH_H][CLOTH_W];
    float length;      /* comprimento da capa (m) */
    float flare;       /* quanto a barra e mais larga que o topo */
    int ragged;        /* barra rasgada (draugr) */
    int init;
    Col color;
} Cloth;

void cloth_setup(Cloth *c, float length, float flare, int ragged, Col color);
void cloth_reset(Cloth *c);
/* anc = ancoras do personagem (skin_anchors); scale = escala do modelo */
void cloth_update(Cloth *c, const V3 anc[ANC_COUNT], float yaw, float scale, float dt, float time);
void cloth_draw(const Cloth *c, Col tint, float amt);

/* aba de pano pendurada na frente do cinto (armadura de ferro): presa nas ancoras ANC_FLAP_L/R,
   empurrada pelas coxas e joelhos */
#define FLAP_W 3
#define FLAP_H 7
typedef struct {
    V3 p[FLAP_H][FLAP_W], old[FLAP_H][FLAP_W];
    int init;
} Flap;
void flap_reset(Flap *f);
void flap_update(Flap *f, const V3 anc[ANC_COUNT], float yaw, float dt);
void flap_draw(const Flap *f, Col tint, float amt);

#endif
