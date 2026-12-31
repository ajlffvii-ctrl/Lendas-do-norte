"""Escreve src/prop_data.c: casas e taverna (build_casas.py), cemiterio (build_cemiterio.py) e os objetos da vila feitos
aqui com pecas do 'Medieval Village MegaKit' de Quaternius (CC0).
https://quaternius.com  (copia so com glTF: github.com/J-Ponzo/gltf-medieval-village-megakit)

Cada modelo tem duas versoes (perto e longe), com a luz assada por vertice (raios contra o proprio modelo).

Saida: src/prop_data.c (PropLod de src/props.h: quadrilateros e triangulos com inteiros de 16 e 8 bits)
uso: python3 tools/build_props.py PASTA_glTF_DO_KIT [pasta_saida]
"""
import json
import os
import re
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kitlib       # noqa: E402

ROOT = os.path.join(HERE, "..")
SUN = np.array([0.45, 0.8, -0.35])
SUN /= np.linalg.norm(SUN)


def tex_ids():
    src = open(os.path.join(ROOT, "src", "tex.h")).read()
    body = src[src.index("enum {") + 6:src.index("TX_COUNT")]
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    names = [n.strip() for n in body.split(",") if n.strip()]
    return {n: i for i, n in enumerate(names)}


TX = tex_ids()
GAIN = json.load(open(os.path.join(ROOT, "assets", "textures", "gain.json")))


def mean_col(name):
    im = np.asarray(Image.open(os.path.join(ROOT, "assets", "textures", name + ".png")).convert("RGB"), float)
    return tuple(im.reshape(-1, 3).mean(0))


# material -> (textura, cor base do vertice, iluminado?)
MAT = {
    "kwood": (TX["TX_KWOOD"], (GAIN["kwood"],) * 3, True),
    "kwear": (TX["TX_KWOOD"], tuple(GAIN["kwood"] * c for c in (0.814, 0.937, 1.227)), True),   # madeira gasta: a mesma folha, puxada para o cinza
    "krock": (TX["TX_KROCK"], (GAIN["krock"],) * 3, True),
    "kplaster": (TX["TX_KPLASTER"], (GAIN["kplaster"],) * 3, True),
    "masonry": (TX["TX_MASONRY"], mean_col("masonry"), True),
    "glass": (0, (226, 164, 76), False),
    "dark": (0, (34, 26, 20), False),
    "water": (TX["TX_WATER"], (46, 84, 112), False),
    "coal": (0, (60, 22, 10), False),
    "ember": (0, (255, 140, 40), False),
    "iron": (0, (70, 72, 78), True),
    "steel": (0, (150, 154, 162), True),
    "red": (0, (150, 36, 30), True),
    "blue": (0, (40, 70, 150), True),
    "green": (0, (50, 120, 56), True),
    "gold": (0, (200, 150, 60), True),
    "white": (0, (210, 204, 190), True),
    "cream": (0, (214, 200, 160), True),
}
KITMAT = {"MI_WoodTrim": "kwood", "MI_WoodTrim_Wear": "kwear", "MI_UnevenBrick": "masonry",
          "MI_RockTrim": "krock", "MI_Plaster": "kplaster", "MI_Brick": "masonry", "MI_WindowGlass": "glass"}

LIGHT = (0.0, 0.326)      # faixas da folha de madeira do kit (v); a ponta escura marca a junta das tabuas
DARK = (0.315, 0.615)


class Mesh:
    def __init__(self):
        self.P, self.UV, self.M, self.K = [], [], [], []

    def tri(self, p, uv, mat, k=1.0):
        self.P.append(np.array(p, float))
        self.UV.append(np.array(uv, float))
        self.M.append(mat)
        self.K.append(k)

    def quad(self, a, b, c, d, ua, ub, uc, ud, mat, k=1.0):
        """a b c d no sentido anti-horario visto de fora"""
        self.tri([a, b, c], [ua, ub, uc], mat, k)
        self.tri([a, c, d], [ua, uc, ud], mat, k)

    def kit(self, parts, k=1.0):
        for p in parts:
            m = KITMAT.get(p["mat"], "kwood")
            for f in p["F"]:
                self.tri(p["V"][f], p["UV"][f], m, k)

    def ntris(self):
        return len(self.P)


def board(m, x0, x1, y0b, y0t, y1b, y1t, z, out, mat, strip, k, u0):
    """tabua vertical (quad no plano z) de x0 a x1; alturas de baixo/cima em cada borda.
    out = +1 se a face olha para +z. Fibra da madeira na vertical (u = altura)."""
    va, vb = strip
    a, b = np.array([x0, y0b, z]), np.array([x1, y1b, z])
    c, d = np.array([x1, y1t, z]), np.array([x0, y0t, z])
    ua, ub = (u0 + y0b * 0.45, va), (u0 + y1b * 0.45, vb)
    uc, ud = (u0 + y1t * 0.45, vb), (u0 + y0t * 0.45, va)
    if out > 0:
        m.quad(a, b, c, d, ua, ub, uc, ud, mat, k)
    else:
        m.quad(b, a, d, c, ub, ua, ud, uc, mat, k)


def box(m, x0, x1, y0, y1, z0, z1, mat, strip=None, along="x", k=1.0, faces="all", uvs=0.5):
    """caixa; com strip a madeira corre ao longo do eixo 'along' (u) e a faixa vai na largura (v)"""
    P = {
        "+x": ([x1, y0, z1], [x1, y0, z0], [x1, y1, z0], [x1, y1, z1]),
        "-x": ([x0, y0, z0], [x0, y0, z1], [x0, y1, z1], [x0, y1, z0]),
        "+z": ([x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]),
        "-z": ([x1, y0, z0], [x0, y0, z0], [x0, y1, z0], [x1, y1, z0]),
        "+y": ([x0, y1, z1], [x1, y1, z1], [x1, y1, z0], [x0, y1, z0]),
        "-y": ([x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1]),
    }
    ax = {"x": 0, "y": 1, "z": 2}[along]
    for name, quad in P.items():
        if faces != "all" and name not in faces:
            continue
        q = [np.array(v, float) for v in quad]
        if strip is None:     # textura de repeticao: projecao no plano da face
            i, j = {"x": (2, 1), "z": (0, 1), "y": (0, 2)}[name[1]]
            uv = [(v[i] * uvs, -v[j] * uvs) for v in q]
        else:
            other = [e for e in range(3) if e != ax and e != {"x": 0, "y": 1, "z": 2}[name[1]]][0]
            lo, hi = min(v[other] for v in q), max(v[other] for v in q)
            span = (hi - lo) or 1.0
            uv = [(v[ax] * 0.45, strip[0] + (strip[1] - strip[0]) * (v[other] - lo) / span) for v in q]
        m.quad(q[0], q[1], q[2], q[3], uv[0], uv[1], uv[2], uv[3], mat, k)


def beam(m, a, b, w, h, mat="kwood", strip=DARK, k=1.0, caps=True):
    """viga de secao w x h entre os pontos a e b (qualquer direcao)"""
    a, b = np.array(a, float), np.array(b, float)
    d = b - a
    L = np.linalg.norm(d)
    f = d / L
    up = np.array([0, 1.0, 0]) if abs(f[1]) < 0.95 else np.array([1.0, 0, 0])
    s = np.cross(f, up)
    s /= np.linalg.norm(s)
    u = np.cross(s, f)
    cs = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    ring = lambda p: [p + s * (w / 2) * i + u * (h / 2) * j for i, j in cs]
    A, B = ring(a), ring(b)
    for q in range(4):
        n = (q + 1) % 4
        va, vb = strip
        m.quad(A[q], B[q], B[n], A[n], (0, va), (L * 0.45, va), (L * 0.45, vb), (0, vb), mat, k)
    if caps:
        m.quad(A[0], A[1], A[2], A[3], (0, va), (0.1, va), (0.1, vb), (0, vb), mat, k * 0.8)
        m.quad(B[3], B[2], B[1], B[0], (0, va), (0.1, va), (0.1, vb), (0, vb), mat, k * 0.8)


def cyl(m, y0, y1, r0, r1, n, mat, cx=0.0, cz=0.0, inward=False, strip=None, uvs=0.5, k=1.0, a0=0.0):
    """lado de um cilindro (tronco de cone); strip: faixa da folha de madeira (tabuas verticais)"""
    for i in range(n):
        t0, t1 = a0 + 2 * np.pi * i / n, a0 + 2 * np.pi * (i + 1) / n
        p = lambda t, r, y: np.array([cx + r * np.sin(t), y, cz + r * np.cos(t)])
        a, b, c, d = p(t0, r0, y0), p(t1, r0, y0), p(t1, r1, y1), p(t0, r1, y1)
        if strip:
            ua, ub, uc, ud = (y0 * 0.45, strip[0]), (y0 * 0.45, strip[1]), (y1 * 0.45, strip[1]), (y1 * 0.45, strip[0])
        else:
            s0, s1 = t0 * r0 * uvs, t1 * r0 * uvs
            ua, ub, uc, ud = (s0, -y0 * uvs), (s1, -y0 * uvs), (s1, -y1 * uvs), (s0, -y1 * uvs)
        if inward:
            m.quad(b, a, d, c, ub, ua, ud, uc, mat, k)
        else:
            m.quad(a, b, c, d, ua, ub, uc, ud, mat, k)


def disc(m, y, r, n, mat, cx=0.0, cz=0.0, up=True, uvs=0.5, k=1.0, a0=0.0):
    c = np.array([cx, y, cz])
    for i in range(n):
        t0, t1 = a0 + 2 * np.pi * i / n, a0 + 2 * np.pi * (i + 1) / n
        a = np.array([cx + r * np.sin(t0), y, cz + r * np.cos(t0)])
        b = np.array([cx + r * np.sin(t1), y, cz + r * np.cos(t1)])
        uv = lambda p: (p[0] * uvs, p[2] * uvs)
        if up:
            m.tri([c, a, b], [uv(c), uv(a), uv(b)], mat, k)
        else:
            m.tri([c, b, a], [uv(c), uv(b), uv(a)], mat, k)


def ring_top(m, y, r0, r1, n, mat, uvs=0.5):
    for i in range(n):
        t0, t1 = 2 * np.pi * i / n, 2 * np.pi * (i + 1) / n
        p = lambda t, r: np.array([r * np.sin(t), y, r * np.cos(t)])
        a, b, c, d = p(t0, r0), p(t1, r0), p(t1, r1), p(t0, r1)
        uv = lambda q: (q[0] * uvs, q[2] * uvs)
        m.quad(a, d, c, b, uv(a), uv(d), uv(c), uv(b), mat)


def well(kit, near=True):
    """poco de pedra: parede redonda com borda, agua la dentro, telhadinho de tabuas e balde"""
    m = Mesh()
    n = 12 if near else 8
    cyl(m, -0.6, 0.82, 1.0, 0.98, n, "masonry", uvs=0.6)
    cyl(m, 0.2, 0.82, 0.74, 0.74, n, "masonry", inward=True, uvs=0.6, k=0.7)
    ring_top(m, 0.82, 0.72, 1.03, n, "krock", uvs=0.35)
    cyl(m, 0.82, 0.9, 1.03, 1.03, n, "krock", uvs=0.35) if near else None
    ring_top(m, 0.9, 0.72, 1.03, n, "krock", uvs=0.35) if near else None
    disc(m, 0.42, 0.75, n, "water", uvs=0.9)
    # postes, sarilho e telhado
    for sx in (-1, 1):
        box(m, sx * 0.93 - 0.08, sx * 0.93 + 0.08, 0.7, 2.25, -0.08, 0.08, "kwood", DARK, along="y")
    beam(m, (-1.05, 1.72, 0), (1.05, 1.72, 0), 0.11, 0.11)
    if near:
        beam(m, (1.05, 1.72, 0), (1.18, 1.72, 0), 0.05, 0.05)
        beam(m, (1.18, 1.72, 0), (1.18, 1.45, 0.12), 0.04, 0.04)
        beam(m, (0.0, 1.72, 0), (0.0, 1.05, 0), 0.025, 0.025, mat="dark", strip=(0, 1))
        cyl(m, 0.78, 1.05, 0.15, 0.18, 8, "kwood", cx=0.0, cz=0.0, strip=DARK)
        disc(m, 0.78, 0.15, 8, "kwood", up=False)
    for zs in (1, -1):
        a, b = (-1.25, 2.15, zs * 0.95), (1.25, 2.15, zs * 0.95)
        c, d = (1.25, 2.68, 0.0), (-1.25, 2.68, 0.0)
        if zs < 0:
            a, b, c, d = b, a, d, c
        m.quad(a, b, c, d, (0, LIGHT[0]), (1.1, LIGHT[0]), (1.1, LIGHT[1]), (0, LIGHT[1]), "kwear")
        a2, b2, c2, d2 = (1.25, 2.13, zs * 0.95), (-1.25, 2.13, zs * 0.95), (-1.25, 2.66, 0.0), (1.25, 2.66, 0.0)
        if zs < 0:
            a2, b2, c2, d2 = b2, a2, d2, c2
        m.quad(a2, b2, c2, d2, (0, LIGHT[0]), (1.1, LIGHT[0]), (1.1, LIGHT[1]), (0, LIGHT[1]), "kwear", 0.6)
    beam(m, (-1.3, 2.7, 0), (1.3, 2.7, 0), 0.12, 0.12)
    return m


def stall(kit, near=True):
    """banca do mercado: balcao de tabuas, toldo listrado e frascos"""
    m = Mesh()
    box(m, -1.2, 1.2, 0.0, 0.95, -0.45, 0.45, "kwear", LIGHT, along="y", faces=("+x", "-x", "+z", "-z"))
    box(m, -1.3, 1.3, 0.95, 1.03, -0.55, 0.55, "kwood", DARK, along="x", faces=("+x", "-x", "+z", "-z", "+y"))
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(m, sx * 1.22 - 0.06, sx * 1.22 + 0.06, 0.0, 2.35 if sz < 0 else 2.0, sz * 0.5 - 0.06, sz * 0.5 + 0.06,
                "kwood", DARK, along="y", faces=("+x", "-x", "+z", "-z"))
    # toldo: faixas vermelhas e creme, mais alto atras
    nst = 6
    for i in range(nst):
        x0, x1 = -1.4 + 2.8 * i / nst, -1.4 + 2.8 * (i + 1) / nst
        mat = "red" if i % 2 == 0 else "cream"
        a, b, c, d = (x0, 2.0, 0.85), (x1, 2.0, 0.85), (x1, 2.42, -0.7), (x0, 2.42, -0.7)
        m.quad(a, b, c, d, (0, 0), (1, 0), (1, 1), (0, 1), mat)
        b2, a2, d2, c2 = [(q[0], q[1] - 0.03, q[2]) for q in (b, a, d, c)]      # o avesso um pouco abaixo: na mesma altura as duas faces brigavam no Z
        m.quad(b2, a2, d2, c2, (0, 0), (1, 0), (1, 1), (0, 1), mat, 0.6)
        m.quad((x0, 1.82, 0.86), (x1, 1.82, 0.86), (x1, 2.0, 0.86), (x0, 2.0, 0.86), (0, 0), (1, 0), (1, 1), (0, 1), mat)
    if near:
        cols = ["red", "blue", "green", "red", "blue", "gold", "green"]
        for i, c in enumerate(cols):
            x = -1.0 + 2.0 * i / (len(cols) - 1)
            z = -0.15 + 0.22 * (i % 2)
            box(m, x - 0.07, x + 0.07, 1.03, 1.2, z - 0.07, z + 0.07, c, faces=("+x", "-x", "+z", "-z", "+y"))
            box(m, x - 0.025, x + 0.025, 1.2, 1.29, z - 0.025, z + 0.025, "cream", faces=("+x", "-x", "+z", "-z", "+y"))
        m.kit(kitlib.place(kitlib.load(kit, "Prop_Crate"), -1.9, 0.0, -0.2, 20, 0.62, 0.62, 0.62))
    return m


def forge(kit, near=True):
    """forja ao ar livre: lareira de pedra com brasas, coifa, bigorna no toco, suporte de armas e telheiro"""
    m = Mesh()
    box(m, -0.75, 0.75, -0.3, 0.8, -0.55, 0.55, "masonry", faces=("+x", "-x", "+z", "-z"), uvs=0.6)
    ring = [(-0.75, -0.55, 0.75, -0.4), (-0.75, 0.4, 0.75, 0.55), (-0.75, -0.4, -0.6, 0.4), (0.6, -0.4, 0.75, 0.4)]
    for x0, z0, x1, z1 in ring:
        box(m, x0, x1, 0.8, 0.9, z0, z1, "krock", faces=("+x", "-x", "+z", "-z", "+y"), uvs=0.4)
    m.quad((-0.6, 0.78, 0.4), (0.6, 0.78, 0.4), (0.6, 0.78, -0.4), (-0.6, 0.78, -0.4), (0, 0), (1, 0), (1, 1), (0, 1), "coal")
    # coifa e chamine
    hood = [(-0.75, -0.55, 0.75, 0.0)]
    for x0, z0, x1, z1 in hood:
        box(m, x0, x1, 1.7, 2.1, z0, z1, "masonry", faces=("+x", "-x", "+z", "-z"), uvs=0.6)
    box(m, -0.35, 0.35, 2.1, 3.4, -0.5, -0.05, "masonry", faces=("+x", "-x", "+z", "-z", "+y"), uvs=0.6)
    for sx in (-1, 1):
        box(m, sx * 0.68 - 0.07, sx * 0.68 + 0.07, 0.9, 1.7, -0.5, -0.36, "masonry", faces=("+x", "-x", "+z", "-z"),
            uvs=0.6)
    # bigorna num toco
    cyl(m, 0.0, 0.5, 0.3, 0.27, 8, "kwood", cx=1.5, cz=0.85, strip=DARK)
    disc(m, 0.5, 0.27, 8, "kwood", cx=1.5, cz=0.85)
    box(m, 1.38, 1.62, 0.5, 0.66, 0.7, 1.0, "iron", faces=("+x", "-x", "+z", "-z"))
    box(m, 1.2, 1.8, 0.66, 0.8, 0.72, 0.98, "iron", faces=("+x", "-x", "+z", "-z", "+y"))
    box(m, 1.8, 1.98, 0.7, 0.78, 0.78, 0.92, "iron", faces=("+x", "-x", "+z", "-z", "+y"))
    # suporte com espadas e um machado
    for sx in (-1, 1):
        box(m, -1.75 + sx * 0.55 - 0.05, -1.75 + sx * 0.55 + 0.05, 0.0, 1.5, 0.45, 0.55, "kwood", DARK, along="y")
    beam(m, (-2.35, 1.3, 0.5), (-1.15, 1.3, 0.5), 0.07, 0.07)
    beam(m, (-2.35, 0.25, 0.5), (-1.15, 0.25, 0.5), 0.07, 0.07)
    if near:
        for i in range(3):
            x = -2.1 + 0.35 * i
            box(m, x - 0.03, x + 0.03, 0.28, 1.25, 0.56, 0.6, "steel", faces=("+x", "-x", "+z", "-z", "+y"))
            box(m, x - 0.1, x + 0.1, 1.2, 1.25, 0.55, 0.62, "iron", faces=("+x", "-x", "+z", "-z", "+y"))
            box(m, x - 0.025, x + 0.025, 1.25, 1.45, 0.56, 0.6, "dark", faces=("+x", "-x", "+z", "-z", "+y"))
    # telheiro de tabuas sobre tudo
    for px, pz in ((-2.5, 1.3), (2.2, 1.3), (-2.5, -0.8), (2.2, -0.8)):
        box(m, px - 0.08, px + 0.08, 0.0, 2.55 if pz > 0 else 2.95, pz - 0.08, pz + 0.08, "kwood", DARK, along="y",
            faces=("+x", "-x", "+z", "-z"))
    for zs in (1, -1):
        a, b, c, d = (-2.75, 2.5, 1.6), (2.45, 2.5, 1.6), (2.45, 3.0, -1.0), (-2.75, 3.0, -1.0)
        if zs < 0:
            a, b, c, d = b, a, d, c
            a, b, c, d = [(p[0], p[1] - 0.03, p[2]) for p in (a, b, c, d)]
        m.quad(a, b, c, d, (0, LIGHT[0]), (2.4, LIGHT[0]), (2.4, LIGHT[1]), (0, LIGHT[1]), "kwear", 1.0 if zs > 0 else 0.55)
    return m


def table(kit, near=True):
    """mesa da taverna com dois bancos e canecas"""
    m = Mesh()
    box(m, -0.95, 0.95, 0.74, 0.82, -0.45, 0.45, "kwood", LIGHT, along="x", faces=("+x", "-x", "+z", "-z", "+y"))
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(m, sx * 0.8 - 0.05, sx * 0.8 + 0.05, 0.0, 0.74, sz * 0.32 - 0.05, sz * 0.32 + 0.05, "kwood", DARK,
                along="y", faces=("+x", "-x", "+z", "-z"))
    for sz in (-1, 1):
        box(m, -0.9, 0.9, 0.42, 0.48, sz * 0.75 - 0.15, sz * 0.75 + 0.15, "kwood", LIGHT, along="x",
            faces=("+x", "-x", "+z", "-z", "+y"))
        for sx in (-1, 1):
            box(m, sx * 0.75 - 0.05, sx * 0.75 + 0.05, 0.0, 0.42, sz * 0.75 - 0.1, sz * 0.75 + 0.1, "kwood", DARK,
                along="y", faces=("+x", "-x", "+z", "-z"))
    if near:
        for x, z in ((-0.4, 0.1), (0.35, -0.15), (0.6, 0.2)):
            cyl(m, 0.82, 1.0, 0.06, 0.06, 6, "kwood", cx=x, cz=z, strip=DARK)
            disc(m, 1.0, 0.06, 6, "gold", cx=x, cz=z)
    return m


def barrel(kit, near=True):
    m = Mesh()
    n = 10 if near else 7
    cyl(m, 0.0, 0.45, 0.34, 0.4, n, "kwood", strip=LIGHT)
    cyl(m, 0.45, 0.9, 0.4, 0.34, n, "kwood", strip=LIGHT)
    for i in range(4):                      # tampa de quatro tabuas, um palmo abaixo da borda (a folha tem faixas: cada tabua fica dentro da clara)
        z0, z1 = -0.34 + 0.17 * i, -0.34 + 0.17 * (i + 1)
        w0, w1 = (np.sqrt(max(0.0, 0.337 ** 2 - z * z)) for z in (z0, z1))
        v0 = 0.02 + 0.07 * ((i * 5) % 4)
        m.quad([-w0, 0.872, z0], [-w1, 0.872, z1], [w1, 0.872, z1], [w0, 0.872, z0], (0.0, v0), (0.0, v0 + 0.065), (0.31, v0 + 0.065), (0.31, v0), "kwood", 0.86 if i % 2 else 0.95)
    if near:
        for y in (0.12, 0.45, 0.78):
            r = 0.36 if y != 0.45 else 0.415
            cyl(m, y - 0.03, y + 0.03, r + 0.012, r + 0.012, n, "iron")
    return m


def fence(kit, near=True):
    m = Mesh()
    m.kit(kitlib.place(kitlib.load(kit, "Prop_WoodenFence_Single"), -1.03, 0.0, 0.0, 0, 1.0, 1.3, 1.0))
    m.kit(kitlib.place(kitlib.load(kit, "Prop_WoodenFence_Extension1"), 1.03, 0.0, 0.0, 0, 1.0, 1.3, 1.0))
    return m


def crate(kit, near=True):
    m = Mesh()
    if near:
        m.kit(kitlib.place(kitlib.load(kit, "Prop_Crate"), 0, 0, 0, 0, 0.85, 0.85, 0.85))
    else:
        box(m, -0.46, 0.46, 0.0, 0.9, -0.46, 0.46, "kwood", (0.62, 0.79), along="y", faces=("+x", "-x", "+z", "-z", "+y"))
    return m


PS, US = 2048.0, 2048.0      # escala das posicoes (m) e das coordenadas de textura nos numeros de 16 bits


def pack(d, key):
    """faces -> listas de posicao, textura e cor por vertice, em inteiros"""
    pos, uv, col, tex = [], [], [], []
    liso = TX["TX_LAPIDE"]                                  # cor chapada: o canto cinza dessa folha (tudo tem textura: menos lotes)
    for k in ("quads", "tris"):
        f = d[k]
        for t, face in zip(d[k + "_t"], f):
            u = face[:, 6:8] - np.floor(face[:, 6:8].min(0) + 1e-6)      # a textura repete: numeros pequenos
            if t in (0, 128, 192):
                u = np.full(u.shape, 0.9375)
                t += liso
            pos.append(face[:, :3]); uv.append(u); col.append(np.c_[face[:, 3:6], face[:, 8] * 255.0]); tex.append(int(t))
    pos, uv, col = (np.concatenate(x) if x else np.zeros((0, n)) for x, n in ((pos, 3), (uv, 2), (col, 4)))
    pos, uv = np.round(pos * PS).astype(int), np.round(uv * US).astype(int)
    assert np.abs(pos).max(initial=0) < 32768 and np.abs(uv).max(initial=0) < 32768, key
    return pos, uv, np.clip(np.round(col), 0, 255).astype(int), tex


def carr(lines, typ, name, data, per=24):
    data = [int(x) for x in np.asarray(data).reshape(-1)]
    lines.append("static const %s %s[%d] = {" % (typ, name, len(data)))
    for i in range(0, len(data), per):
        lines.append("    " + ",".join(map(str, data[i:i + per])) + ",")
    lines.append("};")


def main():
    import build_casas as bc
    kit = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "src")
    lista = bc.modelos(kit)
    import build_cemiterio
    lista += build_cemiterio.modelos()
    import build_fogueira
    lista += build_fogueira.modelos()
    # a ordem tem de ser a do enum de src/props.h
    h = open(os.path.join(ROOT, "src", "props.h")).read()
    enum = [e.strip()[3:] for e in re.sub(r"/\*.*?\*/", "", h[h.index("enum {") + 6:h.index("PM_COUNT")], flags=re.S).split(",") if e.strip()]
    assert enum == [n for n, _, _ in lista], (enum, [n for n, _, _ in lista])
    lines = ["/* gerado por tools/build_props.py: casas, taverna, cemiterio e objetos. Construcoes proprias (tools/build_casas.py e",
             "   build_cemiterio.py); poco, banca, forja, cerca e caixote com pecas do 'Medieval Village MegaKit' de Quaternius (CC0) */",
             '#include "props.h"', ""]
    table, chims, lamps, tot = [], [], [], 0
    import cor_longe
    tex_im = cor_longe.imagens(TX)
    for name, near, far in lista:
        for lod, fn in (("near", near), ("far", far)):
            if fn is None:
                table.append("    { 0, 0, 0, 0, 0, 0, 0.0f, 0.0f },"); continue
            d = bc.finish(fn(), name + ("" if lod == "near" else " longe"))
            if lod == "near":
                de_perto = d
            else:
                cor_longe.igualar(de_perto, d, tex_im, name)
            c = "pr_%s_%s" % (name.lower(), lod)
            pos, uv, col, tex = pack(d, c)
            carr(lines, "short", c + "_p", pos); carr(lines, "short", c + "_u", uv); carr(lines, "unsigned char", c + "_c", col)
            carr(lines, "unsigned char", c + "_t", tex)
            nq, nt = len(d["quads"]), len(d["tris"])
            tot += len(pos) * 14 + len(tex)
            P = pos / PS
            table.append("    { %d, %d, %s_p, %s_u, %s_c, %s_t, %.3ff, %.3ff }," % (nq, nt, c, c, c, c, P[:, 1].max(), np.hypot(P[:, 0], P[:, 2]).max()))
            if lod == "near":
                chims.append(d["chim"][0] if d["chim"] else None)
                lamps.append(d["lamps"][:4])
    lines += ["", "const PropLod prop_lods[PM_COUNT0 * 2] = {"] + table + ["};"]
    lines.append("/* topo da chamine de cada modelo (x, y, z; y < 0 = sem chamine): sai fumaca dali */")
    lines.append("const float prop_chimney[PM_COUNT0][3] = {")
    lines += ["    { %.3ff, %.3ff, %.3ff }," % tuple(c if c is not None else (0.0, -1.0, 0.0)) for c in chims]
    lines += ["};", "const float prop_lamps[PM_COUNT0][4][3] = {"]
    for l in lamps:
        q = [tuple(x) for x in l] + [(0.0, -1.0, 0.0)] * (4 - len(l))
        lines.append("    { %s }," % ", ".join("{ %.3ff, %.3ff, %.3ff }" % x for x in q))
    lines.append("};")
    open(os.path.join(outdir, "prop_data.c"), "w").write("\n".join(lines) + "\n")
    print("dados: %d KB" % (tot // 1024))


if __name__ == "__main__":
    main()
