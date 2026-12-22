"""Casas do 'Medieval Village Pack' de Quaternius (CC0) no lugar das casas
montadas do MegaKit: substitui os arrays pr_house/pr_tavern/pr_shop/pr_smith
de src/prop_data.c (perto e longe), mantendo pegada e altura parecidas com
as atuais para nao quebrar colisao nem posicoes da vila.

Uso: python3 tools/build_village_houses.py PASTA_COM_GLBS [src/prop_data.c]
GLBs esperados: house2.glb (casa), house3.glb (armazem),
blacksmith.glb (ferraria), inn.glb (taverna).
"""
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gltf  # noqa: E402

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
# material do pacote -> (textura do jogo, cor base sRGB)
MAT = {
    "Plaster": (TX["TX_KPLASTER"], (216, 200, 160)),
    "Beige": (TX["TX_KPLASTER"], (216, 200, 160)),
    "Wood": (TX["TX_KWOOD"], (150, 108, 72)),
    "Wood_Light": (TX["TX_KWOOD"], (190, 150, 104)),
    "Wood_Side": (TX["TX_KWEAR"], (176, 140, 96)),
    "Stone": (TX["TX_KROCK"], (128, 130, 138)),
    "Stone_Light": (TX["TX_KROCK"], (160, 166, 172)),
    "Stone_Dark": (TX["TX_MASONRY"], (104, 112, 124)),
    "RoofTiles": (TX["TX_SHINGLE"], (44, 128, 140)),
    "RoofTiles_Red": (TX["TX_SHINGLE"], (168, 62, 44)),
    "Windows": (0, (240, 190, 96)),
}
# modelo -> (arquivo, escala, alvo de triangulos perto, longe)
MODELS = {
    "house": ("house2.glb", 1.62, 2800, 500),
    "shop": ("house3.glb", 1.58, 2800, 500),
    "smith": ("blacksmith.glb", 1.55, 3000, 540),
    "tavern": ("inn.glb", 1.78, 3200, 600),
}


def node_mat(n):
    M = np.eye(4)
    if "matrix" in n:
        return np.array(n["matrix"]).reshape(4, 4).T
    t = n.get("translation", [0, 0, 0])
    s = n.get("scale", [1, 1, 1])
    x, y, z, w = n.get("rotation", [0, 0, 0, 1])
    R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                  [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                  [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    M[:3, :3] = R @ np.diag(s)
    M[:3, 3] = t
    return M


def load(path):
    g = gltf.GLTF(path)
    tris = []  # (pos 3x3, uv 3x2, material)

    def walk(i, M):
        n = g.j["nodes"][i]
        M = M @ node_mat(n)
        if "mesh" in n:
            for p in g.j["meshes"][n["mesh"]]["primitives"]:
                pos = g.acc(p["attributes"]["POSITION"])
                uv = (g.acc(p["attributes"]["TEXCOORD_0"])
                      if "TEXCOORD_0" in p["attributes"] else np.zeros((len(pos), 2)))
                pos = (np.c_[pos, np.ones(len(pos))] @ M.T)[:, :3]
                idx = (g.acc(p["indices"]).ravel() if "indices" in p
                       else np.arange(len(pos)))
                mat = g.j["materials"][p["material"]]["name"]
                for t in idx.reshape(-1, 3):
                    tris.append((pos[t], uv[t], mat))
        for c in n.get("children", []):
            walk(c, M)

    for i in g.j["scenes"][0]["nodes"]:
        walk(i, np.eye(4))
    return tris


def decimate(tris, target):
    """agrupa vertices numa grade ate caber no alvo (some com detalhe fino)"""
    if len(tris) <= target:
        return tris
    cell = 0.02
    for _ in range(40):
        out = []
        for pos, uv, mat in tris:
            q = np.round(pos / cell) * cell
            if len({tuple(v) for v in q}) < 3:
                continue
            out.append((q, uv, mat))
        if len(out) <= target:
            return out
        cell *= 1.18
    return out


def bake(tris, scale):
    out, tex = [], []
    for pos, uv, mat in tris:
        tx, base = MAT.get(mat, (0, (160, 160, 160)))
        n = np.cross(pos[1] - pos[0], pos[2] - pos[0])
        ln = np.linalg.norm(n)
        if ln < 1e-10:
            continue
        n = n / ln
        if mat == "Windows":
            kl = 1.0
        else:
            d = max(0.0, float(n @ SUN))
            kl = 0.55 + 0.55 * d + (0.08 * n[1] if n[1] > 0 else 0.0)
        col = np.clip(np.array(base, float) * kl, 0, 255)
        ax = int(np.argmax(np.abs(n)))
        for p in pos:
            q = p * scale
            if ax == 0:
                u, v = q[2] * 0.45, -q[1] * 0.45
            elif ax == 1:
                u, v = q[0] * 0.45, q[2] * 0.45
            else:
                u, v = q[0] * 0.45, -q[1] * 0.45
            out.append([q[0], q[1], q[2], col[0], col[1], col[2], u, v])
        tex.append(tx)
    return np.array(out, float), tex


def main():
    folder = sys.argv[1]
    prop = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "src", "prop_data.c")
    src = open(prop).read()
    for name, (fn, scale, near_t, far_t) in MODELS.items():
        tris = load(os.path.join(folder, fn))
        for lod, target in (("near", near_t), ("far", far_t)):
            vs, tex = bake(decimate(tris, target), scale)
            cname = "pr_%s_%s" % (name, lod)
            varr = ("static const float %s_v[%d] = {\n" % (cname, vs.size) +
                    "".join("    " + ", ".join("%.4ff" % x for x in row) + ",\n"
                            for row in vs) + "};")
            tarr = ("static const unsigned char %s_t[%d] = { %s };" %
                    (cname, len(tex), ", ".join(map(str, tex))))
            src = re.sub(r"static const float %s_v\[\d+\] = \{.*?\n\};" % cname,
                         lambda m: varr, src, flags=re.S)
            src = re.sub(r"static const unsigned char %s_t\[\d+\] = \{.*?\};" % cname,
                         lambda m: tarr, src, flags=re.S)
            # atualiza a linha da tabela prop_lods (nverts, altura, raio)
            h = float(vs[:, 1].max())
            r = float(np.hypot(vs[:, 0], vs[:, 2]).max())
            src = re.sub(r"\{ \d+, %s_v, %s_t, [\d.]+f, [\d.]+f \}" % (cname, cname),
                         "{ %d, %s_v, %s_t, %.3ff, %.3ff }" % (len(vs), cname, cname, h, r),
                         src)
            print("%-7s %-4s %4d triangulos  altura %.2f raio %.2f" %
                  (name, lod, len(tex), h, r))
    open(prop, "w").write(src)


if __name__ == "__main__":
    main()
