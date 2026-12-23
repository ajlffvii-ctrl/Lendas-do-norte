#!/usr/bin/env python3
"""Prepara o som do jogo a partir de pacotes CC0 do OpenGameArt (espelho github.com/zuujis-cc0).

Gera:
  assets/som/SONS.PAK        efeitos em ADPCM do SPU2 (formato APCM do audsrv), num pacote so
  src/sons.h                 enum dos efeitos (SFX_*) e das musicas (MUS_*)
  assets/som/musica/*.ogg    musicas ja niveladas, 22050 Hz estereo, com fade no fim para o laco
                             (o CI converte para PCM cru: SOM/*.PCM no disco)

Uso: python3 build_sounds.py <raiz dos clones zuujis-cc0> [raiz do projeto]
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
    for mid, rel, lufs in MUSIC:
        out = os.path.join(root, "assets/som/musica", mid.lower() + ".ogg")
        dur = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0",
                                    os.path.join(src, rel)], capture_output=True, text=True).stdout)
        ff("-i", os.path.join(src, rel), "-ac", "2", "-ar", str(RATE),
           "-af", "loudnorm=I=%d:TP=-1.5:LRA=11,afade=t=in:d=0.4,afade=t=out:st=%g:d=2.5" % (lufs, dur - 2.5),
           "-c:a", "libvorbis", "-q:a", "4", out)
    h = ["/* gerado por tools/build_sounds.py */", "#ifndef SONS_H", "#define SONS_H", "",
         "/* efeitos (ordem do pacote SOM/SONS.PAK) */", "enum {"]
    h += ["    SFX_%s," % n for n, _ in blobs] + ["    SFX_COUNT", "};", "",
                                                    "/* musicas (SOM/<nome>.PCM: 22050 Hz, 16 bits, estereo) */", "enum {", "    MUS_NENHUMA = -1,"]
    h += ["    MUS_%s," % m for m, _, _ in MUSIC] + ["    MUS_COUNT", "};", ""]
    h += ["#define MUS_ARQUIVOS { %s }" % ", ".join('"%s"' % m for m, _, _ in MUSIC), "", "#endif", ""]
    open(os.path.join(root, "src/sons.h"), "w").write("\n".join(h))
    shutil.rmtree(tmp)
    print("efeitos:", len(blobs), "pacote:", len(pak), "bytes", file=sys.stderr)


if __name__ == "__main__":
    main()
