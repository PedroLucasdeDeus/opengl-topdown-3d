/* render.c - camera, iluminacao e desenho (bloco do Pedro A).
 * Versao minima: chao em grade, jogador como cubo e uma luz. A fase e os
 * modelos entram depois. */
#include <math.h>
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
            if (g.level.tiles[z][x] == TILE_WALL) continue;
            if ((x + z) & 1) glColor3f(0.16f, 0.12f, 0.24f);
            else             glColor3f(0.10f, 0.08f, 0.16f);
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

static void draw_doors(void)
{
    int i;
    glColor3f(0.0f, 0.85f, 0.95f);
    for (i = 0; i < g.level.doorCount; i++) {
        const Door *d = &g.level.doors[i];
        float cx = d->tx + 0.5f, cz = d->ty + 0.5f;
        if (d->open >= 0.5f) continue;     /* porta aberta: so um vao (animacao vem depois) */
        if (d->horizontal) draw_box(cx, cz, 1.0f, 1.2f, 0.2f);
        else               draw_box(cx, cz, 0.2f, 1.2f, 1.0f);
    }
}

static void draw_enemies(void)
{
    int i;
    for (i = 0; i < g.enemyCount; i++) {
        const Entity *e = &g.enemies[i];
        if (!e->alive) continue;
        glPushMatrix();
        glTranslatef(e->pos.x, 0.5f, e->pos.y);
        glRotatef(-e->angle * 57.29578f, 0, 1, 0);
        glColor3f(0.95f, 0.75f, 0.15f);
        glutSolidCube(0.7);
        glPopMatrix();
    }
}

static void draw_pickups(void)
{
    int i;
    for (i = 0; i < g.pickupCount; i++) {
        const Pickup *p = &g.pickups[i];
        if (!p->alive) continue;
        glColor3f(0.2f, 1.0f, 0.4f);
        draw_box(p->pos.x, p->pos.y, 0.4f, 0.15f, 0.4f);
    }
}

static void draw_player(void)
{
    glPushMatrix();
    glTranslatef(g.player.pos.x, 0.5f, g.player.pos.y);
    glRotatef(-g.player.angle * 57.29578f, 0, 1, 0);  /* angulo 0 = +x */
    glColor3f(1.0f, 0.2f, 0.6f);
    glutSolidCube(0.7);
    glPopMatrix();
}

void render(void)
{
    GLfloat lightPos[] = { g.player.pos.x, 6.0f, g.player.pos.y, 1.0f };
    GLfloat lightCol[] = { 1.0f, 0.4f, 0.8f, 1.0f };

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set_camera();

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);   /* depois do gluLookAt: fica no mundo */
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightCol);

    draw_floor();
    draw_walls();
    draw_doors();
    draw_pickups();
    draw_enemies();
    draw_player();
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
