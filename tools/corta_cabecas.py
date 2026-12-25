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
            # a pele do corpo (com e sem regiao de roupa) na mesma cor de base da cabeca, com metade da variacao entre os triangulos; perto do colo, lisa
            tom = np.array([169.0, 117.0, 81.0]); pl = (D["reg"] > 0) | ((D["flg"].astype(int) & 8) > 0); f = fora(P); f = np.where(np.abs(f) < 0.0025, np.where(f < 0, -0.0025, 0.0025), f); perto = np.clip(f[T].mean(1) / 0.05, 0, 1)[:, None]
            for q in (pl & (D["reg"] > 0), pl & (D["reg"] == 0)):
                if q.any():
                    v = C[q] / np.median(C[q], 0); C[q] = np.clip(tom * (1 + 0.5 * (np.clip(v, 0.6, 1.3) - 1) * perto[q]), 0, 255)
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
            u = np.unique(T3); rm = -np.ones(len(P3), int); rm[u] = np.arange(len(u)); print(nm, len(T), "->", len(T2), "+", len(Z), "da costura")
            N3 = N3[u] / np.maximum(np.linalg.norm(N3[u], axis=1, keepdims=True), 1e-9) * 127
            novo = "hero_%s_c0_l%d" % (x, l)
            s = (fmt(novo + "_pos", "float", P3[u], 12, "%.5ff") + fmt(novo + "_nrm", "signed char", np.round(N3).astype(int), 24, "%d") + fmt(novo + "_wb", "unsigned char", B3[u].astype(int), 24, "%d")
                 + fmt(novo + "_ww", "unsigned char", w3[u].astype(int), 24, "%d") + fmt(novo + "_tri", "unsigned short", rm[T3], 24, "%d") + fmt(novo + "_col", "unsigned char", np.round(C3).astype(int), 24, "%d")
                 + fmt(novo + "_flg", "unsigned char", at["flg"].astype(int), 32, "%d") + fmt(novo + "_reg", "unsigned char", at["reg"].astype(int), 32, "%d") + fmt(novo + "_mod", "unsigned char", at["mod"].astype(int), 32, "%d"))
            s += "const SkinMesh %s = { %d, %d, %s, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };\n" % (nm, len(u), len(T3), ", ".join("%s_%s" % (novo, q) for q in ("pos", "nrm", "wb", "ww", "tri", "col", "flg", "reg", "mod")))
            for f_ in fs:
                tx[f_] = re.sub(r"const SkinMesh %s = \{.*?\};\n" % nm, lambda m: s, tx[f_])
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
