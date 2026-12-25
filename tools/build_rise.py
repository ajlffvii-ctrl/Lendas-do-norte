#!/usr/bin/env python3
"""Animacoes proprias dos mortos-vivos, sem material de terceiros:

  SUBIR (CLIP_RISE, 2,9 s): a mao direita rasga a terra, a esquerda vem atras, as duas se apoiam na beira da cova, a cabeca e o
    tronco saem, os bracos empurram, o pe esquerdo sobe, o direito se arrasta e ele fica de pe no repouso;
  MARRETADA (CLIP_SLAM, 1,6 s): golpe pesado do chefe: ergue os dois punhos acima da cabeca, segura um instante e desce com o
    corpo todo ate o chao (o impacto e em SLAM_HIT = 0,86 s, usado em game.c).

As poses sao compostas em cima do repouso do morto-vivo (ual2_zidle), direto nas matrizes de pele, com as ferramentas de
tools/build_bow.py (IK de dois ossos). A origem do personagem fica no nivel do chao: abaixo dele o corpo esta enterrado.

Uso:  python3 tools/build_rise.py [dir_src]      (rodar depois de build_bow.py, que reescreve as tabelas com 44 slots)
Gera: src/rise_data.c e os slots CLIP_RISE (44) e CLIP_SLAM (45) em todas as tabelas *_clips.
"""
import os
import re
import sys

if __name__ == "__main__" and os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "clip_data.c")):
    # formato antigo (matrizes): o jogo hoje usa src/clip_data.c; este script fica como registro de onde os clipes sairam
    sys.exit("As animacoes agora saem de tools/build_combat.py (dados em tools/clips_src.npz).")

import numpy as np

import build_bow as bb

NSLOTS = 46
FPS = 15.0
RISE_T, SLAM_T = 2.9, 1.6


def curva(keys):
    """valores (t, v) ligados por hermite monotono: sem passar do ponto entre duas chaves"""
    k = sorted(keys, key=lambda x: x[0])
    T = np.array([x[0] for x in k], float); Y = np.array([np.atleast_1d(x[1]) for x in k], float)
    d = np.diff(Y, axis=0) / np.diff(T)[:, None]
    m = np.zeros_like(Y)
    m[0], m[-1] = d[0], d[-1]
    for i in range(1, len(T) - 1):
        a, b = d[i - 1], d[i]
        m[i] = np.where(a * b <= 0, 0, 2 * a * b / np.where(np.abs(a + b) < 1e-9, 1, a + b))

    def f(t):
        t = np.clip(t, T[0], T[-1])
        i = min(int(np.searchsorted(T, t, side="right")) - 1, len(T) - 2)
        h = T[i + 1] - T[i]; s = (t - T[i]) / h
        y = (2 * s ** 3 - 3 * s ** 2 + 1) * Y[i] + (s ** 3 - 2 * s ** 2 + s) * h * m[i] + (-2 * s ** 3 + 3 * s ** 2) * Y[i + 1] + (s ** 3 - s ** 2) * h * m[i + 1]
        return y if len(y) > 1 else float(y[0])
    return f


def slerp_to(R0, R1, w):
    """rotacao que leva R0 a caminho de R1, na fracao w"""
    D = R1 @ R0.T
    c = np.clip((np.trace(D) - 1) / 2, -1, 1)
    a = np.arccos(c)
    if a < 1e-5 or w <= 0:
        return np.eye(3)
    ax = np.array([D[2, 1] - D[1, 2], D[0, 2] - D[2, 0], D[1, 0] - D[0, 1]])
    if np.linalg.norm(ax) < 1e-6:
        ax = np.array([0.0, 1.0, 0.0])
    return bb.rot_axis(ax, a * w)


class Corpo:
    def __init__(self, S0, names, J, sub):
        self.p = bb.Pose(S0, names, J, sub)
        self.S0, self.J = S0, J
        self.palm = {s: J[names.index("hand_" + s)] + np.array([0.09 * (1 if s == "l" else -1), -0.02, 0.0]) for s in "lr"}
        self.rest = bb.Pose(S0, names, J, sub)

    def mover(self, d):
        T = np.eye(4); T[:3, 3] = d
        for c in self.p.sub[self.p.b("pelvis")]:
            self.p.S[c] = T @ self.p.S[c]

    def tronco(self, lean, spine, head, twist=0.0, roll=0.0):
        p = self.p
        X, Y, Z = np.eye(3)
        pv = p.joint("pelvis")[:3]
        p.rotate("pelvis", bb.rot_axis(X, lean), pv)
        for n in ("spine_01", "spine_02", "spine_03"):
            p.rotate(n, bb.rot_axis(X, spine / 3) @ bb.rot_axis(Y, twist / 3 + 1e-9) @ bb.rot_axis(Z, roll / 3 + 1e-9), p.joint(n)[:3])
        for n in ("neck_01", "Head"):
            p.rotate(n, bb.rot_axis(X, head / 2 + 1e-9), p.joint(n)[:3])

    def braco(self, s, alvo, w, pole, flat, dedos=(0.0, 0.0, 1.0)):
        """mao s ate alvo com peso w (0 = onde a pose ja a deixa); flat = palma no chao, dedos nessa direcao"""
        p = self.p
        h = "hand_" + s
        atual = p.point(h, self.palm[s])[:3]
        t = atual + (np.asarray(alvo, float) - atual) * w
        if w > 0:
            sh = p.joint("upperarm_" + s)[:3]; el = p.joint("lowerarm_" + s)[:3]
            u = bb._unit(t - sh, np.array([0, 0, 1.0]))
            natural = bb._unit((el - sh) - np.dot(el - sh, u) * u, np.array([0, -1.0, 0]))
            p.ik("upperarm_" + s, "lowerarm_" + s, h, self.palm[s], t, bb._unit(natural * (1 - w) + np.asarray(pole, float) * w, natural))
        if flat > 0:
            f = np.asarray(dedos, float); f = f / np.linalg.norm(f)
            x = f if s == "l" else -f
            y = np.array([0, 1.0, 0]); y = y - np.dot(y, x) * x; y /= np.linalg.norm(y)
            R = np.stack([x, y, np.cross(x, y)], 1)
            cur = p.S[p.b(h)][:3, :3]
            p.rotate(h, slerp_to(cur, R, flat), p.joint(h)[:3])

    def perna(self, s, alvo, w, pole=(0.12, 0.7, 1.0)):
        """pe s ate alvo (posicao do tornozelo) com peso w; o pe fica como no repouso"""
        if w <= 0:
            return
        p = self.p
        f = "foot_" + s
        at = p.joint(f)[:3]
        t = at + (np.asarray(alvo, float) - at) * w
        pl = np.asarray(pole, float) * np.array([1 if s == "l" else -1, 1, 1])
        hp = p.joint("thigh_" + s)[:3]; kn = p.joint("calf_" + s)[:3]
        u = bb._unit(t - hp, np.array([0, -1.0, 0]))
        nat = bb._unit((kn - hp) - np.dot(kn - hp, u) * u, np.array([0, 0, 1.0]))
        p.ik("thigh_" + s, "calf_" + s, f, self.J[p.b(f)], t, bb._unit(nat * (1 - w) + pl / np.linalg.norm(pl) * w, nat))
        R = self.S0[p.b(f)][:3, :3]
        p.rotate(f, slerp_to(p.S[p.b(f)][:3, :3], R, w), p.joint(f)[:3])


def subir(S0, names, J, sub):
    dy = curva([(0, -1.78), (.35, -1.56), (.62, -1.42), (.90, -1.26), (1.25, -1.0), (1.62, -.62), (2.0, -.36), (2.4, -.13), (2.9, 0)])
    dz = curva([(0, .06), (.9, .02), (1.6, -.02), (2.1, .05), (2.9, 0)])
    lean = curva([(0, -.05), (.6, .05), (.95, .30), (1.3, .62), (1.65, .74), (2.0, .56), (2.45, .22), (2.9, 0)])
    spine = curva([(0, 0), (.62, -.15), (1.0, .10), (1.5, .22), (2.0, .18), (2.5, .05), (2.9, 0)])
    head = curva([(0, .35), (.55, .25), (.85, -.35), (1.25, -.75), (1.7, -.95), (2.1, -.65), (2.5, -.15), (2.9, 0)])
    twist = curva([(0, .35), (.45, .28), (.72, -.25), (.95, -.05), (1.35, .12), (1.7, -.10), (2.15, .16), (2.45, -.10), (2.65, .06), (2.9, 0)])
    roll = curva([(0, 0), (.6, .10), (.9, -.10), (1.4, .06), (2.0, -.05), (2.9, 0)])
    rh = curva([(0, (-.17, -.06, .10)), (.20, (-.18, .24, .12)), (.38, (-.21, .31, .18)), (.56, (-.31, .10, .33)), (.62, (-.33, .035, .34)), (1.85, (-.33, .035, .34)),
                (2.15, (-.24, .42, .26)), (2.5, (-.33, .60, .12)), (2.9, (-.36, .70, 0))])
    rw = curva([(0, 1), (1.95, 1), (2.6, 0), (2.9, 0)])
    rf = curva([(0, 0), (.45, 0), (.60, 1), (1.85, 1), (2.15, 0), (2.9, 0)])
    lh = curva([(0, (.18, -.5, .08)), (.50, (.18, -.16, .10)), (.68, (.20, .26, .15)), (.80, (.25, .28, .22)), (.94, (.33, .04, .33)), (1.0, (.34, .035, .33)), (1.95, (.34, .035, .33)),
                (2.3, (.36, .40, .24)), (2.9, (.37, .6, .15))])
    lw = curva([(0, 1), (2.0, 1), (2.65, 0), (2.9, 0)])
    lf = curva([(0, 0), (.82, 0), (.96, 1), (1.95, 1), (2.2, 0), (2.9, 0)])
    lp = curva([(0, 0), (1.28, 0), (1.72, 1), (2.9, 1)])                     # pe esquerdo sai primeiro
    rp = curva([(0, 0), (1.85, 0), (2.35, 1), (2.9, 1)])
    rest = bb.Pose(S0, names, J, sub)
    pe = {s: rest.joint("foot_" + s)[:3].copy() for s in "lr"}
    out = []
    n = int(round(RISE_T * FPS)) + 1
    for i in range(n):
        t = i / FPS
        c = Corpo(S0, names, J, sub)
        c.tronco(lean(t), spine(t), head(t), twist(t), roll(t))
        c.mover(np.array([0, dy(t), dz(t)]))
        alto = np.array([0, .10 * np.sin(np.pi * np.clip((t - 1.35) / .37, 0, 1)), 0])
        c.perna("l", pe["l"] + alto, lp(t))
        c.perna("r", pe["r"], rp(t), (0.10, 0.5, 1.0))
        c.braco("r", rh(t), rw(t), (-.8, .75, -.55), rf(t), (-.30, 0, 1))
        c.braco("l", lh(t), lw(t), (.8, .75, -.55), lf(t), (.30, 0, 1))
        out.append(c.p.S)
    return np.array(out)


def marretada(S0, names, J, sub):
    dy = curva([(0, 0), (.25, -.08), (.62, .10), (.74, .12), (.86, -.30), (1.12, -.32), (1.35, -.14), (1.6, 0)])
    dz = curva([(0, 0), (.62, -.05), (.74, -.04), (.86, .20), (1.12, .20), (1.6, 0)])
    lean = curva([(0, 0), (.25, .10), (.62, -.26), (.74, -.30), (.86, .80), (1.12, .84), (1.35, .45), (1.6, 0)])
    spine = curva([(0, 0), (.25, .10), (.62, -.45), (.74, -.50), (.86, .50), (1.12, .52), (1.6, 0)])
    head = curva([(0, 0), (.62, -.10), (.86, -.70), (1.12, -.80), (1.35, -.40), (1.6, 0)])
    h = curva([(0, (.30, .72, .30)), (.30, (.24, 1.05, .52)), (.62, (.13, 2.05, -.02)), (.74, (.12, 2.08, -.10)), (.80, (.12, 1.55, .62)), (.86, (.13, .16, .92)), (1.12, (.13, .13, .92)),
               (1.35, (.26, .45, .60)), (1.6, (.33, .66, .20))])
    w = curva([(0, 0), (.30, 1), (1.20, 1), (1.6, 0)])
    rest = bb.Pose(S0, names, J, sub)
    pe = {s: rest.joint("foot_" + s)[:3].copy() for s in "lr"}
    out = []
    n = int(round(SLAM_T * FPS)) + 1
    for i in range(n):
        t = i / FPS
        c = Corpo(S0, names, J, sub)
        c.tronco(lean(t), spine(t), head(t))
        c.mover(np.array([0, dy(t), dz(t)]))
        c.perna("l", pe["l"], 1.0 if 0 < t < SLAM_T else 0.0)
        c.perna("r", pe["r"], 1.0 if 0 < t < SLAM_T else 0.0, (0.10, 0.4, 1.0))
        for s, sg in (("r", -1), ("l", 1)):
            c.braco(s, h(t) * np.array([sg, 1, 1]), w(t), (sg * .9, .1 if t < .8 else .5, .35 if t < .8 else -.5), 0.0)
        out.append(c.p.S)
    return np.array(out)


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    names, J, sub = bb.skeleton(bb.MODELS["m"][1])
    txt = bb.read_arrays(src)
    S0 = bb.to_mats(bb.find_array(txt, "ual2_zidle"))[0]
    rise, slam = subir(S0, names, J, sub), marretada(S0, names, J, sub)
    out = ["/* GERADO por tools/build_rise.py: o morto-vivo sai da terra; o golpe pesado do chefe. Nao editar a mao. */\n#include \"skin.h\"\n",
           bb.carr("anim_rise", bb.from_mats(rise)), bb.carr("anim_slam", bb.from_mats(slam))]
    open(os.path.join(src, "rise_data.c"), "w").write("\n".join(out))
    novos = ["{ %d, %.3ff, 0, anim_rise }" % (len(rise), FPS), "{ %d, %.3ff, 0, anim_slam }" % (len(slam), FPS)]
    decl = "/* mortos-vivos (tools/build_rise.py) */\nextern const short anim_rise[], anim_slam[];\n"
    for fn, s in txt.items():
        if fn == "rise_data.c":
            continue

        def fix(m):
            ent = re.findall(r"\{[^}]+\}", m.group(3))[:44]
            ent += novos if m.group(2) == "draugr_clips" else [ent[0]] * 2
            return "%s[%d] = {\n    %s\n};" % (m.group(1), NSLOTS, ",\n    ".join(ent))
        s2 = re.sub(r"(?<!extern )((?:static )?const SkinClip (\w+_clips))\[\d+\] = \{\n(.*?)\n\};", fix, s, flags=re.S)
        if s2 != s:
            if "draugr_clips[%d] = {" % NSLOTS in s2 and "anim_rise[]" not in s2:
                s2 = s2.replace('#include "skin.h"\n', '#include "skin.h"\n' + decl, 1)
            open(os.path.join(src, fn), "w").write(s2)
            print("tabelas com %d slots em %s" % (NSLOTS, fn))
    print("subir: %d quadros, marretada: %d quadros" % (len(rise), len(slam)))


if __name__ == "__main__":
    main()
