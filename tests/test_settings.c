/* Testes das opcoes (settings.c) e da pausa (progress.c), sem janela. Rodar com: make test
 *
 * Teclas reconfiguraveis (troca, reservadas, captura no menu), modos de cor, arquivo config e o
 * fluxo de estados: jogando <-> pausa <-> opcoes. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

enum { ROW_DODGE = 4, ROW_COLOR = 6, ROW_RING = 7, ROW_FLASH = 8, ROW_SIZE = 9, ROW_LINES = 10, ROW_RESET = 11, ROW_BACK = 12 };

static void test_bindings(void)
{
    settings_defaults();
    memset(g.input.keys, 0, sizeof g.input.keys);
    CHECK(cfg.keys[ACT_UP] == 'w' && cfg.keys[ACT_DODGE] == 'e' && cfg.keys[ACT_EXECUTE] == ' ');
    g.input.keys['e'] = 1;
    CHECK(action_down(ACT_DODGE) && !action_down(ACT_UP));

    CHECK(bind_key(ACT_DODGE, 'x') == 1 && cfg.keys[ACT_DODGE] == 'x');
    CHECK(!action_down(ACT_DODGE));                       /* 'e' ja nao e a esquiva */
    CHECK(!bind_key(ACT_DODGE, 'r') && cfg.keys[ACT_DODGE] == 'x');   /* reservada: nada muda */
    CHECK(!bind_key(ACT_DODGE, 27) && !bind_key(ACT_DODGE, 13) && !bind_key(ACT_DODGE, 'p'));
    CHECK(key_is_reserved('m') && key_is_reserved('t') && key_is_reserved('q') && !key_is_reserved('x'));

    /* tecla ja usada por outra acao: as duas trocam, nenhuma fica sem tecla nem repetida */
    CHECK(bind_key(ACT_UP, 'd') == 1);
    CHECK(cfg.keys[ACT_UP] == 'd' && cfg.keys[ACT_RIGHT] == 'w');

    CHECK(bind_key(ACT_LEFT, KEY_LEFT) == 1 && cfg.keys[ACT_LEFT] == KEY_LEFT);   /* seta serve */
    {
        char name[32];
        key_name(KEY_LEFT, name, sizeof name); CHECK(strcmp(name, "SETA ESQUERDA") == 0);
        key_name(' ', name, sizeof name);      CHECK(strcmp(name, "ESPACO") == 0);
        key_name('x', name, sizeof name);      CHECK(strcmp(name, "X") == 0);
    }
    settings_defaults();
}

/* O jogador responde as teclas novas e ignora as antigas. */
static void test_movement(void)
{
    Vec2 start;
    int i;
    settings_defaults();
    memset(g.input.keys, 0, sizeof g.input.keys);
    g.levelStartScore = 0;
    game_start_level(0);
    CHECK(g.state == STATE_PLAYING);
    start = g.player.pos;

    bind_key(ACT_UP, 'i'); bind_key(ACT_DOWN, 'k'); bind_key(ACT_LEFT, 'j'); bind_key(ACT_RIGHT, 'l');
    g.input.keys['w'] = g.input.keys['s'] = g.input.keys['a'] = g.input.keys['d'] = 1;   /* teclas antigas */
    for (i = 0; i < 10; i++) player_update(0.02f);
    CHECK(g.player.pos.x == start.x && g.player.pos.y == start.y);                        /* nao andou */

    g.input.keys['w'] = g.input.keys['s'] = g.input.keys['a'] = g.input.keys['d'] = 0;
    g.input.keys['i'] = g.input.keys['j'] = 1;
    for (i = 0; i < 10; i++) player_update(0.02f);
    CHECK(g.player.pos.x != start.x || g.player.pos.y != start.y);                        /* andou com as novas */
    memset(g.input.keys, 0, sizeof g.input.keys);
    settings_defaults();
}

/* Menu de opcoes: captura de tecla, valores, restaurar, voltar. */
static void test_options_menu(void)
{
    int i;
    settings_defaults();
    g.state = STATE_MENU;
    progress_key('o');
    CHECK(g.state == STATE_OPTIONS && g.optionsReturn == STATE_MENU && g.optSel == 0 && !g.optCapture);

    for (i = 0; i < ROW_DODGE; i++) options_key('s');                 /* desce ate a esquiva */
    CHECK(g.optSel == ROW_DODGE);
    options_key('w'); options_key('s');
    CHECK(g.optSel == ROW_DODGE);

    options_key(13);                                                  /* Enter: espera a tecla */
    CHECK(g.optCapture);
    options_key('r');                                                 /* reservada: continua esperando */
    CHECK(g.optCapture && cfg.keys[ACT_DODGE] == 'e');
    CHECK(options_message() != NULL);
    options_key(27);                                                  /* Esc cancela a captura, nao fecha */
    CHECK(!g.optCapture && g.state == STATE_OPTIONS);
    options_key(13);
    options_key('x');
    CHECK(!g.optCapture && cfg.keys[ACT_DODGE] == 'x');
    options_key(13);
    options_key(' ');                                                 /* espaco tambem pode ser tecla */
    CHECK(cfg.keys[ACT_DODGE] == ' ' && cfg.keys[ACT_EXECUTE] == 'x');   /* trocou com quem tinha o espaco */

    while (g.optSel < ROW_COLOR) options_key('s');                    /* modo de cor: A/D rodam */
    options_key('d'); CHECK(cfg.colorMode == 1);
    options_key(KEY_RIGHT); CHECK(cfg.colorMode == 2);
    options_key('a'); options_key('a'); CHECK(cfg.colorMode == 0);
    options_key('a'); CHECK(cfg.colorMode == COLOR_MODES - 1);        /* dá a volta */
    CHECK(palette() == palette() && palette()->player[0] >= 0.0f);
    options_key(13); CHECK(cfg.colorMode == 0);                       /* Enter avanca e dá a volta */

    options_key('s'); options_key(13); CHECK(cfg.enemyRing == 1);     /* anel */
    options_key('s'); options_key(13); CHECK(cfg.reduceFlash == 1);   /* piscar */
    options_key('s'); options_key('d'); CHECK(cfg.uiSize == 2);       /* tamanho */
    options_key('d'); CHECK(cfg.uiSize == 0);
    options_key('s'); options_key(13); CHECK(g.showShotLines == 0);   /* linhas dos tiros */

    options_key('s'); CHECK(g.optSel == ROW_RESET);
    options_key(13);                                                  /* restaurar padrao */
    CHECK(cfg.keys[ACT_DODGE] == 'e' && cfg.keys[ACT_EXECUTE] == ' ' && cfg.enemyRing == 0 &&
          cfg.reduceFlash == 0 && cfg.uiSize == 1 && g.showShotLines == 1 && cfg.colorMode == 0);

    options_key('s'); CHECK(g.optSel == ROW_BACK);
    options_key('s'); CHECK(g.optSel == ROW_BACK);                    /* nao passa da ultima */
    options_key(13);
    CHECK(g.state == STATE_MENU);                                     /* volta para onde abriu */
    CHECK(options_rows() == ROW_BACK + 1);
}

static void test_file(void)
{
    const char *path = "tests/_config_teste.tmp";
    FILE *f;
    settings_defaults();
    bind_key(ACT_DODGE, 'x');
    bind_key(ACT_UP, KEY_UP);
    cfg.colorMode = 3; cfg.enemyRing = 1; cfg.reduceFlash = 1; cfg.uiSize = 2; g.showShotLines = 0;
    CHECK(settings_save(path) == 1);

    settings_defaults();
    CHECK(cfg.keys[ACT_DODGE] == 'e');
    CHECK(settings_load(path) == 1);
    CHECK(cfg.keys[ACT_DODGE] == 'x' && cfg.keys[ACT_UP] == KEY_UP && cfg.colorMode == 3 &&
          cfg.enemyRing == 1 && cfg.reduceFlash == 1 && cfg.uiSize == 2 && g.showShotLines == 0);

    /* arquivo com tecla repetida, reservada ou valor fora da faixa: nao quebra as teclas */
    f = fopen(path, "w");
    fprintf(f, "cima=119\nbaixo=119\ncor=99\ntamanho=7\nesquiva=114\n");
    fclose(f);
    settings_defaults();
    CHECK(settings_load(path) == 1);
    CHECK(cfg.keys[ACT_UP] == 'w' && cfg.keys[ACT_DOWN] == 's' && cfg.keys[ACT_DODGE] == 'e');
    CHECK(cfg.colorMode == 0 && cfg.uiSize == 1);

    remove(path);
    CHECK(settings_load(path) == 0);                                  /* sem arquivo: segue o padrao */
    settings_defaults();
}

/* Pausa: Esc e P alternam; a pausa leva as opcoes, reinicia a fase ou volta ao menu. */
static void test_pause(void)
{
    settings_defaults();
    g.levelStartScore = 0;
    game_start_level(1);
    CHECK(g.state == STATE_PLAYING && g.levelIndex == 1);

    CHECK(progress_escape() == 0 && g.state == STATE_PAUSED && g.pauseSel == 0);
    CHECK(progress_escape() == 0 && g.state == STATE_PLAYING);
    progress_key('p'); CHECK(g.state == STATE_PAUSED);
    progress_key('p'); CHECK(g.state == STATE_PLAYING);

    progress_key('p');
    progress_key('w'); CHECK(g.pauseSel == 0);                        /* nao sobe do primeiro */
    progress_key('s'); progress_key(KEY_DOWN); CHECK(g.pauseSel == 2);
    progress_key('s'); progress_key('s'); CHECK(g.pauseSel == 3);     /* nem desce do ultimo */
    progress_key(KEY_UP); progress_key(KEY_UP); progress_key(KEY_UP); CHECK(g.pauseSel == 0);

    progress_key(13);                                                 /* Continuar */
    CHECK(g.state == STATE_PLAYING);

    progress_escape();
    progress_key('s'); progress_key(13);                              /* Opcoes */
    CHECK(g.state == STATE_OPTIONS && g.optionsReturn == STATE_PAUSED);
    CHECK(progress_escape() == 0 && g.state == STATE_PAUSED);         /* Esc nas opcoes volta a pausa */

    g.score = 500;
    progress_key('s'); progress_key(13);                              /* Reiniciar fase */
    CHECK(g.state == STATE_PLAYING && g.levelIndex == 1 && g.score == 0);

    progress_escape();
    progress_key('s'); progress_key('s'); progress_key('s'); progress_key(13);   /* Menu principal */
    CHECK(g.state == STATE_MENU);
    CHECK(progress_escape() == 1);                                    /* Esc no menu inicial: sair */

    g.state = STATE_DEAD;  CHECK(progress_escape() == 0 && g.state == STATE_MENU);
    g.state = STATE_WIN;   CHECK(progress_escape() == 0 && g.state == STATE_MENU);
}

int main(void)
{
    test_bindings();
    test_movement();
    test_options_menu();
    test_file();
    test_pause();
    if (failures == 0) printf("testes de opcoes e pausa passaram\n");
    return failures != 0;
}
