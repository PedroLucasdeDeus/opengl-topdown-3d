/* door.c - portas vaivem (bloco do Pedro B).
 *
 * Ciclo de uma porta:
 *  1. Empurrar: uma entidade de pe encosta na celula da porta fechada -> ela abre para o
 *     lado oposto (side) e closeTimer recebe DOOR_CLOSE_DELAY.
 *  2. Abrir: open sobe ate 1. A partir de 0.5 o level_is_solid ja deixa passar.
 *     Enquanto gira, se foi o jogador que empurrou, atordoa (STUN_TIME) o inimigo de pe
 *     que estiver na celula do outro lado.
 *  3. Esperar: closeTimer so desce quando ninguem esta na celula da porta (nao prende
 *     ninguem no meio dela).
 *  4. Fechar: com closeTimer zerado, open desce ate 0. Se alguem encostar de novo
 *     enquanto ela ainda bloqueia, volta ao passo 1.
 */
#include "game.h"

#define PUSH_MARGIN 0.05f   /* a colisao deixa o corpo exatamente encostado: sem folga
                               o toque na porta fechada nunca seria detectado */

/* Circulo x celula (AABB da grade): ponto mais proximo dentro da celula e distancia. */
static int touches_cell(Vec2 p, float r, int tx, int ty)
{
    float cx = p.x < tx ? (float)tx : (p.x > tx + 1.0f ? tx + 1.0f : p.x);
    float cy = p.y < ty ? (float)ty : (p.y > ty + 1.0f ? ty + 1.0f : p.y);
    float dx = p.x - cx, dy = p.y - cy;
    return dx * dx + dy * dy < r * r;
}

/* Se a entidade de pe empurra a porta, abre para o lado oposto ao dela. */
static void try_push(Door *d, const Entity *e, int isPlayer)
{
    float c;
    if (!is_hittable(e) || d->open >= 0.5f) return;          /* aberta: nada a empurrar */
    if (!touches_cell(e->pos, e->radius + PUSH_MARGIN, d->tx, d->ty)) return;

    /* so escolhe o lado com a porta fechada: se ela estava fechando, continua do mesmo
     * lado (senao a folha "pularia" de um lado para o outro) */
    if (d->open <= 0.01f) {
        c = d->horizontal ? d->ty + 0.5f - e->pos.y : d->tx + 0.5f - e->pos.x;
        d->side = c >= 0 ? 1 : -1;
    }
    d->closeTimer = DOOR_CLOSE_DELAY;
    d->byPlayer = isPlayer;
}

/* Alguem (vivo, de pe ou derrubado) esta na passagem? */
static int occupied(const Door *d)
{
    int i;
    if (g.player.alive && touches_cell(g.player.pos, g.player.radius, d->tx, d->ty)) return 1;
    for (i = 0; i < g.enemyCount; i++)
        if (g.enemies[i].alive && touches_cell(g.enemies[i].pos, g.enemies[i].radius, d->tx, d->ty))
            return 1;
    return 0;
}

/* A folha girando acerta quem esta de pe na celula do outro lado. */
static void stun_behind(const Door *d)
{
    int i;
    int bx = d->horizontal ? d->tx : d->tx + d->side;
    int by = d->horizontal ? d->ty + d->side : d->ty;
    for (i = 0; i < g.enemyCount; i++) {
        Entity *e = &g.enemies[i];
        if (is_hittable(e) && touches_cell(e->pos, e->radius, bx, by))
            entity_stun(e);
    }
}

void doors_update(float dt)
{
    int i, k;
    for (i = 0; i < g.level.doorCount; i++) {
        Door *d = &g.level.doors[i];

        try_push(d, &g.player, 1);
        for (k = 0; k < g.enemyCount; k++)
            try_push(d, &g.enemies[k], 0);

        if (d->closeTimer > 0) {
            if (d->open < 1.0f) {                 /* girando para abrir */
                if (d->byPlayer) stun_behind(d);
                d->open += DOOR_OPEN_SPEED * dt;
                if (d->open > 1.0f) d->open = 1.0f;
            }
            if (!occupied(d)) d->closeTimer -= dt;
        } else if (d->open > 0) {                 /* fechando */
            if (occupied(d)) {
                d->closeTimer = DOOR_CLOSE_DELAY; /* alguem entrou no vao: reabre, mesmo lado */
            } else {
                d->open -= DOOR_OPEN_SPEED * dt;
                if (d->open < 0) d->open = 0;
            }
        }
    }
}
