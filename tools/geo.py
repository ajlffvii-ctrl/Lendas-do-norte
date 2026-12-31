"""Ligacao Python <-> geolib.c (BVH, rasterizador, tecido, reducao de malha)."""
import ctypes
import os
import subprocess

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SO = os.path.join(HERE, "geolib.so")


def _lib():
    src = os.path.join(HERE, "geolib.c")
    if not os.path.exists(SO) or os.path.getmtime(SO) < os.path.getmtime(src):
        subprocess.check_call(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", "-shared", "-fPIC",
                               "-o", SO, src, "-lm"])
    L = ctypes.CDLL(SO)
    L.bvh_build.restype = ctypes.c_void_p
    return L


L = _lib()


def _f(a):
    return np.ascontiguousarray(a, np.float32)


def _i(a):
    return np.ascontiguousarray(a, np.int32)


def _p(a):
    return None if a is None else a.ctypes.data_as(ctypes.c_void_p)


class BVH:
    def __init__(self, P, T):
        self.P, self.T = _f(P), _i(T)
        self.h = ctypes.c_void_p(L.bvh_build(_p(self.P), len(self.P), _p(self.T), len(self.T)))
        e1 = self.P[self.T[:, 1]] - self.P[self.T[:, 0]]
        e2 = self.P[self.T[:, 2]] - self.P[self.T[:, 0]]
        n = np.cross(e1, e2)
        self.fn = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-20)

    def __del__(self):
        try:
            L.bvh_free(self.h)
        except Exception:
            pass

    def closest(self, Q, maxd=10.0):
        Q = _f(Q)
        n = len(Q)
        tri = np.zeros(n, np.int32); bc = np.zeros((n, 3), np.float32); d = np.zeros(n, np.float32)
        L.bvh_closest(self.h, _p(Q), n, ctypes.c_float(maxd), _p(tri), _p(bc), _p(d))
        return tri, bc, d

    def point(self, tri, bc):
        return (self.P[self.T[tri]] * bc[:, :, None]).sum(1)

    def signed(self, Q, maxd=10.0):
        """distancia com sinal (negativa = dentro), pelo lado da normal da face mais proxima"""
        tri, bc, d = self.closest(Q, maxd)
        c = self.point(tri, bc)
        s = np.einsum("ij,ij->i", Q - c, self.fn[tri])
        return np.where(s < 0, -d, d), tri, bc

    def rays(self, O, D, tmin=0.0, tmax=100.0):
        O, D = _f(O), _f(D)
        n = len(O)
        tri = np.zeros(n, np.int32); t = np.zeros(n, np.float32); uv = np.zeros((n, 2), np.float32)
        L.bvh_rays(self.h, _p(O), _p(D), n, ctypes.c_float(tmin), ctypes.c_float(tmax), _p(tri), _p(t), _p(uv))
        return tri, t, uv

    def ao(self, P, N, rays=64, maxd=0.2, bias=0.002):
        P, N = _f(P), _f(N)
        a = np.zeros(len(P), np.float32); s = np.zeros(len(P), np.float32)
        L.bvh_ao(self.h, _p(P), _p(N), len(P), rays, ctypes.c_float(maxd), ctypes.c_float(bias), _p(a), _p(s))
        return a, s


def raster(V, T, W, H, cull=0, two=None):
    V, T = _f(V), _i(T)
    zb = np.full(W * H, -1e30, np.float32); idb = np.full(W * H, -1, np.int32)
    b1 = np.zeros(W * H, np.float32); b2 = np.zeros(W * H, np.float32)
    tw = None if two is None else np.ascontiguousarray(two, np.uint8)
    L.raster(_p(V), _p(T), len(T), W, H, _p(zb), _p(idb), _p(b1), _p(b2), cull, _p(tw))
    return idb.reshape(H, W), b1.reshape(H, W), b2.reshape(H, W), zb.reshape(H, W)


def interp(attr, T, idb, b1, b2):
    """atributo por vertice (n,k) -> imagem (h,w,k)"""
    m = idb >= 0
    t = T[idb[m]]
    u, v = b1[m][:, None], b2[m][:, None]
    out = np.zeros(idb.shape + (attr.shape[1],), np.float32)
    out[m] = attr[t[:, 0]] * (1 - u - v) + attr[t[:, 1]] * u + attr[t[:, 2]] * v
    return out


def vnormals(P, T):
    n = np.zeros_like(P, dtype=np.float64)
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    for k in range(3):
        np.add.at(n, T[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-20)


def cloth(x, v, w, E, l0, ce, Bd, b0, cb, S, sl0, sl1, cs, bodyP, bodyT, thick, fric, rest, selfd=0.0, self_every=4,
          tgt0=None, tgt1=None, tk=None, sub=15, dt=1 / 60.0, gravity=9.8, damp=2.0, maxv=2.5, body_thick=None,
          bodyT2=None, psel=None, lado=None, lado_e=0.0012):
    """x, v alterados no lugar. bodyP: (frames+1, nv, 3). lado: meia peca, por particula (1 = x >= lado_e, 2 = x = 0)"""
    x = _f(x).copy(); v = _f(v).copy()
    w = _f(w); E = _i(E); l0 = _f(l0); ce = _f(ce); Bd = _i(Bd); b0 = _f(b0); cb = _f(cb)
    S = _i(S).reshape(-1, 2); sl0 = _f(sl0); sl1 = _f(sl1)
    bodyP = _f(bodyP); bodyT = _i(bodyT)
    thick = _f(np.broadcast_to(thick, len(x))); fric = _f(np.broadcast_to(fric, len(x)))
    rest = _f(rest)
    frames = len(bodyP) - 1
    a0 = None if tgt0 is None else _f(tgt0); a1 = None if tgt1 is None else _f(tgt1); ak = None if tk is None else _f(tk)
    bt = None if body_thick is None else _f(body_thick)
    st = np.zeros(4, np.int32)
    T2 = None if bodyT2 is None else _i(bodyT2)
    ps = None if psel is None else np.ascontiguousarray(psel, np.uint8)
    ld = None if lado is None else np.ascontiguousarray(lado, np.uint8)
    L.cloth_lado(_p(ld), ctypes.c_float(lado_e))
    L.cloth_run(len(x), _p(x), _p(v), _p(w), len(E), _p(E), _p(l0), _p(ce), len(Bd), _p(Bd), _p(b0), _p(cb),
                len(S), _p(S), _p(sl0), _p(sl1), ctypes.c_float(cs),
                bodyP.shape[1], _p(bodyP), len(bodyT), _p(bodyT), _p(bt), 0 if T2 is None else len(T2), _p(T2), _p(ps),
                _p(thick), _p(fric),
                _p(a0), _p(a1), _p(ak), _p(rest), ctypes.c_float(selfd), self_every,
                frames, sub, ctypes.c_float(dt), ctypes.c_float(gravity), ctypes.c_float(damp), ctypes.c_float(maxv), _p(st))
    return x, v


def decimate(P, T, A, target, grp=None, bone=None, bone_w=0.6, wgt=None, lock=None, seam_w=8.0):
    """P posicoes soldadas, T triangulos, A atributo por canto (indices). Devolve T, A, alive."""
    P = _f(P); T = _i(T).copy(); A = _i(A).copy()
    g = None if grp is None else _i(grp)
    b = None if bone is None else _f(bone)
    wg = None if wgt is None else _f(wgt)
    lk = None if lock is None else np.ascontiguousarray(lock, np.uint8)
    al = np.zeros(len(T), np.uint8)
    L.decimate(len(P), _p(P), len(T), _p(T), _p(A), _p(g), _p(b), 0 if b is None else b.shape[1], ctypes.c_float(bone_w),
               _p(wg), _p(lk), ctypes.c_float(seam_w), int(target), _p(al))
    al = al.astype(bool)
    return T[al], A[al], np.nonzero(al)[0]


# ------------------------------------------------------------------ previa

def look(yaw, pitch):
    cy, sy = np.cos(yaw), np.sin(yaw)
    cp, sp = np.cos(pitch), np.sin(pitch)
    # yaw 0 = camera na frente do personagem (+z), olhando para -z
    R = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]]) @ np.array([[cy, 0, -sy], [0, 1, 0], [sy, 0, cy]])
    return R


def bilinear(img, uv, wrap=False):
    h, w = img.shape[:2]
    x = uv[:, 0] * w - 0.5; y = uv[:, 1] * h - 0.5
    x0 = np.floor(x).astype(int); y0 = np.floor(y).astype(int)
    fx = (x - x0)[:, None]; fy = (y - y0)[:, None]
    if wrap:
        X0, X1, Y0, Y1 = x0 % w, (x0 + 1) % w, y0 % h, (y0 + 1) % h
    else:
        X0, X1 = np.clip(x0, 0, w - 1), np.clip(x0 + 1, 0, w - 1)
        Y0, Y1 = np.clip(y0, 0, h - 1), np.clip(y0 + 1, 0, h - 1)
    im = img.reshape(h, w, -1).astype(np.float32)
    return (im[Y0, X0] * (1 - fx) + im[Y0, X1] * fx) * (1 - fy) + (im[Y1, X0] * (1 - fx) + im[Y1, X1] * fx) * fy


def render(meshes, yaw=0.4, pitch=0.08, center=(0, 1, 0), span=2.0, W=500, H=700, ss=2, bg=(58, 60, 64),
           amb=0.55, kd=0.62, light=(0.35, 0.75, 0.55), shadow=False, flat=False, world_light=False):
    """meshes: lista de dicts {P, T, col (n,3) ou None, uv, tex, nrm (opcional), two, uvT (indices de uv por canto)}.
    span = altura visivel em metros. Luz como a do jogo (ambiente + difusa), presa a camera (ou ao mundo)."""
    R = look(yaw, pitch)
    w, h = W * ss, H * ss
    s = h / span
    zbest = np.full((h, w), -1e30, np.float32)
    img = np.zeros((h, w, 3), np.float32)
    img[:] = np.linspace(1.12, 0.8, h)[:, None, None] * np.array(bg, np.float32)
    Lw = np.array(light, float); Lw /= np.linalg.norm(Lw)
    if not world_light:
        Lw = R.T @ Lw
    allP, allT, off = [], [], 0
    for m in meshes:
        allP.append(m["P"]); allT.append(m["T"] + off); off += len(m["P"])
    bvh = BVH(np.vstack(allP), np.vstack(allT)) if shadow else None
    for m in meshes:
        P, T = np.asarray(m["P"], float), np.asarray(m["T"], int)
        q = (P - np.array(center)) @ R.T
        V = np.c_[w / 2 + q[:, 0] * s, h / 2 - q[:, 1] * s, q[:, 2]]
        N = m.get("nrm")
        if N is None:
            N = vnormals(P, T)
        two = m.get("two")
        # y para baixo na tela: frente = area negativa
        idb, b1, b2, z = raster(V, T, w, h, cull=-1, two=two)
        mk = (idb >= 0) & (z > zbest)
        if not mk.any():
            continue
        t = T[idb[mk]]
        u, v = b1[mk][:, None], b2[mk][:, None]
        n = N[t[:, 0]] * (1 - u - v) + N[t[:, 1]] * u + N[t[:, 2]] * v
        if flat:
            fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
            n = fn[idb[mk]]
        n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        back = (n @ R[2]) < 0
        fcn = np.cross(P[t[:, 1]] - P[t[:, 0]], P[t[:, 2]] - P[t[:, 0]]) @ R[2]
        n[fcn < 0] *= -1
        dif = np.clip(n @ Lw, 0, 1)
        if shadow:
            pw = P[t[:, 0]] * (1 - u - v) + P[t[:, 1]] * u + P[t[:, 2]] * v
            hit, _, _ = bvh.rays(pw + n * 0.004, np.tile(Lw, (len(pw), 1)), 1e-3, 3.0)
            dif = np.where(hit >= 0, dif * 0.25, dif)
        k = (amb + kd * dif)[:, None]
        if m.get("tex") is not None:
            uvT = m.get("uvT")
            uvt = m["uv"][(T if uvT is None else uvT)[idb[mk]]]
            uv = uvt[:, 0] * (1 - u - v) + uvt[:, 1] * u + uvt[:, 2] * v
            c = bilinear(m["tex"], uv, wrap=m.get("wrap", False))[:, :3]
            if m.get("col") is not None:
                cc = m["col"]
                c = c * (cc[t[:, 0]] * (1 - u - v) + cc[t[:, 1]] * u + cc[t[:, 2]] * v) / 128.0
        else:
            cc = np.asarray(m["col"], float)
            if cc.ndim == 1:
                c = np.tile(cc, (len(t), 1))
            else:
                c = cc[t[:, 0]] * (1 - u - v) + cc[t[:, 1]] * u + cc[t[:, 2]] * v
        img[mk] = c * k
        zbest[mk] = z[mk]
    img = np.clip(img, 0, 255)
    if ss > 1:
        img = img.reshape(H, ss, W, ss, 3).mean((1, 3))
    return img.astype(np.uint8)
