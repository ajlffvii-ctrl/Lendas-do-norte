#!/usr/bin/env python3
"""Cabelos (partes 1 a 3 do homem, 1 a 4 da mulher): as malhas reduzidas cortavam caminho por dentro do couro cabeludo e a
pele aparecia em manchas (a nuca do REPARTIDO feminino ficava careca). Aqui os vertices que ficaram por baixo da pele sobem,
no sentido do centro da cabeca para fora, o minimo para cobrir. Na testa e nas orelhas so as faltas pequenas contam, para a
linha do cabelo ficar onde estava. Pode rodar de novo: quem ja cobre nao se move.
Uso: python3 patch_cabelo.py [dir_src]"""
import glob
import os
import re
import sys

import numpy as np

FOLGA = (0.0020, 0.0030)      # distancia minima ate a pele: malha de perto, malha de longe
PASSA = (0.0140, 0.0180)      # quanto a pele passava, no maximo, na nuca e no alto da cabeca
PASSA_ROSTO = (0.0030, 0.0040)      # o mesmo na testa
PASSA_ORELHA = (0.0045, 0.0060)
ESTILOS = {"m": ("p1", "p2", "p3"), "f": ("p1", "p2", "p3", "p4")}


def amostras(P, T, n):
    """pontos espalhados em cada triangulo"""
    b = np.array([(i / n, j / n, (n - i - j) / n) for i in range(n + 1) for j in range(n + 1 - i)])
    return np.einsum("sk,tkc->tsc", b, P[T]).reshape(-1, 3)


def raios(c, D, V, T):
    """cada raio c + t D contra os triangulos: a camada mais de fora (triangulo ou -1, t, baricentricas)"""
    a, e1, e2 = V[T[:, 0]], V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]
    tri = np.full(len(D), -1); best = np.full(len(D), -1e9); bar = np.zeros((len(D), 3))
    s = c - a
    q = np.cross(s, e1)
    for k in range(len(T)):
        h = np.cross(D, e2[k]); det = h @ e1[k]
        ok = np.abs(det) > 1e-12
        d = np.where(ok, det, 1)
        u = np.where(ok, (h @ s[k]) / d, -1)
        v = np.where(ok, (D @ q[k]) / d, -1)
        t = np.where(ok, (e2[k] @ q[k]) / d, -1)
        hit = ok & (u >= -1e-4) & (v >= -1e-4) & (u + v <= 1.0001) & (t > 0) & (t > best)
        tri[hit] = k; best[hit] = t[hit]; bar[hit] = np.c_[1 - u - v, u, v][hit]
    return tri, best, bar


def cobre(V, T, H, Ht, l):
    _, ini, inv = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True)      # vertices repetidos andam juntos
    inv = inv.ravel(); W = V[ini].copy(); Tw = inv[T]
    c = np.array([0.0, H[:, 1].max() - 0.082, -0.012])                                            # centro do cranio
    S = amostras(H, Ht, 6 if l == 0 else 10)
    D = S - c; r = np.linalg.norm(D, axis=1)
    k = (r > 0.05) & (S[:, 1] > c[1] - 0.085); S = S[k]; D = D[k] / r[k, None]; r = r[k]
    lim = np.full(len(S), PASSA[l])
    lim[(S[:, 2] > 0.030) & (S[:, 1] < H[:, 1].max() - 0.022)] = PASSA_ROSTO[l]
    lim[(np.abs(S[:, 0]) > 0.056) & (np.abs(S[:, 2] + 0.005) < 0.040) & (S[:, 1] < c[1] + 0.025)] = PASSA_ORELHA[l]
    tri, t, _ = raios(c, D, W, Tw)
    conta = (tri >= 0) & (r - t < lim) & (t - r < 0.02)
    antes = ((r - t > 0) & conta).sum() / max(conta.sum(), 1)
    D, r = D[conta], r[conta]
    W0 = W.copy()
    raio = np.linalg.norm(W0 - c, axis=1); fora = (W0 - c) / raio[:, None]
    sobe = np.zeros(len(W))
    for _ in range(60):
        tri, t, b = raios(c, D, W, Tw)
        m = tri >= 0
        falta = r[m] + FOLGA[l] - t[m]
        p = falta > 1e-4
        if not p.any():
            break
        w = b[m][p] * (falta[p] / (b[m][p] ** 2).sum(1))[:, None]
        up = np.zeros(len(W))
        for j in range(3):
            np.maximum.at(up, Tw[tri[m][p], j], w[:, j])
        sobe = np.minimum(sobe + np.minimum(up, 0.003) * 0.7, PASSA[l] + FOLGA[l])
        W = W0 + fora * sobe[:, None]
    tri, t, _ = raios(c, D, W, Tw)
    depois = ((tri >= 0) & (r - t > 0)).sum() / max(len(r), 1)
    return W[inv], antes, depois, sobe * 1000


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    A = {f: open(f).read() for f in sorted(glob.glob(os.path.join(src, "skin_data*.c")))}
    defs = {}
    for f, t in A.items():
        for m in re.finditer(r"\b(hero_[mf]_(?:p[1-4]|e19)_l[01]_(?:pos|tri))\[\d+\] = \{(.*?)\n\};", t, re.S):
            defs[m.group(1)] = (f, m)

    def num(n, ty):
        return np.array([ty(x.strip().rstrip("f")) for x in defs[n][1].group(2).split(",") if x.strip()]).reshape(-1, 3)

    for k in "mf":
        for p in ESTILOS[k]:
            for l in (0, 1):
                n = "hero_%s_%s_l%d" % (k, p, l)
                V, antes, depois, mov = cobre(num(n + "_pos", float), num(n + "_tri", int),
                                              num("hero_%s_e19_l%d_pos" % (k, l), float), num("hero_%s_e19_l%d_tri" % (k, l), int), l)
                print("%s: pele aparecendo em %4.1f%% -> %4.1f%%; vertices subiram %.1f mm em media, %.1f no maximo" % (
                    n, antes * 100, depois * 100, mov.mean(), mov.max()))
                v = ["%.5g" % x for x in V.ravel()]
                v = [(x if "." in x or "e" in x else x + ".0") + "f" for x in v]
                novo = "\n" + "\n".join("    " + ", ".join(v[i:i + 12]) + "," for i in range(0, len(v), 12))
                f, mm = defs[n + "_pos"]
                alvo = mm.group(0)
                assert A[f].count(alvo) == 1
                A[f] = A[f].replace(alvo, alvo[:alvo.index("{") + 1] + novo + "\n};")
    for f, t in A.items():
        open(f, "w").write(t)


if __name__ == "__main__":
    main()
