"""Gera src/zombie_data.c: o 'Animated Zombie' de Quaternius (CC-BY 3.0,
credito no README) convertido para o formato de skin do jogo, no lugar
do draugr. A cor vem da textura, com a calca azul recolorida para marrom
escuro (combina com Pedrafria). Sem clipe de dano/morte no original:
dano = recuo curto do idle, morte = queda para tras composta.

Uso: python3 build_zombie.py <animated-zombie.glb> [dir_src]
"""
import os
import sys

import numpy as np

import decimate
import gltf

SCALE = 0.255
FPS = 15.0              # mesmo ritmo dos clipes dos personagens
LOD_BUDGET = (1500, 600)
F_FLAT, F_EMIS = 1, 4

# cores por material (o original e um cinza-esverdeado bem escuro; aqui a
# pelagem clareia um pouco e os olhos ganham o ambar dos lobos de verdade)
def tex_colors(g, prim, tris_idx):
    """cor por triangulo amostrada da textura no centroide do UV;
    azul da calca vira marrom escuro"""
    import io
    from PIL import Image
    bv = g.j["bufferViews"][g.j["images"][0]["bufferView"]]
    raw = g.buffers[bv.get("buffer", 0)][bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]]
    img = np.array(Image.open(io.BytesIO(raw)).convert("RGB"), float)
    uv = g.acc(prim["attributes"]["TEXCOORD_0"])
    cen = uv[tris_idx].mean(1)
    px = img[(np.clip(cen[:, 1], 0, 0.999) * img.shape[0]).astype(int),
             (np.clip(cen[:, 0], 0, 0.999) * img.shape[1]).astype(int)]
    r, gg, b = px[:, 0], px[:, 1], px[:, 2]
    blue = (b > r + 25) & (b > gg + 10)
    lum = 0.30 * r + 0.59 * gg + 0.11 * b
    px[blue] = np.c_[lum[blue] * 0.85, lum[blue] * 0.62, lum[blue] * 0.42]
    return px

# ordem dos slots = SkinClipId (src/skin.h); slot sem clipe proprio repete o idle
SLOTS = ["IDLE", "WALK", "RUN", "ATTACK", "DEATH", "HIT", "CAST", "SPRINT", "TALK",
         "ATTACK2", "ATTACK3", "JUMP", "FALL", "LAND", "POWER",
         "UIDLE", "UATK1", "UATK2", "UATK3", "UPOWER", "SBACK", "SLEFT", "SRIGHT",
         "SFWD", "BLOCK", "RIDLE", "DRAW", "SHEATHE", "DRAW_S", "SHEATHE_S",
         "GREET", "CHAT", "BASH", "CHEST", "CONSUME", "FARM", "CHOP", "FOLD",
         "CARRY", "YES", "WATER"]
# slot -> (clipe, loop, inicio, fim) em segundos do clipe original
CLIPS = {
    "IDLE": ("Zombie|ZombieIdle", True, 0.0, 2.77),
    "WALK": ("Zombie|ZombieWalk", True, 0.0, 4.0),
    "RUN": ("Zombie|ZombieRun", True, 0.0, 0.79),
    "SPRINT": ("Zombie|ZombieRun", True, 0.0, 0.79),
    "ATTACK": ("Zombie|ZombieBite", False, 0.6, 1.8),
    "ATTACK2": ("Zombie|ZombieBite", False, 2.2, 3.4),
    "DEATH": ("Zombie|ZombieIdle", False, 0.0, 1.1),
    "HIT": ("Zombie|ZombieIdle", False, 0.0, 0.4),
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


class Zombie:
    def __init__(self, path):
        self.g = gltf.GLTF(path)
        sk = self.g.j["skins"][0]
        self.joints = sk["joints"]
        self.jname = [self.g.name(j) for j in self.joints]
        self.ibm = self.g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.anims = self.g.animations()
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
                mat = "Zombie"
                # pose de bind no mundo, ponderada pelos 4 ossos
                P = np.zeros_like(V)
                for k in range(4):
                    M = np.einsum("nij,nj->ni", self.rest[J[:, k]],
                                  np.c_[V, np.ones(len(V))])[:, :3]
                    P += M * W[:, k:k + 1]
                P *= SCALE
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
                col = tex_colors(self.g, prim, I)
                emis = 0.0
                pos.append(Pw)
                tris.append(inv[I] + nv)
                cols.append(np.c_[col, np.full(len(I), emis)])
                wb.append(b)
                ww.append(w)
                nv += len(Pw)
        return (np.vstack(pos), np.vstack(tris), np.vstack(cols),
                np.vstack(wb), np.vstack(ww))


def main():
    src = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else "src"
    wolf = Zombie(src)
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

    out = ["/* GERADO por tools/build_zombie.py a partir do 'Animated Zombie'\n"
           "   de Quaternius (CC-BY 3.0). Nao editar a mao. */\n#include \"skin.h\""]

    for lod, target in enumerate(LOD_BUDGET):
        p, t, c4, b, w = decimate.decimate(pos, tris, cols, wb, ww, target)
        f = np.where(c4[:, 3] > 127, F_FLAT | F_EMIS, F_FLAT)
        out.append(mesh_c("zombie_l%d" % lod, p, t, c4[:, :3], b, w, f))
        print("lod%d: %d vertices, %d triangulos" % (lod, len(p), len(t)), file=sys.stderr)
    out.append("static const SkinPart zombie_parts[1] = { { { &zombie_l0, &zombie_l1 } } };")

    # clipes: cada um assado uma vez, slots repetidos apontam para o mesmo
    baked = {}
    refs = []
    for slot in SLOTS:
        clip, loop, t0, t1 = CLIPS.get(slot, CLIPS["IDLE"])
        key = (slot if slot in ("DEATH", "HIT") else clip + str(t0))
        if key not in baked:
            dur = t1 - t0
            n = max(2, int(round(dur * FPS)))
            times = [t0 + i * dur / n for i in range(n)] if loop else \
                    [t0 + i * dur / (n - 1) for i in range(n)]
            mats = []
            for fi, tm in enumerate(times):
                M = wolf.skin_mats(clip, tm)[used]
                if slot in ("DEATH", "HIT"):
                    k = fi / max(1, n - 1)
                    ang = -1.45 * k * k if slot == "DEATH" else -0.28 * np.sin(k * np.pi)
                    ca, sa = np.cos(ang), np.sin(ang)
                    R = np.eye(4); R[1, 1], R[1, 2], R[2, 1], R[2, 2] = ca, -sa, sa, ca
                    M = R @ M
                    if slot == "DEATH":
                        M[:, 1, 3] += 0.12 * k
                mats.extend(M[:, :3, :4].ravel())
            q = [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0), -32767, 32767)))
                 for i, x in enumerate(mats)]
            nm = "zombie_anim_%s" % slot.lower()
            out.append("/* %s */\n" % clip + carr(nm, "short", [str(x) for x in q], 16))
            baked[key] = (nm, n, n / dur if loop else (n - 1) / dur, loop)
            print("clipe %-18s %2d quadros, %.2f s" % (slot, n, dur), file=sys.stderr)
        refs.append(baked[key])
    out.append("static const SkinClip zombie_clips[%d] = {\n    %s\n};" % (
        len(SLOTS), ",\n    ".join("{ %d, %s, %d, %s }" % (n, ff(fps), 1 if lp else 0, nm)
                                   for nm, n, fps, lp in refs)))

    # ancoras (olhos, focinho, tronco...): posicao de bind + osso que a carrega
    jidx = {n: i for i, n in enumerate(names)}
    def anchor(bone, p):
        return "{ %d, { %s, %s, %s } }" % (jidx[bone], ff(p[0]), ff(p[1]), ff(p[2]))

    def jp(bone):
        return wolf.joint_world[wolf.jname.index(bone)]

    head = jp("Head")
    anchors = [anchor("Head", head + [0.06, 0.10, 0.10]),
               anchor("Head", head + [-0.06, 0.10, 0.10]),
               anchor("LeftHand", jp("LeftHand")), anchor("RightHand", jp("RightHand")),
               anchor("Head", head + [0, 0.24, 0]),
               anchor("LeftArm", jp("LeftArm")), anchor("RightArm", jp("RightArm")),
               anchor("Spine2", jp("Spine2")), anchor("Spine", jp("Spine")),
               anchor("LeftUpLeg", jp("LeftUpLeg")), anchor("RightUpLeg", jp("RightUpLeg")),
               anchor("LeftLeg", jp("LeftLeg")), anchor("RightLeg", jp("RightLeg")),
               anchor("Hips", jp("Hips")), anchor("Hips", jp("Hips")),
               anchor("LeftForeArm", jp("LeftForeArm")), anchor("RightForeArm", jp("RightForeArm"))]
    out.append("static const SkinAnchor zombie_anchors[%d] = { %s };" %
               (len(anchors), ", ".join(anchors)))
    low = [1 if any(k in n for k in ("Leg", "Foot", "Toe")) else 0 for n in names]
    out.append("static const unsigned char zombie_lower[%d] = { %s };" %
               (len(low), ", ".join(map(str, low))))
    out.append("const SkinModel skin_zombie = { %d, 1, zombie_parts, zombie_clips, "
               "zombie_anchors, zombie_lower };" % len(used))

    path = os.path.join(outdir, "zombie_data.c")
    open(path, "w").write("\n\n".join(out) + "\n")
    print("escrito", path, file=sys.stderr)


if __name__ == "__main__":
    main()
