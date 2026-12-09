/* ui.c - interface 2D do jogo (menu, HUD, mira e telas de fim), no estilo neon do Hotline Miami.
 *
 * Tudo sai de UM spritesheet (assets/textures/ui.tga, gerado por modelos/ui_atlas.py): a fonte de
 * pixels 5x7 e os icones (armas, esquiva, caveira, mira...). Sao silhuetas brancas; cada uso pinta
 * o sprite com glColor e desenha antes uma copia preta deslocada, que e a sombra. A ampliacao usa
 * GL_NEAREST (sem suavizar) e escalas inteiras, para o pixel ficar nitido.
 * O tamanho da interface acompanha a altura da janela (UNIT = altura / 384, arredondado: 2 px em 768).
 * Sem o arquivo do atlas, o jogo roda sem interface (so a cena 3D).
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

#define GAME_TITLE "TOP-DOWN 3D"

/* ---------- spritesheet ---------- */
#define ATLAS_FILE "assets/textures/ui.tga"
#define ATLAS_W 256
#define ATLAS_H 128

typedef enum {                       /* na ordem em que estao no atlas (cantos em atlas_cell) */
    ICON_FIST, ICON_BAT, ICON_KNIFE, ICON_PISTOL, ICON_SHOTGUN, ICON_RIFLE, ICON_DODGE, ICON_SKULL,
    ICON_CROSS, ICON_ARROW, ICON_BULLET
} Icon;

static GLuint atlas;
static int    atlasOk = 0;

void ui_init(void)
{
    TexImage img;
    if (!tga_load(ATLAS_FILE, &img) || img.w != ATLAS_W || img.h != ATLAS_H) {
        fprintf(stderr, "ui: nao abriu %s, o jogo segue sem interface\n", ATLAS_FILE);
        return;
    }
    glGenTextures(1, &atlas);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba);
    atlasOk = 1;
}

/* ---------- desenho basico (projecao em pixels, origem em CIMA a esquerda) ---------- */

static int screenW, screenH, unit;
static const Palette *pal;          /* paleta do modo de cor atual (ver as cores do HUD mais abaixo) */

static void begin_ui(void)
{
    screenW = glutGet(GLUT_WINDOW_WIDTH);
    screenH = glutGet(GLUT_WINDOW_HEIGHT);
    unit = (screenH + 192) / 384 + (cfg.uiSize - 1);   /* 768 -> 2, 1080 -> 3, 1440 -> 4; opcao: -1, 0 ou +1 */
    if (unit < 1) unit = 1;
    pal = palette();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, screenW, screenH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

static void end_ui(void)
{
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

static void rect(float x, float y, float w, float h, float r, float g_, float b, float a)
{
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g_, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

/* Retangulo com degrade vertical (cima -> baixo). */
static void rect_gradient(float x, float y, float w, float h,
                          const float top[3], const float bottom[3])
{
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glColor3fv(top);    glVertex2f(x, y);         glVertex2f(x + w, y);
    glColor3fv(bottom); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

/* Pedaco do atlas (em pixels do atlas, origem em cima) desenhado em (x, y) com w x h pixels de tela. */
static void sprite(float x, float y, float w, float h, int ax, int ay, int aw, int ah,
                   float r, float g_, float b, float a)
{
    float u0 = (float)ax / ATLAS_W, u1 = (float)(ax + aw) / ATLAS_W;
    float v0 = 1.0f - (float)ay / ATLAS_H, v1 = 1.0f - (float)(ay + ah) / ATLAS_H;   /* v=1 e o topo */
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glColor4f(r, g_, b, a);
    glBegin(GL_QUADS);
    glTexCoord2f(u0, v0); glVertex2f(x, y);
    glTexCoord2f(u1, v0); glVertex2f(x + w, y);
    glTexCoord2f(u1, v1); glVertex2f(x + w, y + h);
    glTexCoord2f(u0, v1); glVertex2f(x, y + h);
    glEnd();
}

/* ---------- texto ---------- */

/* Cada letra ocupa 5 x 7 px do atlas, num passo de 6 px. So maiusculas (o texto e convertido). */
static int glyph_index(char c)
{
    int i = toupper((unsigned char)c);
    if (i < 32 || i > 127) i = '?';
    return i - 32;
}

static int text_width(const char *s, int scale)
{
    int n = (int)strlen(s);
    return n > 0 ? (n * 6 - 1) * scale : 0;
}

static void text_raw(float x, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    for (; *s; s++, x += 6 * scale) {
        int i;
        if (*s == ' ') continue;
        i = glyph_index(*s);
        sprite(x, y, 5 * scale, 7 * scale, (i % 16) * 8, (i / 16) * 8, 5, 7, r, g_, b, a);
    }
}

/* Texto com sombra preta deslocada (so cor, sem contorno: leitura limpa sobre qualquer cena). */
static void text(float x, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    text_raw(x + scale, y + scale, s, scale, 0.0f, 0.0f, 0.0f, a * 0.85f);
    text_raw(x, y, s, scale, r, g_, b, a);
}

static void text_center(float cx, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    text(cx - text_width(s, scale) / 2.0f, y, s, scale, r, g_, b, a);
}

/* Maior escala (ate 'base') em que o texto cabe em 90% da largura da janela. */
static int fit_scale(const char *s, int base)
{
    while (base > 1 && text_width(s, base) > screenW * 9 / 10) base--;
    return base;
}

static void draw_icon(Icon id, float x, float y, float size, float r, float g_, float b, float a)
{
    int ax = (id < 8 ? id : id - 8) * 32, ay = id < 8 ? 64 : 96;
    sprite(x + size / 16.0f, y + size / 16.0f, size, size, ax, ay, 32, 32, 0.0f, 0.0f, 0.0f, a * 0.85f);   /* sombra */
    sprite(x, y, size, size, ax, ay, 32, 32, r, g_, b, a);
}

/* ---------- cores neon ---------- */

static void hsv(float h, float s, float v, float out[3])
{
    float f, p, q, t;
    int i;
    h = h - floorf(h);
    i = (int)(h * 6.0f);
    f = h * 6.0f - (float)i;
    p = v * (1.0f - s); q = v * (1.0f - s * f); t = v * (1.0f - s * (1.0f - f));
    switch (i % 6) {
    case 0:  out[0] = v; out[1] = t; out[2] = p; break;
    case 1:  out[0] = q; out[1] = v; out[2] = p; break;
    case 2:  out[0] = p; out[1] = v; out[2] = t; break;
    case 3:  out[0] = p; out[1] = q; out[2] = v; break;
    case 4:  out[0] = t; out[1] = p; out[2] = v; break;
    default: out[0] = v; out[1] = p; out[2] = q; break;
    }
}

/* As tres cores do HUD vem da paleta do modo de cor escolhido nas opcoes (settings.c): PINK e a
 * do jogador, CYAN a de destaque e YELLOW a de realce. Os nomes ficam os do modo normal. */
#define COLOR3(c) (c)[0], (c)[1], (c)[2]
#define PINK   COLOR3(pal->player)
#define CYAN   COLOR3(pal->accent)
#define YELLOW COLOR3(pal->light)
#define WHITE  1.00f, 1.00f, 1.00f
#define GRAY   0.55f, 0.55f, 0.62f

/* Efeito que pisca: sempre aceso quando o jogador reduziu os efeitos (acessibilidade). */
static int flash_on(float period, float duty)
{
    return cfg.reduceFlash || fmodf(g.time, period) < period * duty;
}

/* ---------- HUD ---------- */

static Icon weapon_icon(WeaponType w)
{
    switch (w) {
    case WEAPON_BAT:     return ICON_BAT;
    case WEAPON_PISTOL:  return ICON_PISTOL;
    case WEAPON_SHOTGUN: return ICON_SHOTGUN;
    case WEAPON_RIFLE:   return ICON_RIFLE;
    case WEAPON_KNIFE:   return ICON_KNIFE;
    default:             return ICON_FIST;
    }
}

static const char *weapon_label(WeaponType w)
{
    switch (w) {
    case WEAPON_BAT:     return "TACO";
    case WEAPON_PISTOL:  return "PISTOLA";
    case WEAPON_SHOTGUN: return "ESCOPETA";
    case WEAPON_RIFLE:   return "RIFLE";
    case WEAPON_KNIFE:   return "FACA";
    default:             return "PUNHOS";
    }
}

/* Pontos ganhos aparecem como "+100" subindo ao lado do placar e sumindo. */
#define POPUPS 6
#define POPUP_LIFE 1.3f
static struct { int value; float age; } popups[POPUPS];
static int lastScore = -1;

static void update_popups(void)
{
    static float lastTime = 0.0f;
    float dt = g.time - lastTime;
    int i;
    lastTime = g.time;
    if (dt < 0.0f || dt > 0.5f) dt = 0.0f;
    for (i = 0; i < POPUPS; i++)
        if (popups[i].value) {
            popups[i].age += dt;
            if (popups[i].age > POPUP_LIFE) popups[i].value = 0;
        }
    if (lastScore >= 0 && g.score > lastScore) {
        for (i = 0; i < POPUPS; i++)
            if (!popups[i].value) { popups[i].value = g.score - lastScore; popups[i].age = 0.0f; break; }
    }
    lastScore = g.score;
}

static void hud_top_left(void)
{
    char buf[64];
    float m = 4.0f * unit, x = m, y = m;
    int i, bigW;

    text(x, y, "PONTOS", unit, CYAN, 1.0f);
    snprintf(buf, sizeof buf, "%d", g.score);
    y += 9.0f * unit;
    text(x, y, buf, 3 * unit, PINK, 1.0f);
    bigW = text_width(buf, 3 * unit);
    snprintf(buf, sizeof buf, "FASE %d - %s%s", g.levelIndex + 1, level_name(g.levelIndex),
             g.hardMode ? "  [DIFICIL]" : "");
    text(x, y + 25.0f * unit, buf, unit, WHITE, 0.9f);

    for (i = 0; i < POPUPS; i++) {                          /* "+100" sobe e some */
        float k, rise;
        if (!popups[i].value) continue;
        k = popups[i].age / POPUP_LIFE;
        rise = 14.0f * unit * k;
        snprintf(buf, sizeof buf, "+%d", popups[i].value);
        text(x + bigW + 5.0f * unit, y + 4.0f * unit - rise, buf, 2 * unit, YELLOW, 1.0f - k * k);
    }
}

static void hud_top_right(void)
{
    char buf[32];
    float m = 4.0f * unit, size = 13.0f * unit;
    int alive = enemies_alive(), total = g.enemyCount;
    int w;

    snprintf(buf, sizeof buf, "%d/%d", alive, total);
    w = text_width(buf, 3 * unit);
    if (alive) text(screenW - m - w, m + 2.0f * unit, buf, 3 * unit, WHITE, 1.0f);
    else       text(screenW - m - w, m + 2.0f * unit, buf, 3 * unit, CYAN, 1.0f);
    draw_icon(ICON_SKULL, screenW - m - w - size - 3.0f * unit, m, size, PINK, 1.0f);
    text(screenW - m - text_width("INIMIGOS", unit), m + 31.0f * unit, "INIMIGOS", unit, CYAN, 1.0f);
}

static void hud_bottom_left(void)
{
    const Entity *pl = &g.player;
    char buf[32];
    float m = 4.0f * unit, size = 24.0f * unit, y = screenH - m - 36.0f * unit;
    float tx = m + size + 4.0f * unit;

    draw_icon(weapon_icon(pl->weapon), m, y + 6.0f * unit, size, PINK, 1.0f);
    text(tx, y, weapon_label(pl->weapon), 2 * unit, CYAN, 1.0f);
    if (weapon_is_ranged(pl->weapon)) {
        int i, pips = pl->ammo < 12 ? pl->ammo : 12;
        snprintf(buf, sizeof buf, "%d", pl->ammo);
        if (pl->ammo > 0) {
            float blink = (pl->ammo <= 3 && !flash_on(0.25f, 0.5f)) ? 0.35f : 1.0f;
            text(tx, y + 15.0f * unit, buf, 3 * unit, YELLOW, blink);
            for (i = 0; i < pips; i++)
                draw_icon(ICON_BULLET, tx + text_width(buf, 3 * unit) + 4.0f * unit + i * 3.0f * unit,
                          y + 15.0f * unit, 10.0f * unit, YELLOW, 0.9f);
        } else {
            text(tx, y + 15.0f * unit, "VAZIA", 3 * unit, COLOR3(pal->bad), flash_on(0.33f, 0.6f) ? 1.0f : 0.4f);
        }
    }
}

static void hud_bottom_right(void)
{
    const Entity *pl = &g.player;
    float m = 4.0f * unit, size = 16.0f * unit, barW = 44.0f * unit, barH = 4.0f * unit;
    float x = screenW - m - barW, y = screenH - m - 26.0f * unit;
    float ready = pl->dodgeCooldown > 0.0f ? 1.0f - pl->dodgeCooldown / DODGE_COOLDOWN : 1.0f;
    int isReady = pl->dodgeCooldown <= 0.0f;

    if (isReady) draw_icon(ICON_DODGE, x - size - 2.0f * unit, y + 2.0f * unit, size, CYAN, 1.0f);
    else         draw_icon(ICON_DODGE, x - size - 2.0f * unit, y + 2.0f * unit, size, GRAY, 1.0f);
    if (isReady) text(x, y, "ESQUIVA", unit, CYAN, 1.0f);
    else         text(x, y, "ESQUIVA", unit, GRAY, 1.0f);
    rect(x - unit, y + 9.0f * unit, barW + 2 * unit, barH + 2 * unit, 0.0f, 0.0f, 0.0f, 0.8f);
    if (isReady) rect(x, y + 10.0f * unit, barW, barH, CYAN, 1.0f);
    else         rect(x, y + 10.0f * unit, barW * ready, barH, 0.45f, 0.45f, 0.55f, 1.0f);
    {   /* tecla */
        float kx = x, ky = y + 17.0f * unit;
        rect(kx, ky, 9.0f * unit, 9.0f * unit, 0.0f, 0.0f, 0.0f, 0.8f);
        if (isReady) rect(kx + unit, ky + unit, 7.0f * unit, 7.0f * unit, CYAN, 1.0f);
        else         rect(kx + unit, ky + unit, 7.0f * unit, 7.0f * unit, GRAY, 1.0f);
        text_raw(kx + 2.0f * unit, ky + unit, "E", unit, 0.0f, 0.0f, 0.0f, 1.0f);
    }
}

/* Mira no lugar do cursor (so durante o jogo; o main.c esconde o cursor do sistema). */
static void crosshair(void)
{
    float size = 12.0f * unit, x = (float)g.input.mouseX, y = (float)g.input.mouseY;
    draw_icon(ICON_CROSS, x - size / 2.0f, y - size / 2.0f, size, WHITE, 0.95f);
}

/* ---------- telas de fim (faixa colorida no meio, com tremida nas bordas das letras) ---------- */

static void banner(const char *title, const char *line2, const char *hint, float r, float g_, float b)
{
    int sc = fit_scale(title, 6 * unit);
    float bandH = 12.0f * unit + 7.0f * sc + (line2 ? 25.0f * unit : 0.0f), y = (screenH - bandH) / 2.0f;
    int glitch = !cfg.reduceFlash && fmodf(g.time, 1.6f) < 0.14f;   /* de vez em quando, a faixa "falha" */
    float jx = glitch ? (float)unit * (1 + (int)(g.time * 60.0f) % 3) : 0.0f;
    float cx = screenW / 2.0f;
    float hint_alpha = flash_on(1.0f, 0.7f) ? 1.0f : 0.45f;

    rect(0, 0, (float)screenW, (float)screenH, 0.0f, 0.0f, 0.0f, 0.6f);
    rect(0, y, (float)screenW, bandH, r * 0.55f, g_ * 0.55f, b * 0.55f, 0.92f);
    rect(0, y - 2.0f * unit, (float)screenW, 2.0f * unit, r, g_, b, 1.0f);
    rect(0, y + bandH, (float)screenW, 2.0f * unit, r, g_, b, 1.0f);
    if (glitch) {                                         /* copias deslocadas em ciano e rosa */
        text_raw(cx - text_width(title, sc) / 2.0f - jx, y + 6.0f * unit, title, sc, CYAN, 0.7f);
        text_raw(cx - text_width(title, sc) / 2.0f + jx, y + 6.0f * unit, title, sc, PINK, 0.7f);
    }
    text_center(cx, y + 6.0f * unit, title, sc, WHITE, 1.0f);
    if (line2) text_center(cx, y + 6.0f * unit + 7.0f * sc + 8.0f * unit, line2, 3 * unit, YELLOW, 1.0f);
    text_center(cx, y + bandH + 8.0f * unit, hint, 2 * unit, WHITE, hint_alpha);
}

static void state_screens(void)
{
    char buf[64];
    if (g.state == STATE_DEAD) {
        banner("VOCE MORREU", NULL, "R - TENTAR DE NOVO     M - MENU", COLOR3(pal->bad));
    } else if (g.state == STATE_LEVEL_CLEAR) {
        snprintf(buf, sizeof buf, "PONTOS: %d", g.score);
        banner("FASE CONCLUIDA", buf, "ENTER - PROXIMA FASE     M - MENU", COLOR3(pal->good));
    } else if (g.state == STATE_WIN) {
        snprintf(buf, sizeof buf, "PONTOS: %d", g.score);
        banner("VOCE VENCEU", buf, "ENTER - VOLTAR AO MENU", COLOR3(pal->gold));
    }
}

static void pause_panel(void);
static void options_panel(void);

void ui_hud(void)
{
    if (!atlasOk) return;
    update_popups();
    begin_ui();
    hud_top_left();
    hud_top_right();
    hud_bottom_left();
    hud_bottom_right();
    if (g.state == STATE_PLAYING) {
        crosshair();
        text_center(screenW / 2.0f, screenH - 6.0f * unit - 7.0f * unit, "ESC - PAUSA", unit, GRAY, 0.7f);
    }
    state_screens();
    if (g.state == STATE_PAUSED) pause_panel();
    if (g.state == STATE_OPTIONS) { rect(0, 0, (float)screenW, (float)screenH, 0.0f, 0.0f, 0.0f, 0.72f); options_panel(); }
    end_ui();
}

/* ---------- menu ---------- */

/* Faixas diagonais neon que correm devagar, sobre um degrade escuro: o fundo vivo do menu. */
static void menu_background(void)
{
    static const float top[3] = { 0.10f, 0.02f, 0.20f }, bottom[3] = { 0.01f, 0.01f, 0.06f };
    float t = g.time, stripe = 28.0f * unit, skew = (float)screenH * 0.5f;
    float scroll = fmodf(t * 18.0f * unit, stripe * 2.0f);
    float x;
    int k = 0;

    rect_gradient(0, 0, (float)screenW, (float)screenH, top, bottom);
    glDisable(GL_TEXTURE_2D);
    for (x = -skew - stripe * 2.0f + scroll; x < screenW + skew; x += stripe * 2.0f, k++) {
        float col[3];
        hsv((k % 2) ? 0.52f : 0.92f, 0.8f, 1.0f, col);
        glColor4f(col[0], col[1], col[2], 0.10f);
        glBegin(GL_QUADS);
        glVertex2f(x + skew, 0); glVertex2f(x + skew + stripe, 0);
        glVertex2f(x + stripe, (float)screenH); glVertex2f(x, (float)screenH);
        glEnd();
    }
}

void ui_menu(void)
{
    char buf[96];
    int i, sc, n = level_count();
    float cx, y, rowH, rowW, t = g.time;
    float c[3];

    if (!atlasOk) return;
    begin_ui();
    menu_background();

    cx = screenW / 2.0f;
    sc = fit_scale(GAME_TITLE, 5 * unit);
    hsv(0.92f + 0.05f * sinf(t * 1.5f), 0.85f, 1.0f, c);                 /* titulo: rosa que respira para o roxo */
    if (cfg.colorMode != 0) { c[0] = pal->player[0]; c[1] = pal->player[1]; c[2] = pal->player[2]; }   /* daltonismo: cor da paleta */
    {
        float jx = (!cfg.reduceFlash && fmodf(t, 2.2f) < 0.12f) ? 2.0f * unit : 0.0f;       /* falha rapida de vez em quando */
        text_raw(cx - text_width(GAME_TITLE, sc) / 2.0f + sc + jx, 20.0f * unit + sc, GAME_TITLE, sc, CYAN, 0.6f);
        text(cx - text_width(GAME_TITLE, sc) / 2.0f, 20.0f * unit, GAME_TITLE, sc, c[0], c[1], c[2], 1.0f);
    }
    text_center(cx, 20.0f * unit + 9.0f * sc, "ESCOLHA A FASE", 2 * unit, CYAN, 1.0f);

    rowH = 18.0f * unit;
    rowW = (float)screenW * 0.5f;
    y = 20.0f * unit + 9.0f * sc + 18.0f * unit;
    for (i = 0; i < n; i++) {
        int sel = (i == g.menuSel);
        float x = cx - rowW / 2.0f, ry = y + i * (rowH + 3.0f * unit);
        if (sel) rect(x, ry, rowW, rowH, PINK, 0.55f);
        else     rect(x, ry, rowW, rowH, 0.0f, 0.0f, 0.0f, 0.45f);
        if (sel) {
            rect(x, ry, 2.0f * unit, rowH, PINK, 1.0f);
            draw_icon(ICON_ARROW, x + 4.0f * unit + 1.5f * unit * sinf(t * 8.0f), ry + 3.0f * unit, 12.0f * unit, CYAN, 1.0f);
        }
        snprintf(buf, sizeof buf, "%d", i + 1);
        text(x + 20.0f * unit, ry + 2.0f * unit, buf, 2 * unit, sel ? 1.0f : 0.6f, sel ? 0.85f : 0.6f, sel ? 0.2f : 0.7f, 1.0f);
        snprintf(buf, sizeof buf, "%s", level_name(i));
        text(x + 42.0f * unit, ry + 2.0f * unit, buf, 2 * unit, sel ? 1.0f : 0.75f, sel ? 1.0f : 0.75f, sel ? 1.0f : 0.8f, 1.0f);
    }

    {
        const char *help = "W/S OU 1-9 ESCOLHEM   ENTER COMECA   O OPCOES   ESC SAI";
        text_center(cx, screenH - 14.0f * unit, help, fit_scale(help, unit * 2), GRAY, 1.0f);
    }
    end_ui();
}

int ui_ready(void) { return atlasOk; }

/* ---------- pausa e opcoes ---------- */

/* Linha de menu: rotulo a esquerda e valor a direita ('waiting' = esperando uma tecla: pisca). */
static void menu_row(float x, float y, float w, float h, int sel, int sc,
                     const char *label, const char *value, int waiting)
{
    float ty = y + (h - 7.0f * sc) / 2.0f;
    if (sel) { rect(x, y, w, h, PINK, 0.55f); rect(x, y, 2.0f * unit, h, PINK, 1.0f); }
    else       rect(x, y, w, h, 0.0f, 0.0f, 0.0f, 0.5f);
    if (sel) text(x + 6.0f * unit, ty, label, sc, WHITE, 1.0f);
    else     text(x + 6.0f * unit, ty, label, sc, 0.75f, 0.75f, 0.8f, 1.0f);
    if (value && value[0]) {
        float vx = x + w - 6.0f * unit - text_width(value, sc);
        if (waiting) text(vx, ty, value, sc, YELLOW, flash_on(0.5f, 0.6f) ? 1.0f : 0.5f);
        else         text(vx, ty, value, sc, CYAN, 1.0f);
    }
}

static void pause_panel(void)
{
    static const char *const ITEMS[] = { "CONTINUAR", "OPCOES", "REINICIAR FASE", "MENU PRINCIPAL" };
    int n = 4, i, tsc = fit_scale("PAUSA", 6 * unit), sc = 2 * unit;
    float rowH = 7.0f * sc + 6.0f * unit, gap = 3.0f * unit, w = screenW * 0.42f;
    float total = 7.0f * tsc + 12.0f * unit + n * (rowH + gap);
    float y = (screenH - total) / 2.0f, x = (screenW - w) / 2.0f;

    rect(0, 0, (float)screenW, (float)screenH, 0.0f, 0.0f, 0.0f, 0.65f);
    text_center(screenW / 2.0f, y, "PAUSA", tsc, PINK, 1.0f);
    y += 7.0f * tsc + 12.0f * unit;
    for (i = 0; i < n; i++)
        menu_row(x, y + i * (rowH + gap), w, rowH, i == g.pauseSel, sc, ITEMS[i], NULL, 0);
    {
        const char *help = "W/S ESCOLHE   ENTER CONFIRMA   ESC OU P CONTINUA";
        text_center(screenW / 2.0f, y + n * (rowH + gap) + 4.0f * unit, help, fit_scale(help, unit), GRAY, 1.0f);
    }
}

static void options_panel(void)
{
    static const char *const SAMPLE = "MOVER PARA ESQUERDA    APERTE UMA TECLA";
    char label[48], value[48];
    int n = options_rows(), i, tsc = 4 * unit, sc = unit * 3 / 2;
    float panelW = screenW * 0.86f, x = (screenW - panelW) / 2.0f, gap = unit, rowH, total, y;
    const char *help = "W/S ESCOLHE   A/D MUDA   ENTER ALTERA   ESC VOLTA";
    const char *msg = options_message();

    if (sc < 1) sc = 1;
    while (sc > 1 && text_width(SAMPLE, sc) + 12.0f * unit > panelW) sc--;
    for (;;) {                                           /* diminui ate caber na altura da janela */
        rowH = 7.0f * sc + 6.0f * unit;
        total = 7.0f * tsc + 8.0f * unit + n * (rowH + gap) + 18.0f * unit;
        if (total <= screenH - 6.0f * unit || sc <= 1) break;
        sc--;
    }
    y = (screenH - total) / 2.0f;
    if (y < 2.0f * unit) y = 2.0f * unit;
    text_center(screenW / 2.0f, y, "OPCOES", tsc, PINK, 1.0f);
    y += 7.0f * tsc + 8.0f * unit;
    for (i = 0; i < n; i++) {
        options_row_text(i, label, value, sizeof label);
        menu_row(x, y + i * (rowH + gap), panelW, rowH, i == g.optSel, sc, label, value, g.optCapture && i == g.optSel);
    }
    y += n * (rowH + gap) + 3.0f * unit;
    if (msg) text_center(screenW / 2.0f, y, msg, unit * 2, COLOR3(pal->bad), 1.0f);
    else     text_center(screenW / 2.0f, y, help, fit_scale(help, unit), GRAY, 1.0f);
}

void ui_options(void)
{
    if (!atlasOk) return;
    begin_ui();
    menu_background();
    options_panel();
    end_ui();
}
