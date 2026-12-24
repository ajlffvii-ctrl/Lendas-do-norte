#!/usr/bin/env python3
"""Prepara o som do jogo a partir de pacotes CC0 do OpenGameArt (espelho github.com/zuujis-cc0).

Gera:
  assets/som/SONS.PAK        efeitos em ADPCM do SPU2 (formato APCM do audsrv), num pacote so
  src/sons.h                 enum dos efeitos (SFX_*) e das musicas (MUS_*)
  assets/som/musica/*.ogg    musicas ja niveladas, 22050 Hz estereo, com fade no fim para o laco
                             (o CI converte para PCM cru: SOM/*.PCM no disco)

Os sons de terra, pedra e impacto (PROPRIOS, no fim da lista) sao feitos aqui, com ruido e senos; o rugido do chefe e o gemido do
morto-vivo mais lento e mais grave.

Uso: python3 build_sounds.py <raiz dos clones zuujis-cc0> [raiz do projeto]
     python3 build_sounds.py --proprios [raiz do projeto]     (so refaz os sons proprios dentro do pacote que ja existe)
Precisa de ffmpeg e do adpenc do PS2SDK ($ADPENC ou $PS2SDK/bin/adpenc).
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

import numpy as np

RATE = 22050
FX = "opengameart-sound-effect-"
MU = "opengameart-music-"

# id, arquivo (relativo a raiz dos clones), ganho (0..1 do pico), corte maximo em segundos
SFX = [
    ("PASSO1", FX + "11/fantozzis-footsteps-grasssand-stone/Fantozzi-footsteps/Fantozzi-footsteps/ogg/Fantozzi-SandL1.ogg", 0.55, 0.5),
    ("PASSO2", FX + "11/fantozzis-footsteps-grasssand-stone/Fantozzi-footsteps/Fantozzi-footsteps/ogg/Fantozzi-SandR1.ogg", 0.55, 0.5),
    ("PASSO3", FX + "11/fantozzis-footsteps-grasssand-stone/Fantozzi-footsteps/Fantozzi-footsteps/ogg/Fantozzi-SandL2.ogg", 0.55, 0.5),
    ("PASSO4", FX + "11/fantozzis-footsteps-grasssand-stone/Fantozzi-footsteps/Fantozzi-footsteps/ogg/Fantozzi-SandR2.ogg", 0.55, 0.5),
    ("GOLPE1", FX + "9/20-sword-sound-effects-attacks-and-clashes/sword_-_starninjas_1/sword - StarNinjas/sword.3.ogg", 0.8, 0.7),
    ("GOLPE2", FX + "9/20-sword-sound-effects-attacks-and-clashes/sword_-_starninjas_1/sword - StarNinjas/sword.4.ogg", 0.8, 0.7),
    ("GOLPE3", FX + "9/20-sword-sound-effects-attacks-and-clashes/sword_-_starninjas_1/sword - StarNinjas/sword.1.ogg", 0.8, 0.9),
    ("ACERTO1", FX + "12/37-hitspunches/independent_nu_ljudbank-hits_and_punches/hits/hit10.mp3.flac", 0.9, 0.5),
    ("ACERTO2", FX + "12/37-hitspunches/independent_nu_ljudbank-hits_and_punches/hits/hit15.mp3.flac", 0.9, 0.5),
    ("BLOQUEIO1", FX + "9/10-impactshield-blocks/impact_-_starninjas/impact.1.ogg", 0.85, 0.7),
    ("BLOQUEIO2", FX + "9/10-impactshield-blocks/impact_-_starninjas/impact.2.ogg", 0.85, 0.7),
    ("CHOQUE", FX + "9/20-sword-sound-effects-attacks-and-clashes/sword_clash_-_starninjas_0/sword_clash.1.ogg", 0.8, 0.9),
    ("H_ATAQUE1", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/attack0.wav", 0.75, 1.0),
    ("H_ATAQUE2", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/attack2.wav", 0.75, 1.0),
    ("H_ATAQUE3", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/attack4.wav", 0.75, 1.0),
    ("H_FORTE", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/attackbig3.wav", 0.85, 1.3),
    ("H_DOR1", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/hurt0.wav", 0.85, 1.0),
    ("H_DOR2", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/hurt1.wav", 0.85, 1.0),
    ("H_DOR3", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/hurt2.wav", 0.85, 1.0),
    ("H_MORTE", FX + "9/voice-clip-pack-male-adventurer-rpg/RPG Male Adventurer/RPG Male Adventurer/death0.wav", 0.9, 2.5),
    ("M_ATAQUE1", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 1/attack1.wav", 0.75, 1.0),
    ("M_ATAQUE2", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 1/attack2.wav", 0.75, 1.0),
    ("M_ATAQUE3", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 1/attack3.wav", 0.75, 1.0),
    ("M_FORTE", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 2/attack3.wav", 0.85, 1.3),
    ("M_DOR1", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 1/damaged1.wav", 0.85, 1.0),
    ("M_DOR2", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 1/damaged2.wav", 0.85, 1.0),
    ("M_DOR3", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 1/damaged3.wav", 0.85, 1.0),
    ("M_MORTE", FX + "10/female-rpg-voice-starter-pack/RPG Voice Starter Pack/RPG Voice Starter Pack/Type 3/damaged3.wav", 0.9, 2.0),
    ("LOBO_ROSNA", FX + "11/dog-snarl-grunt-grumble/dog_0/dog/dog-growl.flac", 0.8, 1.6),
    ("LOBO_ATAQUE", FX + "11/dog-snarl-grunt-grumble/dog_0/dog/dog-snarl.flac", 0.85, 1.0),
    ("LOBO_DOR", FX + "9/wolf-monster-sound/wolf_monster_6.mp3", 0.85, 1.2),
    ("ZUMBI_GEME", FX + "10/zombie-moans/darsycho__zombie-moans_0.ogg", 0.7, 2.0),
    ("ZUMBI_DOR", FX + "11/zombie-pain/zombie_pain.ogg", 0.8, 1.2),
]


# ---------------- sons proprios ----------------
def _band(x, lo, hi):
    """filtro passa-faixa pela transformada (bordas suaves)"""
    F = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1.0 / RATE)
    g = 1 / (1 + (f / hi) ** 6) * (1 - 1 / (1 + (f / max(lo, 1)) ** 6))
    return np.fft.irfft(F * g, len(x))


def _farelos(r, n, t0, t1, dur, lo=700, hi=4200):
    """pedrinhas e torroes caindo: estalos curtos, cada vez mais fracos"""
    y = np.zeros(int(dur * RATE))
    for _ in range(n):
        a = r.uniform(t0, t1); m = int(r.uniform(.008, .035) * RATE); i = int(a * RATE)
        k = _band(r.normal(size=m + 400), lo * r.uniform(.7, 1.5), hi * r.uniform(.6, 1.1))[200:200 + m] * np.exp(-np.linspace(0, 5, m))
        y[i:i + m] += (k * r.uniform(.25, 1) * (1 - .75 * (a - t0) / (t1 - t0)))[:len(y) - i]
    return y


def som_terra():
    """a terra se abre: baque surdo, terra remexida e torroes"""
    r = np.random.RandomState(3); n = int(1.0 * RATE); t = np.arange(n) / RATE
    x = _band(r.normal(size=n), 60, 700) * (np.exp(-t / .16) + .45 * np.exp(-((t - .34) / .16) ** 2)) * 3.2
    x += np.sin(2 * np.pi * (62 * t - 30 * t * t)) * np.exp(-t / .10) * .8
    return x + _farelos(r, 46, .03, .92, 1.0) * 1.5


def som_pedra():
    """a tampa do tumulo arrasta na pedra e cai"""
    r = np.random.RandomState(5); d = 2.3; n = int(d * RATE); t = np.arange(n) / RATE
    am = np.interp(t, np.arange(0, d + .05, .045), r.uniform(.25, 1, len(np.arange(0, d + .05, .045))))
    env = np.clip(t / .12, 0, 1) * np.clip((1.82 - t) / .10, 0, 1) * (.6 + .4 * np.sin(np.pi * np.clip(t / 1.8, 0, 1)))
    x = (_band(r.normal(size=n), 110, 480) * 2.6 + _band(r.normal(size=n), 900, 2300) * .8) * am * env
    k = np.clip(t - 1.84, 0, None)
    x += (t > 1.84) * (np.sin(2 * np.pi * (58 * k - 20 * k * k)) * np.exp(-k / .13) * 1.5 + _band(r.normal(size=n), 90, 900) * np.exp(-k / .07) * 3)
    return x + _farelos(r, 22, 1.9, 2.28, d) * .8


def som_impacto():
    """golpe no chao"""
    r = np.random.RandomState(8); n = int(1.2 * RATE); t = np.arange(n) / RATE
    x = np.sin(2 * np.pi * (88 * t - 42 * t * t * (t < .6) - 0 * t)) * np.exp(-t / .22) * 1.5
    x += _band(r.normal(size=n), 50, 1300) * np.exp(-t / .07) * 3.4
    return np.tanh(x * 1.3) + _farelos(r, 40, .08, 1.1, 1.2) * 1.1


def som_rugido(gemido):
    """rugido do chefe: o gemido do morto-vivo, mais lento, dobrado uma oitava abaixo e rasgado"""
    x = gemido / max(1e-4, np.abs(gemido).max())
    f = lambda k: np.interp(np.arange(int(len(x) / k)) * k, np.arange(len(x)), x)
    a, b = f(.66), f(.36)
    n = int(1.9 * RATE); y = np.zeros(n)
    y[:min(n, len(a))] += a[:n]; y[:min(n, len(b))] += .9 * b[:n]
    t = np.arange(n) / RATE
    y *= 1 + .35 * np.sin(2 * np.pi * 27 * t)
    return np.tanh(y * 3.2) * np.clip((1.9 - t) / .45, 0, 1)


PROPRIOS = [("TERRA", som_terra, 0.85), ("PEDRA", som_pedra, 0.85), ("IMPACTO", som_impacto, 0.95), ("RUGIDO", som_rugido, 0.95)]


def adpcm_decode(data):
    """formato APCM do audsrv: cabecalho de 16 bytes e blocos do SPU2 (28 amostras em 16 bytes)"""
    F = [(0, 0), (60, 0), (115, -52), (98, -55), (122, -60)]
    out, s1, s2 = [], 0.0, 0.0
    for p in range(16, len(data) - 15, 16):
        sh, ft = data[p] & 15, data[p] >> 4
        a, b = F[ft]
        for q in range(28):
            v = data[p + 2 + q // 2] >> (4 * (q & 1)) & 15
            v = (v - 16 if v > 7 else v) * (1 << 12 >> sh)
            v = max(-32768, min(32767, v + (s1 * a + s2 * b) / 64.0))
            s2, s1 = s1, v
            out.append(v)
    return np.array(out, np.float32) / 32768.0


def codifica(x, gain, adpenc, tmp, name):
    x = np.asarray(x, np.float32) * gain / max(1e-4, np.abs(x).max())
    nf = min(len(x), int(0.05 * RATE))
    x[len(x) - nf:] *= np.linspace(1, 0, nf)
    wav, out = os.path.join(tmp, name + ".wav"), os.path.join(tmp, name + ".adp")
    with wave.open(wav, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    subprocess.run([adpenc, wav, out], check=True, stdout=subprocess.DEVNULL)
    return open(out, "rb").read()


def proprios(blobs, adpenc, tmp):
    """poe (ou troca) os sons proprios no fim da lista de efeitos"""
    novos = [n for n, _, _ in PROPRIOS]
    blobs = [b for b in blobs if b[0] not in novos]
    gemido = adpcm_decode(dict(blobs)["ZUMBI_GEME"])
    for name, fn, gain in PROPRIOS:
        blobs.append((name, codifica(fn(gemido) if fn is som_rugido else fn(), gain, adpenc, tmp, name)))
    return blobs


def le_pacote(root):
    import re
    nomes = re.findall(r"SFX_(\w+),", open(os.path.join(root, "src/sons.h")).read())
    d = open(os.path.join(root, "assets/som/SONS.PAK"), "rb").read()
    n = struct.unpack("<I", d[4:8])[0]
    return [(nomes[i], d[o:o + z]) for i in range(n) for o, z in (struct.unpack("<II", d[8 + 8 * i:16 + 8 * i]),)]


def grava(root, blobs):
    # pacote: 'SNDP', n, (deslocamento, tamanho) * n, dados alinhados em 64
    head = 8 + 8 * len(blobs)
    off = (head + 63) & ~63
    table, body = [], b""
    for name, d in blobs:
        table.append((off + len(body), len(d)))
        body += d + b"\0" * ((-len(d)) % 64)
    pak = b"SNDP" + struct.pack("<I", len(blobs)) + b"".join(struct.pack("<II", o, s) for o, s in table)
    pak += b"\0" * (off - len(pak)) + body
    open(os.path.join(root, "assets/som/SONS.PAK"), "wb").write(pak)
    h = ["/* gerado por tools/build_sounds.py */", "#ifndef SONS_H", "#define SONS_H", "",
         "/* efeitos (ordem do pacote SOM/SONS.PAK) */", "enum {"]
    h += ["    SFX_%s," % n for n, _ in blobs] + ["    SFX_COUNT", "};", "",
                                                    "/* musicas (SOM/<nome>.PCM: 22050 Hz, 16 bits, estereo) */", "enum {", "    MUS_NENHUMA = -1,"]
    h += ["    MUS_%s," % m for m, _, _ in MUSIC] + ["    MUS_COUNT", "};", ""]
    h += ["#define MUS_ARQUIVOS { %s }" % ", ".join('"%s"' % m for m, _, _ in MUSIC), "", "#endif", ""]
    open(os.path.join(root, "src/sons.h"), "w").write("\n".join(h))
    print("efeitos:", len(blobs), "pacote:", len(pak), "bytes", file=sys.stderr)


# musica: id, arquivo, nivel (dB LUFS)
MUSIC = [
    ("VILA", MU + "51/medieval-harvest-season/harvestseason_2.mp3", -19),
    ("EXPLORA", MU + "59/medieval-exploration/Exploration_0.mp3", -20),
    ("COMBATE", MU + "59/medieval-battle/battle_8.mp3", -17),
    ("CHEFE", MU + "43/the-boss-approaches/the_boss_approaches_no_background_guitars.wav", -17),
]


def ff(*args):
    subprocess.run(["ffmpeg", "-v", "error", "-y"] + list(args), check=True)


def main():
    src = sys.argv[1]
    root = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..")
    adpenc = os.environ.get("ADPENC") or os.path.join(os.environ.get("PS2SDK", ""), "bin", "adpenc")
    tmp = tempfile.mkdtemp()
    if src == "--proprios":
        grava(root, proprios(le_pacote(root), adpenc, tmp))
        shutil.rmtree(tmp)
        return
    os.makedirs(os.path.join(root, "assets/som/musica"), exist_ok=True)
    blobs = []
    for name, rel, gain, maxlen in SFX:
        wav = os.path.join(tmp, name + ".wav")
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(src, rel), "-ac", "1", "-ar", str(RATE),
                              "-f", "s16le", "-"], capture_output=True, check=True).stdout
        x = np.frombuffer(raw, np.int16).astype(np.float32) / 32768.0
        # tira o silencio do comeco, corta no tamanho maximo com fade curto e poe o pico no ganho pedido
        on = np.where(np.abs(x) > 0.01)[0]
        x = x[max(0, on[0] - 40):] if len(on) else x
        x = x[:int(maxlen * RATE)]
        nf = min(len(x), int(0.06 * RATE))
        x[len(x) - nf:] *= np.linspace(1, 0, nf)
        x *= gain / max(1e-4, np.abs(x).max())
        with wave.open(wav, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
            w.writeframes((x * 32767).astype("<i2").tobytes())
        out = os.path.join(tmp, name + ".adp")
        subprocess.run([adpenc, wav, out], check=True, stdout=subprocess.DEVNULL)
        data = open(out, "rb").read()
        blobs.append((name, data))
    grava(root, proprios(blobs, adpenc, tmp))
    for mid, rel, lufs in MUSIC:
        out = os.path.join(root, "assets/som/musica", mid.lower() + ".ogg")
        dur = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0",
                                    os.path.join(src, rel)], capture_output=True, text=True).stdout)
        ff("-i", os.path.join(src, rel), "-ac", "2", "-ar", str(RATE),
           "-af", "loudnorm=I=%d:TP=-1.5:LRA=11,afade=t=in:d=0.4,afade=t=out:st=%g:d=2.5" % (lufs, dur - 2.5),
           "-c:a", "libvorbis", "-q:a", "4", out)
    shutil.rmtree(tmp)


if __name__ == "__main__":
    main()
