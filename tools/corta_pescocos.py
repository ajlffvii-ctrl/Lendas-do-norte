#!/usr/bin/env python3
"""Roupas (src/outfit_data*.c): tira a pele de pescoco que vinha com cada uma (o pescoco e o colo agora sao parte da cabeca, em
src/cabeca_data.c, uma pele so ate debaixo da gola) e afasta um pouco o pano onde essa pele encostaria nele, conferindo em 36 poses do
jogo (tools/poses_gola.npz: ossos do tronco em cada pose). Nao faz nada se ja estiver feito.

Uso: python3 tools/corta_pescocos.py   (depois de build_clothes.py e build_cabecas.py)"""
import copy
import os
import re
import sys

import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_humans as bh      # noqa: E402
import cabeca_malha as cm      # noqa: E402
import cabeca_pele as cp       # noqa: E402
import geo                     # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARCA = "/* pescoco tirado por tools/corta_pescocos.py */\n"
FOLGA = 0.0025                                       # pano pelo menos isto acima da pele
PESCOCO, CABECA = 5, 6                               # ossos neck_01 e Head
# golas altas, rentes ao pescoco: quanto a parte de tras delas anda com ele (a de aco do homem ja andava)
GOLA_EM_PE = {"f_aco": 0.7, "f_wool": 0.8, "f_linen": 0.6, "f_couro": 0.7, "m_wool": 0.7, "m_linen": 0.6, "m_couro": 0.4}
# camisas com a borda baixa na nuca, deixando ver a pele por baixo da gola virada: ate onde ela sobe (distancia do pe do pescoco)
SOBE = {"m_hunter": 0.007, "f_linen": 0.002}
FUNDO = 0.013                                        # pano mais fundo que isto nao e gola (e o outro lado do pescoco)


def acha(txt, nome):
    return re.search(r"\b%s\[[^\]]*\][^=;]*= \{(.*?)\};" % nome, txt, re.S)


def arr(txt, nome):
    m = acha(txt, nome)
    return None if m is None else np.array([float(x.strip().rstrip("f")) for x in m.group(1).split(",") if x.strip()])


def poe(txt, nome, v, por=24, fmt="%d"):
    """troca o conteudo de um array (e o tamanho)"""
    v = [fmt % x for x in np.asarray(v).ravel()]
    corpo = "\n" + ",\n".join("    " + ",".join(v[i:i + por]) for i in range(0, len(v), por)) + "\n"
    return re.sub(r"(\b%s)\[[^\]]*\]([^=;]*= \{)(.*?)(\};)" % nome, lambda m: "%s[%d]%s%s%s" % (m.group(1), len(v), m.group(2), corpo, m.group(4)), txt, count=1, flags=re.S)


class Pele:
    """pescoco e colo de uma cabeca, com pontos espalhados em cada triangulo"""

    def __init__(s, cab, x, lod, y0, ca):
        n = "cab_%s%d" % (x, lod); s.P = arr(cab, n + "_pos").reshape(-1, 3); s.N = arr(cab, n + "_nrm").reshape(-1, 3) / 127.0
        s.B = arr(cab, n + "_wb").astype(int).reshape(-1, 2); s.w = arr(cab, n + "_ww") / 255.0
        T = arr(cab, n + "_tri").astype(int).reshape(-1, 3); s.T = T[((arr(cab, n + "_flg").astype(int) & 8) > 0) & (s.P[T][:, :, 1].min(1) < y0)]
        s.b, s.fino = [np.array([(i / k, j / k, (k - i - j) / k) for i in range(k + 1) for j in range(k + 1 - i)]) for k in (5, 9)]
        # bem acima da base do pescoco nao conta: ali a gola so encosta a beirada de cima nele
        s.anel, s.fem = ca.anel, ca.fem; s.vale = s.baixo(s.pontos(s.P, s.N)[0])

    def baixo(s, q):
        d, i = cKDTree(s.anel).query(q); return (q[:, 1] < s.anel[i][:, 1]) | (d < 0.012)

    def pontos(s, P, N, b=None):
        b = s.b if b is None else b; q = np.einsum("sk,tkc->tsc", b, P[s.T]).reshape(-1, 3); n = np.einsum("sk,tkc->tsc", b, N[s.T]).reshape(-1, 3)
        return q, n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def leva(M, P, B, w, N=None):
    """pose: pontos (e normais) presos a dois ossos"""
    A = M[B[:, 0]] * w[:, None, None] + M[B[:, 1]] * (1 - w)[:, None, None]
    Q = np.einsum("nij,nj->ni", A[:, :, :3], P) + A[:, :, 3]
    return Q if N is None else (Q, np.einsum("nij,nj->ni", A[:, :, :3], N))


def falta(P, B, w, T, pele, poses):
    """quanto falta para o pano ficar FOLGA acima de cada ponto da pele (quase todas as poses), e o triangulo de fora em cada um"""
    R = []; tri = uv = None
    for M in poses:
        Q, N = pele.pontos(*leva(M, pele.P, pele.B, pele.w, pele.N)); F = leva(M, P, B, w)
        t, d, u = geo.BVH(F, T).rays(Q + N * 0.05, -N, 0.0, 0.05 + FUNDO); alt = 0.05 - d
        R.append(np.where(t >= 0, np.maximum(FOLGA - alt, 0), 0))
        if tri is None:
            tri, uv = t, u
    R = np.array(R) * pele.vale; return np.maximum(np.percentile(R, 85, axis=0), R[0]), tri, uv


def afasta(P, B, w, listas, peles, poses, limite=0.007):
    """empurra o pano para fora da pele, com o que estiver em volta (todas as camadas da gola juntas)"""
    P = P.copy(); P0 = P.copy(); antes = depois = 0.0
    for volta in range(5):
        D = np.zeros(len(P)); V = np.zeros((len(P), 3))
        for T, pele in listas:
            r, tri, uv = falta(P, B, w, T, peles[pele], poses); antes = max(antes, r.max()) if volta == 0 else antes
            q, n = peles[pele].pontos(peles[pele].P, peles[pele].N); k = np.where((r > 0.0004) & (tri >= 0))[0]
            for j in k:
                b = np.array([1 - uv[j].sum(), uv[j][0], uv[j][1]]); a = r[j] * b / (b @ b)
                for v, m in zip(T[tri[j]], a):
                    if m > D[v]:
                        D[v] = m; V[v] = n[j]
        k = np.where(D > 0)[0]
        if not len(k) or volta == 4:
            depois = max([0] + [falta(P, B, w, T, peles[p], poses)[0].max() for T, p in listas]); break
        d, i = cKDTree(P[k]).query(P, k=min(8, len(k)), distance_upper_bound=0.030); d, i = d.reshape(len(P), -1), i.reshape(len(P), -1)
        m = np.where(np.isfinite(d), D[k][np.minimum(i, len(k) - 1)] * np.exp(-(np.where(np.isfinite(d), d, 1) / 0.016) ** 2), 0); j = m.argmax(1); r = np.arange(len(P))
        P += V[k][np.minimum(i[r, j], len(k) - 1)] * (m[r, j] * 0.8)[:, None]
        q = P - P0; l = np.linalg.norm(q, axis=1); P = P0 + q * np.minimum(1, limite / np.maximum(l, 1e-9))[:, None]
    return P, antes, depois, np.linalg.norm(P - P0, axis=1).max()


def pedacos(P, T):
    """numero do pedaco solto a que cada triangulo pertence"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    _, iv = np.unique(np.round(P, 4), axis=0, return_inverse=True); g = iv.ravel()[T]; n = g.max() + 1
    return connected_components(coo_matrix((np.ones(2 * len(T)), (np.r_[g[:, 0], g[:, 1]], np.r_[g[:, 1], g[:, 2]])), shape=(n, n)), directed=False)[1][g[:, 0]]


def gola_e_pano(P, T, R, ca):
    """triangulos da gola (pedaco pequeno que da quase a volta toda no pescoco) e da camisa ou cota"""
    ny = bh.J(ca.ch, "neck_01")[1]; d = cm.colo_lugar(P, ca.anel, ca.fem)[1]; pc = pedacos(P, T); gola = np.zeros(len(T), bool); pano = np.zeros(len(T), bool)
    for k in np.unique(pc):
        m = pc == k; v = np.unique(T[m]); q = v[(d[v] < 0.06) & (P[v][:, 1] > ny - 0.12)]
        if len(q) > 7 and m.sum() <= 170 and P[v][:, 1].min() > ny - 0.16 and np.abs(P[v][:, 0]).max() < 0.2 and len(np.unique(volta(P[q], ca) // 30)) >= 8:
            gola |= m
        elif m.sum() > 150 and R[m][0] in (5, 7):
            pano |= m
    return gola, pano


def volta(q, ca):
    """angulo em volta do pescoco: 0 = frente, + para a esquerda do personagem"""
    return np.degrees(np.arctan2(q[:, 0], q[:, 2] - cm.COLO_EIXO[ca.fem]))


def abaixo(P, ca):
    """distancia da base do pescoco com sinal: + para o lado do colo, - subindo no pescoco"""
    d, i = cKDTree(ca.anel).query(P); return np.where(P[:, 1] > ca.anel[i][:, 1], -d, d)


def contorno(P, T, ca, ang, lado, pele):
    """ate onde vai um pano em cada angulo em volta do pescoco (distancia com sinal, medida na pele embaixo dele): lado 1 = beirada de baixo da
    gola, -1 = borda de cima da camisa. 9 ou -9 onde nao tem"""
    qp, np_ = pele.pontos(pele.P, pele.N, pele.fino); ar = cKDTree(qp)
    e = np.unique(np.sort(np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1), axis=0); A, D = volta(P, ca), abaixo(P, ca); r = np.full(len(ang), -9.0 * lado)
    a0, da = A[e[:, 0]], (A[e[:, 1]] - A[e[:, 0]] + 180) % 360 - 180
    for i, c in enumerate(ang):
        x = (c - a0 + 180) % 360 - 180; k = np.where((np.abs(da) > 1e-6) & (x * np.sign(da) >= 0) & (np.abs(x) <= np.abs(da)))[0]
        if len(k):
            u = (x[k] / da[k])[:, None]; q = P[e[k, 0]] * (1 - u) + P[e[k, 1]] * u; j = ar.query(q)[1]; v = abaixo(qp[j], ca)
            r[i] = v.max() if lado > 0 else np.where(((q - qp[j]) * np_[j]).sum(1) > 0.0004, v, 9.0).min()          # camisa por dentro do pescoco nao cobre nada
    return r


ANG = np.arange(-180, 180, 4.0)


def no_angulo(tab, a):
    return np.interp(a, np.r_[ANG, 180.0], np.r_[tab, tab[0]])


def pele_a_vista(P, B, w, T, gola, pele, M, ca, quanto=0.08):
    """pontos do colo que alguem ve de fora, de lado ou por tras, entre a gola e a camisa. quanto: parte das direcoes (mais ou menos na
    horizontal, daquele lado) de onde o ponto aparece"""
    q, _ = pele.pontos(pele.P, pele.N, pele.fino); a = cm.colo_lugar(q, ca.anel, ca.fem)[0]; an = volta(q, ca); s = abaixo(q, ca)
    k = np.where((a > 40) & (s > no_angulo(contorno(P, T[gola], ca, ANG, 1, pele), an) - 0.003) & (s < 0.05) & (s > -0.02))[0]
    Qv, Nv = leva(M, pele.P, pele.B, pele.w, pele.N); Q, N = pele.pontos(Qv, Nv, pele.fino); F = leva(M, P, B, w); az, el = [np.radians(x).ravel() for x in np.meshgrid(np.linspace(-32, 32, 9), (-24, -12, 0, 10, 20))]
    az = az[None] + np.radians(an[k])[:, None]; D = np.stack([np.sin(az) * np.cos(el), np.broadcast_to(np.sin(el), az.shape), np.cos(az) * np.cos(el)], -1); m = np.einsum("krc,kc->kr", D, N[k]) > 0.08; i, r = np.where(m)
    tri = geo.BVH(np.vstack([F, Qv]), np.vstack([T, pele.T + len(F)])).rays(Q[k][i] + N[k][i] * 0.0008, D[i, r], 0.0, 1.5)[0]; ve = np.bincount(i[tri < 0], minlength=len(k)) / len(el)
    return q[k[ve > quanto]]


def bordas(P, T):
    """vertices da beirada de um pedaco (a emenda da textura nao conta)"""
    _, iv = np.unique(np.round(P, 4), axis=0, return_inverse=True); iv = iv.ravel(); G = iv[T]
    u, n = np.unique(np.sort(np.vstack([G[:, [0, 1]], G[:, [1, 2]], G[:, [2, 0]]]), 1), axis=0, return_counts=True)
    return np.where(np.isin(iv, u[n == 1].ravel()) & np.isin(np.arange(len(P)), T))[0]


def acompanha(P, B, w, listas, pele, ca, quanto, alto=0.030):
    """atras, a parte de cima da gola passa a andar com o pescoco (os mesmos ossos da pele que esta junto dela); embaixo e na frente ela
    continua presa na roupa. Antes, correndo ou lutando, o pescoco se inclinava e a nuca furava a gola"""
    B, w = B.copy(), w.copy(); v = np.unique(np.concatenate([T[gola_e_pano(P, T, R, ca)[0]].ravel() for T, R in listas])).astype(int)
    if not len(v):
        return B, w

    def denso(B, w):
        W = np.zeros((len(B), 65)); i = np.arange(len(B)); np.add.at(W, (i, B[:, 0]), w); np.add.at(W, (i, B[:, 1]), 1 - w); return W
    tri, bc, _ = geo.BVH(pele.P, pele.T).closest(P[v]); q = np.einsum("nk,nkb->nb", bc, denso(pele.B, pele.w)[pele.T[tri]])
    q[:, PESCOCO] += q[:, CABECA]; q[:, CABECA] = 0                              # nao vira junto com a cabeca
    t = (quanto * cp.ss(0.0, alto, P[v][:, 1] - ca.anel[cKDTree(ca.anel).query(P[v])[1]][:, 1]) * cp.ss(80, 130, np.abs(volta(P[v], ca))))[:, None]; W = denso(B[v], w[v]) * (1 - t) + q * t
    o = np.argsort(-W, axis=1)[:, :2]; i = np.arange(len(v)); a, b = W[i, o[:, 0]], W[i, o[:, 1]]; B[v] = o; w[v] = a / (a + b)
    return B, w


def fecha(P, B, w, listas, pele, M, ca, tudo):
    """frestas entre a gola e a camisa, por onde aparecia pele do lado de fora. Primeiro a borda de cima da camisa e costurada na gola (o
    ponto vai para o mais perto da gola e anda junto com ela, nos mesmos ossos); o que sobrar fica para entra_na_gola.
    tudo: costura a volta inteira (gola em pe com a camisa por fora)"""
    P, B, w = P.copy(), B.copy(), w.copy(); ny = bh.J(ca.ch, "neck_01")[1]; feito = set()
    for T, R in listas:
        gola, pano = gola_e_pano(P, T, R, ca)
        if not gola.any() or not pano.any():
            continue
        vista = pele_a_vista(P, B, w, T, gola, pele, M, ca)
        if len(vista) < 3 and not tudo:
            continue
        k = bordas(P, T[pano]); a, d = cm.colo_lugar(P[k], ca.anel, ca.fem)
        k = k[(a > 38) & (d < 0.075) & (P[k][:, 1] > ny - 0.10) & (tudo | (cKDTree(vista).query(P[k])[0] < 0.030 if len(vista) else False))]; k = np.array([i for i in k if i not in feito], int)
        if len(k):
            g = geo.BVH(P, T[gola]); tri, bc, dist = g.closest(P[k]); q = g.point(tri, bc); vg = T[gola][tri, bc.argmax(1)]; dentro = np.c_[-q[:, 0], np.zeros(len(q)), cm.COLO_EIXO[ca.fem] - q[:, 2]]
            q = q + dentro / np.maximum(np.linalg.norm(dentro, axis=1, keepdims=True), 1e-9) * 0.0003; bom = dist < 0.013
            P[k[bom]] = q[bom]; B[k[bom]] = B[vg[bom]]; w[k[bom]] = w[vg[bom]]; feito |= set(k[bom])
    return P, B, w, len(feito)


def solta_camisa(P, B, w, listas, pele, M, ca, poses, limite=0.009):
    """a camisa que passa por dentro do pescoco logo abaixo da gola (a gola nao toca a pele ali e deixa ver por baixo dela): so nesses
    lugares, a camisa sozinha tem de ficar acima da pele"""
    n = 0
    for T, R in listas:
        gola, pano = gola_e_pano(P, T, R, ca)
        if not gola.any() or not pano.any():
            continue
        for _ in range(3):
            vista = pele_a_vista(P, B, w, T, gola, pele, M, ca, 0.04)
            if not len(vista):
                break
            aqui = copy.copy(pele); aqui.vale = cKDTree(vista).query(pele.pontos(pele.P, pele.N)[0])[0] < 0.018; Q, _, _, mx = afasta(P, B, w, [(T[pano], 0)], [aqui], poses, limite)
            if mx < 0.0003:
                break
            so = np.zeros(len(P), bool); so[T[pano]] = True; P = np.where(so[:, None], Q, P); n = max(n, mx)
    return P, n


def entra_na_gola(c, B, w, niv, cont, pele, M, ca, quanto=0.004):
    """onde ainda aparece pele entre a gola e a camisa, a borda da camisa sobe pela pele ate ficar por baixo da gola; se entre dois pontos da
    borda ela ainda corta caminho por fora, ganha um ponto novo ali (o triangulo da beirada vira dois). -> muda c, niv, cont; devolve B, w,
    pontos movidos, pontos novos"""
    qp, np_ = pele.pontos(pele.P, pele.N, pele.fino); ar, an_ = cKDTree(qp), cKDTree(ca.anel); ny = bh.J(ca.ch, "neck_01")[1]; mexeu, novos = set(), 0
    listas = lambda: [(niv[k][0][:cont[l][1]], niv[k][2][:cont[l][1]]) for l, k in ((0, 0), (1, 1)) if cont[l][1]]

    def sobe(p, alvo, P, Tg):
        """anda pela pele, para cima, ate a distancia alvo da base do pescoco; fica entre a pele e a gola"""
        for _ in range(60):
            if abaixo(p[None], ca)[0] <= alvo:
                break
            _, j = ar.query(p); r = ca.anel[an_.query(p)[1]] - p if abaixo(p[None], ca)[0] > 0.0015 else np.array([0.0, 1.0, 0.0]); r = r - np_[j] * (r @ np_[j]); p = p + r / max(np.linalg.norm(r), 1e-9) * 0.0006
        _, j = ar.query(p); q = p - np_[j] * ((p - qp[j]) @ np_[j]); t, d, _ = geo.BVH(P, Tg).rays(q[None], np_[j][None], 0.0, 0.03); return q + np_[j] * (np.clip(d[0] * 0.6, 0.0012, 0.0040) if t[0] >= 0 else 0.0030)

    for _ in range(14):
        achou = False
        for T, R in listas():
            P = c["pos"]; gola, pano = gola_e_pano(P, T, R, ca)
            if not gola.any() or not pano.any():
                continue
            vista = pele_a_vista(P, B, w, T, gola, pele, M, ca)
            if len(vista) < 3:
                continue
            Tg, Tp = T[gola], T[pano]; av, sv = volta(vista, ca), abaixo(vista, ca); S = contorno(P, Tp, ca, ANG, -1, pele)
            V = np.array([sv[np.abs((av - x + 180) % 360 - 180) < 7].min(initial=9) for x in ANG]); falta = np.where((np.abs(ANG) > 40) & (V < 8) & (S < 8), S - (V - 0.002), -1)      # a camisa acaba antes da pele que se ve
            V = np.array([V[np.abs((ANG - x + 180) % 360 - 180) < 13].min() for x in ANG])
            if falta.max() <= 0:
                continue
            # os pontos da borda que ja existem sobem primeiro
            k = bordas(P, Tp); s = abaixo(P[k], ca); an = volta(P[k], ca); k = k[(np.abs(an) > 38) & (s < 0.05) & (P[k][:, 1] > ny - 0.10)]; ang_ruim = ANG[falta > 0]; vg = np.unique(Tg); ag = cKDTree(P[vg]); subiu = 0
            for i in k:
                x = volta(P[i:i + 1], ca)[0]; alvo = no_angulo(V, x) - quanto
                if (np.abs((ang_ruim - x + 180) % 360 - 180) < 12).any() and alvo < 1 and abaixo(P[i:i + 1], ca)[0] > alvo + 0.0015 and i not in mexeu:
                    P[i] = sobe(P[i], alvo, P, Tg); g = vg[ag.query(P[i])[1]]; B[i] = B[g]; w[i] = w[g]; mexeu.add(i); subiu += 1
            if subiu:
                achou = True; continue
            # ponto novo na aresta da borda, no angulo onde falta mais
            x = ANG[falta.argmax()]; _, iv = np.unique(np.round(P, 4), axis=0, return_inverse=True); iv = iv.ravel(); cta = {}
            for t in Tp:
                for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
                    cta.setdefault((min(iv[a], iv[b]), max(iv[a], iv[b])), []).append((a, b))
            melhor = None
            for v in cta.values():
                a, b = v[0]; A, C = volta(P[[a, b]], ca); d = (C - A + 180) % 360 - 180; y = (x - A + 180) % 360 - 180
                if len(v) == 1 and abs(d) > 3 and y * d > 0 and abs(y) < abs(d) and max(abaixo(P[[a, b]], ca)) < 0.05:
                    u = y / d; h = abaixo((P[a] * (1 - u) + P[b] * u)[None], ca)[0]
                    if melhor is None or h < melhor[0]:
                        melhor = (h, a, b, float(np.clip(u, 0.2, 0.8)))
            if melhor is None:
                continue
            _, a, b, u = melhor; n = cont[0][0]; p = sobe(P[a] * (1 - u) + P[b] * u, V[falta.argmax()] - quanto, P, Tg); g = vg[ag.query(p)[1]]; osso, peso = B[g].copy(), w[g]
            for f in ("pos", "nrm", "vcol", "uv"):
                c[f] = np.insert(c[f], n, c[f][a] * (1 - u) + c[f][b] * u, axis=0)
            c["pos"][n] = p; B, w = np.insert(B, n, osso, axis=0), np.insert(w, n, peso); a, b = a + (a >= n), b + (b >= n); mexeu = {i + (i >= n) for i in mexeu} | {n}
            for q, (Tk, F, Rk) in niv.items():
                Tk = Tk + (Tk >= n); i = np.where((Tk == a).any(1) & (Tk == b).any(1))[0]
                if len(i) == 1:
                    i = i[0]; t1, t2 = Tk[i].copy(), Tk[i].copy(); t1[t1 == b] = n; t2[t2 == a] = n; Tk[i] = t1; Tk, F, Rk = np.insert(Tk, i + 1, t2, axis=0), np.insert(F, i + 1, F[i]), np.insert(Rk, i + 1, Rk[i])
                    for l in {0: (0, 3), 1: (1,), 2: (2,)}[q]:
                        cont[l][1] += int(i < cont[l][1])
                niv[q] = [Tk, F, Rk]
            for l in range(4):
                cont[l][0] += int(cont[l][1] > 0)
            novos += 1; achou = True; break
        if not achou or novos >= 8:
            break
    return B, w, len(mexeu), novos


def levanta_borda(P, listas, pele, ca, lado, limite=0.008):
    """a beirada de cima da camisa tem poucos pontos e, entre dois deles, cortava caminho por dentro do pescoco: os pontos se afastam da pele o
    que faltar para a aresta inteira ficar por fora (debaixo da gola). lado: angulos (de, ate) em volta do pescoco"""
    P = P.copy(); P0 = P.copy(); q, n = pele.pontos(pele.P, pele.N, pele.fino); ar = cKDTree(q); t = np.linspace(0, 1, 9)[:, None]
    _, iv = np.unique(np.round(P, 4), axis=0, return_inverse=True); iv = iv.ravel()
    for _ in range(6):
        D = {}
        for T, R in listas:
            pano = gola_e_pano(P, T, R, ca)[1]; Tp = T[pano]; k = bordas(P, Tp); s = volta(P, ca); d = cm.colo_lugar(P, ca.anel, ca.fem)[1]; bom = np.zeros(len(P), bool); bom[k] = (s[k] > lado[0]) & (s[k] < lado[1]) & (d[k] < 0.03)
            for a, b in {tuple(sorted(e)) for tr in Tp for e in ((tr[0], tr[1]), (tr[1], tr[2]), (tr[2], tr[0])) if bom[e[0]] and bom[e[1]]}:
                p = P[a] * (1 - t) + P[b] * t; _, j = ar.query(p); f = 0.0015 - ((p - q[j]) * n[j]).sum(1).min()
                if f > 0:
                    for v in (a, b):
                        if f > D.get(iv[v], (0,))[0]:
                            D[iv[v]] = (f, n[ar.query(P[v])[1]])
        if not D:
            break
        for i in range(len(P)):
            if iv[i] in D:
                P[i] = P[i] + D[iv[i]][1] * D[iv[i]][0] * 0.7
        r = P - P0; l = np.linalg.norm(r, axis=1); P = P0 + r * np.minimum(1, limite / np.maximum(l, 1e-9))[:, None]
    return P


def esconde_alca(P, B, w, listas, M, ca):
    """a alca da bolsa passa por baixo da gola virada; na frente, onde ela furava a ponta da gola, desce um pouco"""
    P = P.copy(); b = np.array([(i / 6, j / 6, (6 - i - j) / 6) for i in range(7) for j in range(7 - i)])
    for _ in range(4):
        D = np.zeros(len(P)); V = np.zeros((len(P), 3)); F = leva(M, P, B, w)
        for T, R in listas:
            Tg = T[gola_e_pano(P, T, R, ca)[0]]; k = np.where((R == 4) & (cm.colo_lugar(P[T].mean(1), ca.anel, ca.fem)[1] < 0.10) & (P[T][:, :, 1].min(1) > ca.anel[:, 1].min() - 0.10))[0]; s = np.einsum("sk,tkc->tsc", b, F[T[k]]).reshape(-1, 3)
            tri, bc, dist = geo.BVH(F, Tg).closest(s); q = np.einsum("nk,nkc->nc", bc, F[Tg[tri]]); n, n0 = [np.cross(X[Tg[:, 1]] - X[Tg[:, 0]], X[Tg[:, 2]] - X[Tg[:, 0]]) for X in (F, P)]
            c = q - np.r_[0, F[Tg].mean((0, 1))[1] - 0.10, F[Tg].mean((0, 1))[2]]; lado = np.sign(np.einsum("nc,nc->n", n[tri], c))[:, None]; n, n0 = [x[tri] * lado / np.maximum(np.linalg.norm(x[tri], axis=1, keepdims=True), 1e-12) for x in (n, n0)]
            alt = np.einsum("nc,nc->n", s - q, n); m = np.where((bc.min(1) > 0.02) & (alt > -0.0012) & (alt < 0.004) & (np.abs(np.repeat(volta(P[T[k]].mean(1), ca), len(b))) < 72))[0]
            for j in m:
                for v, x in zip(T[k[j // len(b)]], b[j % len(b)]):
                    r = (alt[j] + 0.0015) * x / (b[j % len(b)] @ b[j % len(b)])
                    if r > D[v]:
                        D[v] = r; V[v] = -n0[j]
        if D.max() <= 0:
            break
        P += V * np.minimum(D, 0.003)[:, None]
    return P


def cobre(P, P0, listas, ca, folga=0.0025):
    """a camisa que se afastou da pele nao pode furar a gola que ficava por cima dela: onde passou, a gola sobe junto. P0: como era antes"""
    P = P.copy(); b = np.array([(i / 5, j / 5, (5 - i - j) / 5) for i in range(6) for j in range(6 - i)])
    fora = lambda X, Tg: np.cross(X[Tg[:, 1]] - X[Tg[:, 0]], X[Tg[:, 2]] - X[Tg[:, 0]])
    pares = []
    for T, R in listas:
        gola, pano = gola_e_pano(P0, T, R, ca)
        if not gola.any() or not pano.any():
            continue
        Tg, Tp = T[gola], T[pano]; Tp = Tp[cKDTree(P0[np.unique(Tg)]).query(P0[Tp].mean(1))[0] < 0.05]; s = np.einsum("sk,tkc->tsc", b, P0[Tp]).reshape(-1, 3); tri, bc, d = geo.BVH(P0, Tg).closest(s); q = np.einsum("nk,nkc->nc", bc, P0[Tg[tri]])
        n = fora(P0, Tg)[tri]; c = q - np.r_[0, P0[Tg].mean((0, 1))[1] - 0.10, P0[Tg].mean((0, 1))[2]]; lado = np.sign(np.einsum("nc,nc->n", n, c)); alt = np.einsum("nc,nc->n", s - q, n) * lado / np.maximum(np.linalg.norm(n, axis=1), 1e-12)
        k = np.where((alt < -0.0005) & (alt > -0.016) & (d < -alt * 1.15 + 0.0003) & (bc.min(1) > 0.001))[0]      # pano logo abaixo da gola
        pares.append((Tg[tri[k]], bc[k], Tp[k // len(b)], b[k % len(b)], lado[k], np.full(len(k), folga)))
    for _ in range(12):
        D = np.zeros(len(P)); V = np.zeros((len(P), 3))
        for Tg, bc, Tp, bp, lado, quer in pares:
            q, s = np.einsum("nk,nkc->nc", bc, P[Tg]), np.einsum("nk,nkc->nc", bp, P[Tp]); n = fora(P, Tg) * lado[:, None]; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12); f = np.einsum("nc,nc->n", s - q, n) + quer
            for j in np.where(f > 0.0001)[0]:
                for v, x in zip(Tg[j], f[j] * bc[j] / (bc[j] @ bc[j])):
                    if x > D[v]:
                        D[v] = x; V[v] = n[j]
        if D.max() <= 0:
            break
        # os vertices soldados andam juntos
        _, iv = np.unique(np.round(P, 5), axis=0, return_inverse=True); iv = iv.ravel(); m = np.zeros(iv.max() + 1); np.maximum.at(m, iv, D); o = np.zeros((len(m), 3)); k = np.where((D > 0) & (D >= m[iv]))[0]; o[iv[k]] = V[k]; P += o[iv] * (np.minimum(m[iv], 0.003) * 0.8)[:, None]
    return P


def sobe_borda(P, listas, pele, ca, fim=0.007):
    """borda de cima da camisa que ficou baixa na nuca sobe pela pele ate perto do pe da gola (a gola virada cobre ela)"""
    P = P.copy(); q, n = pele.pontos(pele.P, pele.N, pele.fino); ar, an = cKDTree(q), cKDTree(ca.anel); ny = bh.J(ca.ch, "neck_01")[1]
    for T, R in listas:
        k = bordas(P, T[gola_e_pano(P, T, R, ca)[1]]); a, d = cm.colo_lugar(P[k], ca.anel, ca.fem); m = (a > 100) & (d < 0.05) & (d > fim + 0.004) & (P[k][:, 1] > ny - 0.10)
        for i, di in zip(k[m], d[m]):
            _, j = ar.query(P[i]); alt = np.clip((P[i] - q[j]) @ n[j], 0.003, 0.010); r = ca.anel[an.query(P[i])[1]] - P[i]; r -= n[j] * (r @ n[j])
            p = P[i] + r / max(np.linalg.norm(r), 1e-9) * (di - fim); _, j = ar.query(p); P[i] = p + n[j] * (alt - (p - q[j]) @ n[j])
    return P


def refina_longe(P, N, uv, perto, longe, ny, limite=0.016, vezes=12):
    """de longe a roupa tem poucos triangulos e no peito eles cortavam caminho por dentro do corpo: devolve aos piores lugares alguns pontos
    da malha de perto (a textura continua certa, porque o ponto e da mesma peca). perto, longe: (triangulos, flags, regioes)"""
    T, F, R = [x.copy() for x in longe]; Tp = perto[0][np.isin(perto[2], (5, 7)) & ((perto[1] & 64) > 0)]; c = P[Tp].mean(1); Tp = Tp[(c[:, 1] > ny - 0.30) & (c[:, 1] < ny + 0.03) & (np.abs(c[:, 0]) < 0.17)]
    cand = np.unique(Tp); n = 0
    for _ in range(vezes):
        k = np.where(np.isin(R, (5, 7)) & ((F & 64) > 0))[0]; cand = np.setdiff1d(cand, T[k])
        tri, d, u = geo.BVH(P, T[k]).rays(P[cand] + N[cand] * 0.002, -N[cand], 0.0, 0.10); melhor = None
        for j in np.argsort(-np.where(tri >= 0, d, -1)):
            if tri[j] < 0 or d[j] < limite:
                break
            i, v = k[tri[j]], cand[j]; b = np.array([1 - u[j].sum(), u[j][0], u[j][1]])
            if np.linalg.norm((uv[T[i]] * b[:, None]).sum(0) - uv[v]) > 0.10:              # outra peca, ou outro lado da costura
                continue
            melhor = (i, v, b); break
        if melhor is None:
            break
        i, v, b = melhor; t = T[i]; m = int(b.argmin()); novos = []
        a, e = t[(m + 1) % 3], t[(m + 2) % 3]; viz = [q for q in k if q != i and a in T[q] and e in T[q]]
        if b[m] < 0.22 and len(viz) == 1:                                    # perto de uma aresta: divide os dois lados dela
            q = viz[0]; o = [x for x in T[q] if x not in (a, e)][0]; s = list(T[q]); ia = s.index(a); par = (a, e) if s[(ia + 1) % 3] == e else (e, a)
            novos = [(i, (t[m], a, v)), (i, (t[m], v, e)), (q, (o, par[0], v)), (q, (o, v, par[1]))]; sai = [i, q]
        else:
            novos = [(i, (t[0], t[1], v)), (i, (t[1], t[2], v)), (i, (t[2], t[0], v))]; sai = [i]
        fica = np.ones(len(T), bool); fica[sai] = False
        T, F, R = np.vstack([T[fica], [x for _, x in novos]]), np.r_[F[fica], [F[q] for q, _ in novos]], np.r_[R[fica], [R[q] for q, _ in novos]]; n += 1
    return [T, F, R], n


def main():
    cab = open(os.path.join(RAIZ, "src/cabeca_data.c")).read(); z = np.load(os.path.join(RAIZ, "tools/poses_gola.npz"))
    for arq, x, base in (("outfit_data.c", "m", bh.MALE), ("outfit_data_f.c", "f", bh.FEMALE)):
        cam = os.path.join(RAIZ, "src", arq); t = open(cam).read()
        if MARCA in t:
            print(arq, "ja feito"); continue
        ca = cm.Cabeca(base); ny = ca.anel[:, 1].max(); peles = [Pele(cab, x, l, ny + 0.05, ca) for l in (0, 1)]
        poses = np.tile(np.eye(3, 4), (len(z[x]), 65, 1, 1)); poses[:, z["ossos"]] = z[x]
        for n in re.findall(r"\n(?:static )?const SkinMesh (of_%s_\w+)\[4\]" % x, t):
            c = {f: arr(t, "%s_%s" % (n, f)) for f in ("pos", "nrm", "wb", "ww", "vcol", "uv")}
            for f, k in (("pos", 3), ("nrm", 3), ("wb", 2), ("vcol", 3), ("uv", 2)):
                c[f] = c[f].reshape(-1, k)
            P = c["pos"]; m0 = re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % n, t, re.S).group(1).split("\n")
            cont = [[int(v) for v in q.groups()] if (q := re.match(r"\s*\{ (\d+), (\d+)", l)) else [0, 0] for l in m0]
            niv = {}; tirou = {}
            for k in (0, 1, 2):
                T = arr(t, "%s_tri%d" % (n, k))
                if T is None:
                    continue
                T = T.astype(int).reshape(-1, 3); F = arr(t, "%s_flg%d" % (n, k)).astype(int); R = arr(t, "%s_reg%d" % (n, k)).astype(int); q = P[T].mean(1)
                fica = ~(((F & 8) > 0) & (np.abs(q[:, 0]) < 0.30) & (q[:, 1] > 1.15)); tirou[k] = int((~fica).sum())
                for l in {0: (0, 3), 1: (1,), 2: (2,)}[k]:
                    cont[l][1] = int(fica[:cont[l][1]].sum())
                niv[k] = [T[fica], F[fica], R[fica]]
            # vertices que ninguem mais usa saem (os do capuz continuam no fim)
            u = np.unique(np.concatenate([v[0].ravel() for v in niv.values()])); rm = -np.ones(len(P), int); rm[u] = np.arange(len(u))
            for l in range(4):
                cont[l][0] = int((u < cont[l][0]).sum()) if cont[l][1] else 0
            c = {f: v[u] for f, v in c.items()}; w = c["ww"] / 255.0; B = c["wb"].astype(int)
            for v in niv.values():
                v[0] = rm[v[0]]
            nl = 0; original = c["pos"].copy()
            if cont[2][1]:
                niv[2], nl = refina_longe(c["pos"], c["nrm"] / 127.0, c["uv"] / 32768.0, niv[1], niv[2], bh.J(ca.ch, "neck_01")[1]); cont[2][1] = len(niv[2][0])
            # heroi com e sem capuz, morador perto (cabeca de perto) e longe
            listas = []
            for l, k, p in ((0, 0, 0), (3, 0, 0), (1, 1, 0)):
                if cont[l][1]:
                    listas.append((niv[k][0][:cont[l][1]], p))
            c1 = [(niv[k][0][:cont[l][1]], niv[k][2][:cont[l][1]]) for l, k in ((0, 0), (1, 1)) if cont[l][1]]
            if n[3:] in GOLA_EM_PE:
                B, w = acompanha(c["pos"], B, w, c1, peles[0], ca, GOLA_EM_PE[n[3:]])
            if n[3:] in SOBE:
                c["pos"] = sobe_borda(c["pos"], c1, peles[0], ca, SOBE[n[3:]])
            c["pos"], a, d, mx = afasta(c["pos"], B, w, listas, peles, poses)
            c["pos"], B, w, nf = fecha(c["pos"], B, w, c1, peles[0], poses[0], ca, n.endswith("wool")); antes0 = cont[0][0]; c["pos"], solta = solta_camisa(c["pos"], B, w, c1, peles[0], poses[0], ca, poses)
            B, w, sob, nr = entra_na_gola(c, B, w, niv, cont, peles[0], poses[0], ca)
            if nr:                                    # as listas mudaram
                original = np.insert(original, [antes0] * nr, c["pos"][antes0:antes0 + nr], axis=0); listas = [(niv[k][0][:cont[l][1]], p) for l, k, p in ((0, 0, 0), (3, 0, 0), (1, 1, 0)) if cont[l][1]]; c1 = [(niv[k][0][:cont[l][1]], niv[k][2][:cont[l][1]]) for l, k in ((0, 0), (1, 1)) if cont[l][1]]
            c["wb"], c["ww"] = B, np.round(w * 255); c["pos"] = afasta(c["pos"], B, w, listas, peles, poses, 0.004)[0]
            if n == "of_m_hunter":
                c["pos"] = levanta_borda(c["pos"], c1, peles[0], ca, (-160, -60))
                alca = [(T[(R == 4) & (cm.colo_lugar(c["pos"][T].mean(1), ca.anel, ca.fem)[1] < 0.06)], 0) for T, R in c1]
                todo = copy.copy(peles[0]); todo.vale = np.ones(len(todo.vale), bool)          # a alca passa rente ao lado do pescoco, acima da base dele
                c["pos"] = afasta(c["pos"], B, w, alca, [todo], poses, 0.009)[0]
                c["pos"] = esconde_alca(c["pos"], B, w, c1, poses[0], ca)
            antes = c["pos"]; c["pos"] = cobre(antes, original, c1, ca); cob = np.linalg.norm(c["pos"] - antes, axis=1)
            for f, por, fm in (("pos", 12, "%.5ff"), ("nrm", 24, "%d"), ("wb", 24, "%d"), ("ww", 24, "%d"), ("vcol", 24, "%d"), ("uv", 24, "%d")):
                t = poe(t, "%s_%s" % (n, f), c[f], por, fm)
            for k, (T, F, R) in niv.items():
                t = poe(poe(poe(t, "%s_tri%d" % (n, k), T), "%s_flg%d" % (n, k), F, 32), "%s_reg%d" % (n, k), R, 32)
            lin = [re.sub(r"^(\s*\{ )\d+, \d+", lambda q, c=c_: "%s%d, %d" % (q.group(1), c[0], c[1]), l) for l, c_ in zip(m0, cont)]
            t = re.sub(r"(const SkinMesh %s\[4\] = \{\n)(.*?)(\n\};)" % n, lambda m: m.group(1) + "\n".join(lin) + m.group(3), t, flags=re.S)
            print("%-12s pele tirada %s; vertices %d -> %d; %d pontos a mais de longe; %d pontos da camisa costurados na gola, %d por baixo dela (%d novos), camisa afastada ate %.0f mm; pano ate %.1f mm para fora (faltava %.1f, ficou %.1f); gola subiu ate %.1f mm em %d pontos" % (n, tirou, len(P), len(u), nl, nf, sob, nr, solta * 1000, mx * 1000, a * 1000, d * 1000, cob.max() * 1000, (cob > 0.0003).sum()), flush=True)
        open(cam, "w").write(MARCA + t)


if __name__ == "__main__":
    main()
