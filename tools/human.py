"""Monta personagens humanos realistas a partir dos Universal Base Characters (Quaternius, CC0)
e das animacoes da Universal Animation Library: corpo + cabelo/barba + roupa pintada + acessorios."""
import numpy as np
from PIL import Image
import gltf

UBC = "/home/claude/assets/ubc/Universal Base Characters[Standard]/"
BODY = UBC + "Base Characters/Godot - UE/"
TEX = UBC + "Base Characters/Textures/"
HAIR = UBC + "Hairstyles/Rigged to Head Bone/glTF (Godot -Unreal)/"
ANIM = "/home/claude/assets/ual/Universal Animation Library[Standard]/Unreal-Godot/UAL1_Standard.glb"

_tex = {}


def tex(path):
    if path not in _tex:
        _tex[path] = np.asarray(Image.open(path).convert("RGB")).astype(np.float32)
    return _tex[path]


def sample(img, uv):
    h, w, _ = img.shape
    u = np.clip(((uv[:, 0] % 1.0) * (w - 1)).round().astype(int), 0, w - 1)
    v = np.clip(((uv[:, 1] % 1.0) * (h - 1)).round().astype(int), 0, h - 1)   # glTF: v para baixo
    return img[v, u]


class Character:
    """Malha acumulada em pose de bind, com pesos nos ossos do esqueleto do corpo."""

    def __init__(self, body_file, skin_tex):
        self.g = gltf.GLTF(BODY + body_file)
        sk = self.g.j["skins"][0]
        self.joints = sk["joints"]                       # indices de no
        self.jname = [self.g.name(j) for j in self.joints]
        self.jidx = {n: i for i, n in enumerate(self.jname)}
        self.ibm = self.g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.G = self.g.globals({})
        self.bindG = [np.linalg.inv(m) for m in self.ibm]   # global de cada osso na pose de bind
        self.pos, self.tris, self.cols, self.wb, self.ww, self.tag = [], [], [], [], [], []
        self.nv = 0
        img = tex(TEX + skin_tex)
        for mesh in self.g.j["meshes"]:
            for p in mesh["primitives"]:
                mat = self.g.j["materials"][p["material"]]["name"]
                if mat != "MI_Superhero_Male" and mat != "MI_Superhero_Female":
                    continue   # olhos e sobrancelhas sao refeitos depois
                self._add_skinned(p, img, "body")

    # ---------- entrada de malhas ----------
    def _add_skinned(self, prim, img, tag, tint=None):
        A = prim["attributes"]
        V = self.g.acc(A["POSITION"])
        UV = self.g.acc(A["TEXCOORD_0"])
        J = self.g.acc(A["JOINTS_0"]).astype(int)
        W = self.g.acc(A["WEIGHTS_0"]).astype(float)
        I = self.g.acc(prim["indices"]).reshape(-1, 3)
        # pose de bind: soma ponderada (normalmente identidade)
        P = np.zeros_like(V)
        for k in range(4):
            M = np.einsum("nij,nj->ni", self._bindskin(J[:, k]), np.c_[V, np.ones(len(V))])[:, :3]
            P += M * W[:, k:k + 1]
        self._append(P, I, UV, img, J, W, tag, tint)

    def _bindskin(self, jidx):
        return np.array([self.bindG[j] @ self.ibm[j] for j in range(len(self.joints))])[jidx]

    def _append(self, P, I, UV, img, J, W, tag, tint):
        # solda vertices de mesma posicao (costuras de UV) para a reducao nao abrir buracos
        key = np.round(P, 5)
        _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
        inv = inv.ravel()
        Pw = P[first]
        Jw, Ww = J[first], W[first]
        top = np.argsort(-Ww, axis=1)[:, :2]
        wb = np.take_along_axis(Jw, top, 1)
        ww = np.take_along_axis(Ww, top, 1)
        ww = ww / np.maximum(ww.sum(1, keepdims=True), 1e-9)
        wb[ww[:, 1] < 0.02, 1] = wb[ww[:, 1] < 0.02, 0]
        tris = inv[I]
        if img is not None:
            c = (sample(img, UV[I[:, 0]]) + sample(img, UV[I[:, 1]]) + sample(img, UV[I[:, 2]]) +
                 sample(img, (UV[I[:, 0]] + UV[I[:, 1]] + UV[I[:, 2]]) / 3) * 2) / 5
        else:
            c = np.full((len(I), 3), 180.0)
        if tint is not None:
            lum = c.mean(1, keepdims=True) / 140.0
            c = np.clip(np.array(tint)[None, :] * lum, 0, 255)
        self.pos.append(Pw)
        self.tris.append(tris + self.nv)
        self.cols.append(c)
        self.wb.append(wb)
        self.ww.append(ww)
        self.tag += [tag] * len(tris)
        self.nv += len(Pw)

    def add_hair(self, file, tint):
        """Cabelo/barba preso ao osso da cabeca do corpo (funciona com outras proporcoes)."""
        h = gltf.GLTF(HAIR + file)
        sk = h.j["skins"][0]
        hj = [h.name(j) for j in sk["joints"]]
        hibm = h.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        head_h = hj.index("Head")
        head_c = self.jidx["Head"]
        img = tex(h.dir + "/" + h.j["images"][h.j["textures"][h.j["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"]]["source"]]["uri"])
        for mesh in h.j["meshes"]:
            for p in mesh["primitives"]:
                V = h.acc(p["attributes"]["POSITION"])
                UV = h.acc(p["attributes"]["TEXCOORD_0"])
                I = h.acc(p["indices"]).reshape(-1, 3)
                local = (np.c_[V, np.ones(len(V))] @ hibm[head_h].T)
                P = (local @ self.bindG[head_c].T)[:, :3]
                J = np.full((len(V), 4), head_c)
                W = np.zeros((len(V), 4)); W[:, 0] = 1
                self._append(P, I, UV, img, J, W, "hair", tint)

    def add_part(self, bone, verts, tris, color, tag="gear"):
        """Peca rigida (em coordenadas locais do osso, em metros do personagem)."""
        b = self.jidx[bone]
        P = (np.c_[verts, np.ones(len(verts))] @ self.bindG[b].T)[:, :3]
        nv = len(P)
        self.pos.append(P)
        self.tris.append(np.array(tris) + self.nv)
        cols = np.array(color, float)
        if cols.ndim == 1:
            cols = np.tile(cols, (len(tris), 1))
        self.cols.append(cols)
        self.wb.append(np.full((nv, 2), b))
        self.ww.append(np.tile([1.0, 0.0], (nv, 1)))
        self.tag += [tag] * len(tris)
        self.nv += nv

    # ---------- utilitarios ----------
    def arrays(self):
        return (np.vstack(self.pos), np.vstack(self.tris), np.vstack(self.cols),
                np.vstack(self.wb), np.vstack(self.ww), np.array(self.tag))

    def bone_world(self, name):
        return self.bindG[self.jidx[name]]


# ---------- geometria de acessorios (coordenadas locais) ----------

def box(x0, y0, z0, x1, y1, z1):
    v = np.array([[x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1],
                  [x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]], float)
    t = [[4, 7, 6], [4, 6, 5], [3, 2, 6], [3, 6, 7], [1, 0, 4], [1, 4, 5],
         [2, 1, 5], [2, 5, 6], [0, 3, 7], [0, 7, 4], [0, 1, 2], [0, 2, 3]]
    return v, t


def cyl(r0, r1, h, n=8, axis=1, caps=True):
    """cilindro afunilado ao longo do eixo local (0=x,1=y,2=z), de 0 a h."""
    v = []
    for k in range(n):
        a = 2 * np.pi * k / n
        v.append([r0 * np.cos(a), 0, r0 * np.sin(a)])
    for k in range(n):
        a = 2 * np.pi * k / n
        v.append([r1 * np.cos(a), h, r1 * np.sin(a)])
    v.append([0, 0, 0]); v.append([0, h, 0])
    t = []
    for k in range(n):
        j = (k + 1) % n
        t += [[j, k, n + k], [j, n + k, n + j]]
        if caps:
            t += [[2 * n + 1, n + j, n + k], [2 * n, k, j]]
    v = np.array(v, float)
    if axis == 0:
        v = v[:, [1, 0, 2]]; t = [[a, c, b] for a, b, c in t]
    elif axis == 2:
        v = v[:, [0, 2, 1]]; t = [[a, c, b] for a, b, c in t]
    return v, t


def xform(vt, M=None, t=(0, 0, 0), s=1.0):
    v, tr = vt
    v = np.asarray(v) * s
    if M is not None:
        v = v @ np.asarray(M).T
    return v + np.asarray(t), tr


def rot(axis, deg):
    a = np.radians(deg)
    c, s = np.cos(a), np.sin(a)
    if axis == 0:
        return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    if axis == 1:
        return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


# ---------- animacoes ----------

class AnimLib:
    def __init__(self):
        self.g = gltf.GLTF(ANIM)
        self.anims = self.g.animations()
        self.byname = {self.g.name(i): i for i in range(len(self.g.nodes))}

    def pose_locals(self, ch, clip, t):
        """TRS locais dos nos do personagem para o clipe no tempo t (redirecionado pelo nome)."""
        dur, chans = self.anims[clip]
        out = {}
        pel_char = ch.g.rest_trs(ch.joints[ch.jidx["pelvis"]])[0]
        pel_anim = self.g.rest_trs(self.byname["pelvis"])[0]
        ratio = np.linalg.norm(pel_char) / max(np.linalg.norm(pel_anim), 1e-6)
        for j, node in enumerate(ch.joints):
            nm = ch.jname[j]
            t0, q0, s0 = ch.g.rest_trs(node)
            an = self.byname.get(nm)
            if an is not None and an in chans:
                c = chans[an]
                if "rotation" in c:
                    q0 = gltf.sample_channel(*c["rotation"], t, "rotation")
                if nm == "pelvis" and "translation" in c:
                    t0 = np.asarray(gltf.sample_channel(*c["translation"], t, "translation")) * ratio
            out[node] = (np.asarray(t0), np.asarray(q0), np.asarray(s0))
        return out

    # ---------- clipes compostos ----------
    def duration(self, spec):
        if isinstance(spec, str):
            return self.anims[spec][0]
        return spec.duration(self)

    def locals_for(self, ch, spec, t):
        if isinstance(spec, str):
            return self.pose_locals(ch, spec, t)
        return spec.locals(self, ch, t)

    def skin_mats(self, ch, clip, t):
        G = ch.g.globals(self.locals_for(ch, clip, t))
        return np.array([G[node] @ ch.ibm[j] for j, node in enumerate(ch.joints)])


def mat_quat(R):
    tr = R[0, 0] + R[1, 1] + R[2, 2]
    if tr > 0:
        s = np.sqrt(tr + 1.0) * 2
        q = [(R[2, 1] - R[1, 2]) / s, (R[0, 2] - R[2, 0]) / s, (R[1, 0] - R[0, 1]) / s, 0.25 * s]
    elif R[0, 0] > R[1, 1] and R[0, 0] > R[2, 2]:
        s = np.sqrt(1.0 + R[0, 0] - R[1, 1] - R[2, 2]) * 2
        q = [0.25 * s, (R[0, 1] + R[1, 0]) / s, (R[0, 2] + R[2, 0]) / s, (R[2, 1] - R[1, 2]) / s]
    elif R[1, 1] > R[2, 2]:
        s = np.sqrt(1.0 + R[1, 1] - R[0, 0] - R[2, 2]) * 2
        q = [(R[0, 1] + R[1, 0]) / s, 0.25 * s, (R[1, 2] + R[2, 1]) / s, (R[0, 2] - R[2, 0]) / s]
    else:
        s = np.sqrt(1.0 + R[2, 2] - R[0, 0] - R[1, 1]) * 2
        q = [(R[0, 2] + R[2, 0]) / s, (R[1, 2] + R[2, 1]) / s, 0.25 * s, (R[1, 0] - R[0, 1]) / s]
    q = np.array(q)
    return q / np.linalg.norm(q)


def euler_world(d):
    """(graus em X, Y, Z) em eixos do mundo -> matriz; ordem: Z, depois X, depois Y."""
    ax, ay, az = [np.radians(v) for v in d]
    cx, sx, cy, sy, cz, sz = np.cos(ax), np.sin(ax), np.cos(ay), np.sin(ay), np.cos(az), np.sin(az)
    Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return Ry @ Rx @ Rz


def apply_world_deltas(ch, loc, deltas):
    """Gira ossos em eixos do mundo (os filhos acompanham). deltas: nome -> (x, y, z) graus."""
    for j, node in enumerate(ch.joints):
        nm = ch.jname[j]
        if nm not in deltas or not any(abs(v) > 1e-4 for v in deltas[nm]):
            continue
        G = ch.g.globals(loc)[node][:3, :3]
        Rg = G / np.linalg.norm(G, axis=0)
        t0, q0, s0 = loc[node]
        Rl = gltf.quat_mat(q0)
        Rl2 = Rl @ Rg.T @ euler_world(deltas[nm]) @ Rg
        loc[node] = (t0, mat_quat(Rl2), s0)
    return loc


class Seg:
    """Trecho de um clipe (t0..t1) tocado na velocidade dada; flat_root tira a subida do quadril."""

    def __init__(self, clip, t0, t1, speed=1.0, flat_root=False):
        self.clip, self.t0, self.t1, self.speed, self.flat_root = clip, t0, t1, speed, flat_root

    def __repr__(self):
        return "Seg(%s,%g,%g,%g,%d)" % (self.clip, self.t0, self.t1, self.speed, self.flat_root)

    def duration(self, lib):
        return (self.t1 - self.t0) / self.speed

    def locals(self, lib, ch, t):
        loc = lib.pose_locals(ch, self.clip, self.t0 + t * self.speed)
        if self.flat_root:
            node = ch.joints[ch.jidx["pelvis"]]
            rest = ch.g.rest_trs(node)[0]
            tt, q, sc = loc[node]
            tt = np.array(tt, float)
            tt[1] = min(tt[1], rest[1])
            loc[node] = (tt, q, sc)
        return loc


def _smooth(x):
    return x * x * (3 - 2 * x)


_EASE = {
    "io": lambda u: u * u * (3 - 2 * u),
    "lin": lambda u: u,
    "in": lambda u: u * u,
    "out": lambda u: 1 - (1 - u) * (1 - u),
}


def _arm_nodes(ch, side):
    """Nos de um braco (clavicula para baixo)."""
    cache = ch.__dict__.setdefault("_arms", {})
    if side not in cache:
        top = ch.joints[ch.jidx["clavicle_" + side]]
        out = set()
        for node in ch.joints:
            n = node
            while n is not None:
                if n == top:
                    out.add(node)
                    break
                n = ch.g.parent.get(n)
        cache[side] = out
    return cache[side]


def _right_arm(ch):
    return _arm_nodes(ch, "r")


def pose_base(lib, ch, base):
    """base = (clipe, t) ou ("mix", (clipeA, tA), (clipeB, tB), peso de B)."""
    if base[0] == "mix":
        return Keys._blend(lib.pose_locals(ch, *base[1]), lib.pose_locals(ch, *base[2]), base[3])
    return lib.pose_locals(ch, *base)


class Keys:
    """Clipe feito de poses-chave.
    Chave = (tempo, base, {osso: (x,y,z) graus no mundo}[, suavizacao do trecho ate ela]).
    base = (clipe, t) ou dict(body=(clipe, t), arm=(clipe, t)) para o braco direito vir de outro clipe.
    Entre duas chaves do mesmo clipe o tempo do clipe e interpolado (movimento original);
    entre clipes diferentes as poses sao misturadas."""

    def __init__(self, name, keys):
        self.name, self.keys = name, keys

    def __repr__(self):
        return "Keys(%s)" % self.name

    def duration(self, lib):
        return self.keys[-1][0]

    @staticmethod
    def _parts(base):
        if isinstance(base, dict):
            return base["body"], base.get("arm", base["body"])
        return base, base

    @staticmethod
    def _sample(lib, ch, a, b, u):
        if a[0] == "mix" and b[0] == "mix" and a[1][0] == b[1][0] and a[2][0] == b[2][0]:
            ca = (a[1][0], a[1][1] + (b[1][1] - a[1][1]) * u)
            cb = (a[2][0], a[2][1] + (b[2][1] - a[2][1]) * u)
            return Keys._blend(lib.pose_locals(ch, *ca), lib.pose_locals(ch, *cb), a[3] + (b[3] - a[3]) * u)
        if a[0] == b[0] and a[0] != "mix":
            return lib.pose_locals(ch, a[0], a[1] + (b[1] - a[1]) * u)
        return Keys._blend(pose_base(lib, ch, a), pose_base(lib, ch, b), u)

    @staticmethod
    def _blend(la, lb, u):
        loc = {}
        for n in la:
            ta, qa, sa = la[n]
            tb, qb, sb = lb[n]
            loc[n] = (np.asarray(ta, float) + (np.asarray(tb, float) - np.asarray(ta, float)) * u,
                      gltf.slerp(np.asarray(qa, float), np.asarray(qb, float), u), sa)
        return loc

    @staticmethod
    def _old_sample(lib, ch, a, b, u):
        la = lib.pose_locals(ch, *a)
        lb = lib.pose_locals(ch, *b)
        loc = {}
        for n in la:
            ta, qa, sa = la[n]
            tb, qb, sb = lb[n]
            loc[n] = (np.asarray(ta, float) + (np.asarray(tb, float) - np.asarray(ta, float)) * u,
                      gltf.slerp(np.asarray(qa, float), np.asarray(qb, float), u), sa)
        return loc

    def locals(self, lib, ch, t):
        ks = self.keys
        i = 0
        while i < len(ks) - 2 and t > ks[i + 1][0]:
            i += 1
        a, b = ks[i], ks[i + 1]
        ease = _EASE[b[3] if len(b) > 3 else "io"]
        u = ease(min(1.0, max(0.0, (t - a[0]) / max(b[0] - a[0], 1e-6))))
        ba, aa = self._parts(a[1])
        bb, ab = self._parts(b[1])
        loc = self._sample(lib, ch, ba, bb, u)
        if aa != ba or ab != bb:
            arm = self._sample(lib, ch, aa, ab, u)
            for n in _right_arm(ch):
                loc[n] = arm[n]
        names = set(a[2]) | set(b[2])
        d = {nm: tuple(np.array(a[2].get(nm, (0, 0, 0)), float) * (1 - u) + np.array(b[2].get(nm, (0, 0, 0)), float) * u)
             for nm in names}
        return apply_world_deltas(ch, loc, d)


def posed(pos, wb, ww, S):
    P = np.c_[pos, np.ones(len(pos))]
    a = np.einsum("nij,nj->ni", S[wb[:, 0]], P)[:, :3]
    b = np.einsum("nij,nj->ni", S[wb[:, 1]], P)[:, :3]
    return a * ww[:, :1] + b * ww[:, 1:2]


# ---------- golpes por cinematica inversa (IK) do braco direito ----------

def rot_between(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    v = np.cross(a, b); c = float(np.dot(a, b)); s = np.linalg.norm(v)
    if s < 1e-8:
        if c > 0:
            return np.eye(3)
        p = np.cross(a, [1, 0, 0] if abs(a[0]) < 0.9 else [0, 1, 0]); p /= np.linalg.norm(p)
        return 2 * np.outer(p, p) - np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K * ((1 - c) / (s * s))


def apply_world_rot(ch, loc, name, R):
    node = ch.joints[ch.jidx[name]]
    G = ch.g.globals(loc)[node][:3, :3]
    Rg = G / np.linalg.norm(G, axis=0)
    t0, q0, s0 = loc[node]
    loc[node] = (t0, mat_quat(gltf.quat_mat(q0) @ Rg.T @ R @ Rg), s0)


def _jpos(ch, loc, name):
    return ch.g.globals(loc)[ch.joints[ch.jidx[name]]][:3, 3]


def blade_dir(ch, loc):
    j = ch.jidx["hand_r"]
    M = ch.g.globals(loc)[ch.joints[j]] @ ch.ibm[j]
    d = M[:3, :3] @ np.array([0.0, 0.0, 1.0])
    return d / np.linalg.norm(d)


def dir_from(yaw, pitch):
    y, p = np.radians(yaw), np.radians(pitch)
    return np.array([-np.sin(y) * np.cos(p), np.sin(p), np.cos(y) * np.cos(p)])


def hand_from(ang, r, h):
    a = np.radians(ang)
    return np.array([-r * np.sin(a), h, r * np.cos(a)])


def _quat_of(R):
    q = mat_quat(R)          # x, y, z, w
    return q


def _rot_of(q):
    return gltf.quat_mat(q / np.linalg.norm(q))


def ik_arm(ch, loc, target, pole, blade=None, side="r", reach=0.93, clear=False, push=True):
    up, lo, ha = "upperarm_" + side, "lowerarm_" + side, "hand_" + side
    S, E, W = _jpos(ch, loc, up), _jpos(ch, loc, lo), _jpos(ch, loc, ha)
    L1, L2 = np.linalg.norm(E - S), np.linalg.norm(W - E)
    # ombro acompanha o braco: sobe quando a mao sobe e vai a frente quando a mao vai a frente
    C = _jpos(ch, loc, "clavicle_" + side)
    c = S - C
    if np.linalg.norm(c) > 1e-4:
        e = np.clip((target[1] - S[1]) / (L1 + L2), -1.0, 1.0)
        hz = np.array([target[0] - S[0], 0.0, target[2] - S[2]])
        hn = np.linalg.norm(hz)
        hz = hz / hn if hn > 1e-6 else hz
        cn = c / np.linalg.norm(c)
        lat = np.array([cn[0], 0.0, cn[2]])
        lat = lat / (np.linalg.norm(lat) + 1e-9)
        inw = np.dot(hz, lat)
        if inw < 0.0 and side == "r":      # mao cruzando o corpo: o ombro vai a frente, nao para o pescoco
            hz = hz - lat * inw * 1.3
        c2 = cn + np.array([0.0, 1.0, 0.0]) * 0.45 * max(0.0, e) + hz * 0.22
        apply_world_rot(ch, loc, "clavicle_" + side, rot_between(cn, c2))
        S, E, W = _jpos(ch, loc, up), _jpos(ch, loc, lo), _jpos(ch, loc, ha)
    if clear:
        target, pole = arm_clear(ch, loc, S, L1, L2, target, pole, reach, push)
    d = target - S
    dist = np.clip(np.linalg.norm(d), abs(L1 - L2) + 1e-3, (L1 + L2) * reach)   # nunca estica o braco todo
    u = d / np.linalg.norm(d)
    T = S + u * dist
    a = (L1 * L1 - L2 * L2 + dist * dist) / (2 * dist)
    h = np.sqrt(max(L1 * L1 - a * a, 0.0))
    pv = np.asarray(pole, float) - u * np.dot(pole, u)
    pv = pv / (np.linalg.norm(pv) + 1e-9)
    E2 = S + u * a + pv * h
    apply_world_rot(ch, loc, up, rot_between(E - S, E2 - S))
    E3, W3 = _jpos(ch, loc, lo), _jpos(ch, loc, ha)
    apply_world_rot(ch, loc, lo, rot_between(W3 - E3, T - E3))
    if blade is None:
        return loc
    # giro que falta para a lamina: a parte em torno do antebraco vai para o antebraco (pronacao),
    # o resto dobra o pulso -- o pulso nao fica torcido sobre um antebraco parado
    R = rot_between(blade_dir(ch, loc), blade)
    f = T - _jpos(ch, loc, lo)
    f = f / np.linalg.norm(f)
    q = _quat_of(R)
    v = np.dot(q[:3], f) * f
    tw = np.array([v[0], v[1], v[2], q[3]])
    if np.linalg.norm(tw) < 1e-6:
        tw = np.array([0, 0, 0, 1.0])
    tw = tw / np.linalg.norm(tw)
    Rt = _rot_of(tw)
    Rs = R @ Rt.T
    apply_world_rot(ch, loc, lo, Rt)
    apply_world_rot(ch, loc, ha, Rs)
    return loc


class SideStep:
    """Passo lateral (alvo fixado): base parada em guarda, pes com IK que deslizam de lado
    plantados no chao e voltam pelo ar. Feito para a camada das pernas (o tronco vem de outro clipe).
    dirx = +1 anda para a esquerda do personagem, -1 para a direita; v = velocidade natural (m/s)."""

    def __init__(self, name, dirx, v=2.0, T=0.5, duty=0.5, lift=0.1):
        self.name, self.dirx, self.v, self.T, self.duty, self.lift = name, dirx, v, T, duty, lift

    def __repr__(self):
        return "SideStep(%s,%g,%g,%g)" % (self.name, self.dirx, self.v, self.T)

    def duration(self, lib):
        return self.T

    def locals(self, lib, ch, t):
        loc = lib.pose_locals(ch, "Idle_Loop", 0.0)
        feet = {s: (_jpos(ch, loc, "foot_" + s), _grot(ch, loc, "foot_" + s)) for s in ("l", "r")}
        ph = (t / self.T) % 1.0
        # quadril: desce um pouco a cada apoio e balanca para o lado do pe que apoia
        bob = -0.03 - 0.012 * np.cos(4 * np.pi * ph)
        sway = 0.018 * np.sin(2 * np.pi * ph) * self.dirx
        pn = ch.joints[ch.jidx["pelvis"]]
        par = ch.g.parent.get(pn)
        Rp = ch.g.globals(loc)[par][:3, :3] if par is not None else np.eye(3)
        t0, q0, s0 = loc[pn]
        loc[pn] = (np.asarray(t0, float) + np.linalg.solve(Rp, np.array([sway, bob, 0.0])), q0, s0)
        st = self.v * self.T * self.duty           # quanto o pe anda (em relacao ao corpo) no apoio
        # o pe do lado para onde se anda vai na frente
        lead = "l" if self.dirx > 0 else "r"
        for s in ("l", "r"):
            u = (ph + (0.0 if s == lead else 0.5)) % 1.0
            if u < self.duty:
                x = st / 2 - st * (u / self.duty)
                y = 0.0
            else:
                w = (u - self.duty) / (1.0 - self.duty)
                x = -st / 2 + st * (w * w * (3 - 2 * w))
                y = self.lift * np.sin(np.pi * w)
            fp, fr = feet[s]
            tgt = fp + np.array([x * self.dirx, y, 0.0])
            loc = ik_leg(ch, loc, tgt, np.array([0.25 if s == "l" else -0.25, 0.0, 1.0]), s)
            apply_world_rot(ch, loc, "foot_" + s, fr @ _grot(ch, loc, "foot_" + s).T)
        return loc


class StrideWalk:
    """Caminhada do clipe com passada maior (pes com IK, longe do quadril na direcao do passo).
    k = escala da passada; rev = de tras para frente (andar de costas)."""

    def __init__(self, name, clip="Walk_Loop", k=1.4, rev=False):
        self.name, self.clip, self.k, self.rev = name, clip, k, rev

    def __repr__(self):
        return "StrideWalk(%s,%s,%g,%d)" % (self.name, self.clip, self.k, self.rev)

    def duration(self, lib):
        return lib.duration(self.clip)

    def locals(self, lib, ch, t):
        d = lib.duration(self.clip)
        tt = (d - t) % d if self.rev else t
        loc = lib.pose_locals(ch, self.clip, tt)
        P = _jpos(ch, loc, "pelvis")
        for s in ("l", "r"):
            f = _jpos(ch, loc, "foot_" + s)
            fr = _grot(ch, loc, "foot_" + s)
            tgt = f.copy()
            tgt[2] = P[2] + (f[2] - P[2]) * self.k
            loc = ik_leg(ch, loc, tgt, np.array([0.25 if s == "l" else -0.25, 0.0, 1.0]), s)
            apply_world_rot(ch, loc, "foot_" + s, fr @ _grot(ch, loc, "foot_" + s).T)
        return loc


class Swing:
    """Golpe de espada por poses-chave com IK no braco direito.
    Chave = dict(t, base=(clipe, t), spine={osso: (x,y,z)}, hand=(angulo, raio, altura) ou None,
                 blade=(yaw, pitch), pole=(x,y,z), ease).
    hand None = braco da propria animacao base (as pontas do golpe, na guarda)."""

    def __init__(self, name, keys):
        self.name, self.keys = name, keys
        self._meas = {}

    def __repr__(self):
        return "Swing(%s)" % self.name

    def duration(self, lib):
        return self.keys[-1]["t"]

    def _base(self, lib, ch, k):
        loc = pose_base(lib, ch, k["base"])
        return apply_world_deltas(ch, loc, k.get("spine", {}))

    def _lparams(self, lib, ch, i):
        k = self.keys[i]
        if k.get("lhand") is not None:
            return np.array(k["lhand"], float), np.array(k.get("lpole", (0.5, -1.0, -0.3)), float)
        key = ("l", id(ch), i)
        if key not in self._meas:
            loc = self._base(lib, ch, k)
            W = _jpos(ch, loc, "hand_l")
            self._meas[key] = np.array([np.degrees(np.arctan2(-W[0], W[2])), np.hypot(W[0], W[2]), W[1]])
        return self._meas[key], np.array(k.get("lpole", (0.5, -1.0, -0.3)), float)

    def _ikparams(self, lib, ch, i):
        k = self.keys[i]
        if k.get("hand") is not None:
            return np.array(list(k["hand"]) + list(k["blade"]), float), np.array(k.get("pole", (-0.4, -1.0, -0.2)), float)
        key = (id(ch), i)
        if key not in self._meas:
            loc = self._base(lib, ch, k)
            W = _jpos(ch, loc, "hand_r"); bd = blade_dir(ch, loc)
            ang = np.degrees(np.arctan2(-W[0], W[2])); r = np.hypot(W[0], W[2])
            yaw = np.degrees(np.arctan2(-bd[0], bd[2])); pit = np.degrees(np.arcsin(np.clip(bd[1], -1, 1)))
            self._meas[key] = np.array([ang, r, W[1], yaw, pit])
        return self._meas[key], np.array(k.get("pole", (-0.4, -1.0, -0.2)), float)

    def locals(self, lib, ch, t):
        ks = self.keys
        i = 0
        while i < len(ks) - 2 and t > ks[i + 1]["t"]:
            i += 1
        a, b = ks[i], ks[i + 1]
        u = _EASE[b.get("ease", "io")](min(1.0, max(0.0, (t - a["t"]) / max(b["t"] - a["t"], 1e-6))))
        loc = Keys._sample(lib, ch, a["base"], b["base"], u)
        names = set(a.get("spine", {})) | set(b.get("spine", {}))
        d = {nm: tuple(np.array(a.get("spine", {}).get(nm, (0, 0, 0)), float) * (1 - u) +
                       np.array(b.get("spine", {}).get(nm, (0, 0, 0)), float) * u) for nm in names}
        loc = apply_world_deltas(ch, loc, d)
        wl = (1 - u) * (a.get("lhand") is not None) + u * (b.get("lhand") is not None)
        if wl > 1e-4:
            pa, pola = self._lparams(lib, ch, i)
            pb, polb = self._lparams(lib, ch, i + 1)
            p = pa + (pb - pa) * u
            ik = ik_arm(ch, dict(loc), hand_from(*p), pola + (polb - pola) * u, None, "l", 0.9)
            for n in _arm_nodes(ch, "l"):
                ta, qa, sa = loc[n]
                tb, qb, sb = ik[n]
                loc[n] = (ta, gltf.slerp(np.asarray(qa, float), np.asarray(qb, float), wl), sa)
        w = (1 - u) * (a.get("hand") is not None) + u * (b.get("hand") is not None)
        if w <= 1e-4:
            return loc
        pa, pola = self._ikparams(lib, ch, i)
        pb, polb = self._ikparams(lib, ch, i + 1)
        p = pa + (pb - pa) * u
        pole = pola + (polb - pola) * u
        ik = dict(loc)
        reach = a.get("reach", 0.93) + (b.get("reach", 0.93) - a.get("reach", 0.93)) * u
        ik = ik_arm(ch, ik, hand_from(*p[:3]), pole, dir_from(p[3], p[4]), "r", reach)
        if w >= 0.9999:
            return ik
        for n in _right_arm(ch):
            ta, qa, sa = loc[n]
            tb, qb, sb = ik[n]
            loc[n] = (ta, gltf.slerp(np.asarray(qa, float), np.asarray(qb, float), w), sa)
        return loc


# ---------- golpe com curvas suaves, acao sobreposta e passo (IK nas pernas) ----------

def ik_leg(ch, loc, target, pole, side):
    th, ca, fo = "thigh_" + side, "calf_" + side, "foot_" + side
    S, E, W = _jpos(ch, loc, th), _jpos(ch, loc, ca), _jpos(ch, loc, fo)
    L1, L2 = np.linalg.norm(E - S), np.linalg.norm(W - E)
    d = target - S
    dist = np.clip(np.linalg.norm(d), abs(L1 - L2) + 1e-3, (L1 + L2) * 0.995)
    u = d / np.linalg.norm(d)
    T = S + u * dist
    a = (L1 * L1 - L2 * L2 + dist * dist) / (2 * dist)
    h = np.sqrt(max(L1 * L1 - a * a, 0.0))
    pv = np.asarray(pole, float) - u * np.dot(pole, u)
    pv = pv / (np.linalg.norm(pv) + 1e-9)
    E2 = S + u * a + pv * h
    apply_world_rot(ch, loc, th, rot_between(E - S, E2 - S))
    E3, W3 = _jpos(ch, loc, ca), _jpos(ch, loc, fo)
    apply_world_rot(ch, loc, ca, rot_between(W3 - E3, T - E3))
    return loc


def _grot(ch, loc, name):
    G = ch.g.globals(loc)[ch.joints[ch.jidx[name]]][:3, :3]
    return G / np.linalg.norm(G, axis=0)


def _elbow(S, L1, L2, T, pole):
    d = T - S
    dist = np.linalg.norm(d)
    u = d / max(dist, 1e-9)
    a = (L1 * L1 - L2 * L2 + dist * dist) / (2 * dist)
    h = np.sqrt(max(L1 * L1 - a * a, 0.0))
    pv = np.asarray(pole, float) - u * np.dot(pole, u)
    pv = pv / (np.linalg.norm(pv) + 1e-9)
    return S + u * a + pv * h


def _axis_rot(axis, ang):
    axis = axis / (np.linalg.norm(axis) + 1e-12)
    K = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return np.eye(3) + np.sin(ang) * K + (1 - np.cos(ang)) * K @ K


_BODYCACHE = {}


def _torso_cloud(ch, loc):
    """Pontos e normais do tronco/cabeca na pose atual (para o braco nao atravessar o corpo)."""
    key = id(ch)
    if key not in _BODYCACHE:
        pos = np.vstack(ch.pos) if not isinstance(ch.pos, np.ndarray) else ch.pos
        tris = np.vstack(ch.tris) if not isinstance(ch.tris, np.ndarray) else ch.tris
        wb = np.vstack(ch.wb) if not isinstance(ch.wb, np.ndarray) else ch.wb
        ww = np.vstack(ch.ww) if not isinstance(ch.ww, np.ndarray) else ch.ww
        n = np.cross(pos[tris[:, 1]] - pos[tris[:, 0]], pos[tris[:, 2]] - pos[tris[:, 0]])
        vn = np.zeros_like(pos)
        for k in range(3):
            np.add.at(vn, tris[:, k], n)
        vn /= np.linalg.norm(vn, axis=1, keepdims=True) + 1e-12
        dom = wb[np.arange(len(wb)), np.argmax(ww, 1)]
        keep = np.array([ch.jname[b].startswith(("spine", "pelvis", "neck", "Head", "clavicle")) for b in dom])
        keep &= pos[:, 1] > 0.85
        # arma embainhada, bainha e escudo nas costas nao contam como corpo
        tt = np.array(ch.tag)
        if len(tt) == len(tris):
            off = np.zeros(len(pos), bool)
            sel = np.array([str(g).startswith(("she_", "scab_", "shb_")) for g in tt])
            off[np.unique(tris[sel])] = True
            keep &= ~off
        idx = np.where(keep)[0][::2]
        # grossura do braco deste corpo (o masculino e bem mais grosso)
        rest = {}
        bind = lambda n: ch.bindG[ch.jidx[n]][:3, 3]
        for seg, a_, b_ in (("up", "upperarm_r", "lowerarm_r"), ("fo", "lowerarm_r", "hand_r")):
            A, B = bind(a_), bind(b_)
            m = dom == ch.jidx[a_]
            Q = pos[m]
            tt = np.clip((Q - A) @ (B - A) / np.dot(B - A, B - A), 0, 1)
            dd = np.linalg.norm(Q - (A + np.outer(tt, B - A)), axis=1)
            rest[seg] = float(np.percentile(dd[(tt > 0.2) & (tt < 0.8)], 75)) if m.any() else 0.045
        _BODYCACHE[key] = (pos[idx], vn[idx], wb[idx], ww[idx], dom[idx], rest)
    P0, N0, wb, ww, dom, _ = _BODYCACHE[key]
    G = ch.g.globals(loc)
    S = np.array([G[node] @ ch.ibm[j] for j, node in enumerate(ch.joints)])
    P = posed(P0, wb, ww, S)
    N = np.einsum("nij,nj->ni", S[dom][:, :3, :3], N0)
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12
    return P, N


def _arm_pts(S, E, T, ru=0.05, rf=0.042):
    ts = np.linspace(0.0, 1.0, 7)
    up = S[None] + (E - S)[None] * ts[2:, None]           # junto do ombro o contato e natural
    fo = E[None] + (T - E)[None] * ts[:, None]
    rad = np.r_[np.full(len(up), ru), np.linspace(max(ru, rf), rf, len(fo))]
    return np.vstack([up, fo]), rad


def _clear(P, N, pts, rad):
    """Penetracao total (soma do que entra no corpo), o pior ponto e a normal do corpo nele."""
    d2 = ((pts[:, None, :] - P[None]) ** 2).sum(-1)
    k = np.argsort(d2, axis=1)[:, :4]
    sd = np.einsum("nkj,nkj->nk", pts[:, None, :] - P[k], N[k]).mean(1)
    near = np.sqrt(d2[np.arange(len(pts)), k[:, 0]])
    c = np.where(near < 0.14, sd, 0.14) - rad
    i = int(np.argmin(c))
    return np.maximum(-c, 0.0).sum(), c[i], i, N[k[i, 0]]


def arm_clear(ch, loc, S, L1, L2, T, pole, reach, push=True):
    """Escolhe o giro do cotovelo e afasta a mao do corpo para o braco nao entrar no tronco/cabeca."""
    P, N = _torso_cloud(ch, loc)
    th = _BODYCACHE[id(ch)][5]
    ru, rf = th["up"] + 0.006, th["fo"] + 0.006
    pole = np.asarray(pole, float)
    T = np.array(T, float)
    for it in range(6):
        d = T - S
        dist = np.clip(np.linalg.norm(d), abs(L1 - L2) + 1e-3, (L1 + L2) * reach)
        Tc = S + d / (np.linalg.norm(d) + 1e-9) * dist
        axis = Tc - S
        best = None
        for ang in (0, 20, -20, 40, -40, 60, -60, 85, -85, 115, -115, 150, -150):
            pl = pole if ang == 0 else _axis_rot(axis, np.radians(ang)) @ pole
            pts, rad = _arm_pts(S, _elbow(S, L1, L2, Tc, pl), Tc, ru, rf)
            pen, c, i, n = _clear(P, N, pts, rad)
            score = pen + 0.0003 * abs(ang)          # prefere o giro pedido
            if best is None or score < best[0]:
                best = (score, pen, c, pl, i, n)
            if pen == 0.0:
                break
        _, pen, c, pl, i, n = best
        pole = pl
        if pen == 0.0 or not push:
            break
        nh = np.array([n[0], 0.0, n[2]])
        nh = nh / (np.linalg.norm(nh) + 1e-9)
        T = T + nh * min(-c + 0.008, 0.035)         # afasta a mao do corpo (aos poucos)
    return T, pole


def shield_roll(ch, loc, face, w=1.0):
    """Gira o antebraco esquerdo em torno do proprio eixo para a face do escudo (preso nele, normal = 'up'
    do osso na pose de bind) apontar para 'face'; w = quanto do giro aplicar."""
    face = np.asarray(face, float)
    face = face / (np.linalg.norm(face) + 1e-9)
    j = ch.jidx["lowerarm_l"]
    G = ch.g.globals(loc)[ch.joints[j]][:3, :3]
    n = G @ np.linalg.inv(ch.bindG[j][:3, :3]) @ np.array([0.0, 1.0, 0.0])
    a = _jpos(ch, loc, "hand_l") - _jpos(ch, loc, "lowerarm_l")
    a = a / np.linalg.norm(a)
    pn = n - a * np.dot(n, a)
    pw = face - a * np.dot(face, a)
    if np.linalg.norm(pn) < 1e-6 or np.linalg.norm(pw) < 1e-6:
        return loc
    pn, pw = pn / np.linalg.norm(pn), pw / np.linalg.norm(pw)
    ang = np.arctan2(np.dot(np.cross(pn, pw), a), np.dot(pn, pw)) * w
    apply_world_rot(ch, loc, "lowerarm_l", _axis_rot(a, ang))
    return loc


SHEATH = None      # funcao(ch) -> (posicao da mao no punho embainhado, direcao da lamina), na pose de bind


class Strike:
    """Golpe de espada feito de poses-chave, mas com:
    - curvas suaves (PCHIP) em todos os canais, sem paradas entre as chaves;
    - acao sobreposta: o tronco puxa na frente, o braco vem depois e a lamina chega por ultimo (chicote);
    - cabeca estavel (gira ao contrario do tronco para continuar olhando o alvo);
    - quadril que avanca e abaixa no impacto e pes com IK (passo a frente, pe de tras plantado).
    Chave: dict(t, twist, lean, hip=(x,y,z), lstep=(x,y,z), rstep, hand=(ang,r,h), blade=(yaw,pitch),
                pole, lhand, lpole, reach). O que faltar vem de 'rest'."""

    CH = ("twist", "lean", "hip", "lstep", "rstep", "hand", "blade", "pole", "lhand", "lpole", "reach", "lface", "lfw",
          "hpel", "lhsp")

    def __init__(self, name, base, rest, keys, lead=0.03, lag=0.022, llag=0.06):
        from scipy.interpolate import PchipInterpolator
        self.name, self.base, self.rest = name, base, rest
        rest = dict(dict(lface=(0.0, 0.0, 1.0), lfw=0.0, hpel=0.0, lhsp=0.0), **rest)
        self.keys = [dict(rest, **k) for k in keys]
        self.lead, self.lag, self.llag = lead, lag, llag
        ts = np.array([k["t"] for k in self.keys], float)
        self.sp = {}
        for c in self.CH:
            v = np.array([np.atleast_1d(np.asarray(k[c], float)) for k in self.keys])
            self.sp[c] = PchipInterpolator(ts, v, axis=0)
        self.dur = ts[-1]

    def __repr__(self):
        return "Strike(%s)" % self.name

    def duration(self, lib):
        return self.dur

    def _v(self, c, t):
        return self.sp[c](np.clip(t, 0.0, self.dur))

    def locals(self, lib, ch, t):
        base = self.base
        if base[0] == "mix":
            loc = pose_base(lib, ch, ("mix", (base[1][0], base[1][1] + t), base[2], base[3]))
        else:
            loc = lib.pose_locals(ch, base[0], base[1])
        # pes plantados (da pose base, antes de girar o quadril)
        feet = {s: (_jpos(ch, loc, "foot_" + s), _grot(ch, loc, "foot_" + s)) for s in ("l", "r")}
        js3 = ch.jidx["spine_03"]
        Sref = ch.g.globals(loc)[ch.joints[js3]] @ ch.ibm[js3]       # tronco da pose base (sem giro)
        tb, ta, tw, tl = t + self.lead, t, t - self.lag, t - self.llag
        twist = float(self._v("twist", tb)[0]); lean = float(self._v("lean", tb)[0])
        d = {"pelvis": (0, twist * 0.28, 0), "spine_01": (lean * 0.45, twist * 0.30, 0),
             "spine_02": (lean * 0.33, twist * 0.27, 0), "spine_03": (lean * 0.22, twist * 0.15, 0),
             "neck_01": (-lean * 0.35, -twist * 0.35, 0), "Head": (-lean * 0.3, -twist * 0.3, 0)}
        loc = apply_world_deltas(ch, loc, d)
        # quadril: avanca/abaixa (espaco do mundo -> espaco do pai)
        hip = self._v("hip", tb)
        pn = ch.joints[ch.jidx["pelvis"]]
        par = ch.g.parent.get(pn)
        Rp = ch.g.globals(loc)[par][:3, :3] if par is not None else np.eye(3)
        t0, q0, s0 = loc[pn]
        loc[pn] = (np.asarray(t0, float) + np.linalg.solve(Rp, hip), q0, s0)
        # pernas: IK ate os pes (com o passo), joelho para a frente; o pe mantem a rotacao plantada
        for s, st in (("l", "lstep"), ("r", "rstep")):
            fp, fr = feet[s]
            tgt = fp + self._v(st, tb)
            loc = ik_leg(ch, loc, tgt, np.array([0.25 if s == "l" else -0.25, 0.0, 1.0]), s)
            apply_world_rot(ch, loc, "foot_" + s, fr @ _grot(ch, loc, "foot_" + s).T)
        # braco esquerdo (atrasado)
        lh = self._v("lhand", tl); lp = self._v("lpole", tl)
        ltg, lface = hand_from(*lh), self._v("lface", tl)
        sw = float(np.clip(self._v("lhsp", tl)[0], 0.0, 1.0))
        if sw > 1e-3:
            # alvo da mao esquerda preso ao tronco: o alvo vale para o tronco sem giro e acompanha o giro
            # e a inclinacao (ex.: o escudo nas costas)
            Ss = ch.g.globals(loc)[ch.joints[js3]] @ ch.ibm[js3] @ np.linalg.inv(Sref)
            ltg = ltg * (1 - sw) + (Ss @ np.append(ltg, 1.0))[:3] * sw
            lface = np.asarray(lface, float) * (1 - sw) + (Ss[:3, :3] @ np.asarray(lface, float)) * sw
            lp = np.asarray(lp, float) * (1 - sw) + (Ss[:3, :3] @ np.asarray(lp, float)) * sw
        loc = ik_arm(ch, loc, ltg, lp, None, "l", 0.9)   # braco esquerdo: animacao antiga
        lfw = float(self._v("lfw", tl)[0])
        if lfw > 1e-3:
            shield_roll(ch, loc, lface, lfw)
        # braco da espada; a lamina vem um pouco depois da mao (chicote)
        h = self._v("hand", ta); pole = self._v("pole", ta); reach = float(self._v("reach", ta)[0])
        bl = self._v("blade", tw)
        tgt, bdir = hand_from(*h), dir_from(bl[0], bl[1])
        hw = float(np.clip(self._v("hpel", ta)[0], 0.0, 1.0))
        if hw > 1e-3 and SHEATH is not None:
            # mao no punho da espada embainhada: o alvo acompanha o quadril (onde a bainha esta presa)
            P0, dz = SHEATH(ch)
            j = ch.jidx["pelvis"]
            Sp = ch.g.globals(loc)[ch.joints[j]] @ ch.ibm[j]
            gp = (Sp @ np.append(P0, 1.0))[:3]
            gd = Sp[:3, :3] @ dz
            tgt = tgt * (1 - hw) + gp * hw
            bdir = bdir * (1 - hw) + gd / np.linalg.norm(gd) * hw
            bdir = bdir / np.linalg.norm(bdir)
        # no punho a mao fica presa a ele (so o cotovelo gira para desviar do corpo)
        loc = ik_arm(ch, loc, tgt, pole, bdir, "r", reach, clear=True, push=hw < 0.5)
        return loc


class ShieldBlock(Strike):
    """Defesa com escudo: pose de golpe parada (loop) e o antebraco esquerdo girado para o escudo
    (preso no antebraco, de frente para o 'up' do osso na pose de bind) ficar virado para a frente."""

    def __init__(self, name, base, rest, key, dur=2.5, face=(0.25, 0.1, 1.0)):
        Strike.__init__(self, name, base, rest, [dict(key, t=0.0), dict(key, t=dur)])
        self.face = np.asarray(face, float) / np.linalg.norm(face)

    def __repr__(self):
        return "ShieldBlock(%s)" % self.name

    def locals(self, lib, ch, t):
        loc = Strike.locals(self, lib, ch, t)
        j = ch.jidx["lowerarm_l"]
        G = ch.g.globals(loc)[ch.joints[j]][:3, :3]
        n = G @ np.linalg.inv(ch.bindG[j][:3, :3]) @ np.array([0.0, 1.0, 0.0])
        a = _jpos(ch, loc, "hand_l") - _jpos(ch, loc, "lowerarm_l")
        a = a / np.linalg.norm(a)
        pn = n - a * np.dot(n, a)
        pw = self.face - a * np.dot(self.face, a)
        if np.linalg.norm(pn) > 1e-6 and np.linalg.norm(pw) > 1e-6:
            apply_world_rot(ch, loc, "lowerarm_l", rot_between(pn / np.linalg.norm(pn), pw / np.linalg.norm(pw)))
        return loc
