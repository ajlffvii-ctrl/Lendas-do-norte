#!/usr/bin/env python3
"""Assa clipes do Universal Animation Library 2 (Quaternius, CC0) no formato
de skin do jogo e liga os clipes nas tabelas de src/skin_data.c e
src/wolf_data.c.

O UAL2 usa o mesmo esqueleto de 65 ossos dos Universal Base Characters
(mesma ordem de juntas), entao a matriz de pele G(t) @ inverseBind de cada
osso serve direto para heroi, Bjorn e draugr, sem redirecionar.

Uso:  python3 build_ual2.py <UAL2_Standard.glb> [dir_src]
Gera: src/ual2_data.c (matrizes assadas) e ajusta as tabelas *_clips
      (slots novos no fim da lista; ver SkinClipId em src/skin.h).
Rodar de novo e seguro: regenera ual2_data.c e reaplica as tabelas.
"""
import os
import re
import sys

import numpy as np

import gltf

FPS = 15.0

# nome no C -> (clipe no GLB, t0, t1 ou None = fim, loop)
CLIPS = {
    "ual2_sword_a":    ("Sword_Regular_A", 0.0, None, 0),
    "ual2_sword_b":    ("Sword_Regular_B", 0.0, None, 0),
    "ual2_sword_c":    ("Sword_Regular_C", 0.0, 0.95, 0),
    "ual2_sword_heavy": ("Sword_Heavy_Combo", 0.55, 1.95, 0),
    "ual2_block":      ("Sword_Block", 0.30, 1.20, 1),
    "ual2_hit":        ("Hit_Knockback", 0.0, None, 0),
    "ual2_hook":       ("Melee_Hook", 0.0, None, 0),
    "ual2_bash":       ("Shield_OneShot", 0.0, None, 0),
    "ual2_chest":      ("Chest_Open", 0.0, None, 0),
    "ual2_consume":    ("Consume", 0.0, None, 0),
    "ual2_farm":       ("Farm_Harvest", 0.0, None, 1),
    "ual2_water":      ("Farm_Watering", 0.0, None, 1),
    "ual2_chop":       ("TreeChopping_Loop", 0.0, None, 1),
    "ual2_fold":       ("Idle_FoldArms_Loop", 0.0, None, 1),
    "ual2_carry":      ("Walk_Carry_Loop", 0.0, None, 1),
    "ual2_yes":        ("Yes", 0.0, None, 0),
    "ual2_zidle":      ("Zombie_Idle_Loop", 0.0, None, 1),
    "ual2_zwalk":      ("Zombie_Walk_Fwd_Loop", 0.0, None, 1),
    "ual2_zscratch":   ("Zombie_Scratch", 0.0, 1.15, 0),
}

# indices dos slots (ordem de SkinClipId em src/skin.h)
SLOT = dict(IDLE=0, WALK=1, RUN=2, ATTACK=3, DEATH=4, HIT=5, CAST=6, SPRINT=7,
            TALK=8, ATTACK2=9, ATTACK3=10, JUMP=11, FALL=12, LAND=13, POWER=14,
            UIDLE=15, UATK1=16, UATK2=17, UATK3=18, UPOWER=19, SBACK=20,
            SLEFT=21, SRIGHT=22, SFWD=23, BLOCK=24, RIDLE=25, DRAW=26,
            SHEATHE=27, DRAW_S=28, SHEATHE_S=29, GREET=30, CHAT=31,
            BASH=32, CHEST=33, CONSUME=34, FARM=35, CHOP=36, FOLD=37,
            CARRY=38, YES=39, WATER=40)
NSLOTS = 41

# combate do heroi: clipes ORIGINAIS do jogo (orig_m_*/orig_f_* em
# ual2_data.c, restaurados do skin_data pre-UAL2 a pedido do Antonio);
# do pacote ficam so os de vila/interacao
HERO = dict(CHEST="ual2_chest",
            CONSUME="ual2_consume", FARM="ual2_farm", CHOP="ual2_chop",
            FOLD="ual2_fold", CARRY="ual2_carry", YES="ual2_yes",
            WATER="ual2_water")
# modelo -> {slot: clipe}; slot novo sem clipe = repete o IDLE do modelo
TABLES = {
    "hero_m_clips": HERO,
    "hero_f_clips": HERO,
    "elder_clips": dict(FOLD="ual2_fold", YES="ual2_yes"),
    "draugr_clips": dict(IDLE="ual2_zidle", WALK="ual2_zwalk", RUN="ual2_zwalk",
                         ATTACK="ual2_zscratch", ATTACK2="ual2_zscratch",
                         ATTACK3="ual2_zscratch", POWER="ual2_zscratch",
                         TALK="ual2_zidle", RIDLE="ual2_zidle"),
    "wolf_clips": {},
}


def bake(g, an, clip, t0, t1, loop, fps=FPS):
    dur, chans = an[clip]
    if t1 is None:
        t1 = dur
    span = t1 - t0
    n = max(2, int(round(span * fps)))
    sk = g.j["skins"][0]
    joints = sk["joints"]
    ibm = g.acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    vals = []
    for i in range(n):
        t = t0 + (i * span / n if loop else i * span / (n - 1))
        loc = {}
        for node in range(len(g.nodes)):
            tt, qq, ss = g.rest_trs(node)
            c = chans.get(node)
            if c:
                if "translation" in c:
                    tt = gltf.sample_channel(*c["translation"], t, "translation")
                if "rotation" in c:
                    qq = gltf.sample_channel(*c["rotation"], t, "rotation")
                if "scale" in c:
                    ss = gltf.sample_channel(*c["scale"], t, "scale")
            loc[node] = (np.asarray(tt, float), np.asarray(qq, float),
                         np.asarray(ss, float))
        G = g.globals(loc)
        mats = np.array([G[j] @ ibm[k] for k, j in enumerate(joints)])
        vals.extend(mats[:, :3, :4].ravel())
    q = [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0),
                           -32767, 32767))) for i, x in enumerate(vals)]
    fps = n / span if loop else (n - 1) / span
    return q, n, fps


def carr(name, q):
    lines = [", ".join(str(x) for x in q[i:i + 16]) for i in range(0, len(q), 16)]
    return "const short %s[%d] = {\n    %s\n};\n" % (name, len(q), ",\n    ".join(lines))


def patch_table(src, table, mapping, baked):
    """Reescreve a tabela *_clips: slots do mapping apontam para os clipes
    do UAL2; slots novos sem mapeamento repetem a entrada do IDLE."""
    m = re.search(r"(?:static )?const SkinClip %s\[(\d+)\] = \{\n(.*?)\n\};" % table,
                  src, re.S)
    if not m:
        raise SystemExit("tabela %s nao encontrada" % table)
    entries = re.findall(r"\{[^}]+\}", m.group(2))
    if len(entries) < 32:
        raise SystemExit("%s tem %d entradas" % (table, len(entries)))
    entries = entries[:32] + [entries[SLOT["IDLE"]]] * (NSLOTS - 32)
    for slot, clip in mapping.items():
        _, n, fps = baked[clip]
        entries[SLOT[slot]] = "{ %d, %.3ff, %d, %s }" % (n, fps, CLIPS[clip][3] if clip in CLIPS else 0, clip)
    body = ",\n    ".join(entries)
    new = "const SkinClip %s[%d] = {\n    %s\n};" % (table, NSLOTS, body)
    return src[:m.start()] + new + src[m.end():]


def main():
    glb = sys.argv[1]
    src_dir = sys.argv[2] if len(sys.argv) > 2 else "../src"
    g = gltf.GLTF(glb)
    an = g.animations()
    baked = {}
    out = ["/* GERADO por tools/build_ual2.py a partir do Universal Animation\n"
           "   Library 2 (Quaternius, CC0). Nao editar a mao. */\n"
           "#include \"skin.h\"\n"]
    FAST = {"ual2_sword_a", "ual2_sword_b", "ual2_sword_c",
            "ual2_sword_heavy", "ual2_hook"}
    for name, (clip, t0, t1, loop) in CLIPS.items():
        q, n, fps = bake(g, an, clip, t0, t1, loop,
                         30.0 if name in FAST else FPS)
        baked[name] = (q, n, fps)
        out.append("/* %s */\n%s" % (clip, carr(name, q)))
        print("%-18s %-22s %2d quadros  %.2fs" % (name, clip, n, n / fps))
    # recuperacao nativa do pacote: Sword_Regular_A_Rec/B_Rec logo depois
    # do golpe, voltando para a guarda do jeito que o animador fez
    for name, rec in (("ual2_sword_a", "Sword_Regular_A_Rec"),
                      ("ual2_sword_b", "Sword_Regular_B_Rec")):
        q, n, fps = baked[name]
        rq, rn, _ = bake(g, an, rec, 0.0, 0.50, 0, fps)
        q = q + rq[65 * 12:]          # pula o 1o quadro (repete a pose final)
        baked[name] = (q, n + rn - 1, fps)
        out = [o for o in out if not o.startswith(
            "/* Sword_Regular_%s */" % name[-1].upper())]
        out.append("/* %s + %s (recuperacao) */\n%s"
                   % (CLIPS[name][0], rec, carr(name, q)))
        print("%-18s + %s   %2d quadros" % (name, rec, n + rn - 1))
    # dedos fixos RELATIVOS a mao (pose da guarda): nos clipes do UAL2 os
    # dedos dobram de repente; congelar no espaco estica a pele (rastro)
    guard = None
    for fn in sorted(os.listdir(src_dir)):
        if fn.startswith("skin_data") and fn.endswith(".c"):
            txt = open(os.path.join(src_dir, fn)).read()
            mg = re.search(r"const short anim_0\[\d+\] = \{(.*?)\n\};", txt, re.S)
            if mg:
                guard = [int(x) for x in re.findall(r"-?\d+", mg.group(1))][:65 * 12]
                break
    if guard:
        names = [g.nodes[j]["name"] for j in g.j["skins"][0]["joints"]]

        def mat(q, b):
            v = np.array(q[b * 12:(b + 1) * 12], float)
            v = v * np.array([1 / 32767.0] * 3 + [1 / 8192.0] * 1 +
                             [1 / 32767.0] * 3 + [1 / 8192.0] +
                             [1 / 32767.0] * 3 + [1 / 8192.0])
            M = np.eye(4); M[:3, :] = v.reshape(3, 4); return M

        def quant(M):
            v = M[:3, :].ravel()
            return [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0),
                                      -32767, 32767))) for i, x in enumerate(v)]

        rel = {}
        for side in ("l", "r"):
            hand = names.index("hand_" + side)
            inv = np.linalg.inv(mat(guard, hand))
            for i, nm in enumerate(names):
                if nm.startswith(("index_", "thumb_")) and nm.endswith("_" + side):
                    rel[i] = (hand, inv @ mat(guard, i))
        for name in list(baked):
            q, n, fps = baked[name]
            for f in range(n):
                frame = q[f * 65 * 12:(f + 1) * 65 * 12]
                for b, (hand, r) in rel.items():
                    frame[b * 12:(b + 1) * 12] = quant(mat(frame, hand) @ r)
                q[f * 65 * 12:(f + 1) * 65 * 12] = frame
            baked[name] = (q, n, fps)
        out = [out[0]] + ["/* %s */\n%s" % (CLIPS[name][0], carr(name, baked[name][0]))
                          for name in CLIPS]
        print("dedos fixos relativos a mao em todos os clipes")
    # sacar/guardar novos: transicao suave (slerp) entre repouso (anim_25)
    # e guarda (anim_0); os clipes antigos esticavam o braco ate o quadril
    def pose_of(anim):
        for fn in sorted(os.listdir(src_dir)):
            if fn.startswith("skin_data") and fn.endswith(".c"):
                txt = open(os.path.join(src_dir, fn)).read()
                mg = re.search(r"const short %s\[\d+\] = \{(.*?)\n\};" % anim,
                               txt, re.S)
                if mg:
                    return [int(x) for x in re.findall(r"-?\d+", mg.group(1))][:65 * 12]
        return None

    def to_mat(q, b):
        v = np.array(q[b * 12:(b + 1) * 12], float)
        v = v * np.array([1 / 32767.0] * 3 + [1 / 8192.0] +
                         [1 / 32767.0] * 3 + [1 / 8192.0] +
                         [1 / 32767.0] * 3 + [1 / 8192.0])
        M = np.eye(4); M[:3, :] = v.reshape(3, 4); return M

    def to_q(M):
        v = M[:3, :].ravel()
        return [int(round(np.clip(x * (8192.0 if i % 4 == 3 else 32767.0),
                                  -32767, 32767))) for i, x in enumerate(v)]

    def mat_quat(M):
        R = M[:3, :3]; tr = np.trace(R)
        if tr > 0:
            s = np.sqrt(tr + 1) * 2
            return np.array([(R[2, 1] - R[1, 2]) / s, (R[0, 2] - R[2, 0]) / s,
                             (R[1, 0] - R[0, 1]) / s, 0.25 * s])
        i = int(np.argmax(np.diag(R))); j = (i + 1) % 3; k = (i + 2) % 3
        s = np.sqrt(1 + R[i, i] - R[j, j] - R[k, k]) * 2
        q = np.zeros(4); q[i] = 0.25 * s
        q[j] = (R[i, j] + R[j, i]) / s; q[k] = (R[i, k] + R[k, i]) / s
        q[3] = (R[k, j] - R[j, k]) / s
        return q

    def quat_mat(q):
        x, y, z, w = q
        return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])

    rest, guardp = pose_of("anim_25"), pose_of("anim_0")
    if rest and guardp:
        for name, a, b in (("ual2_draw", rest, guardp),
                           ("ual2_sheathe", guardp, rest)):
            frames = []
            N = 11
            for fi in range(N):
                u = fi / (N - 1); u = u * u * (3 - 2 * u)
                frame = []
                for bone in range(65):
                    Ma, Mb = to_mat(a, bone), to_mat(b, bone)
                    qa, qb = mat_quat(Ma), mat_quat(Mb)
                    d = float(qa @ qb)
                    if d < 0:
                        qb, d = -qb, -d
                    if d > 0.9995:
                        q = qa + (qb - qa) * u; q = q / np.linalg.norm(q)
                    else:
                        th = np.arccos(np.clip(d, -1, 1))
                        q = (qa * np.sin((1 - u) * th) + qb * np.sin(u * th)) / np.sin(th)
                    M = np.eye(4); M[:3, :3] = quat_mat(q)
                    M[:3, 3] = Ma[:3, 3] + (Mb[:3, 3] - Ma[:3, 3]) * u
                    frame += to_q(M)
                frames += frame
            baked[name] = (frames, N, 15.0)
            out.append("/* %s: repouso <-> guarda (slerp) */\n%s"
                       % (name, carr(name, frames)))
        print("sacar/guardar novos: repouso <-> guarda")
    # escudada: empurrao partindo da pose da defesa antiga (anim_24 em
    # ual2_data.c, restaurada do skin_data original): recua um pouco,
    # avanca o tronco e o braco do escudo e volta para a guarda
    prev = ""
    p24 = os.path.join(src_dir, "ual2_data.c")
    if os.path.exists(p24):
        prev = open(p24).read()
    m24 = re.search(r"const short anim_24\[\d+\] = \{(.*?)\n\};", prev, re.S)
    m56 = re.search(r"const short anim_56\[\d+\] = \{(.*?)\n\};", prev, re.S)
    if m24:
        base = [int(x) for x in re.findall(r"-?\d+", m24.group(1))][:65 * 12]
        names = [g.nodes[j]["name"] for j in g.j["skins"][0]["joints"]]
        push = [0.0, -0.03, -0.06, 0.10, 0.23, 0.25, 0.17, 0.07, 0.02, 0.0]
        q = []
        for pz in push:
            frame = list(base)
            for bi, nm in enumerate(names):
                if nm.startswith(("clavicle_l", "upperarm_l", "lowerarm_l",
                                  "hand_l", "index_l", "middle_l", "ring_l",
                                  "pinky_l", "thumb_l")):
                    k = 1.35
                elif nm.startswith(("spine", "neck", "Head", "clavicle_r",
                                    "upperarm_r", "lowerarm_r", "hand_r")):
                    k = 0.8
                elif nm == "pelvis":
                    k = 0.45
                else:
                    continue
                frame[bi * 12 + 11] += int(round(pz * k * 8192))
                frame[bi * 12 + 7] += int(round(-abs(pz) * 0.18 * k * 8192))
            q.extend(frame)
        baked["ual2_bash"] = (q, len(push), 15.0)
        out = [o for o in out if not o.startswith("/* Shield_OneShot */")]
        out.append("/* escudada composta da base da defesa */\n" +
                   carr("ual2_bash", q))
        print("ual2_bash          (base da defesa)      %2d quadros" % len(push))
    if m24:
        out.append("/* defesa antiga (ShieldBlock feito a mao), restaurada */\n"
                   "const short anim_24[%d] = {%s\n};\n"
                   % (len(re.findall(r"-?\d+", m24.group(1))), m24.group(1)))
    if m56:
        out.append("const short anim_56[%d] = {%s\n};\n"
                   % (len(re.findall(r"-?\d+", m56.group(1))), m56.group(1)))
    for mo in re.finditer(r"/\* orig_[mf]_\d+: clipe de combate original \*/\n"
                          r"const short orig_[mf]_\d+\[\d+\] = \{.*?\n\};\n",
                          prev, re.S):
        out.append(mo.group(0))
    with open(os.path.join(src_dir, "ual2_data.c"), "w") as f:
        f.write("\n".join(out))

    decls = "".join("extern const short %s[];\n" % n
                    for n in list(CLIPS) + ["ual2_bash", "ual2_draw", "ual2_sheathe"])
    import glob
    files = sorted(os.path.basename(p) for p in
                   glob.glob(os.path.join(src_dir, "skin_data*.c")))
    for fname in files + ["wolf_data.c"]:
        path = os.path.join(src_dir, fname)
        src = open(path).read()
        if "ual2_sword_a" not in src.split("static const", 1)[0]:
            src = src.replace('#include "skin.h"\n',
                              '#include "skin.h"\n\n/* clipes do UAL2 (tools/build_ual2.py) */\n'
                              + decls, 1)
        else:
            src = re.sub(r"(/\* clipes do UAL2[^*]*\*/\n)(?:extern const short \w+\[\];\n)+",
                         r"\g<1>" + decls, src, count=1)
        for table, mapping in TABLES.items():
            if re.search(r"(?<!extern )const SkinClip %s\[\d+\] =" % table, src):
                src = patch_table(src, table, mapping, baked)
        # remove matrizes anim_N que nenhum slot usa mais (clipes trocados)
        used = set()
        for other in files + ["wolf_data.c"]:
            used |= set(re.findall(r", (anim_\d+) \}",
                                   open(os.path.join(src_dir, other)).read()))
        def drop(m):
            return m.group(0) if m.group(1) in used else ""
        src = re.sub(r"/\* [^\n]* \*/\nstatic const short (anim_\d+)\[\d+\] = \{.*?\n\};\n",
                     drop, src, flags=re.S)
        open(path, "w").write(src)
        print("tabelas ajustadas em", fname)


if __name__ == "__main__":
    main()
