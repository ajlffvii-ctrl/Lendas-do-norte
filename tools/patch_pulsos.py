#!/usr/bin/env python3
"""Acerta o encontro da mao com a manga em src/outfit_data.c e src/outfit_data_f.c.

1. O build_clothes.py tira a pele que a roupa esconde com o braco reto, e sobra uma borda em dentes bem no pulso: quando a mao dobra (o arco
   em pe na mao, por exemplo) os dentes saem da manga. Aqui a borda toda vai para um anel FUNDO metros acima do pulso, preso so ao
   antebraco: a malha tem os mesmos vertices e triangulos, so a ultima fileira fica mais comprida;
2. a ponta da manga copiava os pesos da pele mais perto, e um pedaco dela seguia o polegar: agora segue so o antebraco e um pouco a mao;
3. manga que escorregou na simulacao do tecido (a barra ficou embolada debaixo do pulso, em vez de em volta dele) e esticada de novo: a barra
   vira um anel em volta do pulso e o pano do antebraco se ajeita entre ela e o resto da manga. A sombra da dobra, pintada na textura, da
   lugar a ponta da outra manga (os dois moldes tem o mesmo desenho). Se a barra fica a vista (sem punho dobrado nem bracadeira), uma busca
   mexe os vertices dela ate nenhum triangulo cruzar com a mao, na pose de bind e nas poses com o arco;
4. pele que encosta na manga por dentro recua um pouco, para nao furar o pano.
Rodar depois de build_clothes.py e refaz_niveis.py (leva um minuto; rodar de novo nao muda nada). Uso: python3 patch_pulsos.py [dir_src]"""
import os
import re
import sys

import numpy as np
from scipy.spatial import cKDTree

import assar
import clipc

FUNDO = 0.060                                    # m acima do pulso
RAIO = dict(m=0.0265, f=0.0235)                  # do anel, por dentro de todas as mangas
FOLGA = np.radians(9.0)                          # entre dois vertices vizinhos do anel
MAO_MAX = 0.38                                   # quanto a manga pode seguir a mao
PANO = 0.0045                                    # m entre a pele e o pano
CURTA = 0.020                                    # a barra esticada e mais curta do lado do polegar (m)
POLEGAR = np.array([0, -np.sin(np.radians(19)), np.cos(np.radians(19))])      # lado do polegar na pose de bind
OUTRA_MANGA = {("f", "wool"): ((217, 241), (198.0, 118.1, 168.8, 0.242), (-75, 20))}   # colunas a trocar, contorno do molde, onde esta a outra
ROUPAS = ("hunter", "linen", "wool", "couro", "malha", "aco")
PONTAS = (14, 18, 22, 26, 30, 38, 42, 46, 50, 54)              # pontas de dedo: viraram ossos de junta e do arco
DEDOS = [b for b in list(range(11, 31)) + list(range(35, 55)) if b not in PONTAS]


def lista(t, n):
    m = re.search(r"\b%s\[\d*\] = \{([^;]*)\};" % n, t)
    return m, np.array([float(x.strip().rstrip("f")) for x in m.group(1).split(",") if x.strip()])


def ate_o_pano(o, d, A, B, C, ultimo=False):
    """distancia de o ate o primeiro (ou o ultimo) triangulo na direcao d (inf = nenhum)"""
    e1, e2 = B - A, C - A; h = np.cross(d, e2); a = (e1 * h).sum(1); a = np.where(np.abs(a) < 1e-12, 1e-12, a)
    s = o - A; u = (s * h).sum(1) / a; q = np.cross(s, e1); v = (q @ d) / a; t = (e2 * q).sum(1) / a
    k = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 1e-5)
    return (t[k].max() if ultimo else t[k].min()) if k.any() else np.inf


def nota_manga(P, T, manga, O, eixo):
    """quanto da manga ficou do avesso ou atravessando o pulso (fracao da area)"""
    V = P[T[manga]] - O; C = V.mean(1); s = C @ eixo; k = (s > -0.22) & (s < 0.02); G = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])
    R = C - s[:, None] * eixo; a = np.linalg.norm(G, axis=1); f = ((G * R).sum(1) < 0) | (np.linalg.norm(R, axis=1) < 0.020)
    return float(a[f & k].sum() / a[k].sum())


def estica_manga(P, N, T, w, manga, pele, O, eixo, X, Z):
    """manga embolada (3): devolve quantos vertices mudaram de lugar. manga, pele = triangulos do braco.
    A manga aberta num plano (o pulso no centro, o ombro para fora) com a barra num circulo e o resto dela onde ja esta; os vertices do meio vao
    para a media dos vizinhos, que e uma malha sem dobras. Dai de volta para o braco"""
    lados = {(w[T[i, k]], w[T[i, (k + 1) % 3]]) for i in manga for k in range(3)}; prox = {a: b for a, b in lados if (b, a) not in lados}
    donos = {}
    for v in set(T[manga].ravel()):
        donos.setdefault(w[v], []).append(v)
    pos = {a: P[v[0]].copy() for a, v in donos.items()}; vistos = set(); barra = None
    for a in list(prox):
        laco = []
        while a in prox and a not in vistos:
            vistos.add(a); laco.append(a); a = prox[a]
        if not laco or a != laco[0]:
            continue
        D = np.array([pos[x] for x in laco]) - O; sl = D @ eixo; g = np.arctan2(D @ Z, D @ X); volta = np.angle(np.exp(1j * (np.roll(g, -1) - g))).sum() / (2 * np.pi)
        if -0.06 < sl.min() and sl.max() < 0.06 and abs(volta) < 0.5:
            barra, sb = laco, float(np.median(sl))
    if barra is None:
        return 0
    s = {a: float((q - O) @ eixo) for a, q in pos.items()}; viz = {a: set() for a in pos}
    for a, b in lados:
        viz[a].add(b); viz[b].add(a)
    pe = P[T[pele]]; memo = {}

    def raio(sv, d):
        """por fora do pulso e do antebraco"""
        c = (round(sv, 3), round(float(np.arctan2(d @ Z, d @ X)), 2))
        if c not in memo:
            r = ate_o_pano(O + eixo * sv, d, pe[:, 0], pe[:, 1], pe[:, 2], True); memo[c] = r if np.isfinite(r) else 0.0
        return memo[c]
    passo = np.array([np.linalg.norm(pos[b] - pos[a]) for a, b in zip(barra, barra[1:] + barra[:1])]) + 0.02
    an0 = -2 * np.pi * np.append(0, np.cumsum(passo)[:-1]) / passo.sum(); melhor = None; CIL = 0.045
    for alcance in np.arange(0.020, 0.121, 0.005):
        topo = sb - alcance; livres = [a for a in pos if s[a] > topo and a not in barra]; num = {a: i for i, a in enumerate(livres)}
        A = np.zeros((len(livres), len(livres)))
        for a in livres:
            A[num[a], num[a]] = len(viz[a])
            for b in viz[a]:
                if b in num:
                    A[num[a], num[b]] -= 1
        Ai = np.linalg.inv(A); r0 = np.mean([np.linalg.norm((pos[a] - O) - eixo * s[a]) for a in pos if topo - 0.05 < s[a] <= topo])
        plano = {a: np.exp((sb - s[a]) / CIL + 1j * np.arctan2((pos[a] - O) @ Z, (pos[a] - O) @ X)) for a in pos if a not in num}
        for f in np.arange(0, 2 * np.pi, np.pi / 18):
            plano.update({a: np.exp(1j * (c + f)) for a, c in zip(barra, an0)})
            z = Ai @ np.array([sum((plano[b] for b in viz[a] if b not in num), 0j) for a in livres]); Q = P.copy(); novo = {}
            for a, c in zip(barra, an0 + f):
                d = X * np.cos(c) + Z * np.sin(c); sd = sb - CURTA * max(d @ POLEGAR, 0) ** 1.5
                novo[a] = O + eixo * sd + d * (max(raio(sd, d), raio(sd - 0.01, d)) + 0.0125)
            for a in livres:
                c = np.angle(z[num[a]]); sv = min(sb - CIL * np.log(max(abs(z[num[a]]), 1.0)), sb - 0.004); d = X * np.cos(c) + Z * np.sin(c); k = np.clip((sb - sv) / alcance, 0, 1)
                sv -= CURTA * max(d @ POLEGAR, 0) ** 1.5 * (1 - k)
                novo[a] = O + eixo * sv + d * max(raio(sv, d) + 0.0125, 0.044 * (1 - k) + r0 * k)
            for a, q in novo.items():
                Q[donos[a]] = q
            n = nota_manga(Q, T, manga, O, eixo) + sum(np.linalg.norm(Q[donos[a][0]] - pos[a]) for a in livres) * 0.0004
            if melhor is None or n < melhor[0]:
                melhor = (n, novo)
    novo = melhor[1]
    for a, q in novo.items():
        P[donos[a]] = q
    G = {a: np.zeros(3) for a in novo}
    for i in manga:
        n = np.cross(P[T[i, 1]] - P[T[i, 0]], P[T[i, 2]] - P[T[i, 0]])
        for v in T[i]:
            if w[v] in G:
                G[w[v]] += n
    for a in novo:                                               # a luz de um tubo, com um pouco das pregas
        d = novo[a] - O; d = d - eixo * (d @ eixo); d = d / np.linalg.norm(d); g = G[a] / max(np.linalg.norm(G[a]), 1e-9); d = d + g * 0.5 * max(g @ d, 0)
        N[donos[a]] = np.round(d / np.linalg.norm(d) * 127)
    return sum(len(donos[a]) for a in novo)


def posa(P, wb, ww, M):
    H = np.c_[P, np.ones(len(P))]; k = (ww / 255.0)[:, None]
    return (np.einsum("vij,vj->vi", M[wb[:, 0]], H) * k + np.einsum("vij,vj->vi", M[wb[:, 1]], H) * (1 - k))[:, :3]


def poses(sx, clipes=("WD", "W0", "W1")):
    """matrizes de pele (com os dedos) da pose de bind e do primeiro quadro das poses com o arco na mao"""
    import build_combat as bc
    out = [np.eye(4)[None].repeat(65, 0)]
    for n in clipes:
        S = bc.pronto(n)[2][:1]; q, p, _ = clipc.para_q(S, "m", False)
        H = np.stack([S[0, 10 if i < 15 else 34, :3, :3].T @ S[0, b, :3, :3] for i, b in enumerate(clipc.FING)]); out.append(clipc.matrizes(q, p, clipc.juntas(sx)[1], H)[0])
    return out


def cruza(A, B, T):
    """quantos segmentos A-B atravessam os triangulos T (m, 3, 3)"""
    e1, e2 = (T[:, 1] - T[:, 0])[None], (T[:, 2] - T[:, 0])[None]; d = (B - A)[:, None]; h = np.cross(d, e2); a = (e1 * h).sum(2); a = np.where(np.abs(a) < 1e-14, 1e-14, a)
    s = A[:, None] - T[None, :, 0]; u = (s * h).sum(2) / a; q = np.cross(s, e1); v = (q * d).sum(2) / a; t = (e2 * q).sum(2) / a
    return int(((u >= 0) & (v >= 0) & (u + v <= 1) & (t >= 0) & (t <= 1)).sum())


def arestas(T):
    return np.array(sorted({(min(t[k], t[(k + 1) % 3]), max(t[k], t[(k + 1) % 3])) for t in T for k in range(3)}))


def busca_barra(P, N, T, w, wb, ww, manga, pele, O, eixo, X, Z, sx, passos=5000, semente=4):
    """manga com a barra a vista (3): recozimento simulado nos vertices da ponta (angulo, altura e raio em volta do braco). O custo soma os
    cruzamentos do pano com a pele, o que ficou do avesso, arestas compridas e raios fora do normal"""
    C = P[T].mean(1) - O; s = C @ eixo; R = np.linalg.norm(C - s[:, None] * eixo, axis=1); perto = lambda i, a, b, r: a < s[i] < b and R[i] < r
    m = [i for i in manga if perto(i, -0.13, 0.03, 0.11)]; q = [i for i in pele if perto(i, -0.065, 0.05, 9)]
    vs = sorted(set(w[T[m]].ravel())); num = {a: k for k, a in enumerate(vs)}; donos = [np.nonzero(w == a)[0] for a in vs]; TT = np.array([[num[a] for a in w[T[i]]] for i in m])
    x = np.array([P[d[0]] for d in donos]); pb, pw = np.array([wb[d[0]] for d in donos]), np.array([ww[d[0]] for d in donos]); E, Ep = arestas(TT), arestas(T[q]); us = np.unique(T[q])

    def cil(p):
        d = p - O; a = d @ eixo; r = d - a[..., None] * eixo; return np.arctan2(r @ Z, r @ X), a, np.linalg.norm(r, axis=-1)
    Ms = poses(sx); mao = []
    for M in Ms:
        Y = np.zeros_like(P); Y[us] = posa(P[us], wb[us], ww[us], M); mao.append((Y[Ep[:, 0]], Y[Ep[:, 1]], Y[T[q]]))
    c = np.stack(cil(x), 1); lados = {(t[k], t[(k + 1) % 3]) for t in TT for k in range(3)}; livres = [k for k in range(len(vs)) if c[k, 1] > -0.056]
    barra = np.array(sorted({v for a, b in lados if (b, a) not in lados for v in (a, b) if c[v, 1] > -0.05})); meio = np.array([k for k in livres if k not in set(barra)])

    def custo(x):
        n = 0
        for M, (A, B, Tp) in zip(Ms, mao):
            Y = posa(x, pb, pw, M); n += cruza(A, B, Y[TT]) + cruza(Y[E[:, 0]], Y[E[:, 1]], Tp)
        t = x[TT]; G = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); D = t.mean(1) - O; D = D - (D @ eixo)[:, None] * eixo; ar = np.linalg.norm(G, axis=1); _, a, r = cil(x)
        return (n + 60 * ar[(G * D).sum(1) < 0].sum() / ar.sum() + 3e3 * np.clip(0.00012 - ar, 0, 1).sum() + 0.10 * ((np.linalg.norm(x[E[:, 0]] - x[E[:, 1]], axis=1) / 0.045) ** 4).sum()
                + 0.4 * ((np.clip(r - 0.047, 0, 1) / 0.01) ** 2).sum() + 0.5 * ((np.clip(0.036 - r, 0, 1) / 0.004) ** 2).sum()
                + (1.2 * (np.clip(a[barra] - 0.002, 0, 1) / 0.004) ** 2 + 0.25 * ((a[barra] + 0.008) / 0.008) ** 2).sum() + 2.0 * ((np.clip(a[meio] + 0.008, 0, 1) / 0.006) ** 2).sum()), n
    rng = np.random.default_rng(semente); (f, n0), n = custo(x), 0
    for i in range(passos):
        u = 1 - i / passos; k = livres[rng.integers(len(livres))]; g = c[k] + rng.normal(size=3) * (0.35, 0.005, 0.003) * (0.15 + 0.85 * u); g[1] = min(g[1], 0.004); g[2] = np.clip(g[2], 0.032, 0.060)
        y = x.copy(); y[k] = O + eixo * g[1] + (X * np.cos(g[0]) + Z * np.sin(g[0])) * g[2]; fy, ny = custo(y)
        if fy < f or rng.random() < np.exp(-(fy - f) / max(3.0 * u * u, 1e-6)):
            x, f, n, c[k] = y, fy, ny, g
    print("   barra a vista: %d cruzamentos com a pele antes da busca, %d depois" % (n0, n)); G = np.zeros_like(x); t = x[TT]; g = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    for k in range(3):
        np.add.at(G, TT[:, k], g)
    for k in livres:
        d = x[k] - O; d = d - eixo * (d @ eixo); d = d / np.linalg.norm(d); g = G[k] / max(np.linalg.norm(G[k]), 1e-9); d = d + g * 0.5 * max(g @ d, 0); P[donos[k]] = x[k]; N[donos[k]] = np.round(d / np.linalg.norm(d) * 127)


def limpa_textura(t, pre, colunas, molde, outra):
    m = re.search(r"\b%sgs\[\d*\][^=]*= \{([^;]*)\};" % pre, t); gs = np.array([int(x) for x in m.group(1).split(",") if x.strip()], np.uint8)
    pal = np.array([int(x, 16) for x in re.search(r"\b%spal\[256\] = \{([^;]*)\};" % pre, t).group(1).replace("\n", " ").split(",") if x.strip()])
    pal = np.stack([pal & 255, pal >> 8 & 255, pal >> 16 & 255], 1).astype(float); CAB = 96
    idx = gs[CAB:CAB + 65536].reshape(256, 256).copy(); img = pal[idx]; novo = img.copy()
    for x in range(*colunas):
        k = np.clip((x - colunas[0]) / 7.0, 0, 1); k = k * k * (3 - 2 * k); x0, y0, y1, inc = molde
        for y in range(int(y0 + (x - x0) * inc) - 2, int(y1 - (x - x0) * inc) + 3):
            novo[y, x] = img[y, x] * (1 - k) + img[y + outra[1], x + outra[0]] * k
    mudou = np.abs(novo - img).max(2) > 0.5; tr = cKDTree(pal); idx[mudou] = tr.query(novo[mudou])[1]; img = pal[idx]; o = CAB + 65536
    gs[CAB:o] = idx.ravel()
    for a in assar.mips(img, pal):
        gs[o + CAB:o + CAB + a.size] = a.ravel(); o += CAB + a.size
    return t[:m.start(1)] + "\n" + "".join(" " + ",".join("%d" % v for v in gs[i:i + 64]) + ",\n" for i in range(0, len(gs), 64)) + t[m.end(1):]


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    for sx, arq in (("m", "outfit_data.c"), ("f", "outfit_data_f.c")):
        arq = os.path.join(src, arq); t = open(arq).read(); J = np.array(clipc.juntas(sx)[1])
        for o in ROUPAS:
            pre = "of_%s_%s_" % (sx, o)
            P = lista(t, pre + "pos")[1].reshape(-1, 3); wb = lista(t, pre + "wb")[1].astype(int).reshape(-1, 2); ww = lista(t, pre + "ww")[1].astype(int)
            N = lista(t, pre + "nrm")[1].reshape(-1, 3); T = lista(t, pre + "tri0")[1].astype(int).reshape(-1, 3)
            fl, rg = lista(t, pre + "flg0")[1].astype(int), lista(t, pre + "reg0")[1].astype(int)
            pele = (fl & (8 | 64 | 32)) == 8 if o != "aco" else ((fl & (8 | 64 | 32)) == 0) & (rg == 4)      # a mao; na de aco, a luva
            w = np.unique(np.round(P * 20000).astype(np.int64), axis=0, return_inverse=True)[1].ravel()
            n = 0; vira = 0; polegar = 0; fura = 0; torta = 0
            for mao, braco, sg in ((10, 9, 1), (34, 33, -1)):
                eixo = J[mao] - J[braco]; eixo = eixo / np.linalg.norm(eixo)
                q = [i for i in np.nonzero(pele)[0] if (P[T[i]].mean(0) - J[mao]) @ eixo > -0.20 and P[T[i], 0].mean() * sg > 0]
                # so o pedaco que tem dedos
                pai = {}

                def raiz(a):
                    while pai.setdefault(a, a) != a:
                        a = pai[a]
                    return a
                for i in q:
                    a, b, c = (raiz(x) for x in w[T[i]]); pai[b] = a; pai[raiz(c)] = a
                boas = {raiz(w[v]) for i in q for v in T[i] if np.isin(wb[v], DEDOS).any()}
                q = [i for i in q if raiz(w[T[i, 0]]) in boas]
                lados = {(w[T[i, k]], w[T[i, (k + 1) % 3]]) for i in q for k in range(3)}; prox = {a: b for a, b in lados if (b, a) not in lados}
                usados = {}; outros = set(np.delete(T, q, 0).ravel())
                for v in set(T[q].ravel()):
                    usados.setdefault(w[v], []).append(v)
                X = np.cross(eixo, [0, 0, 1.0]); X = X / np.linalg.norm(X); Z = np.cross(eixo, X); vistos = set()
                for a in list(prox):
                    laco = []
                    while a not in vistos:                    # a borda, vertice por vertice
                        vistos.add(a); laco.append(a); a = prox[a]
                    if not laco:
                        continue
                    D = np.array([P[usados[a][0]] for a in laco]) - J[mao]; s = D @ eixo; R = D - s[:, None] * eixo
                    assert s.max() < 0.02 and a == laco[0], (sx, o, mao)
                    if np.abs(s + FUNDO).max() < 2e-4 and np.linalg.norm(R, axis=1).max() < RAIO[sx] + 2e-4:
                        continue                              # ja esta esticada
                    g = np.unwrap(np.arctan2(R @ Z, R @ X)); volta = np.round((g[-1] - g[0] + np.angle(np.exp(1j * (g[0] - g[-1])))) / (2 * np.pi)); assert abs(volta) == 1
                    g = g * volta                             # os dentes vao e voltam: em volta do anel eles ficam em ordem
                    for _ in range(400):
                        falta = np.maximum(FOLGA - (np.append(g[1:], g[0] + 2 * np.pi) - g), 0) * 0.5; g = g - falta + np.roll(falta, 1)
                    for a, c in zip(laco, g * volta):
                        for v in usados[a]:
                            assert v not in outros, (o, v)
                            d = X * np.cos(c) + Z * np.sin(c); P[v] = J[mao] - eixo * FUNDO + d * RAIO[sx]; wb[v] = braco; ww[v] = 255; N[v] = np.round(d * 127); n += 1
                camisa = [i for i in np.nonzero((fl == 66) & (rg == 5))[0] if P[T[i], 0].mean() * sg > 0.15]
                esticou = estica_manga(P, N, T, w, camisa, q, J[mao], eixo, X, Z) if camisa else 0; torta += esticou
                # a manga nao segue os dedos, e a mao so um pouco
                aux = [b for b in DEDOS if (b < 32) == (mao == 10)]; pano = set(T[~pele].ravel()) - set(T[pele].ravel())
                for v in pano:
                    if not np.isin(wb[v], aux + [mao]).any() or (P[v] - J[mao]) @ eixo > 0.09:
                        continue
                    pa = sum(x for b, x in ((wb[v, 0], ww[v]), (wb[v, 1], 255 - ww[v])) if b == braco); outro = 255 - pa
                    novo = min(outro, int(255 * MAO_MAX)) if o != "aco" else outro
                    if (wb[v].tolist(), int(ww[v])) != ([braco, mao], 255 - novo):
                        polegar += int(np.isin(wb[v], aux).any()); wb[v] = (braco, mao); ww[v] = 255 - novo

                def recua():                                  # a pele por dentro do pano
                    k = 0; M = P[T[~pele]]; M = M[np.abs((M.mean(1) - J[mao]) @ eixo) < 0.16]
                    for v in set(T[q].ravel()):
                        D = P[v] - J[mao]; s = D @ eixo; R = D - s * eixo; r = np.linalg.norm(R)
                        if s > -0.004:
                            continue
                        lim = ate_o_pano(J[mao] + s * eixo, R / r, M[:, 0], M[:, 1], M[:, 2]) - PANO
                        if r > lim + 1e-4:
                            P[v] = J[mao] + s * eixo + R / r * max(lim, 0.008); k += 1
                    return k
                fura += recua()
                if esticou and o == "wool":                   # nas outras a barra fica dentro do punho dobrado ou da bracadeira
                    busca_barra(P, N, T, w, wb, ww, camisa, q, J[mao], eixo, X, Z, sx); fura += recua()
                A, B, C = (P[T[q][:, k]] for k in range(3)); G = np.cross(B - A, C - A); M = (A + B + C) / 3 - J[mao]; s = M @ eixo
                R = M - s[:, None] * eixo; vira += int((((G * R).sum(1) < 0) & (s < -0.002)).sum())
            print("%s %-7s %3d vertices da borda para dentro da manga, %d do pano soltos dos dedos, %d de manga embolada, %d da pele recuados; %d triangulos virados" % (sx, o, n, polegar, torta, fura, vira))

            if torta and (sx, o) in OUTRA_MANGA:
                t = limpa_textura(t, pre, *OUTRA_MANGA[sx, o])

            def grava(nome, X, fmt, por):
                nonlocal t
                m = lista(t, pre + nome)[0]; v = [fmt(x) for x in X.ravel()]
                t = t[:m.start(1)] + "\n" + "".join(" " + ",".join(v[i:i + por]) + ",\n" for i in range(0, len(v), por)) + t[m.end(1):]
            grava("pos", P, lambda x: "%.5ff" % x, 12); grava("wb", wb, lambda x: "%d" % x, 24); grava("ww", ww, lambda x: "%d" % x, 24); grava("nrm", N, lambda x: "%d" % x, 24)
        open(arq, "w").write(t)


if __name__ == "__main__":
    main()
