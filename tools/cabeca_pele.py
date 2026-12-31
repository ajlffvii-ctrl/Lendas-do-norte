"""Textura da cabeca (256x256): pele do rosto, lados, pescoco, olhos e mechas de cabelo. A pele fica normalizada (128 = o tom de pele da
aparencia): o jogo multiplica pelo tom escolhido. Cor e relevo partem das texturas de Quaternius (CC0); sombra suave, poros, sardas e
rubor sao feitos aqui."""
import ctypes
import os
import subprocess
import sys

import cv2
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_humans as bh      # noqa: E402
import cabeca_malha as cm      # noqa: E402
import human                   # noqa: E402

SS = 4
RES = cm.AT * SS


def raios():
    d = os.path.dirname(os.path.abspath(__file__)); so = "/tmp/raios_ldn.so"
    if not os.path.exists(so) or os.path.getmtime(so) < os.path.getmtime(os.path.join(d, "raios.c")):
        subprocess.run(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", "-shared", "-fPIC", "-o", so, os.path.join(d, "raios.c"), "-lm"], check=True)
    L = ctypes.CDLL(so); f = np.ctypeslib.ndpointer(np.float32, flags="C"); i = np.ctypeslib.ndpointer(np.int32, flags="C")
    L.ao.argtypes = [f, ctypes.c_int, i, ctypes.c_int, f, f, ctypes.c_int, ctypes.c_int, ctypes.c_float, ctypes.c_float, f]
    return L


def ao(V, T, p, n, nr=128, dist=0.10, alto=0.0):
    V, T, p, n = [np.ascontiguousarray(a, t) for a, t in ((V, np.float32), (T, np.int32), (p, np.float32), (n, np.float32))]
    o = np.zeros(len(p), np.float32)
    raios().ao(V, len(V), T, len(T), p, n, len(p), nr, dist, alto, o)
    return o


def pinta_tri(T, res):
    """rasteriza triangulos (n, 3, 2 em pixels): face e baricentricas de cada pixel (-1 = vazio)"""
    fid = -np.ones((res, res), np.int32); bar = np.zeros((res, res, 3), np.float32)
    for i, t in enumerate(T):
        x0, y0 = np.floor(t.min(0) - 0.5).astype(int); x1, y1 = np.ceil(t.max(0) + 0.5).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, res), min(y1, res)
        if x1 <= x0 or y1 <= y0:
            continue
        X, Y = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        d = (t[1, 0] - t[0, 0]) * (t[2, 1] - t[0, 1]) - (t[2, 0] - t[0, 0]) * (t[1, 1] - t[0, 1])
        if abs(d) < 1e-9:
            continue
        w1 = ((X - t[0, 0]) * (t[2, 1] - t[0, 1]) - (t[2, 0] - t[0, 0]) * (Y - t[0, 1])) / d
        w2 = ((t[1, 0] - t[0, 0]) * (Y - t[0, 1]) - (X - t[0, 0]) * (t[1, 1] - t[0, 1])) / d
        w0 = 1 - w1 - w2
        m = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
        if m.any():
            s = fid[y0:y1, x0:x1]; s[m] = i
            bar[y0:y1, x0:x1][m] = np.stack([w0, w1, w2], -1)[m]
    return fid, bar


def ruido(p, seed, esc):
    """ruido suave de valor em 3D (-1..1)"""
    rng = np.random.default_rng(seed); G = rng.uniform(-1, 1, (32, 32, 32)).astype(np.float32)
    q = p / esc + rng.uniform(0, 32, 3); i = np.floor(q).astype(int); f = q - i; f = f * f * (3 - 2 * f)
    o = 0
    for k in range(8):
        d = np.array([k & 1, k >> 1 & 1, k >> 2])
        j = (i + d) & 31
        o = o + G[j[:, 0], j[:, 1], j[:, 2]] * np.prod(np.where(d, f, 1 - f), 1)
    return o


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def amostra(img, uv):
    h, w = img.shape[:2]; n = len(uv); m = -n % 1024                      # em linhas de 1024 (o remap nao aceita fila comprida)
    X = np.r_[uv[:, 0] * w - 0.5, np.zeros(m)].astype(np.float32).reshape(-1, 1024); Y = np.r_[uv[:, 1] * h - 0.5, np.zeros(m)].astype(np.float32).reshape(-1, 1024)
    return cv2.remap(img, X, Y, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP).reshape(n + m, -1)[:n]


def esferas(cb, k=1.0):
    V, T = [], []
    for c, r in cb.olhos:
        n = 16; a = np.linspace(0, np.pi, n); b = np.linspace(0, 2 * np.pi, n + 1)
        A, B = np.meshgrid(a, b, indexing="ij")
        P = c + r * k * np.stack([np.sin(A) * np.cos(B), np.cos(A), np.sin(A) * np.sin(B)], -1)
        o = sum(len(x) for x in V); V.append(P.reshape(-1, 3))
        for i in range(n - 1):
            for j in range(n):
                q = o + i * (n + 1) + j
                T += [[q, q + 1, q + n + 1], [q + 1, q + n + 2, q + n + 1]]
    return np.vstack(V), np.array(T)


SOMBRA_QUEIXO = 0.45


def longe_da_emenda(cb, P):
    """distancia ate a emenda do pescoco com o rosto e os lados"""
    from scipy.spatial import cKDTree
    b = np.isin(cb.ilha, ("pescoco", "colo")); v = np.intersect1d(cb.F[b], cb.F[~b])
    return cKDTree(cb.P[v]).query(P)[0]


def rosto(cb, mapa):
    """pele: devolve (imagem RES x RES x 3 em fracao do tom, mascara) e as funcoes de lugar usadas pela barba e pelo couro cabeludo"""
    fem = cb.fem; ji = bh.jaw_info(cb.ch); (c0, r0), (c1, _) = cb.olhos
    ey, ez, sy = c0[1], c0[2], ji["sy"]
    TC = cm.cantos(cb, mapa, cb.F, cb.ilha) * RES
    fid, bar = pinta_tri(TC, RES)
    ys, xs = np.where(fid >= 0); f = fid[ys, xs]; b = bar[ys, xs]
    P = np.einsum("nk,nkc->nc", b, cb.P[cb.F[f]]); N = np.einsum("nk,nkc->nc", b, cb.N[cb.F[f]])
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    UVo = np.array([[cb.uv[(v, il)] for v in t] for t, il in zip(cb.F, cb.ilha)]); uv = np.einsum("nk,nkc->nc", b, UVo[f])
    cor = human.tex(human.TEX + ("T_Superhero_Female_Light_BaseColor.png" if fem else "T_Superhero_Male_Ligh.png")).astype(np.float32)
    cor = cv2.GaussianBlur(cor, (0, 0), 1.2)
    nrm = human.tex(human.TEX + ("T_Superhero_Female_Normal.png" if fem else "T_Superhero_Male_Normal.png")).astype(np.float32) / 127.5 - 1
    C = amostra(cor, uv); NM = amostra(cv2.GaussianBlur(nrm, (0, 0), 1.0), uv); NM2 = amostra(cv2.GaussianBlur(nrm, (0, 0), 5.0), uv)
    x, y, z = P.T; ax = np.abs(x)
    ros = cb.ilha[f] == "rosto"; pesc = cb.ilha[f] == "pescoco"; colo = cb.ilha[f] == "colo"; baixo = pesc | colo
    # ---- cor: so o miolo do rosto (olhos, nariz, boca, macas); fora dele a pele e lisa e a sombra do cabelo pintada some
    ref = np.array([186.0, 134.0, 90.0]) if fem else np.array([180.0, 128.0, 84.0])
    R = np.clip(C / ref, 0.2, 1.6)
    olho = np.minimum(np.linalg.norm((P - c0) * [1, 1.25, 0.8], axis=1), np.linalg.norm((P - c1) * [1, 1.25, 0.8], axis=1))
    miolo = ros * np.clip(ss(0.040, 0.020, olho) + ss(0.036, 0.020, np.hypot(ax, (y - sy - 0.034) * 0.75)) * (z > ez) + ss(0.034, 0.022, np.hypot(ax * 0.85, (y - sy) * 1.7)) * (z > ez), 0, 1)
    lum = R.mean(1, keepdims=True)
    R = np.minimum(lum, 1.0 + (lum - 1.0) * 0.45) ** 0.80 * (R / lum) ** 0.55
    S = 1 + (R - 1) * miolo[:, None]
    # ---- relevo da textura: luz de cima e sulcos
    det = (NM - NM2)
    luz = 1 + 0.42 * det[:, 1] + 0.10 * (NM2[:, 1]) * ros
    S *= np.clip(np.where(ros, luz, 1 + 0.25 * det[:, 1]), 0.6, 1.35)[:, None]
    # ---- sombra suave de verdade (com os globos dos olhos no lugar)
    Ve, Te = esferas(cb, 0.99)
    V = np.vstack([cb.P, Ve]); T = np.vstack([cb.F[cb.antiga], Te + len(cb.P)])      # o rosto nao ve o colo
    fino = ao(V, T, P, N, 96, 0.022, 0.55); largo = ao(V, T, P, N, 96, 0.12, 0.9)
    if baixo.any():                                                            # pescoco e colo: com os ombros, passando de um para o outro
        T = np.vstack([cb.F, Te + len(cb.P)]); k = np.where(baixo)[0]; q = ss(0.0, 0.020, longe_da_emenda(cb, P[k]))
        fino[k] += (ao(V, T, P[k], N[k], 96, 0.022, 0.55) - fino[k]) * q; largo[k] += (ao(V, T, P[k], N[k], 96, 0.12, 0.9) - largo[k]) * q
        # sombra do queixo no pescoco: quanto da luz de cima a cabeca tapa
        cima = np.tile([0.0, 0.80, 0.60], (len(k), 1)); cima = N[k] * 0.8 + cima; cima /= np.linalg.norm(cima, axis=1, keepdims=True)
        tapa = np.clip(1 - ao(V, T, P[k] + N[k] * 0.002, cima, 128, 0.22, 1.5), 0, 1)
        a = cm.colo_lugar(P[k], cb.anel, fem)[0]; queixo = np.zeros(len(P)); queixo[k] = tapa * q * (1 - 0.75 * ss(55, 115, a))
    fino, largo = [np.clip(a, 0, 1.05) for a in (fino, largo)]
    amb = (0.30 + 0.70 * fino) * (0.62 + 0.38 * largo)
    if baixo.any():
        amb *= 1 - SOMBRA_QUEIXO * queixo
    S *= np.where(baixo[:, None], np.stack([amb ** 0.84, amb ** 0.97, amb ** 1.02], -1), np.stack([amb ** 0.72, amb ** 0.95, amb ** 1.02], -1))    # sombra da pele puxa para o vermelho
    canto = np.exp(-(((ax - ji["hw"]) / 0.0065) ** 2 + ((y - sy) / 0.0050) ** 2)) * (z > ez)      # canto da boca: menos sombra
    S += (1 - S) * (0.55 if fem else 0.35) * canto[:, None]
    if fem:                                                                    # a covinha escura alem do canto dos labios
        canto = np.exp(-(((ax - 0.0305) / 0.0090) ** 2 + ((y - sy + 0.0035) / 0.0075) ** 2)) * (z > ez - 0.01); S += (1 - S) * 0.78 * canto[:, None]
    # ---- zonas de cor
    nariz = np.exp(-((x / 0.017) ** 2 + ((y - sy - 0.032) / 0.013) ** 2)) * (z > ez + 0.012)
    maca = np.exp(-(((ax - 0.041) / 0.020) ** 2 + ((y - ey + 0.036) / 0.016) ** 2)) * (z > ez - 0.03)
    orelha = np.exp(-(((ax - 0.078) / 0.012) ** 2 + ((y - ey + 0.006) / 0.03) ** 2 + ((z + 0.004) / 0.03) ** 2))
    k = (0.55 * nariz + (0.75 if fem else 0.55) * maca + 0.55 * orelha)[:, None]
    S *= 1 + k * np.array([0.045, -0.085, -0.075])
    testa = (ss(ey + 0.03, ey + 0.06, y) * (z > 0))[:, None]
    S *= 1 + testa * np.array([0.02, 0.022, 0.0])
    olheira = np.maximum(*[np.exp(-(((x - c[0]) / 0.015) ** 2 + ((y - c[1] + 0.0165) / 0.0055) ** 2)) for c in (c0, c1)]) * (z > ez - 0.02)
    S *= 1 - olheira[:, None] * np.array([0.045, 0.075, 0.035])
    # labios
    lx = ji["hw"] * (1.30 if fem else 1.12); alt = 0.0088 if fem else 0.0066
    ly = (y - sy) / np.where(y > sy, alt, alt * 1.12); arco = 1 - np.clip(ax / lx, 0, 1) ** 2.2
    lab = ss(1.12, 0.80, np.abs(ly) / np.maximum(arco, 0.05)) * (ax < lx) * (z > ez)
    S = S * (1 - lab[:, None] * 0.85) + lab[:, None] * 0.85 * S.mean(1, keepdims=True) * (np.array([1.10, 0.80, 0.84]) if fem else np.array([1.04, 0.86, 0.86]))
    risco = np.exp(-((y - sy) / 0.0011) ** 2) * ss(lx * 1.08, lx * 0.9, ax) * (z > ez)
    S *= 1 - risco[:, None] * np.array([0.50, 0.62, 0.60])
    # contorno do olho (raiz dos cilios) e dobra da palpebra
    for c in (c0, c1):
        d = (P - c) / r0; rr = np.hypot(d[:, 0] / 1.12, d[:, 1] / 0.62)
        beira = np.exp(-((rr - 1.0) / 0.13) ** 2) * (z > ez - 0.012)
        S *= 1 - beira[:, None] * (0.46 if fem else 0.34) * np.where(d[:, 1:2] > 0, 1.0, 0.45) * np.array([0.9, 1.0, 1.0])
    # ---- pele viva: manchas largas, textura fina, sardas e poros
    m1, m2, m3, m4 = ruido(P, 1, 0.030), ruido(P, 2, 0.011), ruido(P, 3, 0.0042), ruido(P, 4, 0.0021)
    fina = np.ones(len(P))                                                     # no pescoco a textura e mais grossa na altura: a parte fina viraria risco em pe
    if baixo.any():
        fina[baixo] -= 0.70 * ss(0.0, 0.015, longe_da_emenda(cb, P[baixo]))
    S *= (1 + 0.022 * m1 + 0.022 * m2 + (0.030 * m3 + 0.030 * m4) * fina)[:, None]
    S *= 1 + m1[:, None] * np.array([0.012, -0.018, -0.014]) + ruido(P, 7, 0.017)[:, None] * np.array([0.010, -0.012, -0.010])
    rng = np.random.default_rng(5 if fem else 9)
    ok = np.where((ros) & (z > ez - 0.028) & (y > sy + 0.004) & (y < ey + 0.045) & (olho > 0.017) & (lab < 0.05))[0]
    pr = 0.10 + maca[ok] + 0.8 * nariz[ok]; ok = rng.choice(ok, 95 if fem else 70, replace=False, p=pr / pr.sum())
    for q in ok:
        d = np.linalg.norm(P - P[q], axis=1); a = np.exp(-(d / rng.uniform(0.0008, 0.0014)) ** 2) * rng.uniform(0.07, 0.20)
        S *= 1 - a[:, None] * np.array([0.55, 0.85, 1.0])
    if colo.any():   # perto do fim do colo a textura fica neutra: ali ele encosta na malha do corpo sem roupa, que nao tem textura
        a, d = cm.colo_lugar(P[colo], cb.anel, fem); q = ss(0.98, 0.72, d / np.interp(a, cm.COLO_ANG, cm.COLO_FIM[fem]))[:, None]; S[colo] = 1 + (S[colo] - 1) * q
    if not fem:      # sombra da barba feita
        q = barba_zona(cb, P, 3.2)
        S *= 1 - q[:, None] * np.array([0.085, 0.074, 0.056]) * (1 + 0.6 * m4[:, None])
    img = np.ones((RES, RES, 3), np.float32); msk = np.zeros((RES, RES), np.float32)
    img[ys, xs] = S; msk[ys, xs] = 1
    return img, msk


def alto_barba(cb, az, cheia=1.0):
    """altura de cima da barba (y) na direcao az (graus, em volta do meio da boca): desce embaixo do labio e sobe ate a costeleta"""
    ji = bh.jaw_info(cb.ch) if getattr(cb.ch, "_jaw", None) is None else cb.ch._jaw; ey, sy = cb.olhos[0][0][1], ji["sy"]
    return sy + np.interp(np.abs(az), [0, 16, 26, 34, 46, 60, 72, 82, 90, 110], np.array([-0.0135, -0.0135, -0.0100, -0.002, 0.006, 0.012, 0.022, 0.040, ey - sy, ey - sy]) * [1, 1, 1, 1, cheia, cheia, cheia, 1, 1, 1])


def barba_zona(cb, P, macio=1.0):
    """0..1: onde nasce barba (costeletas, queixo, bigode); macio: largura da passagem"""
    ji = bh.jaw_info(cb.ch); (c0, _), _ = cb.olhos; ey, ez, sy = c0[1], c0[2], ji["sy"]
    x, y, z = P.T; ax = np.abs(x); az = np.degrees(np.arctan2(ax, z - (ez - 0.052)))
    alto = alto_barba(cb, az); bx = np.interp(az, [0, 60, 80, 95], [sy - 0.075, sy - 0.066, sy - 0.036, sy - 0.020])      # embaixo segue a mandibula
    a = ss(alto + 0.004 * macio, alto - 0.004 * macio, y) * ss(bx - 0.016, bx + 0.010, y) * ss(98 + 4 * macio, 88 - 4 * macio, az)
    big = ss(1.35, 0.95, np.hypot(ax / (ji["hw"] * 1.35), (y - sy - 0.006) / 0.0125)) * (y > sy - 0.004) * (z > ez)                                        # bigode
    a = np.maximum(a, big)
    lx = ji["hw"] * 1.12
    boca = ss(1.0, 1.25, np.hypot(ax / lx, (y - sy) / 0.0080)); narina = 1 - np.exp(-((ax / 0.0065) ** 2 + ((y - sy - 0.0225) / 0.005) ** 2))
    return a * boca * np.clip(narina, 0, 1)


def couro_zona(cb, P):
    """0..1: onde nasce cabelo"""
    (c0, _), _ = cb.olhos; ey = c0[1]
    x, y, z = P.T; ax = np.abs(x); fem = cb.fem
    # linha do cabelo: alta na testa, desce nas temporas, passa atras da orelha e fecha na nuca
    ang = np.abs(np.arctan2(x, z + 0.005))                                   # 0 = frente, pi = nuca
    li = np.interp(ang, [0, 0.35, 0.72, 0.95, 1.20, 1.42, 1.62, 1.85, 2.2, np.pi],
                   ey + np.array([0.062, 0.062, 0.056, 0.036, 0.018, 0.010, 0.034, 0.012, -0.040, -0.052] if not fem else [0.062, 0.061, 0.052, 0.034, 0.020, 0.012, 0.034, 0.010, -0.040, -0.050]))
    ore = np.exp(-(((ax - 0.080) / 0.011) ** 2 + ((y - ey + 0.004) / 0.030) ** 2 + ((z + 0.002) / 0.026) ** 2))
    return ss(li - 0.005, li + 0.006, y) * np.clip(1 - 2.2 * ore, 0, 1)


# ---------------------------------------------------------------- partes que nao saem do modelo
def mechas(h, w, seed=11, escuro=0.50, brilho=0.14):
    """fios de cabelo ao longo de v: 1 = cor do cabelo. A raiz (em cima) e as pontas sao mais escuras; uma faixa clara perto da raiz faz o
    brilho do alto da cabeca"""
    rng = np.random.default_rng(seed); X = np.arange(w); o = np.zeros((h, w), np.float32)
    v = np.linspace(0, 1, h)[:, None]
    for esc, amp in ((4.6, 0.30), (8.5, 0.30), (19.0, 0.20), (46.0, 0.17)):
        m = 9; n = int(w / esc) + 8; b = rng.normal(0, 1, (m, n))            # valores ao longo da largura, mudando devagar no comprimento
        t = v * (m - 1); i = np.minimum(t.astype(int), m - 2); f = t - i; f = f * f * (3 - 2 * f)
        lin = (b[i[:, 0]] * (1 - f) + b[i[:, 0] + 1] * f)
        desvio = 3.5 * np.sin(v * 5 + rng.uniform(0, 6)) + 2.5 * np.sin(v * 12 + rng.uniform(0, 6))
        x = (X[None] + desvio + 12) / esc
        a = np.floor(x).astype(int); g = x - a; g = g * g * (3 - 2 * g)
        ln = np.take_along_axis(lin, np.clip(a, 0, n - 1), 1) * (1 - g) + np.take_along_axis(lin, np.clip(a + 1, 0, n - 1), 1) * g
        o += amp * ln
    o = 1.0 + 0.40 * np.tanh(o * 1.1)
    o = o * (1 + brilho * np.exp(-((v - 0.24) / 0.10) ** 2) - 0.20 * ss(0.06, 0.0, v) - 0.10 * ss(0.8, 1.0, v))
    return np.clip(o, escuro, 1.62).astype(np.float32)


def olho_tex(hh, ww):
    """branco do olho: um pouco rosado nos cantos, veias bem leves, sombra da palpebra em cima"""
    y, x = np.mgrid[0:hh, 0:ww]; u = (x + 0.5) / ww * 2 - 1; v = (y + 0.5) / hh * 2 - 1
    c = np.ones((hh, ww, 3), np.float32) * np.array([1.66, 1.62, 1.56])
    r = np.abs(u) ** 2.4
    c *= 1 - r[..., None] * np.array([0.10, 0.30, 0.32])
    som = ss(0.55, -0.95, v)
    c *= (1 - 0.55 * som)[..., None]
    rng = np.random.default_rng(3)
    for _ in range(26):
        s = rng.choice([-1, 1]); px, py = s * rng.uniform(0.75, 1.0), rng.uniform(-0.6, 0.7)
        for _ in range(26):
            px -= s * 0.02; py += rng.normal(0, 0.03)
            d = np.exp(-(((u - px) / 0.02) ** 2 + ((v - py) / 0.035) ** 2)); c *= 1 - d[..., None] * 0.035 * np.array([0.2, 1, 1])
    return c


def iris_tex(n):
    """iris em tons de cinza (o jogo tinge): pupila, raios, anel escuro e o brilho"""
    y, x = np.mgrid[0:n, 0:n]; u = (x + 0.5) / n * 2 - 1; v = (y + 0.5) / n * 2 - 1
    r = np.hypot(u, v); a = np.arctan2(v, u); rng = np.random.default_rng(8)
    raio = sum(rng.uniform(0.3, 1) * np.sin(a * k + rng.uniform(0, 6)) for k in (7, 11, 17, 23)) / 2.2
    c = 1.05 + 0.24 * raio * ss(0.3, 0.6, r) + 0.42 * ss(-0.2, 0.9, v) - 0.30 * ss(0.55, 0.95, r)
    c = c * (1 - 0.86 * ss(0.74, 0.92, r)) * ss(0.33, 0.43, r) + 0.02
    c *= 1 - 0.55 * ss(0.15, -0.9, v)
    b = np.exp(-(((u + 0.26) / 0.13) ** 2 + ((v + 0.30) / 0.14) ** 2)); b2 = 0.35 * np.exp(-(((u - 0.30) / 0.10) ** 2 + ((v - 0.34) / 0.10) ** 2))
    return np.clip(c, 0, 1.9), np.clip(b + b2, 0, 1)


def atlas(cb, mapa):
    """atlas RES x RES em fracao (1 = 128 no jogo) e a mascara do que tem dono"""
    img, msk = rosto(cb, mapa)

    def poe(r, a):
        x, y, w, h = [k * SS for k in r]
        a = np.asarray(a, np.float32); a = a if a.ndim == 3 else np.repeat(a[..., None], 3, -1)
        img[y:y + h, x:x + w] = a; msk[y:y + h, x:x + w] = 1
    x, y, w, h = cm.R_MECHA; poe(cm.R_MECHA, mechas(h * SS, w * SS))
    x, y, w, h = cm.R_PELOS; poe(cm.R_PELOS, mechas(h * SS, w * SS, 23, 0.42, 0.0))
    x, y, w, h = cm.R_OLHO; poe(cm.R_OLHO, olho_tex(h * SS, w * SS))
    x, y, w, h = cm.R_IRIS; c, b = iris_tex(h * SS); poe(cm.R_IRIS, np.repeat(c[..., None], 3, -1) * (1 - b[..., None]) + b[..., None] * 1.95)
    x, y, w, h = cm.R_FITA
    v = np.linspace(-1, 1, h * SS)[:, None]; poe(cm.R_FITA, np.repeat(1.25 - 0.7 * v ** 2 + 0.12 * np.sin(v * 14), w * SS, 1))
    x, y, w, h = cm.R_LISO; poe(cm.R_LISO, np.ones((h * SS, w * SS)))
    return img, msk


def dilata(img, msk, n):
    """espalha a cor para fora das ilhas (os mipmaps e o filtro nao puxam o fundo)"""
    img, msk = img.copy(), msk.copy()
    for _ in range(n):
        k = np.ones((3, 3), np.float32)
        s = cv2.filter2D(img * msk[..., None], -1, k, borderType=cv2.BORDER_CONSTANT); c = cv2.filter2D(msk, -1, k, borderType=cv2.BORDER_CONSTANT)
        v = (msk < 0.5) & (c > 0)
        img[v] = s[v] / c[v][:, None]; msk[v] = 1
    return img


def final(img, msk):
    """256x256 em 0..255 (128 = neutro)"""
    a = dilata(img, msk, 5 * SS)
    a = a.reshape(cm.AT, SS, cm.AT, SS, 3).mean((1, 3))
    b = cv2.GaussianBlur(a.astype(np.float32), (0, 0), 0.8)
    a = a + (a - b) * 0.45                                                    # nitidez perdida na reducao
    return np.clip(a * 128, 0, 255)


def casa_emenda(t, cb, mapa, alcance=4.0):
    """iguala a cor dos dois lados da emenda do pescoco com o colo (no atlas eles sao dois retangulos, coluna com coluna): a diferenca que
    sobrou dos relevos e da nitidez some aos poucos para cada lado"""
    t = t.astype(np.float32).copy(); p, q = mapa("pescoco", None, cb.anel), mapa("colo", None, cb.anel); o = np.argsort(p[:, 0]); (x0, _, w, h), (x1, y1, _, _) = cm.R_PESC, cm.R_COLO
    c = np.arange(w) + 0.5; yp = np.interp(c + x0, p[o, 0], p[o, 1]); yc = q[:, 1].mean()

    def linha(x, y):
        y = np.clip(y - 0.5, 0, cm.AT - 1.001); i = y.astype(int); f_ = (y - i)[:, None]; x = np.full(w, 0) + x + np.arange(w); return t[i, x] * (1 - f_) + t[i + 1, x] * f_
    d = cv2.GaussianBlur((linha(x1, np.full(w, yc)) - linha(x0, yp))[None], (0, 0), 0.7)[0] / 2; r = np.arange(y1 - 1, y1 + h + 1)[:, None] + 0.5
    t[y1 - 1:y1 + h + 1, x0:x0 + w] += np.exp(-(np.maximum(yp - r, 0) / alcance) ** 2)[..., None] * d
    t[y1 - 1:y1 + h + 1, x1:x1 + w] -= np.exp(-(np.maximum(r - yc, 0) / alcance) ** 2)[..., None] * d
    return np.clip(t, 0, 255)


if __name__ == "__main__":
    for nm, base in (("m", bh.MALE), ("f", bh.FEMALE)):
        cb = cm.Cabeca(base); mp = cm.Mapa(cb); a = final(*atlas(cb, mp))
        tom = np.array([214, 168, 140]) / 128.0
        o = a.copy()
        x, y, w, h = cm.R_MECHA
        m = np.ones((256, 256, 1)) * tom
        for r, c in ((cm.R_MECHA, (150, 100, 60)), (cm.R_PELOS, (150, 100, 60)), (cm.R_OLHO, (128, 128, 128)), (cm.R_IRIS, (90, 120, 150)), (cm.R_FITA, (120, 80, 50)), (cm.R_LISO, (128, 128, 128))):
            m[r[1]:r[1] + r[3], r[0]:r[0] + r[2]] = np.array(c) / 128.0
        Image.fromarray(np.uint8(np.clip(o * m, 0, 255))).resize((1024, 1024), Image.BICUBIC).save("/tmp/bw/cab/atlas_%s.png" % nm)
