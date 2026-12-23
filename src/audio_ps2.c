/* Som no PS2 com o audsrv (PS2SDK), tudo na linha principal do jogo (sem linhas extras, sem retorno do IOP):
   - efeitos: SOM/SONS.PAK (ADPCM do SPU2) lido do disco no inicio e enviado a memoria do SPU2;
   - musica: SOM/<NOME>.PCM (22050 Hz, 16 bits, estereo), os 4 arquivos abertos no inicio. A cada quadro,
     audio_update() pergunta ao audsrv quanto cabe no buffer dele (~0,1 s), mistura exatamente isso a partir
     de um buffer grande na memoria (~1 s por faixa) e le no maximo um pedaco pequeno (8 KB) do disco.
     Na troca de faixa a antiga some tocando o que ja esta na memoria (sem ler mais), entao o disco nunca
     fica alternando entre dois arquivos. */
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <audsrv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "audio.h"

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

#define RATE      22050
#define RING      (96 * 1024)          /* por faixa (~1,1 s) */
#define READ_STEP (8 * 1024)           /* uma leitura do disco por quadro, no maximo */
#define MIX_MAX   9216                 /* o buffer do audsrv tem ~9,4 KB */
#define START_AT  (24 * 1024)          /* so comeca a tocar com isto na memoria */
#define FADE_S    0.6f

typedef struct {
    FILE *fp;
    unsigned char *ring;
    int wpos, rpos;                    /* bytes escritos / lidos (crescem sem parar) */
    int mus, reading, ready, fails;
    float gain, target;
} Stream;

static int ok, music_ok, music_vol = 70, want_mus = -1, active, underruns;
static audsrv_adpcm_t sfx[SFX_COUNT];
static int sfx_loaded[SFX_COUNT];
static FILE *files[MUS_COUNT];
static Stream st[2];
static short mixbuf[MIX_MAX / 2] __attribute__((aligned(64)));
static unsigned char rdbuf[READ_STEP] __attribute__((aligned(64)));
static const char *mus_names[MUS_COUNT] = MUS_ARQUIVOS;

static int ring_used(const Stream *s) { return s->wpos - s->rpos; }

static void load_sfx(void)
{
    FILE *fp = fopen("cdrom0:\\SOM\\SONS.PAK;1", "rb");
    unsigned char *buf;
    unsigned int *hdr;
    long size;
    int i, n;
    if (!fp) return;
    fseek(fp, 0, SEEK_END);
    size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    buf = memalign(64, size + 64);
    if (!buf) { fclose(fp); return; }
    if ((long)fread(buf, 1, size, fp) != size) { fclose(fp); free(buf); return; }
    fclose(fp);
    hdr = (unsigned int *)buf;
    if (memcmp(buf, "SNDP", 4) != 0) { free(buf); return; }
    n = (int)hdr[1];
    if (n > SFX_COUNT) n = SFX_COUNT;
    FlushCache(0);
    for (i = 0; i < n; i++) {
        unsigned int off = hdr[2 + i * 2], sz = hdr[3 + i * 2];
        if (off + sz > (unsigned)size) break;
        sfx_loaded[i] = audsrv_load_adpcm(&sfx[i], buf + off, (int)sz) == 0;
    }
    free(buf);
}

void audio_init(void)
{
    int ret = 0, i;
    struct audsrv_fmt_t f;

#ifdef LDN_NOSOM
    return;                                               /* versao de teste sem som */
#endif
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    if (SifLoadModule("rom0:LIBSD", 0, NULL) < 0) return;
    if (SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret) < 0 || ret < 0) return;
    if (audsrv_init() != 0) return;
    audsrv_adpcm_init();
    load_sfx();
    ok = 1;

    f.freq = RATE; f.bits = 16; f.channels = 2;
    if (audsrv_set_format(&f) != 0) return;               /* sem musica; os efeitos funcionam */
    audsrv_set_volume(MAX_VOLUME);
    st[0].ring = memalign(64, RING);
    st[1].ring = memalign(64, RING);
    if (!st[0].ring || !st[1].ring) return;
    for (i = 0; i < MUS_COUNT; i++) {
        char path[48];
        snprintf(path, sizeof(path), "cdrom0:\\SOM\\%s.PCM;1", mus_names[i]);
        files[i] = fopen(path, "rb");
    }
    st[0].mus = st[1].mus = -1;
    music_ok = 1;
}

int audio_ok(void) { return ok; }

void audio_sfx(int id, int vol, int pan)
{
    int ch;
    if (!ok || id < 0 || id >= SFX_COUNT || !sfx_loaded[id] || vol <= 0) return;
    if (vol > 100) vol = 100;
    if (pan < -100) pan = -100;
    if (pan > 100) pan = 100;
    ch = audsrv_ch_play_adpcm(-1, &sfx[id]);
    if (ch >= 0) audsrv_adpcm_set_volume_and_pan(ch, vol, pan);
}

void audio_music(int mus) { if (mus >= -1 && mus < MUS_COUNT) want_mus = mus; }

void audio_music_volume(int vol) { music_vol = vol < 0 ? 0 : vol > 100 ? 100 : vol; }

/* mistura 'bytes' (multiplo de 4) das faixas no mixbuf */
static void mix(int bytes)
{
    int n = bytes / 4, k, i, mv = music_vol * 256 / 100;
    float step = (float)n / (float)RATE / FADE_S;
    memset(mixbuf, 0, bytes);
    for (k = 0; k < 2; k++) {
        Stream *s = &st[k];
        int g0, g1, rp, have, m;
        if (s->mus < 0) continue;
        if (!s->ready) {
            if (ring_used(s) >= START_AT || (!s->reading && ring_used(s) > 0)) s->ready = 1;
            else continue;
        }
        g0 = (int)(s->gain * 256.0f);
        if (s->gain < s->target) { s->gain += step; if (s->gain > s->target) s->gain = s->target; }
        else if (s->gain > s->target) { s->gain -= step; if (s->gain < s->target) s->gain = s->target; }
        g1 = (int)(s->gain * 256.0f);
        have = ring_used(s) & ~3;
        m = have < bytes ? have / 4 : n;
        if (m < n && s->reading) underruns++;
        g0 = g0 * mv >> 8;
        g1 = g1 * mv >> 8;
        rp = s->rpos % RING;
        for (i = 0; i < m; i++) {
            const short *src = (const short *)(s->ring + rp);
            int g = g0 + (g1 - g0) * i / n;
            int l = mixbuf[i * 2] + (src[0] * g >> 8), r = mixbuf[i * 2 + 1] + (src[1] * g >> 8);
            mixbuf[i * 2] = (short)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
            mixbuf[i * 2 + 1] = (short)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
            rp += 4;
            if (rp >= RING) rp = 0;
        }
        s->rpos += m * 4;
        /* faixa que sumiu (ou que acabou a memoria dela depois da troca): para */
        if (k != active && ((s->target <= 0.0f && s->gain <= 0.0f) || (!s->reading && ring_used(s) < 4))) {
            s->mus = -1;
            s->ready = 0;
        }
    }
}

void audio_update(void)
{
    int avail;
    Stream *s;
    if (!music_ok) return;

    /* troca de faixa: a nova entra no outro lugar; a antiga para de ler e some com o que tem na memoria */
    if (want_mus != st[active].mus) {
        Stream *o = &st[active], *n = &st[active ^ 1];
        o->target = 0.0f;
        o->reading = 0;
        n->mus = want_mus;
        n->wpos = n->rpos = 0;
        n->gain = 0.0f;
        n->target = 1.0f;
        n->ready = 0;
        n->fails = 0;
        n->fp = want_mus >= 0 ? files[want_mus] : 0;
        n->reading = n->fp != 0;
        if (n->fp) fseek(n->fp, 0, SEEK_SET);
        active ^= 1;
    }

    /* entrega ao audsrv exatamente o espaco livre dele */
    avail = audsrv_available();
    if (avail >= 2048) {
        int bytes = avail & ~3;
        if (bytes > MIX_MAX) bytes = MIX_MAX;
        mix(bytes);
        audsrv_play_audio((const char *)mixbuf, bytes);
    }

    /* uma leitura do disco por quadro, so da faixa atual */
    s = &st[active];
    if (s->reading && s->fp && RING - ring_used(s) >= READ_STEP) {
        int got = (int)fread(rdbuf, 1, READ_STEP, s->fp), w, first;
        if (got <= 0) {                                   /* fim: volta ao comeco (laco) */
            if (++s->fails > 3) s->reading = 0;
            else fseek(s->fp, 0, SEEK_SET);
            return;
        }
        s->fails = 0;
        got &= ~3;
        w = s->wpos % RING;
        first = got < RING - w ? got : RING - w;
        memcpy(s->ring + w, rdbuf, first);
        if (got > first) memcpy(s->ring, rdbuf + first, got - first);
        s->wpos += got;
    }
}

void audio_debug(char *buf, int len)
{
    if (!ok) { snprintf(buf, len, "SOM DESLIGADO"); return; }
    snprintf(buf, len, "SOM M%d %dK FALTOU %d", music_ok ? st[active].mus : -9, ring_used(&st[active]) / 1024, underruns);
}
