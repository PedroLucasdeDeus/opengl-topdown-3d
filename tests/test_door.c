/* Testes de door.c com a porta da coluna 7 da fase 1 (porta vertical: atravessa-se em x).
 * Rodar com: make test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

static void run(float seconds)
{
    float t;
    int i;
    for (t = 0; t < seconds; t += 1.0f / 60) {
        doors_update(1.0f / 60);
        player_update(1.0f / 60);
        bullets_update(1.0f / 60);
        for (i = 0; i < g.enemyCount; i++) stun_update(&g.enemies[i], 1.0f / 60);
    }
}

/* Com a IA de verdade (enemy_ai.c): os inimigos andam e empurram portas. */
static void run_ai(float seconds)
{
    float t;
    for (t = 0; t < seconds; t += 1.0f / 60) {
        doors_update(1.0f / 60);
        enemies_update(1.0f / 60);
        bullets_update(1.0f / 60);
    }
}

static Door *reset(void)
{
    int i;
    level_load(&g.level, "tests/fixtures/fase_teste.txt");
    memset(&g.player, 0, sizeof g.player);
    memset(g.bullets, 0, sizeof g.bullets);
    memset(&g.input, 0, sizeof g.input);
    g.player.radius = 0.35f;
    g.player.alive = 1;
    g.state = STATE_PLAYING;
    for (i = 0; i < g.enemyCount; i++) {         /* tira todos do caminho (sala de baixo) */
        g.enemies[i].pos.x = 2.5f + i;
        g.enemies[i].pos.y = 7.5f;
    }
    for (i = 0; i < g.level.doorCount; i++)
        if (g.level.doors[i].tx == 7 && g.level.doors[i].ty == 3) return &g.level.doors[i];
    return NULL;
}

int main(void)
{
    Door *d = reset();
    Entity *e;

    CHECK(d && !d->horizontal && d->open == 0.0f);

    /* jogador anda para a direita contra a porta: ela abre girando para a direita (+x)
     * e o inimigo de pe do outro lado fica atordoado */
    e = &g.enemies[0];
    e->pos.x = 8.5f; e->pos.y = 3.5f;
    g.player.pos.x = 5.5f; g.player.pos.y = 3.5f;
    g.input.keys['d'] = 1;
    run(0.6f);
    CHECK(d->side == 1 && d->open > 0.99f);
    CHECK(e->alive && e->state == AI_STUNNED);

    /* atravessa: com o jogador no vao ela nao fecha */
    run(0.3f);
    g.input.keys['d'] = 0;
    g.player.pos.x = 7.5f;                       /* parado dentro da celula da porta */
    run(DOOR_CLOSE_DELAY + 0.5f);
    CHECK(d->open > 0.99f);

    /* sai do vao: fecha depois de DOOR_CLOSE_DELAY */
    g.player.pos.x = 10.5f;
    run(DOOR_CLOSE_DELAY + 0.3f);
    CHECK(d->open == 0.0f);

    /* empurrar pelo outro lado inverte o giro; inimigo nao atordoa ninguem */
    d = reset();
    g.player.pos.x = 9.5f; g.player.pos.y = 3.5f;
    g.input.keys['a'] = 1;
    run(0.6f);                                   /* ~0.28 s ate encostar + ~0.12 s abrindo */
    g.input.keys['a'] = 0;
    CHECK(d->side == -1 && d->open > 0.99f);

    /* porta empurrada por inimigo abre, mas nao atordoa o jogador do outro lado */
    d = reset();
    e = &g.enemies[0];
    e->pos.x = 6.65f; e->pos.y = 3.5f;           /* encostado pela esquerda */
    g.player.pos.x = 8.5f; g.player.pos.y = 3.5f;
    run(0.3f);
    CHECK(d->open > 0.99f && d->byPlayer == 0);
    CHECK(g.player.state != AI_STUNNED);

    /* inimigo derrubado nao empurra a porta */
    d = reset();
    e = &g.enemies[0];
    e->pos.x = 6.65f; e->pos.y = 3.5f;
    entity_stun(e);
    run(0.3f);
    CHECK(d->open == 0.0f);

    /* porta fechada continua barrando o tiro */
    d = reset();
    {
        Vec2 o = { 6.5f, 3.5f }, dir = { 1, 0 }, h;
        h = raycast_level(&g.level, o, dir, 60);
        CHECK(fabsf(h.x - 7.0f) < 0.01f);
    }

    /* IA: inimigo alertado acha caminho pela porta fechada, empurra e atravessa */
    reset();
    level_load(&g.level, "tests/fixtures/fase_teste.txt");       /* inimigos de volta ao lugar */
    g.player.pos = g.level.playerSpawn;
    e = &g.enemies[0];                                     /* A, sala da direita, (11.5, 2.5) */
    g.enemies[1].alive = g.enemies[2].alive = 0;           /* so A neste teste */
    {
        Vec2 path[PATH_MAX_LEN], target = { 6.5f, 2.5f };
        CHECK(find_path(&g.level, e->pos, target, path, PATH_MAX_LEN) > 0);
        make_noise(target);                                /* barulho do outro lado da porta (7,3) */
        CHECK(e->state == AI_CHASE);
        run_ai(4.0f);
        CHECK(e->pos.x < 7.0f);                            /* atravessou para a sala da esquerda */
    }

    /* porta dupla: duas seguidas formam um par; a segunda e espelhada (abre ao contrario) */
    {
        const char *tmp = "tests/fixtures/_portas.txt";
        FILE *f = fopen(tmp, "w");
        int ok;
        fputs("#########\n"
              "#@..#...#\n"
              "##+++####\n"      /* 3 horizontais: (2,2) normal, (3,2) espelhada, (4,2) normal */
              "#...+...#\n"      /* 2 verticais: (4,3) normal, (4,4) espelhada */
              "#...+..T#\n"
              "#########\n", f);
        fclose(f);
        ok = level_load(&g.level, tmp);
        remove(tmp);
        CHECK(ok);
        CHECK(g.level.doorCount == 5);
        if (g.level.doorCount == 5) {
            Door *dd = g.level.doors;   /* ordem de leitura: (2,2) (3,2) (4,2) (4,3) (4,4) */
            CHECK(dd[0].horizontal && !dd[0].mirror);
            CHECK(dd[1].horizontal &&  dd[1].mirror);
            CHECK(dd[2].horizontal && !dd[2].mirror);
            CHECK(!dd[3].horizontal && !dd[3].mirror);
            CHECK(!dd[4].horizontal &&  dd[4].mirror);
        }
    }

    if (failures == 0) printf("testes de portas passaram\n");
    return failures != 0;
}
