#!/usr/bin/env python3
"""Armadura de aco (src/outfit_data*.c): a camisa que passa por baixo da cota de malha furava a malha perto da axila quando os bracos
cruzavam na frente (arma nas duas maos, golpes). Os pontos cobertos da camisa passam a acompanhar o avesso da cota em todos os clipes do
jogo (dois ossos, peso e lugar escolhidos por minimos quadrados) e o que ainda furar, sem fazer falta em lado nenhum, sai da malha.
A mesma conta serve para outra roupa em camadas: ver pares().

Uso: python3 tools/tira_furos.py      (depois de build_maos.py; rodar de novo nao muda nada)"""
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import geo                                                   # noqa: E402
from corta_pescocos import poe                               # noqa: E402
from poses_do_jogo import poses                              # noqa: E402
from refaz_niveis import Roupa                               # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROUPAS = ("aco",)
MARCA = "/* camisa da armadura de aco presa a cota por tools/tira_furos.py */\n"
ESC = 250.0                                                  # pixels por metro
LADOS = [(g, 0.30) for g in range(0, 360, 40)] + [(g, 0.05) for g in range(20, 360, 60)]
FORA = ("SLEEP", "RISE", "DEATH", "ZDIE")                    # deitado: nao se ve direito


def pedacos(T, solda):
    n = solda.max() + 1; p = np.arange(n); V = solda[T]
    while True:                                              # componentes por posicao soldada
        q = p.copy(); m = p[V].min(1)
        for k in range(3):
            np.minimum.at(q, V[:, k], m)
        q = q[q]
        if (q == p).all():
            return p[V[:, 0]]
        p = q


def cobertos(P, T, F, pc, alcance=0.045, dentro=0.0005):
    """triangulos que na pose de base ja estao por baixo de outra camada -> pedaco que cobre (ou -1)"""
    A = P[T]; n = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12); c = A.mean(1); b = geo.BVH(P, T); fn = b.fn
    cob = np.zeros((len(T), 4), int) - 1
    for k in range(4):
        p = c if k == 3 else c * 0.15 + A[:, k] * 0.85; ini = np.full(len(T), -dentro); vivo = np.ones(len(T), bool)
        for _ in range(6):                                   # passa pelas faces do proprio pedaco
            i = np.nonzero(vivo)[0]
            if not len(i):
                break
            t, d, _u = b.rays(p[i] + n[i] * ini[i, None], n[i], 0.0, alcance); bate = t >= 0; vivo[i[~bate]] = False; i, t, d = i[bate], t[bate], d[bate]
            outro = (pc[t] != pc[i]) & ((fn[t] * n[i]).sum(1) > 0.2); cob[i[outro], k] = pc[t[outro]]; vivo[i[outro]] = False; ini[i] += d + 0.0004; vivo[i[ini[i] > alcance]] = False
    r = np.full(len(T), -1); m = (cob[:, 3] >= 0) & ((cob[:, :3] >= 0).sum(1) >= 1) & (np.bincount(pc, minlength=pc.max() + 1)[pc] > 16); r[m] = cob[m, 3]; return r         # rebites e fivelas ficam


def olha(r, T, F, MM, sai, conta):
    """desenha com e sem os triangulos de sai; conta[0]: pixels em que ele furava a camada de cima; conta[1]: pixels em que faria falta"""
    W, H = int(1.9 * ESC), int(2.3 * ESC); dois = (F & 2) > 0; fic = np.nonzero(~sai["m"])[0]; pc, cob = sai["pc"], sai["cob"]
    for M in MM:
        A = M[r.B[:, 0]] * r.w[:, None, None] + M[r.B[:, 1]] * (1 - r.w)[:, None, None]; P = np.einsum("nij,nj->ni", A[:, :, :3], r.P) + A[:, :, 3]; meio = (P.min(0) + P.max(0)) / 2
        for g, inc in LADOS:
            R = geo.look(np.radians(g), inc); q = (P - meio) @ R.T; V = np.c_[W / 2 + q[:, 0] * ESC, H / 2 - q[:, 1] * ESC, q[:, 2]]
            f1, _, _, z1 = geo.raster(V, T, W, H, cull=-1, two=dois); m = f1 >= 0; m[m] = sai["m"][f1[m]]
            if not m.any():
                continue
            f2, _, _, z2 = geo.raster(V, T[fic], W, H, cull=-1, two=dois[fic]); a = f1[m]; b = f2[m]; dz = z1[m] - z2[m]; tem = b >= 0; b = np.where(tem, fic[np.maximum(b, 0)], 0)
            v = V[T[b]]; lado = (v[:, 1, 0] - v[:, 0, 0]) * (v[:, 2, 1] - v[:, 0, 1]) - (v[:, 1, 1] - v[:, 0, 1]) * (v[:, 2, 0] - v[:, 0, 0]); frente = lado < 0
            bom = tem & frente & (dz < 0.06) & (pc[b] == cob[a]); conta[0] += np.bincount(a[bom], minlength=len(T)); conta[1] += np.bincount(a[~bom], minlength=len(T))


def leva(P, B, w, MM):
    """posicoes em todas as poses (poses, vertices, 3)"""
    A = MM[:, B[:, 0]] * w[None, :, None, None] + MM[:, B[:, 1]] * (1 - w)[None, :, None, None]; return np.einsum("knij,nj->kni", A[..., :3], P) + A[..., 3]


def gruda(r, T, baixo, cima, MM, folga=(0.022, 0.034)):
    """os pontos da camisa que ficam por baixo da cota passam a acompanhar a cota: para cada um, os dois ossos, o peso e o lugar na pose de
    base que melhor seguem o avesso da cota em todas as poses. Muda r.P, r.B e r.w; devolve quantos pontos"""
    P0 = r.P.copy(); b = geo.BVH(P0, cima); V = np.unique(baixo); V = V[~np.isin(r.solda[V], r.solda[np.unique(cima)])]; t, bc, d = b.closest(P0[V]); n = b.fn[t]; v = P0[V] - b.point(t, bc); s = (v * n).sum(1)
    dentro = (s < 0.006) & (d < 0.050) & ((d < 0.0015) | (np.abs(s) > 0.4 * d)); V, t, bc, s = V[dentro], t[dentro], bc[dentro], s[dentro]
    U = leva(P0, r.B, r.w, MM); C = cima[t]; feito = {}; pior = []
    for i, v0 in enumerate(V):
        k = r.solda[v0]
        if k in feito:
            r.P[v0], r.B[v0], r.w[v0] = feito[k]; continue
        q = U[:, C[i]]; nk = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); nk /= np.maximum(np.linalg.norm(nk, axis=1, keepdims=True), 1e-12); f = np.clip(-s[i], *folga); alvo = (q * bc[i][None, :, None]).sum(1) - nk * f
        W = nk[:, :, None] * nk[:, None, :] * 0.85 + np.eye(3) * 0.15; ossos = {}
        for u, x in zip(C[i], bc[i]):
            for o, y in ((r.B[u, 0], r.w[u]), (r.B[u, 1], 1 - r.w[u])):
                ossos[int(o)] = ossos.get(int(o), 0) + x * y
        o = sorted(ossos, key=lambda z: -ossos[z])[:4]; o += [int(z) for z in r.B[v0] if int(z) not in o]; melhor = None
        for a in range(len(o)):
            for c in range(a, len(o)):
                for w in (np.linspace(0, 1, 21) if c > a else (1.0,)):
                    A = MM[:, o[a]] * w + MM[:, o[c]] * (1 - w); R = A[:, :, :3]; RW = np.einsum("kji,kjl->kil", R, W); H = np.einsum("kij,kjl->il", RW, R) / len(MM) + np.eye(3) * 0.004; g = np.einsum("kij,kj->i", RW, alvo - A[:, :, 3]) / len(MM) + 0.004 * P0[v0]
                    p = np.linalg.solve(H, g); e = np.einsum("kij,j->ki", R, p) + A[:, :, 3] - alvo; sn = (e * nk).sum(1); custo = (np.maximum(0, sn - f + 0.002) ** 2).mean() * 12 + (sn ** 2).mean() + 0.15 * (e ** 2).sum(1).mean()
                    if melhor is None or custo < melhor[0]:
                        melhor = custo, p, (o[a], o[c]), round(float(w) * 255) / 255.0, sn.max() - f
        feito[k] = melhor[1], melhor[2], melhor[3]; r.P[v0], r.B[v0], r.w[v0] = feito[k]; pior.append(melhor[4])
    print("%-12s %d pontos da camisa agora seguem a cota (sai no maximo %.1f mm numa pose)" % (r.nome, len(feito), max(pior) * 1000), flush=True); return V


def pares(r, T, F):
    """pedaco de cada triangulo; mangas da camisa (por baixo) e a cota (por cima)"""
    pc = pedacos(T, r.solda); c = r.P[T].mean(1); nt = np.bincount(pc, minlength=pc.max() + 1); cor = r.C[T].mean((1, 2)); alto = lambda k: (c[pc == k, 1].min() > 0.98) & (c[pc == k, 1].max() < 1.60); g = [k for k in np.unique(pc) if nt[k] > 100 and alto(k) and (F[pc == k] & 64).all()]
    cota = max(g, key=lambda k: nt[k] * (np.ptp(c[pc == k, 0]) < 0.75) * (np.ptp(c[pc == k, 1]) > 0.25)); return pc, [k for k in g if k != cota and np.abs(c[pc == k, 0]).max() > 0.45 and cor[pc == k].mean() > 40 and np.abs(c[pc == k, 0]).min() < 0.28], cota


def escolhe(r, T, F, MM, pc, mangas, cota, diz=""):
    cob = cobertos(r.P, T, F, pc); m = (cob == cota) & np.isin(pc, mangas); prim = None
    for volta in range(5):
        conta = np.zeros((2, len(T))); olha(r, T, F, MM, dict(m=m, pc=pc, cob=cob), conta); prim = conta if prim is None else prim; novo = m & (conta[0] > 6) & (conta[1] < 0.12 * conta[0])
        if (novo == m).all():
            break
        m = novo
    print("%-12s %s: %d triangulos cobertos, furando em %d pixels; saem %d que somavam %d (falta %d)" % (r.nome, diz, ((cob == cota) & np.isin(pc, mangas)).sum(), prim[0].sum(), m.sum(), conta[0][m].sum(), conta[1][m].sum()), flush=True); return m


def main():
    TP = poses()
    for sx, arq in (("m", "outfit_data.c"), ("f", "outfit_data_f.c")):
        cam = os.path.join(RAIZ, "src", arq); t = open(cam).read(); MM = []
        if MARCA in t:
            print(arq, "ja estava pronto"); continue
        for (s, c), l in sorted(TP.items()):
            if s == sx and not any(c.startswith(f) for f in FORA):
                MM += [np.asarray(M, np.float64) for _, M in l[:: max(1, len(l) // 2)]]
        MM = np.array(MM[::2])
        for o in ROUPAS:
            r = Roupa(t, "of_%s_%s" % (sx, o)); T, F, _ = r.niv[0]; pc, mangas, cota = pares(r, T, F); gruda(r, T, T[np.isin(pc, mangas)], T[pc == cota], MM); sai = {0: escolhe(r, T, F, MM[::2], pc, mangas, cota, "de perto")}
            t = poe(t, r.nome + "_pos", r.P.ravel(), 12, "%.5ff"); t = poe(t, r.nome + "_wb", r.B.ravel()); t = poe(t, r.nome + "_ww", np.round(r.w * 255).astype(int)); t = grava(t, r, sai)
        open(cam, "w").write(MARCA + t)


def grava(t, r, sai):
    n = r.nome; ncab = r.cont[0][1]; tot = r.cont[3][1]
    for k, m in sai.items():
        T, F, R = r.niv[k]; f = ~m; t = poe(t, "%s_tri%d" % (n, k), T[f].ravel()); t = poe(t, "%s_flg%d" % (n, k), F[f]); t = poe(t, "%s_reg%d" % (n, k), R[f])
        if k == 0:
            tr = {0: ncab - int(m[:ncab].sum()), 3: tot - int(m[:tot].sum())}
        else:
            tr[k] = len(T) - int(m.sum())
    q = re.search(r"(const SkinMesh %s\[4\] = \{\n)(.*?)(\n\};)" % n, t, re.S); L = q.group(2).split("\n")
    for k, v in tr.items():
        L[k] = re.sub(r"\{ (\d+), \d+", lambda z: "{ %s, %d" % (z.group(1), v), L[k], count=1)
    return t[:q.start(2)] + "\n".join(L) + t[q.end(2):]


if __name__ == "__main__":
    main()
