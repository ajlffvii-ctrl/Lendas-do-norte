"""Leitura dos modulos glTF do 'Medieval Village MegaKit' de Quaternius (CC0)
e uma pre-visualizacao simples (rasterizador em numpy) para escolher e montar pecas.

load(pasta, nome) -> lista de partes: dict(V (n,3), UV (n,2), F (m,3), mat (nome do material))
"""
import json
import os
import struct
import numpy as np

_CT = {5126: ("f", 4), 5123: ("H", 2), 5125: ("I", 4), 5121: ("B", 1)}
_NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def _acc(g, bins, i):
    a = g["accessors"][i]
    bv = g["bufferViews"][a["bufferView"]]
    fmt, sz = _CT[a["componentType"]]
    n = _NC[a["type"]]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", sz * n)
    buf = bins[bv["buffer"]]
    out = np.empty((a["count"], n), float)
    for k in range(a["count"]):
        out[k] = struct.unpack_from("<%d%s" % (n, fmt), buf, off + k * stride)
    return out


def _node_mat(nd):
    M = np.eye(4)
    if "matrix" in nd:
        return np.array(nd["matrix"], float).reshape(4, 4).T
    t = nd.get("translation", [0, 0, 0])
    r = nd.get("rotation", [0, 0, 0, 1])
    s = nd.get("scale", [1, 1, 1])
    x, y, z, w = r
    R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                  [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                  [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    M[:3, :3] = R * np.array(s)
    M[:3, 3] = t
    return M


def load(base, name):
    g = json.load(open(os.path.join(base, name + ".gltf")))
    bins = [open(os.path.join(base, b["uri"]), "rb").read() for b in g["buffers"]]
    parts = []

    def walk(ni, P):
        nd = g["nodes"][ni]
        M = P @ _node_mat(nd)
        if "mesh" in nd:
            for p in g["meshes"][nd["mesh"]]["primitives"]:
                V = _acc(g, bins, p["attributes"]["POSITION"])
                V = (np.c_[V, np.ones(len(V))] @ M.T)[:, :3]
                UV = _acc(g, bins, p["attributes"]["TEXCOORD_0"]) if "TEXCOORD_0" in p["attributes"] else np.zeros((len(V), 2))
                F = _acc(g, bins, p["indices"]).astype(int).reshape(-1, 3)
                mat = g["materials"][p["material"]]["name"] if "material" in p else "none"
                parts.append(dict(V=V, UV=UV, F=F, mat=mat))
        for c in nd.get("children", []):
            walk(c, M)

    roots = g["scenes"][g.get("scene", 0)]["nodes"] if "scenes" in g else range(len(g["nodes"]))
    for r in roots:
        walk(r, np.eye(4))
    return parts


def place(parts, x=0.0, y=0.0, z=0.0, yaw_deg=0.0, sx=1.0, sy=1.0, sz=1.0):
    """copia as partes giradas (em y) e deslocadas"""
    a = np.radians(yaw_deg)
    c, s = np.cos(a), np.sin(a)
    out = []
    for p in parts:
        V = p["V"] * np.array([sx, sy, sz])
        V = np.c_[V[:, 0] * c + V[:, 2] * s, V[:, 1], -V[:, 0] * s + V[:, 2] * c] + np.array([x, y, z])
        F = p["F"]
        if sx * sy * sz < 0:
            F = F[:, ::-1]
        out.append(dict(V=V, UV=p["UV"].copy(), F=F.copy(), mat=p["mat"]))
    return out


def preview(parts, texfor, out, size=(640, 480), eye=(9, 6, 11), at=(0, 2, 0), fov=50.0, sun=(0.45, 0.8, -0.35), flat=False):
    """rasterizador simples: textura (por material) * luz por face"""
    W, H = size
    img = np.zeros((H, W, 3), float)
    img[:] = (150, 180, 210)
    zb = np.full((H, W), 1e9)
    eye, at = np.array(eye, float), np.array(at, float)
    f = at - eye
    f /= np.linalg.norm(f)
    r = np.cross(f, [0, 1, 0])
    r /= np.linalg.norm(r)
    u = np.cross(r, f)
    foc = (W / 2) / np.tan(np.radians(fov) / 2)
    sun = np.array(sun, float)
    sun /= np.linalg.norm(sun)
    for p in parts:
        tex = texfor(p["mat"])
        V = p["V"] - eye
        cam = np.c_[V @ r, V @ u, V @ f]
        for tri in p["F"]:
            P = cam[tri]
            if (P[:, 2] < 0.1).any():
                continue
            sx = W / 2 + foc * P[:, 0] / P[:, 2]
            sy = H / 2 - foc * P[:, 1] / P[:, 2]
            wp = p["V"][tri]
            n = np.cross(wp[1] - wp[0], wp[2] - wp[0])
            ln = np.linalg.norm(n)
            if ln < 1e-12:
                continue
            n /= ln
            if n @ (eye - wp[0]) < 0:
                n = -n
            lit = 1.0 if flat else 0.5 + 0.6 * max(0.0, float(n @ sun))
            x0, x1 = int(max(0, np.floor(sx.min()))), int(min(W - 1, np.ceil(sx.max())))
            y0, y1 = int(max(0, np.floor(sy.min()))), int(min(H - 1, np.ceil(sy.max())))
            if x0 > x1 or y0 > y1:
                continue
            xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            d = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0])
            if abs(d) < 1e-9:
                continue
            w1 = ((xs - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (ys - sy[0])) / d
            w2 = ((sx[1] - sx[0]) * (ys - sy[0]) - (xs - sx[0]) * (sy[1] - sy[0])) / d
            w0 = 1 - w1 - w2
            m = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
            if not m.any():
                continue
            iz = w0 / P[0, 2] + w1 / P[1, 2] + w2 / P[2, 2]
            z = 1 / iz
            yy, xx = np.nonzero(m)
            yy, xx = yy + y0, xx + x0
            zz = z[m]
            ok = zz < zb[yy, xx]
            if not ok.any():
                continue
            yy, xx, zz = yy[ok], xx[ok], zz[ok]
            zb[yy, xx] = zz
            if isinstance(tex, np.ndarray):
                uv = p["UV"][tri]
                a0, a1, a2 = (w0[m][ok] / P[0, 2]) * zz, (w1[m][ok] / P[1, 2]) * zz, (w2[m][ok] / P[2, 2]) * zz
                tu = a0 * uv[0, 0] + a1 * uv[1, 0] + a2 * uv[2, 0]
                tv = a0 * uv[0, 1] + a1 * uv[1, 1] + a2 * uv[2, 1]
                th, tw = tex.shape[:2]
                c = tex[(np.floor(tv * th).astype(int)) % th, (np.floor(tu * tw).astype(int)) % tw]
            else:
                c = np.array(tex, float)
            img[yy, xx] = c * lit
    from PIL import Image
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(out)
