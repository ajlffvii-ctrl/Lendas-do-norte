"""Gera src/wolf_data.c: o lobo do pacote Ultimate Animated Animals
(Quaternius, CC0) convertido para o formato de skin do jogo.

Uso: python3 build_wolf.py <Wolf.glb|Wolf.gltf> [dir_src]

O modelo original tem 1.962 triangulos, 51 juntas (5 sao alvos de IK sem
peso em vertice nenhum e saem na conversao) e os clipes Idle, Walk,
Gallop, Attack, Death e Idle_HitReact. A escala e assada nos dados:
o lobo sai com ~1,0 m de altura (orelhas) e ~2,0 m do focinho a cauda.
"""
import os
import sys

import numpy as np

import gltf

SCALE = 0.38            # unidades do modelo -> metros do jogo
FPS = {"Walk": 24.0, "Gallop": 24.0}   # andar/galope no ritmo das chaves originais
FPS_PADRAO = 15.0       # parado/comer: mesmo ritmo dos clipes dos personagens
F_FLAT, F_EMIS = 1, 4

# cores por material (o original e um cinza-esverdeado bem escuro; aqui a
# pelagem clareia um pouco e os olhos ganham o ambar dos lobos de verdade)
COLORS = {
    "Main": (114, 114, 110),
    "Main_Light": (162, 162, 154),
    "Eyes_Black": (214, 138, 36),
    "Nose": (38, 34, 32),
}

# ordem dos slots = SkinClipId (src/skin.h); slot sem clipe proprio repete o idle
SLOTS = ["IDLE", "WALK", "RUN", "ATTACK", "DEATH", "HIT", "CAST", "SPRINT", "TALK",
         "ATTACK2", "ATTACK3", "JUMP", "FALL", "LAND", "POWER",
         "UIDLE", "UATK1", "UATK2", "UATK3", "UPOWER", "SBACK", "SLEFT", "SRIGHT",
         "SFWD", "BLOCK", "RIDLE", "DRAW", "SHEATHE", "DRAW_S", "SHEATHE_S",
         "GREET", "CHAT"]
CLIPS = {
    "IDLE": ("Idle", True),
    "WALK": ("Walk", True),
    "RUN": ("Gallop", True),
    "SPRINT": ("Gallop", True),
    "ATTACK": ("Attack", False),
    "DEATH": ("Death", False),
    "HIT": ("Idle_HitReact_Left", False),
    "TALK": ("Eating", True),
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


class Wolf:
    def __init__(self, path):
        self.g = gltf.GLTF(path)
        sk = self.g.j["skins"][0]
        self.joints = sk["joints"]
        self.jname = [self.g.name(j) for j in self.joints]
        self.ibm = self.g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.anims = {k.split("|")[-1]: v for k, v in self.g.animations().items()}
        # matrizes de skin no repouso: levam o vertice (espaco da malha) ao mundo
        G = self.g.globals({})
        self.rest = np.array([G[j] @ self.ibm[i] for i, j in enumerate(self.joints)])
        self.rest_inv = np.array([np.linalg.inv(m) for m in self.rest])
        self.joint_world = np.array([G[j][:3, 3] for j in self.joints]) * SCALE

    def skin_mats(self, clip, t):
        """Matrizes por osso no formato do jogo: aplicadas a pose de bind
        (ja em metros) dao a pose do clipe no tempo t."""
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
        M = S @ self.rest_inv                      # bind -> pose (unidades do modelo)
        M[:, :3, 3] *= SCALE                       # translacao em metros
        return M

    def mesh_arrays(self):
        """Posicao de bind (metros), triangulos, cores, ossos e pesos (2 por vertice)."""
        pos, tris, cols, wb, ww = [], [], [], [], []
        nv = 0
        self.eye_pts = []
        for mesh in self.g.j["meshes"]:
            for prim in mesh["primitives"]:
                A = prim["attributes"]
                V = self.g.acc(A["POSITION"])
                J = self.g.acc(A["JOINTS_0"]).astype(int)
                W = self.g.acc(A["WEIGHTS_0"]).astype(float)
                I = self.g.acc(prim["indices"]).reshape(-1, 3)
                mat = self.g.j["materials"][prim["material"]]["name"]
                # pose de bind no mundo, ponderada pelos 4 ossos
                P = np.zeros_like(V)
                for k in range(4):
                    M = np.einsum("nij,nj->ni", self.rest[J[:, k]],
                                  np.c_[V, np.ones(len(V))])[:, :3]
                    P += M * W[:, k:k + 1]
                P *= SCALE
                if mat == "Eyes_Black":
                    self.eye_pts.append(P.copy())
                # solda vertices de mesma posicao (costuras entre materiais)
                key = np.round(P, 5)
                _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
                inv = inv.ravel()
                Pw, Jw, Ww = P[first], J[first], W[first]
                top = np.argsort(-Ww, axis=1)[:, :2]
                b = np.take_along_axis(Jw, top, 1)
                w = np.take_along_axis(Ww, top, 1)
                w = w / np.maximum(w.sum(1, keepdims=True), 1e-9)
                b[w[:, 1] < 0.02, 1] = b[w[:, 1] < 0.02, 0]
                col = np.array(COLORS.get(mat, (128, 128, 128)), float)
                emis = 255.0 if mat == "Eyes_Black" else 0.0
                pos.append(Pw)
                tris.append(inv[I] + nv)
                cols.append(np.tile(np.append(col, emis), (len(I), 1)))
                wb.append(b)
                ww.append(w)
                nv += len(Pw)
        return (np.vstack(pos), np.vstack(tris), np.vstack(cols),
                np.vstack(wb), np.vstack(ww))


def main():
    src = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else "src"
    wolf = Wolf(src)
    pos, tris, cols, wb, ww = wolf.mesh_arrays()
    print("original: %d vertices, %d triangulos, altura %.2f m, comprimento %.2f m" %
          (len(pos), len(tris), pos[:, 1].max() - pos[:, 1].min(),
           pos[:, 2].max() - pos[:, 2].min()), file=sys.stderr)

    # juntas sem peso em nenhum vertice (alvos de IK) saem da lista de ossos
    used = sorted({int(x) for x in wb.ravel()})
    remap = {old: i for i, old in enumerate(used)}
    wb = np.vectorize(remap.get)(wb)
    names = [wolf.jname[i] for i in used]
    print("ossos: %d de %d (%s)" % (len(used), len(wolf.joints),
          ", ".join(n for i, n in enumerate(wolf.jname) if i not in remap)), file=sys.stderr)

    out = ["/* GERADO por tools/build_wolf.py a partir do lobo do pacote Ultimate\n"
           "   Animated Animals (Quaternius, CC0). Nao editar a mao. */\n#include \"skin.h\""]

    # modelo original completo, sem simplificar (decisao do Antonio,
    # 2026-12-28): a mesma malha cheia de perto e de longe
    f = np.where(cols[:, 3] > 127, F_FLAT | F_EMIS, F_FLAT)
    out.append(mesh_c("wolf_l0", pos, tris, cols[:, :3], wb, ww, f))
    print("malha original: %d vertices, %d triangulos" % (len(pos), len(tris)), file=sys.stderr)
    out.append("static const SkinPart wolf_parts[1] = { { { &wolf_l0, &wolf_l0 } } };")

    # clipes: cada um assado uma vez, slots repetidos apontam para o mesmo
    baked = {}
    refs = []
    for slot in SLOTS:
        clip, loop = CLIPS.get(slot, CLIPS["IDLE"])
        if clip not in baked:
            dur = wolf.anims[clip][0]
            n = max(2, int(round(dur * FPS.get(clip, FPS_PADRAO))))
            times = [i * dur / n for i in range(n)] if loop else \
                    [i * dur / (n - 1) for i in range(n)]
            mats = []
            for tm in times:
                mats.extend(wolf.skin_mats(clip, tm)[used][:, :3, :4].ravel())
            q = [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0), -32767, 32767)))
                 for i, x in enumerate(mats)]
            nm = "wolf_anim_%s" % clip.lower()
            out.append("/* %s */\n" % clip + carr(nm, "short", [str(x) for x in q], 16))
            baked[clip] = (nm, n, n / dur if loop else (n - 1) / dur, loop)
            print("clipe %-18s %2d quadros, %.2f s" % (clip, n, dur), file=sys.stderr)
        refs.append(baked[clip])
    out.append("const SkinClip wolf_clips[%d] = {\n    %s\n};" % (
        len(SLOTS), ",\n    ".join("{ %d, %s, %d, %s }" % (n, ff(fps), 1 if lp else 0, nm)
                                   for nm, n, fps, lp in refs)))

    # ancoras (olhos, focinho, tronco...): posicao de bind + osso que a carrega
    jidx = {n: i for i, n in enumerate(names)}
    eyes = np.vstack(wolf.eye_pts)
    eye_r = eyes[eyes[:, 0] <= 0].mean(0)
    eye_l = eyes[eyes[:, 0] > 0].mean(0)

    def anchor(bone, p):
        return "{ %d, { %s, %s, %s } }" % (jidx[bone], ff(p[0]), ff(p[1]), ff(p[2]))

    def jp(bone):
        return wolf.joint_world[wolf.jname.index(bone)]

    anchors = [
        anchor("Head", eye_r), anchor("Head", eye_l),
        anchor("FF.L", jp("FF.L")), anchor("FF.R", jp("FF.R")),
        anchor("Head", jp("Head") + [0, 0.16, 0.05]),
        anchor("FrontShoulder.L", jp("FrontShoulder.L")),
        anchor("FrontShoulder.R", jp("FrontShoulder.R")),
        anchor("Torso2", jp("Torso2")), anchor("Back", jp("Back")),
        anchor("BackUpperLeg.L", jp("BackUpperLeg.L")),
        anchor("BackUpperLeg.R", jp("BackUpperLeg.R")),
        anchor("BackLowerLeg.L", jp("BackLowerLeg.L")),
        anchor("BackLowerLeg.R", jp("BackLowerLeg.R")),
        anchor("Torso3", jp("Torso3")), anchor("Torso3", jp("Torso3")),
        anchor("FrontLowerLeg.L", jp("FrontLowerLeg.L")),
        anchor("FrontLowerLeg.R", jp("FrontLowerLeg.R")),
    ]
    out.append("const SkinAnchor wolf_anchors[%d] = { %s };" %
               (len(anchors), ", ".join(anchors)))
    low = [1 if any(k in n for k in ("Leg", "FF", "Shoulder")) else 0 for n in names]
    out.append("const unsigned char wolf_lower[%d] = { %s };" %
               (len(low), ", ".join(map(str, low))))
    out.append("const SkinModel skin_wolf = { %d, 1, wolf_parts, wolf_clips, "
               "wolf_anchors, wolf_lower };" % len(used))

    path = os.path.join(outdir, "wolf_data.c")
    open(path, "w").write("\n\n".join(out) + "\n")
    print("escrito", path, file=sys.stderr)


if __name__ == "__main__":
    main()
