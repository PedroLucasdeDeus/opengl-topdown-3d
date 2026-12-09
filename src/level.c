/* level.c - leitura da fase a partir de um arquivo texto.
 *
 * Formato da fase: o mapa (uma linha de texto por fileira de celulas), uma linha "---" e as rotas de
 * patrulha ("rota X Y -> X2 Y2", contadas de 0). O level_load e o parser (leitor) desse arquivo e faz
 * a validacao: qualquer erro de formato aborta a leitura. Caracteres: # parede, + porta, % janela,
 * @ jogador, espaco = vazio, 1-5 arma no chao, T P S R F inimigo armado, pisos (. : , ~ ; =) e
 * moveis (letras minusculas, tabelas do scenery.c).
 * Erro no arquivo faz level_load devolver 0 e dizer a linha no stderr.
 */
#include <stdio.h>
#include <string.h>
#include "game.h"

#define LINE_MAX_LEN 256     /* tamanho do buffer de uma linha do arquivo (linhas maiores sao cortadas) */
#define FLOOR_UNSET  255     /* celula sem piso proprio: herda o da vizinha (ver fill_floors) */

/* Centro da celula (tx, ty) no plano do chao: cada celula mede 1 x 1, entao o centro e +0,5. */
Vec2 tile_center(int tx, int ty)
{
    Vec2 p = { tx + 0.5f, ty + 0.5f };
    return p;
}

/* Colisao com a grade: bloqueia o movimento em parede, janela, vazio, movel, porta fechada
 * (aberta a partir de open = 0,5, vira passagem) e fora do mapa. */
int level_is_solid(const Level *lv, int tx, int ty)
{
    int i;
    if (tx < 0 || ty < 0 || tx >= lv->w || ty >= lv->h) return 1;
    if (lv->tiles[ty][tx] == TILE_WALL) return 1;
    if (lv->tiles[ty][tx] == TILE_VOID) return 1;
    if (lv->tiles[ty][tx] == TILE_WINDOW) return 1;
    if (lv->tiles[ty][tx] == TILE_PROP) return 1;
    if (lv->tiles[ty][tx] == TILE_DOOR) {
        for (i = 0; i < lv->doorCount; i++)
            if (lv->doors[i].tx == tx && lv->doors[i].ty == ty)
                return lv->doors[i].open < 0.5f;
        return 1;
    }
    return 0;
}

/* Bloqueia tiro e visao: igual ao level_is_solid, exceto o movel baixo, a janela e o vazio
 * (passam). Fora da grade continua bloqueando, para a bala parar na borda do mapa. */
int level_blocks_sight(const Level *lv, int tx, int ty)
{
    if (!level_is_solid(lv, tx, ty)) return 0;
    if (tx < 0 || ty < 0 || tx >= lv->w || ty >= lv->h) return 1;
    if (lv->tiles[ty][tx] == TILE_WINDOW || lv->tiles[ty][tx] == TILE_VOID) return 0;
    if (lv->tiles[ty][tx] == TILE_PROP) return prop_info(lv->propKind[ty][tx])->tall;
    return 1;
}

/* Municao inicial de cada arma (0 = arma sem municao, como taco e faca). */
static int weapon_ammo(WeaponType w)
{
    if (w == WEAPON_PISTOL)  return PISTOL_AMMO;
    if (w == WEAPON_SHOTGUN) return SHOTGUN_AMMO;
    if (w == WEAPON_RIFLE)   return RIFLE_AMMO;
    return 0;
}

/* T P S R F: inimigo com taco, pistola, escopeta, rifle ou faca. 0 = o caractere nao e inimigo. */
static int enemy_weapon(char c, WeaponType *w)
{
    switch (c) {
    case 'T': *w = WEAPON_BAT;     return 1;
    case 'P': *w = WEAPON_PISTOL;  return 1;
    case 'S': *w = WEAPON_SHOTGUN; return 1;
    case 'R': *w = WEAPON_RIFLE;   return 1;
    case 'F': *w = WEAPON_KNIFE;   return 1;
    default:  return 0;
    }
}

/* Cria um inimigo vivo na posicao dada, em patrulha e de guarda (goal = start, ate uma "rota"
 * mudar o destino). Raios de visao e audicao em celulas. 0 = passou de MAX_ENEMIES. */
static int spawn_enemy(Vec2 pos, WeaponType w)
{
    Entity *e;
    if (g.enemyCount >= MAX_ENEMIES) return 0;
    e = &g.enemies[g.enemyCount++];
    memset(e, 0, sizeof *e);
    e->pos = pos;
    e->start = pos;
    e->goal = pos;            /* sem rota: fica de guarda */
    e->goingToGoal = 1;
    e->radius = 0.35f;
    e->visionRadius = 8.0f;
    e->hearingRadius = 10.0f;
    e->alive = 1;
    e->state = AI_PATROL;
    e->weapon = w;
    e->ammo = weapon_ammo(w);
    return 1;
}

/* Arma caida no chao, com a municao cheia, que o jogador (ou um inimigo desarmado) pode pegar. */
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

/* Busca linear: a porta que ocupa a celula (tx, ty), ou NULL se ali nao ha porta. */
static Door *door_at(Level *lv, int tx, int ty)
{
    int i;
    for (i = 0; i < lv->doorCount; i++)
        if (lv->doors[i].tx == tx && lv->doors[i].ty == ty) return &lv->doors[i];
    return NULL;
}

/* Define a orientacao de cada porta (horizontal = parede dos lados esquerdo e direito) e
 * espelha a segunda de duas portas seguidas (porta dupla), para as folhas abrirem em sentidos
 * opostos, como um saloon. O "prev" e a porta vizinha anterior na direcao da parede; se ela
 * ainda nao esta espelhada, esta fica espelhada (par = normal + espelhada; a terceira volta a
 * ser normal). As portas estao em ordem de leitura, entao a anterior ja foi decidida. */
static void orient_doors(Level *lv)
{
    int i;
    for (i = 0; i < lv->doorCount; i++) {
        Door *d = &lv->doors[i];
        d->horizontal = level_is_solid(lv, d->tx - 1, d->ty) &&
                        level_is_solid(lv, d->tx + 1, d->ty);
    }
    for (i = 0; i < lv->doorCount; i++) {
        Door *d = &lv->doors[i];
        Door *prev = d->horizontal ? door_at(lv, d->tx - 1, d->ty) : door_at(lv, d->tx, d->ty - 1);
        d->mirror = prev && prev->horizontal == d->horizontal && !prev->mirror;
    }
}

/* Heranca do piso: celulas sem piso proprio (@, porta, arma, inimigo, movel) herdam o da vizinha
 * andavel: esquerda, cima, direita, baixo (nessa ordem). Repete porque a vizinha tambem pode
 * estar sem piso (dois moveis lado a lado); cada passada espalha o piso mais uma celula, e
 * 64 passadas sao mais que suficientes. O que sobrar (nenhuma vizinha com piso) vira piso 0. */
static void fill_floors(Level *lv)
{
    static const int DX[4] = { -1, 0, 1, 0 };   /* deslocamentos das 4 vizinhas, par a par com DY */
    static const int DY[4] = { 0, -1, 0, 1 };
    int pass, x, y, k, changed = 1;              /* changed: alguma celula ganhou piso nesta passada */

    for (pass = 0; pass < 64 && changed; pass++) {
        changed = 0;
        for (y = 0; y < lv->h; y++)
            for (x = 0; x < lv->w; x++) {
                if (lv->floorKind[y][x] != FLOOR_UNSET || lv->tiles[y][x] == TILE_WALL ||
                    lv->tiles[y][x] == TILE_VOID || lv->tiles[y][x] == TILE_WINDOW) continue;
                for (k = 0; k < 4; k++) {
                    int nx = x + DX[k], ny = y + DY[k];
                    if (nx < 0 || ny < 0 || nx >= lv->w || ny >= lv->h) continue;
                    if (lv->tiles[ny][nx] == TILE_WALL || lv->tiles[ny][nx] == TILE_VOID ||
                        lv->tiles[ny][nx] == TILE_WINDOW ||
                        lv->floorKind[ny][nx] == FLOOR_UNSET) continue;
                    lv->floorKind[y][x] = lv->floorKind[ny][nx];
                    changed = 1;
                    break;
                }
            }
    }
    for (y = 0; y < lv->h; y++)
        for (x = 0; x < lv->w; x++)
            if (lv->floorKind[y][x] == FLOOR_UNSET) lv->floorKind[y][x] = 0;
}

/* "rota X Y -> X2 Y2": o inimigo que comeca na celula X Y passa a patrulhar ate X2 Y2.
 * Valida a linha (sscanf precisa casar 4 numeros) e a existencia do inimigo; 0 = erro. */
static int apply_route(const char *line, int lineNo, const char *path)
{
    int x, y, x2, y2, i;
    if (sscanf(line, "rota %d %d -> %d %d", &x, &y, &x2, &y2) != 4) {
        fprintf(stderr, "level_load: linha %d de %s: esperava \"rota X Y -> X2 Y2\"\n", lineNo, path);
        return 0;
    }
    for (i = 0; i < g.enemyCount; i++) {
        Entity *e = &g.enemies[i];
        if ((int)e->start.x == x && (int)e->start.y == y) {
            e->goal = tile_center(x2, y2);
            return 1;
        }
    }
    fprintf(stderr, "level_load: linha %d de %s: nao ha inimigo na celula %d,%d\n", lineNo, path, x, y);
    return 0;
}

/* Le o arquivo da fase: o mapa linha a linha (row = fileira, x = coluna) e depois as rotas.
 * Devolve 1 se deu certo; 0 em erro (arquivo ausente, caractere desconhecido, mapa grande
 * demais, inimigos demais, rota sem inimigo, fase sem '@'), sempre com a linha no stderr. */
int level_load(Level *lv, const char *path)
{
    FILE *f = fopen(path, "r");
    char line[LINE_MAX_LEN];
    /* inMap: 1 enquanto le o mapa, 0 depois do "---"; lineNo conta linhas do arquivo (para as
     * mensagens de erro) e row so as do mapa */
    int hasPlayer = 0, inMap = 1, row = 0, lineNo = 0, x;

    if (!f) { fprintf(stderr, "level_load: nao abriu %s\n", path); return 0; }

    memset(lv, 0, sizeof *lv);
    g.enemyCount = 0;
    g.pickupCount = 0;

    while (fgets(line, sizeof line, f)) {
        lineNo++;
        line[strcspn(line, "\r\n")] = '\0';     /* tira o fim de linha (funciona com LF e CRLF) */

        if (inMap && strcmp(line, "---") == 0) { inMap = 0; continue; }

        if (!inMap) {
            if (line[0] == '\0') continue;
            if (!apply_route(line, lineNo, path)) { fclose(f); return 0; }
            continue;
        }

        if (line[0] == '\0') continue;
        if (row >= LEVEL_MAX_H) {
            fprintf(stderr, "level_load: %s passa de %d linhas\n", path, LEVEL_MAX_H);
            fclose(f);
            return 0;
        }

        /* linha mais curta que as outras: o que falta vira vazio */
        for (x = 0; x < LEVEL_MAX_W; x++) lv->tiles[row][x] = TILE_VOID;

        for (x = 0; line[x] != '\0' && x < LEVEL_MAX_W; x++) {
            char c = line[x];
            Vec2 p = tile_center(x, row);
            WeaponType w;
            int k;                  /* indice na tabela de pisos ou de moveis (scenery.c) */

            /* ponto de partida: chao comum, piso a herdar; cada caractere abaixo ajusta isso */
            lv->tiles[row][x] = TILE_FLOOR;
            lv->floorKind[row][x] = FLOOR_UNSET;

            if (c == ' ') {
                lv->tiles[row][x] = TILE_VOID;
                lv->floorKind[row][x] = 0;
            } else if (c == '#') {
                lv->tiles[row][x] = TILE_WALL;
                lv->floorKind[row][x] = 0;
            } else if (c == '%') {
                lv->tiles[row][x] = TILE_WINDOW;
                lv->floorKind[row][x] = 0;
            } else if (c == '+') {
                lv->tiles[row][x] = TILE_DOOR;
                if (lv->doorCount < MAX_DOORS) {
                    Door *d = &lv->doors[lv->doorCount++];
                    d->tx = x; d->ty = row; d->open = 0.0f;
                }
            } else if (c == '@') {
                lv->playerSpawn = p;
                hasPlayer = 1;
            } else if (c >= '1' && c <= '5') {      /* '1'..'5' seguem a ordem do enum WeaponType */
                spawn_pickup(p, (WeaponType)(WEAPON_BAT + (c - '1')));
            } else if (enemy_weapon(c, &w)) {
                if (!spawn_enemy(p, w)) {
                    fprintf(stderr, "level_load: %s tem mais de %d inimigos\n", path, MAX_ENEMIES);
                    fclose(f);
                    return 0;
                }
            } else if ((k = floor_from_glyph(c)) >= 0) {
                lv->floorKind[row][x] = (unsigned char)k;
            } else if ((k = prop_from_glyph(c)) >= 0) {
                lv->tiles[row][x] = TILE_PROP;
                lv->propKind[row][x] = (unsigned char)k;
            } else {
                fprintf(stderr, "level_load: caractere '%c' desconhecido em %s (linha %d, coluna %d)\n",
                        c, path, lineNo, x);
                fclose(f);
                return 0;
            }
        }
        if (x > lv->w) lv->w = x;       /* largura do mapa = a maior linha lida */
        row++;
    }
    fclose(f);
    lv->h = row;

    /* so depois de ler tudo: precisam ver as vizinhas ja carregadas */
    fill_floors(lv);
    orient_doors(lv);
    if (!hasPlayer || lv->h == 0) {
        fprintf(stderr, "level_load: fase sem jogador ('@') em %s\n", path);
        return 0;
    }
    return 1;
}
