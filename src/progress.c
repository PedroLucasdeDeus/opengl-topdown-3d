/* progress.c - progressao entre fases (bloco do Pedro B).
 *
 * Fluxo dos estados:
 *   MENU --(escolhe a fase)--> PLAYING --(teletransporte de saida)--> LEVEL_CLEAR --> proxima fase
 *                                  |                                       (ultima fase: WIN --> MENU)
 *                                  +--(morre)--> DEAD --(R)--> PLAYING (mesma fase)
 *
 * Para criar uma fase nova: escreva assets/levels/faseN.txt (formato no level.c, com um '>'
 * de saida) e acrescente UMA linha na tabela LEVELS abaixo. O resto (menu, ordem, vitoria
 * na ultima, testes) acompanha a tabela.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

typedef struct {
    const char *file;    /* caminho do arquivo da fase */
    const char *name;    /* nome mostrado no menu */
} LevelInfo;

static const LevelInfo LEVELS[] = {
    { "assets/levels/fase1.txt", "Primeiro andar" },
    { "assets/levels/fase2.txt", "Corredores" },
    { "assets/levels/fase3.txt", "Ultimo andar" },
};
#define LEVEL_TOTAL ((int)(sizeof LEVELS / sizeof LEVELS[0]))

int level_count(void) { return LEVEL_TOTAL; }

const char *level_name(int index)
{
    return (index >= 0 && index < LEVEL_TOTAL) ? LEVELS[index].name : "";
}

/* Carrega a fase 'index' e poe o jogo em andamento. O jogador comeca desarmado (punho).
 * A pontuacao volta ao valor do inicio da fase: assim reiniciar depois de morrer nao
 * ganha pontos de graca, e passar de fase acumula (ver progress_key). */
void game_start_level(int index)
{
    if (index < 0 || index >= LEVEL_TOTAL || !level_load(&g.level, LEVELS[index].file)) {
        fprintf(stderr, "Nao foi possivel carregar a fase %d\n", index + 1);
        g.state = STATE_MENU;
        return;
    }
    g.levelIndex = index;
    memset(&g.player, 0, sizeof g.player);
    memset(g.bullets, 0, sizeof g.bullets);
    g.player.pos = g.level.playerSpawn;
    g.player.radius = 0.35f;
    g.player.alive = 1;
    g.score = g.levelStartScore;
    g.combo = 0;
    g.state = STATE_PLAYING;
}

int enemies_alive(void)
{
    int i, n = 0;
    for (i = 0; i < g.enemyCount; i++)
        if (g.enemies[i].alive) n++;
    return n;
}

/* Jogador em cima da saida: fase concluida (ou vitoria, se for a ultima). Com
 * EXIT_REQUIRES_CLEAR, a saida so funciona depois de matar todos os inimigos
 * (derrubado ainda conta como vivo: tem que ser executado). */
void progress_update(void)
{
    float dx, dy;

    if (g.state != STATE_PLAYING || !g.level.hasExit) return;
    if (EXIT_REQUIRES_CLEAR && enemies_alive() > 0) return;

    dx = g.player.pos.x - g.level.exitPos.x;
    dy = g.player.pos.y - g.level.exitPos.y;
    if (dx * dx + dy * dy <= EXIT_RADIUS * EXIT_RADIUS)
        g.state = (g.levelIndex + 1 < LEVEL_TOTAL) ? STATE_LEVEL_CLEAR : STATE_WIN;
}

static void start_run(int index)
{
    g.levelStartScore = 0;      /* partida nova: zera os pontos */
    game_start_level(index);
}

/* Teclas que so valem fora do jogo em andamento. W/S ou 1-9 escolhem a fase no menu;
 * Enter ou espaco confirmam. */
void progress_key(unsigned char key)
{
    int confirm = (key == 13 || key == ' ');

    switch (g.state) {
    case STATE_MENU:
        if (key == 'w' && g.menuSel > 0) g.menuSel--;
        if (key == 's' && g.menuSel < LEVEL_TOTAL - 1) g.menuSel++;
        if (key >= '1' && key <= '9' && key - '1' < LEVEL_TOTAL) start_run(key - '1');
        else if (confirm) start_run(g.menuSel);
        break;

    case STATE_LEVEL_CLEAR:
        if (confirm) {
            g.levelStartScore = g.score;        /* a pontuacao acumula entre as fases */
            game_start_level(g.levelIndex + 1);
        }
        if (key == 'm') g.state = STATE_MENU;
        break;

    case STATE_WIN:
        if (confirm || key == 'm') g.state = STATE_MENU;
        break;

    case STATE_DEAD:
        if (key == 'r') game_start_level(g.levelIndex);
        if (key == 'm') g.state = STATE_MENU;
        break;

    default:
        break;
    }
}
