"""Cabelos e barbas: os de Quaternius (CC0) com fios na textura e os novos, montados aqui com mechas (fitas de tres pontos de largura que
seguem o couro cabeludo e caem), trancas, coques e rabos. Tudo em malha simples: as pontas sao o proprio recorte da mecha."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_cabecas as bc     # noqa: E402
import build_humans as bh      # noqa: E402
import cabeca_malha as cm      # noqa: E402
import cabeca_pele as cp       # noqa: E402
import decimate as dec         # noqa: E402
import gltf                    # noqa: E402
import human                   # noqa: E402

R = np.radians
F_FIO = bc.F_HAIR | bc.F_TWO | bc.F_CAB
F_COR = bc.F_CAB | bc.F_TWO                         # couro e metal das amarras: cor propria
DENS = 520.0                                        # pontos da textura por metro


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

    def fora_corpo(s, P, folga=0.026, vezes=3, teto=-0.075):
        P = np.array(P, float); kd, V, N = s.corpo(teto)
        for _ in range(vezes):
            d, i = kd.query(P, k=4); w = 1 / (d + 1e-3); w /= w.sum(1, keepdims=True); q = (V[i] * w[..., None]).sum(1); n = norm((N[i] * w[..., None]).sum(1))
            f = ((P - q) * n).sum(1); m = (f < folga) & (d[:, 0] < 0.09) & (P[:, 1] < s.ey + teto + 0.005); P[m] += n[m] * (folga - f[m])[:, None]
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


class Monta:
    """junta pecas numa malha so"""

    def __init__(s, cr, seed=1, longe=False, q=None):
        s.longe = longe; s.q = q; s.cr = cr; s.L = []; s.rng = np.random.default_rng(seed); s.ch = cr.ch

    # ------- pesos: cabeca; o que cai abaixo do queixo passa para o peito
    def pesos(s, P, desce=True):
        ch = s.ch
        if s.q is not None:                                                     # barba: o que nasce abaixo da boca segue a mandibula
            q = s.q; w = ss(q.sy + 0.0015, q.sy - 0.0025, P[:, 1]) * ss(q.pz + 0.015, q.pz + 0.06, P[:, 2] + 0.35 * np.maximum(0, q.sy - 0.05 - P[:, 1]))
            return np.tile([ch.jidx["Head"], ch.jidx[bh.JAW_BONE]], (len(P), 1)), np.stack([1 - w, w], 1)
        H, T = ch.jidx["Head"], ch.jidx["spine_03"]; y0, y1 = s.cr.ey - 0.13, s.cr.ey - 0.24
        w = np.clip((P[:, 1] - y1) / (y0 - y1), 0, 1) if desce else np.ones(len(P))
        return np.tile([H, T], (len(P), 1)), np.stack([w, 1 - w], 1)

    def poe(s, P, N, T, UV, cor=150.0, flg=F_FIO, raiz_escura=None, desce=True):
        P = np.asarray(P, float); N = norm(np.asarray(N, float)); B, W = s.pesos(P, desce)
        C = np.full((len(P), 3), 1.0) * cor if np.ndim(cor) <= 1 else np.asarray(cor, float)
        s.L.append(bc.Malha(P, N, B, W, C, UV, np.zeros(len(P), int), np.asarray(T), np.full(len(T), flg)))

    def faixa_uv(s, larg, comp, reg=None):
        """lugar sorteado na regiao dos fios para uma mecha: u de lado a lado, v da raiz a ponta"""
        x, y, w, h = reg or cm.R_MECHA
        lw = min(larg * DENS, w - 4) / w; lh = min(comp * DENS, h - 3) / h
        u0 = s.rng.uniform(0.01, max(0.012, 0.99 - lw)); return (reg or cm.R_MECHA), u0, u0 + lw, lh

    def mecha(s, C, larg, ref, bojo=0.30, cor=150.0, seg=None, afina=1.0, ponta=0.10, raiz=0.75, torce=0.0, v0=0.0, reg=None, fecha=False):
        """fita ao longo do caminho C (n,3). larg: largura maxima; ref: normal de referencia (n,3) ou funcao; bojo: altura do meio"""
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
        w = larg * 0.5 * (raiz + (1 - raiz) * ss(0, 0.25, t)) * (1 - (1 - ponta) * ss(0.45 / max(afina, 1e-3), 1.0, t) ** 1.0)
        P = np.stack([C - lado * w[:, None], C + no * (w * bojo * 2)[:, None], C + lado * w[:, None]], 1).reshape(-1, 3)
        nn = np.stack([norm(no - lado * 0.75), no, norm(no + lado * 0.75)], 1).reshape(-1, 3)
        rg, u0, u1, lh = s.faixa_uv(larg, l[-1], reg)
        if s.longe:
            P = np.stack([C - lado * w[:, None] + no * (w * bojo)[:, None], C + lado * w[:, None] + no * (w * bojo)[:, None]], 1).reshape(-1, 3); T = []
            for i in range(n - 1):
                a, b, c, d = i * 2, i * 2 + 1, i * 2 + 2, i * 2 + 3; T += [[a, c, d], [a, d, b]]
            s.poe(P, np.repeat(no, 2, 0), T, bc.ponto(rg, np.tile([u0, u1], n), np.repeat(v0 + (min(lh, 1 - v0)) * t, 2)), cor); return
        U = np.tile([u0, (u0 + u1) / 2, u1], n); V = np.repeat(v0 + (min(lh, 1 - v0)) * t, 3)
        T = []
        for i in range(n - 1):
            for k in range(2):
                a, b, c, d = i * 3 + k, i * 3 + k + 1, (i + 1) * 3 + k, (i + 1) * 3 + k + 1
                T += [[a, c, d], [a, d, b]]
        s.poe(P, nn, T, bc.ponto(rg, U, V), cor)

    def lencol(s, G, no, cor=150.0, reg=None, voltas=None, v1=None):
        """superficie entre guias vizinhas: G (m guias, n pontos, 3). u anda pelas guias, v pelo comprimento"""
        G = np.asarray(G, float); m, n = G.shape[:2]
        if s.longe:
            G = G[np.unique(np.round(np.linspace(0, m - 1, max(4, m // 2 + 1))).astype(int))][:, np.unique(np.round(np.linspace(0, n - 1, max(3, n // 2 + 1))).astype(int))]; m, n = G.shape[:2]
        l = np.linalg.norm(np.diff(G, axis=1), axis=2).sum(1).max(); larg = np.linalg.norm(np.diff(G, axis=0), axis=2).max(1).sum()
        x, y, w, h = reg or cm.R_MECHA
        # a textura nao repete: vai e volta (espelhada) ao longo da largura
        k = max(1, int(np.ceil(larg * DENS / (w - 4)))) if voltas is None else voltas
        u = np.linspace(0, k, m); u = 1 - np.abs((u % 2) - 1); lh = min(1.0, l * DENS / h) if v1 is None else v1
        U = np.repeat(u, n); V = np.tile(np.linspace(0, lh, n), m); T = []
        for i in range(m - 1):
            for j in range(n - 1):
                a, b, c, d = i * n + j, i * n + j + 1, (i + 1) * n + j, (i + 1) * n + j + 1
                T += [[a, b, d], [a, d, c]]
        P = G.reshape(-1, 3); T = np.array(T)
        N = np.zeros_like(P); f = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); f = np.where((f * (no(P[T].mean(1)))).sum(1, keepdims=True) < 0, -f, f)
        for j in range(3):
            np.add.at(N, T[:, j], f)
        s.poe(P, N, T, bc.ponto(reg or cm.R_MECHA, U, V), cor)

    def tubo(s, C, r, lados=6, cor=150.0, flg=F_FIO, reg=None, voltas=1, fecha=True, torce=0.0, desce=True, chato=1.0, ref=None):
        """tubo ao longo de C com raio r (numero ou lista)"""
        C = np.asarray(C, float); n = len(C); lados = min(lados, 4) if s.longe else lados; r = np.broadcast_to(np.asarray(r, float), (n,)); tg = norm(np.gradient(C, axis=0))
        rf = np.array([0, 0, 1.0]) if ref is None else ref; a = norm(np.cross(np.broadcast_to(rf, C.shape), tg)); b = norm(np.cross(tg, a)); P, N, U, V = [], [], [], []
        l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))]; rg = reg or cm.R_MECHA
        lh = min(1.0, l[-1] * DENS / rg[3])
        for i in range(n):
            for k in range(lados + 1):
                f = 2 * np.pi * k / lados + torce * i / max(n - 1, 1); d = a[i] * np.cos(f) + b[i] * np.sin(f) * chato
                P.append(C[i] + d * r[i]); N.append(d); U.append(1 - abs((2.0 * voltas * k / lados) % 2 - 1)); V.append(lh * l[i] / l[-1])
        T = []
        for i in range(n - 1):
            for k in range(lados):
                p, q, u, v = i * (lados + 1) + k, i * (lados + 1) + k + 1, (i + 1) * (lados + 1) + k, (i + 1) * (lados + 1) + k + 1
                T += [[p, q, v], [p, v, u]]
        s.poe(P, N, T, bc.ponto(rg, np.array(U), np.array(V)), cor, flg, desce=desce)

    def tranca(s, C, r, passo=None, ponta=0.055, cor=150.0, amarra=(92, 60, 38), ref=(0, 0, 1.0), afina=0.72, metal=False, fina=False):
        """tranca de tres pernas: gomos alternados em V ao longo de C, amarra e ponta solta. fina: gomos mais simples"""
        C = np.asarray(C, float); L = np.linalg.norm(np.diff(C, axis=0), axis=1).sum(); passo = passo or r * 1.55
        g = max(3, int(round((L - ponta) / passo))); Q = alisa(C, 80, 1); tg = norm(np.gradient(Q, axis=0)); f = lambda t: np.array([np.interp(t, np.linspace(0, 1, 80), Q[:, k]) for k in range(3)])
        ft = lambda t: norm(np.array([np.interp(t, np.linspace(0, 1, 80), tg[:, k]) for k in range(3)])); fim = 1 - ponta / L
        if s.longe:                                                             # um tubo de 3 lados com gomos claros e escuros
            k = max(3, int(round(g * 0.6))) + 1; t = np.linspace(0, 1, k); rr = r * (1 - (1 - afina) * t) * np.where(np.arange(k) % 2, 0.92, 1.12); rr[-1] *= 0.55
            i0 = len(s.L); s.tubo([f(x) for x in t], rr, 3, cor); q = s.L[i0]; q.C = q.C * np.repeat(np.where(np.arange(k) % 2, 0.72, 1.08), 4)[:, None]; return
        S = ((-1, -0.55), (0, 0.72), (1, -0.55)) if fina else ((-1, -0.55), (-0.45, 0.62), (0.45, 0.62), (1, -0.55)); ns = len(S)
        for i in range(g):
            for sd in (1, -1):
                t0 = fim * (i + (0.0 if sd > 0 else 0.5)) / g; t1 = min(fim * (i + (1.32 if sd > 0 else 1.82)) / g, fim)
                rr = r * (1 - (1 - afina) * t0); a, b = f(t0), f(t1); d = ft((t0 + t1) / 2); rf = np.asarray(ref(a) if callable(ref) else ref, float)
                x = norm(np.cross(rf, d)); z = norm(np.cross(d, x))
                # gomo: comeca do lado de fora e termina no meio, embaixo
                A = a + x * sd * rr * 0.78; B = b - x * sd * rr * 0.10; M = (A + B) / 2 + x * sd * rr * 0.30
                m = [A, M + z * rr * 0.10, B]; e = norm(np.gradient(np.array(m), axis=0)); P, N, U, V = [], [], [], []
                rg, u0, u1, lh = s.faixa_uv(rr * 1.7, passo * 1.6)
                for j, (p, w) in enumerate(zip(m, (0.50, 0.80, 0.24))):
                    q = norm(np.cross(z, e[j]))
                    for (o, h) in S:
                        P.append(p + q * o * rr * w * 0.74 + z * h * rr * (0.55 + 0.35 * w)); N.append(q * o * 0.8 + z * (0.9 if abs(o) < 1 else -0.1)); U.append(u0 + (u1 - u0) * (o + 1) / 2); V.append(0.08 + lh * j / 2)
                T = []
                for j in range(2):
                    for k in range(ns - 1):
                        p, q_, u, v = j * ns + k, j * ns + k + 1, (j + 1) * ns + k, (j + 1) * ns + k + 1
                        T += [[p, q_, v], [p, v, u]]
                s.poe(P, N, T, bc.ponto(rg, np.array(U), np.array(V)), cor * (0.93 + 0.14 * s.rng.random()))
        # miolo escuro para fechar os vaos
        n = 5 if L < 0.35 else 7; s.tubo([f(fim * k / (n - 1)) for k in range(n)], [r * 0.40 * (1 - (1 - afina) * k / (n - 1)) for k in range(n)], 3, cor * 0.55)
        if ponta > 0:
            s.amarra(f(fim), ft(fim), r * afina * 0.62, amarra, metal)
            for k in range(2 if fina else 3):
                a = 2 * np.pi * k / (2 if fina else 3) + 0.4; d = ft(fim); x = norm(np.cross(np.array([0, 0, 1.0]), d)); z = norm(np.cross(d, x)); o = x * np.cos(a) + z * np.sin(a)
                p0 = f(fim); s.mecha([p0 + o * r * 0.12, p0 + d * ponta * 0.5 + o * r * 0.42, p0 + d * ponta * (1.0 + 0.2 * (k == 0)) + o * r * 0.10], r * 1.05, o, 0.3, cor, ponta=0.05)

    def amarra(s, p, d, r, cor=(92, 60, 38), metal=False, alt=None):
        """tira de couro (ou anel de metal) em volta de uma mecha, no ponto p, na direcao d"""
        d = norm(np.asarray(d, float)); h = alt or r * 0.95; c = np.array([176, 160, 124.0]) if metal else np.asarray(cor, float)
        s.tubo([p - d * h / 2, p + d * h / 2], [r * 1.12, r * 1.06], 6, c, F_COR, cm.R_FITA)

    def coque(s, c, r, eixo, cor=150.0, voltas=2, chato=0.86):
        """bola de cabelo enrolado: esfera achatada com os fios em volta do eixo"""
        e = norm(np.asarray(eixo, float)); x = norm(np.cross(e, [0.3, 1, 0.2])); y = np.cross(e, x); (m, n) = (6, 4) if s.longe else (9, 6); P, N, U, V = [], [], [], []
        for j in range(n):
            f = np.pi * (0.06 + 0.88 * j / (n - 1))
            for k in range(m + 1):
                a = 2 * np.pi * k / m; o = (x * np.cos(a) + y * np.sin(a)) * np.sin(f) + e * np.cos(f) * chato
                P.append(c + o * r * (1 + 0.07 * np.sin(a * 3 + j * 1.3))); N.append(o); U.append(j / (n - 1)); V.append(1 - abs((voltas * k / m) % 2 - 1))
        T = []
        for j in range(n - 1):
            for k in range(m):
                p, q, u, v = j * (m + 1) + k, j * (m + 1) + k + 1, (j + 1) * (m + 1) + k, (j + 1) * (m + 1) + k + 1
                T += [[p, u, v], [p, v, q]]
        s.poe(P, N, T, bc.ponto(cm.R_MECHA, 0.05 + 0.9 * np.array(U), 0.10 + 0.55 * np.array(V)), cor)

    def malha(s, cobre="couro", q=None):
        """junta tudo; onde a pele furaria o cabelo (couro) ou a barba, levanta a malha ate passar por cima dela"""
        m = bc.Malha.junta(s.L)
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


def puxado(m, k, el_k, h0=0.003, h1=0.009, guias=24, n=6, sulco=0.0015, metade=0, cor=150.0):
    """cabelo todo penteado para o ponto (k, el_k): da linha do cabelo ate a amarra, sem deixar o alto descoberto. metade: +1 ou -1 = so
    um lado da cabeca, a partir do risco no meio. Devolve o ponto da amarra"""
    cr = m.cr; ini = []
    if metade:
        nr = guias // 2
        ini += [(x * metade, float(linha(cr, x))) for x in np.linspace(3, 177, guias - nr)]
        for e in np.linspace(180 - float(linha(cr, 180)) - 4, float(linha(cr, 0)) + 4, nr):         # o risco, de tras para a frente
            ini.append((1.2 * metade, e) if e <= 90 else (180 - 1.2 * metade, 180 - e))
        ini.append(ini[0])
    else:
        ini = [(x, float(linha(cr, x))) for x in np.linspace(-180, 180, guias)]
    G = [cr.reta(q, (k, el_k), n, (h0, h1 * 0.9 + (sulco if i % 2 else -sulco), h1 + (sulco if i % 2 else -sulco), h1, h1 * 0.95)) for i, q in enumerate(ini)]
    m.lencol(G, cr.n_, cor)
    return cr.p_(k, el_k, h1)


def rabo(m, p, pts, larg, n=5, seg=6, cor=150.0, onda=0.0, abre=0.6, ponta=0.10):
    """rabo solto a partir de p: feixe de mechas em volta da linha central pts"""
    C = alisa(np.vstack([[p], pts]), seg + 1); tg = norm(np.gradient(C, axis=0)); t = np.linspace(0, 1, seg + 1)
    a = norm(np.cross(np.broadcast_to([0, 0, 1.0], C.shape), tg)); b = norm(np.cross(tg, a))
    for k in range(n):
        f = 2 * np.pi * k / n + 0.3; o = a * np.cos(f) + b * np.sin(f)
        ab = larg * (0.20 + abre * np.sin(np.pi * np.clip(t * 0.9 + 0.06, 0, 1)) * 0.52) * (1 - 0.6 * ss(0.55, 1, t))
        Q = C + o * ab[:, None] + a * (onda * np.sin(t * 9 + k * 1.7) * t)[:, None]
        L = 1 - 0.12 * m.rng.random() * (k % 2); q = max(3, int(round(len(Q) * L))); Q = alisa(Q[:q], seg + 1, 0) if q < len(Q) else Q
        m.mecha(Q, larg * 1.25, o, 0.24, cor * (0.90 + 0.18 * m.rng.random()), ponta=ponta, raiz=0.55)


def queda(cr, az, comp, h=0.012, el0=70.0, fora=0.0, costas=-0.150, onda=0.0, fase=0.0, n=9, curva=0.0, risco=0.0, folga=0.026):
    """linha de uma mecha solta: sai do risco (el0 = angulo no plano do meio: 0 frente, 90 alto, 180 tras), segue o couro na direcao az ate a
    parte mais larga e cai reto. comp: y final em relacao aos olhos (negativo = abaixo)"""
    sg = np.sign(az) or 1; a0 = (risco + 1.0 * sg, el0) if el0 <= 90 else (180 - 1.0 * sg, 180 - el0)
    P = cr.reta(a0, (az, 6), 7, (h * 0.55, h * 1.0, h * 1.1, h))
    p = P[-1]; d = np.array([np.sin(R(az)), 0, np.cos(R(az))]); y1 = cr.ey + comp; Q = [p]; L = p[1] - y1; k = 8
    for i in range(1, k + 1):
        t = i / k; y = p[1] - L * t
        q = np.array([p[0], y, p[2]]) + d * (fora * np.sin(np.pi * min(t * 1.1, 1)) - curva * t * t)
        ab = cr.ey - y; ombro = ss(0.115, 0.190, ab)
        if d[2] < 0.10:                                                         # dos lados para tras: passa por tras dos ombros
            q[2] = q[2] * (1 - ombro) + min(q[2], costas) * ombro; q[0] *= 1 - 0.12 * ombro
        q = q + np.array([np.cos(R(az)), 0, -np.sin(R(az))]) * onda * np.sin(t * 8.5 + fase) * ss(0.05, 0.5, t)
        Q.append(q)
    P = alisa(np.vstack([P[:-1], Q]), n, 1); return cr.fora_corpo(P, folga)


def topete(m, az0, el0, az1, el1, h, larg, n=4, alto=0.012, cor=150.0, ponta=0.12):
    """mecha curta sobre o couro, de uma direcao a outra, levantada no meio"""
    P = m.cr.caminho([(az0, el0, h), ((az0 + az1) / 2 if abs(az0 - az1) < 180 else az1, (el0 + el1) / 2, h + alto), (az1, el1, h * 0.55)], n + 1)
    m.mecha(P, larg, m.cr.n_, 0.26, cor * (0.90 + 0.20 * m.rng.random()), ponta=ponta, raiz=0.6)


# ---------------------------------------------------------------- estilos
def curto(m):
    """curto com volume no alto e franja repicada"""
    cr = m.cr; G = []; N = 25
    for i in range(N):
        az = -180 + 360.0 * i / (N - 1); lado = abs(az); el = float(linha(cr, az)); z = i % 2
        fim = el + (7 if lado < 55 else 0) - (1.0 if lado > 120 else 2.0) * (1 + 2.2 * z)
        al = 0.015 if lado < 60 else 0.0095 if lado < 120 else 0.008
        G.append(cr.caminho([(180, 82, 0.015), (az, 54, 0.017 + 0.003 * z), (az, max(el + 16, 14 if lado < 120 else -12), al + 0.0025 * z), (az, fim, 0.0035)], 6))
    m.lencol(G, cr.n_)
    for k, (a, b, e) in enumerate(((-26, -42, 8), (-18, -24, 13), (-4, -8, 9), (12, 8, 14), (24, 22, 8), (38, 40, 11), (50, 56, 4), (-40, -56, 5))):      # franja
        topete(m, a, 60, b, e, 0.013, 0.036, 4, 0.011)
    for k, a in enumerate((-158, -112, -70, 70, 112, 158)):
        topete(m, a - 8, 70, a + 10, 22 + 8 * (k % 2), 0.016, 0.046, 3, 0.008)
    for a in (-170, -120, 0, 55, 120):
        topete(m, a - 40, 82, a + 8, 46, 0.018, 0.046, 3, 0.011)


def para_tras(m):
    """medio, penteado para tras ate a nuca"""
    cr = m.cr; ey = cr.ey
    for k, (s, h) in enumerate(((0.0, .020), (0.36, .019), (-0.36, .019), (0.72, .016), (-0.72, .016), (1.05, .011), (-1.05, .011))):
        sg = np.sign(s) or 1; a0 = 50 * s; e0 = float(linha(cr, a0)) + 1
        P = cr.caminho([(a0, e0, 0.003), (a0 * 1.1, e0 + 26, h * 1.15), (90 * sg, 90 - 40 * abs(s), h), (180 - 46 * s, 34, h), (180 - 40 * s, 2, h * 0.9)], 10)
        p = P[-1]; q = p + [0.006 * s, -0.045, -0.004]; r = q + [0.008 * s, -0.050 - 0.008 * (k % 2), 0.010 if abs(s) < 0.9 else 0.004]
        m.mecha(alisa(np.vstack([P, q, r]), 9, 1), 0.068 if abs(s) < 1 else 0.054, cr.n_, 0.20, ponta=0.16, raiz=0.64)
    for sg in (1, -1):                                                              # lados, por cima das orelhas ate a nuca
        for a0, e1, y1, w in ((52, 40, -0.040, 0.056), (62, 24, -0.055, 0.052), (80, 12, -0.075, 0.048), (100, 4, -0.085, 0.046)):
            e0 = float(linha(cr, a0)) + 2; P = cr.caminho([(a0 * sg, e0, 0.003), (118 * sg, e1, 0.012), (146 * sg, e1 - 16, 0.012)], 7)
            p = P[-1]; m.mecha(alisa(np.vstack([P, [p[0] * 0.80, ey + y1, p[2] - 0.004], [p[0] * 0.62, ey + y1 - 0.030, p[2] + 0.004]]), 7, 1), w, cr.n_, 0.22, ponta=0.14, raiz=0.5)
    for sg in (1, -1):
        P = cr.caminho([(168 * sg, 30, 0.013), (166 * sg, -8, 0.013), (168 * sg, -30, 0.012)], 6); p = P[-1]
        m.mecha(np.vstack([P, p + [0.002 * sg, -0.040, 0.004]]), 0.062, cr.n_, 0.2, ponta=0.18)


def rabo_cavalo(m, alto=26.0, comp=0.27, larg=0.052, franja=False):
    cr = m.cr; ey = cr.ey
    p = puxado(m, 180, alto); d = norm(p - cr.c); q = p + d * 0.014
    m.amarra(p + d * 0.008, d + [0, 0.05, 0], 0.017, metal=False, alt=0.018)
    y = p[1]; z = p[2]; C = cr.fora_corpo([q + [0, -0.012, -0.034], [0.004, y - comp * 0.32, z - 0.052], [0.008, y - comp * 0.62, min(z - 0.040, -0.150)], [0.004, y - comp * 0.82, -0.150], [0.0, y - comp, -0.150]], 0.045)
    rabo(m, q, C, larg, 5, 7, onda=0.004)
    if franja:                                                                      # duas mechas soltas na frente
        for sg in (1, -1):
            e0 = float(linha(cr, 30)); P = cr.caminho([(24 * sg, e0 + 9, 0.004), (44 * sg, 18, 0.013), (64 * sg, 2, 0.011)], 5); e = P[-1]
            m.mecha(alisa(np.vstack([P, e + [0.004 * sg, -0.045, 0.010], e + [-0.004 * sg, -0.095, 0.012], e + [-0.010 * sg, -0.125, 0.006]]), 8, 1), 0.026, cr.n_, 0.25, ponta=0.10, raiz=0.5)


def faixa_alto(m, s0=24.0, h=0.010, fim=(180, 30), n=8, guias=9, sulco=0.002, frente=0.0):
    """so o alto da cabeca com cabelo (lados raspados), penteado para tras"""
    cr = m.cr; G = []
    for i in range(guias):
        s = -1 + 2.0 * i / (guias - 1); sg = np.sign(s) or 1; e0 = float(linha(cr, s0 * s)); b = 0.25 if abs(s) > 0.99 else 1.0
        G.append(cr.caminho([(s0 * s * 1.25, e0, 0.001), (s0 * s * 1.5, e0 + 24, (h + frente) * b), (90 * sg, 90 - 34 * abs(s), (h + sulco * (i % 2)) * b), (180 - 34 * s, 52, h * b), (fim[0] - 8 * s, fim[1], h * b)], n))
    m.lencol(G, cr.n_)
    return cr.p_(fim[0], fim[1], h)


def coque_viking(m):
    """lados raspados e o alto preso num coque"""
    cr = m.cr; p = faixa_alto(m, 27, 0.009, (180, 44)); d = norm(p - cr.c)
    m.amarra(p + d * 0.004, d, 0.016, alt=0.012); m.coque(p + d * 0.030 + [0, 0.004, 0], 0.033, d + [0, 0.3, 0])
    q = p + d * 0.026                                                               # fios que escapam do coque
    for sg, L in ((1, 0.034), (-1, 0.046)):
        m.mecha([q + [0.016 * sg, 0.006, -0.012], q + [0.021 * sg, -0.012, -0.020], q + [0.016 * sg, -0.012 - L * 0.6, -0.016], q + [0.008 * sg, -0.014 - L, -0.010]], 0.017, [0.5 * sg, 0.1, -1], 0.25, ponta=0.08)


def meio(a, lado=0.0):
    """angulo no plano do meio (0 frente, 90 alto, 180 tras) -> (az, el), deslocado para o lado (graus)"""
    a = min(a, 215.0); k = lado * (1 - abs(a - 90) / 130)
    return (k, a) if a <= 90 else (180 - k, 180 - a)


def moicano(m):
    """lados raspados, crina alta do alto da testa ate a nuca"""
    cr = m.cr; n = 15; A0, A1 = float(linha(cr, 0)), 188.0; L, E, D = [], [], []
    for i in range(n):
        t = i / (n - 1); a = A0 + (A1 - A0) * t; larg = 21.0 * (0.55 + 0.45 * np.sin(np.pi * min(max(t * 1.15, 0.08), 1))); alto = 0.052 * (0.45 + 0.55 * np.sin(np.pi * min(t * 1.02 + 0.10, 1)) ** 0.7) * (1.0 if i % 2 else 0.80)
        e, d = cr.p_(*(lambda q: (q[0], q[1]))(meio(a, larg)), 0.001), cr.p_(*meio(a, -larg), 0.001); a2 = min(a + 13 + 8 * t, 214.0)
        me, md = cr.p_(*meio(a + 5, larg * 0.95), alto * 0.50), cr.p_(*meio(a + 5, -larg * 0.95), alto * 0.50); c = cr.p_(*meio(a2, 0), alto)
        E.append([c + [0.001, 0, 0], me, e]); D.append([c - [0.001, 0, 0], md, d])
    no = lambda s: (lambda q: norm((q - cr.c) * [1.0, 0.6, 0.6] + np.array([s * 0.09, 0, 0])))
    m.lencol(E, no(1), v1=0.42); m.lencol(D, no(-1), v1=0.42)
    p = cr.p_(180, -8, 0.010)
    for sg in (0, 1, -1):
        m.mecha(alisa([p + [0.010 * sg, 0.040, 0.004], p + [0.013 * sg, 0, -0.010], p + [0.015 * sg, -0.050, -0.018], p + [0.010 * sg, -0.100, -0.024], p + [0.004 * sg, -0.140 + 0.02 * abs(sg), -0.026]], 7), 0.036, [0, 0.1, -1], 0.24, ponta=0.10)


def tranca_viking(m, comp=0.30):
    """lados raspados e uma tranca grossa que comeca na testa e desce pelas costas"""
    cr = m.cr; faixa_alto(m, 23, 0.008, (180, 6), n=8, guias=7)
    alto = np.array([cr.p_(*meio(a), h) for a, h in ((34, 0.009), (50, 0.015), (70, 0.017), (90, 0.018), (110, 0.018), (130, 0.018), (150, 0.018), (170, 0.018), (188, 0.018))])
    p = alto[-1]; C = np.vstack([alto, cr.fora_corpo([p + [0, -0.045, -0.014], [0.002, p[1] - 0.11, -0.150], [0.003, p[1] - comp * 0.75, -0.150], [0.0, p[1] - comp, -0.150]], 0.050)])
    m.tranca(C, 0.026, passo=0.034, ponta=0.055, ref=lambda a: norm(a - cr.c) if a[1] > cr.ey - 0.05 else np.array([0, 0.05, -1.0]), afina=0.62, metal=True)
    e0 = float(linha(cr, 0))                                                       # mecha da testa que cobre o comeco da tranca
    m.mecha(np.array([cr.p_(*meio(a), h) for a, h in ((e0 - 1, 0.0045), (e0 + 11, 0.0170), (e0 + 24, 0.0260), (e0 + 38, 0.0275), (e0 + 50, 0.0235))]), 0.050, cr.n_, 0.20, ponta=0.35, raiz=0.95, v0=0.12)


def solto(m, comp=-0.235, frente=True, onda=0.009, n_cima=9, h=0.013, larg=0.060, risco=0.0):
    """comprido e solto: um lencol por baixo e mechas onduladas por cima. risco: onde o cabelo se reparte (graus)"""
    cr = m.cr; G = []; a0, a1 = 60.0, 180.0; e0 = float(linha(cr, 0)); no = lambda q: norm(q - [0, cr.ey - 0.05, 0])
    ang = lambda a: e0 + 5 + (abs(a) - a0) / (a1 - a0) * 100                         # quem cai na frente sai do risco perto da testa
    fim = lambda a: comp if abs(a) > 128 else max(comp, -0.142 - 0.07 * ss(84, 128, abs(a)))
    for sg in (1, -1):
        for i, a in enumerate(np.linspace(a0, a1, 8)):
            if sg < 0 and i == 7:
                continue
            G.append((sg * a, queda(cr, sg * a, fim(a) + 0.014 * (i % 2), h * 0.80, ang(a), onda=onda * 0.5, fase=i, n=8, risco=risco)))
    G.sort(key=lambda q: q[0] if q[0] > 0 else q[0] + 360); m.lencol([g for _, g in G], no, 134.0)
    for k in range(n_cima):                                                        # por cima
        a = 76 + 208.0 * (k + 0.5) / n_cima; a2 = a if a <= 180 else a - 360
        P = queda(cr, a2, fim(a2) - 0.020 * m.rng.random(), h * 1.55, ang(a2) + 4, onda=onda, fase=k * 1.9, n=9, fora=0.008, risco=risco, folga=0.034)
        m.mecha(P, larg * (0.9 + 0.25 * m.rng.random()), lambda q: norm((q - [0, cr.ey - 0.05, 0]) * [1, 0.4, 1]), 0.20, 150 * (0.90 + 0.20 * m.rng.random()), ponta=0.16, raiz=0.60)
    if frente:
        for sg in (1, -1):                                                         # moldura do rosto
            for a, e, w, y in ((50, e0 + 2, 0.040, comp + 0.03), (66, e0 + 16, 0.048, comp + 0.015)):
                P = cr.reta((risco + 0.4 * sg, e - (2.0 if a < 60 else 0.0)), (a * sg, 6), 6, (0.004, h, h * 1.25, h * 1.1)); p = P[-1]; L = p[1] - (cr.ey + max(y, -0.24)); f = 1 if a < 60 else 0.4
                Q = [p + [0.005 * sg, -L * 0.30, 0.006 * f], p + [0.006 * sg, -L * 0.62, 0.016 * f], p + [0.000, -L, 0.034 * f]]
                m.mecha(cr.fora_corpo(alisa(np.vstack([P, Q]), 9, 1), 0.030), w, cr.n_, 0.22, ponta=0.14, raiz=0.62)


def longo_trancas(m):
    """comprido, com duas trancas finas na frente"""
    cr = m.cr; solto(m, comp=-0.200, onda=0.004, n_cima=7)
    for sg in (1, -1):
        P = cr.reta((1.5 * sg, float(linha(cr, 0)) + 8), (60 * sg, 4), 5, (0.006, 0.020, 0.024, 0.022)); e = P[-1]
        C = np.vstack([[e + [0.001 * sg, 0.006, 0.0]], cr.fora_corpo([e + [0.003 * sg, -0.050, 0.010], e + [0.002 * sg, -0.100, 0.024], [0.078 * sg, cr.ey - 0.190, 0.100], [0.072 * sg, cr.ey - 0.250, 0.130]], 0.034)])
        m.mecha(np.vstack([P, [C[1]]]), 0.022, cr.n_, 0.3, ponta=0.9, raiz=0.7)
        m.tranca(C, 0.0125, passo=0.0290, ponta=0.028, ref=lambda a: norm(np.array([a[0] * 5, 0.1, 1.0])), afina=0.85, metal=True, fina=True)


def tranca_lado(m):
    """uma tranca grossa por cima do ombro esquerdo"""
    cr = m.cr; ey = cr.ey
    p = puxado(m, 122, -24, h0=0.003, h1=0.011)
    C = np.vstack([[p], cr.fora_corpo([p + [0.008, -0.032, 0.012], [0.094, ey - 0.110, 0.016], [0.098, ey - 0.165, 0.070], [0.086, ey - 0.225, 0.120], [0.076, ey - 0.300, 0.140], [0.070, ey - 0.360, 0.140]], 0.044)])
    m.tranca(C, 0.0235, passo=0.032, ponta=0.050, ref=lambda a: norm(np.array([a[0] * 7, 0.15, 1.0])) if a[1] < ey - 0.13 else norm(np.array([1.0, 0.1, 0.25])), afina=0.66)
    e0 = float(linha(cr, 30)); P = cr.caminho([(-22, e0 + 8, 0.004), (-46, 18, 0.013), (-66, 0, 0.011)], 5); e = P[-1]
    m.mecha(alisa(np.vstack([P, e + [-0.004, -0.050, 0.010], e + [0.004, -0.105, 0.010]]), 7, 1), 0.026, cr.n_, 0.25, ponta=0.08, raiz=0.5)


def duas_trancas(m):
    """repartido no meio, uma tranca de cada lado caindo na frente"""
    cr = m.cr; ey = cr.ey
    for sg in (1, -1):
        p = puxado(m, 114 * sg, -16, h0=0.003, h1=0.010, guias=15, n=5, metade=sg)
        C = np.vstack([[p], cr.fora_corpo([p + [0.008 * sg, -0.032, 0.012], [0.092 * sg, ey - 0.105, 0.030], [0.094 * sg, ey - 0.165, 0.085], [0.084 * sg, ey - 0.225, 0.120], [0.076 * sg, ey - 0.300, 0.138], [0.072 * sg, ey - 0.345, 0.140]], 0.038)])
        m.tranca(C, 0.0190, passo=0.0320, ponta=0.042, ref=lambda a, sg=sg: norm(np.array([a[0] * 7, 0.15, 1.0])) if a[1] < ey - 0.13 else norm(np.array([sg, 0.1, 0.3])), afina=0.72, fina=True)


def chanel(m):
    """na altura do queixo, com franja reta"""
    cr = m.cr; G = []; azs = np.r_[np.linspace(50, 180, 10), np.linspace(194, 310, 9)]
    for i, a in enumerate(azs):
        a2 = a if a <= 180 else a - 360; f = abs(a2); fim = -0.090 + 0.022 * ss(70, 180, f) - 0.004 * (i % 2)
        G.append(queda(cr, a2, fim, 0.015 + 0.0022 * (i % 2), 84.0, n=8, fora=0.016, curva=0.022))
    m.lencol(G, lambda q: norm(q - [0, cr.ey - 0.02, 0]))
    F = []
    for i in range(9):                                                             # franja
        a = -47 + 94.0 * i / 8; F.append(cr.caminho([(0, 80, 0.013), (a * 0.9, 48, 0.016), (a, 20, 0.014), (a, 8 + 2.5 * (i % 2), 0.0095)], 6))
    m.lencol(F, cr.n_)
    for sg in (1, -1):
        P = queda(cr, 56 * sg, -0.105, 0.019, 80.0, n=7, fora=0.012, curva=0.012); m.mecha(P, 0.042, cr.n_, 0.2, ponta=0.35, raiz=0.7)


def coroa(m):
    """tranca em volta da cabeca e um coque baixo"""
    cr = m.cr; p = puxado(m, 180, -14, h1=0.008); d = norm(p - cr.c)
    m.coque(p + d * 0.022, 0.034, d + [0, 0.2, 0])
    C = [cr.p_(a, 30 + 8 * np.cos(R(a)) - 26 * ss(110, 180, abs(a)), 0.013) for a in np.linspace(-172, 172, 26)]
    m.tranca(C, 0.0175, passo=0.0275, ponta=0.0, ref=lambda a: norm(a - cr.c), afina=1.0, fina=True)


def guerreira(m):
    """lados raspados, trancas rentes no alto e o resto solto nas costas"""
    cr = m.cr; ey = cr.ey; faixa_alto(m, 26, 0.008, (180, 18), n=8, guias=7)
    for s in (0, 1, -1):
        P = np.array([cr.p_(*meio(a, 21 * s), 0.011) for a in np.linspace(30, 160, 9)])
        m.tranca(P, 0.0135 if s == 0 else 0.0110, passo=0.027, ponta=0.0, ref=lambda a: norm(a - cr.c), afina=0.95, fina=True)
        m.mecha(np.array([cr.p_(*meio(a, 21 * s), h) for a, h in ((float(linha(cr, 0)) + 2, 0.0035), (33, 0.0120), (42, 0.0195), (52, 0.0185), (60, 0.0150))]), 0.030, cr.n_, 0.22, ponta=0.30, raiz=0.95, v0=0.12)
    p = cr.p_(180, 16, 0.010); d = norm(p - cr.c); q = p + d * 0.012 + [0, -0.006, 0]
    m.amarra(q + [0, -0.010, -0.006], [0, -0.75, -0.65], 0.020, metal=True, alt=0.013)
    C = cr.fora_corpo([q + [0, -0.024, -0.026], [0.0, ey - 0.110, -0.150], [0.0, ey - 0.220, -0.150], [0.0, ey - 0.320, -0.150]], 0.050)
    rabo(m, q, C, 0.060, 5, 7, onda=0.010, abre=0.9)


def pixie(m):
    """curtinho feminino, franja de lado"""
    cr = m.cr; G = []; N = 25
    for i in range(N):
        az = -180 + 360.0 * i / (N - 1); el = float(linha(cr, az)); lado = abs(az); z = i % 2
        fim = el + (6 if lado < 50 else 0) - (9 if 60 < lado < 100 else 3) - 4 * z
        G.append(cr.caminho([(150, 86, 0.014), (az, 50, 0.016 + 0.002 * z), (az, max(el + 14, 10 if lado < 120 else -14), 0.012 + 0.002 * z), (az, fim, 0.0045)], 6))
    m.lencol(G, cr.n_)
    for k, (a, b, e) in enumerate(((30, -6, 13), (32, -22, 11), (36, -40, 8), (40, -58, 0), (34, 30, 13), (42, 56, 4))):
        topete(m, a, 58, b, e, 0.013, 0.042, 4, 0.012)
    for a in (-150, -95, 95, 150, 180):
        topete(m, a, 66, a * 1.04, 16, 0.015, 0.048, 3, 0.009)
    for sg in (1, -1):
        P = cr.caminho([(74 * sg, 16, 0.010), (76 * sg, -10, 0.008), (73 * sg, -28, 0.004)], 4); m.mecha(P, 0.022, cr.n_, 0.2, ponta=0.1)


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


def base_barba(m, q, h=0.008, azs=None, baixo=-74.0, sulco=0.0012, cheia=1.0, pontas=None, cor=150.0, n=6):
    """lencol da barba colado no rosto, da linha das macas ate embaixo do queixo. pontas(az) -> quanto descer alem do queixo"""
    G = []; azs = np.linspace(-86, 86, 19) if azs is None else azs; beira = max(abs(azs[0]), abs(azs[-1]))
    for i, a in enumerate(azs):
        _, e0 = q.em_y(a, alto_barba(q, a, cheia)); lado = ss(40, 85, abs(a)); fim = baixo * (1 - lado) + (-30.0) * lado; P = []; bd = 1 - ss(beira - 9, beira, abs(a)) * 0.95
        for j in range(n):
            t = j / (n - 1); e = e0 + (fim - e0) * t; hh = (h * np.sin(np.pi * min(0.10 + t * 0.75, 1)) ** 0.7 * (1 - 0.50 * lado) + (sulco if i % 2 else -sulco) * (0 < t)) * bd
            p = q.p_(a, e, max(hh, 0.0012) if t > 0 else 0.0008)
            if pontas is not None:
                p = p + np.array([0, -1.0, 0]) * pontas(a) * t ** 2.2
            P.append(p)
        G.append(P)
    m.lencol(G, q.n_, cor, reg=cm.R_PELOS)


def bigode(m, q, h=0.0060, cai=0.014, larg=1.32, alto=0.0165, n=9, sulco=0.0008):
    """cobre o labio de cima, do nariz ate a boca; as pontas passam dos cantos e caem"""
    G = []
    for i in range(n):
        u = -1 + 2.0 * i / (n - 1); x = u * q.hw * larg; f = abs(u)
        y0 = q.sy + alto - 0.0075 * f ** 1.6 - cai * 0.45 * ss(0.62, 1.0, f); y1 = q.sy + 0.0030 - 0.0010 * (i % 2) - cai * ss(0.58, 1.0, f); a = np.degrees(np.arctan2(x, q.ez - 0.004 - q.c[2] + 0.030)); hh = h * (1 - 0.45 * f ** 3)
        P = []
        for t, k in ((0.0, 0.10), (0.45, 1.0), (1.0, 0.80)):
            p, _ = q.em_y(a, y0 + (y1 - y0) * t, hh * k + (sulco if i % 2 else 0) * k); P.append([x, p[1], p[2]])
        G.append(P)
    m.lencol(G, lambda P: norm((P - q.c) * [1, 0.3, 1]), reg=cm.R_PELOS, v1=0.55); q.canto = np.array(G[-1]).mean(0)


def mosca(m, q, h=0.004):
    """tufo embaixo do labio"""
    p, e = q.em_y(0, q.sy - 0.0100, h * 0.2); C = [p, q.p_(0, e - 9, h), q.p_(0, e - 20, h)]; m.mecha(C, 0.014, [0, 0.1, 1], 0.3, 165.0, ponta=0.5, raiz=0.6, v0=0.30, reg=cm.R_PELOS)


def pontas_bigode(m, q, comp, larg=0.0150, abre=0.003):
    """mechas que continuam o bigode, dos cantos da boca para baixo"""
    for sg in (1, -1):
        p = q.canto * [sg, 1, 1] + [0, 0, 0.0035]; r = [sg * 0.45, 0, 1]
        m.mecha([p + [-0.0105 * sg, 0.0065, 0.0015], p + [-0.0030 * sg, 0.0010, 0.0015], p + [abre * sg, -comp * 0.42, 0.0015], p + [abre * 1.2 * sg, -comp, 0.0]], larg, r, 0.34, ponta=0.10, raiz=0.85, reg=cm.R_PELOS)


def cheia(m, q):
    base_barba(m, q, 0.0125, pontas=lambda a: 0.016 * max(0, 1 - (a / 58) ** 2)); bigode(m, q, 0.0080, 0.016); mosca(m, q, 0.006)


def barba_curta(m, q):
    base_barba(m, q, 0.0048, azs=np.linspace(-86, 86, 17), baixo=-66, sulco=0.0005, n=5); bigode(m, q, 0.0038, 0.012); mosca(m, q, 0.003)


def cavanhaque(m, q):
    base_barba(m, q, 0.0095, azs=np.linspace(-33, 33, 9), baixo=-72, pontas=lambda a: 0.022 * max(0, 1 - (a / 34) ** 2)); bigode(m, q, 0.0055, 0.022, 1.30); mosca(m, q)


def so_bigode(m, q):
    bigode(m, q, 0.0085, 0.012, 1.42, 0.0172); pontas_bigode(m, q, 0.042, 0.0165)


def barba_longa(m, q, comp=0.135):
    """cheia e comprida, em mechas, ate o peito"""
    base_barba(m, q, 0.0125, azs=np.linspace(-86, 86, 17), pontas=lambda a: 0.030 * max(0, 1 - (a / 62) ** 2), n=5)
    for k, a in enumerate((-46, -30, -15, 0, 15, 30, 46, -22, 22, -7, 7)):
        cima = k >= 7; p, e = q.em_y(a, alto_barba(q, a) - (0.014 if not cima else 0.020), 0.002); L = comp * (1 - 0.40 * (abs(a) / 46) ** 1.6) * (0.96 + 0.10 * m.rng.random())
        r = q.p_(a, max(e - 32, -46), 0.0165 + 0.004 * cima); b = np.array([r[0] * 0.86, r[1] - L * 0.45, r[2] + 0.004]); c = np.array([r[0] * 0.55, r[1] - L, r[2] - 0.004])
        C = m.cr.fora_corpo(alisa([p, (p + r) / 2 + q.n_((p + r) / 2) * 0.003, r, b, c], 7, 1), 0.030, 3, PEITO)
        m.mecha(C, 0.030, lambda P: norm((P - q.c) * [1, 0.15, 1]), 0.26, 150 * (0.88 + 0.22 * m.rng.random()), ponta=0.14, raiz=0.6)
    bigode(m, q, 0.0088, 0.016, 1.36); pontas_bigode(m, q, 0.030, 0.017); mosca(m, q, 0.006)


def barba_trancada(m, q):
    """cheia, com uma tranca no queixo e argola"""
    base_barba(m, q, 0.0120, pontas=lambda a: 0.024 * max(0, 1 - (a / 50) ** 2)); bigode(m, q, 0.0085, 0.016, 1.36); pontas_bigode(m, q, 0.026, 0.016); mosca(m, q, 0.006)
    p = q.p_(0, -50, 0.008); C = np.vstack([[p + [0, 0.012, 0.0]], m.cr.fora_corpo([p + [0, -0.016, 0.006], p + [0, -0.070, 0.008], p + [0, -0.140, 0.002]], 0.032, 3, PEITO)])
    m.tranca(C, 0.0180, passo=0.0250, ponta=0.036, ref=(0, 0.1, 1.0), afina=0.66, metal=True)
    for sg in (1, -1):
        r = q.p_(21 * sg, -42, 0.009); m.mecha([r + [0, 0.012, -0.002], r + [0, 0, 0.003], r + [-0.004 * sg, -0.026, 0.004], r + [-0.012 * sg, -0.050, 0.003]], 0.028, [sg * 0.4, 0, 1], 0.28, ponta=0.12, raiz=0.7, reg=cm.R_PELOS)


def costeletas(m, q):
    """costeletas largas que encontram o bigode; queixo limpo"""
    for sg in (1, -1):
        G = []; A = np.linspace(37, 85, 8)
        for i, a in enumerate(A):
            _, e0 = q.em_y(a * sg, alto_barba(q, a, 1.2)); fim = np.interp(a, [37, 60, 85], [-20, -42, -34]); bd = 1 - 0.9 * ss(77, 85, a) - 0.6 * ss(43, 37, a)
            G.append([q.p_(a * sg, e0 + (fim - e0) * t, (0.0010 if t == 0 else (0.0115 * np.sin(np.pi * (0.15 + 0.7 * t)) * (1 - 0.35 * ss(60, 90, a)) + (0.0014 if i % 2 else -0.0010)) * bd)) for t in np.linspace(0, 1, 5)])
        m.lencol(G, q.n_, reg=cm.R_PELOS)
    bigode(m, q, 0.0080, 0.014, 1.55)


def bifurcada(m, q):
    """cheia, partida em duas pontas amarradas"""
    base_barba(m, q, 0.0120, pontas=lambda a: 0.022 * max(0, 1 - (a / 55) ** 2)); bigode(m, q, 0.0085, 0.016, 1.36); pontas_bigode(m, q, 0.026, 0.016); mosca(m, q, 0.006)
    for sg in (1, -1):
        r = q.p_(14 * sg, -44, 0.010); C = alisa(np.vstack([[r + [0, 0.014, -0.002]], m.cr.fora_corpo([r + [0.003 * sg, -0.022, 0.006], r + [0.010 * sg, -0.066, 0.006], r + [0.014 * sg, -0.112, -0.002]], 0.030, 3, PEITO)]), 7)
        for k in range(3):
            o = np.array([np.cos(2.1 * k + 0.5), 0, np.sin(2.1 * k + 0.5)]); m.mecha(C + o * np.array([0.0060, 0.0090, 0.0090, 0.0062, 0.0046, 0.0052, 0.0010])[:, None], 0.0240, o, 0.30, ponta=0.10, raiz=0.8, reg=cm.R_PELOS)
        m.amarra(C[4], C[5] - C[3], 0.0092, (92, 60, 38), False, 0.012)


BARBAS = [("CHEIA", cheia, 0.42), ("POR FAZER", None, 0.50), ("CURTA", barba_curta, 0.45), ("CAVANHAQUE", cavanhaque, 0.0), ("BIGODE", so_bigode, 0.0),
          ("LONGA", barba_longa, 0.42), ("TRANÇADA", barba_trancada, 0.42), ("COSTELETAS", costeletas, 0.0), ("BIFURCADA", bifurcada, 0.42)]


# ---------------------------------------------------------------- os cabelos de Quaternius, com fios
def original(m, arquivo, alvo, alvo2=130):
    """malha do pacote (cada mecha tem a sua ilha de UV, com o comprimento em v): reduz sem abrir as emendas e troca a textura pelos fios"""
    h = gltf.GLTF(human.HAIR + arquivo); sk = h.j["skins"][0]; hj = [h.name(j) for j in sk["joints"]]; ibm = h.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    M = m.ch.bindG[m.ch.jidx["Head"]] @ ibm[hj.index("Head")]
    for mesh in h.j["meshes"]:
        for p in mesh["primitives"]:
            V = h.acc(p["attributes"]["POSITION"]); UV = h.acc(p["attributes"]["TEXCOORD_0"]).astype(float); I = h.acc(p["indices"]).reshape(-1, 3).astype(int)
            V = (np.c_[V, np.ones(len(V))] @ M.T)[:, :3]; il = cm.ilhas_uv(I, UV, V); _, prim, inv = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True); inv = inv.ravel()
            P = V[prim]; F = inv[I]; ilha = il[I[:, 0]]; uv = {}
            for t, k in zip(I, ilha):
                for v in t:
                    uv[(inv[v], k)] = UV[v]
            bom = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2]); F, ilha = F[bom], ilha[bom]
            if m.longe:                                                         # sem textura: as emendas nao importam
                X, T, *_ = dec.decimate(P, F, np.full((len(F), 3), 150), np.zeros((len(P), 2), int), np.tile([1.0, 0.0], (len(P), 1)), alvo2); X = np.asarray(X, float); T = np.asarray(T)
                N = np.zeros_like(X); fn = np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]])
                for j in range(3):
                    np.add.at(N, T[:, j], fn)
                h_ = (X[:, 1] - X[:, 1].min()) / max(np.ptp(X[:, 1]), 1e-6); m.poe(X, norm(N) * 0.6 + norm(X - m.cr.c) * 0.4, T, bc.ponto(cm.R_MECHA, m.rng.random(len(X)) * 0.8 + 0.1, 0.92 - 0.80 * h_), 150.0, desce=False); continue
            F2, il2 = cm.reduz(P, F, ilha, uv, alvo, np.ones(len(P)))
            for k in np.unique(il2):
                sel = F2[il2 == k]; vs = np.unique(sel); q = np.array([uv[(v, k)] for v in vs]); X = P[vs]
                # metros por unidade de uv nesta ilha
                e = np.vstack([sel[:, [0, 1]], sel[:, [1, 2]], sel[:, [2, 0]]]); rm = {v: i for i, v in enumerate(vs)}; a = np.array([rm[v] for v in e[:, 0]]); b = np.array([rm[v] for v in e[:, 1]])
                esc = np.linalg.norm(X[a] - X[b], axis=1).sum() / max(np.linalg.norm(q[a] - q[b], axis=1).sum(), 1e-9)
                d = (q - q.min(0)) * esc                                       # metros; raiz (mais alta) em cima
                if np.corrcoef(d[:, 1], X[:, 1])[0, 1] > 0:
                    d[:, 1] = d[:, 1].max() - d[:, 1]
                rg, u0, u1, lh = m.faixa_uv(max(d[:, 0].max(), 1e-4), max(d[:, 1].max(), 1e-4)); T = np.array([[rm[v] for v in t] for t in sel])
                U = u0 + (u1 - u0) * d[:, 0] / max(d[:, 0].max(), 1e-6); Vv = 0.03 + (lh * 0.97) * d[:, 1] / max(d[:, 1].max(), 1e-6); N = np.zeros_like(X); fn = np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]])
                for j in range(3):
                    np.add.at(N, T[:, j], fn)
                m.poe(X, norm(N) * 0.75 + norm(X - m.cr.c) * 0.25, T, bc.ponto(rg, U, Vv), 150 * (0.92 + 0.16 * m.rng.random()), desce=False)


def preso(m):
    """debaixo do capuz: tudo puxado para tras, rente a cabeca"""
    puxado(m, 180, 4, h0=0.0020, h1=0.0050, guias=21, n=6, sulco=0.0009)


CABELOS = [
    [("LONGO", lambda m: original(m, "Hair_Long.gltf", 560), 0.88), ("REPARTIDO", lambda m: original(m, "Hair_SimpleParted.gltf", 360), 0.88), ("RASPADO", None, 0.62), ("CARECA", None, 0.0),
     ("CURTO", curto, 0.88), ("PARA TRÁS", para_tras, 0.88), ("RABO DE CAVALO", lambda m: rabo_cavalo(m, 14, 0.24), 0.88), ("COQUE", coque_viking, 0.55), ("MOICANO", moicano, 0.52),
     ("TRANÇA NAS COSTAS", tranca_viking, 0.52), ("LONGO COM TRANÇAS", longo_trancas, 0.90), ("SOLTO", solto, 0.90)],
    [("LONGO", lambda m: original(m, "Hair_Long.gltf", 560), 0.88), ("COQUES", lambda m: original(m, "Hair_Buns.gltf", 460), 0.88), ("RASPADO", None, 0.60), ("REPARTIDO", lambda m: original(m, "Hair_SimpleParted.gltf", 360), 0.88),
     ("RABO DE CAVALO", lambda m: rabo_cavalo(m, 40, 0.36, 0.056, True), 0.88), ("TRANÇA DE LADO", tranca_lado, 0.88), ("DUAS TRANÇAS", duas_trancas, 0.88), ("CHANEL", chanel, 0.90),
     ("SOLTO", lambda m: solto(m, -0.32, True, 0.013, 10, 0.014, 0.060), 0.90), ("COROA DE TRANÇA", coroa, 0.88), ("GUERREIRA", guerreira, 0.52), ("CURTINHO", pixie, 0.88)]]
