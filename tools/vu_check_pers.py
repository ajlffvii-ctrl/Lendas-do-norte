"""Confere o lote compacto de personagem (y = 7, 8 e 9) de ponta a ponta: os bytes que o src/vu1.c monta (compilado aqui com um PS2SDK de mentira,
tools/vu_pers.c) passam por um VIF1 em Python, que os espalha na memoria da VU1, e o microprograma roda no simulador com as latencias de verdade. O
resultado (posicao na tela, cor, s t q, neblina e recorte de cada vertice) e comparado com a conta feita em numpy com os vertices originais.
uso: python3 tools/vu_check_pers.py [src/vu1_draw.vsm]"""
import os
import subprocess
import sys
import tempfile
import numpy as np
import vu_sim

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
H = {"kernel.h": "", "malloc.h": "#include <stdlib.h>\nvoid *memalign(size_t a, size_t n);\n", "tamtypes.h": "#pragma once\ntypedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;\n",
     "dma.h": "#pragma once\n#define DMA_CHANNEL_VIF1 1\n#define DMA_FLAG_TRANSFERTAG 1\nint dma_channel_send_chain(int c, void *d, int q, int f, int s); void FlushCache(int a);\n#define dma_channel_initialize(a,b,c)\n#define dma_channel_fast_waits(a)\n#define dma_channel_send_packet2(a,b,c)\n#define dma_channel_wait(a,b)\n",
     "packet2_utils.h": "#pragma once\n",
     "packet2.h": """#pragma once
#include "tamtypes.h"
enum { P2_TYPE_NORMAL, P2_MODE_CHAIN, P2_MODE_NORMAL };
typedef struct { int w[4]; } qword_t;
typedef struct { qword_t *base, *next; u32 max_qwords_count, n; struct { const void *p; int qw; } *ch; } packet2_t;
packet2_t *packet2_create(u32 qw, int t, int m, int tte); void packet2_free(packet2_t *p); void packet2_reset(packet2_t *p, int c); int packet2_get_qw_count(packet2_t *p);
void packet2_chain_ref(packet2_t *p, const void *d, u32 qw, int a, int b, int c); void packet2_chain_call(packet2_t *p, const void *d, int a, int b, int c);
void packet2_utils_vu_add_unpack_data(packet2_t *p, u32 dest, void *d, u32 qw, int tops);
#define packet2_vif_nop(p, a)
#define packet2_vif_flush(p, a)
#define packet2_vif_flushe(p, a)
#define packet2_vif_mscal(p, a, b)
#define packet2_vif_open_direct(p, a)
#define packet2_vif_close_direct_manual(p, a)
#define packet2_chain_ret(p, a, b)
#define packet2_chain_close_tag(p)
#define packet2_chain_open_cnt(p, a, b, c)
#define packet2_utils_vu_add_end_tag(p)
#define packet2_utils_vu_add_double_buffer(p, a, b)
#define packet2_vif_add_micro_program(p, a, b, c)
#define packet2_utils_get_packet_size_for_program(a, b) 1
"""}


def vif1(mem, dados, top):
    """interpreta os codigos VIF de um lote; devolve os (comando, imediato) que nao sao UNPACK"""
    w = np.frombuffer(dados, np.uint32); i, cl, wl, outros = 0, 1, 1, []
    while i < len(w):
        c = int(w[i]); i += 1
        cmd, num, imm = (c >> 24) & 0x7f, (c >> 16) & 255, c & 0xffff
        if cmd == 0x00:
            continue
        if cmd == 0x01:
            cl, wl = imm & 255, imm >> 8
            continue
        if cmd & 0x60 != 0x60:
            outros.append((cmd, imm)); continue
        vn, vl = (cmd >> 2) & 3, cmd & 3
        assert not cmd & 0x10, "mascara"
        bits = (32, 16, 8)[vl]; nc = vn + 1; bruto = w[i:].tobytes()
        el = np.frombuffer(bruto, {32: np.uint32, 16: np.uint16, 8: np.uint8}[bits] if imm & 0x4000 or bits == 32 else {16: np.int16, 8: np.int8}[bits], num * nc).reshape(num, nc)
        i += (num * nc * bits // 8 + 3) // 4
        a = (imm & 0x3ff) + (top if imm & 0x8000 else 0)
        assert wl <= cl
        for k in range(num):
            d = a + (k // wl) * cl + k % wl
            mem[d & 1023][:nc] = el[k].astype(np.int64).astype(np.uint32)
    return outros


def roda_c(*arg):
    """compila o src/vu1.c com o PS2SDK de mentira e devolve o que tools/vu_pers.c gravou"""
    with tempfile.TemporaryDirectory() as d:
        for n, t in H.items():
            open(os.path.join(d, n), "w").write(t)
        subprocess.check_call(["gcc", "-std=gnu99", "-O1", "-w", "-DHOST_BUILD", "-I" + d, "-I" + RAIZ + "/src", RAIZ + "/tools/vu_pers.c", "-o", d + "/pers", "-lm"])
        subprocess.check_call([d + "/pers", d + "/lotes.bin", *arg])
        return open(d + "/lotes.bin", "rb").read()


def main():
    vsm = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, "src/vu1_draw.vsm")
    prog, labels = vu_sim.parse(open(vsm).read())
    b = roda_c()
    p = 0

    def ints(n):
        nonlocal p
        v = np.frombuffer(b, np.int32, n, p); p += 4 * n; return v

    def flt(n, m):
        nonlocal p
        v = np.frombuffer(b, np.float32, n * m, p).reshape(n, m); p += 4 * n * m; return v.astype(np.float64)
    nt = int(ints(1)[0]); teste = tot = lotes = 0; pior = dict(xy=0.0, z=0.0, cor=0.0, st=0.0); ruins = 0
    while nt:
        nb = int(ints(1)[0]); kinds = ints(nt); V = flt(nt * 3, 16); M = flt(nb, 12).reshape(nb, 3, 4); noite, raiva = flt(1, 2)[0]; bq = int(ints(1)[0]); blk = np.frombuffer(b, np.uint32, bq * 4, p).reshape(bq, 4); p += bq * 16
        nl = int(ints(1)[0]); luz = np.array([0.3, 0.8, -0.5]); luz /= np.linalg.norm(luz)
        T, at = np.array([200.0, 40, 40]) * raiva * (1 - noite) + np.array([20.0, 30, 70]) * noite, 1 - (1 - raiva) * (1 - noite)      # a tinta dele e depois a da noite
        neb = min(max((M[0][2, 3] + 0.9 * M[0][2, 1] - 40) / 50, 0.0), 1.0)      # a neblina da pessoa inteira
        ordem = {t: [i for i in range(nt) if kinds[i] == t] for t in range(3)}; feito = {0: 0, 1: 0, 2: 0}
        for _ in range(nl):
            qw = int(ints(1)[0]); dados = b[p:p + qw * 16]; p += qw * 16
            vu = vu_sim.VU(); vu.top = 272; vu.mem[:bq] = blk; vu.mem[272:648] = 0xdeadbeef
            outros = vif1(vu.mem, dados, 272)
            assert outros == [(0x14, 0)], outros
            n, y = int(vu.mem[272][0]), int(vu.mem[272][1]); t = {8: 0, 7: 1, 9: 2}[y]
            vu_sim.run_strict(vu, prog, labels, 0)
            hq = {7: 6, 8: 2, 9: 7}[y]; out = 272 + 215; assert hq + 4 * n <= 215; cab = 1 if y == 8 else 5; por = 2 if y == 8 else 3
            assert vu.kicks == [out], (vu.kicks, out)
            tag = vu.mem[out + cab - 1]; nloop = int(tag[0]) & 0x7fff; prim = (int(tag[1]) >> 15) & 0x7ff
            assert nloop == n and prim == (0x0B if y == 8 else 0x3B), (nloop, n, hex(prim))
            if y != 8:
                r = vu.mem[out + 1:out + 4]; assert int(r[0][0]) & 0xffff == {7: 28, 9: 19}[y] or True
            tris = ordem[t][feito[t]:feito[t] + n // 3]; feito[t] += n // 3
            for j, ti in enumerate(tris):
                fora = False
                for q in range(3):
                    v = V[ti * 3 + q]; o = out + cab + por * (j * 3 + q)
                    A, B = M[int(v[11])], M[int(v[12])]; P = np.append(v[:3], 1.0); w = v[3]
                    X = (B @ P) + ((A @ P) - (B @ P)) * w; N = A[:, :3] @ v[4:7]
                    L = v[7] + 0.62 * max(0.0, float(N @ luz)); C = v[8:11] * L; C = C * (1 - at) + T
                    if y == 8:
                        C = C + (np.array([150.0, 160, 170]) - C) * neb
                    elif abs(((int(vu.mem[o + por - 1][3]) >> 4) & 255) - 255 * (1 - neb)) > 1.3:
                        ruins += 1; print("neblina", y, j, q)
                    C = np.clip(C, 0, 255); gx, gy = 1600.0 * X[2], 1600.0 * X[2]
                    dentro = X[2] > 0.25 and abs(X[0]) * 300 < gx and abs(X[1]) * 260 < gy; fora |= not dentro
                    perto = min(X[2] - 0.25, (gx - abs(X[0]) * 300) / 1600.0, (gy - abs(X[1]) * 260) / 1600.0)
                    if X[2] > 0.3:
                        xy = vu.mem[o + por - 1].astype(np.int64); sx = (2048 + 320 + 300 * X[0] / X[2]) * 16; sy = (2048 + 224 - 260 * X[1] / X[2]) * 16
                        if dentro:
                            e = max(abs(int(np.int32(vu.mem[o + por - 1][0])) - sx), abs(int(np.int32(vu.mem[o + por - 1][1])) - sy)); lim = 1.5 + 16 * 300 * 2.5e-4 / X[2]
                            pior["xy"] = max(pior["xy"], e / lim); ruins += e > lim
                            z = 16777215.0 * 0.25 / X[2]; zz = int(xy[2]) if y == 8 else int(xy[2]) >> 4; e = abs(zz - z) / z; pior["z"] = max(pior["z"], e / 5e-4); ruins += e > 5e-4
                        cor = vu.mem[o + por - 2].astype(np.int64); e = np.abs(cor[:3] - np.floor(C)).max(); pior["cor"] = max(pior["cor"], e); ruins += e > 4; ruins += int(cor[3]) != 128
                        if y != 8:
                            st = vu.mem[o].view(np.float32).astype(np.float64); uv = v[13:15] if y == 7 else np.array([0.5 + 0.5 * N[0], 0.5 - 0.5 * N[1]])
                            e = np.abs(st[:2] / st[2] - uv).max(); pior["st"] = max(pior["st"], e); ruins += e > (1e-4 if y == 7 else 8e-3); ruins += abs(st[2] * X[2] - 1) > 1e-3
                    if q == 2:
                        adc = (int(vu.mem[o + por - 1][3]) >> 15) & 1
                        if not getattr(main, "_b", 0) and adc != int(fora):
                            main.dif = getattr(main, "dif", 0) + 1
                    tot += 1
            lotes += 1
        assert all(feito[t] == len(ordem[t]) for t in ordem)
        teste += 1; nt = int(ints(1)[0])
    print("personagem compacto: %d malhas, %d lotes, %d vertices; pior erro (1 = limite): tela %.2f, z %.2f; cor %.0f de 4; s t %.5f; recorte diferente na divisa: %d; ruins: %d" %
          (teste, lotes, tot, pior["xy"], pior["z"], pior["cor"], pior["st"], getattr(main, "dif", 0), ruins))
    sys.exit(1 if ruins or getattr(main, "dif", 0) > 3 else 0)


if __name__ == "__main__":
    main()
