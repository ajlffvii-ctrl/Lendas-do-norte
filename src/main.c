/* Lendas do Norte - RPG de acao para PlayStation 2 (homebrew) */
#include <stdio.h>
#include "platform.h"
#include "game.h"

int main(int argc, char **argv)
{
    Input in;
    (void)argc; (void)argv;

    if (!plat_init()) return 1;
    game_init();

    while (plat_running()) {
        float dt = plat_dt();
        if (dt > 0.05f) dt = 0.05f;
        plat_input(&in);
        game_update(&in, dt);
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
    return 0;
}
