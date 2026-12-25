#!/usr/bin/env python3
"""Roupas (src/outfit_data*.c): tira a pele do pescoco que a cabeca nova (src/cabeca_data.c) ja cobre e deixa a do colo na mesma cor dela,
para as duas nao brigarem pela mesma profundidade nem mudarem de tom na emenda. Nao faz nada se ja estiver feito.

Uso: python3 tools/corta_pescocos.py   (depois de build_clothes.py e build_cabecas.py)"""
import os
import re
import sys

import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from corta_cabecas import beira, dist_tri      # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARCA = "/* pescoco cortado por tools/corta_pescocos.py */\n"


def acha(txt, nome):
    return re.search(r"\b%s\[[^\]]*\][^=;]*= \{(.*?)\};" % nome, txt, re.S)


def arr(txt, nome):
    return np.array([float(x.strip().rstrip("f")) for x in acha(txt, nome).group(1).split(",") if x.strip()])


def poe(txt, nome, v, por=24):
    """troca o conteudo de um array de inteiros (e o tamanho)"""
    v = [str(int(x)) for x in np.asarray(v).ravel()]
    corpo = "\n" + ",\n".join("    " + ",".join(v[i:i + por]) for i in range(0, len(v), por)) + "\n"
    return re.sub(r"(\b%s)\[[^\]]*\]([^=;]*= \{)(.*?)(\};)" % nome, lambda m: "%s[%d]%s%s%s" % (m.group(1), len(v), m.group(2), corpo, m.group(4)), txt, count=1, flags=re.S)


def coberto(S, H, I, B, beirada, longe):
    """ponto da pele da roupa debaixo da pele da cabeca (e nao apenas perto da beirada dela)"""
    d = dist_tri(S, H[I[:, 0]], H[I[:, 1]], H[I[:, 2]]); db = cKDTree(B).query(S)[0]
    return (d < np.minimum(longe, 0.6 * db)) & (db > beirada)


def main():
    cab = open(os.path.join(RAIZ, "src/cabeca_data.c")).read()
    for arq, x in (("outfit_data.c", "m"), ("outfit_data_f.c", "f")):
        cam = os.path.join(RAIZ, "src", arq); t = open(cam).read()
        if MARCA in t:
            print(arq, "ja feito"); continue
        cabs = []
        for l in (0, 1):
            H = arr(cab, "cab_%s%d_pos" % (x, l)).reshape(-1, 3); I = arr(cab, "cab_%s%d_tri" % (x, l)).astype(int).reshape(-1, 3); B = beira(I, H); yb = B[:, 1].min()
            cabs.append((H, I, B[B[:, 1] < yb + 0.10]))
        for n in re.findall(r"\n(?:static )?const SkinMesh (of_%s_\w+)\[4\]" % x, t):
            P = arr(t, n + "_pos").reshape(-1, 3); vc = arr(t, n + "_vcol").reshape(-1, 3); peles, resto = set(), set(); mud = {}; panos = []
            m0 = re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % n, t, re.S).group(1); cont = [int(q.group(1)) if (q := re.match(r"\s*\{ \d+, (\d+)", l)) else 0 for l in m0.split("\n")]
            for k in (0, 1, 2):
                if not acha(t, "%s_tri%d" % (n, k)):
                    continue
                T = arr(t, "%s_tri%d" % (n, k)).astype(int).reshape(-1, 3); F = arr(t, "%s_flg%d" % (n, k)).astype(int); R = arr(t, "%s_reg%d" % (n, k)).astype(int)
                pele = (F & 8) > 0; q = P[T].mean(1); panos.append(T[~pele & (q[:, 1] > 1.25) & (np.abs(q[:, 0]) < 0.28)]); peles |= set(np.unique(T[pele])); resto |= set(np.unique(T[~pele]))
                # so sai o triangulo inteiro debaixo da cabeca: testado em varios pontos (a beirada do pescoco e recortada)
                H, I, B = cabs[1 if k == 2 else 0]; cand = np.where(pele & (P[T][:, :, 1].min(1) > B[:, 1].min() - 0.02) & (np.abs(P[T][:, :, 0]).max(1) < 0.25))[0]; fica = np.ones(len(T), bool)
                if len(cand):
                    b = np.array([(i / 5, j / 5, (5 - i - j) / 5) for i in range(6) for j in range(6 - i)]); S = np.einsum("sk,tkc->tsc", b, P[T[cand]]).reshape(-1, 3)
                    fica[cand] = ~coberto(S, H, I, B, 0.004 if k < 2 else 0.010, 0.009 if k < 2 else 0.016).reshape(len(cand), -1).all(1)
                mud[k] = (len(T), int(fica.sum()))
                nf = {0: (cont[0], cont[3]), 1: (cont[1],), 2: (cont[2],)}[k]; novo = [int(fica[:c].sum()) for c in nf]
                t = poe(poe(poe(t, "%s_tri%d" % (n, k), T[fica]), "%s_flg%d" % (n, k), F[fica], 32), "%s_reg%d" % (n, k), R[fica], 32)
                for i, c in zip({0: (0, 3), 1: (1,), 2: (2,)}[k], novo):
                    cont[i] = c
            # colo: mesma cor da pele da cabeca (tools/build_cabecas.py, TOM), com a sombra que ja tinha
            so = np.array(sorted(peles - resto)); so = so[(P[so, 1] > 1.28) & (np.abs(P[so, 0]) < 0.25)]; som = vc[so, 0] / np.median(vc[so, 0])
            vc[so] = np.clip(np.array([167.0, 115.5, 80.5]) * np.minimum(som, 1.02)[:, None], 0, 255); t = poe(t, n + "_vcol", np.round(vc))
            # o que sobrou por baixo da cabeca afunda um pouco: a pele com textura fica sempre por cima
            H, I, B = cabs[0]; d = dist_tri(P[so], H[I[:, 0]], H[I[:, 1]], H[I[:, 2]]); db = cKDTree(B).query(P[so])[0]; f = np.clip((db - 0.002) / 0.008, 0, 1) * (d < np.minimum(0.010, 0.6 * db)) * 0.006
            # e a que fica rente ao pano (gola, ombros) tambem: nas malhas mais simples ela furava a roupa
            Q = np.concatenate([q for q in panos]); b = np.array([(i / 6, j / 6, (6 - i - j) / 6) for i in range(7) for j in range(7 - i)]); dp = cKDTree(np.einsum("sk,tkc->tsc", b, P[Q]).reshape(-1, 3)).query(P[so])[0]
            f = np.maximum(f, 0.0055 * np.clip((0.010 - dp) / 0.004, 0, 1))
            N = arr(t, n + "_nrm").reshape(-1, 3) / 127.0; P[so] -= N[so] * f[:, None]
            v = ["%.5ff" % q for q in P.ravel()]
            t = re.sub(r"(\b%s_pos\[[^\]]*\][^=;]*= \{)(.*?)(\};)" % n, lambda m: m.group(1) + "\n" + ",\n".join("    " + ",".join(v[i:i + 12]) for i in range(0, len(v), 12)) + "\n" + m.group(3), t, count=1, flags=re.S)
            lin = [re.sub(r"^(\s*\{ \d+, )\d+", lambda q, c=c: q.group(1) + str(c), l) for l, c in zip(m0.split("\n"), cont)]
            t = re.sub(r"(const SkinMesh %s\[4\] = \{\n)(.*?)(\n\};)" % n, lambda m: m.group(1) + "\n".join(lin) + m.group(3), t, flags=re.S)
            print(n, mud, cont, "afundados", int((f > 0).sum()))
        open(cam, "w").write(MARCA + t)


if __name__ == "__main__":
    main()
