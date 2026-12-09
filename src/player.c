/* player.c - controle do jogador: movimento, mira, ataque, troca de arma, execucao e esquiva.
 * Teclas e botoes: WASD anda, esquerdo ataca, direito arremessa a arma e pega a do chao,
 * espaco executa o inimigo derrubado, E esquiva (as teclas vem do settings.c).
 */
#include <math.h>
#include "game.h"

#define PLAYER_SPEED   4.5f   /* celulas por segundo */

/* Botoes de "um toque": age so no quadro em que o botao desce, nao enquanto segura.
 * Guardam o estado do quadro anterior (borda de subida = apertado agora e nao antes). */
static int prevRight = 0, prevSpace = 0, prevDodge = 0;

/* Arma do chao ao alcance de pegada (PICKUP_RADIUS) do jogador, ou NULL. O ponto da arma
 * entra como circulo de raio 0. */
static Pickup *pickup_under_player(void)
{
    int i;
    for (i = 0; i < g.pickupCount; i++) {
        Pickup *p = &g.pickups[i];
        if (p->alive && circle_vs_circle(g.player.pos, PICKUP_RADIUS, p->pos, 0.0f))
            return p;
    }
    return NULL;
}

/* Arremessa a arma atual (se houver) e pega a do chao (se houver). */
static void swap_weapon(void)
{
    Entity *pl = &g.player;
    Pickup *pk = pickup_under_player();   /* procura antes: a arma arremessada cai depois */

    weapon_throw(pl, g.input.mouseWorld, 1);
    if (pk) {
        pl->weapon = pk->weapon;
        /* modo dificil: cada vez que pega, a arma vem com metade da municao (ate zerar) */
        pl->ammo = g.hardMode ? pk->ammo / 2 : pk->ammo;
        pk->alive = 0;
    }
}

/* Comeca a execucao de um inimigo derrubado que esteja embaixo do jogador. */
static void try_execute(void)
{
    int i;
    Entity *pl = &g.player;
    for (i = 0; i < g.enemyCount; i++) {
        Entity *e = &g.enemies[i];
        if (e->alive && e->state == AI_STUNNED &&
            circle_vs_circle(pl->pos, pl->radius, e->pos, e->radius)) {
            /* arma de fogo nao executa: cai no chao onde o jogador esta e ele usa o punho */
            if (weapon_is_ranged(pl->weapon)) drop_weapon(pl);
            pl->action = ACTION_EXECUTE;
            audio_play(SND_EXECUTE);
            pl->actionDuration = pl->actionTimer = weapon_execute_time(pl->weapon);
            pl->actionTarget = i;
            return;
        }
    }
}

/* Comeca a esquiva: direcao do WASD (parado: a da mira). So sem recarga; durante outra acao
 * ou atordoado o player_update nem chega aqui. O eixo y do plano e o Z do OpenGL, entao
 * "cima" na tela (ACT_UP) e y negativo. */
static void try_dodge(void)
{
    Entity *pl = &g.player;
    Vec2 d = { 0, 0 };
    float len;

    if (pl->dodgeCooldown > 0) return;
    if (action_down(ACT_UP))    d.y -= 1;
    if (action_down(ACT_DOWN))  d.y += 1;
    if (action_down(ACT_LEFT))  d.x -= 1;
    if (action_down(ACT_RIGHT)) d.x += 1;
    len = sqrtf(d.x * d.x + d.y * d.y);
    if (len == 0) { d.x = cosf(pl->angle); d.y = sinf(pl->angle); len = 1.0f; }
    pl->dodgeDir.x = d.x / len;           /* normaliza: diagonal nao pode ser mais rapida */
    pl->dodgeDir.y = d.y / len;
    pl->legsAngle = atan2f(pl->dodgeDir.y, pl->dodgeDir.x);
    pl->action = ACTION_DODGE;
    pl->actionDuration = pl->actionTimer = DODGE_TIME;
    pl->dodgeCooldown = DODGE_COOLDOWN;   /* conta desde o inicio; os i-frames sao tratados no weapon.c */
    audio_play(SND_DODGE);
}

/* Avanca a acao em andamento (esquiva ou execucao). Retorna 1 enquanto o jogador estiver travado.
 * Na esquiva, a invulnerabilidade (i-frames) nao e decidida aqui: o weapon.c compara
 * actionDuration - actionTimer com DODGE_IFRAMES em is_hittable. */
static int update_action(float dt)
{
    Entity *pl = &g.player;
    if (pl->action == ACTION_NONE) return 0;

    if (pl->action == ACTION_DODGE) {
        /* desliza em linha reta (posicao += direcao * velocidade * dt), parando nas paredes pela
         * colisao circulo x grade; a mira continua seguindo o mouse */
        pl->pos.x += pl->dodgeDir.x * DODGE_SPEED * dt;
        pl->pos.y += pl->dodgeDir.y * DODGE_SPEED * dt;
        pl->walkPhase += DODGE_SPEED * dt;
        resolve_circle_level(&pl->pos, pl->radius, &g.level);
        pl->angle = atan2f(g.input.mouseWorld.y - pl->pos.y, g.input.mouseWorld.x - pl->pos.x);
        pl->actionTimer -= dt;
        if (pl->actionTimer <= 0) pl->action = ACTION_NONE;
    }

    if (pl->action == ACTION_EXECUTE) {
        Entity *t = &g.enemies[pl->actionTarget];
        t->stateTimer = STUN_TIME;            /* o alvo nao levanta durante a execucao */
        pl->actionTimer -= dt;
        if (pl->actionTimer <= 0) {
            entity_kill(t);
            pl->action = ACTION_NONE;
        }
    }
    return pl->action != ACTION_NONE;
}

/* Movimento WASD: soma as teclas num vetor e normaliza (len), para a diagonal nao ser mais
 * rapida que andar reto. As pernas viram para onde anda; a mira (angle) e separada. */
static void move(float dt)
{
    Entity *pl = &g.player;
    Vec2 d = { 0, 0 };
    float len;

    if (action_down(ACT_UP))    d.y -= 1;
    if (action_down(ACT_DOWN))  d.y += 1;
    if (action_down(ACT_LEFT))  d.x -= 1;
    if (action_down(ACT_RIGHT)) d.x += 1;
    len = sqrtf(d.x * d.x + d.y * d.y);
    if (len > 0) {
        pl->pos.x += d.x / len * PLAYER_SPEED * dt;
        pl->pos.y += d.y / len * PLAYER_SPEED * dt;
        pl->legsAngle = atan2f(d.y, d.x);
        pl->walkPhase += PLAYER_SPEED * dt;
    }
    resolve_circle_level(&pl->pos, pl->radius, &g.level);   /* colisao circulo x grade: desliza na parede */
}

/* Um quadro do jogador: contagens de tempo, acoes que travam e depois movimento, mira e botoes. */
void player_update(float dt)
{
    Entity *pl = &g.player;
    int rightPressed = g.input.mouseRight && !prevRight;
    int spacePressed = action_down(ACT_EXECUTE) && !prevSpace;
    int dodgePressed = action_down(ACT_DODGE) && !prevDodge;
    prevRight = g.input.mouseRight;
    prevSpace = action_down(ACT_EXECUTE);
    prevDodge = action_down(ACT_DODGE);

    if (!pl->alive) return;
    if (pl->cooldown > 0) pl->cooldown -= dt;
    if (pl->dodgeCooldown > 0) pl->dodgeCooldown -= dt;

    if (pl->state == AI_STUNNED) { stun_update(pl, dt); return; }
    if (update_action(dt)) return;           /* travado: nao anda, nao mira, nao ataca */

    move(dt);
    /* mira: angulo do jogador ate o mouse projetado no chao (mouseWorld) */
    pl->angle = atan2f(g.input.mouseWorld.y - pl->pos.y, g.input.mouseWorld.x - pl->pos.x);

    if (g.input.mouseLeft) weapon_attack(pl, g.input.mouseWorld, 1);
    if (rightPressed)      swap_weapon();
    if (spacePressed)      try_execute();
    if (dodgePressed)      try_dodge();
}
