/* stubs.c - implementacoes TEMPORARIAS (weak) para o esqueleto linkar.
 *
 * Funcoes "weak" perdem para uma definicao normal: quando level.c, player.c,
 * enemy_ai.c e collision.c forem criados, as versoes reais assumem sozinhas.
 * Quando todas existirem, este arquivo pode ser apagado. */
#include <math.h>
#include "game.h"

#define WEAK __attribute__((weak))

/* Movimento WASD simples so para ver algo se mexendo no esqueleto (sem colisao). */
WEAK void player_update(float dt)
{
    const float speed = 4.0f;
    Vec2 d = { 0, 0 };
    if (g.input.keys['w']) d.y -= 1;
    if (g.input.keys['s']) d.y += 1;
    if (g.input.keys['a']) d.x -= 1;
    if (g.input.keys['d']) d.x += 1;
    float len = sqrtf(d.x * d.x + d.y * d.y);
    if (len > 0) {
        g.player.pos.x += d.x / len * speed * dt;
        g.player.pos.y += d.y / len * speed * dt;
        g.player.legsAngle = atan2f(d.y, d.x);
    }
    resolve_circle_level(&g.player.pos, g.player.radius, &g.level);
    g.player.angle = atan2f(g.input.mouseWorld.y - g.player.pos.y,
                            g.input.mouseWorld.x - g.player.pos.x);
}

WEAK void bullets_update(float dt)  { (void)dt; }
WEAK void enemies_update(float dt)  { (void)dt; }
