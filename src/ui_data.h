/* GERADO por tools/build_ui.py. Atlas do HUD e dos menus (ver ui.h) */
#ifndef UI_DATA_H
#define UI_DATA_H

#define UI_LW 256      /* atlas das letras e mascaras: 4 bits por ponto */
#define UI_LH 640
#define UI_IW 256      /* atlas dos icones: 8 bits por ponto */
#define UI_IH 256

typedef struct { unsigned short u, v, w, h; } UiMasc;
typedef struct { unsigned short u, v; unsigned char w, h; signed char ox, oy; unsigned short adv; } UiLetra;      /* adv em 1/16 de ponto */
typedef struct { unsigned short par; short v; } UiPar;                                                            /* idem */
typedef struct { float corpo; const UiLetra *l; const unsigned char *ind; const UiPar *par; int npar; } UiFonte;

enum { UF_P, UF_M, UF_G, UF_TOTAL };
enum { UM_ANEL_G, UM_ESTRELA, UM_SOMBRA, UM_DISCO, UM_ANEL, UM_CRUZ, UM_CRUZ_T, UM_PILULA, UM_PILULA_T, UM_LOSANGO, UM_CERTO, UM_B_X, UM_B_O, UM_B_T, UM_B_Q, UM_CHEIO, UM_LINHA, UM_TOTAL };
enum { IC_POC_CURA, IC_POC_VIGOR, IC_POC_MAGIA, IC_ARCO_CACA, IC_ARCO_LONGO, IC_FLECHAS, IC_ESP_FERRO, IC_ESP_ACO, IC_MACHADO, IC_MACA, IC_ESC_MADEIRA, IC_ESC_FERRO, IC_TR_VIAJANTE, IC_TR_COURO, IC_TR_MALHA, IC_TR_ACO, IC_TR_CACADOR, IC_TR_LINHO, IC_TR_LA, IC_CAPUZ, IC_TR_AZUL, IC_TR_CAMPO, IC_TOTAL };

extern const unsigned char ui_letras_img[UI_LW * UI_LH / 2], ui_icones_img[UI_IW * UI_IH];
extern const unsigned int ui_letras_pal[32], ui_icones_pal[512];      /* letras: com sombra, so opacidade; icones: cor, cinza (na ordem do GS) */
extern const UiMasc ui_masc[UM_TOTAL], ui_icone[IC_TOTAL];
extern const UiFonte ui_fonte[UF_TOTAL];

#endif
