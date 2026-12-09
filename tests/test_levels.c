/* Testes do sistema de fases (progress.c), sem janela. Rodar com: make test
 *
 * Valida TODAS as fases da tabela LEVELS (inclusive as que forem acrescentadas depois) e as
 * transicoes de estado: menu -> jogando -> fase concluida -> proxima -> vitoria -> menu. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)
/* igual ao CHECK, mas diz de qual fase e o erro */
#define CHECK_LEVEL(cond, i) do { if (!(cond)) { printf("FALHOU (linha %d, fase %d): %s\n", __LINE__, (i) + 1, #cond); failures++; } } while (0)

static void kill_all(void)
{
    int i;
    for (i = 0; i < g.enemyCount; i++)
        if (g.enemies[i].alive) entity_kill(&g.enemies[i]);
}

static void new_run(int index)
{
    g.state = STATE_MENU;
    g.levelStartScore = 0;
    progress_key((unsigned char)('1' + index));
}

int main(void)
{
    static Vec2 path[PATH_MAX_LEN];
    int i, k;

    /* ---------- toda fase da tabela e jogavel ---------- */
    CHECK(level_count() >= 3);
    for (i = 0; i <= level_secret(); i++) {         /* inclui a fase secreta (EL INFIERNO) */
        g.levelStartScore = 0;
        game_start_level(i);
        CHECK_LEVEL(g.state == STATE_PLAYING && g.levelIndex == i, i);
        CHECK_LEVEL(level_name(i)[0] != '\0', i);
        CHECK_LEVEL(g.enemyCount > 0, i);          /* sem inimigo a fase nunca terminaria */
        CHECK_LEVEL(!level_is_solid(&g.level, (int)floorf(g.level.playerSpawn.x),
                                              (int)floorf(g.level.playerSpawn.y)), i);
        /* todo inimigo e alcancavel (a BFS trata porta como caminho): senao nao da para zerar a fase */
        for (k = 0; k < g.enemyCount; k++) {
            CHECK_LEVEL(find_path(&g.level, g.level.playerSpawn, g.enemies[k].start, path, PATH_MAX_LEN) > 0, i);
            /* e o destino da rota de patrulha tambem (senao o inimigo ficaria preso ao ir e voltar) */
            CHECK_LEVEL(find_path(&g.level, g.enemies[k].start, g.enemies[k].goal, path, PATH_MAX_LEN) > 0, i);
        }
        /* toda arma no chao e alcancavel */
        for (k = 0; k < g.pickupCount; k++)
            CHECK_LEVEL(find_path(&g.level, g.level.playerSpawn, g.pickups[k].pos, path, PATH_MAX_LEN) > 0, i);
        CHECK_LEVEL(g.pickupCount > 0, i);         /* o jogador comeca desarmado: precisa de arma no mapa */
    }
    CHECK(strlen(level_name(-1)) == 0 && strlen(level_name(level_secret() + 1)) == 0);   /* indice invalido */

    /* ---------- a fase termina quando morre o ultimo inimigo ---------- */
    new_run(0);
    CHECK(g.state == STATE_PLAYING && g.levelIndex == 0);
    CHECK(enemies_alive() == g.enemyCount && g.enemyCount > 0);
    progress_update();
    CHECK(g.state == STATE_PLAYING);                 /* todos vivos: continua */

    for (i = 0; i < g.enemyCount - 1; i++) entity_kill(&g.enemies[i]);
    progress_update();
    CHECK(g.state == STATE_PLAYING && enemies_alive() == 1);    /* falta um */

    entity_stun(&g.enemies[g.enemyCount - 1]);
    progress_update();
    CHECK(g.state == STATE_PLAYING);                 /* derrubado ainda conta: so morre por execucao */

    entity_kill(&g.enemies[g.enemyCount - 1]);
    progress_update();
    CHECK(g.state == STATE_LEVEL_CLEAR);

    /* ---------- fase concluida: Enter vai para a proxima e a pontuacao acumula ---------- */
    CHECK(g.score > 0);
    {
        int scoreBefore = g.score;
        progress_key('x');
        CHECK(g.state == STATE_LEVEL_CLEAR);         /* tecla qualquer nao avanca */
        progress_key(13);
        CHECK(g.state == STATE_PLAYING && g.levelIndex == 1);
        CHECK(g.score == scoreBefore && g.levelStartScore == scoreBefore);

        /* morrer e reiniciar: os pontos ganhos na fase morta nao ficam */
        g.score += 500;
        g.state = STATE_DEAD;
        progress_key('r');
        CHECK(g.state == STATE_PLAYING && g.levelIndex == 1 && g.score == scoreBefore);
        CHECK(g.player.alive && enemies_alive() == g.enemyCount);   /* fase recarregada do zero */
    }

    /* ---------- ultima fase: vitoria, depois menu ---------- */
    new_run(level_count() - 1);
    CHECK(g.state == STATE_PLAYING && g.levelIndex == level_count() - 1);
    kill_all();
    progress_update();
    CHECK(g.state == STATE_WIN);
    progress_key(13);
    CHECK(g.state == STATE_MENU);

    /* ---------- fora do jogo em andamento o progresso nao age ---------- */
    new_run(0);
    kill_all();
    g.state = STATE_DEAD;
    progress_update();
    CHECK(g.state == STATE_DEAD);                    /* morreu junto: nao vira fase concluida */

    /* ---------- menu ---------- */
    g.state = STATE_MENU;
    g.menuSel = 0;
    progress_key('w');
    CHECK(g.menuSel == 0 && g.state == STATE_MENU);             /* nao passa do primeiro */
    progress_key('s');
    CHECK(g.menuSel == 1);
    for (i = 0; i < 10; i++) progress_key('s');
    CHECK(g.menuSel == level_count() - 1);                      /* nem do ultimo */
    progress_key('9');                                          /* fase que nao existe */
    CHECK(g.state == STATE_MENU);
    progress_key('2');                                          /* atalho numerico */
    CHECK(g.state == STATE_PLAYING && g.levelIndex == 1 && g.score == 0);
    g.state = STATE_MENU;
    g.menuSel = 0;
    progress_key(' ');                                          /* espaco confirma a destacada */
    CHECK(g.state == STATE_PLAYING && g.levelIndex == 0);

    /* modo dificil: H liga/desliga; Y so abre a fase secreta com ele ligado */
    g.state = STATE_MENU;
    g.hardMode = 0;
    progress_key('y');
    CHECK(g.state == STATE_MENU);
    progress_key('h');
    CHECK(g.hardMode == 1 && g.state == STATE_MENU);
    progress_key('y');
    CHECK(g.state == STATE_PLAYING && g.levelIndex == level_secret());
    {   /* o atirador fixo existe, nao larga a arma e so morre no corpo a corpo */
        int b = -1;
        for (k = 0; k < g.enemyCount; k++) if (g.enemies[k].boss) b = k;
        CHECK(b >= 0);
        if (b >= 0) {
            Entity *B = &g.enemies[b];
            Bullet *bl = &g.bullets[0];
            memset(bl, 0, sizeof *bl);
            drop_weapon(B);
            CHECK(B->weapon != WEAPON_NONE);
            g.player.pos.x = B->pos.x - 1.0f; g.player.pos.y = B->pos.y;
            g.player.angle = 0;
            g.player.weapon = WEAPON_PISTOL; g.player.ammo = 5; g.player.cooldown = 0;
            weapon_attack(&g.player, B->pos, 1);
            for (k = 0; k < 30; k++) bullets_update(1.0f / 60);
            CHECK(B->alive && B->state != AI_STUNNED);       /* a bala nao o fere */
            g.player.weapon = WEAPON_BAT; g.player.cooldown = 0;
            weapon_attack(&g.player, B->pos, 1);
            for (k = 0; k < 30; k++) bullets_update(1.0f / 60);
            CHECK(!B->alive);                                /* o taco mata */
        }
    }
    g.state = STATE_MENU;
    progress_key('h');
    CHECK(g.hardMode == 0);

    /* M leva ao menu a partir da tela de morte e da de fase concluida */
    g.state = STATE_DEAD;
    progress_key('m');
    CHECK(g.state == STATE_MENU);
    g.state = STATE_LEVEL_CLEAR;
    progress_key('m');
    CHECK(g.state == STATE_MENU);

    /* tecla do menu nao faz nada com o jogo em andamento */
    new_run(0);
    progress_key('r');
    progress_key(13);
    CHECK(g.state == STATE_PLAYING && g.levelIndex == 0);

    if (failures == 0) printf("testes de fases passaram\n");
    return failures != 0;
}
