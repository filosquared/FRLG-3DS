<p align="center"><img src="3ds_port/assets/artwork/frlg/readme_logos.png" alt="FireRed 3DS e LeafGreen 3DS" width="720"></p>

<h1 align="center">FRLG 3DS</h1>

<p align="center">
  <strong>Pokémon FireRed e LeafGreen como homebrew nativo do Nintendo 3DS.</strong><br>
  O jogo na tela de cima, um painel de toque na de baixo.
</p>

<p align="center"><a href="README.md">Read in English</a></p>

---

O FRLG 3DS executa a decompilação
[pret/pokefirered](https://github.com/pret/pokefirered) diretamente no ARM11
do 3DS, sem emulador. É um fork do
[Emerald 3DS](https://github.com/ZallaxDev/pokeemerald-3Ds-dualscreen), de
Zallax e seus colaboradores, cujo backend de 3DS (gráficos, áudio, saves,
controles) ele reutiliza para Kanto.

> **Esta é uma versão inicial.** No emulador [Azahar](https://azahar-emu.org/)
> o jogo vai da tela de título até o laboratório do Prof. Oak e a primeira
> batalha contra o rival. O resto ainda não foi testado, nem em um console de
> verdade. Espere bugs e faça backup dos seus saves.

## O que já funciona

- O jogo: introdução, tela de título, novo jogo, o mapa, batalhas, o menu
  START e suas telas, salvar e CONTINUE. FireRed e LeafGreen, em inglês.
- **Mapa em tela larga**: o mapa ocupa a tela de cima inteira no tamanho
  real, com 25×15 quadrados em vez de 15×10; as outras telas são a imagem do
  GBA ampliada.
- **Painel de toque** no lugar do menu START: nome do lugar, tempo de jogo,
  dinheiro, sua equipe e botões para POKéDEX, MAP, BAG, cartão de
  treinador, SAVE e OPTION. Toque na equipe para abri-la.
- **Teclado na tela de toque**: sempre que o jogo pede um nome, a tela de
  baixo mostra um teclado com letras, maiúsculas/minúsculas, números e
  símbolos, ESPAÇO, apagar e OK.
- **Diálogos na tela de toque**: quando alguém fala, o texto aparece na
  tela de baixo em vez da de cima. Toque nele, ou aperte A ou B, para mostrar
  a página inteira de uma vez; toque numa página pronta para continuar. SKIP
  passa a conversa inteira, parando em qualquer pergunta.
- **Equipe de toque**: toque num Pokémon para escolhê-lo: a tela de cima o
  mostra grande, com tipos, HP, atributos, natureza, habilidade, item e
  golpes. Arraste um cartão sobre outro para trocá-los de lugar, ou use
  SWITCH; SUMMARY e PARTY abrem as telas do próprio jogo nele. O menu de
  equipe do próprio jogo (usar um item, trocar na batalha, um tutor de
  golpes) mostra os mesmos cartões: toque duas vezes num deles para
  escolhê-lo, e o menu dele (SHIFT/SUMMARY/ITEM) vira botões grandes.
  A tela de resumo ganha abas INFO/SKILLS/MOVES, a equipe em cartões para
  pular entre eles e os golpes em linhas para ver detalhes ou reordenar.
- **Mochila de toque**: BAG mostra os bolsos na tela de toque, com ícones e
  quantidades numa lista que você arrasta, e o item grande na tela de cima
  com o que ele faz. USE, GIVE e TOSS vão direto à ação do jogo para aquele
  item; SELECT registra um item-chave. A mochila do próprio jogo (BAG do
  START, batalhas, dar itens, vender em lojas, o PC de itens) fica igual:
  toque num item para escolhê-lo, o menu dele vira botões, e +1/-1/+10/OK/
  BACK para quantidades e perguntas. A lista de compras das lojas, o TM
  Case e o Berry Pouch ficam iguais, com preços, os TMs como seus golpes nas
  cores dos tipos e o item grande na tela de cima.
- **Aprender golpes**: quando um Pokémon com quatro golpes aprenderia
  outro, a tela de toque mostra o golpe novo e os quatro que ele sabe; a
  de cima compara o novo com o escolhido. Toque duas vezes, ou FORGET,
  para esquecer, ou DON'T LEARN. RELEARN também tem lista de toque: os
  golpes para relembrar nas cores dos tipos, o escolhido em destaque na
  tela de cima ao lado dos quatro que ele sabe, e as perguntas com YES e
  NO.
- **Movimento suave**: as telas de toque deslizam e aparecem suavemente, os
  botões afundam ao toque, os cartões da equipe seguem o dedo e deslizam
  até o lugar, e HP e dinheiro contam até o novo valor.
- **Opções de toque**: OPTION mostra as opções do jogo em linhas que você
  toca, e as do port: EXP SHARE (quem lutou ganha toda a EXP, o resto da
  equipe metade), AUTO-RUN, FAST BATTLES e um botão para o campo largo.
- **Captura e nomes**: a bola deixa um rastro brilhante, pisca a cada
  balançada e solta estrelas; depois "Gotcha!" e o Pokémon tomam a tela de
  cima. Ao digitar um nome, a tela de cima mostra quem você está nomeando,
  com o nome em letras grandes.
- **Pokédex de toque**: POKéDEX mostra os Pokémon já vistos numa lista que
  você arrasta ou lança com o dedo, com uma Poké Ball nos capturados, e uma
  página para cada um com categoria, tipos, altura, peso, descrição e grito.
  A tela de cima vira a própria Pokédex, com o Pokémon na janela.
- **Mapa da região interativo** (MAP, ou toque no nome do lugar): Kanto ou
  as ilhas Sevii, com a sua posição e as cidades já visitadas. Toque ou
  arraste para ver o nome de qualquer cidade, rota ou caverna; HERE volta
  para você, e o botão da região troca entre os mapas que você tem.
- **Botões de batalha**: FIGHT, BAG, POKéMON e RUN, dispostos como em Black 2 e White 2, e depois os golpes, com
  cores por tipo e PP. O texto da batalha também fica ali: a tela de cima mostra só a batalha.
- **HMs sem ensinar o golpe**: com o HM na mochila e a insígnia, Cut,
  Strength, Surf, Rock Smash e Waterfall funcionam no mapa, e Fly e Flash
  aparecem no menu da equipe.

- **Atalhos e ajudas**: o painel do campo tem atalhos para BIKE, ROD,
  FINDER e REPEL. A aba ASSIST das opções traz texto instantâneo, dicas de
  eficácia dos golpes, brilho nos itens escondidos, evoluções por troca no
  Lv. 40, velocidade 1x/2x/3x e SUSPEND (salva, sai e volta direto ao
  jogo). Quando o Repel acaba, o jogo oferece outro, e dá para correr
  dentro de casas. Com um Pokémon escolhido há BOXES (as caixas do PC
  na tela de toque, em qualquer lugar: arraste os Pokémon entre as
  caixas e o time), RELEARN (relembrar golpes) e STATS (IVs e EVs); a mochila tem
  SORT; o mapa mostra os Pokémon selvagens de cada lugar e quais já foram
  capturados.
- **Jukebox**: a aba JUKEBOX das opções lista as músicas do jogo; toque
  numa para tocá-la no lugar da música do mapa. KEEP a mantém de mapa em
  mapa (e da próxima vez); MAP volta para a música do mapa. As músicas de
  Ruby, Sapphire e Emerald (e as duas de Gold e Silver refeitas no
  Emerald) também estão na lista, geradas do pokeemerald fixado.
- **Entradas de batalha**: os treinadores começam a batalha com uma tela VS
  no estilo de Black e White, e os Pokémon lendários com uma silhueta que
  se revela num clarão. VS SCREENS nas opções desliga.
- **Cabo de link pelo Wi-Fi**: troque e batalhe no Cable Club com um amigo
  jogando o jogo original de GBA no VisualBoyAdvance-M, no mesmo Wi-Fi. A
  tela de toque mostra o endereço do 3DS para digitar no VBA-M (Options →
  Link → Start Network Link → Client, com Link → Type → Cable).

Ainda não há: jogo sem fio (Union Room), outros idiomas, as opções,
o mundo voxel, dia/noite e Pokémon seguidores da versão Emerald.

## Sem download: você mesmo compila

Este projeto **não distribui conteúdo do jogo**: nem ROM, nem o jogo
compilado. A compilação inclui os gráficos, músicas e textos da decompilação
no `.3dsx`, então o jogo compilado contém conteúdo da Nintendo e não é
publicado aqui. Você o compila na sua máquina, para uso próprio.

Requisitos: devkitPro com devkitARM, libctru, citro2d, citro3d e 3dstools;
um compilador C nativo e libpng; Python 3.11+ com Pillow; git. Depois:

```sh
python3 tools/bootstrap.py --game firered --make --python python3
```

O resultado é `build/upstream-firered/3ds_port/firered3ds.3dsx` (use
`--game leafgreen` para o LeafGreen). Copie-o para `SD:/3ds/` e abra pelo
Homebrew Launcher; para ter som, o console precisa de `SD:/3ds/dspfirm.cdc`.
No Azahar, basta abrir o `.3dsx`. Os saves ficam em
`SD:/3ds/emerald3ds/firered.sav`.

Mais detalhes no [README em inglês](README.md) e no
[guia do FireRed/LeafGreen](docs/FRLG.md).

## Créditos e licenças

O backend e as ferramentas vêm do **Emerald 3DS**, de Zallax e
colaboradores, sob [CC BY-NC-SA 4.0](LICENSE-PORT.md), assim como as
mudanças deste fork: compartilhe e adapte com crédito, sem fins lucrativos e
sob a mesma licença. As decompilações da pret mantêm seus próprios termos;
veja [NOTICE.md](NOTICE.md).

O FRLG 3DS é um projeto não oficial de fãs, sem vínculo com a Nintendo, Game
Freak, Creatures, The Pokémon Company ou o projeto Emerald 3DS. Pokémon,
Pokémon FireRed e Pokémon LeafGreen são marcas registradas de seus
respectivos donos.
