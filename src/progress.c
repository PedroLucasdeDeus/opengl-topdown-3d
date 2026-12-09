/* progress.c - progressao entre fases (bloco do Pedro B).
 *
 * Fluxo dos estados:
 *   MENU --(escolhe a fase)--> PLAYING --(mata todos os inimigos)--> LEVEL_CLEAR --> proxima fase
 *                                  |                                     (ultima fase: WIN --> MENU)
 *                                  +--(morre)--> DEAD --(R)--> PLAYING (mesma fase)
 *                                  +--(Esc ou P)--> PAUSED --> PLAYING / OPTIONS / reiniciar / MENU
 * O menu de opcoes (STATE_OPTIONS, settings.c) abre do menu inicial (tecla O) ou da pausa.
 *
 * Para criar uma fase nova: escreva assets/levels/faseN.txt (formato no level.c, com pelo
 * menos um inimigo) e acrescente UMA linha na tabela LEVELS abaixo. O resto (menu, ordem,
 * vitoria na ultima, testes) acompanha a tabela.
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
    { "assets/levels/fase1.txt", "Casa" },
    { "assets/levels/fase2.txt", "Restaurante" },
    { "assets/levels/fase3.txt", "Boate" },
    /* a ultima linha e a fase secreta: fica fora do menu e abre com Y no modo dificil */
    { "assets/levels/EL_INFIERNO.txt", "EL INFIERNO" },
};
#define LEVEL_ALL    ((int)(sizeof LEVELS / sizeof LEVELS[0]))
#define LEVEL_TOTAL  (LEVEL_ALL - 1)     /* fases do menu */
#define SECRET_LEVEL (LEVEL_ALL - 1)

int level_count(void)  { return LEVEL_TOTAL; }
int level_secret(void) { return SECRET_LEVEL; }

const char *level_name(int index)
{
    return (index >= 0 && index < LEVEL_ALL) ? LEVELS[index].name : "";
}

/* Carrega a fase 'index' e poe o jogo em andamento. O jogador comeca desarmado (punho).
 * A pontuacao volta ao valor do inicio da fase: assim reiniciar depois de morrer nao
 * ganha pontos de graca, e passar de fase acumula (ver progress_key). */
void game_start_level(int index)
{
    if (index < 0 || index >= LEVEL_ALL || !level_load(&g.level, LEVELS[index].file)) {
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

/* A fase termina quando o ultimo inimigo morre (como no Hotline Miami: limpar o andar).
 * Derrubado ainda conta como vivo: tem que ser executado. Na ultima fase vira vitoria.
 * Fase sem nenhum inimigo nunca termina sozinha (evita concluir no primeiro quadro). */
void progress_update(void)
{
    if (g.state != STATE_PLAYING || g.enemyCount == 0) return;
    if (enemies_alive() > 0) return;
    g.state = (g.levelIndex + 1 < LEVEL_TOTAL) ? STATE_LEVEL_CLEAR : STATE_WIN;
}

static void start_run(int index)
{
    g.levelStartScore = 0;      /* partida nova: zera os pontos */
    game_start_level(index);
}

/* Itens do menu de pausa, na ordem em que aparecem (o ui.c desenha na mesma ordem). */
enum { PAUSE_RESUME, PAUSE_OPTIONS, PAUSE_RESTART, PAUSE_MENU, PAUSE_COUNT };

/* Esc: no menu inicial sai do jogo (devolve 1); em jogo pausa, na pausa continua, nas opcoes
 * volta (ou cancela a captura de tecla); nas telas de fim volta ao menu. */
int progress_escape(void)
{
    switch (g.state) {
    case STATE_MENU:    return 1;
    case STATE_PLAYING: g.state = STATE_PAUSED; g.pauseSel = 0; break;
    case STATE_PAUSED:  g.state = STATE_PLAYING; break;
    case STATE_OPTIONS: options_key(27); break;
    default:            g.state = STATE_MENU; break;
    }
    return 0;
}

/* Teclas que so valem fora do jogo em andamento. W/S (ou setas) e 1-9 escolhem a fase no menu;
 * Enter ou espaco confirmam; O abre as opcoes. P pausa e despausa. */
void progress_key(unsigned char key)
{
    int confirm = (key == 13 || key == ' ');
    int up = (key == 'w' || key == KEY_UP), down = (key == 's' || key == KEY_DOWN);

    switch (g.state) {
    case STATE_PLAYING:
        if (key == 'p') { g.state = STATE_PAUSED; g.pauseSel = 0; }
        break;

    case STATE_PAUSED:
        if (key == 'p') { g.state = STATE_PLAYING; break; }
        if (up && g.pauseSel > 0) g.pauseSel--;
        if (down && g.pauseSel < PAUSE_COUNT - 1) g.pauseSel++;
        if (!confirm) break;
        if (g.pauseSel == PAUSE_RESUME)       g.state = STATE_PLAYING;
        else if (g.pauseSel == PAUSE_OPTIONS) options_open(STATE_PAUSED);
        else if (g.pauseSel == PAUSE_RESTART) game_start_level(g.levelIndex);
        else                                  g.state = STATE_MENU;
        break;

    case STATE_MENU:
        if (key == 'o') { options_open(STATE_MENU); break; }
        if (up && g.menuSel > 0) g.menuSel--;
        if (down && g.menuSel < LEVEL_TOTAL - 1) g.menuSel++;
        if (key >= '1' && key <= '9' && key - '1' < LEVEL_TOTAL) start_run(key - '1');
        else if (confirm) start_run(g.menuSel);
        if (key == 'h') g.hardMode = !g.hardMode;              /* modo dificil (o menu nao muda) */
        if (key == 'y' && g.hardMode) start_run(SECRET_LEVEL); /* fase secreta, so no dificil */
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
