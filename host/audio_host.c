/* Som no PC: nao toca nada; com SOMLOG=1 escreve cada evento (para conferir os gatilhos no simulador) */
#include <stdio.h>
#include <stdlib.h>
#include "../src/audio.h"

static const char *mus_nome[] = MUS_ARQUIVOS;
static int cur = MUS_NENHUMA, logon = -1;
extern int host_frame;

static int lg(void) { if (logon < 0) logon = getenv("SOMLOG") != 0; return logon; }
void audio_init(void) {}
int audio_ok(void) { return 1; }
void audio_sfx(int id, int vol, int pan) { if (lg()) fprintf(stderr, "[%5d] SOM efeito %d vol %d pan %d\n", host_frame, id, vol, pan); }
void audio_music(int mus)
{
    if (mus == cur) return;
    cur = mus;
    if (lg()) fprintf(stderr, "[%5d] SOM musica %s\n", host_frame, mus >= 0 ? mus_nome[mus] : "nenhuma");
}
void audio_music_volume(int vol) { (void)vol; }
void audio_update(void) {}
void audio_debug(char *buf, int len) { snprintf(buf, len, "SOM M%d", cur); }
