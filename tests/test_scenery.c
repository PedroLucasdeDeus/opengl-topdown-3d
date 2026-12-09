/* Testes do cenario (pisos, moveis e novo formato da fase), sem janela. Rodar com: make test
 *
 * Usa tests/fixtures/cenario.txt (12 x 6):
 *   #@.:,~;=..R#     linha 1: um piso de cada tipo; R = inimigo de rifle em (10, 1)
 *   #..m.g....##     linha 2: m = mesa (baixa) em (3, 2); g = geladeira (alta) em (5, 2)
 *   #.........P#     linha 3: P = inimigo de pistola em (10, 3)
 *   #.T.S.....##     linha 4: T = taco em (2, 4) com rota ate (8, 4); S = escopeta em (4, 4)
 *
 * No fim, fases pequenas escritas no proprio teste (load_text): erros de formato, vazio e janela. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

Game g;

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FALHOU (linha %d): %s\n", __LINE__, #cond); failures++; } } while (0)

static int close_to(float a, float b, float tol) { return fabsf(a - b) < tol; }
static Vec2 pt(float x, float y) { Vec2 p; p.x = x; p.y = y; return p; }

/* Escreve um arquivo de fase temporario, carrega e apaga. Devolve o que level_load devolveu. */
static int load_text(const char *text)
{
    const char *tmp = "tests/fixtures/_temporaria.txt";
    FILE *f = fopen(tmp, "w");
    int ok;
    if (!f) return -1;
    fputs(text, f);
    fclose(f);
    ok = level_load(&g.level, tmp);
    remove(tmp);
    return ok;
}

int main(void)
{
    Level *lv = &g.level;
    Vec2 path[PATH_MAX_LEN];
    int n, i, ok;

    CHECK(level_load(lv, "tests/fixtures/cenario.txt"));
    CHECK(lv->w == 12 && lv->h == 6);

    /* ---------- inimigos: a letra define a arma (em ordem de leitura) e nao ha limite de 26 ---------- */
    CHECK(g.enemyCount == 4);
    CHECK(g.enemies[0].weapon == WEAPON_RIFLE   && g.enemies[0].ammo == RIFLE_AMMO);
    CHECK(g.enemies[1].weapon == WEAPON_PISTOL  && g.enemies[1].ammo == PISTOL_AMMO);
    CHECK(g.enemies[2].weapon == WEAPON_BAT     && g.enemies[2].ammo == 0);
    CHECK(g.enemies[3].weapon == WEAPON_SHOTGUN && g.enemies[3].ammo == SHOTGUN_AMMO);
    CHECK(close_to(g.enemies[0].start.x, 10.5f, 0.001f) && close_to(g.enemies[0].start.y, 1.5f, 0.001f));

    /* rota "2 4 -> 8 4": so o taco patrulha; os outros ficam de guarda (goal = start) */
    CHECK(close_to(g.enemies[2].goal.x, 8.5f, 0.001f) && close_to(g.enemies[2].goal.y, 4.5f, 0.001f));
    CHECK(close_to(g.enemies[0].goal.x, g.enemies[0].start.x, 0.001f));
    CHECK(close_to(g.enemies[3].goal.x, g.enemies[3].start.x, 0.001f));

    /* ---------- pisos ---------- */
    CHECK(lv->floorKind[1][2] == floor_from_glyph('.'));
    CHECK(lv->floorKind[1][3] == floor_from_glyph(':'));
    CHECK(lv->floorKind[1][4] == floor_from_glyph(','));
    CHECK(lv->floorKind[1][5] == floor_from_glyph('~'));
    CHECK(lv->floorKind[1][6] == floor_from_glyph(';'));
    CHECK(lv->floorKind[1][7] == floor_from_glyph('='));
    CHECK(floor_from_glyph('.') == 0);                         /* o padrao e o indice 0 */
    CHECK(floor_from_glyph('#') == -1 && floor_from_glyph('m') == -1);
    /* celulas sem piso proprio herdam o da vizinha: jogador, inimigo e movel */
    CHECK(lv->floorKind[1][1] == floor_from_glyph('.'));      /* @ herda a da direita */
    CHECK(lv->floorKind[1][10] == floor_from_glyph('.'));     /* R herda a da esquerda */
    CHECK(lv->floorKind[2][3] == lv->floorKind[2][2]);        /* mesa herda a da esquerda */
    ok = 1;
    for (i = 0; i < floor_count(); i++) {                      /* todo piso tem glifo unico */
        int k;
        for (k = i + 1; k < floor_count(); k++)
            if (floor_info(i)->glyph == floor_info(k)->glyph) ok = 0;
    }
    for (i = 0; i < prop_count(); i++) {                       /* todo movel tem glifo unico e livre */
        int k;
        char c = prop_info(i)->glyph;
        for (k = i + 1; k < prop_count(); k++)
            if (prop_info(k)->glyph == c) ok = 0;
        if (floor_from_glyph(c) >= 0) ok = 0;                  /* nao confunde com piso */
        if (c == '#' || c == '+' || c == '@' || (c >= '1' && c <= '4')) ok = 0;
        if (c < 'a' || c > 'z') ok = 0;                        /* minusculas: nao colide com T P S R */
        if (prop_info(i)->size <= 0.0f || prop_info(i)->size > 1.0f) ok = 0;
    }
    CHECK(ok);

    /* ---------- moveis: baixo bloqueia o movimento, alto bloqueia tudo ---------- */
    CHECK(lv->tiles[2][3] == TILE_PROP && !prop_info(lv->propKind[2][3])->tall);   /* mesa */
    CHECK(lv->tiles[2][5] == TILE_PROP &&  prop_info(lv->propKind[2][5])->tall);   /* geladeira */
    CHECK(level_is_solid(lv, 3, 2) && !level_blocks_sight(lv, 3, 2));
    CHECK(level_is_solid(lv, 5, 2) &&  level_blocks_sight(lv, 5, 2));
    CHECK(level_is_solid(lv, 0, 0) &&  level_blocks_sight(lv, 0, 0));              /* parede */
    CHECK(!level_is_solid(lv, 2, 2) && !level_blocks_sight(lv, 2, 2));             /* chao */

    /* visao e tiro passam pela mesa mas nao pela geladeira; o movimento e barrado pelos dois */
    CHECK( line_of_sight(lv, pt(1.5f, 2.5f), pt(4.5f, 2.5f)));    /* atravessa a mesa */
    CHECK(!line_clear   (lv, pt(1.5f, 2.5f), pt(4.5f, 2.5f)));
    CHECK(!line_of_sight(lv, pt(4.5f, 2.5f), pt(7.5f, 2.5f)));    /* atravessa a geladeira */
    CHECK(!line_clear   (lv, pt(4.5f, 2.5f), pt(7.5f, 2.5f)));
    CHECK( line_of_sight(lv, pt(1.5f, 3.5f), pt(8.5f, 3.5f)));    /* linha livre */
    CHECK( line_clear   (lv, pt(1.5f, 3.5f), pt(8.5f, 3.5f)));
    CHECK(close_to(raycast_level(lv, pt(1.5f, 2.5f), pt(1, 0), 60).x, 3.0f, 0.001f));   /* para na mesa */
    CHECK(close_to(raycast_shot (lv, pt(1.5f, 2.5f), pt(1, 0), 60).x, 5.0f, 0.001f));   /* passa pela mesa, para na geladeira */

    /* o circulo do corpo nao entra no movel */
    {
        Vec2 p = pt(2.8f, 2.5f);                                  /* 0.15 dentro da mesa (borda em x = 3) */
        resolve_circle_level(&p, 0.35f, lv);
        CHECK(close_to(p.x, 2.65f, 0.01f));
    }

    /* a BFS contorna os moveis e nao aceita movel como destino */
    n = find_path(lv, pt(1.5f, 2.5f), pt(7.5f, 2.5f), path, PATH_MAX_LEN);
    CHECK(n > 0);
    ok = 1;
    for (i = 0; i < n; i++)
        if (lv->tiles[(int)floorf(path[i].y)][(int)floorf(path[i].x)] == TILE_PROP) ok = 0;
    CHECK(ok);
    CHECK(n > 6);                                                 /* mais longo que reto (6 celulas) */
    CHECK(find_path(lv, pt(1.5f, 2.5f), pt(3.5f, 2.5f), path, PATH_MAX_LEN) == 0);   /* destino = mesa */

    /* o inimigo ve o jogador por cima da mesa, mas nao atras da geladeira */
    g.player.pos = pt(1.5f, 2.5f);
    g.player.alive = 1;
    g.enemies[2].pos = pt(4.5f, 2.5f);                            /* entre a mesa e a geladeira */
    CHECK(can_see(&g.enemies[2], g.player.pos));                  /* mesa no meio: ve */
    g.enemies[2].pos = pt(6.5f, 2.5f);
    CHECK(!can_see(&g.enemies[2], g.player.pos));                 /* mesa e geladeira no meio: nao ve */

    /* a bala passa pela mesa e para na geladeira (o arremesso, que e pegavel, para na mesa) */
    memset(g.bullets, 0, sizeof g.bullets);
    memset(&g.player, 0, sizeof g.player);
    g.player.pos = pt(1.5f, 2.5f);
    g.player.radius = 0.35f;
    g.player.alive = 1;
    g.player.weapon = WEAPON_PISTOL;
    g.player.ammo = PISTOL_AMMO;
    weapon_attack(&g.player, pt(8.5f, 2.5f), 1);
    ok = 0;
    for (i = 0; i < MAX_BULLETS; i++)
        if (g.bullets[i].alive && g.bullets[i].kind == SHOT_BULLET) {
            ok = 1;
            CHECK(close_to(g.bullets[i].end.x, 5.0f, 0.01f));
        }
    CHECK(ok);

    /* ---------- erros no arquivo: level_load recusa e diz o motivo ---------- */
    printf("(as mensagens \"level_load:\" a seguir sao esperadas)\n");
    CHECK(load_text("#####\n#@!.#\n#####\n") == 0);                      /* caractere desconhecido */
    CHECK(load_text("#####\n#@.T#\n#####\n---\nrota 1 1 -> 2 1\n") == 0);  /* rota sem inimigo na celula */
    CHECK(load_text("#####\n#@.T#\n#####\n---\nquero patrulhar\n") == 0);  /* linha que nao e rota */
    CHECK(load_text("#####\n#..T#\n#####\n") == 0);                      /* sem jogador */
    CHECK(load_text("#####\n#@.T#\n#####\n---\nrota 3 1 -> 2 1\n") == 1);  /* e um arquivo valido passa */

    /* ---------- espaco = vazio: fase que nao e retangular ---------- */
    /* linha 0 recuada com espacos; linha 2 mais curta (o fim vira vazio); buraco em (3, 3) */
    CHECK(load_text("   ####\n"
                    "####..#\n"
                    "#@...#\n"
                    "#.. .###\n"
                    "#...T..#\n"
                    "########\n") == 1);
    CHECK(lv->tiles[0][0] == TILE_VOID && lv->tiles[0][2] == TILE_VOID && lv->tiles[0][3] == TILE_WALL);
    CHECK(lv->tiles[2][6] == TILE_VOID && lv->tiles[2][7] == TILE_VOID);   /* linha curta */
    CHECK(lv->tiles[3][3] == TILE_VOID);
    CHECK(level_is_solid(lv, 3, 3) && !level_blocks_sight(lv, 3, 3));    /* barra o movimento, nao a visao */
    CHECK(line_of_sight(lv, pt(2.5f, 3.5f), pt(4.5f, 3.5f)));             /* ve por cima do vazio */
    CHECK(!line_clear(lv, pt(2.5f, 3.5f), pt(4.5f, 3.5f)));               /* mas nao anda por ele */
    CHECK(raycast_shot(lv, pt(2.5f, 3.5f), pt(1, 0), 20.0f).x > 4.9f);     /* bala atravessa ate a parede (5, 3) */
    CHECK(close_to(raycast_throw(lv, pt(2.5f, 3.5f), pt(1, 0), 20.0f).x, 3.0f, 0.01f));   /* arremesso para */
    CHECK(level_blocks_sight(lv, -1, 3) && level_blocks_sight(lv, lv->w, 3));   /* fora da grade para tudo */
    n = find_path(lv, pt(2.5f, 3.5f), pt(4.5f, 3.5f), path, PATH_MAX_LEN);
    ok = n > 0;
    for (i = 0; i < n; i++)
        if ((int)floorf(path[i].x) == 3 && (int)floorf(path[i].y) == 3) ok = 0;
    CHECK(ok);                                                            /* a BFS contorna o buraco */
    CHECK(lv->tiles[2][1] == TILE_FLOOR && lv->tiles[4][4] == TILE_FLOOR); /* @ e inimigo continuam chao */
    {
        Vec2 q = pt(3.5f, 3.5f);                                          /* empurrado para fora do vazio */
        resolve_circle_level(&q, 0.35f, lv);
        CHECK(lv->tiles[(int)floorf(q.y)][(int)floorf(q.x)] != TILE_VOID);
    }
    CHECK(load_text("#@?#\n") == 0);                                      /* outro caractere ainda e erro */

    /* faca: '5' no chao e 'F' inimigo */
    CHECK(load_text("#@5F#\n") == 1);
    CHECK(g.pickupCount == 1 && g.pickups[0].weapon == WEAPON_KNIFE);
    CHECK(g.enemyCount == 1 && g.enemies[0].weapon == WEAPON_KNIFE);

    /* ---------- janela (%): barra o movimento, deixa passar tiro, visao e arremesso ---------- */
    CHECK(load_text("##########\n"
                    "#@..%...T#\n"
                    "##########\n") == 1);
    CHECK(lv->tiles[1][4] == TILE_WINDOW);
    CHECK(level_is_solid(lv, 4, 1) && !level_blocks_sight(lv, 4, 1));
    CHECK(line_of_sight(lv, pt(1.5f, 1.5f), pt(8.5f, 1.5f)));             /* ve atraves */
    CHECK(!line_clear(lv, pt(1.5f, 1.5f), pt(8.5f, 1.5f)));               /* nao passa andando */
    CHECK(raycast_shot(lv, pt(1.5f, 1.5f), pt(1, 0), 20.0f).x > 8.9f);     /* bala vai ate a parede */
    CHECK(close_to(raycast_level(lv, pt(1.5f, 1.5f), pt(1, 0), 20.0f).x, 4.0f, 0.01f));
    CHECK(raycast_throw(lv, pt(1.5f, 1.5f), pt(1, 0), 20.0f).x > 8.9f);    /* arremesso passa */
    CHECK(find_path(lv, pt(1.5f, 1.5f), pt(8.5f, 1.5f), path, PATH_MAX_LEN) == 0);   /* BFS nao atravessa */
    {
        Vec2 q = pt(4.5f, 1.5f);                                          /* empurrado para fora da janela */
        resolve_circle_level(&q, 0.35f, lv);
        CHECK(lv->tiles[(int)floorf(q.y)][(int)floorf(q.x)] != TILE_WINDOW);
    }
    /* arma arremessada atravessa a janela e cai do outro lado (o inimigo esta fora da reta) */
    CHECK(load_text("##########\n"
                    "#@..%....#\n"
                    "#.......T#\n"
                    "##########\n") == 1);
    memset(g.bullets, 0, sizeof g.bullets);
    g.pickupCount = 0;
    g.player.pos = lv->playerSpawn; g.player.radius = 0.35f; g.player.alive = 1;
    g.player.action = ACTION_NONE; g.player.weapon = WEAPON_BAT;
    weapon_throw(&g.player, pt(8.5f, 1.5f), 1);
    for (i = 0; i < 60; i++) bullets_update(0.05f);
    CHECK(g.pickupCount == 1 && g.pickups[0].pos.x > 5.0f);
    /* parede logo depois da janela: a arma nao pode parar dentro dela, volta para antes */
    CHECK(load_text("#######\n"
                    "#@..%##\n"
                    "#....T#\n"
                    "#######\n") == 1);
    memset(g.bullets, 0, sizeof g.bullets);
    g.pickupCount = 0;
    g.player.pos = lv->playerSpawn; g.player.weapon = WEAPON_BAT;
    weapon_throw(&g.player, pt(5.5f, 1.5f), 1);
    for (i = 0; i < 60; i++) bullets_update(0.05f);
    CHECK(g.pickupCount == 1 &&
          lv->tiles[(int)floorf(g.pickups[0].pos.y)][(int)floorf(g.pickups[0].pos.x)] == TILE_FLOOR);

    if (failures == 0) printf("testes de cenario passaram\n");
    return failures != 0;
}
