#!/usr/bin/env python3
"""Tira de src/skin_data*.c as cabecas, cabelos, barbas, cilios, palpebras e bocas antigos dos herois (agora em src/cabeca_data.c), corta da
malha do corpo sem roupa (parte 0) a cabeca, o pescoco e o colo, costura a beirada do corte na beirada do colo novo (os mesmos pontos, sem
fresta) e aponta a tabela de partes para as malhas novas.
Rodar depois de refazer src/skin_data*.c com as ferramentas antigas; nao faz nada se ja estiver feito.

Uso: python3 tools/corta_cabecas.py"""
import glob
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_humans as bh      # noqa: E402
import cabeca_malha as cm      # noqa: E402
import pecas                   # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VELHO = re.compile(r"^hero_[mf]_(p[1-4]_l[01]|e0|e19_l[01]|e25|e26)(_|$)")
DEF = re.compile(r"^(?:extern )?const ([\w ]+?) (\w+)((?:\[[^\]]*\])*)(?: = (\{.*?\}))?;\n", re.S | re.M)


def le_array(txt, nome):
    m = re.search(r"const [\w ]+? %s\[[^\]]*\][^=;]*= \{(.*?)\};" % nome, txt, re.S)
    return np.array([float(x.strip().rstrip("f")) for x in m.group(1).replace("\n", " ").split(",") if x.strip()])


def volta_toda(T, P, serve):
    """beirada (arestas de uma face so, soldadas por posicao) em ordem, dando a volta no sentido do angulo crescente. serve: por vertice"""
    _, um, iv = np.unique(np.round(P, 5), axis=0, return_index=True, return_inverse=True); iv = iv.ravel(); e = um[cm.beirada(iv[T])]; e = e[serve[e].all(1)]
    viz = {}
    for i, j in e:
        viz.setdefault(i, []).append(j); viz.setdefault(j, []).append(i)
    assert all(len(v) == 2 for v in viz.values()), "beirada aberta"
    L = [e[0][0], e[0][1]]
    while True:
        n = [q for q in viz[L[-1]] if q != L[-2]][0]
        if n == L[0]:
            break
        L.append(n)
    assert len(L) == len(viz), "mais de uma beirada"
    q = P[L]; area = (q[:, 2] * np.roll(q[:, 0], -1) - np.roll(q[:, 2], -1) * q[:, 0]).sum()
    return np.array(L if area > 0 else L[::-1])


def ziper(Pa, Pb):
    """triangulos (indices em a, em b + len(a)) entre duas beiradas fechadas que dao a volta no mesmo sentido"""
    na, nb = len(Pa), len(Pb); d = np.linalg.norm(Pa[:, None] - Pb[None], axis=2); i0, j0 = np.unravel_index(d.argmin(), d.shape); T = []; i = j = 0
    while i < na or j < nb:
        a, b, a1, b1 = (i0 + i) % na, (j0 + j) % nb, (i0 + i + 1) % na, (j0 + j + 1) % nb
        if j >= nb or (i < na and d[a1, b] <= d[a, b1]):
            T.append((a, na + b, a1)); i += 1
        else:
            T.append((a, na + b, na + b1)); j += 1
    return np.array(T)


class Dobras:
    """triangulos que ficam do avesso em alguma pose (os finos atras das axilas, nos ombros, entre os dedos) viravam buracos e manchas escuras
    na pele: troca a diagonal com o vizinho quando isso resolve"""

    def __init__(s, P, N, B, w, x):
        z = np.load(os.path.join(RAIZ, "tools/poses_corpo.npz")); I = np.zeros((1, 65, 3, 4)); I[:, :, :, :3] = np.eye(3); s.M = np.concatenate([I, z[x], z[x + "2"]])
        s.P, s.n0, s.B, s.w = P, N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9), B.copy(), w.copy(); s.Q, s.N = s.posa(np.arange(len(P)))

    def posa(s, v):
        A = s.M[:, s.B[v, 0]] * s.w[v][None, :, None, None] + s.M[:, s.B[v, 1]] * (1 - s.w[v])[None, :, None, None]; n = np.einsum("knij,nj->kni", A[..., :3], s.n0[v])
        return np.einsum("knij,nj->kni", A[..., :3], s.P[v]) + A[..., 3], n / np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)

    def alisa(s, T, fixo, voltas=12):
        """vertices de triangulos dobrados com pesos que destoam dos vizinhos: vao para a media deles quando isso desdobra a pele"""
        so = np.unique(np.round(s.P, 5), axis=0, return_inverse=True)[1].ravel(); nv = so.max() + 1; grupo = [[] for _ in range(nv)]; viz = [set() for _ in range(nv)]; inc = [set() for _ in range(nv)]; mud = set()
        for v, k in enumerate(so):
            grupo[k].append(v)
        for i, t in enumerate(so[T]):
            for k in range(3):
                viz[t[k]] |= {t[(k + 1) % 3], t[(k + 2) % 3]} - {t[k]}; inc[t[k]].add(i)
        for _ in range(voltas):
            r = s.ruim(T); q = np.zeros(nv); np.add.at(q, so[T].ravel(), np.repeat(r, 3)); mexeu = 0
            for k in np.argsort(-q):
                if q[k] < 0.8:
                    break
                g = grupo[k]
                if fixo[g].any() or not viz[k]:
                    continue
                W = np.zeros(65)
                for j in list(viz[k]) + [k] * 2:
                    v = grupo[j][0]; W[s.B[v, 0]] += s.w[v]; W[s.B[v, 1]] += 1 - s.w[v]
                o = np.argsort(-W)[:2]; w = W[o[0]] / W[o].sum(); f = np.array(sorted(inc[k])); antes = s.ruim(T[f]).sum(); g = np.array(g); vb, vw, vQ, vN = s.B[g].copy(), s.w[g].copy(), s.Q[:, g].copy(), s.N[:, g].copy()
                s.B[g] = o; s.w[g] = w; s.Q[:, g], s.N[:, g] = s.posa(g)
                if s.ruim(T[f]).sum() < 0.92 * antes:
                    mexeu += 1; mud.add(k)
                else:
                    s.B[g], s.w[g], s.Q[:, g], s.N[:, g] = vb, vw, vQ, vN
            if not mexeu:
                break
        return len(mud)

    def ruim(s, T):
        """quanto cada triangulo fica do avesso (area somada nas poses, cm2) e quanto a normal dele foge da dos cantos"""
        q = s.Q[:, T]; g = np.cross(q[:, :, 1] - q[:, :, 0], q[:, :, 2] - q[:, :, 0]) * 5000.0; n = s.N[:, T].mean(2); d = (g * n).sum(2); a = np.linalg.norm(g, axis=2) * np.linalg.norm(n, axis=2)
        return np.maximum(-d, 0).sum(0) + 0.35 * np.maximum(0.5 * a - d, 0).sum(0)

    def vira(s, T):
        q = s.Q[:, T]; g = np.cross(q[:, :, 1] - q[:, :, 0], q[:, :, 2] - q[:, :, 0]); n = s.N[:, T].sum(2); return ((g * n).sum(2) < 0.10 * np.linalg.norm(g, axis=2) * np.linalg.norm(n, axis=2)).any(0)

    def troca(s, T, classe, voltas=6):
        """classe: so troca entre triangulos iguais nela (regiao, cor de base)"""
        T = T.copy(); so = np.unique(np.round(s.P, 5), axis=0, return_inverse=True)[1].ravel(); n = 0
        for _ in range(voltas):
            r = s.ruim(T); mexeu = set(); ar = {}
            for i, t in enumerate(so[T]):
                for k in range(3):
                    ar.setdefault((min(t[k], t[(k + 1) % 3]), max(t[k], t[(k + 1) % 3])), []).append((i, k))
            pares = [(r[v[0][0]] + r[v[1][0]], v) for v in ar.values() if len(v) == 2 and r[v[0][0]] + r[v[1][0]] > 0.05]
            for _, ((i, k), (j, l)) in sorted(pares, key=lambda q: -q[0]):
                if i in mexeu or j in mexeu or classe[i] != classe[j]:
                    continue
                a, b, c, d = T[i][k], T[i][(k + 1) % 3], T[i][(k + 2) % 3], T[j][(l + 2) % 3]
                if so[c] == so[d] or (min(so[c], so[d]), max(so[c], so[d])) in ar or so[T[j][l]] != so[b]:
                    continue
                N2 = np.array([[a, d, c], [d, b, c]]); q = s.P[N2]; g = np.linalg.norm(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), axis=1); m = np.max([((q[:, u] - q[:, (u + 1) % 3]) ** 2).sum(1) for u in range(3)], 0)
                if (g / np.maximum(m, 1e-12)).min() < 0.03 or s.ruim(N2).sum() > 0.7 * (r[i] + r[j]):
                    continue
                T[i], T[j] = N2; mexeu |= {i, j}; n += 1
            if not mexeu:
                break
        return T, n


def assenta_baixo(tudo, cab, corpo, x, l):
    """roupa de baixo: o corpo reduzido, de triangulos maiores, furava a barra dela em zigue-zague. Afasta cada ponto do pano ate passar 1,5 mm
    por cima da pele em todas as poses. corpo: (P, B, w, T) ja cortado; -> posicoes novas"""
    import geo
    n = "hero_%s_e9_l%d" % (x, l); P = le_array(tudo, n + "_pos").reshape(-1, 3); N = le_array(tudo, n + "_nrm").reshape(-1, 3); N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); B = le_array(tudo, n + "_wb").astype(int).reshape(-1, 2); w = le_array(tudo, n + "_ww") / 255.0; T = le_array(tudo, n + "_tri").astype(int).reshape(-1, 3)
    c = "cab_%s%d" % (x, l); peles = [corpo, (le_array(cab, c + "_pos").reshape(-1, 3), le_array(cab, c + "_wb").astype(int).reshape(-1, 2), le_array(cab, c + "_ww") / 255.0, le_array(cab, c + "_tri").astype(int).reshape(-1, 3)[(le_array(cab, c + "_flg").astype(int) & 8) > 0])]
    z = np.load(os.path.join(RAIZ, "tools/poses_corpo.npz")); I = np.zeros((1, 65, 3, 4)); I[:, :, :, :3] = np.eye(3); sobe = np.zeros(len(P))
    def posa(M, P, B, w, N=None):
        A = M[B[:, 0]] * w[:, None, None] + M[B[:, 1]] * (1 - w)[:, None, None]; Q = np.einsum("nij,nj->ni", A[:, :, :3], P) + A[:, :, 3]
        return Q if N is None else (Q, np.einsum("nij,nj->ni", A[:, :, :3], N))
    for M in np.concatenate([I, z[x], z[x + "2"]]):
        Q, n_ = posa(M, P, B, w, N); n_ /= np.maximum(np.linalg.norm(n_, axis=1, keepdims=True), 1e-9)
        for Pp, Bp, wp, Tp in peles:
            tr = ~np.isin(Bp, (8, 9, 10, 32, 33, 34) + tuple(range(11, 31)) + tuple(range(35, 55))).any(1); Tq = Tp[tr[Tp].all(1)]
            tri, t, _ = geo.BVH(posa(M, Pp, Bp, wp), Tq).rays(Q + n_ * 0.012, -n_, 0.0, 0.030); sobe = np.maximum(sobe, np.where(tri >= 0, 0.012 - t + 0.0015, 0.0))
    so = np.unique(np.round(P, 5), axis=0, return_inverse=True)[1].ravel(); m = np.zeros(so.max() + 1); np.maximum.at(m, so, np.minimum(sobe, 0.008)); m0 = m.copy()
    e = np.vstack([so[T][:, [0, 1]], so[T][:, [1, 2]], so[T][:, [2, 0]]])
    for _ in range(3):                                             # um pouco espalhado, para nao fazer calombo
        v = np.zeros_like(m); g = np.zeros_like(m); np.add.at(v, e[:, 0], m[e[:, 1]]); np.add.at(v, e[:, 1], m[e[:, 0]]); np.add.at(g, e.ravel(), 1); m = np.maximum(m0, 0.5 * m + 0.5 * v / np.maximum(g, 1))
    print("%s: pano ate %.1f mm para fora (%d de %d pontos)" % (n, m.max() * 1000, (m > 0.0005).sum(), len(m))); return P + N * m[so][:, None]


def fmt(nome, tipo, v, por, f):
    v = [f % x for x in np.asarray(v).ravel()]
    return "const %s %s[%d] = {\n    %s,\n};\n" % (tipo, nome, len(v), ",\n    ".join(", ".join(v[i:i + por]) for i in range(0, len(v), por)))


def main():
    fs = sorted(glob.glob(os.path.join(RAIZ, "src/skin_data*.c"))); tx = {f: open(f).read() for f in fs}; tudo = "\n".join(tx.values())
    if "cabeca_malha" in tudo:
        print("ja feito"); return
    cab = open(os.path.join(RAIZ, "src/cabeca_data.c")).read()
    # corpo sem a cabeca e sem o colo
    from scipy.spatial import cKDTree
    for x, base in (("m", bh.MALE), ("f", bh.FEMALE)):
        ca = cm.Cabeca(base); ny = bh.J(ca.ch, "neck_01")[1]; anel = cKDTree(ca.anel); no = 65
        def fora(q, folga=0.005):                  # < 0: cabeca, pescoco e colo (com folga)
            a, d = cm.colo_lugar(q, ca.anel, ca.fem); i = anel.query(q)[1]; acima = (q[:, 1] > ca.anel[i][:, 1]) & (np.abs(q[:, 0]) < 0.16) | (q[:, 1] > ny + 0.05)
            return np.where(acima, -d - 0.02, d - np.interp(a, cm.COLO_ANG, cm.COLO_FIM[ca.fem]) - folga)
        for l in (0, 1):
            nm = "hero_%s_p0_l%d" % (x, l); ini = re.search(r"const SkinMesh %s = \{(.*?)\};" % nm, tudo).group(1).split(","); ini = [q.strip() for q in ini]
            ref = dict(zip(("pos", "nrm", "wb", "ww", "tri", "col", "flg", "reg", "mod"), ini[2:11])); D = {k: le_array(tudo, v) for k, v in ref.items()}
            P = D["pos"].reshape(-1, 3); T = D["tri"].astype(int).reshape(-1, 3); C = D["col"].reshape(-1, 3); B = D["wb"].astype(int).reshape(-1, 2); w = D["ww"] / 255.0
            # a pele do corpo (com e sem regiao de roupa) na mesma cor de base da cabeca, com metade da variacao de claro e escuro
            # entre os triangulos (a de cor deixava uma faixa rosada nas costas da mulher); perto do colo, lisa
            tom = np.array([169.0, 117.0, 81.0]); pl = (D["reg"] > 0) | ((D["flg"].astype(int) & 8) > 0); f = fora(P); f = np.where(np.abs(f) < 0.0025, np.where(f < 0, -0.0025, 0.0025), f); perto = np.clip(f[T].mean(1) / 0.05, 0, 1)[:, None]
            for q in (pl & (D["reg"] > 0), pl & (D["reg"] == 0)):
                if q.any():
                    v = (C[q] @ [0.3, 0.6, 0.1]); v = (v / np.median(v))[:, None]; C[q] = np.clip(tom * (1 + 0.5 * (np.clip(v, 0.6, 1.3) - 1) * perto[q]), 0, 255)
            # corte bem na linha: cada triangulo atravessado vira tres
            W = np.zeros((len(P), no)); k = np.arange(len(P)); np.add.at(W, (k, B[:, 0]), w); np.add.at(W, (k, B[:, 1]), 1 - w); s = f > 0; misto = s[T].any(1) & ~s[T].all(1)
            de = np.r_[np.where(~misto)[0], np.repeat(np.where(misto)[0], 3)]; P2, T2, (N2, W2) = pecas.cut_mesh(P, T, [D["nrm"].reshape(-1, 3), W], f)
            f2 = np.r_[f, np.zeros(len(P2) - len(P))]; fica = (f2[T2] > -1e-9).all(1) & (f2[T2].max(1) > 1e-9); ar = np.linalg.norm(np.cross(P2[T2[:, 1]] - P2[T2[:, 0]], P2[T2[:, 2]] - P2[T2[:, 0]]), axis=1); fica &= ar > 1e-9
            T2, de = T2[fica], de[fica]; J = np.argsort(-W2, 1)[:, :2]; q = np.take_along_axis(W2, J, 1); w2 = q[:, 0] / np.maximum(q.sum(1), 1e-9); J[q[:, 1] < 1e-6, 1] = J[q[:, 1] < 1e-6, 0]
            # a beirada do colo fica um pouco funda (cm.AFUNDA): em volta dela o corpo desce junto, macio, para nao fazer degrau
            a, d = cm.colo_lugar(P2, ca.anel, ca.fem); fim = np.interp(a, cm.COLO_ANG, cm.COLO_FIM[ca.fem]); q = np.clip(1 - (d - fim) / 0.055, 0, 1); q = q * q * (3 - 2 * q)
            nn = N2 / np.maximum(np.linalg.norm(N2, axis=1, keepdims=True), 1e-9); desce = P2 - cm.afunda(P2, nn, np.zeros(len(P2), bool), ca.anel, ca.fem, l); k = (np.abs(P2[:, 0]) < 0.24) & (d < 0.30); P2 = P2 - desce * (q * k)[:, None]
            # beirada do colo (da cabeca do jogo) costurada na beirada do corte
            n = "cab_%s%d" % (x, l); H = le_array(cab, n + "_pos").reshape(-1, 3); I = le_array(cab, n + "_tri").astype(int).reshape(-1, 3)[(le_array(cab, n + "_flg").astype(int) & 8) > 0]
            a = volta_toda(I, H, H[:, 1] < ny + 0.05); b = volta_toda(T2, P2, np.abs(f2) < 1e-6); Z = ziper(H[a], P2[b])
            nz = len(P2); P3 = np.vstack([P2, H[a]]); N3 = np.vstack([N2, le_array(cab, n + "_nrm").reshape(-1, 3)[a]]); B3 = np.vstack([J, le_array(cab, n + "_wb").astype(int).reshape(-1, 2)[a]]); w3 = np.r_[np.round(w2 * 255), le_array(cab, n + "_ww")[a]]
            Z = np.where(Z < len(a), nz + Z, b[np.maximum(Z - len(a), 0)]); g = np.cross(P3[Z[:, 1]] - P3[Z[:, 0]], P3[Z[:, 2]] - P3[Z[:, 0]]); Z = Z[:, [0, 2, 1]] if (g * N3[Z].sum(1)).sum() < 0 else Z    # a faixa toda para o mesmo lado
            T3 = np.vstack([T2, Z]); at = {k: np.r_[D[k][de], np.full(len(Z), v)] for k, v in (("flg", 8), ("reg", 0), ("mod", 100))}; C3 = np.vstack([C[de], np.tile(tom, (len(Z), 1))])
            do = Dobras(P3, N3, B3.astype(int), w3 / 255.0, x); r0 = do.ruim(T3).sum(); np_ = do.alisa(T3, np.arange(len(P3)) >= nz); T3, nt = do.troca(T3, at["reg"].astype(int) * 1000 + at["flg"].astype(int)); B3, w3 = do.B, np.round(do.w * 255); vira = do.vira(T3); r1 = do.ruim(T3).sum()
            # os que ainda viram ganham um par do avesso com as mesmas normais: a luz continua a da pele em volta
            T3 = np.vstack([T3, T3[vira][:, [0, 2, 1]]]); at = {k: np.r_[v, v[vira]] for k, v in at.items()}; C3 = np.vstack([C3, C3[vira]])
            u = np.unique(T3); rm = -np.ones(len(P3), int); rm[u] = np.arange(len(u)); print(nm, len(T), "->", len(T2), "+", len(Z), "da costura; dobras %.0f -> %.0f com %d pontos alisados e %d diagonais trocadas; %d ficam com os dois lados" % (r0, r1, np_, nt, vira.sum()))
            N3 = N3[u] / np.maximum(np.linalg.norm(N3[u], axis=1, keepdims=True), 1e-9) * 127
            novo = "hero_%s_c0_l%d" % (x, l)
            s = (fmt(novo + "_pos", "float", P3[u], 12, "%.5ff") + fmt(novo + "_nrm", "signed char", np.round(N3).astype(int), 24, "%d") + fmt(novo + "_wb", "unsigned char", B3[u].astype(int), 24, "%d")
                 + fmt(novo + "_ww", "unsigned char", w3[u].astype(int), 24, "%d") + fmt(novo + "_tri", "unsigned short", rm[T3], 24, "%d") + fmt(novo + "_col", "unsigned char", np.round(C3).astype(int), 24, "%d")
                 + fmt(novo + "_flg", "unsigned char", at["flg"].astype(int), 32, "%d") + fmt(novo + "_reg", "unsigned char", at["reg"].astype(int), 32, "%d") + fmt(novo + "_mod", "unsigned char", at["mod"].astype(int), 32, "%d"))
            s += "const SkinMesh %s = { %d, %d, %s, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };\n" % (nm, len(u), len(T3), ", ".join("%s_%s" % (novo, q) for q in ("pos", "nrm", "wb", "ww", "tri", "col", "flg", "reg", "mod")))
            for f_ in fs:
                tx[f_] = re.sub(r"const SkinMesh %s = \{.*?\};\n" % nm, lambda m: s, tx[f_])
            v = assenta_baixo(tudo, cab, (P3, B3.astype(int), w3 / 255.0, T3), x, l); n = "hero_%s_e9_l%d_pos" % (x, l)
            for f_ in fs:
                tx[f_] = re.sub(r"(const float %s\[\d+\] = \{).*?(\};)" % n, lambda m: m.group(1) + "\n    " + ",\n    ".join(", ".join("%.5ff" % q for q in v.ravel()[i:i + 12]) for i in range(0, v.size, 12)) + ",\n" + m.group(2), tx[f_], flags=re.S)
    # tabela de partes
    for i, x in enumerate("mf"):
        vz = "&hero_%s_e21_l1" % x
        def troca(m):
            p = re.findall(r"\{ \{ (.*?) \} \}", m.group(2)); assert len(p) == 32
            p[1] = "&cabelo_malha[%d][0][0], &cabelo_malha[%d][0][1]" % (i, i); p[2] = "&barba_malha[1][0], &barba_malha[1][1]" if x == "m" else "%s, %s" % (vz, vz); p[3] = p[4] = "%s, %s" % (vz, vz)
            p[5] = "&cabeca_cilios[%d], %s" % (i, vz); p[24] = "&cabeca_malha[%d][0], &cabeca_malha[%d][1]" % (i, i); p[30] = "&cabeca_palpebras[%d], %s" % (i, vz); p[31] = "&cabeca_boca[%d], %s" % (i, vz)
            return m.group(1) + ", ".join("{ { %s } }" % q for q in p) + " };"
        for f in fs:
            tx[f], n = re.subn(r"(SkinPart hero_%s_parts\[32\] = \{ )(.*?) \};" % x, troca, tx[f])
            if n:
                tx[f] = tx[f].replace('#include "skin.h"\n', '#include "skin.h"\n#include "cabeca.h"\n', 1) if '#include "cabeca.h"' not in tx[f] else tx[f]
    # o que ninguem usa mais
    usados = set()
    for f in fs:
        for m in re.finditer(r"^const (?:SkinMesh|SkinPart|SkinModel|SkinClip) (\w+)(?:\[\w*\])? = (\{.*?\});\n|^SkinPart (\w+)\[32\] = (\{.*?\});\n", tx[f], re.S | re.M):
            if not VELHO.match(m.group(1) or m.group(3)):
                usados |= set(re.findall(r"hero_\w+", m.group(2) or m.group(4)))
    tira = re.compile(r"^hero_[mf]_(p[0-4]_l[01]|e0|e19_l[01]|e25|e26)(_|$)"); antes = sum(map(len, tx.values()))
    for f in fs:
        tx[f] = DEF.sub(lambda m: "" if tira.match(m.group(2)) and m.group(2) not in usados else m.group(0), tx[f])
        open(f, "w").write(tx[f])
    print("%d KB de codigo a menos" % ((antes - sum(map(len, tx.values()))) // 1024))


if __name__ == "__main__":
    main()
