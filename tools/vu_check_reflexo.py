"""Confere os lacos de skinning com textura no simulador: reflexo (lote y = 2) e textura propria das roupas
(y = 3). A mesma geometria passada pelo laco comum de skinning (sem neblina) tem que dar a mesma posicao na
tela, a mesma cor e o mesmo bit ADC; s, t e q sao conferidos com a conta feita aqui em numpy.
uso: python3 tools/vu_check_reflexo.py src/vu1_draw.vsm"""
import sys
import numpy as np
import vu_sim
import vu_check as vc

F = np.float32


def make(n, y, seed):
    rng = np.random.RandomState(seed)
    mem = np.zeros((1024, 4), np.uint32)
    vc.consts(mem, fog_near=1e7, fog_far=2e7)
    vc.rng.seed(seed)
    vc.bones(mem)
    base = 272
    vc.puti(mem, base, (n, y, 0, 0))
    vstart = base + 2
    if y in (2, 3):
        for k in range(5):
            mem[base + 1 + k] = (0x1000 + k, 0x2000 + k, 0x3000 + k, 0x4000 + k)
        vstart = base + 6
        if y == 2:
            vc.put(mem, base + 6, (0.5, -0.5, 0.5, 0.0))
            vstart = base + 7
    else:
        mem[base + 1] = (0x11112222, 0x33334444, 0x55556666, 0x77778888)
    for i in range(n):
        a = vstart + 4 * i
        if rng.rand() < 0.15:
            p = (rng.uniform(-80, 80), rng.uniform(-40, 40), rng.uniform(-5, 5))
        else:
            p = (rng.uniform(-3, 3), rng.uniform(-2, 2), rng.uniform(-1, 1))
        vc.put(mem, a, (p[0], p[1], p[2], rng.uniform(0, 1)))
        nn = rng.normal(size=3); nn /= np.linalg.norm(nn)
        vc.put(mem, a + 1, (nn[0], nn[1], nn[2], rng.uniform(0.2, 0.6)))
        vc.put(mem, a + 2, (rng.uniform(0, 255), rng.uniform(0, 255), rng.uniform(0, 255), 128.0))
        b0, b1 = 9 + 4 * rng.randint(6), 9 + 4 * rng.randint(6)
        if y == 3:
            uvr = np.random.RandomState(seed * 977 + i)
            vc.put(mem, a + 3, (uvr.uniform(0, 1), uvr.uniform(0, 1), 0.0, 0.0))
            mem[a + 3][2:] = (b0, b1)
        else:
            vc.puti(mem, a + 3, (b0, b1, 0, 0))
    return mem, vstart


def check(prog, labels, tipo):
    total = 0
    for trial in range(16):
        n = 3 * np.random.RandomState(trial).randint(1, 17)
        seed = 1000 + trial
        res = {}
        for y in (0, tipo):
            mem, vstart = make(n, y, seed)
            vu = vu_sim.VU()
            vu.mem = mem.copy()
            vu.top = 272
            vu_sim.run_strict(vu, prog, labels, 0)
            res[y] = (vu, mem, vstart)
        v0, m0, s0 = res[0]
        v2, m2, s2 = res[tipo]
        o0 = s0 + 4 * n
        o2 = s2 + 4 * n
        assert v0.kicks == [o0] and v2.kicks == [o2], (v0.kicks, v2.kicks, o0, o2)
        bad = 0
        for q in range(5):
            if not np.array_equal(v2.mem[o2 + q], m2[272 + 1 + q]):
                bad += 1; print("cabecalho", q)
        for i in range(n):
            rgba0 = v0.mem[o0 + 1 + 2 * i].astype(np.int64)
            xyz0 = v0.mem[o0 + 1 + 2 * i + 1].astype(np.int64)
            st = v2.mem[o2 + 5 + 3 * i].view(F)[:3]
            rgba2 = v2.mem[o2 + 5 + 3 * i + 1].astype(np.int64)
            xyz2 = v2.mem[o2 + 5 + 3 * i + 2].astype(np.int64)
            if not np.array_equal(rgba0, rgba2):
                bad += 1; print("rgba", i, rgba0, rgba2)
            behind = int(xyz0[2]) >= (1 << 31)   # atras da camera (recortado de qualquer jeito)
            if not np.array_equal(xyz0[:2], xyz2[:2]) or (not behind and abs((int(xyz2[2]) >> 4) - int(xyz0[2])) > 1):
                bad += 1; print("xyz", i, xyz0[:3], xyz2[:3])
            if i % 3 == 2 and (int(xyz0[3]) & 0x8000) != (int(xyz2[3]) & 0x8000):
                bad += 1; print("adc", i, hex(int(xyz0[3])), hex(int(xyz2[3])))
            # s, t, q esperados
            a = s2 + 4 * i
            nrm = m2[a + 1].view(F)[:3].astype(np.float64)
            b0 = int(m2[a + 3][2 if tipo == 3 else 0])
            cols = [m2[b0 + k].view(F).astype(np.float64) for k in range(4)]
            nv = cols[0][:3] * nrm[0] + cols[1][:3] * nrm[1] + cols[2][:3] * nrm[2]
            p = m2[a].view(F)[:3].astype(np.float64)
            b1 = int(m2[a + 3][3 if tipo == 3 else 1]); w = float(m2[a].view(F)[3])
            c1 = [m2[b1 + k].view(F).astype(np.float64) for k in range(4)]
            V0 = cols[0][:3] * p[0] + cols[1][:3] * p[1] + cols[2][:3] * p[2] + cols[3][:3]
            V1 = c1[0][:3] * p[0] + c1[1][:3] * p[1] + c1[2][:3] * p[2] + c1[3][:3]
            V = V1 + (V0 - V1) * w
            q = 1.0 / V[2]
            exp = np.array([(0.5 + 0.5 * nv[0]) * q, (0.5 - 0.5 * nv[1]) * q, q])
            if tipo == 3:
                uv = m2[a + 3].view(F)[:2].astype(np.float64)
                exp = np.array([uv[0] * q, uv[1] * q, q])
            if not np.allclose(st, exp, rtol=2e-4, atol=1e-5):
                bad += 1; print("stq", i, st, exp)
            f = (int(xyz2[3]) >> 4) & 0xff
            if f != 255 and not behind:
                bad += 1; print("fog", i, f)
        total += bad
        print("%s n=%2d: %s" % ("reflexo" if tipo == 2 else "roupa", n, "ok" if bad == 0 else "%d diferencas" % bad))
    return total


def main():
    prog, labels = vu_sim.parse(open(sys.argv[1]).read())
    total = check(prog, labels, 2) + check(prog, labels, 3)
    print("TOTAL de diferencas:", total)
    sys.exit(1 if total else 0)


if __name__ == "__main__":
    main()
