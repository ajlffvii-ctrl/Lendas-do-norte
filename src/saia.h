/* Saia dos vestidos: 16 cadeias em volta da cintura, com 4 trechos cada uma (dados de tools/vestidos.py, conta em skin.c). A malha da saia usa
   estes ossos em vez dos do corpo: 0 = cintura (vai com o cinto), 1 + SAIA_NS * k + j = trecho j da cadeia k (k = 0 na frente, dando a volta
   pela esquerda). A saia pende da cintura e abre como foi costurada; as pernas empurram o pano por dentro (esferas presas aos ossos delas), ela
   fica para tras no passo, atrasa no giro e nao entra no chao */
#ifndef SAIA_H
#define SAIA_H

#define SAIA_NC 16
#define SAIA_NS 4
#define SAIA_NE 24              /* esferas: 12 em cada perna */
#define SAIA_OSSOS (1 + SAIA_NC * SAIA_NS)

typedef struct { float p[3], raio; int osso; } SaiaEsfera;      /* na pose de ligacao do corpo */

typedef struct SaiaRig_ {
    float zc;                          /* eixo da saia (x = 0), na pose em que ela foi costurada */
    float y[SAIA_NS + 1];              /* altura das juntas, da cintura a barra */
    float r[SAIA_NC][SAIA_NS + 1];     /* raio de cada junta */
    float folga[SAIA_NC][SAIA_NS];     /* quanto o fundo das pregas e as camadas de baixo ficam para dentro da cadeia */
    float base[12];                    /* pose da costura -> ligacao, pelo osso da cintura */
    float pel[3];                      /* para baixo, no espaco de ligacao da bacia */
    SaiaEsfera e[SAIA_NE];
    float solta[SAIA_NC][SAIA_NE];     /* quanto cada perna ja passaria da saia em repouso: isso nao empurra */
} SaiaRig;

#endif
