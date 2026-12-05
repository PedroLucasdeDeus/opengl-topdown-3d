/* level.c - leitura da fase a partir de arquivo texto (bloco do Pedro A).
 *
 * Formato:
 *   #  parede        .  chao          +  porta        @  jogador
 *   >  saida da fase (teletransporte; uma por fase)
 *   1/2/3/4  arma no chao (taco / pistola / escopeta / rifle)
 *   A-Z  inimigo; a mesma letra minuscula marca o destino da patrulha dele
 *        (sem destino, o inimigo fica de guarda)
 *   ---  separa o mapa da lista de armas dos inimigos, uma por linha: "A pistola"
 *        (inimigo fora da lista comeca com taco)
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "game.h"

#define LINE_MAX_LEN 256

Vec2 tile_center(int tx, int ty)
{
    Vec2 p = { tx + 0.5f, ty + 0.5f };
    return p;
}

/* Porta fechada bloqueia; aberta deixa passar. Fora do mapa conta como parede. */
int level_is_solid(const Level *lv, int tx, int ty)
{
    int i;
    if (tx < 0 || ty < 0 || tx >= lv->w || ty >= lv->h) return 1;
    if (lv->tiles[ty][tx] == TILE_WALL) return 1;
    if (lv->tiles[ty][tx] == TILE_DOOR) {
        for (i = 0; i < lv->doorCount; i++)
            if (lv->doors[i].tx == tx && lv->doors[i].ty == ty)
                return lv->doors[i].open < 0.5f;
        return 1;
    }
    return 0;
}

static WeaponType weapon_from_name(const char *s)
{
    if (strncmp(s, "pistola", 7) == 0)  return WEAPON_PISTOL;
    if (strncmp(s, "escopeta", 8) == 0) return WEAPON_SHOTGUN;
    if (strncmp(s, "rifle", 5) == 0)    return WEAPON_RIFLE;
    return WEAPON_BAT;
}

static int weapon_ammo(WeaponType w)
{
    if (w == WEAPON_PISTOL)  return PISTOL_AMMO;
    if (w == WEAPON_SHOTGUN) return SHOTGUN_AMMO;
    if (w == WEAPON_RIFLE)   return RIFLE_AMMO;
    return 0;
}

static void spawn_enemy(Vec2 pos, int letter, int *enemyOfLetter)
{
    Entity *e;
    if (g.enemyCount >= MAX_ENEMIES) return;
    e = &g.enemies[g.enemyCount];
    memset(e, 0, sizeof *e);
    e->pos = pos;
    e->start = pos;
    e->goal = pos;            /* sem destino: fica de guarda */
    e->goingToGoal = 1;
    e->radius = 0.35f;
    e->visionRadius = 6.0f;
    e->hearingRadius = 10.0f;
    e->alive = 1;
    e->state = AI_PATROL;
    e->weapon = WEAPON_BAT;
    enemyOfLetter[letter] = g.enemyCount;
    g.enemyCount++;
}

static void spawn_pickup(Vec2 pos, WeaponType w)
{
    Pickup *p;
    if (g.pickupCount >= MAX_PICKUPS) return;
    p = &g.pickups[g.pickupCount++];
    p->pos = pos;
    p->weapon = w;
    p->ammo = weapon_ammo(w);
    p->alive = 1;
}

/* Porta horizontal = parede dos lados esquerdo e direito (atravessa-se em y). */
static void orient_doors(Level *lv)
{
    int i;
    for (i = 0; i < lv->doorCount; i++) {
        Door *d = &lv->doors[i];
        d->horizontal = level_is_solid(lv, d->tx - 1, d->ty) &&
                        level_is_solid(lv, d->tx + 1, d->ty);
    }
}

int level_load(Level *lv, const char *path)
{
    FILE *f = fopen(path, "r");
    char line[LINE_MAX_LEN];
    int enemyOfLetter[26], hasGoal[26], hasPlayer = 0, inMap = 1, row = 0, i, x;
    Vec2 goalOfLetter[26];

    if (!f) { fprintf(stderr, "level_load: nao abriu %s\n", path); return 0; }

    memset(lv, 0, sizeof *lv);
    memset(hasGoal, 0, sizeof hasGoal);
    for (i = 0; i < 26; i++) enemyOfLetter[i] = -1;
    g.enemyCount = 0;
    g.pickupCount = 0;

    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';

        if (inMap && strcmp(line, "---") == 0) { inMap = 0; continue; }

        if (!inMap) {                          /* "A pistola" */
            if (isupper((unsigned char)line[0]) && line[1] == ' ') {
                int idx = enemyOfLetter[line[0] - 'A'];
                if (idx >= 0) {
                    g.enemies[idx].weapon = weapon_from_name(line + 2);
                    g.enemies[idx].ammo = weapon_ammo(g.enemies[idx].weapon);
                }
            }
            continue;
        }

        if (line[0] == '\0') continue;
        if (row >= LEVEL_MAX_H) { fclose(f); return 0; }

        /* linha mais curta que as outras: o que falta vira parede */
        for (x = 0; x < LEVEL_MAX_W; x++) lv->tiles[row][x] = TILE_WALL;

        for (x = 0; line[x] != '\0' && x < LEVEL_MAX_W; x++) {
            char c = line[x];
            Vec2 p = tile_center(x, row);
            lv->tiles[row][x] = TILE_FLOOR;
            if (c == '#') {
                lv->tiles[row][x] = TILE_WALL;
            } else if (c == '+') {
                lv->tiles[row][x] = TILE_DOOR;
                if (lv->doorCount < MAX_DOORS) {
                    Door *d = &lv->doors[lv->doorCount++];
                    d->tx = x; d->ty = row; d->open = 0.0f;
                }
            } else if (c == '@') {
                lv->playerSpawn = p;
                hasPlayer = 1;
            } else if (c == '>') {
                lv->exitPos = p;                 /* chao com o teletransporte de saida */
                lv->hasExit = 1;
            } else if (c >= '1' && c <= '4') {
                spawn_pickup(p, (WeaponType)(WEAPON_BAT + (c - '1')));
            } else if (c >= 'A' && c <= 'Z') {
                spawn_enemy(p, c - 'A', enemyOfLetter);
            } else if (c >= 'a' && c <= 'z') {
                goalOfLetter[c - 'a'] = p;
                hasGoal[c - 'a'] = 1;
            }
        }
        if (x > lv->w) lv->w = x;
        row++;
    }
    fclose(f);
    lv->h = row;

    for (i = 0; i < 26; i++)
        if (enemyOfLetter[i] >= 0 && hasGoal[i])
            g.enemies[enemyOfLetter[i]].goal = goalOfLetter[i];

    orient_doors(lv);
    if (!hasPlayer || lv->h == 0) {
        fprintf(stderr, "level_load: fase sem jogador ('@') em %s\n", path);
        return 0;
    }
    return 1;
}
