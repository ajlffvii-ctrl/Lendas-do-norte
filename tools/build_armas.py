#!/usr/bin/env python3
"""Espadas, machado, maca e escudos do heroi (e do guarda) -> src/armas_data.c.

As malhas antigas eram do kit de fantasia reduzidas no computador: a reducao abria frestas entre as tabuas do escudo, no meio da lamina das
espadas e no cabo do machado, e entortava o aro e o anel do escudo. Aqui cada peca e modelada direto com poucos triangulos, sem furos, no
mesmo lugar e do mesmo tamanho das antigas (as animacoes, o rastro da lamina e a bainha continuam valendo).

Cada peca tem o espaco dela:
  armas    +z = lamina, x = largura, y = espessura, empunhadura em z = -0.10
  escudos  +y = frente, centro na origem, tabuas ao longo de z
e vai para a mao (ou antebraco) e para a cintura (ou costas) dos dois corpos. Na bainha a espada so tem o punho: a lamina nao aparece.

Tira as malhas antigas de src/skin_data*.c, se ainda estiverem la.

Uso: python3 tools/build_armas.py   (depois de corta_cabecas.py)"""
import glob
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_cabecas import Malha, malha_c    # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F_PLANO, F_METAL = 1, 32
X, Y, Z = np.eye(3)
C = lambda *c: np.array(c, float)
CARVALHO = [C(126, 86, 48), C(112, 74, 40), C(134, 94, 56), C(118, 80, 46), C(106, 70, 38), C(128, 90, 52)]
FERRO, FERRO_E, FERRO_C = C(112, 114, 124), C(76, 78, 86), C(150, 152, 162)
ACO, ACO_C, ACO_E = C(186, 190, 200), C(222, 226, 236), C(128, 132, 142)
LATAO, LATAO_E = C(214, 176, 92), C(156, 116, 52)
COURO, COURO_E, COURO_C = C(96, 62, 36), C(58, 36, 22), C(132, 90, 54)


class Peca:
    """triangulos soltos com cor por canto; as normais lisas saem dos vizinhos do mesmo grupo"""

    def __init__(s):
        s.P, s.C, s.F, s.G, s.n = [], [], [], [], 0

    def tri(s, P, cor, flg=0, liso=None, fora=None):
        """P: (n, 3, 3); cor: (n, 3, 3) ou uma so; liso: nome do grupo de superficie lisa (None = faces planas); fora: ponto (ou pontos) de
        dentro, para virar os triangulos para fora"""
        P = np.asarray(P, float).reshape(-1, 3, 3); cor = np.broadcast_to(np.asarray(cor, float), P.shape).copy(); n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); k = np.linalg.norm(n, axis=1) > 1e-10; P, cor, n = P[k], cor[k], n[k]
        if fora is not None:
            fo = np.broadcast_to(np.asarray(fora, float), (len(k), 3))[k]; v = np.einsum("ij,ij->i", n, P.mean(1) - fo) < 0; P[v], cor[v] = P[v][:, [0, 2, 1]], cor[v][:, [0, 2, 1]]
        s.P.append(P); s.C.append(cor); s.F.append(np.full(len(P), flg | (0 if liso else F_PLANO))); s.G += [liso if liso else "p%d" % (s.n + i) for i in range(len(P))]; s.n += len(P)

    def grade(s, G, cor, flg=0, liso=None, fora=None, fecha=False):
        """G: (linhas, colunas, 3) pontos; cor: (linhas, colunas, 3) ou uma so. fora: ponto de dentro por linha"""
        G = np.asarray(G, float); n, m = G.shape[:2]; cor = np.broadcast_to(np.asarray(cor, float), G.shape); T, K, D = [], [], []; fo = None if fora is None else np.broadcast_to(np.asarray(fora, float), (n, 3))
        for i in range(n - 1):
            for j in range(m if fecha else m - 1):
                q = (j + 1) % m; a, b, c, d = (i, j), (i, q), (i + 1, q), (i + 1, j)
                # a diagonal mais curta
                t = ((a, b, c), (a, c, d)) if np.linalg.norm(G[a] - G[c]) <= np.linalg.norm(G[b] - G[d]) + 1e-9 else ((a, b, d), (b, c, d))
                for x in t:
                    T.append([G[v] for v in x]); K.append([cor[v] for v in x]); D.append(None if fo is None else (fo[i] + fo[i + 1]) / 2)
        s.tri(T, K, flg, liso, None if fora is None else np.array(D))

    def leque(s, c, B, cor, cb=None, flg=0, liso=None, fora=None):
        """tampa: centro c e beirada B"""
        B = np.asarray(B, float); n = len(B); cb = cor if cb is None else cb; cb = np.broadcast_to(np.asarray(cb, float), (n, 3)); s.tri([[c, B[i], B[(i + 1) % n]] for i in range(n)], [[cor, cb[i], cb[(i + 1) % n]] for i in range(n)], flg, liso, fora)

    def malha(s, osso, R=np.eye(3), t=(0, 0, 0)):
        P, K, F = np.concatenate(s.P), np.concatenate(s.C), np.concatenate(s.F); nf = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); _, g = np.unique(np.array(s.G), return_inverse=True)
        # normal lisa: media das faces do grupo que usam o ponto (pela area)
        ch = np.c_[np.repeat(g, 3), np.round(P.reshape(-1, 3), 5)]; _, iv = np.unique(ch, axis=0, return_inverse=True); iv = iv.ravel(); N = np.zeros((iv.max() + 1, 3)); np.add.at(N, iv, np.repeat(nf, 3, axis=0)); N = N[iv]; N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        # pontos iguais (lugar, cor e normal) viram um so
        pl = np.repeat((F & F_PLANO) > 0, 3); N[pl] = 0; dados = np.c_[np.round(P.reshape(-1, 3), 5), np.round(K.reshape(-1, 3)), np.round(N, 2)]; _, um, iv = np.unique(dados, axis=0, return_index=True, return_inverse=True)
        n = len(um); return Malha(P.reshape(-1, 3)[um] @ np.asarray(R).T + np.asarray(t), N[um] @ np.asarray(R).T, np.full((n, 2), osso), np.tile([1.0, 0.0], (n, 1)), K.reshape(-1, 3)[um], np.zeros((n, 2)), np.zeros(n, int), iv.ravel().reshape(-1, 3), F)


def ruido(sem):
    r = np.random.default_rng(sem); return lambda f: 1 + f * (2 * r.random() - 1)


def anel(r, y, n, fase=0.0):
    a = fase + np.arange(n) * 2 * np.pi / n; return np.stack([r * np.sin(a), np.full(n, y), r * np.cos(a)], -1)


# ------------------------------------------------------------------ escudos
ABOB = lambda r: 0.121 - 1.05 * r ** 2                          # altura da frente do escudo a esta distancia do centro (o fundo fica em 0.022)
RB = 0.256                                                     # onde a madeira entra debaixo do aro


def aro(p, cor, claro, escuro, n=20):
    r = [0.2475, 0.259, 0.298, 0.305, 0.262]; y = [0.0545, 0.0705, 0.0420, 0.0060, 0.002]; K = [escuro, claro, cor, escuro * 1.05, escuro]
    G = np.array([anel(a, b, n) for a, b in zip(r, y)]); q = anel(0.276, 0.024, n)                         # centro do perfil
    T, D, L = [], [], []
    for i in range(len(r) - 1):
        for j in range(n):
            k = (j + 1) % n; c = (q[j] + q[k]) / 2; T += [(G[i, j], G[i, k], G[i + 1, k]), (G[i, j], G[i + 1, k], G[i + 1, j])]; D += [c, c]; L += [(K[i], K[i], K[i + 1]), (K[i], K[i + 1], K[i + 1])]
    p.tri(T, L, F_METAL, "aro", np.array(D))


def cravo(p, c, n, r, h, cor):
    """cabeca de prego: piramide baixa de quatro lados"""
    n = n / np.linalg.norm(n); u = np.cross(n, X if abs(n[0]) < 0.8 else Z); u /= np.linalg.norm(u); v = np.cross(n, u); B = [c + u * r, c + v * r, c - u * r, c - v * r]; p.leque(c + n * h, B, cor * 1.15, cor * 0.72, F_METAL, "cravo%.4f%.4f" % (c[0], c[2]), c - n * 0.01)


def umbo(p, cor, claro, escuro, n=10):
    """copo de ferro do meio, por fora da mao"""
    y0 = ABOB(0.06); r, h = [0.066, 0.056, 0.036, 0.014], [0.002, 0.024, 0.040, 0.046]; G = np.array([anel(a, y0 + b, n) for a, b in zip(r, h)]); K = np.array([escuro, cor, claro, claro])
    p.grade(G, np.repeat(K[:, None], n, 1), F_METAL, "umbo", (0, y0 - 0.02, 0), True); p.leque(Y * (y0 + 0.048), G[-1], claro, claro, F_METAL, "umbo", (0, y0, 0))


def argola(p, cor, escuro, r0=0.064, r1=0.100, n=16):
    r = [r0, r1 - 0.009, r1]; h = [0.010, 0.010, -0.002]; G = np.array([anel(a, ABOB(a) + b, n) for a, b in zip(r, h)]); m = (r0 + r1) / 2
    K = np.array([cor * 0.92, cor, escuro]); q = anel(m, ABOB(m) - 0.004, n); T, D, L = [], [], []
    for i in range(2):
        for j in range(n):
            k = (j + 1) % n; c = (q[j] + q[k]) / 2; T += [(G[i, j], G[i, k], G[i + 1, k]), (G[i, j], G[i + 1, k], G[i + 1, j])]; D += [c, c]; L += [(K[i], K[i], K[i + 1]), (K[i], K[i + 1], K[i + 1])]
    p.tri(T, L, F_METAL, "argola", np.array(D))


def ponta(p, a, r0, r1, larg, alto, cor):
    """ponta de ferro que sai da argola, em angulo a: losango com nervura no meio, acompanhando a curva do escudo"""
    d = np.array([np.sin(a), 0, np.cos(a)]); l = np.array([np.cos(a), 0, -np.sin(a)]); f = lambda r, x, h: d * r + l * x + Y * (ABOB(np.hypot(r, x)) + h); m = r0 + (r1 - r0) * 0.42
    A, B, T0 = f(r0, -larg, 0.001), f(r0, larg, 0.001), f(r1, 0, 0.0005); M0, M1 = f(r0, 0, alto), f(m, 0, alto * 0.9); E, D = f(m, -larg * 0.62, 0.001), f(m, larg * 0.62, 0.001); dentro = f((r0 + r1) / 2, 0, -0.02)
    p.tri([(A, M0, M1), (A, M1, E), (E, M1, T0), (M0, B, M1), (B, D, M1), (M1, D, T0)], [(cor * 0.8, cor * 1.1, cor * 1.1), (cor * 0.8, cor * 1.1, cor * 0.85), (cor * 0.85, cor * 1.1, cor)] + [(cor * 1.1, cor * 0.8, cor * 1.1), (cor * 0.8, cor * 0.85, cor * 1.1), (cor * 1.1, cor * 0.85, cor)], F_METAL, None, dentro)


def costas(p, tabuas, cores):
    """avesso do escudo: as mesmas tabuas, planas, a barra da mao e a correia do braco"""
    y = 0.022; R = 0.285
    for (a, b), c in zip(tabuas, cores):
        a, b = -R + 0.004 if a < -0.2 else a, R - 0.004 if b > 0.2 else b; za, zb = np.sqrt(max(R * R - a * a, 0)), np.sqrt(max(R * R - b * b, 0)); c = c * 0.62; e = c * 0.62
        P = [(a, y, -za), (a, y, za), (b, y, zb), (b, y, -zb)]; m0, m1 = [((a + b) / 2, y, -np.sqrt(R * R - ((a + b) / 2) ** 2)), ((a + b) / 2, y, np.sqrt(R * R - ((a + b) / 2) ** 2))]
        p.tri([(P[0], P[1], m1), (P[0], m1, m0), (m0, m1, P[2]), (m0, P[2], P[3])], [(e, e, c), (e, c, c), (c, c, e), (c, e, e)], 0, None, (0, 0.2, 0))
    # barra da mao, atravessada, e correia do antebraco
    for z0, larg, alto, c in ((0.0, 0.013, 0.036, COURO), (0.0, 0.0, 0.0, None)):
        if c is None:
            continue
        L = [(-0.150, y), (-0.100, y - alto * 0.55), (0.100, y - alto * 0.55), (0.150, y)]; K = [c * 0.7, c, c, c * 0.7]
        G = np.array([[(x, h, z0 - larg), (x, h - 0.010 * (abs(x) < 0.12), z0), (x, h, z0 + larg)] for x, h in L]); p.grade(G, np.repeat(np.array(K)[:, None], 3, 1), 0, None, [(x, 0.2, z0) for x, _ in L])
        G = np.array([[(x, h, z0 + larg), (x, h, z0 - larg)] for x, h in L[1:3]]); p.grade(G, c * 0.6, 0, None, [(x, -1.0, z0) for x, _ in L[1:3]])


def escudo_madeira(giro=False):
    """giro: tabuas de pe quando ele vai nas costas"""
    p = Peca(); rn = ruido(5); E = [-0.2555, -0.170, -0.085, 0.0, 0.084, 0.171, 0.2555]; tab = list(zip(E[:-1], E[1:]))
    for i, (a, b) in enumerate(tab):
        c = CARVALHO[i]; xs = np.array([a, a + 0.013, b - 0.013, b]); xs = np.clip(xs, -RB + 0.001, RB - 0.001); n = 5
        G, K = np.zeros((n, 4, 3)), np.zeros((n, 4, 3)); t = np.linspace(-1, 1, n); veio = [rn(0.10) for _ in range(n)]; veio2 = [rn(0.10) for _ in range(n)]
        for j, x in enumerate(xs):
            z = t * np.sqrt(RB ** 2 - x ** 2); G[:, j] = np.c_[np.full(n, x), ABOB(np.hypot(x, z)), z]; K[:, j] = c * np.array(veio if j < 2 else veio2)[:, None] * (0.50 if j in (0, 3) else 1.0) * (0.80 + 0.20 * np.clip((RB - np.hypot(x, z)) / 0.05, 0, 1))[:, None]
        p.grade(G, K, 0, "madeira", (0, -1.0, 0))
    aro(p, FERRO_E * 1.12, FERRO * 0.95, FERRO_E * 0.7)
    for k in range(4):
        ponta(p, k * np.pi / 2, 0.092, 0.172, 0.027, 0.012, FERRO_E * 1.15)
    argola(p, LATAO, LATAO_E); umbo(p, FERRO, FERRO_C, FERRO_E)
    for k in range(8):
        a = (k + 0.5) * np.pi / 4; r = 0.278; c = np.array([r * np.sin(a), 0.0588, r * np.cos(a)]); cravo(p, c, np.array([0.55 * np.sin(a), 0.83, 0.55 * np.cos(a)]), 0.0095, 0.007, LATAO)
    costas(p, tab, CARVALHO); return p


def escudo_ferro():
    """chapa de aco com reforcos em cruz, cravos e a estrela de Pedrafria em volta do umbo"""
    p = Peca(); n = 18; r = [0.080, 0.180, RB]; G = np.array([anel(a, ABOB(a), n) for a in r]); K = np.array([ACO * 0.80, ACO * 0.86, ACO * 0.55])
    p.grade(G, np.repeat(K[:, None], n, 1), F_METAL, "chapa", (0, -0.6, 0), True)
    for k in range(4):                                          # reforcos
        a = k * np.pi / 2; d, l = np.array([np.sin(a), 0, np.cos(a)]), np.array([np.cos(a), 0, -np.sin(a)]); R = np.array([0.090, 0.176, 0.257]); w = 0.021
        G = np.array([[d * q + l * x + Y * (ABOB(np.hypot(q, x)) + h) for x, h in ((-w, -0.001), (-w * 0.72, 0.0065), (w * 0.72, 0.0065), (w, -0.001))] for q in R]); K = np.tile(np.array([FERRO_E, FERRO * 1.02, FERRO * 1.02, FERRO_E]), (3, 1, 1))
        p.grade(G, K, F_METAL, "banda%d" % k, [d * q + Y * (ABOB(q) - 0.05) for q in R])
        for q in (0.196, 0.232):
            cravo(p, d * q + Y * (ABOB(q) + 0.0055), np.array([d[0] * 0.42, 0.9, d[2] * 0.42]), 0.0085, 0.006, LATAO)
    for k in range(8):                                          # estrela de oito pontas
        ponta(p, k * np.pi / 4, 0.092, 0.186 if k % 2 == 0 else 0.150, 0.026 if k % 2 == 0 else 0.021, 0.019 if k % 2 == 0 else 0.013, LATAO * 0.96)
    aro(p, FERRO, FERRO_C, FERRO_E)
    argola(p, LATAO, LATAO_E); umbo(p, FERRO_C, ACO_C, FERRO)
    for k in range(8):
        a = (k + 0.5) * np.pi / 4; q = 0.278; cravo(p, np.array([q * np.sin(a), 0.0588, q * np.cos(a)]), np.array([0.55 * np.sin(a), 0.83, 0.55 * np.cos(a)]), 0.0095, 0.007, ACO)
    costas(p, [(-0.2555, -0.085), (-0.085, 0.085), (0.085, 0.2555)], [C(120, 122, 130)] * 3); return p


# ------------------------------------------------------------------ armas de mao (empunhadura: x = y = 0)
def lamina(p, z, larg, esp, sulco, claro, meio, fundo, ate):
    """fio, face e sulco no meio dos dois lados. z: secoes (a ultima e a ponta); sulco: meia largura do sulco, que acaba na secao ate"""
    n = len(z); T, K, D = [], [], []
    for sg in (1, -1):
        for i in range(n - 1):
            fim = i == n - 2; lin = []
            for q in (i, i + 1):
                w, e = larg[q], esp[q]; f = sulco if q <= ate else 0.0; h = 0.42 if q < ate else 1.0
                lin.append([(-w, 0), (-w * 0.60, e * 0.86), (-min(f, w * 0.5), e), (0, e * h), (min(f, w * 0.5), e), (w * 0.60, e * 0.86), (w, 0)])
            cores = [claro, meio, fundo, fundo * 1.12, meio * 0.94, claro * 0.92]
            for j in range(6):
                a, b = lin[0][j], lin[0][j + 1]; d, c = lin[1][j], lin[1][j + 1]; P = [np.array([v[0], v[1] * sg, z[q]]) for v, q in ((a, i), (b, i), (c, i + 1), (d, i + 1))]; k = cores[j] if i < ate or j not in (2, 3) else meio * (1.0 if j == 2 else 0.95)
                if fim:                                         # ponta
                    T.append((P[0], P[1], np.array([0, 0, z[-1]]))); K.append([k] * 3); D.append((0, -0.03 * sg, (z[i] + z[i + 1]) / 2))
                else:
                    T += [(P[0], P[1], P[2]), (P[0], P[2], P[3])]; K += [[k] * 3] * 2; D += [(0, -0.03 * sg, (z[i] + z[i + 1]) / 2)] * 2
    p.tri(T, K, F_METAL, None, np.array(D))


def torno(p, z, rx, ry, cor, lados=6, liso=None, flg=0, fase=0.0, tampa=(True, True)):
    """peca de torno ao longo de z: raios por secao; cor por secao"""
    a = fase + np.arange(lados) * 2 * np.pi / lados; G = np.array([np.stack([u * np.cos(a), v * np.sin(a), np.full(lados, h)], -1) for h, u, v in zip(z, rx, ry)]); K = np.repeat(np.array([np.asarray(c, float) for c in cor])[:, None], lados, 1)
    p.grade(G, K, flg, liso, [(0, 0, h) for h in z], True)
    for q, i, d in ((tampa[0], 0, 0.02), (tampa[1], -1, -0.02)):
        if q:                                                   # True: tampa reta; numero: arredondada, desta altura, lisa com os lados
            h = 0.0 if q is True else q; p.leque(np.array([0, 0, z[i] - np.sign(d) * h]), G[i], K[i][0], None, flg, liso if h else None, (0, 0, z[i] + d))


def punho(p, z0, z1, rx, ry, c1, c2, voltas=8):
    """cabo com couro enrolado: a cada volta o tom muda, e engrossa no meio"""
    t = np.linspace(0, 1, voltas + 1); b = 1 + 0.16 * np.sin(np.pi * t) + 0.05 * (np.arange(voltas + 1) % 2); z = z0 + (z1 - z0) * t; torno(p, z, rx * b, ry * b, [c1 if i % 2 else c2 for i in range(voltas + 1)], 6, "cabo", 0, np.pi / 6, (False, False))


def guarda(p, xs, zs, hz, ey, cor, claro):
    """cruzeta ao longo de x: em cada secao, z do meio, meia altura (z) e meia espessura (y)"""
    n = 6; a = np.pi / 6 + np.arange(n) * 2 * np.pi / n; G = np.array([np.stack([np.full(n, x), e * np.cos(a), z + h * np.sin(a)], -1) for x, z, h, e in zip(xs, zs, hz, ey)]); K = np.array([[cor * (1 + 0.16 * np.sin(q)) if 0 < i < len(xs) - 1 else claro for q in a] for i in range(len(xs))])
    p.grade(G, K, F_METAL, None, [(x, 0, z) for x, z in zip(xs, zs)], True)
    for i, d in ((0, 0.02), (-1, -0.02)):
        p.leque(np.array([xs[i], 0, zs[i]]), G[i], claro, claro * 0.9, F_METAL, None, (xs[i] + d, 0, zs[i]))


def espada_ferro(so_punho=False):
    p = Peca(); z = [0.004, 0.30, 0.545, 0.72, 0.785, 0.839]; w = [0.0425, 0.0375, 0.0325, 0.0285, 0.0225, 0.0]; e = [0.0075, 0.0068, 0.0060, 0.0052, 0.0042, 0.0]
    if so_punho:
        z, w, e = [0.004, 0.060, 0.075], [0.034, 0.030, 0.0], [0.0055, 0.0050, 0.0]
    lamina(p, z, w, e, 0.0085, C(196, 200, 210), C(150, 153, 163), C(98, 101, 110), 0 if so_punho else 2)
    q = [-0.1335, -0.120, -0.058, 0.0, 0.058, 0.120, 0.1335]; guarda(p, q, [0.020, 0.016, 0.002, -0.002, 0.002, 0.016, 0.020], [0.0150, 0.0185, 0.0130, 0.0225, 0.0130, 0.0185, 0.0150], [0.0095, 0.0120, 0.0125, 0.0210, 0.0125, 0.0120, 0.0095], FERRO * 0.86, FERRO * 1.05)
    punho(p, -0.026, -0.222, 0.0175, 0.0135, COURO_E * 1.25, COURO, 7)
    torno(p, [-0.292, -0.283, -0.262, -0.236, -0.220], [0.016, 0.0275, 0.0320, 0.0265, 0.0190], [0.012, 0.0185, 0.0215, 0.0190, 0.0150], [FERRO, FERRO * 1.1, FERRO, FERRO * 0.85, FERRO_E], 6, "pomo", F_METAL, np.pi / 6, (0.0045, True)); return p


def espada_aco(so_punho=False):
    p = Peca(); z = [0.004, 0.34, 0.625, 0.83, 0.895, 0.947]; w = [0.0440, 0.0385, 0.0330, 0.0280, 0.0215, 0.0]; e = [0.0078, 0.0070, 0.0062, 0.0053, 0.0042, 0.0]
    if so_punho:
        z, w, e = [0.004, 0.066, 0.080], [0.034, 0.030, 0.0], [0.0055, 0.0050, 0.0]
    lamina(p, z, w, e, 0.0095, C(232, 236, 246), C(190, 194, 206), C(126, 130, 144), 0 if so_punho else 2)
    # cruzeta de latao com as pontas viradas para a lamina
    q = [-0.1500, -0.1380, -0.100, -0.045, 0.0, 0.045, 0.100, 0.1380, 0.1500]; zz = [0.052, 0.040, 0.012, 0.000, -0.002, 0.000, 0.012, 0.040, 0.052]
    guarda(p, q, zz, [0.0110, 0.0165, 0.0110, 0.0130, 0.0240, 0.0130, 0.0110, 0.0165, 0.0110], [0.0085, 0.0115, 0.0100, 0.0130, 0.0215, 0.0130, 0.0100, 0.0115, 0.0085], LATAO * 0.92, LATAO * 1.05)
    punho(p, -0.027, -0.246, 0.0175, 0.0135, C(70, 34, 26), C(104, 52, 38), 7)
    torno(p, [-0.319, -0.309, -0.286, -0.258, -0.243], [0.015, 0.0280, 0.0335, 0.0270, 0.0190], [0.012, 0.0195, 0.0225, 0.0195, 0.0150], [LATAO * 1.05, LATAO, LATAO, LATAO * 0.85, LATAO_E], 6, "pomo", F_METAL, np.pi / 6, (0.0045, True)); return p


def machado():
    """machado barbado: cabo de freixo levemente curvo, amarrado de couro, cabeca de ferro com o fio polido"""
    p = Peca(); z = np.array([-0.265, -0.235, -0.150, -0.020, 0.130, 0.290, 0.430, 0.603]); cx = np.array([0.000, 0.002, 0.012, 0.013, 0.006, 0.002, 0.000, 0.000]); rx = np.array([0.0165, 0.0200, 0.0165, 0.0170, 0.0165, 0.0165, 0.0170, 0.0165]); ry = rx * 0.80; n = 6; a = np.pi / 6 + np.arange(n) * np.pi / 3; rn = ruido(9)
    G = np.array([np.stack([c + u * np.cos(a), v * np.sin(a), np.full(n, h)], -1) for h, c, u, v in zip(z, cx, rx, ry)]); K = np.array([[C(134, 96, 58) * rn(0.09) * (0.9 + 0.1 * np.sin(q)) for q in a] for _ in z]); p.grade(G, K, 0, "cabo", [(c, 0, h) for c, h in zip(cx, z)], True)
    p.leque(np.array([cx[0], 0, z[0]]), G[0], C(120, 84, 50), None, 0, None, (0, 0, z[0] + 0.02)); p.leque(np.array([0, 0, z[-1]]), G[-1], C(150, 112, 70), None, 0, None, (0, 0, z[-1] - 0.02))
    zz = np.linspace(-0.165, 0.030, 8); c = np.interp(zz, z, cx); r = 0.0195 + 0.0012 * (np.arange(8) % 2); G = np.array([np.stack([q + u * np.cos(a), u * 0.80 * np.sin(a), np.full(n, h)], -1) for h, q, u in zip(zz, c, r)]); K = np.repeat(np.array([COURO if i % 2 else COURO_E * 1.2 for i in range(8)])[:, None], n, 1); p.grade(G, K, 0, "couro", [(q, 0, h) for q, h in zip(c, zz)], True)
    # olho da cabeca: luva em volta do cabo e martelo atras
    b = [(-0.030, 0.0215), (-0.004, 0.0245), (0.028, 0.0225), (0.062, 0.0165)]
    for sg in (1, -1):
        G = np.array([[(x, y * sg, 0.478 + 0.004 * (i in (0, 3))), (x, y * sg * 1.04, 0.520), (x, y * sg, 0.562 - 0.004 * (i in (0, 3)))] for i, (x, y) in enumerate(b)]); p.grade(G, np.array([[FERRO * 0.80, FERRO * 1.02, FERRO * 0.80]] * 4), F_METAL, "olho%d" % sg, (0.016, 0, 0.52))
    for i, zc in ((0, 0.478), (2, 0.562)):                      # tampas de baixo e de cima do olho
        P = [np.array([x, y, zc + (0.004 if q in (0, 3) else 0) * (1 if i == 0 else -1)]) for q, (x, y) in enumerate(b)]; Q = [v * [1, -1, 1] for v in P]; p.grade(np.array([P, Q]).transpose(1, 0, 2), FERRO * 0.78, F_METAL, None, (0.016, 0, 0.52))
    x, y = b[-1]; p.tri([((x, y, 0.482), (x, -y, 0.482), (x, -y, 0.558)), ((x, y, 0.482), (x, -y, 0.558), (x, y, 0.558))], FERRO * 1.1, F_METAL, None, (0, 0, 0.52))
    # lamina barbada: do olho ate o fio, mais fina para fora; o fio polido ocupa os ultimos 2 cm
    col = [(-0.030, 0.0215, 0.482, 0.558), (-0.074, 0.0120, 0.486, 0.563), (-0.120, 0.0080, 0.440, 0.590), (-0.166, 0.0052, 0.392, 0.608), (-0.192, 0.0, 0.378, 0.616)]
    for sg in (1, -1):
        G = np.array([[(x - 0.010 * (1 - (2 * u - 1) ** 2) * (i == 4) - 0.006 * (1 - (2 * u - 1) ** 2) * (i == 3), y * sg, a_ + (b_ - a_) * u) for u in (0.0, 0.34, 0.67, 1.0)] for i, (x, y, a_, b_) in enumerate(col)])
        K = np.array([[c * q for q in (0.86, 1.0, 1.04, 0.92)] for c in (FERRO * 0.95, FERRO, FERRO * 1.06, FERRO * 1.12, C(226, 230, 240))]); p.grade(G[:4], K[:4], F_METAL, "face%d" % sg, (-0.11, 0, 0.5)); p.grade(G[3:], np.array([K[4] * 0.96, K[4]]), F_METAL, None, (-0.17, -0.02 * sg, 0.5))
    for u in (2, 3):                                            # quina de baixo e de cima
        P = [np.array([x, y, (a_ if u == 2 else b_)]) for x, y, a_, b_ in col]; p.grade(np.array([P, [v * [1, -1, 1] for v in P]]).transpose(1, 0, 2), FERRO * 0.9, F_METAL, None, [(x, 0, 0.525) for x, _, _, _ in col])
    return p


def maca():
    """maca de seis abas: haste de ferro, cabo de couro, abas em ponta e um bico em cima"""
    p = Peca(); torno(p, [-0.005, 0.440, 0.470], [0.0128, 0.0118, 0.0180], [0.0128, 0.0118, 0.0180], [FERRO_E, FERRO, FERRO], 6, "haste", F_METAL, 0.0, (False, False))
    punho(p, 0.000, -0.215, 0.0185, 0.0165, COURO_E * 1.2, COURO, 8); torno(p, [0.0, 0.012, 0.024], [0.0215, 0.0265, 0.0150], [0.0215, 0.0265, 0.0150], [FERRO_E, FERRO, FERRO_E], 6, "anel", F_METAL, 0.0, (False, False))
    torno(p, [-0.240, -0.230, -0.212], [0.0170, 0.0270, 0.0195], [0.0170, 0.0270, 0.0195], [FERRO, FERRO * 1.05, FERRO_E], 6, "pomo", F_METAL, 0.0, (0.004, False))
    torno(p, [0.462, 0.484, 0.604, 0.626, 0.668], [0.0230, 0.0330, 0.0330, 0.0240, 0.0], [0.0230, 0.0330, 0.0330, 0.0240, 0.0], [FERRO_E, FERRO, FERRO, FERRO, FERRO_C], 6, "miolo", F_METAL, np.pi / 6, (False, False))
    for k in range(6):
        a = k * np.pi / 3; d, l = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0]); f = lambda r, z, x=0.0: d * r + l * x + Z * z
        e = 0.0085; A, B, Cc, D = f(0.062, 0.488), f(0.104, 0.528), f(0.108, 0.562), f(0.066, 0.606)
        for sg in (1, -1):
            j0, j1, m = f(0.026, 0.490, e * sg), f(0.026, 0.600, e * sg), f(0.062, 0.546, e * 0.8 * sg); dentro = f(0.06, 0.546, -0.03 * sg); c1, c2, c3 = FERRO * 0.85, FERRO * 1.12, FERRO_C * 1.15
            p.tri([(j0, A, m), (A, B, m), (B, Cc, m), (Cc, D, m), (D, j1, m), (j1, j0, m)], [(c1, c2, c2), (c2, c3, c2), (c3, c3, c2), (c3, c2, c2), (c2, c1, c2), (c1, c1, c2)], F_METAL, None, dentro)
        p.tri([(f(0.026, 0.600, e), D, f(0.026, 0.600, -e)), (f(0.026, 0.490, e), A, f(0.026, 0.490, -e))], FERRO, F_METAL, None, f(0.05, 0.545))
    return p


# ------------------------------------------------------------------ lugares (pose de bind): mao/antebraco do homem; cintura/costas; a mulher
MAO, BACIA, ANTEBRACO, COSTAS = 50, 1, 9, 64                  # 50: acompanha a mao direita (34), e a arma pode girar dentro dela (BO_ARMA em skin.h); 64: acompanha a coluna (4); o jogo encosta ele no corpo (BO_ESCUDO em skin.h)
T_GUARDADA = np.array([-0.7705, 1.4505, 0.0]); T_BRACO = np.array([0.5600, 1.5090, -0.0700])
T_MAO = dict(m=np.array([-0.8025, 1.4300, 0.0]), f=np.array([-0.7069, 1.3953, 0.0138]))      # meio do buraco da mao fechada (tools/build_maos.py)
R_BAINHA = np.array([[0.0, 0.9569, 0.2904], [0.7950, 0.1762, -0.5804], [-0.6066, 0.2309, -0.7607]]); T_BAINHA = np.array([-1.1551, 1.4598, -0.6759])
R_COSTAS = np.array([[0.0, 0.0, 1.0], [-0.9613, -0.2756, 0.0], [0.2756, -0.9613, 0.0]]); T_COSTAS = np.array([0.0700, 2.1828, 1.0515])
F_BRACO = np.array([-0.0711, -0.0374, 0.0142])          # quanto muda na mulher
F_BAINHA, F_COSTAS = np.array([-0.0570, -0.0173, -0.0027]), np.array([0.0, -0.0203, 0.0332])
VIRA = np.array([[0.0, 0, 1], [0, 1, 0], [-1, 0, 0]])           # escudo de tabuas em pe nas costas


# escudo nas costas: o lugar acima deixa espaco para o arco guardado entre ele e o corpo. Sem o arco ali ele encosta: sobe, gira em volta do
# centro (graus em x) e entra na direcao do corpo quanto cada roupa deixa (m; na ordem de outfit.h). Medido por mede_encosto()
ENCOSTA = dict(m=(0.0, -10.0, (0.100, 0.098, 0.089, 0.087, 0.100, 0.089)), f=(0.040, 4.0, (0.110, 0.109, 0.103, 0.082, 0.107, 0.061)))


def mede_encosto():
    """quanto o escudo pode entrar com cada roupa, sem tocar nela em nenhum quadro das animacoes com o arco na mao"""
    import build_combat as bc
    import clipc
    import rig
    src = "".join(open(os.path.join(RAIZ, "src", f)).read() for f in ("outfit_data.c", "outfit_data_f.c"))

    def arr(n):
        return np.array([float(x.strip().rstrip("f")) for x in re.search(r"\b%s\[\d*\] = \{([^;]*)\};" % n, src).group(1).split(",") if x.strip()])
    for sx in "mf":
        J = clipc.juntas(sx)[1]; PS = []; z, tab, _ = bc._legado(); ix = bc.vagas()
        for n in ("WD", "W0", "W1", "W2", "W3"):
            S = bc.pronto(n)[2]; q, p, _ = clipc.para_q(S[::max(1, len(S) // 14)], "m", False); PS.append(clipc.matrizes(q, p, J))
        for v in ("BOW_AIM", "BOW_LOAD", "BOW_SHOT", "SBACK", "SFWD"):
            a, n, _, _ = tab[sx][ix.index(v)]; S = bc.bb.to_mats(z[a].astype(float))[:n]; PS.append(S[::max(1, len(S) // 8)])
        S = np.concatenate(PS); inv = np.linalg.inv(S[:, 4]); u, phi, _ = ENCOSTA[sx]; R = R_COSTAS @ VIRA; N = R[:, 1]
        c = R_COSTAS @ T_BRACO + T_COSTAS + (F_COSTAS if sx == "f" else 0) + N * 0.022; cima = Y - N * N[1]; cima = cima / np.linalg.norm(cima)
        for o in ("hunter", "linen", "wool", "couro", "malha", "aco"):
            P, wb, ww = arr("of_%s_%s_pos" % (sx, o)).reshape(-1, 3), arr("of_%s_%s_wb" % (sx, o)).reshape(-1, 2).astype(int), arr("of_%s_%s_ww" % (sx, o)) / 255.0
            k = np.isin(wb[:, 0], (1, 2, 3, 4, 5, 7, 31, 55, 60)) & (P[:, 2] < 0.03) & (P[:, 1] > 0.75); H = np.c_[P[k], np.ones(k.sum())]; w = ww[k][None, :, None]
            X = np.einsum("fvij,vj->fvi", S[:, wb[k, 0]], H) * w + np.einsum("fvij,vj->fvi", S[:, wb[k, 1]], H) * (1 - w); X = np.einsum("fij,fvj->fvi", inv, X)[..., :3]
            L = ((X - c - cima * u) @ rig.rx(phi)) @ R; r = np.hypot(L[..., 0], L[..., 2]); g = -L[..., 1] - 0.020 * np.clip((r - 0.235) / 0.02, 0, 1)
            print(sx, "%-7s pode entrar %.1f cm" % (o, 100 * (g[r < 0.305].min() - 0.004)))


def pecas():
    """numero da parte (hero_x_eN) -> peca, osso, R, t"""
    o = {}
    for x in "mf":
        db, dq, dc = (0, 0, 0) if x == "m" else (F_BRACO, F_BAINHA, F_COSTAS)
        for n, na, f in ((3, 11, espada_ferro), (4, 12, espada_aco), (5, 13, machado), (6, 14, maca)):
            so = f in (espada_ferro, espada_aco); o["hero_%s_e%d" % (x, n)] = (f(), MAO, np.eye(3), T_MAO[x]); o["hero_%s_e%d" % (x, na)] = (f(True) if so else f(), BACIA, R_BAINHA, R_BAINHA @ T_GUARDADA + T_BAINHA + dq)
        for n, na, f in ((7, 17, escudo_madeira), (8, 18, escudo_ferro)):
            o["hero_%s_e%d" % (x, n)] = (f(), ANTEBRACO, np.eye(3), T_BRACO + db); o["hero_%s_e%d" % (x, na)] = (f(), COSTAS, R_COSTAS @ VIRA, R_COSTAS @ T_BRACO + T_COSTAS + dc)
    return o


def main():
    out, ini, tot = [], [], {}
    for n, (p, osso, R, t) in sorted(pecas().items(), key=lambda q: (q[0][:6], int(q[0][8:]))):
        m = p.malha(osso, R, t); ini.append("const SkinMesh %s = %s;" % (n, malha_c(out, n, m))); tot[n] = (len(m.P), len(m.T))
    open(os.path.join(RAIZ, "src/armas_data.c"), "w").write('/* Gerado por tools/build_armas.py - nao editar. Espadas, machado, maca e escudos do heroi e do guarda. */\n#include "skin.h"\n\n' + "\n".join(out) + "\n" + "\n".join(ini) + "\n")
    with open(os.path.join(RAIZ, "src/armas_data.c"), "a") as f:
        f.write("\n/* escudo encostado nas costas [homem, mulher]: giro (rad), centro do giro (y, z), subida (y, z), direcao de entrada (y, z) e\n"
                "   quanto entra com cada roupa (OUTFIT_*) */\nconst float escudo_perto[2][13] = {\n")
        for x in "mf":
            N = (R_COSTAS @ VIRA)[:, 1]; c = R_COSTAS @ T_BRACO + T_COSTAS + (F_COSTAS if x == "f" else 0) + N * 0.022; u, phi, d = ENCOSTA[x]
            cima = Y - N * N[1]; cima = cima / np.linalg.norm(cima) * u
            f.write("    { %s },\n" % ", ".join("%.5ff" % v for v in (np.radians(phi), c[1], c[2], cima[1], cima[2], -N[1], -N[2], *d)))
        f.write("};\n")
    fora = 0
    for f in sorted(glob.glob(os.path.join(RAIZ, "src/skin_data*.c"))):
        t = open(f).read(); t0 = len(t)
        for n in tot:
            t = re.sub(r"const SkinMesh %s = \{[^;]*\};\n" % n, "", t); t = re.sub(r"(?:static )?const (?:float|signed char|unsigned char|unsigned short) %s_\w+\[\d+\] = \{[^;]*\};\n" % n, "", t)
        if len(t) != t0:
            fora += t0 - len(t); open(f, "w").write(t)
    print("src/armas_data.c:", ", ".join("%s %d/%d" % (n[5:], v, t) for n, (v, t) in tot.items() if n[5] == "m"), "(vertices/triangulos);", fora // 1024, "KB de malhas antigas a menos em skin_data")


if __name__ == "__main__":
    mede_encosto() if sys.argv[1:] == ["mede"] else main()
