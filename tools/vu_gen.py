"""Gera src/vu1_draw.vsm: o microprograma da VU1 com os lacos de vertices escalonados.

Cada volta do laco processa um triangulo inteiro (3 vertices) com registradores proprios,
e um escalonador de lista junta as instrucoes de cima (FMAC) e de baixo (load/store/inteiros)
no mesmo ciclo, respeitando as latencias (FMAC e LQ 4, DIV 7+1, flags de recorte 4+1, ILW 4).
O resultado e conferido contra o programa antigo por tools/vu_check.py.

uso: python3 tools/vu_gen.py [saida.vsm]
"""
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FIELDS = "xyzw"


# ---------------------------------------------------------------- analise das instrucoes
def _regf(s):
    m = re.match(r"VF(\d+)([xyzw]*)$", s)
    if m:
        return "VF%d" % int(m.group(1)), m.group(2)
    m = re.match(r"VI(\d+)$", s)
    if m:
        return "VI%d" % int(m.group(1)), ""
    return s, ""


class Op:
    def __init__(self, pipe, text, mem_w=(), mem_r=()):
        self.pipe = pipe
        self.text = text
        self.reads, self.writes = set(), set()
        self.kind = ""
        self._analyse()
        self.writes |= set("M:" + m for m in mem_w)
        self.reads |= set("M:" + m for m in mem_r)

    def _analyse(self):
        t = self.text
        op, args = (t.split(None, 1) + [""])[:2]
        args = [a.strip() for a in re.split(r",(?![^(]*\))", args)] if args else []
        name, dest = (op.split(".") + [""])[:2] if "." in op else (op, "xyzw")
        self.name = name
        if self.pipe == "U":
            self.kind = "fmac"
            if name == "clipw":
                r, _ = _regf(args[0])
                self.reads |= {r + ".x", r + ".y", r + ".z"}
                r2, f2 = _regf(args[1])
                self.reads.add(r2 + "." + f2)
                self.reads.add("CF")
                self.writes.add("CF")
                self.kind = "clip"
                return
            if name.startswith(("ftoi", "itof")):
                d, _ = _regf(args[0])
                s, _ = _regf(args[1])
                for c in dest:
                    self.reads.add(s + "." + c)
                    self.writes.add(d + "." + c)
                return
            m = re.match(r"(madda|mula|adda|suba|madd|mul|add|sub|max|mini)([xyzwq]?)$", name)
            kind, bc = m.groups()
            dst = args[0]
            fs, _ = _regf(args[1])
            for c in dest:
                if fs != "VF0":
                    self.reads.add(fs + "." + c)
            if bc == "q":
                self.reads.add("Q")
            elif bc:
                ft, _ = _regf(args[2])
                if ft != "VF0":
                    self.reads.add(ft + "." + bc)
            else:
                ft, _ = _regf(args[2])
                for c in dest:
                    if ft != "VF0":
                        self.reads.add(ft + "." + c)
            if kind.startswith("madd"):
                for c in dest:
                    self.reads.add("ACC." + c)
            if dst == "ACC":
                for c in dest:
                    self.writes.add("ACC." + c)
                self.kind = "acc"
            else:
                d, _ = _regf(dst)
                for c in dest:
                    self.writes.add(d + "." + c)
            return
        # baixo
        if name == "lq":
            d, _ = _regf(args[0])
            for c in (dest if "." in op else "xyzw"):
                self.writes.add(d + "." + c)
            self.reads.add(_regf(re.search(r"\((VI\d+)\)", args[1]).group(1))[0])
            self.kind = "lq"
        elif name == "sq":
            s, _ = _regf(args[0])
            for c in (dest if "." in op else "xyzw"):
                self.reads.add(s + "." + c)
            self.reads.add(_regf(re.search(r"\((VI\d+)\)", args[1]).group(1))[0])
            self.kind = "sq"
        elif name == "ilw":
            self.writes.add(_regf(args[0])[0])
            self.reads.add(_regf(re.search(r"\((VI\d+)\)", args[1]).group(1))[0])
            self.kind = "ilw"
        elif name == "isw":
            self.reads.add(_regf(args[0])[0])
            self.reads.add(_regf(re.search(r"\((VI\d+)\)", args[1]).group(1))[0])
            self.kind = "sq"
        elif name in ("iaddiu", "isubiu"):
            self.writes.add(_regf(args[0])[0])
            self.reads.add(_regf(args[1])[0])
            self.kind = "int"
        elif name in ("iadd", "iand", "ior", "isub"):
            self.writes.add(_regf(args[0])[0])
            self.reads |= {_regf(args[1])[0], _regf(args[2])[0]}
            self.kind = "int"
        elif name == "mtir":
            self.writes.add(_regf(args[0])[0])
            r, f = _regf(args[1])
            self.reads.add(r + "." + f)
            self.kind = "int"
        elif name == "fcand":
            self.writes.add(_regf(args[0])[0])
            self.reads.add("CF")
            self.kind = "fcand"
        elif name == "div":
            for a in args[1:]:
                r, f = _regf(a)
                if r != "VF0":
                    self.reads.add(r + "." + f)
            self.writes.add("Q")
            self.kind = "div"
        elif name == "ibne":
            self.reads |= {_regf(args[0])[0], _regf(args[1])[0]}
            self.kind = "branch"
        else:
            raise ValueError(t)
        self.reads.discard("VI0")
        self.writes.discard("VI0")


def latency(p, res, c):
    """ciclos entre a emissao do produtor p e a do consumidor c que le res"""
    if res == "Q":
        return 8
    if res == "CF":
        return 5 if c.kind == "fcand" else 1
    if res.startswith("ACC"):
        return 1
    if res.startswith("M:"):
        return 1
    if p.kind in ("fmac", "acc", "lq", "clip"):
        return 4
    if p.kind == "ilw":
        return 4
    if c.kind == "branch":
        return 2
    return 1


def visible(op, res):
    """quando a escrita de op em res fica visivel"""
    if res == "Q":
        return 8
    if op.kind in ("fmac", "acc", "lq", "ilw", "clip"):
        return 1 if res.startswith("ACC") or res == "CF" else 4
    return 1


def schedule(ops, noise=0.0, rnd=None):
    n = len(ops)
    preds = [[] for _ in range(n)]     # (i, distancia minima)
    last_w, readers = {}, {}
    for j, o in enumerate(ops):
        for r in o.reads:
            if r in last_w:
                i = last_w[r]
                preds[j].append((i, latency(ops[i], r, o)))
        for r in o.writes:
            for k in readers.get(r, []):
                if k != j:
                    preds[j].append((k, 0))           # leitor antes (ou junto) da nova escrita
            if r in last_w:
                i = last_w[r]
                preds[j].append((i, max(1, visible(ops[i], r) - visible(o, r) + 1)))
        for r in o.reads:
            readers.setdefault(r, []).append(j)
        for r in o.writes:
            last_w[r] = j
            readers[r] = []
    # o desvio fica por ultimo
    for j, o in enumerate(ops):
        if o.kind == "branch":
            for i in range(n):
                if i != j:
                    preds[j].append((i, 0 if ops[i].pipe == "U" else 1))
    # prioridade: caminho mais longo ate o fim
    succ = [[] for _ in range(n)]
    for j in range(n):
        for i, d in preds[j]:
            succ[i].append((j, d))
    prio = [0] * n
    for i in reversed(range(n)):
        prio[i] = max([d + prio[j] for j, d in succ[i]] + [0]) + 1
    if noise:
        prio = [p + rnd.uniform(0.0, noise) for p in prio]
    t = [None] * n
    cyc = 0
    done = 0
    rows = []
    while done < n:
        row = {"U": None, "L": None}
        for pipe in ("U", "L"):
            best = None
            for j in range(n):
                if t[j] is not None or ops[j].pipe != pipe:
                    continue
                ok = True
                for i, d in preds[j]:
                    if t[i] is None or t[i] + d > cyc:
                        ok = False
                        break
                    if d == 0 and t[i] == cyc and ops[i].pipe == pipe:
                        ok = False
                        break
                if not ok:
                    continue
                if pipe == "L" and row["U"] is not None:
                    u = ops[row["U"]]
                    if u.writes & ops[j].writes:
                        continue
                if best is None or prio[j] > prio[best]:
                    best = j
            if best is not None:
                row[pipe] = best
                t[best] = cyc
                done += 1
        rows.append(row)
        cyc += 1
    return rows, t


def search(ops, tries=1500):
    """varias ordens com um pouco de sorteio nas prioridades (sempre as mesmas); fica a mais curta"""
    rnd = random.Random(1)
    best = schedule(ops)
    for _ in range(tries):
        r = schedule(ops, rnd.choice([3.0, 8.0, 15.0, 30.0, 60.0]), rnd)
        if len(r[0]) < len(best[0]):
            best = r
    return best


def emit(ops, rows):
    out = []
    for r in rows:
        u = ops[r["U"]].text if r["U"] is not None else "NOP"
        lo = ops[r["L"]].text if r["L"] is not None else "NOP"
        out.append("         %-34s %s" % (u, lo))
    return out


# ---------------------------------------------------------------- lacos
def compacto(U, P, C, T, K, L, i):
    """abre um vertice compacto (inteiros que o VIF espalhou nos 4 qwords): a posicao fica em unidades da malha (a matriz do lote ja tem
    a escala e a origem), a cor em 0..255 e u v em 1/4096"""
    U("itof0.xyz     %s,%s" % (P, P))
    U("itof0.xyzw    %s,%s" % (C, C))
    U("itof12.xy     %s,%s" % (T, T))


def tex_loop(comp=False):
    ops = []
    regs = [("VF10", "VF11", "VF12", "VF13", "VF18", "VF19"),
            ("VF20", "VF21", "VF22", "VF23", "VF24", "VF25"),
            ("VF26", "VF27", "VF28", "VF29", "VF30", "VF31")]
    U = lambda s, **k: ops.append(Op("U", s, **k))
    L = lambda s, **k: ops.append(Op("L", s, **k))
    for i, (P, C, T, V, K, R) in enumerate(regs):
        L("lq          %s,%d(VI04)" % (P, 4 * i))
        L("lq          %s,%d(VI04)" % (C, 4 * i + 2))
        L("lq          %s,%d(VI04)" % (T, 4 * i + 3))
        if comp:
            compacto(U, P, C, T, K, L, i)
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V)
        U("mul.xyz       %s,%s,VF04" % (K, V))
        U("add.xyz       %s,%s,VF05" % (K, K))
        U("mulz.w        %s,VF00,%sz" % (K, V))
        U("clipw.xyz     %sxyz,%sw" % (K, K))
        # tinta (noite, inimigo irritado): C += (tinta - C) * quantidade; K ja serviu ao recorte
        U("sub.xyz       %s,VF09,%s" % (K, C))
        U("mulw.xyz      %s,%s,VF09w" % (K, K))
        U("add.xyz       %s,%s,%s" % (C, C, K))
        # luz das fogueiras (qword 1 do vertice, zero sem luz): somada depois da tinta, para a noite nao apagar;
        # o EE ja limita a soma em 255
        L("lq.xyz      %s,%d(VI04)" % (K, 4 * i + 1))
        if comp:
            U("itof0.xyz     %s,%s" % (K, K))
        U("add.xyz       %s,%s,%s" % (C, C, K))
        L("div         Q,VF00w,%sz" % V)
        U("mul.xy        %s,%s,VF06" % (R, V))
        U("add.z         %s,VF00,VF07" % R)
        U("mulz.w        %s,VF06,%sz" % (R, V))
        U("addw.w        %s,%s,VF08w" % (R, R))
        U("maxx.w        %s,%s,VF00x" % (R, R))
        U("miniz.w       %s,%s,VF03z" % (R, R))
        U("mulq.xyz      %s,%s,Q" % (R, R))
        if comp:                                           # (u, v, 1) * q
            U("mulq.xy       %s,%s,Q" % (T, T))
            U("addq.z        %s,VF00,Q" % T)
        else:
            U("mulq.xyz      %s,%s,Q" % (T, T))
        U("add.xy        %s,%s,VF08" % (R, R))
        U("ftoi4.xyzw    %s,%s" % (R, R))
        U("ftoi0.xyzw    %s,%s" % (C, C))
        L("sq.xyz      %s,%d(VI05)" % (T, 3 * i))
        L("sq          %s,%d(VI05)" % (C, 3 * i + 1))
        L("sq          %s,%d(VI05)" % (R, 3 * i + 2), mem_w=("o%d" % i,))
    Rc = regs[2][5]
    L("fcand       VI01,262143")
    L("iadd        VI01,VI01,VI13")
    L("iand        VI01,VI01,VI14")
    L("mtir        VI12,%sw" % Rc)
    L("ior         VI12,VI12,VI01")
    L("isw.w       VI12,8(VI05)", mem_w=("o2",))
    L("iaddiu      VI04,VI04,12")
    L("iaddiu      VI05,VI05,9")
    L("isubiu      VI03,VI03,3")
    L("ibne        VI03,VI00,%s" % ("texLoopC" if comp else "texLoop"))
    return ops


def quad_loop(comp=False):
    """o mesmo laco para quadrilateros: 4 vertices por volta, em vez de 6, saindo como faixa de triangulos (1 0 2 3 do
    quadrilatero = triangulos 0 1 2 e 0 2 3). Os dois primeiros vertices nunca disparam desenho (ADC), o 3o e o 4o levam o
    recorte do seu triangulo. Cinco registradores por vertice (a posicao da o lugar ao resultado; luz e cor da neblina nao
    sao usadas aqui, entao VF01 e VF02 ficam livres)"""
    ops = []
    regs = [("VF01", "VF02", "VF10", "VF11", "VF12"), ("VF13", "VF18", "VF19", "VF20", "VF21"),
            ("VF22", "VF23", "VF24", "VF25", "VF26"), ("VF27", "VF28", "VF29", "VF30", "VF31")]
    U = lambda s, **k: ops.append(Op("U", s, **k))
    L = lambda s, **k: ops.append(Op("L", s, **k))
    for i, (P, C, T, V, K) in enumerate(regs):
        R = P
        L("lq          %s,%d(VI04)" % (P, 4 * i))
        L("lq          %s,%d(VI04)" % (C, 4 * i + 2))
        L("lq          %s,%d(VI04)" % (T, 4 * i + 3))
        if comp:
            compacto(U, P, C, T, K, L, i)
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V)
        U("mul.xyz       %s,%s,VF04" % (K, V))
        U("add.xyz       %s,%s,VF05" % (K, K))
        U("mulz.w        %s,VF00,%sz" % (K, V))
        U("clipw.xyz     %sxyz,%sw" % (K, K))
        U("sub.xyz       %s,VF09,%s" % (K, C))
        U("mulw.xyz      %s,%s,VF09w" % (K, K))
        U("add.xyz       %s,%s,%s" % (C, C, K))
        L("lq.xyz      %s,%d(VI04)" % (K, 4 * i + 1))
        if comp:
            U("itof0.xyz     %s,%s" % (K, K))
        U("add.xyz       %s,%s,%s" % (C, C, K))
        L("div         Q,VF00w,%sz" % V)
        U("mul.xy        %s,%s,VF06" % (R, V))
        U("add.z         %s,VF00,VF07" % R)
        U("mulz.w        %s,VF06,%sz" % (R, V))
        U("addw.w        %s,%s,VF08w" % (R, R))
        U("maxx.w        %s,%s,VF00x" % (R, R))
        U("miniz.w       %s,%s,VF03z" % (R, R))
        U("mulq.xyz      %s,%s,Q" % (R, R))
        if comp:                                           # (u, v, 1) * q
            U("mulq.xy       %s,%s,Q" % (T, T))
            U("addq.z        %s,VF00,Q" % T)
        else:
            U("mulq.xyz      %s,%s,Q" % (T, T))
        U("add.xy        %s,%s,VF08" % (R, R))
        U("ftoi4.xyzw    %s,%s" % (R, R))
        U("ftoi0.xyzw    %s,%s" % (C, C))
        L("sq.xyz      %s,%d(VI05)" % (T, 3 * i))
        L("sq          %s,%d(VI05)" % (C, 3 * i + 1))
        L("sq          %s,%d(VI05)" % (R, 3 * i + 2), mem_w=("o%d" % i,))
        if i < 2:                                          # ADC sempre
            v = ("VI07", "VI08")[i]
            L("mtir        %s,%sw" % (v, R))
            L("ior         %s,%s,VI14" % (v, v))
            L("isw.w       %s,%d(VI05)" % (v, 3 * i + 2), mem_w=("o%d" % i,))
    for i, mask, v in ((2, 0xffffc0, "VI09"), (3, 0x03ffff, "VI10")):      # recorte dos 3 primeiros e dos 3 ultimos
        L("fcand       VI01,%d" % mask)
        L("iadd        VI01,VI01,VI13")
        L("iand        VI01,VI01,VI14")
        L("mtir        %s,%sw" % (v, regs[i][0]))
        L("ior         %s,%s,VI01" % (v, v))
        L("isw.w       %s,%d(VI05)" % (v, 3 * i + 2), mem_w=("o%d" % i,))
    L("iaddiu      VI04,VI04,16")
    L("iaddiu      VI05,VI05,12")
    L("isubiu      VI03,VI03,4")
    L("ibne        VI03,VI00,%s" % ("quadLoopC" if comp else "quadLoop"))
    return ops


def comp_setup():
    """preparacao do lote compacto: tags da saida e a matriz do lote. O +6 traz (origem, escala) da malha e o qword 13 a posicao da
    camera (zero quando a matriz ja e a do modelo): colunas * escala e deslocamento = M * (origem - camera) + coluna 3"""
    ops = []
    U = lambda s, **k: ops.append(Op("U", s, **k))
    L = lambda s, **k: ops.append(Op("L", s, **k))
    for k, r in enumerate((10, 26, 27, 28, 29)):
        L("lq          VF%d,%d(VI02)" % (r, 1 + k))
    L("lq          VF18,6(VI02)")
    L("lq          VF19,13(VI00)")
    for k in range(4):
        L("lq          VF%d,%d(VI00)" % (14 + k, 9 + k))
    L("iaddiu      VI04,VI02,7")
    L("iadd        VI10,VI03,VI03")
    L("iadd        VI10,VI10,VI10")
    L("iadd        VI05,VI04,VI10")
    L("iaddiu      VI06,VI05,0")
    for k, r in enumerate((10, 26, 27, 28, 29)):
        L("sq          VF%d,%d(VI05)" % (r, k))
    L("iaddiu      VI05,VI05,5")
    L("iaddiu      VI13,VI00,0x7fff")
    L("iaddiu      VI14,VI13,1")
    L("iaddiu      VI12,VI00,6")
    U("sub.xyz       VF19,VF18,VF19")
    U("mulax         ACC,VF14,VF19x")
    U("madday        ACC,VF15,VF19y")
    U("maddaz        ACC,VF16,VF19z")
    U("maddw         VF17,VF17,VF00w")
    U("mulw          VF14,VF14,VF18w")
    U("mulw          VF15,VF15,VF18w")
    U("mulw          VF16,VF16,VF18w")
    return ops


def compacto_pers(U, P, N, C):
    """abre um vertice de personagem compacto (vu1_comp.h): posicao e peso em 1/32768 (as matrizes dos ossos ja vem na escala certa), normal
    e luz ambiente em 1/16 (a luz do lote foi multiplicada pelo que falta, CSK_LUZ no cabecalho) e a cor em 0..255"""
    U("itof15.xyzw   %s,%s" % (P, P))
    U("itof4.xyzw    %s,%s" % (N, N))
    U("itof0.xyzw    %s,%s" % (C, C))


def skin_loop(comp=False):
    ops = []
    regs = [("VF10", "VF11", "VF12", "VF13", "VF18", "VI07", "VI08"),
            ("VF19", "VF20", "VF21", "VF22", "VF23", "VI10", "VI11"),
            ("VF24", "VF25", "VF26", "VF27", "VF28", "VI12", "VI15")]
    U = lambda s, **k: ops.append(Op("U", s, **k))
    L = lambda s, **k: ops.append(Op("L", s, **k))
    for i, (P, N, C, V0, V1, B0, B1) in enumerate(regs):
        L("lq          %s,%d(VI04)" % (P, 4 * i))
        L("lq          %s,%d(VI04)" % (N, 4 * i + 1))
        L("lq          %s,%d(VI04)" % (C, 4 * i + 2))
        if comp:
            compacto_pers(U, P, N, C)
        L("ilw.x       %s,%d(VI04)" % (B0, 4 * i + 3))
        L("ilw.y       %s,%d(VI04)" % (B1, 4 * i + 3))
        for k in range(4):
            L("lq          VF%d,%d(%s)" % (14 + k, k, B0))
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V0)
        U("mulax         ACC,VF14,%sx" % N)
        U("madday        ACC,VF15,%sy" % N)
        U("maddz.xyz     %s,VF16,%sz" % (N, N))
        for k in range(4):
            L("lq          VF%d,%d(%s)" % (14 + k, k, B1))
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V1)
        U("sub.xyz       %s,%s,%s" % (P, V0, V1))      # peso0 * osso0 + (1 - peso0) * osso1
        U("mulw.xyz      %s,%s,%sw" % (P, P, P))
        U("add.xyz       %s,%s,%s" % (V0, V1, P))
        # luz: k = ambiente + kd * max(0, dot(normal, luz))
        U("mul.xyz       %s,%s,VF01" % (N, N))
        U("mulax.w       ACC,VF00,%sx" % N)
        U("madday.w      ACC,VF00,%sy" % N)
        U("maddz.w       %s,VF00,%sz" % (P, N))
        U("maxx.w        %s,%s,VF00x" % (P, P))
        U("mulw.w        %s,%s,VF01w" % (P, P))
        U("addw.w        %s,%s,%sw" % (P, P, N))
        U("mulw.xyz      %s,%s,%sw" % (C, C, P))
        # tinta
        U("sub.xyz       %s,VF09,%s" % (N, C))
        U("mulw.xyz      %s,%s,VF09w" % (N, N))
        U("add.xyz       %s,%s,%s" % (C, C, N))
        # neblina
        U("subx.z        %s,%s,VF03x" % (P, V0))
        U("muly.z        %s,%s,VF03y" % (P, P))
        U("maxx.z        %s,%s,VF00x" % (P, P))
        U("miniw.z       %s,%s,VF00w" % (P, P))
        U("sub.xyz       %s,VF02,%s" % (N, C))
        U("mulz.xyz      %s,%s,%sz" % (N, N, P))
        U("add.xyz       %s,%s,%s" % (C, C, N))
        U("maxx.xyz      %s,%s,VF00x" % (C, C))
        U("miniz.xyz     %s,%s,VF03z" % (C, C))
        # recorte e projecao
        U("mul.xyz       %s,%s,VF04" % (V1, V0))
        U("add.xyz       %s,%s,VF05" % (V1, V1))
        U("mulz.w        %s,VF00,%sz" % (V1, V0))
        U("clipw.xyz     %sxyz,%sw" % (V1, V1))
        L("div         Q,VF00w,%sz" % V0)
        U("mul.xy        %s,%s,VF06" % (V1, V0))
        U("add.z         %s,VF00,VF07" % V1)
        U("mulq.xyz      %s,%s,Q" % (V1, V1))
        U("add.xy        %s,%s,VF08" % (V1, V1))
        U("ftoi4.xy      %s,%s" % (V1, V1))
        U("ftoi0.z       %s,%s" % (V1, V1))
        U("ftoi0.xyzw    %s,%s" % (C, C))
        L("sq          %s,%d(VI05)" % (C, 2 * i))
        L("sq.xyz      %s,%d(VI05)" % (V1, 2 * i + 1))
        if i < 2:
            L("isw.w       VI00,%d(VI05)" % (2 * i + 1))
    L("fcand       VI01,262143")
    L("iaddiu      VI01,VI01,0x7fff")
    L("isw.w       VI01,5(VI05)")
    L("iaddiu      VI04,VI04,12")
    L("iaddiu      VI05,VI05,6")
    L("isubiu      VI03,VI03,3")
    L("ibne        VI03,VI00,%s" % ("vertexLoopC" if comp else "vertexLoop"))
    return ops


def skin_tex_loop(uv=False, comp=False):
    """skinning + luz como o laco comum, mas com textura; a neblina e do GS (F no XYZF2), a cor do vertice
    fica sem neblina.
    uv=False: reflexo (matcap): s,t vem da normal ja girada para a camera; VF29 = (0.5, -0.5, 0.5, -) vem do
              cabecalho do lote.
    uv=True:  textura propria (roupas): s,t gravados no vertice, 4o qword = (u, v, osso0, osso1)."""
    ops = []
    regs = [("VF10", "VF11", "VF12", "VF13", "VF18", "VI07", "VI08"),
            ("VF19", "VF20", "VF21", "VF22", "VF23", "VI10", "VI11"),
            ("VF24", "VF25", "VF26", "VF27", "VF28", "VI12", "VI15")]
    U = lambda s, **k: ops.append(Op("U", s, **k))
    L = lambda s, **k: ops.append(Op("L", s, **k))
    for i, (P, N, C, V0, V1, B0, B1) in enumerate(regs):
        L("lq          %s,%d(VI04)" % (P, 4 * i))
        L("lq          %s,%d(VI04)" % (N, 4 * i + 1))
        L("lq          %s,%d(VI04)" % (C, 4 * i + 2))
        if comp:
            compacto_pers(U, P, N, C)
        L("ilw.%s       %s,%d(VI04)" % ("z" if uv else "x", B0, 4 * i + 3))
        L("ilw.%s       %s,%d(VI04)" % ("w" if uv else "y", B1, 4 * i + 3))
        for k in range(4):
            L("lq          VF%d,%d(%s)" % (14 + k, k, B0))
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V0)
        U("mulax         ACC,VF14,%sx" % N)
        U("madday        ACC,VF15,%sy" % N)
        U("maddz.xyz     %s,VF16,%sz" % (N, N))
        for k in range(4):
            L("lq          VF%d,%d(%s)" % (14 + k, k, B1))
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V1)
        U("sub.xyz       %s,%s,%s" % (P, V0, V1))
        U("mulw.xyz      %s,%s,%sw" % (P, P, P))
        U("add.xyz       %s,%s,%s" % (V0, V1, P))
        if uv:      # u, v do vertice, q = 1
            L("lq.xy       %s,%d(VI04)" % (P, 4 * i + 3))
            if comp:
                U("itof15.xy     %s,%s" % (P, P))
        else:       # reflexo: s = 0.5 + 0.5 nx, t = 0.5 - 0.5 ny, q = 1 (antes da luz mexer na normal)
            U("mul.xy        %s,%s,VF29" % (P, N))
            U("addz.xy       %s,%s,VF29z" % (P, P))
        U("addw.z        %s,VF00,VF00w" % P)
        # luz: k = ambiente + kd * max(0, dot(normal, luz))
        U("mul.xyz       %s,%s,VF01" % (N, N))
        U("mulax.w       ACC,VF00,%sx" % N)
        U("madday.w      ACC,VF00,%sy" % N)
        U("maddz.w       %s,VF00,%sz" % (P, N))
        U("maxx.w        %s,%s,VF00x" % (P, P))
        U("mulw.w        %s,%s,VF01w" % (P, P))
        U("addw.w        %s,%s,%sw" % (P, P, N))
        U("mulw.xyz      %s,%s,%sw" % (C, C, P))
        # tinta
        U("sub.xyz       %s,VF09,%s" % (N, C))
        U("mulw.xyz      %s,%s,VF09w" % (N, N))
        U("add.xyz       %s,%s,%s" % (C, C, N))
        U("maxx.xyz      %s,%s,VF00x" % (C, C))
        U("miniz.xyz     %s,%s,VF03z" % (C, C))
        # recorte, projecao e neblina do GS
        U("mul.xyz       %s,%s,VF04" % (V1, V0))
        U("add.xyz       %s,%s,VF05" % (V1, V1))
        U("mulz.w        %s,VF00,%sz" % (V1, V0))
        U("clipw.xyz     %sxyz,%sw" % (V1, V1))
        L("div         Q,VF00w,%sz" % V0)
        U("mul.xy        %s,%s,VF06" % (V1, V0))
        U("add.z         %s,VF00,VF07" % V1)
        U("mulz.w        %s,VF06,%sz" % (V1, V0))
        U("addw.w        %s,%s,VF08w" % (V1, V1))
        U("maxx.w        %s,%s,VF00x" % (V1, V1))
        U("miniz.w       %s,%s,VF03z" % (V1, V1))
        U("mulq.xyz      %s,%s,Q" % (V1, V1))
        U("mulq.xyz      %s,%s,Q" % (P, P))
        U("add.xy        %s,%s,VF08" % (V1, V1))
        U("ftoi4.xyzw    %s,%s" % (V1, V1))
        U("ftoi0.xyzw    %s,%s" % (C, C))
        L("sq.xyz      %s,%d(VI05)" % (P, 3 * i))
        L("sq          %s,%d(VI05)" % (C, 3 * i + 1))
        L("sq          %s,%d(VI05)" % (V1, 3 * i + 2), mem_w=("o%d" % i,))
    Rc = regs[2][4]
    L("fcand       VI01,262143")
    L("iadd        VI01,VI01,VI13")
    L("iand        VI01,VI01,VI14")
    L("mtir        VI09,%sw" % Rc)
    L("ior         VI09,VI09,VI01")
    L("isw.w       VI09,8(VI05)", mem_w=("o2",))
    L("iaddiu      VI04,VI04,12")
    L("iaddiu      VI05,VI05,9")
    L("isubiu      VI03,VI03,3")
    L("ibne        VI03,VI00,%s" % (("skinUvLoop" if uv else "skinTexLoop") + ("C" if comp else "")))
    return ops


HEADER = """; Lendas do Norte - microprograma da VU1 (gerado por tools/vu_gen.py; nao edite a mao)
; Para cada vertice: skinning com 2 ossos, luz, cor (tinta + neblina),
; recorte (perto da camera e banda de guarda), projecao e envio ao GS (XGKICK).
; Os lacos fazem um triangulo (3 vertices) por volta, com as instrucoes de cima e de baixo
; emparelhadas pelo escalonador.
;
; Memoria da VU1 (qwords):
;   0  luz em espaco de camera (xyz), w = intensidade difusa
;   1  cor da neblina (xyz)
;   2  x = inicio da neblina, y = 1/(fim-inicio), z = 255
;   3  escala de recorte (x, y, -1)
;   4  deslocamento de recorte (0, 0, 2*near)
;   5  projecao (fx, -fy, -, a), com a = -255/(fim-inicio) (neblina do GS)
;   6  (0, 0, zmax*near)
;   7  centro da tela em coordenadas do GS (2048+cx, 2048+cy, -, b), b = 255*(1+inicio/(fim-inicio))
;   8  tinta (rgb, quantidade)
;   9+ ossos: 4 colunas por osso
;   buffers duplos a partir de 272 (xtop):
;     +0 x = numero de vertices, +1 GIFtag, +2 vertices (4 qwords cada)
;     depois dos vertices: saida (GIFtag + 2 qwords por vertice)
;   vertice: (x y z peso0) (nx ny nz ambiente) (r g b 128) (osso0 osso1 - -)
;   lote com textura (cabecalho y = 1): +1 GIFtag A+D, +2 TEX0, +3 TEX1, +4 MIPTBP1,
;     +5 GIFtag dos triangulos, +6 vertices (x y z -) (-) (r g b 128) (u v 1 -); geometria estatica ja iluminada (so o osso 0),
;     com a tinta (noite) aplicada na cor e depois somada a luz das fogueiras (xyz do 2o qword, 0 = sem luz);
;     saida por vertice: ST (s t q) + RGBAQ + XYZF2 (neblina feita pelo GS: F = 255 sem neblina)
;   lote de quadrilateros com textura (cabecalho y = 4): igual, com 4 vertices por quadrilatero na ordem 1 0 2 3 e PRIM =
;     faixa de triangulos (o ADC dos dois primeiros vertices separa um quadrilatero do outro)
;   lote compacto (cabecalho y = 5: triangulos, 6: quadrilateros): igual ao de textura, com +6 (origem xyz, escala) e +7 vertices em
;     inteiros que o VIF espalha (posicao em 16 bits, luz e cor em 8, u v em 1/4096); o qword 13 (no lugar do osso 1) e a posicao da
;     camera no mundo, ou zero quando a matriz e a do modelo
;   lote de skinning com reflexo (cabecalho y = 2): +1..+5 como o de textura, +6 (0.5, -0.5, 0.5, -),
;     +7 vertices como os de skinning (4 qwords); saida como a do lote com textura
;   lote de skinning com textura propria (cabecalho y = 3): +1..+5 como o de textura, +6 vertices
;     (x y z peso0) (nx ny nz ambiente) (r g b 128) (u v osso0 osso1); saida como a do lote com textura
;   personagem compacto (cabecalho y = 7: textura propria, 8: so a cor, 9: reflexo): igual aos de y = 3, 0 e 2, com os vertices em inteiros que
;     o VIF espalha (vu1_comp.h), os ossos com o giro ja na escala das posicoes e, no w do cabecalho, o que multiplica a direcao da luz

        .vu
        .align 4
        .global VU1Lendas_CodeStart
        .global VU1Lendas_CodeEnd
VU1Lendas_CodeStart:
"""

PROLOGUE = [
    ("NOP", "lq          VF01,0(VI00)"), ("NOP", "lq          VF02,1(VI00)"),
    ("NOP", "lq          VF03,2(VI00)"), ("NOP", "lq          VF04,3(VI00)"),
    ("NOP", "lq          VF05,4(VI00)"), ("NOP", "lq          VF06,5(VI00)"),
    ("NOP", "lq          VF07,6(VI00)"), ("NOP", "lq          VF08,7(VI00)"),
    ("NOP", "lq          VF09,8(VI00)"), ("NOP", "xtop        VI02"),
    ("NOP", "fcset       0"), ("NOP", "ilw.y       VI11,0(VI02)"),
    ("NOP", "ilw.x       VI03,0(VI02)"), ("NOP", "NOP"), ("NOP", "NOP"), ("NOP", "NOP"),
    ("NOP", "ibne        VI11,VI00,texSetup"), ("NOP", "NOP"),
    ("NOP", "lq          VF10,1(VI02)"), ("NOP", "iaddiu      VI04,VI02,2"),
    ("NOP", "iadd        VI10,VI03,VI03"), ("NOP", "iadd        VI10,VI10,VI10"),
    ("NOP", "iadd        VI05,VI04,VI10"), ("NOP", "iaddiu      VI06,VI05,0"),
    ("NOP", "sq          VF10,0(VI05)"), ("NOP", "iaddiu      VI05,VI05,1"),
]

TEXSETUP = [
    ("NOP", "iaddiu      VI09,VI00,2"), ("NOP", "iaddiu      VI10,VI00,3"),
    ("NOP", "iaddiu      VI07,VI00,5"), ("NOP", "iaddiu      VI08,VI00,6"),
    ("NOP", "iaddiu      VI12,VI00,7"), ("NOP", "iaddiu      VI13,VI00,8"), ("NOP", "iaddiu      VI14,VI00,9"),
    ("NOP", "ibeq        VI11,VI07,compSetup"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI08,compSetup"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI12,skinUvSetupC"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI13,plainSetupC"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI14,skinTexSetupC"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI09,skinTexSetup"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI10,skinUvSetup"), ("NOP", "NOP"),
    ("NOP", "lq          VF10,1(VI02)"), ("NOP", "lq          VF26,2(VI02)"),
    ("NOP", "lq          VF27,3(VI02)"), ("NOP", "lq          VF28,4(VI02)"),
    ("NOP", "lq          VF29,5(VI02)"), ("NOP", "iaddiu      VI04,VI02,6"),
    ("NOP", "iadd        VI10,VI03,VI03"), ("NOP", "iadd        VI10,VI10,VI10"),
    ("NOP", "iadd        VI05,VI04,VI10"), ("NOP", "iaddiu      VI06,VI05,0"),
    ("NOP", "sq          VF10,0(VI05)"), ("NOP", "sq          VF26,1(VI05)"),
    ("NOP", "sq          VF27,2(VI05)"), ("NOP", "sq          VF28,3(VI05)"),
    ("NOP", "sq          VF29,4(VI05)"), ("NOP", "iaddiu      VI05,VI05,5"),
    ("NOP", "iaddiu      VI13,VI00,0x7fff"), ("NOP", "iaddiu      VI14,VI13,1"),
    ("NOP", "lq          VF14,9(VI00)"), ("NOP", "lq          VF15,10(VI00)"),
    ("NOP", "lq          VF16,11(VI00)"), ("NOP", "lq          VF17,12(VI00)"),
    ("NOP", "iaddiu      VI12,VI00,4"), ("NOP", "NOP"), ("NOP", "NOP"),
    ("NOP", "ibeq        VI11,VI12,quadLoop"), ("NOP", "NOP"),
]

SKINTEXSETUP = [
    ("NOP", "lq          VF10,1(VI02)"), ("NOP", "lq          VF26,2(VI02)"),
    ("NOP", "lq          VF27,3(VI02)"), ("NOP", "lq          VF28,4(VI02)"),
    ("NOP", "lq          VF30,5(VI02)"), ("NOP", "lq          VF29,6(VI02)"),
    ("NOP", "iaddiu      VI04,VI02,7"),
    ("NOP", "iadd        VI10,VI03,VI03"), ("NOP", "iadd        VI10,VI10,VI10"),
    ("NOP", "iadd        VI05,VI04,VI10"), ("NOP", "iaddiu      VI06,VI05,0"),
    ("NOP", "sq          VF10,0(VI05)"), ("NOP", "sq          VF26,1(VI05)"),
    ("NOP", "sq          VF27,2(VI05)"), ("NOP", "sq          VF28,3(VI05)"),
    ("NOP", "sq          VF30,4(VI05)"), ("NOP", "iaddiu      VI05,VI05,5"),
    ("NOP", "iaddiu      VI13,VI00,0x7fff"), ("NOP", "iaddiu      VI14,VI13,1"),
    ("NOP", "NOP"), ("NOP", "NOP"), ("NOP", "NOP"),
]

SKINUVSETUP = [
    ("NOP", "lq          VF10,1(VI02)"), ("NOP", "lq          VF26,2(VI02)"),
    ("NOP", "lq          VF27,3(VI02)"), ("NOP", "lq          VF28,4(VI02)"),
    ("NOP", "lq          VF30,5(VI02)"),
    ("NOP", "iaddiu      VI04,VI02,6"),
    ("NOP", "iadd        VI10,VI03,VI03"), ("NOP", "iadd        VI10,VI10,VI10"),
    ("NOP", "iadd        VI05,VI04,VI10"), ("NOP", "iaddiu      VI06,VI05,0"),
    ("NOP", "sq          VF10,0(VI05)"), ("NOP", "sq          VF26,1(VI05)"),
    ("NOP", "sq          VF27,2(VI05)"), ("NOP", "sq          VF28,3(VI05)"),
    ("NOP", "sq          VF30,4(VI05)"), ("NOP", "iaddiu      VI05,VI05,5"),
    ("NOP", "iaddiu      VI13,VI00,0x7fff"), ("NOP", "iaddiu      VI14,VI13,1"),
    ("NOP", "NOP"), ("NOP", "NOP"), ("NOP", "NOP"),
]

def com_luz(setup):
    """a mesma preparacao, com a direcao da luz na escala das normais compactas (w do cabecalho)"""
    r = [("NOP", "lq          VF31,0(VI02)")] + list(setup)
    k = next(i for i in range(5, len(r)) if r[i][0] == "NOP")
    r[k] = ("mulw.xyz      VF01,VF01,VF31w", r[k][1])
    return r


PLAINSETUP = [
    ("NOP", "lq          VF10,1(VI02)"), ("NOP", "iaddiu      VI04,VI02,2"),
    ("NOP", "iadd        VI10,VI03,VI03"), ("NOP", "iadd        VI10,VI10,VI10"),
    ("NOP", "iadd        VI05,VI04,VI10"), ("NOP", "iaddiu      VI06,VI05,0"),
    ("NOP", "sq          VF10,0(VI05)"), ("NOP", "iaddiu      VI05,VI05,1"),
]

TAIL = [("NOP", "NOP"), ("NOP", "xgkick      VI06"), ("NOP[E]", "NOP"), ("NOP", "NOP")]


def lines(pairs):
    return ["         %-34s %s" % p for p in pairs]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src", "vu1_draw.vsm")
    sk = skin_loop()
    rows_s, _ = schedule(sk)
    tx = tex_loop()
    rows_t, _ = schedule(tx)
    text = [HEADER.rstrip("\n")]
    text += lines(PROLOGUE)
    text.append("vertexLoop:")
    text += emit(sk, rows_s)
    text += lines(TAIL)
    text.append("")
    text.append("; ---------- lote com textura ----------")
    text.append("texSetup:")
    text += lines(TEXSETUP)
    text.append("texLoop:")
    text += emit(tx, rows_t)
    text += lines(TAIL)
    qd = quad_loop()
    rows_q, _ = search(qd)
    text.append("")
    text.append("; ---------- lote de quadrilateros com textura (mesma preparacao do lote com textura) ----------")
    text.append("quadLoop:")
    text += emit(qd, rows_q)
    text += lines(TAIL)
    st = skin_tex_loop()
    rows_st, _ = schedule(st)
    text.append("")
    text.append("; ---------- lote de skinning com reflexo (metal) ----------")
    text.append("skinTexSetup:")
    text += lines(SKINTEXSETUP)
    text.append("skinTexLoop:")
    text += emit(st, rows_st)
    text += lines(TAIL)
    su = skin_tex_loop(uv=True)
    rows_su, _ = schedule(su)
    text.append("")
    text.append("; ---------- lote de skinning com textura propria (roupas) ----------")
    text.append("skinUvSetup:")
    text += lines(SKINUVSETUP)
    text.append("skinUvLoop:")
    text += emit(su, rows_su)
    text += lines(TAIL)
    cs = comp_setup()
    rows_c, _ = search(cs, 300)
    text.append("")
    text.append("; ---------- lote compacto (triangulos ou quadrilateros com textura, 18 bytes por vertice na memoria) ----------")
    text.append("compSetup:")
    text += emit(cs, rows_c)
    # a ultima escrita das colunas so vale 4 ciclos depois: o desvio e o primeiro uso ficam longe dela
    text += lines([("NOP", "NOP"), ("NOP", "NOP"), ("NOP", "ibeq        VI11,VI12,quadLoopC"), ("NOP", "NOP")])
    tc = tex_loop(True)
    rows_tc, _ = search(tc, 400)
    text.append("texLoopC:")
    text += emit(tc, rows_tc)
    text += lines(TAIL)
    qc = quad_loop(True)
    rows_qc, _ = search(qc)
    text.append("quadLoopC:")
    text += emit(qc, rows_qc)
    text += lines(TAIL)
    ger = []
    for nome, com, setup, laco, ops in (("com textura propria", "skinUvSetupC", SKINUVSETUP, "skinUvLoopC", skin_tex_loop(True, True)),
                                        ("so com a cor", "plainSetupC", PLAINSETUP, "vertexLoopC", skin_loop(True)),
                                        ("com reflexo", "skinTexSetupC", SKINTEXSETUP, "skinTexLoopC", skin_tex_loop(False, True))):
        rows, _ = search(ops, 400)
        text.append("")
        text.append("; ---------- personagem compacto %s ----------" % nome)
        text.append(com + ":")
        text += lines(com_luz(setup))
        text.append(laco + ":")
        text += emit(ops, rows)
        text += lines(TAIL)
        ger.append(len(rows) + 1)
    text.append("        .align 4")
    text.append("VU1Lendas_CodeEnd:")
    open(out, "w").write("\n".join(text) + "\n")
    print("skinning: %d ciclos por triangulo (%d instrucoes de cima, %d de baixo)" %
          (len(rows_s) + 1, sum(1 for o in sk if o.pipe == "U"), sum(1 for o in sk if o.pipe == "L")))
    print("reflexo:  %d ciclos por triangulo" % (len(rows_st) + 1))
    print("roupa:    %d ciclos por triangulo" % (len(rows_su) + 1))
    n = sum(1 for ln in text if ln.startswith("         ") and not ln.strip().startswith((".", ";")))
    print("personagem compacto: textura %d, cor %d, reflexo %d ciclos por triangulo" % tuple(ger))
    print("programa: %d de 2048 instrucoes" % n)
    print("textura:  %d ciclos por triangulo (%d de cima, %d de baixo)" %
          (len(rows_t) + 1, sum(1 for o in tx if o.pipe == "U"), sum(1 for o in tx if o.pipe == "L")))
    print("quadrilatero: %d ciclos (%.1f por triangulo)" % (len(rows_q) + 1, (len(rows_q) + 1) / 2.0))
    print("compacto: %d ciclos por triangulo, quadrilatero %d, preparacao %d" % (len(rows_tc) + 1, len(rows_qc) + 1, len(rows_c)))


if __name__ == "__main__":
    main()
