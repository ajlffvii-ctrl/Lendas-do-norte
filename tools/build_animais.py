"""Gera src/animais_data.c: animais do pacote Ultimate Animated Animals
(Quaternius, CC0) convertidos para o formato de skin do jogo, SEM
simplificar a malha (decisao do Antonio, 2026-12-28): todos os
triangulos do modelo original entram, e a mesma malha cheia serve
de perto e de longe (o corte e por distancia/neblina no jogo).

Uso: python3 build_animais.py <pasta_com_glb> [dir_src]
Espera fox.glb deer.glb stag.glb husky.glb cow.glb bull.glb na pasta.
(Cavalos e burros sairam do jogo a pedido do Antonio, 2026-12-30.)

Os clipes sao assados seletivamente: andar/galope a 24 fps (ritmo
das chaves originais do pacote; a 10 fps o galope tinha 5 quadros e
animava travado), o resto a
10 fps, so os usados pelo jogo, para nao inchar o ELF; a malha
nao perde nada.
"""
import os
import sys

import numpy as np

import gltf

FPS = {"Walk": 24.0, "Gallop": 24.0}
FPS_PADRAO = 10.0
F_FLAT = 1

# nome no jogo, arquivo, escala (unidades do modelo -> metros).
# A escala do pacote e a mesma do lobo (0,38); raposa e husky vem
# grandes demais nela e os de curral um pouco, entao encolhem so
# no tamanho final, sem tocar na malha.
ANIMALS = [
    ("fox",   "fox.glb",         0.24),
    ("deer",  "deer.glb",        0.32),
    ("stag",  "stag.glb",        0.34),
    ("husky", "husky.glb",       0.26),
    ("cow",   "cow.glb",         0.33),
    ("bull",  "bull.glb",        0.34),
]

# ordem dos slots = SkinClipId (src/skin.h); slot sem clipe proprio repete o idle.
# TALK = comer/pastar (cabeca baixa), usado pelo comportamento pacifico.
SLOTS = ["IDLE", "WALK", "RUN", "ATTACK", "DEATH", "HIT", "CAST", "SPRINT", "TALK",
         "ATTACK2", "ATTACK3", "JUMP", "FALL", "LAND", "POWER",
         "UIDLE", "UATK1", "UATK2", "UATK3", "UPOWER", "SBACK", "SLEFT", "SRIGHT",
         "SFWD", "BLOCK", "RIDLE", "DRAW", "SHEATHE", "DRAW_S", "SHEATHE_S",
         "GREET", "CHAT"]
CLIPS = {
    "IDLE": (["Idle"], True),
    "WALK": (["Walk"], True),
    "RUN": (["Gallop"], True),
    "SPRINT": (["Gallop"], True),
    "ATTACK": (["Attack", "Attack_Headbutt"], False),
    "DEATH": (["Death"], False),
    "HIT": (["Idle_HitReact_Left"], False),
    "TALK": (["Eating"], True),
}


def ff(v):
    if abs(v) < 1e-6:
        return "0.0f"
    s = "%.5g" % v
    if "." not in s and "e" not in s:
        s += ".0"
    return s + "f"


def carr(name, ctype, vals, per_line=12):
    vals = list(vals) or [0]
    s = ["static const %s %s[%d] = {" % (ctype, name, len(vals))]
    for i in range(0, len(vals), per_line):
        s.append("    " + ", ".join(str(v) for v in vals[i:i + per_line]) + ",")
    s.append("};")
    return "\n".join(s)


def vertex_normals(pos, tris):
    n = np.zeros_like(pos)
    fn = np.cross(pos[tris[:, 1]] - pos[tris[:, 0]], pos[tris[:, 2]] - pos[tris[:, 0]])
    for k in range(3):
        np.add.at(n, tris[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def mesh_c(pre, p, t, c, b, w, f):
    nrm = vertex_normals(p, t)
    return "\n".join([
        carr(pre + "_pos", "float", [ff(x) for x in p.ravel()]),
        carr(pre + "_nrm", "signed char", [int(round(x * 127)) for x in nrm.ravel()], 24),
        carr(pre + "_wb", "unsigned char", list(b.ravel()), 24),
        carr(pre + "_ww", "unsigned char", [int(round(x * 255)) for x in w[:, 0]], 24),
        carr(pre + "_tri", "unsigned short", list(t.ravel()), 24),
        carr(pre + "_col", "unsigned char", [int(x) for x in c.ravel()], 24),
        carr(pre + "_flg", "unsigned char", [int(x) for x in f], 32),
        "static const SkinMesh %s = { %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri, %s_col, %s_flg, "
        "0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };" % ((pre, len(p), len(t)) + (pre,) * 7)])


def mat_color(g, idx):
    m = g.j["materials"][idx]
    c = m.get("pbrMetallicRoughness", {}).get("baseColorFactor", [0.5, 0.5, 0.5, 1])
    # baseColorFactor vem em linear; o jogo trabalha em sRGB
    return tuple(int(round(255.0 * max(0.0, min(1.0, x)) ** (1.0 / 2.2))) for x in c[:3])


class Animal:
    def __init__(self, path, scale):
        self.g = gltf.GLTF(path)
        self.scale = scale
        sk = self.g.j["skins"][0]
        self.joints = sk["joints"]
        self.jname = [self.g.name(j) for j in self.joints]
        self.ibm = self.g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        # nomes de clipe vem como "AnimalArmature|Idle"
        self.anims = {}
        for k, v in self.g.animations().items():
            self.anims[k.split("|")[-1]] = v
        G = self.g.globals({})
        self.rest = np.array([G[j] @ self.ibm[i] for i, j in enumerate(self.joints)])
        self.rest_inv = np.array([np.linalg.inv(m) for m in self.rest])
        self.joint_world = np.array([G[j][:3, 3] for j in self.joints]) * scale
        # nos com malha (para pecas sem skin, ex.: a galhada do cervo,
        # que e um no filho da cabeca)
        self.mesh_node = {}
        for i, n in enumerate(self.g.j["nodes"]):
            if "mesh" in n:
                self.mesh_node[n["mesh"]] = i

    def skin_mats(self, clip, t):
        dur, chans = self.anims[clip]
        loc = {}
        for node, c in chans.items():
            t0, q0, s0 = self.g.rest_trs(node)
            if "translation" in c:
                t0 = gltf.sample_channel(*c["translation"], t, "translation")
            if "rotation" in c:
                q0 = gltf.sample_channel(*c["rotation"], t, "rotation")
            if "scale" in c:
                s0 = gltf.sample_channel(*c["scale"], t, "scale")
            loc[node] = (np.asarray(t0, float), np.asarray(q0, float), np.asarray(s0, float))
        G = self.g.globals(loc)
        S = np.array([G[j] @ self.ibm[i] for i, j in enumerate(self.joints)])
        M = S @ self.rest_inv
        M[:, :3, 3] *= self.scale
        return M

    def mesh_arrays(self):
        pos, tris, cols, wb, ww = [], [], [], [], []
        nv = 0
        head = self.jname.index("Head")
        for mi, mesh in enumerate(self.g.j["meshes"]):
            for prim in mesh["primitives"]:
                A = prim["attributes"]
                V = self.g.acc(A["POSITION"])
                I = self.g.acc(prim["indices"]).reshape(-1, 3)
                col = mat_color(self.g, prim["material"])
                if "JOINTS_0" in A:
                    J = self.g.acc(A["JOINTS_0"]).astype(int)
                    W = self.g.acc(A["WEIGHTS_0"]).astype(float)
                    P = np.zeros_like(V)
                    for k in range(4):
                        M = np.einsum("nij,nj->ni", self.rest[J[:, k]],
                                      np.c_[V, np.ones(len(V))])[:, :3]
                        P += M * W[:, k:k + 1]
                else:
                    # peca rigida presa a um no (galhada): vai inteira no osso da cabeca
                    node = self.mesh_node[mi]
                    G = self.g.globals({})[node]
                    P = np.einsum("ij,nj->ni", G, np.c_[V, np.ones(len(V))])[:, :3]
                    J = np.tile([head, head, head, head], (len(V), 1))
                    W = np.tile([1.0, 0.0, 0.0, 0.0], (len(V), 1))
                P = P * self.scale
                key = np.round(P, 5)
                _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
                inv = inv.ravel()
                Pw, Jw, Ww = P[first], J[first], W[first]
                top = np.argsort(-Ww, axis=1)[:, :2]
                b = np.take_along_axis(Jw, top, 1)
                w = np.take_along_axis(Ww, top, 1)
                w = w / np.maximum(w.sum(1, keepdims=True), 1e-9)
                b[w[:, 1] < 0.02, 1] = b[w[:, 1] < 0.02, 0]
                pos.append(Pw)
                tris.append(inv[I] + nv)
                cols.append(np.tile(np.array(col, float), (len(I), 1)))
                wb.append(b)
                ww.append(w)
                nv += len(Pw)
        return (np.vstack(pos), np.vstack(tris), np.vstack(cols),
                np.vstack(wb), np.vstack(ww))


def build_one(name, path, scale):
    an = Animal(path, scale)
    pos, tris, cols, wb, ww = an.mesh_arrays()
    print("%s: %d vertices, %d triangulos (original, sem simplificar), altura %.2f m, comprimento %.2f m" %
          (name, len(pos), len(tris), pos[:, 1].max() - pos[:, 1].min(),
           pos[:, 2].max() - pos[:, 2].min()), file=sys.stderr)
    used = sorted({int(x) for x in wb.ravel()})
    remap = {old: i for i, old in enumerate(used)}
    wb = np.vectorize(remap.get)(wb)
    names = [an.jname[i] for i in used]
    print("%s: ossos %d de %d" % (name, len(used), len(an.joints)), file=sys.stderr)

    out = []
    f = np.full(len(tris), F_FLAT)
    out.append(mesh_c(name + "_mesh", pos, tris, cols, wb, ww, f))
    out.append("static const SkinPart %s_parts[1] = { { { &%s_mesh, &%s_mesh } } };"
               % (name, name, name))

    baked = {}
    refs = []
    for slot in SLOTS:
        cands, loop = CLIPS.get(slot, CLIPS["IDLE"])
        clip = next(c for c in cands if c in an.anims)
        if clip not in baked:
            dur = an.anims[clip][0]
            if clip == "Eating":
                dur = min(dur, 3.0)   # comer/pastar: 3 s em loop bastam (o clipe tem 6-12 s)
            n = max(2, int(round(dur * FPS.get(clip, FPS_PADRAO))))
            times = [i * dur / n for i in range(n)] if loop else \
                    [i * dur / (n - 1) for i in range(n)]
            frames = [an.skin_mats(clip, tm)[used][:, :3, :4] for tm in times]
            if clip == "Eating" and dur < an.anims[clip][0]:
                # clipe cortado em 3 s: sem isto o loop saltava da pose dos
                # 3 s direto para a inicial (cabeca teleportando a cada
                # volta). Ultimos 0,6 s misturam de volta a pose inicial
                for i, tm in enumerate(times):
                    w = (tm - (dur - 0.6)) / 0.6
                    if w > 0.0:
                        w = w * w * (3.0 - 2.0 * w)
                        frames[i] = frames[i] * (1.0 - w) + frames[0] * w
            mats = []
            for fr in frames:
                mats.extend(fr.ravel())
            q = [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0), -32767, 32767)))
                 for i, x in enumerate(mats)]
            nm = "%s_anim_%s" % (name, clip.lower())
            out.append("/* %s */\n" % clip + carr(nm, "short", [str(x) for x in q], 16))
            baked[clip] = (nm, n, n / dur if loop else (n - 1) / dur, loop)
            print("%s clipe %-18s %2d quadros, %.2f s" % (name, clip, n, dur), file=sys.stderr)
        refs.append(baked[clip])
    out.append("static const SkinClip %s_clips[%d] = {\n    %s\n};" % (
        name, len(SLOTS), ",\n    ".join("{ %d, %s, %d, %s }" % (n, ff(fps), 1 if lp else 0, nm)
                                         for nm, n, fps, lp in refs)))

    jidx = {n: i for i, n in enumerate(names)}

    def jp(bone):
        return an.joint_world[an.jname.index(bone)]

    def anchor(bone, p=None):
        if p is None:
            p = jp(bone)
        return "{ %d, { %s, %s, %s } }" % (jidx[bone], ff(p[0]), ff(p[1]), ff(p[2]))

    head_p = jp("Head")
    anchors = [
        anchor("Head", head_p + [0.06, 0.05, 0.10]), anchor("Head", head_p + [-0.06, 0.05, 0.10]),
        anchor("FF.L"), anchor("FF.R"),
        anchor("Head", head_p + [0, 0.16, 0.05]),
        anchor("FrontShoulder.L"), anchor("FrontShoulder.R"),
        anchor("Torso2"), anchor("Back"),
        anchor("BackUpperLeg.L"), anchor("BackUpperLeg.R"),
        anchor("BackLowerLeg.L"), anchor("BackLowerLeg.R"),
        anchor("Torso3"), anchor("Torso3"),
        anchor("FrontLowerLeg.L"), anchor("FrontLowerLeg.R"),
    ]
    out.append("static const SkinAnchor %s_anchors[%d] = { %s };" %
               (name, len(anchors), ", ".join(anchors)))
    low = [1 if any(k in n for k in ("Leg", "FF", "Shoulder")) else 0 for n in names]
    out.append("static const unsigned char %s_lower[%d] = { %s };" %
               (name, len(low), ", ".join(map(str, low))))
    out.append("const SkinModel skin_%s = { %d, 1, %s_parts, %s_clips, "
               "%s_anchors, %s_lower };" % (name, len(used), name, name, name, name))
    return "\n\n".join(out)


def main():
    srcdir = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else "src"
    out = ["/* GERADO por tools/build_animais.py a partir do pacote Ultimate\n"
           "   Animated Animals (Quaternius, CC0). Malhas originais, sem\n"
           "   simplificar. Nao editar a mao. */\n#include \"skin.h\""]
    for name, fn, scale in ANIMALS:
        out.append(build_one(name, os.path.join(srcdir, fn), scale))
    path = os.path.join(outdir, "animais_data.c")
    open(path, "w").write("\n\n".join(out) + "\n")
    print("escrito", path, file=sys.stderr)


if __name__ == "__main__":
    main()
