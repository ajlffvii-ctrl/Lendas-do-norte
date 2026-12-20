"""Armaduras de metal feitas sobre o proprio corpo (ferro: cota de malha e placas; aco: armadura de placas).

Cada peca e um pedaco da pele do corpo (pose de bind) afastado pela normal, alisado (para virar chapa e
nao copiar musculos), com borda dobrada para dentro (espessura) e friso. Os pesos dos ossos vem do corpo,
entao a armadura dobra junto com ele em qualquer animacao."""
import numpy as np
from scipy.spatial import cKDTree

import decimate


def _vnormals(pos, tris):
    n = np.zeros_like(pos)
    fn = np.cross(pos[tris[:, 1]] - pos[tris[:, 0]], pos[tris[:, 2]] - pos[tris[:, 0]])
    for k in range(3):
        np.add.at(n, tris[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


class Body:
    def __init__(self, ch):
        p, t, c, b, w, tg = ch.arrays()
        sel = np.where(tg == "body")[0]
        tt = t[sel]
        used = np.unique(tt)
        rm = -np.ones(len(p), int)
        rm[used] = np.arange(len(used))
        self.P, self.T, self.B, self.W = p[used], rm[tt], b[used], w[used]
        self.N = _vnormals(self.P, self.T)
        names = np.array(ch.jname)
        dom = np.where(self.W[:, 0] >= self.W[:, 1], self.B[:, 0], self.B[:, 1])
        self.name = names[dom]
        self.ch = ch
        self.tree = cKDTree(self.P)

    def j(self, n):
        return self.ch.bone_world(n)[:3, 3].copy()

    def named(self, *prefixes):
        return np.array([any(n.startswith(p) for p in prefixes) for n in self.name])


def _adjacency(n, tris):
    nb = [set() for _ in range(n)]
    for a, b, c in tris:
        nb[a] |= {b, c}; nb[b] |= {a, c}; nb[c] |= {a, b}
    return [np.array(sorted(s), int) for s in nb]


def _boundary(tris):
    cnt = {}
    for a, b, c in tris:
        for e in ((a, b), (b, c), (c, a)):
            k = (min(e), max(e))
            cnt[k] = cnt.get(k, 0) + 1
    edges = []
    for a, b, c in tris:
        for e in ((a, b), (b, c), (c, a)):
            if cnt[(min(e), max(e))] == 1:
                edges.append(e)
    return edges


class Armor:
    def __init__(self, body):
        self.b = body
        self.P, self.T, self.C, self.Bw, self.Ww, self.F = [], [], [], [], [], []
        self.nv = 0

    def piece(self, vsel, off, color, trim=None, smooth=8, rim=True, shade=None, ridge=None, tmin=None, flat=False):
        """vsel: vertices do corpo que a peca cobre; off: distancia da pele (m)"""
        b = self.b
        keep = vsel[b.T].all(1)
        if keep.sum() < 4:
            return
        tt = b.T[keep]
        used = np.unique(tt)
        rm = -np.ones(len(b.P), int)
        rm[used] = np.arange(len(used))
        T = rm[tt]
        P0, N0 = b.P[used], b.N[used]
        S = P0 + N0 * off
        nb = _adjacency(len(S), T)
        bedges = _boundary(T)
        bset = set(v for e in bedges for v in e)
        bnb = {v: [] for v in bset}
        for a, c in bedges:
            bnb[a].append(c); bnb[c].append(a)
        tmin = off * 0.85 if tmin is None else tmin
        for _ in range(smooth):
            avg = np.array([S[n].mean(0) if len(n) else S[i] for i, n in enumerate(nb)])
            for v in bset:   # borda alisa so ao longo da borda (nao encolhe)
                avg[v] = S[bnb[v]].mean(0) if bnb[v] else S[v]
            S = S * 0.4 + avg * 0.6
            # nunca entra na pele: distancia minima ao corpo
            d, idx = b.tree.query(S)
            dn = np.einsum("ij,ij->i", S - b.P[idx], b.N[idx])
            low = dn < tmin
            S[low] += b.N[idx[low]] * (tmin - dn[low])[:, None]
        if ridge is not None:
            S = ridge(S, P0, N0)
        W, B = b.W[used], b.B[used]
        nT = len(T)
        cols = np.tile(np.array(color, float), (nT, 1))
        cen = S[T].mean(1)
        if shade is not None:
            cols = shade(cols, cen)
        rng = np.random.RandomState(len(T))
        cols *= (0.95 + 0.06 * rng.rand(nT, 1))
        if trim is not None:   # friso na beirada
            near = np.isin(T, list(bset)).any(1)
            cols[near] = np.array(trim, float) * (0.95 + 0.06 * rng.rand(near.sum(), 1))
        flags = np.full(nT, 1 if flat else 0)
        P, Tall, Call = [S], [T], [cols]
        Ball, Wall, Fall = [B], [W], [flags]
        if rim and bedges:
            # dobra da borda: parede entre a chapa e a pele (da espessura de verdade a peca)
            inner = {}
            extra = []
            for v in bset:
                inner[v] = len(S) + len(extra)
                extra.append(v)
            Pin = P0[extra] + N0[extra] * min(off * 0.35, 0.006)
            P.append(Pin); Ball.append(B[extra]); Wall.append(W[extra])
            rt = []
            for a, c in bedges:
                rt.append([c, a, inner[a]]); rt.append([c, inner[a], inner[c]])
            rt = np.array(rt)
            Tall.append(rt)
            rc = np.tile(np.array(trim if trim is not None else color, float) * 0.8, (len(rt), 1))
            Call.append(rc)
            Fall.append(np.full(len(rt), 2))      # dois lados
        Pp = np.vstack(P)
        self.P.append(Pp); self.T.append(np.vstack(Tall) + self.nv); self.C.append(np.vstack(Call))
        self.Bw.append(np.vstack(Ball)); self.Ww.append(np.vstack(Wall)); self.F.append(np.concatenate(Fall))
        self.nv += len(Pp)

    def lames(self, vsel, coord, start, step, n, off, doff, color, trim, gap=0.008, **kw):
        """faixas sobrepostas (lamelas): coord(P) -> valor ao longo da faixa"""
        v = coord(self.b.P)
        for k in range(n):
            a, b_ = start + k * step, start + (k + 1) * step
            lo, hi = min(a, b_), max(a, b_)
            sel = vsel & (v >= lo + gap * 0.5) & (v <= hi - gap * 0.5)
            self.piece(sel, off + k * doff, color, trim, **kw)

    def result(self, budget):
        P, T, C = np.vstack(self.P), np.vstack(self.T), np.vstack(self.C)
        B, W, F = np.vstack(self.Bw), np.vstack(self.Ww), np.concatenate(self.F)
        if budget and len(T) > budget:
            C4 = np.c_[C, F * 40.0]
            P, T, C4, B, W = decimate.decimate(P, T, C4, B, W, budget)
            C, F = C4[:, :3], np.round(C4[:, 3] / 40.0).astype(int)
        return P, T, np.clip(C, 0, 255), B, W, F


def _mail(base):
    """cota de malha: fileiras de aneis (faixas claras e escuras alternadas)"""
    def f(cols, cen):
        k = 0.82 + 0.18 * (np.sin(cen[:, 1] * 260.0) > 0) + 0.06 * np.sin(cen[:, 0] * 300.0 + cen[:, 2] * 300.0)
        return np.tile(np.array(base, float), (len(cen), 1)) * k[:, None]
    return f


def build(ch, kind, budget):
    b = Body(ch)
    a = Armor(b)
    P = b.P
    ax = np.abs(P[:, 0])
    waist = b.j("spine_01")[1]
    neck = b.j("neck_01")
    sh = b.j("upperarm_l")
    el = b.j("lowerarm_l")
    wr = b.j("hand_l")
    hip = b.j("thigh_l")
    kn = b.j("calf_l")
    an = b.j("foot_l")
    torso = b.named("spine", "clavicle")
    arms_up = b.named("upperarm", "clavicle", "spine_03")
    lower = b.named("lowerarm")
    thigh = b.named("thigh")
    calf = b.named("calf")
    feet = b.named("foot", "ball")
    hips = b.named("pelvis", "spine_01", "thigh", "root")
    shx = sh[0]

    def ridge(S, P0, N0):   # quina no meio do peito
        S = S.copy()
        m = (np.abs(S[:, 0]) < 0.03) & (N0[:, 2] > 0.3)
        S[m] += N0[m] * (0.012 * (1 - np.abs(S[m, 0]) / 0.03))[:, None]
        return S

    if kind == "steel":
        steel, gold, dark = (198, 202, 214), (206, 170, 78), (150, 152, 162)
        # peitoral e costas
        a.piece(torso & (P[:, 1] > waist - 0.02) & (P[:, 1] < neck[1] - 0.035) & (ax < shx - 0.035), 0.034, steel, gold,
                smooth=12, ridge=ridge)
        # gola
        a.piece(b.named("neck", "spine_03", "clavicle") & (P[:, 1] > neck[1] - 0.06) & (P[:, 1] < neck[1] + 0.025) &
                (ax < 0.09), 0.03, dark, gold, smooth=5)
        # fraldao: 3 lamelas abaixo do peitoral
        a.lames(hips & (P[:, 1] > hip[1] - 0.14), lambda Q: Q[:, 1], waist - 0.02, -0.055, 3, 0.038, 0.008, steel, None,
                smooth=6, gap=-0.014)
        # ombreiras: 3 lamelas ao longo do braco, so por cima e por fora
        a.lames(arms_up & (P[:, 1] > sh[1] - 0.085) & (ax > shx - 0.08), lambda Q: np.abs(Q[:, 0]), shx - 0.08, 0.062, 3,
                0.06, -0.01, steel, None, smooth=8, gap=-0.014)
        # braco: placa do braco, cotoveleira, antebraco e punho da manopla
        a.piece(b.named("upperarm") & (ax > shx + 0.11) & (ax < el[0] - 0.055), 0.021, dark, None, smooth=6)
        a.piece(b.named("upperarm", "lowerarm") & (np.linalg.norm(np.c_[ax - el[0], P[:, 1:] - el[1:]], axis=1) < 0.075),
                0.034, steel, gold, smooth=5)
        a.piece(lower & (ax > el[0] + 0.055) & (ax < wr[0] - 0.06), 0.021, steel, None, smooth=6)
        a.piece(b.named("lowerarm", "hand") & (ax > wr[0] - 0.065) & (ax < wr[0] - 0.008), 0.032, dark, None, smooth=4)
        # coxotes, joelheiras, grevas e sapatos de placa
        a.piece(thigh & (P[:, 1] < hip[1] - 0.16) & (P[:, 1] > kn[1] + 0.06), 0.024, dark, None, smooth=6)
        a.piece(b.named("thigh", "calf") & (np.linalg.norm(P - np.c_[np.sign(P[:, 0]) * kn[0], np.full(len(P), kn[1]),
                                                                       np.full(len(P), kn[2])], axis=1) < 0.085) &
                (P[:, 2] > kn[2] - 0.02), 0.04, steel, gold, smooth=5)
        a.piece(calf & (P[:, 1] < kn[1] - 0.07) & (P[:, 1] > an[1] + 0.05), 0.023, steel, None, smooth=7)
        a.piece(feet & (b.N[:, 1] > -0.2) & (P[:, 1] > an[1] - 0.09), 0.016, dark, None, smooth=3)
    else:
        iron, dleather, mail = (126, 128, 136), (70, 48, 30), (150, 152, 160)
        # cota de malha: tronco, quadril, bracos ate o cotovelo e coxas ate o meio
        a.piece((torso | b.named("pelvis") | (b.named("upperarm") & (ax < el[0] - 0.07)) |
                 (thigh & (P[:, 1] > hip[1] - 0.26))) & (P[:, 1] < neck[1] - 0.03), 0.012, mail, None, smooth=3,
                shade=_mail(mail), rim=False, flat=True)
        # cinto de couro
        a.piece(hips | torso, 0.0, dleather, None, rim=False) if False else None
        a.piece((torso | hips) & (P[:, 1] > waist - 0.05) & (P[:, 1] < waist - 0.01), 0.023, dleather, (60, 42, 26),
                smooth=3)
        # ombreiras de ferro (2 lamelas) e braceletes
        a.lames(arms_up & (P[:, 1] > sh[1] - 0.08) & (ax > shx - 0.06), lambda Q: np.abs(Q[:, 0]), shx - 0.06, 0.075, 2,
                0.05, -0.01, iron, (88, 88, 96), smooth=8, gap=-0.012)
        a.lames(lower & (ax > el[0] + 0.06) & (ax < wr[0] - 0.04), lambda Q: np.abs(Q[:, 0]), el[0] + 0.06,
                (wr[0] - el[0] - 0.1) / 3.0, 3, 0.018, 0.002, iron, dleather, gap=0.012, smooth=4)
        # grevas e joelheiras
        a.piece(calf & (P[:, 1] < kn[1] - 0.07) & (P[:, 1] > an[1] + 0.07) & (P[:, 2] > kn[2] - 0.06), 0.021, iron,
                (88, 88, 96), smooth=6)
        a.piece(b.named("thigh", "calf") & (np.linalg.norm(P - np.c_[np.sign(P[:, 0]) * kn[0], np.full(len(P), kn[1]),
                                                                       np.full(len(P), kn[2])], axis=1) < 0.075) &
                (P[:, 2] > kn[2] - 0.01), 0.035, iron, (88, 88, 96), smooth=4)
    return a.result(budget)
