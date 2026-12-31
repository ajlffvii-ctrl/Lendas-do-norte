#!/usr/bin/env python3
"""Cabecas, cabelos e barbas do heroi, dos moradores e dos bandidos -> src/cabeca_data.c, src/cabelo_data.c e src/cabeca.h.

Rosto: corpo de Quaternius (Universal Base Characters, CC0) com a UV original, reduzido sem abrir as emendas (cabeca_malha.py) e pintado em
cabeca_pele.py. Cabelos e barbas: feitos em cabelos.py, com a folha de fios de cabelo_fios.py.
A pele e normalizada: o jogo multiplica a textura pelo tom de pele, o cabelo pela cor do cabelo e a iris pela cor dos olhos.

Uso: python3 tools/build_cabecas.py"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import assar                   # noqa: E402
import build_humans as bh      # noqa: E402
import cabeca_malha as cm      # noqa: E402
import cabeca_pele as cp       # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOM = np.array([170.0, 118.0, 82.0])                 # cor de vertice da pele: a mesma das maos nas malhas de roupa
F_TWO, F_EMIS, F_SKIN, F_HAIR, F_IRIS, F_CAB = 2, 4, 8, 16, 32, 128
FACES = (1460, 340)                                  # triangulos de pele: perto, longe
PALPEBRA = 1.055                                     # raio de dentro das palpebras (1 = o do olho)
COLO = (300, 88)                                     # pescoco e colo, ate debaixo da gola das roupas
CAB = 96
REG_COLO = 15


class Malha:
    """vertices com normal, 2 ossos, cor, uv no atlas (0..1) e raiz de pelo; triangulos com flag"""

    def __init__(s, P, N, B, W, C, UV, L, T, F, R=None):
        s.P, s.N, s.B, s.W, s.C, s.UV, s.L, s.T, s.F = [np.asarray(a) for a in (P, N, B, W, C, UV, L, T, F)]
        s.R = np.zeros(len(s.T), int) if R is None else np.asarray(R)                  # regiao: REG_COLO = some quando o corpo aparece inteiro

    @staticmethod
    def cantos(P, N, B, W, T, uvc, cor, flg, L=None):
        """de vertices soldados + uv por canto: cada par (vertice, uv) vira um vertice"""
        k = np.c_[T.ravel(), np.round(uvc.reshape(-1, 2) * 8192).astype(int)]
        q, ini, inv = np.unique(k, axis=0, return_index=True, return_inverse=True)
        v = q[:, 0]; n = len(v)
        C = np.tile(np.asarray(cor, float), (n, 1)) if np.ndim(cor) == 1 else np.asarray(cor, float)[v]
        return Malha(P[v], N[v], B[v], W[v], C, uvc.reshape(-1, 2)[ini], np.zeros(n, int) if L is None else L[v], inv.reshape(-1, 3), np.full(len(T), flg))

    @staticmethod
    def junta(L):
        L = [m for m in L if m is not None and len(m.T)]
        o = np.cumsum([0] + [len(m.P) for m in L[:-1]])
        return Malha(*[np.concatenate([getattr(m, a) for m in L]) for a in ("P", "N", "B", "W", "C", "UV", "L")],
                     np.concatenate([m.T + k for m, k in zip(L, o)]), np.concatenate([m.F for m in L]), np.concatenate([m.R for m in L]))

    def ver(s, pele=(1.26, 1.42, 1.71), cabelo=(112, 72, 40), iris=(90, 120, 150), couro=0.0, barba=0.0):
        """para o visor: cor por canto, como corner_color em skin.c"""
        c = s.C[s.T].astype(float); fl = s.F[:, None, None]
        L = s.L[s.T]
        m = np.clip(((L >> 4) * couro + (L & 15) * barba) / 15.0, 0, 1)[..., None]
        p = c * np.array(pele); p = p + (np.array(cabelo) * 0.50 + p * 0.22 - p) * m
        h = c * np.array(cabelo) / 150.0; i = c * np.array(iris) / 128.0
        c = np.where(fl & F_SKIN, p, np.where(fl & F_HAIR, h, np.where((fl & (F_IRIS | F_CAB)) == (F_IRIS | F_CAB), i, c)))
        uv = np.where((s.F & F_CAB)[:, None, None] > 0, s.UV[s.T], -1.0)
        return dict(P=s.P, N=np.where(np.isin(np.arange(len(s.P)), s.T[(s.F & F_EMIS) > 0])[:, None], 0, s.N), T=s.T, uv=uv, cor=np.clip(c, 0, 255), dois=(s.F & F_TWO) > 0)


def osso(ch, nome, n):
    return np.full((n, 2), ch.jidx[nome]), np.tile([1.0, 0.0], (n, 1))


def ponto(r, u, v):
    """fracao (0..1) dentro de uma regiao do atlas -> uv; meio ponto de folga"""
    x, y, w, h = r
    return np.stack([(x + 0.8 + np.asarray(u) * (w - 1.6)) / cm.AT, (y + 0.8 + np.asarray(v) * (h - 1.6)) / cm.AT], -1)


def olhos(cb):
    """branco do olho e iris com textura; o brilho e uma peca clara sempre acesa"""
    out = []
    for c, r in cb.olhos:
        c = c + [0, 0, -r * 0.04]; seg = 12; A = [0.36, 0.74, 1.20]
        V, UV = [], []
        for a in A:
            for k in range(seg):
                f = 2 * np.pi * k / seg; d = np.array([np.sin(a) * np.cos(f), np.sin(a) * np.sin(f), np.cos(a)])
                V.append(c + r * d); UV.append((d[0] / np.sin(1.20) * 0.5 + 0.5, 0.5 - d[1] / np.sin(1.20) * 0.5))
        T = []
        for i in range(len(A) - 1):
            for k in range(seg):
                a, b, e, g = i * seg + k, i * seg + (k + 1) % seg, (i + 1) * seg + k, (i + 1) * seg + (k + 1) % seg
                T += [[a, e, g], [a, g, b]]
        V = np.array(V); UV = np.array(UV); N = (V - c) / r * [0.55, 0.55, 1.0] + [0, 0, 0.5]; N /= np.linalg.norm(N, axis=1, keepdims=True)
        B, W = osso(cb.ch, "Head", len(V))
        out.append(Malha(V, N, B, W, np.full((len(V), 3), 128.0), ponto(cm.R_OLHO, UV[:, 0], UV[:, 1]), np.zeros(len(V), int), np.array(T), np.full(len(T), F_CAB)))
        # iris: disco levemente curvo, um fio na frente do branco
        V = [c + r * np.array([0, 0, 1.012])]; UV = [(0.5, 0.5)]
        for k in range(seg):
            f = 2 * np.pi * (k + 0.5) / seg; d = np.array([np.sin(0.385) * np.cos(f), np.sin(0.385) * np.sin(f), np.cos(0.385)])
            V.append(c + r * d * 1.008); UV.append((0.5 + 0.5 * np.cos(f), 0.5 - 0.5 * np.sin(f)))
        T = [[0, 1 + k, 1 + (k + 1) % seg] for k in range(seg)]
        V = np.array(V); UV = np.array(UV); N = np.tile([0.0, 0.25, 0.97], (len(V), 1)); B, W = osso(cb.ch, "Head", len(V))
        out.append(Malha(V, N, B, W, np.full((len(V), 3), 128.0), ponto(cm.R_IRIS, UV[:, 0], UV[:, 1]), np.zeros(len(V), int), np.array(T), np.full(len(T), F_CAB | F_IRIS)))
        h = c + r * np.array([-0.13, 0.13, 0.99]) * 1.02; q = r * 0.055
        V = np.array([h + [-q, -q, 0], h + [q, -q, 0], h + [q, q, 0], h + [-q, q, 0]]); B, W = osso(cb.ch, "Head", 4)
        out.append(Malha(V, np.tile([0.0, 0, 1], (4, 1)), B, W, np.full((4, 3), 246.0), np.zeros((4, 2)), np.zeros(4, int), np.array([[0, 1, 2], [0, 2, 3]]), np.full(2, F_EMIS)))
    return Malha.junta(out)


def solto(cb, tag, cor=None, flg=0, uv=None):
    """partes feitas em build_humans (palpebras, cilios, boca): arrays da etiqueta"""
    pos, tris, cols, wb, ww, tags = cb.arr
    sel = np.isin(tags, tag); t = tris[sel]; c = cols[sel]
    P = pos[t.ravel()]; n = len(P); T = np.arange(n).reshape(-1, 3)
    k = np.c_[np.round(P, 5), np.repeat(c, 3, 0), wb[t.ravel()]]
    _, ini, inv = np.unique(k, axis=0, return_index=True, return_inverse=True); T = inv.ravel()[T]
    P = P[ini]; C = np.repeat(c, 3, 0)[ini]
    N = np.zeros_like(P); fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    for j in range(3):
        np.add.at(N, T[:, j], fn)
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    return P, N, wb[t.ravel()][ini], ww[t.ravel()][ini], T, C


class Pessoa:
    """tudo o que sai de um corpo (homem ou mulher)"""

    def __init__(s, base):
        cb = s.cb = cm.Cabeca(base); ch = cb.ch; s.ch = ch; s.fem = cb.fem
        # cantos da boca um pouco mais altos: expressao neutra em vez de triste
        P0 = cb.P; cb.P = s.canto(cb.P)
        s.mapa = cm.Mapa(cb)
        bh.eyes(ch, (96, 62, 34), "eye", 1.0, lids=(178, 134, 104)); bh.mouth(ch); bh.add_brows(ch, (150, 150, 150))
        cb.arr = ch.arrays()
        # raiz do cabelo e da barba, por vertice (4 bits cada)
        q = np.round(cp.barba_zona(cb, cb.P) * 15).astype(int) if not s.fem else np.zeros(len(cb.P), int)
        s.raiz = np.round(cp.couro_zona(cb, cb.P) * 15).astype(int) << 4 | q
        s.wbj, s.wwj = bh.jaw_weights(ch, P0, cb.wb, cb.ww)            # a emenda dos labios e a do modelo original
        # em volta dos olhos o pescoco nao puxa a pele: os globos vao so com a cabeca, e a palpebra escorregava em cima deles
        d = np.min([np.linalg.norm(P0 - c, axis=1) for c, _ in cb.olhos], 0); k = np.clip((d - 0.024) / 0.026, 0, 1); k = k * k * (3 - 2 * k); H, N = ch.jidx["Head"], ch.jidx["neck_01"]
        s.wwj = np.array(s.wwj, float); m = (s.wbj[:, 0] == H) & (s.wbj[:, 1] == N); s.wwj[m, 1] *= k[m]; s.wwj[m, 0] = 1 - s.wwj[m, 1]

    def canto(s, P):
        P = P.copy(); ji = bh.jaw_info(s.ch); ax = np.abs(P[:, 0]); y = np.exp(-((P[:, 1] - ji["sy"]) / 0.011) ** 2) * (P[:, 2] > s.cb.olhos[0][0][2] - 0.01)
        if s.fem:                                                               # a boca dela descia muito alem dos labios
            P[:, 1] += y * np.exp(-((ax - 0.0275) / 0.0095) ** 2) * 0.0040
        else:                                                                   # e a dele fazia um V no meio
            P[:, 1] += y * (np.exp(-((ax - ji["hw"]) / 0.009) ** 2) * 0.0010 + np.exp(-(ax / 0.0085) ** 2) * 0.0019)
        return P

    def textura(s):
        s.img, s.msk = cp.atlas(s.cb, s.mapa)
        s.tex = cp.casa_emenda(cp.final(s.img, s.msk), s.cb, s.mapa)

    def rosto(s, lod):
        cb = s.cb; F, il = cm.reduz_cabeca(cb, FACES[lod], COLO[lod], lod)
        uvc = cm.cantos(cb, s.mapa, F, il)
        # o que fica rente as golas afunda um pouco
        P = cb.P.copy(); colo = np.unique(F[il == "colo"]); k = np.setdiff1d(np.unique(F[np.isin(il, ("pescoco", "colo"))]), np.unique(F[~np.isin(il, ("pescoco", "colo"))]))
        P[k] = cm.afunda(P[k], cb.N[k], ~np.isin(k, colo), cb.anel, s.fem, lod)
        if lod == 0:                                                            # as palpebras passam por cima do olho, com folga para o meio das arestas
            for c, r in cb.olhos:
                d = P - (c + [0, 0, -r * 0.04]); q = np.linalg.norm(d, axis=1); m = (q < r * PALPEBRA) & (q > r * 0.5) & (d[:, 2] > r * 0.20); P[m] += d[m] / q[m][:, None] * (r * PALPEBRA - q[m])[:, None]
        if lod == 0:
            m = Malha.cantos(P, cb.N, s.wbj, s.wwj, F, uvc, TOM, F_SKIN | F_CAB, s.raiz); m.R = np.where(il == "colo", REG_COLO, 0)
            return m
        # longe: sem textura, com a cor dela em cada vertice (media em volta)
        import cv2
        m = Malha.cantos(P, cb.N, s.wbj, s.wwj, F, uvc, TOM, F_SKIN, s.raiz)
        b = cv2.GaussianBlur(s.tex.astype(np.float32), (0, 0), 3.0)
        q = np.clip((m.UV * cm.AT).astype(int), 0, cm.AT - 1); m.C = np.clip(m.C * b[q[:, 1], q[:, 0]] / 128.0, 0, 255)
        # mesma posicao = mesma cor (as emendas nao aparecem)
        _, k = np.unique(np.round(m.P, 5), axis=0, return_inverse=True); k = k.ravel()
        n = np.bincount(k); m.C = np.stack([np.bincount(k, m.C[:, j]) / n for j in range(3)], 1)[k]
        q, ini, inv = np.unique(np.c_[k], axis=0, return_index=True, return_inverse=True)
        return Malha(m.P[ini], m.N[ini], m.B[ini], m.W[ini], m.C[ini], np.zeros((len(ini), 2)), m.L[ini], inv.ravel()[m.T], m.F)

    def zface(s, x, y):
        """z da frente do rosto ja reduzido (perto) no ponto (x, y)"""
        if not hasattr(s, "_zf"):
            m = s.rosto(0); s._zf = m.P[m.T]
        A = s._zf; a, b, c = A[:, 0], A[:, 1], A[:, 2]; d = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (c[:, 0] - a[:, 0]) * (b[:, 1] - a[:, 1]); ok = np.abs(d) > 1e-12; q = np.where(ok, d, 1)
        u = ((x - a[:, 0]) * (c[:, 1] - a[:, 1]) - (c[:, 0] - a[:, 0]) * (y - a[:, 1])) / q; v = ((b[:, 0] - a[:, 0]) * (y - a[:, 1]) - (x - a[:, 0]) * (b[:, 1] - a[:, 1])) / q
        m = ok & (u >= -1e-4) & (v >= -1e-4) & (u + v <= 1 + 1e-4); z = a[:, 2] + (b[:, 2] - a[:, 2]) * u + (c[:, 2] - a[:, 2]) * v
        return float(z[m].max()) if m.any() else 0.0

    def sobrancelhas(s, n):
        """tira de n pedacos por lado, com a forma da sobrancelha original: fina nas pontas, colada no rosto"""
        cb = s.cb; pos, tris, cols, wb, ww, tags = cb.arr
        t = tris[tags == "brow"]; cy = (pos[t].mean(1)[:, 1] - cb.olhos[0][0][1]) / cb.olhos[0][1]
        V = pos[np.unique(t[cy > 0.6])]; V = V[V[:, 0] > 0]
        x0, x1 = V[:, 0].min(), V[:, 0].max(); x1 = x0 + (x1 - x0) * 0.86; xs = np.linspace(x0, x1, n + 1); L = []
        for i, x in enumerate(xs):
            q = V[np.abs(V[:, 0] - x) < (x1 - x0) / n * 0.9]; a = i / n
            m = (q[:, 1].max() + q[:, 1].min()) / 2; h = (q[:, 1].max() - q[:, 1].min()) / 2
            h = max(h, 0.0022) * (0.45 + 0.55 * min(1, a / 0.18)) * (1 - 0.90 * max(0, (a - 0.50) / 0.50) ** 1.1) * (0.80 if s.fem else 1.0)
            L.append((x, m, h, q[:, 2].max()))
        L = np.array(L); k = (0.75 if s.fem else 0.40) * (L[-1, 1] - L[0, 1]) / (L[-1, 0] - L[0, 0]); L[:, 1] -= k * (L[:, 0] - L[:, 0].mean())   # menos inclinada: menos brava
        L[1:-1, 1] = (L[:-2, 1] + 2 * L[1:-1, 1] + L[2:, 1]) / 4
        out = []
        for sx in (1, -1):
            P, UV = [], []
            for i, (x, m, h, z) in enumerate(L):
                for k in (1, 0, -1):
                    y = m + h * k; zz = s.zface(sx * x, y) + (0.0027 if k == 0 else 0.0011)
                    P.append((sx * x, y, zz)); UV.append((0.14 + 0.34 * (1 - k) / 2, 0.06 + 0.86 * i / n))
            P = np.array(P); T = []
            for i in range(n):
                for k in range(2):
                    a, b, c, d = i * 3 + k, i * 3 + k + 1, i * 3 + k + 3, i * 3 + k + 4
                    T += [[a, b, d], [a, d, c]]
            T = np.array(T); T = T if sx > 0 else T[:, ::-1]
            N = np.tile([0.18 * sx, 0.25, 0.95], (len(P), 1)); N[::3, 1] = 0.75; N[2::3, 1] = -0.2; N /= np.linalg.norm(N, axis=1, keepdims=True)
            B, W = osso(s.ch, "Head", len(P)); UV = np.array(UV)
            out.append(Malha(P, N, B, W, np.full((len(P), 3), 112.0), ponto(cm.R_PELOS, UV[:, 0], UV[:, 1]), np.zeros(len(P), int), T, np.full(len(T), F_HAIR | F_TWO | F_CAB)))
        return Malha.junta(out)

    def borda_olho(s, c, r, n=11):
        """borda da palpebra de cima vista de frente: n pontos do canto de dentro ao de fora, onde a pele comeca a tapar o olho"""
        fora = 1 if c[0] > 0 else -1; q = c + [0, 0, -r * 0.04]; bola = lambda x, y: q[2] + np.sqrt(max(r * r - (x - q[0]) ** 2 - (y - q[1]) ** 2, 0.0)) if np.hypot(x - q[0], y - q[1]) < r else -9.0
        xs = c[0] + fora * np.linspace(-0.95, 1.10, 60) * r; L = []
        for x in xs:
            ys = np.linspace(c[1] - 0.45 * r, c[1] + 0.55 * r, 90); ve = np.array([bola(x, y) > s.zface(x, y) for y in ys])
            if ve.any():
                y = ys[np.where(ve)[0].max()] + (ys[1] - ys[0]); L.append((x, y, s.zface(x, y + 0.0004)))
        L = np.array(L); t = np.linspace(0, len(L) - 1, n); return np.stack([np.interp(t, np.arange(len(L)), np.convolve(np.pad(L[:, j], 2, mode="edge"), np.ones(5) / 5, "valid") if j else L[:, 0]) for j in range(3)], 1), fora

    def cilios(s, aberto=True):
        """fileira de cilios na borda da palpebra de cima (olho aberto) ou na emenda (fechado)"""
        out = []
        for c, r in s.cb.olhos if aberto else ():
            A, fora = s.borda_olho(np.asarray(c), r); n = len(A); h = np.linspace(-1, 1, n)       # -1: canto de dentro
            L = r * (0.26 if s.fem else 0.13) * np.interp(h, [-1, -0.6, 0.1, 0.75, 1], [0.15, 0.55, 0.85, 1.15, 0.9])
            v = np.stack([fora * (0.10 + 0.55 * np.clip(h, -0.3, 1)), 0.62 - 0.12 * h, 0.75 - 0.45 * np.clip(h, 0, 1)], 1); v /= np.linalg.norm(v, axis=1, keepdims=True)
            a = A + [0, -0.0003, 0.0004]; P = np.vstack([a, a + v * L[:, None]]); T = [[i, i + 1, n + i + 1] for i in range(n - 1)] + [[i, n + i + 1, n + i] for i in range(n - 1)]
            B, W = osso(s.ch, "Head", len(P))
            out.append(Malha(P, np.tile([0, 0.3, 0.95], (len(P), 1)), B, W, np.full((len(P), 3), 30.0) * [1.15, 0.85, 0.75], np.zeros((len(P), 2)), np.zeros(len(P), int), np.array(T), np.full(len(T), F_TWO)))
        if aberto:
            return Malha.junta(out)
        for c, r in s.cb.olhos:
            fora = 1 if c[0] > 0 else -1; hs = np.linspace(-0.92, 0.92, 8); A, Bp = [], []
            for h in hs:
                e = h * fora                                                   # > 0: canto de fora
                va = (0.40 if s.fem else 0.36) * np.cos(h * 1.45) + 0.05 * e if aberto else -0.2 * np.cos(h)
                d = np.array([np.sin(h) * np.cos(va), np.sin(va), np.cos(h) * np.cos(va)])
                k = (0.55 + 0.45 * np.cos(h * 1.2)) * (1.0 + 0.35 * max(0, e))
                L = r * ((0.30 if s.fem else 0.15) if aberto else (0.24 if s.fem else 0.13)) * k
                v = d * 0.9 + (np.array([0.35 * h, 0.55, 0]) if aberto else np.array([0.25 * h, -0.5, 0.2])); v /= np.linalg.norm(v)
                p = c + d * r * (1.035 if aberto else 1.085); A.append(p); Bp.append(p + v * L)
            P = np.array(A + Bp); n = len(hs); T = [[i, i + 1, n + i + 1] for i in range(n - 1)] + [[i, n + i + 1, n + i] for i in range(n - 1)]
            B, W = osso(s.ch, "Head", len(P))
            out.append(Malha(P, np.tile([0, 0.3, 0.95], (len(P), 1)), B, W, np.full((len(P), 3), 30.0) * [1.15, 0.85, 0.75], np.zeros((len(P), 2)), np.zeros(len(P), int), np.array(T), np.full(len(T), F_TWO)))
        return Malha.junta(out)

    def cabeca(s, lod):
        if lod == 0:
            return Malha.junta([s.rosto(0), s.sobrancelhas(8), olhos(s.cb)])
        q = s.sobrancelhas(4); q.F = np.full(len(q.T), F_HAIR | F_TWO); q.UV[:] = 0
        return Malha.junta([s.rosto(1), q])

    def palpebras(s):
        """olho fechado, na cor da pele em volta do olho (mais escura que a do resto do rosto)"""
        P, N, B, W, T, C = solto(s.cb, ["lids"]); m = s.m0; q = np.clip((m.UV * cm.AT).astype(int), 0, cm.AT - 1); cor = []
        for c, r in s.cb.olhos:
            d = (m.P - c) / r; k = (np.abs(d[:, 0]) < 1.0) & (d[:, 1] > 0.45) & (d[:, 1] < 1.25) & (d[:, 2] > 0.2); cor.append(np.median(s.tex[q[k, 1], q[k, 0]], 0))
        cor = np.mean(cor, 0) / 128.0; print("palpebra", cor.round(2))
        cor = np.minimum(cor, 0.9) * ([0.80, 0.72, 0.72] if s.fem else [0.83, 0.75, 0.74]); N = N * 0.35 + [0, -0.05, 0.85]; N /= np.linalg.norm(N, axis=1, keepdims=True)
        a = Malha(P, N, B, W, np.tile(TOM * cor, (len(P), 1)), ponto(cm.R_LISO, np.full(len(P), 0.5), np.full(len(P), 0.5)), np.zeros(len(P), int), T, np.full(len(T), F_SKIN | F_CAB))
        return Malha.junta([a, s.cilios(False)])

    def simples(s, tag):
        P, N, B, W, T, C = solto(s.cb, tag)
        if tag == ["mouth"]:                                                    # acompanha os cantos dos labios e fica um pouco mais para dentro
            sy = bh.jaw_info(s.ch)["sy"]; P = P * [1.14, 1, 1]; P = s.canto(P); P[:, 2] -= 0.0018 + 0.0035 * np.clip((sy - 0.004 - P[:, 1]) / 0.004, 0, 1)
            for i in range(len(P)):                                             # nunca na frente da pele ja reduzida (com folga para os lados)
                z = min(s.zface(P[i, 0] + a, P[i, 1] + b) or 9 for a, b in ((0, 0), (0.002, 0), (-0.002, 0), (0, 0.002), (0, -0.002)))
                P[i, 2] = min(P[i, 2], z - 0.0022)
        m = Malha(P, N, B, W, C, ponto(cm.R_LISO, np.full(len(P), 0.5), np.full(len(P), 0.5)), np.zeros(len(P), int), T, np.full(len(T), F_CAB))
        if tag != ["mouth"]:
            return m
        # tira escura atras dos labios, mais larga que a boca: fecha as frestas dos cantos
        ji = bh.jaw_info(s.ch); X = np.linspace(-1.55, 1.55, 9) * ji["hw"]; P = s.canto(np.array([(x, ji["sy"] + dy, s.cb.olhos[0][0][2] + 0.02) for x in X for dy in (0.0075, -0.0065)]))
        for q in P:
            q[2] = min(s.zface(q[0] + a, q[1] + b) or 9 for a, b in ((0, 0), (0.003, 0), (-0.003, 0), (0, 0.003), (0, -0.003))) - 0.0050
        T = np.array([t for i in range(8) for t in ((2 * i, 2 * i + 1, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 2))]); B, W = osso(s.ch, "Head", len(P))
        return Malha.junta([m, Malha(P, np.tile([0.0, 0.0, 1.0], (len(P), 1)), B, W, np.tile([64.0, 30.0, 24.0], (len(P), 1)), ponto(cm.R_LISO, np.full(len(P), 0.5), np.full(len(P), 0.5)), np.zeros(len(P), int), T, np.full(len(T), F_CAB | F_TWO))])


def de_longe(p, m):
    """versao sem textura: o tom da folha dos fios passa para os vertices"""
    import cabelo_fios as fi
    if not hasattr(de_longe, "borr"):
        import cv2
        C, A = fi.pinta(ESTILO); f = lambda x: cv2.GaussianBlur(x.astype(np.float32), (0, 0), 5.0); de_longe.borr = f(C * A) / np.maximum(f(A), 1e-3)
    q = np.clip((m.UV * cm.AT).astype(int), 0, cm.AT - 1)
    return Malha(m.P, m.N, m.B, m.W, np.clip(m.C * de_longe.borr[q[:, 1], q[:, 0]][:, None] / 128.0, 0, 255), np.zeros((len(m.P), 2)), m.L, m.T, m.F & ~F_CAB)


# ---------------------------------------------------------------- saida em C
def carr(nome, tipo, v, por=24, fmt="%d", alinha=False):
    v = [fmt % x for x in np.asarray(v).ravel()]
    return "static const %s %s[%d]%s = {\n%s\n};" % (tipo, nome, len(v), " __attribute__((aligned(64)))" if alinha else "",
                                                    ",\n".join(",".join(v[i:i + por]) for i in range(0, len(v), por)))


def malha_c(out, nome, m, rig="0", rosto=1):
    """devolve o inicializador de SkinMesh. rig: so cabelos e barbas de perto (src/pelo.h); rosto: o que ela acompanha no editor (src/rosto.h)"""
    if m is None or not len(m.T):
        return "{ 0 }"
    n = nome; w = np.clip(np.round(m.W[:, 0] * 255), 0, 255).astype(int); raiz = bool((m.L > 0).any()); uv = bool((m.F & F_CAB).any()); reg = bool(np.any(m.R))
    for c, ty, v, por, f in (("pos", "float", m.P, 12, "%.5ff"), ("nrm", "signed char", np.clip(np.round(m.N * 127), -127, 127).astype(int), 24, "%d"),
                             ("wb", "unsigned char", m.B, 24, "%d"), ("ww", "unsigned char", w, 24, "%d"), ("tri", "unsigned short", m.T, 24, "%d"),
                             ("flg", "unsigned char", m.F, 32, "%d"), ("vcol", "unsigned char", np.clip(np.round(m.C), 0, 255).astype(int), 24, "%d")):
        out.append(carr(n + "_" + c, ty, v, por, f))
    if uv:
        out.append(carr(n + "_uv", "unsigned short", np.clip(np.round(m.UV * 32768), 0, 32768).astype(int), 24))
    if raiz:
        out.append(carr(n + "_raiz", "unsigned char", m.L, 32))
    if reg:
        out.append(carr(n + "_reg", "unsigned char", m.R, 48))
    return "{ %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri, 0, %s_flg, %s, 0, 0, 0, 0, 0, 0, 0, 0, 0, %s_vcol, %s, %s, %s, %d }" % (
        (len(m.P), len(m.T)) + (n,) * 6 + (n + "_reg" if reg else "0", n) + (n + "_uv" if uv else "0", n + "_raiz" if raiz else "0", rig, rosto))


def rig_c(out, nome, p, m, teto=-0.075):
    """cadeias de nos de um cabelo ou barba (src/pelo.h): posicao, plano que o no nao atravessa (corpo ou cabeca), mola e amortecimento de
    cada no, e a direcao de cada trecho na pose de ligacao"""
    if not m.cad:
        return "&pelo_parado"
    cr = p.cr; kd, V, N = cr.corpo(teto); no, tr, pb, pw, ca = [], [], [], [], []; lf = lambda v: "{ " + ", ".join("%.5ff" % x for x in v) + " }"
    for c in m.cad:
        L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(c.Q, axis=0), axis=1))]; ini, t0 = len(no), len(tr); lado = []
        for i, q in enumerate(c.Q):
            v = q - cr.c; r = np.linalg.norm(v); n = v / r; osso = 0; f = r - cr.raio(n) if n[1] > -0.80 else 9.0; S = q - n * f; teto_ = 0.020
            if q[1] < cr.ey - 0.105:                                            # do queixo para baixo: o corpo
                d, k = kd.query(q, k=4); w = 1 / (d + 1e-3); w /= w.sum(); S = (V[k] * w[:, None]).sum(0); n = (N[k] * w[:, None]).sum(0); n /= np.linalg.norm(n); osso = 2; f = (q - S) @ n; teto_ = 0.055
            d = n @ S + (min(f * 0.88, teto_) if f > 0 else f - 0.002); k = c.forca * 9.8 / max(L[i], 0.05)
            no.append("{ %s, %s, %.5ff, %.2ff, %.2ff }" % (lf(q), lf(n), d, k, 3 * c.amort * np.sqrt(k))); pb.append(osso); pw.append(int(round(c.peito[i] * 255))); lado.append(n)
        for i in range(c.n):
            d = c.Q[i + 1] - c.Q[i]; d /= np.linalg.norm(d); e = np.cross(lado[i + 1], d); e = e / np.linalg.norm(e) if np.linalg.norm(e) > 0.1 else np.cross(d, [0, 0, 1.0]); e /= np.linalg.norm(e); tr.append((*d, *e, *np.cross(d, e)))
        ca.append("{ %d, %d, %d, %d, %.2ff }" % (ini, c.n + 1, t0, c.osso, c.vento))
    out.append("static const PeloNo %s_no[%d] = {\n%s\n};" % (nome, len(no), ",\n".join(no))); out.append("static const float %s_tr[%d][9] = {\n%s\n};" % (nome, len(tr), ",\n".join(lf(x) for x in tr)))
    out.append(carr(nome + "_pb", "unsigned char", pb)); out.append(carr(nome + "_pw", "unsigned char", pw)); out.append("static const PeloCadeia %s_ca[%d] = { %s };" % (nome, len(ca), ", ".join(ca)))
    out.append("static const PeloRig %s = { %d, %d, %d, %s_ca, %s_no, %s_tr, %s_pb, %s_pw };" % (nome, len(ca), len(no), len(tr), nome, nome, nome, nome, nome)); rig_c.maior = max(getattr(rig_c, "maior", 0), len(no)); rig_c.trechos = max(getattr(rig_c, "trechos", 0), len(tr))
    return "&" + nome


def bloco_gs(idx, pal, img, m=None):
    """mesmo formato das roupas (build_clothes.bloco_gs): imagem, mipmaps e paleta com lugar para as tags do GS. m: mipmaps prontos (paleta RGBA)"""
    k = np.arange(256); c = np.zeros((256, 4), np.uint8); p4 = pal.astype(np.uint8) if m is not None else np.c_[pal.astype(np.uint8), np.full(256, 0x80, np.uint8)]
    m = assar.mips(img, pal) if m is None else m; c[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] = p4
    z = np.zeros(CAB, np.uint8)
    return np.concatenate([z, idx.ravel(), z, m[0].ravel(), z, m[1].ravel(), z, m[2].ravel(), z, c.ravel(), np.zeros(32, np.uint8)])


def textura_c(out, nome, tex):
    idx, pal = assar.palette(np.clip(tex, 0, 255), np.ones((cm.AT, cm.AT), bool))
    gs = bloco_gs(idx, pal, tex); v = pal.astype(int); v = v[:, 0] | v[:, 1] << 8 | v[:, 2] << 16 | 0x80 << 24
    out.append(carr(nome + "_pal", "unsigned int", v, 8, "0x%08x"))
    out.append(carr(nome + "_gs", "unsigned char", gs, 64, alinha=True).replace("static const unsigned char", "static unsigned char", 1))
    o1 = CAB + 65536 + CAB; o2 = o1 + 16384 + CAB; o3 = o2 + 4096 + CAB
    return "{ 256, 256, %s_gs + %d, %s_pal, { %s_gs + %d, %s_gs + %d, %s_gs + %d }, 560.0f, %s_gs }" % (nome, CAB, nome, nome, o1, nome, o2, nome, o3, nome)


ESTILO = "fino"                                      # jeito de pintar os fios (cabelo_fios.ESTILOS)


def folha_c(out, nome):
    """a folha dos fios, com o alfa na paleta"""
    import cabelo_fios as fi
    pal, idx = fi.paleta(fi.niveis(*fi.pinta(ESTILO))); gs = bloco_gs(idx[0], pal, None, idx[1:]); v = pal[:, 0] | pal[:, 1] << 8 | pal[:, 2] << 16 | pal[:, 3] << 24
    out.append(carr(nome + "_pal", "unsigned int", v, 8, "0x%08x")); out.append(carr(nome + "_gs", "unsigned char", gs, 64, alinha=True).replace("static const unsigned char", "static unsigned char", 1))
    o1 = CAB + 65536 + CAB; o2 = o1 + 16384 + CAB; o3 = o2 + 4096 + CAB
    return "{ 256, 256, %s_gs + %d, %s_pal, { %s_gs + %d, %s_gs + %d, %s_gs + %d }, 520.0f, %s_gs }" % (nome, CAB, nome, nome, o1, nome, o2, nome, o3, nome)


def penteado(p, i, fn, longe=False):
    import cabelos as cb
    q = cb.Monta(p.cr, 7 + i, longe); fn(q); m = q.malha()
    return de_longe(p, m) if longe else m


def barba(p, i, fn, longe=False):
    import cabelos as cb
    q = cb.Monta(p.cr, 3 + i, longe, p.qx); fn(q, p.qx); m = q.malha("barba", p.qx)
    return de_longe(p, m) if longe else m


def pessoas():
    import cabelos as cb
    out = []
    for base in (bh.MALE, bh.FEMALE):
        p = Pessoa(base); p.textura(); p.m0 = p.cabeca(0); p.m1 = p.cabeca(1); p.cr = cb.Cranio(p); p.qx = None if p.fem else cb.Queixo(p); out.append(p)
    return out


def cabelos(ps):
    """src/cabelo_data.c: folha dos fios, cabelos e barbas"""
    import cabelos as cb
    out, cabelo = [], []; soma = 0

    def poe(nome, p, m, longe=False, teto=-0.075, rosto=3):
        nonlocal soma
        n, t = len(m.P), len(m.T); soma += n * (12 + 3 + 2 + 1 + 3 + (0 if longe else 4)) + t * 7
        return malha_c(out, nome, m, "0" if longe else rig_c(out, nome + "_rig", p, m, teto), rosto)
    for p, x in zip(ps, "mf"):
        L = []
        for i, (nome, fn, couro) in enumerate(cb.CABELOS[p.fem]):
            if fn is None:
                L.append("{ { 0 }, { 0 } }"); continue
            a, b = penteado(p, i, fn), penteado(p, i, fn, True); L.append("{ %s,\n      %s }" % (poe("pelo_%s%d_0" % (x, i), p, a), poe("pelo_%s%d_1" % (x, i), p, b, True)))
            print("%s %-20s %4d %4d  cadeias %d, trechos %d" % (x, nome, len(a.T), len(b.T), len(a.cad), sum(c.n for c in a.cad)))
        a, b = penteado(p, 99, cb.preso), penteado(p, 99, cb.preso, True); L.append("{ %s,\n      %s }" % (poe("pelo_%s_capuz_0" % x, p, a), poe("pelo_%s_capuz_1" % x, p, b, True)))
        a, b = penteado(p, 98, cb.sob_gorro), penteado(p, 98, cb.sob_gorro, True); L.append("{ %s,\n      %s }" % (poe("pelo_%s_gorro_0" % x, p, a), poe("pelo_%s_gorro_1" % x, p, b, True)))
        cabelo.append("{\n    " + ",\n    ".join(L) + " }")
    p = ps[0]; L = ["{ { 0 }, { 0 } }"]
    for i, (nome, fn, tinta) in enumerate(cb.BARBAS):
        if fn is None:
            L.append("{ { 0 }, { 0 } }"); continue
        a, b = barba(p, i, fn), barba(p, i, fn, True); L.append("{ %s,\n      %s }" % (poe("barba_%d_0" % i, p, a, False, cb.PEITO, 2), poe("barba_%d_1" % i, p, b, True, rosto=2))); print("b %-20s %4d %4d  cadeias %d, trechos %d" % (nome, len(a.T), len(b.T), len(a.cad), sum(c.n for c in a.cad)))
    f = lambda v: "{ " + ", ".join("%.2ff" % x for x in v) + " }"
    q = lambda v: "{ " + ", ".join('"%s"' % x for x in v) + " }"
    tex = folha_c(out, "fios")
    with open(os.path.join(RAIZ, "src/cabelo_data.c"), "w") as g:
        g.write("/* Gerado por tools/build_cabecas.py - nao editar.\n   Cabelos e barbas (malhas de tools/cabelos.py, folha dos fios de tools/cabelo_fios.py), feitos para o jogo. */\n#include \"cabeca.h\"\n\n")
        g.write("static const PeloRig pelo_parado = { 0, 0, 0, 0, 0, 0, 0, 0 };\n" + "\n".join(out) + "\n\n")
        g.write("const SkinMesh cabelo_malha[2][N_CABELO + 2][2] = {\n    %s };\n" % ",\n    ".join(cabelo))
        g.write("const SkinMesh barba_malha[N_BARBA][2] = {\n    %s };\n" % ",\n    ".join(L))
        g.write("const float cabelo_couro[2][N_CABELO] = { %s };\n" % ",\n    ".join(f([c for _, _, c in cb.CABELOS[k]]) for k in (0, 1)))
        g.write("const float barba_tinta[N_BARBA] = %s;\n" % f([0.0] + [c for _, _, c in cb.BARBAS]))
        g.write("const char *const cabelo_nome[2][N_CABELO] = { %s };\n" % ",\n    ".join(q([n for n, _, _ in cb.CABELOS[k]]) for k in (0, 1)))
        g.write("const char *const barba_nome[N_BARBA] = %s;\n" % q(["SEM BARBA"] + [n for n, _, _ in cb.BARBAS]))
        g.write("const TexImage cabelo_tex =\n    %s;\n" % tex)
    print("cabelos: %d KB; maior rig: %d nos, %d trechos" % (soma // 1024, rig_c.maior, rig_c.trechos)); return len(cb.CABELOS[0]), len(cb.BARBAS) + 1


def main(ps=None):
    ps = ps or pessoas(); out, cab, cil, pal, boc, tex = [], [], [], [], [], []; soma = 0; nc, nb = cabelos(ps)

    def poe(nome, m):
        nonlocal soma
        n, t = len(m.P), len(m.T); soma += n * (12 + 3 + 2 + 1 + 3) + t * 7 + (n * 4 if (m.F & F_CAB).any() else 0) + (n if (m.L > 0).any() else 0)
        return malha_c(out, nome, m)
    for p, x in zip(ps, "mf"):
        cab.append("{ %s,\n      %s }" % (poe("cab_%s0" % x, p.m0), poe("cab_%s1" % x, p.m1)))
        cil.append(poe("cil_" + x, p.cilios())); pal.append(poe("pal_" + x, p.palpebras())); boc.append(poe("boca_" + x, p.simples(["mouth"]))); tex.append(textura_c(out, "tex_" + x, p.tex))
    with open(os.path.join(RAIZ, "src/cabeca_data.c"), "w") as g:
        g.write("/* Gerado por tools/build_cabecas.py - nao editar.\n   Rostos: Quaternius (CC0), com texturas feitas para o jogo. */\n#include \"cabeca.h\"\n\n")
        g.write("\n".join(out) + "\n\n")
        g.write("const SkinMesh cabeca_malha[2][2] = {\n    %s };\n" % ",\n    ".join(cab))
        for n, v in (("cilios", cil), ("palpebras", pal), ("boca", boc)):
            g.write("const SkinMesh cabeca_%s[2] = {\n    %s };\n" % (n, ",\n    ".join(v)))
        g.write("const TexImage cabeca_tex[2] = {\n    %s };\n" % ",\n    ".join(tex))
    with open(os.path.join(RAIZ, "src/cabeca.h"), "w") as g:
        g.write("""/* Cabecas, cabelos e barbas (gerado por tools/build_cabecas.py - nao editar).
   A imagem de cada cabeca (256x256) tem o rosto e os olhos; a dos cabelos e das barbas e uma so para todos (cabelo_tex: fios com alfa).
   Pele, cabelo e iris saem neutros e o jogo tinge por vertice com SkinLook (skin.c). As malhas de longe nao usam as imagens.
   ntris 0 = estilo sem malha (careca, raspado, por fazer) */
#ifndef CABECA_H
#define CABECA_H

#include "skin.h"
#include "pelo.h"
#include "tex.h"

#define N_CABELO %d
#define N_BARBA %d

extern const TexImage cabeca_tex[2];                          /* homem, mulher */
extern const TexImage cabelo_tex;                             /* folha dos fios */
extern const SkinMesh cabeca_malha[2][2];                     /* [homem, mulher][perto, longe] */
extern const SkinMesh cabeca_cilios[2], cabeca_palpebras[2], cabeca_boca[2];
extern const SkinMesh cabelo_malha[2][N_CABELO + 2][2], barba_malha[N_BARBA][2];      /* cabelo_malha[][N_CABELO]: rente, debaixo do capuz; [N_CABELO + 1]: comprido, debaixo do gorro */
extern const float cabelo_couro[2][N_CABELO], barba_tinta[N_BARBA];      /* SkinLook.couro e .barba de cada estilo */
extern const char *const cabelo_nome[2][N_CABELO], *const barba_nome[N_BARBA];

#endif
""" % (nc, nb))
    print("malhas: %d KB; texturas: %d KB" % (soma // 1024, 2 * (65536 + 16384 + 4096 + 1024 + 1024 + 512) // 1024))


if __name__ == "__main__":
    main()
