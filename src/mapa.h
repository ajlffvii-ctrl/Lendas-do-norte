/* Lendas do Norte - o desenho do mundo: relevo pronto (tools/build_mapa.py) mais o que so cabe na escala de 2 m (falesias, mesas, morro
   do castelo, leito do rio) */
#ifndef MAPA_H
#define MAPA_H

typedef struct { short p0, n, fechada; float alcance; } MapaLinha;     /* alcance: a terra alta volta ao relevo a tantos m da beira (0 = nao) */
extern const unsigned short mapa_h16[], mapa_h8[];
extern const unsigned char mapa_mata[], mapa_pinho[], mapa_seco[];
extern const float mapa_pts[][3];
extern const MapaLinha mapa_linhas[];
extern const int mapa_nlinhas;

/* ruidos do mundo (0 a 1), definidos em world.c */
float mapa_vnoise(float x, float z);

/* castelo: centro, altura do patio e raio dele */
#define CAST_X 632.0f
#define CAST_Z 318.0f
#define CAST_Y 26.0f
#define CAST_R 27.0f

void  mapa_init(void);
float mapa_relevo(float x, float z);             /* serras, colinas, costa, falesias, mesas e o morro do castelo */
float mapa_rio(float x, float z, float *w);      /* distancia ao eixo do rio (99 = longe) e meia largura dele ali */
float mapa_rio_corta(float x, float z, float h, float agua);      /* leito e margens */
float mapa_grade(const unsigned char *g, float x, float z);       /* manchas de 32 m: 0 a 1 */
int   mapa_tem_agua(float x0, float z0, float x1, float z1);      /* pode haver agua neste retangulo? (rio, lago e mar, pelas caixas) */
int   mapa_falesia_perto(float x0, float z0, float x1, float z1); /* ha pedra a pique neste retangulo? (o terreno de longe se divide mais ali) */

#endif
