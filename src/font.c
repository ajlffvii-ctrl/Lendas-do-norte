/* Lendas do Norte - fonte bitmap desenhada com retangulos (funciona em qualquer BIOS) */
#include <string.h>
#include "font.h"
#include "platform.h"

typedef struct { char ch; const char *rows; } Glyph;

static const Glyph glyphs[] = {
    {'A', ".###.#...##...#######...##...##...#"},
    {'B', "####.#...##...#####.#...##...#####."},
    {'C', ".###.#...##....#....#....#...#.###."},
    {'D', "####.#...##...##...##...##...#####."},
    {'E', "######....#....####.#....#....#####"},
    {'F', "######....#....####.#....#....#...."},
    {'G', ".###.#...##....#.####...##...#.###."},
    {'H', "#...##...##...#######...##...##...#"},
    {'I', ".###...#....#....#....#....#...###."},
    {'J', "..###...#....#....#.#..#.#..#..##.."},
    {'K', "#...##..#.#.#..##...#.#..#..#.#...#"},
    {'L', "#....#....#....#....#....#....#####"},
    {'M', "#...###.###.#.##.#.##...##...##...#"},
    {'N', "#...##...###..##.#.##..###...##...#"},
    {'O', ".###.#...##...##...##...##...#.###."},
    {'P', "####.#...##...#####.#....#....#...."},
    {'Q', ".###.#...##...##...##.#.##..#..##.#"},
    {'R', "####.#...##...#####.#.#..#..#.#...#"},
    {'S', ".#####....#.....###.....#....#####."},
    {'T', "#####..#....#....#....#....#....#.."},
    {'U', "#...##...##...##...##...##...#.###."},
    {'V', "#...##...##...##...##...#.#.#...#.."},
    {'W', "#...##...##...##.#.##.#.##.#.#.#.#."},
    {'X', "#...##...#.#.#...#...#.#.#...##...#"},
    {'Y', "#...##...#.#.#...#....#....#....#.."},
    {'Z', "#####....#...#...#...#...#....#####"},
    {'0', ".###.#...##..###.#.###..##...#.###."},
    {'1', "..#...##....#....#....#....#...###."},
    {'2', ".###.#...#....#...#...#...#...#####"},
    {'3', "####.....#....#.###.....#....#####."},
    {'4', "...#...##..#.#.#..#.#####...#....#."},
    {'5', "######....####.....#....##...#.###."},
    {'6', ".###.#....#....####.#...##...#.###."},
    {'7', "#####....#...#...#...#....#....#..."},
    {'8', ".###.#...##...#.###.#...##...#.###."},
    {'9', ".###.#...##...#.####....#....#.###."},
    {'.', "..........................##...##.."},
    {',', ".....................##....#...#..."},
    {':', "......##...##........##...##......."},
    {';', "......##...##........##....#...#..."},
    {'!', "..#....#....#....#....#.........#.."},
    {'?', ".###.#...#....#...#...#.........#.."},
    {'-', "...............###................."},
    {'(', "...#...#...#....#....#.....#.....#."},
    {')', ".#.....#.....#....#....#...#...#..."},
    {'/', "....#....#...#...#...#...#....#...."},
    {'\'', "..#....#...#......................."},
    {'"', ".#.#..#.#.........................."},
    {'%', "##..###..#...#...#...#...#..###..##"},
    {'+', ".......#....#..#####..#....#......."},
    {'=', "..........#####.....#####.........."},
    {'>', ".#.....#.....#.....#...#...#...#..."},
    {'<', "...#...#...#...#.....#.....#.....#."},
    {'[', ".###..#....#....#....#....#....###."},
    {']', ".###....#....#....#....#....#..###."},
    {'*', ".....#.#.#.###.#####.###.#.#.#....."},
    {'#', ".#.#.#####.#.#..#.#.#####.#.#......"},
    {0, 0}
};

/* acentos: 2 linhas acima da letra */
static const char *acc_rows[] = {
    0,
    "...#...#..",   /* 1 agudo */
    ".#.....#..",   /* 2 grave */
    "..#...#.#.",   /* 3 circunflexo */
    ".##.##.##.",   /* 4 til */
    "..#...##..",   /* 5 cedilha (embaixo) */
    ".#.#......"    /* 6 trema */
};

static const char *find_glyph(char ch)
{
    int i;
    for (i = 0; glyphs[i].ch; i++)
        if (glyphs[i].ch == ch) return glyphs[i].rows;
    return 0;
}

/* decodifica um caractere UTF-8 em letra base maiuscula + acento */
static const char *decode(const char *s, char *base, int *acc)
{
    unsigned char c = (unsigned char)s[0];
    *acc = 0;
    if (c < 0x80) {
        *base = (c >= 'a' && c <= 'z') ? (char)(c - 32) : (char)c;
        return s + 1;
    }
    if ((c & 0xE0) == 0xC0 && s[1]) {
        unsigned cp = ((c & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F);
        if (cp >= 0xE0) cp -= 0x20;   /* minuscula -> maiuscula (Latin-1) */
        switch (cp) {
        case 0xC1: *base = 'A'; *acc = 1; break;
        case 0xC0: *base = 'A'; *acc = 2; break;
        case 0xC2: *base = 'A'; *acc = 3; break;
        case 0xC3: *base = 'A'; *acc = 4; break;
        case 0xC9: *base = 'E'; *acc = 1; break;
        case 0xCA: *base = 'E'; *acc = 3; break;
        case 0xCD: *base = 'I'; *acc = 1; break;
        case 0xD3: *base = 'O'; *acc = 1; break;
        case 0xD4: *base = 'O'; *acc = 3; break;
        case 0xD5: *base = 'O'; *acc = 4; break;
        case 0xDA: *base = 'U'; *acc = 1; break;
        case 0xDC: *base = 'U'; *acc = 6; break;
        case 0xC7: *base = 'C'; *acc = 5; break;
        default:   *base = '?'; break;
        }
        return s + 2;
    }
    /* sequencias maiores: pula */
    *base = '?';
    s++;
    while ((*s & 0xC0) == 0x80) s++;
    return s;
}

static void draw_rows(float x, float y, int scale, const char *rows, int nrows,
                      unsigned char r, unsigned char g, unsigned char b)
{
    int ry, rx;
    for (ry = 0; ry < nrows; ry++) {
        rx = 0;
        while (rx < 5) {
            int start;
            if (rows[ry * 5 + rx] != '#') { rx++; continue; }
            start = rx;
            while (rx < 5 && rows[ry * 5 + rx] == '#') rx++;
            plat_rect(x + (float)(start * scale), y + (float)(ry * scale),
                      (float)((rx - start) * scale), (float)scale, r, g, b);
        }
    }
}

void font_draw(float x, float y, int scale, const char *s,
               unsigned char r, unsigned char g, unsigned char b)
{
    float cx = x;
    while (*s) {
        char base;
        int acc;
        const char *rows;
        if (*s == '\n') { cx = x; y += (float)(FONT_LINE * scale); s++; continue; }
        s = decode(s, &base, &acc);
        rows = find_glyph(base);
        if (rows) draw_rows(cx, y + (float)(3 * scale), scale, rows, 7, r, g, b);
        if (acc == 5) draw_rows(cx, y + (float)(10 * scale), scale, acc_rows[5], 2, r, g, b);
        else if (acc) draw_rows(cx, y, scale, acc_rows[acc], 2, r, g, b);
        cx += (float)(FONT_ADV * scale);
    }
}

void font_draw_shadow(float x, float y, int scale, const char *s,
                      unsigned char r, unsigned char g, unsigned char b)
{
    font_draw(x + (float)scale, y + (float)scale, scale, s, 0, 0, 0);
    font_draw(x, y, scale, s, r, g, b);
}

int font_width(const char *s, int scale)
{
    int n = 0, best = 0;
    while (*s) {
        char base;
        int acc;
        if (*s == '\n') { if (n > best) best = n; n = 0; s++; continue; }
        s = decode(s, &base, &acc);
        n++;
    }
    if (n > best) best = n;
    return best * FONT_ADV * scale - scale;
}

void font_draw_centered(float cx, float y, int scale, const char *s,
                        unsigned char r, unsigned char g, unsigned char b, int shadow)
{
    float x = cx - (float)font_width(s, scale) * 0.5f;
    if (shadow) font_draw_shadow(x, y, scale, s, r, g, b);
    else font_draw(x, y, scale, s, r, g, b);
}
