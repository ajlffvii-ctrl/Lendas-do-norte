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
import zlib
import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from decimate import decimate          # noqa: E402

# (nome no pacote, nome no jogo, altura final em m, triangulos perto, triangulos longe)
MODELS = [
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
TX_BARK, TX_NEEDLES, TX_SNOW, TX_ROCK, TX_KWOOD = 6, 7, 4, 3, 14
TX_LEAVES, TX_PINEBR, TX_TUFT, TX_FLOWERS, TX_BUSHLEAF = 19, 20, 21, 22, 23    # folhagem com recorte (src/tex.h)
LEAFY = ("leaves", "leaves_dark", "DarkGreen")
# folhagem por planos com recorte: (base perto, base longe, planos perto, planos longe)
TRONCO_LONGE = 74          # triangulos do tronco do carvalho de longe (dos 110)
FOLIAGE = {"oak": (240, 110, 36, 14), "pine": (130, 60, 12, 7), "bush": (50, 24, 22, 9)}
MAT = {
    "Gray": (TX_ROCK, (132, 129, 122), 0.9),
    "trunk_inner": (TX_KWOOD, (150, 122, 86), 1.2),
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


def reduce_apart(V, F, mats, ntrunk, nleaves):
    """tronco e copa reduzidos cada um com a sua conta de triangulos"""
    tr = np.array([m.startswith("trunk") for m in mats])
    Vs, Fs, Ms, o = [], [], [], 0
    for k, n in ((tr, ntrunk), (~tr, nleaves)):
        u, iv = np.unique(F[k], return_inverse=True)
        v, f, m = reduce(V[u], iv.reshape(-1, 3), [x for x, q in zip(mats, k) if q], n)
        Vs.append(v); Fs.append(f + o); Ms += m; o += len(v)
    return np.vstack(Vs), np.vstack(Fs), Ms


def no_cacho(P, n, sc, k):
    """u, v dos cantos de um triangulo do miolo da copa na textura do cacho de folhas: os cantos caem na beirada recortada dela, para o
    triangulo nao mostrar as quinas"""
    e1 = np.cross(n, [0, 1, 0] if abs(n[1]) < 0.9 else [1, 0, 0]); e1 /= np.linalg.norm(e1)
    q = np.c_[P @ e1, P @ np.cross(n, e1)]
    ang = k * 2.399963                                  # cada triangulo pega as folhas de um jeito
    q = q @ np.array([[np.cos(ang), -np.sin(ang)], [np.sin(ang), np.cos(ang)]])
    lo, hi = q.min(0), q.max(0)
    return 0.5 + (q - (lo + hi) / 2) * np.clip(0.88 / (hi - lo).max(), 0.6 * sc, 1.9 * sc)


def bake(V, F, mats, oak, dark=1.0, bark=None, folha=None):
    """vertices soltos: x y z r g b u v, textura por triangulo. folha: (textura, cor, escala) do cacho, para o miolo da copa"""
    out, tex = [], []
    for f, m in zip(F, mats):
        k = mat_of(m)
        tx, base, sc = MAT[k]
        if oak and k in OAK_LEAVES:
            base = OAK_LEAVES[k]
        if bark is not None and k == "trunk":
            base = bark
        a, b, c = V[f[0]], V[f[1]], V[f[2]]
        n = np.cross(b - a, c - a)
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            continue
        n /= ln
        d = max(0.0, float(n @ SUN))
        kl = 0.55 + 0.55 * d + (0.08 * n[1] if n[1] > 0 else 0.0)
        if k in LEAFY:
            kl *= dark
        col = np.clip(np.array(base) * kl, 0, 255)
        if k == "Gray":
            # pedra mais escura, com musgo nas faces de cima (em manchas)
            ctr = (a + b + c) / 3
            moss = np.clip((n[1] - 0.35) / 0.4, 0, 1) * (0.55 + 0.45 * np.sin(ctr[0] * 7.1 + ctr[2] * 5.3))
            col = np.clip(np.array(base) * 0.82 * kl * (1 - moss) + np.array([78, 98, 52]) * kl * moss, 0, 255)
        if folha is not None and k in LEAFY:            # as mesmas folhas dos cachos: sem isso o miolo aparecia como um bloco liso
            tx = folha[0]
            col = np.clip(np.array([folha[1]] * 3) * kl * (0.88 if k == "leaves_dark" else 1.0), 0, 255)
            for p, t in zip((a, b, c), no_cacho(np.array([a, b, c]), n, folha[2], len(tex))):
                out.append([p[0], p[1], p[2], col[0], col[1], col[2], t[0], t[1]])
            tex.append(tx)
            continue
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


def _gain(name):
    import json
    g = json.load(open(os.path.join(os.path.dirname(__file__), "..", "assets", "textures", "gain.json")))
    return float(g[name])


def _quad(out, tex, c, a, b, uv, col, tx):
    """quadrilatero c + a*u + b*v (u, v em -1..1), as duas faces"""
    P = [c - a - b, c + a - b, c + a + b, c - a + b]
    T = [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])]
    for tri in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        for i in tri:
            cc = col[i] if np.ndim(col) == 2 else col
            out.append([P[i][0], P[i][1], P[i][2], cc[0], cc[1], cc[2], T[i][0], T[i][1]])
        tex.append(tx)


def _vnormals(V, F):
    N = np.zeros_like(V)
    fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
    for k in range(3):
        np.add.at(N, F[:, k], fn)
    return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)


def espalha(V, FL, A, n, rng):
    """triangulos da copa para os cachos de folhas, um no meio de cada pedaco igual da copa:
    ao acaso, um galho inteiro podia ficar so com o miolo liso"""
    c = rng.choice(len(FL), 60 * n, p=A / A.sum())
    P = V[FL[c]].mean(1)
    esc = [0]
    d = np.linalg.norm(P - P[0], axis=1)
    while len(esc) < n:                                 # comeca espalhado
        k = int(np.argmax(d))
        esc.append(k)
        d = np.minimum(d, np.linalg.norm(P - P[k], axis=1))
    C = P[esc]
    for _ in range(12):                                 # e cada um vai para o meio do seu pedaco
        g = np.argmin(np.linalg.norm(P[:, None] - C[None], axis=2), axis=1)
        C = np.array([P[g == k].mean(0) if (g == k).any() else C[k] for k in range(n)])
    return c[np.argmin(np.linalg.norm(P[:, None] - C[None], axis=2), axis=0)]


def foliage(kind, V, F, mats, ncards, seed):
    """planos com textura de folhas: cachos sobre a copa (carvalho/arbusto) ou galhos em volta do tronco (pinheiro)"""
    rng = np.random.default_rng(seed)
    out, tex = [], []
    lf = np.array([m in LEAFY for m in mats])
    FL = F[lf]
    y0, y1 = V[FL][:, :, 1].min(), V[FL][:, :, 1].max()
    if kind in ("oak", "bush"):
        txl = TX_LEAVES if kind == "oak" else TX_BUSHLEAF
        g = _gain("leaves" if kind == "oak" else "bushleaf")
        A = 0.5 * np.linalg.norm(np.cross(V[FL[:, 1]] - V[FL[:, 0]], V[FL[:, 2]] - V[FL[:, 0]]), axis=1)
        if kind == "bush":                              # a parte de baixo do arbusto encosta no chao: folha ali nao aparece
            nf = np.cross(V[FL[:, 1]] - V[FL[:, 0]], V[FL[:, 2]] - V[FL[:, 0]])
            A = A * ~((nf[:, 1] < 0.1 * np.linalg.norm(nf, axis=1)) & (V[FL][:, :, 1].mean(1) < y0 + 0.4 * (y1 - y0)))
        fi = espalha(V, FL, A, ncards, rng)
        size = (1.5 if kind == "oak" else 0.6) * (V[FL][:, :, 1].max() / (6.0 if kind == "oak" else 0.85)) ** 0.5
        for f in fi:
            a, b, c = V[FL[f, 0]], V[FL[f, 1]], V[FL[f, 2]]
            r1, r2 = rng.random(2)
            if r1 + r2 > 1:
                r1, r2 = 1 - r1, 1 - r2
            p = a + (b - a) * r1 + (c - a) * r2
            n = np.cross(b - a, c - a); n /= np.linalg.norm(n)
            sz = size * rng.uniform(0.8, 1.15)
            ctr = p - n * sz * 0.12
            t1 = np.cross(n, [0, 1, 0] if abs(n[1]) < 0.9 else [1, 0, 0]); t1 /= np.linalg.norm(t1)
            t2 = np.cross(n, t1)
            ang = rng.uniform(0, np.pi)
            u_ = t1 * np.cos(ang) + t2 * np.sin(ang)
            v_ = np.cross(n, u_)
            hf = (p[1] - y0) / max(y1 - y0, 1e-3)
            kl = (0.58 + 0.38 * max(0.0, float(n @ SUN)) + 0.2 * hf) * rng.uniform(0.9, 1.08)
            col = np.clip(np.array([g, g, g]) * kl, 0, 255)
            fl = [0, 0, 1, 1] if rng.random() < 0.5 else [1, 0, 0, 1]
            h = sz / 2
            _quad(out, tex, ctr, u_ * h, v_ * h, fl, col, txl)
            # o segundo plano cruza o primeiro (contem a normal): volume de qualquer angulo
            _quad(out, tex, ctr + n * sz * 0.08, u_ * h * 0.9, n * h * 0.8, [0, 0, 1, 1], col * 0.9, txl)
    else:
        g = _gain("pinebr")
        P = V[np.unique(FL)]
        nlev = ncards
        per = 5 if ncards >= 8 else 4
        ga = np.pi * (3 - np.sqrt(5))
        k = 0
        for li in range(nlev):
            t = (li + 0.5) / nlev
            y = y0 + 0.15 + (y1 - y0 - 0.55) * t
            m = np.abs(P[:, 1] - y) < 0.3
            R = float(np.hypot(P[m, 0], P[m, 2]).max()) if m.any() else 0.3
            R = max(R, 0.25) * 1.3
            for j in range(per):
                ang = k * ga + rng.uniform(-0.2, 0.2); k += 1
                d = np.array([np.cos(ang), 0.0, np.sin(ang)])
                side = np.array([-d[2], 0.0, d[0]])
                droop = rng.uniform(0.25, 0.4)
                tip = d * R + np.array([0, -droop * R, 0])
                root = np.array([0.0, y + 0.06, 0.0]) + d * 0.06
                ctr = (root + tip) / 2
                along = (tip - root) / 2
                W = R * 0.55
                # o lado inclina um pouco (galho em "V" aberto para cima)
                sd = side * W + np.array([0, 0.12 * W, 0])
                kl = (0.52 + 0.36 * t) * rng.uniform(0.9, 1.08)
                col = np.clip(np.array([g, g, g]) * kl, 0, 255)
                cols = [col * 0.82, col * 1.06, col * 1.06, col * 0.82]     # raiz mais escura (dentro da copa)
                _quad(out, tex, ctr, along, sd, [0, 0, 1, 1], cols, TX_PINEBR)
        # ponta: dois planos de pe, cruzados
        top = np.array([0.0, y1 - 0.55, 0.0])
        for ang in (0.3, 0.3 + np.pi / 2):
            d = np.array([np.cos(ang), 0, np.sin(ang)])
            col = np.clip(np.array([g, g, g]) * 0.9, 0, 255)
            _quad(out, tex, top, np.array([0, 0.55, 0]), d * 0.32, [1, 0, 0, 1], col, TX_PINEBR)
    return out, tex


def clutter_patch(variant, seed):
    """um quadrado de 2 x 2 m de chao (centro na origem): tufos de capim, flores e pedrinhas"""
    rng = np.random.default_rng(seed)
    # (capim, flores, pedrinhas, samambaias, capim alto?)
    nt, nf, npb, nfern, tall = [(12, 0, 0, 0, 0), (9, 3, 0, 0, 0), (8, 0, 3, 0, 0), (9, 0, 0, 0, 1),
                                (4, 0, 0, 2, 0), (6, 0, 1, 1, 0)][variant]
    out, tex = [], []
    gt, gf, gp = _gain("tuft"), _gain("flowers"), _gain("pinebr")
    pts = []
    def spot(gap=0.3):
        for _ in range(60):
            p = rng.uniform(-0.9, 0.9, 2)
            if all(np.hypot(*(p - q)) > gap for q in pts):
                break
        pts.append(p)
        return p
    for k in range(nfern):
        # samambaia: roseta de folhas (o galho de agulhas serve de fronde), saindo do centro e arqueando
        x, z = spot(0.7)
        nfr = 7
        L = rng.uniform(0.55, 0.75)
        a0 = rng.uniform(0, 2 * np.pi)
        for j in range(nfr):
            a = a0 + j * 2 * np.pi / nfr + rng.uniform(-0.2, 0.2)
            d = np.array([np.cos(a), 0.0, np.sin(a)])
            up = rng.uniform(0.45, 0.75)
            along = (d * np.cos(up) + np.array([0, np.sin(up), 0])) * L / 2
            ctr = np.array([x, 0.02, z]) + along
            side = np.array([-d[2], 0.0, d[0]]) * L * 0.22
            kl = rng.uniform(0.8, 1.0)
            col = np.clip(np.array([gp * 0.95, gp * 1.15, gp * 0.7]) * kl, 0, 255)
            _quad(out, tex, ctr, along, side, [0, 0, 1, 1], [col * 0.7, col * 1.05, col * 1.05, col * 0.7], TX_PINEBR)
    for k in range(nt + nf):
        x, z = spot()
        fl = k >= nt
        h = rng.uniform(0.24, 0.36) if fl else (rng.uniform(0.5, 0.78) if tall else rng.uniform(0.24, 0.42))
        w = h * rng.uniform(0.75, 1.0) * (0.7 if tall else 1.0)
        g = gf if fl else gt
        kl = rng.uniform(0.7, 0.88)
        bot, top = np.array([g, g, g]) * kl * 0.72, np.array([g, g, g]) * kl * 1.04
        cols = [bot, bot, top, top]
        a0 = rng.uniform(0, np.pi)
        for a in (a0, a0 + np.pi / 2):
            d = np.array([np.cos(a), 0.0, np.sin(a)])
            # o alto da folha fica um ponto para dentro: na borda o filtro misturava o pe do capim (a textura repete) e saia um risco
            _quad(out, tex, np.array([x, h / 2 - 0.03, z]), d * w / 2, np.array([0, h / 2, 0]), [0, 1, 1, 0.017],
                  [np.clip(c, 0, 255) for c in cols], TX_FLOWERS if fl else TX_TUFT)
    for k in range(npb):
        x, z = spot()
        r = rng.uniform(0.06, 0.12)
        n = 5
        ang = np.sort(rng.uniform(0, 2 * np.pi, n))
        ring = [np.array([x + np.cos(a) * r * rng.uniform(0.8, 1.2), -0.01, z + np.sin(a) * r * rng.uniform(0.8, 1.2)]) for a in ang]
        topp = np.array([x, r * rng.uniform(0.5, 0.8), z])
        for i in range(n):
            a, b = ring[i], ring[(i + 1) % n]
            nrm = np.cross(b - a, topp - a); nrm /= np.linalg.norm(nrm)
            kl = 0.6 + 0.45 * max(0.0, float(nrm @ SUN))
            col = np.clip(np.array([126, 122, 114]) * kl, 0, 255)
            for p_ in (a, topp, b):
                out.append([p_[0], p_[1], p_[2], col[0], col[1], col[2], p_[0] * 2.0, p_[2] * 2.0])
            tex.append(TX_ROCK)
    return np.array(out, float), tex


def thin_trunk(V, F, mats, k=0.62):
    """afina o tronco (so abaixo da copa): cada vertice se aproxima do eixo do tronco naquela altura"""
    lf = np.array([m in LEAFY for m in mats])
    tr = np.array([m.startswith("trunk") for m in mats])
    if not lf.any() or not tr.any():
        return V
    y0 = V[F[lf]][:, :, 1].min()
    vi = np.unique(F[tr])
    V = V.copy()
    P = V[vi]
    out = P.copy()
    for i, p in enumerate(P):
        if p[1] > y0:
            continue
        m = np.abs(P[:, 1] - p[1]) < 0.15
        c = P[m][:, [0, 2]].mean(0)
        f = k + (1 - k) * np.clip((p[1] - (y0 - 0.9)) / 0.9, 0, 1)
        out[i, [0, 2]] = c + (p[[0, 2]] - c) * f
    V[vi] = out
    return V


BARK = {"oak1": (104, 74, 48), "oak2": (98, 86, 70), "oak3": (82, 62, 44)}   # casca de cada carvalho


def shrink_leaves(V, F, mats, d):
    """afunda a copa original (vira o miolo escuro por tras dos planos)"""
    lf = np.array([m in LEAFY for m in mats])
    if not lf.any():
        return V
    N = _vnormals(V, F[lf])
    vi = np.unique(F[lf])
    V = V.copy()
    V[vi] -= N[vi] * d
    return V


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
        kind = "oak" if oak else "bush" if name.startswith("bush") else \
            "pine" if name.startswith("pine") and not name.endswith("s") else None
        for li, (lod, tgt) in enumerate((("near", tn), ("far", tf))):
            if kind:
                fb = FOLIAGE[kind]
                V2 = shrink_leaves(V, F, mats, {"oak": 0.26, "pine": 0.3, "bush": 0.1 + 0.08 * li}[kind])   # o miolo enche os vaos entre os cachos
                if kind == "oak":
                    V2 = thin_trunk(V2, F, mats)
                if kind == "oak" and li == 1:       # de longe o tronco tem a conta dele: junto com a copa ele perdia os galhos e ela ficava solta no ar
                    Vr, Fr, Mr = reduce_apart(V2, F, mats, TRONCO_LONGE, fb[li] - TRONCO_LONGE)
                else:
                    Vr, Fr, Mr = reduce(V2, F, mats, fb[li])
                fl = {"oak": (TX_LEAVES, _gain("leaves"), 0.67), "bush": (TX_BUSHLEAF, _gain("bushleaf"), 1.67)}.get(kind)
                vs, tex = bake(Vr, Fr, Mr, oak, dark=0.84 if fl else 0.6, bark=BARK.get(name), folha=fl)
                ex, et = foliage(kind, V, F, mats, fb[2 + li], zlib.crc32(name.encode()) & 0xffff)
                vs = np.vstack([vs, np.array(ex, float)]) if ex else vs
                tex = list(tex) + et
            else:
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
    # capim, flores e pedrinhas do chao (uma celula de 2 x 2 m; mesma malha perto e longe)
    for v in range(6):
        vs, tex = clutter_patch(v, 100 + v)
        for lod in ("near", "far"):
            cname = "tr_grass%d_%s" % (v + 1, lod)
            lines.append("static const float %s_v[%d] = {" % (cname, vs.size))
            for row in vs:
                lines.append("    " + ", ".join("%.4ff" % x for x in row) + ",")
            lines.append("};")
            lines.append("static const unsigned char %s_t[%d] = { %s };" % (cname, len(tex), ", ".join(map(str, tex))))
            table.append((cname, len(vs), 0.6, 1.0))
        print("grass%d    %4d triangulos" % (v + 1, len(tex)))
    lines.append("")
    lines.append("const TreeLod tree_lods[TREE_NMODELS * 2] = {")
    for cname, nv, h, r in table:
        lines.append("    { %d, %s_v, %s_t, %.3ff, %.3ff }," % (nv, cname, cname, h, r))
    lines.append("};")
    open(os.path.join(outdir, "tree_data.c"), "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
