"""Traduz o microprograma da VU1 (src/vu1_draw.vsm) para uma funcao em C, para o simulador do PC rodar o de verdade (host/vu1_emu.c).
Cada par de instrucoes le os operandos antes de gravar; a instrucao depois de um desvio roda sempre. As latencias quem confere e tools/vu_sim.py.
uso: python3 tools/vu_c.py src/vu1_draw.vsm saida.h"""
import re
import sys

from vu_sim import FIELDS, parse, reg, splitop


def campos(d):
    return [k for k, c in enumerate(FIELDS) if c in d]


def cima(s):
    """(contas em temporarios, gravacoes)"""
    op, a = splitop(s)
    if op == "NOP":
        return [], []
    nome, d = (op.split(".") + ["xyzw"])[:2] if "." in op else (op, "xyzw")
    if nome == "clipw":
        f, w = reg(a[0])[1], reg(a[1])[1]
        return ["{ float w_ = fabsf(VF[%d][3]); int j_ = 0; for (k = 0; k < 3; k++) { if (VF[%d][k] > w_) j_ |= 1 << 2 * k; if (VF[%d][k] < -w_) j_ |= 2 << 2 * k; } ncf = (cf << 6 | j_) & 0xffffff; }" % (w, f, f)], ["cf = ncf;"]
    m = re.match(r"(ftoi|itof)(\d+)$", nome)
    if m:
        o, f = reg(a[0])[1], reg(a[1])[1]
        e = float(1 << int(m.group(2)))
        if m.group(1) == "itof":
            return ["u[%d] = (float)((int *)VF[%d])[%d] / %.1ff;" % (k, f, k, e) for k in campos(d)], ["VF[%d][%d] = u[%d];" % (o, k, k) for k in campos(d)]
        return ["ui[%d] = ftoi(VF[%d][%d] * %.1ff);" % (k, f, k, e) for k in campos(d)], ["((int *)VF[%d])[%d] = ui[%d];" % (o, k, k) for k in campos(d)]
    k_, bc = re.match(r"(madda|mula|adda|madd|mul|add|sub|max|mini)([xyzwq]?)$", nome).groups()
    f = reg(a[1])[1]
    t = reg(a[2])
    sai = []
    for k in campos(d):
        y = "q" if bc == "q" else "VF[%d][%d]" % (t[1], FIELDS.index(bc) if bc else k)
        x = "VF[%d][%d]" % (f, k)
        e = {"madda": "ACC[%d] + %s * %s" % (k, x, y), "madd": "ACC[%d] + %s * %s" % (k, x, y), "mula": "%s * %s" % (x, y), "mul": "%s * %s" % (x, y),
             "adda": "%s + %s" % (x, y), "add": "%s + %s" % (x, y), "sub": "%s - %s" % (x, y), "max": "%s > %s ? %s : %s" % (x, y, x, y), "mini": "%s < %s ? %s : %s" % (x, y, x, y)}[k_]
        sai.append("u[%d] = %s;" % (k, e))
    alvo = "ACC" if k_ in ("madda", "mula", "adda") else "VF[%d]" % reg(a[0])[1]
    return sai, ["%s[%d] = u[%d];" % (alvo, k, k) for k in campos(d)]


def baixo(s):
    """(contas, gravacoes, desvio)"""
    op, a = splitop(s)
    nome, d = (op.split(".") + [""])[:2] if "." in op else (op, "")

    def ende(x):
        m = re.match(r"(-?\w+)\(VI(\d+)\)", x)
        return "(%d + VI[%d]) & 1023" % (int(m.group(1), 0), int(m.group(2)))
    if nome == "NOP":
        return [], [], None
    if nome == "lq":
        r = reg(a[0])[1]
        return ["memcpy(l, M[%s], 16);" % ende(a[1])], ["VF[%d][%d] = l[%d];" % (r, k, k) for k in campos(d or "xyzw")], None
    if nome == "sq":
        r = reg(a[0])[1]
        return ["memcpy(l, VF[%d], 16); en = %s;" % (r, ende(a[1]))], ["((float *)M[en])[%d] = l[%d];" % (k, k) for k in campos(d or "xyzw")], None
    if nome == "ilw":
        return ["li = (int)(M[%s][%d] & 0xffff);" % (ende(a[1]), FIELDS.index(d))], ["VI[%d] = li;" % reg(a[0])[1]], None
    if nome == "isw":
        return ["li = VI[%d]; en = %s;" % (reg(a[0])[1], ende(a[1]))], ["M[en][%d] = (unsigned)li;" % k for k in campos(d)], None
    if nome in ("iaddiu", "isubiu"):
        return ["li = (VI[%d] %s %d) & 0xffff;" % (reg(a[1])[1], "+" if nome == "iaddiu" else "-", int(a[2], 0))], ["VI[%d] = li;" % reg(a[0])[1]], None
    if nome in ("iadd", "iand", "ior", "isub"):
        return ["li = (VI[%d] %s VI[%d]) & 0xffff;" % (reg(a[1])[1], {"iadd": "+", "isub": "-", "iand": "&", "ior": "|"}[nome], reg(a[2])[1])], ["VI[%d] = li;" % reg(a[0])[1]], None
    if nome == "mtir":
        r = reg(a[1])
        return ["li = ((int *)VF[%d])[%d] & 0xffff;" % (r[1], FIELDS.index(r[2]))], ["VI[%d] = li;" % reg(a[0])[1]], None
    if nome == "fcand":
        return ["li = (cf & %d) != 0;" % int(a[1], 0)], ["VI[%d] = li;" % reg(a[0])[1]], None
    if nome == "fcset":
        return [], ["cf = %d;" % int(a[0], 0)], None
    if nome == "div":
        x, y = reg(a[1]), reg(a[2])
        n = "1.0f" if x[1] == 0 else "VF[%d][%d]" % (x[1], FIELDS.index(x[2]))
        y = "VF[%d][%d]" % (y[1], FIELDS.index(y[2]))
        return ["lq = %s != 0.0f ? %s / %s : 3.4e38f;" % (y, n, y)], ["q = lq;"], None
    if nome == "xtop":
        return [], ["VI[%d] = vu_top;" % reg(a[0])[1]], None
    if nome == "xgkick":
        return ["li = VI[%d];" % reg(a[0])[1]], ["vu_xgkick(li, cic);"], None
    if nome in ("ibne", "ibeq"):
        return ["de = VI[%d] %s VI[%d];" % (reg(a[0])[1], "!=" if nome == "ibne" else "==", reg(a[1])[1])], [], a[2]
    if nome == "b":
        return ["de = 1;"], [], a[0]
    raise ValueError(s)


def par(up, lo):
    c1, g1 = cima(up)
    c2, g2, dv = baixo(lo)
    return " ".join(c1 + c2 + g1 + g2), dv


def main():
    prog, rot = parse(open(sys.argv[1]).read())
    alvo = {v: k for k, v in rot.items()}
    o = ["/* gerado por tools/vu_c.py a partir de %s */" % sys.argv[1], "#define VU_INSTRUCOES %d" % len(prog),
         "static long vu_roda(void)", "{", "    static float VF[32][4] = { { 0, 0, 0, 1 } }, ACC[4], q; static int VI[16], cf;",
         "    float u[4], l[4], lq; int ui[4], k, li, en, de, ncf; long cic = 0;", "    (void)u; (void)l; (void)lq; (void)ui; (void)k; (void)en; (void)ncf;"]
    i = 0
    while i < len(prog):
        up, lo, e = prog[i]
        if i in alvo:
            o.append("%s: ;" % alvo[i])
        t, dv = par(up, lo)
        if dv or e:
            t2, dv2 = par(prog[i + 1][0], prog[i + 1][1])
            assert not dv2
            o.append("    { %s cic += 2; { %s } %s }" % (t, t2, "if (de) goto %s;" % dv if dv else "return cic;"))
            assert i + 1 not in alvo
            i += 2
            continue
        if t:
            o.append("    { %s }" % t)
        o.append("    cic++;")
        i += 1
    o += ["    return cic;", "}"]
    open(sys.argv[2], "w").write("\n".join(o) + "\n")


if __name__ == "__main__":
    main()
