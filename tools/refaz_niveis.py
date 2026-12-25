#!/usr/bin/env python3
"""Roupas (src/outfit_data*.c): refaz as malhas leves (morador de perto e de longe) a partir da malha do heroi, com os mesmos vertices e a mesma
quantidade de triangulos de antes. A reducao antiga deixava a textura esticada (a cota do guarda), pontas pretas (a barra virada das botas) e
buracos. Aqui cada triangulo sai na ordem que menos muda a aparencia (tools/niveis.c), em 6 poses do corpo (tools/poses_corpo.npz); depois a
roupa e desenhada de varios lados, comparada com a do heroi, e onde ficou diferente os pontos passam a valer mais e a reducao e refeita.

Uso: python3 tools/refaz_niveis.py   (depois de build_clothes.py, antes de corta_pescocos.py)"""
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import geo                     # noqa: E402
import niveis                  # noqa: E402
from corta_pescocos import acha, arr, poe    # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(AQUI)
MARCA = "/* malhas leves refeitas por tools/refaz_niveis.py */\n"


class Roupa:
    """uma roupa do arquivo gerado, com a imagem"""

    def __init__(s, t, nome):
        s.nome = nome; s.c = {f: arr(t, "%s_%s" % (nome, f)) for f in ("pos", "nrm", "wb", "ww", "vcol", "uv")}
        s.P, s.N, s.C = [s.c[f].reshape(-1, 3) for f in ("pos", "nrm", "vcol")]; s.N = s.N / 127.0; s.B = s.c["wb"].astype(int).reshape(-1, 2); s.w = s.c["ww"] / 255.0; s.uv = s.c["uv"].reshape(-1, 2) / 32768.0
        s.cont = [tuple(int(v) for v in q.groups()) if (q := re.match(r"\s*\{ (\d+), (\d+)", l)) else (0, 0) for l in re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % nome, t, re.S).group(1).split("\n")]
        s.niv = {}
        for k in (0, 1, 2):
            T = arr(t, "%s_tri%d" % (nome, k))
            if T is not None:
                s.niv[k] = [T.astype(int).reshape(-1, 3)] + [arr(t, "%s_%s%d" % (nome, f, k)).astype(int) for f in ("flg", "reg")]
        num = lambda n: (m := acha(t, n)) and np.array([int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|\d+", m.group(1))])
        pal = num(nome + "_pal").astype(np.uint32); gs = num(nome + "_gs"); ix = gs[96:96 + 65536] if gs is not None else num(nome + "_img"); c = pal[ix].reshape(256, 256)
        s.tex = np.stack([c & 255, c >> 8 & 255, c >> 16 & 255], -1).astype(np.float32)
        _, s.um, iv = np.unique(np.round(s.P, 5), axis=0, return_index=True, return_inverse=True); s.solda = iv.ravel()

    def em_pose(s, M):
        A = M[s.B[:, 0]] * s.w[:, None, None] + M[s.B[:, 1]] * (1 - s.w)[:, None, None]
        P = np.einsum("nij,nj->ni", A[:, :, :3], s.P) + A[:, :, 3]; N = np.einsum("nij,nj->ni", A[:, :, :3], s.N)
        return P, N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)


def desenha(r, PN, T, F, giro, esc, inc=0.12):
    """imagem (cor com textura e luz), face em cada pixel, pontos no pixel; projecao reta"""
    P, N = PN; W, H = int(1.35 * esc), int(2.0 * esc); R = geo.look(np.radians(giro), inc); q = (P - [0, 0.93, 0]) @ R.T
    V = np.c_[W / 2 + q[:, 0] * esc, H / 2 - q[:, 1] * esc, q[:, 2]]; fid, b1, b2, z = geo.raster(V, T, W, H, cull=-1, two=(F & 2) > 0)
    m = fid >= 0; t = T[fid[m]]; b = np.stack([1 - b1[m] - b2[m], b1[m], b2[m]], 1)[..., None]
    n = (N[t] * b).sum(1) @ R.T; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9); luz = 0.55 + 0.62 * np.clip(n @ np.array([0.35, 0.62, 0.70]), 0, 1)
    c = (r.C[t] * b).sum(1) * luz[:, None]; tx = (F[fid[m]] & 64) > 0; u = (r.uv[t] * b).sum(1); c[tx] = c[tx] * geo.bilinear(r.tex, u[tx], True) / 128.0
    img = np.zeros((H, W, 3), np.float32); img[:] = (90, 100, 116); img[m] = np.clip(c, 0, 255); X = np.zeros((H, W, 3), np.float32); X[m] = (r.P[t] * b).sum(1); return img, fid, X


def pele_do_pescoco(r, T, F):
    q = r.P[T].mean(1); return ((F & 8) > 0) & (np.abs(q[:, 0]) < 0.30) & (q[:, 1] > 1.15)


def reduz(r, T, F, R, alvo, Ps, vale, lam, trava=None):
    """T, F, R: malha cheia; vale: importancia de cada ponto (amostra); trava: pontos soldados que ficam; -> malha leve"""
    s = r.solda; V = s[T]; bom = (V[:, 0] != V[:, 1]) & (V[:, 1] != V[:, 2]) & (V[:, 0] != V[:, 2]); T, F, R, V = T[bom], F[bom], R[bom], V[bom]
    nv = s.max() + 1; cl = classes(r, T, F, R); esc = escala_uv(r, T, F, cl); uvm = np.zeros((len(r.P), 2)); uvm[T.ravel()] = r.uv[T.ravel()] * np.repeat(esc[cl], 3)[:, None]
    T, k = niveis.junta([P[r.um] for P in Ps], V, T, cl, uvm, alvo, vale[bom], np.where(np.bincount(cl, (F & 64) > 0) > 0, lam, 0.0), trava)
    return T, F[k], R[k]


def classes(r, T, F, R):
    """pedaco de cada face: ligadas por vertices do jogo (mesma imagem) e com as mesmas marcas"""
    k = niveis.componentes(len(r.P), np.r_[T[:, 0], T[:, 1]], np.r_[T[:, 1], T[:, 2]])[T[:, 0]]; return np.unique(np.c_[k, F, R], axis=0, return_inverse=True)[1].ravel()


def escala_uv(r, T, F, cl):
    e1, e2 = r.P[T[:, 1]] - r.P[T[:, 0]], r.P[T[:, 2]] - r.P[T[:, 0]]; a = np.linalg.norm(np.cross(e1, e2), axis=1); d1, d2 = r.uv[T[:, 1]] - r.uv[T[:, 0]], r.uv[T[:, 2]] - r.uv[T[:, 0]]; u = np.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0])
    A, U = np.bincount(cl, a), np.bincount(cl, u); return np.where(U > 1e-9, np.sqrt(A / np.maximum(U, 1e-12)), 0.0)


def pecas(r, T):
    """pedaco solto (por posicao) de cada vertice soldado"""
    V = r.solda[T]; return niveis.componentes(r.solda.max() + 1, np.r_[V[:, 0], V[:, 1]], np.r_[V[:, 1], V[:, 2]])


def fotos(r, A, PN, giros, esc):
    return [desenha(r, pn, A[0], A[1], g, esc) for pn in PN for g in giros]


def compara(r, FA, B, PN, giros, esc, junta=None):
    """desenha a malha leve de todos os lados e compara com as fotos da cheia (FA): diferenca media (0..255), % de pixels bem diferentes, e onde"""
    soma = n = ruim = 0.0; onde = []
    for (a, fa, Xa), (b, fb, Xb) in zip(FA, fotos(r, B, PN, giros, esc)):
        m = (fa >= 0) | (fb >= 0); d = np.abs(a - b).mean(2); soma += d[m].sum(); n += m.sum(); k = m & (d > 22); ruim += k.sum()
        if junta is not None:
            q = k & (fa >= 0); onde.append(np.c_[Xa[q], d[q]]); q = k & (fb >= 0); onde.append(np.c_[Xb[q], d[q]])
    return soma / n, 100.0 * ruim / n, np.vstack(onde) if onde else None


def tirinhas(r, T, F, R):
    """pontos das tiras da frente da bota: dois ou tres triangulos cada, que a reducao deixava em ponta"""
    cl = classes(r, T, F, R); a = np.linalg.norm(np.cross(r.P[T[:, 1]] - r.P[T[:, 0]], r.P[T[:, 2]] - r.P[T[:, 0]]), axis=1) / 2; ac, nc = np.bincount(cl, a), np.bincount(cl); y = np.bincount(cl, a * r.P[T].mean(1)[:, 1]) / np.maximum(ac, 1e-12)
    m = (nc <= 4) & (ac < 0.0009) & (y > 0.15) & (y < 0.40); v = np.zeros(r.solda.max() + 1, np.uint8); v[r.solda[T[m[cl]]].ravel()] = 1; return v


def refaz(r, sx, voltas=(5, 6), diz=True, pele_do_pescoco=pele_do_pescoco, cabeca=9.9, mais=(20, 0)):
    from scipy.spatial import cKDTree
    z = np.load(os.path.join(AQUI, "poses_corpo.npz"))[sx]; PN = [r.em_pose(M) for M in z]; Ps = [r.P] + [p for p, _ in PN]; T0, F0, R0 = [v[:r.cont[0][1]] for v in r.niv[0]]
    fica = ~pele_do_pescoco(r, T0, F0); T0, F0, R0 = T0[fica], F0[fica], R0[fica]; pc = pecas(r, T0); out = {}
    # quanto cada triangulo aparece
    vis = np.zeros(len(T0)); giros = range(0, 360, 45)
    for pn in PN[:3]:
        for g in giros:
            fid = desenha(r, pn, T0, F0, g, 300.0)[1]; vis += np.bincount(fid[fid >= 0], minlength=len(T0))
    ar = np.linalg.norm(np.cross(r.P[T0[:, 1]] - r.P[T0[:, 0]], r.P[T0[:, 2]] - r.P[T0[:, 0]]), axis=1) / 2; f = vis / np.maximum(ar * 300.0 ** 2 * 24, 1e-3); vis = np.clip(f / 0.25, 0.04, 1.0)
    V = r.solda[T0]; cc = pc[V[:, 0]]; ap = np.bincount(cc, ar, minlength=pc.max() + 1); miudo = np.clip(0.060 / ap[cc], 1.0, 4.0)
    yc = np.bincount(cc, ar * r.P[T0].mean(1)[:, 1], minlength=len(ap)) / np.maximum(ap, 1e-12); fixo = {1: ap < 0.0100, 2: (ap < 0.0100) | (yc > cabeca)}       # ficam como estavam: fivelas, rebites, lacadas e, de longe, a cabeca dos mortos-vivos
    for l, esc, lam, np_ in ((1, 480.0, 0.6, 2), (2, 130.0, 0.35, 3)):
        if l not in r.niv:
            continue
        T, F, R = r.niv[l]; k = ~pele_do_pescoco(r, T, F); T, F, R = T[k], F[k], R[k]; tem = np.isin(cc, np.unique(pc[r.solda[T[:, 0]]]))
        mi = fixo[l][pc[r.solda[T[:, 0]]]]; solto = T[mi], F[mi], R[mi]; tem &= ~fixo[l][cc]
        A = fotos(r, (T0, F0), PN[:np_], giros, esc); alvo = len(T) - mi.sum() + mais[l - 1]
        velho = compara(r, A, (T, F), PN[:np_], giros, esc)[:2]; vale = np.repeat((vis * (miudo if l == 1 else miudo ** 0.5))[tem][:, None], len(niveis.AM), 1); X = np.einsum("sk,tkc->tsc", niveis.AM, r.P[T0[tem]]); melhor = None
        for v in range(voltas[l - 1]):
            t = reduz(r, T0[tem], F0[tem], R0[tem], alvo, Ps, vale, lam, tirinhas(r, T0, F0, R0) if l == 1 else None); t = np.vstack([t[0], solto[0]]), np.r_[t[1], solto[1]], np.r_[t[2], solto[2]]; m = compara(r, A, t, PN[:np_], giros, esc, 1)
            if melhor is None or m[0] + 0.5 * m[1] < melhor[0][0] + 0.5 * melhor[0][1]:
                melhor = m[:2], t
            if len(m[2]):                             # onde ficou diferente vale mais na proxima volta
                q = m[2][np.random.default_rng(v).permutation(len(m[2]))[:20000]]; d, i = cKDTree(q[:, :3]).query(X.reshape(-1, 3), k=6, distance_upper_bound=0.02); s = np.where(np.isfinite(d), np.r_[q[:, 3], 0][np.minimum(i, len(q))], 0).mean(1).reshape(vale.shape)
                vale = np.clip(vale * (1 + 1.6 * np.clip(s / 60.0, 0, 1)), 0.04, 200.0)
        if diz:
            print("%-12s nivel %d: %d triangulos; diferenca do heroi %.2f -> %.2f, pixels bem diferentes %.1f%% -> %.1f%%" % (r.nome, l, len(melhor[1][0]), velho[0], melhor[0][0], velho[1], melhor[0][1]), flush=True)
        out[l] = melhor[1] if melhor[0][0] + 0.5 * melhor[0][1] < velho[0] + 0.5 * velho[1] else (T, F, R)
    return out


def troca(t, r, out):
    """texto do arquivo com as malhas leves novas (o pescoco que vinha com a roupa continua: corta_pescocos.py tira depois)"""
    n = r.nome
    for k, (T, F, R) in out.items():
        T1, F1, R1 = r.niv[k]; p = pele_do_pescoco(r, T1, F1); T, F, R = np.vstack([T, T1[p]]), np.r_[F, F1[p]], np.r_[R, R1[p]]
        t = poe(poe(poe(t, "%s_tri%d" % (n, k), T), "%s_flg%d" % (n, k), F, 32), "%s_reg%d" % (n, k), R, 32); m0 = re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % n, t, re.S).group(1).split("\n")
        m0[k] = re.sub(r"^(\s*\{ \d+, )\d+", lambda q: q.group(1) + str(len(T)), m0[k]); t = re.sub(r"(const SkinMesh %s\[4\] = \{\n)(.*?)(\n\};)" % n, lambda m: m.group(1) + "\n".join(m0) + m.group(3), t, flags=re.S)
    return t


def zumbi():
    """mortos-vivos: a malha cheia nao vai no jogo (tools/zumbi_cheio.npz, de build_clothes.py com os tres niveis), so as duas leves"""
    cam = os.path.join(RAIZ, "src/outfit_data_z.c"); t = open(cam).read(); n = "of_m_zumbi"
    if MARCA in t:
        print("outfit_data_z.c ja feito"); return
    z = np.load(os.path.join(AQUI, "zumbi_cheio.npz")); r = Roupa(t, n); velho = r.niv; ch = {f: z[f] for f in ("pos", "nrm", "wb", "ww", "vcol", "uv")}
    r.P, r.N, r.C = z["pos"].astype(float), z["nrm"] / 127.0, z["vcol"].astype(float); r.B, r.w, r.uv = z["wb"].astype(int), z["ww"] / 255.0, z["uv"] / 32768.0
    # as listas antigas (so para saber quantos triangulos e que pecas tinham) na numeracao da malha cheia
    from scipy.spatial import cKDTree
    a = Roupa(t, n); d, k = cKDTree(np.c_[r.P, r.uv, r.N * 0.01]).query(np.c_[a.P, a.uv, a.N * 0.01]); assert d.max() < 1e-3
    r.niv = {l: [k[v[0]], v[1], v[2]] for l, v in velho.items()}; r.niv[0] = [z["tri"].astype(int), z["flg"].astype(int), z["reg"].astype(int)]; r.cont = [(len(r.P), len(z["tri"]))] + r.cont[1:]
    _, r.um, iv = np.unique(np.round(r.P, 5), axis=0, return_index=True, return_inverse=True); r.solda = iv.ravel(); out = refaz(r, "m", pele_do_pescoco=lambda r, T, F: np.zeros(len(T), bool), cabeca=1.50, mais=(0, 90))
    u = np.unique(np.concatenate([v[0].ravel() for v in out.values()])); rm = -np.ones(len(r.P), int); rm[u] = np.arange(len(u))
    for f, por, fm in (("pos", 12, "%.5ff"), ("nrm", 24, "%d"), ("wb", 24, "%d"), ("ww", 24, "%d"), ("vcol", 24, "%d"), ("uv", 24, "%d")):
        t = poe(t, "%s_%s" % (n, f), ch[f][u].ravel(), por, fm)
    m0 = re.search(r"const SkinMesh %s\[4\] = \{\n(.*?)\n\};" % n, t, re.S).group(1).split("\n")
    for l, (T, F, R) in out.items():
        t = poe(poe(poe(t, "%s_tri%d" % (n, l), rm[T]), "%s_flg%d" % (n, l), F, 32), "%s_reg%d" % (n, l), R, 32); m0[l] = re.sub(r"^(\s*\{ )\d+, \d+", lambda q: "%s%d, %d" % (q.group(1), len(u), len(T)), m0[l])
    t = re.sub(r"(const SkinMesh %s\[4\] = \{\n)(.*?)(\n\};)" % n, lambda m: m.group(1) + "\n".join(m0) + m.group(3), t, flags=re.S); open(cam, "w").write(MARCA + t)


def main():
    for arq, x in (("outfit_data.c", "m"), ("outfit_data_f.c", "f")):
        cam = os.path.join(RAIZ, "src", arq); t = open(cam).read()
        if MARCA in t:
            print(arq, "ja feito"); continue
        for n in re.findall(r"\n(?:static )?const SkinMesh (of_%s_\w+)\[4\]" % x, t):
            r = Roupa(t, n)
            if 1 in r.niv:
                t = troca(t, r, refaz(r, x))
        open(cam, "w").write(MARCA + t)
    zumbi()


if __name__ == "__main__":
    main()
