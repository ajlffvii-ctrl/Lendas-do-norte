"""Musculos do corpo sem roupa (tools/build_base.py): desenho e volume.

Desenho: o relevo dos musculos vem do mapa de normais do corpo de Quaternius (Universal Base Characters, CC0), suavizado ate o tamanho de um ponto
da textura do jogo. Ele nao e pintado em linhas: a pele e iluminada com ele, com a luz vindo de cima, e os vales so escurecem um pouco. O da mulher
quase nao tem musculo, entao ela usa tambem o do homem, no mesmo lugar em relacao aos ossos.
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


def mapas(fem):
    """do mapa de normais original: as normais suavizadas (um ponto da textura do jogo tem ~7 mm, uns 10 px dela) e quanto cada ponto fica no fundo de um vale (0 a 1)"""
    if fem not in _H:
        n = human.tex(human.TEX + ("T_Superhero_Female_Normal.png" if fem else "T_Superhero_Male_Normal.png")).astype(np.float32) / 127.5 - 1
        nz = np.maximum(n[..., 2], 0.35); gu, gv = np.clip(-n[..., 0] / nz, -2, 2), np.clip(n[..., 1] / nz, -2, 2); h, w = gu.shape
        U, V = np.meshgrid(np.fft.fftfreq(w) * 2 * np.pi, np.fft.fftfreq(h) * 2 * np.pi); q = U * U + V * V; q[0, 0] = 1
        F = (-1j * U * np.fft.fft2(gu) - 1j * V * np.fft.fft2(gv)) / q; F[0, 0] = 0; F *= 1 - np.exp(-q * 60.0 ** 2 / 2); H = np.real(np.fft.ifft2(F)).astype(np.float32)
        vale = sum(p * np.clip((cv2.GaussianBlur(H, (0, 0), s) - H) / s, 0, 0.5) for s, p in ((9, 0.9), (20, 1.3), (42, 1.6)))
        _H[fem] = cv2.GaussianBlur(n, (0, 0), 8.0), cv2.GaussianBlur(np.clip(vale, 0, 1), (0, 0), 5.0)[..., None]
    return _H[fem]


FILHO = dict(pelvis="spine_01", spine_01="spine_02", spine_02="spine_03", spine_03="neck_01", neck_01="Head", clavicle_l="upperarm_l", upperarm_l="lowerarm_l", lowerarm_l="hand_l",
             thigh_l="calf_l", calf_l="foot_l", foot_l="ball_l")
FILHO.update({a.replace("_l", "_r"): b.replace("_l", "_r") for a, b in list(FILHO.items()) if a.endswith("_l")})


def eixos(nomes, J):
    """para que lado fica o 'alto' de cada osso (da mao para o ombro, do pe para o quadril, da bacia para a cabeca)"""
    e = np.tile([0.0, 1.0, 0.0], (len(nomes), 1))
    for i, n in enumerate(nomes):
        m = n if n.startswith(("upperarm", "lowerarm", "thigh", "calf")) else ("lowerarm" + n[-2:] if n.startswith(("hand", "thumb", "index", "middle", "ring", "pinky")) else "calf" + n[-2:] if n.startswith(("foot", "ball")) else None)
        if m in FILHO:
            e[i] = nrmz((np.asarray(J[m]) - np.asarray(J[FILHO[m]]))[None])[0]
    return e


class Relevo:
    """relevo do corpo do homem, consultado por lugar (pose de ligacao) e entregue na pose da pintura"""

    def __init__(s, B, BW, J, Bm=None):
        """B: corpo (gm.Posed) de quem vai ser pintado, BW os pesos dele e J as juntas na pose da pintura; Bm: o corpo do homem, quando B e a mulher"""
        M = Bm or B; s.fem = Bm is not None; b = M.b; s.T, s.P, s.uv = b["T"], b["P"], b["UV"]; s.bvh = geo.BVH(s.P, s.T); s.N = geo.vnormals(s.P, s.T); s.kd, s.W = cKDTree(B.wP), BW
        e1, e2 = s.P[s.T[:, 1]] - s.P[s.T[:, 0]], s.P[s.T[:, 2]] - s.P[s.T[:, 0]]; d1, d2 = s.uv[s.T[:, 1]] - s.uv[s.T[:, 0]], s.uv[s.T[:, 2]] - s.uv[s.T[:, 0]]
        det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]; det = np.where(np.abs(det) < 1e-14, 1e-14, det)
        s.tu = nrmz((e1 * d2[:, 1:2] - e2 * d1[:, 1:2]) / det[:, None]); s.tv = nrmz((e2 * d1[:, 0:1] - e1 * d2[:, 0:1]) / det[:, None])
        n = B.sk.names; s.Jf, s.Jm = np.asarray(B.sk.J, float), np.asarray(M.sk.J, float); s.esc = np.ones(len(n)); s.ea = eixos(n, {k: s.Jm[M.sk.names.index(k)] for k in n}); s.ed = eixos(n, J); s.J = {k: s.Jf[i] for i, k in enumerate(n)}; s.eb = eixos(n, s.J); s.Nb = geo.vnormals(B.wP, B.wT)
        for a, c in FILHO.items() if s.fem else ():
            i, j = n.index(a), n.index(c); s.esc[i] = np.linalg.norm(s.Jm[j] - s.Jm[i]) / np.linalg.norm(s.Jf[j] - s.Jf[i])

    def ve(s, P, N, tronco, k=1.0, kd=1.7):
        """P: pontos na pose de ligacao; N: a normal deles na pose da pintura; tronco: 1 nos do tronco; k e kd: forca do relevo original e do desenhado -> (normal com o relevo, na pose da pintura; quanto fica no fundo de um vale)"""
        d, i = s.kd.query(P, k=6); w = 1 / np.maximum(d, 1e-4) ** 2; w /= w.sum(1, keepdims=True); W = (s.W[i] * w[..., None]).sum(1); W /= W.sum(1, keepdims=True)
        Q = np.einsum("nb,nbk->nk", W, s.Jm[None] + (P[:, None] - s.Jf[None]) * s.esc[None, :, None]) if s.fem else P      # o lugar correspondente no corpo do homem
        M, V = mapas(False); tri, b, _ = s.bvh.closest(np.asarray(Q, float)); uv = (s.uv[s.T[tri]] * b[:, :, None]).sum(1); n = cp.amostra(M, uv); n0 = nrmz((s.N[s.T[tri]] * b[:, :, None]).sum(1))
        nd = s.tu[tri] * n[:, 0:1] * k - s.tv[tri] * n[:, 1:2] * k + n0 * np.maximum(n[:, 2:3], 0.3)
        base = lambda e, m: (lambda a: (a, np.cross(m, a)))(nrmz((lambda x: x - m * (x * m).sum(1, keepdims=True))(W @ e)))      # o 'alto' do osso deitado na pele, e o lado
        a, c = base(s.ea, n0); a2, c2 = base(s.ed, N); a1, c1 = base(s.eb, nrmz((s.Nb[i] * w[..., None]).sum(1))); H, sai = desenho(P, s.fem, s.J, tronco); e = 0.0015
        da, dc = [(desenho(P + v * e, s.fem, s.J, tronco)[0] - desenho(P - v * e, s.fem, s.J, tronco)[0]) * (kd * 0.001 / (2 * e)) for v in (a1, c1)]; fica = (1 - sai)[:, None]
        r = nrmz(a2 * ((nd * a).sum(1, keepdims=True) * fica - da[:, None]) + c2 * ((nd * c).sum(1, keepdims=True) * fica - dc[:, None]) + N * np.maximum((nd * n0).sum(1, keepdims=True), 0.2))
        return r, cp.amostra(V, uv)[:, 0] * (1 - sai) + np.clip(-H * 0.35, 0, 1)


def luz(Nd, N):
    """quanto a luz muda com o relevo: ceu por cima e uma luz do alto e da frente de cada lado do corpo"""
    L = nrmz(0.55 * N + np.array([0.0, 0.85, 0.0])); I = lambda n: 0.62 * (0.55 + 0.45 * (0.5 + 0.5 * n[:, 1])) + 0.62 * np.clip((n * L).sum(1), 0, 1)
    return I(Nd) / I(N)


def barriga(P, fem):
    """relevo da barriga (mm) desenhado aqui: dois gomos de cada lado do meio, com as divisas um pouco inclinadas, a linha de fora e o arco das costelas.
    O do corpo original tem degraus retos demais, e o do homem encolhido na mulher virava manchas. P: pose de ligacao"""
    x, y = np.abs(P[:, 0]), P[:, 1]; g = lambda a, l: np.exp(-(a / l) ** 2)
    if fem:
        xl = np.interp(y, [1.02, 1.09, 1.20], [0.046, 0.054, 0.066]); div, topo, fundo = ((1.092, 0.8), (1.134, 1.2), (1.176, 1.0)), 1.215, 1.030; meio, fora = 1.9, 1.8
    else:
        xl = np.interp(y, [1.00, 1.09, 1.25], [0.050, 0.064, 0.082]); div, topo, fundo = ((1.092, 1.9), (1.150, 2.5), (1.210, 2.4), (1.266, 1.0)), 1.296, 1.020; meio, fora = 2.4, 2.7
    dentro = sst(xl + 0.004, xl - 0.014, x); alto = sst(topo + 0.014, topo - 0.016, y); baixo = sst(fundo - 0.02, fundo + 0.05, y)
    h = -meio * g(x, 0.0085) * alto * (0.45 + 0.55 * baixo) - fora * g(x - xl, 0.0125) * alto * baixo
    for k, (yd, a) in enumerate(div):
        h -= a * g(y - yd - 0.07 * x - 0.0022 * np.sin(x * 95 + k * 1.7), 0.0085) * dentro * (1 - 0.35 * g(x, 0.012))
    h += (1.9 if fem else 2.8) * g(x - xl * 0.52, xl * 0.42) * alto * (0.4 + 0.6 * baixo)
    arco = topo + 0.012 - 1.15 * np.maximum(x - 0.012, 0) - 2.2 * np.maximum(x - 0.012, 0) ** 2      # beirada das costelas, dos dois lados do estomago
    h -= (1.1 if fem else 2.1) * g(y - arco, 0.0115) * sst(xl - 0.012, xl + 0.016, x) * sst(0.140, 0.110, x)
    if not fem:                                                                    # dedos do serratil, por cima das costelas
        for yd, xd in ((1.245, 0.128), (1.205, 0.126), (1.165, 0.120)):
            h += 2.0 * g(y - yd - 0.35 * (x - xd), 0.0135) * g(x - xd, 0.026)
    return h


def braco(P, J):
    """relevo do braco da mulher (mm): o deltoide termina em V no lado de fora; dali descem a divisa entre biceps e triceps e a do triceps, atras"""
    A, C = np.asarray(J["upperarm_l"]), np.asarray(J["lowerarm_l"]); c = np.linalg.norm(C - A); e = (C - A) / c; r = P * np.where(P[:, :1] < 0, [[-1.0, 1, 1]], [[1.0, 1, 1]]) - A; u = r @ e / c; R = r - (r @ e)[:, None] * e
    f = np.degrees(np.arctan2(R[:, 2], R[:, 1])) - 6.0; g = lambda a, l: np.exp(-(a / l) ** 2)      # 0: lado de fora; +90: frente; -90: atras
    v = 0.56 - 0.40 * (np.abs(f) / 78.0) ** 1.35; perto = sst(105, 60, np.abs(f)); h = -1.7 * g(u - v, 0.055) * perto + 2.0 * g(u - v * 0.52, 0.20) * g(f, 62)
    h -= 1.3 * g(f - 4.0 - 20 * (u - 0.55), 13) * sst(0.50, 0.62, u) * sst(1.02, 0.90, u)
    h += 1.5 * g(u - 0.60, 0.20) * g(f - 78, 40) + 1.5 * g(u - 0.52, 0.18) * g(f + 72, 38) - 0.9 * g(f + 96 - 30 * (u - 0.6), 14) * g(u - 0.70, 0.18)
    return h * sst(1.10, 0.95, u) * sst(-0.10, 0.06, u)


def desenho(P, fem, J, tronco):
    """relevos desenhados aqui -> (altura em mm, quanto do relevo original sai). tronco: pontos do tronco"""
    x = np.abs(P[:, 0]); sobe = 1.215 if fem else 1.300
    q = sst(-0.01, 0.03, P[:, 2]) * sst(0.150, 0.118, x) * sst(sobe + 0.016, sobe - 0.010, P[:, 1] + 0.30 * np.maximum(x - 0.06, 0)) * tronco; h = barriga(P, fem) * q * (1.35 if fem else 1.0)
    if fem:
        b = (1 - tronco) * sst(0.115, 0.150, x) * sst(1.20, 1.25, P[:, 1]) * sst(J["lowerarm_l"][0] + 0.02, J["lowerarm_l"][0] - 0.03, x); h = h + braco(P, J) * b; q = np.maximum(q, 0.80 * b)
        k = tronco * sst(-0.02, -0.05, P[:, 2]) * sst(0.98, 1.03, P[:, 1]) * sst(1.42, 1.34, P[:, 1]); g = lambda a, l: np.exp(-(a / l) ** 2)      # costas: o sulco do meio e as duas colunas do lado dele
        h = h + k * (1.9 * g(x - 0.036, 0.021) - 1.7 * g(x, 0.0095)); q = np.maximum(q, 0.7 * k * sst(0.09, 0.06, x))
    return h, q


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
    ("calf_l", "foot_l", 0.27, (-0.62, 0, -0.80), 0.088, 1.4, 7.2),              # batata da perna, por dentro
    ("calf_l", "foot_l", 0.23, (0.62, 0, -0.75), 0.080, 1.4, 5.8),               # e por fora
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
