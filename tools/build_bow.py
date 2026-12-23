#!/usr/bin/env python3
"""Poses do arco para o heroi e os bandidos (mesmos modelos): MIRAR (arco
estendido, corda puxada ate o rosto) e SOLTAR (mao da corda recua).

Nao ha clipe de arco nos pacotes CC0 que usamos, entao a pose e composta
aqui em cima do repouso (RIDLE) de cada modelo, direto nas matrizes de pele
(G @ inverseBind) ja assadas:
  - o tronco gira ~55 graus (ombro esquerdo para o alvo), a cabeca volta
    a olhar para a frente;
  - cada braco por IK de dois ossos (ombro-cotovelo-palma) ate o alvo:
    palma direita junto do queixo, palma esquerda adiante na linha da
    flecha, com o braco quase reto;
  - a mao do arco gira no eixo do antebraco para o punho ficar de pe.
As posicoes das juntas na pose de ligacao vem dos Universal Base
Characters (Quaternius, CC0), os mesmos de onde saiu o modelo do jogo.

Uso:  python3 build_bow.py [dir_src]
Gera: src/bow_data.c e acrescenta os slots CLIP_BOW_AIM (41) e
      CLIP_BOW_SHOT (42) em todas as tabelas *_clips (os outros modelos
      repetem o IDLE). Rodar de novo e seguro.
Obs.: build_ual2.py reescreve as tabelas com 41 slots; se for rodado de
      novo, rode este depois.
"""
import glob
import os
import re
import sys

import numpy as np

import gltf

UBC = "/home/claude/assets/ubc/Universal Base Characters[Standard]/Base Characters/Godot - UE/"
MODELS = {"m": ("hero_m_clips", UBC + "Superhero_Male_FullBody.gltf"),
          "f": ("hero_f_clips", UBC + "Superhero_Female_FullBody.gltf")}
RIDLE = 25
NSLOTS = 43
AIM_FRAMES = 10


def read_arrays(src_dir):
    txt = {}
    for p in sorted(glob.glob(os.path.join(src_dir, "*.c"))):
        txt[os.path.basename(p)] = open(p).read()
    return txt


def find_array(txt, name):
    for fn, s in txt.items():
        m = re.search(r"(?:static )?const short %s\[(\d+)\] = \{(.*?)\n\};" % name, s, re.S)
        if m:
            return np.array([int(x) for x in re.findall(r"-?\d+", m.group(2))], float)
    raise SystemExit("matriz %s nao encontrada" % name)


def table_entries(txt, table):
    for fn, s in txt.items():
        m = re.search(r"(?<!extern )const SkinClip %s\[(\d+)\] = \{\n(.*?)\n\};" % table, s, re.S)
        if m:
            return fn, m, re.findall(r"\{[^}]+\}", m.group(2))
    raise SystemExit("tabela %s nao encontrada" % table)


def to_mats(q, nb=65):
    q = q.reshape(-1, nb, 3, 4).copy()
    q[..., :3] /= 32767.0
    q[..., 3] /= 8192.0
    n = q.shape[0]
    M = np.zeros((n, nb, 4, 4))
    M[:, :, :3, :] = q
    M[:, :, 3, 3] = 1.0
    return M


def from_mats(M):
    v = M[:, :, :3, :].copy()
    v[..., :3] *= 32767.0
    v[..., 3] *= 8192.0
    return [int(x) for x in np.clip(np.round(v), -32767, 32767).ravel()]


def skeleton(path):
    g = gltf.GLTF(path)
    sk = g.j["skins"][0]
    joints = sk["joints"]
    ibm = g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    names = [g.nodes[j]["name"] for j in joints]
    J = np.array([np.linalg.inv(ibm[k])[:3, 3] for k in range(len(joints))])
    parent = []
    for k, j in enumerate(joints):
        p = [i for i, nd in enumerate(g.nodes) if j in nd.get("children", [])]
        parent.append(joints.index(p[0]) if p and p[0] in joints else -1)
    kids = {k: [c for c in range(len(names)) if parent[c] == k] for k in range(len(names))}

    def sub(b):
        out = [b]
        for c in kids[b]:
            out += sub(c)
        return out
    return names, J, {k: sub(k) for k in range(len(names))}


def rot_axis(axis, ang):
    a = axis / np.linalg.norm(axis)
    x, y, z = a
    c, s = np.cos(ang), np.sin(ang)
    C = 1 - c
    return np.array([[c + x * x * C, x * y * C - z * s, x * z * C + y * s],
                     [y * x * C + z * s, c + y * y * C, y * z * C - x * s],
                     [z * x * C - y * s, z * y * C + x * s, c + z * z * C]])


def rot_between(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    v = np.cross(a, b); s = np.linalg.norm(v); c = np.dot(a, b)
    if s < 1e-8:
        return np.eye(3)
    return rot_axis(v, np.arctan2(s, c))


class Pose:
    def __init__(self, S, names, J, sub):
        self.S = S.copy(); self.names = names; self.J = J; self.sub = sub

    def b(self, n):
        return self.names.index(n)

    def joint(self, n):
        k = self.b(n)
        return self.S[k] @ np.r_[self.J[k], 1.0]

    def point(self, n, p):
        return self.S[self.b(n)] @ np.r_[p, 1.0]

    def rotate(self, n, R, pivot):
        T = np.eye(4); T[:3, :3] = R; T[:3, 3] = pivot[:3] - R @ pivot[:3]
        for c in self.sub[self.b(n)]:
            self.S[c] = T @ self.S[c]

    def ik(self, upper, lower, hand, palm, target, pole):
        Sj = self.joint(upper)[:3]; Ej = self.joint(lower)[:3]; P = self.point(hand, palm)[:3]
        a = np.linalg.norm(Ej - Sj); bb = np.linalg.norm(P - Ej)
        dv = target - Sj; dl = np.linalg.norm(dv); u = dv / dl
        d = np.clip(dl, abs(a - bb) + 1e-3, a + bb - 1e-4)
        ca = np.clip((a * a + d * d - bb * bb) / (2 * a * d), -1, 1)
        v = pole - np.dot(pole, u) * u; v /= np.linalg.norm(v)
        En = Sj + a * (ca * u + np.sqrt(1 - ca * ca) * v)
        self.rotate(upper, rot_between(Ej - Sj, En - Sj), Sj)
        Ej = self.joint(lower)[:3]; P = self.point(hand, palm)[:3]
        self.rotate(lower, rot_between(P - Ej, Sj + u * d - Ej), Ej)


def compose(S0, names, J, sub, release=0.0):
    p = Pose(S0, names, J, sub)
    up = np.array([0.0, 1.0, 0.0])
    # tronco de lado: ombro esquerdo (+x) para a frente (+z)
    tw = np.radians(-54.0)
    p.rotate("pelvis", rot_axis(up, tw * 0.18), p.joint("pelvis")[:3])
    for n in ("spine_01", "spine_02", "spine_03"):
        p.rotate(n, rot_axis(up, tw * 0.82 / 3), p.joint(n)[:3])
    for n in ("neck_01", "Head"):
        p.rotate(n, rot_axis(up, -tw * 0.46), p.joint(n)[:3])
    H = p.joint("Head")[:3]
    palm_r = J[p.b("hand_r")] + np.array([-0.08, 0.0, 0.02])
    palm_l = J[p.b("hand_l")] + np.array([0.08, 0.0, 0.02])
    fwd = np.array([0.0, 0.0, 1.0])
    rt = H + np.array([-0.085, 0.015, 0.07])                  # mao da corda junto do queixo
    rt = rt + release * np.array([-0.09, 0.03, -0.11])        # soltou: a mao recua para tras do rosto
    # mao do arco: na linha da flecha, com o braco quase todo estendido
    LS = p.joint("upperarm_l")[:3]
    reach = (np.linalg.norm(J[p.b("lowerarm_l")] - J[p.b("upperarm_l")]) +
             np.linalg.norm(palm_l - J[p.b("lowerarm_l")])) * 0.975
    nock = H + np.array([-0.085, 0.015, 0.07])
    o = nock - LS
    bq = 2 * np.dot(o, fwd); cq = np.dot(o, o) - reach * reach
    t = (-bq + np.sqrt(max(bq * bq - 4 * cq, 0.0))) / 2
    lt = nock + fwd * t + np.array([0.0, -0.035, 0.0])
    p.ik("upperarm_l", "lowerarm_l", "hand_l", palm_l, lt, np.array([0.6, -1.0, -0.2]))
    p.ik("upperarm_r", "lowerarm_r", "hand_r", palm_r, rt, np.array([-1.0, 0.25, -0.9]))
    # punho do arco de pe: o eixo da empunhadura (z na pose de ligacao) fica vertical
    W = p.joint("hand_l")[:3]
    f = p.point("hand_l", palm_l)[:3] - p.joint("lowerarm_l")[:3]; f /= np.linalg.norm(f)
    g = p.S[p.b("hand_l")][:3, :3] @ np.array([0.0, 0.0, 1.0])
    gp = g - np.dot(g, f) * f; upp = up - np.dot(up, f) * f
    ang = np.arctan2(np.dot(np.cross(gp, upp), f), np.dot(gp, upp))
    p.rotate("hand_l", rot_axis(f, ang), W)
    return p.S, lt, nock


def carr(name, q):
    lines = [", ".join(str(x) for x in q[i:i + 16]) for i in range(0, len(q), 16)]
    return "const short %s[%d] = {\n    %s\n};\n" % (name, len(q), ",\n    ".join(lines))


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else "../src"
    txt = read_arrays(src_dir)
    out = ["/* GERADO por tools/build_bow.py: poses do arco (mirar e soltar) compostas sobre o\n"
           "   repouso de cada modelo. Nao editar a mao. */\n#include \"skin.h\"\n"]
    entries_new = {}
    for key, (table, gl) in MODELS.items():
        names, J, sub = skeleton(gl)
        fn, m, ent = table_entries(txt, table)
        nf, fps, loop, arr = re.match(r"\{ *(\d+), *([\d.]+)f, *(\d+), *(\w+) *\}", ent[RIDLE]).groups()
        nf = int(nf); fps = float(fps)
        base = to_mats(find_array(txt, arr))[:nf]
        dur = nf / fps
        frames = []
        for i in range(AIM_FRAMES):
            S, lt, nock = compose(base[int(i * nf / AIM_FRAMES)], names, J, sub)
            frames.append(S)
        aim = from_mats(np.array(frames))
        rel = [0.0, 0.55, 0.9, 1.0, 1.0, 1.0]
        shot = from_mats(np.array([compose(base[0], names, J, sub, r)[0] for r in rel]))
        an, sn = "bow_aim_" + key, "bow_shot_" + key
        out.append("/* mirar (%s) */\n%s" % (key, carr(an, aim)))
        out.append("/* soltar (%s) */\n%s" % (key, carr(sn, shot)))
        entries_new[table] = ["{ %d, %.3ff, 1, %s }" % (AIM_FRAMES, AIM_FRAMES / dur, an),
                              "{ %d, 15.000f, 0, %s }" % (len(rel), sn)]
        S, lt, nock = compose(base[0], names, J, sub)
        print("%s: corda %s  arco %s  (puxada %.2f m)" % (key, np.round(nock, 3), np.round(lt, 3),
                                                            np.linalg.norm(lt - nock)))
    open(os.path.join(src_dir, "bow_data.c"), "w").write("\n".join(out))

    decl = "/* poses do arco (tools/build_bow.py) */\n" + "".join(
        "extern const short %s[];\n" % n for n in ("bow_aim_m", "bow_shot_m", "bow_aim_f", "bow_shot_f"))
    for fn, s in txt.items():
        changed = False
        for m in list(re.finditer(r"(?<!extern )((?:static )?const SkinClip (\w+_clips))\[(\d+)\] = \{\n(.*?)\n\};", s, re.S)):
            pass
        def fix(m):
            nonlocal changed
            head, table, body = m.group(1), m.group(2), m.group(4)
            ent = re.findall(r"\{[^}]+\}", body)[:41]
            ent += entries_new.get(table, [ent[0], ent[0]])
            changed = True
            return "%s[%d] = {\n    %s\n};" % (head, NSLOTS, ",\n    ".join(ent))
        s2 = re.sub(r"(?<!extern )((?:static )?const SkinClip (\w+_clips))\[(\d+)\] = \{\n(.*?)\n\};", fix, s, flags=re.S)
        if changed:
            if "poses do arco (tools/build_bow.py)" not in s2:
                s2 = s2.replace('#include "skin.h"\n', '#include "skin.h"\n' + decl, 1)
            s2 = re.sub(r"extern const SkinClip (\w+_clips)\[\d+\];", r"extern const SkinClip \1[];", s2)
            open(os.path.join(src_dir, fn), "w").write(s2)
            print("tabelas com %d slots em %s" % (NSLOTS, fn))


if __name__ == "__main__":
    main()
