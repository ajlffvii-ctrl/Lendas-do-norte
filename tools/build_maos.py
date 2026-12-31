#!/usr/bin/env python3
"""Maos do heroi, dos moradores e dos bandidos: uma malha leve desenhada para dobrar.

A reducao automatica de triangulos deixava os dedos em ponta e os aneis fora das juntas. Aqui cada dedo e um tubo com um anel de vertices
em cada junta, medido na malha original (Universal Base Characters, de Quaternius, CC0) com raios que saem do meio do dedo; o dorso e a
palma sao aneis que ligam o pulso a raiz dos dedos.
  nivel 0: 6 lados por dedo e 3 juntas (heroi);  nivel 1: 4 lados e 2 juntas (moradores de perto).
Entra em src/outfit_data.c e outfit_data_f.c no lugar das maos (e das luvas de aco) de cada roupa, e em src/base_data.c com a textura do corpo.
Rodar depois de build_clothes.py, refaz_niveis.py, patch_pulsos.py e build_base.py; rodar de novo nao muda nada. Uso: python3 build_maos.py [dir_src]"""
import os
import sys

import numpy as np
from scipy.spatial import cKDTree

import garment as gm

FS = ("index", "middle", "ring", "pinky")
OSSO = dict(hand=10, index=(11, 12, 13), middle=(15, 16, 17), pinky=(19, 20, 21), ring=(23, 24, 25), thumb=(27, 28, 29), antebraco=9)      # mao esquerda; direita = + 24
FUNDO, RAIO = 0.060, dict(m=0.0265, f=0.0235)                # anel dentro da manga (patch_pulsos.py)
MEIO = 0.5
Y = np.array([0, 1.0, 0]); Z = np.array([0, 0, 1.0]); X = np.array([1.0, 0, 0])


def un(v):
    v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


class Corpo:
    """a mao esquerda da malha original, na pose de bind (palma para baixo, dedos em +x, polegar para +z)"""

    def __init__(self, key):
        B = self.B = gm.Posed(key); self.key = key; self.J = {n: np.asarray(B.sk.J[i], float) for n, i in B.idx.items()}
        x0 = self.J["hand_l"][0] - 0.12; P = B.wP; T = B.wT[(P[B.wT][:, :, 0] > x0).all(1)]
        W = np.zeros((len(P), len(B.sk.names))); np.add.at(W, (np.repeat(np.arange(len(P)), 4), B.wJ.ravel()), B.wW.ravel()); W /= W.sum(1, keepdims=True)
        for k, (b, _) in enumerate(zip(B.sk.names, B.sk.names)):             # as pontas nao tem animacao: seguem o osso de tras
            if "_04_leaf_" in b:
                W[:, B.idx[b.replace("_04_leaf_", "_03_")]] += W[:, k]; W[:, k] = 0
        self.W = W; self.P, self.T = P, T; self.A = P[T[:, 0]]; self.e1 = P[T[:, 1]] - self.A; self.e2 = P[T[:, 2]] - self.A; self.fn = un(np.cross(self.e1, self.e2))

    def j(self, f, k):
        return self.J["%s_%s_l" % (f, ("01", "02", "03", "04_leaf")[k])]

    def raio(self, o, D, maior=False):
        """distancia de o ate a pele em cada direcao (inf = nada)"""
        D = np.atleast_2d(D); o = np.broadcast_to(o, D.shape); s = np.full(len(D), np.inf)
        for i, (p, d) in enumerate(zip(o, D)):
            h = np.cross(d, self.e2); a = (self.e1 * h).sum(1); a = np.where(np.abs(a) < 1e-14, 1e-14, a); q = p - self.A; u = (q * h).sum(1) / a
            c = np.cross(q, self.e1); v = (c @ d) / a; t = (self.e2 * c).sum(1) / a; k = (u >= -1e-7) & (v >= -1e-7) & (u + v <= 1 + 1e-7) & (t > 1e-6)
            if k.any():
                s[i] = t[k].max() if maior else t[k].min()
        return s

    def secao(self, o, e, cima, ang, cresce=True, lim=0.0165):
        """n pontos do contorno do dedo no plano perpendicular a e, nos angulos ang (0 = cima, + = para z). O poligono tem a area do contorno"""
        e = un(e); u = un(cima - e * (cima @ e)); s = un(np.cross(u, e)) if (np.cross(u, e) @ Z) > 0 else un(np.cross(e, u))
        an = np.arange(36) / 36 * 2 * np.pi; D = np.cos(an)[:, None] * u + np.sin(an)[:, None] * s; o = np.array(o, float)
        for _ in range(4):
            r = np.minimum(self.raio(o, D), lim); V = D * r[:, None]; a = r * np.roll(r, -1); o = o + ((V + np.roll(V, -1, 0)) * a[:, None]).sum(0) / (3 * a.sum())
        r = np.minimum(self.raio(o, D), lim); area = 0.5 * np.sin(2 * np.pi / 36) * (r * np.roll(r, -1)).sum(); ang = np.radians(ang)
        d = np.cos(ang)[:, None] * u + np.sin(ang)[:, None] * s; q = np.minimum(self.raio(o, d), lim); g = np.append(ang[1:], ang[0] + 2 * np.pi) - ang
        k = np.sqrt(area / (0.5 * (q * np.roll(q, -1) * np.sin(g)).sum())) if cresce else 1.0
        return o, o + d * (q * k)[:, None]


def dobras(M, key):
    """direcao da palma em cada junta: para onde a ponta do dedo vai quando a mao fecha (pose de punho do jogo)"""
    import build_combat as bc
    import clipc
    S = bc.pronto("W0")[2][:1]; d = {}
    for f in FS + ("thumb",):
        for k in range(1, 3):
            a, b = (S[0, OSSO[f][i], :3, :3] for i in (k - 1, k)); R = a.T @ b; e = un(M.j(f, k + 1) - M.j(f, k)); m = R @ e - e; m = m - e * (m @ e); d[f, k] = un(m) if np.linalg.norm(m) > 0.05 else None
    return d


class Malha:
    def __init__(self):
        self.P, self.w, self.T = [], [], []

    def v(self, p, a, b=None, k=1.0):
        """vertice: posicao, osso, segundo osso e o peso do primeiro"""
        self.P.append(np.asarray(p, float)); self.w.append((a, a if b is None else b, 1.0 if b is None else float(k))); return len(self.P) - 1

    def faixa(self, a, b):
        """triangulos entre duas fileiras de vertices (de tamanhos diferentes), sempre pela diagonal menor"""
        q = self.P

        def liga(a, b):
            i = j = 0; T = []; custo = 0.0
            while i < len(a) - 1 or j < len(b) - 1:
                da = np.linalg.norm(q[a[i + 1]] - q[b[j]]) if i < len(a) - 1 else 9; db = np.linalg.norm(q[a[i]] - q[b[j + 1]]) if j < len(b) - 1 else 9
                if da * (1 + 0.35 * (i + 1) / len(a)) <= db * (1 + 0.35 * (j + 1) / len(b)):
                    T.append((a[i], a[i + 1], b[j])); i += 1; custo += da
                else:
                    T.append((a[i], b[j + 1], b[j])); j += 1; custo += db
            return custo, T
        self.T += liga(a, b)[1]

    def emenda(self, M, a, b):
        """dois lacos (a boca na palma e a raiz do polegar): de todos os jeitos de ligar os dois, o que fica mais perto da pele original e do lado certo"""
        from itertools import combinations
        from geo import BVH
        q = self.P; nw = lambda l: sum(np.cross(q[l[i]], q[l[(i + 1) % len(l)]]) for i in range(len(l))); d = np.mean([q[i] for i in b], 0) - np.mean([q[i] for i in a], 0)
        if (nw(a) @ d) * (nw(b) @ d) < 0:
            b = b[::-1]
        if nw(a) @ d < 0:
            a, b = a[::-1], b[::-1]
        n, k = len(a), len(b); jeitos = []
        for g in range(k):
            c = b[g:] + b[:g] + [b[g]]; e = a + [a[0]]
            for passos in combinations(range(n + k), n):
                i = j = 0; T = []; p = set(passos)
                for x in range(n + k):
                    if x in p:
                        T.append((e[i], e[i + 1], c[j])); i += 1
                    else:
                        T.append((e[i], c[j + 1], c[j])); j += 1
                jeitos.append(T)
        T = np.array(jeitos); Q = np.array(q); V = Q[T]; N = np.cross(V[:, :, 1] - V[:, :, 0], V[:, :, 2] - V[:, :, 0]); ar = np.linalg.norm(N, axis=2) / 2; bv = BVH(M.P, M.T); custo = 0
        for pb in ((1 / 3, 1 / 3, 1 / 3), (0.5, 0.5, 0), (0, 0.5, 0.5), (0.5, 0, 0.5)):
            tri, _, dist = bv.closest((V * np.array(pb)[None, None, :, None]).sum(2).reshape(-1, 3)); custo = custo + (ar * (dist.reshape(ar.shape) / 0.003) ** 2).sum(1)
            if pb[2] == 1 / 3:
                custo = custo + 40 * (ar * ((N / np.maximum(2 * ar, 1e-12)[..., None] * M.fn[tri].reshape(N.shape)).sum(2) < 0.0)).sum(1)
        for i in np.argsort(custo):
            e = [frozenset((t[k], t[(k + 1) % 3])) for t in jeitos[i] for k in range(3)]
            if max(e.count(x) for x in e) == 2:
                self.T += jeitos[i]; return

    def tubo(self, a, b):
        n = len(a)
        for i in range(n):
            j = (i + 1) % n; q = self.P
            if np.linalg.norm(q[a[i]] - q[b[j]]) <= np.linalg.norm(q[a[j]] - q[b[i]]):
                self.T += [(a[i], a[j], b[j]), (a[i], b[j], b[i])]
            else:
                self.T += [(a[i], a[j], b[i]), (a[j], b[j], b[i])]

    def leque(self, a, p):
        self.T += [(a[i], a[(i + 1) % len(a)], p) for i in range(len(a))]


def teia(M, a, b):
    """fundo do vao entre dois dedos vizinhos: anda da junta do meio para a palma ate os dedos se juntarem"""
    A, B = [np.array([M.j(f, k) for k in (0, 1)]) for f in (a, b)]; melhor = None
    for t in np.linspace(1.0, -0.15, 60):
        p, q = A[0] + (A[1] - A[0]) * t, B[0] + (B[1] - B[0]) * t; d = q - p; l = np.linalg.norm(d); d = d / l
        r = [M.raio(p + Y * h, d)[0] + M.raio(q + Y * h, -d)[0] for h in (-0.003, 0.0, 0.003)]; vao = l - max(r)
        if vao < 0.0006:
            break
        melhor = (p + q) / 2
    return melhor


def chao(M, x, z, cima):
    """ponto da pele em cima (dorso) ou embaixo (palma) de (x, z); num vao entre os dedos, o da borda"""
    d = -Y if cima else Y
    for _ in range(40):
        o = np.array([x, M.J["hand_l"][1], z]) - d * 0.25; r = M.raio(o, d)[0]
        if np.isfinite(r):
            return o + d * r
        x -= 0.001
    raise ValueError("sem pele em %.3f %.3f" % (x, z))


def aneis_pulso(M, m, ns, s0=0.012, meio=True):
    """aneis do pulso: na mao, na dobra e la dentro da manga (este preso so ao antebraco). Comeca do lado do polegar e passa por cima"""
    J = M.J["hand_l"]; e = un(J - M.J["lowerarm_l"]); an = np.arange(ns) / ns * 2 * np.pi; D = np.sin(an)[:, None] * Y + np.cos(an)[:, None] * Z; D = un(D - (D @ e)[:, None] * e)
    r = []
    for s, w in ((s0, 1.0),) + (((-0.020, 0.35),) if meio else ()):
        o = J + e * s
        for _ in range(4):
            q = M.raio(o, D); o = o + (D * q[:, None]).mean(0) * 0.7
        q = M.raio(o, D); esc = np.array([1.0, 1.045, 1.02, 1.045, 1.0, 1.045, 1.02, 1.045]) if ns == 8 else np.full(ns, 1.05)
        r.append([m.v(o + d * a * k, 10, 9, w) for d, a, k in zip(D, q, esc)])
    r.append([m.v(J - e * FUNDO + d * RAIO[M.key], 9) for d in D])
    return r


def mao(M, nivel, pal):
    """malha da mao esquerda. Devolve a Malha e os aneis do pulso"""
    m = Malha(); n = 6 if nivel == 0 else 4; J = M.J
    ang = np.array([30, 90, 150, 210, 270, 330]) if n == 6 else np.array([45, 135, 225, 315])      # 0 = dorso, 90 = lado do polegar
    lado = {f: J["%s_02_l" % f][2] for f in FS}; tv = [teia(M, a, b) for a, b in zip(FS, FS[1:])]
    pulso = aneis_pulso(M, m, 8 if n == 6 else 6, meio=nivel == 0)

    def anel(f, k, p, e, quanto, w):
        """w: (osso de tras, osso da frente, peso do de tras no dorso, nos lados e na palma)"""
        d = pal.get((f, max(k, 1))); cima = -d if d is not None else Y
        o, q = M.secao(p, e, cima, ang); q = o + (q - o) * quanto; r = []
        for a, x in zip(ang, q):
            c = np.cos(np.radians(a)); r.append(m.v(x, w[0], w[1], w[2] if c > 0.4 else w[4] if c < -0.4 else w[3]))
        return r

    # raiz dos dedos
    raiz = {}; base = {f: M.j(f, 0) for f in FS}
    if n == 6:
        s = [m.v(t + X * 0.001, 10) for t in tv]
        for i, f in enumerate(FS):
            b = base[f]; o1 = OSSO[f][0]; e = un(M.j(f, 1) - b); xs = ([tv[i - 1][0]] if i else []) + ([tv[i][0]] if i < 3 else []); xw = np.mean(xs)
            o, q = M.secao(M.j(f, 0) + e * 0.45 * np.linalg.norm(M.j(f, 1) - b), e, Y, ang); meia = abs(q[0][2] - q[5][2]) / 2; zc = (q[0][2] + q[5][2]) / 2
            cz = zc - e[2] / e[0] * (o[0] - b[0])                                   # meio do dedo na altura da junta
            tl, tr = (m.v(chao(M, b[0] - 0.001, cz + g * meia * 0.95, True), 10, o1, 0.80) for g in (1, -1))
            bl, br = (m.v(chao(M, max(b[0] + 0.004, xw - 0.002), cz + g * meia * 1.05, False), 10, o1, 0.45) for g in (1, -1))
            if i == 0 or i == 3:
                g = 1 if i == 0 else -1; c = np.array([xw - 0.002, b[1] - 0.002, cz]); fora = m.v(c + Z * g * M.raio(c, np.array([Z * g]))[0], 10, o1, 0.65)
            L = fora if i == 0 else s[i - 1]; R = fora if i == 3 else s[i]
            raiz[f] = [tl, L, bl, br, R, tr]                                        # na ordem de ang: 30, 90 (polegar), 150, 210, 270, 330
    else:
        zs = [None] * 5; tops, bots = [], []
        for i in range(5):
            f0, f1 = FS[max(i - 1, 0)], FS[min(i, 3)]; b0, b1 = base[f0], base[f1]; xj = (b0[0] + b1[0]) / 2
            if 0 < i < 4:
                p = tv[i - 1]; z = p[2]; w = [OSSO[f0][0], OSSO[f1][0]]
                tops.append(m.v(chao(M, xj, z, True) + Y * 0.0010, 10)); bots.append(m.v(chao(M, xj + 0.006, z, False), 10))
            else:
                g = 1 if i == 0 else -1; c = np.array([b0[0], b0[1], b0[2]]); l = M.raio(c, np.array([Z * g]))[0]; z = c[2] + g * l * 0.90; o1 = OSSO[f0][0]
                tops.append(m.v(chao(M, xj, z - g * 0.002, True), 10, o1, 0.75)); bots.append(m.v(chao(M, xj + 0.006, z - g * 0.002, False), 10, o1, 0.5))
        for i, f in enumerate(FS):
            raiz[f] = [tops[i], bots[i], bots[i + 1], tops[i + 1]]

    # dedos
    for f in FS:
        o1, o2, o3 = OSSO[f]; p = [M.j(f, k) for k in range(4)]; e3 = un(p[3] - p[2]); c3, _ = M.secao((p[2] + p[3]) / 2, e3, Y, ang); alc = M.raio(c3, np.array([e3]))[0] + (c3 - p[2]) @ e3
        pip = anel(f, 1, p[1], p[2] - p[0], 1.0, (o1, o2, 0.85, 0.5, 0.45)); m.tubo(raiz[f], pip); a = pip
        if n == 6:
            dip = anel(f, 2, p[2], p[3] - p[1], 1.0, (o2, o3, 0.85, 0.5, 0.45)); m.tubo(a, dip); a = dip
        q = 0.0 if n == 6 else MEIO                                    # (com um segmento so da junta do meio ate a ponta, ela gira metade da ultima junta)
        fim = anel(f, 2, p[2] + e3 * alc * (0.80 if n == 6 else 0.82), e3, 1.0, (o2, o3, q, q, q)); m.tubo(a, fim)
        m.leque(fim, m.v(c3 + e3 * (alc - (c3 - p[2]) @ e3), o2, o3, q))

    # polegar
    o1, o2, o3 = OSSO["thumb"]; p = [M.j("thumb", k) for k in range(4)]; e3 = un(p[3] - p[2]); c3, _ = M.secao((p[2] + p[3]) / 2, e3, Y, ang); alc = M.raio(c3, np.array([e3]))[0] + (c3 - p[2]) @ e3
    e1 = un(p[2] - p[0]); an = np.arange(12) / 12 * 2 * np.pi; u = un(np.cross(e1, Y)); D = np.cos(an)[:, None] * u + np.sin(an)[:, None] * np.cross(e1, u)
    for k in np.arange(0.10, 0.60, 0.04):                        # a raiz do polegar: onde ele ja saiu da palma
        o = p[1] + (p[2] - p[1]) * k; r = M.raio(o, D); o = o + (D * np.minimum(r, 0.02)[:, None]).mean(0); r = M.raio(o, D)
        if r.max() < 0.0158:
            break
    t2 = anel("thumb", 1, o, e1, 1.0, (o1, o2, 0.80 * (1 - k), 0.5 * (1 - k), 0.5 * (1 - k)))
    if n == 6:
        t3 = anel("thumb", 2, p[2], p[3] - p[1], 1.0, (o2, o3, 0.85, 0.5, 0.45)); m.tubo(t2, t3); a = t3
    else:
        a = t2
    fim = anel("thumb", 2, p[2] + e3 * alc * (0.78 if n == 6 else 0.78), e3, 1.0, (o3, o3, 1, 1, 1)); m.tubo(a, fim)
    m.leque(fim, m.v(c3 + e3 * (alc - (c3 - p[2]) @ e3), o3))

    # dorso e palma
    P1 = pulso[0]; f0, f3 = raiz["index"], raiz["pinky"]
    if n == 6:
        I, T1, T2, T3, U, B3, B2, B1 = P1; KI, KU = f0[1], f3[4]
        xm = J["hand_l"][0] * 0.46 + base["middle"][0] * 0.54; zm = [base["index"][2] + 0.002, (base["middle"][2] + base["ring"][2]) / 2, base["pinky"][2] + 0.002]
        mt = [m.v(chao(M, xm, z, True), 10) for z in zm]; mb = [m.v(chao(M, xm, z, False), 10) for z in zm]
        c = np.array([xm, J["hand_l"][1] - 0.010, zm[1]]); mu = m.v(c - Z * M.raio(c, np.array([-Z]))[0], 10)
        m.faixa([T1, T2, T3, U], mt + [mu]); m.faixa([B1, B2, B3, U], mb + [mu])
        m.faixa(mt + [mu], [KI] + [v for f in FS for v in (raiz[f][0], raiz[f][5])] + [KU]); m.faixa(mb + [mu], [KI] + [v for f in FS for v in (raiz[f][2], raiz[f][3])] + [KU])
        for i in range(3):
            a, b = raiz[FS[i]], raiz[FS[i + 1]]; m.T += [(a[5], b[0], b[1]), (a[3], b[2], b[1])]
        furo = [I, T1, mt[0], KI, mb[0], B1]
    else:
        I, T1, T2, U, B2, B1 = P1
        m.faixa([T1, T2, U], tops); m.faixa([B1, B2, U], bots); m.T.append((U, tops[4], bots[4])); furo = [I, T1, tops[0], bots[0], B1]
    i0 = len(m.T); m.emenda(M, furo, t2)
    refina(M, m, {v for a in pulso for v in a[:0]} | set(t2) | set(furo), 5 if n == 6 else 1, i0)
    for a, b in zip(pulso, pulso[1:]):
        m.tubo(a, b)
    return m, pulso


def refina(M, m, quais, quantos, i0):
    """entre a palma e o polegar: parte a aresta cujo meio esta mais longe da pele e leva o meio para ela (a curva entre o polegar e o indicador)"""
    from geo import BVH
    b = BVH(M.P, M.T)
    for _ in range(quantos):
        es = {}
        for i in range(i0, len(m.T)):
            for k in range(3):
                es.setdefault(frozenset((m.T[i][k], m.T[i][(k + 1) % 3])), []).append(i)
        es = [(tuple(e), t) for e, t in es.items() if len(t) == 2]; c = np.array([(m.P[e[0]] + m.P[e[1]]) / 2 for e, _ in es]); tri, bc_, d = b.closest(c); q = (M.P[M.T[tri]] * bc_[:, :, None]).sum(1)
        l = np.array([np.linalg.norm(m.P[e[0]] - m.P[e[1]]) for e, _ in es]); i = int(np.argmax(np.where(l > 0.018, d, 0)))
        if d[i] < 0.0015:
            break
        (x, y), ts = es[i]; w = (M.W[M.T[tri[i]]] * bc_[i][:, None]).sum(0); o = np.argsort(-w)[:2]; v = m.v(q[i], int(o[0]), int(o[1]), w[o[0]] / (w[o[0]] + w[o[1]]))
        for t in ts:
            a = m.T[t]; m.T[t] = tuple(v if z == x else z for z in a); m.T.append(tuple(v if z == y else z for z in a))


def acerta(m):
    """todos os triangulos virados para fora (vizinho por vizinho; o volume da o sinal). Devolve pontos, triangulos e normais"""
    P = np.array(m.P); T = np.array(m.T); T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])].copy()
    dono = {}
    for i, t in enumerate(T):
        for k in range(3):
            dono.setdefault(frozenset((t[k], t[(k + 1) % 3])), []).append(i)
    assert max(len(v) for v in dono.values()) == 2, [k for k, v in dono.items() if len(v) > 2]
    tem = lambda t, a, b: any(t[k] == a and t[(k + 1) % 3] == b for k in range(3)); visto = np.zeros(len(T), bool); fila = [0]; visto[0] = True
    while fila:
        i = fila.pop(); t = T[i]
        for k in range(3):
            a, b = t[k], t[(k + 1) % 3]
            for j in dono[frozenset((a, b))]:
                if j != i and not visto[j]:
                    visto[j] = True; fila.append(j)
                    if tem(T[j], a, b):
                        T[j] = T[j][::-1]
    assert visto.all()
    c = P.mean(0); vol = np.einsum("ij,ij->i", P[T[:, 0]] - c, np.cross(P[T[:, 1]] - c, P[T[:, 2]] - c)).sum()
    if vol < 0:
        T = T[:, ::-1].copy()
    N = np.zeros_like(P); a, b, c = (P[T[:, k]] for k in range(3))
    fn = un(np.cross(b - a, c - a))
    for k in range(3):                                           # normal pesada pelo angulo do canto
        u, v = un(P[T[:, (k + 1) % 3]] - P[T[:, k]]), un(P[T[:, (k + 2) % 3]] - P[T[:, k]]); np.add.at(N, T[:, k], fn * np.arccos(np.clip((u * v).sum(1), -1, 1))[:, None])
    return P, T, un(N)


# ---------------------------------------------------------------- roupas

MARCA = "/* maos refeitas por tools/build_maos.py */\n"
ROUPAS = ("hunter", "linen", "wool", "couro", "malha", "aco")
PELE, COURO = np.array([170.0, 117.0, 81.0]), np.array([78.0, 51.0, 34.0])
MEXE = [b for f in FS + ("thumb",) for b in OSSO[f]]


def cor(M, P, N, w, base):
    """sombra dos vaos entre os dedos (raios contra a mao original) e um pouco de vermelho nas pontas e nas juntas"""
    from geo import BVH
    ao = BVH(M.P, M.T).ao(P, N, 96, 0.05, 0.0025)[0]; f = 0.86 + 0.18 * np.clip(ao, 0, 1); ponta = np.array([max((k if a in (13, 17, 21, 25, 29) else 0) for a, k in ((a, k), (b, 1 - k))) for a, b, k in w])
    return base * f[:, None] * (1 + ponta[:, None] * np.array([0.03, -0.03, -0.04]))


def dos_dois_lados(P, T, N, w):
    """mao esquerda e a direita, espelhada"""
    n = len(P); s = np.array([-1.0, 1, 1]); w = np.array(w); wb = w[:, :2].astype(int); ww = np.round(w[:, 2] * 255).astype(int)
    return np.vstack([P, P * s]), np.vstack([T, T[:, ::-1] + n]), np.vstack([N, N * s]), np.vstack([wb, wb + 24]), np.r_[ww, ww]


def recua(M, P, Tp, folga=0.0045):
    """a pele que ficaria por fora da manga volta para dentro dela. Tp: triangulos do pano (k, 3, 3), so o lado esquerdo"""
    from patch_pulsos import ate_o_pano
    J = M.J["hand_l"]; e = un(J - M.J["lowerarm_l"]); K = Tp[np.abs((Tp.mean(1) - J) @ e) < 0.16]; n = 0
    for v in range(len(P)):
        D = P[v] - J; s = D @ e; R = D - s * e; r = np.linalg.norm(R)
        if s > 0.016 or s < -FUNDO - 0.001 or not len(K):
            continue
        lim = ate_o_pano(J + s * e, R / r, K[:, 0], K[:, 1], K[:, 2]) - folga
        if r > lim + 1e-4:
            P[v] = J + s * e + R / r * max(lim, 0.008); n += 1
    return n


def pedacos(P, T):
    """componentes ligados (vertices no mesmo lugar contam como um): numero do pedaco de cada triangulo"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    _, iv = np.unique(np.round(P, 5), axis=0, return_inverse=True); W = iv.ravel()[T]; e = np.vstack([W[:, [0, 1]], W[:, [1, 2]]])
    return connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(iv.max() + 1,) * 2), directed=False)[1][W[:, 0]]


def troca_roupa(t, nome, M, niveis, aco, log):
    """t: texto do outfit_data; niveis: [(P, T, N, w)] da mao esquerda para a malha do heroi e a do morador de perto"""
    import re
    from corta_pescocos import arr, poe
    c = {f: arr(t, "%s_%s" % (nome, f)) for f in ("pos", "nrm", "wb", "ww", "vcol", "uv")}
    P, N, C = (c[f].reshape(-1, 3) for f in ("pos", "nrm", "vcol")); B = c["wb"].astype(int).reshape(-1, 2); w = c["ww"].astype(int); uv = c["uv"].astype(int).reshape(-1, 2)
    linhas = re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % nome, t, re.S); cont = [tuple(int(v) for v in q.groups()) if (q := re.match(r"\s*\{ (\d+), (\d+)", l)) else (0, 0) for l in linhas.group(1).split("\n")]
    L = {}
    for l in range(3):
        x = arr(t, "%s_tri%d" % (nome, l))
        if x is not None and len(x):
            L[l] = [x.astype(int).reshape(-1, 3), arr(t, "%s_flg%d" % (nome, l)).astype(int), arr(t, "%s_reg%d" % (nome, l)).astype(int)]
    nt0 = cont[0][1]; dedo = np.isin(B, MEXE + [b + 24 for b in MEXE]).any(1); novos = []; info = []
    for l in (0, 1):
        if l not in L:
            continue
        T, F, R = L[l]; q = np.nonzero(((F & (8 | 64)) == 0) & (R == 4) if aco else (F & (8 | 64)) == 8)[0]; k = pedacos(P, T[q]); sai = q[np.isin(k, np.unique(k[dedo[T[q]].any(1)]))]
        assert len(sai) and (l or sai.max() < nt0)
        fora = np.delete(np.arange(len(T)), sai); pano = P[T[fora]]; pano = pano[pano[:, :, 0].mean(1) > 0.4]
        Pm, Tm, Nm, wm = niveis[l]; Pm = Pm + (Nm * 0.0012 if aco else 0); rec = recua(M, Pm, pano, 0.0030 if aco else 0.0045); Cm = cor(M, Pm, Nm, wm, COURO if aco else PELE); a = dos_dois_lados(Pm, Tm, Nm, wm)
        novos.append((l, sai.min(), len(sai), a, np.vstack([Cm, Cm]), F[sai[0]], R[sai[0]])); info.append("%d -> %d triangulos (%d recuados)" % (len(sai), len(a[1]), rec)); L[l] = [T[fora], F[fora], R[fora]]
    nt0 -= novos[0][2]
    # vertices que sobraram, na ordem de antes: primeiro os do heroi sem capuz
    usa = np.zeros(len(P), int)
    for l in L:
        usa[L[l][0].ravel()] = 1
    usa[L[0][0][:nt0].ravel()] = 2; ordem = [np.nonzero(usa == 2)[0], np.nonzero(usa == 1)[0]]; r = np.full(len(P), -1); nA = len(novos[0][3][0])
    r[ordem[0]] = np.arange(len(ordem[0])); r[ordem[1]] = np.arange(len(ordem[1])) + len(ordem[0]) + nA; ini = [len(ordem[0]), len(ordem[0]) + nA + len(ordem[1])]
    junta = lambda X, i: np.concatenate([X[ordem[0]], novos[0][i], X[ordem[1]]] + ([novos[1][i]] if len(novos) > 1 else []))
    for i, (l, onde, _, a, cm, f, g) in enumerate(novos):
        novos[i] = {0: a[0], 1: np.round(a[2] * 127), 2: a[3], 3: a[4], 4: np.clip(np.round(cm), 0, 255), 5: np.zeros((len(a[0]), 2)), "T": a[1] + ini[i], "l": l, "onde": onde, "f": f, "g": g}
    for q in L:
        L[q][0] = r[L[q][0]]
    for x in novos:
        q = L[x["l"]]; i = x["onde"]; n = len(x["T"]); q[0] = np.insert(q[0], i, x["T"], 0); q[1] = np.insert(q[1], i, np.full(n, x["f"])); q[2] = np.insert(q[2], i, np.full(n, x["g"]))
    nt0 += len(novos[0]["T"]); nv0 = ini[0] + nA; saida = [junta(X, i) for i, X in enumerate((P, N, B, w, C, uv))]; nv = len(saida[0])
    for q in L:
        assert L[q][0].min() >= 0 and L[q][0].max() < nv
    assert L[0][0][:nt0].max() < nv0
    for f, X in zip(("pos", "nrm", "wb", "ww", "vcol", "uv"), saida):
        t = poe(t, "%s_%s" % (nome, f), X, 12 if f == "pos" else 24, "%.5ff" if f == "pos" else "%d")
    for q in L:
        t = poe(t, "%s_tri%d" % (nome, q), L[q][0]); t = poe(t, "%s_flg%d" % (nome, q), L[q][1], 48); t = poe(t, "%s_reg%d" % (nome, q), L[q][2], 48)
    qt = [(nv0, nt0)] + [(nv, len(L[q][0])) if q in L else (0, 0) for q in (1, 2)] + [(nv, len(L[0][0]))]; novas = []
    for i, linha in enumerate(re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % nome, t, re.S).group(1).split("\n")):
        novas.append(re.sub(r"^(\s*\{ )\d+, \d+", lambda m: "%s%d, %d" % (m.group(1), *qt[i]), linha) if cont[i][1] else linha)
    m = re.search(r"(const SkinMesh %s\[4\] = \{\n)(.*?)(\n\};)" % nome, t, re.S); t = t[:m.start(2)] + "\n".join(novas) + t[m.end(2):]
    log("  %-12s %s; %d -> %d vertices" % (nome, "; ".join(info), len(P), nv)); return t


# ---------------------------------------------------------------- corpo da roupa de baixo (com textura)

def troca_corpo(t, key, M, nv, log):
    """src/base_data.c: a mao nova no lugar da antiga, com a mesma textura (ilhas do dorso e da palma) e presa na borda do antebraco"""
    import build_clothes as bc
    import cabeca_malha as cm
    from corta_pescocos import arr, poe
    from geo import BVH
    nome = "ob_" + key; c = {f: arr(t, "%s_%s" % (nome, f)) for f in ("pos", "nrm", "wb", "ww", "vcol", "uv", "tri", "flg", "reg", "mus")}
    P, N, C = (c[f].reshape(-1, 3) for f in ("pos", "nrm", "vcol")); B = c["wb"].astype(int).reshape(-1, 2); w = c["ww"].astype(int); uv = c["uv"].reshape(-1, 2) / 32768.0; mus = c["mus"].reshape(-1, 6)
    T, F, R = c["tri"].astype(int).reshape(-1, 3), c["flg"].astype(int), c["reg"].astype(int); J = M.J["hand_l"]
    # ilhas da textura: pedacos ligados pelos indices
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    e = np.vstack([T[:, [0, 1]], T[:, [1, 2]]]); il = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(P),) * 2), directed=False)[1]
    minx = np.full(il.max() + 1, 9.0); np.minimum.at(minx, il, np.abs(P[:, 0])); mao_ = (minx[il[T[:, 0]]] > J[0] - 0.035) & (R == 1); esq = mao_ & (P[T][:, :, 0].mean(1) > 0)
    # de cada ponto da malha original para a textura do jogo: mesma ilha, conta linear
    b = M.B.b; P0, T0, U0 = b["P"], b["T"], b["UV"]; k = cm.ilhas_uv(T0, U0, P0)[T0[:, 0]]; ilhas = {}
    for i in np.unique(k):
        m = k == i; q = P0[T0[m]].reshape(-1, 3)
        if q[:, 0].min() > 0.55 and m.sum() > 100:
            fn = np.cross(P0[T0[m][:, 1]] - P0[T0[m][:, 0]], P0[T0[m][:, 2]] - P0[T0[m][:, 0]]); ilhas["dorso" if fn[:, 1].sum() > 0 else "palma"] = np.nonzero(m)[0]
    leva = {}; bvs = {n: BVH(P0, T0[i]) for n, i in ilhas.items()}
    for i in np.unique(il[T[esq].ravel()]):
        ts = T[esq][il[T[esq][:, 0]] == i]; v = np.unique(ts)
        if len(ts) < 20:
            continue                                                  # (unha: um ponto so da textura)
        fn = np.cross(P[ts[:, 1]] - P[ts[:, 0]], P[ts[:, 2]] - P[ts[:, 0]])[:, 1].sum(); n = "dorso" if fn > 0 else "palma"
        tri, bc_, d = bvs[n].closest(P[v]); g = (U0[T0[ilhas[n]][tri]] * bc_[:, :, None]).sum(1); A = np.c_[g, np.ones(len(g))]; ok = d < 0.0015
        for _ in range(6):
            x = np.linalg.lstsq(A[ok], uv[v][ok], rcond=None)[0]; er = np.linalg.norm(A @ x - uv[v], axis=1); ok = er < max(np.median(er) * 3, 1e-4)
        leva[n] = x; log("    %s: textura com erro de %.2f texel" % (n, np.median(er) * 256))
    # borda do antebraco: laco de vertices no lugar onde a mao antiga acabava
    _, pw = np.unique(np.round(P, 5), axis=0, return_inverse=True); pw = pw.ravel(); lados = {(pw[a], pw[b_]) for x in T[esq] for a, b_ in ((x[0], x[1]), (x[1], x[2]), (x[2], x[0]))}
    prox = {a: b_ for a, b_ in lados if (b_, a) not in lados}; lacos = []; vistos = set()
    for a in list(prox):
        l = []
        while a not in vistos:
            vistos.add(a); l.append(a); a = prox[a]
        if l:
            lacos.append(l)
    outros = np.unique(T[~mao_ & (R == 1)]); dono = {pw[v]: v for v in outros}; lacos = [l for l in lacos if all(a in dono for a in l)]; assert len(lacos) == 1, [len(l) for l in lacos]
    borda = [dono[a] for a in lacos[0]]
    m, pulso = nv; Pm, Tm, Nm = acerta(m); n0 = len(Pm); anel = pulso[0]; tira = set(pulso[1]) | set(pulso[2]); Tm = Tm[[not (set(x) & tira) for x in Tm]]
    eixo = un(J - M.J["lowerarm_l"]); vx, vz = un(np.cross(eixo, Y)), None; vz = np.cross(eixo, vx); ang = lambda p: np.arctan2((p - J) @ vz, (p - J) @ vx)
    X = np.vstack([Pm, P[borda]]); NX = np.vstack([Nm, un(N[borda])]); wX = [(a, b_, k) for a, b_, k in m.w] + [(B[v, 0], B[v, 1], w[v] / 255.0) for v in borda]; idb = list(range(n0, n0 + len(borda))); MX = np.vstack([np.zeros((n0, 6)), mus[borda]])
    # costura: os dois lacos em ordem de angulo
    oa = sorted(anel, key=lambda i: ang(X[i])); ob = sorted(idb, key=lambda i: ang(X[i])); nT = []; i = j = 0; gira = lambda l, i: l[i % len(l)]; vol = lambda l, i: ang(X[l[i % len(l)]]) + 2 * np.pi * (i // len(l))
    j0 = min(range(len(ob)), key=lambda j: abs(np.angle(np.exp(1j * (ang(X[ob[j]]) - ang(X[oa[0]])))))); ob = ob[j0:] + ob[:j0]; base = ang(X[oa[0]]); rel = lambda i_: (ang(X[i_]) - base + 0.6) % (2 * np.pi)
    while i < len(oa) or j < len(ob):
        na = rel(gira(oa, i + 1)) + 2 * np.pi * ((i + 1) // len(oa)) if i < len(oa) else 99; nb = rel(gira(ob, j + 1)) + 2 * np.pi * ((j + 1) // len(ob)) if j < len(ob) else 99
        if na <= nb:
            nT.append((gira(oa, i), gira(oa, i + 1), gira(ob, j))); i += 1
        else:
            nT.append((gira(oa, i), gira(ob, j + 1), gira(ob, j))); j += 1
    nT = np.array(nT); c_ = X[nT].mean(1); fn = np.cross(X[nT[:, 1]] - X[nT[:, 0]], X[nT[:, 2]] - X[nT[:, 0]]); fora = c_ - J - ((c_ - J) @ eixo)[:, None] * eixo; vira = (fn * fora).sum(1) < 0; nT[vira] = nT[vira][:, ::-1]
    Tm = np.vstack([Tm, nT]); usados = np.unique(Tm); r = np.full(len(X), -1); r[usados] = np.arange(len(usados)); Tm = r[Tm]; X, NX, MX, wX = X[usados], NX[usados], MX[usados], [wX[i] for i in usados]
    # normal do primeiro anel sem o pedaco de dentro da manga
    Gn = np.zeros_like(X); fn = np.cross(X[Tm[:, 1]] - X[Tm[:, 0]], X[Tm[:, 2]] - X[Tm[:, 0]])
    for q in range(3):
        np.add.at(Gn, Tm[:, q], fn)
    for a in anel:
        NX[r[a]] = un(Gn[r[a]])
    # cada triangulo na ilha da pele mais perto; os vertices da divisa em duas copias
    cen = X[Tm].mean(1); d1, d2 = (bvs[n].closest(cen)[2] for n in ("dorso", "palma")); ny = un(np.cross(X[Tm[:, 1]] - X[Tm[:, 0]], X[Tm[:, 2]] - X[Tm[:, 0]]))[:, 1]; lado = np.where((d1 <= d2) | (ny > -0.15), 0, 1); V, mapa = [], {}
    TT = []
    for x, l in zip(Tm, lado):
        q = []
        for v in x:
            if (v, l) not in mapa:
                mapa[v, l] = len(V); V.append((v, l))
            q.append(mapa[v, l])
        TT.append(q)
    TT = np.array(TT); vi = np.array([v for v, _ in V]); vl = np.array([l for _, l in V]); UVn = np.zeros((len(V), 2))
    for l, n in enumerate(("dorso", "palma")):
        q = vl == l; tri, bc_, _ = bvs[n].closest(X[vi[q]]); g = (U0[T0[ilhas[n]][tri]] * bc_[:, :, None]).sum(1); UVn[q] = np.c_[g, np.ones(len(g))] @ leva[n]
    # cor por vertice: a da textura naquele ponto
    pal = np.array([int(x, 16) for x in __import__("re").search(r"\b%s_pal\[256\] = \{([^;]*)\};" % nome, t).group(1).replace("\n", " ").split(",") if x.strip()]); pal = np.stack([pal & 255, pal >> 8 & 255, pal >> 16 & 255], 1).astype(np.float32)
    # a palma foi pintada com a mao encostada na coxa, escura demais para uma mao aberta: clareia o pedaco dela. E a textura cobre o que a
    # malha nova alcanca fora do desenho antigo (o vao entre o polegar e o indicador), com a cor da pele do lado. Nas duas texturas: pele lisa e musculos marcados
    import cv2

    def mascara(ts, uvs):
        m_ = np.zeros((256, 256), np.uint8)
        for x in ts:
            cv2.fillConvexPoly(m_, np.round(uvs[x] * 256 * 16 - 8).astype(np.int32), 1, shift=4)
        return m_
    velha = mascara(T[esq], uv) > 0; falta = (cv2.dilate(mascara(TT, UVn), np.ones((3, 3), np.uint8)) > 0) & ~velha; qv = np.argwhere(velha); d, viz = cKDTree(qv).query(np.argwhere(falta), k=6); d = 1 / d ** 2
    for figura in ("_forte", "_img"):
        idx = arr(t, nome + figura).astype(int).reshape(256, 256); img = pal[idx]; novo = img.copy(); m_ = np.zeros((256, 256), bool)
        for l, alvo, expo in ((0, 114.0, 0.60), (1, 108.0, 0.42)):     # a sombra do vao entre os dedos tambem sai mais leve
            q = cv2.dilate(mascara(TT[lado == l], UVn), np.ones((3 + 2 * l, 3 + 2 * l), np.uint8)) > 0; claro = img[q].mean(1); k = np.where(claro < alvo, (np.maximum(claro, 20) / alvo) ** (expo - 1), 1.0); novo[q] = img[q] * k[:, None]; m_ |= q
        novo[falta] = (novo[qv[viz][:, :, 0], qv[viz][:, :, 1]] * d[..., None]).sum(1) / d.sum(1)[:, None]; m_ = m_ | falta
        idx[m_] = cKDTree(pal).query(novo[m_])[1]; img = pal[idx]; t = poe(t, nome + figura, idx, 64)
    log("    %d pontos da textura completados" % falta.sum()); img = cv2.GaussianBlur(img, (0, 0), 1.2); xy = np.clip((UVn * 256).astype(int), 0, 255); Cn = img[xy[:, 1], xy[:, 0]]
    Pn, Tn, Nn, Bn, wn = dos_dois_lados(X[vi], TT, NX[vi], [wX[i] for i in vi]); UVn = np.vstack([UVn, UVn]); Cn = np.vstack([Cn, Cn]); Mn = np.vstack([MX[vi], MX[vi] * [-1, 1, 1, -1, 1, 1]])
    # tira a mao antiga e poe a nova
    antes = int(mao_.sum()); T2, F2, R2 = T[~mao_], F[~mao_], R[~mao_]; u = np.unique(T2); r = np.full(len(P), -1); r[u] = np.arange(len(u)); onde = int(np.nonzero(mao_)[0].min()); T2 = np.insert(r[T2], onde, Tn + len(u), 0)
    F2 = np.insert(F2, onde, np.full(len(Tn), 64)); R2 = np.insert(R2, onde, np.full(len(Tn), 1)); junta = lambda a, b_: np.concatenate([a[u], b_])
    for f, x, por, fmt in (("pos", junta(P, Pn), 12, "%.5ff"), ("nrm", junta(N, np.round(Nn * 127)), 24, "%d"), ("wb", junta(B, Bn), 24, "%d"), ("ww", junta(w, wn), 24, "%d"), ("vcol", junta(C, np.clip(np.round(Cn), 0, 255)), 24, "%d"),
                           ("uv", np.clip(np.round(junta(uv, UVn) * 32768), 0, 32768), 24, "%d"), ("mus", junta(mus, Mn), 24, "%d"), ("tri", T2, 24, "%d"), ("flg", F2, 48, "%d"), ("reg", R2, 48, "%d")):
        t = poe(t, "%s_%s" % (nome, f), x, por, fmt)
    import re
    t = re.sub(r"(static const SkinMesh %s = \{ )\d+, \d+" % nome, lambda m_: "%s%d, %d" % (m_.group(1), len(u) + len(Pn), len(T2)), t); log("  %-12s %d -> %d triangulos nas maos; %d -> %d vertices" % (nome, antes, len(Tn), len(P), len(u) + len(Pn)))
    return t


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src"); log = lambda *a: print(*a, flush=True)
    base = os.path.join(src, "base_data.c"); tb = open(base).read()
    for key, arq in (("m", "outfit_data.c"), ("f", "outfit_data_f.c")):
        arq = os.path.join(src, arq); t = open(arq).read()
        falta = MARCA not in t                                      # (o corpo sem roupa pode ter sido refeito sozinho)
        if not falta:
            log(arq, "ja tem as maos novas")
            if MARCA in tb:
                continue
        M = Corpo(key); pal = dobras(M, key); ms = [mao(M, l, pal) for l in (0, 1)]; niveis = [(*acerta(m), m.w) for m, _ in ms]
        if falta:
            for r in ROUPAS:
                t = troca_roupa(t, "of_%s_%s" % (key, r), M, niveis, r == "aco", log)
            open(arq, "w").write(MARCA + t)
        if MARCA not in tb:
            tb = troca_corpo(tb, key, M, ms[0], log)
    if MARCA not in tb:
        open(base, "w").write(MARCA + tb)


if __name__ == "__main__":
    main()
