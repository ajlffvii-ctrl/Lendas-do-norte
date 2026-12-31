/* Ajudante de tools/build_carta.py: o mundo do jogo visto de cima. Compilado junto com o proprio codigo do jogo (no PC):
     carta_dados x0 z0 metros_por_ponto largura altura saida
   saida.ppm = cor do chao, da agua e dos campos; saida.alt = altura (float); saida.txt = plantas (p), objetos (o) e estradas (e) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/world.c"

void game_teleport(float x, float z, float yaw) { (void)x; (void)z; (void)yaw; }      /* pedida pelo roteiro do simulador */

static void janela(float x, float z)
{
    win_reset(floorf((x - 256.0f) / 16.0f) * 16.0f, floorf((z - 256.0f) / 16.0f) * 16.0f);
    win_jobs_finish();
}

int main(int argc, char **argv)
{
    float x0, z0, px, s, x, z, dx, dz;
    int W, H, i, j, k, bi, bj;
    unsigned char *im;
    float *hh;
    char b[512];
    FILE *f;
    if (argc < 7) return 1;
    x0 = (float)atof(argv[1]); z0 = (float)atof(argv[2]); px = (float)atof(argv[3]); W = atoi(argv[4]); H = atoi(argv[5]);
    plat_init();
    world_init();
    im = malloc((size_t)W * H * 3); hh = malloc((size_t)W * H * sizeof(float));
    for (j = 0; j < H; j++) for (i = 0; i < W; i++) {
        float h, w, rd;
        int tex;
        V3 n;
        Col c;
        unsigned char *p = im + (j * W + i) * 3;
        x = x0 + (float)i * px; z = z0 + (float)j * px;
        h = world_height(x, z); n = world_normal(x, z); c = world_look(x, z, h, n, &tex); rd = road_dist(x, z);
        if (tex == TX_ROCK) c = colscale(c, 0.92f);
        w = trigo(x, z);
        if (w > 0.0f) c = colmix(c, col(222, 178, 84), w * 0.85f);
        if (rd < 1.9f) c = colmix(c, col(176, 146, 104), 0.9f);
        hh[j * W + i] = h;
        if (h < W_WATER) {
            float d = clampf((W_WATER - h) * 0.45f, 0.0f, 1.0f);
            c = colmix(colmix(col(96, 150, 164), col(52, 100, 122), d), colmix(col(120, 190, 190), col(44, 120, 146), d), smooth(790.0f, 900.0f, z));
        }
        p[0] = (unsigned char)clampf(c.r, 0, 255); p[1] = (unsigned char)clampf(c.g, 0, 255); p[2] = (unsigned char)clampf(c.b, 0, 255);
    }
    sprintf(b, "%s.ppm", argv[6]); f = fopen(b, "wb"); fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(im, 1, (size_t)W * H * 3, f); fclose(f);
    sprintf(b, "%s.alt", argv[6]); f = fopen(b, "wb"); fwrite(hh, 4, (size_t)W * H, f); fclose(f);
    sprintf(b, "%s.txt", argv[6]); f = fopen(b, "w");
    for (bi = 0; x0 + 448.0f * (float)bi < x0 + px * (float)W; bi++) for (bj = 0; z0 + 448.0f * (float)bj < z0 + px * (float)H; bj++) {
        float cx = x0 + 224.0f + 448.0f * (float)bi, cz = z0 + 224.0f + 448.0f * (float)bj;
        janela(cx, cz);
        for (k = 0; k < win_nplants; k++) {
            const Plant *p = &win_plants[k];
            x = win_ox + (float)p->x / 64.0f; z = win_oz + (float)p->z / 64.0f;
            if (x < cx - 224.0f || x >= cx + 224.0f || z < cz - 224.0f || z >= cz + 224.0f || (p->flags & 4)) continue;
            fprintf(f, "p %.2f %.2f %d %.2f\n", x, z, p->model, (float)p->s / 128.0f);
        }
    }
    for (k = 0; k < n_fixas; k++) fprintf(f, "p %.2f %.2f %d %.2f\n", fixas[k].x, fixas[k].z, fixas[k].model, fixas[k].s);
    for (k = 0; k < w_nobjs; k++) {
        const Obj *o = &w_objs[k];
        if (o->type >= OB_HOUSE && o->type <= OB_PROP) fprintf(f, "o %.2f %.2f %.4f %.2f %.2f %d %d\n", o->x, o->z, o->yaw, prop_info[o->model].hx * o->s, prop_info[o->model].hz * o->s, o->model, o->type);
    }
    for (k = 0; k < N_ROADS; k++) { fprintf(f, "e"); for (s = 0; s < road_len(k); s += 4) { road_at(k, s, &x, &z, &dx, &dz); fprintf(f, " %.1f %.1f", x, z); } fprintf(f, "\n"); }
    fclose(f);
    return 0;
}
