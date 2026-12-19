"""Arvores, pedras, toco e arbustos do cenario a partir do 'low poly nature pack' de flo-bit (CC0):
https://github.com/flo-bit/low-poly-asset-packs  (nature-pack/obj)

Cada modelo vira duas versoes (perto e longe), reduzidas por colapso de arestas (QEM),
com cor ja iluminada por face (visual facetado do pacote), coordenadas de textura por
projecao no plano da face (casca no tronco, folhas na copa, neve) e altura normalizada.
Saida: src/tree_data.c  (vertices soltos: 3 por triangulo)

uso: python3 tools/build_trees.py PASTA_DO_PACOTE [pasta_saida]
"""
import os
import sys
import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from decimate import decimate          # noqa: E402

# (nome no pacote, nome no jogo, altura final em m, triangulos perto, triangulos longe)
MODELS = [
    ("pine_tree_1", "pine1", 5.4, 300, 150),
    ("pine_tree_2", "pine2", 5.6, 300, 150),
    ("pine_tree_3", "pine3", 4.4, 260, 130),
    ("pine_tree_1_snow", "pine1s", 5.4, 380, 190),
    ("pine_tree_2_snow", "pine2s", 5.6, 380, 190),
    ("common_tree_1", "oak1", 6.0, 420, 200),
    ("common_tree_2", "oak2", 5.4, 380, 180),
    ("common_tree_3", "oak3", 6.0, 420, 200),
    # pedras, toco e arbustos (mesmo pacote)
    ("stone_4", "rock1", 1.3, 140, 60),
    ("stone_5", "rock2", 1.3, 72, 40),
    ("stone_2", "rock3", 1.0, 40, 30),
    ("tree_stump_1", "stump1", 0.7, 80, 40),
    ("bush_1", "bush1", 0.85, 130, 60),
    ("bush_2", "bush2", 0.85, 130, 60),
    ("bush_3", "bush3", 0.9, 130, 60),
]

# textura e cor base por material (a cor do vertice; a textura so da o detalhe)
TX_BARK, TX_NEEDLES, TX_SNOW, TX_ROCK, TX_WOOD = 6, 7, 4, 3, 8
MAT = {
    "Gray": (TX_ROCK, (132, 129, 122), 0.9),
    "trunk_inner": (TX_WOOD, (178, 144, 100), 1.2),
    "DarkGreen": (TX_NEEDLES, (60, 96, 46), 1.3),
    "Red": (0, (176, 32, 36), 1.0),
    "trunk": (TX_BARK, (104, 74, 48), 1.6),
    "leaves": (TX_NEEDLES, (54, 92, 50), 1.1),
    "leaves_dark": (TX_NEEDLES, (40, 74, 42), 1.1),
    "snow": (TX_SNOW, (232, 236, 244), 0.8),
}
OAK_LEAVES = {"leaves": (68, 104, 52), "leaves_dark": (52, 86, 44)}
SUN = np.array([0.45, 0.8, -0.35])
SUN /= np.linalg.norm(SUN)


def load(base, name):
    mtl, cur = {}, None
    for line in open(os.path.join(base, name + ".mtl")):
        p = line.split()
        if p and p[0] == "newmtl":
            cur = p[1]
            mtl[cur] = 1
    V, F, M, m = [], [], [], None
    for line in open(os.path.join(base, name + ".obj")):
        p = line.split()
        if not p:
            continue
        if p[0] == "v":
            V.append([float(x) for x in p[1:4]])
        elif p[0] == "usemtl":
            m = p[1]
        elif p[0] == "f":
            idx = [int(q.split("/")[0]) - 1 for q in p[1:]]
            for k in range(1, len(idx) - 1):
                F.append([idx[0], idx[k], idx[k + 1]])
                M.append(m)
    return np.array(V, float), np.array(F, int), M


def mat_of(m):
    for k in ("leaves_dark", "leaves", "snow", "trunk_inner", "trunk", "Gray", "DarkGreen", "Red"):
        if m.startswith(k):
            return k
    return "trunk"


def reduce(V, F, mats, target):
    names = sorted(set(mats))
    ids = np.array([names.index(m) for m in mats])
    cols = np.array([[i * 90.0, 0, 0] for i in ids])     # costura entre materiais
    wb = np.zeros((len(V), 2), int)
    ww = np.zeros((len(V), 2))
    ww[:, 0] = 1
    if len(F) > target:
        V, F, cols, _, _ = decimate(V, F, cols, wb, ww, target, seam_w=8.0)
    mats = [names[int(round(c[0] / 90.0))] for c in cols]
    return np.asarray(V), np.asarray(F), mats


def bake(V, F, mats, oak):
    """vertices soltos: x y z r g b u v, textura por triangulo"""
    out, tex = [], []
    for f, m in zip(F, mats):
        k = mat_of(m)
        tx, base, sc = MAT[k]
        if oak and k in OAK_LEAVES:
            base = OAK_LEAVES[k]
        a, b, c = V[f[0]], V[f[1]], V[f[2]]
        n = np.cross(b - a, c - a)
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            continue
        n /= ln
        d = max(0.0, float(n @ SUN))
        kl = 0.55 + 0.55 * d + (0.08 * n[1] if n[1] > 0 else 0.0)
        col = np.clip(np.array(base) * kl, 0, 255)
        an = np.abs(n)
        for p in (a, b, c):
            if an[1] >= an[0] and an[1] >= an[2]:
                u, v = p[0], p[2]
            elif an[0] >= an[2]:
                u, v = p[2], -p[1]
            else:
                u, v = p[0], -p[1]
            out.append([p[0], p[1], p[2], col[0], col[1], col[2], u * sc, v * sc])
        tex.append(tx)
    return np.array(out, float), tex


def main():
    base = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else "src"
    lines = ["/* gerado por tools/build_trees.py: arvores do 'low poly nature pack' de flo-bit (CC0) */",
             '#include "trees.h"', ""]
    table = []
    for src, name, height, tn, tf in MODELS:
        V, F, M = load(base, src)
        if not name.startswith(("pine", "oak")):     # objetos soltos: centra no chao
            V = V - np.array([(V[:, 0].min() + V[:, 0].max()) / 2, 0.0, (V[:, 2].min() + V[:, 2].max()) / 2])
        V = V - np.array([0.0, V[:, 1].min(), 0.0])
        V *= height / V[:, 1].max()
        mats = [mat_of(m) for m in M]
        oak = name.startswith("oak")
        rad = float(np.abs(V[:, [0, 2]]).max())
        for lod, tgt in (("near", tn), ("far", tf)):
            Vr, Fr, Mr = reduce(V, F, mats, tgt)
            vs, tex = bake(Vr, Fr, Mr, oak)
            cname = "tr_%s_%s" % (name, lod)
            lines.append("static const float %s_v[%d] = {" % (cname, vs.size))
            for row in vs:
                lines.append("    " + ", ".join("%.4ff" % x for x in row) + ",")
            lines.append("};")
            lines.append("static const unsigned char %s_t[%d] = { %s };" % (cname, len(tex), ", ".join(map(str, tex))))
            table.append((cname, len(vs), height, rad))
            print("%-8s %-4s %4d triangulos (original %d)" % (name, lod, len(tex), len(F)))
    lines.append("")
    lines.append("const TreeLod tree_lods[TREE_NMODELS * 2] = {")
    for cname, nv, h, r in table:
        lines.append("    { %d, %s_v, %s_t, %.3ff, %.3ff }," % (nv, cname, cname, h, r))
    lines.append("};")
    open(os.path.join(outdir, "tree_data.c"), "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
