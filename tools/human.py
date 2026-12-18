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

    def skin_mats(self, ch, clip, t):
        G = ch.g.globals(self.pose_locals(ch, clip, t))
        return np.array([G[node] @ ch.ibm[j] for j, node in enumerate(ch.joints)])


def posed(pos, wb, ww, S):
    P = np.c_[pos, np.ones(len(pos))]
    a = np.einsum("nij,nj->ni", S[wb[:, 0]], P)[:, :3]
    b = np.einsum("nij,nj->ni", S[wb[:, 1]], P)[:, :3]
    return a * ww[:, :1] + b * ww[:, 1:2]
