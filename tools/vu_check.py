"""Confere o microprograma novo contra o antigo no simulador (tools/vu_sim.py).

Monta lotes de teste (com e sem textura, vertices dentro e fora da tela), roda os dois
programas e compara a saida enviada ao GS. Diferencas permitidas:
  - neblina F (formula nova a*z+b): ate 1 unidade
  - bit ADC dos 2 primeiros vertices de cada triangulo (o GS so olha o 3o, que dispara o desenho)
uso: python3 tools/vu_check.py antigo.vsm novo.vsm
"""
import sys
import numpy as np
import vu_sim

rng = np.random.RandomState(3)
F = np.float32


def consts(mem, near=0.25, fog_near=40.0, fog_far=90.0):
    fx, fy, cx, cy, guard = 300.0, 260.0, 320.0, 224.0, 1600.0
    zmax = 16777215.0
    k = 1.0 / (fog_far - fog_near)
    c = np.zeros(36, F)
    light = np.array([0.3, 0.8, -0.5], F)
    light /= np.linalg.norm(light)
    c[0:3] = light
    c[3] = 0.62
    c[4:7] = (150, 160, 170)
    c[8], c[9], c[10] = fog_near, k, 255.0
    c[12], c[13], c[14] = fx / guard, fy / guard, -1.0
    c[18] = 2 * near
    c[20], c[21] = fx, -fy
    c[23] = -255.0 * k
    c[26] = zmax * near
    c[28], c[29] = 2048 + cx, 2048 + cy
    c[31] = 255.0 * (1.0 + fog_near * k)
    c[32:36] = (200, 40, 40, 0.3)
    mem[0:9] = c.reshape(9, 4).view(np.uint32)


def put(mem, a, v):
    mem[a] = np.array(v, F).view(np.uint32)


def puti(mem, a, v):
    mem[a] = np.array(v, np.int32).view(np.uint32)


def bones(mem, n=6):
    for b in range(n):
        ang = rng.uniform(-3, 3)
        c, s = np.cos(ang), np.sin(ang)
        # coluna = (linha de cada eixo); camera olhando +z, objeto a frente
        cols = [(c, 0.1 * b, -s, 0), (0.05, 1.0, 0.02, 0), (s, -0.03, c, 0),
                (rng.uniform(-6, 6), rng.uniform(-3, 3), rng.uniform(2, 60), 1)]
        for k in range(4):
            put(mem, 9 + 4 * b + k, cols[k])


def vert_pos():
    if rng.rand() < 0.15:     # fora da tela / atras da camera
        return (rng.uniform(-80, 80), rng.uniform(-40, 40), rng.uniform(-5, 5), 1)
    return (rng.uniform(-3, 3), rng.uniform(-2, 2), rng.uniform(-1, 1), 1)


def batch(textured, n, new):
    mem = np.zeros((1024, 4), np.uint32)
    consts(mem)
    bones(mem)
    base = 272
    if not textured:
        puti(mem, base, (n, 0, 0, 0))
        mem[base + 1] = (0x11112222, 0x33334444, 0x55556666, 0x77778888)
        for i in range(n):
            a = base + 2 + 4 * i
            p = vert_pos()
            put(mem, a, (p[0], p[1], p[2], rng.uniform(0, 1)))
            nn = rng.normal(size=3)
            nn /= np.linalg.norm(nn)
            put(mem, a + 1, (nn[0], nn[1], nn[2], rng.uniform(0.2, 0.6)))
            put(mem, a + 2, (rng.uniform(0, 255), rng.uniform(0, 255), rng.uniform(0, 255), 128.0 if new else 0.0))
            puti(mem, a + 3, (9 + 4 * rng.randint(6), 9 + 4 * rng.randint(6), 0, 0))
    else:
        puti(mem, base, (n, 1, 0, 0))
        hq = 5 if new else 3
        for k in range(hq):
            mem[base + 1 + k] = (0x1000 + k, 0x2000 + k, 0x3000 + k, 0x4000 + k)
        for i in range(n):
            a = base + 1 + hq + 4 * i
            p = vert_pos()
            put(mem, a, (p[0], p[1], p[2], 1.0))
            put(mem, a + 1, (0, 0, 0, 1.0))
            put(mem, a + 2, (rng.uniform(0, 255), rng.uniform(0, 255), rng.uniform(0, 255), 128.0 if new else 0.0))
            u, v = rng.uniform(-30, 30), rng.uniform(-30, 30)
            if new:
                put(mem, a + 3, (u, v, 1.0, 0.0))
            else:
                put(mem, a + 3, (0.0, 0.0, u, v))
    return mem


def run(text, mem, strict=False):
    prog, labels = vu_sim.parse(text)
    vu = vu_sim.VU()
    vu.mem = mem.copy()
    vu.top = 272
    (vu_sim.run_strict if strict else vu_sim.run)(vu, prog, labels, 0)
    return vu


def compare(old, new, textured, n, mo, mn):
    base = 272
    o_out = base + (4 if textured else 2) + 4 * n
    n_out = base + (6 if textured else 2) + 4 * n
    assert old.kicks == [o_out] and new.kicks == [n_out], (old.kicks, new.kicks)
    hdr = 3 if textured else 1
    nhdr = 5 if textured else 1
    per = 3 if textured else 2
    bad = 0
    a, b = old.mem, new.mem
    for q in range(nhdr):     # cabecalho copiado da entrada
        if not np.array_equal(b[n_out + q], mn[base + 1 + q]):
            bad += 1
            print("cabecalho", q)
    for i in range(n):
        for k in range(per):
            ad = o_out + hdr + per * i + k
            bd = n_out + nhdr + per * i + k
            x, y = a[ad].astype(np.int64), b[bd].astype(np.int64)
            if k == per - 1:            # XYZ(F)2
                if not np.array_equal(x[:3], y[:3]):
                    bad += 1
                    print("xyz", i, x[:3], y[:3])
                xw, yw = int(x[3]) & 0xffff, int(y[3]) & 0xffff
                if i % 3 == 2 and (xw & 0x8000) != (yw & 0x8000):
                    bad += 1
                    print("adc", i, hex(xw), hex(yw))
                if textured and abs(((xw >> 4) & 0xff) - ((yw >> 4) & 0xff)) > 1:
                    bad += 1
                    print("fog", i, hex(xw), hex(yw))
            elif textured and k == 0:   # ST Q
                xf, yf = a[ad].view(F)[:3], b[bd].view(F)[:3]
                if not np.allclose(xf, yf, rtol=1e-6, atol=0):
                    bad += 1
                    print("stq", i, xf, yf)
            else:                       # RGBAQ
                if not np.array_equal(x, y):
                    bad += 1
                    print("rgba", i, x, y)
    return bad


def main():
    old = open(sys.argv[1]).read()
    new = open(sys.argv[2]).read()
    total = 0
    for textured in (False, True):
        for trial in range(12):
            n = 3 * rng.randint(1, 17 if textured else 20)
            seed = rng.randint(1 << 30)
            np.random.seed(seed)
            st = rng.get_state()
            mo = batch(textured, n, False)
            rng.set_state(st)
            mn = batch(textured, n, True)
            vo, vn = run(old, mo), run(new, mn, strict=True)
            bad = compare(vo, vn, textured, n, mo, mn)
            total += bad
            print("%s n=%2d: %s" % ("textura " if textured else "skinning", n, "ok" if bad == 0 else "%d diferencas" % bad))
    print("TOTAL de diferencas:", total)
    sys.exit(1 if total else 0)


if __name__ == "__main__":
    main()
