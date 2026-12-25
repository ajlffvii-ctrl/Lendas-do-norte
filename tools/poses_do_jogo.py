#!/usr/bin/env python3
"""Poses usadas para ajustar golas, pescocos e malhas leves, tiradas do proprio jogo -> tools/poses_gola.npz e tools/poses_corpo.npz.
Rodar depois de build_combat.py quando algum clipe de corpo mudar (e entao refazer build_cabecas.py, corta_pescocos.py e corta_cabecas.py).

Uso: python3 tools/poses_do_jogo.py"""
import glob
import os
import re
import subprocess
import tempfile

import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(AQUI)
OSSOS = (2, 3, 4, 5, 6, 7, 8, 31, 32)
GOLA = (('IDLE', 0), ('IDLE', 1.), ('WALK', .2), ('WALK', .6), ('RUN', .1), ('RUN', .4), ('SPRINT', .2), ('ATTACK', .2), ('ATTACK', .5), ('ATTACK2', .4), ('POWER', .5), ('POWER', .9),
        ('BLOCK', 0), ('BOW_AIM', .2), ('BOW_SHOT', .2), ('CHAT', 1.), ('CHAT', 2.), ('TALK', 1.), ('CAST', .4), ('HIT', .2), ('UIDLE', 0), ('UATK1', .3), ('SHBASH', .3), ('CONSUME', .8),
        ('GREET', 1.), ('CHOP', .6), ('FOLD', .6), ('CARRY', .3), ('FARM', .6), ('DG_IDLE', 0), ('DG1', .3), ('JUMP', .2), ('SLEFT', .3), ('SRIGHT', .3), ('ROLL', .3), ('SWDASH', .3),
        ('RIDLE', 0), ('BW_IDLE', 0), ('BW_RUN', .2), ('BW_DRAW', .25))
CORPO = (('IDLE', 0), ('RUN', .1), ('WALK', .2), ('RUN', .4), ('WALK', .6), ('CHAT', 1.))
MAIS = (('RIDLE', 0), ('SPRINT', .2), ('ATTACK', .3), ('POWER', .5), ('BLOCK', 0), ('CAST', .4), ('JUMP', .2), ('ROLL', .3), ('BOW_AIM', .2), ('BW_IDLE', 0), ('BW_DRAW', .25), ('GREET', 1.))      # so para conferir


def poses():
    """{(sexo, clipe): [(t, matrizes (65, 3, 4))]}"""
    d = tempfile.mkdtemp(prefix="poses_"); f = [os.path.join(d, n) for n in ("exe", "poses.bin", "poses.txt")]
    src = [p for p in glob.glob(os.path.join(RAIZ, "src/*.c")) if os.path.basename(p) not in ("main.c", "skin.c", "vu1.c", "platform_ps2.c", "audio_ps2.c", "save_ps2.c", "icon_data.c", "audsrv_irx.c")] + glob.glob(os.path.join(RAIZ, "host/*_host.c"))
    subprocess.run(["gcc", "-std=c99", "-O1", "-w", "-DHOST_BUILD", "-I" + os.path.join(RAIZ, "src"), "-I" + os.path.join(RAIZ, "host"), "-o", f[0], os.path.join(AQUI, "poses_do_jogo.c")] + src + ["-lm"], check=True)
    subprocess.run(f, check=True); M = np.fromfile(f[1], np.float32).reshape(-1, 65, 3, 4); inf = [l.split() for l in open(f[2])]
    for x in f:
        os.unlink(x)
    os.rmdir(d)
    t = re.sub(r"/\*.*?\*/", "", re.search(r"typedef enum \{ (CLIP_IDLE.*?)\} SkinClipId", open(os.path.join(RAIZ, "src/skin.h")).read(), re.S).group(1), flags=re.S); nomes = [n[5:] for n in re.findall(r"CLIP_\w+", t)]
    r = {}
    for m, (s, c, u) in zip(M, inf):
        r.setdefault(("mf"[int(s)], nomes[int(c)]), []).append((float(u), m))
    return r


def pega(P, x, clipe, t):
    return min(P[x, clipe], key=lambda q: abs(q[0] - t))[1]


def main():
    P = poses()
    for arq, lista, ossos in (("poses_gola.npz", GOLA, list(OSSOS)), ("poses_corpo.npz", CORPO, slice(None))):
        z = {x: np.stack([pega(P, x, *p)[ossos] for p in lista]).astype(np.float32) for x in "mf"}
        if arq == "poses_corpo.npz":
            z.update({x + "2": np.stack([pega(P, x, *p) for p in MAIS]).astype(np.float32) for x in "mf"})
        np.savez_compressed(os.path.join(AQUI, arq), nomes=np.array(["%s %.1f" % p for p in lista]), **({"ossos": np.array(OSSOS)} if ossos != slice(None) else {}), **z); print(arq, z["m"].shape)


if __name__ == "__main__":
    main()
