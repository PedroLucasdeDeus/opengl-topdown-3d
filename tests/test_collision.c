/* Testes de collision.c e level.c sobre a fase 1. Rodar com: make test */
#include <math.h>
#include <stdio.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

static int close_to(float a, float b) { return fabsf(a - b) < 0.01f; }

int main(void)
{
    Level *lv = &g.level;
    Vec2 a, b, p;

    if (!level_load(lv, "assets/levels/fase1.txt")) { printf("nao carregou a fase\n"); return 1; }

    /* circulo x circulo */
    a.x = 0; a.y = 0; b.x = 1.0f; b.y = 0;
    CHECK(circle_vs_circle(a, 0.6f, b, 0.6f));
    CHECK(!circle_vs_circle(a, 0.4f, b, 0.4f));

    /* grade */
    CHECK(level_is_solid(lv, 0, 0));
    CHECK(!level_is_solid(lv, 1, 1));
    CHECK(level_is_solid(lv, -1, 3));
    CHECK(level_is_solid(lv, 7, 3));             /* porta fechada */
    lv->doors[0].open = 1.0f;
    CHECK(!level_is_solid(lv, lv->doors[0].tx, lv->doors[0].ty));
    lv->doors[0].open = 0.0f;
    CHECK(g.enemyCount == 3 && g.pickupCount == 2);
    CHECK(close_to(lv->playerSpawn.x, 1.5f) && close_to(lv->playerSpawn.y, 1.5f));

    /* parede da esquerda (coluna 0) empurra para x >= 1 + raio */
    p.x = 0.9f; p.y = 1.5f;
    resolve_circle_level(&p, 0.35f, lv);
    CHECK(close_to(p.x, 1.35f) && close_to(p.y, 1.5f));

    /* espaco livre nao muda */
    p.x = 3.5f; p.y = 2.5f;
    resolve_circle_level(&p, 0.35f, lv);
    CHECK(close_to(p.x, 3.5f) && close_to(p.y, 2.5f));

    /* quina: encostado em duas paredes */
    p.x = 1.1f; p.y = 1.1f;
    resolve_circle_level(&p, 0.35f, lv);
    CHECK(p.x > 1.34f && p.y > 1.34f);

    /* centro dentro da parede: sai para algum lado, fora da celula solida */
    p.x = 7.5f; p.y = 1.5f;
    resolve_circle_level(&p, 0.35f, lv);
    CHECK(!level_is_solid(lv, (int)floorf(p.x), (int)floorf(p.y)));

    /* linha de visada */
    a.x = 1.5f; a.y = 1.5f; b.x = 5.5f; b.y = 1.5f;
    CHECK(line_of_sight(lv, a, b));
    b.x = 9.5f;
    CHECK(!line_of_sight(lv, a, b));                 /* parede na coluna 7 */
    b.x = 5.5f; b.y = 4.5f;
    CHECK(line_of_sight(lv, a, b));                  /* diagonal livre */
    b.x = 1.5f; b.y = 1.5f;
    CHECK(line_of_sight(lv, a, b));                  /* mesmo ponto */
    a.x = 6.5f; a.y = 3.5f; b.x = 8.5f; b.y = 3.5f;
    CHECK(!line_of_sight(lv, a, b));                 /* porta fechada */
    lv->doors[0].open = 1.0f;
    CHECK(line_of_sight(lv, a, b));                  /* porta aberta */
    lv->doors[0].open = 0.0f;
    a.x = 10.5f; a.y = 4.5f; b.x = 10.5f; b.y = 6.5f;
    CHECK(line_of_sight(lv, a, b));                  /* pelo vao do muro */
    a.x = 8.5f; b.x = 8.5f;
    CHECK(!line_of_sight(lv, a, b));                 /* muro fechado */
    a.x = 5.5f; a.y = 4.5f; b.x = 1.5f; b.y = 1.5f;
    CHECK(line_of_sight(lv, a, b));                  /* sentido inverso */

    if (failures == 0) printf("todos os testes passaram\n");
    return failures != 0;
}
