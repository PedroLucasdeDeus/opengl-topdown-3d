/* stubs.c - implementacoes TEMPORARIAS (weak) para o esqueleto linkar.
 *
 * Funcoes "weak" perdem para uma definicao normal: quando enemy_ai.c for criado,
 * as versoes reais assumem sozinhas e este arquivo pode ser apagado. */
#include "game.h"

#define WEAK __attribute__((weak))

/* Sem IA ainda: os inimigos so contam o atordoamento para levantar. */
WEAK void enemies_update(float dt)
{
    int i;
    for (i = 0; i < g.enemyCount; i++)
        stun_update(&g.enemies[i], dt);
}

WEAK void make_noise(Vec2 pos) { (void)pos; }
