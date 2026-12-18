"""Gera src/skin_data.c com personagens humanos realistas (Quaternius UBC + UAL, CC0).
Uso: python3 build_humans.py <dir_src> [--preview]"""
import sys
import numpy as np
import human
from human import box, cyl, xform, rot
import decimate

FPS = 15.0
SLOTS = ["IDLE", "WALK", "RUN", "ATTACK", "DEATH", "HIT", "CAST", "SPRINT", "TALK"]
LOOP = {"IDLE", "WALK", "RUN", "SPRINT", "TALK"}
F_FLAT, F_TWO, F_EMIS = 1, 2, 4

LUM_SKIN = 150.0


def world_part(ch, bone, vt, color, tag="gear"):
    v, t = vt
    inv = np.linalg.inv(ch.bone_world(bone))
    loc = (np.c_[v, np.ones(len(v))] @ inv.T)[:, :3]
    ch.add_part(bone, loc, t, color, tag)


def two_sided(vt):
    v, t = vt
    return v, list(t) + [[a, c, b] for a, b, c in t]


def plane_quad(p0, p1, p2, p3):
    return np.array([p0, p1, p2, p3], float), [[0, 1, 2], [0, 2, 3]]


def eyes(ch, color, tag="eye"):
    for sx in (-1, 1):
        world_part(ch, "Head", box(sx * 0.032 - 0.013, 1.692, 0.071, sx * 0.032 + 0.013, 1.708, 0.083), color, tag)


# ---------------- pintura das roupas ----------------

def dominant_joint(ch, tris, wb):
    d = wb[tris[:, 0], 0]
    b = wb[tris[:, 1], 0]
    c = wb[tris[:, 2], 0]
    out = d.copy()
    out[b == c] = b[b == c]
    return np.array([ch.jname[j] for j in out])


def paint(ch, pos, tris, cols, wb, tags, scheme):
    names = dominant_joint(ch, tris, wb)
    cen = pos[tris].mean(1)
    out = cols.copy()
    lum = cols.mean(1)
    mod = np.clip(lum / LUM_SKIN, 0.65, 1.25)[:, None]
    knee_y = ch.bone_world("calf_l")[1, 3] if False else ch.bone_world("calf_l")[:3, 3][1]
    waist_y = ch.bone_world("spine_01")[:3, 3][1]
    for i in range(len(tris)):
        if tags[i] != "body":
            continue
        n = names[i]
        y = cen[i, 1]
        region = None
        if n.startswith(("foot", "ball")):
            region = "boots"
        elif n.startswith("calf"):
            region = "boots" if y < knee_y - 0.12 else ("cuff" if y < knee_y - 0.05 else "pants")
        elif n.startswith("thigh"):
            region = "pants" if y > knee_y + 0.02 else "pants_low"
        elif n == "pelvis" or n == "root":
            region = "belt" if abs(y - (waist_y - 0.02)) < 0.035 else "pants"
        elif n.startswith("spine"):
            region = "belt" if abs(y - (waist_y - 0.02)) < 0.035 else ("torso" if y < waist_y - 0.055 and n == "spine_01" else "torso")
            if y < waist_y - 0.055:
                region = "pants"
        elif n.startswith("clavicle"):
            region = "torso"
        elif n.startswith("upperarm"):
            region = "sleeve"
        elif n.startswith("lowerarm"):
            region = "forearm"
        elif n.startswith(("hand", "thumb", "index", "middle", "ring", "pinky")):
            region = "hand"
        elif n.startswith("neck"):
            region = "neck"
        else:
            region = "head"
        c = scheme.get(region)
        if c is None:
            continue
        if callable(c):
            out[i] = c(cols[i])
        else:
            out[i] = np.array(c, float) * mod[i]
    return np.clip(out, 0, 255)


def cadaver(c):
    lum = float(np.mean(c))
    return np.array([128, 144, 150]) * np.clip(lum / LUM_SKIN, 0.6, 1.25)


# ---------------- personagens ----------------

def make_hero():
    ch = human.Character("Superhero_Male_FullBody.gltf", "T_Superhero_Male_Ligh.png")
    hair = (122, 84, 46)
    ch.add_hair("Hair_Long.gltf", hair)
    ch.add_hair("Hair_Beard.gltf", hair)
    eyes(ch, (34, 26, 22))
    metal, fur, wood = (146, 148, 156), (156, 134, 100), (118, 82, 48)
    # espada na mao direita (lamina para frente)
    world_part(ch, "hand_r", box(-0.79, 1.425, -0.20, -0.75, 1.475, 0.0), (72, 50, 32))
    world_part(ch, "hand_r", box(-0.79, 1.37, 0.0, -0.75, 1.53, 0.035), (200, 166, 72))
    world_part(ch, "hand_r", box(-0.776, 1.42, 0.035, -0.764, 1.48, 0.92), (208, 212, 222))
    world_part(ch, "hand_r", box(-0.785, 1.435, -0.24, -0.755, 1.465, -0.2), (200, 166, 72))
    # escudo redondo no antebraco esquerdo (face para fora)
    world_part(ch, "lowerarm_l", xform(cyl(0.3, 0.3, 0.04, 12), t=(0.56, 1.5, -0.07)), wood)
    world_part(ch, "lowerarm_l", xform(cyl(0.31, 0.305, 0.03, 12, caps=False), t=(0.56, 1.5, -0.07)), metal)
    world_part(ch, "lowerarm_l", xform(cyl(0.075, 0.035, 0.05, 8), t=(0.56, 1.54, -0.07)), metal)
    # ombreiras
    for sx, b in ((1, "upperarm_l"), (-1, "upperarm_r")):
        world_part(ch, b, xform(cyl(0.125, 0.07, 0.1, 9), t=(sx * 0.28, 1.47, -0.06)), metal)
    # gola de pele, manto e fivela
    world_part(ch, "spine_03", xform(cyl(0.21, 0.13, 0.12, 12), t=(0, 1.43, -0.03)), fur)
    world_part(ch, "spine_03", two_sided(plane_quad((-0.2, 1.47, -0.15), (0.2, 1.47, -0.15),
                                                     (0.27, 0.82, -0.24), (-0.27, 0.82, -0.24))), (128, 108, 82))
    world_part(ch, "pelvis", box(-0.045, 0.995, 0.085, 0.045, 1.06, 0.12), (206, 172, 80))
    scheme = dict(boots=(70, 50, 36), cuff=(164, 142, 108), pants=(76, 66, 56), pants_low=(76, 66, 56),
                  belt=(54, 38, 26), torso=(112, 80, 52), sleeve=(120, 122, 128), forearm=(90, 64, 42))
    return ch, scheme, dict(body=(2600, 800), hair=(650, 170))


def make_elder():
    ch = human.Character("Superhero_Male_FullBody.gltf", "T_Superhero_Male_Ligh.png")
    grey = (206, 206, 200)
    ch.add_hair("Hair_Long.gltf", grey)
    ch.add_hair("Hair_Beard.gltf", grey)
    eyes(ch, (34, 26, 22))
    world_part(ch, "spine_03", xform(cyl(0.22, 0.14, 0.13, 12), t=(0, 1.42, -0.03)), (150, 128, 96))
    world_part(ch, "pelvis", box(0.2, 0.86, -0.02, 0.27, 0.98, 0.08), (96, 70, 44))   # bolsa
    world_part(ch, "pelvis", xform(cyl(0.29, 0.2, 0.56, 12, caps=False), t=(0, 0.44, -0.03)), (112, 42, 34))  # saia do manto
    robe = (120, 46, 38)
    scheme = dict(boots=(60, 44, 32), cuff=robe, pants=robe, pants_low=robe, belt=(62, 44, 28),
                  torso=robe, sleeve=robe, forearm=(110, 42, 34))
    return ch, scheme, dict(body=(2000, 700), hair=(600, 160))


def make_draugr():
    ch = human.Character("Superhero_Male_FullBody.gltf", "T_Superhero_Male_Ligh.png")
    ch.add_hair("Hair_Long.gltf", (186, 186, 180))
    ch.add_hair("Hair_Beard.gltf", (160, 160, 152))
    eyes(ch, (140, 220, 255), tag="glow")
    iron = (92, 92, 98)
    world_part(ch, "Head", xform(cyl(0.128, 0.122, 0.06, 10), t=(0, 1.71, -0.02)), iron)
    world_part(ch, "Head", xform(cyl(0.122, 0.05, 0.13, 10), t=(0, 1.77, -0.02)), iron)
    world_part(ch, "Head", box(-0.012, 1.63, 0.09, 0.012, 1.74, 0.115), iron)    # protetor de nariz
    # machado na mao direita
    world_part(ch, "hand_r", box(-0.785, 1.43, -0.3, -0.755, 1.47, 0.65), (78, 58, 38))
    world_part(ch, "hand_r", plane_quad((-0.77, 1.47, 0.45), (-0.77, 1.47, 0.64), (-0.77, 1.68, 0.67), (-0.77, 1.66, 0.42)), (126, 126, 132))
    world_part(ch, "hand_r", plane_quad((-0.77, 1.47, 0.64), (-0.77, 1.47, 0.45), (-0.77, 1.66, 0.42), (-0.77, 1.68, 0.67)), (126, 126, 132))
    rag = (72, 66, 58)
    scheme = dict(boots=(50, 44, 38), cuff=(50, 44, 38), pants=(62, 58, 52), pants_low=(62, 58, 52),
                  belt=(46, 38, 30), torso=rag, sleeve=cadaver, forearm=cadaver, hand=cadaver,
                  neck=cadaver, head=cadaver)
    return ch, scheme, dict(body=(1700, 600), hair=(450, 120))


CLIPS = {
    "hero": dict(IDLE="Sword_Idle", WALK="Walk_Loop", RUN="Jog_Fwd_Loop", ATTACK="Sword_Attack",
                 DEATH="Death01", HIT="Hit_Chest", CAST="Spell_Simple_Shoot", SPRINT="Sprint_Loop", TALK="Sword_Idle"),
    "elder": dict(IDLE="Idle_Loop", WALK="Walk_Loop", RUN="Jog_Fwd_Loop", ATTACK="Punch_Cross",
                  DEATH="Death01", HIT="Hit_Chest", CAST="Spell_Simple_Shoot", SPRINT="Jog_Fwd_Loop", TALK="Idle_Talking_Loop"),
    "draugr": dict(IDLE="Sword_Idle", WALK="Walk_Loop", RUN="Jog_Fwd_Loop", ATTACK="Sword_Attack",
                   DEATH="Death01", HIT="Hit_Head", CAST="Punch_Cross", SPRINT="Sprint_Loop", TALK="Sword_Idle"),
}


# ---------------- reducao por grupo ----------------

def reduce_groups(pos, tris, cols, wb, ww, tags, budget, lod):
    groups = []
    for tg, tgt in (("body", budget["body"][lod]), ("hair", budget["hair"][lod])):
        sel = np.where(tags == tg)[0]
        if len(sel) == 0:
            continue
        t = tris[sel]
        used = np.unique(t)
        remap = -np.ones(len(pos), int); remap[used] = np.arange(len(used))
        p, t2, c, b, w = decimate.decimate(pos[used], remap[t], cols[sel], wb[used], ww[used], tgt)
        flags = np.full(len(t2), F_TWO if tg == "hair" else 0)
        groups.append((p, t2, c, b, w, flags))
    for tg, fl in (("gear", F_FLAT), ("eye", F_FLAT), ("glow", F_FLAT | F_EMIS)):
        if lod == 1 and tg == "eye":
            continue
        sel = np.where(tags == tg)[0]
        if len(sel) == 0:
            continue
        t = tris[sel]
        used = np.unique(t)
        remap = -np.ones(len(pos), int); remap[used] = np.arange(len(used))
        groups.append((pos[used], remap[t], cols[sel], wb[used], ww[used], np.full(len(sel), fl)))
    P, T, C, B, W, F = [], [], [], [], [], []
    off = 0
    for p, t, c, b, w, f in groups:
        P.append(p); T.append(t + off); C.append(c); B.append(b); W.append(w); F.append(f)
        off += len(p)
    return np.vstack(P), np.vstack(T), np.vstack(C), np.vstack(B), np.vstack(W), np.concatenate(F)


def vertex_normals(pos, tris, flags):
    n = np.zeros_like(pos)
    for t, f in zip(tris, flags):
        a, b, c = pos[t]
        fn = np.cross(b - a, c - a)
        for v in t:
            n[v] += fn
    ln = np.linalg.norm(n, axis=1, keepdims=True)
    return n / np.maximum(ln, 1e-9)


# ---------------- saida C ----------------

def ff(v):
    if abs(v) < 1e-6:
        return "0.0f"
    s = "%.5g" % v
    if "." not in s and "e" not in s:
        s += ".0"
    return s + "f"


def carr(name, ctype, vals, per_line=12):
    s = ["static const %s %s[%d] = {" % (ctype, name, len(vals))]
    for i in range(0, len(vals), per_line):
        s.append("    " + ", ".join(str(v) for v in vals[i:i + per_line]) + ",")
    s.append("};")
    return "\n".join(s)


def emit(cname, ch, scheme, budget, lib, preview=False):
    pos, tris, cols, wb, ww, tags = ch.arrays()
    cols = paint(ch, pos, tris, cols, wb, tags, scheme)
    out = []
    stats = []
    for lod in (0, 1):
        p, t, c, b, w, f = reduce_groups(pos, tris, cols, wb, ww, tags, budget, lod)
        nrm = vertex_normals(p, t, f)
        pre = "%s_l%d" % (cname, lod)
        out.append(carr(pre + "_pos", "float", [ff(x) for x in p.ravel()]))
        out.append(carr(pre + "_nrm", "signed char", [int(round(x * 127)) for x in nrm.ravel()], 24))
        out.append(carr(pre + "_wb", "unsigned char", list(b.ravel()), 24))
        out.append(carr(pre + "_ww", "unsigned char", [int(round(x * 255)) for x in w[:, 0]], 24))
        out.append(carr(pre + "_tri", "unsigned short", list(t.ravel()), 24))
        out.append(carr(pre + "_col", "unsigned char", [int(x) for x in c.ravel()], 24))
        out.append(carr(pre + "_flg", "unsigned char", [int(x) for x in f], 32))
        out.append("static const SkinMesh %s = { %d, %d, %s_pos, %s_nrm, %s_wb, %s_ww, %s_tri, %s_col, %s_flg };" %
                   ((pre, len(p), len(t)) + (pre,) * 7))
        stats.append((len(p), len(t)))
        if preview and lod == 0:
            import extract
            extract.preview(p, t, c, "prev/%s_dressed.png" % cname, views=((0, 0), (90, 0), (180, 0)))
            S = lib.skin_mats(ch, CLIPS[cname]["ATTACK"], 0.55)
            extract.preview(human.posed(p, b, w, S), t, c, "prev/%s_attack.png" % cname, views=((0, 0), (90, 0), (180, 0)))
            S = lib.skin_mats(ch, CLIPS[cname]["WALK"], 0.3)
            extract.preview(human.posed(p, b, w, S), t, c, "prev/%s_walk.png" % cname, views=((30, 0), (90, 0)))

    # clipes (compartilhados entre slots quando a animacao e a mesma)
    done = {}
    slot_ref = []
    frames = 0
    for slot in SLOTS:
        clip = CLIPS[cname][slot]
        loop = slot in LOOP
        key = (clip, loop)
        if key not in done:
            dur = lib.anims[clip][0]
            n = max(2, int(round(dur * FPS)))
            times = [i * dur / n for i in range(n)] if loop else [i * dur / (n - 1) for i in range(n)]
            mats = []
            for tm in times:
                S = lib.skin_mats(ch, clip, tm)
                mats.extend(S[:, :3, :4].ravel())
            nm = "%s_anim_%d" % (cname, len(done))
            out.append(carr(nm, "float", [ff(x) for x in mats], 12))
            fps = n / dur if loop else (n - 1) / dur
            done[key] = (nm, n, fps, loop)
            frames += n
        slot_ref.append(done[key])
    out.append("static const SkinClip %s_clips[%d] = {\n    %s\n};" % (
        cname, len(SLOTS), ",\n    ".join("{ %d, %s, %d, %s }" % (n, ff(fps), 1 if lp else 0, nm)
                                         for nm, n, fps, lp in slot_ref)))

    # ancoras: olhos, maos (posicao em pose de bind)
    def anchor(bone, p):
        return "{ %d, { %s, %s, %s } }" % (ch.jidx[bone], ff(p[0]), ff(p[1]), ff(p[2]))
    hl = ch.bone_world("hand_l")[:3, 3] + np.array([0.08, 0, 0.02])
    hr = ch.bone_world("hand_r")[:3, 3] + np.array([-0.08, 0, 0.02])
    out.append("static const SkinAnchor %s_anchors[5] = { %s, %s, %s, %s, %s };" % (
        cname, anchor("Head", (-0.032, 1.70, 0.08)), anchor("Head", (0.032, 1.70, 0.08)),
        anchor("hand_l", hl), anchor("hand_r", hr), anchor("Head", (0, 1.95, -0.02))))
    out.append("const SkinModel skin_%s = { %d, { &%s_l0, &%s_l1 }, %s_clips, %s_anchors };" % (
        cname, len(ch.joints), cname, cname, cname, cname))
    print(cname, "ossos", len(ch.joints), "lods", stats, "quadros", frames, file=sys.stderr)
    return "\n\n".join(out)


def main():
    outdir = sys.argv[1]
    preview = "--preview" in sys.argv
    lib = human.AnimLib()
    parts = ["/* GERADO por tools/build_humans.py a partir de Universal Base Characters e\n"
             "   Universal Animation Library (Quaternius, CC0). Nao editar a mao. */\n#include \"skin.h\"\n"]
    for cname, fn in (("hero", make_hero), ("elder", make_elder), ("draugr", make_draugr)):
        ch, scheme, budget = fn()
        parts.append("/* ---- %s ---- */" % cname)
        parts.append(emit(cname, ch, scheme, budget, lib, preview))
    open(outdir + "/skin_data.c", "w").write("\n\n".join(parts) + "\n")


if __name__ == "__main__":
    main()
