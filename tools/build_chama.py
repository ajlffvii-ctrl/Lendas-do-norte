"""Chamas das fogueiras e da forja: src/chama_data.c. Um fogo pequeno e simulado aqui (gas quente que sobe, com redemoinhos e
esfriamento) e vira 16 quadros de 64 x 128 que se repetem sem emenda. No jogo cada fogueira junta duas camadas desses quadros, em
tempos diferentes e uma delas espelhada, somadas a cena (game.c, draw_flames; plat_flame).

uso: python3 tools/build_chama.py [pasta_saida]     (PREVIEW=arquivo.png mostra os quadros)
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates, zoom

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 128, 256
QUADROS, EMENDA, PASSOS = 16, 6, 9            # quadros, quantos se misturam com os de antes do comeco, passos da simulacao por quadro


def simula(seed, inicio, larg, boi, cool, vort, sobe, turb):
    """temperatura (0 a 1) de cada quadro, comecando EMENDA quadros antes de inicio. sobe: ar que puxa o fogo para cima (sem ele a chama
    enrola em cogumelo); turb: redemoinhos que sobem junto e recortam as linguas"""
    r = np.random.RandomState(seed)
    T = np.zeros((H, W)); u = np.zeros((H, W)); v = np.zeros((H, W))
    yy, xx = np.mgrid[0:H, 0:W].astype(float)
    kx = np.fft.fftfreq(W)[None, :] * 2 * np.pi; ky = np.fft.fftfreq(H)[:, None] * 2 * np.pi
    k2 = kx * kx + ky * ky; k2[0, 0] = 1
    ru = [gaussian_filter(r.randn(W), 4) * 4 for _ in range(8)]; f = r.uniform(.03, .11, 8); p = r.uniform(0, 6.28, 8)
    psi = gaussian_filter(r.randn(1024, W), (9, 7), mode="wrap"); gy, gx = np.gradient(psi / psi.std()); tu, tv = gy * turb, -gx * turb
    y0 = H - 22; alto = np.clip((y0 - yy) / 40, 0, 1); ar = sobe * np.exp(-((xx - W / 2) / (larg * 1.25)) ** 2) * np.clip((y0 + 4 - yy) / 12, 0, 1); fecha = (xx - W / 2) * .004 * np.clip((y0 - yy) / 60, 0, 1)
    fora = []
    t0 = inicio - QUADROS * PASSOS
    for t in range(inicio + QUADROS * PASSOS):
        n = sum(np.sin(f[i] * t + p[i]) * ru[i] for i in range(8)) / 8
        fonte = np.exp(-np.abs((xx[0] - W / 2 - 3 * np.sin(t * .05 + seed)) / larg) ** 2.6) * (1 + .9 * n)
        T[y0:y0 + 5] = np.maximum(T[y0:y0 + 5], np.clip(fonte, 0, 1)[None, :])
        v -= boi * T * .32
        w = np.gradient(v, axis=1) - np.gradient(u, axis=0)
        gy, gx = np.gradient(np.abs(w)); m = np.sqrt(gx * gx + gy * gy) + 1e-5
        u += vort * (gy / m) * w; v -= vort * (gx / m) * w
        U = np.fft.fft2(u); Vv = np.fft.fft2(v); d = (kx * U + ky * Vv) / k2
        u = np.fft.ifft2(U - kx * d).real * .985; v = np.fft.ifft2(Vv - ky * d).real * .985
        o = int(t * sobe) % (1024 - H); q = T > .02
        c = [yy - (v + tv[o:o + H] * q * alto - ar), xx - (u + tu[o:o + H] * q * alto - fecha * q)]
        T, u, v = (map_coordinates(a, c, order=1, mode="constant") for a in (T, u, v))
        T = np.maximum(0, T - cool * (.25 + T * T))
        T[:3] = 0; T[-14:] = 0
        if t >= t0 and (t - t0) % PASSOS == 0:
            fora.append(T.copy())
    return fora


def rampa(h):
    P = [(0, (0, 0, 0)), (.10, (10, 1, 0)), (.24, (66, 13, 1)), (.42, (190, 60, 8)), (.60, (255, 136, 28)), (.78, (255, 204, 84)), (1.0, (255, 242, 188))]
    x = [q[0] for q in P]
    return np.stack([np.interp(h, x, [q[1][c] for q in P]) for c in range(3)], -1)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src")
    F = simula(3, 330, 30, .18, .024, .05, 1.5, 1.2)
    q = []
    for i in range(QUADROS):                      # os ultimos quadros viram, aos poucos, os que vinham antes do primeiro
        a = F[QUADROS + i]
        k = max(0.0, (i - (QUADROS - EMENDA)) / EMENDA)
        a = a * (1 - k) + F[i] * k
        b = a[H - 22 - 196:H - 18, 14:114]        # 200 x 100 em volta da chama
        b = np.clip(zoom(gaussian_filter(b, .6), (128 / b.shape[0], 64 / b.shape[1]), order=1) * 1.16, 0, 1)
        y = np.arange(128)[:, None]; x = np.arange(64)[None, :]
        b = b * np.clip(y / 10.0, 0, 1) * np.clip(np.minimum(x, 63 - x) / 7.0, 0, 1)
        pe = np.sqrt(((x - 31.5) / 27.0) ** 2 + (np.maximum(0, y - 98) / 28.0) ** 2)      # pe arredondado: sem corte reto embaixo
        b = b * np.where(y > 98, np.clip((1.0 - pe) / .42, 0, 1), 1.0) ** .8
        k = np.clip((b - .10) / .22, 0, 1); b = b * k * k * (3 - 2 * k)          # beira limpa, sem fumaca em brasa em volta
        q.append(np.uint8(np.round(b * 255)))
    q = np.array(q)
    pal = np.round(rampa(np.arange(256) / 255.0)).astype(int)
    L = ["/* gerado por tools/build_chama.py: quadros do fogo (o ponto e a temperatura) e a paleta, na ordem do GS (blocos de 8 trocados) */",
         '#include "chama_data.h"', "", "const unsigned int chama_pal[256] __attribute__((aligned(64))) = {"]
    gs = [0] * 256
    for k in range(256):
        gs[(k & ~0x18) | ((k & 0x08) << 1) | ((k & 0x10) >> 1)] = int(pal[k, 0] | pal[k, 1] << 8 | pal[k, 2] << 16 | 0x80 << 24)
    for i in range(0, 256, 8):
        L.append("    " + ", ".join("0x%08x" % v for v in gs[i:i + 8]) + ",")
    L += ["};", "const unsigned char chama_img[CHAMA_N][CHAMA_W * CHAMA_H] __attribute__((aligned(16))) = {"]
    for f in q:
        L.append("{")
        d = f.reshape(-1)
        for i in range(0, len(d), 64):
            L.append(",".join(str(v) for v in d[i:i + 64]) + ",")
        L.append("},")
    L.append("};")
    open(os.path.join(out, "chama_data.c"), "w").write("\n".join(L) + "\n")
    p = os.environ.get("PREVIEW")
    if p:
        s = Image.new("RGB", (64 * QUADROS, 128 * 2))
        for i, f in enumerate(q):
            a = pal[f].astype(float); b = pal[q[(i + 7) % QUADROS][:, ::-1]].astype(float)
            s.paste(Image.fromarray(np.uint8(a)), (i * 64, 0)); s.paste(Image.fromarray(np.uint8(np.clip(a + b, 0, 255))), (i * 64, 128))
        s.save(p)
    print("chamas: %d quadros, %d KB, brilho medio %.3f" % (len(q), q.size // 1024, q.mean() / 255))


if __name__ == "__main__":
    main()
