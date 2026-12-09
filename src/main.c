/* main.c - janela GLUT, loop do jogo e entrada (bloco do Pedro A). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

#define WINDOW_W 1024
#define WINDOW_H 768
#define FRAME_MS 16          /* ~60 quadros por segundo */
#define MAX_DT   0.05f       /* evita saltos grandes se a janela travar */

Game g;

static int lastTime = 0;

/* game_start_level e a progressao entre fases ficam no progress.c. */

void update(float dt)
{
    g.time += dt;
    audio_music(g.state == STATE_PLAYING);   /* musica so durante a fase; pausa nas outras telas */
    if (g.state != STATE_PLAYING)
        return;
    doors_update(dt);                   /* antes do movimento: quem encosta abre a porta */
    player_update(dt);
    bullets_update(dt);
    enemies_update(dt);
    progress_update();                  /* por ultimo: ve se acabaram os inimigos */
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

    /* a camera pode ter andado (Shift) com o mouse parado: refaz o ponto do chao sob ele */
    g.input.mouseWorld = screen_to_world(g.input.mouseX, g.input.mouseY);
    update(dt);
    glutPostRedisplay();
    glutTimerFunc(FRAME_MS, on_timer, 0);
}

static void on_key_down(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    if (key == 27) {                      /* ESC: no menu sai do jogo; nas outras telas volta ao menu */
        if (g.state == STATE_MENU) glutLeaveMainLoop();
        else g.state = STATE_MENU;
        return;
    }
    if (key >= 'A' && key <= 'Z') key = (unsigned char)(key + 32);  /* WASD com Caps Lock */
    g.input.keys[key] = 1;
    progress_key(key);                    /* menu, fase concluida, vitoria e R ao morrer */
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
    g.input.mouseX = x;
    g.input.mouseY = y;
    g.input.mouseWorld = screen_to_world(x, y);
}

/* Shift esquerdo ou direito: a freeglut o entrega como tecla especial */
static void on_special_down(int key, int x, int y)
{
    (void)x; (void)y;
    if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R) g.input.look = 1;
}

static void on_special_up(int key, int x, int y)
{
    (void)x; (void)y;
    if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R) g.input.look = 0;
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
    audio_init();
    atexit(audio_shutdown);               /* fecha o dispositivo de som ao sair, por qualquer caminho */
    g.showShotLines = 1;                  /* reta dos tiros comeca ligada; R nao muda a escolha */
    g.state = STATE_MENU;                 /* abre no menu de selecao de fase */

    glutDisplayFunc(on_display);
    glutReshapeFunc(on_reshape);
    glutKeyboardFunc(on_key_down);
    glutKeyboardUpFunc(on_key_up);
    glutSpecialFunc(on_special_down);
    glutSpecialUpFunc(on_special_up);
    glutIgnoreKeyRepeat(1);
    glutMouseFunc(on_mouse_button);
    glutMotionFunc(on_mouse_move);
    glutPassiveMotionFunc(on_mouse_move);

    lastTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(FRAME_MS, on_timer, 0);
    glutMainLoop();
    return 0;
}
