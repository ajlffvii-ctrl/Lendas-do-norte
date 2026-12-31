"""Roupas costuradas de verdade: moldes 2D (frente e costas), triangulados, costurados em volta do corpo e
simulados (tools/geolib.c) ate o pano cair sozinho; depois a peca volta para a pose de bind do jogo."""
import numpy as np
from scipy.spatial import Delaunay, cKDTree
from matplotlib.path import Path

import geo
import packlib as pl


# ---------------------------------------------------------------- pose

def quat(R):
    """matriz (…,3,3) -> quaternion (w,x,y,z)"""
    from scipy.spatial.transform import Rotation
    return Rotation.from_matrix(R)


class Posed:
    """corpo de alta resolucao + esqueleto; poses por transformacoes locais dos ossos"""

    def __init__(self, key):
        self.key = key
        self.sk = pl.Skel(key)
        self.b = pl.body(key, self.sk)
        g = self.sk.g
        s = g.j["skins"][0]
        joints = s["joints"]
        self.parent = np.full(len(joints), -1)
        for i, nd in enumerate(g.nodes):
            for c in nd.get("children", []):
                if c in joints and i in joints:
                    self.parent[joints.index(c)] = joints.index(i)
        self.order = []
        todo = [i for i in range(len(joints)) if self.parent[i] < 0]
        while todo:
            i = todo.pop(0)
            self.order.append(i)
            todo += [c for c in range(len(joints)) if self.parent[c] == i]
        self.idx = self.sk.idx
        self.bind = self.sk.bind
        self.local0 = self.locals(self.bind)
        # solda o corpo (costuras de uv) para colisao
        key_ = np.round(self.b["P"], 5)
        _, first, inv = np.unique(key_, axis=0, return_index=True, return_inverse=True)
        self.wP = self.b["P"][first]; self.wJ = self.b["J"][first]; self.wW = self.b["W"][first]
        T = inv.ravel()[self.b["T"]]
        self.wT = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
        self.caps = []

        # partes: tronco/pernas, bracos e maos (osso dominante)
        names = self.sk.names
        cls = np.zeros(len(names), int)
        for i, n in enumerate(names):
            if n.startswith(("hand", "thumb", "index", "middle", "ring", "pinky")):
                cls[i] = 2
            elif n.startswith(("upperarm", "lowerarm")):
                cls[i] = 1
        self.bone_cls = cls
        dom = self.wJ[np.arange(len(self.wP)), np.argmax(self.wW, 1)]
        vc = cls[dom]
        tc = vc[self.wT]
        self.noHand = self._cap(self.wT[(tc < 2).any(1)])
        self.torso = self.wT[(tc == 0).all(1)]
        side = np.sign(self.wP[:, 0])[self.wT].sum(1)
        self.arm = {1: self.wT[(tc > 0).any(1) & (side > 0)], -1: self.wT[(tc > 0).any(1) & (side < 0)]}
        self.vcls = vc

    def _cap(self, T):
        """fecha as bocas abertas da malha (pulso) com um leque; o centro e a media do laco em cada pose"""
        cnt = {}
        for t in T:
            for k in range(3):
                a, b = int(t[k]), int(t[(k + 1) % 3])
                cnt[(a, b)] = 1
        bd = {a: b for (a, b) in cnt if (b, a) not in cnt}
        self.caps = []
        extra = []
        seen = set()
        n = len(self.wP)
        for s in list(bd):
            if s in seen:
                continue
            loop, c = [], s
            while c not in seen and c in bd:
                seen.add(c); loop.append(c); c = bd[c]
            if c != s or len(loop) < 3 or len(loop) > 80:
                continue
            m = n + len(self.caps)
            self.caps.append(np.array(loop))
            extra += [[loop[(i + 1) % len(loop)], loop[i], m] for i in range(len(loop))]
        return np.vstack([T, np.array(extra, int).reshape(-1, 3)])

    def locals(self, G):
        L = np.zeros_like(G)
        for i in range(len(G)):
            p = self.parent[i]
            L[i] = G[i] if p < 0 else np.linalg.inv(G[p]) @ G[i]
        return L

    def globals(self, L):
        G = np.zeros_like(L)
        for i in self.order:
            p = self.parent[i]
            G[i] = L[i] if p < 0 else G[p] @ L[i]
        return G

    def from_skin(self, S):
        """matrizes de pele do jogo (bind -> pose) -> locais"""
        return self.locals(np.array([S[i] @ self.bind[i] for i in range(len(S))]))

    def mix(self, L0, L1, t):
        """interpola duas poses locais (slerp)"""
        from scipy.spatial.transform import Rotation, Slerp
        out = L0.copy()
        for i in range(len(L0)):
            ra, rb = L0[i][:3, :3], L1[i][:3, :3]
            if np.abs(ra - rb).max() > 1e-6:
                sl = Slerp([0, 1], Rotation.from_matrix(np.array([ra, rb])))
                out[i][:3, :3] = sl(t).as_matrix()
            out[i][:3, 3] = L0[i][:3, 3] * (1 - t) + L1[i][:3, 3] * t
        return out

    def skin(self, L):
        G = self.globals(L)
        return np.array([G[i] @ np.linalg.inv(self.bind[i]) for i in range(len(G))])

    def pose_body(self, S):
        Ph = np.c_[self.wP, np.ones(len(self.wP))]
        out = np.zeros_like(self.wP)
        for k in range(4):
            out += np.einsum("nij,nj->ni", S[self.wJ[:, k]], Ph)[:, :3] * self.wW[:, k:k + 1]
        if self.caps:
            out = np.vstack([out] + [out[c].mean(0)[None] for c in self.caps])
        return out

    def neutral(self, S_ref, armk=1.0):
        """pose do molde: pernas e tronco do bind, bracos soltos (do parado do jogo)"""
        Lr = self.from_skin(S_ref)
        L = self.local0.copy()
        for i, n in enumerate(self.sk.names):
            if n.startswith(("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")):
                L[i] = Lr[i]
        return self.mix(self.local0, L, armk) if armk < 1 else L


# ---------------------------------------------------------------- molde

def resample(poly, h, closed=False, n=None):
    """pontos igualmente espacados (~h) numa linha quebrada"""
    p = np.asarray(poly, float)
    if closed:
        p = np.vstack([p, p[:1]])
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    n = n or max(1, int(round(d[-1] / h)))
    s = np.linspace(0, d[-1], n + 1)
    q = np.stack([np.interp(s, d, p[:, i]) for i in range(p.shape[1])], -1)
    return q[:-1] if closed else q


def curve(p0, p1, p2, n=12):
    """bezier quadratica"""
    t = np.linspace(0, 1, n)[:, None]
    return (1 - t) ** 2 * np.array(p0) + 2 * t * (1 - t) * np.array(p1) + t ** 2 * np.array(p2)


class Panel:
    """um pano 2D: contorno (lista de trechos com nome) triangulado com pontos ~h; trechos extras por dentro (linhas)"""

    def __init__(self, segs, h, lines=(), counts=None):
        """segs: lista de (nome, pontos (k,2)) em sequencia fechada (o fim de um = comeco do proximo)"""
        pts, self.seg = [], {}
        n = 0
        for name, p in segs:
            q = resample(p, h, n=(counts or {}).get(name))
            idx = list(range(n, n + len(q)))
            pts.append(q[:-1])
            self.seg[name] = idx
            n += len(q) - 1
        B = np.vstack(pts)
        for name in self.seg:
            self.seg[name] = np.array([i % n for i in self.seg[name]])
        self.nb = n
        extra = []
        m = n
        self.line = {}
        for name, p in lines:
            q = resample(p, h)
            ids = []
            for r in q:
                d = np.linalg.norm(B - r, axis=1)
                if d.min() < 0.45 * h:
                    ids.append(int(np.argmin(d)))
                else:
                    ids.append(m); extra.append(r); m += 1
            self.line[name] = np.array(ids)
        E = np.array(extra).reshape(-1, 2)
        fixed = np.vstack([B, E]) if len(E) else B
        # reticulado triangular por dentro
        lo, hi = B.min(0), B.max(0)
        hy = h * np.sqrt(3) / 2
        rows = []
        for j, y in enumerate(np.arange(lo[1], hi[1] + hy, hy)):
            xs = np.arange(lo[0] + (h / 2 if j % 2 else 0), hi[0] + h, h)
            rows.append(np.c_[xs, np.full(len(xs), y)])
        G = np.vstack(rows)
        path = Path(np.vstack([B, B[:1]]), closed=True)
        G = G[path.contains_points(G)]
        d, _ = cKDTree(fixed).query(G)
        G = G[d > 0.62 * h]
        for name, ids in self.line.items():          # nada muito perto das linhas internas (elas viram arestas)
            q = fixed[ids]
            for a_, b_ in zip(q[:-1], q[1:]):
                e = b_ - a_
                s = np.clip(((G - a_) @ e) / (e @ e), 0, 1)
                G = G[np.linalg.norm(G - a_ - s[:, None] * e, axis=1) > 0.5 * h]
        P = np.vstack([fixed, G])
        tri = Delaunay(P).simplices
        cen = P[tri].mean(1)
        ok = path.contains_points(cen)
        a, b, c = P[tri[:, 0]], P[tri[:, 1]], P[tri[:, 2]]
        area = 0.5 * ((b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (c[:, 0] - a[:, 0]) * (b[:, 1] - a[:, 1]))
        ok &= np.abs(area) > 0.02 * h * h
        tri = tri[ok]
        area = area[ok]
        tri[area < 0] = tri[area < 0][:, [0, 2, 1]]
        self.P, self.T = P, tri


def edges(T):
    e = np.sort(np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), axis=1)
    return np.unique(e, axis=0)


def bend_pairs(T):
    """pares de vertices opostos a cada aresta interna"""
    m = {}
    for t in T:
        for k in range(3):
            a, b, c = t[k], t[(k + 1) % 3], t[(k + 2) % 3]
            m.setdefault((min(a, b), max(a, b)), []).append(c)
    return np.array([v for v in m.values() if len(v) == 2])


class Cloth:
    """varios panos num estado so"""

    def __init__(self):
        self.x = np.zeros((0, 3)); self.uv = np.zeros((0, 2)); self.T = np.zeros((0, 3), int)
        self.pan = np.zeros(0, int); self.rest = np.zeros((0, 3))
        self.names = []
        self.seams = []
        self.tags = []
        self.l0s = np.zeros((0, 2))
        self.bodyT2 = None      # corpo alternativo (ex.: sem bracos) para as particulas com attr["psel"] = 1
        self.attr = {}          # dados por vertice que acompanham o refino
        self.lines = {}         # linhas de vertices com nome (bordas, cava...)

    def add(self, panel, x, name, flip=False, stretch=(1.0, 1.0)):
        off = len(self.x)
        self.x = np.vstack([self.x, x])
        self.uv = np.vstack([self.uv, panel.P])
        T = panel.T[:, [0, 2, 1]] if flip else panel.T
        self.T = np.vstack([self.T, T + off])
        k = len(self.names)
        self.pan = np.r_[self.pan, np.full(len(x), k)]
        self.l0s = np.vstack([self.l0s, np.tile(stretch, (len(x), 1))])
        self.names.append((name, off, panel))
        for k_, ids in list(panel.seg.items()) + list(panel.line.items()):
            self.lines[name + ":" + k_] = np.asarray(ids) + off
        return off

    def sew(self, a, b, tag=""):
        self.seams.append(np.c_[a, b])
        self.tags.append(tag)

    def open_seams(self, tag):
        """solta as costuras provisorias (alinhavo)"""
        k = [i for i, t in enumerate(self.tags) if t != tag]
        self.seams = [self.seams[i] for i in k]
        self.tags = [self.tags[i] for i in k]
        self.S = np.vstack(self.seams) if self.seams else np.zeros((0, 2), int)

    def finish(self, bend=1.0, stretch_c=2e-8, bend_c=2e-6):
        self.E = edges(self.T)
        uvs = self.uv * 1.0
        a, b = self.E[:, 0], self.E[:, 1]
        d = (uvs[a] - uvs[b]) * 0.5 * (self.l0s[a] + self.l0s[b])
        self.l0 = np.linalg.norm(d, axis=1)
        self.ce = np.full(len(self.E), stretch_c)
        self.B = bend_pairs(self.T)
        a, b = self.B[:, 0], self.B[:, 1]
        d = (uvs[a] - uvs[b]) * 0.5 * (self.l0s[a] + self.l0s[b])
        self.b0 = np.linalg.norm(d, axis=1) * bend
        self.cb = np.full(len(self.B), bend_c)
        self.S = np.vstack(self.seams) if self.seams else np.zeros((0, 2), int)
        self.v = np.zeros_like(self.x)
        self.w = np.ones(len(self.x))
        # descanso 3D para a colisao do pano com ele mesmo: panos diferentes longe um do outro
        self.rest = np.c_[uvs * self.l0s, self.pan * 10.0]
        rng = np.random.RandomState(0)
        p = rng.permutation(len(self.E)); self.E, self.l0, self.ce = self.E[p], self.l0[p], self.ce[p]
        p = rng.permutation(len(self.B)); self.B, self.b0, self.cb = self.B[p], self.b0[p], self.cb[p]

    def run(self, bodyP, bodyT, sl0=0.0, sl1=0.0, thick=0.004, fric=0.4, gravity=9.8, damp=2.0, sub=15, dt=1 / 60.0,
            selfd=0.0, self_every=4, tgt0=None, tgt1=None, tk=None, maxv=2.5, cs=0.0, order=True):
        psel = self.attr.get("psel")
        ns = len(self.S)
        s0 = np.broadcast_to(np.asarray(sl0, float), (ns,)); s1 = np.broadcast_to(np.asarray(sl1, float), (ns,))
        self.x, self.v = geo.cloth(self.x, self.v, self.w, self.E, self.l0, self.ce, self.B, self.b0, self.cb,
                                   self.S, s0, s1, cs, bodyP, bodyT, thick, fric, self.rest, selfd, self_every,
                                   tgt0, tgt1, tk, sub, dt, gravity, damp, maxv, bodyT2=self.bodyT2,
                                   psel=None if psel is None else psel > 0.5, lado=self.lado())
        self.x = self.x.astype(float); self.v = self.v.astype(float)

    def lado(self):
        """meia peca: attr['meio'] = 1 nos pontos da costura do meio (ficam em x = 0); os outros nao passam para o lado de la"""
        m = self.attr.get("meio")
        return None if m is None else np.where(m > 0.99, 2, 1)

    def seam_gap(self):
        if not len(self.S):
            return 0.0
        return np.linalg.norm(self.x[self.S[:, 0]] - self.x[self.S[:, 1]], axis=1)


    def refine(self, bend=1.0, bend_c=2e-6, stretch_c=2e-8):
        """cada triangulo vira 4 (molde e pano), costuras incluidas"""
        T = self.T
        e = np.sort(np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), axis=1)
        ue, inv = np.unique(e, axis=0, return_inverse=True)
        inv = inv.ravel()
        n, m = len(self.x), len(T)
        mid = n + inv
        a, b = ue[:, 0], ue[:, 1]
        self.x = np.vstack([self.x, (self.x[a] + self.x[b]) / 2])
        self.v = np.vstack([self.v, (self.v[a] + self.v[b]) / 2])
        self.uv = np.vstack([self.uv, (self.uv[a] + self.uv[b]) / 2])
        self.l0s = np.vstack([self.l0s, (self.l0s[a] + self.l0s[b]) / 2])
        self.pan = np.r_[self.pan, self.pan[a]]
        for k in list(self.attr):
            self.attr[k] = np.concatenate([self.attr[k], (self.attr[k][a] + self.attr[k][b]) / 2])
        m0, m1, m2 = mid[:m], mid[m:2 * m], mid[2 * m:]
        self.T = np.vstack([np.c_[T[:, 0], m0, m2], np.c_[m0, T[:, 1], m1], np.c_[m2, m1, T[:, 2]], np.c_[m0, m1, m2]])
        emap = {(int(p), int(q)): n + i for i, (p, q) in enumerate(ue)}
        def ek(p, q):
            return emap.get((min(int(p), int(q)), max(int(p), int(q))))
        ns = []
        for S in self.seams:
            extra = []
            for (p, q), (r, s) in zip(S[:-1], S[1:]):
                i, j = ek(p, r), ek(q, s)
                if i is not None and j is not None:
                    extra.append([i, j])
            ns.append(np.vstack([S, np.array(extra, int).reshape(-1, 2)]))
        # mantem a ordem ao longo da costura (para refinar de novo)
        out = []
        for S0, S in zip(self.seams, ns):
            k = len(S0); ex = S[k:]
            if len(ex) == k - 1:
                z = np.zeros((2 * k - 1, 2), int); z[0::2] = S0; z[1::2] = ex; out.append(z)
            else:
                out.append(S)
        self.seams = out
        self.lines = {k: self._ref_line(v, ek) for k, v in self.lines.items()}
        x, v = self.x, self.v
        self.finish(bend=bend, bend_c=bend_c, stretch_c=stretch_c)
        self.x, self.v = x, v

    @staticmethod
    def _ref_line(ids, ek):
        out = [ids[0]]
        for a, b in zip(ids[:-1], ids[1:]):
            m = ek(a, b)
            if m is not None:
                out.append(m)
            out.append(b)
        return np.array(out)
