/* render.c - camera, iluminacao e desenho (bloco do Pedro A).
 * Versao minima: chao em grade, jogador como cubo e uma luz. A fase e os
 * modelos entram depois. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

/* Camera inclinada que segue o jogador (visao de cima, olhando um pouco para frente). */
#define CAM_HEIGHT 14.0f
#define CAM_BACK    7.0f

static GLdouble mvMatrix[16], projMatrix[16];
static GLint    viewport[4];

void render_init(void)
{
    glClearColor(0.05f, 0.04f, 0.09f, 1.0f);
    glEnable(GL_DEPTH_TEST);          /* visibilidade: z-buffer */
    glEnable(GL_CULL_FACE);           /* visibilidade: back-face culling */
    glCullFace(GL_BACK);
    glShadeModel(GL_SMOOTH);

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);

    GLfloat ambient[] = { 0.25f, 0.20f, 0.35f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambient);
}

static void set_camera(void)
{
    int w = glutGet(GLUT_WINDOW_WIDTH), h = glutGet(GLUT_WINDOW_HEIGHT);
    if (h == 0) h = 1;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / h, 0.1, 100.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(g.player.pos.x, CAM_HEIGHT, g.player.pos.y + CAM_BACK,
              g.player.pos.x, 0.0,        g.player.pos.y,
              0.0, 1.0, 0.0);

    /* guarda as matrizes para o gluUnProject do mouse */
    glGetDoublev(GL_MODELVIEW_MATRIX, mvMatrix);
    glGetDoublev(GL_PROJECTION_MATRIX, projMatrix);
    glGetIntegerv(GL_VIEWPORT, viewport);
}

static void draw_floor(void)
{
    int x, z;
    glNormal3f(0, 1, 0);
    glBegin(GL_QUADS);
    for (z = 0; z < g.level.h; z++) {
        for (x = 0; x < g.level.w; x++) {
            const FloorInfo *fl;
            if (g.level.tiles[z][x] == TILE_WALL) continue;
            fl = floor_info(g.level.floorKind[z][x]);    /* cor do piso: depois vira textura */
            if ((x + z) & 1) glColor3fv(fl->colorA);
            else             glColor3fv(fl->colorB);
            glVertex3f((float)x,     0, (float)z);
            glVertex3f((float)x,     0, (float)z + 1);
            glVertex3f((float)x + 1, 0, (float)z + 1);
            glVertex3f((float)x + 1, 0, (float)z);
        }
    }
    glEnd();
}

/* Caixa com centro em (cx, cz), base no chao, tamanhos sx/sy/sz. */
static void draw_box(float cx, float cz, float sx, float sy, float sz)
{
    glPushMatrix();
    glTranslatef(cx, sy / 2, cz);
    glScalef(sx, sy, sz);
    glutSolidCube(1.0);
    glPopMatrix();
}

static void draw_walls(void)
{
    int x, z;
    glColor3f(0.30f, 0.18f, 0.48f);
    for (z = 0; z < g.level.h; z++)
        for (x = 0; x < g.level.w; x++)
            if (g.level.tiles[z][x] == TILE_WALL)
                draw_box(x + 0.5f, z + 0.5f, 1.0f, 1.6f, 1.0f);
}

/* ---------- modelos .obj ----------
 * O model.c le o arquivo (triangulos com cor chapada e normais); aqui cada modelo vira uma
 * display list do OpenGL, criada na primeira vez que e desenhado e reaproveitada depois.
 * Arquivo ausente ou invalido: avisa uma vez e quem chamou desenha a caixa de antes. */
#define MODEL_CACHE 32
typedef struct { const char *path; GLuint list; } ModelSlot;
static ModelSlot models[MODEL_CACHE];
static ModelData modelBuf;

static GLuint get_model(const char *path)
{
    int i, t, c;
    GLuint list;
    for (i = 0; i < MODEL_CACHE && models[i].path; i++)
        if (strcmp(models[i].path, path) == 0) return models[i].list;
    if (i == MODEL_CACHE) return 0;
    models[i].path = path;
    if (!model_parse(path, &modelBuf)) {
        fprintf(stderr, "modelo: nao abriu %s\n", path);
        return 0;
    }
    list = glGenLists(1);
    glNewList(list, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    for (t = 0; t < modelBuf.tris; t++) {
        glColor3fv(modelBuf.col[t]);
        for (c = 0; c < 3; c++) {
            glNormal3fv(&modelBuf.nor[t][c * 3]);
            glVertex3fv(&modelBuf.pos[t][c * 3]);
        }
    }
    glEnd();
    glEndList();
    models[i].list = list;
    return list;
}

/* Moveis do cenario: o modelo .obj da tabela (scenery.c) ou, sem ele, uma caixa de cor.
 * Modelo de 2 celulas (mesa, sofa, cama): duas celulas vizinhas com o mesmo movel formam uma
 * peca inteira; uma celula sobrando recebe o mesmo modelo espremido a meia largura. */
static unsigned char propDone[LEVEL_MAX_H][LEVEL_MAX_W];

static void draw_props(void)
{
    int x, z;
    memset(propDone, 0, sizeof propDone);
    for (z = 0; z < g.level.h; z++)
        for (x = 0; x < g.level.w; x++) {
            const PropInfo *pi;
            GLuint list;
            int kind;
            if (g.level.tiles[z][x] != TILE_PROP || propDone[z][x]) continue;
            kind = g.level.propKind[z][x];
            pi = prop_info(kind);
            list = pi->model ? get_model(pi->model) : 0;
            if (!list) {
                glColor3fv(pi->color);
                draw_box(x + 0.5f, z + 0.5f, pi->size, pi->height, pi->size);
                continue;
            }
            propDone[z][x] = 1;
            glPushMatrix();
            if (pi->span == 2 && x + 1 < g.level.w && g.level.tiles[z][x + 1] == TILE_PROP &&
                g.level.propKind[z][x + 1] == kind && !propDone[z][x + 1]) {
                propDone[z][x + 1] = 1;
                glTranslatef(x + 1.0f, 0.0f, z + 0.5f);          /* as duas celulas */
            } else {
                glTranslatef(x + 0.5f, 0.0f, z + 0.5f);
                if (pi->span == 2) glScalef(0.5f, 1.0f, 1.0f);   /* celula sozinha */
            }
            glCallList(list);
            glPopMatrix();
        }
}

/* Folha da porta girando em torno da dobradica (uma ponta da celula), ate 90 graus para
 * o lado 'side'. glRotatef em Y leva +x para (cos, 0, -sen): por isso o sinal muda
 * entre a porta horizontal (folha ao longo de x) e a vertical (folha ao longo de z). */
static void draw_doors(void)
{
    int i;
    glColor3f(0.0f, 0.85f, 0.95f);
    for (i = 0; i < g.level.doorCount; i++) {
        const Door *d = &g.level.doors[i];
        float swing = d->open * 90.0f * (d->side ? d->side : 1);
        glPushMatrix();
        if (d->horizontal) {
            glTranslatef((float)d->tx, 0.0f, d->ty + 0.5f);   /* dobradica na ponta esquerda */
            glRotatef(-swing, 0, 1, 0);
            draw_box(0.5f, 0.0f, 1.0f, 1.2f, 0.12f);
        } else {
            glTranslatef(d->tx + 0.5f, 0.0f, (float)d->ty);   /* dobradica na ponta de cima */
            glRotatef(swing, 0, 1, 0);
            draw_box(0.0f, 0.5f, 0.12f, 1.2f, 1.0f);
        }
        glPopMatrix();
    }
}

static void weapon_color(WeaponType w)
{
    switch (w) {
    case WEAPON_BAT:     glColor3f(0.65f, 0.42f, 0.20f); break;
    case WEAPON_PISTOL:  glColor3f(0.75f, 0.75f, 0.80f); break;
    case WEAPON_SHOTGUN: glColor3f(0.70f, 0.15f, 0.10f); break;
    case WEAPON_RIFLE:   glColor3f(0.20f, 0.45f, 0.20f); break;
    default:             glColor3f(1.0f, 0.85f, 0.70f);  break;
    }
}

/* Modelo da arma (assets/models), deitado de lado para se ver o perfil de cima, com o
 * comprimento ao longo de x. Devolve 0 se a arma nao tem modelo (quem chama desenha a caixa).
 * Para uma arma nova: a linha dela aqui, na ordem do enum WeaponType. */
static const char *WEAPON_MODEL[] = {
    NULL,                           /* WEAPON_NONE (punho) */
    "assets/models/taco.obj",       /* WEAPON_BAT */
    "assets/models/pistola.obj",    /* WEAPON_PISTOL */
    "assets/models/escopeta.obj",   /* WEAPON_SHOTGUN */
    "assets/models/rifle.obj",      /* WEAPON_RIFLE */
};

static int draw_weapon_model(WeaponType w)
{
    GLuint list = (w > WEAPON_NONE && w <= WEAPON_RIFLE) ? get_model(WEAPON_MODEL[w]) : 0;
    if (!list) return 0;
    glPushMatrix();
    glRotatef(90.0f, 1, 0, 0);
    glCallList(list);
    glPopMatrix();
    return 1;
}

/* Arma na mao: o modelo na frente do corpo (o sistema ja esta girado pela mira). */
static void draw_held_weapon(WeaponType w)
{
    if (w == WEAPON_NONE) return;
    glPushMatrix();
    glTranslatef(0.45f, 0.0f, 0.0f);
    if (!draw_weapon_model(w)) {
        glScalef(0.35f, 0.15f, 0.15f);
        weapon_color(w);
        glutSolidCube(1.0);
    }
    glPopMatrix();
}

static void draw_enemies(void)
{
    int i;
    for (i = 0; i < g.enemyCount; i++) {
        const Entity *e = &g.enemies[i];
        if (!e->alive) continue;
        glPushMatrix();
        if (e->state == AI_STUNNED) {
            /* derrubado: deitado no chao e mais escuro */
            glTranslatef(e->pos.x, 0.12f, e->pos.y);
            glRotatef(-e->angle * 57.29578f, 0, 1, 0);
            glColor3f(0.55f, 0.42f, 0.10f);
            glScalef(1.0f, 0.35f, 1.0f);
            glutSolidCube(0.7);
        } else {
            glTranslatef(e->pos.x, 0.5f, e->pos.y);
            glRotatef(-e->angle * 57.29578f, 0, 1, 0);
            glColor3f(0.95f, 0.75f, 0.15f);
            glutSolidCube(0.7);
            draw_held_weapon(e->weapon);
        }
        glPopMatrix();
    }
}

static void draw_pickups(void)
{
    int i;
    for (i = 0; i < g.pickupCount; i++) {
        const Pickup *p = &g.pickups[i];
        if (!p->alive) continue;
        glPushMatrix();
        glTranslatef(p->pos.x, 0.08f, p->pos.y);
        glScalef(1.3f, 1.3f, 1.3f);                  /* um pouco maior, para se achar no chao */
        if (!draw_weapon_model(p->weapon)) {
            weapon_color(p->weapon);
            draw_box(0.0f, 0.0f, 0.4f, 0.15f, 0.4f);
        }
        glPopMatrix();
    }
}

static void draw_player(void)
{
    const Entity *pl = &g.player;
    float height = 1.0f;

    if (!pl->alive) return;
    glPushMatrix();
    glColor3f(1.0f, 0.2f, 0.6f);
    if (pl->action == ACTION_EXECUTE) {
        /* gancho de animacao: progresso de 0 a 1. Por enquanto, agachado e piscando. */
        float progress = 1.0f - pl->actionTimer / pl->actionDuration;
        height = 0.6f;
        if (fmodf(progress * 8.0f, 1.0f) < 0.5f) glColor3f(1.0f, 1.0f, 1.0f);
    }
    glTranslatef(pl->pos.x, 0.35f * height + 0.15f, pl->pos.y);
    glRotatef(-pl->angle * 57.29578f, 0, 1, 0);  /* angulo 0 = +x */
    glPushMatrix();
    glScalef(1.0f, height, 1.0f);
    glutSolidCube(0.7);
    glPopMatrix();
    draw_held_weapon(pl->weapon);
    glPopMatrix();
}

/* Golpes: a reta do disparo (linha sem iluminacao) e o objeto que corre por ela.
 * Rosa = do jogador, laranja = de inimigo. */
static void side_color(const Bullet *b, float k)
{
    if (b->fromPlayer) glColor3f(1.0f * k, 0.2f * k, 0.6f * k);
    else               glColor3f(1.0f * k, 0.5f * k, 0.1f * k);
}

/* Tamanho desenhado da bala (retangulo), independente do raio de colisao. */
#define BULLET_DRAW_LEN  0.30f
#define BULLET_DRAW_WID  0.08f

#define SHOT_HEIGHT 1.0f     /* altura em que a bala e desenhada */

static void draw_shots(void)
{
    int i;
    float h;
    for (i = 0; i < MAX_BULLETS; i++) {
        const Bullet *b = &g.bullets[i];
        if (!b->alive || b->delay > 0) continue;     /* bala atrasada ainda nao saiu */

        if (b->kind == SHOT_MELEE) {
            glPushMatrix();
            glTranslatef(b->pos.x, 0.5f, b->pos.y);
            glRotatef(-b->angle * 57.29578f, 0, 1, 0);
            glScalef(b->halfLen * 2, 0.4f, MELEE_HALF_WID * 2);
            if (b->effect == EFFECT_STUN) glColor3f(0.4f, 0.8f, 1.0f);
            else                          side_color(b, 1.0f);
            glutSolidCube(1.0);
            glPopMatrix();
            continue;
        }

        /* a bala voa na altura do peito, acima dos moveis baixos (a mais alta, o balcao, tem
         * 0.9): so assim se ve que ela passa POR CIMA e nao "atravessa" o movel. A arma
         * arremessada voa baixo, pois para no primeiro movel. */
        h = b->kind == SHOT_BULLET ? SHOT_HEIGHT : 0.5f;

        if (g.showShotLines) {                       /* reta do tiro (tecla T) */
            glDisable(GL_LIGHTING);
            side_color(b, b->kind == SHOT_THROWN ? 0.5f : 1.0f);
            glBegin(GL_LINES);
            glVertex3f(b->origin.x, h, b->origin.y);
            glVertex3f(b->end.x,    h, b->end.y);
            glEnd();
            glEnable(GL_LIGHTING);
        }

        glPushMatrix();
        glTranslatef(b->pos.x, h, b->pos.y);
        if (b->kind == SHOT_BULLET) {
            /* tracante: caixa alongada na direcao do voo, sem luz (cor cheia, sempre visivel).
             * So o desenho; a colisao continua sendo o circulo BULLET_RADIUS. */
            glRotatef(-b->angle * 57.29578f, 0, 1, 0);
            glScalef(BULLET_DRAW_LEN, BULLET_DRAW_WID, BULLET_DRAW_WID);
            glDisable(GL_LIGHTING);
            glColor3f(1.0f, 0.95f, 0.55f);
            glutSolidCube(1.0);
            glEnable(GL_LIGHTING);
        } else {
            glRotatef(g.time * 720.0f, 0, 1, 0);     /* arma girando no ar */
            if (!draw_weapon_model(b->weapon)) {
                glScalef(THROW_RADIUS * 2.6f, 0.12f, THROW_RADIUS);
                weapon_color(b->weapon);
                glutSolidCube(1.0);
            }
        }
        glPopMatrix();
    }
}

static const char *weapon_name(WeaponType w)
{
    switch (w) {
    case WEAPON_BAT:     return "Taco";
    case WEAPON_PISTOL:  return "Pistola";
    case WEAPON_SHOTGUN: return "Escopeta";
    case WEAPON_RIFLE:   return "Rifle";
    default:             return "Punhos";
    }
}

/* ---------- texto 2D (HUD, menu e telas de fim) ---------- */

/* Liga a projecao ortografica em pixels (origem embaixo a esquerda), sem luz e sem z-buffer. */
static void begin_2d(int w, int h)
{
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

static void end_2d(void)
{
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

static void draw_text(int x, int y, float r, float gr, float b, const char *s)
{
    glColor3f(r, gr, b);
    glRasterPos2i(x, y);
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char *)s);
}

/* Largura do texto em pixels, para centralizar. */
static int text_width(const char *s)
{
    return glutBitmapLength(GLUT_BITMAP_HELVETICA_18, (const unsigned char *)s);
}

static void draw_centered(int w, int y, float r, float gr, float b, const char *s)
{
    draw_text((w - text_width(s)) / 2, y, r, gr, b, s);
}

/* Escurece a cena atras das telas de fim para o texto ler bem. */
static void dim_screen(int w, int h)
{
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.65f);
    glBegin(GL_QUADS);
    glVertex2i(0, 0); glVertex2i(w, 0); glVertex2i(w, h); glVertex2i(0, h);
    glEnd();
    glDisable(GL_BLEND);
}

static void draw_hud(void)
{
    char buf[128];
    int w = glutGet(GLUT_WINDOW_WIDTH), h = glutGet(GLUT_WINDOW_HEIGHT);
    const Entity *pl = &g.player;

    if (weapon_is_ranged(pl->weapon))
        snprintf(buf, sizeof buf, "Arma: %s (%d)   Pontos: %d", weapon_name(pl->weapon), pl->ammo, g.score);
    else
        snprintf(buf, sizeof buf, "Arma: %s   Pontos: %d", weapon_name(pl->weapon), g.score);

    begin_2d(w, h);
    draw_text(12, h - 26, 1.0f, 1.0f, 1.0f, buf);

    snprintf(buf, sizeof buf, "Fase %d - %s   Inimigos: %d/%d", g.levelIndex + 1,
             level_name(g.levelIndex), enemies_alive(), g.enemyCount);
    draw_text(12, h - 52, 0.8f, 0.8f, 1.0f, buf);

    if (g.state == STATE_DEAD) {
        dim_screen(w, h);
        draw_centered(w, h / 2 + 20, 1.0f, 0.3f, 0.3f, "Voce morreu");
        draw_centered(w, h / 2 - 12, 1.0f, 1.0f, 1.0f, "R para reiniciar a fase   |   M para o menu");
    } else if (g.state == STATE_LEVEL_CLEAR) {
        snprintf(buf, sizeof buf, "Fase %d concluida!   Pontos: %d", g.levelIndex + 1, g.score);
        dim_screen(w, h);
        draw_centered(w, h / 2 + 20, 0.2f, 1.0f, 1.0f, buf);
        draw_centered(w, h / 2 - 12, 1.0f, 1.0f, 1.0f, "Enter para a proxima fase   |   M para o menu");
    } else if (g.state == STATE_WIN) {
        snprintf(buf, sizeof buf, "Voce venceu!   Pontos: %d", g.score);
        dim_screen(w, h);
        draw_centered(w, h / 2 + 20, 1.0f, 0.8f, 0.2f, buf);
        draw_centered(w, h / 2 - 12, 1.0f, 1.0f, 1.0f, "Enter para voltar ao menu");
    }
    end_2d();
}

/* Menu de selecao de fase: lista as fases da tabela do progress.c. */
static void draw_menu(void)
{
    char buf[96];
    int i, w = glutGet(GLUT_WINDOW_WIDTH), h = glutGet(GLUT_WINDOW_HEIGHT);

    begin_2d(w, h);
    draw_centered(w, h - 140, 1.0f, 0.2f, 0.6f, "TOP-DOWN 3D");
    draw_centered(w, h - 175, 0.8f, 0.8f, 1.0f, "Escolha a fase");
    for (i = 0; i < level_count(); i++) {
        int sel = (i == g.menuSel);
        snprintf(buf, sizeof buf, "%s%d - %s", sel ? "> " : "  ", i + 1, level_name(i));
        if (sel) draw_centered(w, h - 230 - i * 34, 0.2f, 1.0f, 1.0f, buf);
        else     draw_centered(w, h - 230 - i * 34, 0.7f, 0.7f, 0.7f, buf);
    }
    draw_centered(w, 70, 0.6f, 0.6f, 0.6f, "W/S ou 1-9 escolhem   |   Enter comeca   |   Esc sai");
    end_2d();
}

void render(void)
{
    GLfloat lightPos[] = { g.player.pos.x, 6.0f, g.player.pos.y, 1.0f };
    GLfloat lightCol[] = { 1.0f, 0.4f, 0.8f, 1.0f };

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (g.state == STATE_MENU) { draw_menu(); return; }
    set_camera();

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);   /* depois do gluLookAt: fica no mundo */
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightCol);

    draw_floor();
    draw_walls();
    draw_doors();
    draw_props();
    draw_pickups();
    draw_enemies();
    draw_player();
    draw_shots();
    draw_hud();
}

/* Projeta o pixel do mouse no plano do chao (y = 0): raio do plano proximo ao distante. */
Vec2 screen_to_world(int mx, int my)
{
    GLdouble x0, y0, z0, x1, y1, z1;
    double wy = viewport[3] - my;   /* origem do GLUT e no topo; a do OpenGL, embaixo */
    Vec2 p = { g.player.pos.x, g.player.pos.y };

    gluUnProject(mx, wy, 0.0, mvMatrix, projMatrix, viewport, &x0, &y0, &z0);
    gluUnProject(mx, wy, 1.0, mvMatrix, projMatrix, viewport, &x1, &y1, &z1);

    if (fabs(y1 - y0) < 1e-9) return p;
    double t = y0 / (y0 - y1);
    p.x = (float)(x0 + t * (x1 - x0));
    p.y = (float)(z0 + t * (z1 - z0));
    return p;
}
