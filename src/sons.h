/* gerado por tools/build_sounds.py */
#ifndef SONS_H
#define SONS_H

/* efeitos (ordem do pacote SOM/SONS.PAK) */
enum {
    SFX_PASSO1,
    SFX_PASSO2,
    SFX_PASSO3,
    SFX_PASSO4,
    SFX_GOLPE1,
    SFX_GOLPE2,
    SFX_GOLPE3,
    SFX_ACERTO1,
    SFX_ACERTO2,
    SFX_BLOQUEIO1,
    SFX_BLOQUEIO2,
    SFX_CHOQUE,
    SFX_H_ATAQUE1,
    SFX_H_ATAQUE2,
    SFX_H_ATAQUE3,
    SFX_H_FORTE,
    SFX_H_DOR1,
    SFX_H_DOR2,
    SFX_H_DOR3,
    SFX_H_MORTE,
    SFX_M_ATAQUE1,
    SFX_M_ATAQUE2,
    SFX_M_ATAQUE3,
    SFX_M_FORTE,
    SFX_M_DOR1,
    SFX_M_DOR2,
    SFX_M_DOR3,
    SFX_M_MORTE,
    SFX_LOBO_ROSNA,
    SFX_LOBO_ATAQUE,
    SFX_LOBO_DOR,
    SFX_ZUMBI_GEME,
    SFX_ZUMBI_DOR,
    SFX_TERRA,
    SFX_PEDRA,
    SFX_IMPACTO,
    SFX_RUGIDO,
    SFX_COUNT
};

/* musicas (SOM/<nome>.PCM: 22050 Hz, 16 bits, estereo) */
enum {
    MUS_NENHUMA = -1,
    MUS_VILA,
    MUS_EXPLORA,
    MUS_COMBATE,
    MUS_CHEFE,
    MUS_COUNT
};

#define MUS_ARQUIVOS { "VILA", "EXPLORA", "COMBATE", "CHEFE" }

#endif
