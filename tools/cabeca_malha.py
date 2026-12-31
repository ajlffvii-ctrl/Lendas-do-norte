"""Cabecas do heroi e dos moradores: malha do rosto com a textura dela.
Parte do corpo de Quaternius (Universal Base Characters, CC0): separa a cabeca, o pescoco e o colo com as ilhas de UV originais, reduz sem
abrir as emendas entre as ilhas e arruma tudo num atlas de 256x256 (rosto, lados, pescoco, colo, olhos e mechas de cabelo).
O pescoco e o colo sao uma pele so, que desce por baixo da gola de todas as roupas: nenhuma roupa traz pele de pescoco."""
import heapq
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_humans as bh      # noqa: E402
import human                   # noqa: E402

AT = 256
# lugar de cada coisa no atlas (x, y, largura, altura)
R_ROSTO = (2, 2, 166, 158)
R_LADO = ((172, 2, 40, 92), (214, 2, 40, 92))
R_PESC = (2, 164, 82, 30)          # pescoco e colo: meia volta (frente a nuca), igual dos dois lados
R_COLO = (86, 164, 82, 30)
R_MECHA = (170, 98, 86, 158)
R_OLHO = (2, 198, 56, 34)          # branco do olho
R_IRIS = (60, 198, 34, 34)
R_PELOS = (96, 198, 70, 56)        # barba
R_FITA = (2, 236, 26, 18)          # couro e metal das trancas
R_LISO = (32, 236, 26, 18)         # neutro (dentes, cilios)


# colo: ate onde a pele desce por baixo da roupa. Graus em volta do eixo do pescoco (0 = frente, 180 = costas) e metros a partir da
# base do pescoco; passa uns 2 cm do decote mais aberto de todas as roupas
COLO_ANG = (0, 15, 30, 45, 60, 75, 90, 110, 130, 150, 180)
COLO_FIM = {True: (.200, .186, .160, .118, .084, .066, .060, .055, .048, .050, .056), False: (.172, .162, .138, .100, .070, .056, .052, .052, .055, .062, .074)}
COLO_EIXO = {True: -0.045, False: -0.050}


# quanto a pele afunda (mm) onde alguma gola passa rente: linhas = distancia da base do pescoco (COLO_D, negativa acima dela), colunas = volta
# (COLO_ANG). Medido com as seis roupas em 36 poses do jogo; na frente do pescoco e no meio do decote fica zero, e nas costas, sempre
# cobertas, vai uns milimetros a mais. De longe (1) o pano tem triangulos grandes, que cortam caminho por dentro do corpo: mais fundo ainda
COLO_D = (-0.045, -0.03, -0.015, 0, 0.01, 0.02, 0.035, 0.055, 0.085, 0.13, 0.2)
AFUNDA = {
    (True, 0): ((0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 0.0, 0.0, 0.0, 0.1, 0.2, 0.3, 0.3, 0.3, 0.3),
               (0.0, 0.0, 0.0, 0.2, 0.6, 3.2, 5.0, 5.9, 6.0, 5.7, 4.3),
               (0.0, 0.2, 0.8, 1.5, 1.9, 4.0, 8.2, 9.2, 10.0, 10.0, 8.0),
               (0.0, 1.9, 4.7, 5.0, 6.0, 5.2, 5.8, 9.0, 13.0, 13.0, 10.0),
               (0.0, 3.4, 4.8, 5.2, 6.4, 6.5, 5.9, 9.0, 14.0, 14.0, 11.0),
               (0.0, 3.3, 4.1, 4.8, 6.2, 6.5, 6.0, 9.0, 14.0, 14.0, 11.0),
               (0.0, 2.1, 4.1, 5.3, 5.6, 5.3, 4.6, 9.0, 14.0, 14.0, 11.0),
               (0.2, 2.0, 3.8, 4.6, 4.2, 4.4, 4.1, 9.0, 14.0, 14.0, 11.0),
               (0.5, 3.6, 4.0, 4.3, 3.8, 4.1, 4.1, 9.0, 14.0, 14.0, 11.0)),
    (True, 1): ((0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 0.0, 0.0, 0.0, 0.3, 1.8, 1.8, 1.8, 1.8, 0.2),
               (0.0, 0.0, 0.2, 0.0, 0.3, 3.1, 12.0, 12.0, 6.3, 5.8, 1.8),
               (0.0, 0.8, 2.3, 2.0, 2.7, 6.9, 12.6, 12.9, 9.9, 9.5, 8.4),
               (0.0, 4.8, 12.3, 12.3, 7.9, 8.4, 12.3, 15.1, 18.7, 20.5, 17.2),
               (0.3, 5.4, 12.3, 12.3, 8.6, 7.4, 8.0, 13.4, 20.1, 22.1, 19.0),
               (1.9, 3.2, 5.7, 8.1, 8.6, 9.0, 9.0, 14.5, 20.7, 22.9, 19.2),
               (0.6, 3.3, 4.7, 6.7, 8.6, 9.6, 9.9, 14.9, 20.8, 23.1, 19.2),
               (0.9, 6.9, 6.8, 6.6, 7.5, 8.5, 9.6, 14.8, 20.8, 23.1, 19.2),
               (1.0, 7.6, 7.5, 6.9, 7.2, 7.9, 9.2, 14.8, 20.8, 23.1, 19.2)),
    (False, 0): ((0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.1, 0.1, 0.1, 0.1, 0.1, 0.2, 0.3, 0.3, 0.3, 0.3),
               (0.0, 0.8, 1.8, 3.0, 3.2, 3.4, 5.0, 5.7, 5.9, 6.0, 5.7),
               (0.0, 2.9, 3.9, 4.5, 5.3, 6.0, 8.2, 8.0, 10.0, 10.0, 8.0),
               (0.0, 4.7, 5.2, 5.7, 6.2, 6.3, 4.9, 9.0, 13.0, 13.0, 10.0),
               (0.0, 4.4, 5.7, 6.2, 5.2, 2.5, 1.2, 9.0, 14.0, 14.0, 11.0),
               (0.0, 3.2, 5.5, 6.0, 4.5, 1.7, 1.5, 9.0, 14.0, 14.0, 11.0),
               (0.0, 6.0, 6.2, 5.1, 3.6, 2.1, 1.5, 9.0, 14.0, 14.0, 11.0),
               (5.2, 6.4, 6.4, 5.5, 4.5, 3.2, 1.6, 9.0, 14.0, 14.0, 11.0),
               (5.1, 6.3, 6.5, 6.3, 5.8, 4.3, 1.8, 9.0, 14.0, 14.0, 11.0)),
    (False, 1): ((0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0),
               (0.0, 0.0, 1.7, 1.8, 1.8, 1.8, 1.8, 1.8, 1.8, 1.8, 1.6),
               (0.0, 0.0, 4.2, 4.6, 6.6, 12.0, 12.3, 10.8, 10.5, 7.6, 1.2),
               (0.0, 2.2, 6.5, 6.5, 11.3, 19.6, 19.6, 19.1, 19.6, 14.6, 2.0),
               (0.0, 4.5, 7.9, 11.0, 23.8, 24.1, 17.9, 22.4, 24.0, 19.0, 2.6),
               (0.3, 14.4, 15.4, 16.3, 24.4, 23.9, 13.8, 23.3, 24.6, 16.2, 2.4),
               (5.9, 17.0, 22.3, 23.8, 25.3, 21.1, 12.8, 21.7, 24.4, 17.7, 5.2),
               (12.9, 20.8, 25.1, 25.9, 25.7, 22.2, 13.4, 21.1, 22.7, 17.7, 7.3),
               (15.6, 24.1, 26.0, 26.0, 26.0, 23.6, 13.6, 20.8, 21.0, 17.3, 7.6),
               (15.6, 24.7, 26.0, 26.0, 26.0, 24.0, 13.6, 20.7, 20.1, 17.1, 7.6)),
}


def colo_lugar(P, anel, fem):
    """(volta 0..180 graus, distancia da base do pescoco)"""
    from scipy.spatial import cKDTree
    return np.degrees(np.arctan2(np.abs(P[:, 0]), P[:, 2] - COLO_EIXO[fem])), cKDTree(anel).query(P)[0]


def afunda(P, N, dentro, anel, fem, lod):
    """pele rente a gola um pouco mais para dentro (tabela AFUNDA). dentro: ponto do pescoco, acima da base dele"""
    a, d = colo_lugar(P, anel, fem); d = np.clip(np.where(dentro, -d, d), COLO_D[0], COLO_D[-1]); S = np.array(AFUNDA[fem, lod]) / 1000.0
    i = np.interp(d, COLO_D, np.arange(len(COLO_D))); j = np.interp(a, COLO_ANG, np.arange(len(COLO_ANG)))
    i0, j0 = np.minimum(i.astype(int), S.shape[0] - 2), np.minimum(j.astype(int), S.shape[1] - 2); u, v = i - i0, j - j0
    s = (S[i0, j0] * (1 - v) + S[i0, j0 + 1] * v) * (1 - u) + (S[i0 + 1, j0] * (1 - v) + S[i0 + 1, j0 + 1] * v) * u
    return P - N * s[:, None]


def beirada(T):
    """arestas de uma face so, na ordem da face"""
    e = {}
    for t in T:
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            e.setdefault((min(a, b), max(a, b)), []).append((a, b))
    return np.array([v[0] for v in e.values() if len(v) == 1])


def ilhas_uv(I, UV, P):
    """componentes ligadas pelos vertices do arquivo (cada costura tem vertices proprios)"""
    n = len(UV); pai = np.arange(n)

    def acha(a):
        while pai[a] != a:
            pai[a] = pai[pai[a]]; a = pai[a]
        return a
    for t in I:
        a, b, c = acha(t[0]), acha(t[1]), acha(t[2])
        pai[b] = a; pai[acha(c)] = a
    r = np.array([acha(i) for i in range(n)])
    _, k = np.unique(r, return_inverse=True)
    return k


class Cabeca:
    """malha original da cabeca: P (posicoes soldadas), F (faces), ilha de cada face, uv[(vertice, ilha)], pesos"""

    def __init__(self, base):
        ch = self.ch = human.Character(*base)
        self.fem = base is bh.FEMALE
        g = ch.g
        for mesh in g.j["meshes"]:
            for p in mesh["primitives"]:
                if g.j["materials"][p["material"]]["name"].startswith("MI_Superhero"):
                    A = p["attributes"]
                    V, UV, N = g.acc(A["POSITION"]), g.acc(A["TEXCOORD_0"]), g.acc(A["NORMAL"])
                    J, W = g.acc(A["JOINTS_0"]).astype(int), g.acc(A["WEIGHTS_0"]).astype(float)
                    I = g.acc(p["indices"]).reshape(-1, 3).astype(int)
        nomes = np.array(ch.jname); ny = bh.J(ch, "neck_01")[1]
        dom = nomes[J[np.arange(len(J)), W.argmax(1)]]
        fica = np.isin(dom, ["Head", "neck_01"])
        # ilhas do corpo inteiro: a do pescoco (acima da base dele) e a do tronco, que comeca na beirada dela
        kc = ilhas_uv(I, UV, V)[I[:, 0]]; c = V[I]
        pesc = next(i for i in np.unique(kc) if (kc == i).sum() > 300 and abs(c[kc == i][:, :, 0].mean()) < 0.01
                    and ny + 0.05 < c[kc == i][:, :, 1].max() < ny + 0.13)
        _, um, so = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True)      # pela posicao: a costura da nuca nao e beirada
        b = beirada(um[so.ravel()][I[kc == pesc]]); b = b[(V[b][:, :, 1] < ny + 0.045).all(1) & (V[b][:, :, 1] > ny - 0.05).all(1)]
        self.anel = np.vstack([V[b[:, 0]] + (V[b[:, 1]] - V[b[:, 0]]) * t for t in np.linspace(0, 1, 12)])
        chaves = {tuple(np.round(q, 5)) for q in V[np.unique(b)]}
        tron = max((i for i in np.unique(kc) if i != pesc), key=lambda i: sum(tuple(np.round(q, 5)) in chaves for q in V[np.unique(I[kc == i])]))
        cab = (kc == pesc) | (fica[I].all(1) & (c[:, :, 1].min(1) > ny - 0.07) & (kc != tron))
        # pele antiga (sem as pontas largas do pescoco): o cabelo continua assentando nela
        antiga = fica[I].all(1) & (c[:, :, 1].min(1) > ny - 0.07) & ~((np.abs(c[:, :, 0]) > (0.054 if self.fem else 0.068)) & (c[:, :, 1] < ny + (-0.022 if self.fem else 0.012))).any(1)
        # colo: o tronco cortado bem na linha de COLO_FIM (nada de beirada em dentes)
        import pecas
        Wd = np.zeros((len(V), len(nomes)))
        for j in range(J.shape[1]):
            np.add.at(Wd, (np.arange(len(V)), J[:, j]), W[:, j])
        fim = lambda p: (lambda a, d: d - np.interp(a, COLO_ANG, COLO_FIM[self.fem]))(*colo_lugar(p, self.anel, self.fem))
        Tt = I[kc == tron]; Tt = Tt[(fim(V)[Tt] < 0.03).any(1)]; ut = np.unique(Tt); rm = -np.ones(len(V), int); rm[ut] = np.arange(len(ut))
        f = fim(V[ut]); f = np.where(np.abs(f) < 0.0025, np.where(f < 0, -0.0025, 0.0025), f)      # a linha nao passa rente a nenhum ponto
        Vt, Tt, (Ut, Nt, Wt) = pecas.cut_mesh(V[ut].astype(float), rm[Tt], [UV[ut].astype(float), N[ut].astype(float), Wd[ut]], f)
        f = np.r_[f, np.zeros(len(Vt) - len(f))]; Tt = Tt[(f[Tt] < 1e-9).all(1)]
        n = len(V); V, UV, N, Wd = np.vstack([V, Vt]), np.vstack([UV, Ut]), np.vstack([N, Nt]), np.vstack([Wd, Wt])
        antiga = np.r_[antiga[cab], np.zeros(len(Tt), bool)]; I = np.vstack([I[cab], Tt + n]); colo = np.r_[np.zeros(cab.sum(), bool), np.ones(len(Tt), bool)]
        J = np.argsort(-Wd, 1)[:, :4]; W = np.take_along_axis(Wd, J, 1)
        us = np.unique(I); rm = -np.ones(len(V), int); rm[us] = np.arange(len(us)); I = rm[I]
        V, UV, N, J, W = V[us], UV[us], N[us], J[us], W[us]
        k = ilhas_uv(I, UV, V); kcolo = set(np.unique(k[I[colo]]))
        # classifica as ilhas pelo tamanho e pelo lugar
        info = []
        for i in range(k.max() + 1):
            m = k == i
            info.append((m.sum(), V[m].mean(0), UV[m].min(0), UV[m].max(0)))
        ordem = sorted(range(len(info)), key=lambda i: -info[i][0])
        self.nome = {}
        for i in ordem:
            n, c, a, b = info[i]
            if i in kcolo:
                self.nome[i] = "colo"
            elif "rosto" not in self.nome.values() and c[2] > 0.02 and n > 300:
                self.nome[i] = "rosto"
            elif abs(c[0]) > 0.02 and n > 100:
                self.nome[i] = "lado0" if c[0] < 0 else "lado1"
            elif c[1] < bh.J(ch, "Head")[1] and n > 40:
                self.nome[i] = "pescoco"
            else:
                self.nome[i] = "dentro"
        self.info = {self.nome[i]: info[i] for i in ordem}
        ilha = k[I[:, 0]]
        util = np.array([self.nome[i] != "dentro" for i in ilha])
        I, ilha, antiga = I[util], ilha[util], antiga[util]
        # solda por posicao
        _, prim, inv = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True)
        inv = inv.ravel()
        self.P = V[prim].astype(float); self.F = inv[I]
        self.ilha = np.array([self.nome[i] for i in ilha])
        self.uv = {}
        for f, t in enumerate(I):
            for v in t:
                self.uv[(inv[v], self.ilha[f])] = UV[v].astype(float)
        # normal media na solda; ossos (2 maiores)
        S = np.zeros_like(self.P); np.add.at(S, inv, N); self.N = S / np.maximum(np.linalg.norm(S, axis=1, keepdims=True), 1e-9)
        Jw, Ww = J[prim], W[prim]
        top = np.argsort(-Ww, 1)[:, :2]
        self.wb = np.take_along_axis(Jw, top, 1); ww = np.take_along_axis(Ww, top, 1)
        self.ww = ww / np.maximum(ww.sum(1, keepdims=True), 1e-9)
        ruim = self.ww[:, 1] < 0.02
        self.wb[ruim, 1] = self.wb[ruim, 0]
        dg = (self.F[:, 0] == self.F[:, 1]) | (self.F[:, 1] == self.F[:, 2]) | (self.F[:, 0] == self.F[:, 2])
        self.F, self.ilha = self.F[~dg], self.ilha[~dg]
        self.antiga = antiga[~dg]
        # nos cantos da boca e dos olhos a normal do arquivo vem misturada com a do lado de dentro: vale a da pele
        fn = np.cross(self.P[self.F[:, 1]] - self.P[self.F[:, 0]], self.P[self.F[:, 2]] - self.P[self.F[:, 0]]); G = np.zeros_like(self.P)
        for j in range(3):
            np.add.at(G, self.F[:, j], fn)
        G /= np.maximum(np.linalg.norm(G, axis=1, keepdims=True), 1e-12); c = (G * self.N).sum(1); q = np.clip((0.92 - c) / 0.22, 0, 1)[:, None]
        self.N = self.N * (1 - q) + G * q; self.N /= np.maximum(np.linalg.norm(self.N, axis=1, keepdims=True), 1e-9)
        self.topo = self.P[:, 1].max()
        self.olhos = bh.eyeballs(ch)              # [(centro, raio)] direita (x < 0) e esquerda


def reduz(P, F, ilha, uv, alvo, peso, trava=None, parelho=None):
    """colapso de meia aresta por erro quadrico: nenhum vertice sai do lugar, entao a UV e os pesos continuam exatos.
    Vertice de emenda so anda pela emenda; o de borda, pela borda. peso: importancia de cada vertice; parelho: onde os triangulos
    ficam do mesmo tamanho (o editor de rosto estica essas partes)"""
    par = np.zeros(len(P)) if parelho is None else parelho
    F = [tuple(int(x) for x in f) for f in F]; ilha = list(ilha)
    viva = [True] * len(F); nv = len(P)
    inc = [set() for _ in range(nv)]
    for i, f in enumerate(F):
        for v in f:
            inc[v].add(i)
    Q = np.zeros((nv, 4, 4))

    def plano(f):
        a, b, c = P[f[0]], P[f[1]], P[f[2]]
        n = np.cross(b - a, c - a); l = np.linalg.norm(n)
        if l < 1e-14:
            return None, 0
        n = n / l
        return np.r_[n, -n @ a], l * 0.5
    ar = {}
    for i, f in enumerate(F):
        p, a = plano(f)
        if p is not None:
            K = np.outer(p, p) * a
            for v in f:
                Q[v] += K
        for k in range(3):
            e = tuple(sorted((f[k], f[(k + 1) % 3])))
            ar.setdefault(e, set()).add(i)

    def tipo(e):
        fs = [i for i in ar.get(e, ()) if viva[i]]
        if len(fs) == 1:
            return 2                                       # borda
        return 1 if len({ilha[i] for i in fs}) > 1 else 0      # emenda
    # borda e emenda: planos perpendiculares para nao encolher
    for e, fs in ar.items():
        t = tipo(e)
        if not t:
            continue
        for i in fs:
            p, a = plano(F[i])
            if p is None:
                continue
            d = P[e[1]] - P[e[0]]; n = np.cross(d, p[:3]); l = np.linalg.norm(n)
            if l < 1e-12:
                continue
            n /= l; q = np.r_[n, -n @ P[e[0]]]
            K = np.outer(q, q) * (d @ d) * (3.0 if t == 2 else 0.6)
            Q[e[0]] += K; Q[e[1]] += K
    def ilhas_de(v): return {ilha[i] for i in inc[v] if viva[i]}
    def viz(v):
        s = set()
        for i in inc[v]:
            if viva[i]:
                s.update(F[i])
        s.discard(v); return s
    def borda(v):
        return any(tipo(tuple(sorted((v, u)))) == 2 for u in viz(v))

    def custo(u, v):
        h = np.r_[P[v], 1.0]
        d = np.linalg.norm(P[u] - P[v])
        return float(h @ (Q[u] + Q[v] * 0.15) @ h) * peso[u] + 2e-9 * d * peso[u] + 3e-7 * d ** 3 * peso[u] + PARELHO * d ** 4 * par[u]

    def pode(u, v):
        if trava is not None and trava[u]:
            return False
        e = tuple(sorted((u, v))); t = tipo(e)
        iu, iv = ilhas_de(u), ilhas_de(v)
        if not iu <= iv:
            return False
        if len(iu) > 1 and t != 1:
            return False
        if borda(u) and t != 2:
            return False
        com = viz(u) & viz(v); fs = [i for i in ar.get(e, ()) if viva[i]]
        if len(com) != len(fs):
            return False
        for i in inc[u]:
            if not viva[i] or v in F[i]:
                continue
            g = tuple(v if x == u else x for x in F[i])
            a, b = np.cross(P[F[i][1]] - P[F[i][0]], P[F[i][2]] - P[F[i][0]]), np.cross(P[g[1]] - P[g[0]], P[g[2]] - P[g[0]])
            la, lb = np.linalg.norm(a), np.linalg.norm(b)
            if lb < 1e-10 or (la > 1e-12 and a @ b < 0.35 * la * lb):
                return False
            # triangulo fino demais
            L = max(np.linalg.norm(P[g[j]] - P[g[(j + 1) % 3]]) for j in range(3))
            if lb / (L * L) < 0.07 and lb / (L * L) < 0.6 * la / max(max(np.linalg.norm(P[F[i][j]] - P[F[i][(j + 1) % 3]]) for j in range(3)) ** 2, 1e-12):
                return False
            T = [uv[(x, ilha[i])] for x in F[i]]; G = [uv[(x, ilha[i])] for x in g]
            c2 = lambda A: (A[1][0] - A[0][0]) * (A[2][1] - A[0][1]) - (A[1][1] - A[0][1]) * (A[2][0] - A[0][0])
            if c2(T) * c2(G) <= 0:
                return False
        return True
    vers = [0] * nv; h = []

    def poe(u):
        for v in viz(u):
            heapq.heappush(h, (custo(u, v), u, v, vers[u], vers[v]))
    for u in range(nv):
        if inc[u]:
            poe(u)
    n = sum(viva)
    while n > alvo and h:
        c, u, v, a, b = heapq.heappop(h)
        if vers[u] != a or vers[v] != b or vers[u] < 0 or vers[v] < 0:
            continue
        if not pode(u, v):
            continue
        vz = viz(u)
        for i in list(inc[u]):
            if not viva[i]:
                continue
            if v in F[i]:
                viva[i] = False; n -= 1
            else:
                F[i] = tuple(v if x == u else x for x in F[i]); inc[v].add(i)
                for k in range(3):
                    ar.setdefault(tuple(sorted((F[i][k], F[i][(k + 1) % 3]))), set()).add(i)
        # arestas antigas das faces que mudaram
        for x in vz:
            e = tuple(sorted((u, x)))
            if e in ar:
                del ar[e]
        for i in inc[v]:
            if viva[i]:
                for k in range(3):
                    e = tuple(sorted((F[i][k], F[i][(k + 1) % 3])))
                    ar.setdefault(e, set()).add(i)
        for e in [tuple(sorted((v, x))) for x in viz(v)]:
            ar[e] = {i for i in ar[e] if viva[i] and e[0] in F[i] and e[1] in F[i]}
        Q[v] += Q[u]; vers[u] = -1; inc[u] = set()
        vers[v] += 1
        for x in viz(v) | {v}:
            if x != v:
                vers[x] += 1
        for x in viz(v) | {v}:
            poe(x)
    k = [i for i in range(len(F)) if viva[i]]
    return np.array([F[i] for i in k]), np.array([ilha[i] for i in k])


def reduz_cabeca(cb, alvo, alvo_colo, lod):
    """primeiro o rosto e os lados (com o pescoco antigo junto, para a conta de erro); depois o pescoco e o colo, presos nos pontos da
    emenda que sobraram: o rosto nao depende do que muda dali para baixo"""
    P = cb.P; w = peso_rosto(cb, P); w = w ** 0.6 if lod else w
    F, il = reduz(P, cb.F[cb.antiga], cb.ilha[cb.antiga], cb.uv, alvo, w, None if lod else inteiro(cb, P), None if lod else zona_editor(cb, P))
    baixo = np.isin(cb.ilha, ("pescoco", "colo")); G, ig = cb.F[baixo].copy(), cb.ilha[baixo]
    cara = il != "pescoco"; F, il = F[cara], il[cara]
    # pontos da emenda que o rosto perdeu vao para o vizinho que ficou, andando pela emenda
    ar = lambda T: {(min(a, b), max(a, b)) for t in T for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0]))}
    em = ar(cb.F[~baixo]) & ar(G); viz = {}
    for a, b in em:
        viz.setdefault(a, []).append(b); viz.setdefault(b, []).append(a)
    ficou = np.isin(np.arange(len(P)), F); trava = np.zeros(len(P), bool); vai = np.arange(len(P)); fila = []
    for v in viz:
        if ficou[v]:
            trava[v] = True; heapq.heappush(fila, (0.0, v, v))
    visto = set()
    while fila:
        d, v, s = heapq.heappop(fila)
        if v in visto:
            continue
        visto.add(v); vai[v] = s
        for u in viz[v]:
            if u not in visto and not ficou[u]:
                heapq.heappush(fila, (d + np.linalg.norm(P[u] - P[v]), u, s))
    G = vai[G]; bom = (G[:, 0] != G[:, 1]) & (G[:, 1] != G[:, 2]) & (G[:, 0] != G[:, 2]); G, ig = G[bom], ig[bom]
    G, ig = reduz_baixo(cb, G, ig, alvo_colo, trava)
    return np.vstack([F, G]), np.concatenate([il, ig])


def reduz_baixo(cb, G, ig, alvo, trava):
    """pescoco e colo: cada triangulo sai na ordem que menos muda a forma em varias poses (o pescoco dobra para a frente quando o tronco
    inclina: na pose de bind, reta, a nuca ficava com dois ou tres pontos so e aparecia quebrada)"""
    import niveis
    z = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "poses_corpo.npz"))["f" if cb.fem else "m"]; Ps = [cb.P]
    for M in z:
        M = M.copy(); M[[b for b in range(65) if b not in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 31, 32, 33, 34)]] = M[6]          # queixo e palpebras: vao com a cabeca
        A = M[cb.wb[:, 0]] * cb.ww[:, :1, None] + M[cb.wb[:, 1]] * cb.ww[:, 1:, None]; Ps.append(np.einsum("nij,nj->ni", A[:, :, :3], cb.P) + A[:, :, 3])
    nomes = sorted(set(ig)); cl = np.array([nomes.index(i) for i in ig]); ch = sorted({(v, i) for t, i in zip(G, ig) for v in t}); ix = {c: k for k, c in enumerate(ch)}
    T = np.array([[ix[(v, i)] for v in t] for t, i in zip(G, ig)]); uv = np.array([cb.uv[c] for c in ch]); c = cb.P[G].mean(1)
    a3 = np.linalg.norm(np.cross(cb.P[G[:, 1]] - cb.P[G[:, 0]], cb.P[G[:, 2]] - cb.P[G[:, 0]]), axis=1); d1, d2 = uv[T[:, 1]] - uv[T[:, 0]], uv[T[:, 2]] - uv[T[:, 0]]; a2 = np.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0])
    esc = np.sqrt(np.bincount(cl, a3) / np.maximum(np.bincount(cl, a2), 1e-12)); uvm = uv * esc[[nomes.index(i) for _, i in ch]][:, None]
    d = colo_lugar(c, cb.anel, cb.fem)[1]; vale = np.where(cl == nomes.index("pescoco"), 1.0, np.clip(1.0 - (d - 0.02) / 0.06, 0.30, 1.0))
    T, k = niveis.junta(Ps, G, T, cl, uvm, alvo, np.repeat(vale[:, None], 4, 1), np.full(len(nomes), 0.02), trava)
    return np.array([[ch[v][0] for v in t] for t in T]), ig[k]


PARELHO = 0.06


def inteiro(cb, P):
    """palpebras: de perto ficam com todos os pontos do modelo (o olho nao fura a palpebra)"""
    k = np.zeros(len(P), bool)
    for c, r in cb.olhos:
        k |= np.linalg.norm(P - c, axis=1) < r * 1.32
    return k


def zona_editor(cb, P):
    """0..1: macas, bochechas, mandibula, queixo e testa de baixo, que o editor de rosto (src/rosto.c) estica"""
    ey, sy = cb.olhos[0][0][1], bh.jaw_info(cb.ch)["sy"]; s = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
    return s(-0.030, 0.005, P[:, 2]) * s(ey + 0.050, ey + 0.030, P[:, 1]) * s(sy - 0.075, sy - 0.055, P[:, 1]) * s(0.080, 0.074, np.abs(P[:, 0]))


def peso_rosto(cb, P):
    """importancia: olhos, nariz, boca e orelhas contam mais; couro cabeludo e pescoco, menos"""
    w = np.ones(len(P))
    (c0, r), (c1, _) = cb.olhos
    ey, ez = c0[1], c0[2]
    for c in (c0, c1):
        d = np.linalg.norm((P - c) * [1, 1.15, 0.8], axis=1)
        w += 14.0 * np.exp(-(d / 0.021) ** 2)
    ji = bh.jaw_info(cb.ch)
    d = np.linalg.norm((P - [0, ji["sy"], ez + 0.03]) * [0.75, 1.3, 0.6], axis=1); w += 14.0 * np.exp(-(d / 0.020) ** 2)
    d = np.linalg.norm((P - [0, ji["sy"] + 0.030, ez + 0.045]) * [1, 1, 0.7], axis=1); w += 12.0 * np.exp(-(d / 0.018) ** 2)
    ore = np.exp(-((np.abs(P[:, 0]) - 0.075) / 0.012) ** 2 - ((P[:, 1] - ey + 0.004) / 0.035) ** 2 - ((P[:, 2] + 0.002) / 0.03) ** 2)
    w += 1.6 * ore
    alto = np.clip((P[:, 1] - ey - 0.055) / 0.03, 0, 1) + np.clip((-0.02 - P[:, 2]) / 0.03, 0, 1) * (P[:, 1] > ey - 0.05)
    w *= 1 - 0.62 * np.clip(alto, 0, 1)
    w *= 1 - 0.45 * np.clip((ji["sy"] - 0.075 - P[:, 1]) / 0.02, 0, 1)
    return w


# ---------------------------------------------------------------- lugar no atlas
class Mapa:
    """uv original (0..1) -> ponto do atlas, por ilha. As ilhas dos lados sao giradas para ficar de pe"""

    def __init__(self, cb):
        self.cb = cb; self.t = {}
        for nm in ("rosto", "lado0", "lado1"):
            q = np.array([v for (vi, il), v in cb.uv.items() if il == nm])
            pp = np.array([cb.P[vi] for (vi, il), v in cb.uv.items() if il == nm])
            ang = 0.0
            if nm != "rosto":                        # direcao do "para cima" (y do modelo) na UV
                A = np.c_[q - q.mean(0), np.ones(len(q))]
                g = np.linalg.lstsq(A, pp[:, 1] - pp[:, 1].mean(), rcond=None)[0][:2]
                ang = np.arctan2(g[0], -g[1])        # girar para que cima = -v
            c, s = np.cos(-ang), np.sin(-ang); R = np.array([[c, -s], [s, c]])
            r = q @ R.T; lo, hi = r.min(0), r.max(0)
            x, y, w, h = R_ROSTO if nm == "rosto" else R_LADO[int(nm[-1])]
            self.t[nm] = (R, lo, (np.array([w, h]) - 3.0) / (hi - lo), np.array([x, y]) + 1.5)
        k = [vi for (vi, il) in cb.uv if il == "pescoco"]
        Y = cb.P[k][:, 1]; self.py = (Y.min(), Y.max())

    def __call__(self, nm, uv, P):
        """uv: n,2; P: n,3 (para o pescoco e o colo, desenrolados em volta do eixo: frente na esquerda, nuca na direita)"""
        if nm in ("pescoco", "colo"):
            x, y, w, h = R_PESC if nm == "pescoco" else R_COLO
            a, d = colo_lugar(P, self.cb.anel, self.cb.fem)
            v = (self.py[1] - P[:, 1]) / (self.py[1] - self.py[0]) if nm == "pescoco" else d / np.interp(a, COLO_ANG, COLO_FIM[self.cb.fem])
            return np.c_[x + 1.5 + a / 180 * (w - 3), y + 1.5 + np.clip(v, 0, 1) * (h - 3)]
        R, lo, s, o = self.t[nm]
        return (uv @ R.T - lo) * s + o


def cantos(cb, mapa, F, ilha):
    """uv de cada canto de face no atlas (0..1)"""
    T = np.zeros((len(F), 3, 2))
    for nm in np.unique(ilha):
        k = ilha == nm; f = F[k]; q = np.array([cb.uv[(v, nm)] for v in f.ravel()])
        T[k] = mapa(nm, q, cb.P[f.ravel()]).reshape(-1, 3, 2) / AT
    return T
