"""Relevo do mundo de Lendas do Norte: serras erodidas por gotas de chuva, colinas, vale do rio, campo de altitude, morro do castelo, mesas e
costa. Grava src/mapa_data.c: alturas a cada 16 m no mundo todo (4096 m) e a cada 8 m no miolo, manchas de mata, pinheiros e capim seco a
cada 32 m, e as linhas do rio e das falesias, que o jogo recorta na escala de 2 m (src/mapa.c).

uso: python3 tools/build_mapa.py [saida.c] [previa.npz]
"""
import os
import sys
import numpy as np
from scipy.interpolate import PchipInterpolator

HERE = os.path.dirname(os.path.abspath(__file__))
C, N, ORG = 8.0, 513, -1536.0
ax = ORG + C * np.arange(N)
X, Z = np.meshgrid(ax, ax, indexing="ij")

VILAS = [(488, 518), (200, 200), (800, 300), (300, 800)]
CEM = (538, 482)
CASTELO = (632, 318, 26.0)                 # centro e altura do patio


# ---------------------------------------------------------------- ruidos
def noise2(px, pz, seed):
    ix = np.floor(px).astype(np.int64); iz = np.floor(pz).astype(np.int64)
    dx, dz = px - ix, pz - iz
    fx = dx * dx * dx * (dx * (dx * 6 - 15) + 10); fz = dz * dz * dz * (dz * (dz * 6 - 15) + 10)

    def g(a, b, ex, ez):
        n = (a * 374761393 + b * 668265263 + seed * 974634777) & 0xffffffff
        n = ((n ^ (n >> 13)) * 1274126177) & 0xffffffff
        n ^= n >> 16
        t = (n & 0xffff) / 65536.0 * 2 * np.pi
        return np.cos(t) * ex + np.sin(t) * ez
    return 1.5 * ((g(ix, iz, dx, dz) * (1 - fx) + g(ix + 1, iz, dx - 1, dz) * fx) * (1 - fz) +
                  (g(ix, iz + 1, dx, dz - 1) * (1 - fx) + g(ix + 1, iz + 1, dx - 1, dz - 1) * fx) * fz)


def fbm(px, pz, scale, octs, seed, gain=0.5, lac=2.03):
    a, f, s, n = 1.0, 1.0 / scale, 0.0, 0.0
    for o in range(octs):
        s = s + a * noise2(px * f + o * 17.3, pz * f - o * 9.1, seed + o); n += a; a *= gain; f *= lac
    return s / n


def ridged(px, pz, scale, octs, seed, gain=0.5, lac=2.07):
    a, f, s, n, w = 1.0, 1.0 / scale, 0.0, 0.0, 1.0
    for o in range(octs):
        r = 1 - np.abs(noise2(px * f + o * 11.7, pz * f + o * 5.3, seed + o)); r = r * r * w; w = np.clip(r * 1.6, 0, 1)
        s = s + a * r; n += a; a *= gain; f *= lac
    return s / n


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def polydist(pts, px=X, pz=Z):
    d2 = np.full(px.shape, 1e18); par = np.zeros(px.shape)
    p = np.array(pts, float)
    for i in range(len(p) - 1):
        a, d = p[i][:2], p[i + 1][:2] - p[i][:2]
        t = np.clip(((px - a[0]) * d[0] + (pz - a[1]) * d[1]) / (d * d).sum(), 0, 1)
        q = (px - a[0] - d[0] * t) ** 2 + (pz - a[1] - d[1] * t) ** 2
        k = q < d2
        d2 = np.where(k, q, d2); par = np.where(k, i + t, par)
    return np.sqrt(d2), par


def spline(pts, passo, fechada=False):
    """curva de Catmull-Rom pelos pontos (x, z, e o que mais vier), amostrada a cada passo metros"""
    p = np.array(pts, float); n = len(p); out = [p[0]]; m = n if fechada else n - 1
    for i in range(m):
        a, b, c, d = (p[(i - 1) % n], p[i], p[(i + 1) % n], p[(i + 2) % n]) if fechada else (p[max(i - 1, 0)], p[i], p[i + 1], p[min(i + 2, n - 1)])
        k = max(int(np.hypot(*(c - b)[:2]) / passo + 0.5), 1)
        for t in (np.arange(k) + 1.0) / k:
            out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(out)


# ---------------------------------------------------------------- erosao
def erode(h, mask, drops, steps, rounds, seed, cap, ero, dep, evap=0.015, inertia=0.08, lim=0.30):
    """gotas em paralelo: descem a encosta, levam terra enquanto correm e largam onde o terreno abre"""
    n0, n1 = h.shape; rng = np.random.RandomState(seed); H = h.copy(); pm = mask.ravel() / mask.sum()
    for _ in range(rounds):
        idx = rng.choice(n0 * n1, drops, p=pm)
        px = np.clip(idx // n1 + rng.rand(drops), 1, n0 - 3); pz = np.clip(idx % n1 + rng.rand(drops), 1, n1 - 3)
        dx = np.zeros(drops); dz = np.zeros(drops); vel = np.ones(drops); wat = np.ones(drops); sed = np.zeros(drops); alive = np.ones(drops, bool)
        for _s in range(steps):
            i, j = px.astype(int), pz.astype(int); u, v = px - i, pz - j
            a, b, c, d = H[i, j], H[i + 1, j], H[i, j + 1], H[i + 1, j + 1]
            gx = (b - a) * (1 - v) + (d - c) * v; gz = (c - a) * (1 - u) + (d - b) * u
            ho = a * (1 - u) * (1 - v) + b * u * (1 - v) + c * (1 - u) * v + d * u * v
            dx = dx * inertia - gx / C * (1 - inertia); dz = dz * inertia - gz / C * (1 - inertia)
            l = np.sqrt(dx * dx + dz * dz) + 1e-9; dx /= l; dz /= l
            nx = np.clip(px + dx, 1, n0 - 3); nz = np.clip(pz + dz, 1, n1 - 3)
            i2, j2 = nx.astype(int), nz.astype(int); u2, v2 = nx - i2, nz - j2
            hn = H[i2, j2] * (1 - u2) * (1 - v2) + H[i2 + 1, j2] * u2 * (1 - v2) + H[i2, j2 + 1] * (1 - u2) * v2 + H[i2 + 1, j2 + 1] * u2 * v2
            dh = hn - ho; capn = np.maximum(-dh / C, 0.01) * vel * wat * cap; up = dh > 0
            pos = np.where(up, np.minimum(dh, sed), np.maximum(0, sed - capn) * dep)
            er = np.where((~up) & (sed < capn), np.minimum((capn - sed) * ero, -dh * 0.6), 0)
            am = (pos - er) * alive; am = np.where(am < 0, am * mask[i, j], am)
            k0 = i * n1 + j
            dl = np.bincount(np.concatenate([k0, k0 + n1, k0 + 1, k0 + n1 + 1]),
                             np.concatenate([am * (1 - u) * (1 - v), am * u * (1 - v), am * (1 - u) * v, am * u * v]), minlength=n0 * n1)
            H += np.clip(dl.reshape(n0, n1), -lim, lim)
            sed = np.maximum(sed - am, 0); vel = np.minimum(np.sqrt(np.maximum(vel * vel - dh / C * 0.9, 0.05)), 6); wat *= 1 - evap
            alive &= ~((nx <= 1.01) | (nz <= 1.01) | (nx >= n0 - 3.01) | (nz >= n1 - 3.01)); px, pz = nx, nz
    return H


def thermal(h, tan, it=20, k=0.25):
    H = h.copy()
    for _ in range(it):
        for a in (0, 1):
            d = np.diff(H, axis=a); ex = np.sign(d) * np.maximum(np.abs(d) - tan * C, 0) * k
            if a == 0: H[:-1] += ex; H[1:] -= ex
            else: H[:, :-1] += ex; H[:, 1:] -= ex
    return H


# ---------------------------------------------------------------- o desenho do mundo
COSTA = [(-1536, 1230), (-1200, 1150), (-900, 1105), (-600, 1040), (-350, 1010), (-100, 955), (80, 918), (190, 884), (262, 872), (318, 866), (350, 884),
         (430, 916), (520, 948), (620, 985), (760, 1000), (900, 1022), (1100, 1060), (1400, 1130), (1800, 1215), (2200, 1260), (2560, 1300)]
SERRAS = [            # (x, z, altura, largura)
    [(-1536, -760, 175, 430), (-900, -560, 200, 380), (-420, -420, 215, 330), (-60, -330, 200, 260), (170, -215, 150, 190), (255, -95, 78, 120)],
    [(575, -30, 92, 105), (640, -150, 165, 170), (820, -330, 225, 290), (1250, -500, 245, 360), (1800, -430, 235, 380), (2560, -560, 230, 430)],
    [(60, -720, 255, 300), (330, -640, 285, 300), (640, -700, 270, 320)],
    [(-1536, -1400, 280, 520), (-400, -1300, 300, 520), (700, -1350, 310, 540), (1700, -1300, 290, 520), (2560, -1400, 280, 520)],
    [(-1460, -250, 165, 300), (-1380, 420, 140, 270), (-1480, 960, 118, 240)],
    [(-620, 60, 72, 260), (-470, 420, 54, 230), (-660, 800, 42, 210)],
    [(2440, -60, 190, 330), (2380, 520, 160, 290), (2470, 1010, 125, 250)],
    [(1500, -60, 58, 240), (1720, 360, 44, 260)],
]
# trilha da montanha e campo de altitude: x, z, altura do chao, meia largura
VALE = [(214, 168, 7.5, 16), (262, 142, 11, 20), (318, 112, 16, 26), (372, 78, 21, 40), (436, 40, 25, 56), (478, -26, 29, 46), (498, -110, 37, 34),
        (486, -210, 52, 30), (470, -330, 78, 30), (440, -470, 120, 30)]
# rio: x, z, meia largura
RIO = [(577, 50, 3.7), (585, 90, 2.2), (574, 148, 2.4), (560, 206, 2.6), (564, 262, 2.5), (577, 322, 2.7), (587, 378, 2.6), (594, 426, 2.5), (600.5, 461, 2.4),
       (596, 490, 2.9), (580, 514, 2.7), (559, 531, 2.7), (534, 540, 3.1), (523, 566, 2.9), (531, 604, 2.7), (547, 652, 3.0), (552, 706, 2.9), (541, 764, 3.5),
       (546, 824, 4.3), (558, 884, 5.4), (566, 940, 7.5), (572, 1010, 10.0)]
# falesias: linha do pe, com a altura em cada ponto; o lado alto fica a esquerda de quem anda (z para baixo)
FALESIAS = [
    ([(346, 866, 0), (360, 873, 9), (380, 882, 17), (404, 892, 22), (432, 903, 25), (464, 914, 24), (496, 926, 19), (520, 937, 10), (538, 945, 0)], 100.0),
    ([(60, 905, 0), (110, 893, 11), (160, 882, 13), (200, 872, 7), (225, 868, 0)], 70.0),
    # paredao do norte da trilha (de pe quem anda para a serra ve ele crescer a esquerda) e o do campo de flores, no flanco da montanha
    ([(236, 122, 0), (252, 113, 14), (272, 104, 30), (296, 94, 42), (320, 80, 46), (342, 63, 40), (360, 48, 24), (374, 37, 0)], 85.0),
    ([(498, -178, 0), (510, -152, 28), (522, -114, 46), (531, -74, 56), (537, -36, 56), (542, -4, 42), (546, 20, 20), (548, 38, 0)], 62.0),
]
MESAS = [             # centro, raios, giro, altura
    (962, 446, 76, 46, 0.35, 40), (1056, 570, 46, 34, -0.4, 26), (1165, 372, 120, 72, 0.15, 54), (1330, 560, 90, 60, 0.6, 40),
    (1500, 300, 170, 96, -0.25, 64), (1010, 700, 40, 30, 0.2, 20)]
ESTRADAS = [
    [(488, 518), (488, 505), (486, 494), (473, 474), (447, 455), (425, 426), (405, 392), (371, 370), (346, 340), (331, 306), (300, 283), (277, 250), (251, 227),
     (229, 206), (213, 200), (200, 200)],
    [(488, 518), (501, 518), (513, 516), (527, 512), (547, 506), (567, 494), (590, 474), (611, 448), (639, 428), (667, 405), (688, 379), (717, 362), (739, 334),
     (763, 312), (786, 301), (800, 300)],
    [(488, 518), (475, 518), (462, 520), (449, 531), (438, 553), (420, 578), (411, 607), (391, 636), (371, 662), (357, 695), (334, 718), (322, 747), (306, 770),
     (300, 787), (300, 800)]]
TRIGO = [(655, 445, 62), (590, 425, 30)]


def castelo_perfil(px, pz):
    """morro do castelo: patio plano, tres lados de pedra a pique e a subida a leste. Devolve quanto do morro ha ali (0 a 1)"""
    dx, dz = px - CASTELO[0], pz - CASTELO[1]
    r = np.hypot(dx, dz) + fbm(px, pz, 26, 2, 41) * 5.0
    leste = ss(0.25, 0.9, dx / (np.hypot(dx, dz) + 1e-6))
    r0, r1 = 29.0, 47.0 + 52.0 * leste
    t = np.clip((r - r0) / (r1 - r0), 0, 1)
    return (1 - t) ** (1.25 + 0.25 * leste)


def macro():
    rd = np.minimum.reduce([polydist(p)[0] for p in ESTRADAS])
    col = np.clip(fbm(X, Z, 300, 2, 14) * 1.25 + 0.35, 0, 1.3) * 17 + fbm(X, Z, 120, 2, 15) * 3.4           # colinas, baixas perto das estradas
    col *= 0.16 + 0.84 * ss(14, 120, rd)
    pl = 5.6 + 1.7 * fbm(X, Z, 170, 2, 11) + 0.9 * fbm(X, Z, 58, 2, 12) + np.maximum(col, 0)
    leste = ss(840, 1000, X) * (1 - ss(1250, 1600, X) * 0.3)
    pl = pl + leste * (1.0 + 3.0 * fbm(X, Z, 330, 2, 13))
    # serras
    E = np.zeros(X.shape); wx = X + fbm(X, Z, 260, 3, 71) * 46; wz = Z + fbm(X, Z, 260, 3, 72) * 46
    for r in SERRAS:
        p = np.array(r, float)
        for a, b in zip(p[:-1], p[1:]):
            d = b[:2] - a[:2]; t = np.clip(((wx - a[0]) * d[0] + (wz - a[1]) * d[1]) / (d * d).sum(), 0, 1)
            D = np.hypot(wx - a[0] - d[0] * t, wz - a[1] - d[1] * t)
            E = np.maximum(E, (a[2] + (b[2] - a[2]) * t) * np.exp(-1.35 * (D / (a[3] + (b[3] - a[3]) * t)) ** 2))
    r = ridged(X + fbm(X, Z, 180, 2, 5) * 30, Z + fbm(X, Z, 180, 2, 6) * 30, 430, 5, 21)
    h = pl + E * (0.22 + 1.08 * r ** 1.15)
    h = erode(h, ss(8, 45, E), 26000, 80, 16, 3, 4.0, 0.30, 0.25)
    h = thermal(h, 1.35)
    # vale da trilha e campo de altitude
    p = np.array(VALE, float); D = np.full(X.shape, 1e9); F = np.zeros(X.shape); W = np.ones(X.shape)
    for a, b in zip(p[:-1], p[1:]):
        d = b[:2] - a[:2]; t = np.clip(((X - a[0]) * d[0] + (Z - a[1]) * d[1]) / (d * d).sum(), 0, 1)
        q = np.hypot(X - a[0] - d[0] * t, Z - a[1] - d[1] * t); w = a[3] + (b[3] - a[3]) * t
        k = (q - w) < (D - W); D = np.where(k, q, D); W = np.where(k, w, W); F = np.where(k, a[2] + (b[2] - a[2]) * t, F)
    k = 1 - ss(0, 62, D - W); fl = F + 1.6 * fbm(X, Z, 70, 3, 31) + np.clip(D / W, 0, 1) ** 2 * 3.0
    h = h * (1 - k) + np.minimum(h, fl) * k * 0.55 + fl * k * 0.45
    p = np.array([(236, 196, 9), (268, 178, 17), (300, 162, 21), (330, 146, 17), (352, 134, 8)], float); D = np.full(X.shape, 1e9); F = np.zeros(X.shape)
    for a, b in zip(p[:-1], p[1:]):
        d = b[:2] - a[:2]; t = np.clip(((X - a[0]) * d[0] + (Z - a[1]) * d[1]) / (d * d).sum(), 0, 1); q = np.hypot(X - a[0] - d[0] * t, Z - a[1] - d[1] * t)
        k = q < D; D = np.where(k, q, D); F = np.where(k, a[2] + (b[2] - a[2]) * t, F)
    h = h + F * np.exp(-(D / 24.0) ** 2) * (1 + 0.35 * fbm(X, Z, 40, 2, 33))
    # em volta do castelo, das vilas e do cemiterio
    d = np.hypot(X - CASTELO[0], Z - CASTELO[1]); k = 1 - ss(60, 130, d); h = h * (1 - k) + (6.6 + 0.35 * (h - 6.6)) * k
    for vx, vz in VILAS:
        d = np.hypot(X - vx, Z - vz); k = 1 - ss(28, 95, d); h = h * (1 - k) + (5.0 + 0.18 * (h - 5.0)) * k
    d = np.hypot(X - CEM[0], Z - CEM[1]); k = 1 - ss(26, 60, d); h = h * (1 - k) + 7.3 * k
    # vale do rio
    D, _ = polydist(RIO); k = (1 - ss(6, 70, D)) * (1 - ss(16, 40, np.maximum(0, h - pl))); alvo = 3.05 + 0.8 * fbm(X, Z, 50, 2, 51)
    h = h * (1 - k) + np.minimum(h, alvo) * k
    # sope das mesas
    for cx, cz, a, b, g, H in MESAS:
        u = (X - cx) * np.cos(g) + (Z - cz) * np.sin(g); v = -(X - cx) * np.sin(g) + (Z - cz) * np.cos(g)
        h = h + 0.30 * H * (1 - ss(0.62, 1.45, np.hypot(u / (a + 38), v / (b + 38))))
    # mar
    ce = 1 - 0.75 * np.exp(-((X - 300) / 150.0) ** 2)
    ce = ce * (1 - 0.8 * np.exp(-((X - 455) / 90.0) ** 2))
    coast = PchipInterpolator([p[0] for p in COSTA], [p[1] for p in COSTA])
    s = coast(X) + (fbm(X, Z * 0.6, 430, 3, 63) * 78 + fbm(X, Z, 95, 2, 61) * 13) * ce - Z                      # + = terra
    terra = ss(4, 85, s); beira = 2.0 + np.where(s > 0, 0.075 * s, 0.062 * s)
    h = np.where(s > 0, h * terra + np.minimum(beira, h) * (1 - terra), np.maximum(beira, -9.0 + 1.5 * fbm(X, Z, 200, 2, 62)))
    return h, E, s


def manchas(h, E, s):
    """mata, pinheiros e capim seco, 0 a 1"""
    rio, _ = polydist(RIO); vale, _ = polydist(VALE)
    norte = 1 - ss(60, 330, Z)
    f = 0.47 + 0.75 * fbm(X, Z, 105, 3, 81) + 0.10 * fbm(X, Z, 420, 2, 82)
    f += 0.17 * (1 - ss(-40, 190, X)) + 0.16 * norte                               # oeste e pe da serra: mata fechada
    f -= 0.30 * ss(840, 960, X)                                                   # campos do leste
    f -= 0.30 * (1 - ss(14, 60, rio))                                             # campina do rio
    f += 0.45 * np.exp(-(((X - 450) / 95) ** 2 + ((Z - 868) / 38) ** 2))            # mata em cima da falesia
    f += 0.28 * np.exp(-(((X - 290) / 70) ** 2 + ((Z - 128) / 45) ** 2))            # a trilha entre os pinheiros
    f -= 0.62 * np.exp(-(((X - 452) / 74) ** 2 + ((Z - 18) / 66) ** 2))             # campo de flores
    for x, z, r in TRIGO: f -= 0.8 * (1 - ss(r, r + 30, np.hypot(X - x, Z - z)))
    f -= 0.55 * (1 - ss(34, 78, np.hypot(X - CASTELO[0], Z - CASTELO[1])))
    for vx, vz in VILAS: f -= 0.35 * (1 - ss(25, 60, np.hypot(X - vx, Z - vz)))
    pm = np.zeros(X.shape)
    for cx, cz, a, b, g, H in MESAS:                                               # pinheiros no pe dos platos e em cima deles
        u = (X - cx) * np.cos(g) + (Z - cz) * np.sin(g); v = -(X - cx) * np.sin(g) + (Z - cz) * np.cos(g); q = np.hypot(u / a, v / b); D = (q - 1) * min(a, b)
        k = np.exp(-((D - 0.55 * H - 4) / (0.40 * H + 6)) ** 2); f += 0.62 * k + 0.22 * (q < 0.8); pm = np.maximum(pm, np.maximum(k, q < 0.9))
    par, _ = polydist([q[:2] for q in FALESIAS[3][0]]); lado = X < 548                                 # pinheiros em tufos no pe do paredao das flores
    k = np.exp(-((par - 34) / 20.0) ** 2) * lado; f += 0.85 * k * ss(-0.10, 0.25, fbm(X, Z, 42, 2, 88)); pm = np.maximum(pm, k)
    enc = np.exp(-(((X - 300) / 58) ** 2 + ((Z - 156) / 24) ** 2)); f += 0.25 * enc * ss(-0.2, 0.3, fbm(X, Z, 34, 2, 89)) - 0.25 * enc * ss(0.0, -0.3, fbm(X, Z, 34, 2, 89))
    gx = np.gradient(h, C, axis=0); gz = np.gradient(h, C, axis=1); inc = np.hypot(gx, gz)
    f -= 0.8 * ss(0.75, 1.15, inc) + 0.9 * ss(88, 135, h + 12 * fbm(X, Z, 90, 2, 83)) + 1.0 * (1 - ss(6, 26, s))
    p = np.maximum(norte + 0.18 * fbm(X, Z, 130, 2, 84), ss(18, 40, h)) + 0.42 * (1 - ss(-60, 160, X)) + 0.15 * ss(900, 1000, X) + 0.22 * fbm(X, Z, 160, 2, 85)
    p = np.maximum(p, pm * 1.1) - 0.75 * enc
    d = 0.24 + 0.35 * fbm(X, Z, 190, 3, 86) + 0.30 * ss(820, 980, X) - 0.22 * norte + 0.35 * (1 - ss(20, 90, s))
    for x, z, r in TRIGO: d += 0.4 * (1 - ss(r, r + 40, np.hypot(X - x, Z - z)))
    d -= 0.25 * (1 - ss(10, 60, rio))
    return [np.clip(a, 0, 1) for a in (f, p, d)]


def mesa_linha(m):
    cx, cz, a, b, g, H = m; pts = []; n = 14
    rng = np.random.RandomState(int(cx))
    for k in range(n):
        t = -2 * np.pi * k / n; q = 1 + rng.uniform(-0.17, 0.17); u, v = a * np.cos(t) * q, b * np.sin(t) * q
        pts.append((cx + u * np.cos(g) - v * np.sin(g), cz + u * np.sin(g) + v * np.cos(g), H * rng.uniform(0.86, 1.06)))
    return pts


def tabela(f, tipo, nome, v, cols=20):
    v = np.asarray(v).ravel()
    f.write("const %s %s[%d] = {\n" % (tipo, nome, len(v)))
    for i in range(0, len(v), cols): f.write(",".join("%d" % q for q in v[i:i + cols]) + ",\n")
    f.write("};\n")


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src", "mapa_data.c")
    h, E, s = macro()
    mata, pin, seco = manchas(h, E, s)
    enc = lambda v: np.clip(np.floor((v + 16.0) * 64.0 + 0.5), 0, 65535).astype(int)
    i0 = int((-128 - ORG) / C); i1 = i0 + 161
    linhas = [(spline([p + (0,) if len(p) < 3 else p for p in RIO], 6.0), 0, 0.0)]
    for p, alc in FALESIAS: linhas.append((spline(p, 7.0), 0, alc))
    for m in MESAS: linhas.append((spline(mesa_linha(m), 8.0, True), 1, 0.0))
    with open(out, "w") as f:
        f.write("/* gerado por tools/build_mapa.py */\n#include \"mapa.h\"\n")
        tabela(f, "unsigned short", "mapa_h16", enc(h[::2, ::2]))
        tabela(f, "unsigned short", "mapa_h8", enc(h[i0:i1, i0:i1]))
        for nome, v in (("mapa_mata", mata), ("mapa_pinho", pin), ("mapa_seco", seco)): tabela(f, "unsigned char", nome, np.round(v[::4, ::4] * 255).astype(int), 32)
        f.write("/* x, z e meia largura (rio) ou altura (falesias) */\nconst float mapa_pts[][3] = {\n")
        for p, _, _ in linhas:
            for q in p: f.write("{%.1ff,%.1ff,%.2ff}," % tuple(q[:3]))
            f.write("\n")
        f.write("};\nconst MapaLinha mapa_linhas[] = {\n"); k = 0
        for p, fe, alc in linhas: f.write("{%d,%d,%d,%.1ff},\n" % (k, len(p), fe, alc)); k += len(p)
        f.write("};\nconst int mapa_nlinhas = %d;\n" % len(linhas))
    if len(sys.argv) > 2: np.savez(sys.argv[2], h=h, E=E, s=s, mata=mata, pin=pin, seco=seco)
    print("mapa: %.0f a %.0f m, %d pontos de linha, %d KB" % (h.min(), h.max(), k, (257 * 257 * 2 + 161 * 161 * 2 + 3 * 129 * 129 + k * 12) // 1024))


if __name__ == "__main__":
    main()
