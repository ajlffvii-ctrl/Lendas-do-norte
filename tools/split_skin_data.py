#!/usr/bin/env python3
"""Divide src/skin_data.c (gerado por tools/build_humans.py, ~13 MB) em
arquivos menores (skin_data.c, skin_data_b.c, ...) para caber no limite de
envio do GitHub. As matrizes perdem o `static` e cada arquivo declara
`extern` o que usa dos outros.

Uso: python3 split_skin_data.py [dir_src]   (rodar depois de build_humans.py
e de build_ual2.py; build_ual2.py ja entende os arquivos divididos)
"""
import os
import re
import sys

MAX_BYTES = 3_000_000
NAMES = ["skin_data.c", "skin_data_b.c", "skin_data_c.c", "skin_data_d.c",
         "skin_data_e.c", "skin_data_f.c"]


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else "../src"
    path = os.path.join(src_dir, "skin_data.c")
    src = open(path).read()
    if "skin_data_b" in src:
        raise SystemExit("skin_data.c ja esta dividido")
    # cabecalho ate a primeira matriz
    m = re.search(r"^(?:/\* [^\n]* \*/\n)?(?:static )?const ", src, re.M)
    header, body = src[:m.start()], src[m.start():]
    # pedacos de nivel superior: comentario opcional + declaracao ate '};'
    chunks = re.findall(r"(?:/\*.*?\*/\n)?(?:static )?const .*?\n\};\n|"
                        r"(?:/\*.*?\*/\n)?(?:static )?const [^\n]*;\n",
                        body, re.S)
    if "".join(chunks).replace("\n\n", "\n") .strip() != body.replace("\n\n", "\n").strip():
        # confere que nada ficou de fora (ignorando linhas em branco)
        leftover = body
        for c in chunks:
            leftover = leftover.replace(c, "", 1)
        if leftover.strip():
            raise SystemExit("trecho nao reconhecido: %r" % leftover.strip()[:200])
    syms = {}   # nome -> (tipo, eh_matriz)
    fixed = []
    for c in chunks:
        c = re.sub(r"^static const ", "const ", c, flags=re.M)
        for d in re.finditer(r"^const ([\w ]+?) (\w+)(\[\d+\])? =", c, re.M):
            syms[d.group(2)] = (d.group(1), bool(d.group(3)))
        fixed.append(c)
    # reparte em arquivos de ate MAX_BYTES, na ordem
    bins, cur, size = [], [], len(header) + 4000
    for c in fixed:
        if cur and size + len(c) > MAX_BYTES:
            bins.append(cur)
            cur, size = [], 4000
        cur.append(c)
        size += len(c)
    if cur:
        bins.append(cur)
    if len(bins) > len(NAMES):
        raise SystemExit("arquivos demais: %d" % len(bins))
    for i, b in enumerate(bins):
        defined = set()
        for c in b:
            defined |= {d.group(1) for d in
                        re.finditer(r"^const [\w ]+? (\w+)(\[\d+\])? =", c, re.M)}
        decls = "".join("extern const %s %s%s;\n" % (t, n, "[]" if arr else "")
                        for n, (t, arr) in sorted(syms.items())
                        if n not in defined)
        ual2 = re.findall(r"extern const short ual2_\w+\[\];", header)
        head = header if i == 0 else (
            "/* GERADO: continuacao de skin_data.c (tools/split_skin_data.py). */\n"
            "#include \"skin.h\"\n\n"
            + "".join(d + "\n" for d in ual2))
        out = head + "\n" + decls + "\n" + "\n".join(b)
        with open(os.path.join(src_dir, NAMES[i]), "w") as f:
            f.write(out)
        print(NAMES[i], len(out), "bytes,", len(b), "declaracoes")


if __name__ == "__main__":
    main()
