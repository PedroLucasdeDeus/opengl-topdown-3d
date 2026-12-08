/* Testes de enemy_ai.c na fase 1, sem janela. Rodar com: make test
 *
 * Inimigos da fase 1 (ordem do arquivo): 0 = A (pistola, patrulha 11.5 -> 17.5 em y 2.5),
 * 1 = B (taco, patrulha 3.5 -> 7.5 em y 7.5), 2 = C (escopeta, patrulha 14.5 -> 18.5).
 * Jogador nasce em (1.5, 1.5), na sala do canto, separada das outras por parede e portas. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

static int close_to(float a, float b, float tol) { return fabsf(a - b) < tol; }

static void run(float seconds)
{
    float t;
    for (t = 0; t < seconds; t += 1.0f / 30) {
        enemies_update(1.0f / 30);
        bullets_update(1.0f / 30);
    }
}

static void reset(void)
{
    level_load(&g.level, "tests/fixtures/fase_teste.txt");
    memset(&g.player, 0, sizeof g.player);
    memset(g.bullets, 0, sizeof g.bullets);
    g.player.pos = g.level.playerSpawn;
    g.player.radius = 0.35f;
    g.player.alive = 1;
    g.state = STATE_PLAYING;
}

static Vec2 pt(float x, float y) { Vec2 p; p.x = x; p.y = y; return p; }

int main(void)
{
    Vec2 path[PATH_MAX_LEN];
    Entity *A;
    int n, i, ok;

    /* ---------- BFS ---------- */
    reset();
    n = find_path(&g.level, pt(1.5f, 1.5f), pt(5.5f, 4.5f), path, PATH_MAX_LEN);
    CHECK(n == 7);                                   /* 4 em x + 3 em y */
    CHECK(close_to(path[n - 1].x, 5.5f, 0.001f) && close_to(path[n - 1].y, 4.5f, 0.001f));
    ok = 1;
    for (i = 0; i < n; i++)
        if (g.level.tiles[(int)floorf(path[i].y)][(int)floorf(path[i].x)] == TILE_WALL) ok = 0;
    CHECK(ok);                                       /* o caminho nunca passa por parede */

    CHECK(find_path(&g.level, pt(1.5f, 1.5f), pt(1.5f, 1.5f), path, PATH_MAX_LEN) == 1);     /* mesma celula */
    CHECK(find_path(&g.level, pt(1.5f, 1.5f), pt(0.5f, 0.5f), path, PATH_MAX_LEN) == 0);     /* destino em parede */
    /* porta conta como caminho, mesmo fechada: o inimigo a empurra ao encostar (door.c) */
    n = find_path(&g.level, pt(1.5f, 1.5f), pt(9.5f, 1.5f), path, PATH_MAX_LEN);
    CHECK(n > 0 && close_to(path[n - 1].x, 9.5f, 0.001f));
    ok = 0;
    for (i = 0; i < n; i++)
        if ((int)floorf(path[i].x) == 7 && (int)floorf(path[i].y) == 3) ok = 1;
    CHECK(ok);                                       /* passa pela porta (7,3) */
    CHECK(find_path(&g.level, pt(1.5f, 1.5f), pt(9.5f, 1.5f), path, 5) == 0);                /* nao cabe em maxLen */

    /* ---------- visao ---------- */
    reset();
    A = &g.enemies[0];
    CHECK(!can_see(A, pt(1.5f, 1.5f)));              /* longe demais */
    CHECK(can_see(A, pt(9.5f, 2.5f)));               /* perto e sem parede */
    CHECK(!can_see(A, pt(6.5f, 2.5f)));              /* perto, mas atras do muro */

    /* ---------- audicao ---------- */
    reset();
    make_noise(pt(6.5f, 2.5f));                      /* sala do lado, atras do muro */
    CHECK(g.enemies[0].state == AI_CHASE);           /* A esta a 5 de distancia: ouve atraves da parede */
    CHECK(close_to(g.enemies[0].lastSeen.x, 6.5f, 0.001f));
    reset();
    /* barulho logo alem do raio de audicao de A (le o raio do inimigo: vale para qualquer
     * balanceamento); B fica bem dentro do raio dele */
    A = &g.enemies[0];
    {
        Vec2 noise = pt(A->pos.x - (A->hearingRadius + 0.05f), A->pos.y);
        float dbx = noise.x - g.enemies[1].pos.x, dby = noise.y - g.enemies[1].pos.y;
        CHECK(sqrtf(dbx * dbx + dby * dby) < g.enemies[1].hearingRadius);
        make_noise(noise);
    }
    CHECK(g.enemies[0].state == AI_PATROL);
    CHECK(g.enemies[1].state == AI_CHASE);

    /* ---------- patrulha: ida e volta ---------- */
    reset();
    A = &g.enemies[0];
    run(2.8f);                                       /* 6 unidades a 2.4/s: chegou em ~2.5 s e ja voltou o alvo */
    CHECK(A->state == AI_PATROL && A->goingToGoal == 0);
    CHECK(A->pos.x > 15.0f);
    run(3.0f);
    CHECK(A->goingToGoal == 1);                      /* voltou ao inicio e inverteu de novo */
    ok = 1;
    for (i = 0; i < g.enemyCount; i++)
        if (level_is_solid(&g.level, (int)floorf(g.enemies[i].pos.x), (int)floorf(g.enemies[i].pos.y))) ok = 0;
    CHECK(ok);                                       /* nenhum inimigo entrou em parede */

    /* ---------- ve o jogador: persegue, reage e atira (arma de fogo) ---------- */
    reset();
    A = &g.enemies[0];
    g.player.pos = pt(9.5f, 2.5f);
    run(1.0f / 30 * 3);
    CHECK(A->state == AI_ATTACK);
    CHECK(g.player.alive);                           /* ainda no tempo de reacao */
    run(1.0f);
    CHECK(!g.player.alive);                          /* tiro acertou */
    CHECK(A->ammo < 12);

    /* ---------- corpo a corpo: bate quando encosta ---------- */
    reset();
    g.player.pos = pt(5.5f, 7.5f);                   /* mesma sala, 2 de distancia */
    run(1.5f);
    CHECK(!g.player.alive);

    /* ---------- corpo a corpo golpeia no instante em que acertaria, sem tempo de reacao ---------- */
    reset();
    g.player.pos = pt(4.5f, 7.5f);                   /* B (taco) em (3.5, 7.5): 1.0 de distancia */
    run(1.0f / 30 * 2);                              /* dois quadros: bem menos que os 0.35 s de reacao */
    CHECK(!g.player.alive);

    /* ---------- melee_would_hit: mesma hitbox do golpe ---------- */
    reset();
    {
        Entity who, victim;
        memset(&who, 0, sizeof who);
        memset(&victim, 0, sizeof victim);
        who.pos = pt(3.5f, 1.5f);    who.radius = 0.35f;    who.alive = 1;
        victim.radius = 0.35f;       victim.alive = 1;
        victim.pos = pt(4.5f, 1.5f);
        CHECK(melee_would_hit(&who, victim.pos, &victim));     /* alcance de inimigo ~1.06 */
        victim.pos = pt(4.65f, 1.5f);
        CHECK(!melee_would_hit(&who, victim.pos, &victim));    /* longe demais */
        victim.pos = pt(4.5f, 1.5f);
        entity_stun(&victim);
        CHECK(!melee_would_hit(&who, victim.pos, &victim));    /* derrubado nao e alvo */
    }

    /* ---------- perde o jogador: persegue por ~3 s e volta a patrulhar ---------- */
    reset();
    A = &g.enemies[0];
    make_noise(pt(6.5f, 2.5f));                      /* alerta A; sem door.c neste teste, a porta (7,3)
                                                        nao abre e A fica parado nela */
    run(1.0f);
    CHECK(A->state == AI_CHASE);
    run(2.5f);
    CHECK(A->state == AI_PATROL);

    /* ---------- derrubado: levanta e ja sabe onde voce esta ---------- */
    reset();
    A = &g.enemies[0];
    entity_stun(A);
    run(STUN_TIME - 0.3f);
    CHECK(A->state == AI_STUNNED);
    run(0.6f);
    CHECK(A->state == AI_CHASE);

    /* ---------- morto nao age ---------- */
    reset();
    A = &g.enemies[0];
    entity_kill(A);
    {
        Vec2 before = A->pos;
        run(2.0f);
        CHECK(close_to(A->pos.x, before.x, 0.0001f) && A->state == AI_DEAD);
    }

    /* ---------- desarmado: levanta e busca a arma de caminho mais curto ---------- */
    reset();
    A = &g.enemies[0];                               /* A em (11.5, 2.5) */
    g.enemies[1].alive = g.enemies[2].alive = 0;     /* so A (sem largar armas) */
    entity_stun(A);                                  /* a pistola cai no chao */
    CHECK(A->weapon == WEAPON_NONE);
    for (i = 0; i < g.pickupCount; i++) g.pickups[i].alive = 0;
    g.pickupCount = 2;
    /* P0: perto em linha reta (~4.1), mas atras da parede: caminho de ~9 celulas.
     * P1: mais longe em linha reta (6), mas na mesma sala: caminho de 6 celulas. */
    g.pickups[0].pos = pt(12.5f, 6.5f); g.pickups[0].weapon = WEAPON_SHOTGUN; g.pickups[0].ammo = 8;  g.pickups[0].alive = 1;
    g.pickups[1].pos = pt(17.5f, 2.5f); g.pickups[1].weapon = WEAPON_RIFLE;   g.pickups[1].ammo = 30; g.pickups[1].alive = 1;
    run(STUN_TIME + 0.1f);
    CHECK(A->state == AI_UNARMED);
    run(2.5f);                                       /* 6 celulas a 3.8/s */
    CHECK(A->weapon == WEAPON_RIFLE && A->ammo == 30 && !g.pickups[1].alive);
    CHECK(A->state != AI_UNARMED);                   /* armado: voltou a perseguir */

    /* ---------- desarmado sem arma alcancavel: fica parado ---------- */
    reset();
    A = &g.enemies[0];
    g.enemies[1].alive = g.enemies[2].alive = 0;
    entity_stun(A);
    for (i = 0; i < g.pickupCount; i++) g.pickups[i].alive = 0;
    run(STUN_TIME + 0.1f);
    {
        Vec2 before = A->pos;
        run(2.0f);
        CHECK(A->state == AI_UNARMED && A->weapon == WEAPON_NONE);
        CHECK(close_to(A->pos.x, before.x, 1e-4f) && close_to(A->pos.y, before.y, 1e-4f));
    }

    /* ---------- sem municao: larga a arma vazia e nao a pega de volta ---------- */
    reset();
    A = &g.enemies[0];
    g.enemies[1].alive = g.enemies[2].alive = 0;
    for (i = 0; i < g.pickupCount; i++) g.pickups[i].alive = 0;
    A->ammo = 0;
    run(1.0f / 30);
    CHECK(A->weapon == WEAPON_NONE && A->state == AI_UNARMED);
    ok = 0;
    for (i = 0; i < g.pickupCount; i++)
        if (g.pickups[i].alive && g.pickups[i].weapon == WEAPON_PISTOL && g.pickups[i].ammo == 0) ok = 1;
    CHECK(ok);                                       /* pistola vazia no chao */
    run(1.5f);
    CHECK(A->weapon == WEAPON_NONE && A->state == AI_UNARMED);

    /* ---------- desarmado nunca usa punho: nao ataca o jogador ao lado ---------- */
    reset();
    A = &g.enemies[0];
    g.enemies[1].alive = g.enemies[2].alive = 0;
    for (i = 0; i < g.pickupCount; i++) g.pickups[i].alive = 0;
    entity_stun(A);
    for (i = 0; i < g.pickupCount; i++) g.pickups[i].alive = 0;   /* a pistola que caiu tambem */
    run(STUN_TIME + 0.1f);
    g.player.pos = pt(A->pos.x + 0.8f, A->pos.y);
    run(1.5f);
    CHECK(g.player.alive && g.player.state != AI_STUNNED);
    {
        int shots = 0;
        for (i = 0; i < MAX_BULLETS; i++) if (g.bullets[i].alive) shots++;
        CHECK(shots == 0);
    }

    if (failures == 0) printf("testes de IA passaram\n");
    return failures != 0;
}
