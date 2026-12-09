/* ui.c - interface 2D: menu, HUD, mira, pausa, opcoes e telas de fim.
 *
 * Visual de fita VHS. Tudo sai de um spritesheet (atlas de textura, assets/textures/ui.tga, gerado
 * por modelos/ui_atlas.py): fonte de pixels (bitmap font) 5x7, a mesma fonte inclinada e icones, em
 * silhuetas brancas pintadas com glColor. O resto e quadrilatero e leque de triangulos. Ampliacao
 * sem suavizacao, em escala inteira (unit); sem o atlas, o jogo roda sem interface.
 * Toda funcao de desenho fica entre begin_ui e end_ui, que montam a projecao 2D em pixels.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"

#define GAME_TITLE "DIALIN' DEADLINE"
#define PI_F 3.14159265f

/* ---------- spritesheet ---------- */
#define ATLAS_FILE "assets/textures/ui.tga"
#define ATLAS_W 256
#define ATLAS_H 256

/* Layout do atlas (256x256, y contado a partir de cima; ver o cabecalho do ui_atlas.py):
 *   fonte pequena: y 0..47, celulas 8x8, 16 por linha (usada direto em text_raw);
 *   icones 32x32: y 64 (8 primeiros do enum Icon) e y 96 (o resto);
 *   fonte de exibicao: celulas de 10x8 a partir de y = 128, 25 por linha, ASCII 32..127 (desenho 9x7).
 * A celula de um caractere c fica na linha/coluna (c - 32) / colunas e (c - 32) % colunas. */
#define DISP_Y0  128
#define DISP_CW  10
#define DISP_CH  8
#define DISP_COLS 25
#define DISP_ADV 8                   /* passo entre letras, em pixels do atlas */

typedef enum {                       /* na ordem em que estao no atlas (cantos em draw_icon) */
    ICON_FIST, ICON_BAT, ICON_KNIFE, ICON_PISTOL, ICON_SHOTGUN, ICON_RIFLE, ICON_DODGE, ICON_SKULL,
    ICON_CROSS, ICON_ARROW, ICON_BULLET
} Icon;

static GLuint atlas;            /* nome da textura do spritesheet */
static int    atlasOk = 0;      /* 0 = atlas nao carregou: todas as telas viram no-op */

/* Carrega o spritesheet como textura RGBA. GL_NEAREST (sem suavizar) mantem o pixel quadrado ao
 * ampliar; GL_CLAMP impede que o sprite vizinho "sangre" pela borda. */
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

/* ---------- cores ---------- */

/* Tres cores de destaque (RGB 0..1). No modo normal sao as da identidade (vermelho, verde acido, osso);
 * nos modos de acessibilidade (daltonismo e alto contraste) vem da paleta (settings.c), que ja foi
 * escolhida para cada tipo de visao. COLOR3 expande um vetor em tres argumentos r, g, b de glColor. */
static float cRed[3], cLime[3], cCream[3];
#define COLOR3(c) (c)[0], (c)[1], (c)[2]
#define C_RED    COLOR3(cRed)
#define C_LIME   COLOR3(cLime)
#define C_CREAM  COLOR3(cCream)
#define C_INK    0.06f, 0.02f, 0.09f
#define C_GRAY   0.62f, 0.57f, 0.66f

/* ---------- desenho basico (projecao em pixels, origem em CIMA a esquerda) ---------- */

/* screenW, screenH: tamanho da janela em pixels, relido a cada quadro em begin_ui.
 * unit: fator de escala da interface (1 "pixel de arte" = unit pixels de tela).
 * pal: paleta de cores do modo de cor atual (settings.c). */
static int screenW, screenH, unit;
static const Palette *pal;

/* Prepara o desenho 2D (HUD, menus) por cima da cena 3D: calcula a escala, escolhe as cores, desliga
 * luz, z-buffer e culling, liga o blending (alfa) e troca a projecao por uma ortografica em pixels. */
static void begin_ui(void)
{
    int k;
    screenW = glutGet(GLUT_WINDOW_WIDTH);
    screenH = glutGet(GLUT_WINDOW_HEIGHT);
    /* unit e a altura da janela dividida por 384 (arredondada): a interface acompanha o tamanho da
     * janela em passos inteiros, sem borrar os pixels. O ajuste do usuario soma -1, 0 ou +1. */
    unit = (screenH + 192) / 384 + (cfg.uiSize - 1);   /* 768 -> 2, 1080 -> 3, 1440 -> 4; opcao: -1, 0 ou +1 */
    if (unit < 1) unit = 1;
    pal = palette();
    if (cfg.colorMode == 0) {
        static const float RED[3] = { 1.00f, 0.22f, 0.27f }, LIME[3] = { 0.74f, 1.00f, 0.22f },
                           CREAM[3] = { 1.00f, 0.94f, 0.78f };
        for (k = 0; k < 3; k++) { cRed[k] = RED[k]; cLime[k] = LIME[k]; cCream[k] = CREAM[k]; }
    } else {
        for (k = 0; k < 3; k++) { cRed[k] = pal->player[k]; cLime[k] = pal->accent[k]; cCream[k] = pal->light[k]; }
    }
    glDisable(GL_LIGHTING);          /* a interface tem cor propria, sem iluminacao */
    glDisable(GL_DEPTH_TEST);        /* desenha por cima de tudo, na ordem das chamadas */
    glDisable(GL_CULL_FACE);         /* os quadrilateros inclinados podem ter qualquer orientacao */
    glEnable(GL_BLEND);              /* blending: cor final = cor * alfa + fundo * (1 - alfa) */
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();                  /* guarda a projecao 3D da cena para o end_ui restaurar */
    glLoadIdentity();
    /* projecao ortografica: 1 unidade = 1 pixel, x de 0 a screenW e y de 0 (topo) a screenH (base).
     * Passar bottom = screenH e top = 0 inverte o eixo y, dando a origem em cima a esquerda. */
    glOrtho(0, screenW, screenH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

/* Desfaz o begin_ui: devolve as matrizes e os estados que a cena 3D espera (luz, z-buffer, culling). */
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

/* Primitivas: retangulo cheio de cor (x, y = canto de cima a esquerda; w, h em pixels; a = alfa).
 * O "g_" evita o choque com a variavel global g (Game). */
static void rect(float x, float y, float w, float h, float r, float g_, float b, float a)
{
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g_, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

/* Barra inclinada: paralelogramo, ou seja, um retangulo com o topo (y) deslocado 'lean' pixels para a
 * direita e a base (y + h) no lugar. Da o ar de italico das placas e botoes. */
static void slant_bar(float x, float y, float w, float h, float lean, float r, float g_, float b, float a)
{
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g_, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x + lean, y); glVertex2f(x + w + lean, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

/* Quadrilatero com alfa diferente em cima e embaixo: a GPU interpola a cor entre os vertices, o que
 * faz o degrade (esfumaca as bordas da tela; usado na vinheta). fade_h faz o mesmo na horizontal. */
static void fade_v(float x, float y, float w, float h, float aTop, float aBottom, float r, float g_, float b)
{
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glColor4f(r, g_, b, aTop);    glVertex2f(x, y);         glVertex2f(x + w, y);
    glColor4f(r, g_, b, aBottom); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

static void fade_h(float x, float y, float w, float h, float aLeft, float aRight, float r, float g_, float b)
{
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glColor4f(r, g_, b, aLeft);  glVertex2f(x, y);     glVertex2f(x, y + h);
    glColor4f(r, g_, b, aRight); glVertex2f(x + w, y + h); glVertex2f(x + w, y);
    glEnd();
}

/* Disco: leque de triangulos (TRIANGLE_FAN) com centro (cx, cy) e 16 pontas na borda, 22,5 graus cada
 * (i * PI/8 rad); 17 vertices na borda fecham o circulo. */
static void disc(float cx, float cy, float rad, float r, float g_, float b, float a)
{
    int i;
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g_, b, a);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (i = 0; i <= 16; i++)
        glVertex2f(cx + cosf(i * PI_F / 8.0f) * rad, cy + sinf(i * PI_F / 8.0f) * rad);
    glEnd();
}

static void triangle(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g_, float b, float a)
{
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g_, b, a);
    glBegin(GL_TRIANGLES);
    glVertex2f(x0, y0); glVertex2f(x1, y1); glVertex2f(x2, y2);
    glEnd();
}

/* Pedaco do atlas (em pixels do atlas, origem em cima) desenhado em (x, y) com w x h pixels de tela.
 * E a base de todo texto e icone: um quadrilatero com o retangulo (ax, ay, aw, ah) do spritesheet
 * como textura. O sprite e branco com alfa; glColor com GL_MODULATE multiplica e pinta a silhueta. */
static void sprite(float x, float y, float w, float h, int ax, int ay, int aw, int ah,
                   float r, float g_, float b, float a)
{
    /* coordenadas de textura (u, v) vao de 0 a 1; u e a coluna dividida pela largura do atlas.
     * No OpenGL v = 0 e a linha de baixo da imagem, mas ay conta a partir de cima, entao v = 1 - ay/H. */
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

/* Numero pseudoaleatorio em 0..1 que depende so de n (mistura de bits, hash inteiro): mesma entrada,
 * mesma saida. Assim as gotas e o rasgo nao "tremem" de um quadro para o outro; so mudam com n. */
static float hash01(int n)
{
    unsigned x = (unsigned)n * 2654435761u;
    x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
    return (float)(x & 0xFFFF) / 65535.0f;
}

/* Efeito que pisca: aceso durante 'duty' (0..1) de cada 'period' segundos; sempre aceso quando o
 * jogador reduziu os efeitos piscantes (acessibilidade). */
static int flash_on(float period, float duty)
{
    return cfg.reduceFlash || fmodf(g.time, period) < period * duty;
}

/* ---------- texto ---------- */

/* Fonte de pixels (bitmap font) pequena: cada letra ocupa 5 x 7 px do atlas, num passo de 6 px.
 * So maiusculas. O atlas guarda o ASCII 32..127 em ordem; glyph_index da a posicao do caractere
 * nessa sequencia (espaco = 0), e fora da faixa vira '?'. */
static int glyph_index(char c)
{
    int i = toupper((unsigned char)c);
    if (i < 32 || i > 127) i = '?';
    return i - 32;
}

/* Largura em pixels de tela: n letras de passo 6, menos 1 de espaco depois da ultima, vezes a escala. */
static int text_width(const char *s, int scale)
{
    int n = (int)strlen(s);
    return n > 0 ? (n * 6 - 1) * scale : 0;
}

/* Desenha o texto letra por letra: a celula da letra i no atlas fica na coluna i % 16 e na linha
 * i / 16 da grade de celulas 8x8, ou seja, no pixel ((i % 16) * 8, (i / 16) * 8). */
static void text_raw(float x, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    for (; *s; s++, x += 6 * scale) {
        int i;
        if (*s == ' ') continue;
        i = glyph_index(*s);
        sprite(x, y, 5 * scale, 7 * scale, (i % 16) * 8, (i / 16) * 8, 5, 7, r, g_, b, a);
    }
}

/* Texto pequeno com sombra preta deslocada. */
static void text(float x, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    text_raw(x + scale, y + scale, s, scale, 0.0f, 0.0f, 0.0f, a * 0.85f);
    text_raw(x, y, s, scale, r, g_, b, a);
}

static void text_center(float cx, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    text(cx - text_width(s, scale) / 2.0f, y, s, scale, r, g_, b, a);
}

static void text_right(float rx, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    text(rx - text_width(s, scale), y, s, scale, r, g_, b, a);
}

/* Fonte de exibicao (inclinada, passo DISP_ADV). O texto e desenhado em 3 faixas horizontais, que podem
 * ser deslocadas em separado para dar o "rasgo" da imagem de fita. */
static int dtext_width(const char *s, int scale)
{
    int n = (int)strlen(s);
    return n > 0 ? n * DISP_ADV * scale : 0;
}

/* o0, o1, o2 = deslocamento horizontal (pixels de tela) da faixa de cima, do meio e de baixo. Cada
 * faixa cobre as linhas ROW0..ROW1 do desenho de 7 linhas da letra (0-3, 3-5, 5-7) e vira um sprite
 * separado: pedaco da celula (coluna i % 25, linha i / 25 da grade 10x8, a partir de y = DISP_Y0). */
static void dtext_strips(float x, float y, const char *s, int scale, float r, float g_, float b, float a,
                         float o0, float o1, float o2)
{
    static const int ROW0[3] = { 0, 3, 5 }, ROW1[3] = { 3, 5, 7 };
    float off[3];
    off[0] = o0; off[1] = o1; off[2] = o2;
    for (; *s; s++, x += DISP_ADV * scale) {
        int i, k;
        if (*s == ' ') continue;
        i = glyph_index(*s);
        for (k = 0; k < 3; k++)
            sprite(x + off[k], y + ROW0[k] * scale, 9 * scale, (ROW1[k] - ROW0[k]) * scale,
                   (i % DISP_COLS) * DISP_CW, DISP_Y0 + (i / DISP_COLS) * DISP_CH + ROW0[k], 9, ROW1[k] - ROW0[k],
                   r, g_, b, a);
    }
}

static void dtext_raw(float x, float y, const char *s, int scale, float r, float g_, float b, float a)
{
    dtext_strips(x, y, s, scale, r, g_, b, a, 0.0f, 0.0f, 0.0f);
}

/* Texto de exibicao em relevo: 'depth' copias empilhadas para baixo e a direita, na cor 'ext'. */
static void dtext_extrude(float x, float y, const char *s, int scale, int depth,
                          const float ext[3], float r, float g_, float b, float a)
{
    int d;
    for (d = depth; d >= 1; d--)
        dtext_raw(x + d * scale * 0.7f, y + d * scale * 0.7f, s, scale, COLOR3(ext), a);
    dtext_raw(x, y, s, scale, r, g_, b, a);
}

/* Titulo grande: copias deslocadas em verde e vermelho (aberracao de cor), relevo escuro e o texto em osso.
 * 'glitch' (0..1) forca a imagem a "rasgar": faixas horizontais da letra deslocadas, de vez em quando. */
static void dtitle(float x, float y, const char *s, int scale, float glitch)
{
    static const float shade[3] = { 0.30f, 0.03f, 0.10f };   /* cor do relevo */
    float split = (0.7f + 2.0f * glitch) * scale * 0.5f;     /* afastamento das copias verde e vermelha */
    float o0 = 0.0f, o1 = 0.0f, o2 = 0.0f;                   /* deslocamento das 3 faixas (rasgo) */
    int d;
    if (glitch > 0.0f && !cfg.reduceFlash) {
        /* step muda 24 vezes por segundo; o hash sorteia um deslocamento fixo dentro de cada passo */
        int step = (int)(g.time * 24.0f);
        o0 = (hash01(step * 3 + 1) - 0.5f) * 5.0f * scale * glitch;
        o1 = (hash01(step * 3 + 2) - 0.5f) * 9.0f * scale * glitch;
        o2 = (hash01(step * 3 + 3) - 0.5f) * 5.0f * scale * glitch;
    }
    for (d = 3; d >= 1; d--)                                           /* relevo */
        dtext_strips(x + d * scale * 0.6f, y + d * scale * 0.6f, s, scale, COLOR3(shade), 1.0f, o0, o1, o2);
    dtext_strips(x - split, y, s, scale, C_LIME, 0.85f, o0, o1, o2);
    dtext_strips(x + split, y, s, scale, C_RED, 0.85f, o0, o1, o2);
    dtext_strips(x, y, s, scale, C_CREAM, 1.0f, o0, o1, o2);
}

/* Maior escala inteira (ate 'base') em que o texto pequeno cabe em 90% da largura da janela. */
static int fit_scale(const char *s, int base)
{
    while (base > 1 && text_width(s, base) > screenW * 9 / 10) base--;
    return base;
}

/* O mesmo para a fonte de exibicao, com a largura maxima 'maxW' em pixels. */
static int fit_dscale(const char *s, int base, float maxW)
{
    while (base > 1 && dtext_width(s, base) > maxW) base--;
    return base;
}

/* Icone 32x32 do atlas, ampliado para size x size. A grade de icones tem 8 por linha: os ids 0..7
 * ficam em y = 64 e os demais em y = 96; a coluna e o id (ou id - 8) vezes 32. */
static void draw_icon(Icon id, float x, float y, float size, float r, float g_, float b, float a)
{
    int ax = (id < 8 ? id : id - 8) * 32, ay = id < 8 ? 64 : 96;
    sprite(x + size / 16.0f, y + size / 16.0f, size, size, ax, ay, 32, 32, 0.0f, 0.0f, 0.0f, a * 0.85f);   /* sombra */
    sprite(x, y, size, size, ax, ay, 32, 32, r, g_, b, a);
}

/* ---------- efeitos de fita ---------- */

/* Tinta escorrendo do topo da tela: fios finos de comprimentos diferentes, com uma gota na ponta. O
 * comprimento oscila devagar (a tinta "escorre"). 'depth' = quanto da tela eles podem descer (0..1). */
static void drips(float depth, float alpha)
{
    int k, n = 18;
    for (k = 0; k < n; k++) {
        float x = ((float)k + 0.15f + 0.7f * hash01(k * 7 + 1)) / n * screenW;
        float w = (1.0f + 2.2f * hash01(k * 3 + 5)) * unit;
        float len = (0.04f + depth * hash01(k * 11 + 2)) * screenH;
        len *= 0.88f + 0.12f * sinf(g.time * (0.35f + 0.2f * hash01(k)) + k * 1.7f);
        rect(x, 0.0f, w, len, cRed[0] * 0.62f, cRed[1] * 0.45f, cRed[2] * 0.55f, alpha);
        rect(x, 0.0f, w * 0.35f, len, cRed[0], cRed[1] * 0.7f, cRed[2] * 0.8f, alpha * 0.55f);
        disc(x + w * 0.5f, len, w * 0.95f, cRed[0] * 0.62f, cRed[1] * 0.45f, cRed[2] * 0.55f, alpha);
    }
}

/* Linhas de varredura (scanlines): uma faixa escura fina (unit pixels) a cada 3 * unit pixels, como em
 * um monitor de tubo; todas as faixas vao em um unico glBegin(GL_QUADS). */
static void scanlines(float alpha)
{
    float y, step = 3.0f * unit;
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.0f, 0.0f, 0.0f, alpha);
    glBegin(GL_QUADS);
    for (y = 0.0f; y < screenH; y += step) {
        glVertex2f(0.0f, y); glVertex2f((float)screenW, y);
        glVertex2f((float)screenW, y + unit); glVertex2f(0.0f, y + unit);
    }
    glEnd();
}

/* Vinheta: bordas escuras (a lente da camera). Quatro degrades (fade_v/fade_h) do alfa 'strength' na
 * borda ate 0 para dentro: faixas de 24% da altura em cima e embaixo, 16% da largura nos lados. */
static void vignette(float strength)
{
    float eh = screenH * 0.24f, ew = screenW * 0.16f;
    fade_v(0.0f, 0.0f, (float)screenW, eh, strength, 0.0f, 0.02f, 0.0f, 0.04f);
    fade_v(0.0f, screenH - eh, (float)screenW, eh, 0.0f, strength, 0.02f, 0.0f, 0.04f);
    fade_h(0.0f, 0.0f, ew, (float)screenH, strength, 0.0f, 0.02f, 0.0f, 0.04f);
    fade_h(screenW - ew, 0.0f, ew, (float)screenH, 0.0f, strength, 0.02f, 0.0f, 0.04f);
}

/* Faixa clara que desce devagar pela tela: o "rastreio" da fita. Dois degrades (claro no meio) mais
 * uma linha fina no centro. */
static void tracking_band(void)
{
    float p, y, h;
    if (cfg.reduceFlash) return;
    /* p cresce 0,16 por segundo e volta a 0 em 1,35; o -0,18 faz a faixa nascer acima da tela e
     * sair por baixo, com uma pausa em que ela nao aparece */
    p = fmodf(g.time * 0.16f, 1.35f);
    y = (p - 0.18f) * screenH;
    h = 0.07f * screenH;
    fade_v(0.0f, y, (float)screenW, h * 0.5f, 0.0f, 0.07f, C_CREAM);
    fade_v(0.0f, y + h * 0.5f, (float)screenW, h * 0.5f, 0.07f, 0.0f, C_CREAM);
    rect(0.0f, y + h * 0.5f, (float)screenW, unit, C_CREAM, 0.10f);
}

/* Faixa de aviso: segmentos inclinados alternando a cor e o preto (a fita zebrada de "perigo").
 * Fundo preto e, por cima, uma barra colorida a cada 2 * seg pixels (seg = largura de cada listra);
 * 'scroll' desloca as listras, o que faz a faixa rolar. */
static void hazard_strip(float x, float y, float w, float h, float scroll, float r, float g_, float b, float a)
{
    float seg = h * 1.6f, sx;
    rect(x, y, w, h, 0.03f, 0.0f, 0.05f, a);
    for (sx = x - seg * 2.0f + fmodf(scroll, seg * 2.0f); sx < x + w; sx += seg * 2.0f) {
        float x0 = sx, x1 = sx + seg, lo = x, hi = x + w;
        /* recorta nos limites da faixa (os cantos inclinados sobram um pouco, o que fica bom) */
        if (x1 < lo || x0 > hi) continue;
        slant_bar(x0 < lo ? lo : x0, y, (x1 > hi ? hi : x1) - (x0 < lo ? lo : x0), h, h * 0.8f, r, g_, b, a);
    }
}

/* Cantos de enquadramento do visor (viewfinder): em cada canto da tela, a 'inset' pixels da borda,
 * dois retangulos finos (um horizontal e um vertical) de comprimento 'len' formam um "L". */
static void viewfinder(float inset, float len, float alpha)
{
    float t = (float)unit;      /* espessura do traco */
    float x0 = inset, y0 = inset, x1 = screenW - inset, y1 = screenH - inset;
    rect(x0, y0, len, t, C_CREAM, alpha);       rect(x0, y0, t, len, C_CREAM, alpha);
    rect(x1 - len, y0, len, t, C_CREAM, alpha); rect(x1 - t, y0, t, len, C_CREAM, alpha);
    rect(x0, y1 - t, len, t, C_CREAM, alpha);   rect(x0, y1 - len, t, len, C_CREAM, alpha);
    rect(x1 - len, y1 - t, len, t, C_CREAM, alpha); rect(x1 - t, y1 - len, t, len, C_CREAM, alpha);
}

/* Formata segundos como "MM:SS", o contador de fita (minutos de 0 a 99). */
static void tape_time(char *out, int n, float seconds)
{
    int s = (int)seconds;
    snprintf(out, (size_t)n, "%02d:%02d", (s / 60) % 100, s % 60);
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

/* Pontos ganhos aparecem como "+100" subindo ao lado do placar e sumindo; e o relogio da fase conta aqui. */
#define POPUPS 6            /* quantos "+N" cabem ao mesmo tempo */
#define POPUP_LIFE 1.3f     /* duracao de cada um, em segundos */
static struct { int value; float age; } popups[POPUPS];     /* value = 0: espaco livre; age em segundos */
/* valores do quadro anterior, para detectar mudancas (pontos que subiram, fase nova ou reiniciada) */
static int   lastScore = -1, lastAlive = -1, lastLevel = -1;
static float levelClock = 0.0f;                              /* segundos jogando na fase atual */

/* Atualiza, uma vez por quadro, os "+N" (idade e remocao), cria um novo quando o placar sobe e
 * avanca o relogio da fase. O dt sai da diferenca de g.time, porque o ui nao recebe o dt do jogo. */
static void update_popups(void)
{
    static float lastTime = 0.0f;
    float dt = g.time - lastTime;
    int i, alive = enemies_alive();
    lastTime = g.time;
    if (dt < 0.0f || dt > 0.5f) dt = 0.0f;       /* salto de tempo (pausa longa, reinicio): ignora */
    for (i = 0; i < POPUPS; i++)
        if (popups[i].value) {
            popups[i].age += dt;
            if (popups[i].age > POPUP_LIFE) popups[i].value = 0;
        }
    if (lastScore >= 0 && g.score > lastScore) {
        for (i = 0; i < POPUPS; i++)
            if (!popups[i].value) { popups[i].value = g.score - lastScore; popups[i].age = 0.0f; break; }
    }
    /* fase nova, fase reiniciada (inimigos voltaram, pontos baixaram): o relogio zera */
    if (g.levelIndex != lastLevel || g.score < lastScore || alive > lastAlive) levelClock = 0.0f;
    if (g.state == STATE_PLAYING) levelClock += dt;
    lastScore = g.score;
    lastAlive = alive;
    lastLevel = g.levelIndex;
}

#define HUD_M (10.0f * unit)           /* margem do HUD: dentro dos cantos do visor */

/* Os quatro cantos do HUD (heads-up display, a interface sobre o jogo): cada funcao desenha um canto
 * a partir da margem HUD_M. Aqui: bolinha "REC" piscando, relogio da fase, nome da fase e "DIFICIL". */
static void hud_top_left(void)
{
    char buf[64];
    float x = HUD_M, y = HUD_M;
    int blink = flash_on(1.0f, 0.6f);

    disc(x + 4.0f * unit, y + 6.0f * unit, 3.5f * unit, cRed[0], cRed[1], cRed[2], blink ? 1.0f : 0.25f);
    dtext_extrude(x + 11.0f * unit, y, "REC", unit * 2, 0, cRed, C_CREAM, 1.0f);
    tape_time(buf, sizeof buf, levelClock);
    text(x + 11.0f * unit + 3 * DISP_ADV * 2 * unit + 6.0f * unit, y + 3.0f * unit, buf, unit * 2, C_LIME, 1.0f);
    snprintf(buf, sizeof buf, "FASE %d  %s", g.levelIndex + 1, level_name(g.levelIndex));
    text(x, y + 18.0f * unit, buf, unit, C_CREAM, 0.9f);
    if (g.hardMode) {                                      /* carimbo vermelho */
        float w = text_width("DIFICIL", unit) + 6.0f * unit;
        slant_bar(x, y + 28.0f * unit, w, 10.0f * unit, 3.0f * unit, C_RED, 0.9f);
        text(x + 4.0f * unit, y + 30.0f * unit, "DIFICIL", unit, C_CREAM, 1.0f);
    }
}

/* Placar em relevo com os "+N" subindo a esquerda (o deslocamento 'rise' cresce com a idade k e o
 * alfa cai com k*k), e a contagem de inimigos vivos/total com a caveira. */
static void hud_top_right(void)
{
    char buf[32];
    float rx = screenW - HUD_M, y = HUD_M;
    int alive = enemies_alive(), total = g.enemyCount, i, w, ds = unit * 3;
    float bigW, popX;

    text_right(rx, y, "PONTOS", unit, C_LIME, 1.0f);
    snprintf(buf, sizeof buf, "%d", g.score);
    bigW = (float)dtext_width(buf, ds);
    dtext_extrude(rx - bigW, y + 9.0f * unit, buf, ds, 2, cRed, C_CREAM, 1.0f);
    popX = rx - bigW - 4.0f * unit;
    for (i = 0; i < POPUPS; i++) {                          /* "+100" sobe e some, a esquerda do placar */
        float k, rise;
        if (!popups[i].value) continue;
        k = popups[i].age / POPUP_LIFE;
        rise = 16.0f * unit * k;
        snprintf(buf, sizeof buf, "+%d", popups[i].value);
        text_right(popX, y + 14.0f * unit - rise, buf, 2 * unit, C_LIME, 1.0f - k * k);
    }

    snprintf(buf, sizeof buf, "%d/%d", alive, total);
    w = dtext_width(buf, 2 * unit);
    y += 9.0f * unit + 7.0f * ds + 8.0f * unit;
    if (alive) dtext_extrude(rx - w, y, buf, 2 * unit, 1, cRed, C_CREAM, 1.0f);
    else       dtext_extrude(rx - w, y, buf, 2 * unit, 1, cRed, C_LIME, 1.0f);
    draw_icon(ICON_SKULL, rx - w - 17.0f * unit, y - 2.0f * unit, 16.0f * unit, C_RED, 1.0f);
    text_right(rx, y + 20.0f * unit, "INIMIGOS", unit, C_GRAY, 1.0f);
}

/* Placa da arma atual: icone, nome e, se for arma de fogo, municao em numero e em "balinhas" (no
 * maximo 12). Com 3 ou menos o numero pisca; a 0 aparece "VAZIA". */
static void hud_bottom_left(void)
{
    const Entity *pl = &g.player;
    char buf[32];
    float x = HUD_M, h = 36.0f * unit, y = screenH - HUD_M - h, w = 96.0f * unit;
    float ix = x + 6.0f * unit, tx = x + 36.0f * unit;

    slant_bar(x, y, w, h, 5.0f * unit, 0.04f, 0.0f, 0.07f, 0.72f);               /* placa escura inclinada */
    slant_bar(x - 3.0f * unit, y, 3.0f * unit, h, 5.0f * unit, C_RED, 1.0f);       /* borda vermelha */
    draw_icon(weapon_icon(pl->weapon), ix, y + 5.0f * unit, 26.0f * unit, C_CREAM, 1.0f);
    dtext_raw(tx + 5.0f * unit, y + 4.0f * unit, weapon_label(pl->weapon), unit, C_LIME, 1.0f);
    if (weapon_is_ranged(pl->weapon)) {
        int i, pips = pl->ammo < 12 ? pl->ammo : 12;
        snprintf(buf, sizeof buf, "%d", pl->ammo);
        if (pl->ammo > 0) {
            float blink = (pl->ammo <= 3 && !flash_on(0.25f, 0.5f)) ? 0.35f : 1.0f;
            dtext_extrude(tx + 3.0f * unit, y + 14.0f * unit, buf, unit * 2, 1, cRed, C_CREAM, blink);
            for (i = 0; i < pips; i++)
                draw_icon(ICON_BULLET, tx + 4.0f * unit + dtext_width(buf, unit * 2) + 4.0f * unit + i * 3.0f * unit,
                          y + 16.0f * unit, 10.0f * unit, C_LIME, 0.95f);
        } else {
            dtext_extrude(tx + 3.0f * unit, y + 14.0f * unit, "VAZIA", unit * 2, 1, cRed, COLOR3(pal->bad),
                          flash_on(0.33f, 0.6f) ? 1.0f : 0.4f);
        }
    }
}

/* Placa da esquiva: barra que enche conforme a recarga e a tecla configurada (key_name). */
static void hud_bottom_right(void)
{
    const Entity *pl = &g.player;
    char key[16];
    float w = 78.0f * unit, h = 26.0f * unit, x = screenW - HUD_M - w, y = screenH - HUD_M - h;
    float ready = pl->dodgeCooldown > 0.0f ? 1.0f - pl->dodgeCooldown / DODGE_COOLDOWN : 1.0f;   /* 0..1 */
    int isReady = pl->dodgeCooldown <= 0.0f;
    float barX = x + 24.0f * unit, barW = w - 30.0f * unit;
    const float *c = isReady ? cLime : cRed;

    slant_bar(x, y, w, h, 5.0f * unit, 0.04f, 0.0f, 0.07f, 0.72f);
    slant_bar(x + w, y, 3.0f * unit, h, 5.0f * unit, c[0], c[1], c[2], 1.0f);
    draw_icon(ICON_DODGE, x + 5.0f * unit, y + 4.0f * unit, 16.0f * unit, isReady ? 1.0f : 0.5f, isReady ? 1.0f : 0.5f,
              isReady ? 1.0f : 0.5f, 1.0f);
    text(barX + 4.0f * unit, y + 3.0f * unit, "ESQUIVA", unit, isReady ? 1.0f : 0.6f, isReady ? 1.0f : 0.6f,
         isReady ? 0.85f : 0.65f, 1.0f);
    slant_bar(barX, y + 13.0f * unit, barW, 4.0f * unit, 2.0f * unit, 0.0f, 0.0f, 0.0f, 0.8f);               /* trilho */
    slant_bar(barX, y + 13.0f * unit, barW * ready, 4.0f * unit, 2.0f * unit, c[0], c[1], c[2], 1.0f);
    key_name(cfg.keys[ACT_DODGE], key, sizeof key);                                                          /* a tecla de verdade */
    {
        float kw = text_width(key, unit) + 6.0f * unit;
        rect(barX + 2.0f * unit, y + 19.0f * unit, kw, 7.0f * unit - unit, C_CREAM, isReady ? 1.0f : 0.5f);
        text_raw(barX + 5.0f * unit, y + 19.5f * unit, key, unit, C_INK, 1.0f);
    }
}

/* Mira no lugar do cursor: quatro cantos (L) ao redor do mouse, com ponto no meio (so no jogo; o
 * main.c esconde o cursor). Centro (x, y) em pixels de janela; r = meia largura da mira, t =
 * espessura, l = comprimento de cada braco. Cada L sao dois retangulos finos. */
static void crosshair(void)
{
    float x = (float)g.input.mouseX, y = (float)g.input.mouseY, r = 8.0f * unit, t = (float)unit, l = 4.0f * unit;
    /* sombra: a mesma mira em preto, deslocada t pixels para baixo e a direita */
    rect(x - r + t, y - r + t, l, t, 0, 0, 0, 0.8f);       rect(x - r + t, y - r + t, t, l, 0, 0, 0, 0.8f);
    rect(x + r - l + t, y - r + t, l, t, 0, 0, 0, 0.8f);   rect(x + r - t + t, y - r + t, t, l, 0, 0, 0, 0.8f);
    rect(x - r + t, y + r - t + t, l, t, 0, 0, 0, 0.8f);   rect(x - r + t, y + r - l + t, t, l, 0, 0, 0, 0.8f);
    rect(x + r - l + t, y + r - t + t, l, t, 0, 0, 0, 0.8f); rect(x + r - t + t, y + r - l + t, t, l, 0, 0, 0, 0.8f);
    /* cantos em osso, centro em vermelho */
    rect(x - r, y - r, l, t, C_CREAM, 1.0f);      rect(x - r, y - r, t, l, C_CREAM, 1.0f);
    rect(x + r - l, y - r, l, t, C_CREAM, 1.0f);  rect(x + r - t, y - r, t, l, C_CREAM, 1.0f);
    rect(x - r, y + r - t, l, t, C_CREAM, 1.0f);  rect(x - r, y + r - l, t, l, C_CREAM, 1.0f);
    rect(x + r - l, y + r - t, l, t, C_CREAM, 1.0f); rect(x + r - t, y + r - l, t, l, C_CREAM, 1.0f);
    rect(x - t, y - t, 2.0f * t, 2.0f * t, C_RED, 1.0f);
}

/* ---------- telas de fim ---------- */

/* Faixa de aviso no meio da tela: borda listrada em cima e embaixo, titulo grande em osso com aberracao de cor.
 * Escurece a tela inteira, centraliza a faixa na vertical e rola o zebrado em sentidos opostos. A cor
 * (r, g_, b) pinta a faixa e as listras; o glitch (rasgo do titulo) liga por 0,18 s a cada 2 s. */
static void banner(const char *title, const char *line2, const char *hint, float r, float g_, float b)
{
    int ds = fit_dscale(title, 5 * unit, screenW * 0.82f);
    float bandH = 14.0f * unit + 7.0f * ds + (line2 ? 22.0f * unit : 0.0f), y = (screenH - bandH) / 2.0f;
    float cx = screenW / 2.0f, hz = 5.0f * unit;
    float glitch = (!cfg.reduceFlash && fmodf(g.time, 2.0f) < 0.18f) ? 1.0f : 0.0f;
    float hint_alpha = flash_on(1.0f, 0.7f) ? 1.0f : 0.45f;

    rect(0, 0, (float)screenW, (float)screenH, 0.02f, 0.0f, 0.04f, 0.66f);
    vignette(0.7f);
    rect(0, y, (float)screenW, bandH, r * 0.38f, g_ * 0.38f, b * 0.38f, 0.94f);
    hazard_strip(0, y - hz, (float)screenW, hz, g.time * 12.0f * unit, r, g_, b, 1.0f);
    hazard_strip(0, y + bandH, (float)screenW, hz, -g.time * 12.0f * unit, r, g_, b, 1.0f);
    dtitle(cx - dtext_width(title, ds) / 2.0f, y + 7.0f * unit, title, ds, glitch);
    if (line2)
        dtext_extrude(cx - dtext_width(line2, 2 * unit) / 2.0f, y + 7.0f * unit + 7.0f * ds + 6.0f * unit, line2,
                      2 * unit, 1, cRed, C_LIME, 1.0f);
    text_center(cx, y + bandH + hz + 8.0f * unit, hint, 2 * unit, C_CREAM, hint_alpha);
}

/* Telas de fim de jogo: morte, fase concluida e vitoria (cada uma e um banner de cor propria). */
static void state_screens(void)
{
    char buf[64];
    if (g.state == STATE_DEAD) {
        banner("VOCE MORREU", NULL, "<< R  TENTAR DE NOVO      M  MENU", COLOR3(pal->bad));
    } else if (g.state == STATE_LEVEL_CLEAR) {
        snprintf(buf, sizeof buf, "PONTOS %d", g.score);
        banner("FASE CONCLUIDA", buf, "ENTER  PROXIMA FASE >>      M  MENU", COLOR3(pal->good));
    } else if (g.state == STATE_WIN) {
        snprintf(buf, sizeof buf, "PONTOS %d", g.score);
        banner("FIM DA FITA", buf, "ENTER  VOLTAR AO MENU", COLOR3(pal->gold));
    }
}

static void pause_panel(void);
static void options_panel(void);

/* Interface por cima do jogo, chamada uma vez por quadro depois da cena 3D. Empilha, de baixo para
 * cima: efeitos de tela (vinheta, scanlines), cantos do visor, HUD, mira, telas de fim, pausa e
 * opcoes (menus de sobreposicao). A ordem importa: sem z-buffer, o que vem depois cobre o anterior. */
void ui_hud(void)
{
    if (!atlasOk) return;
    update_popups();
    begin_ui();
    if (g.state == STATE_PLAYING) vignette(0.38f);
    if (!cfg.reduceFlash && (g.state == STATE_PLAYING || g.state == STATE_DEAD)) scanlines(0.06f);
    viewfinder(4.0f * unit, 9.0f * unit, 0.55f);
    hud_top_left();
    hud_top_right();
    hud_bottom_left();
    hud_bottom_right();
    if (g.state == STATE_PLAYING) {
        crosshair();
        text_center(screenW / 2.0f, screenH - 12.0f * unit, "ESC  PAUSA", unit, C_GRAY, 0.75f);
    }
    state_screens();
    if (g.state == STATE_PAUSED) pause_panel();
    if (g.state == STATE_OPTIONS) { rect(0, 0, (float)screenW, (float)screenH, 0.02f, 0.0f, 0.04f, 0.78f); options_panel(); }
    end_ui();
}

/* ---------- fundo dos menus ---------- */

/* Degrade roxo, faixas largas inclinadas e tinta escorrendo (os efeitos de tela vem do menu_post).
 * As faixas tem largura bw e se repetem a cada 3 * bw; 'drift' as desloca devagar com o tempo. */
static void menu_background(void)
{
    float t = g.time, bw = screenW * 0.20f, x, drift = fmodf(t * 6.0f * unit, bw * 3.0f);
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glColor3f(0.16f, 0.03f, 0.13f); glVertex2f(0, 0); glVertex2f((float)screenW, 0);
    glColor3f(0.03f, 0.01f, 0.07f); glVertex2f((float)screenW, (float)screenH); glVertex2f(0, (float)screenH);
    glEnd();
    for (x = -bw * 3.0f + drift; x < screenW + bw; x += bw * 3.0f)                 /* faixas largas e lentas */
        slant_bar(x, 0, bw, (float)screenH, (float)screenH * 0.35f, cRed[0], cRed[1] * 0.4f, cRed[2] * 0.5f, 0.10f);
    drips(0.55f, 0.88f);
}

/* Efeitos por cima do menu (depois de tudo): vinheta, linhas de varredura e faixa de rastreio. */
static void menu_post(void)
{
    vignette(0.65f);
    if (!cfg.reduceFlash) { scanlines(0.07f); tracking_band(); }
}

/* "PLAY >" e o contador no canto: a tela de fita. */
static void tape_corner(void)
{
    char buf[16];
    float x = screenW - HUD_M;
    triangle(x - 64.0f * unit, HUD_M + unit, x - 64.0f * unit, HUD_M + 9.0f * unit, x - 57.0f * unit, HUD_M + 5.0f * unit,
             C_LIME, 1.0f);
    text(x - 52.0f * unit, HUD_M + 2.0f * unit, "PLAY", unit, C_LIME, 1.0f);
    tape_time(buf, sizeof buf, g.time);
    text_right(x, HUD_M + 2.0f * unit, buf, unit, C_CREAM, 0.9f);
}

/* ---------- menu inicial ---------- */

/* Menu inicial (tela de titulo): titulo, uma barra inclinada por fase (a escolhida, g.menuSel,
 * balanca e fica vermelha), cartao do capitulo a direita e as teclas no rodape. */
void ui_menu(void)
{
    char buf[96];
    int i, n = level_count(), ds, rowDs = 2 * unit;
    float x0, y, rowH, rowW, t = g.time;

    if (!atlasOk) return;
    begin_ui();
    menu_background();

    x0 = 12.0f * unit;
    ds = fit_dscale(GAME_TITLE, 6 * unit, screenW * 0.62f);
    dtitle(x0, 18.0f * unit, GAME_TITLE, ds, (!cfg.reduceFlash && fmodf(t, 3.0f) < 0.15f) ? 1.0f : 0.0f);
    text(x0 + unit, 18.0f * unit + 7.0f * ds + 12.0f * unit, "COMPUTACAO GRAFICA  UFPI", unit, C_GRAY, 1.0f);

    rowH = 20.0f * unit;
    rowW = screenW * 0.40f;
    y = 18.0f * unit + 7.0f * ds + 36.0f * unit;
    for (i = 0; i < n; i++) {
        int sel = (i == g.menuSel);
        float ry = y + i * (rowH + 4.0f * unit);
        /* a selecionada anda 8 unidades para a direita e oscila com um seno (balanco) */
        float shift = sel ? 8.0f * unit + 1.5f * unit * sinf(t * 7.0f) * (cfg.reduceFlash ? 0.0f : 1.0f) : 0.0f;
        float rx = x0 + shift;
        if (sel) {
            slant_bar(rx - 3.0f * unit, ry - 3.0f * unit, rowW + 3.0f * unit, rowH + 6.0f * unit, 6.0f * unit, 0.0f, 0.0f, 0.0f, 0.55f);
            slant_bar(rx, ry, rowW, rowH, 6.0f * unit, C_RED, 0.95f);
            slant_bar(rx, ry, 5.0f * unit, rowH, 6.0f * unit, C_CREAM, 1.0f);
        } else {
            slant_bar(rx, ry, rowW, rowH, 6.0f * unit, 0.03f, 0.0f, 0.06f, 0.6f);
            slant_bar(rx, ry, 2.0f * unit, rowH, 6.0f * unit, cRed[0], cRed[1], cRed[2], 0.8f);
        }
        snprintf(buf, sizeof buf, "%d", i + 1);
        dtext_raw(rx + 12.0f * unit, ry + (rowH - 7.0f * rowDs) / 2.0f, buf, rowDs, C_LIME, sel ? 1.0f : 0.6f);
        snprintf(buf, sizeof buf, "%s", level_name(i));
        dtext_extrude(rx + 38.0f * unit, ry + (rowH - 7.0f * rowDs) / 2.0f, buf, rowDs, sel ? 1 : 0, cRed,
                      sel ? 1.0f : 0.78f, sel ? 0.96f : 0.74f, sel ? 0.84f : 0.66f, 1.0f);
    }

    {   /* cartao do capitulo, a direita: o numero enorme da fase escolhida */
        int bigDs = fit_dscale("0", 9 * unit, screenW * 0.30f);
        float cx = screenW * 0.75f, cy = screenH * 0.30f, jitter = (cfg.reduceFlash ? 0.0f : sinf(t * 2.3f) * unit);
        snprintf(buf, sizeof buf, "%d", g.menuSel + 1);
        text_center(cx, cy - 12.0f * unit, "CAPITULO", 2 * unit, C_LIME, 1.0f);
        dtitle(cx - dtext_width(buf, bigDs) / 2.0f + jitter, cy, buf, bigDs, 0.0f);
        dtext_extrude(cx - dtext_width(level_name(g.menuSel), 2 * unit) / 2.0f, cy + 7.0f * bigDs + 14.0f * unit,
                      level_name(g.menuSel), 2 * unit, 1, cRed, C_CREAM, 1.0f);
    }

    {   /* rodape: teclas e o estado do modo dificil */
        const char *help = "W/S ESCOLHE   ENTER JOGA   O OPCOES   ESC SAI";
        float fy = screenH - 24.0f * unit;
        text(x0, fy, help, fit_scale(help, unit), C_GRAY, 1.0f);
        snprintf(buf, sizeof buf, "H  MODO DIFICIL  %s", g.hardMode ? "LIGADO" : "DESLIGADO");
        if (g.hardMode) text(x0, fy + 10.0f * unit, buf, unit, C_RED, flash_on(0.8f, 0.7f) ? 1.0f : 0.6f);
        else            text(x0, fy + 10.0f * unit, buf, unit, C_GRAY, 0.8f);
    }
    tape_corner();
    menu_post();
    end_ui();
}

/* 1 se o spritesheet carregou (o main.c so esconde o cursor do sistema, trocando-o pela mira, se sim). */
int ui_ready(void) { return atlasOk; }

/* ---------- pausa e opcoes ---------- */

/* Linha de menu (pausa e opcoes): barra inclinada com rotulo a esquerda e valor a direita
 * ('waiting' = esperando uma tecla: pisca). 'sc' = escala do texto; lean = inclinacao da barra. */
static void menu_row(float x, float y, float w, float h, int sel, int sc,
                     const char *label, const char *value, int waiting)
{
    float ty = y + (h - 7.0f * sc) / 2.0f, lean = h * 0.3f;
    if (sel) {
        slant_bar(x - 2.0f * unit, y - 2.0f * unit, w + 2.0f * unit, h + 4.0f * unit, lean, 0.0f, 0.0f, 0.0f, 0.5f);
        slant_bar(x, y, w, h, lean, C_RED, 0.95f);
        slant_bar(x, y, 4.0f * unit, h, lean, C_CREAM, 1.0f);
    } else {
        slant_bar(x, y, w, h, lean, 0.03f, 0.0f, 0.06f, 0.62f);
        slant_bar(x, y, unit * 1.5f, h, lean, cRed[0], cRed[1], cRed[2], 0.7f);
    }
    if (sel) text(x + lean + 8.0f * unit, ty, label, sc, C_CREAM, 1.0f);
    else     text(x + lean + 8.0f * unit, ty, label, sc, 0.78f, 0.74f, 0.70f, 1.0f);
    if (value && value[0]) {
        float vx = x + w - 6.0f * unit - text_width(value, sc);
        if (waiting) text(vx, ty, value, sc, C_CREAM, flash_on(0.5f, 0.6f) ? 1.0f : 0.5f);
        else         text(vx, ty, value, sc, sel ? 1.0f : cLime[0], sel ? 1.0f : cLime[1], sel ? 0.8f : cLime[2], 1.0f);
    }
}

/* Dois tracos verticais: o simbolo de pausa. */
static void pause_icon(float x, float y, float h)
{
    rect(x + unit, y + unit, h * 0.32f, h, 0.0f, 0.0f, 0.0f, 0.8f);
    rect(x + h * 0.55f + unit, y + unit, h * 0.32f, h, 0.0f, 0.0f, 0.0f, 0.8f);
    rect(x, y, h * 0.32f, h, C_CREAM, 1.0f);
    rect(x + h * 0.55f, y, h * 0.32f, h, C_CREAM, 1.0f);
}

/* Menu de pausa: escurece o jogo congelado e lista as 4 opcoes (g.pauseSel e a marcada), centrado.
 * 'total' e a altura do conjunto, usada para centralizar na vertical. */
static void pause_panel(void)
{
    static const char *const ITEMS[] = { "CONTINUAR", "OPCOES", "REINICIAR FASE", "MENU PRINCIPAL" };
    int n = 4, i, ds = fit_dscale("PAUSA", 5 * unit, screenW * 0.4f), sc = 2 * unit;
    float rowH = 7.0f * sc + 8.0f * unit, gap = 4.0f * unit, w = screenW * 0.40f;
    float total = 7.0f * ds + 16.0f * unit + n * (rowH + gap) + 14.0f * unit;
    float y = (screenH - total) / 2.0f, x = (screenW - w) / 2.0f;

    rect(0, 0, (float)screenW, (float)screenH, 0.02f, 0.0f, 0.04f, 0.7f);
    vignette(0.7f);
    pause_icon(x, y + unit, 7.0f * ds);
    dtitle(x + 7.0f * ds * 0.9f + 8.0f * unit, y, "PAUSA", ds, 0.0f);
    y += 7.0f * ds + 16.0f * unit;
    for (i = 0; i < n; i++)
        menu_row(x, y + i * (rowH + gap), w, rowH, i == g.pauseSel, sc, ITEMS[i], NULL, 0);
    {
        const char *help = "W/S ESCOLHE   ENTER CONFIRMA   ESC OU P CONTINUA";
        text_center(screenW / 2.0f, y + n * (rowH + gap) + 6.0f * unit, help, fit_scale(help, unit), C_GRAY, 1.0f);
    }
    if (!cfg.reduceFlash) scanlines(0.07f);
}

/* Menu de opcoes: uma linha por ajuste (teclas, modo de cor, anel, efeitos, tamanho...). O texto
 * de cada linha vem de options_row_text (settings.c). As escalas sc e ds encolhem ate o painel
 * caber na janela, em largura e em altura; 'msg' (erro de tecla) substitui a linha de ajuda. */
static void options_panel(void)
{
    static const char *const SAMPLE = "MOVER PARA ESQUERDA    APERTE UMA TECLA";
    char label[48], value[48];
    int n = options_rows(), i, ds = 3 * unit, sc = unit * 3 / 2;
    float panelW = screenW * 0.82f, x = (screenW - panelW) / 2.0f, gap = unit, rowH, total, y;
    const char *help = "W/S ESCOLHE   A/D MUDA   ENTER ALTERA   ESC VOLTA";
    const char *msg = options_message();

    if (sc < 1) sc = 1;
    while (sc > 1 && text_width(SAMPLE, sc) + 24.0f * unit > panelW) sc--;
    for (;;) {                                           /* diminui ate caber na altura da janela */
        rowH = 7.0f * sc + 6.0f * unit;
        total = 7.0f * ds + 8.0f * unit + n * (rowH + gap) + 18.0f * unit;
        if (total <= screenH - 6.0f * unit || (sc <= 1 && ds <= unit)) break;
        if (sc > 1) sc--; else ds = unit * 2;
    }
    y = (screenH - total) / 2.0f;
    if (y < 2.0f * unit) y = 2.0f * unit;
    dtitle(screenW / 2.0f - dtext_width("OPCOES", ds) / 2.0f, y, "OPCOES", ds, 0.0f);
    y += 7.0f * ds + 8.0f * unit;
    for (i = 0; i < n; i++) {
        options_row_text(i, label, value, sizeof label);
        menu_row(x, y + i * (rowH + gap), panelW, rowH, i == g.optSel, sc, label, value, g.optCapture && i == g.optSel);
    }
    y += n * (rowH + gap) + 3.0f * unit;
    if (msg) text_center(screenW / 2.0f, y, msg, unit * 2, COLOR3(pal->bad), 1.0f);
    else     text_center(screenW / 2.0f, y, help, fit_scale(help, unit), C_GRAY, 1.0f);
}

/* Opcoes abertas a partir do menu inicial (sem jogo ao fundo, por isso desenha o fundo do menu). */
void ui_options(void)
{
    if (!atlasOk) return;
    begin_ui();
    menu_background();
    options_panel();
    tape_corner();
    menu_post();
    end_ui();
}
