# Trabalho Final de Computação Gráfica: Game 3D em OpenGL

## Resumo do projeto
- Disciplina: Computação Gráfica (UFPI), professor Laurindo de Sousa Britto Neto.
- Tema: jogo top-down em 3D inspirado em Hotline Miami (visão de cima inclinada, jogabilidade em 2D dentro de uma janela GLUT).
- Dupla: Pedro Luz Lima e Pedro Lucas de Deus Oliveira Machado.
- Valor: 10,0 pontos. Nota individual na apresentação.
- Apresentações: 09/12/2026 e 14/12/2026 (faltar em qualquer dia reduz a nota).
- Entrega: até 08/12/2026 às 23h59 no SIGAA, em um .zip com todo o código-fonte, assets e o relatório em PDF. Não precisa enviar o executável. Não há prazo extra.
- Cópia (entre alunos ou da internet) zera a nota de todos os envolvidos. Todo código deve ser escrito pela dupla; assets livres entram com crédito.

## Requisitos do enunciado
- Jogo 3D com jogabilidade 2D, em janela GLUT, com criatividade (mecânicas inexistentes no jogo original).
- Detecção de colisões e algoritmos de Inteligência Artificial.
- Recursos do OpenGL vistos na unidade 3: iluminação, sombreamento (flat e smooth), textura e visibilidade (z-buffer, back-face culling).
- Bibliotecas complementares permitidas e incentivadas (áudio, modelos 3D).
- Relatório técnico em PDF, template de artigos da SBC (Sociedade Brasileira de Computação), de 2 a 6 páginas, com as seções: Título e autores (nomes e matrículas), Resumo, Introdução, Materiais, Métodos, Resultados e Discussão (capturas de tela), Conclusão, Referências.

## Decisões técnicas
- Pipeline fixo do OpenGL (glBegin/glEnd, glLightfv, glMaterialfv), como nas aulas. Sem shaders (GLSL).
- Base: freeglut + GLU.
- Extras: `stb_image.h` (carregar PNG/JPG) e `miniaudio.h` (áudio). Ambos são arquivos únicos, sem instalação.
- Texturas procedurais (tabuleiro, ruído) são alternativa caso falte tempo.
- Modelos: primitivas (glutSolidCube, glutSolidSphere) ou parser próprio de .OBJ.
- Personagens (decisão do Pedro A, 04/12): cada personagem usa 2 modelos .OBJ, um para o corpo e um para as pernas. O corpo gira com `Entity.angle` (mira) e as pernas com `Entity.legsAngle` (movimento), animadas por `Entity.walkPhase`. Modelagem e animação ficam para depois; até lá, primitivas.
- Colisões: círculos e AABB (caixa envolvente alinhada aos eixos); colisão com paredes pela grade da fase.
- Armas (`src/weapon.c`, 05/12): todo ataque parte de uma reta da entidade na direção do alvo, cortada na primeira parede (`raycast_level`). Arma de fogo: cada bala corre a sua reta até a parede, a 26 células/s. Tabela de armas no começo do `weapon.c` (tempo entre tiros, balas por tiro, padrão e espalhamento); munição cheia em `game.h`: pistola 12 (0,25 s, 1 bala), escopeta 8 (0,80 s, 7 balas no padrão `SHOTGUN_PATTERN` = −9° a 9° de 3 em 3, mais ±2° aleatório em cada; 4 delas saem 0,03 a 0,09 s depois do clique (`SHOTGUN_DELAY`), da posição atual do atirador, e não saem se ele cair; cada tiro gasta 1), rifle automático 30 (0,09 s, 1 bala com ±3° aleatório por um gerador próprio, repetível nos testes). Corpo a corpo (taco ou punho): retângulo de 0,6 de largura colado na frente por 0,15 s (`rect_vs_circle`), acompanhando quem golpeia (com o ângulo do momento do golpe); comprimento 0,7 para o jogador (alcance 1,4 centro a centro) e 0,36 para os inimigos (alcance ~1,06). Taco e bala matam; punho atordoa.
- Desenho dos tiros: a bala é uma caixa alongada (0,30 × 0,08) na direção do voo, sem iluminação; só o desenho, a colisão segue o círculo `BULLET_RADIUS`. A reta de cada tiro aparece se `g.showShotLines` estiver ligado: tecla T alterna, começa ligada, sem dica no HUD.
- Botão direito: arremessa a arma atual pela mesma reta, até um pouco antes da parede (o mouse só dá a direção); ela atordoa quem acertar e vira arma no chão onde cair. Em cima de uma arma no chão, pega ela.
- Inimigo derrubado ou morto larga a arma no chão com a munição que sobrou (`drop_weapon`). Inimigo derrubado (atordoado, `STUN_TIME` = 2,5 s, o mesmo das portas) não é alvo de nada: só morre por execução (espaço em cima dele), que trava o jogador por `EXECUTE_TIME` = 1 s. Ações que travam ficam em `Entity.action`; o render anima pelo progresso `1 - actionTimer / actionDuration`.
- Portas vaivém (`src/door.c`, 05/12): entidade de pé encostando na porta fechada a empurra; ela gira até 90° para o lado oposto (`Door.side`) em ~0,12 s e vira passagem a partir de `open` = 0,5. Empurrada pelo jogador, atordoa o inimigo de pé na célula do outro lado; empurrada por inimigo, não atordoa o jogador. Fecha sozinha 1,5 s depois que a passagem fica livre (nunca com alguém no vão).
- IA: máquina de estados finitos (patrulha, perseguição, ataque, atordoado, morto). Cada inimigo tem três círculos: corpo (colisão), visão 360° (~6 células, exige linha de visada sem parede) e audição (~10 células, atravessa paredes, reage a tiros).
- Patrulha: ida e volta entre ponto de partida e destino. Alertado, persegue pela BFS (busca em largura) na grade até a última posição vista; sem ver o jogador por ~3 s, volta a patrulhar (a mesma BFS leva de volta à rota). Arma de fogo: para e atira; corpo a corpo: corre e golpeia assim que alcança.
- IA implementada em `src/enemy_ai.c` (05/12): BFS de 4 direções (`find_path`), com atalho quando o corpo passa direto até o ponto seguinte (3 raios: central e dois deslocados de um raio); porta conta como caminho mesmo fechada (o inimigo a empurra ao encostar); a visão e o atalho continuam barrados pela porta fechada. Velocidades: patrulha 2,4, perseguição 3,8 (jogador 4,0). Atirador: para a até 5,5 células, espera 0,35 s de reação e atira. Corpo a corpo: não para; persegue e golpeia no instante em que o golpe acertaria (`melee_would_hit`, mesma hitbox do `weapon_attack`), sem tempo de reação. Inimigo nunca usa punho: sem arma (levantou do atordoamento, ou largou a arma de fogo vazia) entra em `AI_UNARMED`, vai até a arma no chão de menor caminho pela BFS (não a mais perto em linha reta; ignora arma de fogo vazia), pega e volta a perseguir; sem nenhuma alcançável, fica parado. Testes em `tests/test_ai.c`.
- Fase carregada de arquivo texto em `assets/levels/` (como a matriz do Pac-Man da aula; formato completo no cabeçalho do `level.c`): `#` parede, `+` porta, `@` jogador, dígitos `1`/`2`/`3`/`4` armas no chão (taco/pistola/escopeta/rifle), **`T` `P` `S` `R` = inimigo armado com taco/pistola/escopeta/rifle** (a arma aparece no próprio mapa e não há mais o limite de 26 inimigos das letras A-Z; só `MAX_ENEMIES`). Abaixo de `---`, uma linha por inimigo que patrulha: `rota X Y -> X2 Y2` (célula do inimigo e do destino, contadas de 0; sem rota, fica de guarda). Erro no arquivo (caractere desconhecido, rota sem inimigo, fase sem jogador) faz `level_load` devolver 0 e dizer a linha. As fases dos testes não são as do jogo: ficam em `tests/fixtures/` (`fase_teste.txt` e `cenario.txt`), para poder mudar as fases do jogo sem quebrar os testes.
- Cenário (`src/scenery.c`, 05/12; sugestão do Pedro A: salas menos retangulares, mais espaço vazio, mais inimigos, ambientes como cozinha, sala de estar, banheiro, restaurante, casa): cada célula tem um **piso** (`.` liso, `:` madeira, `,` azulejo, `~` carpete, `;` xadrez, `=` pista; `@`, porta, arma, inimigo e móvel herdam o piso da vizinha) e pode ter um **móvel** (letras minúsculas: `m` mesa, `b` balcão, `s` sofá, `l` cama, `v` vaso, `p` pia, `f` fogão, `u` banheira, `x` caixas, `g` geladeira, `e` estante, `a` armário, `d` caixa de som). Móvel **baixo** (mesa, balcão, sofá, cama, vaso, pia, fogão, banheira, caixas) bloqueia o movimento mas tiro e visão passam por cima (`level_blocks_sight`, `line_of_sight`, `raycast_shot`); móvel **alto** (geladeira, estante, armário, caixa de som) bloqueia tudo como parede. O movimento e a BFS dos inimigos tratam todo móvel como obstáculo (`line_clear`, `raycast_level`, que também limita o arremesso, para a arma pegável não cair dentro de um móvel). **Para pôr textura ou modelo OBJ (Pedro A):** as tabelas `FLOORS` e `PROPS` do `scenery.c` já têm os campos `texture` (piso) e `model` (móvel), hoje `NULL`; o desenho de hoje é só cor e caixa (`draw_floor` e `draw_props` no `render.c`). Para um piso ou móvel novo: uma linha na tabela (o caractere não pode repetir outro). A bala é desenhada a 1,0 de altura (`SHOT_HEIGHT` no `render.c`), acima do móvel baixo mais alto (balcão, 0,9), para ver que ela passa por cima. Como mesa, balcão e caixas deixam o tiro passar, os salões ficam abertos para tiro e visão; os obstáculos que realmente protegem são parede, pilar `#` e os móveis altos (`g`, `e`, `a`, `d`). Se quiser que um móvel baixo proteja, mude `tall` para 1 na linha dele no `scenery.c`.
- Sistema de fases (`src/progress.c`, 05/12; ideia do Pedro A: "um sistema tipo 3 fases e seleção, com um jeito fácil de criar fases pelo código"): o jogo abre no menu (W/S ou 1-9 escolhem, Enter começa, Esc sai; Esc em jogo volta ao menu). A fase termina quando morre o último inimigo (derrubado ainda conta como vivo: precisa ser executado) e vira `STATE_LEVEL_CLEAR` (Enter vai para a próxima, M para o menu) ou `STATE_WIN` na última. A pontuação acumula entre as fases (`levelStartScore`); morrer e apertar R volta aos pontos do início da fase. **Para criar uma fase nova:** escrever `assets/levels/faseN.txt` (com pelo menos um inimigo) e acrescentar uma linha na tabela `LEVELS` do `progress.c`; `tests/test_levels.c` valida toda fase da tabela (carrega, tem inimigos e armas, e inimigos, rotas e armas são alcançáveis pela BFS). O `game_start_level` saiu do `main.c` para o `progress.c`, para poder ser testado sem janela. Fases (05/12): 1 "Casa" (quarto, banheiro, cozinha, sala de estar, garagem; 9 inimigos), 2 "Restaurante" (estoque, banheiros, salão com mesas, bar, cozinha industrial, sala VIP; 12), 3 "Boate" (camarotes, pista de dança, bar, depósitos, banheiros; 17, com rifle).
- Áudio (`src/audio.c`, 07/12): miniaudio 0.11.22 em `third_party/miniaudio/` (`miniaudio.h` baixado do repositório oficial; `miniaudio.c` só gera a implementação, compilado sem `-Wall`). Arquivos de som em `audio/`. Sons globais (mesmo volume em qualquer lugar do mapa), tocados por qualquer entidade com `audio_play(SND_...)`. **Para adicionar um som:** um nome no `enum SoundId` do `game.h` (antes de `SND_COUNT`) e uma linha na tabela `SOUNDS` do `audio.c`. **Volume:** `MASTER_VOLUME`, `MUSIC_VOLUME` e `SFX_VOLUME` no topo do `audio.c`, mais o volume de cada linha da tabela. Cada efeito é decodificado na abertura e tem 8 cópias que tocam ao mesmo tempo (o rifle atira mais rápido do que o som acaba). Onde toca: disparo de cada arma de fogo (1 por tiro, campo `sound` da tabela de armas), golpe de taco (`tacoswing`), taco ou soco acertando (`taco`, `punch`, no `try_hit`), começo da execução (`execute`). Música `access.mp3` em repetição, lida do disco aos poucos (stream), só em `STATE_PLAYING`; nas outras telas pausa e depois continua de onde parou. Sem dispositivo de som ou arquivo, o jogo segue mudo. Os testes usam `tests/audio_stub.c` (funções vazias). Pendente: fonte e crédito dos sons e da música para o relatório.
- Modelos .obj (07-08/12; estilo **low poly**, combinado com o Pedro Luz): os móveis e as armas são desenhados com modelos de `assets/models/` (tabela `PROPS` do `scenery.c`, campos `model` e `span`; `WEAPON_MODEL` no `render.c`). **Regra do Pedro Lucas: manter os objetos dos pacotes o mais fiéis possível, mudando só cor e escala; usar peças próprias só onde nenhum pacote tem algo parecido** (balcão, geladeira, fogão, pia, vaso sanitário, banheira, caixa de som). Pipeline: os pacotes originais (CC0, `.glb`/`.obj`) ficam em `modelos/originais/` (fora do Git); `modelos/converter.py` (rodar com o Blender 5.3 em linha de comando, comando no cabeçalho) troca a textura por cor chapada em cada face (lê a cor no centro da face, na paleta do pacote), escala para caber na caixa `alvo` (em células) e escreve o `.obj` + `.mtl`; `modelos/moveis.py` gera as peças próprias com `modelos/lib.py`; `modelos/previa.py` e `analisar.py` renderizam/medem. No jogo, `src/model.c` é o leitor de OBJ próprio (sem OpenGL, testado em `tests/test_models.c`); o `render.c` guarda cada modelo em uma display list. **Modelo de 2 células** (`span` = 2: mesa, sofá, cama): duas células vizinhas iguais na mesma linha formam uma peça inteira; a que sobra recebe o modelo espremido a meia largura. Para trocar a cor de uma peça: campo `trocar` da entrada em `converter.py`. Para um móvel novo: um `.obj` em `assets/models/` e a linha na tabela. Armas: taco, pistola, escopeta, rifle e **faca (baioneta do Quaternius, pronta em `faca.obj`; falta o Pedro Luz criar a arma e pôr uma linha em `WEAPON_MODEL`)**. Créditos e licenças em `assets/models/CREDITOS.txt` (pendente: autor do taco). Personagens: ainda caixas (sem modelo). **Texturas e iluminação (08/12, Pedro Lucas):** pisos, paredes e porta são texturizados com arquivos `.tga` de `assets/textures/` (TGA sem compressão, 24/32 bits: o leitor `src/texture.c` cabe em 40 linhas e dispensa baixar a `stb_image.h`). `modelos/texturas.py` (rodar no Blender, que traz o numpy) gera as texturas procedurais (liso, azulejo, carpete, xadrez, pista, parede), a madeira (do `wood5.png` do pacote de móveis) e o atlas da porta (DoorsAsset, CC0). Texturas de piso e parede são claras e acinzentadas de propósito: o `render.c` as multiplica pela cor da tabela `FLOORS` do `scenery.c` (campo `texture`), e a parede ganha a cor do piso vizinho (`wall_tint`). `get_texture` (render.c) guarda cada arquivo uma vez, com mipmaps (`gluBuild2DMipmaps`) e ampliação sem suavizar (`GL_NEAREST`, visual de pixel) nos pisos; cada célula do piso gira a textura por um sorteio fixo para a repetição não aparecer. A porta é o modelo `porta.obj` (com `vt` e `map_Kd`, dobradiça em x = 0), desenhada em `draw_doors` sem back-face culling. O `model.c` lê `vt`/`map_Kd` e o `get_model` põe a textura dentro da display list. Luz: LIGHT0 branca quente sobre o jogador, LIGHT1 magenta fraca só de realce neon; ambiente mais claro que antes. Testes das texturas e da porta em `tests/test_models.c`. Para um piso novo: textura em `texturas.py` + uma linha em `FLOORS`.
- Contratos compartilhados em `src/game.h`: plano do chão com `Vec2.x` = X e `Vec2.y` = Z do OpenGL; estado global único `Game g`; vetores de tamanho fixo, sem malloc.
- Sombras simples: projeção por matriz ou stencil buffer.

## Divisão do trabalho
- **Pedro A (Mundo e Visual):** `main.c`, `level.c`, `render.c`. Janela GLUT, loop de jogo, câmera, estados (menu, jogando, game over), carregar/desenhar fase, iluminação neon, sombreamento, texturas, visibilidade, HUD, áudio. No relatório: Materiais e parte visual dos Métodos.
- **Pedro B (Gameplay e IA):** `player.c`, `enemy_ai.c`, `collision.c`. Movimento WASD + mira com mouse, armas e projéteis, corpo a corpo, colisões, IA dos inimigos, pontuação com combo, morte em um golpe, portas que atordoam, progressão de fases. No relatório: colisão e IA nos Métodos.
- Compartilhado: `game.h` com os contratos (structs `Level`, `Entity`, `Vec2`; funções `update(dt)` e `render()`). Resumo, Introdução, Resultados, Conclusão e Referências divididos ao meio.
- Cada um precisa dominar o projeto inteiro (a apresentação é individual).

## Cronograma
- 01 a 02/12: repositório, `game.h`, esqueleto rodando.
- 03 a 05/12: cada um implementa seu bloco.
- 06/12: integração e revisão cruzada.
- 07/12: polimento, capturas de tela, relatório.
- 08/12: gerar o .zip e enviar no SIGAA bem antes das 23h59.

## Decisões fechadas (04/12)
- Linguagem: C.
- Ambiente: os dois em Windows com MinGW (um Makefile só, freeglut pré-compilado para MinGW dentro do repositório).
- Pedro Lucas de Deus = Pedro B (Gameplay e IA). Pedro Luz Lima = Pedro A (Mundo e Visual).

## Cronograma ajustado (atraso de ~2 dias)
- 04/12: `game.h` + esqueleto rodando (janela, fase da matriz em cubos, câmera inclinada, jogador com WASD).
- 05/12: blocos individuais.
- 06/12: IA, mecânica criativa, integração contínua.
- 07/12: polimento, capturas, relatório.
- 08/12: revisão, .zip e envio pela manhã.

## Como compilar (Windows)
- Compilador: w64devkit (gcc + make portátil, https://github.com/skeeto/w64devkit), fora do repositório. Os dois Pedros usam ele. Pastas em uso: `C:\Users\Pedro\tools\w64devkit` e `C:\Users\super\tools\w64devkit` (versão 2.12.0).
- freeglut 3.8.0 compilado como biblioteca estática e versionado em `third_party/freeglut/` (sem DLL).
- No PowerShell, na raiz do projeto (troque a pasta pela da sua máquina): `$env:Path = "C:\Users\Pedro\tools\w64devkit\bin;$env:Path"; make run`
- Não usar o gcc do MSYS2 (`C:\msys64\ucrt64`): o link falha. A `libfreeglut_static.a` foi compilada contra a biblioteca C antiga do Windows (msvcrt) e o MSYS2 UCRT (Universal C Runtime) não tem o símbolo `_snprintf` que ela usa; o linker dele também não resolve as funções `weak` do `stubs.c`. Usar sempre o w64devkit.
- `make test` compila e roda os testes sem janela: `tests/test_collision.c` (colisões e leitura da fase de teste), `test_weapon.c` (armas), `test_ai.c` (IA) e `test_door.c` (portas, inclusive inimigo atravessando) `test_levels.c` (fases e transições de estado) e `test_scenery.c` (pisos, móveis e erros de formato). Não usar o nome `near` em código C: é macro do Windows.
- `stubs.c` foi removido: todas as funções dos contratos já têm implementação real.
- Em `game.h`, não usar o nome `MAX_PATH` (conflita com o Windows); o do caminho da BFS é `PATH_MAX_LEN`.

## Pendências
- Mecânica criativa: deixada para o fim, mas com prazo-limite em 06/12 (é requisito do enunciado). Manter o código preparado para um "modificador" ligável (ex.: campo no estado do jogador/jogo).

## Preferências de comunicação
- Responder em português.
- Ao usar uma sigla nova, escrever o significado por extenso.
- Explicar as decisões de código: cada Pedro precisa conseguir defender tudo na apresentação individual.
- Sempre que o usuário der uma instrução nova de como trabalhar, registrar aqui no CLAUDE.md.

## Modelos (Claude Code)
- Planejar com o Opus; implementar com o Sonnet.
- Quando o planejamento de uma etapa terminar, avisar explicitamente "troque para o Sonnet" antes de escrever código. O usuário troca no seletor de modelo.

## Versionamento
- Commits e PRs **sem** linha de coautoria do Claude ("Co-Authored-By") e sem "Generated with Claude Code".
- O Claude pode fazer commit, push e abrir PR, avisando o usuário em cada momento. O merge fica com a dupla.
- Nunca trabalhar direto na `main`: uma branch por tarefa (`feat/...`, `fix/...`, `docs/...`), commits pequenos com mensagem em português, PR para a `main`.
- O `game.h` (contratos compartilhados) entra na `main` antes dos blocos individuais.
