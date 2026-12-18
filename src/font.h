#ifndef FONT_H
#define FONT_H

/* Fonte bitmap 5x7 maiuscula, com acentos do portugues (UTF-8) */
#define FONT_ADV  6    /* avanco por letra, em pixels de fonte */
#define FONT_LINE 12   /* altura de linha, em pixels de fonte */

void font_draw(float x, float y, int scale, const char *utf8,
               unsigned char r, unsigned char g, unsigned char b);
void font_draw_shadow(float x, float y, int scale, const char *utf8,
                      unsigned char r, unsigned char g, unsigned char b);
int  font_width(const char *utf8, int scale);   /* largura da linha mais longa */
void font_draw_centered(float cx, float y, int scale, const char *utf8,
                        unsigned char r, unsigned char g, unsigned char b, int shadow);

#endif
