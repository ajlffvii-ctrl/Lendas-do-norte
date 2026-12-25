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


def _val1(n, cells, r):
    """ruido 1D que repete, n amostras"""
    g = r.uniform(0, 1, cells)
    x = np.arange(n) * cells / n
    i = np.floor(x).astype(int); f = x - i; f = f * f * (3 - 2 * f)
    return g[i % cells] * (1 - f) + g[(i + 1) % cells] * f


def _val2(h, w, ch, cw, r):
    """ruido 2D que repete na horizontal"""
    g = r.uniform(0, 1, (ch + 1, cw))
    y = np.arange(h) * ch / h; x = np.arange(w) * cw / w
    iy = np.floor(y).astype(int); fy = (y - iy); fy = (fy * fy * (3 - 2 * fy))[:, None]
    ix = np.floor(x).astype(int); fx = (x - ix); fx = (fx * fx * (3 - 2 * fx))[None, :]
    a = g[iy][:, ix % cw]; b = g[iy][:, (ix + 1) % cw]; c = g[iy + 1][:, ix % cw]; d = g[iy + 1][:, (ix + 1) % cw]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def tex_nordico(n):
    """folha das casas (128x128, com recorte): 3 fileiras de taubilhas de madeira gasta, com pontas desiguais, e uma faixa
    entalhada (tranca nordica) para as tabuas do oitao, cumeeira e balcao. Tudo repete na horizontal"""
    ss = 8
    N = n * ss
    H = N // 4
    r = np.random.RandomState(21)
    out = np.zeros((N, N, 4))
    for row in range(3):
        rgb = np.zeros((H, N, 3)); al = np.zeros((H, N))
        # larguras das taubilhas: de 9 a 17 pixels do tamanho final
        ws = []
        while sum(ws) < n:
            ws.append(r.randint(9, 18))
        ws[-1] -= sum(ws) - n
        if ws[-1] < 7:
            w = ws.pop(); ws[-1] += w
        x = 0
        yy = np.arange(H)[:, None] / H
        for wpx in ws:
            w = wpx * ss
            tone = r.uniform(0.74, 1.18)
            hue = r.rand()
            base = np.array([118, 104, 88.0]) if hue < 0.5 else np.array([126, 100, 76.0]) if hue < 0.75 else np.array([108, 108, 98.0])
            base = base * tone
            grain = 0.80 + 0.36 * _val1(w, max(4, wpx), r)[None, :] * (0.75 + 0.5 * _val2(H, w, 5, 3, r))
            grain *= 0.90 + 0.2 * _val2(H, w, 14, 2, r)
            c = base[None, None, :] * grain[..., None]
            # luz de cima para baixo: sombra da fileira de cima e ponta clara gasta
            sh = 0.42 + 0.62 * np.clip((yy - 0.10) / 0.34, 0, 1) ** 0.8
            c = c * sh[..., None]
            bot = r.uniform(0.86, 0.985)
            slope = r.uniform(-0.05, 0.05)
            xx = (np.arange(w) / w)[None, :]
            edge = bot + slope * (xx - 0.5) - 0.05 * (np.abs(xx - 0.5) * 2) ** 6      # cantos comidos
            wear = np.clip(1 - np.abs(yy - (edge - 0.13)) / 0.07, 0, 1)
            c = c * (1 + 0.22 * wear[..., None])
            butt = (yy > edge - 0.075)
            c = np.where(butt[..., None], c * 0.40, c)                                # espessura da ponta, na sombra
            gap = (xx < 0.75 / wpx) | (xx > 1 - 0.75 / wpx)
            c = np.where(np.broadcast_to(gap, (H, w))[..., None], c * 0.30, c)        # fresta entre as tabuas
            a = np.broadcast_to(yy <= edge, (H, w)).astype(float)
            # racha de vez em quando
            if r.rand() < 0.3:
                cx = r.uniform(0.3, 0.7); cr = np.abs(xx - cx - 0.03 * np.sin(yy * 9)) < 0.5 / wpx
                c = np.where((cr & (yy > 0.35))[..., None], c * 0.45, c)
            rgb[:, x:x + w] = c; al[:, x:x + w] = a
            x += w
        moss = _val2(H, N, 4, 11, r) * 0.6 + _val2(H, N, 9, 29, r) * 0.4
        mk = np.clip((moss - 0.66) * 6, 0, 1)[..., None] * 0.75
        lum = rgb.mean(2, keepdims=True)
        rgb = rgb * (1 - mk) + (lum * np.array([0.78, 1.02, 0.42])) * mk
        out[row * H:(row + 1) * H, :, :3] = rgb
        out[row * H:(row + 1) * H, :, 3] = al * 255
    # faixa entalhada: tranca de duas fitas (seno) em relevo, com bordas
    yy = (np.arange(H)[:, None] + 0.5) / H
    xx = (np.arange(N)[None, :] + 0.5) / N
    k = 3                                                # voltas da tranca por repeticao
    ph = xx * 2 * np.pi * k
    mid, amp, wd = 0.5, 0.215, 0.085
    y1 = mid + amp * np.sin(ph); y2 = mid - amp * np.sin(ph)
    sl = np.sqrt(1 + (amp * np.cos(ph) * 2 * np.pi * k * 0.25) ** 2)       # largura constante na inclinacao (a faixa tem 1/4 da altura)
    d1 = (yy - y1) / sl; d2 = (yy - y2) / sl
    base = np.array([96, 62, 38.0])
    grain = 0.86 + 0.28 * _val2(H, N, 26, 8, r)
    c = np.broadcast_to(base * 0.42, (H, N, 3)) * grain[..., None]         # fundo escavado

    def ribbon(c, d, over):
        inside = np.abs(d) < wd
        t = np.clip(d / wd, -1, 1)
        lit = 1.18 - 0.42 * t - 0.25 * np.abs(t) ** 3                      # luz de cima
        groove = 1 - 0.35 * (np.abs(t) < 0.16)
        col = base[None, None, :] * (lit * groove * grain * 1.22)[..., None]
        shadow = (np.abs(d + 0.0) < wd * 1.55) & ~inside
        c = np.where((shadow & over)[..., None], c * 0.55, c)
        return np.where((inside & over)[..., None], col, c)
    full = np.ones((H, N), bool)
    c = ribbon(c, d1, full); c = ribbon(c, d2, full)
    over = np.broadcast_to(np.cos(ph) > 0, (H, N))                          # nos cruzamentos, uma passa por cima da outra
    alt = np.broadcast_to((np.floor(xx * 2 * k + 0.5).astype(int) % 2) == 0, (H, N))
    c = ribbon(c, d1, alt)
    # contas entre os cruzamentos
    for j in range(2 * k):
        cx = (j + 0.5) / (2 * k)
        rr = np.sqrt(((xx - cx) * 4) ** 2 + (yy - mid) ** 2)
        c = np.where((rr < 0.075)[..., None], base[None, None, :] * (1.25 - 2.0 * (yy - mid + 0.03))[..., None] * 1.05, c)
    for e0, e1 in ((0.0, 0.115), (0.885, 1.0)):                             # filetes de cima e de baixo
        inb = (yy >= e0) & (yy < e1)
        lit = 1.12 - 0.5 * (yy - e0) / (e1 - e0)
        c = np.where(np.broadcast_to(inb, (H, N))[..., None], base[None, None, :] * (lit * grain)[..., None] * 1.05, c)
    for e in (0.115, 0.885):
        c = np.where((np.abs(yy - e) < 0.018)[..., None] | np.zeros((H, N, 1), bool), c * 0.45, c)
    out[3 * H:, :, :3] = c
    out[3 * H:, :, 3] = 255
    out = np.clip(out, 0, 255)
    # reduz com media ponderada pelo alfa
    a = out[..., 3:4] / 255.0
    s = (out[..., :3] * a).reshape(n, ss, n, ss, 3).sum(axis=(1, 3))
    aa = a.reshape(n, ss, n, ss, 1).sum(axis=(1, 3))
    res = np.zeros((n, n, 4))
    res[..., :3] = s / np.maximum(aa, 1e-6)
    res[..., 3] = aa[..., 0] / (ss * ss) * 255
    return res


# ---------------- estradas e cemiterio ----------------
SS = 8                    # desenha 8 vezes maior e reduz pela media
ESTRADA_PAV = 1.262       # escala das pedras do calcamento na folha das estradas (o vertice usa 128 / escala)


def _photo(name, n=128):
    """foto CC0 de assets/textures em n x n, relativa a media (1 = cor media), com pouca variacao de cor"""
    from PIL import Image
    im = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "textures", name + ".png")).convert("RGB")
    im = np.asarray(im.resize((n, n), Image.LANCZOS), float)
    m = im.reshape(-1, 3).mean(0)
    lr = (im @ np.array([0.3, 0.59, 0.11]) / (m @ np.array([0.3, 0.59, 0.11])))[..., None]
    return np.clip(1 + (lr + 0.35 * (im / m - lr) - 1) * 1.2, 0.2, 2.0)


def _down(a):
    h, w = a.shape[:2]
    return a.reshape(h // SS, SS, w // SS, SS, *a.shape[2:]).mean(axis=(1, 3))


def _relief(h, k):
    """claridade de um relevo com a luz vindo de cima a esquerda"""
    gx = np.gradient(h, axis=1); gy = np.gradient(h, axis=0)
    return np.clip(1 + k * (gx + gy), 0.35, 1.8)


def _pebble(rgb, sh, cx, cy, rx, ry, a, tone, H):
    """pedrinha com luz e sombra em cima da terra (coordenadas da folha grande; repete na vertical)"""
    W = rgb.shape[1]
    R = int(max(rx, ry) * 1.6) + 3
    ys = np.arange(int(cy) - R, int(cy) + R + 1); xs = np.arange(max(0, int(cx) - R), min(W, int(cx) + R + 1))
    X, Y = np.meshgrid(xs - cx, ys - cy)
    c, s = np.cos(a), np.sin(a)
    u = (X * c + Y * s) / rx; v = (-X * s + Y * c) / ry
    d = np.sqrt(u * u + v * v)
    su = ((X - rx * 0.35) * c + (Y - ry * 0.45) * s) / (rx * 1.12); sv = (-(X - rx * 0.35) * s + (Y - ry * 0.45) * c) / (ry * 1.12)
    yy = ys % H
    ix = np.ix_(yy, xs)
    k = np.clip(1.25 - np.sqrt(su * su + sv * sv), 0, 1)[..., None]
    rgb[ix] = rgb[ix] * (1 - 0.55 * k)
    lit = np.clip(1.05 - 0.45 * d * d - 0.30 * (X / rx + Y / ry) * d, 0.45, 1.35)[..., None]
    m = np.clip((1 - d) * 4, 0, 1)[..., None]
    rgb[ix] = rgb[ix] * (1 - m) + np.asarray(tone) * lit * m
    sh[ix] = np.maximum(sh[ix], m[..., 0])


def tex_estrada(n):
    """folha das estradas (repete no sentido da estrada): 0-55 a beira (terra que acaba na grama, com pontas de capim e pedrinhas),
    56-91 o sulco das rodas, 92-127 uma fileira de pedras do calcamento. O que fica transparente deixa ver o chao de baixo.
    A beira e o sulco saem relativos a cor da terra (como a textura do leito, a cor vem do vertice): assim eles e o leito mudam
    juntos quando anoitece ou quando um lampiao ilumina"""
    N = n * SS
    r = np.random.RandomState(8)
    out = np.zeros((n, n, 4))
    base = np.array([128, 104, 72.0])
    dirt = _photo("dirt", n)
    big = np.repeat(np.repeat(dirt * base, SS, 0), SS, 1)
    v = np.arange(N) / N
    per = lambda f, s: sum(np.sin(2 * np.pi * (v * k + r_.uniform())) * r_.uniform(0.6, 1.0) / k ** 0.6 for r_ in (np.random.RandomState(s),) for k in f)
    # ---- beira
    W = 56 * SS
    X = np.arange(W)[None, :] / SS; Y = np.arange(N)[:, None] / SS
    b = 35 + 3.4 * per((1, 2, 3), 1) + 1.7 * per((5, 7, 11), 2) + 0.8 * per((17, 23, 31), 3)
    b = np.clip(b, 24, 50)[:, None]
    rgb = big[:, :W].copy()
    t = np.clip((X - (b - 22)) / 22, 0, 1)
    nz = np.repeat(np.repeat(_val2(n, 56, 32, 14, r), SS, 0), SS, 1); nz = 0.5 * nz + 0.5 * np.roll(nz[::-1], 300, 0)
    rgb *= (1 - 0.30 * t ** 1.5)[..., None]
    ol = np.clip((t - 0.35) * 1.4 + (nz - 0.55) * 1.6, 0, 0.75)[..., None]
    rgb = rgb * (1 - ol) + np.array([92, 92, 50.0]) * (0.75 + 0.5 * nz)[..., None] * ol         # capim rasteiro e folhas secas
    solid = np.zeros((N, W))
    for _ in range(26):
        y = r.uniform(0, N); xm = b[int(y), 0] * SS
        x = xm - abs(r.normal(0, 9)) * SS - 3 * SS
        if x < 2 * SS:
            continue
        q = r.uniform(1.0, 2.9) * SS
        _pebble(rgb, solid, x, y, q, q * r.uniform(0.6, 0.95), r.uniform(0, 3.1), np.array([134, 128, 118.0]) * r.uniform(0.78, 1.15), N)
    # o lado de dentro tambem e recortado torto, para nao aparecer uma linha reta entre a beira e o leito (que vai ate o pixel 13)
    ini = np.clip(6.0 + 2.0 * per((2, 3, 5), 11) + 1.3 * per((7, 11, 13), 12) + 0.8 * per((19, 23, 29), 13), 1.5, 10.5)[:, None]
    al = ((X < b) & (X > ini + 4.0 * (nz - 0.5))).astype(float)
    shade = np.ones((N, W))
    # pontas de capim: o recorte entra na terra e deixa ver a grama de baixo, com uma sombra fina ao lado
    def blade(x0, y0, ang, ln, w0):
        k = int(ln * SS)
        for i in range(k):
            f = i / k
            x = x0 - np.cos(ang) * ln * f; y = y0 + np.sin(ang) * ln * f + 1.8 * f * f * np.sign(ang + 1e-3)
            w = max(0.35, w0 * (1 - f)) * SS / 2
            xi, yi = int(x * SS), int(y * SS)
            xa, xb = max(0, int(xi - w)), min(W, int(xi + w) + 1)
            if xb <= xa:
                continue
            for q in range(int(-w), int(w) + 1):
                al[(yi + q) % N, xa:xb] = 0
            for q in range(int(w) + 1, int(w) + 1 + int(0.9 * SS)):
                shade[(yi + q) % N, xa:xb] = 0.62
    for _ in range(105):
        y0 = r.uniform(0, n)
        blade(b[int(y0 * SS) % N, 0] + r.uniform(0.5, 4), y0, r.uniform(-1.0, 1.0), r.uniform(4, 13), r.uniform(1.2, 2.3))
    for _ in range(7):                                   # tufos soltos na terra
        y0 = r.uniform(0, n); x0 = b[int(y0 * SS) % N, 0] - r.uniform(7, 19)
        for _ in range(r.randint(4, 8)):
            a = r.uniform(0, 2 * np.pi)
            blade(x0, y0, a, r.uniform(1.5, 4.2), 1.5)
    rgb *= shade[..., None]
    al = np.maximum(al, solid * (X < b + 3))
    out[:, :56, :3] = _down(rgb); out[:, :56, 3] = _down(al) * 255
    # ---- sulco
    W = 36 * SS
    X = np.arange(W)[None, :] / SS
    c = 18 + 1.2 * per((1, 2), 4)[:, None]
    p = np.exp(-((X - c) / 6.6) ** 2)
    rgb = big[:, 40 * SS:40 * SS + W].copy()
    st = np.repeat(np.repeat(_val2(n, 36, 9, 30, r), SS, 0), SS, 1); st = 0.5 * st + 0.5 * np.roll(st[::-1], 200, 0)
    rim = np.exp(-((np.abs(X - c) - 8.6) / 1.7) ** 2)
    rgb *= (1 - 0.36 * p + 0.07 * rim + 0.16 * (st - 0.5) * p)[..., None]
    wet = np.clip((nz[:, :W] - 0.62) * 5, 0, 1) * p
    rgb = rgb * (1 - 0.30 * wet)[..., None]
    solid = np.zeros((N, W))
    for _ in range(9):
        y = r.uniform(0, N); x = (18 + r.choice([-1, 1]) * r.uniform(9, 14)) * SS
        q = r.uniform(0.9, 1.9) * SS
        _pebble(rgb, solid, x, y, q, q * r.uniform(0.6, 0.95), r.uniform(0, 3.1), np.array([138, 132, 122.0]) * r.uniform(0.8, 1.1), N)
    lim = 11.0 + 2.2 * per((3, 5, 8), 6)[:, None] + 7 * (nz[:, :W] - 0.5)
    al = np.maximum((np.abs(X - c) < lim).astype(float), solid)
    out[:, 56:92, :3] = _down(rgb); out[:, 56:92, 3] = _down(al) * 255
    # ---- pedras do calcamento
    rock = np.repeat(np.repeat(_photo("rock", n)[:, 60:96], SS, 0), SS, 1)
    rgb = big[:, :W] * 0.45
    al = np.zeros((N, W)); Yp = np.arange(N) / SS
    hs = [34, 29, 36, 29]; y = 0.0
    for k, hh in enumerate(hs):
        cy = y + hh / 2; y += hh
        for part in ((0, 36),) if k != 2 else ((0, 17), (18, 36)):
            cx = (part[0] + part[1]) / 2 + r.uniform(-0.5, 0.5); rx = (part[1] - part[0]) / 2 - 1.5; ry = hh / 2 - 1.6
            dy = (Yp - cy + n / 2) % n - n / 2
            U = np.abs((X - cx) / rx); Vv = np.abs((dy[:, None] + (X - cx) * r.uniform(-0.09, 0.09)) / ry)
            e = r.uniform(3.0, 4.6)
            d = (U ** e + Vv ** e) ** (1 / e) + 0.05 * (nz[:, :W] - 0.5)
            m = np.clip((1.0 - d) * 9, 0, 1)
            hgt = np.sqrt(np.clip(1 - np.clip(d, 0, 1) ** 3.2, 0, 1)) * 9 * SS + rock.mean(2) * 1.5 * SS
            tone = np.array([[132, 127, 118], [126, 122, 116], [140, 128, 110], [120, 116, 106]][k % 4], float) * r.uniform(0.86, 1.12)
            c_ = tone * (0.55 + 0.45 * rock) * (_relief(hgt, 0.32) * (1.04 - 0.34 * np.clip(d, 0, 1) ** 4))[..., None]
            rgb = rgb * (1 - m[..., None]) + c_ * m[..., None]
            al = np.maximum(al, (d < 1.055).astype(float))        # um fio escuro em volta: a sombra no vao
    out[:, 92:, :3] = _down(rgb) * ESTRADA_PAV; out[:, 92:, 3] = _down(al) * 255
    out[:, :92, :3] *= 128.0 / base
    return out


RUNAS = [[((.2, 0), (.2, 1)), ((.2, .05), (.8, .3)), ((.2, .35), (.8, .6))],               # riscos de cada runa num quadro 1 x 1
         [((.2, 0), (.2, 1)), ((.2, 0), (.75, .25)), ((.75, .25), (.2, .5)), ((.2, .5), (.8, 1))],
         [((.5, 0), (.5, 1)), ((.1, .3), (.5, 0)), ((.9, .3), (.5, 0))],
         [((.2, 0), (.2, 1)), ((.8, 0), (.8, 1)), ((.2, .35), (.8, .65))],
         [((.5, 0), (.5, 1)), ((.15, .35), (.85, .65))],
         [((.2, 0), (.2, 1)), ((.2, 0), (.8, .25)), ((.8, .25), (.2, .5)), ((.2, .5), (.8, .75)), ((.8, .75), (.2, 1))],
         [((.5, 0), (.5, 1)), ((.1, .15), (.5, .55)), ((.9, .15), (.5, .55))],
         [((.2, 0), (.2, 1)), ((.8, 0), (.8, 1)), ((.2, .0), (.8, .5)), ((.8, 0), (.2, .5))],
         [((.5, 0), (.5, 1))],
         [((.2, 0), (.5, 1)), ((.5, 1), (.8, 0))]]


def tex_lapide(n):
    """folha do cemiterio (com recorte): 0,0 pedra com runas 44x84; 44,0 lapide 40x52; 84,0 tampa do tumulo grande 40x76;
    44,52 caveira 24x24; 0,86 grade de ferro 48x42; 50,78 pedra lisa 60x32; 50,112 friso de runas 60x14; 112,112 cinza neutro
    16x16 (pecas de cor chapada)"""
    from PIL import Image, ImageDraw
    N = n * SS
    r = np.random.RandomState(31)
    rock = np.repeat(np.repeat(_photo("rock", n), SS, 0), SS, 1)
    n1 = np.repeat(np.repeat(_val2(n, n, 9, 9, r), SS, 0), SS, 1)
    n2 = np.repeat(np.repeat(_val2(n, n, 30, 30, r), SS, 0), SS, 1)
    carve = Image.new("L", (N, N), 0); D = ImageDraw.Draw(carve)            # sulcos
    raised = Image.new("L", (N, N), 0); E = ImageDraw.Draw(raised)          # relevo para fora
    paint = Image.new("L", (N, N), 0); T = ImageDraw.Draw(paint)            # resto de tinta vermelha
    q = lambda *p: [(x * SS, y * SS) for x, y in p]

    def line(p, w=1.0, dr=None):
        (dr or D).line(q(*p), fill=255, width=max(1, int(w * SS)), joint="curve")

    def rune(k, cx, cy, h, a, w=0.8, tinta=True):
        """runa k centrada, com altura h, girada de a"""
        c, s_ = np.cos(a), np.sin(a)
        for (x0, y0), (x1, y1) in RUNAS[k % len(RUNAS)]:
            P_ = []
            for x, y in ((x0, y0), (x1, y1)):
                u, v = (x - .5) * h * 0.62, (y - .5) * h
                P_.append((cx + u * c - v * s_, cy + u * s_ + v * c))
            line(P_, w)
            if tinta:
                line(P_, w * 1.1, T)

    # A: serpente com runas dando a volta na pedra
    ang = np.linspace(0, 2 * np.pi, 121)
    def loop(d):
        x = 22 + (17.2 - d) * np.sign(np.cos(ang)) * np.abs(np.cos(ang)) ** 0.72
        y = 40 + (35.5 - d) * np.sign(np.sin(ang)) * np.abs(np.sin(ang)) ** 0.80
        return list(zip(x, y))
    for d in (0, 6.6):
        line(loop(d), 1.0); line(loop(d), 1.1, T)
    mid = np.array(loop(3.3)); seg = np.r_[0, np.cumsum(np.hypot(*np.diff(mid, axis=0).T))]
    for i, s_ in enumerate(np.arange(5, seg[-1] - 3, 4.3)):
        x, y = np.interp(s_, seg, mid[:, 0]), np.interp(s_, seg, mid[:, 1])
        x2, y2 = np.interp(s_ + .5, seg, mid[:, 0]), np.interp(s_ + .5, seg, mid[:, 1])
        if not (y > 66 and 10 < x < 34):
            rune(i * 7 + 3, x, y, 4.6, np.arctan2(y2 - y, x2 - x))
    # cabeca e cauda cruzadas embaixo
    E.ellipse([(12 * SS, 67 * SS), (22 * SS, 77 * SS)], fill=255); D.ellipse([(15.2 * SS, 69.6 * SS), (17.6 * SS, 72 * SS)], fill=255)
    line([(12, 74), (18, 74.5), (21, 78)], .9); line([(20, 70), (27, 66), (34, 72), (30, 78)], 1.6); line([(20, 70), (27, 66), (34, 72), (30, 78)], 1.2, T)
    # cruz com anel no meio
    def cruz(cx, cy, R, w):
        E.ellipse([((cx - R) * SS, (cy - R) * SS), ((cx + R) * SS, (cy + R) * SS)], outline=255, width=int(w * SS))
        for a in range(4):
            dx, dy = ((0, -1), (1, 0), (0, 1), (-1, 0))[a]
            L = R * 1.45 if a != 2 else R * 2.2
            px, py = -dy, dx
            E.polygon(q((cx + px * w * .55, cy + py * w * .55), (cx + dx * L + px * w * 1.1, cy + dy * L + py * w * 1.1),
                        (cx + dx * L - px * w * 1.1, cy + dy * L - py * w * 1.1), (cx - px * w * .55, cy - py * w * .55)), fill=255)
        line([(cx - R * 1.3, cy), (cx + R * 1.3, cy)], .5); line([(cx, cy - R * 1.3), (cx, cy + R * 2)], .5)
    cruz(22, 30, 6.2, 2.2)
    for k in range(3):
        rune(k + 1, 16 + 6 * k, 53, 6.0, 0, 1.0)

    # B: lapide de topo redondo
    x = 64 + 16.5 * np.cos(np.linspace(np.pi, 2 * np.pi, 40)); y = 20 + 16.5 * np.sin(np.linspace(np.pi, 2 * np.pi, 40))
    line([(47.5, 50), (47.5, 20), *zip(x, y), (80.5, 20), (80.5, 50)], 1.0)
    cruz(64, 17, 6.4, 2.3)
    for l, yy in enumerate((36.0, 41.6, 47.2)):
        for k in range(6):
            if r.rand() < 0.9:
                rune(int(r.randint(10)), 52.4 + 4.65 * k, yy, 4.2, 0, .75, False)

    # C: tampa do tumulo grande: espada em relevo e moldura de runas
    D.rectangle([(85.6 * SS, 1.6 * SS), (122.4 * SS, 74.4 * SS)], outline=255, width=int(1.0 * SS))
    D.rectangle([(91.4 * SS, 7.4 * SS), (116.6 * SS, 68.6 * SS)], outline=255, width=int(1.0 * SS))
    k = 0
    for yy in np.arange(10, 68, 4.6):
        for xx, a in ((88.6, 0), (119.4, np.pi)):
            rune(int(r.randint(10)), xx, yy, 3.9, a + np.pi / 2, .75); k += 1
    for xx in np.arange(95, 115, 4.6):
        for yy, a in ((4.6, 0), (71.6, np.pi)):
            rune(int(r.randint(10)), xx, yy, 3.9, a, .75)
    E.polygon(q((101.6, 27), (106.4, 27), (105.6, 60), (104, 65), (102.4, 60)), fill=255)          # lamina
    E.polygon(q((94.6, 23.6), (113.4, 23.6), (112.4, 27.4), (95.6, 27.4)), fill=255)                # guarda
    E.rectangle([(102.6 * SS, 14.5 * SS), (105.4 * SS, 24 * SS)], fill=255); E.ellipse([(101 * SS, 10.2 * SS), (107 * SS, 16 * SS)], fill=255)
    line([(104, 29), (104, 58)], .7)
    for s_ in (-1, 1):                                                                              # tranca dos lados da lamina
        t = np.linspace(0, 1, 60)
        for ph in (0, np.pi):
            line(list(zip(104 + s_ * (7.4 + 2.0 * np.sin(t * 3 * np.pi * 2 + ph)), 33 + 30 * t)), .8)

    # D: caveira
    E.ellipse([(48 * SS, 54 * SS), (64 * SS, 69 * SS)], fill=255); E.rounded_rectangle([(51 * SS, 65 * SS), (61 * SS, 74 * SS)], 2 * SS, fill=255)
    for xx in (52.6, 59.4):
        D.ellipse([((xx - 2.3) * SS, 60 * SS), ((xx + 2.3) * SS, 65.2 * SS)], fill=255)
    D.polygon(q((56, 65.4), (54.6, 68.4), (57.4, 68.4)), fill=255)
    for xx in (53, 55, 57, 59):
        line([(xx, 70.2), (xx, 73.6)], .5)

    # H: friso
    D.rectangle([(50 * SS, 113 * SS), (110 * SS, 125 * SS)], outline=255, width=int(.8 * SS))
    for k in range(10):
        rune(int(r.randint(10)), 53.6 + 5.9 * k, 119, 7.0, 0, .95)

    cv = np.asarray(carve, float) / 255; ra = np.asarray(raised, float) / 255; pt = np.asarray(paint, float) / 255
    def soft(a, k):
        for _ in range(k):
            a = (a + np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)) / 5
        return a
    cs, rs = soft(cv, 3), soft(ra, 7)
    hgt = rs * 11 - cs * 8 + rock.mean(2) * 5 + n2 * 3
    col = np.array([126, 124, 116.0]) * (0.50 + 0.50 * rock) * (0.80 + 0.36 * n1)[..., None]
    col = col * _relief(hgt, 0.30)[..., None] * (1 - 0.42 * soft(cv, 2))[..., None] * (1 + 0.12 * rs)[..., None]
    col = col * (1 - 0.55 * pt[..., None]) + np.array([104, 44, 34.0]) * (0.7 + 0.5 * n2)[..., None] * 0.55 * pt[..., None]
    # liquen claro, limo escuro escorrido e musgo embaixo
    li = np.clip((n2 - 0.74) * 6, 0, 1)[..., None] * 0.6
    col = col * (1 - li) + np.array([164, 160, 128.0]) * (0.8 + 0.3 * rock) * li
    st = np.repeat(np.repeat(_val2(n, n, 4, 40, r), SS, 0), SS, 1)
    col *= (1 - 0.30 * np.clip((st - 0.55) * 3, 0, 1))[..., None]
    Y, X = np.mgrid[0:N, 0:N] / SS
    foot = np.zeros((N, N))
    for x0, y0, x1, y1 in ((0, 0, 44, 84), (44, 0, 84, 52), (50, 78, 110, 110)):
        i = (X >= x0) & (X < x1) & (Y >= y0) & (Y < y1)
        foot[i] = ((Y[i] - y0) / (y1 - y0))
    mo = np.clip((foot - 0.62) * 2.4 + (n2 - 0.62) * 2.2, 0, 0.85) * (foot > 0)
    mo = np.maximum(mo, np.clip((n1 * n2 - 0.52) * 5, 0, 0.6))[..., None]
    col = col * (1 - mo) + np.array([72, 80, 44.0]) * (0.60 + 0.5 * rock) * mo
    out = np.zeros((n, n, 4)); out[..., :3] = _down(col); out[..., 3] = 255
    # E: grade de ferro com pontas de lanca
    g = Image.new("L", (N, N), 0); G = ImageDraw.Draw(g)
    for k in range(7):
        x = 3.6 + 6.8 * k
        G.rectangle([((x - .95) * SS, 93 * SS), ((x + .95) * SS, 127 * SS)], fill=255)
        G.polygon(q((x - 2.1, 93.4), (x, 87), (x + 2.1, 93.4), (x, 95)), fill=255)
    for yy in (97.5, 121.5):
        G.rectangle([(0, (yy - 1.0) * SS), (48 * SS, (yy + 1.0) * SS)], fill=255)
    for k in range(6):                                                       # voltas entre as barras
        x = 7.0 + 6.8 * k
        G.arc([((x - 2.6) * SS, 99 * SS), ((x + 2.6) * SS, 104.4 * SS)], 0, 360, fill=255, width=int(1.0 * SS))
    ga = _down(np.asarray(g, float) / 255)
    iron = np.array([58, 54, 54.0]) * (0.75 + 0.55 * _down(n2))[..., None]
    rust = np.clip((_down(n1) - 0.5) * 3, 0, .7)[..., None]
    iron = iron * (1 - rust) + np.array([92, 58, 38.0]) * rust
    i = np.s_[86:128, 0:48]
    out[i][..., :3] = iron[i]; out[i][..., 3] = np.clip(ga[i] * 1.5, 0, 1) * 255
    out[86:, 48:50, 3] = 0
    out[111:128, 111:128] = (128, 128, 128, 255)                              # vira 128 exato na paleta (build_textures)
    return out
