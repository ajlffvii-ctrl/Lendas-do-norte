/* Lendas do Norte - RPG de acao para PlayStation 2 (homebrew) */
#include <stdio.h>
#include "platform.h"
#include "game.h"
#include "ui.h"
#include "audio.h"
#include "abertura.h"

int main(int argc, char **argv)
{
    Input in;
    (void)argc; (void)argv;

    if (!plat_init()) return 1;
    abertura();                 /* logo da D20 Games */
    {   /* tela de carregamento simples */
        int i;
        for (i = 0; i < 3; i++) {
            plat_begin(9, 12, 18);
            ui_quatro(UM_ESTRELA, 640, 330, 62, UC_TINTA);
            ui_texto(640, 452, 46, "LENDAS DO NORTE", UC_TINTA, 1, 0.20f);
            ui_fio(440, 492, 400, cor_a(UC_TINTA, 0.7f), 0.4f, 0.6f);
            ui_texto(640, 526, 23, "CARREGANDO", cor_a(UC_TINTA, 0.7f), 1, 0.24f);
            plat_end();
        }
    }
    audio_init();
    game_init();
#ifndef HOST_BUILD
    plat_watchdog_start();
#endif

    while (plat_running()) {
        float dt = plat_dt();
        if (dt > 0.05f) dt = 0.05f;
        plat_where = 1;
        plat_input(&in);
        plat_where = 2;
        game_update(&in, dt);
        plat_where = 3;
        audio_update();
        plat_where = 4;
        game_render();
#ifdef HOST_BUILD
        {
            extern int host_frame;
            if (host_frame % 60 == 0) {
                char buf[256];
                game_debug(buf, sizeof(buf));
                printf("[%5d] %s\n", host_frame, buf);
            }
        }
#endif
    }
#ifdef HOST_BUILD
    {
        extern double prof_acc[10];
        extern int host_frame;
        printf("PERFIL ms/quadro: terreno %.3f  cenario %.3f  personagens %.3f  efeitos+player+hud %.3f\n",
               prof_acc[0] * 1000 / host_frame, prof_acc[1] * 1000 / host_frame, (prof_acc[6] + prof_acc[7] + prof_acc[8]) * 1000 / host_frame, prof_acc[3] * 1000 / host_frame);
    }
#endif
    return 0;
}
