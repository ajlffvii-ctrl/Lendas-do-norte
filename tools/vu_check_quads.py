"""Confere o laco de quadrilateros (lote y = 4) no simulador, com as latencias da VU1: cada quadrilatero tem que dar os mesmos
vertices que os seus dois triangulos dao no laco comum de textura (y = 1): posicao na tela, cor, s t q, neblina e recorte.
uso: python3 tools/vu_check_quads.py src/vu1_draw.vsm"""
import sys
import numpy as np
import vu_sim
import vu_check as vc

F = np.float32
ORD = (1, 0, 2, 3)          # vertices do quadrilatero na ordem da faixa


def verts(n, rng):
    """n quadrilateros: posicao, luz somada, cor e u v de cada vertice"""
    out = []
    for q in range(n):
        for k in range(4):
            if rng.rand() < 0.12:
                p = (rng.uniform(-80, 80), rng.uniform(-40, 40), rng.uniform(-5, 5))
            else:
                p = (rng.uniform(-3, 3), rng.uniform(-2, 2), rng.uniform(-1, 1))
            out.append((p, [rng.uniform(0, 60) * (rng.rand() < 0.5) for _ in range(3)], [rng.uniform(0, 190) for _ in range(3)],
                        (rng.uniform(-3, 3), rng.uniform(-3, 3))))
    return out


def batch(tipo, vs, seed):
    mem = np.zeros((1024, 4), np.uint32)
    vc.consts(mem)
    vc.rng.seed(seed)
    vc.bones(mem)
    n = len(vs)
    vc.puti(mem, 272, (n, tipo, 0, 0))
    for k in range(5):
        mem[273 + k] = (0x1000 + k, 0x2000 + k, 0x3000 + k, 0x4000 + k)
    for i, (p, l, c, uv) in enumerate(vs):
        a = 278 + 4 * i
        vc.put(mem, a, (*p, 1.0)); vc.put(mem, a + 1, (*l, 1.0)); vc.put(mem, a + 2, (*c, 128.0)); vc.put(mem, a + 3, (*uv, 1.0, 0.0))
    return mem


def roda(prog, labels, mem):
    vu = vu_sim.VU()
    vu.mem = mem.copy()
    vu.top = 272
    vu_sim.run_strict(vu, prog, labels, 0)
    return vu


def main():
    prog, labels = vu_sim.parse(open(sys.argv[1]).read())
    bad = cortes = 0
    for trial in range(40):
        rng = np.random.RandomState(500 + trial)
        n = 13 if trial < 3 else rng.randint(1, 14)
        vs = verts(n, rng)
        q = roda(prog, labels, batch(4, [vs[4 * i + k] for i in range(n) for k in ORD], trial))
        assert q.kicks == [278 + 16 * n], q.kicks
        for i in range(n):                       # os dois triangulos de cada quadrilatero no laco comum
            idx = [4 * i + k for k in (0, 1, 2, 0, 2, 3)]
            t = roda(prog, labels, batch(1, [vs[j] for j in idx], trial))
            to, qo = 278 + 24 + 5, 278 + 16 * n + 5 + 12 * i
            for slot, k in enumerate(ORD):
                ref = to + 3 * {0: 0, 1: 1, 2: 2, 3: 5}[k]
                a, b = t.mem[ref:ref + 3], q.mem[qo + 3 * slot:qo + 3 * slot + 3]
                if not np.array_equal(a[0][:3], b[0][:3]) or not np.array_equal(a[1], b[1]) or not np.array_equal(a[2][:3], b[2][:3]):
                    bad += 1; print("vertice", trial, i, k, a, b)
                if (int(a[2][3]) ^ int(b[2][3])) & 0x7fff:
                    bad += 1; print("neblina", trial, i, k)
                adc = (int(b[2][3]) >> 15) & 1
                quer = 1 if slot < 2 else (int(t.mem[to + 3 * (2 if slot == 2 else 5) + 2][3]) >> 15) & 1
                cortes += slot >= 2 and quer
                if adc != quer:
                    bad += 1; print("adc", trial, i, slot, adc, quer)
    print("quadrilateros: %d diferencas (%d triangulos recortados nos testes)" % (bad, cortes))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
