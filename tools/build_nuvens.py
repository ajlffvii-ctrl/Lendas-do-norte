#!/usr/bin/env python3
"""Nuvens do ceu -> src/nuvem_data.c: uma folha de 256 x 192 com cinco nuvens (e a lua), de 8 bits.

Cada nuvem e um volume de verdade: torres de esferas umas sobre as outras, com a base reta, e um ruido em gomos por cima (couve-flor). A luz atravessa
o volume (quanto de nuvem ha entre cada ponto e o sol) e a imagem e o que chega ao olho, com a beirada nitida. Sao guardadas tres luzes separadas: a do sol
alto, a do sol baixo e a do ceu. O indice de cada ponto escolhe (opacidade, sol alto, sol baixo, ceu) numa tabela de 240, e o jogo faz a paleta com as cores
da hora (nuvem_paleta em src/render.c): a mesma folha serve de dia, no por do sol e a noite.

Uso: python3 tools/build_nuvens.py"""
import os
import sys

import numpy as np
from scipy import ndimage as ndi

AQUI = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(AQUI)
SS, DZ = 2, 2.0                                               # pontos por texel; espessura de cada fatia
SOL, BAIXO = np.array([-0.42, 0.80, 0.43]), np.array([-0.93, 0.10, 0.34])


def ruido(forma, s, sd):
    z = ndi.gaussian_filter(np.random.RandomState(sd).normal(size=forma).astype(np.float32), s, mode="wrap"); return z / z.std()


def esferas(torres, rng):
    """torres: (x, z, raio da base, altura) em texels*SS -> esferas (x, y, z, r) em tres tamanhos"""
    L = []
    for cx, cz, r0, alto in torres:
        y, r, x, z = r0 * 0.30, r0, cx, cz; pais = []
        while y + r * 0.9 < alto or not pais:
            pais.append((x, y, z, r)); r *= rng.uniform(0.80, 0.92); y += r * rng.uniform(0.50, 0.72); x += r * rng.uniform(-0.30, 0.30); z += r * rng.uniform(-0.25, 0.25)
            if r < r0 * 0.30:
                break
        for k in range(int(5 + r0 / 9)):                      # saia: a nuvem se espalha na base
            a = rng.uniform(0, 2 * np.pi); d = r0 * rng.uniform(0.7, 1.35); q = r0 * rng.uniform(0.32, 0.58); pais.append((cx + d * np.cos(a), q * 0.45, cz + d * np.sin(a) * 0.8, q))
        L += pais
        for nivel, (n, a, b) in enumerate(((9, 0.34, 0.52), (6, 0.36, 0.52))):
            filhos = []
            for x_, y_, z_, r_ in pais:
                for _ in range(n):
                    u = rng.normal(size=3); u /= np.linalg.norm(u); u[1] = abs(u[1]) * 0.9 - 0.08; u /= np.linalg.norm(u); q = r_ * rng.uniform(a, b); d = r_ * rng.uniform(0.72, 0.95)
                    if z_ + d * u[2] < cz - r0 * 0.4 and nivel:
                        continue                              # as costas nao aparecem
                    filhos.append((x_ + d * u[0], y_ + d * u[1], z_ + d * u[2], q))
            L += filhos; pais = filhos
    return L


def volume(W, H, torres, sd, base=10, sigma=0.16, fofo=1.0):
    """nuvem de W x H texels -> premultiplicado (H, W, 4): opacidade, sol alto, sol baixo, ceu"""
    rng = np.random.RandomState(sd); X, Y, Z = W * SS, H * SS, int(H * SS * 1.25 / DZ); D = np.full((Z, Y, X), 40.0, np.float32); zc = Z * DZ / 2
    for x, y, z, r in esferas([(a * SS, b * SS, c * SS, d * SS) for a, b, c, d in torres], rng):
        y += base * SS; z += zc; m = r + 14
        i0, i1 = [int(np.clip(v / DZ, 0, Z)) for v in (z - m, z + m + DZ)]; j0, j1 = [int(np.clip(v, 0, Y)) for v in (y - m, y + m + 1)]; k0, k1 = [int(np.clip(v, 0, X)) for v in (x - m, x + m + 1)]
        if i1 <= i0 or j1 <= j0 or k1 <= k0:
            continue
        zz, yy, xx = np.ogrid[i0:i1, j0:j1, k0:k1]; q = np.sqrt((zz * DZ - z) ** 2 + (yy - y) ** 2 + (xx - x) ** 2, dtype=np.float32) - r; s = D[i0:i1, j0:j1, k0:k1]
        h = np.clip(0.5 + 0.5 * (s - q) / 3.0, 0, 1); s[:] = s + (q - s) * h - 3.0 * h * (1 - h)                                 # uniao com o canto um pouco arredondado
    f = (Z, Y, X); gomo = lambda s, k: 1 - 1.25 * np.abs(ruido(f, (s / DZ, s, s), sd * 10 + k)); D -= fofo * (3.4 * gomo(7.0, 1) + 2.2 * gomo(3.4, 2) + 1.0 * gomo(1.7, 3)) - 1.0
    alto = np.arange(Y, dtype=np.float32)[None, :, None]; chao = base * SS + 2.2 * ruido((Z, X), (14 / DZ, 14), sd + 77)[:, None, :]
    larg = 2.0 + 5.0 * np.clip(1 - (alto - base * SS) / (0.35 * Y), 0, 1); R = np.clip(0.5 - D / larg, 0, 1); R *= np.clip((alto - chao) / 7.0 + 0.5, 0, 1); R = R * R * (3 - 2 * R)
    # luz: quanto de nuvem ha no caminho, medido com metade dos pontos
    p = ndi.zoom(R, (1, 0.5, 0.5), order=1); g = np.mgrid[0:p.shape[0], 0:p.shape[1], 0:p.shape[2]].astype(np.float32); s2 = 2.0

    def tau(d):
        o = np.zeros(p.shape, np.float32); t, ds = 1.5, 3.0
        while t < 260:
            o += ndi.map_coordinates(p, [g[0] + d[2] * t / DZ, g[1] + d[1] * t / s2, g[2] + d[0] * t / s2], order=1, mode="constant", prefilter=False) * ds; t += ds * 0.5; ds *= 1.17; t += ds * 0.5
        return o * sigma * 0.62
    n = lambda v: v / np.linalg.norm(v); espalha = lambda t: sum(a * np.exp(-b * t) for a, b in ((0.36, 1.0), (0.30, 0.34), (0.20, 0.11), (0.14, 0.035)))
    s_alto, s_baixo = espalha(tau(n(SOL))), espalha(tau(n(BAIXO))); ceu = 0.30 + 0.70 * espalha(tau(np.array([0.0, 1.0, 0.0])) * 0.8)
    ceu *= 1 - 0.38 * ndi.gaussian_filter(p, (9 / DZ, 4.5, 4.5)); vol = [np.repeat(np.repeat(v, 2, 1), 2, 2)[:, :Y, :X] for v in (s_alto, s_baixo, ceu)]
    # do olho para o fundo; as fatias da frente aparecem mais altas (quem olha de baixo ve um pouco da base)
    img = np.zeros((Y, X, 4), np.float64); T = np.ones((Y, X))
    for i in range(Z - 1, -1, -1):
        sh = int(round((i - Z / 2) * DZ * 0.16)); a = 1 - np.exp(-sigma * DZ * 1.9 * R[i]); a = np.roll(a, sh, 0); w = T * a; T *= 1 - a; img[..., 0] += w
        for c in range(3):
            img[..., c + 1] += w * np.roll(vol[c][i], sh, 0)
    img = img[::-1].reshape(H, SS, W, SS, 4).mean((1, 3)); return img


def mar(W=256, H=128, sd=8, sigma=0.15):
    """as nuvens do mapa, vistas de cima: um tapete de cumulos que repete dos dois lados -> premultiplicado (H, W, 4)"""
    rng = np.random.RandomState(sd); X, Y, Z = W * SS, H * SS, 72; D = np.full((Z, Y, X), 30.0, np.float32); zz, yy, xx = np.ogrid[0:Z, 0:Y, 0:X]

    def bola(x, y, z, r):
        m = r + 12; ax = np.arange(int(x - m), int(x + m) + 1); ay = np.arange(int(y - m), int(y + m) + 1); i0, i1 = [int(np.clip(v / DZ, 0, Z)) for v in (z - m, z + m + DZ)]
        q = np.sqrt((zz[i0:i1] * DZ - z) ** 2 + (ay[None, :, None] - y) ** 2 + (ax[None, None, :] - x) ** 2, dtype=np.float32) - r; k = np.ix_(np.arange(i0, i1), ay % Y, ax % X); s = D[k]
        h = np.clip(0.5 + 0.5 * (s - q) / 3.0, 0, 1); D[k] = s + (q - s) * h - 3.0 * h * (1 - h)
    n = int(W * H / 260); g = [(rng.uniform(0, X), rng.uniform(0, Y)) for _ in range(n)]; campo = ruido((Y, X), 30, sd + 5)
    for x, y in g:
        c = campo[int(y) % Y, int(x) % X]
        if c < -1.25:                                            # umas clareiras
            continue
        r = rng.uniform(13, 30) * (1 + 0.25 * np.clip(c, -1, 1.5)); bola(x, y, 14 + r * 0.5, r)
        for _ in range(11):
            u = rng.normal(size=3); u /= np.linalg.norm(u); u[2] = abs(u[2]); q = r * rng.uniform(0.34, 0.55); d = r * 0.86; a, b, e = x + d * u[0], y + d * u[1], 14 + r * 0.5 + d * u[2]; bola(a, b, e, q)
            for _ in range(3):
                w = rng.normal(size=3); w /= np.linalg.norm(w); w[2] = abs(w[2]); bola(a + q * 0.86 * w[0], b + q * 0.86 * w[1], e + q * 0.86 * w[2], q * rng.uniform(0.35, 0.5))
    f = (Z, Y, X); gomo = lambda s, k: 1 - 1.25 * np.abs(ruido(f, (s / DZ, s, s), sd * 10 + k)); D -= 2.6 * gomo(6.0, 1) + 1.8 * gomo(3.0, 2) + 0.9 * gomo(1.6, 3) - 1.0
    R = np.clip(0.5 - D / 3.0, 0, 1); R = R * R * (3 - 2 * R); p = ndi.zoom(R, (1, 0.5, 0.5), order=1, mode="grid-wrap", grid_mode=True); g = np.mgrid[0:p.shape[0], 0:p.shape[1], 0:p.shape[2]].astype(np.float32)

    def tau(d):
        o = np.zeros(p.shape, np.float32); t, ds = 1.5, 3.0
        while t < 120:
            z = g[0] + d[2] * t / DZ; v = ndi.map_coordinates(p, [np.clip(z, 0, Z - 1), (g[1] + d[1] * t / 2) % p.shape[1], (g[2] + d[0] * t / 2) % p.shape[2]], order=1, mode="grid-wrap", prefilter=False); o += np.where(z < Z - 1, v, 0) * ds; t += ds * 0.5; ds *= 1.17; t += ds * 0.5
        return o * sigma
    espalha = lambda t: sum(a * np.exp(-b * t) for a, b in ((0.42, 1.0), (0.30, 0.34), (0.17, 0.11), (0.11, 0.035))); L = np.array([-0.70, -0.52, 0.49]); s = espalha(tau(L / np.linalg.norm(L))); c = 0.35 + 0.65 * espalha(tau(np.array([0, 0, 1.0])) * 0.8)
    vol = [np.repeat(np.repeat(v, 2, 1), 2, 2) for v in (s, c)]; img = np.zeros((Y, X, 4)); T = np.ones((Y, X))
    for i in range(Z - 1, -1, -1):                               # do alto para baixo
        a = 1 - np.exp(-sigma * DZ * 1.9 * R[i]); w = T * a; T *= 1 - a; img[..., 0] += w; img[..., 1] += w * vol[0][i]; img[..., 3] += w * vol[1][i]
    return img.reshape(H, SS, W, SS, 4).mean((1, 3))


def fiapos(W, H, sd):
    """nuvem alta e fina, em fios"""
    f = (H * SS, W * SS); a = ruido(f, (3.0, 34), sd) + 0.8 * ruido(f, (1.4, 20), sd + 1) + 0.9 * ruido(f, (14, 40), sd + 2); yy, xx = np.mgrid[0:f[0], 0:f[1]]; u, v = xx / f[1] * 2 - 1, yy / f[0] * 2 - 1
    a = np.clip((a / 1.56 - 0.15) * 0.62, 0, 1) * np.clip((1 - u ** 2) * 1.7, 0, 1) * np.clip((1 - v ** 2) * 1.5, 0, 1) * 0.62; o = np.stack([a, a * 0.92, a * 0.85, a * 0.95], -1); return o.reshape(H, SS, W, SS, 4).mean((1, 3))


def lua(N):
    """lua cheia com as manchas; o 2o canal e o brilho dela"""
    n = N * 4; yy, xx = np.mgrid[0:n, 0:n]; r = np.hypot(xx - n / 2 + .5, yy - n / 2 + .5) / (n * 0.40); m = ruido((n, n), 11, 5) + 0.6 * ruido((n, n), 4.5, 9); a = np.clip((1 - r) * n * 0.40 / 1.5 + 0.5, 0, 1)
    b = np.clip(0.88 - 0.17 * np.clip(m - 0.1, 0, 2) + 0.05 * ruido((n, n), 1.6, 3), 0.35, 1) * (0.80 + 0.20 * np.sqrt(np.clip(1 - r ** 2, 0, 1))); return np.stack([a, a * b], -1).reshape(N, 4, N, 4, 2).mean((1, 3))


NUVENS = [   # x, y, largura, altura na folha; torres (x, z, raio, altura em texels); semente
    ((0, 0, 256, 96), [(52, 0, 19, 40), (84, 7, 25, 64), (116, -5, 28, 83), (149, 9, 20, 42), (181, -2, 25, 67), (212, 3, 16, 34), (30, 3, 12, 21), (234, 0, 8, 13)], 5),
    ((0, 96, 128, 64), [(36, 0, 15, 30), (61, 3, 20, 51), (85, -2, 14, 30), (104, 2, 10, 18), (20, 2, 8, 14)], 12),
    ((128, 96, 128, 64), [(30, 0, 14, 25), (54, 2, 17, 34), (78, -3, 15, 29), (99, 2, 12, 23), (112, 0, 8, 14)], 23)]
PEQUENA, FIAPO, LUA = (0, 160, 96, 32), (96, 160, 128, 32), (224, 160, 32, 32)


def folha():
    F = np.zeros((192, 256, 4))
    for (x, y, w, h), torres, sd in NUVENS:
        F[y:y + h, x:x + w] = volume(w, h, torres, sd); print("nuvem", (x, y, w, h), flush=True)
    x, y, w, h = PEQUENA; F[y:y + h, x:x + w] = volume(w, h, [(28, 0, 9, 16), (45, 1, 11, 21), (64, -1, 9, 15), (78, 0, 6, 10)], 31, base=6); x, y, w, h = FIAPO; F[y:y + h, x:x + w] = fiapos(w, h, 40)
    for x, y, w, h in [n[0] for n in NUVENS] + [PEQUENA, FIAPO]:                 # beirada transparente: uma nuvem nao vaza na vizinha
        k = np.minimum(np.minimum(np.arange(w), np.arange(w)[::-1])[None, :], np.minimum(np.arange(h), np.arange(h)[::-1])[:, None]); F[y:y + h, x:x + w] *= np.clip(k / 3.0, 0, 1)[..., None]
    return F


def indices(F):
    """(192, 256, 4) premultiplicado -> indices e tabela de 256 (opacidade 0..128, sol alto, sol baixo, ceu 0..255); 0 = vazio, 241.. = a lua"""
    from scipy.cluster.vq import kmeans2
    from scipy.spatial import cKDTree
    I = np.zeros(F.shape[:2], int); T = np.zeros((256, 4)); P = F.reshape(-1, 4) * [1.25, 1.0, 0.8, 0.8]; vis = P[:, 0] > 0.012; np.random.seed(4)
    c, _ = kmeans2(P[vis], 239, 30, minit="++"); c = c[~np.isnan(c).any(1)]; c = np.concatenate([np.zeros((1, 4)), c]); I[:] = cKDTree(c).query(P)[1].reshape(I.shape)
    a = np.clip(c[:, 0] / 1.25, 0, 1); T[:len(c), 0] = a * 128; T[:len(c), 1:] = np.clip(c[:, 1:] / [1.0, 0.8, 0.8] / np.maximum(a, 1e-3)[:, None], 0, 1) * 255; T[:len(c)][a * 128 < 1.0] = [0, 205, 150, 180]            # vazio, mas da cor da beirada: o filtro mistura os vizinhos
    x, y, w, h = LUA; L = lua(w); l = L.reshape(-1, 2); q = l[l[:, 0] > 0.02]; b, _ = kmeans2(q, 15, 30, minit="++"); b = b[~np.isnan(b).any(1)]; k = cKDTree(np.concatenate([[[0, 0]], b])).query(l)[1].reshape(h, w)
    I[y:y + h, x:x + w] = np.where(k > 0, k + 240, 0); T[241:241 + len(b), 0] = np.clip(b[:, 0], 0, 1) * 128; T[241:241 + len(b), 1] = np.clip(b[:, 1] / np.maximum(b[:, 0], 1e-3), 0, 1) * 255
    return I, np.round(T).astype(int)


def indices_mar(M, sol=(182, 176, 162), ceu=(98, 114, 142)):
    """nuvens do mapa: cores prontas, 256 com opacidade"""
    from scipy.cluster.vq import kmeans2
    from scipy.spatial import cKDTree
    a = M[..., :1]; c = np.clip(M[..., 1:2] * sol + M[..., 3:4] * ceu, 0, 255 * a); P = np.concatenate([a * 255 * 1.2, c], -1).reshape(-1, 4); np.random.seed(2); k, _ = kmeans2(P, 256, 25, minit="++"); k = k[~np.isnan(k).any(1)]
    al = np.clip(k[:, 0] / 306.0, 1e-3, 1); q = np.clip(k[:, 1:] / al[:, None], 0, 255); q[al < 0.02] = (214, 220, 230); pal = [int(r) | int(g) << 8 | int(b) << 16 | int(x * 128 + 0.5) << 24 for (r, g, b), x in zip(q, al)]
    return cKDTree(k).query(P)[1].reshape(M.shape[:2]), pal + [0] * (256 - len(pal))


def escreve(I, T, mapa, dest=None):
    ln = ["/* Nuvens (gerado por tools/build_nuvens.py; nao editar) */", '#include "nuvem.h"', "", "/* 256 x 192: indices de nuvem_tab; a paleta sai dela com as cores da hora (r_clouds) */",
          "const unsigned char nuvem_idx[%d] __attribute__((aligned(64))) = {" % I.size]
    v = I.ravel(); ln += ["    " + ",".join(map(str, v[i:i + 64])) + "," for i in range(0, len(v), 64)] + ["};", "/* opacidade (0 a 128), luz do sol alto, do sol baixo e do ceu; de NUVEM_LUA em diante: opacidade e brilho da lua */",
           "const unsigned char nuvem_tab[256][4] = {"] + ["    " + ", ".join("{ %d, %d, %d, %d }" % tuple(q) for q in T[i:i + 8]) + "," for i in range(0, 256, 8)] + ["};", "unsigned int nuvem_pal[256] __attribute__((aligned(64)));", "/* nuvens do mapa, vistas de cima: 256 x 128, repete dos dois lados */",
           "const unsigned char nuvem_mar_idx[%d] __attribute__((aligned(64))) = {" % mapa[0].size] + ["    " + ",".join(map(str, l)) + "," for l in mapa[0].reshape(-1, 64)] + ["};", "const unsigned int nuvem_mar_pal[256] = {"] + [
           "    " + ", ".join("0x%08x" % v for v in mapa[1][i:i + 8]) + "," for i in range(0, 256, 8)] + ["};", ""]
    open(dest or os.path.join(RAIZ, "src/nuvem_data.c"), "w").write("\n".join(ln))


if __name__ == "__main__":
    arq = os.environ.get("NUVEM_NPY"); z = np.load(arq) if arq and os.path.exists(arq) else dict(ceu=folha(), mapa=mar())      # NUVEM_NPY guarda as folhas prontas (para mexer so na paleta)
    if arq: np.savez(arq, ceu=z["ceu"], mapa=z["mapa"])
    I, T = indices(z["ceu"]); escreve(I, T, indices_mar(z["mapa"])); print("nuvem_data.c: %d cores" % len(np.unique(I)))
