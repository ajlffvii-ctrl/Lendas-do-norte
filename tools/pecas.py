"""Pecas das roupas: malhas de alta resolucao (pose neutra), com ilhas de textura em metros e material por regiao.
Junta a simulacao (simroupa.py), as botas do pacote de Quaternius (CC0) e as pecas de couro/metal feitas aqui."""
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

import garment as gm
import geo
import packlib as pl
from simroupa import Ring, frame, hull_profile, section, sst


class Piece:
    """P (n,3) posicoes; T (m,3) indices de posicao; A (m,3) indices de atributo; uv (k,2) metros dentro da ilha;
    mu (k,2) coordenada do material (molde, em metros); isl (m,) nome da ilha por triangulo (indice em .islands)"""

    def __init__(self, name, P, T, A=None, uv=None, mu=None, mat="", islands=None, isl=None, N=None, flags=0, dens=1.0,
                 col=None, two=False, target=None, tag=None):
        self.name = name
        self.P = np.asarray(P, float)
        self.T = np.asarray(T, int).reshape(-1, 3)
        self.A = self.T.copy() if A is None else np.asarray(A, int).reshape(-1, 3)
        self.uv = None if uv is None else np.asarray(uv, float)
        self.mu = self.uv if mu is None else np.asarray(mu, float)
        self.mat = mat
        self.islands = islands or ([name] if uv is not None else [])
        self.isl = np.zeros(len(self.T), int) if isl is None else np.asarray(isl, int)
        self.N = geo.vnormals(self.P, self.T) if N is None else np.asarray(N, float)
        self.flags = flags | (2 if two else 0)
        self.dens = dens              # densidade relativa de texels (por ilha: dict ou numero)
        self.col = col                # sem textura: cor por posicao (n,3)
        self.W = None                 # pesos (n, 65)
        self.target = target          # triangulos no lod0 (None = como esta)
        self.tag = tag
        self.lod1 = None              # versao simples (Piece) para longe

    def copy(self):
        import copy
        return copy.copy(self)


def weld(P, tol=1e-5):
    key = np.round(P / tol).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return first, inv.ravel()


def merge_seams(x, S):
    """media das posicoes costuradas"""
    n = len(x)
    g = coo_matrix((np.ones(len(S)), (S[:, 0], S[:, 1])), shape=(n, n))
    nc, lab = connected_components(g, directed=False)
    acc = np.zeros((nc, 3)); cnt = np.zeros(nc)
    np.add.at(acc, lab, x); np.add.at(cnt, lab, 1)
    return (acc / cnt[:, None])[lab]


def cut_mesh(x, T, attrs, f):
    """corta os triangulos no zero de f (por vertice). attrs: lista de arrays por vertice interpolados junto"""
    f = np.where(np.abs(f) < 1e-7, 1e-7, f)
    s = f > 0
    ms = s[T]
    mixed = ms.any(1) & ~ms.all(1)
    if not mixed.any():
        return x, T, attrs
    X = [x]; AT = [[a] for a in attrs]
    n = len(x)
    cache = {}
    nx, na = [], [[] for _ in attrs]
    def mid(i, j):
        k = (min(i, j), max(i, j))
        if k not in cache:
            i, j = k
            t = f[i] / (f[i] - f[j])
            cache[k] = n + len(nx)
            nx.append(x[i] + (x[j] - x[i]) * t)
            for q, a in enumerate(attrs):
                na[q].append(a[i] + (a[j] - a[i]) * t)
        return cache[k]
    out = [T[~mixed]]
    extra = []
    for tri in T[mixed]:
        sg = [s[v] for v in tri]
        odd = [k for k in range(3) if sg[k] != (sum(sg) >= 2)][0]
        a, b, c = tri[odd], tri[(odd + 1) % 3], tri[(odd + 2) % 3]
        m1, m2 = mid(a, b), mid(a, c)
        extra += [[a, m1, m2], [m1, b, c], [m1, c, m2]]
    out.append(np.array(extra))
    x2 = np.vstack([x, np.array(nx)])
    at2 = [np.concatenate([a, np.array(b)]) for a, b in zip(attrs, na)]
    return x2, np.vstack(out), at2


def cut_piece(pc, f, keep=None):
    """corta a peca (com atributos) no zero de f (por canto: funcao de (P, mu) por canto) e joga fora f > 0"""
    nT = len(pc.T)
    x = pc.P[pc.T].reshape(-1, 3); uv = pc.uv[pc.A].reshape(-1, 2); mu = pc.mu[pc.A].reshape(-1, 2)
    lab = np.repeat(pc.isl, 3).astype(float)
    at = [uv, mu, lab]
    hp = hasattr(pc, "pan")
    if hp:
        at.append(pc.pan[pc.A].ravel())
    t = np.arange(3 * nT).reshape(-1, 3)
    val = f(x, mu, lab)
    x, t, at = cut_mesh(x, t, at, val)
    uv, mu, lab = at[:3]
    v = f(x, mu, lab)
    k = v[t].mean(1) <= 0
    t = t[k]
    fi, iv = weld(x)
    pc.P, pc.T = x[fi], iv[t]
    kk = np.c_[np.round(uv, 6), np.round(lab), iv]
    _, fa, ia = np.unique(kk, axis=0, return_index=True, return_inverse=True)
    pc.uv, pc.mu, pc.A = uv[fa], mu[fa], ia.ravel()[t]
    pc.isl = np.round(lab[t[:, 0]]).astype(int)
    if hp:
        pc.pan = at[3][fa]
    ok = drop_small(pc.P, pc.T)
    pc.T, pc.A, pc.isl = pc.T[ok], pc.A[ok], pc.isl[ok]
    # sem vertices soltos
    u = np.unique(pc.T); rm = np.zeros(len(pc.P), int); rm[u] = np.arange(len(u))
    pc.P, pc.T = pc.P[u], rm[pc.T]
    pc.N = geo.vnormals(pc.P, pc.T)
    return pc


def hide_under(pc, covers, gap=0.006, reach=0.03, it=2, sel=None):
    """afunda os vertices de pc que ficam por baixo (ou atravessando) das pecas de cima"""
    P, T, off = [], [], 0
    for q in covers:
        P.append(q.P); T.append(q.T + off); off += len(q.P)
    b = geo.BVH(np.vstack(P), np.vstack(T))
    ids = np.arange(len(pc.P)) if sel is None else np.nonzero(sel)[0]
    N = pc.N[ids]
    tri, t, _ = b.rays(pc.P[ids] - N * 0.012, N, 0.0, reach + 0.012)
    hit = tri >= 0
    d = np.zeros(len(pc.P))
    d[ids] = np.where(hit, np.maximum(gap - (t - 0.012), 0), 0)
    s = d.copy()
    e = gm.edges(pc.T); n = len(pc.P)
    for _ in range(it):                             # suaviza para fora da borda
        m = np.zeros(n); np.maximum.at(m, e[:, 0], s[e[:, 1]]); np.maximum.at(m, e[:, 1], s[e[:, 0]])
        s = np.maximum(s, m * 0.55)
    pc.P = pc.P - pc.N * s[:, None]
    return pc


def press_ring(pc, ids, R, hw, alto, folga=0.002):
    """encosta o pano no aro (punho): por baixo do rolo fica rente; o que embola passa por cima dele com folga"""
    a, r, t = R.coords(pc.P[ids])
    r0 = R.rad(t)
    k = sst(hw * 1.5, hw * 0.75, np.abs(a))
    por_cima = r > r0 + alto + 0.010
    lim = r0 + alto + 0.004
    alvo = np.where(por_cima, lim + (r - lim) * 0.45, np.minimum(r, r0 + folga))
    r2 = r + (alvo - r) * k
    # a sobra logo acima do punho tambem fica mais recolhida (sem abas pontudas)
    k3 = sst(-hw * 3.4, -hw * 1.2, a) * (1 - k)
    r2 = r2 + (np.where(r2 > lim, lim + (r2 - lim) * 0.60, r2) - r2) * k3
    # nada do outro lado do punho
    a2 = np.where(a > hw * 0.6, hw * 0.6 + (a - hw * 0.6) * 0.15, a)
    q = sst(hw * 0.2, hw * 1.4, a)                    # e a sobra recolhe para junto do rolo, sem bico
    r2 = r2 + (np.minimum(r2, r0 + alto + 0.006) - r2) * q
    pc.P[ids] = R.point(a2, r2, t)
    pc.N = geo.vnormals(pc.P, pc.T)
    return pc


def tuck_in_boot(calca, botas, v, gap=0.004):
    """a calca encosta em cima da borda da bota por fora e entra no cano por dentro. v = altura no molde acima da barra"""
    for sg in (1, -1):
        s = np.sign(botas.P[botas.T][:, :, 0].mean(1)) == sg
        q = botas.P[np.unique(botas.T[s])]
        top = q[:, 1].max()
        q = q[q[:, 1] > top - 0.075]
        c = 0.5 * (q.min(0) + q.max(0))
        nb = 48
        th = np.arctan2(q[:, 0] - c[0], q[:, 2] - c[2]); r = np.hypot(q[:, 0] - c[0], q[:, 2] - c[2])
        ang = (np.arange(nb) + 0.5) / nb * 2 * np.pi - np.pi
        ry, rr = np.zeros(nb), np.zeros(nb)
        for i, a in enumerate(ang):
            da = np.abs((th - a + np.pi) % (2 * np.pi) - np.pi)
            m = da < max(0.22, np.sort(da)[4])
            ry[i] = q[m, 1].max()
            rr[i] = r[m & (q[:, 1] > ry[i] - 0.012)].max()
        ry = np.maximum(smooth_loop(ry[:, None], 2)[:, 0], ry * 0 + ry.min()); rr = smooth_loop(rr[:, None], 2)[:, 0]
        ids = np.nonzero((np.sign(calca.P[:, 0]) == sg) & (v < 0.20))[0]
        P = calca.P[ids]
        dx, dz = P[:, 0] - c[0], P[:, 2] - c[2]
        a = np.arctan2(dx, dz); R = np.hypot(dx, dz)
        y0 = np.interp(a, ang, ry, period=2 * np.pi); r0 = np.interp(a, ang, rr, period=2 * np.pi)
        inside = sst(0.030, 0.018, v[ids])           # ponta franzida: dentro do cano
        Rin = np.minimum(R, r0 - 0.012)
        R2 = R + (Rin - R) * inside
        ylo = y0 + gap + 0.010 * np.clip((R2 - r0) / 0.03, 0, 1)          # apoia na borda e cai um nadinha para fora
        ylo = np.where(R2 > r0 - 0.008, ylo, -1.0)
        y2 = np.maximum(P[:, 1], ylo)
        # nao amassa tudo num plano so: comprime a faixa logo acima da borda
        k = (R2 > r0 - 0.008) & (P[:, 1] < y0 + 0.05)
        t = np.clip((P[:, 1] - (y0 - 0.05)) / 0.10, 0, 1)
        y2 = np.where(k, np.maximum(ylo, y0 + gap + 0.046 * t ** 1.5), y2)
        calca.P[ids] = np.c_[c[0] + np.sin(a) * R2, y2, c[2] + np.cos(a) * R2]
    calca.N = geo.vnormals(calca.P, calca.T)
    return calca


def cull_hidden(pc, outras, lim=0.02, ring=2, perto=0.022):
    """tira os triangulos que nenhuma luz alcanca por estarem debaixo de OUTRA peca (dobras fundas do proprio pano ficam),
    com uma folga em volta do que aparece"""
    P, T, off = [], [], 0
    for q in outras:
        P.append(q.P); T.append(q.T + off); off += len(q.P)
    b = geo.BVH(np.vstack(P), np.vstack(T))
    tri, t, _ = b.rays(pc.P + pc.N * 0.0005, pc.N, 0.0, perto)
    vis = (pc.ao > lim) | (tri < 0)
    e = gm.edges(pc.T)
    for _ in range(ring):
        v = vis.copy()
        v[e[:, 0]] |= vis[e[:, 1]]; v[e[:, 1]] |= vis[e[:, 0]]
        vis = v
    k = vis[pc.T].any(1)
    pc.T, pc.A = pc.T[k], pc.A[k]
    pc.isl = pc.isl[k]
    if hasattr(pc, "side"):
        pc.side = pc.side[k]
    return pc


def drop_small(P, T, eps=1e-10):
    a = np.linalg.norm(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]), axis=1)
    return (a > eps) & (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])


# ---------------------------------------------------------------- camisa

def shirt_piece(r):
    cl, sp = r["cl"], r["sp"]
    x = merge_seams(cl.x, cl.S)
    uv, pan = cl.uv, cl.pan.astype(float)
    W, ya, s0, rr = sp["W"], sp["ya"], sp["s0"], sp["r"]
    yu = ya - s0 - 0.28 * rr                       # ponto da axila no molde
    xu, xt = W + 0.28 * rr, sp.get("cava", W - 0.05)
    top = ya + s0
    def cava(q):
        t = np.clip((q[:, 1] - yu) / (top - yu), 0, 1)
        xc = xu + (xt - xu) * (1 - (1 - t) ** 2.2)
        return np.where(q[:, 1] < yu - 0.001, -1.0, np.abs(q[:, 0]) - xc)
    f = cava(uv)
    x, T, (uv, pan) = cut_mesh(x, cl.T, [uv, pan], f)
    # borda de cima da manga no molde (dobra da ilha)
    dt = sp.get("ombro", 0.024); xa_ = W + sp.get("dxa", -0.035)
    topline = np.array([(sp["nx"], sp["ny"]), (sp["nx"] + 0.55 * (xa_ - sp["nx"]), sp["ny"] - 0.25 * dt), (xa_, ya + s0 + 0.004 - dt), (sp["xl"], ya + sp["s1"]), (sp["xe"], ya + sp["s2"])])
    ytop = lambda xx: np.interp(np.abs(xx), topline[:, 0], topline[:, 1])
    cen = uv[T].mean(1)
    sl = cava(cen) > 0
    back = pan[T].mean(1) > 0.5
    isl = np.where(sl, np.where(cen[:, 0] > 0, 2, 3), np.where(back, 1, 0))
    # atributo por (ilha, vertice)
    n = len(x)
    A = T + isl[:, None] * n
    UV = np.zeros((4 * n, 2)); MU = np.zeros((4 * n, 2))
    UV[:n] = uv; UV[n:2 * n] = uv * np.array([-1, 1.0])
    v = ytop(uv[:, 0]) - uv[:, 1]
    v = np.where(pan > 0.5, -v, v)
    for k, sg in ((2, 1), (3, -1)):
        UV[k * n:(k + 1) * n] = np.c_[np.abs(uv[:, 0]), v * 1.0]
    MU[:] = np.tile(uv, (4, 1))
    PAN = np.tile(pan, 4)
    # solda posicoes e atributos iguais
    first, inv = weld(x)
    P = x[first]; T2 = inv[T]
    key = np.c_[np.round(UV / 1e-5), np.repeat(np.arange(4), n) * 1.0, inv[np.tile(np.arange(n), 4)]]
    used = np.unique(A)
    _, fa, ia = np.unique(key[used], axis=0, return_index=True, return_inverse=True)
    rem = np.zeros(4 * n, int); rem[used] = ia.ravel()
    A2 = rem[A]
    ok = drop_small(P, T2)
    names = ["frente", "costas", "manga_l", "manga_r"]
    pc = Piece("camisa", P, T2[ok], A2[ok], UV[used][fa], MU[used][fa], "camisa", names, isl[ok])
    pc.pan = PAN[used][fa]
    pc.sp = sp
    pc.cava = cava
    pc.ytop = ytop
    return pc


def corpo_radial(P, T, y0, y1, zc=-0.02, dy=0.02, n=72, it=2):
    """contorno do tronco (convexo em cada altura) em volta do eixo (0, zc): devolve f(y, azimute) -> raio. 0 = frente"""
    ys = np.arange(y0, y1 + dy * 0.5, dy)
    az = np.linspace(-np.pi, np.pi, n, endpoint=False)
    u, v = np.array([0, 0, 1.0]), np.array([1.0, 0, 0])
    tab = []
    for y in ys:
        c = np.array([0, y, zc])
        q = section(P, T, c, np.array([0, 1.0, 0]), 0.40)
        _, r = hull_profile(q, c, u, v, n)
        tab.append(r)
    tab = np.array(tab)
    for _ in range(it):                             # suaviza na altura e em volta
        t2 = tab.copy(); t2[1:-1] = 0.25 * tab[:-2] + 0.5 * tab[1:-1] + 0.25 * tab[2:]
        tab = 0.25 * np.roll(t2, 1, 1) + 0.5 * t2 + 0.25 * np.roll(t2, -1, 1)
    def f(y, a):
        i = np.clip((np.asarray(y, float) - y0) / dy, 0, len(ys) - 1.001); i0 = i.astype(int); fi = i - i0
        j = (np.asarray(a, float) + np.pi) / (2 * np.pi) * n; j0 = np.floor(j).astype(int); fj = j - j0
        g = lambda ii, jj: tab[ii, jj % n]
        return (g(i0, j0) * (1 - fj) + g(i0, j0 + 1) * fj) * (1 - fi) + (g(i0 + 1, j0) * (1 - fj) + g(i0 + 1, j0 + 1) * fj) * fi
    return f


def recolhe(B, bN, pc, sp, folga=(0.016, 0.022), k=(0.26, 0.50), rel=0.80, frente=None):
    """a sobra de pano atras (que pendia reta das escapulas ate o cinto e virava corcunda quando o tronco se inclina)
    recolhe para junto do corpo. folga: distancia que fica como esta (costas, lados); k: quanto sobra do que passa dela;
    rel: quanto as dobras finas guardam do relevo. frente: (folga, k) para a frente, ou None = nao mexe"""
    zc = -0.02
    y0, y1 = sp["y_belt"] - 0.03, sp["ya"] + 0.06
    f = corpo_radial(bN, B.torso, y0, y1, zc)
    nc = len(B.wP)
    corpo = geo.BVH(bN[:nc], B.wT)
    P = pc.P
    tq = np.zeros(len(P), bool); tq[pc.T[pc.isl < 2]] = True
    mg = np.zeros(len(P), bool); mg[pc.T[pc.isl >= 2]] = True
    az = np.arctan2(P[:, 0], P[:, 2] - zc); r = np.hypot(P[:, 0], P[:, 2] - zc)
    d = r - f(P[:, 1], az)
    a = np.abs(az)
    # costas 1, lados 1 com outra medida, frente 0
    t = sst(1.35, 2.25, a)                          # 77 -> 129 graus
    fo = folga[1] * (1 - t) + folga[0] * t; kk = k[1] * (1 - t) + k[0] * t
    forca = sst(0.85, 1.45, a)
    if frente is not None:
        q = 1 - forca
        fo = fo * (1 - q) + frente[0] * q; kk = kk * (1 - q) + frente[1] * q; forca = np.ones(len(P))
    import assar
    n = len(P)
    dl = assar.smooth_v(np.where(tq & ~mg, np.clip(d, -0.01, 0.16), np.clip(d, -0.01, 0.05)), pc.T, 24, n)
    g = np.where(dl > fo, fo + (dl - fo) * kk, dl)
    novo = g + (d - dl) * rel
    env = forca * sst(sp["y_belt"] - 0.025, sp["y_belt"] + 0.012, P[:, 1]) * sst(sp["ya"] + 0.055, sp["ya"] - 0.045, P[:, 1])
    dd = np.where(tq, np.minimum(novo - d, 0.0), 0.0) * env
    dd = np.where(mg, 0.0, dd)
    # some aos poucos perto da cava, para a manga nao ganhar degrau
    e = gm.edges(pc.T)
    w = np.where(mg, 0.0, 1.0)
    for _ in range(7):
        m = w.copy(); np.minimum.at(m, e[:, 0], w[e[:, 1]] + 1 / 7.0); np.minimum.at(m, e[:, 1], w[e[:, 0]] + 1 / 7.0); w = np.minimum(w, m)
        w = np.where(mg, 0.0, w)
    # nunca chega mais perto do corpo (ombro e braco incluidos) do que a folga
    db, _, _ = corpo.signed(P, 0.30)
    lim = np.maximum(db - np.minimum(fo, 0.012), 0.0)
    dd = np.maximum(dd * w, -lim)
    for _ in range(3):
        dd = np.maximum(assar.smooth_v(dd, pc.T, 4, n), -lim) * (w > 0)
    s = np.maximum(r + dd, 0.02) / np.maximum(r, 1e-6)
    pc.P = np.c_[P[:, 0] * s, P[:, 1], zc + (P[:, 2] - zc) * s]
    pc.N = geo.vnormals(pc.P, pc.T)
    return pc


def desdobra_punho(B, bN, pc, sp, ilha, R, comp=0.105, lim=0.12, it=12, volta=8):
    """o pano que embola na boca da manga nao passa mais por cima de si mesmo (o avesso aparecia logo acima do punho)"""
    import assar
    nc = len(B.wP)
    corpo = geo.BVH(bN[:nc], B.wT)
    n = len(pc.P)
    mu = np.zeros(n); mu[pc.T.ravel()] = np.abs(pc.mu[pc.A.ravel(), 0])
    m = np.zeros(n, bool); m[pc.T[pc.isl == ilha]] = True
    reg = m & (mu > sp["xe"] - comp)
    T = pc.T[pc.isl == ilha]
    ed = np.sort(np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), axis=1)
    u, c = np.unique(ed, axis=0, return_counts=True)
    preso = np.zeros(n, bool); preso[np.unique(u[c == 1])] = True
    e = gm.edges(pc.T)
    for _ in range(it):
        N = geo.vnormals(pc.P, pc.T)
        tri, bc, d = corpo.closest(pc.P)
        o = pc.P - corpo.point(tri, bc)
        o = nrmz(o) * np.sign((o * corpo.fn[tri]).sum(1))[:, None]
        # avesso para fora, ou pano que volta para tras ao longo do braco
        ruim = reg & ((N * o).sum(1) < lim)
        if ruim.sum() < 3:
            break
        w = ruim.astype(float)
        for _ in range(5):
            q = w.copy(); np.maximum.at(q, e[:, 0], w[e[:, 1]]); np.maximum.at(q, e[:, 1], w[e[:, 0]]); w = q
        w = assar.smooth_v(w, pc.T, 4, n) * reg * ~preso
        for _ in range(volta):
            pc.P = pc.P + (assar.smooth_v(pc.P, pc.T, 1, n) - pc.P) * w[:, None]
    pc.N = geo.vnormals(pc.P, pc.T)
    return pc


def desdobra(B, bN, pc, sp, lim=0.10, it=9, volta=10):
    """alisa as dobras que passam por cima de si mesmas em volta da axila: quando o braco mexe, a malha reduzida mostrava o
    avesso delas (furos pretos)"""
    import assar
    nc = len(B.wP)
    corpo = geo.BVH(bN[:nc], B.wT)
    n = len(pc.P)
    mu = np.zeros((n, 2)); mu[pc.T.ravel()] = pc.mu[pc.A.ravel()]
    reg = (pc.P[:, 1] > sp["y_belt"] + 0.055) & (np.abs(mu[:, 0]) > sp["W"] * 0.45) & (np.abs(mu[:, 0]) < sp["W"] + 0.09)
    e = gm.edges(pc.T)
    for _ in range(it):
        N = geo.vnormals(pc.P, pc.T)
        tri, bc, d = corpo.closest(pc.P)
        o = pc.P - corpo.point(tri, bc)
        o = nrmz(o) * np.sign((o * corpo.fn[tri]).sum(1))[:, None]
        ruim = reg & ((N * o).sum(1) < lim)
        if ruim.sum() < 3:
            break
        w = ruim.astype(float)
        for _ in range(4):
            m = w.copy(); np.maximum.at(m, e[:, 0], w[e[:, 1]]); np.maximum.at(m, e[:, 1], w[e[:, 0]]); w = m
        w = assar.smooth_v(w, pc.T, 4, n) * reg
        for _ in range(volta):
            pc.P = pc.P + (assar.smooth_v(pc.P, pc.T, 1, n) - pc.P) * 2 * 0.5 * w[:, None]
    pc.N = geo.vnormals(pc.P, pc.T)
    return pc


# ---------------------------------------------------------------- calca

def pants_piece(r, mirror=True, junta=0.0045):
    """junta: o que esta a menos disto do meio e soldado com o outro lado (meia peca simulada: so a costura do meio, que fica em x = 0)"""
    cl, sp = r["cl"], r["sp"]
    x = merge_seams(cl.x, cl.S)
    nm = [a[0] for a in cl.names]
    keep = np.array([k[0] == "l" for k in nm])[cl.pan]
    uv, pan = cl.uv, cl.pan
    prof = np.asarray(sp["prof"], float)
    # borda de fora do molde (dobra da ilha)
    fora = cl.lines["lf:fora"]; q = uv[fora]
    o = np.argsort(q[:, 1])
    xo = lambda y: np.interp(y, q[o, 1], q[o, 0])
    out_T, out_P, out_A, out_UV, out_MU, out_I, out_S = [], [], [], [], [], [], []
    sides = ("l",) if mirror else ("l", "r")
    offp = offa = 0
    for si, sd in enumerate(sides):
        sel = np.isin(pan, [i for i, k in enumerate(nm) if k[0] == sd])
        t = cl.T[sel[cl.T].all(1)]
        bk = np.isin(pan, [i for i, k in enumerate(nm) if k == sd + "k"])
        v = xo(uv[:, 1]) - uv[:, 0]
        UV = np.c_[np.where(bk, -v, v), uv[:, 1]]
        used = np.unique(t)
        first, inv = weld(x[used])
        rp = np.zeros(len(x), int); rp[used] = inv
        P = x[used][first]
        key = np.round(np.c_[UV[used], P[inv]], 5)
        _, fa, ia = np.unique(key, axis=0, return_index=True, return_inverse=True)
        ra = np.zeros(len(x), int); ra[used] = ia.ravel()
        T2, A2 = rp[t], ra[t]
        ok = drop_small(P, T2)
        T2, A2 = T2[ok], A2[ok]
        out_P.append(P); out_T.append(T2 + offp); out_A.append(A2 + offa); out_UV.append(UV[used][fa]); out_MU.append(np.c_[UV[used][fa][:, 0], UV[used][fa][:, 1]])
        out_I.append(np.full(len(T2), si)); offp += len(P); offa += len(UV[used][fa])
        out_S.append(np.full(len(T2), 1 if sd == "l" else -1))
        if mirror:
            Pm = P * np.array([-1, 1.0, 1.0])
            c = np.abs(P[:, 0]) < 0.004
            out_P.append(Pm); out_T.append(T2[:, [0, 2, 1]] + offp); out_A.append(A2[:, [0, 2, 1]] + offa - len(UV[used][fa]))
            out_I.append(np.full(len(T2), si)); offp += len(Pm)
            out_S.append(np.full(len(T2), -1))
    P = np.vstack(out_P); T = np.vstack(out_T)
    # solda a costura do meio
    P[np.abs(P[:, 0]) < junta, 0] = 0.0
    first, inv = weld(P, 1e-4)
    P2, T = P[first], inv[T]
    A = np.vstack(out_A)
    ok = drop_small(P2, T)
    pc = Piece("calca", P2, T[ok], A[ok], np.vstack(out_UV), np.vstack(out_MU), "calca", ["perna"] if mirror else ["perna_l", "perna_r"],
               np.concatenate(out_I)[ok])
    pc.side = np.concatenate(out_S)[ok]
    pc.sp = sp
    return pc


# ---------------------------------------------------------------- botas (pacote de Quaternius)

def subdivide(pc, sel=None):
    """1 -> 4 (pontos medios) em posicao, atributo, normal e pesos"""
    P, T, A = pc.P, pc.T, pc.A
    def mids(I, n):
        e = np.sort(np.vstack([I[:, [0, 1]], I[:, [1, 2]], I[:, [2, 0]]]), axis=1)
        ue, inv = np.unique(e, axis=0, return_inverse=True)
        return ue, n + inv.ravel()
    m = len(T)
    ue, mt_ = mids(T, len(P)); ua, ma = mids(A, len(pc.uv))
    av = lambda a, u: np.concatenate([a, (a[u[:, 0]] + a[u[:, 1]]) / 2])
    pc.P = av(P, ue); pc.N = nrmz(av(pc.N, ue))
    if pc.W is not None:
        pc.W = av(pc.W, ue)
    pc.uv = av(pc.uv, ua); pc.mu = av(pc.mu, ua)
    f = lambda I, M: np.vstack([np.c_[I[:, 0], M[:m], M[2 * m:]], np.c_[M[:m], I[:, 1], M[m:2 * m]], np.c_[M[2 * m:], M[m:2 * m], I[:, 2]], np.c_[M[:m], M[m:2 * m], M[2 * m:]]])
    pc.T, pc.A = f(T, mt_), f(A, ma)
    pc.isl = np.tile(pc.isl, 4)
    if hasattr(pc, "side"):
        pc.side = np.tile(pc.side, 4)
    return pc


def boots_piece(B, key, style="alta"):
    """botas do pacote. alta: cano dobrado (cacador); mole: sem a dobra, enrugada (la); media: como a mole, ate o meio da canela; baixa: so o pe e o
    tornozelo; sapato: so o pe"""
    name, mat, d = pl.part(B.sk, ("Male" if key == "m" else "Female") + "_Peasant_Feet.gltf")[0]
    P, T, UV, N = d["P"], d["T"], d["UV"], d["N"]
    m = P[T][:, :, 0].mean(1) > 0
    T = T[m]
    k = np.round(np.c_[P, UV], 5)
    _, f, inv = np.unique(k, axis=0, return_index=True, return_inverse=True)
    inv = inv.ravel()
    Ta = inv[T]
    n = len(f)
    e = np.vstack([Ta[:, [0, 1]], Ta[:, [1, 2]]])
    nc, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(n, n)), directed=False)
    Pu, Uu, Nu = P[f], UV[f], N[f]
    tl = lab[Ta[:, 0]]
    names, isl, uvm = [], np.zeros(len(Ta), int) - 1, np.zeros_like(Uu)
    order = sorted(np.unique(tl), key=lambda c: -(tl == c).sum())
    part = {}
    for c in order:
        t = Ta[tl == c]
        a3 = np.linalg.norm(np.cross(Pu[t[:, 1]] - Pu[t[:, 0]], Pu[t[:, 2]] - Pu[t[:, 0]]), axis=1).sum()
        e1, e2 = Uu[t[:, 1]] - Uu[t[:, 0]], Uu[t[:, 2]] - Uu[t[:, 0]]
        s = np.sqrt(np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]).sum() / a3)      # uv por metro
        q = np.unique(t)
        uvm[q] = Uu[q] / s
        y0, y1 = Pu[q, 1].min(), Pu[q, 1].max()
        nmz = "sola" if y1 < 0.03 else "canhao" if (y0 > 0.32 and len(t) > 100) else "cano" if len(t) > 350 else "presilha" if (y0 > 0.17 and len(t) < 60) else "pe"
        while nmz in names:
            nmz += "_"
        isl[tl == c] = len(names); names.append(nmz)
        part[nmz] = q
    ok = isl >= 0
    Ta, isl = Ta[ok], isl[ok]
    first, iv = weld(Pu)
    Pw = Pu[first]; Tw = iv[Ta]
    # normais do artista, por posicao (media)
    Nw = np.zeros_like(Pw); np.add.at(Nw, iv, Nu)
    Nw /= np.maximum(np.linalg.norm(Nw, axis=1, keepdims=True), 1e-9)
    # espelha
    npv = len(Pw)
    P2 = np.vstack([Pw, Pw * np.array([-1, 1, 1.0])]); N2 = np.vstack([Nw, Nw * np.array([-1, 1, 1.0])])
    T2 = np.vstack([Tw, Tw[:, [0, 2, 1]] + npv]); A2 = np.vstack([Ta, Ta[:, [0, 2, 1]]])
    pc = Piece("botas", P2, T2, A2, uvm, Uu, "botas", names, np.r_[isl, isl], N=N2)
    # pesos do proprio pacote (4 ossos), por posicao; o lado direito troca _l por _r
    nb = len(B.sk.names)
    Wd = np.zeros((npv, nb)); src = f[first]
    np.add.at(Wd, (np.repeat(np.arange(npv), 4), d["J"][src].ravel()), d["W"][src].ravel())
    mir = np.array([B.sk.idx.get(nm[:-2] + "_r", i) if nm.endswith("_l") else i for i, nm in enumerate(B.sk.names)])
    Wr = np.zeros_like(Wd); np.add.at(Wr.T, mir, Wd.T)
    pc.W = np.vstack([Wd, Wr])
    pc.side = np.r_[np.ones(len(Tw), int), -np.ones(len(Tw), int)]
    drop = [i for i, nm in enumerate(names) if (style != "alta" and nm.startswith("canhao")) or (style in ("baixa", "sapato") and nm.startswith("presilha")) or (style == "sapato" and (nm == "cano" or nm.startswith("pe_")))]
    def keep(k):
        pc.T, pc.A, pc.isl, pc.side = pc.T[k], pc.A[k], pc.isl[k], pc.side[k]
    keep(~np.isin(pc.isl, drop))
    if style == "alta":                             # dobra um pouco mais larga e comprida, como na referencia
        ids = np.unique(pc.T[np.isin(pc.isl, [i for i, nm in enumerate(names) if nm.startswith("canhao")])])
        y = pc.P[ids, 1]; top = y.max()
        q = np.clip((top - y) / (top - y.min()), 0, 1)
        cx = np.where(pc.P[ids, 0] > 0, 0.1175, -0.1175)
        k = 1 + 0.10 * q
        pc.P[ids, 0] = cx + (pc.P[ids, 0] - cx) * k
        pc.P[ids, 2] = -0.058 + (pc.P[ids, 2] + 0.058) * k
        pc.P[ids, 1] = top - (top - y) * 1.14
    cut = {"mole": 0.372, "media": 0.330, "baixa": 0.160, "sapato": 0.092}.get(style)
    if cut:
        a = pc.P[pc.T][:, :, 1]
        # corte reto do cano (por vertice de canto: desfaz a solda, corta e solda de novo)
        nT = len(pc.T)
        x = pc.P[pc.T].reshape(-1, 3); uvv = pc.uv[pc.A].reshape(-1, 2); mu = pc.mu[pc.A].reshape(-1, 2)
        nn = pc.N[pc.T].reshape(-1, 3); ww = pc.W[pc.T].reshape(-1, nb)
        lab = np.repeat(np.c_[pc.isl, pc.side], 3, 0).astype(float)
        t = np.arange(3 * nT).reshape(-1, 3)
        x, t, (uvv, mu, nn, ww, lab) = cut_mesh(x, t, [uvv, mu, nn, ww, lab], x[:, 1] - cut)
        k = x[t][:, :, 1].mean(1) < cut
        t = t[k]
        fi, iv = weld(x)
        pc.P, pc.N, pc.W = x[fi], nrmz(nn[fi]), ww[fi]
        pc.T = iv[t]
        kk = np.round(np.c_[uvv, lab[:, :1]], 6)
        _, fa, ia = np.unique(kk, axis=0, return_index=True, return_inverse=True)
        pc.uv, pc.mu, pc.A = uvv[fa], mu[fa], ia.ravel()[t]
        l = np.round(lab[t[:, 0]]).astype(int)
        pc.isl, pc.side = l[:, 0], l[:, 1]
        ok = drop_small(pc.P, pc.T); keep(ok)
        pc.cut = cut
    if style in ("mole", "media"):                             # couro mole: rugas em volta do tornozelo e do cano
        for _ in range(2):
            subdivide(pc)
        y = pc.P[:, 1]
        cx = np.where(pc.P[:, 0] > 0, 0.1175, -0.1175)
        dx, dz = (pc.P[:, 0] - cx) * np.sign(cx), pc.P[:, 2] + 0.058
        th = np.arctan2(dx, dz)
        env = sst(0.075, 0.12, y) * sst(cut, cut - 0.042, y)
        w1 = np.sin(y / 0.043 * 2 * np.pi + 1.5 * np.sin(th + 0.6) + 0.9 * np.sin(2 * th))
        w2 = np.sin(y / 0.027 * 2 * np.pi + 2.2 * np.sin(th - 1.0))
        rug = env * (0.0066 * np.sign(w1) * np.abs(w1) ** 0.8 * (0.55 + 0.45 * np.cos(th * 1.5 + 0.4)) + 0.0018 * w2 + 0.0030)
        r = np.hypot(dx, dz)
        pc.P[:, 0] += np.sign(cx) * dx / np.maximum(r, 1e-6) * rug
        pc.P[:, 2] += dz / np.maximum(r, 1e-6) * rug
        pc.N = nrmz(0.35 * pc.N + 0.65 * geo.vnormals(pc.P, pc.T))
    pc.npv = None
    return pc


def boot_rim(botas, B, y, name="borda", h=0.012, th=0.004, n=20):
    """borda (espessura do couro) na boca do cano cortado"""
    out = []
    for sg in (1, -1):
        sel = (np.sign(botas.P[botas.T][:, :, 0].mean(1)) == sg)
        c = np.array([0.1175 * sg, y - 0.004, -0.058])
        R = Ring(botas.P, botas.T[sel], c, (0, 1, 0), pad=0.0)
        ang = np.arange(n) / n * 2 * np.pi - np.pi
        r0 = R.rad(ang)
        prof = [(-h, 0.0008), (-h * 0.8, 0.0026), (0.0, 0.0030), (0.005, 0.0012), (0.004, -th), (-0.030, -th - 0.002)]
        G = np.array([R.point(np.full(n, a), r0 + d, ang) for a, d in prof])
        rad = np.outer(np.cos(ang), R.u) + np.outer(np.sin(ang), R.v)
        O = np.array([rad, rad, nrmz(rad + R.n * 0.5), nrmz(R.n + rad * 0.1), nrmz(-rad + R.n * 0.5), -rad])
        per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([G[1], G[1][:1]]), axis=0), axis=1))]
        dl = np.r_[0, np.cumsum(np.hypot(np.diff([p[0] for p in prof]), np.diff([p[1] for p in prof])))]
        g = grid(name + ("l" if sg > 0 else "r"), G, np.stack([np.tile(per, (len(prof), 1)), np.tile(dl[:, None], (1, n + 1))], -1), O, "borda", closed=True, dens=0.7)
        g.N = O.reshape(-1, 3)
        g.dl = dl
        out.append(g)
    return out


# ======================================================================
#  pecas de couro, metal e tecido montadas por cima
# ======================================================================

def nrmz(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def grid(name, Pts, UV, out, mat, closed=False, island=None, flags=0, dens=1.0, mu=None, two=False, smooth=True):
    """malha de grade (linhas, colunas, 3); out (l,c,3) = lado de fora. closed: a ultima coluna liga na primeira
    (UV precisa ter uma coluna a mais, a da costura)"""
    R, C = Pts.shape[:2]
    P = Pts.reshape(-1, 3)
    pid = np.arange(R * C).reshape(R, C)
    if closed:
        pid = np.c_[pid, pid[:, :1]]
    CC = pid.shape[1]
    aid = np.arange(R * CC).reshape(R, CC)
    T, A = [], []
    for i in range(R - 1):
        for j in range(CC - 1):
            q = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                T.append([pid[q[k]] for k in tri]); A.append([aid[q[k]] for k in tri])
    T, A = np.array(T), np.array(A)
    O = np.asarray(out, float).reshape(-1, 3)
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    bad = (fn * O[T].mean(1)).sum(1) < 0
    T[bad] = T[bad][:, [0, 2, 1]]; A[bad] = A[bad][:, [0, 2, 1]]
    ok = drop_small(P, T)
    uv = np.asarray(UV, float).reshape(-1, 2)
    pc = Piece(name, P, T[ok], A[ok], uv, uv if mu is None else np.asarray(mu, float).reshape(-1, 2), mat, [island or name],
               flags=flags, dens=dens, two=two)
    return pc


class Surf:
    """superficie das roupas ja prontas (sem mangas nem bracos), para apoiar cinto, bolsa, alca..."""

    def __init__(self, parts):
        P, T, off = [], [], 0
        for p, t in parts:
            P.append(p); T.append(t + off); off += len(p)
        self.P, self.T = np.vstack(P), np.vstack(T)
        self.b = geo.BVH(self.P, self.T)
        self.N = geo.vnormals(self.P, self.T)

    def cast(self, O, D, tmax=2.0):
        O = np.atleast_2d(np.asarray(O, float)); D = np.broadcast_to(np.asarray(D, float), O.shape)
        tri, t, uv = self.b.rays(O, D, 0.0, tmax)
        p = O + D * t[:, None]
        n = np.where(tri[:, None] >= 0, self.b.fn[np.maximum(tri, 0)], 0)
        return tri >= 0, p, n

    def radial(self, phi, y, c=(0, 0, 0), r0=0.45):
        """raio de fora no angulo phi (0 = frente, +pi/2 = esquerda) e altura y"""
        phi, y = np.broadcast_arrays(np.asarray(phi, float), np.asarray(y, float))
        d = np.stack([np.sin(phi), np.zeros_like(phi), np.cos(phi)], -1).reshape(-1, 3)
        o = np.array([c[0], 0, c[2]]) + np.c_[np.zeros(phi.size), y.ravel(), np.zeros(phi.size)] + d * r0
        hit, p, n = self.cast(o, -d, r0)
        r = np.where(hit, np.linalg.norm((p - np.array([c[0], 0, c[2]]))[:, [0, 2]], axis=1), np.nan)
        return r.reshape(phi.shape)


def band(name, R, r, a0, a1, th, segs, mat, t0=0.0, t1=2 * np.pi, dens=1.0, lip=True, bulge=0.0012, rows=2, two=False, fundo=0.0):
    """cinta em volta de um aro: R (Ring), r (funcao angulo -> raio de dentro), altura a0..a1, espessura th.
    Angulo t do aro. Devolve Piece com uv = (comprimento, altura)."""
    closed = abs((t1 - t0) - 2 * np.pi) < 1e-6
    n = segs + (0 if closed else 1)
    t = t0 + (t1 - t0) * np.arange(n) / segs
    ri = r(t)
    full = np.r_[t, t[:1] + 2 * np.pi] if closed else t
    pc = R.point(np.zeros(len(full)), np.r_[ri, ri[:1]] if closed else ri, full)
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pc, axis=0), axis=1))]
    prof = []                                       # (altura, dr, normal axial, normal radial, v)
    hs = np.linspace(a0, a1, rows)
    if lip:
        prof.append((a0, -fundo, -1.0, 0.1, a0 - th))
    for k, a in enumerate(hs):
        e = 2 * (a - a0) / (a1 - a0) - 1
        prof.append((a, th + bulge * (1 - e * e), 0.45 * e ** 3, 1.0, a))
    if lip:
        prof.append((a1, -fundo, 1.0, 0.1, a1 + th))
    Pts, Out, UV = [], [], []
    rad = np.outer(np.cos(t), R.u) + np.outer(np.sin(t), R.v)
    for a, dr, na, nr, v in prof:
        Pts.append(R.point(np.full(n, a), ri + dr, t))
        Out.append(nrmz(rad * nr + R.n * na))
        UV.append(np.c_[s, np.full(len(s), v)])
    g = grid(name, np.array(Pts), np.array(UV), np.array(Out), mat, closed=closed, dens=dens, two=two)
    g.N = np.array(Out).reshape(-1, 3)
    return g


def buckle_low(name, o, tan, up, nrm, w, hgt, bar, depth, color, flags=32):
    """fivela pequena: moldura de 4 lados (frente + borda de fora), 16 triangulos"""
    tan, up, nrm = nrmz(tan), nrmz(up), nrmz(nrm)
    q = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    R = lambda a, b, z: np.array([o + tan * (x * a) + up * (y * b) + nrm * z for x, y in q])
    P = np.vstack([R(w / 2, hgt / 2, 0.0), R(w / 2 - 0.0006, hgt / 2 - 0.0006, depth), R(w / 2 - bar, hgt / 2 - bar, depth)])
    T = []
    for r in range(2):
        for i in range(4):
            j = (i + 1) % 4
            T += [[r * 4 + i, r * 4 + j, (r + 1) * 4 + j], [r * 4 + i, (r + 1) * 4 + j, (r + 1) * 4 + i]]
    T = np.array(T)
    c = P - o
    pn = nrmz(c - np.outer(c @ nrm, nrm))
    N = np.vstack([pn[:4], nrmz(nrm + 0.7 * pn[4:8]), nrmz(nrm - 0.5 * pn[8:])])
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    bad = (fn * N[T].mean(1)).sum(1) < 0
    T[bad] = T[bad][:, [0, 2, 1]]
    return Piece(name, P, T, mat="metal", flags=flags, col=np.tile(np.array(color, float), (len(P), 1)), N=N)


def buckle_piece(name, o, tan, up, nrm, w, hgt, bar, depth, color, flags=32, prong=True, seg=0):
    """fivela: moldura chanfrada (metal) + pino"""
    tan, up, nrm = nrmz(tan), nrmz(up), nrmz(nrm)
    def rect(hw, hh, off):
        ch = 0.32 * min(hw, hh)
        q = [(-hw + ch, -hh), (hw - ch, -hh), (hw, -hh + ch), (hw, hh - ch), (hw - ch, hh), (-hw + ch, hh), (-hw, hh - ch), (-hw, -hh + ch)]
        return np.array([o + tan * a + up * b + nrm * off for a, b in q])
    n = 8
    O0, O1 = rect(w / 2, hgt / 2, 0.0), rect(w / 2 - 0.0012, hgt / 2 - 0.0012, depth)
    I1, I0 = rect(w / 2 - bar + 0.0008, hgt / 2 - bar + 0.0008, depth), rect(w / 2 - bar, hgt / 2 - bar, 0.0)
    P = np.vstack([O0, O1, I1, I0])
    T = []
    for r in range(3):
        for i in range(n):
            j = (i + 1) % n
            T += [[r * n + i, r * n + j, (r + 1) * n + j], [r * n + i, (r + 1) * n + j, (r + 1) * n + i]]
    if prong:
        k = len(P)
        a, b = -(w / 2 - bar * 0.3), w / 2 - bar * 0.2
        P = np.vstack([P, [o + tan * a - up * bar * 0.32 + nrm * depth, o + tan * b - up * bar * 0.28 + nrm * (depth + 0.0012),
                           o + tan * b + up * bar * 0.28 + nrm * (depth + 0.0012), o + tan * a + up * bar * 0.32 + nrm * depth]])
        T += [[k, k + 1, k + 2], [k, k + 2, k + 3]]
    T = np.array(T)
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    c = P[T].mean(1) - o
    pl_ = c - np.outer(c @ nrm, nrm)
    want = np.zeros_like(c)
    ring = np.repeat(np.arange(3), 2 * n)
    want[:6 * n][ring == 0] = pl_[:6 * n][ring == 0] + nrm * 1e-4
    want[:6 * n][ring == 1] = nrm
    want[:6 * n][ring == 2] = -pl_[:6 * n][ring == 2] + nrm * 1e-4
    want[6 * n:] = nrm
    bad = (fn * want).sum(1) < 0
    T[bad] = T[bad][:, [0, 2, 1]]
    N = np.zeros_like(P)
    pc = P - o; pp = nrmz(pc - np.outer(pc @ nrm, nrm))
    N[:n] = pp[:n]; N[n:2 * n] = nrmz(nrm + pp[n:2 * n] * 0.8); N[2 * n:3 * n] = nrmz(nrm - pp[2 * n:3 * n] * 0.8); N[3 * n:4 * n] = -pp[3 * n:4 * n]
    N[4 * n:] = nrm
    return Piece(name, P, T, mat="metal", flags=flags, col=np.tile(np.array(color, float), (len(P), 1)), N=N)


def smooth_loop(p, it=6, closed=True):
    p = p.copy()
    for _ in range(it):
        if closed:
            p = 0.25 * np.roll(p, 1, 0) + 0.5 * p + 0.25 * np.roll(p, -1, 0)
        else:
            q = p.copy()
            q[1:-1] = 0.25 * p[:-2] + 0.5 * p[1:-1] + 0.25 * p[2:]
            p = q
    return p


def resample3(p, n):
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    s = np.linspace(0, d[-1], n)
    return np.stack([np.interp(s, d, p[:, i]) for i in range(3)], -1), d[-1]


def neck_curve(r, x=None):
    """borda do decote da camisa: do lado direito da fenda (x > 0), por tras, ate o lado esquerdo (x < 0)"""
    cl = r["cl"]
    x = merge_seams(cl.x, cl.S) if x is None else x
    a = cl.lines["f:neck_r"]; b = cl.lines["k:neck"][::-1]; c = cl.lines["f:neck_l"]
    return np.vstack([x[a], x[b][1:], x[c][1:]])


def slit_curves(r):
    cl = r["cl"]
    x = merge_seams(cl.x, cl.S)
    R = x[cl.lines["f:slit_r"]][::-1]       # de cima para baixo, x > 0
    L = x[cl.lines["f:slit_l"]]
    if R[0, 1] < R[-1, 1]:
        R = R[::-1]
    if L[0, 1] < L[-1, 1]:
        L = L[::-1]
    return R, L


def pat2xyz(r, pts, panel=0, x=None):
    """pontos do molde (x, y) do pano panel -> posicao 3D e normal na camisa simulada"""
    cl = r["cl"]
    x = merge_seams(cl.x, cl.S) if x is None else x
    sel = (cl.pan[cl.T] == panel).all(1)
    T = cl.T[sel]
    b = geo.BVH(np.c_[cl.uv, np.zeros(len(cl.uv))], T)
    pts = np.atleast_2d(np.asarray(pts, float))
    tri, bc, d = b.closest(np.c_[pts, np.zeros(len(pts))])
    N = geo.vnormals(x, cl.T)
    p = (x[T[tri]] * bc[:, :, None]).sum(1)
    n = nrmz((N[T[tri]] * bc[:, :, None]).sum(1))
    return p, n


def tube(name, path, rad, col=None, sides=3, mat="cordao", nrm0=None, cap=True):
    """cordao fino (prisma) ao longo de path; cor por vertice (sem textura)"""
    path = np.asarray(path, float)
    n = len(path)
    t = nrmz(np.gradient(path, axis=0))
    ref = np.array([0, 0, 1.0]) if nrm0 is None else np.asarray(nrm0, float)
    u = nrmz(np.cross(t, np.broadcast_to(ref, t.shape)))
    v = np.cross(u, t)
    ang = np.arange(sides) / sides * 2 * np.pi + np.pi / 2
    P, N = [], []
    r = np.broadcast_to(np.asarray(rad, float), (n,))
    for i in range(n):
        d = np.outer(np.cos(ang), u[i]) + np.outer(np.sin(ang), v[i])
        P.append(path[i] + d * r[i]); N.append(d)
    P, N = np.vstack(P), np.vstack(N)
    T = []
    for i in range(n - 1):
        for j in range(sides):
            a, b, c, d = i * sides + j, i * sides + (j + 1) % sides, (i + 1) * sides + (j + 1) % sides, (i + 1) * sides + j
            T += [[a, b, c], [a, c, d]]
    T = np.array(T)
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    bad = (fn * N[T].mean(1)).sum(1) < 0
    T[bad] = T[bad][:, [0, 2, 1]]
    return Piece(name, P, T, mat=mat, col=np.tile(np.asarray(col, float), (len(P), 1)), N=N)


def join(name, pcs):
    """junta pecas sem textura (cor por vertice)"""
    P, T, N, C, off = [], [], [], [], 0
    for p in pcs:
        P.append(p.P); T.append(p.T + off); N.append(p.N); C.append(p.col); off += len(p.P)
    o = Piece(name, np.vstack(P), np.vstack(T), mat=pcs[0].mat, col=np.vstack(C), N=np.vstack(N), flags=pcs[0].flags)
    return o


# ---------------------------------------------------------------- gola, cordoes, punhos

def collar(r, body, bodyT, kind="virada", H=0.030, fall=0.048, tip=0.018, n=56, th=0.0035, extra=()):
    """gola virada: um pano proprio, preso no decote, dobrado para fora e assentado nos ombros pela simulacao"""
    x = merge_seams(r["cl"].x, r["cl"].S)
    c0 = neck_curve(r, x)
    c, L = resample3(c0, n)
    c = smooth_loop(c, 3, closed=False)
    ctr = c.mean(0)
    o = c - ctr; o[:, 1] = 0; o = nrmz(o)
    up = np.array([0, 1.0, 0])
    s = np.linspace(0, L, n)
    e = np.minimum(s, L - s)                       # distancia ate a ponta da frente
    pt = sst(0.075, 0.0, e)
    if kind == "virada":
        hs = np.linspace(0, H, 5)
        rows, outs, vs = [], [], []
        for h in hs:
            rows.append(c + up * h + o * (0.10 * h)); outs.append(-o); vs.append(h)
        rho = 0.0045
        top = rows[-1]
        for a in (0.6, 1.4, 2.3):
            rows.append(top + o * (rho * (1 - np.cos(a))) + up * (rho * np.sin(a))); outs.append(nrmz(up * np.sin(a) - o * np.cos(a))); vs.append(H + rho * a)
        base = rows[-1]
        fl = fall + tip * pt
        dn = nrmz(o * 0.62 - up * 0.78)
        for k in range(1, 9):
            rows.append(base + dn * (fl * k / 8)[:, None]); outs.append(nrmz(o * 0.78 + up * 0.62)); vs.append(H + rho * 2.3 + k / 8 * 1.0)
        G = np.array(rows); O = np.array(outs)
        R = len(rows)
        P = G.reshape(-1, 3)
        idx = np.arange(R * n).reshape(R, n)
        T = []
        for i in range(R - 1):
            for j in range(n - 1):
                a, b_, c_, d = idx[i, j], idx[i, j + 1], idx[i + 1, j + 1], idx[i + 1, j]
                T += [[a, b_, c_], [a, c_, d]] if (i + j) % 2 else [[a, b_, d], [b_, c_, d]]
        T = np.array(T)
        E = gm.edges(T); Bp = gm.bend_pairs(T)
        # descanso: a propria forma, com a barra de fora um pouco mais comprida (assenta nos ombros)
        l0 = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1) * 1.0
        b0 = np.linalg.norm(P[Bp[:, 0]] - P[Bp[:, 1]], axis=1)
        w = np.ones(len(P)); w[idx[0]] = 0; w[idx[1]] = 0
        cx = r["cl"]
        sm = x[cx.T]
        near = np.abs(sm[:, :, 0]).max(1) < 0.24
        cT = np.vstack([bodyT, cx.T[near] + len(body)])
        cP = np.vstack([body, x])
        for q in extra:                             # alca por baixo da gola
            cT = np.vstack([cT, q.T + len(cP)]); cP = np.vstack([cP, q.P])
        rng = np.random.RandomState(1)
        p1, p2 = rng.permutation(len(E)), rng.permutation(len(Bp))
        X, V = geo.cloth(P, np.zeros_like(P), w, E[p1], l0[p1], np.full(len(E), 2e-8), Bp[p2], b0[p2], np.full(len(Bp), 6e-6),
                         np.zeros((0, 2), int), np.zeros(0), np.zeros(0), 0.0, np.repeat(cP[None], 61, 0), cT, th, 0.4,
                         np.c_[P, ][:, :] * 1.0, 0.0, sub=20, gravity=9.8, damp=5.0)
        G = X.reshape(R, n, 3).astype(float)
        G[0] -= up * 0.004 - o * 0.001            # raiz por baixo da borda da camisa
        # onde a alca levanta a gola o pe dela deita para fora e furava a aba: ele passa por baixo, com folga
        for j in range(n):
            d_ = (G[:, j] - ctr) @ o[j]
            t_ = int(np.argmax(G[:9, j, 1]))              # a dobra: dali para fora e a aba
            la, ly = np.maximum.accumulate(d_[t_:]), G[t_:, j, 1]
            for i in range(t_):
                if d_[i] > la[0] + 0.001:
                    G[i, j, 1] = min(G[i, j, 1], np.interp(d_[i], la, ly) - 0.005)
    dl = np.zeros((R, n))
    dl[1:] = np.cumsum(np.linalg.norm(np.diff(G, axis=0), axis=2), axis=0)
    UV = np.stack([np.tile(s, (R, 1)), dl], -1)
    pc = grid("gola", G, UV, O, "gola", two=True, dens=1.05)
    # normais: do lado que aparece
    N = geo.vnormals(pc.P, pc.T)
    pc.N = N
    pc.edge = (R - 1, dl, s, L)
    return pc


def band_collar(r, H=0.028, n=50, th=0.004, lean=0.10, inset=0.0, up_=0.0, name="gola", open_=0.05):
    """gola padre: faixa em pe com espessura"""
    x = merge_seams(r["cl"].x, r["cl"].S)
    c, L = resample3(neck_curve(r, x), n)
    c = smooth_loop(c, 5, closed=False)
    ctr = c.mean(0)
    o = c - ctr; o[:, 1] = 0; o = nrmz(o)
    up = np.array([0, 1.0, 0])
    c = c - o * inset + up * up_
    s = np.linspace(0, L, n)
    e = np.minimum(s, L - s)
    h = H * (0.72 + 0.28 * sst(0.0, open_, e))
    prof = [(-0.50, 0.0070, 1.0, 0.1), (0.05, 0.0026, 1.0, 0.1), (0.85, 0.0024, 1.0, 0.35), (1.0, 0.0002, 0.35, 1.0), (0.97, -th, -0.7, 0.8), (0.35, -th - 0.0005, -1.0, 0.1), (-0.05, -th, -1.0, 0.0)]
    G, O = [], []
    for k, off, no, nu in prof:
        G.append(c + up * (h * k)[:, None] - o * (lean * h * k)[:, None] + o * off)
        O.append(nrmz(o * no + up * nu))
    G, O = np.array(G), np.array(O)
    dl = np.zeros(G.shape[:2]); dl[1:] = np.cumsum(np.linalg.norm(np.diff(G, axis=0), axis=2), axis=0)
    pc = grid(name, G, np.stack([np.tile(s, (len(G), 1)), dl], -1), O, name, two=True, dens=1.05)
    pc.N = O.reshape(-1, 3)
    pc.edge = (len(G) - 1, dl, s, L)
    return pc


# ---------------------------------------------------------------- bracadeira, gorro, ponta do cinto

def bracer(name, P, T, e, ax, L, t0, t1, n=16, rows=6, pad=0.0055, th=0.0030, flare=0.0025):
    """bracadeira de couro em volta do antebraco, do cotovelo (t0) ao pulso (t1)"""
    ts = np.linspace(t0, t1, rows)
    ang = np.arange(n) / n * 2 * np.pi - np.pi
    Rs = [Ring(P, T, e + ax * L * t, ax, rmax=0.09, pad=pad) for t in ts]
    C = np.array([R.c for R in Rs])
    C = smooth_loop(C, 3, closed=False)
    r = np.array([R.rad(ang) for R in Rs])
    r = smooth_loop(r, 2, closed=False)
    r = 0.6 * r + 0.4 * r.mean(1, keepdims=True)          # couro duro: mais redondo que o braco
    k = np.linspace(-1, 1, rows)
    r += (flare * np.abs(k) ** 3)[:, None]
    u, v = Rs[0].u, Rs[0].v
    rad = np.outer(np.cos(ang), u) + np.outer(np.sin(ang), v)
    G, O, vv = [], [], []
    G.append(C[0] + rad * (r[0] - th)[:, None] + ax * 0.0); O.append(np.tile(-ax, (n, 1)) + rad * 0.1); vv.append(-th)
    for i in range(rows):
        G.append(C[i] + rad * r[i][:, None]); O.append(rad); vv.append((ts[i] - t0) * L)
    G.append(C[-1] + rad * (r[-1] - th)[:, None]); O.append(np.tile(ax, (n, 1)) + rad * 0.1); vv.append((t1 - t0) * L + th)
    G, O = np.array(G), nrmz(np.array(O))
    rm = r.mean(0)
    per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([rad * rm[:, None], (rad * rm[:, None])[:1]]), axis=0), axis=1))]
    pc = grid(name, G, np.stack([np.tile(per, (len(G), 1)), np.tile(np.array(vv)[:, None], (1, n + 1))], -1), O, name.split("_")[0], closed=True)
    N = O.copy()
    pc.N = N.reshape(-1, 3)
    pc.len = (t1 - t0) * L
    pc.per = per[-1]
    pc.fr = (C, r, ts, ang, u, v, ax)
    def at(t, a, off):
        i = np.interp(t, ts, np.arange(rows))
        c = np.array([np.interp(i, np.arange(rows), C[:, k_]) for k_ in range(3)])
        rr = np.array([np.interp(i, np.arange(rows), r[:, j]) for j in range(n)])
        ra = np.interp(a, ang, rr, period=2 * np.pi)
        a = np.atleast_1d(a)
        return c + (np.outer(np.cos(a), u) + np.outer(np.sin(a), v)) * (np.atleast_1d(ra) + off)[:, None], np.outer(np.cos(a), u) + np.outer(np.sin(a), v)
    pc.at = at
    pc.ang = ang
    pc.per_s = per
    return pc


def beanie(P, yb, cz, tilt=0.175, n=22, off=0.0065, hem=0.036):
    """gorro de malha: contorno convexo da cabeca + cabelos, com a barra dobrada"""
    from scipy.spatial import ConvexHull
    ax = nrmz(np.array([0, 1.0, -tilt]))
    o = np.array([0, yb, cz + 0.095])                        # a testa manda na altura; atras desce
    h = (P - o) @ ax
    Q = P[h > -0.03]
    H = ConvexHull(Q)
    T = H.simplices
    hm = ((Q - o) @ ax).max()
    c0 = np.array([0, yb, cz]); c0 = c0 + ax * ((o - c0) @ ax)
    ang = np.arange(n) / n * 2 * np.pi - np.pi
    fr = (0.30, 0.55, 0.76, 0.91)
    hs = [0.0, hem, hem + 0.004] + [hem + (hm - hem) * f for f in fr]
    RR, CC = [], []
    for a in hs:
        R = Ring(Q, T, c0 + ax * a, ax, pad=0.0)
        RR.append(R.rad(ang)); CC.append(R.c)
    u, v = R.u, R.v
    CC = np.array(CC)
    cm = CC[:5].mean(0)
    rad = np.outer(np.cos(ang), u) + np.outer(np.sin(ang), v)
    R0 = np.array(RR)
    # raio medido do mesmo centro em todas as fileiras
    for i, a in enumerate(hs):
        ci = cm + ax * ((c0 + ax * a - cm) @ ax)
        P_ = CC[i] + rad * R0[i][:, None] - ci
        t_ = np.arctan2(P_ @ v, P_ @ u); r_ = np.hypot(P_ @ v, P_ @ u); q_ = np.argsort(t_)
        R0[i] = np.interp(ang, t_[q_], r_[q_], period=2 * np.pi)
        CC[i] = ci
    RR = R0.copy()
    for i in range(len(RR)):
        RR[i] = np.maximum(smooth_loop(RR[i][:, None], 3)[:, 0], R0[i])
    RR[0] = RR[1] = np.maximum(RR[0], RR[1])
    G, O = [], []
    def row(i, d, no, dh=0.0):
        G.append(CC[i] + rad * (RR[i] + d)[:, None] + ax * dh); O.append(nrmz(rad * no[0] + ax * no[1]))
    row(0, -0.034, (0.0, -1.0), 0.014)               # forro: fecha a fresta com quem tem cabelo curto
    row(0, 0.0, (0.1, -1.0), 0.002)
    row(0, off + 0.0060, (0.75, -0.65))
    row(0, off + 0.0100, (1.0, 0.0), hem * 0.45)
    row(1, off + 0.0085, (0.85, 0.5), -0.002)
    row(2, off + 0.0015, (0.6, 0.8))
    k0 = len(G)
    for i in range(3, len(hs)):
        f = fr[i - 3]
        row(i, off + 0.0065 * np.sin(f * np.pi * 0.8), (np.sqrt(max(0.05, 1 - f * f)), f), 0.006 * f)
    tp = CC[-1] + ax * (hm + 0.008 - hs[-1])
    G.append(np.tile(tp, (n, 1)) + rad * 0.004); O.append(np.tile(ax, (n, 1)))
    G, O = np.array(G), np.array(O)
    dl = np.r_[0, np.cumsum(np.linalg.norm(np.diff(G, axis=0), axis=2).mean(1))]
    per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([G[3], G[3][:1]]), axis=0), axis=1))]
    pc = grid("gorro", G, np.stack([np.tile(per, (len(G), 1)), np.tile(dl[:, None], (1, n + 1))], -1), O, "gorro", closed=True, dens=0.95)
    N = geo.vnormals(pc.P, pc.T)
    pc.N = nrmz(N * 0.7 + O.reshape(-1, 3) * 0.3)
    pc.dl = dl; pc.per = per[-1]; pc.k0 = k0
    return pc


def laces(r, rows, w0, off, L, nf, col, rad=0.0019, hang=(0.075, 0.062), x=None, lift=0.0035):
    """cordao cruzado (X) nos ilhoses da fenda + pontas soltas"""
    ys = [nf - L * f for f in rows]
    hx = lambda y: w0 * (1 - np.clip((nf - y) / L, 0, 1)) + off
    pr, nr = pat2xyz(r, [(hx(y), y) for y in ys], 0, x)
    pl_, nl = pat2xyz(r, [(-hx(y), y) for y in ys], 0, x)
    out = []
    for k in range(len(ys) - 1):
        for a, na, b, nb, z in ((pr[k], nr[k], pl_[k + 1], nl[k + 1], 0.0), (pl_[k], nl[k], pr[k + 1], nr[k + 1], 0.0022)):
            m = 0.5 * (a + b) + nrmz(na + nb) * (lift + z)
            path = np.array([a + na * 0.0018, m, b + nb * 0.0018])
            out.append(tube("cordao", path, rad, col, nrm0=nrmz(na + nb)))
    # pontas
    for p, n_, h, dx in ((pr[0], nr[0], hang[0], 0.010), (pl_[0], nl[0], hang[1], -0.007)):
        q = []
        for t in (0, 0.25, 0.6, 1.0):
            q.append(p + n_ * (0.0025 + 0.003 * t) + np.array([dx * t, -h * t, 0.0]))
        out.append(("ponta", np.array(q)))
    return out


def drop_path(surf, path, off=0.0035):
    """encosta os pontos na superficie pela frente (raio em z)"""
    q = path.copy()
    hit, p, n = surf.cast(np.c_[path[:, 0], path[:, 1], np.full(len(path), 0.6)], (0, 0, -1.0), 1.2)
    q[hit, 2] = p[hit, 2] + off
    return q


def roll_cuff(name, R, w=0.026, bulge=0.013, n=12, seed=0, side=1):
    """punho dobrado: duas voltas de pano macio em torno do aro R (malha ja leve; os vincos vao na textura)"""
    ang = np.arange(n) / n * 2 * np.pi - np.pi
    prof = np.array([(0.0215, 0.0010), (0.0268, 0.0088), (0.0165, 0.0152), (-0.0165, 0.0148), (-0.0260, 0.0082), (-0.0215, 0.0)])
    prof = prof * np.array([w / 0.026, bulge / 0.0155])
    rs = np.random.RandomState(seed)
    ph = rs.rand(6) * 6.28
    wob = 0.0018 * np.sin(2 * ang + ph[0]) + 0.0013 * np.sin(3 * ang + ph[1])
    wax = 0.0032 * np.sin(ang + ph[3]) + 0.0018 * np.sin(2 * ang + ph[4])
    r0 = R.rad(ang)
    G = np.array([R.point(a * side + wax, r0 + dr + wob * dr / prof[:, 1].max(), ang) for a, dr in prof])
    rad = np.outer(np.cos(ang), R.u) + np.outer(np.sin(ang), R.v)
    no = [(-0.3, 0.9), (0.60, 0.80), (0.96, 0.28), (0.96, -0.28), (0.60, -0.80), (-0.3, -0.9)]
    O = np.array([nrmz(rad * a + R.n * side * b) for a, b in no])
    per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([G[2], G[2][:1]]), axis=0), axis=1))]
    dl = np.r_[0, np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))]
    UV = np.stack([np.tile(per, (len(prof), 1)), np.tile(dl[:, None], (1, n + 1))], -1)
    pc = grid(name, G, UV, O, "punho", closed=True, dens=1.10)
    pc.N = O.reshape(-1, 3)
    pc.dl = dl
    pc.per = per[-1]
    return pc


# ---------------------------------------------------------------- bolsa a tiracolo

def rounded_path(half, D, r, n):
    """caminho desdobrado: lateral (z 0->D), canto, frente (-half..half), canto, lateral. Devolve a (arco), x, z"""
    pts = [(-half, 0.0), (-half, D - r)]
    for t in np.linspace(0, np.pi / 2, 4)[1:]:
        pts.append((-half + r - r * np.cos(t), D - r + r * np.sin(t)))
    pts += [(0.0, D)]
    q = pts[:-1][::-1]
    pts += [(-x, z) for x, z in q]
    p = np.array(pts)
    a = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    a -= a[-1] / 2
    s = np.linspace(a[0], a[-1], n)
    return s, np.interp(s, a, p[:, 0]), np.interp(s, a, p[:, 1])


def satchel(o, X, Y, Z, w=0.165, h=0.135, D=0.052, flap=0.62, n=(17, 15), bulge=0.007):
    """bolsa de couro: corpo almofadado + aba. o = centro das costas; X largura, Y cima, Z para fora"""
    X, Y, Z = nrmz(X), nrmz(Y), nrmz(Z)
    a, xa, za = rounded_path(w / 2, D, 0.014, n[0])
    b, yb, zb = rounded_path(h / 2, D, 0.012, n[1])
    fx, fy = za / D, zb / D
    G, UV, O = np.zeros((n[1], n[0], 3)), np.zeros((n[1], n[0], 2)), np.zeros((n[1], n[0], 3))
    for j in range(n[1]):
        for i in range(n[0]):
            z = D * fx[i] * fy[j]
            z += bulge * fx[i] * fy[j] * np.cos(xa[i] / (w / 2) * 1.35) * np.cos(yb[j] / (h / 2) * 1.35)
            # um pouco mais larga embaixo, cantos de baixo arredondados
            ww = 1 + 0.035 * (-yb[j] / (h / 2))
            cr = 0.026 * np.clip(-yb[j] / (h / 2), 0, 1) ** 4 * np.clip(abs(xa[i]) / (w / 2), 0, 1) ** 4
            x_, y_ = xa[i] * ww * (1 - cr / (w / 2) * 0.6), yb[j] + cr * 0.75
            G[j, i] = o + X * x_ + Y * y_ + Z * z
            UV[j, i] = (a[i], b[j])
            O[j, i] = nrmz(X * xa[i] / (w / 2) * (1.05 - fx[i]) + Y * yb[j] / (h / 2) * (1.05 - fy[j]) + Z * 0.6 * fx[i] * fy[j] + 1e-6)
    body = grid("bolsa", G, UV, O, "bolsa", dens=1.05)
    body.N = geo.vnormals(body.P, body.T)
    body.dim = (w, h, D)
    # aba: das costas, por cima, ate a frente
    m = (15, 13)
    fl = h * flap
    path = [(h / 2 - 0.004, 0.0), (h / 2 + 0.0030, 0.004), (h / 2 + 0.0042, D * 0.5), (h / 2 + 0.0030, D - 0.004), (h / 2 - 0.006, D + 0.0045),
            (h / 2 - 0.02, D + 0.0062), (h / 2 - fl * 0.6, D + 0.0070 + bulge * 0.75), (h / 2 - fl, D + 0.0066 + bulge * 0.95)]
    path = np.array(path)
    pl_ = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    xs = np.linspace(-1, 1, m[0])
    G, UV, O = np.zeros((m[1], m[0], 3)), np.zeros((m[1], m[0], 2)), np.zeros((m[1], m[0], 3))
    for i, x in enumerate(xs):
        cut = 0.030 * np.clip((abs(x) - 0.55) / 0.45, 0, 1) ** 2.2          # cantos redondos embaixo
        end = pl_[-1] - cut
        t = np.linspace(0, 1, m[1]) * end
        y = np.interp(t, pl_, path[:, 0]); z = np.interp(t, pl_, path[:, 1])
        e = np.clip((abs(x) - 0.80) / 0.20, 0, 1)
        z = z - 0.0045 * e ** 2 * (t > pl_[3])
        G[:, i] = o + X * (x * (w / 2 + 0.0035)) + Y * y[:, None] + Z * z[:, None]
        UV[:, i] = np.c_[np.full(m[1], x * (w / 2 + 0.0035)), -t]
        dy, dz = np.gradient(y), np.gradient(z)
        nn = nrmz(np.c_[dz, -dy])
        O[:, i] = nrmz(Y * np.abs(nn[:, :1]) * np.sign(1.0) * (t < pl_[4])[:, None] + Z * np.abs(nn[:, 1:]) + X * x * e * 0.6 + Z * 0.05)
    f = grid("aba", G, UV, O, "aba", dens=1.10, two=True)
    f.N = geo.vnormals(f.P, f.T)
    f.w = w; f.end = pl_[-1]
    return body, f


def ribbon_piece(name, path, nr, width, mat, th=0.003, dens=1.0, taper=None, crown=0.0010, island=None):
    """tira de couro com espessura: face de fora (3 fileiras) e bordas; nr = normal para fora em cada ponto"""
    path = np.asarray(path, float); nr = nrmz(nr)
    t = nrmz(np.gradient(path, axis=0))
    side = nrmz(np.cross(nr, t))
    nr = np.cross(t, side)
    w = np.broadcast_to(np.asarray(width, float), (len(path),)).copy()
    if taper is not None:
        w = w * taper
    prof = [(-0.5, 0.0, -1.0, 0.15), (-0.5, 1.0, -0.45, 1.0), (0.0, 1.0, 0.0, 1.0), (0.5, 1.0, 0.45, 1.0), (0.5, 0.0, 1.0, 0.15)]
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    G, O, UV = [], [], []
    for k, (q, z, ns, nn) in enumerate(prof):
        zz = z * th + (crown if k == 2 else 0)
        G.append(path + side * (w * q)[:, None] + nr * zz)
        O.append(nrmz(side * ns + nr * nn))
        v = w * q + (0 if 0 < k < 4 else np.sign(q) * th)
        UV.append(np.c_[s, v])
    pc = grid(name, np.array(G), np.array(UV), np.array(O), mat, dens=dens, island=island)
    pc.N = np.array(O).reshape(-1, 3)
    pc.w = w; pc.s = s
    return pc


# ---------------------------------------------------------------- pele (malha leve do proprio jogo)

def game_mesh(name, src):
    import re
    import build_bow as bb
    types = {"pos": ("float", 3), "nrm": ("signed char", 3), "wb": ("unsigned char", 2), "ww": ("unsigned char", 1),
             "tri": ("unsigned short", 3), "col": ("unsigned char", 3), "flg": ("unsigned char", 1), "reg": ("unsigned char", 1)}
    txt = game_mesh.txt = getattr(game_mesh, "txt", None) or bb.read_arrays(src)
    out = {}
    for fld, (ty, k) in types.items():
        for fn, s in txt.items():
            m = re.search(r"const %s %s_%s\[(\d+)\] = \{(.*?)\n\};" % (re.escape(ty), name, fld), s, re.S)
            if m:
                a = np.array([float(v) for v in re.findall(r"-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?", m.group(2))])
                out[fld] = a.reshape(-1, k) if k > 1 else a
                break
    return out


def skin_pieces(B, key, S, r, src, lod=0, chest_col=None, neck_r=0.0, arm_t=0.72):
    """maos e pescoco/peito que aparecem, da malha do corpo do jogo (cor por vertice, tom de pele)"""
    g = game_mesh("hero_%s_p0_l%d" % (key, lod), src)
    P, T = g["pos"], g["tri"].astype(int)
    wb = g["wb"].astype(int); w = g["ww"] / 255.0
    acc = np.zeros((len(P), 3)); cnt = np.zeros(len(P))
    for k in range(3):
        np.add.at(acc, T[:, k], g["col"]); np.add.at(cnt, T[:, k], 1)
    C = acc / np.maximum(cnt, 1)[:, None]
    W = np.zeros((len(P), len(B.sk.names)))
    np.add.at(W, (np.arange(len(P)), wb[:, 0]), w); np.add.at(W, (np.arange(len(P)), wb[:, 1]), 1 - w)
    Ph = np.c_[P, np.ones(len(P))]
    M = np.einsum("nb,bij->nij", W, S)
    Pp = np.einsum("nij,nj->ni", M, Ph)[:, :3]
    dom = np.where(w >= 0.5, wb[:, 0], wb[:, 1])
    hand = B.bone_cls[dom] == 2
    out = []
    def sub(name, sel, col=None):
        t = T[sel]
        u = np.unique(t)
        rm = np.zeros(len(P), int); rm[u] = np.arange(len(u))
        # solda (a malha do jogo tem vertices repetidos)
        fi, inv = weld(P[u])
        q = Piece(name, Pp[u][fi], inv[rm[t]], mat="pele", flags=8, col=C[u][fi] if col is None else np.tile(np.asarray(col, float), (len(fi), 1)))
        ok = drop_small(q.P, q.T); q.T = q.T[ok]; q.A = q.T
        q.N = geo.vnormals(q.P, q.T)
        q.W = W[u][fi]
        return q
    cen = Pp[T].mean(1)
    arm = B.bone_cls[dom] == 1
    ante = np.zeros(len(T), bool)
    for sd, sg in (("l", 1), ("r", -1)):
        e, w_ = [(S[B.idx[b_]] @ np.r_[B.sk.J[B.idx[b_]], 1.0])[:3] for b_ in ("lowerarm_" + sd, "hand_" + sd)]
        ax = w_ - e
        t_ = ((cen - e) @ ax) / (ax @ ax)
        ante |= (np.sign(P[T][:, :, 0].mean(1)) == sg) & arm[T].any(1) & (t_ > arm_t)
    out.append(sub("maos", hand[T].any(1) | ante))
    # peito/pescoco: triangulos perto do decote (por dentro) ou descobertos
    x = merge_seams(r["cl"].x, r["cl"].S)
    b = geo.BVH(x, r["cl"].T)
    fn = nrmz(np.cross(Pp[T[:, 1]] - Pp[T[:, 0]], Pp[T[:, 2]] - Pp[T[:, 0]]))
    yb = r["sp"]["ny"]
    zone = (np.abs(cen[:, 0]) < 0.16) & (cen[:, 1] > r["sp"]["nf"] - r["sp"]["slit"] - 0.05) & (cen[:, 1] < yb + 0.03) & ~hand[T].any(1)
    tri, t, uv = b.rays(cen, fn, 0.0, 0.25)
    nc = neck_curve(r, x); sl = np.vstack(slit_curves(r)) if r["sp"]["slit"] > 0 else nc
    d, _ = cKDTree(np.vstack([nc, sl])).query(cen)
    keep = zone & ((tri < 0) | (d < 0.020))
    # por fora do decote so interessa a fenda da frente (nos ombros a pele nao aparece)
    from matplotlib.path import Path as _Path
    pol = _Path(np.vstack([nc[:, [0, 2]], nc[:1, [0, 2]]]), closed=True)
    dentro = pol.contains_points(cen[:, [0, 2]])
    frente = cen[:, 2] > nc[:, 2].mean() + 0.015
    perto = pol.contains_points(cen[:, [0, 2]], radius=0.022) | pol.contains_points(cen[:, [0, 2]], radius=-0.022)
    fenda = frente & ((np.abs(cen[:, 0]) < r["sp"]["slitw"] + 0.040) | (perto & (np.abs(cen[:, 0]) < 0.075)))
    keep &= dentro | fenda
    fi, iv = weld(Pp)                               # sem frestas: inclui os vizinhos de aresta
    for _ in range(2):
        c_ = np.zeros(len(P), int); np.add.at(c_, iv[T[keep]].ravel(), 1)
        keep |= zone & (dentro | fenda) & ((c_[iv[T]] > 0).sum(1) == 3)
    # os triangulos do ombro sao compridos: a borda terminava em dentes que apareciam pela boca da gola. Mais uma volta de
    # vizinhos leva essa borda para bem debaixo do pano (hide_under afunda o que ficar coberto)
    c_ = np.zeros(len(P), bool); c_[iv[T[keep]].ravel()] = True
    keep |= zone & (cen[:, 1] > r["sp"]["nf"] - 0.012) & c_[iv[T]].any(1)
    out.append(sub("pescoco", keep, chest_col))
    return out
