import sys
"""Armaduras de metal modeladas por pecas (cascas lisas feitas por secoes), ajustadas ao corpo.

Cada peca e uma "loft": uma serie de secoes ao longo de um eixo (coluna, braco, perna, pe). O raio de cada
secao vem do proprio corpo (maior raio da pele naquele angulo), alisado por poucas harmonicas de Fourier
(fica uma chapa lisa, sem copiar musculos) e afastado por uma folga. As bordas ganham friso enrolado
(cordao) e aba para dentro (espessura). Os pesos sao por peca: presa a um osso ou dividida entre dois
nas articulacoes, entao a chapa nao amassa na animacao."""
import numpy as np

import armor as A0


def _frame(d, up):
    d = np.asarray(d, float); d = d / np.linalg.norm(d)
    u = np.asarray(up, float); u = u - d * (u @ d); u = u / np.linalg.norm(u)
    v = np.cross(d, u)
    return d, u, v


class Prof:
    """raios da pele em volta de um eixo, por secao e por angulo"""

    def __init__(self, pts, o, d, up, K=64):
        self.o = np.asarray(o, float)
        self.d, self.u, self.v = _frame(d, up)
        rel = pts - self.o
        self.t = rel @ self.d
        q = rel - np.outer(self.t, self.d)
        self.th = np.arctan2(q @ self.v, q @ self.u)
        self.r = np.linalg.norm(q, axis=1)
        self.K = K

    def radii(self, s, band=0.02, nh=4, prev=None):
        K = self.K
        m = np.abs(self.t - s) < band
        out = np.full(K, np.nan)
        if m.sum() >= 6:
            b = ((self.th[m] + np.pi) / (2 * np.pi) * K).astype(int) % K
            np.fmax.at(out, b, self.r[m])
        ok = ~np.isnan(out)
        if ok.sum() < 4:
            return prev.copy() if prev is not None else np.full(K, 0.08)
        idx = np.arange(K)
        xs = idx[ok]
        out = np.interp(idx, np.r_[xs - K, xs, xs + K], np.r_[out[ok]] * 1.0 if False else np.r_[out[ok], out[ok], out[ok]])
        # convexo e liso: envelope (maximo com vizinhos) e poucas harmonicas
        for _ in range(2):
            out = np.maximum(out, (np.roll(out, 1) + np.roll(out, -1)) * 0.5)
        F = np.fft.rfft(out)
        F[nh + 1:] = 0
        return np.fft.irfft(F, K)

    def point(self, s, th, r):
        return self.o + self.d * s + (np.outer(np.cos(th), self.u) + np.outer(np.sin(th), self.v)) * r[:, None]


def _ray_first(O, D, AP, AT, tmax):
    """distancia ate o primeiro triangulo (AP, AT) ao longo de cada raio, ou inf"""
    v0, e1, e2 = AP[AT[:, 0]], AP[AT[:, 1]] - AP[AT[:, 0]], AP[AT[:, 2]] - AP[AT[:, 0]]
    lo, hi = AP[AT].min(1), AP[AT].max(1)
    out = np.full(len(O), np.inf)
    for i0 in range(0, len(O), 48):
        o, d = O[i0:i0 + 48], D[i0:i0 + 48]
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
        hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (tt > 0) & (tt < tmax)
        tt = np.where(hit, tt, np.inf)
        out[i0:i0 + 48] = tt.min(1)
    return out


def tuck_arrays(P, T, mail_v, back=0.05, gap=0.02):
    """depois de reduzir: vertices da malha (mail_v) que ficam por fora/rente das outras pecas afundam"""
    mt = mail_v[T].all(1)
    if not mt.any() or mt.all():
        return P
    KT = T[~mt]
    Tm = T[mt]
    fn = np.cross(P[Tm[:, 1]] - P[Tm[:, 0]], P[Tm[:, 2]] - P[Tm[:, 0]])
    N = np.zeros_like(P)
    for c in range(3):
        np.add.at(N, Tm[:, c], fn)
    idx = np.where(mail_v & (np.linalg.norm(N, axis=1) > 0))[0]
    n = N[idx] / np.linalg.norm(N[idx], axis=1, keepdims=True)
    h = _ray_first(P[idx] - n * back, n, P, KT, back + 0.05)
    mv = np.isfinite(h) & (h < back + gap)
    P = P.copy()
    P[idx[mv]] += n[mv] * (h[mv] - back - gap)[:, None]
    print("malha afundada (reduzida):", int(mv.sum()), file=sys.stderr)
    return P


def _tuck_under(k, i, back=0.045, gap=0.016):
    """afunda os vertices da peca i do kit que ficam por fora (ou rente) das outras pecas"""
    off = sum(len(p) for p in k.P[:i])
    Pm, Tm = k.P[i], k.T[i] - off
    others = [j for j in range(len(k.P)) if j != i]
    KP = np.vstack([k.P[j] for j in others])
    offs = np.cumsum([0] + [len(k.P[j]) for j in others])
    KT = np.vstack([k.T[j] - sum(len(p) for p in k.P[:j]) + offs[n] for n, j in enumerate(others)])
    key = np.round(Pm / 0.0005).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.ravel()
    fn = np.cross(Pm[Tm[:, 1]] - Pm[Tm[:, 0]], Pm[Tm[:, 2]] - Pm[Tm[:, 0]])
    acc = np.zeros((inv.max() + 1, 3))
    for c in range(3):
        np.add.at(acc, inv[Tm[:, c]], fn)
    N = acc[inv]
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    h = _ray_first(Pm - N * back, N, KP, KT, back + 0.04)
    move = np.isfinite(h) & (h < back + gap)
    dz = np.where(move, h - back - gap, 0.0)
    # vertices repetidos (malha facetada) andam juntos
    dsum = np.zeros(inv.max() + 1); np.minimum.at(dsum, inv, dz)
    k.P[i] = Pm + N * dsum[inv][:, None]
    print("malha afundada sob as placas:", int((dsum < 0).sum()), "pontos", file=sys.stderr)


class Kit:
    def __init__(self, body):
        self.b = body
        self.P, self.T, self.C, self.B, self.W, self.F = [], [], [], [], [], []
        self.nv = 0

    def add(self, P, T, C, B, W, F):
        self.P.append(np.asarray(P, float)); self.T.append(np.asarray(T, int) + self.nv)
        self.C.append(np.asarray(C, float)); self.B.append(np.asarray(B, int)); self.W.append(np.asarray(W, float))
        self.F.append(np.asarray(F, int)); self.nv += len(P)

    def result(self):
        return (np.vstack(self.P), np.vstack(self.T), np.clip(np.vstack(self.C), 0, 255), np.vstack(self.B),
                np.vstack(self.W), np.concatenate(self.F))

    # ------------------------------------------------------------------ casca por secoes
    def shell(self, prof, stations, th0, th1, clear, color, trim=None, weights=None, nth=28, bulge=None, ridge=0.0,
              bead=(True, True, True, True), flare=None, shade=True, close=False, metal=True):
        """stations: posicoes no eixo; th0..th1: arco (rad, 0 = direcao 'up' do perfil); clear: folga (m) ou f(s, th)
        weights(P, s, th) -> (B, W); bulge(s, th) -> raio extra; flare(s, th) -> raio extra nas beiradas"""
        K = prof.K
        R, prev = [], None
        for s in stations:
            prev = prof.radii(s, prev=prev)
            R.append(prev)
        R = np.array(R)
        # alisa ao longo do eixo tambem
        if len(R) > 2:
            R2 = R.copy()
            R2[1:-1] = (R[:-2] + 2 * R[1:-1] + R[2:]) / 4
            R = R2
        full = close or (th1 - th0) >= 2 * np.pi - 1e-6
        th = np.linspace(th0, th1, nth, endpoint=not full)
        bins = (((th + np.pi) / (2 * np.pi)) * K) % K
        rows = []
        for i, s in enumerate(stations):
            r = np.interp(bins, np.arange(K + 1), np.r_[R[i], R[i][0]])
            c = clear(s, th) if callable(clear) else np.full(len(th), clear)
            r = r + c
            if bulge is not None:
                r = r + bulge(s, th)
            if flare is not None:
                r = r + flare(s, th)
            if ridge:
                r = r + ridge * np.exp(-(th / 0.16) ** 2)
            rows.append((s, r))
        # friso enrolado: linhas extras nas pontas (cordao para fora e aba para dentro)
        S = [s for s, _ in rows]
        Rr = [r for _, r in rows]
        trimrow = [False] * len(S)
        ds = 1.0 if stations[-1] > stations[0] else -1.0
        if bead[0]:
            S = [S[0] - ds * 0.004, S[0] - ds * 0.001] + S
            Rr = [Rr[0] - 0.012, Rr[0] + 0.007] + Rr
            trimrow = [True, True] + trimrow
        if bead[1]:
            S = S + [S[-1] + ds * 0.001, S[-1] + ds * 0.004]
            Rr = Rr + [Rr[-1] + 0.007, Rr[-1] - 0.012]
            trimrow = trimrow + [True, True]
        G = np.array([prof.point(s, th, r) for s, r in zip(S, Rr)])        # linhas x colunas x 3
        trimcol = np.zeros(len(th), bool)
        if not full and (bead[2] or bead[3]):
            # mesmo friso nas beiradas laterais do arco
            dth = 0.05
            cols = [G]
            ths = list(th)
            if bead[2]:
                left = np.array([prof.point(s, np.array([th[0] - dth * 0.6]), r[:1] + 0.007)[0] for s, r in zip(S, Rr)])
                left2 = np.array([prof.point(s, np.array([th[0] - dth]), r[:1] - 0.012)[0] for s, r in zip(S, Rr)])
                G = np.concatenate([left2[:, None], left[:, None], G], 1)
                ths = [th[0] - dth, th[0] - dth * 0.6] + ths
                trimcol = np.r_[True, True, trimcol]
            if bead[3]:
                right = np.array([prof.point(s, np.array([th[-1] + dth * 0.6]), r[-1:] + 0.007)[0] for s, r in zip(S, Rr)])
                right2 = np.array([prof.point(s, np.array([th[-1] + dth]), r[-1:] - 0.012)[0] for s, r in zip(S, Rr)])
                G = np.concatenate([G, right[:, None], right2[:, None]], 1)
                ths = ths + [th[-1] + dth * 0.6, th[-1] + dth]
                trimcol = np.r_[trimcol, True, True]
            thv = np.array(ths)
        else:
            thv = th
        nr, nc = G.shape[:2]
        P = G.reshape(-1, 3)
        T = []
        for i in range(nr - 1):
            for j in range(nc if full else nc - 1):
                a, b_ = i * nc + j, i * nc + (j + 1) % nc
                c, d = a + nc, b_ + nc
                T += [[a, b_, c], [b_, d, c]]
        T = np.array(T)
        # para fora do eixo
        cen = P[T].mean(1)
        n = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
        axp = prof.o + np.outer((cen - prof.o) @ prof.d, prof.d)
        if (np.einsum("ij,ij->i", n, cen - axp) < 0).mean() > 0.5:
            T = T[:, ::-1]
        # cores: metal com sombra de cavidade embaixo, brilho em cima; friso
        tri_row = (T.min(1) // nc)
        tri_col = (T % nc).min(1)
        cols = np.tile(np.array(color, float), (len(T), 1))
        if shade:
            nn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
            nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
            k = 0.9 + 0.16 * np.clip(nn @ np.array([0.25, 0.85, 0.45]), 0, 1) - 0.12 * np.clip(-nn[:, 1], 0, 1)
            cols *= k[:, None]
        if trim is not None:
            tr = np.array(trimrow)
            is_trim = tr[np.clip(tri_row, 0, len(tr) - 1)] | tr[np.clip(tri_row + 1, 0, len(tr) - 1)]
            if not full:
                is_trim |= trimcol[tri_col] | trimcol[np.clip(tri_col + 1, 0, nc - 1)]
            cols[is_trim] = np.array(trim, float)
        # pesos
        ss = np.repeat(np.array(S), nc)
        tt = np.tile(thv, nr)
        if weights is None:
            raise ValueError("pesos")
        B, W = weights(P, ss, tt)
        self.add(P, T, cols, B, W, np.full(len(T), 32 if metal else 0))   # 32 = metal (reflexo)

    def disc(self, c, n, r, color, bone, sides=10, h=0.006):
        """rebite / fivela: cupula baixa"""
        n = np.asarray(n, float); n /= np.linalg.norm(n)
        t1 = np.cross(n, [0, 1, 0] if abs(n[1]) < 0.9 else [1, 0, 0]); t1 /= np.linalg.norm(t1)
        t2 = np.cross(n, t1)
        V = [c + n * h] + [c + (t1 * np.cos(a) + t2 * np.sin(a)) * r for a in np.arange(sides) * 2 * np.pi / sides]
        T = [[0, 1 + k, 1 + (k + 1) % sides] for k in range(sides)]
        self.add(V, T, np.tile(np.array(color, float), (sides, 1)), np.tile([bone, bone], (sides + 1, 1)),
                 np.tile([1.0, 0.0], (sides + 1, 1)), np.full(sides, 1 | 32))


def _rigid(bone):
    return lambda P, s, th: (np.tile([bone, bone], (len(P), 1)), np.tile([1.0, 0.0], (len(P), 1)))


def _blend(b0, b1, s0, s1):
    """peso vai de b0 (s <= s0) para b1 (s >= s1)"""
    def f(P, s, th):
        w = np.clip((s - s0) / (s1 - s0), 0, 1)
        B = np.tile([b0, b1], (len(P), 1))
        W = np.c_[1 - w, w]
        return B, W
    return f


def build(ch, kind):
    b = A0.Body(ch)
    k = Kit(b)
    J = b.j
    ji = ch.jidx
    names = b.name
    P = b.P

    def pts(*prefixes, extra=None):
        m = b.named(*prefixes)
        if extra is not None:
            m &= extra
        return P[m]

    torso_pts = pts("spine", "clavicle", "pelvis", "neck")
    waist, chest, neck = J("spine_01")[1], J("spine_03")[1], J("neck_01")
    pel = J("pelvis")
    steel = kind == "steel"
    if steel:
        # cores multiplicadas pela textura de reflexo (media ~1x): base mais escura que a cor final
        metal, trim, dark, gold = (150, 156, 168), (176, 140, 62), (104, 108, 120), (176, 140, 62)
        bright = (176, 180, 192)
    else:
        metal, trim, dark, gold = (118, 122, 132), (176, 178, 186), (92, 94, 102), (196, 162, 76)
        bright = (176, 178, 186)

    # ---------------- tronco (eixo = coluna, 0 rad = frente) ----------------
    tp = Prof(torso_pts, (0, 0, pel[2] + 0.02), (0, 1, 0), (0, 0, 1))
    sp1, sp3, spn = ji["spine_01"], ji["spine_03"], ji["spine_02"]
    w_torso = _blend(sp1, sp3, waist, chest + 0.05)
    top = chest + 0.15
    st = np.linspace(waist + 0.07, top, 9)
    if steel:
        # peitoral (frente, com quina) e costas; cavas dos bracos nas laterais
        k.shell(tp, st, -1.7, 1.7, lambda s, th: 0.024 + 0.006 * np.cos(np.clip(th, -1.6, 1.6)), metal, gold, w_torso,
                nth=32, ridge=0.012, bead=(True, True, True, True))
        k.shell(tp, st[:-1], np.pi - 1.5, np.pi + 1.5, 0.022, metal, bright, w_torso, nth=26,
                bead=(True, True, True, True))
        # barriga: lamelas sobrepostas (cada uma um pouco mais para fora e mais baixa no meio, em V)
        for i in range(3):
            y0 = waist + 0.075 - i * 0.045
            vdip = lambda s, th: 0.0
            sts = np.linspace(y0 + 0.012, y0 - 0.05, 4)
            k.shell(tp, sts, -np.pi, np.pi, 0.024 + 0.006 * i, metal, bright, _blend(ji["pelvis"], sp1, waist - 0.12, waist + 0.05),
                    nth=34, bead=(False, True, False, False), close=True)
        # fraldao (2 lamelas na bacia)
        for i in range(2):
            y0 = waist - 0.07 - i * 0.05
            k.shell(tp, np.linspace(y0 + 0.012, y0 - 0.055, 3), -np.pi, np.pi, 0.034 + 0.008 * i, metal, bright,
                    _rigid(ji["pelvis"]), nth=34, bead=(False, True, False, False), close=True)
        # gola alta
        gp = Prof(pts("neck", extra=np.abs(P[:, 0]) < 0.08), (0, 0, neck[2]), (0, 1, 0), (0, 0, 1))
        k.shell(gp, np.linspace(neck[1] - 0.075, neck[1] + 0.03, 5), -np.pi, np.pi,
                lambda s, th: 0.018 + 0.045 * np.clip((neck[1] - 0.02 - s) / 0.055, 0, 1), dark, gold,
                _blend(sp3, ji["neck_01"], neck[1] - 0.06, neck[1]), nth=30, bead=(True, True, False, False), close=True)
    else:
        # peitoral na frente e placa das costas (com a quina da coluna), presas por correias nos lados
        k.shell(tp, np.linspace(waist + 0.04, top - 0.01, 8), -1.45, 1.45, lambda s, th: 0.026 + 0.008 * (np.abs(th) < 0.5),
                metal, trim, w_torso, nth=26, ridge=0.01)
        k.shell(tp, np.linspace(waist + 0.04, top - 0.035, 8), np.pi - 1.4, np.pi + 1.4, 0.025, metal, trim, w_torso, nth=24,
                bulge=lambda s, th: 0.007 * np.exp(-((th - np.pi) / 0.22) ** 2))
        for sgn in (1, -1):
            for yy in (waist + 0.07, chest - 0.02):
                k.shell(tp, np.linspace(yy - 0.014, yy + 0.014, 2), sgn * np.pi / 2 - 0.2, sgn * np.pi / 2 + 0.2, 0.022,
                        (88, 60, 36), None, w_torso, nth=4, bead=(False, False, False, False), metal=False)
                rr = tp.radii(yy)
                th_ = sgn * np.pi / 2 + 0.12 * sgn
                idx = int(((th_ + np.pi) / (2 * np.pi)) * tp.K) % tp.K
                pnt = tp.point(yy, np.array([th_]), np.array([rr[idx] + 0.028]))[0]
                k.disc(pnt, pnt - tp.o - tp.d * yy, 0.012, bright, sp3, sides=6, h=0.006)
        k.shell(tp, np.linspace(waist - 0.015, waist - 0.06, 3), -np.pi, np.pi, 0.03, (96, 66, 40), (64, 44, 28),
                _rigid(ji["pelvis"]), nth=34, bead=(True, True, False, False), close=True, metal=False)
        # fivela redonda na frente do cinto
        r0 = tp.radii(waist - 0.04)
        zf = pel[2] + 0.02 + r0[tp.K // 2] + 0.042
        k.disc(np.array([0.0, waist - 0.037, zf]), (0, 0, 1), 0.03, gold, ji["pelvis"], sides=12, h=0.012)

    # ---------------- bracos (eixo do ombro para fora; 0 rad = para cima) ----------------
    for side, sfx in ((1, "l"), (-1, "r")):
        sh, el, wr = J("upperarm_" + sfx), J("lowerarm_" + sfx), J("hand_" + sfx)
        iu, il_, ih, ic = ji["upperarm_" + sfx], ji["lowerarm_" + sfx], ji["hand_" + sfx], ji["clavicle_" + sfx]
        arm_pts = pts("upperarm_" + sfx, "clavicle_" + sfx, extra=(P[:, 0] * side > sh[0] * side - 0.06))
        ap = Prof(arm_pts, sh, (side, 0, 0), (0, 1, 0))
        Lu = np.linalg.norm(el - sh)
        # ombreira: casca grande + lamelas descendo o braco
        cap_w = _blend(ic, iu, -0.04, 0.06)
        k.shell(ap, np.linspace(-0.06, 0.075, 6), -1.9, 1.9,
                lambda s, th: 0.034 + 0.012 * np.clip((0.0 - s) / 0.06, 0, 1), metal, trim if steel else bright, cap_w,
                nth=26, bulge=lambda s, th: 0.008 * np.cos(np.clip(th, -1.5, 1.5)))
        nl = 3 if steel else 2
        for i in range(nl):
            s0 = 0.06 + i * 0.042
            k.shell(ap, np.linspace(s0 - 0.01, s0 + 0.05, 3), -1.9 + 0.1 * i, 1.9 - 0.1 * i,
                    0.036 - 0.005 * i, metal, bright if steel else trim, _rigid(iu), nth=22,
                    bead=(False, True, True, True))
        if not steel:   # rebites na ombreira
            for th in (-1.0, -0.4, 0.4, 1.0):
                r = ap.radii(0.0)
                idx = int(((th + np.pi) / (2 * np.pi)) * ap.K) % ap.K
                pnt = ap.point(0.0, np.array([th]), np.array([r[idx] + 0.034 + 0.008 * np.cos(th) + 0.002]))[0]
                nrm = pnt - (sh + 0 * pnt)
                k.disc(pnt, nrm, 0.011, (214, 216, 224), iu, sides=8, h=0.006)
        up_pts = pts("upperarm_" + sfx, extra=(P[:, 0] * side > sh[0] * side + 0.08))
        upr = Prof(up_pts, sh, (side, 0, 0), (0, 1, 0))
        if steel:
            # bracal: lamelas ate o cotovelo
            for i in range(3):
                s0 = 0.17 + i * 0.03
                k.shell(upr, np.linspace(s0, s0 + 0.04, 3), -np.pi, np.pi, 0.02 + 0.003 * i, metal, bright, _rigid(iu),
                        nth=20, bead=(False, True, False, False), close=True)
        else:
            k.shell(upr, np.linspace(Lu - 0.1, Lu - 0.06, 3), -np.pi, np.pi, 0.018, metal, trim, _rigid(iu), nth=20,
                    close=True)
        # cotoveleira (concha atras do cotovelo)
        el_pts = pts("upperarm_" + sfx, "lowerarm_" + sfx, extra=(np.abs(P[:, 0] - el[0]) < 0.09))
        ep = Prof(el_pts, el, (side, 0, 0), (0, 0, -1))
        k.shell(ep, np.linspace(-0.065, 0.065, 6), -1.5, 1.5,
                lambda s, th: 0.022 + 0.02 * np.cos(np.clip(s / 0.065, -1, 1) * np.pi / 2), metal,
                trim if steel else bright, _blend(iu, il_, -0.03, 0.03), nth=18)
        if steel:   # aba da cotoveleira (leque do lado de fora)
            k.shell(ep, np.linspace(-0.035, 0.035, 3), -2.6, -1.5, 0.05, metal, gold, _blend(iu, il_, -0.02, 0.02), nth=8,
                    bead=(True, True, True, True))
        # antebraco: bracelete (aco: inteiro; ferro: aneis)
        fp = Prof(pts("lowerarm_" + sfx, extra=(P[:, 0] * side > el[0] * side + 0.04)), el, (side, 0, 0), (0, 1, 0))
        Lf = np.linalg.norm(wr - el)
        if steel:
            k.shell(fp, np.linspace(0.065, Lf - 0.05, 5), -np.pi, np.pi, 0.017, metal, bright, _rigid(il_), nth=22,
                    close=True)
            # punho da manopla (abre em cone)
            k.shell(fp, np.linspace(Lf - 0.055, Lf + 0.01, 4), -np.pi, np.pi,
                    lambda s, th: 0.018 + 0.03 * np.clip((s - (Lf - 0.055)) / 0.065, 0, 1), metal, gold,
                    _blend(il_, ih, Lf - 0.02, Lf + 0.02), nth=22, close=True)
        else:
            for i in range(3):
                s0 = 0.08 + i * (Lf - 0.13) / 3
                k.shell(fp, np.linspace(s0, s0 + 0.035, 3), -np.pi, np.pi, 0.018, metal, trim, _rigid(il_), nth=20,
                        bead=(True, True, False, False), close=True)
    # maos: luva (molde da propria mao, reduzido)
    a0 = A0.Armor(b)
    hands = b.named("hand", "thumb", "index", "middle", "ring", "pinky")
    wr = J("hand_l")
    a0.piece(hands & (np.abs(P[:, 0]) > wr[0] + 0.005), 0.007 if steel else 0.005, dark if steel else (66, 46, 30), None,
             smooth=1, rim=False, budget=300)
    if not steel:
        # cota de malha por baixo (tronco, quadril, bracos ate o cotovelo)
        el = J("lowerarm_l")
        hip = J("thigh_l")
        a0.piece((b.named("spine", "clavicle", "pelvis") | (b.named("upperarm") & (np.abs(P[:, 0]) < el[0] - 0.07)) |
                  (b.named("thigh") & (P[:, 1] > hip[1] - 0.16))) & (P[:, 1] < neck[1] - 0.03), 0.011, (138, 136, 132),
                 None, smooth=3, shade=A0._mail((138, 136, 132)), rim=False, flat=True)
    # botas de placa: moldadas no proprio pe (sola, peito do pe e calcanhar), alisadas
    an_y = J("foot_l")[1]
    a0.piece(b.named("foot", "ball", "calf") & (P[:, 1] < an_y + 0.06), 0.013, metal, bright, smooth=4, rim=True, budget=260)
    mail_k = None
    for i in range(len(a0.P)):
        if not steel and i == 1:
            mail_k = len(k.P)
        metal_piece = steel or i != 0          # luva de couro (ferro) nao; manopla, cota de malha e botas sim
        k.add(a0.P[i], a0.T[i] - sum(len(p) for p in a0.P[:i]), a0.C[i], a0.Bw[i], a0.Ww[i],
              a0.F[i] | (32 if metal_piece else 0))

    # ---------------- pernas (eixo para baixo; 0 rad = frente) ----------------
    for side, sfx in ((1, "l"), (-1, "r")):
        hip, kn, an, ball = J("thigh_" + sfx), J("calf_" + sfx), J("foot_" + sfx), J("ball_" + sfx)
        it, ic_, iff = ji["thigh_" + sfx], ji["calf_" + sfx], ji["foot_" + sfx]
        thp = Prof(pts("thigh_" + sfx, extra=(P[:, 0] * side > 0.0)), hip, (0, -1, 0), (0, 0, 1))
        Lt = np.linalg.norm(kn - hip)
        hangw = lambda P_, s, th, it=it: (np.tile([it, ji["pelvis"]], (len(P_), 1)), np.tile([0.8, 0.2], (len(P_), 1)))
        # escarcelas: placas penduradas na frente/lado da coxa
        n_t = 2
        for i in range(n_t):
            s0 = 0.1 + i * 0.07
            th_c = -side * 0.35 if steel else -side * 1.2      # lado de fora da coxa
            k.shell(thp, np.linspace(s0 - 0.015, s0 + 0.07, 3), th_c - 1.0, th_c + 1.0, 0.038 + 0.007 * i,
                    metal, bright if steel else trim, hangw, nth=16, bead=(False, True, True, True))
        if steel:
            # coxote (frente da coxa)
            k.shell(thp, np.linspace(0.25, Lt - 0.07, 4), -1.6, 1.6, 0.024, dark, None, _rigid(it), nth=18,
                    bead=(True, True, True, True))
        # joelheira (concha na frente do joelho) com abas
        kp = Prof(pts("thigh_" + sfx, "calf_" + sfx, extra=(np.abs(P[:, 1] - kn[1]) < 0.12) & (P[:, 0] * side > 0)),
                  kn, (0, -1, 0), (0, 0, 1))
        k.shell(kp, np.linspace(-0.075, 0.075, 6), -1.55, 1.55,
                lambda s, th: 0.024 + 0.024 * np.cos(np.clip(s / 0.075, -1, 1) * np.pi / 2), metal,
                gold if steel else bright, _blend(it, ic_, -0.03, 0.03), nth=18)
        if steel:
            for sgn in (1, -1):
                k.shell(kp, np.linspace(-0.04, 0.04, 3), sgn * 1.45 - 0.45, sgn * 1.45 + 0.45, 0.04, metal, gold,
                        _blend(it, ic_, -0.02, 0.02), nth=6, bead=(True, True, True, True))
        # greva / caneleira
        cp = Prof(pts("calf_" + sfx), kn, (0, -1, 0), (0, 0, 1))
        Lc = np.linalg.norm(an - kn)
        if steel:
            k.shell(cp, np.linspace(0.08, Lc - 0.045, 6), -np.pi, np.pi, 0.02, metal, bright, _rigid(ic_), nth=24,
                    ridge=0.01, close=True)
        else:
            k.shell(cp, np.linspace(0.09, Lc - 0.05, 5), -np.pi, np.pi, 0.02, metal, trim, _rigid(ic_), nth=18, ridge=0.008,
                    close=True)
        # botas de placa: tornozeleira, calcanhar e lamelas sobre o pe ate a biqueira
        # tornozeleira (anel em volta do tornozelo, presa a canela e ao pe)
        k.shell(cp, np.linspace(Lc - 0.06, Lc - 0.005, 3), -np.pi, np.pi, 0.026,
                metal, trim if not steel else gold, _blend(ic_, iff, Lc - 0.03, Lc), nth=18, close=True,
                bead=(True, True, False, False))
    if mail_k is not None:
        # a cota de malha nao passa por fora das placas: onde tem placa por cima, a malha afunda para baixo dela
        _tuck_under(k, mail_k)
    if not steel:
        # aba de pano vermelha na frente: agora e tecido simulado no jogo (src/cloth.c, flap_*);
        # aqui so fica a posicao do topo (ancoras ANC_FLAP_L/R no quadril)
        zf0 = pel[2] + 0.02 + tp.radii(waist - 0.08)[tp.K // 2] + 0.035
        ch.flap = (0.085, waist - 0.06, zf0)
    res = k.result()
    # marca dos vertices da cota de malha (para afundar de novo depois de reduzir os triangulos)
    mm = np.zeros(len(res[0]), bool)
    if mail_k is not None:
        o = sum(len(p) for p in k.P[:mail_k])
        mm[o:o + len(k.P[mail_k])] = True
    if not hasattr(ch, "mail_mask"):
        ch.mail_mask = {}
    ch.mail_mask[kind] = mm
    return res
