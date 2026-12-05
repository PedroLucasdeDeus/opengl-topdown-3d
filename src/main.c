/* main.c - janela GLUT, loop do jogo e entrada (bloco do Pedro A). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

#define WINDOW_W 1024
#define WINDOW_H 768
#define FRAME_MS 16          /* ~60 quadros por segundo */
#define MAX_DT   0.05f       /* evita saltos grandes se a janela travar */

Game g;

static int lastTime = 0;

void game_start_level(int index)
{
    char path[64];
    snprintf(path, sizeof path, "assets/levels/fase%d.txt", index + 1);

    g.levelIndex = index;
    if (!level_load(&g.level, path)) {
        fprintf(stderr, "Nao foi possivel carregar a fase %d\n", index + 1);
        g.state = STATE_MENU;
        return;
    }
    memset(&g.player, 0, sizeof g.player);   /* comeca desarmado (WEAPON_NONE = punho) */
    memset(g.bullets, 0, sizeof g.bullets);
    g.player.pos = g.level.playerSpawn;
    g.player.radius = 0.35f;
    g.player.alive = 1;
    g.score = g.combo = 0;
    g.state = STATE_PLAYING;
}

void update(float dt)
{
    g.time += dt;
    if (g.state != STATE_PLAYING)
        return;
    doors_update(dt);                   /* antes do movimento: quem encosta abre a porta */
    player_update(dt);
    bullets_update(dt);
    enemies_update(dt);
}

/* ---------- callbacks do GLUT ---------- */

static void on_display(void)
{
    render();
    glutSwapBuffers();
}

static void on_reshape(int w, int h)
{
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
}

static void on_timer(int value)
{
    (void)value;
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastTime) / 1000.0f;
    lastTime = now;
    if (dt > MAX_DT) dt = MAX_DT;

    update(dt);
    glutPostRedisplay();
    glutTimerFunc(FRAME_MS, on_timer, 0);
}

static void on_key_down(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    if (key == 27) glutLeaveMainLoop();   /* ESC */
    if (key >= 'A' && key <= 'Z') key = (unsigned char)(key + 32);  /* WASD com Caps Lock */
    g.input.keys[key] = 1;
    if (key == 'r' && g.state == STATE_DEAD) game_start_level(g.levelIndex);  /* reinicia */
    if (key == 't') g.showShotLines = !g.showShotLines;   /* so no quadro em que a tecla desce */
}

static void on_key_up(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    if (key >= 'A' && key <= 'Z') key = (unsigned char)(key + 32);
    g.input.keys[key] = 0;
}

static void on_mouse_move(int x, int y)
{
    g.input.mouseWorld = screen_to_world(x, y);
}

static void on_mouse_button(int button, int state, int x, int y)
{
    int down = (state == GLUT_DOWN);
    if (button == GLUT_LEFT_BUTTON)  g.input.mouseLeft = down;
    if (button == GLUT_RIGHT_BUTTON) g.input.mouseRight = down;
    on_mouse_move(x, y);
}

int main(int argc, char **argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutCreateWindow("Top-down 3D");

    render_init();
    g.showShotLines = 1;                  /* reta dos tiros comeca ligada; R nao muda a escolha */
    game_start_level(0);

    glutDisplayFunc(on_display);
    glutReshapeFunc(on_reshape);
    glutKeyboardFunc(on_key_down);
    glutKeyboardUpFunc(on_key_up);
    glutIgnoreKeyRepeat(1);
    glutMouseFunc(on_mouse_button);
    glutMotionFunc(on_mouse_move);
    glutPassiveMotionFunc(on_mouse_move);

    lastTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(FRAME_MS, on_timer, 0);
    glutMainLoop();
    return 0;
}
