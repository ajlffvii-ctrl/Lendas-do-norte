"""Confere os lotes de cenario (y = 1, 4, 5, 6 e 0) de ponta a ponta: os bytes que o src/vu1.c monta (compilado aqui com um PS2SDK de mentira,
tools/vu_pers.c) passam por um VIF1 em Python e o microprograma roda no simulador com as latencias de verdade. O resultado (posicao na tela,
profundidade, cor com a noite e os lampioes, s t q, neblina e recorte) e comparado com a conta feita em numpy com os vertices originais.
uso: python3 tools/vu_check_cena.py [src/vu1_draw.vsm]"""
import os
import sys
import numpy as np
import vu_sim
from vu_check_pers import RAIZ, roda_c, vif1

SAIDA = 215


def main():
    vsm = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, "src/vu1_draw.vsm")
    prog, labels = vu_sim.parse(open(vsm).read())
    b, p = roda_c("cena"), 0

    def ints(n):
        nonlocal p
        v = np.frombuffer(b, np.int32, n, p); p += 4 * n; return v

    def flt(*f):
        nonlocal p
        n = int(np.prod(f)); v = np.frombuffer(b, np.float32, n, p).reshape(f); p += 4 * n; return v.astype(np.float64)
    nf = int(ints(1)[0]); malhas = lotes = tot = ruins = cortes = 0; tipos = {}
    pior = dict(tela=0.0, z=0.0, cor=0.0, st=0.0, neblina=0.0)
    while nf:
        comp, modelo = (int(x) for x in ints(2)); faces = ints(nf * 2).reshape(nf, 2); nv = int((3 + faces[:, 0]).sum())
        V, view = flt(nv, 9), flt(3, 4); fa, fb, am, at, esc = flt(5)
        bq = int(ints(1)[0]); blk = np.frombuffer(b, np.uint32, bq * 4, p).reshape(bq, 4); p += bq * 16
        ini = np.concatenate([[0], np.cumsum(3 + faces[:, 0])[:-1]]); kind = [int(t) | (0x40 if q else 0) for q, t in faces]
        ordem = sorted(range(nf), key=lambda i: (kind[i], i)); pos = 0
        T, a = np.array([20.0, 30, 70]) * am + np.array([120.0, 60, 20]) * at * (1 - am), 1 - (1 - at) * (1 - am)      # a tinta do modelo e depois a da noite
        for _ in range(int(ints(1)[0])):
            qw = int(ints(1)[0]); dados = b[p:p + abs(qw) * 16]; p += abs(qw) * 16
            vu = vu_sim.VU(); vu.top = 272 if lotes & 1 else 648; vu.mem[:bq] = blk; vu.mem[272:] = 0xdeadbeef
            if qw > 0:
                assert vif1(vu.mem, dados, vu.top) == [(0x14, 0)]
            else:
                vu.mem[vu.top:vu.top - qw] = np.frombuffer(dados, np.uint32).reshape(-1, 4)
            n, y = int(vu.mem[vu.top][0]), int(vu.mem[vu.top][1]); tipos[y] = tipos.get(y, 0) + 1
            quad = y in (4, 6); por = 2 if y == 0 else 3; cab = 1 if y == 0 else 5
            usado = {0: 2, 1: 6, 4: 6, 5: 7, 6: 7}[y] + 4 * n
            assert usado <= SAIDA, usado
            vu_sim.run_strict(vu, prog, labels, 0)
            out = vu.top + SAIDA
            assert vu.kicks == [out], (vu.kicks, out)
            tag = vu.mem[out + cab - 1]; prim = (int(tag[1]) >> 15) & 0x7ff
            assert int(tag[0]) & 0x7fff == n and prim == (0x0B if y == 0 else 0x3C if quad else 0x3B), hex(prim)
            fim = out + cab + por * n
            assert (vu.mem[fim:vu.top + 376] == 0xdeadbeef).all(), "escreveu depois do fim"
            for f in range(n // (4 if quad else 3)):
                i = ordem[pos]; pos += 1
                assert faces[i][0] == quad and (faces[i][1] == 0) == (y == 0)
                nvf = 3 + quad; fora = []
                vs = V[ini[i]:ini[i] + nvf]
                for slot, k in enumerate((1, 0, 2, 3) if quad else (0, 1, 2)):
                    v = vs[k]; X = view[:, :3] @ v[:3] + view[:, 3]; z = X[2]; o = out + cab + por * (f * nvf + slot)
                    dentro = z > 0.25 and abs(X[0]) * 457 < 1600 * z and abs(X[1]) * 427 < 1600 * z; fora.append(not dentro)
                    folga = min(abs(z - 0.25), abs(1600 * z - abs(X[0]) * 457) / 1600, abs(1600 * z - abs(X[1]) * 427) / 1600)
                    fora[-1] = (fora[-1], folga < 2 * esc + 1e-4)
                    lam = v[8]
                    if comp and lam:
                        lam = int(lam * 127 / 255 + 0.5) * 255.0 / 127
                    C0 = v[3:6] * (1 - a) + T
                    K = lam * 0.9 * np.array([0.92, 0.57, 0.265])
                    C = np.minimum(C0 + K, 255)
                    if y == 0:
                        f0 = min(max(fa + fb * view[2, 3], 0), 1) if modelo else 0.0
                        C = C0 * (1 - f0) + np.array([150.0, 160, 170]) * f0
                    r = vu.mem[o + por - 1]; cor = vu.mem[o + por - 2].astype(np.int64)
                    if dentro and z > 0.3:
                        e = max(abs(int(np.int32(r[0])) - (2048 + 320 + 457 * X[0] / z) * 16), abs(int(np.int32(r[1])) - (2048 + 224 - 427 * X[1] / z) * 16))
                        lim = 1.5 + 16 * 457 * (esc * 0.9 if comp else 4e-4) * (1 + max(abs(X[0]), abs(X[1])) / z) / z; pior["tela"] = max(pior["tela"], e / lim); ruins += e > lim
                        Z = 16777215.0 * 0.25 / z; zz = int(r[2]) if y == 0 else int(r[2]) >> 4; e = abs(zz - Z) / Z; lim = 1e-4 + 1.5 / Z + esc * 1.5 / z
                        pior["z"] = max(pior["z"], e / lim); ruins += e > lim
                        if y:
                            F = min(max(255 * (1 - fa - fb * z), 0), 255); e = abs(((int(r[3]) >> 4) & 255) - F); pior["neblina"] = max(pior["neblina"], e); ruins += e > 1.3
                            st = vu.mem[o].view(np.float32).astype(np.float64); e = np.abs(st[:2] / st[2] - v[6:8]).max(); pior["st"] = max(pior["st"], e)
                            ruins += e > 4e-4; ruins += abs(st[2] * z - 1) > 1e-3 + 2 * esc / z
                            if e > 4e-4 or abs(st[2] * z - 1) > 1e-3 + 2 * esc / z:
                                print("st", malhas, y, e, st, v[6:8], z, abs(st[2] * z - 1), 1e-3 + 2 * esc / z)
                    e = np.abs(cor[:3] - np.floor(C + 1e-3)).max(); pior["cor"] = max(pior["cor"], e); ruins += e > 2; ruins += cor[3] != 128; ruins += cor[:3].max() > 255
                    if e > 2 or cor[3] != 128 or cor[:3].max() > 255:
                        print("cor", malhas, y, cor, C, C0, K)
                    tot += 1
                    adc = (int(r[3]) >> 15) & 1
                    if slot >= 2:
                        quer = any(x for x, _ in fora[-3:]); duvida = any(d for _, d in fora[-3:]); cortes += quer
                        if adc != quer and not duvida:
                            ruins += 1; print("recorte", malhas, y, f, slot, adc, quer)
                    elif quad or y == 0:
                        ruins += quad and adc != 1
            lotes += 1
        assert pos == nf, (pos, nf)
        malhas += 1; nf = int(ints(1)[0])
    print("cenario: %d malhas, %d lotes %s, %d vertices, %d triangulos recortados; pior erro (1 = limite): tela %.2f, z %.2f; cor %.0f; s t %.5f; neblina %.2f; ruins: %d" %
          (malhas, lotes, dict(sorted(tipos.items())), tot, cortes, pior["tela"], pior["z"], pior["cor"], pior["st"], pior["neblina"], ruins))
    sys.exit(1 if ruins else 0)


if __name__ == "__main__":
    main()
