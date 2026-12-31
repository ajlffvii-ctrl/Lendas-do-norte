#!/usr/bin/env python3
"""Mapa em relevo (tela do SELECT): pinta o mundo do jogo visto de cima e guarda em src/carta_data.c a imagem (quatro pedacos de 256x256
que se encontram na mesma linha de pontos, uma paleta so) e a altura de 65x65 pontos. Tudo sai do proprio jogo: tools/carta_dados.c
compila o codigo dele no PC e diz a cor do chao, a altura, as plantas, as casas e as estradas. Rodar de novo quando o mapa mudar.

Uso: python3 tools/build_carta.py [previa.png]"""
import math
import os
import re
import subprocess
import sys
import tempfile

import cv2
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt, gaussian_filter, gaussian_filter1d
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(HERE)
N, PX, X0, Z0 = 2048, 0.5, 64.0, -64.0            # pontos do desenho grande, metros por ponto e canto noroeste (CARTA_X0, CARTA_Z0 em carta.h)
T = 511                                           # pontos da imagem pronta: 2 pedacos de 256 com a linha do meio repetida
G = 64                                            # quadrados do relevo de cada lado
CAB = 96                                          # bytes das tags do GS antes de cada imagem (como em build_clothes.py)
NEVOA = np.array([168.0, 182.0, 196.0])           # a cor da nevoa em carta.h


def exporta(d):
    mk = open(os.path.join(RAIZ, "Makefile")).read(); mk = mk[mk.index("\nhost:"):]
    src = [f for f in re.findall(r"(?:src|host)/\w+\.c", mk) if os.path.basename(f) not in ("main.c", "game.c", "world.c")]
    subprocess.check_call(["gcc", "-std=c99", "-O1", "-DHOST_BUILD", "-Isrc", "-Ihost", "tools/carta_dados.c"] + src + ["-o", d + "/dados", "-lm"], cwd=RAIZ)
    subprocess.check_call([d + "/dados", str(X0), str(Z0), str(PX), str(N), str(N), d + "/m"], cwd=RAIZ + "/host")
    h = np.fromfile(d + "/m.alt", np.float32).reshape(N, N); cor = np.array(Image.open(d + "/m.ppm")).astype(np.float32)
    txt = re.sub(r"/\*.*?\*/", "", open(RAIZ + "/src/props.h").read(), flags=re.S); e = txt[txt.index("enum {") + 6:txt.index("PM_COUNT };")]
    nomes = [n for n in (x.strip().split("=")[0].strip()[3:] for x in e.split(",")) if n and n != "COUNT0"]
    pl, ob, est = [], [], []
    for l in open(d + "/m.txt"):
        t = l.split()
        if t[0] == "p":
            pl.append((float(t[1]), float(t[2]), int(t[3]), float(t[4])))
        elif t[0] == "o":
            ob.append([float(v) for v in t[1:6]] + [nomes[int(t[6])]])
        else:
            est.append(np.array([float(v) for v in t[1:]]).reshape(-1, 2))
    return h, cor, pl, ob, est


def P(x, z):
    return (x - X0) / PX, (z - Z0) / PX


def sst(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def mist(c, col, a):
    return c * (1 - a[..., None]) + np.asarray(col, float) * a[..., None]


def pinta(h, cor, pl, ob, est):
    R = np.random.default_rng(3); mar = h < 2.0                                     # W_WATER
    gz, gx = np.gradient(gaussian_filter(h, 2.0) * 1.35, PX); n = np.stack([-gx, np.ones_like(h), -gz], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
    L = np.array([-0.55, 0.70, -0.50]); L /= np.linalg.norm(L); s = np.clip(n @ L, 0, 1) / L[1]
    # a camera olha do sul: os paredoes que ela ve estao na sombra, entao ganham pedra mais clara e uma luz de frente
    ing = sst(0.10, 0.42, 1 - n[..., 1]); f = np.array([0.22, 0.42, 0.88]); f /= np.linalg.norm(f)
    pedra = gaussian_filter(R.normal(size=h.shape), (7, 2.5)); pedra /= pedra.std(); pedra = 1 + 0.10 * np.clip(pedra, -2, 2)
    cor = mist(cor, (134, 126, 114), ing * 0.62) * (1 + (pedra - 1) * ing)[..., None]
    C = cor * (0.36 + 0.68 * np.clip(s, 0, 1.5) + 0.42 * ing * np.clip(n @ f, 0, 1))[..., None] * 1.06 + 3
    de = distance_transform_edt(mar) * PX; C = mist(C, (40, 92, 112), mar * (0.35 + 0.45 * sst(2, 26, de))); C = mist(C, (226, 238, 232), mar * np.exp(-((de - 1.2) / 1.0) ** 2) * 0.55)
    im = Image.fromarray(np.uint8(np.clip(C, 0, 255))); D = ImageDraw.Draw(im, "RGBA")
    for lar, c in ((15, (84, 62, 40, 150)), (9, (206, 178, 130, 255))):
        for q in est:
            D.line([P(*a) for a in q], fill=c, width=lar, joint="curve")

    def circ(x, z, r, c):
        a, b = P(x, z); q = r / PX; D.ellipse((a - q, b - q, a + q, b + q), fill=c)
    pin, fol = (9, 10), (11, 12)                                                    # modelos de trees.h (pinheiros e copas largas)
    for x, z, m, e in pl:
        if m in pin:
            circ(x + 2.2, z + 2.6, 3.0 * e, (8, 20, 12, 110))
        elif m in fol:
            circ(x + 2.8, z + 3.2, 4.6 * e, (8, 20, 8, 110))
    k_ = lambda g, *c: tuple(int(v * g) for v in c) + (255,)
    for x, z, m, e in sorted(pl, key=lambda q: q[1]):
        g = R.uniform(0.88, 1.14)
        if m in pin:
            circ(x, z, 3.1 * e, k_(g, 34, 66, 42)); circ(x - 0.7, z - 0.9, 2.0 * e, k_(g, 58, 96, 56)); circ(x - 1.0, z - 1.3, 0.9 * e, k_(g, 96, 136, 78))
        elif m in fol:
            for k in range(5):
                a = k * 1.257 + x; circ(x + math.cos(a) * 2.1 * e, z + math.sin(a) * 2.1 * e, 2.5 * e, k_(g, 56, 94, 34))
            circ(x - 0.9, z - 1.0, 2.9 * e, k_(g, 90, 134, 50)); circ(x - 1.6, z - 1.8, 1.5 * e, k_(g, 132, 172, 72))

    def ret(x, z, y, hx, hz, k, v0=-1.0, v1=1.0, dx=0.0, dz=0.0):
        cs, sn = math.cos(y), math.sin(y); return [P(x + dx + u * hx * k * cs + v * hz * k * sn, z + dz - u * hx * k * sn + v * hz * k * cs) for u, v in ((-1, v0), (1, v0), (1, v1), (-1, v1))]
    casas = {"HOUSE", "HOUSE2", "HOUSE3", "TAVERN", "CABANA", "CABANA2", "CELEIRO", "CASA_BAIXA", "CASA_PRAIA"}; palha = {"CELEIRO", "CASA_BAIXA"}
    for x, z, y, hx, hz, n in ob:
        if n in casas:
            D.polygon(ret(x, z, y, hx, hz, 1.7, dx=3, dz=3.4), fill=(10, 20, 10, 120))
    for x, z, y, hx, hz, n in ob:
        if n in casas:
            c = (190, 146, 84) if n in palha else (158, 96, 66)
            D.polygon(ret(x, z, y, hx, hz, 1.62), fill=(72, 46, 34, 255)); D.polygon(ret(x, z, y, hx, hz, 1.46), fill=c + (255,)); D.polygon(ret(x, z, y, hx, hz, 1.46, v0=-1.0, v1=0.0), fill=tuple(min(255, int(v * 1.28)) for v in c) + (255,))
        elif n.startswith("CEM_WALL"):
            D.line((P(x - hx * math.cos(y), z + hx * math.sin(y)), P(x + hx * math.cos(y), z - hx * math.sin(y))), fill=(170, 166, 154, 255), width=5)
    cx, cz = next((o[0], o[1]) for o in ob if o[5] == "CASTELO"); Q = lambda w: [P(cx - w, cz - w * 0.8), P(cx + w, cz - w * 0.8), P(cx + w, cz + w * 0.8), P(cx - w, cz + w * 0.8)]
    D.polygon([(a + 9, b + 10) for a, b in Q(21)], fill=(10, 16, 10, 130))
    for w, c in ((20.5, (120, 102, 78)), (19, (222, 202, 164)), (16, (150, 136, 106))):
        D.polygon(Q(w), fill=c + (255,))
    D.polygon([P(cx - 13, cz - 5.5), P(cx - 3, cz - 5.5), P(cx - 3, cz + 5.5), P(cx - 13, cz + 5.5)], fill=(228, 208, 170, 255), outline=(110, 92, 70, 255))
    for u, v in ((-19, -15), (19, -15), (-19, 15), (19, 15), (0, -15.7), (0, 15.7)):
        for r, c in ((4.2, (118, 100, 78)), (3.4, (230, 212, 176)), (2.0, (168, 148, 116))):
            circ(cx + u, cz + v, r, c + (255,))
    return np.array(im).astype(np.float32)


def nevoa(a, h):
    """a beira do mapa some na nevoa, em rolos; ao norte ela comeca antes (fica longe da camera) e os picos altos saem por cima dela"""
    n = len(a); x = (np.arange(n) + 0.5) / n * 1024.0; X, Z = np.meshgrid(x, x)
    r = np.random.default_rng(4); f = sum(cv2.resize(r.uniform(-1, 1, (int(1024 / e) + 3,) * 2).astype(np.float32), (int((int(1024 / e) + 3) * e * n / 1024),) * 2, interpolation=cv2.INTER_CUBIC)[:n, :n] * w for e, w in ((110, 0.55), (52, 0.3), (25, 0.15)))
    beira = lambda d: np.maximum(np.clip(1 - (d + 34 * f) / 92, 0, 1) ** 1.3, sst(44, 7, d))      # na ultima fileira so ha a cor do fundo: o corte nao aparece
    lado = np.minimum(X, 1024 - X); pico = sst(46, 84, h + 16 * f) * sst(40, 150, lado)
    k = np.maximum(beira(np.minimum(lado, 1024 - Z)), beira(Z * 0.72) * (1 - pico))
    return a * (1 - k[..., None]) + (NEVOA + 40 * (np.clip(f, 0, 1) * (1 - k))[..., None]) * k[..., None]


def paleta(a, n=256):
    """256 cores para o mapa todo (k-means em cores com o verde mais fino) e pontilhado leve"""
    w = np.array([0.9, 1.35, 0.8]); p = a.reshape(-1, 3) * w; r = np.random.default_rng(1); am = p[r.choice(len(p), 60000, False)].astype(np.float32)
    im = Image.fromarray(np.uint8(np.clip(a, 0, 255))).quantize(n, Image.Quantize.MEDIANCUT); c = np.array(im.getpalette()[:n * 3], np.float32).reshape(-1, 3) * w; c = np.vstack([c, am[:n - len(c)]]) if len(c) < n else c
    for _ in range(24):
        d = ((am[:, None] - c[None]) ** 2).sum(2) if len(am) * n < 2e7 else None; q = d.argmin(1); s = np.stack([np.bincount(q, am[:, k], n) for k in range(3)], 1); m = np.bincount(q, minlength=n); c = np.where(m[:, None] > 0, s / np.maximum(m, 1)[:, None], am[r.integers(0, len(am), n)]).astype(np.float32)
    pal = np.uint8(np.clip(np.round(c / w), 0, 255)); pal[((pal - NEVOA) ** 2).sum(1).argmin()] = NEVOA; c = pal * w
    H, W = a.shape[:2]; o = np.zeros((H, W), np.uint8); e = (a * w).astype(np.float32).copy()
    kd = cKDTree(c)
    for y in range(H):                                                              # difusao de erro linha a linha (60%), so para baixo
        o[y] = kd.query(e[y])[1]; er = (e[y] - c[o[y]]) * 0.60
        if y + 1 < H:
            e[y + 1] += er * 0.5; e[y + 1, 1:] += er[:-1] * 0.25; e[y + 1, :-1] += er[1:] * 0.25
    return o, pal


def matriz(decl, v, por, fmt="%d"):
    v = [fmt % x for x in np.asarray(v).ravel()]; return "%s = {\n%s\n};" % (decl % len(v), ",\n".join(",".join(v[i:i + por]) for i in range(0, len(v), por)))


def main():
    with tempfile.TemporaryDirectory() as d:
        h, cor, pl, ob, est = exporta(d)
    g = pinta(h, cor, pl, ob, est)
    # cada ponto da imagem pronta fica num no da grade de 1024 m / 510: o primeiro em cima da beirada, o ultimo tambem
    b = gaussian_filter(g, (1.55, 1.55, 0)); u = np.linspace(0, N - 1, T); U, V = np.meshgrid(u, u); a = cv2.remap(b, U.astype(np.float32), V.astype(np.float32), cv2.INTER_LINEAR)
    a = np.clip(a + (a - cv2.GaussianBlur(a, (0, 0), 1.0)) * 0.75, 0, 255); a = np.clip(nevoa(a, cv2.remap(gaussian_filter(h, 4), U.astype(np.float32), V.astype(np.float32), cv2.INTER_LINEAR)), 0, 255)
    idx, pal = paleta(a)
    if len(sys.argv) > 1:
        Image.fromarray(pal[idx]).save(sys.argv[1])
    k = np.linspace(0, N - 1, G + 1).astype(int); alt = np.maximum(gaussian_filter(h, 5)[np.ix_(k, k)], 1.4)
    d = np.minimum(np.arange(G + 1), G - np.arange(G + 1)) * 1024.0 / G; dn = np.where(np.arange(G + 1) < G / 2, 999.0, d)      # a beira desce para dentro da nevoa: nao se ve o corte. Ao norte nao: a descida ficaria escondida atras da serra
    alt = 6.0 + (alt - 6.0) * sst(0, 72, np.minimum.outer(dn, d))
    for j in range(2):                                                              # no fundo, ou a serra passa bem acima das nuvens (70 m) ou fica embaixo delas: sem lascas
        v = alt[j]; alt[j] = np.where(gaussian_filter1d(v, 1.2) > 71, np.maximum(v, 76), np.minimum(v, 62))
    alt = np.uint16(np.round(alt * 64))
    q = np.arange(256); c = np.zeros((256, 4), np.uint8); c[(q & ~0x18) | ((q & 0x08) << 1) | ((q & 0x10) >> 1)] = np.c_[pal, np.full(256, 0x80, np.uint8)]; z = np.zeros(CAB, np.uint8)
    v = pal[:, 0].astype(int) | pal[:, 1].astype(int) << 8 | pal[:, 2].astype(int) << 16 | 0x80000000
    o = ["/* Gerado por tools/build_carta.py - nao editar. O mapa em relevo da tela do SELECT: imagem e altura do mundo do jogo */", '#include "tex.h"', '#include "carta_data.h"', "",
         matriz("static const unsigned int carta_pal[%d]", v, 12, "0x%08x"), matriz("const unsigned short carta_alt[%d]", alt, 24)]
    for n in range(4):
        y, x = divmod(n, 2); t = idx[y * 255:y * 255 + 256, x * 255:x * 255 + 256]
        o.append(matriz("static unsigned char carta_gs" + str(n) + "[%d] __attribute__((aligned(64)))", np.concatenate([z, t.ravel(), z, c.ravel(), np.zeros(32, np.uint8)]), 64))
    o.append("const TexImage carta_tex[4] = {\n%s };" % ",\n".join("    { 256, 256, carta_gs%d + %d, carta_pal, { 0, 0, 0 }, 0.0f, carta_gs%d }" % (n, CAB, n) for n in range(4)))
    open(RAIZ + "/src/carta_data.c", "w").write("\n".join(o) + "\n")
    open(RAIZ + "/src/carta_data.h", "w").write("""/* Gerado por tools/build_carta.py - nao editar. Mapa em relevo da tela do SELECT */
#ifndef CARTA_DATA_H
#define CARTA_DATA_H
#include "tex.h"
#define CARTA_G %d                                  /* quadrados do relevo de cada lado (altura nos cantos, 1/64 m) */
extern const unsigned short carta_alt[(CARTA_G + 1) * (CARTA_G + 1)];
/* quatro pedacos de 256x256 (noroeste, nordeste, sudoeste, sudeste) sem mipmap; a ultima linha de um e a primeira do outro.
   gs: 6 qwords de tags, imagem, 6 de tags, paleta e TEXFLUSH, prontos para plat_carta_tex */
extern const TexImage carta_tex[4];
#endif
""" % G)
    print("carta: imagem %dx%d, %d cores, altura %.1f a %.1f m, %.0f KB" % (T, T, len(np.unique(idx)), alt.min() / 64, alt.max() / 64, os.path.getsize(RAIZ + "/src/carta_data.c") / 1024))


if __name__ == "__main__":
    main()
