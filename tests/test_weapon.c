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

/* Aperta e solta a tecla de esquiva (E): a acao so comeca no quadro em que a tecla desce. */
static void press_dodge(void)
{
    g.input.keys['e'] = 1;
    run(1.0f / 60);
    g.input.keys['e'] = 0;
    run(1.0f / 60);
}

static void reset(void)
{
    int i;
    level_load(&g.level, "tests/fixtures/fase_teste.txt");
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

    /* ---------- tipos de arma ---------- */
    {
        float cdPistol, cdShotgun, cdRifle;
        int n, okAngles, spread;
        const float pattern[7] = { -9, -6, -3, 0, 3, 6, 9 };

        /* escopeta: um tiro, 7 balas perto dos angulos do padrao (+-2 graus aleatorios),
         * gasta 1 de municao; algumas saem depois do clique (SHOTGUN_DELAY, ate ~0.3 s) */
        reset();
        g.player.weapon = WEAPON_SHOTGUN; g.player.ammo = SHOTGUN_AMMO;
        g.player.angle = 0;
        weapon_attack(&g.player, g.input.mouseWorld, 1);         /* mira em +x (angulo 0) */
        cdShotgun = g.player.cooldown;
        CHECK(g.player.ammo == SHOTGUN_AMMO - 1);
        n = 0; okAngles = 1;
        {
            int waiting = 0;
            for (i = 0; i < MAX_BULLETS; i++) {
                Bullet *b = &g.bullets[i];
                if (!b->alive || b->kind != SHOT_BULLET) continue;
                if (fabsf(b->angle * 57.29578f - pattern[n < 7 ? n : 6]) > 2.0f + 1e-3f) okAngles = 0;
                if (b->delay > 0) waiting++;
                n++;
            }
            CHECK(n == 7 && okAngles);
            CHECK(waiting >= 1 && waiting < 7);                  /* parte sai no clique, parte depois */
        }

        /* bala atrasada sai de onde o jogador esta agora, nao de onde clicou */
        {
            Vec2 click = g.player.pos;
            int released = 1, fromHere = 0;
            g.input.keys['s'] = 1;                               /* anda para baixo enquanto espera */
            run(0.12f);                                          /* maior atraso da escopeta: 0.09 s (SHOTGUN_DELAY) */
            g.input.keys['s'] = 0;
            for (i = 0; i < MAX_BULLETS; i++) {
                Bullet *b = &g.bullets[i];
                if (!b->alive || b->kind != SHOT_BULLET) continue;
                if (b->delay > 0) released = 0;
                if (b->origin.y > click.y + 0.1f) fromHere = 1;
            }
            CHECK(released && fromHere);
        }

        /* pistola: 1 bala, sem espalhamento */
        reset();
        g.player.weapon = WEAPON_PISTOL; g.player.ammo = PISTOL_AMMO;
        weapon_attack(&g.player, g.input.mouseWorld, 1);
        cdPistol = g.player.cooldown;
        n = 0;
        for (i = 0; i < MAX_BULLETS; i++) if (g.bullets[i].alive) n++;
        CHECK(n == 1 && close_to(g.bullets[0].angle, 0.0f, 1e-4f));

        /* rifle: municao cheia (RIFLE_AMMO), bem mais rapido que a pistola, espalhamento pequeno (+-3 graus) */
        reset();
        g.player.weapon = WEAPON_RIFLE; g.player.ammo = RIFLE_AMMO;
        for (i = 0; i < 20; i++) {
            g.player.cooldown = 0;
            weapon_attack(&g.player, g.input.mouseWorld, 1);
        }
        cdRifle = g.player.cooldown;
        CHECK(g.player.ammo == RIFLE_AMMO - 20);
        okAngles = 1; spread = 0;
        for (i = 0; i < MAX_BULLETS; i++) {
            Bullet *b = &g.bullets[i];
            if (!b->alive) continue;
            if (fabsf(b->angle * 57.29578f) > 3.0f + 1e-3f) okAngles = 0;
            if (fabsf(b->angle * 57.29578f) > 0.5f) spread = 1;
        }
        CHECK(okAngles && spread);

        CHECK(cdShotgun > cdPistol && cdPistol > cdRifle * 2);
    }

    /* inimigo derrubado larga a arma com a municao que sobrou e fica desarmado */
    reset();
    e = &g.enemies[0];
    e->pos.x = 3.5f; e->pos.y = 2.5f;
    e->weapon = WEAPON_PISTOL; e->ammo = PISTOL_AMMO;
    weapon_attack(e, g.player.pos, 0); e->cooldown = 0;
    weapon_attack(e, g.player.pos, 0);
    CHECK(e->ammo == PISTOL_AMMO - 2);
    {
        int before = g.pickupCount;
        entity_stun(e);
        CHECK(e->weapon == WEAPON_NONE && e->ammo == 0);
        CHECK(g.pickupCount == before + 1);
        CHECK(g.pickups[before].alive && g.pickups[before].weapon == WEAPON_PISTOL &&
              g.pickups[before].ammo == PISTOL_AMMO - 2);
        CHECK(close_to(g.pickups[before].pos.x, 3.5f, 1e-4f));
    }

    /* inimigo morto tambem larga a arma */
    reset();
    e = &g.enemies[2];                                   /* C, escopeta */
    {
        int before = g.pickupCount;
        entity_kill(e);
        CHECK(g.pickupCount == before + 1 && g.pickups[before].weapon == WEAPON_SHOTGUN &&
              g.pickups[before].ammo == SHOTGUN_AMMO);
    }

    /* fase de teste: as quatro armas estao na primeira sala (x 1..6, y 1..4) */
    reset();
    {
        int has[5] = { 0 };
        for (i = 0; i < g.pickupCount; i++) {
            Pickup *p = &g.pickups[i];
            if (p->pos.x > 1 && p->pos.x < 7 && p->pos.y > 1 && p->pos.y < 5) has[p->weapon] = 1;
        }
        CHECK(has[WEAPON_BAT] && has[WEAPON_PISTOL] && has[WEAPON_SHOTGUN] && has[WEAPON_RIFLE]);
    }

    /* ---------- faca ---------- */
    /* golpe: alcance menor que o do taco, mais rapido, e mata */
    reset();
    e = &g.enemies[1];
    e->pos.x = 1.5f + 1.3f; e->pos.y = 1.5f;           /* o taco alcanca 1.4; a faca, ~1.2 */
    g.player.weapon = WEAPON_KNIFE;
    weapon_attack(&g.player, e->pos, 1);
    {
        float cdKnife = g.player.cooldown;
        run(0.2f);
        CHECK(e->alive && e->state != AI_STUNNED);      /* longe demais para a faca */
        reset();
        e = &g.enemies[1];
        e->pos.x = 1.5f + 1.3f; e->pos.y = 1.5f;
        g.player.weapon = WEAPON_BAT;
        weapon_attack(&g.player, e->pos, 1);
        CHECK(cdKnife < g.player.cooldown);             /* a faca ataca mais rapido que o taco */
        run(0.2f);
        CHECK(!e->alive);                               /* o taco alcanca */
    }
    reset();
    e = &g.enemies[1];
    e->pos.x = 1.5f + 1.1f; e->pos.y = 1.5f;
    g.player.weapon = WEAPON_KNIFE;
    weapon_attack(&g.player, e->pos, 1);
    run(0.2f);
    CHECK(!e->alive);                                   /* de perto, a faca mata */

    /* faca arremessada: mata quem acerta e some (nao vira arma no chao) */
    reset();
    e = &g.enemies[2];
    e->pos.x = 4.5f; e->pos.y = 1.5f;
    g.player.weapon = WEAPON_KNIFE;
    {
        int before = 0;
        for (i = 0; i < g.pickupCount; i++)
            if (g.pickups[i].alive && g.pickups[i].weapon == WEAPON_KNIFE) before++;
        g.input.mouseRight = 1;
        run(0.5f);
        g.input.mouseRight = 0;
        run(0.02f);
        CHECK(!e->alive && g.player.weapon == WEAPON_NONE);
        found = 0;                                      /* (o inimigo morto larga a arma dele) */
        for (i = 0; i < g.pickupCount; i++)
            if (g.pickups[i].alive && g.pickups[i].weapon == WEAPON_KNIFE) found++;
        CHECK(found == before);                         /* nenhuma faca no chao */
        for (i = 0; i < MAX_BULLETS; i++) CHECK(!g.bullets[i].alive);
    }

    /* faca arremessada que nao acerta ninguem cai no chao, como as outras armas */
    reset();
    g.player.weapon = WEAPON_KNIFE;
    g.input.mouseRight = 1;
    run(1.0f);
    g.input.mouseRight = 0;
    run(0.02f);
    found = 0;
    for (i = 0; i < g.pickupCount; i++)
        if (g.pickups[i].alive && g.pickups[i].weapon == WEAPON_KNIFE) found = 1;
    CHECK(found);

    /* ---------- execucao: duracao pela arma; arma de fogo cai no chao ---------- */
    {
        const WeaponType ws[4] = { WEAPON_BAT, WEAPON_KNIFE, WEAPON_NONE, WEAPON_PISTOL };
        const float      ts[4] = { 0.7f, 0.5f, EXECUTE_TIME, EXECUTE_TIME };
        int k;
        for (k = 0; k < 4; k++) {
            reset();
            e = &g.enemies[0];
            e->pos = g.player.pos;
            entity_stun(e);
            g.player.weapon = ws[k];
            g.player.ammo = ws[k] == WEAPON_PISTOL ? 7 : 0;
            g.input.keys[' '] = 1;
            run(0.02f);
            g.input.keys[' '] = 0;
            CHECK(g.player.action == ACTION_EXECUTE);
            CHECK(close_to(g.player.actionDuration, ts[k], 1e-4f));
            run(ts[k] - 0.1f);
            CHECK(e->alive);                            /* ainda executando */
            run(0.15f);
            CHECK(!e->alive && g.player.action == ACTION_NONE);
            if (ws[k] == WEAPON_PISTOL) {
                CHECK(g.player.weapon == WEAPON_NONE);  /* largou a pistola... */
                found = 0;
                for (i = 0; i < g.pickupCount; i++) {
                    Pickup *p = &g.pickups[i];
                    if (p->alive && p->weapon == WEAPON_PISTOL && p->ammo == 7 &&
                        close_to(p->pos.x, g.player.pos.x, 1e-3f) && close_to(p->pos.y, g.player.pos.y, 1e-3f))
                        found = 1;
                }
                CHECK(found);                           /* ...no chao, onde o jogador esta, com a municao */
            } else {
                CHECK(g.player.weapon == ws[k]);        /* taco, faca e punho continuam na mao */
            }
        }
    }

    /* esquiva (tecla E): anda DODGE_SPEED * DODGE_TIME, i-frames so no comeco, recarga, parede */
    reset();
    g.input.keys['d'] = 1;
    press_dodge();
    g.input.keys['d'] = 0;
    CHECK(g.player.action == ACTION_DODGE && g.player.dodgeCooldown > 0);
    CHECK(!is_hittable(&g.player));                         /* invulneravel no comeco */
    run(DODGE_IFRAMES + 0.01f);
    CHECK(g.player.action == ACTION_DODGE && is_hittable(&g.player));   /* i-frames acabaram, ainda esquivando */
    run(0.2f);
    CHECK(g.player.action == ACTION_NONE);
    CHECK(close_to(g.player.pos.x, 1.5f + DODGE_SPEED * DODGE_TIME, 0.25f) && close_to(g.player.pos.y, 1.5f, 1e-3f));
    press_dodge();                                          /* ainda em recarga: nao esquiva */
    CHECK(g.player.action == ACTION_NONE);
    run(DODGE_COOLDOWN);
    press_dodge();
    CHECK(g.player.action == ACTION_DODGE);                 /* recarga acabou */

    /* a parede para o corpo; parado, a esquiva segue a mira */
    reset();
    g.input.keys['w'] = 1;
    press_dodge();
    g.input.keys['w'] = 0;
    run(DODGE_TIME + 0.1f);
    CHECK(g.player.pos.y >= 1.0f + g.player.radius - 1e-3f && g.player.pos.y < 1.5f);
    reset();
    press_dodge();                                          /* sem WASD: mira para +x (mouse a direita) */
    run(DODGE_TIME + 0.1f);
    CHECK(g.player.pos.x > 1.5f + DODGE_SPEED * DODGE_TIME - 0.3f);

    /* bala de inimigo no comeco da esquiva passa; o mesmo tiro sem esquiva mata */
    reset();
    e = &g.enemies[0];
    e->pos.x = 5.5f; e->pos.y = 1.5f;
    e->weapon = WEAPON_PISTOL; e->ammo = PISTOL_AMMO;
    g.input.keys['w'] = 1;
    press_dodge();
    g.input.keys['w'] = 0;
    weapon_attack(e, g.player.pos, 0);
    run(0.3f);
    CHECK(g.player.alive);
    reset();
    e = &g.enemies[0];
    e->pos.x = 5.5f; e->pos.y = 1.5f;
    e->weapon = WEAPON_PISTOL; e->ammo = PISTOL_AMMO;
    weapon_attack(e, g.player.pos, 0);
    run(0.3f);
    CHECK(!g.player.alive);

    /* durante a esquiva nao ataca; a execucao em andamento bloqueia a esquiva */
    reset();
    press_dodge();
    g.input.mouseLeft = 1;
    run(0.05f);
    g.input.mouseLeft = 0;
    {
        int vivos = 0;
        for (i = 0; i < MAX_BULLETS; i++) if (g.bullets[i].alive) vivos++;
        CHECK(vivos == 0);                                  /* nenhum golpe saiu */
    }
    reset();
    g.player.action = ACTION_EXECUTE;
    g.player.actionTimer = g.player.actionDuration = 1.0f;
    g.player.actionTarget = 0;
    press_dodge();
    CHECK(g.player.action == ACTION_EXECUTE);

    /* ---------- corpo a corpo acerta varios inimigos de uma vez ---------- */
    reset();
    g.player.weapon = WEAPON_BAT;
    g.player.pos.x = 1.5f; g.player.pos.y = 1.5f;
    g.enemies[0].pos.x = 2.6f; g.enemies[0].pos.y = 1.3f;   /* dois lado a lado na frente */
    g.enemies[1].pos.x = 2.6f; g.enemies[1].pos.y = 1.7f;
    weapon_attack(&g.player, g.input.mouseWorld, 1);
    run(0.2f);
    CHECK(!g.enemies[0].alive && !g.enemies[1].alive);

    if (failures == 0) printf("testes de armas passaram\n");
    return failures != 0;
}
