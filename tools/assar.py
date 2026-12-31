"""Assa as pecas: empacota as ilhas num atlas, pinta a textura (material + dobras + oclusao) a partir da malha de alta
resolucao, reduz a malha e monta o modelo final do jogo."""
import numpy as np
import cv2
from scipy.ndimage import distance_transform_edt

import geo

SIZE = 256
SS = 4
PAD = 2


# ---------------------------------------------------------------- ruido

def _hash(i, j, k, seed):
    h = (i * 73856093) ^ (j * 19349663) ^ (k * 83492791) ^ (seed * 6542989)
    h = (h ^ (h >> 13)) * 1274126177
    return ((h ^ (h >> 16)) & 0xFFFFF) / 0xFFFFF * 2 - 1


def noise3(p, scale, seed=0):
    q = np.asarray(p, np.float64) / scale + 1000.5
    i = np.floor(q).astype(np.int64); f = q - i
    f = f * f * (3 - 2 * f)
    out = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                out = out + w * _hash(i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz, seed)
    return out


def noise2(u, v, su, sv, seed=0):
    return noise3(np.c_[u / su, v / sv, np.full(len(u), seed * 0.37)], 1.0, seed)


def fbm3(p, scale, seed=0, oct=3):
    o, a, t = 0, 1.0, 0
    for k in range(oct):
        o = o + a * noise3(p, scale / 2 ** k, seed + k); t += a; a *= 0.55
    return o / t


sst = lambda a, b, x: (lambda s: s * s * (3 - 2 * s))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1))


# ---------------------------------------------------------------- atlas

def pack(rects, W, H):
    """MaxRects (melhor lado curto), com giro. rects: lista (w,h). Devolve [(x,y,girado)] ou None"""
    free = [(0, 0, W, H)]
    out = [None] * len(rects)
    order = sorted(range(len(rects)), key=lambda i: (-max(rects[i]), -min(rects[i])))
    for i in order:
        w, h = rects[i]
        best = None
        for (fx, fy, fw, fh) in free:
            for rot, (a, b) in enumerate(((w, h), (h, w))):
                if a <= fw and b <= fh:
                    s = (min(fw - a, fh - b), max(fw - a, fh - b), fy, fx)
                    if best is None or s < best[0]:
                        best = (s, fx, fy, a, b, rot)
        if best is None:
            return None
        _, x, y, a, b, rot = best
        out[i] = (x, y, rot)
        nf = []
        for (fx, fy, fw, fh) in free:
            if x >= fx + fw or x + a <= fx or y >= fy + fh or y + b <= fy:
                nf.append((fx, fy, fw, fh)); continue
            if x > fx: nf.append((fx, fy, x - fx, fh))
            if x + a < fx + fw: nf.append((x + a, fy, fx + fw - x - a, fh))
            if y > fy: nf.append((fx, fy, fw, y - fy))
            if y + b < fy + fh: nf.append((fx, y + b, fw, fy + fh - y - b))
        free = [r for k, r in enumerate(nf) if not any((k != m and r[0] >= q[0] and r[1] >= q[1] and r[0] + r[2] <= q[0] + q[2] and
                                                        r[1] + r[3] <= q[1] + q[3] and (r != q or k > m)) for m, q in enumerate(nf))]
    return out


class Atlas:
    def _giro(self, pc, k, u):
        """giro que deixa a ilha no menor retangulo"""
        (_, _), (_, _), g = cv2.minAreaRect(u.astype(np.float32))
        g = np.radians(-g)
        R = np.array([[np.cos(g), -np.sin(g)], [np.sin(g), np.cos(g)]])
        area = lambda q: np.prod(q.max(0) - q.min(0))
        if area(u @ R.T) > 0.93 * area(u):
            R = np.eye(2)
        self.giros[id(pc), k] = R
        return R

    def __init__(self, pieces, size=SIZE, verbose=True):
        self.size = size
        self.giros = {}
        self.items = []                              # (peca, ilha, uv min, uv max, densidade)
        for pc in pieces:
            if pc.uv is None:
                continue
            isl, nomes = getattr(pc, "atl", None) or (pc.isl, pc.islands)
            for k, nm in enumerate(nomes):
                t = pc.A[isl == k]
                if len(t) == 0:
                    continue
                u = pc.uv[np.unique(t)]
                if getattr(pc, "gira", False):
                    u = u @ self._giro(pc, k, u).T
                d = pc.dens.get(nm, 1.0) if isinstance(pc.dens, dict) else pc.dens
                self.items.append((pc, k, u.min(0), u.max(0), d))
        lo, hi = 40.0, 900.0
        best = None
        for _ in range(18):
            D = 0.5 * (lo + hi)
            r = [(int(np.ceil((b[0] - a[0]) * D * d)) + 2 * PAD, int(np.ceil((b[1] - a[1]) * D * d)) + 2 * PAD) for _, _, a, b, d in self.items]
            p = None if max(max(q) for q in r) > size else pack(r, size, size)
            if p is None:
                hi = D
            else:
                lo = D; best = (D, r, p)
        self.D, self.rects, self.pos = best
        if verbose:
            use = sum(a * b for a, b in self.rects) / size ** 2
            print("  atlas: %.0f texels/m, %d ilhas, ocupacao %.0f%%" % (self.D, len(self.items), 100 * use))
        for pc in pieces:
            if pc.uv is not None:
                pc.auv = np.zeros((len(pc.uv), 2))
        for (pc, k, a, b, d), (w, h), (x, y, rot) in zip(self.items, self.rects, self.pos):
            ids = np.unique(pc.A[(getattr(pc, "atl", None) or (pc.isl, 0))[0] == k])
            q = pc.uv[ids]
            if getattr(pc, "gira", False):
                q = q @ self.giros[id(pc), k].T
            q = (q - a) * self.D * d
            hh = (b[1] - a[1]) * self.D * d
            q = np.c_[q[:, 0], hh - q[:, 1]]          # v para cima no molde = para cima na textura
            if rot:
                q = q[:, ::-1]
            pc.auv[ids] = (q + PAD + np.array([x, y])) / size


# ---------------------------------------------------------------- pintura

class Ctx:
    pass


def paint(pieces, atlas, lows, bvh, mats, light=None):
    """textura final (size,size,3) float. lows: malha reduzida de cada peca (para o detalhe das normais)"""
    n = atlas.size * SS
    img = np.zeros((n, n, 3), np.float32); cov = np.zeros((n, n), bool)
    for pc in pieces:
        if pc.uv is None:
            continue
        side = getattr(pc, "side", None)
        T, A, isl = pc.T, pc.A, pc.isl
        face = np.arange(len(T))
        if side is not None and len(pc.islands) and getattr(pc, "mirror", True):
            T, A, isl, face = T[side > 0], A[side > 0], isl[side > 0], face[side > 0]
        V = np.c_[pc.auv * n, np.zeros(len(pc.auv))]
        idb, b1, b2, _ = geo.raster(V, A, n, n)
        m = idb >= 0
        if not m.any():
            continue
        c = Ctx()
        t = idb[m]; u = b1[m][:, None]; v = b2[m][:, None]; w = 1 - u - v
        ip = lambda arr, I: arr[I[t, 0]] * w + arr[I[t, 1]] * u + arr[I[t, 2]] * v
        c.P = ip(pc.P, T)
        c.N = ip(pc.N, T); c.N /= np.maximum(np.linalg.norm(c.N, axis=1, keepdims=True), 1e-9)
        c.mu = ip(pc.mu, A)
        c.uv = ip(pc.uv, A)
        c.isl = isl[t]; c.names = pc.islands
        c.ao = ip(pc.ao[:, None], T)[:, 0]
        c.sky = ip(pc.sky[:, None], T)[:, 0]
        c.cur = ip(pc.cur[:, None], T)[:, 0]
        c.pan = ip(pc.pan[:, None], A)[:, 0] if hasattr(pc, "pan") else None
        c.pc = pc
        c.face = face[t]
        c.lig = ip(pc.ligacao, T) if getattr(pc, "ligacao", None) is not None else None      # na pose de ligacao
        lo = lows.get(pc.name)
        if lo is not None:
            LT, LA, LN = lo
            idl, l1, l2, _ = geo.raster(V, LA, n, n)
            k = idl[m]
            good = k >= 0
            Nl = c.N.copy()
            kk = np.maximum(k, 0)
            uu = l1[m][:, None]; vv = l2[m][:, None]
            q = LN[LT[kk, 0]] * (1 - uu - vv) + LN[LT[kk, 1]] * uu + LN[LT[kk, 2]] * vv
            q /= np.maximum(np.linalg.norm(q, axis=1, keepdims=True), 1e-9)
            Nl[good] = q[good]
            c.Nl = Nl
        else:
            c.Nl = c.N
        col = mats[pc.mat](c)
        img[m] = col; cov[m] = True
    # reducao com cobertura e preenchimento das margens
    s = atlas.size
    w = cov.reshape(s, SS, s, SS).sum((1, 3)).astype(np.float32)
    c = (img * cov[..., None]).reshape(s, SS, s, SS, 3).sum((1, 3)) / np.maximum(w, 1)[..., None]
    hole = w < 0.5
    ind = distance_transform_edt(hole, return_distances=False, return_indices=True)
    return c[ind[0], ind[1]], ~hole


def shade_factor(c, k_ao=0.95, k_det=1.0, k_side=0.30, k_cur=1.0, amb=0.62):
    """sombra das dobras: detalhe das normais (alta x baixa) sob luz de cima, oclusao e curvatura"""
    hemi = lambda N: amb + (1 - amb) * (0.5 + 0.5 * N[:, 1])
    f = (hemi(c.N) / hemi(c.Nl)) ** (1.6 * k_det)
    L = np.array([0.55, 0.25, 0.0])
    f = f * (1 + k_side * ((c.N - c.Nl) @ L) + 0.22 * ((np.abs(c.N[:, 2]) - np.abs(c.Nl[:, 2]))))
    f = f * (0.47 + 0.53 * np.clip(c.ao, 0, 1) ** k_ao) * (0.82 + 0.18 * c.sky)
    f = f * np.clip(1 + k_cur * c.cur, 0.62, 1.20)
    f = np.where(f < 0.55, 0.55 - (0.55 - f) * 0.45, f)            # vinco escuro, nunca preto
    f = np.where(f > 1.10, 1.10 + (f - 1.10) * 0.35, f)            # crista clara, sem estourar para branco
    return f


# ---------------------------------------------------------------- medidas por vertice

def smooth_v(a, T, it, n):
    e = np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
    e = np.vstack([e, e[:, ::-1]])
    deg = np.bincount(e[:, 0], minlength=n).astype(float)
    a = np.asarray(a, float)
    sh = a.ndim > 1
    for _ in range(it):
        if sh:
            s = np.stack([np.bincount(e[:, 0], a[e[:, 1], k], n) for k in range(a.shape[1])], -1) / np.maximum(deg, 1)[:, None]
        else:
            s = np.bincount(e[:, 0], a[e[:, 1]], n) / np.maximum(deg, 1)
        a = 0.5 * a + 0.5 * s
    return a


def prepare(pieces, body, bodyT, rays=128, maxd=0.22):
    """oclusao e curvatura de cada peca (malha de alta), com todas as pecas e o corpo na cena"""
    todas = pieces
    pieces = [pc for pc in todas if not getattr(pc, "capuz", False)]
    if len(pieces) < len(todas):                     # o capuz sai e volta: nao escurece o que fica embaixo dele
        extra = [pc for pc in todas if getattr(pc, "capuz", False)]
        prepare_([pc for pc in todas if not getattr(pc, "sem_capuz", False)], extra, body, bodyT, rays, maxd)
    return prepare_(pieces, pieces, body, bodyT, rays, maxd)


DE_UM_LADO = {"alca", "bolsa", "aba", "fecho", "fivelinha", "fivela", "ponta", "rabicho"}


def prepare_(cena, pieces, body, bodyT, rays, maxd):
    def arvore(cena):
        Ps, Ts, off = [body], [bodyT], len(body)
        for pc in cena:
            Ps.append(pc.P); Ts.append(pc.T + off); off += len(pc.P)
        return geo.BVH(np.vstack(Ps), np.vstack(Ts))
    b = arvore(cena)
    # peca espelhada (os dois lados usam a mesma textura): a sombra do que so existe de um lado apareceria no outro
    par = [pc for pc in cena if pc.name not in DE_UM_LADO]
    b2 = arvore(par) if len(par) < len(cena) and any(getattr(pc, "mirror", False) for pc in pieces) else b
    for pc in pieces:
        n = len(pc.P)
        a, s = (b2 if getattr(pc, "mirror", False) else b).ao(pc.P + pc.N * 0.001, pc.N, rays=rays, maxd=maxd, bias=0.0025)
        pc.ao, pc.sky = a.astype(float), s.astype(float)
        # curvatura: quanto a normal abre (>0 crista, <0 vinco), na escala de ~1 cm
        e = np.vstack([pc.T[:, [0, 1]], pc.T[:, [1, 2]], pc.T[:, [2, 0]]])
        d = pc.P[e[:, 1]] - pc.P[e[:, 0]]
        l = np.maximum(np.linalg.norm(d, axis=1), 1e-6)
        k = ((pc.N[e[:, 1]] - pc.N[e[:, 0]]) * d).sum(1) / l ** 2
        cnt = np.bincount(np.r_[e[:, 0], e[:, 1]], minlength=n)
        c = np.bincount(np.r_[e[:, 0], e[:, 1]], np.r_[k, k], n) / np.maximum(cnt, 1)
        c = smooth_v(c, pc.T, 2, n) * 0.010
        pc.cur = np.clip(c, -0.35, 0.35) * 0.55
    return b


def reduce_piece(pc, target, smoothN=3, bone_w=0.4, seam_w=10.0, wgt=None):
    if getattr(pc, "baixa", None) is not None:              # grade: a malha do jogo ja veio escolhida (linhas e colunas)
        T, A = pc.baixa
        return T, A, pc.N, np.zeros(len(T), int)
    if target is None or target >= len(pc.T):
        return pc.T, pc.A, pc.N, np.arange(len(pc.T))
    W = pc.W
    if W is not None:
        use = np.nonzero(W.max(0) > 0.02)[0]
        W = W[:, use]
    T, A, al = geo.decimate(pc.P, pc.T, pc.A, target, grp=pc.isl, bone=W, bone_w=bone_w, seam_w=seam_w, wgt=wgt)
    N = smooth_v(pc.N, pc.T, smoothN, len(pc.P))
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    return T, A, N, al


def palette(img, mask=None, n=256, dither=0.6):
    """256 cores (k-means no espaco Lab) e indices com difusao de erro leve"""
    h, s = img.shape[:2]
    im = np.clip(img, 0, 255).astype(np.float32)
    lab = cv2.cvtColor(im / 255.0, cv2.COLOR_RGB2Lab)
    px = lab[mask] if mask is not None else lab.reshape(-1, 3)
    cv2.setRNGSeed(3)
    k = min(n, len(np.unique(np.round(px, 1), axis=0)))
    _, _, cen = cv2.kmeans(px.astype(np.float32), k, None, (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 30, 0.2), 2, cv2.KMEANS_PP_CENTERS)
    pal = cv2.cvtColor(cen.reshape(1, -1, 3), cv2.COLOR_Lab2RGB).reshape(-1, 3) * 255
    pal = np.clip(np.round(pal), 0, 255)
    if len(pal) < n:
        pal = np.vstack([pal, np.zeros((n - len(pal), 3))])
    from scipy.spatial import cKDTree
    tr = cKDTree(pal)
    buf = im.astype(np.float64).copy()
    idx = np.zeros((h, s), np.uint8)
    for y in range(h):
        for x in range(s):
            c = buf[y, x]
            _, i = tr.query(c)
            idx[y, x] = i
            e = (c - pal[i]) * dither
            if x + 1 < s: buf[y, x + 1] += e * 7 / 16
            if y + 1 < h:
                if x: buf[y + 1, x - 1] += e * 3 / 16
                buf[y + 1, x] += e * 5 / 16
                if x + 1 < s: buf[y + 1, x + 1] += e / 16
    return idx, pal


def mips(img, pal):
    from scipy.spatial import cKDTree
    tr = cKDTree(pal)
    out = []
    a = np.asarray(img, float)
    for _ in range(3):
        s = a.shape[0] // 2
        a = a.reshape(s, 2, s, 2, 3).mean((1, 3))
        _, i = tr.query(np.clip(a, 0, 255).reshape(-1, 3))
        out.append(i.reshape(s, s).astype(np.uint8))
    return out
