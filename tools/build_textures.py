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

# ordem = enum de src/tex.h (sem TX_NONE): nome, lado, modo, contraste
TEXTURES = [
    ("grass", 128, "mod", 1.5),
    ("dirt", 128, "mod", 1.2),
    ("rock", 128, "mod", 1.1),
    ("snow", 128, "mod", 1.3),
    ("sand", 128, "mod", 1.3),
    ("bark", 128, "mod", 1.0),
    ("needles", 128, "proc", 1.0),
    ("wood", 128, "mod", 1.0),
    ("plank", 128, "mod", 1.1),
    ("shingle", 128, "mod", 1.0),
    ("masonry", 128, "mod", 1.0),
    ("ruin", 128, "mod", 1.0),
    ("water", 128, "proc", 1.0),
    ("kwood", 256, "col", 1.0),
    ("kwear", 256, "col", 1.0),
    ("krock", 128, "col", 1.0),
    ("kplaster", 128, "col", 1.0),
]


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
    return np.asarray(q, np.uint8), pal


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src")
    lines = ["/* gerado por tools/build_textures.py: texturas do cenario (8 bits + paleta RGBA, A = 0x80) */",
             '#include "tex.h"', ""]
    gains, prev, total = {}, [], 0
    for name, n, mode, k in TEXTURES:
        rgb, s = make(name, n, mode, k)
        idx, pal = quantize(rgb)
        if mode == "col":
            gains[name] = 128.0 / s
        vals = pal[:, 0] | (pal[:, 1] << 8) | (pal[:, 2] << 16) | (0x80 << 24)
        lines.append("static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {" % name)
        for i in range(0, 256, 8):
            lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
        lines.append("};")
        flat = idx.reshape(-1)
        lines.append("static const unsigned char ti_%s[%d] __attribute__((aligned(16))) = {" % (name, n * n))
        for i in range(0, len(flat), 32):
            lines.append("    " + ",".join(str(int(v)) for v in flat[i:i + 32]) + ",")
        lines.append("};")
        prev.append((name, pal[idx].astype(np.uint8)))
        total += n * n + 1024
    lines.append("")
    lines.append("const TexImage tex_images[TX_COUNT] = {")
    lines.append("    { 0, 0, 0, 0 },")
    for name, n, _, _ in TEXTURES:
        lines.append("    { %d, %d, ti_%s, tp_%s }," % (n, n, name, name))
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
