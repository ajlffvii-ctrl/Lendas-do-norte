#!/usr/bin/env python3
"""Animacao do arco para o heroi e os bandidos (mesmos modelos), feita aqui,
sem material de terceiros: PUXAR (ergue o arco, encaixa a flecha e puxa a
corda ate o canto da boca), MIRAR (segura, respirando) e SOLTAR (a mao da
corda escapa para tras, o braco do arco cede e o arco abaixa).

A pose e composta em cima do repouso (RIDLE) de cada modelo, direto nas
matrizes de pele (G @ inverseBind) ja assadas:
  - o quadril gira um pouco com os pes plantados, a coluna gira o resto
    (ombro esquerdo para o alvo) e a cabeca volta a olhar para a frente;
  - cada braco por IK de dois ossos (ombro-cotovelo-palma): a mao do arco
    vai da posicao de repouso ate a linha da flecha com o braco quase reto;
    a mao da corda vai do repouso ate junto do arco (encaixe) e dali ate a
    ancoragem; os cotovelos mudam de direcao conforme a fase;
  - a mao do arco gira no eixo do antebraco para o punho ficar de pe.
As fases mudam com curvas suaves (smoothstep). As posicoes das juntas na pose
de ligacao vem dos Universal Base Characters (Quaternius, CC0), os mesmos de
onde saiu o modelo do jogo.

Uso:  python3 build_bow.py [dir_src]
Gera: src/bow_data.c e acrescenta os slots CLIP_BOW_AIM (41), CLIP_BOW_SHOT
      (42) e CLIP_BOW_LOAD (43) em todas as tabelas *_clips (os outros
      modelos repetem o IDLE). Rodar de novo e seguro.
Obs.: build_ual2.py reescreve as tabelas com 41 slots; se for rodado de
      novo, rode este depois.
"""
import glob
import os
import re
import sys

if __name__ == "__main__" and os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "clip_data.c")):
    # formato antigo (matrizes): o jogo hoje usa src/clip_data.c; este script fica como registro de onde os clipes sairam
    sys.exit("As animacoes agora saem de tools/build_combat.py (dados em tools/clips_src.npz).")

import numpy as np

import gltf

UBC = "/home/claude/assets/ubc/Universal Base Characters[Standard]/Base Characters/Godot - UE/"
MODELS = {"m": ("hero_m_clips", UBC + "Superhero_Male_FullBody.gltf"),
          "f": ("hero_f_clips", UBC + "Superhero_Female_FullBody.gltf")}
RIDLE = 25
NSLOTS = 44
AIM_FRAMES = 10
LOAD_FRAMES = 13
SHOT_FRAMES = 13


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


def _lerp(a, b, t):
    return a + (b - a) * t


def _unit(v, fb):
    n = np.linalg.norm(v)
    return v / n if n > 1e-6 else fb


def smooth(a, b, t):
    x = np.clip((t - a) / (b - a), 0.0, 1.0)
    return x * x * (3 - 2 * x)


def compose(S0, names, J, sub, er=1.0, ed=1.0, rel=0.0, low=0.0):
    """Pose do arqueiro sobre a pose S0 (repouso). Fases (0..1):
    er  = erguer: braco do arco sobe e estende, mao da corda vai encaixar a flecha junto do arco;
    ed  = puxar: a mao da corda leva a corda ate o canto da boca, o tronco termina de virar;
    rel = soltar: a mao da corda escapa para tras e o braco do arco cede um pouco;
    low = abaixar: tudo volta para o repouso."""
    p = Pose(S0, names, J, sub)
    up = np.array([0.0, 1.0, 0.0])
    fwd = np.array([0.0, 0.0, 1.0])
    # tronco de lado (ombro esquerdo, +x, para o alvo, +z): o quadril gira um pouco com os pes plantados
    # (as coxas giram de volta), a coluna gira o resto e a cabeca volta a olhar para a frente
    tw = np.radians(-54.0) * (0.55 * er + 0.45 * ed) * (1.0 - 0.65 * low)
    pv = p.joint("pelvis")[:3]
    p.rotate("pelvis", rot_axis(up, tw * 0.25), pv)
    for n in ("thigh_l", "thigh_r"):
        p.rotate(n, rot_axis(up, -tw * 0.25), p.joint(n)[:3])
    for n in ("spine_01", "spine_02", "spine_03"):
        p.rotate(n, rot_axis(up, tw * 0.75 / 3), p.joint(n)[:3])
    for n in ("neck_01", "Head"):
        p.rotate(n, rot_axis(up, -tw * 0.46), p.joint(n)[:3])
    H = p.joint("Head")[:3]
    palm_r = J[p.b("hand_r")] + np.array([-0.08, 0.0, 0.02])
    palm_l = J[p.b("hand_l")] + np.array([0.08, 0.0, 0.02])
    # ponto de ancoragem (corda puxada): canto da boca, um pouco para o lado direito do rosto
    an = H + np.array([-0.09, 0.012, 0.045])
    # mao do arco: na linha da flecha que passa pela ancoragem, com o braco quase todo estendido
    LS = p.joint("upperarm_l")[:3]
    reach = (np.linalg.norm(J[p.b("lowerarm_l")] - J[p.b("upperarm_l")]) +
             np.linalg.norm(palm_l - J[p.b("lowerarm_l")])) * 0.975
    o = an - LS
    bq = 2 * np.dot(o, fwd); cq = np.dot(o, o) - reach * reach
    t = (-bq + np.sqrt(max(bq * bq - 4 * cq, 0.0))) / 2
    lt = an + fwd * t + np.array([0.0, -0.035, 0.0])
    nock = lt - fwd * 0.27                                   # corda em repouso, flecha encaixada
    # de onde as maos saem (repouso) e para onde os cotovelos apontam no repouso
    P0L = p.point("hand_l", palm_l)[:3]; P0R = p.point("hand_r", palm_r)[:3]

    def cur_pole(upper, lower, palm):
        S_ = p.joint(upper)[:3]; E_ = p.joint(lower)[:3]
        u = _unit(palm - S_, fwd)
        return _unit((E_ - S_) - np.dot(E_ - S_, u) * u, np.array([0.0, -1.0, 0.0]))
    cpL = cur_pole("upperarm_l", "lowerarm_l", P0L); cpR = cur_pole("upperarm_r", "lowerarm_r", P0R)
    LT = _lerp(P0L, lt, er) + rel * np.array([0.0, -0.035, 0.025])
    RT = _lerp(_lerp(P0R, nock, er), an, ed) + rel * np.array([-0.09, 0.03, -0.12])
    LT = _lerp(LT, P0L, low); RT = _lerp(RT, P0R, low)
    k = er * (1.0 - low)
    poleL = _unit(_lerp(cpL, np.array([0.6, -1.0, -0.2]), k), cpL)
    poleR = _unit(_lerp(_lerp(cpR, np.array([-1.0, -0.7, -0.1]), k), np.array([-1.0, 0.25, -0.9]), ed * (1.0 - low)), cpR)
    p.ik("upperarm_l", "lowerarm_l", "hand_l", palm_l, LT, poleL)
    p.ik("upperarm_r", "lowerarm_r", "hand_r", palm_r, RT, poleR)
    # punho do arco de pe: o eixo da empunhadura (z na pose de ligacao) fica vertical
    W = p.joint("hand_l")[:3]
    f = p.point("hand_l", palm_l)[:3] - p.joint("lowerarm_l")[:3]; f /= np.linalg.norm(f)
    g = p.S[p.b("hand_l")][:3, :3] @ np.array([0.0, 0.0, 1.0])
    gp = g - np.dot(g, f) * f; upp = up - np.dot(up, f) * f
    ang = np.arctan2(np.dot(np.cross(gp, upp), f), np.dot(gp, upp))
    p.rotate("hand_l", rot_axis(f, ang * k), W)
    return p.S, lt, an


def carr(name, q):
    lines = [", ".join(str(x) for x in q[i:i + 16]) for i in range(0, len(q), 16)]
    return "const short %s[%d] = {\n    %s\n};\n" % (name, len(q), ",\n    ".join(lines))


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else "../src"
    txt = read_arrays(src_dir)
    out = ["/* GERADO por tools/build_bow.py: animacao do arco (puxar, mirar e soltar) feita sobre o\n"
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
        for i in range(AIM_FRAMES):                      # segurando: respira junto com o repouso
            frames.append(compose(base[int(i * nf / AIM_FRAMES)], names, J, sub)[0])
        aim = from_mats(np.array(frames))
        # puxar (0,8 s): ergue o arco e encaixa a flecha (0 a 0,3 s), puxa ate a boca (0,28 a 0,62 s), assenta
        load = []
        for i in range(LOAD_FRAMES):
            t = 0.8 * i / (LOAD_FRAMES - 1)
            load.append(compose(base[0], names, J, sub, smooth(0.0, 0.3, t), smooth(0.28, 0.62, t))[0])
        load = from_mats(np.array(load))
        # soltar (0,8 s): a mao escapa para tras (0,07 s), segura o movimento e abaixa o arco (0,3 a 0,8 s)
        shot = []
        for i in range(SHOT_FRAMES):
            t = 0.8 * i / (SHOT_FRAMES - 1)
            shot.append(compose(base[0], names, J, sub, 1.0, 1.0, smooth(0.0, 0.07, t), smooth(0.3, 0.8, t))[0])
        shot = from_mats(np.array(shot))
        an, sn, ln = "bow_aim_" + key, "bow_shot_" + key, "bow_load_" + key
        out.append("/* mirar (%s) */\n%s" % (key, carr(an, aim)))
        out.append("/* soltar (%s) */\n%s" % (key, carr(sn, shot)))
        out.append("/* puxar (%s) */\n%s" % (key, carr(ln, load)))
        entries_new[table] = ["{ %d, %.3ff, 1, %s }" % (AIM_FRAMES, AIM_FRAMES / dur, an),
                              "{ %d, %.3ff, 0, %s }" % (SHOT_FRAMES, (SHOT_FRAMES - 1) / 0.8, sn),
                              "{ %d, %.3ff, 0, %s }" % (LOAD_FRAMES, (LOAD_FRAMES - 1) / 0.8, ln)]
        S, lt, nock = compose(base[0], names, J, sub)
        print("%s: corda %s  arco %s  (puxada %.2f m)" % (key, np.round(nock, 3), np.round(lt, 3),
                                                            np.linalg.norm(lt - nock)))
    open(os.path.join(src_dir, "bow_data.c"), "w").write("\n".join(out))

    decl = "/* poses do arco (tools/build_bow.py) */\n" + "".join(
        "extern const short %s[];\n" % n for n in ("bow_aim_m", "bow_shot_m", "bow_aim_f", "bow_shot_f",
                                                    "bow_load_m", "bow_load_f"))
    for fn, s in txt.items():
        changed = False
        for m in list(re.finditer(r"(?<!extern )((?:static )?const SkinClip (\w+_clips))\[(\d+)\] = \{\n(.*?)\n\};", s, re.S)):
            pass
        def fix(m):
            nonlocal changed
            head, table, body = m.group(1), m.group(2), m.group(4)
            ent = re.findall(r"\{[^}]+\}", body)[:41]
            ent += entries_new.get(table, [ent[0]] * 3)
            changed = True
            return "%s[%d] = {\n    %s\n};" % (head, NSLOTS, ",\n    ".join(ent))
        s2 = re.sub(r"(?<!extern )((?:static )?const SkinClip (\w+_clips))\[(\d+)\] = \{\n(.*?)\n\};", fix, s, flags=re.S)
        if changed:
            s2 = re.sub(r"/\* poses do arco \(tools/build_bow.py\) \*/\n(?:extern const short \w+\[\];\n)+", decl, s2)
            if "poses do arco (tools/build_bow.py)" not in s2:
                s2 = s2.replace('#include "skin.h"\n', '#include "skin.h"\n' + decl, 1)
            s2 = re.sub(r"extern const SkinClip (\w+_clips)\[\d+\];", r"extern const SkinClip \1[];", s2)
            open(os.path.join(src_dir, fn), "w").write(s2)
            print("tabelas com %d slots em %s" % (NSLOTS, fn))


if __name__ == "__main__":
    main()
