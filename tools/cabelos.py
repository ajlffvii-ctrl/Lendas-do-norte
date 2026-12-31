"""Cabelos e barbas, montados aqui com lencois, mechas (fitas que seguem o couro cabeludo e caem), trancas, coques e rabos. Os fios e as pontas
macias vem da folha de cabelo_fios.py; o que cai solto fica preso a cadeias de nos que balancam no jogo (src/pelo.h)."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_cabecas as bc     # noqa: E402
import build_humans as bh      # noqa: E402
import cabeca_malha as cm      # noqa: E402
import cabelo_fios as fi       # noqa: E402
import cabeca_pele as cp       # noqa: E402

R = np.radians
F_FIO = bc.F_HAIR | bc.F_TWO | bc.F_CAB
F_COR = bc.F_CAB | bc.F_TWO                         # couro e metal das amarras: cor propria
GOLA = 0.030                                        # folga a mais atras do pescoco, por causa das golas
DENS = 640.0                                        # pontos da textura por metro


def norm(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def ss(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Cranio:
    """superficie lisa do couro cabeludo em coordenadas esfericas: az = 0 frente, + para a esquerda do personagem (+x); el = altura"""

    def __init__(s, p):
        cb = p.cb; s.p = p; s.fem = p.fem; s.ch = p.ch; s.ey = cb.olhos[0][0][1]; s.ez = cb.olhos[0][0][2]
        s.c = np.array([0.0, s.ey + 0.030, -0.012]); s.topo = cb.topo
        V, F = cb.P, cb.F[cb.antiga]; s.na, s.ne = 72, 40
        s.r = np.zeros((s.ne + 1, s.na))
        a, e1, e2 = V[F[:, 0]], V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]
        for i in range(s.ne + 1):
            el = R(-60 + 150.0 * i / s.ne)
            for j in range(s.na):
                az = 2 * np.pi * j / s.na; d = s.dir(az, el)
                h = np.cross(d, e2); det = (h * e1).sum(1); q = s.c - a; ok = np.abs(det) > 1e-12; f = np.where(ok, 1 / np.where(ok, det, 1), 0)
                u = (h * q).sum(1) * f; g = np.cross(q, e1); v = (g @ d) * f; t = (g * e2).sum(1) * f
                m = ok & (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 0.03)
                s.r[i, j] = t[m].max() if m.any() else np.nan
        # orelhas saltam para fora: troca pelo valor alisado dos vizinhos
        for i in range(s.ne + 1):
            r = s.r[i]; r[np.isnan(r)] = np.nanmedian(r) if np.isfinite(r).any() else 0.1
            az = np.degrees(2 * np.pi * np.arange(s.na) / s.na); az = np.abs((az + 180) % 360 - 180); el = -60 + 150.0 * i / s.ne
            m = (az > 68) & (az < 122) & (el < 12)
            if m.any():
                ok = ~m; x = np.arange(s.na)
                r[m] = np.interp(x[m], np.r_[x[ok] - s.na, x[ok], x[ok] + s.na], np.r_[r[ok], r[ok], r[ok]])
        for _ in range(2):
            s.r = (np.roll(s.r, 1, 1) + 2 * s.r + np.roll(s.r, -1, 1)) / 4
            s.r[1:-1] = (s.r[:-2] + 2 * s.r[1:-1] + s.r[2:]) / 4

    def dir(s, az, el):
        return np.array([np.sin(az) * np.cos(el), np.sin(el), np.cos(az) * np.cos(el)])

    def raio(s, d):
        az = np.arctan2(d[0], d[2]) / (2 * np.pi) * s.na; el = (np.degrees(np.arcsin(np.clip(d[1], -1, 1))) + 60) / 150 * s.ne
        el = np.clip(el, 0, s.ne - 1e-6); i, j = int(el), int(np.floor(az)); f, g = el - i, az - j
        q = lambda a, b: s.r[a, b % s.na]
        return (q(i, j) * (1 - g) + q(i, j + 1) * g) * (1 - f) + (q(i + 1, j) * (1 - g) + q(i + 1, j + 1) * g) * f

    def p_(s, az, el, h=0.0):
        """ponto na altura h acima do couro (graus)"""
        d = s.dir(R(az), R(el)); return s.c + d * (s.raio(d) + h)

    def fora(s, P, h):
        """empurra pontos para pelo menos h acima do couro (so acima da nuca)"""
        P = np.array(P, float)
        for i in range(len(P)):
            v = P[i] - s.c; l = np.linalg.norm(v); d = v / l
            if d[1] > np.sin(R(-58)):
                r = s.raio(d) + (h[i] if np.ndim(h) else h)
                if l < r:
                    P[i] = s.c + d * r
        return P

    def n_(s, P):
        return norm(np.asarray(P) - s.c)

    def reta(s, a, b, n, hs):
        """de a = (az, el) ate b em linha reta no couro aberto como um disco (centro = alto da cabeca). hs: alturas igualmente espacadas"""
        f = lambda q: (90 - q[1]) * np.array([np.sin(R(q[0])), np.cos(R(q[0]))]); A, B = f(a), f(b); t = np.linspace(0, 1, n)
        q = A[None] + (B - A)[None] * t[:, None]; el = 90 - np.hypot(q[:, 0], q[:, 1]); az = np.degrees(np.arctan2(q[:, 0], q[:, 1])); h = np.interp(t, np.linspace(0, 1, len(hs)), hs)
        return np.array([s.p_(x, e, k) for x, e, k in zip(az, el, h)])

    def corpo(s, teto=-0.075):
        """pontos e normais do corpo (sem a cabeca), para o cabelo comprido nao entrar no ombro nem na roupa. teto: so o que fica abaixo"""
        s._kds = getattr(s, "_kds", {})
        if teto not in s._kds:
            from scipy.spatial import cKDTree
            pos, tris, cols, wb, ww, tags = s.p.cb.arr; t = tris[tags == "body"]; t = t[pos[t][:, :, 1].mean(1) > s.ey - 0.75]
            fn = np.cross(pos[t[:, 1]] - pos[t[:, 0]], pos[t[:, 2]] - pos[t[:, 0]]); N = np.zeros_like(pos)
            for j in range(3):
                np.add.at(N, t[:, j], fn)
            u = np.unique(t); u = u[pos[u][:, 1] < s.ey + teto]; s._kds[teto] = (cKDTree(pos[u]), pos[u], norm(N[u]))
        return s._kds[teto]

    def fora_corpo(s, P, base=0.026, vezes=3, teto=-0.075):
        P = np.array(P, float); kd, V, N = s.corpo(teto)
        for _ in range(vezes):
            d, i = kd.query(P, k=4); w = 1 / (d + 1e-3); w /= w.sum(1, keepdims=True); q = (V[i] * w[..., None]).sum(1); n = norm((N[i] * w[..., None]).sum(1)); folga = base + GOLA * ss(s.ey - 0.115, s.ey - 0.155, P[:, 1]) * ss(s.ey - 0.300, s.ey - 0.225, P[:, 1]) * ss(0.045, 0.0, P[:, 2])
            f = ((P - q) * n).sum(1); m = (f < folga) & (d[:, 0] < 0.09) & (P[:, 1] < s.ey + teto + 0.005); P[m] += n[m] * (folga[m] - f[m])[:, None]
        return P

    def caminho(s, pts, n):
        """caminho sobre o couro passando por direcoes (az, el, altura), com n pontos"""
        D = [s.dir(R(a), R(e)) for a, e, _ in pts]; H = [h for _, _, h in pts]; seg = []
        ang = [np.arccos(np.clip(D[i] @ D[i + 1], -1, 1)) for i in range(len(D) - 1)]; ac = np.r_[0, np.cumsum(ang)]
        for t in np.linspace(0, ac[-1], n):
            i = min(np.searchsorted(ac, t, "right") - 1, len(ang) - 1); f = (t - ac[i]) / max(ang[i], 1e-9)
            w = ang[i]; d = (np.sin((1 - f) * w) * D[i] + np.sin(f * w) * D[i + 1]) / max(np.sin(w), 1e-9)
            d = norm(d); seg.append(s.c + d * (s.raio(d) + H[i] + (H[i + 1] - H[i]) * f))
        return np.array(seg)


def alisa(P, n, vezes=2):
    """reamostra a linha em n pontos iguais, suavizando"""
    P = np.asarray(P, float)
    for _ in range(vezes):
        P[1:-1] = (P[:-2] + 2 * P[1:-1] + P[2:]) / 4
    l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; t = np.linspace(0, l[-1], n)
    return np.stack([np.interp(t, l, P[:, k]) for k in range(3)], 1)


class Cadeia:
    """fio de nos que balanca (src/pelo.h): Q = nos na pose de ligacao (n+1, 3). forca: 1 = pendulo solto, mais = mais duro; amort: 0 a 1;
    vento: quanto o ar empurra; peito: quanto cada ponta acompanha o peito em vez da cabeca (no comeco, no fim); osso: 0 cabeca, 1 mandibula"""

    def __init__(s, Q, forca=1.6, amort=0.34, vento=1.0, peito=(0.0, 0.0), osso=0, ini=0):
        s.Q = np.asarray(Q, float); s.n = len(s.Q) - 1; s.forca, s.amort, s.vento, s.osso, s.ini = forca, amort, vento, osso, ini
        s.peito = np.interp(np.linspace(0, 1, s.n + 1), np.linspace(0, 1, len(peito)), peito); s.peito[0] = 0

    def lugar(s, P):
        """posicao de cada ponto ao longo da cadeia, em trechos (negativo = antes da raiz)"""
        P = np.asarray(P, float); best = np.full(len(P), 1e9); u = np.zeros(len(P))
        for k in range(s.n):
            a, d = s.Q[k], s.Q[k + 1] - s.Q[k]; l2 = d @ d; t = ((P - a) @ d) / l2; lo = -9.0 if k == 0 else 0.0; q = np.clip(t, lo, 1.0)
            e = np.linalg.norm(P - (a + np.clip(t, 0, 1)[:, None] * d), axis=1); m = e < best - 1e-9; best[m] = e[m]; u[m] = k + q[m]
        return u


class Monta:
    """junta pecas numa malha so. De perto os ossos sao os do cabelo (0 cabeca, 1 mandibula, 2 peito, 3 pescoco, 4.. trechos das cadeias);
    de longe, os do corpo, sem balanco"""

    def __init__(s, cr, seed=1, longe=False, q=None):
        s.longe = longe; s.q = q; s.cr = cr; s.L = []; s.rng = np.random.default_rng(seed); s.ch = cr.ch; s.cad = []; s.uso = None

    # ------- cadeias
    def cadeia(s, pts, n=None, **k):
        """nova cadeia pelos pontos pts (reamostrados em n trechos); devolve o numero dela"""
        Q = np.asarray(pts, float) if n is None else alisa(pts, n + 1, 0); ini = 4 + sum(c.n for c in s.cad)
        s.cad.append(Cadeia(Q, ini=ini, **k)); return len(s.cad) - 1

    def perto(s, az, anel):
        """cadeia do anel [(az, numero)] mais perto da direcao az"""
        return min(anel, key=lambda q: abs((q[0] - az + 180) % 360 - 180))[1]

    # ------- pesos: cabeca; o que cai abaixo do queixo passa para o peito (longe) ou para as cadeias (perto)
    def pesos(s, P, desce=True, cad=None):
        ch = s.ch; O = (ch.jidx["Head"], ch.jidx[bh.JAW_BONE], ch.jidx["spine_03"]) if s.longe else (0, 1, 2); n = len(P)
        if s.q is not None:                                                     # barba: o que nasce abaixo da boca segue a mandibula
            q = s.q; w = ss(q.sy + 0.0015, q.sy - 0.0025, P[:, 1]) * ss(q.pz + 0.015, q.pz + 0.06, P[:, 2] + 0.35 * np.maximum(0, q.sy - 0.05 - P[:, 1]))
            B, W = np.tile([O[0], O[1]], (n, 1)), np.stack([1 - w, w], 1)
        else:
            y0, y1 = s.cr.ey - 0.13, s.cr.ey - 0.24; w = np.clip((P[:, 1] - y1) / (y0 - y1), 0, 1) if desce and s.longe else np.ones(n)
            B, W = np.tile([O[0], O[2]], (n, 1)), np.stack([w, 1 - w], 1)
        if cad is None or s.longe:
            return B, W
        cad = np.broadcast_to(cad, (n,)); B, W = B.copy(), W.copy()
        for k in np.unique(cad[cad >= 0]):
            c = s.cad[k]; m = np.where(cad == k)[0]; u = c.lugar(P[m]); r = 1 if s.q is not None else 0; f = np.clip((u + 0.12) / 0.62, 0, 1); f = f * f * (3 - 2 * f)
            b0 = np.full(len(m), r); b1 = np.full(len(m), c.ini); w0 = 1 - f; h = u - 0.5; j = np.floor(h).astype(int); d = h >= 0; j = np.clip(j, 0, c.n - 1)
            b0 = np.where(d, c.ini + j, b0); b1 = np.where(d, c.ini + np.minimum(j + 1, c.n - 1), b1); w0 = np.where(d, 1 - (h - j), w0); fora = u < -0.12
            B[m[~fora]] = np.stack([b0, b1], 1)[~fora]; W[m[~fora]] = np.stack([np.clip(w0, 0, 1), 1 - np.clip(w0, 0, 1)], 1)[~fora]
        return B, W

    def poe(s, P, N, T, UV, cor=150.0, flg=F_FIO, desce=True, cad=None):
        P = np.asarray(P, float); N = norm(np.asarray(N, float)); B, W = s.pesos(P, desce, s.uso if cad is None else cad)
        cor = np.asarray(cor, float); C = np.repeat(cor[:, None], 3, 1) if cor.ndim == 1 and len(cor) == len(P) and len(P) != 3 else np.full((len(P), 3), 1.0) * cor
        s.L.append(bc.Malha(P, N, B, W, C, UV, np.zeros(len(P), int), np.asarray(T), np.full(len(T), flg)))

    def macia(s, P, no, k=0.5, fora=None):
        """mistura a normal da mecha com a da cabeca inteira: luz continua, sem faces"""
        c = s.q.c if s.q is not None else s.cr.c; q = (P - c) * [1.0, 1.0 if s.q is None else 0.6, 1.0]; q[:, 1] = np.maximum(q[:, 1], -0.35 * np.linalg.norm(q[:, [0, 2]], axis=1)); return norm(norm(no) * (1 - k) + norm(q) * k)

    def mecha(s, C, larg, ref, bojo=0.30, cor=150.0, seg=None, ponta=0.10, raiz=0.75, torce=0.0, v0=0.0, v1=1.0, reg=None, cad=None, luz=0.5, afina=1.0, curva=0.10):
        """fita ao longo do caminho C (n,3), com a imagem de uma mecha inteira (as pontas sao o recorte dela). larg: largura do cabelo; ref:
        normal de referencia (n,3) ou funcao; bojo: altura do meio; v0, v1: que pedaco da mecha"""
        C = np.asarray(C, float); n = len(C) if seg is None else seg + 1
        if seg is not None:
            C = alisa(C, n, 0)
        if s.longe:                                                             # de longe: fita lisa, metade dos pedacos
            k = max(3, (n + 1) // 2); C = alisa(C, k, 0); n = k
            if not callable(ref) and np.ndim(ref) == 2:
                ref = np.asarray(ref)[np.round(np.linspace(0, len(ref) - 1, k)).astype(int)]
        l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))]; t = l / l[-1]
        tg = norm(np.gradient(C, axis=0)); rf = ref(C) if callable(ref) else np.broadcast_to(ref, C.shape)
        lado = norm(np.cross(rf, tg)); no = norm(np.cross(tg, lado))
        if torce:
            a = torce * t; lado, no = lado * np.cos(a)[:, None] + no * np.sin(a)[:, None], no * np.cos(a)[:, None] - lado * np.sin(a)[:, None]
        rg = reg or (fi.MECHAS[s.rng.integers(0, 2)] if larg > 0.028 else fi.MECHAS[2 + s.rng.integers(0, 2)]); vira = s.rng.random() < 0.5
        if s.longe:
            w = larg * 0.5 * (raiz + (1 - raiz) * ss(0, 0.25, t)) * (1 - (1 - ponta) * ss(0.45 / max(afina, 1e-3), 1.0, t))
            P = np.stack([C - lado * w[:, None] + no * (w * bojo)[:, None], C + lado * w[:, None] + no * (w * bojo)[:, None]], 1).reshape(-1, 3); T = []
            for i in range(n - 1):
                a, b, c, d = i * 2, i * 2 + 1, i * 2 + 2, i * 2 + 3; T += [[a, c, d], [a, d, b]]
            s.poe(P, s.macia(P, np.repeat(no, 2, 0), luz), T, bc.ponto(rg, np.tile([0.3, 0.7], n), np.repeat(np.clip(v0 + (v1 - v0) * t, 0.08, 0.8), 2)), cor); return
        w = larg * 0.5 * 1.42 * (0.55 + 0.45 * raiz + 0.45 * (1 - raiz) * ss(0, 0.25, t)) * (1 - 0.42 * (1 - ponta) * ss(0.45, 1.0, t))
        cai = no * np.minimum(w * w / (2 * curva), w * 0.45 if curva < 0.1 else 0.006)[:, None]                      # as beiras acompanham a curva da cabeca e encostam na camada de baixo
        P = np.stack([C - lado * w[:, None] - cai, C + no * (w * bojo * 1.6)[:, None], C + lado * w[:, None] - cai], 1).reshape(-1, 3)
        nn = np.stack([norm(no - lado * 0.55), no, norm(no + lado * 0.55)], 1).reshape(-1, 3)
        U = np.tile([1.0, 0.5, 0.0] if vira else [0.0, 0.5, 1.0], n); V = np.repeat(v0 + (v1 - v0) * t, 3)
        T = []
        for i in range(n - 1):
            for k in range(2):
                a, b, c, d = i * 3 + k, i * 3 + k + 1, (i + 1) * 3 + k, (i + 1) * 3 + k + 1
                T += [[a, c, d], [a, d, b]]
        s.poe(P, s.macia(P, nn, luz), T, bc.ponto(rg, U, V), cor, cad=cad)

    def fiapo(s, C, larg=0.012, ref=None, cor=150.0, cad=None, v1=1.0, u=1.0):
        """fios avulsos: fita de um pedaco de largura (so de perto)"""
        if s.longe:
            return
        C = np.asarray(C, float); n = len(C); tg = norm(np.gradient(C, axis=0)); rf = s.cr.n_(C) if ref is None else ref(C) if callable(ref) else np.broadcast_to(ref, C.shape)
        lado = norm(np.cross(rf, tg)); l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))]; P = np.stack([C - lado * larg / 2, C + lado * larg / 2], 1).reshape(-1, 3); T = []
        for i in range(n - 1):
            a, b, c, d = i * 2, i * 2 + 1, i * 2 + 2, i * 2 + 3; T += [[a, c, d], [a, d, b]]
        u0 = s.rng.uniform(0.06, 0.94 - 0.88 * u) if u < 1 else 0.0; u = [u0, u0 + 0.88 * u] if u < 1 else [0.0, 1.0]; u = u if s.rng.random() < 0.5 else u[::-1]; s.poe(P, s.macia(P, np.repeat(norm(np.cross(tg, lado)), 2, 0), 0.8), T, bc.ponto(fi.AVULSO, np.tile(u, n), np.repeat(v1 * l / l[-1], 2)), cor, cad=cad)

    def lencol(s, G, no, cor=150.0, reg=None, voltas=None, v0=0.0, v1=1.0, cad=None, luz=0.35, us=None):
        """superficie entre guias vizinhas: G (m guias, n pontos, 3). u anda pelas guias (vai e volta espelhado, sem emenda), v da raiz a ponta.
        cad: uma cadeia por guia; us: u de cada guia, quando a imagem tem lado certo"""
        G = np.asarray(G, float); m, n = G.shape[:2]; cad = None if cad is None or s.longe else np.asarray(cad, int)
        if s.longe:
            i0 = np.unique(np.round(np.linspace(0, m - 1, max(4, m // 2 + 1))).astype(int)); G = G[i0][:, np.unique(np.round(np.linspace(0, n - 1, max(3, n // 2 + 1))).astype(int))]; m, n = G.shape[:2]
            us = None if us is None else np.asarray(us)[i0]
        larg = np.linalg.norm(np.diff(G, axis=0), axis=2).max(1); x, y, w, h = reg or fi.LENCOL
        if us is None:
            k = min(m - 1, max(1, int(round(larg.sum() * DENS / w)))) if voltas is None else voltas; t = np.r_[0, np.cumsum(larg)] / larg.sum() * k
            dobra = [0]                                                         # cada dobra da imagem cai em cima de uma guia (no meio de um pedaco, ele ficaria borrado)
            for j in range(1, k):
                dobra.append(min(max(int(np.argmin(np.abs(t - j))), dobra[-1] + 1), m - 1 - (k - j)))
            u = np.interp(t, t[dobra + [m - 1]], np.arange(k + 1)); u = 1 - np.abs((u % 2) - 1); u = 0.02 + 0.96 * u
        else:
            u = np.asarray(us, float)
        l = np.concatenate([np.zeros((m, 1)), np.cumsum(np.linalg.norm(np.diff(G, axis=1), axis=2), 1)], 1); l = l / np.maximum(l[:, -1:], 1e-9)
        U = np.repeat(u, n); V = (v0 + (v1 - v0) * l).ravel(); T = []
        for i in range(m - 1):
            for j in range(n - 1):
                a, b, c, d = i * n + j, i * n + j + 1, (i + 1) * n + j, (i + 1) * n + j + 1
                T += [[a, b, d], [a, d, c]] if (i + j) % 2 else [[a, b, c], [b, d, c]]
        P = G.reshape(-1, 3); T = np.array(T)
        N = np.zeros_like(P); f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); f = np.where((f * (no(P[T].mean(1)))).sum(1, keepdims=True) < 0, -f, f)
        for j in range(3):
            np.add.at(N, T[:, j], f)
        s.poe(P, s.macia(P, N, luz), T, bc.ponto(reg or fi.LENCOL, U, V), cor, cad=None if cad is None else np.repeat(cad, n))

    def tubo(s, C, r, lados=6, cor=150.0, flg=F_FIO, reg=None, voltas=1, desce=True, chato=1.0, ref=None, v0=0.15, v1=0.70, cad=None):
        """tubo ao longo de C com raio r (numero ou lista)"""
        C = np.asarray(C, float); n = len(C); lados = min(lados, 4) if s.longe else lados; r = np.broadcast_to(np.asarray(r, float), (n,)); tg = norm(np.gradient(C, axis=0))
        rf = np.array([0, 0, 1.0]) if ref is None else ref(C) if callable(ref) else ref; a = norm(np.cross(np.broadcast_to(rf, C.shape), tg)); b = norm(np.cross(tg, a)); P, N, U, V = [], [], [], []
        l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))]; rg = reg or fi.LENCOL
        for i in range(n):
            for k in range(lados + 1):
                f = 2 * np.pi * k / lados; d = a[i] * np.cos(f) + b[i] * np.sin(f) * chato
                P.append(C[i] + d * r[i]); N.append(d); U.append(1 - abs((2.0 * voltas * k / lados) % 2 - 1)); V.append(v0 + (v1 - v0) * l[i] / l[-1])
        T = []
        for i in range(n - 1):
            for k in range(lados):
                p, q, u, v = i * (lados + 1) + k, i * (lados + 1) + k + 1, (i + 1) * (lados + 1) + k, (i + 1) * (lados + 1) + k + 1
                T += [[p, q, v], [p, v, u]]
        s.poe(P, N, T, bc.ponto(rg, np.array(U), np.array(V)), cor, flg, desce=desce, cad=cad)

    def tranca(s, C, r, ponta=0.055, cor=150.0, amarra=(92, 60, 38), ref=(0, 0, 1.0), afina=0.72, metal=False, fina=False, cad=None, passo=1.0, chato=0.62, raiz=1.0):
        """tranca de tres pernas: frente e costas curvas com a imagem do trancado (o contorno em gomos e o recorte dela), amarra e ponta solta"""
        C = np.asarray(C, float); L = np.linalg.norm(np.diff(C, axis=0), axis=1).sum(); Q = alisa(C, 80, 1); tt = np.linspace(0, 1, 80); f = lambda t: np.stack([np.interp(t, tt, Q[:, k]) for k in range(3)], -1)
        g = norm(np.gradient(Q, axis=0)); ft = lambda t: norm(np.stack([np.interp(t, tt, g[:, k]) for k in range(3)], -1)); fim = 1 - ponta / L; gr = lambda t: r * (1 - (1 - afina) * t / fim) * (raiz + (1 - raiz) * ss(0, 0.030 / L, t)) * (1 - 0.14 * ss(fim - 0.022 / L, fim, t))
        x, y, w, h = fi.TRANCA; volta = 2 * r * (1 + afina) / 2 * h / w * passo; nv = max(1, int(round(L * fim / volta))); por = 1 if s.longe else 2                                # voltas da imagem
        if s.longe:                                                             # um tubo de 4 lados com gomos claros e escuros
            k = max(3, nv * 2) + 1; t = np.linspace(0, fim, k); i0 = len(s.L); s.tubo(f(t), gr(t) * 0.95, 4, cor); q = s.L[i0]; q.C = q.C * np.repeat(np.where(np.arange(k) % 2, 0.80, 1.06), 5)[:, None]
        else:
            rows = []                                                           # (t, v): a imagem termina e recomeca, entao a linha da emenda sai duas vezes
            for i in range(nv):
                rows += [((i + j / por) / nv * fim, j / por) for j in range(por + 1)]
            t = np.array([q[0] for q in rows]); v = np.array([q[1] for q in rows]); c = f(t); d = ft(t); rf = ref(c) if callable(ref) else np.broadcast_to(np.asarray(ref, float), c.shape); rf = norm(rf)
            X = norm(np.cross(rf, d)); Z = norm(np.cross(d, X)); rr = gr(t); A = np.linspace(-1, 1, 4 if fina else 5) * np.pi / 2; T0 = []
            for lado in (1, -1):
                P, N, U, V = [], [], [], []; K = len(A)
                for i in range(len(t)):
                    for a in A:
                        o = X[i] * np.sin(a) * lado; z = Z[i] * np.cos(a) * chato * lado; P.append(c[i] + (o * 1.08 + z) * rr[i]); N.append(o + z * 1.3); U.append(0.5 + 0.5 * np.sin(a)); V.append(v[i])
                T = [q for i in range(len(t) - 1) if i % (por + 1) != por for k in range(K - 1) for q in ([i * K + k, i * K + k + 1, (i + 1) * K + k + 1], [i * K + k, (i + 1) * K + k + 1, (i + 1) * K + k])]
                s.poe(P, N, T, bc.ponto(fi.TRANCA, np.array(U), np.array(V)), cor, cad=cad)
        if ponta > 0:
            a, d = f(fim), ft(fim); x = norm(np.cross([0, 0, 1.0], d)); z = norm(np.cross(d, x))
            for k in range(2 if fina else 3):
                q = 2 * np.pi * k / (2 if fina else 3) + 0.4; o = x * np.cos(q) + z * np.sin(q)
                s.mecha([a - d * r * 0.4 + o * r * 0.10, a + d * ponta * 0.35 + o * r * 0.36, a + d * ponta * 0.72 + o * r * 0.34, a + d * ponta * (1.10 + 0.25 * (k == 0)) + o * r * 0.06], r * 1.25, o, 0.3, cor, ponta=0.2, v0=0.12, cad=cad)
            s.amarra(a, d, r * afina * 0.98, amarra, metal, alt=r * afina * 0.95, cad=cad, ref=norm(ref(a[None])[0] if callable(ref) else np.asarray(ref, float)), chato=min(1.0, chato + 0.16))

    def amarra(s, p, d, r, cor=(92, 60, 38), metal=False, alt=None, cad=None, ref=None, chato=1.0):
        """tira de couro (ou anel de metal) em volta de uma mecha, no ponto p, na direcao d. chato: espessura em relacao a largura"""
        d = norm(np.asarray(d, float)); h = alt or r * 1.15; c = np.array([138, 112, 68.0]) if metal else np.asarray(cor, float)
        s.tubo([p - d * h / 2, p - d * h * 0.28, p + d * h * 0.28, p + d * h / 2] if not s.longe else [p - d * h / 2, p + d * h / 2], [r * 1.02, r * 1.16, r * 1.14, r * 0.98] if not s.longe else r * 1.1, 8, c, F_COR, fi.METAL if metal else fi.COURO, v0=0.0, v1=1.0, cad=cad, ref=ref, chato=chato)

    def coque(s, c, r, eixo, cor=150.0, voltas=2, chato=0.86, cad=None):
        """bola de cabelo enrolado: esfera achatada com os fios em volta do eixo"""
        e = norm(np.asarray(eixo, float)); x = norm(np.cross(e, [0.3, 1, 0.2])); y = np.cross(e, x); (m, n) = (6, 4) if s.longe else (12, 7); P, N, U, V = [], [], [], []
        for j in range(n):
            f = np.pi * (0.05 + 0.90 * j / (n - 1))
            for k in range(m + 1):
                a = 2 * np.pi * k / m; o = (x * np.cos(a) + y * np.sin(a)) * np.sin(f) + e * np.cos(f) * chato; b = 1 + 0.055 * np.sin(a * 2 + j * 1.7) + 0.05 * np.sin(a + j * 2.6)
                P.append(c + o * r * b); N.append(o); U.append(0.04 + 0.92 * j / (n - 1)); V.append(0.16 + 0.52 * (1 - abs((voltas * k / m) % 2 - 1)))
        T = []
        for j in range(n - 1):
            for k in range(m):
                p, q, u, v = j * (m + 1) + k, j * (m + 1) + k + 1, (j + 1) * (m + 1) + k, (j + 1) * (m + 1) + k + 1
                T += [[p, u, v], [p, v, q]]
        s.poe(P, N, T, bc.ponto(fi.LENCOL, np.array(U), np.array(V)), cor, cad=cad)

    def malha(s, cobre="couro", q=None):
        """junta tudo; onde a pele furaria o cabelo (couro) ou a barba, levanta a malha ate passar por cima dela"""
        m = bc.Malha.junta(s.L); m.cad = [] if s.longe else s.cad
        if not cobre:
            return m
        h = s.cr.p.m1 if s.longe else s.cr.p.m0; H = h.P[h.T]; r = (h.L[h.T] >> 4 if cobre == "couro" else h.L[h.T] & 15).min(1); H = H[r > 5]
        folga, maxi, passo = (0.0030, 0.026, 0.007) if s.longe else (0.0022, 0.012, 0.004); k = 4 if not s.longe else 6
        b = np.array([(i / k, j / k, (k - i - j) / k) for i in range(k + 1) for j in range(k + 1 - i)]); S = np.einsum("sk,tkc->tsc", b, H).reshape(-1, 3)
        c = s.cr.c if q is None else q.c; D = S - c; rs = np.linalg.norm(D, axis=1); D = D / rs[:, None]; k = D[:, 1] > (-0.75 if q is None else -0.97); D, rs = D[k], rs[k]; perto = 0.04 if q is None else 0.015
        P0 = m.P.copy()
        for _ in range(10):
            A = m.P[m.T]; a, e1, e2 = A[:, 0], A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]; o = c - a; g = np.cross(o, e1); t = np.full(len(D), -1.0); fx = np.zeros(len(D), int); bu = np.zeros((len(D), 2))
            for i in range(len(A)):
                hh = np.cross(D, e2[i]); det = hh @ e1[i]; ok = np.abs(det) > 1e-12; f = np.where(ok, 1 / np.where(ok, det, 1), 0); u = (hh @ o[i]) * f; v = (D @ g[i]) * f; tt = (e2[i] @ g[i]) * f
                w = ok & (u >= -1e-4) & (v >= -1e-4) & (u + v <= 1.0001) & (tt > t) & (tt > perto); t[w] = tt[w]; fx[w] = i; bu[w] = np.stack([u, v], 1)[w]
            falta = rs + folga - t; w = (t > 0) & (falta > 1e-4) & (falta < maxi)
            if not w.any():
                break
            up = np.zeros(len(m.P)); bb = np.stack([1 - bu.sum(1), bu[:, 0], bu[:, 1]], 1)
            for j in range(3):
                np.maximum.at(up, m.T[fx[w], j], np.minimum(falta[w] * np.minimum(1.0, bb[w, j] * 2.0), passo))
            m.P = m.P + norm(m.P - c) * up[:, None]
            if s.longe:
                d = m.P - P0; l = np.linalg.norm(d, axis=1, keepdims=True); m.P = P0 + d * np.minimum(1, 0.012 / np.maximum(l, 1e-9))
        return m


# ---------------------------------------------------------------- pecas de penteado
def linha(cr, az):
    """altura (graus) da linha do cabelo na direcao az (a mesma do couro pintado em cabeca_pele.couro_zona)"""
    a = np.abs((np.asarray(az, float) + 180) % 360 - 180)
    y = np.interp(R(a), [0, 0.35, 0.72, 0.95, 1.20, 1.42, 1.62, 1.85, 2.2, np.pi],
                  [0.062, 0.061, 0.052, 0.034, 0.020, 0.012, 0.034, 0.010, -0.040, -0.050] if cr.fem else [0.062, 0.062, 0.056, 0.036, 0.018, 0.010, 0.034, 0.012, -0.040, -0.052])
    return np.degrees(np.arcsin(np.clip((y - 0.030) / 0.108, -0.95, 0.95)))


def tom(m, base=150.0, k=0.10):
    """cor de cada mecha: um pouco diferente das vizinhas"""
    return base * (1 - k + 2 * k * m.rng.random())


def puxado(m, k, el_k, h0=0.0026, h1=0.009, guias=23, n=8, sulco=0.0013, metade=0, cor=138.0, mechas=True):
    """cabelo todo penteado para o ponto (k, el_k): da linha do cabelo ate a amarra, sem deixar o alto descoberto. metade: +1 ou -1 = so
    um lado da cabeca, a partir do risco no meio. Devolve o ponto da amarra"""
    cr = m.cr; ini = []
    if metade:
        nr = guias // 2
        ini += [(x * metade, float(linha(cr, x)) - 1.5) for x in np.linspace(3, 177, guias - nr)]
        for e in np.linspace(180 - float(linha(cr, 180)) - 4, float(linha(cr, 0)) + 4, nr):         # o risco, de tras para a frente
            ini.append((0.8 * metade, e) if e <= 90 else (180 - 0.8 * metade, 180 - e))
        ini.append(ini[0])
    else:
        ini = [(x, float(linha(cr, x)) - 1.5) for x in np.linspace(-180, 180, guias)]
    G = [cr.reta(q, (k, el_k), n, (h0, h1 * 0.92 + (sulco if i % 2 else -sulco), h1 + (sulco if i % 2 else -sulco), h1, h1 * 0.95)) for i, q in enumerate(ini)]
    m.lencol(G, cr.n_, cor, v1=0.74); ini = ini[:-1]
    if mechas and not m.longe:                                                  # mechas por cima, para o penteado nao ficar liso como um capacete
        for i in range(1, len(ini), 3 if metade else 2):
            a = ini[i]; q = cr.reta(a, (k, el_k), n + 1, (h0 + 0.0008, h1 * 0.9 + 0.0030, h1 + 0.0036, h1 + 0.0030, h1 + 0.0010)); m.mecha(alisa(q, 7, 0), 0.028 if not metade else 0.032, cr.n_, 0.07, tom(m, 152, 0.12), ponta=0.6, raiz=0.7, v1=0.62)
    return cr.p_(k, el_k, h1)


def rabo(m, p, pts, larg, n=5, seg=6, cor=150.0, onda=0.0, abre=0.6, ponta=0.10, cad=None):
    """rabo solto a partir de p: feixe de mechas em volta da linha central pts"""
    C = alisa(np.vstack([[p], pts]), seg + 1); tg = norm(np.gradient(C, axis=0)); t = np.linspace(0, 1, seg + 1)
    a = norm(np.cross(np.broadcast_to([0, 0, 1.0], C.shape), tg)); b = norm(np.cross(tg, a))
    for k in range(n):
        f = 2 * np.pi * k / n + 0.3; o = a * np.cos(f) + b * np.sin(f)
        ab = larg * (0.20 + abre * np.sin(np.pi * np.clip(t * 0.9 + 0.06, 0, 1)) * (0.46 + 0.08 * (k % 2))) * (1 - 0.5 * ss(0.55, 1, t))
        Q = C + o * ab[:, None] + a * (onda * np.sin(t * 9 + k * 1.7) * t)[:, None]
        L = 1 - 0.16 * m.rng.random() * (k % 2); q = max(3, int(round(len(Q) * L))); Q = alisa(Q[:q], seg + 1, 0) if q < len(Q) else Q
        m.mecha(Q, larg * (0.74 if not m.longe else 1.1), o, 0.10, tom(m, cor, 0.12), ponta=ponta, raiz=0.62, cad=cad, luz=0.5, curva=0.034)
    for k in range(3):                                                          # fios soltos em volta
        f = 2.1 * k + 0.9; o = a * np.cos(f) + b * np.sin(f); q = C[1:] + o[1:] * (larg * (0.42 + 0.20 * np.sin(np.pi * t[1:]) + 0.10 * t[1:]))[:, None]; m.fiapo(q, 0.016, lambda P, o=o: o[1:], cor * 1.05, cad=cad, v1=1.0)


def nasce(cr, az, risco=0.0, a0=55.0, a1=112.0, fim=106.0):
    """de onde sai a mecha que cai na direcao az: os lados saem do risco (da testa para o alto) e a parte de tras, do redemoinho"""
    e0 = float(linha(cr, 0)) + 4; A = abs(az - risco * (1 if abs(az) < 120 else 0)); sg = np.sign(az - risco) or 1; ang = e0 + (fim - e0) * np.clip((A - a0) / (a1 - a0), 0, 1)
    if A >= a1:
        q = np.array([0.0, 90 - fim]) + 2.5 * np.array([np.sin(R(az)), np.cos(R(az))]); return np.degrees(np.arctan2(q[0], q[1])), 90 - np.hypot(*q)
    return (risco * (1 - (ang / 90) ** 2) + 1.0 * sg, ang) if ang <= 90 else (180 - 1.0 * sg, 180 - ang)


def queda(cr, az, comp, h=0.012, ini=None, fora=0.0, costas=None, onda=0.0, fase=0.0, n=9, curva=0.0, risco=0.0, folga=0.026, h0=0.0030):
    """linha de uma mecha solta: nasce no risco ou no redemoinho (ini), segue o couro na direcao az ate a parte mais larga e cai. comp: y
    final em relacao aos olhos (negativo = abaixo)"""
    P = cr.reta(ini or nasce(cr, az, risco), (az, 6), 7, (h0, h * 0.72, h * 1.02, h)); costas = -0.150 if costas is None else costas
    p = P[-1]; d = np.array([np.sin(R(az)), 0, np.cos(R(az))]); y1 = cr.ey + comp; Q = [p]; L = p[1] - y1; k = 10
    for i in range(1, k + 1):
        t = i / k; y = p[1] - L * t
        q = np.array([p[0], y, p[2]]) + d * (fora * np.sin(np.pi * min(t * 1.1, 1)) - curva * t * t)
        ab = cr.ey - y; ombro = ss(0.0, 0.200, ab)
        ombro *= ss(88, 138, abs(az))                                           # dos lados cai reto, perto do pescoco; atras passa por tras dos ombros
        q[2] = q[2] * (1 - ombro) + min(q[2], costas) * ombro; q[0] *= 1 - 0.14 * ombro
        q = q + np.array([np.cos(R(az)), 0, -np.sin(R(az))]) * onda * np.sin(t * 8.5 + fase) * ss(0.05, 0.5, t)
        Q.append(q)
    P = alisa(np.vstack([P[:-1], Q]), 40, 0); P = cr.fora_corpo(P, folga)
    for _ in range(24):                                                         # sem quinas onde o ombro empurra
        P[1:-1] = (P[:-2] + 2 * P[1:-1] + P[2:]) / 4
    return alisa(P, n, 0)


def anel(m, azs, comp, n=3, h=0.013, y0=-0.004, kq={}, **k):
    """cadeias do cabelo solto em volta da cabeca: nascem na altura das orelhas e vao ate a ponta. comp: numero ou funcao de az"""
    out = []
    if m.longe:
        return out
    for a in azs:
        P = queda(m.cr, a, comp(a) if callable(comp) else comp, h, n=30, folga=0.028, **kq); i = max(1, int(np.argmax(P[:, 1] < m.cr.ey + y0))); f = (m.cr.ey + y0 - P[i - 1, 1]) / (P[i, 1] - P[i - 1, 1])
        out.append((a, m.cadeia(np.vstack([[P[i - 1] + (P[i] - P[i - 1]) * f], P[i:]]), n, **k)))
    return out


def topete(m, az0, el0, az1, el1, h, larg, n=4, alto=0.012, cor=150.0, ponta=0.12, h1=0.55, v0=0.06):
    """mecha curta sobre o couro, de uma direcao a outra, levantada no meio"""
    P = m.cr.caminho([(az0, el0, h), ((az0 + az1) / 2 if abs(az0 - az1) < 180 else az1, (el0 + el1) / 2, h + alto), (az1, el1, h * h1)], n + 1)
    m.mecha(P, larg, m.cr.n_, 0.22, tom(m, cor, 0.12), ponta=ponta, raiz=0.6, v0=v0)


def fios_soltos(m, lista, h=0.014, cor=156.0, larg=0.006):
    """poucos fios que escapam do penteado: (az0, el0, az1, el1, quanto levanta a ponta)"""
    for a0, e0, a1, e1, k in lista:
        a1 += 360 * round((a0 - a1) / 360)                                      # pelo caminho mais curto, sem passar pela frente do rosto
        m.fiapo(m.cr.caminho([(a0, e0, h * 0.5), ((a0 + a1) / 2, (e0 + e1) / 2, h * 0.8 + k * 0.3), (a1, e1, h * 0.7 + k * 0.8)], 5), larg, None, cor, u=0.36)


# ---------------------------------------------------------------- estilos
def curto(m):
    """curto com volume no alto e franja repicada"""
    cr = m.cr; G = []; N = 25
    for i in range(N):
        az = -180 + 360.0 * i / (N - 1); lado = abs(az); el = float(linha(cr, az)); z = i % 2
        fim = el + (7 if lado < 55 else 0) - (2.0 if lado > 120 else 4.0) * (1 + 1.2 * z)
        al = 0.015 if lado < 60 else 0.0095 if lado < 120 else 0.008
        G.append(cr.caminho([(180, 82, 0.013), (az, 54, 0.015 + 0.003 * z), (az, max(el + 16, 14 if lado < 120 else -12), al + 0.0020 * z), (az, fim, 0.0025)], 6))
    m.lencol(G, cr.n_, 126, v0=0.12)
    for k, (a, b, e) in enumerate(((-30, -46, 7), (-20, -28, 12), (-6, -12, 7), (10, 4, 12), (24, 20, 6), (38, 38, 11), (52, 58, 3), (-44, -60, 3))):      # franja
        topete(m, a, 62, b, e, 0.0135, 0.046, 4, 0.0065)
    for k, a in enumerate((66, 86, 106, 126, 146, 166, 180, -166, -146, -126, -106, -86, -66)):      # lados e nuca: mechas que descem do redemoinho
        q = (a, 66 - 5 * (k % 2)) if abs(a) < 100 else (a, 78 - 8 * (k % 2)); m.mecha(cr.reta(q, (a + 4, float(linha(cr, a)) - 2 - 4 * (k % 2)), 6, (0.010, 0.0165, 0.0150, 0.0120, 0.0045)), 0.050, cr.n_, 0.08, tom(m), ponta=0.25, raiz=0.7, v0=0.04)
    for a, b, e in ((-150, -58, 52), (150, 52, 50), (-120, -20, 50), (120, 16, 48), (180, -90, 60), (180, 92, 60)):          # o alto, penteado para a frente
        m.mecha(cr.caminho([(a, 78, 0.012), (b, 78, 0.021), (b, e + 12, 0.024), (b, e - 6, 0.017)], 6), 0.050, cr.n_, 0.16, tom(m), ponta=0.2, raiz=0.6, v0=0.04)
    fios_soltos(m, ((10, 80, 24, 40, 0.012), (-30, 76, -52, 36, 0.010), (150, 70, 168, 30, 0.012), (-120, 74, -140, 34, 0.012)))


def repartido(m):
    """curto, repartido de lado: o alto cai para o outro lado com volume, a nuca e as costeletas rentes"""
    cr = m.cr; G = []; N = 27; rz = 30.0; e0 = float(linha(cr, rz)) + 2
    risco = lambda t: (rz + 30 * t * t, e0 + (84 - e0) * t)                          # da testa ate o alto, do lado esquerdo
    for i in range(N):
        az = rz + 0.1 + 359.8 * i / (N - 1); az = az if az <= 180 else az - 360; d = (az - rz) % 360; z = i % 2; el = float(linha(cr, az)); lado = abs(az)
        t = np.clip(1 - abs(d - 180) / 180, 0, 1); t = ss(0.0, 0.55, t); q = risco(t); cima = d > 180 or d > 130                      # do lado de la do risco: mais volume
        alto = 0.0175 if d > 230 else 0.0150 if cima else 0.0095; fim = el + (5 if lado < 50 else 0) - 3 - 3.0 * z
        G.append(cr.reta(q, (az, fim), 7, (0.0035, alto, alto + 0.002 * z, 0.0125 if lado < 70 else 0.0090, 0.0030)))
    m.lencol(G, cr.n_, 126, v0=0.02)
    for k, (t, b, e, w, a) in enumerate(((0.02, -26, 14, 0.054, 0.013), (0.10, -48, 12, 0.056, 0.013), (0.24, -66, 14, 0.056, 0.012), (0.40, -88, 22, 0.056, 0.010), (0.58, -112, 24, 0.056, 0.009), (0.80, -140, 22, 0.056, 0.008), (0.05, -10, 19, 0.044, 0.016))):
        q = risco(t); P = cr.reta(q, (b, e), 6, (0.005, 0.0185 + a * 0.3, 0.0215 + a * 0.2, 0.0160, 0.0065)); m.mecha(P, w, cr.n_, 0.11, tom(m), ponta=0.2, raiz=0.7, v0=0.04)
    for k, a in enumerate((52, 78, 104, 130, 156, 180, -156, -128)):                # lado do risco e nuca
        q = risco(min(1.0, 0.25 + 0.11 * k)); P = cr.reta(q, (a, float(linha(cr, a)) + (2 if abs(a) < 110 else 0) - 3 * (k % 2)), 5, (0.004, 0.0125, 0.0125, 0.0105, 0.0040)); m.mecha(P, 0.050, cr.n_, 0.08, tom(m), ponta=0.25, raiz=0.7, v0=0.04)
    fios_soltos(m, ((-10, 60, -34, 24, 0.010), (150, 66, 166, 24, 0.010), (-100, 64, -118, 26, 0.010)))


def para_tras(m):
    """medio, todo penteado para tras, caindo solto na nuca"""
    cr = m.cr; ey = cr.ey; q0 = cr.p_(180, -22, 0.013); c = None if m.longe else m.cadeia([q0, q0 + [0, -0.045, -0.006], q0 + [0, -0.092, -0.002]], 2, forca=2.2, amort=0.45, peito=(0, 0.4))
    def fio(a, h, desce=0.0, n=9, dentro=0.0):
        sg = np.sign(a) or 1; A = abs(a); f = (180 * sg - sg * 46 * (A / 125) ** 1.2, -20 - 6 * (A / 125)); P = cr.reta((a, float(linha(cr, a)) - 1 + dentro), f, 8, (0.0026, h * 0.70, h * 1.05, h * 1.05, h, h * 0.92))
        if desce:                                                               # a ponta solta desce pelo pescoco
            p = P[-1]; P = np.vstack([P, cr.fora_corpo([p + [-0.004 * sg * (A > 5), -desce * 0.5, -0.002], p + [-0.010 * sg * (A > 5), -desce, 0.004]], 0.022)])
        return alisa(P, n, 1)
    m.lencol([fio(a, 0.0100 + 0.0012 * (i % 2), 0.030) for i, a in enumerate(np.linspace(-122, 122, 23))], cr.n_, 126, v1=0.96, cad=None if m.longe else [c] * 23)
    for k, a in enumerate((0, 26, -26, 54, -54, 82, -82, 108, -108)):             # duas camadas de mechas por cima
        m.mecha(fio(a, 0.0145, 0.066 - 0.010 * (k % 2), 9, 1.0), 0.058, cr.n_, 0.06, tom(m), ponta=0.18, raiz=0.68, cad=c)
    for k, a in enumerate((13, -13, 40, -40, 68, -68, 95, -95)):
        m.mecha(fio(a, 0.0195, 0.082 - 0.014 * (k % 2), 9, 3.0), 0.050, cr.n_, 0.10, tom(m), ponta=0.14, raiz=0.62, cad=c)
    fios_soltos(m, ((120, 40, 150, 14, 0.008), (-120, 40, -150, 16, 0.008)))


def rabo_cavalo(m, alto=26.0, comp=0.27, larg=0.052, franja=False, nos=4):
    cr = m.cr; ey = cr.ey
    p = puxado(m, 180, alto); d = norm(p - cr.c); q = p + d * 0.014
    m.amarra(p + d * 0.010, d + [0, 0.05, 0], 0.0165, metal=False, alt=0.018)
    y = p[1]; z = p[2]; C = cr.fora_corpo([q + [0, -0.010, -0.030], [0.004, y - comp * 0.30, z - 0.050], [0.006, y - comp * 0.62, min(z - 0.040, -0.150)], [0.003, y - comp * 0.82, -0.150], [0.0, y - comp, -0.150]], 0.045)
    c = None if m.longe else m.cadeia(np.vstack([[p + d * 0.012], C]), nos, forca=1.25, amort=0.30, peito=(0, 0.15, 0.45, 0.75))
    rabo(m, p + d * 0.004, np.vstack([[q + d * 0.012], C]), larg, 6, 8, onda=0.004, cad=c)
    if franja:                                                                      # duas mechas soltas na frente
        for sg in (1, -1):
            e0 = float(linha(cr, 30)); P = cr.caminho([(26 * sg, e0 + 4, 0.003), (46 * sg, 16, 0.0078), (64 * sg, 1, 0.0085)], 5); e = P[-1]
            Q = np.vstack([[e], e + [0.004 * sg, -0.045, 0.010], e + [-0.004 * sg, -0.095, 0.012], e + [-0.010 * sg, -0.135, 0.006]]); k = None if m.longe else m.cadeia(Q, 2, forca=1.8, amort=0.40)
            m.mecha(alisa(np.vstack([P, Q[1:]]), 8, 1), 0.026, cr.n_, 0.22, 156, ponta=0.10, raiz=0.8, cad=k)
    fios_soltos(m, ((150, float(linha(cr, 150)) + 4, 168, 10, 0.006), (-150, float(linha(cr, 150)) + 4, -170, 8, 0.006), (100, 40, 150, 34, 0.005), (-100, 42, -150, 36, 0.005)))


def faixa_alto(m, s0=24.0, h=0.010, fim=(180, 30), n=9, guias=13, sulco=0.0014, frente=0.0, cor=134.0):
    """so o alto da cabeca com cabelo (lados raspados), penteado para tras. Na testa os cantos sao redondos e a beira deita sobre o raspado"""
    cr = m.cr; G = []
    def fio(s, alt, k=1.0, dh=0.0, dentro=0.0):
        sg = np.sign(s) or 1; e0 = float(linha(cr, s0 * s)) + dentro; canto = 17.0 * abs(s) ** 4; lat = 1 - 0.45 * ss(0.6, 1.0, abs(s))
        return cr.caminho([(s0 * s * 1.25, e0 - 1 + canto, 0.0010 + dh), (s0 * s * 1.4 * k, e0 + 14 + canto * 0.8, (alt + frente) * 0.72 * lat + dh), (s0 * s * 1.6 * k, e0 + 30 + canto * 0.3, (alt + frente) * lat + dh), (90 * sg, 90 - 34 * abs(s) * k, alt * lat + dh), (180 - 34 * s * k, 52, alt * lat + dh), (fim[0] - 9 * s, fim[1], alt * lat + dh)], n)
    for i in range(guias):
        s = -1 + 2.0 * i / (guias - 1); G.append(fio(s, h + sulco * (i % 2)) if abs(s) < 0.99 else fio(s, 0.0012, 1.10))
    m.lencol(G, cr.n_, cor, v1=0.74)
    if not m.longe:
        for s in (-0.9, -0.5, 0.0, 0.5, 0.9, -0.7, -0.25, 0.25, 0.7):
            c = abs(s) in (0.7, 0.25); m.mecha(fio(s, h, 1.0, 0.0016 + 0.0016 * c, 3.0 + 3.0 * c), 0.028, cr.n_, 0.10, tom(m, 152, 0.12), ponta=0.5, raiz=0.7, v1=0.66)
    return cr.p_(fim[0], fim[1], h)


def coque_viking(m):
    """lados raspados e o alto preso num coque"""
    cr = m.cr; p = faixa_alto(m, 27, 0.009, (180, 44)); d = norm(p - cr.c)
    m.coque(p + d * 0.030 + [0, 0.004, 0], 0.033, d + [0, 0.3, 0], 144); m.amarra(p + d * 0.006, d, 0.0165, alt=0.012)
    q = p + d * 0.026                                                               # fios que escapam do coque
    for sg, L in ((1, 0.040), (-1, 0.054)):
        Q = [q + [0.014 * sg, 0.010, -0.014], q + [0.021 * sg, -0.012, -0.022], q + [0.017 * sg, -0.012 - L * 0.6, -0.020], q + [0.008 * sg, -0.014 - L, -0.012]]; k = None if m.longe else m.cadeia(Q, 2, forca=1.6, amort=0.36)
        m.mecha(Q, 0.018, [0.5 * sg, 0.1, -1], 0.22, 156, ponta=0.08, cad=k, v0=0.10)
    fios_soltos(m, ((170, 48, 150, 66, 0.018), (-168, 50, -140, 62, 0.020)))


def meio(a, lado=0.0):
    """angulo no plano do meio (0 frente, 90 alto, 180 tras) -> (az, el), deslocado para o lado (graus)"""
    a = min(a, 215.0); k = lado * (1 - abs(a - 90) / 130)
    return (k, a) if a <= 90 else (180 - k, 180 - a)


def moicano(m):
    """lados raspados, crina alta do alto da testa ate a nuca"""
    cr = m.cr; n = 15; A0, A1 = float(linha(cr, 0)), 188.0; E, D = [], []; alt = lambda t: 0.056 * (0.42 + 0.58 * np.sin(np.pi * min(t * 1.02 + 0.10, 1)) ** 0.7)
    lar = lambda t: 21.0 * (0.55 + 0.45 * np.sin(np.pi * min(max(t * 1.15, 0.08), 1)))
    for i in range(n):
        t = i / (n - 1); a = A0 + (A1 - A0) * t; larg = lar(t); alto = alt(t) * (0.86 if i % 2 else 0.78)
        e, d = cr.p_(*meio(a, larg), 0.0005), cr.p_(*meio(a, -larg), 0.0005); a2 = min(a + 13 + 8 * t, 214.0)
        me, md = cr.p_(*meio(a + 5, larg * 0.95), alto * 0.50), cr.p_(*meio(a + 5, -larg * 0.95), alto * 0.50); c = cr.p_(*meio(a2, 0), alto)
        E.append([e, me, c + [0.001, 0, 0]]); D.append([d, md, c - [0.001, 0, 0]])
    no = lambda s: (lambda q: norm((q - cr.c) * [1.0, 0.6, 0.6] + np.array([s * 0.09, 0, 0])))
    m.lencol(E, no(1), 128); m.lencol(D, no(-1), 128)
    if not m.longe:                                                                 # mechas em pe, dos dois lados e no meio
        for i in range(13):
            t = (i + 0.3) / 13; a = A0 + (A1 - A0) * t; l0 = lar(t); h = alt(t) * (0.98 + 0.20 * m.rng.random())
            for sg in (1, -1):
                q = m.rng.uniform(0.35, 0.8); P = [cr.p_(*meio(a, l0 * q * sg), 0.002), cr.p_(*meio(a + 5 + 3 * t, l0 * q * 1.0 * sg), h * 0.42), cr.p_(*meio(min(a + 13 + 7 * t, 212), l0 * 0.55 * q * sg), h * 0.80), cr.p_(*meio(min(a + 22 + 9 * t, 214), l0 * 0.10 * sg), h * 1.10)]
                m.mecha(P, 0.040, lambda q_, sg=sg: norm(np.array([[sg, 0.15, 0]]) + 0 * q_), 0.16, tom(m, 150, 0.12), ponta=0.15, raiz=0.8, luz=0.35, v0=0.04)
    p = cr.p_(180, -8, 0.010); Q = [p + [0, 0, -0.004], p + [0, -0.050, -0.018], p + [0, -0.100, -0.026], p + [0, -0.150, -0.028]]; k = None if m.longe else m.cadeia(m.cr.fora_corpo(Q, 0.034), 3, forca=1.6, amort=0.36, peito=(0, 0.25, 0.6))
    for j, sg in enumerate((0, 1, -1, 0.5, -0.5)):
        L = 0.150 - 0.022 * abs(sg) - 0.012 * (j % 2); m.mecha(m.cr.fora_corpo(alisa([p + [0.010 * sg, 0.040, 0.004], p + [0.013 * sg, 0, -0.008], p + [0.016 * sg, -0.050, -0.018], p + [0.012 * sg, -L * 0.7, -0.024], p + [0.006 * sg, -L, -0.026]], 8), 0.030), 0.036, [0, 0.1, -1], 0.20, tom(m), ponta=0.10, cad=k)


def tranca_viking(m, comp=0.30):
    """lados raspados e uma tranca grossa que comeca na testa e desce pelas costas"""
    cr = m.cr; faixa_alto(m, 23, 0.0075, (180, 6), n=8, guias=9)
    alto = np.array([cr.p_(*meio(a), h) for a, h in ((34, 0.006), (50, 0.011), (70, 0.013), (90, 0.014), (110, 0.014), (130, 0.014), (150, 0.014), (170, 0.015), (188, 0.017))])
    p = alto[-1]; q = cr.fora_corpo([p + [0, -0.030, -0.006], [0.0, p[1] - 0.075, -0.126], [0.0, p[1] - comp * 0.52, -0.146], [0.0, p[1] - comp * 0.78, -0.150], [0.0, p[1] - comp, -0.150]], 0.040); C = np.vstack([alto, q])
    k = None if m.longe else m.cadeia(np.vstack([[p + [0, 0.006, 0]], q]), 5, forca=1.4, amort=0.34, peito=(0, 0.35, 0.80, 1.0), vento=0.6)
    m.tranca(C, 0.0255, ponta=0.060, ref=lambda a: norm(np.where(a[:, 1:2] > cr.ey - 0.05, norm(a - cr.c), [[0, 0.05, -1.0]])), afina=0.60, metal=True, cad=k, chato=0.70)
    e0 = float(linha(cr, 0))                                                       # mecha da testa que cobre o comeco da tranca
    for s, w in ((0.0, 0.046), (8.0, 0.030), (-8.0, 0.030)):
        m.mecha(np.array([cr.p_(*meio(a, s * (1 - i * 0.22)), h) for i, (a, h) in enumerate(((e0 - 1, 0.0030), (e0 + 11, 0.0140), (e0 + 24, 0.0225), (e0 + 38, 0.0250), (e0 + 52, 0.0235)))]), w, cr.n_, 0.16, tom(m), ponta=0.35, raiz=0.95, v1=0.7)
    fios_soltos(m, ((168, 20, 150, 40, 0.008), (-166, 30, -146, 52, 0.008)))


def solto(m, comp=-0.235, frente=True, onda=0.009, n_cima=9, h=0.013, larg=0.060, risco=0.0, nos=3, ate=-0.24, forca=1.5, costas=None, sob=False):
    """comprido e solto: um lencol por baixo e mechas onduladas por cima. risco: onde o cabelo se reparte (graus). sob: so o que aparece
    debaixo de um gorro, rente a cabeca ate sair dele"""
    cr = m.cr; e0 = float(linha(cr, 0)); no = lambda q: norm(q - [0, cr.ey - 0.05, 0])
    fim = lambda a: comp if abs(a) > 128 else max(comp, -0.142 - 0.07 * ss(84, 128, abs(a)))
    frente_ = {}                                                                    # moldura do rosto: caminho de cada mecha da frente e uma cadeia por lado
    for sg in (1, -1):
        for a, e, y in ((50, e0 + 2, comp + 0.03), (66, e0 + 16, comp + 0.015)):
            cruza = -3.4 if sg * risco < 0 else 0.4 if a < 60 else -0.8            # uma mecha passa por cima do risco: na linha do cabelo as duas abriam um V de testa
            P = cr.reta((risco + cruza * sg, e - (2.0 if a < 60 else 0.0)) if not sob else (a * sg, 26), (a * sg, 6), 6, (0.003 + 0.0012 * (cruza < -1), h, h * 1.25, h * 1.1)); p = P[-1]; L = p[1] - (cr.ey + max(y, ate)); f = 1 if a < 60 else 0.4
            frente_[sg, a] = P, cr.fora_corpo([p, p + [0.005 * sg, -L * 0.30, 0.006 * f], p + [0.006 * sg, -L * 0.62, 0.016 * f], p + [0.000, -L, 0.034 * f]], 0.030)
    an = anel(m, (-102, -146, 180, 146, 102), lambda a: fim(a) + 0.012, nos, h, kq=dict(costas=costas), forca=forca, amort=0.36, peito=(0, 0.35, 0.85)); ft = {}
    if not m.longe:
        for sg in (1, -1):
            ft[sg] = m.cadeia((frente_[sg, 50][1] + frente_[sg, 66][1]) / 2, max(2, nos - 1), forca=forca * 1.2, amort=0.40, peito=(0, 0.3, 0.75)); an.append((62 * sg, ft[sg]))
    cad = lambda a: None if m.longe else m.perto(a, an)
    ini = (lambda a: (a, 34.0)) if sob else (lambda a: None); guia = lambda a, i, k: queda(cr, a if a <= 180 else a - 360, fim(a if a <= 180 else a - 360) + 0.010 * (i % 2 and 107 < a < 253), h * k, ini((a + 180) % 360 - 180), onda=onda * 0.5, fase=a / 16.0, n=10, risco=risco, costas=costas)
    for azs in (np.linspace(58, 107, 5), np.linspace(107, 253, 10), np.linspace(253, 302, 5)):       # dos lados e atras separados: cada um cai para o seu lado do ombro
        m.lencol([guia(a, i, 0.66 if len(azs) > 5 else 0.80) for i, a in enumerate(azs)], no, 118.0, cad=None if m.longe else [cad(a if a <= 180 else a - 360) for a in azs])
    for k in sorted(range(n_cima), key=lambda k: k % 2):                            # por cima, em duas camadas que se cobrem como telhas
        a = 76 + 208.0 * (k + 0.5) / n_cima; a2 = a if a <= 180 else a - 360; c = k % 2
        P = queda(cr, a2, fim(a2) - 0.030 * m.rng.random(), h * (1.22 + 0.42 * c), ini(a2), onda=onda, fase=k * 1.9, n=11, fora=0.008 + 0.010 * c, risco=risco, folga=0.033 + 0.010 * c, costas=(costas or -0.150) - 0.006 - 0.010 * c, h0=0.0032 + 0.0006 * c)
        m.mecha(P, larg * (1.08 - 0.16 * c + 0.16 * m.rng.random()), lambda q: norm((q - [0, cr.ey - 0.05, 0]) * [1, 0.4, 1]), 0.05 + 0.05 * c, tom(m, 150, 0.12), ponta=0.16, raiz=0.60, cad=cad(a2))
    if not m.longe:
        for k in range(8):                                                         # fios soltos por cima de tudo
            a = 84 + 192.0 * (k + 0.5) / 8; a2 = a if a <= 180 else a - 360; P = queda(cr, a2, fim(a2) - 0.012, h * 1.80, ini(a2), onda=onda * 1.3, fase=k * 2.7, n=10, fora=0.024, risco=risco, folga=0.047, costas=(costas or -0.150) - 0.021, h0=0.0050)
            m.fiapo(P[3:], 0.022, lambda q: norm((q - [0, cr.ey - 0.05, 0]) * [1, 0.4, 1]), 160, cad=cad(a2))
    if frente:
        for (sg, a), (P, Q) in frente_.items():
            m.mecha(alisa(np.vstack([P, Q[1:]]), 10, 1), 0.040 if a < 60 else 0.048, cr.n_, 0.18, tom(m, 152, 0.10), ponta=0.14, raiz=0.62, cad=ft.get(sg))
            if a < 60:
                m.fiapo(alisa(np.vstack([P[2:] + [0.004 * sg, 0.002, 0.004], Q[1:] + [0.008 * sg, 0.004, 0.006]]), 8, 1), 0.016, None, 160, cad=ft.get(sg))


def longo_trancas(m):
    """comprido, com duas trancas finas na frente"""
    cr = m.cr; solto(m, comp=-0.205, onda=0.005, n_cima=8, forca=1.6)
    for sg in (1, -1):
        P = cr.reta((1.5 * sg, float(linha(cr, 0)) + 8), (60 * sg, 4), 5, (0.006, 0.020, 0.024, 0.022)); e = P[-1]
        C = np.vstack([[e + [0.001 * sg, 0.006, 0.0]], cr.fora_corpo([e + [0.003 * sg, -0.050, 0.010], e + [0.002 * sg, -0.100, 0.024], [0.078 * sg, cr.ey - 0.190, 0.100], [0.072 * sg, cr.ey - 0.250, 0.130]], 0.034)])
        k = None if m.longe else m.cadeia(C, 4, forca=1.2, amort=0.32, peito=(0, 0.3, 0.8), vento=0.6)
        m.mecha(np.vstack([P, [C[1]]]), 0.024, cr.n_, 0.24, 156, ponta=0.9, raiz=0.7, v1=0.55, cad=k)
        m.tranca(C, 0.0120, ponta=0.030, ref=lambda a: norm(a * [5, 0, 0] + [0, 0.1, 1.0]), afina=0.85, metal=True, fina=True, cad=k, chato=0.75, raiz=0.4)


def tranca_lado(m):
    """uma tranca grossa por cima do ombro esquerdo"""
    cr = m.cr; ey = cr.ey
    p = puxado(m, 122, -24, h0=0.0025, h1=0.011, n=9)
    C = np.vstack([[p], cr.fora_corpo([p + [0.008, -0.032, 0.012], [0.094, ey - 0.110, 0.016], [0.098, ey - 0.165, 0.070], [0.086, ey - 0.225, 0.120], [0.076, ey - 0.300, 0.140], [0.070, ey - 0.360, 0.140]], 0.044)])
    k = None if m.longe else m.cadeia(C, 5, forca=1.5, amort=0.34, peito=(0, 0.5, 0.95), vento=0.5)
    m.tranca(C, 0.0235, ponta=0.055, ref=lambda a: norm(np.where(a[:, 1:2] < ey - 0.13, a * [7, 0, 0] + [0, 0.15, 1.0], [[1.0, 0.1, 0.25]])), afina=0.66, cad=k, chato=0.70, raiz=0.55); m.amarra(p + [0.003, -0.012, 0.004], [0.3, -0.85, 0.35], 0.0175, alt=0.013)
    e0 = float(linha(cr, 30)); P = cr.caminho([(-22, e0 + 4, 0.003), (-46, 17, 0.0085), (-66, 0, 0.0090)], 5); e = P[-1]; Q = np.vstack([[e], e + [-0.004, -0.050, 0.010], e + [0.004, -0.115, 0.010]]); k = None if m.longe else m.cadeia(Q, 2, forca=1.8, amort=0.40)
    m.mecha(alisa(np.vstack([P, Q[1:]]), 8, 1), 0.026, cr.n_, 0.22, 156, ponta=0.08, raiz=0.5, cad=k)
    fios_soltos(m, ((150, float(linha(cr, 150)) + 3, 134, -14, 0.008), (-150, float(linha(cr, 150)) + 4, 178, -20, 0.008)))


def duas_trancas(m):
    """repartido no meio, uma tranca de cada lado caindo na frente"""
    cr = m.cr; ey = cr.ey
    for sg in (1, -1):
        p = puxado(m, 114 * sg, -16, h0=0.0025, h1=0.010, guias=17, n=7, metade=sg)
        C = np.vstack([[p], cr.fora_corpo([p + [0.008 * sg, -0.032, 0.012], [0.092 * sg, ey - 0.105, 0.030], [0.094 * sg, ey - 0.165, 0.085], [0.084 * sg, ey - 0.225, 0.120], [0.076 * sg, ey - 0.300, 0.138], [0.072 * sg, ey - 0.345, 0.140]], 0.038)])
        k = None if m.longe else m.cadeia(C, 5, forca=1.5, amort=0.34, peito=(0, 0.5, 0.95), vento=0.5)
        m.tranca(C, 0.0190, ponta=0.045, ref=lambda a, sg=sg: norm(np.where(a[:, 1:2] < ey - 0.13, a * [7, 0, 0] + [0, 0.15, 1.0], [[sg, 0.1, 0.3]])), afina=0.72, cad=k, chato=0.72, raiz=0.55); m.amarra(p + [0.003 * sg, -0.012, 0.004], [0.3 * sg, -0.85, 0.35], 0.0150, alt=0.012)
    fios_soltos(m, ((34, float(linha(cr, 34)) + 4, 66, 8, 0.006), (-34, float(linha(cr, 34)) + 4, -66, 8, 0.006), (150, -20, 132, -14, 0.008), (-150, -20, -132, -14, 0.008)))


def coques(m):
    """repartido no meio, um coque de cada lado, no alto"""
    cr = m.cr
    for sg in (1, -1):
        p = puxado(m, 122 * sg, 40, h0=0.0025, h1=0.009, guias=17, n=5, metade=sg); d = norm(p - cr.c)
        m.coque(p + d * 0.026, 0.034, d, 146); m.amarra(p + d * 0.004, d, 0.0185, alt=0.010)
        Q = [p + d * 0.018 + [0.012 * sg, -0.012, 0.0], p + d * 0.022 + [0.014 * sg, -0.044, 0.002], p + d * 0.014 + [0.008 * sg, -0.082, 0.004]]; k = None if m.longe else m.cadeia(Q, 2, forca=1.7, amort=0.36); m.mecha(alisa(Q, 5), 0.016, d, 0.2, 156, ponta=0.1, cad=k, v0=0.1)
        e0 = float(linha(cr, 30)); P = cr.caminho([(26 * sg, e0 + 4, 0.003), (46 * sg, 15, 0.0078), (66 * sg, 1, 0.0085)], 5); e = P[-1]
        Q = np.vstack([[e], e + [0.004 * sg, -0.042, 0.010], e + [-0.004 * sg, -0.088, 0.012], e + [-0.010 * sg, -0.122, 0.006]]); k = None if m.longe else m.cadeia(Q, 2, forca=1.8, amort=0.40)
        m.mecha(alisa(np.vstack([P, Q[1:]]), 8, 1), 0.026, cr.n_, 0.22, 156, ponta=0.10, raiz=0.8, cad=k)
    fios_soltos(m, ((160, -20, 140, 6, 0.008), (-160, -20, -140, 6, 0.008)))


def chanel(m):
    """na altura do queixo, com franja reta"""
    cr = m.cr; G = []; azs = np.r_[np.linspace(50, 180, 10), np.linspace(194, 310, 9)]; f = lambda a: a if a <= 180 else a - 360; comp = lambda a: -0.096 + 0.022 * ss(70, 180, abs(a))
    an = anel(m, (-62, -112, 180, 112, 62), comp, 2, 0.016, 0.02, forca=2.2, amort=0.42); cad = lambda a: None if m.longe else m.perto(a, an)
    for i, a in enumerate(azs):
        G.append(queda(cr, f(a), comp(f(a)) - 0.004 * (i % 2), 0.0140 + 0.0018 * (i % 2), (f(a), 85.0), n=9, fora=0.016, curva=0.020, costas=-0.08))
    m.lencol(G, lambda q: norm(q - [0, cr.ey - 0.02, 0]), 120, cad=None if m.longe else [cad(f(a)) for a in azs])
    for k in range(10):
        a = f(62 + 236.0 * (k + 0.5) / 10); P = queda(cr, a, comp(a) - 0.010 * m.rng.random(), 0.0200, (a, 84.0), n=9, fora=0.018, curva=0.022, folga=0.030, costas=-0.08); m.mecha(P, 0.062, lambda q: norm(q - [0, cr.ey - 0.02, 0]), 0.15, tom(m, 152, 0.10), ponta=0.5, raiz=0.62, cad=cad(a))
    F = []
    for i in range(11):                                                             # franja
        a = -48 + 96.0 * i / 10; F.append(cr.caminho([(0, 80, 0.012), (a * 0.9, 48, 0.0155), (a, 20, 0.0140), (a, 6 + 2.0 * (i % 2), 0.0095)], 6))
    m.lencol(F, cr.n_, 142)
    for a in (-34, -14, 8, 28):
        topete(m, a * 0.6, 66, a, 8, 0.0175, 0.042, 5, 0.004, ponta=0.5, h1=0.70)
    for sg in (1, -1):
        P = queda(cr, 56 * sg, -0.112, 0.019, (56 * sg, 82.0), n=8, fora=0.012, curva=0.010); m.mecha(P, 0.044, cr.n_, 0.17, tom(m), ponta=0.35, raiz=0.7, cad=cad(56 * sg))


def coroa(m):
    """tranca em volta da cabeca e um coque baixo"""
    cr = m.cr; p = puxado(m, 180, -14, h1=0.0095, n=9); d = norm(p - cr.c)
    m.coque(p + d * 0.022, 0.034, d + [0, 0.2, 0], 144)
    C = [cr.p_(a, 30 + 5 * np.cos(R(a)) - 26 * ss(110, 180, abs(a)), 0.0125) for a in np.linspace(-172, 172, 26)]
    m.tranca(C, 0.0175, ponta=0.0, ref=lambda a: norm(a - cr.c), afina=1.0, chato=0.8, fina=True)
    for sg in (1, -1):
        e0 = float(linha(cr, 60)); P = cr.caminho([(58 * sg, e0 + 3, 0.004), (70 * sg, 4, 0.010)], 3); e = P[-1]; Q = np.vstack([[e], e + [0.004 * sg, -0.040, 0.006], e + [-0.002 * sg, -0.084, 0.008]]); k = None if m.longe else m.cadeia(Q, 2, forca=1.8, amort=0.4)
        m.mecha(alisa(np.vstack([P, Q[1:]]), 7, 1), 0.017, cr.n_, 0.2, 156, ponta=0.1, raiz=0.5, cad=k)
    fios_soltos(m, ((156, -22, 172, -6, 0.010), (-152, -20, -170, -4, 0.010)))


def guerreira(m):
    """lados raspados, trancas rentes no alto e o resto solto nas costas"""
    cr = m.cr; ey = cr.ey; faixa_alto(m, 26, 0.008, (180, 18), n=8, guias=9)
    for s in (0, 1, -1):
        P = np.array([cr.p_(*meio(a, 21 * s), 0.0095) for a in np.linspace(34, 160, 9)])
        m.tranca(P, 0.0135 if s == 0 else 0.0112, ponta=0.0, ref=lambda a: norm(a - cr.c), afina=0.95, fina=True, chato=0.8)
        m.mecha(np.array([cr.p_(*meio(a, 21 * s), h) for a, h in ((float(linha(cr, 0)) + 1, 0.0025), (33, 0.0105), (42, 0.0170), (52, 0.0170), (60, 0.0145))]), 0.030, cr.n_, 0.18, tom(m), ponta=0.30, raiz=0.95, v1=0.7)
    p = cr.p_(180, 16, 0.010); d = norm(p - cr.c); q = p + d * 0.012 + [0, -0.006, 0]
    C = cr.fora_corpo([q + [0, -0.024, -0.026], [0.0, ey - 0.110, -0.150], [0.0, ey - 0.220, -0.150], [0.0, ey - 0.330, -0.150]], 0.050); k = None if m.longe else m.cadeia(np.vstack([[q], C]), 5, forca=1.25, amort=0.30, peito=(0, 0.35, 0.8, 1.0))
    rabo(m, q, C, 0.060, 6, 8, onda=0.010, abre=0.9, cad=k); m.amarra(q + [0, -0.010, -0.006], [0, -0.75, -0.65], 0.0205, metal=True, alt=0.013)
    fios_soltos(m, ((168, 24, 150, 44, 0.008), (-166, 28, -146, 50, 0.008)))


def pixie(m):
    """curtinho feminino, franja de lado"""
    cr = m.cr; G = []; N = 25
    for i in range(N):
        az = -180 + 360.0 * i / (N - 1); el = float(linha(cr, az)); lado = abs(az); z = i % 2
        fim = el + (6 if lado < 50 else 0) - (9 if 60 < lado < 100 else 3) - 4 * z
        G.append(cr.caminho([(150, 86, 0.013), (az, 50, 0.0145 + 0.002 * z), (az, max(el + 14, 10 if lado < 120 else -14), 0.0110 + 0.0015 * z), (az, fim, 0.0035)], 6))
    m.lencol(G, cr.n_, 126, v0=0.1)
    for k, (a, b, e) in enumerate(((30, -6, 12), (32, -22, 9), (36, -40, 5), (40, -58, -4), (34, 30, 12), (42, 56, 2))):
        topete(m, a, 58, b, e, 0.0140, 0.050, 5, 0.0080)
    for k, a in enumerate((-162, -130, -98, 98, 130, 162, 180)):
        topete(m, a, 66, a * 1.02, 12 - 26 * ss(100, 150, abs(a)) - 6 * (k % 2), 0.0150, 0.054, 4, 0.008)
    for a in (-150, -60, 60, 150):
        topete(m, a - 30, 84, a + 6, 40, 0.016, 0.050, 3, 0.011)
    for sg in (1, -1):
        P = cr.caminho([(74 * sg, 16, 0.010), (76 * sg, -10, 0.008), (73 * sg, -30, 0.004)], 5); m.mecha(P, 0.026, cr.n_, 0.16, tom(m), ponta=0.1)
    fios_soltos(m, ((40, 70, 10, 30, 0.012), (150, 70, 168, 26, 0.012), (-120, 72, -146, 28, 0.012), (174, -10, 168, -36, 0.012)))


# ---------------------------------------------------------------- barbas
class Queixo(Cranio):
    """parte de baixo do rosto em coordenadas esfericas em volta do meio da boca"""

    def __init__(s, p):
        cb = p.cb; s.p = p; s.fem = p.fem; s.ch = p.ch; s.ey = cb.olhos[0][0][1]; s.ez = cb.olhos[0][0][2]; s.sy = p.ch._jaw["sy"]; s.hw = p.ch._jaw["hw"]; s.pz = float(p.ch._jaw["pivot"][2])
        s.c = np.array([0.0, s.sy - 0.004, s.ez - 0.052]); s.na, s.ne = 72, 48; s.r = np.zeros((s.ne + 1, s.na))
        V, F = cb.P, cb.F[cb.antiga]; a, e1, e2 = V[F[:, 0]], V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]
        for i in range(s.ne + 1):
            for j in range(s.na):
                d = s.dir(2 * np.pi * j / s.na, R(-90 + 150.0 * i / s.ne)); h = np.cross(d, e2); det = (h * e1).sum(1); q = s.c - a; ok = np.abs(det) > 1e-12; f = np.where(ok, 1 / np.where(ok, det, 1), 0)
                u = (h * q).sum(1) * f; g = np.cross(q, e1); v = (g @ d) * f; t = (g * e2).sum(1) * f
                m = ok & (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 0.012); s.r[i, j] = t[m].max() if m.any() else np.nan
        k = np.isnan(s.r); s.r[k] = np.nanmedian(s.r)
        s.r = (np.roll(s.r, 1, 1) + 2 * s.r + np.roll(s.r, -1, 1)) / 4

    def raio(s, d):
        az = np.arctan2(d[0], d[2]) / (2 * np.pi) * s.na; el = (np.degrees(np.arcsin(np.clip(d[1], -1, 1))) + 90) / 150 * s.ne
        el = np.clip(el, 0, s.ne - 1e-6); i, j = int(el), int(np.floor(az)); f, g = el - i, az - j; q = lambda a, b: s.r[a, b % s.na]
        return (q(i, j) * (1 - g) + q(i, j + 1) * g) * (1 - f) + (q(i + 1, j) * (1 - g) + q(i + 1, j + 1) * g) * f

    def em_y(s, az, y, h=0.0):
        """ponto do rosto na direcao az e na altura y"""
        lo, hi = -88.0, 58.0
        for _ in range(26):
            m = (lo + hi) / 2
            if s.p_(az, m)[1] > y:
                hi = m
            else:
                lo = m
        return s.p_(az, (lo + hi) / 2, h), (lo + hi) / 2


PEITO = -0.168                                      # barbas compridas: so o pescoco e o peito empurram, o queixo nao


def alto_barba(q, az, cheia=1.0):
    return min(float(cp.alto_barba(q.p.cb, az, cheia)), q.ey - 0.026)


def base_barba(m, q, h=0.008, azs=None, baixo=-74.0, sulco=0.0010, cheia=1.0, pontas=None, cor=140.0, n=6, por_cima=0, solta=False):
    """lencol da barba colado no rosto, da linha das macas ate embaixo do queixo, esfiapado em toda a volta. pontas(az) -> quanto descer alem
    do queixo; por_cima: mechas curtas sobre ele; solta: a ponta balanca"""
    G = []; azs = np.linspace(-86, 86, 19) if azs is None else azs; beira = max(abs(azs[0]), abs(azs[-1])); L = []; c = None
    for i, a in enumerate(azs):
        _, e0 = q.em_y(a, alto_barba(q, a, cheia) + 0.0040); lado = ss(40, 85, abs(a)); fim = baixo * (1 - lado) + (-32.0) * lado; P = []; bd = 1 - ss(beira - 9, beira, abs(a)) * 0.95
        for j in range(n):
            t = j / (n - 1); e = e0 + (fim - e0) * t; hh = (h * np.sin(np.pi * min(0.06 + t * 0.79, 1)) ** 0.8 * (1 - 0.50 * lado) + (sulco if i % 2 else -sulco) * (0 < t)) * bd
            p = q.p_(a, e, max(hh, 0.0012) if t > 0 else 0.0006)
            if pontas is not None:
                p = p + np.array([0, -1.0, 0]) * pontas(a) * t ** 2.2
            P.append(p)
        G.append(P)
    if solta and not m.longe:
        r = np.array(G[len(G) // 2]); c = m.cadeia([r[2], r[-2], r[-1]], osso=1, forca=3.2, amort=0.5, vento=0.4)
    m.lencol(G, q.n_, cor, reg=fi.BARBA, us=0.03 + 0.80 * (1 - np.abs(azs) / beira) ** 0.9, cad=None if c is None else np.where(np.abs(azs) < 42, c, -1))
    if not m.longe:
        for k in range(por_cima):
            a = (-1 + 2 * (k + 0.5) / por_cima) * beira * 0.86 + m.rng.uniform(-3, 3); g = np.stack([np.interp(a, azs, np.array(G)[:, j, d]) for j in range(n) for d in range(3)]).reshape(n, 3); i0 = m.rng.integers(0, 2); g = g[i0:] + q.n_(g[i0:]) * (0.0020 + 0.0016 * m.rng.random())
            g[-1] += [0, -0.006 * m.rng.random(), 0]; m.mecha(g, 0.026, q.n_, 0.16, tom(m, 152, 0.14), ponta=0.4, raiz=0.8, reg=fi.BMECHAS[k % 2], cad=c if abs(a) < 40 else None, luz=0.4)
    return c


def bigode(m, q, h=0.0060, cai=0.014, larg=1.32, alto=0.0165, n=9, sulco=0.0006):
    """cobre o labio de cima, do nariz ate a boca; as pontas passam dos cantos e caem"""
    G = []; us = []
    for i in range(n):
        u = -1 + 2.0 * i / (n - 1); x = u * q.hw * larg; f = abs(u); us.append(0.02 + 0.96 * f)
        y0 = q.sy + alto - 0.0070 * f ** 1.6 - cai * 0.45 * ss(0.62, 1.0, f); y1 = q.sy + 0.0010 - 0.0008 * (i % 2) - cai * ss(0.52, 1.0, f); a = np.degrees(np.arctan2(x, q.ez - 0.004 - q.c[2] + 0.030)); hh = h * (1 - 0.45 * f ** 3)
        P = []
        for t, k in ((0.0, 0.10), (0.38, 0.95), (0.78, 1.0), (1.0, 0.72)):
            p, _ = q.em_y(a, y0 + (y1 - y0) * t, hh * k + (sulco if i % 2 else 0) * k); P.append([x, p[1], p[2]])
        G.append(P)
    m.lencol(G, lambda P: norm((P - q.c) * [1, 0.3, 1]), 146, reg=fi.BIGODE, us=us); q.canto = np.array(G[-1]).mean(0)


def mosca(m, q, h=0.004):
    """tufo embaixo do labio"""
    p, e = q.em_y(0, q.sy - 0.0096, h * 0.2); C = [p, q.p_(0, e - 9, h), q.p_(0, e - 22, h)]; m.mecha(C, 0.015, [0, 0.1, 1], 0.26, 150.0, ponta=0.5, raiz=0.7, reg=fi.BMECHAS[0])


def pontas_bigode(m, q, comp, larg=0.0150, abre=0.003, solta=True):
    """mechas que continuam o bigode, dos cantos da boca para baixo"""
    for sg in (1, -1):
        p = q.canto * [sg, 1, 1] + [0, 0, 0.0035]; r = [sg * 0.45, 0, 1]; C = [p + [-0.0125 * sg, 0.0080, 0.0012], p + [-0.0040 * sg, 0.0020, 0.0018], p + [abre * sg, -comp * 0.42, 0.0015], p + [abre * 1.2 * sg, -comp, 0.0]]
        k = m.cadeia([C[1], C[2], C[3]], osso=1, forca=2.6, amort=0.45, vento=0.5) if solta and not m.longe else None; m.mecha(alisa(C, 6), larg, r, 0.28, 152, ponta=0.10, raiz=0.85, reg=fi.BMECHAS[1], cad=k)


def cheia(m, q):
    base_barba(m, q, 0.0125, pontas=lambda a: 0.018 * max(0, 1 - (a / 58) ** 2), por_cima=9, solta=True); bigode(m, q, 0.0080, 0.016); mosca(m, q, 0.006)


def barba_curta(m, q):
    base_barba(m, q, 0.0046, azs=np.linspace(-86, 86, 17), baixo=-66, sulco=0.0004, n=5); bigode(m, q, 0.0038, 0.012); mosca(m, q, 0.003)


def cavanhaque(m, q):
    base_barba(m, q, 0.0095, azs=np.linspace(-34, 34, 9), baixo=-72, pontas=lambda a: 0.026 * max(0, 1 - (a / 34) ** 2), por_cima=4, solta=True); bigode(m, q, 0.0055, 0.022, 1.30); mosca(m, q)


def so_bigode(m, q):
    bigode(m, q, 0.0085, 0.012, 1.42, 0.0172); pontas_bigode(m, q, 0.046, 0.0165)


def barba_longa(m, q, comp=0.135):
    """cheia e comprida, em mechas, ate o peito"""
    base_barba(m, q, 0.0125, azs=np.linspace(-86, 86, 17), pontas=lambda a: 0.034 * max(0, 1 - (a / 62) ** 2), n=5); cs = {}
    if not m.longe:
        for a in (-26, 0, 26):
            r = q.p_(a, -40, 0.014); cs[a] = m.cadeia(m.cr.fora_corpo([r, [r[0] * 0.84, r[1] - comp * 0.36, r[2] + 0.004], [r[0] * 0.70, r[1] - comp * 0.70, r[2] + 0.001], [r[0] * 0.55, r[1] - comp, r[2] - 0.004]], 0.030, 3, PEITO), osso=1, forca=1.7, amort=0.38, peito=(0, 0, 0.2), vento=0.8)
    for k, a in enumerate((-46, -30, -15, 0, 15, 30, 46, -22, 22, -7, 7)):
        cima = k >= 7; p, e = q.em_y(a, alto_barba(q, a) - (0.014 if not cima else 0.020), 0.002); L = comp * (1 - 0.40 * (abs(a) / 46) ** 1.6) * (0.96 + 0.14 * m.rng.random())
        r = q.p_(a, max(e - 32, -46), 0.0165 + 0.004 * cima); b = np.array([r[0] * 0.86, r[1] - L * 0.45, r[2] + 0.004]); c = np.array([r[0] * 0.55, r[1] - L, r[2] - 0.004])
        C = m.cr.fora_corpo(alisa([p, (p + r) / 2 + q.n_((p + r) / 2) * 0.003, r, b, c], 8, 1), 0.030, 3, PEITO)
        m.mecha(C, 0.032, lambda P: norm((P - q.c) * [1, 0.15, 1]), 0.20, tom(m, 150, 0.13), ponta=0.14, raiz=0.7, cad=None if m.longe else cs[min(cs, key=lambda x: abs(x - a))], luz=0.4)
    bigode(m, q, 0.0088, 0.016, 1.36); pontas_bigode(m, q, 0.034, 0.017); mosca(m, q, 0.006)


def barba_trancada(m, q):
    """cheia, com uma tranca no queixo e argola"""
    base_barba(m, q, 0.0120, pontas=lambda a: 0.026 * max(0, 1 - (a / 50) ** 2), por_cima=8); bigode(m, q, 0.0085, 0.016, 1.36); pontas_bigode(m, q, 0.030, 0.016); mosca(m, q, 0.006)
    p = q.p_(0, -50, 0.008); C = np.vstack([[p + [0, 0.012, 0.0]], m.cr.fora_corpo([p + [0, -0.016, 0.006], p + [0, -0.070, 0.008], p + [0, -0.145, 0.002]], 0.032, 3, PEITO)])
    k = None if m.longe else m.cadeia(C[1:], 3, osso=1, forca=1.3, amort=0.32, peito=(0, 0, 0.2), vento=0.6)
    m.tranca(C, 0.0175, ponta=0.040, ref=(0, 0.1, 1.0), afina=0.66, metal=True, cad=k, chato=0.75)
    for sg in (1, -1):
        r = q.p_(21 * sg, -42, 0.009); m.mecha([r + [0, 0.012, -0.002], r + [0, 0, 0.003], r + [-0.004 * sg, -0.026, 0.004], r + [-0.012 * sg, -0.054, 0.003]], 0.030, [sg * 0.4, 0, 1], 0.24, 152, ponta=0.12, raiz=0.7, reg=fi.BMECHAS[0])


def costeletas(m, q):
    """costeletas largas que encontram o bigode; queixo limpo"""
    for sg in (1, -1):
        G = []; A = np.linspace(27, 86, 10)
        for i, a in enumerate(A):
            _, e0 = q.em_y(a * sg, alto_barba(q, a, 1.2) + 0.003); fim = np.interp(a, [27, 36, 60, 86], [-15, -26, -45, -36]); bd = 1 - 0.9 * ss(77, 86, a) - 0.55 * ss(38, 27, a)
            G.append([q.p_(a * sg, e0 + (fim - e0) * t, (0.0008 if t == 0 else (0.0115 * np.sin(np.pi * (0.12 + 0.73 * t)) * (1 - 0.35 * ss(60, 90, a)) + (0.0010 if i % 2 else -0.0008)) * bd)) for t in np.linspace(0, 1, 5)])
        m.lencol(G, q.n_, 146, reg=fi.BARBA, us=np.linspace(0.92, 0.03, 10))
        for k, a in enumerate((46, 57, 68)):
            _, e0 = q.em_y(a * sg, alto_barba(q, a, 1.2) - 0.004); m.mecha([q.p_(a * sg, e0 + (np.interp(a, [35, 60, 86], [-20, -46, -36]) - e0) * t, 0.0020 + 0.0130 * np.sin(np.pi * (0.12 + 0.70 * t))) for t in (0, 0.35, 0.7, 1.05)], 0.026, q.n_, 0.16, tom(m, 152, 0.1), ponta=0.4, raiz=0.8, reg=fi.BMECHAS[k % 2])
    bigode(m, q, 0.0080, 0.014, 1.55)


def bifurcada(m, q):
    """cheia, partida em duas pontas amarradas"""
    base_barba(m, q, 0.0120, pontas=lambda a: 0.024 * max(0, 1 - (a / 55) ** 2), por_cima=8); bigode(m, q, 0.0085, 0.016, 1.36); pontas_bigode(m, q, 0.030, 0.016); mosca(m, q, 0.006)
    for sg in (1, -1):
        r = q.p_(14 * sg, -44, 0.010); C = alisa(np.vstack([[r + [0, 0.014, -0.002]], m.cr.fora_corpo([r + [0.003 * sg, -0.022, 0.006], r + [0.010 * sg, -0.066, 0.006], r + [0.014 * sg, -0.118, -0.002]], 0.030, 3, PEITO)]), 7)
        c = None if m.longe else m.cadeia(C[1:], 3, osso=1, forca=1.4, amort=0.34, peito=(0, 0, 0.2), vento=0.7)
        for k in range(3):
            o = np.array([np.cos(2.1 * k + 0.5), 0, np.sin(2.1 * k + 0.5)]); m.mecha(C + o * np.array([0.0060, 0.0090, 0.0090, 0.0066, 0.0050, 0.0056, 0.0016])[:, None], 0.0250, o, 0.26, tom(m, 150, 0.1), ponta=0.10, raiz=0.8, reg=fi.BMECHAS[k % 2], cad=c)
        m.amarra(C[4], C[5] - C[3], 0.0098, (92, 60, 38), False, 0.012, cad=c)


BARBAS = [("CHEIA", cheia, 0.42), ("POR FAZER", None, 0.50), ("CURTA", barba_curta, 0.45), ("CAVANHAQUE", cavanhaque, 0.0), ("BIGODE", so_bigode, 0.0),
          ("LONGA", barba_longa, 0.42), ("TRANÇADA", barba_trancada, 0.42), ("COSTELETAS", costeletas, 0.0), ("BIFURCADA", bifurcada, 0.42)]


def sob_gorro(m):
    """o cabelo comprido de quem esta de gorro"""
    solto(m, -0.225 if m.cr.fem else -0.178, onda=0.006, n_cima=9, h=0.0062, larg=0.056, nos=3, ate=-0.215 if m.cr.fem else -0.150, forca=1.8, costas=None if m.cr.fem else -0.118, sob=True)


def preso(m):
    """debaixo do capuz: tudo puxado para tras, rente a cabeca"""
    puxado(m, 180, 4, h0=0.0020, h1=0.0045, guias=21, n=8, sulco=0.0007, mechas=False)


CABELOS = [
    [("LONGO", lambda m: solto(m, -0.178, onda=0.006, n_cima=9, h=0.0125, larg=0.058, risco=10.0, nos=3, ate=-0.150, forca=1.9, costas=-0.118), 0.88), ("REPARTIDO", repartido, 0.88), ("RASPADO", None, 0.62), ("CARECA", None, 0.0),
     ("CURTO", curto, 0.88), ("PARA TRÁS", para_tras, 0.88), ("RABO DE CAVALO", lambda m: rabo_cavalo(m, 14, 0.24, 0.050), 0.88), ("COQUE", coque_viking, 0.55), ("MOICANO", moicano, 0.52),
     ("TRANÇA NAS COSTAS", tranca_viking, 0.52), ("LONGO COM TRANÇAS", longo_trancas, 0.90), ("SOLTO", lambda m: solto(m, -0.245, risco=-6.0), 0.90)],
    [("LONGO", lambda m: solto(m, -0.225, onda=0.008, n_cima=9, h=0.0130, larg=0.058, risco=16.0, nos=3, ate=-0.215, forca=1.6), 0.88), ("COQUES", coques, 0.88), ("RASPADO", None, 0.60), ("REPARTIDO", repartido, 0.88),
     ("RABO DE CAVALO", lambda m: rabo_cavalo(m, 40, 0.36, 0.056, True, 6), 0.88), ("TRANÇA DE LADO", tranca_lado, 0.88), ("DUAS TRANÇAS", duas_trancas, 0.88), ("CHANEL", chanel, 0.90),
     ("SOLTO", lambda m: solto(m, -0.335, True, 0.013, 10, 0.014, 0.060, nos=4, risco=-8.0), 0.90), ("COROA DE TRANÇA", coroa, 0.88), ("GUERREIRA", guerreira, 0.52), ("CURTINHO", pixie, 0.88)]]
