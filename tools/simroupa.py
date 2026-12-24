"""Simulacao das roupas (camisa/tunica e calca) no corpo do jogo. Resultado: malhas de alta resolucao na pose
neutra (bracos soltos), com as coordenadas do molde. Usa garment.py."""
import os
import sys

import numpy as np
from scipy.spatial import ConvexHull, cKDTree

import garment as gm
import geo

RIDLE = 25      # clipe "parado relaxado" do jogo (bracos soltos)
sst = lambda a, b, x: (lambda s: s * s * (3 - 2 * s))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1))


def section(P, T, c, n, rmax=None):
    """pontos do corte da malha pelo plano (c, n)"""
    e = gm.edges(T)
    d = (P - c) @ n
    m = d[e[:, 0]] * d[e[:, 1]] < 0
    a, b = e[m, 0], e[m, 1]
    s = (d[a] / (d[a] - d[b]))[:, None]
    q = P[a] + (P[b] - P[a]) * s
    if rmax is not None:
        q = q[np.linalg.norm(q - c, axis=1) < rmax]
    return q


def frame(n):
    n = np.asarray(n, float) / np.linalg.norm(n)
    r = np.array([0, 0, 1.0]) if abs(n[2]) < 0.9 else np.array([1.0, 0, 0])
    u = np.cross(r, n); u /= np.linalg.norm(u)
    return u, np.cross(n, u)


def hull_profile(q, c, u, v, n=72):
    """raio do contorno convexo dos pontos q em volta de c, por angulo (atan2(v,u))"""
    p = np.c_[(q - c) @ u, (q - c) @ v]
    h = p[ConvexHull(p).vertices]
    ang = np.linspace(-np.pi, np.pi, n, endpoint=False)
    out = np.zeros(n)
    a, b = h, np.roll(h, -1, 0)
    e = b - a
    for i, t in enumerate(ang):
        d = np.array([np.cos(t), np.sin(t)])
        den = d[0] * e[:, 1] - d[1] * e[:, 0]
        ok = np.abs(den) > 1e-12
        tt = np.where(ok, (a[:, 0] * e[:, 1] - a[:, 1] * e[:, 0]) / np.where(ok, den, 1), -1)
        uu = np.where(ok, (a[:, 0] * d[1] - a[:, 1] * d[0]) / np.where(ok, den, 1), -1)
        k = ok & (tt > 0) & (uu > -1e-9) & (uu < 1 + 1e-9)
        out[i] = tt[k].max() if k.any() else 0
    return ang, out


class Ring:
    """aro (cinto, punho, cano da bota): centro, eixo e raio por angulo"""

    def __init__(self, P, T, c, axis, rmax=None, pad=0.008):
        self.c = np.asarray(c, float)
        self.n = np.asarray(axis, float) / np.linalg.norm(axis)
        self.u, self.v = frame(self.n)
        q = section(P, T, self.c, self.n, rmax)
        self.c = self.c + self.u * (((q - self.c) @ self.u).max() + ((q - self.c) @ self.u).min()) / 2 + \
            self.v * (((q - self.c) @ self.v).max() + ((q - self.c) @ self.v).min()) / 2
        self.ang, self.r = hull_profile(q, self.c, self.u, self.v)
        self.r = self.r + pad

    def rad(self, t):
        return np.interp(t, self.ang, self.r, period=2 * np.pi)

    def coords(self, x):
        d = x - self.c
        a = d @ self.n
        x_, y_ = d @ self.u, d @ self.v
        return a, np.hypot(x_, y_), np.arctan2(y_, x_)

    def point(self, a, r, t):
        return self.c + np.outer(a, self.n) + np.outer(r * np.cos(t), self.u) + np.outer(r * np.sin(t), self.v)


def cinch(cl, rings, bodyP, bodyT, steps=14, frames=4, k=0.12, **kw):
    """aperta varios aros aos poucos. rings: lista de (Ring, idx, alvo axial por particula, raio extra)"""
    b = np.repeat(bodyP[None], frames + 1, 0)
    st = []
    for R, ids, ax, ex, tt in rings:
        a, r, t = R.coords(cl.x[ids])
        st.append((a, r, t))
    for s in range(steps):
        f = sst(0, 1, (s + 1) / steps)
        tk = np.zeros(len(cl.x)); tg = cl.x.copy()
        for (R, ids, ax, ex, tt), (a0, r0, t0) in zip(rings, st):
            a, r, t = R.coords(cl.x[ids])
            if tt is not None:                       # pregas repartidas em volta do aro
                d = (tt - t0 + np.pi) % (2 * np.pi) - np.pi
                t = t0 + d * f
            rt = R.rad(t) + ex
            rr = np.minimum(r, r0 * (1 - f) + rt * f)
            rr = np.maximum(rr, np.minimum(rt - 0.004, r))
            aa = a0 * (1 - f) + ax * f
            tg[ids] = R.point(aa, rr, t)
            tk[ids] = k
        cl.run(b, bodyT, tgt0=tg, tgt1=tg, tk=tk, **kw)


def hold(cl, rings, k=0.12):
    """alvos fixos dos aros na posicao atual (para os proximos assentamentos)"""
    tk = np.zeros(len(cl.x)); tg = cl.x.copy()
    for R, ids, ax, ex, tt in rings:
        a, r, t = R.coords(cl.x[ids])
        if tt is not None:
            t = tt
        rr = np.minimum(r, R.rad(t) + ex)
        tg[ids] = R.point(np.asarray(ax), rr, t)
        tk[ids] = k
    return tg, tk


def strap_ring(B, bN, sp):
    """aro da alca a tiracolo: plano que passa no ombro direito e no quadril esquerdo"""
    a = sp["alca"]
    S, H = np.array(a["ombro"]), np.array(a["quadril"])
    d = nrm(S - H)
    n = nrm(np.cross(d, np.array([0.0, 0, 1.0])))
    P = bN[: len(B.wP)]
    q = P[(np.abs((P - S) @ n) < 0.02)]
    c = 0.5 * (S + H)
    c[2] = 0.5 * (P[(np.abs(P[:, 1] - c[1]) < 0.02) & (np.abs(P[:, 0] - c[0]) < 0.03), 2].max() + P[(np.abs(P[:, 1] - c[1]) < 0.02) & (np.abs(P[:, 0] - c[0]) < 0.03), 2].min())
    return Ring(P, B.torso, c, n, rmax=0.60, pad=sp["alca"].get("pad", 0.020))


def nrm(v):
    return np.asarray(v, float) / np.linalg.norm(v)


# ---------------------------------------------------------------- camisa

def belt_angles(R, cl, ids, sp):
    """angulo de cada ponto do molde no cinto: a frente ocupa a metade da frente do contorno e as costas a outra,
    por igual (muitas pregas pequenas em vez de uma dobra funda no meio)"""
    n = 720
    ph = (np.arange(n) + 0.5) / n * 2 * np.pi - np.pi                   # azimute: 0 = frente, + = esquerda
    d = np.c_[np.sin(ph), np.zeros(n), np.cos(ph)]
    t = np.arctan2(d @ R.v, d @ R.u)
    p = R.point(np.zeros(n), R.rad(t), t)
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    q = lambda a: np.interp(a, ph, s)
    f0, f1 = q(-np.pi / 2), q(np.pi / 2)
    L = s[-1] + s[1]
    x = np.clip(cl.uv[ids, 0] / sp.get("Ww", sp["W"]), -1, 1)
    front = cl.pan[ids] == 0
    sf = f0 + (x + 1) / 2 * (f1 - f0)
    sb = f1 + (1 - x) / 2 * (L - (f1 - f0))
    ss = np.where(front, sf, np.where(sb > s[-1], sb - L, sb))
    az = np.interp(ss, s, ph)
    dd = np.c_[np.sin(az), np.zeros(len(az)), np.cos(az)]
    return np.arctan2(dd @ R.v, dd @ R.u)


def shirt_panel(sp, front, h):
    ya, W, s0, s1, s2, xe, hem = sp["ya"], sp["W"], sp["s0"], sp["s1"], sp["s2"], sp["xe"], sp["hem"]
    nx, ny = sp["nx"], sp["ny"]
    nf = sp["nf"] if front else sp["nb"]
    Ww, Wh = sp.get("Ww", W), sp.get("Wh", W)      # cintura e barra
    yw = sp["yw"]
    xl = sp["xl"]                                   # cotovelo no molde
    r = sp.get("r", 0.07)
    xa = W + sp.get("dxa", -0.035)                  # cava (costura da manga)
    dt = sp.get("ombro", 0.024)
    top = np.array([(nx, ny), (nx + 0.55 * (xa - nx), ny - 0.25 * dt), (xa, ya + s0 + 0.004 - dt), (xl, ya + s1), (xe, ya + s2)])
    end = [(xe, ya + s2), (xe, ya - s2)]
    und = np.vstack([[(xe, ya - s2), (xl, ya - s1)], gm.curve((W + r, ya - s0), (W, ya - s0), (W, ya - s0 - r))])
    side = np.vstack([[(W, ya - s0 - r)], gm.curve((W, ya - s0 - r), (Ww, yw + 0.10), (Ww, yw), 8)[1:],
                      gm.curve((Ww, yw), (Ww + 0.3 * (Wh - Ww), yw - 0.08), (Wh, hem + sp["vent"]), 8)[1:]])
    vent = [(Wh, hem + sp["vent"]), (Wh + 0.004, hem)]
    hemc = gm.curve((Wh + 0.004, hem), (0, hem - sp.get("hemdrop", 0.012)), (-Wh - 0.004, hem), 15)
    mir = lambda p: np.asarray(p)[::-1] * np.array([-1, 1.0])
    neckr = gm.curve((0, nf), (nx * 0.92, nf), (nx, ny), 14)
    segs = [("top_r", top), ("end_r", end), ("und_r", und), ("side_r", side), ("vent_r", vent), ("hem", hemc),
            ("vent_l", mir(vent)), ("side_l", mir(side)), ("und_l", mir(und)), ("end_l", mir(end)), ("top_l", mir(top))]
    if front and sp.get("slit", 0) > 0:
        w = sp["slitw"]
        L = sp["slit"]
        # ponto do decote onde a fenda comeca
        k = np.searchsorted(neckr[:, 0], w)
        t = (w - neckr[k - 1, 0]) / (neckr[k, 0] - neckr[k - 1, 0])
        y0 = neckr[k - 1, 1] + t * (neckr[k, 1] - neckr[k - 1, 1])
        nr = np.vstack([[(w, y0)], neckr[k:]])
        sl = np.array([(w, y0), (w * 0.62, nf - L * 0.45), (0.0, nf - L)])
        segs += [("neck_l", mir(nr)), ("slit_l", mir(sl)[::-1]), ("slit_r", sl[::-1]), ("neck_r", nr)]
    else:
        segs += [("neck", np.vstack([mir(neckr), neckr[1:]]))]
    lines = [("cava_r", [(xa, ya + s0 + 0.002 - dt), (xa, ya - s0 + 0.004 + (0 if xa > W + r else 0))]),
             ("cava_l", [(-xa, ya + s0 + 0.002), (-xa, ya - s0 + 0.004)])]
    return gm.Panel(segs, h, lines=())


def pants_volume(B, P, pants, y0, y1):
    """deslocamento (n,3) que leva a pele do quadril e das coxas ate a calca"""
    Q, QT = np.asarray(pants[0], float), np.asarray(pants[1])
    N = geo.vnormals(P, B.noHand)
    tors = np.zeros(len(P), bool); tors[np.unique(B.torso)] = True
    ids = np.nonzero(tors & (P[:, 1] > y0 - 0.06) & (P[:, 1] < y1 + 0.02))[0]
    kd = cKDTree(Q)
    d = np.zeros(len(P))
    for i in ids:
        nb = kd.query_ball_point(P[i] + N[i] * 0.02, 0.05)
        if not nb:
            continue
        q = Q[nb] - P[i]
        a = q @ N[i]
        lat = np.linalg.norm(q - a[:, None] * N[i], axis=1)
        k = (lat < 0.014) & (a > 0)
        if k.any():
            d[i] = min(a[k].max(), 0.045)
    # por dentro das coxas nao cresce
    inn = np.clip(-N[:, 0] * np.sign(P[:, 0]), 0, 1)
    d *= 1 - sst(0.25, 0.75, inn)
    e = gm.edges(B.noHand)
    n = len(P)
    import scipy.sparse as sp_
    W = sp_.coo_matrix((np.ones(2 * len(e)), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]])), shape=(n, n)).tocsr()
    deg = np.maximum(np.asarray(W.sum(1)).ravel(), 1)
    on = np.zeros(n, bool); on[ids] = True
    for _ in range(14):
        d = np.where(on, 0.4 * d + 0.6 * (W @ d) / deg, 0)
    d *= sst(y1 + 0.02, y1 - 0.04, P[:, 1])
    return N * d[:, None]


def build_shirt(B, S_ref, sp, pants=None, log=print):
    """-> dict com a malha final. pants: (P, T) da calca ja simulada (o pano cai por cima dela)"""
    Lt = B.local0
    Ln = B.neutral(S_ref)
    bT = B.noHand
    body = lambda L: B.pose_body(B.skin(L))
    if pants is not None:                            # o corpo "veste" o volume da calca (malha fechada: a barra cai lisa)
        dv = pants_volume(B, body(Lt), pants, sp["hem"] - 0.10, pants[0][:, 1].max() - 0.01)
        body = lambda L: B.pose_body(B.skin(L)) + dv
    h = sp.get("h", 0.021)
    F, K = shirt_panel(sp, True, h), shirt_panel(sp, False, h)
    cl = gm.Cloth()
    of = cl.add(F, np.c_[F.P, np.full(len(F.P), 0.19)], "f")
    ok = cl.add(K, np.c_[K.P, np.full(len(K.P), -0.21)], "k", flip=True)
    for s in ("top_r", "top_l", "und_r", "und_l", "side_r", "side_l"):
        a, b = F.seg[s], K.seg[s]
        assert len(a) == len(b), (s, len(a), len(b))
        cl.sew(a + of, b + ok)
    for s in ("vent_r", "vent_l"):                   # abertura lateral alinhavada enquanto os bracos descem
        cl.sew(F.seg[s] + of, K.seg[s] + ok, "alinhavo")
    cl.finish(bend_c=sp["bend"] * 40, stretch_c=2e-8)
    cl.bodyT2 = B.torso
    if sp.get("barra_livre"):
        cl.attr["psel"] = ((np.abs(cl.uv[:, 0]) < sp["W"] + 0.03) & (cl.uv[:, 1] < sp["ya"] - sp["s0"] - 0.11)).astype(float)
    b0 = body(Lt)
    g0 = cl.seam_gap()
    still = lambda P, n: np.repeat(P[None], n + 1, 0)
    cl.run(still(b0, 50), bT, sl0=g0, sl1=0.0, gravity=0.0, damp=8.0, thick=0.005, fric=0.15)
    cl.run(still(b0, 20), bT, gravity=1.0, damp=8.0, thick=0.005, fric=0.15)
    log("  costura: folga maxima %.1f mm" % (1000 * cl.seam_gap().max()))
    xT = cl.x.copy()                                  # em T: para saber o que e manga
    n = 85
    fr = np.array([body(B.mix(Lt, Ln, float(sst(0, 0.92, i / n)))) for i in range(n + 1)])
    cl.run(fr, bT, gravity=7.0, damp=3.0, thick=sp.get("thick", 0.006), selfd=0.011, fric=0.12)
    bN = fr[-1]
    cl.run(still(bN, 25), bT, gravity=9.8, damp=3.0, thick=sp.get("thick", 0.006), selfd=0.011, fric=0.10)
    cl.open_seams("alinhavo")
    cl.run(still(bN, 20), bT, gravity=9.8, damp=2.0, thick=sp.get("thick", 0.006), selfd=0.011, fric=0.10)
    # aros: cinto e punhos
    G = B.globals(Ln)
    J = lambda nme: G[B.idx[nme]][:3, 3]
    rings = []
    def make_rings():
        out = []
        zc = 0.5 * (bN[(np.abs(bN[:, 1] - sp["y_belt"]) < 0.02) & (np.abs(bN[:, 0]) < 0.06), 2].max() +
                    bN[(np.abs(bN[:, 1] - sp["y_belt"]) < 0.02) & (np.abs(bN[:, 0]) < 0.06), 2].min())
        R = Ring(bN, B.torso, (0, sp["y_belt"], zc), (0, 1, 0), rmax=0.30, pad=0.007)
        ym = sp["y_belt"] - sp["blouse"]
        tors = np.abs(cl.uv[:, 0]) < sp["W"] + 0.03
        ids = np.nonzero(tors & (np.abs(cl.uv[:, 1] - ym) < sp["belt_h"] * 0.5))[0]
        out.append((R, ids, cl.uv[ids, 1] - ym, 0.0, belt_angles(R, cl, ids, sp)))
        if sp.get("cuff_t"):
            for sd, sg in (("l", 1), ("r", -1)):
                e, w = J("lowerarm_" + sd), J("hand_" + sd)
                ax = w - e; L = np.linalg.norm(ax); ax /= L
                c = e + ax * L * sp["cuff_t"]
                Rr = Ring(bN, B.arm[sg], c, ax, rmax=0.09, pad=sp.get("cuff_pad", 0.007))
                um = sp["xe"] - sp["cuff_h"] * 0.5
                ids = np.nonzero(np.abs(cl.uv[:, 0] * sg - um) < sp["cuff_h"] * 0.5 + 1e-4)[0]
                out.append((Rr, ids, cl.uv[ids, 0] * sg - um, 0.0, None))
        if sp.get("alca") and strap_on[0]:
            Rs = strap_ring(B, bN, sp)
            a, r, t = Rs.coords(cl.x)
            tors = (np.abs(cl.uv[:, 0]) < sp["W"] + 0.02) & (cl.x[:, 1] > sp["y_belt"] + 0.035)
            ids = np.nonzero(tors & (np.abs(a) < 0.014) & (r > Rs.rad(t)))[0]
            out.append((Rs, ids, a[ids], 0.0, None))
        return out
    strap_on = [False]
    rings = make_rings()
    cinch(cl, rings, bN, bT, steps=16, frames=4, gravity=9.8, damp=3.0, thick=sp.get("thick", 0.006), selfd=0.010, fric=0.12)
    tg, tk = hold(cl, rings)
    lac = None
    cl.run(still(bN, 45), bT, gravity=9.8, damp=2.0, thick=sp.get("thick", 0.006), selfd=0.010, fric=0.12, tgt0=tg, tgt1=tg, tk=tk)
    log("  grosso pronto: %d vertices" % len(cl.x))
    if sp.get("alca") and sp["alca"].get("aperta"):          # alca da bolsa apertando o pano no peito e nas costas
        strap_on[0] = True
        rings = make_rings()
        cinch(cl, rings, bN, bT, steps=10, frames=3, k=sp["alca"].get("k", 0.05), gravity=9.8, damp=4.0, thick=sp.get("thick", 0.006), selfd=0.010, fric=0.12)
        tg, tk = hold(cl, rings)
        cl.run(still(bN, 20), bT, gravity=9.8, damp=3.0, thick=sp.get("thick", 0.006), selfd=0.010, fric=0.35, tgt0=tg, tgt1=tg, tk=tk)
    # refino: dobras finas
    cl.attr["xT"] = xT
    cl.refine(bend_c=sp["bend"] * 10)
    rings = make_rings()
    tg, tk = hold(cl, rings)
    cl.run(still(bN, 12), bT, gravity=9.8, damp=6.0, thick=sp.get("thick", 0.006) - 0.001, selfd=0.0065, fric=0.35, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    tg, tk = hold(cl, rings)
    cl.run(still(bN, sp.get("fine", 45)), bT, gravity=9.8, damp=2.5, thick=sp.get("thick", 0.006) - 0.001, selfd=0.0065, fric=0.4, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    log("  fino pronto: %d vertices, costura %.1f mm" % (len(cl.x), 1000 * cl.seam_gap().max()))
    return dict(cl=cl, body=bN, body0=B.pose_body(B.skin(Ln)), bodyT=bT, Ln=Ln, rings=rings, xT=cl.attr["xT"], sp=sp)


# ---------------------------------------------------------------- calca

def pants_panel(sp, h, back, counts=None):
    """meia calca (perna + meio quadril), centro em x = 0, perna para +x"""
    yw, yc, yb = sp["yw"], sp["yc"], sp["yb"]
    wx, hx = sp["waist"], sp["hip"]                 # quartos de cintura e quadril
    ext = sp["ext"] * (1.35 if back else 1.0)       # gancho
    prof = np.asarray(sp["prof"], float)            # (y, meia volta da perna)
    axm = lambda y: np.interp(-y, -prof[:, 0], prof[:, 1])
    xa = sp["xleg"]                                  # eixo da perna no molde
    ys = np.linspace(yc, yb, 16)
    half = axm(ys) * 0.5
    t = sst(yc, yc - 0.28, ys)
    # por dentro: do gancho ate a vertical da perna; por fora: do quadril ate a vertical
    inn = -ext * (1 - t) + (xa - half) * t
    out = inn + 2 * half
    outer = np.vstack([gm.curve((wx, yw), (hx, 0.5 * (yw + yc) + 0.03), (out[0], yc), 10)[:-1], np.c_[out, ys]])
    center = gm.curve((0, yc + 0.11), (0, yc + 0.012), (-ext, yc), 9)
    segs = [("cint", [(0, yw), (wx, yw)]), ("fora", outer), ("barra", [(out[-1], yb), (inn[-1], yb)]),
            ("dentro", np.c_[inn, ys][::-1]), ("centro", np.vstack([center[::-1], [(0, yw)]]))]
    return gm.Panel(segs, h, counts=counts), (ys, inn, out)


def build_pants(B, sp, boots=None, log=print):
    """boots: (P, T) das botas: a calca entra no cano e embola por cima da borda"""
    bN = B.pose_body(B.skin(B.local0))
    bT = B.noHand
    if boots is not None:
        ym = bN[bT][:, :, 1].max(1)
        bT = bT[ym > sp.get("boca", 0.12) + 0.045]   # a canela dentro da bota nao aparece
        bT = np.vstack([bT, np.asarray(boots[1]) + len(bN)])
        bN = np.vstack([bN, boots[0]])
    h = sp.get("h", 0.021)
    cl = gm.Cloth()
    offs = {}
    pans = {}
    for sd, sg in (("l", 1), ("r", -1)):
        for bk in (False, True):
            cnt = {k_: len(v_) - 1 for k_, v_ in pans["lf"].seg.items()} if pans else None
            pn, (ys, inn, out) = pants_panel(sp, h, bk, cnt)
            y = pn.P[:, 1]; xm = pn.P[:, 0]
            i0 = np.interp(-y, -ys, inn, left=0.0); o0 = np.interp(-y, -ys, out)
            k = sst(sp["yc"] + 0.10, sp["yc"] - 0.02, y)
            hw = np.minimum(0.5 * (o0 - i0), 0.108)
            x3 = xm * (1 - k) + (0.116 + ((xm - i0) / np.maximum(o0 - i0, 1e-6) * 2 - 1) * hw) * k
            x3 = np.maximum(x3, 0.004 * k)
            z = np.full(len(y), -0.20 if bk else 0.16)
            nm = sd + ("k" if bk else "f")
            # frente e costas viradas para fora
            flip = (sg < 0) != bk
            offs[nm] = cl.add(pn, np.c_[sg * x3, y, z], nm, flip=flip)
            pans[nm] = pn
    S = lambda a, sa, b, sb: cl.sew(pans[a].seg[sa] + offs[a], pans[b].seg[sb] + offs[b])
    for sd in "lr":
        S(sd + "f", "fora", sd + "k", "fora")
        S(sd + "f", "dentro", sd + "k", "dentro")
    for bk in "fk":
        S("l" + bk, "centro", "r" + bk, "centro")
    cl.finish(bend_c=sp["bend"] * 40)
    still = lambda n: np.repeat(bN[None], n + 1, 0)
    th = sp.get("thick", 0.005)
    g0 = cl.seam_gap()
    # cintura presa na altura certa
    R = Ring(bN, B.torso, (0, sp["yw"] - 0.012, -0.02), (0, 1, 0), rmax=0.30, pad=0.004)
    idw = np.nonzero(cl.uv[:, 1] > sp["yw"] - 0.03)[0]
    axw = cl.uv[idw, 1] - (sp["yw"] - 0.012)
    cl.run(still(55), bT, sl0=g0, sl1=0.0, gravity=0.0, damp=8.0, thick=th, fric=0.1)
    log("  calca costurada: folga maxima %.1f mm" % (1000 * cl.seam_gap().max()))
    leg = lambda sg: B.wT[(np.sign(bN[B.wT][:, :, 0].mean(1)) == sg) & (bN[B.wT][:, :, 1].mean(1) < sp["yc"] - 0.02)]
    rings = []
    def make():
        idw = np.nonzero(cl.uv[:, 1] > sp["yw"] - 0.03)[0]
        out = [(R, idw, cl.uv[idw, 1] - (sp["yw"] - 0.012), 0.0, None)]
        if sp.get("boca"):
            for sg in (1, -1):
                c = np.array([0.114 * sg, sp["boca"], -0.04])
                Rr = Ring(bN, leg(sg), c, (0, 1, 0), rmax=0.13, pad=sp["boca_pad"])
                side = np.array([nm[0] == ("l" if sg > 0 else "r") for nm, _, _ in cl.names])[cl.pan]
                ids = np.nonzero(side & (cl.uv[:, 1] < sp["yb"] + 0.024))[0]
                out.append((Rr, ids, cl.uv[ids, 1] - sp["yb"] - 0.012, 0.0, None))
        return out
    rings = make()
    cinch(cl, rings, bN, bT, steps=14, frames=4, gravity=3.0, damp=5.0, thick=th, selfd=0.010, fric=0.2)
    tg, tk = hold(cl, rings)
    cl.run(still(50), bT, gravity=9.8, damp=3.0, thick=th, selfd=0.010, fric=0.35, tgt0=tg, tgt1=tg, tk=tk)
    cl.refine(bend_c=sp["bend"] * 10)
    rings = make()
    tg, tk = hold(cl, rings)
    cl.run(still(12), bT, gravity=9.8, damp=6.0, thick=th - 0.001, selfd=0.0065, fric=0.35, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    tg, tk = hold(cl, rings)
    cl.run(still(45), bT, gravity=9.8, damp=2.5, thick=th - 0.001, selfd=0.0065, fric=0.4, tgt0=tg, tgt1=tg, tk=tk, sub=20)
    log("  calca fina: %d vertices, costura %.1f mm" % (len(cl.x), 1000 * cl.seam_gap().max()))
    return dict(cl=cl, body=bN, sp=sp)


def pants_specs(key, name):
    m = key == "m"
    if m:
        sp = dict(yw=1.055, yc=0.862, waist=0.235, hip=0.268, ext=0.055, xleg=0.114)
    else:
        sp = dict(yw=1.075, yc=0.858, waist=0.218, hip=0.285, ext=0.060, xleg=0.114)
    if name == "hunter":
        # sobra de pano em cima da bota: no homem entra no cano; na mulher (cano justo) franze logo acima da borda
        e, bo = (0.095, 0.450) if m else (0.092, 0.456)
        yb = bo - e
        sp.update(yb=yb, boca=bo, boca_pad=-0.004 if m else -0.003, bend=2.0e-6,
                  prof=[(0.90, 0.345), (0.72, 0.330), (0.50, 0.300), (yb, 0.262)] if m else
                       [(0.90, 0.350), (0.72, 0.320), (0.52, 0.285), (yb, 0.250)])
    elif name == "linen":
        sp.update(yb=0.105, bend=4e-7,
                  prof=[(0.90, 0.336), (0.75, 0.318), (0.55, 0.226), (0.42, 0.232), (0.25, 0.204), (0.105, 0.190)] if m else
                       [(0.90, 0.345), (0.75, 0.306), (0.55, 0.212), (0.42, 0.222), (0.25, 0.198), (0.105, 0.186)])
    else:
        e, bo = (0.046, 0.374) if m else (0.044, 0.378)
        yb = bo - e
        sp.update(yb=yb, boca=bo, boca_pad=-0.004 if m else -0.003, bend=1.0e-6,
                  prof=[(0.90, 0.340), (0.72, 0.316), (0.52, 0.254), (yb, 0.222)] if m else
                       [(0.90, 0.348), (0.72, 0.303), (0.52, 0.240), (yb, 0.214)])
    return sp


def specs(key, name):
    """medidas do molde por corpo e roupa"""
    m = key == "m"
    if m:
        sp = dict(ya=1.455, W=0.335, s0=0.150, s1=0.128, s2=0.105, xe=0.785, xl=0.47, hem=0.80, nx=0.092, ny=1.598,
                  nf=1.512, nb=1.580, yw=1.08, y_belt=1.085, blouse=0.035, belt_h=0.046, vent=0.09, r=0.07,
                  Ww=0.305, Wh=0.318)
    else:
        sp = dict(ya=1.418, W=0.268, s0=0.114, s1=0.100, s2=0.086, xe=0.715, xl=0.40, hem=0.80, nx=0.083, ny=1.540,
                  nf=1.462, nb=1.522, yw=1.11, y_belt=1.115, blouse=0.026, belt_h=0.042, vent=0.09, r=0.06,
                  Ww=0.238, Wh=0.300)
    if name == "hunter":
        sp.update(slit=0.135 if m else 0.115, slitw=0.026 if m else 0.022, bend=2.2e-6, cuff_t=0.80 if m else 0.82, cuff_h=0.028)
        sp["alca"] = dict(ombro=(-0.108, 1.555, -0.05) if m else (-0.095, 1.495, -0.05), quadril=(0.185, 1.00, 0.0) if m else (0.175, 1.02, 0.0))
    elif name == "linen":
        sp.update(slit=0.115 if m else 0.10, slitw=0.007, bend=2.2e-6, cuff_h=0.026, belt_h=0.040, blouse=0.022,
                  cuff_t=0.36 if m else 0.36, xe=0.70 if m else 0.635, s2=0.100 if m else 0.082,
                  nx=0.086 if m else 0.076, nf=1.520 if m else 1.472, hem=0.815)
        if m:
            sp.update(W=0.318, s0=0.142, s1=0.120, Ww=0.285, Wh=0.306)
        else:
            sp.update(W=0.258, s0=0.108, Ww=0.225, Wh=0.292)
    else:
        sp.update(slit=0.060 if m else 0.052, slitw=0.012, bend=1.2e-7, belt_h=0.036, blouse=0.026, thick=0.009,
                  xe=0.735 if m else 0.665, s0=0.150 if m else 0.112, s1=0.110 if m else 0.088, s2=0.068 if m else 0.057,
                  cuff_t=0.93, cuff_h=0.022, cuff_pad=0.0095,
                  nx=0.100 if m else 0.088, nf=1.500 if m else 1.450, hem=0.665 if m else 0.675, vent=0.06, hemdrop=0.006)
        if m:
            sp.update(W=0.340, Ww=0.320, Wh=0.365)
        else:
            sp.update(W=0.275, Ww=0.250, Wh=0.330)
    return sp
