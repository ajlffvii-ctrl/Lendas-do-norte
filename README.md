# Lendas do Norte

RPG de ação em 3D para PlayStation 2 (homebrew), inspirado nos RPGs nórdicos de mundo aberto.

## Conteúdo da demo

- Mundo aberto de 4 x 4 km cercado de serras nevadas. No meio, 1 x 1 km de vilas e missões: Pedrafria e mais três vilas, o Castelo de Valdrun no
  morro, a Fazenda dos Trigais, o rio que desce da serra até o mar, a trilha da serra com a cabana e o campo de flores, os platôs do leste, a praia
  com a falésia e o trapiche, o cemitério de Valdrun e matas de carvalho e de pinheiro (mais de 12 mil árvores só nessa parte)
- Câmera em terceira pessoa e combate com golpes próprios para espada, machado, maça e punhos, arco e flecha, defesa, aparar, empurrão,
  esquiva e bola de fogo, além de corrida, pulo e poções
- Vida, magia e vigor, com subida de nível pela experiência
- Lobos (com matilhas nas matas fechadas), bandidos com adagas e arcos, mortos-vivos que saem da terra (mais numerosos e perigosos à noite) e o chefe Senhor Draugr
- Raposas, cervas e cervos nas matas do mundo inteiro, cachorros e bois nas vilas
- Missão completa com o NPC Bjorn, bússola com marcador de objetivo e inimigos, baú escondido
- Criação de personagem com editor de rosto: 26 ajustes de rosto, olhos, nariz, boca e orelhas, 9 rostos prontos para cada sexo, músculos, peso e
  altura, 12 cabelos para cada sexo, 9 barbas, 8 cores de cabelo, 6 tons de pele, 6 cores de olhos, idade, sardas, maquiagem, 6 cicatrizes e 8 pinturas de guerra
- Cada morador e cada tipo de bandido com rosto, corpo e marcas próprios
- Mapa em relevo 3D no Select, com lugares a descobrir, marca do jogador e viagem rápida
- Cabelos soltos, tranças, rabos e barbas compridas que balançam com o corpo e com a brisa
- Roupas de tecido para o herói, os moradores e os bandidos: moldes costurados e simulados sobre o corpo, com textura própria
  (as capas estão desligadas por enquanto; `-DLDN_CAPES` liga)
- Dois vestidos para a heroína, com saia de pano que as pernas empurram e que balança, roda e se espalha no chão
- Três armaduras (couro, cota de malha e aço) e um capuz de couro que serve com qualquer traje; os mortos-vivos têm roupa própria
- Céu com nuvens de verdade (volumes iluminados pelo sol), lua e estrelas
- Câmera colada no ombro estilo Skyrim (L3 alterna) e trava de mira estilo Dark Souls, com barra de vida do chefe
- Tela limpa: bússola, atalhos do direcional e três barras finas; menus de pausa, equipamentos, lojas e criação no mesmo estilo
- Textos em português com acentos

## Controles

| Botão | Ação |
|---|---|
| Analógico esquerdo | Quanto mais empurrado, mais depressa: andar, trotar, correr e, no fim do curso, disparar |
| Analógico direito | Câmera |
| Quadrado | Sacar / guardar a arma escolhida: a espada (na bainha) com o escudo, ou o arco (nas costas). Com a arma guardada o herói anda e corre normalmente. R1 ou L1 com a arma guardada também sacam |
| R1 | Toque: golpes leves em sequência de três (não gastam vigor). Segure: golpe forte da arma (25 de vigor). Correndo: ataque com salto (14 de vigor). Logo depois de uma esquiva ou de aparar: estocada. Com o arco na mão, só guarda o arco e saca a arma de perto; o golpe vem no próximo toque |
| L1 (segurar) | Defender de frente, gastando vigor: com o escudo, com a arma atravessada (deixa passar um pouco) ou com os braços. Sem vigor, a defesa cede |
| L1 (na hora da pancada) | Aparar: a arma do inimigo volta e ele fica de guarda aberta, levando 60% a mais de dano |
| L1 + R1 | Empurrar com o escudo, ou com um chute se não houver escudo (12 de vigor): desequilibra o inimigo |
| L2 | Bola de fogo (20 de magia) |
| R2 (segurar) | Arco, se houver um equipado: saca (guardando a espada, se for o caso) e puxa a corda; soltar atira |
| Direcional | Quatro atalhos, mostrados no canto da tela. No começo: cima = cura (+50 vida), baixo = magia (+50 magia), esquerda = vigor (+80 vigor), direita = escolhe entre espada e arco (com a arma na mão, ele guarda uma e saca a outra). Nos equipamentos, Quadrado + uma direção põe ali o item escolhido (poção, arma, escudo, arco ou traje) |
| X | Esquivar (18 de vigor): sem mexer no analógico, um pulinho para trás; empurrando, rola para aquele lado, com ou sem alvo travado. Perto de alguém ou de um baú, fora de luta: falar, abrir, continuar o diálogo |
| Triângulo | Pular |
| Bola | Equipamentos |
| L3 | Câmera colada no ombro / afastada |
| R3 | Travar mira no inimigo (o herói anda em guarda, de frente para ele: de lado e para trás); analógico direito troca de alvo |
| Select | Mapa: analógico esquerdo move, L2/R2 aproxima, X marca um ponto ou viaja para um lugar já visitado, Triângulo marca, Quadrado volta para o herói |
| Start | Pausa: situação do herói, mapa, equipamentos, missões, aparência, controles, opções e salvar o jogo |

## Como compilar (sem PC)

1. Crie um repositório no GitHub e envie todos estes arquivos, incluindo a pasta `.github`.
2. O GitHub Actions compila sozinho a cada envio. Para rodar manualmente, use **Actions → Compilar para PS2 → Run workflow**.
3. Ao terminar, baixe o artefato **LendasDoNorte-PS2**. O zip tem só a `LendasDoNorte.iso`, que abre no PS2 pelo OPL e nos
   emuladores PCSX2, AetherSX2 e NetherSX2. As versões de teste só saem quando marcadas em **Run workflow**, num zip separado.

## Compilar localmente

Com o PS2SDK e o gsKit instalados (ou a imagem Docker `ps2dev/ps2dev`): `make`

## Personagens

Corpos humanos realistas do **Universal Base Characters** e animações da **Universal Animation Library**,
ambos de [Quaternius](https://quaternius.com), licença CC0 (domínio público). Andar e correr vêm de gravações de gente de verdade (ver **Andar e correr**, em Combate).
O cenário e as armas são gerados por código.

**Roupas**: três conjuntos (camisa de caçador, camisa de linho e túnica de lã com gorro), cada um no corpo masculino e no
feminino, feitos por `tools/build_clothes.py` como roupa de verdade:

- moldes 2D (frente, costas, mangas, pernas) costurados em volta do corpo e **simulados** (`tools/simroupa.py`,
  `tools/geolib.c`): o pano cai, embola em cima do cinto, franze no punho e na boca da bota;
- cinto, fivela, bolsa, braçadeiras, gola, cordões e gorro montados por cima do pano simulado (`tools/pecas.py`); as **botas**
  são do **Modular Character Outfits - Fantasy** de [Quaternius](https://quaternius.com/packs/modularcharacteroutfitsfantasy.html)
  (CC0), repintadas;
- textura de 256x256 por roupa (`tools/assar.py`, `tools/materiais.py`): trama do tecido, costuras, pespontos, couro gasto e a
  sombra das dobras tirada da malha de alta resolução;
- três malhas com a mesma tabela de vértices: herói (~3.900 triângulos), morador de perto (~2.200) e morador de longe
  (~750, a partir de 7,5 m). As duas leves saem da do herói por `tools/refaz_niveis.py` (`tools/niveis.c`): cada triângulo é tirado na
  ordem que menos muda a aparência em seis poses do corpo, sem esticar a textura; a roupa é desenhada de vários lados, comparada com a do
  herói, e onde ficou diferente a redução é refeita;
- cotovelos e joelhos têm um osso de junta que gira metade da dobra (`pose_joints` em `src/skin.c`), para a manga folgada
  não murchar quando o braço cruza;
- `tools/patch_pulsos.py` acerta o encontro da mão com a manga: a pele entra 6 cm na manga (nada de borda aparecendo quando o pulso dobra), a
  ponta da manga não segue os dedos, e a manga que embolou na simulação é esticada de novo;
- as **mãos** (e as luvas de aço) têm malha própria, feita por `tools/build_maos.py` depois de tudo isso: cada dedo é um tubo medido na mão original,
  com um anel de vértices em cada junta, para dobrar sem ponta nem dobra torta. São duas versões, a do herói e a dos moradores de perto.

**Músculos** (`tools/musculos.py`): a pele é iluminada com o relevo dos músculos do corpo de Quaternius, com a luz vindo de cima (nada de linhas pintadas), e
cada músculo também tem volume, um caroço preso ao osso que empurra a pele e o pano para fora. O ajuste MÚSCULOS do criador mistura os dois, do corpo liso ao
bem marcado (`pele_musculos` em `src/game.c`, `com_musculo` em `src/skin.c`).

**Vestidos** (`python3 tools/vestidos.py`, que escreve `src/vestido_data.c`): o vestido azul de cadarço e o de camponesa, com avental e duas saias, feitos a
partir de imagens de referência do autor do jogo (que não estão no repositório). A camisa e as saias são pano simulado em cima do corpo; o corpete, as mangas,
a gola, o avental e os cintos são modelados por código, tudo numa textura de 256x256 por vestido. As botas são as mesmas das outras roupas, repintadas.

- **A saia balança de verdade** (`src/saia.h`, `saia_ossos` em `src/skin.c`): é uma malha à parte, presa a 16 cadeias em volta da cintura com 4 trechos cada
  uma. As pernas (24 esferas medidas na malha delas) dão o menor ângulo que deixa o pano por fora; em cima disso o pano tem mola, fica para trás na corrida,
  atrasa e abre no giro, fecha em volta das canelas na rolagem e se deita no chão quando ela se abaixa. As camadas do vestido de camponesa têm vértices nas
  mesmas alturas e direções, então dobram juntas e uma não fura a outra.
- Coxas e canelas vão 9 cm mais para o fundo da cena sem mudar de lugar na tela: perna que encosta no pano não aparece por ele. No simulador, `SAIAMEDE=1`
  escreve a cada quadro quanto a perna passa da saia (0 mm andando, correndo, pulando e lutando).
- Entre os heróis, só a heroína veste (`item_dela` em `src/game.c`): os dois já vêm com ela, no criador (Select) e na aba de trajes.
- **Nas vilas**, quatro mulheres usam os vestidos: Helga (camponesa) e Astrid (azul) em Pedrafria, Sigrid (camponesa, de saia azul-cinza) e Yrsa (azul
  tingido de verde). São malhas mais leves, feitas pelo mesmo script (`VILA` em `tools/vestidos.py`): de perto a saia é a mesma, com as cadeias, em menos
  colunas; a partir de 7,5 m ela vem na malha do corpo, presa na bacia e nas coxas, sem conta nenhuma. Pesam menos do que as roupas que elas usavam antes.

Os moradores e os bandidos usam essas mesmas roupas com **tintas por parte** (camisa, calça, couro, botas, gorro): a cor
multiplica a textura, então cada um tem a sua sem gastar mais memória. No PS2 o herói tem a textura dele fixa na memória de
vídeo e os outros dividem uma vaga só, trocada no meio do quadro pelo VIF1 (cada textura já fica guardada como pacote pronto
do GS; quem usa a mesma roupa é desenhado em seguida). As roupas de viajante do começo do jogo são a túnica de lã tingida de
verde, sem gorro.

O aceno de cumprimento é montado por código em cima do `Idle_Loop` e a conversa usa o `Idle_Talking_Loop` da Universal
Animation Library.

As **espadas** (ferro e aço longa), o **machado**, a **maça** e os **escudos** (madeira e ferro) são modelados por código em
`tools/build_armas.py`, com 280 a 550 triângulos cada um e sem furos. A espada na bainha tem só o punho: a lâmina não aparece.

As **armaduras** seguem o mesmo caminho das roupas (camisa simulada por baixo, peças por cima, tudo assado numa textura de
256x256) e são modeladas por código em `tools/armaduras.py`, a partir de imagens de referência; nenhuma malha ou textura
delas vem de terceiros:

- **Armadura de couro**: peitoral de um ombro só, placa e correia com fivela no peito, ombreira em três camadas, cinturão em
  ponta, saiote de tiras com abas laterais e painel da frente, malha de anéis por baixo e braçadeiras; tachas e fivelas são
  malha de verdade. O saiote nasce por dentro do cinturão e cada lado acompanha a sua coxa;
- **Cota de malha**: anéis desenhados na textura (acompanham o caimento do pano), ombreiras de couro presas por correia, gola e
  cinto, com camisa grossa por baixo;
- **Armadura de aço**: cota escura com barra de couro, ombreiras e braçais de aço, luvas, gola alta, correia no peito, faixa
  azul e bolsa no cinto. A camisa que passa por baixo da cota acompanha o avesso dela em todos os golpes (`tools/tira_furos.py`);
- **Capuz de couro**: peça à parte (`FITM_HOOD` em `src/outfit.h`) que vale para todos os trajes: o manto curto cai por cima
  da roupa que estiver embaixo (`cai_por_cima`), e o gorro da túnica e a gola virada do caçador saem quando ele é posto.

Tiras e peças curvas são planificadas (ARAP) antes de receber a textura, para o couro e os pespontos não esticarem. Peças
iguais dos dois lados usam a mesma parte da textura (só a do lado esquerdo é pintada). Torvald, o guarda, usa a cota de malha.

Os **mortos-vivos** têm corpo e roupa feitos no mesmo caminho (`add_zumbi`): camisa de botão com mangas dobradas, suspensórios,
calça de cintura alta com a barra virada, pés descalços, cruz no pescoço, pele doente e cabelo ralo, em três tintas. O **Senhor
Draugr** veste a armadura de aço escurecida, com faixa vermelha, cabelo e barba brancos. As malhas antigas deles saíram dos
dados com `tools/patch_draugr.py`.

**Memória**: os vértices dos personagens vão empacotados para a VU1 (`CSK` em `src/vu1_comp.h`): 24 bytes cada, 20 sem textura, em vez de 64. São
posição e peso em 16 bits (até 2 m do osso, passos de 0,06 mm), normal e luz ambiente em 8, cor, coordenadas da textura e os dois ossos. O VIF desempacota
e o microprograma aplica as escalas. Com isso as malhas da praça de Pedrafria, o pior lugar,
caíram de 13,5 para 7,5 MB. Antes a memória acabava ali: as malhas dos rostos e das roupas não cabiam, o EE desenhava quatro personagens
sozinho (8 ms cada) e o jogo caía para 20 FPS.

A versão de perto (a pesada) das malhas de moradores, bandidos e mortos-vivos só aparece a menos de 5,5 m da câmera: ela é montada a 8,5 m e fica
enquanto a memória sobra; com menos de 5 MB livres, sai a partir de 12 m (`var_stream` em `src/game.c`). De longe fica só a leve (`skin_variant_stream` em
`src/skin.c`), que também é usada de perto se a pesada não couber. Toda malha da VU1 é guardada em blocos de até 32 KB ligados em corrente (`SEG_QW` em
`src/vu1.c`) e montada direto no lugar final, sem cópia intermediária. Se mesmo assim faltar memória, a malha é tentada de novo a cada 128 quadros, e o
chão de longe é o primeiro a ceder o lugar. O terreno que aparece na tela fica todo pronto para a VU1 (até 68 m; com a memória apertada esse raio encolhe
aos poucos, até 30 m), e só os lotes que encostam na câmera passam pelo EE, que recorta. As filas de desenho do gsKit têm 384 KB cada: o padrão dele (1 MB,
e mais uma fila que o jogo não usa) tirava 1,5 MB.

**Trabalho de fundo**: montar malhas e gerar o terreno que vem pela frente não entra mais na conta do quadro. Depois que o quadro vai para a VU1, e
enquanto ela desenha, `jogo_fundo` (`src/game.c`) faz tarefas pequenas até uns 27 ms desde o começo dele (`plat_sobra` em `src/platform_ps2.c`). Cada tipo de
tarefa guarda quanto costuma levar e só começa se couber; o que espera demais, ou já está perto da câmera, vai de qualquer jeito. São elas:

- personagens que estão chegando perto: uma peça por vez, com o rosto ajustado calculado uma vez só para a cabeça e as marcas;
- pedaços do chão (`build_chunk` em `src/world.c`): contar o chão, contar as estradas, montar o chão, montar as estradas e o calçamento, um passo por tarefa;
- a janela de alturas e plantas em volta do jogador, que anda de 64 em 64 m e recebe a faixa nova uns 200 m antes de ela aparecer;
- os quadrados do terreno de longe (`longe_monta_uma` em `src/longe.c`).

Num corte de câmera, numa viagem ou ao acordar na vila, o que está em volta fica pronto no mesmo quadro.

**Quadro inteiro**: a tela só troca depois que a VU1 terminou e o GS avisou (FINISH) que desenhou tudo, e no vsync seguinte
(`flip_screen` e `queue_wait` em `src/platform_ps2.c`). Antes, quando um quadro passava um pouco do tempo, ela trocava com o
desenho pela metade e o herói, os moradores e o capim, que são os últimos, piscavam.

**EE e VU1 ao mesmo tempo**: antes o EE montava o quadro inteiro e só então a VU1 começava a desenhar. Na entrada de Pedrafria, no fim da tarde, eram 21 ms
de um mais 23 ms da outra: 44 ms, 20 FPS no PS2 (no emulador o vídeo é muito mais rápido e dava 30). Agora o quadro leva o maior dos dois tempos, e não a
soma:

- o fundo (cor, céu e nuvens) vai primeiro para o GS (`plat_cena` em `src/platform_ps2.c`). Dali até o fim da cena o GIF é só da VU1;
- a cadeia DMA da cena vai em pedaços, conforme o EE monta (`vu1_frame_push` em `src/vu1.c`): quando a VIF1 fica sem nada para receber, segue o que já estiver
  pronto, com pelo menos 500 triângulos. Nada do que já foi mandado pode mudar até o fim do quadro (o simulador confere isso com `VUCONFERE=1`), e uma
  malha solta no meio dele só sai da memória no quadro seguinte;
- enquanto a VU1 acaba, o EE deixa pronta a fila das sombras, dos reflexos, das partículas e do HUD, que vai ao GS logo depois dela;
- dentro da VU1 também: o VIF descarrega um lote enquanto o microprograma faz a conta do anterior e o GS lê a saída do outro. Para isso a entrada de um
  lote ocupa no máximo 215 qwords do buffer e a saída começa sempre ali.

Se a VU1 ou o GS travarem uma vez, o jogo volta sozinho para o modo em série (`vu1_junto = 0`; o medidor mostra `EM SERIE`).

**Microprograma**: `src/vu1_draw.vsm` é gerado por `tools/vu_gen.py`, que escreve cada laço como uma lista de contas e acha a ordem mais curta que respeita
os atrasos da VU1 (as leituras do próximo triângulo já começam no fim deste). Por volta do laço: 88 ciclos num quadrilátero do cenário, 66 num triângulo,
102 a 110 num triângulo de personagem; antes eram 126, 95 e 158 a 164. O EE manda as matrizes já com a projeção e a luz, a tinta da noite e a neblina já
multiplicadas. `tools/vu_check_cena.py` e `tools/vu_check_pers.py` compilam o `src/vu1.c` de verdade, montam malhas sorteadas, passam os lotes por um VIF1
e uma VU1 simulados e conferem cada vértice, e `host/vu1_emu.c` roda o jogo inteiro assim (ver **Simulador com a VU1 de verdade**, no fim).

**Medidor de desempenho** (Triângulo na pausa): `EE` é o tempo até o EE acabar de montar o quadro, `GS` o que ainda faltou esperar depois dele e `QUADRO` o
total, que tem de ficar abaixo de 33 ms para dar 30 FPS. `EE a/b P` diz quantas partes de personagem o EE está desenhando no lugar da VU1, e o `F` ao lado de
`VU` conta as malhas que não couberam na memória. O normal é `F0`, `EE 0/0`, `JOG` perto de 1 ms e `TER` de 2 a 4 ms. `FUN` é o trabalho de fundo. A linha
`PIOR` mostra o quadro mais demorado dos últimos segundos, parte por parte, e `LENTOS` conta quantos passaram da hora: as médias escondem as quedas curtas.

**Metal com reflexo**: lâminas, aros e rebites usam uma textura de reflexo (matcap) gerada por
`tools/make_textures.py` (céu claro, horizonte, chão quente e brilhos). A VU1 tem um laço próprio para isso
(`CSK_METAL`): faz o skinning e a luz como o das roupas e tira s,t da normal já girada para a câmera, com a neblina feita pelo GS.

**Efeitos** (bola de fogo, fumaça, faíscas, brilho e sangue): texturas do **Particle Pack** de
[Kenney](https://kenney.nl) (CC0), juntas num atlas de 128x128 com transparência (`assets/fx/`). As partículas
são desenhadas pelo GS como sprites no fim do quadro, por cima da cena da VU1 (mistura normal para fumaça e
sangue, aditiva para fogo e faíscas).

## Cenário

**Árvores e pedras grandes** são próprias do jogo, feitas por `python3 tools/build_natureza.py` (malhas em `src/natureza_data.c`, texturas em
`src/tex_data.c`): carvalhos de três hastes com a copa em tufos, pinheiros com os galhos em espiral, oito formações de pedra, as pedras roladas da
margem do rio, o trigo, o capim alto e as flores da serra. As **pedras soltas, o toco, os arbustos e as samambaias** vêm do **low poly nature pack** de
[flo-bit](https://github.com/flo-bit/low-poly-asset-packs), licença CC0 (obrigado!), convertidos por `tools/build_trees.py`. Cada modelo tem uma versão
de perto e uma de longe com o mesmo contorno, para a troca não aparecer: nos carvalhos de longe cada tufo são duas folhas em cruz, e as pedras de
longe são os mesmos blocos com menos cantos.

**Florestas densas sem pesar:** as árvores e os arbustos não são objetos comuns (72 bytes cada), e sim registros
de 10 bytes numa grade de 16 m, gerados em volta do herói em manchas grandes de floresta com borda recortada (pinheiros na serra e no leste,
carvalhos no resto). Perto da câmera cada um é o modelo 3D; mais longe vira um **impostor**: um sprite do GS com a própria árvore vista de lado,
desenhada por `tools/build_natureza.py` a partir dos modelos e texturas do jogo (atlas `treeimp`, 128 x 128, 4 quadros), com recorte
pelo alfa, neblina e Z gravado. Um sprite custa 2 vértices em vez de ~220 triângulos. Mais longe ainda, um sprite só (atlas `conj`) é um grupo inteiro
de árvores, até onde a mata aparece na serra. A distância do 3D se ajusta
sozinha (mata fechada: menos árvores em 3D; campo aberto: mais), e o HUD de desempenho mostra `ARV 3D+impostores` e
essa distância. A sombra das copas no chão é carimbada por árvore na carga, e os troncos colidem pela mesma grade.

Copas, galhos de pinheiro, arbustos, capim, trigo e flores são **planos com textura recortada**: o GS descarta os pixels transparentes pelo
teste de alfa, então não precisa ordenar nada. O alfa da beirada guarda quanto a folha cobre do ponto (`paleta_lisa`), e o recorte sai liso
em vez de em degraus.
Perto da câmera o chão ganha **tufos de capim (baixo e alto), flores do campo, pedrinhas e, na floresta,
samambaias** (uma malha de 2 x 2 m
por célula de grama, inclinada no plano do terreno e desenhada só até 16 m). As pedras têm musgo nas faces de cima. As bordas da terra batida e dos
caminhos são irregulares, com manchas de cascalho e grama pisada.

Nas encostas íngremes a textura do chão é projetada de lado, numa de quatro direções (a que menos estica a pedra). As **nuvens** do céu
(`tools/build_nuvens.py`, `src/ceu.h`) são volumes de verdade fotografados uma vez: torres de bolhas com a base reta, com a luz do sol atravessando. São
guardadas três luzes separadas (sol alto, sol baixo e céu) numa folha só de 256x192, e o jogo refaz a paleta dela com as cores da hora: brancas de dia,
douradas no nascer e no pôr do sol, escuras à noite. São 41 cartões espalhados num quadrado de 28 km que anda com o vento, grandes de perto e pequenos e
desbotados perto do horizonte, e se refletem na água. O sol vem do sudoeste, então a serra, o castelo e os paredões ficam no claro. Os personagens têm
**sombra macia no chão** (o disco do atlas de partículas numa grade que segue o terreno, escurecendo a cena depois
da VU1). As janelas têm vidraça em quatro quadros com cruz de madeira, e a bainha da espada é de couro afunilada,
com bocal, cinta e ponteira de metal. Folhas e capim que encostam na câmera somem em vez de ir para o EE.

O chão tem sombra assada nas cores (debaixo das copas, dos arbustos e rente às casas). As encostas de pedra têm
faixas castanhas, fendas escuras e musgo embaixo; a neve só assenta onde a encosta é mais suave. A água tem cor pela
profundidade (escura no rio e no lago, verde-azulada no mar) e vai pela VU1, só nos trechos onde há água. Os lobos também
vão pela VU1: cada peça do modelo feito por código vira um osso e o EE só calcula as matrizes.

**Roupa de baixo** (`src/base_data.c`, feita por `python3 tools/build_base.py`, depois de `build_cabecas.py`): calção de linho com cordão na cintura e
amarração cruzada dos lados para o homem; corpete curto de amarrar na frente, com laços nas alças, e calção curto para a mulher. É uma roupa como as
outras (malha da VU1 e textura de 256x256), só que com o corpo de verdade à mostra: o corpo de Quaternius em alta, repintado, com a beirada do pescoço
colada ponto a ponto na cabeça. O pano é simulado em cima do corpo (meia peça, espelhada no meio). A pele da textura é neutra e recebe o tom escolhido; o
linho tem sete cores no criador. O corpo e a roupa de baixo antigos saíram do jogo (`CORPO_ANTIGO` em `src/skin_data*.c`), mas as ferramentas ainda os leem.

**Editor de rosto** (`src/rosto.h`, `src/rosto.c`): 26 ajustes de -5 a +5. Cada um move, estica ou gira algumas regiões ovais do rosto, com a beirada suave,
e a mesma conta serve para a pele, os olhos, as pálpebras, a boca, a barba e o cabelo, de perto e de longe, então nada se separa nem precisa de malha
própria. As normais acompanham. Os moradores usam a mesma conta: cada um é a mistura de dois dos 18 rostos prontos (`vil_cara` em `src/game.c`).

**Marcas** (`src/marcas.h`, `tools/build_marcas.py`): cicatrizes, pinturas de guerra, rugas, sardas e maquiagem são desenhos feitos para o jogo numa folha de
256x256. O jogo recorta os triângulos do rosto que ficam debaixo de cada desenho e os põe por cima da pele, já com o rosto ajustado; só de perto.

**Corpo** (`pose_corpo` em `src/skin.c`): músculos, peso e altura engrossam ou esticam os ossos na pose de ligação, então o corpo e todas as roupas mudam juntos.

**Rostos, cabelos e barbas** (`src/cabeca_data.c` e `src/cabelo_data.c`, feitos por `tools/build_cabecas.py`): a cabeça vem do corpo de
Quaternius com as coordenadas de textura originais, reduzida sem abrir as emendas (`tools/cabeca_malha.py`), e cada sexo tem uma imagem de
256x256 com o rosto e os olhos. Os cabelos e as barbas são próprios do jogo e dividem uma terceira imagem, a folha dos fios:

- **pele** (`tools/cabeca_pele.py`): sombra suave calculada por raios em volta dos olhos, do nariz, da boca e das orelhas
  (`tools/raios.c`), faces e nariz mais corados, olheiras, sardas e poros. A imagem é neutra: o jogo multiplica pelo tom de pele, pela cor
  do cabelo e pela cor dos olhos em cada vértice, então duas imagens servem para o herói, os moradores, os bandidos e o Senhor Draugr;
- **pescoço e colo**: uma pele só com o rosto, recortada do corpo original e pintada na mesma imagem, que desce por baixo de todas as golas.
  `tools/corta_pescocos.py` tira o pescoço que cada roupa trazia, afasta o pano onde a pele encostaria nele (conferido em 40 poses do jogo,
  `tools/poses_gola.npz`), fecha as frestas entre a gola e a camisa e faz a parte de trás das golas altas andar com o pescoço;
  `tools/corta_cabecas.py` costura o corpo sem roupa na beirada do colo e arruma as dobras da pele atrás dos braços. O pescoço da mulher
  se inclina 10 graus a mais para a frente, acompanhando o peito (`PESCOCO_F` em `tools/clipc.py`, `neck_lean` em `src/skin.c`);
- **raiz do cabelo e da barba**: cada vértice guarda quanto o couro cabeludo e o queixo escurecem com a cor do cabelo. É o que faz a cabeça
  raspada e a barba por fazer, e esconde a pele entre as mechas;
- **fios** (`tools/cabelo_fios.py`): uma folha de 256x256 com transparência, pintada fio por fio (sombra, corpo e brilho): lençol da raiz à ponta,
  mechas com as pontas recortadas, fios avulsos, trança, barba, bigode, couro e metal das amarras. Os tons são cinza e a cor do cabelo vem do
  vértice, então a mesma folha serve para todo mundo;
- **cabelos e barbas** (`tools/cabelos.py`): montados por código com lençóis e mechas em camadas que seguem a forma da cabeça e caem por cima
  dos ombros, tranças de três pernas, coques e rabos. Debaixo do gorro aparecem só as pontas compridas; debaixo do capuz, um cabelo rente. A
  barba acompanha a mandíbula na fala;
- **balanço** (`src/pelo.h`, conta em `src/skin.c`): o que cai solto fica preso a cadeias de nós (até 36 por penteado). Cada nó tem uma mola para o
  lugar dele no penteado, sente a inclinação da cabeça, o giro do corpo, as arrancadas e a brisa, guarda o comprimento e não atravessa o
  peito, as costas nem o chão. Só quem está a menos de 5,5 m balança, no máximo 16 cabeleiras e barbas de uma vez; de longe o cabelo vai duro,
  sem imagem e com poucos triângulos;
- **no PS2** as cabeças de perto são desenhadas juntas no fim dos personagens (`skin_heads_flush` em `src/skin.c`): as duas imagens passam uma
  vez por quadro pela vaga das roupas dos moradores, só o nível de 128x128 (22 KB cada) durante o jogo e a imagem inteira nas conversas, lojas,
  equipamentos e criação. Depois delas vem a folha dos fios, na mesma vaga, e os cabelos e barbas são misturados por cima da cena. De longe a cor vai nos vértices, sem imagem;
- todos piscam: as pálpebras são calotas na cor da pele em volta do olho, com os cílios, desenhadas só durante a piscada (0,13 s a cada 2,5 a 6 s).

As animações de gente ficam em `src/clip_data.c` (gerado por `tools/build_combat.py`): só o giro de 22 ossos em quatérnios de 16
bits e a posição do quadril, com um quadro onde faz falta (juntos nos golpes rápidos, longe nas pausas; o erro fica abaixo de uns
poucos milímetros). As posições saem da cadeia de ossos na hora, então o mesmo golpe serve para homem, mulher, bandidos e
mortos-vivos, e os dedos vêm de umas poucas poses de mão. Todas as animações, já com as de combate e as do arco, ocupam 508 KB; antes, sem elas,
eram 2,6 MB.

**Casas e taverna** são construções próprias, modeladas por código em `tools/build_casas.py` (as malhas não vêm de pacotes;
a madeira e a pedra usam as texturas do kit de Quaternius): casa de toras, casa de tábuas, casa de pedra e a taverna de dois pisos, com alicerce, degraus, portas entalhadas,
janelas com venezianas, tábuas entalhadas nos oitões, cabeças de dragão ou de cavalo na cumeeira, chaminé, lenha
empilhada e lampiões. O telhado é de **tabuinhas de madeira** em fileiras. A luz do dia e as sombras dos cantos são assadas na
cor dos vértices. A banca, a forja, a mesa e os caixotes ainda usam peças do **Medieval Village MegaKit** de
[Quaternius](https://quaternius.com) (CC0; cópia só com glTF em
[J-Ponzo/gltf-medieval-village-megakit](https://github.com/J-Ponzo/gltf-medieval-village-megakit)).

- Tudo sai de `python3 tools/build_props.py PASTA/glTF`, em duas versões: perto (1.600 a 2.600 triângulos nas casas, 4.500 na
  taverna) e longe (150 a 370). `tools/cor_longe.py` desenha as duas por quatro lados e acerta a cor da versão de longe, para a troca não
  aparecer. As faces que ninguém vê são jogadas fora.
- As versões de perto só existem na memória quando o herói está chegando (`prop_stream` em `src/world.c`).
- **Luz dos lampiões e das janelas**: cada vértice das casas e do chão guarda quanto recebe dos lampiões por perto; à noite essa
  luz é somada em 16 passos, conforme escurece, e os vidros das janelas acendem.
- **Quadriláteros na VU1**: paredes, tábuas e tabuinhas são quase todas de quatro lados. O microprograma ganhou um laço que
  desenha cada uma como uma tira de 4 vértices: 88 ciclos por dois triângulos em vez de 132 e um terço a menos de memória. Por isso as casas
  novas têm muito mais detalhe e a vila continua com quase o mesmo tempo de desenho de antes.

**Castelo, fazenda, cabana e casas das outras vilas** também são modelados por código, em `python3 tools/build_lugares.py` (`src/lugar_data.c`): o
castelo em peças (torres, muros, portão com grade, torreão com bandeira, salão, torrinhas, mureta da subida) e inteiro numa malha só para ver de longe,
celeiro, casa de telhado de palha, cabana de toras com varanda e alicerce de pedra, casa de tábuas da praia, moinho com as pás girando, três cercas, carro
de boi, poço de degraus com sarilho, ponte, trapiche, barcos, redes, hortas, lenha, feno e os três baús. As imagens de referência são do autor do jogo e
não estão no repositório.

**Estradas** (`src/road.c`): o traçado são curvas suaves (Catmull-Rom) entre as vilas. O leito de terra batida, os dois sulcos de
carroça e as beiras irregulares com cascalho são faixas recortadas nos próprios triângulos do terreno, com textura própria
(`tex_estrada` em `tools/make_textures.py`), e vão na mesma malha da VU1 do pedaço de chão. O relevo é alisado debaixo da
estrada. As praças das quatro vilas são calçadas com pedras em círculos, e as entradas têm lampiões e cercas. Onde duas estradas
se encontram, ou uma estrada entra na praça, a terra batida é desenhada como uma área só (`chunk_roads` em `src/world.c`): vale
a borda mais próxima, com o canto arredondado, e a beira com capim e pedrinhas dá a volta no contorno sem atravessar o caminho.
O desvio do cemitério sai da estrada de Ventoalto em curva, com os sulcos se separando aos poucos.

**Texturas**: fotos do [ambientCG](https://ambientcg.com) (CC0: grama Grass007, terra Ground015, rochas Rock003/021/024/026,
neve Snow013, areia Ground025, casca Bark001/Bark002, tábuas Planks004/Planks023B), texturas do kit de
Quaternius (madeira, pedra, tijolo, reboco) e outras procedurais (folhas, água, tabuinhas e entalhes, estrada e calçamento,
lápides e runas). Os originais reduzidos ficam
em `assets/textures/`; `python3 tools/build_textures.py` gera `src/tex_data.c` em 8 bits com paleta
(24 texturas em 384 KB de VRAM, fora os mipmaps).

Para refazer os modelos: ajuste os caminhos no topo de `tools/human.py` e rode
`python3 tools/build_humans.py src`, que regenera `src/skin_data*.c`. Para refazer as animações: `python3 tools/build_combat.py`
(só precisa do que está no repositório). Os clipes que vieram antes do combate novo (conversar, arco, sair da
terra...) ficam em `tools/clips_src.npz`, extraídos do que `build_humans.py`, `build_ual2.py`, `build_bow.py` e `build_rise.py`
geraram. A ordem completa, quando a malha das roupas muda: `build_clothes.py`, `refaz_niveis.py`, `patch_pulsos.py`, `build_combat.py`, `poses_do_jogo.py` (fotografa
as poses do próprio jogo para os passos seguintes), `build_cabecas.py`, `corta_pescocos.py`, `patch_capuz.py`, `corta_cabecas.py`, `build_maos.py`, `tira_furos.py`, `vestidos.py` e `build_armas.py` (com `mede`, ele diz quanto o escudo pode encostar em cada roupa). O arco, a
flecha e a aljava são de `build_arco.py`.

Cada personagem tem uma versão detalhada (perto) e uma leve (a mais de 10 m):

| Personagem | Perto (corpo + cabelo) | Longe |
|---|---|---|
| Herói / heroína | ~3900 da roupa + 1270 da cabeça + 560 a 1440 de cabelo e 90 a 660 de barba | a mesma roupa + 360 + 90 a 490 e 20 a 140 |
| Heroína de vestido | 3870 (azul) ou 4780 (camponesa), saia incluída, + a mesma cabeça e cabelo | o mesmo vestido + 360 + o cabelo |
| Moradores e bandidos | ~2200 + 1270 + o mesmo de cabelo e barba | ~750 + 360 + o mesmo de cabelo e barba |
| Moradoras de vestido | 1880 (azul) ou 2240 (camponesa), saia incluída, + 1270 + o cabelo | 550 ou 680 + 360 + o cabelo |
| Morto-vivo | ~2330 | ~790 |
| Senhor Draugr | ~2990 + cabeça | ~1000 + cabeça |

## Vila de Pedrafria

- **Moradores com rotina e falas**: Ulf (ferreiro, martela na bigorna), Ingrid (armazém, atrás da banca),
  Helga (taverna, anda entre a porta, as mesas e os barris), Sven (pastor) e Astrid (moradora), que se
  encontram no poço, acenam um para o outro e conversam com gestos, e Torvald (guarda), que faz a ronda e
  **defende a vila**: quando um lobo chega perto, ele saca espada e escudo, corre até o lobo e ataca, e
  depois guarda as armas e volta à ronda. As falas mudam com a missão e a cada conversa; o morador acena
  quando o jogador chega, vira para ele, conversa com gestos e a câmera faz o close no rosto.
- **Lojas** (X para falar, depois CIMA/BAIXO e X para comprar, BOLA para sair):
  - Armazém da Ingrid: poções de cura, magia e vigor, flechas, as roupas (camisa de linho, camisa de caçador e túnica de lã)
    e o capuz de couro.
  - Ferraria do Ulf: espada longa de aço, machado, maça, escudo de ferro, arco longo e as três armaduras (couro, cota de malha e aço).
  - Taverna do Javali Dourado: hidromel (vigor), ensopado (vida) e quarto para descansar (tudo cheio).
- Construções novas: taverna (casa comprida com duas chaminés, mesas e barris), ferraria com forja ao ar
  livre (lareira com brasas e fogo, coifa, bigorna e suporte de armas), banca do armazém com toldo e
  frascos, placas penduradas com o símbolo de cada loja e o poço de degraus no meio da praça. Em volta ficam mais casas, um celeiro com feno,
  hortas cercadas, um curral, carro de boi e árvores.
- Os moradores usam o rosto do herói ou da heroína, com cabelos, barbas, olhos e tons de pele próprios, e as roupas de tecido, cada um com as suas cores; as malhas ficam
  prontas na VU1 (`skin_variant` em `src/skin.c`) e quem usa a mesma peça com a mesma cor divide a malha.
- Lojas: a câmera recua com suavidade e deixa o vendedor à esquerda; a lista fica no canto inferior direito.
- Forja com chamas, brasas e fumaça; chaminés soltando fumaça; faíscas na bigorna do Ulf, no escudo
  e nos golpes nos draugr; sangue nos lobos e no jogador; bola de fogo com rastro e explosão.

## Vilas novas: Freixal, Ventoalto e Brumafunda

Há mais três vilas, ligadas a Pedrafria por estradas, cada uma com **placas de estrada** (poste de
madeira com tábuas apontando para onde a trilha leva; o nome aparece na tábua quando o herói chega perto) e com o
**nome na tela** ao entrar. Cada vila tem dois moradores com rotina pela praça (poço, lenha, casas) e falas
próprias, e **uma missão**:

- **Freixal** (noroeste, vila de lenhadores na beira da mata, de cabanas de toras com alicerce de pedra): Erik perdeu o machado do avô fugindo dos lobos. O
  machado fica no chão da mata (brilha de leve); X pega, e Erik paga na volta.
- **Ventoalto** (nordeste, vila de pastores, de casas de palha com celeiro, moinho de vento e trigais): Leif pede para acabar com a matilha de 4 lobos que fez toca entre as pedras
  perto do pasto.
- **Brumafunda** (sudoeste, vila de pescadores, de casas de tábuas; a estrada segue até a praia, com o trapiche e os barcos): Yrsa, a curandeira, pede para destruir os 3 mortos que acordaram no túmulo
  antigo (seis covas em volta de uma pedra com runas); eles saem da terra quando o herói chega perto.

Os inimigos das missões aparecem quando o morador pede ajuda e não renascem. A bússola marca as missões das vilas em
**azul** (o lugar, o inimigo mais perto ou quem pediu, na hora de entregar), e a pausa tem a lista **Missões das vilas**.
As falas dizem para que lado ir ("ao norte", "a sudoeste"...), calculado pelo lugar escolhido na carga.

As malhas dos moradores (cada um com cores próprias) só existem perto do herói: são montadas aos poucos (no máximo uns 2.600 triângulos por quadro) quando ele
chega a 64 m e soltas a 85 m. Antes só cabiam 8 aparências e os moradores novos ficavam invisíveis.

## Dia e noite

Um dia inteiro dura cerca de 10,5 minutos (o jogo começa às 6h). O céu e a neblina mudam com a hora, com um
entardecer e um amanhecer alaranjados; à noite tudo fica azul-escuro: o terreno, as casas e as árvores da VU1
recebem a "tinta" da noite pelas constantes do microprograma (a mesma conta da tinta dos inimigos irritados; o
laço com textura, que desenha o chão, a grama, as casas e as pedras, também faz essa conta: antes ele pulava essa parte
e no PS2 o chão ficava verde-claro de noite), e o que o EE desenha recebe a mesma conta na hora de projetar (menos o que brilha: brasas e
fogo). As nuvens escurecem, as sombras ficam fracas, aparecem a lua e as estrelas (atrás de tudo) e as
fogueiras iluminam em volta.

**Fogueiras**: só os acampamentos de bandidos têm fogueira (as praças das vilas não têm mais; em Pedrafria continua a forja do Ulf), e elas só ficam
acesas à noite; de dia ficam a lenha e a cinza fria, sem fumaça nem luz. Cada acampamento tem um modelo (`tools/build_fogueira.py`): lenha
em pé, lenha em estrela ou caldeirão no tripé, com roda de pedras chamuscadas, casca que vira carvão perto do fogo e brasas que acendem com a
chama, numa clareira de terra pisada. As chamas (`tools/build_chama.py`, `src/chama_data.c`) são 16 quadros de um fogo simulado, que se repetem sem
emenda; cada fogo junta três ou quatro camadas deles em tempos diferentes (`draw_flames` em `src/game.c`).

**Luz das fogueiras**: à noite cada fogo aceso perto do herói (fogueiras, forja) vira uma luz quente que treme com a
chama (raio de 10 m; 7 m na forja). O chão em volta recebe a luz por vértice, mais forte perto do fogo e
virada para ele (meia-Lambert com a normal de cada triângulo): na VU1 a luz fica em três bytes de cada vértice com textura
e o microprograma a soma depois da tinta da noite, para ela não ser apagada, sem deixar a cor passar de 255. Quanto cada vértice recebe de cada fogo é
medido uma vez só, quando o fogo acende ou a malha do chão fica pronta (`vu1_luz_lista` em `src/vu1.c`, `terrain_lights` em `src/world.c`); a cada quadro
o EE só multiplica pela força da chama, com uma tabela. Personagens (herói, moradores, inimigos), casas, a forja, caixas e árvores perto do
fogo recebem uma luz só, no meio deles: menos "noite" e um tom laranja. Não há mais disco de brilho em volta da
chama: só a chama, as faíscas, a fumaça e a luz que ela joga em volta. A pausa mostra a hora
e o jogo salvo guarda a hora.

## O mapa

O relevo, o rio, as falésias e as matas são desenhados por `python3 tools/build_mapa.py`, que gera `src/mapa_data.c`: uma grade de alturas de 16 m para
o mundo de 4 x 4 km, outra de 8 m para a parte das vilas, as linhas do rio e dos paredões e as manchas de mata, pinheiro e campo seco. O `src/mapa.c`
junta tudo na hora e põe o miúdo que a grade não tem: calombos, cristas, sulcos nos paredões, as margens do rio e o morro do castelo.

| Lugar | Onde | O que tem |
|---|---|---|
| Castelo de Valdrun | nordeste de Pedrafria, no alto do morro | tomado por bandidos; torreão, salão e um baú de latão no pátio |
| Fazenda dos Trigais | no pé do morro, depois da ponte | celeiro, casa, carro de boi e trigais dos dois lados da estrada |
| Rio | da serra do norte até o mar, passando pelo lago | margens com pedras roladas e capim alto; dá para atravessar nos trechos rasos |
| Trilha da serra | sai de Freixal para o nordeste | cabana de toras e, no fim, o campo de flores entre os paredões |
| Platôs | leste | mesas de pedra e blocos claros |
| Praia | sul de Brumafunda | falésia de areia, trapiche, barcos e troncos |

- **De longe** (`src/longe.c`): perto da câmera o chão são pedaços de 16 m, com estradas, praças e capim; dali até o fim do mundo, quadrados de 32 a
  1024 m, cada um uma malha de 8 x 8 faces, que se dividem conforme o herói chega. São uns 30 a 50 quadrados por quadro, e dá para ver o castelo e a serra
  de qualquer lugar. Uma saia pendurada na beira de cada quadrado tapa as frestas entre um tamanho e outro.
- **Malha compacta** (`src/vu1_comp.h`): posição, cor, luz e textura em 18 bytes por vértice, em vez de 64, desempacotados pelo VIF1. O cenário
  novo tem perto do dobro de triângulos do antigo e, no pior lugar (a praça de Pedrafria), ocupa menos memória.
- **Sem beco sem saída** (`preso_confere` em `src/game.c`): descer uma encosta sempre dá, subir nem sempre. Se uma encosta segura o herói por uns segundos, o
  jogo percorre os arredores com as mesmas regras de andar e, se não houver mesmo saída, deixa escalar. Jogos salvos em mapas antigos acordam no chão
  bom mais perto (`chao_perto`).
- **Fim do mundo**: serras nevadas cercam os 4 x 4 km.
- **Mapa do Select** (`src/carta.h`, `src/carta_data.c`): o quilômetro das vilas visto de cima, em relevo de verdade. `python3 tools/build_carta.py` compila o
  código do jogo no PC (`tools/carta_dados.c`), pergunta a ele a altura, a cor do chão, as árvores, as casas e as estradas e pinta uma imagem de 511x511
  pontos com 256 cores; rodar de novo quando o mapa mudar. No jogo são quatro malhas compactas de 32 x 32 quadrados (uns 380 KB, montadas ao abrir e
  soltas ao fechar), cada uma com um quarto da imagem, que passa pela vaga das roupas dos moradores durante o quadro. As nuvens da beirada são as do céu.
  Os lugares novos aparecem quando o herói chega perto (`lugares` em `src/carta.h`: raio e ponto de chegada de cada um); a viagem rápida gasta o tempo de
  ir a pé e não funciona com inimigos por perto.

## Combate

Cada arma tem a própria sequência de três golpes e um golpe forte, com passos, giro do quadril e do tronco, volta do golpe e recuperação:

- **Espadas**: corte na diagonal, revés subindo e corte por cima da cabeça. Forte: arma o corpo atrás e varre a frente inteira.
- **Machado**: mais lento, a lâmina vem atrás e morde. Forte: salta e racha, derrubando quem estiver embaixo.
- **Maça**: arcos largos, com o peso puxando o corpo. Forte: um moinho ao lado do corpo e uma pancada no chão.
- **Punhos**: jab, direto e gancho. Forte: gancho de baixo com o corpo inteiro.
- **Todas**: ataque correndo, estocada depois da esquiva e empurrão com o escudo ou com o pé.
- **Nas duas mãos**: sem escudo equipado, a espada, o machado e a maça vão nas duas mãos. O dano sobe 30% e a pancada desequilibra mais; em troca a
  armadura vale três quartos, e defender com a arma deixa passar 28% do golpe e cansa mais. Tem animações só dela: parado em guarda, pular, defender, aparar,
  levar pancada, o pulinho para trás e duas famílias de golpes (espadas; machado e maça). Andando e correndo a arma vai numa mão só, com o outro braço solto.
  Pôr um escudo volta para uma mão só. A tela de equipamentos mostra o dano e a defesa dos dois jeitos.

Como funciona (`src/game.c`, com os tempos em `src/combat_data.h`):

- O golpe leve começa na hora em que R1 é apertado. Segurando, o corpo espera armado e vira golpe forte. Outro toque no meio emenda na hora certa.
- O corpo vira para o alvo enquanto arma o golpe, e o passo cresce ou encolhe para a arma chegar nele. Com o analógico para o lado ou para
  trás dá para golpear andando.
- Cada inimigo é atingido quando a lâmina passa por ele, uma vez por golpe. Na pancada, a arma prende por um instante (0,05 a 0,1 s), e a
  lâmina deixa um rastro leve no ar.
- **Equilíbrio**: pancadas leves interrompem quem ainda está armando o golpe; muitas seguidas, golpes fortes e empurrões fazem cambalear;
  os golpes fortes do machado e da maça derrubam. Depois de três sustos seguidos o inimigo aguenta e responde.
- **Aparar**: L1 apertado até 0,24 s antes da pancada (e solto um pouco antes, para não valer apertar sem parar).
- **Esquiva**: o corpo passa pelos golpes durante o salto ou o rolamento. Na hora exata é **perfeita**: o tempo desacelera, o vigor volta um pouco
  e o próximo golpe sai 50% mais forte. Ela corta o começo e a volta dos golpes, nunca o meio.
- **Inimigos**: bandidos têm guarda de adagas, corte, corte duplo e bote, rodeiam o herói e saltam para trás; os mortos-vivos batem com a garra
  direita, emendam a esquerda ou descem os dois braços; lobos dão o bote e se afastam em curva. Só dois batem ao mesmo tempo, e um
  brilho curto na mão avisa quando o golpe vai sair. O golpe pesado do Senhor Draugr derruba o herói.
- Em luta a câmera do ombro recua para o corpo inteiro aparecer, e nos avanços ela alcança o herói um instante depois. Se um inimigo de pé
  fica entre ela e o herói, ela sobe e olha por cima dele; quando o herói é derrubado, ela recua e desce para mostrar o corpo no chão.

As animações foram feitas para o jogo por `tools/build_combat.py`: `tools/rig.py` é o boneco (quadril, tronco, pés plantados no chão, mãos por
IK, direção da lâmina e do escudo), `tools/golpe.py` transforma as poses em movimento (o quadril puxa o tronco, que puxa a mão, que puxa a lâmina;
os passos; o fio alinhado com o corte) e `tools/clipc.py` compacta. Os golpes e a guarda com as **duas mãos** estão em `tools/duas.py`.
Lá a arma manda: a pose diz onde o cabo está e para onde aponta, e `tools/bracos.py` procura, para o golpe
inteiro de uma vez, o giro das mãos, a abertura dos cotovelos e o quanto o cabo pode chegar para o lado sem forçar pulso nem ombro. No jogo, a mão esquerda é
levada de novo ao cabo a cada quadro (`pose_duas` em `src/skin.c`), porque as misturas entre dois clipes a tirariam dele, e larga quando não alcança. O
machado e a maça giram dentro das mãos quando o golpe volta pelo outro lado, para o fio ir na frente (`gira_th2` em `src/combat_data.h`).

**Andar e correr** (`tools/gente.py`): os movimentos são de gente de verdade, medidos por `tools/mede_passos.py` em gravações do banco de captura de movimento da
Carnegie Mellon, de uso livre. São cerca de 150 passos de três pessoas: cada um vira metade do ciclo, os do pé direito são espelhados, e a média tira o
jeito de cada pessoa e o tremido (o resultado, com 38 KB, é `tools/passos_gente.npz`).

- **Pés no chão**: o corpo do jogo tem outro tamanho e outra velocidade, então a ponta do pé é posta de volta no chão, andando para trás na velocidade do jogo
  (não patina), e no ar volta aos poucos para o movimento gravado. Correndo mais depressa do que as pessoas gravadas, o apoio encurta e o voo cresce.
- **O que vai nas mãos** muda só os braços; o tronco e as pernas são sempre os da gravação. Sem escudo, a arma vai numa mão só, baixa ao lado do corpo andando e
  na frente correndo, com o outro braço solto; com escudo, ele vai no antebraço; o arco vai na mão esquerda, ao lado do corpo; os bandidos correm com as adagas para a
  frente. São as tabelas `ARMA`, `ESCUDO`, `ARCO` e `ADAGA`.
- **De pé**: com perigo por perto, em guarda; passado ele, a arma desce para o lado da perna e, sem escudo, depois de 7 s parado, vai apoiada no ombro.
- **O corpo acompanha** (`corpo_balanca` em `src/game.c`, `corpo_inclina` em `src/skin.c`): por cima do clipe, uma mola joga o tronco para a frente ao arrancar,
  segura para trás ao parar e o deita um pouco para dentro nas curvas. Os pés não mudam de lugar.
- Ao arrancar a passada cresce junto com a velocidade (trote, corrida, disparada), e o primeiro passo sai com a perna de trás já subindo. Nos quatro passos o pé
  esquerdo está no chão na mesma hora do ciclo, então mudar de ritmo não troca de pé. O barulho do passo sai no quadro em que o pé encosta no chão (`som_dos_passos`).

Crédito das gravações: *The data used in this project was obtained from [mocap.cs.cmu.edu](http://mocap.cs.cmu.edu). The database was created with funding from NSF
EIA-0196217.* Foi usada a conversão para BVH de Bruce Hahne (cgspeed.com). Os arquivos originais não estão no repositório.

**Sacar e guardar**: a mão chega exatamente no cabo que está na bainha, fecha os dedos e só então a arma passa para ela (`_vira_mao`). Um clipe que
interrompe a mistura de outro parte da pose que estava na tela (`tira_foto` em `src/skin.c`), sem pulo. O rolamento e a queda vêm da **Universal Animation Library** 1 e 2 de
[Quaternius](https://quaternius.com) (CC0), com o rolamento mais baixo e rápido que o original. O cabo das armas passa pelo
meio do punho fechado, medido em cada corpo (`skin_pega` em `src/skin.c`, `PEGA` em `tools/rig.py`), com o fio na direção dos nós dos dedos.

## Inimigos novos e níveis por região

- **Animais** (`src/animais_data.c`, feito por `tools/build_animais.py` com o pacote Ultimate Animated Animals de Quaternius, CC0): raposa, cerva e
  cervo nascem nas matas em volta do herói, no mundo inteiro; cachorro, vaca e touro ficam nas vilas. Os silvestres percebem o herói, erguem
  a cabeça e olham; se ele chega perto ou vem correndo, fogem por alguns segundos, até ficar longe, e voltam a pastar. O gado só dá passagem, e o
  touro ataca se apanhar. O clipe de andar e o de galope tocam no ritmo do quanto o bicho andou de verdade (`passada` em `src/game.c`), então as
  patas não patinam; o corpo se deita na encosta, e ele contorna o que estiver na frente. Vale também para os lobos.
- **Bandidos** (3 acampamentos, cada um com a sua fogueira, baú, caixotes e barril, a uns 45 m das estradas entre as vilas; 3 bandidos em
  cada): usam o corpo e as animações do herói, com três aparências. Gritam ao ver o herói, deixam ouro e às vezes uma
  poção. Todos vestem **túnicas de lã com gorro** em cores escuras.
  - **Duas adagas** (túnica marrom) e **uma adaga** (a bandida de túnica cor de ferrugem): mais rápidos para correr e golpear,
    com golpes mais fracos.
  - **Arqueiro** (túnica verde escura, aljava no quadril): vê o herói de mais longe (22 m), saca o arco, mantém distância (de 9 a
    20 m, recuando de costas se o herói chega perto), para, puxa a corda e atira; a flecha erra mais de longe e o
    escudo segura de frente. Se o herói chegar a 4,5 m, guarda o arco nas costas e luta de adaga. Morto, deixa de 3 a
    6 flechas.
- **Mais lobos nas matas fechadas**: 7 matilhas de 3 ou 4 lobos nas manchas de mata mais densa (longe das vilas,
  tocas, acampamentos e do cemitério). Mortos, voltam para a mata depois de 2,5 minutos, se o herói estiver longe.
- **Draugr à noite**: de noite todos os draugr (menos o chefe) batem até 50% mais forte, andam 35% mais rápido,
  veem o herói de mais longe e ficam com os olhos brilhando em azul. Além disso, até 6 draugr extras saem da terra a
  22-36 m do herói (quase sempre na frente da câmera; nunca dentro das vilas nem do cemitério, que tem os seus). Ao amanhecer os que
  sobraram queimam e voltam para a terra. Os draugr mortos também voltam mais depressa à noite.
- Bandidos, animais das vilas e as matilhas da mata voltam para casa depois de 2,5 minutos mortos, se o herói estiver longe.
- **Níveis por região**: perto de Pedrafria (até 170 m) os inimigos são nível 1; no meio do mapa, nível 2; nos
  cantos, nível 3 (+40% de vida e +30% de dano por nível, e mais ouro e XP). A trava de mira mostra o nível.
- Os números de cada tipo (vida, corrida, alcance, dano, recarga...) ficam numa tabela só em `game.c` (`kinds`).

## Cemitério de Valdrun e o Senhor Draugr

A nordeste de Pedrafria (pelo portão leste, seguindo a placa) fica o cemitério, no lugar das antigas ruínas: muro de pedra, portal
de madeira com grade de ferro, lápides, cruzes, pedras com runas, árvores secas, velas acesas à noite, névoa rasteira e, no
fundo, o túmulo do chefe. Tudo é modelado por código em `tools/build_cemiterio.py`.

- **Os mortos saem das covas**: quando o herói chega perto, a terra se abre, aparece uma mão, depois a cabeça, e o morto se
  arrasta para fora e fica de pé (2,3 s). São 8, até 3 ao mesmo tempo de dia e 4 à noite. Enquanto saem já podem ser atingidos,
  mas não morrem. Alguns deixam uma poção.
- **O chefe só acorda depois que todos os outros do cemitério caem**: a tampa de pedra do túmulo se arrasta, ele sobe da fossa e
  salta para a frente do portal.
- **Senhor Draugr**: 780 de vida (+10% por nível do herói; antes 160) e 45 de dano por golpe (+5% por nível; antes 18). A cada
  três ataques ergue os braços e bate no chão, com 55% a mais de dano numa área de 3 m: dá para escapar rolando, correndo ou pulando, e quem é atingido cai no chão. Se o
  herói foge ou atira de longe, ele salta em cima. Só cambaleia três vezes, e com metade da vida se enfurece: olhos vermelhos,
  mais rápido e mais forte. Deixa 150 de ouro e 3 poções, e o baú do amuleto fica ao lado do túmulo.
- Quem foge (ou cai) deixa os que sobraram voltarem para a terra, e o chefe recupera a vida; os já derrotados continuam contando.
  Depois de 4 minutos longe, as covas se enchem de novo (o chefe derrotado não volta).
- As animações de sair da terra e do golpe pesado foram feitas para o jogo por `tools/build_rise.py` (poses com IK sobre o repouso
  de cada modelo). As mesmas valem para os mortos da noite e os da missão de Yrsa.
- Os inimigos agora contornam lápides, pedras e cercas em vez de ficar presos nelas.

## Arco e flecha

O herói começa com o **arco de caça** e 20 flechas (aljava no quadril direito, arco atravessado nas costas).

- **R2** é o arco: com ele guardado, ou com a espada na mão, o herói troca de arma e já puxa a corda (0,7 s). **R1** ou **L1** voltam para a espada, sem
  atacar: o golpe vem no próximo R1. O direcional para a direita também escolhe entre os dois, e **Quadrado** saca e guarda.
- Com o arco na mão e **sem perigo por perto**, o herói parado descansa: peso numa perna, a mão direita na cintura, o arco em pé ao lado do corpo,
  respirando e olhando em volta. Com um inimigo atento a menos de 26 m (ou logo depois de sacar, atirar ou levar uma pancada) ele fica **em
  guarda**: de lado, joelhos soltos, o arco na frente e a mão direita livre perto da aljava. **Anda** com o arco baixo ao
  lado do corpo e **corre** com ele na mão esquerda, na altura da cintura, enquanto o outro braço balança solto.
- **Segure R2** para puxar a corda: o herói gira o tronco de lado, estende o braço do arco e puxa a
  corda até o queixo, a câmera chega mais perto do ombro e aparece uma mira que fecha conforme a corda é puxada. **Solte R2** para atirar
  (precisa puxar pelo menos 0,4 s; puxada cheia em ~0,9 s dá mais dano e uma flecha mais rápida). Dá para andar devagar mirando.
- A flecha vai para onde o centro da tela aponta (primeiro inimigo ou chão no raio da câmera, até 70 m), com
  gravidade leve e compensada na saída, então acerta a mira. Com a mira travada (R3) ela vai no alvo.
- **Ataque furtivo**: flecha em inimigo que ainda não viu o herói dá dano dobrado. Inimigo atingido de longe
  persegue mesmo fora do alcance normal de visão.
- As flechas fincam no chão e nas árvores; passar por cima de uma flecha sua pega de volta.
- **Flechas** no Armazém da Ingrid (feixe de 10 por 15 de ouro) e na aljava dos arqueiros. O **arco longo** (Ferraria
  do Ulf, 150 de ouro) tem mais dano (x1,45) e flecha mais rápida, mas puxa mais devagar.
- **Arco, flechas e aljava** (`tools/build_arco.py`, `src/arco_data.c`) são partes do modelo, desenhadas pela VU1 junto com o corpo. O jogo
  escreve a cada quadro onde estão a empunhadura, os dois braços do arco, a corda, a flecha e a aljava (`arco_pose` em `src/game.c`), nos
  ossos das pontas dos dedos, que nenhuma malha usa. O comprimento da corda não muda, então os braços do arco vergam quando ela é puxada. A
  aljava é de couro costurado, com boca enrolada, duas cintas com rebites e ponteira de bronze; mostra até 9 flechas, conforme quantas restam,
  e se afasta da coxa quando a perna abre.
- **As mãos seguram o arco de verdade** (`tools/maos.py`): os dedos da esquerda dão a volta na empunhadura, que fica na palma, e os da direita
  prendem a corda em gancho e abrem no tiro. Parado ou andando, o arco fica um pouco virado na mão, com a corda por fora do braço.
- **O escudo nas costas** tem um osso só dele: com o arco guardado entre os dois ele fica afastado; quando o arco sai, encosta na roupa (quanto,
  em cada uma, está medido em `tools/build_armas.py`) e abre espaço de novo antes de o arco voltar (`escudo_pose` em `src/game.c`).
- As animações foram feitas para o jogo (o pacote de arqueiro de Kevin Iglesias, que não é CC0, serviu só de
  referência visual para as fases do movimento):
  - **puxar** (0,8 s: a mão busca a flecha na aljava, ergue o arco, encaixa a flecha e puxa a corda até o canto da boca enquanto o tronco termina
    de virar de lado), **mirar** e **soltar** vêm de `tools/build_bow.py`;
  - **sacar** e **guardar** (a mão esquerda vai às costas e volta com o arco, sem parar as pernas de quem está andando), **parado em guarda**, **parado descansando**,
    **andar**, **correr** e **disparar** com o arco são de `tools/build_combat.py`; os passos são os de **Andar e correr**, em Combate. O passo não pula quando se saca ou
    guarda no meio da corrida.
  - Os mesmos clipes servem para o herói, a heroína e os bandidos arqueiros, que sacam o arco quando veem o herói.

## Jogo salvo (Memory Card)

Na pausa, **SALVAR JOGO** grava no Memory Card do slot 1 (pasta `LENDASDONORTE`, cerca de 40 KB). No navegador do PS2 o jogo
salvo aparece com o título "LENDAS DO NORTE / PROGRESSO" e um ícone 3D do escudo do herói (`icon.sys` e `lendas.ico`,
gerados por `tools/build_icon.py`). Na tela de título, se houver jogo salvo, aparecem **CONTINUAR** e **NOVO JOGO**.
Ficam guardados: posição, vida/magia/vigor, nível, ouro, poções, aparência do herói (com rosto, corpo e marcas), equipamentos, os lugares
descobertos e a marca do mapa, a missão de Bjorn, os baús abertos (também os dos acampamentos), as missões das vilas (os inimigos que faltavam voltam ao lugar), a hora do dia, o arco, as
flechas e o modo (espada ou arco). O arquivo tem conferência (soma) e versão: um jogo salvo danificado é recusado com
aviso. Jogos salvos de versões antigas continuam abrindo (os atalhos do direcional começam no padrão). Quem já tinha um jogo salvo muda o rosto em **APARÊNCIA**, na pausa. Um jogo salvo antes do arco (versão 1) ganha o arco de caça com 20 flechas; as
armaduras de jogos salvos antigos voltam ao inventário, agora com os modelos novos, e um jogo salvo de antes do capuz abre sem ele. Usa os módulos `MCMAN`/`MCSERV` da ROM
do console; no simulador de PC vira o arquivo `lendas_save.bin` (ou o de `SAVEFILE`).

## Som

Músicas e efeitos, todos **CC0** (domínio público), vindos do [OpenGameArt](https://opengameart.org) — obrigado aos autores!

- **Músicas**: *Medieval: Harvest Season* (vila), *Medieval: Exploration* (fora da vila) e *Medieval: Battle* (combate),
  de **RandomMind**; *The Boss Approaches* (versão sem guitarras, chefes), de **Umplix**. Tocam em streaming do disco
  (`SOM/*.PCM`, 22050 Hz estéreo) com troca suave entre faixas: chefe > combate (segue 5 s depois da luta) > vila
  (até 90 m de uma vila) > exploração.
- **Efeitos** (`SOM/SONS.PAK`, ADPCM do SPU2): passos *Fantozzi's Footsteps* (qubodup), espada e escudo
  *20 Sword Sound Effects* e *10 Impact/Shield Blocks* (StarNinjas), golpes *37 hits/punches* (qubodup), voz do herói
  *Voice Clip Pack - Male Adventurer RPG* (wolfwoot) e da heroína *Female RPG Voice Starter Pack* (cicifyre),
  lobos *Dog Snarl Grunt Grumble* (qubodup) e *Wolf Monster Sound* (CaveboyTup), mortos-vivos *Zombie moans*
  (Darsycho) e *Zombie Pain* (Vinrax). A terra se abrindo, a tampa de pedra, o impacto no chão e o rugido do chefe foram feitos
  por `tools/build_sounds.py` (os três primeiros por síntese, o rugido a partir do gemido CC0).
- No PS2 o som usa o **audsrv** do PS2SDK (módulo embutido no ELF), tudo na linha principal do jogo: a cada
  quadro a música é misturada de um buffer de ~1 s por faixa e entregue ao audsrv só no espaço livre dele, e o disco é
  lido em segundo plano (`sceCdRead` sem esperar, 32 KB por vez), então o jogo nunca para esperando o disco.
  Se algo falhar (módulo, disco), o jogo segue mudo. `tools/build_sounds.py` refaz `SONS.PAK`, `src/sons.h` e as
  músicas em `assets/som/musica/` (o CI converte para PCM com ffmpeg).

## Estrutura

- `src/render.c`: pipeline 3D no EE (transformação, recorte, luz, neblina)
- `src/world.c`: terreno procedural, cenário e colisão
- `src/road.c`: traçado das estradas
- `src/mapa.c`, `src/mapa_data.c`: relevo, rio e falésias (dados gerados por `tools/build_mapa.py`); `src/longe.c`: o terreno de longe
- `src/lugar_data.c`, `src/natureza_data.c`: castelo, fazenda, casas das vilas e baús; árvores, pedras, trigo e flores (gerados por `tools/build_lugares.py` e
  `tools/build_natureza.py`)
- `src/prop_data.c`, `src/tree_data.c`, `src/tex_data.c`: modelos e texturas (gerados por `tools/`)
- `src/clip_data.c`, `src/combat_data.h`: animações e tempos dos golpes (gerados por `tools/build_combat.py`)
- `src/game.c`: jogador, inimigos e missão
- `src/telas.h`: HUD, pausa, equipamentos, criação de personagem, conversas, lojas e telas (incluído por `game.c`)
- `src/ui.c`, `src/ui_data.c`: desenho 2D (letras, ícones, barras, linhas) e os atlas gerados por `tools/build_ui.py`
- `src/abertura.c`, `src/abertura_data.c`: tela de abertura com a logo da D20 Games (gerada por `tools/build_abertura.py`)
- `src/cabeca_data.c`: rostos e pescoços; `src/cabelo_data.c`: cabelos, barbas e a folha dos fios (gerados por `tools/build_cabecas.py`)
- `src/rosto.c`: editor de rosto e rostos prontos; `src/marcas_data.c`: cicatrizes, pinturas e rugas (gerado por `tools/build_marcas.py`)
- `src/base_data.c`: roupa de baixo e corpo (gerado por `tools/build_base.py`, com as mãos de `tools/build_maos.py`)
- `src/vestido_data.c`: vestidos da heroína e das moradoras (gerado por `tools/vestidos.py`); `src/saia.h`: cadeias que fazem a saia balançar
- `src/nuvem_data.c`: nuvens e lua (gerado por `tools/build_nuvens.py`); `src/nuvem.h`, `src/ceu.h`: onde ficam e como são desenhadas (parte de `render.c`)
- `src/criador.h`, `src/carta.h`: telas do criador e do mapa (parte de `telas.h`); `src/carta_data.c`: o mapa em relevo (gerado por `tools/build_carta.py`)
- `src/pelo.h`: cadeias que fazem o cabelo e a barba balançar
- `src/chama_data.c`: quadros das chamas (gerado por `tools/build_chama.py`)
- `src/armas_data.c`, `src/arco_data.c`: armas, escudos, arcos, flecha e aljava (gerados por `tools/build_armas.py` e `tools/build_arco.py`)
- `src/cloth.c`: tecido simulado (Verlet) para capas e para a aba de pano da armadura
- `src/skin.c`: animação por esqueleto (skinning) com transição suave entre animações
- `src/skin_data*.c`: modelos convertidos (gerados)
- `src/outfit_data.c`, `src/outfit_data_f.c`, `src/outfit_data_z.c`: roupas, armaduras, capuz e mortos-vivos, malhas e
  texturas (gerado por `tools/build_clothes.py`)
- `src/platform_ps2.c`: vídeo (gsKit) e controle (libpad). A tela troca a cada 2 vsyncs (30 FPS fixos; compile com
  `-DLDN_60FPS` para soltar). Toda espera pelo GS/VU1/DMA tem limite de 0,5 s: se o vídeo travar, o caminho
  gráfico é reiniciado (contado no HUD como `GS`) em vez de congelar o jogo; se ainda assim o jogo parar, um vigia
  mostra uma tela com a etapa, os registradores do DMA/VIF/GIF/GS e o PC do EE (endereços do `lendas.elf`)
- `host/`: versão de teste para PC, que gera capturas de tela. `ROBO=1 SCRIPT=host/roteiro_missao.txt host/lendas_host` joga a
  missão inteira sozinho (no fim deve mostrar `st=5 q=5 boss=1 amu=1`); `ROBO=7160` com `host/roteiro_cemiterio.txt` mata lobos
  pelo mapa e depois fica parado no cemitério, para conferir que os mortos continuam atacando (a vida tem de cair). Para fotos: `ABERTURA=1` mostra a tela de abertura (sem ele o teste começa direto no jogo), `SEMCUT=1` pula a cena da chegada, `SEMINIM=1` tira os inimigos,
  `HORA=22` escolhe a hora, `CAMVIL` e `CAMFOGO` põem a câmera num personagem ou numa fogueira, `FOGUEIRA=0` a `2` escolhe o modelo e
  `PELOFIXO=1` desliga o balanço do cabelo. `BICHO=5,1,6` põe um bicho (tipo, clipe, distância) na frente do herói e `CAMEN` põe a câmera nele.
  `CAMREL=x,altura,z,giro,inclinação` põe a câmera em qualquer ponto do mapa (altura acima do chão, ângulos em radianos) e `CAM` faz o mesmo com a altura
  absoluta. `PLPOS=30` escreve a posição do herói a cada 30 quadros, `OBJLISTA=1` lista os objetos do cenário e `NOSTAT=1` conta os quadrados do terreno de longe.
  `HEROSEX`, `HEROSKIN`, `HEROCORPO=3:-2:1`, `ROSTO=0=3,16=-2` e `HEROMARCA=0:2:0:1:5:3` montam o herói (sexo, pele, corpo, ajustes do rosto e marcas) e
  `HEROITENS=-1` tira o traje; `HEROSTAT=1` escreve a cada quadro a posição, a velocidade, o clipe e o vigor dele; `LUGARES=1` mostra todos os lugares do mapa e `CARTAVER=x,z,zoom` escolhe o que ele mostra.
  O simulador monta e desenha os personagens pelo mesmo caminho do console, a partir dos lotes empacotados (`EEPERS=1` volta ao caminho do EE, para comparar),
  e desconta as malhas da memória como o PS2 (`MEMMAX=1` mostra o pico, `MEMMB` muda o total). Para medir: `PERFILQ=1` escreve o tempo de cada parte em cada
  quadro, `FUNDOSTAT=1` o de cada tarefa de fundo, `TERSTAT=1` o que falta do terreno, `SOBRA=0` tira o tempo livre dos quadros, `PERFHUD=1` mostra o medidor
  inteiro e `PREFALTA=1` carrega tudo antes de começar a contar. `VUCONFERE=1` confere que nenhuma malha muda depois de entrar na fila do quadro
- **Simulador com a VU1 de verdade** (`bash host/monta_emu.sh PASTA_DO_PS2SDK SAIDA`, `host/vu1_emu.c`): em vez da imitação de `host/vu1_host.c`, usa o
  `src/vu1.c` do PS2. A cadeia DMA que ele monta passa por um DMAC, um VIF1, o microprograma (`src/vu1_draw.vsm`, traduzido para C por `tools/vu_c.py`) e um
  GIF, e a imagem sai dos pacotes que iriam para o GS. Com `EMU_TARDE=1` cada coisa acontece no momento mais tarde que o console permite, com `EMU_ACASO=3` a
  VIF1 e o GS demoram tempos sorteados e com `EMU_SERIE=1` o quadro vai em série: a imagem tem de sair idêntica nos quatro. `EMU_TEMPO=1` estima os tempos do
  PS2, com o custo de cada etapa medido no console

## Telas

O HUD, a pausa, os equipamentos, as lojas, as conversas e a criação de personagem usam o mesmo estilo: letras finas, linhas claras e losangos sobre
um escurecido leve.

- **Abertura** (`src/abertura.c`): antes da tela de carregamento aparece a logo da **D20 Games**, com "Apoie o projeto", a chave e o QR Code do Pix embaixo e o
  crédito no canto. Fica uns 6 segundos; X, Bola ou Start passam na frente. A logo é a da D20 Traduções, do autor do jogo, refeita em contornos com o nome novo
  (`assets/logo/d20_games.svg`). `python3 tools/build_abertura.py` desenha a tela inteira em 1280x896 e 256 cores, comprimida em 64 KB; o jogo abre, corta em folhas de
  256x192 e as manda para a vaga das nuvens, que nessa hora está livre, e devolve a memória no fim. O QR Code (`tools/qr_pix.py`) segue o manual do Pix do Banco Central, sem
  valor definido, com cada quadradinho em exatamente 3x3 pixels; o script só grava a tela se conseguir lê-lo de volta dela.
- **Durante o jogo**: a bússola em cima com a missão, os quatro atalhos do direcional com ícone e quantidade, e as barras de vida, vigor e magia. O
  chefe tem a barra grande embaixo da bússola; os outros inimigos mostram uma barrinha só quando travados ou feridos há pouco.
- **Criação de personagem**: seis abas (L1/R1): corpo, rosto, olhos, nariz e boca, cabelo e marcas. Quadrado sorteia a aba, Triângulo volta ao padrão, Select
  troca a roupa (de baixo, de viajante e, na heroína, os dois vestidos), e o rosto vira sozinho nos ajustes que só aparecem de lado. A mesma tela abre em **APARÊNCIA**, na pausa.
- **Letras**: [Jost](https://github.com/indestructible-type/Jost), de Owen Earl (indestructible type), licença SIL Open Font License 1.1
  (`assets/ui/Jost-OFL.txt`). `tools/build_ui.py` desenha três tamanhos num atlas de 4 bits, com o espaço entre pares de letras. Os ícones são os
  modelos do próprio jogo fotografados em 48x48 (`assets/ui/icones/`; os das armas e escudos por `tools/icones_armas.py`). A tela de abertura usa a
  [Cardo](https://fonts.google.com/specimen/Cardo) Bold, de David J. Perry, a mesma letra da logo original, também SIL Open Font License 1.1 (`assets/logo/Cardo-OFL.txt`).
- **No PS2** (`ui_flush` em `src/platform_ps2.c`): tudo é medido em 1280x896 e desenhado no fim do quadro, em quatro grupos (formas, ícones, letras e o que
  vai por cima). Os dois atlas entram na vaga das roupas dos moradores só nessa hora, então não ocupam memória de vídeo a mais. As linhas
  horizontais ficam entre duas linhas da TV, para não tremerem no vídeo entrelaçado.

## Equipamentos

**Bola** (ou EQUIPAMENTOS na pausa) abre a tela. L1/R1 ou o direcional para os lados trocam a aba: **trajes** (com o capuz), **armas** (com os arcos),
**escudos** e **poções**. O direcional para cima e para baixo escolhe, **X** veste, tira ou bebe (e escolhe qual arma usar, entre a espada e o arco equipados),
**Quadrado + uma direção** põe o item naquele atalho do direcional, e o analógico direito gira o personagem. Embaixo da lista aparece o que muda com o item (defesa, dano, velocidade).

- Trajes, capuz e escudos somam **defesa**, que reduz o dano recebido: viajante 12, vestido azul 14, camisa de linho 16, vestido de camponesa 18, camisa de caçador 22, túnica de lã 28, armadura de couro 32, cota de malha 42, armadura de aço 54, capuz de couro +4.
- Cada arma tem **dano** e **velocidade** próprios (o machado e a maça batem mais forte, mas são mais lentos).
- Cada arco tem **dano** e **puxada** (velocidade de puxar a corda); a tela mostra também as flechas.
- Começa com roupas de viajante, espada de ferro, escudo de madeira e arco de caça; a heroína também tem os dois vestidos. Os outros itens vêm das lojas, das recompensas de Bjorn (a armadura de couro com o capuz na primeira missão e a de aço na última, ou ouro se você já tiver comprado), dos baús e do Senhor Draugr.

- **Reflexo no lago:** o céu e as nuvens (que andam com o vento) se refletem na água, mais forte quanto mais de lado se olha (efeito Fresnel) com um leve tremor de ondinhas. A camada é desenhada depois da VU1, testando a profundidade sem gravar.
- **Boca que mexe ao falar:** moradores e o Bjorn têm mandíbula: o lábio de baixo, o queixo e a barba descem de verdade a cada sílaba (abertura variada, pausas entre palavras, movimento suave), mostrando o interior da boca com dentes e língua. A mandíbula reaproveita o osso da ponta do pé esquerdo (`ball_leaf_l`, que nas animações anda colado no `ball_l`); `tools/patch_jaw.py` aplica isso nos `skin_data*.c` já gerados, e `tools/patch_cabelo.py` levanta os cabelos que deixavam a pele aparecer em manchas. O Bjorn também pisca.
