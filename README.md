# Lendas do Norte

RPG de ação em 3D para PlayStation 2 (homebrew), inspirado nos RPGs nórdicos de mundo aberto.

## Conteúdo da demo

- Mapa aberto de 128 x 128 m: vila de Pedrafria, floresta de pinheiros, lago, trilha, montanhas nevadas e as ruínas de Valdrun
- Câmera em terceira pessoa, combate com espada, bola de fogo com mira assistida, corrida, pulo e poções
- Vida, magia e vigor, com subida de nível pela experiência
- Lobos, draugr e o chefe Senhor Draugr
- Missão completa com o NPC Bjorn, bússola com marcador de objetivo e inimigos, baú escondido
- Textos em português com acentos (fonte própria)

## Controles

| Botão | Ação |
|---|---|
| Analógico esquerdo / direcional | Andar |
| Analógico direito, L2, R2 | Câmera |
| X | Pular / continuar diálogo |
| Quadrado | Espada |
| Triângulo | Bola de fogo (20 de magia) |
| Bola | Falar / abrir baú |
| R1 | Correr |
| L1 | Beber poção |
| Start | Pausa (status, objetivo, controles) |

## Como compilar (sem PC)

1. Crie um repositório no GitHub e envie todos estes arquivos, incluindo a pasta `.github`.
2. O GitHub Actions compila sozinho a cada envio. Para rodar manualmente, use **Actions → Compilar para PS2 → Run workflow**.
3. Ao terminar, baixe o artefato **LendasDoNorte-PS2**. Ele contém:
   - `lendas.elf`: abre pelo uLaunchELF ou OPL, ou direto no emulador
   - `LendasDoNorte.iso`: abre no PCSX2, AetherSX2 ou NetherSX2

## Compilar localmente

Com o PS2SDK e o gsKit instalados (ou a imagem Docker `ps2dev/ps2dev`): `make`

## Personagens

Herói (Warrior), Bjorn (Wizard) e draugr (Rogue recolorido) são do pacote **RPG Characters** de
[Quaternius](https://quaternius.com), licença CC0 (domínio público). Os lobos e o cenário são gerados por código.

Os modelos foram convertidos com os scripts da pasta `tools/` (leitor de FBX próprio, redução de
polígonos e conversão das animações). Para refazer: ajuste os caminhos em `tools/bake.py` e rode
`python3 tools/bake.py src`, que regenera `src/skin_data.c`.

Cada personagem tem duas versões: detalhada de perto e leve de longe.

| Personagem | Perto | Longe | Animações |
|---|---|---|---|
| Herói | 1299 triângulos | 450 | parado, andar, correr, espada, magia, dano, morte |
| Bjorn | 999 | 400 | parado |
| Draugr / chefe | 850 | 350 | parado, andar, ataque, dano, morte |

## Estrutura

- `src/render.c`: pipeline 3D no EE (transformação, recorte, luz, neblina)
- `src/world.c`: terreno procedural, cenário e colisão
- `src/game.c`: jogador, inimigos, missão, HUD e menus
- `src/font.c`: fonte bitmap com acentos
- `src/skin.c`: animação por esqueleto (skinning) com transição suave entre animações
- `src/skin_data.c`: modelos e animações convertidos (gerado)
- `src/platform_ps2.c`: vídeo (gsKit) e controle (libpad)
- `host/`: versão de teste para PC, que gera capturas de tela
