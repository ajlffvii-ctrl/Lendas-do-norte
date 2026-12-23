"""Gera src/bear_data.c: um urso feito a partir do lobo (src/wolf_data.c, Quaternius, CC0).

Usa o mesmo esqueleto e as mesmas animacoes do lobo (galope, mordida, morte...), com a malha
remodelada na pose de bind: cauda encolhida ate virar um toco, focinho curto, orelhas pequenas e
redondas, tronco largo e alto com corcova no ombro, patas grossas, e pelagem marrom.
No jogo o urso e desenhado 1,4x maior que o lobo.

uso: python3 tools/build_bear.py [pasta_src]
"""
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src")
    s = open(os.path.join(src, "wolf_data.c")).read()

    def arr(name, typ=float):
        m = re.search(r"static const [a-z ]+ %s\[\d+\]\s*=\s*\{(.*?)\};" % name, s, re.S)
        return np.array([typ(v.strip().rstrip("f")) for v in m.group(1).split(",") if v.strip()])

    pos = arr("wolf_l1_pos").reshape(-1, 3)
    wb = arr("wolf_l1_wb", int).reshape(-1, 2)
    ww = arr("wolf_l1_ww", int)
    tri = arr("wolf_l1_tri", int).reshape(-1, 3)
    colr = arr("wolf_l1_col", int).reshape(-1, 3)
    flg = arr("wolf_l1_flg", int)
    dom = np.where(ww >= 128, wb[:, 0], wb[:, 1])
    p = pos.copy()

    # centro de cada osso (media dos vertices dele)
    cen = {b: pos[dom == b].mean(0) for b in set(dom.tolist())}
    TAIL = set(range(30, 38))
    LEGS = set(range(16, 30)) | set(range(38, 46))
    HEAD = {7, 11, 15}
    for i in range(len(p)):
        b = int(dom[i])
        x, y, z = pos[i]
        if b in TAIL:                       # cauda: toco
            root = np.array([0.0, 0.70, -0.36])
            p[i] = root + (pos[i] - root) * 0.18
        elif b in HEAD:
            if z > 0.76:                    # focinho curto
                z = 0.76 + (z - 0.76) * 0.45
            x *= 1.28                       # cabeca mais larga
            if y > 0.93:                    # orelhas pequenas e redondas
                ex = 0.13 if x > 0 else -0.13
                x = ex * 1.28 + (x - ex * 1.28) * 0.55
                y = 0.93 + (y - 0.93) * 0.5
            p[i] = (x, y - 0.04, z - 0.03)
        elif b in LEGS:                     # patas grossas, acompanhando o tronco mais largo
            cx, cy, cz = cen[b]
            p[i] = (cx * 1.4 + (x - cx) * 1.5, y, cz + (z - cz) * 1.35)
        else:                               # tronco e pescoco: largo, alto, corcova no ombro
            yc = 0.62
            nx = x * 1.5
            ny = yc + (y - yc) * 1.28
            if y > yc:
                ny += 0.09 * np.exp(-((z - 0.28) / 0.16) ** 2)
            p[i] = (nx, ny, z)

    # normais pela malha nova (media das faces)
    n = np.zeros_like(p)
    for a, b, c in tri:
        f = np.cross(p[b] - p[a], p[c] - p[a])
        n[a] += f; n[b] += f; n[c] += f
    n /= np.maximum(np.linalg.norm(n, axis=1)[:, None], 1e-9)
    nrm = np.clip(np.round(n * 127), -127, 127).astype(int)

    # pelagem marrom (o lobo e cinza): escuro, pelo, barriga/focinho
    remap = {(38, 34, 32): (30, 22, 18), (114, 114, 110): (96, 64, 40), (162, 162, 154): (146, 108, 72)}
    colb = np.array([remap.get(tuple(c), tuple(c)) for c in colr.tolist()])

    def cflt(name, a, typ):
        flat = a.reshape(-1)
        out = ["static const %s %s[%d] = {" % (typ, name, len(flat))]
        for i in range(0, len(flat), 12):
            if typ == "float":
                out.append("    " + ", ".join("%.6ff" % v for v in flat[i:i + 12]) + ",")
            else:
                out.append("    " + ", ".join(str(int(v)) for v in flat[i:i + 12]) + ",")
        out.append("};")
        return out

    L = ["/* GERADO por tools/build_bear.py a partir do lobo (Quaternius, CC0): urso com o esqueleto",
         "   e as animacoes do lobo. Nao editar a mao. */", '#include "skin.h"', "",
         "extern const SkinClip wolf_clips[];", "extern const SkinAnchor wolf_anchors[];",
         "extern const unsigned char wolf_lower[];", ""]
    L += cflt("bear_pos", p, "float")
    L += cflt("bear_nrm", nrm, "signed char")
    L += cflt("bear_wb", wb, "unsigned char")
    L += cflt("bear_ww", ww, "unsigned char")
    L += cflt("bear_tri", tri, "unsigned short")
    L += cflt("bear_col", colb, "unsigned char")
    L += cflt("bear_flg", flg, "unsigned char")
    L.append("static const SkinMesh bear_l1 = { %d, %d, bear_pos, bear_nrm, bear_wb, bear_ww, bear_tri, bear_col, "
             "bear_flg, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };" % (len(p), len(tri)))
    L.append("static const SkinPart bear_parts[1] = { { { &bear_l1, &bear_l1 } } };")
    L.append("const SkinModel skin_bear = { 46, 1, bear_parts, wolf_clips, wolf_anchors, wolf_lower };")
    open(os.path.join(src, "bear_data.c"), "w").write("\n".join(L) + "\n")
    print("urso: %d vertices, %d triangulos" % (len(p), len(tri)))


if __name__ == "__main__":
    main()
