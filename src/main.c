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
#define SETTINGS_FILE "config.txt"   /* teclas e acessibilidade (settings.c); fica ao lado do jogo */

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

/* ---------- captura de tela (so para os testes visuais e o relatorio) ----------
 * jogo.exe --shot arq.tga [--fase N] [--estado N] [--arma N] [--pontos N] [--mouse X Y] [--frames F]
 * Abre direto na fase N (sem menu), ajusta o estado (0 menu, 1 jogando, 2 morto, 3 fase concluida,
 * 4 vitoria), a arma do jogador (WeaponType) e o mouse; depois de F quadros salva o quadro em TGA
 * e fecha. Sem --shot, nada disso existe. */
static const char *shotFile = NULL;
static int shotFrames = 90, shotCount = 0, shotMouseX = -1, shotMouseY = -1;
static unsigned char shotBuf[2560 * 1600 * 4];

static void on_mouse_move(int x, int y);

static void save_shot(const char *path)
{
    int w = glutGet(GLUT_WINDOW_WIDTH), h = glutGet(GLUT_WINDOW_HEIGHT), i;
    unsigned char head[18] = { 0 };
    FILE *f;

    if ((size_t)w * (size_t)h * 4 > sizeof shotBuf) return;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, shotBuf);
    f = fopen(path, "wb");
    if (!f) return;
    head[2] = 2; head[12] = (unsigned char)(w & 255); head[13] = (unsigned char)(w >> 8);
    head[14] = (unsigned char)(h & 255); head[15] = (unsigned char)(h >> 8); head[16] = 32; head[17] = 8;
    fwrite(head, 1, 18, f);
    for (i = 0; i < w * h; i++) {                    /* RGBA -> BGRA, de baixo para cima como o glReadPixels */
        unsigned char *p = &shotBuf[i * 4], bgra[4];
        bgra[0] = p[2]; bgra[1] = p[1]; bgra[2] = p[0]; bgra[3] = 255;
        fwrite(bgra, 1, 4, f);
    }
    fclose(f);
}

static int weapon_full_ammo(WeaponType w)
{
    return w == WEAPON_PISTOL ? PISTOL_AMMO : w == WEAPON_SHOTGUN ? SHOTGUN_AMMO : w == WEAPON_RIFLE ? RIFLE_AMMO : 0;
}

/* Le os argumentos --shot e companhia (depois do glutInit e do render_init). */
static void parse_shot_args(int argc, char **argv)
{
    int i, fase = 0, estado = -1, arma = -1, pontos = -1;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--shot") && i + 1 < argc)        shotFile = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) shotFrames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--fase") && i + 1 < argc)   fase = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--estado") && i + 1 < argc) estado = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--arma") && i + 1 < argc)   arma = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--pontos") && i + 1 < argc) pontos = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--cor") && i + 1 < argc)    cfg.colorMode = atoi(argv[++i]) % COLOR_MODES;
        else if (!strcmp(argv[i], "--tamanho") && i + 1 < argc) cfg.uiSize = atoi(argv[++i]) % 3;
        else if (!strcmp(argv[i], "--anel"))                   cfg.enemyRing = 1;
        else if (!strcmp(argv[i], "--sel") && i + 1 < argc)    g.optSel = g.pauseSel = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--mouse") && i + 2 < argc) { shotMouseX = atoi(argv[i + 1]); shotMouseY = atoi(argv[i + 2]); i += 2; }
    }
    if (!shotFile) return;
    if (fase > 0) game_start_level(fase - 1);
    if (arma >= 0 && arma < WEAPON_COUNT) { g.player.weapon = (WeaponType)arma; g.player.ammo = weapon_full_ammo((WeaponType)arma); }
    if (pontos >= 0) g.score = pontos;
    if (estado >= 0) g.state = (GameState)estado;
    if (g.state == STATE_OPTIONS) g.optionsReturn = fase > 0 ? STATE_PAUSED : STATE_MENU;
}

/* ---------- callbacks do GLUT ---------- */

static void on_display(void)
{
    render();
    if (shotFile) {
        shotCount++;
        if (shotCount == 2 && shotMouseX >= 0) on_mouse_move(shotMouseX, shotMouseY);
        if (shotCount >= shotFrames) { save_shot(shotFile); exit(0); }
    }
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
    {   /* o cursor do sistema some durante o jogo: a mira do ui.c o substitui */
        static int hidden = -1;
        int hide = (g.state == STATE_PLAYING && ui_ready());
        if (hide != hidden) { glutSetCursor(hide ? GLUT_CURSOR_NONE : GLUT_CURSOR_LEFT_ARROW); hidden = hide; }
    }
    glutPostRedisplay();
    glutTimerFunc(FRAME_MS, on_timer, 0);
}

/* Uma tecla apertada (ASCII ou seta). Esc vale em qualquer estado; no menu de opcoes as
 * teclas vao para o proprio menu (que pode estar esperando a nova tecla de uma acao). */
static void key_pressed(unsigned char key)
{
    if (key == 27) {                      /* ESC: menu inicial sai; em jogo pausa; ver progress_escape */
        if (progress_escape()) glutLeaveMainLoop();
        return;
    }
    g.input.keys[key] = 1;
    if (g.state == STATE_OPTIONS) { options_key(key); return; }
    progress_key(key);                    /* menu, pausa, fase concluida, vitoria e R ao morrer */
    if (key == 't') g.showShotLines = !g.showShotLines;   /* so no quadro em que a tecla desce */
}

static void on_key_down(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    if (key >= 'A' && key <= 'Z') key = (unsigned char)(key + 32);  /* WASD com Caps Lock */
    key_pressed(key);
}

static void on_key_up(unsigned char key, int x, int y)
{
    (void)x; (void)y;
    if (key >= 'A' && key <= 'Z') key = (unsigned char)(key + 32);
    g.input.keys[key] = 0;
}

/* Setas: viram os codigos KEY_UP... (acima do ASCII), para o menu e para reconfigurar o movimento. */
static int special_code(int k)
{
    return k == GLUT_KEY_UP ? KEY_UP : k == GLUT_KEY_DOWN ? KEY_DOWN :
           k == GLUT_KEY_LEFT ? KEY_LEFT : k == GLUT_KEY_RIGHT ? KEY_RIGHT : 0;
}

static void on_special_down(int k, int x, int y)
{
    (void)x; (void)y;
    if (k == GLUT_KEY_SHIFT_L || k == GLUT_KEY_SHIFT_R) g.input.look = 1;   /* camera de olhar */
    if (special_code(k)) key_pressed((unsigned char)special_code(k));
}

static void on_special_up(int k, int x, int y)
{
    (void)x; (void)y;
    if (k == GLUT_KEY_SHIFT_L || k == GLUT_KEY_SHIFT_R) g.input.look = 0;
    if (special_code(k)) g.input.keys[special_code(k)] = 0;
}

static void on_mouse_move(int x, int y)
{
    g.input.mouseX = x;
    g.input.mouseY = y;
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
    {   /* a captura de tela (--shot) nao toca som */
        int i, shot = 0;
        for (i = 1; i < argc; i++) if (!strcmp(argv[i], "--shot")) shot = 1;
        if (!shot) audio_init();
    }
    atexit(audio_shutdown);               /* fecha o dispositivo de som ao sair, por qualquer caminho */
    g.showShotLines = 1;                  /* reta dos tiros comeca ligada; R nao muda a escolha */
    g.state = STATE_MENU;                 /* abre no menu de selecao de fase */
    parse_shot_args(argc, argv);          /* so com --shot: abre direto numa fase/estado */
    if (!shotFile) {
        settings_load(SETTINGS_FILE);     /* teclas e acessibilidade da ultima vez (se houver) */
        settings_path = SETTINGS_FILE;    /* a partir daqui, cada mudanca nas opcoes e gravada */
    }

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
