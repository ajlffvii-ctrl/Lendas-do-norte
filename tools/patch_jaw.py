#!/usr/bin/env python3
"""Poe a mandibula nos personagens que falam (heroi/moradores e Bjorn) direto nos
src/skin_data*.c ja gerados, sem rodar build_humans.py de novo (os dados atuais
tambem tem as tabelas do UAL2 ligadas, que build_humans.py nao refaz).

- pesos: labio de baixo, queixo e barba passam a seguir o osso da mandibula
  (ball_leaf_l, osso folha sem pesos; o jogo gira ele junto com a cabeca);
- a parte "mouth" vira o interior da boca (fundo escuro, lingua e dentes) atras
  dos labios;
- SkinModel ganha o ponteiro <modelo>_jaw (eixo da mandibula e o osso), e o
  Bjorn passa a ter as 6 partes (cilios, palpebras e boca).

Uso: python3 patch_jaw.py [dir_src]     (rodar uma vez; recusa se ja aplicado)
"""
import glob
import os
import re
import sys

import numpy as np

import build_humans as bh
import human

ARR = re.compile(r"(?m)^(?:static )?const (unsigned char|signed char|float|unsigned short) (\w+)\[(\d+)\] = \{(.*?)\};", re.S)
MESH = re.compile(r"(?m)^(?:static )?const SkinMesh (\w+) = \{([^;]*)\};")

# modelo -> (corpo, partes que nao mexem: cilios, palpebras; parte da boca)
MODELS = {"hero_m": (bh.MALE, {5, 30}, 31), "hero_f": (bh.FEMALE, {5, 30}, 31), "elder": (bh.MALE, {3, 4}, 5)}


def fmt(ctype, name, vals, per_line):
    return bh.carr(name, ctype, vals, per_line).replace("static const", "const", 1)


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "../src"
    files = sorted(glob.glob(os.path.join(src, "skin_data*.c")))
    text = {f: open(f).read() for f in files}
    if any("_jaw[4]" in t for t in text.values()):
        sys.exit("ja aplicado")
    arrays, meshes = {}, {}
    for f, t in text.items():
        for mm in ARR.finditer(t):
            arrays[mm.group(2)] = (f, mm.group(1))
        for mm in MESH.finditer(t):
            meshes[mm.group(1)] = (f, [x.strip() for x in mm.group(2).split(",")])

    def get(name):
        f, ctype = arrays[name]
        mm = re.search(r"(?m)^(?:static )?const %s %s\[(\d+)\] = \{(.*?)\};" % (re.escape(ctype), name), text[f], re.S)
        v = [x for x in mm.group(2).replace("f", "").split(",") if x.strip()]
        return np.array([float(x) for x in v])

    def put(name, vals, per_line=24):
        f, ctype = arrays[name]
        mm = re.search(r"(?m)^(?:static )?const %s %s\[(\d+)\] = \{(.*?)\};" % (re.escape(ctype), name), text[f], re.S)
        new = fmt(ctype, name, vals, per_line)
        text[f] = text[f][:mm.start()] + new + text[f][mm.end():]

    chars = {}
    for cname, (body, still, mpart) in MODELS.items():
        key = id(body)
        if key not in chars:
            ch = human.Character(*body)
            bh.mouth(ch)
            chars[key] = ch
        ch = chars[key]
        ji = bh.jaw_info(ch)
        jb = ch.jidx[bh.JAW_BONE]
        f = [g for g, t in text.items() if re.search(r"(?:const )?SkinPart %s_parts\[" % cname, t)][0]
        mm = re.search(r"(?:const )?SkinPart %s_parts\[(\d+)\] = \{(.*?)\};" % cname, text[f], re.S)
        parts = re.findall(r"\{ \{ &(\w+), &(\w+) \} \}", mm.group(2))
        nmod = 0
        ndrop = [0]
        # ponta do pe esquerdo (59) -> ball_l (58): mesma matriz em todas as animacoes; o 59 vira a mandibula
        for k, (l0, l1) in enumerate(parts):
            if k == mpart:
                continue
            for mname in sorted({l0, l1}):
                fl = meshes[mname][1]
                for idx in (4, 14):                     # wb e awb (roupa presa na pele)
                    if idx < len(fl) and fl[idx] != "0" and fl[idx] in arrays:
                        v = get(fl[idx]).astype(int)
                        if (v == jb).any():
                            put(fl[idx], [ch.jidx["ball_l"] if x == jb else int(x) for x in v])
        for k, (l0, l1) in enumerate(parts):
            if k in still or k == mpart:
                continue
            for mname in sorted({l0, l1}):
                fl = meshes[mname][1]
                nv, nanc = int(fl[0]), int(fl[11])
                if nanc:
                    continue
                pos = get(fl[2]).reshape(-1, 3)
                wb = get(fl[4]).astype(int).reshape(-1, 2)
                w0 = get(fl[5]) / 255.0
                assert len(pos) == nv == len(wb)
                ww = np.c_[w0, 1.0 - w0]
                wb2, ww2 = bh.jaw_weights(ch, pos, wb, ww)
                if (wb2 != wb).any():
                    nmod += int((wb2 != wb).any(1).sum())
                    put(fl[4], [int(x) for x in wb2.ravel()])
                    put(fl[5], [int(round(x * 255)) for x in ww2[:, 0]])
                    # dentro da boca fechada a malha e continua (o lado de dentro dos labios de cima e de baixo
                    # se emendam la no fundo): esses triangulos virariam uma pele esticada na boca aberta.
                    # Ficam so os de fora; o vao mostra o interior da boca (parte "mouth")
                    tri = get(fl[6]).astype(int).reshape(-1, 3)
                    inner = np.array([(abs(q[0]) < ji["hw"] * 1.25 and abs(q[1] - ji["sy"]) < 0.008 and
                                       q[2] < ji["surf"](q[0], q[1])[2] - 0.006) for q in pos])
                    jw = np.where(wb2[:, 0] == jb, ww2[:, 0], 0) + np.where(wb2[:, 1] == jb, ww2[:, 1], 0)
                    tw = jw[tri]
                    drop = inner[tri].any(1) & (tw.max(1) - tw.min(1) > 0.5)
                    if drop.any():
                        keep = ~drop
                        ndrop[0] += int(drop.sum())
                        put(fl[6], [int(x) for x in tri[keep].ravel()])
                        for idx, per in ((7, 3), (8, 1), (9, 1), (10, 1)):
                            if fl[idx] != "0":
                                v = get(fl[idx]).astype(int).reshape(len(tri), per)
                                put(fl[idx], [int(x) for x in v[keep].ravel()])
                        fm, ff_ = meshes[mname]
                        ff_[1] = str(int(keep.sum()))
                        text[fm] = re.sub(r"(?m)^(const SkinMesh %s = \{ )(\d+), (\d+)," % mname,
                                          lambda m_: "%s%s, %d," % (m_.group(1), m_.group(2), int(keep.sum())), text[fm])
        # interior da boca
        pos, tris, cols, wb, ww, tags = ch.arrays()
        sel = np.where(tags == "mouth")[0]
        p, t, c, b, w = bh.subset(pos, tris, cols, wb, ww, sel)
        mname = parts[mpart][0]
        fl = meshes[mname][1]
        new = bh.mesh_c(mname, p, t, c, b, w, [1] * len(t)).replace("static const", "const")
        f = meshes[mname][0]
        names = [fl[i] for i in range(2, 9)]
        # tira as definicoes antigas (pos, nrm, wb, ww, tri, col, flg e a malha) e poe as novas no lugar da malha
        for nm in names:
            fa, ctype = arrays[nm]
            text[fa] = re.sub(r"(?m)^(?:static )?const %s %s\[(\d+)\] = \{(.*?)\};\n*" % (re.escape(ctype), nm), "", text[fa], flags=re.S)
        text[f] = re.sub(r"(?m)^(?:static )?const SkinMesh %s = \{[^;]*\};" % mname, lambda _: new, text[f])
        # modelo: eixo da mandibula
        pv = ji["pivot"]
        f = [g for g, t in text.items() if re.search(r"(?m)^const SkinModel skin_%s = " % cname, t)][0]

        def model(mm):
            fields = [x.strip() for x in mm.group(1).split(",")]
            if cname == "elder":
                fields[1] = str(len(parts))
            return "const float %s_jaw[4] = { %.5ff, %.5ff, %.5ff, %d };\nconst SkinModel skin_%s = { %s, %s_jaw };" % (
                cname, pv[0], pv[1], pv[2], jb, cname, ", ".join(fields), cname)
        text[f] = re.sub(r"(?m)^const SkinModel skin_%s = \{([^;]*)\};" % cname, model, text[f])
        print(cname, "vertices com mandibula:", nmod, "tris de dentro da boca tirados:", ndrop[0], "boca:", len(p), "vertices", len(t), "tris", file=sys.stderr)
    for f, t in text.items():
        open(f, "w").write(t)


if __name__ == "__main__":
    main()
