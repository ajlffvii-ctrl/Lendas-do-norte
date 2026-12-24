"""Casas e objetos da vila a partir do 'Medieval Village MegaKit' de Quaternius (CC0).
https://quaternius.com  (copia so com glTF: github.com/J-Ponzo/gltf-medieval-village-megakit)

A casa nordica e montada aqui: alicerce de pedra, paredes de tabuas verticais, vigas e
cantoneiras de madeira escura (texturas do kit), telhado de tabuas (pecas Roof_Wooden do
kit), moldura de porta, janelas com venezianas e chamine do kit. Cerca e caixote vem prontos.
Cada modelo tem duas versoes (perto e longe). Cor ja iluminada por face; coordenadas de
textura do proprio kit.

Saida: src/prop_data.c (mesmo formato das arvores: x y z r g b u v, 3 vertices por triangulo)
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
    "kwear": (TX["TX_KWEAR"], (GAIN["kwear"],) * 3, True),
    "krock": (TX["TX_KROCK"], (GAIN["krock"],) * 3, True),
    "kplaster": (TX["TX_KPLASTER"], (GAIN["kplaster"],) * 3, True),
    "masonry": (TX["TX_MASONRY"], mean_col("masonry"), True),
    "ruin": (TX["TX_RUIN"], mean_col("ruin"), True),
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
          "MI_RockTrim": "krock", "MI_Plaster": "kplaster", "MI_Brick": "ruin", "MI_WindowGlass": "glass"}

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


# ---------------- construcoes ----------------
Y0, YT = 0.45, 2.95       # base das paredes (topo do alicerce) e topo
SLOPE = 0.727             # inclinacao do telhado (pecas Roof_Wooden do kit)

HOUSE = dict(hx=2.95, hz=2.2, doors=[(-0.6, 0.6)], wins=[(-1.9, 0.42), (1.9, 0.42)], back=[],
             chim=[(2.0, -1.0)], sign=None)
TAVERN = dict(hx=4.9, hz=3.1, doors=[(-0.8, 0.8)], wins=[(-3.7, 0.4), (-2.2, 0.4), (2.2, 0.4), (3.7, 0.4)],
              back=[(-2.5, 0.42), (2.5, 0.42)], chim=[(3.2, -1.4), (-3.2, -1.4)], sign=("mug", -1.25), shutters=False)
SHOP = dict(HOUSE, sign=("flask", -1.0))
SMITH = dict(HOUSE, sign=("hammer", -1.0))
WY0, WY1 = 1.3, 2.3


def building(kit, cfg, near=True):
    HX, HZ = cfg["hx"], cfg["hz"]
    m = Mesh()
    rng = np.random.RandomState(7)

    def roof_bottom(z):
        return YT + (HZ - abs(z)) * SLOPE

    # portas e janelas encaixadas na grade de tabuas (sem frestas nas bordas)
    W = 0.31
    grid = np.linspace(-HX, HX, int(round(2 * HX / W)) + 1)
    cen = (grid[:-1] + grid[1:]) / 2

    def snap(a, b):
        idx = np.nonzero((cen > a) & (cen < b))[0]
        return (grid[idx[0]], grid[idx[-1] + 1]) if len(idx) else (a, b)
    cfg = dict(cfg)
    cfg["doors"] = [snap(d0, d1) for d0, d1 in cfg["doors"]]
    cfg["wins"] = [((lambda e: ((e[0] + e[1]) / 2, (e[1] - e[0]) / 2))(snap(wx - wh, wx + wh))) for wx, wh in cfg["wins"]]
    cfg["back"] = [((lambda e: ((e[0] + e[1]) / 2, (e[1] - e[0]) / 2))(snap(wx - wh, wx + wh))) for wx, wh in cfg["back"]]

    def holes(xc, front):
        cuts = []
        if front:
            for d0, d1 in cfg["doors"]:
                if d0 < xc < d1:
                    cuts.append((Y0, 2.5))
        for wx, wh in (cfg["wins"] if front else cfg["back"]):
            if wx - wh < xc < wx + wh:
                cuts.append((WY0, WY1))
        return cuts

    # alicerce de pedra (enterrado para aguentar terreno inclinado) e degraus das portas
    box(m, -HX - 0.17, HX + 0.17, -0.9, Y0, -HZ - 0.12, HZ + 0.12, "masonry",
        faces=("+x", "-x", "+z", "-z", "+y"), uvs=0.55)
    for d0, d1 in cfg["doors"]:
        box(m, d0 - 0.3, d1 + 0.3, -0.5, Y0 - 0.08, HZ + 0.1, HZ + 0.75, "masonry", faces=("+x", "-x", "+z", "+y"),
            uvs=0.55)
    # frente e fundos: tabuas verticais com furos de portas e janelas
    for zs in (1, -1):
        z = zs * (HZ + 0.005)
        if not near:
            board(m, -HX, HX, Y0, YT, Y0, YT, z, zs, "kwear", LIGHT, 1.0, 0.0)
            continue
        n = int(round(2 * HX / W))
        xs = np.linspace(-HX, HX, n + 1)
        for i in range(n):
            x0, x1 = xs[i], xs[i + 1]
            k = 0.82 + 0.28 * rng.rand()
            u0 = rng.rand()
            segs, y = [], Y0
            for c0, c1 in sorted(holes((x0 + x1) / 2, zs > 0)):
                if c0 > y:
                    segs.append((y, c0))
                y = c1
            if y < YT:
                segs.append((y, YT))
            for s0, s1 in segs:
                board(m, x0, x1, s0, s1, s0, s1, z, zs, "kwear", LIGHT, k, u0)
    # oitoes
    for xs_ in (1, -1):
        x = xs_ * (HX + 0.005)
        if not near:
            for za, zb in ((-HZ, 0.0), (0.0, HZ)):
                _side_board(m, x, xs_, (za, Y0, Y0, roof_bottom(za)), (zb, Y0, Y0, roof_bottom(zb)), 1.0, 0.0)
            continue
        n = int(round(2 * HZ / W))
        zz = np.linspace(-HZ, HZ, n + 1)
        if 0.0 not in zz:
            zz = np.sort(np.append(zz, 0.0))
        for i in range(len(zz) - 1):
            za, zb = zz[i], zz[i + 1]
            _side_board(m, x, xs_, (za, Y0, Y0, roof_bottom(za)), (zb, Y0, Y0, roof_bottom(zb)),
                        0.82 + 0.28 * rng.rand(), rng.rand())
    # cantoneiras e vigas
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(m, sx * HX - 0.14, sx * HX + 0.14, Y0 - 0.05, YT + 0.05, sz * HZ - 0.14, sz * HZ + 0.14,
                "kwood", DARK, along="y", faces=("+x", "-x", "+z", "-z"))
    if near:
        for sz in (-1, 1):
            beam(m, (-HX - 0.13, Y0 + 0.08, sz * (HZ + 0.06)), (HX + 0.13, Y0 + 0.08, sz * (HZ + 0.06)), 0.14, 0.18)
            beam(m, (-HX - 0.13, YT - 0.1, sz * (HZ + 0.06)), (HX + 0.13, YT - 0.1, sz * (HZ + 0.06)), 0.16, 0.22)
        for sx in (-1, 1):
            beam(m, (sx * (HX + 0.06), Y0 + 0.08, -HZ), (sx * (HX + 0.06), Y0 + 0.08, HZ), 0.14, 0.18)
            beam(m, (sx * (HX + 0.06), YT - 0.1, -HZ), (sx * (HX + 0.06), YT - 0.1, HZ), 0.14, 0.2)
    # portas
    zf = HZ + 0.03
    for d0, d1 in cfg["doors"]:
        nb = max(1, int(round((d1 - d0) / 0.3))) if near else 1
        xs = np.linspace(d0, d1, nb + 1)
        for i in range(nb):
            board(m, xs[i], xs[i + 1], Y0, 2.5, Y0, 2.5, zf, 1, "kwood", DARK, 0.8 + 0.12 * (i % 2), 0.3 * i)
        if near:
            beam(m, (d0 + 0.05, 1.05, zf + 0.04), (d1 - 0.05, 1.05, zf + 0.04), 0.12, 0.1, k=0.9)
            beam(m, (d0 + 0.05, 2.0, zf + 0.04), (d1 - 0.05, 2.0, zf + 0.04), 0.12, 0.1, k=0.9)
            fr = kitlib.place(kitlib.load(kit, "DoorFrame_Flat_WoodDark"), (d0 + d1) / 2, Y0, HZ - 0.04, 0,
                              (d1 - d0) / 1.54, 0.92, 1.0)
            m.kit(fr)
    # janelas acesas com venezianas
    for zs, lst in ((1, cfg["wins"]), (-1, cfg["back"])):
        for wx, wh in lst:
            g = zs * ((HZ - 0.03) if near else (HZ + 0.03))
            q = [(wx - wh, WY0, g), (wx + wh, WY0, g), (wx + wh, WY1, g), (wx - wh, WY1, g)]
            if zs < 0:
                q = [q[1], q[0], q[3], q[2]]
            if not near:
                m.quad(q[0], q[1], q[2], q[3], (0, 0), (1, 0), (1, 1), (0, 1), "glass")
                continue
            # vidraca em 4 quadros (cada um com um brilho: luz de dentro desigual), cruz de madeira por fora
            xm, ym = wx, (WY0 + WY1) / 2
            for ix, (xa_, xb_) in enumerate(((wx - wh, xm), (xm, wx + wh))):
                for iy, (ya_, yb_) in enumerate(((WY0, ym), (ym, WY1))):
                    qq = [(xa_, ya_, g), (xb_, ya_, g), (xb_, yb_, g), (xa_, yb_, g)]
                    if zs < 0:
                        qq = [qq[1], qq[0], qq[3], qq[2]]
                    m.quad(qq[0], qq[1], qq[2], qq[3], (0, 0), (1, 0), (1, 1), (0, 1), "glass",
                           (1.0, 0.8, 0.88, 0.7)[ix * 2 + iy])
            zc = zs * (HZ + 0.02)
            beam(m, (xm, WY0, zc), (xm, WY1, zc), 0.05, 0.05, k=0.75)
            beam(m, (wx - wh, ym, zc), (wx + wh, ym, zc), 0.05, 0.05, k=0.75)
            zo = zs * (HZ + 0.06)
            beam(m, (wx - wh - 0.08, WY0 - 0.06, zo), (wx + wh + 0.08, WY0 - 0.06, zo), 0.12, 0.1)
            beam(m, (wx - wh - 0.08, WY1 + 0.06, zo), (wx + wh + 0.08, WY1 + 0.06, zo), 0.12, 0.1)
            for sx in ((-1, 1) if cfg.get("shutters", True) else ()):
                xa, xb = wx + sx * (wh + 0.1), wx + sx * (wh + 0.1 + wh)
                za, zb = zs * (HZ + 0.08), zs * (HZ + 0.2)
                for j in range(2):
                    xa2 = xa + (xb - xa) * j / 2.0
                    xb2 = xa + (xb - xa) * (j + 1) / 2.0
                    qq = [np.array([xa2, WY0 - 0.02, za + (zb - za) * j / 2.0]),
                          np.array([xb2, WY0 - 0.02, za + (zb - za) * (j + 1) / 2.0]),
                          np.array([xb2, WY1 + 0.02, za + (zb - za) * (j + 1) / 2.0]),
                          np.array([xa2, WY1 + 0.02, za + (zb - za) * j / 2.0])]
                    uvq = [(WY0 * 0.45, DARK[0]), (WY0 * 0.45, DARK[1]), (WY1 * 0.45, DARK[1]), (WY1 * 0.45, DARK[0])]
                    if sx * zs < 0:
                        qq = [qq[1], qq[0], qq[3], qq[2]]
                    m.quad(qq[0], qq[1], qq[2], qq[3], uvq[0], uvq[1], uvq[2], uvq[3], "kwood", 0.95 - 0.08 * j)
    # telhado com as pecas Roof_Wooden_2x1_Center (2,2 m cada) esticadas ate o beiral
    k = (HZ + 0.45) / 1.5
    ty = YT + HZ * SLOPE - 0.92 * k
    npiece = int(round((2 * HX + 0.7) / 2.2))
    half = npiece * 1.1
    if near:
        piece = kitlib.load(kit, "Roof_Wooden_2x1_Center")
        for side in (0, 180):
            for i in range(npiece):
                xx = -half + 1.1 + i * 2.2
                m.kit(kitlib.place(piece, xx if side == 0 else xx, ty, 0.0, side, 1.1, k, k))
    else:
        for zs in (1, -1):
            ze = zs * (HZ + 0.45)
            ye = roof_bottom(HZ + 0.45) + 0.12
            yr = roof_bottom(0) + 0.12
            a, b = (-half, ye, ze), (half, ye, ze)
            c, d = (half, yr, 0.0), (-half, yr, 0.0)
            if zs < 0:
                a, b, c, d = b, a, d, c
            m.quad(a, b, c, d, (0, LIGHT[0]), (half, LIGHT[0]), (half, LIGHT[1]), (0, LIGHT[1]), "kwear", 0.8)
    yr = roof_bottom(0) + 0.16
    beam(m, (-half - 0.15, yr, 0), (half + 0.15, yr, 0), 0.2, 0.2, caps=near)
    if near:
        for sx in (-1, 1):
            for zs in (-1, 1):
                beam(m, (sx * (half + 0.08), yr - 0.04, 0), (sx * (half + 0.08), roof_bottom(HZ + 0.5) + 0.05, zs * (HZ + 0.5)),
                     0.08, 0.22)
                beam(m, (sx * (half + 0.08), yr - 0.15, -zs * 0.12), (sx * (half + 0.08), yr + 0.75, zs * 0.62), 0.08, 0.1,
                     k=0.95)
        for cx, cz in cfg["chim"]:
            ch = kitlib.place(kitlib.load(kit, "Prop_Chimney2"), cx, Y0, cz, 0, 0.8,
                              (roof_bottom(cz) + 1.2 - Y0) / 3.0, 0.8)
            m.kit(ch)
    else:
        for cx, cz in cfg["chim"]:
            box(m, cx - 0.38, cx + 0.38, 3.0, roof_bottom(cz) + 1.2, cz - 0.4, cz + 0.4, "masonry",
                faces=("+x", "-x", "+z", "-z", "+y"))
    m.chim = [(cx, roof_bottom(cz) + 1.2, cz) for cx, cz in cfg["chim"]]
    # placa pendurada ao lado da porta, de lado para a rua
    if cfg["sign"]:
        emblem, sx = cfg["sign"]
        x = cfg["doors"][0][0] + sx
        z0 = HZ + 0.1
        beam(m, (x, 2.62, z0), (x, 2.62, z0 + 1.0), 0.08, 0.1)
        beam(m, (x, 2.3, z0), (x, 2.62, z0 + 0.4), 0.06, 0.06)
        box(m, x - 0.04, x + 0.04, 1.75, 2.5, z0 + 0.22, z0 + 0.95, "kwood", DARK, along="z")
        for side in (1, -1):
            sign_emblem(m, emblem, x + side * 0.045, (z0 + 0.22 + z0 + 0.95) / 2, 2.12, side)
    return m


def sign_emblem(m, kind, x, zc, yc, side):
    """desenho simples pintado na placa (plano x = const, olhando para +x se side > 0)"""
    def rect(z0, z1, y0, y1, mat):
        a, b, c, d = (x, y0, z1), (x, y0, z0), (x, y1, z0), (x, y1, z1)
        if side < 0:
            a, b, c, d = b, a, d, c
        m.quad(a, b, c, d, (0, 0), (1, 0), (1, 1), (0, 1), mat)
    if kind == "mug":
        rect(zc - 0.14, zc + 0.08, yc - 0.18, yc + 0.14, "gold")
        rect(zc - 0.15, zc + 0.09, yc + 0.12, yc + 0.2, "white")
        rect(zc + 0.08, zc + 0.17, yc - 0.1, yc + 0.08, "gold")
    elif kind == "flask":
        rect(zc - 0.16, zc + 0.16, yc - 0.2, yc + 0.06, "red")
        rect(zc - 0.05, zc + 0.05, yc + 0.06, yc + 0.18, "red")
        rect(zc - 0.07, zc + 0.07, yc + 0.18, yc + 0.22, "white")
    else:   # martelo e bigorna
        rect(zc - 0.18, zc + 0.18, yc - 0.22, yc - 0.12, "iron")
        rect(zc - 0.07, zc + 0.07, yc - 0.12, yc - 0.04, "iron")
        rect(zc - 0.02, zc + 0.03, yc - 0.02, yc + 0.22, "white")
        rect(zc - 0.12, zc + 0.12, yc + 0.14, yc + 0.24, "iron")


def house(kit, near=True):
    return building(kit, HOUSE, near)


def tavern(kit, near=True):
    return building(kit, TAVERN, near)


def shop(kit, near=True):
    return building(kit, SHOP, near)


def smith(kit, near=True):
    return building(kit, SMITH, near)


def _side_board(m, x, xs_, pa, pb, k, u0):
    za, ya0, _, ya1 = pa
    zb, yb0, _, yb1 = pb
    va, vb = LIGHT
    a, b = np.array([x, ya0, za]), np.array([x, yb0, zb])
    c, d = np.array([x, yb1, zb]), np.array([x, ya1, za])
    ua, ub, uc, ud = (u0 + ya0 * 0.45, va), (u0 + yb0 * 0.45, vb), (u0 + yb1 * 0.45, vb), (u0 + ya1 * 0.45, va)
    # visto de +x, o sentido anti-horario vai de +z para -z
    if xs_ > 0:
        m.quad(b, a, d, c, ub, ua, ud, uc, "kwear", k)
    else:
        m.quad(a, b, c, d, ua, ub, uc, ud, "kwear", k)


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
    if near:
        for i in range(5):
            x, z = -0.4 + 0.2 * i, 0.15 * ((i * 7) % 3 - 1)
            m.quad((x - 0.08, 0.8, z + 0.08), (x + 0.08, 0.8, z + 0.08), (x + 0.08, 0.8, z - 0.08), (x - 0.08, 0.8, z - 0.08),
                   (0, 0), (1, 0), (1, 1), (0, 1), "ember")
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
    disc(m, 0.9, 0.34, n, "kwood", uvs=0.9)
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


# ordem = enum de src/props.h
MODELS = [("house", house), ("fence", fence), ("crate", crate), ("well", well), ("tavern", tavern),
          ("shop", shop), ("smith", smith), ("stall", stall), ("forge", forge), ("table", table),
          ("barrel", barrel)]


def bake(m):
    out, tex = [], []
    for P, UV, mat, k in zip(m.P, m.UV, m.M, m.K):
        tx, base, lit = MAT[mat]
        n = np.cross(P[1] - P[0], P[2] - P[0])
        ln = np.linalg.norm(n)
        if ln < 1e-10:
            continue
        n /= ln
        if lit:
            d = max(0.0, float(n @ SUN))
            kl = (0.55 + 0.55 * d + (0.08 * n[1] if n[1] > 0 else 0.0)) * k
        else:
            kl = 1.0
        col = np.clip(np.array(base) * kl, 0, 255)
        for p, uv in zip(P, UV):
            out.append([p[0], p[1], p[2], col[0], col[1], col[2], uv[0], uv[1]])
        tex.append(tx)
    return np.array(out, float), tex


def main():
    kit = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "src")
    lines = ["/* gerado por tools/build_props.py: casas e objetos com o 'Medieval Village MegaKit' de Quaternius (CC0) */",
             '#include "props.h"', ""]
    table, chims = [], []
    for name, fn in MODELS:
        for lod, near in (("near", True), ("far", False)):
            mm = fn(kit, near)
            if near:
                c = getattr(mm, "chim", [])
                chims.append(c[0] if c else None)
            vs, tex = bake(mm)
            cname = "pr_%s_%s" % (name, lod)
            lines.append("static const float %s_v[%d] = {" % (cname, vs.size))
            for row in vs:
                lines.append("    " + ", ".join("%.4ff" % x for x in row) + ",")
            lines.append("};")
            lines.append("static const unsigned char %s_t[%d] = { %s };" % (cname, len(tex), ", ".join(map(str, tex))))
            h = float(vs[:, 1].max())
            r = float(np.hypot(vs[:, 0], vs[:, 2]).max())
            table.append((cname, len(vs), h, r))
            print("%-6s %-4s %4d triangulos" % (name, lod, len(tex)))
    lines.append("")
    lines.append("const TreeLod prop_lods[PM_COUNT * 2] = {")
    for cname, nv, h, r in table:
        lines.append("    { %d, %s_v, %s_t, %.3ff, %.3ff }," % (nv, cname, cname, h, r))
    lines.append("};")
    lines.append("/* topo da chamine de cada modelo (x, y, z; y < 0 = sem chamine): sai fumaca dali */")
    lines.append("const float prop_chimney[PM_COUNT][3] = {")
    for c in chims:
        lines.append("    { %.3ff, %.3ff, %.3ff }," % (c if c else (0.0, -1.0, 0.0)))
    lines.append("};")
    open(os.path.join(outdir, "prop_data.c"), "w").write("\n".join(lines) + "\n")
    if os.environ.get("PREVIEW"):
        preview(kit, os.environ["PREVIEW"])


def preview(kit, out):
    """folha com a casa (perto/longe), cerca e caixote, com as texturas finais do jogo"""
    import importlib
    bt = importlib.import_module("build_textures")
    T = {}
    for name, n, mode, kk, _d in bt.TEXTURES:
        T[TX["TX_" + name.upper()]] = bt.make(name, n, mode, kk)[0]
    parts = []
    xoff = 0.0
    for name, fn in MODELS:
        for near in (True, False):
            vs, tex = bake(fn(kit, near))
            for t in range(len(tex)):
                tri = vs[t * 3:t * 3 + 3]
                parts.append(dict(V=tri[:, :3] + np.array([xoff, 0, 0]), UV=tri[:, 6:8], F=np.array([[0, 1, 2]]),
                                  mat=(tex[t], tuple(tri[0, 3:6]))))
            xoff += 8.0 if name == "house" else 3.0
    TC = {}

    def texfor(mat):
        tx, colr = mat
        if tx == 0:
            return colr
        key = (tx, colr)
        if key not in TC:
            TC[key] = np.clip(T[tx] * np.array(colr) / 128.0, 0, 255)
        return TC[key]

    kitlib.preview(parts, texfor, out, size=(1100, 520), eye=(9.0, 6.5, 16.0), at=(9.0, 2.0, 0.0), fov=60.0,
                   sun=(0, 1, 0), flat=True)


if __name__ == "__main__":
    main()
