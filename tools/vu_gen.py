"""Gera src/vu1_draw.vsm: o microprograma da VU1 com os lacos de vertices escalonados.

Cada volta do laco processa um triangulo inteiro (3 vertices) ou um quadrilatero (4) com registradores proprios,
e um escalonador de lista junta as instrucoes de cima (FMAC) e de baixo (load/store/inteiros)
no mesmo ciclo, respeitando as latencias (FMAC e LQ 4, DIV 7+1, flags de recorte 4+1, ILW 4).
As primeiras instrucoes de cada volta (leituras e conversoes) entram ja no fim da volta anterior, onde so se espera o
ultimo vertice sair: a unidade de cima fica cheia do comeco ao fim do laco.
As matrizes ja levam direto ao espaco de recorte (projecao embutida, feita no EE) e a tinta da noite, a luz e a neblina vem
multiplicadas de la: sobra para a VU1 so o que muda de vertice para vertice.
O resultado e conferido contra a conta em numpy por tools/vu_check_pers.py e tools/vu_check_cena.py.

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
    """agenda de lista: devolve as linhas (uma instrucao de cima e uma de baixo por ciclo) e o ciclo de cada op"""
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


def emit(ops, rows):
    out = []
    for r in rows:
        u = ops[r["U"]].text if r["U"] is not None else "NOP"
        lo = ops[r["L"]].text if r["L"] is not None else "NOP"
        out.append("         %-34s %s" % (u, lo))
    return out


# ---------------------------------------------------------------- lacos
# registradores fixos (qwords 0 a 7 das constantes; ver HEADER)
LUZ, LUZ_COR, TINTA_COR, ESC, TINTA, CENTRO, FUNDO, REFLEXO = ("VF%d" % k for k in (1, 2, 3, 4, 5, 6, 7, 8))
LIVRES = [9, 10, 11, 12, 13] + list(range(18, 32))


class Laco:
    """as instrucoes de uma volta, por vertice e por etapa; ordem() monta a sequencia do programa (as etapas usam o acumulador e as matrizes em comum,
    entao a ordem entre elas muda o resultado do escalonador)"""

    def __init__(self, nv):
        self.v = [[] for _ in range(nv)]
        self.fim = []

    def etapa(self, i):
        self.v[i].append([])
        e = self.v[i][-1]
        return (lambda s, **k: e.append(Op("U", s, **k))), (lambda s, **k: e.append(Op("L", s, **k)))

    def ordens(self):
        """vertice por vertice, etapa por etapa, e os meios-termos (cada vertice comeca k etapas depois do anterior)"""
        ne = max(len(x) for x in self.v)
        for passo in range(0, ne + 1):
            vis = sorted(((e + passo * i, i, e) for i in range(len(self.v)) for e in range(len(self.v[i]))))
            yield [o for _, i, e in vis for o in self.v[i][e]] + self.fim


def projeta(U, L, V, R, nebl):
    """divisao, tela e profundidade; nebl: 'z' por vertice (F = a * z + b), 'f' a do lote inteiro (w de FUNDO), '' sem"""
    U("clipw.xyz     %sxyz,%sw" % (V, V))
    L("div         Q,VF00w,%sw" % V)
    U("mul.%s %s,%s,%s" % ("xyw      " if nebl == "z" else "xy       ", R, V, ESC))
    U("add.%s %s,VF00,%s" % ("zw       " if nebl == "f" else "z        ", R, FUNDO))
    U("mulq.xyz      %s,%s,Q" % (R, R))
    U("add.%s %s,%s,%s" % ("xyw      " if nebl == "z" else "xy       ", R, R, CENTRO))
    if nebl == "z":
        U("maxx.w        %s,%s,VF00x" % (R, R))
        U("miniw.w       %s,%s,%sw" % (R, R, TINTA_COR))
    if nebl:
        U("ftoi4.xyzw    %s,%s" % (R, R))
    else:
        U("ftoi4.xy      %s,%s" % (R, R))
        U("ftoi0.z       %s,%s" % (R, R))


def cena_loop(quad, comp):
    """geometria parada com textura: triangulos, ou quadrilateros (4 vertices por volta em vez de 6, saindo como faixa 1 0 2 3: os dois
    primeiros nunca disparam desenho (ADC), o 3o e o 4o levam o recorte do seu triangulo). comp: vertice compacto, inteiros que o VIF espalhou"""
    nv = 4 if quad else 3
    la = Laco(nv)
    nr = 5 if quad else 6
    regs = [["VF%d" % LIVRES_CENA[k * nr + j] for j in range(nr)] for k in range(nv)]
    for i in range(nv):
        P, C, T, V, K = regs[i][:5]
        R = P if quad else regs[i][5]
        U, L = la.etapa(i)
        L("lq          %s,%d(VI04)" % (P, 4 * i))
        L("lq          %s,%d(VI04)" % (C, 4 * i + 2))
        L("lq          %s,%d(VI04)" % (T, 4 * i + 3))
        L("lq.xyz      %s,%d(VI04)" % (K, 4 * i + 1))
        if comp:
            U("itof0.xyz     %s,%s" % (P, P))
            U("itof0.xyz     %s,%s" % (C, C))
            U("itof12.xy     %s,%s" % (T, T))
            U("itof0.xyz     %s,%s" % (K, K))
        U, L = la.etapa(i)
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V)
        U, L = la.etapa(i)
        # cor * (1 - noite) + tinta * noite + luz dos lampioes e das fogueiras, ate 255
        U("adda.xyz      ACC,%s,%s" % (K, TINTA))
        U("maddw.xyz     %s,%s,%sw" % (C, C, TINTA))
        U("miniw.xyz     %s,%s,%sw" % (C, C, TINTA_COR))
        U, L = la.etapa(i)
        projeta(U, L, V, R, "z")
        if comp:
            U("mulq.xy       %s,%s,Q" % (T, T))
            U("addq.z        %s,VF00,Q" % T)
        else:
            U("mulq.xyz      %s,%s,Q" % (T, T))
        U("ftoi0.%s %s,%s" % ("xyz     " if comp else "xyzw    ", C, C))
        L("sq.xyz      %s,%d(VI05)" % (T, 3 * i))
        L("sq          %s,%d(VI05)" % (C, 3 * i + 1))
        L("sq          %s,%d(VI05)" % (R, 3 * i + 2), mem_w=("o%d" % i,))
        if quad and i < 2:
            v = ("VI07", "VI08")[i]
            L("mtir        %s,%sw" % (v, R))
            L("ior         %s,%s,VI14" % (v, v))
            L("isw.w       %s,%d(VI05)" % (v, 3 * i + 2), mem_w=("o%d" % i,))
    L = lambda s, **k: la.fim.append(Op("L", s, **k))
    if quad:
        for i, mask, v in ((2, 0xffffc0, "VI09"), (3, 0x03ffff, "VI10")):      # recorte dos 3 primeiros e dos 3 ultimos
            L("fcand       VI01,%d" % mask)
            L("iadd        VI01,VI01,VI13")
            L("iand        VI01,VI01,VI14")
            L("mtir        %s,%sw" % (v, regs[i][0]))
            L("ior         %s,%s,VI01" % (v, v))
            L("isw.w       %s,%d(VI05)" % (v, 3 * i + 2), mem_w=("o%d" % i,))
    else:
        L("fcand       VI01,262143")
        L("iadd        VI01,VI01,VI13")
        L("iand        VI01,VI01,VI14")
        L("mtir        VI12,%sw" % regs[2][5])
        L("ior         VI12,VI12,VI01")
        L("isw.w       VI12,8(VI05)", mem_w=("o2",))
    L("iaddiu      VI04,VI04,%d" % (4 * nv))
    L("iaddiu      VI05,VI05,%d" % (3 * nv))
    L("isubiu      VI03,VI03,%d" % nv)
    L("ibne        VI03,VI00,%s" % (("quadLoop" if quad else "texLoop") + ("C" if comp else "")))
    return la


LIVRES_CENA = [1, 2, 8, 9, 10, 11, 12, 13] + list(range(18, 32))


def pessoa_loop(tipo, comp=True):
    """skinning de 2 ossos e luz. tipo: 'roupa' (textura propria, u v no vertice), 'metal' (reflexo pela normal), 'cor' (sem textura, neblina na cor).
    A neblina e uma so para a pessoa inteira (o EE mede no meio dela)"""
    la = Laco(3)
    tex = tipo != "cor"
    luz, tinta = (LUZ, TINTA) if tex else (LUZ_COR, TINTA_COR)
    bi = [("VI07", "VI08"), ("VI10", "VI11"), ("VI12", "VI15")]
    for i in range(3):
        r = ["VF%d" % LIVRES[i * 6 + j] for j in range(6)]
        P, N, C, V, R, T = r
        B0, B1 = bi[i]
        U, L = la.etapa(i)
        L("lq          %s,%d(VI04)" % (P, 4 * i))
        L("lq          %s,%d(VI04)" % (N, 4 * i + 1))
        L("lq          %s,%d(VI04)" % (C, 4 * i + 2))
        if comp:       # posicao e peso em 1/32768 (as matrizes ja vem na escala), normal e luz ambiente em 1/16, cor em 0..255
            U("itof15.xyzw   %s,%s" % (P, P))
            U("itof4.xyzw    %s,%s" % (N, N))
            U("itof0.xyz     %s,%s" % (C, C))
        L("ilw.%s       %s,%d(VI04)" % ("z" if tipo == "roupa" else "x", B0, 4 * i + 3))
        L("ilw.%s       %s,%d(VI04)" % ("w" if tipo == "roupa" else "y", B1, 4 * i + 3))
        if tipo == "roupa":
            L("lq.xy       %s,%d(VI04)" % (T, 4 * i + 3))
            U("itof15.xy     %s,%s" % (T, T))
        U, L = la.etapa(i)
        for k in range(4):
            L("lq          VF%d,%d(%s)" % (14 + k, k, B0))
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % V)
        U("mulax.xyz     ACC,VF14,%sx" % N)
        U("madday.xyz    ACC,VF15,%sy" % N)
        U("maddz.xyz     %s,VF16,%sz" % (N, N))
        U, L = la.etapa(i)
        for k in range(4):
            L("lq          VF%d,%d(%s)" % (14 + k, k, B1))
        U("mulax         ACC,VF14,%sx" % P)
        U("madday        ACC,VF15,%sy" % P)
        U("maddaz        ACC,VF16,%sz" % P)
        U("maddw         %s,VF17,VF00w" % R)
        U("sub.xyzw      %s,%s,%s" % (V, V, R))        # peso0 * osso0 + (1 - peso0) * osso1
        U("mulw.xyzw     %s,%s,%sw" % (V, V, P))
        U("add.xyzw      %s,%s,%s" % (V, V, R))
        U, L = la.etapa(i)
        if tipo == "metal":      # s = 0.5 + 0.5 nx, t = 0.5 - 0.5 ny
            U("mul.xy        %s,%s,%s" % (T, N, REFLEXO))
            U("addz.xy       %s,%s,%sz" % (T, T, REFLEXO))
        # luz: cor * (ambiente + max(0, normal . luz)) + tinta
        U("mul.xyzw      %s,%s,%s" % (N, N, luz))
        U("addy.x        %s,%s,%sy" % (N, N, N))
        U("addz.x        %s,%s,%sz" % (N, N, N))
        U("maxx.x        %s,%s,VF00x" % (N, N))
        U("mulaw.xyz     ACC,%s,VF00w" % tinta)
        U("maddax.xyz    ACC,%s,%sx" % (C, N))
        U("maddw.xyz     %s,%s,%sw" % (C, C, N))
        U("miniw.xyz     %s,%s,%sw" % (C, C, TINTA_COR))
        U, L = la.etapa(i)
        projeta(U, L, V, R, "f" if tex else "")
        U("ftoi0.%s %s,%s" % ("xyz     " if comp else "xyzw    ", C, C))
        if tex:
            U("mulq.xy       %s,%s,Q" % (T, T))
            U("addq.z        %s,VF00,Q" % T)
            L("sq.xyz      %s,%d(VI05)" % (T, 3 * i))
            L("sq          %s,%d(VI05)" % (C, 3 * i + 1))
            L("sq          %s,%d(VI05)" % (R, 3 * i + 2), mem_w=("o%d" % i,))
        else:
            L("sq          %s,%d(VI05)" % (C, 2 * i))
            L("sq.xyz      %s,%d(VI05)" % (R, 2 * i + 1))
            if i < 2:
                L("isw.w       VI00,%d(VI05)" % (2 * i + 1))
    L = lambda s, **k: la.fim.append(Op("L", s, **k))
    L("fcand       VI01,262143")
    if tex:
        L("iadd        VI01,VI01,VI13")
        L("iand        VI01,VI01,VI14")
        L("mtir        VI09,%sw" % ("VF%d" % LIVRES[2 * 6 + 4]))
        L("ior         VI09,VI09,VI01")
        L("isw.w       VI09,8(VI05)", mem_w=("o2",))
    else:
        L("iaddiu      VI01,VI01,0x7fff")
        L("isw.w       VI01,5(VI05)")
    L("iaddiu      VI04,VI04,12")
    L("iaddiu      VI05,VI05,%d" % (9 if tex else 6))
    L("isubiu      VI03,VI03,3")
    L("ibne        VI03,VI00,%s" % {"roupa": "roupaLoop", "metal": "metalLoop", "cor": "corLoop" if comp else "corLoopF"}[tipo])
    return la


# ---------------------------------------------------------------- laco girado
def desloca(o, dv):
    """a mesma instrucao para a volta seguinte: os enderecos contados de VI04 andam uma volta"""
    return Op(o.pipe, re.sub(r"(\d+)\(VI04\)", lambda m: "%d(VI04)" % (int(m.group(1)) + dv), o.text))


class Volta:
    """uma volta do laco: corpo + contas do fim + as adiantadas da volta seguinte (cedo), com o desvio no penultimo ciclo"""

    def __init__(self, corpo, cedo, fim, dv, ruido=0.0, rnd=None):
        self.cedo = cedo
        self.desvio = [o for o in fim if o.kind == "branch"][0]
        resto = [o for o in fim if o.kind != "branch"]
        k = [i for i, o in enumerate(resto) if o.text.startswith("iaddiu      VI04")][0]
        prox = [desloca(o, dv) for o in cedo]
        self.ops = ops = corpo + resto[:k] + prox + resto[k:]
        self.rows, t = schedule(ops, ruido, rnd)
        self.t = tm = {id(o): t[i] for i, o in enumerate(ops)}
        L = L0 = len(self.rows)
        # o que as adiantadas escrevem e lido na volta seguinte: a distancia conta atraves do desvio
        escr, trocado = {}, set()
        for o in prox:
            for r in o.writes:
                escr[r] = o
        for o in corpo + resto:
            for r in o.reads:
                if r in escr and r not in trocado:
                    L = max(L, tm[id(escr[r])] + latency(escr[r], r, o) - tm[id(o)])
            trocado |= {r for r in o.writes if r in escr}
        # uma escrita do fim da volta nao pode cair depois da primeira do mesmo registrador na volta seguinte
        for o in ops:
            for r in o.writes:
                if r.startswith("M:"):
                    continue
                for p in corpo + resto:
                    if r in p.writes and p is not o:
                        L = max(L, tm[id(o)] + visible(o, r) - tm[id(p)] - visible(p, r) + 1)
        conta = [o for o in resto if "VI3" in o.writes][0]
        p = max(L - 2, tm[id(conta)] + 2)
        while p < L0 and self.rows[p]["L"] is not None:
            p += 1
        self.L, self.p = max(L, p + 2), p

    def _linha(self, r):
        return (self.ops[r["U"]].text if r["U"] is not None else "NOP", self.ops[r["L"]].text if r["L"] is not None else "NOP")

    def texto(self):
        out = []
        for c in range(self.L):
            u, lo = self._linha(self.rows[c]) if c < len(self.rows) else ("NOP", "NOP")
            if c == self.p:
                assert lo == "NOP"
                lo = self.desvio.text
            out.append("         %-34s %s" % (u, lo))
        return out

    def entrada(self, setup, tentativas=200):
        """a preparacao do lote e as adiantadas da primeira volta, ate a distancia que o laco espera"""
        ops = setup + self.cedo
        rnd, melhor = random.Random(7), None
        for k in range(tentativas):
            rows, t = schedule(ops) if not k else schedule(ops, rnd.choice([2.0, 5.0, 10.0, 20.0]), rnd)
            n = len(rows)
            esc, trocado = {}, set()
            for i, o in enumerate(ops):
                for r in o.writes:
                    esc[r] = (o, t[i])
            for o in self.ops:
                for r in o.reads:
                    if r in esc and r not in trocado:
                        n = max(n, esc[r][1] + latency(esc[r][0], r, o) - self.t[id(o)])
                trocado |= {r for r in o.writes if r in esc}
            if melhor is None or n < melhor[0]:
                melhor = (n, rows)
        n, rows = melhor
        out = []
        for c in range(n):
            r = rows[c] if c < len(rows) else {"U": None, "L": None}
            out.append("         %-34s %s" % (ops[r["U"]].text if r["U"] is not None else "NOP", ops[r["L"]].text if r["L"] is not None else "NOP"))
        return out


def procura(la, dv, tentativas):
    """as ordens das etapas x quanto adiantar; depois sorteia as prioridades das melhores (sempre os mesmos sorteios); fica a mais curta"""
    rnd, notas = random.Random(1), []
    for seq in la.ordens():
        for cortes in ((), ((0, 0),), ((0, 0), (1, 0)), ((0, 0), (0, 1)), ((0, 0), (1, 0), (0, 1)), ((0, 0), (1, 0), (2, 0)), ((0, 0), (1, 0), (2, 0), (0, 1))):
            cedo = [o for v, e in cortes for o in la.v[v][e]]
            ids = set(map(id, cedo))
            corpo = [o for o in seq[:len(seq) - len(la.fim)] if id(o) not in ids]
            notas.append((Volta(corpo, cedo, la.fim, dv), corpo, cedo))
    notas.sort(key=lambda x: (x[0].L, len(x[2])))
    melhor = notas[0][0]
    for k in range(tentativas):
        _, corpo, cedo = notas[k % 12]
        v = Volta(corpo, cedo, la.fim, dv, rnd.choice([2.0, 4.0, 8.0, 15.0, 30.0]), rnd)
        if v.L < melhor.L:
            melhor = v
    return melhor


# ---------------------------------------------------------------- preparacao de cada tipo de lote
SAIDA = 215          # onde comeca a saida no buffer, igual para todos: depois do maior lote de entrada (7 + 4 x 52)


def prepara(tags, ini, entrada_de=1, antes=()):
    """copia as tags GIF do cabecalho para a saida e poe os ponteiros: VI04 vertices, VI05 saida, VI06 o que o XGKICK manda"""
    ops = [Op("L", s) for s in antes]
    L = lambda s, **k: ops.append(Op("L", s, **k))
    regs = (10, 11, 12, 13, 18)[:tags]
    for k, r in enumerate(regs):
        L("lq          VF%d,%d(VI02)" % (r, entrada_de + k))
    for k, r in enumerate(regs):
        L("sq          VF%d,%d(VI02)" % (r, SAIDA + k))
    L("iaddiu      VI04,VI02,%d" % ini)
    L("iaddiu      VI06,VI02,%d" % SAIDA)
    L("iaddiu      VI05,VI02,%d" % (SAIDA + tags))
    if tags > 1:
        L("iaddiu      VI13,VI00,0x7fff")
        L("iaddiu      VI14,VI13,1")
    return ops


def prepara_cena(comp):
    """a matriz: a do mundo ou do modelo, ja de recorte. Compacto: o +6 traz (origem, escala) da malha e o qword 13 a posicao da camera (zero quando a
    matriz e a do modelo): colunas * escala e deslocamento = M * (origem - camera) + coluna 3"""
    ops = prepara(5, 7 if comp else 6)
    U = lambda s, **k: ops.append(Op("U", s, **k))
    L = lambda s, **k: ops.append(Op("L", s, **k))
    for k in range(4):
        L("lq          VF%d,%d(VI00)" % (14 + k, 9 + k))
    if comp:
        L("lq          VF19,6(VI02)")
        L("lq          VF20,13(VI00)")
        U("sub.xyz       VF20,VF19,VF20")
        U("mulax         ACC,VF14,VF20x")
        U("madday        ACC,VF15,VF20y")
        U("maddaz        ACC,VF16,VF20z")
        U("maddw         VF17,VF17,VF00w")
        U("mulw          VF14,VF14,VF19w")
        U("mulw          VF15,VF15,VF19w")
        U("mulw          VF16,VF16,VF19w")
    return ops


CONST = ["lq          VF%d,%d(VI00)" % (k, k - 1) for k in range(1, 9)]


HEADER = """; Lendas do Norte - microprograma da VU1 (gerado por tools/vu_gen.py; nao edite a mao)
; Para cada vertice: skinning com 2 ossos, luz, cor, recorte (perto da camera e banda de guarda), projecao e envio ao GS (XGKICK).
; Os lacos fazem um triangulo (3 vertices) ou um quadrilatero (4) por volta, com as instrucoes de cima e de baixo emparelhadas pelo
; escalonador, e as leituras de cada volta entram no fim da anterior.
;
; Memoria da VU1 (qwords):
;   0  direcao da luz na escala das normais giradas (xyz), ja vezes a forca dela e o que a noite deixa passar; w = o que a noite deixa passar
;   1  o mesmo para os lotes sem textura, que levam tambem a neblina na cor
;   2  o que se soma a cor dos lotes sem textura: tinta da noite e neblina (xyz); w = 255
;   3  do recorte para a tela (G, -G, -, a), G = meia banda de guarda em pixels; a e b: neblina do GS, F = a * z + b
;   4  tinta da noite vezes a quantidade dela (xyz); w = 1 - a quantidade
;   5  centro da tela em coordenadas do GS (2048 + cx, 2048 + cy, -, b)
;   6  (0, 0, zmax * perto, F - 1): F da neblina de uma pessoa inteira
;   7  reflexo do metal: (kx, ky, 0.5, -)
;   9+ ossos: 4 colunas por osso, que levam do modelo ao recorte: x * fx / G, y * fy / G, 2 * perto - z, z
;   buffers duplos a partir de 272 (xtop):
;     +0 x = numero de vertices, y = tipo do lote; depois as tags GIF e os vertices (4 qwords cada); a saida comeca sempre em +215, entao o lote
;     seguinte pode ser escrito no comeco do buffer enquanto o GS ainda le a saida deste (ninguem precisa esperar o XGKICK)
;   lote comum, sem textura (y = 0): +1 GIFtag, +2 vertices: (x y z peso0) (nx ny nz ambiente) (r g b 128) (osso0 osso1 - -); saida RGBAQ + XYZ2
;   lote com textura (y = 1): +1 GIFtag A+D, +2 TEX0, +3 TEX1, +4 MIPTBP1, +5 GIFtag dos triangulos, +6 vertices (x y z -) (luz das fogueiras -)
;     (r g b 128) (u v 1 -); geometria parada ja iluminada, so o osso 0; saida ST (s t q) + RGBAQ + XYZF2 (neblina feita pelo GS: F = 255 sem)
;   lote de quadrilateros com textura (y = 4): igual, com 4 vertices por quadrilatero na ordem 1 0 2 3 e PRIM = faixa de triangulos (o ADC dos
;     dois primeiros vertices separa um quadrilatero do outro)
;   lote compacto (y = 5: triangulos, 6: quadrilateros): igual ao de textura, com +6 (origem xyz, escala) e +7 vertices em inteiros que o VIF
;     espalha (posicao em 16 bits, luz e cor em 8, u v em 1/4096); o qword 13 (no lugar do osso 1) e a posicao da camera no mundo, ou zero
;     quando a matriz e a do modelo
;   personagem compacto (y = 7: textura propria, 8: so a cor, 9: reflexo): tags como os de y = 1 e 0 e vertices em inteiros que o VIF espalha
;     (vu1_comp.h): posicao e peso0, normal e ambiente, cor, (u v osso0 osso1) ou (osso0 osso1)

        .vu
        .align 4
        .global VU1Lendas_CodeStart
        .global VU1Lendas_CodeEnd
VU1Lendas_CodeStart:
"""

# qual laco: os mais comuns primeiro; as constantes que todos usam entram nos ciclos depois de cada desvio
PROLOGO = [
    "xtop        VI02", CONST[2], "ilw.y       VI11,0(VI02)", "ilw.x       VI03,0(VI02)",
    "iaddiu      VI07,VI00,6", "iaddiu      VI08,VI00,7", "iaddiu      VI09,VI00,5", "iaddiu      VI10,VI00,8",
    "ibeq        VI11,VI07,quadSetupC", CONST[3],
    "ibeq        VI11,VI08,roupaSetup", CONST[4],
    "ibeq        VI11,VI09,texSetupC", CONST[5],
    "ibeq        VI11,VI10,corSetup", CONST[6],
    "iaddiu      VI07,VI00,9", "iaddiu      VI08,VI00,1", "iaddiu      VI09,VI00,4",
    "ibeq        VI11,VI07,metalSetup", "NOP",
    "ibeq        VI11,VI08,texSetup", "NOP",
    "ibeq        VI11,VI09,quadSetup", "NOP",
    "b           corSetupF", "NOP",
]
# constantes que cada desvio ainda nao leu quando sai do prologo
FALTA = {"quadSetupC": (4, 5, 6), "roupaSetup": (5, 6, 0), "texSetupC": (6,), "corSetup": (1,), "metalSetup": (0, 7), "texSetup": (), "quadSetup": (), "corSetupF": (1,)}

TAIL = [("NOP", "NOP"), ("NOP", "xgkick      VI06"), ("NOP[E]", "NOP"), ("NOP", "NOP")]


def lines(pairs):
    return ["         %-34s %s" % p for p in pairs]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src", "vu1_draw.vsm")
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 6000
    text = [HEADER.rstrip("\n")] + lines([("NOP", s) for s in PROLOGO])
    lacos = (("quadSetupC", "quadLoopC", "quadrilateros com textura, compactos", cena_loop(True, True), 16, lambda a: prepara_cena(True)),
             ("texSetupC", "texLoopC", "triangulos com textura, compactos", cena_loop(False, True), 12, lambda a: prepara_cena(True)),
             ("roupaSetup", "roupaLoop", "personagem com textura propria", pessoa_loop("roupa"), 12, lambda a: prepara(5, 6)),
             ("corSetup", "corLoop", "personagem so com a cor", pessoa_loop("cor"), 12, lambda a: prepara(1, 2)),
             ("metalSetup", "metalLoop", "personagem com reflexo (metal)", pessoa_loop("metal"), 12, lambda a: prepara(5, 7)),
             ("quadSetup", "quadLoop", "quadrilateros com textura", cena_loop(True, False), 16, lambda a: prepara_cena(False)),
             ("texSetup", "texLoop", "triangulos com textura", cena_loop(False, False), 12, lambda a: prepara_cena(False)),
             ("corSetupF", "corLoopF", "so com a cor, vertices inteiros", pessoa_loop("cor", False), 12, lambda a: prepara(1, 2)))
    for com, laco, nome, la, dv, setup in lacos:
        v = procura(la, dv, n)
        prep = [Op("L", CONST[k]) for k in FALTA[com]] + setup(0)
        ent = v.entrada(prep)
        text += ["", "; ---------- %s ----------" % nome, com + ":"] + ent + [laco + ":"] + v.texto() + lines(TAIL)
        print("%-40s %3d ciclos por volta (%d de cima, %d de baixo), preparacao %d" %
              (nome, v.L, sum(o.pipe == "U" for o in v.ops), sum(o.pipe == "L" for o in v.ops) + 1, len(ent)))
    text += ["        .align 4", "VU1Lendas_CodeEnd:"]
    open(out, "w").write("\n".join(text) + "\n")
    print("programa: %d de 2048 instrucoes" % sum(1 for ln in text if ln.startswith("         ")))


if __name__ == "__main__":
    main()
