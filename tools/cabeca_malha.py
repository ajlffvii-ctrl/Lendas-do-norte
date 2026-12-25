"""Cabecas do heroi e dos moradores: malha do rosto com a textura dela.
Parte do corpo de Quaternius (Universal Base Characters, CC0): separa a cabeca e o pescoco com as ilhas de UV originais, reduz sem
abrir as emendas entre as ilhas e arruma tudo num atlas de 256x256 (metade do rosto, lados, pescoco, olhos e mechas de cabelo)."""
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
R_PESC = (2, 164, 166, 30)
R_MECHA = (170, 98, 86, 158)
R_OLHO = (2, 198, 56, 34)          # branco do olho
R_IRIS = (60, 198, 34, 34)
R_PELOS = (96, 198, 70, 56)        # barba
R_FITA = (2, 236, 26, 18)          # couro e metal das trancas
R_LISO = (32, 236, 26, 18)         # neutro (dentes, cilios)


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
        sel = fica[I].all(1) & (V[I][:, :, 1].min(1) > ny - 0.07)
        # sem as pontas largas do pescoco (trapezio): elas furavam a gola das roupas; a pele do colo vem com cada roupa
        q = V[I]; sel &= ~((np.abs(q[:, :, 0]) > (0.054 if self.fem else 0.068)) & (q[:, :, 1] < ny + (-0.022 if self.fem else 0.012))).any(1)
        I = I[sel]; us = np.unique(I); rm = -np.ones(len(V), int); rm[us] = np.arange(len(us)); I = rm[I]
        V, UV, N, J, W = V[us], UV[us], N[us], J[us], W[us]
        k = ilhas_uv(I, UV, V)
        # classifica as ilhas pelo tamanho e pelo lugar
        info = []
        for i in range(k.max() + 1):
            m = k == i
            info.append((m.sum(), V[m].mean(0), UV[m].min(0), UV[m].max(0)))
        ordem = sorted(range(len(info)), key=lambda i: -info[i][0])
        self.nome = {}
        for i in ordem:
            n, c, a, b = info[i]
            if "rosto" not in self.nome.values() and c[2] > 0.02 and n > 300:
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
        I, ilha = I[util], ilha[util]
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
        # nos cantos da boca e dos olhos a normal do arquivo vem misturada com a do lado de dentro: vale a da pele
        fn = np.cross(self.P[self.F[:, 1]] - self.P[self.F[:, 0]], self.P[self.F[:, 2]] - self.P[self.F[:, 0]]); G = np.zeros_like(self.P)
        for j in range(3):
            np.add.at(G, self.F[:, j], fn)
        G /= np.maximum(np.linalg.norm(G, axis=1, keepdims=True), 1e-12); c = (G * self.N).sum(1); q = np.clip((0.92 - c) / 0.22, 0, 1)[:, None]
        self.N = self.N * (1 - q) + G * q; self.N /= np.maximum(np.linalg.norm(self.N, axis=1, keepdims=True), 1e-9)
        self.topo = self.P[:, 1].max()
        self.olhos = bh.eyeballs(ch)              # [(centro, raio)] direita (x < 0) e esquerda


def reduz(P, F, ilha, uv, alvo, peso, trava=None):
    """colapso de meia aresta por erro quadrico: nenhum vertice sai do lugar, entao a UV e os pesos continuam exatos.
    Vertice de emenda so anda pela emenda; o de borda, pela borda. peso: importancia de cada vertice"""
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
        return float(h @ (Q[u] + Q[v] * 0.15) @ h) * peso[u] + 2e-9 * d * peso[u] + 3e-7 * d ** 3 * peso[u]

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
        self.pc = cb.P[k][:, [0, 2]].mean(0)

    def __call__(self, nm, uv, P):
        """uv: n,2; P: n,3 (para o pescoco, que e desenrolado em cilindro)"""
        if nm == "pescoco":
            x, y, w, h = R_PESC
            a = np.arctan2(P[:, 0] - self.pc[0], P[:, 2] - self.pc[1]) / (2 * np.pi) + 0.5      # frente no meio; emenda na nuca
            return np.c_[x + 1.5 + a * (w - 3), y + 1.5 + (self.py[1] - P[:, 1]) / (self.py[1] - self.py[0]) * (h - 3)]
        R, lo, s, o = self.t[nm]
        return (uv @ R.T - lo) * s + o


def cantos(cb, mapa, F, ilha):
    """uv de cada canto de face no atlas (0..1), tratando a volta do cilindro do pescoco"""
    T = np.zeros((len(F), 3, 2))
    for i, f in enumerate(F):
        nm = ilha[i]
        q = mapa(nm, np.array([cb.uv[(v, nm)] for v in f]), cb.P[f])
        if nm == "pescoco":
            w = R_PESC[2] - 3
            if q[:, 0].max() - q[:, 0].min() > w * 0.5:
                q[q[:, 0] < R_PESC[0] + 1.5 + w * 0.5, 0] += w
                over = q[:, 0].max() - (R_PESC[0] + R_PESC[2] - 0.5)
                if over > 0:
                    q[:, 0] = np.minimum(q[:, 0], R_PESC[0] + R_PESC[2] - 0.5)
        T[i] = q / AT
    return T
