/* Lendas do Norte - camada PS2: video com gsKit, controle com libpad */
#include <stddef.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <iopcontrol.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include "platform.h"
#include "vu1.h"

static GSGLOBAL *gs;
static char pad_buf[256] __attribute__((aligned(64)));
static int pad_ok;
static unsigned int last_count;
static float frame_dt = 1.0f / 60.0f;
static int prims;
static float work_ms;

static void count_prim(void)
{
    /* envia a fila ao GS antes que ela encha */
    if (++prims >= 1200) { gsKit_queue_exec(gs); prims = 0; }
}

#define ZMAX 0xFFFFFF   /* Z buffer de 24 bits */

static unsigned int read_count(void)
{
    unsigned int c;
    __asm__ volatile("mfc0 %0, $9" : "=r"(c));
    return c;
}

static void wait_pad_ready(void)
{
    int tries = 0, st = padGetState(0, 0);
    while (st != PAD_STATE_STABLE && st != PAD_STATE_FINDCTP1 && tries < 400000) {
        st = padGetState(0, 0);
        tries++;
    }
}

static void init_pad(void)
{
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    if (padPortOpen(0, 0, pad_buf) == 0) { pad_ok = 0; return; }
    pad_ok = 1;
    wait_pad_ready();
    /* liga o modo analogico (DualShock) e trava */
    padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
    wait_pad_ready();
}

int plat_init(void)
{
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {}
    while (!SifIopSync()) {}
    SifInitRpc(0);

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->PSMZ = GS_PSMZ_24;
    gs->ZBuffering = GS_SETTING_ON;
    gs->DoubleBuffering = GS_SETTING_ON;
    gs->PrimAlphaEnable = GS_SETTING_OFF;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_test(gs, GS_ZTEST_ON);

    init_pad();
    vu1_init();
    last_count = read_count();
    return 1;
}

int plat_width(void) { return gs->Width; }
int plat_height(void) { return gs->Height; }
int plat_running(void) { return 1; }
float plat_dt(void) { return frame_dt; }
float plat_work_ms(void) { return work_ms; }

static float axis(unsigned char v)
{
    float f = ((float)v - 128.0f) / 127.0f;
    if (f > -0.25f && f < 0.25f) return 0.0f;     /* zona morta */
    if (f > 1.0f) f = 1.0f;
    if (f < -1.0f) f = -1.0f;
    return f;
}

void plat_input(Input *in)
{
    struct padButtonStatus b;
    unsigned int d;
    in->lx = in->ly = in->rx = in->ry = 0.0f;
    in->buttons = 0;
    if (!pad_ok) return;
    if (padGetState(0, 0) != PAD_STATE_STABLE) return;
    if (padRead(0, 0, &b) == 0) return;

    d = 0xFFFF ^ b.btns;
    if (d & PAD_UP) in->buttons |= BTN_UP;
    if (d & PAD_DOWN) in->buttons |= BTN_DOWN;
    if (d & PAD_LEFT) in->buttons |= BTN_LEFT;
    if (d & PAD_RIGHT) in->buttons |= BTN_RIGHT;
    if (d & PAD_CROSS) in->buttons |= BTN_CROSS;
    if (d & PAD_SQUARE) in->buttons |= BTN_SQUARE;
    if (d & PAD_TRIANGLE) in->buttons |= BTN_TRIANGLE;
    if (d & PAD_CIRCLE) in->buttons |= BTN_CIRCLE;
    if (d & PAD_L1) in->buttons |= BTN_L1;
    if (d & PAD_R1) in->buttons |= BTN_R1;
    if (d & PAD_L2) in->buttons |= BTN_L2;
    if (d & PAD_R2) in->buttons |= BTN_R2;
    if (d & PAD_START) in->buttons |= BTN_START;
    if (d & PAD_SELECT) in->buttons |= BTN_SELECT;
    if (d & PAD_L3) in->buttons |= BTN_L3;
    if (d & PAD_R3) in->buttons |= BTN_R3;

    if (padInfoMode(0, 0, PAD_MODECURID, 0) == PAD_TYPE_DUALSHOCK) {
        in->lx = axis(b.ljoy_h);
        in->ly = axis(b.ljoy_v);
        in->rx = axis(b.rjoy_h);
        in->ry = axis(b.rjoy_v);
    }
}

void plat_begin(unsigned char r, unsigned char g, unsigned char b)
{
    gsKit_clear(gs, GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00));
}

static int zq(float q)
{
    if (q < 0.0f) q = 0.0f;
    if (q > 1.0f) q = 1.0f;
    return (int)(q * (float)ZMAX);
}

void plat_tri(const SV *a, const SV *b, const SV *c)
{
    gsKit_prim_triangle_gouraud_3d(gs,
        a->x, a->y, zq(a->q),
        b->x, b->y, zq(b->q),
        c->x, c->y, zq(c->q),
        GS_SETREG_RGBAQ(a->r, a->g, a->b, 0x80, 0x00),
        GS_SETREG_RGBAQ(b->r, b->g, b->b, 0x80, 0x00),
        GS_SETREG_RGBAQ(c->r, c->g, c->b, 0x80, 0x00));
    count_prim();
}

void plat_rect(float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b)
{
    gsKit_prim_sprite(gs, x, y, x + w, y + h, ZMAX, GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00));
    count_prim();
}

void plat_end(void)
{
    unsigned int now;
    gsKit_queue_exec(gs);
    prims = 0;
    /* o GS termina o fundo e o HUD; depois a VU1 desenha a cena 3D (o Z-buffer ordena) */
    dmaKit_wait_fast();
    vu1_frame_kick();
    vu1_frame_wait();
    now = read_count();
    work_ms = work_ms * 0.9f + 0.1f * ((float)(now - last_count) / 294912.0f);
    gsKit_sync_flip(gs);
    now = read_count();
    frame_dt = (float)(now - last_count) / 294912000.0f;
    if (frame_dt < 1.0f / 120.0f) frame_dt = 1.0f / 120.0f;
    if (frame_dt > 1.0f / 15.0f) frame_dt = 1.0f / 15.0f;
    last_count = now;
}
