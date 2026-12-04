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
- Colisões: círculos e AABB (caixa envolvente alinhada aos eixos); colisão com paredes pela grade da fase.
- IA: máquina de estados finitos (patrulha, suspeita, perseguição, ataque), cone de visão com linha de visada contra paredes, reação a barulho de tiro.
- Fase carregada de uma matriz (ex.: 0 vazio, 1 parede, 2 porta, letras para inimigos/itens), como o cenário do Pac-Man da aula.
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

## Pendências
- Definir linguagem (C ou C++) e sistema operacional de cada integrante.
- Definir qual bloco cada Pedro assume.
- Escolher a mecânica criativa de cada um (ex.: máscaras que mudam paleta/iluminação e máscaras que dão habilidades).

## Preferências de comunicação
- Responder em português.
- Ao usar uma sigla nova, escrever o significado por extenso.
