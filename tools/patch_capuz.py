"""Acerta o capuz de couro em src/outfit_data.c e src/outfit_data_f.c:

- atras da cabeca, na costura do meio, um ponto saia do gerador com a normal virada: o forro escuro era afastado para o lado errado e
  furava o couro, um rasgo preto na nuca. A normal volta para fora e o forro para dentro;
- as duas metades do manto e da nuca se separavam ate uns 3 mm no meio das costas, e a luz passava pela fresta: os pontos do meio das
  duas metades viram um so.

So mexe nas pecas do capuz (os triangulos do fim da lista 0, que so o heroi de capuz desenha). Pode rodar de novo sem mudar nada.
uso: python3 tools/patch_capuz.py [pasta_src]     (na ordem dos passos, depois de corta_pescocos.py)
"""
import os
import re
import sys

import numpy as np

NUM = re.compile(r"-?\d+(?:\.\d+)?")


class Lista:
    """uma lista de numeros do arquivo: troca so os que mudaram, o resto do texto fica igual"""

    def __init__(s, txt, nome):
        m = re.search(r"static const [a-z ]+ %s\[\d+\] = \{" % nome, txt)
        s.ini = m.end(); s.fim = txt.index("};", s.ini); s.txt = txt[s.ini:s.fim]
        s.t = [x.span() for x in NUM.finditer(s.txt)]; s.v = np.array([float(s.txt[a:b]) for a, b in s.t]); s.troca = {}

    def poe(s, i, v, fmt):
        n = fmt % v
        if n != s.txt[slice(*s.t[i])]:
            s.troca[i] = n; s.v[i] = float(n)

    def texto(s):
        out, k = [], 0
        for i in sorted(s.troca):
            a, b = s.t[i]; out += [s.txt[k:a], s.troca[i]]; k = b
        return "".join(out) + s.txt[k:]


def nrm(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def capuz(txt, b):
    m = re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % b, txt, re.S)
    n = [[int(x) for x in re.match(r"\s*\{ (\d+)(?:, (\d+))?", l).groups("0")] for l in m.group(1).split("\n")]
    L = {k: Lista(txt, "%s_%s" % (b, k)) for k in ("pos", "nrm", "wb", "ww", "tri0", "flg0")}
    P, N = L["pos"].v.reshape(-1, 3), L["nrm"].v.reshape(-1, 3)
    faixa = slice(n[0][1], n[3][1])
    T, F = L["tri0"].v.reshape(-1, 3).astype(int)[faixa], L["flg0"].v[faixa].astype(int)
    fora, dentro = np.unique(T[(F & 64) > 0]), np.unique(T[(F & 64) == 0])
    mudou = [0, 0, 0]

    def poe(i, p=None, q=None):
        for k in range(3):
            if p is not None: L["pos"].poe(i * 3 + k, p[k], "%.5f")
            if q is not None: L["nrm"].poe(i * 3 + k, round(q[k] * 127), "%d")

    # 1. normais viradas da concha: contra as dos vizinhos da mesma face
    soma = np.zeros((len(P), 3))
    for t in T[(F & 64) > 0]:
        q = nrm(N[t])
        for a in range(3): soma[t[a]] += q[(a + 1) % 3] + q[(a + 2) % 3]
    vira = [i for i in fora if np.linalg.norm(soma[i]) > 1.2 and nrm(N[i]) @ nrm(soma[i]) < -0.8 and P[i, 2] < 0]
    for i in vira:
        o = P[i].copy(); q = nrm(soma[i])
        # o forro desse ponto: o vertice de dentro na mesma linha da normal errada
        for j in dentro:
            d = P[j] - o
            if 0.004 < np.linalg.norm(d) < 0.012 and d @ q > 0.9 * np.linalg.norm(d):
                poe(j, o - q * np.linalg.norm(d), -q); mudou[1] += 1
        poe(i, None, q); mudou[0] += 1
    # 2. as duas metades no meio das costas
    meio = [i for i in fora if abs(P[i, 0]) < 0.0025 and P[i, 2] < -0.05]
    visto = set()
    for i in meio:
        if i in visto: continue
        g = [j for j in meio if j not in visto and np.linalg.norm(P[j] - P[i]) < 0.0045]
        visto.update(g)
        W = np.c_[L["wb"].v.reshape(-1, 2)[g], L["ww"].v[g]]
        if np.ptp(P[g], axis=0).max() < 2e-5 and not np.ptp(W, axis=0).any(): continue
        p = P[g].mean(0); q = nrm(nrm(N[g]).sum(0))
        for j in g:
            poe(j, p, q); mudou[2] += 1
            for k in range(2): L["wb"].poe(j * 2 + k, W[0, k], "%d")
            L["ww"].poe(j, W[0, 2], "%d")
    for k in ("pos", "nrm", "wb", "ww"):
        l = L[k]
        if l.troca:
            l0 = Lista(txt, "%s_%s" % (b, k)); txt = txt[:l0.ini] + l.texto() + txt[l0.fim:]
    print("%s: %d normais, %d pontos do forro, %d pontos da costura" % (b, *mudou))
    return txt


def main():
    d = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    for x, arq in (("m", "outfit_data.c"), ("f", "outfit_data_f.c")):
        p = os.path.join(d, arq); txt = antes = open(p, encoding="utf-8").read()
        for b in re.findall(r"const SkinMesh (of_%s_\w+)\[4\]" % x, txt): txt = capuz(txt, b)
        if txt != antes:
            open(p + ".novo", "w", encoding="utf-8").write(txt); os.replace(p + ".novo", p)


if __name__ == "__main__":
    main()
