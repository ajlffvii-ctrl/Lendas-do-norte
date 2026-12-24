"""Gera src/skin_data.c com personagens humanos realistas e modulares
(Quaternius Universal Base Characters + Universal Animation Library, CC0).
Uso: python3 build_humans.py <dir_src> [--preview]"""
import os
import sys
import numpy as np
import human
import gltf
from human import box, cyl, xform
import decimate
import outfits
import armor
import armor2

FPS = 15.0
SLOTS = ["IDLE", "WALK", "RUN", "ATTACK", "DEATH", "HIT", "CAST", "SPRINT", "TALK",
         "ATTACK2", "ATTACK3", "JUMP", "FALL", "LAND", "POWER",
         "UIDLE", "UATK1", "UATK2", "UATK3", "UPOWER", "SBACK", "SLEFT", "SRIGHT", "SFWD", "BLOCK", "RIDLE", "DRAW", "SHEATHE", "DRAW_S", "SHEATHE_S", "GREET", "CHAT"]
LOOP = {"IDLE", "WALK", "RUN", "SPRINT", "TALK", "FALL", "UIDLE", "SBACK", "SLEFT", "SRIGHT", "SFWD", "BLOCK", "RIDLE", "CHAT"}
F_FLAT, F_TWO, F_EMIS, F_SKIN, F_HAIR, F_METAL = 1, 2, 4, 8, 16, 32
LUM_SKIN = 150.0
NEUTRAL = (150, 150, 150)      # cabelo neutro: a cor e aplicada no jogo


# ---------------- utilitarios de geometria ----------------

def J(ch, name):
    return ch.bone_world(name)[:3, 3].copy()


def world_part(ch, bone, vt, color, tag="gear"):
    v, t = vt
    inv = np.linalg.inv(ch.bone_world(bone))
    loc = (np.c_[v, np.ones(len(v))] @ inv.T)[:, :3]
    ch.add_part(bone, loc, t, color, tag)


def two_sided(vt):
    v, t = vt
    return v, list(t) + [[a, c, b] for a, b, c in t]


def quad(p0, p1, p2, p3):
    return np.array([p0, p1, p2, p3], float), [[0, 1, 2], [0, 2, 3]]


def boxc(c, h):
    c = np.asarray(c, float); h = np.asarray(h, float)
    return box(*(c - h), *(c + h))


def body_pts(ch):
    pos, tris, cols, wb, ww, tags = ch.arrays()
    used = np.unique(tris[tags == "body"])
    return pos[used]


def surface_z(pts, y, front=True, xmax=0.07, dy=0.03):
    sel = pts[(np.abs(pts[:, 0]) < xmax) & (np.abs(pts[:, 1] - y) < dy)]
    if len(sel) == 0:
        return 0.0
    return sel[:, 2].max() if front else sel[:, 2].min()


def eye_centers(ch):
    g = ch.g
    for mesh in g.j["meshes"]:
        for p in mesh["primitives"]:
            if g.j["materials"][p["material"]]["name"] == "MI_Eyes":
                V = g.acc(p["attributes"]["POSITION"])
                l, r = V[V[:, 0] > 0], V[V[:, 0] <= 0]
                return [r.mean(0), l.mean(0)], (V[:, 1].max() - V[:, 1].min())
    return [np.array([-0.032, 1.7, 0.07]), np.array([0.032, 1.7, 0.07])], 0.03


def eyeballs(ch):
    """centro e raio de cada globo ocular original (MI_Eyes)"""
    g = ch.g
    for mesh in g.j["meshes"]:
        for p in mesh["primitives"]:
            if g.j["materials"][p["material"]]["name"] == "MI_Eyes":
                V = g.acc(p["attributes"]["POSITION"])
                out = []
                for side in (V[V[:, 0] <= 0], V[V[:, 0] > 0]):
                    lo, hi = side.min(0), side.max(0)
                    out.append(((lo + hi) / 2, float((hi - lo).mean() / 2)))
                return out
    return None


def cap(c, r, rings, seg, rot=0.0):
    """calota de esfera virada para +z: aneis nos angulos 'rings' (radianos a partir da frente)"""
    out = []
    for i in range(len(rings) - 1):
        a0, a1 = rings[i], rings[i + 1]
        vs, ts = [], []
        for k in range(seg):
            for a in (a0, a1):
                ph = rot + 2 * np.pi * k / seg
                vs.append(c + r * np.array([np.sin(a) * np.cos(ph), np.sin(a) * np.sin(ph), np.cos(a)]))
        for k in range(seg):
            k2 = (k + 1) % seg
            i00, i01, i10, i11 = 2 * k, 2 * k + 1, 2 * k2, 2 * k2 + 1
            if a0 > 1e-6:
                ts.append([i00, i01, i10])          # virado para fora
            ts.append([i01, i11, i10])
        out.append((np.array(vs), ts))
    return out


JAW_BONE = "ball_leaf_l"   # vira a mandibula (o jogo gira ele junto da cabeca). E a ponta do pe esquerdo: nas
                           # animacoes ela anda colada no ball_l, entao os pesos dela passam para o ball_l


def jaw_info(ch):
    """emenda dos labios, superficie do rosto, largura da boca e eixo da mandibula (pose de bind)"""
    if getattr(ch, "_jaw", None) is not None:
        return ch._jaw
    eb = eyeballs(ch)
    if eb is None:
        return None
    (c0, r), _ = eb
    g = ch.g
    V = None
    for mesh in g.j["meshes"]:
        for p in mesh["primitives"]:
            if g.j["materials"][p["material"]]["name"].startswith("MI_Superhero"):
                V = g.acc(p["attributes"]["POSITION"])
    if V is None:
        return None
    ey, fem = c0[1], c0[1] < 1.68
    F = V[V[:, 2] > c0[2] + 0.010]                      # frente do rosto (sem o interior da boca)
    mid = F[(np.abs(F[:, 0]) < 0.004) & (F[:, 1] > ey - 0.085) & (F[:, 1] < ey - 0.062)]
    if len(mid) == 0:
        return None
    sy = float(mid[np.argmin(mid[:, 2]), 1])            # emenda dos labios: o ponto mais fundo do perfil
    from scipy.spatial import cKDTree
    tree = cKDTree(F[:, :2])

    def surf(x, y, back=0.0):
        d, i = tree.query([x, y], k=5)
        w = 1.0 / (d + 1e-4)
        return np.array([x, y, (F[i, 2] * w).sum() / w.sum() - back])

    hw = 0.019 if fem else 0.021
    pivot = np.array([0.0, sy + 0.035, c0[2] - 0.075])   # articulacao da mandibula, na frente da orelha
    ch._jaw = dict(sy=sy, surf=surf, hw=hw, pivot=pivot, cz=c0[2])
    return ch._jaw


def jaw_weights(ch, pos, wb, ww, skip=None):
    """parte de baixo do rosto (labio de baixo, queixo, barba) passa a seguir a mandibula"""
    ji = jaw_info(ch)
    if ji is None:
        return wb, ww
    jb = ch.jidx[JAW_BONE]
    toe = wb == jb                                       # ponta do pe -> ball_l (mesma matriz nas animacoes),
    if skip is not None:                                 # menos o interior da boca, que ja usa a mandibula
        toe &= ~skip[:, None]
    wb = np.where(toe, ch.jidx["ball_l"], wb)
    sy, pv = ji["sy"], ji["pivot"]

    def ss(e0, e1, x):
        t = np.clip((x - e0) / (e1 - e0), 0, 1)
        return t * t * (3 - 2 * t)
    w = ss(sy + 0.0015, sy - 0.0025, pos[:, 1])                     # abaixo da emenda dos labios
    w = w * ss(pv[2] + 0.015, pv[2] + 0.06, pos[:, 2])              # da frente da orelha para a frente
    w = w * (1.0 - ss(sy - 0.05, sy - 0.078, pos[:, 1]))            # sob o queixo, volta para o pescoco
    H = ch.jidx["Head"]
    hd = np.where(wb[:, 0] == H, ww[:, 0], 0) + np.where(wb[:, 1] == H, ww[:, 1], 0)
    # o outro osso (normalmente o pescoco) e o peso dele
    ob = np.where(wb[:, 0] == H, wb[:, 1], wb[:, 0])
    ow = 1.0 - hd
    ok = (hd > 0.5) & (w > 0.01)
    if skip is not None:
        ok &= ~skip
    wb = wb.copy(); ww = ww.copy()
    for i in np.where(ok)[0]:
        # cabeca*(1-w), mandibula*w e o outro osso: ficam os dois maiores (so 2 ossos por vertice)
        cand = [(hd[i] * (1 - w[i]), H), (hd[i] * w[i], jb)]
        if ow[i] > 1e-3 and ob[i] != H:
            cand.append((ow[i], ob[i]))
        cand.sort(reverse=True)
        (a0, b0), (a1, b1) = cand[0], cand[1]
        wb[i] = (b0, b1)
        ww[i] = (a0 / (a0 + a1), a1 / (a0 + a1))
    return wb, ww


def mouth(ch):
    """interior da boca (parte "mouth"): fica atras dos labios e so aparece quando a mandibula abre;
    fundo escuro, dentes de cima (cabeca) e de baixo (mandibula)"""
    ji = jaw_info(ch)
    if ji is None:
        return
    sy, surf, hw = ji["sy"], ji["surf"], ji["hw"]
    us = np.linspace(-1, 1, 8)

    def band(y0f, y1f, back, wide, bone, color):
        vs, ts = [], []
        for u in us:
            k = max(0.0, 1.0 - (u * u))
            for yf in (y0f, y1f):
                vs.append(surf(u * hw * wide, sy + yf(k), back))
        n = len(us)
        for i in range(n - 1):
            a, b, c, d = 2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1
            ts += [[a, b, c], [a, c, d], [a, c, b], [a, d, c]]     # dos dois lados
        world_part(ch, bone, (np.array(vs), ts), color, "mouth")
    # fundo escuro (fica na cabeca, cobre o vao ate a boca bem aberta)
    band(lambda k: 0.003 * k, lambda k: -0.018 * k ** 0.6, 0.008, 0.92, "Head", (40, 14, 16))
    # lingua, no fundo, vai com a mandibula
    band(lambda k: -0.008 * k, lambda k: -0.016 * k ** 0.6, 0.0065, 0.7, JAW_BONE, (112, 50, 52))
    # dentes de cima e de baixo
    band(lambda k: 0.0008, lambda k: -0.0026 * k ** 0.5, 0.0040, 0.62, "Head", (204, 196, 178))
    band(lambda k: -0.0008, lambda k: -0.0032 * k ** 0.5, 0.0045, 0.55, JAW_BONE, (188, 180, 162))


def eyes(ch, color, tag="eye", grow=1.0, lids=None):
    if tag == "eye" and eyeballs(ch) is not None:
        # globo ocular por aneis (cor por triangulo): pupila, iris clara por dentro e escura na borda,
        # anel do limbo, branco (mais escuro em cima: sombra da palpebra) e um brilho no canto
        iris = np.array(color, float)
        for c, r in eyeballs(ch):
            c = c + [0, 0, -r * 0.04]
            ring_cols = [(10, 8, 8), tuple(np.clip(iris * 1.45, 0, 255)), tuple(iris), tuple(iris * 0.62), (36, 28, 22)]
            angs = [0.0, 0.11, 0.2, 0.28, 0.34, 0.38]
            for (v, t), cc in zip(cap(c, r, angs, 12), ring_cols):
                world_part(ch, "Head", (v, t), cc, tag)
            for k, (v, t) in enumerate(cap(c, r, [0.38, 0.7, 1.05, 1.45], 12)):
                top = v[:, 1] > c[1] + r * 0.25
                # branco: a metade de cima um pouco mais escura
                tt = np.array(t)
                up = top[tt].mean(1) > 0.5
                if (~up).any():
                    world_part(ch, "Head", (v, tt[~up].tolist()), (214, 206, 196), tag)
                if up.any():
                    world_part(ch, "Head", (v, tt[up].tolist()), (172, 164, 154), tag)
            # brilho (reflexo da luz) no alto, a esquerda da iris
            hc = c + r * np.array([-0.12, 0.12, 0.99]) * 1.01
            hv = np.array([hc + [-r * 0.06, -r * 0.06, 0], hc + [r * 0.06, -r * 0.06, 0],
                           hc + [r * 0.06, r * 0.06, 0], hc + [-r * 0.06, r * 0.06, 0]])
            world_part(ch, "Head", (hv, [[0, 1, 2], [0, 2, 3]]), (250, 248, 240), "glow")
            if lids is not None:
                # palpebra fechada: calota um pouco maior, no tom de pele
                for v, t in cap(c, r * 1.07, [0.0, 0.5, 1.0, 1.35], 8):
                    world_part(ch, "Head", (v, t), lids, "lids")
                # cilios: na borda da palpebra de cima (olho aberto, parte "lashes") e, com o olho fechado,
                # na emenda das palpebras apontando para baixo (vao junto com a palpebra, parte "lids")
                fem = c[1] < 1.68
                L = r * (0.5 if fem else 0.4)
                for open_ in (True, False):
                    rr = r * (1.03 if open_ else 1.085)
                    hs = np.linspace(-0.8, 0.8, 9) * (1 if c[0] < 0 else -1)
                    roots, tips = [], []
                    for h in hs:
                        va = 0.24 * np.cos(h * 1.3) if open_ else -0.2 * np.cos(h)
                        n = np.array([np.sin(h) * np.cos(va), np.sin(va), np.cos(h) * np.cos(va)])
                        k = 1.0 - 0.45 * abs(h) / 0.8                     # mais curtos nos cantos
                        # para fora do lado de fora do olho (canto externo mais longo)
                        outer = 1.0 + 0.25 * (h * (1 if c[0] < 0 else -1) < 0)
                        dirv = n * 0.55 + (np.array([0, 0.62, 0.15]) if open_ else np.array([0, -0.35, 0.35]))
                        dirv /= np.linalg.norm(dirv)
                        root = c + n * rr
                        roots.append(root)
                        Lk = L * (1.0 if open_ else 0.55)
                        tips.append(root + dirv * Lk * k * outer + n * Lk * 0.25 * k)
                    vs = np.array(roots + tips)
                    m = len(roots)
                    ts = []
                    for i in range(m - 1):
                        ts += [[i, i + 1, m + i + 1], [i, m + i + 1, m + i]]
                        ts += [[i, m + i + 1, i + 1], [i, m + i, m + i + 1]]   # dos dois lados
                    world_part(ch, "Head", (vs, ts), (34, 24, 20), "lashes" if open_ else "lids_lash")
        return
    _eyes_box(ch, color, tag, grow, lids)


def _eyes_box(ch, color, tag="eye", grow=1.0, lids=None):
    """olho: branco, iris na cor do personagem e pupila; lids = cor da pele -> palpebras (parte "lids", piscar)"""
    cs, h = eye_centers(ch)
    for c in cs:
        s = h * 0.42 * grow
        if tag != "eye":      # olhos que brilham (draugr): bloco so da cor
            world_part(ch, "Head", boxc(c + [0, 0, 0.004], (s, s * 0.6, s * 0.5)), color, tag)
            continue
        zf = 0.003 + s * 0.15                      # frente do branco do olho (fino, sem saltar do rosto)
        world_part(ch, "Head", boxc(c + [0, 0, 0.003], (s * 0.74, s * 0.4, s * 0.3)), (184, 176, 166), tag)
        world_part(ch, "Head", boxc(c + [0, -s * 0.01, zf + 0.0005], (s * 0.4, s * 0.4, 0.001)), color, tag)
        world_part(ch, "Head", boxc(c + [0, -s * 0.01, zf + 0.0011], (s * 0.18, s * 0.2, 0.001)), (14, 12, 12), tag)
        if lids is not None:
            world_part(ch, "Head", boxc(c + [0, s * 0.02, zf + 0.0004], (s * 0.86, s * 0.5, s * 0.4)), lids, "lids")


def add_brows(ch, tint):
    g = ch.g
    for mesh in g.j["meshes"]:
        for p in mesh["primitives"]:
            name = g.j["materials"][p["material"]]["name"]
            if name.startswith("MI_Hair"):
                ch._add_skinned(p, None, "brow", tint)


# ---------------- pintura das roupas ----------------

def dominant_joint(ch, tris, wb):
    a, b, c = wb[tris[:, 0], 0], wb[tris[:, 1], 0], wb[tris[:, 2], 0]
    out = a.copy()
    out[b == c] = b[b == c]
    return np.array([ch.jname[j] for j in out])


def paint(ch, pos, tris, cols, wb, tags, scheme, top=False):
    """Retorna cores e mascara de pele (para o tom de pele escolhido no jogo)."""
    names = dominant_joint(ch, tris, wb)
    cen = pos[tris].mean(1)
    out = cols.copy()
    skin = np.zeros(len(tris), bool)
    reg = np.zeros(len(tris), int)
    mod = np.clip(cols.mean(1) / LUM_SKIN, 0.65, 1.25)[:, None]
    knee_y = J(ch, "calf_l")[1]
    waist_y = J(ch, "spine_01")[1]
    hip_y = J(ch, "thigh_l")[1]
    chest_y = J(ch, "spine_03")[1]
    for i in range(len(tris)):
        if tags[i] != "body":
            continue
        n, y = names[i], cen[i, 1]
        if n.startswith(("foot", "ball")):
            region = "boots"
        elif n.startswith("calf"):
            region = "boots" if y < knee_y - 0.12 else ("cuff" if y < knee_y - 0.05 else "pants")
        elif n.startswith("thigh") or n in ("pelvis", "root"):
            region = "belt" if abs(y - (waist_y - 0.02)) < 0.035 else "pants"
        elif n.startswith("spine"):
            region = "belt" if abs(y - (waist_y - 0.02)) < 0.035 else ("pants" if y < waist_y - 0.055 else "torso")
        elif n.startswith("clavicle"):
            region = "torso"
        elif n.startswith("upperarm"):
            region = "sleeve"
        elif n.startswith("lowerarm"):
            region = "forearm"
        elif n.startswith(("hand", "thumb", "index", "middle", "ring", "pinky")):
            region = "hand"
        elif n.startswith("neck"):
            region = "neck"
        else:
            region = "head"
        c = scheme.get(region)
        if c is None:
            skin[i] = True
            continue
        out[i] = c(cols[i]) if callable(c) else np.array(c, float) * mod[i]
        if region in REGIONS:
            reg[i] = REGIONS.index(region) + 1
            # roupa de baixo (aparece sem armadura): bermuda no masculino; calcinha e sutia no feminino
            if top:
                if bikini(cen[i], n, chest_y):
                    reg[i] |= UNDER
            elif region in ("pants", "belt") and hip_y - 0.16 < y < waist_y + 0.01:
                reg[i] |= UNDER
    return np.clip(out, 0, 255), skin, reg, mod[:, 0]


# regioes de roupa que a armadura escolhida no jogo recolore (1..7)
REGIONS = ["boots", "cuff", "pants", "belt", "torso", "sleeve", "forearm"]


def panty_field(ch, pos, tris, orig, wb, ww, tags):
    """Calcinha: a frente segue a calcinha pintada na textura original do corpo (desenho do artista);
    atras cobre o bumbum inteiro, ate a dobra da perna (onde o peso do osso passa do quadril para a coxa)."""
    from scipy.spatial import cKDTree
    body_t = tags == "body"
    sat = orig[:, 0] - orig[:, 2]
    gt = ((sat < 42) & body_t).astype(float)
    gv = np.zeros(len(pos)); cnt = np.zeros(len(pos))
    for k in range(3):
        np.add.at(gv, tris[:, k], gt); np.add.at(cnt, tris[:, k], 1)
    gv /= np.maximum(cnt, 1)
    pel = {ch.jidx[n] for n in ("pelvis", "root", "spine_01")}
    pw = np.array([(wb[i, 0] in pel) * ww[i, 0] + (wb[i, 1] in pel) * ww[i, 1] for i in range(len(pos))])
    used = np.unique(tris[body_t])
    tree = cKDTree(pos[used])
    gvu, pwu = gv[used], pw[used]

    def f(P):
        d, nn = tree.query(P, k=8)
        wgt = 1.0 / np.maximum(d, 1e-4)
        g = (gvu[nn] * wgt).sum(1) / wgt.sum(1)
        q = (pwu[nn] * wgt).sum(1) / wgt.sum(1)
        x, y, z = P[:, 0], P[:, 1], P[:, 2]
        front = g - 0.5
        back = np.minimum(q - 0.5, (0.03 - z) * 8.0)
        return np.minimum(np.minimum(np.maximum(front, back), (1.025 - y) * 8.0), (y - 0.7) * 8.0)
    return f


def make_J0(ch, p, b, w, t=None):
    """Medidas do corpo + campo do "peso do quadril" (1 no quadril, 0 na coxa) para o recorte."""
    from scipy.spatial import cKDTree
    pel = {ch.jidx[n] for n in ("pelvis", "root", "spine_01", "spine_02")}
    b = np.asarray(b); w = np.asarray(w, float)
    pwv = np.array([(b[i, 0] in pel) * w[i, 0] + (b[i, 1] in pel) * w[i, 1] for i in range(len(p))])
    tree = cKDTree(np.asarray(p))

    def pw(P):
        d, nn = tree.query(P, k=6)
        wt = 1.0 / np.maximum(d, 1e-4) ** 2
        return (pwv[nn] * wt).sum(1) / wt.sum(1)
    out = dict(hip=J(ch, "thigh_l")[1], waist=J(ch, "spine_01")[1], chest=J(ch, "spine_03")[1], pw=pw)
    if t is not None:
        nv = vertex_normals(np.asarray(p), np.asarray(t))

        def nrm_at(P):
            d, nn = tree.query(P, k=4)
            wt = 1.0 / np.maximum(d, 1e-4) ** 2
            n = (nv[nn] * wt[:, :, None]).sum(1) / wt.sum(1)[:, None]
            return n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-9)
        out["down"] = lambda P: (lambda n: -n[:, 1] - 0.9 * np.abs(n[:, 0]))(nrm_at(P))
        out["side"] = lambda P: np.abs(nrm_at(P)[:, 0])
    return out


def _pw(xs, ys, x):
    return np.interp(x, xs, ys)


def _sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


FEMALE_BOTTOM = os.environ.get("FEMALE_BOTTOM", "shorts")    # "shorts" (bermuda) ou "brief" (calcinha)
BRA_STRAPS = os.environ.get("BRA_STRAPS", "0") == "1"           # alcas do sutia


def bra_brief_field(P, J0, parts=False):
    """Sutia (bojos com decote em V, faixa por baixo do busto e alcas finas sobre os ombros)
    e calcinha de biquini (cos baixo e reto, cava subindo para o lado, costas cobrindo o bumbum).
    Medidas do corpo feminino em pose de bind; > 0 = dentro."""
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    ax = np.abs(x)
    if FEMALE_BOTTOM == "shorts":       # bermuda igual a masculina
        brief = np.minimum(y - (J0["hip"] - 0.16), (J0["waist"] + 0.01) - y)
        return _bra_parts(P, J0, parts, brief, x, y, z, ax)
    # ---- calcinha ----
    leg_f = _pw([0.0, 0.025, 0.05, 0.08, 0.11, 0.17, 0.3], [0.876, 0.888, 0.897, 0.905, 0.914, 0.955, 0.955], ax)
    leg_b = _pw([0.0, 0.03, 0.07, 0.12, 0.17, 0.3], [0.835, 0.845, 0.868, 0.897, 0.955, 0.955], ax)
    k = _sstep(-0.03, 0.03, z)
    leg = leg_b + (leg_f - leg_b) * k
    top = 0.995 + 0.0 * k
    brief = np.minimum(top - y, y - leg)
    # fundilho: a pele entre as pernas que fica virada para baixo (a parte de dentro das coxas fica de
    # fora, porque e virada para o lado); liga a frente as costas sem pontas descendo pelas coxas
    if "down" in J0:
        gus = np.minimum(np.minimum((J0["down"](P) - 0.25) * 0.04, 0.026 - ax), np.minimum(y - 0.795, 0.9 - y))
        brief = np.maximum(brief, np.minimum(gus, top - y))
    return _bra_parts(P, J0, parts, brief, x, y, z, ax)


def _bra_parts(P, J0, parts, brief, x, y, z, ax):
    # ---- sutia ----
    lo = J0["chest"] - 0.076                     # base da faixa (embaixo do busto)
    if BRA_STRAPS:
        front_top = _pw([0.0, 0.02, 0.045, 0.065, 0.085, 0.12, 0.16, 0.3],
                        [1.272, 1.285, 1.33, 1.36, 1.378, 1.36, 1.30, 1.30], ax)
    else:   # tomara que caia: borda de cima arredondada, sem os bicos onde as alcas prendiam
        front_top = _pw([0.0, 0.02, 0.045, 0.07, 0.095, 0.12, 0.145, 0.17, 0.3],
                        [1.274, 1.292, 1.33, 1.352, 1.358, 1.35, 1.325, 1.295, 1.29], ax)
    back_top = lo + 0.042
    kf = _sstep(-0.02, 0.06, z)
    btop = back_top + (front_top - back_top) * kf
    bra = np.minimum(y - lo, btop - y)
    # ---- alcas: faixa fina em x = +-0.085 que passa por cima do ombro ----
    strap = np.minimum(0.0068 - np.abs(ax - 0.087), np.minimum(y - (lo + 0.02), 1.52 - y))
    if not BRA_STRAPS:
        strap = np.full(len(y), -1.0)
    if parts:
        return brief, bra, strap
    return np.maximum.reduce([brief, bra, strap])


def under_cuts(female, J0):
    """Campos usados em passadas de corte (cada borda vira linha exata, mesmo em triangulos grandes)."""
    if not female:
        return [lambda P: under_field(P, False, J0)]
    cuts = [lambda P: bra_brief_field(P, J0, True)[0], lambda P: bra_brief_field(P, J0, True)[1]]
    # bordas das alcas: planos x = +-(0.087 +- 0.0068), so na altura do peito e ombros
    for sx in ((1.0, -1.0) if BRA_STRAPS else ()):
        for e in (-0.0068, 0.0068):
            def plane(P, sx=sx, e=e):
                v = sx * P[:, 0] - (0.087 + e)
                band = (P[:, 1] > J0["chest"] - 0.06) & (P[:, 1] < 1.56)
                return np.where(band, v, -1.0)
            cuts.append(plane)
    return cuts


def under_field(P, female, J0, panty=None):
    """Funcao com sinal (>0 dentro da roupa de baixo) nos pontos P (pose de bind).
    O recorte da malha segue o zero dela, para as bordas ficarem lisas."""
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if not female:
        lo, hi = J0["hip"] - 0.16, J0["waist"] + 0.01
        return np.minimum(y - lo, hi - y)
    return bra_brief_field(P, J0)


def blend_skin(bi, wi, bj, wj, s):
    """Pesos de osso de um ponto entre dois vertices (fracao s de i para j): junta as 4 influencias
    e fica com as 2 maiores. Assim o ponto novo acompanha a pele quando o corpo se mexe."""
    acc = {}
    for bb, ww_, k in ((bi, wi, 1.0 - s), (bj, wj, s)):
        for n in range(2):
            acc[int(bb[n])] = acc.get(int(bb[n]), 0.0) + float(ww_[n]) * k
    top = sorted(acc.items(), key=lambda kv: -kv[1])[:2]
    if len(top) == 1:
        top.append((top[0][0], 0.0))
    tot = top[0][1] + top[1][1]
    w0 = top[0][1] / tot if tot > 0 else 1.0
    return np.array([top[0][0], top[1][0]]), np.array([w0, 1.0 - w0])


def _mix(ra, rb, s):
    out = {}
    for k, v in ra.items():
        out[k] = out.get(k, 0.0) + v * (1.0 - s)
    for k, v in rb.items():
        out[k] = out.get(k, 0.0) + v * s
    return out


def refine_near(p, t, c, b, w, field, eps, rep=None):
    """Subdivide (1 -> 4, sem rachaduras) os triangulos perto do zero de field, para o corte
    acompanhar melhor a curva onde a malha reduzida tem triangulos grandes."""
    p = [np.asarray(v, float) for v in p]
    b = [np.asarray(v) for v in b]
    w = [np.asarray(v, float) for v in w]
    f = field(np.asarray(p))
    flag = [(min(f[v] for v in tri) < eps) and (max(f[v] for v in tri) > -eps) for tri in t]
    split = set()
    for tri, fl in zip(t, flag):
        if fl:
            for k in range(3):
                i, j = tri[k], tri[(k + 1) % 3]
                split.add((min(i, j), max(i, j)))
    mids = {}
    for (i, j) in split:
        p.append((p[i] + p[j]) * 0.5)
        nb_, nw_ = blend_skin(b[i], w[i], b[j], w[j], 0.5)
        b.append(nb_); w.append(nw_)
        if rep is not None:
            rep.append(_mix(rep[i], rep[j], 0.5))
        mids[(i, j)] = len(p) - 1
    m = lambda i, j: mids.get((min(i, j), max(i, j)))
    nt, nc = [], []
    for tri, col in zip(t, c):
        a_, b_, c_ = tri
        ab, bc, ca = m(a_, b_), m(b_, c_), m(c_, a_)
        n = (ab is not None) + (bc is not None) + (ca is not None)
        if n == 0:
            out = [[a_, b_, c_]]
        elif n == 3:
            out = [[a_, ab, ca], [ab, b_, bc], [ca, bc, c_], [ab, bc, ca]]
        elif n == 1:
            if ab is not None: out = [[a_, ab, c_], [ab, b_, c_]]
            elif bc is not None: out = [[a_, b_, bc], [a_, bc, c_]]
            else: out = [[a_, b_, ca], [ca, b_, c_]]
        else:
            if ab is None: out = [[a_, b_, bc], [a_, bc, ca], [ca, bc, c_]]
            elif bc is None: out = [[a_, ab, ca], [ab, b_, c_], [ab, c_, ca]]
            else: out = [[a_, ab, c_], [ab, b_, bc], [ab, bc, c_]]
        for o in out:
            nt.append(o); nc.append(col)
    if rep is not None:
        return np.array(p), np.array(nt), np.array(nc), np.array(b), np.array(w), rep
    return np.array(p), np.array(nt), np.array(nc), np.array(b), np.array(w)


GARMENT_POSES = None


def garment_poses(ch, lib):
    """Poses de teste (varios clipes) para conferir a roupa sobre a pele."""
    specs = [(GUARD, 0.0), (GUARD, 1.2), (BOX_IDLE, 0.5), ("Walk_Loop", 0.3), ("Walk_Loop", 0.9),
             ("Jog_Fwd_Loop", 0.2), ("Jog_Fwd_Loop", 0.6), ("Sprint_Loop", 0.3), (SW_A, 0.15), (SW_A, 0.36),
             (SW_B, 0.24), (SW_C, 0.4), (SW_POWER, 0.3), (SW_POWER, 0.6), (JUMP_UP, 0.2), (JUMP_LAND, 0.2),
             ("Punch_Jab", 0.3), ("Punch_Cross", 0.4), (HAYMAKER, 0.46), ("Death01", 1.5), ("Hit_Chest", 0.2),
             ("Spell_Simple_Shoot", 0.25), ("Idle_Loop", 0.0)]
    return [lib.skin_mats(ch, c_, t_) for c_, t_ in specs]


def _skin(P, B, W, S):
    a = np.einsum("nij,nj->ni", S[B[:, 0]], np.c_[P, np.ones(len(P))])[:, :3]
    b = np.einsum("nij,nj->ni", S[B[:, 1]], np.c_[P, np.ones(len(P))])[:, :3]
    return a * W[:, :1] + b * W[:, 1:2]


def under_garment(ch, body, female, target=None, levels=(0.024, 0.01), lib=None):
    """Roupa de baixo como camada propria, feita sobre a MESMA malha reduzida do corpo: subdivide perto
    do contorno, recorta exatamente no contorno e afasta da pele pela normal. Os vertices novos ganham
    os pesos de osso que melhor os mantem sobre a pele em varias poses, e o afastamento cobre o erro
    que sobra. body = (p, t, b, w) do corpo de perto. Volta (p, t, b, w)."""
    p, t, b, w = body
    J0 = make_J0(ch, p, b, w, t)
    p0, b0, w0 = p, b, w
    rep = [{i: 1.0} for i in range(len(p))]
    c = np.zeros((len(t), 3))
    fields = under_cuts(female, J0)
    for eps in levels:                         # niveis de subdivisao junto da borda
        for f_ in fields[:2]:
            p, t, c, b, w, rep = refine_near(p, t, c, b, w, f_, eps, rep)
    for f_ in fields:
        p, t, c, b, w, rep = cut_mesh(p, t, c, b, w, f_, rep)
    nrm = vertex_normals(p, t)
    inside = under_field(p[t].mean(1), female, J0) > 0
    nm = dominant_joint(ch, t, b)
    ok = np.array([not n.startswith(("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring",
                                     "pinky", "Head", "calf", "foot", "ball", "neck")) for n in nm])
    keep = np.where(inside & ok)[0]
    tt = t[keep]
    used = np.unique(tt)
    remap = -np.ones(len(p), int)
    remap[used] = np.arange(len(used))
    gp, gt, gb, gw, gn = p[used], remap[tt], np.array(b[used]), np.array(w[used], float), nrm[used]
    grep = [rep[i] for i in used]
    # pesos dos vertices novos: o par de ossos e o peso que melhor seguem a pele nas poses de teste
    global GARMENT_POSES
    if GARMENT_POSES is None or GARMENT_POSES[0] is not ch.g:
        GARMENT_POSES = (ch.g, garment_poses(ch, lib or human.AnimLib()))
    poses = GARMENT_POSES[1]
    bodyS = [_skin(p0, np.asarray(b0), np.asarray(w0, float), S) for S in poses]
    err = np.zeros(len(gp))
    for i, rp in enumerate(grep):
        target_pts = np.array([sum(cf * bs[k] for k, cf in rp.items()) for bs in bodyS])    # ponto exato na pele
        if len(rp) == 1:
            k = next(iter(rp))
            err[i] = np.linalg.norm(target_pts - np.array([_skin(gp[i:i + 1], gb[i:i + 1], gw[i:i + 1], S)[0]
                                                            for S in poses]), axis=1).max()
            continue
        cand = sorted({int(x) for k in rp for x in np.asarray(b0)[k]})
        pt = np.append(gp[i], 1.0)
        X = {bn: np.array([(S[bn] @ pt)[:3] for S in poses]) for bn in cand}
        best = None
        for ia in range(len(cand)):
            for ib in range(ia, len(cand)):
                A, Bm = X[cand[ia]], X[cand[ib]]
                d = A - Bm
                den = (d * d).sum()
                wa = 1.0 if den < 1e-12 else float(np.clip(((target_pts - Bm) * d).sum() / den, 0.0, 1.0))
                e = np.linalg.norm(A * wa + Bm * (1 - wa) - target_pts, axis=1).max()
                if best is None or e < best[0]:
                    best = (e, cand[ia], cand[ib], wa)
        err[i], ba, bb_, wa = best
        if wa < 0.5:
            ba, bb_, wa = bb_, ba, 1.0 - wa
        gb[i] = [ba, bb_]; gw[i] = [wa, 1.0 - wa]
    base = np.where(gp[:, 1] > J0["chest"] - 0.12, 0.0042, 0.003) if female else np.full(len(gp), 0.003)
    # ligacao exata com a pele: cada vertice da roupa = combinacao de ate 3 vertices do corpo (+ afastamento)
    anc = sorted({k for rp in grep for k in rp})
    amap = {k: i for i, k in enumerate(anc)}
    att = np.zeros((len(gp), 3), int)
    attw = np.zeros((len(gp), 3))
    for i, rp in enumerate(grep):
        items = sorted(rp.items(), key=lambda kv: -kv[1])[:3]
        tot = sum(v for _, v in items)
        for j, (k, v) in enumerate(items):
            att[i, j] = amap[k]; attw[i, j] = v / tot
        for j in range(len(items), 3):
            att[i, j] = att[i, 0]
    attach = dict(apos=np.asarray(p0)[anc], anrm=vertex_normals(np.asarray(p0), np.asarray(body[1]))[anc],
                  awb=np.asarray(b0)[anc], aww=np.asarray(w0, float)[anc], att=att, attw=attw, off=base)
    off = base + np.minimum(err, 0.02)       # (copia simples, usada so pela VU1)
    gp = gp + gn * off[:, None]
    print("    roupa: %d ancoras; erro da copia simples: medio %.1f mm" % (len(anc), err.mean() * 1000), file=sys.stderr)
    if target and len(gt) > target:      # (so longe) simplifica o miolo; a borda fica como esta
        gp, gt, _, gb, gw = decimate.decimate(gp, gt, np.zeros((len(gt), 3)), gb, gw, target, lock_border=True)
        attach = None
    return gp, gt, gb, gw, attach


def cut_mesh(p, t, c, b, w, field, rep=None):
    """Divide os triangulos que cruzam o zero de field: a borda vira uma linha lisa."""
    p = [np.asarray(v, float) for v in p]
    b = [np.asarray(v) for v in b]
    w = [np.asarray(v, float) for v in w]
    f = list(field(np.asarray(p)))
    edge = {}

    def mid(i, j):
        key = (min(i, j), max(i, j))
        if key in edge:
            return edge[key]
        a, bb = (i, j) if i < j else (j, i)
        s_ = f[a] / (f[a] - f[bb])
        p.append(p[a] + (p[bb] - p[a]) * s_)
        nb_, nw_ = blend_skin(b[a], w[a], b[bb], w[bb], s_)
        b.append(nb_); w.append(nw_); f.append(0.0)
        if rep is not None:
            rep.append(_mix(rep[a], rep[bb], s_))
        edge[key] = len(p) - 1
        return edge[key]

    nt, nc = [], []
    for tri, col in zip(t, c):
        s0 = [f[v] > 0 for v in tri]
        if all(s0) or not any(s0):
            nt.append(list(tri)); nc.append(col); continue
        # vertice isolado (o lado que tem so um)
        odd = [k for k in range(3) if s0[k] != (sum(s0) >= 2)][0]
        a_, b_, c_ = tri[odd], tri[(odd + 1) % 3], tri[(odd + 2) % 3]
        m1, m2 = mid(a_, b_), mid(a_, c_)
        for nt_ in ([a_, m1, m2], [m1, b_, c_], [m1, c_, m2]):
            nt.append(nt_); nc.append(col)
    if rep is not None:
        return np.array(p), np.array(nt), np.array(nc), np.array(b), np.array(w), rep
    return np.array(p), np.array(nt), np.array(nc), np.array(b), np.array(w)


def bikini(c, name, chest_y):
    """Calcinha (triangulo do quadril ao entreperna, frente e costas) e sutia (bojos na frente,
    faixa nas costas). Medidas do corpo feminino em pose de bind."""
    x, y, z = c
    if name.startswith(("upperarm", "lowerarm", "hand", "neck", "Head")):
        return False
    ytop, ybot, wtop, wbot = 1.0, 0.84, 0.19, 0.035
    if ybot <= y <= ytop and abs(x) <= wbot + (wtop - wbot) * (y - ybot) / (ytop - ybot):
        return True
    by = chest_y + 0.01                      # centro dos bojos
    if z > 0.06:
        for sx in (1, -1):
            if ((x - sx * 0.092) / 0.078) ** 2 + ((y - by) / 0.068) ** 2 <= 1.0:
                return True
        return abs(x) < 0.03 and by - 0.055 < y < by
    return by - 0.04 < y < by

UNDER = 16


def cadaver(c):
    return np.array([128, 144, 150]) * np.clip(float(np.mean(c)) / LUM_SKIN, 0.6, 1.25)


# ---------------- equipamentos (relativos aos ossos) ----------------

def prism(poly, y0, y1):
    """Prisma: poligono convexo no plano XZ, de y0 a y1."""
    n = len(poly)
    v = [[x, y0, z] for x, z in poly] + [[x, y1, z] for x, z in poly]
    t = []
    for k in range(1, n - 1):
        t.append([0, k + 1, k]); t.append([n, n + k, n + k + 1])
    for k in range(n):
        j = (k + 1) % n
        t += [[k, j, n + j], [k, n + j, n + k]]
    return np.array(v, float), t


# pecas equipaveis do heroi, na ordem das partes do modelo (depois dos cabelos)
EQUIP_TAGS = ["lashes", "arm_iron", "arm_steel",
              "wpn_iron", "wpn_steel", "wpn_axe", "wpn_mace",
              "shd_wood", "shd_iron", "under", "cover",
              "she_iron", "she_steel", "she_axe", "she_mace", "scab_iron", "scab_steel", "shb_wood", "shb_iron",
              "head", "of_p1", "of_p2", "of_r", "body_iron", "body_steel", "lids", "mouth"]
# moradores: so a cabeca do corpo ("head") e uma roupa inteira do pacote de roupas (Quaternius, CC0)
HEAD_BUDGET = (1000, 340)   # rosto dos moradores e do heroi de roupa
LOD_TAGS = ("under", "cover", "head", "of_p1", "of_p2", "of_r", "arm_iron", "arm_steel", "body_iron", "body_steel")
ARMOR_BUDGET = (4200, 1300)


def shield_back(ch, dx=0.0, dy=-0.08, roll=0.0, pitch=16.0, gap=0.075):
    """Matriz (pose de bind) que leva o escudo do antebraco esquerdo para as costas (osso spine_03).
    dx/dy = deslocamento no meio das costas; roll = giro (graus) em torno do eixo para tras."""
    S3 = J(ch, "spine_03")
    zb = surface_z(body_pts(ch), S3[1] + 0.05, front=False, xmax=0.15)
    back = np.array([dx, S3[1] + dy, zb - gap])
    Rs = np.array([[0.0, 0.0, 1.0], [-1.0, 0.0, 0.0], [0.0, -1.0, 0.0]])   # x->-y, y->-z, z->x
    a_ = np.radians(roll)
    Rs = np.array([[np.cos(a_), -np.sin(a_), 0.0], [np.sin(a_), np.cos(a_), 0.0], [0.0, 0.0, 1.0]]) @ Rs
    p_ = np.radians(pitch)                         # topo encostado nas costas (acompanha a curva do tronco)
    Rs = np.array([[1.0, 0.0, 0.0], [0.0, np.cos(p_), np.sin(p_)], [0.0, -np.sin(p_), np.cos(p_)]]) @ Rs
    cS = J(ch, "lowerarm_l") + np.array([0.097, 0.045, 0.003])
    M = np.eye(4)
    M[:3, :3] = Rs
    M[:3, 3] = back - Rs @ cS
    return M


def sheath_grip(ch):
    """Mao no punho da espada embainhada (pose de bind) e direcao da lamina. Posicao escolhida por busca:
    a bainha nao encosta nas pernas em nenhum clipe (andar, correr, golpes...) e o punho fica onde a mao
    direita chega sem o braco entrar no corpo."""
    sc = J(ch, "upperarm_l")[0] / 0.212
    TL, PV = J(ch, "thigh_l"), J(ch, "pelvis")
    hip = np.array([TL[0] + 0.19 * sc, PV[1] + 0.14, PV[2] + 0.16])
    dz = np.array([0.4, -0.8, -1.05]); dz /= np.linalg.norm(dz)
    return hip - dz * 0.1, dz                    # a guarda fica na cintura (hip)


human.SHEATH = sheath_grip


# ---- armas do Fantasy Props MegaKit (Quaternius, CC0): espada, machado e escudo de madeira ----
KIT_W = "/home/claude/ext/fpk/"


def _srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def kit_weapon(name, budget, recolor=None):
    """malha do kit (com a cor de cada triangulo tirada da textura x cor do vertice) ja reduzida.
    recolor(grupo, lum) -> cor nova; grupo = cor do vertice arredondada (separa lamina, cabo, aro...)"""
    g = gltf.GLTF(KIT_W + name + ".gltf")
    G = g.globals({})
    P, T, C = [], [], []
    off = 0
    for ni, nd in enumerate(g.j["nodes"]):
        if "mesh" not in nd:
            continue
        for p in g.j["meshes"][nd["mesh"]]["primitives"]:
            A = p["attributes"]
            V = g.acc(A["POSITION"])
            UV = g.acc(A["TEXCOORD_0"])
            VC = g.acc(A["COLOR_0"])[:, :3] if "COLOR_0" in A else np.ones((len(V), 3))
            I = g.acc(p["indices"]).reshape(-1, 3)
            mat = g.j["materials"][p["material"]]
            ti = mat["pbrMetallicRoughness"]["baseColorTexture"]["index"]
            img = human.tex(KIT_W + g.j["images"][g.j["textures"][ti]["source"]]["uri"])
            V = (np.c_[V, np.ones(len(V))] @ G[ni].T)[:, :3]
            uvc = (UV[I[:, 0]] + UV[I[:, 1]] + UV[I[:, 2]]) / 3
            col = (human.sample(img, UV[I[:, 0]]) + human.sample(img, UV[I[:, 1]]) + human.sample(img, UV[I[:, 2]]) +
                   2 * human.sample(img, uvc)) / 5
            grp = np.round(VC[I].mean(1), 2)
            if "Vertex" in mat["name"]:
                col = col * _srgb(VC[I].mean(1))
            if recolor is not None:
                lum = col.mean(1) / max(col.mean(), 1.0)
                col = np.array([recolor(mat["name"], tuple(gp), c, l) for gp, c, l in zip(grp, col, lum)], float)
            P.append(V); T.append(I + off); C.append(col)
            off += len(V)
    P, T, C = np.vstack(P), np.vstack(T), np.vstack(C)
    B = np.zeros((len(P), 2), int); W = np.tile([1.0, 0.0], (len(P), 1))
    if budget and budget < len(T):
        P, T, C, B, W = decimate.decimate(P, T, C, B, W, budget)
    return P, T, np.clip(C, 0, 255)


def _metal(target, lo=0.7, hi=1.3):
    return lambda l: np.array(target, float) * float(np.clip(l, lo, hi))


def _sword_colors(blade, guard, grip):
    def f(mat, gp, c, l):
        if gp[0] > 0.6:
            return _metal(blade, 0.8, 1.2)(l)
        if gp[0] > 0.35:
            return _metal(guard)(l)
        return _metal(grip)(l)
    return f


def gear_hero(ch):
    metal, steel, fur, wood = (146, 148, 156), (178, 180, 190), (156, 134, 100), (118, 82, 48)
    gold, leather, dleather = (206, 172, 80), (104, 70, 42), (72, 50, 32)
    pts = body_pts(ch)
    sc = J(ch, "upperarm_l")[0] / 0.212
    S3 = J(ch, "spine_03")
    by = J(ch, "spine_01")[1] - 0.04
    zf = surface_z(pts, by, front=True)

    # ---- armaduras de metal: feitas sobre o corpo (tools/armor.py), dobram junto com ele ----
    ch.armor_parts = {"arm_iron": armor2.build(ch, "iron"), "arm_steel": armor2.build(ch, "steel")}

    # ---- arma embainhada (quadril esquerdo, lamina para baixo e para tras) e escudo nas costas ----
    Hh = J(ch, "hand_r")
    TL, PV = J(ch, "thigh_l"), J(ch, "pelvis")
    P0, dz = sheath_grip(ch)
    dx = np.array([1.0, 0.0, 0.0]); dx -= dz * np.dot(dx, dz); dx /= np.linalg.norm(dx)
    Rw = np.c_[dx, np.cross(dz, dx), dz]

    def she_xf(v):
        return (np.asarray(v, float) - Hh) @ Rw.T + P0

    def wpart(ch_, bone, vt, color, tag):
        world_part(ch_, bone, vt, color, tag)
        v, t = vt
        world_part(ch_, "pelvis", (she_xf(v), t), color, tag.replace("wpn_", "she_"))

    # escudo nas costas: de pe, no meio das costas, por fora da capa (face para tras, ponta para baixo)
    Mb = shield_back(ch)

    def spart(ch_, bone, vt, color, tag):
        world_part(ch_, bone, vt, color, tag)
        v, t = vt
        vb = (np.c_[np.asarray(v, float), np.ones(len(v))] @ Mb.T)[:, :3]
        world_part(ch_, "spine_03", (vb, t), color, tag.replace("shd_", "shb_"))

    # bainhas das espadas (ficam na cintura sempre que a espada estiver equipada)
    for tag, zl, cc, trim in (("scab_iron", 0.96, (66, 44, 28), metal), ("scab_steel", 1.08, (48, 36, 30), gold)):
        # bainha de couro afunilada e achatada, com bocal, uma cinta no meio e ponteira de metal
        xc_, yc_ = Hh[0] - 0.064, Hh[1] - 0.005

        def seg(r0, r1, z0, z1, col, n=10):
            v, t = cyl(r0, r1, z1 - z0, n, axis=2)
            v = v * np.array([0.42, 1.0, 1.0]) + np.array([xc_, yc_, Hh[2] + z0])
            world_part(ch, "pelvis", (she_xf(v), t), col, tag)
        seg(0.034, 0.021, 0.12, zl - 0.06, cc)
        seg(0.039, 0.037, 0.095, 0.17, trim)
        zm = 0.12 + 0.42 * (zl - 0.18)
        seg(0.031, 0.030, zm, zm + 0.022, trim)
        seg(0.024, 0.006, zl - 0.08, zl + 0.03, trim)

    # ---- armas (mao direita; lamina ao longo de +Z) ----
    H = J(ch, "hand_r")
    x0, x1 = H[0] - 0.084, H[0] - 0.044
    xc = H[0] - 0.064
    grip = lambda tag, col=(72, 50, 32), z0=-0.135, z1=0.065: wpart(ch, "hand_r", box(x0, H[1] - 0.03, H[2] + z0, x1, H[1] + 0.02, H[2] + z1), col, tag)
    # espadas: Sword_Bronze do kit, de ferro (escura) e de aco (clara, maior, guarda dourada)
    # (no kit a lamina sobe em +Y e a guarda abre em X; aqui a lamina vai em +Z e a guarda em Y)
    def kit_on_hand(P, sc, zoff):
        return np.c_[np.full(len(P), xc) + P[:, 2] * sc, H[1] - 0.005 + P[:, 0] * sc, H[2] + zoff + P[:, 1] * sc]
    for tag, sc, cols in (("wpn_iron", 1.0, ((196, 200, 210), (92, 90, 96), (62, 44, 30))),
                          ("wpn_steel", 1.12, ((226, 230, 240), (196, 160, 70), (40, 32, 28)))):
        P, T, C = kit_weapon("Sword_Bronze", 360, _sword_colors(*cols))
        wpart(ch, "hand_r", (kit_on_hand(P, sc, -0.02 * sc), T), C, tag)
    # machado: Axe_Bronze do kit (cabo em +Y, lamina para -X no kit -> lamina para +Y aqui)
    P, T, C = kit_weapon("Axe_Bronze", 300, lambda mat, gp, c, l: _metal((176, 178, 186), 0.75, 1.2)(l) if gp[2] < 0.5 else c)
    Pa = np.c_[np.full(len(P), xc) + P[:, 2], H[1] - 0.005 - P[:, 0], H[2] + 0.2 + P[:, 1] * 1.05]
    wpart(ch, "hand_r", (Pa, T[:, ::-1]), C, "wpn_axe")   # troca de eixos espelha: inverte a ordem
    # maca: cabo reforcado e cabeca com flanges
    wpart(ch, "hand_r", box(x0 + 0.004, H[1] - 0.026, H[2] - 0.17, x1 - 0.004, H[1] + 0.016, H[2] + 0.56), (90, 86, 84), "wpn_mace")
    head = H + [-0.064, -0.005, 0.64]
    wpart(ch, "hand_r", xform(cyl(0.055, 0.05, 0.16, 8, axis=2), t=head + [0, 0, -0.08]), (128, 128, 136), "wpn_mace")
    for k in range(6):
        a = k * np.pi / 3
        d = np.array([np.cos(a), np.sin(a), 0.0])
        wpart(ch, "hand_r", boxc(head + d * 0.07, np.abs(d) * 0.03 + [0.012, 0.012, 0.065]), (160, 160, 170), "wpn_mace")
    wpart(ch, "hand_r", boxc(head + [0, 0, 0.1], (0.02, 0.02, 0.025)), (160, 160, 170), "wpn_mace")

    # ---- escudos (antebraco esquerdo) ----
    L = J(ch, "lowerarm_l")
    c = L + np.array([0.097, 0.045, 0.003])
    # escudos: Shield_Wooden do kit (frente em +Z no kit -> frente em +Y aqui); o de ferro tem placas de metal
    def shield_cols(iron):
        def f(mat, gp, col_, l):
            if mat == "MI_Trim_Furniture":
                return _metal((120, 124, 134), 0.75, 1.25)(l) if iron else col_
            if gp[0] < 0.4:            # aro e reforcos
                return _metal((96, 98, 108) if iron else (70, 70, 78))(l)
            if gp[0] < 0.8:            # anel do centro
                return _metal((206, 172, 80))(l)
            return col_
        return f
    for tag, iron in (("shd_wood", False), ("shd_iron", True)):
        P, T, C = kit_weapon("Shield_Wooden", 520, shield_cols(iron))
        Ps = c + np.c_[P[:, 0], P[:, 2] - 0.01, -P[:, 1]]
        spart(ch, "lowerarm_l", (Ps, T), C, tag)


WARRIOR = dict(boots=(70, 50, 36), cuff=(164, 142, 108), pants=(76, 66, 56), belt=(54, 38, 26),
               torso=(112, 80, 52), sleeve=(120, 122, 128), forearm=(90, 64, 42))


def gear_elder(ch):
    S3, P = J(ch, "spine_03"), J(ch, "pelvis")
    world_part(ch, "spine_03", xform(cyl(0.22, 0.14, 0.13, 12), t=S3 + [0, 0.11, -0.037]), (150, 128, 96))
    world_part(ch, "pelvis", box(0.2, P[1] - 0.09, -0.02, 0.27, P[1] + 0.03, 0.08), (96, 70, 44))
    world_part(ch, "pelvis", xform(cyl(0.29, 0.2, 0.56, 12, caps=False), t=(0, P[1] - 0.51, -0.03)), (112, 42, 34))


ROBE = (120, 46, 38)
ELDER = dict(boots=(60, 44, 32), cuff=ROBE, pants=ROBE, belt=(62, 44, 28), torso=ROBE, sleeve=ROBE, forearm=(110, 42, 34))


def gear_draugr(ch):
    iron = (92, 92, 98)
    Hd = J(ch, "Head")
    world_part(ch, "Head", xform(cyl(0.128, 0.122, 0.06, 10), t=Hd + [0, 0.11, -0.003]), iron)
    world_part(ch, "Head", xform(cyl(0.122, 0.05, 0.13, 10), t=Hd + [0, 0.17, -0.003]), iron)
    world_part(ch, "Head", box(-0.012, Hd[1] + 0.03, 0.09, 0.012, Hd[1] + 0.14, 0.115), iron)
    # sem arma: morto-vivo ataca arranhando com as maos


DRAUGR = dict(boots=(50, 44, 38), cuff=(50, 44, 38), pants=(62, 58, 52), belt=(46, 38, 30), torso=(72, 66, 58),
              sleeve=cadaver, forearm=cadaver, hand=cadaver, neck=cadaver, head=cadaver)


# ---------------- definicoes ----------------

MALE = ("Superhero_Male_FullBody.gltf", "T_Superhero_Male_Ligh.png")
FEMALE = ("Superhero_Female_FullBody.gltf", "T_Superhero_Female_Light_BaseColor.png")
# ---- clipes compostos (combo de espada e pulo) ----
SP = lambda y1, y2, y3, x1=0.0, x2=0.0: {"spine_01": (x1, y1, 0), "spine_02": (x2, y2, 0), "spine_03": (0, y3, 0)}

def _merge(*ds):
    out = {}
    for d in ds:
        out.update(d)
    return out

# Sequencia de espada de uma mao no estilo dos RPGs de mundo aberto: corpo ereto na guarda,
# cortes curtos e rapidos com giro do tronco; o braco direito e posto por IK.
#   A = corte da direita para a esquerda, B = corte de volta (esquerda -> direita),
#   C = corte pesado na diagonal, de cima a direita para baixo a esquerda.
# base no estilo do Skyrim: corpo ereto do Idle_Loop com 30% da guarda agachada (joelhos um pouco dobrados)
IDLE0 = ("mix", ("Idle_Loop", 0.0), ("Sword_Idle", 0.0), 0.3)
# giro do corpo: quadril leva uma parte (as pernas giram junto), a coluna o resto
TW = lambda y, x=0.0: {"pelvis": (0, y * 0.30, 0), "spine_01": (x * 0.5, y * 0.30, 0),
                       "spine_02": (x * 0.3, y * 0.25, 0), "spine_03": (x * 0.2, y * 0.15, 0)}
DOWN_OUT = (-0.5, -1.0, -0.1)       # cotovelo para baixo e para fora
DOWN_FWD = (0.0, -1.0, 0.6)         # cotovelo para baixo e a frente (golpe de revés)
K = lambda t, base=IDLE0, **kw: dict(t=t, base=base, **kw)

# guarda com a espada em pe, a frente e a direita do corpo
# guarda do Skyrim: braco direito junto ao corpo, cotovelo dobrado, mao na altura da cintura ao lado
# do quadril e espada em pe inclinada para a frente; braco esquerdo solto ao lado do corpo
G_HAND, G_BLADE, G_L = (63, 0.335, 1.05), (10, 65), (-80, 0.30, 0.97)
G_POLE, G_LPOLE = (0.0, -1.0, -0.5), (0.3, -0.2, -1.0)
def GK(t, base=IDLE0, ease="io"):
    return K(t, base=base, spine=TW(0), hand=G_HAND, blade=G_BLADE, pole=G_POLE, lhand=G_L, lpole=G_LPOLE, ease=ease)

GUARD = human.Swing("guard", [GK(0.0, ("mix", ("Idle_Loop", 0.0), ("Sword_Idle", 0.0), 0.3)),
                              GK(2.5, ("mix", ("Idle_Loop", 2.5), ("Sword_Idle", 0.0), 0.3), "lin")])

# ---- golpes de espada (Strike): curvas suaves, tronco puxando, lamina em chicote, passo a frente ----
REST = dict(twist=0.0, lean=0.0, hip=(0.0, 0.0, 0.0), lstep=(0.0, 0.0, 0.0), rstep=(0.0, 0.0, 0.0),
            hand=G_HAND, blade=G_BLADE, pole=G_POLE, lhand=G_L, lpole=G_LPOLE, reach=0.93)
DOWN_IN = (0.3, -1.0, 0.2)
ELB_FWD = (0.2, -0.5, 1.0)          # cotovelo a frente do peito no reves
STEP = (0.0, 0.0, 0.2)                     # pe esquerdo a frente depois do 1o golpe
A_END = dict(twist=72.0, lean=6.0, hip=(0.0, -0.035, 0.07), lstep=STEP, hand=(-86, 0.60, 1.08), blade=(-122, -28), reach=0.97,
             pole=DOWN_IN, lhand=(-130, 0.42, 1.00))
B_END = dict(twist=-64.0, lean=3.0, hip=(0.0, -0.03, 0.05), lstep=STEP, hand=(102, 0.52, 1.20), blade=(122, -8),
             pole=DOWN_OUT, lhand=(-20, 0.38, 1.02))
C_END = dict(twist=66.0, lean=17.0, hip=(0.0, -0.08, 0.13), lstep=(0.0, 0.0, 0.32), hand=(-74, 0.60, 0.92), reach=0.97,
             blade=(-104, -42), pole=(0.2, -1.0, 0.3), lhand=(-127, 0.42, 0.98))

# golpe 1: ergue junto ao ombro direito, da um passo com o pe esquerdo e varre para a esquerda
SW_A = human.Strike("sw_a", IDLE0, REST, [
    dict(t=0.00),
    dict(t=0.16, twist=-40, lean=-3, hip=(0, -0.01, -0.02), lstep=(0, 0.035, 0.06), hand=(80, 0.30, 1.60),
         blade=(155, 60), lhand=(-20, 0.36, 1.00)),
    dict(t=0.24, twist=-6, lean=4, hip=(0, -0.03, 0.05), lstep=(0, 0.02, 0.16), hand=(36, 0.52, 1.42),
         blade=(72, 25), reach=0.97, lhand=(-45, 0.36, 0.98)),
    dict(t=0.29, twist=20, lean=7, hip=(0, -0.045, 0.08), lstep=STEP, hand=(0, 0.60, 1.34), blade=(5, 2),
         reach=0.98, lhand=(-75, 0.34, 0.98)),
    dict(t=0.36, twist=62, lean=8, hip=(0, -0.04, 0.08), lstep=STEP, hand=(-74, 0.60, 1.16), blade=(-105, -12),
         pole=DOWN_IN, reach=0.97, lhand=(-120, 0.42, 1.00)),
    dict(t=0.46, **A_END),
    dict(t=0.66, twist=30, lean=3, hip=(0, -0.015, 0.03), lstep=(0, 0.04, 0.09), hand=(-10, 0.45, 1.10),
         blade=(-40, 30), pole=G_POLE, lhand=(-60, 0.36, 1.0)),
    dict(t=0.86),
])
# golpe 2: reves, da esquerda para a direita
SW_B = human.Strike("sw_b", IDLE0, REST, [
    dict(t=0.00, **A_END),
    dict(t=0.13, twist=78, lean=2, hip=(0, -0.03, 0.06), lstep=STEP, hand=(-82, 0.50, 1.02), blade=(-162, 22),
         pole=DOWN_FWD, lhand=(-135, 0.40, 1.00)),
    dict(t=0.20, twist=36, lean=5, hip=(0, -0.035, 0.065), lstep=STEP, hand=(-40, 0.60, 1.16), blade=(-82, 10),
         pole=DOWN_FWD, reach=0.97, lhand=(-100, 0.36, 0.98)),
    dict(t=0.25, twist=0, lean=6, hip=(0, -0.04, 0.07), lstep=STEP, hand=(0, 0.60, 1.30), blade=(0, 0),
         pole=DOWN_FWD, reach=0.98, lhand=(-75, 0.34, 0.98)),
    dict(t=0.34, twist=-55, lean=5, hip=(0, -0.035, 0.06), lstep=STEP, hand=(88, 0.56, 1.22), blade=(108, -4),
         pole=DOWN_OUT, reach=0.97, lhand=(-25, 0.38, 1.02)),
    dict(t=0.44, **B_END),
    dict(t=0.62, twist=-25, lean=2, hip=(0, -0.012, 0.02), lstep=(0, 0.04, 0.09), hand=(60, 0.42, 1.12),
         blade=(60, 40), pole=G_POLE),
    dict(t=0.84),
])
# golpe 3: ergue alto, passo largo e corte pesado na diagonal ate embaixo a esquerda
SW_C = human.Strike("sw_c", IDLE0, REST, [
    dict(t=0.00, **B_END),
    dict(t=0.18, twist=-48, lean=-6, hip=(0, 0.0, 0.02), lstep=(0, 0.05, 0.14), hand=(84, 0.34, 1.70),
         blade=(160, 62), pole=(-1.0, -0.3, -0.2), lhand=(-25, 0.38, 1.08)),
    dict(t=0.28, twist=-12, lean=6, hip=(0, -0.04, 0.08), lstep=(0, 0.02, 0.30), hand=(36, 0.48, 1.55),
         blade=(60, 30), reach=0.97, lhand=(-50, 0.36, 1.02)),
    dict(t=0.33, twist=10, lean=14, hip=(0, -0.07, 0.12), lstep=(0, 0.0, 0.32), hand=(0, 0.58, 1.25),
         blade=(0, -12), reach=0.98, lhand=(-75, 0.34, 0.98)),
    dict(t=0.42, twist=62, lean=18, hip=(0, -0.08, 0.13), lstep=(0, 0.0, 0.32), hand=(-70, 0.60, 0.94),
         blade=(-100, -40), pole=(0.2, -1.0, 0.3), reach=0.97, lhand=(-125, 0.42, 0.98)),
    dict(t=0.56, **C_END),
    dict(t=0.78, twist=28, lean=6, hip=(0, -0.03, 0.05), lstep=(0, 0.05, 0.16), hand=(-20, 0.45, 1.05),
         blade=(-30, 35), pole=G_POLE, lhand=(-70, 0.36, 1.0)),
    dict(t=1.02),
])
# golpe forte (segurar): espada atras da cabeca, investida longa e corte de cima para baixo
SW_POWER = human.Strike("sw_power", IDLE0, REST, [
    dict(t=0.00),
    dict(t=0.32, twist=-30, lean=-8, hip=(0, -0.02, -0.04), lstep=(0, 0.05, 0.05), hand=(74, 0.32, 1.72),
         blade=(175, 48), pole=(-1.0, -0.2, -0.3), lhand=(-10, 0.42, 1.18)),
    dict(t=0.44, twist=-6, lean=8, hip=(0, -0.05, 0.10), lstep=(0, 0.03, 0.30), rstep=(0, 0, 0.03),
         hand=(10, 0.45, 1.60), blade=(40, 40), reach=0.97, lhand=(-30, 0.42, 1.08)),
    dict(t=0.50, twist=5, lean=18, hip=(0, -0.10, 0.18), lstep=(0, 0.0, 0.42), rstep=(0, 0, 0.06),
         hand=(0, 0.55, 1.20), blade=(0, 0), reach=0.98, lhand=(-60, 0.40, 0.98)),
    dict(t=0.60, twist=30, lean=28, hip=(0, -0.14, 0.20), lstep=(0, 0.0, 0.42), rstep=(0, 0, 0.06),
         hand=(-30, 0.52, 0.66), blade=(-40, -58), pole=(0.2, -1.0, 0.3), reach=0.97, lhand=(-120, 0.30, 0.85)),
    dict(t=0.90, twist=32, lean=27, hip=(0, -0.14, 0.20), lstep=(0, 0.0, 0.42), rstep=(0, 0, 0.06),
         hand=(-32, 0.50, 0.68), blade=(-42, -56), pole=(0.2, -1.0, 0.3), lhand=(-122, 0.30, 0.86)),
    dict(t=1.15, twist=10, lean=8, hip=(0, -0.05, 0.08), lstep=(0, 0.05, 0.20), rstep=(0, 0, 0.03),
         hand=(10, 0.45, 1.10), blade=(10, 45), pole=G_POLE, lhand=(-50, 0.36, 1.0)),
    dict(t=1.40),
])

# ---- sacar e guardar a espada (bainha no quadril esquerdo) ----
RELAX = dict(hand=(118, 0.30, 0.95), blade=(0, -80), pole=(-0.5, -1.0, -0.3), lhand=(-87, 0.30, 0.94))
GRIP = (-72, 0.29, 1.08)          # mao no punho da espada embainhada (aproximado; o exato vem do quadril, hpel)
SHEATH_DIR = (-160.8, -43.7)      # direcao da lamina na bainha
# pose de pegar o punho: tronco gira e inclina bem para a mao direita alcancar o quadril esquerdo sem o
# braco passar por dentro do corpo (escolhida por busca, medindo o braco contra o corpo)
GK = dict(twist=75, lean=28, hand=GRIP, blade=SHEATH_DIR, pole=(-0.5, -1.0, 0.3), hpel=1.0)
REACH = dict(twist=40, lean=14, hand=(-35, 0.40, 1.08), blade=(-125, -40), pole=(-0.5, -1.0, 0.3))
PULL = dict(twist=22, lean=8, hand=(15, 0.44, 1.32), blade=(-40, 35), pole=(-1.0, -0.6, 0.0))
DRAW = human.Strike("draw", IDLE0, REST, [
    dict(t=0.00, **RELAX),
    dict(t=0.12, lhand=(-87, 0.30, 0.94), **REACH),
    dict(t=0.22, lhand=(-87, 0.30, 0.94), **GK),
    dict(t=0.30, lhand=(-87, 0.30, 0.94), **GK),
    dict(t=0.46, lhand=(-84, 0.30, 0.95), **PULL),
    dict(t=0.66),
    dict(t=0.82),
])
SHEATHE = human.Strike("sheathe", IDLE0, REST, [
    dict(t=0.00),
    dict(t=0.20, twist=10, lean=2, hand=(0, 0.42, 1.30), blade=(-120, 10), pole=(-1.0, -0.6, 0.0)),
    dict(t=0.36, **REACH),
    dict(t=0.50, **GK),
    dict(t=0.62, **GK),
    dict(t=0.86, **RELAX),
])

# com escudo: a mao esquerda busca o escudo nas costas e traz para o braco (alvos no espaco do tronco)
BACK_L = (-155, 0.28, 1.10)       # mao esquerda atras das costas, no escudo (busca: escudo quase nao pula)
BACK_LP = (-0.3, 1.0, 0.0)         # cotovelo para cima
UP_L = (-70, 0.34, 1.32)
FACE_BACK = dict(lface=(0.3, 0.3, -1.0), lfw=1.0)     # escudo deitado nas costas (face para tras)
LBACK = dict(lhand=BACK_L, lpole=BACK_LP, lhsp=1.0, **FACE_BACK)
DRAW_S = human.Strike("draw_s", IDLE0, REST, [
    dict(t=0.00, **RELAX),
    dict(t=0.10, **REACH),
    dict(t=0.20, **GK, **LBACK),
    dict(t=0.34, **GK, **LBACK),
    dict(t=0.50, lhand=UP_L, lpole=(1.0, -0.2, 0.0), lface=(1.0, 0.0, 0.4), lfw=0.8, **PULL),
    dict(t=0.68),
    dict(t=0.84),
])
SHEATHE_S = human.Strike("sheathe_s", IDLE0, REST, [
    dict(t=0.00),
    dict(t=0.20, twist=10, lean=2, hand=(0, 0.42, 1.30), blade=(-120, 10), pole=(-1.0, -0.6, 0.0), lhand=UP_L,
         lpole=(1.0, -0.2, 0.0), lface=(1.0, 0.0, 0.4), lfw=0.8),
    dict(t=0.36, **dict(GK, hpel=0.0), **LBACK),
    dict(t=0.52, **GK, **LBACK),
    dict(t=0.64, **GK, lhand=(-95, 0.28, 1.05)),
    dict(t=0.88, **RELAX),
])
SHIELD_SWAP = (DRAW_S, 0.28)      # quadro em que o escudo passa das costas para o braco (o mesmo ao guardar)

# ---- desarmado: guarda de boxe e socos ----
PCG = ("Punch_Cross", 0.0)                       # guarda de boxe (punhos levantados)
BOX_IDLE = human.Keys("box_idle", [
    (0.0, PCG, {}),
    (1.0, PCG, {"spine_01": (3, 2, 0), "pelvis": (0, 2, 0)}, "io"),
    (2.0, PCG, {}, "io"),
])
# gancho de direita: cotovelo aberto na horizontal, o soco cruza na frente do rosto
HOOK = human.Swing("hook", [
    dict(t=0.00, base=PCG),
    dict(t=0.14, base=PCG, spine=TW(-22), hand=(62, 0.30, 1.38), blade=(-170, 25), pole=(-1.0, 0.1, -0.3), ease="io"),
    dict(t=0.28, base=PCG, spine=TW(22, 4), hand=(-2, 0.52, 1.40), blade=(-115, 15), pole=(-1.0, 0.25, 0.1), reach=0.9, ease="in"),
    dict(t=0.38, base=PCG, spine=TW(34, 6), hand=(-34, 0.48, 1.38), blade=(-100, 15), pole=(-0.8, 0.3, 0.5), reach=0.88, ease="out"),
    dict(t=0.75, base=PCG, ease="io"),
])
# soco forte: carrega o corpo para tras e solta um direto com o peso todo
HAYMAKER = human.Keys("haymaker", [
    (0.00, PCG, {}),
    (0.30, ("Punch_Cross", 0.12), TW(-42, -6), "io"),
    (0.46, ("Punch_Cross", 0.40), TW(30, 12), "in"),
    (0.64, ("Punch_Cross", 0.45), TW(34, 14), "out"),
    (1.10, ("Punch_Cross", 1.0), {}, "io"),
])

# andar com o alvo fixado (camada das pernas): para tras = caminhada ao contrario; de lado = passo lateral
WALK_BACK = human.StrideWalk("walk_back", k=1.25, rev=True)      # ~1,25 m/s
WALK_FWD = human.StrideWalk("walk_fwd", k=1.4)                   # ~1,4 m/s
SIDE_L = human.SideStep("side_l", +1)                            # ~2 m/s
SIDE_R = human.SideStep("side_r", -1)
STRAFE = dict(SBACK=WALK_BACK, SLEFT=SIDE_L, SRIGHT=SIDE_R, SFWD=WALK_FWD)

# defesa com escudo (L1): escudo erguido na frente do peito, espada recolhida ao lado pronta
BLOCK = human.ShieldBlock("block", IDLE0, REST, dict(
    twist=-18.0, lean=6.0, hip=(0.0, -0.04, 0.0), hand=(62, 0.30, 1.12), blade=(15, 40), pole=G_POLE,
    lhand=(12, 0.40, 1.22), lpole=(1.0, -0.4, 0.1)))

JUMP_UP = human.Seg("Jump_Start", 0.19, 0.60, flat_root=True)
JUMP_AIR = human.Seg("Jump_Loop", 0.0, 1.0, flat_root=True)
JUMP_LAND = human.Seg("Jump_Land", 0.0, 0.80)

# cumprimento: acena com a mao direita (braco aberto, antebraco em pe balancando)
def _wave(a):
    return {"upperarm_r": (0, 22, -92), "lowerarm_r": (0, 0, -78 + a), "hand_r": (0, 0, a * 0.4),
            "spine_03": (0, 0, -3), "Head": (0, -6, 3)}
_WB = ("Idle_Loop", 0.3)
WAVE = human.Keys("wave", [(0.0, _WB, {}), (0.45, _WB, _wave(0), "io"), (0.75, _WB, _wave(-28), "io"),
                           (1.05, _WB, _wave(22), "io"), (1.35, _WB, _wave(-28), "io"), (1.65, _WB, _wave(18), "io"),
                           (2.3, _WB, {}, "io")])
TALK_CLIPS = dict(GREET=WAVE, CHAT="Idle_Talking_Loop")

HERO_CLIPS = dict(IDLE=GUARD, WALK="Walk_Loop", RUN="Jog_Fwd_Loop", ATTACK=SW_A, DEATH="Death01",
                  HIT="Hit_Chest", CAST="Spell_Simple_Shoot", SPRINT="Sprint_Loop", TALK="Sword_Idle",
                  ATTACK2=SW_B, ATTACK3=SW_C, JUMP=JUMP_UP, FALL=JUMP_AIR, LAND=JUMP_LAND,
                  POWER=SW_POWER, UIDLE=BOX_IDLE, UATK1="Punch_Jab", UATK2="Punch_Cross", UATK3=HOOK,
                  UPOWER=HAYMAKER, BLOCK=BLOCK, RIDLE="Idle_Loop", DRAW=DRAW,
                  SHEATHE=SHEATHE, DRAW_S=DRAW_S, SHEATHE_S=SHEATHE_S, **STRAFE, **TALK_CLIPS)

MODELS = [
    dict(cname="hero_m", body=MALE, gear=gear_hero, equip=EQUIP_TAGS,
         outfits=dict(of_p1=("Male_Peasant.gltf", "Peasant/T_Peasant_BaseColor.png"),
                      of_p2=("Male_Peasant.gltf", "Peasant/T_Peasant_2_BaseColor.png"),
                      of_r=("Male_Ranger.gltf", "Ranger/T_Ranger_BaseColor.png")), scheme=WARRIOR, budget=(2600, 800), skin_flag=True,
         eyes=(96, 66, 42), brows=NEUTRAL, clips=HERO_CLIPS,
         hair=[("Hair_Long.gltf", NEUTRAL, 450, 130), ("Hair_SimpleParted.gltf", NEUTRAL, 300, 90),
               ("Hair_Buzzed.gltf", NEUTRAL, 160, 60), ("Hair_Beard.gltf", NEUTRAL, 200, 60)]),
    dict(cname="hero_f", body=FEMALE, gear=gear_hero, equip=EQUIP_TAGS,
         outfits=dict(of_p1=("Female_Peasant.gltf", "Peasant/T_Peasant_BaseColor.png"),
                      of_p2=("Female_Peasant.gltf", "Peasant/T_Peasant_2_BaseColor.png"),
                      of_r=("Female_Ranger.gltf", "Ranger/T_Ranger_3_BaseColor.png")), scheme=WARRIOR, budget=(2600, 800), skin_flag=True,
         eyes=(96, 66, 42), brows=NEUTRAL, clips=HERO_CLIPS,
         hair=[("Hair_Long.gltf", NEUTRAL, 450, 130), ("Hair_Buns.gltf", NEUTRAL, 350, 100),
               ("Hair_BuzzedFemale.gltf", NEUTRAL, 160, 60), ("Hair_SimpleParted.gltf", NEUTRAL, 300, 90)]),
    dict(cname="elder", body=MALE, gear=gear_elder, scheme=ELDER, budget=(2000, 700), skin_flag=False,
         extra=["lashes", "lids", "mouth"],   # partes 3, 4 e 5: cilios, palpebras (piscar) e boca (falar)
         eyes=(34, 26, 22), brows=(206, 206, 200),
         hair=[("Hair_Long.gltf", (206, 206, 200), 420, 120), ("Hair_Beard.gltf", (214, 214, 208), 220, 60)],
         clips=dict(IDLE="Idle_Loop", WALK="Walk_Loop", RUN="Jog_Fwd_Loop", ATTACK="Punch_Cross", DEATH="Death01",
                    HIT="Hit_Chest", CAST="Spell_Simple_Shoot", SPRINT="Jog_Fwd_Loop", TALK="Idle_Talking_Loop",
                    ATTACK2="Punch_Cross", ATTACK3="Punch_Cross", JUMP="Idle_Loop", FALL="Idle_Loop", LAND="Idle_Loop", POWER="Punch_Cross",
                    UIDLE="Idle_Loop", UATK1="Punch_Cross", UATK2="Punch_Cross", UATK3="Punch_Cross", UPOWER="Punch_Cross",
                    SBACK=WALK_BACK, SLEFT="Walk_Loop", SRIGHT="Walk_Loop", SFWD="Walk_Loop", BLOCK="Idle_Loop",
                    RIDLE="Idle_Loop", DRAW="Idle_Loop", SHEATHE="Idle_Loop",
                    DRAW_S="Idle_Loop", SHEATHE_S="Idle_Loop", **TALK_CLIPS)),
    dict(cname="draugr", body=MALE, gear=gear_draugr, scheme=DRAUGR, budget=(1700, 600), skin_flag=False,
         eyes=(140, 220, 255), eye_tag="glow", brows=(170, 170, 164),
         hair=[("Hair_Long.gltf", (186, 186, 180), 320, 90), ("Hair_Beard.gltf", (160, 160, 152), 160, 50)],
         clips=dict(IDLE="Sword_Idle", WALK="Walk_Loop", RUN="Jog_Fwd_Loop", ATTACK="Sword_Attack", DEATH="Death01",
                    HIT="Hit_Head", CAST="Punch_Cross", SPRINT="Sprint_Loop", TALK="Sword_Idle",
                    ATTACK2=SW_A, ATTACK3=SW_C, JUMP="Sword_Idle", FALL="Sword_Idle", LAND="Sword_Idle",
                    POWER="Sword_Attack", UIDLE="Sword_Idle", UATK1="Sword_Attack", UATK2="Sword_Attack",
                    UATK3="Sword_Attack", UPOWER="Sword_Attack", BLOCK="Sword_Idle", RIDLE="Idle_Loop",
                    DRAW="Sword_Idle", SHEATHE="Sword_Idle",
                    DRAW_S="Sword_Idle", SHEATHE_S="Sword_Idle", GREET="Sword_Idle", CHAT="Sword_Idle", **STRAFE)),
]


# ---------------- reducao ----------------
OUTFIT_BUDGET = (2200, 700)


def empty_part():
    return (np.zeros((3, 3)), np.array([[0, 1, 2]]), np.zeros((1, 3)), np.zeros((3, 2), int),
            np.tile([1.0, 0.0], (3, 1)), np.zeros(1))

def subset(pos, tris, cols, wb, ww, sel):
    t = tris[sel]
    used = np.unique(t)
    remap = -np.ones(len(pos), int)
    remap[used] = np.arange(len(used))
    return pos[used], remap[t], cols[sel], wb[used], ww[used]


def reduce(p, t, c, b, w, target):
    if target >= len(t):
        return p, t, c, b, w
    return decimate.decimate(p, t, c, b, w, target)


def concat(groups):
    P, T, C, B, W, F = [], [], [], [], [], []
    off = 0
    for p, t, c, b, w, f in groups:
        if len(t) == 0:
            continue
        P.append(p); T.append(t + off); C.append(c); B.append(b); W.append(w); F.append(f)
        off += len(p)
    return np.vstack(P), np.vstack(T), np.vstack(C), np.vstack(B), np.vstack(W), np.concatenate(F)


def vertex_normals(pos, tris):
    n = np.zeros_like(pos)
    fn = np.cross(pos[tris[:, 1]] - pos[tris[:, 0]], pos[tris[:, 2]] - pos[tris[:, 0]])
    for k in range(3):
        np.add.at(n, tris[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


# ---------------- saida C ----------------

def ff(v):
    if abs(v) < 1e-6:
        return "0.0f"
    s = "%.5g" % v
    if "." not in s and "e" not in s:
        s += ".0"
    return s + "f"


def carr(name, ctype, vals, per_line=12):
    vals = list(vals) or [0]
    s = ["static const %s %s[%d] = {" % (ctype, name, len(vals))]
    for i in range(0, len(vals), per_line):
        s.append("    " + ", ".join(str(v) for v in vals[i:i + per_line]) + ",")
    s.append("};")
    return "\n".join(s)


def rays_blocked(O, D, AP, AT, tmax=0.25):
    """para cada raio (origem O, direcao D): bate em algum triangulo (AP, AT) ate a distancia tmax?"""
    v0, e1, e2 = AP[AT[:, 0]], AP[AT[:, 1]] - AP[AT[:, 0]], AP[AT[:, 2]] - AP[AT[:, 0]]
    lo, hi = AP[AT].min(1), AP[AT].max(1)
    out = np.zeros(len(O), bool)
    for i0 in range(0, len(O), 48):
        o, d = O[i0:i0 + 48], D[i0:i0 + 48]
        # so os triangulos perto da origem
        near = np.all((hi + tmax > o.min(0)) & (lo - tmax < o.max(0)), 1)
        a0, a1, a2 = v0[near], e1[near], e2[near]
        if len(a0) == 0:
            continue
        pv = np.cross(d[:, None, :], a2[None])
        det = np.einsum("ijk,jk->ij", pv, a1)
        ok = np.abs(det) > 1e-12
        inv = np.where(ok, 1.0 / np.where(ok, det, 1.0), 0.0)
        tv = o[:, None, :] - a0[None]
        u = np.einsum("ijk,ijk->ij", tv, pv) * inv
        qv = np.cross(tv, a1[None])
        v = np.einsum("ijk,ik->ij", qv, d) * inv
        tt = np.einsum("ijk,jk->ij", qv, a2) * inv
        hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (tt > 0.0005) & (tt < tmax)
        out[i0:i0 + 48] = hit.any(1)
    return out


def hidden_under(p, t, AP, AT):
    """triangulos do corpo escondidos pela armadura: cada vertice, olhando para fora num cone de 35 graus,
    so ve armadura (pose de repouso)"""
    N = vertex_normals(p, t)
    used = np.unique(t)
    P0, N0 = p[used], N[used]
    t1 = np.cross(N0, [0, 1, 0]); bad = np.linalg.norm(t1, axis=1) < 0.1
    t1[bad] = np.cross(N0[bad], [1, 0, 0]); t1 /= np.linalg.norm(t1, axis=1, keepdims=True)
    t2 = np.cross(N0, t1)
    cov = np.ones(len(used), bool)
    ca, sa = np.cos(np.radians(35)), np.sin(np.radians(35))
    dirs = [N0] + [N0 * ca + (t1 * np.cos(a) + t2 * np.sin(a)) * sa for a in np.arange(6) * np.pi / 3]
    for D in dirs:
        idx = np.where(cov)[0]
        cov[idx] = rays_blocked(P0[idx] + N0[idx] * 0.002, D[idx], AP, AT)
    vc = np.zeros(len(p), bool); vc[used] = cov
    return vc[t].all(1)


def mesh_c(pre, p, t, c, b, w, f, reg=None, mod=None, attach=None):
    nrm = vertex_normals(p, t)
    extra = []
    if reg is not None:
        extra = [carr(pre + "_reg", "unsigned char", [int(x) for x in reg], 32),
                 carr(pre + "_mod", "unsigned char", [int(np.clip(round(x * 100), 0, 255)) for x in mod], 32)]
    regs = (pre + "_reg", pre + "_mod") if reg is not None else ("0", "0")
    if attach is not None:
        A = attach
        extra += [carr(pre + "_apos", "float", [ff(x) for x in A["apos"].ravel()]),
                  carr(pre + "_anrm", "signed char", [int(round(x * 127)) for x in A["anrm"].ravel()], 24),
                  carr(pre + "_awb", "unsigned char", [58 if int(x) == 59 else int(x) for x in A["awb"].ravel()], 24),   # 59 = mandibula
                  carr(pre + "_aww", "unsigned char", [int(round(x * 255)) for x in A["aww"][:, 0]], 24),
                  carr(pre + "_att", "unsigned short", [int(x) for x in A["att"].ravel()], 24),
                  carr(pre + "_attw", "unsigned char", [int(round(x * 255)) for x in A["attw"][:, :2].ravel()], 24),
                  carr(pre + "_aoff", "unsigned char", [int(round(x * 20000)) for x in A["off"]], 32)]
        atts = "%d, %s_apos, %s_anrm, %s_awb, %s_aww, %s_att, %s_attw, %s_aoff" % ((len(A["apos"]),) + (pre,) * 7)
    else:
        atts = "0, 0, 0, 0, 0, 0, 0, 0"
    return "\n".join(extra + [
        carr(pre + "_pos", "float", [ff(x) for x in p.ravel()]),
        carr(pre + "_nrm", "signed char", [int(round(x * 127)) for x in nrm.ravel()], 24),
        carr(pre + "_wb", "unsigned char", list(b.ravel()), 24),
        carr(pre + "_ww", "unsigned char", [int(round(x * 255)) for x in w[:, 0]], 24),
        carr(pre + "_tri", "unsigned short", list(t.ravel()), 24),
        carr(pre + "_col", "unsigned char", [int(x) for x in c.ravel()], 24),
        carr(pre + "_flg", "unsigned char", [int(x) for x in f], 32),
        "static const SkinMesh %s = { %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri, %s_col, %s_flg, %s, %s, %s };" %
        ((pre, len(p), len(t)) + (pre,) * 7 + regs + (atts,))])


ANIM_CACHE = {}


def build_model(m, lib, out, preview):
    ch = human.Character(*m["body"])
    m["gear"](ch)
    talks = bool(m.get("equip") or m.get("extra"))
    eyes(ch, m["eyes"], m.get("eye_tag", "eye"), 1.3 if m.get("eye_tag") == "glow" else 1.0,
         lids=m.get("lid_col", (178, 134, 104)) if talks else None)
    if talks:
        mouth(ch)
    add_brows(ch, m["brows"])
    pos, tris, cols, wb, ww, tags = ch.arrays()
    if talks:
        # olhos, palpebras e o interior da boca ficam como estao (o interior ja tem os ossos certos)
        fixed = np.zeros(len(pos), bool)
        for tg_ in ("mouth", "eye", "glow", "lids", "lids_lash", "lashes"):
            fixed[tris[tags == tg_].ravel()] = True
        wb, ww = jaw_weights(ch, pos, wb, ww, fixed)
    orig = cols.copy()
    panty = None
    cols, skin, reg, modv = paint(ch, pos, tris, cols, wb, tags, m["scheme"], top=m["body"] is FEMALE)
    has_reg = bool(m.get("equip"))
    if has_reg:   # roupa recolorida no jogo: guarda a cor da pele original (aparece sem armadura)
        # a textura base tem faixas cinza (roupa de baixo pintada); viram pele
        names = dominant_joint(ch, tris, wb)
        sat = orig[:, 0] - orig[:, 2]
        body_t = tags == "body"
        skin_avg = orig[body_t & (sat > 52)].mean(0)
        grey = body_t & (sat < 50) & np.array([not nm.startswith(("Head", "neck")) for nm in names])
        # cada triangulo cinza copia a cor do triangulo de pele mais proximo (o tom combina com o redor)
        from scipy.spatial import cKDTree
        cen_all = pos[tris].mean(1)
        good = np.where(body_t & (sat > 55))[0]
        _, nn = cKDTree(cen_all[good]).query(cen_all[grey], k=4)
        orig = orig.copy()
        orig[grey] = orig[good[nn]].mean(1)
        # manchas claras que sobraram da roupa pintada na textura: compara com a vizinhanca e corrige
        bidx = np.where(body_t & np.array([not nm.startswith(("Head", "neck", "hand", "thumb", "index", "middle",
                                                                 "ring", "pinky")) for nm in names]))[0]
        tree = cKDTree(cen_all[bidx])
        for _ in range(3):
            lumv = orig[bidx].mean(1)
            satv = orig[bidx, 0] - orig[bidx, 2]
            _, nb = tree.query(cen_all[bidx], k=14)
            loc_l = np.median(lumv[nb], axis=1)
            loc_s = np.median(satv[nb], axis=1)
            bad = (lumv > loc_l * 1.08) | (satv < loc_s * 0.8)
            if not bad.any():
                break
            for j in np.where(bad)[0]:
                nbj = nb[j][~bad[nb[j]]]
                if len(nbj):
                    orig[bidx[j]] = orig[bidx[nbj]].mean(0)
        cols = np.where(reg[:, None] > 0, orig, cols)
    cname = m["cname"]
    hair_flag = F_HAIR if m["skin_flag"] else 0
    show = []
    body_full, cover, body_armor = {}, {}, {}
    head_src = {}

    for lod in (0, 1):
        groups = []
        sel = np.where(tags == "body")[0]
        p, t, c4, b, w = subset(pos, tris, np.c_[cols, skin * 255.0, reg * 12.0, modv * 20.0], wb, ww, sel)
        p, t, c4, b, w = reduce(p, t, c4, b, w, m["budget"][lod])
        if has_reg:   # roupa de baixo agora e uma camada separada (parte "under"): o corpo fica so com pele
            c4 = c4.copy()
            c4[:, 4] = (np.round(c4[:, 4] / 12.0).astype(int) & 15) * 12.0
        fl = np.where(c4[:, 3] > 127, F_SKIN if m["skin_flag"] else 0, 0)
        body_reg = np.round(c4[:, 4] / 12.0).astype(int)
        body_mod = c4[:, 5] / 20.0
        head_src[lod] = [(p, t, c4[:, :3].copy(), b, w, fl.copy())]
        if has_reg:
            fem = m["body"] is FEMALE
            J0 = make_J0(ch, p, b, w, t)
            body_full[lod] = (p, t, b, w)
            # triangulos bem por dentro da roupa de baixo viram uma parte propria: some quando ela aparece
            fv = under_field(p, fem, J0)
            nmj = dominant_joint(ch, t, b)
            okj = np.array([not n.startswith(("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring",
                                              "pinky", "Head", "calf", "foot", "ball", "neck")) for n in nmj])
            cov = (fv[t] > 0.002).all(1) & okj
            ci = np.where(cov)[0]
            usedc = np.unique(t[ci]); rm = -np.ones(len(p), int); rm[usedc] = np.arange(len(usedc))
            cover[lod] = (p[usedc], rm[t[ci]], c4[ci, :3], b[usedc], w[usedc], fl[ci], body_reg[ci], body_mod[ci])
            ki = np.where(~cov)[0]
            usedk = np.unique(t[ki]); rm = -np.ones(len(p), int); rm[usedk] = np.arange(len(usedk))
            p, t, b, w = p[usedk], rm[t[ki]], b[usedk], w[usedk]
            c4, fl, body_reg, body_mod = c4[ki], fl[ki], body_reg[ki], body_mod[ki]
        groups.append((p, t, c4[:, :3], b, w, fl))
        sel = np.where(tags == "brow")[0]
        eb = eyeballs(ch)
        if len(sel) and eb is not None:
            # a malha de sobrancelhas do modelo traz tambem os cilios na cor do cabelo (as "pontas" em cima do
            # olho): fica so o que esta acima do olho
            cy = (pos[tris[sel]].mean(1)[:, 1] - eb[0][0][1]) / eb[0][1]
            sel = sel[cy > 0.6]
        if len(sel):
            p, t, c, b, w = subset(pos, tris, cols, wb, ww, sel)
            p, t, c, b, w = reduce(p, t, c, b, w, 220 if lod == 0 else 70)   # 60 cortava a sobrancelha
            groups.append((p, t, c, b, w, np.full(len(t), F_TWO | hair_flag)))
            head_src[lod].append(groups[-1])
        for tg, fl in (("gear", F_FLAT), ("eye", F_FLAT), ("glow", F_FLAT | F_EMIS)):
            sel = np.where(tags == tg)[0]
            if len(sel) == 0 or (lod == 1 and tg == "eye"):
                continue
            p, t, c, b, w = subset(pos, tris, cols, wb, ww, sel)
            groups.append((p, t, c, b, w, np.full(len(t), fl)))
            if tg in ("eye", "glow"):
                head_src[lod].append(groups[-1])
        res = concat(groups)
        if has_reg and getattr(ch, "armor_parts", None):
            # corpo sem o que fica escondido sob cada armadura de metal (menos triangulos para a VU1 e o GS)
            cp_, ct_, cc_, cb_, cw_, cf_, cr_, cm_ = cover[lod]
            nrest = len(res[1]) - len(body_reg)
            allb = concat([res, (cp_, ct_, cc_, cb_, cw_, cf_)])
            areg = np.r_[body_reg, np.zeros(nrest, int), cr_]
            amod = np.r_[body_mod, np.ones(nrest), cm_]
            ntb = len(body_reg)
            for kind in ("iron", "steel"):
                AP, AT = ch.armor_parts["arm_" + kind][:2]
                hid = hidden_under(allb[0], allb[1], AP, AT)
                hid[ntb:ntb + nrest] = False          # olhos, sobrancelhas, enfeites: ficam
                keep = np.where(~hid)[0]
                ap_, at_, ac_, ab_, aw_ = subset(allb[0], allb[1], allb[2], allb[3], allb[4], keep)
                body_armor[(kind, lod)] = (ap_, at_, ac_, ab_, aw_, allb[5][keep], areg[keep], amod[keep])
                print(cname, "corpo sob", kind, "lod%d" % lod, len(allb[1]), "->", len(keep), file=sys.stderr)
        if has_reg:
            nrest = len(res[1]) - len(body_reg)
            out.append(mesh_c("%s_p0_l%d" % (cname, lod), *res,
                              reg=np.r_[body_reg, np.zeros(nrest, int)], mod=np.r_[body_mod, np.ones(nrest)]))
        else:
            out.append(mesh_c("%s_p0_l%d" % (cname, lod), *res))
        if lod == 0:
            show.append(res)

    hair_stats = []
    for k, (fname, tint, b0, b1) in enumerate(m["hair"]):
        hp = human.Character.__new__(human.Character)
        hp.__dict__.update(ch.__dict__)
        hp.pos, hp.tris, hp.cols, hp.wb, hp.ww, hp.tag, hp.nv = [], [], [], [], [], [], 0
        hp.add_hair(fname, tint)
        P, T, C, B, W, _ = hp.arrays()
        if talks:
            B, W = jaw_weights(ch, P, B, W)       # barba e bigode de baixo acompanham o queixo
        for lod, tgt in ((0, b0), (1, b1)):
            p, t, c, b, w = reduce(P, T, C, B, W, tgt)
            out.append(mesh_c("%s_p%d_l%d" % (cname, k + 1, lod), p, t, c, b, w, np.full(len(t), F_TWO | hair_flag)))
            if lod == 0:
                hair_stats.append(len(t))
                if k == 0:
                    show.append((p, t, c, b, w, None))
    equip = m.get("equip") or m.get("extra", [])
    for k, tg in enumerate(equip):
        if tg == "under":
            fem = m["body"] is FEMALE
            for lod in (0, 1):
                gp, gt, gb, gw, att = (under_garment(ch, body_full[0], fem, lib=lib) if lod == 0 else
                                       under_garment(ch, body_full[1], fem, None, (0.03,), lib=lib))
                n = len(gt)
                out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), gp, gt, np.full((n, 3), 40), gb, gw, np.zeros(n),
                                  reg=np.full(n, UNDER | 5), mod=np.ones(n), attach=att))
                print(cname, "roupa de baixo lod%d" % lod, n, "triangulos", file=sys.stderr)
            continue
        if tg in ("body_iron", "body_steel"):
            for lod in (0, 1):
                if (tg[5:], lod) not in body_armor:
                    out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), *empty_part()))
                    continue
                bp, bt, bc, bb, bw, bf, br, bm = body_armor[(tg[5:], lod)]
                out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), bp, bt, bc, bb, bw, bf, reg=br, mod=bm))
            continue
        if tg == "cover":
            for lod in (0, 1):
                cp, ct, cc, cb, cw, cf, cr, cm = cover[lod]
                out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), cp, ct, cc, cb, cw, cf, reg=cr, mod=cm))
            continue
        if tg in ("arm_iron", "arm_steel"):
            AP, AT, AC, AB, AW, AF = ch.armor_parts[tg]
            sel = np.where(tags == tg)[0]       # pecas rigidas (gola de pele, fivela)
            gp, gt, gc, gb, gw = subset(pos, tris, cols, wb, ww, sel)
            mm = getattr(ch, "mail_mask", {}).get(tg[4:], np.zeros(len(AP), bool))[AT].all(1)   # por triangulo
            for lod in (0, 1):
                C4 = np.c_[AC, AF * 40.0, mm * 40.0]
                p, t, c4, b, w = reduce(AP, AT, C4, AB, AW, ARMOR_BUDGET[lod])
                f = np.round(c4[:, 3] / 40.0).astype(int)
                mv_ = np.zeros(len(p), bool); mv_[t[c4[:, 4] > 20.0].ravel()] = True
                p = armor2.tuck_arrays(p, t, mv_)
                c4 = c4[:, :4]
                res = concat([(p, t, c4[:, :3], b, w, f), (gp, gt, gc, gb, gw, np.full(len(gt), F_FLAT))])
                out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), *res))
                if lod == 0:
                    print(cname, tg, len(res[1]), "triangulos", file=sys.stderr)
            continue
        if tg == "head":
            for lod in (0, 1):
                src = head_src.get(lod)
                if not src:   # modelo sem cabeca separada: parte vazia
                    out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), *empty_part()))
                    continue
                # cabeca separada do corpo inteiro (sem a reducao do corpo), com orcamento proprio: rosto com forma
                names = np.array(ch.jname)
                ny = J(ch, "neck_01")[1]
                selb = np.where(tags == "body")[0]
                p, t, c4h, b, w = subset(pos, tris, np.c_[cols, skin * 255.0], wb, ww, selb)
                dom = np.where(w[:, 0] >= w[:, 1], b[:, 0], b[:, 1])
                keep = np.isin(names[dom], ["Head", "neck_01", JAW_BONE])[t].all(1) & (p[t][:, :, 1].min(1) > ny - 0.07)
                p2, t2, c2, b2, w2 = subset(p, t, c4h, b, w, np.where(keep)[0])
                p2, t2, c2, b2, w2 = reduce(p2, t2, c2, b2, w2, HEAD_BUDGET[lod])
                f2 = np.where(c2[:, 3] > 127, F_SKIN if m["skin_flag"] else 0, 0)
                res = concat([(p2, t2, c2[:, :3], b2, w2, f2)] + src[1:])
                out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), *res))
                if lod == 0:
                    print(cname, "cabeca", len(res[1]), file=sys.stderr)
            continue
        if tg.startswith("of_"):
            spec = m.get("outfits", {}).get(tg)
            if spec is None:
                for lod in (0, 1):
                    out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), *empty_part()))
                continue
            op = human.Character.__new__(human.Character)
            op.__dict__.update(ch.__dict__)
            op.pos, op.tris, op.cols, op.wb, op.ww, op.tag, op.nv = [], [], [], [], [], [], 0
            outfits.add_outfit(op, spec[0], spec[1], tag="cloth")
            P, T, C, B, W, TG = op.arrays()
            sk = TG == "cloth_skin"
            if sk.any():   # maos e braco a mostra: cor da pele do jogador (tom vem do jogo)
                lum = C[sk].mean(1, keepdims=True)
                C = C.copy()
                hp_, ht_, hc_, hb_, hw_, hf_ = head_src[0][0]
                base = hc_[(hf_ & F_SKIN) > 0].mean(0) if ((hf_ & F_SKIN) > 0).any() else hc_.mean(0)
                C[sk] = np.clip(base[None] * lum / max(lum.mean(), 1.0), 0, 255)
            # tachas e fivelas quase brancas na textura viravam pontos brilhando: metal escurecido
            lum_ = C.mean(1)
            shiny = (lum_ > 120) & (C[:, 2] > C[:, 0] + 4) & ((C.max(1) - C.min(1)) < 40) & ~sk   # cinza-azulado
            C = C.copy(); C[shiny] *= 0.55
            C4 = np.c_[C, sk * 255.0]
            for lod, tgt in ((0, OUTFIT_BUDGET[0]), (1, OUTFIT_BUDGET[1])):
                p, t, c4, b, w = reduce(P, T, C4, B, W, tgt)
                f = np.where(c4[:, 3] > 127, F_SKIN if m["skin_flag"] else 0, 0)
                out.append(mesh_c("%s_e%d_l%d" % (cname, k, lod), p, t, c4[:, :3], b, w, f))
                if lod == 0:
                    print(cname, tg, spec[0], len(t), "triangulos", file=sys.stderr)
            continue
        sel = np.where((tags == tg) | ((tags == "lids_lash") if tg == "lids" else False))[0]
        if len(sel) == 0:      # parte que deixou de existir (ex.: pecas da armadura de couro, agora roupa inteira)
            out.append(mesh_c("%s_e%d" % (cname, k), *empty_part()))
            continue
        p, t, c, b, w = subset(pos, tris, cols, wb, ww, sel)
        fl = np.full(len(t), F_FLAT)
        if tg == "lids" and m["skin_flag"]:
            fl = np.where(tags[sel] == "lids", F_FLAT | F_SKIN, F_FLAT)   # palpebra no tom de pele; cilios escuros
        if tg.startswith(("wpn_", "she_", "shd_", "shb_")):
            # lamina, aro e placas de metal: cinza e claro -> reflexo (ouro e madeira ficam sem)
            sat = c.max(1) - c.min(1)
            fl = np.where((sat < 34) & (c.mean(1) > 80), F_FLAT | F_METAL, F_FLAT)
        out.append(mesh_c("%s_e%d" % (cname, k), p, t, c, b, w, fl))
    nh = len(m["hair"]) + 1
    plist = ["{ { &%s_p%d_l0, &%s_p%d_l1 } }" % (cname, k, cname, k) for k in range(nh)]
    plist += ["{ { &%s_e%d_l0, &%s_e%d_l1 } }" % (cname, k, cname, k) if equip[k] in LOD_TAGS else
              "{ { &%s_e%d, &%s_e%d } }" % (cname, k, cname, k) for k in range(len(equip))]
    # herois: tabela gravavel (as roupas de tecido trocam a malha da parte HP_OF_P2 no jogo)
    out.append("static %sSkinPart %s_parts[%d] = { %s };" % ("" if cname.startswith("hero_") else "const ", cname, len(plist), ", ".join(plist)))

    if preview:
        import extract
        p = np.vstack([x[0] for x in show])
        off = np.cumsum([0] + [len(x[0]) for x in show[:-1]])
        t = np.vstack([x[1] + o for x, o in zip(show, off)])
        c = np.vstack([x[2] for x in show])
        b = np.vstack([x[3] for x in show]); w = np.vstack([x[4] for x in show])
        extract.preview(p, t, c, "prev/%s_full.png" % cname, views=((0, 0), (90, 0), (180, 0)))
        S = lib.skin_mats(ch, m["clips"]["WALK"], 0.3)
        extract.preview(human.posed(p, b, w, S), t, c, "prev/%s_walk.png" % cname, views=((20, 0), (160, 0)))

    refs = []
    for slot in SLOTS:
        clip, loop = m["clips"][slot], slot in LOOP
        key = (m["body"][0], repr(clip), loop)
        if key not in ANIM_CACHE:
            dur = lib.duration(clip)
            n = max(2, int(round(dur * FPS)))
            times = [i * dur / n for i in range(n)] if loop else [i * dur / (n - 1) for i in range(n)]
            mats = []
            for tm in times:
                mats.extend(lib.skin_mats(ch, clip, tm)[:, :3, :4].ravel())
            nm = "anim_%d" % len(ANIM_CACHE)
            # 16 bits por numero: rotacao /32767, deslocamento /8192 (ate 4 m); metade da memoria do float
            q = [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0), -32767, 32767))) for i, x in enumerate(mats)]
            out.append("/* %s %s */\n" % (m["body"][0], clip) + carr(nm, "short", [str(x) for x in q], 16))
            ANIM_CACHE[key] = (nm, n, n / dur if loop else (n - 1) / dur, loop)
        refs.append(ANIM_CACHE[key])
    out.append("static const SkinClip %s_clips[%d] = {\n    %s\n};" % (
        cname, len(SLOTS), ",\n    ".join("{ %d, %s, %d, %s }" % (n, ff(fps), 1 if lp else 0, nm) for nm, n, fps, lp in refs)))

    def anchor(bone, p):
        return "{ %d, { %s, %s, %s } }" % (ch.jidx[bone], ff(p[0]), ff(p[1]), ff(p[2]))
    ec, _ = eye_centers(ch)
    Hd = J(ch, "Head")
    pts = body_pts(ch)
    S3 = J(ch, "spine_03")
    sc = J(ch, "upperarm_l")[0] / 0.212
    ytop = S3[1] + 0.15
    zb = surface_z(pts, ytop - 0.04, front=False, xmax=0.15) - 0.03
    mid = lambda a, b: (J(ch, a) + J(ch, b)) / 2
    anchors = [anchor("Head", ec[0]), anchor("Head", ec[1]),
               anchor("hand_l", J(ch, "hand_l") + [0.08, 0, 0.02]), anchor("hand_r", J(ch, "hand_r") + [-0.08, 0, 0.02]),
               anchor("Head", Hd + [0, 0.35, -0.01]),
               anchor("spine_03", (0.19 * sc, ytop, zb)), anchor("spine_03", (-0.19 * sc, ytop, zb)),
               anchor("spine_02", J(ch, "spine_02") + [0, 0.02, -0.01]), anchor("pelvis", J(ch, "pelvis") + [0, -0.02, 0]),
               anchor("thigh_l", mid("thigh_l", "calf_l")), anchor("thigh_r", mid("thigh_r", "calf_r")),
               anchor("calf_l", mid("calf_l", "foot_l")), anchor("calf_r", mid("calf_r", "foot_r"))]
    fl = getattr(ch, "flap", None)
    if fl is None:   # modelos sem a armadura de ferro: frente do quadril
        wy = J(ch, "spine_01")[1] - 0.06
        fl = (0.085 * sc, wy, surface_z(pts, wy, front=True) + 0.035)
    anchors += [anchor("pelvis", (fl[0], fl[1], fl[2])), anchor("pelvis", (-fl[0], fl[1], fl[2])),
                anchor("calf_l", J(ch, "calf_l") + [0, 0, 0.02]), anchor("calf_r", J(ch, "calf_r") + [0, 0, 0.02])]
    out.append("static const SkinAnchor %s_anchors[%d] = { %s };" % (cname, len(anchors), ", ".join(anchors)))
    LEGS = ("root", "pelvis", "thigh_", "calf_", "foot_", "ball_")
    low = [1 if any(n == k or (k.endswith("_") and n.startswith(k)) for k in LEGS) else 0 for n in ch.jname]
    out.append("static const unsigned char %s_lower[%d] = { %s };" % (cname, len(low), ", ".join(map(str, low))))
    out.append("const SkinModel skin_%s = { %d, %d, %s_parts, %s_clips, %s_anchors, %s_lower };" % (
        cname, len(ch.joints), len(m["hair"]) + 1 + len(m.get("equip") or m.get("extra", [])), cname, cname, cname, cname))
    ji = jaw_info(ch) if talks else None
    if ji is not None:
        pv = ji["pivot"]
        out[-1] = out[-1].replace(" };", ", %s_jaw };" % cname)
        out.insert(len(out) - 1, "static const float %s_jaw[4] = { %.5ff, %.5ff, %.5ff, %d };" % (
            cname, pv[0], pv[1], pv[2], ch.jidx[JAW_BONE]))
    print(cname, "corpo", len(show[0][1]), "cabelos", hair_stats, file=sys.stderr)


def main():
    outdir = sys.argv[1]
    preview = "--preview" in sys.argv
    lib = human.AnimLib()
    out = ["/* GERADO por tools/build_humans.py a partir de Universal Base Characters e\n"
           "   Universal Animation Library (Quaternius, CC0). Nao editar a mao. */\n#include \"skin.h\"\n"]
    for m in MODELS:
        out.append("/* ---- %s ---- */" % m["cname"])
        build_model(m, lib, out, preview)
    open(outdir + "/skin_data.c", "w").write("\n\n".join(out) + "\n")


if __name__ == "__main__":
    main()
