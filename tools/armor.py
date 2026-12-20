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

    def piece(self, vsel, off, color, trim=None, smooth=8, rim=True, shade=None, ridge=None, tmin=None, flat=False,
              wfun=None, budget=None):
        """vsel: vertices do corpo que a peca cobre; off: distancia da pele (m), numero ou funcao (P, N) -> por vertice"""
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
        offv = off(P0, N0) if callable(off) else np.full(len(P0), float(off))
        S = P0 + N0 * offv[:, None]
        nb = _adjacency(len(S), T)
        bedges = _boundary(T)
        bset = set(v for e in bedges for v in e)
        bnb = {v: [] for v in bset}
        for a, c in bedges:
            bnb[a].append(c); bnb[c].append(a)
        tmin = offv * 0.85 if tmin is None else np.full(len(P0), float(tmin))
        for _ in range(smooth):
            avg = np.array([S[n].mean(0) if len(n) else S[i] for i, n in enumerate(nb)])
            for v in bset:   # borda alisa so ao longo da borda (nao encolhe)
                avg[v] = S[bnb[v]].mean(0) if bnb[v] else S[v]
            S = S * 0.4 + avg * 0.6
            # nunca entra na pele: distancia minima ao corpo
            d, idx = b.tree.query(S)
            dn = np.einsum("ij,ij->i", S - b.P[idx], b.N[idx])
            low = dn < tmin
            S[low] += b.N[idx[low]] * (tmin[low] - dn[low])[:, None]
        if ridge is not None:
            S = ridge(S, P0, N0)
        W, B = b.W[used], b.B[used]
        if wfun is not None:
            B, W = wfun(B.copy(), W.copy(), P0)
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
            Pin = P0[extra] + N0[extra] * np.minimum(offv[extra] * 0.35, 0.006)[:, None]
            P.append(Pin); Ball.append(B[extra]); Wall.append(W[extra])
            rt = []
            for a, c in bedges:
                rt.append([c, a, inner[a]]); rt.append([c, inner[a], inner[c]])
            rt = np.array(rt)
            Tall.append(rt)
            rc = np.tile(np.array(trim if trim is not None else color, float) * 0.8, (len(rt), 1))
            Call.append(rc)
            Fall.append(np.full(len(rt), 2))      # dois lados
        Pp, Tp, Cp = np.vstack(P), np.vstack(Tall), np.vstack(Call)
        Bp, Wp, Fp = np.vstack(Ball), np.vstack(Wall), np.concatenate(Fall)
        if budget and len(Tp) > budget:   # peca de detalhe miudo (maos): reduz sozinha
            C4 = np.c_[Cp, Fp * 40.0]
            Pp, Tp, C4, Bp, Wp = decimate.decimate(Pp, Tp, C4, Bp, Wp, budget)
            Cp, Fp = C4[:, :3], np.round(C4[:, 3] / 40.0).astype(int)
        self.P.append(Pp); self.T.append(Tp + self.nv); self.C.append(Cp)
        self.Bw.append(Bp); self.Ww.append(Wp); self.F.append(Fp)
        self.nv += len(Pp)

    def lames(self, vsel, coord, start, step, n, off, doff, color, trim, gap=0.008, **kw):
        """faixas sobrepostas (lamelas): coord(P) -> valor ao longo da faixa"""
        v = coord(self.b.P)
        for k in range(n):
            a, b_ = start + k * step, start + (k + 1) * step
            lo, hi = min(a, b_), max(a, b_)
            sel = vsel & (v >= lo + gap * 0.5) & (v <= hi - gap * 0.5)
            o = (lambda P0, N0, f=off, d=k * doff: f(P0, N0) + d) if callable(off) else off + k * doff
            self.piece(sel, o, color, trim, **kw)

    def raw(self, P, T, cols, B, W, flags):
        self.P.append(np.asarray(P, float)); self.T.append(np.asarray(T) + self.nv)
        self.C.append(np.asarray(cols, float)); self.Bw.append(np.asarray(B)); self.Ww.append(np.asarray(W, float))
        self.F.append(np.asarray(flags)); self.nv += len(P)

    def rivet(self, p, color, r=0.009, lift=0.0):
        """rebite: piramide baixa sobre a pele mais proxima (com os pesos dela)"""
        b = self.b
        _, i = b.tree.query(p)
        n = b.N[i]
        q = b.P[i] + n * lift
        t1 = np.cross(n, [0, 1, 0] if abs(n[1]) < 0.9 else [1, 0, 0]); t1 /= np.linalg.norm(t1)
        t2 = np.cross(n, t1)
        V = [q + n * r * 0.9] + [q + (t1 * np.cos(a) + t2 * np.sin(a)) * r for a in np.arange(6) * np.pi / 3]
        T = [[0, 1 + k, 1 + (k + 1) % 6] for k in range(6)]
        self.raw(V, T, np.tile(np.array(color, float), (6, 1)), np.tile(b.B[i], (7, 1)), np.tile(b.W[i], (7, 1)),
                 np.full(6, 1))

    def surface(self, vsel, off):
        """pontos da casca (para rebites): pele + normal * off"""
        b = self.b
        return b.P[vsel] + b.N[vsel] * off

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
    pel = b.j("pelvis")
    torso = b.named("spine", "clavicle")
    arms_up = b.named("upperarm", "clavicle", "spine_03")
    lower = b.named("lowerarm")
    hands = b.named("hand", "thumb", "index", "middle", "ring", "pinky")
    thigh = b.named("thigh")
    calf = b.named("calf")
    feet = b.named("foot", "ball")
    hips = b.named("pelvis", "spine_01", "thigh", "root")
    shx = sh[0]
    knee_d = np.linalg.norm(P - np.c_[np.sign(P[:, 0]) * kn[0], np.full(len(P), kn[1]), np.full(len(P), kn[2])], axis=1)
    elb_d = np.linalg.norm(np.c_[ax - el[0], P[:, 1:] - el[1:]], axis=1)
    il, ir, ip = b.ch.jidx["thigh_l"], b.ch.jidx["thigh_r"], b.ch.jidx["pelvis"]

    def ridge(S, P0, N0):   # quina vertical no meio do peito
        S = S.copy()
        m = (np.abs(S[:, 0]) < 0.035) & (N0[:, 2] > 0.3)
        S[m] += N0[m] * (0.014 * (1 - np.abs(S[m, 0]) / 0.035))[:, None]
        return S

    def hang(B, W, P0):
        """placas penduradas na cintura (escarcelas): metade da bacia, metade da coxa"""
        side = np.where(P0[:, 0] * hip[0] > 0, il, ir)
        B[:, 0], B[:, 1] = side, ip
        W[:, 0], W[:, 1] = 0.55, 0.45
        return B, W

    def flare(base, extra, lo, hi, coord):
        """afastamento que cresce perto de uma beirada (aba virada para fora)"""
        return lambda P0, N0: base + extra * np.clip((coord(P0) - lo) / (hi - lo), 0, 1) ** 2

    def thigh_front(P0):
        return P0[:, 2] > hip[2] - 0.01

    if kind == "steel":
        steel, bright, dark, gold = (196, 200, 212), (228, 232, 240), (140, 142, 152), (206, 170, 78)
        # peito: chapa de cima com quina e friso dourado
        a.piece(torso & (P[:, 1] > waist + 0.09) & (P[:, 1] < neck[1] - 0.035) & (ax < shx - 0.035), 0.036, steel, gold,
                smooth=12, ridge=ridge)
        # barriga: lamelas em V (como na referencia), frente e costas
        a.lames((torso | b.named("pelvis")) & (P[:, 1] > waist - 0.07) & (ax < shx - 0.05),
                lambda Q: Q[:, 1] - 0.55 * np.abs(Q[:, 0]),
                waist + 0.085, -0.048, 3, 0.04, 0.007, steel, bright, smooth=7, gap=-0.034)
        # gola alta
        a.piece(b.named("neck", "spine_03", "clavicle") & (P[:, 1] > neck[1] - 0.06) & (P[:, 1] < neck[1] + 0.045) &
                (ax < 0.09), lambda P0, N0: 0.03 + 0.012 * np.clip((P0[:, 1] - neck[1]) / 0.04, 0, 1), dark, bright,
                smooth=5)
        # fraldao (2 lamelas) e escarcelas na frente das coxas
        a.lames(b.named("pelvis", "spine_01", "root", "thigh") & (P[:, 1] > hip[1] - 0.02),
                lambda Q: Q[:, 1], waist - 0.06, -0.05, 2, 0.048, 0.008, steel, bright, smooth=6, gap=-0.034)
        a.lames(thigh & thigh_front(P) & (P[:, 1] < hip[1] - 0.03) & (P[:, 1] > hip[1] - 0.25), lambda Q: Q[:, 1],
                hip[1] - 0.03, -0.075, 3, 0.05, 0.007, steel, bright, smooth=6, gap=-0.03, wfun=hang)
        # ombreiras grandes: 4 lamelas descendo o braco, a de cima com aba virada
        a.lames(arms_up & (P[:, 1] > sh[1] - 0.11) & (ax > shx - 0.1), lambda Q: np.abs(Q[:, 0]), shx - 0.1, 0.058, 4,
                flare(0.07, 0.03, sh[1] + 0.02, sh[1] + 0.09, lambda Q: Q[:, 1]), 0, steel, bright, smooth=8,
                gap=-0.016)
        # braco: lamelas, cotoveleira grande, antebraco, manopla
        a.lames(b.named("upperarm") & (ax > shx + 0.13) & (ax < el[0] - 0.06), lambda Q: np.abs(Q[:, 0]),
                shx + 0.13, 0.045, 3, 0.022, 0.005, steel, dark, smooth=5, gap=-0.025)
        a.piece(b.named("upperarm", "lowerarm") & (elb_d < 0.085), lambda P0, N0: 0.034 + 0.02 * np.clip(-N0[:, 2], 0, 1),
                steel, bright, smooth=5)
        a.piece(lower & (ax > el[0] + 0.06) & (ax < wr[0] - 0.06), 0.023, steel, None, smooth=6)
        a.piece(b.named("lowerarm", "hand") & (ax > wr[0] - 0.07) & (ax < wr[0] + 0.01),
                flare(0.024, 0.02, wr[0] - 0.07, wr[0] - 0.02, lambda Q: -np.abs(Q[:, 0])), steel, bright, smooth=4)
        a.piece(hands & (ax > wr[0] + 0.005), 0.007, dark, None, smooth=1, rim=False, budget=260)
        # pernas: coxote, joelheira com abas, greva com quina, sapato de lamelas
        a.piece(thigh & thigh_front(P) & (P[:, 1] < hip[1] - 0.2) & (P[:, 1] > kn[1] + 0.07), 0.028, dark, None, smooth=6)
        a.piece(b.named("thigh", "calf") & (knee_d < 0.1) & (P[:, 2] > kn[2] - 0.03),
                lambda P0, N0: 0.042 + 0.02 * np.abs(N0[:, 0]), steel, bright, smooth=5)
        a.piece(calf & (P[:, 1] < kn[1] - 0.08) & (P[:, 1] > an[1] + 0.05), 0.026, steel, bright, smooth=7,
                ridge=lambda S, P0, N0: S + N0 * (0.01 * np.clip(N0[:, 2] - 0.85, 0, 1) / 0.15)[:, None])
        a.lames(feet & (b.N[:, 1] > -0.2) & (P[:, 1] > an[1] - 0.1), lambda Q: Q[:, 2], an[2] - 0.08, 0.06, 4, 0.018, 0.004,
                steel, dark, smooth=3, gap=-0.025)
    else:
        # meia armadura (como a 2a referencia): peitoral, ombreiras com aro e rebites, correia, cinto, escarcelas
        iron, rimc, leather, dleather, cloth = (112, 116, 128), (176, 178, 186), (96, 66, 40), (66, 46, 30), (92, 40, 34)
        mail = (138, 136, 132)
        # cota de malha por baixo (tronco, bracos ate o cotovelo, quadril)
        a.piece((torso | b.named("pelvis") | (b.named("upperarm") & (ax < el[0] - 0.07)) |
                 (thigh & (P[:, 1] > hip[1] - 0.16))) & (P[:, 1] < neck[1] - 0.03), 0.011, mail, None, smooth=3,
                shade=_mail(mail), rim=False, flat=True)
        # peitoral (so na frente) com aro
        a.piece(torso & (P[:, 2] > b.j("spine_03")[2] - 0.02) & (P[:, 1] > waist + 0.03) & (P[:, 1] < neck[1] - 0.04) &
                (ax < shx - 0.05), 0.032, iron, rimc, smooth=12, ridge=ridge)
        # correia em diagonal (ombro direito ao quadril esquerdo), na frente e nas costas
        a.piece(torso & (np.abs(P[:, 0] + (P[:, 1] - (waist + 0.15)) * 0.75) < 0.028) & (P[:, 1] < neck[1] - 0.02),
                0.04, leather, dleather, smooth=3)
        # cinto com fivela redonda
        a.piece((torso | hips) & (P[:, 1] > waist - 0.06) & (P[:, 1] < waist - 0.015), 0.026, leather, dleather, smooth=3)
        front = P[(np.abs(P[:, 1] - (waist - 0.04)) < 0.01) & (np.abs(P[:, 0]) < 0.02)]
        if len(front):
            fz = front[:, 2].max() + 0.03
            ang = np.arange(10) * np.pi / 5
            V = [(0, waist - 0.037, fz + 0.012)] + [(np.cos(t) * 0.032, waist - 0.037 + np.sin(t) * 0.032, fz) for t in ang]
            T = [[0, 1 + k, 1 + (k + 1) % 10] for k in range(10)]
            a.raw(V, T, np.tile([206, 170, 78], (10, 1)), np.tile([ip, ip], (11, 1)), np.tile([1.0, 0.0], (11, 1)),
                  np.full(10, 2))
        # ombreiras: 2 lamelas grandes com aro claro e rebites
        sel = arms_up & (P[:, 1] > sh[1] - 0.1) & (ax > shx - 0.08)
        a.lames(sel, lambda Q: np.abs(Q[:, 0]), shx - 0.08, 0.085, 2,
                flare(0.065, 0.025, sh[1] + 0.02, sh[1] + 0.09, lambda Q: Q[:, 1]), -0.012, iron, rimc, smooth=8,
                gap=-0.018)
        for sx in (1, -1):
            for dx, dz in ((0.02, 0.07), (0.06, 0.07), (0.02, -0.07), (0.06, -0.07)):
                a.rivet(np.array([sx * (shx + dx), sh[1] + 0.03, sh[2] + dz]), (210, 212, 220), lift=0.075)
        # escarcelas dos lados das coxas e aba de couro na frente
        a.lames(thigh & (np.abs(P[:, 0]) > hip[0] - 0.02) & (P[:, 1] < hip[1] - 0.02) & (P[:, 1] > hip[1] - 0.24),
                lambda Q: Q[:, 1], hip[1] - 0.02, -0.11, 2, 0.042, 0.008, iron, rimc, smooth=6, gap=-0.014, wfun=hang)
        zf = b.P[b.named("pelvis") & (np.abs(P[:, 0]) < 0.04)][:, 2].max() + 0.035
        rows = np.linspace(waist - 0.05, kn[1] + 0.1, 8)
        V, B_, W_ = [], [], []
        for k, y in enumerate(rows):
            u = k / (len(rows) - 1)
            for x in (-0.085, 0.0, 0.085):
                V.append((x * (1 - 0.15 * u), y, zf + 0.02 * u - 0.01 * abs(x) / 0.085))
                if u < 0.2:
                    B_.append((ip, ip)); W_.append((1.0, 0.0))
                else:
                    B_.append((il, ir)); W_.append((0.5, 0.5))
        T = []
        for k in range(len(rows) - 1):
            for i in range(2):
                a0 = k * 3 + i
                T += [[a0, a0 + 3, a0 + 1], [a0 + 1, a0 + 3, a0 + 4]]
        T = np.array(T)
        colf = np.tile(np.array(cloth, float), (len(T), 1))
        colf[-4:] = dleather
        a.raw(V, T, colf, B_, W_, np.full(len(T), 2))
        # braceletes (aneis) e luvas de couro
        a.lames(lower & (ax > el[0] + 0.05) & (ax < wr[0] - 0.03), lambda Q: np.abs(Q[:, 0]), el[0] + 0.05,
                (wr[0] - el[0] - 0.08) / 3.0, 3, 0.02, 0.004, iron, rimc, gap=0.018, smooth=4)
        a.piece(b.named("upperarm") & (ax > el[0] - 0.12) & (ax < el[0] - 0.07), 0.02, iron, rimc, smooth=3)
        a.piece(hands & (ax > wr[0] + 0.005), 0.005, dleather, None, smooth=1, rim=False, budget=220)
        # joelheiras com aba e caneleira
        a.piece(b.named("thigh", "calf") & (knee_d < 0.09) & (P[:, 2] > kn[2] - 0.02),
                lambda P0, N0: 0.04 + 0.018 * np.clip(P0[:, 1] - kn[1], 0, 0.06) / 0.06, iron, rimc, smooth=5)
        a.piece(calf & (P[:, 1] < kn[1] - 0.08) & (P[:, 1] > an[1] + 0.09) & (P[:, 2] > kn[2] - 0.04), 0.022, iron, rimc,
                smooth=6)
    return a.result(budget)
