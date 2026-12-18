#define _DEFAULT_SOURCE
/* Plataforma de teste no PC: rasterizador por software + entradas por roteiro.
   Gera capturas PPM dos quadros pedidos. Nao vai para o PS2. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/platform.h"

#define W 640
#define H 448

static unsigned char fb[H][W][3];
static float zb[H][W];
int host_frame;

typedef struct { int frames; unsigned buttons; float lx, ly, rx, ry; int tp; } Step;
extern void game_teleport(float x, float z, float yaw);
static Step steps[512];
static int nsteps, cur_step, step_left;
static int snaps[256], nsnaps;
static const char *outdir = "out";
static int total_frames;

static unsigned parse_buttons(const char *s)
{
    unsigned b = 0;
    if (strstr(s, "UP")) b |= BTN_UP;
    if (strstr(s, "DOWN")) b |= BTN_DOWN;
    if (strstr(s, "LEFT")) b |= BTN_LEFT;
    if (strstr(s, "RIGHT")) b |= BTN_RIGHT;
    if (strstr(s, "CROSS")) b |= BTN_CROSS;
    if (strstr(s, "SQUARE")) b |= BTN_SQUARE;
    if (strstr(s, "TRIANGLE")) b |= BTN_TRIANGLE;
    if (strstr(s, "CIRCLE")) b |= BTN_CIRCLE;
    if (strstr(s, "L1")) b |= BTN_L1;
    if (strstr(s, "R1")) b |= BTN_R1;
    if (strstr(s, "L2")) b |= BTN_L2;
    if (strstr(s, "R2")) b |= BTN_R2;
    if (strstr(s, "START")) b |= BTN_START;
    if (strstr(s, "R3")) b |= BTN_R3;
    if (strstr(s, "L3")) b |= BTN_L3;
    if (strstr(s, "SELECT")) b |= BTN_SELECT;
    return b;
}

int plat_init(void)
{
    const char *script = getenv("SCRIPT"), *snap = getenv("SNAP"), *o = getenv("OUT");
    char line[256];
    FILE *f;
    if (o) outdir = o;
    if (script && (f = fopen(script, "r"))) {
        while (fgets(line, sizeof line, f) && nsteps < 512) {
            Step s;
            char btn[128];
            memset(&s, 0, sizeof s);
            if (line[0] == '#' || line[0] == '\n') continue;
            if (!strncmp(line, "@tp", 3)) {
                s.tp = 1; s.frames = 1;
                sscanf(line + 3, "%f %f %f", &s.lx, &s.ly, &s.rx);
                steps[nsteps++] = s; total_frames += 1;
                continue;
            }
            if (sscanf(line, "%d %127s %f %f %f %f", &s.frames, btn, &s.lx, &s.ly, &s.rx, &s.ry) >= 2) {
                s.buttons = parse_buttons(btn);
                steps[nsteps++] = s;
                total_frames += s.frames;
            }
        }
        fclose(f);
    }
    if (snap) {
        char *dup = strdup(snap), *tok = strtok(dup, ",");
        while (tok && nsnaps < 256) { snaps[nsnaps++] = atoi(tok); tok = strtok(NULL, ","); }
        free(dup);
    }
    if (total_frames == 0) total_frames = 120;
    step_left = nsteps ? steps[0].frames : 0;
    return 1;
}

int plat_width(void) { return W; }
int plat_height(void) { return H; }
int plat_running(void) { return host_frame < total_frames; }
float plat_dt(void) { return 1.0f / 60.0f; }
float plat_work_ms(void) { return 0.0f; }

void plat_input(Input *in)
{
    memset(in, 0, sizeof *in);
    while (cur_step < nsteps && step_left <= 0) {
        cur_step++;
        if (cur_step < nsteps) step_left = steps[cur_step].frames;
    }
    if (cur_step < nsteps) {
        Step *s = &steps[cur_step];
        if (s->tp) { game_teleport(s->lx, s->ly, s->rx); step_left--; return; }
        in->buttons = s->buttons;
        in->lx = s->lx; in->ly = s->ly; in->rx = s->rx; in->ry = s->ry;
        step_left--;
    }
}

void plat_begin(unsigned char r, unsigned char g, unsigned char b)
{
    int x, y;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            fb[y][x][0] = r; fb[y][x][1] = g; fb[y][x][2] = b;
            zb[y][x] = 0.0f;
        }
}

static float edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static int nodraw = -1;
long host_tris;
void plat_tri(const SV *a, const SV *b, const SV *c)
{
    if (nodraw < 0) nodraw = getenv("NODRAW") != 0;
    host_tris++;
    if (nodraw) return;
    float area = edge(a->x, a->y, b->x, b->y, c->x, c->y);
    int minx, maxx, miny, maxy, x, y;
    if (area == 0.0f) return;
    minx = (int)(a->x < b->x ? (a->x < c->x ? a->x : c->x) : (b->x < c->x ? b->x : c->x));
    maxx = (int)(a->x > b->x ? (a->x > c->x ? a->x : c->x) : (b->x > c->x ? b->x : c->x)) + 1;
    miny = (int)(a->y < b->y ? (a->y < c->y ? a->y : c->y) : (b->y < c->y ? b->y : c->y));
    maxy = (int)(a->y > b->y ? (a->y > c->y ? a->y : c->y) : (b->y > c->y ? b->y : c->y)) + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > W) maxx = W;
    if (maxy > H) maxy = H;
    for (y = miny; y < maxy; y++)
        for (x = minx; x < maxx; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = edge(b->x, b->y, c->x, c->y, px, py) / area;
            float w1 = edge(c->x, c->y, a->x, a->y, px, py) / area;
            float w2 = 1.0f - w0 - w1;
            float q;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            q = w0 * a->q + w1 * b->q + w2 * c->q;
            if (q < zb[y][x]) continue;   /* teste GEQUAL como no GS */
            zb[y][x] = q;
            fb[y][x][0] = (unsigned char)(w0 * a->r + w1 * b->r + w2 * c->r);
            fb[y][x][1] = (unsigned char)(w0 * a->g + w1 * b->g + w2 * c->g);
            fb[y][x][2] = (unsigned char)(w0 * a->b + w1 * b->b + w2 * c->b);
        }
}

void plat_rect(float fx, float fy, float w, float h, unsigned char r, unsigned char g, unsigned char b)
{
    int x0 = (int)(fx + 0.5f), y0 = (int)(fy + 0.5f), x1 = (int)(fx + w + 0.5f), y1 = (int)(fy + h + 0.5f), x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            fb[y][x][0] = r; fb[y][x][1] = g; fb[y][x][2] = b;
            zb[y][x] = 1.0f;
        }
}

void plat_end(void)
{
    int i;
    for (i = 0; i < nsnaps; i++)
        if (snaps[i] == host_frame) {
            char path[256];
            FILE *f;
            snprintf(path, sizeof path, "%s/frame_%05d.ppm", outdir, host_frame);
            f = fopen(path, "wb");
            if (f) {
                fprintf(f, "P6\n%d %d\n255\n", W, H);
                fwrite(fb, 1, sizeof fb, f);
                fclose(f);
            }
        }
    host_frame++;
}
