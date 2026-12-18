#ifndef GAME_H
#define GAME_H

#include "platform.h"

void game_init(void);
void game_update(const Input *in, float dt);
void game_render(void);
/* para testes no PC */
void game_debug(char *buf, int len);
void game_teleport(float x, float z, float yaw);

#endif
