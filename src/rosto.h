/* Lendas do Norte - editor de rosto: cada ajuste vai de -ROSTO_MAX a ROSTO_MAX e move uma parte do rosto.
   A deformacao e uma conta sobre o lugar de cada ponto (rosto_ponto), entao serve igual para pele, olhos, cilios, sobrancelhas, boca,
   barba e cabelo, de perto e de longe: tudo acompanha junto, sem guardar uma malha para cada pessoa */
#ifndef ROSTO_H
#define ROSTO_H

enum { RO_LARGURA, RO_MACAS, RO_BOCHECHA, RO_MANDIBULA, RO_QUEIXO_ALT, RO_QUEIXO_PROJ, RO_QUEIXO_LARG, RO_TESTA,
       RO_OLHO_TAM, RO_OLHO_DIST, RO_OLHO_ALT, RO_OLHO_INC, RO_SOB_ALT, RO_SOB_ESP, RO_SOB_INC,
       RO_NARIZ_LARG, RO_NARIZ_COMP, RO_NARIZ_PROJ, RO_NARIZ_PERFIL, RO_NARIZ_PONTA,
       RO_BOCA_LARG, RO_BOCA_LABIO, RO_BOCA_ALT, RO_BOCA_CANTO, RO_ORELHA_TAM, RO_ORELHA_PONTA, N_ROSTO };
#define ROSTO_MAX 5
typedef struct { signed char v[N_ROSTO]; } RostoV;

/* o que cada malha da cabeca acompanha (SkinMesh.rosto): 1 + sexo; barba e cabelo so refazem a malha quando muda algo que os alcanca */
enum { ROSTO_PELE = 1, ROSTO_BARBA, ROSTO_CABELO };

#define ROSTO_NB 40
typedef struct {
    float c[3], ir[3], q0;           /* centro (x sempre do lado positivo), 1/raio em cada eixo, miolo parado */
    float ifora, idesce;             /* 1/raio para o lado da orelha e para baixo (os do olho vao mais longe ali, para a pele descer sem degrau) */
    float d[3], s[3], g;             /* no miolo: quanto anda, quanto estica em volta do centro, quanto gira (seno) */
    int olho;                        /* 1 = move o olho; os outros nao mexem nele */
} RostoB;
typedef struct Rosto_ {
    int sexo, n, muda;               /* partes que se mexem; muda = 0: o rosto do modelo, sem tirar nem por */
    RostoB b[ROSTO_NB];
    float oc[3], oir[3];             /* em volta de cada olho, onde so os ajustes do olho valem */
    float grossa;                    /* espessura da sobrancelha: so nos pontos dela (skin.c) */
    int ver[4];                      /* muda quando muda algo para pele (1), barba (2) ou cabelo (3) */
} Rosto;

/* rostos prontos do criador: [homem, mulher]; idade = rugas que vem junto (LM_IDADE) */
#define N_PRONTO 9
typedef struct { const char *nome; signed char v[N_ROSTO]; unsigned char idade; } RostoPronto;
extern const RostoPronto rosto_pronto[2][N_PRONTO];

void rosto_prepara(Rosto *r, int sexo, const RostoV *v);
/* rosto desenrolado, para as marcas (marcas.h): s = volta em torno da cabeca (m), t = altura (0 boca, 1 olhos); do rosto do modelo */
void rosto_plano(int sexo, const float *p, float *s, float *t);
/* p e n (normal) no lugar da malha -> op e on no rosto ajustado */
void rosto_ponto(const Rosto *r, const float *p, const float *n, float *op, float *on);
/* o mesmo para q pontos de uma malha */
void rosto_pontos(const Rosto *r, const float *p, const signed char *n, int q, float (*op)[3], float (*on)[3]);

#endif
