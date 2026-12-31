/* Lendas do Norte - tracado das estradas */
#ifndef ROAD_H
#define ROAD_H

/* 0 Pedrafria - Freixal, 1 Pedrafria - Ventoalto, 2 Pedrafria - Brumafunda; ramais que saem da 1: 3 ate o tumulo do cemiterio de
   Valdrun, 4 a casa da fazenda, 5 a subida do castelo; 6 a trilha de Freixal ao campo de altitude; 7 de Brumafunda a praia; 8 sai da 4 ate o celeiro */
#define N_ROADS   9
/* pai: estrada de onde o ramal sai (-1 = nao e ramal), fs: a quantos metros do comeco dela; p0 e p1: vila (0 a 3) em cada ponta, -1 = ponta
   livre, arredondada */
typedef struct { signed char pai, p0, p1; float fs, larg; } RoadDef;
extern RoadDef road_def[N_ROADS];
#define ROAD_FAR  14.5f      /* road_dist nao procura mais longe que isto */
#define ROAD_CELL 16.0f      /* lado da celula da grade de busca */

void  road_init(void);
float road_dist(float x, float z);                 /* distancia ao eixo da estrada mais perto (ate ROAD_FAR) */
/* na estrada r: d = distancia ao eixo com sinal (+ a direita de quem vai), s = metros desde o comeco; 0 = longe */
int   road_coords(int r, float x, float z, float *d, float *s);
/* o mesmo para pontos vizinhos, um atras do outro: *k guarda o trecho do anterior (-1 no primeiro) e a busca comeca dele */
int   road_coords_from(int r, int *k, float x, float z, float *d, float *s);
float road_bed(float x, float z, float *y);        /* altura do leito e quanto o relevo cede a ele (0 a 1) */
int   road_in_cell(int r, float x0, float z0, float x1, float z1);  /* a estrada r passa a menos de 5 m deste retangulo? */
float road_len(int r);
void  road_at(int r, float s, float *x, float *z, float *dx, float *dz);     /* ponto e direcao a s metros do comeco */
/* altura do eixo: base(x, z) em cada ponto, alisada ao longo da estrada; onde flat(x, z) o chao ja e plano e nao muda */
void  road_set_height(float (*base)(float x, float z), int (*flat)(float x, float z));

#endif
