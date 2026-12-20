"""Texturas do cenario -> src/tex_data.c (8 bits com paleta de 256 cores, CLUT CT32).

Fontes (todas CC0, ver assets/textures/FONTES.txt):
  - fotos do ambientCG (grama, terra, pedra, neve, areia, casca, toras, tabuas, telhado)
  - texturas do 'Medieval Village MegaKit' de Quaternius (alvenaria, tijolo, madeira, pedra)
  - procedurais de tools/make_textures.py (folhas de pinheiro, agua)

Dois modos:
  mod  - a textura so da o detalhe: media de cada canal = 128 (a cor vem do vertice)
  col  - a textura leva a propria cor (modelos importados); escala unica por textura,
         gravada em assets/textures/gain.json (o vertice usa 128/escala * luz)

uso: python3 tools/build_textures.py [pasta_saida]   (PREVIEW=arquivo.png gera uma folha)
"""
import json
import os
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_textures as mt      # noqa: E402

CHROMA = 0.35
ASSETS = os.path.join(HERE, "..", "assets", "textures")

# ordem = enum de src/tex.h (sem TX_NONE): nome, lado, modo, contraste, texels por metro no jogo
# (a densidade escolhe o nivel de mipmap pela distancia: K = log2(densidade / distancia focal))
TEXTURES = [
    ("grass", 128, "mod", 1.5, 54),
    ("dirt", 128, "mod", 1.2, 54),
    ("rock", 128, "mod", 1.1, 54),
    ("snow", 128, "mod", 1.3, 54),
    ("sand", 128, "mod", 1.3, 54),
    ("bark", 128, "mod", 1.0, 128),
    ("needles", 128, "proc", 1.0, 160),
    ("wood", 128, "mod", 1.0, 64),
    ("plank", 128, "mod", 1.1, 64),
    ("shingle", 128, "mod", 1.0, 64),
    ("masonry", 128, "mod", 1.0, 72),
    ("ruin", 128, "mod", 1.0, 64),
    ("water", 128, "proc", 1.0, 23),
    ("kwood", 256, "col", 1.0, 170),
    ("kwear", 128, "col", 1.0, 170),     # 128: sobra memoria de video para o reflexo do metal
    ("krock", 128, "col", 1.0, 45),
    ("kplaster", 128, "col", 1.0, 64),
    ("metal", 128, "proc", 1.0, 114),     # reflexo das armaduras e armas (matcap)
    ("leaves", 128, "alpha", 1.0, 90),    # cacho de folhas com recorte (copas e arbustos)
    ("pinebr", 128, "alpha", 1.0, 90),    # galho de pinheiro com recorte
    ("tuft", 64, "alpha", 1.0, 120),      # tufo de capim (chao perto da camera)
    ("flowers", 64, "alpha", 1.0, 120),   # capim com flores do campo
    ("bushleaf", 64, "alpha", 1.0, 100),  # folhas miudas dos arbustos, com frutinhas
    ("ivy", 64, "alpha", 1.0, 110),       # hera que repete sem emenda (ruinas) e musgo
    ("clouds", 128, "cloud", 1.0, 0),     # nuvens (indice = opacidade; paleta branca com alfa)
]
NMIP = 3     # niveis extras de mipmap (1/2, 1/4, 1/8)


def source(name, n):
    if name == "kwear":
        im = np.asarray(Image.open(os.path.join(ASSETS, "kwood.png")).convert("RGB"), float)
        lum = im @ np.array([0.3, 0.59, 0.11])
        im = (im * 0.55 + lum[..., None] * 0.45) * np.array([0.92, 0.9, 0.86])   # madeira gasta: mais cinza
        im = Image.fromarray(np.clip(im, 0, 255).astype(np.uint8))
    else:
        im = Image.open(os.path.join(ASSETS, name + ".png")).convert("RGB")
    return np.asarray(im.resize((n, n), Image.LANCZOS), float)


def make(name, n, mode, k):
    if mode == "proc":
        return np.clip(getattr(mt, "tex_" + name)(n), 0, 255), 1.0
    im = source(name, n)
    if mode == "mod":
        # brilho relativo + so um pouco da variacao de cor (a cor principal vem do vertice)
        m = im.reshape(-1, 3).mean(0)
        lum = im @ np.array([0.3, 0.59, 0.11])
        lr = (lum / lum.mean())[..., None]
        r = lr + CHROMA * (im / m - lr)
        return np.clip(128.0 + (r * 128.0 - 128.0) * k, 0, 255), 1.0
    lum = im @ np.array([0.3, 0.59, 0.11])
    s = min(128.0 / lum.mean(), 250.0 / np.percentile(im, 99.7))
    return np.clip(im * s, 0, 255), s


def quantize(rgb):
    im = Image.fromarray(np.round(rgb).astype(np.uint8))
    q = im.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    pal = np.array(q.getpalette()[:768], np.uint32).reshape(-1, 3)
    pal = np.vstack([pal, np.zeros((256 - len(pal), 3), np.uint32)])
    return np.asarray(q, np.uint8), pal, q


def alpha_tex(name, n):
    """RGBA com recorte: 255 cores para os pixels opacos, indice 255 = transparente (alfa 0).
    Cor propria (como 'col'): escala para media 128; mipmaps pela media com alfa"""
    a = getattr(mt, "tex_" + name)(n)
    rgb, al = a[..., :3], a[..., 3] / 255.0
    op = al >= 0.5
    # cor dos pixels de borda: so dos opacos vizinhos (sem halo escuro)
    lum = rgb[op] @ np.array([0.3, 0.59, 0.11])
    sc = min(128.0 / lum.mean(), 250.0 / np.percentile(rgb[op], 99.7))
    rgbs = np.clip(rgb * sc, 0, 255)
    pim = Image.fromarray(np.round(np.where(op[..., None], rgbs, rgbs[op].mean(0))).astype(np.uint8))
    q = pim.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[:765], np.uint32).reshape(-1, 3)
    pal = np.vstack([pal, np.zeros((256 - len(pal), 3), np.uint32)])
    pal[255] = np.round(rgbs[op].mean(0)).astype(np.uint32)   # cor do transparente = media (sem borda preta no filtro)
    idx = np.asarray(q, np.uint8).copy()
    idx[~op] = 255
    mipl = []
    cur, cal = rgbs * al[..., None], al
    for _ in range(NMIP):
        h, w = cal.shape
        cur = cur.reshape(h // 2, 2, w // 2, 2, 3).sum(axis=(1, 3))
        cal = cal.reshape(h // 2, 2, w // 2, 2).sum(axis=(1, 3))
        col = cur / np.maximum(cal[..., None], 1e-6)
        cur, cal = cur / 4.0, cal / 4.0
        im = Image.fromarray(np.round(np.clip(col, 0, 255)).astype(np.uint8))
        m = np.asarray(im.quantize(palette=q, dither=Image.Dither.NONE), np.uint8).copy()
        m[cal < 0.42] = 255          # um pouco mais generoso: a copa nao some de longe
        mipl.append(m)
    alpha = np.full(256, 0x80, np.uint32); alpha[255] = 0
    return idx, pal, alpha, mipl, sc


def mips(rgb, qimg):
    """niveis menores (media 2x2, que repete sem emenda) com a MESMA paleta do nivel 0"""
    out, cur = [], rgb
    for _ in range(NMIP):
        h, w = cur.shape[:2]
        cur = cur.reshape(h // 2, 2, w // 2, 2, 3).mean(axis=(1, 3))
        im = Image.fromarray(np.round(cur).astype(np.uint8))
        out.append(np.asarray(im.quantize(palette=qimg, dither=Image.Dither.FLOYDSTEINBERG), np.uint8))
    return out


FX_CELLS = ["fire_01.png", "smoke_04.png", "circle_05.png", "dirt_01.png"]   # Kenney Particle Pack (CC0)


def fx_atlas(n=128):
    """atlas de particulas 2x2: o indice e a opacidade (alfa * brilho); a paleta e branca com alfa do GS"""
    c = n // 2
    a = np.zeros((n, n), float)
    for k, f in enumerate(FX_CELLS):
        im = Image.open(os.path.join(ASSETS, "..", "fx", f)).convert("RGBA").resize((c - 4, c - 4), Image.LANCZOS)
        arr = np.asarray(im, float)
        v = arr[..., 3] * (arr[..., :3].mean(2) / 255.0)
        y0, x0 = (k // 2) * c + 2, (k % 2) * c + 2
        a[y0:y0 + c - 4, x0:x0 + c - 4] = v
    idx = np.clip(np.round(a), 0, 255).astype(np.uint8)
    pal = np.array([0xffffff | (int(round(i * 128 / 255.0)) << 24) for i in range(256)], np.uint64)
    mipl, cur = [], a
    for _ in range(NMIP):
        h, w = cur.shape
        cur = cur.reshape(h // 2, 2, w // 2, 2).mean(axis=(1, 3))
        mipl.append(np.clip(np.round(cur), 0, 255).astype(np.uint8))
    return idx, pal, mipl


def carr(lines, name, data):
    flat = data.reshape(-1)
    lines.append("static const unsigned char %s[%d] __attribute__((aligned(16))) = {" % (name, len(flat)))
    for i in range(0, len(flat), 32):
        lines.append("    " + ",".join(str(int(v)) for v in flat[i:i + 32]) + ",")
    lines.append("};")


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src")
    lines = ["/* gerado por tools/build_textures.py: texturas do cenario (8 bits + paleta RGBA, A = 0x80) */",
             '#include "tex.h"', ""]
    gains, prev, total = {}, [], 0
    for name, n, mode, k, dens in TEXTURES:
        if mode == "cloud":
            al = getattr(mt, "tex_" + name)(n)
            idx = np.clip(np.round(al), 0, 255).astype(np.uint8)
            vals = [0xffffff | (int(round(i * 128 / 255.0)) << 24) for i in range(256)]
            lines.append("static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {" % name)
            for i in range(0, 256, 8):
                lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
            lines.append("};")
            carr(lines, "ti_%s" % name, idx)
            cur = al
            for lv in range(NMIP):
                h, w = cur.shape
                cur = cur.reshape(h // 2, 2, w // 2, 2).mean(axis=(1, 3))
                carr(lines, "ti_%s_m%d" % (name, lv + 1), np.clip(np.round(cur), 0, 255).astype(np.uint8))
            prev.append((name, np.repeat(idx[..., None], 3, 2)))
            total += (n * n * 4) // 3 + 1024
            continue
        if mode == "alpha":
            idx, pal, alpha, amips, s = alpha_tex(name, n)
            gains[name] = 128.0 / s
            vals = pal[:, 0] | (pal[:, 1] << 8) | (pal[:, 2] << 16) | (alpha << 24)
            lines.append("static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {" % name)
            for i in range(0, 256, 8):
                lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
            lines.append("};")
            carr(lines, "ti_%s" % name, idx)
            for lv, m in enumerate(amips):
                carr(lines, "ti_%s_m%d" % (name, lv + 1), m)
            prev.append((name, (pal[idx] * (idx[..., None] != 255) + 60 * (idx[..., None] == 255)).astype(np.uint8)))
            total += (n * n * 4) // 3 + 1024
            continue
        rgb, s = make(name, n, mode, k)
        idx, pal, qimg = quantize(rgb)
        if mode == "col":
            gains[name] = 128.0 / s
        vals = pal[:, 0] | (pal[:, 1] << 8) | (pal[:, 2] << 16) | (0x80 << 24)
        lines.append("static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {" % name)
        for i in range(0, 256, 8):
            lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
        lines.append("};")
        carr(lines, "ti_%s" % name, idx)
        for lv, m in enumerate(mips(rgb, qimg)):
            carr(lines, "ti_%s_m%d" % (name, lv + 1), m)
        prev.append((name, pal[idx].astype(np.uint8)))
        total += (n * n * 4) // 3 + 1024
    fidx, fpal, fmips = fx_atlas()
    lines.append("static const unsigned int tp_fx[256] __attribute__((aligned(16))) = {")
    for i in range(0, 256, 8):
        lines.append("    " + ", ".join("0x%08x" % int(v) for v in fpal[i:i + 8]) + ",")
    lines.append("};")
    carr(lines, "ti_fx", fidx)
    for lv, m in enumerate(fmips):
        carr(lines, "ti_fx_m%d" % (lv + 1), m)
    lines.append("")
    lines.append("const TexImage tex_images[TX_COUNT] = {")
    lines.append("    { 0, 0, 0, 0, { 0, 0, 0 }, 0 },")
    for name, n, _, _, dens in TEXTURES:
        lines.append("    { %d, %d, ti_%s, tp_%s, { ti_%s_m1, ti_%s_m2, ti_%s_m3 }, %.1ff }," %
                     (n, n, name, name, name, name, name, dens))
    lines.append("    { 128, 128, ti_fx, tp_fx, { ti_fx_m1, ti_fx_m2, ti_fx_m3 }, 0.0f },   /* particulas */")
    lines.append("};")
    open(os.path.join(out, "tex_data.c"), "w").write("\n".join(lines) + "\n")
    json.dump(gains, open(os.path.join(ASSETS, "gain.json"), "w"), indent=1)
    p = os.environ.get("PREVIEW")
    if p:
        cols = 6
        S = Image.new("RGB", (cols * 132, ((len(prev) + cols - 1) // cols) * 132), (40, 40, 40))
        for i, (name, rgb) in enumerate(prev):
            S.paste(Image.fromarray(rgb).resize((128, 128)), ((i % cols) * 132, (i // cols) * 132))
        S.save(p)
    print("texturas: %d, %.0f KB de VRAM" % (len(TEXTURES), total / 1024.0), gains)


if __name__ == "__main__":
    main()
