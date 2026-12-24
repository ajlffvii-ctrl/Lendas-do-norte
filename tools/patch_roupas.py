#!/usr/bin/env python3
"""Ajusta os dados dos personagens (src/skin_data*.c, ual2_data.c) para as roupas de tecido (tools/build_clothes.py):
  1. tira as partes que sairam do jogo: armaduras (couro, ferro, aco), corpos sob a armadura e a roupa antiga dos moradores;
     a vaga delas aponta para uma malha vazia. Quando houver armaduras novas, elas entram pelo mesmo caminho das roupas;
  2. o Bjorn passa a ser montado com o corpo do heroi (game.c, npc_init): sai o modelo skin_elder;
  3. as pontas dos dedos do corpo passam para a falange (o osso da ponta vira osso de junta: outfit_joints_*);
  4. apaga o que nada mais usa (malhas, animacoes).
Rodar uma vez, depois de build_humans.py + split_skin_data.py + build_ual2.py + patch_jaw.py + build_bow.py.
Uso: python3 patch_roupas.py [dir_src]"""
import glob
import os
import re
import sys

FORA = ("e1", "e2", "e10", "e20", "e22", "e23", "e24")          # HP_ARM_IRON, HP_ARM_STEEL, HP_COVER, HP_OF_P1, HP_OF_R, HP_BODY_IRON, HP_BODY_STEEL
VAZIA = "e21"
PONTA = {14: 13, 18: 17, 22: 21, 26: 25, 30: 29, 38: 37, 42: 41, 46: 45, 50: 49, 54: 53}
DEF = re.compile(r"^(?:static )?(?:const )?(?:unsigned |signed )?\w+ (\w+)(?:\[\d*\])*(?: __attribute__\(\(\w+(?:\(\d+\))?\)\))? = \{.*?\};\n", re.M | re.S)


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
    arqs = sorted(glob.glob(os.path.join(src, "skin_data*.c"))) + [os.path.join(src, "ual2_data.c")]
    T = {f: open(f).read() for f in arqs}
    antes = sum(map(len, T.values()))
    for f in T:
        t = T[f]
        # 1) vagas das partes tiradas
        for k in "mf":
            def troca(m):
                b = m.group(0)
                for p in FORA:
                    b = re.sub(r"\{ \{ &hero_%s_%s(?:_l0)?, &hero_%s_%s(?:_l1)? \} \}" % (k, p, k, p), "{ { &hero_%s_%s_l0, &hero_%s_%s_l1 } }" % (k, VAZIA, k, VAZIA), b)
                return b
            t = re.sub(r"^SkinPart hero_%s_parts\[32\] = \{.*?\};\n" % k, troca, t, flags=re.M | re.S)
            # juntas no modelo
            t = re.sub(r"^(const SkinModel skin_hero_%s = \{[^}]*hero_%s_jaw) \};" % (k, k),
                       r"extern const float outfit_joints_%s[24];\n\1, outfit_joints_%s };" % (k, k), t, flags=re.M)
        # 2) Bjorn
        t = re.sub(r"^const SkinModel skin_elder = \{[^}]*\};\n", "", t, flags=re.M)
        # 3) pontas dos dedos do corpo
        def dedos(m):
            v = [str(PONTA.get(int(x), int(x))) for x in m.group(2).replace("\n", " ").split(",") if x.strip()]
            return m.group(1) + "\n" + "".join("    " + ", ".join(v[i:i + 24]) + ",\n" for i in range(0, len(v), 24)) + m.group(3)
        t = re.sub(r"(const unsigned char hero_[mf]_p0_l[01]_wb\[\d+\] = \{)([^}]*)(\};)", dedos, t)
        T[f] = t
    # 4) o que ninguem usa: comeca pelo que o codigo cita e segue as referencias
    codigo = "\n".join(open(f).read() for f in glob.glob(os.path.join(src, "*.[ch]")) if f not in T)
    usados = set(re.findall(r"\b[A-Za-z_]\w*\b", codigo))
    defs = {}
    for f, t in T.items():
        for m in DEF.finditer(t):
            defs[m.group(1)] = (f, set(re.findall(r"\b[A-Za-z_]\w*\b", m.group(0))) - {m.group(1)})
    fila = [n for n in defs if n in usados]
    vivos = set(fila)
    while fila:
        for r in defs[fila.pop()][1]:
            if r in defs and r not in vivos:
                vivos.add(r); fila.append(r)
    mortos = set(defs) - vivos
    for f in T:
        t = DEF.sub(lambda m: "" if m.group(1) in mortos else m.group(0), T[f])
        t = re.sub(r"^extern (?:const )?(?:unsigned |signed )?\w+ (\w+)(?:\[\d*\])*;\n", lambda m: "" if m.group(1) in mortos or m.group(1) == "skin_elder" else m.group(0), t, flags=re.M)
        t = re.sub(r"\n{4,}", "\n\n", t)
        open(f, "w").write(t)
        T[f] = t
    print("%d definicoes, %d sem uso apagadas; texto %.1f -> %.1f MB" % (len(defs), len(mortos), antes / 1e6, sum(map(len, T.values())) / 1e6))
    print("apagadas:", " ".join(sorted({re.sub(r"_(pos|nrm|wb|ww|tri|col|flg|reg|mod|apos|anrm|awb|aww|att|attw|aoff|vcol)$", "", n) for n in mortos})))


if __name__ == "__main__":
    main()
