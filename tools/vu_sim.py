"""Simulador simples da VU1 (semantica sequencial, float32) para conferir o microprograma.

So cobre as instrucoes usadas em src/vu1_draw.vsm. Usado por tools/vu_check_cena.py e tools/vu_check_pers.py para comparar
a saida do microprograma novo com a do antigo, lote por lote.
"""
import re
import struct
import numpy as np

F32 = np.float32
FIELDS = "xyzw"


def f2i(f):
    return struct.unpack("<i", struct.pack("<f", float(f)))[0]


def i2f(i):
    return struct.unpack("<f", struct.pack("<i", int(i) & 0xffffffff if i >= 0 else i))[0]


class VU:
    def __init__(self):
        self.mem = np.zeros((1024, 4), np.uint32)       # bits crus
        self.vf = np.zeros((32, 4), F32)
        self.vf[0] = (0, 0, 0, 1)
        self.vi = [0] * 16
        self.acc = np.zeros(4, F32)
        self.q = F32(1)
        self.cf = 0
        self.top = 0
        self.kicks = []

    # memoria
    def ldq(self, a):
        return self.mem[a & 1023].view(np.float32).copy()

    def stq(self, a, v, dest):
        raw = np.array(v, F32).view(np.uint32)
        for k, c in enumerate(FIELDS):
            if c in dest:
                self.mem[a & 1023][k] = raw[k]


def parse(text):
    """-> (lista de (upper, lower, ebit), rotulos)"""
    prog, labels = [], {}
    for line in text.split("\n"):
        line = line.split(";")[0].rstrip()
        if not line.strip() or line.strip().startswith("."):
            continue
        m = re.match(r"^(\w+):\s*$", line.strip())
        if m:
            labels[m.group(1)] = len(prog)
            continue
        m = re.match(r"^(NOP(?:\[E\])?|\S+\s+\S+)\s+(NOP|\S+\s+\S+|\S+)$", line.strip())
        if not m:
            raise ValueError("linha: " + line)
        up, lo = m.group(1), m.group(2)
        up = re.sub(r"\s+", " ", up)
        lo = re.sub(r"\s+", " ", lo)
        ebit = "[E]" in up
        up = up.replace("[E]", "")
        prog.append((up.strip(), lo.strip(), ebit))
    return prog, labels


def reg(s):
    s = s.strip()
    m = re.match(r"VF(\d+)([xyzw]*)$", s)
    if m:
        return ("vf", int(m.group(1)), m.group(2))
    m = re.match(r"VI(\d+)$", s)
    if m:
        return ("vi", int(m.group(1)), "")
    if s == "ACC":
        return ("acc", 0, "")
    if s == "Q":
        return ("q", 0, "")
    raise ValueError(s)


def splitop(s):
    if " " not in s:
        return s, []
    op, args = s.split(None, 1)
    return op, [a.strip() for a in re.split(r",(?![^(]*\))", args)]


def run(vu, prog, labels, start=0, max_steps=200000):
    pc = start
    steps = 0
    pending_branch = None
    end_after = None
    while steps < max_steps:
        up, lo, ebit = prog[pc]
        # leitura dos operandos antes de escrever (par superior/inferior lido no mesmo ciclo)
        snap_vf = vu.vf.copy()
        snap_vi = list(vu.vi)
        snap_acc = vu.acc.copy()
        snap_q = vu.q
        nxt = pc + 1
        br = exec_lower(vu, lo, labels, snap_vf, snap_vi)
        exec_upper(vu, up, snap_vf, snap_acc, snap_q)
        vu.vf[0] = (0, 0, 0, 1)
        vu.vi[0] = 0
        if pending_branch is not None:
            nxt = pending_branch
            pending_branch = None
        if br is not None:
            pending_branch = br
        if end_after is not None:
            return
        if ebit:
            end_after = True
        pc = nxt
        steps += 1
    raise RuntimeError("laco sem fim")


def bcast(src, bc):
    return src[FIELDS.index(bc)]


def exec_upper(vu, s, vf, acc, q):
    op, a = splitop(s)
    if op == "NOP":
        return
    name, dest = (op.split(".") + ["xyzw"])[:2] if "." in op else (op, "xyzw")
    base = name.lower()

    def src(x):
        r = reg(x)
        if r[0] == "acc":
            return acc
        return vf[r[1]]

    def write(dst, val):
        r = reg(dst)
        target = vu.acc if r[0] == "acc" else vu.vf[r[1]]
        for k, c in enumerate(FIELDS):
            if c in dest:
                target[k] = F32(val[k])

    if base == "clipw":
        fs = reg(a[0])
        ft = reg(a[1])
        v = vf[fs[1]]
        w = abs(F32(vf[ft[1]][3]))
        j = 0
        for k in range(3):
            if v[k] > w:
                j |= 1 << (2 * k)
            if v[k] < -w:
                j |= 1 << (2 * k + 1)
        vu.cf = ((vu.cf << 6) | j) & 0xffffff
        return
    if base.startswith("ftoi"):
        sh = int(base[4])
        v = src(a[1])
        r = reg(a[0])
        raw = vu.vf[r[1]].view(np.uint32)
        for k, c in enumerate(FIELDS):
            if c in dest:
                iv = int(np.trunc(np.float64(v[k]) * (1 << sh)))
                iv = max(-2 ** 31, min(2 ** 31 - 1, iv))
                raw[k] = iv & 0xffffffff
        return
    if base.startswith("itof"):
        sh = int(base[4:])
        raw = src(a[1]).view(np.uint32)
        write(a[0], [F32(np.int32(np.uint32(raw[k]))) / F32(1 << sh) for k in range(4)])
        return
    m = re.match(r"(madda|msuba|mula|adda|suba|madd|msub|mul|add|sub|max|mini)([xyzwq]?)$", base)
    if not m:
        raise ValueError("op superior: " + s)
    kind, bc = m.groups()
    fs = src(a[1])
    if bc == "q":
        ft = np.full(4, q, F32)
    elif bc:
        r2 = reg(a[2])
        ft = np.full(4, vf[r2[1]][FIELDS.index(bc)], F32)
    else:
        ft = src(a[2])
    fs = fs.astype(F32)
    ft = ft.astype(F32)
    if kind in ("mul", "mula"):
        r = fs * ft
    elif kind in ("add", "adda"):
        r = fs + ft
    elif kind in ("sub", "suba"):
        r = fs - ft
    elif kind in ("madd", "madda"):
        r = (acc + (fs * ft).astype(F32)).astype(F32)
    elif kind in ("msub", "msuba"):
        r = (acc - (fs * ft).astype(F32)).astype(F32)
    elif kind == "max":
        r = np.maximum(fs, ft)
    else:
        r = np.minimum(fs, ft)
    write(a[0], r.astype(F32))


def addr(x, vi):
    m = re.match(r"(-?\w+)\(VI(\d+)\)", x)
    off = int(m.group(1), 0)
    return off + vi[int(m.group(2))]


def exec_lower(vu, s, labels, vf, vi):
    op, a = splitop(s)
    name, dest = (op.split(".") + [""])[:2] if "." in op else (op, "xyzw")
    if name == "NOP" or name == "waitq" or name == "fcset":
        if name == "fcset":
            vu.cf = int(a[0], 0)
        return None
    if name == "lq":
        r = reg(a[0])
        v = vu.ldq(addr(a[1], vi))
        for k, c in enumerate(FIELDS):
            if c in (dest or "xyzw"):
                vu.vf[r[1]][k] = v[k]
        return None
    if name == "sq":
        r = reg(a[0])
        vu.stq(addr(a[1], vi), vf[r[1]], dest or "xyzw")
        return None
    if name == "ilw":
        r = reg(a[0])
        k = FIELDS.index(dest)
        vu.vi[r[1]] = int(vu.mem[addr(a[1], vi) & 1023][k]) & 0xffff
        return None
    if name == "isw":
        r = reg(a[0])
        ad = addr(a[1], vi) & 1023
        for k, c in enumerate(FIELDS):
            if c in dest:
                vu.mem[ad][k] = vi[r[1]] & 0xffff
        return None
    if name in ("iaddiu", "isubiu", "iaddi"):
        d, s1, imm = reg(a[0]), reg(a[1]), int(a[2], 0)
        v = vi[s1[1]] + (imm if name != "isubiu" else -imm)
        vu.vi[d[1]] = v & 0xffff
        return None
    if name in ("iadd", "isub", "iand", "ior"):
        d, s1, s2 = reg(a[0]), reg(a[1]), reg(a[2])
        x, y = vi[s1[1]], vi[s2[1]]
        v = {"iadd": x + y, "isub": x - y, "iand": x & y, "ior": x | y}[name]
        vu.vi[d[1]] = v & 0xffff
        return None
    if name == "mtir":
        d = reg(a[0])
        s1 = reg(a[1])
        k = FIELDS.index(s1[2])
        vu.vi[d[1]] = int(vf[s1[1]].view(np.uint32)[k]) & 0xffff
        return None
    if name == "fcand":
        d = reg(a[0])
        vu.vi[d[1]] = 1 if (vu.cf & int(a[1], 0)) else 0
        return None
    if name == "div":
        fs = reg(a[1])
        ft = reg(a[2])
        x = vf[fs[1]][FIELDS.index(fs[2])]
        y = vf[ft[1]][FIELDS.index(ft[2])]
        vu.q = F32(x / y) if y != 0 else F32(3.4e38)
        return None
    if name == "xtop":
        vu.vi[reg(a[0])[1]] = vu.top
        return None
    if name == "xgkick":
        vu.kicks.append(vi[reg(a[0])[1]])
        return None
    if name in ("ibne", "ibeq"):
        x, y = vi[reg(a[0])[1]], vi[reg(a[1])[1]]
        if (x != y) == (name == "ibne"):
            return labels[a[2]]
        return None
    if name == "b":
        return labels[a[0]]
    raise ValueError("op inferior: " + s)


def run_strict(vu, prog, labels, start=0, max_steps=200000):
    """Como run(), mas cada escrita so aparece depois da latencia (sem travas de hardware):
    FMAC/LQ/ILW 4 ciclos, DIV 7, flags de recorte 4, ACC e inteiros 1. Um programa que
    passa aqui nao depende das travas automaticas da VU."""
    pc = start
    pending = []          # (ciclo, tipo, chave, valor)
    cyc = 0
    pending_branch = None
    end_after = None
    while cyc < max_steps:
        for p in [p for p in pending if p[0] <= cyc]:
            _, kind, key, val = p
            if kind == "vf":
                vu.vf[key[0]][key[1]] = val
            elif kind == "vfraw":
                vu.vf[key[0]].view(np.uint32)[key[1]] = val
            elif kind == "acc":
                vu.acc[key] = val
            elif kind == "vi":
                vu.vi[key] = val
            elif kind == "q":
                vu.q = val
            elif kind == "cfshift":
                vu.cf = ((vu.cf << 6) | val) & 0xffffff
        pending = [p for p in pending if p[0] > cyc]
        up, lo, ebit = prog[pc]
        vf0, vi0, acc0, q0, cf0 = vu.vf.copy(), list(vu.vi), vu.acc.copy(), vu.q, vu.cf
        snap_vf, snap_vi = vu.vf.copy(), list(vu.vi)
        br = exec_lower(vu, lo, labels, snap_vf, snap_vi)
        lo_vf, lo_vi, lo_q, lo_cf = vu.vf.copy(), list(vu.vi), vu.q, vu.cf
        lo_name = lo.split()[0].split(".")[0]
        vu.vf[:] = vf0
        vu.vi[:] = vi0
        vu.q = q0
        vu.cf = cf0
        exec_upper(vu, up, snap_vf, acc0, q0)
        up_vf, up_acc, up_cf = vu.vf.copy(), vu.acc.copy(), vu.cf
        vu.vf[:] = vf0
        vu.acc[:] = acc0
        vu.cf = cf0
        lat_lo = 4 if lo_name in ("lq", "ilw") else 1
        for r in range(32):
            for k in range(4):
                a0 = vf0[r].view(np.uint32)[k]
                if lo_vf[r].view(np.uint32)[k] != a0:
                    pending.append((cyc + lat_lo, "vfraw", (r, k), lo_vf[r].view(np.uint32)[k]))
                if up_vf[r].view(np.uint32)[k] != a0:
                    pending.append((cyc + 4, "vfraw", (r, k), up_vf[r].view(np.uint32)[k]))
        if " ACC," in " " + up.split(None, 1)[-1][:4] or up.split()[-1].startswith("ACC"):
            for k in range(4):
                pending.append((cyc + 1, "acc", k, up_acc[k]))
        for r in range(16):
            if lo_vi[r] != vi0[r]:
                pending.append((cyc + lat_lo, "vi", r, lo_vi[r]))
        if lo_q != q0 or lo_name == "div":
            pending.append((cyc + 7, "q", 0, lo_q))
        if up.startswith("clipw"):
            pending.append((cyc + 4, "cfshift", 0, up_cf & 63))
        nxt = pc + 1
        if pending_branch is not None:
            nxt = pending_branch
            pending_branch = None
        if br is not None:
            pending_branch = br
        if end_after is not None:
            # esvazia o que falta
            for p in sorted(pending, key=lambda p: p[0]):
                _, kind, key, val = p
                if kind == "vfraw":
                    vu.vf[key[0]].view(np.uint32)[key[1]] = val
            return
        if ebit:
            end_after = True
        pc = nxt
        cyc += 1
    raise RuntimeError("laco sem fim")
