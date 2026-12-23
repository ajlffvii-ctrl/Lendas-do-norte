"""Icone do jogo salvo no Memory Card -> src/icon_data.c

Gera os dois arquivos que o navegador do PS2 le na pasta do jogo salvo:
  - icon.sys  (964 bytes): titulo em Shift-JIS, cores do fundo e luzes
  - lendas.ico: modelo 3D (uma placa com duas faces) e textura 128x128 (ABGR1555, sem compressao)
O desenho da textura e feito aqui (escudo de madeira com o aro dourado, como o do heroi, sobre um ceu noturno).

uso: python3 tools/build_icon.py [pasta_saida]
"""
import math
import os
import struct
import sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))


def sjis(text):
    """so letras maiusculas, digitos e espaco, em largura cheia (2 bytes cada, byte alto primeiro)"""
    out = b""
    for ch in text:
        if "A" <= ch <= "Z":
            code = 0x8260 + ord(ch) - ord("A")
        elif "0" <= ch <= "9":
            code = 0x824F + ord(ch) - ord("0")
        else:
            code = 0x8140
        out += bytes([code >> 8, code & 0xFF])
    return out


def icon_sys(line1, line2, icn):
    t = sjis(line1) + sjis(line2)
    assert len(t) <= 68
    b = b"PS2D" + struct.pack("<HHII", 0, len(sjis(line1)), 0, 0x60)
    for c in [(24, 32, 64), (24, 32, 64), (80, 60, 36), (80, 60, 36)]:
        b += struct.pack("<4i", c[0], c[1], c[2], 0)
    for v in [(0.5, 0.5, 0.5), (0.0, -0.4, -0.1), (-0.5, -0.5, 0.5)]:
        b += struct.pack("<4f", v[0], v[1], v[2], 0.0)
    for v in [(0.3, 0.3, 0.3), (0.4, 0.4, 0.4), (0.5, 0.5, 0.5)]:
        b += struct.pack("<4f", v[0], v[1], v[2], 0.0)
    b += struct.pack("<4f", 0.5, 0.5, 0.5, 0.0)
    b += t.ljust(68, b"\0")
    for _ in range(3):
        b += icn.encode().ljust(64, b"\0")
    b += b"\0" * 512
    assert len(b) == 964, len(b)
    return b


def texture():
    S = 512
    im = Image.new("RGB", (S, S))
    d = ImageDraw.Draw(im)
    for y in range(S):     # ceu noturno
        k = y / S
        d.line([(0, y), (S, y)], fill=(int(16 + 30 * k), int(22 + 34 * k), int(48 + 40 * k)))
    d.polygon([(0, 400), (90, 300), (170, 360), (260, 270), (360, 350), (430, 300), (512, 360), (512, 512), (0, 512)],
              fill=(40, 52, 66))
    d.polygon([(220, 300), (260, 270), (300, 300)], fill=(210, 220, 230))
    for k in range(40):    # estrelas
        x, y = (k * 197) % 500 + 6, (k * 131) % 240 + 6
        d.ellipse([x, y, x + 4, y + 4], fill=(230, 230, 200))
    cx, cy, R = 256, 270, 190
    d.ellipse([cx - R, cy - R, cx + R, cy + R], fill=(52, 54, 64))                  # aro de ferro
    d.ellipse([cx - R + 22, cy - R + 22, cx + R - 22, cy + R - 22], fill=(150, 92, 46))   # madeira
    for k in range(-4, 5):   # tabuas (so dentro da madeira)
        x = cx + k * 34
        h = math.sqrt(max(0.0, (R - 26) ** 2 - (x - cx) ** 2))
        d.line([(x, cy - h), (x, cy + h)], fill=(118, 72, 36), width=4)
    d.ellipse([cx - 78, cy - 78, cx + 78, cy + 78], fill=(222, 182, 60))          # aro dourado
    d.ellipse([cx - 52, cy - 52, cx + 52, cy + 52], fill=(150, 92, 46))
    d.polygon([(cx, cy - 46), (cx + 30, cy), (cx, cy + 46), (cx - 30, cy)], fill=(40, 40, 52))   # losango
    return im.resize((128, 128), Image.LANCZOS)


def ico(tex):
    def f16(v):
        return int(round(v * 4096))
    # placa de 4,4 x 4,4 com y para cima negativo (como os icones do PS2); duas faces (frente e costas)
    x0, x1, y0, y1 = -2.2, 2.2, -4.4, 0.0
    quad = [((x0, y0), (0, 0)), ((x1, y0), (1, 0)), ((x1, y1), (1, 1)), ((x0, y1), (0, 1))]
    tris = []
    for face, nz in ((0, -1.0), (1, 1.0)):
        order = [0, 1, 2, 0, 2, 3] if face == 0 else [0, 2, 1, 0, 3, 2]
        for i in order:
            (x, y), (u, v) = quad[i]
            tris.append((x, y, 0.0, nz, u, v))
    b = struct.pack("<IIIII", 0x00010000, 1, 0x07, 0x3F800000, len(tris))
    for x, y, z, nz, u, v in tris:
        b += struct.pack("<hhhH", f16(x), f16(y), f16(z), 0)        # posicao (1 forma)
        b += struct.pack("<hhhH", 0, 0, f16(nz), 0)                 # normal
        b += struct.pack("<hh", f16(u), f16(v))                     # textura
        b += bytes([0x80, 0x80, 0x80, 0x80])                        # cor
    b += struct.pack("<IIfII", 1, 1, 1.0, 0, 1)                     # animacao: 1 quadro parado
    b += struct.pack("<IIII", 0, 1, 1, 0) + struct.pack("<ff", 1.0, 1.0)
    px = tex.load()
    for y in range(128):
        for x in range(128):
            r, g, bb = px[x, y]
            b += struct.pack("<H", (r >> 3) | ((g >> 3) << 5) | ((bb >> 3) << 10) | 0x8000)
    return b


def carr(name, data):
    lines = ["const unsigned char %s[%d] __attribute__((aligned(64))) = {" % (name, len(data))]
    for i in range(0, len(data), 24):
        lines.append("    " + ",".join(str(v) for v in data[i:i + 24]) + ",")
    lines.append("};")
    lines.append("const int %s_size = %d;" % (name, len(data)))
    return lines


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "src")
    tex = texture()
    sysb = icon_sys("LENDAS DO NORTE", "PROGRESSO", "lendas.ico")
    icob = ico(tex)
    lines = ["/* gerado por tools/build_icon.py: icone do jogo salvo no Memory Card (icon.sys e lendas.ico) */", ""]
    lines += carr("save_icon_sys", sysb) + [""] + carr("save_icon_ico", icob)
    open(os.path.join(out, "icon_data.c"), "w").write("\n".join(lines) + "\n")
    if os.environ.get("PREVIEW"):
        tex.resize((256, 256), Image.NEAREST).save(os.environ["PREVIEW"])
    print("icon.sys %d bytes, lendas.ico %d bytes" % (len(sysb), len(icob)))


if __name__ == "__main__":
    main()
