"""Iguala a cor da versao de longe de cada modelo a da versao de perto, para a troca nao aparecer: as duas sao desenhadas aqui
por quatro lados (projecao paralela, com as texturas do jogo) e cada face de longe recebe a razao entre as cores medias dos
pixels que ela cobre (de preferencia so os da mesma textura: as pedras em volta da cova nao clareiam a terra). Usado por tools/build_props.py."""
import os
import re

import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
V = lambda *a: np.array(a, float)


def imagens(ids):
    """src/tex_data.c -> {numero: imagem (h, w, 4)} com as cores como o GS as usa"""
    s = open(os.path.join(ROOT, "src", "tex_data.c")).read()
    arr = {m.group(1): m.group(2) for m in re.finditer(r"static const unsigned (?:int|char) (t[ip]_\w+)\[\d+\][^=]*= \{(.*?)\};", s, re.S)}
    num = lambda n: np.array([int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|\d+", re.sub(r"u\b", "", arr[n]))], np.int64)
    tab = s[s.index("const TexImage tex_images"):]
    out = {}
    for m in re.finditer(r"\{\s*(\d+),\s*(\d+),\s*(ti_\w+),\s*(tp_\w+)", tab):
        nome = "TX_" + m.group(4)[3:].upper()
        if nome not in ids:
            continue
        w, h = int(m.group(1)), int(m.group(2))
        p = num(m.group(4)); i = num(m.group(3)).reshape(h, w)
        out[ids[nome]] = np.stack([(p >> k & 255)[i] for k in (0, 8, 16, 24)], -1).astype(np.float32)
    return out


def _tris(d):
    """faces -> triangulos (n, 3, 8: posicao, cor, uv), textura e numero da face de cada um"""
    X, T, F = [], [], []
    n = 0
    for f, t in zip(d["quads"], d["quads_t"]):
        X += [f[[0, 1, 2], :8], f[[0, 2, 3], :8]]; T += [t, t]; F += [n, n]; n += 1
    for f, t in zip(d["tris"], d["tris_t"]):
        X.append(f[:, :8]); T.append(t); F.append(n); n += 1
    return np.array(X, float).reshape(-1, 3, 8), np.array(T, int), np.array(F, int), n


def _desenha(d, tex, R, lo, k, W, H, dois_lados=True):
    X, T, F, n = _tris(d)
    cor = np.zeros((H, W, 3)); zb = np.full((H, W), -1e9); quem = np.full((H, W), -1); que = np.full((H, W), -1)
    P = X[:, :, :3] @ R.T
    for i in range(len(X)):
        a = (P[i, :, 0] - lo[0]) * k; b = (P[i, :, 1] - lo[1]) * k; z = P[i, :, 2]
        x0, x1 = max(0, int(np.floor(a.min()))), min(W - 1, int(np.ceil(a.max())))
        y0, y1 = max(0, int(np.floor(b.min()))), min(H - 1, int(np.ceil(b.max())))
        ar = (a[1] - a[0]) * (b[2] - b[0]) - (a[2] - a[0]) * (b[1] - b[0])
        if x1 < x0 or y1 < y0 or abs(ar) < 1e-6 or (ar < 0 and not dois_lados):
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
        w1 = ((gx - a[0]) * (b[2] - b[0]) - (a[2] - a[0]) * (gy - b[0])) / ar
        w2 = ((a[1] - a[0]) * (gy - b[0]) - (gx - a[0]) * (b[1] - b[0])) / ar
        w0 = 1 - w1 - w2
        ok = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        if not ok.any():
            continue
        w0, w1, w2 = w0[ok], w1[ok], w2[ok]
        yy, xx = gy[ok].astype(int), gx[ok].astype(int)
        zz = w0 * z[0] + w1 * z[1] + w2 * z[2]
        m = zz > zb[yy, xx]
        c = np.stack([w0, w1, w2], 1) @ X[i, :, 3:6]
        t = T[i]
        if t < 128 and t in tex:
            im = tex[t]; uv = np.stack([w0, w1, w2], 1) @ X[i, :, 6:8]
            px = im[(np.floor(uv[:, 1] * im.shape[0]).astype(int)) % im.shape[0], (np.floor(uv[:, 0] * im.shape[1]).astype(int)) % im.shape[1]]
            c = c * px[:, :3] / 128.0
            m &= px[:, 3] >= 64
        yy, xx = yy[m], xx[m]
        cor[yy, xx] = np.minimum(c[m], 255); zb[yy, xx] = zz[m]; quem[yy, xx] = -2 if t >= 128 else F[i]      # -2: vidro
        que[yy, xx] = t
    return cor, quem, que, n


def igualar(perto, longe, tex, nome=""):
    """muda as cores de `longe` (faces de bc.finish) para baterem com as de `perto`"""
    A = np.concatenate([d[k][:, :, :3].reshape(-1, 3) for d in (perto, longe) for k in ("quads", "tris")])
    raio = np.abs(A).max() * 1.05
    N = 112
    S = None                                                  # somas por face: [todas, so a mesma textura] x [perto, longe, pixels]
    el = np.radians(16.0)
    for v in range(4):
        a = v * np.pi / 2
        frente = V(np.sin(a) * np.cos(el), np.sin(el), np.cos(a) * np.cos(el)); lado = V(np.cos(a), 0, -np.sin(a)); cima = np.cross(frente, lado)
        R = np.stack([lado, cima, frente])
        Q = A @ R.T; lo = Q[:, :2].min(0) - .02; tam = (Q[:, :2].max(0) - lo + .04).max(); k = N / tam
        cp, qp, tp, _ = _desenha(perto, tex, R, lo, k, N, N)
        cl, ql, tl, n = _desenha(longe, tex, R, lo, k, N, N, False)
        if S is None:
            S = np.zeros((2, 7, n))
        for m, ok in enumerate(((ql >= 0) & (qp >= 0), (ql >= 0) & (qp >= 0) & (tp == tl))):
            for c in range(3):
                S[m, c] += np.bincount(ql[ok], cp[ok][:, c], n); S[m, 3 + c] += np.bincount(ql[ok], cl[ok][:, c], n)
            S[m, 6] += np.bincount(ql[ok], minlength=n)
    S = np.where(S[1, 6] >= 0.25 * S[0, 6], S[1], S[0])
    num, den, px = S[:3].T, S[3:6].T, S[6]
    T = np.r_[longe["quads_t"], longe["tris_t"]].astype(int)
    f = np.ones((len(T), 3))
    for t in np.unique(T):
        i = T == t
        geral = (num[i].sum(0) + 1) / (den[i].sum(0) + 1) if px[i].sum() > 20 else np.ones(3)
        r = (num[i] + 1) / (den[i] + 1)
        w = np.clip(px[i] / 60.0, 0, 1)[:, None] * 0.8            # poucos pixels: vale mais a razao da textura inteira
        f[i] = geral * (1 - w) + r * w
    f = np.clip(f, 0.4, 2.6)
    f[T >= 128] = 1.0
    nq = len(longe["quads"])
    if nq:
        longe["quads"][:, :, 3:6] = np.clip(longe["quads"][:, :, 3:6] * f[:nq, None, :], 0, 255)
    if len(longe["tris"]):
        longe["tris"][:, :, 3:6] = np.clip(longe["tris"][:, :, 3:6] * f[nq:, None, :], 0, 255)
    m = px > 0
    print("   cor de longe %-12s x (%.2f %.2f %.2f)" % ((nome,) + tuple(np.average(f[m], axis=0, weights=px[m]) if m.any() else np.ones(3))))
