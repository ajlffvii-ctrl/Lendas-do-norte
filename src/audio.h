/* Som: musica em streaming do disco (PCM 22050 Hz estereo, com troca suave entre faixas) e efeitos
   em ADPCM na memoria do SPU2 (audsrv). Se algo falhar (modulo, disco), o jogo segue mudo. */
#ifndef AUDIO_H
#define AUDIO_H

#include "sons.h"

void audio_init(void);
/* efeito: volume 0..100, pan -100 (esquerda) .. 100 (direita) */
void audio_sfx(int id, int vol, int pan);
/* troca a musica (MUS_*, ou MUS_NENHUMA para silencio) com transicao suave; repetir a mesma nao faz nada */
void audio_music(int mus);
/* volume geral da musica 0..100 */
void audio_music_volume(int vol);
/* uma vez por quadro: entrega a musica ao audsrv e le um pedaco do disco */
void audio_update(void);
/* linha de estado para a tela de desempenho */
void audio_debug(char *buf, int len);
int  audio_ok(void);

#endif
