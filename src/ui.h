/* Lendas do Norte - desenho 2D do HUD e dos menus.
   Todas as medidas sao em pontos de uma tela de 1280x896 (o dobro da do PS2), e y dos textos e o meio da linha.
   As letras, as mascaras e os icones vem de ui_data.c (tools/build_ui.py); quem desenha e a plataforma (plat_ui_*) */
#ifndef UI_H
#define UI_H

#include "ui_data.h"

typedef struct { unsigned char r, g, b, a; } Cor;             /* a: 0 a 255 */
Cor  cor(int r, int g, int b, int a);
Cor  cor_a(Cor c, float k);                                    /* mesma cor, opacidade multiplicada por k */
Cor  cor_mix(Cor a, Cor b, float k);

/* cores do estilo */
extern const Cor UC_TINTA, UC_OURO, UC_OURO2, UC_BREU, UC_BRANCO, UC_VERDE, UC_FALTA;
extern const Cor UC_VIDA, UC_VIGOR, UC_MAGIA, UC_CHEFE;

/* tudo o que for desenhado a partir daqui: opacidade (0..1) e deslocamento */
void ui_modo(float alfa, float dx, float dy);
extern float ui_alfa;

/* formas de cor (por baixo dos icones e das letras) */
void ui_ret(float x, float y, float w, float h, Cor c);
void ui_grad(float x, float y, float w, float h, Cor se, Cor sd, Cor ie, Cor id);      /* uma cor em cada canto */
void ui_faixa(float x, float y, float w, float h, Cor c, float ini, float fim);        /* some nas pontas: cheia entre ini e fim (0..1) */
void ui_poli(const float (*p)[2], int n, Cor c);                                       /* poligono convexo, com a borda suave */
void ui_topo(float x, float y, float w, float h, Cor c);                               /* por cima de tudo */

/* mascaras (junto com as letras, na ordem das chamadas) */
void ui_masc_q(int id, float x, float y, float w, float h, Cor c, int espelho);        /* espelho: 1 na horizontal, 2 na vertical */
void ui_linha(float x, float y, float w, Cor a, Cor b);                                /* fio horizontal centrado em y, da cor a para a b */
void ui_linha_v(float x, float y, float h, Cor a, Cor b);
void ui_traco(float x0, float y0, float x1, float y1, float esp, Cor c);               /* em qualquer direcao */
void ui_losango(float x, float y, float r, Cor c);
void ui_quatro(int id, float x, float y, float r, Cor c);                              /* quarto de figura espelhado nos quatro lados */
void ui_arco(float x, float y, float r, float k, Cor c);                               /* anel do nivel, preenchido ate k (0..1) */
void ui_barra(float x, float y, float w, float h, float v, float fant, Cor c);         /* barra de pontas agudas; y = meio; fant = o que acabou de sair (< v: nada) */
void ui_leque(float x, float y, float rx, float ry, float a0, float a1, Cor c);        /* sombra num canto: cheia em (x, y), some na borda (angulos em graus) */
void ui_fio(float x, float y, float w, Cor c, float ini, float fim);                   /* fio que some nas pontas */

void ui_icone_q(int id, float x, float y, float lado, float alfa, int cinza);          /* x, y = centro */

/* textos: alinh 0 esquerda, 1 centro, 2 direita; esp = espaco entre as letras em fracao do corpo. Devolvem a largura */
float ui_texto(float x, float y, float corpo, const char *s, Cor c, int alinh, float esp);
float ui_largura(float corpo, const char *s, float esp);
/* paragrafo com quebra de linha; devolve quantas linhas ocupou. ate: so os primeiros caracteres (-1 = todos) */
int   ui_paragrafo(float x, float y, float larg, float corpo, float linha, const char *s, Cor c, float esp, int ate);

/* botoes do controle: "X" "O" "T" "Q" "D" (direcional), ou o nome escrito numa pilula ("L1", "START"). Devolve a largura */
float ui_botao(const char *nome, float x, float y);
/* rodape: pares botoes, texto, ..., 0. Os botoes separados por espaco ("Q + D"). dir = 1: termina em x */
float ui_ajuda(float x, float y, int dir, const char *const *pares);

#endif
