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

/* Algoritmo de Amanatides e Woo: anda de celula em celula ao longo do segmento a->b.
 * tMaxX/tMaxY = parametro t (0..1) em que o raio cruza a proxima linha vertical/horizontal;
 * tDeltaX/tDeltaY = quanto t aumenta ao atravessar uma celula inteira. */
int line_of_sight(const Level *lv, Vec2 a, Vec2 b)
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
        if (level_is_solid(lv, tx, ty)) return 0;
        if (tx == endX && ty == endY) return 1;
        if (tMaxX < tMaxY) { tx += stepX; tMaxX += tDeltaX; }
        else               { ty += stepY; tMaxY += tDeltaY; }
        if (tMaxX > 1.0f && tMaxY > 1.0f && !(tx == endX && ty == endY)) {
            /* passou do fim do segmento sem chegar na celula final (erro de arredondamento) */
            return !level_is_solid(lv, endX, endY);
        }
    }
}
