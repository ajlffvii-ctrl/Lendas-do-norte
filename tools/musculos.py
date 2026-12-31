"""Musculos do corpo sem roupa (tools/build_base.py): desenho e volume.

Desenho: o relevo dos musculos vem do mapa de normais do corpo de Quaternius (Universal Base Characters, CC0). Integrado, ele vira altura: vale
escuro, crista clara. O da mulher quase nao tem musculo, entao ela usa tambem o do homem, no mesmo lugar em relacao aos ossos.
Volume: cada musculo e um caroco preso a um osso (onde fica nele, para que lado, tamanho e altura); a pele e o pano por cima andam para fora.
O jogo mistura os dois com o ajuste MUSCULOS do criador (src/skin.c, src/game.c)."""
import cv2
import numpy as np
from scipy.spatial import cKDTree

import cabeca_pele as cp
import geo
import human
from pecas import nrmz, sst

_H = {}


def altura(fem):
    """altura do relevo em cada ponto da textura original (px, uns mm), sem as formas maiores que 4 cm, e o mapa de normais"""
    if fem not in _H:
        n = human.tex(human.TEX + ("T_Superhero_Female_Normal.png" if fem else "T_Superhero_Male_Normal.png")).astype(np.float32) / 127.5 - 1
        nz = np.maximum(n[..., 2], 0.35); gu, gv = np.clip(-n[..., 0] / nz, -2, 2), np.clip(n[..., 1] / nz, -2, 2); h, w = gu.shape
        U, V = np.meshgrid(np.fft.fftfreq(w) * 2 * np.pi, np.fft.fftfreq(h) * 2 * np.pi); q = U * U + V * V; q[0, 0] = 1
        F = (-1j * U * np.fft.fft2(gu) - 1j * V * np.fft.fft2(gv)) / q; F[0, 0] = 0; F *= 1 - np.exp(-q * 34.0 ** 2 / 2)
        _H[fem] = np.real(np.fft.ifft2(F)).astype(np.float32), cv2.GaussianBlur(n, (0, 0), 1.6)
    return _H[fem]


class Relevo:
    """relevo do corpo do homem, consultado por lugar (pose de ligacao)"""

    def __init__(s, B, BW, Bm=None, BWm=None):
        """B: corpo (gm.Posed) de quem vai ser pintado; Bm: o do homem, quando B e a mulher"""
        M = Bm or B; s.fem = Bm is not None; b = M.b; s.T, s.P, s.uv = b["T"], b["P"], b["UV"]; s.bvh = geo.BVH(s.P, s.T)
        e1, e2 = s.P[s.T[:, 1]] - s.P[s.T[:, 0]], s.P[s.T[:, 2]] - s.P[s.T[:, 0]]; d1, d2 = s.uv[s.T[:, 1]] - s.uv[s.T[:, 0]], s.uv[s.T[:, 2]] - s.uv[s.T[:, 0]]
        det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]; det = np.where(np.abs(det) < 1e-14, 1e-14, det)
        s.tu = nrmz((e1 * d2[:, 1:2] - e2 * d1[:, 1:2]) / det[:, None]); s.tv = nrmz((e2 * d1[:, 0:1] - e1 * d2[:, 0:1]) / det[:, None]); s.fn = nrmz(np.cross(e1, e2))
        if s.fem:
            s.kd, s.W = cKDTree(B.wP), BW; Jf, Jm = np.asarray(B.sk.J, float), np.asarray(M.sk.J, float); n = B.sk.names; s.Jf, s.Jm = Jf, Jm; s.esc = np.ones(len(n))
            filho = dict(pelvis="spine_01", spine_01="spine_02", spine_02="spine_03", spine_03="neck_01", neck_01="Head", clavicle_l="upperarm_l", upperarm_l="lowerarm_l", lowerarm_l="hand_l",
                         thigh_l="calf_l", calf_l="foot_l", foot_l="ball_l")
            for a, c in list(filho.items()):
                for x, y in ((a, c), (a.replace("_l", "_r") if a.endswith("_l") else a, c.replace("_l", "_r") if c.endswith("_l") else c)):
                    if x in n and y in n:
                        i, j = n.index(x), n.index(y); s.esc[i] = np.linalg.norm(Jm[j] - Jm[i]) / np.linalg.norm(Jf[j] - Jf[i])

    def no_homem(s, P):
        """o lugar correspondente no corpo do homem"""
        if not s.fem:
            return P
        d, i = s.kd.query(P, k=6); w = 1 / np.maximum(d, 1e-4) ** 2; w /= w.sum(1, keepdims=True); W = (s.W[i] * w[..., None]).sum(1); W /= W.sum(1, keepdims=True)
        return np.einsum("nb,nbk->nk", W, s.Jm[None] + (P[:, None] - s.Jf[None]) * s.esc[None, :, None])

    def ve(s, P):
        """(altura do relevo, quanto a luz de cima muda com ele) em cada ponto"""
        H, N = altura(False); Q = np.asarray(s.no_homem(P), float); tri, b, _ = s.bvh.closest(Q); uv = (s.uv[s.T[tri]] * b[:, :, None]).sum(1)
        n = cp.amostra(N, uv); h = cp.amostra(H[..., None], uv)[:, 0]; k = 1.9
        nd = nrmz(s.tu[tri] * n[:, 0:1] * k - s.tv[tri] * n[:, 1:2] * k + s.fn[tri] * np.maximum(n[:, 2:3], 0.3)); hemi = lambda v: 0.60 + 0.40 * (0.5 + 0.5 * v[:, 1]) + 0.05 * np.abs(v[:, 2])
        return h, hemi(nd) / hemi(s.fn[tri])


# ---------------------------------------------------------------- volume

# osso de, osso ate, onde (0..1), lado (x, y, z na pose de ligacao: bracos abertos, palma para baixo), meia largura ao longo (m), aperto em volta, altura (mm)
MUSCULOS = [
    ("upperarm_l", "lowerarm_l", 0.10, (0.1, 1.0, 0.15), 0.070, 1.2, 9.0),       # deltoide
    ("upperarm_l", "lowerarm_l", 0.60, (0, 0.10, 1.0), 0.066, 1.6, 9.0),         # biceps
    ("upperarm_l", "lowerarm_l", 0.46, (0, -0.25, -1.0), 0.078, 1.3, 8.5),       # triceps
    ("lowerarm_l", "hand_l", 0.20, (0, 0.80, 0.60), 0.058, 1.3, 5.5),            # antebraco, por cima
    ("lowerarm_l", "hand_l", 0.24, (0, -0.70, -0.40), 0.062, 1.3, 4.5),          # e por baixo
    ("thigh_l", "calf_l", 0.52, (0.75, 0, 0.70), 0.110, 1.3, 8.0),               # coxa, por fora
    ("thigh_l", "calf_l", 0.80, (-0.60, 0, 0.75), 0.050, 1.9, 7.0),              # gota por dentro do joelho
    ("thigh_l", "calf_l", 0.82, (0.75, 0, 0.60), 0.045, 1.9, 4.0),
    ("thigh_l", "calf_l", 0.55, (0.10, 0, -1.0), 0.105, 1.3, 6.5),               # atras da coxa
    ("calf_l", "foot_l", 0.24, (-0.62, 0, -0.80), 0.066, 1.4, 9.0),              # batata da perna, por dentro
    ("calf_l", "foot_l", 0.20, (0.62, 0, -0.75), 0.060, 1.4, 7.0),               # e por fora
]
# no tronco: centro, raios (m), lado para onde a pele tem de olhar e altura (mm); so no homem
TRONCO = [
    ((0.092, 1.372, 0.10), (0.070, 0.052, 0.10), (0, 0.1, 1.0), 9.0),            # peito
    ((0.165, 1.290, -0.02), (0.070, 0.085, 0.09), (1.0, 0, -0.45), 10.0),        # dorsal
    ((0.085, 1.500, -0.05), (0.060, 0.045, 0.06), (0, 1.0, -0.5), 7.0),          # trapezio
    ((0.080, 1.360, -0.12), (0.060, 0.060, 0.08), (0, 0, -1.0), 6.0),            # escapula
    ((0.150, 1.160, 0.04), (0.050, 0.070, 0.09), (0.9, 0, 0.5), -3.0),           # a cintura entra um pouco
]


def bojo(P, N, J, fem):
    """quanto cada ponto anda (m), com o ajuste no maximo. P: pose de ligacao; N: normal da pele"""
    s = np.where(P[:, 0] < 0, -1.0, 1.0); Q = P * np.c_[s, np.ones(len(P)), np.ones(len(P))]; M = N * np.c_[s, np.ones(len(P)), np.ones(len(P))]; h = np.zeros(len(P))
    for a, b, t, lado, comp, aperto, alto in MUSCULOS:
        A, C = np.asarray(J[a]), np.asarray(J[b]); e = nrmz((C - A)[None])[0]; c = A + (C - A) * t; r = Q - c; x = r @ e; R = r - x[:, None] * e; d = np.linalg.norm(R, axis=1)
        l = np.array(lado, float); l = l - e * (l @ e); l /= np.linalg.norm(l); cs = (R @ l) / np.maximum(d, 1e-6)
        alto *= (0.45 if a == "thigh_l" else 0.78) if fem else 1.0
        h += alto * np.exp(-(x / comp) ** 2) * np.clip(0.5 + 0.5 * cs, 0, 1) ** (2.2 * aperto) * (d < 0.13)
    if not fem:
        for c, raio, lado, alto in TRONCO:
            q = (((Q - c) / raio) ** 2).sum(1); l = nrmz(np.array(lado, float)[None])[0]; h += alto * np.exp(-q) * sst(0.0, 0.7, M @ l)
        h *= 1.18
    return N * h[:, None] * 0.001
