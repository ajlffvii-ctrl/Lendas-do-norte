"""Armaduras (couro com capuz, cota de malha, aco) e a roupa dos mortos-vivos. As camisas de baixo e as calcas saem da mesma
simulacao de tecido das outras roupas (simroupa.py); couro, malha de aneis e aco sao cascas tiradas do pano ja simulado
(o molde da o desenho plano de cada peca) ou placas modeladas em volta do corpo."""
import numpy as np

import simroupa as sr

NOMES = ("couro", "malha", "aco", "zumbi")
CALCA_DE = {"couro": "hunter", "malha": "wool", "aco": "hunter"}      # calcas ja simuladas (mesma bota)


def specs(key, name):
    """medidas do molde da camisa de baixo"""
    m = key == "m"
    sp = sr.specs(key, "linen")
    if name == "couro":              # camisa justa, manga arregacada acima da bracadeira
        sp.update(hem=0.845 if m else 0.850, blouse=0.006, vent=0.03, belt_h=0.044)
        if m:
            sp.update(W=0.306, Ww=0.262, Wh=0.290, s0=0.138, s1=0.116)
        else:
            sp.update(W=0.250, Ww=0.212, Wh=0.282, s0=0.105, s1=0.096)
    elif name == "malha":            # tunica de manga comprida e justa no antebraco; a malha de aneis sai dela
        sp.update(hem=0.800 if m else 0.806, blouse=0.014, vent=0.03, belt_h=0.046, slit=0.020, slitw=0.004, bend=1.2e-6, thick=0.008,
                  xe=0.735 if m else 0.665, s1=0.118 if m else 0.096, s2=0.074 if m else 0.062, cuff_t=0.93, cuff_h=0.022, cuff_pad=0.0085,
                  nx=0.090 if m else 0.079, nf=1.522 if m else 1.470)
        if m:
            sp.update(W=0.318, Ww=0.288, Wh=0.325, s0=0.146)
        else:
            sp.update(W=0.258, Ww=0.226, Wh=0.305, s0=0.110)
    elif name == "aco":              # gibao acolchoado: manga folgada que franze na boca da bracadeira
        sp.update(hem=0.752 if m else 0.760, blouse=0.010, vent=0.03, belt_h=0.046, slit=0.020, slitw=0.004, bend=2.6e-6, thick=0.009,
                  xe=0.735 if m else 0.665, s1=0.136 if m else 0.112, s2=0.108 if m else 0.090, cuff_t=0.40, cuff_h=0.024, cuff_pad=0.0080,
                  nx=0.090 if m else 0.079, nf=1.522 if m else 1.470)
        if m:
            sp.update(W=0.318, Ww=0.284, Wh=0.340, s0=0.150)
        else:
            sp.update(W=0.258, Ww=0.224, Wh=0.318, s0=0.114)
    elif name == "zumbi":            # camisa de botao por dentro da calca, manga dobrada no cotovelo
        sp.update(hem=0.965, blouse=0.030, vent=0.02, belt_h=0.038, slit=0.105, slitw=0.016, bend=1.4e-6, y_belt=1.075, yw=1.07,
                  xe=0.615, s0=0.146, s1=0.128, s2=0.112, cuff_t=0.05, cuff_h=0.026, nx=0.084, nf=1.516,
                  W=0.322, Ww=0.292, Wh=0.300)
    return sp


def pants_specs(key, name):
    if name in CALCA_DE:
        return sr.pants_specs(key, CALCA_DE[name])
    # morto-vivo: calca de cintura alta, perna reta e larga, barra acima do tornozelo
    return dict(yw=1.090, yc=0.862, waist=0.226, hip=0.276, ext=0.058, xleg=0.114, yb=0.172, bend=2.2e-6,
                prof=[(0.90, 0.352), (0.72, 0.332), (0.50, 0.308), (0.30, 0.292), (0.172, 0.284)])


# ======================================================================
#  ferramentas: cascas, bordas com espessura, faixas penduradas
# ======================================================================
import assar
import garment as gm
import geo
import materiais as mt
import pecas as pp
from pecas import Piece, Ring, Surf, cut_piece, nrmz, sst


def clona(pc, nome, mat):
    q = pc.copy()
    q.name, q.mat = nome, mat
    for a in ("P", "T", "A", "uv", "mu", "isl", "N", "pan"):
        setattr(q, a, np.array(getattr(pc, a)))
    q.islands = list(pc.islands)
    q.W = None; q.flags = 0; q.dens = 1.0
    return q


def subconjunto(pc, k):
    """fica so com os triangulos k (tira vertices e atributos soltos)"""
    pc.T, pc.A, pc.isl = pc.T[k], pc.A[k], pc.isl[k]
    if hasattr(pc, "side"):
        pc.side = pc.side[k]
    u = np.unique(pc.T); r = np.zeros(len(pc.P), int); r[u] = np.arange(len(u))
    pc.P, pc.N, pc.T = pc.P[u], pc.N[u], r[pc.T]
    if pc.W is not None:
        pc.W = pc.W[u]
    a = np.unique(pc.A); r = np.zeros(len(pc.uv), int); r[a] = np.arange(len(a))
    pc.uv, pc.mu, pc.A = pc.uv[a], pc.mu[a], r[pc.A]
    if hasattr(pc, "pan"):
        pc.pan = pc.pan[a]
    return pc


def lacos(T):
    """arestas de um triangulo so, no sentido do triangulo: (a, b, triangulo, canto)"""
    a = np.concatenate([T[:, 0], T[:, 1], T[:, 2]]); b = np.concatenate([T[:, 1], T[:, 2], T[:, 0]])
    t = np.tile(np.arange(len(T)), 3); k = np.repeat(np.arange(3), len(T))
    n = int(T.max()) + 1
    fw = a * n + b; bw = b * n + a
    m = ~np.isin(fw, bw)
    return a[m], b[m], t[m], k[m]


def linha_borda(pc, fora=None):
    """guarda na peca a beirada (pontos a cada ~1 mm e o comprimento ao longo dela) para a pintura: pespontos, desgaste.
    fora(P) -> True nos pontos da beirada que nao contam (parte escondida)"""
    a, b, _, _ = lacos(pc.T)
    prox = {int(x): int(y) for x, y in zip(a, b)}
    visto, pts, ss = set(), [], []
    s0 = 0.0
    for s in list(prox):
        if s in visto:
            continue
        c, q = [s], s
        visto.add(s)
        while q in prox and prox[q] not in visto:
            q = prox[q]; c.append(q); visto.add(q)
        if q in prox and prox[q] == s:
            c.append(s)
        p = pc.P[c]
        d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        if d[-1] < 1e-4:
            continue
        x = np.arange(0, d[-1], 0.001)
        pts.append(np.stack([np.interp(x, d, p[:, i]) for i in range(3)], -1)); ss.append(x + s0)
        s0 += d[-1] + 0.05
    pts, ss = np.vstack(pts), np.concatenate(ss)
    if fora is not None:
        k = ~fora(pts); pts, ss = pts[k], ss[k]
    from scipy.spatial import cKDTree
    tr = cKDTree(pts)
    def f(P):
        d, i = tr.query(P)
        return d, ss[i]
    pc.borda = f
    return pc


def _abas(pc, T, A, a, b, t, k, rp, ra):
    """triangulos da dobra da beirada (a, b) -> (rp[a], rp[b]), virados para fora"""
    aa, ab = A[t, k], A[t, (k + 1) % 3]
    fora = np.cross(pc.P[b] - pc.P[a], pc.N0[a] + pc.N0[b])
    T2 = np.vstack([np.c_[a, rp[a], rp[b]], np.c_[a, rp[b], b]]); A2 = np.vstack([np.c_[aa, ra[aa], ra[ab]], np.c_[aa, ra[ab], ab]])
    fn = np.cross(pc.P[T2[:, 1]] - pc.P[T2[:, 0]], pc.P[T2[:, 2]] - pc.P[T2[:, 0]])
    ruim = (fn * np.tile(fora, (2, 1))).sum(1) < 0
    T2[ruim] = T2[ruim][:, [0, 2, 1]]; A2[ruim] = A2[ruim][:, [0, 2, 1]]
    return T2, A2


def bainha(pc, th, so=None, nos=None):
    """espessura do couro: dobra a beirada para dentro por th. so(P) -> True nas arestas que ganham dobra; nos: vertices permitidos"""
    a, b, t, k = lacos(pc.T)
    if nos is not None:
        m = nos[a] & nos[b]; a, b, t, k = a[m], b[m], t[m], k[m]
    if so is not None:
        m = so(0.5 * (pc.P[a] + pc.P[b])); a, b, t, k = a[m], b[m], t[m], k[m]
    aa, ab = pc.A[t, k], pc.A[t, (k + 1) % 3]
    n = len(pc.P)
    pc.N0 = pc.N.copy()
    d = nrmz(pc.P[b] - pc.P[a])
    fora = nrmz(np.cross(d, nrmz(pc.N[a] + pc.N[b])))
    O = np.zeros((n, 3)); np.add.at(O, a, fora); np.add.at(O, b, fora); O = nrmz(O)
    q = np.unique(np.r_[a, b]); rp = np.zeros(n, int) - 1; rp[q] = n + np.arange(len(q))
    P2 = pc.P[q] - pc.N[q] * th
    N0 = pc.N[q].copy()
    pc.N[q] = nrmz(N0 + 0.45 * O[q])
    N2 = nrmz(O[q] + 0.05 * N0)
    if pc.W is not None:
        pc.W = np.vstack([pc.W, pc.W[q]])
    # atributos: para fora da ilha, na perpendicular da beirada
    na = len(pc.uv)
    du = nrmz(pc.uv[ab] - pc.uv[aa]); per = np.c_[du[:, 1], -du[:, 0]]
    c3 = pc.uv[pc.A[t, (k + 2) % 3]]
    per *= np.sign(((pc.uv[aa] - c3) * per).sum(1))[:, None]
    OU = np.zeros((na, 2)); np.add.at(OU, aa, per); np.add.at(OU, ab, per); OU = nrmz(OU)
    qa = np.unique(np.r_[aa, ab]); ra = np.zeros(na, int) - 1; ra[qa] = na + np.arange(len(qa))
    pc.P = np.vstack([pc.P, P2]); pc.N = np.vstack([pc.N, N2]); pc.N0 = np.vstack([pc.N0, N0])
    pc.uv = np.vstack([pc.uv, pc.uv[qa] + OU[qa] * th]); pc.mu = np.vstack([pc.mu, pc.mu[qa] + OU[qa] * th])
    if hasattr(pc, "pan"):
        pc.pan = np.r_[pc.pan, pc.pan[qa]]
    T2, A2 = _abas(pc, pc.T, pc.A, a, b, t, k, rp, ra)
    pc.dobra = (rp, ra)
    pc.T = np.vstack([pc.T, T2]); pc.A = np.vstack([pc.A, A2]); pc.isl = np.r_[pc.isl, np.tile(pc.isl[t], 2)]
    if hasattr(pc, "side"):
        pc.side = np.r_[pc.side, np.tile(pc.side[t], 2)]
    return pc


def baixa(pc, linhas, colunas, dobra=True, fecha=False):
    """malha do jogo de uma peca em grade: so as linhas e colunas pedidas (mesmos vertices da malha fina), com a dobra da beirada"""
    L, C = pc.grade_
    linhas = [i % L for i in linhas]
    CA = C + 1 if fecha else C
    cs = [j % C for j in colunas] + ([colunas[0] % C] if fecha else [])
    ca = [j % C for j in colunas] + ([C] if fecha else [])
    if fecha:
        assert colunas[0] == 0
    T, A = [], []
    for i0, i1 in zip(linhas, linhas[1:]):
        for q in range(len(cs) - 1):
            v = [(i0, q), (i0, q + 1), (i1, q + 1), (i1, q)]
            # diagonal: a mais curta
            p = [pc.P[i * C + cs[j]] for i, j in v]
            tris = ((0, 1, 2), (0, 2, 3)) if np.linalg.norm(p[0] - p[2]) <= np.linalg.norm(p[1] - p[3]) else ((0, 1, 3), (1, 2, 3))
            for tr in tris:
                T.append([v[k][0] * C + cs[v[k][1]] for k in tr]); A.append([v[k][0] * CA + ca[v[k][1]] for k in tr])
    T, A = np.array(T), np.array(A)
    fn = np.cross(pc.P[T[:, 1]] - pc.P[T[:, 0]], pc.P[T[:, 2]] - pc.P[T[:, 0]])
    ruim = (fn * pc.N[T].mean(1)).sum(1) < 0
    T[ruim] = T[ruim][:, [0, 2, 1]]; A[ruim] = A[ruim][:, [0, 2, 1]]
    ok = np.linalg.norm(fn, axis=1) > 1e-9
    T, A = T[ok], A[ok]
    if dobra and hasattr(pc, "dobra"):
        a, b, t, k = lacos(T)
        rp, ra = pc.dobra
        m = (rp[a] >= 0) & (rp[b] >= 0)
        T2, A2 = _abas(pc, T, A, a[m], b[m], t[m], k[m], rp, ra)
        T, A = np.vstack([T, T2]), np.vstack([A, A2])
    pc.baixa = (T, A)
    return pc


def separa_ilhas(pc):
    """cada pedaco solto vira uma ilha propria no atlas (o que ficou escondido nao gasta textura); as do molde nao mudam.
    Peca espelhada: os pedacos do lado direito caem na ilha do pedaco esquerdo que cobre o mesmo lugar"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    from scipy.spatial import cKDTree
    n = len(pc.uv)
    lado = getattr(pc, "side", None)
    lado = np.ones(len(pc.T), int) if lado is None else lado
    A = pc.A[lado > 0]
    e = np.vstack([A[:, [0, 1]], A[:, [1, 2]]])
    _, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(n, n)), directed=False)
    nomes, isl = [], np.zeros(len(pc.T), int) - 1
    tl = np.where(lado > 0, lab[pc.A[:, 0]], -1)
    for u in np.unique(tl[lado > 0]):
        k = tl == u
        isl[k] = len(nomes); nomes.append(pc.islands[pc.isl[k][0]])
    r = np.nonzero(lado < 0)[0]
    if len(r):
        f = np.nonzero(lado > 0)[0]
        q = lambda t: np.c_[pc.uv[pc.A[t]].mean(1), pc.isl[t] * 10.0]
        _, i = cKDTree(q(f)).query(q(r))
        isl[r] = isl[f[i]]
        # um pedaco inteiro vai para uma ilha so (a da maioria)
        A2 = pc.A[r]; e = np.vstack([A2[:, [0, 1]], A2[:, [1, 2]]])
        _, l2 = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(n, n)), directed=False)
        l2 = l2[A2[:, 0]]
        for u in np.unique(l2):
            k = l2 == u
            isl[r[k]] = np.bincount(isl[r[k]]).argmax()
    pc.atl = (isl, nomes)
    return pc


def metrica(pc):
    """quanto o molde encolheu na largura e na altura (mediana dos triangulos)"""
    p, m = pc.P[pc.T], pc.mu[pc.A]
    e1, e2 = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
    d1, d2 = m[:, 1] - m[:, 0], m[:, 2] - m[:, 0]
    det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]
    ok = np.abs(det) > 1e-9
    du = (e1 * d2[:, 1:2] - e2 * d1[:, 1:2])[ok] / det[ok, None]
    dv = (e2 * d1[:, 0:1] - e1 * d2[:, 0:1])[ok] / det[ok, None]
    return float(np.median(np.linalg.norm(du, axis=1))), float(np.median(np.linalg.norm(dv, axis=1)))


def planifica(P, T, it=25):
    """abre a peca no plano com pouca deformacao (parte de um mapa conforme e aproxima cada triangulo do tamanho real).
    P (n,3), T triangulos de um disco. Devolve uv em metros"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.linalg import factorized, spsolve
    n, m = len(P), len(T)
    p0, p1, p2 = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
    e1 = p1 - p0; l1 = np.maximum(np.linalg.norm(e1, axis=1), 1e-9); X = e1 / l1[:, None]
    N = np.cross(e1, p2 - p0); A2 = np.maximum(np.linalg.norm(N, axis=1), 1e-12); N = N / A2[:, None]
    Y = np.cross(N, X)
    L = np.zeros((m, 3, 2)); L[:, 1, 0] = l1; L[:, 2, 0] = ((p2 - p0) * X).sum(1); L[:, 2, 1] = ((p2 - p0) * Y).sum(1)
    # conforme (LSCM): dois pontos presos
    W = np.stack([L[:, 2] - L[:, 1], L[:, 0] - L[:, 2], L[:, 1] - L[:, 0]], 1) / np.sqrt(A2)[:, None, None]
    a = int(np.argmin(P[:, 1])); b = int(np.argmax(np.linalg.norm(P - P[a], axis=1)))
    r = np.arange(m)
    I, J, V = [], [], []
    for k in range(3):
        I += [r, r, r + m, r + m]; J += [T[:, k], T[:, k] + n, T[:, k], T[:, k] + n]
        V += [W[:, k, 0], -W[:, k, 1], W[:, k, 1], W[:, k, 0]]
    M = coo_matrix((np.concatenate(V), (np.concatenate(I), np.concatenate(J))), shape=(2 * m, 2 * n)).tocsc()
    fix = np.array([a, b, a + n, b + n]); val = np.array([0, 0, 0, np.linalg.norm(P[b] - P[a])])
    liv = np.setdiff1d(np.arange(2 * n), fix)
    Ml, Mf = M[:, liv], M[:, fix]
    x = np.zeros(2 * n); x[fix] = val
    x[liv] = spsolve((Ml.T @ Ml).tocsc(), -(Ml.T @ (Mf @ val)))
    U = np.c_[x[:n], x[n:]]
    d = U[T]
    if ((d[:, 1, 0] - d[:, 0, 0]) * (d[:, 2, 1] - d[:, 0, 1]) - (d[:, 1, 1] - d[:, 0, 1]) * (d[:, 2, 0] - d[:, 0, 0])).sum() < 0:
        U[:, 0] *= -1
    # o mais rigido possivel (ARAP): gira cada triangulo e resolve um laplaciano
    cot = np.zeros((m, 3))
    for k in range(3):                                # angulo oposto a aresta (k, k+1)
        o = L[:, (k + 2) % 3]; u_, v_ = L[:, k] - o, L[:, (k + 1) % 3] - o
        cot[:, k] = np.clip((u_ * v_).sum(1) / np.maximum(np.abs(u_[:, 0] * v_[:, 1] - u_[:, 1] * v_[:, 0]), 1e-12), -5, 20)
    I = np.concatenate([T[:, k] for k in range(3)]); J = np.concatenate([T[:, (k + 1) % 3] for k in range(3)]); V = np.concatenate([cot[:, k] for k in range(3)])
    Lm = coo_matrix((np.r_[-V, -V, V, V], (np.r_[I, J, I, J], np.r_[J, I, I, J])), shape=(n, n)).tocsc()
    Lm = Lm + coo_matrix((np.full(n, 1e-6), (np.arange(n), np.arange(n))), shape=(n, n)).tocsc()
    sol = factorized(Lm)
    for _ in range(it):
        S = np.zeros((m, 2, 2))
        for k in range(3):
            q = (k + 1) % 3
            S += cot[:, k, None, None] * np.einsum("ni,nj->nij", U[T[:, k]] - U[T[:, q]], L[:, k] - L[:, q])
        t = np.arctan2(S[:, 1, 0] - S[:, 0, 1], S[:, 0, 0] + S[:, 1, 1])
        R = np.stack([np.stack([np.cos(t), -np.sin(t)], -1), np.stack([np.sin(t), np.cos(t)], -1)], 1)
        B = np.zeros((n, 2))
        for k in range(3):
            q = (k + 1) % 3
            g = cot[:, k, None] * np.einsum("nij,nj->ni", R, L[:, k] - L[:, q])
            np.add.at(B, T[:, k], g); np.add.at(B, T[:, q], -g)
        B = B + 1e-6 * U
        U = np.c_[sol(B[:, 0]), sol(B[:, 1])]
    return U - U.min(0)


class Corpo:
    """contorno liso do tronco vestido (para assentar couro duro) e distancias ate a pele"""

    def __init__(self, B, bN, y0=0.86, y1=1.56):
        self.B, self.P = B, bN[:len(B.wP)]
        self.zc = -0.02
        self.f = pp.corpo_radial(self.P, B.torso, y0, y1, self.zc, it=3)
        self.bvh = geo.BVH(self.P, B.wT)

    def polar(self, P):
        return np.arctan2(P[:, 0], P[:, 2] - self.zc), np.hypot(P[:, 0], P[:, 2] - self.zc)

    def ponto(self, az, y, r):
        return np.c_[np.sin(az) * r, y, self.zc + np.cos(az) * r]


def casca(c, nome, f, mat, db, alisa=30, y_ombro=(1.36, 1.45), off_ombro=None, fs=()):
    """peca de couro duro: a parte do molde da camisa com f <= 0, assentada no contorno do tronco com a folga db
    (numero ou funcao(az, y)); nos ombros segue o pano alisado"""
    pc = clona(c["inteira"], nome, mat)
    for g in (f,) + tuple(fs):
        cut_piece(pc, g)
    n = len(pc.P)
    C = c["corpo"]
    ref = pc.P.copy()
    # alisa sem encolher a beirada: a beirada so alisa ao longo dela mesma
    a, b, _, _ = lacos(pc.T)
    bd = np.zeros(n, bool); bd[a] = True
    def suave(P, it):
        for _ in range(it):
            Q = assar.smooth_v(P, pc.T, 1, n)
            L = P.copy(); k = np.zeros(n); S = np.zeros((n, 3))
            np.add.at(S, a, P[b]); np.add.at(S, b, P[a]); np.add.at(k, a, 1); np.add.at(k, b, 1)
            Q[bd] = 0.5 * P[bd] + 0.5 * (S[bd] / np.maximum(k[bd], 1)[:, None])
            P = Q
        return P
    P = suave(ref, alisa)
    dbf = db if callable(db) else (lambda az, y: np.full(len(y), float(db)))
    y0, y1 = y_ombro
    dy = 0.0 if c["key"] == "m" else c["sp"]["ya"] - 1.455
    for it in range(4):
        az, r = C.polar(P)
        t = sst(y1 + dy, y0 + dy, P[:, 1])
        R = C.f(P[:, 1], az) + dbf(az, P[:, 1])
        Pr = C.ponto(az, P[:, 1], R)
        # ombro: distancia minima ate a pele
        d, tri, bc = C.bvh.signed(P, 0.3)
        q = C.bvh.point(tri, bc)
        o = nrmz(P - q) * np.where(d < 0, -1, 1)[:, None]
        alvo = off_ombro if off_ombro is not None else dbf(az, P[:, 1])
        Pp = q + o * np.maximum(d, alvo)[:, None]
        Pp = np.where((d < alvo)[:, None], q + o * np.asarray(alvo).reshape(-1, 1) if np.ndim(alvo) else q + o * alvo, P + (Pp - P))
        P = Pr * t[:, None] + Pp * (1 - t)[:, None]
        P = suave(P, 5 if it < 3 else 2)
    pc.P = P
    pc.N = geo.vnormals(pc.P, pc.T)
    kx, ky = metrica(pc)
    pc.k = (kx, ky)
    pc.uv = pc.uv * np.array([kx, ky]); pc.dens = 1.0
    return pc


def no_molde(pc, pts, painel):
    """pontos do molde (x, y) -> posicao e normal em cima da peca pc (painel 0 = frente, 1 = costas)"""
    k = np.nonzero(pc.pan[pc.A].mean(1).round() == painel)[0]
    T, A = pc.T[k], pc.A[k]
    b = geo.BVH(np.c_[pc.mu, np.zeros(len(pc.mu))], A)
    pts = np.atleast_2d(np.asarray(pts, float))
    tri, bc, d = b.closest(np.c_[pts, np.zeros(len(pts))])
    p = (pc.P[T[tri]] * bc[:, :, None]).sum(1)
    n = nrmz((pc.N[T[tri]] * bc[:, :, None]).sum(1))
    return p, n


# ======================================================================
#  placas e tiras feitas em volta do corpo ja vestido
# ======================================================================

def alisa_grade(r, it=2, fecha=False):
    """media nos dois sentidos de uma grade (linhas, colunas)"""
    for _ in range(it):
        q = r.copy(); q[1:-1] = 0.25 * r[:-2] + 0.5 * r[1:-1] + 0.25 * r[2:]
        if fecha:
            r = 0.25 * np.roll(q, 1, 1) + 0.5 * q + 0.25 * np.roll(q, -1, 1)
        else:
            r = q.copy(); r[:, 1:-1] = 0.25 * q[:, :-2] + 0.5 * q[:, 1:-1] + 0.25 * q[:, 2:]
    return r


def preenche(r):
    """troca os buracos (nan) pela media dos vizinhos de linha"""
    r = r.copy()
    for i in range(len(r)):
        k = np.isnan(r[i])
        if k.all():
            r[i] = r[i - 1] if i else 0.15
        elif k.any():
            r[i, k] = np.interp(np.nonzero(k)[0], np.nonzero(~k)[0], r[i, ~k])
    return r


def grade(nome, G, mat, fora, fecha=False, dens=1.0, U=None, V=None, ilha=None):
    """malha de grade com uv medido na propria superficie (comprimento medio das linhas e das colunas)"""
    L, C = G.shape[:2]
    if U is None:
        F = np.concatenate([G, G[:, :1]], 1) if fecha else G
        d = np.linalg.norm(np.diff(F, axis=1), axis=2)
        U = np.concatenate([np.zeros((L, 1)), np.cumsum(d, 1)], 1)
        U = U - 0.5 * U[:, -1:]
        if fecha:
            U = np.tile(U.mean(0), (L, 1))
    if V is None:
        d = np.linalg.norm(np.diff(G, axis=0), axis=2)
        V = np.concatenate([np.zeros((1, C)), np.cumsum(d, 0)], 0)
        V = np.tile(V.mean(1, keepdims=True), (1, C)) if fecha else V
        V = -V
    if fecha:
        V = np.concatenate([V, V[:, :1]], 1)
    pc = pp.grid(nome, G, np.stack([U, V], -1), fora, mat, closed=fecha, dens=dens, island=ilha)
    N = geo.vnormals(pc.P, pc.T)
    s = np.sign((N * np.asarray(fora).reshape(-1, 3)).sum(1)); s[s == 0] = 1
    pc.N = N * s[:, None]
    return pc


def painel(c, nome, phi, larg, y0, y1, ponta=0.0, off=0.006, nc=5, nl=9, mat="couro", canto=0.0, th=0.0035, ilha=None, folga=0.006, dens=1.0, surf=None, rigido=0.5):
    """couro pendurado do cinto na direcao phi (0 = frente, + = esquerda), por cima do que estiver embaixo"""
    zc = -0.02
    sf = surf or c["surf"]
    u, v = np.linspace(-1, 1, nc), np.linspace(0, 1, nl)
    au = np.abs(u)
    yf = y1 - ponta * (1 - au) + canto * np.clip((au - 0.6) / 0.4, 0, 1) ** 2
    Y = y0 + (yf - y0)[None] * v[:, None]
    W = np.array([larg(t) if callable(larg) else larg for t in v])
    r0 = preenche(sf.radial(np.full((nl, 1), phi), Y.mean(1, keepdims=True), (0, 0, zc)))[:, 0]
    r0 = np.maximum.accumulate(r0)
    A = phi + u[None] * W[:, None] * 0.5 / r0[:, None]
    raw = preenche(sf.radial(A, Y, (0, 0, zc)))
    r = raw.copy()
    for i in range(1, nl):                            # pendurado: nao volta para dentro mais que um pouco
        r[i] = np.maximum(r[i], r[i - 1] - folga)
    m = r.mean(1, keepdims=True)
    r = r * (1 - rigido) + np.maximum(r, m) * rigido
    s = alisa_grade(r, 3)
    s = s + np.maximum(raw - s, 0).max(1, keepdims=True) * 0.6
    s = np.maximum(alisa_grade(s, 1), raw * 0.6 + s * 0.4)
    r = s + off
    A = phi + u[None] * W[:, None] * 0.5 / r.mean(1, keepdims=True)
    G = np.stack([np.sin(A) * r, Y, zc + np.cos(A) * r], -1)
    O = np.stack([np.sin(A), np.zeros_like(A), np.cos(A)], -1)
    pc = grade(nome, G, mat, O, dens=dens, ilha=ilha)
    pc.W = c["wsaia"](pc.P)
    pc.grade_ = (nl, nc)
    linha_borda(pc)
    return pc


def tira_rigida(pc):
    """cada fileira anda inteira (pesos iguais na largura): a tira nao torce"""
    L, C = pc.grade_
    q = pc.W.reshape(L, C, -1).mean(1)
    pc.W = np.repeat(q, C, 0)
    return pc


def repete(nome, pcs, mat=None):
    """pecas iguais (mesma grade) numa so, dividindo a mesma ilha de textura; pinta-se a primeira"""
    a = pcs[0]
    P, T, N, W, off = [], [], [], [], 0
    for p in pcs:
        assert len(p.T) == len(a.T)
        P.append(p.P); T.append(p.T + off); N.append(p.N); W.append(p.W); off += len(p.P)
    q = a.copy()
    q.name = nome; q.mat = mat or a.mat
    q.P, q.T, q.N, q.W = np.vstack(P), np.vstack(T), np.vstack(N), np.vstack(W)
    q.A = np.vstack([p.A for p in pcs]); q.isl = np.tile(a.isl, len(pcs))
    q.side = np.repeat(np.where(np.arange(len(pcs)) == 0, 1, -1), len(a.T))
    if getattr(a, "baixa", None) is not None:
        off = np.r_[0, np.cumsum([len(p.P) for p in pcs])]
        q.baixa = (np.vstack([p.baixa[0] + o for p, o in zip(pcs, off)]), np.vstack([p.baixa[1] for p in pcs]))
    return q


def aro(c, nome, topo, base, off, nc=40, nl=6, mat="couro", dens=1.0, surf=None, it=3, reto=0.4, linhas=None, por_cima=None):
    """faixa larga em volta da cintura, de topo(phi) a base(phi), por cima da roupa. linhas: alturas de cada fileira, funcoes de
    (topo, base); por_cima = n: vale o mais alto entre as colunas vizinhas (nada do que fica embaixo aparece entre duas delas) e,
    da fileira n para baixo, tambem o da fileira seguinte (o que nasce ali dentro fica coberto desde a ponta)"""
    zc = -0.02
    sf = surf or c["surf"]
    a = -np.pi + np.arange(nc) / nc * 2 * np.pi
    yt = np.array([topo(x) for x in a]); yb = np.array([base(x) for x in a])
    v = np.linspace(0, 1, nl)[:, None]
    Y = yt[None] * (1 - v) + yb[None] * v
    if linhas is not None:
        Y = np.stack([f(yt, yb) + 0 * a for f in linhas]); nl = len(Y)
    A = np.tile(a, (nl, 1))
    raw = preenche(sf.radial(A, Y, (0, 0, zc)))
    if por_cima is not None:
        for i in range(nl - 2, por_cima - 1, -1):
            raw[i] = np.maximum(raw[i], raw[i + 1] - 0.002)
        raw = np.maximum(raw, np.maximum(np.roll(raw, 1, 1), np.roll(raw, -1, 1)))
        for _ in range(it + 2):                      # so em volta: na altura, a fileira de baixo do cinto puxaria esta para dentro
            r = 0.25 * np.roll(raw, 1, 1) + 0.5 * raw + 0.25 * np.roll(raw, -1, 1)
            raw = np.maximum(raw - 0.0006, r)
        r = raw
    else:
        r = np.maximum(alisa_grade(raw, it, True), alisa_grade(raw, 1, True))
    m = r.mean(0, keepdims=True)
    r = r * (1 - reto) + np.maximum(r, m) * reto
    r = r + off
    G = np.stack([np.sin(A) * r, Y, zc + np.cos(A) * r], -1)
    O = np.stack([np.sin(A), np.zeros_like(A), np.cos(A)], -1)
    pc = grade(nome, G, mat, O, fecha=True, dens=dens)
    pc.az = a
    pc.grade_ = (nl, nc)
    linha_borda(pc)
    return pc


def ombreira(c, nome, lado, s0, s1, off0, off1, mat="couro", phi=(-1.75, 1.75), nc=13, nl=7, canto=0.25, surf=None, liso=6, w=(0.6, 0.4), th=0.004,
             topo=0.0, dens=1.0, crista=0.0, alarga=0.0, bojo=0.0):
    """placa curva por cima do ombro. s = distancia (m) do pe do pescoco para fora, ao longo do ombro e do braco; phi = volta
    em torno do braco (- = frente, + = costas); off0/off1 = altura em cima da roupa no comeco e na ponta"""
    B, J = c["B"], c["juntas"]
    sd = "l" if lado > 0 else "r"
    sf = surf or c["surf_t"]
    ua, la = J("upperarm_" + sd), J("lowerarm_" + sd)
    neck = np.array([lado * (0.085 if c["key"] == "m" else 0.074), ua[1] + 0.035, ua[2]])
    d1 = nrmz((la - ua)[None])[0]
    eixo = np.array([neck, neck * 0.45 + (ua + np.array([0, 0.018, 0])) * 0.55, ua + np.array([0, -0.004, 0]), ua + d1 * 0.10, ua + d1 * 0.20])
    e, L = pp.resample3(eixo, 60)
    e = pp.smooth_loop(e, 40, closed=False)
    sl = np.r_[0, np.cumsum(np.linalg.norm(np.diff(e, axis=0), axis=1))]
    f = np.linspace(phi[0], phi[1], nc)
    fn = np.abs(f - 0.5 * (phi[0] + phi[1])) / (0.5 * (phi[1] - phi[0]))
    v = np.linspace(0, 1, nl)
    fim = s1 - canto * (s1 - s0) * np.clip((fn - 0.35) / 0.65, 0, 1) ** 2.2
    com = s0 + topo * np.clip((fn - 0.3) / 0.7, 0, 1) ** 2
    S = com[None] + (fim - com)[None] * v[:, None]
    F = np.tile(f, (nl, 1)) * (1 + alarga * v[:, None])
    at = lambda s: np.stack([np.interp(s, sl, e[:, i]) for i in range(3)], -1)
    C = at(S); t = nrmz(at(S + 0.01) - at(S - 0.01))
    cima = nrmz(np.array([[lado * 0.50, 0.86, 0.0]]))[0]
    o = nrmz(cima - (t @ cima)[..., None] * t)
    g = np.cross(o, t) * lado                            # aponta para a frente ou para tras
    g = g * np.sign(g[..., 2:3])                         # +z = frente
    D = o * np.cos(F)[..., None] - g * np.sin(F)[..., None]
    R0 = 0.24
    hit, p, n = sf.cast((C + D * R0).reshape(-1, 3), -D.reshape(-1, 3), R0)
    raw = np.where(hit, R0 - np.linalg.norm(p - (C + D * R0).reshape(-1, 3), axis=1), np.nan).reshape(S.shape)
    raw = preenche(raw)
    # superficie de poucos termos (placa sem amassados), ajustada por cima do pano: quem fura pesa mais
    vs = np.tile(v[:, None], (1, nc)).ravel(); fr = F.ravel()
    X = np.stack([vs ** a * b for a in (0, 1, 2) for b in (np.ones_like(fr), np.cos(fr), np.sin(fr), np.cos(2 * fr), np.sin(2 * fr))], -1)
    y = raw.ravel(); w_ = np.ones(len(y)) / (1 + 2.0 * np.tile(fn, nl) ** 4)
    for _ in range(12):
        co = np.linalg.lstsq(X * w_[:, None], y * w_, rcond=None)[0]
        fit = X @ co
        w_ = np.where(y > fit, 3.0, 1.0) / (1 + 2.0 * np.tile(fn, nl) ** 4)
    r = fit.reshape(raw.shape)
    r = r + np.clip((raw - r).max(), 0, 0.012) * 0.6
    r = r + off0 + (off1 - off0) * v[:, None] + crista * np.exp(-((F / 0.22) ** 2)) + bojo * np.sin(np.pi * v[:, None] ** 0.8) * np.cos(np.clip(F, -1.57, 1.57)) ** 0.7
    G = C + D * r[..., None]
    pc = grade(nome, G, mat, D, dens=dens)
    pc.W = np.zeros((len(pc.P), len(B.sk.names)))
    pc.W[:, B.idx["clavicle_" + sd]] = w[0]; pc.W[:, B.idx["upperarm_" + sd]] = w[1]
    if w[0] + w[1] < 0.999:
        pc.W[:, B.idx["spine_03"]] = 1 - w[0] - w[1]
    pc.grade_ = (nl, nc)
    linha_borda(pc)
    if th:
        bainha(pc, th)
    return pc


def tachas(nome, pts, nrm, raio, cor, W, alto=0.62):
    """rebites de verdade: piramide baixa de 4 faces com normais de cupula (4 triangulos cada)"""
    P, T, N, w = [], [], [], []
    for i, (p, n) in enumerate(zip(np.atleast_2d(pts), nrmz(np.atleast_2d(nrm)))):
        t = nrmz(np.cross(n, [0, 1.0, 0.02])[None])[0]; u = np.cross(n, t)
        k = len(P)
        for a in range(4):
            g = np.pi / 4 + a * np.pi / 2
            d = t * np.cos(g) + u * np.sin(g)
            P.append(p + d * raio * 1.18 - n * 0.0006); N.append(nrmz((d + n * 0.45)[None])[0])
        P.append(p + n * raio * alto); N.append(n)
        for a in range(4):
            T.append([k + a, k + (a + 1) % 4, k + 4])
        w += [W[i]] * 5
    P, T, N = np.array(P), np.array(T), np.array(N)
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    r = (fn * N[T].mean(1)).sum(1) < 0
    T[r] = T[r][:, [0, 2, 1]]
    q = Piece(nome, P, T, mat="metal", flags=32, col=np.tile(np.asarray(cor, float), (len(P), 1)), N=N)
    q.W = np.array(w)
    return q


def crava(c, pc, pts, raio, cor, alto=0.62):
    """crava tachas na peca pc nos pontos pts (encostados na face de fora) e guarda onde pintar a sombra delas"""
    b = geo.BVH(pc.P, pc.T)
    tri, bc, d = b.closest(np.atleast_2d(pts))
    p = b.point(tri, bc); n = nrmz((pc.N[pc.T[tri]] * bc[:, :, None]).sum(1))
    W = (pc.W[pc.T[tri]] * bc[:, :, None]).sum(1)
    pc.rebites = p; pc.raio = raio
    c["tachas"].append(tachas("rebite", p, n, raio, cor, W, alto))


def junta_tachas(c, nome="rebites"):
    q = c["tachas"]
    if not q:
        return
    P, T, N, C, W, off = [], [], [], [], [], 0
    for a in q:
        P.append(a.P); T.append(a.T + off); N.append(a.N); C.append(a.col); W.append(a.W); off += len(a.P)
    r = Piece(nome, np.vstack(P), np.vstack(T), mat="metal", flags=32, col=np.vstack(C), N=np.vstack(N))
    r.W = np.vstack(W)
    c["ps"].append(r)


def troca_lado(B):
    """osso _l <-> _r"""
    return np.array([B.sk.idx.get(n[:-2] + ("_r" if n.endswith("_l") else "_l"), i) if n.endswith(("_l", "_r")) else i for i, n in enumerate(B.sk.names)])


def espelha(c, pc, nome=None):
    """copia do outro lado do corpo: volta para a pose de ligacao, espelha e veste a pose neutra do outro braco"""
    B, S = c["B"], c["S"]
    M = np.einsum("nb,bij->nij", pc.W, S)
    Pb = np.linalg.solve(M, np.c_[pc.P, np.ones(len(pc.P))][..., None])[:, :3, 0]
    Nb = np.einsum("nji,nj->ni", M[:, :3, :3], pc.N)
    f = np.array([-1.0, 1, 1])
    W = pc.W[:, troca_lado(B)]
    M = np.einsum("nb,bij->nij", W, S)
    q = pc.copy()
    q.name = nome or pc.name
    q.P = np.einsum("nij,nj->ni", M, np.c_[Pb * f, np.ones(len(Pb))])[:, :3]
    q.N = nrmz(np.einsum("nij,nj->ni", M[:, :3, :3], Nb * f))
    q.W = W
    q.T = pc.T[:, [0, 2, 1]]; q.A = pc.A[:, [0, 2, 1]] if pc.A is not None else None
    if getattr(pc, "baixa", None) is not None:
        q.baixa = tuple(x[:, [0, 2, 1]] for x in pc.baixa)
    return q


def par(c, pc, nome=None):
    """a peca da esquerda mais a copia da direita, numa peca so e com a mesma textura"""
    e = espelha(c, pc)
    q = pc.copy()
    q.name = nome or pc.name
    n = len(pc.P)
    q.P, q.N, q.W = np.vstack([pc.P, e.P]), np.vstack([pc.N, e.N]), np.vstack([pc.W, e.W])
    q.T = np.vstack([pc.T, e.T + n])
    q.isl = np.r_[pc.isl, pc.isl]
    q.A = np.vstack([pc.A, e.A]) if pc.uv is not None else q.T.copy()
    if getattr(pc, "baixa", None) is not None:
        q.baixa = (np.vstack([pc.baixa[0], e.baixa[0] + n]), np.vstack([pc.baixa[1], e.baixa[1]]))
    if pc.col is not None:
        q.col = np.vstack([pc.col, pc.col])
    q.side = np.r_[np.ones(len(pc.T), int), -np.ones(len(pc.T), int)]
    if pc.target:
        q.target = pc.target * 2
    return q


def manga_espelhada(c, camisa):
    """a manga direita vira copia da esquerda (mesma textura): so para roupas em que a cava direita fica coberta"""
    k = camisa.isl == 2
    m = camisa.copy()
    for a in ("P", "T", "A", "uv", "mu", "isl", "N", "pan"):
        setattr(m, a, np.array(getattr(camisa, a)))
    m.W = camisa.W.copy()
    # so os triangulos da manga, com os vertices dela
    T = m.T[k]; u = np.unique(T); r = np.zeros(len(m.P), int); r[u] = np.arange(len(u))
    m.P, m.N, m.W, m.T, m.A, m.isl = m.P[u], m.N[u], m.W[u], r[T], m.A[k], m.isl[k]
    e = espelha(c, m)
    f = camisa.isl != 3
    n = len(camisa.P)
    camisa.side = np.r_[np.ones(f.sum(), int), -np.ones(len(e.T), int)]
    camisa.P = np.vstack([camisa.P, e.P]); camisa.N = np.vstack([camisa.N, e.N]); camisa.W = np.vstack([camisa.W, e.W])
    camisa.T = np.vstack([camisa.T[f], e.T + n]); camisa.A = np.vstack([camisa.A[f], e.A]); camisa.isl = np.r_[camisa.isl[f], np.full(len(e.T), 2)]
    camisa.mirror = True
    return camisa


# ======================================================================
#  materiais
# ======================================================================

def rebite(c, out, pts, r, cor, sh):
    """sombra em volta da tacha (a cabeca e malha de verdade)"""
    for q in pts:
        l = np.linalg.norm(c.P - q, axis=1)
        out = out * (1 - 0.62 * mt.sst(r * 2.0, r * 1.0, l))[:, None]
    return out


def brilho(c, k=0.22, dirc=(0.25, 0.80, 0.55), p=10.0):
    """reflexo largo do couro encerado: claro onde a peca olha para cima e para a frente (ou para tras)"""
    L = np.array(dirc) / np.linalg.norm(dirc)
    N = c.N.copy(); N[:, 2] = np.abs(N[:, 2])
    q = np.clip(N @ L, 0, 1)
    return 1 + k * (q ** p - 0.25) - 0.35 * k * (1 - q)


def couro_mat(base, amp=1.0, seed=17, ponto=1.5, dist=0.0115, gasto=1.0, metal=(196, 152, 84), brilha=0.50, patina=1.0):
    """couro grosso encerado: manchas grandes e pequenas, patina clara nas quinas e nas partes que raspam, reflexo largo,
    beirada gasta, pesponto e a sombra das tachas"""
    base = np.array(base, float)
    gastado = np.clip(base * np.array([1.58, 1.56, 1.50]) + 7, 0, 255)

    def f(c):
        P = c.P
        m = mt.leather(P, amp, seed)
        g1, g2, g3 = mt.fbm3(P, 0.110, seed + 40), mt.fbm3(P, 0.036, seed + 41), mt.noise3(P, 0.0125, seed + 42)
        lum = 1 + 0.17 * g1 + 0.15 * g2 + 0.10 * g3
        col = base * (m * lum)[:, None]
        # patina: o couro raspado fica mais claro e alaranjado
        pt = mt.sst(0.05, 0.55, g2 + 0.45 * g1 + 0.55 * g3) * 0.42 + np.clip(c.cur * 2.6, 0, 0.5)
        col = mt.mix(col, gastado * (0.80 + 0.20 * m)[:, None], np.clip(pt * patina, 0, 0.58))
        # riscos finos
        ris = np.abs(mt.noise3(P * np.array([1.0, 3.0, 1.0]) + 0.3, 0.030, seed + 9))
        col = mt.mix(col, base * 0.55, mt.sst(0.07, 0.0, ris) * 0.30 * gasto)
        sh = (0.34 + 0.66 * np.clip(c.ao, 0, 1) ** 0.90) * (0.80 + 0.20 * c.sky) * np.clip(1 + 1.0 * c.cur, 0.70, 1.25)
        sh = sh * brilho(c, brilha)
        out = col * sh[:, None]
        d, s = c.pc.borda(P)
        gas = 0.62 + 0.60 * mt.noise3(P, 0.018, seed + 21)
        # beirada: corte claro e gasto, sulco escuro e o pesponto por dentro
        out = mt.mix(out, np.clip(base * np.array([1.95, 1.95, 1.85]) + 8, 0, 255) * (0.50 + 0.50 * sh)[:, None], mt.sst(0.0078, 0.0030, d) * np.clip(gas, 0, 1) * 0.75 * gasto)
        if dist:
            on = (np.mod(s, 0.0240) < 0.0150).astype(float)
            out = out * (1 - 0.30 * mt.line(d - dist, 0.0095, 0.002))[:, None]
            out = mt.mix(out, np.clip(base * ponto + 18, 0, 255) * (0.45 + 0.55 * sh)[:, None], mt.line(d - dist, 0.0052) * on * 0.95)
        if hasattr(c.pc, "pinta"):
            out = c.pc.pinta(c, out, base, sh)
        if getattr(c.pc, "rebites", None) is not None and len(c.pc.rebites):
            out = rebite(c, out, c.pc.rebites, getattr(c.pc, "raio", 0.0062), metal, sh)
        return out
    return f


def aneis(u, v, p=0.0205, q=0.0150):
    """malha de aneis: fileiras alternadas que se entrelacam. devolve (luz 0..1 do metal, cobertura 0..1)"""
    j = np.floor(v / q)
    luz, cob = np.zeros(len(u)), np.zeros(len(u))
    for dj in (1, 0, -1):                             # de cima para baixo: a fileira de baixo passa por cima
        for lado in (0, 1):
            row = j + dj
            of = np.where(np.mod(row, 2) == 0, 0.0, 0.5)              # simetrico em volta do meio da peca
            i = np.floor(u / p - of + 0.5) + (lado - 0) * 0
            if lado:
                fr = u / p - of - i
                i = i + np.where(fr >= 0, 1, -1)
            cx, cy = (i + of) * p, (row + 0.5) * q
            dx, dy = (u - cx) / (p * 0.60), (v - cy) / (q * 0.98)
            r = np.hypot(dx, dy)
            a = np.exp(-((r - 0.76) / 0.20) ** 2)
            l = np.clip(0.56 + 0.72 * dy / np.maximum(r, 1e-3) * np.where(np.mod(row, 2) == 0, 1, 0.80) + 0.22 * dx / np.maximum(r, 1e-3), 0.10, 1.40)
            l = l * (0.86 + 0.28 * np.mod(np.sin(i * 12.9898 + row * 78.233) * 43758.5453, 1.0))
            # metade do anel some por baixo do vizinho
            a = a * np.where(dy < -0.55, 0.55, 1.0)
            luz = np.where(a > cob, l, luz); cob = np.maximum(cob, a)
    return luz, cob


def malha_mat(claro=(150, 150, 150), fundo=(26, 25, 26), p=0.0205, q=0.0150, ferrugem=0.25, barra=True):
    """cota de malha"""
    claro, fundo = np.array(claro, float), np.array(fundo, float)

    def f(c):
        kx, ky = getattr(c.pc, "k", (1.0, 1.0))
        u, v = c.mu[:, 0] * kx, c.mu[:, 1] * ky
        luz, cob = aneis(u, v, p, q)
        g = mt.fbm3(c.P, 0.09, 71)
        sh = (0.34 + 0.66 * np.clip(c.ao, 0, 1)) * (0.80 + 0.20 * c.sky) * np.clip(1 + 1.2 * c.cur, 0.70, 1.30)
        hm = lambda N: 0.62 + 0.38 * (0.5 + 0.5 * N[:, 1])
        sh = sh * np.clip((hm(c.N) / hm(c.Nl)) ** 1.8, 0.7, 1.35) * brilho(c, 0.45, p=6.0)
        met = claro * (luz * (0.92 + 0.16 * g))[:, None]
        fr = np.clip(mt.fbm3(c.P, 0.05, 77) * 1.6 - 0.15, 0, 1) * ferrugem
        met = mt.mix(met, np.array([112, 74, 48.0]) * luz[:, None], fr)
        out = fundo * (1 - cob)[:, None] + met * cob[:, None]
        out = out * sh[:, None]
        if hasattr(c.pc, "borda") and barra:
            d, s = c.pc.borda(c.P)
            out = out * (1 - 0.35 * mt.sst(0.004, 0.0, d))[:, None]
        return out
    return f


def aco_mat(base=(150, 152, 154), seed=31, metal=(186, 186, 182)):
    """chapa de aco batida: reflexo do ceu e do horizonte, manchas, riscos, friso e borda gasta"""
    base = np.array(base, float)

    def f(c):
        N = c.N
        L = nrmz(np.array([[0.30, 0.62, 0.70]]))[0]
        Nz = N.copy(); Nz[:, 2] = np.abs(Nz[:, 2])
        up = 0.5 + 0.5 * N[:, 1]
        ceu = 0.34 + 0.40 * mt.sst(0.30, 0.98, up)                     # horizonte escuro, ceu claro
        hor = np.exp(-((N[:, 1] - 0.10) / 0.18) ** 2) * 0.15
        spec = np.clip(Nz @ L, 0, 1)
        r = ceu - hor + 0.34 * spec ** 22 + 0.12 * spec ** 6
        # martelado, manchas e riscos
        g = 0.075 * mt.fbm3(c.P, 0.050, seed) + 0.070 * mt.noise3(c.P, 0.017, seed + 3)
        ris = np.abs(mt.noise3(c.P * np.array([1.0, 2.6, 1.0]), 0.022, seed + 5))
        ris2 = np.abs(mt.noise3(c.P * np.array([2.4, 1.0, 1.0]), 0.028, seed + 8))
        r = r + g + 0.13 * mt.sst(0.06, 0.0, ris) - 0.10 * mt.sst(0.07, 0.0, ris2)
        sh = (0.38 + 0.62 * np.clip(c.ao, 0, 1)) * np.clip(1 + 0.8 * c.cur, 0.75, 1.3)
        out = base * (r * sh)[:, None]
        suj = np.clip(mt.fbm3(c.P, 0.045, seed + 12) * 1.4 - 0.1, 0, 1)
        out = mt.mix(out, out * np.array([0.86, 0.76, 0.64]), suj * 0.55)
        d, s = c.pc.borda(c.P)
        out = out * (1 - 0.52 * mt.line(d - 0.0125, 0.0070, 0.002))[:, None]            # friso batido
        out = out * (1 + 0.32 * mt.sst(0.0085, 0.004, d))[:, None]
        if hasattr(c.pc, "pinta"):
            out = c.pc.pinta(c, out, base, sh)
        if getattr(c.pc, "rebites", None) is not None and len(c.pc.rebites):
            out = rebite(c, out, c.pc.rebites, getattr(c.pc, "raio", 0.0062), metal, sh)
        return out
    return f


# ======================================================================
#  desenho no molde
# ======================================================================

def escala(c):
    """leva pontos do molde masculino para o corpo da vez"""
    sp = c["sp"]
    if c["key"] == "m":
        return lambda p: np.asarray(p, float)
    kx = sp["W"] / 0.306 if c["name"] == "couro" else sp["W"] / 0.318
    kc = (sp["ny"] - sp["y_belt"]) / (1.598 - 1.085)

    def f(p):
        p = np.array(p, float)
        d = p[..., 1] - 1.085
        p[..., 1] = sp["y_belt"] + np.where(d > 0, d * kc, d * 0.95)
        p[..., 0] = p[..., 0] * kx
        return p
    return f


def acima(pts):
    """distancia (vertical) acima da linha quebrada pts"""
    q = np.asarray(pts, float)
    return lambda mu: mu[:, 1] - np.interp(mu[:, 0], q[:, 0], q[:, 1])


def poligono(pts):
    """distancia com sinal a um poligono (negativa por dentro)"""
    from matplotlib.path import Path
    q = np.asarray(pts, float); pa = Path(np.vstack([q, q[:1]]), closed=True)

    def f(mu):
        a, b = q, np.roll(q, -1, 0)
        best = np.full(len(mu), 1e9)
        for i in range(len(q)):
            e = b[i] - a[i]
            t = np.clip(((mu - a[i]) @ e) / (e @ e), 0, 1)
            best = np.minimum(best, np.linalg.norm(mu - a[i] - t[:, None] * e, axis=1))
        return np.where(pa.contains_points(mu), -best, best)
    return f


def por_lado(frente, costas):
    """funcao de corte do molde: uma regra na frente, outra atras; mangas saem"""
    def f(x, mu, lab):
        o = np.ones(len(mu))
        a, b = np.abs(lab) < 0.5, np.abs(lab - 1) < 0.5
        if a.any():
            o[a] = frente(mu[a])
        if b.any():
            o[b] = costas(mu[b])
        return o
    return f


def cava_corte(c, folga):
    """para na cava, com folga (m) para dentro"""
    cava = c["inteira"].cava

    def f(x, mu, lab):
        cv = cava(mu)
        return np.where(lab > 1.5, 1.0, np.where(cv < -0.9, -0.2, cv + folga))
    return f


def por_baixo(c, camisa, pc, fs, margem=0.034, gap=0.009, solta=0.030):
    """o pano que fica debaixo da casca sai (menos uma folga na beirada) e o resto se deita por baixo dela"""
    f = lambda x, mu, lab: np.max([g(x, mu, lab) for g in fs], 0)
    P0, W0 = camisa.P, camisa.W
    cut_piece(camisa, lambda x, mu, lab: -(f(x, mu, lab) + margem))
    if W0 is not None:
        camisa.W = c["bc"].near_w(camisa.P, P0, W0, 4, 4)
    n = len(camisa.P)
    mu = np.zeros((n, 2)); mu[camisa.T.ravel()] = camisa.mu[camisa.A.ravel()]
    lab = np.full(n, 9.0); lab[camisa.T.ravel()] = np.repeat(camisa.isl, 3)
    d = f(camisa.P, mu, lab)
    tr = lab < 1.5
    C = c["corpo"]
    for lado in (0, 1):
        k = np.nonzero(tr & (np.abs(lab - lado) < 0.5) & (d < solta))[0]
        if not len(k):
            continue
        p, nn = no_molde(pc, mu[k], lado)
        h = ((camisa.P[k] - p) * nn).sum(1)
        lim = -gap + np.maximum(d[k], 0) * 0.55                       # fora da casca pode subir aos poucos
        camisa.P[k] -= nn * np.maximum(h - lim, 0)[:, None]
    camisa.N = geo.vnormals(camisa.P, camisa.T)
    return camisa


def por_cima(sup, p, n, off, alto=0.07):
    """encosta os pontos na superficie de fora (raio de fora para dentro ao longo de n)"""
    hit, q, _ = sup.cast(p + n * alto, -n, alto + 0.05)
    return np.where(hit[:, None], q, p) + n * off


def raio_cinto(c, zc, a=0.0, dr=0.0):
    """raio do cinto visto do eixo (0, zc), por azimute"""
    q = np.array([c["ring_at"](x, a, dr)[0] for x in np.linspace(-np.pi, np.pi, 181)])
    az, r = np.arctan2(q[:, 0], q[:, 2] - zc), np.hypot(q[:, 0], q[:, 2] - zc)
    o = np.argsort(az)
    return lambda x: np.interp(x, az[o], r[o], period=2 * np.pi)


def saia_rente(c, camisa, folga=0.012, y1=0.07):
    """a barra debaixo do saiote de couro se recolhe para junto da calca"""
    calca = c["calca"]
    zc = -0.02
    sf = Surf([(calca.P, calca.T)])
    yb = c["sp"]["y_belt"]
    y0 = camisa.P[:, 1].min() - 0.01
    ys, az = np.linspace(y0, yb, 14), np.arange(48) / 48 * 2 * np.pi - np.pi
    R = preenche(sf.radial(np.tile(az, (14, 1)), np.tile(ys[:, None], (1, 48)), (0, 0, zc)))
    # contorno de fora, liso
    for _ in range(3):
        R = np.maximum(R, alisa_grade(R, 2, True))
    from scipy.interpolate import RegularGridInterpolator
    f = RegularGridInterpolator((ys, np.r_[az, np.pi]), np.concatenate([R, R[:, :1]], 1), bounds_error=False, fill_value=None)
    k = np.zeros(len(camisa.P), bool); k[camisa.T[camisa.isl < 2]] = True
    k &= camisa.P[:, 1] < yb - 0.02
    P = camisa.P[k]
    a, r = np.arctan2(P[:, 0], P[:, 2] - zc), np.hypot(P[:, 0], P[:, 2] - zc)
    alvo = f(np.c_[P[:, 1], a]) + folga
    t = sst(yb - 0.02, yb - y1, P[:, 1])
    r = r + (np.minimum(r, alvo + 0.15 * np.maximum(r - alvo, 0)) - r) * t
    camisa.P[k] = np.c_[np.sin(a) * r, P[:, 1], zc + np.cos(a) * r]
    camisa.N = geo.vnormals(camisa.P, camisa.T)


def recua_sob(c, camisa, capas, folga, topo):
    """o pano que fica por baixo das tiras recua: nunca chega a menos de 'folga' delas, sem entrar na calca"""
    calca = c["calca"]; zc = -0.02
    P_, T_, off = [], [], 0
    for q in capas:
        P_.append(q.P); T_.append(q.T + off); off += len(q.P)
    st, sc = Surf([(np.vstack(P_), np.vstack(T_))]), Surf([(calca.P, calca.T)])
    k = np.zeros(len(camisa.P), bool); k[camisa.T[camisa.isl < 2]] = True
    k &= camisa.P[:, 1] < topo
    P = camisa.P[k]
    ys, az = np.linspace(P[:, 1].min() - 0.01, topo, 30), np.arange(120) / 120 * 2 * np.pi - np.pi
    R = preenche(st.radial(np.tile(az, (30, 1)), np.tile(ys[:, None], (1, 120)), (0, 0, zc)))
    R = np.minimum(R, np.minimum(np.roll(R, 1, 1), np.roll(R, -1, 1)))
    R[1:-1] = np.minimum(R[1:-1], np.minimum(R[:-2], R[2:]))
    R = alisa_grade(R, 2, True)
    from scipy.interpolate import RegularGridInterpolator
    f = RegularGridInterpolator((ys, np.r_[az, np.pi]), np.concatenate([R, R[:, :1]], 1), bounds_error=False, fill_value=None)
    a, r = np.arctan2(P[:, 0], P[:, 2] - zc), np.hypot(P[:, 0], P[:, 2] - zc)
    alvo = f(np.c_[P[:, 1], a]) - folga * sst(topo, topo - 0.012, P[:, 1])
    rc = sc.radial(a, P[:, 1], (0, 0, zc))
    alvo = np.where(np.isfinite(rc), np.maximum(alvo, np.minimum(np.nan_to_num(rc) + 0.002, r)), alvo)
    r2 = np.minimum(r, alvo)
    camisa.P[k] = np.c_[np.sin(a) * r2, P[:, 1], zc + np.cos(a) * r2]
    camisa.N = geo.vnormals(camisa.P, camisa.T)


def ponta_cinto(c, pb, comp, meia, cor=None, furos=(0.20, 0.38, 0.56), mat="cinto"):
    """a ponta do cinto que passou pela fivela, por cima dele"""
    t, t2 = c["ring_at"](pb)[2], c["ring_at"](pb + comp)[2]
    t0_, t1_ = (t2, t) if t2 < t else (t, t2)
    pon = pp.band("ponta", c["Rb"], lambda x: c["rb"](x) + 0.0050, -meia, meia, 0.0032, 6, mat, t0=t0_, t1=t1_, dens=1.0)
    pon.a0, pon.a1 = -meia, meia
    L = pon.uv[:, 0].max()
    pon.holes = [L * q for q in furos] if t2 > t else [L * (1 - q) for q in furos]
    pon.W = c["cw"](pon.P)
    c["ps"].append(pon)
    return pon


def tacha_cinto(c, phis, raio, cor, dr=0.0050, a=0.0):
    """tachas no cinto"""
    ps = [c["ring_at"](x, a, dr) for x in phis]
    p = np.array([q[0] for q in ps]); d = np.array([q[1] for q in ps])
    c["tachas"].append(tachas("rebite", p, d, raio, cor, c["cw"](p)))


def bracos_iguais(c, nomes=("bracadeira", "tirinha", "fiv", "punho")):
    """braco direito = copia do esquerdo, com a mesma textura (dobra a definicao)"""
    ps = c["ps"]
    out = []
    for pc in ps:
        f = pc.name.split("_")
        if f[0] in nomes and f[1][0] == "r":
            continue
        if f[0] in nomes and f[1][0] == "l":
            q = par(c, pc)
            for a in ("sf", "gap", "vs", "a0", "a1", "holes", "borda", "rebites", "raio", "pinta"):
                if hasattr(pc, a):
                    setattr(q, a, getattr(pc, a))
            pc = q
        out.append(pc)
    ps[:] = out


# ======================================================================
#  armadura de couro
# ======================================================================
COURO = (86, 51, 35)


def add_couro(c):
    bc, B, sp, cfg, ps, mats = c["bc"], c["B"], c["sp"], c["cfg"], c["ps"], c["mats"]
    camisa, m = c["camisa"], c["key"] == "m"
    e = 1.0 if m else 0.88
    D = escala(c)
    yb = sp["y_belt"]; ym = yb - sp["blouse"]
    latao = cfg["metal"]
    c["tachas"] = []
    rt = 0.0082 * e                                       # raio das tachas
    mats["couro"] = couro_mat(COURO)
    bc.gola_punhos(c, cor=(60, 42, 32), laco=(0.06, 0.42, 0.80))
    camisa.target = 620
    ps[:] = [q for q in ps if q.name != "forro"]
    # ---- peitoral de um ombro so
    fr = acima(D([(-0.42, 1.80), (-0.106, 1.80), (-0.092, 1.556), (-0.02, 1.503), (0.08, 1.444), (0.18, 1.373), (0.255, 1.320), (0.42, 1.295)]))
    tr = acima(D([(-0.42, 1.80), (-0.106, 1.80), (-0.094, 1.582), (-0.02, 1.532), (0.08, 1.466), (0.18, 1.388), (0.255, 1.324), (0.42, 1.295)]))
    alto, cava = por_lado(fr, tr), cava_corte(c, 0.018 * e)
    baixo = lambda x, mu, lab: (ym - 0.010) - mu[:, 1]
    peit = casca(c, "peitoral", alto, "couro", 0.0165, fs=(cava, baixo), alisa=36)
    peit.W = c["wtronco"](peit.P)
    por_baixo(c, camisa, peit, (alto, cava, baixo))
    linha_borda(peit, fora=lambda P: P[:, 1] < yb + 0.02)
    bainha(peit, 0.0060, so=lambda P: P[:, 1] > yb + 0.03)
    peit.target, peit.cobre, peit.gira = 330, True, True
    ps.append(peit)
    # ---- segunda camada: placa do ombro direito, na frente e atras
    pf = poligono(D([(-0.42, 1.90), (-0.110, 1.90), (-0.100, 1.548), (-0.040, 1.514), (0.052, 1.462), (0.014, 1.398), (-0.090, 1.338), (-0.42, 1.262)]))
    pt = poligono(D([(-0.42, 1.90), (-0.110, 1.90), (-0.102, 1.574), (0.020, 1.500), (-0.018, 1.428), (-0.110, 1.356), (-0.42, 1.268)]))
    placa_f = por_lado(pf, pt)
    placa = casca(c, "placa", placa_f, "couro", 0.0220, fs=(cava_corte(c, 0.012 * e),), alisa=30)
    placa.W = c["wtronco"](placa.P)
    linha_borda(placa)
    pr, _ = no_molde(placa, D([(0.034, 1.456), (0.004, 1.411), (-0.092, 1.356), (-0.180, 1.326)]), 0)
    pr2, _ = no_molde(placa, D([(0.002, 1.493), (-0.028, 1.440), (-0.112, 1.374)]), 1)
    crava(c, placa, np.vstack([pr, pr2]), rt, latao)
    bainha(placa, 0.0060)
    placa.target, placa.cobre, placa.gira = 260, True, True
    ps.append(placa)
    # ---- correia na beirada de cima, com furos e fivela
    sup = Surf([(peit.P, peit.T), (placa.P, placa.T)])
    a = D([(-0.086, 1.530), (-0.03, 1.492), (0.05, 1.445), (0.13, 1.394), (0.21, 1.336), (0.27, 1.300)])
    b = D([(0.27, 1.302), (0.20, 1.354), (0.12, 1.420), (0.04, 1.478), (-0.03, 1.523), (-0.086, 1.558)])
    p1, n1 = no_molde(peit, a, 0); p2, n2 = no_molde(peit, b, 1)
    pp_ = np.vstack([p1, p2]); nn_ = np.vstack([n1, n2])
    L0 = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pp_, axis=0), axis=1))]
    s = np.linspace(0, L0[-1], 28)
    path = np.stack([np.interp(s, L0, pp_[:, i]) for i in range(3)], -1); nn = nrmz(np.stack([np.interp(s, L0, nn_[:, i]) for i in range(3)], -1))
    path = pp.smooth_loop(path, 5, closed=False); nn = nrmz(pp.smooth_loop(nn, 4, closed=False))
    path = pp.smooth_loop(por_cima(sup, path, nn, 0.0035), 3, closed=False)
    cor = pp.ribbon_piece("correia", path, nn, 0.040 * e, "correia", th=0.0046, dens=0.95, crown=0.0012)
    cor.W = c["wtronco"](cor.P); cor.target = 190
    linha_borda(cor)
    i = int(round(0.60 * L0[5] / L0[-1] * 27))                 # onde fica a fivela
    cor.furos = [path[max(i - k, 0)] * 0.5 + path[max(i - k - 1, 0)] * 0.5 + nn[max(i - k, 0)] * 0.004 for k in (2, 3, 4)]

    def pinta_furos(cc, out, base, sh):
        for q in cor.furos:
            l = np.linalg.norm(cc.P - q, axis=1)
            out = out * (1 - 0.35 * mt.sst(0.0085, 0.0050, l))[:, None]
            out = mt.mix(out, np.array([17, 12, 9.0]), mt.sst(0.0062, 0.0040, l))
        return out
    cor.pinta = pinta_furos
    mats["correia"] = couro_mat((68, 41, 30), dist=0.0090, patina=0.8)
    cor.cobre = True
    crava(c, cor, [path[1] + nn[1] * 0.004, path[min(i + 3, 27)] + nn[min(i + 3, 27)] * 0.004], rt, latao)
    ps.append(cor)
    tg = nrmz((path[i + 1] - path[i - 1])[None])[0]
    f = pp.buckle_piece("fivela_p", path[i] + nn[i] * 0.0054, tg, np.cross(nn[i], tg), nn[i], 0.044 * e, 0.054 * e, 0.0080, 0.0056, latao)
    f.W = c["wtronco"](f.P); ps.append(f)
    for q in (peit, placa):                                     # nada fura a correia
        pp.hide_under(q, [cor], 0.0045, reach=0.02, it=1)
    # ---- saiote: tiras em volta, abas dos lados e o painel da frente
    saia_rente(c, camisa)
    # tudo nasce por dentro do cinturao: ate a beirada dele anda com o quadril; dai para baixo cada lado deita sobre a sua coxa
    # (na frente o meio vai com as duas; atras ele fica com o quadril)
    def dobradica(P):
        t = 0.92 * sst(yb - 0.048 * e, yb - 0.128 * e, P[:, 1])
        fr = sst(0.0, 0.05, P[:, 2] + 0.02)
        l = sst(-0.050, 0.050, P[:, 0]); lado = np.abs(2 * l - 1)
        t = t * (fr + (1 - fr) * sst(0.0, 0.8, lado))
        p, a, b = 1 - t, t * l, t * (1 - l)
        meio = lado < 0.30                                      # so cabem dois ossos: no meio, ou o quadril ou as duas coxas
        q = meio & (p >= np.minimum(a, b)); p[q], a[q], b[q] = 1, 0, 0
        q = meio & ~q & (p > 0); s_ = a[q] + b[q]; p[q], a[q], b[q] = 0, a[q] / s_, b[q] / s_
        W = np.zeros((len(P), len(B.sk.names)))
        W[:, B.idx["pelvis"]] = p; W[:, B.idx["thigh_l"]] = a; W[:, B.idx["thigh_r"]] = b
        return W
    baixo = np.zeros(len(camisa.P), bool); baixo[camisa.T[camisa.isl < 2]] = True; baixo &= camisa.P[:, 1] < yb - 0.020
    camisa.W[baixo] = dobradica(camisa.P[baixo])
    c["calca"].W = bc.pants_weights(B, c["bN"], c["calca"], camisa, c["hem"], B.globals(c["sim"]["shirt"]["Ln"]))
    c["wsaia"] = dobradica
    surf = Surf([(camisa.P, camisa.T[camisa.isl < 2]), (c["calca"].P, c["calca"].T)])
    c2 = dict(c, surf=surf)
    fim = 0.795 if m else 0.808
    tiras = []
    fs_ = (0.62, 1.00, 1.41, 1.84, 2.28, 2.72)
    for q, x in enumerate(fs_ + tuple(-x for x in fs_) + (3.1416,)):
        t_ = painel(c2, "tira", x, 0.075 * e, yb - 0.040 * e, fim + 0.014 * np.sin(q * 2.4), ponta=0.026 * e, off=0.0048 + 0.0042 * (q % 2), nc=3, nl=10, ilha="tira")
        tiras.append(tira_rigida(t_))
    for t_ in tiras:                                 # o uv de todas e o da primeira
        t_.uv = tiras[0].uv.copy(); t_.mu = t_.uv
        g0 = t_.P.reshape(10, 3, 3)
        crava(c, t_, [g0[-1, 1] * 0.25 + g0[-2, 1] * 0.75], rt * 0.92, latao)
        baixa(t_, (0, 2, 5, 9), (0, 1, 2), dobra=False)
    ti = repete("tiras", tiras, "couro_t")
    ti.flags |= 2
    mats["couro_t"] = couro_mat((80, 47, 32), dist=0.0098)
    ps.append(ti)
    surf2 = Surf([(surf.P, surf.T), (ti.P, ti.T)])
    c3 = dict(c, surf=surf2)
    ab = []
    for x in (1.05, -1.05):
        a_ = painel(c3, "aba", x, lambda t: (0.122 + 0.020 * t) * e, yb - 0.040 * e, yb - 0.190 * e, off=0.0045, canto=0.034 * e, nc=9, nl=9, ilha="aba", rigido=0.85)
        ab.append(a_)
    ab[1].uv = ab[0].uv.copy(); ab[1].mu = ab[1].uv
    for a_ in ab:
        g0 = a_.P.reshape(9, 9, 3)
        crava(c, a_, [g0[7, 1], g0[7, 7], g0[3, 1], g0[3, 7]], rt, latao)
        bainha(a_, 0.0055)
        baixa(a_, (0, 4, 7, 8), (0, 2, 6, 8))
    aba = repete("abas", ab, "couro_a")
    aba.flags |= 2
    mats["couro_a"] = couro_mat((94, 56, 38))
    ps.append(aba)
    ta = painel(c3, "tasset", 0.0, lambda t: (0.150 - 0.006 * t) * e, yb - 0.040 * e, fim - 0.046 * e, ponta=0.056 * e, off=0.0060, nc=9, nl=13, rigido=0.7)
    g0 = ta.P.reshape(13, 9, 3)
    crava(c, ta, [g0[-1, 4] * 0.35 + g0[-2, 4] * 0.65], rt * 1.1, latao)

    def pinta_tasset(cc, out, base, sh):
        d, s = ta.borda(cc.P)
        out = out * (1 - 0.50 * mt.line(d - 0.0225, 0.0070))[:, None]
        on = (np.mod(s, 0.0240) < 0.0150).astype(float)
        out = mt.mix(out, np.clip(base * 1.9 + 18, 0, 255) * (0.45 + 0.55 * sh)[:, None], mt.line(d - 0.0320, 0.0050) * on * 0.9)
        return out
    ta.pinta = pinta_tasset
    bainha(ta, 0.0060)
    baixa(ta, (0, 4, 8, 11, 12), (0, 2, 4, 6, 8))
    ta.flags |= 2
    ta.mat = "couro_p"; mats["couro_p"] = couro_mat((88, 52, 36), dist=0.0098)
    ps.append(ta)
    # ---- cinturao largo por baixo do cinto, com a frente em ponta
    zc = -0.02
    rcinto = raio_cinto(c, zc)
    topo = lambda x: yb + (0.048 + 0.008 * np.cos(2 * x)) * e
    base = lambda x: yb - (0.056 + 0.046 * np.clip(1 - np.abs(x) / 0.72, 0, 1) ** 1.15) * e
    ps_cobre = Surf([(peit.P, peit.T), (camisa.P, camisa.T[camisa.isl < 2]), (c["calca"].P, c["calca"].T)] + [(q.P, q.T) for q in (ti, aba, ta)])
    recua_sob(c, camisa, [ti, ta], 0.010, yb - 0.034 * e)      # a malha de aneis nao fura as tiras
    bh_ = sp["belt_h"] * 0.5
    y5 = yb - bh_ - 0.012 * e                        # logo abaixo do cinto ja abre por cima do que nasce por dentro dele
    cin = aro(c, "cinturao", topo, base, 0.0040, nc=44, surf=ps_cobre, reto=0.15, por_cima=5, linhas=(
        lambda t, b: t, lambda t, b: 0.5 * t + 0.5 * (yb + bh_), lambda t, b: yb + 0.9 * bh_, lambda t, b: yb, lambda t, b: yb - 0.8 * bh_,
        lambda t, b: y5, lambda t, b: y5 * 0.67 + b * 0.33, lambda t, b: y5 * 0.33 + b * 0.67, lambda t, b: b))
    # debaixo do cinto fica rente a ele
    az, r = np.arctan2(cin.P[:, 0], cin.P[:, 2] - zc), np.hypot(cin.P[:, 0], cin.P[:, 2] - zc)
    rb = rcinto(az) - 0.0025
    k = np.where(cin.P[:, 1] > yb, sst(bh_ + 0.030, bh_, cin.P[:, 1] - yb), sst(bh_ + 0.008, bh_, yb - cin.P[:, 1]))
    r2 = r * (1 - k) + rb * k
    cin.P = np.c_[np.sin(az) * r2, cin.P[:, 1], zc + np.cos(az) * r2]
    cin.N = nrmz(geo.vnormals(cin.P, cin.T)); cin.N *= np.sign((cin.N * np.c_[np.sin(az), 0 * az, np.cos(az)]).sum(1))[:, None]
    linha_borda(cin)
    cin.W = np.zeros((len(cin.P), len(B.sk.names))); cin.W[:, B.idx["pelvis"]] = 1.0
    q = sst(yb - 0.01, yb + 0.05, cin.P[:, 1])[:, None]
    cin.W = cin.W * (1 - q) + c["wtronco"](cin.P) * q
    q = cin.P[:, 1] < yb - 0.050 * e; cin.W[q] = dobradica(cin.P[q])          # o bico da frente acompanha a coxa levantada
    crava(c, cin, [no_aro(cin, zc, x, base(x) + 0.019 * e) for x in (0.0, -0.60, 0.60)], rt, latao)
    bainha(cin, 0.0055)
    baixa(cin, (0, 2, 4, 5, 8), tuple(range(0, 44, 2)), fecha=True)
    cin.cobre = True
    ps.append(cin)
    # fivela grande, ponta do cinto e tachas dele
    o, d, t = c["ring_at"](-0.05, 0.0, 0.0056)
    f = pp.buckle_piece("fivela", o, np.cross([0, 1.0, 0], d), (0, 1, 0), d, 0.066 * e, sp["belt_h"] + 0.018, 0.0095, 0.0060, latao)
    f.W = c["cw"](f.P); ps.append(f)
    ponta_cinto(c, -0.05, 0.86, sp["belt_h"] * 0.40, furos=(0.24, 0.40))
    tacha_cinto(c, (0.52, -0.42, -0.74), rt * 0.95, latao, dr=0.0056)
    tacha_cinto(c, (0.52,), rt * 0.95, latao, dr=0.0088)
    # ---- ombreira em tres camadas
    st = Surf([(camisa.P, camisa.T), (peit.P, peit.T), (placa.P, placa.T), (cor.P, cor.T)])
    c["surf_t"] = st
    # de baixo para cima
    for nm, s0, s1, o0, o1, w, ph in (("ombro_3", 0.170, 0.268, 0.010, 0.017, (0.12, 0.88), 1.42), ("ombro_2", 0.108, 0.212, 0.018, 0.026, (0.34, 0.66), 1.50), ("ombro_1", 0.006, 0.152, 0.0075, 0.036, (0.62, 0.38), 1.55)):
        q = ombreira(c, nm, -1, s0 * e, s1 * e, o0, o1, phi=(-ph, ph), canto=0.26, w=w, th=0, nc=17, nl=9, topo=0.012 * e if nm == "ombro_1" else 0.0)
        g0 = q.P.reshape(9, 17, 3)
        crava(c, q, [g0[7, 1], g0[7, 15]] + ([g0[2, 1], g0[2, 15]] if nm == "ombro_1" else []), rt, latao)
        bainha(q, 0.0060)
        baixa(q, (0, 3, 6, 8) if nm == "ombro_1" else (2, 5, 8), (0, 2, 4, 6, 8, 10, 12, 14, 16))
        q.cobre = True; q.flags |= 2
        ps.append(q)
    # ---- bracadeiras
    bs = bc.bracadeiras(c, cor_tira=(64, 37, 26), tt=(0.560, 0.815), mat=couro_mat((90, 53, 36)), cor_fiv=latao, pad=0.0080, larg=0.0112 * e, fiv=(0.029 * e, 0.033 * e), t0=0.43, t1=0.955)
    for b_ in bs:
        linha_borda(b_)
    bracos_iguais(c)
    # ---- o pano por baixo do saiote vira malha de aneis
    linho = mats["camisa"]; aco = malha_mat((104, 98, 90), (20, 17, 15), 0.0270, 0.0200, 0.45, barra=False)

    def camisa_e_malha(cc):
        o = linho(cc)
        k = (cc.isl < 2) & (cc.mu[:, 1] < ym)
        if k.any():
            o2 = aco(cc)
            o[k] = o2[k]
        return o
    mats["camisa"] = camisa_e_malha
    camisa.k = metrica(camisa)
    camisa.gira = True; camisa.solta = True
    junta_tachas(c)


def no_aro(pc, zc, x, y):
    """ponto da face de fora de um aro na direcao x (azimute) e altura y"""
    az = np.arctan2(pc.P[:, 0], pc.P[:, 2] - zc)
    d = np.abs(np.angle(np.exp(1j * (az - x)))) * 0.17 + np.abs(pc.P[:, 1] - y)
    k = np.argsort(d)[:4]
    w = 1 / np.maximum(d[k], 1e-4)
    return (pc.P[k] * w[:, None]).sum(0) / w.sum()


# ======================================================================
#  cota de malha
# ======================================================================

def forro_curto(c, q, cor):
    """o forro escuro de tras do cinto fica so atras dele (a roupa justa nas costas deixava aparecer)"""
    a, r, t = c["Rb"].coords(q.P)
    h = c["sp"]["belt_h"] * 0.5 - 0.004
    q.P = c["Rb"].point(np.clip(a, -h, h), r, t)
    q.col = np.tile(np.asarray(cor, float), (len(q.P), 1))


def manga_por_dentro(c, manga, cobre, xm, folga=0.0075, solta=0.02):
    """a manga de baixo encolhe para dentro da boca da manga da cota (o pano so se abre depois dela)"""
    mu, lab = por_vertice(manga)
    x = np.abs(mu[:, 0])
    pp.hide_under(manga, [cobre], folga, reach=0.05, it=1)
    J = c["juntas"]
    for sd, k in (("l", 2), ("r", 3)):
        a, b = J("upperarm_" + sd), J("lowerarm_" + sd)
        ax = nrmz((b - a)[None])[0]
        m = lab == k
        P = manga.P[m]
        q = a + np.outer((P - a) @ ax, ax)
        d = P - q; r = np.linalg.norm(d, axis=1)
        f = sst(xm + solta + 0.03, xm + solta * 0.2, x[m])
        lim = np.where(f > 0, np.percentile(r[x[m] < xm + 0.01], 60), 1.0)
        r2 = r + (np.minimum(r, lim) - r) * f
        manga.P[m] = q + d * (r2 / np.maximum(r, 1e-6))[:, None]
    pp.hide_under(manga, [cobre], folga, reach=0.05, it=1)
    manga.N = geo.vnormals(manga.P, manga.T)


def corta_com_pesos(c, pc, f):
    P0, W0 = pc.P, pc.W
    cut_piece(pc, f)
    pc.W = c["bc"].near_w(pc.P, P0, W0, 4, 4)
    return pc


def espelha_textura(pc):
    """camisa simetrica: o lado direito usa a textura do esquerdo (a malha e cortada no meio da frente e das costas)"""
    x = pc.P[pc.T].reshape(-1, 3); uv = pc.uv[pc.A].reshape(-1, 2); mu = pc.mu[pc.A].reshape(-1, 2); pan = pc.pan[pc.A].ravel()
    lab = np.repeat(pc.isl, 3).astype(float)
    t = np.arange(len(x)).reshape(-1, 3)
    f = np.where(lab < 1.5, mu[:, 0], np.where(lab < 2.5, 1.0, -1.0))
    W = pc.W[pc.T].reshape(len(x), -1)
    x, t, (uv, mu, pan, lab, f, W) = pp.cut_mesh(x, t, [uv, mu, pan, lab, f, W], f)
    lado = np.where(f[t].mean(1) >= 0, 1, -1)
    isl = np.round(lab[t[:, 0]]).astype(int)
    s_ = np.zeros(len(x), int); s_[t.ravel()] = np.repeat(lado, 3)
    l_ = np.zeros(len(x), int); l_[t.ravel()] = np.repeat(np.where(isl == 3, 2, isl), 3)
    k = (s_ < 0) & (l_ < 2)
    uv = uv.copy(); uv[k, 0] *= -1
    fi, iv = pp.weld(x)
    pc.P, pc.T, pc.W = x[fi], iv[t], W[fi]
    kk = np.c_[np.round(uv, 6), l_, s_, iv]
    _, fa, ia = np.unique(kk, axis=0, return_index=True, return_inverse=True)
    pc.uv, pc.mu, pc.pan, pc.A = uv[fa], mu[fa], pan[fa], ia.ravel()[t]
    pc.isl, pc.side = np.where(isl == 3, 2, isl), lado
    ok = pp.drop_small(pc.P, pc.T)
    pc.T, pc.A, pc.isl, pc.side = pc.T[ok], pc.A[ok], pc.isl[ok], pc.side[ok]
    u = np.unique(pc.T); rm = np.zeros(len(pc.P), int); rm[u] = np.arange(len(u))
    pc.P, pc.T, pc.W = pc.P[u], rm[pc.T], pc.W[u]
    pc.N = geo.vnormals(pc.P, pc.T)
    pc.mirror = True
    return pc


def por_vertice(pc):
    """(molde, ilha) de cada vertice"""
    n = len(pc.P)
    mu = np.zeros((n, 2)); mu[pc.T.ravel()] = pc.mu[pc.A.ravel()]
    lab = np.full(n, 9); lab[pc.T.ravel()] = np.repeat(pc.isl, 3)
    return mu, lab


def engrossa(c, pc, off, it=5, cinto=True, abre=None):
    """malha de aneis: alisa os amassados finos do pano e sai do corpo por off; junto do cinto fica como esta"""
    n = len(pc.P)
    a, b, _, _ = lacos(pc.T)
    bd = np.zeros(n, bool); bd[a] = True
    k = np.ones(n)
    if cinto:
        h = np.abs(pc.P[:, 1] - c["sp"]["y_belt"])
        k = sst(c["sp"]["belt_h"] * 0.5 + 0.004, c["sp"]["belt_h"] * 0.5 + 0.050, h)
        k[por_vertice(pc)[1] > 1] = 1
    P = pc.P
    for _ in range(it):
        Q = assar.smooth_v(P, pc.T, 1, n)
        P = np.where((~bd)[:, None], P + (Q - P) * k[:, None], P)
    N = nrmz(assar.smooth_v(geo.vnormals(P, pc.T), pc.T, 3, n))
    o = off if abre is None else off + abre
    pc.P = P + N * (o * k)[:, None]
    pc.N = geo.vnormals(pc.P, pc.T)
    return pc


def debrum(nome, c, N, perfil, mat, dens=1.0, cima=(0, 1.0, 0)):
    """vivo de couro ao longo de um laco fechado c (n, 3); N = para fora do corpo em cada ponto. perfil: (fora, cima, n_fora, n_cima)"""
    c = np.asarray(c, float); N = nrmz(N)
    t = nrmz(np.roll(c, -1, 0) - np.roll(c, 1, 0))
    U = np.tile(np.asarray(cima, float), (len(c), 1)) if np.ndim(cima) == 1 else nrmz(cima)
    U = nrmz(U - (U * t).sum(1, keepdims=True) * t)
    O_ = nrmz(np.cross(t, U)); O_ *= np.sign((O_ * N).sum(1))[:, None]
    G = np.array([c + O_ * a + U * b for a, b, _, _ in perfil]); O = np.array([nrmz(O_ * p + U * q) for _, _, p, q in perfil])
    pc = grade(nome, G, mat, O, fecha=True, dens=dens)
    pc.N = O.reshape(-1, 3); pc.grade_ = (len(perfil), len(c))
    # borda = distancia ate as duas beiradas da faixa de fora
    v = np.r_[0, np.cumsum([np.hypot(perfil[i + 1][0] - perfil[i][0], perfil[i + 1][1] - perfil[i][1]) for i in range(len(perfil) - 1)])]
    pc.alt = v
    return pc


def laco_gola(sh, n=48, sobe=0.0):
    """volta fechada pela beirada do decote (a fenda da frente fica por baixo)"""
    x = pp.merge_seams(sh["cl"].x, sh["cl"].S)
    q = pp.neck_curve(sh, x)
    q = np.vstack([q, q[:1]])
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
    s = np.arange(n) / n * d[-1]
    q = np.stack([np.interp(s, d, q[:, i]) for i in range(3)], -1)
    q = pp.smooth_loop(q, 6)
    o = q - q.mean(0); o[:, 1] = 0
    return q + np.array([0, sobe, 0]), nrmz(o)


def ombreiras_par(c, nome, s0, s1, off0, off1, mat, rebites, rt, cor, th=0.006, linhas=(0, 3, 6, 8), colunas=(0, 2, 4, 6, 8, 10, 12, 14, 16), **kw):
    """a mesma placa nos dois ombros, com a mesma textura"""
    qs = []
    for sg in (1, -1):
        q = ombreira(c, nome, sg, s0, s1, off0, off1, mat=mat, th=0, nc=17, nl=9, **kw)
        # a coluna 0 e sempre a da frente
        g = q.P.reshape(9, 17, 3)
        crava(c, q, [g[i, j] for i, j in rebites], rt, cor)
        bainha(q, th)
        baixa(q, linhas, colunas)
        qs.append(q)
    qs[1].uv = qs[0].uv.copy(); qs[1].mu = qs[0].mu.copy()
    r = repete(nome, qs, mat)
    r.cobre = True; r.flags |= 2
    c["ps"].append(r)
    return r


def add_malha(c):
    bc, B, sp, cfg, ps, mats, sh = c["bc"], c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["sim"]["shirt"]
    camisa, m = c["camisa"], c["key"] == "m"
    e = 1.0 if m else 0.88
    yb = sp["y_belt"]
    latao = cfg["metal"]
    c["tachas"] = []
    xm = 0.462 if m else 0.405                                  # boca da manga da cota, no molde
    for q in ps:
        if q.name == "forro":
            forro_curto(c, q, (26, 25, 25))
    # ---- a manga comprida de baixo
    manga = clona(camisa, "manga", "manga"); manga.W = camisa.W.copy()
    corta_com_pesos(c, manga, lambda x, mu, lab: np.where(lab > 1.5, (xm - 0.050) - np.abs(mu[:, 0]), 1.0))
    manga.target = 330; manga.solta = True; manga.dens = 0.85
    ps.append(manga); mats["manga"] = mt.shirt_mat(cfg)
    # ---- a cota: tronco, meia manga e a fenda da frente
    yf = 0.990

    def f(x, mu, lab):
        manga_ = np.abs(mu[:, 0]) - xm
        fenda = (0.021 * e * np.clip((yf - mu[:, 1]) / (yf - sp["hem"]), 0, 1.2) - np.abs(mu[:, 0])) * (mu[:, 1] < yf) * (np.abs(lab) < 0.5)
        fenda = np.where((mu[:, 1] < yf) & (np.abs(lab) < 0.5), 0.021 * e * (yf - mu[:, 1]) / (yf - sp["hem"]) - np.abs(mu[:, 0]), -1.0)
        return np.where(lab > 1.5, manga_, fenda)
    corta_com_pesos(c, camisa, f)
    mu, lab = por_vertice(camisa)
    boca = 0.007 * sst(xm - 0.07, xm, np.abs(mu[:, 0])) * (lab > 1)
    engrossa(c, camisa, 0.0045, it=6, abre=boca)
    espelha_textura(camisa)
    mu, lab = por_vertice(camisa)
    cinto = c["Rb"].coords(camisa.P)[0]
    livre = ((lab > 1) & (np.abs(mu[:, 0]) > xm - 0.004)) | ((lab < 2) & (mu[:, 1] < yb - 0.045) & (np.abs(cinto) > sp["belt_h"] * 0.5 + 0.004))
    linha_borda(camisa, fora=None)
    bainha(camisa, 0.0080, nos=livre)
    manga_por_dentro(c, manga, camisa, xm)
    camisa.dens = 1.50; camisa.solta = True; camisa.gira = True
    camisa.target = 900
    # couro na frente da cava, com o cordao que fecha dos lados
    cota = malha_mat((176, 176, 174), (25, 24, 25), 0.0300 * (1 if m else 0.92), 0.0222 * (1 if m else 0.92), 0.16)
    tira = np.array([92, 58, 37.0])

    def cota_mat(cc):
        out = cota(cc)
        cv = camisa.cava(cc.mu); y = cc.mu[:, 1]
        dentro = mt.sst(-0.034 * e, -0.030 * e, cv) * mt.sst(sp["ya"] - 0.150 * e, sp["ya"] - 0.140 * e, y) * mt.sst(sp["ya"] + 0.085 * e, sp["ya"] + 0.075 * e, y) * (cc.isl < 2)
        sh_ = (0.36 + 0.64 * np.clip(cc.ao, 0, 1))
        co = tira * mt.leather(cc.P, 1.0, 5)[:, None] * sh_[:, None]
        z = np.mod(y / 0.030 + (cv + 0.017) / 0.034 * 1.0, 1.0)
        co = co * (1 - 0.45 * mt.line(z - 0.5, 0.22, 0.05))[:, None]
        co = co * (1 - 0.5 * mt.line(cv + 0.031 * e, 0.006, 0.002))[:, None]
        return mt.mix(out, co, dentro)
    mats["camisa"] = cota_mat
    camisa.k = metrica(camisa)
    # ---- aro de couro no decote
    q, o = laco_gola(sh, 48, 0.004)
    pf = [(0.0175, -0.0170, 0.85, -0.25), (0.0190, -0.0060, 1.0, 0.25), (0.0150, 0.0070, 0.75, 0.70), (0.0070, 0.0125, 0.1, 1.0), (-0.0010, 0.0080, -0.8, 0.6), (-0.0030, -0.0090, -1.0, 0.0)]
    pf = [(a * e, b * e, n1, n2) for a, b, n1, n2 in pf]
    g = debrum("gorjal", q, o, pf, "gorjal")
    g.W = c["cw"](g.P)
    baixa(g, range(6), tuple(range(0, 48, 3)), fecha=True)
    g.borda = lambda X, P=g.P.reshape(6, 48, 3): (np.minimum(np.linalg.norm(X[:, None] - P[0][None], axis=2).min(1), np.linalg.norm(X[:, None] - P[3][None], axis=2).min(1)),
                                                 np.linalg.norm(X[:, None] - P[1][None], axis=2).argmin(1) * 0.0115)
    mats["gorjal"] = couro_mat((84, 55, 36), dist=0.0125, brilha=0.45, patina=0.8)
    ps.append(g)
    # ---- ombreiras de couro com moldura e tachas
    c["surf_t"] = Surf([(camisa.P, camisa.T), (g.P, g.T)])

    def moldura(cc, out, base, sh_):
        d, s = cc.pc.borda(cc.P)
        out = out * (1 - 0.55 * mt.line(d - 0.0215, 0.0060))[:, None]
        return mt.mix(out, np.clip(base * 1.75 + 8, 0, 255) * (0.45 + 0.55 * sh_)[:, None], mt.line(d - 0.0165, 0.0045) * 0.55)
    r = ombreiras_par(c, "ombro", 0.032 * e, 0.172 * e, 0.0085, 0.0230, "ombro", ((1, 2), (6, 1), (1, 14), (6, 15)), 0.0105 * e, (150, 104, 62), phi=(-1.18, 1.18), canto=0.10, w=(0.62, 0.38), linhas=(0, 3, 6, 8))
    r.pinta = moldura
    mats["ombro"] = couro_mat((90, 59, 38), dist=0, brilha=0.50, patina=0.8)
    # ---- cinto: fivela quadrada, ponta com furos
    o, d, t = c["ring_at"](-0.06, 0.0, 0.0056)
    f_ = pp.buckle_piece("fivela", o, np.cross([0, 1.0, 0], d), (0, 1, 0), d, 0.070 * e, sp["belt_h"] + 0.022, 0.0100, 0.0065, latao)
    f_.W = c["cw"](f_.P); ps.append(f_)
    ponta_cinto(c, -0.06, 0.66, sp["belt_h"] * 0.42, furos=(0.26, 0.50, 0.74))
    # ---- punho de couro
    bs = bc.bracadeiras(dict(c, camisa=manga, ps_punho=None), cor_tira=(64, 41, 29), tt=(0.785,), mat=couro_mat((90, 59, 38), brilha=0.45, patina=0.8), cor_fiv=latao, pad=0.0078,
                        larg=0.0105 * e, fiv=(0.026 * e, 0.031 * e), t0=0.620, t1=0.960)
    for b_ in bs:
        linha_borda(b_)
    bracos_iguais(c)
    bc.borda(c, c["botas"].cut, cfg["cano"])
    junta_tachas(c)


# ======================================================================
#  armadura de aco
# ======================================================================

def arame(nome, q, N, r, cor, n=18):
    """vivo fino de metal em volta de um laco"""
    pf = [(r * 0.6, -r, 0.6, -0.8), (r * 1.3, 0.0, 1.0, 0.2), (r * 0.3, r * 0.9, 0.2, 1.0)]
    k = np.linspace(0, len(q), n, endpoint=False).astype(int)
    g = debrum(nome, q[k], N[k], pf, "")
    g.uv = g.mu = None; g.A = g.T.copy(); g.islands = []; g.mat = "metal"; g.flags = 32
    g.col = np.tile(np.asarray(cor, float), (len(g.P), 1))
    return g


def faixa_mat(base):
    """pano da faixa da cintura, com pregas"""
    base = np.array(base, float)

    def f(c):
        sh = mt.shade_factor(c, k_side=0.30, k_cur=1.3)
        col = base * mt.linen(c.uv[:, 0], c.uv[:, 1], 1.4, 9)[:, None] * (1 + 0.14 * mt.fbm3(c.P, 0.06, 33))[:, None]
        d, s = c.pc.borda(c.P)
        sh = sh * (1 + 0.20 * mt.sst(0.006, 0.0, d))
        return col * sh[:, None]
    return f


def bolsa_do_cinto(c, phi, w, h, D, surf, cor, cor_aba, metal, desce=0.0, perna="thigh_l"):
    bc, B, ps, mats, sp = c["bc"], c["B"], c["ps"], c["mats"], c["sp"]
    ytop = sp["y_belt"] - desce
    Z = np.array([np.sin(phi), 0, np.cos(phi)]); X = np.cross([0, 1.0, 0], Z)
    ys = np.linspace(ytop - h, ytop, 7); xs = np.linspace(-w / 2, w / 2, 9)
    O = np.array([X * a + np.array([0, y, 0]) + np.array([0, 0, -0.02]) + Z * 0.5 for a in xs for y in ys])
    hit, p, nn = surf.cast(O, -Z, 0.6)
    dep = np.percentile((p[hit] - np.array([0, 0, -0.02])) @ Z, 84)
    o = np.array([0, ytop - h / 2, -0.02]) + Z * (dep + 0.001)
    bag, flap = pp.satchel(o, X, (0, 1.0, 0), Z, w, h, D, flap=0.60)
    bag.target, flap.target = 112, 74
    WR = {"pelvis": 0.80, perna: 0.20}
    bag.W, flap.W = bc.rigid(B, len(bag.P), **WR), bc.rigid(B, len(flap.P), **WR)
    mats["bolsa"] = mt.bag_mat(cor); mats["aba"] = mt.flap_mat(cor_aba)
    ps.extend([bag, flap])
    zf = D + 0.0140
    pth = np.array([o + np.array([0, 1.0, 0]) * y + Z * z for y, z in ((h / 2 - h * 0.60 + 0.024, zf - 0.0045), (h / 2 - h * 0.60 + 0.006, zf - 0.002), (h / 2 - h * 0.60 - 0.010, zf - 0.0035), (h / 2 - h * 0.60 - 0.026, zf - 0.007))])
    fe = pp.ribbon_piece("fecho", pth, np.tile(Z, (4, 1)), 0.018, "cinto", th=0.003, dens=1.0, taper=np.array([0.95, 1, 1, 0.75]))
    fe.a0, fe.a1 = -0.009, 0.009
    fe.W = bc.rigid(B, len(fe.P), **WR); ps.append(fe)
    q = (pth[2] + Z * 0.0036)[None]
    c["tachas"].append(tachas("rebite", q, Z[None], 0.0068, metal, bc.rigid(B, 1, **WR)))


def avambraco(c, br, sg, nome, mat, t0, t1, meia=1.85, off=0.0080, abre=(0.011, 0.007), dirc=(0.85, 0.25, 0.35)):
    """chapa curva por cima da bracadeira de couro, do lado de fora do antebraco"""
    C, r, ts, ang, u, v, ax = br.fr
    fd = np.array(dirc) * [sg, 1, 1]
    af = np.arctan2(fd @ v, fd @ u)
    nl, nc = 9, 15
    q = np.linspace(-1, 1, nc); w = np.linspace(0, 1, nl)
    L = br.len / (ts[-1] - ts[0])
    G, O = np.zeros((nl, nc, 3)), np.zeros((nl, nc, 3))
    for i, k in enumerate(w):
        for j, x in enumerate(q):
            ta = t0 + 0.055 * x ** 2; tb = t1 - 0.030 * x ** 2
            t = ta + (tb - ta) * k
            fl = abre[0] * np.clip(1 - k / 0.30, 0, 1) ** 2 + abre[1] * np.clip((k - 0.75) / 0.25, 0, 1) ** 2
            p, rd = br.at(t, af + x * meia, off + fl + 0.004 * (1 - x ** 2))
            G[i, j], O[i, j] = p[0], rd[0]
    pc = grade(nome, G, mat, O)
    pc.grade_ = (nl, nc)
    linha_borda(pc)
    B = c["B"]
    BW = c["bc"].body_weights(B)
    sel = np.nonzero((B.vcls >= 1) & (np.sign(B.wP[:, 0]) == sg))[0]
    W = c["bc"].near_w(pc.P, c["bN"][sel], BW[sel], 8)
    pc.W = np.tile(W.mean(0), (len(W), 1)) * 0.6 + W * 0.4
    return pc


def punho_de_luva(c, br, sg, nome, mat):
    """boca larga da luva, virada para fora, por cima da bracadeira"""
    C, r, ts, ang, u, v, ax = br.fr
    L = br.len / (ts[-1] - ts[0]); n = 20
    a = np.arange(n) / n * 2 * np.pi - np.pi
    G, O = [], []
    for t, off, na in ((0.850, 0.0185, -0.5), (0.858, 0.0205, 0.0), (0.905, 0.0130, 0.35), (0.955, 0.0050, 0.35), (1.000, -0.0030, 0.2), (1.045, -0.0066, 0.1)):
        p, rd = br.at(min(t, ts[-1]), a, off)
        if t > ts[-1]:
            k = (t - ts[-1])
            c0 = p.mean(0); p = c0 + (p - c0) * (1 - 1.0 * k) + ax * k * L
        G.append(p); O.append(nrmz(rd + ax * na))
    pc = grade(nome, np.array(G), mat, np.array(O), fecha=True)
    pc.grade_ = (6, n)
    linha_borda(pc, fora=lambda P: ((P - br.at(0.90, 0.0, 0.0)[0][0]) @ ax) > 0.0)
    B = c["B"]; BW = c["bc"].body_weights(B)
    sel = np.nonzero((B.vcls >= 1) & (np.sign(B.wP[:, 0]) == sg))[0]
    pc.W = c["bc"].near_w(pc.P, c["bN"][sel], BW[sel], 8)
    baixa(pc, (0, 1, 3, 5), (0, 2, 4, 6, 8, 10, 12, 14, 16, 18), fecha=True)
    pc.flags |= 2
    return pc


def luvas(cor):
    """troca a pele das maos por couro (o sombreado da pele fica)"""
    def f(q):
        l = q.col @ np.array([0.30, 0.59, 0.11]); l = l / np.percentile(l, 80)
        q.col = np.clip(np.asarray(cor, float)[None] * np.clip(l, 0.45, 1.15)[:, None], 0, 255)
        q.flags &= ~8
    return f


def add_aco(c):
    bc, B, sp, cfg, ps, mats, sh = c["bc"], c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["sim"]["shirt"]
    camisa, m = c["camisa"], c["key"] == "m"
    e = 1.0 if m else 0.88
    yb = sp["y_belt"]
    latao = cfg["metal"]; ferro = (150, 152, 156)
    COU = (82, 53, 35)
    c["tachas"] = []
    for q in ps:
        if q.name == "forro":
            forro_curto(c, q, (24, 23, 23))
    cava = c["inteira"].cava
    yh = 0.822 if m else 0.826                                  # barra da cota, no molde
    yf = 0.995
    meia = lambda y: 0.024 * e * (yf - y) / (yf - sp["hem"])
    # ---- cota sem mangas por cima do gibao
    cota = clona(camisa, "cota", "cota"); cota.W = camisa.W.copy()

    def f(x, mu, lab):
        cv = cava(mu)
        o = np.where(lab > 1.5, 1.0, np.where(cv < -0.9, -0.2, cv + 0.002))
        o = np.maximum(o, np.where((mu[:, 1] < yf) & (np.abs(lab) < 0.5), meia(mu[:, 1]) + 0.004 - np.abs(mu[:, 0]), -1.0))
        return np.maximum(o, yh - mu[:, 1])
    corta_com_pesos(c, cota, f)
    engrossa(c, cota, 0.0062, it=6)
    espelha_textura(cota)
    mu, lab = por_vertice(cota)
    linha_borda(cota)
    bainha(cota, 0.0075, nos=(mu[:, 1] < yb - 0.045) & (np.abs(c["Rb"].coords(cota.P)[0]) > sp["belt_h"] * 0.5 + 0.004))
    cota.dens, cota.solta, cota.gira, cota.target, cota.cobre = 1.45, True, True, 620, True
    cota.k = metrica(cota)
    mats["cota"] = malha_mat((142, 138, 132), (21, 19, 18), 0.0275 * (1 if m else 0.92), 0.0204 * (1 if m else 0.92), 0.30)
    ps.append(cota)

    # ---- do gibao ficam as mangas e a barra
    def g(x, mu, lab):
        cv = np.where(lab > 1.5, 1.0, cava(mu))
        cv = np.where(cv < -0.9, -0.2, cv)
        fora = np.minimum(mu[:, 1] - (yh + 0.026), -(cv + 0.040))
        fenda = np.where((mu[:, 1] < yf) & (np.abs(lab) < 0.5), meia(mu[:, 1]) - np.abs(mu[:, 0]), -1.0)
        return np.where(lab > 1.5, -1.0, np.maximum(fora, fenda))
    corta_com_pesos(c, camisa, g)
    for _ in range(2):
        pp.hide_under(camisa, [cota], 0.0080, reach=0.06, it=1, sel=por_vertice(camisa)[1] < 2)
        camisa.N = geo.vnormals(camisa.P, camisa.T)
    camisa.N = geo.vnormals(camisa.P, camisa.T)
    mu, lab = por_vertice(camisa)
    linha_borda(camisa)
    bainha(camisa, 0.0060, nos=(lab < 2) & (mu[:, 1] < yh + 0.02))
    camisa.target, camisa.solta = 700, True
    pano = mt.shirt_mat(cfg)
    vivo, camurca = np.array(COU, float) * 1.12, np.array([80, 63, 42.0])

    def gibao(cc):
        o = pano(cc)
        k = (cc.isl < 2) & (cc.mu[:, 1] < yh + 0.05)
        if k.any():
            x, y = cc.mu[:, 0], cc.mu[:, 1]
            sh_ = mt.shade_factor(cc, k_side=0.3, k_cur=1.0)
            q = camurca * mt.suede(cc.P, 1.0, 4)[:, None] * sh_[:, None]
            d = y - sp["hem"]
            d = np.where(cc.pan < 0.5, np.minimum(d, np.abs(x) - meia(y)), d)       # vivo tambem na fenda da frente
            v = vivo * mt.leather(cc.P, 1.0, 8)[:, None] * sh_[:, None]
            q = mt.mix(q, v, mt.sst(0.0335, 0.0310, d))
            q = q * (1 - 0.50 * mt.line(d - 0.0345, 0.0070))[:, None]
            on = (np.mod(x + y, 0.0240) < 0.0150).astype(float)
            q = mt.mix(q, np.clip(vivo * 1.7, 0, 255) * sh_[:, None], mt.line(d - 0.0255, 0.0050) * on * 0.85)
            q = mt.mix(q, np.clip(vivo * 1.8, 0, 255) * sh_[:, None], mt.sst(0.0075, 0.003, d) * 0.45)
            o[k] = q[k]
        return o
    mats["camisa"] = gibao
    # ---- gola alta de couro com o recorte da frente e o vivo de aco na base
    gl = pp.band_collar(sh, H=0.056 * e, open_=0.022, lean=0.03, th=0.0055, name="gorjal")
    gl.target = 150; gl.W = c["cw"](gl.P); gl.flags |= 2
    G = gl.P.reshape(7, 50, 3)
    ref = np.vstack([G[2], G[3], G[:4, 0], G[:4, -1]])
    gl.borda = lambda X: (np.linalg.norm(X[:, None] - ref[None], axis=2).min(1), np.linalg.norm(X[:, None] - G[1][None], axis=2).argmin(1) * 0.0105)
    gl.mat = "gorjal"; ps.append(gl); mats["gorjal"] = couro_mat(np.array(COU) * 1.02, dist=0.0110, brilha=0.45, patina=0.8)
    q, o = laco_gola(sh, 54, 0.004)
    ar_ = arame("vivo", q + o * 0.006, o, 0.0062 * e, (164, 166, 168)); ar_.W = c["cw"](ar_.P); ps.append(ar_)
    # ---- correia atravessada no peito, que entra por baixo da faixa
    tro = Surf([(cota.P, cota.T[(cota.P[cota.T][:, :, 1].mean(1) > yb + 0.005)])])
    def gancho(phi, y):
        r_ = tro.radial(np.array([phi]), np.array([y]), (0, 0, -0.02))[0]
        return np.array([np.sin(phi) * (r_ + 0.002), y, -0.02 + np.cos(phi) * (r_ + 0.002)])
    hf, hb_ = gancho(0.66, yb + 0.032 * e), gancho(2.42, yb + 0.032 * e)
    top = (-0.112, 1.560, -0.05) if m else (-0.098, 1.497, -0.05)
    pth, nn = bc.strap_path(tro, top, hf, hb_, n=27, off=0.0040)
    al = pp.ribbon_piece("alca", pth, nn, 0.042 * e, "alca", th=0.0042, dens=0.85)
    al.W = c["cw"](al.P); linha_borda(al); al.target = 150
    mats["alca"] = couro_mat(COU, dist=0.0095, brilha=0.40, patina=0.8)
    ps.append(al)
    # ---- faixa azul por baixo do cinto
    zc = -0.02
    surf = Surf([(cota.P, cota.T), (camisa.P, camisa.T[camisa.isl < 2]), (c["calca"].P, c["calca"].T), (al.P, al.T)])
    topo = lambda x: yb + (0.050 + 0.006 * np.sin(x * 2 + 0.6)) * e
    base = lambda x: yb - (0.054 + 0.007 * np.sin(x * 3 - 0.8)) * e
    fx = aro(c, "faixa", topo, base, 0.0042, nc=48, nl=13, surf=surf, mat="faixa", reto=0.2)
    az, r = np.arctan2(fx.P[:, 0], fx.P[:, 2] - zc), np.hypot(fx.P[:, 0], fx.P[:, 2] - zc)
    rb = raio_cinto(c, zc)(az) - 0.0022
    dy = fx.P[:, 1] - yb
    k = sst(sp["belt_h"] * 0.5 + 0.018, sp["belt_h"] * 0.5 + 0.002, np.abs(dy))
    r = r + 0.0038 * np.sin(dy / e * 300 + 2.2 * np.sin(az * 2.0) + 1.1 * np.sin(az * 5.0)) * (1 - k) + 0.0035 * (1 - k)
    r = r * (1 - k) + rb * k
    fx.P = np.c_[np.sin(az) * r, fx.P[:, 1], zc + np.cos(az) * r]
    fx.N = nrmz(geo.vnormals(fx.P, fx.T)); fx.N *= np.sign((fx.N * np.c_[np.sin(az), 0 * az, np.cos(az)]).sum(1))[:, None]
    linha_borda(fx)
    q = sst(yb - 0.01, yb + 0.05, fx.P[:, 1])[:, None]
    W = np.zeros((len(fx.P), len(B.sk.names))); W[:, B.idx["pelvis"]] = 1
    fx.W = W * (1 - q) + c["wtronco"](fx.P) * q
    bainha(fx, 0.0050)
    baixa(fx, (0, 2, 4, 8, 10, 12), tuple(range(0, 48, 2)), fecha=True)
    fx.cobre = True
    ps.append(fx); mats["faixa"] = faixa_mat((38, 62, 106))
    pp.hide_under(cota, [fx, al], 0.0050, reach=0.03, it=2)
    # ---- cinto, fivela, ponta, tira pendurada e bolsa
    o, d, t = c["ring_at"](-0.05, 0.0, 0.0056)
    f_ = pp.buckle_piece("fivela", o, np.cross([0, 1.0, 0], d), (0, 1, 0), d, 0.074 * e, sp["belt_h"] + 0.016, 0.0085, 0.0060, latao)
    f_.W = c["cw"](f_.P); ps.append(f_)
    ponta_cinto(c, -0.05, 0.66, sp["belt_h"] * 0.40, furos=(0.24, 0.46))
    surf = Surf([(cota.P, cota.T), (c["calca"].P, c["calca"].T)])
    su3 = Surf([(cota.P, cota.T), (camisa.P, camisa.T[camisa.isl < 2]), (fx.P, fx.T)])
    c2 = dict(c, surf=surf, camisa=cota)
    ra = bc.rabicho(c2, -0.40, 0.205 * e, 0.036 * e, off=0.0075, drift=-0.004)
    linha_borda(ra)
    crava(c, ra, [ra.P.reshape(5, -1, 3)[2, j] for j in (-2, -5)], 0.0072 * e, (176, 174, 168))
    ra.mat = "tira"; mats["tira"] = couro_mat(COU, dist=0.0088, brilha=0.4, patina=0.8)
    ps.append(ra)
    bolsa_do_cinto(c, 0.98, 0.122 * e, 0.118 * e, 0.046 * e, su3, (96, 62, 39), (90, 57, 36), latao, desce=0.020)
    # ---- ombreiras de aco: aba de baixo e cupula
    c["surf_t"] = Surf([(camisa.P, camisa.T), (cota.P, cota.T), (al.P, al.T)])
    ombreiras_par(c, "lame", 0.118 * e, 0.222 * e, 0.0165, 0.0290, "aco", ((7, 1), (7, 15)), 0.0080 * e, (178, 178, 176), phi=(-1.36, 1.36), canto=0.22, w=(0.28, 0.72), linhas=(1, 3, 6, 8), colunas=(0, 2, 5, 8, 11, 14, 16))
    ombreiras_par(c, "domo", 0.012 * e, 0.172 * e, 0.0120, 0.0390, "aco", ((7, 1), (7, 15), (2, 1), (2, 15)), 0.0085 * e, (182, 182, 180), phi=(-1.60, 1.60), canto=0.20, w=(0.58, 0.42), bojo=0.0130, topo=0.010, linhas=(0, 1, 3, 5, 7, 8))
    mats["aco"] = aco_mat(ferro)
    # ---- bracos: couro, chapa e luva
    bs = bc.bracadeiras(dict(c, ps_punho=None), tt=(), mat=couro_mat((74, 48, 32), brilha=0.4, patina=0.7), cor_fiv=latao, pad=0.0082, larg=0.0105 * e, fiv=(0.026 * e, 0.030 * e), t0=0.355, t1=0.955)
    for sg, b_ in zip((1, -1), bs):
        linha_borda(b_)
        q = avambraco(c, b_, sg, "chapa_" + "lr"[sg < 0], "aco", 0.470, 0.850)
        g_ = q.P.reshape(9, 15, 3)
        crava(c, q, [g_[i, j] for i, j in ((1, 2), (1, 12), (7, 2), (7, 12))], 0.0066 * e, (180, 180, 178))
        bainha(q, 0.0050); baixa(q, (0, 2, 6, 8), (0, 3, 5, 7, 9, 11, 14)); q.flags |= 2
        ps.append(q)
        ps.append(punho_de_luva(c, b_, sg, "luva_" + "lr"[sg < 0], "luva"))
    mats["luva"] = couro_mat((84, 55, 36), dist=0.0105, brilha=0.4, patina=0.8)
    bracos_iguais(c, ("bracadeira", "tirinha", "fiv", "chapa", "luva"))
    c["maos"] = luvas((82, 54, 36))
    bc.borda(c, c["botas"].cut, cfg["cano"]) if c["botas"].__dict__.get("cut") and cfg.get("cano") else None
    junta_tachas(c)


# ======================================================================
#  mortos-vivos: roupa de lavrador, suja e gasta, descalcos
# ======================================================================
PELE_Z = (156, 121, 91)
SUJO = (66, 46, 31)


def corpo_do_jogo(c, nome, troca=()):
    """malha do jogo (homem) vestida na pose da simulacao, com pesos completos; troca: [(osso, osso)] antes de vestir"""
    B = c["B"]
    g = pp.game_mesh("hero_m_" + nome, c["src"])
    P, T = g["pos"], g["tri"].astype(int)
    wb = g["wb"].astype(int); w = g["ww"] / 255.0
    W = np.zeros((len(P), len(B.sk.names)))
    np.add.at(W, (np.arange(len(P)), wb[:, 0]), w); np.add.at(W, (np.arange(len(P)), wb[:, 1]), 1 - w)
    for a, b in troca:
        W[:, B.idx[b]] += W[:, B.idx[a]]; W[:, B.idx[a]] = 0
    M = np.einsum("nb,bij->nij", W, c["S"])
    Q = np.einsum("nij,nj->ni", M, np.c_[P, np.ones(len(P))])[:, :3]
    return Q, T, W, g["col"], g["flg"].astype(int), P


def pedaco(nome, P, T, W, sel):
    """triangulos sel numa peca, com os vertices repetidos soldados"""
    t = T[sel]; u = np.unique(t); r = np.zeros(len(P), int); r[u] = np.arange(len(u))
    fi, inv = pp.weld(P[u], 2e-5)
    q = Piece(nome, P[u][fi], inv[r[t]], mat=nome)
    ok = pp.drop_small(q.P, q.T); q.T = q.T[ok]; q.A = q.T.copy(); q.isl = np.zeros(len(q.T), int)
    q.N = geo.vnormals(q.P, q.T); q.W = W[u][fi]
    return q


def planta(q, ilhas, uvs, qual):
    """atributos por ilha: qual[t] = ilha do triangulo t; uvs[k] = uv (metros) de cada vertice naquela ilha"""
    n = len(q.P)
    A = q.T + (qual * n)[:, None]
    UV = np.vstack(uvs)
    u = np.unique(A); r = np.zeros(len(UV), int); r[u] = np.arange(len(u))
    q.uv = UV[u]; q.mu = q.uv.copy(); q.A = r[A]; q.isl = qual.astype(int); q.islands = list(ilhas)
    return q


def pele_mat(base=PELE_Z, seed=61, suj=0.5, extra=None):
    """pele de morto: manchada, com veias, terra e sujeira velha"""
    base = np.array(base, float); terra = np.array(SUJO, float)

    def f(c):
        P = c.P
        g1, g2, g3 = mt.fbm3(P, 0.085, seed), mt.fbm3(P, 0.030, seed + 1), mt.noise3(P, 0.0085, seed + 2)
        col = base * (1 + 0.10 * g1 + 0.09 * g2 + 0.07 * g3)[:, None]
        col = mt.mix(col, np.array([126, 118, 96.0]) * (1 + 0.08 * g3)[:, None], mt.sst(0.0, 0.7, -g1 + 0.3 * g2) * 0.55)        # livor
        v = np.abs(mt.fbm3(P + 0.7, 0.045, seed + 5))
        col = mt.mix(col, np.array([92, 78, 80.0]), mt.sst(0.055, 0.0, v) * 0.28)
        sh = (0.40 + 0.60 * np.clip(c.ao, 0, 1)) * (0.86 + 0.14 * c.sky) * np.clip(1 + 1.6 * c.cur, 0.62, 1.25)
        hm = lambda N: 0.66 + 0.34 * (0.5 + 0.5 * N[:, 1])
        sh = sh * np.clip((hm(c.N) / hm(c.Nl)) ** 1.8, 0.7, 1.35)
        d = mt.sst(0.62 - suj, 1.05 - suj * 0.8, 0.5 + 0.55 * mt.fbm3(P, 0.055, seed + 9) + 0.30 * mt.noise3(P, 0.012, seed + 10) - 1.2 * np.clip(c.cur, -0.2, 0.2))
        out = mt.mix(col, terra * (1 + 0.15 * g3)[:, None], d * 0.72)
        if extra:
            out = extra(c, out)
        return out * sh[:, None]
    return f


def cabeca_zumbi(c):
    """cabeca com textura propria: orbitas fundas, sobrancelha, barba rala; olhos leitosos; cabelo curto e desgrenhado"""
    from scipy.spatial import cKDTree
    B, ps, mats = c["B"], c["ps"], c["mats"]
    H = c["juntas"]("Head")
    P, T, W, col, flg, Pb = corpo_do_jogo(c, "e19_l0", (("ball_leaf_l", "Head"),))
    # a parte de dentro da boca e da garganta fica de fora (na malha reduzida ela furava o queixo)
    bv = geo.BVH(P, T)
    cen = P[T].mean(1); fn = nrmz(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]))
    tri, t, _ = bv.rays(cen + fn * 0.0006, fn, 0.0, 0.05)
    r_ = cen - H
    dentro = (tri >= 0) & (np.abs(r_[:, 0]) < 0.050) & (r_[:, 1] > -0.085) & (r_[:, 1] < 0.062) & (r_[:, 2] > -0.03)
    q = pedaco("cabeca", P, T, W, ((flg & 8) > 0) & ~dentro)
    zc = H[2] + 0.004
    az = np.arctan2(q.P[:, 0], q.P[:, 2] - zc)
    a3 = az[q.T]
    volta = (a3.max(1) - a3.min(1)) > np.pi
    g = lambda a: np.sign(a) * (np.minimum(np.abs(a), 1.75) + 0.30 * np.maximum(np.abs(a) - 1.75, 0)) * 0.086
    y = q.P[:, 1] - H[1]
    v = np.where(y > 0.165, 0.165 + (y - 0.165) * 0.6, y); v = np.where(v < -0.02, -0.02 + (v + 0.02) * 0.7, v)
    # debaixo do queixo a superficie e quase horizontal: abre ela para baixo (senao cai em cima do queixo na textura)
    rr = np.hypot(q.P[:, 0], q.P[:, 2] - zc)
    v = v + 0.95 * np.minimum(rr - 0.088, 0) * sst(0.040, 0.004, y) * sst(1.9, 1.2, np.abs(az))
    planta(q, ["rosto", "nuca"], [np.c_[g(az), v], np.c_[g(np.where(az < 0, az + 2 * np.pi, az)), v]], volta.astype(int))
    # os que cruzam a nuca entram na mesma ilha (a volta segue para a direita)
    q.isl[:] = 0; q.islands = ["rosto"]
    q.dens = 1.85; q.target = 470; q.solta = True
    # sobrancelhas, olhos e boca da malha original guiam a pintura
    def nuvem(sel):
        t = P[T[sel]]
        return np.vstack([t[:, 0], t[:, 1], t[:, 2], t.mean(1)])
    sob = (flg & 16) > 0
    ys = P[T][:, :, 1].mean(1)
    olho = (flg & 1) > 0
    oc = [P[np.unique(T[olho & (np.sign(P[T][:, :, 0].mean(1)) == sg)])].mean(0) for sg in (1, -1)]
    cima = sob & (ys > oc[0][1] + 0.012)
    kb = cKDTree(nuvem(cima)); ko = cKDTree(nuvem(olho))
    boca = np.array([0, H[1] + 0.045, 0.0])
    lab = (flg & 8) > 0
    cc_ = col.astype(float); verm = lab & (cc_[:, 0] - cc_[:, 1] > np.percentile((cc_[:, 0] - cc_[:, 1])[lab], 93)) & (np.abs(P[T][:, :, 0].mean(1)) < 0.032) & (ys < oc[0][1] - 0.045) & (P[T][:, :, 2].mean(1) > H[2] + 0.085)
    kl = cKDTree(nuvem(verm)) if verm.any() else None

    def rosto(cc, out):
        X = cc.P
        y = X[:, 1] - H[1]
        for o in oc:                                          # olheiras fundas
            l = np.linalg.norm((X - o) / np.array([0.026, 0.021, 0.040]), axis=1)
            out = mt.mix(out, np.array([46, 32, 27.0]), mt.sst(1.40, 0.60, l) * 0.62)
        d, _ = kb.query(X)
        out = mt.mix(out, np.array([34, 26, 21.0]), mt.sst(0.0050, 0.0018, d) * 0.85)
        if kl is not None:
            d, _ = kl.query(X)
            out = mt.mix(out, np.array([104, 66, 56.0]), mt.sst(0.0055, 0.0015, d) * 0.75)
        # barba rala: queixo, maxilar e bigode
        fr = X[:, 2] - H[2]
        ja = mt.sst(0.066, 0.048, y) * mt.sst(-0.030, -0.005, y) * mt.sst(0.004, 0.034, fr)
        big = mt.sst(0.076, 0.066, y) * mt.sst(0.050, 0.058, y) * mt.sst(0.036, 0.024, np.abs(X[:, 0])) * (fr > 0.08)
        gr = 0.55 + 0.45 * mt.noise3(X, 0.0055, 91)
        out = mt.mix(out, np.array([52, 40, 32.0]), np.clip(np.maximum(ja, big), 0, 1) * gr * 0.62)
        # couro cabeludo debaixo do cabelo
        ck = mt.sst(0.150, 0.172, y + 0.05 * np.clip(-fr / 0.09, 0, 1.2) * 1.4)
        return mt.mix(out, np.array([44, 33, 26.0]), ck * 0.85)
    mats["cabeca"] = pele_mat(PELE_Z, 61, 0.42, rosto)
    ps.append(q)
    # ---- olhos leitosos
    for sg, o in zip((1, -1), oc):
        sel = olho & (np.sign(P[T][:, :, 0].mean(1)) == sg)
        t = P[T[sel]].reshape(-1, 3); r = np.percentile(np.linalg.norm(t - o, axis=1), 60)
        zf = np.percentile(t[:, 2], 97)
        rows, O = [], []
        for y_ in (-0.62, 0.0, 0.62):
            for x_ in (-0.92, 0.0, 0.92):
                z_ = np.sqrt(max(0.0, 1 - 0.55 * x_ ** 2 - 0.45 * y_ ** 2))
                rows.append([o[0] + r * x_, o[1] + r * y_, o[2] + (zf - o[2]) * z_ - 0.0006]); O.append([x_, y_, 1.2])
        e_ = pp.grid("olho_" + "lr"[sg < 0], np.array(rows).reshape(3, 3, 3), np.zeros((3, 3, 2)), np.array(O).reshape(3, 3, 3), "olho")
        e_.uv = e_.mu = None; e_.A = e_.T.copy(); e_.islands = []; e_.N = nrmz(np.array(O))
        k = np.linalg.norm(np.array(O)[:, :2], axis=1)
        e_.col = np.array([196, 200, 192.0])[None] * (1 - 0.30 * k / 1.2)[:, None]
        e_.flags = 4
        e_.W = np.zeros((9, W.shape[1])); e_.W[:, B.idx["Head"]] = 1
        ps.append(e_)
    # ---- escuro por tras dos labios (a boca fica entreaberta)
    if verm.any():
        lb = P[np.unique(T[verm])]; cb = lb.mean(0); zb = np.percentile(lb[:, 2], 40)
        f_ = np.array([[-0.024, -0.012, -0.016], [0.024, -0.012, -0.016], [0.024, 0.012, -0.016], [-0.024, 0.012, -0.016], [0.0, -0.013, -0.004], [0.0, 0.013, -0.004]]) + [0, cb[1], zb - 0.004]
        b_ = Piece("boca", f_, np.array([[0, 4, 5], [0, 5, 3], [4, 1, 2], [4, 2, 5]]), mat="boca", col=np.tile([26, 15, 13.0], (6, 1)), N=np.tile([0, 0, 1.0], (6, 1)))
        b_.W = np.zeros((6, W.shape[1])); b_.W[:, B.idx["Head"]] = 1
        ps.append(b_)
    # ---- cabelo
    P, T, W, col, flg, Pb = corpo_do_jogo(c, "p2_l0")
    h = pedaco("cabelo", P, T, W, np.ones(len(T), bool))
    n = nrmz(h.P - (H + [0, 0.10, -0.01]))
    dz = mt.noise3(h.P, 0.022, 7) * 0.0075 + mt.noise3(h.P, 0.010, 8) * 0.0040
    h.P = h.P + n * dz[:, None]
    h.N = geo.vnormals(h.P, h.T)
    ct = H + np.array([0, 0.105, -0.005])
    alto = nrmz(np.array([[0.10, 0.96, -0.26]]))[0]              # redemoinho: os fios saem daqui
    # ---- textura: mapa em volta do redemoinho (raio = angulo), fios radiais
    e1 = nrmz(np.cross([0, 0, 1.0], alto)[None])[0]; e2 = np.cross(alto, e1)
    def mapa(P):
        d = nrmz(P - ct); th = np.arccos(np.clip(d @ alto, -1, 1)); ph = np.arctan2(d @ e2, d @ e1)
        return np.c_[np.cos(ph), np.sin(ph)] * (th * 0.092)[:, None]
    h.uv = mapa(h.P); h.mu = h.uv.copy(); h.A = h.T.copy(); h.islands = ["cabelo"]; h.isl = np.zeros(len(h.T), int); h.mat = "cabelo"
    h.target = 170; h.dens = 0.90
    pp.hide_under(q, [h], 0.0075, reach=0.03, it=0)
    ps.append(h)

    def fios(cc):
        d = nrmz(cc.P - ct); th = np.arccos(np.clip(d @ alto, -1, 1)); ph = np.arctan2(d @ e2, d @ e1)
        # mechas: ruido fino em volta, comprido ao longo do fio
        onda = ph + 0.16 * np.sin(th * 5.0 + 1.3) + 0.10 * mt.noise3(cc.P, 0.030, 5)
        k = 9.0
        m1 = mt.noise3(np.c_[np.cos(onda) * k, np.sin(onda) * k, th * 1.1], 1.0, 31)
        m2 = mt.noise3(np.c_[np.cos(onda) * 2.6 * k, np.sin(onda) * 2.6 * k, th * 2.0], 1.0, 32)
        l = 0.74 + 0.42 * m1 + 0.34 * m2 + 0.10 * mt.fbm3(cc.P, 0.03, 33)
        sh = (0.45 + 0.55 * np.clip(cc.ao, 0, 1)) * (0.80 + 0.25 * np.clip(cc.N[:, 1], 0, 1))
        return np.array([62, 47, 36.0])[None] * (np.clip(l, 0.22, 1.7) * sh)[:, None]
    mats["cabelo"] = fios
    # ---- mechas soltas: franja na testa, temporas, nuca e alto da cabeca (duas faces por mecha)
    rs = np.random.RandomState(11)
    bv = geo.BVH(h.P, h.T)
    alvos = [(x, 0.62 + 0.10 * np.cos(x * 5), 0.80) for x in np.linspace(-0.62, 0.62, 9)]            # franja
    alvos += [(sg * 0.95, y, z) for sg in (1, -1) for y, z in ((0.10, 0.30), (0.02, -0.05))]          # temporas
    alvos += [(x, -0.42, -0.86) for x in (-0.55, -0.20, 0.18, 0.52)]                                  # nuca
    n_baixo = len(alvos)
    alvos += [(0.30, 0.90, 0.25), (-0.38, 0.88, 0.15), (0.05, 0.95, -0.25), (0.55, 0.72, -0.30), (-0.60, 0.68, -0.25), (0.0, 0.70, -0.70), (0.42, 0.80, 0.42), (-0.15, 0.85, 0.50)]
    Q, QT, QN, QC, QU = [], [], [], [], []
    off = 0
    for i, d in enumerate(alvos):
        d = nrmz(np.array([d], float) + rs.normal(0, 0.05, (1, 3)))
        tri, t, _ = bv.rays(ct[None] + d * 0.25, -d, 0.0, 0.25)
        if tri[0] < 0:
            continue
        d = d[0]; p = ct + d * (0.25 - t[0])
        if i < n_baixo:
            cai = nrmz(np.array([[0.30 * d[0] + rs.normal(0, 0.30), -1.0, 0.25 * np.sign(d[2])]]))[0]; L = 0.038 + 0.022 * rs.rand(); lg = 0.0100
        else:
            cai = nrmz(np.array([[d[0] * 0.8 + rs.normal(0, 0.35), 0.55, d[2] * 0.7 + rs.normal(0, 0.25)]]))[0]; L = 0.024 + 0.014 * rs.rand(); lg = 0.0090
        lado = nrmz(np.cross(cai, d)[None])[0] * lg
        a = p - d * 0.004 - cai * L * 0.25
        m_ = p + cai * L * 0.45 + d * 0.0065; b = p + cai * L + d * (0.003 if i < n_baixo else 0.0)
        X = np.array([a - lado, a + lado, m_ + lado * 0.55, m_ - lado * 0.55, b])
        Q.append(X); QT.append(np.array([[0, 1, 2], [0, 2, 3], [3, 2, 4]]) + off); off += 5
        QN.append(np.tile(d * 0.8 + [0, 0.4, 0], (5, 1)))
        QC.append(np.array([44, 33, 25.0])[None] * np.array([0.75, 0.75, 1.25, 0.95, 0.70])[:, None] * (0.85 + 0.35 * rs.rand()))
    mc = Piece("mechas", np.vstack(Q), np.vstack(QT), mat="mechas", col=np.vstack(QC), N=nrmz(np.vstack(QN)), flags=2)
    mc.W = np.zeros((len(mc.P), W.shape[1])); mc.W[:, B.idx["Head"]] = 1
    ps.append(mc)


def bracos_e_pes(c):
    """antebracos, maos e pes descalcos com a textura de pele"""
    B, ps, mats, J = c["B"], c["ps"], c["mats"], c["juntas"]
    P, T, W, col, flg, Pb = corpo_do_jogo(c, "p0_l0")
    cen = P[T].mean(1)
    # ---- braco esquerdo
    e, w_ = J("lowerarm_l"), J("hand_l")
    ax = nrmz((w_ - e)[None])[0]
    t_ = ((cen - e) @ ax) / np.linalg.norm(w_ - e)
    braco = np.array([n.startswith(("lowerarm", "hand", "index", "middle", "ring", "pinky", "thumb", "upperarm")) and n.endswith("_l") for n in B.sk.names])
    d = W[:, braco].sum(1)
    q = pedaco("maos", P, T, W, (d[T].min(1) > 0.5) & (t_ > -0.12))
    mao = q.P[((q.P - w_) @ ax) > 0.02]
    m0 = mao.mean(0); _, _, V = np.linalg.svd(mao - m0)
    n = V[2]; n = n - ax * (n @ ax); n = nrmz(n[None])[0]; lt = np.cross(ax, n)
    fn = nrmz(np.cross(q.P[q.T[:, 1]] - q.P[q.T[:, 0]], q.P[q.T[:, 2]] - q.P[q.T[:, 0]]))
    X = np.c_[(q.P - e) @ lt, -((q.P - e) @ ax)]
    planta(q, ["dorso", "palma"], [X, X * [-1, 1]], (fn @ n < 0).astype(int))
    q.target = 190; q.dens = 0.95
    q = par(c, q, "maos")
    ps.append(q); mats["maos"] = pele_mat(PELE_Z, 71, 0.62)
    # ---- pe esquerdo
    pe = np.array([n in ("foot_l", "ball_l", "ball_leaf_l", "calf_l") for n in B.sk.names])
    d = W[:, pe].sum(1)
    q = pedaco("pes", P, T, W, (d[T].min(1) > 0.5) & (P[T][:, :, 1].min(1) < 0.235))
    fn = nrmz(np.cross(q.P[q.T[:, 1]] - q.P[q.T[:, 0]], q.P[q.T[:, 2]] - q.P[q.T[:, 0]]))
    X = np.c_[q.P[:, 2], q.P[:, 1] - 0.45 * np.abs(q.P[:, 0] - q.P[:, 0].mean()) * (q.P[:, 1] < 0.10)]
    planta(q, ["fora", "dentro"], [X, X * [-1, 1]], (fn[:, 0] < 0).astype(int))
    q.target = 120; q.dens = 0.80
    q = par(c, q, "pes")
    ps.append(q); mats["pes"] = pele_mat(PELE_Z, 75, 0.78)


def peito_zumbi(c, q):
    """o pedaco de peito e pescoco que a gola aberta mostra, com a textura de pele"""
    H = c["juntas"]("Head")
    k = q.P[q.T][:, :, 1].mean(1) < H[1] - 0.058               # do queixo para cima ja e a cabeca
    q.T = q.T[k]; u = np.unique(q.T); r = np.zeros(len(q.P), int); r[u] = np.arange(len(u))
    q.P, q.N, q.W, q.T = q.P[u], q.N[u], q.W[u], r[q.T]
    cab = [x for x in c["ps"] if x.name == "cabeca"]
    pp.hide_under(q, cab, 0.0050, reach=0.03, it=0)
    planta(q, ["peito"], [q.P[:, :2].copy()], np.zeros(len(q.T), int))
    q.flags = 0; q.col = None; q.mat = "pescoco"; q.dens = 0.9
    c["mats"]["pescoco"] = pele_mat(PELE_Z, 79, 0.50)


def sujeira(c, out, claro, escuro, onde, seed, forca=0.8):
    """po claro e manchas escuras por cima do pano; onde = 0..1 (mais sujo perto de 1)"""
    n1, n2 = mt.fbm3(c.P, 0.075, seed), mt.noise3(c.P, 0.016, seed + 1)
    a = mt.sst(0.15, 0.75, 0.45 * n1 + 0.22 * n2 + onde * 0.75)
    l = out.mean(1, keepdims=True) / 90.0
    out = mt.mix(out, np.asarray(escuro, float) * (0.45 + 0.65 * l), a * forca)
    b = mt.sst(0.25, 0.80, mt.fbm3(c.P, 0.060, seed + 7) + 0.25 * mt.noise3(c.P, 0.010, seed + 8) + (onde - 0.5) * 0.4)
    return mt.mix(out, np.asarray(claro, float) * (0.45 + 0.65 * l), b * forca * 0.45)


def add_zumbi(c):
    bc, B, sp, cfg, ps, mats, sh = c["bc"], c["B"], c["sp"], c["cfg"], c["ps"], c["mats"], c["sim"]["shirt"]
    camisa, calca = c["camisa"], c["calca"]
    yb = sp["y_belt"]; ym = yb - sp["blouse"]
    couro, metal = (58, 40, 29), cfg["metal"]
    c["tachas"] = []
    ps[:] = [q for q in ps if q.name != "forro"]
    camisa.target = 560; calca.target = 330; calca.solta = camisa.solta = True
    corta_com_pesos(c, camisa, lambda x, mu, lab: np.where(lab < 1.5, ym - mu[:, 1], -1.0))          # por dentro da calca
    # vincos muito fundos da calca (virilha e coxa) ficam mais macios
    P = calca.P; n = len(P)
    k = sst(yb - 0.02, yb - 0.10, P[:, 1]) * sst(0.40, 0.55, P[:, 1])
    for _ in range(14):
        Q = assar.smooth_v(P, calca.T, 1, n); P = P + (Q - P) * k[:, None]
    calca.P = P; calca.N = geo.vnormals(calca.P, calca.T)
    # ---- camisa de botao: vista, botoes, bolso, terra
    pano = mt.shirt_mat(cfg); base = np.array(cfg["shirt"], float)

    def suja(cc):
        o = pano(cc)
        x, y = cc.mu[:, 0], cc.mu[:, 1]
        fr = (cc.pan < 0.5) & (cc.isl < 2)
        sh_ = (0.45 + 0.55 * np.clip(cc.ao, 0, 1))[:, None]
        abaixo = fr & (y < sp["nf"] - sp["slit"] * 0.80)
        o = o * (1 - 0.34 * (mt.line(x - 0.0185, 0.0060, 0.002) + mt.line(x + 0.0185, 0.0060, 0.002)) * abaixo)[:, None]
        for k in range(5):                                    # botoes
            r = np.hypot(x, y - (sp["nf"] - sp["slit"] - 0.012 - 0.074 * k))
            o = o * (1 - 0.50 * mt.sst(0.0115, 0.0065, r) * fr)[:, None]
            o = mt.mix(o, np.array([150, 134, 108]) * sh_, mt.sst(0.0074, 0.0045, r) * fr)
        dx, dy = np.abs(x - 0.108), y - 1.372                 # bolso do peito
        cx = np.maximum(dx - 0.043, np.maximum(-dy - 0.052, dy - 0.0))
        o = o * (1 - 0.32 * mt.line(cx, 0.0062, 0.002) * fr)[:, None]
        o = mt.mix(o, np.clip(base * 1.3, 0, 255) * sh_, mt.line(dy + 0.0085, 0.0048) * (dx < 0.043) * fr * 0.35)
        onde = 0.30 + 0.45 * mt.sst(1.36, 1.10, y) * (cc.isl < 2) + 0.35 * mt.sst(sp["xe"] - 0.14, sp["xe"], np.abs(x)) * (cc.isl > 1) + 0.25 * mt.sst(0.10, 0.0, np.abs(x)) * fr * mt.sst(1.45, 1.35, y)
        return sujeira(cc, o, (134, 108, 76), SUJO, onde, 101, 0.70)
    mats["camisa"] = suja
    # ---- calca de cintura alta com pregas, bolso e braguilha
    lona = mt.pants_mat(cfg); pb_ = np.array(cfg["pants"], float)

    def calca_mat(cc):
        o = lona(cc)
        P = cc.P
        fr = cc.N[:, 2] > 0.15
        y = P[:, 1]; x = np.abs(P[:, 0])
        for x0, dx in ((0.052, 0.012), (0.088, 0.016)):       # pregas do cos
            o = o * (1 - 0.42 * mt.line(x - x0 - dx * (yb - y) / 0.2, 0.0085, 0.003) * mt.sst(yb - 0.20, yb - 0.05, y) * fr)[:, None]
        o = o * (1 - 0.45 * mt.line(P[:, 0] + 0.012 - 0.03 * np.clip((0.955 - y) / 0.05, 0, 1) * (y < 0.955), 0.0065, 0.002) * (y > 0.905) * (y < yb) * fr)[:, None]
        s_ = (x - 0.125) * 0.80 + (y - (yb - 0.045)) * 0.42      # boca do bolso, inclinada
        o = o * (1 - 0.48 * mt.line(s_, 0.0070, 0.002) * (y > yb - 0.185) * (y < yb - 0.03) * (cc.N[:, 2] > -0.25))[:, None]
        onde = 0.25 + 0.55 * mt.sst(0.75, 0.20, y) + 0.25 * np.exp(-((y - 0.52) / 0.07) ** 2) * fr
        return sujeira(cc, o, (112, 84, 57), (38, 28, 21), onde, 131, 0.75)
    mats["calca"] = calca_mat
    # ---- barra da calca dobrada para fora
    mu = np.zeros(len(calca.P)); mu[calca.T.ravel()] = calca.mu[calca.A.ravel(), 1]
    yb0 = c["sim"]["pants"]["sp"]["yb"]
    usado = np.zeros(len(calca.P), bool); usado[calca.T] = True
    k = (calca.P[:, 0] > 0) & (mu < yb0 + 0.050) & usado
    X = calca.P[k]; c0 = X[mu[k] < yb0 + 0.012].mean(0)
    n = 24
    a = np.arange(n) / n * 2 * np.pi - np.pi
    az = np.arctan2(X[:, 0] - c0[0], X[:, 2] - c0[2]); r = np.hypot(X[:, 0] - c0[0], X[:, 2] - c0[2])
    pe = mu[k] < yb0 + 0.012
    yy = np.array([X[pe][np.argsort(np.abs(np.angle(np.exp(1j * (az[pe] - x)))))[:4], 1].mean() for x in a]); yy = pp.smooth_loop(yy[:, None], 3)[:, 0]
    G, O = [], []
    for h, dr, no in ((0.004, -0.006, (-0.5, -1.0)), (-0.003, 0.0050, (0.5, -0.9)), (0.006, 0.0090, (1.0, -0.2)), (0.030, 0.0100, (1.0, 0.1)), (0.048, 0.0082, (0.8, 0.6)), (0.050, -0.0065, (-0.2, 1.0))):
        rr = []
        for x, y0 in zip(a, yy):
            d_ = np.abs(np.angle(np.exp(1j * (az - x)))) * 0.10 + np.abs(X[:, 1] - (y0 + max(h, 0.004)))
            rr.append(r[np.argsort(d_)[:5]].max())
        rr = pp.smooth_loop(np.array(rr)[:, None], 2)[:, 0] + dr
        G.append(np.c_[c0[0] + np.sin(a) * rr, yy + h, c0[2] + np.cos(a) * rr]); O.append(np.c_[np.sin(a) * no[0], np.full(n, no[1]), np.cos(a) * no[0]])
    b_ = grade("barra", np.array(G), "barra", nrmz(np.array(O)), fecha=True); b_.grade_ = (6, n)
    b_.N = nrmz(np.array(O)).reshape(-1, 3)
    b_.W = bc.near_w(b_.P, calca.P[k], calca.W[k], 6)
    baixa(b_, (0, 2, 4, 5), tuple(range(0, n, 2)), fecha=True)
    b_ = par(c, b_, "barra"); ps.append(b_)
    v0 = b_.uv[:, 1]

    def barra_mat(cc):
        sh_ = mt.shade_factor(cc, k_side=0.3, k_cur=1.0)
        o = pb_ * 1.45 * mt.linen(cc.uv[:, 0], cc.uv[:, 1], 1.2, 41)[:, None] * sh_[:, None]
        v = cc.uv[:, 1] - v0.min()
        o = o * (1 - 0.35 * mt.line(v - 0.016, 0.006, 0.002))[:, None]
        return sujeira(cc, o, (112, 84, 57), (36, 27, 20), np.full(len(v), 0.75), 137, 0.8)
    mats["barra"] = barra_mat
    # ---- cinto, passadores e fivela
    o, d, t = c["ring_at"](-0.02, 0.0, 0.0056)
    f_ = pp.buckle_piece("fivela", o, np.cross([0, 1.0, 0], d), (0, 1, 0), d, 0.050, sp["belt_h"] + 0.008, 0.0062, 0.0045, metal)
    f_.W = c["cw"](f_.P); ps.append(f_)
    ponta_cinto(c, -0.02, 0.42, sp["belt_h"] * 0.42, furos=(0.30, 0.60))
    pas = []
    for x in (0.50, -0.50, 3.1416):
        q0 = [c["ring_at"](x, a_, dr)[0] for a_, dr in ((sp["belt_h"] * 0.5 + 0.008, 0.001), (sp["belt_h"] * 0.5 + 0.001, 0.0070), (-sp["belt_h"] * 0.5 - 0.001, 0.0070), (-sp["belt_h"] * 0.5 - 0.011, 0.000))]
        d = c["ring_at"](x)[1]
        q = pp.ribbon_piece("passador", np.array(q0), np.tile(d, (4, 1)), 0.016, "barra", th=0.0025, dens=0.8)
        q.W = c["cw"](q.P); pas.append(q)
    for q in pas:
        q.uv = pas[0].uv.copy(); q.mu = pas[0].mu.copy()
    pas = repete("passador", pas, "barra"); pas.flags |= 2
    ps.append(pas)
    # ---- gola aberta
    sus = []
    # ---- suspensorios
    tro = Surf([(camisa.P, camisa.T[camisa.isl < 2])])
    bot = Surf([(camisa.P, camisa.T[camisa.isl < 2]), (calca.P, calca.T)])
    pts = {}
    for sg in (1, -1):
        hf = c["ring_at"](sg * 0.60, -sp["belt_h"] * 0.5 - 0.004, 0.001)[0]; hb = c["ring_at"](np.pi - sg * 0.34, -sp["belt_h"] * 0.5 - 0.004, 0.001)[0]
        pth, nn = bc.strap_path(tro, (sg * 0.112, 1.560, -0.045), hf, hb, n=29, off=0.0062)
        q = pp.ribbon_piece("suspensorio", pth, nn, 0.031, "suspensorio", th=0.0026, dens=0.85)
        q.W = c["cw"](q.P); q.grade_ = (5, 29)
        baixa(q, (0, 2, 4), (0, 2, 5, 7, 9, 11, 13, 15, 17, 20, 23, 26, 28), dobra=False)
        sus.append(q); pts[sg] = (pth, nn)
    Ls = sus[0].uv[:, 0].max()
    sus[1].uv = np.c_[sus[1].uv[:, 0] / sus[1].uv[:, 0].max() * Ls, sus[1].uv[:, 1]]; sus[1].mu = sus[1].uv
    s2 = repete("suspensorio", sus, "suspensorio")
    s2.N = np.vstack([q.N for q in sus]); s2.cobre = True
    ps.append(s2)
    cs = np.array([54, 37, 28.0])

    def sus_mat(cc):
        u, v = cc.uv[:, 0], np.abs(cc.uv[:, 1])
        sh_ = (0.40 + 0.60 * np.clip(cc.ao, 0, 1))
        o = cs * (1 + 0.10 * np.sin(u / 0.006 * 2 * np.pi) * 0.5 + 0.12 * mt.fbm3(cc.P, 0.03, 3))[:, None]
        o = o * (1 + 0.45 * mt.line(v - 0.0100, 0.0042))[:, None]
        # regulador de metal, e o couro que se divide em dois perto do cinto
        for u0 in (0.150, Ls - 0.170):
            o = o * (1 - 0.5 * mt.line(u - u0, 0.022, 0.004))[:, None]
            o = mt.mix(o, np.array([142, 128, 100.0]), mt.line(u - u0, 0.0105, 0.001) * 0.95)
        fim = np.minimum(u, Ls - u)
        o = mt.mix(o, np.array([84, 58, 40.0]), mt.sst(0.074, 0.070, fim))
        o = mt.mix(o, np.array([22, 16, 12.0]), mt.sst(0.0060, 0.0035, v) * mt.sst(0.056, 0.050, fim) * 0.9)
        return o * sh_[:, None]
    mats["suspensorio"] = sus_mat
    gl = pp.collar(sh, c["bN"], B.wT, extra=sus, H=0.027, fall=0.050)
    gl.target = 120; gl.W = c["cw"](gl.P); ps.append(gl)
    gm_ = mt.collar_mat(cfg)
    mats["gola"] = lambda cc: sujeira(cc, gm_(cc), (134, 108, 76), SUJO, np.full(len(cc.P), 0.45), 103, 0.7)
    # ---- mangas arregacadas
    pm = mt.cuff_mat(cfg)
    mats["punho"] = lambda cc: sujeira(cc, pm(cc), (134, 108, 76), SUJO, np.full(len(cc.P), 0.62), 105, 0.7)
    R = sh["rings"][1][0]
    p = pp.roll_cuff("punho_l", R, seed=3, bulge=0.0125, w=0.022)
    q_ = np.unique(camisa.T[camisa.isl == 2]); p.W = bc.near_w(p.P, camisa.P[q_], camisa.W[q_], 6)
    ps.append(p); bracos_iguais(c, ("punho",))
    # ---- cruz de madeira no cordao
    sup = Surf([(camisa.P, camisa.T[camisa.isl < 2]), (c["bN"][:len(B.wP)], B.torso)])
    yc = 1.352
    zz = lambda x, y: sup.cast(np.array([[x, y, 0.6]]), (0, 0, -1.0), 1.2)[1][0, 2]
    z0 = max(zz(0, yc), zz(0, yc + 0.03), zz(0, yc - 0.03), zz(0.02, yc), zz(-0.02, yc)) + 0.004
    mad = np.array([82, 56, 36.0])
    P_, T_, N_, C_ = [], [], [], []
    def caixa(x0, x1, y0, y1, z, e_):
        k = sum(len(q) for q in P_)
        v = np.array([[x0, y0, z], [x1, y0, z], [x1, y1, z], [x0, y1, z]]); w = v + [0, 0, e_]
        for f, n_ in (((w[0], w[1], w[2], w[3]), (0, 0, 1)), ((v[0], v[1], w[1], w[0]), (0, -1, 0.3)), ((v[1], v[2], w[2], w[1]), (1, 0, 0.3)), ((v[2], v[3], w[3], w[2]), (0, 1, 0.3)), ((v[3], v[0], w[0], w[3]), (-1, 0, 0.3))):
            j = sum(len(q) for q in P_)
            P_.append(np.array(f)); T_.append(np.array([[0, 1, 2], [0, 2, 3]]) + j); N_.append(np.tile(np.array(n_, float), (4, 1)))
            C_.append(np.tile(mad * (1.15 if n_[2] == 1 else 0.70), (4, 1)))
    caixa(-0.0058, 0.0058, yc - 0.040, yc + 0.030, z0, 0.0085)
    caixa(-0.0270, 0.0270, yc + 0.004, yc + 0.0155, z0 + 0.001, 0.0085)
    j = sum(len(q) for q in P_)
    # cordao: duas fitas finas do pescoco ate a cruz
    for sg in (1, -1):
        pt = np.array([[sg * 0.072, 1.545, 0.0], [sg * 0.050, 1.500, 0.0], [sg * 0.026, 1.440, 0.0], [sg * 0.003, yc + 0.032, 0.0]])
        pt[:, 2] = [zz(x, y) + 0.0045 for x, y, _ in pt]; pt[-1, 2] = z0 + 0.006
        l = np.array([0.0024, 0.0008, 0])
        for q in range(3):
            j = sum(len(x) for x in P_)
            f = np.array([pt[q] - l, pt[q] + l, pt[q + 1] + l, pt[q + 1] - l])
            P_.append(f); T_.append(np.array([[0, 1, 2], [0, 2, 3]]) + j); N_.append(np.tile([0, 0.2, 1.0], (4, 1))); C_.append(np.tile([44, 32, 24.0], (4, 1)))
    P_, T_, N_, C_ = np.vstack(P_), np.vstack(T_), nrmz(np.vstack(N_)), np.vstack(C_)
    fn = np.cross(P_[T_[:, 1]] - P_[T_[:, 0]], P_[T_[:, 2]] - P_[T_[:, 0]]); r_ = (fn * N_[T_].mean(1)).sum(1) < 0
    T_[r_] = T_[r_][:, [0, 2, 1]]
    cz = Piece("cruz", P_, T_, mat="cruz", col=C_, N=N_); cz.W = c["cw"](cz.P); ps.append(cz)
    # ---- pele
    cabeca_zumbi(c)
    bracos_e_pes(c)


# ======================================================================
#  capuz de couro (serve com qualquer roupa do heroi)
# ======================================================================
COURO_CAPUZ = (92, 60, 43)


def spline(q, n):
    """Catmull-Rom pelos pontos q (k, d), n amostras igualmente espacadas no parametro"""
    q = np.asarray(q, float); k = len(q)
    e = np.vstack([2 * q[0] - q[1], q, 2 * q[-1] - q[-2]])
    t = np.linspace(0, k - 1, n); i = np.minimum(t.astype(int), k - 2); f = (t - i)[:, None]
    a, b, c, d = e[i], e[i + 1], e[i + 2], e[i + 3]
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3)


def de_bind(c, P, W, N=None):
    """posicao na pose de ligacao"""
    M = np.einsum("nb,bij->nij", W, c["S"])
    Pb = np.linalg.solve(M, np.c_[P, np.ones(len(P))][..., None])[:, :3, 0]
    return (Pb, M) if N is None else (Pb, np.einsum("nji,nj->ni", M[:, :3, :3], N), M)


def cor_por_vertice(pc, cor, k):
    pc.col = np.asarray(cor, float)[None] * np.asarray(k, float)[:, None]
    return pc


def cai_por_cima(bvh, X, preso, off=0.006, folga=1.0, passos=260, it=10, g=9.8, dt=1 / 60.0, dobra=0.25, atrito=0.55):
    """pano pequeno em grade (linhas, colunas, 3), fechado em volta: cai por cima do que esta embaixo (PBD). Medidas de repouso = as da
    forma inicial. preso: mascara dos nos que nao saem do lugar"""
    X = np.array(X, float); L, C = X.shape[:2]
    w = np.where(preso, 0.0, 1.0)
    idx = np.arange(L * C).reshape(L, C)
    par_ = []
    def liga(a, b, k, f=1.0):
        a, b = a.ravel(), b.ravel()
        l = np.linalg.norm(X.reshape(-1, 3)[a] - X.reshape(-1, 3)[b], axis=1) * f
        par_.append((a, b, l, k))
    r1 = np.roll(idx, -1, 1); r2 = np.roll(idx, -2, 1)
    liga(idx[:-1], idx[1:], 1.0); liga(idx, r1, 1.0, folga)
    liga(idx[:-1], r1[1:], 0.35); liga(r1[:-1], idx[1:], 0.35)
    liga(idx[:-2], idx[2:], dobra); liga(idx, r2, dobra * 0.6, folga)
    x = X.reshape(-1, 3); w = w.ravel(); v = np.zeros_like(x)
    n = len(x)
    a = np.concatenate([p[0] for p in par_]); b = np.concatenate([p[1] for p in par_]); l0 = np.concatenate([p[2] for p in par_]); k = np.concatenate([np.full(len(p[0]), p[3]) for p in par_])
    ws = np.maximum(w[a] + w[b], 1e-9)
    grau = np.maximum(np.bincount(a, minlength=n) + np.bincount(b, minlength=n), 1) * 0.36
    h = dt / 2
    for s in range(passos * 2):
        v = (v + np.array([0, -g, 0]) * h) * 0.985
        p = x + v * h * w[:, None]
        for _ in range(it):
            d = p[b] - p[a]; l = np.maximum(np.linalg.norm(d, axis=1), 1e-9)
            c_ = (d * ((l - l0) / l / ws * k)[:, None])
            q = np.zeros((n, 3))
            for i in range(3):
                q[:, i] = np.bincount(a, c_[:, i] * w[a], n) - np.bincount(b, c_[:, i] * w[b], n)
            p = p + q / grau[:, None]
        for _ in range(2):
            d, tri, bc = bvh.signed(p, 0.10)
            t = bvh.point(tri, bc)
            m = (d < off) & (w > 0)
            o = nrmz(p - t) * np.where(d < 0, -1, 1)[:, None]
            fundo = (off - d)[:, None]
            alvo = p + o * fundo
            mov = alvo - x; nn = o
            tang = mov - nn * (mov * nn).sum(1, keepdims=True)
            alvo = alvo - tang * atrito
            p = np.where(m[:, None], alvo, p)
        v = (p - x) / h
        x = p
    return x.reshape(L, C, 3)


def add_capuz(c):
    """capuz fundo com faixa pespontada em volta do rosto, manto curto com bico na frente e duas correias com fivela"""
    B, ps, mats, J = c["B"], c["ps"], c["mats"], c["juntas"]
    m = c["key"] == "m"
    e = 1.0 if m else 0.93
    H = J("Head")
    ni = B.idx
    ferro = (176, 172, 164)
    # ---- por cima do que o manto assenta: roupa do tronco (sem ombreiras) e o pescoco
    P_, T_, off = [], [], 0
    nomes = ("camisa", "gola", "golinha", "peitoral", "placa", "correia", "alca", "cota", "gorjal", "colarinho")
    for q in ps:
        if q.name in nomes and not getattr(q, "sem_capuz", False):
            P_.append(q.P); T_.append(q.T + off); off += len(q.P)
    cb = c["bN"][:len(B.wP)]
    P_.append(cb); T_.append(B.torso + off); off += len(cb)
    base = geo.BVH(np.vstack(P_), np.vstack(T_).astype(int))
    # a abertura da frente (gola em V, com ou sem cordao) conta como fechada: o bico do manto passa reto por cima dela
    ntp = sum(len(t) for t in T_[:-1])                       # triangulos de roupa; depois deles, os do corpo
    yv = np.arange(H[1] - 0.035 * e, H[1] - 0.260 * e, -0.006)
    xv = np.arange(0.0, 0.095, 0.003)
    ponte = []
    for y in yv:
        lados = []
        for sg in (1, -1):
            O = np.c_[sg * xv, np.full(len(xv), y), np.full(len(xv), 0.5)]
            tri, t, _ = base.rays(O, np.tile([0, 0, -1.0], (len(xv), 1)), 0.0, 1.0)
            k = np.nonzero((tri >= 0) & (tri < ntp))[0]
            lados.append(None if len(k) == 0 or k[0] == 0 else np.array([sg * xv[k[0]], y, 0.5 - t[k[0]]]))
        if lados[0] is None or lados[1] is None:
            if ponte:
                break
            continue
        q = np.linspace(0, 1, 7)[:, None]
        ponte.append(lados[1] * (1 - q) + lados[0] * q + np.array([0, 0, 0.0025]) * (4 * q * (1 - q)))
    if len(ponte) > 1:
        g = np.array(ponte); nl_, nc_ = g.shape[:2]
        i = np.arange(nl_ * nc_).reshape(nl_, nc_)
        a, b_, c_, d_ = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()
        Tp = np.vstack([np.c_[a, c_, b_], np.c_[a, d_, c_]])
        Pp = g.reshape(-1, 3)
        nz = np.cross(Pp[Tp[:, 1]] - Pp[Tp[:, 0]], Pp[Tp[:, 2]] - Pp[Tp[:, 0]])[:, 2]
        Tp[nz < 0] = Tp[nz < 0][:, [0, 2, 1]]
        base = geo.BVH(np.vstack(P_ + [Pp]), np.vstack(T_ + [Tp + off]).astype(int))
    # ---- aro do pescoco
    nf = 49                                                  # colunas em meia volta
    az = np.linspace(0, np.pi, nf)
    yf, yt = H[1] - 0.060 * e, H[1] - 0.014 * e
    zc = H[2] - 0.034

    # raio: o mais largo do que existe em volta desta altura, dos dois lados
    def raio(fi):
        y = yf + (yt - yf) * (0.5 - 0.5 * np.cos(np.abs(fi)))
        best = np.zeros(len(fi))
        for dy in np.linspace(-0.022, 0.012, 8):
            O = np.c_[np.sin(fi) * 0.26, y + dy, zc + np.cos(fi) * 0.26]
            tri, t, _ = base.rays(O, np.c_[-np.sin(fi), 0 * fi, -np.cos(fi)], 0.0, 0.24)
            best = np.maximum(best, np.where(tri >= 0, 0.26 - t, 0))
        return best
    r = np.maximum(raio(az), raio(-az))
    r = np.clip(r, 0.070 * e, 0.132 * e)
    r = np.r_[r[1:-1][::-1], r]                              # volta inteira, simetrica
    for _ in range(8):
        r = np.maximum(0.25 * np.roll(r, 1) + 0.5 * r + 0.25 * np.roll(r, -1), r - 0.002)
    rs = r[len(az) - 2:] + 0.0060 + 0.020 * e * np.clip(np.cos(az), 0, 1) ** 2     # folga na frente, debaixo do queixo
    raio_ = lambda f: np.interp(np.abs(f), az, rs)
    anel = lambda f, dr=0.0, dy=0.0: np.c_[np.sin(f) * (raio_(f) + dr), yf + (yt - yf) * (0.5 - 0.5 * np.cos(np.abs(f))) + dy, zc + np.cos(f) * (raio_(f) + dr)]
    # ---- a concha: arcos da linha do alto da cabeca ate o aro do pescoco
    tab = np.array([   # C (y, z)      S (x, y, z)              azimute no aro
        [0.229, 0.120, 0.097, 0.108, 0.092, 0.40], [0.251, 0.078, 0.109, 0.114, 0.058, 0.80], [0.259, 0.020, 0.116, 0.117, 0.010, 1.26],
        [0.254, -0.046, 0.117, 0.113, -0.040, 1.72], [0.230, -0.104, 0.108, 0.102, -0.086, 2.14], [0.180, -0.147, 0.087, 0.084, -0.121, 2.53],
        [0.110, -0.158, 0.056, 0.062, -0.141, 2.86], [0.044, -0.146, 0.0, 0.020, -0.139, np.pi]])
    ns, nr = 29, 25
    tb = spline(tab, ns); tb[-1, 2] = 0; tb[:, 2] = np.maximum(tb[:, 2], 0)
    G = np.zeros((nr, ns, 3))
    v = np.linspace(0, 1, nr); k0 = 0.56                      # fracao da linha que vai do alto ate a largura maxima
    for j in range(ns):
        Cc = H + np.array([0, tb[j, 0], tb[j, 1]]) * [1, e if not m else 1, 1]; Sd = H + np.array([tb[j, 2], tb[j, 3], tb[j, 4]])
        N0 = anel(np.array([tb[j, 5]]), 0.002)[0]
        a_ = np.clip(v / k0, 0, 1) * np.pi / 2
        arc = np.c_[Sd[0] * np.sin(a_), Sd[1] + (Cc[1] - Sd[1]) * np.cos(a_), Sd[2] + (Cc[2] - Sd[2]) * np.cos(a_)]
        d1 = nrmz((Sd - Cc)[None] * [0, 1, 1])[0]; LL = np.linalg.norm(N0 - Sd)
        rad = nrmz(np.array([[np.sin(tb[j, 5]), 0, np.cos(tb[j, 5])]]))[0]
        b0, b1, b2, b3 = Sd, Sd + d1 * LL * 0.42, N0 + (np.array([0, 0.80, 0]) + rad * 0.30) * LL * 0.36, N0
        t = np.clip((v - k0) / (1 - k0), 0, 1)[:, None]
        bz = b0 * (1 - t) ** 3 + 3 * b1 * t * (1 - t) ** 2 + 3 * b2 * t ** 2 * (1 - t) + b3 * t ** 3
        G[:, j] = np.where((v <= k0)[:, None], arc, bz)
    # pregas macias perto do pescoco e um pouco de caimento atras
    s_ = np.linspace(0, 1, ns)
    O = np.zeros_like(G)
    du, dv = np.gradient(G, axis=1), np.gradient(G, axis=0)
    O = nrmz(np.cross(du, dv)); O *= np.sign((O * (G - (H + [0, 0.10, -0.01]))).sum(-1, keepdims=True))
    pr = 0.0042 * np.sin(s_[None] * 23 + 1.2 * np.sin(v[:, None] * 5)) * sst(0.55, 0.85, v)[:, None] * sst(1.0, 0.93, v)[:, None] * sst(0.0, 0.12, s_)[None] * sst(1.0, 0.85, s_)[None]
    pr = pr + 0.0030 * np.sin(v[:, None] * 9 - s_[None] * 7) * sst(0.3, 0.6, s_)[None] * sst(1.0, 0.85, s_)[None] * sst(0.08, 0.3, v)[:, None] * sst(0.95, 0.8, v)[:, None]
    G = G + O * pr[..., None]
    G[0, :, 0] = 0; G[:, -1, 0] = 0
    # pesos: a cabeca leva a concha; perto do aro passa para o pescoco
    n = nr * ns
    W = np.zeros((n, len(B.sk.names)))
    q = np.tile(sst(0.72, 1.0, v)[:, None], (1, ns)).ravel()
    W[:, ni["Head"]] = 1 - q; W[:, ni["neck_01"]] = q
    P = G.reshape(-1, 3)
    Pb, M = de_bind(c, P, W)
    meio = np.zeros((nr, ns), bool); meio[0] = True; meio[:, -1] = True; meio = meio.ravel()
    Pb[meio, 0] = 0
    P = np.einsum("nij,nj->ni", M, np.c_[Pb, np.ones(n)])[:, :3]
    G = P.reshape(nr, ns, 3)
    arco = np.concatenate([np.zeros((1, ns)), np.cumsum(np.linalg.norm(np.diff(G, axis=0), axis=2), 0)], 0)
    fundo = np.concatenate([np.zeros((nr, 1)), np.cumsum(np.linalg.norm(np.diff(G, axis=1), axis=2), 1)], 1)
    con = pp.grid("capuz", G, np.stack([fundo, arco], -1), O, "capuz")
    N = geo.vnormals(con.P, con.T); N *= np.sign((N * O.reshape(-1, 3)).sum(1))[:, None]
    N[meio, 0] = 0; con.N = nrmz(N)
    con.mu = con.uv.copy()
    u_ = planifica(con.P, con.T)
    con.uv = u_
    con.W = W; con.grade_ = (nr, ns)
    linha_borda(con, fora=lambda X: np.minimum(np.abs(X[:, 0]) - 0.004, 0.02 - np.abs(X[:, 1] * 0)) < 0)
    # so a beirada do rosto conta para o desgaste
    rosto = G[:, 0].copy()
    from scipy.spatial import cKDTree
    xs = np.linspace(0, nr - 1, 400); fr = np.stack([np.interp(xs, np.arange(nr), rosto[:, i]) for i in range(3)], -1)
    ls = np.r_[0, np.cumsum(np.linalg.norm(np.diff(fr, axis=0), axis=1))]
    tr = cKDTree(np.vstack([fr, fr * [-1, 1, 1]])); ls2 = np.r_[ls, ls]
    con.borda = lambda X: (lambda d, i: (d, ls2[i]))(*tr.query(X))
    nos = np.zeros((nr, ns), bool); nos[:, 0] = True
    bainha(con, 0.0060, nos=nos.ravel())
    linhas = (0, 3, 6, 9, 12, 16, 20, 24); cols = (0, 4, 8, 12, 16, 20, 24, 28)
    baixa(con, linhas, cols)

    def costuras(cc, out, base_, sh):
        f, a = cc.mu[:, 0], cc.mu[:, 1]
        claro = np.clip(base_ * 1.75 + 14, 0, 255)[None] * (0.45 + 0.55 * sh)[:, None]
        fx = 0.036
        # faixa do rosto: por cima do resto, com sombra embaixo da borda e pesponto dos dois lados
        out = out * (1 + 0.10 * (f < fx))[:, None]
        out = out * (1 - 0.55 * mt.line(f - fx - 0.003, 0.0075, 0.003))[:, None]
        on = (np.mod(a, 0.0240) < 0.0150).astype(float)
        out = mt.mix(out, claro, mt.line(f - (fx - 0.0095), 0.0052) * on * 0.9)
        # duas costuras no alto, da faixa ate a nuca
        x = 0.050 + 0.016 * np.sin(np.clip(f / 0.42, 0, 1) * np.pi)
        x = np.where(f > 0.30, x * np.clip((0.46 - f) / 0.16, 0.25, 1), x)
        k = (f > fx + 0.004).astype(float)
        out = out * (1 - 0.50 * mt.line(a - x, 0.0065, 0.002) * k)[:, None]
        on = (np.mod(f, 0.0240) < 0.0150).astype(float)
        out = mt.mix(out, claro, mt.line(a - x - 0.0095, 0.0050) * on * k * 0.85)
        return out
    con.pinta = costuras
    mats["capuz"] = couro_mat(COURO_CAPUZ, dist=0, brilha=0.60, patina=0.7)
    capa = par(c, con, "capuz")
    for a in ("borda", "pinta", "grade_"):
        setattr(capa, a, getattr(con, a))
    # ---- forro escuro
    k_ = (np.array([0, 3, 6, 9, 12, 16, 20, 24]), np.array([0, 8, 20, 24, 28]))  # as mesmas fileiras da concha, ate a nuca
    fu = np.array([0.0038, 0.0062, 0.0070, 0.0100, 0.0100])                      # a beirada entra na dobra da bainha: sem fresta
    Gf = G[np.ix_(*k_)] - nrmz(con.N0[:n]).reshape(nr, ns, 3)[np.ix_(*k_)] * fu[None, :, None]
    nn = -con.N0[:n].reshape(nr, ns, 3)[np.ix_(*k_)]
    fo = pp.grid("forro_capuz", Gf, np.zeros(Gf.shape[:2] + (2,)), nn, "")
    fo.uv = fo.mu = None; fo.A = fo.T.copy(); fo.islands = []
    fo.N = nrmz(nn.reshape(-1, 3)); fo.W = W.reshape(nr, ns, -1)[np.ix_(*k_)].reshape(-1, W.shape[1])
    pf = np.tile(np.linspace(0, 1, Gf.shape[1])[None], (Gf.shape[0], 1)).ravel()
    fo.mat = "forro"
    fo.col = np.array([54, 37, 28.0])[None] * (1 - 0.72 * sst(0.0, 0.75, pf))[:, None]
    fo = par(c, fo, "forro_capuz")
    # ---- manto curto por cima dos ombros
    nt = 13
    F = np.linspace(-np.pi, np.pi, 4 * 24 + 1)
    aF = np.abs(F)
    aberta = c["name"] == "hunter"                          # gola em V larga: manto mais comprido
    L = ((0.088 if aberta else 0.062) + (0.070 if aberta else 0.076) * np.exp(-(aF / 0.60) ** 2) + (0.036 if aberta else 0.050) * np.exp(-((aF - np.pi) / 0.80) ** 2)) * e
    P0 = anel(F, -0.003, 0.010)
    D = np.c_[np.sin(F), 0 * F, np.cos(F)]
    ang = np.radians(38 + 14 * np.cos(F) ** 2)
    vv = np.linspace(0, 1, nt)[:, None]
    gr = P0[None] + (D * np.cos(ang)[:, None] + np.array([0, -1.0, 0]) * np.sin(ang)[:, None])[None] * (vv * L)[..., None]
    pr_ = np.zeros((nt, len(F) - 1), bool); pr_[0] = True
    gr = cai_por_cima(base, gr[:, :-1], pr_, off=0.0088)
    gr = np.concatenate([gr, gr[:, :1]], 1)
    # beirada um nadinha levantada e pregas leves
    du, dv = np.gradient(gr, axis=1), np.gradient(gr, axis=0)
    o = nrmz(np.cross(du, dv)); o *= np.sign((o * (D[None] + [0, 0.6, 0])).sum(-1, keepdims=True))
    gr = gr + o * (0.0016 * np.sin(F * 7 + 0.6) * sst(0.0, 0.25, vv) * sst(1.0, 0.6, vv) + 0.0020 * vv ** 3)[..., None]
    X = gr.reshape(-1, 3); o = o.reshape(-1, 3)
    cheia = pp.grid("m", gr[:, :-1], np.zeros((nt, len(F), 2)), o.reshape(gr.shape)[:, :-1], "", closed=True)
    Nn = geo.vnormals(cheia.P, cheia.T).reshape(nt, -1, 3); Nn = np.concatenate([Nn, Nn[:, :1]], 1)
    Nn *= np.sign((Nn * o.reshape(gr.shape)).sum(-1, keepdims=True))
    nm = len(F) // 2
    lados = []
    for sg in (1, -1):
        idx = nm + sg * np.arange(nm + 1)
        g_ = gr[:, idx]
        dd = np.concatenate([np.zeros((1, nm + 1)), np.cumsum(np.linalg.norm(np.diff(g_, axis=0), axis=2), 0)], 0)
        uu = np.tile(np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(g_[-1], axis=0), axis=1))]), (nt, 1))
        q = pp.grid("manto", g_, np.stack([uu, -dd], -1), Nn[:, idx], "manto")
        q.N = nrmz(Nn[:, idx].reshape(-1, 3))
        q.W = c["wtronco"](q.P)
        t_ = np.tile(sst(0.0, 0.35, vv), (1, nm + 1)).ravel()[:, None]
        W0 = np.zeros_like(q.W); W0[:, ni["neck_01"]] = 1
        q.W = W0 * (1 - t_) + q.W * t_
        q.grade_ = (nt, nm + 1)
        lados.append(q)
    a0 = lados[0]
    a0.mu = np.stack([np.tile(np.linspace(0, 1, nm + 1), (nt, 1)), dd * 0 + (vv * 1.0)], -1).reshape(-1, 2)
    uvm = planifica(a0.P, a0.T)
    bar = lados[0].P.reshape(nt, nm + 1, 3)[-1]
    xs = np.linspace(0, nm, 600); fr2 = np.stack([np.interp(xs, np.arange(nm + 1), bar[:, i]) for i in range(3)], -1)
    ls_ = np.r_[0, np.cumsum(np.linalg.norm(np.diff(fr2, axis=0), axis=1))]
    tr2 = cKDTree(fr2)
    for q in lados:
        q.uv = uvm.copy(); q.mu = a0.mu.copy()
        q.borda = lambda X: (lambda d, i: (d, ls_[i]))(*tr2.query(X))
        nos = np.zeros((nt, nm + 1), bool); nos[-1] = True
        bainha(q, 0.0055, nos=nos.ravel())
        baixa(q, (0, 4, 8, 12), (0, 5, 10, 15, 20, 25, 30, 36, 42, 48))
    # costura do meio da frente
    meio_f = lados[0].P.reshape(-1, 3)[:nt * (nm + 1)].reshape(nt, nm + 1, 3)[:, 0]
    tm = cKDTree(np.stack([np.interp(np.linspace(0, nt - 1, 200), np.arange(nt), meio_f[:, i]) for i in range(3)], -1))

    def frente(cc, out, base_, sh):
        d, i = tm.query(cc.P)
        claro = np.clip(base_ * 1.75 + 14, 0, 255)[None] * (0.45 + 0.55 * sh)[:, None]
        out = out * (1 - 0.55 * mt.sst(0.0065, 0.0015, d))[:, None]
        on = (np.mod(i / 200 * 0.15, 0.0240) < 0.0150).astype(float)
        return mt.mix(out, claro, mt.line(d - 0.0125, 0.0050) * on * 0.9)
    man = repete("manto", lados, "manto")
    man.pinta = frente
    mats["manto"] = couro_mat(COURO_CAPUZ, dist=0.0120, brilha=0.55, patina=0.8, seed=23)
    # ---- correias com fivela
    tiras, fiv = [], []
    for q, sg in zip(lados, (1, -1)):
        g_ = q.P[:nt * (nm + 1)].reshape(nt, nm + 1, 3); nn = q.N0[:nt * (nm + 1)].reshape(nt, nm + 1, 3)
        j = 9.5
        at = lambda A, i, j: (A[i, int(j)] * (1 - j % 1) + A[i, int(j) + 1] * (j % 1))
        pt = np.array([at(g_, i, j + 0.12 * i) for i in range(0, 12)]); no = nrmz(np.array([at(nn, i, j + 0.12 * i) for i in range(0, 12)]))
        fi_ = sg * F[nm + int(j)]                            # a correia fica virada para a frente, sem torcer nas pregas do manto
        no = nrmz(nrmz(pp.smooth_loop(no, 2, closed=False)) * 0.45 + np.array([np.sin(fi_) * 0.90, 0.43, np.cos(fi_) * 0.90]) * 0.75)
        pt = np.vstack([anel(np.array([fi_]), 0.012, 0.018), pt[1:] + no[1:] * 0.0050]); no = nrmz(pp.smooth_loop(no, 1, closed=False))
        pt = pp.smooth_loop(pt, 1, closed=False)
        x = np.linspace(0, len(pt) - 1, 8)
        pt = np.stack([np.interp(x, np.arange(len(no)), pt[:, i]) for i in range(3)], -1); no = nrmz(np.stack([np.interp(x, np.arange(len(no)), no[:, i]) for i in range(3)], -1))
        tp = np.ones(8); tp[-1] = 0.35; tp[-2] = 1.0
        t_ = pp.ribbon_piece("tira_c", pt, no, 0.022 * e, "tira_c", th=0.0038, taper=tp)
        if sg < 0:
            t_.uv = tiras[0].uv.copy(); t_.mu = tiras[0].mu.copy()
        d_, i_ = cKDTree(q.P).query(t_.P); t_.W = q.W[i_]
        linha_borda(t_)
        t_.grade_ = (5, 8); baixa(t_, (0, 2, 4), (0, 2, 3, 5, 6, 7), dobra=False)
        tiras.append(t_)
        o = pt[3] + no[3] * 0.0042; tg = nrmz((pt[4] - pt[2])[None])[0]
        f = pp.buckle_low("fivela_c", o, np.cross(no[3], tg), tg, no[3], 0.035 * e, 0.030 * e, 0.0062, 0.0048, ferro)
        d_, i_ = cKDTree(q.P).query(f.P); f.W = np.tile(q.W[i_].mean(0), (len(f.P), 1))      # a fivela nao entorta: um peso so
        fiv.append(f)
    tc = repete("tira_c", tiras, "tira_c")
    mats["tira_c"] = couro_mat((62, 38, 28), dist=0.0, patina=0.7)
    novas = [capa, fo, man, tc] + fiv
    for q in novas:
        q.capuz = True
        ps.append(q)
    return novas
