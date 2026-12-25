#!/usr/bin/env python3
"""Tira de src/skin_data*.c as cabecas, cabelos, barbas, cilios, palpebras e bocas antigos dos herois (agora em src/cabeca_data.c), corta a
cabeca da malha do corpo sem roupa (parte 0) e aponta a tabela de partes para as malhas novas.
Rodar depois de refazer src/skin_data*.c com as ferramentas antigas; nao faz nada se ja estiver feito.

Uso: python3 tools/corta_cabecas.py"""
import glob
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_humans as bh      # noqa: E402
import human                   # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VELHO = re.compile(r"^hero_[mf]_(p[1-4]_l[01]|e0|e19_l[01]|e25|e26)(_|$)")
DEF = re.compile(r"^(?:extern )?const ([\w ]+?) (\w+)((?:\[[^\]]*\])*)(?: = (\{.*?\}))?;\n", re.S | re.M)


def le_array(txt, nome):
    m = re.search(r"const [\w ]+? %s\[[^\]]*\][^=;]*= \{(.*?)\};" % nome, txt, re.S)
    return np.array([float(x.strip().rstrip("f")) for x in m.group(1).replace("\n", " ").split(",") if x.strip()])


def dist_tri(p, A, B, C):
    """distancia de cada ponto p ao triangulo mais proximo (amostrado) - basta para saber se a pele nova cobre o ponto"""
    k = 8; b = np.array([(i / k, j / k, (k - i - j) / k) for i in range(k + 1) for j in range(k + 1 - i)])
    S = (b[:, 0, None, None] * A + b[:, 1, None, None] * B + b[:, 2, None, None] * C).reshape(-1, 3)
    from scipy.spatial import cKDTree
    return cKDTree(S).query(p)[0]


def beira(T, P):
    e = {}
    for t in T:
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            q = tuple(sorted((tuple(np.round(P[a], 4)), tuple(np.round(P[b], 4))))); e[q] = e.get(q, 0) + 1
    L = [np.array(q[0]) + (np.array(q[1]) - np.array(q[0])) * t for q, n in e.items() if n == 1 for t in np.linspace(0, 1, 6)]
    return np.array(L)


def fmt(nome, tipo, v, por, f):
    v = [f % x for x in np.asarray(v).ravel()]
    return "const %s %s[%d] = {\n    %s,\n};\n" % (tipo, nome, len(v), ",\n    ".join(", ".join(v[i:i + por]) for i in range(0, len(v), por)))


def main():
    fs = sorted(glob.glob(os.path.join(RAIZ, "src/skin_data*.c"))); tx = {f: open(f).read() for f in fs}; tudo = "\n".join(tx.values())
    if "cabeca_malha" in tudo:
        print("ja feito"); return
    cab = open(os.path.join(RAIZ, "src/cabeca_data.c")).read()
    # corpo sem a cabeca
    for x, base in (("m", bh.MALE), ("f", bh.FEMALE)):
        ny = bh.J(human.Character(*base), "neck_01")[1]
        for l in (0, 1):
            nm = "hero_%s_p0_l%d" % (x, l); ini = re.search(r"const SkinMesh %s = \{(.*?)\};" % nm, tudo).group(1).split(","); ini = [q.strip() for q in ini]
            ref = dict(zip(("pos", "nrm", "wb", "ww", "tri", "col", "flg", "reg", "mod"), ini[2:11])); D = {k: le_array(tudo, v) for k, v in ref.items()}
            P = D["pos"].reshape(-1, 3); T = D["tri"].astype(int).reshape(-1, 3); H = le_array(cab, "cab_%s%d_pos" % (x, l)).reshape(-1, 3); I = le_array(cab, "cab_%s%d_tri" % (x, l)).astype(int).reshape(-1, 3)
            I = I[H[I][:, :, 1].min(1) < ny + 0.08]; I = I[:]; d = dist_tri(P, H[I[:, 0]], H[I[:, 1]], H[I[:, 2]]); B = beira(I, H); B = B[B[:, 1] < ny + 0.03]
            from scipy.spatial import cKDTree
            db = cKDTree(B).query(P)[0]; dentro = (P[:, 1] > ny + 0.045) | ((d < (0.007 if l == 0 else 0.014)) & (db > (0.012 if l == 0 else 0.020)) & (P[:, 1] > ny - 0.09))
            fora = dentro[T].all(1); T2 = T[~fora]; u = np.unique(T2); rm = -np.ones(len(P), int); rm[u] = np.arange(len(u)); k = ~fora
            print(nm, len(T), "->", len(T2))
            # a pele do corpo (com e sem regiao de roupa) na mesma cor de base da cabeca, com metade da variacao entre os triangulos
            tom = np.array([169.0, 117.0, 81.0]); C = D["col"].reshape(-1, 3); pl = (D["reg"] > 0) | ((D["flg"].astype(int) & 8) > 0)
            for q in (pl & (D["reg"] > 0), pl & (D["reg"] == 0)):
                if q.any():
                    v = C[q] / np.median(C[q], 0); C[q] = np.clip(tom * (0.5 + 0.5 * np.clip(v, 0.6, 1.3)), 0, 255)
            D["col"] = np.round(C).ravel()
            novo = "hero_%s_c0_l%d" % (x, l)
            s = (fmt(novo + "_pos", "float", P[u], 12, "%.5ff") + fmt(novo + "_nrm", "signed char", D["nrm"].reshape(-1, 3)[u].astype(int), 24, "%d") + fmt(novo + "_wb", "unsigned char", D["wb"].reshape(-1, 2)[u].astype(int), 24, "%d")
                 + fmt(novo + "_ww", "unsigned char", D["ww"][u].astype(int), 24, "%d") + fmt(novo + "_tri", "unsigned short", rm[T2], 24, "%d") + fmt(novo + "_col", "unsigned char", D["col"].reshape(-1, 3)[k].astype(int), 24, "%d")
                 + fmt(novo + "_flg", "unsigned char", D["flg"][k].astype(int), 32, "%d") + fmt(novo + "_reg", "unsigned char", D["reg"][k].astype(int), 32, "%d") + fmt(novo + "_mod", "unsigned char", D["mod"][k].astype(int), 32, "%d"))
            s += "const SkinMesh %s = { %d, %d, %s, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };\n" % (nm, len(u), len(T2), ", ".join("%s_%s" % (novo, q) for q in ("pos", "nrm", "wb", "ww", "tri", "col", "flg", "reg", "mod")))
            for f in fs:
                tx[f] = re.sub(r"const SkinMesh %s = \{.*?\};\n" % nm, lambda m: s, tx[f])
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
