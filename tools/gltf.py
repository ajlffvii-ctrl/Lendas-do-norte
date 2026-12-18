"""Leitor minimo de glTF 2.0 (.gltf + .bin ou .glb)."""
import json, os, struct
import numpy as np

_CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
_NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def quat_mat(q):
    x, y, z, w = q
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def slerp(a, b, t):
    d = float(np.dot(a, b))
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        r = a + (b - a) * t
        return r / np.linalg.norm(r)
    th = np.arccos(d)
    return (np.sin((1 - t) * th) * a + np.sin(t * th) * b) / np.sin(th)


class GLTF:
    def __init__(self, path):
        self.dir = os.path.dirname(path)
        data = open(path, "rb").read()
        self.glb_bin = None
        if data[:4] == b"glTF":
            off = 12
            while off < len(data):
                ln, typ = struct.unpack_from("<I4s", data, off)
                chunk = data[off + 8: off + 8 + ln]
                if typ == b"JSON":
                    self.j = json.loads(chunk)
                elif typ == b"BIN\x00":
                    self.glb_bin = chunk
                off += 8 + ln
        else:
            self.j = json.loads(data)
        self.buffers = []
        for b in self.j.get("buffers", []):
            if "uri" in b:
                self.buffers.append(open(os.path.join(self.dir, b["uri"]), "rb").read())
            else:
                self.buffers.append(self.glb_bin)
        self.nodes = self.j["nodes"]
        self.parent = {}
        for i, n in enumerate(self.nodes):
            for c in n.get("children", []):
                self.parent[c] = i

    def acc(self, idx):
        a = self.j["accessors"][idx]
        bv = self.j["bufferViews"][a["bufferView"]]
        buf = self.buffers[bv["buffer"]]
        dt = np.dtype(_CT[a["componentType"]])
        nc = _NC[a["type"]]
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = bv.get("byteStride", 0)
        cnt = a["count"]
        if stride and stride != nc * dt.itemsize:
            raw = np.frombuffer(buf, dtype=np.uint8, count=stride * (cnt - 1) + nc * dt.itemsize, offset=off)
            out = np.stack([np.frombuffer(raw[i * stride: i * stride + nc * dt.itemsize].tobytes(), dt) for i in range(cnt)])
        else:
            out = np.frombuffer(buf, dtype=dt, count=cnt * nc, offset=off).reshape(cnt, nc) if nc > 1 else \
                np.frombuffer(buf, dtype=dt, count=cnt, offset=off)
        out = out.astype(np.float64) if dt == np.float32 else out.copy()
        if a.get("normalized") and dt != np.float32:
            out = out.astype(np.float64) / np.iinfo(dt).max
        return out

    def name(self, i):
        return self.nodes[i].get("name", "node%d" % i)

    def rest_trs(self, i):
        n = self.nodes[i]
        if "matrix" in n:
            M = np.array(n["matrix"]).reshape(4, 4).T
            t = M[:3, 3]
            s = np.linalg.norm(M[:3, :3], axis=0)
            R = M[:3, :3] / s
            # matriz -> quaternio
            w = np.sqrt(max(0, 1 + R[0, 0] + R[1, 1] + R[2, 2])) / 2
            x = np.copysign(np.sqrt(max(0, 1 + R[0, 0] - R[1, 1] - R[2, 2])) / 2, R[2, 1] - R[1, 2])
            y = np.copysign(np.sqrt(max(0, 1 - R[0, 0] + R[1, 1] - R[2, 2])) / 2, R[0, 2] - R[2, 0])
            z = np.copysign(np.sqrt(max(0, 1 - R[0, 0] - R[1, 1] + R[2, 2])) / 2, R[1, 0] - R[0, 1])
            return t, np.array([x, y, z, w]), s
        return (np.array(n.get("translation", [0, 0, 0]), float),
                np.array(n.get("rotation", [0, 0, 0, 1]), float),
                np.array(n.get("scale", [1, 1, 1]), float))

    @staticmethod
    def compose(t, q, s):
        M = np.eye(4)
        M[:3, :3] = quat_mat(q) @ np.diag(s)
        M[:3, 3] = t
        return M

    def globals(self, local_trs):
        """local_trs: dict no -> (t,q,s). Retorna dict no -> matriz global."""
        G = {}

        def g(i):
            if i in G:
                return G[i]
            t, q, s = local_trs.get(i) or self.rest_trs(i)
            L = self.compose(t, q, s)
            p = self.parent.get(i)
            G[i] = L if p is None else g(p) @ L
            return G[i]
        for i in range(len(self.nodes)):
            g(i)
        return G

    def animations(self):
        """nome -> (duracao, {no: {path: (tempos, valores, interp)}})"""
        out = {}
        for a in self.j.get("animations", []):
            ch = {}
            dur = 0.0
            for c in a["channels"]:
                s = a["samplers"][c["sampler"]]
                tm = self.acc(s["input"])
                vals = self.acc(s["output"])
                node = c["target"].get("node")
                if node is None:
                    continue
                dur = max(dur, float(tm[-1]))
                ch.setdefault(node, {})[c["target"]["path"]] = (tm, vals, s.get("interpolation", "LINEAR"))
            out[a.get("name", "anim%d" % len(out))] = (dur, ch)
        return out


def sample_channel(tm, vals, interp, t, path):
    if interp == "CUBICSPLINE":
        vals = vals.reshape(len(tm), 3, -1)[:, 1]
    if t <= tm[0]:
        return vals[0]
    if t >= tm[-1]:
        return vals[-1]
    k = int(np.searchsorted(tm, t) - 1)
    k = max(0, min(k, len(tm) - 2))
    f = (t - tm[k]) / (tm[k + 1] - tm[k]) if tm[k + 1] > tm[k] else 0.0
    if interp == "STEP":
        return vals[k]
    if path == "rotation":
        return slerp(np.array(vals[k]), np.array(vals[k + 1]), f)
    return vals[k] + (vals[k + 1] - vals[k]) * f
