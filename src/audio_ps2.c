/* Som no PS2 com o audsrv (PS2SDK).
   - efeitos: SOM/SONS.PAK (ADPCM do SPU2) lido do disco no inicio e enviado a memoria do SPU2;
   - musica: SOM/<NOME>.PCM (22050 Hz, 16 bits, estereo) em streaming. Uma linha de leitura (prioridade
     acima do jogo) enche um buffer grande por faixa a partir do disco; a linha da mistura (mais alta ainda)
     so mistura da memoria e entrega ao audsrv quando ele pede, entao a espera do disco nao corta o som.
     Duas faixas ao mesmo tempo durante a troca (uma some, a outra entra). */
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <libcdvd.h>
#include <audsrv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "audio.h"

extern void *_gp;
extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

#define RATE      22050
#define CHUNK     4096                 /* o audsrv chama de volta quando cabe isto (~46 ms) */
#define MIX_MAX   8192                 /* no maximo isto por entrega (o buffer do audsrv tem ~9 KB) */
#define RING      (128 * 1024)         /* buffer por faixa (~1,5 s) */
#define READ_STEP (16 * 1024)
#define FADE_S    1.5f

typedef struct {
    FILE *fp;
    unsigned char *ring;
    volatile int wpos, rpos;           /* bytes escritos / lidos (crescem sem parar) */
    volatile int mus;                  /* faixa (MUS_*) ou -1 */
    volatile int ready;
    int fails;                         /* leituras seguidas sem dado (falha do disco): fecha a faixa */
    float gain, target;                /* ganho atual e alvo (mistura) */
} Stream;

static int ok;
static audsrv_adpcm_t sfx[SFX_COUNT];
static int sfx_loaded[SFX_COUNT];
static Stream st[2];
static volatile int want_mus = -1;     /* pedido do jogo */
static volatile int music_vol = 70;
static int fill_sema = -1, read_sema = -1;
static unsigned char mix_stack[16 * 1024] __attribute__((aligned(16)));
static unsigned char read_stack[16 * 1024] __attribute__((aligned(16)));
static short mixbuf[MIX_MAX / 2] __attribute__((aligned(64)));

static const char *mus_names[MUS_COUNT] = MUS_ARQUIVOS;

static int fill_cb(void *arg)
{
    (void)arg;
    iSignalSema(fill_sema);
    return 0;
}

static int ring_used(const Stream *s) { return s->wpos - s->rpos; }

/* linha de leitura: abre/fecha faixas e mantem os buffers cheios */
static void reader(void *arg)
{
    static unsigned char tmp[READ_STEP] __attribute__((aligned(64)));
    int active = 0, k;
    (void)arg;
    for (;;) {
        int busy = 0, want = want_mus;
        if (want != st[active].mus) {
            /* faixa nova no outro slot: ela entra enquanto a atual some */
            Stream *n = &st[active ^ 1];
            n->ready = 0;
            if (n->fp) { fclose(n->fp); n->fp = 0; }
            n->wpos = n->rpos = 0;
            n->fails = 0;
            n->gain = 0.0f;
            n->mus = want;
            if (want >= 0) {
                char path[64];
                snprintf(path, sizeof(path), "cdrom0:\\SOM\\%s.PCM;1", mus_names[want]);
                n->fp = fopen(path, "rb");
            }
            st[active].target = 0.0f;
            n->target = 1.0f;
            active ^= 1;
        }
        for (k = 0; k < 2; k++) {
            Stream *s = &st[k];
            if (!s->fp) continue;
            if (s->target <= 0.0f && s->gain <= 0.0f) {          /* ja sumiu: fecha */
                s->ready = 0;
                fclose(s->fp); s->fp = 0; s->mus = -1;
                continue;
            }
            if (RING - ring_used(s) >= READ_STEP) {
                int got = (int)fread(tmp, 1, READ_STEP, s->fp), w, first;
                if (got <= 0) {                                    /* fim: volta ao comeco (laco) */
                    if (++s->fails > 2) { s->ready = 0; fclose(s->fp); s->fp = 0; continue; }
                    fseek(s->fp, 0, SEEK_SET);
                    continue;
                }
                s->fails = 0;
                got &= ~3;
                w = s->wpos % RING;
                first = got < RING - w ? got : RING - w;
                memcpy(s->ring + w, tmp, first);
                if (got > first) memcpy(s->ring, tmp + first, got - first);
                s->wpos += got;
                if (ring_used(s) >= RING / 2) s->ready = 1;
                busy = 1;
            }
        }
        if (!busy) WaitSema(read_sema);      /* acordada pela mistura a cada pedaco e pelos pedidos */
    }
}

/* linha da mistura: o audsrv avisa quando o buffer dele (~0,1 s) tem espaco; aqui se pergunta QUANTO espaco ha
   e se entrega exatamente isso (o audsrv descarta o que nao cabe: mandar mais cortava a musica e fazia a
   leitura do disco correr 4x mais rapido, roubando o processador do jogo) */
static void mixer(void *arg)
{
    (void)arg;
    for (;;) {
        int avail = audsrv_available();
        if (avail >= 1024) {
            int bytes = avail & ~3, n, i, k, mv = music_vol * 256 / 100;
            if (bytes > MIX_MAX) bytes = MIX_MAX;
            n = bytes / 4;
            memset(mixbuf, 0, bytes);
            for (k = 0; k < 2; k++) {
                Stream *s = &st[k];
                int g0, g1, rp;
                float step = (float)n / (float)RATE / FADE_S;
                if (!s->ready) continue;
                g0 = (int)(s->gain * 256.0f);
                if (s->gain < s->target) { s->gain += step; if (s->gain > s->target) s->gain = s->target; }
                else if (s->gain > s->target) { s->gain -= step; if (s->gain < s->target) s->gain = s->target; }
                g1 = (int)(s->gain * 256.0f);
                if (ring_used(s) < bytes) continue;               /* disco atrasou: este pedaco fica sem ela */
                g0 = g0 * mv >> 8;
                g1 = g1 * mv >> 8;
                rp = s->rpos % RING;
                for (i = 0; i < n; i++) {
                    const short *src = (const short *)(s->ring + rp);
                    int g = g0 + (g1 - g0) * i / n;
                    int l = mixbuf[i * 2] + (src[0] * g >> 8), r = mixbuf[i * 2 + 1] + (src[1] * g >> 8);
                    mixbuf[i * 2] = (short)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
                    mixbuf[i * 2 + 1] = (short)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
                    rp += 4;
                    if (rp >= RING) rp = 0;
                }
                s->rpos += bytes;
            }
            audsrv_play_audio((const char *)mixbuf, bytes);
            SignalSema(read_sema);
        }
        WaitSema(fill_sema);
    }
}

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
    int ret = 0, prio;
    ee_thread_t th;
    ee_sema_t sm;
    ee_thread_status_t ts;
    static int t_mix = -1, t_read = -1;

    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    if (SifLoadModule("rom0:LIBSD", 0, NULL) < 0) return;
    if (SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret) < 0 || ret < 0) return;
    if (audsrv_init() != 0) return;
    sceCdInit(SCECdINoD);
    sceCdDiskReady(0);

    audsrv_adpcm_init();
    load_sfx();

    {
        struct audsrv_fmt_t f;
        f.freq = RATE; f.bits = 16; f.channels = 2;
        if (audsrv_set_format(&f) != 0) { ok = 1; return; }   /* sem musica, mas efeitos funcionam */
    }
    audsrv_set_volume(MAX_VOLUME);

    st[0].ring = memalign(64, RING);
    st[1].ring = memalign(64, RING);
    if (!st[0].ring || !st[1].ring) { ok = 1; return; }
    st[0].mus = st[1].mus = -1;
    st[0].target = 1.0f;

    sm.init_count = 0; sm.max_count = 1; sm.option = 0;
    fill_sema = CreateSema(&sm);
    read_sema = CreateSema(&sm);
    if (fill_sema < 0 || read_sema < 0) { ok = 1; return; }
    if (audsrv_on_fillbuf(CHUNK, fill_cb, 0) != AUDSRV_ERR_NOERROR) { ok = 1; return; }

    /* as duas linhas ficam acima do jogo (numero menor = mais prioridade) */
    ReferThreadStatus(GetThreadId(), &ts);
    prio = ts.current_priority;
    if (prio < 3) { prio = 3; ChangeThreadPriority(GetThreadId(), prio); }

    memset(&th, 0, sizeof(th));
    th.func = (void *)reader;
    th.stack = read_stack;
    th.stack_size = sizeof(read_stack);
    th.gp_reg = &_gp;
    th.initial_priority = prio - 1;
    t_read = CreateThread(&th);
    th.func = (void *)mixer;
    th.stack = mix_stack;
    th.stack_size = sizeof(mix_stack);
    th.initial_priority = prio - 2;
    t_mix = CreateThread(&th);
    if (t_read >= 0) StartThread(t_read, NULL);
    if (t_mix >= 0) StartThread(t_mix, NULL);
    ok = 1;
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

void audio_music(int mus)
{
    if (!ok || mus == want_mus) return;
    want_mus = mus;
    if (read_sema >= 0) SignalSema(read_sema);
}

void audio_music_volume(int vol) { music_vol = vol < 0 ? 0 : vol > 100 ? 100 : vol; }
