/* settings.c - opcoes do jogador: teclas reconfiguraveis, acessibilidade e o arquivo config.txt.
 *
 * Sem OpenGL (da para testar sem janela). O ui.c desenha o menu de opcoes a partir de
 * options_row_text; as teclas do menu entram por options_key (chamada pelo main.c).
 *
 * Teclas: cada acao do jogo (andar nas 4 direcoes, esquiva, executar/pegar) tem uma tecla em
 * cfg.keys; o resto do codigo pergunta action_down(ACT_...) em vez de ler 'w', 'e'... direto.
 * As setas chegam como codigos 128..131 (KEY_UP...: o GLUT as entrega por outra funcao).
 * Teclas reservadas (Esc, Enter, R, M, T, P) nao podem ser atribuidas: tem funcao fixa.
 * Se a tecla escolhida ja era de outra acao, as duas trocam de tecla (nunca fica sem tecla).
 *
 * Acessibilidade: paleta para daltonismo (as cores que importam no jogo: jogador, inimigo,
 * esquiva, tiros e HUD), anel no chao sob quem esta em campo (nao depende so da cor), efeitos
 * que piscam reduzidos e tamanho da interface.
 */
#include <stdio.h>
#include <string.h>
#include "game.h"

Settings cfg = { { 'w', 's', 'a', 'd', 'e', ' ' }, 0, 0, 0, 1 };
const char *settings_path = NULL;       /* arquivo gravado a cada mudanca (NULL = nao grava) */

static const char *msg = NULL;          /* aviso curto no menu de opcoes (ex.: tecla reservada) */
static float msgUntil = 0.0f;

/* ---------- paletas ---------- */

static const Palette PALETTES[COLOR_MODES] = {
    /* player           enemy             dodge             accent            light             bad               good              gold              enemyShot */
    { {1.00f,0.20f,0.60f}, {0.95f,0.75f,0.15f}, {0.60f,0.95f,1.00f}, {0.15f,0.90f,1.00f}, {1.00f,0.85f,0.20f}, {1.00f,0.10f,0.25f}, {0.10f,0.80f,1.00f}, {1.00f,0.75f,0.10f}, {1.00f,0.50f,0.10f} },  /* normal */
    { {0.25f,0.55f,1.00f}, {1.00f,0.80f,0.00f}, {0.80f,0.95f,1.00f}, {1.00f,0.85f,0.20f}, {1.00f,1.00f,1.00f}, {1.00f,0.75f,0.10f}, {0.30f,0.60f,1.00f}, {1.00f,1.00f,1.00f}, {1.00f,0.80f,0.00f} },  /* protanopia */
    { {0.20f,0.60f,1.00f}, {1.00f,0.85f,0.20f}, {0.80f,0.95f,1.00f}, {0.80f,0.90f,1.00f}, {1.00f,0.95f,0.60f}, {1.00f,0.70f,0.10f}, {0.30f,0.65f,1.00f}, {1.00f,1.00f,1.00f}, {1.00f,0.85f,0.20f} },  /* deuteranopia */
    { {1.00f,0.25f,0.30f}, {0.00f,0.85f,0.85f}, {1.00f,0.80f,0.80f}, {0.00f,0.85f,0.85f}, {1.00f,0.95f,0.90f}, {1.00f,0.20f,0.30f}, {0.00f,0.80f,0.80f}, {1.00f,0.90f,0.90f}, {0.00f,0.85f,0.85f} },  /* tritanopia */
    { {1.00f,1.00f,1.00f}, {1.00f,1.00f,0.00f}, {0.00f,1.00f,1.00f}, {1.00f,1.00f,0.00f}, {0.00f,1.00f,1.00f}, {1.00f,0.25f,0.25f}, {0.00f,1.00f,1.00f}, {1.00f,1.00f,0.00f}, {1.00f,0.60f,0.00f} },  /* alto contraste */
};
static const char *const COLOR_NAMES[COLOR_MODES] = { "NORMAL", "PROTANOPIA", "DEUTERANOPIA", "TRITANOPIA", "ALTO CONTRASTE" };
static const char *const SIZE_NAMES[3] = { "PEQUENO", "NORMAL", "GRANDE" };

const Palette *palette(void)
{
    int m = cfg.colorMode;
    return &PALETTES[(m >= 0 && m < COLOR_MODES) ? m : 0];
}

/* ---------- teclas ---------- */

int action_down(Action a)
{
    return g.input.keys[cfg.keys[a]];
}

static const unsigned char DEFAULT_KEYS[ACT_COUNT] = { 'w', 's', 'a', 'd', 'e', ' ' };

int key_is_reserved(unsigned char key)
{
    return key == 27 || key == 13 || key == 'r' || key == 'm' || key == 't' || key == 'p' || key == 'q';
}

void key_name(unsigned char key, char *out, int n)
{
    if      (key == ' ')       snprintf(out, n, "ESPACO");
    else if (key == KEY_UP)    snprintf(out, n, "SETA CIMA");
    else if (key == KEY_DOWN)  snprintf(out, n, "SETA BAIXO");
    else if (key == KEY_LEFT)  snprintf(out, n, "SETA ESQUERDA");
    else if (key == KEY_RIGHT) snprintf(out, n, "SETA DIREITA");
    else if (key > 32 && key < 127) snprintf(out, n, "%c", (key >= 'a' && key <= 'z') ? key - 32 : key);
    else                       snprintf(out, n, "TECLA %d", key);
}

/* Atribui a tecla a uma acao. 0 = tecla reservada (nada muda). Tecla ja usada: troca. */
int bind_key(Action a, unsigned char key)
{
    int i;
    if (key_is_reserved(key) || key == 0) return 0;
    for (i = 0; i < ACT_COUNT; i++)
        if (i != (int)a && cfg.keys[i] == key) { cfg.keys[i] = cfg.keys[a]; break; }
    cfg.keys[a] = key;
    return 1;
}

void settings_defaults(void)
{
    memcpy(cfg.keys, DEFAULT_KEYS, sizeof cfg.keys);
    cfg.colorMode = 0;
    cfg.enemyRing = 0;
    cfg.reduceFlash = 0;
    cfg.uiSize = 1;
    g.showShotLines = 1;
}

/* ---------- arquivo ---------- */

static const char *const KEY_FILE_NAMES[ACT_COUNT] = { "cima", "baixo", "esquerda", "direita", "esquiva", "executar" };

int settings_save(const char *path)
{
    FILE *f = fopen(path, "w");
    int i;
    if (!f) return 0;
    for (i = 0; i < ACT_COUNT; i++) fprintf(f, "%s=%d\n", KEY_FILE_NAMES[i], cfg.keys[i]);
    fprintf(f, "cor=%d\nanel=%d\npiscar=%d\ntamanho=%d\nlinhas=%d\n",
            cfg.colorMode, cfg.enemyRing, cfg.reduceFlash, cfg.uiSize, g.showShotLines);
    fclose(f);
    return 1;
}

/* Le o arquivo; valor invalido ou teclas repetidas: ignora o que nao serve. 0 = sem arquivo. */
int settings_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[96], name[32];
    int v, i, j, bad = 0;
    unsigned char keys[ACT_COUNT];

    if (!f) return 0;
    memcpy(keys, cfg.keys, sizeof keys);
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%31[a-z]=%d", name, &v) != 2) continue;
        for (i = 0; i < ACT_COUNT; i++)
            if (!strcmp(name, KEY_FILE_NAMES[i])) {
                if (v > 0 && v < 256 && !key_is_reserved((unsigned char)v)) keys[i] = (unsigned char)v;
                else bad = 1;
            }
        if (!strcmp(name, "cor") && v >= 0 && v < COLOR_MODES) cfg.colorMode = v;
        if (!strcmp(name, "anel"))   cfg.enemyRing = v != 0;
        if (!strcmp(name, "piscar")) cfg.reduceFlash = v != 0;
        if (!strcmp(name, "tamanho") && v >= 0 && v <= 2) cfg.uiSize = v;
        if (!strcmp(name, "linhas")) g.showShotLines = v != 0;
    }
    fclose(f);
    for (i = 0; i < ACT_COUNT; i++)
        for (j = i + 1; j < ACT_COUNT; j++)
            if (keys[i] == keys[j]) bad = 1;
    if (!bad) memcpy(cfg.keys, keys, sizeof keys);       /* arquivo com tecla repetida: fica o padrao */
    return 1;
}

static void autosave(void)
{
    if (settings_path) settings_save(settings_path);
}

/* ---------- menu de opcoes ---------- */

enum { ROW_COLOR = ACT_COUNT, ROW_RING, ROW_FLASH, ROW_SIZE, ROW_LINES, ROW_RESET, ROW_BACK, ROW_COUNT };

static const char *const ACTION_LABELS[ACT_COUNT] = {
    "MOVER PARA CIMA", "MOVER PARA BAIXO", "MOVER PARA ESQUERDA", "MOVER PARA DIREITA", "ESQUIVA", "EXECUTAR / PEGAR"
};

int options_rows(void) { return ROW_COUNT; }

const char *options_message(void)
{
    return (msg && g.time < msgUntil) ? msg : NULL;
}

void options_row_text(int i, char *label, char *value, int n)
{
    value[0] = '\0';
    if (i < ACT_COUNT) {
        snprintf(label, n, "%s", ACTION_LABELS[i]);
        if (g.optCapture && g.optSel == i) snprintf(value, n, "APERTE UMA TECLA");
        else key_name(cfg.keys[i], value, n);
        return;
    }
    switch (i) {
    case ROW_COLOR: snprintf(label, n, "MODO DE COR");          snprintf(value, n, "%s", COLOR_NAMES[cfg.colorMode]); break;
    case ROW_RING:  snprintf(label, n, "ANEL NOS PERSONAGENS"); snprintf(value, n, "%s", cfg.enemyRing ? "LIGADO" : "DESLIGADO"); break;
    case ROW_FLASH: snprintf(label, n, "EFEITOS PISCANDO");     snprintf(value, n, "%s", cfg.reduceFlash ? "REDUZIDOS" : "NORMAIS"); break;
    case ROW_SIZE:  snprintf(label, n, "TAMANHO DA INTERFACE"); snprintf(value, n, "%s", SIZE_NAMES[cfg.uiSize]); break;
    case ROW_LINES: snprintf(label, n, "LINHA DOS TIROS");      snprintf(value, n, "%s", g.showShotLines ? "LIGADA" : "DESLIGADA"); break;
    case ROW_RESET: snprintf(label, n, "RESTAURAR PADRAO"); break;
    default:        snprintf(label, n, "VOLTAR"); break;
    }
}

void options_open(GameState from)
{
    g.optionsReturn = from;
    g.state = STATE_OPTIONS;
    g.optSel = 0;
    g.optCapture = 0;
    msg = NULL;
}

static void options_close(void)
{
    g.optCapture = 0;
    g.state = g.optionsReturn;
    autosave();
}

/* Muda o valor da linha (dir = +1 ou -1). Linhas de tecla nao mudam por seta: so por Enter. */
static void change_row(int row, int dir)
{
    if (row == ROW_COLOR) cfg.colorMode = (cfg.colorMode + dir + COLOR_MODES) % COLOR_MODES;
    else if (row == ROW_RING)  cfg.enemyRing = !cfg.enemyRing;
    else if (row == ROW_FLASH) cfg.reduceFlash = !cfg.reduceFlash;
    else if (row == ROW_SIZE)  cfg.uiSize = (cfg.uiSize + dir + 3) % 3;
    else if (row == ROW_LINES) g.showShotLines = !g.showShotLines;
    else return;
    autosave();
}

static void activate_row(int row)
{
    if (row < ACT_COUNT)          { g.optCapture = 1; msg = NULL; }   /* o proximo toque vira a tecla */
    else if (row == ROW_RESET)    { settings_defaults(); autosave(); }
    else if (row == ROW_BACK)     options_close();
    else                          change_row(row, 1);
}

/* Teclas do menu de opcoes (estado STATE_OPTIONS). */
void options_key(unsigned char key)
{
    int confirm = (key == 13 || key == ' ');

    if (g.optCapture) {                                  /* esperando a nova tecla da acao escolhida */
        if (key == 27) { g.optCapture = 0; return; }
        if (bind_key((Action)g.optSel, key)) { g.optCapture = 0; autosave(); }
        else { msg = "TECLA RESERVADA"; msgUntil = g.time + 1.6f; }
        return;
    }
    if (key == 27) { options_close(); return; }
    if ((key == 'w' || key == KEY_UP) && g.optSel > 0) g.optSel--;
    else if ((key == 's' || key == KEY_DOWN) && g.optSel < ROW_COUNT - 1) g.optSel++;
    else if (key == 'a' || key == KEY_LEFT)  change_row(g.optSel, -1);
    else if (key == 'd' || key == KEY_RIGHT) change_row(g.optSel, 1);
    else if (confirm) activate_row(g.optSel);
}
