#!/usr/bin/env python3
"""Marcas do rosto (editor de personagem): cicatrizes, pinturas de guerra, rugas, sardas e maquiagem -> src/marcas_data.c.
Tudo cabe numa folha so de 256x256 com alfa, que serve ao homem e a mulher: cada desenho e feito no rosto desenrolado (s = volta em torno
da cabeca, em mm; y = altura a partir da boca, com o olho em 73,4) e o jogo (marcas em src/skin.c) recorta os triangulos da pele debaixo dele.
Uso: python3 tools/build_marcas.py [folha.png]"""
import os
import sys

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_cabecas as bc     # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SS = 6


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Tela:
    """um desenho: regiao (s0, s1, y0, y1) em mm e tamanho na folha; alfa e cor (1 = neutro) com SS vezes a resolucao"""

    def __init__(s, reg, w, h, seed):
        s.reg, s.w, s.h = reg, w, h; s.rng = np.random.default_rng(seed)
        s.S = (reg[0] + (np.arange(w * SS) + 0.5) / (w * SS) * (reg[1] - reg[0]))[None, :].repeat(h * SS, 0)
        s.Y = (reg[3] - (np.arange(h * SS) + 0.5) / (h * SS) * (reg[3] - reg[2]))[:, None].repeat(w * SS, 1)
        s.a = np.zeros_like(s.S); s.c = np.ones(s.S.shape + (3,))

    def ruido(s, esc, n=1):
        """ruido suave (-1..1) com manchas de esc mm; n: oitavas"""
        o = 0; k = 0.0
        for i in range(n):
            e = esc / 2 ** i; gx, gy = int((s.reg[1] - s.reg[0]) / e) + 4, int((s.reg[3] - s.reg[2]) / e) + 4
            g = s.rng.uniform(-1, 1, (gy, gx)).astype(np.float32); X = ((s.S - s.reg[0]) / e + 1).astype(np.float32); Y = ((s.Y - s.reg[2]) / e + 1).astype(np.float32)
            o = o + cv2.remap(g, X, Y, cv2.INTER_CUBIC) / 2 ** i; k += 1 / 2 ** i
        return o / k * 1.4

    def linha(s, pts, n=60):
        """distancia (mm) ate uma curva suave pelos pontos, e a fracao (0..1) do comprimento onde fica o ponto mais perto; lado (+-1)"""
        P = np.array(pts, float); t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; t /= t[-1]; u = np.linspace(0, 1, n)
        if len(P) > 2:                                                        # Catmull-Rom
            Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]]); C = []
            for x in u:
                i = min(int(np.searchsorted(t, x, "right")) - 1, len(P) - 2); f = (x - t[i]) / (t[i + 1] - t[i]); a, b, c, d = Q[i:i + 4]
                C.append(0.5 * ((2 * b) + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3))
            P = np.array(C)
        else:
            P = P[0] + (P[1] - P[0]) * u[:, None]
        D = np.full(s.S.shape, 1e9); U = np.zeros(s.S.shape); L = np.ones(s.S.shape)
        for i in range(len(P) - 1):
            a, d = P[i], P[i + 1] - P[i]; f = np.clip(((s.S - a[0]) * d[0] + (s.Y - a[1]) * d[1]) / (d @ d), 0, 1); dx, dy = s.S - a[0] - d[0] * f, s.Y - a[1] - d[1] * f
            q = np.hypot(dx, dy); m = q < D; D[m] = q[m]; U[m] = ((i + f) / (len(P) - 1))[m]; L[m] = np.where(d[0] * dy - d[1] * dx > 0, 1.0, -1.0)[m]
        return D, U, L

    def poe(s, a, cor=None):
        """soma uma camada: alfa a (0..1) e cor (3) ou mapa de cor"""
        a = np.clip(a, 0, 1); n = a + s.a * (1 - a)
        if cor is not None:
            c = np.broadcast_to(np.asarray(cor, float), s.c.shape); s.c = np.where(n[..., None] > 1e-6, (c * a[..., None] + s.c * (s.a * (1 - a))[..., None]) / np.maximum(n, 1e-6)[..., None], s.c)
        s.a = n

    def pronto(s):
        """alfa e cor na resolucao da folha (cor media pesada pelo alfa)"""
        r = lambda v: v.reshape(s.h, SS, s.w, SS, -1).mean((1, 3)); a = r(s.a[..., None])[..., 0]; c = r(s.c * s.a[..., None]) / np.maximum(a, 1e-5)[..., None]
        m = a < 1e-3; c[m] = c[~m].mean(0) if (~m).any() else 1
        a[0, :] = a[-1, :] = 0
        return a, c


# ---------------------------------------------------------------- cicatrizes: cor em fracao da pele
CLARO, FUNDO, VERMELHO = (1.14, 1.02, 1.00), (0.52, 0.34, 0.34), (0.90, 0.62, 0.60)


def corte(t, pts, larg, forca=1.0, pula=None, pontos=0):
    """corte cicatrizado: risco claro e liso no meio, beirada funda e avermelhada; afina nas pontas"""
    D, U, L = t.linha(pts); w = larg * 1.22 * (0.30 + 0.70 * np.sin(np.pi * np.clip(U, 0.02, 0.98)) ** 0.6) * (1 + 0.22 * t.ruido(5, 2)); D = np.abs(D + 0.35 * t.ruido(3.5, 2)); m = np.ones_like(D)
    if pula:                                                                  # falha no olho aberto
        m = 1 - ss(pula[0] - 2, pula[0], t.Y) * ss(pula[1] + 2, pula[1], t.Y)
    fim = ss(0.0, 0.05, U) * ss(1.0, 0.95, U)
    t.poe(np.exp(-(D / (w * 1.9)) ** 2) * 0.50 * forca * m * fim, VERMELHO)
    t.poe(np.exp(-((D - w * 0.62) / (w * 0.34)) ** 2) * 0.62 * forca * m * fim * np.where(L > 0, 1.0, 0.6), FUNDO)
    t.poe(ss(w * 0.66, w * 0.22, D) * 0.80 * forca * m * fim, CLARO)
    for k in range(pontos):                                                   # marcas dos pontos
        i = np.argmin(np.abs(U - (k + 0.8) / (pontos + 0.6)) + D * 0.5); y, x = np.unravel_index(i, U.shape); j = np.argmin(np.abs(U - (k + 1.1) / (pontos + 0.6)) + D * 0.5); y2, x2 = np.unravel_index(j, U.shape)
        p = np.array([t.S[y, x], t.Y[y, x]]); d = np.array([t.S[y2, x2], t.Y[y2, x2]]) - p; d /= max(np.linalg.norm(d), 1e-6); n = np.array([-d[1], d[0]]) + 1e-9; q = t.linha([p - n * larg * 2.4, p + n * larg * 2.4], 6)[0]
        t.poe(np.exp(-(q / 0.55) ** 2) * 0.42 * forca, FUNDO)


def cic_olho(t):
    corte(t, [(29, 108), (33, 92), (39, 76), (43, 58), (41, 40), (44, 27)], 2.0, pula=(66, 79))


def cic_bochecha(t):
    corte(t, [(66, 53), (56, 43), (44, 28), (30, 15)], 2.1, pontos=4)


def cic_nariz(t):
    corte(t, [(-25, 49), (-10, 53), (4, 54), (24, 60)], 1.7)


def cic_labio(t):
    corte(t, [(11, 21), (13, 9), (16, -3), (15, -16), (19, -31)], 1.8)


def cic_garras(t):
    for k, (dx, f) in enumerate(((0, 0.95), (13, 1.0), (27, 0.85))):
        corte(t, [(-60 + dx, 97 - 3 * k), (-54 + dx, 74 - 4 * k), (-45 + dx, 45 - 6 * k), (-41 + dx, 14 - 4 * k)], 1.9, f, pula=(65, 80) if k < 3 else None)


def cic_queimadura(t):
    c = np.hypot((t.S - 60) / 27, (t.Y - 14) / 38); b = t.ruido(15, 3) * 0.32 + c; m = ss(1.02, 0.78, b); g = t.ruido(5.5, 2); f = t.ruido(2.4, 2)
    cor = np.stack([1.02 + 0.10 * g + 0.05 * f, 0.68 + 0.16 * g + 0.07 * f, 0.66 + 0.15 * g + 0.07 * f], -1)
    t.poe(m * (0.74 + 0.12 * g), cor)
    t.poe(m * ss(0.15, 0.62, f * 0.6 + g * 0.6) * 0.62, (1.20, 0.98, 0.95)); t.poe(m * ss(-0.10, -0.60, g + 0.3 * f) * 0.52, (0.55, 0.36, 0.36))
    t.poe(np.exp(-((b - 0.90) / 0.055) ** 2) * 0.42, FUNDO)


# ---------------------------------------------------------------- pinturas: brancas; o jogo da a cor
def tinta(t, d, duro=1.1, falha=0.35, ang=0.0, seca=0.0):
    """d: distancia ate a beirada em mm (negativa dentro). Beirada irregular, riscos do dedo e falhas onde a tinta secou"""
    ca, sa = np.cos(np.radians(ang)), np.sin(np.radians(ang)); u = t.S * ca + t.Y * sa; v = -t.S * sa + t.Y * ca; b = d + 1.1 * t.ruido(7, 3) + 0.5 * t.ruido(2.2)
    g = np.random.default_rng(int(abs(ang) * 7) + 5).uniform(-1, 1, 400); r = np.interp((v * 0.9) % 390, np.arange(400), g) * 0.6 + np.interp((v * 2.1) % 390, np.arange(400), g[::-1]) * 0.4
    a = ss(duro, -duro, b) * (1 - falha * ss(0.10, 0.85, r + 0.55 * t.ruido(9, 2)))
    if seca:
        a *= 1 - seca * ss(-0.1, 0.7, t.ruido(4, 3) + 0.3 * r)
    val = 1.0 + 0.10 * r + 0.06 * t.ruido(3, 2); t.poe(a * 0.95, val[..., None] * np.ones(3))


def pin_faixa(t):
    b = np.abs(t.Y - (77 - 0.06 * t.S + 1.6 * np.sin(t.S * 0.07))) - (12.5 + 1.6 * ss(30, 60, t.S) - 7.0 * ss(62, 82, t.S)); tinta(t, np.maximum(b, t.S - 80), ang=2, falha=0.40)


def pin_listras(t):
    for k, (y, w) in enumerate(((43, 4.0), (29, 4.2), (15, 3.8))):
        D, U, _ = t.linha([(24 + 3 * k, y - 5), (46, y + 1), (72 - 3 * k, y + 9)]); tinta(t, D - w * (0.55 + 0.45 * np.sin(np.pi * np.clip(U * 0.8 + 0.18, 0, 1))), ang=16, falha=0.35)


def pin_metade(t):
    b = np.maximum(-(t.S + 1.5 + 1.8 * np.sin(t.Y * 0.09)), t.S - 82); b = np.maximum(b, t.Y - 121 + 5 * np.sin(t.S * 0.10)); tinta(t, np.maximum(b, -46 - t.Y + 0.004 * t.S ** 2), ang=80, falha=0.30)


def pin_queixo(t):
    for s0, s1, y0, y1, w in ((0, 0, -9, -45, 3.6), (11, 9, -13, -40, 1.8), (19, 16, -14, -35, 1.5)):
        D, U, _ = t.linha([(s0, y0), (s1, y1)]); tinta(t, D - w, falha=0.25, ang=88)


def pin_runa(t, qual):
    cx, cy = (t.reg[0] + t.reg[1]) / 2, (t.reg[2] + t.reg[3]) / 2
    L = {"algiz": [((0, -13), (0, 13)), ((0, 2), (-9, 13)), ((0, 2), (9, 13))], "tiwaz": [((0, -13), (0, 13)), ((0, 13), (-9, 4)), ((0, 13), (9, 4))]}[qual]
    b = np.min([t.linha([(cx + a[0], cy + a[1]), (cx + c[0], cy + c[1])], 8)[0] for a, c in L], 0) - 1.55; tinta(t, b, duro=0.7, falha=0.22, ang=70)


def pin_lagrimas(t):
    for s, y0, y1, w in ((28, 60, 22, 2.2), (39, 59, 7, 2.6), (50, 61, 25, 2.2)):
        D, U, _ = t.linha([(s, y0), (s + 0.6, (y0 + y1) / 2), (s, y1)]); tinta(t, D - w * (1.05 - 0.75 * U), falha=0.28, ang=88)


def pin_lobo(t):
    o = np.hypot((t.S - 40) / 25, (t.Y - 73) / 15) - 1; b = o * 15; D, U, _ = t.linha([(56, 80), (68, 88), (78, 97)]); b = np.minimum(b, D - 7.5 * (1 - U)); D, U, _ = t.linha([(20, 68), (10, 60), (5, 47)]); b = np.minimum(b, D - 6.0 * (1 - 0.8 * U))
    tinta(t, b, falha=0.30, ang=25)


def pin_mao(t):
    b = np.hypot((t.S - 6) / 30, (t.Y - 2) / 26) * 26 - 26                                      # palma na boca, dedos para cima
    for p, q, w in (((-16, 16), (-34, 66), 8.0), ((-3, 22), (-8, 92), 8.4), ((13, 22), (18, 96), 8.4), ((28, 14), (42, 80), 7.6), ((30, -8), (64, 16), 8.2)):
        D, U, _ = t.linha([p, q], 12); b = np.minimum(b, D - w * (1 - 0.10 * U + 0.10 * np.sin(U * 9)))
    tinta(t, b, falha=0.50, ang=75, seca=0.55)


# ---------------------------------------------------------------- idade, sardas, maquiagem
def ruga(t, pts, w, forca, claro=0.45):
    D, U, L = t.linha(pts); f = np.sin(np.pi * np.clip(U * 0.94 + 0.03, 0, 1)) ** 0.7; D = np.abs(D + 0.3 * t.ruido(6, 2)); lado = D * L
    w = w * 1.25; forca = forca * 0.60
    t.poe(np.exp(-(D / (w * 2.2)) ** 2) * forca * 0.55 * f, (0.66, 0.50, 0.46)); t.poe(np.exp(-(D / w) ** 2) * forca * f, (0.46, 0.30, 0.26)); t.poe(np.exp(-((lado - w * 2.0) / (w * 1.2)) ** 2) * forca * claro * f, (1.20, 1.12, 1.07))


def rugas(t):
    for y, a, w, f in ((97, 40, 1.0, 0.42), (105, 46, 1.1, 0.50), (113, 42, 1.0, 0.40)):          # testa
        ruga(t, [(-3, y - 1.4), (16, y + 1.2), (a, y - 2)], w, f)
    ruga(t, [(4.0, 74), (3.2, 82), (5.0, 90)], 0.9, 0.42)                                        # entre as sobrancelhas
    for p in ([(58, 75), (66, 79), (74, 84)], [(59, 71), (67, 71), (75, 72)], [(58, 67), (65, 62), (71, 57)]):      # pes de galinha
        ruga(t, p, 0.85, 0.46)
    ruga(t, [(24, 60), (36, 55), (50, 58)], 1.2, 0.46); ruga(t, [(27, 52), (38, 47), (50, 50)], 1.2, 0.28)        # bolsas dos olhos
    ruga(t, [(16, 27), (24, 16), (30, 2), (31, -10)], 1.7, 0.62, 0.55)                          # do nariz ao canto da boca
    ruga(t, [(27, -7), (30, -18), (28, -30)], 1.2, 0.36); ruga(t, [(47, 34), (52, 18), (50, 2)], 1.6, 0.26)       # queixo e bochecha
    ruga(t, [(-2, -17), (8, -18), (17, -21)], 1.1, 0.30)
    for s in (4, 9, 14):
        ruga(t, [(s, 16), (s * 1.12, 8.5)], 0.6, 0.26)                                          # em cima do labio


def sardas(t):
    n = 85; k = 0
    while k < n:
        s, y = t.rng.uniform(1, 64), t.rng.uniform(16, 70); p = np.exp(-((s - 34) / 20) ** 2 - ((y - 42) / 13) ** 2) + 0.75 * np.exp(-(s / 11) ** 2 - ((y - 46) / 11) ** 2)
        if t.rng.uniform() > p or (np.hypot((s - 38) / 17, (y - 73) / 9) < 1):
            continue
        r = t.rng.uniform(0.55, 1.25); d = np.hypot(t.S - s, (t.Y - y) * t.rng.uniform(0.85, 1.15)); t.poe(ss(r * 1.25, r * 0.45, d) * t.rng.uniform(0.22, 0.52), (0.70, 0.50, 0.40)); k += 1


def maq_olho(t):
    o = np.hypot((t.S - 39) / 21.5, (t.Y - 74) / 11.0) - 1; asa = t.linha([(54, 76), (61, 80), (67, 85)])[0]; a = ss(0.42, -0.10, o) * ss(62, 70, t.Y) * 0.80; b = ss(3.4, 0.4, asa) * 0.75; c = np.exp(-(o / 0.12) ** 2) * 0.55
    t.poe(np.maximum(np.maximum(a, b), c), np.array([0.20, 0.15, 0.17]))


def maq_boca(t):
    lx = 24.5; arco = 1 - np.clip(t.S / lx, 0, 1) ** 2.1; cima = np.where(t.Y > -1, (t.Y + 1) / (8.6 - 1.6 * np.exp(-(t.S / 3.0) ** 2)), (-1 - t.Y) / 12.0)
    t.poe(ss(1.02, 0.78, cima / np.maximum(arco, 0.03)) * (t.S < lx) * 0.68, np.array([0.80, 0.34, 0.40]))


# (nome, regiao em mm, largura e altura na folha, espelhado, desenho, tipo de cor: 0 pele, 1 tinta escolhida)
CIC = [("NO OLHO", [((20, 56, 21, 112), 32, 80, 0, cic_olho)]), ("NA BOCHECHA", [((22, 74, 8, 60), 44, 44, 0, cic_bochecha)]), ("NO NARIZ", [((-31, 31, 42, 67), 52, 21, 0, cic_nariz)]),
       ("NOS LÁBIOS", [((3, 29, -37, 26), 23, 54, 0, cic_labio)]), ("GARRAS", [((-72, -4, -4, 104), 54, 86, 0, cic_garras)]), ("QUEIMADURA", [((24, 96, -34, 62), 54, 72, 0, cic_queimadura)])]
PIN = [("FAIXA", [((0, 84, 58, 98), 70, 33, 1, pin_faixa)]), ("LISTRAS", [((16, 80, 2, 60), 54, 49, 1, pin_listras)]), ("MEIO ROSTO", [((-6, 88, -50, 128), 50, 96, 0, pin_metade)]),
       ("QUEIXO", [((0, 24, -50, -3), 20, 40, 1, pin_queixo)]), ("RUNAS", [((-13, 13, 92, 124), 26, 32, 0, lambda t: pin_runa(t, "algiz")), ((36, 62, 20, 52), 26, 32, 1, lambda t: pin_runa(t, "tiwaz"))]),
       ("LÁGRIMAS", [((22, 56, 2, 66), 28, 52, 1, pin_lagrimas)]), ("LOBO", [((0, 84, 40, 104), 62, 48, 1, pin_lobo)]), ("MÃO", [((-50, 78, -30, 110), 66, 72, 0, pin_mao)])]
IDA = ((0, 80, -44, 122), 60, 124, 1, rugas); SAR = ((0, 66, 14, 72), 56, 50, 1, sardas); OLH = ((10, 70, 58, 92), 50, 29, 1, maq_olho); BOC = ((0, 30, -16, 11), 32, 29, 1, maq_boca)
CORES = [("AZUL", (44, 84, 150)), ("VERMELHA", (150, 36, 30)), ("PRETA", (30, 28, 30)), ("BRANCA", (226, 221, 208)), ("VERDE", (62, 104, 54)), ("OCRE", (204, 142, 50)), ("ROXA", (100, 56, 116)), ("CINZA", (128, 126, 122))]


def arruma(tam):
    """encaixa os retangulos na folha (prateleiras, dos mais altos aos mais baixos), com 1 ponto de folga"""
    o = sorted(range(len(tam)), key=lambda i: (-tam[i][1], -tam[i][0])); pos = [None] * len(tam); prat = []; y = 0
    for i in o:
        w, h = tam[i][0] + 1, tam[i][1] + 1
        for p in prat:                                                        # colunas dentro da prateleira: empilha se couber
            for c in p["col"]:
                if w <= c[1] and c[2] + h <= p["y"] + p["h"]:
                    pos[i] = (c[0], c[2]); c[2] += h; break
            if pos[i] is None and p["x"] + w <= 257:
                pos[i] = (p["x"], p["y"]); p["col"].append([p["x"], w, p["y"] + h]); p["x"] += w
            if pos[i] is not None:
                break
        if pos[i] is None:
            prat.append(dict(y=y, h=h, x=w, col=[[0, w, y + h]])); pos[i] = (0, y); y += h
    assert y <= 257, y
    return pos


def main():
    pecas = [p for _, l in CIC for p in l] + [p for _, l in PIN for p in l] + [IDA, SAR, OLH, BOC]
    pos = arruma([(p[1], p[2]) for p in pecas]); A = np.zeros((256, 256)); C = np.ones((256, 256, 3)); T = []
    for k, (p, (x, y)) in enumerate(zip(pecas, pos)):
        t = Tela(p[0], p[1], p[2], 40 + k); p[4](t); a, c = t.pronto()
        if not p[3]:
            a[:, 0] = 0
        a[:, -1] = 0
        A[y:y + p[2], x:x + p[1]] = a; C[y:y + p[2], x:x + p[1]] = c; T.append((x, y, p[1], p[2]) + tuple(p[0]) + (p[3],))
    rgba = np.dstack([np.clip(C * 128, 0, 255), np.clip(A * 128, 0, 128)])
    if len(sys.argv) > 1:
        from PIL import Image
        v = rgba[..., :3] * (rgba[..., 3:] / 128) + np.array([150, 104, 74]) * (1 - rgba[..., 3:] / 128); Image.fromarray(np.uint8(np.clip(v, 0, 255))).resize((1024, 1024), Image.BICUBIC).save(sys.argv[1])
    # paleta: agrupa por cor pesada pelo alfa; os transparentes ficam com a entrada 0
    idx, pal = paleta(rgba); mips = [paleta_de(reduz(rgba, k), pal) for k in (2, 4, 8)]
    ocup = np.zeros((32, 32), bool)
    for y in range(32):
        for x in range(32):
            ocup[y, x] = (A[y * 8:y * 8 + 8, x * 8:x * 8 + 8] > 0.02).any()
    escreve(idx, pal, mips, T, ocup)
    print("folha: %d%% ocupada" % (100 * ocup.mean()))


def reduz(r, k):
    n = 256 // k; a = r[..., 3:]; q = (r * np.where(np.arange(4) < 3, a, 1)).reshape(n, k, n, k, 4).mean((1, 3)); q[..., :3] /= np.maximum(q[..., 3:], 1e-3); return q


def peso(r):
    """espaco em que se mede a diferenca: cor vezes alfa, e o alfa"""
    a = r[..., 3:] / 128.0; return np.concatenate([r[..., :3] * a, r[..., 3:] * 0.9], -1)


def paleta(rgba):
    X = rgba.reshape(-1, 4); v = X[:, 3] > 1; Y = peso(X)[v].astype(np.float32); rng = np.random.default_rng(2); n = 255
    _, lab, _ = cv2.kmeans(Y, n, None, (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 40, 0.1), 1, cv2.KMEANS_PP_CENTERS); lab = lab.ravel(); a = X[v][:, 3]
    w = np.maximum(np.bincount(lab, a, n), 1e-6); pal = np.zeros((256, 4)); pal[0] = (128, 128, 128, 0)
    for j in range(3):
        pal[1:, j] = np.bincount(lab, a * X[v][:, j], n) / w
    pal[1:, 3] = np.bincount(lab, a, n) / np.maximum(np.bincount(lab, None, n), 1); pal = np.clip(np.round(pal), 0, 255).astype(int)
    return paleta_de(rgba, pal), pal


def paleta_de(r, pal):
    from scipy.spatial import cKDTree
    X = r.reshape(-1, 4); i = cKDTree(peso(pal.astype(float))).query(peso(X))[1]; i[X[:, 3] <= 1] = 0; return i.reshape(r.shape[:2]).astype(np.uint8)


def escreve(idx, pal, mips, T, ocup):
    import inspect  # noqa: F401
    out = []; gs = bc.bloco_gs(idx, pal, None, mips); v = pal[:, 0] | pal[:, 1] << 8 | pal[:, 2] << 16 | pal[:, 3] << 24
    out.append(bc.carr("marca_pal", "unsigned int", v, 8, "0x%08x")); out.append(bc.carr("marca_gs", "unsigned char", gs, 64, alinha=True).replace("static const unsigned char", "static unsigned char", 1))
    o1 = bc.CAB + 65536 + bc.CAB; o2 = o1 + 16384 + bc.CAB; o3 = o2 + 4096 + bc.CAB
    esc = 73.4
    cel = ["    { %d, %d, %d, %d, %.4ff, %.4ff, %.4ff, %.4ff, %d }" % (x, y, w, h, s0 / 1000, s1 / 1000, y0 / esc, y1 / esc, m) for x, y, w, h, s0, s1, y0, y1, m in T]
    nc = [len(l) for _, l in CIC]; np_ = [len(l) for _, l in PIN]; q = lambda v: "{ " + ", ".join('"%s"' % n for n in v) + " }"
    ini, k = [], 0
    for l in nc + np_:
        ini.append(k); k += l
    bits = np.packbits(ocup, axis=1, bitorder="little").reshape(32, 4).astype(np.uint32); bits = bits[:, 0] | bits[:, 1] << 8 | bits[:, 2] << 16 | bits[:, 3] << 24
    with open(os.path.join(RAIZ, "src/marcas_data.c"), "w") as g:
        g.write("/* Gerado por tools/build_marcas.py - nao editar. Cicatrizes, pinturas, rugas, sardas e maquiagem, desenhadas para o jogo */\n#include \"marcas.h\"\n\n" + "\n".join(out) + "\n\n")
        g.write("const TexImage marca_tex = { 256, 256, marca_gs + %d, marca_pal, { marca_gs + %d, marca_gs + %d, marca_gs + %d }, 560.0f, marca_gs };\n" % (bc.CAB, o1, o2, o3))
        g.write("const MarcaCel marca_cel[%d] = {\n%s\n};\n" % (len(T), ",\n".join(cel)))
        g.write("const unsigned int marca_ocup[32] = { %s };\n" % ", ".join("0x%08x" % b for b in bits))
        g.write("const unsigned char marca_ini[%d] = { %s }, marca_n[%d] = { %s };\n" % (len(ini), ", ".join(map(str, ini)), len(ini), ", ".join(map(str, nc + np_))))
        g.write("const char *const cicatriz_nome[N_CICATRIZ] = %s;\nconst char *const pintura_nome[N_PINTURA] = %s;\nconst char *const tinta_nome[N_TINTA] = %s;\n" % (q(["NENHUMA"] + [n for n, _ in CIC]), q(["NENHUMA"] + [n for n, _ in PIN]), q([n for n, _ in CORES])))
        g.write("const Col tinta_cor[N_TINTA] = { %s };\n" % ", ".join("{ %d, %d, %d }" % c for _, c in CORES))
    with open(os.path.join(RAIZ, "src/marcas.h"), "w") as g:
        g.write("""/* Marcas do rosto: cicatrizes, pinturas de guerra, rugas, sardas e maquiagem (gerado por tools/build_marcas.py - nao editar).
   Uma folha so para todos; cada desenho e um pedaco dela posto em cima da pele (marcas_monta, em skin.c) */
#ifndef MARCAS_H
#define MARCAS_H

#include "skin.h"
#include "tex.h"

#define N_CICATRIZ %d
#define N_PINTURA %d
#define N_TINTA %d
enum { MC_IDADE = %d, MC_SARDAS, MC_OLHOS, MC_BOCA };       /* pedacos depois dos das cicatrizes e das pinturas */

/* lugar na folha (pontos) e no rosto desenrolado: s = volta em torno da cabeca (m, + = lado esquerdo dela), t = altura (0 boca, 1 olhos).
   espelha: o mesmo desenho dos dois lados */
typedef struct { unsigned char x, y, w, h; float s0, s1, t0, t1; int espelha; } MarcaCel;

extern const TexImage marca_tex;
extern const MarcaCel marca_cel[%d];
extern const unsigned int marca_ocup[32];                    /* 1 bit para cada 8x8 pontos da folha: tem algo desenhado */
extern const unsigned char marca_ini[%d], marca_n[%d];       /* primeiro pedaco e quantos, das cicatrizes e depois das pinturas */
extern const char *const cicatriz_nome[N_CICATRIZ], *const pintura_nome[N_PINTURA], *const tinta_nome[N_TINTA];
extern const Col tinta_cor[N_TINTA];

#endif
""" % (len(CIC) + 1, len(PIN) + 1, len(CORES), sum(nc) + sum(np_), len(T), len(ini), len(ini)))


if __name__ == "__main__":
    main()
