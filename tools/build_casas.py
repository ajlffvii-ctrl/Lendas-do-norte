"""Casas nordicas e taverna, feitas aqui (geometria propria): toras com encaixe nos cantos, tabuas com mata-juntas, telhado de
taubilhas em fileiras, alicerce de pedras soltas, portal e oitao entalhados, janelas que acendem a noite.

A luz e assada por vertice (raios contra o proprio modelo): claridade do ceu, sombra do beiral, juntas escuras, barro no pe da
parede. No jogo custa o mesmo que uma cor chapada.
"""
import os
import sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_props as bp      # noqa: E402
from geo import BVH           # noqa: E402

TX, GAIN = bp.TX, bp.GAIN


def V(*a):
    return np.array(a if len(a) > 1 else a[0], float)


def unit(v):
    v = np.asarray(v, float)
    return v / max(np.linalg.norm(v), 1e-12)


def g(name):
    return np.ones(3) * GAIN[name]


MAT = {
    "wood": (TX["TX_KWOOD"], g("kwood")),
    "nord": (TX["TX_NORDICO"], g("nordico")),
    "stone": (TX["TX_MASONRY"], V(bp.mean_col("masonry"))),
    "slab": (TX["TX_KROCK"], g("krock")),
    "dirt": (TX["TX_DIRT"], V(92, 70, 48)),
    "bark": (TX["TX_BARK"], V(120, 104, 86)),
    "plaster": (TX["TX_SAND"], V(206, 190, 158)),
    "tuft": (TX["TX_TUFT"], g("tuft")),
    "flower": (TX["TX_FLOWERS"], g("flowers")),
    "ivy": (TX["TX_IVY"], g("ivy")),
    "flat": (0, np.ones(3)),
}
CUT = {"tuft", "flower", "ivy"}          # recortadas: nao fazem sombra
LIGHT, DARK = (0.004, 0.306), (0.322, 0.612)          # faixas da folha de madeira (v)
GRAIN = [(0.672, 0.632, 0.818, 0.772), (0.842, 0.632, 0.985, 0.772)]     # topo das toras
WU = 0.45                                 # madeira: 1 m = 0,45 da folha
IRON = V(44, 42, 44)


class M:
    def __init__(self, seed=1):
        self.P, self.UV, self.T, self.C, self.N, self.cast = [], [], [], [], [], []
        self.r = np.random.RandomState(seed)
        self.glow = []                    # vidro e lampioes: (P, cor), acendem a noite
        self.lamps = []                   # luzes: (x, y, z)
        self.wins = []                    # janelas: (centro, normal, largura)
        self.chim = []
        self.Q = []                       # primeiro triangulo de cada quadrilatero (a diagonal se escolhe depois da luz)
        self.musgo = 1.0                  # quanto o musgo sobe nas pedras
        self.X = None                     # (matriz 3x3, deslocamento) aplicada ao que for desenhado

    def xf(self, p):
        p = np.asarray(p, float)
        return p if self.X is None else p @ self.X[0].T + self.X[1]

    def tri(self, p, uv, mat, tint=(1, 1, 1), nrm=None, cast=True):
        tx, base = MAT[mat]
        p = self.xf(p)
        n = np.cross(p[1] - p[0], p[2] - p[0])
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            return
        c = np.asarray(tint, float)
        c = np.broadcast_to(c, (3, 3)) if c.ndim == 1 else c
        self.P.append(p); self.UV.append(np.asarray(uv, float)); self.T.append(tx); self.C.append(base * c)
        if nrm is not None:
            nrm = np.asarray(nrm, float) if self.X is None else np.asarray(nrm, float) @ self.X[0].T
        self.N.append(np.broadcast_to(n / ln, (3, 3)) if nrm is None else nrm)
        self.cast.append(cast and mat not in CUT)

    def quad(self, a, b, c, d, ua, ub, uc, ud, mat, tint=(1, 1, 1), nu=1, nv=1, nrm=None, cast=True, fn=None):
        P = [np.asarray(x, float) for x in (a, b, c, d)]
        U = [np.asarray(x, float) for x in (ua, ub, uc, ud)]
        t = np.asarray(tint, float)
        K = [t] * 4 if t.ndim == 1 else list(t)
        N = None if nrm is None else [np.asarray(x, float) for x in nrm]
        bil = lambda A, s, q: (A[0] * (1 - s) + A[1] * s) * (1 - q) + (A[3] * (1 - s) + A[2] * s) * q
        for i in range(nu):
            for j in range(nv):
                cs = [(i / nu, j / nv), ((i + 1) / nu, j / nv), ((i + 1) / nu, (j + 1) / nv), (i / nu, (j + 1) / nv)]
                p = [bil(P, *q) for q in cs]; u = [bil(U, *q) for q in cs]; k = [bil(K, *q) for q in cs]
                if fn is not None:
                    k = [kk * fn(pp) for kk, pp in zip(k, p)]
                n = [unit(bil(N, *q)) for q in cs] if N else None
                t0 = len(self.P)
                for e in ((0, 1, 2), (0, 2, 3)):
                    self.tri([p[w] for w in e], [u[w] for w in e], mat, [k[w] for w in e],
                             None if n is None else [n[w] for w in e], cast)
                if len(self.P) == t0 + 2:
                    self.Q.append(t0)

    def ntris(self):
        return len(self.P)


def strip_uv(m, strip, w, scale=WU):
    """pedaco da faixa de madeira com o veio no tamanho certo para uma peca de largura w"""
    s0, s1 = strip
    span = min(w * scale, s1 - s0)
    v0 = s0 + m.r.rand() * (s1 - s0 - span)
    return m.r.rand(), v0, v0 + span


def beam(m, a, b, w, h, up=(0, 1, 0), strip=DARK, tint=(1, 1, 1), caps=(1, 1), seg=None, faces="sSuU", w1=None, h1=None,
         mat="wood", cast=True):
    """viga de a ate b; w na horizontal, h na direcao de up. faces: s S (lados), u (cima), U (baixo)"""
    a, b = V(a), V(b)
    d = b - a
    L = np.linalg.norm(d)
    f = d / L
    up = V(up)
    if abs(f @ up) > 0.97:
        up = V(0, 0, 1) if abs(f[2]) < 0.9 else V(1, 0, 0)
    s = unit(np.cross(f, up))
    u = np.cross(s, f)
    w1 = w if w1 is None else w1
    h1 = h if h1 is None else h1
    seg = seg or max(1, int(round(L / 1.4)))
    p = lambda end, i, j: (a + s * w / 2 * i + u * h / 2 * j) if end == 0 else (b + s * w1 / 2 * i + u * h1 / 2 * j)
    for k, (c, width) in {"s": (((0, 1, -1), (1, 1, -1), (1, 1, 1), (0, 1, 1)), h), "S": (((1, -1, -1), (0, -1, -1), (0, -1, 1), (1, -1, 1)), h),
                          "u": (((0, 1, 1), (1, 1, 1), (1, -1, 1), (0, -1, 1)), w), "U": (((0, -1, -1), (1, -1, -1), (1, 1, -1), (0, 1, -1)), w)}.items():
        if k not in faces:
            continue
        u0, v0, v1 = strip_uv(m, strip, width)
        q = [p(*x) for x in c]
        ul = [u0 + (L * WU if x[0] else 0.0) for x in c]
        m.quad(q[0], q[1], q[2], q[3], (ul[0], v0), (ul[1], v0), (ul[2], v1), (ul[3], v1), mat, tint, nu=seg, cast=cast)
    big = min(w, h) > 0.13
    for end, on in enumerate(caps):
        if not on:
            continue
        g0 = GRAIN[m.r.randint(2)] if big else (0.0, DARK[0] + 0.02, 0.06, DARK[0] + 0.1)
        uv = [(g0[0], g0[1]), (g0[2], g0[1]), (g0[2], g0[3]), (g0[0], g0[3])]
        ct = np.asarray(tint) * (0.95 if big else 0.8)
        if end == 0:
            m.quad(p(0, -1, -1), p(0, 1, -1), p(0, 1, 1), p(0, -1, 1), *uv, mat, ct, cast=cast)
        else:
            m.quad(p(1, 1, -1), p(1, -1, -1), p(1, -1, 1), p(1, 1, 1), *uv, mat, ct, cast=cast)


def flat_box(m, c, ax, half, color, faces="xXyYzZ", mat="flat", uvs=0.5, tint=None, jit=0.0):
    """caixa girada: c centro, ax = 3 eixos, half = meias medidas"""
    c = V(c); ax = [unit(a) for a in ax]
    K = {}
    for i in (-1, 1):
        for j in (-1, 1):
            for k in (-1, 1):
                K[i, j, k] = c + ax[0] * half[0] * i + ax[1] * half[1] * j + ax[2] * half[2] * k + (m.r.uniform(-jit, jit, 3) if jit else 0)
    F = {"x": ((1, -1, 1), (1, -1, -1), (1, 1, -1), (1, 1, 1)), "X": ((-1, -1, -1), (-1, -1, 1), (-1, 1, 1), (-1, 1, -1)),
         "z": ((-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)), "Z": ((1, -1, -1), (-1, -1, -1), (-1, 1, -1), (1, 1, -1)),
         "y": ((-1, 1, 1), (1, 1, 1), (1, 1, -1), (-1, 1, -1)), "Y": ((-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1))}
    dims = {"x": (2, 1), "X": (2, 1), "z": (0, 1), "Z": (0, 1), "y": (0, 2), "Y": (0, 2)}
    o = m.r.rand(2)
    left = np.cross(ax[0], ax[1]) @ ax[2] < 0
    for f in faces:
        q = [K[e] for e in F[f]]
        i, j = dims[f]
        wu, wv = half[i] * 2 * uvs, half[j] * 2 * uvs
        uv = [(o[0], o[1] + wv), (o[0] + wu, o[1] + wv), (o[0] + wu, o[1]), (o[0], o[1])]
        if left:
            q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
        m.quad(q[0], q[1], q[2], q[3], *uv, mat, color if tint is None else tint)


def stone(m, c, size, yaw=0.0, jit=0.02, faces="xXzZy", tone=None):
    """pedra solta do alicerce: um bloco torto, um tom para cada uma"""
    s, k = np.sin(yaw), np.cos(yaw)
    t = tone if tone is not None else m.r.uniform(0.78, 1.2)
    hue = m.r.rand()
    col = V(1.0, 0.98, 0.95) if hue < 0.5 else V(1.02, 0.96, 0.86) if hue < 0.8 else V(0.92, 0.97, 1.0)
    flat_box(m, c, ((k, 0, -s), (0, 1, 0), (s, 0, k)), (size[0] / 2, size[1] / 2, size[2] / 2), None, faces, "stone", 0.55, col * t, jit)


def log_wall(m, A, B, out, y0, n, p, holes=(), ext=0.24, tint=(1, 1, 1), half=0.0, seg=1.3, bulge=0.27, top=None):
    """parede de toras: A, B (x, z) na linha da parede; out (x, z) para fora; as pontas passam do canto (encaixe)"""
    A, B, o = V(A[0], 0, A[1]), V(B[0], 0, B[1]), V(out[0], 0, out[1])
    L = np.linalg.norm(B - A)
    d = (B - A) / L
    flip = np.cross(d, V(0, 1, 0)) @ o < 0          # sentido dos triangulos
    for i in range(n):
        yb = y0 + i * p + half
        yt = yb + p
        yc = (yb + yt) / 2
        iv = [(-ext + m.r.uniform(-0.03, 0.03) if ext else 0.0, L + (ext + m.r.uniform(-0.03, 0.03) if ext else 0.0))]
        for s0, s1, h0, h1 in holes:
            if h0 < yc < h1:
                nv = []
                for a, b in iv:
                    if s1 <= a or s0 >= b:
                        nv.append((a, b)); continue
                    if s0 - a > 0.05:
                        nv.append((a, s0))
                    if b - s1 > 0.05:
                        nv.append((s1, b))
                iv = nv
        k = m.r.uniform(0.84, 1.14)
        tn = np.asarray(tint) * k * np.array([1, 1 + m.r.uniform(-0.03, 0.03), 1 + m.r.uniform(-0.05, 0.05)])
        u0 = m.r.rand()
        prof = [(0.0, yb, 0.305), (bulge * p, yb + 0.24 * p, 0.235), (bulge * p, yb + 0.76 * p, 0.075), (0.0, yt, 0.005)]
        nr = [(0.45, -0.89), (0.90, -0.42), (0.90, 0.42), (0.45, 0.89)]
        for a, b in iv:
            ns = max(1, int(round((b - a) / seg)))
            for q in range(3):
                (o0, h0, v0), (o1, h1, v1) = prof[q], prof[q + 1]
                P = lambda s, oo, h: A + d * s + o * oo + V(0, h, 0)
                n0 = o * nr[q][0] + V(0, nr[q][1], 0); n1 = o * nr[q + 1][0] + V(0, nr[q + 1][1], 0)
                pa, pb, pc, pd = P(a, o0, h0), P(b, o0, h0), P(b, o1, h1), P(a, o1, h1)
                ua, ub = (u0 + a * WU, v0), (u0 + b * WU, v0)
                uc, ud = (u0 + b * WU, v1), (u0 + a * WU, v1)
                if not flip:
                    m.quad(pa, pb, pc, pd, ua, ub, uc, ud, "wood", tn, nu=ns, nrm=(n0, n0, n1, n1))
                else:
                    m.quad(pb, pa, pd, pc, ub, ua, ud, uc, "wood", tn, nu=ns, nrm=(n0, n0, n1, n1))
            # pontas que passam do canto: lado de dentro e topo com os aneis da madeira
            for end, s in ((0, a), (1, b)):
                if not ext or not (s < -0.05 or s > L + 0.05):
                    continue
                sc = 0.0 if end == 0 else L
                P = lambda ss, oo, h: A + d * ss + o * oo + V(0, h, 0)
                bi = -bulge * p
                for (o0, h0, v0), (o1, h1, v1) in (((bi, yb + 0.12 * p, 0.28), (bi, yt - 0.12 * p, 0.03)),):
                    s0, s1 = (s, sc) if end == 0 else (sc, s)
                    q = [P(s1, o0, h0), P(s0, o0, h0), P(s0, o1, h1), P(s1, o1, h1)]
                    uv = [(u0 + s1 * WU, v0), (u0 + s0 * WU, v0), (u0 + s0 * WU, v1), (u0 + s1 * WU, v1)]
                    if flip:
                        q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
                    m.quad(*q, *uv, "wood", tn * 0.9)
                ring = [(bi, yt - 0.12 * p), (bi, yb + 0.12 * p)] + [(q0, h) for q0, h, _ in prof]
                gr = GRAIN[m.r.randint(2)]
                cx, cy = (gr[0] + gr[2]) / 2, (gr[1] + gr[3]) / 2
                uvr = [(cx + (oo / p) * (gr[2] - gr[0]) * 0.95, cy - ((h - yc) / p) * (gr[3] - gr[1]) * 0.95) for oo, h in ring]
                pr = [P(s, oo, h) for oo, h in ring]
                for q in range(1, 5):
                    if (end == 0) != flip:
                        e = (0, q, q + 1)
                    else:
                        e = (0, q + 1, q)
                    m.tri([pr[w] for w in e], [uvr[w] for w in e], "wood", V(0.84, 0.78, 0.70) * k * (np.mean(tint) * 0.70 if np.mean(tint) > 1.3 else 1))


def plank_wall(m, A, B, out, ylo, yhi, w=0.3, holes=(), tint=(1, 1, 1), strip=LIGHT, nv=3, batten=True, bt=None, apex=None, off=0.0, sombra=True):
    """tabuas verticais com mata-juntas. yhi: numero ou funcao de s (oitao); apex: s do bico do oitao; sombra: as mata-juntas escurecem as tabuas"""
    A, B, o = V(A[0], 0, A[1]), V(B[0], 0, B[1]), V(out[0], 0, out[1])
    L = np.linalg.norm(B - A)
    d = (B - A) / L
    flip = np.cross(d, V(0, 1, 0)) @ o < 0
    n = max(1, int(round(L / w)))
    gs = list(np.linspace(0, L, n + 1))
    if apex is not None and min(abs(x - apex) for x in gs) > 1e-6:
        gs = sorted(gs + [apex])
    top = yhi if callable(yhi) else (lambda s: yhi)
    bt = np.asarray(tint) * 0.8 if bt is None else bt
    P = lambda s, h, oo=0.0: A + d * s + o * (oo + off) + V(0, h, 0)

    def face(s0, s1, h0, h1a, h1b, oo, uv, tn, seg, cast=True):
        q = [P(s0, h0, oo), P(s1, h0, oo), P(s1, h1b, oo), P(s0, h1a, oo)]
        if flip:
            q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
        m.quad(*q, *uv, "wood", tn, nv=seg, cast=cast)
    for i in range(len(gs) - 1):
        s0, s1 = gs[i], gs[i + 1]
        sc = (s0 + s1) / 2
        k = m.r.uniform(0.82, 1.14)
        u0 = m.r.rand()
        segs, y = [], ylo
        for a, b, h0, h1 in sorted(holes, key=lambda x: x[2]):
            if a < sc < b:
                if h0 > y + 0.02:
                    segs.append((y, h0, h0))
                y = h1
        if y < max(top(s0), top(s1)) - 0.01:
            segs.append((y, max(y, top(s0)), max(y, top(s1))))
        for h0, ha, hb in segs:
            uv = [(u0 + h0 * WU, strip[0]), (u0 + h0 * WU, strip[1]), (u0 + hb * WU, strip[1]), (u0 + ha * WU, strip[0])]
            sg = max(1, int(round(nv * (max(ha, hb) - h0) / 2.3)))
            face(s0, s1, h0, ha, hb, 0.0, uv, np.asarray(tint) * k, sg)
        if batten and i > 0:
            for h0, ha, hb in segs:
                hh = min(top(s0), ha) if len(segs) == 1 else ha
                v0 = DARK[0] + 0.05 + 0.15 * m.r.rand()
                uv = [(u0 + h0 * WU, v0), (u0 + h0 * WU, v0 + 0.035), (u0 + hh * WU, v0 + 0.035), (u0 + hh * WU, v0)]
                face(s0 - 0.035, s0 + 0.035, h0, hh, hh, 0.035, uv, bt * m.r.uniform(0.9, 1.15), max(1, sg - 1), sombra)


def carve(m, a, b, out, w, th, tint=(1, 1, 1), back=True, ends=True, up=None, seg=None):
    """tabua com a tranca entalhada na face de fora; de a ate b (meio da tabua)"""
    a, b, o = V(a), V(b), unit(out)
    L = np.linalg.norm(b - a)
    f = (b - a) / L
    s = unit(np.cross(o, f))                      # largura
    seg = seg or max(1, int(round(L / 1.2)))
    F = lambda e, i, j: (a if e == 0 else b) + s * w / 2 * i + o * th / 2 * j
    u0 = m.r.rand()
    u1 = u0 + L / (4 * w)
    e0, e1 = 0.757, 0.993
    m.quad(F(0, -1, 1), F(1, -1, 1), F(1, 1, 1), F(0, 1, 1), (u0, e1), (u1, e1), (u1, e0), (u0, e0), "nord", tint, nu=seg)
    dk = np.asarray(tint) * 0.75
    uu, v0, v1 = strip_uv(m, DARK, w)
    if back:
        m.quad(F(1, -1, -1), F(0, -1, -1), F(0, 1, -1), F(1, 1, -1), (uu + L * WU, v0), (uu, v0), (uu, v1), (uu + L * WU, v1), "wood", dk, nu=seg)
    uu, v0, v1 = strip_uv(m, DARK, th)
    m.quad(F(0, 1, 1), F(1, 1, 1), F(1, 1, -1), F(0, 1, -1), (uu, v0), (uu + L * WU, v0), (uu + L * WU, v1), (uu, v1), "wood", dk * 1.15, nu=seg)
    m.quad(F(0, -1, -1), F(1, -1, -1), F(1, -1, 1), F(0, -1, 1), (uu, v0), (uu + L * WU, v0), (uu + L * WU, v1), (uu, v1), "wood", dk, nu=seg)
    if ends:
        m.quad(F(0, 1, 1), F(0, 1, -1), F(0, -1, -1), F(0, -1, 1), (0, v0), (0.03, v0), (0.03, v0 + 0.1), (0, v0 + 0.1), "wood", dk)
        m.quad(F(1, 1, -1), F(1, 1, 1), F(1, -1, 1), F(1, -1, -1), (0, v0), (0.03, v0), (0.03, v0 + 0.1), (0, v0 + 0.1), "wood", dk)


def earclip(pts):
    """triangula um poligono simples (sentido anti-horario)"""
    idx = list(range(len(pts)))
    P = np.asarray(pts, float)
    out = []
    area = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    guard = 0
    while len(idx) > 3 and guard < 1000:
        guard += 1
        best = None
        for k in range(len(idx)):
            i, j, l = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            if area(P[i], P[j], P[l]) <= 1e-12:
                continue
            if any(area(P[i], P[j], P[q]) >= 0 and area(P[j], P[l], P[q]) >= 0 and area(P[l], P[i], P[q]) >= 0
                   for q in idx if q not in (i, j, l)):
                continue
            e = [np.linalg.norm(P[i] - P[j]), np.linalg.norm(P[j] - P[l]), np.linalg.norm(P[l] - P[i])]
            sc = area(P[i], P[j], P[l]) / (max(e) ** 2)
            if best is None or sc > best[0]:
                best = (sc, k, (i, j, l))
        if best is None:
            break
        out.append(best[2]); idx.pop(best[1])
    out.append(tuple(idx))
    return out


def inset(pts, r):
    P = np.asarray(pts, float)
    n = len(P)
    out = []
    for i in range(n):
        e0, e1 = unit(P[i] - P[i - 1]), unit(P[(i + 1) % n] - P[i])
        n0, n1 = V(-e0[1], e0[0]), V(-e1[1], e1[0])
        b = unit(n0 + n1)
        out.append(P[i] + b * min(r / max(b @ n0, 0.45), r * 1.8))
    return np.array(out)


def extrude(m, pts, O, ex, ey, th, tint=(1, 1, 1), mat="wood", bevel=0.0, uvs=0.9, vbase=0.40, edge=1.25, back=True):
    """recorte de tabua grossa: pts (x, y) anti-horario no plano ex, ey"""
    O, ex, ey = V(O), unit(ex), unit(ey)
    ez = np.cross(ex, ey)
    P = np.asarray(pts, float)
    I = inset(P, bevel) if bevel else P
    T = earclip(I if bevel else P)
    W = lambda p, z: O + ex * p[0] + ey * p[1] + ez * z
    vb = lambda p: DARK[0] + 0.02 + (np.abs(((p[0] - p[1] * 0.35) * uvs * 0.5) % 0.5 - 0.25) * 2) * 0.26     # espelhado: nao sai da faixa
    uv = lambda p: (p[1] * uvs * 0.6, vb(p))
    zf = th / 2
    for t in T:
        m.tri([W(I[i], zf) for i in t], [uv(I[i]) for i in t], mat, tint)
        if back:
            m.tri([W(I[i], -zf) for i in t[::-1]], [uv(I[i]) for i in t[::-1]], mat, tint)
    n = len(P)
    et = np.asarray(tint) * edge
    for i in range(n):
        j = (i + 1) % n
        if bevel:
            m.quad(W(P[i], 0), W(P[j], 0), W(I[j], zf), W(I[i], zf), uv(P[i]), uv(P[j]), uv(I[j]), uv(I[i]), mat, et)
            m.quad(W(I[i], -zf), W(I[j], -zf), W(P[j], 0), W(P[i], 0), uv(I[i]), uv(I[j]), uv(P[j]), uv(P[i]), mat, et)
        else:
            m.quad(W(P[i], -zf), W(P[j], -zf), W(P[j], zf), W(P[i], zf), uv(P[i]), uv(P[j]), uv(P[j]), uv(P[i]), mat, et)


# cabeca de dragao das igrejas de madeira da Noruega (x para a frente, y para cima)
DRAGON = [(-0.12, 0.0), (0.12, 0.0), (0.15, 0.20), (0.12, 0.38), (0.20, 0.47), (0.36, 0.45), (0.52, 0.36), (0.55, 0.42), (0.44, 0.52),
          (0.36, 0.57), (0.50, 0.58), (0.63, 0.55), (0.66, 0.64), (0.56, 0.72), (0.40, 0.76), (0.30, 0.84), (0.34, 1.00), (0.18, 0.90),
          (0.06, 0.98), (0.04, 0.82), (-0.12, 0.84), (-0.06, 0.66), (-0.21, 0.60), (-0.10, 0.46), (-0.22, 0.36), (-0.11, 0.24)]


# a mesma cabeca com menos pontas (as pequenas e as de longe)
DRAGON2 = [(-0.12, 0.0), (0.12, 0.0), (0.13, 0.36), (0.22, 0.46), (0.53, 0.37), (0.36, 0.57), (0.64, 0.56), (0.58, 0.72), (0.32, 0.82),
           (0.34, 1.00), (0.05, 0.86), (-0.10, 0.80), (-0.20, 0.58), (-0.12, 0.40), (-0.20, 0.30)]


def dragon(m, O, fwd, s=1.0, th=0.15, tint=(1, 1, 1), lean=0.0, small=False):
    f = unit(fwd)
    c, sn = np.cos(lean), np.sin(lean)
    ex, ey = f * c - V(0, 1, 0) * sn, V(0, 1, 0) * c + f * sn
    pts = [(x * s, y * s) for x, y in (DRAGON2 if small else DRAGON)]
    extrude(m, pts, O, ex, ey, th, tint, bevel=0.0 if small == 2 else 0.035 * s)
    # olho
    side = np.cross(ex, ey)
    for z in (1, -1):
        c0 = V(O) + ex * 0.40 * s + ey * 0.67 * s + side * z * (th / 2 + 0.004)
        r = 0.028 * s
        q = [c0 - ex * r - ey * r, c0 + ex * r - ey * r, c0 + ex * r + ey * r, c0 - ex * r + ey * r]
        if z < 0:
            q = q[::-1]
        m.quad(*q, (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(24, 16, 12), cast=False)


def shingles(m, prof, x0, x1, side, tint=(1, 1, 1), space=0.34, h=0.45, seg=1.5, moss=0.5, sag=0.0, lift=0.05):
    """telhado de taubilhas: uma fita por fileira, com a ponta levantada; prof(t) -> (z, y), t = 0 no beiral e 1 na cumeeira.
    side +1 = agua da frente. sag: barriga da cumeeira"""
    ts = np.linspace(0, 1, 65)
    pl = np.array([prof(t) for t in ts])
    ln = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pl, axis=0), axis=1))]
    at = lambda s: np.array([np.interp(s, ln, pl[:, 0]), np.interp(s, ln, pl[:, 1])])
    L = ln[-1]
    rows = int(np.ceil(L / space))
    space = L / rows
    ns = max(1, int(round((x1 - x0) / seg)))
    xm, xh = (x0 + x1) / 2, (x1 - x0) / 2
    for i in range(rows):
        s0, s1 = i * space, min(i * space + h, L)
        a, b = at(s0), at(s1)
        t = unit(b - a)
        nn = V(-t[1], t[0]) if t[0] > 0 else V(t[1], -t[0])
        nn = nn if nn[1] > 0 else -nn
        lo, hi = a + nn * (lift + m.r.uniform(0, 0.015)) - t * 0.02, b + nn * 0.008
        r = (i * 2 + m.r.randint(2)) % 3
        v0, v1 = r / 4.0 + 0.005, (r + 1) / 4.0 - 0.005
        if s1 - s0 < h - 1e-6:
            v0 = v1 - (v1 - v0) * (s1 - s0) / h
        u0 = m.r.rand()
        xa, xb = x0 + m.r.uniform(-0.02, 0.02), x1 + m.r.uniform(-0.02, 0.02)
        for j in range(ns):
            xs = [xa + (xb - xa) * e / ns for e in (j, j + 1)]
            dy = [-sag * (1 - ((x - xm) / xh) ** 2) for x in xs]
            pts = [V(xs[0], lo[1] + dy[0], lo[0] * side), V(xs[1], lo[1] + dy[1], lo[0] * side),
                   V(xs[1], hi[1] + dy[1], hi[0] * side), V(xs[0], hi[1] + dy[0], hi[0] * side)]
            k = m.r.uniform(0.88, 1.10)
            mk = np.clip(m.r.normal(0.15, 0.35), 0, 1) * moss * (1.0 - 0.6 * i / rows)
            tn = np.asarray(tint) * k * (1 - mk) + V(0.72, 0.98, 0.50) * k * mk
            uv = [(u0 + xs[0] / 1.6, v1), (u0 + xs[1] / 1.6, v1), (u0 + xs[1] / 1.6, v0), (u0 + xs[0] / 1.6, v0)]
            if side < 0:
                pts = [pts[1], pts[0], pts[3], pts[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*pts, *uv, "nord", tn)


def soffit(m, prof, x0, x1, side, tint, nu=4, nv=2, drop=0.05, sag=0.0, back=False):
    """forro visto por baixo do beiral, com a mesma barriga das taubilhas. back: face escura por cima dele (a VU1 nao esconde as
    faces de tras, entao ela tem de ficar entre o forro e as taubilhas: por baixo, taparia o forro)"""
    xm, xh = (x0 + x1) / 2, (x1 - x0) / 2
    dy = lambda x: -sag * (1 - ((x - xm) / xh) ** 2)
    for j in range(nv):
        a, b = V(prof(j / nv)), V(prof((j + 1) / nv))
        for e in range(nu):
            xa, xb = x0 + (x1 - x0) * e / nu, x0 + (x1 - x0) * (e + 1) / nu
            q = [V(xb, a[1] - drop + dy(xb), a[0] * side), V(xa, a[1] - drop + dy(xa), a[0] * side),
                 V(xa, b[1] - drop + dy(xa), b[0] * side), V(xb, b[1] - drop + dy(xb), b[0] * side)]
            uv = [(xb * WU, 0.004), (xa * WU, 0.004), (xa * WU, 0.3), (xb * WU, 0.3)]
            if side < 0:
                q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*q, *uv, "wood", tint, cast=False)
            if back:
                q = [p + V(0, 0.018, 0) for p in (q[1], q[0], q[3], q[2])]
                m.quad(*q, uv[1], uv[0], uv[3], uv[2], "wood", V(0.34, 0.33, 0.34), cast=False)


VIDRO = V(34, 42, 50)                     # vidro apagado


def window(m, c, d, out, w, h, tint=(1, 1, 1), panes=(2, 3), shutters=(0.15, 0.15), st=None, depth=0.13, carved=False, rec=0.0):
    """janela: c = centro na linha da parede, d = direcao da parede (para a direita de quem olha de fora), out = para fora"""
    c, d, o, u = V(c), unit(d), unit(out), V(0, 1, 0)
    P = lambda x, y, z: c + d * x + u * y + o * z
    fw = 0.11
    m.wins.append((m.xf(c), m.xf(c + o) - m.xf(c), w * h))
    # vidro: mais claro no meio (luz de dentro)
    for i in range(2):
        for j in range(2):
            W_, H_ = w + 0.08, h + 0.08
            x0, x1 = -W_ / 2 + W_ / 2 * i, -W_ / 2 + W_ / 2 * (i + 1)
            y0, y1 = -H_ / 2 + H_ / 2 * j, -H_ / 2 + H_ / 2 * (j + 1)
            q = [P(x0, y0, rec), P(x1, y0, rec), P(x1, y1, rec), P(x0, y1, rec)]
            k = [0.62 + 0.38 * (1 - min(1, np.hypot(x / w * 1.7, (y + 0.12 * h) / h * 1.7))) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
            m.glow.append((m.xf(q), k))
    # caixilhos
    bt = np.asarray(tint) * 0.62
    for i in range(1, panes[0]):
        x = -w / 2 + w * i / panes[0]
        q = [P(x - 0.02, -h / 2, rec + 0.03), P(x + 0.02, -h / 2, rec + 0.03), P(x + 0.02, h / 2, rec + 0.03), P(x - 0.02, h / 2, rec + 0.03)]
        m.quad(*q, (0, .4), (0, .42), (.4, .42), (.4, .4), "wood", bt)
    for j in range(1, panes[1]):
        y = -h / 2 + h * j / panes[1]
        q = [P(-w / 2, y - 0.018, rec + 0.028), P(w / 2, y - 0.018, rec + 0.028), P(w / 2, y + 0.018, rec + 0.028), P(-w / 2, y + 0.018, rec + 0.028)]
        m.quad(*q, (0, .4), (.4, .4), (.4, .42), (0, .42), "wood", bt)
    # batentes, verga e peitoril
    for s in (-1, 1):
        beam(m, P(s * (w / 2 + fw / 2), -h / 2 - 0.02, depth / 2 - 0.03), P(s * (w / 2 + fw / 2), h / 2 + 0.02, depth / 2 - 0.03), fw, depth, up=o, tint=tint, caps=(0, 0), seg=1)
    beam(m, P(-w / 2 - 0.2, h / 2 + 0.08, depth / 2 - 0.02), P(w / 2 + 0.2, h / 2 + 0.08, depth / 2 - 0.02), depth + 0.04, 0.15, tint=np.asarray(tint) * 1.08, seg=1)
    beam(m, P(-w / 2 - 0.17, -h / 2 - 0.06, depth / 2 + 0.01), P(w / 2 + 0.17, -h / 2 - 0.06, depth / 2 + 0.01), depth + 0.1, 0.09, tint=np.asarray(tint) * 1.12, seg=1)
    # venezianas: tabuas com travessas
    st = tint if st is None else st
    for s, ang in ((-1, shutters[0]), (1, shutters[1])) if shutters else ():
        if ang is None:
            continue
        ww = w / 2 + 0.03
        ex = d * s * np.cos(ang) + o * np.sin(ang)
        ez = o * np.cos(ang) - d * s * np.sin(ang)
        O = P(s * (w / 2 + fw + 0.01), 0, depth * 0.55)
        Q = lambda x, y, z: O + ex * x + u * y + ez * z
        for face, zz in ((1, 0.02), (-1, -0.02)):
            for j in range(2):
                x0, x1 = ww * j / 2, ww * (j + 1) / 2
                q = [Q(x0, -h / 2, zz), Q(x1, -h / 2, zz), Q(x1, h / 2, zz), Q(x0, h / 2, zz)]
                uv = [(0.1 * j, LIGHT[0]), (0.1 * j, LIGHT[1]), (0.1 * j + h * WU, LIGHT[1]), (0.1 * j + h * WU, LIGHT[0])]
                if s * face < 0:
                    q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
                m.quad(*q, *uv, "wood", np.asarray(st) * (0.92 + 0.12 * j), nv=2 if face > 0 else 1)
        for y in (-h * 0.3, h * 0.3):
            q = [Q(0.03, y - 0.035, 0.032), Q(ww - 0.03, y - 0.035, 0.032), Q(ww - 0.03, y + 0.035, 0.032), Q(0.03, y + 0.035, 0.032)]
            uv = [(0, .36), (ww * WU, .36), (ww * WU, .40), (0, .40)]
            if s < 0:
                q = [q[1], q[0], q[3], q[2]]
            m.quad(*q, *uv, "wood", np.asarray(st) * 1.15)


def door(m, c, d, out, w, h, tint=(1, 1, 1), leaf=(0.9, 0.86, 0.8), double=False, carved=(1.0, 1.0, 1.0), jw=0.22, dep=0.16, rec=0.02, crown=True):
    """porta de tabuas com ferragens e portal entalhado. c = meio da soleira na linha da parede"""
    c, d, o, u = V(c), unit(d), unit(out), V(0, 1, 0)
    P = lambda x, y, z: c + d * x + u * y + o * z
    n = int(round(w / 0.2))
    for i in range(n):
        x0, x1 = -w / 2 + w * i / n, -w / 2 + w * (i + 1) / n
        k = m.r.uniform(0.8, 1.12)
        u0 = m.r.rand()
        m.quad(P(x0, -0.03, rec), P(x1, -0.03, rec), P(x1, h + 0.06, rec), P(x0, h + 0.06, rec), (u0, DARK[0]), (u0, DARK[1]), (u0 + h * WU, DARK[1]), (u0 + h * WU, DARK[0]),
               "wood", V(leaf) * k, nv=3)
    # ferragens: dobradicas compridas com ponta em flecha e argola
    sides = ((-1, 0.0), (1, 0.0)) if double else ((-1, -w / 2),)
    for s, _ in sides:
        for y in (h * 0.2, h * 0.78):
            x0 = -s * -1 * (w / 2 - 0.02) if double else -w / 2 + 0.02
            x0 = s * (w / 2 - 0.02)
            ln = (w / 2 - 0.14) if double else w * 0.72
            x1 = x0 - s * ln
            z = rec + 0.018
            q = [P(min(x0, x1), y - 0.03, z), P(max(x0, x1), y - 0.03, z), P(max(x0, x1), y + 0.03, z), P(min(x0, x1), y + 0.03, z)]
            m.quad(*q, (0, 0), (1, 0), (1, 1), (0, 1), "flat", IRON * 1.15)
            tip = [P(x1, y - 0.075, z), P(x1 - s * 0.13, y, z), P(x1, y + 0.075, z)]
            if s > 0:
                tip = [tip[0], tip[2], tip[1]]
            m.tri(tip, [(0, 0), (1, 0), (0, 1)], "flat", IRON * 1.15)
    for hx in ((-0.09, 0.09) if double else (w / 2 - 0.14,)):
        flat_box(m, P(hx, h * 0.46, rec + 0.03), (d, u, o), (0.035, 0.07, 0.02), IRON * 1.5, "xXyYz")
    if double:
        m.quad(P(-0.012, 0, rec + 0.006), P(0.012, 0, rec + 0.006), P(0.012, h, rec + 0.006), P(-0.012, h, rec + 0.006), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(20, 14, 10))
    # portal
    for s in (-1, 1):
        carve(m, P(s * (w / 2 + jw / 2), 0.0, dep / 2), P(s * (w / 2 + jw / 2), h + 0.04, dep / 2), o, jw, dep, carved, back=False, ends=False, seg=3)
    if crown:       # verga em bico, com a tranca, e tres pontas
        for s in (-1, 1):
            carve(m, P(s * (w / 2 + jw + 0.10), h + 0.06, dep / 2 + 0.02), P(-s * 0.03, h + 0.06 + (w / 2 + jw) * 0.42, dep / 2 + 0.02), o, 0.24, dep + 0.04, carved, back=False, seg=1)
        q = [P(-w / 2 - 0.02, h - 0.02, rec + 0.03), P(w / 2 + 0.02, h - 0.02, rec + 0.03), P(0, h + 0.02 + (w / 2 + jw) * 0.42, rec + 0.03)]
        m.tri(q, [(0, 0.33), (w * WU, 0.33), (w * WU / 2, 0.5)], "wood", V(leaf) * 0.8)
    else:
        carve(m, P(-w / 2 - jw - 0.06, h + 0.14, dep / 2 + 0.02), P(w / 2 + jw + 0.06, h + 0.14, dep / 2 + 0.02), o, 0.26, dep + 0.04, carved, back=False)


def lantern(m, c, out, arm=0.42, s=1.0):
    """lampiao de ferro num braco; c = ponto na parede"""
    c, o, u = V(c), unit(out), V(0, 1, 0)
    d = np.cross(u, o)
    e = c + o * arm * s
    flat_box(m, c + o * arm * s * 0.5, (o, u, d), (arm * s * 0.5 + 0.03, 0.018, 0.014), IRON, "yYzZ")
    a, b = c - u * 0.24 * s, c + o * arm * s * 0.62 - u * 0.01
    mid = (a + b) / 2; ax = unit(b - a)
    flat_box(m, mid, (ax, np.cross(d, ax), d), (np.linalg.norm(b - a) / 2, 0.012, 0.012), IRON, "yYzZ")
    k = e - u * 0.26 * s
    r, hh = 0.075 * s, 0.11 * s
    flat_box(m, e - u * 0.07 * s, (o, u, d), (0.008, 0.07 * s, 0.008), IRON, "xXzZ")
    # chapeu, fundo, quatro colunas e o vidro aceso
    top = k + u * (hh + 0.09 * s)
    R = [k + o * i * r * 1.35 + d * j * r * 1.35 + u * hh for i, j in ((1, -1), (1, 1), (-1, 1), (-1, -1))]
    for i in range(4):
        m.tri([R[i], R[(i + 1) % 4], top], [(0, 0), (1, 0), (0, 1)], "flat", IRON * 1.2)
    m.quad(R[3], R[2], R[1], R[0], (0, 0), (1, 0), (1, 1), (0, 1), "flat", IRON * 0.7)
    flat_box(m, k - u * (hh + 0.012), (o, u, d), (r * 1.2, 0.014, r * 1.2), IRON, "xXyYzZ")
    for i, j in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        flat_box(m, k + o * i * r + d * j * r, (o, u, d), (0.011, hh, 0.011), IRON, ("x" if i > 0 else "X") + ("z" if j > 0 else "Z"))
    for ax0, ax1 in ((o, d), (d, o), (-o, d), (-d, o)):
        n = ax0; t = np.cross(u, n)
        q = [k + n * r * 0.8 - t * r - u * hh, k + n * r * 0.8 + t * r - u * hh, k + n * r * 0.8 + t * r + u * hh, k + n * r * 0.8 - t * r + u * hh]
        m.glow.append((m.xf(q), (1.0, 1.0, 0.82, 0.82)))
    m.lamps.append(m.xf(k))


def shield(m, c, out, r=0.36, a=V(150, 34, 28), b=V(206, 188, 150), up=(0, 1, 0), n=12, parts=6):
    """escudo redondo pintado, com umbo de ferro"""
    c, o, u = V(c), unit(out), V(up)
    d = unit(np.cross(u, o)); u = np.cross(o, d)
    pt = lambda t, rr, z: c + d * np.cos(t) * rr + u * np.sin(t) * rr + o * z
    for i in range(n):
        t0, t1 = 2 * np.pi * i / n, 2 * np.pi * (i + 1) / n
        col = a if (i * parts // n) % 2 == 0 else b
        m.tri([c + o * 0.09, pt(t0, r * 0.9, 0.045), pt(t1, r * 0.9, 0.045)], [(0, 0), (1, 0), (0, 1)], "flat", col)
        m.quad(pt(t0, r * 0.9, 0.05), pt(t0, r, 0.03), pt(t1, r, 0.03), pt(t1, r * 0.9, 0.05), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(66, 56, 46))
    for i in range(6):
        t0, t1 = 2 * np.pi * i / 6, 2 * np.pi * (i + 1) / 6
        m.tri([c + o * 0.16, pt(t0, r * 0.24, 0.075), pt(t1, r * 0.24, 0.075)], [(0, 0), (1, 0), (0, 1)], "flat", V(120, 122, 126))


def woodpile(m, O, d, out, w, h, depth=0.42, dia=0.15, tint=(1, 1, 1)):
    """lenha empilhada contra a parede: topos com os aneis da madeira"""
    O, d, o, u = V(O), unit(d), unit(out), V(0, 1, 0)
    rows = int(h / (dia * 0.88))
    for j in range(rows):
        y = dia * 0.5 + j * dia * 0.88
        n = int((w - (dia / 2 if j % 2 else 0)) / dia)
        top = j == rows - 1
        for i in range(n):
            if j >= rows - 2 and m.r.rand() < (0.45 if top else 0.12):
                continue
            x = dia * 0.5 + i * dia + (dia / 2 if j % 2 else 0)
            r = dia * 0.5 * m.r.uniform(0.88, 1.06)
            zz = depth + m.r.uniform(-0.05, 0.05)
            c = O + d * x + u * y + o * zz
            gr = GRAIN[m.r.randint(2)]
            a0 = m.r.rand() * 6.28
            R = [c + d * np.cos(a0 + t) * r + u * np.sin(a0 + t) * r for t in np.arange(6) * np.pi / 3]
            cu, cv, ru, rv = (gr[0] + gr[2]) / 2, (gr[1] + gr[3]) / 2, (gr[2] - gr[0]) * .5, (gr[3] - gr[1]) * .5
            U = [(cu + np.cos(t) * ru, cv + np.sin(t) * rv) for t in np.arange(6) * np.pi / 3]
            k = np.asarray(tint) * m.r.uniform(0.75, 1.15)
            for q in (1, 2, 3, 4):
                m.tri([R[0], R[q], R[q + 1]], [U[0], U[q], U[q + 1]], "wood", k)
            if j >= rows - 2:      # dorso da lenha de cima
                a, b = c + u * r * 0.9 - d * r * 0.6, c + u * r * 0.9 + d * r * 0.6
                m.quad(a, b, b - o * zz, a - o * zz, (0, .1), (0, .2), (zz * WU, .2), (zz * WU, .1), "wood", k * V(0.62, 0.6, 0.62))


def tufts(m, pts, size=(0.28, 0.42), mat="tuft", tint=(1, 1, 1), yaw=None, droop=0.0):
    for p in pts:
        s = m.r.uniform(*size)
        a = m.r.rand() * np.pi if yaw is None else yaw + m.r.uniform(-0.3, 0.3)
        d = V(np.cos(a), 0, np.sin(a)) * s * 0.62
        p = V(p)
        k = np.asarray(tint) * m.r.uniform(0.85, 1.15)
        u = V(0, s, 0)
        lo, hi = k * 0.62, k * 1.05
        m.quad(p - d, p + d, p + d + u, p - d + u, (0, 1), (1, 1), (1, .017), (0, .017), mat, (lo, lo, hi, hi), nrm=[V(0, 1, 0)] * 4)


# ---------------- luz ----------------
SUN = unit(V(0.50, 0.78, 0.46))


def noise(p, sc, seed):
    """ruido de valor 3D suave, em [-1, 1]"""
    q = np.asarray(p) * sc + seed * 17.13
    i = np.floor(q).astype(np.int64); f = q - i; f = f * f * (3 - 2 * f)
    def h(a, b, c):
        n = (a * 73856093) ^ (b * 19349663) ^ (c * 83492791) ^ (seed * 2654435761)
        n = (n ^ (n >> 13)) * 1274126177
        return ((n ^ (n >> 16)) & 0xffff) / 32767.5 - 1.0
    r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                w = (f[..., 0] if a else 1 - f[..., 0]) * (f[..., 1] if b else 1 - f[..., 1]) * (f[..., 2] if c else 1 - f[..., 2])
                r = r + w * h(i[..., 0] + a, i[..., 1] + b, i[..., 2] + c)
    return r


def hidden(m, ground=0.0, nd=96):
    """triangulos que nenhuma camera alcanca (dentro das paredes, encostados, debaixo da terra)"""
    P = np.array(m.P); cast = np.array(m.cast); T = np.array(m.T)
    G = np.array([[[-30, ground, 30], [30, ground, 30], [30, ground, -30]], [[-30, ground, 30], [30, ground, -30], [-30, ground, -30]]], float)
    A = np.concatenate([P[cast], G])
    bvh = BVH(A.reshape(-1, 3), np.arange(len(A) * 3).reshape(-1, 3))
    fn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); fn /= np.linalg.norm(fn, axis=1, keepdims=True)
    B = np.array([(1 / 3, 1 / 3, 1 / 3), (.86, .07, .07), (.07, .86, .07), (.07, .07, .86), (.47, .47, .06), (.06, .47, .47), (.47, .06, .47), (.6, .2, .2), (.2, .6, .2), (.2, .2, .6)])
    S = np.einsum("kj,njd->nkd", B, P)
    seen = np.zeros(len(P), int)
    k = np.arange(nd) + 0.5
    z = k / nd; a = k * 2.399963; r = np.sqrt(1 - z * z)
    D0 = np.stack([r * np.cos(a), r * np.sin(a), z], 1)
    t = np.cross(fn, np.where(np.abs(fn[:, :1]) < 0.9, V(1, 0, 0), V(0, 1, 0))); t /= np.linalg.norm(t, axis=1, keepdims=True)
    b = np.cross(fn, t)
    for d in D0:
        D = t * d[0] + b * d[1] + fn * d[2]
        # so conta camera possivel: raio que escapa sem descer mais que 60 graus nem subir reto
        O = (S + fn[:, None, :] * 0.004).reshape(-1, 3)
        DD = np.repeat(D, len(B), 0)
        tri, _, _ = bvh.rays(O, DD, 1e-3, 40.0)
        ok = (tri < 0) & (O[:, 1] > ground - 0.6) & (DD[:, 1] < 0.55)
        seen += ok.reshape(-1, len(B)).sum(1)
    cut = np.isin(T, [MAT[c][0] for c in CUT])
    dark = np.array([c.max() < 45 for c in np.array(m.C, float).reshape(len(P), -1)])          # fundo do telhado: fica
    return (seen == 0) & ~cut & ~dark


def bake(m, ground=0.0, rays=160, warm=True):
    P = np.array(m.P); N = np.array(m.N); C = np.array(m.C, float); T = np.array(m.T); cast = np.array(m.cast)
    UV = np.array(m.UV)
    n = len(P)
    G = np.array([[[-30, ground, 30], [30, ground, 30], [30, ground, -30]], [[-30, ground, 30], [30, ground, -30], [-30, ground, -30]]], float)
    A = np.concatenate([P[cast], G])
    bvh = BVH(A.reshape(-1, 3), np.arange(len(A) * 3).reshape(-1, 3))
    cen = P.mean(1, keepdims=True)
    qi = np.array(m.Q, int)
    qc = (P[qi, 0] + P[qi, 1] + P[qi, 2] + P[qi + 1, 2]) / 4        # os quatro cantos usam o mesmo centro
    cen[qi, 0] = qc; cen[qi + 1, 0] = qc
    fn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); fn /= np.linalg.norm(fn, axis=1, keepdims=True)
    d = cen - P
    ld = np.linalg.norm(d, axis=2, keepdims=True)
    S = P + d * np.minimum(0.22, 0.07 / np.maximum(ld, 1e-6))        # um pouco para dentro: canto encostado em outra peca nao fica preto
    Q = S.reshape(-1, 3); FN = np.repeat(fn, 3, 0)
    ao, sky = bvh.ao(Q, FN, rays, 1.5, 0.012)
    near, _ = bvh.ao(Q, FN, 64, 0.35, 0.006)
    NN = N.reshape(-1, 3)
    # sol largo (borda macia)
    rs = np.random.RandomState(5)
    t = unit(np.cross(SUN, V(0, 1, 0))); b = np.cross(SUN, t)
    vis = np.zeros(len(Q))
    K = 24
    for k in range(K):
        rr, a = 0.20 * np.sqrt((k + 0.5) / K), k * 2.399963
        D = unit(SUN + t * rr * np.cos(a) + b * rr * np.sin(a))
        tri, tt, _ = bvh.rays(Q + FN * 0.015, np.broadcast_to(D, Q.shape), 1e-3, 30.0)
        vis += (tri < 0)
    vis /= K
    ndl = np.maximum(0, NN @ SUN)
    up = 0.5 + 0.5 * NN[:, 1]
    amb = (0.44 + 0.28 * up) * (0.30 + 0.70 * sky) * (0.50 + 0.50 * near)
    bounce = 0.30 * (1 - up) * (0.35 + 0.65 * ao)
    sun = 0.56 * ndl * vis
    q = Q
    # cor da luz: ceu levemente azulado na sombra, sol levemente quente
    L = amb[:, None] * V(0.97, 1.0, 1.05) + bounce[:, None] * V(1.05, 1.0, 0.85) + sun[:, None] * V(1.06, 1.0, 0.90)
    tx = np.repeat(T, 3)
    # cantos no mesmo ponto, no mesmo plano e do mesmo material recebem a mesma luz: sem emenda no meio da parede
    _, solda = np.unique(np.c_[np.round(P.reshape(-1, 3) * 100), np.round(FN * 40), tx].astype(np.int64), axis=0, return_inverse=True)
    solda = solda.reshape(-1); ns = np.maximum(np.bincount(solda), 1)
    L = np.stack([(np.bincount(solda, L[:, k]) / ns)[solda] for k in range(3)], 1)
    c = C.reshape(-1, 3) * L * 1.12
    # tempo: barro e umidade no pe das paredes, manchas largas
    woodish = np.isin(tx, [TX["TX_KWOOD"], TX["TX_NORDICO"]])
    stoney = np.isin(tx, [TX["TX_MASONRY"], TX["TX_KROCK"], TX["TX_ROCK"]])
    h = np.clip((q[:, 1] - 0.25) / 0.9, 0, 1)
    k = 1 - 0.30 * (1 - h) ** 1.6
    c = np.where(woodish[:, None], c * k[:, None] * (1 + 0.10 * noise(q, 0.9, 3))[:, None], c)
    mo = np.clip(noise(q, 1.7, 9) * 0.8 + 0.35 - q[:, 1] * 0.55, 0, 0.75) * m.musgo
    c = np.where(stoney[:, None], c * (1 - mo[:, None]) + (c.mean(1, keepdims=True) * V(0.80, 1.04, 0.50)) * mo[:, None], c)
    c = np.clip(c, 0, 255)
    # luz dos lampioes e janelas (so aparece a noite): 0..1 por vertice
    nl = np.zeros(len(Q))
    src = [(V(l), None, 5.2, 1.0) for l in m.lamps if not hasattr(m, "fogo")] + [(c0 + o0 * 0.45, o0, 2.6, 0.55 * min(1.4, a0 / 0.5)) for c0, o0, a0 in m.wins]
    for l, o0, R, I in src:
        d3 = l - Q
        dd = np.linalg.norm(d3, axis=1)
        D = d3 / np.maximum(dd, 1e-6)[:, None]
        lam = np.maximum(0, np.einsum("ij,ij->i", NN, D))
        w = np.maximum(0, 1 - dd / R) ** 2 * (0.25 + 0.75 * lam) * I
        i = np.nonzero(w > 0.004)[0]
        if len(i):
            tri, tt, _ = bvh.rays(Q[i] + FN[i] * 0.02, D[i], 1e-3, 30.0)
            fr = (tri < 0) | (tt > dd[i] - (0.22 if o0 is None else 0.05))
            face = np.einsum("ij,ij->i", FN[i], D[i]) > -0.05
            nl[i] += w[i] * fr * np.where(face, 1.0, 0.0)
    for c0, alto, R, I in getattr(m, "fogo", []):          # chama de fogueira: luz comprida, de sombra macia
        for k in range(10):
            a = k * 2.399963; rr = .09 * np.sqrt((k + .5) / 10)
            d3 = c0 + V(rr * np.cos(a), alto * (k + .5) / 10, rr * np.sin(a)) - Q
            dd = np.linalg.norm(d3, axis=1); D = d3 / np.maximum(dd, 1e-6)[:, None]
            w = np.maximum(0, 1 - dd / R) ** 1.5 * np.clip((np.einsum("ij,ij->i", NN, D) + .25) / 1.25, 0, 1) * (np.einsum("ij,ij->i", FN, D) > -.05) * I / 10
            i = np.nonzero(w > .0004)[0]
            tri, tt, _ = bvh.rays(Q[i] + FN[i] * .012, D[i], 1e-3, 30.0)
            nl[i] += w[i] * ((tri < 0) | (tt > dd[i] - .03))
    if getattr(m, "rebote", 0):                            # e a que volta do chao iluminado em volta
        nl += m.rebote * (.45 + .55 * near) * (1 - .35 * np.maximum(0, NN[:, 1])) / (1 + (np.hypot(Q[:, 0], Q[:, 2]) ** 2 + .4 * Q[:, 1] ** 2) / 1.6)
    nl = (np.bincount(solda, nl) / ns)[solda]
    m.nl = np.clip(nl, 0, 1).reshape(n, 3)
    if m.nl.max(initial=0) < 0.02:
        m.nl[:] = 0
    m.flip = np.zeros(n, bool)
    # diagonal de cada quadrilatero pelo lado em que a luz muda menos (senao a sombra vira triangulos)
    A = np.concatenate([P.reshape(-1, 3), c, UV.reshape(-1, 2)], 1).reshape(n, 3, 8)
    lum = A[..., 3:6].sum(2)
    v0, v1, v2, v3 = A[qi, 0].copy(), A[qi, 1].copy(), A[qi, 2].copy(), A[qi + 1, 2].copy()
    fl = np.abs(lum[qi, 0] - lum[qi, 2]) > np.abs(lum[qi, 1] - lum[qi + 1, 2]) * 1.05
    f = qi[fl]
    m.flip[f] = True
    A[f, 0], A[f, 1], A[f, 2] = v0[fl], v1[fl], v3[fl]
    A[f + 1, 0], A[f + 1, 1], A[f + 1, 2] = v1[fl], v2[fl], v3[fl]
    B = m.nl; w0, w1, w2, w3 = B[f, 0].copy(), B[f, 1].copy(), B[f, 2].copy(), B[f + 1, 2].copy()
    B[f, 0], B[f, 1], B[f, 2] = w0, w1, w3
    B[f + 1, 0], B[f + 1, 1], B[f + 1, 2] = w1, w2, w3
    return A, T.tolist()


# ---------------- pecas maiores ----------------
def foundation(m, HX, HZ, Y0, gap=(), step=0.78, big=0.0, low=-0.9, skip_front=()):
    """alicerce: miolo de pedra e uma volta de pedras soltas, umas mais altas que as outras"""
    for A, B, o in (((-HX, HZ), (HX, HZ), (0, 1)), ((HX, -HZ), (-HX, -HZ), (0, -1)), ((HX, HZ), (HX, -HZ), (1, 0)), ((-HX, -HZ), (-HX, HZ), (-1, 0))):
        A, B, o = V(A[0], 0, A[1]), V(B[0], 0, B[1]), V(o[0], 0, o[1])
        L = np.linalg.norm(B - A); d = (B - A) / L
        off = o * 0.05
        n = max(1, int(round(L / 1.6)))
        m.quad(A + off - d * 0.05 + V(0, low, 0), B + off + d * 0.05 + V(0, low, 0), B + off + d * 0.05 + V(0, Y0 + 0.02, 0), A + off - d * 0.05 + V(0, Y0 + 0.02, 0),
               (0, -low * .55), (L * .55, -low * .55), (L * .55, -Y0 * .55), (0, -Y0 * .55), "stone", (0.92, 0.92, 0.92), nu=n, nv=1)
        s = -0.10
        front = o[2] > 0.5
        while s < L - 0.1:
            w = min(step * m.r.uniform(0.6, 1.3), L + 0.10 - s)
            c = s + w / 2
            if w > 0.2 and not (front and any(a < c - L / 2 < b for a, b in skip_front)):
                h = Y0 + 0.35 + m.r.uniform(-0.12, 0.05)
                p = A + d * c + o * (0.05 + m.r.uniform(-0.02, 0.05)) + V(0, Y0 - h / 2 + m.r.uniform(-0.07, 0.0), 0)
                lado = "xX" if s < 0 or s + w > L - 0.1 else ("x" if m.r.rand() < 0.5 else "X")
                stone(m, p, (w * 1.0, h, 0.30), np.arctan2(o[0], o[2]) + m.r.uniform(-0.05, 0.05), 0.03, lado + "zy")
            s += w


def steps(m, x, z, w, Y0, n=2, d=0.34):
    for i in range(n):
        h = Y0 * (n - i) / (n + 1.0) + 0.02
        ww = w + 0.24 * i
        stone(m, (x + m.r.uniform(-0.02, 0.02), h - 0.35, z + d * (i + 0.5)), (ww, 0.7, d + 0.06), m.r.uniform(-0.03, 0.03), 0.018, "xXzy", 1.1 - 0.06 * i)


def chimney(m, x, z, y0, y1, w=0.72, tiers=4):
    for i in range(tiers):
        a, b = y0 + (y1 - y0) * i / tiers, y0 + (y1 - y0) * (i + 1) / tiers
        k = 1.0 - 0.12 * i / tiers
        flat_box(m, (x + m.r.uniform(-0.02, 0.02), (a + b) / 2, z + m.r.uniform(-0.02, 0.02)), ((1, 0, 0), (0, 1, 0), (0, 0, 1)),
                 (w / 2 * k, (b - a) / 2 + 0.01, w / 2 * k), None, "xXzZ", "stone", 0.62, V(1, 1, 1) * m.r.uniform(0.86, 1.1), 0.02)
    stone(m, (x, y1 + 0.05, z), (w * 1.12, 0.13, w * 1.12), 0.04, 0.02, "xXzZyY", 1.08)
    flat_box(m, (x, y1 + 0.24, z), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), (w * 0.27, 0.14, w * 0.27), None, "xXzZ", "stone", 0.7, V(0.62, 0.56, 0.52), 0.015)
    m.quad(V(x - w * .22, y1 + 0.33, z + w * .22), V(x + w * .22, y1 + 0.33, z + w * .22), V(x + w * .22, y1 + 0.33, z - w * .22), V(x - w * .22, y1 + 0.33, z - w * .22),
           (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(16, 14, 13))
    m.chim.append((x, y1 + 0.35, z))


# ponta das tabuas cruzadas do oitao: cabeca de cavalo simples
HORSE = [(0.0, -0.10), (0.30, -0.09), (0.42, -0.02), (0.52, -0.10), (0.66, -0.13), (0.70, -0.05), (0.60, 0.05), (0.50, 0.12), (0.46, 0.22), (0.38, 0.12), (0.16, 0.12), (0.0, 0.10)]


def gable_boards(m, xg, sx, zc, yr, ze, ye, w=0.25, th=0.07, tint=(1, 1, 1), ext=0.34, head=0.62, dt=(1, 1, 1)):
    """tabuas entalhadas do oitao (plano x = xg, para fora sx) cruzadas na cumeeira, com cabeca de cavalo nas pontas"""
    o = V(sx, 0, 0)
    for s in (1, -1):
        a = V(xg + (0.0 if s > 0 else sx * th * 0.9), ye, zc + s * ze)
        b = V(xg + (0.0 if s > 0 else sx * th * 0.9), yr, zc)
        f = unit(b - a)
        e = b + f * ext
        carve(m, a, e, o, w, th, tint, seg=3)
        # cabeca na ponta, no plano do oitao, olhando para fora
        ex = f; ey = unit(np.cross(o, f) * (1 if np.cross(o, f)[1] > 0 else -1))
        pts = [(x * head, y * head) for x, y in HORSE]
        if np.cross(ex, ey) @ o < 0:                 # mantem a frente para fora
            pts = [(x, y) for x, y in pts]
        extrude(m, pts, e - f * 0.03, ex, ey, th * 0.95, np.asarray(dt), bevel=0.0, edge=1.15)


def _kd(c, idx, per, out):
    """ordem em que vizinhos ficam juntos: cada lote da VU1 vira um pedaco compacto"""
    if len(idx) <= per:
        out.extend(idx.tolist()); return
    q = c[idx]
    ax = int(np.argmax(q.max(0) - q.min(0)))
    h = int(np.ceil(len(idx) / per / 2)) * per
    o = idx[np.argsort(q[:, ax], kind="stable")]
    _kd(c, o[:h], per, out); _kd(c, o[h:], per, out)


def finish(m, name, ground=0.0, cull=True):
    """assa a luz, tira o que ninguem ve e devolve faces: quadrilateros (4 vertices) e triangulos soltos, agrupados"""
    A, T = bake(m, ground)
    n0 = len(T)
    T = np.array(T)
    nl = m.nl
    keep = ~hidden(m, ground) if cull else np.ones(n0, bool)
    qi = np.array(m.Q, int)
    both = keep[qi] | keep[qi + 1]                 # quadrilatero inteiro fica se uma metade aparece
    keep[qi] = both; keep[qi + 1] = both
    loose = np.ones(n0, bool); loose[qi] = False; loose[qi + 1] = False
    X = np.concatenate([A, nl.reshape(n0, 3, 1)], 2)
    quads, qt = [], []
    for q in qi[both]:
        a, b = X[q], X[q + 1]
        # (0,1,2)(0,2,3) ou, com a diagonal trocada, (0,1,3)(1,2,3) = o mesmo quadrilatero comecando em 1
        quads.append([a[0], a[1], a[2], b[2]] if not m.flip[q] else [a[1], b[1], b[2], a[0]])
        qt.append(T[q])
    tris = [X[t] for t in np.nonzero(loose & keep)[0]]
    tt = [T[t] for t in np.nonzero(loose & keep)[0]]
    out = {"quads": np.array(quads).reshape(-1, 4, 9), "tris": np.array(tris).reshape(-1, 3, 9)}
    for k, tex, per in (("quads", np.array(qt, int), 8), ("tris", np.array(tt, int), 17)):
        f = out[k]
        o = []
        for t in sorted(set(tex.tolist())):
            _kd(f[:, :, :3].mean(1), np.nonzero(tex == t)[0], per, o)
        out[k] = f[o] if len(f) else f
        out[k + "_t"] = tex[o] if len(f) else tex
    if m.glow:                # vidros: escuros de dia; a noite acendem com a forca (ultimo numero) de cada canto. A marca 128 avisa o jogo
        g = np.array([[[*q, *((b[0] if b else VIDRO) * (0.75 + 0.5 * (k % 2 == 0))), 0, 0, f] for k, (q, f) in enumerate(zip(p, c))] for p, c, *b in m.glow])
        out["quads"] = np.concatenate([out["quads"], g])
        out["quads_t"] = np.r_[out["quads_t"], np.full(len(g), 128)].astype(int)
    if getattr(m, "brasa", None):     # brasas das fogueiras (build_fogueira.py): carvao de dia, laranja a noite. Marca 192
        g = np.array([[[*q, *(b[k] if isinstance(b, list) else b), 0, 0, f] for k, (q, f) in enumerate(zip(p, c))] for p, c, b in m.brasa])
        out["quads"] = np.concatenate([out["quads"], g])
        out["quads_t"] = np.r_[out["quads_t"], np.full(len(g), 192)].astype(int)
    out.update(chim=m.chim, lamps=m.lamps)
    nt = 2 * len(out["quads"]) + len(out["tris"])
    print("%-14s %5d triangulos (%d escondidos fora)" % (name, nt, n0 - nt))
    return out


# ---------------- telhado de taubilhas completo ----------------
def roof_shingle(m, prof, OX, HZ, trim, soft, dt=None, rows_space=0.34, moss=0.5, sag=0.05, rafters=7, HX=None, heads=(1, 1), hs=0.8, bw=0.26, nb=3, ridge=True, seg=1.5, sides=(1, -1), ends=(1, 1), small=False, tint=(1, 1, 1)):
    """duas aguas com fileiras de taubilhas, forro, caibros, testeira, tabuas entalhadas no oitao e cabecas de dragao na cumeeira"""
    dt = trim if dt is None else dt
    HX = OX - 0.5 if HX is None else HX
    ze, ye = prof(0.0)
    zr, yr = prof(1.0)
    tw = 0.0
    for t in np.linspace(0, 1, 60):                  # onde o telhado passa pela parede
        if prof(t)[0] >= HZ:
            tw = t
    for side in sides:
        shingles(m, prof, -OX, OX, side, tint=tint, space=rows_space, moss=moss, sag=sag, seg=seg)
        soffit(m, prof, -OX, OX, side, soft, sag=sag, nu=3, nv=4, drop=0.05, back=True)
        for i in range(rafters):
            x = -HX + 0.1 + (2 * HX - 0.2) * i / (rafters - 1)
            a, b = prof(tw), prof(0.03)
            beam(m, (x, a[1] - 0.10, side * a[0]), (x, b[1] - 0.10, side * b[0]), 0.10, 0.13, tint=V(trim) * 0.85, caps=(0, 1), faces="sSU", seg=1)
        a = prof(0.0)
        beam(m, (-OX, a[1] - 0.05, side * (a[0] - 0.01)), (OX, a[1] - 0.05, side * (a[0] - 0.01)), 0.05, 0.14, tint=V(trim) * 0.95, caps=(1, 1), faces="sSU", seg=3)
        for sx in [e for e, on in zip((1, -1), ends) if on]:     # tabuas do oitao acompanham a curva
            q = [prof(j / nb) for j in range(nb + 1)]
            for j in range(nb):
                a, b = q[j], q[j + 1]
                e0 = 0.10 if j == 0 else 0.015
                f = unit(V(0, b[1] - a[1], (b[0] - a[0]) * side))
                A = V(sx * (OX + 0.03), a[1] - 0.03, a[0] * side) - f * e0
                B = V(sx * (OX + 0.03), b[1] - 0.03, b[0] * side) + f * 0.015
                carve(m, A, B, (sx, 0, 0), bw, 0.07, trim, back=True, ends=(j == 0), seg=1)
    if ridge:
        # cumeeira: duas tabuas em V e uma vara por cima
        for side in sides:
            n = 4
            for j in range(n):
                xs = [-OX - 0.06 + (2 * OX + 0.12) * e / n for e in (j, j + 1)]
                dy = [-sag * (1 - min(1, (x / OX) ** 2)) for x in xs]
                a = [V(xs[0], yr - 0.10 + dy[0], side * 0.20), V(xs[1], yr - 0.10 + dy[1], side * 0.20), V(xs[1], yr + 0.10 + dy[1], 0), V(xs[0], yr + 0.10 + dy[0], 0)]
                u = [(xs[0] * WU, 0.42), (xs[1] * WU, 0.42), (xs[1] * WU, 0.34), (xs[0] * WU, 0.34)]
                if side < 0:
                    a = [a[1], a[0], a[3], a[2]]; u = [u[1], u[0], u[3], u[2]]
                m.quad(*a, *u, "wood", V(trim) * 1.05)
        for sx, on in ((1, heads[0]), (-1, heads[1])):
            if on:
                dragon(m, (sx * (OX - 0.02), yr - 0.02, 0), (sx, 0, 0), hs, 0.15 * hs / 0.8, V(dt), lean=-0.12, small=small)


def curve(OZ, ye, H, a=0.72):
    """perfil do telhado: mais deitado no beiral, mais em pe na cumeeira"""
    return lambda t: (OZ * (1 - t), ye + H * (a * t + (1 - a) * t * t))


def prof_y(prof):
    ts = np.linspace(0, 1, 101)
    z = np.array([prof(t)[0] for t in ts]); y = np.array([prof(t)[1] for t in ts])
    return lambda q: float(np.interp(-abs(q), -z, y))


def horse_ends(m, prof, OX, w=0.24, th=0.07, tint=(1, 1, 1), dt=(1, 1, 1), ext=0.32, head=0.64):
    """as tabuas do oitao passam da cumeeira e se cruzam, com cabeca de cavalo nas pontas"""
    a, b = V(prof(0.86)), V(prof(1.0))
    for sx in (1, -1):
        o = V(sx, 0, 0)
        for s in (1, -1):
            x = sx * (OX + 0.03 + (0.0 if s > 0 else 0.065))
            f = unit(V(0, b[1] - a[1], (b[0] - a[0]) * s))
            A = V(x, b[1] - 0.03, 0)
            e = A + f * ext
            carve(m, A - f * 0.04, e, o, w, th, tint, seg=1)
            ex = f; ey = np.cross(o, f)
            ey = unit(ey if ey[1] > 0 else -ey)
            pts = [(q[0] * head, q[1] * head) for q in HORSE]
            extrude(m, pts, e - f * 0.03, ex, ey, th * 0.95, np.asarray(dt), edge=1.15)


# ---------------- casa de toras ----------------
def casa_toras(seed=11, tone=(0.90, 0.97, 1.08), trim=(0.96, 0.95, 0.98)):
    m = M(seed)
    HX, HZ, Y0 = 2.85, 2.10, 0.42
    p, n = 0.30, 8
    YT = Y0 + n * p                                      # 2,82
    wins = [-1.86, 1.86]
    foundation(m, HX, HZ, Y0, skip_front=((-0.75, 0.75),))
    steps(m, 0.0, HZ + 0.10, 1.15, Y0)
    fh = [(HX - 0.62, HX + 0.62, 0, 2.46)] + [(HX + x - 0.47, HX + x + 0.47, 1.35, 2.2) for x in wins]
    log_wall(m, (-HX, HZ), (HX, HZ), (0, 1), Y0, n, p, fh, tint=tone, seg=1.7)
    log_wall(m, (HX, -HZ), (-HX, -HZ), (0, -1), Y0, n, p, [(HX - 0.47, HX + 0.47, 1.35, 2.2)], tint=tone, seg=2.8)
    for sx in (1, -1):
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
        log_wall(m, A, B, (sx, 0), Y0, n + 1, p, (), tint=tone, half=-p / 2, seg=2.6)
    prof = curve(HZ + 0.62, YT - 0.34, 2.72, 0.80)
    roof = prof_y(prof)
    for sx in (1, -1):                                    # oitoes de tabuas, com janelinha do sotao
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
        y0 = YT + p / 2 - 0.02
        zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s)
        plank_wall(m, A, B, (sx, 0), y0, lambda s: max(y0, roof(zz(s)) - 0.01), 0.27, (), np.asarray(tone) * V(1.10, 1.04, 0.98), nv=2, apex=HZ, off=0.02)
        beam(m, (sx * (HX + 0.06), y0 - 0.05, HZ + 0.02), (sx * (HX + 0.06), y0 - 0.05, -HZ - 0.02), 0.18, 0.18, tint=trim)
        window(m, (sx * (HX + 0.05), y0 + 0.70, 0), (0, 0, -sx), (sx, 0, 0), 0.46, 0.46, trim, (2, 2), None, depth=0.12)
    for sz in (1, -1):
        beam(m, (-HX, YT + 0.05, sz * (HZ + 0.02)), (HX, YT + 0.05, sz * (HZ + 0.02)), 0.15, 0.18, tint=trim, caps=(0, 0), seg=2, faces="s" if sz > 0 else "S")
    door(m, (0, Y0, HZ), (1, 0, 0), (0, 0, 1), 0.96, 2.0, trim, dep=0.17, crown=False)
    for x in wins:
        window(m, (x, 1.76, HZ), (1, 0, 0), (0, 0, 1), 0.70, 0.70, trim, (2, 3), (0.16, 0.24) if x < 0 else (0.22, 0.14), st=V(0.95, 0.80, 0.72), depth=0.16)
    window(m, (0, 1.76, -HZ), (-1, 0, 0), (0, 0, -1), 0.70, 0.70, trim, (2, 3), (0.2, 0.3), st=V(0.95, 0.80, 0.72), depth=0.16)
    roof_shingle(m, prof, HX + 0.50, HZ, trim, np.asarray(tone) * 0.9, HX=HX, heads=(0, 0), moss=0.35, sag=0.06, nb=2, rows_space=0.36, rafters=6, tint=(1.10, 1.02, 0.92))
    horse_ends(m, prof, HX + 0.50, tint=trim, dt=np.asarray(trim) * 1.1)
    chimney(m, 1.75, -0.75, roof(0.75) - 0.25, roof(0) + 0.62)
    woodpile(m, (1.12, 0.0, HZ + 0.05), (1, 0, 0), (0, 0, 1), 1.72, 1.0, 0.40, 0.178, V(0.92, 0.90, 0.88))
    for x in (1.06, 2.90):
        beam(m, (x, -0.05, HZ + 0.40), (x, 1.12, HZ + 0.40), 0.07, 0.07, tint=trim, seg=1)
    lantern(m, (-0.70, 2.26, HZ + 0.15), (0, 0, 1))
    return m


# ---------------- casa de tabuas com telhado de taubilhas ----------------
def casa_tabuas(seed=23, tone=(0.98, 0.94, 0.94), trim=(0.94, 0.95, 1.0), porch=True, sign=None):
    m = M(seed)
    HX, HZ, Y0, YT = 2.85, 2.12, 0.42, 2.86
    foundation(m, HX, HZ, Y0, skip_front=((-0.75, 0.75),))
    steps(m, 0.0, HZ + 0.10, 1.25, Y0)
    prof = curve(HZ + 0.62, YT - 0.36, 2.95, 0.70)
    roof = prof_y(prof)
    wins = [-1.84, 1.84]
    wy, wh, ww = 1.74, 0.80, 0.66
    fh = [(HX - 0.66, HX + 0.66, Y0, 2.48)] + [(HX + x - 0.42, HX + x + 0.42, wy - wh / 2 - 0.04, wy + wh / 2 + 0.04) for x in wins]
    top = roof(HZ) - 0.02
    plank_wall(m, (-HX, HZ), (HX, HZ), (0, 1), Y0, top, 0.285, fh, tone, nv=3)
    plank_wall(m, (HX, -HZ), (-HX, -HZ), (0, -1), Y0, top, 0.285, [(HX - 0.42, HX + 0.42, wy - wh / 2 - 0.04, wy + wh / 2 + 0.04)], tone, nv=2, batten=False)
    for sx in (1, -1):
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
        zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s)
        plank_wall(m, A, B, (sx, 0), Y0, lambda s: roof(zz(s)) - 0.01, 0.285, (), tone, nv=1.4, apex=HZ, batten=True)
        # travessas e escoras do oitao
        beam(m, (sx * (HX + 0.07), YT - 0.12, HZ + 0.1), (sx * (HX + 0.07), YT - 0.12, -HZ - 0.1), 0.16, 0.24, tint=trim, seg=2)
        beam(m, (sx * (HX + 0.06), Y0 + 0.08, HZ), (sx * (HX + 0.06), Y0 + 0.08, -HZ), 0.14, 0.2, tint=V(trim) * 0.9, seg=2)
        for s in (1, -1):
            beam(m, (sx * (HX + 0.06), YT, s * 1.35), (sx * (HX + 0.06), roof(0.55) - 0.25, s * 0.30), 0.10, 0.15, tint=trim, seg=1)
        window(m, (sx * (HX + 0.03), YT + 0.72, 0), (0, 0, -sx), (sx, 0, 0), 0.44, 0.56, trim, (2, 2), None, depth=0.13)
    for sz in (1, -1):
        beam(m, (-HX, Y0 + 0.08, sz * (HZ + 0.06)), (HX, Y0 + 0.08, sz * (HZ + 0.06)), 0.14, 0.2, tint=V(trim) * 0.9, seg=3)
        beam(m, (-HX, top - 0.22, sz * (HZ + 0.06)), (HX, top - 0.22, sz * (HZ + 0.06)), 0.14, 0.18, tint=trim, seg=3)
        for sx in (1, -1):         # esteios dos cantos
            beam(m, (sx * (HX + 0.01), Y0 - 0.05, sz * (HZ + 0.01)), (sx * (HX + 0.01), top - 0.10, sz * (HZ + 0.01)), 0.30, 0.30, tint=V(trim) * 0.96, caps=(0, 0), seg=2)
    door(m, (0, Y0, HZ), (1, 0, 0), (0, 0, 1), 0.98, 1.98, trim, dep=0.17, crown=not porch)
    for x in wins:
        window(m, (x, wy, HZ), (1, 0, 0), (0, 0, 1), ww, wh, trim, (2, 3), (0.14, 0.26), st=V(0.62, 0.86, 1.10), depth=0.15)
    window(m, (0, wy, -HZ), (-1, 0, 0), (0, 0, -1), ww, wh, trim, (2, 3), (0.2, 0.2), st=V(0.62, 0.86, 1.10), depth=0.15)
    roof_shingle(m, prof, HX + 0.50, HZ, trim, V(tone) * 0.95, HX=HX, hs=0.72, small=1, rafters=6, moss=0.4)
    chimney(m, -1.75, -0.8, roof(0.8) - 0.3, roof(0) + 0.55)
    lantern(m, (-0.72, 2.22, HZ + 0.15), (0, 0, 1))
    return m


# javali de perfil (x para a frente), para a placa da Taverna do Javali Dourado
BOAR = [(-0.50, 0.10), (-0.52, -0.02), (-0.44, -0.10), (-0.42, -0.30), (-0.34, -0.30), (-0.31, -0.12), (-0.05, -0.15), (0.06, -0.13), (0.07, -0.30),
        (0.15, -0.30), (0.18, -0.10), (0.30, -0.13), (0.42, -0.10), (0.55, -0.12), (0.56, -0.04), (0.44, 0.03), (0.34, 0.12), (0.30, 0.22), (0.22, 0.17),
        (0.10, 0.25), (-0.10, 0.25), (-0.32, 0.20), (-0.46, 0.18), (-0.57, 0.24)]
GOLD = V(226, 168, 58)


def boar_sign(m, c, out, s=1.0, back=True):
    """placa de madeira com o javali dourado, pendurada em duas correntes. c = meio da viga de cima"""
    c, o, u = V(c), unit(out), V(0, 1, 0)
    d = np.cross(u, o)
    w, h = 0.78 * s, 0.50 * s
    k = c - u * (0.20 * s + h)
    for x in (-w * 0.72, w * 0.72):
        flat_box(m, c + d * x - u * 0.10 * s, (d, u, o), (0.012, 0.11 * s, 0.012), IRON, "xXzZ")
    pts = [(-w, -h * .72), (-w * .5, -h), (w * .5, -h), (w, -h * .72), (w, h), (-w, h)]
    extrude(m, pts, k, d, u, 0.07, V(0.78, 0.80, 0.84), uvs=0.45, edge=1.3, back=back)
    for side in ((1, -1) if back else (1,)):
        sd = d * side
        z = o * side * 0.038
        fr = [(-w * .93, -h * .66), (-w * .48, -h * .9), (w * .48, -h * .9), (w * .93, -h * .66), (w * .93, h * .9), (-w * .93, h * .9)]
        for i in range(6):                       # filete dourado
            a, b = V(fr[i]), V(fr[(i + 1) % 6])
            f = unit(b - a); nn = V(-f[1], f[0]) * 0.03 * s
            P = lambda q: k + sd * q[0] + u * q[1] + z
            m.quad(P(a), P(b), P(b + nn), P(a + nn), (0, 0), (1, 0), (1, 1), (0, 1), "flat", GOLD * 0.72, cast=False)
        B = [(x * 1.12 * s, (y - 0.0) * 1.12 * s) for x, y in BOAR]
        for t in earclip(B):
            col = [GOLD * (0.86 + 0.9 * (B[i][1] / s)) for i in t]
            m.tri([k + sd * B[i][0] + u * B[i][1] + z * 1.12 for i in t], [(0, 0)] * 3, "flat", [np.clip(q, 0, 255) for q in col], cast=False)
        e = k + sd * 0.42 * s + u * 0.075 * s + z * 1.3          # olho e presa
        r = 0.022 * s
        m.quad(e - sd * r - u * r, e + sd * r - u * r, e + sd * r + u * r, e - sd * r + u * r, (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(40, 22, 10), cast=False)
        t = [k + sd * 0.50 * s - u * 0.10 * s + z * 1.3, k + sd * 0.56 * s - u * 0.09 * s + z * 1.3, k + sd * 0.57 * s + u * 0.05 * s + z * 1.3]
        m.tri(t, [(0, 0)] * 3, "flat", V(236, 226, 200), cast=False)


ROT = lambda a: np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])


def banner(m, c, d, out, w, h, col=V(142, 30, 26), trim=GOLD * 0.8):
    """estandarte com barra dourada e ponta em V"""
    c, d, o, u = V(c), unit(d), unit(out), V(0, 1, 0)
    n = 4
    P = lambda x, t: c + d * x - u * h * t + o * (0.035 * np.sin(t * 5.0 + x * 7) + 0.02)
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        for x0, x1 in ((-w / 2, 0), (0, w / 2)):
            e0 = t1 if i < n - 1 or x0 > -1e-6 and False else t1
            k0, k1 = col * (1.0 - 0.18 * i / n), col * (0.86 - 0.18 * i / n)
            ya, yb = t1, t1
            if i == n - 1:
                ya, yb = (t1, t1 - 0.12) if x0 < -1e-6 else (t1 - 0.12, t1)
            m.quad(P(x0, ya), P(x1, yb), P(x1, t0), P(x0, t0), (0, 0), (1, 0), (1, 1), (0, 1), "flat", (k1, k1, k0, k0))
    for x in (-w / 2 + 0.035, w / 2 - 0.035):
        for i in range(2):
            a, b = P(x, i * 0.44), P(x, (i + 1) * 0.44)
            m.quad(b - d * 0.018 + o * .012, b + d * 0.018 + o * .012, a + d * 0.018 + o * .012, a - d * 0.018 + o * .012, (0, 0), (1, 0), (1, 1), (0, 1), "flat", trim)
    beam(m, c - d * (w / 2 + 0.07) + o * 0.03, c + d * (w / 2 + 0.07) + o * 0.03, 0.045, 0.045, caps=(1, 1), seg=1)
    k = c - u * h * 0.42 + o * 0.075                     # losango com no
    r = w * 0.24
    for q in ((r, 0.62), (r * 0.5, 0.0)):
        m.quad(k - u * q[0], k + d * q[0] * .8, k + u * q[0], k - d * q[0] * .8, (0, 0), (1, 0), (1, 1), (0, 1), "flat", GOLD * 0.9 if q[1] else col * 0.8, cast=False)
        k = k + o * 0.008


# ---------------- taverna do Javali Dourado ----------------
def taverna(seed=41):
    m = M(seed)
    tone, trim = V(0.98, 1.0, 1.06), V(0.96, 0.96, 1.0)
    HX, HZ, Y0 = 4.72, 2.92, 0.50
    p, n = 0.32, 8
    YT = Y0 + n * p                                      # 3,06
    foundation(m, HX, HZ, Y0, step=0.95, skip_front=((-1.3, 1.3),))
    for i in range(2):                                   # patamar largo da entrada
        stone(m, (0, 0.40 - 0.18 * i - 0.35, HZ + 0.32 + 0.42 * i), (2.7 + 0.5 * i, 0.7, 0.62), 0.0, 0.02, "xXzy", 1.08 - 0.06 * i)
    door_h = 2.25
    win = [(-3.30, 1.25), (3.30, 1.25)]
    fh = [(HX - 1.10, HX + 1.10, 0, Y0 + door_h + 0.02)] + [(HX + x - w / 2 - 0.12, HX + x + w / 2 + 0.12, 1.42, 2.36) for x, w in win]
    log_wall(m, (-HX, HZ), (HX, HZ), (0, 1), Y0, n, p, fh, tint=tone, seg=1.8)
    log_wall(m, (HX, -HZ), (-HX, -HZ), (0, -1), Y0, n, p, [(HX + x - 0.47, HX + x + 0.47, 1.42, 2.36) for x in (-2.4, 2.4)], tint=tone, seg=4.5)
    for sx in (1, -1):
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
        log_wall(m, A, B, (sx, 0), Y0, n + 1, p, (), tint=tone, half=-p / 2, seg=6.0)
    prof = curve(HZ + 0.78, YT - 0.42, 4.15, 0.66)
    roof = prof_y(prof)
    for sx in (1, -1):
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
        zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s)
        y0 = YT + p / 2 - 0.02
        plank_wall(m, A, B, (sx, 0), y0, lambda s: max(y0, roof(zz(s)) - 0.01), 0.32, (), tone * V(1.0, 0.96, 0.92), nv=2, apex=HZ, off=0.03, batten=False)
        beam(m, (sx * (HX + 0.09), y0 - 0.10, HZ + 0.02), (sx * (HX + 0.09), y0 - 0.10, -HZ - 0.02), 0.22, 0.24, tint=trim, seg=2)
        beam(m, (sx * (HX + 0.08), YT + 1.62, 1.35), (sx * (HX + 0.08), YT + 1.62, -1.35), 0.14, 0.18, tint=trim, seg=1)
        if sx < 0:
            window(m, (sx * (HX + 0.05), y0 + 0.82, 0), (0, 0, -sx), (sx, 0, 0), 0.80, 0.70, trim, (3, 2), None, depth=0.14)
    for sz in (1, -1):                                   # frechal: fecha o vao entre a parede e o forro
        beam(m, (-HX, YT + 0.10, sz * (HZ + 0.03)), (HX, YT + 0.10, sz * (HZ + 0.03)), 0.18, 0.28, tint=trim * 0.95, caps=(0, 0), seg=3, faces="s" if sz > 0 else "S")
    door(m, (0, Y0, HZ), (1, 0, 0), (0, 0, 1), 1.70, door_h, trim, double=True, jw=0.26, dep=0.18, crown=False)
    for x, w in win:
        window(m, (x, 1.88, HZ), (1, 0, 0), (0, 0, 1), w, 0.76, trim, (4, 3), (0.10, 0.10), st=V(0.80, 0.44, 0.42), depth=0.17)
    for x in (-2.4, 2.4):
        window(m, (x, 1.88, -HZ), (-1, 0, 0), (0, 0, -1), 0.74, 0.76, trim, (2, 3), (0.2, 0.2), st=V(0.80, 0.44, 0.42), depth=0.16)
    # telhado grande
    roof_shingle(m, prof, HX + 0.55, HZ, trim, tone * 0.9, HX=HX, hs=1.0, rafters=7, moss=0.40, sag=0.09, bw=0.30, seg=2.1, rows_space=0.36, small=1)
    # corpo da frente: varanda sobre a porta, em cima de quatro esteios
    LX, ZF, ZW, YF = 1.72, HZ + 1.62, HZ + 0.72, 3.10           # meia largura, frente da varanda, parede de cima, piso
    pp = curve(LX + 0.52, 4.78, 2.55, 0.74)                      # telhado do corpo da frente (aguas para os lados)
    lr = prof_y(pp)
    for sx in (1, -1):
        beam(m, (sx * LX, 0.30, ZF - 0.08), (sx * LX, lr(LX) - 0.05, ZF - 0.08), 0.21, 0.21, up=(0, 0, 1), tint=trim, caps=(0, 0), seg=4)
        carve(m, (sx * LX, 0.55, ZF + 0.045), (sx * LX, 2.75, ZF + 0.045), (0, 0, 1), 0.20, 0.05, V(1, 1, 1), back=False, ends=False, seg=2)
        stone(m, (sx * LX, 0.05, ZF - 0.08), (0.44, 0.55, 0.44), 0.1, 0.02, "xXzZy", 1.05)
        # escoras curvas entre esteio e viga
        for a, b in (((LX - 0.08, 2.35), (LX - 0.40, 2.80)), ((LX - 0.40, 2.80), (LX - 0.78, 2.98))):
            beam(m, (sx * a[0], a[1], ZF - 0.08), (sx * b[0], b[1], ZF - 0.08), 0.10, 0.13, up=(0, 0, 1), tint=trim, caps=(0, 0), seg=1)
        beam(m, (sx * LX, YF - 0.06, HZ), (sx * LX, YF - 0.06, ZF), 0.18, 0.24, tint=trim, caps=(0, 0), seg=2)
        # guarda-corpo do lado e parede do lado
        carve(m, (sx * LX, YF + 0.78, ZW), (sx * LX, YF + 0.78, ZF - 0.1), (sx, 0, 0), 0.22, 0.07, trim, ends=False, seg=1)
        for z in (ZW + 0.3, ZW + 0.6):
            beam(m, (sx * LX, YF + 0.05, z), (sx * LX, YF + 0.70, z), 0.07, 0.07, tint=trim, caps=(0, 0), seg=1)
        A, B = ((LX, ZW), (LX, HZ - 1.6)) if sx > 0 else ((-LX, HZ - 1.6), (-LX, ZW))
        plank_wall(m, A, B, (sx, 0), YF - 0.05, lr(LX) + 0.02, 0.30, (), tone * V(1.02, 0.94, 0.88), nv=2)
    beam(m, (-LX - 0.2, YF - 0.06, ZF - 0.08), (LX + 0.2, YF - 0.06, ZF - 0.08), 0.24, 0.28, tint=trim, seg=3)
    carve(m, (-LX - 0.12, YF + 0.02, ZF + 0.06), (LX + 0.12, YF + 0.02, ZF + 0.06), (0, 0, 1), 0.27, 0.06, V(1, 1, 1), back=False, seg=3)
    # forro e piso da varanda
    m.quad((-LX, YF - 0.10, HZ), (LX, YF - 0.10, HZ), (LX, YF - 0.10, ZF), (-LX, YF - 0.10, ZF), (0, 0.004), (LX * 2 * WU, .004), (LX * 2 * WU, .3), (0, .3), "wood", tone * 0.9, nu=4, nv=2)
    m.quad((-LX, YF + 0.03, ZF - 0.05), (LX, YF + 0.03, ZF - 0.05), (LX, YF + 0.03, ZW), (-LX, YF + 0.03, ZW), (0, 0.004), (LX * 2 * WU, .004), (LX * 2 * WU, .3), (0, .3), "wood", tone, nu=3, nv=1)
    # guarda-corpo da frente com escudos
    carve(m, (-LX, YF + 0.86, ZF - 0.05), (LX, YF + 0.86, ZF - 0.05), (0, 0, 1), 0.24, 0.08, trim, ends=False, seg=3)
    for i in range(1, 8):
        x = -LX + 2 * LX * i / 8
        beam(m, (x, YF + 0.12, ZF - 0.06), (x, YF + 0.76, ZF - 0.06), 0.07, 0.07, tint=trim, caps=(0, 0), seg=1)
    SC = [(V(150, 34, 28), V(212, 190, 146)), (V(38, 66, 104), V(206, 186, 140)), (V(150, 34, 28), V(212, 190, 146))]
    for i, x in enumerate((-1.02, 0.0, 1.02)):
        shield(m, (x, YF + 0.50, ZF + 0.0), (0, 0, 1), 0.34, *SC[i])
    # parede de cima com janelao
    ty = lambda s: lr(-LX + s) - 0.02
    plank_wall(m, (-LX, ZW), (LX, ZW), (0, 1), YF, ty, 0.287, [(LX - 0.72, LX + 0.72, YF + 0.95, YF + 2.02)], tone * V(1.02, 0.94, 0.88), nv=3, apex=LX)
    window(m, (0, YF + 1.48, ZW), (1, 0, 0), (0, 0, 1), 1.22, 0.96, trim, (4, 3), None, depth=0.16)
    # telhado do corpo da frente: mesma receita, virada para a rua
    zb, zf = 0.55, ZF + 0.42
    m.X = (ROT(-np.pi / 2), V(0, 0, (zb + zf) / 2))
    roof_shingle(m, pp, (zf - zb) / 2, LX, trim, tone * 0.9, HX=(zf - zb) / 2 - 0.35, hs=0.95, heads=(1, 0), ends=(1, 0), rafters=3, moss=0.35, sag=0.0, bw=0.28, seg=1.7)
    m.X = None
    # travejamento do oitao da frente
    beam(m, (-1.18, 5.55, zf - 0.10), (1.18, 5.55, zf - 0.10), 0.12, 0.17, tint=trim, seg=1)
    beam(m, (0, 5.55, zf - 0.10), (0, lr(0) - 0.10, zf - 0.10), 0.12, 0.14, up=(0, 0, 1), tint=trim, caps=(0, 0), seg=1)
    for s in (1, -1):
        beam(m, (s * 0.72, 5.60, zf - 0.10), (0, 6.35, zf - 0.10), 0.08, 0.12, tint=trim, caps=(0, 0), seg=1)
    # torrezinho do fumo na cumeeira
    tz = curve(0.86, roof(0) + 0.62, 1.05, 0.6)
    yr = roof(0)
    for a, b, o in (((-0.5, 0.42), (0.5, 0.42), (0, 1)), ((0.5, -0.42), (-0.5, -0.42), (0, -1)), ((0.5, 0.42), (0.5, -0.42), (1, 0)), ((-0.5, -0.42), (-0.5, 0.42), (-1, 0))):
        plank_wall(m, a, b, o, yr - 0.45, yr + (0.80 if o[1] else 1.15), 0.25, (), tone * 0.92, nv=1, batten=False)
    roof_shingle(m, tz, 0.86, 0.42, trim, tone * 0.9, HX=0.5, heads=(0, 0), rafters=2, moss=0.3, sag=0.0, bw=0.17, nb=1, seg=1.8, rows_space=0.32)
    beam(m, (0, yr + 1.55, 0), (0, yr + 2.45, 0), 0.10, 0.10, w1=0.02, h1=0.02, tint=trim, caps=(0, 0), seg=1)
    flat_box(m, (0, yr + 2.05, 0), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), (0.07, 0.05, 0.07), GOLD, "xXzZy")
    # chamine de pedra encostada no oitao
    x = HX + 0.42
    flat_box(m, (x, 1.35, -0.2), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), (0.40, 1.95, 0.80), None, "xXzZ", "stone", 0.62, V(1, 1, 1), 0.02)
    m.quad((x + 0.40, 3.30, 0.60), (x + 0.40, 3.30, -1.0), (x + 0.30, 3.85, -0.62), (x + 0.30, 3.85, 0.22), (0, 0), (1, 0), (.8, -.35), (.2, -.35), "stone", V(1.06, 1.04, 1.0))
    for s, z0, z1 in ((1, 0.60, 0.22), (-1, -1.0, -0.62)):
        q = [(x - 0.40, 3.30, z0), (x + 0.40, 3.30, z0), (x + 0.30, 3.85, z1), (x - 0.36, 3.85, z1)]
        if s < 0:
            q = [q[1], q[0], q[3], q[2]]
        m.quad(*q, (0, 0), (.5, 0), (.45, -.35), (.05, -.35), "stone", V(1.0, 0.98, 0.95))
    chimney(m, x - 0.02, -0.2, 3.75, yr + 0.75, 0.80, tiers=4)
    for i in range(7):                                     # pedras de canto da base
        s = 1 if i % 2 else -1
        stone(m, (x + 0.40, 0.25 + 0.42 * i, -0.2 + s * 0.70), (0.18, 0.34, 0.36), 0, 0.02, "xXzZyY")
    # placa, lampioes e estandartes
    boar_sign(m, (0, YF - 0.20, ZF - 0.02), (0, 0, 1), 0.72)
    for s in (1, -1):
        lantern(m, (s * LX, 2.42, ZF + 0.07), (0, 0, 1), arm=0.34, s=1.15)
        banner(m, (s * 1.47, 2.86, HZ + 0.15), (1, 0, 0), (0, 0, 1), 0.44, 1.45)
    # hera
    zs = [0.35, 0.95, 1.45, 1.95, 2.45, 2.98]              # contorno de cima irregular
    hs_ = [0.35, 1.05, 1.0, 2.25, 2.9, 3.35]
    for i in range(5):
        a, b = zs[i], zs[i + 1]
        m.quad((-HX - 0.115, 0.2, a), (-HX - 0.115, 0.2, b), (-HX - 0.115, 0.2 + hs_[i + 1], b), (-HX - 0.115, 0.2 + hs_[i], a),
               (a * .8, 2.6), (b * .8, 2.6), (b * .8, 2.6 - hs_[i + 1] * .8), (a * .8, 2.6 - hs_[i] * .8), "ivy", V(0.92, 0.95, 0.9), nu=1, nv=2)
    return m


def stone_wall(m, A, B, out, y0, y1, holes=(), tint=(1, 1, 1), mat="stone", uvs=0.55, seg=1.5, vseg=1.0):
    """parede de pedra com aberturas; todas as colunas usam as mesmas alturas (cantos coincidem: a luz nao muda de repente)"""
    A, B, o = V(A[0], 0, A[1]), V(B[0], 0, B[1]), V(out[0], 0, out[1])
    L = np.linalg.norm(B - A); d = (B - A) / L
    flip = np.cross(d, V(0, 1, 0)) @ o < 0
    xs = sorted({0.0, L, *[h[0] for h in holes], *[h[1] for h in holes]})
    for a, b in zip(xs[:-1], xs[1:]):
        if b - a < 0.02:
            continue
        c = (a + b) / 2
        segs, y = [], y0
        for h in sorted(holes, key=lambda q: q[2]):
            if h[0] < c < h[1]:
                if h[2] > y + 0.02:
                    segs.append((y, h[2]))
                y = h[3]
        if y < y1 - 0.01:
            segs.append((y, y1))
        ys = sorted({y0, y1, *[y for h in holes for y in h[2:4] if y0 < y < y1]})
        segs = [(u, v) for h0, h1 in segs for u, v in zip(ys[:-1], ys[1:]) if u > h0 - 0.021 and v < h1 + 0.021]
        for h0, h1 in segs:
            q = [A + d * a + V(0, h0, 0), A + d * b + V(0, h0, 0), A + d * b + V(0, h1, 0), A + d * a + V(0, h1, 0)]
            uv = [(a * uvs, -h0 * uvs), (b * uvs, -h0 * uvs), (b * uvs, -h1 * uvs), (a * uvs, -h1 * uvs)]
            if flip:
                q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*q, *uv, mat, tint, nu=max(1, int(round((b - a) / seg))), nv=max(1, int(round((h1 - h0) / vseg))))


FLASK = [(0.20 * np.cos(t), -0.10 + 0.20 * np.sin(t)) for t in np.linspace(np.pi * 0.62, np.pi * 2.38, 10)] + [(0.065, 0.17), (0.09, 0.19), (0.09, 0.235), (-0.09, 0.235), (-0.09, 0.19), (-0.065, 0.17)]
ANVIL = [(-0.32, 0.06), (-0.17, 0.02), (-0.07, -0.02), (-0.05, -0.11), (-0.16, -0.18), (-0.16, -0.24), (0.20, -0.24), (0.20, -0.18), (0.08, -0.11), (0.10, -0.02), (0.26, 0.0), (0.26, 0.09), (-0.17, 0.09)]
HAMMER = [(-0.03, 0.13), (0.03, 0.13), (0.03, 0.19), (0.13, 0.19), (0.13, 0.29), (-0.12, 0.29), (-0.12, 0.19), (-0.03, 0.19)]


def side_sign(m, x, z, kind, y=2.30, w=0.70, h=0.56):
    """placa de lado para a rua, num braco de ferro"""
    c = V(x, y, z)
    o, u, d = V(0, 0, 1), V(0, 1, 0), V(1, 0, 0)
    flat_box(m, c + o * (w / 2 + 0.14), (d, u, o), (0.016, 0.02, w / 2 + 0.16), IRON, "xXyYz")
    beam(m, c + V(0, -0.34, 0.0), c + V(0, -0.02, 0.32), 0.025, 0.025, strip=(0.4, 0.41), tint=V(0.4, 0.4, 0.45), caps=(0, 0), seg=1)
    k = c + o * (w / 2 + 0.18) - u * (0.07 + h / 2)
    for zz in (-w * 0.36, w * 0.36):
        flat_box(m, k + o * zz + u * (h / 2 + 0.03), (d, u, o), (0.01, 0.045, 0.01), IRON, "xXzZ")
    pts = [(-w / 2, -h * .38), (0, -h / 2), (w / 2, -h * .38), (w / 2, h / 2), (-w / 2, h / 2)]
    extrude(m, pts, k, o, u, 0.06, V(0.82, 0.84, 0.88), uvs=0.45, edge=1.35)
    for s in (1, -1):
        ex = o * (1 if s < 0 else -1)
        n = np.cross(ex, u)
        z0 = n * 0.034
        fr = [(x_ * 0.90, y_ * 0.90) for x_, y_ in pts]
        for i in range(5):
            a, b = V(fr[i]), V(fr[(i + 1) % 5]); f = unit(b - a); nn = V(-f[1], f[0]) * 0.022
            Q = lambda q: k + ex * q[0] + u * q[1] + z0
            m.quad(Q(a), Q(b), Q(b + nn), Q(a + nn), (0, 0), (1, 0), (1, 1), (0, 1), "flat", GOLD * 0.7, cast=False)
        figs = [(FLASK, V(186, 44, 36))] if kind == "flask" else [(ANVIL, V(150, 154, 160)), (HAMMER, V(206, 176, 120))]
        for poly, col in figs:
            for t in earclip(poly):
                m.tri([k + ex * poly[i][0] * 0.95 + u * (poly[i][1] * 0.95 + 0.0) + z0 * 1.12 for i in t], [(0, 0)] * 3, "flat",
                      [np.clip(col * (0.95 + 1.1 * poly[i][1]), 0, 255) for i in t], cast=False)
        if kind == "flask":
            Q = lambda a, b: k + ex * a + u * b + z0 * 1.2
            m.quad(Q(-0.055, 0.02), Q(0.055, 0.02), Q(0.055, 0.215), Q(-0.055, 0.215), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(214, 206, 184), cast=False)


def sack(m, c, r=0.26, h=0.50, tint=V(168, 142, 98)):
    c = V(c)
    n = 6
    R = [(0.80, 0.0), (1.05, 0.22), (0.92, 0.66), (0.34, 0.90), (0.52, 1.04)]
    a0 = m.r.rand()
    pt = lambda i, k: c + V(np.cos(a0 + i * 2 * np.pi / n) * r * R[k][0], R[k][1] * h, np.sin(a0 + i * 2 * np.pi / n) * r * R[k][0])
    for i in range(n):
        for k in range(len(R) - 1):
            m.quad(pt(i + 1, k), pt(i, k), pt(i, k + 1), pt(i + 1, k + 1), (0, 0), (1, 0), (1, 1), (0, 1), "flat", tint * (0.92 + 0.16 * (i % 2)) * (1.0 if k < 3 else 0.8))


def placa_armazem():
    """o que o armazem tem a mais que a casa de tabuas: placa com o frasco e sacos"""
    m = M(5)
    side_sign(m, -1.18, 2.12 + 0.05, "flask")
    sack(m, (1.18, -0.02, 2.62)); sack(m, (1.66, -0.02, 2.56), 0.24, 0.44, V(150, 128, 92)); sack(m, (1.44, 0.30, 2.60), 0.22, 0.40, V(176, 150, 104))
    return m


def placa_ferraria():
    m = M(6)
    side_sign(m, -1.16, 2.14 + 0.05, "anvil")
    return m


def casa_pedra(seed=61):
    """casa de pedra: paredes grossas, oitao de tabuas, telhado de taubilhas"""
    m = M(seed)
    trim = V(0.88, 0.90, 0.96)
    HX, HZ, Y0, YT = 2.88, 2.14, 0.0, 2.80
    prof = curve(HZ + 0.60, YT - 0.32, 2.75, 0.74)
    roof = prof_y(prof)
    top = roof(HZ) - 0.02
    wy, wh, ww = 1.74, 0.70, 0.62
    fh = [(HX - 0.66, HX + 0.66, 0.42, 2.46)] + [(HX + x - 0.42, HX + x + 0.42, wy - wh / 2 - 0.04, wy + wh / 2 + 0.06) for x in (-1.84, 1.84)]
    stone_wall(m, (-HX, HZ), (HX, HZ), (0, 1), -0.9, 0.05, ())
    stone_wall(m, (-HX, HZ), (HX, HZ), (0, 1), 0.05, top, fh, seg=0.42, vseg=0.62)
    stone_wall(m, (HX, -HZ), (-HX, -HZ), (0, -1), -0.9, top, [(HX - 0.42, HX + 0.42, wy - wh / 2 - 0.04, wy + wh / 2 + 0.06)], seg=2.0, vseg=1.3)
    for sx in (1, -1):
        A, B = ((HX, HZ), (HX, -HZ)) if sx > 0 else ((-HX, -HZ), (-HX, HZ))
        stone_wall(m, A, B, (sx, 0), -0.9, 0.05, (), seg=5)
        stone_wall(m, A, B, (sx, 0), 0.05, top, (), seg=0.9, vseg=0.9)
        zz = (lambda s: HZ - s) if sx > 0 else (lambda s: -HZ + s)
        plank_wall(m, A, B, (sx, 0), top - 0.02, lambda s: max(top - 0.02, roof(zz(s)) - 0.01), 0.30, (), V(0.86, 0.84, 0.84), nv=2, apex=HZ, off=0.03)
        beam(m, (sx * (HX + 0.07), top - 0.10, HZ + 0.02), (sx * (HX + 0.07), top - 0.10, -HZ - 0.02), 0.18, 0.22, tint=trim, seg=2)
        window(m, (sx * (HX + 0.05), YT + 0.78, 0), (0, 0, -sx), (sx, 0, 0), 0.42, 0.50, trim, (2, 2), None, depth=0.13)
        for sz in (1, -1):                       # pedras de canto alternadas
            y = 0.0
            i = 0
            while y < top - 0.30:
                h = m.r.uniform(0.27, 0.36)
                a, b = (0.52, 0.30) if i % 2 else (0.30, 0.52)
                stone(m, (sx * (HX + 0.045 - a / 2), y + h / 2, sz * (HZ + 0.045 - b / 2)), (a, h * 0.96, b), 0, 0.018, ("x" if sx > 0 else "X") + ("z" if sz > 0 else "Z") + ("y" if i % 2 == 0 else ""), m.r.uniform(0.98, 1.28))
                y += h; i += 1
    steps(m, 0.0, HZ + 0.02, 1.25, 0.42)
    door(m, (0, 0.42, HZ), (1, 0, 0), (0, 0, 1), 0.98, 1.98, trim, leaf=(0.78, 0.76, 0.74), dep=0.15, crown=False)
    for x in (-1.84, 1.84):
        window(m, (x, wy, HZ), (1, 0, 0), (0, 0, 1), ww, wh, trim, (2, 3), (0.12, 0.2), st=V(0.70, 0.72, 0.80), depth=0.15)
    window(m, (0, wy, -HZ), (-1, 0, 0), (0, 0, -1), ww, wh, trim, (2, 3), None, depth=0.15)
    roof_shingle(m, prof, HX + 0.48, HZ, trim, V(0.9, 0.9, 0.9), HX=HX, hs=0.72, moss=0.25, small=1, rafters=6, tint=(0.94, 0.97, 1.02))
    chimney(m, 1.75, -0.7, roof(0.7) - 0.3, roof(0) + 0.75, 0.86)
    lantern(m, (0.72, 2.22, HZ + 0.13), (0, 0, 1))
    return m


# ---------------- versoes de longe ----------------
def _quadwall(m, A, B, out, y0, y1, bands, strip, tint, kind="log"):
    A, B, o = V(A[0], 0, A[1]), V(B[0], 0, B[1]), V(out[0], 0, out[1])
    L = np.linalg.norm(B - A); d = (B - A) / L
    flip = np.cross(d, V(0, 1, 0)) @ o < 0
    if kind == "log":
        for i in range(bands):
            h0, h1 = y0 + (y1 - y0) * i / bands, y0 + (y1 - y0) * (i + 1) / bands
            q = [A + V(0, h0, 0), B + V(0, h0, 0), B + V(0, h1, 0), A + V(0, h1, 0)]
            uv = [(i * .3, 0.305), (i * .3 + L * WU, 0.305), (i * .3 + L * WU, 0.005), (i * .3, 0.005)]
            if flip:
                q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*q, *uv, "wood", V(tint) * m.r.uniform(0.9, 1.08))
    else:
        for i in range(bands):
            a, b = L * i / bands, L * (i + 1) / bands
            q = [A + d * a + V(0, y0, 0), A + d * b + V(0, y0, 0), A + d * b + V(0, y1, 0), A + d * a + V(0, y1, 0)]
            uv = [(i * .3 + y0 * WU, 0.005), (i * .3 + y0 * WU, 0.305), (i * .3 + y1 * WU, 0.305), (i * .3 + y1 * WU, 0.005)]
            if flip:
                q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*q, *uv, "wood", V(tint) * m.r.uniform(0.9, 1.08))


def _farroof(m, prof, OX, nb, tint, mat="nord", th=0.0, heads=(1, 1), hs=0.7, trim=(1, 1, 1), sides=(1, -1), ends=(1, 1), rows=3):
    pts = [prof(i / nb) for i in range(nb + 1)]
    for side in sides:
        for i in range(nb):
            a, b = pts[i], pts[i + 1]
            q = [V(-OX, a[1] + th, a[0] * side), V(OX, a[1] + th, a[0] * side), V(OX, b[1] + th, b[0] * side), V(-OX, b[1] + th, b[0] * side)]
            if mat == "nord":
                uv = [(-OX / 1.6, .745), (OX / 1.6, .745), (OX / 1.6, 0.0 if rows == 3 else 0.25), (-OX / 1.6, 0.0 if rows == 3 else 0.25)]
            else:
                uv = [(c[0] * 0.5, c[2] * 0.62) for c in q]
            if side < 0:
                q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
            m.quad(*q, *uv, mat, tint)
            for sx in [e for e, on in zip((1, -1), ends) if on]:          # tabua do oitao
                w = 0.13
                p0, p1 = V(sx * (OX + 0.02), a[1] + th * .5, a[0] * side), V(sx * (OX + 0.02), b[1] + th * .5, b[0] * side)
                u_ = V(0, w * 1.25, 0)
                L = np.linalg.norm(p1 - p0) / 1.04
                q = [p0 - u_, p1 - u_, p1 + u_, p0 + u_]
                uv = [(0, .99), (L, .99), (L, .76), (0, .76)]
                if np.cross(q[1] - q[0], q[2] - q[0])[0] * sx < 0:
                    q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
                m.quad(*q, *uv, "nord", V(trim))
        a = pts[0]                                                        # testeira
        q = [V(-OX, a[1] - 0.14, a[0] * side), V(OX, a[1] - 0.14, a[0] * side), V(OX, a[1] + th, a[0] * side), V(-OX, a[1] + th, a[0] * side)]
        uv = [(0, .4), (OX * 2 * WU, .4), (OX * 2 * WU, .33), (0, .33)]
        if side < 0:
            q = [q[1], q[0], q[3], q[2]]; uv = [uv[1], uv[0], uv[3], uv[2]]
        m.quad(*q, *uv, "wood", V(trim))
    for sx, on in ((1, heads[0]), (-1, heads[1])):
        if on:
            ex, ey = V(sx, 0, 0), V(0, 1, 0)
            for t in earclip([(x * hs, y * hs) for x, y in DRAGON2]):
                P = [V(sx * (OX - 0.02), pts[-1][1], 0) + ex * DRAGON2[i][0] * hs + ey * DRAGON2[i][1] * hs for i in t]
                m.tri(P, [(0, .4)] * 3, "wood", V(trim)); m.tri(P[::-1], [(0, .4)] * 3, "wood", V(trim))


def _fbox(m, c, half, mat, tint, faces="xXzZy", uvs=0.55):
    flat_box(m, c, ((1, 0, 0), (0, 1, 0), (0, 0, 1)), half, None, faces, mat, uvs, tint)


def _fgable(m, HX, HZ, y0, roof, tint):
    for sx in (1, -1):
        a, b, c = V(sx * HX, y0, HZ), V(sx * HX, y0, -HZ), V(sx * HX, roof(0) - 0.02, 0)
        p = [a, b, c] if sx > 0 else [b, a, c]
        m.tri(p, [(0, 0.005), (0, 0.305), (roof(0) * WU, .16)], "wood", V(tint))


def _fwin(m, x, y, z, w, h, s, tint, g=0.44):
    """venezianas abertas dos dois lados do vidro (g = parte da largura que e vidro)"""
    for a, b in ((-w / 2, -w / 2 * g), (w / 2 * g, w / 2)):
        q = [V(x + a * s, y - h / 2, z), V(x + b * s, y - h / 2, z), V(x + b * s, y + h / 2, z), V(x + a * s, y + h / 2, z)]
        m.quad(*q, (0, .01), (0, .3), (h * WU, .3), (h * WU, .01), "wood", tint, cast=False)


def _fdoor(m, HZ, y0, w, h, tint):
    m.quad(V(-w / 2, y0, HZ + .1), V(w / 2, y0, HZ + .1), V(w / 2, y0 + h, HZ + .1), V(-w / 2, y0 + h, HZ + .1), (0, .33), (0, .6), (h * WU, .6), (h * WU, .33), "wood", tint)


def longe_toras():
    m = M(11); tone, trim = V(0.90, 0.97, 1.08), V(0.96, 0.95, 0.98)
    HX, HZ, Y0, YT = 2.88, 2.04, 0.42, 2.82
    prof = curve(2.10 + 0.62, YT - 0.34, 2.72, 0.80); roof = prof_y(prof)       # o mesmo telhado da versao de perto
    _fbox(m, (0, -0.2, 0), (HX + .05, .64, HZ + .05), "stone", V(1, 1, 1), "xXzZ")
    for A, B, o in (((-HX, HZ), (HX, HZ), (0, 1)), ((HX, -HZ), (-HX, -HZ), (0, -1)), ((HX, HZ), (HX, -HZ), (1, 0)), ((-HX, -HZ), (-HX, HZ), (-1, 0))):
        _quadwall(m, A, B, o, Y0, YT + .1, 8, LIGHT, tone)
    _fgable(m, HX, HZ, YT + .1, roof, tone)
    for x in (-1.86, 1.86):
        _fwin(m, x, 1.76, HZ + .05, 1.62, 0.86, 1, V(0.95, 0.80, 0.72))
    _fwin(m, 0, 1.76, -HZ - .05, 1.62, 0.86, -1, V(0.95, 0.80, 0.72))
    _fdoor(m, HZ, Y0, 1.3, 2.05, trim * 0.85)
    _farroof(m, prof, 3.35, 4, V(1.10, 1.02, 0.92), heads=(0, 0), trim=trim)
    a, b = V(prof(0.86)), V(prof(1.0))
    for sx in (1, -1):                                    # as tabuas do oitao cruzadas na cumeeira
        for s in (1, -1):
            f = unit(V(0, b[1] - a[1], (b[0] - a[0]) * s)); w = V(0, -f[2], f[1]) * 0.13
            A = V(sx * 3.40, b[1] - 0.05, 0); B = A + f * 0.80
            q = [A - w, B - w * 1.5, B + w * 1.5, A + w]
            m.quad(*q, (0, .01), (.2, .01), (.2, .15), (0, .15), "wood", trim)
            m.quad(*q[::-1], (0, .15), (.2, .15), (.2, .01), (0, .01), "wood", trim)
    _fbox(m, (1.75, 5.1, -.75), (.36, .75, .36), "stone", V(1, 1, 1))
    _fbox(m, (1.98, 0.5, HZ + .22), (.86, .5, .18), "wood", V(1.0, 0.94, 0.86), "xXzy", 0.4)
    return m


def longe_tabuas(tone=(0.98, 0.94, 0.94), st=(0.62, 0.86, 1.10), pedra=False):
    m = M(23); trim = V(0.94, 0.95, 1.0)
    HX, HZ, Y0, YT = 2.83, 2.06, 0.42, 2.86
    prof = curve(2.74, YT - 0.36, 2.95, 0.70); roof = prof_y(prof)
    _fbox(m, (0, -0.2, 0), (HX + .05, .64, HZ + .05), "stone", V(1, 1, 1), "xXzZ")
    for A, B, o, n in (((-HX, HZ), (HX, HZ), (0, 1), 8), ((HX, -HZ), (-HX, -HZ), (0, -1), 8), ((HX, HZ), (HX, -HZ), (1, 0), 6), ((-HX, -HZ), (-HX, HZ), (-1, 0), 6)):
        if pedra:
            stone_wall(m, A, B, o, Y0, roof(HZ), seg=9, vseg=9)
        else:
            _quadwall(m, A, B, o, Y0, roof(HZ), n, LIGHT, tone, "plank")
    _fgable(m, HX, HZ, roof(HZ), roof, tone)
    for sx in (-1, 1):
        for sz in (-1, 1):
            if not pedra:
                _fbox(m, (sx * HX, 1.65, sz * HZ), (.15, 1.2, .15), "wood", trim, ("x" if sx > 0 else "X") + ("z" if sz > 0 else "Z"), 0.2)
    for x in (-1.84, 1.84):
        _fwin(m, x, 1.74, HZ + .05, 1.55, 0.92, 1, V(st))
    _fwin(m, 0, 1.74, -HZ - .05, 1.55, 0.92, -1, V(st))
    _fdoor(m, HZ, Y0, 1.35, 2.0, trim * 0.85)
    _farroof(m, prof, HX + .5, 4, V(1, 1, 1), hs=0.72, trim=V(1, 1, 1))
    _fbox(m, (1.75 if pedra else -1.75, 5.0, -.75), (.36, .8, .36), "stone", V(1, 1, 1))
    return m


def longe_taverna():
    m = M(41); tone, trim = V(0.98, 1.0, 1.06), V(0.96, 0.96, 1.0)
    HX, HZ, Y0, YT = 4.75, 2.86, 0.50, 3.06
    prof = curve(3.70, YT - 0.42, 4.15, 0.66); roof = prof_y(prof)
    _fbox(m, (0, -0.2, 0), (HX + .05, .7, HZ + .05), "stone", V(1, 1, 1), "xXzZ")
    for A, B, o in (((-HX, HZ), (HX, HZ), (0, 1)), ((HX, -HZ), (-HX, -HZ), (0, -1)), ((HX, HZ), (HX, -HZ), (1, 0)), ((-HX, -HZ), (-HX, HZ), (-1, 0))):
        _quadwall(m, A, B, o, Y0, YT + .15, 8, LIGHT, tone)
    _fgable(m, HX, HZ, YT + .15, roof, tone)
    for x in (-3.3, 3.3):
        _fwin(m, x, 1.88, HZ + .05, 2.5, 0.92, 1, V(0.80, 0.44, 0.42), 0.52)
    for x in (-2.4, 2.4):
        _fwin(m, x, 1.88, -HZ - .05, 1.7, 0.92, -1, V(0.80, 0.44, 0.42), 0.44)
    _fdoor(m, HZ, Y0, 2.2, 2.3, trim * 0.85)
    _farroof(m, prof, 5.27, 4, V(1, 1, 1), hs=1.0, trim=V(1, 1, 1))
    LX, ZF, ZW, YF = 1.72, 2.92 + 1.62, 2.92 + 0.64, 3.10
    pp = curve(LX + 0.52, 4.78, 2.55, 0.74); lr = prof_y(pp)
    for sx in (1, -1):
        _fbox(m, (sx * LX, 2.6, ZF - .08), (.1, 2.5, .1), "wood", trim, "xXzZ", 0.2)
        stone_wall(m, (sx * LX, ZW), (sx * LX, 1.3), (sx, 0), YF, lr(LX), mat="wood", uvs=0.2, tint=tone * .8, seg=9, vseg=9)
    _fbox(m, (0, YF, ZF - .04), (LX + .12, .15, .1), "wood", trim, "zyYxX", 0.2)
    carve(m, (-LX - .12, YF + .02, ZF + .08), (LX + .12, YF + .02, ZF + .08), (0, 0, 1), .27, .05, back=False, ends=False, seg=1)
    carve(m, (-LX, YF + .86, ZF - .05), (LX, YF + .86, ZF - .05), (0, 0, 1), .24, .06, back=True, ends=False, seg=1)
    m.quad((-LX, YF - .1, HZ), (LX, YF - .1, HZ), (LX, YF - .1, ZF), (-LX, YF - .1, ZF), (0, .1), (1, .1), (1, .3), (0, .3), "wood", tone * .8)
    p = [V(-LX, YF, ZW), V(LX, YF, ZW), V(LX, lr(LX), ZW), V(0, lr(0), ZW), V(-LX, lr(LX), ZW)]
    for a, b, c in ((0, 1, 2), (0, 2, 3), (0, 3, 4)):
        m.tri([p[a], p[b], p[c]], [(p[k][1] * WU, .005 + (p[k][0] + LX) / LX / 2 * .3) for k in (a, b, c)], "wood", tone * .62)
    for i, x in enumerate((-1.02, 0.0, 1.02)):
        a, b = ((V(150, 34, 28), V(212, 190, 146)), (V(38, 66, 104), V(206, 186, 140)))[i % 2]
        for k in range(6):
            t0, t1 = k * np.pi / 3, (k + 1) * np.pi / 3
            c = V(x, YF + .5, ZF + .05)
            m.tri([c, c + V(np.cos(t0), np.sin(t0), 0) * .33, c + V(np.cos(t1), np.sin(t1), 0) * .33], [(0, 0)] * 3, "flat", a if k % 2 else b)
    zb, zf = 0.55, ZF + 0.42
    m.X = (ROT(-np.pi / 2), V(0, 0, (zb + zf) / 2))
    _farroof(m, pp, (zf - zb) / 2, 2, V(1, 1, 1), hs=0.95, heads=(1, 0), ends=(1, 0), trim=V(1, 1, 1))
    m.X = None
    yr = roof(0)
    _fbox(m, (0, yr + .2, 0), (.5, .65, .42), "wood", tone * .9, "xXzZ", 0.2)
    _farroof(m, curve(0.86, yr + 0.62, 1.05, 0.6), 0.86, 1, V(1, 1, 1), heads=(0, 0), trim=V(1, 1, 1))
    x = 4.72 + .42
    _fbox(m, (x, 1.35, -.2), (.4, 1.95, .8), "stone", V(1, 1, 1), "xXzZy")
    _fbox(m, (x, 5.4, -.2), (.36, 2.2, .36), "stone", V(1, 1, 1), "xXzZy")
    w, h, k = .56, .36, V(0, YF - .20 - .144 - .36, ZF)
    m.quad(k + V(-w, -h, 0), k + V(w, -h, 0), k + V(w, h, 0), k + V(-w, h, 0), (0, .35), (.5, .35), (.5, .5), (0, .5), "wood", V(.8, .82, .86))
    for t in earclip(BOAR):
        m.tri([k + V(BOAR[i][0] * .8, BOAR[i][1] * .8, 0.02) for i in t], [(0, 0)] * 3, "flat", GOLD)
    return m


def from_kit(fn, kit, near=True, extra=None):
    """objeto de build_props.py com a luz assada por vertice (mesma malha)"""
    o = fn(kit, near)
    m = M(3)
    for p, uv, mat, k in zip(o.P, o.UV, o.M, o.K):
        tx, base, lit = bp.MAT[mat]
        MAT["_" + mat] = (tx, V(base))
        m.tri(p, uv, "_" + mat, V(1, 1, 1) * k)
    # os dois triangulos de cada face voltam a ser um quadrilatero
    i = 0
    while i + 1 < len(m.P):
        a, b = m.P[i], m.P[i + 1]
        if m.T[i] == m.T[i + 1] and np.allclose(a[0], b[0]) and np.allclose(a[2], b[1]) and np.allclose(m.UV[i][0], m.UV[i + 1][0]) \
                and np.allclose(m.UV[i][2], m.UV[i + 1][1]) and np.dot(m.N[i][0], m.N[i + 1][0]) > 0.99:
            m.Q.append(i); i += 2
        else:
            i += 1
    if extra:
        extra(m)
    return m


def bottle(m, c, r, h, col, n=5):
    """frasco de pocao: bojo, gargalo e rolha"""
    c = V(c); col = V(col); a0 = m.r.rand()
    R = [(0.75, 0.0), (1.0, 0.18), (1.0, 0.50), (0.38, 0.72), (0.38, 0.92)]
    pt = lambda i, k: c + V(np.sin(a0 + i * 2 * np.pi / n) * r * R[k][0], R[k][1] * h, np.cos(a0 + i * 2 * np.pi / n) * r * R[k][0])
    for i in range(n):
        for k in range(1, 4):
            m.quad(pt(i, k), pt(i + 1, k), pt(i + 1, k + 1), pt(i, k + 1), (0, 0), (1, 0), (1, 1), (0, 1), "flat", col * (0.8 + 0.4 * (i % 2)) if k < 3 else V(196, 180, 146))
        m.tri([pt(i, 0), pt(i + 1, 0), pt(i + 1, 1)], [(0, 0)] * 3, "flat", col * 0.7); m.tri([pt(i, 0), pt(i + 1, 1), pt(i, 1)], [(0, 0)] * 3, "flat", col * 0.7)
        m.tri([pt(i, 4), pt(i + 1, 4), c + V(0, h, 0)], [(0, 0)] * 3, "flat", V(120, 92, 60))


def stall_goods(m):
    r = m.r
    C = [V(176, 40, 34), V(44, 78, 160), V(60, 130, 62), V(200, 150, 52), V(176, 40, 34), V(108, 56, 140)]
    for i, col in enumerate(C):
        bottle(m, (-1.02 + 0.24 * i, 1.03, -0.16 + 0.2 * (i % 2)), 0.075, 0.27, col)
    for i in range(3):                                # paes
        a, b = 0.60 + 0.21 * i, 0.12 - 0.12 * (i % 2)
        flat_box(m, (a, 1.075, b), ((1, 0, 0.3), (0, 1, 0), (-0.3, 0, 1)), (0.085, 0.045, 0.13), V(186, 128, 66), "xXzZy", jit=0.018)


def sem_telhado(fn, ymin):
    """o objeto antigo sem o telhado de tabuas (kwear acima de ymin)"""
    def g(kit, near):
        o = fn(kit, near)
        keep = [i for i in range(len(o.P)) if not (o.M[i] == "kwear" and o.P[i][:, 1].min() > ymin)]
        for a in ("P", "UV", "M", "K"):
            setattr(o, a, [getattr(o, a)[i] for i in keep])
        return o
    return g


def well_extra(m):
    prof = curve(0.98, 2.10, 0.62, 0.8)
    for side in (1, -1):
        shingles(m, prof, -1.28, 1.28, side, moss=0.8, seg=1.3, space=0.30, h=0.40)
        soffit(m, prof, -1.28, 1.28, side, V(0.9, 0.9, 0.9), nu=2, nv=2, back=True)
        for sx in (1, -1):
            a, b = prof(0), prof(1)
            carve(m, (sx * 1.30, a[1] - .02, a[0] * side), (sx * 1.30, b[1] - .02, b[0] * side), (sx, 0, 0), 0.17, 0.05, V(1, 1, 1), back=True, seg=1)     # o avesso aparece por baixo do telhadinho


def forge_extra(m):
    from build_fogueira import brasas_forja
    brasas_forja(m)
    # telheiro de uma agua: as fileiras sobem para o fundo
    prof = lambda t: (1.62 - 2.66 * t, 2.49 + 0.95 * t)
    ln = np.hypot(2.66, 0.95)
    rows = 8
    m0 = len(m.P)
    shingles_shed(m, prof, -2.80, 2.50, rows, ln)
    q = [V(2.45, 2.44, 1.6), V(-2.75, 2.44, 1.6), V(-2.75, 3.36, -1.0), V(2.45, 3.36, -1.0)]
    b = [p + V(0, 0.018, 0) for p in (q[1], q[0], q[3], q[2])]
    m.quad(*b, (0, .1), (1, .1), (1, .3), (0, .3), "wood", V(0.34, 0.33, 0.34), nv=2, cast=False)
    for i in range(5):
        x = -2.5 + 4.7 * i / 4
        beam(m, (x, 2.38, 1.55), (x, 3.29, -0.98), 0.09, 0.12, tint=V(.85, .88, .95), caps=(0, 1), seg=1, faces="sSU")
    m.quad(*q, (2.4, .005), (0, .005), (0, .3), (2.4, .3), "wood", V(.85, .88, .95), nu=4, nv=2, cast=False)
    beam(m, (-2.80, 2.44, 1.60), (2.50, 2.44, 1.60), 0.06, 0.14, tint=V(.95, .95, 1.0), seg=3)


def shingles_shed(m, prof, x0, x1, rows, L):
    h, sp = 0.45, L / rows
    nn = unit(V(0.95, 2.66))
    for i in range(rows):
        a, b = V(prof(i / rows)), V(prof(min(1, (i * sp + h) / L)))
        lo, hi = a + nn * 0.05, b + nn * 0.008
        r = (i * 2 + m.r.randint(2)) % 3
        v0, v1 = r / 4.0 + 0.005, (r + 1) / 4.0 - 0.005
        u0 = m.r.rand(); ns = 4
        for j in range(ns):
            xs = [x0 + (x1 - x0) * e / ns for e in (j, j + 1)]
            k = m.r.uniform(0.86, 1.08)
            m.quad(V(xs[0], lo[1], lo[0]), V(xs[1], lo[1], lo[0]), V(xs[1], hi[1], hi[0]), V(xs[0], hi[1], hi[0]),
                   (u0 + xs[0] / 1.6, v1), (u0 + xs[1] / 1.6, v1), (u0 + xs[1] / 1.6, v0), (u0 + xs[0] / 1.6, v0), "nord", V(1, 1, 1) * k)


def poco(kit, near=True):
    return from_kit(sem_telhado(bp.well, 2.0) if near else bp.well, kit, near, well_extra if near else None)


def forja(kit, near=True):
    from build_fogueira import brasas_forja
    if not near:
        return from_kit(bp.forge, kit, False, lambda m: brasas_forja(m, False))

    def alto(kit, near):                              # postes de tras mais altos: telheiro mais inclinado
        o = sem_telhado(bp.forge, 2.2)(kit, near)
        o.P = [np.where((p[:, 1:2] > 2.9) & (np.abs(p[:, :1]) > 1.9), p + V(0, 0.27, 0), p) for p in o.P]
        return o
    return from_kit(alto, kit, True, forge_extra)


def banca(kit, near=True):
    if not near:
        return from_kit(bp.stall, kit, False)

    def limpa(kit, near):                             # sem os vidrinhos quadrados; tampo mais claro
        o = bp.stall(kit, near)
        keep = [i for i in range(len(o.P)) if not (o.P[i][:, 1].min() > 1.02 and o.P[i][:, 1].max() < 1.4 and o.M[i] in ("red", "blue", "green", "gold", "cream"))]
        for a in ("P", "UV", "M", "K"):
            setattr(o, a, [getattr(o, a)[i] for i in keep])
        o.K = [k * (1.9 if p[:, 1].min() > 1.02 and p[:, 1].max() < 1.04 else 1.35 if p[:, 1].max() < 1.1 else 1.0) for k, p in zip(o.K, o.P)]
        return o
    return from_kit(limpa, kit, True, stall_goods)


# ---------------- beira da estrada ----------------
def cerca(near=True):
    """cerca de varas: 4 m ao longo de x, tres moiroes tortos e duas varas por vao, uma por cima da outra nas pontas"""
    m = M(12)
    r = m.r
    t = V(0.88, 0.94, 1.02)
    for i, x in enumerate((-1.92, 0.0, 1.92)):
        lx, lz = r.uniform(-0.05, 0.05), r.uniform(-0.05, 0.05)
        h = r.uniform(1.02, 1.16)
        beam(m, (x, -0.3, 0), (x + lx, h, lz), 0.12, 0.12, tint=t * r.uniform(0.9, 1.08), caps=(0, 0) if near else (0, 1), seg=1)
        if near:                                          # ponta chanfrada
            beam(m, (x + lx, h, lz), (x + lx, h + 0.09, lz), 0.12, 0.12, w1=0.03, h1=0.03, tint=t * 1.05, caps=(0, 0), seg=1)
    for k in range(2):
        a, b = (-2.06, 0.10) if k == 0 else (-0.10, 2.06)
        for y in (0.42, 0.84):
            y0, y1 = y + r.uniform(-0.05, 0.05), y + r.uniform(-0.05, 0.05)
            z = 0.085 * (1 if k == 0 else -1)
            beam(m, (a, y0, z), (b, y1, z + r.uniform(-0.02, 0.02)), 0.055, 0.12, up=(0, 1, 0), strip=LIGHT if (k + int(y * 10)) % 2 else DARK,
                 tint=t * r.uniform(0.92, 1.12), caps=(1, 1) if near else (0, 0), seg=2 if near else 1)
    return m


def poste_placa(near=True):
    """poste das placas: madeira com ponta, calcado com pedras"""
    m = M(7)
    t = V(0.92, 0.95, 1.0)
    beam(m, (0, -0.3, 0), (0, 2.16, 0), 0.13, 0.13, tint=t, caps=(0, 0), seg=2 if near else 1)
    beam(m, (0, 2.16, 0), (0, 2.34, 0), 0.17, 0.17, w1=0.02, h1=0.02, tint=t * 0.85, caps=(1, 0), seg=1)
    if near:
        beam(m, (0, 2.06, 0), (0, 2.12, 0), 0.165, 0.165, tint=t * 0.7, caps=(1, 1), seg=1)
        for i in range(5):
            a = i * 1.257 + 0.3
            stone(m, (np.cos(a) * 0.17, 0.03, np.sin(a) * 0.17), (0.20, 0.20, 0.17), -a + m.r.uniform(-0.4, 0.4), 0.022, "xXzZy")
    return m


def tabua_placa(near=True):
    """tabua em seta, para +z, no meio da altura em y = 0"""
    m = M(8)
    pts = [(0.03, -0.125), (0.92, -0.125), (0.92, -0.165), (1.17, 0.0), (0.92, 0.165), (0.92, 0.125), (0.03, 0.125), (0.075, 0.0)]
    pts = pts if near else [(0.03, -0.125), (0.95, -0.125), (1.17, 0.0), (0.95, 0.125), (0.03, 0.125)]
    extrude(m, pts, (0, 0, 0), (0, 0, 1), (0, 1, 0), 0.05, V(1.45, 1.42, 1.35), uvs=0.5, edge=0.9)
    return m


def poste_lampiao(near=True):
    """poste com lampiao na entrada das vilas"""
    m = M(9)
    t = V(0.88, 0.92, 1.0)
    beam(m, (0, -0.3, 0), (0, 2.55, 0), 0.16, 0.16, w1=0.13, h1=0.13, tint=t, caps=(0, 1), seg=3 if near else 1)
    if near:
        for i in range(5):
            a = i * 1.257
            stone(m, (np.cos(a) * 0.20, 0.05, np.sin(a) * 0.20), (0.24, 0.26, 0.20), -a + m.r.uniform(-0.4, 0.4), 0.025, "xXzZy")
        beam(m, (0, 2.40, -0.12), (0, 2.46, 0.62), 0.09, 0.10, tint=t, caps=(1, 1), seg=1)
        beam(m, (0, 1.98, 0.06), (0, 2.38, 0.42), 0.07, 0.08, tint=t, caps=(0, 0), seg=1)
        carve(m, (0, 1.20, 0.078), (0, 1.80, 0.076), (0, 0, 1), 0.13, 0.03, V(1, 1, 1), back=False, ends=False, seg=1)
        lantern(m, (0, 2.46, 0.10), (0, 0, 1), arm=0.36, s=1.25)
    else:
        beam(m, (0, 2.42, -0.1), (0, 2.46, 0.6), 0.09, 0.10, tint=t, caps=(0, 0), seg=1)
        flat_box(m, (0, 2.13, 0.55), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), (0.10, 0.20, 0.10), IRON, "xXzZy")
        m.lamps.append(V(0, 2.13, 0.55))
    return m


def modelos(kit):
    """nome em src/props.h, perto, longe (None = nao aparece de longe)"""
    luz = lambda f, src: (lambda: _com_luz(f(), src()))
    return [
        ("HOUSE", casa_toras, luz(longe_toras, casa_toras)),
        ("HOUSE2", lambda: casa_tabuas(porch=False), luz(longe_tabuas, lambda: casa_tabuas(porch=False))),
        ("HOUSE3", casa_pedra, luz(lambda: longe_tabuas((0.86, 0.84, 0.84), (0.70, 0.72, 0.80), True), casa_pedra)),
        ("TAVERN", taverna, luz(longe_taverna, taverna)),
        ("SIGN_SHOP", placa_armazem, None), ("SIGN_SMITH", placa_ferraria, None),
        ("FENCE", cerca, lambda: cerca(False)),
        ("CRATE", lambda: from_kit(bp.crate, kit), lambda: from_kit(bp.crate, kit, False)),
        ("WELL", lambda: poco(kit), lambda: poco(kit, False)),
        ("STALL", lambda: banca(kit), lambda: banca(kit, False)),
        ("FORGE", lambda: forja(kit), lambda: forja(kit, False)),
        ("TABLE", lambda: from_kit(bp.table, kit), lambda: from_kit(bp.table, kit, False)),
        ("BARREL", lambda: from_kit(bp.barrel, kit), lambda: from_kit(bp.barrel, kit, False)),
        ("POST", poste_placa, lambda: poste_placa(False)), ("BOARD", tabua_placa, lambda: tabua_placa(False)),
        ("LAMPPOST", poste_lampiao, lambda: poste_lampiao(False)),
    ]


def _com_luz(far, near):
    """a versao de longe recebe a luz dos mesmos lampioes e janelas"""
    far.lamps, far.wins = near.lamps, near.wins
    return far
