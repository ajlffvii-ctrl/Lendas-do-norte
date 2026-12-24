"""Leitura do pacote 'Modular Character Outfits - Fantasy' (Quaternius, CC0) e do corpo base, na pose de bind do jogo."""
import os
import numpy as np
from PIL import Image
import gltf
import human

PACK = "/home/claude/mesh2motion/mesh2motion-assets/CC0-packs/Quaternius/Modular Character Outfits - Fantasy[Standard]/"
PARTS = PACK + "Exports/glTF (Godot-Unreal)/Modular Parts/"
TEXD = PACK + "Textures/"
BODYF = {"m": "Superhero_Male_FullBody.gltf", "f": "Superhero_Female_FullBody.gltf"}


class Skel:
    def __init__(self, key):
        g = gltf.GLTF(human.BODY + BODYF[key])
        sk = g.j["skins"][0]
        self.names = [g.name(j) for j in sk["joints"]]
        self.idx = {n: i for i, n in enumerate(self.names)}
        ibm = g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.bind = np.array([np.linalg.inv(m) for m in ibm])
        self.J = self.bind[:, :3, 3]
        self.g = g


def prims(g):
    for mesh in g.j["meshes"]:
        for p in mesh["primitives"]:
            yield mesh["name"], g.j["materials"][p["material"]]["name"], p


def body(key, sk=None):
    """corpo inteiro (alta resolucao) na pose de bind: P, T, UV, J4, W4 (vertices como no arquivo)"""
    sk = sk or Skel(key)
    g = sk.g
    s = g.j["skins"][0]
    ibm = g.acc(s["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    out = []
    for name, mat, p in prims(g):
        if not mat.startswith("MI_Superhero"):
            continue
        A = p["attributes"]
        out.append(_bindpose(g, p, sk.bind @ ibm, np.arange(len(sk.names))))
    return out[0]


def _bindpose(g, p, M, jm):
    A = p["attributes"]
    V = g.acc(A["POSITION"]).astype(float)
    J = g.acc(A["JOINTS_0"]).astype(int)
    W = g.acc(A["WEIGHTS_0"]).astype(float)
    W = W / np.maximum(W.sum(1, keepdims=True), 1e-9)
    UV = g.acc(A["TEXCOORD_0"]).astype(float)
    I = g.acc(p["indices"]).reshape(-1, 3).astype(int)
    N = g.acc(A["NORMAL"]).astype(float)
    Vh = np.c_[V, np.ones(len(V))]
    P = np.zeros_like(V); Nn = np.zeros_like(V)
    for k in range(4):
        P += np.einsum("nij,nj->ni", M[J[:, k]], Vh)[:, :3] * W[:, k:k + 1]
        Nn += np.einsum("nij,nj->ni", M[J[:, k]][:, :3, :3], N) * W[:, k:k + 1]
    Nn /= np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-9)
    return dict(P=P, T=I, UV=UV, J=jm[J], W=W, N=Nn)


def part(sk, file):
    """peca do pacote no esqueleto do corpo; lista de (nome, material, dict)"""
    g = gltf.GLTF(PARTS + file)
    s = g.j["skins"][0]
    names = [g.name(j) for j in s["joints"]]
    ibm = g.acc(s["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    jm = np.array([sk.idx[n] for n in names])
    M = np.array([sk.bind[jm[j]] @ ibm[j] for j in range(len(names))])
    return [(name, mat, _bindpose(g, p, M, jm)) for name, mat, p in prims(g)]


_img = {}


def img(path, size=None):
    k = (path, size)
    if k not in _img:
        im = Image.open(path).convert("RGB")
        if size:
            im = im.resize((size, size), Image.LANCZOS)
        _img[k] = np.asarray(im).astype(np.float32)
    return _img[k]
