"""Converte personagens FBX (Quaternius, CC0) em dados C para o motor do PS2.
Uso: python3 bake.py <saida_dir>"""
import sys
import numpy as np
import fbxscene, extract, decimate

R = "/home/claude/assets/rpg/RPG Characters - Nov 2020/"
FPS = 15.0
SLOTS = ["IDLE", "WALK", "RUN", "ATTACK", "DEATH", "HIT", "CAST"]


def texmap(ch):
    def f(mesh):
        for w in ["Sword", "Staff", "Bow", "Dagger", "Arrow"]:
            if w in mesh:
                return R + "Textures/%s_%s_Texture.png" % (ch, w)
        return R + "Textures/%s_Texture.png" % ch
    return f


def draugr_colors(cols):
    """Pele de cadaver azulada, panos gastos em cinza-marrom, couro escuro."""
    out = []
    for c in cols:
        r, g, b = [float(x) for x in c]
        lum = 0.3 * r + 0.59 * g + 0.11 * b
        skin = r > g > b and r - b > 35 and r > 110
        if skin:
            out.append(np.array([150, 168, 172]) * (0.75 + lum / 600.0))
        elif r > g + 25 and r > b + 25:            # tecido vermelho -> pano velho
            out.append(np.array([112, 102, 88]) * (0.7 + lum / 250.0))
        else:                                       # couro/metal -> cinza azulado
            v = 45.0 + lum * 1.1
            out.append(np.array([v * 0.92, v * 0.96, v * 1.02]))
    return np.clip(np.array(out), 0, 255)


CHARS = [
    # nome C, arquivo, altura alvo, LODs (tris), mapa de clipes, recolor
    dict(cname="hero", file="Warrior", height=1.8, lods=(1300, 450),
         clips=dict(IDLE="Idle_Weapon", WALK="Walk", RUN="Run_Weapon", ATTACK="Sword_Attack",
                    DEATH="Death", HIT="RecieveHit", CAST="Punch"), recolor=None),
    dict(cname="elder", file="Wizard", height=1.82, lods=(1000, 400),
         clips=dict(IDLE="Idle", WALK="Walk", RUN="Run", ATTACK="Staff_Attack",
                    DEATH="Death", HIT="RecieveHit", CAST="Spell1"), recolor=None),
    dict(cname="draugr", file="Rogue", height=1.78, lods=(850, 350),
         clips=dict(IDLE="Attacking_Idle", WALK="Walk", RUN="Run", ATTACK="Dagger_Attack",
                    DEATH="Death", HIT="RecieveHit", CAST="Punch"), recolor=draugr_colors),
]
LOOP = {"IDLE", "WALK", "RUN"}


def carr(name, ctype, vals, per_line=12, fmt="{}"):
    s = ["static const %s %s[%d] = {" % (ctype, name, len(vals))]
    for i in range(0, len(vals), per_line):
        s.append("    " + ", ".join(fmt.format(v) for v in vals[i:i + per_line]) + ",")
    s.append("};")
    return "\n".join(s)


def ff(v):
    if abs(v) < 1e-6:
        return "0.0f"
    s = "%.5g" % v
    if "." not in s and "e" not in s:
        s += ".0"
    return s + "f"


def bake_char(ch):
    sc = fbxscene.Scene(R + "FBX/%s.fbx" % ch["file"])
    d = extract.extract(sc, tex_for=texmap(ch["file"]))
    pos = d["pos"]
    k = ch["height"] / (pos[:, 1].max() - pos[:, 1].min())
    bones = d["bones"]
    inv_bind = [np.linalg.inv(sc.bind_global(b)) for b in bones]
    stacks = sc.anim_stacks()

    out = []
    meshes = []
    for li, tgt in enumerate(ch["lods"]):
        p, t, c, wb, ww = decimate.decimate(pos, d["tris"], d["cols"], d["wb"], d["ww"], tgt)
        if ch["recolor"]:
            c = ch["recolor"](c)
        p = p * k
        pre = "%s_l%d" % (ch["cname"], li)
        out.append(carr(pre + "_pos", "float", [ff(x) for x in p.ravel()]))
        out.append(carr(pre + "_wb", "unsigned char", list(wb.ravel()), 24))
        out.append(carr(pre + "_ww", "unsigned char", [int(round(x * 255)) for x in ww[:, 0]], 24))
        out.append(carr(pre + "_tri", "unsigned short", list(t.ravel()), 24))
        out.append(carr(pre + "_col", "unsigned char", [int(x) for x in c.ravel()], 24))
        out.append("static const SkinMesh %s = { %d, %d, %s_pos, %s_wb, %s_ww, %s_tri, %s_col };" %
                   (pre, len(p), len(t), pre, pre, pre, pre, pre))
        meshes.append((len(p), len(t)))

    clip_names = []
    total_frames = 0
    for slot in SLOTS:
        anim, dur = stacks[ch["clips"][slot]]
        loop = slot in LOOP
        n = max(2, int(round(dur * FPS)))
        times = [i * dur / n for i in range(n)] if loop else [i * dur / (n - 1) for i in range(n)]
        mats = []
        for tm in times:
            cache = {}
            for bi, b in enumerate(bones):
                S = sc.global_m(b, anim, tm, cache) @ inv_bind[bi]
                S = S.copy()
                S[:3, 3] *= k
                mats.extend(S[:3, :4].ravel())
        nm = "%s_clip_%s" % (ch["cname"], slot.lower())
        out.append(carr(nm, "float", [ff(x) for x in mats], 12))
        clip_names.append((nm, n, dur, loop))
        total_frames += n

    clips = ",\n    ".join("{ %d, %s, %d, %s }" % (n, ff(n / dur if lp else (n - 1) / dur), 1 if lp else 0, nm)
                           for nm, n, dur, lp in clip_names)
    out.append("static const SkinClip %s_clips[%d] = {\n    %s\n};" % (ch["cname"], len(clip_names), clips))

    # ancoras: cabeca (olhos) e maos, em pose de bind ja escalada
    names = [sc.name(b) for b in bones]

    def bone_of(nm):
        for i, n2 in enumerate(names):
            if n2 == nm:
                return i
        return 0
    head = bone_of("Head")
    hv = pos[(d["wb"][:, 0] == head)] * k
    if len(hv):
        lo, hi = hv.min(0), hv.max(0)
        eye_y = lo[1] + (hi[1] - lo[1]) * 0.42
        eye_z = hi[2] * 0.97
        eye_x = (hi[0] - lo[0]) * 0.17
    else:
        eye_y, eye_z, eye_x = 1.6, 0.1, 0.05
    hand_l = bone_of("Fist.L") if "Fist.L" in names else bone_of("Hand.L")
    hand_r = bone_of("Fist.R") if "Fist.R" in names else bone_of("Hand.R")
    hl = sc.bind_global(bones[hand_l])[:3, 3] * k
    hr = sc.bind_global(bones[hand_r])[:3, 3] * k
    anchors = [(head, -eye_x, eye_y, eye_z), (head, eye_x, eye_y, eye_z),
               (hand_l, hl[0], hl[1], hl[2]), (hand_r, hr[0], hr[1], hr[2])]
    out.append("static const SkinAnchor %s_anchors[4] = { %s };" % (
        ch["cname"], ", ".join("{ %d, { %s, %s, %s } }" % (b, ff(x), ff(y), ff(z)) for b, x, y, z in anchors)))

    out.append("const SkinModel skin_%s = { %d, { &%s_l0, &%s_l1 }, %s_clips, %s_anchors };" % (
        ch["cname"], len(bones), ch["cname"], ch["cname"], ch["cname"], ch["cname"]))
    print(ch["cname"], "ossos", len(bones), "lods", meshes, "quadros", total_frames,
          "altura escala", round(k, 5), file=sys.stderr)
    return "\n\n".join(out)


def main():
    outdir = sys.argv[1]
    parts = ["/* GERADO por tools/bake.py a partir dos personagens CC0 de Quaternius.\n"
             "   Nao editar a mao. */\n#include \"skin.h\"\n"]
    for ch in CHARS:
        parts.append("/* ---- %s (%s) ---- */" % (ch["cname"], ch["file"]))
        parts.append(bake_char(ch))
    open(outdir + "/skin_data.c", "w").write("\n\n".join(parts) + "\n")


if __name__ == "__main__":
    main()
