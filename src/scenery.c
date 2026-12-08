/* scenery.c - tabelas de pisos e moveis do cenario (bloco do Pedro A).
 *
 * Cada fase e um arquivo de texto (formato no level.c). Aqui ficam os significados dos
 * caracteres de CENARIO:
 *   pisos  : . : , ~ ; =     (qualquer celula andavel tem um piso; o padrao e '.')
 *   moveis : letras minusculas, uma por tipo (mesa, balcao, sofa, cama, geladeira...)
 *
 * Para acrescentar um piso ou um movel: uma linha na tabela abaixo e pronto (o caractere
 * so nao pode repetir outro: pisos e moveis nao usam # + @ 1-4 nem as letras T P S R dos
 * inimigos). O desenho de hoje e so cor e caixa; para por textura ou modelo, preencha o
 * campo 'texture' (piso) ou 'model' (movel) da linha e troque o desenho no render.c.
 *
 * Movel BAIXO ('tall' = 0): bloqueia o movimento, mas tiro e visao passam por cima.
 * Movel ALTO  ('tall' = 1): bloqueia tudo, como uma parede.
 */
#include <stddef.h>
#include "game.h"

/* O indice 0 (o padrao) tem que ser o piso liso '.'. */
static const FloorInfo FLOORS[] = {
    /* glyph  nome        corA                      corB                      textura */
    { '.', "liso",     { 0.16f, 0.12f, 0.24f }, { 0.10f, 0.08f, 0.16f }, NULL },
    { ':', "madeira",  { 0.32f, 0.19f, 0.12f }, { 0.25f, 0.15f, 0.10f }, NULL },
    { ',', "azulejo",  { 0.14f, 0.32f, 0.36f }, { 0.10f, 0.25f, 0.29f }, NULL },
    { '~', "carpete",  { 0.36f, 0.10f, 0.26f }, { 0.29f, 0.08f, 0.21f }, NULL },
    { ';', "xadrez",   { 0.36f, 0.36f, 0.40f }, { 0.12f, 0.12f, 0.16f }, NULL },
    { '=', "pista",    { 0.10f, 0.32f, 0.52f }, { 0.42f, 0.10f, 0.46f }, NULL },
};
#define FLOOR_TOTAL ((int)(sizeof FLOORS / sizeof FLOORS[0]))

static const PropInfo PROPS[] = {
    /* glyph nome         alto  altura tam    cor                         modelo */
    { 'm', "mesa",         0,   0.75f, 0.90f, { 0.55f, 0.38f, 0.20f }, "assets/models/mesa.obj", 2 },
    { 'b', "balcao",       0,   0.90f, 1.00f, { 0.60f, 0.60f, 0.66f }, "assets/models/balcao.obj", 1 },
    { 's', "sofa",         0,   0.60f, 0.95f, { 0.58f, 0.14f, 0.32f }, "assets/models/sofa.obj", 2 },
    { 'l', "cama",         0,   0.50f, 0.95f, { 0.35f, 0.35f, 0.72f }, "assets/models/cama.obj", 2 },
    { 'v', "vaso",         0,   0.50f, 0.60f, { 0.90f, 0.90f, 0.95f }, "assets/models/vaso.obj", 1 },
    { 'p', "pia",          0,   0.85f, 0.80f, { 0.80f, 0.86f, 0.92f }, "assets/models/pia.obj", 1 },
    { 'f', "fogao",        0,   0.85f, 0.90f, { 0.26f, 0.26f, 0.30f }, "assets/models/fogao.obj", 1 },
    { 'u', "banheira",     0,   0.55f, 0.95f, { 0.86f, 0.92f, 0.96f }, "assets/models/banheira.obj", 1 },
    { 'x', "caixas",       0,   0.70f, 0.85f, { 0.62f, 0.45f, 0.25f }, "assets/models/caixas.obj", 1 },
    { 'g', "geladeira",    1,   1.40f, 0.90f, { 0.86f, 0.90f, 0.92f }, "assets/models/geladeira.obj", 1 },
    { 'e', "estante",      1,   1.30f, 0.90f, { 0.42f, 0.28f, 0.16f }, "assets/models/estante.obj", 1 },
    { 'a', "armario",      1,   1.30f, 0.95f, { 0.46f, 0.33f, 0.20f }, "assets/models/armario.obj", 1 },
    { 'd', "caixa de som", 1,   1.30f, 0.90f, { 0.14f, 0.12f, 0.22f }, "assets/models/caixadesom.obj", 1 },
};
#define PROP_TOTAL ((int)(sizeof PROPS / sizeof PROPS[0]))

int floor_count(void) { return FLOOR_TOTAL; }
int prop_count(void)  { return PROP_TOTAL; }

const FloorInfo *floor_info(int kind)
{
    return &FLOORS[(kind >= 0 && kind < FLOOR_TOTAL) ? kind : 0];
}

const PropInfo *prop_info(int kind)
{
    return &PROPS[(kind >= 0 && kind < PROP_TOTAL) ? kind : 0];
}

int floor_from_glyph(char c)
{
    int i;
    for (i = 0; i < FLOOR_TOTAL; i++)
        if (FLOORS[i].glyph == c) return i;
    return -1;
}

int prop_from_glyph(char c)
{
    int i;
    for (i = 0; i < PROP_TOTAL; i++)
        if (PROPS[i].glyph == c) return i;
    return -1;
}
