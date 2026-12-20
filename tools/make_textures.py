"""Gera as texturas do cenario (procedurais, sem arquivos de fora) -> src/tex_data.c

As texturas MODULAM a cor do vertice no GS (TFX=MODULATE: cor = textura * vertice / 128),
entao a media de cada textura fica perto de 128: a cor e a luz vem do vertice e a textura
so acrescenta o detalhe (veios da madeira, rachaduras da pedra, folhas da grama...).
Todas repetem sem emenda (ruido periodico feito por FFT).

uso: python3 tools/make_textures.py [pasta_saida]   (padrao: src)
     PREVIEW=arquivo.png  grava uma folha com todas as texturas para conferir
"""
import os
import sys
import numpy as np

RNG = np.random.default_rng(20261219)

# (nome, tamanho) na ordem dos ids do jogo (TX_* em src/tex.h; 0 = sem textura)
TEXTURES = [("grass", 128), ("dirt", 64), ("rock", 64), ("snow", 64), ("sand", 64), ("bark", 64),
            ("needles", 64), ("wood", 64), ("plank", 64), ("shingle", 64), ("masonry", 64),
            ("ruin", 64), ("water", 64)]


def pnoise(n, beta, sx=1.0, sy=1.0, seed=None):
    """ruido periodico n x n com espectro 1/f^beta (sx, sy esticam as frequencias)"""
    rng = RNG if seed is None else np.random.default_rng(seed)
    fy = np.fft.fftfreq(n)[:, None] * sy
    fx = np.fft.fftfreq(n)[None, :] * sx
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = 1.0 / f ** beta
    amp[0, 0] = 0.0
    ph = rng.uniform(0, 2 * np.pi, (n, n))
    z = np.real(np.fft.ifft2(amp * np.exp(1j * ph)))
    z -= z.mean()
    return z / (z.std() + 1e-9)


def blur(a, k=1):
    out = a.copy()
    for _ in range(k):
        out = (out + np.roll(out, 1, 0) + np.roll(out, -1, 0) + np.roll(out, 1, 1) + np.roll(out, -1, 1)) / 5.0
    return out


def strokes(n, count, length, angle, jitter, width=1, seed=None):
    """tracos curtos (laminas de grama, agulhas): +1 claro, -1 escuro"""
    rng = RNG if seed is None else np.random.default_rng(seed)
    a = np.zeros((n, n))
    for _ in range(count):
        x, y = rng.uniform(0, n, 2)
        ang = angle + rng.normal(0, jitter)
        s = rng.choice([-1.0, 1.0]) * rng.uniform(0.5, 1.0)
        L = length * rng.uniform(0.6, 1.3)
        for t in np.linspace(0, 1, int(L * 2) + 2):
            px, py = int(x + np.cos(ang) * L * t) % n, int(y + np.sin(ang) * L * t) % n
            fade = 1.0 - 0.5 * t
            a[py, px] += s * fade
            if width > 1:
                a[py, (px + 1) % n] += s * fade * 0.5
    return a


def to_rgb(lum, tint=(1.0, 1.0, 1.0), mean=128.0):
    """lum ~ media 0; devolve RGB com media ~mean e matiz leve"""
    rgb = np.stack([mean * (1.0 + lum) * t for t in tint], axis=-1)
    m = rgb.reshape(-1, 3).mean(0)
    rgb = rgb * (mean / m)[None, None, :] * np.array(tint)[None, None, :] / np.mean(tint)
    return np.clip(rgb, 0, 255)


def tex_grass(n):
    base = pnoise(n, 1.2) * 0.07 + pnoise(n, 0.6) * 0.04
    st = (strokes(n, 4200, 4, -1.3, 0.6, seed=1) + strokes(n, 2500, 3, 1.9, 0.6, seed=4)) * 0.10
    rgb = to_rgb(base + st)
    # manchas um pouco mais secas/amareladas (variacao de cor da tundra)
    patch = np.clip(pnoise(n, 2.2), -1.5, 1.5)
    rgb[..., 0] *= 1.0 + 0.035 * patch
    rgb[..., 2] *= 1.0 - 0.05 * patch
    flk = RNG.random((n, n)) > 0.994
    rgb[flk] = rgb[flk] * np.array([1.2, 1.18, 0.92])
    return rgb


def tex_dirt(n):
    lum = pnoise(n, 1.4) * 0.12 + pnoise(n, 0.4) * 0.05
    rgb = to_rgb(lum)
    # pedrinhas: pontos claros com sombra embaixo
    for _ in range(90):
        x, y = RNG.integers(0, n, 2)
        r = RNG.integers(1, 3)
        b = RNG.uniform(1.08, 1.25)
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r:
                    rgb[(y + dy) % n, (x + dx) % n] *= b
        rgb[(y + r + 1) % n, x % n] *= 0.7
    return rgb


def ridges(n, beta, sx=1.0, sy=1.0, seed=None):
    """linhas finas onde o ruido cruza zero (rachaduras, sulcos)"""
    z = pnoise(n, beta, sx, sy, seed)
    return np.exp(-(z / 0.12) ** 2)


def tex_rock(n):
    lum = pnoise(n, 1.7) * 0.16 + pnoise(n, 0.7) * 0.07
    lum -= ridges(n, 1.6) * 0.30 + ridges(n, 2.0) * 0.18
    rgb = to_rgb(lum)
    lich = pnoise(n, 2.4) > 1.3                      # liquen amarelado
    rgb[lich] = rgb[lich] * np.array([1.04, 1.06, 0.88])
    return rgb


def tex_snow(n):
    rgb = to_rgb(pnoise(n, 1.6) * 0.06 + pnoise(n, 0.5) * 0.02)
    sp = RNG.random((n, n)) > 0.995
    rgb[sp] *= 1.25
    return rgb


def tex_sand(n):
    y = np.arange(n)[:, None] * np.ones((1, n))
    rip = np.sin((y + pnoise(n, 2.0) * 4.0) * 2 * np.pi * 6 / n) * 0.05
    return to_rgb(rip + pnoise(n, 0.3) * 0.06 + pnoise(n, 1.5) * 0.05)


def tex_bark(n):
    # sulcos verticais (v = altura no tronco)
    lum = pnoise(n, 1.2, sx=1.0, sy=6.0) * 0.20
    lum -= ridges(n, 1.0, sx=1.0, sy=8.0) * 0.45
    lum += pnoise(n, 0.5) * 0.05
    return to_rgb(lum)


def tex_needles(n):
    lum = strokes(n, 1800, 6, 0.9, 0.35, width=2, seed=2) * 0.16
    lum += strokes(n, 900, 5, 2.2, 0.35, seed=3) * 0.12
    lum = blur(lum, 1) * 0.9 + pnoise(n, 1.5) * 0.08
    rgb = to_rgb(lum)
    tips = RNG.random((n, n)) > 0.985
    rgb[tips] = rgb[tips] * np.array([1.05, 1.15, 1.0])
    return rgb


def wood_grain(n, along_u=True):
    # veios ao longo de u (madeira deitada) ou de v (tabuas de pe)
    if along_u:
        lum = pnoise(n, 1.0, sx=10.0, sy=0.6) * 0.14
        lum += np.sin(np.arange(n)[:, None] * 2 * np.pi * 9 / n + pnoise(n, 1.5, sx=6.0, sy=1.0) * 2.0) * 0.06
    else:
        lum = pnoise(n, 1.0, sx=0.6, sy=10.0) * 0.14
        lum += np.sin(np.arange(n)[None, :] * 2 * np.pi * 9 / n + pnoise(n, 1.5, sx=1.0, sy=6.0) * 2.0) * 0.06
    return lum


def tex_wood(n):
    lum = wood_grain(n, True)
    # nos da madeira
    for _ in range(3):
        x, y = RNG.integers(0, n, 2)
        yy, xx = np.mgrid[0:n, 0:n]
        dx = (xx - x + n // 2) % n - n // 2
        dy = (yy - y + n // 2) % n - n // 2
        d = np.sqrt((dx / 2.2) ** 2 + dy ** 2)
        lum -= np.exp(-(d / 1.6) ** 2) * 0.5
    return to_rgb(lum, tint=(1.02, 1.0, 0.97))


def tex_plank(n):
    lum = wood_grain(n, False)
    x = np.arange(n)[None, :] * np.ones((n, 1))
    w = n / 4
    edge = np.minimum(x % w, w - x % w)
    lum -= np.exp(-(edge / 0.9) ** 2) * 0.55                # vao entre as tabuas
    lum += (np.floor(x / w) % 2) * 0.05
    return to_rgb(lum)


def tex_shingle(n):
    yy, xx = np.mgrid[0:n, 0:n].astype(float)
    rows = 6
    h = n / rows
    r = np.floor(yy / h)
    fy = (yy % h) / h                                        # 0 = topo da fileira, 1 = borda de baixo
    off = (r % 2) * (n / 8)
    w = n / 4
    col_ = np.floor((xx + off) / w)
    fx = ((xx + off) % w) / w
    lum = 0.12 * (fy - 0.5)                                  # cada telha clareia para a borda
    lum -= np.exp(-((1.0 - fy) / 0.08) ** 2) * 0.0
    lum -= np.exp(-(fy / 0.12) ** 2) * 0.45                  # sombra da fileira de cima
    lum -= np.exp(-(np.minimum(fx, 1 - fx) / 0.05) ** 2) * 0.35   # fresta entre telhas
    rnd = np.random.default_rng(7).uniform(-0.08, 0.08, (rows + 1, 8))
    lum += rnd[r.astype(int) % (rows + 1), col_.astype(int) % 8]
    lum += wood_grain(n, False) * 0.6
    return to_rgb(lum)


def blocks(n, rows, cols, mortar, rough, seed):
    yy, xx = np.mgrid[0:n, 0:n].astype(float)
    h = n / rows
    r = np.floor(yy / h)
    off = (r % 2) * (n / cols / 2)
    w = n / cols
    c = np.floor(((xx + off) % n) / w)
    fy = (yy % h)
    fx = ((xx + off) % w)
    d = np.minimum(np.minimum(fy, h - fy), np.minimum(fx, w - fx))
    d = d + pnoise(n, 1.8, seed=seed) * rough
    lum = -np.exp(-(np.maximum(d, 0) / mortar) ** 2) * 0.42
    rnd = np.random.default_rng(seed).uniform(-0.12, 0.12, (rows + 1, cols + 2))
    lum += rnd[r.astype(int) % (rows + 1), c.astype(int) % (cols + 2)]
    lum += 0.10 * np.clip(d / (h * 0.5), 0, 1)              # pedra mais clara no meio (volume)
    return lum


def tex_masonry(n):
    lum = blocks(n, 4, 3, 1.3, 1.2, 11) + pnoise(n, 1.5) * 0.10 - ridges(n, 2.0) * 0.12
    return to_rgb(lum)


def tex_ruin(n):
    lum = blocks(n, 3, 2, 1.6, 2.2, 13) + pnoise(n, 1.4) * 0.14 - ridges(n, 1.8) * 0.2
    rgb = to_rgb(lum)
    moss = pnoise(n, 2.3, seed=21) > 0.9                   # musgo
    rgb[moss] = rgb[moss] * np.array([0.93, 1.06, 0.88])
    return rgb


def tex_metal(n):
    """reflexo de metal polido (matcap): o s,t vem da normal em espaco de camera. Ceu claro em cima,
    linha escura do horizonte, chao quente e escuro embaixo, dois brilhos fortes e borda mais clara."""
    rng = np.random.RandomState(11)
    v, u = np.mgrid[0:n, 0:n] + 0.5
    x = u / n * 2 - 1
    y = 1 - v / n * 2
    r2 = np.minimum(x * x + y * y, 0.999)
    sc = np.where(x * x + y * y > 0.999, np.sqrt(0.999 / np.maximum(x * x + y * y, 1e-9)), 1.0)
    x, y = x * sc, y * sc
    z = np.sqrt(1 - x * x - y * y)
    rx, ry, rz = 2 * z * x, 2 * z * y, 2 * z * z - 1          # reflexo da direcao de vista
    sky = 150 + 95 * np.clip(ry, 0, 1) ** 0.6
    ground = 122 - 34 * np.clip(-ry, 0, 1) ** 0.7
    k = np.clip((ry + 0.1) / 0.2, 0, 1)
    k = k * k * (3 - 2 * k)
    lum = ground * (1 - k) + sky * k
    lum -= 30 * np.exp(-((ry + 0.02) / 0.07) ** 2)                      # horizonte (contraste de cromado)
    lum += 120 * np.exp(-(((rx + 0.45) ** 2 + (ry - 0.55) ** 2) / 0.03))   # luz principal
    lum += 70 * np.exp(-(((rx - 0.75) ** 2 + (ry - 0.15) ** 2) / 0.02))    # luz de recorte
    lum += 35 * (x * x + y * y) ** 3                                    # borda (fresnel)
    lum += rng.normal(0, 4, (n, n))                                     # grao escovado
    lum = np.clip(lum * 0.78, 20, 255)
    tint_t = np.stack([0.95 + 0 * lum, 0.98 + 0 * lum, 1.04 + 0 * lum], -1)     # ceu frio
    tint_g = np.stack([1.06 + 0 * lum, 0.98 + 0 * lum, 0.9 + 0 * lum], -1)      # chao quente
    t = tint_g * (1 - k[..., None]) + tint_t * k[..., None]
    return np.clip(lum[..., None] * t, 0, 255)


def tex_water(n):
    lum = pnoise(n, 2.2, sx=1.0, sy=2.5) * 0.06 + ridges(n, 1.8, sx=1.0, sy=2.0) * 0.08
    return to_rgb(lum, tint=(0.97, 1.0, 1.03))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "src"
    texs = []
    for name, n in TEXTURES:
        rgb = globals()["tex_" + name](n)
        texs.append((name, n, np.clip(np.round(rgb), 0, 255).astype(np.uint8)))
    lines = ["/* gerado por tools/make_textures.py: texturas procedurais do cenario (RGBA 32 bits, A = 0x80) */",
             '#include "tex.h"', ""]
    for name, n, rgb in texs:
        px = rgb.reshape(-1, 3).astype(np.uint32)
        vals = px[:, 0] | (px[:, 1] << 8) | (px[:, 2] << 16) | (0x80 << 24)
        lines.append("static const unsigned int tx_%s[%d] __attribute__((aligned(16))) = {" % (name, n * n))
        for i in range(0, len(vals), 8):
            lines.append("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",")
        lines.append("};")
    lines.append("")
    lines.append("const TexImage tex_images[TX_COUNT] = {")
    lines.append("    { 0, 0, 0 },")
    for name, n, _ in texs:
        lines.append("    { %d, %d, tx_%s }," % (n, n, name))
    lines.append("};")
    open(os.path.join(out, "tex_data.c"), "w").write("\n".join(lines) + "\n")
    prev = os.environ.get("PREVIEW")
    if prev:
        from PIL import Image
        S = Image.new("RGB", (len(texs) * 136, 290), (40, 40, 40))
        for i, (name, n, rgb) in enumerate(texs):
            im = Image.fromarray(rgb).resize((128, 128), Image.NEAREST)
            S.paste(im, (i * 136, 0))
            t = np.tile(rgb, (2, 2, 1))
            S.paste(Image.fromarray(t).resize((128, 128)), (i * 136, 150))
        S.save(prev)
    print("texturas:", ", ".join("%s %dx%d" % (nm, n, n) for nm, n, _ in texs))


if __name__ == "__main__":
    main()


# ---------------- folhagem com recorte (alfa): cachos de folhas e galho de pinheiro ----------------
def _ss_draw(n, ss, fn, seed):
    """desenha em ss vezes o tamanho (antisserrilhado) e reduz; fn(draw, N, rng) desenha RGBA"""
    from PIL import Image, ImageDraw
    N = n * ss
    im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    fn(ImageDraw.Draw(im), N, np.random.default_rng(seed))
    a = np.asarray(im.resize((n, n), Image.LANCZOS), float)
    return a


def _leaf(draw, cx, cy, ln, wd, ang, col):
    t = np.linspace(0, 1, 9)
    half = wd * np.sin(np.pi * t) ** 0.8 * (1.0 - 0.35 * t)
    ca, sa = np.cos(ang), np.sin(ang)
    pts = []
    for s_, h in zip(t, half):
        pts.append((cx + ca * s_ * ln - sa * h, cy + sa * s_ * ln + ca * h))
    for s_, h in zip(t[::-1], half[::-1]):
        pts.append((cx + ca * s_ * ln + sa * h, cy + sa * s_ * ln - ca * h))
    draw.polygon(pts, fill=col)


def tex_leaves(n):
    """cacho de folhas largas (carvalho/arbusto) que enche o quadro, com borda recortada"""
    def fn(d, N, r):
        c = N / 2
        # galhinhos
        for k in range(5):
            a = -np.pi / 2 + r.uniform(-1.1, 1.1)
            d.line([(c, N * 0.98), (c + np.cos(a) * N * 0.35, N * 0.98 + np.sin(a) * N * 0.55)],
                   fill=(70, 52, 34, 255), width=max(2, N // 90))
        for k in range(520):
            # posicao dentro de um contorno arredondado e irregular
            for _ in range(20):
                x, y = r.uniform(0.04, 0.96) * N, r.uniform(0.04, 0.96) * N
                rr = np.hypot(x - c, (y - c) * 1.05) / (N * 0.47)
                ang = np.arctan2(y - c, x - c)
                if rr < 0.92 + 0.08 * np.sin(ang * 7 + 1.3):
                    break
            depth = k / 520.0                        # as ultimas ficam por cima e mais claras
            top = 1.0 - y / N
            g = r.uniform(0.85, 1.15)
            base = np.array([52, 96, 38]) * (0.62 + 0.45 * depth + 0.18 * top) * g
            if r.random() < 0.12:
                base = base * np.array([1.12, 1.05, 0.72])     # folhas amareladas
            ln = N * r.uniform(0.055, 0.085)
            _leaf(d, x, y, ln, ln * 0.42, r.uniform(0, 2 * np.pi), tuple(np.clip(base, 0, 255).astype(int)) + (255,))
    return _ss_draw(n, 4, fn, 11)


def tex_pinebr(n):
    """galho de pinheiro visto de cima: raiz na esquerda (u = 0), ponta na direita; afina para a ponta"""
    def fn(d, N, r):
        cy = N / 2
        L = N * 0.97
        d.line([(0, cy), (L, cy)], fill=(74, 56, 38, 255), width=max(3, N // 60))
        # raminhos laterais com agulhas
        for k in range(44):
            s0 = r.uniform(0.03, 0.95)
            x0 = s0 * L
            half = N * 0.47 * (1.0 - 0.72 * s0) * r.uniform(0.75, 1.0)
            side = 1 if k % 2 else -1
            x1, y1 = x0 + half * 0.55, cy + side * half
            d.line([(x0, cy), (x1, y1)], fill=(66, 52, 36, 255), width=max(2, N // 110))
            m = int(22 * (1.0 - 0.5 * s0)) + 8
            for j in range(m):
                t = j / m
                px, py = x0 + (x1 - x0) * t, cy + (y1 - cy) * t
                for sd in (-1, 1):
                    a = np.arctan2(y1 - cy, x1 - x0) + sd * r.uniform(0.6, 1.0)
                    ln = N * r.uniform(0.05, 0.085) * (1.0 - 0.4 * t)
                    g = r.uniform(0.8, 1.2) * (0.75 + 0.35 * t)
                    col = np.clip(np.array([34, 70, 40]) * g, 0, 255).astype(int)
                    d.line([(px, py), (px + np.cos(a) * ln, py + np.sin(a) * ln)], fill=tuple(col) + (255,),
                           width=max(3, N // 90))
        # agulhas na ponta do eixo
        for j in range(60):
            t = j / 60
            px = t * L
            for sd in (-1, 1):
                a = sd * r.uniform(0.5, 1.0)
                ln = N * r.uniform(0.04, 0.07) * (1.0 - 0.5 * t)
                col = np.clip(np.array([38, 78, 44]) * r.uniform(0.85, 1.2), 0, 255).astype(int)
                d.line([(px, cy), (px + np.cos(a) * ln, cy + np.sin(a) * ln)], fill=tuple(col) + (255,),
                       width=max(3, N // 90))
    return _ss_draw(n, 4, fn, 12)


def tex_tuft(n):
    """tufo de capim visto de lado: laminas finas saindo da base (v = 1 embaixo), pontas mais claras"""
    def fn(d, N, r):
        for k in range(70):
            x0 = N * r.uniform(0.15, 0.85)
            h = N * r.uniform(0.45, 0.97)
            lean = N * r.uniform(-0.28, 0.28)
            w = N * r.uniform(0.018, 0.032)
            g = r.uniform(0.75, 1.2)
            dry = r.random() < 0.15
            base = np.array([70, 98, 40]) if not dry else np.array([120, 112, 62])
            m = 6
            for j in range(m):
                t0, t1 = j / m, (j + 1) / m
                ya, yb = N - h * t0, N - h * t1
                xa, xb = x0 + lean * t0 ** 1.6, x0 + lean * t1 ** 1.6
                wa, wb = w * (1 - t0), w * (1 - t1) + 0.5
                col = np.clip(base * g * (0.7 + 0.5 * t1), 0, 255).astype(int)
                d.polygon([(xa - wa, ya), (xa + wa, ya), (xb + wb, yb), (xb - wb, yb)], fill=tuple(col) + (255,))
    return _ss_draw(n, 4, fn, 21)


def tex_flowers(n):
    """capim mais baixo com flores do campo (brancas, amarelas e roxas) nas pontas"""
    def fn(d, N, r):
        cols = [(236, 236, 228), (232, 204, 70), (150, 110, 196), (236, 236, 228)]
        for k in range(40):
            x0 = N * r.uniform(0.12, 0.88)
            h = N * r.uniform(0.3, 0.7)
            lean = N * r.uniform(-0.15, 0.15)
            w = N * r.uniform(0.014, 0.024)
            col = np.clip(np.array([74, 100, 42]) * r.uniform(0.8, 1.15), 0, 255).astype(int)
            d.polygon([(x0 - w, N), (x0 + w, N), (x0 + lean + 0.6, N - h), (x0 + lean - 0.6, N - h)], fill=tuple(col) + (255,))
        for k in range(14):
            x0 = N * r.uniform(0.15, 0.85)
            h = N * r.uniform(0.45, 0.8)
            lean = N * r.uniform(-0.12, 0.12)
            d.line([(x0, N), (x0 + lean, N - h)], fill=(66, 92, 40, 255), width=max(2, N // 70))
            c = cols[k % len(cols)]
            rr = N * r.uniform(0.035, 0.055)
            cx, cy = x0 + lean, N - h
            for p in range(5):
                a = p * 2 * np.pi / 5 + r.uniform(0, 1)
                px, py = cx + np.cos(a) * rr * 0.6, cy + np.sin(a) * rr * 0.6
                d.ellipse([px - rr * 0.5, py - rr * 0.5, px + rr * 0.5, py + rr * 0.5], fill=c + (255,))
            d.ellipse([cx - rr * 0.3, cy - rr * 0.3, cx + rr * 0.3, cy + rr * 0.3], fill=(220, 170, 40, 255))
    return _ss_draw(n, 4, fn, 22)


def tex_bushleaf(n):
    """arbusto: folhas pequenas e densas, algumas frutinhas vermelhas"""
    def fn(d, N, r):
        c = N / 2
        for k in range(700):
            for _ in range(20):
                x, y = r.uniform(0.03, 0.97) * N, r.uniform(0.03, 0.97) * N
                rr = np.hypot(x - c, (y - c) * 1.1) / (N * 0.48)
                ang = np.arctan2(y - c, x - c)
                if rr < 0.9 + 0.1 * np.sin(ang * 9 + 0.7):
                    break
            depth = k / 700.0
            top = 1.0 - y / N
            base = np.array([58, 92, 40]) * (0.6 + 0.45 * depth + 0.15 * top) * r.uniform(0.85, 1.15)
            ln = N * r.uniform(0.04, 0.06)
            _leaf(d, x, y, ln, ln * 0.45, r.uniform(0, 2 * np.pi), tuple(np.clip(base, 0, 255).astype(int)) + (255,))
        for k in range(16):
            x, y = r.uniform(0.2, 0.8) * N, r.uniform(0.2, 0.8) * N
            rr = N * 0.022
            d.ellipse([x - rr, y - rr, x + rr, y + rr], fill=(170, 34, 30, 255))
            d.ellipse([x - rr * 0.4, y - rr * 0.6, x, y - rr * 0.2], fill=(230, 120, 110, 255))
    return _ss_draw(n, 4, fn, 31)


def tex_ivy(n):
    """hera que repete sem emenda: cipos finos e folhas de 3 a 5 pontas, cobrindo ~70% (para paredes e musgo)"""
    def fn(d, N, r):
        def wrap(f):
            for ox in (-N, 0, N):
                for oy in (-N, 0, N):
                    f(ox, oy)
        # cipos
        for k in range(7):
            x, y = r.uniform(0, N), r.uniform(0, N)
            a = r.uniform(-np.pi, np.pi)
            pts = [(x, y)]
            for _ in range(14):
                a += r.uniform(-0.5, 0.5)
                x += np.cos(a) * N * 0.05; y += np.sin(a) * N * 0.05
                pts.append((x, y))
            wrap(lambda ox, oy: d.line([(px + ox, py + oy) for px, py in pts], fill=(62, 48, 30, 255), width=max(2, N // 110)))
        for k in range(150):
            x, y = r.uniform(0, N), r.uniform(0, N)
            depth = k / 150.0
            ln = N * r.uniform(0.07, 0.11)
            ang = r.uniform(0, 2 * np.pi)
            nl = int(r.integers(3, 6))
            base = np.array([46, 82, 34]) * (0.62 + 0.5 * depth) * r.uniform(0.82, 1.18)
            if r.uniform() < 0.15:
                base = base * np.array([1.15, 1.05, 0.8])     # algumas mais amareladas
            colr = tuple(np.clip(base, 0, 255).astype(int)) + (255,)
            vein = tuple(np.clip(base * 1.35, 0, 255).astype(int)) + (255,)
            def leaf(ox, oy):
                for j in range(nl):
                    aa = ang + (j - (nl - 1) / 2) * (1.25 if nl == 3 else 0.85)
                    l2 = ln * (1.0 if j == (nl - 1) // 2 else 0.72)
                    _leaf(d, x + ox, y + oy, l2, l2 * 0.55, aa, colr)
                d.line([(x + ox, y + oy), (x + ox + np.cos(ang) * ln * 0.8, y + oy + np.sin(ang) * ln * 0.8)],
                       fill=vein, width=max(1, N // 200))
            wrap(leaf)
    return _ss_draw(n, 4, fn, 53)


def tex_clouds(n):
    """nuvens que repetem sem emenda (ruido por FFT): retorna so o alfa 0..255"""
    r = np.random.default_rng(41)
    f = np.fft.fftfreq(n)[:, None] ** 2 + np.fft.fftfreq(n)[None, :] ** 2
    f[0, 0] = 1
    spec = (r.normal(size=(n, n)) + 1j * r.normal(size=(n, n))) / f ** 1.1
    spec[0, 0] = 0
    a = np.real(np.fft.ifft2(spec))
    a = (a - a.mean()) / a.std()
    a = np.clip((a - 0.15) * 0.75, 0, 1) ** 0.8          # ceu aberto entre as nuvens
    return a * 255.0
