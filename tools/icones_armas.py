#!/usr/bin/env python3
"""Icones das espadas, do machado, da maca e dos escudos (assets/ui/icones/*.png), desenhados com as malhas do jogo (tools/build_armas.py).

Uso: python3 tools/icones_armas.py; python3 tools/build_ui.py"""
import os
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_armas as ba       # noqa: E402
import geo                     # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N, TAM = 1024, 128
norm = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
CHAVE, CHEIA = norm(np.array([-0.55, 0.75, 0.62])), norm(np.array([0.7, 0.1, 0.6])); MEIO = norm(CHAVE + np.array([0, 0, 1.0]))


def degrau(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def luz(cor, n, metal, ao):
    """cor 0..255 -> cor iluminada; o metal reflete um ceu claro em cima e um chao quente embaixo"""
    n = norm(n); d = np.clip(n @ CHAVE, 0, 1); f = np.clip(n @ CHEIA, 0, 1); cima = n[..., 1] * 0.5 + 0.5; a = cor / 255.0
    borda = np.clip(1 - n[..., 2], 0, 1) ** 3; brilho = np.clip(n @ MEIO, 0, 1)
    c = a * (0.30 + 0.20 * cima + 0.85 * d + 0.20 * f)[..., None] + 0.35 * (brilho ** 40)[..., None] + 0.10 * (borda * cima)[..., None]
    y = 2 * n[..., 2] * n[..., 1]; amb = (0.34 + 0.80 * degrau(0.0, 0.72, y) + 0.26 * degrau(0.0, -0.8, y) - 0.12 * np.exp(-(y / 0.16) ** 2)) * (0.75 + 0.5 * d)
    m = a * amb[..., None] * 1.25 + (0.85 * brilho ** 70)[..., None] * (0.4 + 0.6 * a) + 0.18 * borda[..., None]
    c = np.clip(np.where(metal[..., None], m, c) * ao[..., None], 0, None); return np.clip(c / (1 + 0.18 * c) * 1.12, 0, 1) ** 0.92 * 255


def icone(nome, peca, R, folga=0.95, cor=1.0):
    """R: giro da peca para o quadro (x direita, y cima, z para quem olha)"""
    m = peca.malha(0); P = m.P @ np.asarray(R).T; T = m.T; c = (P.max(0) + P.min(0)) / 2; e = folga * N / (P.max(0) - P.min(0))[:2].max(); q = (P - c) * e
    V = np.c_[N / 2 + q[:, 0], N / 2 - q[:, 1], q[:, 2]]; f, b1, b2, z = geo.raster(V, T, N, N, cull=-1); k = f >= 0; t = T[f[k]]; b = np.stack([1 - b1[k] - b2[k], b1[k], b2[k]], 1)[..., None]
    plano = (m.F[f[k]] & 1) > 0; fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); n = np.where(plano[:, None], norm(fn)[f[k]], norm((m.N[t] * b).sum(1) @ np.asarray(R).T))
    A, NN, M = np.zeros((N, N, 3)), np.zeros((N, N, 3)), np.zeros((N, N), bool); A[k] = np.clip((m.C[t] * b).sum(1) * cor, 0, 300); NN[k] = n; M[k] = (m.F[f[k]] & 32) > 0
    zz = np.where(k, z, z[k].min()) / N; ao = np.ones((N, N))
    for r in (9, 23, 51):
        ao -= np.clip((gaussian_filter(zz, r) - zz) * 6.0, 0, 0.28)
    rgb = luz(A, NN, M, np.clip(ao, 0.35, 1)); al = k.astype(float); s = N // TAM; red = lambda x: x.reshape(TAM, s, TAM, s, -1).mean((1, 3))
    a = red(al)[..., 0]; c = red(rgb * al[..., None]) / np.maximum(a, 1e-4)[..., None]; h = np.clip(gaussian_filter(a, TAM / 256 * 2.75) * 3.2, 0, 1) * 0.88          # contorno escuro
    fora = a + h * (1 - a); c = (c * a[..., None] + np.array([14, 11, 9.0]) * (h * (1 - a))[..., None]) / np.maximum(fora, 1e-4)[..., None]
    Image.fromarray(np.dstack([np.clip(c, 0, 255), np.clip(fora, 0, 1) * 255]).round().astype(np.uint8), "RGBA").save(os.path.join(RAIZ, "assets/ui/icones/%s.png" % nome))


def giro(ax, g):
    a = np.radians(g); c, s = np.cos(a), np.sin(a); return np.array({"x": [[1, 0, 0], [0, c, -s], [0, s, c]], "y": [[c, 0, s], [0, 1, 0], [-s, 0, c]], "z": [[c, -s, 0], [s, c, 0], [0, 0, 1]]}[ax])


def main():
    deita = np.array([[1.0, 0, 0], [0, 0, 1], [0, -1, 0]])         # lamina (+z) para cima, face (y) para quem olha
    arma = giro("z", -45) @ giro("y", -30) @ deita
    icone("esp_ferro", ba.espada_ferro(), arma, 0.96, 1.18); icone("esp_aco", ba.espada_aco(), arma, 0.96, 1.12); icone("maca", ba.maca(), giro("z", -45) @ giro("y", 14) @ deita, 0.96, 1.1)
    icone("machado", ba.machado(), giro("z", -45) @ giro("y", -20) @ deita @ np.diag([-1.0, -1.0, 1.0]), 0.96, 1.12)
    frente = giro("y", -24) @ giro("x", -20) @ np.array([[1.0, 0, 0], [0, 0, -1], [0, 1, 0]])          # frente do escudo (+y) para quem olha, tabuas de pe
    icone("esc_madeira", ba.escudo_madeira(), frente, 0.94, 1.1); icone("esc_ferro", ba.escudo_ferro(), frente, 0.94)


if __name__ == "__main__":
    main()
