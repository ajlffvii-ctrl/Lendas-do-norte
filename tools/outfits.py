"""Roupas da 'Modular Character Outfits - Fantasy' (Quaternius, CC0) vestidas no esqueleto dos
Universal Base Characters: cada vertice e levado dos ossos da roupa para os mesmos ossos do corpo."""
import numpy as np
import gltf
import human

PACK = "/home/claude/mesh2motion/mesh2motion-assets/CC0-packs/Quaternius/Modular Character Outfits - Fantasy[Standard]/"
OUTF = PACK + "Exports/glTF (Godot-Unreal)/Outfits/"
TEXD = PACK + "Textures/"


def add_outfit(ch, file, texfile, skip=("Hood",), tag="outfit"):
    """Acrescenta a roupa ao personagem: triangulos com a textura da roupa (tag) e as maos/pele do
    corpo 'Regular' (tag + '_skin', a cor da pele vem do jogo)."""
    g = gltf.GLTF(OUTF + file)
    sk = g.j["skins"][0]
    names = [g.name(j) for j in sk["joints"]]
    ibm = g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    jm = np.array([ch.jidx[n] for n in names])
    M = np.array([ch.bindG[jm[j]] @ ibm[j] for j in range(len(names))])
    img = human.tex(TEXD + texfile)
    skin_img = None
    for mesh in g.j["meshes"]:
        if any(s in mesh["name"] for s in skip):
            continue
        for p in mesh["primitives"]:
            mat = g.j["materials"][p["material"]]["name"]
            A = p["attributes"]
            V = g.acc(A["POSITION"])
            UV = g.acc(A["TEXCOORD_0"])
            J = g.acc(A["JOINTS_0"]).astype(int)
            W = g.acc(A["WEIGHTS_0"]).astype(float)
            I = g.acc(p["indices"]).reshape(-1, 3)
            Vh = np.c_[V, np.ones(len(V))]
            P = np.zeros_like(V)
            for k in range(4):
                P += np.einsum("nij,nj->ni", M[J[:, k]], Vh)[:, :3] * W[:, k:k + 1]
            if mat.startswith("MI_Regular"):
                if skin_img is None:
                    skin_img = human.tex(TEXD + "Base/T_%s_Dark_BaseColor.png" % mat[3:])
                ch._append(P, I, UV, skin_img, jm[J], W, tag + "_skin", None)
            else:
                ch._append(P, I, UV, img, jm[J], W, tag, None)
