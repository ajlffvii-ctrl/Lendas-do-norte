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
    ("estrada", 128, "alpha", 1.0, 48),   # beira, sulcos e calcamento das estradas, com recorte
    ("plank", 128, "mod", 1.1, 64),
    ("shingle", 128, "mod", 1.0, 64),
    ("masonry", 128, "mod", 1.0, 72),
    ("lapide", 128, "alpha", 1.0, 45),    # pedras com runas, lapides, grade de ferro (cemiterio)
    ("water", 128, "proc", 1.0, 23),
    ("kwood", 256, "col", 1.0, 170),
    ("nordico", 128, "alpha", 1.0, 80),   # taubilhas dos telhados e faixa entalhada, com recorte
    ("krock", 128, "col", 1.0, 45),
    ("kplaster", 128, "col", 1.0, 64),
    ("metal", 128, "proc", 1.0, 114),     # reflexo das armaduras e armas (matcap)
    ("leaves", 128, "alpha", 1.0, 90),    # cacho de folhas com recorte (copas e arbustos)
    ("pinebr", 128, "alpha", 1.0, 90),    # galho de pinheiro com recorte
    ("tuft", 64, "alpha", 1.0, 120),      # tufo de capim (chao perto da camera)
    ("flowers", 64, "alpha", 1.0, 120),   # capim com flores do campo
    ("bushleaf", 64, "alpha", 1.0, 100),  # folhas miudas dos arbustos, com frutinhas
    ("ivy", 64, "alpha", 1.0, 110),       # hera que repete sem emenda e musgo
    ("clouds", 128, "cloud", 1.0, 0),     # nuvens (indice = opacidade; paleta branca com alfa)
    ("treeimp", 128, "imp", 1.0, 0),      # arvores e arbusto de longe: a propria arvore vista de lado (4 quadros 64x64)
]
SEM_USO = {"plank", "shingle", "kplaster"}     # nada no jogo usa mais: a vaga fica vazia e a memoria de video vai para a roupa do heroi
NMIP = 3     # niveis extras de mipmap (1/2, 1/4, 1/8)


NEUTRO = {"lapide": (112, 128)}        # quadrado (de a ate b, nos dois eixos) que devolve a cor do vertice: pecas de cor chapada


def source(name, n):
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


def alpha_tex(name, n, a=None):
    """RGBA com recorte: 255 cores para os pixels opacos, indice 255 = transparente (alfa 0).
    Cor propria (como 'col'): escala para media 128 (a folha das estradas ja vem na escala certa); mipmaps pela media com alfa"""
    if a is None:
        a = getattr(mt, "tex_" + name)(n)
    rgb, al = a[..., :3], a[..., 3] / 255.0
    op = al >= 0.5
    # cor dos pixels de borda: so dos opacos vizinhos (sem halo escuro)
    lum = rgb[op] @ np.array([0.3, 0.59, 0.11])
    sc = 1.0 if name == "estrada" else min(128.0 / lum.mean(), 250.0 / np.percentile(rgb[op], 99.7))
    rgbs = np.clip(rgb * sc, 0, 255)
    pim = Image.fromarray(np.round(np.where(op[..., None], rgbs, rgbs[op].mean(0))).astype(np.uint8))
    nc = 254 if name in NEUTRO else 255
    q = pim.quantize(nc, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[:nc * 3], np.uint32).reshape(-1, 3)
    pal = np.vstack([pal, np.zeros((256 - len(pal), 3), np.uint32)])
    if name in NEUTRO:
        pal[254] = 128
    pal[255] = np.round(rgbs[op].mean(0)).astype(np.uint32)   # cor do transparente = media (sem borda preta no filtro)
    idx = np.asarray(q, np.uint8).copy()
    idx[~op] = 255
    if name in NEUTRO:
        idx[slice(*NEUTRO[name]), slice(*NEUTRO[name])] = 254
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
        if name in NEUTRO:
            f = n // m.shape[0]
            i = slice(NEUTRO[name][0] // f, NEUTRO[name][1] // f)
            m[i, i] = 254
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


# ---- arvores de longe (impostores): cada modelo desenhado de lado, com as texturas do jogo ----
IMP_MODELS = ["oak1", "oak2", "oak3", "bush1"]   # quadros: (0,0) (1,0) (0,1) (1,1) do atlas 128x128
IMP_TEX = {3: "rock", 6: "bark", 7: "needles", 19: "leaves", 23: "bushleaf"}


def tree_model(nm):
    import re
    src = open(os.path.join(HERE, "..", "src", "tree_data.c")).read()

    def arr(name, typ):
        m = re.search(r"static const (?:float|unsigned char) %s\[\d+\]\s*=\s*\{(.*?)\};" % name, src, re.S)
        return np.array([typ(v.strip().rstrip("f")) for v in m.group(1).split(",") if v.strip()])
    return arr("tr_%s_near_v" % nm, float).reshape(-1, 8), arr("tr_%s_near_t" % nm, int)


def render_side(nm, tex, cell=64, ss=4):
    """vista de lado (ortografica) do modelo, girado para a copa ficar mais centrada no tronco.
    Devolve RGBA (cell x cell, alfa 0..255), o lado S do quadro em metros e o y da base"""
    v, t = tree_model(nm)
    best = None
    for k in range(24):                      # giro com a copa mais simetrica em volta do tronco
        a = k * np.pi / 12
        xr = v[:, 0] * np.cos(a) + v[:, 2] * np.sin(a)
        w = np.abs(xr).max()
        if best is None or w < best[0]:
            best = (w, a)
    a = best[1]
    xr = v[:, 0] * np.cos(a) + v[:, 2] * np.sin(a)
    zr = -v[:, 0] * np.sin(a) + v[:, 2] * np.cos(a)
    y0, y1 = v[:, 1].min(), v[:, 1].max()
    S = max(y1 - y0, 2.0 * np.abs(xr).max()) * 1.03
    inner = cell - 2                          # 1 pixel livre em volta (filtro bilinear sem vazar)
    R = inner * ss
    px = (xr / S + 0.5) * R
    py = (1.0 - (v[:, 1] - y0) / S) * R
    col = np.zeros((R, R, 3)); alp = np.zeros((R, R), bool); zb = np.full((R, R), np.inf)
    for i in range(0, len(v) - 2, 3):
        name = IMP_TEX.get(int(t[i // 3]))
        if name is None:
            continue
        trgb, talp = tex[name]
        n = trgb.shape[0]
        xs, ys = px[i:i + 3], py[i:i + 3]
        x0, x1 = int(max(0, np.floor(xs.min()))), int(min(R - 1, np.ceil(xs.max())))
        yy0, yy1 = int(max(0, np.floor(ys.min()))), int(min(R - 1, np.ceil(ys.max())))
        if x1 < x0 or yy1 < yy0:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(yy0, yy1 + 1) + 0.5)
        d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if abs(d) < 1e-9:
            continue
        w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
        w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
        w2 = 1.0 - w0 - w1
        inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        if not inside.any():
            continue
        z = w0 * zr[i] + w1 * zr[i + 1] + w2 * zr[i + 2]
        u = w0 * v[i, 6] + w1 * v[i + 1, 6] + w2 * v[i + 2, 6]
        vv = w0 * v[i, 7] + w1 * v[i + 1, 7] + w2 * v[i + 2, 7]
        tx = np.floor(u * n).astype(int) % n
        ty = np.floor(vv * n).astype(int) % n
        ok = inside & talp[ty, tx]
        sub_z = zb[yy0:yy1 + 1, x0:x1 + 1]
        ok &= z < sub_z
        if not ok.any():
            continue
        vc = (w0[..., None] * v[i, 3:6] + w1[..., None] * v[i + 1, 3:6] + w2[..., None] * v[i + 2, 3:6])
        c = np.clip(trgb[ty, tx] * vc / 128.0, 0, 255)
        sub_c = col[yy0:yy1 + 1, x0:x1 + 1]
        sub_c[ok] = c[ok]
        sub_z[ok] = z[ok]
        alp[yy0:yy1 + 1, x0:x1 + 1][ok] = True
    # reduz: media com alfa (borda macia so na cobertura; a cor vem dos pixels opacos)
    a4 = alp.reshape(inner, ss, inner, ss).astype(float)
    c4 = (col * alp[..., None]).reshape(inner, ss, inner, ss, 3).sum(axis=(1, 3))
    cov = a4.mean(axis=(1, 3))
    cc = c4 / np.maximum(a4.sum(axis=(1, 3))[..., None], 1e-6)
    out = np.zeros((cell, cell, 4))
    out[1:-1, 1:-1, :3] = cc
    out[1:-1, 1:-1, 3] = cov * 255.0
    return out, S, y0


def imp_atlas(tex):
    n, c = 128, 64
    a = np.zeros((n, n, 4))
    info = []
    for k, nm in enumerate(IMP_MODELS):
        im, S, y0 = render_side(nm, tex, c)
        y, x = (k // 2) * c, (k % 2) * c
        a[y:y + c, x:x + c] = im
        info.append((S, y0))
    return a, info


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
    texrgb, imp_info = {}, None
    for name, n, mode, k, dens in TEXTURES:
        if name in SEM_USO:
            continue
        if mode == "imp":
            atl, imp_info = imp_atlas(texrgb)
            idx, pal, alpha, amips, s = alpha_tex(name, n, atl)
            gains[name] = 128.0 / s
            vals = pal[:, 0] | (pal[:, 1] << 8) | (pal[:, 2] << 16) | (alpha << 24)
            lines.append("static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {" % name)
            for i in range(0, 256, 8):
                lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
            lines.append("};")
            carr(lines, "ti_%s" % name, idx)
            for lv, m in enumerate(amips):
                carr(lines, "ti_%s_m%d" % (name, lv + 1), m)
            lines.append("/* impostores: lado do quadro (m), y da base do modelo, cor do vertice que devolve o brilho */")
            lines.append("const float tex_imp_info[4][2] = { %s };" %
                         ", ".join("{ %.3ff, %.3ff }" % (S, y0) for S, y0 in imp_info))
            lines.append("const int tex_imp_shade = %d;" % int(round(128.0 / s)))
            prev.append((name, (pal[idx] * (idx[..., None] != 255) + 60 * (idx[..., None] == 255)).astype(np.uint8)))
            total += (n * n * 4) // 3 + 1024
            continue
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
            gains[name] = 128.0 / (mt.ESTRADA_PAV if name == "estrada" else s)
            vals = pal[:, 0] | (pal[:, 1] << 8) | (pal[:, 2] << 16) | (alpha << 24)
            lines.append("static const unsigned int tp_%s[256] __attribute__((aligned(16))) = {" % name)
            for i in range(0, 256, 8):
                lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
            lines.append("};")
            carr(lines, "ti_%s" % name, idx)
            for lv, m in enumerate(amips):
                carr(lines, "ti_%s_m%d" % (name, lv + 1), m)
            prev.append((name, (pal[idx] * (idx[..., None] != 255) + 60 * (idx[..., None] == 255)).astype(np.uint8)))
            texrgb[name] = (pal[idx].astype(float), idx != 255)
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
        texrgb[name] = (pal[idx].astype(float), np.ones(idx.shape, bool))
        total += (n * n * 4) // 3 + 1024
    fidx, fpal, fmips = fx_atlas()
    lines.append("static const unsigned int tp_fx[256] __attribute__((aligned(16))) = {")
    for i in range(0, 256, 8):
        lines.append("    " + ", ".join("0x%08x" % int(v) for v in fpal[i:i + 8]) + ",")
    lines.append("};")
    carr(lines, "ti_fx", fidx)
    for lv, m in enumerate(fmips):
        carr(lines, "ti_fx_m%d" % (lv + 1), m)
    lines.append("/* cor do vertice que devolve a cor propria das pedras do calcamento (world.c monta as estradas) */")
    lines.append("const float tex_road_gain = %.3ff;" % gains["estrada"])
    lines.append("")
    lines.append("const TexImage tex_images[TX_COUNT] = {")
    lines.append("    { 0, 0, 0, 0, { 0, 0, 0 }, 0 },")
    for name, n, _, _, dens in TEXTURES:
        if name in SEM_USO:
            lines.append("    { 0, 0, 0, 0, { 0, 0, 0 }, 0 },   /* %s: sem uso no jogo */" % name)
            continue
        lines.append("    { %d, %d, ti_%s, tp_%s, { ti_%s_m1, ti_%s_m2, ti_%s_m3 }, %.1ff }," %
                     (n, n, name, name, name, name, name, dens))
    lines.append("    { 128, 128, ti_fx, tp_fx, { ti_fx_m1, ti_fx_m2, ti_fx_m3 }, 0.0f },   /* particulas */")
    lines.append("    { 0, 0, 0, 0, { 0, 0, 0 }, 0 },   /* roupa do heroi: trocada por plat_tex_set */")
    lines.append("    { 0, 0, 0, 0, { 0, 0, 0 }, 0 },   /* roupa dos moradores: trocada por plat_outfit_npc */")
    lines.append("    { 0, 0, 0, 0, { 0, 0, 0 }, 0 },")
    lines.append("};")
    open(os.path.join(out, "tex_data.c"), "w").write("\n".join(lines) + "\n")
    antes = json.load(open(os.path.join(ASSETS, "gain.json")))
    gains.update({n: antes[n] for n in SEM_USO if n in antes})               # ainda citadas pelos materiais do kit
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
