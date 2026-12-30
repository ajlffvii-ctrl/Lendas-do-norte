/* Cabelo e barba que balancam: cadeias de nos presas a cabeca ou a mandibula (dados de tools/build_cabecas.py, conta em skin.c).
   As malhas de perto dos cabelos usam estes ossos em vez dos do corpo: 0 cabeca, 1 mandibula, 2 peito, 3 pescoco, 4.. = trechos das
   cadeias, na ordem. Cada no tem uma mola para o lugar dele no penteado, puxa para baixo quando a cabeca inclina, sente o ar e nao
   atravessa um plano encostado no corpo (ou na cabeca) */
#ifndef PELO_H
#define PELO_H

#define PELO_OSSO 4             /* primeiro trecho */
#define PELO_MAXN 48            /* nos por malha */
#define PELO_MAXT 44            /* trechos por malha */

typedef struct {
    float p[3];                 /* lugar na pose de ligacao */
    float n[3], d;              /* plano: n . x >= d, no espaco de ligacao do osso pb */
    float k, c;                 /* mola (1/s2) e amortecimento (1/s) */
} PeloNo;

typedef struct { unsigned char ini, nn, trecho, osso; float vento; } PeloCadeia;      /* primeiro no, quantos, primeiro trecho, 0 cabeca ou 1 mandibula */

typedef struct PeloRig_ {
    int nc, nn, nt;             /* cadeias, nos, trechos (0 = penteado que nao balanca) */
    const PeloCadeia *c;
    const PeloNo *no;
    const float (*tr)[9];       /* direcao, lado e frente de cada trecho na pose de ligacao */
    const unsigned char *pb;    /* osso do plano de cada no: 0 cabeca, 2 peito */
    const unsigned char *pw;    /* quanto o no acompanha o peito em vez da cabeca (0 a 255) */
} PeloRig;

#endif
