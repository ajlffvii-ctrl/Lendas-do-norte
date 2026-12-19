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
    "glass": (0, (232, 176, 84), False),
    "dark": (0, (34, 26, 20), False),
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


# ---------------- casa ----------------
HX, HZ = 2.95, 2.2        # meia largura (x) e meia profundidade (z) das paredes
Y0, YT = 0.45, 2.95       # base das paredes (topo do alicerce) e topo
SLOPE = 0.727             # inclinacao do telhado (pecas Roof_Wooden do kit)
DOOR = (-0.6, 0.6, Y0, 2.5)
WIN = [(-1.9, 1.3, 2.3, 0.42), (1.9, 1.3, 2.3, 0.42)]      # x central, y0, y1, meia largura


def roof_bottom(z):
    return YT + (HZ - abs(z)) * SLOPE


def house(kit, near=True):
    m = Mesh()
    rng = np.random.RandomState(7)
    # alicerce de pedra (enterrado para aguentar terreno inclinado)
    box(m, -HX - 0.17, HX + 0.17, -0.9, Y0, -HZ - 0.12, HZ + 0.12, "masonry",
        faces=("+x", "-x", "+z", "-z", "+y"), uvs=0.55)
    # degrau da porta
    box(m, -0.9, 0.9, -0.5, Y0 - 0.08, HZ + 0.1, HZ + 0.75, "masonry", faces=("+x", "-x", "+z", "+y"), uvs=0.55)

    W = 0.31 if near else None
    # paredes da frente e de tras (tabuas verticais; furos de porta e janelas na frente)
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
            cuts = []
            if zs > 0:
                xc = (x0 + x1) / 2
                if DOOR[0] < xc < DOOR[1]:
                    cuts.append((DOOR[2], DOOR[3]))
                for wx, wy0, wy1, wh in WIN:
                    if wx - wh < xc < wx + wh:
                        cuts.append((wy0, wy1))
            segs, y = [], Y0
            for c0, c1 in sorted(cuts):
                if c0 > y:
                    segs.append((y, c0))
                y = c1
            if y < YT:
                segs.append((y, YT))
            for s0, s1 in segs:
                board(m, x0, x1, s0, s1, s0, s1, z, zs, "kwear", LIGHT, k, u0)
    # paredes dos lados (oitoes): tabuas ate a linha do telhado
    for xs_ in (1, -1):
        x = xs_ * (HX + 0.005)
        if not near:
            for za, zb in ((-HZ, 0.0), (0.0, HZ)):
                pts = [(za, Y0, Y0, roof_bottom(za)), (zb, Y0, Y0, roof_bottom(zb))]
                _side_board(m, x, xs_, pts[0], pts[1], 1.0, 0.0)
            continue
        n = int(round(2 * HZ / W))
        zz = np.linspace(-HZ, HZ, n + 1)
        if 0.0 not in zz:
            zz = np.sort(np.append(zz, 0.0))
        for i in range(len(zz) - 1):
            za, zb = zz[i], zz[i + 1]
            k = 0.82 + 0.28 * rng.rand()
            _side_board(m, x, xs_, (za, Y0, Y0, roof_bottom(za)), (zb, Y0, Y0, roof_bottom(zb)), k,
                        rng.rand())
    # cantoneiras e vigas de madeira escura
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

    # porta: tabuas escuras dentro da moldura do kit
    zf = HZ + 0.03
    nb = 4 if near else 1
    xs = np.linspace(DOOR[0], DOOR[1], nb + 1)
    for i in range(nb):
        board(m, xs[i], xs[i + 1], DOOR[2], DOOR[3], DOOR[2], DOOR[3], zf, 1, "kwood", DARK, 0.8 + 0.12 * (i % 2), 0.3 * i)
    if near:
        beam(m, (DOOR[0] + 0.05, 1.05, zf + 0.04), (DOOR[1] - 0.05, 1.05, zf + 0.04), 0.12, 0.1, k=0.9)
        beam(m, (DOOR[0] + 0.05, 2.0, zf + 0.04), (DOOR[1] - 0.05, 2.0, zf + 0.04), 0.12, 0.1, k=0.9)
        fr = kitlib.place(kitlib.load(kit, "DoorFrame_Flat_WoodDark"), 0.0, Y0, HZ - 0.04, 0, 0.78, 0.92, 1.0)
        m.kit(fr)
    # janelas: vidro aceso, moldura e venezianas abertas do kit
    for wx, wy0, wy1, wh in WIN:
        g = HZ - 0.03 if near else HZ + 0.03
        m.quad((wx - wh, wy0, g), (wx + wh, wy0, g), (wx + wh, wy1, g), (wx - wh, wy1, g),
               (0, 0), (1, 0), (1, 1), (0, 1), "glass")
        if near:
            m.quad((wx - 0.03, wy0, g + 0.02), (wx + 0.03, wy0, g + 0.02), (wx + 0.03, wy1, g + 0.02),
                   (wx - 0.03, wy1, g + 0.02), (0, 0.4), (1, 0.4), (1, 0.5), (0, 0.5), "kwood", 0.7)
            beam(m, (wx - wh - 0.08, wy0 - 0.06, HZ + 0.06), (wx + wh + 0.08, wy0 - 0.06, HZ + 0.06), 0.12, 0.1)
            beam(m, (wx - wh - 0.08, wy1 + 0.06, HZ + 0.06), (wx + wh + 0.08, wy1 + 0.06, HZ + 0.06), 0.12, 0.1)
            for sx in (-1, 1):     # venezianas abertas: duas tabuas de cada lado, um pouco viradas
                xa, xb = wx + sx * (wh + 0.1), wx + sx * (wh + 0.1 + wh)
                za, zb = HZ + 0.08, HZ + 0.08 + 0.12
                for j in range(2):
                    xa2 = xa + (xb - xa) * j / 2.0
                    xb2 = xa + (xb - xa) * (j + 1) / 2.0
                    q = [np.array([xa2, wy0 - 0.02, za + (zb - za) * j / 2.0]),
                         np.array([xb2, wy0 - 0.02, za + (zb - za) * (j + 1) / 2.0]),
                         np.array([xb2, wy1 + 0.02, za + (zb - za) * (j + 1) / 2.0]),
                         np.array([xa2, wy1 + 0.02, za + (zb - za) * j / 2.0])]
                    uvq = [(wy0 * 0.45, DARK[0]), (wy0 * 0.45, DARK[1]), (wy1 * 0.45, DARK[1]), (wy1 * 0.45, DARK[0])]
                    if sx < 0:
                        q = [q[1], q[0], q[3], q[2]]
                    m.quad(q[0], q[1], q[2], q[3], uvq[0], uvq[1], uvq[2], uvq[3], "kwood", 0.95 - 0.08 * j)
    # telhado: pecas Roof_Wooden_2x1_Center (3 por agua), esticadas para cobrir a casa com beiral
    k = (HZ + 0.45) / 1.5
    ty = YT + HZ * SLOPE - 0.92 * k
    if near:
        piece = kitlib.load(kit, "Roof_Wooden_2x1_Center")
        for side in (0, 180):
            for i in (-1, 0, 1):
                xx = i * 2.2 if side == 0 else -i * 2.2
                m.kit(kitlib.place(piece, xx, ty, 0.0, side, 1.1, k, k))
    else:
        for zs in (1, -1):
            ze = zs * (HZ + 0.45)
            ye = roof_bottom(HZ + 0.45) + 0.12
            yr = roof_bottom(0) + 0.12
            a, b = (-3.3, ye, ze), (3.3, ye, ze)
            c, d = (3.3, yr, 0.0), (-3.3, yr, 0.0)
            if zs < 0:
                a, b, c, d = b, a, d, c
            m.quad(a, b, c, d, (0, LIGHT[0]), (3.0, LIGHT[0]), (3.0, LIGHT[1]), (0, LIGHT[1]), "kwear", 0.8)
    # cumeeira, testeiras nas pontas e chifres cruzados (estilo nordico)
    yr = roof_bottom(0) + 0.16
    beam(m, (-3.45, yr, 0), (3.45, yr, 0), 0.2, 0.2, caps=near)
    if near:
        for sx in (-1, 1):
            for zs in (-1, 1):
                beam(m, (sx * 3.38, yr - 0.04, 0), (sx * 3.38, roof_bottom(HZ + 0.5) + 0.05, zs * (HZ + 0.5)), 0.08, 0.22)
                beam(m, (sx * 3.38, yr - 0.15, -zs * 0.12), (sx * 3.38, yr + 0.75, zs * 0.62), 0.08, 0.1, k=0.95, caps=True)
        # chamine do kit
        ch = kitlib.place(kitlib.load(kit, "Prop_Chimney2"), 2.0, Y0, -1.0, 0, 0.8, 1.55, 0.8)
        m.kit(ch)
    else:
        box(m, 1.6, 2.35, 3.0, 4.9, -1.4, -0.6, "masonry", faces=("+x", "-x", "+z", "-z", "+y"))
    return m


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


MODELS = [("house", house), ("fence", fence), ("crate", crate)]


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
    table = []
    for name, fn in MODELS:
        for lod, near in (("near", True), ("far", False)):
            vs, tex = bake(fn(kit, near))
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
    open(os.path.join(outdir, "prop_data.c"), "w").write("\n".join(lines) + "\n")
    if os.environ.get("PREVIEW"):
        preview(kit, os.environ["PREVIEW"])


def preview(kit, out):
    """folha com a casa (perto/longe), cerca e caixote, com as texturas finais do jogo"""
    import importlib
    bt = importlib.import_module("build_textures")
    T = {}
    for name, n, mode, kk in bt.TEXTURES:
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
