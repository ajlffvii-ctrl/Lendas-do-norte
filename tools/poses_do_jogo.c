/* poses do corpo tiradas do proprio jogo (skin.c + clip_data.c): matrizes dos 65 ossos de todos os clipes de gente, a cada 1/8 s.
   Uso: ver tools/poses_do_jogo.py */
#include "skin.c"
#include <stdio.h>
int main(int argc, char **argv)
{
    const SkinModel *M[2] = { &skin_hero_m, &skin_hero_f };
    FILE *f = fopen(argv[1], "wb"), *g = fopen(argv[2], "w");
    int s, c, n = 0;
    (void)argc;
    for (s = 0; s < 2; s++)
        for (c = 0; c < CLIP_COUNT; c++) {
            float T = skin_len(M[s], c), t;
            for (t = 0.0f; t < T; t += 0.125f) {
                static SkinAnim a;
                memset(&a, 0, sizeof a);
                skin_init(&a, c); a.t = t; a.blend = 1.0f; pose_clock += 100;
                pose(M[s], &a);
                fwrite(bm, sizeof(float), M[s]->nbones * 12, f);
                fprintf(g, "%d %d %.3f\n", s, c, t); n++;
            }
        }
    fclose(f); fclose(g);
    printf("%d poses\n", n);
    return 0;
}
