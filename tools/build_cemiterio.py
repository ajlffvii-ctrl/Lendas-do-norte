"""Cemiterio nordico (geometria propria): pedras com runas, lapides, cruzes, covas, o tumulo do chefe com a tampa solta, muro de
pedra seca, portal de madeira com telhado de taubilhas, arvores secas e velas. Usa as pecas de build_casas.py e a folha TX_LAPIDE
(tools/make_textures.py, tex_lapide). Entra em src/prop_data.c por tools/build_props.py.

Frente de cada modelo = +z (o lado do portao, de onde o jogador chega).
"""
import numpy as np
import build_casas as bc
from build_casas import V, M, unit, g, beam, flat_box, stone, extrude, earclip, inset, carve, roof_shingle, curve, lantern, dragon, IRON

TX = bc.TX
bc.MAT["lap"] = (TX["TX_LAPIDE"], g("lapide"))
bc.MAT["rocha"] = (TX["TX_ROCK"], V(128, 126, 117))
bc.MAT["terra"] = (TX["TX_DIRT"], V(84, 64, 44))
bc.MAT["casca"] = (TX["TX_BARK"], V(112, 106, 98))
X, Y, Z = V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)
RUNA, LAJE, TAMPA, CAVEIRA, GRADE, FRISO = ((0, 0, 44, 84), (44, 0, 84, 52), (84.5, 0.5, 123.5, 75.5), (45, 53, 67, 75),
                                            (0.5, 86.5, 47.5, 127.5), (50.5, 112.5, 109.5, 125.5))


def reg(r, s, t):
    """ponto (s, t) de 0 a 1 (t para cima) dentro da regiao r da folha"""
    return ((r[0] + (r[2] - r[0]) * s) / 128.0, (r[3] - (r[3] - r[1]) * t) / 128.0)


def lisa(p, q):
    """pedra sem desenho (TX_ROCK, que repete): p e q em metros"""
    return (p * 0.55, q * 0.55)


def placa(m, pts, O, ex, ey, th, r=None, tint=(1, 1, 1), bevel=0.03, back=True, box=None, edge=0.92):
    """pedra chata: contorno pts (anti-horario) no plano ex, ey; a frente (lado de ex x ey) leva a regiao r da folha"""
    O, ex, ey = V(O), unit(ex), unit(ey)
    ez = np.cross(ex, ey)
    P = np.asarray(pts, float)
    I = inset(P, bevel) if bevel else P
    x0, y0, x1, y1 = box if box else (*P.min(0), *P.max(0))
    W = lambda p, z: O + ex * p[0] + ey * p[1] + ez * z
    f = (lambda p: reg(r, np.clip((p[0] - x0) / (x1 - x0), 0, 1), np.clip((p[1] - y0) / (y1 - y0), 0, 1))) if r else (lambda p: lisa(p[1], p[0]))
    t = np.asarray(tint, float)
    for k in earclip(I):
        m.tri([W(I[i], th / 2) for i in k], [f(I[i]) for i in k], "lap" if r else "rocha", t)
        if back:
            m.tri([W(I[i], -th / 2) for i in k[::-1]], [lisa(I[i][1] + .3, I[i][0]) for i in k[::-1]], "rocha", t * 0.95)
    n = len(P)
    s = 0.0
    zf = th / 2 - bevel * 0.8
    for i in range(n):
        j = (i + 1) % n
        ln = np.linalg.norm(P[j] - P[i])
        a, b = s, s + ln
        s = b
        m.quad(W(P[i], -zf), W(P[j], -zf), W(P[j], zf), W(P[i], zf), lisa(a, 0), lisa(b, 0), lisa(b, th), lisa(a, th), "rocha", t * edge)
        if bevel:
            m.quad(W(P[i], zf), W(P[j], zf), W(I[j], th / 2), W(I[i], th / 2), lisa(a, th), lisa(b, th), lisa(b, th + .06), lisa(a, th + .06), "rocha", t * 1.12)
            if back:
                m.quad(W(I[i], -th / 2), W(I[j], -th / 2), W(P[j], -zf), W(P[i], -zf), lisa(a, .06), lisa(b, .06), lisa(b, 0), lisa(a, 0), "rocha", t)


def tilt(m, ax=0.0, az=0.0, ay=0.0, d=(0, 0, 0)):
    """inclina o que for desenhado daqui em diante (pedra que cedeu com o tempo)"""
    cx, sx, cz, sz, cy, sy = np.cos(ax), np.sin(ax), np.cos(az), np.sin(az), np.cos(ay), np.sin(ay)
    Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]); Rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    m.X = (Ry @ Rx @ Rz, V(d))


def tufos(m, pts, k=1.0):
    bc.tufts(m, [V(p) for p in pts], size=(0.26, 0.40), tint=V(0.72, 0.74, 0.58) * k)


# ---------------- lapides ----------------
def pedra_runas(near=True):
    m = M(3)
    pts = [(-.52, -.3), (.54, -.3), (.58, .45), (.56, 1.1), (.46, 1.62), (.26, 1.98), (-.02, 2.12), (-.28, 2.02), (-.48, 1.66), (-.57, 1.1), (-.56, .4)]
    if not near:
        pts = [(-.52, -.3), (.54, -.3), (.56, 1.1), (.26, 1.98), (-.28, 2.02), (-.57, 1.1)]
    tilt(m, -0.05, 0.035)
    placa(m, pts, (0, 0, 0), X, Y, 0.34, RUNA, bevel=0.06 if near else 0.0, box=(-.58, -.02, .58, 2.12), back=True)
    m.X = None
    if near:
        for x, z, s in ((-.42, .30, .26), (.10, .34, .20), (.50, .24, .30), (-.62, -.05, .22), (.30, -.32, .28)):
            stone(m, (x, .04, z), (s, .22, s * .8), m.r.uniform(0, 3), .03, "xXzZy", 0.9)
        tufos(m, [(-.72, 0, .22), (.76, 0, .02), (.25, 0, .42)])
    return m


def _arco(w, h, r, n):
    a = np.linspace(0, np.pi, n)
    return [(-w, -.25), (w, -.25)] + [(w * np.cos(t), h + r * np.sin(t)) for t in a]


def lapide(near=True):
    m = M(4)
    tilt(m, -0.07, -0.04)
    placa(m, _arco(.40, .66, .40, 7 if near else 4), (0, 0, 0), X, Y, 0.17, LAJE, bevel=0.03 if near else 0.0, box=(-.40, -.04, .40, 1.06), back=True)
    m.X = None
    if near:
        stone(m, (0, .02, .02), (1.02, .20, .42), 0.03, .02, "xXzZy", 0.95)
        tufos(m, [(-.60, 0, .16), (.55, 0, .20)])
    return m


def lapide_quebrada(near=True):
    m = M(5)
    tilt(m, -0.10, 0.09)
    placa(m, [(-.40, -.25), (.40, -.25), (.40, .30), (.16, .42), (.02, .36), (-.20, .58), (-.40, .52)], (0, 0, 0), X, Y, 0.17, LAJE,
          bevel=0.025 if near else 0.0, box=(-.40, -.04, .40, 1.06), back=True)
    if near:                                     # o pedaco de cima, caido na frente
        m.X = None
        tilt(m, -1.42, 0.0, 0.5, (.16, .12, .62))
        placa(m, [(-.36, -.20), (-.16, .02), (.02, -.20), (.18, -.14), (.40, -.24), (.40, .06), (.28, .30), (0, .42), (-.28, .30), (-.40, .06)], (0, 0, 0), X, Y, 0.16, LAJE,
              bevel=0.025, box=(-.40, -.64, .40, .46))
        m.X = None
        stone(m, (-.05, .02, .02), (.98, .18, .40), -0.05, .02, "xXzZy", 0.9)
        tufos(m, [(.62, 0, .1), (-.5, 0, .3)])
    m.X = None
    return m


def cruz_pedra(near=True):
    """cruz com anel, das mais antigas"""
    m = M(6)
    tilt(m, 0.05, -0.045)
    w, W = .085, .125
    c = 1.06                                      # altura do cruzamento
    pts = [(-W * 1.15, -.25), (W * 1.15, -.25), (w, c - .10), (.38, c - W), (.38, c + W), (w, c + .10), (W, c + .40), (-W, c + .40), (-w, c + .10),
           (-.38, c + W), (-.38, c - W), (-w, c - .10)]
    placa(m, pts, (0, 0, 0), X, Y, 0.17, None, bevel=0.022 if near else 0.0, tint=(1.05, 1.04, 1.0), back=True)
    if near:
        R0, R1, z = .215, .30, .055
        for q in range(4):
            for k in range(2):
                a0, a1 = np.pi / 2 * q + .30 + k * .485, np.pi / 2 * q + .30 + (k + 1) * .485
                P = lambda a, r, zz: V(r * np.cos(a), c + r * np.sin(a), zz)
                uv = [lisa(a0, 0), lisa(a1, 0), lisa(a1, .1), lisa(a0, .1)]
                t = V(1, 1, .97)
                m.quad(P(a0, R0, z), P(a0, R1, z), P(a1, R1, z), P(a1, R0, z), *uv, "rocha", t)
                m.quad(P(a1, R0, -z), P(a1, R1, -z), P(a0, R1, -z), P(a0, R0, -z), *uv, "rocha", t * .95)
                m.quad(P(a0, R1, z), P(a0, R1, -z), P(a1, R1, -z), P(a1, R1, z), *uv, "rocha", t * .95)
                m.quad(P(a1, R0, z), P(a1, R0, -z), P(a0, R0, -z), P(a0, R0, z), *uv, "rocha", t * .8)
        m.X = None
        for y, s in ((.03, .74), (.16, .52)):
            stone(m, (0, y, 0), (s, .17, s * .82), .06, .02, "xXzZy", 0.95)
        tufos(m, [(-.5, 0, .26), (.48, 0, .24)])
    m.X = None
    return m


def cruz_madeira(near=True):
    m = M(7)
    tilt(m, 0.03, 0.11)
    t = V(.74, .82, .94)
    beam(m, (0, -.3, 0), (0, 1.12, 0), .10, .07, up=Z, tint=t, caps=(0, 1), seg=2 if near else 1)
    beam(m, (-.33, .77, .065), (.33, .79, .065), .06, .10, tint=t * 1.08, caps=(1, 1), seg=1)
    if near:
        for a in (.6, -.6):                       # corda cruzada
            d = V(np.cos(a), np.sin(a), 0)
            flat_box(m, (0, .78, .098), (d, V(-d[1], d[0], 0), Z), (.075, .012, .010), V(150, 128, 88), "zyY")
        m.X = None
        tufos(m, [(-.22, 0, .14), (.26, 0, .10)])
    m.X = None
    return m


# ---------------- covas ----------------
def _terra(m, p, tint):
    uv = [(q[0] * .62 + .3, q[2] * .62 + abs(q[1]) * .3) for q in p]
    m.quad(*p, *uv, "terra", tint)


def cova(near=True):
    """monte de terra, 2 m ao longo de z, com pedras em volta"""
    m = M(8)
    nx, nz = (5, 6) if near else (2, 2)
    r = np.random.RandomState(2)
    H = np.zeros((nx + 1, nz + 1))
    P = {}
    for i in range(nx + 1):
        for j in range(nz + 1):
            x, z = -1 + 2 * i / nx, -1 + 2 * j / nz
            e = max(0, 1 - abs(x) ** 2.4) ** .7 * max(0, 1 - abs(z) ** 4) ** .8
            w = .50 * (1 - .22 * z * z)
            P[i, j] = V(x * w + r.uniform(-.03, .03) * (e > 0), .31 * e + r.uniform(-.03, .03) * (e > .2) - (.06 if e < .01 else 0), z * 1.02)
            H[i, j] = e
    for i in range(nx):
        for j in range(nz):
            q = [P[i, j], P[i, j + 1], P[i + 1, j + 1], P[i + 1, j]]
            _terra(m, q, [V(1, 1, 1) * (.86 + .28 * r.rand()) for _ in range(4)] if near else V(1, 1, 1))
    if near:
        for k in range(9):
            a = k * .698 + .3
            stone(m, (np.sin(a) * .62, .03, np.cos(a) * 1.13), (.26, .20, .20), a + r.uniform(-.5, .5), .035, "xXzZy")
        tufos(m, [(.72, 0, .5), (-.70, 0, -.35)], .95)
    return m


def cova_aberta(near=True):
    """a mesma cova depois que o morto saiu: buraco escuro com a terra revirada em volta, baixa e irregular"""
    m = M(9)
    r = np.random.RandomState(5)
    n = 18 if near else 8
    ring = []
    for k in range(n):
        a = 2 * np.pi * (k + r.uniform(-.18, .18)) / n
        s, c = np.sin(a), np.cos(a)
        j = r.uniform(.86, 1.22)
        top = r.uniform(.09, .24)
        ring.append((V(s * .98 * j, -.06, c * 1.52 * j), V(s * .74 * j, top * .72, c * 1.26 * j), V(s * .52, top, c * 1.02), V(s * .33, .075, c * .78)))
    q = lambda: V(1, 1, 1) * (.82 + .36 * r.rand())
    for k in range(n):
        A, B = ring[k], ring[(k + 1) % n]
        for e in ((0, 1), (1, 2)) if near else ((0, 2),):
            _terra(m, [A[e[0]], B[e[0]], B[e[1]], A[e[1]]], [q() for _ in range(4)])
        _terra(m, [A[2], B[2], B[3], A[3]], [q() * .9, q() * .9, V(.17, .15, .14), V(.17, .15, .14)])
        m.tri([V(0, .072, 0), A[3], B[3]], [(0, 0), (1, 0), (0, 1)], "flat", V(9, 7, 6), cast=False)
    if near:                                       # torroes e pedras espalhados
        for k in range(16):
            a, d = r.uniform(0, 6.28), r.uniform(.75, 1.55)
            s = r.uniform(.07, .19)
            c = (np.sin(a) * d * .85, s * .25 + max(0, .16 - .11 * d), np.cos(a) * d * 1.15)
            b = r.uniform(0, 3)
            flat_box(m, c, ((np.cos(b), 0, -np.sin(b)), Y, (np.sin(b), 0, np.cos(b))), (s * .6, s * .45, s * .5), None, "xXzZy", "stone" if k % 4 == 0 else "terra", .8, V(1.05, 1, .95) * r.uniform(.8, 1.15), .03)
    return m


# ---------------- tumulo do chefe ----------------
def tumulo(near=True):
    """fossa cercada de pedras e, atras, o monumento: pedra com runas entre dois pilares, verga com friso, caveira e dragoes"""
    m = M(10)
    r = m.r
    # fossa
    m.quad((-.86, .07, 1.5), (.86, .07, 1.5), (.86, .07, -1.5), (-.86, .07, -1.5), (0, 0), (1, 0), (1, 1), (0, 1), "flat", V(8, 6, 6), cast=False)
    if near:
        for s in (-1, 1):
            for k in range(4):
                stone(m, (s * 1.02, .12, -1.23 + .82 * k), (.38, .46, .78), r.uniform(-.05, .05), .03, "xXzZy")
        for z in (-1.68, 1.68):
            for k in range(3):
                stone(m, (-.74 + .74 * k, .12, z), (.70, .46, .36), r.uniform(-.05, .05), .03, "xXzZy")
    else:
        for s in (-1, 1):
            flat_box(m, (s * 1.02, .1, 0), (X, Y, Z), (.19, .24, 1.7), None, "xXzZy", "stone", .55, V(1, 1, 1))
    z0 = -2.55
    pil = (1.02, .30)
    for s in (-1, 1):
        flat_box(m, (s * 1.18, 1.05, z0), (X, Y, Z), (.27, 1.35, .27), None, "xXzZ", "stone", .55, V(1.02, 1, .96))
        flat_box(m, (s * 1.18, .16, z0), (X, Y, Z), (.36, .22, .36), None, "xXzZy", "rocha", .55, V(.95, .95, .92))
        flat_box(m, (s * 1.18, 2.46, z0), (X, Y, Z), (.34, .09, .34), None, "xXzZyY", "rocha", .55, V(1.05, 1.03, 1))
    # painel
    placa(m, [(-.86, -.2), (.86, -.2), (.86, 2.30), (-.86, 2.30)], (0, 0, z0 - .04), X, Y, .22, RUNA, V(.98, .97, .95), 0.0, True, (-.86, -.05, .86, 2.36))
    # verga em arco com o friso e a caveira
    a = np.linspace(-1, 1, 7 if near else 3)
    top = lambda x: 3.28 - .42 * x * x
    pts = [(-1.62, 2.55), (1.62, 2.55)] + [(1.62 * x, top(x)) for x in a[::-1]]
    placa(m, pts, (0, 0, z0), X, Y, .46, None, V(1.02, 1.0, .97), .05 if near else 0.0, True)
    zf = z0 + .236
    q = [V(-1.30, 2.60, zf), V(1.30, 2.60, zf), V(1.30, 2.86, zf), V(-1.30, 2.86, zf)]
    m.quad(*q, *(reg(FRISO, *c) for c in ((0, 0), (1, 0), (1, 1), (0, 1))), "lap", V(1.08, 1.04, 1), nu=2 if near else 1, cast=False)
    q = [V(-.21, 2.84, zf + .05), V(.21, 2.84, zf + .05), V(.21, 3.24, zf + .02), V(-.21, 3.24, zf + .02)]
    m.quad(*q, *(reg(CAVEIRA, *c) for c in ((0, 0), (1, 0), (1, 1), (0, 1))), "lap", V(1.2, 1.18, 1.1), cast=False)
    for s in (-1, 1):
        extrude(m, [(x * .78, y * .78) for x, y in bc.DRAGON2], (s * 1.52, 2.72, z0), (s, 0, 0), Y, .20, V(1.0, 1.0, 1.0), "rocha", .025 if near else 0.0, 1.0)
    if near:
        tufos(m, [(-1.5, 0, -2.1), (1.45, 0, -2.2), (1.35, 0, 1.0), (-1.32, 0, 1.6)], .9)
    return m


def tampa(near=True):
    """laje do tumulo: a espada e as runas em cima; a origem fica no meio, na altura de baixo"""
    m = M(11)
    pts = [(-.98, -1.62), (.90, -1.62), (.98, -1.50), (.98, 1.62), (-.86, 1.62), (-.98, 1.48)]
    placa(m, pts, (0, .13, 0), X, V(0, 0, -1), .26, TAMPA, V(1.04, 1.02, .98), .05 if near else 0.0, near, (-.98, -1.62, .98, 1.62))
    return m


# ---------------- muro e portal ----------------
def muro(near=True, quebrado=False):
    """3 m de muro de pedra seca ao longo de x"""
    m = M(21 if quebrado else 20)
    r = m.r
    n = 6 if near else 2
    xs = np.linspace(-1.52, 1.52, n + 1)
    h = np.array([.88 + r.uniform(-.06, .06) for _ in xs])
    if quebrado:
        h = h * (1 - .62 * np.exp(-((xs - .25) / .62) ** 2))
    t = V(1.0, .99, .95)
    for k in range(n):
        x0, x1, a, b = xs[k], xs[k + 1], h[k], h[k + 1]
        for s in (1, -1):
            z = .23 * s
            p = [V(x0, -.25, z * 1.25), V(x1, -.25, z * 1.25), V(x1, b, z), V(x0, a, z)]
            u = [(x0 * .55, .14), (x1 * .55, .14), (x1 * .55, -b * .55), (x0 * .55, -a * .55)]
            if s < 0:
                p = [p[1], p[0], p[3], p[2]]; u = [u[1], u[0], u[3], u[2]]
            m.quad(*p, *u, "stone", t * r.uniform(.92, 1.06))
        if near:                                   # fiada de cima, solta
            w = x1 - x0
            stone(m, ((x0 + x1) / 2, (a + b) / 2 + .05, r.uniform(-.02, .02)), (w * 1.04, .20, .56), r.uniform(-.06, .06), .035, "xXzZy")
        else:
            m.quad(V(x0, a, .23), V(x1, b, .23), V(x1, b, -.23), V(x0, a, -.23), (x0 * .55, 0), (x1 * .55, 0), (x1 * .55, .25), (x0 * .55, .25), "stone", t)
    if near:
        if quebrado:
            for x, z, s in ((.1, .62, .34), (.62, .50, .28), (-.25, .46, .24), (.35, .95, .26), (.4, -.52, .32)):
                stone(m, (x, s * .22, z), (s, s * .62, s * .8), r.uniform(0, 3), .04, "xXzZy")
        tufos(m, [(r.uniform(-1.3, 1.3), 0, .40) for _ in range(2)] + [(r.uniform(-1.3, 1.3), 0, -.40)], .95)
    return m


def pilar(near=True):
    m = M(22)
    flat_box(m, (0, .55, 0), (X, Y, Z), (.34, .80, .34), None, "xXzZ", "stone", .55, V(1.02, 1, .96), .012)
    flat_box(m, (0, 1.42, 0), (X, Y, Z), (.42, .08, .42), None, "xXzZyY" if near else "xXzZy", "rocha", .55, V(1.04, 1.02, .98))
    c = V(0, 1.50, 0)                              # ponta de quatro aguas
    q = [V(-.34, 1.50, .34), V(.34, 1.50, .34), V(.34, 1.50, -.34), V(-.34, 1.50, -.34)]
    for k in range(4):
        m.tri([q[k], q[(k + 1) % 4], c + Y * .30], [lisa(0, 0), lisa(.6, 0), lisa(.3, .4)], "rocha", V(1.05, 1.03, 1))
    if near:
        tufos(m, [(-.5, 0, .3), (.48, 0, .34)], .95)
    return m


def portal(near=True):
    """portao com telhadinho, como os das igrejas de madeira: esteios entalhados, dragoes na cumeeira e a grade aberta para dentro"""
    m = M(23)
    trim, t = V(.92, .96, 1.02), V(.86, .92, 1.0)
    for sx in (-1, 1):
        for sz in (-1, 1):
            if near and sz > 0:
                carve(m, (sx * 1.62, .16, sz * .52), (sx * 1.62, 3.00, sz * .52), Z, .24, .20, trim, back=True, ends=False, seg=3)
            else:
                beam(m, (sx * 1.62, .16, sz * .52), (sx * 1.62, 3.00, sz * .52), .20, .20, tint=t, caps=(0, 0), seg=2 if near else 1)
            if near:
                stone(m, (sx * 1.62, .06, sz * .52), (.40, .30, .40), m.r.uniform(-.2, .2), .02, "xXzZy", .95)
        beam(m, (sx * 1.62, 2.90, -.85), (sx * 1.62, 2.90, .85), .17, .20, tint=t, caps=(1, 1), seg=1)
        if near:
            for s in (-1, 1):                      # maos francesas
                beam(m, (sx * 1.58, 2.22, s * .52), (sx * .98, 2.84, s * .52), .10, .12, tint=t * .95, caps=(0, 0), seg=1)
    for z in (-.52, .52):
        beam(m, (-2.02, 2.94, z), (2.02, 2.94, z), .16, .20, tint=t, caps=(1, 1), seg=2 if near else 1)
    prof = curve(1.14, 2.88, 1.08, .82)
    if near:
        roof_shingle(m, prof, 2.22, .55, trim, V(.8, .8, .82), HX=1.95, heads=(1, 1), hs=.62, small=1, rafters=4, nb=2, moss=.5, rows_space=.34, sag=.03)
        bc.lantern(m, (0, 2.86, .50), Z, arm=.14, s=1.0)
    else:
        bc._farroof(m, prof, 2.22, 3, V(1, 1, 1), hs=.62, trim=V(1, 1, 1))
    # grade de ferro, cada folha presa no esteio de tras e aberta para dentro
    for s in (-1, 1):
        h = V(s * 1.50, .10, -.46)
        d = unit(V(-s * .30, 0, -1.0))
        w, a = 1.36, 1.30
        q = [h, h + d * w, h + d * w + Y * a, h + Y * a]
        u = [reg(GRADE, 0, 0), reg(GRADE, 1, 0), reg(GRADE, 1, 1), reg(GRADE, 0, 1)]
        m.quad(*q, *u, "lap", V(1, 1, 1), nu=2 if near else 1, cast=False)
        m.quad(q[1], q[0], q[3], q[2], u[1], u[0], u[3], u[2], "lap", V(1, 1, 1), nu=2 if near else 1, cast=False)
    return m


# ---------------- arvore seca e velas ----------------
def _tronco(m, a, b, r0, r1, n, tint, v0=0.0):
    a, b = V(a), V(b)
    f = unit(b - a)
    s = unit(np.cross(f, V(0.3, 0.1, 1.0))); u = np.cross(s, f)
    L = np.linalg.norm(b - a)
    for k in range(n):
        A = [2 * np.pi * (k + e) / n for e in (0, 1)]
        d = [s * np.cos(x) + u * np.sin(x) for x in A]
        p = [a + d[0] * r0, b + d[0] * r1, b + d[1] * r1, a + d[1] * r0]
        uv = [(k / n * 1.5, v0), (k / n * 1.5, v0 + L * .8), ((k + 1) / n * 1.5, v0 + L * .8), ((k + 1) / n * 1.5, v0)]
        p = [p[0], p[3], p[2], p[1]]; uv = [uv[0], uv[3], uv[2], uv[1]]
        nr = [d[0], d[1], d[1], d[0]]
        if np.dot(np.cross(p[1] - p[0], p[2] - p[0]), d[0] + d[1]) < 0:
            p, uv, nr = p[::-1], uv[::-1], nr[::-1]
        m.quad(*p, *uv, "casca", tint, nrm=nr)


def arvore_seca(near=True):
    m = M(24)
    r = np.random.RandomState(12)
    t = V(.92, .92, .95)
    pts = [V(0, -.3, 0), V(.10, .9, .05), V(-.06, 1.9, -.10), V(.16, 2.9, .02)]
    rad = [.30, .21, .165, .11]
    for k in range(3):
        _tronco(m, pts[k], pts[k + 1], rad[k], rad[k + 1], 7 if near else 4, t, k * .8)
    if near:
        for k in range(4):                          # raizes
            a = k * 1.6 + .4
            _tronco(m, (0, .16, 0), (np.sin(a) * .62, -.06, np.cos(a) * .62), .14, .03, 4, t)

    def galho(p, d, L, rd, prof_):
        d = unit(d)
        mid = p + d * L * .55 + V(r.uniform(-.1, .1), .04, r.uniform(-.1, .1)) * L
        end = mid + unit(d + V(r.uniform(-.5, .5), r.uniform(.05, .6), r.uniform(-.5, .5))) * L * .5
        n = 4 if prof_ == 0 and near else 3
        _tronco(m, p, mid, rd, rd * .66, n, t); _tronco(m, mid, end, rd * .66, rd * .18, n, t)
        if prof_ < (1 if near else 0):
            for q in (mid, p + d * L * .3, end * .4 + mid * .6):
                galho(q, d * .6 + V(r.uniform(-1, 1), r.uniform(.1, .8), r.uniform(-1, 1)), L * .52, rd * .48, prof_ + 1)
    for k, (y, i) in enumerate(((1.55, 1), (2.15, 2), (2.45, 2), (2.9, 3), (2.9, 3))):
        a = k * 2.35 + .5
        b0 = pts[i] + (pts[min(3, i + 1)] - pts[i]) * ((y - pts[i][1]) / max(.01, pts[min(3, i + 1)][1] - pts[i][1]) if i < 3 else 0)
        galho(b0, V(np.sin(a), .55 + .15 * k, np.cos(a)), 1.5 - .12 * k, .085 if i < 3 else .09, 0)
    return m


def velas(near=True):
    """velas acesas numa pedra"""
    m = M(25)
    flat_box(m, (0, .05, 0), (X, Y, Z), (.34, .10, .22), None, "xXzZy", "rocha", .55, V(.95, .95, .92), .015)
    pos = ((-.20, .02, .20, .040), (-.06, -.08, .30, .046), (.09, .05, .14, .044), (.21, -.05, .23, .038), (.02, .10, .09, .050))
    wax = V(206, 194, 160)
    for k, (x, z, h, rd) in enumerate(pos if near else pos[1:4:2]):
        n = 5 if near else 3
        for q in range(n):
            a0, a1 = 2 * np.pi * q / n, 2 * np.pi * (q + 1) / n
            p = [V(x + rd * np.sin(a0), .15, z + rd * np.cos(a0)), V(x + rd * np.sin(a1), .15, z + rd * np.cos(a1)),
                 V(x + rd * .9 * np.sin(a1), .15 + h, z + rd * .9 * np.cos(a1)), V(x + rd * .9 * np.sin(a0), .15 + h, z + rd * .9 * np.cos(a0))]
            m.quad(*p, (0, 0), (1, 0), (1, 1), (0, 1), "flat", [wax * .72, wax * .72, wax, wax])
            if near:
                m.tri([p[3], p[2], V(x, .15 + h - .008, z)], [(0, 0), (1, 0), (0, 1)], "flat", wax * 1.08)
        y = .15 + h
        for d in ((X, Z) if near else (X,)):
            c = V(x, y, z)
            for s in (1, -1):
                m.glow.append((m.xf([c - d * .017 * s, c + d * .017 * s, c + d * .004 * s + Y * .085, c - d * .004 * s + Y * .085]), (1.0, 1.0, .85, .85), V(176, 150, 104)))
    m.lamps.append(V(0, .62, 0))
    return m


def modelos():
    """nome em src/props.h, perto, longe"""
    def seco(m):                                   # pedra velha: pouco musgo, e mais apagado que nas casas
        m.musgo = 0.38
        return m
    f = lambda fn, *a: (lambda: seco(fn(True, *a)), lambda: seco(fn(False, *a)))
    return [("TOMB_RUNE", *f(pedra_runas)), ("TOMB_SLAB", *f(lapide)), ("TOMB_BROKEN", *f(lapide_quebrada)), ("TOMB_CROSS", *f(cruz_pedra)),
            ("TOMB_WOOD", *f(cruz_madeira)), ("MOUND", *f(cova)), ("MOUND_OPEN", *f(cova_aberta)), ("BOSS_TOMB", *f(tumulo)), ("BOSS_LID", *f(tampa)),
            ("CEM_WALL", *f(muro)), ("CEM_WALL2", *f(muro, True)), ("CEM_PILLAR", *f(pilar)), ("CEM_GATE", *f(portal)), ("DEADTREE", *f(arvore_seca)),
            ("CANDLES", *f(velas))]
