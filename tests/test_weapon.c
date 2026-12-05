/* Testes de weapon.c e player.c na fase 1, sem janela. Rodar com: make test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;
void make_noise(Vec2 pos) { (void)pos; }

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

static int close_to(float a, float b, float tol) { return fabsf(a - b) < tol; }

/* Roda a simulacao por 'seconds' em passos de ~60 quadros por segundo. */
static void run(float seconds)
{
    float t;
    for (t = 0; t < seconds; t += 1.0f / 60) {
        player_update(1.0f / 60);
        bullets_update(1.0f / 60);
        {
            int i;
            for (i = 0; i < g.enemyCount; i++) stun_update(&g.enemies[i], 1.0f / 60);
        }
        if (g.player.cooldown > 0) g.player.cooldown = 0;   /* nao esperar o cooldown nos testes */
    }
}

static void reset(void)
{
    int i;
    level_load(&g.level, "assets/levels/fase1.txt");
    memset(&g.player, 0, sizeof g.player);
    memset(g.bullets, 0, sizeof g.bullets);
    memset(&g.input, 0, sizeof g.input);
    g.player.pos = g.level.playerSpawn;          /* (1.5, 1.5) */
    g.player.radius = 0.35f;
    g.player.alive = 1;
    g.score = 0;
    g.state = STATE_PLAYING;
    for (i = 0; i < g.enemyCount; i++) {         /* tira todos do caminho (sala de baixo) */
        g.enemies[i].pos.x = 2.5f + i;
        g.enemies[i].pos.y = 7.5f;
    }
    g.input.mouseWorld.x = 10.0f;                /* mira para a direita */
    g.input.mouseWorld.y = 1.5f;
}

int main(void)
{
    Entity *e;
    int i, found;

    /* alcance do jogador: o soco acerta a 1.35 (antes, com a hitbox de 0.5, erraria) */
    reset();
    e = &g.enemies[1];
    e->pos.x = 1.5f + 1.35f; e->pos.y = 1.5f;
    weapon_attack(&g.player, e->pos, 1);
    run(0.05f);
    CHECK(e->alive && e->state == AI_STUNNED);

    /* a hitbox acompanha o jogador enquanto existe (nao fica para tras ao andar) */
    reset();
    weapon_attack(&g.player, g.input.mouseWorld, 1);   /* soco para a direita */
    g.input.keys['d'] = 1;
    run(0.1f);
    g.input.keys['d'] = 0;
    found = 0;
    for (i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &g.bullets[i];
        if (b->alive && b->kind == SHOT_MELEE) {
            found = 1;
            CHECK(close_to(b->pos.x, g.player.pos.x + g.player.radius + PLAYER_MELEE_HALF_LEN, 0.01f));
            CHECK(g.player.pos.x > 1.8f);                   /* o jogador andou de fato */
        }
    }
    CHECK(found);

    /* punho atordoa, nao mata */
    reset();
    e = &g.enemies[0];
    e->pos.x = 2.4f; e->pos.y = 1.5f;
    weapon_attack(&g.player, e->pos, 1);
    run(0.05f);
    CHECK(e->alive && e->state == AI_STUNNED);

    /* taco num derrubado nao mata */
    g.player.weapon = WEAPON_BAT;
    weapon_attack(&g.player, e->pos, 1);
    run(0.3f);
    CHECK(e->alive && e->state == AI_STUNNED);

    /* execucao: espaco em cima do derrubado trava o jogador e mata no fim */
    g.player.pos = e->pos;
    g.input.keys[' '] = 1;
    run(0.05f);
    g.input.keys[' '] = 0;
    CHECK(g.player.action == ACTION_EXECUTE);
    g.input.keys['s'] = 1;                       /* tenta andar durante a execucao */
    {
        Vec2 before = g.player.pos;
        run(0.5f);
        CHECK(close_to(g.player.pos.y, before.y, 1e-4f));   /* travado */
        CHECK(e->alive);                                   /* ainda nao acabou */
    }
    run(0.6f);
    g.input.keys['s'] = 0;
    CHECK(!e->alive && g.player.action == ACTION_NONE && g.score == 100);

    /* pistola: bala corre a reta e mata quem esta de pe; gasta municao */
    reset();
    e = &g.enemies[1];
    e->pos.x = 5.5f; e->pos.y = 1.5f;
    g.player.weapon = WEAPON_PISTOL; g.player.ammo = 12;
    weapon_attack(&g.player, g.input.mouseWorld, 1);
    run(0.5f);
    CHECK(!e->alive && g.player.ammo == 11);

    /* bala passa por cima de um derrubado e para na parede */
    reset();
    e = &g.enemies[1];
    e->pos.x = 4.5f; e->pos.y = 1.5f;
    entity_stun(e);
    g.player.weapon = WEAPON_PISTOL; g.player.ammo = 12;
    weapon_attack(&g.player, g.input.mouseWorld, 1);
    run(0.1f);
    CHECK(e->alive && e->state == AI_STUNNED);

    /* arremesso sem alvo: cai um pouco antes da parede (coluna 7) e vira arma no chao */
    reset();
    g.player.weapon = WEAPON_PISTOL; g.player.ammo = 5;
    g.input.mouseRight = 1;
    run(1.0f);
    g.input.mouseRight = 0;
    run(0.02f);                              /* solta o botao (um quadro) */
    CHECK(g.player.weapon == WEAPON_NONE);
    found = 0;
    for (i = 0; i < g.pickupCount; i++) {
        Pickup *p = &g.pickups[i];
        if (p->alive && p->weapon == WEAPON_PISTOL && p->ammo == 5) {
            found = 1;
            CHECK(close_to(p->pos.x, 7.0f - (THROW_RADIUS + 0.1f), 0.01f) && close_to(p->pos.y, 1.5f, 0.01f));
        }
    }
    CHECK(found);

    /* arremesso num inimigo de pe: atordoa (nao mata) */
    reset();
    e = &g.enemies[2];
    e->pos.x = 4.5f; e->pos.y = 1.5f;
    g.player.weapon = WEAPON_BAT;
    g.input.mouseRight = 1;
    run(0.5f);
    g.input.mouseRight = 0;
    run(0.02f);                              /* solta o botao (um quadro) */
    CHECK(e->alive && e->state == AI_STUNNED);

    /* botao direito em cima de uma arma: arremessa a atual e pega a do chao */
    reset();
    g.player.weapon = WEAPON_BAT;
    g.pickups[0].pos = g.player.pos;             /* um item da fase embaixo do jogador */
    {
        WeaponType w = g.pickups[0].weapon;
        g.input.mouseRight = 1;
        run(0.05f);
        g.input.mouseRight = 0;
        run(0.02f);                              /* solta o botao (um quadro) */
        CHECK(g.player.weapon == w && !g.pickups[0].alive);
    }

    /* atordoamento acaba sozinho depois de STUN_TIME */
    reset();
    e = &g.enemies[0];
    entity_stun(e);
    run(STUN_TIME + 0.1f);
    CHECK(e->state == AI_PATROL);

    if (failures == 0) printf("testes de armas passaram\n");
    return failures != 0;
}
