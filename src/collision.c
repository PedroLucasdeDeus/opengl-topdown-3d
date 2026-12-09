/* collision.c - colisoes (bloco do Pedro B).
 *
 * Tres ferramentas:
 *  - circulo x circulo: corpos, visao e audicao dos inimigos;
 *  - circulo x grade da fase: impede de atravessar paredes e portas fechadas;
 *  - linha de visada: raio que anda celula a celula (DDA) e para na primeira parede.
 */
#include <math.h>
#include "game.h"

/* Dois circulos se tocam quando a distancia entre os centros e menor que a soma dos raios.
 * Compara os quadrados para evitar a raiz. */
int circle_vs_circle(Vec2 a, float ra, Vec2 b, float rb)
{
    float dx = b.x - a.x, dy = b.y - a.y, r = ra + rb;
    return dx * dx + dy * dy < r * r;
}

/* Empurra o circulo para fora de uma celula solida.
 * Ponto mais proximo do centro dentro do quadrado da celula (clamp); se a distancia ate
 * ele e menor que o raio, ha colisao e o circulo sai pela normal (centro -> ponto).
 * Se o centro caiu dentro da celula (distancia 0), sai pelo lado mais proximo. */
static void push_out_of_tile(Vec2 *pos, float r, int tx, int ty)
{
    float minX = (float)tx, maxX = tx + 1.0f, minY = (float)ty, maxY = ty + 1.0f;
    float cx = pos->x < minX ? minX : (pos->x > maxX ? maxX : pos->x);
    float cy = pos->y < minY ? minY : (pos->y > maxY ? maxY : pos->y);
    float dx = pos->x - cx, dy = pos->y - cy;
    float d2 = dx * dx + dy * dy;

    if (d2 >= r * r) return;

    if (d2 > 1e-8f) {
        float d = sqrtf(d2), k = (r - d) / d;
        pos->x += dx * k;
        pos->y += dy * k;
    } else {
        float left = pos->x - minX, right = maxX - pos->x;
        float up = pos->y - minY,   down = maxY - pos->y;
        float m = left;
        if (right < m) m = right;
        if (up < m)    m = up;
        if (down < m)  m = down;
        if (m == left)       pos->x = minX - r;
        else if (m == right) pos->x = maxX + r;
        else if (m == up)    pos->y = minY - r;
        else                 pos->y = maxY + r;
    }
}

/* Testa as celulas que o circulo pode tocar. Duas passadas, porque empurrar para fora de
 * uma parede pode encostar em outra (quinas). */
void resolve_circle_level(Vec2 *pos, float r, const Level *lv)
{
    int pass, tx, ty;
    for (pass = 0; pass < 2; pass++) {
        int x0 = (int)floorf(pos->x - r), x1 = (int)floorf(pos->x + r);
        int y0 = (int)floorf(pos->y - r), y1 = (int)floorf(pos->y + r);
        for (ty = y0; ty <= y1; ty++)
            for (tx = x0; tx <= x1; tx++)
                if (level_is_solid(lv, tx, ty))
                    push_out_of_tile(pos, r, tx, ty);
    }
}

/* Movel baixo barra o movimento mas nao a visao nem o tiro: 'sight' = 1 usa o criterio da
 * visao (level_blocks_sight), 0 usa o do movimento (level_is_solid) e THROW_MODE o da arma
 * arremessada: o do movimento, mas passando pela janela. */
#define THROW_MODE 2
static int blocked(const Level *lv, int tx, int ty, int sight)
{
    if (sight == THROW_MODE)
        return level_is_solid(lv, tx, ty) && !(tx >= 0 && ty >= 0 && tx < lv->w && ty < lv->h &&
                                               lv->tiles[ty][tx] == TILE_WINDOW);
    return sight ? level_blocks_sight(lv, tx, ty) : level_is_solid(lv, tx, ty);
}

/* Algoritmo de Amanatides e Woo: anda de celula em celula ao longo do segmento a->b.
 * tMaxX/tMaxY = parametro t (0..1) em que o raio cruza a proxima linha vertical/horizontal;
 * tDeltaX/tDeltaY = quanto t aumenta ao atravessar uma celula inteira. */
static int trace(const Level *lv, Vec2 a, Vec2 b, int sight)
{
    int tx = (int)floorf(a.x), ty = (int)floorf(a.y);
    int endX = (int)floorf(b.x), endY = (int)floorf(b.y);
    float dx = b.x - a.x, dy = b.y - a.y;
    int stepX = dx > 0 ? 1 : -1, stepY = dy > 0 ? 1 : -1;
    float big = 1e30f;
    float tDeltaX = dx != 0 ? fabsf(1.0f / dx) : big;
    float tDeltaY = dy != 0 ? fabsf(1.0f / dy) : big;
    float tMaxX = dx != 0 ? ((dx > 0 ? tx + 1.0f - a.x : a.x - tx) * tDeltaX) : big;
    float tMaxY = dy != 0 ? ((dy > 0 ? ty + 1.0f - a.y : a.y - ty) * tDeltaY) : big;

    for (;;) {
        if (blocked(lv, tx, ty, sight)) return 0;
        if (tx == endX && ty == endY) return 1;
        if (tMaxX < tMaxY) { tx += stepX; tMaxX += tDeltaX; }
        else               { ty += stepY; tMaxY += tDeltaY; }
        if (tMaxX > 1.0f && tMaxY > 1.0f && !(tx == endX && ty == endY)) {
            /* passou do fim do segmento sem chegar na celula final (erro de arredondamento) */
            return !blocked(lv, endX, endY, sight);
        }
    }
}

int line_of_sight(const Level *lv, Vec2 a, Vec2 b) { return trace(lv, a, b, 1); }
int line_clear(const Level *lv, Vec2 a, Vec2 b)    { return trace(lv, a, b, 0); }

/* Reta do disparo: parte de a na direcao dir (unitaria) e para na primeira celula solida.
 * Mesmo DDA do line_of_sight, mas como dir e unitaria, t ja e a distancia percorrida:
 * o ponto de impacto e a + dir * t, exatamente na borda da celula atingida. */
static Vec2 cast(const Level *lv, Vec2 a, Vec2 dir, float maxDist, int sight)
{
    int tx = (int)floorf(a.x), ty = (int)floorf(a.y);
    int stepX = dir.x > 0 ? 1 : -1, stepY = dir.y > 0 ? 1 : -1;
    float big = 1e30f;
    float tDeltaX = dir.x != 0 ? fabsf(1.0f / dir.x) : big;
    float tDeltaY = dir.y != 0 ? fabsf(1.0f / dir.y) : big;
    float tMaxX = dir.x != 0 ? ((dir.x > 0 ? tx + 1.0f - a.x : a.x - tx) * tDeltaX) : big;
    float tMaxY = dir.y != 0 ? ((dir.y > 0 ? ty + 1.0f - a.y : a.y - ty) * tDeltaY) : big;
    float t = maxDist;
    Vec2 hit;

    if (blocked(lv, tx, ty, sight)) return a;   /* ja comeca dentro da parede */

    for (;;) {
        float tNext;
        if (tMaxX < tMaxY) { tNext = tMaxX; tx += stepX; tMaxX += tDeltaX; }
        else               { tNext = tMaxY; ty += stepY; tMaxY += tDeltaY; }
        if (tNext >= maxDist) break;
        if (blocked(lv, tx, ty, sight)) { t = tNext; break; }
    }
    hit.x = a.x + dir.x * t;
    hit.y = a.y + dir.y * t;
    return hit;
}

Vec2 raycast_level(const Level *lv, Vec2 a, Vec2 dir, float maxDist) { return cast(lv, a, dir, maxDist, 0); }
Vec2 raycast_shot(const Level *lv, Vec2 a, Vec2 dir, float maxDist)  { return cast(lv, a, dir, maxDist, 1); }
Vec2 raycast_throw(const Level *lv, Vec2 a, Vec2 dir, float maxDist) { return cast(lv, a, dir, maxDist, THROW_MODE); }

/* Retangulo girado x circulo (hitbox corpo a corpo x corpo da entidade).
 * Leva o centro do circulo para o sistema do retangulo (desfaz a rotacao): eixo "l" na
 * direcao da mira, eixo "w" de lado. Ai o retangulo fica alinhado aos eixos e vale a mesma
 * ideia do push_out_of_tile: ponto mais proximo dentro do retangulo (clamp) e distancia. */
int rect_vs_circle(Vec2 center, float angle, float halfLen, float halfWid, Vec2 p, float r)
{
    float dx = p.x - center.x, dy = p.y - center.y;
    float c = cosf(angle), s = sinf(angle);
    float l =  dx * c + dy * s;
    float w = -dx * s + dy * c;
    float cl = l < -halfLen ? -halfLen : (l > halfLen ? halfLen : l);
    float cw = w < -halfWid ? -halfWid : (w > halfWid ? halfWid : w);
    float ex = l - cl, ey = w - cw;
    return ex * ex + ey * ey < r * r;
}
